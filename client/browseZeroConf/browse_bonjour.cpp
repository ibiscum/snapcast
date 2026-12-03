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
#include "browse_bonjour.hpp"

// local headers
#include "common/logging.hpp"
#include "common/snap_exception.hpp"

// 3rd party headers
#include <dns_sd.h>

// standard headers
#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <deque>
#include <iostream>
#ifdef WINDOWS
#include <WinSock2.h>
#include <Ws2tcpip.h>
#else
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif


using namespace std;

static constexpr auto LOG_TAG = "Bonjour";

/// Deleter for DNSServiceRef handles allocated for unique_ptr ownership.
struct DNSServiceRefDeleter
{
    /// Releases and deletes a DNSServiceRef pointer wrapper.
    /// @param ref pointer to DNSServiceRef storage
    void operator()(DNSServiceRef* ref)
    {
        DNSServiceRefDeallocate(*ref);
        delete ref;
    }
};

using DNSServiceHandle = std::unique_ptr<DNSServiceRef, DNSServiceRefDeleter>;

/// @return @p error as string
string BonjourGetError(DNSServiceErrorType error)
{
    switch (error)
    {
        case kDNSServiceErr_NoError:
            return "NoError";

        default:
        case kDNSServiceErr_Unknown:
            return "Unknown";

        case kDNSServiceErr_NoSuchName:
            return "NoSuchName";

        case kDNSServiceErr_NoMemory:
            return "NoMemory";

        case kDNSServiceErr_BadParam:
            return "BadParam";

        case kDNSServiceErr_BadReference:
            return "BadReference";

        case kDNSServiceErr_BadState:
            return "BadState";

        case kDNSServiceErr_BadFlags:
            return "BadFlags";

        case kDNSServiceErr_Unsupported:
            return "Unsupported";

        case kDNSServiceErr_NotInitialized:
            return "NotInitialized";

        case kDNSServiceErr_AlreadyRegistered:
            return "AlreadyRegistered";

        case kDNSServiceErr_NameConflict:
            return "NameConflict";

        case kDNSServiceErr_Invalid:
            return "Invalid";

        case kDNSServiceErr_Firewall:
            return "Firewall";

        case kDNSServiceErr_Incompatible:
            return "Incompatible";

        case kDNSServiceErr_BadInterfaceIndex:
            return "BadInterfaceIndex";

        case kDNSServiceErr_Refused:
            return "Refused";

        case kDNSServiceErr_NoSuchRecord:
            return "NoSuchRecord";

        case kDNSServiceErr_NoAuth:
            return "NoAuth";

        case kDNSServiceErr_NoSuchKey:
            return "NoSuchKey";

        case kDNSServiceErr_NATTraversal:
            return "NATTraversal";

        case kDNSServiceErr_DoubleNAT:
            return "DoubleNAT";

        case kDNSServiceErr_BadTime:
            return "BadTime";

        case -65560: // kDNSServiceErr_BadSig (not available in all DNS-SD headers)
            return "BadSig";

        case -65561: // kDNSServiceErr_BadKey (not available in all DNS-SD headers)
            return "BadKey";

        case -65562: // kDNSServiceErr_Transient (not available in all DNS-SD headers)
            return "Transient";

        case -65563: // kDNSServiceErr_ServiceNotRunning (not available in all DNS-SD headers)
            return "ServiceNotRunning";

        case -65564: // kDNSServiceErr_NATPortMappingUnsupported (not available in all DNS-SD headers)
            return "NATPortMappingUnsupported";

        case -65565: // kDNSServiceErr_NATPortMappingDisabled (not available in all DNS-SD headers)
            return "NATPortMappingDisabled";

        case -65567: // kDNSServiceErr_NoRouter (not available in all DNS-SD headers)
            return "NoRouter";

        case -65568: // kDNSServiceErr_PollingMode (not available in all DNS-SD headers)
            return "PollingMode";

        case -65569: // kDNSServiceErr_Timeout (not available in all DNS-SD headers)
            return "Timeout";
    }
}

/// mDNS reply
struct mDNSReply
{
    string name;    ///< name
    string regtype; ///< reg type
    string domain;  ///< domain
};

/// mDNS resolve
struct mDNSResolve
{
    string fullName; ///< full name
    uint16_t port;   ///< port
};

#define CHECKED(err)                                                                                                                                           \
    if ((err) != kDNSServiceErr_NoError)                                                                                                                       \
        throw SnapException(BonjourGetError(err) + ":" + to_string(__LINE__));

/// run service @p service
bool runService(const DNSServiceHandle& service, int timeoutMs)
{
    if (!*service)
        return true;

    auto socket = DNSServiceRefSockFD(*service);
    if (socket < 0)
        throw SnapException("DNSServiceRefSockFD failed: " + to_string(__LINE__));

    const auto hasDeadline = timeoutMs >= 0;
    const auto deadline = chrono::steady_clock::now() + chrono::milliseconds(max(timeoutMs, 0));

    while (true)
    {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(socket, &set);

        timeval timeout{};
        timeout.tv_sec = 0;
        timeout.tv_usec = 500000;

        if (hasDeadline)
        {
            const auto now = chrono::steady_clock::now();
            if (now >= deadline)
                return false;
            const auto remaining = chrono::duration_cast<chrono::microseconds>(deadline - now).count();
            const auto waitUs = min<int64_t>(remaining, 500000);
            timeout.tv_sec = static_cast<long>(waitUs / 1000000);
            timeout.tv_usec = static_cast<long>(waitUs % 1000000);
        }

        const auto ready = select(socket + 1, &set, NULL, NULL, &timeout);
        if (ready < 0)
            throw SnapException("select failed: " + to_string(__LINE__));
        if (ready == 0)
            return true;

        CHECKED(DNSServiceProcessResult(*service));
    }
}

bool BrowseBonjour::browse(const string& serviceName, mDNSResult& result, int timeout)
{
    result.valid = false;
    if (timeout <= 0)
        return false;

    const auto deadline = chrono::steady_clock::now() + chrono::milliseconds(timeout);
    const auto getRemainingTimeout = [&]() -> int
    {
        const auto now = chrono::steady_clock::now();
        if (now >= deadline)
            return 0;
        return static_cast<int>(chrono::duration_cast<chrono::milliseconds>(deadline - now).count());
    };

    // Discover
    deque<mDNSReply> replyCollection;
    {
        DNSServiceHandle service(new DNSServiceRef(NULL));
        CHECKED(DNSServiceBrowse(service.get(), 0, 0, serviceName.c_str(), "local.",
                                 [](DNSServiceRef /*service*/, DNSServiceFlags /*flags*/, uint32_t /*interfaceIndex*/, DNSServiceErrorType errorCode,
                                    const char* serviceName, const char* regtype, const char* replyDomain, void* context)
        {
            auto replyCollection = static_cast<deque<mDNSReply>*>(context);

            CHECKED(errorCode);
            replyCollection->push_back(mDNSReply{string(serviceName), string(regtype), string(replyDomain)});
        },
                                 &replyCollection));

        if (!runService(service, getRemainingTimeout()))
            return false;
    }

    // Resolve
    deque<mDNSResolve> resolveCollection;
    {
        DNSServiceHandle service(new DNSServiceRef(NULL));
        for (auto& reply : replyCollection)
            CHECKED(DNSServiceResolve(service.get(), 0, 0, reply.name.c_str(), reply.regtype.c_str(), reply.domain.c_str(),
                                      [](DNSServiceRef /*service*/, DNSServiceFlags /*flags*/, uint32_t /*interfaceIndex*/, DNSServiceErrorType errorCode,
                                         const char* /*fullName*/, const char* hosttarget, uint16_t port, uint16_t /*txtLen*/,
                                         const unsigned char* /*txtRecord*/, void* context)
            {
                auto resultCollection = static_cast<deque<mDNSResolve>*>(context);

                CHECKED(errorCode);
                resultCollection->push_back(mDNSResolve{string(hosttarget), ntohs(port)});
            },
                                      &resolveCollection));

        if (!runService(service, getRemainingTimeout()))
            return false;
    }

    // DNS/mDNS Resolve
    deque<mDNSResult> resultCollection;
    {
        constexpr array<uint16_t, 2> kRecordTypes{kDNSServiceType_A, kDNSServiceType_AAAA};
        for (auto& resolve : resolveCollection)
        {
            for (const auto rrtype : kRecordTypes)
            {
                DNSServiceHandle service(new DNSServiceRef(NULL));
                mDNSResult resolvedResult{};
                resolvedResult.port = resolve.port;
                CHECKED(DNSServiceQueryRecord(service.get(), 0, 0, resolve.fullName.c_str(), rrtype, kDNSServiceClass_IN,
                                              [](DNSServiceRef /*service*/, DNSServiceFlags /*flags*/, uint32_t interfaceIndex, DNSServiceErrorType errorCode,
                                                 const char* hostname, uint16_t rrtype, uint16_t rrclass, uint16_t rdlen, const void* rdata,
                                                 uint32_t /*ttl*/, void* context)
                {
                    if (errorCode != kDNSServiceErr_NoError || !hostname || !rdata || rrclass != kDNSServiceClass_IN)
                        return;

                    auto result = static_cast<mDNSResult*>(context);
                    result->host = string(hostname);
                    result->iface_idx = static_cast<int>(interfaceIndex);

                    char hostIP[NI_MAXHOST];
                    char hostService[NI_MAXSERV];
                    if (rrtype == kDNSServiceType_A && rdlen == sizeof(in_addr))
                    {
                        sockaddr_in address{};
                        address.sin_family = AF_INET;
                        std::memcpy(&address.sin_addr, rdata, sizeof(address.sin_addr));
                        if (getnameinfo(reinterpret_cast<const sockaddr*>(&address), sizeof(address), hostIP, sizeof(hostIP), hostService,
                                        sizeof(hostService), NI_NUMERICHOST | NI_NUMERICSERV) != 0)
                            return;
                        result->ip_version = IPVersion::IPv4;
                    }
                    else if (rrtype == kDNSServiceType_AAAA && rdlen == sizeof(in6_addr))
                    {
                        sockaddr_in6 address{};
                        address.sin6_family = AF_INET6;
                        std::memcpy(&address.sin6_addr, rdata, sizeof(address.sin6_addr));
                        if (getnameinfo(reinterpret_cast<const sockaddr*>(&address), sizeof(address), hostIP, sizeof(hostIP), hostService,
                                        sizeof(hostService), NI_NUMERICHOST | NI_NUMERICSERV) != 0)
                            return;
                        result->ip_version = IPVersion::IPv6;
                    }
                    else
                        return;

                    result->ip = string(hostIP);
                    result->valid = true;
                },
                                              &resolvedResult));
                if (!runService(service, getRemainingTimeout()))
                    return false;
                if (resolvedResult.valid)
                    resultCollection.push_back(resolvedResult);
            }
        }
    }

    if (resultCollection.empty())
        return false;

    if (resultCollection.size() > 1)
        LOG(NOTICE).tag(LOG_TAG) << "Multiple servers found.  Using first" << "\n";

    result = resultCollection.front();

    return true;
}

#undef CHECKED
