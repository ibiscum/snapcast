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
#include "common/aixlog.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <chrono>
#include <string>


TEST_CASE("aixlog severity conversion is case-insensitive and honors default")
{
    CHECK(AixLog::to_severity("TRACE") == AixLog::Severity::trace);
    CHECK(AixLog::to_severity("WaRnInG") == AixLog::Severity::warning);
    CHECK(AixLog::to_severity("unknown", AixLog::Severity::error) == AixLog::Severity::error);
}


TEST_CASE("aixlog severity to_string returns expected labels")
{
    CHECK(AixLog::to_string(AixLog::Severity::trace) == "Trace");
    CHECK(AixLog::to_string(AixLog::Severity::warning) == "Warn");
    CHECK(AixLog::to_string(AixLog::Severity::fatal) == "Fatal");
}


TEST_CASE("aixlog timestamp replaces #ms placeholder with three digits")
{
    using clock = std::chrono::system_clock;
    AixLog::Timestamp timestamp(clock::time_point(std::chrono::milliseconds(1700000000123)));
    const std::string rendered = timestamp.to_string("%Y-%m-%d %H-%M-%S.#ms");

    REQUIRE(rendered.size() >= 3);
    CHECK(rendered.substr(rendered.size() - 3) == "123");
}
