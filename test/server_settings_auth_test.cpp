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
#include "server/server_settings.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

TEST_CASE("ServerSettings::Authorization init keeps previous state when new config is invalid")
{
    ServerSettings::Authorization auth;
    auth.init({"admin:*"}, {"badaix:secret:admin"});

    REQUIRE(auth.users.size() == 1);
    REQUIRE(auth.roles.size() == 1);
    REQUIRE(auth.users.front().name == "badaix");
    REQUIRE(auth.users.front().role != nullptr);
    REQUIRE(auth.users.front().role->role == "admin");

    REQUIRE_THROWS_AS(auth.init({"admin:*"}, {"alice:secret:missing"}), SnapException);

    REQUIRE(auth.users.size() == 1);
    REQUIRE(auth.roles.size() == 1);
    CHECK(auth.users.front().name == "badaix");
    REQUIRE(auth.users.front().role != nullptr);
    CHECK(auth.users.front().role->role == "admin");
    REQUIRE(auth.users.front().role->permissions.size() == 1);
    CHECK(auth.users.front().role->permissions.front() == "*");
}
