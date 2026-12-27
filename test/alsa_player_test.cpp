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

#include "client/player/alsa_player.hpp"

#include <catch2/catch_test_macros.hpp>


TEST_CASE("ALSA periods normalization enforces documented minimum")
{
    CHECK(player::normalizeAlsaPeriods(std::nullopt) == 4);
    CHECK(player::normalizeAlsaPeriods(1) == 2);
    CHECK(player::normalizeAlsaPeriods(2) == 2);
    CHECK(player::normalizeAlsaPeriods(8) == 8);
}

TEST_CASE("ALSA available frames are clamped to bounded write size")
{
    CHECK(player::clampAlsaFramesAvail(9600, 120, std::nullopt) == 480);
    CHECK(player::clampAlsaFramesAvail(300, 120, std::nullopt) == 300);
    CHECK(player::clampAlsaFramesAvail(4096, 240, 2) == 480);
}
