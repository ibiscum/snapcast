# Running Snapclient as a systemd service

This guide explains how to run Snapclient as a persistent Linux system service.

## 1) Configure Snapclient options

Package installs use the systemd unit `snapclient.service` with:

- `EnvironmentFile=-/etc/default/snapclient`
- `ExecStart=/usr/bin/snapclient --logsink=system $SNAPCLIENT_OPTS`

Set your runtime options in `/etc/default/snapclient`:

```ini
SNAPCLIENT_OPTS="tcp://snapserver.local --player alsa --soundcard default"
```

Example for PipeWire:

```ini
SNAPCLIENT_OPTS="tcp://snapserver.local --player pipewire --soundcard alsa_output.pci-0000_00_1f.3.analog-stereo"
```

Notes:

- Prefer the URL argument (`tcp://...`, `ws://...`, `wss://...`) instead of deprecated `--host` / `--port`.
- List playback devices with:

  ```bash
  snapclient --player alsa -l
  snapclient --player pipewire -l
  ```

## 2) Enable and start the service

```bash
sudo systemctl enable --now snapclient
```

Check status:

```bash
systemctl status snapclient
```

View logs:

```bash
journalctl -u snapclient -f
```

## 3) Apply configuration changes

After editing `/etc/default/snapclient`, restart Snapclient:

```bash
sudo systemctl restart snapclient
```

## 4) Optional: override unit settings

Use a systemd drop-in to change unit settings without editing packaged files:

```bash
sudo systemctl edit snapclient
```

Example override:

```ini
[Service]
Restart=always
RestartSec=2
```

Apply and restart:

```bash
sudo systemctl daemon-reload
sudo systemctl restart snapclient
```

## Troubleshooting

- **Service starts but no sound**
  - Verify backend/device values in `SNAPCLIENT_OPTS`.
  - Test manually with the same arguments:
    `snapclient tcp://snapserver.local --player alsa --soundcard default`.
- **Audio device access errors**
  - Check if the service user has permission to access audio devices.
- **Connection errors**
  - Confirm Snapserver is reachable from the client host and URL/port are correct.
