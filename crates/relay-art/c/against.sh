#!/usr/bin/env bash
# against.sh <part> [words for the test]: tests/c_<part>.rs, which holds the C against the Rust, run on the answer key (key/make.sh)
# with the C as it is now. No cargo, and no Rust built but the test. CC=gcc for the other compiler, O=-O3; CHECK=1 adds the address and
# undefined checkers to the C. KEY= where the key is. Several parts may run at once; each has its own folder in target/against.
set -e
cd "$(dirname "$0")/.."; part=$1; shift
key=${KEY:-/home/anthony/dev/Relay/.claude/worktrees/agent-ad9447a23642557c6/crates/relay-art/target/key}; cc=${CC:-clang}
o=$PWD/target/against/$part-$cc${CHECK:+-check}; mkdir -p "$o/obj"; rm -f "$o"/obj/* "$o"/*.a
f="-std=gnu11 -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror ${O:--O3} -ffp-contract=off -fno-math-errno -fPIC -pthread -I."
[ -n "$CHECK" ] && { cc=clang; f="$f -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all"; link="-Clinker=clang -Clink-arg=-fsanitize=address,undefined"; }
(cd c; ls */*.c | grep -vE '/(test|fuzz)' | xargs -P4 -I{} sh -c "$cc $f -c {} -o $o/obj/\$(echo {} | tr / @).o")
cxx=clang++; [ "$cc" = gcc ] && cxx=g++          # the C++ others wrote, built once and kept
ar rcs "$o/libart_c.a" "$o"/obj/*.o $(c/other/build.sh $cxx ${O:--O3})
# The words cargo itself used for a test beside the key, with this test and this C in place of its own.
line=$(sed -E "s#tests/key\.rs#$PWD/tests/c_$part.rs#; s#--crate-name key#--crate-name c_$part#; s#--out-dir [^ ]*##; s#-C (metadata|extra-filename)=[^ ]*##g; s#--emit=[^ ]*##; s#--error-format=json##; s#--json=[^ ]*##" "$key/line")
here=$PWD; cd "$key/src/crates/relay-art"
new="$o/run"; if [ ! -e "$new" ] || [ -n "$(find "$here/tests/c_$part.rs" "$here/tests/c_$part" "$o/libart_c.a" "$key/line" -newer "$new" 2>/dev/null)" ]; then
  export CARGO_MANIFEST_DIR=$here
  eval "$line -o $new --cap-lints allow -C debuginfo=0 -L native=$o -l static:+whole-archive=art_c -C link-arg=-lm $link" || exit 1
fi
cd "$here"; export CARGO_MANIFEST_DIR=$here; exec "$new" "$@"
