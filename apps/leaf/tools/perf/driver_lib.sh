# Runs inside sandbox.sh: /v1/library before (BASE_BIN) and after (NEW_BIN) on the scaled copies,
# interleaved, each run on a fresh copy. Writes JSON lines to $OUT/library.jsonl.
OUT=${OUT:-$LEAF/../../outputs/leaf-2026-11-28/runs/fixes}; mkdir -p "$OUT"
kill $SRV 2>/dev/null; sleep 1
python3 "$LEAF/tools/perf/suwa_proxy.py" 4568 & PROXY=$!
sleep 1
run() { # bin data tag
  local d="$DEV/run-$(date +%s%N)"; cp -a --reflink=auto "$2" "$d"
  LEAF_BIND=127.0.0.1:4590 SUWAYOMI_URL=http://127.0.0.1:4568 LEAF_DATA=$d LEAF_SOURCES="Asura Scans,MangaDex,Drake Scans" LEAF_TICK_SECS=3600 "$1" > "$d.log" 2>&1 & local pid=$!
  for i in $(seq 1 80); do curl -s -m 1 http://127.0.0.1:4590/v1/status >/dev/null 2>&1 && break; sleep 0.25; done
  sleep ${SETTLE:-12}
  if [ -n "${DUMP:-}" ]; then curl -s -m 60 http://127.0.0.1:4590/v1/library > "$OUT/library-$3.json"; else python3 "$LEAF/tools/perf/lib_lat.py" 4590 ${N:-30} $pid $SUWA "$3" >> "$OUT/library.jsonl"; fi
  kill $pid; wait $pid 2>/dev/null
}
if [ -n "${DUMP:-}" ]; then
  for b in base new; do bin=BASE_BIN; [ $b = new ] && bin=NEW_BIN; run "${!bin}" "$DEV/$DUMP" "$b"; done
else
  for r in 1 2 3; do for data in leaf-data-s165-kv1k leaf-data-s165-kv20k; do
    run "$BASE_BIN" "$DEV/$data" "base:$data"; run "$NEW_BIN" "$DEV/$data" "new:$data"
  done; done
fi
kill $PROXY; echo done
