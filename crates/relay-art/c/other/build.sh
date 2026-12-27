#!/usr/bin/env bash
# build.sh <compiler> <words for it>: the C++ others wrote (other/*.cpp), built once for these words and kept in target/other/; writes
# where the objects are. It is built again when a file of it, the compiler or the words change, not when our C does.
set -e
cd "$(dirname "$0")/.."
cc=$1; shift; words="-std=c++17 -fno-exceptions -fno-rtti -fno-math-errno -ffp-contract=off -fPIC -I. $*"
key=$( (echo "$cc $words"; "$cc" --version; cat other/*.cpp other/meshopt.h other/meshoptimizer/*) | sha256sum | cut -c1-16)
to=$PWD/../target/other/$key; mkdir -p "$to"
for f in other/*.cpp; do o=$to/$(basename "$f").o; [ -e "$o" ] || { "$cc" $words -c "$f" -o "$o.$$" && mv "$o.$$" "$o"; }; echo "$o"; done
