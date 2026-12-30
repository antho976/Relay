#!/usr/bin/env python3
"""Is what is wrong with a model found on a photograph of what it should be, and is nothing said when nothing is wrong?

    trial.py <relay-art> <folder> [names ..] [KINDS=right,one,two,colour] [JOBS=2]

Fourteen things made here with numpy (parts as materials, or all of one stuff, or all of one piece), each drawn by the path tracer from a camera of its own as
"photograph"; then the same thing with one or two of its measures changed by a known amount is laid beside that picture by `match`. Told is what of the changes
is said, by part, kind and amount, and what is said besides. Nothing of this is a reference anybody else should use: it is made to be spoilt.
"""
import json, os, re, struct, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

# ---- shapes, z up, the front to -y, metres
def ring(n): a = np.arange(n) * 2 * np.pi / n; return np.stack([np.cos(a), np.sin(a)], 1)
def grid(p, shut=True):
    """Points in rows, each row a closed ring: triangles, and lids on both ends."""
    p = np.asarray(p, float); r, n = p.shape[:2]; v = p.reshape(-1, 3); f = []
    for i in range(r - 1):
        for k in range(n): a, b = i * n + k, i * n + (k + 1) % n; f += [(a, b, a + n), (b, b + n, a + n)]
    if shut:
        for row, turn in ((0, 1), (r - 1, 0)):
            c = len(v); v = np.vstack([v, p[row].mean(0)])
            for k in range(n): a, b = row * n + k, row * n + (k + 1) % n; f.append((c, b, a) if turn else (c, a, b))
    return v, np.array(f)
def lathe(prof, at=(0, 0, 0), n=48): return grid([[(x * r + at[0], y * r + at[1], z + at[2]) for x, y in ring(n)] for r, z in prof])
def tube(path, r, n=20, flat=1.):
    """Round a path: r one number or one a point; `flat`: how thick it is across its bend."""
    p = np.asarray(path, float); r = np.broadcast_to(r, len(p)); d = np.gradient(p, axis=0); d /= np.linalg.norm(d, axis=1)[:, None]
    up = np.array([0., 1., 0.]) if abs(d[:, 1]).max() < .9 else np.array([1., 0., 0.]); rows = []
    for q, w, s in zip(p, d, r): a = np.cross(up, w); a /= np.linalg.norm(a); b = np.cross(w, a); rows.append([q + a * x * s + b * y * s * flat for x, y in ring(n)])
    return grid(rows)
def box(size, at, bev=.12):
    w, d, h = np.array(size) / 2; b = min(size) * bev; c = np.array([(-w + b, -d), (w - b, -d), (w, -d + b), (w, d - b), (w - b, d), (-w + b, d), (-w, d - b), (-w, -d + b)]); k = np.array([1 - b / w, 1 - b / d])
    return grid([[(x + at[0], y + at[1], z + at[2]) for x, y in c * s] for s, z in ((k, -h), (1, -h + b), (1, h - b), (k, h))])
def moved(m, by): return m[0] + np.array(by), m[1]
def ease(p, n=40):
    """A smooth way through points."""
    p = np.asarray(p, float); t = np.linspace(0, len(p) - 1, n); q = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]]); i = np.minimum(t.astype(int), len(p) - 2); u = (t - i)[:, None]; a, b, c, d = (q[i + k] for k in range(4))
    return .5 * (2 * b + (c - a) * u + (2 * a - 5 * b + 4 * c - d) * u ** 2 + (3 * b - a - 3 * c + d) * u ** 3)

# ---- the things: a function of its measures, that gives {part: [meshes]}
def mug(body_h=.095, body_r=.041, loop_h=.064, loop_out=.034, loop_z=.049, loop_r=.0055):
    r, h = body_r, body_h; b = [(r * .9, 0), (r, .006), (r, h - .002), (r - .002, h), (r - .005, h - .002), (r - .005, .01), (.002, .008)]
    t = np.linspace(-1, 1, 30); p = [(r - .004 + loop_out * (1 - abs(x) ** 2.6), 0, loop_z + loop_h / 2 * np.sin(x * np.pi / 2)) for x in t]
    return {"Body": [lathe(b)], "Handle": [tube(p, loop_r, flat=1.5)]}
def hammer(long=.27, thick=.0135, head=.105, head_h=.027, claw=.062):
    shaft = tube([(0, 0, z * long) for z in np.linspace(0, 1, 24)], [thick * (1.12 - .3 * np.exp(-((z - .55) / .2) ** 2) + .1 * (z < .1)) for z in np.linspace(0, 1, 24)], flat=.75)
    z = long - .004; face = tube([(x, 0, z) for x in (-head * .55, -head * .52, -head * .3, -head * .28, 0)], [head_h * .52, head_h * .56, head_h * .56, head_h * .42, head_h * .45])
    c = [tube(ease([(0, s * .004, z), (claw * .5, s * .008, z + .002), (claw, s * .012, z - .02)], 16), np.linspace(head_h * .42, .003, 16), flat=.45) for s in (-1, 1)]
    return {"Handle": [shaft], "Head": [face], "Claw": c}
def bottle(body_h=.16, body_r=.036, neck_h=.062, neck_r=.0135, cap_r=.0162, cap_h=.022, label_h=.07, label_z=.075):
    s = np.linspace(0, 1, 10); sh = [(body_r + (neck_r - body_r) * (3 * t ** 2 - 2 * t ** 3), body_h + .03 * t) for t in s]; top = body_h + .03 + neck_h
    return {"Glass": [lathe([(body_r * .92, 0), (body_r, .005)] + sh + [(neck_r, top)])], "Cap": [lathe([(cap_r, top - cap_h * .7), (cap_r, top + cap_h * .25), (cap_r * .93, top + cap_h * .3)])],
            "Label": [lathe([(body_r + .0006, label_z - label_h / 2), (body_r + .0006, label_z + label_h / 2)])]}
def table(w=1.2, d=.7, h=.74, top=.035, leg=.06, shelf_z=.2):
    legs = [box((leg, leg, h - top), (x * (w / 2 - .08), y * (d / 2 - .08), (h - top) / 2)) for x in (-1, 1) for y in (-1, 1)]
    return {"Top": [box((w, d, top), (0, 0, h - top / 2))], "Legs": legs, "Shelf": [box((w - .16, d - .16, .022), (0, 0, shelf_z))]}
def lamp(base_r=.085, stem_h=.3, stem_r=.009, shade_r=.13, shade_h=.17, shade_top=.075, shade_z=0.):
    z = stem_h - .06 + shade_z
    return {"Base": [lathe([(base_r, 0), (base_r, .014), (base_r * .6, .026), (.014, .034)])], "Stem": [lathe([(stem_r, .02), (stem_r, stem_h * .5), (stem_r * 1.9, stem_h * .52), (stem_r, stem_h * .55), (stem_r, stem_h)])],
            "Shade": [lathe([(shade_r, z), (shade_top, z + shade_h), (shade_top - .002, z + shade_h), (shade_r - .002, z)])]}
def axe(long=.62, thick=.016, bend=.05, blade_h=.13, blade_out=.13, foot=.03):
    t = np.linspace(0, 1, 40); p = [(foot * max(0, 1 - x / .15) ** 2 - bend * np.sin(np.pi * x) * .5, 0, x * long) for x in t]
    z = long - .055; rows = []
    for x, h, y in ((-.035, .055, .014), (.02, .055, .016), (.06, .07, .009), (blade_out, blade_h, .0008)): rows.append([(x, -y, z - h / 2), (x, y, z - h / 2), (x, y, z), (x, y, z + h / 2 * .8), (x, -y, z + h / 2 * .8), (x, -y, z)])
    return {"Shaft": [tube(p, thick * (1 + .35 * np.exp(-(t / .06) ** 2)), flat=.7)], "Blade": [grid(rows)]}
def kettle(body_r=.095, body_h=.13, spout=.09, spout_up=.075, spout_r=.013, knob_r=.012, knob_h=.026, arch_h=.095, lid_r=.05):
    s = np.linspace(.02, 1, 18); b = [(body_r * np.sin(np.pi * (.22 + .62 * t)) ** .7, body_h * t) for t in s]; top = body_h
    sp = ease([(body_r * .8, 0, .035), (body_r + spout * .35, 0, .045), (body_r + spout * .62, 0, .04 + spout_up * .7), (body_r + spout, 0, .04 + spout_up + .012)], 30)
    a = np.linspace(0, np.pi, 40)
    return {"Pot": [lathe(b)], "Spout": [tube(sp, np.linspace(spout_r * 1.7, spout_r * .8, 30))], "Lid": [lathe([(lid_r, top - .012), (lid_r * .95, top + .004), (lid_r * .4, top + .014), (.004, top + .016)])],
            "Knob": [lathe([(knob_r * .5, top + .01), (knob_r * .6, top + knob_h * .6), (knob_r, top + .01 + knob_h * .6), (knob_r * .8, top + .01 + knob_h), (.001, top + .012 + knob_h)])],
            "Grip": [tube([(-np.cos(x) * body_r * .82, 0, body_h * .8 + arch_h * np.sin(x)) for x in a], .006)]}
def chair(seat_w=.44, seat_d=.42, seat_z=.45, leg=.036, back_h=.46, slats=3, back_lean=.06):
    x, y = seat_w / 2 - .02, seat_d / 2 - .02
    legs = [box((leg, leg, seat_z), (a * x, b * y, seat_z / 2)) for a in (-1, 1) for b in (-1, 1)]
    lean = lambda z: y + back_lean * (z - seat_z) / back_h
    posts = [tube([(a * x, lean(z), z) for z in np.linspace(seat_z, seat_z + back_h, 6)], leg * .5, n=8) for a in (-1, 1)]
    sl = [box((seat_w - .04, .014, .06), (0, lean(seat_z + back_h * k), seat_z + back_h * k)) for k in np.linspace(.35, .93, slats)]
    return {"Seat": [box((seat_w, seat_d, .03), (0, 0, seat_z))], "Legs": legs, "Posts": posts, "Slats": sl}
def sword(blade=.72, wide=.022, guard=.105, guard_h=.014, grip=.105, grip_r=.0125, pommel=.022):
    rows = [[(x * w, y * .003, z) for x, y in ((-1, 0), (0, -1), (1, 0), (0, 1))] for z, w in ((0, wide), (blade * .8, wide * .8), (blade * .95, wide * .5), (blade, .0005))]
    return {"Blade": [grid(rows)], "Guard": [box((guard * 2, .02, guard_h), (0, 0, -guard_h / 2))], "Grip": [lathe([(grip_r * .9, -guard_h - grip), (grip_r * 1.15, -guard_h - grip * .5), (grip_r * .9, -guard_h)])],
            "Pommel": [lathe([(.002, -pommel), (pommel * .75, -pommel * .7), (pommel, 0), (pommel * .75, pommel * .7), (.002, pommel)], (0, 0, -guard_h - grip - pommel * .7))]}
def vase(h=.3, belly=.085, belly_z=.38, neck=.03, foot=.045, lip=.048):
    t = np.linspace(0, 1, 60); k = np.interp(t, [0, belly_z * .45, belly_z, (1 + belly_z) / 2 + .1, .9, 1], [foot, (foot + belly) * .56, belly, neck * 1.25, neck, lip])
    k = np.convolve(np.pad(k, 4, "edge"), np.ones(9) / 9, "valid")
    return {"Clay": [lathe([(r, h * x) for r, x in zip(k, t)])]}
def cane(long=.88, bend_z=.74, hook=.065, thick=.0125):
    s = np.linspace(0, np.pi * .95, 24); z0 = bend_z; k = long - bend_z
    p = [(0, 0, z) for z in np.linspace(0, z0, 30)] + [(hook * (1 - np.cos(a)), 0, z0 + k * np.sin(a)) for a in s[1:]]
    return {"Wood": [tube(p, thick)]}
def stool(seat_r=.17, seat_t=.035, h=.45, leg_r=.016, out=.16, rail_z=.17):
    a = np.array([90, 210, 330]) * np.pi / 180; k = lambda z: .1 + (out - .1) * (1 - z / h); m = [lathe([(seat_r * .94, h), (seat_r, h + .008), (seat_r, h + seat_t - .008), (seat_r * .94, h + seat_t)])]
    m += [tube([(np.cos(x) * k(z), np.sin(x) * k(z), z) for z in np.linspace(0, h, 6)], np.linspace(leg_r * .75, leg_r, 6)) for x in a]
    m += [tube([(np.cos(x) * k(rail_z), np.sin(x) * k(rail_z), rail_z), (np.cos(y) * k(rail_z), np.sin(y) * k(rail_z), rail_z)], .009, n=10) for x, y in zip(a, np.roll(a, 1))]
    return {"Beech": m}
def lantern(base=.07, glass_r=.045, glass_h=.12, roof_r=.075, roof_h=.05, ring_r=.03):
    t = np.linspace(-.35 * np.pi, 1.35 * np.pi, 40); z = .03 + glass_h
    return {"Base": [box((base * 2, base * 2, .03), (0, 0, .015))], "Pane": [lathe([(glass_r, .03), (glass_r * 1.12, .03 + glass_h * .5), (glass_r, z)])], "Roof": [lathe([(roof_r, z), (roof_r * .9, z + .008), (.012, z + roof_h), (.012, z + roof_h + .01)])],
            "Ring": [tube([(np.cos(a) * ring_r, 0, z + roof_h + .006 + ring_r * .82 + np.sin(a) * ring_r) for a in t], .0035, n=10)],
            "Bars": [tube([(x * base * .85, y * base * .85, .02), (x * base * .7, y * base * .7, z + .004)], .0045, n=8) for x in (-1, 1) for y in (-1, 1)]}
def pistol(barrel=.24, barrel_r=.0105, grip=.1, grip_lean=.035, stock=.17, guard_r=.02):
    st = box((stock, .024, .03), (.02, 0, 0)); g = tube(ease([(.09, 0, .0), (.105, 0, -.03), (.105 + grip_lean, 0, -grip)], 20), np.linspace(.017, .021, 20), flat=.7)
    b = tube([(x, 0, .017) for x in (-barrel + .06, -barrel + .065, 0, .06)], [barrel_r * .8, barrel_r, barrel_r * 1.15, barrel_r * 1.3]); a = np.linspace(.05 * np.pi, .95 * np.pi, 24)
    return {"Walnut": [st, g], "Barrel": [b], "Brass": [tube([(.055 + guard_r * 1.4 * np.cos(x), 0, -.013 - guard_r * np.sin(x)) for x in a], .0026, n=8)]}

COLOR = {"Body": "#8fa7b8", "Handle": "#b5834e", "Head": "#7c7f84", "Claw": "#6e7175", "Glass": "#2f5a3c", "Cap": "#b3262a", "Label": "#e8dcc0", "Top": "#a8743f", "Legs": "#4a3626", "Shelf": "#8c6238", "Base": "#3c3c42", "Stem": "#b08a3c",
         "Shade": "#e6d9ba", "Shaft": "#b98a55", "Blade": "#9a9da3", "Pot": "#a8482c", "Spout": "#a8482c", "Lid": "#c05a38", "Knob": "#2a2420", "Grip": "#2e2622", "Seat": "#9a6a3e", "Posts": "#6b4a2e", "Slats": "#a8784a", "Guard": "#a98a42",
         "Pommel": "#a98a42", "Clay": "#b56a42", "Wood": "#7a4f2c", "Beech": "#c79a62", "Pane": "#d9e3df", "Roof": "#3f5a52", "Ring": "#8a8a8a", "Bars": "#3f5a52", "Walnut": "#5a3a22", "Barrel": "#54585e", "Brass": "#b9923e"}
METAL = {"Head", "Claw", "Blade", "Stem", "Guard", "Pommel", "Ring", "Barrel", "Brass"}

def write(path, parts, colour=None):
    """A .glb as somebody's own code writes one: a node, a mesh and a material for each part, normals smooth where it is round."""
    j = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": []}], "nodes": [], "meshes": [], "materials": [], "accessors": [], "bufferViews": [], "buffers": [{}]}; data = b""
    def put(a, kind, comp, target):
        nonlocal data
        j["bufferViews"].append({"buffer": 0, "byteOffset": len(data), "byteLength": a.nbytes, "target": target}); j["accessors"].append({"bufferView": len(j["bufferViews"]) - 1, "componentType": comp, "count": len(a), "type": kind})
        if kind == "VEC3" and target == 34962: j["accessors"][-1].update(min=[float(x) for x in a.min(0)], max=[float(x) for x in a.max(0)])
        data += a.tobytes() + b"\0" * (-a.nbytes % 4); return len(j["accessors"]) - 1
    for name, ms in parts.items():
        P, N = [], []
        for v, f in ms:
            t = v[f]; n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]); at = np.zeros_like(v); u = n / np.maximum(np.linalg.norm(n, axis=1), 1e-20)[:, None]
            for k in range(3): np.add.at(at, f[:, k], n)
            at /= np.maximum(np.linalg.norm(at, axis=1), 1e-20)[:, None]; s = at[f]; hard = np.einsum("tkc,tc->tk", s, u) < .8; s[hard] = np.repeat(u[:, None], 3, 1)[hard]
            P.append(t.reshape(-1, 3)); N.append(s.reshape(-1, 3))
        p, n = (np.concatenate(x) for x in (P, N)); q = lambda a: np.stack([a[:, 0], a[:, 2], -a[:, 1]], 1).astype("<f4")
        c = (colour or {}).get(name, COLOR[name]); lin = [(int(c[i:i + 2], 16) / 255) ** 2.2 for i in (1, 3, 5)]; i = len(j["meshes"])
        j["materials"].append({"name": name, "pbrMetallicRoughness": {"baseColorFactor": lin + [1], "metallicFactor": 1. if name in METAL else 0., "roughnessFactor": .35 if name in METAL else .6}})
        j["meshes"].append({"name": name, "primitives": [{"attributes": {"POSITION": put(q(p), "VEC3", 5126, 34962), "NORMAL": put(q(n), "VEC3", 5126, 34962)}, "indices": put(np.arange(len(p), dtype="<u4"), "SCALAR", 5125, 34963), "material": i}]})
        j["nodes"].append({"name": name, "mesh": i}); j["scenes"][0]["nodes"].append(i)
    j["buffers"][0]["byteLength"] = len(data); t = json.dumps(j).encode(); t += b" " * (-len(t) % 4)
    with open(path, "wb") as o: o.write(struct.pack("<III", 0x46546C67, 2, 28 + len(t) + len(data)) + struct.pack("<II", len(t), 0x4E4F534A) + t + struct.pack("<II", len(data), 0x004E4942) + data)

# ---- the photographs: which way each is taken, by what light, before what
VIEWS = {  # name: (turn, tilt, lens), light, ground
    "mug": ((25, 18, 60), "studio", "#33302e"), "hammer": ((8, 14, 70), "product", "#5a6b78"), "bottle": ((15, 8, 85), "soft", "#c9b9a0"), "table": ((32, 16, 45), "studio", "#8d97a0"), "lamp": ((-20, 10, 60), "day", "#4f5a63"),
    "axe": ((-6, 9, 85), "studio", "#3e4a52"), "kettle": ((18, 16, 55), "product", "#7f8c80"), "chair": ((35, 14, 50), "soft", "#d6d8da"), "sword": ((4, 5, 90), "studio", "#54484a"), "vase": ((0, 12, 70), "day", "#7d8f9c"),
    "cane": ((10, 8, 70), "studio", "#a9b4ba"), "stool": ((20, 20, 50), "product", "#4a565e"), "lantern": ((22, 12, 60), "soft", "#b7a58c"), "pistol": ((-5, 6, 85), "studio", "#8f9a94")}
# What is changed, by how much, and what ought to be said of it: the part, a word of the kind, and which way.
WRONG = {
    "mug": [({"loop_h": 1.15}, "Handle", "long|tall|large", 1), ({"loop_out": 1.2}, "Handle", "wide|far|out|large", 1), ({"loop_z": "+.012"}, "Handle", "high", 1), ({"body_h": 1.12}, "Body", "tall|high|long", 1), ({"loop_r": 1.35}, "Handle", "thick", 1)],
    "hammer": [({"long": 1.12}, "Handle", "long|tall", 1), ({"head_h": 1.2}, "Head", "thick|high|large|tall", 1), ({"claw": 1.25}, "Claw", "long|large|wide|far", 1), ({"thick": 1.2}, "Handle", "thick|wide", 1)],
    "bottle": [({"cap_r": 1.1}, "Cap", "wide|thick|large", 1), ({"neck_h": 1.2}, "Glass", "long|tall|high|low", 1), ({"body_r": .9}, "Glass", "narrow|thin", -1), ({"label_z": "+.012"}, "Label", "high", 1), ({"cap_h": 1.3}, "Cap", "tall|high|long|large", 1)],
    "table": [({"h": 1.1}, "Legs", "long|tall", 1), ({"leg": 1.3}, "Legs", "thick|wide", 1), ({"shelf_z": "+.06"}, "Shelf", "high", 1), ({"top": 1.6}, "Top", "thick|tall|high", 1), ({"w": .92}, "Top|Legs|Shelf|all of it", "narrow|short|small", -1)],
    "lamp": [({"shade_r": 1.12}, "Shade", "wide|large", 1), ({"stem_h": 1.15}, "Stem", "long|tall", 1), ({"base_r": .85}, "Base", "narrow|small", -1), ({"shade_h": 1.18}, "Shade", "tall|high|long", 1)],
    "axe": [({"bend": 1.8}, "Shaft", "bend|bent|bow|curve", 1), ({"long": 1.1}, "Shaft", "long|tall", 1), ({"blade_h": 1.2}, "Blade", "high|tall|wide|long|large", 1), ({"blade_out": 1.18}, "Blade", "wide|long|far|large", 1)],
    "kettle": [({"spout": 1.2}, "Spout", "long|wide|far|large", 1), ({"spout_up": 1.25}, "Spout", "tall|high|long|large", 1), ({"knob_r": 1.3}, "Knob", "wide|large|thick", 1), ({"arch_h": 1.15}, "Grip", "high|tall|long|large", 1), ({"lid_r": 1.12}, "Lid", "wide|large", 1)],
    "chair": [({"back_h": 1.12}, "Posts|Slats", "long|tall|high", 1), ({"seat_z": 1.1}, "Legs", "long|tall", 1), ({"leg": 1.3}, "Legs|Posts", "thick|wide", 1), ({"seat_w": .92}, "Seat|Slats|Legs|all of it", "narrow|small|short", -1)],
    "sword": [({"guard": 1.15}, "Guard", "long|wide", 1), ({"grip": 1.25}, "Grip", "long|tall", 1), ({"wide": 1.2}, "Blade", "wide|thick", 1), ({"pommel": 1.2}, "Pommel", "large|wide|thick", 1)],
    "vase": [({"belly": 1.1}, "Clay", "wide", 1), ({"belly_z": "+.06"}, "Clay", "high", 1), ({"neck": 1.2}, "Clay", "wide", 1), ({"foot": .82}, "Clay", "narrow", -1)],
    "cane": [({"bend_z": "-.05"}, "Wood", "low|long", -1), ({"hook": 1.2}, "Wood", "wide|far|out", 1), ({"thick": 1.25}, "Wood", "thick", 1)],
    "stool": [({"seat_r": 1.1}, "Beech", "wide|large", 1), ({"leg_r": 1.3}, "Beech", "thick", 1), ({"rail_z": "+.04"}, "Beech", "high", 1), ({"h": 1.1}, "Beech", "long|tall|high", 1)],
    "lantern": [({"roof_r": 1.12}, "Roof", "wide|large", 1), ({"glass_r": 1.15}, "Pane", "wide|thick|large", 1), ({"ring_r": 1.25}, "Ring", "large|wide|tall|high", 1), ({"roof_h": 1.3}, "Roof", "tall|high", 1)],
    "pistol": [({"barrel": 1.12}, "Barrel", "long", 1), ({"grip": 1.15}, "Walnut", "long|tall|high", 1), ({"grip_lean": 1.7}, "Walnut", "lean|turn|bent|bend|wide|far", 1), ({"barrel_r": 1.25}, "Barrel", "thick|wide", 1)]}
PAINT = {"mug": ("Handle", "#d9b07a", "lighter|yellower"), "table": ("Top", "#7d4a26", "darker"), "kettle": ("Lid", "#c05a88", "redder|bluer|pink|purple"), "sword": ("Grip", "#6e2622", "redder|orange"), "axe": ("Shaft", "#c98f7a", "redder|lighter"), "chair": ("Seat", "#9a7f3e", "greener|yellower")}

def made(name, change):
    f = globals()[name]; std = dict(zip(f.__code__.co_varnames, f.__defaults__)); std.update({k: std[k] + float(v) if isinstance(v, str) else std[k] * v for k, v in change.items()})
    return f(**{k: std[k] for k in f.__code__.co_varnames[:f.__code__.co_argcount]})
def ask(tool, root, *words):
    p = subprocess.run([tool, "--local", "--root", root, *words], capture_output=True, text=True, env={**os.environ, "RELAY_ART_GPU": "0"}); line = [x for x in p.stdout.splitlines() if x.startswith("{")]
    return json.loads(line[-1]) if line else {"error": p.stderr[-400:]}
def view_of(name, view):
    """The first is the one of VIEWS; the others are from another side, higher or lower, by another lens and light, before another ground."""
    (turn, tilt, lens), light, ground = VIEWS[name]
    if view == 1: return turn, tilt, lens, light, ground
    k = list(VIEWS).index(name) + view; lights = ["studio", "soft", "day", "product"]; grounds = ["#3a3f38", "#c8ccd0", "#7a6a5c", "#4a5a70", "#b8b09c"]
    return turn + (35 if k % 2 else -40), 6 + 7 * (k % 4), (35, 50, 100)[k % 3], lights[k % 4], grounds[k % 5]
def photograph(tool, root, name, view=1):
    out = f"photo/{name}{'' if view == 1 else view}.png"
    if os.path.exists(f"{root}/{out}"): return out
    turn, tilt, lens, light, ground = view_of(name, view); write(f"{root}/{name}.glb", made(name, {}))
    r = ask(tool, root, "render", f"{name}.glb", json.dumps({"camera": {"turn": turn, "tilt": tilt, "lens": lens, "fill": .8}, "light": light, "floor": ground, "size": [720, 560], "samples": 24, "noise": .1, "out": out})); assert os.path.exists(f"{root}/{out}"), r
    return out

# ---- is it found
SMALL = r"low|short|narrow|thin|small|little|left|anticlockwise|less"
def right_way(text, kind, sign):
    """Whether it says the part is off that way: `sign` 1 the model has more than the photograph."""
    word = r"tall|high|long|large|wide|thick|far|deep" if sign > 0 else r"short|low|narrow|thin|small|little|shallow"
    return bool(re.search(word, text)) or bool(re.search(r"turned|bend|middle|end is|foot|top", text) and re.search(kind, text + " bent turn lean bow curve"))
def trial(tool, root, name, change, tag, colour=None, view=1):
    f = f"{name}_{tag}.glb"; write(f"{root}/{f}", made(name, change), colour)
    os.makedirs(f"{root}/k/{name}_{tag}", exist_ok=True)
    return ask(tool, root, "match", f, json.dumps({"reference": {"path": photograph(tool, root, name, view), "camera": f"{name}_{tag}_{view}"}}))
def lines(a): return a.get("differs", [])
def run(tool, root, names, kinds, jobs, view=1):
    todo = []
    for n in names:
        photograph(tool, root, n, view)
        if "right" in kinds: todo.append((n, {}, "right", None, None))
        if "one" in kinds: todo += [(n, w[0], f"one{i}", w, None) for i, w in enumerate(WRONG[n])]
        # Two faults at once: of the first and the last part there is something to say of.
        if "two" in kinds: a, b = WRONG[n][0], WRONG[n][-1]; todo.append((n, {**a[0], **b[0]}, "two", (a, b), None))
        if "colour" in kinds and n in PAINT: todo.append((n, {}, "paint", PAINT[n], {PAINT[n][0]: PAINT[n][1]}))
    with ThreadPoolExecutor(jobs) as pool: got = list(pool.map(lambda t: trial(tool, root, t[0], t[1], t[2], t[4], view), todo))
    sums = {}
    for (n, change, tag, want, _), a in zip(todo, got):
        said = lines(a); kind = re.sub(r"\d", "", tag); s = sums.setdefault(kind, dict(asked=0, found=0, first=0, besides=0, open=0, off=[])); s["asked"] += 1; how = ""
        if a.get("undecided"): s["open"] += 1; how = "undecided "
        if kind == "one":
            hit = [i for i, t in enumerate(said) if re.search(want[1], t) and right_way(t, want[2], want[3])]; s["found"] += bool(hit); s["first"] += hit[:1] == [0]; s["besides"] += len(said) - len(hit[:1]); how += "FOUND" if hit else "missed"
        elif kind == "two":
            hits = [any(re.search(x[1], t) and right_way(t, x[2], x[3]) for t in said) for x in want]; s["found"] += sum(hits); s["first"] += all(hits); s["besides"] += len(said) - sum(hits); how += f"{sum(hits)} OF 2"
        elif kind == "paint": hit = any(t.startswith(want[0] + " is ") and re.search(want[2], t) for t in said); s["found"] += hit; s["besides"] += len(said) - hit; how += "FOUND" if hit else "missed"
        else: s["besides"] += len(said); how += "quiet" if not said else "SAID"
        print(f"{n:8} {str(change):22} {how:10}", " | ".join(said) or a.get("error", ""), flush=True)
    print(json.dumps({k: {x: y for x, y in v.items() if x != "off"} for k, v in sums.items()}))
if __name__ == "__main__":
    opts = dict(a.split("=") for a in sys.argv[3:] if "=" in a); names = [a for a in sys.argv[3:] if "=" not in a] or list(VIEWS); root = os.path.abspath(sys.argv[2]); os.makedirs(root + "/photo", exist_ok=True)
    run(os.path.abspath(sys.argv[1]), root, names, opts.get("KINDS", "right,one").split(","), int(opts.get("JOBS", 3)), int(opts.get("VIEW", 1)))
