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
#include "common/message/message.hpp"
#include "server/stream_session_tcp.hpp"

// 3rd party headers
#include <boost/asio/ip/address_v4.hpp>
#include <boost/asio/write.hpp>
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <chrono>

namespace
{

class TestReceiver : public StreamMessageReceiver
{
public:
    void onMessageReceived(const std::shared_ptr<StreamSession>&, const msg::BaseMessage&, char*) override {}

    void onDisconnect(StreamSession*) override
    {
        ++disconnect_count;
    }

    int disconnect_count{0};
};

} // namespace

TEST_CASE("StreamSessionTcp stop during pending read does not trigger disconnect callback")
{
    boost::asio::io_context ioc;

    tcp::acceptor acceptor(ioc, {boost::asio::ip::address_v4::loopback(), 0});
    tcp::socket client_socket(ioc);
    client_socket.connect(acceptor.local_endpoint());
    tcp::socket server_socket(ioc);
    acceptor.accept(server_socket);

    ServerSettings settings;
    TestReceiver receiver;
    auto session = std::make_shared<StreamSessionTcp>(&receiver, settings, std::move(server_socket));
    session->start();
    session->stop();

    ioc.run_for(std::chrono::milliseconds(100));

    CHECK(receiver.disconnect_count == 0);
}

TEST_CASE("StreamSessionTcp closes socket after invalid header disconnect")
{
    boost::asio::io_context ioc;

    tcp::acceptor acceptor(ioc, {boost::asio::ip::address_v4::loopback(), 0});
    tcp::socket client_socket(ioc);
    client_socket.connect(acceptor.local_endpoint());
    tcp::socket server_socket(ioc);
    acceptor.accept(server_socket);

    ServerSettings settings;
    TestReceiver receiver;
    auto session = std::make_shared<StreamSessionTcp>(&receiver, settings, std::move(server_socket));
    session->start();

    std::vector<char> invalid_header(msg::BaseMessage().getSize(), 0);
    invalid_header[0] = static_cast<char>(0xff);
    invalid_header[1] = static_cast<char>(0xff);
    boost::asio::write(client_socket, boost::asio::buffer(invalid_header));

    ioc.run_for(std::chrono::milliseconds(100));
    REQUIRE(receiver.disconnect_count == 1);

    bool closed = false;
    for (int retry = 0; retry < 20; ++retry)
    {
        boost::system::error_code ec;
        std::ignore = client_socket.send(boost::asio::buffer("x", 1), 0, ec);
        if (ec)
        {
            closed = true;
            break;
        }
        ioc.restart();
        ioc.run_for(std::chrono::milliseconds(10));
    }

    CHECK(closed);
}
