# Snapclient ALSA Dropout Diagnostic Matrix (same-host setup)

Use this 4-run matrix to separate:

- ALSA buffering limits
- source starvation on Snapserver
- client timing/scheduler pressure

This guide assumes Snapserver and Snapclient run on the same machine.

## Preparation

1. Keep one stable audio source playing continuously for all runs.
2. Use the same `--soundcard` in all runs.
3. For each run, collect logs for a fixed window (for example 10 minutes):

```bash
journalctl -u snapclient -u snapserver --since "10 min ago" --no-pager
```

Count these client-side markers:

- `Not enough frames available`
- `Failed to get chunk`
- `XRUN while writing to PCM`
- `No chunk received for 5000ms`

---

## Run 1 (baseline, ALSA defaults)

Set:

```ini
SNAPCLIENT_OPTS="tcp://127.0.0.1 --player alsa --soundcard <your-device>"
```

Restart and observe:

```bash
sudo systemctl restart snapclient
journalctl -u snapclient -f
```

Expected baseline behavior: this reproduces the current issue profile.

---

## Run 2 (ALSA headroom)

Set:

```ini
SNAPCLIENT_OPTS="tcp://127.0.0.1 --player alsa:buffer_time=200,fragments=8 --soundcard <your-device>"
```

Restart and observe as in Run 1.

Interpretation:

- Errors drop strongly or disappear: ALSA buffering was the dominant cause.
- Errors remain similar: continue to Run 3.

---

## Run 3 (timing/scheduler pressure check)

Keep Run 2 buffering and add a systemd override:

```bash
sudo systemctl edit snapclient
```

Add:

```ini
[Service]
CPUSchedulingPolicy=rr
CPUSchedulingPriority=70
Nice=-10
```

Apply and restart:

```bash
sudo systemctl daemon-reload
sudo systemctl restart snapclient
```

Interpretation:

- Clear improvement vs Run 2: timing/scheduler pressure is a major factor.
- No meaningful change vs Run 2: continue to Run 4.

---

## Run 4 (source starvation correlation)

Keep the best client settings from Runs 2/3 and capture both services together:

```bash
journalctl -u snapclient -u snapserver --since "10 min ago" --no-pager
```

Check whether Snapserver logs source interruptions around the same timestamps as client `Failed to get chunk`/`Not enough frames available`.

Interpretation:

- Correlated source interruptions on Snapserver: source starvation is the primary root cause.
- Snapserver source remains clean while client still underruns: client-side audio path (ALSA/timing) is primary.

---

## Quick decision table

| Result pattern | Most likely root cause |
| --- | --- |
| Run 2 fixes most errors | ALSA buffering too tight |
| Run 3 gives major extra gain over Run 2 | timing/scheduler pressure |
| Runs 2/3 help little, Run 4 shows source interruptions | source starvation |
| Runs 2/3 help little, Run 4 source is clean | ALSA/backend/device path issue |

## Cleanup after testing

If you added a systemd override only for diagnostics, remove it:

```bash
sudo rm -f /etc/systemd/system/snapclient.service.d/override.conf
sudo systemctl daemon-reload
sudo systemctl restart snapclient
```
