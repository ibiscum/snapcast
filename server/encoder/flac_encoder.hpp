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

#pragma once

// local headers
#include "encoder.hpp"

// 3rd party headers
#include "FLAC/stream_encoder.h"

// standard headers
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace encoder
{

/// Flac encoder
class FlacEncoder : public Encoder
{
public:
    /// c'tor
    explicit FlacEncoder(std::string codecOptions);
    /// d'tor
    ~FlacEncoder() override;

    void encode(const msg::PcmChunk& chunk) override;
    std::string getAvailableOptions() const override;
    std::string getDefaultOptions() const override;
    std::string name() const override;

    /// FLAC write callback
    FLAC__StreamEncoderWriteStatus write_callback(const FLAC__StreamEncoder* encoder, const FLAC__byte* buffer, size_t bytes, unsigned samples,
                                                  unsigned current_frame);

private:
    enum class PcmConversionMode
    {
        k8Bit,
        k16Bit,
        k24BitIn32Bit,
        k32Bit
    };

    [[nodiscard]] static size_t growthCapacity(size_t currentCapacity, size_t requiredCapacity);
    [[nodiscard]] FLAC__StreamEncoderWriteStatus appendToBuffer(char*& target, uint32_t& size, size_t& capacity, const FLAC__byte* source, size_t bytes) const;

    void initEncoder() override;

    FLAC__StreamEncoder* encoder_{nullptr};
    std::array<FLAC__StreamMetadata*, 2> metadata_{nullptr, nullptr};

    FLAC__int32* pcmBuffer_{nullptr};
    int pcmBufferSize_{0};
    PcmConversionMode conversionMode_{PcmConversionMode::k16Bit};
    size_t headerPayloadCapacity_{0};
    size_t flacPayloadCapacity_{0};

    size_t encodedSamples_{0};
    std::shared_ptr<msg::PcmChunk> flacChunk_;
};

} // namespace encoder
