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

#if defined(HAS_FLAC)

// local headers
#include "client/decoder/flac_decoder.hpp"
#include "common/snap_exception.hpp"

// 3rd party headers
#include <FLAC/stream_decoder.h>
#include <catch2/catch_test_macros.hpp>
#include "throw_expectation.hpp"

// standard headers
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>


using namespace std;

namespace flac_mock
{

enum class Scenario : uint8_t
{
    ok,
    new_fails,
    init_fails,
    no_metadata,
    process_single_fail,
    process_single_error_callback,
    process_single_write_cached,
    process_single_write_unsupported
};

struct MockDecoder
{
    FLAC__StreamDecoderReadCallback read_callback{nullptr};
    FLAC__StreamDecoderWriteCallback write_callback{nullptr};
    FLAC__StreamDecoderMetadataCallback metadata_callback{nullptr};
    FLAC__StreamDecoderErrorCallback error_callback{nullptr};
    void* client_data{nullptr};
};

struct State
{
    Scenario scenario{Scenario::ok};
    int new_calls{0};
    int delete_calls{0};
    int init_calls{0};
    int process_single_calls{0};
    FLAC__StreamDecoder* last_process_decoder{nullptr};
    uint32_t metadata_rate{48000};
    uint32_t metadata_bits{16};
    uint32_t metadata_channels{2};
    size_t read_request_size{4};
    vector<size_t> returned_read_sizes{};
    vector<uint8_t> chunk_read_bytes{};
    map<void*, FLAC__StreamDecoder*> decoder_by_client{};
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

} // namespace flac_mock


extern "C" {

const char* const FLAC__StreamDecoderInitStatusString[] = {
    "OK",
    "UNSUPPORTED_CONTAINER",
    "INVALID_CALLBACKS",
    "MEMORY_ALLOCATION_ERROR",
    "ERROR_OPENING_FILE",
    "ALREADY_INITIALIZED",
};

const char* const FLAC__StreamDecoderErrorStatusString[] = {
    "LOST_SYNC",
    "BAD_HEADER",
    "FRAME_CRC_MISMATCH",
    "UNPARSEABLE_STREAM",
};

FLAC__StreamDecoder* FLAC__stream_decoder_new(void)
{
    ++flac_mock::state().new_calls;
    if (flac_mock::state().scenario == flac_mock::Scenario::new_fails)
        return nullptr;
    auto* dec = new flac_mock::MockDecoder();
    return reinterpret_cast<FLAC__StreamDecoder*>(dec);
}

void FLAC__stream_decoder_delete(FLAC__StreamDecoder* decoder)
{
    if (decoder != nullptr)
    {
        ++flac_mock::state().delete_calls;
        delete reinterpret_cast<flac_mock::MockDecoder*>(decoder);
    }
}

FLAC__StreamDecoderInitStatus FLAC__stream_decoder_init_stream(FLAC__StreamDecoder* decoder, FLAC__StreamDecoderReadCallback read_callback,
                                                               FLAC__StreamDecoderSeekCallback, FLAC__StreamDecoderTellCallback,
                                                               FLAC__StreamDecoderLengthCallback, FLAC__StreamDecoderEofCallback,
                                                               FLAC__StreamDecoderWriteCallback write_callback,
                                                               FLAC__StreamDecoderMetadataCallback metadata_callback,
                                                               FLAC__StreamDecoderErrorCallback error_callback, void* client_data)
{
    ++flac_mock::state().init_calls;
    auto* mock = reinterpret_cast<flac_mock::MockDecoder*>(decoder);
    mock->read_callback = read_callback;
    mock->write_callback = write_callback;
    mock->metadata_callback = metadata_callback;
    mock->error_callback = error_callback;
    mock->client_data = client_data;
    flac_mock::state().decoder_by_client[client_data] = decoder;
    if (flac_mock::state().scenario == flac_mock::Scenario::init_fails)
        return FLAC__STREAM_DECODER_INIT_STATUS_UNSUPPORTED_CONTAINER;
    return FLAC__STREAM_DECODER_INIT_STATUS_OK;
}

FLAC__bool FLAC__stream_decoder_process_until_end_of_metadata(FLAC__StreamDecoder* decoder)
{
    auto* mock = reinterpret_cast<flac_mock::MockDecoder*>(decoder);
    FLAC__byte buffer[32]{};
    for (int i = 0; i < 2; ++i)
    {
        size_t bytes = flac_mock::state().read_request_size;
        mock->read_callback(decoder, buffer, &bytes, mock->client_data);
        flac_mock::state().returned_read_sizes.push_back(bytes);
    }

    if (flac_mock::state().scenario == flac_mock::Scenario::no_metadata)
        return 1;

    FLAC__StreamMetadata metadata{};
    metadata.type = FLAC__METADATA_TYPE_STREAMINFO;
    metadata.data.stream_info.sample_rate = flac_mock::state().metadata_rate;
    metadata.data.stream_info.bits_per_sample = flac_mock::state().metadata_bits;
    metadata.data.stream_info.channels = flac_mock::state().metadata_channels;
    mock->metadata_callback(decoder, &metadata, mock->client_data);
    return 1;
}

FLAC__bool FLAC__stream_decoder_process_single(FLAC__StreamDecoder* decoder)
{
    ++flac_mock::state().process_single_calls;
    flac_mock::state().last_process_decoder = decoder;
    auto* mock = reinterpret_cast<flac_mock::MockDecoder*>(decoder);

    if (flac_mock::state().scenario == flac_mock::Scenario::process_single_fail)
        return 0;

    if (flac_mock::state().scenario == flac_mock::Scenario::process_single_error_callback)
    {
        mock->error_callback(decoder, FLAC__STREAM_DECODER_ERROR_STATUS_LOST_SYNC, mock->client_data);
        return 1;
    }

    if (flac_mock::state().scenario == flac_mock::Scenario::process_single_write_cached ||
        flac_mock::state().scenario == flac_mock::Scenario::process_single_write_unsupported)
    {
        FLAC__Frame frame{};
        frame.header.blocksize = 5;
        FLAC__int32 ch0[5]{0, 1, 2, 3, 4};
        FLAC__int32 ch1[5]{5, 6, 7, 8, 9};
        const FLAC__int32* const buffersStereo[2] = {ch0, ch1};
        const FLAC__int32* const buffersMono[1] = {ch0};

        const auto write_status =
            (flac_mock::state().metadata_channels > 1)
                ? mock->write_callback(decoder, &frame, buffersStereo, mock->client_data)
                : mock->write_callback(decoder, &frame, buffersMono, mock->client_data);
        if (write_status != FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE)
            return 0;
    }

    FLAC__byte buffer[1024]{};
    size_t bytes = std::min(sizeof(buffer), flac_mock::state().read_request_size);
    mock->read_callback(decoder, buffer, &bytes, mock->client_data);
    if (bytes > 0)
        flac_mock::state().chunk_read_bytes.insert(flac_mock::state().chunk_read_bytes.end(), buffer, buffer + bytes);
    return 1;
}

} // extern "C"

namespace
{

void setPayload(msg::CodecHeader& header, const vector<char>& bytes)
{
    header.payloadSize = static_cast<uint32_t>(bytes.size());
    header.payload = static_cast<char*>(realloc(header.payload, bytes.size()));
    if (!bytes.empty())
        memcpy(header.payload, bytes.data(), bytes.size());
}

void setPayload(msg::PcmChunk& chunk, const vector<char>& bytes)
{
    chunk.payloadSize = static_cast<uint32_t>(bytes.size());
    chunk.payload = static_cast<char*>(realloc(chunk.payload, bytes.size()));
    if (!bytes.empty())
        memcpy(chunk.payload, bytes.data(), bytes.size());
}

} // namespace


TEST_CASE("FlacDecoder setHeader initializes sample format and bounded reads")
{
    flac_mock::reset();
    flac_mock::state().scenario = flac_mock::Scenario::ok;
    flac_mock::state().metadata_rate = 44100;
    flac_mock::state().metadata_bits = 16;
    flac_mock::state().metadata_channels = 2;
    flac_mock::state().read_request_size = 4;

    decoder::FlacDecoder decoder;
    msg::CodecHeader header("flac", 0);
    setPayload(header, vector<char>(10, 'A'));

    const auto sampleFormat = decoder.setHeader(&header);
    CHECK(sampleFormat.rate() == 44100);
    CHECK(sampleFormat.bits() == 16);
    CHECK(sampleFormat.channels() == 2);
    CHECK_FALSE(flac_mock::state().returned_read_sizes.empty());
    const bool boundedReads =
        all_of(flac_mock::state().returned_read_sizes.begin(), flac_mock::state().returned_read_sizes.end(),
               [](size_t bytes) { return bytes <= 4; });
    CHECK(boundedReads);
}


TEST_CASE("FlacDecoder setHeader throws on allocation/init/metadata failures")
{
    msg::CodecHeader header("flac", 0);
    setPayload(header, vector<char>(8, 'B'));

    SECTION("allocation failure")
    {
        flac_mock::reset();
        flac_mock::state().scenario = flac_mock::Scenario::new_fails;
        decoder::FlacDecoder decoder;
        SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&header), SnapException);
    }

    SECTION("init failure")
    {
        flac_mock::reset();
        flac_mock::state().scenario = flac_mock::Scenario::init_fails;
        decoder::FlacDecoder decoder;
        SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&header), SnapException);
    }

    SECTION("missing metadata format")
    {
        flac_mock::reset();
        flac_mock::state().scenario = flac_mock::Scenario::no_metadata;
        decoder::FlacDecoder decoder;
        SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&header), SnapException);
    }
}


TEST_CASE("FlacDecoder decode handles process and error callback failures")
{
    msg::CodecHeader header("flac", 0);
    setPayload(header, vector<char>(8, 'C'));

    msg::PcmChunk chunk;
    setPayload(chunk, vector<char>(8, 'D'));

    SECTION("process_single failure")
    {
        flac_mock::reset();
        flac_mock::state().scenario = flac_mock::Scenario::ok;
        decoder::FlacDecoder decoder;
        REQUIRE_NOTHROW(decoder.setHeader(&header));
        flac_mock::state().scenario = flac_mock::Scenario::process_single_fail;
        const auto originalPayload = vector<char>(chunk.payload, chunk.payload + chunk.payloadSize);
        REQUIRE_FALSE(decoder.decode(&chunk));
        CHECK(chunk.payloadSize == originalPayload.size());
        CHECK(equal(chunk.payload, chunk.payload + chunk.payloadSize, originalPayload.begin()));
    }

    SECTION("error callback failure")
    {
        flac_mock::reset();
        flac_mock::state().scenario = flac_mock::Scenario::ok;
        decoder::FlacDecoder decoder;
        REQUIRE_NOTHROW(decoder.setHeader(&header));
        flac_mock::state().scenario = flac_mock::Scenario::process_single_error_callback;
        REQUIRE_FALSE(decoder.decode(&chunk));
    }
}


TEST_CASE("FlacDecoder rejects null pointers")
{
    flac_mock::reset();
    flac_mock::state().scenario = flac_mock::Scenario::ok;
    decoder::FlacDecoder decoder;

    SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(nullptr), SnapException);

    msg::CodecHeader malformed_header("flac", 0);
    malformed_header.payload = nullptr;
    malformed_header.payloadSize = 8;
    SNAPCAST_REQUIRE_THROWS_AS(decoder.setHeader(&malformed_header), SnapException);

    msg::CodecHeader header("flac", 0);
    setPayload(header, vector<char>(8, 'H'));
    REQUIRE_NOTHROW(decoder.setHeader(&header));
    SNAPCAST_REQUIRE_THROWS_AS(decoder.decode(nullptr), SnapException);

    msg::PcmChunk malformed_chunk;
    malformed_chunk.payload = nullptr;
    malformed_chunk.payloadSize = 8;
    SNAPCAST_REQUIRE_THROWS_AS(decoder.decode(&malformed_chunk), SnapException);
}


TEST_CASE("FlacDecoder adjusts timestamp for cached blocks")
{
    flac_mock::reset();
    flac_mock::state().scenario = flac_mock::Scenario::ok;
    flac_mock::state().metadata_rate = 1000;
    flac_mock::state().metadata_bits = 16;
    flac_mock::state().metadata_channels = 2;

    decoder::FlacDecoder decoder;
    msg::CodecHeader header("flac", 0);
    setPayload(header, vector<char>(8, 'I'));
    REQUIRE_NOTHROW(decoder.setHeader(&header));

    flac_mock::state().scenario = flac_mock::Scenario::process_single_write_cached;
    msg::PcmChunk chunk;
    setPayload(chunk, vector<char>(8, 'J'));
    chunk.timestamp = tv(10, 500000);

    REQUIRE(decoder.decode(&chunk));
    CHECK(chunk.timestamp.sec == 10);
    CHECK(chunk.timestamp.usec == 495000);
}


TEST_CASE("FlacDecoder returns false on unsupported sample size")
{
    flac_mock::reset();
    flac_mock::state().scenario = flac_mock::Scenario::ok;
    flac_mock::state().metadata_rate = 48000;
    flac_mock::state().metadata_bits = 40;
    flac_mock::state().metadata_channels = 1;

    decoder::FlacDecoder decoder;
    msg::CodecHeader header("flac", 0);
    setPayload(header, vector<char>(8, 'K'));
    REQUIRE_NOTHROW(decoder.setHeader(&header));

    flac_mock::state().scenario = flac_mock::Scenario::process_single_write_unsupported;
    msg::PcmChunk chunk;
    setPayload(chunk, vector<char>(8, 'L'));
    REQUIRE_FALSE(decoder.decode(&chunk));
}

TEST_CASE("FlacDecoder decode consumes fragmented input in-order")
{
    flac_mock::reset();
    flac_mock::state().scenario = flac_mock::Scenario::ok;
    flac_mock::state().metadata_rate = 48000;
    flac_mock::state().metadata_bits = 16;
    flac_mock::state().metadata_channels = 2;
    flac_mock::state().read_request_size = 3;

    decoder::FlacDecoder decoder;
    msg::CodecHeader header("flac", 0);
    setPayload(header, vector<char>(6, 'M'));
    REQUIRE_NOTHROW(decoder.setHeader(&header));

    flac_mock::state().scenario = flac_mock::Scenario::process_single_write_cached;
    const vector<char> inputBytes{'a', 'b', 'c', 'd', 'e', 'f', 'g'};
    msg::PcmChunk chunk;
    setPayload(chunk, inputBytes);

    REQUIRE(decoder.decode(&chunk));
    REQUIRE(flac_mock::state().chunk_read_bytes.size() == inputBytes.size());
    CHECK(equal(flac_mock::state().chunk_read_bytes.begin(), flac_mock::state().chunk_read_bytes.end(), inputBytes.begin()));
    CHECK(flac_mock::state().process_single_calls == 3);
    CHECK(chunk.payloadSize == 60);
}

TEST_CASE("FlacDecoder keeps decoder instance state isolated")
{
    flac_mock::reset();
    flac_mock::state().scenario = flac_mock::Scenario::ok;

    decoder::FlacDecoder decoder1;
    decoder::FlacDecoder decoder2;

    msg::CodecHeader header1("flac", 0);
    msg::CodecHeader header2("flac", 0);
    setPayload(header1, vector<char>(8, 'E'));
    setPayload(header2, vector<char>(8, 'F'));

    flac_mock::state().metadata_rate = 48000;
    REQUIRE_NOTHROW(decoder1.setHeader(&header1));
    flac_mock::state().metadata_rate = 96000;
    REQUIRE_NOTHROW(decoder2.setHeader(&header2));

    msg::PcmChunk chunk;
    setPayload(chunk, vector<char>(6, 'G'));
    REQUIRE(decoder1.decode(&chunk));

    REQUIRE(flac_mock::state().decoder_by_client.count(&decoder1) == 1);
    CHECK(flac_mock::state().last_process_decoder == flac_mock::state().decoder_by_client[&decoder1]);
}

#endif
