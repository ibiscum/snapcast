# Critical Path Analysis: Shairport Sync → Snapserver → Snapclient (Same Host)

This document captures the current critical processing path for audio streamed from Shairport Sync into Snapserver and then to Snapclient when all involved services run on the same host (`127.0.0.1` path for Snapclient).

## Scope and assumptions

- Focus: audio processing path and bottlenecks.
- Network transport effects are excluded (services are co-located and Snapclient connects over loopback).
- Analysis is based on current runtime configuration and code paths.

## Current runtime configuration (relevant parts)

### Shairport Sync

- `output_backend = "pipe"`
- `pipe.name = "/run/snapcast/airplay.fifo"`

Configuration: [`/usr/local/etc/shairport-sync.conf`](/usr/local/etc/shairport-sync.conf)

### Snapserver

- AirPlay stream source:
  - `source = pipe:///run/snapcast/airplay.fifo?name=AirPlay&mode=read&sampleformat=48000:32:2&codec=flac`
- Runtime stream query confirms:
  - `chunk_ms = 20`
  - `codec = flac`
  - `sampleformat = 48000:32:2`

Configuration: [`/etc/snapserver.conf`](/etc/snapserver.conf)

### Snapclient

- Connected to Snapserver via loopback:
  - `tcp://127.0.0.1:1704`
- ALSA player options:
  - `buffer_time=200`
  - `fragments=8`

Process invocation was observed in runtime process list.

## End-to-end critical path

1. **Shairport Sync decodes AirPlay and writes PCM into FIFO**
   - Output FIFO: `/run/snapcast/airplay.fifo`
   - Affected files:
     - Runtime config: [`/usr/local/etc/shairport-sync.conf`](/usr/local/etc/shairport-sync.conf)
   - Involved functions:
     - External service (Shairport Sync), not implemented in this repository.

2. **Snapserver opens FIFO and reads fixed-size chunks**
   - FIFO open/read entry point: [`PipeStream::connect`](/home/ulf/data/snapcast/server/streamreader/pipe_stream.cpp:64)
   - Async read loop and chunk pacing: [`AsioStream::do_read`](/home/ulf/data/snapcast/server/streamreader/asio_stream.hpp:192)
   - Affected files:
     - [`pipe_stream.cpp`](/home/ulf/data/snapcast/server/streamreader/pipe_stream.cpp)
     - [`asio_stream.hpp`](/home/ulf/data/snapcast/server/streamreader/asio_stream.hpp)
   - Involved functions:
     - [`PipeStream::connect`](/home/ulf/data/snapcast/server/streamreader/pipe_stream.cpp:64)
     - [`AsioStream::start`](/home/ulf/data/snapcast/server/streamreader/asio_stream.hpp:154)
     - [`AsioStream::on_connect`](/home/ulf/data/snapcast/server/streamreader/asio_stream.hpp:181)
     - [`AsioStream::do_read`](/home/ulf/data/snapcast/server/streamreader/asio_stream.hpp:192)
     - [`PcmStream::chunkRead`](/home/ulf/data/snapcast/server/streamreader/pcm_stream.cpp:359)

3. **Snapserver chunk processing and FLAC encoding**
   - PCM chunk handoff to encoder: [`PcmStream::chunkRead`](/home/ulf/data/snapcast/server/streamreader/pcm_stream.cpp:359)
   - FLAC encode hot path: [`FlacEncoder::encode`](/home/ulf/data/snapcast/server/encoder/flac_encoder.cpp:127)
   - Encoded data generation via FLAC callback path in same file.
   - Affected files:
     - [`pcm_stream.cpp`](/home/ulf/data/snapcast/server/streamreader/pcm_stream.cpp)
     - [`flac_encoder.cpp`](/home/ulf/data/snapcast/server/encoder/flac_encoder.cpp)
   - Involved functions:
     - [`PcmStream::chunkRead`](/home/ulf/data/snapcast/server/streamreader/pcm_stream.cpp:359)
     - [`FlacEncoder::encode`](/home/ulf/data/snapcast/server/encoder/flac_encoder.cpp:127)
     - [`FlacEncoder::write_callback`](/home/ulf/data/snapcast/server/encoder/flac_encoder.cpp:203)

4. **Snapserver fan-out to active stream sessions**
   - Per-client dispatch: [`StreamServer::onChunkEncoded`](/home/ulf/data/snapcast/server/stream_server.cpp:75)
   - Send queue aging/drop logic: [`StreamSession::send`](/home/ulf/data/snapcast/server/stream_session.cpp:93)
   - Affected files:
     - [`stream_server.cpp`](/home/ulf/data/snapcast/server/stream_server.cpp)
     - [`stream_session.cpp`](/home/ulf/data/snapcast/server/stream_session.cpp)
   - Involved functions:
     - [`StreamServer::onChunkEncoded`](/home/ulf/data/snapcast/server/stream_server.cpp:75)
     - [`StreamSession::send`](/home/ulf/data/snapcast/server/stream_session.cpp:93)
     - [`StreamSession::setBufferMs`](/home/ulf/data/snapcast/server/stream_session.cpp:132)

5. **Snapclient receives wire chunks and decodes FLAC**
   - Receive/decode path: [`Controller` message handling](/home/ulf/data/snapcast/client/controller.cpp:204)
   - Decode call site: [`decode(...)`](/home/ulf/data/snapcast/client/controller.cpp:211)
   - FLAC decode hot path: [`FlacDecoder::decode`](/home/ulf/data/snapcast/client/decoder/flac_decoder.cpp:81)
   - Affected files:
     - [`controller.cpp`](/home/ulf/data/snapcast/client/controller.cpp)
     - [`flac_decoder.cpp`](/home/ulf/data/snapcast/client/decoder/flac_decoder.cpp)
   - Involved functions:
     - [`Controller::getNextMessage`](/home/ulf/data/snapcast/client/controller.cpp:184)
     - [`FlacDecoder::setHeader`](/home/ulf/data/snapcast/client/decoder/flac_decoder.cpp:138)
     - [`FlacDecoder::decode`](/home/ulf/data/snapcast/client/decoder/flac_decoder.cpp:81)
     - [`FlacDecoder::writeCallback`](/home/ulf/data/snapcast/client/decoder/flac_decoder.cpp:220)

6. **Snapclient jitter buffer, sync control, and ALSA playout**
   - Queueing incoming PCM: [`Stream::addChunk`](/home/ulf/data/snapcast/client/stream.cpp:108)
   - Sync and playout chunk selection: [`Stream::getPlayerChunk`](/home/ulf/data/snapcast/client/stream.cpp:270)
   - ALSA write loop: [`AlsaPlayer`](/home/ulf/data/snapcast/client/player/alsa_player.cpp:627)
   - Affected files:
     - [`stream.cpp`](/home/ulf/data/snapcast/client/stream.cpp)
     - [`alsa_player.cpp`](/home/ulf/data/snapcast/client/player/alsa_player.cpp)
   - Involved functions:
     - [`Stream::addChunk`](/home/ulf/data/snapcast/client/stream.cpp:108)
     - [`Stream::setBufferLen`](/home/ulf/data/snapcast/client/stream.cpp:89)
     - [`Stream::getPlayerChunk`](/home/ulf/data/snapcast/client/stream.cpp:270)
     - [`Stream::getPlayerChunkOrSilence`](/home/ulf/data/snapcast/client/stream.cpp:475)
     - [`AlsaPlayer::start`](/home/ulf/data/snapcast/client/player/alsa_player.cpp:517)

## Findings

1. **Dominant latency is buffering, not transport**
   - With local loopback transport, end-to-end delay is mainly set by Snapcast server/client buffering and audio backend buffering.

2. **ALSA output buffering is significant in current setup**
   - `buffer_time=200` and `fragments=8` increase playout stability but add latency on the client output path.

3. **FLAC adds encode/decode processing and frame-dependent delay**
   - FLAC is lossless and efficient, but still introduces CPU work and codec framing delay compared with raw PCM.

4. **`chunk_ms=20` defines cadence and affects responsiveness**
   - Smaller chunks can improve responsiveness but may increase scheduling/CPU overhead.

5. **Client sync logic intentionally trades discontinuities for stability**
   - The client stream logic performs hard/soft sync corrections and can insert silence or drop/skip data to recover alignment.

## Recommendations

1. **Tune for lower latency in controlled steps**
   - Reduce Snapserver `buffer` value incrementally (if currently default/high).
   - Keep enough headroom to avoid underflows and audible dropouts.

2. **Reduce ALSA buffer depth carefully**
   - Try lower `buffer_time` and/or fewer `fragments` on Snapclient.
   - Validate under real workload for XRUNs and stability.

3. **Evaluate codec trade-off by source**
   - For lowest latency on same host, test `codec=pcm` for the AirPlay stream.
   - Keep FLAC when bandwidth/size is preferred over minimum latency.

4. **Consider chunk size experiments**
   - Test `chunk_ms` below `20` (for example 10–15 ms) and compare:
     - latency,
     - CPU usage,
     - dropout/XRUN frequency.

5. **Use runtime stats/logging during tuning**
   - Observe sync/buffer behavior in Snapclient stream logs and ALSA error/XRUN signals while changing one variable at a time.

### Targeted Snapclient log filter presets (noise reduction)

Use `--logfilter` in `SNAPCLIENT_OPTS` to focus on specific subsystems:

- Balanced diagnostics:
  - `--logfilter *:info,Stream:trace,Alsa:debug,Controller:debug`
- Lower-noise baseline:
  - `--logfilter *:info,Stream:debug,Alsa:debug`
- Short deep-dive for timing/sync:
  - `--logfilter *:warning,Stream:trace,Alsa:trace,Controller:debug,TimeProvider:debug`

Note: tag names are case-sensitive and should match emitted log tags (for example `Stream`, `Alsa`, `Controller`, `TimeProvider`).

### Targeted Snapserver log filter presets (noise reduction)

Use `[logging] filter = ...` in [`/etc/snapserver.conf`](/etc/snapserver.conf) to focus on server-side stages:

- Balanced diagnostics:
  - `filter = *:info,PipeStream:debug,PcmStream:debug,AsioStream:debug,StreamServer:debug,StreamSession:debug,FlacEnc:debug`
- Lower-noise baseline:
  - `filter = *:info,PipeStream:debug,StreamServer:debug,StreamSession:debug`
- Short deep-dive for read/encode timing:
  - `filter = *:warning,PipeStream:debug,PcmStream:trace,AsioStream:trace,StreamServer:debug,StreamSession:debug,FlacEnc:trace`

Apply and check:

- Restart Snapserver:
  - `sudo systemctl restart snapserver`
- Follow logs:
  - `journalctl -u snapserver.service -f --no-pager`

If your service uses CLI overrides (for example via `/etc/default/snapserver`), set the equivalent `--logging.filter="..."` there.

## Practical priority order

1. Tune Snapclient ALSA buffering (`buffer_time`, `fragments`).
2. Tune Snapserver `buffer`.
3. Evaluate `codec=pcm` for the local AirPlay stream.
4. Tune `chunk_ms` last.

This order usually yields the fastest latency gains while keeping risk manageable.
