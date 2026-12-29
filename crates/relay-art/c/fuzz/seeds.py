#!/usr/bin/env python3
"""seeds.py <target> <folder>: what a target of c/fuzz begins with, from the repository's own files and a few made here; and beside the folder,
<target>.dict, the words its texts are written in. The same every time."""
import base64, glob, io, json, os, random, re, struct, sys, zlib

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


def dict_of(words):
    with open(to + ".dict", "w") as f:
        for w in sorted(set(words)):
            if 0 < len(w) <= 60:
                f.write('"' + "".join(c if 32 <= ord(c) < 127 and c not in '"\\' else "".join(f"\\x{b:02x}" for b in c.encode()) for c in w) + '"\n')


def png(kind, bits, laced, wide=13, high=9):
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
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", wide, high, bits, kind, 0, 0, laced)) + more + chunk(b"IDAT", zlib.compress(raw, rng.randrange(10))) + chunk(b"IEND", b"")


def pngs():
    for kind, all_bits in ((0, (1, 2, 4, 8, 16)), (2, (8, 16)), (3, (1, 2, 4, 8)), (4, (8, 16)), (6, (8, 16))):
        for bits in all_bits:
            for laced in (0, 1):
                yield png(kind, bits, laced)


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


def lines(name):
    return [x for x in read(os.path.join(top, "tests/c_recipe", name)).decode().splitlines() if x and x[0] != "#"]


KEYS = "and break continue def elif else for if in lambda load not or pass return None True False print len range list dict tuple str int float bool sorted reversed enumerate zip min max any all abs hash type repr dir getattr hasattr fail struct".split()
OPS = "( ) [ ] { } : ; , . = == != < > <= >= + - * / // % ** << >> | & ^ ~ += -= *= //= %= |= -> ... \n \n\x20\x20 \t ''' \"\"\" r\" b\" f\" # \\ \\x41 \\u0041 \\N .format( %s %d %r %x 0x 0b 0o 1e9 1e999 .join( .append( .pop( .sort( .get( .items( .keys( .update( .extend( .insert( .remove( .split( .strip( .replace( .find( .elems( .codepoints(".split(" ")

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
elif of == "picture":
    for b in pngs():
        put(b)
    by_pil([("WEBP", {"quality": 60}), ("WEBP", {"lossless": True}), ("JPEG", {"quality": 60}), ("JPEG", {"progressive": True}), ("JPEG", {"subsampling": 2, "restart_marker_blocks": 2})])
    dict_of(["RIFF", "WEBP", "VP8 ", "VP8L", "VP8X", "ALPH", "ANIM", "ANMF", "IHDR", "IDAT", "\\xff\\xda"])
elif of in ("glb", "model"):
    for b in glbs():
        put(b)
    if of == "model":
        tri = struct.pack("<12fH", 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0)
        put(bytes(80) + struct.pack("<I", 3) + tri * 3)
        put("solid a\n" + "facet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 1 0 0\nvertex 0 1e0 .5\nendloop\nendfacet\n" * 2 + "endsolid a\n")
        dict_of(["solid", "facet", "vertex", "nan", "inf", "endsolid", "1e99", "POSITION", "indices", "\"count\":", "\"byteStride\":", "4294967295", "18446744073709551615"])
    else:
        dict_of(re.findall(r'"([A-Za-z_0-9]{2,30})"', read(os.path.join(top, "c/file/glb_read.c")).decode()) + ["18446744073709551615", "4294967295", "65536", "1e300", "-1"])
elif of == "npz":
    def npy(kind, shape, values, turned=False):
        h = f"{{'descr': '{kind}', 'fortran_order': {turned}, 'shape': {shape}, }}"
        h += " " * (-(len(h) + 11) % 64) + "\n"
        fmt = {"<f4": "f", "<f8": "d", "<i4": "i", "<i8": "q", "<u4": "I", "|u1": "B", "<u2": "H"}[kind]
        return b"\x93NUMPY\1\0" + struct.pack("<H", len(h)) + h.encode() + struct.pack(f"<{len(values)}{fmt}", *values)
    import zipfile
    def npz(how, **arrays):
        b = io.BytesIO()
        with zipfile.ZipFile(b, "w", how) as z:
            for k, a in arrays.items():
                with z.open(zipfile.ZipInfo(k + ".npy"), "w", force_zip64=True) as f: f.write(a)
        return b.getvalue()
    v, f = [0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1], [0, 2, 1, 0, 1, 3, 1, 2, 3, 2, 0, 3]
    for how in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED):
        put(npz(how, v=npy("<f4", (4, 3), v), f=npy("<i8", (4, 3), f)))
        put(npz(how, verts=npy("<f8", (4, 3), v, True), faces=npy("<u4", (3, 4), f), colors=npy("|u1", (4, 3), [200] * 12)))
        put(npz(how, v=npy("<f4", (4, 3), v), f=npy("<u2", (4, 3), f), c=npy("<f4", (4, 4), [.5] * 16), other=npy("<i4", (3,), [1, 2, 3])))
    dict_of(["PK\x01\x02", "PK\x05\x06", "NUMPY", "'descr'", "'fortran_order': True", "'shape': (", "'<f8'", "'<i8'", "4294967295", "v.npy", "f.npy", "c.npy"])
elif of == "probe":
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
elif of == "exr":
    for p in files("tests/exr/*.exr"):
        put(read(p))
    row = b"\2\2\0\x10" + (b"\x90\x40" * 4)
    put(b"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 4 +X 16\n" + row * 4)
    put(b"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\nEXPOSURE=2\n\n-Y 2 +X 4\n" + bytes(range(100, 132)))
    put(b"#?RADIANCE\n\n-Y 3 +X 9\n" + (b"\2\2\0\x09" + (b"\x03abc" + b"\x86\x40") * 4) * 3)
    dict_of(["compression", "channels", "chlist", "dataWindow", "box2i", "tiles", "tiledesc", "lineOrder", "#?RADIANCE", "#?RGBE", "FORMAT=32-bit_rle_rgbe", "-Y ", "+X ", "+Y ", "-X ", "EXPOSURE="])
elif of == "font":
    for p in files("assets/fonts/*.ttf"):
        put(read(p))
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
    for name in ("calls.txt", "places.txt", "forged.txt", "worn.txt"):
        for x in lines(name):
            put(x)
    if of == "recipe":
        for name in ("figure.txt", "clip.txt", "cloth.txt", "clay.txt", "refused.txt", "robots.txt"):
            for x in lines(name):
                put(x.split(" # ")[0])
        for x in re.split(r"(?m)^#### .*\n", read(os.path.join(top, "c/answers/quoted.txt")).decode()):
            if 20 < len(x) < 2000 and ".done(" in x:
                put(x)
    for x in read(os.path.join(top, "tests/whole/small.star")).decode().splitlines():
        if len(x) < 590 and "Asset(" in x:
            put(x)
    words = " ".join(lines("calls.txt") + lines("forged.txt") + lines("worn.txt") + lines("places.txt") + (sum((lines(x) for x in ("figure.txt", "clip.txt", "cloth.txt", "clay.txt", "robots.txt")), []) if of == "recipe" else []))
    dict_of(re.findall(r"[A-Za-z_]\w*\.\w+\(|\w+=|\"[^\"]{1,20}\"|\b\w{2,20}\b", words))
elif of == "ask":
    src = "".join(read(p).decode() for p in files("c/ask/*.c", 200000))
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
elif of == "kept":
    def lst(b, k=1):
        return struct.pack("<Q", len(b) // k) + b
    put(b"\0" + struct.pack("<Q", 2) + lst(b"SM_A.glb\0") + lst(b"glTFabc") + lst(b"B.png\0") + lst(b""))
    put(b"\1" + struct.pack("<6Q4fQ", 2, 2, 2, 1, 1, 1, 0, 0, 0, .1, 0) + lst(bytes(32), 4) + lst(bytes(32), 4) + lst(bytes(4), 4))
    put(b"\2" + struct.pack("<4Qf", 8, 4, 0, 0, 1) + struct.pack("<Q", 1) + lst(b"ab") + struct.pack("<Q", 1) + lst(b"cd") + lst(b"") + lst(b"x") + lst(png(0, 8, 0, 8, 8)) + struct.pack("<Q", 1) + bytes(10) + lst(bytes(32), 32) + b"\0\xff" + struct.pack("<Q", 1) + lst(b"PNG") + struct.pack("<Q", 1) + lst(b"note\0"))
elif of in ("whole", "hair", "baked", "once", "strips", "fallen", "land"):
    put(b"\0")        # the target writes itself the ones that are well
    put(b"\1")
    if of == "once":
        put(b"\2")
elif of == "service":
    asks = re.findall(r'"(\{\\"op.*?\})"[,\s]', read(os.path.join(top, "c/service/test.c")).decode()) + re.findall(r'"(\{\\"op.*?\})"\}', read(os.path.join(top, "c/fuzz/fuzz_left.c")).decode())
    for a in asks:
        put(a.replace('\\"', '"').replace("@", "."))
    words = re.findall(r'"([A-Za-z_][A-Za-z_0-9]{1,20})"', "".join(read(p).decode() for d in ("service", "ask", "review", "query") for p in files(f"c/{d}/*.c", 200000)))
    dict_of([f'"{w}":' for w in words] + [f'"{w}"' for w in words] + ["$serde_json::private::Number", "crate.star", "crate.glb", "body.fbx", "ref.png", "SM_Pole", "SM_Crate", "Hips", "Leg", "Walk", "null", "true", "[1, 2, 3]", "-1", "1e300"])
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
elif of == "left":
    thing = {"name": "SM_Pole", "key": "00", "tris": 60, "lo": [0, 0, 0], "hi": [.04, .04, .3], "parts": [["Steel", "Steel", 60, [0, 0, .15], [.04, .04, .3]]], "clips": [["Walk", 1.5, []]]}
    snaps = [{"id": 1, "label": "one", "things": [thing]}, {"id": 2, "label": None, "things": [{**thing, "name": "SM_Old"}]}]
    look = {"of": "0" * 12, "reference": "0" * 12, "id": 1, "with": "ref.png", "score": {"all": 70, "shape": 60, "colour": 50, "detail": 40, "light": 30}, "kept": {"faults": [["top height", "top is 3 cm too tall"]], "zones": {"top": [50, 60]}, "aim": [1, 2, 0, 3, 1, 0, 0], "other": [[1, 2, 0, 3, 1, 0, 0], .5], "asked": [None] * 9 + ["relay-art 305"]}}
    brief = lambda must: {"crate.star": {"SM_Pole": {"must": must, "size": [.04, .04, .3], "tris": 400, "reference": "ref.png", "score": {"all": 10}, "clips": ["Walk"]}, "SM_New": {"must": []}}}
    must = [{"what": "a round top", "proof": {"part": "Steel"}}, {"what": "a foot", "dropped": "not wanted"}, {"what": "a ring", "proof": {"region": "top"}}]
    manifest = {"assets": {"SM_Pole": {"file": "SM_Pole.glb", "recipe": "crate.star", "textures": {"T_x": {"file": "T_x.png"}}}, "SM_Old": {"file": "SM_Old.glb", "recipe": "crate.star"}, "SM_Other": {"file": "SM_Other.glb", "recipe": "other.star"}}, "textures": {"T_x": {"file": "T_x.png", "of": "SM_Pole"}}, "materials": {"Steel": {}}, "scenes": [{"name": "crate", "recipe": "crate.star"}], "accepted": [], "recipe": "crate.star", "format": 1}
    as_lists = {**manifest, "assets": [{"name": k, **v} for k, v in manifest["assets"].items()], "textures": [{"name": "T_x", "file": "T_x.png", "recipe": "crate.star"}]}
    state = {"id": 3, "at": 1, "items": [{"id": 1, "title": "A crate", "file": "1.glb", "path": "crate.star"}], "list": [{"id": 2, "file": "2.glb", "pins": [{"at": [0, 0, 1], "text": "x", "part": 1}]}], "title": "A crate", "file": "1.glb"}
    first = [brief(must)] * 5 + [snaps] * 3 + [{"looks": [look, {**look, "id": 2}]}] * 2 + [state] * 2 + [manifest] * 2 + [{"accepted": [{"check": "poke", "of": "SM_Pole", "why": "w", "file": "out/SM_Pole.glb"}]}]
    for i, d in enumerate(first):
        put(bytes([i]) + json.dumps(d).encode())
    for i in range(5):
        put(bytes([i]) + json.dumps(brief(["a round top", 1])).encode())
    for i in (12, 13):
        put(bytes([i]) + json.dumps(as_lists).encode())
    for p in files("**/art.toml", 4000):
        put(b"\x0f" + read(p))
    put(b"\x0f[rules]\ntexel = 512\n[classes.pole]\nmatch = [\"SM_P*\"]\nbudget = 100\nsize_max = 3.0\n[palette]\nsteel = \"#ff8800\"\n")
    put(b"\x10" + json.dumps({"time": 1, "of": ["SM_Pole"], "size": 16}).encode())
    seen = {"ref": {"photo": "ref.png", "from": [.75, -.75, .15], "right": [.70710678, .70710678, 0], "up": [0, 0, 1], "back": [.70710678, -.70710678, 0], "f": 90, "c": [16, 16], "away": 1.06, "mid": "x", "points": {"top": [0, 0, .3], "foot": [0, 0, 0]}, "seen": {"nose": [22, 6], "crown": [19, 3], "withers": [15, 7], "tail": [6, 9], "paw_l": [15, 27], "paw_r": [14, 28], "hindpaw_r": [5, 27], "top": [16, 2]}}}
    for i in (26, 27, 28):
        put(bytes([i]) + json.dumps(seen).encode())
    for b in list(glbs()):
        for i in range(17, 22):
            put(bytes([i]) + b)
    words = re.findall(r'"([A-Za-z_][A-Za-z_0-9]{1,20})"', "".join(read(p).decode() for d in ("service", "review", "check", "godot") for p in files(f"c/{d}/*.c", 200000)))
    dict_of([f'"{w}":' for w in words] + ["SM_Pole", "SM_Crate", "Steel", "crate.star", "[]", "{}", "null", "1", "-1", "1e300", "[[1]]", "[1]", '"bufferViews":[1]'])
elif of == "figure":
    for b in glbs():
        put(b)
    put(read(os.path.join(top, "tests/c_fig/body.fbx")))
    names = re.findall(rb"[A-Z][A-Za-z]{3,24}", read(os.path.join(top, "tests/c_fig/body.fbx")))
    dict_of([x.decode() for x in names] + re.findall(r'"([A-Za-z_0-9]{2,30})"', read(os.path.join(top, "c/fig/read.c")).decode()) + ["18446744073709551615", "4294967295", "65536", "1e300", "-1"])
elif of == "lean":
    # What lies in tests/fuzz/lean are real answers; these are the words it looks for.
    put(b'[{"op":"build","recipe":"a.star"},{"assets":[{"asset":"SM_A","tris":1,"ms":6000.5}],"fails":["SM_A: x: y"],"findings":[{"check":"x","severity":"error","message":"y","fix":"z"}]}]')
    dict_of([f'"{w}"' for w in sorted(set(re.findall(r'"([a-z_]{1,16})"', read(os.path.join(top, "c/service/lean.c")).decode())))] + ["1e-300", "-0.0", "1e300", "[]", "{}", "null", '"a_l < b_l [0.10 -0.00 1.00]"', '"a_r < b_r [-0.10 0.00 1.00]"'])
else:
    sys.exit(f"no seeds for {of}")
print(f"{of}: {n} seeds")
