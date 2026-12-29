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

#include "server/encoder/flac_encoder.hpp"

#include "common/sample_format.hpp"
#include "common/snap_exception.hpp"

#include <catch2/catch_test_macros.hpp>
#include "throw_expectation.hpp"


TEST_CASE("FlacEncoder rejects malformed compression options with trailing content")
{
    encoder::FlacEncoder encoder("2foo");
    const SampleFormat format(48000, 16, 2);

    SNAPCAST_REQUIRE_THROWS_AS(encoder.init([](const encoder::Encoder&, std::shared_ptr<msg::PcmChunk>, double) {}, format), SnapException);
}


TEST_CASE("FlacEncoder rejects non-integer compression options")
{
    encoder::FlacEncoder encoder("2.5");
    const SampleFormat format(48000, 16, 2);

    SNAPCAST_REQUIRE_THROWS_AS(encoder.init([](const encoder::Encoder&, std::shared_ptr<msg::PcmChunk>, double) {}, format), SnapException);
}
