#!/usr/bin/env python3
"""The Phone tab's latency, on the real phone adb lists, measured on the stage (`stage.py`):

    phone.py NAME [--drags N] [--set PATH=JSON]...    a run, kept as target/phone-runs/NAME.log
    phone.py read NAME                                 its readings again

It brings the stage up with `--phone` and `V5_TIMES=1`, opens a chat's Phone tab, lets the phone
show what it shows for 20 s, then drags N times (12 by default) on it: 60 points up in four steps,
held, let go. `--set` writes the stage engine's settings first (`device.mirror.max_fps=90`).

Run it with the phone locked. Its lock screen hides the status bar as soon as a finger moves, and
the first picture whose status bar is dimmer than before the drag is the phone's answer; a drag
that short, held before it is let go, unlocks nothing (a phone with no lock at all would open on
its home screen). What it reads:

- each picture on its way through the window: read off the socket, decoded, made BGRA, taken by
  the window, laid out, painted;
- from the drag's first move written to the engine to the answering picture read, and painted.

Build first, as stage.py says. Other sessions' stages: give this one its own TMPDIR and
XDG_RUNTIME_DIR, as for stage.py.
"""
import json, os, shutil, statistics, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
RUNS = ROOT / "target" / "phone-runs"
LOG = ROOT / "target" / "desktop-stage" / "window.log"
STATE = ROOT / "target" / "desktop-stage" / "state.json"


def stage(*args, check=True):
    return subprocess.run([sys.executable, str(HERE / "stage.py"), *map(str, args)], capture_output=True, text=True, timeout=60, check=check).stdout


def run(name, drags, settings):
    RUNS.mkdir(parents=True, exist_ok=True)
    STATE.unlink(missing_ok=True)
    up = subprocess.Popen([sys.executable, str(HERE / "stage.py"), "up", "--turns", "50", "--phone"], env=dict(os.environ, V5_TIMES="1"),
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        deadline = time.monotonic() + 30
        while not STATE.is_file():
            assert up.poll() is None and time.monotonic() < deadline, "the stage did not come up"
            time.sleep(0.2)
        time.sleep(2)
        for setting in settings:
            path, value = setting.split("=", 1)
            stage("ask", "settings.set", json.dumps({"path": path, "value": json.loads(value)}))
        # The relay project's first chat, its panel, the Phone tab.
        for x, y in ((80, 336), (1489, 20), (1445, 61)):
            stage("click", x, y)
            time.sleep(1.5)
        time.sleep(20)
        stage("shot", RUNS / f"{name}.png")
        before = json.loads(stage("stat"))
        for _ in range(drags):
            stage("drag", 1264, 600, 0, -60, 4)
            time.sleep(1.6)
        time.sleep(1)
        after = json.loads(stage("stat"))
        shutil.copy(LOG, RUNS / f"{name}.log")
        print(json.dumps({"window_cpu_s_while_dragging": round(after["cpu_s"] - before["cpu_s"], 2), "held_mib": after["held_mib"]}))
    finally:
        stage("down", check=False)
        up.wait(timeout=20)


def read(name):
    lines = [json.loads(line) for line in open(RUNS / f"{name}.log") if line.startswith('{"phone"')]
    pictures = {}
    for line in lines:
        if line["phone"] != "sent":
            pictures.setdefault(line["seq"], {}).setdefault(line["phone"], line)
    seqs = sorted(seq for seq in pictures if "in" in pictures[seq])
    if not seqs:
        sys.exit("no picture came: was a phone connected?")

    def show(what, values):
        values = sorted(values)
        if values:
            at = lambda share: values[min(len(values) - 1, int(len(values) * share))]
            print(f"{what:34s} {len(values):5d}  median {statistics.median(values):7.2f}  p90 {at(0.9):7.2f}  p99 {at(0.99):7.2f}  most {values[-1]:7.2f} ms")

    def step(start, end, start_key="t"):
        return [(pictures[s][end]["t"] - pictures[s][start][start_key]) / 1e6 for s in seqs if start in pictures[s] and end in pictures[s]]

    show("read -> decoded", step("in", "dec", "read"))
    show("decoded -> BGRA", step("dec", "bgra"))
    show("BGRA -> taken by the window", step("bgra", "took"))
    show("taken -> laid out", step("took", "drawn"))
    show("read -> painted", step("in", "painted", "read"))
    sizes = sorted({(pictures[s]["bgra"]["w"], pictures[s]["bgra"]["h"]) for s in seqs if "bgra" in pictures[s]})
    span = (pictures[seqs[-1]]["in"]["read"] - pictures[seqs[0]]["in"]["read"]) / 1e9
    print(f"{len(seqs)} packets in {span:.0f} s, {sum('stale' in pictures[s] for s in seqs)} not made (a newer one waiting), "
          f"{sum('painted' in pictures[s] for s in seqs)} painted, at {sizes}")

    # The drags: from the first move written to the picture that answers it.
    decoded = [line for line in lines if line["phone"] == "dec"]
    painted = [line for line in lines if line["phone"] == "painted"]
    read_at = {seq: pictures[seq]["in"]["read"] for seq in seqs}
    gestures, current = [], None
    for line in (line for line in lines if line["phone"] == "sent"):
        if line["action"] == 0:
            current = {"down": line["t"], "moves": []}
        elif line["action"] == 2 and current:
            current["moves"].append(line["t"])
        elif line["action"] == 1 and current:
            gestures.append(current)
            current = None
    arrived, shown = [], []
    for gesture in gestures:
        if not gesture["moves"]:
            continue
        moved = gesture["moves"][0]
        still = [line["sig"] for line in decoded if gesture["down"] - 400e6 < read_at.get(line["seq"], 0) <= moved]
        if len(still) < 3:
            continue
        middle = statistics.median(still)
        noise = max(abs(sig - middle) for sig in still)
        answer = next((line for line in decoded if read_at.get(line["seq"], 0) > moved and abs(line["sig"] - middle) > noise + 150), None)
        if answer:
            arrived.append((read_at[answer["seq"]] - moved) / 1e6)
            seen = next((line for line in painted if line["seq"] >= answer["seq"]), None)
            if seen:
                shown.append((seen["t"] - moved) / 1e6)
    print(f"{len(gestures)} drags, {len(arrived)} answered")
    show("first move -> answer read", arrived)
    show("first move -> answer painted", shown)


def main():
    args = sys.argv[1:]
    if not args:
        sys.exit(__doc__)
    if args[0] == "read":
        return read(args[1])
    name, drags, settings = args[0], 12, []
    rest = iter(args[1:])
    for arg in rest:
        if arg == "--drags":
            drags = int(next(rest))
        elif arg == "--set":
            settings.append(next(rest))
    run(name, drags, settings)
    read(name)


main()
