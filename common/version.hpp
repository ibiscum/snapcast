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


// standard headers
#include <cstddef>
#include <string>


namespace version
{

#ifdef REVISION
static constexpr auto revision = REVISION;
#else
static constexpr auto revision = "";
#endif

#ifdef VERSION
static constexpr auto code = VERSION;
#else
static constexpr auto code = "";
#endif

static std::string rev(std::size_t len = 0)
{
    if (len == 0)
    {
        return revision;
    }
    return std::string(revision).substr(0, len);
}

static std::string compile_time_options()
{
    std::string options;
    auto add_option = [&options](const char* name)
    {
        if (!options.empty())
            options += ", ";
        options += name;
    };

#ifdef HAS_ALSA
    add_option("HAS_ALSA");
#endif
#ifdef HAS_AVAHI
    add_option("HAS_AVAHI");
#endif
#ifdef HAS_BONJOUR
    add_option("HAS_BONJOUR");
#endif
#ifdef HAS_COREAUDIO
    add_option("HAS_COREAUDIO");
#endif
#ifdef HAS_DAEMON
    add_option("HAS_DAEMON");
#endif
#ifdef HAS_EXPAT
    add_option("HAS_EXPAT");
#endif
#ifdef HAS_FLAC
    add_option("HAS_FLAC");
#endif
#ifdef HAS_JACK
    add_option("HAS_JACK");
#endif
#ifdef HAS_MDNS
    add_option("HAS_MDNS");
#endif
#ifdef HAS_OBOE
    add_option("HAS_OBOE");
#endif
#ifdef HAS_OGG
    add_option("HAS_OGG");
#endif
#ifdef HAS_OPENSL
    add_option("HAS_OPENSL");
#endif
#ifdef HAS_OPENSSL
    add_option("HAS_OPENSSL");
#endif
#ifdef HAS_OPUS
    add_option("HAS_OPUS");
#endif
#ifdef HAS_PIPEWIRE
    add_option("HAS_PIPEWIRE");
#endif
#ifdef HAS_PULSE
    add_option("HAS_PULSE");
#endif
#ifdef HAS_SDL2
    add_option("HAS_SDL2");
#endif
#ifdef HAS_SOXR
    add_option("HAS_SOXR");
#endif
#ifdef HAS_TREMOR
    add_option("HAS_TREMOR");
#endif
#ifdef HAS_VORBIS
    add_option("HAS_VORBIS");
#endif
#ifdef HAS_VORBIS_ENC
    add_option("HAS_VORBIS_ENC");
#endif
#ifdef HAS_WASAPI
    add_option("HAS_WASAPI");
#endif

    return options.empty() ? "none" : options;
}

} // namespace version
