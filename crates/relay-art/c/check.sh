#!/usr/bin/env bash
# check.sh [cloths to spoil]: strict warnings from two compilers, then the C by itself under the tools that find a read or
# write outside a list, memory used after it is freed or never freed, undefined arithmetic, and threads that clash.
cd "$(dirname "$0")" || exit 1
n=${1:-3000}; o=$(mktemp -d); trap 'rm -rf "$o"' EXIT
base="-std=gnu11 -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror -ffp-contract=off -fno-math-errno -pthread"
gcc $base -O2 -fanalyzer -c safe.c -o "$o/a.o" && gcc $base -O2 -fanalyzer -c apart.c -o "$o/b.o" && gcc $base -O2 -fanalyzer -c cloth.c -o "$o/c.o" && echo "gcc, with its analyzer: nothing" || exit 1
clang $base -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all *.c -o "$o/memory" -lm || exit 1
clang $base -O1 -g -fsanitize=thread *.c -o "$o/threads" -lm || exit 1
fail=0
run() { local name=$1; shift; if "$@" > "$o/$name.log" 2>&1; then echo "$name: $(tail -4 "$o/$name.log" | tr '\n' ';')"; else echo "$name FAILED"; head -40 "$o/$name.log"; fail=1; fi; }
export ASAN_OPTIONS=detect_leaks=1 TSAN_OPTIONS=halt_on_error=1
run memory-falls "$o/memory" falls & run memory-fuzz "$o/memory" fuzz "$n" & run threads-falls "$o/threads" falls & run threads-race "$o/threads" race 6 &
for j in $(jobs -p); do wait "$j" || fail=1; done
exit $fail
