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
#include "common/logging.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <chrono>
#include <string>


TEST_CASE("logging severity conversion is case-insensitive and honors default")
{
    CHECK(snapcast::logging::to_severity("TRACE") == snapcast::logging::Severity::trace);
    CHECK(snapcast::logging::to_severity("NOTICE") == snapcast::logging::Severity::notice);
    CHECK(snapcast::logging::to_severity("WaRnInG") == snapcast::logging::Severity::warning);
    CHECK(snapcast::logging::to_severity("unknown", snapcast::logging::Severity::error) == snapcast::logging::Severity::error);
}


TEST_CASE("logging severity to_string returns expected labels")
{
    CHECK(snapcast::logging::to_string(snapcast::logging::Severity::trace) == "Trace");
    CHECK(snapcast::logging::to_string(snapcast::logging::Severity::warning) == "Warn");
    CHECK(snapcast::logging::to_string(snapcast::logging::Severity::fatal) == "Fatal");
}


TEST_CASE("logging timestamp replaces #ms placeholder with three digits")
{
    using clock = std::chrono::system_clock;
    snapcast::logging::Timestamp timestamp(clock::time_point(std::chrono::milliseconds(1700000000123)));
    const std::string rendered = timestamp.to_string("%Y-%m-%d %H-%M-%S.#ms");

    REQUIRE(rendered.size() >= 3);
    CHECK(rendered.substr(rendered.size() - 3) == "123");
}


TEST_CASE("logging timestamp null sentinel returns format string unchanged")
{
    const snapcast::logging::Timestamp timestamp(nullptr);
    CHECK(timestamp.to_string("%H:%M #ms") == "%H:%M #ms");
}
