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
#include "jsonrpcpp.hpp"
#include "server_settings.hpp"

// 3rd party headers
#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/steady_timer.hpp>

// standard headers
#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>


using json = nlohmann::json;


namespace streamreader
{


/// Stream control base class
/// Controls a stream via "command" (play, pause, next, ...)
/// Provides status information (playback status, position, metadata, ...)
class StreamControl
{
public:
    /// Request handler coming from the plugin
    using OnRequest = std::function<void(const jsonrpcpp::Request& response)>;
    /// Notification handler coming from the plugin
    using OnNotification = std::function<void(const jsonrpcpp::Notification& response)>;
    /// Response handler coming from the plugin
    using OnResponse = std::function<void(const jsonrpcpp::Response& response)>;
    /// Log handler coming from the plugin
    using OnLog = std::function<void(std::string message)>;

    /// c'tor
    explicit StreamControl(const boost::asio::any_io_executor& executor);
    /// d'tor
    virtual ~StreamControl() = default;
    StreamControl(const StreamControl&) = delete;
    StreamControl& operator=(const StreamControl&) = delete;
    StreamControl(StreamControl&&) = delete;
    StreamControl& operator=(StreamControl&&) = delete;

    /// Start the stream control, calls abstract "doStart"
    void start(const std::string& stream_id, const ServerSettings& server_setttings, OnNotification&& notification_handler, OnRequest&& request_handler,
               OnLog&& log_handler);

    /// Issue a command to the stream, calls abstract "doCommand"
    void command(const jsonrpcpp::Request& request, OnResponse&& response_handler);

protected:
    /// abstract "command" interface: send a json request to the plugin
    virtual void doCommand(const jsonrpcpp::Request& request) = 0;
    /// abstract "start" interface: starts and initializes the plugin
    virtual void doStart(const std::string& stream_id, const ServerSettings& server_setttings) = 0;

    /// a @p json message has been received from the plugin
    void onReceive(const std::string& json);
    /// a @p message log request has been received from the plugin
    void onLog(std::string message);
    /// timeout for pending request callbacks
    virtual std::chrono::milliseconds requestTimeout() const;

    /// asio executor
    boost::asio::any_io_executor executor_;

private:
    struct PendingRequest
    {
        PendingRequest(const boost::asio::any_io_executor& executor, OnResponse&& cb)
            : callback(std::move(cb)), timeout_timer(executor)
        {
        }

        PendingRequest(const PendingRequest&) = delete;
        PendingRequest& operator=(const PendingRequest&) = delete;
        PendingRequest(PendingRequest&&) = default;
        PendingRequest& operator=(PendingRequest&&) = default;

        OnResponse callback;
        boost::asio::steady_timer timeout_timer;
    };

    OnRequest request_handler_;
    OnNotification notification_handler_;
    OnLog log_handler_;

    std::map<jsonrpcpp::Id, PendingRequest> request_callbacks_;
};


/// Script based stream control
/// Executes a script (e.g. Python) and communicates via stdout/stdin with the script
class ScriptStreamControl : public StreamControl
{
public:
    /// c'tor
    ScriptStreamControl(const boost::asio::any_io_executor& executor, const std::filesystem::path& plugin_dir, std::string script, std::string params);
    /// d'tor
    ~ScriptStreamControl() override;
    ScriptStreamControl(const ScriptStreamControl&) = delete;
    ScriptStreamControl& operator=(const ScriptStreamControl&) = delete;
    ScriptStreamControl(ScriptStreamControl&&) = delete;
    ScriptStreamControl& operator=(ScriptStreamControl&&) = delete;

private:
    struct Impl;

    /// Send a message to stdin of the process
    void doCommand(const jsonrpcpp::Request& request) override;
    void doStart(const std::string& stream_id, const ServerSettings& server_setttings) override;

    void stderrReadLine();
    void stdoutReadLine();

    std::unique_ptr<Impl> impl_;
};

} // namespace streamreader
