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

#if defined(HAS_BONJOUR)

// local headers
#include "client/browseZeroConf/browse_bonjour.hpp"
#include "common/snap_exception.hpp"
#include "server/publishZeroConf/publish_bonjour.hpp"

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include <dns_sd.h>

// standard headers
#include <arpa/inet.h>
#include <chrono>
#include <cstring>
#include <map>
#include <string>
#include <thread>
#include <type_traits>


using namespace std;

namespace bonjour_mock
{

enum class Scenario
{
    success_dual_stack,
    success_ipv6_only,
    browse_error,
    process_error,
    timeout,
    invalid_record
};

enum class ServiceKind
{
    browse,
    resolve,
    query,
    publish_register
};

struct MockService
{
    ServiceKind kind{ServiceKind::browse};
    int socket{0};
    bool processed{false};
    uint16_t query_type{0};
};

struct State
{
    Scenario scenario{Scenario::success_dual_stack};
    int next_socket{10};
    DNSServiceBrowseReply browse_callback{nullptr};
    void* browse_context{nullptr};
    DNSServiceResolveReply resolve_callback{nullptr};
    void* resolve_context{nullptr};
    DNSServiceQueryRecordReply query_callback{nullptr};
    void* query_context{nullptr};
    DNSServiceRegisterReply register_callback{nullptr};
    void* register_context{nullptr};
    int register_calls{0};
    int register_error{static_cast<int>(kDNSServiceErr_NoError)};
    string query_name{};
    int process_calls{0};
    int deallocate_calls{0};
    int query_a_calls{0};
    int query_aaaa_calls{0};
    map<int, MockService*> sockets{};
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

MockService* createService(ServiceKind kind)
{
    auto* service = new MockService();
    service->kind = kind;
    service->socket = state().next_socket++;
    state().sockets[service->socket] = service;
    return service;
}

} // namespace bonjour_mock


extern "C" {

DNSServiceErrorType DNSServiceBrowse(DNSServiceRef* sdRef, DNSServiceFlags, uint32_t, const char*, const char*, DNSServiceBrowseReply callBack, void* context)
{
    auto* service = bonjour_mock::createService(bonjour_mock::ServiceKind::browse);
    *sdRef = reinterpret_cast<DNSServiceRef>(service);
    bonjour_mock::state().browse_callback = callBack;
    bonjour_mock::state().browse_context = context;
    return kDNSServiceErr_NoError;
}

DNSServiceErrorType DNSServiceResolve(DNSServiceRef* sdRef, DNSServiceFlags, uint32_t, const char*, const char*, const char*, DNSServiceResolveReply callBack,
                                      void* context)
{
    auto* service = bonjour_mock::createService(bonjour_mock::ServiceKind::resolve);
    *sdRef = reinterpret_cast<DNSServiceRef>(service);
    bonjour_mock::state().resolve_callback = callBack;
    bonjour_mock::state().resolve_context = context;
    return kDNSServiceErr_NoError;
}

DNSServiceErrorType DNSServiceQueryRecord(DNSServiceRef* sdRef, DNSServiceFlags, uint32_t, const char* fullname, uint16_t rrtype, uint16_t,
                                          DNSServiceQueryRecordReply callBack, void* context)
{
    auto* service = bonjour_mock::createService(bonjour_mock::ServiceKind::query);
    service->query_type = rrtype;
    *sdRef = reinterpret_cast<DNSServiceRef>(service);
    bonjour_mock::state().query_callback = callBack;
    bonjour_mock::state().query_context = context;
    bonjour_mock::state().query_name = fullname ? string(fullname) : string{};
    if (rrtype == kDNSServiceType_A)
        ++bonjour_mock::state().query_a_calls;
    else if (rrtype == kDNSServiceType_AAAA)
        ++bonjour_mock::state().query_aaaa_calls;
    return kDNSServiceErr_NoError;
}

DNSServiceErrorType DNSServiceRegister(DNSServiceRef* sdRef, DNSServiceFlags, uint32_t, const char*, const char*, const char*, const char*, uint16_t, uint16_t,
                                       const void*, DNSServiceRegisterReply callBack, void* context)
{
    ++bonjour_mock::state().register_calls;
    bonjour_mock::state().register_callback = callBack;
    bonjour_mock::state().register_context = context;
    if (bonjour_mock::state().register_error != static_cast<int>(kDNSServiceErr_NoError))
        return static_cast<DNSServiceErrorType>(bonjour_mock::state().register_error);
    auto* service = bonjour_mock::createService(bonjour_mock::ServiceKind::publish_register);
    *sdRef = reinterpret_cast<DNSServiceRef>(service);
    return kDNSServiceErr_NoError;
}

int DNSServiceRefSockFD(DNSServiceRef sdRef)
{
    auto* service = reinterpret_cast<bonjour_mock::MockService*>(sdRef);
    return service ? service->socket : -1;
}

DNSServiceErrorType DNSServiceProcessResult(DNSServiceRef sdRef)
{
    auto& mock = bonjour_mock::state();
    auto* service = reinterpret_cast<bonjour_mock::MockService*>(sdRef);
    ++mock.process_calls;

    if (mock.scenario == bonjour_mock::Scenario::process_error)
        return kDNSServiceErr_BadState;

    if (!service || service->processed)
        return kDNSServiceErr_NoError;

    service->processed = true;

    switch (service->kind)
    {
        case bonjour_mock::ServiceKind::browse:
            if (mock.browse_callback != nullptr)
            {
                const auto errorCode =
                    (mock.scenario == bonjour_mock::Scenario::browse_error) ? kDNSServiceErr_BadParam : kDNSServiceErr_NoError;
                mock.browse_callback(sdRef, 0, 7, errorCode, "snapcast", "_snapcast._tcp", "local.", mock.browse_context);
            }
            break;
        case bonjour_mock::ServiceKind::resolve:
            if (mock.resolve_callback != nullptr)
                mock.resolve_callback(sdRef, 0, 7, kDNSServiceErr_NoError, "snapcast.local.", "snapserver.local.", htons(1704), 0, nullptr,
                                      mock.resolve_context);
            break;
        case bonjour_mock::ServiceKind::query:
            if (mock.query_callback != nullptr)
            {
                if (service->query_type == kDNSServiceType_A && mock.scenario != bonjour_mock::Scenario::success_ipv6_only)
                {
                    in_addr address{};
                    address.s_addr = htonl(0xC0A80114);
                    uint16_t rdlen = (mock.scenario == bonjour_mock::Scenario::invalid_record) ? 2 : sizeof(address);
                    mock.query_callback(sdRef, 0, 7, kDNSServiceErr_NoError, mock.query_name.c_str(), kDNSServiceType_A, kDNSServiceClass_IN, rdlen,
                                        &address, 60, mock.query_context);
                }
                else if (service->query_type == kDNSServiceType_AAAA)
                {
                    in6_addr address6{};
                    address6.s6_addr[0] = 0xfe;
                    address6.s6_addr[1] = 0x80;
                    address6.s6_addr[15] = 0x01;
                    mock.query_callback(sdRef, 0, 7, kDNSServiceErr_NoError, mock.query_name.c_str(), kDNSServiceType_AAAA, kDNSServiceClass_IN,
                                        sizeof(address6), &address6, 60, mock.query_context);
                }
            }
            break;
        case bonjour_mock::ServiceKind::publish_register:
            if (mock.register_callback != nullptr)
                mock.register_callback(sdRef, kDNSServiceFlagsAdd, kDNSServiceErr_NoError, "snapcast", "_snapcast._tcp", "local.",
                                       mock.register_context);
            break;
    }

    return kDNSServiceErr_NoError;
}

void DNSServiceRefDeallocate(DNSServiceRef sdRef)
{
    auto& mock = bonjour_mock::state();
    auto* service = reinterpret_cast<bonjour_mock::MockService*>(sdRef);
    if (service != nullptr)
    {
        mock.sockets.erase(service->socket);
        delete service;
        ++mock.deallocate_calls;
    }
}

int select(int nfds, fd_set*, fd_set*, fd_set*, timeval*)
{
    auto& mock = bonjour_mock::state();
    auto it = mock.sockets.find(nfds - 1);
    if (it == mock.sockets.end())
        return 0;
    auto* service = it->second;
    if (mock.scenario == bonjour_mock::Scenario::timeout && !service->processed)
        return 0;
    return service->processed ? 0 : 1;
}

int getnameinfo(const sockaddr* sa, socklen_t, char* host, socklen_t hostlen, char*, socklen_t, int)
{
    if (host == nullptr || hostlen == 0 || sa == nullptr)
        return 1;

    const string ip = (sa->sa_family == AF_INET6) ? "fe80::1" : "192.168.1.20";
    strncpy(host, ip.c_str(), hostlen);
    host[hostlen - 1] = '\0';
    return 0;
}

} // extern "C"


TEST_CASE("BrowseBonjour resolves dual stack and keeps timeout contract")
{
    bonjour_mock::reset();
    bonjour_mock::state().scenario = bonjour_mock::Scenario::success_dual_stack;

    BrowseBonjour browse;
    mDNSResult result;
    REQUIRE(browse.browse("_snapcast._tcp", result, 1000));

    CHECK(result.valid);
    CHECK(result.host == "snapserver.local.");
    CHECK(result.port == 1704);
    CHECK(result.ip == "192.168.1.20");
    CHECK(result.ip_version == IPVersion::IPv4);
    CHECK(bonjour_mock::state().query_a_calls == 1);
    CHECK(bonjour_mock::state().query_aaaa_calls == 1);
}


TEST_CASE("BrowseBonjour returns IPv6 when IPv4 record is not available")
{
    bonjour_mock::reset();
    bonjour_mock::state().scenario = bonjour_mock::Scenario::success_ipv6_only;

    BrowseBonjour browse;
    mDNSResult result;
    REQUIRE(browse.browse("_snapcast._tcp", result, 1000));

    CHECK(result.valid);
    CHECK(result.ip == "fe80::1");
    CHECK(result.ip_version == IPVersion::IPv6);
}


TEST_CASE("BrowseBonjour returns false when service processing times out")
{
    bonjour_mock::reset();
    bonjour_mock::state().scenario = bonjour_mock::Scenario::timeout;

    BrowseBonjour browse;
    mDNSResult result;
    REQUIRE_FALSE(browse.browse("_snapcast._tcp", result, 50));
}


TEST_CASE("BrowseBonjour returns false immediately when timeout is zero")
{
    bonjour_mock::reset();
    bonjour_mock::state().scenario = bonjour_mock::Scenario::success_dual_stack;

    BrowseBonjour browse;
    mDNSResult result;
    REQUIRE_FALSE(browse.browse("_snapcast._tcp", result, 0));
    CHECK_FALSE(result.valid);
    CHECK(bonjour_mock::state().process_calls == 0);
}


TEST_CASE("BrowseBonjour throws on browse callback error")
{
    bonjour_mock::reset();
    bonjour_mock::state().scenario = bonjour_mock::Scenario::browse_error;

    BrowseBonjour browse;
    mDNSResult result;
    REQUIRE_THROWS_AS(browse.browse("_snapcast._tcp", result, 1000), SnapException);
}


TEST_CASE("BrowseBonjour throws on process result error")
{
    bonjour_mock::reset();
    bonjour_mock::state().scenario = bonjour_mock::Scenario::process_error;

    BrowseBonjour browse;
    mDNSResult result;
    REQUIRE_THROWS_AS(browse.browse("_snapcast._tcp", result, 1000), SnapException);
}


TEST_CASE("BrowseBonjour filters invalid address records")
{
    bonjour_mock::reset();
    bonjour_mock::state().scenario = bonjour_mock::Scenario::invalid_record;

    BrowseBonjour browse;
    mDNSResult result;
    REQUIRE(browse.browse("_snapcast._tcp", result, 1000));

    CHECK(result.valid);
    CHECK(result.ip == "fe80::1");
    CHECK(result.ip_version == IPVersion::IPv6);
}


TEST_CASE("PublishBonjour is not copyable or movable")
{
    CHECK_FALSE(std::is_copy_constructible_v<PublishBonjour>);
    CHECK_FALSE(std::is_copy_assignable_v<PublishBonjour>);
    CHECK_FALSE(std::is_move_constructible_v<PublishBonjour>);
    CHECK_FALSE(std::is_move_assignable_v<PublishBonjour>);
}


TEST_CASE("PublishBonjour handles register failure without starting worker")
{
    bonjour_mock::reset();
    bonjour_mock::state().register_error = static_cast<int>(kDNSServiceErr_BadParam);

    boost::asio::io_context ioc;
    {
        PublishBonjour publisher("snapcast", ioc);
        publisher.publish({mDNSService("_snapcast._tcp", 1704)});
    }

    CHECK(bonjour_mock::state().register_calls == 1);
    CHECK(bonjour_mock::state().process_calls == 0);
    CHECK(bonjour_mock::state().deallocate_calls == 0);
}


TEST_CASE("PublishBonjour registers and processes service")
{
    bonjour_mock::reset();

    boost::asio::io_context ioc;
    {
        PublishBonjour publisher("snapcast", ioc);
        publisher.publish({mDNSService("_snapcast._tcp", 1704)});
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }

    CHECK(bonjour_mock::state().register_calls == 1);
    CHECK(bonjour_mock::state().process_calls >= 1);
    CHECK(bonjour_mock::state().deallocate_calls == 1);
}

#endif
