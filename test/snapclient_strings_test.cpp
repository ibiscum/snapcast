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
#include "client/snapclient_strings.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>


TEST_CASE("Snapclient missing host message points to URL argument")
{
    const auto message = snapclient::missingHostConfigurationMessage();
    CHECK(message.find("--host") == std::string::npos);
    CHECK(message.find("server URL as the last command line argument") != std::string::npos);
}


TEST_CASE("Snapclient no options message is properly quoted")
{
    CHECK(snapclient::noPlayerOptionsMessage("file") == "No options available for \"file\"\n");
}
