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


#ifndef HAS_SOXR
TEST_CASE("Resampler without soxr rejects channel conversion")
{
    const SampleFormat stereo16(48000, 16, 2);
    const SampleFormat mono16(48000, 16, 1);
    CHECK_THROWS_AS(Resampler(stereo16, mono16), SnapException);
}
#endif
