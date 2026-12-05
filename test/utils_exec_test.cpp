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
#include "common/utils.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include "throw_expectation.hpp"

// standard headers
#include <fstream>
#include <stdexcept>


#ifndef WINDOWS
TEST_CASE("execGetOutput executes command without shell expansion")
{
    const auto marker = std::string("/tmp/snapcast_exec_marker_") + generateUUID();
    const auto payload = std::string("safe;touch ") + marker;
    const auto output = execGetOutput({"echo", payload});
    CHECK(output == payload);

    std::ifstream markerFile(marker);
    CHECK_FALSE(markerFile.good());
}


TEST_CASE("execGetOutput returns empty for empty command")
{
    CHECK(execGetOutput({}).empty());
}


TEST_CASE("execGetOutput returns empty for missing executable")
{
    CHECK(execGetOutput({"snapcast-command-that-does-not-exist-" + generateUUID()}).empty());
}


TEST_CASE("splitCommandArgs parses quoted arguments and preserves metacharacters")
{
    const auto args = splitCommandArgs(R"(--name "Music Assistant" --script 'safe;touch /tmp/nope')");
    REQUIRE(args.size() == 4);
    CHECK(args[0] == "--name");
    CHECK(args[1] == "Music Assistant");
    CHECK(args[2] == "--script");
    CHECK(args[3] == "safe;touch /tmp/nope");
}


TEST_CASE("splitCommandArgs rejects unterminated quotes")
{
    SNAPCAST_CHECK_THROWS_AS(splitCommandArgs(R"(--name "unterminated)"), std::invalid_argument);
}


TEST_CASE("splitCommandArgs parses script control style params")
{
    const auto args = splitCommandArgs(R"(--foo bar --title "Living Room" --path "/tmp/a b")");
    REQUIRE(args.size() == 6);
    CHECK(args[0] == "--foo");
    CHECK(args[1] == "bar");
    CHECK(args[2] == "--title");
    CHECK(args[3] == "Living Room");
    CHECK(args[4] == "--path");
    CHECK(args[5] == "/tmp/a b");
}


TEST_CASE("splitCommandArgs handles escaped spaces and trailing backslash")
{
    const auto args = splitCommandArgs(R"(--path /tmp/a\ b --suffix test\\)");
    REQUIRE(args.size() == 4);
    CHECK(args[0] == "--path");
    CHECK(args[1] == "/tmp/a b");
    CHECK(args[2] == "--suffix");
    CHECK(args[3] == R"(test\)");
}
#endif
