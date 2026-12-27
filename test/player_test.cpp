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
#include "client/player/player.hpp"
#include "common/snap_exception.hpp"

// 3rd party headers
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include "throw_expectation.hpp"

// standard headers
#include <cmath>
#include <memory>


namespace
{

class TestPlayer : public player::Player
{
public:
    TestPlayer(boost::asio::io_context& io_context, const ClientSettings::Player& settings, std::shared_ptr<Stream> stream)
        : Player(io_context, settings, std::move(stream))
    {
    }

    bool needsThread() const override
    {
        return false;
    }

    double mappedVolume() const
    {
        return volume_.volume;
    }
};

ClientSettings::Player makeSettings(const std::string& mixerParameter)
{
    ClientSettings::Player settings;
    settings.player_name = "test";
    settings.mixer.mode = ClientSettings::Mixer::Mode::software;
    settings.mixer.parameter = mixerParameter;
    return settings;
}

} // namespace


TEST_CASE("Player software mixer rejects unknown mode")
{
    boost::asio::io_context io_context;
    auto stream = std::make_shared<Stream>(SampleFormat(48000, 16, 2), SampleFormat(48000, 16, 2));
    TestPlayer player(io_context, makeSettings("unknown:2"), stream);

    SNAPCAST_REQUIRE_THROWS_AS(player.setVolume({0.5, false}), SnapException);
}


TEST_CASE("Player software exp mode rejects invalid base")
{
    boost::asio::io_context io_context;
    auto stream = std::make_shared<Stream>(SampleFormat(48000, 16, 2), SampleFormat(48000, 16, 2));

    TestPlayer base_one(io_context, makeSettings("exp:1"), stream);
    SNAPCAST_REQUIRE_THROWS_AS(base_one.setVolume({0.5, false}), SnapException);

    TestPlayer base_zero(io_context, makeSettings("exp:0"), stream);
    SNAPCAST_REQUIRE_THROWS_AS(base_zero.setVolume({0.5, false}), SnapException);
}


TEST_CASE("Player software mixer mapping remains stable")
{
    boost::asio::io_context io_context;
    auto stream = std::make_shared<Stream>(SampleFormat(48000, 16, 2), SampleFormat(48000, 16, 2));

    SECTION("default exp mapping")
    {
        TestPlayer player(io_context, makeSettings(""), stream);
        player.setVolume({0.5, false});
        CHECK(player.mappedVolume() == Catch::Approx((std::pow(10.0, 0.5) - 1.0) / 9.0));
    }

    SECTION("poly mapping")
    {
        TestPlayer player(io_context, makeSettings("poly:2"), stream);
        player.setVolume({0.5, false});
        CHECK(player.mappedVolume() == Catch::Approx(0.25));
    }

    SECTION("poly default exponent")
    {
        TestPlayer player(io_context, makeSettings("poly"), stream);
        player.setVolume({0.5, false});
        CHECK(player.mappedVolume() == Catch::Approx(0.125));
    }

    SECTION("exp custom base")
    {
        TestPlayer player(io_context, makeSettings("exp:2"), stream);
        player.setVolume({0.5, false});
        CHECK(player.mappedVolume() == Catch::Approx(std::sqrt(2.0) - 1.0));
    }
}


TEST_CASE("Player software mixer rejects invalid numeric parameter")
{
    boost::asio::io_context io_context;
    auto stream = std::make_shared<Stream>(SampleFormat(48000, 16, 2), SampleFormat(48000, 16, 2));
    TestPlayer player(io_context, makeSettings("poly:not-a-number"), stream);

    SNAPCAST_REQUIRE_THROWS_AS(player.setVolume({0.5, false}), SnapException);
}


TEST_CASE("Player software mixer rejects numeric parameters with trailing characters")
{
    boost::asio::io_context io_context;
    auto stream = std::make_shared<Stream>(SampleFormat(48000, 16, 2), SampleFormat(48000, 16, 2));

    TestPlayer poly_with_suffix(io_context, makeSettings("poly:2x"), stream);
    SNAPCAST_REQUIRE_THROWS_AS(poly_with_suffix.setVolume({0.5, false}), SnapException);

    TestPlayer exp_with_suffix(io_context, makeSettings("exp:10garbage"), stream);
    SNAPCAST_REQUIRE_THROWS_AS(exp_with_suffix.setVolume({0.5, false}), SnapException);
}


TEST_CASE("Player software mixer mapping stays correct across repeated volume updates")
{
    boost::asio::io_context io_context;
    auto stream = std::make_shared<Stream>(SampleFormat(48000, 16, 2), SampleFormat(48000, 16, 2));
    TestPlayer player(io_context, makeSettings("exp:2"), stream);

    player.setVolume({0.25, false});
    CHECK(player.mappedVolume() == Catch::Approx(std::pow(2.0, 0.25) - 1.0));

    player.setVolume({0.5, false});
    CHECK(player.mappedVolume() == Catch::Approx(std::sqrt(2.0) - 1.0));
}
