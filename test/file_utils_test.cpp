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
#include "common/utils/file_utils.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

#ifndef WINDOWS
#include <sys/stat.h>
#endif


namespace
{

class CurrentPathGuard
{
public:
    CurrentPathGuard() : previous_(std::filesystem::current_path())
    {
    }

    ~CurrentPathGuard()
    {
        std::error_code ec;
        std::filesystem::current_path(previous_, ec);
    }

private:
    std::filesystem::path previous_;
};

std::filesystem::path uniqueTempPath(const std::string& prefix)
{
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::filesystem::temp_directory_path() / (prefix + "-" + std::to_string(now));
}

} // namespace


TEST_CASE("file utils exists detects present and missing files")
{
    const auto temp_root = uniqueTempPath("snapcast-file-utils");
    std::filesystem::create_directories(temp_root);
    const auto file_path = temp_root / "present.txt";
    {
        std::ofstream file(file_path);
        file << "data";
    }

    CHECK(utils::file::exists(file_path.string()));
    CHECK(!utils::file::exists((temp_root / "missing.txt").string()));

    std::filesystem::remove_all(temp_root);
}


#ifndef WINDOWS
TEST_CASE("file utils mkdirRecursive supports relative paths")
{
    const auto temp_root = uniqueTempPath("snapcast-mkdir-relative");
    std::filesystem::create_directories(temp_root);
    CurrentPathGuard guard;
    std::filesystem::current_path(temp_root);

    const std::string relative = "one/two/three";
    const int status = utils::file::mkdirRecursive(relative.c_str(), S_IRWXU);
    CHECK(status == 0);
    CHECK(std::filesystem::exists(temp_root / "one"));
    CHECK(std::filesystem::exists(temp_root / "one" / "two" / "three"));

    std::filesystem::remove_all(temp_root);
}

TEST_CASE("file utils mkdirRecursive succeeds for pre-existing directories")
{
    const auto temp_root = uniqueTempPath("snapcast-mkdir-existing");
    const auto nested = temp_root / "one" / "two";
    std::filesystem::create_directories(nested);

    const int status = utils::file::mkdirRecursive(nested.c_str(), S_IRWXU);
    CHECK(status == 0);
    CHECK(std::filesystem::exists(nested));

    std::filesystem::remove_all(temp_root);
}

TEST_CASE("file utils mkdirRecursive rejects null path")
{
    CHECK(utils::file::mkdirRecursive(nullptr, S_IRWXU) == -1);
}


TEST_CASE("file utils isInDirectory accepts nested files and rejects escapes")
{
    const auto temp_root = uniqueTempPath("snapcast-isindir");
    const auto nested_dir = temp_root / "allowed" / "nested";
    std::filesystem::create_directories(nested_dir);

    const auto nested_file = nested_dir / "file.txt";
    {
        std::ofstream file(nested_file);
        file << "x";
    }

    const auto inside = utils::file::isInDirectory(nested_file, temp_root / "allowed");
    REQUIRE(inside.has_value());
    CHECK(*inside == std::filesystem::weakly_canonical(nested_file));

    const auto escape = utils::file::isInDirectory("../outside.txt", temp_root / "allowed");
    CHECK(!escape.has_value());

    std::filesystem::remove_all(temp_root);
}
#endif
