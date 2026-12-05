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
#include "client/decoder/null_decoder.hpp"
#include "client/decoder/pcm_decoder.hpp"
#if defined(HAS_OGG)
#include "client/decoder/ogg_decoder.hpp"
#endif
#include "common/snap_exception.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include "throw_expectation.hpp"

// standard headers
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <vector>


using namespace std;

namespace
{

void appendU16LE(vector<uint8_t>& out, uint16_t value)
{
    out.push_back(static_cast<uint8_t>(value & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
}

void appendU32LE(vector<uint8_t>& out, uint32_t value)
{
    out.push_back(static_cast<uint8_t>(value & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 24) & 0xFF));
}

void appendString(vector<uint8_t>& out, const char* text, size_t len)
{
    out.insert(out.end(), text, text + len);
}

void setHeaderPayload(msg::CodecHeader& header, const vector<uint8_t>& bytes)
{
    header.payloadSize = static_cast<uint32_t>(bytes.size());
    header.payload = static_cast<char*>(realloc(header.payload, bytes.size()));
    if (!bytes.empty())
        memcpy(header.payload, bytes.data(), bytes.size());
}

void setChunkPayload(msg::PcmChunk& chunk, const vector<uint8_t>& bytes)
{
    chunk.payloadSize = static_cast<uint32_t>(bytes.size());
    chunk.payload = static_cast<char*>(realloc(chunk.payload, bytes.size()));
    if (!bytes.empty())
        memcpy(chunk.payload, bytes.data(), bytes.size());
}

vector<uint8_t> makeWavHeader(uint32_t sampleRate, uint16_t bits, uint16_t channels)
{
    vector<uint8_t> data;
    appendString(data, "RIFF", 4);
    appendU32LE(data, 36);
    appendString(data, "WAVE", 4);
    appendString(data, "fmt ", 4);
    appendU32LE(data, 16);
    appendU16LE(data, 1);
    appendU16LE(data, channels);
    appendU32LE(data, sampleRate);
    appendU32LE(data, sampleRate * channels * (bits / 8));
    appendU16LE(data, static_cast<uint16_t>(channels * (bits / 8)));
    appendU16LE(data, bits);
    appendString(data, "data", 4);
    appendU32LE(data, 0);
    return data;
}

} // namespace


TEST_CASE("NullDecoder returns default sample format and succeeds decoding")
{
    decoder::NullDecoder decoder;
    msg::PcmChunk chunk;
    CHECK(decoder.decode(&chunk));

    msg::CodecHeader header("null", 0);
    const auto sampleFormat = decoder.setHeader(&header);
    CHECK(sampleFormat.rate() == 48000);
    CHECK(sampleFormat.bits() == 16);
    CHECK(sampleFormat.channels() == 2);
}

TEST_CASE("NullDecoder validates null input and keeps chunk unchanged")
{
    decoder::NullDecoder decoder;
    msg::CodecHeader header("null", 0);

    SNAPCAST_REQUIRE_THROWS_AS(decoder.decode(nullptr), SnapException);
    SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(nullptr), SnapException);
    REQUIRE_NOTHROW(decoder.setHeader(&header));

    msg::PcmChunk chunk;
    const vector<uint8_t> payload{1, 2, 3, 4};
    setChunkPayload(chunk, payload);
    chunk.timestamp = tv(42, 123456);

    REQUIRE(decoder.decode(&chunk));
    REQUIRE(chunk.payload != nullptr);
    CHECK(chunk.payloadSize == payload.size());
    CHECK(memcmp(chunk.payload, payload.data(), payload.size()) == 0);
    CHECK(chunk.timestamp.sec == 42);
    CHECK(chunk.timestamp.usec == 123456);
}


TEST_CASE("PcmDecoder decode is passthrough")
{
    decoder::PcmDecoder decoder;
    msg::PcmChunk chunk;
    CHECK(decoder.decode(&chunk));
}

TEST_CASE("PcmDecoder validates null input")
{
    decoder::PcmDecoder decoder;
    SNAPCAST_REQUIRE_THROWS_AS(decoder.decode(nullptr), SnapException);
    SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(nullptr), SnapException);

    msg::CodecHeader header("pcm", 0);
    header.payload = nullptr;
    header.payloadSize = 44;
    SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&header), SnapException);
}


TEST_CASE("PcmDecoder parses valid wav header")
{
    decoder::PcmDecoder decoder;
    auto wav = makeWavHeader(48000, 16, 2);
    msg::CodecHeader header("pcm", 0);
    setHeaderPayload(header, wav);
    const auto sampleFormat = decoder.setHeader(&header);
    CHECK(sampleFormat.rate() == 48000);
    CHECK(sampleFormat.bits() == 16);
    CHECK(sampleFormat.channels() == 2);
}


TEST_CASE("PcmDecoder rejects too small header")
{
    decoder::PcmDecoder decoder;
    vector<uint8_t> bytes(43, 0);
    msg::CodecHeader header("pcm", 0);
    setHeaderPayload(header, bytes);
    SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&header), SnapException);
}


TEST_CASE("PcmDecoder rejects non RIFF WAVE header")
{
    decoder::PcmDecoder decoder;
    auto wav = makeWavHeader(48000, 16, 2);
    wav[0] = 'R';
    wav[1] = 'I';
    wav[2] = 'F';
    wav[3] = 'X';
    msg::CodecHeader header("pcm", 0);
    setHeaderPayload(header, wav);
    SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&header), SnapException);
}


TEST_CASE("PcmDecoder rejects incomplete chunk layout")
{
    decoder::PcmDecoder decoder;
    vector<uint8_t> data;
    appendString(data, "RIFF", 4);
    appendU32LE(data, 36);
    appendString(data, "WAVE", 4);
    appendString(data, "JUNK", 4);
    appendU32LE(data, 30);
    data.resize(44, 0);

    msg::CodecHeader header("pcm", 0);
    setHeaderPayload(header, data);
    SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&header), SnapException);
}


TEST_CASE("PcmDecoder rejects missing sample format")
{
    decoder::PcmDecoder decoder;
    vector<uint8_t> data;
    appendString(data, "RIFF", 4);
    appendU32LE(data, 36);
    appendString(data, "WAVE", 4);
    appendString(data, "data", 4);
    appendU32LE(data, 0);
    data.resize(44, 0);

    msg::CodecHeader header("pcm", 0);
    setHeaderPayload(header, data);
    SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&header), SnapException);
}

TEST_CASE("PcmDecoder rejects oversized fmt extension and unknown chunk size")
{
    decoder::PcmDecoder decoder;

    SECTION("oversized fmt extension")
    {
        vector<uint8_t> data;
        appendString(data, "RIFF", 4);
        appendU32LE(data, 36);
        appendString(data, "WAVE", 4);
        appendString(data, "fmt ", 4);
        appendU32LE(data, 40);
        appendU16LE(data, 1);
        appendU16LE(data, 2);
        appendU32LE(data, 48000);
        appendU32LE(data, 192000);
        appendU16LE(data, 4);
        appendU16LE(data, 16);
        data.resize(44, 0);

        msg::CodecHeader header("pcm", 0);
        setHeaderPayload(header, data);
        SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&header), SnapException);
    }

    SECTION("unknown chunk overflow")
    {
        vector<uint8_t> data;
        appendString(data, "RIFF", 4);
        appendU32LE(data, 36);
        appendString(data, "WAVE", 4);
        appendString(data, "JUNK", 4);
        appendU32LE(data, 1000);
        data.resize(44, 0);

        msg::CodecHeader header("pcm", 0);
        setHeaderPayload(header, data);
        SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&header), SnapException);
    }
}

TEST_CASE("PcmDecoder parses fmt after unknown chunk")
{
    decoder::PcmDecoder decoder;
    vector<uint8_t> data;
    appendString(data, "RIFF", 4);
    appendU32LE(data, 52);
    appendString(data, "WAVE", 4);
    appendString(data, "JUNK", 4);
    appendU32LE(data, 4);
    appendU32LE(data, 0);
    appendString(data, "fmt ", 4);
    appendU32LE(data, 16);
    appendU16LE(data, 1);
    appendU16LE(data, 2);
    appendU32LE(data, 48000);
    appendU32LE(data, 192000);
    appendU16LE(data, 4);
    appendU16LE(data, 16);
    appendString(data, "data", 4);
    appendU32LE(data, 0);

    msg::CodecHeader header("pcm", 0);
    setHeaderPayload(header, data);
    const auto sampleFormat = decoder.setHeader(&header);
    CHECK(sampleFormat.rate() == 48000);
    CHECK(sampleFormat.bits() == 16);
    CHECK(sampleFormat.channels() == 2);
}

#if defined(HAS_OGG)
TEST_CASE("OggDecoder validates initialization and input pointers")
{
    decoder::OggDecoder decoder;

    msg::PcmChunk chunk;
    SNAPCAST_REQUIRE_THROWS_AS(decoder.decode(nullptr), SnapException);
    SNAPCAST_REQUIRE_THROWS_AS(decoder.decode(&chunk), SnapException);
    SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(nullptr), SnapException);

    msg::CodecHeader invalidHeader("ogg", 0);
    SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&invalidHeader), SnapException);
}
#endif
