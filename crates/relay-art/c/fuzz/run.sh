#!/usr/bin/env bash
# run.sh [target ..|all] [seconds]: libFuzzer on what reads from outside, one target after another (or those named), each on one core for so long
# (600 s); AT_ONCE=<n>: so many of them side by side. To be run every night: what a target has learnt stays in crates/relay-art/target/fuzz/<target> and is where the next run begins.
# CHECK=unset: under the checker for memory that nobody set, in place of the one for places and arithmetic; CHECK=threads: under that for races. All of them learn together.
# CHECK=quick: arithmetic, lists and whose memory they lie in alone, three to six times as many runs an hour: for what makes whole things (mine, acts, drawn, make),
# with LIGHT=1 so do the slower ones, whose build looks at no comparisons then either. New finds the slower ones play again: they begin with all that was learnt.
# ON=<n>: does not end at the first find: n at a time of one target, and at the end each different find once (finds.sh). For a night, and for what takes long to begin.
# A crash, an answer that is none, a text that takes over 25 s or more memory than there is for it: each is a find. It is made small and
# put in tests/fuzz/<target>/, where check.sh (`check.sh fuzz`) plays it from then on: it goes in with the mending. 1: something was found.
cd "$(dirname "$0")/.." || exit 1
base="-std=gnu11 -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror -ffp-contract=off -fno-math-errno -pthread -I. -isystem other/webp"
all=$(cd fuzz && ls fuzz_*.c | sed 's/^fuzz_//;s/\.c$//' | grep -v '^play$')
to=$PWD/../target/fuzz; mkdir -p "$to"
own() { ls */*.c | grep -vE '/(test|fuzz)|^art/'; }
# The library is an archive, so the first of two of one name is taken: a target may stand in for a function (fuzz_kept.c).
link=-Wl,--allow-multiple-definition
long=600; [ $# -gt 1 ] && [[ ${!#} =~ ^[0-9]+$ ]] && { long=${!#}; set -- "${@:1:$#-1}"; }
of=${*:-all}; [ "$of" = all ] && of=$all
case ${CHECK:-memory} in unset) how="-O1 -g -fsanitize=memory -fno-sanitize-recover=all"; as=.unset; room=6000; link+=" fuzz/test_set.c -Wl,--wrap=LLVMFuzzerMutate";; threads) how="-O1 -g -fsanitize=thread"; as=.threads; room=6000;; quick) how="-O2 -g1 -DMEM_STRICT -fsanitize=undefined,float-cast-overflow -fno-sanitize-recover=all"; as=.quick; room=4000;; *) how="-O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all"; as=; room=4000;; esac
# What it learns from: each place that is reached, and each comparison on the way to one, which costs a target that reckons all day nine tenths of its time.
seen=-fsanitize=fuzzer-no-link; [ -n "$LIGHT$([ "$CHECK" = quick ] && echo 1)" ] && seen+=" -fno-sanitize-coverage=trace-cmp"
objs=$(own | ./kept.sh clang $base $how $seen) && cxx=$(other/build.sh clang++ $how $seen) || { echo "it does not build"; exit 2; }
lib=$(mktemp -d); trap 'rm -rf "$lib"' EXIT; ar rcsT "$lib/lib.a" $objs $cxx
# One of them, in a shell of its own.
one() { local t=$1
  clang $base $how -fsanitize=fuzzer "fuzz/fuzz_$t.c" "$lib/lib.a" $link -o "$to/$t$as.run" -lm || { echo "BAD  $t does not build"; return 1; }
  local run=$to/$t$as.run log=$to/$t$as.log
  mkdir -p "$to/$t" "$to/seeds/$t" "$to/found" "../tests/fuzz/$t"
  python3 fuzz/seeds.py "$t" "$to/seeds/$t" || return 1
  dict=; [ -e "$to/seeds/$t.dict" ] && dict=-dict=$to/seeds/$t.dict
  case $t in png|picture|exr|ktx|glb|eye|caught|onlook|abroad|ready|small|fine|npz|drape|own|coat|model|retopo|probe|onto|figure|guest|left|bones|brought|door|hairs|maps|sums) len=20000;; held) len=30000;; played) len=70000;; font) len=70000;; make|acts) len=600;; mimic) len=40000;; recipe) len=2000;; mine) len=20000;; shelf) len=133;; *) len=4000;; esac
  slow=25; case $t in make|recipe) slow=900;; acts|cords) slow=300;; mine) slow=600;; service|left|shelf|brought|lines|mimic|drawn|onlook|onto|putin|litho|onebody) slow=120;; esac      # a blanket that falls on a bed takes over a minute under the checkers on a busy PC; one who lies down on the belly (1.3 s) 96 s on a free one, four fifths of it the look at comparisons
  # The stack is the language's own limit's business: it counts it (StarRules.stack), and the checkers take several times as much.
  ulimit -s 65536 2>/dev/null
  if [ -n "$ON" ]; then
    # What it writes on the way in a place of its own: two of these side by side. libFuzzer's own mother of these falls now and then (in FuzzWithFork, no line of ours), and
    # its children with it: she begins again, for the rest of the time. What ran too short is told, for then nothing was found because nothing ran.
    mkdir -p "$lib/$t"; begun=$SECONDS; ran=0; falls=0
    while left=$((long - SECONDS + begun)); [ $left -gt 5 ] && [ $falls -lt 200 ]; do
      from=$SECONDS
      TMPDIR=$lib/$t ASAN_OPTIONS=detect_leaks=1:allocator_may_return_null=0 TSAN_OPTIONS=halt_on_error=1:report_signal_unsafe=0 "$run" -fork="$ON" -ignore_crashes=1 -ignore_timeouts=1 -ignore_ooms=1 -max_total_time="$left" -timeout=$slow -rss_limit_mb=$room \
        -malloc_limit_mb=3000 -max_len=$len -artifact_prefix="$to/found/$t$as-" $dict "$to/$t" "$to/seeds/$t" "../tests/fuzz/$t" > "$log" 2>&1
      end=$? took=$((SECONDS - from)); [ $took -ge $((left - 5)) ] && { ran=$((ran + took)); break; }
      falls=$((falls+1)); ran=$((ran + took)); grep -q 'fuzzer::FuzzWithFork' "$log" && [ $took -gt 1 ] || break
    done
    fuzz/finds.sh "$t$as"; found=$?; [ $falls = 0 ] || echo "     $t$as: libFuzzer's mother fell $falls times"
    [ $ran -ge $((long * 8 / 10)) ] || { echo "BAD  $t$as: ran $ran s of $long, with $end: $(grep -m1 -E 'ERROR: |WARNING: [MT][a-z]*Sanitizer|runtime error' "$log" || tail -1 "$log"), see $log"; return 1; }
    return $found
  fi
  left=$long; runs=0; begun=$SECONDS; while :; do
  ASAN_OPTIONS=detect_leaks=1:allocator_may_return_null=0 TSAN_OPTIONS=halt_on_error=1:report_signal_unsafe=0 "$run" -max_total_time="$left" -timeout=$slow -rss_limit_mb=$room -malloc_limit_mb=3000 -max_len=$len \
    -print_final_stats=1 -artifact_prefix="$to/found/$t$as-" $dict "$to/$t" "$to/seeds/$t" "../tests/fuzz/$t" > "$log" 2>&1
  end=$?
  n=$(grep -oE 'number_of_executed_units: [0-9]+' "$log" | grep -oE '[0-9]+$'); runs=$((runs + ${n:-0}))
  if [ $end = 0 ]; then echo "ok   $t$as: $runs runs, $(grep -oE 'cov: [0-9]+' "$log" | tail -1)"; return 0; fi
  f=$(grep -oE 'Test unit written to .*' "$log" | tail -1 | sed 's/Test unit written to //')
  # On a busy PC a run may stand still for longer than it may take: what does not do it again was not it.
  if [ -n "$f" ] && "$run" -timeout=$slow -rss_limit_mb=$room -malloc_limit_mb=3000 "$f" > /dev/null 2>&1; then
    left=$((long - SECONDS + begun)); [ $left -gt 20 ] && continue      # and the rest of its time is still its own
    echo "ok   $t$as: $runs runs, the last stopped at what is well when it is asked again ($f)"; return 0
  fi
  break; done
  echo "FOUND $t$as: $(grep -m1 -E 'ERROR: |WARNING: [MT][a-z]*Sanitizer|runtime error|relay-art, C|place [0-9]+ of a list' "$log")"
  [ -n "$f" ] || { echo "     see $log"; return 1; }
  small=$to/found/small-$(basename "$f")
  # One that takes long takes as long at every try: it is kept as it is.
  case $f in *timeout-*|*oom-*) ;; *) timeout 200 "$run" -minimize_crash=1 -exact_artifact_path="$small" -max_total_time=60 -timeout=$slow -rss_limit_mb=$room -malloc_limit_mb=3000 $dict "$f" > /dev/null 2>&1;; esac
  [ -s "$small" ] || small=$f
  cp "$small" "../tests/fuzz/$t/$(sha256sum < "$small" | cut -c1-12)"; echo "     tests/fuzz/$t/$(sha256sum < "$small" | cut -c1-12), $(stat -c %s "$small") bytes"
  return 1
}
for t in $of; do while [ "$(jobs -rp | wc -l)" -ge "${AT_ONCE:-1}" ]; do wait -n; done; ( one "$t" || touch "$lib/bad" ) & done; wait
[ -e "$lib/bad" ] && exit 1; exit 0
