#!/usr/bin/env bash
# against.sh <part> [words for the test]: tests/c_<part>.rs, which holds the C against the Rust, run on the answer key (key/make.sh)
# with the C as it is now. No cargo, and no Rust built but the test. CC=gcc for the other compiler, O=-O3; CHECK=1 adds the address and
# undefined checkers to the C. KEY= where the key is (target/key). Several parts may run at once; each has its own folder in target/against.
set -e
cd "$(dirname "$0")/.."; part=$1; shift
key=${KEY:-$PWD/target/key}; cc=${CC:-clang}
[ -e "$key/line" ] || { echo "no answer key at $key: make it with c/key/make.sh (cargo, once), or say KEY="; exit 1; }
o=$PWD/target/against/$part-$cc${CHECK:+-check}; mkdir -p "$o"
f="-std=gnu11 -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror ${O:--O3} -ffp-contract=off -fno-math-errno -fPIC -pthread -I. -isystem other/webp"
[ -n "$CHECK" ] && { cc=clang; f="$f -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all"; link="-Clinker=clang -Clink-arg=-fsanitize=address,undefined"; }
cxx=clang++; [ "$cc" = gcc ] && cxx=g++          # the C++ others wrote, if there is any
# (pipefail: a file that does not build was once left out in silence.)
objs=$(set -o pipefail; cd c; ls */*.c | grep -vE '/(test|fuzz)' | ./kept.sh $cc $f | sort)
new=$(echo "$objs" | sha256sum); [ -e "$o/libart_c.a" ] && [ "$new" = "$(cat "$o/of" 2>/dev/null)" ] || {
  rm -f "$o/libart_c.a"; ar rcs "$o/libart_c.a" $objs $([ -x c/other/build.sh ] && c/other/build.sh $cxx ${O:--O3}); echo "$new" > "$o/of"; }
# The words cargo itself used for a test beside the key, with this test and this C in place of its own.
line=$(sed -E "s#tests/key\.rs#$PWD/tests/c_$part.rs#; s#--crate-name key#--crate-name c_$part#; s#--out-dir [^ ]*##; s#-C (metadata|extra-filename)=[^ ]*##g; s#--emit=[^ ]*##; s#--error-format=json##; s#--json=[^ ]*##" "$key/line")
# A crate only another of its crates has is asked for by the test itself: a line `// extern: <crate>`.
for c in $(sed -n "s#^// extern: ##p" "tests/c_$part.rs"); do link="$link --extern $c=$(ls "$key"/out/release/build/*/*/out/lib$c-*.rlib | head -1)"; done
here=$PWD; cd "$key/src/crates/relay-art"
new="$o/run"; if [ ! -e "$new" ] || [ -n "$(find "$here/tests/c_$part.rs" "$here/tests/c_$part" "$o/libart_c.a" "$key/line" -newer "$new" 2>/dev/null)" ]; then
  "$here/c/sizes.sh" $part || exit 1          # the test's copies of C's structs are what the C has
  export CARGO_MANIFEST_DIR=$here
  eval "$line -o $new --cap-lints allow -C debuginfo=0 -L native=$o -l static:+whole-archive=art_c -C link-arg=-lm $link" || exit 1
fi
# The card belongs to who works at this PC: only the part that is it asks for it.
# `CARD=1 against.sh draw` has all its whole pictures drawn by it, one test at a time.
[ $part = gpu ] || [ -n "$CARD" ] || export RELAY_ART_GPU=${RELAY_ART_GPU:-0}
[ -n "$CARD" ] && export RUST_TEST_THREADS=1
# Two tests at a time: each has its own threads, and all at once took more than 12 GB.
export RUST_TEST_THREADS=${RUST_TEST_THREADS:-2}
cd "$here"; export CARGO_MANIFEST_DIR=$here; exec "$new" "$@"
