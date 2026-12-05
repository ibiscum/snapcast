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
#include "common/base64.h"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <string>


TEST_CASE("base64 encodes and decodes canonical examples")
{
    CHECK(base64_encode("").empty());
    CHECK(base64_encode("f") == "Zg==");
    CHECK(base64_encode("fo") == "Zm8=");
    CHECK(base64_encode("foo") == "Zm9v");
    CHECK(base64_decode("Zg==") == "f");
    CHECK(base64_decode("Zm8=") == "fo");
    CHECK(base64_decode("Zm9v") == "foo");
}


TEST_CASE("base64url roundtrip removes and restores padding")
{
    const std::string source = "snapcast:/token?x=1&y=2";
    const auto encoded = base64url_encode(source);

    CHECK(encoded.find('=') == std::string::npos);
    CHECK(encoded.find('+') == std::string::npos);
    CHECK(encoded.find('/') == std::string::npos);
    CHECK(base64url_decode(encoded) == source);
}


TEST_CASE("base64 decode ignores trailing invalid data after valid block")
{
    CHECK(base64_decode("Zm9v$") == "foo");
    CHECK(base64url_decode("Zm9v$") == "foo");
}


TEST_CASE("base64 roundtrip preserves embedded null bytes")
{
    const std::string source{"a\0b\0c", 5};
    CHECK(base64_decode(base64_encode(source)) == source);
    CHECK(base64url_decode(base64url_encode(source)) == source);
}


TEST_CASE("base64url translates plus and slash characters")
{
    const std::string source{"\xFB\xFF\xFF", 3};
    CHECK(base64_encode(source) == "+///");
    CHECK(base64url_encode(source) == "-___");
    CHECK(base64url_decode("-___") == source);
}


TEST_CASE("base64url decode accepts missing padding")
{
    CHECK(base64url_decode("Zg") == "f");
    CHECK(base64url_decode("Zm8") == "fo");
    CHECK(base64url_decode("Zm9v") == "foo");
}


TEST_CASE("base64 decode returns empty for invalid leading character")
{
    CHECK(base64_decode("$Zm9v").empty());
    CHECK(base64url_decode("$Zm9v").empty());
}


TEST_CASE("base64url decode with illegal remainder length returns empty result")
{
    CHECK(base64url_decode("Z").empty());
}
