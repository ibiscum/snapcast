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
#include "client/controller.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <algorithm>
#include <unordered_set>


TEST_CASE("Controller supported player names include file backend once and are unique")
{
    const auto players = Controller::getSupportedPlayerNames();
    REQUIRE_FALSE(players.empty());
    CHECK(players.back() == "file");
    CHECK(std::count(players.begin(), players.end(), std::string("file")) == 1);

    const std::unordered_set<std::string> unique_players(players.begin(), players.end());
    CHECK(unique_players.size() == players.size());
}
