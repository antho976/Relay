#!/usr/bin/env bash
# answers/libm.sh [-w]: is the maths of this machine's C library that of the one the answers were written on (libm.txt)? 0: yes, and answers.py and
# beside.sh with ANSWERS=hold may be asked. 1: no, and which functions answer otherwise: a file that differs then says nothing of the C, and two programs
# are held against each other on one machine instead (two.sh). -w writes the list anew: together with all the answers, never alone. Twenty seconds.
cd "$(dirname "$0")" || exit 2
o=$(mktemp -d); trap 'rm -rf "$o"' EXIT
${CC:-clang} -std=gnu11 -O2 -Wall -Wextra -Werror -ffp-contract=off -fno-builtin test_libm.c -Wl,--no-as-needed -lm -o "$o/libm" && "$o/libm" > "$o/now" && [ "$(wc -l < "$o/now")" = 36 ] || { echo "libm: it was not asked"; exit 2; }
[ "$1" = -w ] && { cp "$o/now" libm.txt; exit; }
here="$(ldd --version 2>/dev/null | head -1)"
new=$(diff libm.txt "$o/now" | sed -n 's/^> \([^ ]*\) .*/\1/p')
[ -z "$new" ] && { echo "libm: the same as where the answers were written ($here)"; exit; }
echo "libm: not the one the answers were written with ($here): $(tr '\n' ' ' <<< "$new")"; exit 1
