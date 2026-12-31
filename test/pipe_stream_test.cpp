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
#include "common/snap_exception.hpp"
#include "server/streamreader/pipe_stream.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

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

class TestPipeStream : public streamreader::PipeStream
{
public:
    using streamreader::PipeStream::PipeStream;
    using streamreader::PipeStream::connect;

    bool hasPendingRetry() const
    {
        return read_timer_.expiry() > (std::chrono::steady_clock::now() + 10ms);
    }
};

} // namespace

TEST_CASE("PipeStream connect is a no-op while inactive")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("pipe:///tmp/snapcast-missing-fifo?name=test&codec=pcm&sampleformat=48000:16:2&mode=read");

    TestPipeStream stream(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);
    stream.connect();

    CHECK_FALSE(stream.hasPendingRetry());
}


TEST_CASE("PipeStream constructor rejects invalid mode")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;

    CHECK_THROWS_AS(
        TestPipeStream(&listener, ioc, settings, StreamUri("pipe:///tmp/snapcast-invalid-mode?name=test&codec=pcm&sampleformat=48000:16:2&mode=invalid"),
                       streamreader::PcmStream::Source::config),
        SnapException);
}

TEST_CASE("PipeStream constructor rejects non-positive pipe_size")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;

    CHECK_THROWS_AS(
        TestPipeStream(&listener, ioc, settings, StreamUri("pipe:///tmp/snapcast-pipe-size-invalid?name=test&codec=pcm&sampleformat=48000:16:2&mode=read&pipe_size=0"),
                       streamreader::PcmStream::Source::config),
        SnapException);
}

TEST_CASE("PipeStream constructor accepts positive pipe_size")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;

    CHECK_NOTHROW(
        TestPipeStream(&listener, ioc, settings, StreamUri("pipe:///tmp/snapcast-pipe-size-valid?name=test&codec=pcm&sampleformat=48000:16:2&mode=read&pipe_size=65536"),
                       streamreader::PcmStream::Source::config));
}


TEST_CASE("PipeStream schedules reconnect retry when active and fifo is missing")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("pipe:///tmp/snapcast-missing-fifo-active?name=test&codec=pcm&sampleformat=48000:16:2&mode=read");

    auto stream = std::make_shared<TestPipeStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);
    stream->start();

    CHECK(stream->hasPendingRetry());
    stream->stop();
}


TEST_CASE("PipeStream create mode restores process umask and creates FIFO")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;

    const std::string fifo_path = "/tmp/snapcast-pipe-stream-test-" + std::to_string(::getpid()) + "-" +
                                  std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::filesystem::remove(fifo_path);

    const mode_t original_umask = umask(0027);
    {
        StreamUri uri("pipe://" + fifo_path + "?name=test&codec=pcm&sampleformat=48000:16:2&mode=create");
        TestPipeStream stream(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);
    }

    struct stat fifo_stat{};
    REQUIRE(::stat(fifo_path.c_str(), &fifo_stat) == 0);
    CHECK(S_ISFIFO(fifo_stat.st_mode));

    const mode_t umask_after = umask(original_umask);
    CHECK(umask_after == 0027);

    std::filesystem::remove(fifo_path);
}


TEST_CASE("PipeStream defaults to create mode when mode is omitted")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;

    const std::string fifo_path = "/tmp/snapcast-pipe-stream-default-mode-test-" + std::to_string(::getpid()) + "-" +
                                  std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::filesystem::remove(fifo_path);

    const mode_t original_umask = umask(0027);
    {
        StreamUri uri("pipe://" + fifo_path + "?name=test&codec=pcm&sampleformat=48000:16:2");
        TestPipeStream stream(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);
    }

    struct stat fifo_stat{};
    REQUIRE(::stat(fifo_path.c_str(), &fifo_stat) == 0);
    CHECK(S_ISFIFO(fifo_stat.st_mode));

    const mode_t umask_after = umask(original_umask);
    CHECK(umask_after == 0027);

    std::filesystem::remove(fifo_path);
}


TEST_CASE("PipeStream create mode tolerates pre-existing FIFO")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;

    const std::string fifo_path = "/tmp/snapcast-pipe-stream-existing-fifo-test-" + std::to_string(::getpid()) + "-" +
                                  std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::filesystem::remove(fifo_path);

    REQUIRE(::mkfifo(fifo_path.c_str(), 0666) == 0);

    CHECK_NOTHROW([&]()
    {
        StreamUri uri("pipe://" + fifo_path + "?name=test&codec=pcm&sampleformat=48000:16:2&mode=create");
        TestPipeStream stream(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);
    }());

    std::filesystem::remove(fifo_path);
}
