# Runs inside sandbox.sh: the app's fixes, before (BASE_PERF) and after (NEW_PERF), interleaved,
# at 1080 x 2340 (a phone's width) on 165 series (scale_proxy.py). Each binary keeps its own
# warm data folder (covers on disk, as a phone that has opened Leaf before).
OUT=${OUT:-$LEAF/../../outputs/leaf-2026-11-28/runs/fixes}; mkdir -p "$OUT"; cd "$LEAF/native"
python3 "$LEAF/tools/perf/scale_proxy.py" 165 4581 & PX=$!
sleep 1
S="--server http://127.0.0.1:4581 --size 1080x2340"
T=$(date +%s); WB="$OUT/warm-base-$T"; WN="$OUT/warm-new-$T"
$BASE_PERF cold $S --data "$WB" >/dev/null; $NEW_PERF cold $S --data "$WN" >/dev/null
# Following once each so every row's cover is on disk.
$BASE_PERF list-scroll --page following $S --data "$WB" >/dev/null; $NEW_PERF list-scroll --page following $S --data "$WN" >/dev/null
for r in $(seq 1 10); do
  $BASE_PERF cold $S --data "$WB" | sed 's/^{/{"bin":"base",/' >> "$OUT/app-cold.jsonl"
  $NEW_PERF cold $S --data "$WN" | sed 's/^{/{"bin":"new",/' >> "$OUT/app-cold.jsonl"
done
for r in $(seq 1 6); do
  $BASE_PERF list-scroll --page following $S --data "$WB" | sed 's/^{/{"bin":"base",/' >> "$OUT/app-following.jsonl"
  $NEW_PERF list-scroll --page following $S --data "$WN" | sed 's/^{/{"bin":"new",/' >> "$OUT/app-following.jsonl"
done
for r in $(seq 1 5); do
  $BASE_PERF fonts | sed 's/^{/{"bin":"base",/' >> "$OUT/app-fonts.jsonl"
  $NEW_PERF fonts | sed 's/^{/{"bin":"new",/' >> "$OUT/app-fonts.jsonl"
done
kill $PX; echo done-app
