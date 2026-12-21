#!/usr/bin/env fish
# relay-art's numbers on this machine (docs/ART.md, "Measuring"): the mesh kernel at 1M
# triangles, every Home asset step by step, the cache, warm calls to the daemon, and the parts the
# Home recipe does not use (art-features). Each line is
# JSON; the whole run goes to docs/perf/art-runs/<date>-<host>.jsonl for compare later.
#
#   scripts/perf/art-bench.fish            # 5 runs a step, best kept
#   scripts/perf/art-bench.fish 20         # more runs
#
# Needs no Blender and no GPU. hyperfine, when installed, adds the CLI's whole-process times.

set runs 5
if test (count $argv) -ge 1
    set runs $argv[1]
end
set root (git rev-parse --show-toplevel); or exit 1
cd $root
# relay-art is its own workspace (its Starlark must not reach the engine's crates).
cargo build --release -q -p relay-mesh --examples; or exit 1
cargo build --release -q --manifest-path crates/relay-art/Cargo.toml --bins; or exit 1
set out docs/perf/art-runs
mkdir -p $out
set file $out/(date +%Y-%m-%d)-(hostname).jsonl
set bin crates/relay-art/target/release

begin
    echo '{"machine":"'(uname -m)'","cpu":"'(string trim (grep -m1 "model name" /proc/cpuinfo | cut -d: -f2))'","threads":'(nproc)',"date":"'(date -Iseconds)'"}'
    target/release/examples/mesh_bench 1000000
    $bin/art-bench crates/relay-art/recipes/home.star $runs
    # Warm calls through the socket, in a scratch worktree with its own daemon.
    set wt (mktemp -d)
    mkdir -p $wt/art
    cp crates/relay-art/recipes/home.star $wt/art/
    cp crates/relay-art/recipes/art.toml $wt/
    set -lx RELAY_ART_SOCKET $wt/art.sock
    $bin/art-latency $wt art/home.star SM_DoorLeaf 50
    if command -q hyperfine
        hyperfine -N --warmup 3 --runs 30 --export-json $wt/h.json "$bin/relay-art --root $wt build art/home.star SM_Knob" >/dev/null 2>&1
        and echo '{"call":"cli_process_build_one_warm","hyperfine_mean_ms":'(math --scale 3 (string match -r '"mean": ([0-9.e-]+)' < $wt/h.json)[2] '* 1000')'}'
    end
    $bin/relay-art stop >/dev/null
    rm -rf $wt
    # Textures, solids, cloth, bodies and a finished picture, each cold, and a painted model's
    # warm rebuild and one colour changed.
    $bin/art-features 3
end | tee $file
echo "written to $file"
