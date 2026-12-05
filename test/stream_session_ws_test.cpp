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
#include "server/stream_session_ws.hpp"

// 3rd party headers
#include <boost/asio/ip/address_v4.hpp>
#include <boost/beast/websocket/stream.hpp>
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <chrono>

namespace
{

class TestReceiver : public StreamMessageReceiver
{
public:
    void onMessageReceived(const std::shared_ptr<StreamSession>&, const msg::BaseMessage&, char*) override
    {
        ++message_count;
    }

    void onDisconnect(StreamSession*) override
    {
        ++disconnect_count;
    }

    int message_count{0};
    int disconnect_count{0};
};

struct WebsocketPair
{
    websocket::stream<tcp_socket> client_ws;
    websocket::stream<tcp_socket> server_ws;
};

WebsocketPair create_websocket_pair(boost::asio::io_context& ioc)
{
    boost::asio::ip::tcp::acceptor acceptor(ioc, {boost::asio::ip::address_v4::loopback(), 0});
    boost::asio::ip::tcp::socket client_socket(ioc);
    client_socket.connect(acceptor.local_endpoint());
    boost::asio::ip::tcp::socket server_socket(ioc);
    acceptor.accept(server_socket);

    websocket::stream<tcp_socket> client_ws(std::move(client_socket));
    websocket::stream<tcp_socket> server_ws(std::move(server_socket));

    bool accepted = false;
    bool handshaked = false;
    server_ws.async_accept([&](boost::system::error_code ec)
    {
        REQUIRE_FALSE(ec);
        accepted = true;
    });
    client_ws.async_handshake("127.0.0.1", "/stream", [&](boost::system::error_code ec)
    {
        REQUIRE_FALSE(ec);
        handshaked = true;
    });
    ioc.run();
    REQUIRE(accepted);
    REQUIRE(handshaked);
    ioc.restart();

    return {std::move(client_ws), std::move(server_ws)};
}

} // namespace

TEST_CASE("StreamSessionWebsocket stop during pending read does not trigger disconnect callback")
{
    boost::asio::io_context ioc;
    auto pair = create_websocket_pair(ioc);

    ServerSettings settings;
    TestReceiver receiver;
    auto session = std::make_shared<StreamSessionWebsocket>(&receiver, settings, std::move(pair.server_ws));
    session->start();
    session->stop();

    ioc.run_for(std::chrono::milliseconds(100));

    CHECK(receiver.disconnect_count == 0);
    CHECK(receiver.message_count == 0);
}

TEST_CASE("StreamSessionWebsocket disconnects on short frame")
{
    boost::asio::io_context ioc;
    auto pair = create_websocket_pair(ioc);

    ServerSettings settings;
    TestReceiver receiver;
    auto session = std::make_shared<StreamSessionWebsocket>(&receiver, settings, std::move(pair.server_ws));
    session->start();

    boost::system::error_code write_ec;
    pair.client_ws.write(boost::asio::buffer(std::string("x")), write_ec);
    REQUIRE_FALSE(write_ec);

    ioc.run_for(std::chrono::milliseconds(200));

    CHECK(receiver.disconnect_count == 1);
    CHECK(receiver.message_count == 0);

    session->stop();
}
