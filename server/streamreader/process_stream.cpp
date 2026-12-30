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
#include "process_stream.hpp"

// local headers
#include "common/logging.hpp"
#include "common/snap_exception.hpp"
#include "common/utils.hpp"
#include "common/utils/file_utils.hpp"

// standard headers
#include <cerrno>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <vector>


using namespace std;

namespace streamreader
{

static constexpr auto LOG_TAG = "ProcessStream";

namespace
{

size_t parseWatchdogTimeoutSec(const std::string& value)
{
    std::size_t start = 0;
    while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start])) != 0)
        ++start;
    if (start == value.size() || value[start] == '-')
        throw SnapException("Invalid wd_timeout value: \"" + value + "\"");

    std::size_t parsedChars = 0;
    const unsigned long long timeout = std::stoull(value, &parsedChars);
    while (parsedChars < value.size() && std::isspace(static_cast<unsigned char>(value[parsedChars])) != 0)
        ++parsedChars;
    if (parsedChars != value.size() || timeout > std::numeric_limits<size_t>::max())
        throw SnapException("Invalid wd_timeout value: \"" + value + "\"");
    return static_cast<size_t>(timeout);
}

void interruptProcess(bp::child& process)
{
    if (!process.running())
        return;

    if (::kill(process.native_handle(), SIGINT) != 0)
    {
        LOG(WARNING).tag(LOG_TAG) << "Failed to send SIGINT to process: " << std::strerror(errno) << "\n";
    }
}

} // namespace


ProcessStream::ProcessStream(PcmStream::Listener* pcmListener, boost::asio::io_context& ioc, const ServerSettings& server_settings, const StreamUri& uri,
                             PcmStream::Source source)
    : AsioStream<stream_descriptor>(pcmListener, ioc, server_settings, uri, source)
{
    params_ = uri_.getQuery("params");
    wd_timeout_sec_ = parseWatchdogTimeoutSec(uri_.getQuery("wd_timeout", "0"));
    LOG(DEBUG).tag(LOG_TAG) << "Watchdog timeout: " << wd_timeout_sec_ << "\n";
    logStderr_ = (uri_.getQuery("log_stderr", "false") == "true");

    if (source == Source::rpc)
    {
        auto exe_path = utils::file::isInDirectory(uri.path, server_settings.stream.sandbox_dir);
        // check if exe is located in sandbox_dir
        if (!exe_path)
            throw SnapException("Process stream executable must be located in '" + server_settings.stream.sandbox_dir.native() + "'");
        uri_.path = exe_path->native();
    }
}


std::string ProcessStream::findExe(const std::string& filename) const
{
    /// check if filename exists
    if (utils::file::exists(filename))
        return filename;

    std::string exe = filename;
    if (exe.find('/') != string::npos)
        exe = exe.substr(exe.find_last_of('/') + 1);

    /// check with "which"
    string which = execGetOutput({"which", exe});
    if (!which.empty())
        return which;

    /// check in the same path as this binary
    std::array<char, PATH_MAX> buff;
    std::array<char, 32> szTmp;
    const int written = std::snprintf(szTmp.data(), szTmp.size(), "/proc/%d/exe", getpid());
    if (written <= 0 || static_cast<size_t>(written) >= szTmp.size())
        return "";
    ssize_t len = readlink(szTmp.data(), buff.data(), buff.size() - 1);
    if (len != -1)
    {
        buff[len] = '\0';
        auto executable_path = std::filesystem::path(buff.data());
        return (executable_path.parent_path() / exe).string();
    }

    return "";
}


void ProcessStream::initExeAndPath(const std::string& filename)
{
    path_ = "";
    exe_ = findExe(filename);
    const auto separator = exe_.find_last_of('/');
    if (separator != string::npos)
    {
        path_ = exe_.substr(0, separator + 1);
        exe_ = exe_.substr(separator + 1);
    }

    if (!utils::file::exists(path_ + exe_))
        throw SnapException("file not found: \"" + filename + "\"");
}


void ProcessStream::connect()
{
    if (!active_)
        return;
    if (!resolved_executable_)
    {
        initExeAndPath(uri_.path);
        resolved_executable_ = true;
    }

    if (!parsed_params_)
    {
        try
        {
            args_ = splitCommandArgs(params_);
            parsed_params_ = true;
        }
        catch (const std::invalid_argument& e)
        {
            throw SnapException(std::string("Invalid process parameters: ") + e.what());
        }
    }

    LOG(DEBUG).tag(LOG_TAG) << "Launching: '" << path_ + exe_ << "', with params: '" << params_ << "', in path: '" << path_ << "'\n";

    pipe_stdout_ = bp::pipe();
    // could use bp::async_pipe, but this is broken in boost 1.72:
    // https://github.com/boostorg/process/issues/116
    pipe_stderr_ = bp::pipe();
    // stdout pipe should not block
    int flags = fcntl(pipe_stdout_.native_source(), F_GETFL, 0);
    if (flags == -1)
        throw SnapException(std::string("Failed to read process stdout pipe flags: ") + std::strerror(errno));
    if (fcntl(pipe_stdout_.native_source(), F_SETFL, flags | O_NONBLOCK) == -1)
        throw SnapException(std::string("Failed to set process stdout pipe non-blocking: ") + std::strerror(errno));

    process_ = bp::child(path_ + exe_, bp::args(args_), bp::std_out > pipe_stdout_, bp::std_err > pipe_stderr_, bp::start_dir = path_);
    stream_ = make_unique<stream_descriptor>(strand_, pipe_stdout_.native_source());
    stream_stderr_ = make_unique<stream_descriptor>(strand_, pipe_stderr_.native_source());
    on_connect();
    if (wd_timeout_sec_ > 0)
    {
        watchdog_ = make_unique<Watchdog>(strand_);
        watchdog_->start(std::chrono::seconds(wd_timeout_sec_), [this](std::chrono::milliseconds ms) { onTimeout(ms); });
    }
    else
    {
        watchdog_ = nullptr;
    }
    stderrReadLine();
}


void ProcessStream::disconnect()
{
    if (watchdog_)
    {
        watchdog_->stop();
        watchdog_.reset();
    }

    if (stream_stderr_ && stream_stderr_->is_open())
    {
        boost::system::error_code ec;
        stream_stderr_->close(ec);
    }

    interruptProcess(process_);
    AsioStream<stream_descriptor>::disconnect();
}


void ProcessStream::onStderrMsg(const std::string& line)
{
    if (logStderr_)
    {
        LOG(INFO).tag(LOG_TAG) << "(" << getName() << ") " << line << "\n";
    }
}


void ProcessStream::stderrReadLine()
{
    static constexpr char delimiter = '\n';
    boost::asio::async_read_until(*stream_stderr_, streambuf_stderr_, delimiter,
                                  [this, self = shared_from_this()](const boost::system::error_code& ec, std::size_t bytes_transferred)
    {
        if (ec)
        {
            if (ec == boost::asio::error::operation_aborted || !active_)
                return;
            LOG(ERROR).tag(LOG_TAG) << "Error while reading from stderr: " << ec.message() << "\n";
            return;
        }

        if (!active_)
            return;

        if (watchdog_)
            watchdog_->trigger();

        // Extract up to the first delimiter.
        const auto begin = buffers_begin(streambuf_stderr_.data());
        std::string line{begin, begin + bytes_transferred - 1};
        if (!line.empty())
        {
            if (line.back() == '\r')
                line.resize(line.size() - 1);
            onStderrMsg(line);
        }
        streambuf_stderr_.consume(bytes_transferred);
        stderrReadLine();
    });
}


void ProcessStream::onTimeout(std::chrono::milliseconds ms)
{
    LOG(ERROR).tag(LOG_TAG) << "Watchdog timeout: " << ms.count() / 1000 << "s\n";
    interruptProcess(process_);
}

} // namespace streamreader
