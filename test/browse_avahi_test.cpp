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

#if defined(HAS_AVAHI)

// local headers
#include "client/browseZeroConf/browse_avahi.hpp"
#include "common/snap_exception.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include "throw_expectation.hpp"

// standard headers
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>


using namespace std;

static_assert(!std::is_copy_constructible_v<BrowseAvahi>);
static_assert(!std::is_copy_assignable_v<BrowseAvahi>);
static_assert(!std::is_move_constructible_v<BrowseAvahi>);
static_assert(!std::is_move_assignable_v<BrowseAvahi>);

struct AvahiSimplePoll
{
    bool quit{false};
};

struct AvahiClient
{
    int error{0};
    AvahiClientCallback callback{nullptr};
    void* userdata{nullptr};
};

struct AvahiServiceBrowser
{
    AvahiClient* client{nullptr};
};

struct AvahiServiceResolver
{
    AvahiClient* client{nullptr};
};

namespace avahi_mock
{

enum class Scenario : uint8_t
{
    none,
    resolver_found,
    resolver_failure,
    browser_failure,
    client_failure
};

struct State
{
    Scenario scenario{Scenario::none};
    bool event_fired{false};
    bool fail_simple_poll_new{false};
    bool fail_client_new{false};
    bool fail_browser_new{false};
    int client_new_error{17};
    int poll_iterate_return{0};

    AvahiClient* client{nullptr};
    AvahiServiceBrowser* browser{nullptr};
    AvahiSimplePoll* poll{nullptr};
    AvahiClientCallback client_callback{nullptr};
    void* client_userdata{nullptr};
    AvahiServiceBrowserCallback browser_callback{nullptr};
    void* browser_userdata{nullptr};
    AvahiServiceResolverCallback resolver_callback{nullptr};
    void* resolver_userdata{nullptr};

    AvahiProtocol browser_protocol{AVAHI_PROTO_UNSPEC};
    AvahiIfIndex interface_idx{0};
    AvahiProtocol resolver_protocol{AVAHI_PROTO_INET};
    string resolved_host{"snapserver.local"};
    string resolved_ip{"127.0.0.1"};
    uint16_t resolved_port{1704};

    int iterate_calls{0};
    vector<int> iterate_timeouts{};
    int quit_calls{0};
    int client_free_calls{0};
    int browser_free_calls{0};
    int resolver_free_calls{0};
    int poll_free_calls{0};
    int string_list_to_string_calls{0};
    int service_cookie_calls{0};
};

State& state()
{
    static State s;
    return s;
}

void reset()
{
    state() = State{};
}

} // namespace avahi_mock


extern "C" {

AvahiSimplePoll* avahi_simple_poll_new(void)
{
    if (avahi_mock::state().fail_simple_poll_new)
        return nullptr;
    auto* poll = new AvahiSimplePoll();
    avahi_mock::state().poll = poll;
    return poll;
}

void avahi_simple_poll_free(AvahiSimplePoll* s)
{
    ++avahi_mock::state().poll_free_calls;
    delete s;
}

const AvahiPoll* avahi_simple_poll_get(AvahiSimplePoll* s)
{
    return reinterpret_cast<const AvahiPoll*>(s);
}

int avahi_simple_poll_iterate(AvahiSimplePoll* s, int timeout)
{
    auto& mock = avahi_mock::state();
    ++mock.iterate_calls;
    mock.iterate_timeouts.push_back(timeout);

    if (mock.poll_iterate_return < 0)
        return mock.poll_iterate_return;

    if (!mock.event_fired)
    {
        switch (mock.scenario)
        {
            case avahi_mock::Scenario::resolver_found:
            case avahi_mock::Scenario::resolver_failure:
                if (mock.browser_callback != nullptr && mock.browser != nullptr)
                    mock.browser_callback(mock.browser, mock.interface_idx, mock.resolver_protocol, AVAHI_BROWSER_NEW, "snapcast", "_snapcast._tcp",
                                          "local", static_cast<AvahiLookupResultFlags>(0), mock.browser_userdata);
                break;
            case avahi_mock::Scenario::browser_failure:
                if (mock.browser_callback != nullptr && mock.browser != nullptr)
                    mock.browser_callback(mock.browser, AVAHI_IF_UNSPEC, AVAHI_PROTO_UNSPEC, AVAHI_BROWSER_FAILURE, "snapcast", "_snapcast._tcp", "local",
                                          static_cast<AvahiLookupResultFlags>(0), mock.browser_userdata);
                break;
            case avahi_mock::Scenario::client_failure:
                if (mock.client_callback != nullptr && mock.client != nullptr)
                    mock.client_callback(mock.client, AVAHI_CLIENT_FAILURE, mock.client_userdata);
                break;
            case avahi_mock::Scenario::none:
                break;
        }
        mock.event_fired = true;
    }

    return s->quit ? 1 : 0;
}

void avahi_simple_poll_quit(AvahiSimplePoll* s)
{
    ++avahi_mock::state().quit_calls;
    if (s != nullptr)
        s->quit = true;
}

AvahiClient* avahi_client_new(const AvahiPoll*, AvahiClientFlags, AvahiClientCallback callback, void* userdata, int* error)
{
    if (avahi_mock::state().fail_client_new)
    {
        if (error != nullptr)
            *error = avahi_mock::state().client_new_error;
        return nullptr;
    }

    if (error != nullptr)
        *error = 0;

    auto* client = new AvahiClient();
    client->callback = callback;
    client->userdata = userdata;

    auto& mock = avahi_mock::state();
    mock.client = client;
    mock.client_callback = callback;
    mock.client_userdata = userdata;
    return client;
}

void avahi_client_free(AvahiClient* client)
{
    ++avahi_mock::state().client_free_calls;
    delete client;
}

int avahi_client_errno(AvahiClient*)
{
    return 0;
}

const char* avahi_strerror(int)
{
    return "mock-error";
}

AvahiServiceBrowser* avahi_service_browser_new(AvahiClient* client, AvahiIfIndex, AvahiProtocol protocol, const char*, const char*, AvahiLookupFlags,
                                               AvahiServiceBrowserCallback callback, void* userdata)
{
    if (avahi_mock::state().fail_browser_new)
        return nullptr;

    auto* browser = new AvahiServiceBrowser();
    browser->client = client;

    auto& mock = avahi_mock::state();
    mock.browser = browser;
    mock.browser_callback = callback;
    mock.browser_userdata = userdata;
    mock.browser_protocol = protocol;
    return browser;
}

AvahiClient* avahi_service_browser_get_client(AvahiServiceBrowser* b)
{
    return (b != nullptr) ? b->client : nullptr;
}

int avahi_service_browser_free(AvahiServiceBrowser* b)
{
    ++avahi_mock::state().browser_free_calls;
    delete b;
    return 0;
}

AvahiServiceResolver* avahi_service_resolver_new(AvahiClient* client, AvahiIfIndex interface, AvahiProtocol protocol, const char* name, const char* type,
                                                 const char* domain, AvahiProtocol, AvahiLookupFlags, AvahiServiceResolverCallback callback,
                                                 void* userdata)
{
    auto* resolver = new AvahiServiceResolver();
    resolver->client = client;

    auto& mock = avahi_mock::state();
    mock.resolver_callback = callback;
    mock.resolver_userdata = userdata;

    AvahiAddress address{};
    const auto event = (mock.scenario == avahi_mock::Scenario::resolver_failure) ? AVAHI_RESOLVER_FAILURE : AVAHI_RESOLVER_FOUND;
    callback(resolver, interface, protocol, event, name, type, domain, mock.resolved_host.c_str(), &address, mock.resolved_port, nullptr,
             AVAHI_LOOKUP_RESULT_CACHED, userdata);

    return resolver;
}

AvahiClient* avahi_service_resolver_get_client(AvahiServiceResolver* r)
{
    return (r != nullptr) ? r->client : nullptr;
}

int avahi_service_resolver_free(AvahiServiceResolver* r)
{
    ++avahi_mock::state().resolver_free_calls;
    delete r;
    return 0;
}

char* avahi_address_snprint(char* ret_s, size_t length, const AvahiAddress*)
{
    strncpy(ret_s, avahi_mock::state().resolved_ip.c_str(), length);
    if (length > 0)
        ret_s[length - 1] = '\0';
    return ret_s;
}

char* avahi_string_list_to_string(AvahiStringList*)
{
    ++avahi_mock::state().string_list_to_string_calls;
    constexpr char kTxt[] = "mock=1";
    auto* out = static_cast<char*>(malloc(sizeof(kTxt)));
    memcpy(out, kTxt, sizeof(kTxt));
    return out;
}

uint32_t avahi_string_list_get_service_cookie(AvahiStringList*)
{
    ++avahi_mock::state().service_cookie_calls;
    return 0;
}

void avahi_free(void* p)
{
    free(p);
}

} // extern "C"


TEST_CASE("BrowseAvahi uses AVAHI_PROTO_UNSPEC and resolves IPv6")
{
    avahi_mock::reset();
    auto& mock = avahi_mock::state();
    mock.scenario = avahi_mock::Scenario::resolver_found;
    mock.interface_idx = 7;
    mock.resolver_protocol = AVAHI_PROTO_INET6;
    mock.resolved_host = "snapserver.local";
    mock.resolved_ip = "fe80::1234";
    mock.resolved_port = 1704;

    BrowseAvahi browse;
    mDNSResult result;
    REQUIRE(browse.browse("_snapcast._tcp", result, 500));

    CHECK(mock.browser_protocol == AVAHI_PROTO_UNSPEC);
    CHECK(result.valid);
    CHECK(result.ip_version == IPVersion::IPv6);
    CHECK(result.iface_idx == 7);
    CHECK(result.host == "snapserver.local");
    CHECK(result.ip == "fe80::1234");
    CHECK(result.port == 1704);
    CHECK(mock.string_list_to_string_calls == 0);
    CHECK(mock.service_cookie_calls == 0);
    CHECK(mock.client_free_calls == 1);
    CHECK(mock.browser_free_calls == 1);
    CHECK(mock.poll_free_calls == 1);
}


TEST_CASE("BrowseAvahi stops iterating on browser failure")
{
    avahi_mock::reset();
    auto& mock = avahi_mock::state();
    mock.scenario = avahi_mock::Scenario::browser_failure;

    BrowseAvahi browse;
    mDNSResult result;
    REQUIRE_FALSE(browse.browse("_snapcast._tcp", result, 500));

    CHECK(mock.iterate_calls == 1);
    CHECK(mock.quit_calls == 1);
    CHECK(mock.client_free_calls == 1);
    CHECK(mock.browser_free_calls == 1);
    CHECK(mock.poll_free_calls == 1);
}


TEST_CASE("BrowseAvahi stops iterating on client failure")
{
    avahi_mock::reset();
    auto& mock = avahi_mock::state();
    mock.scenario = avahi_mock::Scenario::client_failure;

    BrowseAvahi browse;
    mDNSResult result;
    REQUIRE_FALSE(browse.browse("_snapcast._tcp", result, 500));

    CHECK(mock.iterate_calls == 1);
    CHECK(mock.quit_calls == 1);
    CHECK(mock.client_free_calls == 1);
    CHECK(mock.browser_free_calls == 1);
    CHECK(mock.poll_free_calls == 1);
}


TEST_CASE("BrowseAvahi throws when simple poll creation fails")
{
    avahi_mock::reset();
    auto& mock = avahi_mock::state();
    mock.fail_simple_poll_new = true;

    BrowseAvahi browse;
    mDNSResult result;
    SNAPCAST_REQUIRE_THROWS_AS(browse.browse("_snapcast._tcp", result, 500), SnapException);

    CHECK(mock.client_free_calls == 0);
    CHECK(mock.browser_free_calls == 0);
    CHECK(mock.poll_free_calls == 0);
}


TEST_CASE("BrowseAvahi throws when client creation fails and cleans up poll")
{
    avahi_mock::reset();
    auto& mock = avahi_mock::state();
    mock.fail_client_new = true;
    mock.client_new_error = 123;

    BrowseAvahi browse;
    mDNSResult result;
    SNAPCAST_REQUIRE_THROWS_AS(browse.browse("_snapcast._tcp", result, 500), SnapException);

    CHECK(mock.client_free_calls == 0);
    CHECK(mock.browser_free_calls == 0);
    CHECK(mock.poll_free_calls == 1);
}


TEST_CASE("BrowseAvahi throws when service browser creation fails and cleans up client and poll")
{
    avahi_mock::reset();
    auto& mock = avahi_mock::state();
    mock.fail_browser_new = true;

    BrowseAvahi browse;
    mDNSResult result;
    SNAPCAST_REQUIRE_THROWS_AS(browse.browse("_snapcast._tcp", result, 500), SnapException);

    CHECK(mock.client_free_calls == 1);
    CHECK(mock.browser_free_calls == 0);
    CHECK(mock.poll_free_calls == 1);
}


TEST_CASE("BrowseAvahi returns false on resolver failure without marking result valid")
{
    avahi_mock::reset();
    auto& mock = avahi_mock::state();
    mock.scenario = avahi_mock::Scenario::resolver_failure;

    BrowseAvahi browse;
    mDNSResult result;
    REQUIRE_FALSE(browse.browse("_snapcast._tcp", result, 100));

    CHECK_FALSE(result.valid);
    CHECK(mock.resolver_free_calls == 1);
}


TEST_CASE("BrowseAvahi returns false when poll iterate fails")
{
    avahi_mock::reset();
    auto& mock = avahi_mock::state();
    mock.poll_iterate_return = -1;

    BrowseAvahi browse;
    mDNSResult result;
    REQUIRE_FALSE(browse.browse("_snapcast._tcp", result, 500));

    CHECK(mock.iterate_calls == 1);
    CHECK(mock.client_free_calls == 1);
    CHECK(mock.browser_free_calls == 1);
    CHECK(mock.poll_free_calls == 1);
}


TEST_CASE("BrowseAvahi times out immediately when timeout is zero without creating Avahi resources")
{
    avahi_mock::reset();
    auto& mock = avahi_mock::state();
    mock.scenario = avahi_mock::Scenario::none;

    BrowseAvahi browse;
    mDNSResult result;
    result.valid = true;
    result.host = "stale-host";
    result.ip = "1.2.3.4";
    result.port = 1234;
    REQUIRE_FALSE(browse.browse("_snapcast._tcp", result, 0));

    CHECK_FALSE(result.valid);
    CHECK(mock.iterate_calls == 0);
    CHECK(mock.client_free_calls == 0);
    CHECK(mock.browser_free_calls == 0);
    CHECK(mock.poll_free_calls == 0);
}


TEST_CASE("BrowseAvahi resolves IPv4 and keeps iface index")
{
    avahi_mock::reset();
    auto& mock = avahi_mock::state();
    mock.scenario = avahi_mock::Scenario::resolver_found;
    mock.interface_idx = 3;
    mock.resolver_protocol = AVAHI_PROTO_INET;
    mock.resolved_host = "snapserver.local";
    mock.resolved_ip = "192.168.10.5";
    mock.resolved_port = 1704;

    BrowseAvahi browse;
    mDNSResult result;
    REQUIRE(browse.browse("_snapcast._tcp", result, 500));

    CHECK(result.valid);
    CHECK(result.ip_version == IPVersion::IPv4);
    CHECK(result.iface_idx == 3);
    CHECK(result.ip == "192.168.10.5");
    CHECK(result.port == 1704);
    CHECK(mock.resolver_free_calls == 1);
}


TEST_CASE("BrowseAvahi retries poll until timeout when no event is received")
{
    avahi_mock::reset();
    auto& mock = avahi_mock::state();
    mock.scenario = avahi_mock::Scenario::none;

    BrowseAvahi browse;
    mDNSResult result;
    REQUIRE_FALSE(browse.browse("_snapcast._tcp", result, 250));

    CHECK(mock.iterate_calls == 3);
    CHECK(mock.iterate_timeouts == vector<int>{100, 100, 50});
    CHECK(mock.client_free_calls == 1);
    CHECK(mock.browser_free_calls == 1);
    CHECK(mock.poll_free_calls == 1);
}


TEST_CASE("BrowseAvahi caps poll iteration timeout to remaining budget")
{
    avahi_mock::reset();
    auto& mock = avahi_mock::state();
    mock.scenario = avahi_mock::Scenario::none;

    BrowseAvahi browse;
    mDNSResult result;
    REQUIRE_FALSE(browse.browse("_snapcast._tcp", result, 50));

    CHECK(mock.iterate_calls == 1);
    CHECK(mock.iterate_timeouts == vector<int>{50});
}

#endif
