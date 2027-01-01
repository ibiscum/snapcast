# Snapcast changelog

## Unreleased

### General

- Build: Set project base version to `0.35.0` and compile-time Snapcast version string to `0.35.0-ibiscum.1`
- Client: Honor `--logfilter` debug/trace settings by setting the backend logger level to trace
- Server: Honor `--logging.filter` debug/trace settings by setting the backend logger level to trace
- Server: Optimize AsioStream timing path with cached chunk durations, typed `buffer_ms` validation, deduplicated error codes, and `buffer_ms`-based resync refill pacing
- Server: Prevent stream-session disconnect callback lock inversion that could stall session lookups during client disconnect handling
- Test: Add client/server logging regression coverage for debug/trace filter behavior with trace-level backend logger
- Test: Add connection lifecycle integration-test skeleton with reusable process/RPC helpers and on-demand FLAC fixture generation (no binary fixture check-in)
- Test: Add AsioStream regression coverage for negative `buffer_ms` validation fallback
- Test: Add semantic-version parsing regression coverage for compile-time version strings
- Tooling: Validate changelog current version headings as semantic versions in changelog_current_version.py
- Tooling: Replace changelog semver regex parsing with a linear validator to avoid regex backtracking warnings
- Doc: Refine systemd service guide with `/tmp` to `/run` FIFO migration, startup ordering guarantees, and legacy tmpfiles cleanup steps
- Doc: Add PipeStream internals documentation with flow explanation and state/sequence diagrams
- Client/Test: Remove FLAC status-string global symbol collisions in tests to avoid LTO linker size-mismatch warnings
- Server: Make Avahi publisher state instance-local and stop publish flow cleanly when Avahi poll/client setup fails
- Server: Refine Avahi publish loop by replacing recursive collision retries with iterative retries, resetting prior Avahi state on re-publish, and reducing idle poll wakeups
- Server: Clarify PublishAvahi ownership by deleting copy/move operations and applying noexcept Avahi-name deleter semantics
- Server: Tighten mDNS publisher interface typing (explicit service constructor, uint16_t port type) and make PublishmDNS non-copyable/non-movable with lighter io_context header coupling
- Server: Make ZeroConf backend selection failures explicit at compile time when neither Avahi nor Bonjour is enabled
- Server: Optimize AirplayStream metadata/pipe parsing by using fixed-width hex decoding, reducing temporary allocations, and routing unknown-tag diagnostics through project logging
- Server: Tighten AirplayStream header semantics by using uint16_t port typing, explicit non-copy/non-move ownership, and explicit Expat parser null initialization
- Server: Optimize MetaStream stream-name resolution and chunk timestamp initialization, and reduce control-path lock hold time by forwarding commands outside MetaStream mutex scope
- Server: Remove MetaStream listener registrations on destruction to avoid stale callbacks from source-stream teardown
- Server: Make MetaStream non-copyable/non-movable, add explicit self-contained standard includes, and switch active-stream coordination mutex to non-recursive
- Server: Optimize Metadata JSON handling by avoiding repeated key lookups, using hash-based supported-tag checks, and replacing JSON-based equality with direct field comparison
- Server: Reduce Metadata header include weight via nlohmann forward declarations and tighten ArtData comparison contracts with nodiscard/noexcept
- Server: Apply Metadata micro-optimizations with string_view-based tag handling and noexcept Metadata equality
- Server: Harden PipeStream FIFO handling by avoiding process-global umask mutation, using close-on-exec open flags where available, retrying on EINTR, and throttling repeated missing-FIFO error logs
- Server: Clarify PipeStream ownership by deleting copy/move operations and documenting missing-FIFO log-throttling state
- Server: Add optional pipe stream `pipe_size` URI tuning with safe fallback when pipe-size configuration is unsupported or rejected
- Server: Optimize PipeWire stream buffering by replacing per-chunk front erases with offset-based extraction, shortening buffer-lock scope, and avoiding chunk-by-value lambda captures during async dispatch
- Server: Guard PipeWire stream header/implementation behind HAS_PIPEWIRE to avoid missing-header diagnostics when PipeWire support is not configured
- Server: Clarify PipeWire stream ownership/lifecycle by deleting copy/move operations and documenting key buffer/run-state members
- Server: Optimize Properties JSON handling by avoiding repeated key lookups, using hash-based supported-property checks, and replacing JSON-based equality with direct field comparison
- Server: Tighten Properties header contracts by switching status conversion helpers to string_view/noexcept, using inline linkage for header-defined helpers, and reducing JSON include weight with forward declarations
- Server: Optimize StreamControl callback handling by moving response handlers, reducing async line-read overhead, and adding deterministic timeout error cleanup for pending JSON-RPC requests
- Server: Reduce StreamControl header compile weight with ScriptStreamControl PIMPL, replace shared timeout-timer ownership with in-place timer state, and delete StreamControl/ScriptStreamControl copy-move operations for explicit ownership
- Server: Optimize StreamManager hot paths by avoiding shared_ptr loop copies, caching default-source lookup state, and caching per-stream scheme reads during start/stop ordering
- Server: Clarify StreamManager API ownership/contracts by deleting copy-move operations, marking read accessors nodiscard, and removing redundant const qualifiers from shared_ptr-by-value returns
- Server: Optimize ProcessStream internals by handling fcntl failures explicitly, deduplicating SIGINT shutdown logic, and reducing stderr line-read overhead
- Server: Harden TcpStream endpoint setup by enforcing 16-bit TCP port ranges, closing acceptors during disconnect, and reducing async accept handler copies
- Server: Simplify TcpStream object state by deleting copy-move operations and keeping host/port as constructor-local values instead of persistent members
- Server: Optimize Watchdog timer arming by skipping cancel/rearm when disabled, snapshotting armed timeout values for deterministic callback behavior, and logging non-abort async wait failures
- Server: Clarify Watchdog ownership semantics by removing unnecessary polymorphic declaration patterns and explicitly deleting copy-move operations
- Server: Optimize control-request handling by removing avoidable callback wrappers, reducing repeated JSON parameter lookups in stream control commands, reserving RPC command list capacity, and fixing Stream.SetProperty success logging severity
- Server: Further optimize control-request internals by sharing server-status JSON construction, caching request-params access in stream handlers, and reserving command-array capacity in General.GetRPCCommands
- Server: Refactor control request dispatch and group-session updates by using command/property lookup tables and shared group client update helpers to reduce branching duplication
- Server: Polish control request internals by reusing shared server-status helper in Group.SetClients, fixing Stream.Control description typo, and caching RPC command description JSON in General.GetRPCCommands setup
- Server: Apply control request micro-optimizations by centralizing result-response creation, reducing parameter-check conversion overhead, and moving cached RPC command ownership into command metadata
- Server: Further streamline control request execution by caching request params in checkParams, reusing a local stream-server reference in Group.SetClients, and precomputing static command metadata for General.GetRPCCommands
- Test: Add Properties regression coverage for direct equality semantics with nested metadata
- Test: Add Metadata regression coverage for direct equality semantics and incomplete artData handling
- Test: Add AirplayStream metadata parser regression coverage for split character data, invalid hex tags, and unknown-tag tolerance
- Test: Add Avahi publisher regression coverage for setup-failure handling, collision rename retries, and per-instance name ownership
- Test: Add StreamControl regression coverage for pending request timeout error callbacks

## Version 0.35.0-ibiscum.1

### Features

- Test: Expand automated coverage for stream readers, server control/auth sessions, and core client/common components (PR #8, #9, #10; +74 test files vs upstream `develop`)

### Bugfixes

- Server: Fix librespot stream logging macro usage
- Client: Optimize FLAC decoder input consumption/output growth to reduce realloc and memmove churn
- Client: Optimize Stream chunk retrieval hot-loop overhead and harden chunk-underflow behavior
- Client: Fix FLAC read callback end-of-stream handling after buffered input is fully consumed
- Client: Prevent uncaught hardware-volume exceptions during server volume updates in controller callbacks
- Client: Guard controller async message handler against uncaught exceptions to prevent callback-thread aborts
- Client: Fix FLAC decoder output-capacity tracking across message objects to avoid heap corruption
- Client: Align ALSA fragments minimum with documented value and add periods-normalization regression test
- Client: Clamp ALSA per-iteration frame requests to bounded periods and reduce hot-path buffer reallocation churn
- Client: Reject malformed software mixer numeric parameters with trailing characters
- Client: Cache software mixer parameter parsing and sample-size dispatch in Player hot paths
- Client: Use monotonic clock consistently in TimeProvider sync aging and add microsecond-precision offset regression coverage
- Client: Fix Snapclient fallback CLI messages for missing server URL guidance and player option quoting
- Client: Refactor Snapclient PCM backend enumeration and device lookup with typed parse-error handling
- Client: Clarify DoubleBuffer overflow semantics and add regression coverage for oldest-entry eviction
- Client: Optimize DoubleBuffer mean and percentile computations with stable integer index math
- Client: Make Controller header self-contained and add regression coverage for supported-player list invariants
- Client: Make ClientSettings header self-contained and expand defaults regression coverage
- Client: Propagate bad_message errors for invalid/deserialization-failed server responses in ClientConnection and add request-response regression coverage
- Client: Optimize ClientConnection pending-request tracking with O(1) request-id lookup and deterministic timeout cleanup
- Doc: Add an AArch64 native-tuned Snapclient build variant to the build guide
- Doc: Expand build guide with the complete current CMake flag list and corrected defaults/prefixes
- Common: Clamp ClientInfo volume readback to [0..100] and add regression coverage for out-of-range JSON payloads
- Common: Harden CodecHeader against null-payload/non-zero-size inconsistencies and add regression coverage
- Common: Simplify CodecHeader payload allocation and centralize effective payload-size handling
- Common: Make Error message header self-contained and add regression coverage for constructor message type initialization
- Common: Simplify Error payload-size calculation by caching string lengths in getSize
- Common: Make message factory header self-contained and add regression coverage for message_cast mismatch/null handling
- Common: Harden Hello auth parsing against malformed JSON types and add regression coverage
- Server: Restore process umask after PipeStream FIFO creation and add FIFO/umask regression coverage
- Test: Add EncoderFactory regression coverage for missing codec names and option-suffix error reporting
- Server: Simplify EncoderFactory codec parsing by reusing the option-separator position
- Server: Make EncoderFactory creation API static and `[[nodiscard]]` to avoid unnecessary factory instances and dropped results
- Server: Return encoder codec header by const-reference to avoid unnecessary shared_ptr refcount churn
- Server: Reject malformed FLAC compression options with trailing/non-integer content
- Test: Add FLAC encoder regression coverage for strict compression-option parsing
- Server: Reduce FLAC encoder payload reallocation churn with geometric buffer growth and explicit allocation-failure handling
- Server: Precompute FLAC PCM conversion mode and fail fast when FLAC interleaved processing reports an error
- Server: Reject malformed ALSA idle_threshold values with trailing non-numeric content
- Test: Add ALSA stream regression coverage for invalid idle_threshold parsing
- Server: Optimize ALSA stream read loop by caching chunk timing/format values and reducing hot-path log volume
- Server: Prefer ALSA in-place recovery before full device reinitialization and use a discard buffer for fast-forward reads
- Test: Add ControlErrc regression coverage for stable numeric error-code values
- Server: Mark control error-category implementation type as final for clearer intent
- Server: Declare ControlErrc category and error-code factory as noexcept
- Test: Add PipeStream regression coverage for default create mode and existing-FIFO create handling
- Server: Reduce PipeStream connect-path overhead by deferring error-string construction and lowering mode logs to debug
- Server: Reject malformed or negative ProcessStream wd_timeout values during URI parsing
- Test: Add ProcessStream regression coverage for invalid wd_timeout values
- Server: Cache ProcessStream executable resolution and parsed process arguments across reconnects
- Server: Harden Config client-pointer handling to reject null addClientInfo input and avoid null dereference paths
- Test: Add Config regression coverage for null ClientInfo pointer handling
- Server: Optimize Config JSON serialization paths and simplify save-init lock flow to avoid nested config-lock reentry
- Server: Optimize Config header JSON helpers to reduce exception-heavy lookup paths and pre-reserve group client arrays
- Server: Preserve JSON-RPC request ids in Stream request validation errors (control/remove/add) and add regression coverage
- Server: Optimize Group.SetClients membership checks and remove redundant group lookup in Group.SetMute
- Server: Optimize control request description JSON generation by using constexpr type-name mapping and pre-reserving parameter arrays
- Server: Route control listeners by configured acceptor type (not local port) to avoid TCP/HTTP misclassification when ports match
- Test: Add ControlServer regression coverage for same-port TCP+HTTP listener routing on distinct bind addresses
- Server: Reduce ControlServer session-lock hold time in stop() and avoid eager cleanup scans on every send/new-session event
- Server: Use a non-recursive ControlServer session mutex and mark the ControlServer destructor override for clearer locking and polymorphic intent
- Server: Add virtual ControlMessageReceiver destructor to make ControlServer destructor override explicit and type-safe
- Server: Clear StreamServer session registry on shutdown and stop stream sessions outside the sessions lock
- Test: Add StreamServer regression coverage for stale session lookup after shutdown
- Server: Optimize StreamServer session handling by switching to non-recursive session locking, reducing add-session cleanup frequency, and batching muted-client checks per encoded chunk
- Server: Remove unused StreamServer header dependencies and dead members to reduce compile overhead and object footprint
- Server: Preserve per-entry error responses for invalid JSON-RPC requests inside batch payloads
- Test: Add JSON-RPC batch regression coverage for mixed valid/invalid batch entries
- Server: Optimize control-message handling by parsing before acquiring the config mutex, reserve batch response storage, and centralize notification sending
- Server: Trim Server header dependencies and remove unused Server message queue member to reduce compile overhead
- Server: Ensure StreamSessionTcp actively closes the socket on disconnect notifications triggered by invalid inbound frames
- Test: Add StreamSessionTcp regression coverage for invalid-header disconnect closing the underlying TCP socket
- Client: Prevent sendRequest request-id reuse while older requests are still pending to avoid silent callback loss on id collisions
- Test: Add ClientConnection regression coverage for active pending request-id collision avoidance
- Client: Keep pending requests registered until their response handlers dispatch to avoid premature id reuse windows
- Test: Add ClientConnection regression coverage for pending-request lifecycle during asynchronous response delivery
- Client: Make Avahi browse timeout handling honor the mDNS contract by returning immediately for non-positive timeouts and resetting result validity
- Test: Add Avahi regression coverage for immediate-timeout behavior without stale result validity or unnecessary Avahi resource setup
- Client: Use remaining-time poll steps in Avahi browse to avoid overshooting small timeouts and improve timeout responsiveness
- Client: Guard Avahi TXT/cookie logging against null TXT records to avoid unnecessary conversions on null payloads
- Test: Add Avahi regression coverage for remaining-time poll-step sizing and null-TXT conversion avoidance
- Client: Make BrowseAvahi non-copyable and non-movable to prevent unsafe handle ownership duplication
- Client: Reduce BrowseAvahi header transitive include weight by moving Avahi error/malloc/simple-watch dependencies to the implementation file
- Test: Add compile-time BrowseAvahi ownership regression checks for copy/move deletion
- Client: Harden FLAC decoder input validation by rejecting malformed PCM chunks with non-zero payloadSize and null payload pointers
- Client: Surface FLAC/PCM buffer growth allocation failures explicitly instead of continuing with null payload pointers
- Test: Extend FLAC decoder regression coverage for malformed decode input payload pointers
- Client: Optimize FLAC decode input handling by reading directly from the incoming payload while staging PCM output to avoid encoded-input copies
- Client: Optimize FLAC PCM interleave writes with sample-major loops and replace heap-allocated error status storage with value semantics
- Client: Switch FLAC cached-timestamp correction to integer microsecond math for deterministic offset calculation
- Test: Add FLAC regression coverage that decode failures preserve the original encoded chunk payload bytes

### General

- Logging: Continue spdlog migration updates in server code and CI (PR #7)
- CI: Keep aixlog compatibility shim adjustments in workflow
- Doc: Generalize the friendly-fork runbook release workflow so it is reusable across source repositories
- Doc: Add compile-options reference documenting all CMake options, defaults, and option dependencies/constraints
- Doc: Add Snapserver systemd service setup guide including startup sequence, service dependencies, and priority tuning
- Doc: Update build documentation with single-task test build command and stream-removal integration test invocation
- Doc: Move the fork notice to the top of the README
- Doc: Add Snapclient ALSA dropout diagnostic matrix for same-host troubleshooting

### Contributors

- @ibiscum

## Version 0.35.0

### Features

### Bugfixes

- Fix crash when removing the last stream (Issue #1559, PR #1560)

### General

- Add snapserver support for OpenBSD (PR #1549)
- Add `SECURITY.md` for vulnerability reporting (Issue #1561)
- Update Github actions (PR #1534, #1536)
- CI: add more compilers
- CI: remove armhf package builds (unsupported by Github)
- CI: remove Debian Bullseye from package builds
- Update SDL2 documentation (PR #1562)
- CMake: add an explicit `BUILD_WITH_SOXR` option (PR #1543)

### Contributors

- @badaix
- @rwsalie
- @malkstar
- @mirko
- @NaturalDevCR

_Johannes Pohl <snapcast@badaix.de>  Thu 31 Dec 2026 00:13:37 +0200_

## Version 0.35.0

### Features

- Client: Add SDL2 player for better portability (PR #1460)
- Server: Add option for a default source (PR #1494, Issue #1316)

### Bugfixes

- Server: End control script when Stream.RemoveStream is called (Issue #1455)
- Server: Close TCP server when Stream.RemoveStream is called (Issue #1497)

### General

- CI: remove gcc-9
- Move project to https://github.com/snapcast/snapcast (Issue #1458)
- Doc: Update README with Snapclient for ESP32 details (PR #1468, Issue #1501)
- Doc: Update README with snapmixer (CLI volume control) details (PR #1490)
- Doc: Include correct samplerate in the go-librespot example (PR #1504)
- Doc: Update param name in librespot example (PR #1476)

### Contributors

- @badaix
- @malkstar
- @CarlosDerSeher
- @tremby
- @genericuser256
- @flocke
- @olorin

_Johannes Pohl <snapcast@badaix.de>  Sun, 08 Mar 2026 00:13:37 +0200_

## Version 0.34.0

### Features

- CI: Build packages for Raspberry Pi OS trixie (Issue #1429)

### Bugfixes

- Fix file utils include (PR #1447)
- Fix pipewire / jack mixup in documentation (PR #1450)

### General

- Snapweb: Update to v0.9.2

### Contributors

- @badaix
- @djmaze
- @W-Floyd

_Johannes Pohl <snapcast@badaix.de>  Thu, 02 Oct 2025 00:13:37 +0200_

## Version 0.33.0

### Features

- Server: Add PipeWire stream reader (PR #1418, Issue #1371)
- Client: Add PipeWire player (PR #1420, Issue #1419, #821)
- Server: process stream sources can be added via RPC (Issue #1359, PR #1444)
- Server: mDNS can be disabled (Issue #1172, PR #1437)
- Server: Audio streaming over plain TCP (port 1704) can be disabled (PR #1437)
- Server: Add control script for `go-librespot` (PR #1433, Issue #1424)

### Bugfixes

- Client: Fix case of command line arguments (Issue #1411)
- Client: Fix deadlock during shutdown (PR #1415)
- Fix building with boost v1.89.0 (Issues #1413)
- Fix MacOS CI (PR #1446)

### General

- Server: Log warning if default config is missing (PR #1402)
- Server: Make SSL support optional (`-DBUILD_WITH_SSL`) (Issue #1426, PR #1427)
- Make ALSA optional (PR #1422)
- Enable OpenSSL support for Android builds in `CMakeLists.txt` (PR #1373)
- Update Readme (PR #1431)
- Build Trixie packages for amd64 (Issue #1429)
- `tcp` section in `snapserver.conf` renamed to `tcp-control` (PR #1437)
- TCP streaming settings moved from `stream` to `tcp-streaming` (PR #1437)

### Contributors

- @badaix
- @mafrosis
- @aanno
- @filmor
- @sajjadsabzkar
- @MickMorley
- @lucianm

_Johannes Pohl <snapcast@badaix.de>  Tue, 23 Sep 2025 00:13:37 +0200_

## Version 0.32.3

### Features

### Bugfixes

- Server: re-add port to host in json RPC stream requests (Issue #1410)
- Documentation: Update Windows build instructions (PR #1408)

### General

### Contributors

- @stijnvdb88
- @badaix

_Johannes Pohl <snapcast@badaix.de>  Fri, 08 Aug 2025 00:13:37 +0200_

## Version 0.32.2

### Bugfixes

- Fix building Snapclient debian package with Pulse audio (Issue #1406)

### Contributors

- @badaix

_Johannes Pohl <snapcast@badaix.de>  Tue, 05 Aug 2025 00:13:37 +0200_

## Version 0.32.1

### Bugfixes

- Add OpenSSL dlls to Windows bundle (Issue #1405)

### Contributors

- @badaix

_Johannes Pohl <snapcast@badaix.de>  Mon, 04 Aug 2025 00:13:37 +0200_

## Version 0.32.0

### Features

- Client: Add support for (secure-) websockets (Issue #1325, PR #1340)
- Server: Add client certificate validation (Issue #1334)
- Server: Add control script for Plex (PR #1346)

### Bugfixes

- Fix typos (PR #1333, PR #1341, PR #1345)
- Add `mpv` option `--ao-pcm-waveheader=no` on player setup page (Issue #1094)
- Fix clang-tidy static analysis issues (Issue #1354)
- Fix building with Jack on Fedora (Issue #1363)
- Snapserver silently ignores if config file cannot be read (Issue #1402) 
- Add required packages to build instructions (Issue #1397)
- Fix stream URI string encoding (PR #1398)
- Fix reading port for TCP streams (PR #1399)

### General

- Snapweb: Update to v0.9.1
- Client: Command line arguments '--host' and '--port' are deprecated
- Update binary_protocol.md (Issue #1339)
- Add missing doxygen code documentation (Issue #1352)
- Add clang-tidy static analysis to CI (Issue #1353)
- Compiles with boost v1.88.0 (Issue #1367, PR #1378, PR #1387)
- Add Music Assistant project to readme (PR #1366)
 
### Contributors

- @chicco-carone
- @rnestler
- @badaix
- @chriscn
- @SantiagoSotoC
- @tobster
- @gnumpi

_Johannes Pohl <snapcast@badaix.de>  Sun, 03 Aug 2025 00:13:37 +0200_

## Version 0.31.0

### Features

- Server: Add secure RPC method `Stream.AddStream` (PR #1331, Issue #1330)
- Server: Re-add RPC method `RemoveStream` (Issue #1330)

### Bugfixes

- Fix crash when calling `Stream.RemoveStream`
- Fix typo in `changelog.md` (PR #1328)
- Fix typo in `configuration.md` (PR #1329)
- Update to AixLog v1.5.1, flushing log lines (PR #1332)

### General

- Add more doxygen documentation

_Johannes Pohl <snapcast@badaix.de>  Thu, 23 Jan 2025 00:13:37 +0200_

## Version 0.30.0

### Features

- Server: Add support for HTTPS and WSS (Issue #1322)
- Server: custom URL prefix for HTTP URLs (PR #1260)
- Server: listen to both IPv4 and IPv6 for incoming connections (PR #1290)

### Bugfixes

- Fix CVE-2023-36177: Remove "AddStream" and "RemoveStream" RPC (Issue #1327)
- Fix compile error on MacOS
- Remove PiMusicBox from readme (Issue ##1304)
- Add missing include (Issue #1295)
- Fix building with boost v1.87.0 (Issues #1305, #1306, #1307, PR #1308)
- Log tag is missing in syslog (Issue #1276)

### General

- CI: execute unit tests (asan and tsan)
- CI: create doxygen documentation
- CI: compile release and debug builds
- Code cleanup
- Add more doxygen documentation

_Johannes Pohl <snapcast@badaix.de>  Fri, 17 Jan 2025 00:13:37 +0200_

## Version 0.29.0

### Features

- Server: Add support for Jack streams (PR #1241, Issue #644)
- Client: Add support for 24 and 32 bit audio on Android

### Bugfixes

- Fix linker paths on ARM based MacOS

### General

- Snapweb: Update to v0.8.0
- CI: Add clang 16, 17, 18, gcc 14, xcode 15.1, 15.2, 15.3, 15.4
- CI: Create GitHub draft release

_Johannes Pohl <snapcast@badaix.de>  Sun, 25 Aug 2024 00:13:37 +0200_

## Version 0.28.0

### Features

- Server: Use filename as title for FileStreams
- Client: Loop through resolved server IPs during connect (Issue #1216)

### Bugfixes

- Server: Fix noise caused by reading half samples (Issue #1170)
- Server: Check open syscall error in PipeStream::do_connect (PR #1150)
- Server: Tweak Airplay support (#1102)
- Server: Lower log severity for shairport-sync (Issue #891)
- Server: Emits notifications for streams with codec=null (Is11sue #1205)
- Server: Fix delayed switching of meta streams (Issue #1187)
- Server: Mixer script calls piling up (Issue #1174)
- Server: Mixer script creates zombie processes (Issue #1157)
- Improve connect handling in meta_mopidy.py
- Improve connect handling in meta_librespot-java.py
- Fix cppcheck issues

### General

- CI: Build debian bookworm and bullseye packages for amd64, arm and arm64
- CI: Add cppcheck static analysis
- Update documentation (PR #1130, PR #1067)
- Delete deprecated Makefiles, CMake is the only supported buildsystem
- Snapweb: Update to v0.7.0

_Johannes Pohl <snapcast@badaix.de>  Fri, 19 Apr 2024 00:13:37 +0200_

## Version 0.27.0

### Features

- Server: Configurable default volume for new clients (Issue #910, PR #1024)
- Server: New control script for mopidy: meta_mopidy.py
- Server: New control script for librespot java: meta_librespot-java.py
- Server: Add "mute" stream property

### Bugfixes

- Server: Fix random crash with meta stream (Issue #966)
- Server: Fix compatibility with librespot 0.5-dev (Issue #1063, #1074, #1042)
- Server: Not terminate on malformed json messages (Issue #1049)
- Server: Fix random segfault (Issue #1047)
- Server: Fix growing delay on input stream (Issue #1014)
- Server: Fix segfault with Librespot on Alpine (Issue #1026)
- Server: meta_mpd.py is installed with 755 (Issue #1021, #970)
- Server: Add list of dependecies to meta_mpd.py (Issue #971)
- Server: meta_mpd.py stopped working (Issue #997)
- Client: Not terminate if codec is "null" (Issue #1076)
- Fix test failures (Issue #961)

### General

- Fix compilation on macOS with Xcode 13.4.1 (Issue #1028)
- Fix compilation with boost 1.81.0 (Issue #1082)
- Remove debhelper files from project (moved to SnapOS project)
- SnapOs uses containers to build deb packages (solves Issue #968)
- Snapweb: Update to v0.5.0

_Johannes Pohl <snapcast@badaix.de>  Sun, 05 Feb 2023 00:13:37 +0200_

## Version 0.26.0

### Features

- Client: Disconnect from pulse when no audio is available (Issue #927, PR #931)
- Server: New Metadata API for audio streams (Issue #803, #953)
- Server: New Control API for audio streams (Issue #954)
- Server: Lowered minimum buffer from 400ms to 20ms (Issue #329)

### Bugfixes

- Server: systemd.unit starts server after network-online (Issue #950)

### General

- Update documentation (Issue #804, PR #945, PR #951)
- Snapweb: Update to v0.4.0

_Johannes Pohl <snapcast@badaix.de>  Wed, 22 Dec 2021 00:13:37 +0200_

## Version 0.25.0

### Features

- Client: Editable PulseAudio properties, e.g. media.role=music (Issue #829)
- Server: Configurable amplitute for silence detection in alsa stream (Issue #846)

### Bugfixes

- Client: Fix crash on Windows when system volume changes (PR #838)
- Client: Removed a log message to stdout for file player backend (Issue #681)
- Server: Fix percent-decoding for stream URIs (Issue #850)
- Server: Fix double quotes in Airplay device names (Issue #851)
- Server: Fix crash when feeding a 16 bit signal into 24 bit flac (Issue #866)  

### General

- Server: less verbose librespot logging (Issue #874)
- Snapweb: Update to v0.3.0
- Add unit tests to the project

_Johannes Pohl <snapcast@badaix.de>  Sat, 15 May 2021 00:13:37 +0200_

## Version 0.24.0

### Features

- Client: Configurable server for Pulseaudio backend (Issue #779)

### Bugfixes

- Client: Fix dropouts in alsa player backend (Issue #774)
- Client: Fix alsa player volume resetting to max (Issue #735)  
- Client: Fix noise while muted for Pulseaudio (Issue #785)
- Client: Android support for opus readded (Issue #789)
- Client: Fix host id for MacBook Pro (later 2016) (Issue #807)

### General

- Snapweb: Update to v0.2.0
- Remove submodules with external libs from the git repository
- Write version and revision (git sha) to log
- Add documentation to the default files (Issue #791)

_Johannes Pohl <snapcast@badaix.de>  Sat, 27 Feb 2021 00:13:37 +0200_

## Version 0.23.0

### Features

- Client: Add PulseAudio player backend (Issue #722)
- Client: Configurable buffer time for alsa and pulse players
- Server: If docroot is not configured, a default page is served (Issue #711)
- Server: airplay source supports "password" parameter (Issue #754)

### Bugfixes

- Server: airplay source deletes Shairport's meta pipe on exit (Issue #672)
- Server: alsa source will not send silece when going idle (Issue #729)
- Server: pipe source will not send silence after 3h idle (Issue #741)
- Server: Fix build error on FreeBSD (Issue #752)
- Client: "make install" will set correct user/group for snapclient (Issue #728)
- Client: Fix printing UTF-8 device names on Windows (Issue #732)
- Client: Fix stuttering on alsa player backend (Issue #722, #727)
- Client: Terminate if host is not configured and mDNS is unavailable

### General

- Server: Change librespot parameter "killall" default to false (Issue #746, #724)
- Client: Android uses performance mode "none" to allow effects (Issue #766)
- Snapweb: Update to v0.1.0
- Build: Update CMakeLists.txt to build Snapclient on Android

_Johannes Pohl <snapcast@badaix.de>  Sun, 10 Jan 2021 00:13:37 +0200_

## Version 0.22.0

### Features

- Server: Add Meta stream source (Issue #402, #569, #666)
- Client: Add file audio backend (Issue #681)

### Bugfixes

- Add missing define for alsa stream to makefile (Issue #692)
- Fix playback when plugging the headset on Android (Issue #699)
- Server discards old chunks if not consumed (Issue #708)

### General

- Less verbose logging during pipe reconnects (Issue #696)
- Add null encoder for streams used only as input for meta streams
- Snapweb: Change latency range to [-10s, 10s] (Issue #695)
- Update Snapweb, including PR #11, #12, #13, Issues #16, #17

_Johannes Pohl <snapcast@badaix.de>  Thu, 15 Oct 2020 00:13:37 +0200_

## Version 0.21.0

### Features

- Server: Support for WebSocket streaming clients
- Server: Install Snapweb web client (Issue #579)
- Server: Resample input to 48000:16:2 when using opus codec
- Server: Add Alsa stream source

### Bugfixes

- make install will setup the snapserver home dir (Issue #643)
- Client retries to open a blocked alsa device (Issue #652)

### General

- debian package generation switched from make to CMake buildsystem
- Reintroduce MACOS define, hopefully not breaking anything on macOS
- Snapcast uses GitHub actions for automated CI/CD
- CMake installs man files (Issue #507)
- Update documentation (Issue #615, #617)

_Johannes Pohl <snapcast@badaix.de>  Sun, 13 Sep 2020 00:13:37 +0200_

## Version 0.20.0

### Features

- Client: Windows support (Issue #24)
- Client: add hardware mixer (Issue #318)
- Client: add "script" and "none" mixer (Issue #302)
- Client: add sharingmode for audio device (if supported)
- Logging: configurable sink and filters (Issue #30, #561, #122, #559)
- Librespot: add option "disable-audio-cache=[false|true]"

### Bugfixes

- Fix build failure on FreeBSD (Issue #565)
- Fix calling lsb_release multiple times (Issue #470)
- Client: high CPU load and crash during playback (Issue #609, #628)
- Client: improved handling of USB audio disconnects (Issue #64)
- Client: latency is forgotten (Issue #476, #588, Snapdroid #11)
- Client: fix segfault on mac when playback is paused (Issue #560)
- Client: fix bonjour on mac reports empty IP (Issue #632)
- Client: fix buzzing tone on Android (Issue #23, #24)
- Server: fix crash if client disconnects during connect (Issue #639)
- Server: fix reading metadata from shairport-sync (Issue #624)
- Server: fix crash on FreeBSD if settings.json is empty (Issue #620)
- Server: fix warning about unknown command line options (Issue #635)
- Readme: openWrt documentation (Issue #633)
- Fix setting the daemon's process priority (PR #448)

### General

- Client: use less threads and thus less ressources
- Update links to xiph externals (Issue #637, PR #616)

_Johannes Pohl <snapcast@badaix.de>  Sat, 13 Jun 2020 00:13:37 +0200_

## Version 0.19.0

### Features

- Option to not kill all running librespot instances (PR #539)
- Add Airplay cover art to metadata (PR #543)
- Anroid: add support for Oboe audio backend
- Server: configurable PID file (Issue #554)
- Server: configurable persistant storage directory (Issue #554)
- Server: config file options can be overwritten on command line
- Client: PCM stream can be resampled using the "--sampleformat" option
- Librespot: add option "autoplay=[false|true]"

### Bugfixes

- Fix Airplay metadata, port selection and device names (PR #537)
- Fix cmake build when libatomic is needed (PR #540)
- Control: fix random crash (PR #543)

### General

- ALSA: improved latency estimation for better sync
- Improved audio synchronization
- Faster initial sync after client start and reconnect
- Less playback tempo adaptions and jitter (Issue #525)
- Playback is robust against system time changes (Issue #522)
- Less "resyncs" in stream reader that were causing audio dropouts
- Control: quicker response to group volume changes
- Server uses less memory when sending PCM data to a stalled connection

_Johannes Pohl <snapcast@badaix.de>  Sat, 14 Mar 2020 00:13:37 +0200_

## Version 0.18.1

### Bugfixes

- Fix random server crash or deadlock during stream client disconnect
- Fix random server crash or deadlock during control client disconnect
- Fix airplay stream buffer allocation (PR #536)

_Johannes Pohl <snapcast@badaix.de>  Tue, 28 Jan 2020 00:13:37 +0200_

## Version 0.18.0

### Features

- Add TCP stream reader
- Configurable number of server worker threads

### Bugfixes

- Client: fix hostname reporting on Android
- Fix some small memory leaks
- Fix Librespot stream causing zombie processes (Issue #530)
- Process stream watchdog is configurable (Issue #517)
- Fix Makefile for macOS (Issues #510, #514)

### General

- Refactored stream readers
- Server can run on a single thread

_Johannes Pohl <snapcast@badaix.de>  Wed, 22 Jan 2020 00:13:37 +0200_

## Version 0.17.1

### Bugfixes

- Fix compile error if u_char is not defined (Issue #506)
- Fix error "exception unknown codec ogg" (Issue #504)
- Fix random crash during client disconnect

_Johannes Pohl <snapcast@badaix.de>  Sat, 23 Nov 2019 00:13:37 +0200_

## Version 0.17.0

### Features

- Support for Opus low-latency codec (PR #4)

### Bugfixes

- CMake: fix check for libatomic (Issue #490, PR #494)
- WebUI: interface.html uses the server's IP for the websocket connection
- Fix warnings (Issue #484)
- Fix lock order inversions and data races identified by thread sanitizer
- Makefiles: fix install targets (PR #493)
- Makefiles: LDFLAGS are added from environment (PR #492)
- CMake: required Boost version is raised to 1.70 (Issue #488)
- Fix crash in websocket server

### General

- Stream server uses less threads (one in total, instead of 1+2n)
- Changing group volume is much more responsive for larger groups
- Unknown snapserver.conf options are logged as warning (Issue #487)
- debian scripts: change usernames back to snapclient and snapserver

_Johannes Pohl <snapcast@badaix.de>  Wed, 20 Nov 2019 00:13:37 +0200_

## Version 0.16.0

### Features

- Control server: websocket support for JSON RPC
- Control server: simple webserver integrated to host web UIs
- Control server: bind-to addresses are configurable
- Control server: streams can be added and Removed (PR #443)
- Control server: group names can be changed (PR #467)
- Librespot: add onevent parameter (PR #465)

### Bugfixes

- Fix build on macOS (Issue #474)

### General

- Control server uses less threads (one in total, instead of 1+2n)
- Snapserver: Configuration is moved into a file
- Removed submodules "popl" and "aixlog" to ease build
- Snapcast depends on boost::asio and boost::beast (header only)
- Tidy up code base
- Makefile doesn't statically link libgcc and libstdc++
- debian scripts: change usernames to \_snapclient and \_snapserver

_Johannes Pohl <snapcast@badaix.de>  Sat, 13 Oct 2019 00:13:37 +0200_

## Version 0.15.0

### Bugfixes

- Snapserver: fix occasional deadlock
- Snapclient: make systemd dependeny to avahi-daemon optional
- cmake: fix build on FreeBSD

### General

- additional linker flags "ADD_LDFLAGS" can be passed to makefile
- update man pages, fix lintian warnings
- Support Android NDK r17

_Johannes Pohl <snapcast@badaix.de>  Sat, 07 Jul 2018 00:13:37 +0200_

## Version 0.14.0

### Features

- Snapserver supports IPv4v6 dual stack and IPv4 + IPv6

### Bugfixes

- cmake: fix check for big endian (Issue #367)
- cmake: fix linking against libatomic (PR #368)
- Snapclient compiles with Android NDK API level 16 (Issue #365)
- Fix compilation errors on FreeBSD (Issue #374, PR #375)

### General

- cmake: make dependency on avahi optional (PR #378)
- cmake: Options to build snapserver and snapclient
- cmake: works on FreeBSD
- Update external libs (JSON for modern C++, ASIO, AixLog)
- Restructured source tree
- Moved Android app into seperate project [snapdroid](https://github.com/snapcast/snapdroid)

_Johannes Pohl <snapcast@badaix.de>  Fri, 27 Apr 2018 00:13:37 +0200_

## Version 0.13.0

### Features

- Support "volume" parameter for Librespot (PR #273)
- Add support for metatags (PR #319)

### Bugfixes

- Fix overflow in timesync when the system time is many years off
- Zeroconf works with IPv6
- Snapclient unit file depends on avahi-daemon.service (PR #348)

### General

- Drop dependency to external "jsonrpc++"
- Move OpenWrt and Buildroot support into separate project "[SnapOS](https://github.com/snapcast/snapos)"
- Add CMake support (not fully replacing Make yet) (PR #212)
- Remove MIPS support for Android (deprecated by Google)
- Use MAC address as default client id (override with "--hostID")

_Johannes Pohl <snapcast@badaix.de>  Tue, 04 Mar 2018 00:13:37 +0200_

## Version 0.12.0

### Features

- Support for IPv6 (PR #273, #279)
- Spotify plugin: onstart and onstop parameter (PR #225)
- Snapclient: configurable client id (Issue #249)
- Android: Snapclient support for ARM, MIPS and X86
- Snapserver: Play some silence before going idle (PR #284)

### Bugfixes

- Fix linker error (Issue #255, #274)
- Snapclient: more reliable unique client id (Issue #249, #246)
- Snapserver: fix config file permissions (Issue #251)
- Snapserver: fix crash on `bye` from control client (Issue #238)
- Snapserver: fix crash on port scan (Issue #267)
- Snapserver: fix crash when a malformed message is received (Issue #264)
  
### General

- Improved logging: Use `--debug` for debug logging
- Log to file: Use `--debug=<filename>`
- Improved exception handling and error logging (Issue #276)
- Android: update to NDK r16 and clang++
- hide spotify credentials in json control message (Issue #282)

_Johannes Pohl <snapcast@badaix.de>  Tue, 17 Oct 2017 00:13:37 +0200_

## Version 0.11.1

### Bugfixes

- Snapserver produces high CPU load on some systems (Issue #174)
- Snapserver compile error on FreeBSD

### General

- Updated Markdown files (PR #216, #218)

_Johannes Pohl <snapcast@badaix.de>  Tue, 21 Mar 2017 00:13:37 +0200_

## Version 0.11.0

### Features

- Don't send audio to muted clients (Issue #109, #150)
- Snapclient multi-instance support (Issue #73)
- daemon can run as different user (default: snapclient, Issue #89)
- Spotify plugin does not require username and password (PR #181)
- Spotify plugin is compatible to librespot's pipe backend (PR #158)
- Clients are organized in Groups
- JSON RPC API: Support batch requests

### Bugfixes

- Compilation error on recent GCC versions (Issues #146, #170)
- Crash when frequently connecting to the control port (Issue #200)
- Snapcast App crashes on Android 4.x (Issue #207)
- Resync issue on macOS (Issue #156)
- Id in JSON RPC API can be String, Number or NULL (Issue #161)
- Use "which" instead of "whereis" to find binaries (PR #196, Issue #185)
- Compiles on lede (Issue #203)

### General

- JSON RPC API is versionized (current version is 2.0.0)
- Restructured Android App to support Groups

_Johannes Pohl <snapcast@badaix.de>  Thu, 16 Mar 2017 00:13:37 +0200_

## Version 0.11.0-beta-1

### Features

- Snapclient multi-instance support (Issue #73)
- daemon can run as different user (default: snapclient, Issue #89)
- Spotify plugin does not require username and password (PR #181)
- Spotify plugin is compatible to librespot's pipe backend (PR #158)
- Clients are organized in Groups
- JSON RPC API: Support batch requests

### Bugfixes

- Resync issue on macOS (Issue #156)
- Id in JSON RPC API can be String, Number or NULL (Issue #161)
- Use "which" instead of "whereis" to find binaries (PR #196, Issue #185)
- Compiles on lede (Issue #203)

### General

- JSON RPC API is versionized (current version is 2.0.0)
- Restructured Android App to support Groups

_Johannes Pohl <snapcast@badaix.de>  Sat, 04 Mar 2017 00:13:37 +0200_

## Version 0.10.0

### Features

- Added support [process](https://github.com/snapcast/snapcast/blob/master/docs/player_setup.md#process) streams:  
  Snapserver starts a process and reads PCM data from stdout
- Specialized versions for [Spotify](https://github.com/snapcast/snapcast/blob/master/docs/player_setup.md#spotify) and [AirPlay](https://github.com/snapcast/snapcast/blob/master/docs/player_setup.md#airplay)

### Bugfixes

- Fixed crash during server shutdown
- Fixed Makefile for FreeBSD
- Fixed building of dpk (unsigned .changes file)

### General

- Speed up client and server shutdown

_Johannes Pohl <snapcast@badaix.de>  Wed, 16 Nov 2016 00:13:37 +0200_

## Version 0.9.0

### Features

- Added (experimental) support for macOS (make TARGET=MACOS)

### Bugfixes

- Android client: Fixed crash on Nougat (Issue #97)
- Fixed FreeBSD compile error for Snapserver (Issue #107)
- Snapserver randomly dropped JSON control messages
- Long command line options (like `--sampleformat`) didn't work on some systems (Issue #103)

### General

- Updated Android NDK to revision 13

_Johannes Pohl <snapcast@badaix.de>  Sat, 22 Oct 2016 00:13:37 +0200_

## Version 0.8.0

### Features

- Added support for FreeBSD (Issue #67)
- Android client: Added Japanese and German translation
- Android client: Added support for ogg (Issue #83)

### Bugfixes

- OpenWRT: makefile automatically sets correct endian (Issue #91)

_Johannes Pohl <snapcast@badaix.de>  Sun, 24 Jul 2016 00:13:37 +0200_

## Version 0.7.0

### Features

- Support for HiRes audio (e.g. 96000:24:2) (Issue #13)
  - Bitdepth must be one of 8, 16, 24 (=24 bit padded to 32) or 32
- Auto start option for Android (Issue #49)
- Creation mode for the fifo can be configured (Issue #52)
  - "-s pipe:///tmp/snapfifo?mode=[read|create]"

### Bugfixes

- Server was sometimes crashing during shutdown
- Exceptions were not properly logged (e.g. unsupported sample rates)
- Fixed default sound card detection on OpenWrt

_Johannes Pohl <snapcast@badaix.de>  Sat, 07 May 2016 00:13:37 +0200_

## Version 0.6.0

### Features

- Port to OpenWrt (Issue #18)

### Bugfixes

- Android client: fixed crash if more than two streams are active (Issue #47)

### General

- Support Tremor, an integer only Ogg-Vorbis implementation
- Endian-independent code (Issue #18)
- Cleaned up build process

_Johannes Pohl <snapcast@badaix.de>  Sun, 10 Apr 2016 00:02:00 +0200_

## Version 0.5.0

### Features

- Android client: Fast switching of clients between streams

### Bugfixes

- Server: Fixed reading of server.json config file

### General

- Source code cleanups

_Johannes Pohl <snapcast@badaix.de>  Fri, 25 Mar 2016 00:02:00 +0200_

## Version 0.4.1

### General

- Debian packages (.deb) are linked statically against libgcc and libstdc++ to improve compatibility

_Johannes Pohl <snapcast@badaix.de>  Sat, 12 Mar 2016 12:00:00 +0200_

## Version 0.5.0-beta-2

### Features

- Remote control API (JSON)
  - Added version information
  - Stream playing state (unknown, idle, playing, inactive) (Issue #34)
- Android client: manually configure snapserver host name
- Android client compatibility improved: armeabi and armeabi-v7 binaries
- Android client: configurable latency
- Improved compatibility to Mopidy (GStreamer) (Issue #23)

### Bugfixes

- Android client: fixed "hide offline" on start
- Store config in /var/lib/snapcast/ when running as daemon (Issue #33)

### General

- README.md: Added resampling command to the Mopidy section (Issue #32)

_Johannes Pohl <snapcast@badaix.de>  Wed, 09 Mar 2016 00:02:00 +0200_

## Version 0.5.0-beta-1

### Features

- Remote control API (JSON)
  - Get server status, get streams, get active clients, ...
  - Assign volume, assign stream, rename client, ...
- Android port of the Snapclient with a remote control app (requires API level 16, Android 4.1)
- Multiple streams ("zones") can be configured using `-s, --stream`  
  The stream is configured by an URI: path, name, codec, sample format, ...  
  E.g. `pipe:///tmp/snapfifo?name=Radio&sampleformat=48000:16:2&codec=flac`
  or `file:///home/user/some_pcm_file.wav?name=file`
- Added .default file for the service in `/etc/default/snapserver` and `/etc/default/snapclient`.  
  Default program options should be configured here (e.g. streams)

### Bugfixes

- Pipe reader recovers if the pipe has been reopened

### General

- SnapCast is renamed to Snapcast
  - SnapClient => Snapclient
  - SnapServer => Snapserver
- Changed default sample rate to 48kHz. The sample rate can be configured per stream `-s "pipe:///tmp/snapfifo?name=default&sampleformat=44100:16:2`. The default can be changed with `--sampleformat 44100:16:2`
- Snapcast protocol:  
  Less messaging: SampleFormat, Command, Ack, String, not yet final
- Removed dependency to boost

_Johannes Pohl <snapcast@badaix.de>  Tue, 09 Feb 2016 13:25:00 +0200_

## Version 0.4.0

### Features

- Debian packages (.deb) for amd64 and armhf
- Added man pages

### Bugfixes

- Snapserver and Snapclient are started as daemon on systemd systems (e.g. ARCH, Debian Jessie)

### General

- Snapserver is started with normal process priority (changed nice from -3 to 0)

_Johannes Pohl <snapcast@badaix.de>  Mon, 28 Dec 2015 12:00:00 +0200_

## Version 0.3.4

### Bugfixes

- Fix synchronization bug in FLAC decoder that could cause audible dropouts

_Johannes Pohl <snapcast@badaix.de>  Wed, 23 Dec 2015 12:00:00 +0200_

## Version 0.3.3

### Bugfixes

- Fix Segfault when ALSA device has no description

_Johannes Pohl <snapcast@badaix.de>  Sun, 15 Nov 2015 12:00:00 +0200_

## Version 0.3.2

### General

- Makefile uses CXX instead of CC to invoke the c++ compiler

### Bugfixes

- Time calculation for PCM chunk play-out was wrong on some gcc versions

_Johannes Pohl <snapcast@badaix.de>  Wed, 30 Sep 2015 12:00:00 +0200_

## Version 0.3.1

### General

- Improved stability over WiFi by avoiding simultaneous reads/writes on the socket connection

### Bugfixes

- Fixed a bug in avahi browser

_Johannes Pohl <snapcast@badaix.de>  Wed, 26 Aug 2015 12:00:00 +0200_

## Version 0.3.0

### Features

- Configurable codec options. Run `snapserver -c [flac|ogg|pcm]:?` to get supported options for the codec
- Configurable buffer size for the pipe reader (default 20ms, was 50ms before)
- Process priority can be changed as argument to the daemon option `-d<prio>`. Default priority is -3

### Bugfixes

- Fixed deadlock in logger
- Fixed occasional timeouts for client to server requests (e.g. time sync commands)
- Client didn't connect to a local server if the loopback device is the only device with an address

### General

- Code clean up
- Refactored encoding for lower latency

_Johannes Pohl <snapcast@badaix.de>  Sun, 16 Aug 2015 19:25:51 +0100_

## Version 0.2.1

### Features

- Arch Linux compatibility

_Johannes Pohl <snapcast@badaix.de>  Fri, 24 Jul 2015 15:47:00 +0100_
