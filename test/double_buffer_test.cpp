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
#include "client/double_buffer.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>


TEST_CASE("DoubleBuffer shrinks to configured size")
{
    DoubleBuffer<int> buffer(5);
    for (int i = 1; i <= 5; ++i)
        buffer.add(i);

    REQUIRE(buffer.size() == 5);
    buffer.setSize(2);
    REQUIRE(buffer.size() == 2);
    CHECK(buffer.getBuffer().front() == 4);
    CHECK(buffer.getBuffer().back() == 5);
}


TEST_CASE("DoubleBuffer median window stays bounded")
{
    DoubleBuffer<int> buffer(5);
    buffer.add(1);
    buffer.add(2);
    buffer.add(3);
    buffer.add(4);
    buffer.add(5);

    CHECK(buffer.median() == 3);
    CHECK(buffer.median(4) == 3);
}


TEST_CASE("DoubleBuffer percentiles clamp inputs above 100")
{
    DoubleBuffer<int> buffer(5);
    buffer.add(1);
    buffer.add(2);
    buffer.add(3);
    buffer.add(4);
    buffer.add(5);

    CHECK(buffer.percentile(100) == 5);
    CHECK(buffer.percentile(101) == 5);

    std::array<uint8_t, 3> values = {0, 100, 255};
    const auto result = buffer.percentiles(values);
    CHECK(result[0] == 1);
    CHECK(result[1] == 5);
    CHECK(result[2] == 5);
}


TEST_CASE("DoubleBuffer percentile index math is stable for fractional percentiles")
{
    DoubleBuffer<int> buffer(10);
    for (int i = 1; i <= 5; ++i)
        buffer.add(i);

    CHECK(buffer.percentile(0) == 1);
    CHECK(buffer.percentile(24) == 1);
    CHECK(buffer.percentile(25) == 2);
    CHECK(buffer.percentile(50) == 3);
    CHECK(buffer.percentile(75) == 4);

    std::array<uint8_t, 4> values = {24, 25, 50, 75};
    const auto result = buffer.percentiles(values);
    CHECK(result[0] == 1);
    CHECK(result[1] == 2);
    CHECK(result[2] == 3);
    CHECK(result[3] == 4);
}


TEST_CASE("DoubleBuffer full is false when size is zero")
{
    DoubleBuffer<int> buffer(0);
    CHECK(buffer.empty());
    CHECK_FALSE(buffer.full());

    buffer.add(1);
    CHECK(buffer.empty());
    CHECK_FALSE(buffer.full());
}


TEST_CASE("DoubleBuffer mean and percentile return zero for empty buffer")
{
    DoubleBuffer<int> buffer(3);
    CHECK(buffer.mean() == 0.0);
    CHECK(buffer.percentile(50) == 0);
    CHECK(buffer.median() == 0);
}


TEST_CASE("DoubleBuffer clear resets content and full state")
{
    DoubleBuffer<int> buffer(2);
    buffer.add(10);
    buffer.add(20);
    REQUIRE(buffer.full());

    buffer.clear();
    CHECK(buffer.empty());
    CHECK(buffer.size() == 0);
    CHECK_FALSE(buffer.full());
}


TEST_CASE("DoubleBuffer growing capacity keeps existing elements")
{
    DoubleBuffer<int> buffer(2);
    buffer.add(1);
    buffer.add(2);
    REQUIRE(buffer.full());

    buffer.setSize(4);
    CHECK(buffer.size() == 2);
    CHECK(buffer.getBuffer().front() == 1);
    CHECK(buffer.getBuffer().back() == 2);
    CHECK_FALSE(buffer.full());
}


TEST_CASE("DoubleBuffer overflow drops oldest entries")
{
    DoubleBuffer<int> buffer(3);
    int value = 1;
    buffer.add(value);
    buffer.add(2);
    buffer.add(3);
    REQUIRE(buffer.full());

    buffer.add(4);
    REQUIRE(buffer.size() == 3);
    CHECK(buffer.getBuffer()[0] == 2);
    CHECK(buffer.getBuffer()[1] == 3);
    CHECK(buffer.getBuffer()[2] == 4);
}
