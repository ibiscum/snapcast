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

#include "server/publishZeroConf/publish_mdns.hpp"

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <stdexcept>


TEST_CASE("mDNSService stores name and valid port")
{
    const mDNSService service("_snapcast._tcp", 1704);

    CHECK(service.name_ == "_snapcast._tcp");
    CHECK(service.port_ == 1704);
}


TEST_CASE("mDNSService rejects out-of-range port")
{
    REQUIRE_THROWS_AS(mDNSService("_snapcast._tcp", static_cast<size_t>(std::numeric_limits<uint16_t>::max()) + 1), std::out_of_range);
}
