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
#include "server/authinfo.hpp"
#include "common/base64.h"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

namespace
{

ServerSettings::Authorization makeAuthSettings()
{
    ServerSettings::Authorization auth_settings;
    auth_settings.enabled = true;
    auth_settings.init({"admin:*"}, {"badaix:secret:admin"});
    return auth_settings;
}

} // namespace

TEST_CASE("AuthInfo authenticate supports case-insensitive scheme names")
{
    AuthInfo auth(makeAuthSettings());

    const auto ec = auth.authenticate("  BASIC ", base64_encode("badaix:secret"));
    CHECK_FALSE(ec);
    CHECK(auth.isAuthenticated());
    CHECK(auth.username() == "badaix");
}

TEST_CASE("AuthInfo authenticate supports plain scheme")
{
    AuthInfo auth(makeAuthSettings());

    const auto ec = auth.authenticate("plain", "badaix:secret");
    CHECK_FALSE(ec);
    CHECK(auth.isAuthenticated());
    CHECK(auth.username() == "badaix");
}

TEST_CASE("AuthInfo authenticate rejects unsupported scheme")
{
    AuthInfo auth(makeAuthSettings());

    const auto ec = auth.authenticate("bearer", "token");
    CHECK(ec == AuthErrc::auth_scheme_not_supported);
    CHECK_FALSE(auth.isAuthenticated());
}
