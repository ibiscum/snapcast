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
#include "stream_control.hpp"

// local headers
#include "common/logging.hpp"
#include "common/snap_exception.hpp"
#include "common/utils.hpp"
#include "common/utils/file_utils.hpp"

// 3rd party headers
#include <boost/asio/posix/stream_descriptor.hpp>
#include <boost/asio/read_until.hpp>
#include <boost/asio/streambuf.hpp>
#if BOOST_VERSION >= 108800
#include <boost/process/v1/child.hpp>
#include <boost/process/v1/io.hpp>
#include <boost/process/v1/start_dir.hpp>
#include <boost/process/v1/system.hpp>
#else
#include <boost/process.hpp>
#endif

// standard headers
#include <memory>
#include <stdexcept>
#include <vector>


using namespace std;

namespace streamreader
{

static constexpr auto LOG_TAG = "Script";
namespace bp = boost::process;

struct ScriptStreamControl::Impl
{
    explicit Impl(std::string script_in, std::string params_in) : script(std::move(script_in)), params(std::move(params_in))
    {
    }

    bp::child process;
    bp::pipe pipe_stdout;
    bp::pipe pipe_stderr;
    std::unique_ptr<boost::asio::posix::stream_descriptor> stream_stdout;
    std::unique_ptr<boost::asio::posix::stream_descriptor> stream_stderr;
    boost::asio::streambuf streambuf_stdout;
    boost::asio::streambuf streambuf_stderr;

    std::string script;
    std::string params;
    bp::opstream in;
    std::shared_ptr<void> lifetime{std::make_shared<int>(0)};
};


StreamControl::StreamControl(const boost::asio::any_io_executor& executor) : executor_(executor) // NOLINT
{
}

std::chrono::milliseconds StreamControl::requestTimeout() const
{
    return std::chrono::seconds(10);
}



void StreamControl::start(const std::string& stream_id, const ServerSettings& server_setttings, OnNotification&& notification_handler,
                          OnRequest&& request_handler, OnLog&& log_handler)
{
    notification_handler_ = std::move(notification_handler);
    request_handler_ = std::move(request_handler);
    log_handler_ = std::move(log_handler);

    doStart(stream_id, server_setttings);
}


void StreamControl::command(const jsonrpcpp::Request& request, OnResponse&& response_handler)
{
    // use strand to serialize commands sent from different threads
    boost::asio::post(executor_, [this, request, response_handler = std::move(response_handler)]() mutable
    {
        if (response_handler)
        {
            const auto request_id = request.id();
            auto existing = request_callbacks_.find(request_id);
            if (existing != request_callbacks_.end())
            {
                boost::system::error_code timer_ec;
                existing->second.timeout_timer.cancel(timer_ec);
                request_callbacks_.erase(existing);
            }

            auto emplace_result = request_callbacks_.try_emplace(request_id, executor_, std::move(response_handler));
            auto& pending = emplace_result.first->second;
            pending.timeout_timer.expires_after(requestTimeout());
            pending.timeout_timer.async_wait([this, request_id](const boost::system::error_code& ec)
            {
                if (ec == boost::asio::error::operation_aborted)
                    return;
                if (ec)
                {
                    LOG(ERROR).tag(LOG_TAG) << "Request timeout timer error for id: " << request_id << ", message: " << ec.message() << "\n";
                    return;
                }

                auto iter = request_callbacks_.find(request_id);
                if (iter == request_callbacks_.end())
                    return;

                auto pending = std::move(iter->second);
                request_callbacks_.erase(iter);
                LOG(WARNING).tag(LOG_TAG) << "Request timed out for id: " << request_id << "\n";
                pending.callback(jsonrpcpp::Response(request_id, jsonrpcpp::Error("Request timed out", -32000)));
            });
        }

        doCommand(request);
    });
}



void StreamControl::onReceive(const std::string& json)
{
    jsonrpcpp::entity_ptr entity(nullptr);
    try
    {
        entity = jsonrpcpp::Parser::do_parse(json);
        if (!entity)
        {
            LOG(ERROR).tag(LOG_TAG) << "Failed to parse message\n";
        }
        else if (entity->is_notification())
        {
            jsonrpcpp::notification_ptr notification = dynamic_pointer_cast<jsonrpcpp::Notification>(entity);
            notification_handler_(*notification);
        }
        else if (entity->is_request())
        {
            jsonrpcpp::request_ptr request = dynamic_pointer_cast<jsonrpcpp::Request>(entity);
            request_handler_(*request);
        }
        else if (entity->is_response())
        {
            jsonrpcpp::response_ptr response = dynamic_pointer_cast<jsonrpcpp::Response>(entity);
            LOG(INFO).tag(LOG_TAG) << "Response: " << response->to_json() << ", id: " << response->id() << "\n";
            auto iter = request_callbacks_.find(response->id());
            if (iter != request_callbacks_.end())
            {
                auto pending = std::move(iter->second);
                request_callbacks_.erase(iter);
                boost::system::error_code timer_ec;
                pending.timeout_timer.cancel(timer_ec);
                pending.callback(*response);
            }
            else
            {
                LOG(WARNING).tag(LOG_TAG) << "No request found for response with id: " << response->id() << "\n";
            }
        }
        else
        {
            LOG(WARNING).tag(LOG_TAG) << "Not handling message: " << json << "\n";
        }
    }
    catch (const jsonrpcpp::ParseErrorException& e)
    {
        LOG(ERROR).tag(LOG_TAG) << "Failed to parse message: " << e.what() << "\n";
    }
    catch (const std::exception& e)
    {
        LOG(ERROR).tag(LOG_TAG) << "Failed to parse message: " << e.what() << "\n";
    }
}


void StreamControl::onLog(std::string message)
{
    log_handler_(std::move(message));
}



ScriptStreamControl::ScriptStreamControl(const boost::asio::any_io_executor& executor, const std::filesystem::path& plugin_dir, std::string script,
                                         std::string params)
    : StreamControl(executor), impl_(std::make_unique<Impl>(std::move(script), std::move(params)))
{
    namespace fs = utils::file;
    if (!fs::exists(impl_->script))
    {
        if (fs::exists(plugin_dir / impl_->script))
            impl_->script = plugin_dir / impl_->script;
        else
            throw SnapException("Control script not found: \"" + impl_->script + "\"");
    }
}


ScriptStreamControl::~ScriptStreamControl()
{
    impl_->lifetime.reset();

    boost::system::error_code ec;
    if (impl_->stream_stdout)
    {
        impl_->stream_stdout->cancel(ec);
        ec.clear();
        impl_->stream_stdout->close(ec);
        impl_->stream_stdout.reset();
    }

    if (impl_->stream_stderr)
    {
        impl_->stream_stderr->cancel(ec);
        ec.clear();
        impl_->stream_stderr->close(ec);
        impl_->stream_stderr.reset();
    }

    if (impl_->process.running())
        impl_->process.terminate();
}



void ScriptStreamControl::doStart(const std::string& stream_id, const ServerSettings& server_setttings)
{
    impl_->pipe_stderr = bp::pipe();
    impl_->pipe_stdout = bp::pipe();
    std::vector<std::string> args;
    try
    {
        args = splitCommandArgs(impl_->params);
    }
    catch (const std::invalid_argument& e)
    {
        throw SnapException(std::string("Invalid control script parameters: ") + e.what());
    }

    args.push_back("--stream=" + stream_id);
    if (server_setttings.http.enabled)
    {
        args.push_back("--snapcast-port=" + std::to_string(server_setttings.http.port));
        args.push_back("--snapcast-host=" + server_setttings.http.host);
    }
    LOG(DEBUG).tag(LOG_TAG) << "Starting control script: '" << impl_->script << "', args count: " << args.size() << "\n";
    try
    {
        impl_->process = bp::child(impl_->script, bp::args(args), bp::std_out > impl_->pipe_stdout, bp::std_err > impl_->pipe_stderr,
                                   bp::std_in < impl_->in, bp::on_exit = [](int exit, const std::error_code& ec_in)
        {
            auto severity = snapcast::logging::Severity::debug;
            if (exit != 0)
                severity = snapcast::logging::Severity::error;
            LOG(severity).tag(LOG_TAG) << "Exit code: " << exit << ", message: " << ec_in.message() << "\n";
        });
    }
    catch (const std::exception& e)
    {
        throw SnapException("Failed to start control script: '" + impl_->script + "', exception: " + e.what());
    }

    impl_->stream_stdout = make_unique<boost::asio::posix::stream_descriptor>(executor_, impl_->pipe_stdout.native_source());
    impl_->stream_stderr = make_unique<boost::asio::posix::stream_descriptor>(executor_, impl_->pipe_stderr.native_source());
    stdoutReadLine();
    stderrReadLine();
}


void ScriptStreamControl::doCommand(const jsonrpcpp::Request& request)
{
    std::string msg = request.to_json().dump() + "\n";
    LOG(INFO).tag(LOG_TAG) << "Sending request: " << msg;
    try
    {
        impl_->in.write(msg.data(), msg.size());
        impl_->in.flush();
    }
    catch (const std::exception& e)
    {
        LOG(ERROR).tag(LOG_TAG) << "Failed to write request to script stdin: " << e.what() << "\n";
    }
}


void ScriptStreamControl::stderrReadLine()
{
    static constexpr char delimiter = '\n';
    auto lifetime = std::weak_ptr<void>(impl_->lifetime);
    boost::asio::async_read_until(*impl_->stream_stderr, impl_->streambuf_stderr, delimiter,
                                  [this, lifetime](const boost::system::error_code& ec, std::size_t bytes_transferred)
    {
        if (lifetime.expired())
            return;

        if (ec)
        {
            if (ec == boost::asio::error::operation_aborted)
                return;
            LOG(ERROR).tag(LOG_TAG) << "Error while reading from stderr: " << ec.message() << "\n";
            return;
        }

        // Extract up to the first delimiter.
        const auto begin = buffers_begin(impl_->streambuf_stderr.data());
        std::string line{begin, begin + bytes_transferred - 1};
        onLog(std::move(line));

        impl_->streambuf_stderr.consume(bytes_transferred);
        stderrReadLine();
    });
}


void ScriptStreamControl::stdoutReadLine()
{
    static constexpr char delimiter = '\n';
    auto lifetime = std::weak_ptr<void>(impl_->lifetime);
    boost::asio::async_read_until(*impl_->stream_stdout, impl_->streambuf_stdout, delimiter,
                                  [this, lifetime](const boost::system::error_code& ec, std::size_t bytes_transferred)
    {
        if (lifetime.expired())
            return;

        if (ec)
        {
            if (ec == boost::asio::error::operation_aborted)
                return;
            LOG(ERROR).tag(LOG_TAG) << "Error while reading from stdout: " << ec.message() << "\n";
            return;
        }

        // Extract up to the first delimiter.
        const auto begin = buffers_begin(impl_->streambuf_stdout.data());
        std::string line{begin, begin + bytes_transferred - 1};
        onReceive(line);

        impl_->streambuf_stdout.consume(bytes_transferred);
        stdoutReadLine();
    });
}


} // namespace streamreader
