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

#pragma once

// local headers
#include "decoder.hpp"

// 3rd party headers
#include <FLAC/stream_decoder.h>

// standard headers
#include <memory>
#include <mutex>
#include <optional>


namespace decoder
{

namespace callback
{
FLAC__StreamDecoderReadStatus read_callback(const FLAC__StreamDecoder* decoder, FLAC__byte* buffer, size_t* bytes, void* client_data);
FLAC__StreamDecoderWriteStatus write_callback(const FLAC__StreamDecoder* decoder, const FLAC__Frame* frame, const FLAC__int32* const* buffer,
                                              void* client_data);
void metadata_callback(const FLAC__StreamDecoder* decoder, const FLAC__StreamMetadata* metadata, void* client_data);
void error_callback(const FLAC__StreamDecoder* decoder, FLAC__StreamDecoderErrorStatus status, void* client_data);
} // namespace callback


/// Cache internal decoder status
struct CacheInfo
{
    /// Reset current cache info
    void reset()
    {
        isCachedChunk_ = true;
        cachedBlocks_ = 0;
    }

    bool isCachedChunk_{true}; ///< is the current block cached
    size_t cachedBlocks_{0};   ///< number of cached blocks
    size_t sampleRate_{0};     ///< sample rate of the block
};


/// Flac decoder
class FlacDecoder : public Decoder
{
public:
    /// c'tor
    FlacDecoder();
    /// d'tor
    ~FlacDecoder() override;

    bool decode(msg::PcmChunk* chunk) override;
    SampleFormat setHeader(msg::CodecHeader* chunk) override;

    /// Callback for FLAC input reads.
    /// @param buffer destination buffer that receives encoded FLAC bytes
    /// @param bytes in: requested byte count, out: bytes actually written to @p buffer
    /// @return FLAC read status for the decoder
    FLAC__StreamDecoderReadStatus readCallback(FLAC__byte* buffer, size_t* bytes);
    /// Callback for decoded FLAC PCM frames.
    /// @param frame frame metadata for the decoded block
    /// @param buffer per-channel decoded PCM samples
    /// @return FLAC write status for the decoder
    FLAC__StreamDecoderWriteStatus writeCallback(const FLAC__Frame* frame, const FLAC__int32* const* buffer);
    /// Callback for FLAC stream metadata.
    /// @param metadata stream metadata block
    void metadataCallback(const FLAC__StreamMetadata* metadata);
    /// Callback for FLAC decoder errors.
    /// @param status decoder error status
    void errorCallback(FLAC__StreamDecoderErrorStatus status);

private:
    friend FLAC__StreamDecoderReadStatus callback::read_callback(const FLAC__StreamDecoder* decoder, FLAC__byte* buffer, size_t* bytes, void* client_data);
    friend FLAC__StreamDecoderWriteStatus callback::write_callback(const FLAC__StreamDecoder* decoder, const FLAC__Frame* frame,
                                                                   const FLAC__int32* const* buffer, void* client_data);
    friend void callback::metadata_callback(const FLAC__StreamDecoder* decoder, const FLAC__StreamMetadata* metadata, void* client_data);
    friend void callback::error_callback(const FLAC__StreamDecoder* decoder, FLAC__StreamDecoderErrorStatus status, void* client_data);

    /// Flac internal cache info
    CacheInfo cacheInfo_;
    /// Last decoder error
    std::optional<FLAC__StreamDecoderErrorStatus> lastError_;

    msg::CodecHeader* flacHeader_{nullptr};
    size_t flacHeaderOffset_{0};
    const char* flacInput_{nullptr};
    size_t flacInputSize_{0};
    std::unique_ptr<msg::PcmChunk> decodedChunk_;
    msg::PcmChunk* pcmChunk_{nullptr};
    size_t flacChunkOffset_{0};
    size_t pcmChunkCapacity_{0};
    SampleFormat sampleFormat_;
    FLAC__StreamDecoder* decoder_{nullptr};
    std::mutex mutex_;

    void ensurePcmOutputCapacity(size_t required);
};

} // namespace decoder
