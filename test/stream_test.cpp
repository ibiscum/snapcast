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
#include "client/stream.hpp"
#include "client/time_provider.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <vector>


namespace
{

std::unique_ptr<msg::PcmChunk> makeChunk(const SampleFormat& format, int32_t startOffsetMs, uint32_t durationMs, uint8_t fillByte)
{
    auto chunk = std::make_unique<msg::PcmChunk>(format, durationMs);
    auto nowUs = std::chrono::duration_cast<chronos::usec>(TimeProvider::serverNow().time_since_epoch()).count();
    nowUs += static_cast<int64_t>(startOffsetMs) * 1000;
    chunk->timestamp.sec = static_cast<int32_t>(nowUs / 1000000);
    chunk->timestamp.usec = static_cast<int32_t>(nowUs % 1000000);
    std::fill_n(chunk->payload, chunk->payloadSize, static_cast<char>(fillByte));
    return chunk;
}

} // namespace


TEST_CASE("Stream ignores null chunk input")
{
    const SampleFormat format(48000, 16, 2);
    Stream stream(format, format);

    REQUIRE_NOTHROW(stream.addChunk(nullptr));
    CHECK_FALSE(stream.waitForChunk(std::chrono::milliseconds(0)));
}


TEST_CASE("Stream keeps fetched audio in getPlayerChunkOrSilence")
{
    const SampleFormat format(48000, 16, 2);
    Stream stream(format, format);
    stream.setBufferLen(20);

    const uint32_t frames = 480; // 10 ms at 48 kHz
    std::vector<uint8_t> buffer(static_cast<size_t>(frames) * format.frameSize());

    stream.addChunk(makeChunk(format, -12, 5, 0x11));
    stream.addChunk(makeChunk(format, -1200, 20, 0x22));

    REQUIRE(stream.getPlayerChunk(buffer.data(), chronos::usec::zero(), frames));
    CHECK(stream.getPlayerChunkOrSilence(buffer.data(), chronos::usec::zero(), frames));

    const bool allSilent = std::all_of(buffer.begin(), buffer.end(), [](uint8_t b) { return b == 0; });
    CHECK_FALSE(allSilent);
}


TEST_CASE("Stream getPlayerChunkOrSilence fills silence when empty")
{
    const SampleFormat format(48000, 16, 2);
    Stream stream(format, format);
    stream.setBufferLen(20);

    const uint32_t frames = 480; // 10 ms at 48 kHz
    std::vector<uint8_t> buffer(static_cast<size_t>(frames) * format.frameSize(), 0x7F);

    CHECK_FALSE(stream.getPlayerChunkOrSilence(buffer.data(), chronos::usec::zero(), frames));
    const bool allSilent = std::all_of(buffer.begin(), buffer.end(), [](uint8_t b) { return b == 0; });
    CHECK(allSilent);
}


TEST_CASE("Stream drops overly old chunks")
{
    const SampleFormat format(48000, 16, 2);
    Stream stream(format, format);
    stream.setBufferLen(20);

    stream.addChunk(makeChunk(format, -7000, 20, 0x33));
    CHECK_FALSE(stream.waitForChunk(std::chrono::milliseconds(0)));
}


TEST_CASE("Stream getPlayerChunkOrSilence returns silence on short chunk")
{
    const SampleFormat format(48000, 16, 2);
    Stream stream(format, format);
    stream.setBufferLen(20);

    const uint32_t frames = 480; // 10 ms at 48 kHz
    std::vector<uint8_t> buffer(static_cast<size_t>(frames) * format.frameSize(), 0x55);

    stream.addChunk(makeChunk(format, -10, 1, 0x44));

    CHECK_FALSE(stream.getPlayerChunkOrSilence(buffer.data(), chronos::usec::zero(), frames));
    const bool allSilent = std::all_of(buffer.begin(), buffer.end(), [](uint8_t b) { return b == 0; });
    CHECK(allSilent);
}
