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
#include "server/stream_session_tcp.hpp"

// 3rd party headers
#include <boost/asio/ip/address_v4.hpp>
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
