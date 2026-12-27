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
#include "snapclient_strings.hpp"


namespace snapclient
{

std::string missingHostConfigurationMessage()
{
    return "Snapserver host not configured and mDNS not available, please configure a server URL as the last command line argument.";
}


std::string noPlayerOptionsMessage(const std::string& player_name)
{
    return "No options available for \"" + player_name + "\"\n";
}

} // namespace snapclient
