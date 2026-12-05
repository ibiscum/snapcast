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
#include "common/message/json_message.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <sstream>
#include <string>
#include <vector>


namespace
{

class TestJsonMessage : public msg::JsonMessage
{
public:
    TestJsonMessage() : JsonMessage(message_type::kHello)
    {
    }

    template <typename T>
    T getValue(const std::string& key, const T& def) const
    {
        return get(key, def);
    }
};

} // namespace


TEST_CASE("JsonMessage get returns fallback for missing keys")
{
    const TestJsonMessage message;
    CHECK(message.getValue<int>("missing", 42) == 42);
    CHECK(message.getValue<std::string>("missing", "fallback") == "fallback");
}


TEST_CASE("JsonMessage get returns fallback for type mismatch")
{
    TestJsonMessage message;
    message.msg["volume"] = 100;
    message.msg["name"] = "snapclient";

    CHECK(message.getValue<std::string>("volume", "fallback") == "fallback");
    CHECK(message.getValue<int>("name", -1) == -1);
}


TEST_CASE("JsonMessage serialize and deserialize preserve payload")
{
    TestJsonMessage source;
    source.msg["id"] = "client-123";
    source.msg["instance"] = 3;
    source.msg["active"] = true;

    std::ostringstream stream(std::ios::binary);
    source.serialize(stream);
    std::string serialized = stream.str();
    REQUIRE(!serialized.empty());

    std::vector<char> data(serialized.begin(), serialized.end());
    msg::BaseMessage base;
    base.deserialize(data.data());

    TestJsonMessage decoded;
    decoded.deserialize(base, data.data() + base.getSize());

    CHECK(decoded.getValue<std::string>("id", "") == "client-123");
    CHECK(decoded.getValue<int>("instance", 0) == 3);
    CHECK(decoded.getValue<bool>("active", false));
}


TEST_CASE("JsonMessage getSize tracks serialized JSON length")
{
    TestJsonMessage message;
    message.msg = json::object();
    const auto empty_size = message.getSize();

    message.msg["name"] = "snapclient";
    CHECK(message.getSize() > empty_size);
}


TEST_CASE("JsonMessage deserialize throws on malformed JSON payload")
{
    TestJsonMessage source;
    source.msg["id"] = "client-123";

    std::ostringstream stream(std::ios::binary);
    source.serialize(stream);
    std::string serialized = stream.str();
    std::vector<char> data(serialized.begin(), serialized.end());

    msg::BaseMessage base;
    base.deserialize(data.data());

    const auto payload_offset = static_cast<std::size_t>(base.getSize()) + sizeof(uint32_t);
    REQUIRE(payload_offset < data.size());
    data[payload_offset] = 'x';

    TestJsonMessage decoded;
    CHECK_THROWS_AS(decoded.deserialize(base, data.data() + base.getSize()), nlohmann::json::parse_error);
}
