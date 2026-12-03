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

#include "server/publishZeroConf/publish_zeroconf.hpp"

#include <catch2/catch_test_macros.hpp>

#include <type_traits>


TEST_CASE("PublishZeroConf alias resolves to selected backend")
{
#if defined(HAS_MDNS) && defined(HAS_AVAHI)
    CHECK(std::is_same_v<PublishZeroConf, PublishAvahi>);
#elif defined(HAS_MDNS) && !defined(HAS_AVAHI) && defined(HAS_BONJOUR)
    CHECK(std::is_same_v<PublishZeroConf, PublishBonjour>);
#else
    SUCCEED();
#endif
}
