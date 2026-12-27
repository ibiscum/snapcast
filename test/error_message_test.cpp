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
#include "common/message/error.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <sstream>
#include <vector>


TEST_CASE("Error defaults to empty fields and zero code")
{
    const msg::Error error;
    CHECK(error.type == message_type::kError);
    CHECK(error.code == 0);
    CHECK(error.error.empty());
    CHECK(error.message.empty());
    CHECK(error.getSize() == static_cast<uint32_t>(sizeof(uint32_t) * 3));
}


TEST_CASE("Error roundtrip preserves code and strings")
{
    msg::Error error(404, "not_found", "Requested resource was not found");

    std::ostringstream stream(std::ios::binary);
    error.serialize(stream);
    std::string serialized = stream.str();
    REQUIRE(!serialized.empty());

    std::vector<char> data(serialized.begin(), serialized.end());
    msg::BaseMessage base;
    base.deserialize(data.data());

    msg::Error decoded;
    decoded.deserialize(base, data.data() + base.getSize());
    CHECK(decoded.code == 404);
    CHECK(decoded.error == "not_found");
    CHECK(decoded.message == "Requested resource was not found");
}


TEST_CASE("Error getSize reflects payload string lengths")
{
    const msg::Error error(7, "e", "details");
    const auto expected = static_cast<uint32_t>(sizeof(uint32_t) * 3 + 1 + 7);
    CHECK(error.getSize() == expected);
}


TEST_CASE("Error roundtrip preserves embedded null bytes in strings")
{
    const std::string err{"bad\0type", 8};
    const std::string msg_text{"line1\0line2", 11};
    msg::Error error(1, err, msg_text);

    std::ostringstream stream(std::ios::binary);
    error.serialize(stream);
    const auto serialized = stream.str();
    std::vector<char> data(serialized.begin(), serialized.end());

    msg::BaseMessage base;
    base.deserialize(data.data());

    msg::Error decoded;
    decoded.deserialize(base, data.data() + base.getSize());
    CHECK(decoded.code == 1);
    CHECK(decoded.error == err);
    CHECK(decoded.message == msg_text);
}


TEST_CASE("Error value constructor sets error message type")
{
    const msg::Error error(500, "internal_error", "Unexpected failure");
    CHECK(error.type == message_type::kError);
}
