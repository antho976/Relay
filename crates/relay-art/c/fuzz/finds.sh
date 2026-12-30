#!/usr/bin/env bash
# finds.sh <target> or <target>.<kind> ..: what run.sh found and left in target/fuzz/found, each played once more by the program that found it, and those that end in
# the same place told once, the smallest of them: how many, what it says, where, and its file. What does it no more was mended, or was the machine: it goes.
# 1: something is left. KEEP=1: the smallest of each goes into tests/fuzz/<target> too.
cd "$(dirname "$0")/.." || exit 1
to=$PWD/../target/fuzz; bad=0; ulimit -s 65536 2>/dev/null
for x in "$@"; do
  t=${x%%.*}; run=$to/$x.run; o=$(mktemp -d)
  one() { f=$1; ASAN_OPTIONS=detect_leaks=1:allocator_may_return_null=0 TSAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=print_stacktrace=1 timeout 300 "$2" -timeout=120 -rss_limit_mb=6000 -malloc_limit_mb=3000 "$f" > "$3/$(basename "$f")" 2>&1 && { rm -f "$f" "$3/$(basename "$f")"; }; }
  export -f one
  find "$to/found" -maxdepth 1 -type f \( -name "$x-crash-*" -o -name "$x-oom-*" -o -name "$x-timeout-*" -o -name "$x-leak-*" \) | xargs -r -P"${JOBS:-3}" -I{} bash -c 'one "$@"' _ {} "$run" "$o"
  for f in "$o"/*; do [ -e "$f" ] || continue
    # What it says without its numbers, and the first places of ours under it.
    say=$(grep -m1 -E 'ERROR: |WARNING: [MT][a-z]*Sanitizer|runtime error|relay-art, C|place [0-9]+ of a list' "$f" | sed -E 's/==[0-9]+==//;s/0x[0-9a-f]+/N/g;s/[0-9]{3,}/N/g' | cut -c1-140)
    at=$(grep -oE 'in [a-z_0-9]+ [^ ]*/c/[a-z0-9_]+/[a-z0-9_]+\.[ch]:[0-9]+' "$f" | grep -vE ' in? ?(give_up|out_of_list|mem_|share|pieces)' | sed -E 's|in ([a-z_0-9]+) .*/c/(\./)?|\1 |' | grep -vE '^(give_up|out_of_list|mem_[a-z]*|share|pieces) ' | head -${DEEP:-2} | paste -sd'<')
    printf '%s\t%s\t%s\n' "$(stat -c %s "$to/found/$(basename "$f")")" "$say | $at" "$(basename "$f")"
  done | sort -n > "$o/all.txt"
  n=0; while IFS=$'\t' read -r size what file; do
    grep -qxF "$what" "$o/told" 2>/dev/null && continue
    echo "$what" >> "$o/told"; n=$((n+1)); bad=1
    echo "FOUND $x, $(cut -f2 "$o/all.txt" | grep -cxF "$what") times: $what"; echo "     found/$file, $size bytes"
    if [ -n "$KEEP" ]; then mkdir -p "../tests/fuzz/$t"; k=$(sha256sum < "$to/found/$file" | cut -c1-12); cp "$to/found/$file" "../tests/fuzz/$t/$k"; echo "     tests/fuzz/$t/$k"; fi
  done < "$o/all.txt"
  echo "$x: $n different finds$(grep -oE '^#[0-9]+: cov: [0-9]+ ft: [0-9]+ corp: [0-9]+ exec/s:? [0-9]+' "$to/$x.log" 2>/dev/null | tail -1 | sed 's/^/, /')"
  rm -rf "$o"
done
exit $bad
