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
#include "server/stream_session.hpp"
#include "common/message/time.hpp"

// 3rd party headers
#include <boost/asio/post.hpp>
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <chrono>
#include <string>

namespace
{

class FailingStreamSession : public StreamSession
{
public:
    FailingStreamSession(boost::asio::io_context& io_context, StreamMessageReceiver* receiver)
        : StreamSession(io_context.get_executor(), ServerSettings{}, receiver), io_context_(io_context)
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
        boost::asio::post(io_context_, [handler = std::move(handler)]() mutable
        {
            handler(make_error_code(boost::asio::error::operation_aborted), 0);
        });
    }

private:
    boost::asio::io_context& io_context_;
};

} // namespace

TEST_CASE("StreamSession write error without receiver stops session")
{
    boost::asio::io_context io_context;
    auto session = std::make_shared<FailingStreamSession>(io_context, nullptr);
    auto message = std::make_shared<msg::Time>();

    session->send(message);
    io_context.run_for(std::chrono::milliseconds(100));

    CHECK(session->stopped);
}
