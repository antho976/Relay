#!/usr/bin/env bash
# faults.sh [what faults.py takes ..] | faults.sh storm [what storm.py takes ..]: the whole tool under the checkers when the machine goes wrong.
#   faults.py  a full disk, a call that fails, no memory, a process killed in the middle, a spoilt shelf: with fuzz/test_faults.c in every call of the tool that
#              changes a file or asks for memory. AT_ONCE= as many side by side (4).
#   storm.py   a daemon that is asked by many who behave badly while its processes are killed; under the thread checker too.
#   vary.py    (faults.sh vary <seconds> [at= seed= wait=]) whole recipes changed by dice, in a program that looks at its arithmetic and lists alone: quick enough
#              for a person, a car or a film. `CHECKED=1`: in the one that looks at memory too, five times as slow.
# BUILD=1: only builds. 1: something was found.
cd "$(dirname "$0")/.." || exit 1
to=$PWD/../target/fuzz; mkdir -p "$to"
base="-std=gnu11 -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror -ffp-contract=off -fno-math-errno -pthread -I. -isystem other/webp"
built() { # built <program> <flags> [plain]: fuzzer-no-link as run.sh has it, so that each file is built once for both
  local how="$2 -fsanitize=fuzzer-no-link" wrap= objs cxx; [ -z "$3" ] || how=$2
  objs=$(ls */*.c | grep -vE '/(test|fuzz)|^art/' | ./kept.sh clang $base $how) && cxx=$(other/build.sh clang++ $how) || { echo "it does not build"; exit 2; }
  for f in open read write pwrite fsync rename mkdir unlink ftruncate malloc calloc realloc mmap; do wrap+=" -Wl,--wrap=$f"; done
  clang $base $how -DART_PROGRAM art/main.c fuzz/test_faults.c $objs $cxx $wrap -o "$1" -lm || { echo "it does not link"; exit 2; }; }
if [ "$1" = vary ] && [ -z "$CHECKED" ]; then
  shift; built "$to/relay-art-quick" "-O2 -g1 -fsanitize=undefined,float-cast-overflow -fno-sanitize-recover=all" plain; [ -n "$BUILD" ] || exec python3 -I fuzz/vary.py "$to/relay-art-quick" "$@"; exit 0
fi
built "$to/relay-art-faults" "-O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all"
[ "$1" = vary ] && { shift; [ -n "$BUILD" ] && exit 0; exec python3 -I fuzz/vary.py "$to/relay-art-faults" "$@"; }
if [ "$1" = storm ]; then
  shift; built "$to/relay-art-threads" "-O1 -g -fsanitize=thread"; [ -n "$BUILD" ] && exit 0
  python3 -I fuzz/storm.py "$to/relay-art-faults" "$@"; a=$?; python3 -I fuzz/storm.py "$to/relay-art-threads" "$@"; b=$?
  exit $((a || b))
fi
[ -n "$BUILD" ] && exit 0
n=${AT_ONCE:-4}; o=$(mktemp -d); trap 'rm -rf "$o"' EXIT; bad=0
for ((i = 0; i < n; i++)); do python3 -I fuzz/faults.py "$to/relay-art-faults" part=$i/$n "$@" > "$o/$i" 2>&1 & done
for ((i = 0; i < n; i++)); do wait -n || bad=1; done
cat "$o"/* | grep -vE '^ +[0-9]+ x '; exit $bad
