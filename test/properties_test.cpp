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
#include "server/streamreader/properties.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

// standard headers
#include <sstream>

TEST_CASE("Properties invalid update clears optional fields")
{
    Properties properties;
    properties.rate = 1.25f;
    properties.shuffle = true;
    properties.volume = 42;
    properties.mute = false;
    properties.position = 12.5f;
    properties.minimum_rate = 0.5f;
    properties.maximum_rate = 2.0f;

    properties.fromJson(json{{"rate", "invalid"},
                             {"shuffle", "invalid"},
                             {"volume", "invalid"},
                             {"mute", "invalid"},
                             {"position", "invalid"},
                             {"minimumRate", "invalid"},
                             {"maximumRate", "invalid"}});

    CHECK_FALSE(properties.rate.has_value());
    CHECK_FALSE(properties.shuffle.has_value());
    CHECK_FALSE(properties.volume.has_value());
    CHECK_FALSE(properties.mute.has_value());
    CHECK_FALSE(properties.position.has_value());
    CHECK_FALSE(properties.minimum_rate.has_value());
    CHECK_FALSE(properties.maximum_rate.has_value());
}

TEST_CASE("Properties status conversion handles unknown values")
{
    CHECK(playback_status_from_string("playing") == PlaybackStatus::kPlaying);
    CHECK(playback_status_from_string("not-a-status") == PlaybackStatus::kUnknown);
    CHECK(loop_status_from_string("track") == LoopStatus::kTrack);
    CHECK(loop_status_from_string("not-a-status") == LoopStatus::kUnknown);

    std::stringstream playback_ss;
    playback_ss << "not-a-status";
    PlaybackStatus playback_status = PlaybackStatus::kPlaying;
    playback_ss >> playback_status;
    CHECK(playback_status == PlaybackStatus::kUnknown);

    std::stringstream loop_ss;
    loop_ss << "not-a-status";
    LoopStatus loop_status = LoopStatus::kTrack;
    loop_ss >> loop_status;
    CHECK(loop_status == LoopStatus::kUnknown);
}


TEST_CASE("Properties fromJson resets capability flags when fields are missing")
{
    Properties properties;
    properties.fromJson(json{{"canGoNext", true}, {"canGoPrevious", true}, {"canPlay", true}, {"canPause", true}, {"canSeek", true}, {"canControl", true}});
    CHECK(properties.can_go_next);
    CHECK(properties.can_go_previous);
    CHECK(properties.can_play);
    CHECK(properties.can_pause);
    CHECK(properties.can_seek);
    CHECK(properties.can_control);

    properties.fromJson(json::object());
    CHECK_FALSE(properties.can_go_next);
    CHECK_FALSE(properties.can_go_previous);
    CHECK_FALSE(properties.can_play);
    CHECK_FALSE(properties.can_pause);
    CHECK_FALSE(properties.can_seek);
    CHECK_FALSE(properties.can_control);
}


TEST_CASE("Properties toJson serializes status strings and metadata")
{
    Properties properties;
    properties.playback_status = PlaybackStatus::kPlaying;
    properties.loop_status = LoopStatus::kTrack;
    properties.metadata = Metadata{};
    properties.metadata->title = "Title";

    const auto j = properties.toJson();
    CHECK(j["playbackStatus"] == "playing");
    CHECK(j["loopStatus"] == "track");
    REQUIRE(j.contains("metadata"));
    CHECK(j["metadata"]["title"] == "Title");
}


TEST_CASE("Properties equality compares fields directly")
{
    Properties first;
    first.playback_status = PlaybackStatus::kPlaying;
    first.loop_status = LoopStatus::kPlaylist;
    first.rate = 1.0f;
    first.shuffle = true;
    first.volume = 55;
    first.mute = false;
    first.position = 10.0f;
    first.minimum_rate = 0.5f;
    first.maximum_rate = 2.0f;
    first.can_go_next = true;
    first.can_go_previous = false;
    first.can_play = true;
    first.can_pause = true;
    first.can_seek = true;
    first.can_control = true;
    first.metadata = Metadata{};
    first.metadata->title = "Title";

    Properties second = first;
    CHECK(first == second);

    second.metadata->title = "Other";
    CHECK_FALSE(first == second);
}
