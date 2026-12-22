#!/usr/bin/env python3
"""Fills the stage with what a person's own Relay holds after some months, for `actions.py`: small
designs for the Library, one of thousands of layers, and notes, one of them long and with pictures.
Prints the ids it made as JSON.

    dress.py [--designs 60] [--layers 2100] [--notes 40]
"""
import argparse, json, socket, sys, uuid
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from actions import OUT


def connect():
    state = json.loads((OUT / "state.json").read_text())
    link = socket.socket(socket.AF_UNIX)
    link.connect(str(Path(state["stage_runtime"]) / "relay-v4" / "test.sock"))
    lines = link.makefile()

    def ask(op, **payload):
        link.sendall((json.dumps({"v": 1, "id": str(uuid.uuid4()), "actor": "user", "op": op, "payload": payload}) + "\n").encode())
        got = json.loads(lines.readline())
        assert got["ok"], (op, got["error"])
        return got["result"]
    return ask


def screen(n, rows):
    """One artboard: a side list, cards of an icon, two lines and a key, 7 layers a row."""
    out = [f'<frame id="s{n}" name="Screen {n}" x={n * 1500} w=1440 h=900 fill=#101010 layout=column pad=24 gap=8>',
           f'<text size=22 weight=600 color=#eeeeee>Screen {n}: what is going on</text>']
    for row in range(rows):
        out.append(f'<row w=fill h=30 pad="4 10" gap=10 fill=#{"1a1a1a" if row % 2 else "161616"} radius=8 align=center><rect w=18 h=18 radius=5 fill=#5b8def/>'
                   f'<text size=13 color=#dddddd>Row {row} of screen {n}</text><text size=12 color=#8a8a8a>a line of words about it, {row * 7 % 13} of them</text>'
                   f'<row pad="2 8" radius=6 fill=#2a2a2a><text size=11 color=#cfcfcf>Open</text></row></row>')
    return "".join(out) + "</frame>"


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--designs", type=int, default=60)
    p.add_argument("--layers", type=int, default=2100)
    p.add_argument("--notes", type=int, default=40)
    a = p.parse_args()
    ask = connect()
    made = {"designs": []}
    for n in range(a.designs):
        made["designs"].append(ask("design.draw", project_id=1, title=f"Small screen {n}", markup=screen(0, 6 + n % 9))["design_id"])
    big, layers, n = None, 0, 0
    while layers < a.layers:
        where = {"design_id": big} if big else {"project_id": 1, "title": "A big one"}
        big = ask("design.draw", markup="".join(screen(n + k, 24) for k in range(3)), **where)["design_id"]
        n, layers = n + 3, layers + 3 * (2 + 24 * 6)
    made["big"] = {"design": big, "layers": layers}
    pictures = OUT / "note-pictures"
    pictures.mkdir(exist_ok=True)
    from PIL import Image
    paths = []
    for k in range(6):
        path = pictures / f"shot{k}.png"
        Image.effect_noise((1600, 1000), 40 + k * 10).convert("RGB").save(path)
        paths.append(str(path))
    for n in range(a.notes):
        body = "\n".join(f"{k + 1}. thing {k} of note {n} to look at and fix one day" for k in range(4 + n % 6))
        ask("notes.create", project_id=1 + n % 2, title=f"Note {n}", body=body)
    long = "\n".join(f"{k + 1}. line {k}: what is wrong here, where it is seen and what it should do instead" + (f"\n![Image 1]({paths[k // 20]})" if k % 20 == 0 else "") for k in range(110))
    made["long_note"] = ask("notes.create", project_id=1, title="The long list", body=long)["id"]
    print(json.dumps(made))


main()
