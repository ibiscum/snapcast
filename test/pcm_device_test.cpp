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
#include "client/player/pcm_device.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>


TEST_CASE("PcmDevice default constructor uses sentinel values")
{
    const player::PcmDevice device;
    CHECK(device.idx == -1);
    CHECK(device.name == player::DEFAULT_DEVICE);
    CHECK(device.description.empty());
}


TEST_CASE("PcmDevice value constructor preserves provided fields")
{
    const player::PcmDevice device(3, "hw:3", "USB DAC");
    CHECK(device.idx == 3);
    CHECK(device.name == "hw:3");
    CHECK(device.description == "USB DAC");
}


TEST_CASE("PcmDevice value constructor defaults description to empty")
{
    const player::PcmDevice device(5, "hw:5");
    CHECK(device.idx == 5);
    CHECK(device.name == "hw:5");
    CHECK(device.description.empty());
}
