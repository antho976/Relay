kill $SRV 2>/dev/null; python3 "$LEAF/tools/perf/gql_batch.py" "$LEAF/native/crates/leaf-server/src/suwa.rs" 7 $SUWA >> "$LEAF/../../outputs/leaf-2026-11-28/runs/fixes/gql-batch.jsonl"
