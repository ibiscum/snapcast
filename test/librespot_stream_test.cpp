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
#include "server/streamreader/librespot_stream.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include "throw_expectation.hpp"

// standard headers
#include <cmath>
#include <memory>

class TestPcmStreamListener : public streamreader::PcmStream::Listener
{
public:
    void onPropertiesChanged(const streamreader::PcmStream*, const Properties&) override {}
    void onStateChanged(const streamreader::PcmStream*, streamreader::ReaderState) override {}
    void onChunkRead(const streamreader::PcmStream*, const msg::PcmChunk&) override {}
    void onChunkEncoded(const streamreader::PcmStream*, std::shared_ptr<msg::PcmChunk>, double) override {}
    void onResync(const streamreader::PcmStream*, double) override {}
};

namespace streamreader
{

class LibrespotStreamTestHarness
{
public:
    static void onStderrMsg(LibrespotStream& stream, const std::string& line)
    {
        stream.onStderrMsg(line);
    }
};

} // namespace streamreader

namespace
{

std::shared_ptr<streamreader::LibrespotStream> makeLibrespotStream(boost::asio::io_context& ioc, TestPcmStreamListener& listener, const StreamUri& uri)
{
    ServerSettings settings;
    return std::make_shared<streamreader::LibrespotStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);
}

} // namespace

TEST_CASE("LibrespotStream masks credentials in stream URI")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    const StreamUri uri("spotify:///librespot?name=Spotify&codec=pcm&sampleformat=48000:16:2&username=user&password=secret");
    const auto stream = makeLibrespotStream(ioc, listener, uri);

    CHECK(stream->getUri().getQuery("username", "") == "xxx");
    CHECK(stream->getUri().getQuery("password", "") == "xxx");
}

TEST_CASE("LibrespotStream rejects partial credentials")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    const StreamUri uri("spotify:///librespot?name=Spotify&codec=pcm&sampleformat=48000:16:2&username=user");

    SNAPCAST_CHECK_THROWS_AS(makeLibrespotStream(ioc, listener, uri), SnapException);
}

TEST_CASE("LibrespotStream rejects password without username")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    const StreamUri uri("spotify:///librespot?name=Spotify&codec=pcm&sampleformat=48000:16:2&password=secret");

    SNAPCAST_CHECK_THROWS_AS(makeLibrespotStream(ioc, listener, uri), SnapException);
}

TEST_CASE("LibrespotStream parses metadata including artist from stderr")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    const StreamUri uri("spotify:///librespot?name=Spotify&codec=pcm&sampleformat=48000:16:2");
    const auto stream = makeLibrespotStream(ioc, listener, uri);

    streamreader::LibrespotStreamTestHarness::onStderrMsg(
        *stream, "[2026-10-19T13:20:14Z INFO  librespot_playback::player] <Sugar Man> from <Rodríguez> (229413 ms) loaded");

    const auto& metadata = stream->getProperties().metadata;
    REQUIRE(metadata.has_value());
    CHECK(metadata->title == "Sugar Man");
    REQUIRE(metadata->artist.has_value());
    REQUIRE(metadata->artist->size() == 1);
    CHECK(metadata->artist->at(0) == "Rodríguez");
    REQUIRE(metadata->duration.has_value());
    CHECK(std::abs(*metadata->duration - 229.413f) < 0.0001);
}

TEST_CASE("LibrespotStream parses metadata without artist segment")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    const StreamUri uri("spotify:///librespot?name=Spotify&codec=pcm&sampleformat=48000:16:2");
    const auto stream = makeLibrespotStream(ioc, listener, uri);

    streamreader::LibrespotStreamTestHarness::onStderrMsg(*stream, "[2026-10-19T13:20:14Z INFO  librespot_playback::player] <Tunnel> (229413 ms) loaded");

    const auto& metadata = stream->getProperties().metadata;
    REQUIRE(metadata.has_value());
    CHECK(metadata->title == "Tunnel");
    CHECK_FALSE(metadata->artist.has_value());
    REQUIRE(metadata->duration.has_value());
    CHECK(std::abs(*metadata->duration - 229.413f) < 0.0001);
}
