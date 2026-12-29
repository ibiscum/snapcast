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

    std::size_t pendingRequestCount() const
    {
        return pending_requests_.size();
    }

    void setRequestIdForTest(uint16_t req_id)
    {
        reqId_ = req_id;
    }

    uint16_t lastSentMessageId() const
    {
        return last_sent_message_id_;
    }

    void deliverReceived(uint16_t refers_to, std::unique_ptr<msg::BaseMessage> message, const MessageHandler<msg::BaseMessage>& handler = {})
    {
        base_message_.refersTo = refers_to;
        messageReceived(std::move(message), handler);
    }

private:
    boost::system::error_code doConnect(boost::asio::ip::basic_endpoint<boost::asio::ip::tcp>) override
    {
        return {};
    }

    void write(boost::asio::streambuf& buffer, WriteHandler&& write_handler) override
    {
        auto raw = buffer.data();
        const auto* begin = boost::asio::buffer_cast<const char*>(raw);
        std::vector<char> header(base_message_.getSize());
        std::memcpy(header.data(), begin, header.size());
        msg::BaseMessage sent_message;
        sent_message.deserialize(header.data());
        last_sent_message_id_ = sent_message.id;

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
    uint16_t last_sent_message_id_{0};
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
    CHECK(connection.pendingRequestCount() == 0);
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

    io_context.restart();
    connection.sendRequest(std::make_shared<msg::Time>(), 5ms,
                           [&](const boost::system::error_code& ec, std::unique_ptr<msg::BaseMessage> response)
    {
        ++callback_count;
        callback_ec = ec;
        CHECK(response == nullptr);
    });

    runFor(io_context, 50ms);
    CHECK(callback_count == 2);
    CHECK(callback_ec == boost::asio::error::timed_out);
    CHECK(connection.pendingRequestCount() == 0);
}


TEST_CASE("ClientConnection sendRequest wraps request id at max boundary")
{
    boost::asio::io_context io_context;
    TestClientConnection connection(io_context, false);
    connection.setRequestIdForTest(9999);

    connection.sendRequest(std::make_shared<msg::Time>(), 5ms,
                           [](const boost::system::error_code&, std::unique_ptr<msg::BaseMessage>)
    {
    });

    runFor(io_context, 50ms);
    CHECK(connection.lastSentMessageId() == 1);
}

TEST_CASE("ClientConnection sendRequest avoids active request-id collisions")
{
    boost::asio::io_context io_context;
    TestClientConnection connection(io_context, false);

    std::size_t callback_count = 0;
    connection.setRequestIdForTest(9999);
    connection.sendRequest(std::make_shared<msg::Time>(), 20ms,
                           [&](const boost::system::error_code&, std::unique_ptr<msg::BaseMessage>)
    {
        ++callback_count;
    });

    runFor(io_context, 5ms);
    REQUIRE(connection.pendingRequestCount() == 1);
    CHECK(connection.lastSentMessageId() == 1);

    io_context.restart();
    connection.setRequestIdForTest(9999);
    connection.sendRequest(std::make_shared<msg::Time>(), 20ms,
                           [&](const boost::system::error_code&, std::unique_ptr<msg::BaseMessage>)
    {
        ++callback_count;
    });

    runFor(io_context, 5ms);
    CHECK(connection.lastSentMessageId() == 2);
    CHECK(connection.pendingRequestCount() == 2);

    io_context.restart();
    runFor(io_context, 60ms);
    CHECK(callback_count == 2);
    CHECK(connection.pendingRequestCount() == 0);
}


TEST_CASE("ClientConnection sendRequest resolves matching response once")
{
    boost::asio::io_context io_context;
    TestClientConnection connection(io_context, false);

    std::size_t callback_count = 0;
    boost::system::error_code callback_ec{};
    bool has_response = false;

    connection.sendRequest(std::make_shared<msg::Time>(), 100ms,
                           [&](const boost::system::error_code& ec, std::unique_ptr<msg::BaseMessage> response)
    {
        ++callback_count;
        callback_ec = ec;
        has_response = (response != nullptr);
    });

    runFor(io_context, 20ms);
    const uint16_t request_id = connection.lastSentMessageId();

    io_context.restart();
    connection.deliverReceived(request_id, std::make_unique<msg::Time>());
    runFor(io_context, 20ms);
    CHECK(callback_count == 1);
    CHECK_FALSE(callback_ec);
    CHECK(has_response);
    CHECK(connection.pendingRequestCount() == 0);

    io_context.restart();
    runFor(io_context, 120ms);
    CHECK(callback_count == 1);
}


TEST_CASE("ClientConnection sendRequest treats null matching response as bad_message")
{
    boost::asio::io_context io_context;
    TestClientConnection connection(io_context, false);

    std::size_t callback_count = 0;
    boost::system::error_code callback_ec{};

    connection.sendRequest(std::make_shared<msg::Time>(), 100ms,
                           [&](const boost::system::error_code& ec, std::unique_ptr<msg::BaseMessage> response)
    {
        ++callback_count;
        callback_ec = ec;
        CHECK(response == nullptr);
    });

    runFor(io_context, 20ms);
    const uint16_t request_id = connection.lastSentMessageId();

    io_context.restart();
    connection.deliverReceived(request_id, nullptr);
    runFor(io_context, 20ms);
    CHECK(callback_count == 1);
    CHECK(callback_ec == boost::system::errc::make_error_code(boost::system::errc::bad_message));
    CHECK(connection.pendingRequestCount() == 0);
}

TEST_CASE("ClientConnection keeps pending request until response handler dispatch")
{
    boost::asio::io_context io_context;
    TestClientConnection connection(io_context, false);
    connection.setRequestIdForTest(9999);

    std::size_t callback_count = 0;
    connection.sendRequest(std::make_shared<msg::Time>(), 100ms,
                           [&](const boost::system::error_code&, std::unique_ptr<msg::BaseMessage>)
    {
        ++callback_count;
    });

    runFor(io_context, 20ms);
    const uint16_t request_id = connection.lastSentMessageId();
    REQUIRE(connection.pendingRequestCount() == 1);

    connection.deliverReceived(request_id, std::make_unique<msg::Time>());
    CHECK(connection.pendingRequestCount() == 1);
    CHECK(callback_count == 0);

    io_context.restart();
    runFor(io_context, 20ms);
    CHECK(callback_count == 1);
    CHECK(connection.pendingRequestCount() == 0);
}
