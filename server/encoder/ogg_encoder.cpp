/***
    This file is part of snapcast
    Copyright (C) 2014-2025  Johannes Pohl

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
#include "ogg_encoder.hpp"

// local headers
#include "common/logging.hpp"
#include "common/snap_exception.hpp"
#include "common/str_compat.hpp"
#include "common/utils/string_utils.hpp"

// standard headers
#include <cstring>
#include <iostream>
#include <limits>
#include <memory>
#include <random>
#include <stdexcept>


using namespace std;

namespace encoder
{

static constexpr auto LOG_TAG = "OggEnc";


OggEncoder::OggEncoder(std::string codecOptions) : Encoder(std::move(codecOptions))
{
}


OggEncoder::~OggEncoder()
{
    if (streamInitialized_)
        ogg_stream_clear(&os_);
    if (blockInitialized_)
        vorbis_block_clear(&vb_);
    if (dspInitialized_)
        vorbis_dsp_clear(&vd_);
    if (commentInitialized_)
        vorbis_comment_clear(&vc_);
    if (infoInitialized_)
        vorbis_info_clear(&vi_);
}


std::string OggEncoder::getAvailableOptions() const
{
    return "VBR:[-0.1 - 1.0]";
}


std::string OggEncoder::getDefaultOptions() const
{
    return "VBR:0.9";
}


std::string OggEncoder::name() const
{
    return "ogg";
}


void OggEncoder::encode(const msg::PcmChunk& chunk)
{
    double res = 0;
    // LOG(TRACE).tag(LOG_TAG) << "payload: " << chunk->payloadSize << "\tframes: " << chunk->getFrameCount() << "\tduration: " <<
    // chunk->duration<chronos::msec>().count()
    // << "\n";
    int frames = chunk.getFrameCount();
    float** buffer = vorbis_analysis_buffer(&vd_, frames);

    /* uninterleave samples */
    for (size_t channel = 0; channel < sampleFormat_.channels(); ++channel)
    {
        if (sampleFormat_.sampleSize() == 1)
        {
            const auto* chunkBuffer = reinterpret_cast<int8_t*>(chunk.payload);
            for (int i = 0; i < frames; i++)
                buffer[channel][i] = chunkBuffer[static_cast<size_t>(sampleFormat_.channels()) * static_cast<size_t>(i) + channel] / 128.f;
        }
        else if (sampleFormat_.sampleSize() == 2)
        {
            const auto* chunkBuffer = reinterpret_cast<int16_t*>(chunk.payload);
            for (int i = 0; i < frames; i++)
                buffer[channel][i] = chunkBuffer[static_cast<size_t>(sampleFormat_.channels()) * static_cast<size_t>(i) + channel] / 32768.f;
        }
        else if (sampleFormat_.sampleSize() == 4)
        {
            const auto* chunkBuffer = reinterpret_cast<int32_t*>(chunk.payload);
            for (int i = 0; i < frames; i++)
                buffer[channel][i] = chunkBuffer[static_cast<size_t>(sampleFormat_.channels()) * static_cast<size_t>(i) + channel] / 2147483648.f;
        }
    }

    /* tell the library how much we actually submitted */
    vorbis_analysis_wrote(&vd_, frames);

    auto oggChunk = make_shared<msg::PcmChunk>(chunk.format, 0);

    /* vorbis does some data preanalysis, then divvies up blocks for
    more involved (potentially parallel) processing.  Get a single
    block for encoding now */
    size_t pos = 0;
    while (vorbis_analysis_blockout(&vd_, &vb_) == 1)
    {
        /* analysis, assume we want to use bitrate management */
        vorbis_analysis(&vb_, nullptr);
        vorbis_bitrate_addblock(&vb_);

        while (vorbis_bitrate_flushpacket(&vd_, &op_) != 0)
        {
            /* weld the packet into the bitstream */
            ogg_stream_packetin(&os_, &op_);

            /* write out pages (if any) */
            while (true)
            {
                int result = ogg_stream_flush(&os_, &og_);
                if (result == 0)
                    break;
                res = os_.granulepos - lastGranulepos_;

                if (og_.header_len < 0 || og_.body_len < 0)
                    throw SnapException("Ogg page contains negative length");
                const auto headerLen = static_cast<size_t>(og_.header_len);
                const auto bodyLen = static_cast<size_t>(og_.body_len);
                size_t nextLen = pos + headerLen + bodyLen;
                // make chunk larger
                if (oggChunk->payloadSize < nextLen)
                {
                    if (nextLen < pos)
                        throw SnapException("Ogg payload size overflow");
                    auto* resized = static_cast<char*>(realloc(oggChunk->payload, nextLen));
                    if (resized == nullptr)
                        throw SnapException("failed to grow Ogg payload buffer");
                    oggChunk->payload = resized;
                }

                memcpy(oggChunk->payload + pos, og_.header, headerLen);
                pos += headerLen;
                memcpy(oggChunk->payload + pos, og_.body, bodyLen);
                pos += bodyLen;

                if (ogg_page_eos(&og_) != 0)
                    break;
            }
        }
    }

    if (res > 0)
    {
        res /= sampleFormat_.msRate();
        // LOG(INFO).tag(LOG_TAG) << "res: " << res << "\n";
        lastGranulepos_ = os_.granulepos;
        // make oggChunk smaller
        if (pos > 0)
        {
            auto* resized = static_cast<char*>(realloc(oggChunk->payload, pos));
            if (resized == nullptr)
                throw SnapException("failed to shrink Ogg payload buffer");
            oggChunk->payload = resized;
        }
        oggChunk->payloadSize = pos;
        encoded_callback_(*this, oggChunk, res);
    }
}


void OggEncoder::initEncoder()
{
    if (codecOptions_.find(':') == string::npos)
        throw SnapException("Invalid codec options: \"" + codecOptions_ + "\"");
    string mode = utils::string::trim_copy(codecOptions_.substr(0, codecOptions_.find(':')));
    if (mode != "VBR")
        throw SnapException("Unsupported codec mode: \"" + mode + R"(". Available: "VBR")");

    string qual = utils::string::trim_copy(codecOptions_.substr(codecOptions_.find(':') + 1));
    double quality = 1.0;
    try
    {
        quality = cpt::stod(qual);
    }
    catch (const std::invalid_argument&)
    {
        throw SnapException("Invalid codec option: \"" + codecOptions_ + "\"");
    }
    catch (const std::out_of_range&)
    {
        throw SnapException("Invalid codec option: \"" + codecOptions_ + "\"");
    }
    if ((quality < -0.1) || (quality > 1.0))
    {
        throw SnapException("compression level has to be between -0.1 and 1.0");
    }

    LOG(INFO).tag(LOG_TAG) << "Init - quality: " << quality << "\n";

    /********** Encode setup ************/
    vorbis_info_init(&vi_);
    infoInitialized_ = true;

    /* choose an encoding mode.  A few possibilities commented out, one
     actually used: */

    /*********************************************************************
    Encoding using a VBR quality mode.  The usable range is -.1
    (lowest quality, smallest file) to 1. (highest quality, largest file).
    Example quality mode .4: 44kHz stereo coupled, roughly 128kbps VBR

    ret = vorbis_encode_init_vbr(&vi,2,44100,.4);

    ---------------------------------------------------------------------

    Encoding using an average bitrate mode (ABR).
    example: 44kHz stereo coupled, average 128kbps VBR

    ret = vorbis_encode_init(&vi,2,44100,-1,128000,-1);

    ---------------------------------------------------------------------

    Encode using a quality mode, but select that quality mode by asking for
    an approximate bitrate.  This is not ABR, it is true VBR, but selected
    using the bitrate interface, and then turning bitrate management off:

    ret = ( vorbis_encode_setup_managed(&vi,2,44100,-1,128000,-1) ||
               vorbis_encode_ctl(&vi,OV_ECTL_RATEMANAGE2_SET,NULL) ||
               vorbis_encode_setup_init(&vi));

    *********************************************************************/

    int ret = vorbis_encode_init_vbr(&vi_, sampleFormat_.channels(), sampleFormat_.rate(), quality);

    /* do not continue if setup failed; this can happen if we ask for a
     mode that libVorbis does not support (eg, too low a bitrate, etc,
     will return 'OV_EIMPL') */

    if (ret != 0)
        throw SnapException("failed to init encoder");

    /* add a comment */
    vorbis_comment_init(&vc_);
    commentInitialized_ = true;
    vorbis_comment_add_tag(&vc_, "TITLE", "SnapStream");
    vorbis_comment_add_tag(&vc_, "VERSION", VERSION);
    vorbis_comment_add_tag(&vc_, "SAMPLE_FORMAT", sampleFormat_.toString().c_str());

    /* set up the analysis state and auxiliary encoding storage */
    if (vorbis_analysis_init(&vd_, &vi_) != 0)
        throw SnapException("failed to initialize Vorbis analysis state");
    dspInitialized_ = true;
    if (vorbis_block_init(&vd_, &vb_) != 0)
        throw SnapException("failed to initialize Vorbis block state");
    blockInitialized_ = true;

    /* set up our packet->stream encoder */
    /* pick a random serial number; that way we can more likely build
     chained streams just by concatenation */
    std::random_device randomDevice;
    std::mt19937 generator(randomDevice());
    std::uniform_int_distribution<int> distribution(std::numeric_limits<int>::min(), std::numeric_limits<int>::max());
    if (ogg_stream_init(&os_, distribution(generator)) != 0)
        throw SnapException("failed to initialize Ogg stream");
    streamInitialized_ = true;

    /* Vorbis streams begin with three headers; the initial header (with
     most of the codec setup parameters) which is mandated by the Ogg
     bitstream spec.  The second header holds any comment fields.  The
     third header holds the bitstream codebook.  We merely need to
     make the headers, then pass them to libvorbis one at a time;
     libvorbis handles the additional Ogg bitstream constraints */

    ogg_packet header;
    ogg_packet header_comm;
    ogg_packet header_code;

    if (vorbis_analysis_headerout(&vd_, &vc_, &header, &header_comm, &header_code) != 0)
        throw SnapException("failed to create Vorbis headers");
    if (ogg_stream_packetin(&os_, &header) != 0 || ogg_stream_packetin(&os_, &header_comm) != 0 || ogg_stream_packetin(&os_, &header_code) != 0)
        throw SnapException("failed to queue Ogg header packets");

    /* This ensures the actual
     * audio data will start on a new page, as per spec
     */
    size_t pos(0);
    headerChunk_ = std::make_shared<msg::CodecHeader>("ogg");
    while (true)
    {
        int result = ogg_stream_flush(&os_, &og_);
        if (result == 0)
            break;
        if (og_.header_len < 0 || og_.body_len < 0)
            throw SnapException("Ogg header contains negative length");
        const auto headerLen = static_cast<size_t>(og_.header_len);
        const auto bodyLen = static_cast<size_t>(og_.body_len);
        if (headerLen > (std::numeric_limits<size_t>::max() - pos) || bodyLen > (std::numeric_limits<size_t>::max() - pos - headerLen))
            throw SnapException("Ogg header size overflow");
        const auto nextLen = pos + headerLen + bodyLen;
        auto* resized = static_cast<char*>(realloc(headerChunk_->payload, nextLen));
        if (resized == nullptr)
            throw SnapException("failed to allocate Ogg header buffer");
        headerChunk_->payload = resized;
        headerChunk_->payloadSize = nextLen;
        LOG(DEBUG).tag(LOG_TAG) << "HeadLen: " << og_.header_len << ", bodyLen: " << og_.body_len << ", result: " << result << "\n";
        memcpy(headerChunk_->payload + pos, og_.header, headerLen);
        pos += headerLen;
        memcpy(headerChunk_->payload + pos, og_.body, bodyLen);
        pos += bodyLen;
    }
}

} // namespace encoder
