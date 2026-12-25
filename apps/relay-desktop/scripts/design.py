#!/usr/bin/env python3
"""What Design costs in the window, on the stage (`stage.py up`, started with V5_TIMES=1 and dressed by
`dress.py`): opening it, an artboard moved under the hand, a change of the agent's drawn, a change said
plainly ("make it green") done with no agent, and what the window takes at rest with a design open.

    design.py [--rounds N] [--out FILE.json]

Times are `actions.py`'s: from the press to the end of the first frame that answers it. About a minute."""
import argparse, json, os, statistics, time
from pathlib import Path

from actions import LIVE, LOG, PANEL, ask, click, do, key, measured, said, settle, stage

TAB, HOME, FIELD = click(963, 62), click(1034, 102), click(1200, 954)


def row(design):
    """The design's row in the list, which has what was changed last on top."""
    order = [one["id"] for one in ask("design.list", {"project_id": 1})["designs"]]
    return click(1000, 167 + 30 * order.index(design))


def rest(seconds=12):
    """The window's processor time and memory with nothing going on."""
    pid = json.loads((LOG.parent / "state.json").read_text())["window"]
    spent = lambda: sum(map(int, Path(f"/proc/{pid}/stat").read_text().rsplit(")", 1)[1].split()[11:13])) * 1000 / os.sysconf("SC_CLK_TCK")
    settle(1.5)
    was = spent()
    time.sleep(seconds)
    rss = next(int(line.split()[1]) for line in Path(f"/proc/{pid}/smaps_rollup").read_text().splitlines() if line.startswith("Pss:"))
    return {"cpu_ms_s": (spent() - was) / seconds, "pss_mib": rss / 1024}


def moved():
    """The page moved by the wheel: what each frame took on the window's thread."""
    settle()
    since = LOG.stat().st_size
    for n in range(12):
        stage("scroll", 1264, 500, 3 if n % 4 < 2 else -3)
    settle()
    took = [float(rest.split()[1]) for _, kind, rest in said(since) if kind == "frame"]
    return {"ms": statistics.median(took), "worst": max(took), "frames": len(took)}


def drawn_by_agent(design, n):
    """One layer changed by a call, as an agent's: from the engine's word of it to the frame."""
    settle()
    since = LOG.stat().st_size
    ask("design.draw", {"design_id": design, "markup": f'<text id=now x=40 y=40 size=20 color=#eeeeee>Change {n} at {time.time():.0f}</text>'})
    settle()
    lines = said(since)
    told = next(at for at, kind, rest in lines if kind == "told" and rest.startswith("design."))
    frame = next(at for at, kind, _ in reversed(lines) if kind == "frame")
    return {"ms": frame - told, "worst": max(float(rest.split()[1]) for _, kind, rest in lines if kind == "frame")}


def plainly():
    """Enter on words that need no agent: to the end of the first frame that has the change, and to
    the engine's answer that keeps it."""
    settle()
    since = LOG.stat().st_size
    stage("key", "enter")
    settle()
    lines = said(since)
    start = next(at for at, kind, rest in lines if kind == "key" and rest == "enter")
    kept = next((at for at, kind, rest in lines if kind == "call" and rest.startswith("design.apply")), None)
    assert kept is not None and not any(rest.startswith("chat.write") for _, kind, rest in lines if kind == "call"), "it went to the agent"
    # The frame said with the press began with it; the next is the one the press asked for.
    frames = [(at, float(rest.split()[1])) for at, kind, rest in lines if kind == "frame" and at > start + 1]
    return {"ms": frames[0][0] - start, "kept": kept - start, "worst": max(took for _, took in frames)}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--rounds", type=int, default=3)
    p.add_argument("--out")
    p.add_argument("--plain", action="store_true", help="the plain changes too: a build without them sends the words to the agent")
    p.add_argument("--panel", action="store_true", help="the panel is closed: open it first")
    a = p.parse_args()
    designs = ask("design.list", {"project_id": 1})["designs"]
    big, small = max(designs, key=lambda one: one["nodes"])["id"], next(one["id"] for one in designs if one["nodes"] == 45)
    do(LIVE, *([PANEL] if a.panel else []), TAB)
    rows = {}
    note = lambda name, got: rows.setdefault(name, []).append(got)
    for n in range(a.rounds):
        note("open a design of 44 layers", measured(row(small), "design"))
        if a.plain:
            was = ask("design.read", {"design_id": small})["markup"]
            do(click(1150, 404), FIELD)
            for words in ("make it green", "radius 14", "darker"):
                do(lambda: stage("type", words))
                note(f'"{words}", no agent', plainly())
            do(*[key("ctrl+z")] * 3)
            assert ask("design.read", {"design_id": small})["markup"] == was, "Ctrl Z three times did not take three changes back"
        do(key("escape"), HOME)
        note("open 2,190 layers", measured(row(big), "design"))
        note("move 2,190 layers (a frame)", moved())
        note("an agent's change of 2,190 layers", drawn_by_agent(big, n))
        do(HOME)
    note("at rest, a design open", rest())
    out = {}
    for name, got in rows.items():
        out[name] = {field: round(statistics.median(one[field] for one in got), 2) for field in got[0] if isinstance(got[0][field], (int, float))}
        print(f"{name:38}", " ".join(f"{field}={value}" for field, value in out[name].items() if field in ("ms", "worst", "kept", "frames", "ui", "cpu_ms_s", "pss_mib")))
    if a.out:
        Path(a.out).write_text(json.dumps(out, indent=1))


main()
