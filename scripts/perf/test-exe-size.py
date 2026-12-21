#!/usr/bin/env python3
"""A ratchet on what one `cargo test` links (docs/perf/FIXES-2026-10-18.md).

Every integration-test file is an executable of its own, linked against the whole engine: with
full debug info each was ~450 MB, and one `cargo test` wrote 22 GB and held 12 GB of RAM in
its linkers. Line tables only brought them to ~170 MB, and linking most of `relay-core`'s as one
executable (`tests/all.rs`, docs/perf/FIXES-2026-10-20.md) cut 67 links of the engine to 8. This
fails when the largest test executable, or all of them together, grows past its budget: debug
info come back, a heavy dependency, or new test executables (each one is another link of the
engine; declare a new `relay-core` test file in `tests/all.rs`). Lower a budget when the number
drops.

    python3 scripts/perf/test-exe-size.py                 # the budgets below
    python3 scripts/perf/test-exe-size.py --max-mb 200 --total-gb 10

Builds nothing new after `cargo test`: it asks cargo, which finds everything fresh, for the
executables of the default members.
"""

import argparse
import json
import os
import subprocess
import sys

# 2026-10-18, rust 1.99, dev profile with line tables only: 62 executables, largest 184 MB, all
# 9.5 GB. With full debug info the largest was ~450 MB. 2026-10-20, `relay-core`'s tests as one
# executable: 24 executables, largest (that one) 223 MB, all 3.0 GB. 2026-10-28, Aide (#159: the
# relay-aide crate, its handlers and tests/aide.rs in `all`) took `all` from 246 MB to 252 MB and
# added relay-aide's own test executable: 25 executables, 3.5 GB. Code, not a dependency or debug
# info, so the budgets moved. 2026-11-19: features since (main at 267 MB from 2026-11-05) and
# Plaid bank connections (#193, relay-core's plaid.rs and ring) took `all` to 268 MB, 25
# executables, 3.7 GB. Code again, so the largest's budget moved. 2026-12-05: Avex RS's engine
# in relay-gym (#224 to #227: its store, coach and `gym.sync`, 40,000 lines under crates/ and
# three test executables of 39 MB each) took `all` to 287 MB on CI, 28 executables, 4.2 GB, and
# main had been red on this check since. Code again; no dependency of weight came with it.
# 2026-12-17: v5's crates had it at 350 MB, 31 executables, 5.2 GB. Dependencies without debug info
# (`[profile.dev.package."*"]`) took `all` to 248 MB and the whole to 3.2 GB, so the budgets fell.
# Later that day: relay-solid (a design's 3D models) took CI to 3.6 GB; two tests that were each a
# link of the engine became one (`tests/alone.rs`), and the budgets stayed. 2026-12-21: `all` was at
# 267 MB on main and 269 MB on dev, 32 executables, 3.5 GB, so the largest's budget moved.
MAX_MB = 275
TOTAL_GB = 3.5


def executables(extra):
    out = subprocess.run(
        ["cargo", "test", "--no-run", "--message-format=json", *extra],
        check=True, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True,
    ).stdout
    for line in out.splitlines():
        message = json.loads(line)
        if message.get("reason") == "compiler-artifact" and message.get("executable") and message["profile"]["test"]:
            yield message["executable"]


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--max-mb", type=float, default=MAX_MB)
    parser.add_argument("--total-gb", type=float, default=TOTAL_GB)
    args, extra = parser.parse_known_args()
    sizes = {path: os.path.getsize(path) for path in set(executables(extra))}
    if not sizes:
        sys.exit("no test executables: run cargo test first")
    largest = max(sizes, key=sizes.get)
    total = sum(sizes.values())
    print(f"{len(sizes)} test executables, {total / 1e9:.1f} GB; largest {os.path.basename(largest)} at {sizes[largest] / 1e6:.0f} MB")
    failed = False
    over = []
    if sizes[largest] > args.max_mb * 1e6:
        over.append(f"the largest is over its {args.max_mb:.0f} MB budget")
    if total > args.total_gb * 1e9:
        over.append(f"together they are over their {args.total_gb:.1f} GB budget ({total / 1e9:.2f} GB)")
    for line in over:
        print(line, file=sys.stderr)
        # On GitHub the step does not fail the job (ci.yml): an annotation keeps it seen.
        if os.environ.get("GITHUB_ACTIONS") == "true":
            print(f"::warning title=Test executable size::{line}")
    failed = bool(over)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
