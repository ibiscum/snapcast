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
#include "server/streamreader/pcm_stream.hpp"
#include "common/snap_exception.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <memory>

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

class TestablePcmStream : public streamreader::PcmStream
{
public:
    using streamreader::PcmStream::PcmStream;
    using streamreader::PcmStream::onControlLog;
};

} // namespace

TEST_CASE("PcmStream onControlLog handles empty lines")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("pipe:///tmp/test?name=test&codec=pcm&sampleformat=48000:16:2");

    TestablePcmStream stream(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);

    REQUIRE_NOTHROW(stream.onControlLog(""));
    REQUIRE_NOTHROW(stream.onControlLog("\r"));
}


TEST_CASE("PcmStream constructor validates mandatory URI query parameters")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;

    CHECK_THROWS_AS(
        TestablePcmStream(&listener, ioc, settings, StreamUri("pipe:///tmp/test?name=test&sampleformat=48000:16:2"), streamreader::PcmStream::Source::config),
        SnapException);
    CHECK_THROWS_AS(
        TestablePcmStream(&listener, ioc, settings, StreamUri("pipe:///tmp/test?codec=pcm&sampleformat=48000:16:2"), streamreader::PcmStream::Source::config),
        SnapException);
    CHECK_THROWS_AS(
        TestablePcmStream(&listener, ioc, settings, StreamUri("pipe:///tmp/test?name=test&codec=pcm"), streamreader::PcmStream::Source::config),
        SnapException);
}


TEST_CASE("PcmStream start and stop update stream state")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("pipe:///tmp/test?name=test&codec=pcm&sampleformat=48000:16:2");

    TestablePcmStream stream(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);
    CHECK(stream.getState() == streamreader::ReaderState::kIdle);

    stream.start();
    CHECK(stream.getState() == streamreader::ReaderState::kIdle);

    stream.stop();
    CHECK(stream.getState() == streamreader::ReaderState::kIdle);
}
