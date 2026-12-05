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
#include "server/jwt.hpp"
#include "common/base64.h"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

TEST_CASE("Jwt parse failure does not overwrite existing claims")
{
    Jwt jwt;
    jwt.setSub("trusted-user");

    const nlohmann::json header = {{"typ", "JWT"}, {"alg", "RS256"}};
    const nlohmann::json payload = {{"sub", "attacker-user"}};
    const std::string token = base64url_encode(header.dump()) + "." + base64url_encode(payload.dump()) + ".invalid-signature";

    REQUIRE_FALSE(jwt.parse(token, "not-a-certificate"));
    REQUIRE(jwt.getSub().has_value());
    CHECK(jwt.getSub().value() == "trusted-user");
}

TEST_CASE("Jwt parse rejects unsupported header algorithm")
{
    Jwt jwt;

    const nlohmann::json header = {{"typ", "JWT"}, {"alg", "none"}};
    const nlohmann::json payload = {{"sub", "attacker-user"}};
    const std::string token = base64url_encode(header.dump()) + "." + base64url_encode(payload.dump()) + ".invalid-signature";

    REQUIRE_FALSE(jwt.parse(token, "not-a-certificate"));
    CHECK_FALSE(jwt.getSub().has_value());
}
