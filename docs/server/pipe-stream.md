# PipeStream internals

This document explains the purpose and control flow of `PipeStream`, implemented in `server/streamreader/pipe_stream.cpp`.

## Purpose

`PipeStream` is the stream-reader backend for `pipe://` sources in Snapserver.

It is responsible for:

- validating `pipe://` URI options relevant to FIFO handling,
- optionally creating the FIFO (`mode=create`),
- opening the FIFO in non-blocking read mode,
- optionally requesting a kernel pipe buffer size (`pipe_size=<bytes>`),
- handing off the opened file descriptor to `AsioStream` for asynchronous PCM reads.

`PipeStream` does **not** implement the per-chunk read/encode loop itself; that lifecycle is handled by `AsioStream`.

## Supported URI parameters

For `pipe://` sources:

- `mode`:
  - `create` (default): create FIFO if missing (`mkfifo`), tolerate existing FIFO.
  - `read`: do not create FIFO, only open/read.
- `pipe_size` (optional):
  - positive integer in bytes.
  - when supported (`F_SETPIPE_SZ`), Snapserver requests this FIFO buffer size.
  - if unsupported or rejected by kernel/limits/permissions, Snapserver logs a warning and continues with default pipe size.

## Default `pipe_size` (Linux)

If `pipe_size` is omitted, Snapserver uses the kernel default FIFO/pipe capacity.

On Linux (per `man 7 pipe`):

- default capacity is **16 pages** (historically 65,536 bytes on 4 KiB page systems),
- effective default can vary by system page size and kernel policy,
- since Linux 4.9, `/proc/sys/fs/pipe-max-size` also acts as a ceiling for default capacity,
- per-user soft/hard pipe page limits (`/proc/sys/fs/pipe-user-pages-soft` and `...-hard`) can reduce effective capacity under pressure.

So, use `pipe_size` only when you need explicit tuning; otherwise the kernel default is usually the safest generic choice.

## Runtime flow

1. Constructor validates `mode` and `pipe_size`.
2. Constructor creates FIFO when `mode=create`.
3. `connect()` exits immediately if stream is inactive.
4. `connect()` opens FIFO with `O_RDONLY | O_NONBLOCK` (and `O_CLOEXEC` where available), retrying `open()` on `EINTR`.
5. On missing FIFO (`ENOENT`), it logs once (throttled) and schedules reconnect after 200 ms.
6. On success:
   - reset missing-FIFO log throttle,
   - optionally apply `F_SETPIPE_SZ` (`pipe_size`),
   - read effective size via `F_GETPIPE_SZ` when available (for trace logging),
   - wrap fd into `boost::asio::posix::stream_descriptor`,
   - call `on_connect()` to start the `AsioStream` read loop.

## Error behavior

- Invalid `mode` or non-positive `pipe_size` => `SnapException` during construction.
- Missing FIFO during connect => retry loop with 200 ms delay.
- Other open failures => `SnapException` (explicit failure, no silent fallback).
- Pipe-size application failure => warning only, continue with system default pipe size.

## State diagram

```mermaid
stateDiagram-v2
    [*] --> Constructing
    Constructing --> InvalidConfig: invalid mode or pipe_size
    InvalidConfig --> [*]

    Constructing --> Ready: config valid and fifo prepared
    Ready --> Inactive: stream not started
    Inactive --> Connecting: start and connect

    Connecting --> RetryMissingFifo: open returned ENOENT
    RetryMissingFifo --> Connecting: timer 200ms

    Connecting --> Failed: open returned non ENOENT error
    Failed --> [*]

    Connecting --> Connected: open succeeded
    Connected --> Reading: on connect starts read loop
    Reading --> Connecting: reconnect after disconnect
    Reading --> Inactive: stop called
```

## Sequence diagram

```mermaid
sequenceDiagram
    participant SM as StreamManager/PcmStream
    participant PS as PipeStream
    participant OS as Kernel/FIFO
    participant AS as AsioStream

    SM->>PS: construct(pipe://...mode, pipe_size)
    alt mode=create
        PS->>OS: mkfifo(path, 0666)
        OS-->>PS: ok or EEXIST
    end

    SM->>PS: start()
    PS->>PS: connect()
    PS->>OS: open(path, O_RDONLY|O_NONBLOCK[|O_CLOEXEC])
    alt EINTR
        OS-->>PS: -1/EINTR
        PS->>OS: open(...) retry immediately
    end

    alt ENOENT
        OS-->>PS: -1/ENOENT
        PS->>PS: log once + wait 200ms
        PS->>PS: connect() retry
    else other error
        OS-->>PS: -1/error
        PS-->>SM: throw SnapException
    else success
        OS-->>PS: fd
        opt pipe_size set and F_SETPIPE_SZ supported
            PS->>OS: fcntl(fd, F_SETPIPE_SZ, pipe_size)
            OS-->>PS: ok or error (warn, continue)
        end
        opt F_GETPIPE_SZ supported
            PS->>OS: fcntl(fd, F_GETPIPE_SZ)
            OS-->>PS: effective pipe size
        end
        PS->>AS: stream_ = stream_descriptor(fd)
        PS->>AS: on_connect()
        AS->>AS: do_read() async loop
    end
```
