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
#include "common/stream_uri.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>


#include <stdexcept>


TEST_CASE("StreamUri ignores invalid ports")
{
    SECTION("negative port")
    {
        StreamUri uri("tcp://localhost:-1/path");
        REQUIRE(uri.host == "localhost");
        REQUIRE_FALSE(uri.port.has_value());
        REQUIRE(uri.toString() == "tcp://localhost/path");
    }

    SECTION("non-numeric port")
    {
        StreamUri uri("tcp://localhost:abc/path");
        REQUIRE(uri.host == "localhost");
        REQUIRE_FALSE(uri.port.has_value());
        REQUIRE(uri.toString() == "tcp://localhost/path");
    }

    SECTION("out-of-range port")
    {
        StreamUri uri("tcp://localhost:70000/path");
        REQUIRE(uri.host == "localhost");
        REQUIRE_FALSE(uri.port.has_value());
        REQUIRE(uri.toString() == "tcp://localhost/path");
    }

    SECTION("zero port")
    {
        StreamUri uri("tcp://localhost:0/path");
        REQUIRE(uri.host == "localhost");
        REQUIRE_FALSE(uri.port.has_value());
        REQUIRE(uri.toString() == "tcp://localhost/path");
    }
}


TEST_CASE("StreamUri accepts max valid tcp port")
{
    StreamUri uri("tcp://localhost:65535/path");
    REQUIRE(uri.port.has_value());
    REQUIRE(uri.port.value() == 65535);
    REQUIRE(uri.toString() == "tcp://localhost:65535/path");
}


TEST_CASE("StreamUri rejects malformed URI structure")
{
    REQUIRE_THROWS_AS(StreamUri("tcp//localhost:1234/path"), std::invalid_argument);
    REQUIRE_THROWS_AS(StreamUri("localhost:1234/path"), std::invalid_argument);
}
