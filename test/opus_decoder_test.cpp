/***
    This file is part of snapcast
    Copyright (C) 2015  Hannes Ellinger
    Copyright (C) 2016-2026  Johannes Pohl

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

#if defined(HAS_OPUS)

// local headers
#include "client/decoder/opus_decoder.hpp"
#include "common/snap_exception.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include "throw_expectation.hpp"
#ifdef MACOS
#include <opus.h>
#else
#include <opus/opus.h>
#endif

// standard headers
#include <cstdlib>
#include <cstring>
#include <vector>


using namespace std;

namespace opus_mock
{

struct MockDecoder
{
    int channels{0};
    opus_int32 rate{0};
};

struct State
{
    int create_error{0};
    int create_calls{0};
    int destroy_calls{0};
    vector<int> decode_results{};
    size_t decode_index{0};
};

State& state()
{
    static State s;
    return s;
}

void reset()
{
    state() = State{};
}

} // namespace opus_mock


extern "C" {

OpusDecoder* opus_decoder_create(opus_int32 Fs, int channels, int* error)
{
    ++opus_mock::state().create_calls;
    if (error != nullptr)
        *error = opus_mock::state().create_error;
    if (opus_mock::state().create_error != 0)
        return nullptr;

    auto* dec = new opus_mock::MockDecoder();
    dec->channels = channels;
    dec->rate = Fs;
    return reinterpret_cast<OpusDecoder*>(dec);
}

void opus_decoder_destroy(OpusDecoder* st)
{
    if (st != nullptr)
    {
        ++opus_mock::state().destroy_calls;
        delete reinterpret_cast<opus_mock::MockDecoder*>(st);
    }
}

int opus_decode(OpusDecoder* st, const unsigned char*, opus_int32, opus_int16* pcm, int frame_size, int)
{
    int result = 5;
    if (!opus_mock::state().decode_results.empty() && opus_mock::state().decode_index < opus_mock::state().decode_results.size())
        result = opus_mock::state().decode_results[opus_mock::state().decode_index++];

    if (result > 0)
    {
        auto* dec = reinterpret_cast<opus_mock::MockDecoder*>(st);
        const int sample_count = result * dec->channels;
        for (int i = 0; i < sample_count && i < frame_size * dec->channels; ++i)
            pcm[i] = static_cast<opus_int16>(i + 1);
    }

    return result;
}

const char* opus_strerror(int error)
{
    switch (error)
    {
        case OPUS_BUFFER_TOO_SMALL:
            return "buffer too small";
        case OPUS_BAD_ARG:
            return "bad arg";
        default:
            return "mock opus error";
    }
}

} // extern "C"

namespace
{

void setCodecHeaderPayload(msg::CodecHeader& header, const vector<uint8_t>& bytes)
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

vector<uint8_t> makeOpusHeader(uint32_t rate, uint16_t bits, uint16_t channels)
{
    vector<uint8_t> payload(12);
    uint32_t magic = 0x4F505553;
    memcpy(payload.data(), &magic, sizeof(magic));
    memcpy(payload.data() + 4, &rate, sizeof(rate));
    memcpy(payload.data() + 8, &bits, sizeof(bits));
    memcpy(payload.data() + 10, &channels, sizeof(channels));
    return payload;
}

} // namespace


TEST_CASE("OpusDecoder validates null and initialization contract")
{
    opus_mock::reset();
    decoder::OpusDecoder decoder;
    msg::PcmChunk chunk;
    msg::CodecHeader header("opus", 0);

    SNAPCAST_REQUIRE_THROWS_AS(decoder.decode(nullptr), SnapException);
    SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(nullptr), SnapException);
    SNAPCAST_REQUIRE_THROWS_AS(decoder.decode(&chunk), SnapException);
    SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&header), SnapException);

    msg::CodecHeader malformed_header("opus", 1);
    malformed_header.payload = nullptr;
    SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&malformed_header), SnapException);
}


TEST_CASE("OpusDecoder validates pseudo header and init failure")
{
    decoder::OpusDecoder decoder;

    SECTION("too small header")
    {
        opus_mock::reset();
        msg::CodecHeader header("opus", 0);
        setCodecHeaderPayload(header, vector<uint8_t>(11, 0));
        SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&header), SnapException);
    }

    SECTION("wrong magic")
    {
        opus_mock::reset();
        msg::CodecHeader header("opus", 0);
        auto payload = makeOpusHeader(48000, 16, 2);
        payload[0] = 'N';
        setCodecHeaderPayload(header, payload);
        SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&header), SnapException);
    }

    SECTION("opus create failure")
    {
        opus_mock::reset();
        opus_mock::state().create_error = OPUS_BAD_ARG;
        msg::CodecHeader header("opus", 0);
        setCodecHeaderPayload(header, makeOpusHeader(48000, 16, 2));
        SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&header), SnapException);
    }
}


TEST_CASE("OpusDecoder decodes payload and handles resize and errors")
{
    opus_mock::reset();
    msg::CodecHeader header("opus", 0);
    setCodecHeaderPayload(header, makeOpusHeader(48000, 16, 2));

    decoder::OpusDecoder decoder;
    REQUIRE_NOTHROW(decoder.setHeader(&header));

    SECTION("buffer resize and success")
    {
        opus_mock::reset();
        opus_mock::state().decode_results = {OPUS_BUFFER_TOO_SMALL, 5};
        msg::PcmChunk chunk;
        setChunkPayload(chunk, vector<uint8_t>(64, 0x2A));
        REQUIRE(decoder.decode(&chunk));
        CHECK(chunk.payloadSize == 5 * 2 * sizeof(opus_int16));
    }

    SECTION("decode failure")
    {
        opus_mock::reset();
        opus_mock::state().decode_results = {OPUS_BAD_ARG};
        msg::PcmChunk chunk;
        setChunkPayload(chunk, vector<uint8_t>(64, 0x2A));
        REQUIRE_FALSE(decoder.decode(&chunk));
    }

    SECTION("null payload with non-zero size")
    {
        msg::PcmChunk chunk;
        chunk.payloadSize = 1;
        chunk.payload = nullptr;
        SNAPCAST_REQUIRE_THROWS_AS(decoder.decode(&chunk), SnapException);
    }
}


TEST_CASE("OpusDecoder destroys previous decoder on reinitialization")
{
    opus_mock::reset();
    decoder::OpusDecoder decoder;

    msg::CodecHeader header("opus", 0);
    setCodecHeaderPayload(header, makeOpusHeader(48000, 16, 2));
    REQUIRE_NOTHROW(decoder.setHeader(&header));

    msg::CodecHeader header2("opus", 0);
    setCodecHeaderPayload(header2, makeOpusHeader(44100, 16, 2));
    REQUIRE_NOTHROW(decoder.setHeader(&header2));

    CHECK(opus_mock::state().create_calls == 2);
    CHECK(opus_mock::state().destroy_calls == 1);
}

#endif
