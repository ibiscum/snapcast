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
#include "common/message/server_settings.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <sstream>
#include <vector>


TEST_CASE("ServerSettings defaults are initialized")
{
    const msg::ServerSettings settings;
    CHECK(settings.getBufferMs() == 0);
    CHECK(settings.getLatency() == 0);
    CHECK(settings.getVolume() == 100);
    CHECK(!settings.isMuted());
}


TEST_CASE("ServerSettings clamps volume to percentage range")
{
    msg::ServerSettings settings;
    settings.setVolume(35);
    CHECK(settings.getVolume() == 35);

    settings.setVolume(101);
    CHECK(settings.getVolume() == 100);
}


TEST_CASE("ServerSettings roundtrip preserves values")
{
    msg::ServerSettings settings;
    settings.setBufferMs(125);
    settings.setLatency(45);
    settings.setVolume(77);
    settings.setMuted(true);

    std::ostringstream stream(std::ios::binary);
    settings.serialize(stream);
    const std::string serialized = stream.str();
    REQUIRE(!serialized.empty());

    std::vector<char> data(serialized.begin(), serialized.end());
    msg::BaseMessage base;
    base.deserialize(data.data());

    msg::ServerSettings decoded;
    decoded.deserialize(base, data.data() + base.getSize());
    CHECK(decoded.getBufferMs() == 125);
    CHECK(decoded.getLatency() == 45);
    CHECK(decoded.getVolume() == 77);
    CHECK(decoded.isMuted());
}


TEST_CASE("ServerSettings getters fall back to defaults for missing fields")
{
    msg::ServerSettings settings;
    settings.msg = json::object();

    CHECK(settings.getBufferMs() == 0);
    CHECK(settings.getLatency() == 0);
    CHECK(settings.getVolume() == 100);
    CHECK_FALSE(settings.isMuted());
}


TEST_CASE("ServerSettings getters fall back to defaults for invalid types")
{
    msg::ServerSettings settings;
    settings.msg = json{{"bufferMs", "invalid"}, {"latency", "invalid"}, {"volume", "invalid"}, {"muted", "invalid"}};

    CHECK(settings.getBufferMs() == 0);
    CHECK(settings.getLatency() == 0);
    CHECK(settings.getVolume() == 100);
    CHECK_FALSE(settings.isMuted());
}
