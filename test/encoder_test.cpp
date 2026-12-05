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

#include <catch2/catch_test_macros.hpp>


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


TEST_CASE("Encoder re-init replaces callback and sample format")
{
    TestEncoder encoder;
    bool firstCallbackCalled = false;
    bool secondCallbackCalled = false;

    encoder.init(
        [&firstCallbackCalled](const encoder::Encoder&, std::shared_ptr<msg::PcmChunk>, double)
        {
            firstCallbackCalled = true;
        },
        SampleFormat(48000, 16, 2));

    encoder.init(
        [&secondCallbackCalled](const encoder::Encoder&, std::shared_ptr<msg::PcmChunk>, double)
        {
            secondCallbackCalled = true;
        },
        SampleFormat(96000, 24, 2));

    msg::PcmChunk chunk;
    encoder.encode(chunk);

    CHECK_FALSE(firstCallbackCalled);
    CHECK(secondCallbackCalled);
    CHECK(encoder.observedSampleFormat().toString() == "96000:24:2");
}


TEST_CASE("Encoder base header is null until derived encoder sets it")
{
    TestEncoder encoder;
    CHECK(encoder.getHeader() == nullptr);
}
