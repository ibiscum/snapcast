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
#include "common/str_compat.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <string>


TEST_CASE("str_compat numeric conversions parse valid input")
{
    CHECK(cpt::stoul("42") == 42);
    CHECK(cpt::stoi("-7") == -7);
    CHECK(cpt::stod("3.5") == 3.5);
}


TEST_CASE("str_compat stoi with default returns fallback on invalid input")
{
    CHECK(cpt::stoi("abc", 11) == 11);
    CHECK(cpt::stoi("12", 11) == 12);
}


TEST_CASE("str_compat stoi with default returns fallback on out of range input")
{
    CHECK(cpt::stoi("999999999999999999999999", 17) == 17);
}


TEST_CASE("str_compat numeric conversions throw on invalid input")
{
    CHECK_THROWS(cpt::stoul("abc"));
    CHECK_THROWS(cpt::stod("abc"));
}


TEST_CASE("str_compat to_string mirrors numeric rendering")
{
    CHECK(cpt::to_string(123) == "123");
    CHECK(cpt::to_string(4.5).find("4.5") == 0);
}
