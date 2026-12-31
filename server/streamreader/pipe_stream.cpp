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
#include "pipe_stream.hpp"

// local headers
#include "common/logging.hpp"
#include "common/snap_exception.hpp"
#include "common/str_compat.hpp"

// standard headers
#include <cerrno>
#include <fcntl.h>
#include <memory>
#include <sys/stat.h>
#include <system_error>


using namespace std;

namespace streamreader
{

static constexpr auto LOG_TAG = "PipeStream";


PipeStream::PipeStream(PcmStream::Listener* pcmListener, boost::asio::io_context& ioc, const ServerSettings& server_settings, const StreamUri& uri,
                       PcmStream::Source source)
    : AsioStream<stream_descriptor>(pcmListener, ioc, server_settings, uri, source)
{
    string mode = uri_.getQuery("mode", "create");
    const string pipe_size = uri_.getQuery("pipe_size", "");

    LOG(DEBUG).tag(LOG_TAG) << "PipeStream mode: " << mode << "\n";
    if ((mode != "read") && (mode != "create"))
        throw SnapException(R"(create mode for fifo must be "read" or "create")");
    if (!pipe_size.empty())
    {
        const int parsed_pipe_size = cpt::stoi(pipe_size);
        if (parsed_pipe_size <= 0)
            throw SnapException("pipe_size must be greater than zero");
        requested_pipe_size_ = parsed_pipe_size;
    }

    if (mode == "create")
    {
        const int mkfifo_result = mkfifo(uri_.path.c_str(), 0666);
        const int mkfifo_errno = errno;
        if ((mkfifo_result != 0) && (mkfifo_errno != EEXIST))
            throw SnapException("failed to make fifo \"" + uri_.path + "\": " + cpt::to_string(mkfifo_errno));
    }
}


void PipeStream::connect()
{
    if (!active_)
        return;

#ifdef O_CLOEXEC
    constexpr int open_flags = O_RDONLY | O_NONBLOCK | O_CLOEXEC;
#else
    constexpr int open_flags = O_RDONLY | O_NONBLOCK;
#endif
    int fd = -1;
    while (true)
    {
        fd = open(uri_.path.c_str(), open_flags);
        if (fd >= 0)
            break;
        if (errno != EINTR)
            break;
    }
    if (fd < 0)
    {
        const auto missing_file = static_cast<int>(std::errc::no_such_file_or_directory);
        const int error_code = errno;
        if (error_code == missing_file)
        {
            if (!this->missing_fifo_logged_)
            {
                LOG(ERROR).tag(LOG_TAG) << "failed to open fifo \"" << uri_.path << "\": " << error_code << "\n";
                this->missing_fifo_logged_ = true;
            }
            wait(read_timer_, 200ms, [this, self = shared_from_this()] { connect(); });
            return;
        }
        throw SnapException("failed to open fifo \"" + uri_.path + "\": " + cpt::to_string(error_code));
    }
    this->missing_fifo_logged_ = false;

    int pipe_size = -1;
#if defined(F_SETPIPE_SZ)
    if (requested_pipe_size_.has_value())
    {
        if (fcntl(fd, F_SETPIPE_SZ, *requested_pipe_size_) < 0)
        {
            LOG(WARNING).tag(LOG_TAG) << "failed to set fifo pipe size to " << *requested_pipe_size_ << " bytes for \"" << uri_.path
                                      << "\": " << cpt::to_string(errno) << "\n";
        }
    }
#endif
#if defined(F_GETPIPE_SZ)
    pipe_size = fcntl(fd, F_GETPIPE_SZ);
#endif
    LOG(TRACE).tag(LOG_TAG) << "Stream: " << name_ << ", connect to pipe: " << uri_.path << ", fd: " << fd << ", pipe size: " << pipe_size << "\n";
    stream_ = std::make_unique<boost::asio::posix::stream_descriptor>(strand_, fd);
    on_connect();
}

} // namespace streamreader
