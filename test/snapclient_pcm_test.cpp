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
#include "client/snapclient_pcm.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>


TEST_CASE("Snapclient PCM lookup matches by index when soundcard is numeric")
{
    const std::vector<player::PcmDevice> devices{
        {0, "default", "Default output"},
        {3, "hw:3", "USB DAC"},
    };

    const auto selected = snapclient::findPcmDevice(devices, "3");
    REQUIRE(selected.has_value());
    CHECK(selected->idx == 3);
    CHECK(selected->name == "hw:3");
}


TEST_CASE("Snapclient PCM lookup matches by substring when soundcard is not numeric")
{
    const std::vector<player::PcmDevice> devices{
        {0, "default", "Default output"},
        {5, "alsa_output.usb-DAC", "USB DAC"},
    };

    const auto selected = snapclient::findPcmDevice(devices, "usb-DAC");
    REQUIRE(selected.has_value());
    CHECK(selected->idx == 5);
}


TEST_CASE("Snapclient PCM lookup returns no match for unknown device")
{
    const std::vector<player::PcmDevice> devices{
        {0, "default", "Default output"},
        {5, "alsa_output.usb-DAC", "USB DAC"},
    };

    CHECK_FALSE(snapclient::findPcmDevice(devices, "missing-card").has_value());
}


TEST_CASE("Snapclient PCM lookup tolerates numeric overflow input")
{
    const std::vector<player::PcmDevice> devices{
        {7, "card-7", "Card seven"},
    };

    CHECK_FALSE(snapclient::findPcmDevice(devices, "999999999999999999999999").has_value());
}
