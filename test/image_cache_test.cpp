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
#include "server/image_cache.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

TEST_CASE("ImageCache replaces previous image for the same key")
{
    auto& cache = ImageCache::instance();

    const auto first = cache.setImage("stream-test-replace", "image-1", "jpg");
    const auto second = cache.setImage("stream-test-replace", "image-2", "jpg");

    REQUIRE(first != second);
    CHECK_FALSE(cache.getImage(first).has_value());
    REQUIRE(cache.getImage(second).has_value());
    CHECK(cache.getImage(second).value() == "image-2");

    cache.clear("stream-test-replace");
}

TEST_CASE("ImageCache clears image when empty payload is set")
{
    auto& cache = ImageCache::instance();

    const auto url = cache.setImage("stream-test-clear", "image-data", "png");
    REQUIRE(cache.getImage(url).has_value());

    const auto cleared = cache.setImage("stream-test-clear", "", "png");
    CHECK(cleared.empty());
    CHECK_FALSE(cache.getImage(url).has_value());
}
