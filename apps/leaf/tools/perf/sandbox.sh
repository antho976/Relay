#!/usr/bin/env bash
# Leaf perf sandbox: a network namespace with loopback only (nothing reaches a real site), a local
# Suwayomi + leaf-server on apps/leaf/.dev copies, then runs DRIVER (a script) inside. Capped:
#   systemd-run --user --scope -q -p MemoryMax=4G -p MemorySwapMax=0 unshare -rn apps/leaf/tools/perf/sandbox.sh DRIVER
set -euo pipefail
LEAF=$(cd "$(dirname "$0")/../.." && pwd)
DEV=$LEAF/.dev
ip link set lo up
curl -s -m 2 https://example.com >/dev/null 2>&1 && { echo "sandbox: network reachable, refusing"; exit 3; }
mkdir -p "$DEV/logs"
(cd "$DEV/suwayomi" && exec java -Xmx768m -Dsuwayomi.tachidesk.config.server.rootDir="$DEV/suwayomi/data" \
   -Dsuwayomi.tachidesk.config.server.kcefEnabled=false -jar Suwayomi-Server-v2.4.2373.jar) > "$DEV/logs/suwayomi.log" 2>&1 &
SUWA=$!
for i in $(seq 1 120); do curl -s -m 1 http://127.0.0.1:4567/api/v1/settings/about >/dev/null 2>&1 && break; sleep 0.5; done
echo "sandbox: suwayomi up after ~$((i/2))s"
LEAF_DATA=$DEV/leaf-data LEAF_DOWNLOADS="$DEV/suwayomi/data/downloads/mangas" LEAF_SOURCES="Asura Scans,MangaDex,Drake Scans" \
  LEAF_TICK_SECS=${LEAF_TICK_SECS:-3600} ${SERVER_WRAP:-} "$LEAF/native/target/release/leaf-server" > "$DEV/logs/leaf-server.log" 2>&1 &
SRV=$!
for i in $(seq 1 60); do curl -s -m 1 http://127.0.0.1:4580/v1/status >/dev/null 2>&1 && break; sleep 0.25; done
echo "sandbox: leaf-server up"
export SUWA SRV DEV LEAF
set +e
bash "$1"; rc=$?
kill -INT $SRV 2>/dev/null; sleep 2; kill $SRV $SUWA 2>/dev/null; wait 2>/dev/null
exit $rc
