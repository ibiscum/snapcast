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
#include "common/snap_exception.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <string>


TEST_CASE("SnapException preserves message and default error code")
{
    const SnapException ex("failure");
    CHECK(std::string(ex.what()) == "failure");
    CHECK(ex.code() == 0);
}


TEST_CASE("SnapException string constructor preserves custom error code")
{
    const SnapException ex(std::string("parse error"), 17);
    CHECK(std::string(ex.what()) == "parse error");
    CHECK(ex.code() == 17);
}


TEST_CASE("SnapException char constructor supports negative code and std::exception polymorphism")
{
    const SnapException ex("io failure", -5);
    const std::exception& base = ex;
    CHECK(std::string(base.what()) == "io failure");
    CHECK(ex.code() == -5);
}
