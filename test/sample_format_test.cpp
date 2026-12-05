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
#include "common/sample_format.hpp"
#include "common/snap_exception.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include "throw_expectation.hpp"


TEST_CASE("SampleFormat parses wildcard fields")
{
    const SampleFormat format("*:*:*");
    CHECK(format.rate() == 0);
    CHECK(format.bits() == 0);
    CHECK(format.channels() == 0);
    CHECK(!format.isInitialized());
}

TEST_CASE("SampleFormat supports partial wildcards")
{
    const SampleFormat format("48000:*:2");
    CHECK(format.rate() == 48000);
    CHECK(format.bits() == 0);
    CHECK(format.channels() == 2);
    CHECK(format.sampleSize() == 0);
    CHECK(format.frameSize() == 0);
    CHECK(format.isInitialized());
}

TEST_CASE("SampleFormat default constructor initializes zero format")
{
    const SampleFormat format;
    CHECK(format.rate() == 0);
    CHECK(format.bits() == 0);
    CHECK(format.channels() == 0);
    CHECK(format.sampleSize() == 0);
    CHECK(format.frameSize() == 0);
    CHECK(format.toString() == "0:0:0");
    CHECK(format.msRate() == 0.0);
    CHECK(format.usRate() == 0.0);
    CHECK(format.nsRate() == 0.0);
}


TEST_CASE("SampleFormat handles 24-bit samples as padded 32-bit")
{
    const SampleFormat format(48000, 24, 2);
    CHECK(format.sampleSize() == 4);
    CHECK(format.frameSize() == 8);
}

TEST_CASE("SampleFormat parses numeric format string")
{
    const SampleFormat format("48000:16:2");
    CHECK(format.rate() == 48000);
    CHECK(format.bits() == 16);
    CHECK(format.channels() == 2);
    CHECK(format.sampleSize() == 2);
    CHECK(format.frameSize() == 4);
    CHECK(format.msRate() == 48.0);
    CHECK(format.toString() == "48000:16:2");
}


TEST_CASE("SampleFormat rejects malformed and out-of-range values")
{
    SNAPCAST_CHECK_THROWS_AS(SampleFormat("48000:16"), SnapException);
    SNAPCAST_CHECK_THROWS_AS(SampleFormat("48000:70000:2"), SnapException);
    SNAPCAST_CHECK_THROWS_AS(SampleFormat("4294967296:16:2"), SnapException);
    SNAPCAST_CHECK_THROWS_AS(SampleFormat("48000:16:70000"), SnapException);
    CHECK_THROWS(SampleFormat("48000:not-a-number:2"));
}
