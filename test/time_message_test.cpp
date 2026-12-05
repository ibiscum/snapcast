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
#include "common/message/time.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <sstream>
#include <vector>


TEST_CASE("Time message defaults to kTime type and tv payload size")
{
    const msg::Time time;
    CHECK(time.type == message_type::kTime);
    CHECK(time.getSize() == sizeof(tv));
    CHECK(time.latency.sec == 0);
    CHECK(time.latency.usec == 0);
}


TEST_CASE("Time message roundtrip preserves latency")
{
    msg::Time time;
    time.latency = tv(2, 345678);

    std::ostringstream stream(std::ios::binary);
    time.serialize(stream);
    const std::string serialized = stream.str();
    REQUIRE(!serialized.empty());

    std::vector<char> data(serialized.begin(), serialized.end());
    msg::BaseMessage base;
    base.deserialize(data.data());

    msg::Time decoded;
    decoded.deserialize(base, data.data() + base.getSize());
    CHECK(decoded.latency.sec == 2);
    CHECK(decoded.latency.usec == 345678);
}


TEST_CASE("Time message default roundtrip keeps zero latency")
{
    msg::Time time;

    std::ostringstream stream(std::ios::binary);
    time.serialize(stream);
    const std::string serialized = stream.str();
    REQUIRE(!serialized.empty());

    std::vector<char> data(serialized.begin(), serialized.end());
    msg::BaseMessage base;
    base.deserialize(data.data());

    msg::Time decoded;
    decoded.deserialize(base, data.data() + base.getSize());
    CHECK(decoded.latency.sec == 0);
    CHECK(decoded.latency.usec == 0);
}
