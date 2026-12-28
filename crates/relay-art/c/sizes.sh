#!/usr/bin/env bash
# sizes.sh [part ..]: every #[repr(C)] struct of tests/c_<part>.rs held against the C's own: size, and where each number and pointer in it
# lies, down through whatever they point to. What a test copies is found by the functions it calls with it (each `extern "C"` line beside the C's own function);
# one that no such line names says whose copy it is, `// c: <the C's name>` on its line. Both sides are read out of what the compilers
# leave for a debugger (gdb), so nothing is listed by hand. against.sh asks it before each test that was built anew.
# Without a part: all of them.
set -e
cd "$(dirname "$0")/.."; here=$PWD
key=${KEY:-/home/anthony/dev/Relay/.claude/worktrees/agent-ad9447a23642557c6/crates/relay-art/target/key}; o=$here/target/sizes; mkdir -p "$o"
[ $# = 0 ] && set -- $(ls tests/c_*.rs | sed 's#tests/c_##; s#\.rs##')
command -v gdb > /dev/null || { echo "sizes.sh: no gdb here"; exit 1; }
# The C, once for all parts: every function with its types.
objs=$(set -o pipefail; cd c; ls */*.c | grep -vE '/(test|fuzz)' | ./kept.sh clang -std=gnu11 -O0 -g -w -ffp-contract=off -fno-math-errno -fPIC -pthread -I. -isystem other/webp | sort)
new=$(cat - c/sizes/dump.py c/sizes.sh <<< "$objs" | sha256sum); (
  flock 9; [ -e "$o/c.json" ] && [ "$new" = "$(cat "$o/of" 2>/dev/null)" ] && exit 0
  clang -shared -o "$o/c.so" $objs; nm -D --defined-only "$o/c.so" | awk '$2 == "T" {print $3}' > "$o/c.names"
  gdb -nx -batch -ex 'info types -q .' "$o/c.so" | grep -oP '(\} ?|\bstruct |\bunion |^\d+: +)\K\w+(?=;)' | sort -u > "$o/c.types"
  OF=c NAMES=$o/c.names TYPES=$o/c.types OUT=$o/c.json.new gdb -nx -batch -x c/sizes/dump.py "$o/c.so" > "$o/c.log" 2>&1 && [ -s "$o/c.json.new" ] || { tail -5 "$o/c.log"; exit 1; }
  mv "$o/c.json.new" "$o/c.json"; echo "$new" > "$o/of" ) 9> "$o/lock"
one() { # one <part>. What was alike is not held again until something of it changes.
  local part=$1 t=$o/$1 line link now; rm -rf "$t"; mkdir -p "$t"; for d in src recipes c; do ln -s "$here/$d" "$t/$d"; done
  python3 -I c/sizes/ready.py tests "$t" "$part" > "$t/structs" || return 1
  now=$(cd "$t"; { cat ../c.json ../../../c/sizes/*.py ../../../c/sizes.sh; find tests -name '*.rs' | sort | xargs cat; } | sha256sum)
  [ "$now" = "$(cat "$t.ok" 2>/dev/null)" ] && { echo "ok   sizes of $part: as before"; return 0; }
  # What a test takes into itself as text lies beside it.
  (cd tests; find c_* -type f ! -name '*.rs') | while read -r f; do mkdir -p "$t/tests/$(dirname "$f")"; ln -s "$here/tests/$f" "$t/tests/$f"; done
  # The words cargo used for a test beside the key (against.sh), for a library without a main: nothing of it is run or linked.
  line=$(sed -E "s#tests/key\.rs#$t/tests/c_$part.rs#; s#--crate-name key#--crate-name c_$part --crate-type lib#; s# --test # #; s#--out-dir [^ ]*##; s#-C (metadata|extra-filename|opt-level|codegen-units|strip)=[^ ]*##g; s#--emit=[^ ]*##; s#--error-format=json##; s#--json=[^ ]*##" "$key/line")
  for c in $(sed -n "s#^// extern: ##p" "tests/c_$part.rs"); do link="$link --extern $c=$(ls "$key"/out/release/build/*/*/out/lib$c-*.rlib | head -1)"; done
  ( cd "$key/src/crates/relay-art"; export CARGO_MANIFEST_DIR=$here; eval "$line --emit=obj=$t/it.o --cap-lints allow -C debuginfo=2 -C opt-level=0 -C codegen-units=1 $link" ) > "$t/built" 2>&1 || { echo "BAD  sizes of $part: not built"; grep -m4 -A6 '^error' "$t/built"; return 1; }
  nm -C --defined-only "$t/it.o" | grep -oE '[^ ]*SIZES_[0-9]+_\w+$' | sort -u > "$t/names"
  OF=rust NAMES=$t/names OUT=$t/rust.json gdb -nx -batch -x c/sizes/dump.py "$t/it.o" > "$t/log" 2>&1 && [ -s "$t/rust.json" ] || { echo "BAD  sizes of $part"; tail -5 "$t/log"; return 1; }
  python3 -I c/sizes/held.py "$part" "$o/c.json" "$t/rust.json" "$t/structs" || return 1
  echo "$now" > "$t.ok"; }
bad=0
for part; do ( flock 8; one "$part"; end=$?; [ $end != 0 ] || rm -rf "$o/$part"; exit $end ) 8> "$o/$part.lock" || bad=1; done
exit $bad
