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
#include "server/stream_server.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

namespace
{

class TestReceiver : public StreamMessageReceiver
{
public:
    void onMessageReceived(const std::shared_ptr<StreamSession>&, const msg::BaseMessage&, char*) override {}
    void onDisconnect(StreamSession*) override {}
};

class TestStreamSession : public StreamSession
{
public:
    TestStreamSession(boost::asio::io_context& io_context, StreamMessageReceiver* receiver)
        : StreamSession(io_context.get_executor(), ServerSettings{}, receiver)
    {
    }

    std::string getIP() override
    {
        return "127.0.0.1";
    }

    void start() override {}

    void stop() override
    {
        stopped = true;
    }

    bool stopped{false};

protected:
    void sendAsync(const shared_const_buffer&, WriteHandler&& handler) override
    {
        if (handler)
            handler({}, 0);
    }
};

} // namespace

TEST_CASE("StreamServer stop clears session lookup registry")
{
    boost::asio::io_context io_context;
    ServerSettings settings;
    TestReceiver receiver;
    StreamServer server(io_context, settings, &receiver);

    auto session = std::make_shared<TestStreamSession>(io_context, nullptr);
    session->clientId = "client-a";
    server.addSession(session);
    REQUIRE(server.getStreamSession("client-a") != nullptr);

    server.stop();

    CHECK(session->stopped);
    CHECK(server.getStreamSession("client-a") == nullptr);
}
