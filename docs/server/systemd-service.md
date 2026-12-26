# Running Snapserver as a systemd service

This guide explains how to run Snapserver as a persistent Linux system service.

## 1) Configure Snapserver options

Package installs use the systemd unit `snapserver.service` with:

- `EnvironmentFile=-/etc/default/snapserver`
- `ExecStart=/usr/bin/snapserver --logging.sink=system --server.datadir=${HOME} $SNAPSERVER_OPTS`

Set runtime options in `/etc/default/snapserver`:

```ini
SNAPSERVER_OPTS="--stream.source=pipe:///tmp/snapfifo?name=default"
```

## 2) Enable and start the service

```bash
sudo systemctl enable --now snapserver
```

Check status:

```bash
systemctl status snapserver
```

View logs:

```bash
journalctl -u snapserver -f
```

## 3) Sequence, dependencies, and service priority

The packaged unit already defines baseline startup ordering:

- `Wants=avahi-daemon.service`
- `After=network-online.target time-sync.target avahi-daemon.service`

This means Snapserver starts only after network/time are up, and prefers Avahi for mDNS service advertisement.

If Snapserver depends on other local source services (for example `mpd.service`, `librespot.service`, or a custom FIFO producer), add explicit ordering in a drop-in:

```bash
sudo systemctl edit snapserver
```

```ini
[Unit]
Wants=mpd.service
After=mpd.service
```

If Snapclient runs on the same host and should come up after Snapserver, add this on the Snapclient side:

```ini
[Unit]
Wants=snapserver.service
After=snapserver.service
```

When host resources are constrained and you need to adjust runtime priority, use a service override:

```ini
[Service]
Nice=-5
IOSchedulingClass=realtime
IOSchedulingPriority=2
```

Apply changes:

```bash
sudo systemctl daemon-reload
sudo systemctl restart snapserver
```

## 4) Apply configuration changes

After editing `/etc/default/snapserver`, restart Snapserver:

```bash
sudo systemctl restart snapserver
```

## Troubleshooting

- **Service starts but clients do not connect**
  - Verify Snapserver is listening on expected interfaces/ports.
  - Check firewall rules on the server host.
- **Startup order issues with source services**
  - Confirm required services are enabled and active.
  - Add `Wants=`/`After=` entries for all source-producing services.
- **mDNS discovery not working**
  - Verify `avahi-daemon.service` is running.
  - If Avahi is intentionally disabled, connect Snapclients with an explicit Snapserver URL.