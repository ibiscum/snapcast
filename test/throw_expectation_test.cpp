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
#include "throw_expectation.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <stdexcept>


TEST_CASE("throw expectation macros accept matching exceptions")
{
    SNAPCAST_CHECK_THROWS_AS(throw std::runtime_error("boom"), std::runtime_error);
    SNAPCAST_REQUIRE_THROWS_AS(throw std::logic_error("boom"), std::exception);
}


TEST_CASE("throw expectation macros evaluate expression once")
{
    int evaluations = 0;
    SNAPCAST_CHECK_THROWS_AS(
        [&]()
        {
            ++evaluations;
            throw std::runtime_error("boom");
        }(),
        std::runtime_error);
    CHECK(evaluations == 1);
}
