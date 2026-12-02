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
#include "client/client_connection.hpp"
#include "common/message/time.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <chrono>
#include <string>


using namespace std::chrono_literals;

namespace
{

class TestClientConnection : public ClientConnection
{
public:
    TestClientConnection(boost::asio::io_context& io_context, bool fail_write)
        : ClientConnection(io_context, ClientSettings::Server{}), fail_write_(fail_write)
    {
    }

    void disconnect() override
    {
    }

    std::string getMacAddress() override
    {
        return "00:00:00:00:00:00";
    }

    void getNextMessage(const MessageHandler<msg::BaseMessage>&) override
    {
    }

private:
    boost::system::error_code doConnect(boost::asio::ip::basic_endpoint<boost::asio::ip::tcp>) override
    {
        return {};
    }

    void write(boost::asio::streambuf& buffer, WriteHandler&& write_handler) override
    {
        const auto length = buffer.size();
        boost::asio::post(strand_, [handler = std::move(write_handler), length, fail_write = fail_write_]() mutable
        {
            if (fail_write)
                handler(boost::asio::error::connection_reset, 0);
            else
                handler({}, length);
        });
    }

    bool fail_write_;
};

void runFor(boost::asio::io_context& io_context, std::chrono::milliseconds duration)
{
    boost::asio::steady_timer timer(io_context);
    timer.expires_after(duration);
    timer.async_wait([&io_context](const boost::system::error_code&) { io_context.stop(); });
    io_context.run();
}

} // namespace


TEST_CASE("ClientConnection sendRequest emits write error only once")
{
    boost::asio::io_context io_context;
    TestClientConnection connection(io_context, true);

    std::size_t callback_count = 0;
    boost::system::error_code callback_ec{};

    connection.sendRequest(std::make_shared<msg::Time>(), 5ms,
                           [&](const boost::system::error_code& ec, std::unique_ptr<msg::BaseMessage> response)
    {
        ++callback_count;
        callback_ec = ec;
        CHECK(response == nullptr);
    });

    runFor(io_context, 50ms);
    CHECK(callback_count == 1);
    CHECK(callback_ec == boost::asio::error::connection_reset);
}


TEST_CASE("ClientConnection sendRequest times out once when write succeeds without response")
{
    boost::asio::io_context io_context;
    TestClientConnection connection(io_context, false);

    std::size_t callback_count = 0;
    boost::system::error_code callback_ec{};

    connection.sendRequest(std::make_shared<msg::Time>(), 5ms,
                           [&](const boost::system::error_code& ec, std::unique_ptr<msg::BaseMessage> response)
    {
        ++callback_count;
        callback_ec = ec;
        CHECK(response == nullptr);
    });

    runFor(io_context, 50ms);
    CHECK(callback_count == 1);
    CHECK(callback_ec == boost::asio::error::timed_out);
}
