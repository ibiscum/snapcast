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
#include "common/message/hello.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <optional>
#include <sstream>
#include <vector>


TEST_CASE("Hello unique ID uses ID and appends non-default instance")
{
    msg::Hello hello("aa:bb:cc:dd:ee:ff", "client-id", 2, std::nullopt);
    CHECK(hello.getId() == "client-id");
    CHECK(hello.getUniqueId() == "client-id#2");
    CHECK(hello.getProtocolVersion() == 2);
}


TEST_CASE("Hello falls back to MAC when ID is missing")
{
    msg::Hello hello;
    hello.msg["MAC"] = "11:22:33:44:55:66";
    hello.msg["Instance"] = 1;
    CHECK(hello.getId() == "11:22:33:44:55:66");
    CHECK(hello.getUniqueId() == "11:22:33:44:55:66");
}


TEST_CASE("Hello handles missing ID and MAC without throwing")
{
    msg::Hello hello;
    hello.msg = json::object();
    CHECK(hello.getMacAddress().empty());
    CHECK(hello.getId().empty());
    CHECK(hello.getUniqueId().empty());
}


TEST_CASE("Hello roundtrip preserves auth payload")
{
    msg::Hello::Auth auth("bearer", "token-123");
    msg::Hello hello("aa:bb:cc:dd:ee:ff", "client-abc", 1, auth);

    std::ostringstream stream(std::ios::binary);
    hello.serialize(stream);
    std::string serialized = stream.str();
    REQUIRE(!serialized.empty());

    std::vector<char> data(serialized.begin(), serialized.end());
    msg::BaseMessage base;
    base.deserialize(data.data());

    msg::Hello decoded;
    decoded.deserialize(base, data.data() + base.getSize());
    auto decodedAuth = decoded.getAuth();
    REQUIRE(decodedAuth.has_value());
    CHECK(decodedAuth->scheme == "bearer");
    CHECK(decodedAuth->param == "token-123");
}


TEST_CASE("Hello protocol version falls back to 1 when missing or invalid")
{
    msg::Hello hello;
    hello.msg = json::object();
    CHECK(hello.getProtocolVersion() == 1);

    hello.msg["SnapStreamProtocolVersion"] = "invalid";
    CHECK(hello.getProtocolVersion() == 1);
}


TEST_CASE("Hello unique ID does not append suffix for default or invalid instance")
{
    msg::Hello hello;
    hello.msg["ID"] = "client-id";
    hello.msg["Instance"] = 1;
    CHECK(hello.getUniqueId() == "client-id");

    hello.msg["Instance"] = "bad";
    CHECK(hello.getUniqueId() == "client-id");
}


TEST_CASE("Hello ignores malformed auth payload types")
{
    msg::Hello hello;
    hello.msg["Auth"] = "invalid";
    CHECK_FALSE(hello.getAuth().has_value());

    hello.msg["Auth"] = json::object({{"scheme", 42}, {"param", false}});
    auto auth = hello.getAuth();
    REQUIRE(auth.has_value());
    CHECK(auth->scheme.empty());
    CHECK(auth->param.empty());
}
