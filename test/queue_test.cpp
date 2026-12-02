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
#include "common/queue.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <chrono>
#include <future>
#include <thread>


TEST_CASE("Queue pop returns already queued element")
{
    Queue<int> queue;
    queue.push(42);
    CHECK(queue.pop() == 42);
}


TEST_CASE("Queue wait_for returns false on timeout when empty")
{
    Queue<int> queue;
    CHECK(!queue.wait_for(std::chrono::milliseconds(2)));
}


TEST_CASE("Queue wait_for can be aborted")
{
    Queue<int> queue;
    auto waiter = std::async(std::launch::async, [&queue]() { return queue.wait_for(std::chrono::milliseconds(200)); });

    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    queue.abort_wait();

    REQUIRE(waiter.wait_for(std::chrono::milliseconds(200)) == std::future_status::ready);
    CHECK(!waiter.get());
}


TEST_CASE("Queue try_pop returns pushed value")
{
    Queue<int> queue;
    queue.push(7);
    int value = 0;
    REQUIRE(queue.try_pop(value, std::chrono::milliseconds(10)));
    CHECK(value == 7);
}
