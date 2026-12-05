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
#include "common/popl.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <string>
#include <vector>


TEST_CASE("popl version macro matches bundled header version")
{
    CHECK(std::string(POPL_VERSION) == "1.3.1");
}


TEST_CASE("popl parser stops option parsing after double dash")
{
    popl::OptionParser op("test parser");
    auto switch_option = op.add<popl::Switch>("v", "verbose", "verbosity");

    const std::vector<std::string> args_storage = {"prog", "-v", "--", "--unknown", "-x", "tail"};
    std::vector<const char*> argv;
    argv.reserve(args_storage.size());
    for (const auto& arg : args_storage)
        argv.push_back(arg.c_str());

    op.parse(static_cast<int>(argv.size()), argv.data());

    CHECK(switch_option->is_set());
    CHECK(op.unknown_options().empty());
    REQUIRE(op.non_option_args().size() == 3);
    CHECK(op.non_option_args()[0] == "--unknown");
    CHECK(op.non_option_args()[1] == "-x");
    CHECK(op.non_option_args()[2] == "tail");
}


TEST_CASE("popl parser reports unknown options and continues parsing")
{
    popl::OptionParser op("test parser");
    auto switch_option = op.add<popl::Switch>("v", "verbose", "verbosity");

    const std::vector<std::string> args_storage = {"prog", "--unknown", "-v", "tail"};
    std::vector<const char*> argv;
    argv.reserve(args_storage.size());
    for (const auto& arg : args_storage)
        argv.push_back(arg.c_str());

    op.parse(static_cast<int>(argv.size()), argv.data());

    CHECK(switch_option->is_set());
    REQUIRE(op.unknown_options().size() == 1);
    CHECK(op.unknown_options().front() == "--unknown");
    REQUIRE(op.non_option_args().size() == 1);
    CHECK(op.non_option_args()[0] == "tail");
}
