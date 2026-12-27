#!/usr/bin/env bash
# fuzz.sh <folder> <1 JSON | 2 PNG | 3 .glb> [seconds]: libFuzzer on one reader, on one core. What it finds is in <folder>.
set -e
to=$(realpath "$1"); of=$2; long=${3:-600}
cd "$(dirname "$0")/.."
mkdir -p "$to/$of"
base="-std=gnu11 -ffp-contract=off -fno-math-errno -pthread -I. -g"
own="base/safe.c file/*.c other/miniz.c"
clang $base -O1 -fsanitize=address,undefined $own -o "$to/seeds$of" -lm && "$to/seeds$of" seeds "$to" 2>/dev/null || true
clang $base -O2 -DFUZZ="$of" -fsanitize=fuzzer,address,undefined,float-cast-overflow -fno-sanitize-recover=all $own -o "$to/fuzz$of" -lm
cd "$to" && exec "./fuzz$of" -max_total_time="$long" -timeout=20 -rss_limit_mb=3000 -malloc_limit_mb=1200 -max_len=20000 -print_final_stats=1 -artifact_prefix="$to/found$of-" "$of"
