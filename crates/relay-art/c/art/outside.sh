#!/usr/bin/env bash
# art/outside.sh <program> [-w]: what the finished program takes from outside, held against outside.txt. A new name there is looked at before it is
# put in (-w writes the list anew): a function of maths has to be one the Rust takes from the same place, which cbrt was not (base/vec.h).
cd "$(dirname "$0")" || exit 1
now=$(nm -D --undefined-only "$1" | sed 's/.* //; s/@.*//' | grep -vE '^(_ITM_|__gmon_start__|__cxa_|__libc_start_main)' | LC_ALL=C sort -u)
[ "$(wc -w <<< "$now")" -gt 50 ] || { echo "outside: $1 takes next to nothing from outside: is it the program?"; exit 1; }
[ "$2" = -w ] && { echo "$now" > outside.txt; exit; }
new=$(LC_ALL=C comm -13 outside.txt - <<< "$now")
[ -z "$new" ] && { echo "outside: $(wc -w <<< "$now") functions, none new"; exit; }
echo "taken from outside and not in art/outside.txt:" $new; exit 1
