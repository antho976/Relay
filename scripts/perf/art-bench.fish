#!/usr/bin/env fish
# relay-art's numbers on this machine (docs/ART.md, "Measuring"), asked of the program itself: each recipe made with nothing kept, made
# again by a new process from what is on the disk, a warm call and a warm edit through the daemon, and a small picture. Each line is
# JSON; the whole run goes to docs/perf/art-runs/<date>-<host>-c.jsonl for compare later.
#
#   scripts/perf/art-bench.fish                      # 3 runs a step, best kept
#   scripts/perf/art-bench.fish 10                   # more runs
#   PROGRAM=~/.cargo/bin/relay-art-rust scripts/perf/art-bench.fish   # another program, the Rust one for instance
#
# Its daemon, cache and files lie in a folder made for the run. The graphics card is left alone.

set runs 3
if test (count $argv) -ge 1
    set runs $argv[1]
end
set root (git rev-parse --show-toplevel); or exit 1
cd $root
set program $PROGRAM
if test -z "$program"
    set program $root/crates/relay-art/target/bench/relay-art
    mkdir -p (dirname $program)
    crates/relay-art/c/art/build.sh $program; or exit 1
end
set out docs/perf/art-runs
mkdir -p $out
set file $out/(date +%Y-%m-%d)-(hostname)-c.jsonl
python3 -I scripts/perf/art-bench.py $program $runs | tee $file
if test $pipestatus[1] -ne 0
    exit 1
end
echo "written to $file"
