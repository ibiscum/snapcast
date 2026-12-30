/***
    This file is part of snapcast
    Copyright (C) 2014-2025  Johannes Pohl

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
#include "publish_mdns.hpp"

// 3rd party headers
#include <avahi-client/client.h>
#include <avahi-client/publish.h>
#include <boost/asio/steady_timer.hpp>
#include <memory>

// standard headers
#include <string>
#include <vector>

struct AvahiSimplePoll;


/// Avahi based mDNS publisher
class PublishAvahi : public PublishmDNS
{
public:
    /// c'tor
    PublishAvahi(std::string serviceName, boost::asio::io_context& ioc);
    PublishAvahi(const PublishAvahi&) = delete;
    PublishAvahi& operator=(const PublishAvahi&) = delete;
    PublishAvahi(PublishAvahi&&) = delete;
    PublishAvahi& operator=(PublishAvahi&&) = delete;
    ~PublishAvahi() override;
    void publish(const std::vector<mDNSService>& services) override;

private:
    struct AvahiFreeDeleter
    {
        void operator()(char* ptr) const noexcept;
    };

    static void entry_group_callback(AvahiEntryGroup* g, AvahiEntryGroupState state, void* userdata);
    static void client_callback(AvahiClient* c, AvahiClientState state, void* userdata);
    void create_services(AvahiClient* c);
    void reset_state();
    void poll();
    AvahiClient* client_{nullptr};
    AvahiEntryGroup* group_{nullptr};
    AvahiSimplePoll* simple_poll_{nullptr};
    boost::asio::steady_timer timer_;
    std::unique_ptr<char, AvahiFreeDeleter> name_{nullptr};
    std::vector<mDNSService> services_;
};
