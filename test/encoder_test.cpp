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

#include "server/encoder/encoder.hpp"
#include "server/encoder/null_encoder.hpp"
#include "server/encoder/pcm_encoder.hpp"
#include "common/snap_exception.hpp"
#if defined(HAS_FLAC)
#include "server/encoder/flac_encoder.hpp"
#endif
#if defined(HAS_OGG) && defined(HAS_VORBIS) && defined(HAS_VORBIS_ENC)
#include "server/encoder/ogg_encoder.hpp"
#endif
#if defined(HAS_OPUS)
#include "server/encoder/opus_encoder.hpp"
#endif

#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <type_traits>


namespace
{

class TestEncoder : public encoder::Encoder
{
public:
    using Encoder::Encoder;

    void encode(const msg::PcmChunk& chunk) override
    {
        auto pcmChunk = std::make_shared<msg::PcmChunk>(chunk);
        encoded_callback_(*this, pcmChunk, 1.0);
    }

    std::string name() const override
    {
        return "test";
    }

    std::string getDefaultOptions() const override
    {
        return "default-option";
    }

    std::string observedCodecOptions() const
    {
        return observedCodecOptions_;
    }

    const SampleFormat& observedSampleFormat() const
    {
        return observedSampleFormat_;
    }

    bool initCalled() const
    {
        return initCalled_;
    }

protected:
    void initEncoder() override
    {
        initCalled_ = true;
        observedCodecOptions_ = codecOptions_;
        observedSampleFormat_ = sampleFormat_;
    }

private:
    bool initCalled_{false};
    std::string observedCodecOptions_;
    SampleFormat observedSampleFormat_;
};

} // namespace


TEST_CASE("Encoder init uses default options when none are provided")
{
    TestEncoder encoder;
    SampleFormat format(48000, 16, 2);

    encoder.init([](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double) {}, format);

    REQUIRE(encoder.initCalled());
    CHECK(encoder.observedCodecOptions() == "default-option");
    CHECK(encoder.observedSampleFormat().toString() == "48000:16:2");
}


TEST_CASE("Encoder init keeps explicitly configured options")
{
    TestEncoder encoder("explicit-option");
    SampleFormat format(44100, 24, 2);

    encoder.init([](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double) {}, format);

    REQUIRE(encoder.initCalled());
    CHECK(encoder.observedCodecOptions() == "explicit-option");
    CHECK(encoder.observedSampleFormat().toString() == "44100:24:2");
}


TEST_CASE("Encoder encode invokes callback after init")
{
    TestEncoder encoder;
    bool callbackCalled = false;

    encoder.init(
        [&callbackCalled](const encoder::Encoder& source, std::shared_ptr<msg::PcmChunk> chunk, double duration)
        {
            callbackCalled = true;
            CHECK(source.name() == "test");
            REQUIRE(chunk != nullptr);
            CHECK(duration == 1.0);
        },
        SampleFormat(48000, 16, 2));

    msg::PcmChunk chunk;
    encoder.encode(chunk);

    CHECK(callbackCalled);
}


TEST_CASE("Encoder encode before init does not throw")
{
    TestEncoder encoder;
    msg::PcmChunk chunk;

    REQUIRE_NOTHROW(encoder.encode(chunk));
}


TEST_CASE("NullEncoder exposes null codec header")
{
    encoder::NullEncoder encoder("");
    const auto header = encoder.getHeader();

    REQUIRE(header != nullptr);
    CHECK(header->codec == "null");
}


TEST_CASE("NullEncoder does not emit encoded callback")
{
    encoder::NullEncoder encoder("");
    bool callbackCalled = false;
    const SampleFormat format(48000, 16, 2);
    msg::PcmChunk chunk(format, 8);

    encoder.init(
        [&callbackCalled](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double)
        {
            callbackCalled = true;
        },
        format);

    encoder.encode(chunk);
    CHECK_FALSE(callbackCalled);
}


TEST_CASE("NullEncoder accepts arbitrary codec options")
{
    encoder::NullEncoder encoder("any-option-string");
    const SampleFormat format(48000, 16, 2);

    REQUIRE_NOTHROW(encoder.init([](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double) {}, format));
}


TEST_CASE("PcmEncoder init creates pcm header")
{
    encoder::PcmEncoder encoder("");
    const SampleFormat format(48000, 16, 2);

    encoder.init([](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double) {}, format);

    CHECK(encoder.name() == "pcm");
    const auto header = encoder.getHeader();
    REQUIRE(header != nullptr);
    CHECK(header->codec == "pcm");
    CHECK(header->payloadSize == 44);
    REQUIRE(header->payload != nullptr);
}


TEST_CASE("PcmEncoder encode emits copied payload")
{
    encoder::PcmEncoder encoder("");
    const SampleFormat format(48000, 16, 2);
    msg::PcmChunk input(format, 8);
    std::memcpy(input.payload, "ABCDEFGH", 8);

    bool callbackCalled = false;
    std::shared_ptr<msg::PcmChunk> encodedChunk;
    double encodedDurationMs = 0.0;
    encoder.init(
        [&callbackCalled, &encodedChunk, &encodedDurationMs](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>& chunk, double duration)
        {
            callbackCalled = true;
            encodedChunk = chunk;
            encodedDurationMs = duration;
        },
        format);

    encoder.encode(input);

    REQUIRE(callbackCalled);
    REQUIRE(encodedChunk != nullptr);
    CHECK(encodedChunk->payloadSize == input.payloadSize);
    CHECK(std::memcmp(encodedChunk->payload, input.payload, input.payloadSize) == 0);
    CHECK(encodedDurationMs == input.durationMs());
}

#if defined(HAS_FLAC)
TEST_CASE("FlacEncoder is not copyable or movable")
{
    CHECK_FALSE(std::is_copy_constructible_v<encoder::FlacEncoder>);
    CHECK_FALSE(std::is_copy_assignable_v<encoder::FlacEncoder>);
    CHECK_FALSE(std::is_move_constructible_v<encoder::FlacEncoder>);
    CHECK_FALSE(std::is_move_assignable_v<encoder::FlacEncoder>);
}


TEST_CASE("FlacEncoder init rejects non-numeric compression options")
{
    encoder::FlacEncoder encoder("invalid");
    const SampleFormat format(48000, 16, 2);

    REQUIRE_THROWS_AS(encoder.init([](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double) {}, format), SnapException);
}


TEST_CASE("FlacEncoder init rejects out-of-range compression options")
{
    encoder::FlacEncoder encoder("9");
    const SampleFormat format(48000, 16, 2);

    REQUIRE_THROWS_AS(encoder.init([](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double) {}, format), SnapException);
}
#endif

#if defined(HAS_OGG) && defined(HAS_VORBIS) && defined(HAS_VORBIS_ENC)
TEST_CASE("OggEncoder is not copyable or movable")
{
    CHECK_FALSE(std::is_copy_constructible_v<encoder::OggEncoder>);
    CHECK_FALSE(std::is_copy_assignable_v<encoder::OggEncoder>);
    CHECK_FALSE(std::is_move_constructible_v<encoder::OggEncoder>);
    CHECK_FALSE(std::is_move_assignable_v<encoder::OggEncoder>);
}


TEST_CASE("OggEncoder init rejects missing mode separator")
{
    encoder::OggEncoder encoder("VBR");
    const SampleFormat format(48000, 16, 2);

    REQUIRE_THROWS_AS(encoder.init([](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double) {}, format), SnapException);
}


TEST_CASE("OggEncoder init rejects unsupported mode")
{
    encoder::OggEncoder encoder("CBR:0.5");
    const SampleFormat format(48000, 16, 2);

    REQUIRE_THROWS_AS(encoder.init([](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double) {}, format), SnapException);
}


TEST_CASE("OggEncoder init rejects non-numeric quality")
{
    encoder::OggEncoder encoder("VBR:abc");
    const SampleFormat format(48000, 16, 2);

    REQUIRE_THROWS_AS(encoder.init([](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double) {}, format), SnapException);
}


TEST_CASE("OggEncoder init rejects out-of-range quality")
{
    encoder::OggEncoder encoder("VBR:1.5");
    const SampleFormat format(48000, 16, 2);

    REQUIRE_THROWS_AS(encoder.init([](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double) {}, format), SnapException);
}
#endif

#if defined(HAS_OPUS)
TEST_CASE("OpusEncoder is not copyable or movable")
{
    CHECK_FALSE(std::is_copy_constructible_v<encoder::OpusEncoder>);
    CHECK_FALSE(std::is_copy_assignable_v<encoder::OpusEncoder>);
    CHECK_FALSE(std::is_move_constructible_v<encoder::OpusEncoder>);
    CHECK_FALSE(std::is_move_assignable_v<encoder::OpusEncoder>);
}


TEST_CASE("OpusEncoder exposes expected metadata")
{
    encoder::OpusEncoder encoder("BITRATE:192000,COMPLEXITY:10");
    const auto header = encoder.getHeader();

    REQUIRE(header != nullptr);
    CHECK(header->codec == "opus");
    CHECK(encoder.name() == "opus");
    CHECK(encoder.getDefaultOptions() == "BITRATE:192000,COMPLEXITY:10");
    CHECK_FALSE(encoder.getAvailableOptions().empty());
}


TEST_CASE("OpusEncoder init rejects non-stereo input")
{
    encoder::OpusEncoder encoder("BITRATE:192000,COMPLEXITY:10");
    const SampleFormat format(48000, 16, 1);

    REQUIRE_THROWS_AS(encoder.init([](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double) {}, format), SnapException);
}


TEST_CASE("OpusEncoder init rejects unknown option")
{
    encoder::OpusEncoder encoder("FOO:1");
    const SampleFormat format(48000, 16, 2);

    REQUIRE_THROWS_AS(encoder.init([](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double) {}, format), SnapException);
}


TEST_CASE("OpusEncoder init rejects non-numeric bitrate")
{
    encoder::OpusEncoder encoder("BITRATE:abc,COMPLEXITY:10");
    const SampleFormat format(48000, 16, 2);

    REQUIRE_THROWS_AS(encoder.init([](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double) {}, format), SnapException);
}


TEST_CASE("OpusEncoder init rejects out-of-range complexity")
{
    encoder::OpusEncoder encoder("BITRATE:192000,COMPLEXITY:11");
    const SampleFormat format(48000, 16, 2);

    REQUIRE_THROWS_AS(encoder.init([](const encoder::Encoder&, const std::shared_ptr<msg::PcmChunk>&, double) {}, format), SnapException);
}
#endif
