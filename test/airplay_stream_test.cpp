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
#include "server/streamreader/airplay_stream.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <sys/stat.h>
#include <unistd.h>


namespace streamreader
{

class AirplayStreamTestHarness
{
public:
    static void setPipePath(AirplayStream& stream, std::string path)
    {
        stream.pipePath_ = std::move(path);
    }

    static bool hasOpenPipeFd(const AirplayStream& stream)
    {
        return stream.pipe_fd_ && stream.pipe_fd_->is_open();
    }

    static void pipeReadLine(AirplayStream& stream)
    {
        stream.pipeReadLine();
    }

    static size_t port(const AirplayStream& stream)
    {
        return stream.port_;
    }

    static const std::string& pipePath(const AirplayStream& stream)
    {
        return stream.pipePath_;
    }

    static const std::string& params(const AirplayStream& stream)
    {
        return stream.params_;
    }

    static void onStderrMsg(AirplayStream& stream, const std::string& line)
    {
        stream.onStderrMsg(line);
    }

#ifdef HAS_EXPAT
    static int parse(AirplayStream& stream, const std::string& line)
    {
        return stream.parse(line);
    }
#endif
};

} // namespace streamreader

namespace
{

class TestPcmStreamListener : public streamreader::PcmStream::Listener
{
public:
    void onPropertiesChanged(const streamreader::PcmStream*, const Properties& properties) override
    {
        ++property_update_count;
        last_properties = properties;
    }
    void onStateChanged(const streamreader::PcmStream*, streamreader::ReaderState) override {}
    void onChunkRead(const streamreader::PcmStream*, const msg::PcmChunk&) override {}
    void onChunkEncoded(const streamreader::PcmStream*, std::shared_ptr<msg::PcmChunk>, double) override {}
    void onResync(const streamreader::PcmStream*, double) override {}

    size_t property_update_count{0};
    std::optional<Properties> last_properties{};
};

std::shared_ptr<streamreader::AirplayStream> makeAirplayStream(boost::asio::io_context& ioc, TestPcmStreamListener& listener)
{
    ServerSettings settings;
    StreamUri uri("airplay:///shairport-sync?name=test&codec=pcm&sampleformat=48000:16:2&port=5000");
    return std::make_shared<streamreader::AirplayStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);
}

std::filesystem::path makeTempPath(const char* suffix)
{
    auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::filesystem::temp_directory_path() / ("snapcast-airplay-test-" + std::to_string(getpid()) + "-" + std::to_string(now) + suffix);
}

class TempPathGuard
{
public:
    explicit TempPathGuard(std::filesystem::path path) : path_(std::move(path)) {}

    ~TempPathGuard()
    {
        if (std::filesystem::exists(path_))
            std::filesystem::remove(path_);
    }

    [[nodiscard]] const std::filesystem::path& path() const
    {
        return path_;
    }

private:
    std::filesystem::path path_;
};

} // namespace


TEST_CASE("AirplayStream keeps pipe descriptor closed when metadata pipe is missing")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    auto stream = makeAirplayStream(ioc, listener);

    const auto missingPipePath = makeTempPath(".missing");
    streamreader::AirplayStreamTestHarness::setPipePath(*stream, missingPipePath.string());

    REQUIRE_NOTHROW(streamreader::AirplayStreamTestHarness::pipeReadLine(*stream));
    CHECK_FALSE(streamreader::AirplayStreamTestHarness::hasOpenPipeFd(*stream));

    stream->stop();
    ioc.poll();
}


TEST_CASE("AirplayStream opens descriptor for existing metadata pipe")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    auto stream = makeAirplayStream(ioc, listener);

    const TempPathGuard fifoPath(makeTempPath(".fifo"));
    REQUIRE(mkfifo(fifoPath.path().c_str(), 0600) == 0);

    streamreader::AirplayStreamTestHarness::setPipePath(*stream, fifoPath.path().string());
    REQUIRE_NOTHROW(streamreader::AirplayStreamTestHarness::pipeReadLine(*stream));
    CHECK(streamreader::AirplayStreamTestHarness::hasOpenPipeFd(*stream));

    stream->stop();
    ioc.poll();
}

TEST_CASE("AirplayStream stop closes descriptor and removes metadata pipe")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    auto stream = makeAirplayStream(ioc, listener);

    const auto fifoPath = makeTempPath(".fifo");
    REQUIRE(mkfifo(fifoPath.c_str(), 0600) == 0);

    streamreader::AirplayStreamTestHarness::setPipePath(*stream, fifoPath.string());
    REQUIRE_NOTHROW(streamreader::AirplayStreamTestHarness::pipeReadLine(*stream));
    REQUIRE(streamreader::AirplayStreamTestHarness::hasOpenPipeFd(*stream));

    stream->stop();
    ioc.poll();

    CHECK_FALSE(streamreader::AirplayStreamTestHarness::hasOpenPipeFd(*stream));
    CHECK_FALSE(std::filesystem::exists(fifoPath));
}

TEST_CASE("AirplayStream updates port, pipe path and params after shairport port conflict")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    auto stream = makeAirplayStream(ioc, listener);

    const auto oldPort = streamreader::AirplayStreamTestHarness::port(*stream);
    const auto oldPipePath = streamreader::AirplayStreamTestHarness::pipePath(*stream);
    const auto oldParams = streamreader::AirplayStreamTestHarness::params(*stream);

    streamreader::AirplayStreamTestHarness::onStderrMsg(*stream, "Is another instance of Shairport Sync running on this device");

    const auto newPort = streamreader::AirplayStreamTestHarness::port(*stream);
    const auto newPipePath = streamreader::AirplayStreamTestHarness::pipePath(*stream);
    const auto newParams = streamreader::AirplayStreamTestHarness::params(*stream);

    CHECK(newPort == oldPort + 1);
    CHECK(newPipePath != oldPipePath);
    CHECK(newParams != oldParams);
    CHECK(newParams.find("--port=" + std::to_string(newPort)) != std::string::npos);
    CHECK(newParams.find("--metadata-pipename=" + newPipePath) != std::string::npos);
}

TEST_CASE("AirplayStream keeps params unchanged for unrelated stderr lines")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    auto stream = makeAirplayStream(ioc, listener);

    const auto oldPort = streamreader::AirplayStreamTestHarness::port(*stream);
    const auto oldPipePath = streamreader::AirplayStreamTestHarness::pipePath(*stream);
    const auto oldParams = streamreader::AirplayStreamTestHarness::params(*stream);

    streamreader::AirplayStreamTestHarness::onStderrMsg(*stream, "just an informational line");

    CHECK(streamreader::AirplayStreamTestHarness::port(*stream) == oldPort);
    CHECK(streamreader::AirplayStreamTestHarness::pipePath(*stream) == oldPipePath);
    CHECK(streamreader::AirplayStreamTestHarness::params(*stream) == oldParams);
}

#ifdef HAS_EXPAT
TEST_CASE("AirplayStream metadata parser appends split character data correctly")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    auto stream = makeAirplayStream(ioc, listener);

    REQUIRE(streamreader::AirplayStreamTestHarness::parse(*stream, "<item><type>636f7265</type><code>6d696e6d</code><data>Par") == XML_STATUS_OK);
    REQUIRE(streamreader::AirplayStreamTestHarness::parse(*stream, "tial Title</data></item>") == XML_STATUS_OK);
    REQUIRE(streamreader::AirplayStreamTestHarness::parse(*stream, "<item><type>73736e63</type><code>6d64656e</code></item>") == XML_STATUS_OK);

    REQUIRE(listener.property_update_count == 1);
    REQUIRE(listener.last_properties.has_value());
    REQUIRE(listener.last_properties->metadata.has_value());
    REQUIRE(listener.last_properties->metadata->title.has_value());
    CHECK(*listener.last_properties->metadata->title == "Partial Title");

    stream->stop();
}

TEST_CASE("AirplayStream metadata parser ignores invalid hex tags")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    auto stream = makeAirplayStream(ioc, listener);

    REQUIRE(streamreader::AirplayStreamTestHarness::parse(*stream, "<item><type>zzzzzzzz</type><code>6d696e6d</code><data>Ignored</data></item>") == XML_STATUS_OK);
    REQUIRE(streamreader::AirplayStreamTestHarness::parse(*stream, "<item><type>73736e63</type><code>6d64656e</code></item>") == XML_STATUS_OK);

    CHECK(listener.property_update_count == 0);
    CHECK_FALSE(listener.last_properties.has_value());

    stream->stop();
}

TEST_CASE("AirplayStream metadata parser tolerates unknown tags")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    auto stream = makeAirplayStream(ioc, listener);

    REQUIRE(streamreader::AirplayStreamTestHarness::parse(*stream, "<unknown>value</unknown>") == XML_STATUS_OK);
    CHECK(listener.property_update_count == 0);

    stream->stop();
}
#endif
