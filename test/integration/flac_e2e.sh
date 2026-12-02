#!/usr/bin/env bash
set -euo pipefail

snapserver_bin="${SNAPSERVER_BIN:-/opt/data/snapcast/bin/snapserver}"
snapclient_bin="${SNAPCLIENT_BIN:-/opt/data/snapcast/bin/snapclient}"

tmp_dir="$(mktemp -d)"
stream_port="$((18000 + RANDOM % 1000))"
fifo_path="$tmp_dir/in.fifo"
marker_path="$tmp_dir/marker.pcm"
output_path="$tmp_dir/out.pcm"
server_config="$tmp_dir/snapserver.conf"
server_log="$tmp_dir/snapserver.log"
client_log="$tmp_dir/snapclient.log"

server_pid=""
client_pid=""
producer_pid=""

log() {
    echo "[$(date -u +'%Y-%m-%dT%H:%M:%SZ')] [flac_e2e] $*"
}

cleanup() {
    local rc=$?
    set +e

    log "Cleanup (rc=$rc)"

    if [[ -n "$producer_pid" ]]; then
        log "Stopping producer pid=$producer_pid"
        kill "$producer_pid" 2>/dev/null || true
        wait "$producer_pid" 2>/dev/null || true
    fi
    if [[ -n "$client_pid" ]]; then
        log "Stopping snapclient pid=$client_pid"
        kill "$client_pid" 2>/dev/null || true
        wait "$client_pid" 2>/dev/null || true
    fi
    if [[ -n "$server_pid" ]]; then
        log "Stopping snapserver pid=$server_pid"
        kill "$server_pid" 2>/dev/null || true
        wait "$server_pid" 2>/dev/null || true
    fi

    if [[ "$rc" -ne 0 ]]; then
        log "Failure detected, dumping logs"
        echo "---- snapserver log ----" >&2
        [[ -f "$server_log" ]] && tail -n 200 "$server_log" >&2 || true
        echo "---- snapclient log ----" >&2
        [[ -f "$client_log" ]] && tail -n 200 "$client_log" >&2 || true
    fi

    rm -rf "$tmp_dir"
}
trap cleanup EXIT

log "Creating FIFO: $fifo_path"
mkfifo "$fifo_path"

log "Generating deterministic PCM marker: $marker_path"
perl -e '
  open my $fh, ">:raw", $ARGV[0] or die $!;
  for my $i (0..4095) {
    my $v = ($i * 37) % 32768;
    print $fh pack("s<", $v), pack("s<", -$v);
  }
' "$marker_path"

cat >"$server_config" <<EOF
[stream]
source = pipe://$fifo_path?name=ci-flac&sampleformat=48000:16:2&codec=flac&chunk_ms=20
EOF

log "Starting snapserver on tcp-streaming port $stream_port"
"$snapserver_bin" -c "$server_config" \
    --server.datadir="$tmp_dir/data" \
    --server.mdns_enabled=0 \
    --http.enabled=0 \
    --tcp-control.enabled=0 \
    --tcp-streaming.port="$stream_port" \
    --logsink=stderr \
    --logfilter='*:info' >"$server_log" 2>&1 &
server_pid=$!
log "snapserver pid=$server_pid"

sleep 1

log "Starting snapclient with file player output: $output_path"
"$snapclient_bin" "tcp://127.0.0.1:$stream_port" \
    --player "file:filename=$output_path,mode=w" \
    --logsink=stderr \
    --logfilter='*:info' >"$client_log" 2>&1 &
client_pid=$!
log "snapclient pid=$client_pid"

sleep 1

log "Feeding PCM marker repeatedly into FIFO"
(for _ in $(seq 1 200); do cat "$marker_path"; done) >"$fifo_path" &
producer_pid=$!
log "producer pid=$producer_pid"

log "Waiting for output file to become non-empty"
for _ in $(seq 1 150); do
    if [[ -s "$output_path" ]]; then
        log "Output file has data"
        break
    fi
    sleep 0.1
done

[[ -s "$output_path" ]]

log "Waiting for producer to finish"
wait "$producer_pid"
producer_pid=""

log "Validating marker appears in snapclient output"
perl -e '
  local $/;
  open my $marker_fh, "<:raw", $ARGV[0] or die $!;
  open my $out_fh, "<:raw", $ARGV[1] or die $!;
  my $marker = <$marker_fh>;
  my $out = <$out_fh>;
  exit(index($out, $marker) >= 0 ? 0 : 1);
' "$marker_path" "$output_path"
log "Integration check passed"
