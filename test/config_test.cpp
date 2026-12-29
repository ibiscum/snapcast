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
#include "common/snap_exception.hpp"
#include "server/config.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include "throw_expectation.hpp"

// standard headers
#include <chrono>
#include <filesystem>
#include <unistd.h>

namespace
{

std::filesystem::path makeTempConfigDir()
{
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::filesystem::temp_directory_path() / ("snapcast-config-test-" + std::to_string(getpid()) + "-" + std::to_string(now));
}

} // namespace

TEST_CASE("Config init reloads groups without duplication")
{
    auto& config = Config::instance();
    const auto tempDir = makeTempConfigDir();

    std::filesystem::create_directories(tempDir);
    config.groups.clear();
    config.init(tempDir.string());

    auto client = std::make_shared<ClientInfo>("config-test-client");
    config.addClientInfo(client);
    config.save();

    REQUIRE(config.getGroups().size() == 1);
    config.init(tempDir.string());
    CHECK(config.getGroups().size() == 1);

    config.groups.clear();
    std::filesystem::remove_all(tempDir);
}

TEST_CASE("Group constructor uses provided client id")
{
    auto client = std::make_shared<ClientInfo>("group-owner");
    Group group(client);

    CHECK(group.id == "group-owner");
}


TEST_CASE("Config addClientInfo rejects null client pointer")
{
    auto& config = Config::instance();
    SNAPCAST_REQUIRE_THROWS_AS(config.addClientInfo(ClientInfoPtr{}), SnapException);
}


TEST_CASE("Config getGroupFromClient returns null for null client pointer")
{
    auto& config = Config::instance();
    CHECK(config.getGroupFromClient(ClientInfoPtr{}) == nullptr);
}
