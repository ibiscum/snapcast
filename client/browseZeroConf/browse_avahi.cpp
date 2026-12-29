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
#include "browse_avahi.hpp"

// local headers
#include "common/logging.hpp"
#include "common/snap_exception.hpp"

// 3rd party headers
#include <avahi-common/error.h>
#include <avahi-common/malloc.h>
#include <avahi-common/simple-watch.h>

// standard headers
#include <cassert>
#include <iostream>

static constexpr auto LOG_TAG = "Avahi";


BrowseAvahi::~BrowseAvahi()
{
    cleanUp();
}


void BrowseAvahi::cleanUp()
{
    if (sb_ != nullptr)
        avahi_service_browser_free(sb_);
    sb_ = nullptr;

    if (client_ != nullptr)
        avahi_client_free(client_);
    client_ = nullptr;

    if (simple_poll_ != nullptr)
        avahi_simple_poll_free(simple_poll_);
    simple_poll_ = nullptr;
}


void BrowseAvahi::resolve_callback(AvahiServiceResolver* r, AvahiIfIndex interface, AvahiProtocol protocol,
                                   AvahiResolverEvent event, const char* name, const char* type, const char* domain, const char* host_name,
                                   const AvahiAddress* address, uint16_t port, AvahiStringList* txt, AvahiLookupResultFlags flags,
                                   AVAHI_GCC_UNUSED void* userdata)
{
    auto* browseAvahi = static_cast<BrowseAvahi*>(userdata);
    assert(r);

    /* Called whenever a service has been resolved successfully or timed out */

    switch (event)
    {
        case AVAHI_RESOLVER_FAILURE:
            LOG(ERROR).tag(LOG_TAG) << "(Resolver) Failed to resolve service '" << name << "' of type '" << type << "' in domain '" << domain
                                << "': " << avahi_strerror(avahi_client_errno(avahi_service_resolver_get_client(r))) << "\n";
            break;

        case AVAHI_RESOLVER_FOUND:
        {
            char a[AVAHI_ADDRESS_STR_MAX]; // NOLINT

            LOG(INFO).tag(LOG_TAG) << "Service '" << name << "' of type '" << type << "' in domain '" << domain << "':\n";

            avahi_address_snprint(a, sizeof(a), address);
            browseAvahi->result_.host = host_name;
            browseAvahi->result_.ip = a;
            browseAvahi->result_.port = port;
            // protocol seems to be unreliable (0 for IPv4 and for IPv6)
            browseAvahi->result_.ip_version = (browseAvahi->result_.ip.find(':') == std::string::npos) ? (IPVersion::IPv4) : (IPVersion::IPv6);
            browseAvahi->result_.valid = true;
            browseAvahi->result_.iface_idx = interface;

            LOG(INFO).tag(LOG_TAG) << "\t" << host_name << ":" << port << " (" << a << ")\n";
            LOG(DEBUG).tag(LOG_TAG) << "\tProto=" << static_cast<int>(protocol) << "\n";
            LOG(DEBUG).tag(LOG_TAG) << "\tis_local: " << !((flags & AVAHI_LOOKUP_RESULT_LOCAL) == 0) << "\n";
            LOG(DEBUG).tag(LOG_TAG) << "\tour_own: " << !((flags & AVAHI_LOOKUP_RESULT_OUR_OWN) == 0) << "\n";
            LOG(DEBUG).tag(LOG_TAG) << "\twide_area: " << !((flags & AVAHI_LOOKUP_RESULT_WIDE_AREA) == 0) << "\n";
            LOG(DEBUG).tag(LOG_TAG) << "\tmulticast: " << !((flags & AVAHI_LOOKUP_RESULT_MULTICAST) == 0) << "\n";
            LOG(DEBUG).tag(LOG_TAG) << "\tcached: " << !((flags & AVAHI_LOOKUP_RESULT_CACHED) == 0) << "\n";
            if (txt != nullptr)
            {
                auto* t = avahi_string_list_to_string(txt);
                LOG(DEBUG).tag(LOG_TAG) << "\tTXT=" << t << "\n";
                LOG(DEBUG).tag(LOG_TAG) << "\tcookie is " << avahi_string_list_get_service_cookie(txt) << "\n";
                avahi_free(t);
            }
            else
            {
                LOG(DEBUG).tag(LOG_TAG) << "\tTXT=(null)\n";
            }
        }
    }

    avahi_service_resolver_free(r);
}


void BrowseAvahi::browse_callback(AvahiServiceBrowser* b, AvahiIfIndex interface, AvahiProtocol protocol, AvahiBrowserEvent event, const char* name,
                                  const char* type, const char* domain, AVAHI_GCC_UNUSED AvahiLookupResultFlags flags, void* userdata)
{

    //    AvahiClient* client = (AvahiClient*)userdata;
    auto* browseAvahi = static_cast<BrowseAvahi*>(userdata);
    assert(b);

    /* Called whenever a new services becomes available on the LAN or is removed from the LAN */

    switch (event)
    {
        case AVAHI_BROWSER_FAILURE:
            LOG(ERROR).tag(LOG_TAG) << "(Browser) " << avahi_strerror(avahi_client_errno(avahi_service_browser_get_client(b))) << "\n";
            browseAvahi->browse_failed_ = true;
            if (browseAvahi->simple_poll_ != nullptr)
                avahi_simple_poll_quit(browseAvahi->simple_poll_);
            return;

        case AVAHI_BROWSER_NEW:
            LOG(INFO).tag(LOG_TAG) << "(Browser) NEW: service '" << name << "' of type '" << type << "' in domain '" << domain << "'\n";

            /* We ignore the returned resolver object. In the callback
               function we free it. If the server is terminated before
               the callback function is called the server will free
               the resolver for us. */

            // NOLINTBEGIN
            if ((avahi_service_resolver_new(browseAvahi->client_, interface, protocol, name, type, domain, AVAHI_PROTO_UNSPEC, static_cast<AvahiLookupFlags>(0),
                                            resolve_callback, userdata)) == nullptr)
                LOG(ERROR).tag(LOG_TAG) << "Failed to resolve service '" << name << "': " << avahi_strerror(avahi_client_errno(browseAvahi->client_)) << "\n";
            // NOLINTEND

            break;

        case AVAHI_BROWSER_REMOVE:
            LOG(INFO).tag(LOG_TAG) << "(Browser) REMOVE: service '" << name << "' of type '" << type << "' in domain '" << domain << "'\n";
            break;

        case AVAHI_BROWSER_ALL_FOR_NOW:
        case AVAHI_BROWSER_CACHE_EXHAUSTED:
            LOG(INFO).tag(LOG_TAG) << "(Browser) " << (event == AVAHI_BROWSER_CACHE_EXHAUSTED ? "CACHE_EXHAUSTED" : "ALL_FOR_NOW") << "\n";
            break;
    }
}


void BrowseAvahi::client_callback(AvahiClient* c, AvahiClientState state, void* userdata)
{
    auto* browseAvahi = static_cast<BrowseAvahi*>(userdata);
    assert(c);
    assert(browseAvahi);

    /* Called whenever the client or server state changes */
    if (state == AVAHI_CLIENT_FAILURE)
    {
        LOG(ERROR).tag(LOG_TAG) << "Server connection failure: " << avahi_strerror(avahi_client_errno(c)) << "\n";
        browseAvahi->browse_failed_ = true;
        if (browseAvahi->simple_poll_ != nullptr)
            avahi_simple_poll_quit(browseAvahi->simple_poll_);
    }
}


bool BrowseAvahi::browse(const std::string& serviceName, mDNSResult& result, int timeout)
{
    struct CleanupGuard
    {
        explicit CleanupGuard(BrowseAvahi* owner) : owner_(owner)
        {
        }

        ~CleanupGuard()
        {
            if (owner_ != nullptr)
                owner_->cleanUp();
        }

    private:
        BrowseAvahi* owner_;
    };

    result.valid = false;
    if (timeout <= 0)
        return false;

    CleanupGuard cleanup_guard(this);

    /* Allocate main loop object */
    if ((simple_poll_ = avahi_simple_poll_new()) == nullptr)
        throw SnapException("BrowseAvahi - Failed to create simple poll object");

    /* Allocate a new client */
    int error;
    // NOLINTBEGIN
    if ((client_ = avahi_client_new(avahi_simple_poll_get(simple_poll_), static_cast<AvahiClientFlags>(0), client_callback, this, &error)) == nullptr)
        throw SnapException("BrowseAvahi - Failed to create client: " + std::string(avahi_strerror(error)));

    /* Create the service browser */
    if ((sb_ = avahi_service_browser_new(client_, AVAHI_IF_UNSPEC, AVAHI_PROTO_UNSPEC, serviceName.c_str(), nullptr, static_cast<AvahiLookupFlags>(0),
                                         browse_callback, this)) == nullptr)
        throw SnapException("BrowseAvahi - Failed to create service browser: " + std::string(avahi_strerror(avahi_client_errno(client_))));
    // NOLINTEND

    result_.valid = false;
    browse_failed_ = false;
    while (timeout > 0)
    {
        const auto poll_timeout = (timeout < 100) ? timeout : 100;
        const auto poll_result = avahi_simple_poll_iterate(simple_poll_, poll_timeout);
        timeout -= poll_timeout;
        if (poll_result < 0 || browse_failed_)
            break;
        if (result_.valid)
        {
            result = result_;
            return true;
        }
    }

    return false;
}
