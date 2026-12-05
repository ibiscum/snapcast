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
#include "server/streamreader/watchdog.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

using namespace std::chrono_literals;

TEST_CASE("Watchdog fires after start")
{
    boost::asio::io_context ioc;
    streamreader::Watchdog watchdog(ioc.get_executor());
    int fired = 0;

    watchdog.start(std::chrono::milliseconds(1), [&](std::chrono::milliseconds) { ++fired; });
    ioc.run_for(std::chrono::milliseconds(20));

    CHECK(fired == 1);
}

TEST_CASE("Watchdog stop disables subsequent trigger")
{
    boost::asio::io_context ioc;
    streamreader::Watchdog watchdog(ioc.get_executor());
    int fired = 0;

    watchdog.start(std::chrono::milliseconds(1), [&](std::chrono::milliseconds) { ++fired; });
    watchdog.stop();
    watchdog.trigger();
    ioc.run_for(std::chrono::milliseconds(20));

    CHECK(fired == 0);
}

TEST_CASE("Watchdog trigger postpones timeout")
{
    boost::asio::io_context ioc;
    streamreader::Watchdog watchdog(ioc.get_executor());
    int fired = 0;

    watchdog.start(30ms, [&](std::chrono::milliseconds) { ++fired; });
    ioc.run_for(10ms);
    watchdog.trigger();
    ioc.run_for(15ms);
    CHECK(fired == 0);

    ioc.run_for(30ms);
    CHECK(fired == 1);
}

TEST_CASE("Watchdog zero timeout does not arm timer")
{
    boost::asio::io_context ioc;
    streamreader::Watchdog watchdog(ioc.get_executor());
    int fired = 0;

    watchdog.start(0ms, [&](std::chrono::milliseconds) { ++fired; });
    ioc.run_for(20ms);

    CHECK(fired == 0);
}
