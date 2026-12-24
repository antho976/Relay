#!/usr/bin/env python3
"""What each everyday action in the window takes, from the press to the picture that answers it,
on the stage (`stage.py up … --repo PATH` started with V5_TIMES=1).

    actions.py [--rounds N] [--out FILE.json] [NAME…]     every action, or the ones named

The window says when a key was pressed, what each request took and when each frame was made
(`src/times.rs`). An action's time is from its press to the end of the first frame after the last
answer it waited for: what a person waits, less the display's own frame. `ui` is what the
window's thread spent making frames in it, `worst` the longest of them, both of which a slow
graphics card does not move.
"""
import argparse, json, os, re, statistics, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = Path(os.environ.get("STAGE_OUT") or HERE.parents[2] / "target" / "desktop-stage")
LOG = OUT / "window.log"
# What the window asks on a clock of its own, whatever a person does.
CLOCKS = {"app.resources.get", "usage.get", "app.status", "machine.turns"}
LINE = re.compile(r"^@([\d.]+) (\w+) ?(.*)$")


def stage(*args):
    return subprocess.run([sys.executable, str(HERE / "stage.py"), *map(str, args)], check=True, capture_output=True, text=True).stdout


def ask(op, payload=None):
    got = json.loads(stage("ask", op, json.dumps(payload or {})))
    assert got.get("ok"), got
    return got["result"]


def said(since):
    with open(LOG, "rb") as log:
        log.seek(since)
        text = log.read().decode(errors="replace")
    return [(float(m[1]), m[2], m[3]) for m in map(LINE.match, text.splitlines()) if m]


def settle(quiet=0.5, most=20.0):
    """Waits until the window has said nothing for `quiet` seconds."""
    size, still, end = -1, time.monotonic(), time.monotonic() + most
    while time.monotonic() < end:
        now = LOG.stat().st_size
        if now != size:
            size, still = now, time.monotonic()
        elif time.monotonic() - still > quiet:
            return
        time.sleep(0.03)


def measured(act, what=None, clocks=()):
    """One action: from the last press it made to the first frame after the last answer it waited
    for (`all`), and to the first frame that shows `what` was pressed for (`ms`): what is drawn from
    what the window knew, or before a part that fills in after it (which files changed), is there
    earlier. `clocks`: requests of a clock's that this action makes too."""
    settle()
    since = LOG.stat().st_size
    act()
    settle()
    lines = said(since)
    begun = [at for at, kind, _ in lines if kind in ("press", "key")]
    assert begun, f"the window heard no press: {lines[:5]}"
    start = begun[-1]
    calls = [(rest.split()[0], round(at - start, 1), float(rest.split()[1])) for at, kind, rest in lines
             if kind == "call" and at >= start and (rest.split()[0] not in CLOCKS or rest.split()[0] in clocks)]
    frames = [(at - start, float(rest.split()[1])) for at, kind, rest in lines if kind == "frame" and at >= start]
    drawn = [(at - start, float(rest)) for at, kind, rest in lines if kind == "drawn" and at >= start]
    last = max((at for _, at, _ in calls), default=0)
    # A frame is said as it ends: the first one begun after the answer has it.
    done = next((at for at, took in frames if at - took >= last), frames[-1][0])
    within = [took for at, took in frames if at <= done]
    seen = next((at - start for at, kind, rest in lines if kind == "shown" and at >= start and rest == what), None)
    assert what is None or seen is not None, f"it never showed {what}: {lines[-8:]}"
    first = done if seen is None else next(at for at, _ in frames if at >= seen)
    return {"ms": first, "all": done, "first": frames[0][0], "ui": sum(within), "worst": max(took for _, took in frames), "frames": len(frames), "all_ui": sum(took for _, took in frames), "calls": calls, "own": sum(took for at, took in drawn if at <= done), "own_worst": max((took for _, took in drawn), default=0)}


def typed(words, window="main"):
    """Each key of `words`: from the key to the end of its frame, and what the frame took."""
    settle()
    since = LOG.stat().st_size
    stage("type", words)
    settle()
    took, own, key = [], [], None
    for at, kind, rest in said(since):
        if kind == "key":
            key = at
        elif kind == "drawn" and key is not None:
            own.append(float(rest))
        elif kind == "frame" and rest.startswith(window) and key is not None:
            took.append((at - key, float(rest.split()[1])))
            key = None
    # The first key of a keyboard just plugged in comes with its map.
    took, own = took[1:], own[1:] or [0]
    return {"ms": statistics.median(t[0] for t in took), "all": statistics.median(t[0] for t in took), "ui": statistics.median(t[1] for t in took), "worst": max(t[1] for t in took), "frames": len(took), "first": 0, "all_ui": sum(t[1] for t in took), "calls": [], "own": statistics.median(own), "own_worst": max(own)}


def click(x, y):
    return lambda: stage("click", x, y)


def do(*steps):
    for step in steps:
        step()
        settle(0.35)


# Where things stand in the stage's window of 1600 by 1000, dressed by dress.py.
NEW, LIBRARY, NOTES, SETTINGS = click(100, 65), click(64, 101), click(64, 137), click(150, 973)
LIVE, LONG, SHORT = click(90, 332), click(90, 369), click(90, 406)
# The panel's key is at the window's corner while it is closed, at the chat's own while it is open.
OPEN, SHUT = click(1488, 23), click(928, 23)
DESIGN, CHANGES, AGENTS, FILES, TERMINAL = click(993, 23), click(1065, 23), click(1138, 23), click(1199, 23), click(1263, 23)
FIELD, NOTES_CLOSE = click(600, 930), click(1278, 180)


def key(name):
    return lambda: stage("key", name)


def actions():
    """Every action in turn: its name, what readies it, and what is measured."""
    yield "Open a chat of 600 messages", [NEW], lambda: measured(LONG)
    yield "Open a chat of one answer", [NEW], lambda: measured(SHORT)
    yield "Type in a chat (one key)", [LONG, FIELD], lambda: typed("the quick brown fox")
    yield "Find a chat (Ctrl K, one letter)", [NEW, key("ctrl+k")], lambda: typed("sidebar", "main")
    yield "Panel on Changes, 2,004 files", [key("escape"), LIVE, OPEN, CHANGES, SHUT], lambda: measured(OPEN, "changes")
    yield "Changes: a small file's diff", [], lambda: measured(click(1010, 197), "diff")
    yield "Changes: a diff of 1,500 places", [], lambda: measured(click(1010, 170), "diff")
    yield "Changes: History", [], lambda: measured(click(1223, 133), "history")
    yield "Panel on Files", [FILES, SHUT], lambda: measured(OPEN, "files")
    yield "Files: open a 15,000-line file", [], lambda: measured(click(1022, 540), "file")
    yield "Files: open a short file", [], lambda: measured(click(1030, 644), "file")
    yield "Files: open a folder", [], lambda: measured(click(986, 254))
    yield "Files: open a second folder", [], lambda: measured(click(986, 176))
    yield "Design, a list of 61", [AGENTS, SHUT, OPEN], lambda: measured(DESIGN, "designs")
    yield "Design: open 2,190 layers", [], lambda: measured(click(1120, 141), "design")
    yield "Panel on Agents", [AGENTS, SHUT], lambda: measured(OPEN)
    yield "Another chat, panel open", [CHANGES], lambda: measured(LONG, "changes")
    yield "Library, 61 designs", [SHUT, NEW], lambda: measured(LIBRARY)
    yield "Library again", [NEW], lambda: measured(LIBRARY)
    yield "Settings", [NEW], lambda: measured(SETTINGS)
    yield "Notes window, on a note of 110 lines", [NEW], lambda: measured(NOTES)
    yield "Notes: type in it (one key)", [click(900, 557)], lambda: typed("the quick brown fox", "notes")
    yield "Notes: open a short note", [], lambda: measured(click(437, 344))
    yield "Notes: back to the long one", [], lambda: measured(click(437, 281))


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--rounds", type=int, default=1)
    p.add_argument("--out")
    p.add_argument("only", nargs="*")
    a = p.parse_args()
    rows = {}
    for nth in range(a.rounds):
        every = list(actions())
        wanted = [not a.only or any(word.lower() in name.lower() for word in a.only) for name, _, _ in every]
        # Nothing after the last one named need be done.
        for (name, ready, act), measure in list(zip(every, wanted))[:len(wanted) - wanted[::-1].index(True)]:
            do(*ready)
            if not measure:
                # Still done, unmeasured: the next one starts from where it leaves the window.
                act()
                continue
            got = act()
            rows.setdefault(name, []).append(got)
            print(f"{name:<40} {got['ms']:8.1f} ms  all {got['all']:7.1f}   ui {got['ui']:7.1f}  worst {got['worst']:6.1f}  own {got['own']:6.1f} worst {got['own_worst']:5.1f}  frames {got['frames']:3}  " + " ".join(f"{op}@{at:.0f}({took:.0f})" for op, at, took in got["calls"][:8]), flush=True)
        do(*[NOTES_CLOSE] * wanted[-1], NEW)
    if a.out:
        Path(a.out).write_text(json.dumps(rows, indent=1))


if __name__ == "__main__":
    main()
