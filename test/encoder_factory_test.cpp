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
    auto encoder = encoder::EncoderFactory::createEncoder("pcm");

    REQUIRE(encoder != nullptr);
    CHECK(encoder->name() == "pcm");
}


TEST_CASE("EncoderFactory creates null encoder")
{
    auto encoder = encoder::EncoderFactory::createEncoder("null");

    REQUIRE(encoder != nullptr);
    CHECK(encoder->name() == "null");
}


TEST_CASE("EncoderFactory trims codec name")
{
    auto encoder = encoder::EncoderFactory::createEncoder("  pcm  ");

    REQUIRE(encoder != nullptr);
    CHECK(encoder->name() == "pcm");
}


TEST_CASE("EncoderFactory accepts codec options after colon")
{
    auto pcm_encoder = encoder::EncoderFactory::createEncoder(" pcm : bitrate=320 ");
    REQUIRE(pcm_encoder != nullptr);
    CHECK(pcm_encoder->name() == "pcm");

    auto null_encoder = encoder::EncoderFactory::createEncoder("null:ignored-option");
    REQUIRE(null_encoder != nullptr);
    CHECK(null_encoder->name() == "null");
}


TEST_CASE("EncoderFactory throws for unknown codec")
{
    SNAPCAST_REQUIRE_THROWS_AS(encoder::EncoderFactory::createEncoder("unknown"), SnapException);
    SNAPCAST_REQUIRE_THROWS_AS(encoder::EncoderFactory::createEncoder(""), SnapException);
    SNAPCAST_REQUIRE_THROWS_AS(encoder::EncoderFactory::createEncoder("   "), SnapException);
}


TEST_CASE("EncoderFactory throws when codec name before colon is missing")
{
    try
    {
        std::ignore = encoder::EncoderFactory::createEncoder("  : bitrate=320 ");
        FAIL("Expected SnapException");
    }
    catch (const SnapException& ex)
    {
        CHECK(std::string(ex.what()) == "unknown codec: ");
    }
}


TEST_CASE("EncoderFactory reports unknown codec without leaking option suffix")
{
    try
    {
        std::ignore = encoder::EncoderFactory::createEncoder("  unknown  : option:value ");
        FAIL("Expected SnapException");
    }
    catch (const SnapException& ex)
    {
        CHECK(std::string(ex.what()) == "unknown codec: unknown");
    }
}
