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
#include "message.hpp"

// standard headers
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>

namespace msg
{

/**
 * Codec dependent header of encoded data stream
 */
class CodecHeader : public BaseMessage
{
public:
    /// c'tor taking the @p codec_name and @p size of the payload
    explicit CodecHeader(std::string codec_name = "", uint32_t size = 0)
        : BaseMessage(message_type::kCodecHeader), payloadSize(size), codec(std::move(codec_name))
    {
        if (size > 0)
        {
            payload = static_cast<char*>(malloc(size));
            if (payload == nullptr)
                payloadSize = 0;
        }
    }

    /// c'tor
    CodecHeader(const CodecHeader& other) : BaseMessage(other), payloadSize(other.payloadSize), codec(other.codec)
    {
        if ((payloadSize > 0) && (other.payload != nullptr))
        {
            payload = static_cast<char*>(malloc(payloadSize));
            if (payload != nullptr)
                memcpy(payload, other.payload, payloadSize);
            else
                payloadSize = 0;
        }
    }

    /// copy assignment
    /// @param other source object to copy from
    /// @return reference to this object
    CodecHeader& operator=(const CodecHeader& other)
    {
        if (this == &other)
            return *this;

        BaseMessage::operator=(other);
        codec = other.codec;

        char* new_payload = nullptr;
        if ((other.payloadSize > 0) && (other.payload != nullptr))
        {
            new_payload = static_cast<char*>(malloc(other.payloadSize));
            if (new_payload != nullptr)
                memcpy(new_payload, other.payload, other.payloadSize);
        }

        free(payload);
        payload = new_payload;
        payloadSize = (new_payload != nullptr) ? other.payloadSize : 0;

        return *this;
    }

    /// move c'tor
    CodecHeader(CodecHeader&& other) noexcept
        : BaseMessage(other), payloadSize(other.payloadSize), payload(other.payload), codec(std::move(other.codec))
    {
        other.payloadSize = 0;
        other.payload = nullptr;
    }

    /// move assignment
    /// @param other source object to move from
    /// @return reference to this object
    CodecHeader& operator=(CodecHeader&& other) noexcept
    {
        if (this == &other)
            return *this;

        BaseMessage::operator=(other);
        codec = std::move(other.codec);
        free(payload);
        payloadSize = other.payloadSize;
        payload = other.payload;
        other.payloadSize = 0;
        other.payload = nullptr;
        return *this;
    }

    /// d'tor
    ~CodecHeader() override
    {
        free(payload);
    }

    void read(std::istream& stream) override
    {
        readVal(stream, codec);
        readVal(stream, &payload, payloadSize);
    }

    uint32_t getSize() const override
    {
        return static_cast<uint32_t>(sizeof(uint32_t) + codec.size() + sizeof(uint32_t) + effectivePayloadSize());
    }

    /// payload size
    uint32_t payloadSize;
    /// the payload
    char* payload{nullptr};
    /// name of the codec
    std::string codec;

protected:
    void doserialize(std::ostream& stream) const override
    {
        writeVal(stream, codec);
        writeVal(stream, payload, effectivePayloadSize());
    }

private:
    uint32_t effectivePayloadSize() const
    {
        return (payload != nullptr) ? payloadSize : 0;
    }
};

} // namespace msg
