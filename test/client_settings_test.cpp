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
#include "client/client_settings.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>


TEST_CASE("ClientSettings defaults are initialized")
{
    const ClientSettings settings;
    CHECK(settings.instance == 1);
    CHECK(settings.logging.filter == "*:info");
    CHECK(settings.player.sharing_mode == ClientSettings::SharingMode::unspecified);
    CHECK(settings.player.mixer.mode == ClientSettings::Mixer::Mode::software);
}


TEST_CASE("ClientSettings server SSL detection follows URI scheme")
{
    ClientSettings settings;
    CHECK_FALSE(settings.server.isSsl());

    settings.server.uri.scheme = "tcp";
    CHECK_FALSE(settings.server.isSsl());

    settings.server.uri.scheme = "ws";
    CHECK_FALSE(settings.server.isSsl());

    settings.server.uri.scheme = "https";
    CHECK_FALSE(settings.server.isSsl());

    settings.server.uri.scheme = "wss";
    CHECK(settings.server.isSsl());
}


TEST_CASE("ClientSettings server auth and certificate options are disabled by default")
{
    const ClientSettings settings;
    CHECK_FALSE(settings.server.auth.has_value());
    CHECK_FALSE(settings.server.server_certificate.has_value());
}


TEST_CASE("ClientSettings path and sink defaults are empty")
{
    const ClientSettings settings;
    CHECK(settings.logging.sink.empty());
    CHECK(settings.server.certificate.empty());
    CHECK(settings.server.certificate_key.empty());
    CHECK(settings.server.key_password.empty());
}
