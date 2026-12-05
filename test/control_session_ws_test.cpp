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
#include "server/control_session_ws.hpp"

// 3rd party headers
#include <boost/beast/core/flat_buffer.hpp>
#include <boost/beast/core/buffers_to_string.hpp>
#include <boost/beast/websocket/stream.hpp>
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <chrono>

namespace
{

class TestReceiver : public ControlMessageReceiver
{
public:
    void onMessageReceived(std::shared_ptr<ControlSession>, const std::string& message, const ResponseHandler& response_handler) override
    {
        last_message = message;
        response_handler(response);
    }

    void onNewSession(std::shared_ptr<ControlSession>) override {}
    void onNewSession(std::shared_ptr<StreamSession>) override {}

    std::string response{"pong"};
    std::string last_message;
};

} // namespace

TEST_CASE("ControlSessionWebsocket receives messages and sends responses")
{
    boost::asio::io_context ioc;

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
    client_ws.async_handshake("127.0.0.1", "/jsonrpc", [&](boost::system::error_code ec)
    {
        REQUIRE_FALSE(ec);
        handshaked = true;
    });
    ioc.run();
    REQUIRE(accepted);
    REQUIRE(handshaked);

    ioc.restart();

    ServerSettings settings;
    TestReceiver receiver;
    auto session = std::make_shared<ControlSessionWebsocket>(&receiver, std::move(server_ws), settings);
    session->start();

    boost::system::error_code write_ec;
    client_ws.write(boost::asio::buffer(std::string("ping")), write_ec);
    REQUIRE_FALSE(write_ec);

    ioc.run_for(std::chrono::milliseconds(100));
    CHECK(receiver.last_message == "ping");

    bool got_response = false;
    boost::beast::flat_buffer read_buffer;
    client_ws.async_read(read_buffer, [&](boost::system::error_code ec, std::size_t)
    {
        REQUIRE_FALSE(ec);
        got_response = true;
    });
    ioc.run_for(std::chrono::milliseconds(200));
    REQUIRE(got_response);
    CHECK(boost::beast::buffers_to_string(read_buffer.data()) == "pong");

    session->stop();
}
