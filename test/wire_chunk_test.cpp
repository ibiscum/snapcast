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
#include "common/message/wire_chunk.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <cstdint>
#include <sstream>
#include <vector>


TEST_CASE("WireChunk copy constructor deep copies payload")
{
    msg::WireChunk source(3);
    REQUIRE(source.payload != nullptr);
    source.timestamp = tv(4, 500);
    source.payload[0] = 0x11;
    source.payload[1] = 0x22;
    source.payload[2] = 0x33;

    msg::WireChunk copy(source);
    REQUIRE(copy.payload != nullptr);
    REQUIRE(copy.payload != source.payload);
    CHECK(copy.payloadSize == 3);
    CHECK(copy.timestamp.sec == 4);
    CHECK(copy.timestamp.usec == 500);
    CHECK(static_cast<uint8_t>(copy.payload[0]) == 0x11);
    CHECK(static_cast<uint8_t>(copy.payload[1]) == 0x22);
    CHECK(static_cast<uint8_t>(copy.payload[2]) == 0x33);

    source.payload[0] = 0x44;
    CHECK(static_cast<uint8_t>(copy.payload[0]) == 0x11);
}


TEST_CASE("WireChunk copy assignment deep copies payload")
{
    msg::WireChunk source(2);
    REQUIRE(source.payload != nullptr);
    source.payload[0] = 0x7a;
    source.payload[1] = 0x7b;
    source.timestamp = tv(9, 123);

    msg::WireChunk destination(4);
    REQUIRE(destination.payload != nullptr);
    destination.payload[0] = 0x01;

    destination = source;

    REQUIRE(destination.payload != nullptr);
    REQUIRE(destination.payload != source.payload);
    CHECK(destination.payloadSize == 2);
    CHECK(destination.timestamp.sec == 9);
    CHECK(destination.timestamp.usec == 123);
    CHECK(static_cast<uint8_t>(destination.payload[0]) == 0x7a);
    CHECK(static_cast<uint8_t>(destination.payload[1]) == 0x7b);
}


TEST_CASE("WireChunk roundtrip preserves timestamp and payload")
{
    msg::WireChunk source(4);
    REQUIRE(source.payload != nullptr);
    source.timestamp = tv(3, 250000);
    source.payload[0] = 0x10;
    source.payload[1] = 0x20;
    source.payload[2] = 0x30;
    source.payload[3] = 0x40;

    std::ostringstream stream(std::ios::binary);
    source.serialize(stream);
    const std::string serialized = stream.str();
    REQUIRE(!serialized.empty());

    std::vector<char> data(serialized.begin(), serialized.end());
    msg::BaseMessage base;
    base.deserialize(data.data());

    msg::WireChunk decoded;
    decoded.deserialize(base, data.data() + base.getSize());
    REQUIRE(decoded.payload != nullptr);
    CHECK(decoded.timestamp.sec == 3);
    CHECK(decoded.timestamp.usec == 250000);
    CHECK(decoded.payloadSize == 4);
    CHECK(static_cast<uint8_t>(decoded.payload[0]) == 0x10);
    CHECK(static_cast<uint8_t>(decoded.payload[1]) == 0x20);
    CHECK(static_cast<uint8_t>(decoded.payload[2]) == 0x30);
    CHECK(static_cast<uint8_t>(decoded.payload[3]) == 0x40);

    const auto payload = decoded.getPayload<uint16_t>();
    CHECK(payload.second == 2);
}


TEST_CASE("WireChunk move operations transfer payload ownership")
{
    msg::WireChunk source(2);
    REQUIRE(source.payload != nullptr);
    source.timestamp = tv(1, 2);
    source.payload[0] = 0x5a;
    source.payload[1] = 0x6b;

    char* original_payload = source.payload;
    msg::WireChunk moved(std::move(source));
    CHECK(source.payload == nullptr);
    CHECK(source.payloadSize == 0);
    REQUIRE(moved.payload == original_payload);
    CHECK(moved.payloadSize == 2);
    CHECK(moved.timestamp.sec == 1);
    CHECK(moved.timestamp.usec == 2);

    msg::WireChunk destination(1);
    destination = std::move(moved);
    CHECK(moved.payload == nullptr);
    CHECK(moved.payloadSize == 0);
    REQUIRE(destination.payload == original_payload);
    CHECK(destination.payloadSize == 2);
}


TEST_CASE("WireChunk zero-size payload stays null")
{
    msg::WireChunk chunk(0);
    CHECK(chunk.payload == nullptr);
    CHECK(chunk.payloadSize == 0);
    CHECK(chunk.getSize() == sizeof(tv) + sizeof(int32_t));
}
