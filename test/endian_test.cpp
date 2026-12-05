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
#include "common/endian.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <cstdint>


TEST_CASE("endian swap macros preserve expression semantics")
{
    const uint16_t val16 = 0x1234;
    const uint32_t val32 = 0x12345678;
    const uint64_t val64 = 0x0123456789ABCDEFULL;
#ifdef IS_BIG_ENDIAN
    CHECK(SWAP_16(val16) == static_cast<uint16_t>(0x3412));
    CHECK(SWAP_32(val32) == static_cast<uint32_t>(0x78563412));
    CHECK(SWAP_64(val64) == static_cast<uint64_t>(0xEFCDAB8967452301ULL));
#else
    CHECK(SWAP_16(val16) == val16);
    CHECK(SWAP_32(val32) == val32);
    CHECK(SWAP_64(val64) == val64);
#endif

    CHECK((SWAP_16(val16) + 1) == static_cast<uint16_t>(SWAP_16(val16)) + 1);
}


TEST_CASE("endian swap specializations map through swap macros")
{
    const int8_t val8 = 0x12;
    const int16_t val16 = 0x1234;
    const int32_t val32 = 0x12345678;
    const auto val64 = static_cast<int64_t>(0x0123456789ABCDEFULL);

    CHECK(endian::swap(val8) == val8);
    CHECK(endian::swap(val16) == static_cast<int16_t>(SWAP_16(val16)));
    CHECK(endian::swap(val32) == static_cast<int32_t>(SWAP_32(val32)));
    CHECK(endian::swap(val64) == static_cast<int64_t>(SWAP_64(val64)));
}


TEST_CASE("endian swap is an involution for signed integer specializations")
{
    const int16_t v16 = static_cast<int16_t>(0x81F0);
    const int32_t v32 = static_cast<int32_t>(0x8123F0AA);
    const int64_t v64 = static_cast<int64_t>(0x8123456789ABCDEFULL);

    CHECK(endian::swap(endian::swap(v16)) == v16);
    CHECK(endian::swap(endian::swap(v32)) == v32);
    CHECK(endian::swap(endian::swap(v64)) == v64);
}
