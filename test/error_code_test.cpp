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
#include "common/error_code.hpp"
#include "server/streamreader/control_error.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <string>


TEST_CASE("ErrorCode detailed message appends detail")
{
    const snapcast::ErrorCode error(make_error_code(ControlErrc::can_not_control), "client is read-only");
    const auto detailed = error.detailed_message();

    CHECK(detailed.find(error.message()) == 0);
    CHECK(detailed.find("client is read-only") != std::string::npos);
}


TEST_CASE("ErrorCode copy preserves detail")
{
    const snapcast::ErrorCode original(make_error_code(ControlErrc::parse_error), "invalid JSON payload");
    const auto copied_detail = snapcast::ErrorCode(original).detailed_message();
    CHECK(copied_detail == original.detailed_message());
}


TEST_CASE("ErrorOr constructed from const ErrorCode preserves detail")
{
    const snapcast::ErrorCode error(make_error_code(ControlErrc::can_not_control), "authorization failed");
    const snapcast::ErrorOr<std::string> wrapped(error);

    REQUIRE(wrapped.hasError());
    CHECK(wrapped.getError().detailed_message() == error.detailed_message());
}
