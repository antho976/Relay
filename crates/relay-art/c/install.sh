#!/usr/bin/env bash
# install.sh: builds relay-art and puts it where `relay art` finds it (cargo's own folder of programs, ~/.cargo/bin; TO=<folder> another). Some minutes the first
# time, seconds after. A daemon of the build before goes by itself once no call is running. Nothing is put there that has not made a recipe first.
#   install.sh --checked   also puts relay-art-checked beside it, which answers in its place with RELAY_ART_CHECKED=1: a strange answer is asked again with that
#   install.sh --back      the Rust program that was there is relay-art again, and this one relay-art-c; install.sh alone turns it round once more
# What was there is kept: the Rust as relay-art-rust, an earlier build of the C as relay-art-before.
# Needed: Linux on x86-64, bash, git's checkout; clang and clang++ of version 19 or later (22 and 23 are tried), or with CC=gcc gcc and g++ of 15 or later
# (15 and 16 are tried): older ones have no #embed; binutils (nm). No library but the C library's own.
set -e
cd "$(dirname "$0")"
to=${TO:-${CARGO_INSTALL_ROOT:-${CARGO_HOME:-$HOME/.cargo}}/bin}; cc=${CC:-clang}
rust() { [ -f "$1" ] && grep -aq RUST_BACKTRACE "$1"; }                       # every program of Rust's reads it, and no C of ours
put() { cp -p "$1" "$to/.relay-art.$$"; mv -fT "$to/.relay-art.$$" "$2"; }   # one name in place of the other at once: there is always a program
if [ "$1" = --back ]; then
  rust "$to/relay-art-rust" || { echo "install: no Rust program is kept in $to"; exit 1; }
  rust "$to/relay-art" && { echo "install: the Rust is in use already"; exit; }
  [ ! -e "$to/relay-art" ] || put "$to/relay-art" "$to/relay-art-c"
  put "$to/relay-art-rust" "$to/relay-art"; echo "install: $to/relay-art is the Rust again, the C is $to/relay-art-c"; exit
fi
[ "$(uname -sm)" = "Linux x86_64" ] || { echo "install: only Linux on x86-64"; exit 1; }
[ $# = 0 ] || [ "$*" = --checked ] || { sed -n '2,8p' "$0"; exit 2; }
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
echo word > "$t/word"; printf 'static const unsigned char word[] = {\n#embed "word"\n};\nint main(void) { return word[0] != 119; }\n' > "$t/a.c"
$cc -std=gnu11 "$t/a.c" -o "$t/a" 2> /dev/null && "$t/a" || { echo "install: $cc cannot build it: clang 19 or later, or CC=gcc with gcc 15 or later"; exit 1; }
CC=$cc art/build.sh "$t/relay-art"
mkdir "$t/work" "$t/home" "$t/run"; echo 'a = Asset("SM_Box"); a.add(solid.box((.4, .3, .2), bev=.01), "Wood"); a.texture({"Wood": tex.like("oak")}, size=64).done("box")' > "$t/work/box.star"
said=$(cd "$t/work" && env -u XDG_CACHE_HOME HOME="$t/home" XDG_RUNTIME_DIR="$t/run" RELAY_ART_GPU=0 "$t/relay-art" --local export box.star out 2>&1) && [ -s "$t/work/out/SM_Box.glb" ] || { echo "install: the new program does not make a box, and nothing was changed: $said"; exit 1; }
mkdir -p "$to"
[ "$1" = --checked ] && { [ "$cc" = clang ] || { echo "install: --checked is clang's"; exit 1; }; art/build.sh --checked "$t/relay-art"; cp "$t/relay-art-checked" "$to/.relay-art-checked.$$"; mv -fT "$to/.relay-art-checked.$$" "$to/relay-art-checked"; }
# One with the checkers that is of an older build would answer otherwise than the program it stands in for.
[ "$1" = --checked ] || rm -f "$to/relay-art-checked"
if rust "$to/relay-art"; then put "$to/relay-art" "$to/relay-art-rust"; elif [ -e "$to/relay-art" ]; then put "$to/relay-art" "$to/relay-art-before"; fi
cp "$t/relay-art" "$to/.relay-art.new.$$"; mv -fT "$to/.relay-art.new.$$" "$to/relay-art"
echo "install: $to/relay-art is the C$([ -e "$to/relay-art-rust" ] && echo ", the Rust is kept as relay-art-rust (install.sh --back)")"
# What stands in front of it: `relay art` takes the one beside relay first, then the first on PATH.
used=$(command -v relay-art || true); [ -n "$used" ] || echo "install: $to is not on PATH"
[ -z "$used" ] || [ "$used" -ef "$to/relay-art" ] || echo "install: another comes first on PATH: $used"
relay=$(command -v relay || true); [ -z "$relay" ] || { near=$(dirname "$(realpath "$relay")")/relay-art; [ ! -e "$near" ] || [ "$near" -ef "$to/relay-art" ] || echo "install: relay takes the one beside itself: $near"; }
