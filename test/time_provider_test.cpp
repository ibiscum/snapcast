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
#include "client/time_provider.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <chrono>
#include <cstdint>


namespace
{

void stabilizeDiffToServer(double ms)
{
    auto& timeProvider = TimeProvider::getInstance();
    for (int i = 0; i < 201; ++i)
        timeProvider.setDiffToServer(ms);
}

} // namespace


TEST_CASE("TimeProvider converts timeval to time point correctly")
{
    const tv timeValue(12, 345678);
    const auto point = TimeProvider::toTimePoint(timeValue);
    CHECK(TimeProvider::sinceEpoch<chronos::usec>(point).count() == 12345678);
    CHECK(TimeProvider::sinceEpoche<chronos::usec>(point).count() == 12345678);
}


TEST_CASE("TimeProvider setDiff computes expected one-way offset")
{
    auto& timeProvider = TimeProvider::getInstance();
    const tv c2s(2, 0);
    const tv s2c(1, 0);

    for (int i = 0; i < 201; ++i)
        timeProvider.setDiff(c2s, s2c);

    CHECK(timeProvider.getDiffToServer<chronos::usec>().count() == 500000);
}


TEST_CASE("TimeProvider setDiff preserves microsecond precision")
{
    auto& timeProvider = TimeProvider::getInstance();
    const tv c2s(0, 1500);
    const tv s2c(0, 500);

    for (int i = 0; i < 201; ++i)
        timeProvider.setDiff(c2s, s2c);

    CHECK(timeProvider.getDiffToServer<chronos::usec>().count() == 500);
}


TEST_CASE("TimeProvider serverNow applies configured offset")
{
    stabilizeDiffToServer(125.0);
    const auto before = TimeProvider::now();
    const auto server = TimeProvider::serverNow();
    const auto diff = std::chrono::duration_cast<chronos::usec>(server - before).count();

    CHECK(diff >= 120000);
    CHECK(diff <= 130000);
}


TEST_CASE("TimeProvider setDiff supports negative one-way offset")
{
    auto& timeProvider = TimeProvider::getInstance();
    const tv c2s(1, 0);
    const tv s2c(2, 0);

    for (int i = 0; i < 201; ++i)
        timeProvider.setDiff(c2s, s2c);

    CHECK(timeProvider.getDiffToServer<chronos::usec>().count() == -500000);
}


TEST_CASE("TimeProvider median filter ignores single large outlier")
{
    auto& timeProvider = TimeProvider::getInstance();
    stabilizeDiffToServer(125.0);
    timeProvider.setDiffToServer(10000.0);

    CHECK(timeProvider.getDiffToServer<chronos::usec>().count() == 125000);
}
