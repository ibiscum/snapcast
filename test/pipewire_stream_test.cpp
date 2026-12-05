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
#include "server/streamreader/pipewire_stream.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <cerrno>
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

} // namespace

namespace streamreader
{

class PipeWireStreamTestHarness
{
public:
    static void setRunning(PipeWireStream& stream, bool running)
    {
        stream.running_.store(running);
    }

    static bool isRunning(const PipeWireStream& stream)
    {
        return stream.running_.load();
    }

    static void onStateChanged(PipeWireStream& stream, pw_stream_state oldState, pw_stream_state newState)
    {
        PipeWireStream::on_state_changed(&stream, oldState, newState, nullptr);
    }

    static void onCoreError(PipeWireStream& stream, int res)
    {
        PipeWireStream::on_core_error(&stream, PW_ID_CORE, 0, res, "test");
    }
};

} // namespace streamreader

TEST_CASE("PipeWireStream transitions to not running on unconnected state")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("pipewire:///?name=test&codec=pcm&sampleformat=48000:16:2");

    auto stream = std::make_shared<streamreader::PipeWireStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);

    streamreader::PipeWireStreamTestHarness::setRunning(*stream, true);
    streamreader::PipeWireStreamTestHarness::onStateChanged(*stream, PW_STREAM_STATE_STREAMING, PW_STREAM_STATE_UNCONNECTED);
    CHECK_FALSE(streamreader::PipeWireStreamTestHarness::isRunning(*stream));
}


TEST_CASE("PipeWireStream keeps running when stream becomes streaming")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("pipewire:///?name=test&codec=pcm&sampleformat=48000:16:2");

    auto stream = std::make_shared<streamreader::PipeWireStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);

    streamreader::PipeWireStreamTestHarness::setRunning(*stream, true);
    streamreader::PipeWireStreamTestHarness::onStateChanged(*stream, PW_STREAM_STATE_CONNECTING, PW_STREAM_STATE_STREAMING);
    CHECK(streamreader::PipeWireStreamTestHarness::isRunning(*stream));
}


TEST_CASE("PipeWireStream core EPIPE error stops running")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("pipewire:///?name=test&codec=pcm&sampleformat=48000:16:2");

    auto stream = std::make_shared<streamreader::PipeWireStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);

    streamreader::PipeWireStreamTestHarness::setRunning(*stream, true);
    streamreader::PipeWireStreamTestHarness::onCoreError(*stream, -EPIPE);
    CHECK_FALSE(streamreader::PipeWireStreamTestHarness::isRunning(*stream));
}
