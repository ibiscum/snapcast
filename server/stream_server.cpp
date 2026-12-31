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
#include "stream_server.hpp"

// local headers
#include "common/logging.hpp"
#include "config.hpp"
#include "stream_session_tcp.hpp"

// 3rd party headers

// standard headers
#include <iostream>
#include <unordered_set>

using namespace std;
using namespace streamreader;

using json = nlohmann::json;

static constexpr auto LOG_TAG = "StreamServer";

StreamServer::StreamServer(boost::asio::io_context& io_context, ServerSettings serverSettings, StreamMessageReceiver* messageReceiver)
    : io_context_(io_context), settings_(std::move(serverSettings)), messageReceiver_(messageReceiver)
{
}


StreamServer::~StreamServer() = default;


void StreamServer::cleanup()
{
    auto new_end = std::remove_if(sessions_.begin(), sessions_.end(), [](const std::weak_ptr<StreamSession>& session) { return session.expired(); });
    auto count = distance(new_end, sessions_.end());
    if (count > 0)
    {
        LOG(INFO).tag(LOG_TAG) << "Removing " << count << " inactive session(s), active sessions: " << sessions_.size() - count << "\n";
        sessions_.erase(new_end, sessions_.end());
    }
}


void StreamServer::addSession(const std::shared_ptr<StreamSession>& session)
{
    session->setMessageReceiver(this);
    session->setBufferMs(settings_.stream.bufferMs);
    session->start();

    std::lock_guard<std::mutex> mlock(sessionsMutex_);
    sessions_.emplace_back(session);
    constexpr size_t kSessionCleanupInterval = 32;
    if ((sessions_.size() % kSessionCleanupInterval) == 0)
        cleanup();
}


void StreamServer::onChunkEncoded(const PcmStream* pcmStream, bool isDefaultStream, const std::shared_ptr<msg::PcmChunk>& chunk, double /*duration*/)
{
    // LOG(TRACE).tag(LOG_TAG) << "onChunkRead (" << pcmStream->getName() << "): " << duration << "ms\n";
    shared_const_buffer buffer(*chunk);

    // make a copy of the sessions to avoid that a session get's deleted
    std::vector<std::shared_ptr<StreamSession>> sessions;
    {
        std::lock_guard<std::mutex> mlock(sessionsMutex_);
        for (const auto& session : sessions_)
            if (auto s = session.lock())
                sessions.push_back(s);
    }

    if (!settings_.stream.sendAudioToMutedClients)
    {
        std::unordered_set<std::string> muted_clients;
        {
            std::lock_guard<std::mutex> lock(Config::instance().getMutex());
            muted_clients.reserve(sessions.size());
            for (const auto& candidate : sessions)
            {
                GroupPtr group = Config::instance().getGroupFromClient(candidate->clientId);
                if (!group)
                    continue;
                if (group->muted)
                {
                    muted_clients.insert(candidate->clientId);
                    continue;
                }
                ClientInfoPtr client = group->getClient(candidate->clientId);
                if (client && client->config.volume.muted)
                    muted_clients.insert(candidate->clientId);
            }
        }

        for (const auto& session : sessions)
        {
            if (muted_clients.find(session->clientId) != muted_clients.end())
                continue;
            if (!session->pcmStream() && isDefaultStream)
                session->send(buffer);
            else if (session->pcmStream().get() == pcmStream)
                session->send(buffer);
        }
        return;
    }

    for (const auto& session : sessions)
    {
        if (!session->pcmStream() && isDefaultStream) //->getName() == "default")
            session->send(buffer);
        else if (session->pcmStream().get() == pcmStream)
            session->send(buffer);
    }
}


void StreamServer::onMessageReceived(const std::shared_ptr<StreamSession>& streamSession, const msg::BaseMessage& baseMessage, char* buffer)
{
    try
    {
        if (messageReceiver_ != nullptr)
            messageReceiver_->onMessageReceived(streamSession, baseMessage, buffer);
    }
    catch (const std::exception& e)
    {
        LOG(ERROR).tag(LOG_TAG) << "Server::onMessageReceived exception: " << e.what() << ", message type: " << baseMessage.type << "\n";
        if (auto session = getStreamSession(streamSession.get()))
            session->stop();
        else
            streamSession->stop();
    }
}


void StreamServer::onDisconnect(StreamSession* streamSession)
{
    session_ptr session;
    {
        std::lock_guard<std::mutex> mlock(sessionsMutex_);
        session = findSessionByPtrNoLock(streamSession);

        if (session == nullptr)
            return;

        LOG(INFO).tag(LOG_TAG) << "onDisconnect: " << session->clientId << "\n";
        LOG(DEBUG).tag(LOG_TAG) << "sessions: " << sessions_.size() << "\n";
        sessions_.erase(std::remove_if(sessions_.begin(), sessions_.end(),
                                       [streamSession](const std::weak_ptr<StreamSession>& session)
        {
            auto s = session.lock();
            return s.get() == streamSession;
        }),
                        sessions_.end());
        LOG(DEBUG).tag(LOG_TAG) << "sessions: " << sessions_.size() << "\n";
        cleanup();
    }

    if (messageReceiver_ != nullptr)
        messageReceiver_->onDisconnect(streamSession);
}


session_ptr StreamServer::getStreamSession(const StreamSession* streamSession) const
{
    std::lock_guard<std::mutex> mlock(sessionsMutex_);
    return findSessionByPtrNoLock(streamSession);
}


session_ptr StreamServer::findSessionByPtrNoLock(const StreamSession* streamSession) const
{

    for (const auto& session : sessions_)
    {
        if (auto s = session.lock())
            if (s.get() == streamSession)
                return s;
    }
    return nullptr;
}


session_ptr StreamServer::getStreamSession(const std::string& clientId) const
{
    //	LOG(INFO).tag(LOG_TAG) << "getStreamSession: " << mac << "\n";
    std::lock_guard<std::mutex> mlock(sessionsMutex_);
    return findSessionByClientIdNoLock(clientId);
}


session_ptr StreamServer::findSessionByClientIdNoLock(const std::string& clientId) const
{
    for (const auto& session : sessions_)
    {
        if (auto s = session.lock())
            if (s->clientId == clientId)
                return s;
    }
    return nullptr;
}


void StreamServer::startAccept(tcp::acceptor& acceptor)
{
    acceptor.async_accept([this, &acceptor](const boost::system::error_code& ec, tcp::socket socket)
    {
        if (!ec)
        {
            handleAccept(std::move(socket));
            startAccept(acceptor);
        }
        else if (ec != boost::asio::error::operation_aborted)
        {
            LOG(ERROR).tag(LOG_TAG) << "Error while accepting socket connection: " << ec.message() << "\n";
            startAccept(acceptor);
        }
    });
}


void StreamServer::handleAccept(tcp::socket socket)
{
    try
    {
        struct timeval tv;
        tv.tv_sec = 5;
        tv.tv_usec = 0;
        setsockopt(socket.native_handle(), SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(socket.native_handle(), SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

        /// experimental: turn on tcp::no_delay
        socket.set_option(tcp::no_delay(true));

        LOG(NOTICE).tag(LOG_TAG) << "StreamServer::NewConnection: " << socket.remote_endpoint().address().to_string() << "\n";
        shared_ptr<StreamSession> session = make_shared<StreamSessionTcp>(this, settings_, std::move(socket));
        addSession(session);
    }
    catch (const std::exception& e)
    {
        LOG(ERROR).tag(LOG_TAG) << "Exception in StreamServer::handleAccept: " << e.what() << "\n";
    }
}


void StreamServer::start()
{
    if (settings_.tcp_stream.enabled)
    {
        for (const auto& address : settings_.tcp_stream.bind_to_address)
        {
            try
            {
                LOG(INFO).tag(LOG_TAG) << "Creating TCP stream acceptor for address: " << address << ", port: " << settings_.tcp_stream.port << "\n";
                acceptor_.emplace_back(make_unique<tcp::acceptor>(boost::asio::make_strand(io_context_.get_executor()),
                                                                  tcp::endpoint(boost::asio::ip::make_address(address), settings_.tcp_stream.port)));
            }
            catch (const boost::system::system_error& e)
            {
                LOG(ERROR).tag(LOG_TAG) << "error creating TCP stream acceptor: " << e.what() << ", code: " << e.code() << "\n";
            }
        }
    }

    for (auto& acceptor : acceptor_)
        startAccept(*acceptor);
}


void StreamServer::stop()
{
    for (auto& acceptor : acceptor_)
        acceptor->cancel();
    acceptor_.clear();

    std::vector<std::shared_ptr<StreamSession>> active_sessions;
    {
        std::lock_guard<std::mutex> mlock(sessionsMutex_);
        cleanup();
        active_sessions.reserve(sessions_.size());
        for (const auto& s : sessions_)
        {
            if (auto session = s.lock())
                active_sessions.emplace_back(std::move(session));
        }
    }

    for (const auto& session : active_sessions)
        session->stop();

    {
        std::lock_guard<std::mutex> mlock(sessionsMutex_);
        cleanup();
        sessions_.clear();
    }
}
