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

#ifndef WINDOWS

// local headers
#include "common/daemon.hpp"
#include "common/snap_exception.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include "throw_expectation.hpp"

// standard headers
#include <type_traits>


TEST_CASE("Daemon is non-copyable and non-movable")
{
    CHECK_FALSE(std::is_copy_constructible_v<Daemon>);
    CHECK_FALSE(std::is_copy_assignable_v<Daemon>);
    CHECK_FALSE(std::is_move_constructible_v<Daemon>);
    CHECK_FALSE(std::is_move_assignable_v<Daemon>);
}


TEST_CASE("Daemon constructor rejects invalid pidfile path")
{
    SNAPCAST_CHECK_THROWS_AS(Daemon("", "", ""), SnapException);
    SNAPCAST_CHECK_THROWS_AS(Daemon("", "", "snapserver.pid"), SnapException);
    SNAPCAST_CHECK_THROWS_AS(Daemon("", "", "var/run/snapserver/pid"), SnapException);
}


TEST_CASE("Daemon constructor accepts absolute pidfile path")
{
    CHECK_NOTHROW(Daemon("", "", "/tmp/snapserver.pid"));
}

#endif
