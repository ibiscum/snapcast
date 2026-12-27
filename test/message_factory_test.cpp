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
#include "common/message/factory.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>

// standard headers
#include <cstring>
#include <cstdint>
#include <sstream>
#include <vector>


namespace
{

template <typename MessageType>
std::pair<msg::BaseMessage, std::vector<char>> serializeToBaseAndPayload(const MessageType& message)
{
    std::ostringstream stream(std::ios::binary);
    message.serialize(stream);
    const std::string serialized = stream.str();
    std::vector<char> data(serialized.begin(), serialized.end());
    msg::BaseMessage base;
    base.deserialize(data.data());
    return {base, std::move(data)};
}

} // namespace


TEST_CASE("Factory creates Error message from base header and payload")
{
    const msg::Error source(500, "server_error", "Unexpected server error");
    auto [base, data] = serializeToBaseAndPayload(source);

    auto created = msg::factory::createMessage(base, data.data() + base.getSize());
    REQUIRE(created != nullptr);

    auto error = msg::message_cast<msg::Error>(std::move(created));
    REQUIRE(error != nullptr);
    CHECK(error->code == 500);
    CHECK(error->error == "server_error");
    CHECK(error->message == "Unexpected server error");
}


TEST_CASE("Factory maps WireChunk message type to PcmChunk")
{
    msg::WireChunk source(3);
    REQUIRE(source.payload != nullptr);
    source.timestamp = tv(42, 1234);
    source.payload[0] = 0x11;
    source.payload[1] = 0x22;
    source.payload[2] = 0x33;

    auto [base, data] = serializeToBaseAndPayload(source);
    auto created = msg::factory::createMessage(base, data.data() + base.getSize());
    REQUIRE(created != nullptr);
    CHECK(created->type == message_type::kWireChunk);

    auto pcm = msg::message_cast<msg::PcmChunk>(std::move(created));
    REQUIRE(pcm != nullptr);
    REQUIRE(pcm->payload != nullptr);
    CHECK(pcm->payloadSize == 3);
    CHECK(pcm->timestamp.sec == 42);
    CHECK(pcm->timestamp.usec == 1234);
    CHECK(static_cast<uint8_t>(pcm->payload[0]) == 0x11);
    CHECK(static_cast<uint8_t>(pcm->payload[1]) == 0x22);
    CHECK(static_cast<uint8_t>(pcm->payload[2]) == 0x33);
}


TEST_CASE("Factory returns nullptr for unknown message type")
{
    msg::BaseMessage base;
    std::vector<char> header(base.getSize(), 0);
    uint16_t wire_type = SWAP_16(static_cast<uint16_t>(message_type::kLast) + 1U);
    std::memcpy(header.data(), &wire_type, sizeof(wire_type));
    base.deserialize(header.data());

    CHECK(msg::factory::createMessage(base, nullptr) == nullptr);
}


TEST_CASE("Factory creates Hello message from serialized payload")
{
    const msg::Hello source("aa:bb:cc:dd:ee:ff", "client-id", 1, std::nullopt);
    auto [base, data] = serializeToBaseAndPayload(source);

    auto created = msg::factory::createMessage(base, data.data() + base.getSize());
    REQUIRE(created != nullptr);
    CHECK(created->type == message_type::kHello);

    auto hello = msg::message_cast<msg::Hello>(std::move(created));
    REQUIRE(hello != nullptr);
    CHECK(hello->getId() == "client-id");
    CHECK(hello->getMacAddress() == "aa:bb:cc:dd:ee:ff");
}


TEST_CASE("Factory returns nullptr for unsupported base message type")
{
    msg::BaseMessage source(message_type::kBase);
    auto [base, data] = serializeToBaseAndPayload(source);
    CHECK(msg::factory::createMessage(base, data.data() + base.getSize()) == nullptr);
}


TEST_CASE("message_cast returns nullptr for mismatched message type")
{
    std::unique_ptr<msg::BaseMessage> base = std::make_unique<msg::Error>(1, "err", "details");
    auto hello = msg::message_cast<msg::Hello>(std::move(base));
    CHECK(hello == nullptr);
}


TEST_CASE("message_cast handles null input safely")
{
    std::unique_ptr<msg::BaseMessage> base;
    auto error = msg::message_cast<msg::Error>(std::move(base));
    CHECK(error == nullptr);
}
