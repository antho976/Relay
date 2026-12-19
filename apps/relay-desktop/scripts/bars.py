#!/usr/bin/env python3
"""The window's three bars (docs/V5.md, step 2), measured on the stage `stage.py` builds: a
throwaway engine, a stand-in agent and the window inside a hidden compositor. Nothing opens on
the desktop. About four minutes.

    bars.py [--out FILE.json]

1. At rest: a 2,000-message chat open, 12 s to settle, 30 s untouched. Memory is the window's
   share with what was swapped out counted; processor time and wakeups are over every thread.
   Bar: under 150 MiB, and under 1 ms of processor a second.
2. Something moves within 1 s of every event: the stand-in agent runs a whole job in the open
   chat, and the window writes how long each event took from the engine's stamp on it to the
   frame that drew it. Between events the line above the composer counts seconds by itself.
   Bar: no event later than 1,000 ms.
3. A 2,000-message chat scrolls without a dropped frame: all of it read in, then the scrollbar
   dragged from top to bottom and back, twice, while the window draws every frame the display
   offers. Bar: no wait between two frames of 30 ms or more, and 60 frames in every second
   (the display's interval is 16.7 ms; a frame it went without shows as a wait of 33.3).

Build first, as stage.py says. Exits 1 when a bar is missed.
"""
import json, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
OUT = ROOT / "target" / "desktop-stage"
STAGE = [sys.executable, str(HERE / "stage.py")]
# The window is 1600 by 1000: the first project's first two chats (under "Chats", which holds the stage's chat with no folder), the card's Allow key, the scrollbar.
FIRST, SECOND, ALLOW, BAR_X = (120, 302), (120, 336), (630, 804), 1584


def stage(*args):
    done = subprocess.run([*STAGE, *map(str, args)], capture_output=True, text=True, timeout=60)
    assert done.returncode == 0, done.stderr or done.stdout
    return done.stdout


class Up:
    def __init__(self, *args):
        self.args = args

    def __enter__(self):
        (OUT / "state.json").unlink(missing_ok=True)
        self.up = subprocess.Popen([*STAGE, "up", "--session-bus", *map(str, self.args)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        deadline = time.monotonic() + 60
        while not (OUT / "state.json").exists():
            assert self.up.poll() is None and time.monotonic() < deadline, "the stage did not start"
            time.sleep(0.1)
        time.sleep(1.0)
        return self

    def __exit__(self, *_):
        self.up.terminate()
        self.up.wait(timeout=20)
        time.sleep(0.5)


def stat():
    return json.loads(stage("stat"))


def frames(since):
    rows = [json.loads(line) for line in (OUT / "frames.jsonl").read_text().splitlines()]
    return [row for row in rows if row["at"] >= since]


def thumb():
    """The scrollbar thumb's top and bottom, from a picture of the window."""
    from PIL import Image
    stage("move", BAR_X, 500)
    time.sleep(0.3)
    stage("shot", OUT / "bars.png")
    image = Image.open(OUT / "bars.png")
    lit = [y for y in range(45, 990) if sum(image.getpixel((BAR_X, y))) > 120]
    return lit[0], lit[-1]


def rest():
    with Up("--turns", 1000):
        stage("click", *SECOND)
        time.sleep(12)
        a = stat()
        time.sleep(30)
        b = stat()
    return {"held_mib": b["held_mib"], "rss_mib": b["rss_mib"], "cpu_ms_per_s": round((b["cpu_s"] - a["cpu_s"]) * 1000 / 30, 2),
            "wakeups_per_s": round((b["wakeups"] - a["wakeups"]) / 30, 1), "threads": b["threads"]}


def events():
    with Up("--turns", 40, "--live", "--frames"):
        since = time.time()
        stage("click", *FIRST)
        time.sleep(66)           # the job reaches the write it asks about
        stage("click", *ALLOW)
        time.sleep(8)
        rows = [row for row in frames(since) if row["events"]]
    assert rows, "the window heard no event of the open chat"
    return {"events": sum(row["events"] for row in rows), "slowest_event_ms": max(row["slowest_event_ms"] for row in rows)}


def scroll():
    with Up("--turns", 1000, "--frames"):
        stage("click", *SECOND)
        time.sleep(2)
        # To the top until nothing more arrives: the thumb stops shrinking.
        last = None
        for _ in range(12):
            at = thumb()
            if at == last:
                break
            last = at
            stage("drag", BAR_X, (at[0] + at[1]) // 2, 0, 40 - at[0], 90)
            time.sleep(1.5)
        loaded = stat()
        since = time.time()
        for _ in range(2):
            top, bottom = thumb()
            stage("drag", BAR_X, (top + bottom) // 2, 0, 850, 360)
            top, bottom = thumb()
            stage("drag", BAR_X, (top + bottom) // 2, 0, -850, 360)
        rows = frames(since)
    return {"seconds": len(rows), "frames": sum(row["frames"] for row in rows), "fewest_in_a_second": min(row["frames"] for row in rows),
            "longest_wait_ms": max(row["longest_ms"] for row in rows), "late_frames": sum(row["late"] for row in rows), "held_mib_all_read": loaded["held_mib"]}


def main():
    reading = {"rest": rest(), "events": events(), "scroll": scroll()}
    missed = [name for name, miss in [
        ("rest: memory", reading["rest"]["held_mib"] >= 150),
        ("rest: processor", reading["rest"]["cpu_ms_per_s"] >= 1),
        ("events", reading["events"]["slowest_event_ms"] >= 1000),
        ("scroll", reading["scroll"]["late_frames"] > 0 or reading["scroll"]["fewest_in_a_second"] < 60),
    ] if miss]
    reading["missed"] = missed
    text = json.dumps(reading, indent=2)
    print(text)
    if "--out" in sys.argv:
        Path(sys.argv[sys.argv.index("--out") + 1]).write_text(text + "\n")
    sys.exit(1 if missed else 0)


if __name__ == "__main__":
    main()
