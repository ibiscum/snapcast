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
#include "server/streamreader/tcp_stream.hpp"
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

TEST_CASE("TcpStream rejects invalid mode")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("tcp://127.0.0.1?name=test&codec=pcm&sampleformat=48000:16:2&mode=invalid");

    SNAPCAST_CHECK_THROWS_AS(
        std::make_shared<streamreader::TcpStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config), SnapException);
}

TEST_CASE("TcpStream rejects invalid host address")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("tcp://not-a-valid-address?name=test&codec=pcm&sampleformat=48000:16:2&mode=client");

    SNAPCAST_CHECK_THROWS_AS(
        std::make_shared<streamreader::TcpStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config), SnapException);
}


TEST_CASE("TcpStream rejects missing host address")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("tcp://?name=test&codec=pcm&sampleformat=48000:16:2&mode=client");

    SNAPCAST_CHECK_THROWS_AS(
        std::make_shared<streamreader::TcpStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config), SnapException);
}


TEST_CASE("TcpStream tolerates invalid query port by keeping parsed endpoint port")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("tcp://127.0.0.1:41234?name=test&codec=pcm&sampleformat=48000:16:2&mode=client&port=not-a-number");

    REQUIRE_NOTHROW(std::make_shared<streamreader::TcpStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config));
}

TEST_CASE("TcpStream rejects out-of-range query port")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("tcp://127.0.0.1?name=test&codec=pcm&sampleformat=48000:16:2&mode=client&port=70000");

    SNAPCAST_CHECK_THROWS_AS(
        std::make_shared<streamreader::TcpStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config), SnapException);
}
