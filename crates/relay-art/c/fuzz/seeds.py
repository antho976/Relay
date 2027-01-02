#!/usr/bin/env python3
"""seeds.py <target> <folder>: what a target of c/fuzz begins with, from the repository's own files and a few made here; and beside the folder,
<target>.dict, the words its texts are written in. The same every time."""
import base64, glob, io, json, math, os, random, re, struct, sys, zipfile, zlib

of, to = sys.argv[1:3]
top = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../.."))
rng = random.Random(7)
n = 0


def put(b):
    global n
    if isinstance(b, str):
        b = b.encode()
    with open(os.path.join(to, f"{n:04}"), "wb") as f:
        f.write(b)
    n += 1


def files(pattern, most=60000):
    for p in sorted(glob.glob(os.path.join(top, pattern), recursive=True)):
        if "/target/" not in p and os.path.getsize(p) <= most:
            yield p


def read(p):
    with open(p, "rb") as f:
        return f.read()


def dict_of(words, plain=()):
    with open(to + ".dict", "w") as f:
        for w in sorted(set(words)):
            if 0 < len(w) <= 60:
                f.write('"' + "".join(c if 32 <= ord(c) < 127 and c not in '"\\' else "".join(f"\\x{b:02x}" for b in c.encode()) for c in w) + '"\n')
        for b in plain:         # that are no text
            f.write('"' + "".join(f"\\x{c:02x}" for c in b) + '"\n')


def png(kind, bits, laced, wide=13, high=9, before=(), after=()):
    ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[kind]
    def rows(w, h):
        out = b""
        for _ in range(h if w else 0):
            out += bytes([rng.randrange(5)]) + bytes(rng.randrange(4) for _ in range((w * ch * bits + 7) // 8))
        return out
    if laced:
        raw = b"".join(rows((wide - x + dx - 1) // dx, (high - y + dy - 1) // dy) for x, y, dx, dy in ((0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4), (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2)))
    else:
        raw = rows(wide, high)
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    more = chunk(b"PLTE", bytes(range(48))) + chunk(b"tRNS", b"\0\x80\xff") if kind == 3 else chunk(b"tRNS", bytes(2 * ch)) if kind in (0, 2) else b""
    more = b"".join(chunk(t, d) for t, d in before) + more + b"".join(chunk(t, d) for t, d in after)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", wide, high, bits, kind, 0, 0, laced)) + more + chunk(b"IDAT", zlib.compress(raw, rng.randrange(10))) + chunk(b"IEND", b"")


def pngs():
    for kind, all_bits in ((0, (1, 2, 4, 8, 16)), (2, (8, 16)), (3, (1, 2, 4, 8)), (4, (8, 16)), (6, (8, 16))):
        for bits in all_bits:
            for laced in (0, 1):
                yield png(kind, bits, laced)
    # What may lie before the pixels: words, a background, colours told, a film's first step.
    yield png(6, 8, 0, before=((b"tEXt", b"key\0words"), (b"zTXt", b"key\0\0" + zlib.compress(b"words")), (b"iTXt", b"key\0\0\0\0\0words"), (b"cICP", bytes((9, 16, 0, 1))), (b"bKGD", bytes(6)), (b"eXIf", b"MM\0*"), (b"gAMA", struct.pack(">I", 45455))))
    yield png(2, 8, 0, before=((b"acTL", struct.pack(">II", 1, 0)), (b"fcTL", struct.pack(">IIIIIHHBB", 0, 13, 9, 0, 0, 1, 10, 0, 0))))
    yield png(3, 8, 0, after=((b"bKGD", b"\1"),))


def glb(doc, data):
    j = json.dumps(doc).encode()
    j += b" " * (-len(j) % 4)
    data += b"\0" * (-len(data) % 4)
    return struct.pack("<4sIIII", b"glTF", 2, 28 + len(j) + len(data), len(j), 0x4E4F534A) + j + struct.pack("<II", len(data), 0x004E4942) + data


def glbs():
    data, views, acc = b"", [], []
    def add(fmt, values, kind, comp, count, **more):
        nonlocal data
        b = struct.pack("<" + fmt * len(values), *values)
        views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(b)})
        data += b + b"\0" * (-len(b) % 4)
        acc.append({"bufferView": len(views) - 1, "componentType": comp, "count": count, "type": kind, **more})
        return len(acc) - 1
    at = add("f", [0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1], "VEC3", 5126, 4)
    nor = add("f", [0, 0, 1] * 4, "VEC3", 5126, 4)
    uv = add("f", [0, 0, 1, 0, 0, 1, 1, 1], "VEC2", 5126, 4)
    col = add("B", [255, 0, 0, 255] * 4, "VEC4", 5121, 4, normalized=True)
    idx = add("H", [0, 1, 2, 0, 2, 3], "SCALAR", 5123, 6)
    joints = add("B", [0, 1, 0, 0] * 4, "VEC4", 5121, 4)
    weights = add("f", [.5, .5, 0, 0] * 4, "VEC4", 5126, 4)
    inverse = add("f", [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1] * 2, "MAT4", 5126, 2)
    times = add("f", [0, 1], "SCALAR", 5126, 2)
    turns = add("f", [0, 0, 0, 1, 0, 0, 1, 0], "VEC4", 5126, 2)
    moves = add("f", [0, 0, 0, 1, 0, 0], "VEC3", 5126, 2)
    pic = png(6, 8, 0)
    views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(pic)})
    data += pic
    base = {"asset": {"version": "2.0"}, "accessors": acc, "bufferViews": views, "buffers": [{"byteLength": len(data)}], "scene": 0}
    prim = {"attributes": {"POSITION": at, "NORMAL": nor, "TEXCOORD_0": uv, "COLOR_0": col}, "indices": idx, "material": 0}
    mats = {"materials": [{"name": "Wood", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}, "extras": {"relay": {}}}], "textures": [{"source": 0}], "images": [{"bufferView": len(views) - 1, "mimeType": "image/png"}]}
    yield glb({**base, **mats, "meshes": [{"name": "A", "primitives": [prim, {**prim, "mode": 4}]}, {"name": "UCX_A", "primitives": [{"attributes": {"POSITION": at}, "indices": idx}]}], "nodes": [{"mesh": 0, "children": [1]}, {"mesh": 0, "translation": [1, 2, 3], "scale": [2, 2, 2]}], "scenes": [{"nodes": [0]}]}, data)
    skin = {**prim, "attributes": {**prim["attributes"], "JOINTS_0": joints, "WEIGHTS_0": weights}}
    yield glb({**base, **mats, "meshes": [{"primitives": [skin]}], "skins": [{"joints": [1, 2], "inverseBindMatrices": inverse}], "nodes": [{"mesh": 0, "skin": 0}, {"children": [2]}, {"rotation": [0, 0, 0, 1]}], "scenes": [{"nodes": [0, 1]}],
        "animations": [{"name": "Walk", "samplers": [{"input": times, "output": turns}, {"input": times, "output": moves, "interpolation": "STEP"}], "channels": [{"sampler": 0, "target": {"node": 1, "path": "rotation"}}, {"sampler": 1, "target": {"node": 2, "path": "translation"}}]}]}, data)


def picture(fill, side=12):
    raw = b"".join(b"\0" + b"".join(bytes(max(0, min(255, int(c))) for c in fill(x / side, y / side)) for x in range(side)) for y in range(side))
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", side, side, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")


def models():
    """Whole models as a check looks at them: pieces that stand in, on and beside each other, an open sheet, a pane, a spike, one turned inside
    out, with all five pictures on them, and their numbers written in every way glTF has."""
    from math import sin, cos
    pics = [picture(f) for f in (lambda x, y: (120 + 90 * sin(9 * x), 100 * y + 60, 40), lambda x, y: (255, 255 * x, 128 + 60 * sin(20 * y)), lambda x, y: (128 + 40 * cos(12 * x), 128 + 40 * cos(12 * y), 245),
                                 lambda x, y: (255 * (.4 + .6 * abs(sin(5 * x))), 0, 0), lambda x, y: (0, 200 * y, 0))]
    def box(at, size, turned=False, spike=0.):
        p, n, uv, tri = [], [], [], []
        for a in range(3):
            for s in (-1, 1):
                k = len(p)
                for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                    q = [0, 0, 0]
                    q[a], q[(a + 1) % 3], q[(a + 2) % 3] = s, u, v
                    p.append([at[i] + q[i] * size[i] / 2 for i in range(3)])
                    n.append([s * (i == a) for i in range(3)])
                    uv.append([(a + .5 + u * .45) / 3, ((s + 1) / 2 + .5 + v * .45) / 2])
                f = [(0, 1, 2), (0, 2, 3)] if (s > 0) != turned else [(0, 2, 1), (0, 3, 2)]
                tri += [k + i for t in f for i in t]
        if spike:
            k = max(range(len(p)), key=lambda i: p[i])
            for i in range(len(p)):
                if p[i] == p[k] and i != k:
                    p[i] = [p[k][0] + spike, p[k][1], p[k][2]]
            p[k] = [p[k][0] + spike, p[k][1], p[k][2]]
        return p, n, uv, tri
    def sheet(at, w):
        return [[at[0], at[1], at[2]], [at[0] + w, at[1], at[2]], [at[0] + w, at[1] + w, at[2]], [at[0], at[1] + w, at[2]]], [[0, 0, 1]] * 4, [[0, 0], [1, 0], [1, 1], [0, 1]], [0, 1, 2, 0, 2, 3]
    B, S = box, sheet
    scenes = [
        [(B((0, 0, 0), (1, 1, 1)), 0), (B((0, .9, 0), (.3, 1, .3)), 0), (B((3, 2, 0), (.2, .2, .2)), 1)],
        [(B((0, 0, 0), (1, .1, 1)), 0), (S((-.4, -.4, .3), .8), 2), (B((0, 0, .3), (.1, .1, .6)), 1)],
        [(B((0, 0, 0), (1, 1, 1)), 0), (B((0, 0, 0), (.6, .6, .6), True), 0), (B((2, 0, 0), (1, 1, 1), True), 1)],
        [(B((0, 0, 0), (1, 1, 1), spike=9.), 0), (S((0, 0, 2), 1), 1), (B((0, 3, 0), (2, .0004, 2)), 0)],
        [(B((x * 1.0004, 0, 0), (1, 1, 1)), x % 2) for x in range(4)],
        [(B((sin(x) * .5, .2 * x, cos(x) * .5), (.4, .4, .4)), 2 if x % 3 == 0 else 1) for x in range(6)]]
    for at, things in enumerate(scenes):
        for way in range(4):
            data, views, acc = b"", [], []
            def add(fmt, values, kind, comp, stride=0, **more):
                nonlocal data
                wide = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[kind]
                rows = [struct.pack("<" + fmt * wide, *values[i:i + wide]) for i in range(0, len(values), wide)]
                if stride:
                    rows = [r + bytes(stride - len(r)) for r in rows]
                b = b"".join(rows)
                views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(b), **({"byteStride": stride} if stride else {})})
                data += b + b"\0" * (-len(b) % 4)
                acc.append({"bufferView": len(views) - 1, "componentType": comp, "count": len(rows), "type": kind, **more})
                return len(acc) - 1
            flat = lambda l: [x for r in l for x in r]
            prims = []
            for (p, n, uv, tri), mat in things:
                q = {"attributes": {"POSITION": add("f", flat(p), "VEC3", 5126, 16 if way == 1 else 0), "NORMAL": add("f", flat(n), "VEC3", 5126)}, "material": mat}
                a = q["attributes"]
                if way == 1:
                    a["TEXCOORD_1"] = add("H", [int(x * 65535) for x in flat(uv)], "VEC2", 5123, normalized=True)
                    a["TEXCOORD_0"] = add("B", [int(x * 255) for x in flat(uv)], "VEC2", 5121, 4, normalized=True)
                else:
                    a["TEXCOORD_0"] = add("f", [x * (4 if way == 3 else 1) for x in flat(uv)], "VEC2", 5126)
                if way != 2:
                    a["TANGENT"] = add("f", [1, 0, 0, 1 if way else -1] * len(p), "VEC4", 5126)
                if way == 2:
                    q["indices"] = add("B", tri, "SCALAR", 5121)
                elif way == 3:
                    strip = [x for i in range(0, len(tri), 6) for x in (tri[i], tri[i], tri[i + 1], tri[i + 5], tri[i + 2], tri[i + 2])]
                    q["indices"], q["mode"] = add("I", strip, "SCALAR", 5125), 5
                else:
                    q["indices"] = add("H", tri, "SCALAR", 5123)
                prims.append(q)
            if way == 2:
                i, v = add("H", [0, 5], "SCALAR", 5123), add("f", [0, 0, 0, .1, .2, .3], "VEC3", 5126)
                acc[prims[0]["attributes"]["POSITION"]]["sparse"] = {"count": 2, "indices": {"bufferView": acc[i]["bufferView"], "componentType": 5123}, "values": {"bufferView": acc[v]["bufferView"]}}
            images = []
            for b in pics:
                images.append({"bufferView": len(views), "mimeType": "image/png"})
                views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(b)})
                data += b + b"\0" * (-len(b) % 4)
            tex = lambda i: {"index": i, **({"texCoord": 1} if way == 1 else {}), **({"extensions": {"KHR_texture_transform": {"offset": [.1, .2], "scale": [2, -1], "rotation": .7}}} if way == 3 else {})}
            full = {"name": "Oak", "pbrMetallicRoughness": {"baseColorTexture": tex(0), "metallicRoughnessTexture": tex(1), "metallicFactor": 1}, "normalTexture": tex(2), "occlusionTexture": tex(3), "emissiveTexture": tex(4)}
            mats = [full, {"name": "Steel", "doubleSided": at % 2 == 0, "pbrMetallicRoughness": {"baseColorFactor": [.5, .5, .5, 1], "roughnessFactor": .3}}, {"name": "Glass", "alphaMode": "BLEND"} if at % 2 else {"name": "Pane", "extensions": {"KHR_materials_transmission": {"transmissionFactor": 1}}}]
            node = [{"mesh": 0, "name": "Thing"}, {"mesh": 0, "scale": [-1, 1, 1], "translation": [0, 0, 4], "rotation": [0, .7071, 0, .7071]}, {"mesh": 1}, {"children": [0, 1, 2], "matrix": [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, .5, 0, 0, 1]}]
            yield glb({"asset": {"version": "2.0", **({"generator": "relay-art"} if at == 1 else {})}, "accessors": acc, "bufferViews": views, "buffers": [{"byteLength": len(data)}], "materials": mats, "textures": [{"source": i} for i in range(5)], "images": images,
                "meshes": [{"name": "SM_Thing", "primitives": prims}, {"name": "UCX_Thing", "primitives": prims[:1]}], "nodes": node, "scenes": [{"nodes": [3] if way % 2 else [0]}], "scene": 0}, data)
def heads():
    """Small heads of three kinds: closed, with holes for the eyes and the mouth, and with teeth: of a ball pushed out by bumps."""
    def ball(mid, r, wide, high):
        p = [(mid[0], mid[1], mid[2] + r(0, 0, 1))]
        for i in range(1, high):
            for j in range(wide):
                u, a = math.pi * i / high, 2 * math.pi * j / wide; a -= .55 * math.sin(a); d = (math.sin(u) * math.sin(a), -math.sin(u) * math.cos(a), math.cos(u)); k = r(*d); p.append(tuple(m + k * x for m, x in zip(mid, d)))
        p.append((mid[0], mid[1], mid[2] - r(0, 0, -1))); at = lambda i, j: 1 + (i - 1) * wide + j % wide; t = []
        for j in range(wide):
            t += [(0, at(1, j), at(1, j + 1)), (len(p) - 1, at(high - 1, j + 1), at(high - 1, j))]
            for i in range(1, high - 1): t += [(at(i, j), at(i + 1, j), at(i + 1, j + 1)), (at(i, j), at(i + 1, j + 1), at(i, j + 1))]
        return p, t
    bump = lambda x, z, a, b, w, h: math.exp(-((x - a) / w) ** 2 - ((z - b) / h) ** 2)
    def far(x, y, z):
        r = .095 + .015 * max(z, 0) + .012 * max(y, 0); f = max(-y, 0.) ** .5; x = abs(x)
        return r + f * (.018 * bump(x, z, 0, -.10, .10, .22) - .010 * bump(x, z, .33, .12, .16, .10) + .008 * bump(x, z, 0, -.42, .22, .07) + .008 * bump(x, z, 0, -.58, .2, .06) - .006 * bump(x, z, 0, -.5, .24, .025) + .010 * bump(x, z, 0, -.8, .2, .1))
    for kind in range(4):
        parts = [("Skin", *ball((0, 0, .12), far, 40, 28))]
        if kind == 1:
            p, t = parts[0][1:]; hole = lambda q: q[1] < -.05 and (abs(abs(q[0]) - .031) < .012 and abs(q[2] - .131) < .006 or abs(q[0]) < .02 and abs(q[2] - .073) < .004)
            parts[0] = ("Skin", p, [f for f in t if not hole([sum(p[i][c] for i in f) / 3 for c in range(3)])])
        for s in (1, -1): parts.append(("Eye", *ball((s * .031, -.075 if kind < 3 else -.07, .131), lambda *d: .012, 10, 8)))
        if kind == 2: parts += [("Teeth", *ball((0, -.07, .08), lambda *d: .008, 8, 4)), ("Teeth", *ball((0, -.07, .064), lambda *d: .008, 8, 4)), ("Mouth", *ball((0, -.05, .07), lambda *d: .02, 8, 6))]
        data, views, acc, prims, mats = b"", [], [], [], []
        for name, p, t in parts:
            a = b"".join(struct.pack("<3f", q[0], q[2], -q[1]) for q in p); b = b"".join(struct.pack("<3H", *f) for f in t); b += b"\0" * (-len(b) % 4)
            for x in (a, b): views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(x)}); data += x
            acc += [{"bufferView": len(views) - 2, "componentType": 5126, "count": len(p), "type": "VEC3"}, {"bufferView": len(views) - 1, "componentType": 5123, "count": 3 * len(t), "type": "SCALAR"}]
            if name not in mats: mats.append(name)
            prims.append({"attributes": {"POSITION": len(acc) - 2}, "indices": len(acc) - 1, "material": mats.index(name)})
        yield glb({"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0}], "meshes": [{"primitives": prims}], "materials": [{"name": x} for x in mats], "accessors": acc, "bufferViews": views, "buffers": [{"byteLength": len(data)}]}, data)


def glbs_more():
    """What the first two do not have: numbers said as changes to others, morphs and their clip, matrices, curves, short numbers, marks, events, older words for a look, pictures beside the file."""
    data, views, acc = b"", [], []
    def view(b, **more):
        nonlocal data
        views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(b), **more})
        data += b + b"\0" * (-len(b) % 4)
        return len(views) - 1
    def add(fmt, values, kind, comp, count, **more):
        acc.append({"bufferView": view(struct.pack("<" + fmt * len(values), *values)), "componentType": comp, "count": count, "type": kind, **more})
        return len(acc) - 1
    at = add("f", [0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 1], "VEC3", 5126, 5)
    nor = add("b", [0, 0, 127, 0] * 5, "VEC3", 5120, 5, normalized=True)
    views[-1]["byteStride"] = 4
    uv = add("H", [0, 0, 65535, 0, 0, 65535, 65535, 65535, 9, 9], "VEC2", 5123, 5, normalized=True)
    col = add("H", [65535, 0, 9, 65535] * 5, "VEC4", 5123, 5, normalized=True)
    idx = add("I", [0, 1, 2, 0, 2, 3, 3, 4, 1], "SCALAR", 5125, 9)
    joints, more = add("H", [0, 1, 2, 0] * 5, "VEC4", 5123, 5), add("B", [2, 1, 0, 0] * 5, "VEC4", 5121, 5)
    weights = add("B", [128, 64, 63, 0] * 5, "VEC4", 5121, 5, normalized=True)
    few = {"count": 2, "indices": {"bufferView": view(struct.pack("<2H", 1, 3)), "componentType": 5123}, "values": {"bufferView": view(struct.pack("<6f", 0, 0, 1, 0, .5, 0))}}
    acc.append({"componentType": 5126, "count": 5, "type": "VEC3", "sparse": few})
    morph = len(acc) - 1
    acc.append({**acc[at], "sparse": few})
    times = add("f", [0, .5, 1, 1.5], "SCALAR", 5126, 4)
    faces = add("f", [0, 0, 1, 0, 0, 1, 1, 1], "SCALAR", 5126, 8)
    curve = add("f", [0, 0, 0, 1] * 12, "VEC4", 5126, 12)
    sizes = add("f", [1, 1, 1, 2, 2, 2, 1, 1, 1, .01, 1, 1], "VEC3", 5126, 4)
    pic = view(png(2, 8, 0))
    base = {"asset": {"version": "2.0", "extras": {"heels": {"degrees": 40, "lift": .05}}}, "accessors": acc, "bufferViews": views, "buffers": [{"byteLength": len(data)}], "scene": 0}
    prim = {"attributes": {"POSITION": morph + 1, "NORMAL": nor, "TEXCOORD_0": uv, "TEXCOORD_1": uv, "TEXCOORD_2": uv, "JOINTS_0": joints, "WEIGHTS_0": weights, "JOINTS_1": more, "WEIGHTS_1": weights}, "indices": idx, "material": 0,
        "targets": [{"POSITION": morph, "NORMAL": morph}, {"POSITION": at}, {}]}
    turned = [0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1, 0, 1, 2, 3, 1]
    mats = [{"name": "Skin", "extras": {"relay": {"marks": True, "hair": {"open": True}}}, "normalTexture": {"index": 0}}, {"name": "Fur", "doubleSided": True, "extras": {"relay": {"fur": {}}},
        "extensions": {"KHR_materials_pbrSpecularGlossiness": {"diffuseFactor": [1, .5, 0, 1], "diffuseTexture": {"index": 1, "texCoord": 1, "extensions": {"KHR_texture_transform": {"scale": [2, 2], "offset": [.5, 0], "texCoord": 0}}}}}}]
    clip = {"name": "Walk", "extras": {"fps": 24, "events": [{"name": "step", "t": .5, "bone": "foot"}, ["hit", 1, .25, "hand"]]}, "samplers": [{"input": times, "output": faces}, {"input": times, "output": curve, "interpolation": "CUBICSPLINE"}, {"input": times, "output": sizes, "interpolation": "STEP"}],
        "channels": [{"sampler": 0, "target": {"node": 0, "path": "weights"}}, {"sampler": 1, "target": {"node": 1, "path": "rotation"}}, {"sampler": 2, "target": {"node": 3, "path": "scale"}}]}
    nodes = [{"name": "Body", "mesh": 0, "skin": 0}, {"name": "Hips", "children": [2, 3], "matrix": turned}, {"name": "a", "children": [4], "translation": [0, 0, 1]}, {"name": "a", "scale": [1, -1, 1]}, {"name": "a", "mesh": 1}]
    mesh = {"name": "Body", "primitives": [prim, {**prim, "material": 1, "mode": 4}], "extras": {"targetNames": ["smile", "blink", "open"]}, "weights": [0, 0, 0]}
    strip = {"primitives": [{"attributes": {"POSITION": at, "COLOR_0": col, "TEXCOORD_0": uv}, "material": 1, "mode": mode} for mode in (5, 6, 1, 4)]}
    looks = {"materials": mats, "textures": [{"source": 0, "sampler": 0}, {"extensions": {"EXT_texture_webp": {"source": 0}}}], "samplers": [{}], "images": [{"bufferView": pic, "name": "skin"}]}
    whole = {**base, **looks, "meshes": [mesh, strip], "skins": [{"joints": [1, 2, 3], "skeleton": 1}], "nodes": nodes, "scenes": [{"nodes": [0, 1]}], "animations": [clip, {**clip, "name": "Walk"}]}
    yield glb(whole, data)
    yield glb({**whole, "asset": {"version": "2.0", "generator": "relay-art"}, "images": [{"uri": "T%20x.png"}], "skins": [], "nodes": [{"mesh": 0, "children": [1]}, {"mesh": 1}, {}, {}, {}], "scenes": [{"nodes": [0]}]}, data)


def small_font(far):
    """Eight letters of a few points each: a real font is so long that hardly a change falls on what draws a letter."""
    def plain(lines, marks):
        out = struct.pack(">h4h", len(lines), 0, 0, 500, 700)
        ends, at = [], -1
        for l in lines:
            at += len(l)
            ends.append(at)
        points = [q for l in lines for q in l]
        out += b"".join(struct.pack(">H", e) for e in ends) + struct.pack(">H", 2) + b"\0\0"
        if marks == "words":
            x = y = 0
            xs = ys = b""
            for px, py, on in points:
                xs += struct.pack(">h", px - x)
                ys += struct.pack(">h", py - y)
                x, y = px, py
            return out + bytes(on for _, _, on in points) + xs + ys
        # Each a byte further, the marks as one that is said again.
        return out + bytes([1 | 2 | 4 | 8 | 16 | 32, len(points) - 1]) + bytes(range(1, len(points) + 1)) + bytes(range(len(points), 0, -1))
    box = [(0, 0, 1), (0, 700, 1), (500, 700, 1), (500, 0, 1)]
    ring = [(100, 100, 0), (400, 100, 0), (400, 600, 0), (100, 600, 0)]
    mixed = [(0, 0, 0), (0, 700, 1), (250, 900, 0), (500, 700, 0), (500, 0, 1)]
    of = lambda *parts: struct.pack(">h4h", -1, 0, 0, 500, 700) + b"".join(parts)
    glyphs = [plain([box], "words"), b"", plain([box, ring], "words"), plain([mixed], "words"), plain([box], "bytes"),
        of(struct.pack(">HHhh", 0x23, 2, 30, -40), struct.pack(">HHbbh", 0x0A, 3, 5, -5, 0x2000)),
        of(struct.pack(">HHhhhh", 0x63, 5, 0, 10, 0x4000, -0x2000), struct.pack(">HHbbhhhh", 0x82, 4, 1, 1, 0x3000, 0x1000, -0x1000, 0x3000)), of(struct.pack(">HHbb", 2, 6, 0, 0))]
    glyf, loca = b"", [0]
    for g in glyphs:
        glyf += g + b"\0" * (-len(g) % 4)
        loca.append(len(glyf))
    runs = [(38, 38, 2 - 38, 0), (65, 66, 0, 4), (103, 103, 5 - 103, 0), (196, 196, 6 - 196, 0), (0xFFFF, 0xFFFF, 1, 0)]
    n = len(runs)
    four = struct.pack(">4H", n * 2, 8, 2, n * 2 - 8) + b"".join(struct.pack(">H", r[1]) for r in runs) + b"\0\0" + b"".join(struct.pack(">H", r[0]) for r in runs) + b"".join(struct.pack(">H", r[2] & 0xFFFF) for r in runs)
    four += b"".join(struct.pack(">H", (n - 1) * 2 if r[3] else 0) for r in runs) + struct.pack(">2H", 3, 4)
    four = struct.pack(">3H", 4, len(four) + 6, 0) + four
    tables = {b"OS/2": struct.pack(">H", 2) + bytes(86) + struct.pack(">h", 700) + bytes(10), b"cmap": struct.pack(">2H2HI2HI", 0, 2, 0, 3, 20, 3, 1, 20) + four, b"glyf": glyf, b"head": struct.pack(">I", 0x10000) + bytes(14) + struct.pack(">H", 1000) + bytes(30) + struct.pack(">hh", far, 0),
        b"hhea": struct.pack(">I", 0x10000) + bytes(30) + struct.pack(">H", 3), b"hmtx": struct.pack(">6H", 600, 0, 300, 0, 550, 0) + bytes(10), b"loca": b"".join(struct.pack(">I", x) if far else struct.pack(">H", x // 2) for x in loca), b"maxp": struct.pack(">IH", 0x10000, len(glyphs)) + bytes(26)}
    out, body = struct.pack(">I4H", 0x10000, len(tables), 0, 0, 0), b""
    for tag, t in tables.items():
        out += tag + struct.pack(">3I", 0, 12 + 16 * len(tables) + len(body), len(t))
        body += t + b"\0" * (-len(t) % 4)
    return out + body


def binary_fbx(text, packed):
    """The same .fbx as Blender and Unreal write it: numbers in their own bytes, lists of them packed or not."""
    WHOLE = {"Indexes", "PolygonVertexIndex", "UVIndex", "Materials"}
    lines = [l.strip() for l in text.decode().splitlines() if l.strip() and l.strip()[0] != ";"]
    def props(name, said):
        out, n = b"", 0
        for word in re.findall(r'"[^"]*"|[^,\s]+', said):
            n += 1
            if word[0] == '"':
                w = word[1:-1].encode()
                if b"::" in w:
                    kind, w = w.split(b"::", 1)
                    w += b"\0\1" + kind
                out += b"S" + struct.pack("<I", len(w)) + w
            elif name in ("KeyTime",) or (re.fullmatch(r"-?\d+", word) and (n == 1 or name in ("C", "P"))):
                out += b"L" + struct.pack("<q", int(word)) if name != "P" else b"D" + struct.pack("<d", float(word))
            elif re.fullmatch(r"-?\d+", word):
                out += b"I" + struct.pack("<i", int(word))
            elif re.fullmatch(r"-?[\d.eE+-]+", word):
                out += b"D" + struct.pack("<d", float(word))
            else:
                out += b"C" + word[:1].encode()
        return out, n
    def nodes(i, at):
        out = b""
        while i < len(lines) and lines[i] != "}":
            name, said = lines[i].split(":", 1)
            said, deep = said.strip(), lines[i].endswith("{")
            i += 1
            if deep:
                said = said[:-1].strip()
            head = 13 + len(name)
            if said[:1] == "*":
                v = lines[i][2:].strip()
                i += 1
                while lines[i] != "}":
                    v += lines[i]
                    i += 1
                i += 1
                v = [float(x) for x in v.split(",") if x.strip()]
                kind = "l" if name == "KeyTime" else "i" if name in WHOLE or name.startswith("KeyAttrFlags") or name.startswith("KeyAttrRef") else "f" if name.startswith("Key") else "d"
                raw = b"".join(struct.pack("<" + {"l": "q"}.get(kind, kind), x if kind in "fd" else int(x)) for x in v)
                z = zlib.compress(raw) if packed else raw
                body, n, inner = kind.encode() + struct.pack("<3I", len(v), packed, len(z)) + z, 1, b""
            else:
                body, n = props(name, said)
                inner = b""
                if deep:
                    i, inner = nodes(i, at + len(out) + head + len(body))
                    inner += bytes(13)
                    i += 1
            out += struct.pack("<3IB", at + len(out) + head + len(body) + len(inner), n, len(body), len(name)) + name.encode() + body + inner
        return i, out
    head = b"Kaydara FBX Binary  \0\x1a\0" + struct.pack("<I", 7400)
    return head + nodes(0, len(head))[1] + bytes(13)


def asks_more():
    """Asks that are well, each option of a picture in one of them at least: what is behind one is reached only where all before it is good."""
    put_ = lambda **a: put(json.dumps({"of": "SM_Cup", **a}))
    for x in ("studio", "product", "icon", "day", "sunset", "night", "soft", "hero", "forge", "moon", "crypt", "even", "none"):
        put_(light={"preset": x, "power": 2, "turn": 30})
    for x in ("saint", "hero", "forge", "moonlit", "crypt", "battle"):
        put_(mood=x, exposure=.5)
    for i, x in enumerate(("fair", "cumulus", "towering", "dawn", "dusk", "torn", "overcast", "storm", "clear", "night")):
        put_(sky={"kind": x, "sun": [40, 25], "clouds": .6, "size": 2, "high": 900, "seed": i, "wind": 40, "warm": .2, "power": 2, "stars": .5, "hazy": 2, "ahead": 10, "hold": True, "ranges": 1,
            "air": ("clear", "soft", "misty", "valley", "sea", True, False, 800, {"like": "sea", "far": 900, "mist": 20, "thick": 60, "level": 2, "flat": .5}, {"uneven": .3, "billows": 40, "color": "#abc", "rays": .4})[i]})
    put_(mats={"*": {"like": "steel", "color": "#ff8800", "rough": .4, "metal": 1, "coat": .5, "coat_rough": .1, "glass": True, "ior": 1.4, "depth": .1, "thin": True, "emit": "#fff", "power": 3},
        "Wood": {"glow": [1, .5, 0], "soft": 1, "sheer": .2, "sheen": .3, "shine": .4, "alpha": .5, "wear": "#abc", "dirt": "#321", "color_map": "a.png", "normal_map": "n.png", "tile": "t", "uvscale": 2}, "Red": "#f00", "Skin": "skin"})
    put_(lights=[{"area": [1, -2, 2], "to": [0, 0, 1], "size": [1, 2], "round": True, "power": 50, "color": "#ffe", "seen": True}, {"ball": [0, 0, 2], "r": .1, "power": 5}, {"sun": [1, 0, 1], "angle": 2, "power": 3},
        {"spot": [1, 2, 3], "to": [0, 0, 0], "r": .1, "angle": 40, "soft": .5, "gobo": "slats", "power": 90}])
    put_(env={"top": "#abc", "horizon": [1, .9, .8], "ground": "#321", "fall": .7, "turn": 40, "power": 2, "windows": [{"way": [1, 0, 1], "full": 12, "end": 30, "color": "#fff", "power": 4}]})
    for x in ("#223344", [.1, .2, .3], "a.hdr", {"file": "b.exr", "turn": 90, "power": 2}):
        put_(env=x, background="env")
    for x in ("front", "side", "back", "top", {"turn": 30, "tilt": 10, "roll": 5, "lens": 50, "fill": .8, "fstop": 2.8, "focus": "head", "pan": [10, 5], "spin": 20}, {"from": [1, -3, 1.5], "to": "hand_r^0,0,.15", "speed": [1, 0, 0]},
            {"on": "head", "near": .25, "turn": 20}, {"to": [0, 0, 1], "across": 2, "flat": True}, ["front", {"name": "face", "on": "head", "near": .3}, {"turn": 30}]):
        put_(camera=x)
    # Sets of pictures (sheet2d/read.c).
    put_(set="icons", cut=1.6)
    put_(set={"kind": "icons", "gap": 4, "apart": True, "engine": "godot", "frame": {"shape": "hex", "back": "#223", "rim": "#fc0", "width": .05}, "outline": {"color": "#111", "width": 2, "ink": True}, "scale": "same"}, cut={"at": 1, "color": "#fff"})
    put(json.dumps({"of": [{"of": "SM_Cup", "name": "Cup", "title": "A cup", "text": "of tin", "pose": "level", "back": "#112", "rim": "#fc0"}, {"of": "SK_Man", "without": ["Coat"]}], "set": {"kind": "cards"}}))
    put_(set={"kind": "sprites", "clips": ["Walk", "Idle"], "fps": 12, "ways": [0, 90, 180.5], "mirror": True, "metre": 48, "pixel": {"colors": 16, "dither": .3, "steady": .5}})
    put_(set={"kind": "tiles", "grid": "hex", "cell": 2, "ways": 4, "blend": [["T_A", "T_B"]], "pixel": ["#000", "#fff", "#f00"]}, size=[64, 32])
    put_(set={"kind": "doll", "layers": {"Outfit": ["Shirt", "Belt"], "Hat": "Hat"}, "pixel": "gameboy"})
    put_(set={"kind": "map", "style": "plan", "metre": 20, "area": [-10, -10, 10, 10.5]})
    put_(size=[640, 360], crop=[10, 20, 200, 100], zoom=2)
    put_(size=[640, 360], crop=[.1, .2, .5, .5], beside="ref.png", tone="agx", bits=16, floor={"mat": {"color": "#888", "rough": .5}, "curve": False, "z": .1})
    put_(floor={"shadow": .5, "z": 0}, relief="unreal", glow=True, meter=.5, bloom=1, samples=64, noise=.1, seconds=5, seed=3, denoise=False, caustics=True, depth=8, exact=True, gpu=False, shutter=.5, sizes=[64, 128])
    put_(floor="wood", relief=True, tone="plain", background="#223344", draft=True, shutter=True)
    put_(sheet={"turns": [0, 90], "times": [0, .4], "clip": "Walk", "cols": 2, "gap": 4})
    put_(sheet={"turns": 4, "times": "moments", "clip": "Walk"}, out="a.png")
    put_(video={"seconds": 2, "fps": 30, "turn": 360, "clip": "Walk"}, out="a.webm")
    put_(out="a.mp4", effects=["Orb"])
    put_(of=[{"of": "SM_A", "at": [0, 0, 1], "yaw": 30, "scale": 2, "clip": "Walk", "time": 1, "mats": {"*": "gold"}, "seen": False, "cards": True, "figure": "Man", "speed": [1, 0, 0], "spin": [0, 0, 90]}, {"of": "SM_B", "rot": [1, 2, 3], "rest": True, "scene": False}, "SM_C"])
    put_(smoke=[{"from": "SM_Cup^0,0,.1", "off": [0, 0, .1], "kind": "incense", "size": 1, "much": 2, "color": "#ccc", "fire": ["#fa0", "#f00"], "glow": 2, "wind": [.2, 0], "time": 2, "seed": 4, "solid": False}, {"from": [0, 0, 1], "fire": "#f80", "wind": .5}, "hand_r"])
    put_(haze={"much": .3, "color": "#fff", "far": True, "ahead": .4, "low": 1, "uneven": .5, "billows": 2, "reach": 30}, fog={"much": .5, "far": "#abf"}, vignette=.4,
        motes=[{"kind": "embers", "many": 90, "size": 2, "color": "#fa0", "glow": 2, "blur": 1, "seed": 3}, "sparks", "dust"])
    put_(halo={"at": "head", "r": .3, "width": 2, "color": "#fd8", "power": 2, "style": "double"}, rays={"from": [2, 2, 4], "to": [0, 0, 1], "angle": 30, "gobo": "window", "color": "#fff", "power": 3},
        background={"mood": "cavern", "color": "#f73", "dark": "#111", "power": 2, "at": [.5, .3], "seed": 4}, grade={"warm": .2, "contrast": .2, "colour": 1.1, "shadows": "#eef", "lights": "#ffe", "local": .5})
    for x in ("warm", "cold", "gold", "noir", "teal"):
        put_(grade=x, halo=True, rays="slats", haze=.2, fog=True, motes=["ash", "snow"], background="hall")
    line = {"at": [0, 0, 0], "to": "hand_r"}
    own = {"orb": {"at": "hand_r", "off": [0, 0, .1], "wisps": 2, "rings": 2, "draws": [0, 0, 1]}, "beam": {**line, "many": 2, "twist": 2, "bend": .5, "strike": False, "source": False}, "lightning": {"path": [[0, 0, 0], "head", [0, 0, 2]], "rate": 3},
        "stream": line, "ring": {"at": [0, 0, 0], "facing": "eye", "rings": 2, "runes": 2, "points": 5}, "trail": {"on": "blade", "seconds": .5}, "aura": {"on": "Man", "rise": 2}, "shield": {"at": [0, 0, 1], "cells": 2},
        "flame": {"at": [0, 0, 0], "like": "campfire", "wide": 2, "wind": [1, 0, 0], "smoke": 1, "coals": .5}, "leaves": {"at": [0, 0, 2], "many": 2, "wide": 4, "wind": [2, 0, 0]}, "petals": {"color": "rose"}, "feathers": {"color": "#fff"}, "ash": {}, "snow": {}, "rain": {},
        "dust": {}, "splash": {"at": [0, 0, 0], "rings": 2}, "water": line, "explosion": {"at": [0, 0, 0], "bursts": "SM_Cup", "smoke": 2, "dust": 1},
        "muzzle": {"at": "muzzle", "facing": [0, 1, 0], "many": 4, "rate": 6}}
    every = {"size": .5, "core": "#fff", "edge": "#00f", "mood": "wild", "glow": 2, "light": 2, "speed": 1.5, "loop": 3, "seed": 5, "time": 1, "sparks": 2}
    for i, (k, v) in enumerate(own.items()):
        put_(effects=[{"kind": k, **v}])
        put_(effects={"kind": k, **v, **({} if "color" in v else {"color": ("fire", "storm", "#8af")[i % 3]} if k not in ("leaves", "ash", "snow", "rain", "dust") else {"color": "green"}), **every})
def looked_glbs():
    """Each with one more of what a surface can say of its look, and the rarer ways to say a mesh."""
    data, views, acc = b"", [], []
    def view(b):
        nonlocal data
        views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(b)})
        data += b + b"\0" * (-len(b) % 4)
        return len(views) - 1
    def add(b, kind, comp, count, **more):
        acc.append({"bufferView": view(b), "componentType": comp, "count": count, "type": kind, **more})
        return len(acc) - 1
    at = add(struct.pack("<15f", 0, 0, 0, 1, 0, 0, 1, 1, .2, 0, 1, 0, .5, .5, .6), "VEC3", 5126, 5)
    uv = add(struct.pack("<10H", 0, 0, 65535, 0, 65535, 65535, 0, 65535, 32768, 32768), "VEC2", 5123, 5, normalized=True)
    col = add(struct.pack("<15f", *[.5, 1, .25] * 5), "VEC3", 5126, 5)
    wide = add(struct.pack("<9I", 0, 1, 4, 1, 2, 4, 2, 3, 4), "SCALAR", 5125, 9)
    small = add(bytes([0, 1, 4, 2, 3, 0]), "SCALAR", 5121, 6)
    pics = [view(b) for b in (png(6, 8, 0), png(2, 8, 1), png(3, 4, 0), png(0, 16, 0, 16, 16))]
    images = [{"bufferView": v, "mimeType": "image/png"} for v in pics]
    attributes = {"POSITION": at, "TEXCOORD_0": uv, "COLOR_0": col}
    base = {"asset": {"version": "2.0"}, "accessors": acc, "bufferViews": views, "buffers": [{"byteLength": len(data)}], "textures": [{"source": i} for i in range(3)] + [{"extensions": {"EXT_texture_webp": {"source": 3}}}], "images": images, "scene": 0}
    moved = {"extensions": {"KHR_texture_transform": {"offset": [.25, -.5], "scale": [2, 3], "rotation": .5}}}
    whole = {"name": "Skin", "doubleSided": True, "alphaMode": "MASK", "alphaCutoff": .3, "emissiveFactor": [1, .5, 0], "normalTexture": {"index": 1, "scale": .5, **moved}, "emissiveTexture": {"index": 2}, "occlusionTexture": {"index": 3},
        "pbrMetallicRoughness": {"baseColorFactor": [.5, .6, .7, .8], "metallicFactor": .5, "roughnessFactor": .4, "baseColorTexture": {"index": 0, **moved}, "metallicRoughnessTexture": {"index": 3}}}
    for m in (whole, {**whole, "alphaMode": "BLEND", "extras": {"relay": {"soft": .0025, "soft_on": 2, "other": [1, 0, 0], "hair": {"coat": True}}, "relay_grain": {"library": 1, "texture": 0, "metres": .2, "strength": 1}}},
              {**whole, "extras": {"relay": {"fur": {}, "hair": {"dense": 2, "shine": 1, "wet": .5, "thin": .1}}}},
              {"name": "Glass", "extensions": {"KHR_materials_transmission": {"transmissionFactor": 1}, "KHR_materials_ior": {"ior": 1.4}, "KHR_materials_volume": {"thicknessFactor": .1, "attenuationDistance": .5, "attenuationColor": [1, .5, .5]}, "KHR_materials_clearcoat": {"clearcoatFactor": 1, "clearcoatRoughnessFactor": .1},
                  "KHR_materials_sheen": {"sheenColorFactor": [.1, .2, .3]}, "KHR_materials_specular": {"specularFactor": .5}, "KHR_materials_diffuse_transmission": {"diffuseTransmissionFactor": .5}, "KHR_materials_emissive_strength": {"emissiveStrength": 4},
                  "KHR_materials_pbrSpecularGlossiness": {"diffuseFactor": [1, 1, 1, 1], "diffuseTexture": {"index": 0}}}}, {"name": "Head"}):
        yield glb({**base, "materials": [m, {"name": "Rusty steel"}], "meshes": [{"name": "SM_A", "primitives": [{"attributes": attributes, "indices": wide, "material": 0}, {"attributes": attributes, "indices": small, "material": 1}]}], "nodes": [{"mesh": 0, "matrix": [1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]}], "scenes": [{"nodes": [0]}]}, data)
    # Changes to an accessor, a morph, moves along a curve, bones that size, and pictures that lie beside it.
    rarer = [*acc, {**acc[at], "sparse": {"count": 2, "indices": {"bufferView": len(views), "componentType": 5121}, "values": {"bufferView": len(views) + 1}}}, {"componentType": 5126, "count": 5, "type": "VEC3", "sparse": {"count": 2, "indices": {"bufferView": len(views), "componentType": 5121}, "values": {"bufferView": len(views) + 1}}},
             {"bufferView": len(views) + 2, "componentType": 5126, "count": 2, "type": "SCALAR"}, {"bufferView": len(views) + 2, "componentType": 5126, "count": 6, "type": "VEC3"}, {"bufferView": len(views) + 2, "componentType": 5126, "count": 2, "type": "SCALAR"}, {"bufferView": len(views) + 2, "componentType": 5120, "count": 5, "type": "VEC4", "normalized": True}]
    more = bytes([1, 3, 0, 0]) + struct.pack("<6f", 1, 0, .5, 0, 1, .5) + struct.pack("<18f", *[i / 9 for i in range(18)])
    held = [*views, *({"buffer": 0, "byteOffset": len(data) + a, "byteLength": n} for a, n in ((0, 2), (4, 24), (28, 72)))]
    k, long = len(acc), len(data) + len(more)
    moving = {**base, "accessors": rarer, "bufferViews": held, "buffers": [{"byteLength": long}], "materials": [whole]}
    turned = {"nodes": [{"mesh": 0, "weights": [.5]}, {"children": [0]}], "scenes": [{"nodes": [1]}], "animations": [{"name": "A", "samplers": [{"input": k + 2, "output": k + 3, "interpolation": "CUBICSPLINE"}, {"input": k + 2, "output": k + 4}],
        "channels": [{"sampler": 0, "target": {"node": 1, "path": "scale"}}, {"sampler": 0, "target": {"node": 0, "path": "translation"}}, {"sampler": 1, "target": {"node": 0, "path": "weights"}}]}]}
    for where in (k, k + 1):
        yield glb({**moving, **turned, "meshes": [{"extras": {"targetNames": ["smile"]}, "primitives": [{"attributes": {**attributes, "POSITION": where, "COLOR_1": k + 5}, "indices": wide, "material": 0, "targets": [{"POSITION": k + 1}]}]}]}, data + more)
    yield glb({**base, "images": [{"uri": "a.png"}] * 4, "materials": [whole], "meshes": [{"primitives": [{"attributes": attributes, "indices": wide, "material": 0}]}], "nodes": [{"mesh": 0}], "scenes": [{"nodes": [0]}]}, data)
    for mode in (5, 6):
        yield glb({**base, "materials": [whole], "meshes": [{"primitives": [{"attributes": attributes, "mode": mode, "material": 0}]}], "nodes": [{"mesh": 0}], "scenes": [{"nodes": [0]}]}, data)


def by_pil(kinds):
    try:
        from PIL import Image
    except ImportError:
        return
    for mode in ("RGB", "L", "RGBA", "CMYK"):
        im = Image.effect_noise((37, 21), 60).convert(mode)
        for kind, more in kinds:
            try:
                b = io.BytesIO()
                im.save(b, kind, **more)
                put(b.getvalue())
            except (OSError, ValueError):
                pass


def npy(kind, shape, values, turned=False):
    h = f"{{'descr': '{kind}', 'fortran_order': {turned}, 'shape': {shape}, }}"
    h += " " * (-(len(h) + 11) % 64) + "\n"
    fmt = {"<f4": "f", "<f8": "d", "<i4": "i", "<i8": "q", "<u4": "I", "|u1": "B", "<u2": "H", "<f2": "e"}[kind]
    return b"\x93NUMPY\1\0" + struct.pack("<H", len(h)) + h.encode() + struct.pack(f"<{len(values)}{fmt}", *values)


def npz(how, **arrays):
    b = io.BytesIO()
    with zipfile.ZipFile(b, "w", how) as z:
        for k, a in arrays.items():
            with z.open(zipfile.ZipInfo(k + ".npy"), "w", force_zip64=True) as f: f.write(a)
    return b.getvalue()


def lines(name):
    return [x for x in read(os.path.join(top, "tests/c_recipe", name)).decode().splitlines() if x and x[0] != "#"]


KEYS = "and break continue def elif else for if in lambda load not or pass return None True False print len range list dict tuple str int float bool sorted reversed enumerate zip min max any all abs hash type repr dir getattr hasattr fail struct".split()
OPS = "( ) [ ] { } : ; , . = == != < > <= >= + - * / // % ** << >> | & ^ ~ += -= *= //= %= |= -> ... \n \n\x20\x20 \t ''' \"\"\" r\" b\" f\" # \\ \\x41 \\u0041 \\N .format( %s %d %r %x 0x 0b 0o 1e9 1e999 .join( .append( .pop( .sort( .get( .items( .keys( .update( .extend( .insert( .remove( .split( .strip( .replace( .find( .elems( .codepoints(".split(" ")

def lst(b, k=1):
    return struct.pack("<Q", len(b) // k) + b
if of == "json":
    for p in files("**/*.json", 4000):
        put(read(p))
    for t in ('{"a":[1,-0.0,1e5,1.5e-300,null,true,false],"b":{"c":"\\u00e9\\ud83d\\ude00\\n"}}', "[[[[]]]]", '"\u00e9\u20ac"', "123456789012345678901234567890", "[1E+400]", "{" + ",".join(f'"k{i}":{i}' for i in range(40)) + "}", " [ 1 , 2 ] "):
        put(t)
    dict_of(["{", "}", "[", "]", ",", ":", "null", "true", "false", "\\u", "\\ud83d\\ude00", "e+", "E-", "-0", '"', "\\\\", "1e308", "0.1"])
elif of == "png":
    for b in pngs():
        put(b)
    for p in files("../../**/*.png", 12000):
        put(read(p))
    dict_of(["IHDR", "PLTE", "tRNS", "IDAT", "IEND", "gAMA", "sRGB", "iCCP", "acTL", "fcTL", "fdAT", "\0\0\0\0"])
elif of == "sheet":
    told, png = b'{"kind":"smoke","frames":2}', b"\x89PNG...."
    for ends, film in (([""], []), (["", "_MV"], [bytes(range(24))] * 3), (["", "_6P", "_6N", "_MV"], [bytes(24)])):
        put(struct.pack("<4Q", len(ends), len(film), 4 * bool(film), 2 * bool(film)) + b"".join(lst(e.encode() + b"\0") + lst(png) for e in ends) + lst(told) + lst(png) + b"".join(lst(f) for f in film))
    dict_of(["_6P\0", "_6N\0", "_MV\0", "{}"], [struct.pack("<Q", x) for x in (0, 1, 2, 4, 24, 1 << 14, 1 << 32, (1 << 64) - 1)])
elif of == "picture":
    for b in pngs():
        put(b)
    by_pil([("WEBP", {"quality": 60}), ("WEBP", {"lossless": True}), ("JPEG", {"quality": 60}), ("JPEG", {"progressive": True}), ("JPEG", {"subsampling": 2, "restart_marker_blocks": 2})])
    dict_of(["RIFF", "WEBP", "VP8 ", "VP8L", "VP8X", "ALPH", "ANIM", "ANMF", "IHDR", "IDAT"], [b"\xff\xda", b"\xff\xc0", b"\xff\xc2", b"\xff\xc4", b"\xff\xdb", b"\xff\xdd", b"\xff\xd0", b"\xff\xd9", b"\xff\xee\0\x0eAdobe"])
elif of == "hewn":
    def blob(f):
        return bytes(255 if f((x - 15.5) / 12, (y - 15.5) / 12) else 0 for y in range(32) for x in range(32))
    shapes = [blob(lambda x, y: x * x + y * y < 1), blob(lambda x, y: abs(x) < .4 and abs(y) < 1), blob(lambda x, y: .3 < x * x + y * y < 1), blob(lambda x, y: abs(x) < 1 and abs(y) < .1 or abs(x) < .06), blob(lambda x, y: x < 0 or y > .8), bytes((x * 8 + y * 3) & 255 for y in range(32) for x in range(32))]
    words = ['{"turn":"front"}', '{"turn":"front","lens":50}', '{"turn":40,"tilt":20,"lens":35}', '{"turn":-60}', '{"turn":"top"}', '{"turn":"back","box":[4,4,28,28]}', '{"turn":0,"polygon":[[4,4],[28,4],[16,30]]}', '{}', '{"turn":89.9}', '{"tilt":89}']
    for i, w in enumerate(words):
        for k, b in enumerate(shapes):
            put(bytes([(i + k) % 8, i % 4, k * 5, (i == 3) * 1, 0, 1]) + w.encode() + bytes(1) + b)
    dict_of(["front", "right", "back", "left", "top", "below", "bottom", '"turn":', '"tilt":', '"lens":', '"box":', '"polygon":', "[", "]", "1e308", "-0"])
elif of == "crack":
    # A post, a coin, a pot and a pane, broken and dented as each stuff, whole and with a corner or a face of it spoilt.
    lines = [[90, 1, 90, 200], [80, 1, 80, 14], [40, 1, 75, 80, 40, 230, 32, 230, 66, 80, 34, 10], [200, 1, 200, 6]]
    for at, line in enumerate(lines):
        for stuff in range(6):
            for how in (3, 7, 17, 49, 65, 193):
                put(bytes([how, 1 + 4 * (at % 3), 40, 20, 90, stuff, 6, stuff, 128, 60] + line + [0, 0]))
            put(bytes([83, 5, 40, 20, 90, stuff, 6, stuff, 128, 160] + line + [0, 0, stuff, 9, 1, 3 + stuff, 2, 7, 0, 0]))
elif of == "ktx":
    dict_of(["KTXwriter"], [struct.pack("<I", 0xFD2FB528), bytes([0xAB]) + b"KTX 20" + bytes([0xBB, 13, 10, 26, 10])] + [struct.pack("<I", x) for x in (37, 43, 157, 158, 165, 166, 171, 172)])
elif of in ("glb", "model", "small", "retopo", "eye", "onlook", "fine"):
    for b in list(glbs()) + (list(glbs_more()) if of not in ("model", "retopo") else []):
        put(b)
    if of in ("model", "eye", "onlook"):
        for b in looked_glbs():
            put(b)
    if of == "model":
        for b in pngs():  # a picture alone is a model too: a sheet that shows it
            put(b)
        put(read(os.path.join(top, "tests/c_fig/body.fbx")))
        tri = struct.pack("<12fH", 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0)
        put(bytes(80) + struct.pack("<I", 3) + tri * 3)
        put("solid a\n" + "facet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 1 0 0\nvertex 0 1e0 .5\nendloop\nendfacet\n" * 2 + "endsolid a\n")
        dict_of(["solid", "facet", "vertex", "nan", "inf", "endsolid", "1e99", "POSITION", "indices", "\"count\":", "\"byteStride\":", "4294967295", "18446744073709551615"])
    else:
        dict_of(re.findall(r'"([A-Za-z_0-9]{2,30})"', read(os.path.join(top, "c/file/glb_read.c")).decode()) + ["18446744073709551615", "4294967295", "65536", "1e300", "-1"])
elif of in ("npz", "own", "coat", "drape"):
    v, f = [0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1], [0, 2, 1, 0, 1, 3, 1, 2, 3, 2, 0, 3]
    if of == "own":
        # Two triangles on a picture of twenty pixels, its arrays of every kind; and one with a picture beside it.
        n = 20
        tri = npy("<f4", (2, 3, 3), [0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 0, 0, 1, 0]); uv = npy("<f4", (2, 3, 2), [0, 1, 1, 1, 1, 0, 0, 1, 1, 0, 0, 0])
        put(npz(zipfile.ZIP_STORED, tri=tri, uv=uv, color=npy("|u1", (n, n, 3), [i % 256 for i in range(n * n * 3)]), rough=npy("<f4", (n, n), [.5] * n * n), height=npy("<f2", (n, n), [.001] * n * n)))
        put(npz(zipfile.ZIP_DEFLATED, tri=tri, uv=uv, albedo=npy("<f8", (n, n, 4), [.25] * n * n * 4), mask=npy("|u1", (n, n, 1), [255] * n * n), metal=npy("<u2", (n, n), [65535] * n * n, True), clear=npy("<f4", (n, n), [.5] * n * n)))
        for f in sorted(files("tests/png/*.png"))[:6]:
            b = read(f)
            if len(b) < 4000: put(bytes([1, len(b) % 256, len(b) // 256]) + npz(zipfile.ZIP_STORED, tri=tri, uv=uv) + b)
        dict_of(["PK\x01\x02", "PK\x05\x06", "NUMPY", "'descr'", "'fortran_order': True", "'shape': (20, 20, 3)", "'<f2'", "tri.npy", "uv.npy", "color.npy", "rough.npy", "height.npy", "clear.npy", "IHDR", "IDAT"])
        sys.exit()
    if of == "coat":
        one = lambda x: npy("<f4", (4,), [x] * 4)
        three = npy("<f4", (4, 3), [.2, .4, .6] * 4)
        put(npz(zipfile.ZIP_STORED, v=npy("<f4", (4, 3), v), f=npy("<i8", (4, 3), f), length=one(.02)))
        put(npz(zipfile.ZIP_STORED, v=npy("<f8", (4, 3), v, True), f=npy("<u2", (4, 3), f), length=one(.02), density=one(1), clump=one(.5), curl=one(.5), stiff=one(.5), under=one(.5), wide=one(.0001), lie=three, root=three, tip=npy("|u1", (4, 3), [200] * 12)))
        put(npz(zipfile.ZIP_DEFLATED, lines=npy("<f4", (2, 4, 3), [i * .1 for i in range(24)]), wide=npy("<f4", (2,), [.0003] * 2), tip=npy("<f4", (2, 3), [.5] * 6)))
        at = struct.pack("<21f", 0, 0, 0, .1, 0, 0, 0, .1, 0, .01, .02, .03, 0, 1, 0, 0, 1, 0, 0, 1, 0)
        j = json.dumps({"asset": {"version": "2.0"}, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0}], "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "_LENGTH": 1, "_LIE": 2}}]}], "buffers": [{"byteLength": 84}], "bufferViews": [{"buffer": 0, "byteLength": 84}],
            "accessors": [{"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3", "min": [0, 0, 0], "max": [.1, .1, 0]}, {"bufferView": 0, "byteOffset": 36, "componentType": 5126, "count": 3, "type": "SCALAR"}, {"bufferView": 0, "byteOffset": 48, "componentType": 5126, "count": 3, "type": "VEC3"}]}).encode()
        j += b" " * (-len(j) % 4)
        put(struct.pack("<5I", 0x46546C67, 2, 28 + len(j) + 84, len(j), 0x4E4F534A) + j + struct.pack("<2I", 84, 0x004E4942) + at)
        dict_of(["PK\x01\x02", "PK\x05\x06", "NUMPY", "'shape': (", "length.npy", "lines.npy", "density.npy", "lie.npy", "wide.npy", "root.npy", "_LENGTH", "_LIE", "_DENSITY", "_CLUMP", "_ROOT", "_WIDE", "POSITION", "4294967295"])
        sys.exit()
    if of == "drape":
        # A rag of 5 x 5 points with all that is told by point, each way it is asked; and a model of the ones that lie here.
        g = 5; n = g * g
        v = [x for i in range(g) for j in range(g) for x in (i * .1, j * .1, .3 + .01 * (i * j % 3))]
        f = [x for i in range(g - 1) for j in range(g - 1) for a in [i * g + j] for x in (a, a + g, a + g + 1, a, a + g + 1, a + 1)]
        more = dict(uv=npy("<f4", (n, 2), [k / 50 for k in range(n * 2)]), pin=npy("<i4", (2,), [0, 4]), slack=npy("<f4", (n,), [.05] * n), press=npy("<f4", (n,), [20] * n), packed=npy("<f4", (n,), [.004] * n), stiff=npy("<f8", (n,), [2] * n),
            weight=npy("<f4", (n,), [1.5] * n), rest=npy("<f4", (n, 3), v), way=npy("<f4", (n, 3), [1, 0, 0] * n), seams=npy("<i4", (2, 2), [20, 24, 21, 23]), cords=npy("<i4", (9,), [2, 7, 12, -1, 10, 11, 16, 15, 10]), tight=npy("<f4", (2,), [.1, .2]))
        for way in range(5):
            put(bytes([way]) + npz(zipfile.ZIP_STORED, v=npy("<f4", (n, 3), v), f=npy("<i4", (len(f) // 3, 3), f), o=npy("<f4", (n, 3), v), d=npy("<f4", (n, 3), [0, 0, -1] * n), **more))
        two = dict(more, slack=npy("<f4", (n, 2), [.05, .1] * n))
        put(b"\0" + npz(zipfile.ZIP_DEFLATED, verts=npy("<f8", (n, 3), v, True), faces=npy("<u2", (len(f) // 3, 3), f), **two))
        put(b"\2" + npz(zipfile.ZIP_STORED, v=npy("<f4", (n, 3), v), f=npy("<i8", (len(f) // 3, 3), f)))
        # A tube of 6 rings of 8, longer along it and wider round it than it lies.
        rings = [x for i in range(6) for j in range(8) for x in (.05 * math.cos(j * math.pi / 4), .05 * math.sin(j * math.pi / 4) + .004 * i * i, .3 + .03 * i)]
        quads = [x for i in range(5) for j in range(8) for a, b in [(i * 8 + j, i * 8 + (j + 1) % 8)] for x in (a, b, a + 8, b, b + 8, a + 8)]
        put(b"\0" + npz(zipfile.ZIP_STORED, v=npy("<f4", (48, 3), rings), f=npy("<i4", (80, 3), quads), slack=npy("<f4", (2,), [.3, .05]), pin=npy("<i4", (2,), [0, 44])))
        for b in glbs():
            if len(b) < 20000: put(b"\0" + b); put(b"\3" + b)
        dict_of(["PK\x01\x02", "PK\x05\x06", "'descr'", "'fortran_order': True", "'shape': (25,", "'<f8'", "4294967295", "v.npy", "f.npy", "pin.npy", "slack.npy", "press.npy", "packed.npy", "stiff.npy", "weight.npy", "rest.npy", "way.npy", "seams.npy", "cords.npy", "tight.npy", "POSITION", "\"matrix\"", "\"scale\"", "\"byteStride\":"])
        sys.exit()
    for how in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED):
        put(npz(how, v=npy("<f4", (4, 3), v), f=npy("<i8", (4, 3), f)))
        put(npz(how, verts=npy("<f8", (4, 3), v, True), faces=npy("<u4", (3, 4), f), colors=npy("|u1", (4, 3), [200] * 12)))
        put(npz(how, v=npy("<f4", (4, 3), v), f=npy("<u2", (4, 3), f), c=npy("<f4", (4, 4), [.5] * 16), other=npy("<i4", (3,), [1, 2, 3])))
    dict_of(["PK\x01\x02", "PK\x05\x06", "NUMPY", "'descr'", "'fortran_order': True", "'shape': (", "'<f8'", "'<i8'", "4294967295", "v.npy", "f.npy", "c.npy"])
elif of == "dyed":
    # Two sizes, how many triangles, a seed, what of it is odd, which pictures, pieces, colour, metal, what the stuff is (fuzz/fuzz_dyed.c).
    for odd in (0, 1, 2, 5, 9, 33, 65, 67, 71): put(bytes([1, 10, 1, 20, 40, 7, odd, 31, 3, 200, 120, 0]) + bytes((i * 37 + i // 9) % 256 for i in range(600)))
    for maps in (1, 5, 7, 37, 71, 133): put(bytes([2, 0, 2, 0, 30, 3, 1, maps, 1, 255, 2, 16]) + bytes((i * i) % 256 for i in range(300)))
    put(b"oak, brass and nothing else that is a stuff")
elif of == "onebody":
    # Boxes in each other: two and three and four, moved a little, one open, with pictures, each joint said.
    import random
    dice = random.Random(5)
    for i in range(48):
        b = [(i % 3) | (16 if i % 2 else 0) | (32 if i % 5 == 0 else 0) | (128 if i % 7 == 0 else 0)]
        for k in range(4):
            b += [[0, 1, 17, 33, 49, 9, 3, 5][(i + k) % 8]] + [dice.randrange(256) for _ in range(6 + 24 + 72)]
        put(bytes(b + [dice.randrange(256) for _ in range(120)]))
elif of == "turns":
    # Two or three boxes, sound and spoilt, swung and slid past each other in small steps or by leaps; each pair asked what it meets and what it reaches.
    import random
    dice = random.Random(6)
    for i in range(48):
        many, steps, b = 2 + (i >> 2 & 1), [1, 9, 39, 20][i % 4], [i % 3 | (i & 4)]
        for k in range(many): b += [[0, 0, 0, 1, 4, 8, 2, 64][(i + k) % 8 if i > 15 else 0]] + [dice.randrange(256) for _ in range(6)] + [dice.randrange(256) for _ in range([0, 0, 0, 2, 2, 1, 4, 0][(i + k) % 8 if i > 15 else 0])]
        b += [steps - 1, 2]
        for s in range(steps):
            for k in range(many): b += [i % 3, (s * 3 if k == 0 else 0) % 256, 0, (s * 4 if i % 2 and k == 0 else 0) % 256, 0] if i % 8 < 6 else [dice.randrange(256) for _ in range(5)]
        put(bytes(b + [0 + 4 + 48, 1 + 0 + 16, 4 + 32, 0, 0]))
elif of == "cracks":
    # A sheet, flat, folded and spoilt, with few places and with a thousand on it, a thin layer and a thick one, sound numbers and one that is none.
    import random
    dice = random.Random(8)
    for i in range(48):
        how = [0, 16, 1, 4, 32, 21][i % 6] if i > 5 else 0
        b = [i % 48, how] + [dice.randrange(256) for _ in range(2 * (how & 3) + 2 * (how >> 2 & 3))] + ([dice.randrange(33)] if how & 32 else [])
        put(bytes(b + [[250, 60, 5, 120][i % 4], [4, 17, 60, 250][i // 4 % 4], i] + ([[0, 1, 3, 7, 8, 16, 24, 32, 40][i % 9]] if i > 8 else [0]) + [dice.randrange(256) for _ in range(40)]))
elif of == "door":
    # A box of twelve triangles, its arrays of every kind; one more about it; what a file with bones and one with pictures has beside it.
    import math
    v = [x * s for s in (.5,) for q in range(8) for x in ((q & 1) * 2 - 1, (q >> 1 & 1) * 2 - 1, (q >> 2) * 2 - 1)]
    f = [0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5]
    uv = [c for t in range(12) for x, y in ((0, 0), (1, 0), (0, 1)) for c in ((t % 4 + .1 + .8 * x) / 4, (t // 4 + .1 + .8 * y) / 4)]
    box = dict(v=npy("<f4", (8, 3), v), f=npy("<u4", (12, 3), f), uv=npy("<f4", (12, 3, 2), uv), c=npy("|u1", (8, 3), list(range(0, 240, 10))), mat=npy("<u4", (12,), [0] * 6 + [1] * 6))
    one, two = npz(zipfile.ZIP_STORED, **{k: box[k] for k in ("v", "f", "uv")}), npz(zipfile.ZIP_STORED, v=npy("<f8", (8, 3), [x * 1.02 for x in v], False), f=npy("<u2", (12, 3), f), c=box["c"], mat=npy("|u1", (12,), [0] * 12))
    bones = npz(zipfile.ZIP_DEFLATED, up=npy("<i4", (2,), [-1, 0]), at=npy("<f4", (2, 3), [0, 0, -.5, 0, 0, 0]), turn=npy("<f4", (2, 4), [0, 0, 0, 1] * 2), j=npy("<i8", (8, 4), [0, 1, 0, 0] * 8), w=npy("<f4", (8, 4), [.5, .5, 0, 0] * 8),
        turn0=npy("<f4", (2, 2, 4), [0, 0, 0, 1] * 4), move0=npy("<f4", (2, 2, 3), [0] * 12), shape0=npy("<f4", (8, 3), [.1] * 24))
    pics = npz(zipfile.ZIP_DEFLATED, color0=npy("|u1", (4, 4, 3), [99] * 48), normal1=npy("|u1", (4, 4, 3), [128] * 48), v=box["v"], f=box["f"], each=npy("<u4", (1, 2), [8, 12]))
    said = lambda k, a, b=b"": put(bytes([k, len(a) % 256, len(a) // 256]) + a + b)
    for k in (0, 3, 4, 5, 6, 7): said(k, one)
    for k in (1, 2): said(k, one, two); said(k, npz(zipfile.ZIP_STORED, **box))
    # A maker's own numbers by point, of the light one and of the heavy one beside it.
    said(1, npz(zipfile.ZIP_STORED, **box, by=npy("<f4", (8, 3), [x / 9 for x in range(24)]))); said(2, one, npz(zipfile.ZIP_STORED, v=box["v"], f=box["f"], by=npy("<f4", (8,), [x / 9 for x in range(8)])))
    for k in (16, 17): said(k, one, two)
    said(8, npz(zipfile.ZIP_STORED, **{k: box[k] for k in ("v", "f", "uv", "mat")}), pics); said(9, one, bones)
    for f in sorted(files("tests/png/*.png"))[:4]:
        b = read(f)
        if len(b) < 4000: said(10, b)
    loose = npz(zipfile.ZIP_STORED, **{k: box[k] for k in ("v", "f", "uv", "mat")}, each=npy("<u4", (1, 2), [8, 12]))
    for k in (11, 12, 13): said(k, loose)
    said(11, loose, npz(zipfile.ZIP_STORED, v=npy("<f4", (4, 3), [-2, -2, 0, 2, -2, 0, 2, 2, 0, -2, 2, 0]), f=npy("<u4", (2, 3), [0, 1, 2, 0, 2, 3])))
    said(15, one, npz(zipfile.ZIP_STORED, r=npy("<f4", (1, 1), [.02]), fold=npy("<f4", (1, 1), [0]), r_by=npy("<i4", (1, 1), [0]), by=npy("<f4", (8,), [.01] * 8)))
    # Hair by its lines: a curtain, and a tail that is closed.
    lines = [[.6 * i / 3 - .3, .5 - .02 * k, .4 - .1 * k] for i in range(4) for k in range(5)] + [[.02 * math.cos(i * 2.1) * (i < 3) + .02 * (i == 3), .5 + .02 * math.sin(i * 2.1) * (i < 3), .5 - .1 * k] for i in range(4) for k in range(5)]
    said(18, one, npz(zipfile.ZIP_STORED, at=npy("<f4", (40, 3), [c for p in lines for c in p]), each=npy("<u4", (2, 2), [4, 5, 4, 5]), root=npy("<f4", (8, 3), [.3, .2, .1] * 8), tip=npy("<f4", (8, 3), [x / 24 for x in range(24)]),
        ends=npy("<f4", (2,), [1, 0]), lock=npy("<f4", (2,), [-1, .01]), fly=npy("<f4", (2,), [1, 1]), wide=npy("<f4", (2,), [8e-5, .001])))
    dict_of(["PK\x01\x02", "PK\x05\x06", "NUMPY", "'descr'", "'fortran_order': True", "'shape': (", "v.npy", "f.npy", "uv.npy", "n.npy", "mat.npy", "dense.npy", "by.npy", "each.npy", "color0.npy", "orm0.npy", "turn.npy", "4294967295", "\xff\xff\x7f\x7f"])
elif of in ("probe", "onto"):
    for b in glbs():
        put(b)
        # And the same as a .gltf, its numbers in its text.
        long = struct.unpack("<I", b[12:16])[0]
        j = json.loads(b[20:20 + long])
        j["buffers"] = [{"byteLength": len(b) - 28 - long, "uri": "data:application/octet-stream;base64," + base64.b64encode(b[28 + long:]).decode()}]
        put(json.dumps(j).encode())
    for b in models():
        put(b)
    dict_of(re.findall(r'"([A-Za-z_0-9]{2,30})"', "".join(read(os.path.join(top, f"c/probe/{p}.c")).decode() for p in ("read", "pack", "plain", "gloss", "unpack"))) + ["18446744073709551615", "4294967295", "65536", "1e300", "-1"])
elif of == "abroad":
    for b in list(glbs()) + list(models()):
        put(b)
    dict_of(["UCX_", "-colonly", "relay_grain", "relay", "tint", "fur", "M_Wall", "Marks", "null", "COLOR_0", "TEXCOORD_1", "TEXCOORD_2", "sparse", "targets", "indices", "values", "baseColorTexture", "normalTexture", "KHR_texture_transform",
             "extensions", "extras", "bufferView", "inverseBindMatrices", "source", "sampler", "input", "output", "18446744073709551615", "4294967295", "1e300", "-1"])
elif of == "ready":
    for i, b in enumerate(list(glbs()) + list(models())):
        put(bytes([i * 67 % 256]) + b)
    dict_of(["UCX_", "UBX_", "-col", "-colonly", "SOCKET_", "_LOD0", "_LOD1", "_LOD2", "MSFT_lod", "ids", "null", "COLOR_0", "TANGENT", "TEXCOORD_0", "TEXCOORD_1", "baseColorTexture", "metallicRoughnessTexture", "normalTexture", "occlusionTexture", "emissiveTexture",
             "KHR_texture_transform", "EXT_texture_webp", "alphaMode", "MASK", "BLEND", "extensions", "matrix", "children", "scale", "bufferView", "source", "sampler", "18446744073709551615", "4294967295", "1e300", "1e-30", "-1", "Leaves", "Material.001"])
elif of == "theirs":
    at = [(x, y, z) for z in (0, 1) for y in (0, 1) for x in (0, 1)]
    tri = [(0, 2, 1), (1, 2, 3), (4, 5, 6), (5, 7, 6), (0, 1, 4), (1, 5, 4)]
    v = "".join("v %d %d %d\n" % p for p in at)
    put("omtllib a.mtl\no Box\n" + v + "vt 0 0\nvt 1 0\nvt .5 1\nvn 0 0 1\nnewmtl Red\nKd .8 0 0\nmap_Kd -s 2 2 a b.png\nusemtl Red\nf 1/1/1 2/2/1 3/3/1\nf -1//1 -2//1 -3//1 -4//1\ng Two\nf 1 2 4 3\n")
    put("o" + "".join("v %d %d %d 1 .5 0\n" % p for p in at) + "s off\nf 1 2 4 \\\n3\nl 1 2\n")
    head = "ply\nformat %s 1.0\ncomment TextureFile a.png\nelement vertex 8\nproperty float x\nproperty float y\nproperty float z\nproperty uchar red\nproperty uchar green\nproperty uchar blue\nelement face 6\nproperty list uchar int vertex_indices\nproperty list uchar float texcoord\nend_header\n"
    put("p" + head % "ascii" + "".join("%d %d %d 255 0 9\n" % p for p in at) + "".join("3 %d %d %d 6 0 0 1 0 1 1\n" % t for t in tri))
    for how, e in (("binary_little_endian", "<"), ("binary_big_endian", ">")):
        put(b"p" + (head % how).encode() + b"".join(struct.pack(e + "3f3B", *p, 255, 0, 9) for p in at) + b"".join(struct.pack(e + "B3iB6f", 3, *t, 6, 0, 0, 1, 0, 1, 1) for t in tri))
    put(b"s" + b"solid x".ljust(80) + struct.pack("<I", len(tri)) + b"".join(struct.pack("<3f", 0, 0, 0) + b"".join(struct.pack("<3f", *at[i]) for i in t) + b"\0\0" for t in tri))
    put("ssolid a\n" + "".join("facet normal 0 0 1\nouter loop\n" + "".join("vertex %d %d %d\n" % at[i] for i in t) + "endloop\nendfacet\n" for t in tri) + "endsolid a\n")
    dict_of(["mtllib ", "newmtl ", "usemtl ", "map_Kd ", "map_Bump -bm 2 ", "vertex", "facet normal", "endloop", "endfacet", "end_header\n", "element vertex ", "element face ", "property list uchar int vertex_indices\n", "property double x\n",
             "property float s\n", "property float t\n", "property uchar alpha\n", "comment TextureFile ", "binary_big_endian", "4294967295", "-1", "1e300", "nan", "inf", "\\\n", "Kd ", "Ke ", "Ns ", "Pr ", "Pm ", "Tr ", "texcoord", "texnumber"])
elif of == "beside":
    # A box, a leaning one and a fan, by points and faces, before a ground: right, from elsewhere, and with a picture of something else.
    box = [(x, y, z) for x in (70, 180) for y in (90, 160) for z in (60, 200)]
    faces = [(0, 2, 1), (1, 2, 3), (4, 5, 6), (5, 7, 6), (0, 1, 4), (1, 5, 4), (2, 6, 3), (3, 6, 7), (0, 4, 2), (2, 4, 6), (1, 3, 5), (3, 7, 5)]
    far = [(x + 60, y, 100 + (z - 60) // 3) for x, y, z in box]
    for how in (0, 1, 2, 4, 8, 16, 32, 47):
        for points, tris in ((box, faces), (box + far, faces + [tuple(i + 8 for i in t) for t in faces])):
            put(bytes([how, 0, len(points) - 3, len(tris) - 1]) + bytes(c for q in points for c in q) + bytes(i for t in tris for i in t) + bytes([140, 150, 128, 90, 95, 100, 190, 80, 60, 6]) + bytes(64))
elif of == "exr":
    for p in files("tests/exr/*.exr"):
        put(read(p))
    row = b"\2\2\0\x10" + (b"\x90\x40" * 4)
    put(b"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 4 +X 16\n" + row * 4)
    put(b"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\nEXPOSURE=2\n\n-Y 2 +X 4\n" + bytes(range(100, 132)))
    put(b"#?RADIANCE\n\n-Y 3 +X 9\n" + (b"\2\2\0\x09" + (b"\x03abc" + b"\x86\x40") * 4) * 3)
    dict_of(["compression", "channels", "chlist", "dataWindow", "box2i", "tiles", "tiledesc", "lineOrder", "#?RADIANCE", "#?RGBE", "FORMAT=32-bit_rle_rgbe", "-Y ", "+X ", "+Y ", "-X ", "EXPOSURE="])
elif of == "take":
    some = "JawOpen,MouthClose,EyeBlinkLeft,EyeBlinkRight,EyeLookOutLeft,EyeLookDownRight,TongueOut,HeadYaw,HeadPitch,HeadRoll,LeftEyeYaw".split(",")
    for how in (0, 1, 4, 8, 32 + 64, 128 + 16):
        rows = ["23:59:%02d:%02d.%03d,61," % (58 + i // 5, i % 5, i * 7) + ",".join("%.4f" % ((i * k % 7) / 6 - .1 * (k > 6)) for k in range(len(some))) for i in range(9)]
        put(bytes([how]) + ("Timecode,BlendShapeCount," + ",".join(some) + "\r\n" + "\r\n".join(rows) + "\r\n").encode())
    put(b"\0\xef\xbb\xbfmade by a tool; v2\nframe;jaw_open;\"eyeBlink_L\";eyeblink_r\n0;.1;.2;1e9\n1;nan;-3;inf\n7;;;\n\n3;1;1;1")
    put(b"\2time\tjawOpen\theadYaw\n0\t.5\t90\n0.5\t.25\t-170\n0:01.5\t1\t20\n1\t0\t0")
    put(b"\0mouthSmileLeft\n.1\n.2\n.3")
elif of == "font":
    for p in files("assets/fonts/*.ttf"):
        put(read(p))
    for far in (0, 1):
        put(small_font(far))
    dict_of(["cmap", "glyf", "head", "hhea", "hmtx", "loca", "maxp", "OS/2", "\xff"])
elif of == "svg":
    for d in ("M0 0 L10 0 10 10 0 10Z", "m1,1h5v5h-5z M2 2 h1 v1 h-1 z", "M0 0C1 1 2 1 3 0S5-1 6 0Q7 1 8 0T10 0A5 5 0 0 1 20 0a3 4 30 1 0 2 2z", "M10-20.5.5e1.5", "M0 0A1e-9 1 0 11 5 5"):
        for how in "\0\4\7\5":
            put(how + d)
    for p in files("../../**/*.svg"):
        for d in re.findall(rb'\bd="([^"]{4,900})"', read(p))[:20]:
            put(b"\4" + d)
    dict_of(list("MmLlHhVvCcSsQqTtAaZz") + ["1e300", "-1e300", "1e-300", "nan", "1e9", "0 1", "1 1"])
elif of == "flat":
    for i in range(40):
        put(bytes([rng.randrange(8)]) + bytes(rng.randrange(256) if i % 2 else rng.choice((8, 16, 24, 248, 0, 32)) for _ in range(rng.choice((40, 200, 900)))))
elif of == "edit":
    for i in range(40):
        put(bytes(rng.randrange(256) for _ in range(rng.choice((60, 200, 400)))))
elif of == "star":
    for x in read(os.path.join(top, "tests/c_recipe/written.txt")).decode().split("\n=====\n"):
        put(x)
    for x in read(os.path.join(top, "tests/c_star/programs.txt")).decode().split("\n=====\n"):
        put(x)
    for p in files("recipes/*.star"):
        t = read(p).decode()
        for i in range(0, min(len(t), 12000), 3000):
            put(t[t.rfind("\n", 0, i) + 1:i + 3000])
    dict_of(KEYS + OPS)
elif of in ("recipe", "make"):
    # Made whole, these take 6 to 50 s each before any checker looks on: an hour went by with nothing but them. Their words are in the dictionary.
    long_ = re.compile(r'castle\(|streams=|lake=|"medieval"|weather\(|"rowboat"|"scope"|room\.build\(.*(chair|door|cupboard|wall)\(|room\.bed\(\)|"ribbed"|hollow=\[|ivy\(|plan=|gone=\.4|"jetty|kind="cliff"')
    for name in ("calls.txt", "places.txt", "forged.txt", "worn.txt", "brushes.txt", "comb.txt") + (("goods.txt", "goods_refused.txt", "painting.txt", "refused_painting.txt", "edit.txt", "edit_refused.txt", "form.txt", "far.txt", "far_refused.txt", "rolling.txt", "refused_rolling.txt", "brushes_refused.txt") if of == "recipe" else ("edit.txt", "far.txt")):
        for x in lines(name):
            if of == "recipe" or not long_.search(x):
                put(x.split(" # ")[0] if "goods" in name or "refused" in name else x)
    if of == "recipe":
        for name in ("written.txt", "opened_written.txt", "stages_written.txt"):
            for x in read(os.path.join(top, "tests/c_recipe", name)).decode().split("\n=====\n"):
                put(x)
        for name in ("figure.txt", "clip.txt", "cloth.txt", "clay.txt", "refused.txt", "robots.txt", "serpents.txt", "posed.txt", "fish.txt", "insects.txt", "caves.txt"):
            for x in lines(name):
                put(x.split(" # ")[0])
        for x in re.split(r"(?m)^#### .*\n", read(os.path.join(top, "c/answers/quoted.txt")).decode()):
            if 20 < len(x) < 2000 and ".done(" in x:
                put(x)
    for x in read(os.path.join(top, "tests/whole/small.star")).decode().splitlines():
        if len(x) < 590 and "Asset(" in x:
            put(x)
    words = " ".join(lines("calls.txt") + lines("brushes.txt") + lines("forged.txt") + lines("worn.txt") + lines("places.txt") + lines("comb.txt") + (sum((lines(x) for x in ("figure.txt", "clip.txt", "cloth.txt", "clay.txt", "robots.txt", "serpents.txt", "posed.txt", "fish.txt", "insects.txt", "caves.txt", "painting.txt")), []) if of == "recipe" else []))
    dict_of(re.findall(r"[A-Za-z_]\w*\.\w+\(|\w+=|\"[^\"]{1,20}\"|\b\w{2,20}\b", words))
elif of == "mine":
    # Every call that takes a solid, over files that hold one (fuzz_mine.c): [which recipe][the call]0[the file].
    v, f = [0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 0, 0, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1], [0, 3, 2, 1, 4, 5, 6, 7, 0, 1, 5, 4, 1, 2, 6, 5, 2, 3, 7, 6, 3, 0, 4, 7]
    box = npz(zipfile.ZIP_STORED, v=npy("<f4", (8, 3), v), f=npy("<i4", (6, 4), f), c=npy("|u1", (8, 3), [i * 9 % 256 for i in range(24)]))
    # A ball and a ring of an agent's own, some hundred triangles, one with a hole and a face turned round.
    from math import cos, sin, pi
    def turned(rings, seg, r, ring, spoilt):
        at = [c for i in range(rings) for k in range(seg) for a, b in [(2 * pi * i / rings if ring else pi * (i + .5) / rings, 2 * pi * k / seg)]
              for c in (((ring + r * cos(a)) * cos(b), (ring + r * cos(a)) * sin(b), r * sin(a)) if ring else (r * sin(a) * cos(b), r * sin(a) * sin(b), r * cos(a)))]
        q = [x for i in range(rings if ring else rings - 1) for k in range(seg) for x in (i * seg + k, (i + 1) % rings * seg + k, (i + 1) % rings * seg + (k + 1) % seg, i * seg + (k + 1) % seg)]
        if spoilt:
            del q[8:20]
            q[4], q[6] = q[6], q[4]
        return npz(zipfile.ZIP_DEFLATED, v=npy("<f4", (len(at) // 3, 3), at), f=npy("<i4", (len(q) // 4, 4), q))
    own = [box, turned(8, 12, .5, 0, False), turned(8, 12, .5, 0, True), turned(8, 14, .15, .5, False)] + [b"M" + bytes(x) for x in ((0, 40, 0, 0, 1), (3, 90, 8, 0, 2), (4, 60, 0, 0, 3), (6, 99, 8, 4, 4), (0, 120, 0, 0, 5), (3, 150, 1, 0, 6), (1, 90, 0, 0, 7), (8, 40, 5, 7, 8), (128, 40, 0, 0, 9), (131, 90, 0, 0, 10), (134, 99, 0, 0, 11), (132, 60, 4, 0, 12))]
    own += list(glbs())[:1] + list(models())[::5] + list(looked_glbs())[:2]
    own.append("v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nv .5 .5 1\nf 1 4 3 2\nf 1 2 5\nf 2 3 5\nf 3 4 5\nf 4 1 5\n".encode())
    body = read(os.path.join(top, "tests/c_fig/body.fbx"))
    skins = [b"Kaydara" + binary_fbx(body, 0)[7:]] + list(glbs())[1:] + list(glbs_more())
    k = 0
    def one(how, words, of_=None):
        global k
        of_ = of_ or own
        put(bytes([how]) + words.encode() + b"\0" + of_[k % len(of_)])
        if k % 3 == 0: put(bytes([how | 128]) + words.encode() + b"\0" + of_[k % len(of_)])
        k += 1
    # What sculpts takes half a minute a time at its finest: coarser, and some of it left to the whole recipes (vary.py).
    long_ = re.compile(r"\bh\b|\bg\.|cloth\.|world\.|room\.|forge\.|folk\.|physics|\bseen=|^o\.strokes|\.pull\(|\.draw\(|twist\", \[|n=40|cracks\(size|\.drips")
    for name in ("calls.txt", "edit.txt", "brushes.txt", "clay.txt"):
        for x in lines(name):
            x = x.split(" # ")[0]
            if "solid.box((1, 1, 1))" in x: x = x.replace("solid.box((1, 1, 1))", "o", 1)
            elif x[:2] == "s.": x = "o." + x[2:]
            else: continue
            if not long_.search(x):
                for how in (0, 1): one(how, re.sub(r"fine=[.\d]+", "fine=.05", x))
    for x in ("s.cut(o)", "o.cut(s)", "o.join(s)", "o.keep(s)", "o.join(o.move(at=(.3, .2, .1)))", "solid.clay().meld(o)", "solid.blend([o, s], .1)", "o.fit(height=1.8)", "o.fewer(20)", "o.fewer(tris=100, error=.01)", "o.retopo(100)", "o.retopo(60, sharp=30, bend=2)", "o.remesh(.1)",
              "o.bevel(.02)", "o.thicken(.02)", "o.smooth(2)", "o.dense(.2)", "o.mend()", "o.offset(.02)", "o.soften(.05)", "o.wrap(s)", "o.along([(0, 0, 0), (1, 0, 1)])", "o.scatter(s.move(scale=.05), 9)", "o.on((0, 0, 9), (0, 0, -1))", "o.bounds()", "o.burst()", "o.cracks(fine=.05)", "o.edit().list()", "solid.scatter(o, 9)", "o.lattice(.2, .02)"):
        for how in (0, 1): one(how, x)
    for x in lines("painting.txt") + [x for x in lines("calls.txt") if x[:4] == "tex." and not long_.search(x)]: one(2, x if re.match(r"tex\.(layer|paint|like|mat|coat|print|printed|cover)\(", x) else f"tex.layer(rough={x})")
    # Cloth that hangs over it, coarse and short enough to be done in a second, with something wrong to be told of it.
    for x in ("step=.05, time=.4", "step=.05, time=.2, wind=(1, 0, 0)", "step=.06, time=1, pin=[(0, 0)]", 'step=.05, time=.4, fabric="silk", layers=False', "step=.05, time=.3, tris=60, slack=.1"):
        for how in (0, 128): one(how, f"cloth.rect(.4, .3, lay=lambda u, v: (u + .1, v + .1, 1.2), on=[o], floor=0, {x})")
    for x in ('tex.margin(tex.noise("fbm", .2).step(.4, .6), reach=.03).step(-.02, 0)', 'tex.runs(tex.noise("fbm", .3).step(.5, .6), long=.2, wide=.02, share=.8)', 'tex.runs(tex.edge(.02), at=[(0, 0, .5), (.2, .1, .4)], long=.4, wide=.01, share=1, seed=3)'): one(2, f"tex.layer(rough={x})")
    for x in lines("rigged.txt") + ["n.rig()", "n.rig(hard=True)", "n.rig()\nc = n.clip(\"Own\")\nc.key(0, \"arm_01\", (0, 0, 40))"]:
        if "h." not in x: one(3, x)
    for x in ('f.take("Leg")', 'f.put(f.take("Leg", keep=True), at=(.3, 0, 0), rot=(0, 0, 30), join=.02)', 'f.change("Leg", rot=(0, 0, 20), scale=1.2)', 'f.take(within=((-1, -1, 0), (1, 1, .5)))', 'f.change("Leg", by=lambda s: s.move(scale=1.1))', 'c = f.clip("Own")\nc.key(0, "Leg", (0, 0, 40))',
              'f.take(at=(0, 0, .5), r=.2, inside="Bone")', 'f.put(solid.ball(.2, at=(0, 0, 1)), bone="Hips", join=.05)', 'f.fit = 3', 'f.twist()', 'f.socket("grip", "Leg")', 'f.texture({"*": tex.like("skin")}, size=64)'): one(4, x, skins)
    for x in ("lods=[.5, .2]", "tris=60", 'collide="mesh"', 'collide="hull"', "shatter=shatter(5)", 'tris=200, lods=[.5], collide="hull", shatter=shatter(8, seed=2)', "sharp=20", "nice=True"): one(5, x)
    for x in ('keep(a.stages("damage", at=(0, 0, 0)))', 'a.stages("build", steps=3)', 'a.stages("age")', 'a.stages("fire")', 'a.stages("open", what="Steel", at=(0, 0, 1), axis=(1, 0, 0), turn=60)', "far.impostor(a)", "far.cards(a)", "far.turning(a)", 'put(a, (0, 0, 0))\nfar.whole("SM_All")', 'render("X", of="SM_A")'): one(6, x)
    for x in ('k.take(at=(0, 0, 0))', 'k.change(within=((-1, -1, -1), (1, 1, .2)), by=lambda s: s.move(scale=1.1))', 'print(k.pieces())', 'k.put(k.take(at=(0, 0, 0), r=.4).move(at=(1, 0, 0)), mat="Oak")'): one(7, x)
    for x in ("toon", "lowpoly", "voxel", "clay", "paper", "retro", "painted"): one(8, f'look("{x}")'); one(10, f'look("{x}")', skins)
    for x in ("tex.body(f)", 'tex.like("latex")', 'tex.like("skin", wet=.5)', 'tex.like("scales")', "tex.layer(rough=tex.crease(w=.01))", 'tex.like("neoprene")'): one(11, x, skins)
    for x in ('tex.adopt("in.glb", what="color")', 'tex.like("oak")'): one(9, x)
    # A body of sticks taken apart, and of another look (fuzz_bodies.h).
    for x in ('h = f.take("head", keep=True)\nf.put(h, at=(.04, 0, .3), rot=(0, 60, 0), bone="spine_02")', 'f.change("head", by=lambda s: s.cut(solid.box((.2, .2, .05), at=(0, 0, 1.6))), scale=1.2)', 'h = f.take("lowerarm_l")\nf.put(h.move(scale=1.2), at=(0, 0, .1), join=.02)',
              'f.take(within=((-1, -1, -1), (1, 1, .4)))', 'f.put(f.take("hand_r", keep=True), at=(0, 0, .3), rot=(0, 90, 0), scale=.6, bone="spine_01", name="_b")', 'f.change("spine_03", at=(0, 0, 1.3), r=.2, scale=1.3)', 'f.put(f.take("head").move(scale=1.2), bone="head", join=.05)', 'f.put(f.take("foot_l", keep=True).cut(o.move(scale=.1)), bone="hand_l")',
              'f.change("upperarm_l", rot=(0, 0, -32))', 'f.take(["thigh_l", "Skin"])', 'h = f.take("spine_03")\nf.put(h)\nf.put(h, at=(.5, 0, 0), name="_c")', 'f.take("thigh_l", inside="Bone")', 'f.change("Skin", by=lambda s: s.remesh(.03))', 'f.change("calf_r", by=lambda s: o)', 'f.take("calf_l")\nh = f.take("calf_r")\nf.put(h, bone="pelvis", join=0)',
              'f.twist()', 'f.socket("grip", "hand_r")', 'f.change("head", scale=1.3, at=(0, 0, 1.6), r=.05)', 'f.add(o.move(scale=.3), "Skin", bone="head")', 'f.fit(o, "Skin")'):
        for how in (12, 14): one(how, x)
    for x in ("toon", "lowpoly", "voxel", "clay", "paper", "retro", "painted"):
        for y in ("", ", palette=\"autumn\"", ", detail=.7", ", ink=.01, steps=2", ", cell=.1", ", size=64, fps=12, chunky=.5", ", leave=[\"SK_P\"]"): one((8, 13)[len(y) % 2], f'look("{x}"{y})')
    for x in [(9, 1), (1, 255, 0, 0, 1), (0, 210, 7, 0, 1), (4, 201, 0, 0, 9), (6, 221, 0, 0, 9)]:          # a million in one place, and as many as a sculpt has
        put(b"\0o\0M" + bytes(x))
        put(b"\5tris=300\0M" + bytes(x))
    src = "".join(read(p).decode() for p in files("c/call/names.h", 200000))
    words = " ".join(lines("calls.txt") + lines("edit.txt") + lines("painting.txt") + lines("brushes.txt"))
    dict_of(["." + w + "(" for w in re.findall(r'"(\w+)"', re.search(r"ON_solid\[\].*", src)[0] + re.search(r"ON_edit\[\].*", src)[0])] + ["tex." + w + "(" for w in re.findall(r'"(\w+)"', re.search(r"IN_tex\[\].*", src)[0])] + re.findall(r"\w+=|\"[^\"]{1,20}\"", words) + ["POSITION", "NORMAL", "indices", "4294967295", "1e300", "v.npy", "f.npy"])
elif of == "drawn":
    asks_more()
elif of == "acts":
    for name in ("clip.txt", "posed.txt", "acts.txt", "moves.txt"):
        if os.path.exists(os.path.join(top, "tests/c_recipe", name)):
            for i, x in enumerate(lines(name)):
                x = x.split(" # ")[0]
                if x[:2] == "c." and not re.search(r"\bh\b", x): put(bytes([(i % 3 if i % 3 else 0) | (8 if "scene" not in x and i % 2 else 0)]) + x[2:].encode()); put(bytes([4 | i % 2 | i % 5 // 4 * 16]) + x[2:].encode())
    given = re.search(r"call_EXAMPLES\[\] = \{(.*?)\n\};", read(os.path.join(top, "c/call/advice.c")).decode(), re.S)[1]
    for x in re.findall(r'"((?:[^"\\]|\\.)*)"', given):
        x = x.replace('\\"', '"')
        if x[:2] == "c.":
            for body in (0, 4 + 8, 1, 5, 2, 6): put(bytes([body]) + x[2:].encode())
    for x in ('strike("slash")', 'strike("thrust")', 'strike("overhead", power=1.3)', 'wield("aim")', 'wield("fire")', 'wield("reload")', 'wield("equip")', 'wield("holster")', 'block("high")', 'stance("guard")', 'gesture("loose")', "walk(1.4)", "run()", 'idle(2)', 'go("kneel")', 'reach("hand_l", (0, -.4, 1.2))',
              'grip("hand_l", "cup")', 'hurt("front")', 'fall("back")', 'dodge("left")', 'jump(.4)', 'climb("ladder")', 'gesture("point", at=(0, -3, 1))', 'pose(.5, {"arm_r": "swing out 60"})', "turn(90)", 'swap()'):
        for how in (64 + 3, 64 + 3 + 4, 3):
            for k in range(3 if how & 64 and how & 4 == 0 else 1): put(bytes([how]) + (x + " " * k).encode())
    for w in ("walk", "run", "sneak", "limp", "idle"): put(b"\0" + f"{w}()\nc.spring()".encode())
    for w in ("walk", "trot", "pace", "crawl", "hop", "leap"):
        put(b"\2" + f'walk(.8, gait="{w}")'.encode())
        put(b"\1" + f'walk(.8, gait="{w}")'.encode())
    kinds = re.findall(r'"(\w{2,16})"', "".join(read(p).decode() for q in ("c/call/acts.c", "c/call/clip.c", "c/call/roams.c", "c/call/moves.c", "c/call/posed.c") for p in files(q, 200000)))
    dict_of(re.findall(r"\w+=|\"[^\"]{1,20}\"|\b\w{2,16}\b", " ".join(lines("clip.txt") + lines("posed.txt"))) + [f'"{k}"' for k in kinds] + ["\nc.", "leg_1_01_l", "leg_2_03_r", "body", "back"])
elif of == "ask":
    src = "".join(read(p).decode() for q in ("c/ask/*.c", "c/sheet2d/read.c") for p in files(q, 200000))
    words = re.findall(r'"([A-Za-z_][A-Za-z_0-9]{1,20})"', src)
    dict_of([f'"{w}":' for w in words] + [f'"{w}"' for w in words] + ["1e300", "-1", "null", "true", "[1, 2, 3]", "#ff8800"])
    rust = read(os.path.join(top, "tests/c_ask/read.rs")).decode()
    nests = {k: re.findall(r'"(\w+)"', v) for k, v in re.findall(r'\("(\w+)", &\[([^\]]*)\]\)', rust)}
    odd = [0, 1, .5, True, "#ff8800", [1, 2, 3], [.1, .2], "SM_Cup", "hand_r^0,0,.15", "ring", "dust", "dawn", "hall", "studio", "slats", 40, 1e300, -1]
    for k, names in nests.items():
        for i in range(0, len(names), 3):
            inner = {x: rng.choice(odd) for x in names[i:i + 3]}
            for v in (inner, [inner]):
                put(json.dumps({"of": "SM_Cup", k: v}))
    for a in ({"of": "SM_Cup", "size": [640, 360], "light": "studio"}, {"of": [{"of": "SM_A", "at": [0, 0, 1], "clip": "Walk", "time": 1}], "sky": {"kind": "dawn", "sun": [40, 25], "air": "misty"}, "sizes": [256, 512]},
            {"of": "A", "mood": "crypt", "smoke": [{"from": [0, 0, 1], "kind": "incense"}], "sheet": {"turns": 4, "frames": 8}, "out": "a.png"}, {"of": "A", "lights": [{"area": [1, 1, 2], "size": 1}, {"ball": [0, 0, 1], "r": .1}, {"spot": [1, 2, 3], "gobo": "window"}, {"sun": [40, 20]}], "env": {"top": "#abc", "windows": [{"way": [1, 0, 0]}]}}):
        put(json.dumps(a))
    asks_more()
elif of == "kept":
    put(b"\0" + struct.pack("<Q", 2) + lst(b"SM_A.glb\0") + lst(b"glTFabc") + lst(b"B.png\0") + lst(b""))
    put(b"\1" + struct.pack("<6Q4fQ", 2, 2, 2, 1, 1, 1, 0, 0, 0, .1, 0) + lst(bytes(32), 4) + lst(bytes(32), 4) + lst(bytes(4), 4))
    put(b"\2" + struct.pack("<4Qf", 8, 4, 0, 0, 1) + struct.pack("<Q", 1) + lst(b"ab") + struct.pack("<Q", 1) + lst(b"cd") + lst(b"") + lst(b"x") + lst(png(0, 8, 0, 8, 8)) + struct.pack("<Q", 1) + bytes(10) + lst(bytes(32), 32) + b"\0\xff" + struct.pack("<Q", 1) + lst(b"PNG") + struct.pack("<Q", 1) + lst(b"note\0"))
elif of == "hoard":
    # (fuzz_hoard.c has its own of each kind that are well: here only which kind it is.)
    for k in range(5):
        put(bytes([k]))
        put(bytes([k]) + struct.pack("<Q", 1) + bytes(48))
elif of in ("level", "maps"):
    put(b"\0")        # as of hoard
elif of == "cords":
    # A few lines and up to two things, by the target's own bytes; and the arrays as numpy writes them, beside them one thing.
    for k in range(24):
        put(bytes([k * 4 % 128 + k % 4, k]) + bytes(rng.randrange(255) for _ in range(260)))
    at = [x for q in range(9) for x in (.05 * (1, .7, 0, -.7, -1, -.7, 0, .7, 1)[q], .05 * (0, .7, 1, .7, 0, -.7, -1, -.7, 0)[q], .004 * q)]
    put(b"\x88" + npz(zipfile.ZIP_STORED, at=npy("<f8", (9, 3), at), first=npy("<u4", (2,), [0, 9]), pin=npy("|u1", (9,), [1] + [0] * 7 + [1]), r=npy("<f8", (1,), [.004]), wide=npy("<f8", (1,), [0]), slack=npy("<f8", (1,), [0])))
elif of == "held":
    for k in range(4):
        put(bytes([k]))   # as of hoard
elif of == "sums":
    for k in range(10):
        for bits in (0, 2, 16, 18, 34, 48):
            put(bytes([k, 2, 30, 5, 9, bits]) + bytes(rng.randrange(256) for _ in range(900)))
elif of in ("whole", "hair", "baked", "once", "strips", "fallen", "land"):
    # A sculpted mesh of two faces, with a layer of each kind.
    floats, ids = (lambda *a: struct.pack(f"<{len(a)}f", *a)), (lambda *a: struct.pack(f"<{len(a)}I", *a))
    layers = [(b"normal", 2, 2, lst(floats(*[0, 0, 1] * 6), 12)), (b"uv", 2, 1, lst(floats(*[.5] * 12), 8)), (b"color", 0, 3, lst(bytes(range(16)), 4)), (b"mat", 1, 4, lst(ids(0, 1), 4)), (b"wear", 0, 0, lst(floats(0, .5, 1, 2), 4))]
    whole = b"\3" + lst(floats(0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 1), 12) + lst(ids(0, 3, 6), 4) + lst(ids(0, 1, 2, 0, 2, 3), 4)
    for some in (layers, layers[:1], []):
        put(whole + struct.pack("<Q", len(some)) + b"".join(b"\1" + lst(name + b"\0") + struct.pack("<II", by, kind) + rest for name, by, kind, rest in some))
elif of in ("whole", "hair", "baked", "land"):
    put(b"\0")        # the target writes itself the ones that are well
    put(b"\1")
    if of == "once":
        put(b"\2")
elif of == "service":
    asks = re.findall(r'"(\{\\"op.*?\})"[,\s]', read(os.path.join(top, "c/service/test.c")).decode()) + re.findall(r'"(\{\\"op.*?\})"\}', read(os.path.join(top, "c/fuzz/fuzz_left.c")).decode())
    for a in asks:
        put(a.replace('\\"', '"').replace("@", "."))
    for k in ("incense", "smoke", "steam", "chimney", "dust", "fire", "torch", "explosion", "magic"):
        put(json.dumps({"op": "effect", "kind": k, "out": f"fx/{k}.png", "frames": 2, "size": 48}))
    for a in ({"op": "grain", "dir": "grain"}, {"op": "trace", "path": "crate.star", "reference": "ref.png"}, {"op": "trace", "reference": "ref.png"}, {"op": "query", "recipe": "crate.star", "q": {"walk": True}}):
        put(json.dumps(a))
    # What moves, and what the later messages know.
    of_ = {"path": "stick.star", "clip": "Walk"}
    for a in ({"op": "rig", **of_, "timing": True, "contacts": [{"a": "foot_l", "b": "foot_r"}, {"a": "hand_l", "b": "head", "gap": .1}]}, {"op": "rig", "path": "stick.star", "tree": True}, {"op": "rig", "path": "stick.star", "bend": 40, "bones": ["calf_l", "head"]}, {"op": "rig", "path": "body.fbx", "tree": True, "times": [0, .5]},
              {"op": "film", **of_, "frames": 3, "views": ["front", 40, "60/-30"], "size": 60, "trails": ["foot_l", "hand_r.tip"], "onion": True, "out": "f.png"}, {"op": "film", **of_, "between": [.1, .6], "frames": 2, "near": ["head", .3], "follow": True, "rest": True, "size": 50, "out": "g.png"},
              {"op": "film", **of_, "times": [0, .2, .9], "paint": "weights", "shutter": .5, "size": 40, "out": "h.png"}, {"op": "render", "path": "stick.star", "of": "SK_P", "size": 40, "samples": 1, "draft": True, "fresh": True, "crop": [.2, .2, .5, .5], "zoom": 2, "beside": "ref.png", "out": "r.png"},
              {"op": "adopt", "path": "crate.glb", "unlit": 0, "height": .05, "tris": 200, "name": "SM_Mine", "recipe": "mine.star", "origin": {"by": "me", "licence": "CC0", "seed": 3}},
              {"op": "match", "path": "crate.star", "asset": "SM_Pole", "reference": {"path": "ref.png", "landmarks": {"top": [16, 4]}}, "landmarks": {"top": [16, 4], "foot": [16, 30]}, "size": {"height": .3}, "outline": True}, {"op": "match", "path": "crate.star", "asset": "SM_Pole", "reference": {"path": "ref.png", "turn": 30, "tilt": 10, "lens": 50, "box": [2, 2, 28, 28]}, "against": False, "near": [16, 16], "across": 8},
              {"op": "review", "path": "crate.star", "platform": "mobile", "accept": [{"check": "unbaked", "of": "SM_Pole", "why": "the pole is only a stand-in far behind the crate"}]}, {"op": "review", "path": "stick.star", "asset": "SK_P", "platform": "switch"}, {"op": "brief", "path": "crate.star", "asset": "SM_Pole", "set": {"reference": "ref.png", "must": ["round top", "steel foot"], "size": [0.04, 0.04, 0.3], "tris": 300}, "met": {"round top": {"part": "Steel"}}, "drop": {"steel foot": "the user wants no foot on it any more"}}, {"op": "brief", "path": "stick.star", "asset": "SK_P", "set": {"must": ["walks"]}, "met": {"walks": {"clip": "Walk"}}},
              {"op": "snap", "path": "crate.star", "label": "one", "keep": True}, {"op": "snap", "path": "crate.star", "meant": ["SM_Pole"], "against": "last"}, {"op": "snap", "path": "stick.star", "against": "HEAD"}, {"op": "export", "recipe": "stick.star", "dir": "out", "engine": "web", "together": "Set", "side": 128}, {"op": "export", "recipe": "crate.star", "dir": "out", "engine": "web", "small": "prop", "kb": 40, "tris": 60},
              {"op": "export", "recipe": "stick.star", "dir": "ue", "engine": "unreal", "accept": [{"check": "floats", "of": "SK_P", "why": "the body of sticks has gaps between its limbs on purpose"}]}, {"op": "export", "recipe": "stick.star", "dir": "gd", "engine": "godot"}, {"op": "show", **of_, "of": "SK_P", "time": .3}, {"op": "convert", "path": "stick.star", "out": "s.glb", "small": "figure", "tris": 100}, {"op": "diff", "a": "stick.star", "b": "crate.star"}, {"op": "query", "recipe": "crate.star", "q": {"open": "SM_Crate"}}, {"op": "check", "path": "stick.star"}):
        # Of a length at which what takes long is asked too (fuzz_tame.h, seldom).
        x = json.dumps(a)
        put(x + " " * (-len(x) % 64))
    words = re.findall(r'"([A-Za-z_][A-Za-z_0-9]{1,20})"', "".join(read(p).decode() for d in ("service", "ask", "review", "query") for p in files(f"c/{d}/*.c", 200000)))
    dict_of([f'"{w}":' for w in words] + [f'"{w}"' for w in words] + ["$serde_json::private::Number", "crate.star", "crate.glb", "body.fbx", "ref.png", "SM_Pole", "SM_Crate", "Hips", "Leg", "Walk", "stick.star", "SK_P", "foot_l", "null", "true", "[1, 2, 3]", "-1", "1e300"])
elif of == "keys":
    # Each byte is a small choice (fuzz_keys.c): any of them are a body and what is done to it.
    for k in range(40):
        put(bytes(rng.randrange(250) for _ in range(60 + 20 * (k % 12))))
elif of == "look":
    for t in ('kind = "toon"\npalette = "autumn"\nink = 0.01\nsteps = 3', 'kind = "voxel"\ncell = .1\nleave = ["SM_Moon", "SM_*"]', 'kind = "lowpoly"\npalette = ["#102030", \'#fff\']\ndetail = 2\nchunky = 0.5\nseed = 7',
              'kind = "retro"\nsize = 64\nfps = 15', 'kind = "clay\\")\\nAsset(\\"x"', 'kind = "real"', 'x = [[1]]\ny = {z = 1}', 'kind = "paper"\ndetail = 1e300\nchunky = nan'):
        put("[look]\n" + t + "\n")
    dict_of(["kind = ", "palette = ", "leave = ", "ink = ", "steps = ", "cell = ", "detail = ", "chunky = ", "size = ", "fps = ", "seed = ", "[look]\n", "\\n", "\\\"", "\\u0022", "\\u000a", "1e300", "inf", "nan", "-1", "true", "[", "]"]
            + re.findall(r'"(\w{3,10})"', read(os.path.join(top, "c/look/guise.c")).decode()))
elif of == "text":
    for p in files("**/art.toml", 4000):
        put(b"\0" + read(p))
    put(b"\0[rules]\ntexel = 5_12\nwhen = 1979-05-27T07:32:00Z\n[classes.pole]\nmatch = [\"SM_P*\", 'x', \"\"\"a\\\n  b\"\"\"]\nsize_max = -3.0e+2\nhex = 0xFF\n[[many]]\na.b.\"c\" = {x = 1, y = [inf, nan, true]}\n[[many]]\n")
    for a in ({"method": "initialize", "params": {"protocolVersion": "2025-06-18"}}, {"method": "ping"}, {"method": "tools/list"}, {"method": "tools/call", "params": {"name": "art_build", "arguments": {"recipe": "a.star"}, "_meta": {"progressToken": 1}}}, {"method": "none"}):
        put(b"\1" + json.dumps({"jsonrpc": "2.0", "id": 1, **a}).encode())
        put(b"\1" + json.dumps({"jsonrpc": "2.0", "id": {"a": ["x\n"]}, **a}).encode())
    for t in ('{"a":[1,-0.0,1e5,1.5e-300,null,true,false],"b":{"c":"\\u00e9\\ud83d\\ude00\\n"},"a":2}', "[[[[]]]]", " \u3000x\u00a0", '{"$serde_json::private::Number":"1.50"}', "{" + ",".join(f'"k{i}":{i}' for i in range(40)) + "}"):
        put(b"\2" + t.encode())
    put(b"\3" + struct.pack("<12d", 0., -0., 1., 1e23, 5e-324, 1.7976931348623157e308, 9007199254740993., .1, 1e16, 1e-5, float("nan"), float("inf")) + struct.pack("<8f", 1e-45, 3.4028235e38, .1, 16777216., 1e-6, 1e12, 8.5e9, 0.))
    dict_of(re.findall(r'"([A-Za-z_/]{2,30})"', read(os.path.join(top, "c/service/mcp.c")).decode()) + ["true", "false", "inf", "nan", "0x", "0o", "0b", "1979-05-27", "07:32:00", "[[", "]]", "\"\"\"", "'''", "\\u", "\\U0010ffff", "\\x", " = ", "\r\n", "1e300", "$serde_json::private::Number", "\"id\":", "\"params\":", "\ufeff"])
elif of == "since":
    # (The target itself writes the list that the calls leave, and changes that.)
    files_ = [["a.star", "0" * 32, 5, True], ["more/b.txt", "0" * 32, 3, True]]
    for l in ([{"id": 1, "label": "one", "said": True, "files": files_}], [{"id": 1, "label": "one", "files": [files_[0], ["../out.txt", "none", 0, False]]}], [{"id": 1, "label": "one", "files": [files_[0], [".git/config", "0" * 32, 1, True]]}],
              [{"id": 18446744073709551615, "files": files_[:1]}, {"id": 1, "label": "one", "files": [["a.star", "0" * 32, 1 << 60, False]]}], {}, [None]):
        for a in ({"path": "a.star"}, {"path": "a.star", "back": "one"}, {"path": "a.star", "against": "one", "keep": False, "photo": "more/b.txt"}, {"path": "a.star", "against": "HEAD"}, {"path": "../out.txt"}):
            put(json.dumps(a) + "\n" + json.dumps(l))
            put(json.dumps(a) + "\n")
    dict_of(['"id":', '"label":', '"said":', '"files":', '"path":', '"against":', '"back":', '"label":', '"keep":', '"asset":', '"photo":', '"meant":', '"last"', '"before"', '"HEAD"', '"one"', '"none"', "true", "false", "null", "../", ".git/", "a.star", "more/b.txt", "SM_A", "[]", "{}", "1e300", "-1"])
elif of == "left":
    # (As the calls leave it themselves is what the target changes most: these are odd ones.)
    snaps = [{"id": 1, "label": "one", "said": True, "files": [["crate.star", "0" * 32, 236, True], ["../up.star", "none", 0, False]]}, {"id": 2, "files": [["crate.star", "0" * 32, 236, True], ["a/b.glb", "0" * 32, 1 << 40, False], ["none.star", "none", 0, False]]},
             {"id": 3, "label": "one", "files": [["crate.star", "1" * 32, 236, True]]}, {"id": 18446744073709551615, "files": [["crate.star", "2" * 32, 0, True]]}]
    look = {"of": "0" * 12, "reference": "0" * 12, "id": 1, "with": "ref.png", "score": {"all": 70, "shape": 60, "colour": 50, "detail": 40, "light": 30}, "kept": {"faults": [["top height", "top is 3 cm too tall"]], "zones": {"top": [50, 60]}, "aim": [1, 2, 0, 3, 1, 0, 0], "other": [[1, 2, 0, 3, 1, 0, 0], .5], "asked": [None] * 9 + ["relay-art 305"]}}
    brief = lambda must: {"crate.star": {"SM_Pole": {"must": must, "size": [.04, .04, .3], "tris": 400, "reference": "ref.png", "score": {"all": 10}, "clips": ["Walk"]}, "SM_New": {"must": []}}}
    must = [{"what": "a round top", "proof": {"part": "Steel"}}, {"what": "a foot", "dropped": "not wanted"}, {"what": "a ring", "proof": {"region": "top"}}]
    manifest = {"assets": {"SM_Pole": {"file": "SM_Pole.glb", "recipe": "crate.star", "textures": {"T_x": {"file": "T_x.png"}}}, "SM_Old": {"file": "SM_Old.glb", "recipe": "crate.star"}, "SM_Other": {"file": "SM_Other.glb", "recipe": "other.star"}}, "textures": {"T_x": {"file": "T_x.png", "of": "SM_Pole"}}, "materials": {"Steel": {}}, "scenes": [{"name": "crate", "recipe": "crate.star"}], "accepted": [], "recipe": "crate.star", "format": 1}
    as_lists = {**manifest, "assets": [{"name": k, **v} for k, v in manifest["assets"].items()], "textures": [{"name": "T_x", "file": "T_x.png", "recipe": "crate.star"}]}
    state = {"id": 3, "at": 1, "items": [{"id": 1, "title": "A crate", "file": "1.glb", "path": "crate.star"}], "list": [{"id": 2, "file": "2.glb", "pins": [{"at": [0, 0, 1], "text": "x", "part": 1}]}], "title": "A crate", "file": "1.glb"}
    first = [brief(must)] * 5 + [snaps] * 3 + [{"looks": [look, {**look, "id": 2}]}] * 2 + [state] * 2 + [manifest] * 2 + [{"accepted": [{"check": "poke", "of": "SM_Pole", "why": "w", "file": "out/SM_Pole.glb"}]}]
    for i, d in enumerate(first):
        i = {8: 26, 9: 27}.get(i, i)        # 8, 9, 22 and 25 look for a camera each time, which takes ten seconds
        put(bytes([i]) + json.dumps(d).encode())
    for i in (40, 41, 42):
        for l in (snaps, snaps[1:2], snaps[2:]):
            put(bytes([i]) + json.dumps(l).encode())
    for i in range(5):
        put(bytes([i]) + json.dumps(brief(["a round top", 1])).encode())
    for i in (12, 13):
        put(bytes([i]) + json.dumps(as_lists).encode())
    for p in files("**/art.toml", 4000):
        put(b"\x0f" + read(p))
    rules = b"[defaults]\nbudget = 60000\ncollision = \"optional\"\ntexels = [200, 900.5]\n[[class]]\nname = \"pole\"\nmatch = [\"SM_P*\", 'SK_*']\nbudget = 100\nmax_materials = 1\nmax_hull_verts = 8\nclosed = true\nsize_min = [0.1, 0.1, 0.1]\nsize_max = [3.0, 3.0, 3.0]\npivot = \"base\"\nname_prefix = \"SM_\"\ntexel = 512\ntexture_max = 1024\ntexture_mb = 1.5\nclose = false\n[room]\nmin = [-1, -1, 0]\nmax = [1, 1, 1]\n[layout]\nembed = [\"SM_Shell\"]\ngap = 0.1\n"
    for i in (15, 35, 36):
        put(bytes([i]) + rules)
    origin = {"from": "a generator", "name": "gen", "licence": "CC0", "seed": 3, "picture": "ref.png", "command": "x", "at": 1, "sha": "00"}
    for i in (33, 34):
        put(bytes([i]) + json.dumps(origin).encode())
    put(b"\x10" + json.dumps({"time": 1, "of": ["SM_Pole"], "size": 16}).encode())
    seen = {"ref": {"photo": "ref.png", "from": [.75, -.75, .15], "right": [.70710678, .70710678, 0], "up": [0, 0, 1], "back": [.70710678, -.70710678, 0], "f": 90, "c": [16, 16], "away": 1.06, "mid": "x", "points": {"top": [0, 0, .3], "foot": [0, 0, 0]}, "seen": {"nose": [22, 6], "crown": [19, 3], "withers": [15, 7], "tail": [6, 9], "paw_l": [15, 27], "paw_r": [14, 28], "hindpaw_r": [5, 27], "top": [16, 2]}}}
    for i in (37, 38, 39):
        put(bytes([i]) + json.dumps(seen).encode())
    for b in list(glbs()):
        for i in (*range(17, 22), 24, 43):
            put(bytes([i]) + b)
    for k, b in enumerate(looked_glbs()):
        put(bytes([(17, 18, 19, 20, 21, 24, 43)[k % 7]]) + b)
    words = re.findall(r'"([A-Za-z_][A-Za-z_0-9]{1,20})"', "".join(read(p).decode() for d in ("service", "review", "since", "check", "godot") for p in files(f"c/{d}/*.c", 200000)))
    dict_of([f'"{w}":' for w in words] + ["SM_Pole", "SM_Crate", "Steel", "crate.star", "[]", "{}", "null", "1", "-1", "1e300", "[[1]]", "[1]", '"bufferViews":[1]'])
elif of == "figure":
    for b in list(glbs()) + list(glbs_more()):
        put(b)
    body = read(os.path.join(top, "tests/c_fig/body.fbx"))
    put(body)
    for packed in (0, 1):
        put(binary_fbx(body, packed))
    names = re.findall(rb"[A-Z][A-Za-z]{3,24}", read(os.path.join(top, "tests/c_fig/body.fbx")))
    dict_of([x.decode() for x in names] + re.findall(r'"([A-Za-z_0-9]{2,30})"', read(os.path.join(top, "c/fig/read.c")).decode()) + ["18446744073709551615", "4294967295", "65536", "1e300", "-1"])
elif of == "guest":
    # A byte that says what is asked of it, then the file.
    for k, b in enumerate(list(glbs()) + list(glbs_more())):
        put(bytes([k * 37 % 256]) + b)
    names = re.findall(r'"([A-Za-z_:. <*0-9]{3,40})"', read(os.path.join(top, "c/retarget/test.c")).decode().split("static const char *theirs")[0])
    dict_of(sorted({x.replace("*", y).replace("<", z) for x in names for y, z in (("L", "Left"), ("R", "Right"))}) + ["1e300", "-1", "65535"])
elif of == "bones":
    # Four bytes that say what is asked, then the file.
    for k, b in enumerate(list(glbs()) + list(glbs_more())):
        put(bytes([k * 37 % 256, k % 12, k * 5 % 256, k * 3 % 256]) + b)
    dict_of(["1e300", "-1", "65535"])
elif of == "played":
    # Three bytes that say what is asked, then the file.
    for k, b in enumerate(list(glbs()) + list(glbs_more())):
        put(bytes([(k * 37 | 64) % 256, k * 11 % 256 if k % 3 == 0 else 0, k * 7 % 256]) + b)
    dict_of(["mixamorig:LeftFoot", "foot_l", "calf_r", "Bip01 L Hand", "hand_r", "upperarm_l", "1e300", "-1", "65535"])
elif of == "putin":
    put(b'{}')
    put(b'{"at":{"knee_l":[0.07,0,0.25],"arm":[[0.1,0,1.1],[0.3,0,1.15],[0.6,0,1.2]]},"bones":{"leg":4},"hard":["Skin"],"drop":["head"],"root_at":[0,0,0.6]}')
    put(b'{"joints":[["hip",null,[0,0,0.5]],["knee_l","hip",[0.07,0,0.25]],["arm","hip",[0.1,0,1.1]],["hand","arm",[0.5,0,1.18]]],"hard":true}')
    put(b'{"joints":"person"}')
    put(b'{"only":true,"at":{"arm_l":[[0,0,1.1],[0.6,0,1.2]]},"bones":3,"hard":true}')
    dict_of(['"at"', '"bones"', '"hard"', '"drop"', '"root_at"', '"only"', '"joints"', '"person"', '"root"', '"knee_l"', '"leg"', '"tail"', '"body"', "null", "true", "[0,0,1]", "1e300", "-0.0", "64", "[]", "{}"])
elif of == "mimic":
    # Four bytes that say what is asked, then the file.
    for k, b in enumerate(list(heads()) * 3 + list(glbs())[:6]):
        put(bytes([k // 4 * 44 % 256 if k < 12 else k, k * 5 % 256, k * 3 % 256, k * 20 % 256]) + b)
    dict_of(["1e300", "-1", "65535"])
elif of == "grid":
    for how in ((20, 9, 9, 1, 9, 1, 30, 20), (49, 13, 13, 2, 90, 3, 120, 60), (7, 7, 7, 0, 30, 0, 200, 5), (0, 0, 0, 2, 1, 2, 5, 0)):
        put(bytes(how) + bytes(range(256)) * 4)
elif of == "litho":
    for i in range(64):
        put(bytes([i, 90 + i, 100, i * 3, 120, i, i, 77]) + b"PEACHES\nin syrup\n400 g")
    dict_of(["PEACHES", "\n", "é", "3:45", "100", "Q", "ace of spades"])
elif of == "lean":
    # What lies in tests/fuzz/lean are real answers; these are the words it looks for.
    put(b'[{"op":"build","recipe":"a.star"},{"assets":[{"asset":"SM_A","tris":1,"ms":6000.5}],"fails":["SM_A: x: y"],"findings":[{"check":"x","severity":"error","message":"y","fix":"z"}]}]')
    dict_of([f'"{w}"' for w in sorted(set(re.findall(r'"([a-z_]{1,16})"', read(os.path.join(top, "c/service/lean.c")).decode())))] + ["1e-300", "-0.0", "1e300", "[]", "{}", "null", '"a_l < b_l [0.10 -0.00 1.00]"', '"a_r < b_r [-0.10 0.00 1.00]"'])
elif of == "brought":
    body = read(os.path.join(top, "tests/c_fig/body.fbx"))
    of_ = {i: end for i, end in enumerate(re.findall(r'^    \{"in(\.\w+)"', read(os.path.join(top, "c/fuzz/fuzz_brought.c")).decode(), re.M))}
    n20 = 20
    tri = npy("<f4", (2, 3, 3), [0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 0, 0, 1, 0]); uv = npy("<f4", (2, 3, 2), [0, 1, 1, 1, 1, 0, 0, 1, 1, 0, 0, 0])
    row = b"\2\2\0\x10" + (b"\x90\x40" * 4)
    jpg = []
    try:
        from PIL import Image
        for more in ({"quality": 60}, {"progressive": True}):
            b = io.BytesIO()
            Image.frombytes("RGB", (24, 16), bytes((x * k) % 256 for x in range(24 * 16) for k in (3, 5, 7))).save(b, "JPEG", **more)
            jpg.append(b.getvalue())
    except ImportError:
        pass
    b = next(glbs())
    long = struct.unpack("<I", b[12:16])[0]
    j = json.loads(b[20:20 + long])
    j["buffers"] = [{"byteLength": len(b) - 28 - long, "uri": "data:application/octet-stream;base64," + base64.b64encode(b[28 + long:]).decode()}]
    some = "Timecode,BlendShapeCount,JawOpen,EyeBlinkLeft,HeadYaw\r\n" + "".join("00:00:00:%02d.000,61,%.2f,%.2f,.1\r\n" % (i, i / 9, 1 - i / 9) for i in range(9))
    KINDS = {".glb": list(glbs()) + list(glbs_more()) + list(models())[:6], ".fbx": [body, binary_fbx(body, 0), binary_fbx(body, 1)], ".csv": [some.encode(), b"0,1\n", b"time\tjawOpen\n0\t.5\n1\t0"],
        ".npz": [npz(zipfile.ZIP_STORED, tri=tri, uv=uv, color=npy("|u1", (n20, n20, 3), [i % 256 for i in range(n20 * n20 * 3)])), npz(zipfile.ZIP_DEFLATED, v=npy("<f4", (4, 3), [0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1]), f=npy("<i4", (4, 3), [0, 2, 1, 0, 1, 3, 1, 2, 3, 2, 0, 3]))],
        ".png": [png(2, 8, 0), png(6, 8, 0, 16, 16), png(3, 4, 0), png(0, 16, 0)], ".jpg": jpg, ".gltf": [json.dumps(j).encode()],
        ".obj": [b"o Box\nv 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nv .5 .5 1\nvt 0 0\nvt 1 0\nvt .5 1\nusemtl Red\nf 1/1 4/2 3/3 2/2\nf 1 2 5\nf 2 3 5\nusemtl Glass\nf 3 4 5\nf 4 1 5\n"],
        ".ply": [b"ply\nformat ascii 1.0\nelement vertex 4\nproperty float x\nproperty float y\nproperty float z\nproperty uchar red\nproperty uchar green\nproperty uchar blue\nelement face 4\nproperty list uchar int vertex_indices\nend_header\n0 0 0 255 0 9\n1 0 0 255 0 9\n0 1 0 255 0 9\n0 0 1 9 9 9\n3 0 2 1\n3 0 1 3\n3 1 2 3\n3 2 0 3\n"],
        ".stl": [bytes(80) + struct.pack("<I", 4) + b"".join(struct.pack("<12fH", 0, 0, 0, *a, *b, *c, 0) for a, b, c in (((0, 0, 0), (0, 1, 0), (1, 0, 0)), ((0, 0, 0), (1, 0, 0), (0, 0, 1)), ((1, 0, 0), (0, 1, 0), (0, 0, 1)), ((0, 1, 0), (0, 0, 0), (0, 0, 1))))],
        ".hdr": [b"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 4 +X 16\n" + row * 4], ".exr": [read(p) for p in files("tests/exr/*.exr", 5000)]}
    for i, end in of_.items():
        for b in KINDS[end]:
            put(bytes([i]) + b)
    dict_of(re.findall(r'"([A-Za-z_0-9]{2,30})"', read(os.path.join(top, "c/file/glb_read.c")).decode() + read(os.path.join(top, "c/fig/read.c")).decode()) + ["18446744073709551615", "4294967295", "1e300", "nan", "-1", "tri.npy", "uv.npy", "v.npy", "f.npy"])
elif of == "guard":
    for i in range(3):
        put(bytes([i]) + bytes(60))
        put(bytes([i]) + b"\1\2\3\4\5\1" + "a line\n\nand \u00e9 another\r\n".encode() * 9)
elif of == "lines":
    asks = [a.replace('\\"', '"').replace("@", ".") for a in re.findall(r'"(\{\\"op.*?\})"[,\s]', read(os.path.join(top, "c/service/test.c")).decode())]
    calls = []
    for a in asks:
        try: calls.append(json.loads(a))
        except ValueError: pass
    for i, a in enumerate(calls):
        args = {k: v for k, v in a.items() if k not in ("op", "root")}
        call = {"jsonrpc": "2.0", "id": i, "method": "tools/call", "params": {"name": "art_" + str(a["op"]), "arguments": args, "_meta": {"progressToken": i}}}
        put(b"\1" + json.dumps(call).encode())
    for a in ({"method": "initialize", "params": {"protocolVersion": "2025-06-18"}}, {"method": "ping"}, {"method": "tools/list"}, {"method": "none"}, {"method": "tools/call", "params": {"name": "none"}}):
        put(b"\1" + json.dumps({"jsonrpc": "2.0", "id": 1, **a}).encode() + b"\n" + json.dumps({"jsonrpc": "2.0", "id": {"a": ["x\n"]}, **a}).encode())
    for l in ("build crate.star SM_Pole", "check crate.star", "check crate.glb size=[1,2,3] more=[all]", 'query crate.star {"bbox":"SM_Pole"}', "where crate.star 0 .1 1e300", "view crate.star SM_Crate --overlay wear --views front --size 32 --turn 30 --zoom 2 --at 0,0,.1",
              "view crate.glb overlay=clay from=below size=32", "view crate.star SM_Crate overlay=faults", "diff crate.star photo.star --picture", "export crate.star out SM_Pole --godot", "export crate.star web --web small=prop kb=200", 'export crate.star out --accept [{"check":"poke","of":"x","why":"y"}]',
              "rig body.fbx clip=Walk", "film body.fbx clip=Walk size=32 times=[0,.5]", "convert crate.glb small.glb small=prop", "adopt crate.glb", "render crate.star SM_Pole size=24 samples=1", 'match crate.star {"reference":"ref.png"}', 'match {"reference":["ref.png"],"points":{}}',
              "review crate.star", 'brief crate.star asset=SM_Pole set={"must":["a"]}', "snap crate.star label=one", "show crate.star title=x", "grain grain --pictures", "effect smoke size=32 frames=2", "spec", "spec render light", "stats --pretty", "stats --full", "stop force=true", "stop --force"):
        put(b"\0" + "\n".join(l.split(" ")).encode())
    # As a shell and Python say them.
    for l in (["view", "--help"], ["help", "render"], ["-h"], ["help"], ["stop", "-h"], ["query", "crate.glb", "{'turn': 'SM_Pole', 'axis': (0, .5, 1.), 'to': -90,}"], ["render", "crate.glb", "camera={'from': [.4, -.2, +1], 'to': (0, 0, .2)}", "draft=False", "size=24"],
              ["check", "crate.glb", "more=all", "size=[.6,.4"], ["view", "crate.glb", "{\"near\": [.1, None, 'it\\'s \"so\"']"]):
        put(b"\0" + "\n".join(l).encode())
    words = re.findall(r'"([A-Za-z_-][A-Za-z_0-9-]{1,20})"', "".join(read(p).decode() for p in files("c/service/*.c", 200000)))
    dict_of([f"\n{w}\n" for w in words] + [f'"{w}":' for w in words] + ["art_", "=", "[", "{", "]", "}", "crate.star", "SM_Pole", '"arguments":', "tools/call", "\n", "1e300", "-1"])
elif of == "shelf":
    # Each file of each story: one length or number of its head another, one bit, cut, with the ones it was made into not there.
    for story in range(8):
        for file in range(12):
            for gone in (0, 0xFFFF):
                put(bytes([story, file, gone & 255, gone >> 8, 1]) + struct.pack("<I4B", rng.randrange(64), 128 + rng.choice((0, 3, 4, 5, 7)), rng.randrange(13), 0, 0))
                put(bytes([story, file, gone & 255, gone >> 8, 0]) + struct.pack("<I4B", rng.randrange(1 << 20), rng.randrange(8), rng.randrange(256), 1, 1))
elif of == "caught":
    # Numbers mostly as models have them (a byte below 230 and one more), now and then any.
    for i in range(60):
        put(bytes(rng.randrange(256) if rng.random() < .3 else rng.randrange(200) for _ in range(rng.choice((200, 900, 2400)))))
elif of == "hairs":
    # What groom_curves (groom/abc.c) writes, packed: one hair; six of two to 37 points, the last a guide; forty of two points.
    trees = [zlib.decompress(base64.b85decode(b)) for b in (
        'c-r$%Pb^RT&%pSel>rPyAQZzJ?F-gFvM0wc_AOjnx0_`?NQ?<8Cjg-upxg!xDC2eaoezF9W%?WcpWE?&SJz~qkUdb^?(CT}w#aOlIWB1C5My@_njSMKBS}Pnfsrr0C_g_p9!QoJ#Al`~GErb)<c5eP=jY@XffYdo(n~W_Qdyw7b)a+!lwJX)4?t~kfbxA;^zxX^z26s+@VNVT>zWx5QJw>+%E4g4%$c0%;tq^Zh8iPk$f+JWIOpm6(wm=Bm0H<(-d|*3NH_q~clL}AjO_pmg*ry;A@{-hM}Fl+#nXSwecyPcPSj&U3b|uA^c)j-5hQdWvu0!Bm0ix#%a}pRVD9_{)guArPkf*em2htDe!1wt`*UnsT7hn}1!0&SYD}nhL_rxFa|{?5IrWNDbJCphQi>OuI503W1|$KUz{r^wmReMjnVecI=mX>mCYKhKr8*@RXBIo=rG!)#q%IN(U|?h|&rB)F02#%nmsphKo|>N<kXV$MTg(o%ArI>0bx`^dloo?J%?(QbgQ|~%x|9nZVF?VZdg(xOVSYIPV=zNhDliZSVA_Nr`WUpJ`Zb~Apfs0}m|4V5$RI{kZUfXjhS^X?5R}e>S|ACPk59~ucPuE#$xKcx$;{8QElSNvtkg{`Dv`i2_=7#NC5NFL_r#*2#7ftSlGMBsTSIGLpadu97o^&j=4D!E7Q@5dwxp;u)w&=*1+Egv_Djr7wav^cF*b@XiN|41SxJR8P)TZ0K~ZW6#EoUC$tC$k_)Is3o1T`Fp9nTz2+feB{0c>UmK5Xz1w8RNiWtwqt+y&p&PdHov~^5M25F0T2BqBiG9zn<I4}*Tg3>Qs9z=iy<I4;a$kz&0;-8cil39|IieZEmI1#fTMJtSLsl~v+24!D|6!#5}q4a8KS~?9)OK+ew4@7eV0GvByyZ',
        'c-rlldr(wW9LMh}gdmDbBql1jr70<jOR3=A0|-&Z1U}YroU!$?TwrzCUGFXrN5@$mnjk^_Bef-C0#XPX2XZt7Lc|1<#lQ!e0fRhzB;jLHl&S38v%j+~YUcDue>CjO-SfHU{2t$P?(f`tcViN{H0}{2Ip)cb&kS3`Xlmjuht~()z16z;liiiME@Gbq#vI!bz~gL<8BWdF&NlEp;@|7hIrets$fD}OH~KSh7sA7Alhvvi=3yS@VIJoHhUvX})noT+de6`9T0P^wyQSpx^e>x>y@e3wDIdpszS9ds<GcwF=QWOzj7=2u`eYUUPBEx7@dZJCjAXQ}Pp#ML1!4ppi7A?R-U+-zq3wewNRTZH6Ajtu_=1mp@|P5yi&ZOrmsIQtyk_fluZ7`S2hp`w>u>0>{!sc9`}&2UPpnYiYx!pegU<H7{!RF!!~G8#W^FC?YqCaD#xnfu{kfLOz-Cr1_o4l$$vOcz6eT2#r#4uN7x3pO*CGY3MRK_Za3}V4cgR(HjOO~n@Gar2%u(#yS1N%s*}kO}gz=STch()IHaO-X!lfnt=we|R*hHgEUIz)^>enIP4@zkqRClkKaIVFIH6H-q66AKVkZ^TX6*?G|PjjJV6?ud^+S}3n8T%k+Kc1K6*kAe?yZ&OQhczN+2UIFzT<-!0vjbyp624Keoz3&?p*HMW-tC0vR9<I)@o5E{(P+2d4}>eP%g~}}r)V71GxIp%HKwHq`-5+ixDGXR{V&h|isnMw7VRh861f-ohvh-c0(3TVFX6)N2T}TxT~rV9i^(EvYB`BcE#C&YT2Mz>Dq*Y_1ym+c&1lPs)r7s*{EDpB=o*JLL3B;-?H@t7QIVs#`K~kY7`F3{3*qv%<!tL-H)_M;F~V$48C%=!0XFB@BUzq=Uzs()md<&J#zFZPya{LYPC<J%O$6V$D0}K;!UI9!XlsKn&4p5vWrWvd@JRdOG>DmoxTCKT?$>0Xl`4O#2Sq#2CR{AtgThPaK(0JAf9X8J+|eR5YaobfMzYW56Q0N&Mc#{pK|>vKzp;q$`B9B%#7;!#g&tsiBIlH~p}xxzpsg2mnWG3tt?EaYrZ1s$M`C?D>>c|$OQpvNFWjM4$YgcE-3qz<1cE)nMnrr^ZCIu9B;lR~JJ^JTdax;B)6*IV3zHhytjtq14x4NFp5{WOC8xo6EUK<*B;2rJ5)$_e-H#pZO@w!JFF?2Y&p=FZPR)dsN+ps?Tc{o+lbt0zsbK@I=W~eGb40{>@cj@el^3XHynkCE&Tf>Rb`dn}Lz$VEAZ8)nr$5qpVa=BzemU0s6KJczn%fY)M~V9!=8iRYKrT^xC*-<-HD7^TZCG;`T_3Eu8*=@OHTOWSJ6Lls<a&TLU$tL5`lNAldHNG;%I2;0ub#g8{)YBO-<-(6@uIye{2K8V$MG@E;fZy`eP|pnfckOQmw7g8HkWhfD;N757%6f1mGcMq^gxGugzj42I%Rr&m3GS^H%S1lHO27p|2k;B_>UP{FRKB{wR0JXYk-m0CWPzajRirWj6@O}hs#Ogs$0nmCXJdmN~7_qRGlKE^5L9OV+_;9uh?kd3%p_(iF2AJ-jpPU8XLd~aZ$WJIhGT+WTOjY7=*W;JX`fKSD~F~Q^bt-u(cn7U4ZS}>}G%IS<5&FB;vSqF1x^^87%#n=lf9qF7O`&|C#hH5FbgLMsWG3K$4-S=8*vF;lBeJw86I4{4$KIIE^aIV9;vRoJphCDFj~2ZJf;srU_33zKtA{oPd)kP7t__k?AI0XHo=);6+)k)*E<5icS-vG1}K&VG>gK5Q9G6Zi)FlE}2(obSC*cl}YtCaZ*j`A=rc$3<7VmX-wtSCcW^i=yH4X1g)MU@jV|45~oj}`m7`dJ??ntS)!h2a`yDWMs*UO%qha+)S{beu~@mP)OjJceq6)6Sikmh@k{Jfr3SA3_pV?P6Sr=K#-!z+2oX$**va9tQeNoKFi`zWk?rp*^C4(AK`ng>wNwpl8?=7{d$Z!;',
        'c-rlkUuYCZ9LHxhe=vz@ln9oJ#0M!#jejl(=D5xzq4=l4oYjhdYWC*t=8~1Y+hcd{ycD7PVATg76iPwqgWQ9af>J?^4QK)u@!^7@_~291QY!U9Y@xK&7u~)2&E|J%)7GaHvat92?RRE=^PA7i&g=~g@gw{h(cW(()$40%$o}bLxAw(5OI`hm0cY&e%0SbgY%bab;KMLHc=V<gN~h(_r7djo@$|)elN;8I?p^0g)GvN_vQml7`}6+1|NrvU`~JfV@4MQ+-Z{4V<hLWAU4EnK=5O=~ze(o!rN%Q=S391~;3V7Ih}Jq}TUJ*0e+zltNSC`hh}JB%lx13WwGs$J1tTr$p!Hp_H$XU9FYS40JqG2EuAMTUKKSFy!Jn6pU;q7^<FI#5K=A}hIFZS;s%D{8J90xq?e2T^M5+Gag+aRS^U;rg+EqI0H=j`PCM*5Q_v3URy#?tL<4Qkw_U!nKPC~s>>A!_^isDlgC)6{Uhe+>WN{>V$Y(`HY-NCwVz44j+t3Kqf^cJKC`Ac2quXGaXGXGGgC_Y7TLS5z`_REwm^H+KT=?>Pzxdi?M@h6BsLHr5gPY{2C_!GpRApQjLCx|~m{0ZVu5PyRB6U3h){uJ@2h(AUADdJBNe~S21#GfMm6!E8sKSlg0;!hEOiuhB+pCSGX@n?uXL;M-y&k%ox_%p<xA^r^UXNW&T{2AiU5PydFS8ugj4K}=b_ceP<-}SBj>#On?Yu6t<eS3NV>~M4W4z8U|wc}|A=T6%%A1s|Rj$YyS$NJv7uuwx^pDUYX-8cy1!ylJDY5ep-U;5C+Pxy-SKL6PK{rb0>n;p%yb8`TkE9M5GE$VcHnd!}?opKi=nify`Q>QJ;?G?6bq=d7i-+x?^D%eHQ%N@h%$))#<<VCqXPPF<XM%o<?LbY~sJGoU@**Ld()@f9$LauVMxd~1;nF;9zTW*o|dpK3c<g?c_b6Ar4&LKap8q12s(taeZ*YO{}5^~V~IJ92_dT_iCbHi@@r$AcmqX*|S`4a+P273oOcoWKXZs<MvylJGkYgoCMElfVLj@$0?mjeGvaVNLoVJo+7KJs446*)JyG3rCvowD*GR>&Dq!wK2PT)QBmc`F^(^!=SYD`G~@jcn3g{cqwF-BQ%ABJ8{^T$y80q+H9MEqWx3o-r+6jlcATAW5sVYPL@DmM?6dEvbJqxUl<fCp9dxJl2y;1<mxnVCCw?O;M@)Ygh#9H!Kf+0#Pq+OuT+ms4|c|yvJ}&@luHH>LRW~)2jR}YyH<k9n|taxJSV@wo3hNX}xV=hrvDvkB!HM',
    )]
    kind = {"kind": "fur", "mat": "Fur", "strands": 6, "shine": 1.0, "wet": 0.2, "coat": True, "own": True, "thin": 0.0, "glow": None}
    lists = [{"strips": ["Fur"]}, {"strands": 6, "file": "x_Groom.abc", "strips": ["Fur"], "groups": [kind, dict(kind, glow=[1, .5, .2, 3], coat=False)]}, {"strips": ["Mane", "Fur", 3, ""], "groups": {"shine": 1e300}}, {"strips": "Fur"}]
    for i, tree in enumerate(trees):
        for j, l in enumerate(lists):
            l = json.dumps(l).encode()
            for how in ((0, 1, 2, 33, 62, 101, 126) if j < 2 else (i + j,)):
                put(bytes([how, len(l) % 256, len(l) // 256]) + l + tree)
    put(b"\0\1\0{" + trees[0])
    put(b"\0\0\0" + trees[0][:len(trees[0]) // 2])
    dict_of(['"strips":', '"groups":', '"shine":', '"wet":', '"glow":', '"coat":', "Fur", "1e300", "-1", "null", "Ogawa"])
else:
    sys.exit(f"no seeds for {of}")
print(f"{of}: {n} seeds")
