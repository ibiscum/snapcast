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
#include "common/message/client_info.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <sstream>
#include <vector>


TEST_CASE("ClientInfo defaults to full volume and unmuted")
{
    const msg::ClientInfo info;
    CHECK(info.getVolume() == 100);
    CHECK(!info.isMuted());
}


TEST_CASE("ClientInfo clamps volume to percentage range")
{
    msg::ClientInfo info;
    info.setVolume(42);
    CHECK(info.getVolume() == 42);

    info.setVolume(101);
    CHECK(info.getVolume() == 100);

    info.setVolume(65535);
    CHECK(info.getVolume() == 100);
}


TEST_CASE("ClientInfo roundtrip preserves fields")
{
    msg::ClientInfo info;
    info.setVolume(77);
    info.setMuted(true);

    std::ostringstream stream(std::ios::binary);
    info.serialize(stream);
    std::string serialized = stream.str();
    REQUIRE(!serialized.empty());

    std::vector<char> data(serialized.begin(), serialized.end());
    msg::BaseMessage base;
    base.deserialize(data.data());

    msg::ClientInfo decoded;
    decoded.deserialize(base, data.data() + base.getSize());
    CHECK(decoded.getVolume() == 77);
    CHECK(decoded.isMuted());
}


TEST_CASE("ClientInfo accepts zero volume and unmuted state")
{
    msg::ClientInfo info;
    info.setVolume(0);
    info.setMuted(false);

    CHECK(info.getVolume() == 0);
    CHECK_FALSE(info.isMuted());
}


TEST_CASE("ClientInfo falls back to defaults for invalid JSON field types")
{
    msg::ClientInfo info;
    info.msg["volume"] = "loud";
    info.msg["muted"] = 1;

    CHECK(info.getVolume() == 100);
    CHECK_FALSE(info.isMuted());
}


TEST_CASE("ClientInfo clamps out-of-range JSON volume values")
{
    msg::ClientInfo info;
    info.msg["volume"] = 150;
    CHECK(info.getVolume() == 100);

    info.msg["volume"] = -10;
    CHECK(info.getVolume() == 0);
}
