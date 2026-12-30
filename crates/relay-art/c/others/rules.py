#!/usr/bin/env python3
"""rules.py <folder or .glb ..> [--windows] [--quiet]: every .glb read by itself (numpy alone, nothing of the tool's) and held against what glTF 2.0 says and what the readers of
others trip over: an empty word where they want an object (three.js stops), an extension that is not named, numbers past their end, skins of no weight, clips that go back in time.
--windows: also what Microsoft writes of models for its home and its 3D viewer (learn.microsoft.com, "Create 3D models for use in the home"): not a fault, a count of what would be
turned away there. Ends 1 where something is against glTF."""
import sys, os, re, json, struct, zlib, collections
sys.path.insert(0, os.path.join(os.path.dirname(os.path.realpath(__file__)), "../godot/outside"))
import numpy as np, glb as G
SIZE = {5120: 1, 5121: 1, 5122: 2, 5123: 2, 5125: 4, 5126: 4}
# Ratified or by several, and read by someone; what is not here nobody knows.
KNOWN = {"KHR_materials_" + x for x in "clearcoat sheen transmission volume ior specular emissive_strength diffuse_transmission iridescence anisotropy unlit dispersion variants".split()} | {
    "KHR_texture_transform", "KHR_texture_basisu", "KHR_mesh_quantization", "KHR_lights_punctual", "EXT_meshopt_compression", "KHR_meshopt_compression", "KHR_draco_mesh_compression", "EXT_texture_webp", "EXT_mesh_gpu_instancing", "MSFT_lod"}
QUANT = {"POSITION": (5120, 5121, 5122, 5123), "NORMAL": (5120, 5122), "TANGENT": (5120, 5122)}
WANT = {"POSITION": ("VEC3", (5126,)), "NORMAL": ("VEC3", (5126,)), "TANGENT": ("VEC4", (5126,)), "JOINTS": ("VEC4", (5121, 5123)), "WEIGHTS": ("VEC4", (5126, 5121, 5123)), "TEXCOORD": ("VEC2", (5126, 5121, 5123)), "COLOR": (("VEC3", "VEC4"), (5126, 5121, 5123))}


def picture(b):
    """How large, and whether what it says of itself is so. PNG: every part's sum, and that it holds all its rows."""
    if b[:8] == b"\x89PNG\r\n\x1a\n":
        at, data, end = 8, b"", False
        while at + 12 <= len(b):
            n, = struct.unpack_from(">I", b, at); t = b[at + 4:at + 8]; d = b[at + 8:at + 8 + n]
            if struct.unpack_from(">I", b, at + 8 + n)[0] != zlib.crc32(t + d): return None, "a part of the PNG has a wrong sum"
            if t == b"IHDR": w, h, bits, kind = struct.unpack_from(">IIBB", d)
            if t == b"IDAT": data += d
            end |= t == b"IEND"; at += 12 + n
        each = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[kind] * bits
        if not end or len(zlib.decompress(data)) != h * (1 + (w * each + 7) // 8): return None, "the PNG does not hold all its rows"
        return (w, h, bits, kind), None
    if b[:2] == b"\xff\xd8": return (0, 0, 8, 2), None
    if b[:12] == b"\xabKTX 20\xbb\r\n\x1a\n": w, h = struct.unpack_from("<II", b, 20); return (w, h, 8, 2), None
    return None, "a picture of no kind glTF has"


def nulls(x, at=""):
    if x is None: yield at
    elif isinstance(x, dict):
        for k, v in x.items(): yield from nulls(v, f"{at}.{re.sub('[0-9]+', '#', k)}")
    elif isinstance(x, list):
        for v in x: yield from nulls(v, at + "[]")


def check(path):
    bad = collections.Counter(); note = collections.Counter(); b = open(path, "rb").read()
    if b[:4] != b"glTF" or struct.unpack_from("<II", b, 4) != (2, len(b)): bad["its head does not say how long it is"] += 1
    if len(b) % 4: bad["not of whole fours"] += 1
    g = G.Glb(path); j = g.j
    def out(f, *a):
        try: return f(*a)
        except Exception as e: bad[f"cannot be read: {type(e).__name__} {str(e)[:60]}"] += 1
    used = set(j.get("extensionsUsed", [])); seen = set()
    def ext(x):
        if isinstance(x, dict):
            for k, v in x.items():
                if k == "extensions": seen.update(v)
                if k != "extras": ext(v)
        elif isinstance(x, list): [ext(v) for v in x]
    ext(j)
    for x in seen - used: bad[f"{x} is not in extensionsUsed"] += 1
    for x in used - seen: note[f"{x} is named and not used"] += x != "KHR_mesh_quantization"
    for x in used - KNOWN: bad[f"nobody knows {x}"] += 1
    if not set(j.get("extensionsRequired", [])) <= used: bad["extensionsRequired has more than extensionsUsed"] += 1
    plain = {k: v for k, v in j.items() if k != "extras"}
    for x in nulls(json.loads(json.dumps(plain), object_hook=lambda o: {k: v for k, v in o.items() if k != "extras"})): bad[f"null at {x}"] += 1
    packed = any("meshopt" in x for x in used)
    if packed: return bad, note, g
    accs = j.get("accessors", []); views = j.get("bufferViews", []); vals = {}
    for i, v in enumerate(views):
        if v.get("byteOffset", 0) + v["byteLength"] > j["buffers"][0]["byteLength"]: bad["a view past the end"] += 1
        s = v.get("byteStride")
        if s is not None and (s % 4 or not 4 <= s <= 252): bad["a stride that may not be"] += 1
    for i, a in enumerate(accs):
        w = SIZE[a["componentType"]]; n = G.NC[a["type"]]
        if "bufferView" in a:
            v = views[a["bufferView"]]; o = a.get("byteOffset", 0); s = v.get("byteStride", n * w)
            if (v.get("byteOffset", 0) + o) % w: bad["numbers that do not begin at their own width"] += 1
            if o + s * (a["count"] - 1) + n * w > v["byteLength"]: bad["numbers past their view"] += 1; continue
        elif "sparse" not in a: bad["numbers that are nowhere"] += 0
        x = out(g.acc, i); vals[i] = x
        if x is None: continue
        if a["count"] < 1: bad["an accessor of none"] += 1; continue
        if a["componentType"] == 5126 and not np.isfinite(x).all(): bad["numbers that are none"] += 1
        for k, f in (("min", np.min), ("max", np.max)):
            if k in a and not np.allclose(np.array(a[k], np.float32), f(x, 0).astype(np.float32), rtol=0, atol=0): bad[f"its {k} is not its {k}"] += 1
    for m in j.get("meshes", []):
        hull = m.get("name", "").startswith("UCX_")
        for p in m["primitives"]:
            at = p["attributes"]; many = {accs[i]["count"] for i in at.values()}
            if len(many) != 1: bad["lists of unlike length in one surface"] += 1; continue
            many, = many
            if "min" not in accs[at["POSITION"]] or "max" not in accs[at["POSITION"]]: bad["POSITION without its ends"] += 1
            for k, i in at.items():
                a = accs[i]; base = k.split("_")[0] if not k.startswith("_") else k
                if k.startswith("_"): note[f"{k}, of our own"] += 1; continue
                if base not in WANT: bad[f"{k}: no such attribute"] += 1; continue
                t, c = WANT[base]
                if "KHR_mesh_quantization" in used: c = c + QUANT.get(base, (5120, 5122))
                if a["type"] not in (t if isinstance(t, tuple) else (t,)) or a["componentType"] not in c: bad[f"{k} is {a['type']} of {a['componentType']}"] += 1
                if a["componentType"] != 5126 and base not in ("JOINTS",) and not a.get("normalized") and base in ("COLOR", "WEIGHTS"): bad[f"{k} is not normalized"] += 1
            for k in at:
                base, _, no = k.partition("_")
                if no.isdigit() and int(no) and f"{base}_{int(no) - 1}" not in at: bad[f"{k} without the one before"] += 1
            idx = vals.get(p.get("indices")); mode = p.get("mode", 4)
            if mode != 4: note["no triangles"] += 1
            if idx is not None:
                if accs[p["indices"]]["componentType"] not in (5121, 5123, 5125): bad["indices of a wrong kind"] += 1
                if idx.max() >= many: bad["indices past the points"] += 1; continue
                if idx.max() == {5121: 255, 5123: 65535, 5125: 2**32 - 1}[accs[p["indices"]]["componentType"]]: bad["an index that means a new strip"] += 1
                if mode == 4 and len(idx) % 3: bad["a number of corners no three go into"] += 1
            us = np.unique(idx) if idx is not None else np.arange(many)
            n = vals.get(at.get("NORMAL"))
            if n is not None:
                l = np.linalg.norm(n[us], axis=1)
                if (abs(l - 1) > (5e-3 if accs[at["NORMAL"]]["componentType"] == 5126 else .02)).any(): bad["normals not of length 1"] += 1
            elif not hull: note["no normals"] += 1
            t = vals.get(at.get("TANGENT"))
            if t is not None:
                if (abs(np.linalg.norm(t[us, :3], axis=1) - 1) > .02).any(): bad["tangents not of length 1"] += 1
                if (abs(abs(t[us, 3]) - 1) > 1e-3).any(): bad["a tangent whose hand is neither 1 nor -1"] += 1
            sets = [k for k in at if k.startswith("WEIGHTS_")]
            if sets:
                s = sum(vals[at[k]][us].sum(1) for k in sets)
                if (abs(s - 1) > 2e-3 * len(sets) * 2).any(): bad["weights that are not 1 together"] += 1
                if any((vals[at[k]] < 0).any() for k in sets): bad["weights under 0"] += 1
                js = [np.where(vals[at[k]] == 0, 0, 1) * 0 + vals[at["JOINTS" + k[7:]]] for k in sets]; ws = [vals[at[k]] for k in sets]
                if any(((q == 0) & (x != 0)).any() for x, q in zip(js, ws)): note["a bone named with no weight"] += 1
            if len(sets) > 1: note["more than 4 bones a point (JOINTS_1): Windows, assimp before 5.1 and many viewers read the first four"] += 1
            for q in p.get("targets", []):
                for k, i in q.items():
                    if accs[i]["count"] != many: bad["a shape of another length"] += 1
                    if k == "POSITION" and "min" not in accs[i]: bad["a shape without its ends"] += 1
            tg = {len(q.get("targets", [])) for q in m["primitives"]}
            if len(tg) > 1: bad["surfaces of one mesh with unlike shapes"] += 1
            if "material" in p:
                mt = j["materials"][p["material"]]
                for k, path_ in tex_of(mt):
                    c = k.get("extensions", {}).get("KHR_texture_transform", {}).get("texCoord", k.get("texCoord", 0))
                    if f"TEXCOORD_{c}" not in at: bad[f"{path_} wants TEXCOORD_{c}, which is not there"] += 1
                bare = set(mt) <= {"name", "extras", "doubleSided"}
                if "COLOR_0" in at and not hull: note["colours of the points in light" + (", on a material of a name alone" if bare else "")] += 1
                elif bare and not hull: note["a material of a name alone (white elsewhere)"] += 1
            elif not hull: note["no material"] += 1
    for m in j.get("materials", []):
        for q, path_ in tex_of(m):
            if q.get("index", 1 << 30) >= len(j.get("textures", [])): bad[f"{path_} names no texture"] += 1
        a = m.get("alphaMode", "OPAQUE")
        if a not in ("OPAQUE", "MASK", "BLEND"): bad["an alphaMode there is not"] += 1
        if "alphaCutoff" in m and a != "MASK": bad["alphaCutoff without MASK"] += 1
        for k, lo, hi in (("metallicFactor", 0, 1), ("roughnessFactor", 0, 1)):
            x = m.get("pbrMetallicRoughness", {}).get(k)
            if x is not None and not lo <= x <= hi: bad[f"{k} {x}"] += 1
        if any(not 0 <= x <= 1 for x in m.get("emissiveFactor", [])): bad["emissiveFactor past 1"] += 1
    for t in j.get("textures", []):
        s = t.get("source", t.get("extensions", {}).get("KHR_texture_basisu", {}).get("source"))
        if s is None or s >= len(j.get("images", [])): bad["a texture of no picture"] += 1
        if t.get("sampler", 0) >= max(1, len(j.get("samplers", []))): bad["a sampler that is not there"] += 1
    g.sizes = []
    for i in j.get("images", []):
        if "uri" in i: bad["a picture in another file"] += 1; continue
        v = views[i["bufferView"]]; said = i.get("mimeType"); s, why = out(picture, g.b[v.get("byteOffset", 0):v.get("byteOffset", 0) + v["byteLength"]]) or (None, None)
        if why: bad[why] += 1
        elif s:
            g.sizes.append(s)
            if s[2] == 16: note["a picture of 16 bits"] += 1
            if s[0] and (s[0] & (s[0] - 1) or s[1] & (s[1] - 1)): note["a picture whose sides are no powers of two"] += 1
    nodes = j.get("nodes", []); up = collections.Counter(c for n in nodes for c in n.get("children", []))
    if any(x > 1 for x in up.values()): bad["a node under two"] += 1
    names = collections.Counter(n.get("name") for n in nodes)
    if any(x > 1 for x in names.values()): note["two nodes of one name"] += 1
    for n in nodes:
        if "rotation" in n and abs(np.linalg.norm(n["rotation"]) - 1) > 1e-4: bad["a turn not of length 1"] += 1
        if "matrix" in n and set(n) & {"translation", "rotation", "scale"}: bad["matrix and more"] += 1
        if any(x < 0 for x in n.get("scale", [])): note["a node turned inside out"] += 1
    for s in j.get("scenes", []):
        if any(up[n] for n in s["nodes"]): bad["a scene's root that is under another"] += 1
    for s in j.get("skins", []):
        m = vals.get(s.get("inverseBindMatrices"))
        if m is None: note["a skin without its rest"] += 1; continue
        if len(m) < len(s["joints"]): bad["a skin of fewer places than bones"] += 1
        if abs(m.reshape(-1, 4, 4)[:, :, 3] - [0, 0, 0, 1]).max() > 1e-6: bad["a rest whose last row is not 0 0 0 1"] += 1
        if len(set(s["joints"])) != len(s["joints"]): bad["a bone twice in a skin"] += 1
        most = max([int(vals[p["attributes"][k]].max()) for n in nodes if n.get("skin") is not None and j["skins"][n["skin"]] is s for p in j["meshes"][n["mesh"]]["primitives"] for k in p["attributes"] if k.startswith("JOINTS")] or [0])
        if most >= len(s["joints"]): bad["a point on a bone that is not there"] += 1
    for a in j.get("animations", []):
        if not a["channels"]: bad["a clip of nothing"] += 1
        on = [(c["target"].get("node"), c["target"]["path"]) for c in a["channels"]]
        if len(set(on)) != len(on): bad["a clip that moves one thing twice"] += 1
        for c in a["channels"]:
            s = a["samplers"][c["sampler"]]; t = vals[s["input"]][:, 0]; o = accs[s["output"]]["count"]; way = s.get("interpolation", "LINEAR"); k = 3 if way == "CUBICSPLINE" else 1
            if "min" not in accs[s["input"]] or "max" not in accs[s["input"]]: bad["times without their ends"] += 1
            if t[0] < 0 or (np.diff(t) <= 0).any(): bad["times that do not go on"] += 1
            e = 1
            if c["target"]["path"] == "weights": e = len(j["meshes"][nodes[c["target"]["node"]]["mesh"]]["primitives"][0].get("targets", []))
            if o != len(t) * k * e: bad["a clip with more or fewer places than times"] += 1
            if c["target"]["path"] == "rotation" and way != "CUBICSPLINE" and (abs(np.linalg.norm(vals[s["output"]], axis=1) - 1) > 1e-3).any(): bad["a clip's turns not of length 1"] += 1
    return bad, note, g


def tex_of(x, at=""):
    if not isinstance(x, dict): return
    for k, v in x.items():
        if k == "extras": continue
        if k.endswith("Texture") and isinstance(v, dict): yield v, at + k
        elif isinstance(v, dict): yield from tex_of(v, at)


def windows(g):
    j = g.j; w = []; n = lambda m: sum(j["accessors"][p["indices"]]["count"] // 3 for p in m["primitives"] if "indices" in p); shown = [x for x in j.get("nodes", []) if "mesh" in x and not x.get("name", "").startswith("UCX_")]
    lods = [x["extensions"]["MSFT_lod"] for x in j.get("nodes", []) if "MSFT_lod" in x.get("extensions", {})]
    t = max([n(j["meshes"][x["mesh"]]) for x in shown] or [0])
    if t > 10000: w.append("more than 10000 triangles")
    if len(j.get("nodes", [])) > 64: w.append("more than 64 nodes")
    if max([len(j["meshes"][x["mesh"]]["primitives"]) for x in shown] or [0]) > 32: w.append("more than 32 surfaces")
    if lods and any(len(l["ids"]) != 2 for l in lods): w.append("MSFT_lod, and not of 3 levels")
    if any(s[0] % 4 or s[1] % 4 for s in g.sizes): w.append("a picture's side is no multiple of 4")
    if any(max(s[:2]) > 4096 for s in g.sizes): w.append("a picture over 4096")
    if not all("scene" in j for _ in [0]): w.append("no scene named")
    if "KHR_texture_basisu" in j.get("extensionsUsed", []) or any("meshopt" in x for x in j.get("extensionsRequired", [])): w.append("packed as it does not read")
    v = sum(j["accessors"][p["attributes"]["POSITION"]]["count"] * len(p.get("targets", [])) for m in j.get("meshes", []) for p in m["primitives"])
    if v > 8192: w.append("more than 8192 points in shapes")
    if any(j["accessors"][s["input"]]["max"][0] > 1200 or j["accessors"][s["input"]]["count"] > 36000 for a in j.get("animations", []) for s in a["samplers"]): w.append("a clip over 20 minutes")
    if any(m.get("doubleSided") for m in j.get("materials", [])): w.append("a material seen from both sides")
    return w


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]; files = []
    for a in args: files += [a] if os.path.isfile(a) else sorted(os.path.join(d, f) for d, _, fs in os.walk(a) for f in fs if f.endswith(".glb"))
    top = os.path.commonpath([os.path.abspath(f) for f in files]) if files else "."; by = {"BAD": collections.defaultdict(list), "note": collections.defaultdict(list), "windows": collections.defaultdict(list)}
    if len(files) == 1: top = os.path.dirname(top)
    for f in files:
        r = os.path.relpath(os.path.abspath(f), top)
        try: bad, note, g = check(f)
        except Exception as e: by["BAD"][f"cannot be read at all: {type(e).__name__} {e}"[:120]].append((r, 1)); continue
        for k, c in bad.items(): c and by["BAD"][k].append((r, c))
        for k, c in note.items(): c and by["note"][k].append((r, c))
        if "--windows" in sys.argv:
            g.sizes = getattr(g, "sizes", [])
            for k in windows(g): by["windows"][k].append((r, 1))
    for kind, all_ in by.items():
        if kind != "BAD" and "--quiet" in sys.argv: continue
        for k, l in sorted(all_.items(), key=lambda x: -len(x[1])): print(f"{kind} {sum(c for _, c in l):5} in {len(l):4} files: {k}   e.g. {l[0][0]}")
    n = sum(c for l in by["BAD"].values() for _, c in l); print(f"rules: {len(files)} files, {n} against glTF"); sys.exit(n > 0)


if __name__ == "__main__": main()
