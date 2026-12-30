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

// prototype/interface header file
#include "publish_avahi.hpp"

// local headers
#include "common/logging.hpp"

// 3rd party headers
#include <avahi-common/alternative.h>
#include <avahi-common/error.h>
#include <avahi-common/malloc.h>
#include <avahi-common/simple-watch.h>

// standard headers
#include <cassert>
#include <chrono>


static constexpr auto LOG_TAG = "Avahi";
static constexpr auto POLL_INTERVAL = std::chrono::milliseconds(100);

void PublishAvahi::AvahiFreeDeleter::operator()(char* ptr) const noexcept
{
    avahi_free(ptr);
}

PublishAvahi::PublishAvahi(std::string serviceName, boost::asio::io_context& ioc) : PublishmDNS(std::move(serviceName), ioc), timer_(ioc)
{
    name_.reset(avahi_strdup(serviceName_.c_str()));
}


void PublishAvahi::publish(const std::vector<mDNSService>& services)
{
    reset_state();
    services_ = services;

    // Allocate main loop object
    if ((simple_poll_ = avahi_simple_poll_new()) == nullptr)
    {
        LOG(ERROR).tag(LOG_TAG) << "Failed to create simple poll object.\n";
        return;
    }

    // Allocate a new client
    int error;
    client_ = avahi_client_new(avahi_simple_poll_get(simple_poll_), AVAHI_CLIENT_IGNORE_USER_CONFIG, client_callback, this, &error);

    // Check wether creating the client object succeeded
    if (client_ == nullptr)
    {
        LOG(ERROR).tag(LOG_TAG) << "Failed to create client: " << avahi_strerror(error) << "\n";
        avahi_simple_poll_free(simple_poll_);
        simple_poll_ = nullptr;
        return;
    }

    poll();
}


void PublishAvahi::poll()
{
    this->timer_.expires_after(POLL_INTERVAL);
    this->timer_.async_wait([this](const boost::system::error_code& ec)
    {
        if (!ec && simple_poll_ != nullptr && (avahi_simple_poll_iterate(simple_poll_, 0) == 0))
            poll();
    });
}


void PublishAvahi::reset_state()
{
    this->timer_.cancel();

    group_ = nullptr;

    if (client_ != nullptr)
        avahi_client_free(client_);
    client_ = nullptr;

    if (simple_poll_ != nullptr)
        avahi_simple_poll_free(simple_poll_);
    simple_poll_ = nullptr;
}


PublishAvahi::~PublishAvahi()
{
    reset_state();
}


void PublishAvahi::entry_group_callback(AvahiEntryGroup* g, AvahiEntryGroupState state, void* userdata)
{
    auto* publish_avahi = static_cast<PublishAvahi*>(userdata);
    assert(publish_avahi != nullptr);
    assert(g == publish_avahi->group_ || publish_avahi->group_ == nullptr);
    publish_avahi->group_ = g;

    // Called whenever the entry group state changes
    switch (state)
    {
        case AVAHI_ENTRY_GROUP_ESTABLISHED:
            // The entry group has been established successfully
            LOG(INFO).tag(LOG_TAG) << "Service '" << publish_avahi->name_.get() << "' successfully established.\n";
            break;

        case AVAHI_ENTRY_GROUP_COLLISION:
        {
            // A service name collision with a remote service happened. Let's pick a new name
            publish_avahi->name_.reset(avahi_alternative_service_name(publish_avahi->name_.get()));

            LOG(NOTICE).tag(LOG_TAG) << "Service name collision, renaming service to '" << publish_avahi->name_.get() << "'\n";

            // And recreate the services
            publish_avahi->create_services(avahi_entry_group_get_client(g));
            break;
        }

        case AVAHI_ENTRY_GROUP_FAILURE:

            LOG(ERROR).tag(LOG_TAG) << "Entry group failure: " << avahi_strerror(avahi_client_errno(avahi_entry_group_get_client(g))) << "\n";

            // Some kind of failure happened while we were registering our services
            if (publish_avahi->simple_poll_ != nullptr)
                avahi_simple_poll_quit(publish_avahi->simple_poll_);
            break;

        case AVAHI_ENTRY_GROUP_UNCOMMITED:
        case AVAHI_ENTRY_GROUP_REGISTERING:;
    }
}

void PublishAvahi::create_services(AvahiClient* c)
{
    assert(c);

    // If this is the first time we're called, let's create a new entry group if necessary
    if (group_ == nullptr)
    {
        if ((group_ = avahi_entry_group_new(c, entry_group_callback, this)) == nullptr)
        {
            LOG(ERROR).tag(LOG_TAG) << "avahi_entry_group_new() failed: " << avahi_strerror(avahi_client_errno(c)) << "\n";
            if (simple_poll_ != nullptr)
                avahi_simple_poll_quit(simple_poll_);
            return;
        }
    }

    while (avahi_entry_group_is_empty(group_) != 0)
    {
        LOG(INFO).tag(LOG_TAG) << "Adding service '" << name_.get() << "'\n";

        // We will now add two services and one subtype to the entry group
        bool collision = false;
        for (const auto& service : services_)
        {
            // NOLINTNEXTLINE
            const auto ret = avahi_entry_group_add_service(group_, AVAHI_IF_UNSPEC, AVAHI_PROTO_UNSPEC, AvahiPublishFlags(0), name_.get(), service.name_.c_str(),
                                                           nullptr, nullptr, service.port_, static_cast<char*>(nullptr));
            if (ret < 0)
            {
                if (ret == AVAHI_ERR_COLLISION)
                {
                    collision = true;
                    break;
                }

                LOG(ERROR).tag(LOG_TAG) << "Failed to add " << service.name_ << " service: " << avahi_strerror(ret) << "\n";
                if (simple_poll_ != nullptr)
                    avahi_simple_poll_quit(simple_poll_);
                return;
            }
        }

        if (collision)
        {
            // A service name collision with a local service happened. Let's pick a new name
            name_.reset(avahi_alternative_service_name(name_.get()));

            LOG(INFO).tag(LOG_TAG) << "Service name collision, renaming service to '" << name_.get() << "'\n";

            avahi_entry_group_reset(group_);
            continue;
        }

        // Add an additional (hypothetic) subtype
        /* if ((ret = avahi_entry_group_add_service_subtype(group, AVAHI_IF_UNSPEC, AVAHI_PROTO_UNSPEC, AvahiPublishFlags(0), name,
           "_printer._tcp",
           NULL, "_magic._sub._printer._tcp") < 0))
                        {
                                fprintf(stderr, "Failed to add subtype _magic._sub._printer._tcp: %s\n", avahi_strerror(ret));
                                goto fail;
                        }
        */
        // Tell the server to register the service
        const auto commit_ret = avahi_entry_group_commit(group_);
        if (commit_ret < 0)
        {
            LOG(ERROR).tag(LOG_TAG) << "Failed to commit entry group: " << avahi_strerror(commit_ret) << "\n";
            if (simple_poll_ != nullptr)
                avahi_simple_poll_quit(simple_poll_);
        }

        return;
    }
}


void PublishAvahi::client_callback(AvahiClient* c, AvahiClientState state, void* userdata)
{
    auto* publish_avahi = static_cast<PublishAvahi*>(userdata);
    assert(c);
    assert(publish_avahi != nullptr);

    // Called whenever the client or server state changes
    switch (state)
    {
        case AVAHI_CLIENT_S_RUNNING:

            // The server has startup successfully and registered its host name on the network, so it's time to create our services
            publish_avahi->create_services(c);
            break;

        case AVAHI_CLIENT_FAILURE:

            LOG(ERROR).tag(LOG_TAG) << "Client failure: " << avahi_strerror(avahi_client_errno(c)) << "\n";
            if (publish_avahi->simple_poll_ != nullptr)
                avahi_simple_poll_quit(publish_avahi->simple_poll_);
            break;

        case AVAHI_CLIENT_S_COLLISION:

            // Let's drop our registered services. When the server is back
            // in AVAHI_SERVER_RUNNING state we will register them again with the new host name.

        case AVAHI_CLIENT_S_REGISTERING:

            // The server records are now being established. This might be caused by a host name change. We need to wait
            // for our own records to register until the host name is properly esatblished.

            if (publish_avahi->group_ != nullptr)
                avahi_entry_group_reset(publish_avahi->group_);
            break;

        case AVAHI_CLIENT_CONNECTING:;
    }
}
