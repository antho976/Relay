# App profiles only (flat, cpu-clock:u). Runs inside sandbox.sh.
OUT=$LEAF/../../outputs/leaf-2026-11-28/runs/desktop; PR=$LEAF/../../outputs/leaf-2026-11-28/runs/profiles
cd "$LEAF/native"; P=$PWD/target/release/examples/perf
python3 "$LEAF/tools/perf/scale_proxy.py" 165 4581 & PX=$!
sleep 1
S="--server http://127.0.0.1:4581"; W="$OUT/warm165-prof-$(date +%s)"
$P cold $S --data "$W" > /dev/null
perf record -e cpu-clock:u -F 999 -o "$PR/app-cold165.data" -- $P cold $S >> "$OUT/prof-runs.jsonl"
perf record -e cpu-clock:u -F 999 -o "$PR/app-following165.data" -- $P list-scroll --page following $S --data "$W" >> "$OUT/prof-runs.jsonl"
perf record -e cpu-clock:u -F 999 -o "$PR/app-home165.data" -- $P list-scroll --page home $S --data "$W" >> "$OUT/prof-runs.jsonl"
perf record -e cpu-clock:u -F 999 -o "$PR/app-reader.data" -- $P reader --id 1 --chapter 0 --secs 15 >> "$OUT/prof-runs.jsonl"
kill $PX
echo done3
