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

// prototype/interface header file
#include "flac_decoder.hpp"

// local headers
#include "common/logging.hpp"
#include "common/endian.hpp"
#include "common/snap_exception.hpp"

// standard headers
#include <algorithm>
#include <cstring>
#include <iostream>


using namespace std;

static constexpr auto LOG_TAG = "FlacDecoder";

namespace decoder
{

namespace
{

const char* initStatusToString(FLAC__StreamDecoderInitStatus status)
{
    switch (status)
    {
        case FLAC__STREAM_DECODER_INIT_STATUS_OK:
            return "OK";
        case FLAC__STREAM_DECODER_INIT_STATUS_UNSUPPORTED_CONTAINER:
            return "UNSUPPORTED_CONTAINER";
        case FLAC__STREAM_DECODER_INIT_STATUS_INVALID_CALLBACKS:
            return "INVALID_CALLBACKS";
        case FLAC__STREAM_DECODER_INIT_STATUS_MEMORY_ALLOCATION_ERROR:
            return "MEMORY_ALLOCATION_ERROR";
        case FLAC__STREAM_DECODER_INIT_STATUS_ERROR_OPENING_FILE:
            return "ERROR_OPENING_FILE";
        case FLAC__STREAM_DECODER_INIT_STATUS_ALREADY_INITIALIZED:
            return "ALREADY_INITIALIZED";
    }

    return "UNKNOWN_INIT_STATUS";
}

const char* errorStatusToString(FLAC__StreamDecoderErrorStatus status)
{
    switch (status)
    {
        case FLAC__STREAM_DECODER_ERROR_STATUS_LOST_SYNC:
            return "LOST_SYNC";
        case FLAC__STREAM_DECODER_ERROR_STATUS_BAD_HEADER:
            return "BAD_HEADER";
        case FLAC__STREAM_DECODER_ERROR_STATUS_FRAME_CRC_MISMATCH:
            return "FRAME_CRC_MISMATCH";
        case FLAC__STREAM_DECODER_ERROR_STATUS_UNPARSEABLE_STREAM:
            return "UNPARSEABLE_STREAM";
        case FLAC__STREAM_DECODER_ERROR_STATUS_BAD_METADATA:
            return "BAD_METADATA";
        case FLAC__STREAM_DECODER_ERROR_STATUS_OUT_OF_BOUNDS:
            return "OUT_OF_BOUNDS";
        case FLAC__STREAM_DECODER_ERROR_STATUS_MISSING_FRAME:
            return "MISSING_FRAME";
    }

    return "UNKNOWN_ERROR_STATUS";
}

} // namespace

namespace callback
{
// NOLINTBEGIN
FLAC__StreamDecoderReadStatus read_callback(const FLAC__StreamDecoder* decoder, FLAC__byte* buffer, size_t* bytes, void* client_data);
FLAC__StreamDecoderWriteStatus write_callback(const FLAC__StreamDecoder* decoder, const FLAC__Frame* frame, const FLAC__int32* const* buffer,
                                              void* client_data);
void metadata_callback(const FLAC__StreamDecoder* decoder, const FLAC__StreamMetadata* metadata, void* client_data);
void error_callback(const FLAC__StreamDecoder* decoder, FLAC__StreamDecoderErrorStatus status, void* client_data);
// NOLINTEND
} // namespace callback


FlacDecoder::FlacDecoder() : Decoder(), decodedChunk_(make_unique<msg::PcmChunk>())
{
}


FlacDecoder::~FlacDecoder()
{
    std::lock_guard<std::mutex> lock(mutex_);
    FLAC__stream_decoder_delete(decoder_);
    decoder_ = nullptr;
}

void FlacDecoder::ensurePcmOutputCapacity(size_t required)
{
    if (required <= pcmChunkCapacity_)
        return;

    size_t newCapacity = (pcmChunkCapacity_ == 0) ? required : pcmChunkCapacity_;
    while (newCapacity < required)
        newCapacity *= 2;

    auto* resized = static_cast<char*>(realloc(pcmChunk_->payload, newCapacity));
    if (resized == nullptr)
        throw SnapException("Failed to allocate PCM output buffer");
    pcmChunk_->payload = resized;
    pcmChunkCapacity_ = newCapacity;
}


bool FlacDecoder::decode(msg::PcmChunk* chunk)
{
    if (chunk == nullptr)
        throw SnapException("chunk must not be nullptr");
    if ((chunk->payload == nullptr) && (chunk->payloadSize > 0))
        throw SnapException("chunk payload must not be nullptr");

    std::lock_guard<std::mutex> lock(mutex_);
    if (decoder_ == nullptr)
        throw SnapException("Decoder not initialized");

    cacheInfo_.reset();
    flacInput_ = chunk->payload;
    flacInputSize_ = chunk->payloadSize;
    flacChunkOffset_ = 0;
    pcmChunk_ = decodedChunk_.get();
    pcmChunk_->payloadSize = 0;

    while (flacChunkOffset_ < flacInputSize_)
    {
        if (FLAC__stream_decoder_process_single(decoder_) == 0)
        {
            pcmChunk_ = nullptr;
            flacInput_ = nullptr;
            flacInputSize_ = 0;
            return false;
        }

        if (lastError_)
        {
            LOG(ERROR).tag(LOG_TAG) << "FLAC decode error: " << errorStatusToString(*lastError_) << "\n";
            lastError_.reset();
            pcmChunk_ = nullptr;
            flacInput_ = nullptr;
            flacInputSize_ = 0;
            return false;
        }
    }

    if ((cacheInfo_.cachedBlocks_ > 0) && (cacheInfo_.sampleRate_ != 0))
    {
        const auto us = static_cast<uint64_t>(cacheInfo_.cachedBlocks_) * 1000000ULL / static_cast<uint64_t>(cacheInfo_.sampleRate_);
        tv diff(static_cast<int32_t>(us / 1000000), static_cast<int32_t>(us % 1000000));
        LOG(TRACE).tag(LOG_TAG) << "Cached: " << cacheInfo_.cachedBlocks_ << ", " << diff.sec << "s, " << diff.usec << "us\n";
        chunk->timestamp = chunk->timestamp - diff;
    }

    std::swap(chunk->payload, pcmChunk_->payload);
    std::swap(chunk->payloadSize, pcmChunk_->payloadSize);
    pcmChunkCapacity_ = static_cast<size_t>(pcmChunk_->payloadSize);
    pcmChunk_ = nullptr;
    flacInput_ = nullptr;
    flacInputSize_ = 0;
    return true;
}


SampleFormat FlacDecoder::setHeader(msg::CodecHeader* chunk)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (chunk == nullptr)
        throw SnapException("chunk must not be nullptr");
    if ((chunk->payload == nullptr) && (chunk->payloadSize > 0))
        throw SnapException("chunk payload must not be nullptr");

    FLAC__stream_decoder_delete(decoder_);
    decoder_ = nullptr;
    sampleFormat_ = SampleFormat();
    flacHeader_ = nullptr;
    flacHeaderOffset_ = 0;
    flacHeader_ = chunk;
    lastError_.reset();
    cacheInfo_.sampleRate_ = 0;

    FLAC__StreamDecoderInitStatus init_status;

    if ((decoder_ = FLAC__stream_decoder_new()) == nullptr)
        throw SnapException("ERROR: allocating decoder");

    //	(void)FLAC__stream_decoder_set_md5_checking(decoder, true);
    init_status = FLAC__stream_decoder_init_stream(decoder_, callback::read_callback, nullptr, nullptr, nullptr, nullptr, callback::write_callback,
                                                   callback::metadata_callback, callback::error_callback, this);
    if (init_status != FLAC__STREAM_DECODER_INIT_STATUS_OK)
    {
        FLAC__stream_decoder_delete(decoder_);
        decoder_ = nullptr;
        throw SnapException("ERROR: initializing decoder: " + string(initStatusToString(init_status)));
    }

    if (!FLAC__stream_decoder_process_until_end_of_metadata(decoder_))
        throw SnapException("ERROR: processing metadata");

    if (sampleFormat_.rate() == 0)
        throw SnapException("Sample format not found");

    return sampleFormat_;
}

FLAC__StreamDecoderReadStatus FlacDecoder::readCallback(FLAC__byte* buffer, size_t* bytes)
{
    if (bytes == nullptr)
        return FLAC__STREAM_DECODER_READ_STATUS_ABORT;

    const auto requested = *bytes;
    *bytes = 0;
    if (requested == 0)
        return FLAC__STREAM_DECODER_READ_STATUS_CONTINUE;

    if (flacHeader_ != nullptr && flacHeaderOffset_ < flacHeader_->payloadSize)
    {
        if (flacHeader_->payload == nullptr)
            return FLAC__STREAM_DECODER_READ_STATUS_ABORT;
        const auto available = static_cast<size_t>(flacHeader_->payloadSize) - flacHeaderOffset_;
        const auto toRead = std::min(requested, available);
        memcpy(buffer, flacHeader_->payload + flacHeaderOffset_, toRead);
        flacHeaderOffset_ += toRead;
        *bytes = toRead;
        if (flacHeaderOffset_ >= flacHeader_->payloadSize)
        {
            flacHeader_ = nullptr;
            flacHeaderOffset_ = 0;
        }
        return FLAC__STREAM_DECODER_READ_STATUS_CONTINUE;
    }

    if (flacInput_ != nullptr && flacChunkOffset_ < flacInputSize_)
    {
        cacheInfo_.isCachedChunk_ = false;
        const auto available = flacInputSize_ - flacChunkOffset_;
        auto toRead = std::min(requested, available);
        memcpy(buffer, flacInput_ + flacChunkOffset_, toRead);
        flacChunkOffset_ += toRead;
        *bytes = toRead;
        return FLAC__STREAM_DECODER_READ_STATUS_CONTINUE;
    }

    return FLAC__STREAM_DECODER_READ_STATUS_END_OF_STREAM;
}

FLAC__StreamDecoderWriteStatus FlacDecoder::writeCallback(const FLAC__Frame* frame, const FLAC__int32* const* buffer)
{
    if (pcmChunk_ == nullptr)
        return FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE;

    const auto blockSize = static_cast<size_t>(frame->header.blocksize);
    const auto channels = sampleFormat_.channels();
    const auto sampleSize = sampleFormat_.sampleSize();
    const auto bytes = blockSize * sampleFormat_.frameSize();

    if (cacheInfo_.isCachedChunk_)
        cacheInfo_.cachedBlocks_ += frame->header.blocksize;

    ensurePcmOutputCapacity(pcmChunk_->payloadSize + bytes);

    for (size_t channel = 0; channel < channels; ++channel)
    {
        if (buffer[channel] == nullptr)
        {
            LOG(ERROR).tag(LOG_TAG) << "ERROR: buffer[" << channel << "] is NULL\n";
            return FLAC__STREAM_DECODER_WRITE_STATUS_ABORT;
        }
    }

    if (sampleSize == 1)
    {
        auto* chunkBuffer = reinterpret_cast<int8_t*>(pcmChunk_->payload + pcmChunk_->payloadSize);
        for (size_t i = 0; i < blockSize; ++i)
        {
            for (size_t channel = 0; channel < channels; ++channel)
                chunkBuffer[channels * i + channel] = static_cast<int8_t>(buffer[channel][i]);
        }
    }
    else if (sampleSize == 2)
    {
        auto* chunkBuffer = reinterpret_cast<int16_t*>(pcmChunk_->payload + pcmChunk_->payloadSize);
        for (size_t i = 0; i < blockSize; ++i)
        {
            for (size_t channel = 0; channel < channels; ++channel)
                chunkBuffer[channels * i + channel] = SWAP_16((int16_t)(buffer[channel][i]));
        }
    }
    else if (sampleSize == 4)
    {
        auto* chunkBuffer = reinterpret_cast<int32_t*>(pcmChunk_->payload + pcmChunk_->payloadSize);
        for (size_t i = 0; i < blockSize; ++i)
        {
            for (size_t channel = 0; channel < channels; ++channel)
                chunkBuffer[channels * i + channel] = SWAP_32((int32_t)(buffer[channel][i]));
        }
    }
    else
    {
        LOG(ERROR).tag(LOG_TAG) << "Unsupported sample size: " << sampleSize << "\n";
        return FLAC__STREAM_DECODER_WRITE_STATUS_ABORT;
    }
    pcmChunk_->payloadSize += static_cast<uint32_t>(bytes);
    return FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE;
}

void FlacDecoder::metadataCallback(const FLAC__StreamMetadata* metadata)
{
    if (metadata->type == FLAC__METADATA_TYPE_STREAMINFO)
    {
        cacheInfo_.sampleRate_ = metadata->data.stream_info.sample_rate;
        sampleFormat_.setFormat(metadata->data.stream_info.sample_rate, static_cast<uint16_t>(metadata->data.stream_info.bits_per_sample),
                                static_cast<uint16_t>(metadata->data.stream_info.channels));
    }
}

void FlacDecoder::errorCallback(FLAC__StreamDecoderErrorStatus status)
{
    LOG(ERROR).tag(LOG_TAG) << "Got error callback: " << errorStatusToString(status) << "\n";
    lastError_ = status;
}

namespace callback
{
// NOLINTNEXTLINE
FLAC__StreamDecoderReadStatus read_callback(const FLAC__StreamDecoder* /*decoder*/, FLAC__byte* buffer, size_t* bytes, void* client_data)
{
    return static_cast<FlacDecoder*>(client_data)->readCallback(buffer, bytes);
}

// NOLINTNEXTLINE
FLAC__StreamDecoderWriteStatus write_callback(const FLAC__StreamDecoder* /*decoder*/, const FLAC__Frame* frame, const FLAC__int32* const* buffer,
                                              void* client_data)
{
    return static_cast<FlacDecoder*>(client_data)->writeCallback(frame, buffer);
}


void metadata_callback(const FLAC__StreamDecoder* /*decoder*/, const FLAC__StreamMetadata* metadata, void* client_data)
{
    static_cast<FlacDecoder*>(client_data)->metadataCallback(metadata);
}


void error_callback(const FLAC__StreamDecoder* /*decoder*/, FLAC__StreamDecoderErrorStatus status, void* client_data)
{
    static_cast<FlacDecoder*>(client_data)->errorCallback(status);
}
} // namespace callback

} // namespace decoder
