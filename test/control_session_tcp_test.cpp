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
#include "server/control_session_tcp.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include <boost/asio/read_until.hpp>
#include <boost/asio/write.hpp>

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

    std::string response{"ok"};
    std::string last_message;
};

} // namespace

TEST_CASE("ControlSessionTcp trims CRLF and writes response")
{
    boost::asio::io_context ioc;

    tcp::acceptor acceptor(ioc, {boost::asio::ip::address_v4::loopback(), 0});
    tcp::socket client_socket(ioc);
    client_socket.connect(acceptor.local_endpoint());
    tcp::socket server_socket(ioc);
    acceptor.accept(server_socket);

    ServerSettings settings;
    TestReceiver receiver;
    auto session = std::make_shared<ControlSessionTcp>(&receiver, std::move(server_socket), settings);
    session->start();

    boost::asio::write(client_socket, boost::asio::buffer(std::string("hello\r\n")));
    ioc.run_for(std::chrono::milliseconds(100));

    CHECK(receiver.last_message == "hello");

    std::string response;
    boost::asio::read_until(client_socket, boost::asio::dynamic_buffer(response), "\r\n");
    CHECK(response == "ok\r\n");

    session->stop();
}
