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
#include "common/message/pcm_chunk.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <array>


TEST_CASE("PcmChunk handles uninitialized format safely")
{
    msg::PcmChunk chunk;
    chunk.timestamp = tv(1, 200);

    std::array<char, 8> out{};
    CHECK(chunk.readFrames(out.data(), 4) == 0);
    CHECK(chunk.getFrameCount() == 0);
    CHECK(chunk.getSampleCount() == 0);
    CHECK(chunk.durationMs() == 0.0);
    CHECK(chunk.duration<chronos::usec>().count() == 0);
    CHECK(chunk.durationLeft<chronos::usec>().count() == 0);
    CHECK(chunk.start() == chronos::time_point_clk(chronos::sec(1) + chronos::usec(200)));
}


TEST_CASE("PcmChunk frame reading advances index and clamps at end")
{
    const SampleFormat format(48000, 16, 2);
    msg::PcmChunk chunk(format, 1);
    REQUIRE(chunk.payload != nullptr);

    // 1ms at 48kHz => 48 frames, each frame 4 bytes.
    chunk.setFrameCount(2);
    REQUIRE(chunk.payload != nullptr);
    chunk.payload[0] = 0x11;
    chunk.payload[1] = 0x22;
    chunk.payload[2] = 0x33;
    chunk.payload[3] = 0x44;
    chunk.payload[4] = 0x55;
    chunk.payload[5] = 0x66;
    chunk.payload[6] = 0x77;
    chunk.payload[7] = static_cast<char>(0x88);

    std::array<char, 8> out{};
    CHECK(chunk.readFrames(out.data(), 1) == 1);
    CHECK(out[0] == 0x11);
    CHECK(out[1] == 0x22);
    CHECK(out[2] == 0x33);
    CHECK(out[3] == 0x44);
    CHECK(!chunk.isEndOfChunk());

    CHECK(chunk.readFrames(out.data() + 4, 10) == 1);
    CHECK(out[4] == 0x55);
    CHECK(out[5] == 0x66);
    CHECK(out[6] == 0x77);
    CHECK(static_cast<unsigned char>(out[7]) == 0x88);
    CHECK(chunk.isEndOfChunk());
}


TEST_CASE("PcmChunk negative frame count is clamped to zero")
{
    const SampleFormat format(48000, 16, 2);
    msg::PcmChunk chunk(format, 1);
    chunk.setFrameCount(-1);
    CHECK(chunk.getFrameCount() == 0);
    CHECK(chunk.payloadSize == 0);
}


TEST_CASE("PcmChunk clamps read index after shrinking frame count")
{
    const SampleFormat format(48000, 16, 2);
    msg::PcmChunk chunk(format, 1);
    chunk.setFrameCount(4);
    REQUIRE(chunk.getFrameCount() == 4);

    CHECK(chunk.readFrames(nullptr, 3) == 3);
    CHECK_FALSE(chunk.isEndOfChunk());

    chunk.setFrameCount(1);
    CHECK(chunk.getFrameCount() == 1);
    CHECK(chunk.isEndOfChunk());

    std::array<char, 4> out{{0x5A, 0x5A, 0x5A, 0x5A}};
    CHECK(chunk.readFrames(out.data(), 1) == 0);
    CHECK(out[0] == 0x5A);
    CHECK(chunk.durationLeft<chronos::usec>().count() == 0);
}
