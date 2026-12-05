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
#include "common/utils/logging.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <chrono>
#include <thread>


TEST_CASE("TimeConditional limits log frequency")
{
    utils::logging::TimeConditional conditional(std::chrono::milliseconds(200));
    CHECK(conditional.is_true());
    CHECK_FALSE(conditional.is_true());

    std::this_thread::sleep_for(std::chrono::milliseconds(250));
    CHECK(conditional.is_true());
}


TEST_CASE("TimeConditional reset makes next check pass")
{
    utils::logging::TimeConditional conditional(std::chrono::milliseconds(500));
    CHECK(conditional.is_true());
    CHECK_FALSE(conditional.is_true());

    conditional.reset();
    CHECK(conditional.is_true());
}


TEST_CASE("TimeConditional setInterval updates throttling window")
{
    utils::logging::TimeConditional conditional(std::chrono::milliseconds(200));
    CHECK(conditional.is_true());

    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    CHECK_FALSE(conditional.is_true());

    conditional.setInterval(std::chrono::milliseconds(40));
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    CHECK(conditional.is_true());
}
