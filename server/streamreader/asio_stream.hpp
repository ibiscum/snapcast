/***
    This file is part of snapcast
    Copyright (C) 2014-2025  Johannes Pohl

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
***/

#pragma once


// local headers
#include "common/logging.hpp"
#include "common/str_compat.hpp"
#include "pcm_stream.hpp"

// 3rd party headers
#include <boost/asio/io_context.hpp>
#include <boost/asio/read.hpp>
#include <boost/asio/steady_timer.hpp>

// standard headers
#include <stdexcept>
#include <utility>


namespace streamreader
{

using namespace std::chrono_literals;

/// Boost asio based stream class interface
template <typename ReadStream>
class AsioStream : public PcmStream
{
public:
    /// c'tor. Encoded PCM data is passed to the PipeListener
    AsioStream(PcmStream::Listener* pcmListener, boost::asio::io_context& ioc, const ServerSettings& server_settings, const StreamUri& uri,
               PcmStream::Source source);

    /// Start the stream reader, init the encoder and optionally the stream control
    void start() override;
    /// Stop the stream reader
    void stop() override;

protected:
    /// connect to the stream
    virtual void connect() = 0;
    /// disconnect from the stream
    virtual void disconnect();

    /// resets first chunk timer and starts reader loop
    virtual void on_connect();
    /// read from asio stream
    virtual void do_read();
    /// Start a timer that will change the stream state to idle after \p duration
    void check_state(const std::chrono::steady_clock::duration& duration);

    /// Use Timer \p timer to call \p handler after \p duration
    template <typename Timer, typename Rep, typename Period, typename Handler>
    void wait(Timer& timer, const std::chrono::duration<Rep, Period>& duration, Handler&& handler);

    /// Cache last error to avoid repeated error logging
    boost::system::error_code lastError_;
    bool hasLastError_{false};
    /// Marker: next chunk is the first chunk
    bool first_{true};

    /// next read = current chunk start + chunk duration
    std::chrono::time_point<std::chrono::steady_clock> nextTick_;
    /// chunk read buffer
    uint32_t buffer_ms_;
    /// read timer
    boost::asio::steady_timer read_timer_;
    /// state timer: set stream to idle/playing on timeout
    boost::asio::steady_timer state_timer_;
    /// the stream
    std::unique_ptr<ReadStream> stream_;

    /// duration of the current silence period
    std::chrono::microseconds silence_{0ms};
    /// silence duration before switching the stream to idle
    std::chrono::milliseconds idle_threshold_;
    /// Cached chunk duration in microseconds
    std::chrono::microseconds chunk_duration_us_{0ms};
    /// Cached chunk duration in milliseconds
    std::chrono::milliseconds chunk_duration_ms_{0ms};
    /// Cached chunk duration in nanoseconds
    std::chrono::nanoseconds chunk_duration_ns_{0ns};
};


template <typename ReadStream>
template <typename Timer, typename Rep, typename Period, typename Handler>
void AsioStream<ReadStream>::wait(Timer& timer, const std::chrono::duration<Rep, Period>& duration, Handler&& handler)
{
    timer.expires_after(duration);
    timer.async_wait([handler = std::forward<Handler>(handler)](const boost::system::error_code& ec) mutable
    {
        if (ec)
        {
            if (ec == boost::asio::error::operation_aborted)
                return;
            LOG(ERROR).tag("AsioStream") << "Error during async wait: " << ec.message() << "\n";
        }
        else
        {
            handler();
        }
    });
}


template <typename ReadStream>
AsioStream<ReadStream>::AsioStream(PcmStream::Listener* pcmListener, boost::asio::io_context& ioc, const ServerSettings& server_settings, const StreamUri& uri,
                                   PcmStream::Source source)
    : PcmStream(pcmListener, ioc, server_settings, uri, source), read_timer_(strand_), state_timer_(strand_)
{
    LOG(DEBUG).tag("AsioStream") << "Stream: '" << getName() << "', Chunk duration: " << chunk_->durationMs() << " ms, frames: " << chunk_->getFrameCount()
                             << ", size: " << chunk_->payloadSize << "\n";

    idle_threshold_ = std::chrono::milliseconds(std::max(cpt::stoi(uri_.getQuery("idle_threshold", "100")), 10));

    buffer_ms_ = 50;

    try
    {
        const auto parsed_buffer_ms = cpt::stoi(uri_.getQuery("buffer_ms", cpt::to_string(buffer_ms_)));
        if (parsed_buffer_ms < 0)
            throw std::invalid_argument("buffer_ms must not be negative");
        buffer_ms_ = static_cast<uint32_t>(parsed_buffer_ms);
    }
    catch (const std::exception& e)
    {
        LOG(WARNING).tag("AsioStream") << "Invalid buffer_ms value '" << uri_.getQuery("buffer_ms", "") << "': " << e.what()
                                    << ". Falling back to " << buffer_ms_ << "ms\n";
    }

    chunk_duration_us_ = chunk_->duration<std::chrono::microseconds>();
    chunk_duration_ms_ = std::chrono::duration_cast<std::chrono::milliseconds>(chunk_duration_us_);
    chunk_duration_ns_ = std::chrono::duration_cast<std::chrono::nanoseconds>(chunk_duration_us_);
}


template <typename ReadStream>
void AsioStream<ReadStream>::check_state(const std::chrono::steady_clock::duration& duration)
{
    state_timer_.expires_after(duration);
    state_timer_.async_wait([this, self = shared_from_this(), duration](const boost::system::error_code& ec)
    {
        if (!ec)
        {
            LOG(INFO).tag("AsioStream") << "No data since " << std::chrono::duration_cast<std::chrono::milliseconds>(duration).count() << " ms in stream '"
                                    << getName() << "', switching to idle\n";
            setState(ReaderState::kIdle);
        }
    });
}


template <typename ReadStream>
void AsioStream<ReadStream>::start()
{
    PcmStream::start();
    connect();
}


template <typename ReadStream>
void AsioStream<ReadStream>::stop()
{
    read_timer_.cancel();
    state_timer_.cancel();
    disconnect();
    PcmStream::stop();
}


template <typename ReadStream>
void AsioStream<ReadStream>::disconnect()
{
    if (stream_ && stream_->is_open())
        stream_->close();
    setState(ReaderState::kIdle);
}


template <typename ReadStream>
void AsioStream<ReadStream>::on_connect()
{
    if (!active_)
        return;
    first_ = true;
    tvEncodedChunk_ = std::chrono::steady_clock::now();
    do_read();
}


template <typename ReadStream>
void AsioStream<ReadStream>::do_read()
{
    if (!active_)
        return;

    // Reset the silence timer
    check_state(idle_threshold_ + chunk_duration_ms_);
    boost::asio::async_read(*stream_, boost::asio::buffer(chunk_->payload, chunk_->payloadSize),
                            [this, self = shared_from_this()](boost::system::error_code ec, std::size_t length) mutable
    {
        state_timer_.cancel();

        if (!active_)
            return;

        if (ec)
        {
            if (!hasLastError_ || ec != lastError_)
            {
                LOG(ERROR).tag("AsioStream") << "Error reading message in stream '" << getName() << "': " << ec.message() << ", length: " << length
                                         << ", ec: " << ec << "\n";
                lastError_ = ec;
                hasLastError_ = true;
            }
            disconnect();
            wait(read_timer_, 100ms, [this, self = shared_from_this()] { connect(); });
            return;
        }

        hasLastError_ = false;

        if (isSilent(*chunk_))
        {
            silence_ += chunk_duration_us_;
            if (silence_ >= idle_threshold_)
            {
                setState(ReaderState::kIdle);
                // Avoid overflow
                silence_ = idle_threshold_;
            }
        }
        else
        {
            silence_ = 0ms;
            setState(ReaderState::kPlaying);
        }

        // LOG(DEBUG).tag("AsioStream") << "Read: " << length << " bytes\n";
        // First read after connect. Set the initial read timestamp
        // the timestamp will be incremented after encoding,
        // since we do not know how much the encoder actually encoded

        // if (!first_)
        // {
        //     auto now = std::chrono::steady_clock::now();
        //     auto stream2systime_diff = now - tvEncodedChunk_;
        //     if (stream2systime_diff > chronos::sec(5) + chronos::msec(chunk_ms_))
        //     {
        //         LOG(WARNING).tag("AsioStream") << "Stream and system time out of sync: "
        //                                    << std::chrono::duration_cast<std::chrono::microseconds>(stream2systime_diff).count() / 1000.
        //                                    << " ms, resetting stream time.\n";
        //         first_ = true;
        //     }
        // }
        if (first_)
        {
            first_ = false;
            auto now = std::chrono::steady_clock::now();
            tvEncodedChunk_ = now - chunk_duration_ns_;
            nextTick_ = now;
        }

        chunkRead(*chunk_);
        nextTick_ += chunk_duration_ns_;
        auto currentTick = std::chrono::steady_clock::now();

        // Synchronize read to chunk_ms_
        if (nextTick_ >= currentTick)
        {
            read_timer_.expires_after(nextTick_ - currentTick);
            read_timer_.async_wait([this, self = shared_from_this()](const boost::system::error_code& ec)
            {
                if (ec)
                {
                    if (ec == boost::asio::error::operation_aborted)
                        return;
                    LOG(ERROR).tag("AsioStream") << "Error during async wait in stream '" << getName() << "': " << ec.message() << "\n";
                }
                else
                {
                    do_read();
                }
            });
            return;
        }
        // Read took longer, wait for the buffer to fill up
        else
        {
            resync(std::chrono::duration_cast<std::chrono::nanoseconds>(currentTick - nextTick_));
            first_ = true;
            wait(read_timer_, std::chrono::milliseconds(buffer_ms_), [this, self = shared_from_this()] { do_read(); });
            return;
        }
    });
}

} // namespace streamreader
