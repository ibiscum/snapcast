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
#include "common/version.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>


TEST_CASE("version rev with zero length returns full revision")
{
    CHECK(version::rev() == std::string(version::revision));
    CHECK(version::rev(0) == std::string(version::revision));
}


TEST_CASE("version rev truncates safely")
{
    const auto full = version::rev();
    const auto short_rev = version::rev(8);
    CHECK(short_rev.size() <= 8);
    CHECK(full.substr(0, short_rev.size()) == short_rev);
}


TEST_CASE("version code is consistent with compile-time value")
{
#ifdef VERSION
    CHECK(std::string(version::code) == std::string(VERSION));
#else
    CHECK(std::string(version::code).empty());
#endif
}


TEST_CASE("version compile_time_options format is stable")
{
    const auto options = version::compile_time_options();
    REQUIRE_FALSE(options.empty());

    if (options == "none")
    {
        CHECK(options == "none");
    }
    else
    {
        CHECK(options.find("HAS_") != std::string::npos);
        CHECK(options.find(", ,") == std::string::npos);
        CHECK(options.front() != ',');
        CHECK(options.back() != ',');
    }
}
