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
#include "server/jsonrpcpp.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

TEST_CASE("jsonrpcpp Parameter add from null updates state to map")
{
    jsonrpcpp::Parameter params(nullptr);
    REQUIRE_FALSE(static_cast<bool>(params));
    REQUIRE(params.is_null());

    params.add("volume", 42);

    REQUIRE(static_cast<bool>(params));
    REQUIRE(params.is_map());
    CHECK(params.get<int>("volume") == 42);
}

TEST_CASE("jsonrpcpp Request parse preserves params after prior null params")
{
    jsonrpcpp::Request request;
    request.parse(R"({"jsonrpc":"2.0","id":1,"method":"Server.GetStatus"})");
    REQUIRE_FALSE(static_cast<bool>(request.params()));

    request.parse(R"({"jsonrpc":"2.0","id":2,"method":"Client.SetVolume","params":{"percent":37}})");
    REQUIRE(static_cast<bool>(request.params()));
    REQUIRE(request.params().is_map());
    CHECK(request.params().get<int>("percent") == 37);

    const auto json = request.to_json();
    REQUIRE(json.contains("params"));
    CHECK(json["params"]["percent"] == 37);
}
