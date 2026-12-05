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
#include "server/streamreader/meta_stream.hpp"
#include "throw_expectation.hpp"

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

class FakeSourceStream : public streamreader::PcmStream
{
public:
    FakeSourceStream(streamreader::PcmStream::Listener* pcmListener, boost::asio::io_context& ioc, const ServerSettings& server_settings, const StreamUri& uri)
        : streamreader::PcmStream(pcmListener, ioc, server_settings, uri, streamreader::PcmStream::Source::config)
    {
    }

    void setStateForTest(streamreader::ReaderState state)
    {
        setState(state);
    }

    void setPropertiesForTest(const Properties& properties)
    {
        setProperties(properties);
    }
};

} // namespace

TEST_CASE("MetaStream stays idle after stop even if source stream changes state")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;

    auto stream1 =
        std::make_shared<FakeSourceStream>(&listener, ioc, settings, StreamUri("pipe:///tmp/s1?name=s1&codec=pcm&sampleformat=48000:16:2"));
    auto stream2 =
        std::make_shared<FakeSourceStream>(&listener, ioc, settings, StreamUri("pipe:///tmp/s2?name=s2&codec=pcm&sampleformat=48000:16:2"));

    std::vector<std::shared_ptr<streamreader::PcmStream>> streams{stream1, stream2};
    auto meta = std::make_shared<streamreader::MetaStream>(&listener, streams, ioc, settings,
                                                            StreamUri("meta:///s1/s2?name=meta&codec=pcm&sampleformat=48000:16:2"),
                                                            streamreader::PcmStream::Source::config);

    meta->start();
    stream1->setStateForTest(streamreader::ReaderState::kPlaying);
    CHECK(meta->getState() == streamreader::ReaderState::kPlaying);

    meta->stop();
    CHECK(meta->getState() == streamreader::ReaderState::kIdle);

    stream2->setStateForTest(streamreader::ReaderState::kPlaying);
    CHECK(meta->getState() == streamreader::ReaderState::kIdle);
}


TEST_CASE("MetaStream constructor rejects unknown stream names in URI path")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;

    auto stream1 =
        std::make_shared<FakeSourceStream>(&listener, ioc, settings, StreamUri("pipe:///tmp/s1?name=s1&codec=pcm&sampleformat=48000:16:2"));
    std::vector<std::shared_ptr<streamreader::PcmStream>> streams{stream1};

    SNAPCAST_CHECK_THROWS_AS(
        std::make_shared<streamreader::MetaStream>(&listener, streams, ioc, settings,
                                                   StreamUri("meta:///s1/missing?name=meta&codec=pcm&sampleformat=48000:16:2"),
                                                   streamreader::PcmStream::Source::config),
        SnapException);
}


TEST_CASE("MetaStream forwards properties from active stream and ignores inactive streams after stop")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;

    auto stream1 =
        std::make_shared<FakeSourceStream>(&listener, ioc, settings, StreamUri("pipe:///tmp/s1?name=s1&codec=pcm&sampleformat=48000:16:2"));
    auto stream2 =
        std::make_shared<FakeSourceStream>(&listener, ioc, settings, StreamUri("pipe:///tmp/s2?name=s2&codec=pcm&sampleformat=48000:16:2"));

    std::vector<std::shared_ptr<streamreader::PcmStream>> streams{stream1, stream2};
    auto meta = std::make_shared<streamreader::MetaStream>(&listener, streams, ioc, settings,
                                                            StreamUri("meta:///s1/s2?name=meta&codec=pcm&sampleformat=48000:16:2"),
                                                            streamreader::PcmStream::Source::config);

    meta->start();
    stream1->setStateForTest(streamreader::ReaderState::kPlaying);

    Properties active_props;
    active_props.can_play = true;
    active_props.volume = 11;
    stream1->setPropertiesForTest(active_props);
    REQUIRE(meta->getProperties().volume.has_value());
    CHECK(*meta->getProperties().volume == 11);

    Properties inactive_props;
    inactive_props.can_play = true;
    inactive_props.volume = 77;
    stream2->setPropertiesForTest(inactive_props);
    CHECK(*meta->getProperties().volume == 11);

    meta->stop();
    Properties after_stop_props;
    after_stop_props.can_play = true;
    after_stop_props.volume = 99;
    stream1->setPropertiesForTest(after_stop_props);
    CHECK(*meta->getProperties().volume == 11);
}
