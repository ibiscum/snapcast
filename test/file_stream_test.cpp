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
#include "server/streamreader/file_stream.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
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

class TestFileStream : public streamreader::FileStream
{
public:
    using streamreader::FileStream::FileStream;
    using streamreader::FileStream::connect;
};

std::filesystem::path makeTempPath(const char* suffix)
{
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::filesystem::temp_directory_path() / ("snapcast-file-stream-test-" + std::to_string(getpid()) + "-" + std::to_string(now) + suffix);
}

} // namespace


TEST_CASE("FileStream connect throws when file disappears after construction")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;

    const auto filePath = makeTempPath(".pcm");
    {
        std::ofstream out(filePath, std::ios::binary);
        REQUIRE(out.is_open());
        out << "snapcast-test";
    }

    StreamUri uri("file://" + filePath.string() + "?name=test&codec=pcm&sampleformat=48000:16:2");
    auto stream = std::make_shared<TestFileStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);

    REQUIRE(std::filesystem::remove(filePath));
    CHECK_THROWS(stream->connect());
}


TEST_CASE("FileStream constructor rejects non-regular path")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;

    const auto dirPath = makeTempPath(".dir");
    REQUIRE(std::filesystem::create_directories(dirPath));

    StreamUri uri("file://" + dirPath.string() + "?name=test&codec=pcm&sampleformat=48000:16:2");
    CHECK_THROWS(std::make_shared<TestFileStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config));

    std::filesystem::remove_all(dirPath);
}


TEST_CASE("FileStream constructor sets metadata title from filename")
{
    boost::asio::io_context ioc;
    TestPcmStreamListener listener;
    ServerSettings settings;

    const auto filePath = makeTempPath("-song.raw.pcm");
    {
        std::ofstream out(filePath, std::ios::binary);
        REQUIRE(out.is_open());
        out << "pcm-data";
    }

    StreamUri uri("file://" + filePath.string() + "?name=test&codec=pcm&sampleformat=48000:16:2");
    auto stream = std::make_shared<TestFileStream>(&listener, ioc, settings, uri, streamreader::PcmStream::Source::config);

    const auto& props = stream->getProperties();
    REQUIRE(props.metadata.has_value());
    REQUIRE(props.metadata->title.has_value());
    CHECK(*props.metadata->title == filePath.filename().replace_extension("").string());

    std::filesystem::remove(filePath);
}
