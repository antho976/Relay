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
to=$(realpath -m "$1"); shift
# Warnings are check.sh's business: whoever installs it may have a compiler that warns of other things (gcc 15 and 16 do, wrongly, with these flags).
strict=-Werror; [ $# = 0 ] && strict=-w && set -- ${CC:-clang} -O3 -g1 -gdwarf-4 $([ -n "$ART_PLAIN" ] || echo "$guards")
cd "$(dirname "$0")/.."
f="$* -std=gnu11 -Wall -Wextra -Wconversion -Wno-sign-conversion $strict -ffp-contract=off -fno-math-errno -pthread -I. -isystem other/webp"
cxx=clang++; [ "$1" = gcc ] && cxx=g++; cc=$1; shift
objs=$(ls */*.c | grep -vE '/(test|fuzz)|^art/' | ./kept.sh $f)
more=$(other/build.sh $cxx "$@")
$f -DART_PROGRAM $own art/main.c $objs $more -o "$to" -lm
# The checkers bring much of their own along.
[[ -n "$own" || " $* " = *" -fsanitize=address"* ]] || ./art/outside.sh "$to"
