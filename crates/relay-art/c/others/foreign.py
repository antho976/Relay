"""Models as other programs write them, and whether relay-art takes each for the same thing.

    foreign.py write <dir>             one hut in every form below (numpy only, nothing of those programs is run)
    foreign.py read <relay-art> <dir>  check, rig, convert and adopt of every model in <dir>; its size, its triangles and its colours against the hut's
    foreign.py again <relay-art> <ours> <theirs>   each .glb of <ours> beside what another program made of it (the same name, .glb or .fbx) in <theirs>: size, triangles, bones, clips, shapes

The hut is 2 m wide, 1 m deep and 1.5 m high: a red body, a blue roof, and a sign whose picture is green above and yellow below (its two triangles, where there are no pictures). Files that Blender,
three.js or assimp made of the same hut (`run.sh`) are read by `read` as these are. A name that ends in _bare has lost its colours and is held to its shape alone.
"""
import base64, json, os, struct, subprocess, sys, tempfile, zlib
from concurrent.futures import ThreadPoolExecutor
import numpy as np

RED, BLUE, GREEN, YELLOW = (.8, .05, .04), (.03, .1, .7), (.05, .6, .1), (.9, .7, .05)   # light
WIDE, DEEP, TALL = 2., 1., 1.5


def to_srgb(c): return [12.92 * x if x <= .0031308 else 1.055 * x ** (1 / 2.4) - .055 for x in c]
def bytes_of(c): return [round(255 * x) for x in to_srgb(c)]


def hut():
    """Parts of it, z up, its front to -y: name, material, points, faces (corner lists), UVs by corner."""
    def box(x0, y0, z0, x1, y1, z1):
        p = [(x, y, z) for z in (z0, z1) for y in (y0, y1) for x in (x0, x1)]
        return p, [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]
    out = []
    p, f = box(-.9, -.4, 0, .9, .4, 1)
    out.append(("Body", "Red", p, f, None))
    p = [(-1, -.5, 1), (1, -.5, 1), (1, .5, 1), (-1, .5, 1), (-1, 0, 1.5), (1, 0, 1.5)]
    out.append(("Roof", "Blue", p, [(0, 3, 2, 1), (0, 1, 5, 4), (2, 3, 4, 5), (3, 0, 4), (1, 2, 5)], None))
    p, f = box(-.3, -.42, .3, .3, -.4, .9)
    uv = [[(0, 0)] * 4 for _ in f]
    uv[2] = [(0, 0), (1, 0), (1, 1), (0, 1)]
    out.append(("Sign", "Sign", p, f, uv))
    return out


def png(px):
    h, w = px.shape[:2]
    def part(k, d): return struct.pack(">I", len(d)) + k + d + struct.pack(">I", zlib.crc32(k + d))
    raw = b"".join(b"\0" + px[y].astype(np.uint8).tobytes() for y in range(h))
    return b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + part(b"IDAT", zlib.compress(raw)) + part(b"IEND", b"")


def sign():
    px = np.zeros((64, 64, 3))
    px[:32], px[32:] = bytes_of(GREEN), bytes_of(YELLOW)
    return png(px)


COLOR = {"Red": RED, "Blue": BLUE, "Sign": (1, 1, 1)}


def normal(p):
    n = np.cross(np.subtract(p[1], p[0]), np.subtract(p[2], p[0]))
    return n / np.linalg.norm(n)


def write_obj(d):
    """As Blender 4 and later write it: y up, one normal a face, 1-based."""
    o, at, uvs, ways = ["# Blender 5.0.1", "# www.blender.org", "mtllib hut.mtl"], 1, 1, 1
    for name, mat, p, faces, uv in hut():
        o.append("o " + name)
        o += ["v %.6f %.6f %.6f" % (x, z, -y) for x, y, z in p]
        o += ["vn %.4f %.4f %.4f" % (n[0], n[2], -n[1]) for n in (normal([p[i] for i in f]) for f in faces)]
        o += ["vt %.6f %.6f" % t for f in (uv or []) for t in f]
        o += ["s 0", "usemtl " + mat]
        for k, f in enumerate(faces):
            o.append("f " + " ".join("%d/%s/%d" % (at + i, uvs + 4 * k + j if uv else "", ways + k) for j, i in enumerate(f)))
        at, ways, uvs = at + len(p), ways + len(faces), uvs + (4 * len(faces) if uv else 0)
    open(d + "/blender.obj", "w").write("\n".join(o) + "\n")
    m = ["# Blender 5.0.1 MTL File: 'None'", "# www.blender.org"]
    for name, c in COLOR.items():
        m += ["", "newmtl " + name, "Ns 250.000000", "Ka 1.000000 1.000000 1.000000", "Kd %.6f %.6f %.6f" % c, "Ks 0.500000 0.500000 0.500000", "Ke 0.000000 0.000000 0.000000", "Ni 1.500000", "d 1.000000", "illum 2"]
        if name == "Sign": m.append("map_Kd hut sign.png")
    open(d + "/hut.mtl", "w").write("\n".join(m) + "\n")
    open(d + "/hut sign.png", "wb").write(sign())


def corners():
    """Every triangle's corners with their colours: for what knows no materials."""
    at, color, way = [], [], []
    for _, mat, p, faces, uv in hut():
        for k, f in enumerate(faces):
            for t in range(1, len(f) - 1):
                for j in (0, t, t + 1):
                    at.append(p[f[j]]); way.append(normal([p[i] for i in f]))
                    color.append(COLOR[mat] if mat != "Sign" else (YELLOW if t == 1 else GREEN))
    return np.array(at, np.float32), np.array(color, np.float32), np.array(way, np.float32)


def write_ply(d):
    at, c, way = corners()
    c8 = np.array([bytes_of(x) for x in c], np.uint8)
    for name, form, e in (("ascii", "ascii", None), ("binary", "binary_little_endian", "<"), ("big", "binary_big_endian", ">")):
        head = "ply\nformat %s 1.0\ncomment Created by Blender 5.0.1\nelement vertex %d\n" % (form, len(at)) + "".join("property float %s\n" % x for x in ("x", "y", "z", "nx", "ny", "nz"))
        head += "".join("property uchar %s\n" % x for x in ("red", "green", "blue", "alpha")) + "element face %d\nproperty list uchar uint vertex_indices\nend_header\n" % (len(at) // 3)
        with open(d + "/blender_%s.ply" % name, "wb") as f:
            f.write(head.encode())
            for i in range(len(at)):
                if e: f.write(struct.pack(e + "6f4B", *at[i], *way[i], *c8[i], 255))
                else: f.write((" ".join("%g" % x for x in (*at[i], *way[i])) + " %d %d %d 255\n" % tuple(c8[i])).encode())
            for i in range(0, len(at), 3):
                if e: f.write(struct.pack(e + "B3I", 3, i, i + 1, i + 2))
                else: f.write(b"3 %d %d %d\n" % (i, i + 1, i + 2))


def write_stl(d):
    at, _, way = corners()
    with open(d + "/slicer_bare.stl", "wb") as f:
        f.write(b"solid that is not a text".ljust(80, b" ") + struct.pack("<I", len(at) // 3))
        for i in range(0, len(at), 3): f.write(struct.pack("<12fH", *way[i], *at[i:i + 3].ravel(), 0))
    with open(d + "/text_bare.stl", "w") as f:
        f.write("solid hut\n")
        for i in range(0, len(at), 3):
            f.write("facet normal %e %e %e\n outer loop\n" % tuple(way[i]) + "".join("  vertex %e %e %e\n" % tuple(x) for x in at[i:i + 3]) + " endloop\nendfacet\n")
        f.write("endsolid hut\n")


class Doc:
    def __init__(s, by): s.b = b""; s.j = {"asset": {"version": "2.0", "generator": by}, "accessors": [], "bufferViews": []}
    def view(s, b, **k):
        s.b += b"\0" * (-len(s.b) % 4)
        s.j["bufferViews"].append({"buffer": 0, "byteOffset": len(s.b), "byteLength": len(b), **k})
        s.b += b
        return len(s.j["bufferViews"]) - 1
    def acc(s, x, kind, ends=False, **k):
        a = {"bufferView": s.view(x.tobytes(), **k), "componentType": {"float32": 5126, "uint16": 5123, "uint32": 5125, "uint8": 5121}[x.dtype.name], "count": len(x), "type": kind}
        if ends: a["min"], a["max"] = x.min(0).tolist(), x.max(0).tolist()
        s.j["accessors"].append(a)
        return len(s.j["accessors"]) - 1
    def glb(s, path):
        s.b += b"\0" * (-len(s.b) % 4)
        s.j["buffers"] = [{"byteLength": len(s.b)}]
        j = json.dumps(s.j, separators=(",", ":")).encode()
        j += b" " * (-len(j) % 4)
        open(path, "wb").write(struct.pack("<4sII", b"glTF", 2, 28 + len(j) + len(s.b)) + struct.pack("<I4s", len(j), b"JSON") + j + struct.pack("<I4s", len(s.b), b"BIN\0") + s.b)


def y_up(p): p = np.array(p, np.float32); return np.stack([p[..., 0], p[..., 2], -p[..., 1]], -1)


def one(part):
    """A part as points of its own for each face."""
    name, mat, p, faces, uv = part
    at, way, t, tri = [], [], [], []
    for k, f in enumerate(faces):
        n = len(at)
        at += [p[i] for i in f]; way += [normal([p[i] for i in f])] * len(f)
        t += [(u, 1 - v) for u, v in (uv[k] if uv else [(0, 0)] * len(f))]
        tri += [x for j in range(1, len(f) - 1) for x in (n, n + j, n + j + 1)]
    return np.array(at, np.float32), np.array(way, np.float32), np.array(t, np.float32), np.array(tri)


def write_glb(d):
    """Blender's: a node for each thing, y up in the meshes, colours as factors, a lamp and a camera, extensions with nothing in them we know."""
    g = Doc("Khronos glTF Blender I/O v5.0.21")
    g.j.update(extensionsUsed=["KHR_lights_punctual", "KHR_materials_specular", "KHR_materials_ior", "KHR_materials_clearcoat"], scene=0, nodes=[], meshes=[], materials=[],
               extensions={"KHR_lights_punctual": {"lights": [{"color": [1, 1, 1], "intensity": 54.35, "type": "point", "name": "Light"}]}},
               cameras=[{"name": "Camera", "perspective": {"aspectRatio": 1.7778, "yfov": .4, "zfar": 100, "znear": .1}, "type": "perspective"}])
    for name, c in COLOR.items():
        m = {"doubleSided": True, "name": name, "pbrMetallicRoughness": {"baseColorFactor": [*c, 1], "metallicFactor": 0, "roughnessFactor": .5}, "extensions": {"KHR_materials_ior": {"ior": 1.45}, "KHR_materials_specular": {"specularFactor": .5}}}
        if name == "Sign": m["pbrMetallicRoughness"] = {"baseColorTexture": {"index": 0}, "metallicFactor": 0, "roughnessFactor": .5}
        g.j["materials"].append(m)
    for i, part in enumerate(hut()):
        at, way, uv, tri = one(part)
        mid = np.array([0, 0, float(i)])                        # each stands off, and its mesh the other way
        g.j["meshes"].append({"name": "Cube.%03d" % i, "primitives": [{"attributes": {"POSITION": g.acc(y_up(at - mid), "VEC3", True, target=34962), "NORMAL": g.acc(y_up(way), "VEC3", target=34962), "TEXCOORD_0": g.acc(uv, "VEC2", target=34962)},
                                                                               "indices": g.acc(tri.astype(np.uint16), "SCALAR", target=34963), "material": i}]})
        g.j["nodes"].append({"mesh": i, "name": part[0], "translation": y_up(mid).tolist()})
    g.j["nodes"] += [{"extensions": {"KHR_lights_punctual": {"light": 0}}, "name": "Light", "translation": [4, 6, -1]}, {"camera": 0, "name": "Camera", "translation": [7, 5, 7]}]
    g.j["scenes"] = [{"name": "Scene", "nodes": [0, 1, 2, 3, 4]}]
    g.j["textures"], g.j["images"], g.j["samplers"] = [{"sampler": 0, "source": 0}], [{"bufferView": g.view(sign()), "mimeType": "image/png", "name": "hut sign"}], [{"magFilter": 9729, "minFilter": 9987}]
    g.glb(d + "/blender.glb")


def write_flat(d):
    """Blender's again, with no picture at all: every colour is a material's own, as most low poly is made."""
    g = Doc("Khronos glTF Blender I/O v5.0.21")
    all_ = {"Red": RED, "Blue": BLUE, "Green": GREEN, "Yellow": YELLOW}
    g.j.update(scene=0, scenes=[{"name": "Scene", "nodes": [0]}], nodes=[{"mesh": 0, "name": "Hut"}], meshes=[{"name": "Hut", "primitives": []}], materials=[{"name": k, "doubleSided": True, "pbrMetallicRoughness": {"baseColorFactor": [*c, 1], "metallicFactor": 0, "roughnessFactor": .5}} for k, c in all_.items()])
    at, c, way = corners()
    for k, (name, color) in enumerate(all_.items()):
        its = np.all(np.isclose(c, color), 1); its = np.repeat(its[::3], 3)
        g.j["meshes"][0]["primitives"].append({"attributes": {"POSITION": g.acc(y_up(at[its]), "VEC3", True, target=34962), "NORMAL": g.acc(y_up(way[its]), "VEC3", target=34962)}, "indices": g.acc(np.arange(its.sum(), dtype=np.uint16), "SCALAR", target=34963), "material": k})
    g.glb(d + "/blender_flat.glb")


def write_assimp(d):
    """assimp's: one root with a matrix that stands z up on its feet, colours at the points as four floats, whole numbers of 32 bits, no names."""
    g = Doc("Open Asset Import Library (assimp v5.4.3)")
    at, c, way = corners()
    prim = {"attributes": {"POSITION": g.acc(at, "VEC3", True), "NORMAL": g.acc(way, "VEC3"), "COLOR_0": g.acc(np.concatenate([c, np.ones((len(c), 1), np.float32)], 1), "VEC4")}, "indices": g.acc(np.arange(len(at), dtype=np.uint32), "SCALAR"), "material": 0, "mode": 4}
    g.j.update(scene=0, scenes=[{"nodes": [0]}], nodes=[{"name": "ROOT", "children": [1], "matrix": [1, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0, 0, 0, 0, 0, 1]}, {"name": "", "mesh": 0}], meshes=[{"name": "", "primitives": [prim]}], materials=[{}])
    g.glb(d + "/assimp.glb")


def write_three(d):
    """three.js': one text with its numbers and pictures inside it; its groups scaled and turned; unlit for the sign."""
    g = Doc("THREE.GLTFExporter r180")
    g.j.update(extensionsUsed=["KHR_materials_unlit"], scene=0, nodes=[], meshes=[], materials=[])
    for i, part in enumerate(hut()):
        at, way, uv, tri = one(part)
        m = {"pbrMetallicRoughness": {"baseColorFactor": [*COLOR[part[1]], 1], "metallicFactor": 0, "roughnessFactor": 1 if part[0] != "Sign" else .9}, "name": part[1]}
        if part[0] == "Sign": m["pbrMetallicRoughness"] = {"metallicFactor": 0, "roughnessFactor": .9, "baseColorTexture": {"index": 0, "texCoord": 0}}; m["extensions"] = {"KHR_materials_unlit": {}}
        g.j["materials"].append(m)
        g.j["meshes"].append({"primitives": [{"mode": 4, "attributes": {"POSITION": g.acc(at * 100, "VEC3", True, target=34962), "NORMAL": g.acc(way, "VEC3", target=34962), "TEXCOORD_0": g.acc(uv, "VEC2", target=34962)}, "indices": g.acc(tri.astype(np.uint16), "SCALAR", target=34963), "material": i}]})
        g.j["nodes"].append({"mesh": i, "name": part[0]})
    h = .5 ** .5
    g.j["nodes"].append({"name": "Group", "rotation": [-h, 0, 0, h], "scale": [.01, .01, .01], "children": [0, 1, 2]})
    g.j["scenes"] = [{"name": "AuxScene", "nodes": [3]}]
    g.j["textures"], g.j["images"], g.j["samplers"] = [{"sampler": 0, "source": 0}], [{"mimeType": "image/png", "uri": "data:image/png;base64," + base64.b64encode(sign()).decode()}], [{"magFilter": 9729, "minFilter": 9987, "wrapS": 33071, "wrapT": 33071}]
    g.j["buffers"] = [{"byteLength": len(g.b), "uri": "data:application/octet-stream;base64," + base64.b64encode(g.b).decode()}]
    json.dump(g.j, open(d + "/three.gltf", "w"))


def write(d):
    os.makedirs(d, exist_ok=True)
    for f in (write_obj, write_ply, write_stl, write_glb, write_flat, write_assimp, write_three): f(d)


# ---- and back
def picture(path):
    """The pixels of a PNG as numbers; only what this needs: 8 bits, not interlaced."""
    b = open(path, "rb").read(); at, raw = 8, b""
    while at < len(b):
        n, k = struct.unpack_from(">I4s", b, at)
        if k == b"IHDR": w, h, _, kind = struct.unpack_from(">IIBB", b, at + 8)
        if k == b"IDAT": raw += b[at + 8:at + 8 + n]
        at += 12 + n
    c = {0: 1, 2: 3, 6: 4}[kind]; raw = np.frombuffer(zlib.decompress(raw), np.uint8).reshape(h, 1 + w * c); out = np.zeros((h, w * c), np.int32)
    for y in range(h):
        how, row, up = raw[y, 0], raw[y, 1:].astype(np.int32), out[y - 1] if y else np.zeros(w * c, np.int32)
        if how == 0: out[y] = row
        elif how == 2: out[y] = (row + up) & 255
        else:
            now = out[y]
            for i in range(w * c):
                a, q, u = (now[i - c], up[i - c], up[i]) if i >= c else (0, 0, up[i])
                if how == 1: g = a
                elif how == 3: g = (a + u) // 2
                else: e = a + u - q; pa, pb, pc = abs(e - a), abs(e - u), abs(e - q); g = a if pa <= pb and pa <= pc else u if pb <= pc else q
                now[i] = (row[i] + g) & 255
    return out.reshape(h, w, c)


def seen(path):
    """Which of the hut's four colours a picture shows, by their hue: how light it is, is the lamp's."""
    px = picture(path)[..., :3].reshape(-1, 3) / 255.
    big, small = px.max(1), px.min(1); px = px[(big > .15) & (big - small > .45 * big)]; r, g, b = px.T
    of = {"red": (r > 2 * g) & (r > 2 * b), "blue": (b > 1.4 * r) & (b > 1.25 * g), "green": (g > 1.4 * r) & (g > 1.4 * b), "yellow": (r > 2 * b) & (g > 1.6 * b) & (g > .6 * r)}
    return [k for k, x in of.items() if x.sum() > 60]


def read(tool, d):
    names = sorted(f for f in os.listdir(d) if f.rsplit(".", 1)[-1] in ("glb", "gltf", "obj", "ply", "stl", "fbx"))
    want, tris, bad = [WIDE, DEEP, TALL], len(corners()[0]) // 3, 0
    def one_(name):
        with tempfile.TemporaryDirectory() as t:
            for f in os.listdir(d):
                if os.path.isfile(os.path.join(d, f)): open(os.path.join(t, f), "wb").write(open(os.path.join(d, f), "rb").read())
            def run(*a):
                r = subprocess.run([tool, "--local", "--root", t, *a], capture_output=True, text=True)
                try: return json.loads(r.stdout)
                except ValueError: return {"ok": False, "error": (r.stdout + r.stderr)[-300:]}
            wrong, bare = [], name.rsplit(".", 1)[0].endswith("_bare")
            def size(at, how):
                if max(abs(a - b) for a, b in zip(at, want)) > .02: wrong.append("%s: %s m, not %s" % (how, [round(float(x), 3) for x in at], want))
            def look(how, *a):
                v = run("view", *a)
                if not v.get("ok"): wrong.append("%s: %s" % (how, v.get("error"))); return
                gone = [] if bare else [c for c in ("red", "blue", "green", "yellow") if c not in seen(os.path.join(t, v["path"]))]
                if gone: wrong.append("%s: no %s in its picture" % (how, " and no ".join(gone)))
            c = run("check", name)
            if not c.get("ok"): return name, ["check: " + str(c.get("error"))]
            # Of an .fbx it answers as rig does, for its bones.
            many = c["tris"] if "tris" in c else int(c["is"].split(" tris")[0].replace(",", ""))
            if many != tris: wrong.append("check: %d tris, not %d" % (many, tris))
            look("view", name, "overlay=lit", "from=front")
            g = run("rig", name)
            if g.get("ok"): size(np.subtract(g["max"], g["min"]), "rig")
            else: wrong.append("rig: " + str(g.get("error")))
            v = run("convert", name, "again.glb")
            if v.get("ok"): size(np.subtract(v["max"], v["min"]), "convert"); look("convert", "again.glb", "overlay=lit", "from=front")
            else: wrong.append("convert: " + str(v.get("error")))
            a = run("adopt", name, "recipe=taken.star", "name=SM_Taken")
            if a.get("ok"): size(a["size_m"], "adopt"); look("adopt", "taken.star", "SM_Taken", "overlay=lit", "from=front")
            else: wrong.append("adopt: " + str(a.get("error")))
            return name, wrong
    with ThreadPoolExecutor(3) as pool:
        for name, wrong in pool.map(one_, names):
            print("%-24s %s" % (name, "right" if not wrong else "\n    " + "\n    ".join(wrong))); bad += bool(wrong)
    print("foreign: %d files, %d not taken for the hut" % (len(names), bad))
    return bad


def again(tool, ours, theirs):
    def told(at):
        p = subprocess.run([tool, "--local", "--root", os.path.dirname(at), "rig", os.path.basename(at)], capture_output=True, text=True)
        return next((json.loads(l) for l in reversed(p.stdout.splitlines()) if l.startswith("{")), {"error": p.stderr[-200:]})
    def one_(f):
        a, b, wrong = told(os.path.join(ours, f.rsplit(".", 1)[0] + ".glb")), told(os.path.join(theirs, f)), []
        if not (a.get("ok") and b.get("ok")): return f, [str(b.get("error") or a.get("error"))]
        for k in ("tris", "bones"):
            if a[k] != b[k]: wrong.append("%s: %s, not %s" % (k, b[k], a[k]))
        for k in ("clips", "face_shapes", "materials"):
            if len(a.get(k, [])) != len(b.get(k, [])): wrong.append("%d %s, not %d" % (len(b.get(k, [])), k, len(a.get(k, []))))
        if max(abs(x - y) for k in ("min", "max") for x, y in zip(a[k], b[k])) > .003: wrong.append("it is %s to %s, not %s to %s" % (b["min"], b["max"], a["min"], a["max"]))
        return f, wrong
    names, bad = sorted(f for f in os.listdir(theirs) if f.rsplit(".", 1)[-1] in ("glb", "fbx")), 0
    with ThreadPoolExecutor(3) as pool:
        for f, wrong in pool.map(one_, names): print("%-24s %s" % (f, "; ".join(wrong) or "right")); bad += bool(wrong)
    print("foreign: %d files, %d not what they were" % (len(names), bad))
    return bad


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "write": write(sys.argv[2])
    elif len(sys.argv) == 4 and sys.argv[1] == "read": sys.exit(read(os.path.abspath(sys.argv[2]), sys.argv[3]) != 0)
    elif len(sys.argv) == 5 and sys.argv[1] == "again": sys.exit(again(*map(os.path.abspath, sys.argv[2:])) != 0)
    else: sys.exit(__doc__)
