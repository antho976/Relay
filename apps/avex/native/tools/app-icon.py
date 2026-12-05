#!/usr/bin/env python3
"""Avex RS's own launcher icon, the kettlebell (Relay design 53, idea 04; the owner's pick of
2026-12-05): a red bell with a flat base, an ink handle, the serif A cast in it.

Writes, from one drawing on a 160-unit tile:
  android/.../drawable/ic_launcher_foreground.xml      the adaptive icon's foreground (108 dp)
  android/.../drawable/ic_launcher_rs_monochrome.xml   its themed-icon layer, the A cut out
  android/.../drawable/ic_stat_avex.xml                the status-bar silhouette (24 dp)
  crates/avex-rs/assets/icons/rs.png                   Appearance's picture of the skin (144 px)

Run from apps/avex/native: `python3 tools/app-icon.py`. Needs fontTools, rsvg-convert and magick.
"""
import math
import pathlib
import subprocess

from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont

ROOT = pathlib.Path(__file__).resolve().parent.parent
RES = ROOT / "android/app/src/main/res/drawable"
GROUND, INK, RED = "110F0C", "F2EFEA", "E23D3D"  # theme.rs: ground, INK, the Red accent

# The drawing, in the tile's 160 units.
HANDLE = (80.0, 53.0, 30.0, 25.0, 13.0)  # centre, radii, stroke
BODY = (80.0, 97.0, 44.0, 41.0)          # centre, radii
BASE = 126.0                             # the bell stands on this line
LETTER = (80.0, 93.5, 46.0)              # the A: centre of its cap box, type size


def num(v):
    return f"{v:.2f}".rstrip("0").rstrip(".")


class Map:
    """Tile units to a target: `k` per unit, then an offset."""

    def __init__(self, k, dx, dy):
        self.k, self.dx, self.dy = k, dx, dy

    def handle(self):
        cx, cy, rx, ry, _ = HANDLE
        x, y, rx, ry = self.dx + cx * self.k, self.dy + cy * self.k, rx * self.k, ry * self.k
        return (f"M{num(x - rx)},{num(y)}a{num(rx)},{num(ry)} 0 1,0 {num(2 * rx)},0"
                f"a{num(rx)},{num(ry)} 0 1,0 {num(-2 * rx)},0Z")

    def stroke(self):
        return num(HANDLE[4] * self.k)

    def body(self):
        cx, cy, rx, ry = BODY
        half = rx * math.sqrt(1 - ((BASE - cy) / ry) ** 2)
        y = self.dy + BASE * self.k
        return (f"M{num(self.dx + (cx - half) * self.k)},{num(y)}A{num(rx * self.k)},{num(ry * self.k)} 0 1 1 "
                f"{num(self.dx + (cx + half) * self.k)},{num(y)}Z")

    def letter(self):
        font = TTFont(ROOT / "crates/avex-rs/assets/fonts/noto_serif_400.ttf")
        glyphs, name = font.getGlyphSet(), font.getBestCmap()[ord("A")]
        cx, cy, size = LETTER
        s = size / font["head"].unitsPerEm
        left = cx - glyphs[name].width * s / 2
        base = cy + font["OS/2"].sCapHeight * s / 2
        pen = SVGPathPen(glyphs, ntos=num)
        k = self.k
        glyphs[name].draw(TransformPen(pen, (s * k, 0, 0, -s * k, self.dx + left * k, self.dy + base * k)))
        return pen.getCommands()


def vector(size, view, comment, paths):
    body = "\n".join(
        "    <path " + " ".join(f'android:{k}="{v}"' for k, v in p.items()) + " />" for p in paths)
    return (f'<?xml version="1.0" encoding="utf-8"?>\n<!-- {comment}\n     Written by tools/app-icon.py: '
            f'change the drawing there and run it again, not this file. -->\n'
            f'<vector xmlns:android="http://schemas.android.com/apk/res/android"\n'
            f'    android:width="{size}dp" android:height="{size}dp"\n'
            f'    android:viewportWidth="{view}" android:viewportHeight="{view}">\n{body}\n</vector>\n')


def main():
    # The launcher shows the middle 72 dp of the 108 dp layer: the tile is that square.
    m = Map(72 / 160, 18, 18)
    (RES / "ic_launcher_foreground.xml").write_text(vector(
        108, 108, "Avex RS's launcher icon: a kettlebell in the accent (theme.rs Red), its handle in ink, the\n"
        "     serif A cast in it, inside the adaptive icon's 66 dp safe zone.", [
            {"pathData": m.handle(), "strokeColor": f"#FF{INK}", "strokeWidth": m.stroke(), "fillColor": "#00000000"},
            {"pathData": m.body(), "fillColor": f"#FF{RED}"},
            {"pathData": m.letter(), "fillColor": f"#FF{GROUND}"},
        ]))
    (RES / "ic_launcher_rs_monochrome.xml").write_text(vector(
        108, 108, "The kettlebell as one colour, the A cut out of it: the launcher icon's themed layer.", [
            {"pathData": m.handle(), "strokeColor": "#FFFFFFFF", "strokeWidth": m.stroke(), "fillColor": "#00000000"},
            {"pathData": m.body() + m.letter(), "fillColor": "#FFFFFFFF", "fillType": "evenOdd"},
        ]))
    # The status bar's 24 dp: the bell alone, as tall as the 20 dp the system leaves a small icon.
    top = HANDLE[1] - HANDLE[3] - HANDLE[4] / 2
    k = 20 / (BASE - top)
    s = Map(k, 12 - 80 * k, 2 - top * k)
    (RES / "ic_stat_avex.xml").write_text(vector(
        24, 24, "The status-bar icon: the launcher's kettlebell as one white silhouette (24 dp).", [
            {"pathData": s.handle(), "strokeColor": "#FFFFFFFF", "strokeWidth": s.stroke(), "fillColor": "#00000000"},
            {"pathData": s.body(), "fillColor": "#FFFFFFFF"},
        ]))
    # Appearance's picture of the skin: the whole tile, square, as the other skins' are.
    p = Map(144 / 160, 0, 0)
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="144" height="144" viewBox="0 0 144 144">'
           f'<rect width="144" height="144" fill="#{GROUND}"/>'
           f'<path d="{p.handle()}" fill="none" stroke="#{INK}" stroke-width="{p.stroke()}"/>'
           f'<path d="{p.body()}" fill="#{RED}"/><path d="{p.letter()}" fill="#{GROUND}"/></svg>')
    out = ROOT / "crates/avex-rs/assets/icons/rs.png"
    png = subprocess.run(["rsvg-convert"], input=svg.encode(), check=True, capture_output=True).stdout
    subprocess.run(["magick", "png:-", f"PNG32:{out}"], input=png, check=True)  # RGBA, as the other skins


main()
