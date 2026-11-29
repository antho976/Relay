# Scale + profiles. Runs inside sandbox.sh (SERVER_WRAP may put perf around leaf-server).
OUT=${OUT:-$LEAF/../../outputs/leaf-2026-11-28/runs/desktop}; PR=$LEAF/../../outputs/leaf-2026-11-28/runs/profiles
mkdir -p "$OUT" "$PR"; cd "$LEAF/native"; P=./target/release/examples/perf
python3 "$LEAF/tools/perf/gql_lat.py" "$LEAF/native/crates/leaf-server/src/suwa.rs" 100 >> "$OUT/gql.jsonl"
python3 "$LEAF/tools/perf/scale_proxy.py" 165 4581 & PX=$!
sleep 1
S="--server http://127.0.0.1:4581"
for r in $(seq 1 10); do $P cold $S >> "$OUT/scale165-cold.jsonl"; done
W="$OUT/warm165-$(date +%s)"; $P cold $S --data "$W" >/dev/null
for r in $(seq 1 10); do $P cold $S --data "$W" >> "$OUT/scale165-cold-warmcache.jsonl"; done
for pg in home following updates; do for r in $(seq 1 5); do $P list-scroll --page $pg $S --data "$W" >> "$OUT/scale165-scroll-$pg.jsonl"; done; done
for r in $(seq 1 5); do $P space-tabs $S --data "$W" >> "$OUT/scale165-space-tabs.jsonl"; done
# Profiles (release + line tables, user-space cycles, dwarf stacks).
perf record -e cpu-clock:u -F 2000 -o "$PR/app-cold165.data" -- $P cold $S >> "$OUT/prof-runs.jsonl" 2>/dev/null
perf record -e cpu-clock:u -F 1000 -o "$PR/app-following165.data" -- $P list-scroll --page following $S --data "$W" >> "$OUT/prof-runs.jsonl" 2>/dev/null
perf record -e cpu-clock:u -F 1000 -o "$PR/app-reader.data" -- $P reader --id 1 --chapter 0 --secs 15 >> "$OUT/prof-runs.jsonl" 2>/dev/null
# Server under load: /v1/library and a page, 300 each, for the server's profile.
python3 "$LEAF/tools/perf/api_lat.py" 300 profiled >> "$OUT/api.jsonl"
kill $PX
echo done2
