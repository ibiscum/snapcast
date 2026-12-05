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
#include "common/resampler.hpp"
#ifndef HAS_SOXR
#include "common/snap_exception.hpp"
#endif

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <memory>


TEST_CASE("Resampler detects channel-count changes as conversion")
{
    const SampleFormat stereo16(48000, 16, 2);
    const SampleFormat mono16(48000, 16, 1);
    Resampler resampler(stereo16, mono16);

#ifdef HAS_SOXR
    CHECK(resampler.resamplingNeeded());
#else
    CHECK_FALSE(resampler.resamplingNeeded());
#endif
}


TEST_CASE("Resampler does not require conversion for equal formats")
{
    const SampleFormat format(44100, 16, 2);
    Resampler resampler(format, format);
    CHECK_FALSE(resampler.resamplingNeeded());
}


TEST_CASE("Resampler passes through data when formats are equal")
{
    const SampleFormat format(48000, 16, 2);
    Resampler resampler(format, format);

    auto chunk = std::make_shared<msg::PcmChunk>(format, 1);
    chunk->setFrameCount(2);
    REQUIRE(chunk->payload != nullptr);
    chunk->payload[0] = 0x11;
    chunk->payload[1] = 0x22;
    chunk->payload[2] = 0x33;
    chunk->payload[3] = 0x44;

    auto pass_through = resampler.resample(chunk);
    REQUIRE(pass_through == chunk);

    auto copied = resampler.resample(*chunk);
    REQUIRE(copied != nullptr);
    CHECK(copied->payloadSize == chunk->payloadSize);
    REQUIRE(copied->payload != nullptr);
    CHECK(copied->payload[0] == chunk->payload[0]);
    CHECK(copied->payload[1] == chunk->payload[1]);
    CHECK(copied->payload[2] == chunk->payload[2]);
    CHECK(copied->payload[3] == chunk->payload[3]);
}


#ifndef HAS_SOXR
TEST_CASE("Resampler without soxr rejects channel conversion")
{
    const SampleFormat stereo16(48000, 16, 2);
    const SampleFormat mono16(48000, 16, 1);
    CHECK_THROWS_AS(Resampler(stereo16, mono16), SnapException);
}

TEST_CASE("Resampler without soxr rejects sample-rate conversion")
{
    const SampleFormat in_format(44100, 16, 2);
    const SampleFormat out_format(48000, 16, 2);
    CHECK_THROWS_AS(Resampler(in_format, out_format), SnapException);
}
#else
TEST_CASE("Resampler with soxr detects sample-rate conversion")
{
    const SampleFormat in_format(44100, 16, 2);
    const SampleFormat out_format(48000, 16, 2);
    Resampler resampler(in_format, out_format);
    CHECK(resampler.resamplingNeeded());
}
#endif
