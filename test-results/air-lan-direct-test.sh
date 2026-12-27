#!/bin/bash
# Direct aircraft LAN validation: real host+client instances exchange state,
# then a crafted authoritative hit packet proves owner-side shield damage.
cd "$(dirname "$0")/.." || exit 1
bin=build-release-mac/WarChaos
rm -f test-results/airhost-direct.out test-results/airclient-direct.out
"$bin" --host --hidden --aircraft=30 --screenshot=test-results/airhost-direct.png --screenshot-frame=480 > test-results/airhost-direct.out 2>&1 &
hostpid=$!
sleep 2
"$bin" --join=127.0.0.1 --hidden --aircraft=30 --screenshot=test-results/airclient-direct.png --screenshot-frame=480 > test-results/airclient-direct.out 2>&1 &
clientpid=$!
sleep 4
cport=$(lsof -nP -iUDP -a -p "$clientpid" 2>/dev/null | awk '/UDP/ {n=split($9,a,":"); print a[n]; exit}')
echo "hostpid=$hostpid clientpid=$clientpid clientport=${cport:-none}"
if [ -n "${cport:-}" ]; then
python3 - "$cport" <<'PY'
import socket, struct, sys, time
port = int(sys.argv[1])
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
# LanHitPacket (24 bytes): victim netId 2 = the join client, part 1 = fuselage,
# damageSource 1 = bullet (1.0 shield damage each). Three hits: shield 60 -> 57,
# airframe untouched while the shield holds.
for _ in range(3):
    pkt = struct.pack("<BBBBif3f", 5, 2, 1, 0, 1, 1.0, 0.0, 0.0, 0.0)
    sock.sendto(pkt, ('127.0.0.1', port))
    time.sleep(0.15)
PY
fi
wait "$hostpid"; hostrc=$?
wait "$clientpid"; clientrc=$?
echo "hostrc=$hostrc clientrc=$clientrc"
echo '--- harness events ---'
grep 'lan-test' test-results/airhost-direct.out test-results/airclient-direct.out || echo 'no lan-test events captured'
