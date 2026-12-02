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


// local headers
#include "browse_mdns.hpp"

/// Bonjour based mDNS browser
class BrowseBonjour : public BrowsemDNS
{
public:
    /// get mDNS record for @p serviceName
    /// @param serviceName mDNS service name to resolve
    /// @param result output record, set to the resolved values on success
    /// @param timeout timeout in milliseconds, values <= 0 return immediately with false
    bool browse(const std::string& serviceName, mDNSResult& result, int timeout) override;
};
