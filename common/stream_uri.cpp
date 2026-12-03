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

#ifndef NOMINMAX
#define NOMINMAX
#endif // NOMINMAX

// prototype/interface header file
#include "stream_uri.hpp"

// local headers
#include "common/logging.hpp"
#include "common/utils/string_utils.hpp"

// standard headers
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string>

using namespace std;
namespace strutils = utils::string;

static constexpr auto LOG_TAG = "StreamUri";


StreamUri::StreamUri(const std::string& uri)
{
    parse(uri);
}


void StreamUri::parse(const std::string& stream_uri)
{
    // https://en.wikipedia.org/wiki/Uniform_Resource_Identifier
    // scheme:[//[user:password@]host[:port]][/]path[?query][#fragment]
    // would be more elegant with regex. Not yet supported on my dev machine's gcc 4.8 :(
    LOG(DEBUG).tag(LOG_TAG) << "StreamUri: " << stream_uri << "\n";
    size_t pos;

    // Remove leading and trailing quotes
    uri = strutils::trim_copy(stream_uri);
    while (!uri.empty() && ((uri[0] == '\'') || (uri[0] == '"')))
        uri.erase(0, 1);
    while (!uri.empty() && ((uri[uri.length() - 1] == '\'') || (uri[uri.length() - 1] == '"')))
        uri.pop_back();

    // string decodedUri = strutils::uriDecode(uri);
    // LOG(DEBUG).tag(LOG_TAG) << "StreamUri decoded: " << decodedUri << "\n";

    string tmp(uri);

    // Parse scheme
    pos = tmp.find(':');
    if (pos == string::npos)
        throw invalid_argument("missing ':'");
    scheme = strutils::uriDecode(strutils::trim_copy(tmp.substr(0, pos)));
    tmp = tmp.substr(pos + 1);
    LOG(TRACE).tag(LOG_TAG) << "scheme: '" << scheme << "', tmp: '" << tmp << "'\n";
    // tmp = //[user:password@]host[:port][/]path[?query][#fragment]

    if (tmp.find("//") != 0)
        throw invalid_argument("missing host separator: '//'");
    tmp = tmp.substr(2);
    // tmp = [user:password@]host[:port][/]path[?query][#fragment]

    pos = tmp.find('@');
    if (pos != std::string::npos)
    {
        user = tmp.substr(0, pos);
        if (user.find(':') != std::string::npos)
            user = strutils::split_left(user, ':', password);
        tmp = tmp.substr(pos + 1);
    }

    pos = tmp.find('/');
    if (pos == string::npos)
    {
        pos = tmp.find('?');
        if (pos == string::npos)
            pos = tmp.length();
    }
    // [user:password@]host[:port][/]path[?query][#fragment]
    // pos:                        ^  or  ^  or             ^

    host = strutils::uriDecode(strutils::trim_copy(tmp.substr(0, pos)));
    std::string str_port;
    host = utils::string::split_left(host, ':', str_port);
    if (str_port.empty())
    {
        port = std::nullopt;
    }
    else
    {
        errno = 0;
        char* endptr = nullptr;
        const long parsed_port = std::strtol(str_port.c_str(), &endptr, 10);
        if ((endptr != nullptr) && (*endptr == '\0') && (errno != ERANGE) && (parsed_port > 0) &&
            (parsed_port <= std::numeric_limits<uint16_t>::max()))
        {
            port = static_cast<size_t>(parsed_port);
        }
        else
        {
            port = std::nullopt;
        }
    }

    tmp = tmp.substr(pos);
    path = tmp;
    pos = std::min(path.find('?'), path.find('#'));
    path = strutils::uriDecode(strutils::trim_copy(path.substr(0, pos)));
    LOG(TRACE).tag(LOG_TAG) << "host: '" << host << "', tmp: '" << tmp << "', path: '" << path << "'\n";

    string queryStr;
    pos = tmp.find('?');
    if (pos != string::npos)
    {
        tmp = tmp.substr(pos + 1);
        queryStr = tmp;
        LOG(TRACE).tag(LOG_TAG) << "path: '" << path << "', tmp: '" << tmp << "', query: '" << queryStr << "'\n";
    }

    pos = tmp.find('#');
    if (pos != string::npos)
    {
        queryStr = tmp.substr(0, pos);
        tmp = tmp.substr(pos + 1);
        fragment = strutils::uriDecode(strutils::trim_copy(tmp));
        LOG(TRACE).tag(LOG_TAG) << "query: '" << queryStr << "', fragment: '" << fragment << "', tmp: '" << tmp << "'\n";
    }

    vector<string> keyValueList = strutils::split(queryStr, '&');
    for (const auto& kv : keyValueList)
    {
        pos = kv.find('=');
        if (pos != string::npos)
        {
            string key = strutils::uriDecode(strutils::trim_copy(kv.substr(0, pos)));
            string value = strutils::uriDecode(strutils::trim_copy(kv.substr(pos + 1)));
            query[key] = value;
        }
    }
    LOG(DEBUG).tag(LOG_TAG) << "StreamUri.toString: " << toString() << "\n";
}


std::string StreamUri::toString() const
{
    // scheme:[//[user:password@]host[:port]][/]path[?query][#fragment]
    stringstream ss;
    ss << scheme << "://" << host;
    if (port.has_value())
        ss << ":" << port.value();

    ss << strutils::uriEncodePath(path);

    if (!query.empty())
    {
        ss << "?";
        auto iter = query.begin();
        while (true)
        {
            ss << strutils::uriEncode(iter->first) << "=" << strutils::uriEncode(iter->second);
            if (++iter == query.end())
                break;
            ss << "&";
        }
    }
    if (!fragment.empty())
        ss << "#" << strutils::uriEncode(fragment);

    return ss.str();
}


json StreamUri::toJson() const
{
    std::string host_port = host;
    if (port.has_value())
        host_port += ":" + std::to_string(port.value());

    json j = {{"raw", toString()}, {"scheme", scheme}, {"host", host_port}, {"path", path}, {"fragment", fragment}, {"query", query}};
    return j;
}


std::string StreamUri::getQuery(const std::string& key, const std::string& def) const
{
    auto iter = query.find(key);
    if (iter != query.end())
        return iter->second;
    return def;
}


bool StreamUri::operator==(const StreamUri& other) const
{
    return (other.scheme == scheme) && (other.host == host) && (other.port == port) && (other.path == path) && (other.query == query) &&
           (other.fragment == fragment);
}
