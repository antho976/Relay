# Runs inside sandbox.sh. Writes JSON lines to $OUT.
OUT=${OUT:-$LEAF/../../outputs/leaf-2026-11-28/runs/desktop}
mkdir -p "$OUT"; cd "$LEAF/native"; P=./target/release/examples/perf
cpu() { awk '{print $14+$15}' /proc/$1/stat; }
# Server: the startup pass. CPU of leaf-server and Suwayomi over the first 45 s, endpoint latency during it.
c0=$(cpu $SRV); s0=$(cpu $SUWA)
python3 "$LEAF/tools/perf/api_lat.py" 50 during-startup-pass >> "$OUT/api.jsonl"
sleep 30
echo "{\"server_cpu_ticks_first_~45s\":$(( $(cpu $SRV) - c0 )),\"suwayomi_cpu_ticks\":$(( $(cpu $SUWA) - s0 )),\"clk_tck\":$(getconf CLK_TCK)}" >> "$OUT/server-pass.jsonl"
python3 "$LEAF/tools/perf/api_lat.py" 300 idle >> "$OUT/api.jsonl"
for r in $(seq 1 10); do $P cold >> "$OUT/cold.jsonl"; done
W1="$OUT/warm-data-$(date +%s)"; $P cold --data "$W1" > /dev/null
for r in $(seq 1 10); do $P cold --data "$W1" >> "$OUT/cold-warmcache.jsonl"; done
for r in $(seq 1 10); do $P home-scroll --data "$W1" >> "$OUT/home-scroll.jsonl"; done
for r in $(seq 1 5); do $P home-scroll >> "$OUT/home-scroll-cold.jsonl"; done
for r in $(seq 1 10); do $P space-tabs --data "$W1" >> "$OUT/space-tabs.jsonl"; done
for r in $(seq 1 10); do $P series --data "$W1" >> "$OUT/series.jsonl"; done
for r in $(seq 1 10); do $P search --data "$W1" >> "$OUT/search.jsonl"; done
for r in $(seq 1 10); do $P reader --id 1 --chapter 0 --secs 20 >> "$OUT/reader-cold.jsonl"; done
for r in $(seq 1 5); do $P idle --data "$W1" --secs 30 >> "$OUT/idle.jsonl"; done
echo done
