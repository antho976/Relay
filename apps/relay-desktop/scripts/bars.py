#!/usr/bin/env python3
"""The window's three bars (docs/V5.md, step 2), measured on the stage `stage.py` builds: a
throwaway engine, a stand-in agent and the window inside a hidden compositor. Nothing opens on
the desktop. About seven minutes.

    bars.py [--out FILE.json] [--clip FILE.mp4]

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
4. A video in a chat (the stand-in's "clip": `--clip FILE`, copied, else forty seconds it makes), at
   the foot of the 2,000-message chat. At rest with its poster drawn, then after it has played
   three times at 640 wide: no `ffmpeg` or `ffplay` left, under 1 ms of processor a second, under
   150 MiB, and no more held after the third play than after the first (2 MiB, a frame or two
   being given back). While it plays, what the window and each of its children take is said.
   Then the chat scrolled as in 3 with the poster in it: no late frame.

Build first, as stage.py says. Exits 1 when a bar is missed.
"""
import json, os, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
OUT = ROOT / "target" / "desktop-stage"
STAGE = [sys.executable, str(HERE / "stage.py")]
# The window is 1600 by 1000: the first project's first two chats (under "Chats", which holds the stage's chat with no folder), the card's Allow key, the scrollbar.
FIRST, SECOND, ALLOW, BAR_X = (100, 332), (100, 369), (652, 811), 1592
# The clip's card at the foot of the second chat: its play key at rest, then its bar's once played.
PLAY, PAUSE = (787, 664), (587, 771)
CLIP = sys.argv[sys.argv.index("--clip") + 1] if "--clip" in sys.argv else None


def stage(*args):
    done = subprocess.run([*STAGE, *map(str, args)], capture_output=True, text=True, timeout=60)
    assert done.returncode == 0, done.stderr or done.stdout
    return done.stdout


class Up:
    def __init__(self, *args):
        self.args = args

    def __enter__(self):
        (OUT / "state.json").unlink(missing_ok=True)
        env = dict(os.environ, STAGE_CLIP=str(Path(CLIP).resolve())) if CLIP else None
        self.up = subprocess.Popen([*STAGE, "up", "--session-bus", *map(str, self.args)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=env)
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
    lit = [y for y in range(52, 990) if sum(image.getpixel((BAR_X, y))) > 120]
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
        return dragged()


def dragged():
    """The open chat read in to its top, then its scrollbar dragged down and up twice."""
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


def children():
    """The window's children and the processor each has used, in seconds: a player's decoders."""
    pid = json.loads((OUT / "state.json").read_text())["window"]
    found = {}
    for task in os.listdir(f"/proc/{pid}/task"):
        try:
            for child in open(f"/proc/{pid}/task/{task}/children").read().split():
                fields = open(f"/proc/{child}/stat").read().rsplit(")", 1)[1].split()
                found[f"{open(f'/proc/{child}/comm').read().strip()} {child}"] = (int(fields[11]) + int(fields[12])) / os.sysconf("SC_CLK_TCK")
        except OSError:
            pass
    return found


def clipped():
    """The 2,000-message chat open, with the clip's card at its foot."""
    stage("click", *SECOND)
    chats = json.loads(stage("ask", "chat.list", "{}"))["result"]["chats"]
    long = next(chat["session"] for chat in chats if chat["title"].startswith("Step 1"))
    stage("ask", "chat.write", json.dumps({"session": long, "text": "Save the clip"}))
    time.sleep(15)


def at_rest(seconds=20):
    a = stat()
    time.sleep(seconds)
    b = stat()
    return {"held_mib": b["held_mib"], "rss_mib": b["rss_mib"], "cpu_ms_per_s": round((b["cpu_s"] - a["cpu_s"]) * 1000 / seconds, 2), "children": sorted(children())}


def video():
    with Up("--turns", 1000):
        clipped()
        time.sleep(10)
        before = at_rest()
        stage("click", *PLAY)
        time.sleep(3)
        a, kids_a = stat(), children()
        time.sleep(20)
        b, kids_b = stat(), children()
        playing = {"window": round((b["cpu_s"] - a["cpu_s"]) * 100 / 20, 1)}
        playing.update({name.split()[0]: round((kids_b[name] - kids_a[name]) * 100 / 20, 1) for name in kids_a if name in kids_b})
        stage("click", *PAUSE)
        held = []
        for _ in range(3):
            time.sleep(3)
            held.append(stat()["rss_mib"])
            stage("click", *PLAY)
            time.sleep(8)
            stage("click", *PAUSE)
        time.sleep(10)
        held.append(stat()["rss_mib"])
        after = at_rest()
    with Up("--turns", 1000, "--frames"):
        clipped()
        scrolled = dragged()
    return {"rest_before": before, "playing_percent_of_a_core": playing, "rss_mib_after_each_play": held[1:], "rest_after": after,
            "scroll": {key: scrolled[key] for key in ("frames", "fewest_in_a_second", "longest_wait_ms", "late_frames")}}


def main():
    reading = {"rest": rest(), "events": events(), "scroll": scroll(), "video": video()}
    v = reading["video"]
    missed = [name for name, miss in [
        ("rest: memory", reading["rest"]["held_mib"] >= 150),
        ("rest: processor", reading["rest"]["cpu_ms_per_s"] >= 1),
        ("events", reading["events"]["slowest_event_ms"] >= 1000),
        ("scroll", reading["scroll"]["late_frames"] > 0 or reading["scroll"]["fewest_in_a_second"] < 60),
        ("video: at rest", any(rest["children"] or rest["cpu_ms_per_s"] >= 1 or rest["held_mib"] >= 150 for rest in (v["rest_before"], v["rest_after"]))),
        ("video: memory", v["rss_mib_after_each_play"][-1] - v["rss_mib_after_each_play"][0] > 2),
        ("video: scroll", v["scroll"]["late_frames"] > 0 or v["scroll"]["fewest_in_a_second"] < 60),
    ] if miss]
    reading["missed"] = missed
    text = json.dumps(reading, indent=2)
    print(text)
    if "--out" in sys.argv:
        Path(sys.argv[sys.argv.index("--out") + 1]).write_text(text + "\n")
    sys.exit(1 if missed else 0)


if __name__ == "__main__":
    main()
