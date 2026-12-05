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
#include "common/utils/string_utils.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <map>
#include <string>


TEST_CASE("string utils URI encode and decode roundtrip")
{
    const std::string source = "Snapcast / path +%";
    const auto encoded = utils::string::uriEncode(source);
    CHECK(encoded == "Snapcast%20%2F%20path%20%2B%25");
    CHECK(utils::string::uriDecode(encoded) == source);
}


TEST_CASE("string utils URI decode keeps invalid escape sequences intact")
{
    CHECK(utils::string::uriDecode("%") == "%");
    CHECK(utils::string::uriDecode("%2") == "%2");
    CHECK(utils::string::uriDecode("%zz") == "%zz");
    CHECK(utils::string::uriDecode("abc%4G") == "abc%4G");
}


TEST_CASE("string utils uriEncodePath preserves separators and encodes segments")
{
    CHECK(utils::string::uriEncodePath("snap cast/path+part/file%name") == "snap%20cast/path%2Bpart/file%25name");
}


TEST_CASE("string utils split_pairs trims key values and keeps first value per key")
{
    const auto pairs = utils::string::split_pairs(" role : admin , user : alice , role : operator ", ',', ':');
    REQUIRE(pairs.size() == 2);
    CHECK(pairs.at("role") == "admin");
    CHECK(pairs.at("user") == "alice");
}


TEST_CASE("string utils tolower_copy lowercases ascii letters")
{
    CHECK(utils::string::tolower_copy("SnapCast-TEST_123") == "snapcast-test_123");
}


TEST_CASE("string utils split preserves trailing empty element")
{
    const auto parts = utils::string::split("alpha,beta,", ',');
    REQUIRE(parts.size() == 3);
    CHECK(parts[0] == "alpha");
    CHECK(parts[1] == "beta");
    CHECK(parts[2].empty());
}


TEST_CASE("string utils split_left and split_right handle delimiters and missing delimiter")
{
    std::string left;
    std::string right;

    utils::string::split_left("name=value=rest", '=', left, right);
    CHECK(left == "name");
    CHECK(right == "value=rest");

    utils::string::split_right("name=value=rest", '=', left, right);
    CHECK(left == "name=value");
    CHECK(right == "rest");

    utils::string::split_left("nodelem", '=', left, right);
    CHECK(left == "nodelem");
    CHECK(right.empty());
}


TEST_CASE("string utils wildcardMatch is anchored when no edge wildcard is present")
{
    CHECK(utils::string::wildcardMatch("foo*bar", "foobazbar"));
    CHECK_FALSE(utils::string::wildcardMatch("foo*bar", "xfoobazbar"));
    CHECK_FALSE(utils::string::wildcardMatch("foo*bar", "foobazbarx"));
}
