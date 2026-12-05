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
#include "common/time_defs.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>


TEST_CASE("chronos diff handles microsecond borrow")
{
    const timeval later{3, 100};
    const timeval earlier{1, 900000};
    CHECK(chronos::diff<chronos::usec>(later, earlier).count() == 1100100);
}


TEST_CASE("chronos diff supports negative durations")
{
    const timeval earlier{1, 0};
    const timeval later{2, 500000};
    CHECK(chronos::diff<chronos::usec>(earlier, later).count() == -1500000);
}


TEST_CASE("chronos abs and duration helpers convert consistently")
{
    CHECK(chronos::abs(chronos::msec(-5)).count() == 5);
    CHECK(chronos::duration<chronos::msec>(chronos::usec(3500)) == 3);
    CHECK(chronos::duration<chronos::usec>(chronos::msec(2)) == 2000);
}


TEST_CASE("chronos timeofday helpers produce normalized timeval")
{
    timeval steady{};
    timeval system{};
    chronos::steadytimeofday(&steady);
    chronos::systemtimeofday(&system);

    CHECK(steady.tv_usec >= 0);
    CHECK(steady.tv_usec < 1000000);
    CHECK(system.tv_usec >= 0);
    CHECK(system.tv_usec < 1000000);
}


TEST_CASE("chronos diff returns zero for equal timestamps")
{
    const timeval tv{5, 123456};
    CHECK(chronos::diff<chronos::usec>(tv, tv).count() == 0);
}
