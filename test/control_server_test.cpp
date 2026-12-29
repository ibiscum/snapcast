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
#include "server/control_server.hpp"

// 3rd party headers
#include <boost/asio/read.hpp>
#include <boost/asio/write.hpp>
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <condition_variable>
#include <mutex>
#include <thread>

namespace
{

uint16_t freePort()
{
    boost::asio::io_context ioc;
    tcp::acceptor acceptor(ioc, {boost::asio::ip::address_v4::loopback(), 0});
    return acceptor.local_endpoint().port();
}

class TestReceiver : public ControlMessageReceiver
{
public:
    void onMessageReceived(std::shared_ptr<ControlSession>, const std::string& message, const ResponseHandler& response_handler) override
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            message_count_++;
            last_message_ = message;
        }
        cv_.notify_one();
        response_handler("{}");
    }

    void onNewSession(std::shared_ptr<ControlSession>) override {}
    void onNewSession(std::shared_ptr<StreamSession>) override {}

    bool waitForMessage(std::chrono::milliseconds timeout)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        return cv_.wait_for(lock, timeout, [this] { return message_count_ > 0; });
    }

    std::string lastMessage()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return last_message_;
    }

private:
    std::mutex mutex_;
    std::condition_variable cv_;
    size_t message_count_{0};
    std::string last_message_;
};

} // namespace

TEST_CASE("ControlServer routes HTTP listener by acceptor type when ports match")
{
    const auto port = freePort();

    ServerSettings settings;
    settings.tcp_control.enabled = true;
    settings.tcp_control.bind_to_address = {"127.0.0.1"};
    settings.tcp_control.port = port;
    settings.http.enabled = true;
    settings.http.bind_to_address = {"::1"};
    settings.http.port = port;
    settings.http.ssl_enabled = false;

    boost::asio::io_context server_ioc;
    TestReceiver receiver;
    ControlServer server(server_ioc, settings, &receiver);
    server.start();
    std::thread server_thread([&server_ioc] { server_ioc.run(); });

    boost::asio::io_context client_ioc;
    tcp::socket socket(client_ioc);
    boost::system::error_code ec;
    socket.connect({boost::asio::ip::address_v6::loopback(), port}, ec);
    if (ec)
    {
        server.stop();
        server_ioc.stop();
        server_thread.join();
        SKIP("IPv6 loopback is not available on this runner");
    }

    const std::string body = R"({"id":7,"jsonrpc":"2.0","method":"Server.GetStatus"})";
    const std::string request = "POST /jsonrpc HTTP/1.1\r\nHost: [::1]\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " +
                                std::to_string(body.size()) + "\r\n\r\n" + body;
    boost::asio::write(socket, boost::asio::buffer(request));

    REQUIRE(receiver.waitForMessage(std::chrono::seconds(2)));
    CHECK(receiver.lastMessage() == body);

    server.stop();
    server_ioc.stop();
    server_thread.join();
}
