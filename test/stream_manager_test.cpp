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
#include "server/streamreader/stream_manager.hpp"
#include "throw_expectation.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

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

TEST_CASE("StreamManager removeStream removes stream and reports missing stream")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    streamreader::StreamManager manager(&listener, ioc, settings);

    manager.addStream("pipe:///tmp/snapcast-stream-manager-1?name=s1&codec=pcm&sampleformat=48000:16:2&mode=read",
                      streamreader::PcmStream::Source::config);
    manager.addStream("pipe:///tmp/snapcast-stream-manager-2?name=s2&codec=pcm&sampleformat=48000:16:2&mode=read",
                      streamreader::PcmStream::Source::config);
    REQUIRE(manager.getStreams().size() == 2);

    CHECK(manager.removeStream("s1"));
    CHECK(manager.getStreams().size() == 1);
    CHECK_FALSE(manager.removeStream("does-not-exist"));
}

TEST_CASE("StreamManager validates stream names")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    streamreader::StreamManager manager(&listener, ioc, settings);

    SNAPCAST_CHECK_THROWS_AS(
        manager.addStream("pipe:///tmp/snapcast-stream-manager-empty-name?codec=pcm&sampleformat=48000:16:2&mode=read",
                          streamreader::PcmStream::Source::config),
        SnapException);

    manager.addStream("pipe:///tmp/snapcast-stream-manager-duplicate?name=dup&codec=pcm&sampleformat=48000:16:2&mode=read",
                      streamreader::PcmStream::Source::config);
    SNAPCAST_CHECK_THROWS_AS(
        manager.addStream("pipe:///tmp/snapcast-stream-manager-duplicate2?name=dup&codec=pcm&sampleformat=48000:16:2&mode=read",
                          streamreader::PcmStream::Source::config),
        SnapException);
}

TEST_CASE("StreamManager getDefaultStream skips null codec and honors configured default source")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    settings.stream.default_source = "s2";
    streamreader::StreamManager manager(&listener, ioc, settings);

    manager.addStream("pipe:///tmp/snapcast-stream-manager-null?name=s0&codec=null&sampleformat=48000:16:2&mode=read",
                      streamreader::PcmStream::Source::config);
    manager.addStream("pipe:///tmp/snapcast-stream-manager-default?name=s2&codec=pcm&sampleformat=48000:16:2&mode=read",
                      streamreader::PcmStream::Source::config);
    manager.addStream("pipe:///tmp/snapcast-stream-manager-other?name=s3&codec=pcm&sampleformat=48000:16:2&mode=read",
                      streamreader::PcmStream::Source::config);

    const auto default_stream = manager.getDefaultStream();
    REQUIRE(default_stream != nullptr);
    CHECK(default_stream->getName() == "s2");
}

TEST_CASE("StreamManager default stream falls back to first non-null stream")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    settings.stream.default_source = "missing";
    streamreader::StreamManager manager(&listener, ioc, settings);

    manager.addStream("pipe:///tmp/snapcast-stream-manager-fallback-null?name=s0&codec=null&sampleformat=48000:16:2&mode=read",
                      streamreader::PcmStream::Source::config);
    manager.addStream("pipe:///tmp/snapcast-stream-manager-fallback-first?name=s1&codec=pcm&sampleformat=48000:16:2&mode=read",
                      streamreader::PcmStream::Source::config);
    manager.addStream("pipe:///tmp/snapcast-stream-manager-fallback-second?name=s2&codec=pcm&sampleformat=48000:16:2&mode=read",
                      streamreader::PcmStream::Source::config);

    const auto default_stream = manager.getDefaultStream();
    REQUIRE(default_stream != nullptr);
    CHECK(default_stream->getName() == "s1");
}

TEST_CASE("StreamManager getStream and toJson expose only standalone streams")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    streamreader::StreamManager manager(&listener, ioc, settings);

    manager.addStream("pipe:///tmp/snapcast-stream-manager-lookup-hidden?name=hidden&codec=null&sampleformat=48000:16:2&mode=read",
                      streamreader::PcmStream::Source::config);
    manager.addStream("pipe:///tmp/snapcast-stream-manager-lookup-main?name=main&codec=pcm&sampleformat=48000:16:2&mode=read",
                      streamreader::PcmStream::Source::config);

    REQUIRE(manager.getStream("main") != nullptr);
    CHECK(manager.getStream("main")->getName() == "main");
    CHECK(manager.getStream("does-not-exist") == nullptr);

    const auto as_json = manager.toJson();
    REQUIRE(as_json.is_array());
    REQUIRE(as_json.size() == 1);
    CHECK(as_json[0].at("id").get<std::string>() == "main");
}
