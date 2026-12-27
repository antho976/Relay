#!/usr/bin/env bash
# make.sh [folder]: the answer key: relay-art, relay-solid and relay-mesh as they are at HEAD, with everything public (open.py) and without the C, built
# once, optimised as the tool in use is but for the link step. Every worktree's tests run against this one (against.sh), whatever they change in c/.
set -e
here=$(cd "$(dirname "$0")" && pwd); root=$(git -C "$here" rev-parse --show-toplevel); k=${1:-$here/../../target/key}
rm -rf "$k/src"; mkdir -p "$k/src"; git -C "$root" archive HEAD Cargo.toml Cargo.lock crates apps | tar x -C "$k/src"
cd "$k/src/crates"
find relay-art/src relay-solid/src relay-mesh/src -name '*.rs' ! -path '*/src/main.rs' ! -path '*/src/bin/*' -print0 | xargs -0 python3 -I "$here/open.py"
# The Rust alone: no C in it to clash with the one held against it.
rm -rf relay-art/build.rs relay-art/c relay-art/src/cloth/in_c.rs relay-art/tests/c_*
python3 -I - <<'P'
import re
def sub(p, a, b, n=1):
    s = open(p).read(); t, k = re.subn(a, b, s, flags=re.S); assert k == n, (p, a, k); open(p, 'w').write(t)
sub('relay-art/src/cloth/mod.rs', r'pub mod in_c;', '')
sub('relay-art/src/cloth/solve.rs', r'use super::in_c::\{both, mode, tracked, Mode\};\s*match mode\(\) \{.*?\n', 'in_rust(b, r, every, way)\n')
sub('relay-art/src/lib.rs', r'\A((?://![^\n]*\n)*)', r'\1#![allow(private_interfaces, private_bounds, dead_code, unused, clippy::all)]\n')
sub('relay-art/Cargo.toml', r'\[build-dependencies\].*?(?=\n\[)', '')
P
echo '// what a test of the key is built with (against.sh takes its words from here)' > relay-art/tests/key.rs
cd relay-art
CARGO_PROFILE_RELEASE_LTO=off CARGO_PROFILE_RELEASE_CODEGEN_UNITS=16 CARGO_TARGET_DIR="$k/out" cargo test --release --no-run --test key -v 2>&1 | tee "$k/log" | grep -E '^(error|warning: unused)|Compiling relay|Finished|-->' || true
grep -E 'crate-name key ' "$k/log" | tail -1 | sed 's/^ *Running `//;s/`$//' > "$k/line"; [ -s "$k/line" ] && echo "the key is at $k"
