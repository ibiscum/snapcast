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
#include "common/time_defs.hpp"
#include "message.hpp"

// standard headers
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <utility>


namespace msg
{

/**
 * Piece of raw data
 * Has information about "when" captured (timestamp)
 */
class WireChunk : public BaseMessage
{
public:
    /// c'tor
    explicit WireChunk(uint32_t size = 0) : BaseMessage(message_type::kWireChunk), payloadSize(size)
    {
        if (size > 0)
            payload = static_cast<char*>(malloc(size * sizeof(char)));
    }

    /// c'tor
    WireChunk(const WireChunk& wireChunk) : BaseMessage(wireChunk), timestamp(wireChunk.timestamp), payloadSize(wireChunk.payloadSize), payload(nullptr)
    {
        if ((payloadSize > 0) && (wireChunk.payload != nullptr))
        {
            payload = static_cast<char*>(malloc(payloadSize * sizeof(char)));
            if (payload != nullptr)
                memcpy(payload, wireChunk.payload, payloadSize);
        }
    }

    /// copy assignment
    /// @param wireChunk source object to copy from
    /// @return reference to this object
    WireChunk& operator=(const WireChunk& wireChunk)
    {
        if (this == &wireChunk)
            return *this;

        BaseMessage::operator=(wireChunk);
        timestamp = wireChunk.timestamp;

        char* new_payload = nullptr;
        if ((wireChunk.payloadSize > 0) && (wireChunk.payload != nullptr))
        {
            new_payload = static_cast<char*>(malloc(wireChunk.payloadSize * sizeof(char)));
            if (new_payload != nullptr)
                memcpy(new_payload, wireChunk.payload, wireChunk.payloadSize);
        }

        free(payload);
        payload = new_payload;
        payloadSize = wireChunk.payloadSize;
        return *this;
    }

    /// move c'tor
    WireChunk(WireChunk&& wireChunk) noexcept
        : BaseMessage(std::move(wireChunk)), timestamp(wireChunk.timestamp), payloadSize(wireChunk.payloadSize), payload(wireChunk.payload)
    {
        wireChunk.payloadSize = 0;
        wireChunk.payload = nullptr;
    }

    /// move assignment
    /// @param wireChunk source object to move from
    /// @return reference to this object
    WireChunk& operator=(WireChunk&& wireChunk) noexcept
    {
        if (this == &wireChunk)
            return *this;

        BaseMessage::operator=(std::move(wireChunk));
        timestamp = wireChunk.timestamp;
        free(payload);
        payloadSize = wireChunk.payloadSize;
        payload = wireChunk.payload;
        wireChunk.payloadSize = 0;
        wireChunk.payload = nullptr;
        return *this;
    }

    /// d'tor
    ~WireChunk() override
    {
        free(payload);
    }

    void read(std::istream& stream) override
    {
        readVal(stream, timestamp.sec);
        readVal(stream, timestamp.usec);
        readVal(stream, &payload, payloadSize);
    }

    uint32_t getSize() const override
    {
        return sizeof(tv) + sizeof(int32_t) + payloadSize;
    }

    /// @return playout time of the chunk (server time)
    virtual chronos::time_point_clk start() const
    {
        return chronos::time_point_clk(chronos::sec(timestamp.sec) + chronos::usec(timestamp.usec));
    }

    tv timestamp;           ///< playout timestamp (server time)
    uint32_t payloadSize;   ///< size of the payload
    char* payload{nullptr}; ///< raw chunk payload

    /// @return tuple of payload and payload size
    template <typename T>
    std::pair<T*, size_t> getPayload() const
    {
        return std::make_pair<T*, size_t>(reinterpret_cast<T*>(payload), payloadSize / sizeof(T));
    }

protected:
    void doserialize(std::ostream& stream) const override
    {
        writeVal(stream, timestamp.sec);
        writeVal(stream, timestamp.usec);
        writeVal(stream, payload, payloadSize);
    }
};
} // namespace msg
