#!/usr/bin/env python3
"""seeds.py <target> <folder>: what a target of c/fuzz begins with, from the repository's own files and a few made here; and beside the folder,
<target>.dict, the words its texts are written in. The same every time."""
import glob, io, json, os, random, re, struct, sys, zlib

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
    for p in files("tests/c_star/**/*", 4000):
        if os.path.isfile(p):
            put(read(p))
    for p in files("recipes/*.star"):
        t = read(p).decode()
        for i in range(0, min(len(t), 12000), 3000):
            put(t[t.rfind("\n", 0, i) + 1:i + 3000])
    dict_of(KEYS + OPS)
elif of in ("recipe", "make"):
    for name in ("calls.txt", "places.txt", "forged.txt", "worn.txt"):
        for x in lines(name):
            put(x)
    for x in read(os.path.join(top, "tests/whole/small.star")).decode().splitlines():
        if len(x) < 590 and "Asset(" in x:
            put(x)
    words = " ".join(lines("calls.txt") + lines("forged.txt") + lines("worn.txt") + lines("places.txt"))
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
else:
    sys.exit(f"no seeds for {of}")
print(f"{of}: {n} seeds")
