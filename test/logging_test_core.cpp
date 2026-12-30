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
#include <spdlog/spdlog.h>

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


TEST_CASE("snapclient-style logging setup keeps debug and trace available for --logfilter")
{
    snapcast::logging::Filter filter;
    filter.add_filter("*:warning");
    filter.add_filter("Stream:trace");
    filter.add_filter("Alsa:debug");
    filter.add_filter("Controller:debug");
    snapcast::logging::Log::init_stdout(filter, "%Y-%m-%d %H-%M-%S.#ms [#severity] (#tag_func)");

    snapcast::logging::Metadata streamTrace{
        snapcast::logging::Severity::trace, snapcast::logging::Tag("Stream"), snapcast::logging::Function(nullptr), snapcast::logging::Timestamp(nullptr)};
    snapcast::logging::Metadata alsaDebug{
        snapcast::logging::Severity::debug, snapcast::logging::Tag("Alsa"), snapcast::logging::Function(nullptr), snapcast::logging::Timestamp(nullptr)};
    snapcast::logging::Metadata wildcardDebug{
        snapcast::logging::Severity::debug, snapcast::logging::Tag("Unknown"), snapcast::logging::Function(nullptr), snapcast::logging::Timestamp(nullptr)};

    REQUIRE(snapcast::logging::Log::filter().match(streamTrace));
    REQUIRE(snapcast::logging::Log::filter().match(alsaDebug));
    REQUIRE_FALSE(snapcast::logging::Log::filter().match(wildcardDebug));

    snapcast::logging::Log::logger()->set_level(spdlog::level::trace);
    CHECK(snapcast::logging::Log::logger()->should_log(spdlog::level::trace));
    CHECK(snapcast::logging::Log::logger()->should_log(spdlog::level::debug));
}


TEST_CASE("snapserver-style logging setup keeps debug and trace available for --logging.filter")
{
    snapcast::logging::Filter filter;
    filter.add_filter("*:warning");
    filter.add_filter("PipeStream:debug");
    filter.add_filter("PcmStream:trace");
    filter.add_filter("AsioStream:trace");
    filter.add_filter("FlacEnc:trace");
    snapcast::logging::Log::init_stdout(filter, "%Y-%m-%d %H-%M-%S.#ms [#severity] (#tag_func)");

    snapcast::logging::Metadata pcmTrace{
        snapcast::logging::Severity::trace, snapcast::logging::Tag("PcmStream"), snapcast::logging::Function(nullptr), snapcast::logging::Timestamp(nullptr)};
    snapcast::logging::Metadata pipeDebug{
        snapcast::logging::Severity::debug, snapcast::logging::Tag("PipeStream"), snapcast::logging::Function(nullptr), snapcast::logging::Timestamp(nullptr)};
    snapcast::logging::Metadata wildcardDebug{
        snapcast::logging::Severity::debug, snapcast::logging::Tag("Unknown"), snapcast::logging::Function(nullptr), snapcast::logging::Timestamp(nullptr)};

    REQUIRE(snapcast::logging::Log::filter().match(pcmTrace));
    REQUIRE(snapcast::logging::Log::filter().match(pipeDebug));
    REQUIRE_FALSE(snapcast::logging::Log::filter().match(wildcardDebug));

    snapcast::logging::Log::logger()->set_level(spdlog::level::trace);
    CHECK(snapcast::logging::Log::logger()->should_log(spdlog::level::trace));
    CHECK(snapcast::logging::Log::logger()->should_log(spdlog::level::debug));
}
