#!/usr/bin/env bash
# check.sh [folder ..]: strict warnings from two compilers, gcc's analyzer, then each folder's test.c by itself (no Rust round it) under the
# tools that find a read or write outside a list, memory used after it is freed or never freed, memory read before it was written, undefined arithmetic, and
# threads that clash. `fuzz` is a part too: what c/fuzz/run.sh ever found (tests/fuzz), played again under the first two. A test.c says its own runs in lines `// run: <words>` (memory and both compilers), `// threads: <words>`.
# `gme` is gcc's own look at memory: clang keeps a constant list made in a loop for good, gcc does not, and a pointer kept to one is seen by gcc's alone.
# `mem` also looks at every list that grows whether it is in its own memory (base/safe.h, MEM_STRICT).
# `clang` starts every variable full of garbage: what is read before it was written falls over there, or says something else than gcc's does.
# (Where unwritten memory came from: build it once by hand with -fsanitize-memory-track-origins, three times as slow.)
# LONG=<seconds> each run may take, 300 if not said: more of them on a PC that is busy. AT_ONCE=<n> runs at a time, one if not said, each of them five programs:
# some take 6 GB.
# SHARE=1/3: the second third of all the runs, as long as the two others by what each took the last time (seconds.txt; one that is not in it counts as 60), so
# that several machines can share them: 0/3, 1/3 and 2/3 are all of them, each once. The end says how long each run took; seconds.py makes that file of it.
# BUILD="<kinds>" (gcc clang mem gme new thr): builds what those need and tries nothing, so that several machines can share the work (.github/workflows/relay-art.yml).
# BUILT=1: on those machines: what BUILD made of these very files is taken by the lists it left, nothing is read again, and names.sh was run there too.
# Every file of c/ is built for each of the six every time, but what has not changed is taken as it was (kept.sh).
cd "$(dirname "$0")" || exit 1
[ $# = 0 ] && set -- $(for t in */test.c; do dirname "$t"; done) fuzz
fuzz=; [[ " $* " = *" fuzz "* ]] && { fuzz=$(cd fuzz && ls fuzz_*.c | sed 's/^fuzz_//;s/\.c$//' | grep -v '^play$'); set -- $(printf '%s\n' "$@" | grep -vx fuzz); }
# All it writes lies in one folder that goes with it, however it ends; what a check that was killed outright left goes with the next, a day later.
find "${TMPDIR:-/tmp}" -maxdepth 1 -name 'ra-check.*' -user "$(id -u)" -mtime +0 -exec rm -rf {} + 2>/dev/null
o=$(mktemp -d "${TMPDIR:-/tmp}/ra-check.XXXXXX") || exit 1; trap 'rm -rf "$o"' EXIT; trap 'exit 1' HUP INT TERM; bad=0
base="-std=gnu11 -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror -ffp-contract=off -fno-math-errno -pthread -I. -isystem other/webp"
# gcc 15 finds in sound code what gcc 16 does not: its analyzer is not asked.
[ "$(gcc -dumpversion | cut -d. -f1)" -ge 16 ] && analyzer=-fanalyzer || { analyzer=; echo "without the analyzer: it wants gcc 16"; }
declare -A how=(
  [gcc]="gcc $base -O2 $analyzer"
  [clang]="clang $base -O2 -ftrivial-auto-var-init=pattern"
  [mem]="clang $base -O1 -g -DMEM_STRICT -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all"
  [gme]="gcc $base -O1 -g -DMEM_STRICT -fsanitize=address -fsanitize-address-use-after-scope -Wno-error"
  [new]="clang $base -O1 -g -fsanitize=memory -fno-sanitize-recover=all"
  [thr]="clang $base -O1 -g -fsanitize=thread")
# The C++ others wrote, if there is any (other/build.sh), under the checkers too, so that what we hand it is seen.
cpp() { [ -x other/build.sh ] || return 0; case $1 in gcc) other/build.sh g++ -O2;; clang) other/build.sh clang++ -O2;;
  mem) other/build.sh clang++ -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all;; gme) other/build.sh g++ -O1 -g -fsanitize=address;; new) other/build.sh clang++ -O1 -g -fsanitize=memory -fno-sanitize-recover=all;;
  thr) other/build.sh clang++ -O1 -g -fsanitize=thread;; esac; }
ls */*.c | grep -vE '/(test|fuzz)' > "$o/all"
[ -n "$BUILD$BUILT" ] || ./names.sh || bad=1
kept=$(realpath -m "${KEPT:-../target/kept}")
# Which runs: of each folder, in order, `run` or `threads`, its words, and its seconds; of them those whose middle falls in our share; the longest first.
for d in "$@"; do sed -n "s|^// run: |$d\trun\t|p;s|^// threads: |$d\tthreads\t|p" "$d/test.c" | sort -s -t$'\t' -k2,2; done | awk -F'\t' -v share="${SHARE:-0/1}" '
  FNR == NR { took[$2 FS $3 FS $4] = $1; next }
  { k = $1 FS $2 FS $3; s[++n] = k in took ? took[k] : 60; line[n] = $1 FS (++of[$1]) FS $2 FS $3; all += s[n] }
  END { split(share, x, "/"); for (i = 1; i <= n; i++) { if (int((sum + s[i] / 2) / all * x[2]) == x[1]) print s[i] FS line[i]; sum += s[i] } }' seconds.txt - | sort -s -t$'\t' -k1,1rn > "$o/runs"
set -- $(cut -f2 "$o/runs" | sort -u)
[ -z "$SHARE" ] || echo "$(wc -l < "$o/runs") runs of $*"
for k in ${BUILD:-gcc clang mem gme new thr}; do
  if [ -n "$BUILT" ]; then sed "s|^|$kept/|" "$kept/$k.list" > "$o/$k.list" && [ -s "$o/$k.list" ] && x= || { echo "BAD  $k was not built"; echo "NOT CLEAN"; exit 1; }
  else ./kept.sh ${how[$k]} < "$o/all" > "$o/$k.list" 2> "$o/$k.err" && x=$(cpp $k 2>> "$o/$k.err") || { echo "BAD  $k does not build"; grep -m5 -A3 -E 'error|warning' "$o/$k.err"; echo "NOT CLEAN"; exit 1; }; fi
  if [ -n "$BUILD" ]; then
    { sed 's|.*/||' "$o/$k.list"; for f in $x; do cp "$f" "$kept/$k.$(basename "$f")" && echo "$k.$(basename "$f")" || exit 1; done; } > "$kept/$k.list" || exit 1
    echo "ok   $k is built"; continue
  fi
  ar rcsT "$o/$k.a" $(cat "$o/$k.list") $x
  printf '%s\n' "$@" | grep . | xargs -r -P"${JOBS:-6}" -I{} ${how[$k]/-fanalyzer/} {}/test.c "$o/$k.a" -o "$o/{}.$k" -lm || { echo "BAD  a test.c, $k"; echo "NOT CLEAN"; exit 1; }
  # A target may stand in for a function of the library: the first of two is taken.
  [ $k = mem ] || [ $k = new ] && for t in $fuzz; do ${how[$k]} "fuzz/fuzz_$t.c" fuzz/fuzz_play.c "$o/$k.a" -Wl,--allow-multiple-definition -o "$o/fuzz_$t.$k" -lm || { echo "BAD  fuzz/fuzz_$t.c, $k"; echo "NOT CLEAN"; exit 1; }; done
done
[ -z "$BUILD" ] || exit 0
one() { # one <name> <program> <words>: its last line, or its head if it fails, and its seconds if they are many
  # What it leaves when it fails or is stopped goes at once: hundreds of them once filled /tmp. (A short name: sockets lie in it.)
  local t=$SECONDS end in=$o/w$BASHPID; mkdir -p "$in"; local TIMEFORMAT="$1 %U %S"
  { time TMPDIR=$in timeout "${LONG:-300}" "$2" $3 > "$o/$1" 2>&1; end=$?; } 2>> "$o/took"; rm -rf "$in"; t=$((SECONDS-t)); [ $t -lt 60 ] && t= || t=" ($t s: make it less)"
  if [ $end = 0 ]; then echo "ok   $1 $3: $(tail -1 "$o/$1" | cut -c1-140)$t"; return; fi
  touch "$o/bad"; if [ $end = 124 ]; then echo "BAD  $1 $3: not done in ${LONG:-300} s, so not known"; else echo "BAD  $1 $3"; head -24 "$o/$1"; [ "$(wc -l < "$o/$1")" -le 24 ] || { echo "..."; tail -n +25 "$o/$1" | tail -6; }; fi; }
room() { while [ "$(jobs -rp | wc -l)" -ge $((${AT_ONCE:-1} * 5)) ]; do wait -n; done; }
while IFS=$'\t' read -r _ d n how_ w; do
  if [ "$how_" = run ]; then for c in new mem gme gcc clang; do room; one "$d.$n.$c" "$o/$d.$c" "$w" & done; else room; TSAN_OPTIONS=halt_on_error=1 one "$d.$n.thr" "$o/$d.thr" "$w" & fi
done < "$o/runs"; wait
while IFS=$'\t' read -r _ d n how_ w; do [ "$how_" = threads ] || cmp -s "$o/$d.$n.gcc" "$o/$d.$n.clang" || { echo "BAD  $d $w: gcc and clang do not say the same"; touch "$o/bad"; }; done < "$o/runs"
# What each took of a processor, its five programs together.
awk -F'\t' 'FNR == NR { split($0, x, " "); sub(/\.[a-z]+$/, "", x[1]); s[x[1]] += x[2] + x[3]; next } { printf "took %.0f %s %s %s\n", s[$2 "." $3], $2, $4, $5 }' "$o/took" "$o/runs"
for t in $fuzz; do for k in mem new; do ( ulimit -s 65536; one "fuzz.$t.$k" "$o/fuzz_$t.$k" "../tests/fuzz/$t" ) & done; wait; done
[ -e "$o/bad" ] && bad=1; [ $bad = 0 ] && echo "all clean" || echo "NOT CLEAN"; exit $bad
