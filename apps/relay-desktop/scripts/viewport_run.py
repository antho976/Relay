#!/usr/bin/env python3
"""One repetition of a Viewport measurement on the hidden stage.

    viewport_run.py LABEL drag X Y DX DY STEPS      press, drag, release; then 1 s more
    viewport_run.py LABEL still SECONDS             no input for SECONDS (a clip plays on its own)

It reads the stage's window process before and after (processor and memory, from
`stage.py stat`), takes the `window.log` offsets around the action and prints the frame and
picture numbers of that stretch (viewport_stats.py). The stage must be up (stage.py up, with --frames
and V5_TIMES=1 in its environment), and the model shown already (relay-art show into the chat's folder).
"""
import json, os, subprocess, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
STAGE = [sys.executable, str(ROOT / "apps/relay-desktop/scripts/stage.py")]
LOG = ROOT / "target/desktop-stage/window.log"
STATS = Path(__file__).with_name("viewport_stats.py")


def stat():
    return json.loads(subprocess.run([*STAGE, "stat"], capture_output=True, text=True, check=True).stdout)


def main():
    label, kind, rest = sys.argv[1], sys.argv[2], sys.argv[3:]
    load = os.getloadavg()[0]
    before, off0 = stat(), LOG.stat().st_size
    t0 = time.monotonic()
    if kind == "drag":
        subprocess.run([*STAGE, "drag", *rest], check=True, timeout=120)
        time.sleep(1.0)
    else:
        time.sleep(float(rest[0]))
    elapsed = time.monotonic() - t0
    after, off1 = stat(), LOG.stat().st_size
    cpu = (after["cpu_s"] - before["cpu_s"]) / elapsed * 100
    print(f"load1 before {load:.2f}; window cpu {cpu:.1f}% of one core over {elapsed:.1f} s; "
          f"wakeups/s {(after['wakeups'] - before['wakeups']) / elapsed:.0f}; "
          f"held {after['held_mib']} MiB, rss {after['rss_mib']} MiB, threads {after['threads']}")
    subprocess.run([sys.executable, str(STATS), str(LOG), str(off0), str(off1), label], check=True)


if __name__ == "__main__":
    main()
