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
#include "common/version.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <optional>
#include <regex>
#include <string>


namespace
{

struct SemanticVersion
{
    int major{0};
    int minor{0};
    int patch{0};
    std::string prerelease;
    std::string build_metadata;
};

std::optional<SemanticVersion> parse_semantic_version(const std::string& value)
{
    static const std::regex kSemanticVersionRegex(
        R"(^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)(?:-((?:0|[1-9]\d*|[0-9A-Za-z-][0-9A-Za-z-]*)(?:\.(?:0|[1-9]\d*|[0-9A-Za-z-][0-9A-Za-z-]*))*))?(?:\+([0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*))?$)");
    std::smatch match;
    if (!std::regex_match(value, match, kSemanticVersionRegex))
        return std::nullopt;

    SemanticVersion parsed;
    parsed.major = std::stoi(match[1].str());
    parsed.minor = std::stoi(match[2].str());
    parsed.patch = std::stoi(match[3].str());
    parsed.prerelease = match[4].matched ? match[4].str() : std::string{};
    parsed.build_metadata = match[5].matched ? match[5].str() : std::string{};
    return parsed;
}

} // namespace


TEST_CASE("version rev with zero length returns full revision")
{
    CHECK(version::rev() == std::string(version::revision));
    CHECK(version::rev(0) == std::string(version::revision));
}


TEST_CASE("version rev truncates safely")
{
    const auto full = version::rev();
    const auto short_rev = version::rev(8);
    CHECK(short_rev.size() <= 8);
    CHECK(full.substr(0, short_rev.size()) == short_rev);
}


TEST_CASE("version code is consistent with compile-time value")
{
#ifdef VERSION
    CHECK(std::string(version::code) == std::string(VERSION));
    const auto parsed = parse_semantic_version(std::string(version::code));
    REQUIRE(parsed.has_value());
    CHECK(parsed->major >= 0);
    CHECK(parsed->minor >= 0);
    CHECK(parsed->patch >= 0);
#else
    CHECK(std::string(version::code).empty());
#endif
}


TEST_CASE("semantic version parser accepts valid and rejects invalid examples")
{
    REQUIRE(parse_semantic_version("0.35.0-ibiscum.1").has_value());
    REQUIRE(parse_semantic_version("1.2.3").has_value());
    REQUIRE(parse_semantic_version("1.2.3+build.5").has_value());
    REQUIRE(parse_semantic_version("1.2.3-rc.1+build.5").has_value());

    CHECK_FALSE(parse_semantic_version("1.2").has_value());
    CHECK_FALSE(parse_semantic_version("01.2.3").has_value());
    CHECK_FALSE(parse_semantic_version("1.02.3").has_value());
    CHECK_FALSE(parse_semantic_version("1.2.03").has_value());
    CHECK_FALSE(parse_semantic_version("1.2.3-").has_value());
}


TEST_CASE("version compile_time_options format is stable")
{
    const auto options = version::compile_time_options();
    REQUIRE_FALSE(options.empty());

    if (options == "none")
    {
        CHECK(options == "none");
    }
    else
    {
        CHECK(options.find("HAS_") != std::string::npos);
        CHECK(options.find(", ,") == std::string::npos);
        CHECK(options.front() != ',');
        CHECK(options.back() != ',');
    }
}
