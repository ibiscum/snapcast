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

#include "server/encoder/encoder_factory.hpp"

#include "common/snap_exception.hpp"

#include <catch2/catch_test_macros.hpp>
#include "throw_expectation.hpp"


TEST_CASE("EncoderFactory creates pcm encoder")
{
    encoder::EncoderFactory factory;
    auto encoder = factory.createEncoder("pcm");

    REQUIRE(encoder != nullptr);
    CHECK(encoder->name() == "pcm");
}


TEST_CASE("EncoderFactory creates null encoder")
{
    encoder::EncoderFactory factory;
    auto encoder = factory.createEncoder("null");

    REQUIRE(encoder != nullptr);
    CHECK(encoder->name() == "null");
}


TEST_CASE("EncoderFactory trims codec name")
{
    encoder::EncoderFactory factory;
    auto encoder = factory.createEncoder("  pcm  ");

    REQUIRE(encoder != nullptr);
    CHECK(encoder->name() == "pcm");
}


TEST_CASE("EncoderFactory accepts codec options after colon")
{
    encoder::EncoderFactory factory;

    auto pcm_encoder = factory.createEncoder(" pcm : bitrate=320 ");
    REQUIRE(pcm_encoder != nullptr);
    CHECK(pcm_encoder->name() == "pcm");

    auto null_encoder = factory.createEncoder("null:ignored-option");
    REQUIRE(null_encoder != nullptr);
    CHECK(null_encoder->name() == "null");
}


TEST_CASE("EncoderFactory throws for unknown codec")
{
    encoder::EncoderFactory factory;

    SNAPCAST_REQUIRE_THROWS_AS(factory.createEncoder("unknown"), SnapException);
    SNAPCAST_REQUIRE_THROWS_AS(factory.createEncoder(""), SnapException);
    SNAPCAST_REQUIRE_THROWS_AS(factory.createEncoder("   "), SnapException);
}
