/***
    This file is part of snapcast
    Copyright (C) 2014-2026  Johannes Pohl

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

// local headers
#include "server/streamreader/asio_stream.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include <boost/asio/ip/tcp.hpp>

// standard headers
#include <chrono>
#include <memory>


namespace
{

using namespace std::chrono_literals;

class TestPcmStreamListener : public streamreader::PcmStream::Listener
{
public:
    void onPropertiesChanged(const streamreader::PcmStream*, const Properties&) override {}
    void onStateChanged(const streamreader::PcmStream*, streamreader::ReaderState) override {}
    void onChunkRead(const streamreader::PcmStream*, const msg::PcmChunk&) override {}
    void onChunkEncoded(const streamreader::PcmStream*, std::shared_ptr<msg::PcmChunk>, double) override {}
    void onResync(const streamreader::PcmStream*, double) override {}
};

class TestAsioStream : public streamreader::AsioStream<boost::asio::ip::tcp::socket>
{
public:
    TestAsioStream(streamreader::PcmStream::Listener* pcmListener, boost::asio::io_context& ioc, const ServerSettings& server_settings, const StreamUri& uri,
                   streamreader::PcmStream::Source source)
        : streamreader::AsioStream<boost::asio::ip::tcp::socket>(pcmListener, ioc, server_settings, uri, source), connect_calls_(0)
    {
    }

    void triggerReadOnClosedSocket()
    {
        stream_ = std::make_unique<boost::asio::ip::tcp::socket>(strand_);
        do_read();
    }

    int connectCalls() const
    {
        return connect_calls_;
    }

    std::chrono::milliseconds idleThreshold() const
    {
        return idle_threshold_;
    }

    uint32_t bufferMs() const
    {
        return buffer_ms_;
    }

protected:
    void connect() override
    {
        ++connect_calls_;
    }

private:
    int connect_calls_;
};

} // namespace


TEST_CASE("AsioStream does not reconnect after stop when pending read fails")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("tcp://127.0.0.1:4953?name=test&codec=pcm&sampleformat=48000:16:2");

    auto stream = std::make_shared<TestAsioStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);

    stream->start();
    REQUIRE(stream->connectCalls() == 1);

    stream->triggerReadOnClosedSocket();
    stream->stop();
    ioc.run_for(250ms);

    CHECK(stream->connectCalls() == 1);
}


TEST_CASE("AsioStream uses default timing parameters")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("tcp://127.0.0.1:4953?name=test&codec=pcm&sampleformat=48000:16:2");

    auto stream = std::make_shared<TestAsioStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);

    CHECK(stream->idleThreshold() == 100ms);
    CHECK(stream->bufferMs() == 50);
}


TEST_CASE("AsioStream applies URI timing overrides and validation")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("tcp://127.0.0.1:4953?name=test&codec=pcm&sampleformat=48000:16:2&idle_threshold=1&buffer_ms=invalid");

    auto stream = std::make_shared<TestAsioStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);

    CHECK(stream->idleThreshold() == 10ms);
    CHECK(stream->bufferMs() == 50);
}


TEST_CASE("AsioStream rejects negative buffer_ms values and keeps default")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("tcp://127.0.0.1:4953?name=test&codec=pcm&sampleformat=48000:16:2&buffer_ms=-1");

    auto stream = std::make_shared<TestAsioStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);

    CHECK(stream->bufferMs() == 50);
}
