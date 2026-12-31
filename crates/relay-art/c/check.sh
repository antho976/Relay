#!/usr/bin/env bash
# check.sh [folder ..]: strict warnings from two compilers, gcc's analyzer, then each folder's test.c by itself (no Rust round it) under the
# tools that find a read or write outside a list, memory used after it is freed or never freed, memory read before it was written, undefined arithmetic, and
# threads that clash. `fuzz` is a part too: what c/fuzz/run.sh ever found (tests/fuzz), played again under the first two. A test.c says its own runs in lines `// run: <words>` (memory and both compilers), `// threads: <words>`.
# `gme` is gcc's own look at memory: clang keeps a constant list made in a loop for good, gcc does not, and a pointer kept to one is seen by gcc's alone.
# `mem` also looks at every list that grows whether it is in its own memory (base/safe.h, MEM_STRICT).
# `clang` starts every variable full of garbage: what is read before it was written falls over there, or says something else than gcc's does.
# (Where unwritten memory came from: build it once by hand with -fsanitize-memory-track-origins, three times as slow.)
# LONG=<seconds> each run may take, 300 if not said: more of them on a PC that is busy. AT_ONCE=<n> folders at a time, all if not said: some runs take 6 GB.
# SHARE=1/3: of each folder's runs only every third, from the first on, so that several machines can share a long one (0/3, 1/3 and 2/3 are all of them).
# BUILD="<kinds>" (gcc clang mem gme new thr): builds what those need and tries nothing, so that several machines can share the work (.github/workflows/relay-art.yml).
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
[ -n "$BUILD" ] || ./names.sh || bad=1
for k in ${BUILD:-gcc clang mem gme new thr}; do
  ./kept.sh ${how[$k]} < "$o/all" > "$o/$k.list" 2> "$o/$k.err" && x=$(cpp $k 2>> "$o/$k.err") || { echo "BAD  $k does not build"; grep -m5 -A3 -E 'error|warning' "$o/$k.err"; echo "NOT CLEAN"; exit 1; }
  [ -z "$BUILD" ] || { echo "ok   $k is built"; continue; }
  ar rcsT "$o/$k.a" $(cat "$o/$k.list") $x
  for d in "$@"; do ${how[$k]/-fanalyzer/} "$d/test.c" "$o/$k.a" -o "$o/$d.$k" -lm || { echo "BAD  $d/test.c, $k"; echo "NOT CLEAN"; exit 1; }; done
  # A target may stand in for a function of the library: the first of two is taken.
  [ $k = mem ] || [ $k = new ] && for t in $fuzz; do ${how[$k]} "fuzz/fuzz_$t.c" fuzz/fuzz_play.c "$o/$k.a" -Wl,--allow-multiple-definition -o "$o/fuzz_$t.$k" -lm || { echo "BAD  fuzz/fuzz_$t.c, $k"; echo "NOT CLEAN"; exit 1; }; done
done
[ -z "$BUILD" ] || exit 0
one() { # one <name> <program> <words>: its last line, or its head if it fails, and its seconds if they are many
  # What it leaves when it fails or is stopped goes at once: hundreds of them once filled /tmp. (A short name: sockets lie in it.)
  local t=$SECONDS end in=$o/w$BASHPID; mkdir -p "$in"; TMPDIR=$in timeout "${LONG:-300}" "$2" $3 > "$o/$1" 2>&1; end=$?; rm -rf "$in"; t=$((SECONDS-t)); [ $t -lt 60 ] && t= || t=" ($t s: make it less)"
  if [ $end = 0 ]; then echo "ok   $1 $3: $(tail -1 "$o/$1" | cut -c1-140)$t"; return; fi
  touch "$o/bad"; if [ $end = 124 ]; then echo "BAD  $1 $3: not done in ${LONG:-300} s, so not known"; else echo "BAD  $1 $3"; head -24 "$o/$1"; [ "$(wc -l < "$o/$1")" -le 24 ] || { echo "..."; tail -n +25 "$o/$1" | tail -6; }; fi; }
mine() { [ -z "$SHARE" ] || [ $((n % ${SHARE#*/})) = "${SHARE%/*}" ]; }     # whether run n is among those asked for
for d in "$@"; do while [ "$(jobs -rp | wc -l)" -ge "${AT_ONCE:-999}" ]; do wait -n; done; (
  n=0; while read -r w; do n=$((n+1)); mine || continue; for c in gcc clang mem gme new; do one "$d.$n.$c" "$o/$d.$c" "$w" & done; wait
    cmp -s "$o/$d.$n.gcc" "$o/$d.$n.clang" || { echo "BAD  $d $w: gcc and clang do not say the same"; touch "$o/bad"; }
  done < <(sed -n 's|^// run: ||p' "$d/test.c")
  while read -r w; do n=$((n+1)); mine || continue; TSAN_OPTIONS=halt_on_error=1 one "$d.$n.thr" "$o/$d.thr" "$w"; done < <(sed -n 's|^// threads: ||p' "$d/test.c")
) & done; wait
for t in $fuzz; do for k in mem new; do ( ulimit -s 65536; one "fuzz.$t.$k" "$o/fuzz_$t.$k" "../tests/fuzz/$t" ) & done; wait; done
[ -e "$o/bad" ] && bad=1; [ $bad = 0 ] && echo "all clean" || echo "NOT CLEAN"; exit $bad
