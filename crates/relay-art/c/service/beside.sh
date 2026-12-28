#!/usr/bin/env bash
# service/beside.sh [which ..]: the program in C beside the Rust's, each with a daemon of its own in a folder of its own (beside.py): the
# command line, the socket's lines, MCP. The Rust is linked against the same prebuilt parts as against.sh's (no cargo). No other daemon on this machine
# is spoken to: every socket, cache and home lies in a folder made for the run. `card` alone asks the graphics card for pictures; it is not among
# what is run when nothing is named, for the card belongs to who works at this PC. RUST=<program>: that one in place of the one made here.
# ANSWERS=hold holds the C against the Rust's written answers; they were written in this order and hold only so, all of them, as a group finds the files of those before it:
#   words drawn haired judged seen films moved lines mcp ends bodies stop
cd "$(dirname "$0")/.." || exit 1
key=${KEY:-$(realpath -m ../target/key)}; here=$PWD; o=$here/../target/against/beside
mkdir -p "$o/rust" "$o/in_c"
[ "$ANSWERS" = hold ] && RUST=${RUST:-$o/in_c/relay-art}          # it is not asked: what it said is written down
[ -n "$RUST" ] || [ -e "$key/line" ] || { echo "no answer key at $key: make it with c/key/make.sh (cargo, once), or say KEY= or RUST="; exit 1; }
art/build.sh "$o/in_c/relay-art" ${CC:-clang -O2} || exit 1
art/build.sh --trials "$o/in_c/trials" ${CC:-clang -O2} || exit 1       # for falls
if [ -z "$RUST" ] && { [ ! -e "$o/rust/relay-art" ] || [ "$key/line" -nt "$o/rust/relay-art" ]; }; then
  line=$(sed -E "s#tests/key\.rs#src/main.rs#; s#--crate-name key#--crate-name relay_art_program#; s# --test # #; s#--out-dir [^ ]*##; s#-C (metadata|extra-filename)=[^ ]*##g; s#--emit=[^ ]*##; s#--error-format=json##; s#--json=[^ ]*##" "$key/line")
  (cd "$key/src/crates/relay-art" && export CARGO_MANIFEST_DIR=$PWD && eval "$line -o $o/rust/relay-art --cap-lints allow -C debuginfo=0") || exit 1
fi
exec python3 -u -I service/beside.py "${RUST:-$o/rust/relay-art}" "$o/in_c/relay-art" "$here/.." "$@"
