#!/usr/bin/env bash
# art/build.sh <program> [cc and flags ..]: the whole tool in C as one program, with no Rust in it. What has not changed is taken as it was
# (kept.sh). Without flags: clang (or CC=gcc) -O3, with what addr2line needs to say where one stopped (service/guard.h).
#   art/build.sh --checked <program>   makes <program>-checked, with the address and undefined checkers. With RELAY_ART_CHECKED=1 whatever <program> is
#                                      asked is answered by that one, by a daemon of its own: a strange ask is asked again with one word more.
#   art/build.sh --trials <program>    one that makes mistakes when it is told to (service/trial.h), for service/beside.sh stop
set -e
own=
if [ "$1" = --checked ]; then to=$(realpath -m "$2")-checked; shift 2; set -- "$to" clang -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all "$@"
elif [ "$1" = --trials ]; then shift; own=-DART_TRIALS; fi
# The program in use is guarded: a place outside a list, a null, a division by zero or a spoilt stack stops that one call (service/guard.h) and writes over
# nothing. 0 to 8 % slower (28 Dec: validate 99, textures 106, modelling 108), the same bytes. ART_PLAIN=1 leaves the guards out.
guards="-ftrivial-auto-var-init=zero -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=3 -fstack-protector-strong -fsanitize=bounds,null,integer-divide-by-zero,object-size -fsanitize-trap=all"
# For the processor it is built on, which is the one that will run it: sixteen numbers at once where that has AVX-512 as Zen 4 and Ice Lake have it, eight where
# it has AVX2 (28 Dec: a painted prop 7 % and 20 % fewer instructions than for any x86-64), the same bytes. FOR=any builds for every x86-64, FOR=v3 and FOR=v4 for
# those levels; one that is started on less than it was built for says so (art/main.c).
level=${FOR:-$(m=$(grep -m1 '^flags' /proc/cpuinfo) || true; has() { for x; do [[ " $m " = *" $x "* ]] || return 1; done; }
  has avx2 bmi1 bmi2 fma f16c movbe abm || { echo any; exit; }; has avx512f avx512bw avx512cd avx512dq avx512vl avx512_vbmi2 && echo v4 || echo v3)}
case $level in v4) for="-march=x86-64-v4 -mprefer-vector-width=512";; v3) for=-march=x86-64-v3;; any) for=;; *) echo "build: FOR=$level: any, v3 or v4"; exit 1;; esac
to=$(realpath -m "$1"); shift
# Warnings are check.sh's business: whoever installs it may have a compiler that warns of other things (gcc 15 and 16 do, wrongly, with these flags).
strict=-Werror; [ $# = 0 ] && strict=-w && set -- ${CC:-clang} -O3 $for -g1 -gdwarf-4 $([ -n "$ART_PLAIN" ] || echo "$guards")
cd "$(dirname "$0")/.."
f="$* -std=gnu11 -Wall -Wextra -Wconversion -Wno-sign-conversion $strict -ffp-contract=off -fno-math-errno -pthread -I. -isystem other/webp"
cxx=clang++; [ "$1" = gcc ] && cxx=g++; cc=$1; shift
objs=$(ls */*.c | grep -vE '/(test|fuzz)|^art/' | ./kept.sh $f)
more=$(other/build.sh $cxx "$@")
# The sums a maker's Python does itself (sums/sums.h): a library of their own, carried in the program, which writes it out (relay-art door sums). It runs in that
# Python: no guard that ends the program, no checker that has to be there first.
sums=$to.sums.$$; trap 'rm -f "$sums"' EXIT
$cc -std=gnu11 -w -O3 $for -ffp-contract=off -fno-math-errno -pthread -I. -DSUMS_ALONE -fvisibility=hidden -shared -fPIC -s sums/sums.c -o "$sums" -lm
$f -DART_PROGRAM "-DART_SUMS=\"$sums\"" $own art/main.c $objs $more -o "$to" -lm
# The checkers bring much of their own along.
[[ -n "$own" || " $* " = *" -fsanitize=address"* ]] || ./art/outside.sh "$to"
