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
#include "server/streamreader/stream_control.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

namespace
{

class TestStreamControl : public streamreader::StreamControl
{
public:
    using streamreader::StreamControl::StreamControl;
    using streamreader::StreamControl::onReceive;
    using streamreader::StreamControl::onLog;

    int start_calls{0};
    int command_calls{0};
    std::chrono::milliseconds timeout{std::chrono::seconds(10)};

private:
    std::chrono::milliseconds requestTimeout() const override
    {
        return timeout;
    }

    void doCommand(const jsonrpcpp::Request&) override
    {
        ++command_calls;
    }

    void doStart(const std::string&, const ServerSettings&) override
    {
        ++start_calls;
    }
};

} // namespace

TEST_CASE("StreamControl routes one response per pending request callback")
{
    boost::asio::io_context ioc;
    TestStreamControl control(ioc.get_executor());
    ServerSettings settings;

    int notifications = 0;
    int requests = 0;
    int logs = 0;
    control.start("stream-id", settings,
                  [&](const jsonrpcpp::Notification&) { ++notifications; },
                  [&](const jsonrpcpp::Request&) { ++requests; },
                  [&](std::string) { ++logs; });
    REQUIRE(control.start_calls == 1);

    const jsonrpcpp::Request request(1, "play");
    int responses = 0;
    control.command(request, [&](const jsonrpcpp::Response&) { ++responses; });
    ioc.poll();
    REQUIRE(control.command_calls == 1);

    const jsonrpcpp::Response response(request, json::object());
    const auto response_json = response.to_json().dump();
    control.onReceive(response_json);
    control.onReceive(response_json);

    CHECK(responses == 1);
    CHECK(notifications == 0);
    CHECK(requests == 0);
    CHECK(logs == 0);
}

TEST_CASE("StreamControl ignores malformed incoming JSON without throwing")
{
    boost::asio::io_context ioc;
    TestStreamControl control(ioc.get_executor());
    ServerSettings settings;

    control.start("stream-id", settings, [](const jsonrpcpp::Notification&) {}, [](const jsonrpcpp::Request&) {}, [](std::string) {});

    CHECK_NOTHROW(control.onReceive("{invalid-json"));
}

TEST_CASE("StreamControl routes notifications and requests to their handlers")
{
    boost::asio::io_context ioc;
    TestStreamControl control(ioc.get_executor());
    ServerSettings settings;

    int notifications = 0;
    int requests = 0;
    control.start("stream-id", settings,
                  [&](const jsonrpcpp::Notification&) { ++notifications; },
                  [&](const jsonrpcpp::Request&) { ++requests; },
                  [&](std::string) {});

    control.onReceive(R"({"jsonrpc":"2.0","method":"player.notify","params":{"state":"playing"}})");
    control.onReceive(R"({"jsonrpc":"2.0","id":42,"method":"player.request","params":{"op":"next"}})");

    CHECK(notifications == 1);
    CHECK(requests == 1);
}

TEST_CASE("StreamControl forwards log messages to configured log handler")
{
    boost::asio::io_context ioc;
    TestStreamControl control(ioc.get_executor());
    ServerSettings settings;

    std::string received_log;
    control.start("stream-id", settings, [](const jsonrpcpp::Notification&) {}, [](const jsonrpcpp::Request&) {},
                  [&](std::string message) { received_log = std::move(message); });

    control.onLog("log-line");

    CHECK(received_log == "log-line");
}

TEST_CASE("StreamControl fails pending callback on timeout with error response")
{
    boost::asio::io_context ioc;
    TestStreamControl control(ioc.get_executor());
    control.timeout = std::chrono::milliseconds(20);
    ServerSettings settings;

    control.start("stream-id", settings, [](const jsonrpcpp::Notification&) {}, [](const jsonrpcpp::Request&) {}, [](std::string) {});

    const jsonrpcpp::Request request(1, "play");
    int callbacks = 0;
    int error_code = 0;
    std::string error_message;
    control.command(request, [&](const jsonrpcpp::Response& response)
    {
        ++callbacks;
        error_code = response.error().code();
        error_message = response.error().message();
    });

    ioc.run_for(std::chrono::milliseconds(80));

    CHECK(control.command_calls == 1);
    CHECK(callbacks == 1);
    CHECK(error_code == -32000);
    CHECK(error_message == "Request timed out");
}
