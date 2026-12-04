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
#include "server/streamreader/process_stream.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <array>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <unistd.h>

namespace
{

class TestPcmStreamListener : public streamreader::PcmStream::Listener
{
public:
    void onPropertiesChanged(const streamreader::PcmStream*, const Properties&) override {}
    void onStateChanged(const streamreader::PcmStream*, streamreader::ReaderState) override {}
    void onChunkRead(const streamreader::PcmStream*, const msg::PcmChunk&) override {}
    void onChunkEncoded(const streamreader::PcmStream*, std::shared_ptr<msg::PcmChunk>, double) override {}
    void onResync(const streamreader::PcmStream*, double) override {}
};

class TestProcessStream : public streamreader::ProcessStream
{
public:
    using streamreader::ProcessStream::ProcessStream;
    using streamreader::ProcessStream::findExe;
};

std::filesystem::path currentExecutable()
{
    std::array<char, PATH_MAX> buff{};
    std::array<char, 32> szTmp{};
    std::snprintf(szTmp.data(), szTmp.size(), "/proc/%d/exe", getpid());
    const auto len = readlink(szTmp.data(), buff.data(), buff.size() - 1);
    REQUIRE(len != -1);
    buff[static_cast<std::size_t>(len)] = '\0';
    return std::filesystem::path(buff.data());
}

} // namespace

TEST_CASE("ProcessStream findExe resolves fallback path in executable directory")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;
    StreamUri uri("process:///nonexistent?name=test&codec=pcm&sampleformat=48000:16:2");
    TestProcessStream stream(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);

    const std::string executable = "snapcast-process-stream-test-exe-" + std::to_string(getpid());
    const auto expected = (currentExecutable().parent_path() / executable).string();

    CHECK(stream.findExe(executable) == expected);
}
