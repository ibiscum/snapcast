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
#include "common/message/message.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <sstream>
#include <string>


namespace
{

class MessageIoHarness : public msg::BaseMessage
{
public:
    MessageIoHarness() : BaseMessage(message_type::kBase)
    {
    }

    std::string roundtripString(const std::string& value) const
    {
        std::ostringstream stream(std::ios::binary);
        writeVal(stream, value);
        const auto serialized = stream.str();

        std::istringstream input(serialized, std::ios::binary);
        std::string decoded;
        readVal(input, decoded);
        return decoded;
    }

    bool roundtripBool(bool value) const
    {
        std::ostringstream stream(std::ios::binary);
        writeVal(stream, value);
        const auto serialized = stream.str();

        std::istringstream input(serialized, std::ios::binary);
        bool decoded = false;
        readVal(input, decoded);
        return decoded;
    }
};

} // namespace


TEST_CASE("tv addition normalizes exact microsecond boundary", "[message]")
{
    const tv a(1, 750000);
    const tv b(2, 250000);
    const tv sum = a + b;

    CHECK(sum.sec == 4);
    CHECK(sum.usec == 0);
}


TEST_CASE("tv subtraction borrows one second for negative microseconds", "[message]")
{
    const tv a(3, 100000);
    const tv b(1, 400000);
    const tv diff = a - b;

    CHECK(diff.sec == 1);
    CHECK(diff.usec == 700000);
}


TEST_CASE("message string read/write roundtrip supports empty values", "[message]")
{
    const MessageIoHarness harness;
    CHECK(harness.roundtripString("").empty());
    CHECK(harness.roundtripString("snapcast") == "snapcast");
}


TEST_CASE("message string read/write roundtrip preserves embedded null bytes", "[message]")
{
    const MessageIoHarness harness;
    const std::string value{"a\0b\0c", 5};
    CHECK(harness.roundtripString(value) == value);
}


TEST_CASE("message bool read/write roundtrip preserves value", "[message]")
{
    const MessageIoHarness harness;
    CHECK(harness.roundtripBool(true));
    CHECK_FALSE(harness.roundtripBool(false));
}
