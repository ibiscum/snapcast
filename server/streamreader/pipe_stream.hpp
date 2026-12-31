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
#include "asio_stream.hpp"

// 3rd party headers
#include <boost/asio/posix/stream_descriptor.hpp>

// standard headers
#include <optional>


namespace streamreader
{

using boost::asio::posix::stream_descriptor;


/// Reads and decodes PCM data from a named pipe
/**
 * Reads PCM from a named pipe and passes the data to an encoder.
 * Implements EncoderListener to get the encoded data.
 * Data is passed to the PcmStream::Listener
 */
class PipeStream : public AsioStream<stream_descriptor>
{
public:
    /// ctor. Encoded PCM data is passed to the PipeListener
    PipeStream(PcmStream::Listener* pcmListener, boost::asio::io_context& ioc, const ServerSettings& server_settings, const StreamUri& uri,
               PcmStream::Source source);
    PipeStream(const PipeStream&) = delete;
    PipeStream& operator=(const PipeStream&) = delete;
    PipeStream(PipeStream&&) = delete;
    PipeStream& operator=(PipeStream&&) = delete;

protected:
    void connect() override;

private:
    /// Suppress repeated missing-FIFO error logs while reconnect retries are in progress.
    bool missing_fifo_logged_{false};
    /// Optional requested pipe buffer size in bytes.
    std::optional<int> requested_pipe_size_;
};

} // namespace streamreader
