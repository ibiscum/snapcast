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
#include <array>
#include <string>
#include <type_traits>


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


TEST_CASE("ErrorCode without detail returns base message")
{
    const snapcast::ErrorCode error(make_error_code(ControlErrc::invalid_request));
    CHECK(error.detailed_message() == error.message());
}


TEST_CASE("ErrorOr constructed from const ErrorCode preserves detail")
{
    const snapcast::ErrorCode error(make_error_code(ControlErrc::can_not_control), "authorization failed");
    const snapcast::ErrorOr<std::string> wrapped(error);

    REQUIRE(wrapped.hasError());
    CHECK(wrapped.getError().detailed_message() == error.detailed_message());
}


TEST_CASE("ErrorOr value path and move extraction")
{
    snapcast::ErrorOr<std::string> wrapped(std::string("ok"));

    REQUIRE(wrapped.hasValue());
    CHECK_FALSE(wrapped.hasError());
    CHECK(wrapped.getValue() == "ok");
    CHECK(wrapped.takeValue() == "ok");
}


TEST_CASE("ControlErrc maps to stable category and messages")
{
    const auto& control_category = snapcast::error::control::category();
    CHECK(std::string(control_category.name()) == "control");

    const std::array<std::pair<ControlErrc, const char*>, 13> cases{{
        {ControlErrc::success, "Success"},
        {ControlErrc::can_not_control, "Stream can not be controlled"},
        {ControlErrc::can_go_next_is_false, "Stream property canGoNext is false"},
        {ControlErrc::can_go_previous_is_false, "Stream property canGoPrevious is false"},
        {ControlErrc::can_play_is_false, "Stream property canPlay is false"},
        {ControlErrc::can_pause_is_false, "Stream property canPause is false"},
        {ControlErrc::can_seek_is_false, "Stream property canSeek is false"},
        {ControlErrc::can_control_is_false, "Stream property canControl is false"},
        {ControlErrc::parse_error, "Parse error"},
        {ControlErrc::invalid_request, "Invalid request"},
        {ControlErrc::method_not_found, "Method not found"},
        {ControlErrc::invalid_params, "Invalid params"},
        {ControlErrc::internal_error, "Internal error"},
    }};

    for (const auto& [errc, expected_message] : cases)
    {
        const auto ec = make_error_code(errc);
        CHECK(ec.category() == control_category);
        CHECK(ec.message() == expected_message);
    }
}


TEST_CASE("ControlErrc unknown value maps to Unknown message")
{
    const auto ec = std::error_code{-99999, snapcast::error::control::category()};
    CHECK(ec.message() == "Unknown");
}


TEST_CASE("ControlErrc supports implicit std::error_code conversion")
{
    static_assert(std::is_error_code_enum_v<ControlErrc>);

    const std::error_code ec = ControlErrc::can_not_control;
    CHECK(ec == make_error_code(ControlErrc::can_not_control));
}


TEST_CASE("ControlErrc preserves stable numeric error values")
{
    const std::array<std::pair<ControlErrc, int>, 13> cases{{
        {ControlErrc::success, 0},
        {ControlErrc::can_not_control, 1},
        {ControlErrc::can_go_next_is_false, 2},
        {ControlErrc::can_go_previous_is_false, 3},
        {ControlErrc::can_play_is_false, 4},
        {ControlErrc::can_pause_is_false, 5},
        {ControlErrc::can_seek_is_false, 6},
        {ControlErrc::can_control_is_false, 7},
        {ControlErrc::parse_error, -32700},
        {ControlErrc::invalid_request, -32600},
        {ControlErrc::method_not_found, -32601},
        {ControlErrc::invalid_params, -32602},
        {ControlErrc::internal_error, -32603},
    }};

    for (const auto& [errc, expected_value] : cases)
    {
        const auto ec = make_error_code(errc);
        CHECK(ec.value() == expected_value);
    }
}
