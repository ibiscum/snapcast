/***
    This file is part of snapcast
    Copyright (C) 2014-2025  Johannes Pohl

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
#include "flac_encoder.hpp"

// local headers
#include "common/logging.hpp"
#include "common/snap_exception.hpp"
#include "common/str_compat.hpp"

// 3rd party headers
#include "FLAC/metadata.h"

// standard headers
#include <algorithm>
#include <cctype>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>


using namespace std;

namespace encoder
{

static constexpr auto LOG_TAG = "FlacEnc";

FlacEncoder::FlacEncoder(std::string codecOptions)
    : Encoder(std::move(codecOptions)), flacChunk_(nullptr)
{
    headerChunk_ = std::make_shared<msg::CodecHeader>("flac");
    pcmBuffer_ = static_cast<FLAC__int32*>(malloc(pcmBufferSize_ * sizeof(FLAC__int32)));
    metadata_[0] = nullptr;
    metadata_[1] = nullptr;
}


FlacEncoder::~FlacEncoder()
{
    if (encoder_ != nullptr)
    {
        FLAC__stream_encoder_finish(encoder_);
        FLAC__metadata_object_delete(metadata_[0]);
        FLAC__metadata_object_delete(metadata_[1]);
        FLAC__stream_encoder_delete(encoder_);
    }

    free(pcmBuffer_);
}


std::string FlacEncoder::getAvailableOptions() const
{
    return "compression level: [0..8]";
}


std::string FlacEncoder::getDefaultOptions() const
{
    return "2";
}


std::string FlacEncoder::name() const
{
    return "flac";
}


size_t FlacEncoder::growthCapacity(size_t currentCapacity, size_t requiredCapacity)
{
    size_t capacity = std::max<size_t>(1, currentCapacity);
    while (capacity < requiredCapacity)
    {
        const auto grown = capacity + capacity / 2;
        if (grown <= capacity)
            return requiredCapacity;
        capacity = grown;
    }
    return capacity;
}


FLAC__StreamEncoderWriteStatus FlacEncoder::appendToBuffer(char*& target, uint32_t& size, size_t& capacity, const FLAC__byte* source, size_t bytes) const
{
    const auto requiredSize = static_cast<size_t>(size) + bytes;
    if (requiredSize < static_cast<size_t>(size))
        return FLAC__STREAM_ENCODER_WRITE_STATUS_FATAL_ERROR;
    if (requiredSize > std::numeric_limits<uint32_t>::max())
        return FLAC__STREAM_ENCODER_WRITE_STATUS_FATAL_ERROR;

    if (requiredSize > capacity)
    {
        const auto newCapacity = growthCapacity(capacity, requiredSize);
        auto* grown = static_cast<char*>(realloc(target, newCapacity));
        if (grown == nullptr)
            return FLAC__STREAM_ENCODER_WRITE_STATUS_FATAL_ERROR;
        target = grown;
        capacity = newCapacity;
    }

    memcpy(target + size, source, bytes);
    size = static_cast<uint32_t>(requiredSize);
    return FLAC__STREAM_ENCODER_WRITE_STATUS_OK;
}


void FlacEncoder::encode(const msg::PcmChunk& chunk)
{
    if (flacChunk_ == nullptr)
    {
        flacChunk_ = make_shared<msg::PcmChunk>(chunk.format, 0);
        flacPayloadCapacity_ = 0;
    }

    int samples = chunk.getSampleCount();
    int frames = chunk.getFrameCount();
    // LOG(TRACE).tag(LOG_TAG) << "payload: " << chunk.payloadSize << "\tframes: " << frames << "\tsamples: " << samples
    //                     << "\tduration: " << chunk.duration<chronos::msec>().count() << ", format: " << chunk.format.toString() << "\n";

    if (samples > 0 && pcmBufferSize_ < samples)
    {
        const auto newSize = growthCapacity(static_cast<size_t>(pcmBufferSize_), static_cast<size_t>(samples));
        auto* grownBuffer = static_cast<FLAC__int32*>(realloc(pcmBuffer_, newSize * sizeof(FLAC__int32)));
        if (grownBuffer == nullptr)
            throw SnapException("Failed to grow FLAC PCM conversion buffer");
        pcmBuffer_ = grownBuffer;
        pcmBufferSize_ = static_cast<int>(newSize);
    }

    auto clip = [](int32_t min, int32_t max, int32_t value) -> int32_t
    {
        if (value < min)
            return min;
        if (value > max)
            return max;
        return value;
    };

    if (conversionMode_ == PcmConversionMode::k8Bit)
    {
        auto* buffer = reinterpret_cast<FLAC__int8*>(chunk.payload);
        for (int i = 0; i < samples; i++)
            pcmBuffer_[i] = clip(-128, 127, static_cast<FLAC__int32>(buffer[i]));
    }
    else if (conversionMode_ == PcmConversionMode::k16Bit)
    {
        auto* buffer = reinterpret_cast<FLAC__int16*>(chunk.payload);
        for (int i = 0; i < samples; i++)
            pcmBuffer_[i] = clip(-32768, 32767, static_cast<FLAC__int32>(buffer[i]));
    }
    else if (conversionMode_ == PcmConversionMode::k24BitIn32Bit)
    {
        auto* buffer = reinterpret_cast<FLAC__int32*>(chunk.payload);
        for (int i = 0; i < samples; i++)
            pcmBuffer_[i] = clip(-8388608, 8388607, buffer[i]);
    }
    else if (conversionMode_ == PcmConversionMode::k32Bit)
    {
        auto* buffer = reinterpret_cast<FLAC__int32*>(chunk.payload);
        for (int i = 0; i < samples; i++)
            pcmBuffer_[i] = buffer[i];
    }

    if (FLAC__stream_encoder_process_interleaved(encoder_, pcmBuffer_, frames) == 0)
    {
        const char* state = FLAC__stream_encoder_get_resolved_state_string(encoder_);
        throw SnapException("FLAC encoder processing failed: " + std::string(state != nullptr ? state : "unknown"));
    }

    if (encodedSamples_ > 0)
    {
        double resMs = static_cast<double>(encodedSamples_) / sampleFormat_.msRate();
        //		LOG(INFO).tag(LOG_TAG) << "encoded: " << chunk->payloadSize << "\tframes: " << encodedSamples_ << "\tres: " << resMs << "\n";
        encodedSamples_ = 0;
        encoded_callback_(*this, flacChunk_, resMs);
        flacChunk_ = make_shared<msg::PcmChunk>(chunk.format, 0);
        flacPayloadCapacity_ = 0;
    }
}


// NOLINTNEXTLINE
FLAC__StreamEncoderWriteStatus FlacEncoder::write_callback(const FLAC__StreamEncoder* /*encoder*/, const FLAC__byte* buffer, size_t bytes, unsigned samples,
                                                           unsigned current_frame)
{
    //	LOG(INFO).tag(LOG_TAG) << "write_callback: " << bytes << ", " << samples << ", " << current_frame << "\n";
    if ((current_frame == 0) && (bytes > 0) && (samples == 0))
    {
        if (appendToBuffer(headerChunk_->payload, headerChunk_->payloadSize, headerPayloadCapacity_, buffer, bytes) != FLAC__STREAM_ENCODER_WRITE_STATUS_OK)
            return FLAC__STREAM_ENCODER_WRITE_STATUS_FATAL_ERROR;
    }
    else
    {
        if (appendToBuffer(flacChunk_->payload, flacChunk_->payloadSize, flacPayloadCapacity_, buffer, bytes) != FLAC__STREAM_ENCODER_WRITE_STATUS_OK)
            return FLAC__STREAM_ENCODER_WRITE_STATUS_FATAL_ERROR;
        encodedSamples_ += samples;
    }
    return FLAC__STREAM_ENCODER_WRITE_STATUS_OK;
}

namespace callback
{
// NOLINTNEXTLINE
FLAC__StreamEncoderWriteStatus write_callback(const FLAC__StreamEncoder* encoder, const FLAC__byte* buffer, size_t bytes, unsigned samples,
                                              unsigned current_frame, void* client_data)
{
    auto* flacEncoder = static_cast<FlacEncoder*>(client_data);
    return flacEncoder->write_callback(encoder, buffer, bytes, samples, current_frame);
}
} // namespace callback

void FlacEncoder::initEncoder()
{
    int compression_level(2);
    try
    {
        std::size_t parsedChars = 0;
        compression_level = std::stoi(codecOptions_, &parsedChars);
        while (parsedChars < codecOptions_.size() && std::isspace(static_cast<unsigned char>(codecOptions_[parsedChars])) != 0)
            ++parsedChars;
        if (parsedChars != codecOptions_.size())
            throw std::invalid_argument("stoi");
    }
    catch (...)
    {
        throw SnapException("Invalid codec option: \"" + codecOptions_ + "\"");
    }
    if ((compression_level < 0) || (compression_level > 8))
    {
        throw SnapException("compression level has to be between 0 and 8");
    }

    if (sampleFormat_.sampleSize() == 1)
        conversionMode_ = PcmConversionMode::k8Bit;
    else if (sampleFormat_.sampleSize() == 2)
        conversionMode_ = PcmConversionMode::k16Bit;
    else if (sampleFormat_.sampleSize() == 4 && sampleFormat_.bits() == 24)
        conversionMode_ = PcmConversionMode::k24BitIn32Bit;
    else if (sampleFormat_.sampleSize() == 4)
        conversionMode_ = PcmConversionMode::k32Bit;
    else
        throw SnapException("unsupported sample format for flac encoder: " + sampleFormat_.toString());

    LOG(INFO).tag(LOG_TAG) << "Init - compression level: " << compression_level << "\n";

    FLAC__bool ok = 1;
    FLAC__StreamEncoderInitStatus init_status;
    FLAC__StreamMetadata_VorbisComment_Entry entry;

    // allocate the encoder
    if ((encoder_ = FLAC__stream_encoder_new()) == nullptr)
        throw SnapException("error allocating encoder");

    ok &= FLAC__stream_encoder_set_verify(encoder_, 1);
    // compression levels (0-8):
    // https://xiph.org/flac/api/group__flac__stream__encoder.html#gae49cf32f5256cb47eecd33779493ac85
    // latency:
    // 0-2: 1152 frames, ~26.1224ms
    // 3-8: 4096 frames, ~92.8798ms
    ok &= FLAC__stream_encoder_set_compression_level(encoder_, compression_level);
    ok &= FLAC__stream_encoder_set_channels(encoder_, sampleFormat_.channels());
    ok &= FLAC__stream_encoder_set_bits_per_sample(encoder_, sampleFormat_.bits());
    ok &= FLAC__stream_encoder_set_sample_rate(encoder_, sampleFormat_.rate());

    if (ok == 0)
        throw SnapException("error setting up encoder");

    // now add some metadata; we'll add some tags and a padding block
    if ((metadata_[0] = FLAC__metadata_object_new(FLAC__METADATA_TYPE_VORBIS_COMMENT)) == nullptr ||
        (metadata_[1] = FLAC__metadata_object_new(FLAC__METADATA_TYPE_PADDING)) == nullptr ||
        // there are many tag (vorbiscomment) functions but these are convenient for this particular use:
        (FLAC__metadata_object_vorbiscomment_entry_from_name_value_pair(&entry, "TITLE", "SnapStream") == 0) ||
        (FLAC__metadata_object_vorbiscomment_append_comment(metadata_[0], entry, 0) == 0) ||
        (FLAC__metadata_object_vorbiscomment_entry_from_name_value_pair(&entry, "VERSION", VERSION) == 0) ||
        (FLAC__metadata_object_vorbiscomment_append_comment(metadata_[0], entry, 0) == 0))
        throw SnapException("out of memory or tag error");

    metadata_[1]->length = 1234; // set the padding length
    ok = FLAC__stream_encoder_set_metadata(encoder_, metadata_.data(), 2);
    if (ok == 0)
        throw SnapException("error setting meta data");

    // initialize encoder
    init_status = FLAC__stream_encoder_init_stream(encoder_, callback::write_callback, nullptr, nullptr, nullptr, this);
    if (init_status != FLAC__STREAM_ENCODER_INIT_STATUS_OK)
        throw SnapException("ERROR: initializing encoder: " + string(FLAC__StreamEncoderInitStatusString[init_status]));
}

} // namespace encoder
