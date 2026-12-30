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
#include "tcp_stream.hpp"

// local headers
#include "common/logging.hpp"
#include "common/snap_exception.hpp"
#include "common/str_compat.hpp"

// 3rd party headers

// standard headers
#include <cstdint>
#include <limits>
#include <memory>


using namespace std;

namespace streamreader
{

static constexpr auto LOG_TAG = "TcpStream";

TcpStream::TcpStream(PcmStream::Listener* pcmListener, boost::asio::io_context& ioc, const ServerSettings& server_settings, const StreamUri& uri,
                     PcmStream::Source source)
    : AsioStream<tcp::socket>(pcmListener, ioc, server_settings, uri, source), reconnect_timer_(strand_)
{
    static constexpr uint16_t DEFAULT_PORT = 4953;
    const auto host = uri_.host;
    const auto uri_port = uri_.port.value_or(DEFAULT_PORT);
    if (uri_port > std::numeric_limits<uint16_t>::max())
        throw SnapException("TCP port out of range: " + cpt::to_string(uri_port));
    auto port = static_cast<uint16_t>(uri_port);

    auto mode = uri_.getQuery("mode", "server");
    if (mode == "server")
        is_server_ = true;
    else if (mode == "client")
        is_server_ = false;
    else
        throw SnapException("mode must be 'client' or 'server'");

    const int query_port = cpt::stoi(uri_.getQuery("port", cpt::to_string(port)), static_cast<int>(port));
    if (query_port < 0 || query_port > std::numeric_limits<uint16_t>::max())
        throw SnapException("TCP port out of range: " + cpt::to_string(query_port));
    port = static_cast<uint16_t>(query_port);

    boost::system::error_code ec;
    auto address = boost::asio::ip::make_address(host, ec);
    if (ec)
        throw SnapException("Invalid host address '" + host + "': " + ec.message());
    endpoint_ = tcp::endpoint(address, port);

    LOG(INFO).tag(LOG_TAG) << "TcpStream host: " << host << ", port: " << port << ", is server: " << is_server_ << "\n";
    if (is_server_)
        acceptor_ = make_unique<tcp::acceptor>(strand_, endpoint_);
}


void TcpStream::connect()
{
    if (!active_)
        return;

    if (is_server_)
    {
        acceptor_->async_accept([this, self = shared_from_this()](const boost::system::error_code& ec, tcp::socket socket)
        {
            if (!active_)
                return;

            if (!ec)
            {
                LOG(DEBUG).tag(LOG_TAG) << "New client connection\n";
                stream_ = make_unique<tcp::socket>(std::move(socket));
                on_connect();
            }
            else
            {
                if (ec == boost::asio::error::operation_aborted)
                    return;
                LOG(ERROR).tag(LOG_TAG) << "Accept failed: " << ec.message() << "\n";
            }
        });
    }
    else
    {
        stream_ = make_unique<tcp::socket>(strand_);
        stream_->async_connect(endpoint_, [this, self = shared_from_this()](const boost::system::error_code& ec)
        {
            if (!active_)
                return;

            if (!ec)
            {
                LOG(DEBUG).tag(LOG_TAG) << "Connected\n";
                on_connect();
            }
            else
            {
                if (ec == boost::asio::error::operation_aborted)
                    return;
                LOG(DEBUG).tag(LOG_TAG) << "Connect failed: " << ec.message() << "\n";
                wait(reconnect_timer_, 1s, [this, self = shared_from_this()] { connect(); });
            }
        });
    }
}


void TcpStream::disconnect()
{
    reconnect_timer_.cancel();
    if (acceptor_)
    {
        acceptor_->cancel();
        boost::system::error_code ec;
        acceptor_->close(ec);
    }
    AsioStream<tcp::socket>::disconnect();
}


} // namespace streamreader
