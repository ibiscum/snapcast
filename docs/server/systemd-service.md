# Snapserver setup

## 1) Moving pipes from `/tmp` to `/run` (MPD + Shairport Sync + Snapserver)

This setup creates persistent runtime paths on boot and uses the existing `audio` group for FIFO access.

### Step 1: Use the existing `audio` group

```bash
getent group audio
```

If the command returns an `audio` group entry, continue.

### Step 2: Add service users to that group

```bash
sudo usermod -aG audio mpd
sudo usermod -aG audio shairport-sync
sudo usermod -aG audio _snapserver
```

### Step 3: Create `/run/snapcast` and FIFOs at boot (tmpfiles)

Create `/etc/tmpfiles.d/snapcast-pipes.conf`:

```ini
d /run/snapcast 0775 root audio -
p /run/snapcast/mpd.fifo 0660 mpd audio -
p /run/snapcast/airplay.fifo 0660 shairport-sync audio -
```

Apply immediately:

```bash
sudo systemd-tmpfiles --create /etc/tmpfiles.d/snapcast-pipes.conf
```

### Step 4: Stop services before cutover

```bash
sudo -A systemctl stop snapserver shairport-sync mpd
```

### Step 5: Point each service to the `/run` pipes

Update `/etc/snapserver.conf`:

```ini
[stream]
source = pipe:///run/snapcast/mpd.fifo?name=MPD&mode=read&sampleformat=48000:24:2&codec=flac
source = pipe:///run/snapcast/airplay.fifo?name=AirPlay&mode=read&sampleformat=48000:32:2&codec=flac
```

Update `/etc/mpd_local.conf`:

```conf
audio_output {
    type            "fifo"
    name            "snapcast"
    path            "/run/snapcast/mpd.fifo"
    format          "48000:24:2"
}
```

Update `/usr/local/etc/shairport-sync.conf`:

```conf
pipe = {
  name = "/run/snapcast/airplay.fifo";
};
```

### Step 6: Ensure services can read/write group-shared FIFOs

Add drop-ins so each service gets `audio` as supplementary group:

```bash
sudo systemctl edit snapserver.service
```

```ini
[Service]
SupplementaryGroups=audio
```

```bash
sudo systemctl edit mpd.service
```

```ini
[Service]
SupplementaryGroups=audio
UMask=0007
```

```bash
sudo systemctl edit shairport-sync.service
```

```ini
[Service]
SupplementaryGroups=audio
UMask=0007
```

`UMask=0007` keeps new files group-accessible and blocks world access.

### Step 7: Add explicit startup ordering for `/run` pipe creation

`systemd-tmpfiles-setup.service` usually runs early at boot, but add explicit unit ordering to guarantee the FIFO paths are prepared before service startup.

For each service (`snapserver.service`, `mpd.service`, `shairport-sync.service`), extend the drop-in with:

```ini
[Unit]
Requires=systemd-tmpfiles-setup.service
After=systemd-tmpfiles-setup.service
```

For `snapserver.service`, also add:

```ini
[Unit]
ConditionPathExists=/run/snapcast/mpd.fifo
ConditionPathExists=/run/snapcast/airplay.fifo
```

For `mpd.service`, add:

```ini
[Unit]
ConditionPathExists=/run/snapcast
```

For `shairport-sync.service`, add:

```ini
[Unit]
ConditionPathExists=/run/snapcast
```

### Step 8: Reload and restart

```bash
sudo systemctl daemon-reload
sudo systemctl restart snapserver mpd shairport-sync
```

### Step 9: Validate ownership and access

```bash
ls -l /run/snapcast
id mpd
id shairport-sync
id _snapserver
```

You should see:

- both FIFOs in group `audio`
- mode `prw-rw----`
- all three service users in group `audio`

### Step 10: Remove legacy `/tmp` FIFOs after successful cutover

Only remove the old FIFOs after Step 9 passes and streams are working.

```bash
sudo rm -f /etc/tmpfiles.d/snapfifo.conf
sudo rm -f /tmp/snapfifo-mpd /tmp/snapfifo-airplay /tmp/snapfifo
```

Optional check:

```bash
ls -l /tmp/snapfifo* /run/snapcast 2>/dev/null
```

If `/tmp/snapfifo-*` reappears, one service still references `/tmp`; re-check:

- `/etc/snapserver.conf`
- `/etc/mpd_local.conf`
- `/usr/local/etc/shairport-sync.conf`


## 2) Active Snapserver systemd unit

Unit file: `/usr/lib/systemd/system/snapserver.service`

```ini
[Unit]
Description=Snapcast server
Wants=network-online.target avahi-daemon.service
After=network-online.target time-sync.target avahi-daemon.service

[Service]
EnvironmentFile=-/etc/default/snapserver
ExecStart=/usr/bin/snapserver --logging.sink=system --server.datadir="${HOME}" $SNAPSERVER_OPTS
User=_snapserver
Group=_snapserver
Restart=on-failure

[Install]
WantedBy=multi-user.target
```

Runtime state:

- Service enabled and active (`running`)
- Effective command currently runs with default options (`SNAPSERVER_OPTS=""`)
- Effective data dir resolves to `/var/lib/snapserver`
- Use a drop-in with `SupplementaryGroups=audio` for shared FIFO access (see section 1, step 6)

## 3) Snapserver configuration

Config file: `/etc/snapserver.conf`

Relevant active sections:

```ini
[http]
doc_root = /usr/share/snapweb

[stream]
source = pipe:///run/snapcast/mpd.fifo?name=MPD&mode=read&sampleformat=48000:24:2&codec=flac
source = pipe:///run/snapcast/airplay.fifo?name=AirPlay&mode=read&sampleformat=48000:32:2&codec=flac
```

Listening ports observed on this host:

- `1704` (audio stream)
- `1705` (TCP JSON-RPC)
- `1780` (HTTP / WebSocket JSON-RPC)

## 4) Pipe sources and producers

### MPD FIFO producer

Config files:

- `/etc/mpd.conf` (includes `mpd_local.conf`)
- `/etc/mpd_local.conf`

Active FIFO output:

```conf
audio_output {
    type            "fifo"
    name            "snapcast"
    path            "/run/snapcast/mpd.fifo"
    format          "48000:24:2"
}
```

Additional MPD bind setting on this host:

```conf
bind_to_address "<lan-ip>"
port "6600"
```

### AirPlay FIFO producer (Shairport Sync)

Config file: `/usr/local/etc/shairport-sync.conf`

Relevant settings:

```conf
general = {
  name = "Snapcast";
  port = 7000;
  output_backend = "pipe";
  mdns_backend = "avahi";
};

pipe = {
  name = "/run/snapcast/airplay.fifo";
};
```

## 5) Pipe files currently present

Observed FIFOs:

- `/run/snapcast/mpd.fifo` (owned by `mpd`, group `audio`)
- `/run/snapcast/airplay.fifo` (owned by `shairport-sync`, group `audio`)
