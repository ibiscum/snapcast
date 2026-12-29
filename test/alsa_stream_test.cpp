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
#include "server/streamreader/alsa_stream.hpp"
#include "common/snap_exception.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include "throw_expectation.hpp"

// standard headers
#include <memory>


namespace streamreader
{

class AlsaStreamTestHarness
{
public:
    static void doRead(AlsaStream& stream)
    {
        stream.do_read();
    }

    static const std::string& device(const AlsaStream& stream)
    {
        return stream.device_;
    }

    static bool sendSilence(const AlsaStream& stream)
    {
        return stream.send_silence_;
    }

    static std::chrono::milliseconds idleThreshold(const AlsaStream& stream)
    {
        return stream.idle_threshold_;
    }
};

} // namespace streamreader

namespace
{

class TestPcmStreamListener : public streamreader::PcmStream::Listener
{
public:
    void onPropertiesChanged(const streamreader::PcmStream*, const Properties&) override {}
    void onStateChanged(const streamreader::PcmStream*, streamreader::ReaderState) override {}
    void onChunkRead(const streamreader::PcmStream*, const msg::PcmChunk&) override {}
    void onChunkEncoded(const streamreader::PcmStream*, std::shared_ptr<msg::PcmChunk>, double) override {}
    void onResync(const streamreader::PcmStream*, double) override {}
};

} // namespace


TEST_CASE("AlsaStream do_read is a no-op while inactive")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("alsa:///?name=test&codec=pcm&sampleformat=48000:16:2");
    auto stream = std::make_shared<streamreader::AlsaStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);

    REQUIRE_NOTHROW(streamreader::AlsaStreamTestHarness::doRead(*stream));
    CHECK(stream->getState() == streamreader::ReaderState::kIdle);
}


TEST_CASE("AlsaStream uses default capture settings when URI parameters are absent")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("alsa:///?name=test&codec=pcm&sampleformat=48000:16:2");
    auto stream = std::make_shared<streamreader::AlsaStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);

    CHECK(streamreader::AlsaStreamTestHarness::device(*stream) == "hw:0");
    CHECK_FALSE(streamreader::AlsaStreamTestHarness::sendSilence(*stream));
    CHECK(streamreader::AlsaStreamTestHarness::idleThreshold(*stream) == std::chrono::milliseconds(100));
}


TEST_CASE("AlsaStream applies URI overrides and clamps idle threshold minimum")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("alsa:///?name=test&codec=pcm&sampleformat=48000:16:2&device=hw:2,0&send_silence=true&idle_threshold=1");
    auto stream = std::make_shared<streamreader::AlsaStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);

    CHECK(streamreader::AlsaStreamTestHarness::device(*stream) == "hw:2,0");
    CHECK(streamreader::AlsaStreamTestHarness::sendSilence(*stream));
    CHECK(streamreader::AlsaStreamTestHarness::idleThreshold(*stream) == std::chrono::milliseconds(10));
}


TEST_CASE("AlsaStream rejects malformed idle_threshold values")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("alsa:///?name=test&codec=pcm&sampleformat=48000:16:2&idle_threshold=100ms");

    SNAPCAST_REQUIRE_THROWS_AS(std::make_shared<streamreader::AlsaStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config),
                               SnapException);
}
