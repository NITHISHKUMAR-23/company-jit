#!/usr/bin/env bash
# Start one simple_camera.py window per connected camera, whatever links they use.
# Argus numbers cameras 0..N-1 in link order (needs devname = sensor label).
cd "$(dirname "$0")" || exit 1
./triple.sh || exit 1
N=$(media-ctl -p | grep -c "subtype Sensor")
echo "run_demo.sh: $N camera(s) connected"
[ "$N" -gt 2 ] && echo "run_demo.sh: $N cameras share 5 Gbps of CSI bandwidth: keep each at 1080p or below"
for ((id = 0; id < N; id++)); do
    python3 simple_camera.py "$id" &
done
wait
