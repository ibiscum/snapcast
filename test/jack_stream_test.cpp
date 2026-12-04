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
#include "server/streamreader/jack_stream.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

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

class JackStreamTestHarness
{
public:
    static bool hasClient(const streamreader::JackStream& stream)
    {
        return stream.client_ != nullptr;
    }

    static void onJackShutdown(streamreader::JackStream& stream)
    {
        stream.onJackShutdown();
    }

    static bool hasPendingReconnect(const streamreader::JackStream& stream)
    {
        return stream.read_timer_.expiry() > (std::chrono::steady_clock::now() + 10ms);
    }
};

std::shared_ptr<streamreader::JackStream> makeJackStream(boost::asio::io_context& ioc, TestPcmStreamListener& listener)
{
    ServerSettings settings;
    StreamUri uri("jack:///?name=test&codec=pcm&sampleformat=48000:16:2");
    return std::make_shared<streamreader::JackStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);
}

} // namespace

TEST_CASE("JackStream initializes with null client")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    const auto stream = makeJackStream(ioc, listener);

    CHECK_FALSE(JackStreamTestHarness::hasClient(*stream));
}

TEST_CASE("JackStream ignores shutdown callback when inactive")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    auto stream = makeJackStream(ioc, listener);

    stream->stop();
    JackStreamTestHarness::onJackShutdown(*stream);

    CHECK_FALSE(JackStreamTestHarness::hasPendingReconnect(*stream));
}
