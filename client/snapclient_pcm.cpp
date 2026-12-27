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

// prototype/interface header file
#include "snapclient_pcm.hpp"

// local headers
#include "common/str_compat.hpp"
#ifdef HAS_ALSA
#include "player/alsa_player.hpp"
#endif
#ifdef HAS_PULSE
#include "player/pulse_player.hpp"
#endif
#ifdef HAS_WASAPI
#include "player/wasapi_player.hpp"
#endif
#ifdef HAS_PIPEWIRE
#include "player/pipewire_player.hpp"
#endif

// standard headers
#include <stdexcept>
#include <tuple>


namespace snapclient
{

std::vector<player::PcmDevice> listBackendPcmDevices(const std::string& player_name, const std::string& parameter)
{
    std::ignore = parameter;
    std::vector<player::PcmDevice> pcm_devices;
#if defined(HAS_ALSA)
    if (player_name == player::ALSA)
        pcm_devices = player::AlsaPlayer::pcm_list();
#endif
#if defined(HAS_PULSE)
    if (player_name == player::PULSE)
        pcm_devices = player::PulsePlayer::pcm_list(parameter);
#endif
#if defined(HAS_WASAPI)
    if (player_name == player::WASAPI)
        pcm_devices = player::WASAPIPlayer::pcm_list();
#endif
#if defined(HAS_PIPEWIRE)
    if (player_name == player::PIPEWIRE)
        pcm_devices = player::PipeWirePlayer::pcm_list(parameter);
#endif
    return pcm_devices;
}


std::optional<player::PcmDevice> findPcmDevice(const std::vector<player::PcmDevice>& pcm_devices, const std::string& soundcard)
{
    try
    {
        const int soundcard_idx = cpt::stoi(soundcard);
        for (const auto& dev : pcm_devices)
            if (dev.idx == soundcard_idx)
                return dev;
    }
    catch (const std::invalid_argument&)
    {
    }
    catch (const std::out_of_range&)
    {
    }

    for (const auto& dev : pcm_devices)
        if (dev.name.find(soundcard) != std::string::npos)
            return dev;

    return std::nullopt;
}

} // namespace snapclient
