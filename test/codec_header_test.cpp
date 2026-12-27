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
#include "common/message/codec_header.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <cstdint>
#include <sstream>
#include <utility>
#include <vector>


TEST_CASE("CodecHeader copy constructor makes deep payload copy")
{
    msg::CodecHeader original("opus", 3);
    REQUIRE(original.payload != nullptr);
    original.payload[0] = 0x11;
    original.payload[1] = 0x22;
    original.payload[2] = 0x33;

    msg::CodecHeader copy(original);
    REQUIRE(copy.payload != nullptr);
    REQUIRE(copy.payload != original.payload);
    CHECK(copy.payloadSize == 3);
    CHECK(copy.codec == "opus");
    CHECK(static_cast<uint8_t>(copy.payload[0]) == 0x11);
    CHECK(static_cast<uint8_t>(copy.payload[1]) == 0x22);
    CHECK(static_cast<uint8_t>(copy.payload[2]) == 0x33);

    original.payload[0] = 0x44;
    CHECK(static_cast<uint8_t>(copy.payload[0]) == 0x11);
}


TEST_CASE("CodecHeader copy assignment replaces payload with deep copy")
{
    msg::CodecHeader source("flac", 2);
    REQUIRE(source.payload != nullptr);
    source.payload[0] = 0x01;
    source.payload[1] = 0x02;

    msg::CodecHeader destination("pcm", 4);
    REQUIRE(destination.payload != nullptr);
    destination.payload[0] = 0x7f;

    destination = source;

    REQUIRE(destination.payload != nullptr);
    REQUIRE(destination.payload != source.payload);
    CHECK(destination.codec == "flac");
    CHECK(destination.payloadSize == 2);
    CHECK(static_cast<uint8_t>(destination.payload[0]) == 0x01);
    CHECK(static_cast<uint8_t>(destination.payload[1]) == 0x02);

    source.payload[0] = 0x55;
    CHECK(static_cast<uint8_t>(source.payload[0]) == 0x55);
    CHECK(static_cast<uint8_t>(destination.payload[0]) == 0x01);
}


TEST_CASE("CodecHeader roundtrip preserves codec and payload")
{
    msg::CodecHeader header("pcm", 4);
    REQUIRE(header.payload != nullptr);
    header.payload[0] = 0x10;
    header.payload[1] = 0x20;
    header.payload[2] = 0x30;
    header.payload[3] = 0x40;

    std::ostringstream stream(std::ios::binary);
    header.serialize(stream);
    std::string serialized = stream.str();
    REQUIRE(!serialized.empty());

    std::vector<char> data(serialized.begin(), serialized.end());
    msg::BaseMessage base;
    base.deserialize(data.data());

    msg::CodecHeader decoded;
    decoded.deserialize(base, data.data() + base.getSize());
    REQUIRE(decoded.payload != nullptr);
    CHECK(decoded.codec == "pcm");
    CHECK(decoded.payloadSize == 4);
    CHECK(static_cast<uint8_t>(decoded.payload[0]) == 0x10);
    CHECK(static_cast<uint8_t>(decoded.payload[1]) == 0x20);
    CHECK(static_cast<uint8_t>(decoded.payload[2]) == 0x30);
    CHECK(static_cast<uint8_t>(decoded.payload[3]) == 0x40);
}


TEST_CASE("CodecHeader move constructor transfers payload ownership")
{
    msg::CodecHeader source("opus", 2);
    REQUIRE(source.payload != nullptr);
    source.payload[0] = 0xAB;
    source.payload[1] = 0xCD;
    auto* original_payload = source.payload;

    msg::CodecHeader moved(std::move(source));

    CHECK(moved.payload == original_payload);
    CHECK(moved.codec == "opus");
    CHECK(moved.payloadSize == 2);
    CHECK(static_cast<uint8_t>(moved.payload[0]) == 0xAB);
    CHECK(static_cast<uint8_t>(moved.payload[1]) == 0xCD);
    CHECK(source.payload == nullptr);
    CHECK(source.payloadSize == 0);
}


TEST_CASE("CodecHeader move assignment releases old payload and takes ownership")
{
    msg::CodecHeader source("flac", 3);
    REQUIRE(source.payload != nullptr);
    source.payload[0] = 0x01;
    source.payload[1] = 0x02;
    source.payload[2] = 0x03;
    auto* source_payload = source.payload;

    msg::CodecHeader destination("pcm", 1);
    REQUIRE(destination.payload != nullptr);

    destination = std::move(source);

    CHECK(destination.payload == source_payload);
    CHECK(destination.codec == "flac");
    CHECK(destination.payloadSize == 3);
    CHECK(static_cast<uint8_t>(destination.payload[0]) == 0x01);
    CHECK(static_cast<uint8_t>(destination.payload[1]) == 0x02);
    CHECK(static_cast<uint8_t>(destination.payload[2]) == 0x03);
    CHECK(source.payload == nullptr);
    CHECK(source.payloadSize == 0);
}


TEST_CASE("CodecHeader with empty payload serializes and deserializes safely")
{
    msg::CodecHeader header("pcm", 0);
    CHECK(header.payload == nullptr);

    std::ostringstream stream(std::ios::binary);
    header.serialize(stream);

    const auto serialized = stream.str();
    std::vector<char> data(serialized.begin(), serialized.end());
    msg::BaseMessage base;
    base.deserialize(data.data());

    msg::CodecHeader decoded;
    decoded.deserialize(base, data.data() + base.getSize());
    CHECK(decoded.codec == "pcm");
    CHECK(decoded.payloadSize == 0);
}


TEST_CASE("CodecHeader serializes zero payload when payload pointer is null")
{
    msg::CodecHeader header("pcm", 0);
    header.payloadSize = 4;
    header.payload = nullptr;

    std::ostringstream stream(std::ios::binary);
    header.serialize(stream);

    const auto serialized = stream.str();
    std::vector<char> data(serialized.begin(), serialized.end());
    msg::BaseMessage base;
    base.deserialize(data.data());

    msg::CodecHeader decoded;
    decoded.deserialize(base, data.data() + base.getSize());
    CHECK(decoded.codec == "pcm");
    CHECK(decoded.payloadSize == 0);
}
