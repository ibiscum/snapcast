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
#include "server/streamreader/metadata.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

// standard headers
#include <vector>


TEST_CASE("Metadata clears field on invalid type update")
{
    Metadata metadata;
    metadata.fromJson(json::parse(R"({"duration": 12.5})"));
    REQUIRE(metadata.duration.has_value());

    REQUIRE_NOTHROW(metadata.fromJson(json::parse(R"({"duration": "invalid"})")));
    CHECK_FALSE(metadata.duration.has_value());
}


TEST_CASE("Metadata ignores malformed artData without throwing")
{
    Metadata metadata;
    metadata.fromJson(json::parse(R"({"artData": {"data": "abc", "extension": "jpg"}})"));
    REQUIRE(metadata.art_data.has_value());

    REQUIRE_NOTHROW(metadata.fromJson(json::parse(R"({"artData": {"data": 123, "extension": "jpg"}})")));
    CHECK_FALSE(metadata.art_data.has_value());
}


TEST_CASE("Metadata fromJson clears previously set fields when tags are missing")
{
    Metadata metadata;
    metadata.fromJson(json::parse(R"({"title":"track","duration":12.5,"artData":{"data":"abc","extension":"jpg"}})"));
    REQUIRE(metadata.title.has_value());
    REQUIRE(metadata.duration.has_value());
    REQUIRE(metadata.art_data.has_value());

    metadata.fromJson(json::parse(R"({})"));
    CHECK_FALSE(metadata.title.has_value());
    CHECK_FALSE(metadata.duration.has_value());
    CHECK_FALSE(metadata.art_data.has_value());
}


TEST_CASE("Metadata toJson serializes and omits artData appropriately")
{
    Metadata metadata;
    metadata.title = "track";
    metadata.art_data = Metadata::ArtData{"YWJj", "jpg"};

    const auto with_art = metadata.toJson();
    REQUIRE(with_art.contains("artData"));
    CHECK(with_art["artData"]["data"] == "YWJj");
    CHECK(with_art["artData"]["extension"] == "jpg");

    metadata.art_data = std::nullopt;
    const auto without_art = metadata.toJson();
    CHECK_FALSE(without_art.contains("artData"));
}


TEST_CASE("Metadata equality compares fields directly")
{
    Metadata first;
    first.title = "track";
    first.artist = std::vector<std::string>{"artist"};
    first.art_data = Metadata::ArtData{"YWJj", "jpg"};

    Metadata second = first;
    CHECK(first == second);

    second.title = "other";
    CHECK_FALSE(first == second);
}


TEST_CASE("Metadata ignores incomplete artData object")
{
    Metadata metadata;
    metadata.fromJson(json::parse(R"({"artData": {"data": "abc", "extension": "jpg"}})"));
    REQUIRE(metadata.art_data.has_value());

    REQUIRE_NOTHROW(metadata.fromJson(json::parse(R"({"artData": {"data": "abc"}})")));
    CHECK_FALSE(metadata.art_data.has_value());
}
