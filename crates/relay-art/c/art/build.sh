#!/usr/bin/env bash
# art/build.sh <program> [cc and flags ..]: the whole tool in C as one program, with no Rust in it. What has not changed is taken as it was
# (kept.sh). Without flags: clang -O3. For the checkers: art/build.sh /tmp/art clang -O1 -g -fsanitize=address,undefined
set -e
to=$(realpath -m "$1"); shift; [ $# = 0 ] && set -- clang -O3
cd "$(dirname "$0")/.."
f="$* -std=gnu11 -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror -ffp-contract=off -fno-math-errno -pthread -I. -isystem other/webp"
cxx=clang++; [ "$1" = gcc ] && cxx=g++; cc=$1; shift
objs=$(ls */*.c | grep -vE '/(test|fuzz)|^art/' | ./kept.sh $f)
more=$(other/build.sh $cxx "$@")
$f -DART_PROGRAM art/main.c $objs $more -o "$to" -lm
# The checkers bring much of their own along.
[[ " $* " = *" -fsanitize"* ]] || ./art/outside.sh "$to"
