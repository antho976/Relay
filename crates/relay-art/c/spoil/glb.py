"""A .glb as arrays, changed and written again: what spoil.py does its harm with. numpy and Pillow, no more.

Each `Prim` is what one node shows of one stuff, where it stands (glTF's own metres, Y up). What is not touched is written as it was."""
import base64, copy, io, json, os, struct
import numpy as np
from PIL import Image

KIND = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
EACH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def node_matrix(n):
    if "matrix" in n: return np.array(n["matrix"], float).reshape(4, 4).T
    x, y, z, w = n.get("rotation", [0, 0, 0, 1])
    s = n.get("scale", [1, 1, 1])
    m = np.eye(4)
    m[:3, :3] = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                          [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]) * s
    m[:3, 3] = n.get("translation", [0, 0, 0])
    return m


class Prim:
    """at, way, uv: of each point; tris; mat; bones, by: of a skinned one."""
    def __init__(s, **k): s.__dict__.update(k); s.dirty = False


class Glb:
    def __init__(s, path):
        b = open(path, "rb").read()
        n = struct.unpack("<I", b[12:16])[0]
        s.doc = json.loads(b[20:20 + n])
        s.bin = bytearray(b[28 + n:28 + n + struct.unpack("<I", b[20 + n:24 + n])[0]]) if len(b) > 28 + n else bytearray()
        s.dir = os.path.dirname(path)
        s.name = os.path.splitext(os.path.basename(path))[0]
        for i in s.doc.get("images", []):                      # pictures beside it come in
            u = i.get("uri")
            if not u: continue
            data = base64.b64decode(u.split(",", 1)[1]) if u.startswith("data:") else open(os.path.join(s.dir, u), "rb").read()
            i.pop("uri")
            i["bufferView"] = s.view(data)
            i["mimeType"] = "image/png" if data[:4] == b"\x89PNG" else "image/jpeg"
        s.world = {}
        def walk(i, m):
            m = m @ node_matrix(s.doc["nodes"][i])
            s.world[i] = m
            for c in s.doc["nodes"][i].get("children", []): walk(c, m)
        for i in s.doc["scenes"][s.doc.get("scene", 0)]["nodes"]: walk(i, np.eye(4))
        s.prims = []
        for i, m in s.world.items():
            nd = s.doc["nodes"][i]
            if "mesh" not in nd or str(nd.get("name", "")).startswith("UCX_"): continue
            for p in s.doc["meshes"][nd["mesh"]]["primitives"]:
                if p.get("mode", 4) != 4: continue
                a = p["attributes"]
                at = s.numbers(a["POSITION"]).astype(float)
                skin = nd.get("skin")
                w = s.posed(skin) if skin is not None else m
                tris = s.numbers(p["indices"]).reshape(-1, 3).astype(np.int64) if "indices" in p else np.arange(len(at)).reshape(-1, 3)
                q = Prim(node=i, src=p, mat=p.get("material"), m=w, at=at @ w[:3, :3].T + w[:3, 3], tris=tris, skin=skin, name=nd.get("name") or s.doc["meshes"][nd["mesh"]].get("name") or "")
                turn = np.linalg.inv(w[:3, :3]).T
                q.way = s.unit(s.numbers(a["NORMAL"]).astype(float) @ turn.T) if "NORMAL" in a else None
                t = s.uv_set(p.get("material"))
                q.uvset = t
                q.uv = s.numbers(a[f"TEXCOORD_{t}"]).astype(float) if f"TEXCOORD_{t}" in a else None
                q.bones = s.numbers(a["JOINTS_0"]).astype(int) if skin is not None else None
                q.by = s.numbers(a["WEIGHTS_0"]).astype(float) if skin is not None else None
                s.prims.append(q)

    def posed(s, skin):
        """Where a skin stands at rest: what its first bone does to it, which at rest is what all of them do."""
        k = s.doc["skins"][skin]
        if "inverseBindMatrices" not in k: return s.world[k["joints"][0]]
        return s.world[k["joints"][0]] @ s.numbers(k["inverseBindMatrices"])[0].astype(float).reshape(4, 4).T

    # ---- numbers
    @staticmethod
    def unit(v): return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-20)
    def numbers(s, i):
        a = s.doc["accessors"][i]
        k, each = KIND[a["componentType"]], EACH[a["type"]]
        if "bufferView" in a:
            v = s.doc["bufferViews"][a["bufferView"]]
            off, step, wide = v.get("byteOffset", 0) + a.get("byteOffset", 0), v.get("byteStride", 0), np.dtype(k).itemsize * each
            if step and step != wide:
                raw = np.frombuffer(s.bin, np.uint8, (a["count"] - 1) * step + wide, off)
                o = np.lib.stride_tricks.as_strided(raw, (a["count"], wide), (step, 1)).copy().view(k).reshape(-1, each)
            else: o = np.frombuffer(s.bin, k, a["count"] * each, off).reshape(-1, each)
        else: o = np.zeros((a["count"], each), k)
        o = o.copy()
        if a.get("normalized") and k != np.float32: o = np.maximum(o / np.iinfo(k).max, -1).astype(np.float32)
        return o[:, 0] if each == 1 else o
    def view(s, data):
        while len(s.bin) % 4: s.bin.append(0)
        s.doc.setdefault("bufferViews", []).append({"buffer": 0, "byteOffset": len(s.bin), "byteLength": len(data)})
        s.bin += data
        return len(s.doc["bufferViews"]) - 1
    def put(s, x, kind=None):
        x = np.asarray(x)
        x = x.astype(kind or np.float32)
        t = "SCALAR" if x.ndim == 1 else {2: "VEC2", 3: "VEC3", 4: "VEC4", 16: "MAT4"}[x.shape[1]]
        a = {"bufferView": s.view(x.tobytes()), "componentType": {v: k for k, v in KIND.items()}[x.dtype.type], "count": len(x), "type": t}
        if t == "VEC3": a["min"], a["max"] = x.min(0).tolist(), x.max(0).tolist()
        s.doc["accessors"].append(a)
        return len(s.doc["accessors"]) - 1

    # ---- stuffs and pictures
    def slots(s, mat):
        """Of a stuff: {what: the object that names its picture}."""
        if mat is None: return {}
        m = s.doc["materials"][mat]
        b = m.get("pbrMetallicRoughness", {})
        l = {"color": b.get("baseColorTexture"), "rough": b.get("metallicRoughnessTexture"), "normal": m.get("normalTexture"), "dark": m.get("occlusionTexture"), "glow": m.get("emissiveTexture")}
        return {k: v for k, v in l.items() if v}
    def uv_set(s, mat):
        for t in s.slots(mat).values(): return t.get("extensions", {}).get("KHR_texture_transform", {}).get("texCoord", t.get("texCoord", 0))
        return 0
    def image_of(s, slot): return s.doc["textures"][slot["index"]].get("source")
    def picture(s, mat, what):
        l = s.slots(mat)
        if what not in l: return None
        i = s.image_of(l[what])
        v = s.doc["bufferViews"][s.doc["images"][i]["bufferView"]]
        return np.asarray(Image.open(io.BytesIO(bytes(s.bin[v.get("byteOffset", 0):v.get("byteOffset", 0) + v["byteLength"]]))).convert("RGBA" if what == "color" else "RGB")).copy()
    def new_picture(s, px):
        b = io.BytesIO()
        Image.fromarray(np.clip(px, 0, 255).astype(np.uint8)).save(b, "PNG", compress_level=1)
        s.doc.setdefault("images", []).append({"bufferView": s.view(b.getvalue()), "mimeType": "image/png"})
        s.doc.setdefault("textures", []).append({"source": len(s.doc["images"]) - 1})
        return len(s.doc["textures"]) - 1
    def set_picture(s, mat, what, px):
        i = s.new_picture(px)
        s.slots(mat)[what]["index"] = i
    def lay(s, mat, uv):
        """UVs as the colour picture has them, with what the file lays between."""
        t = next(iter(s.slots(mat).values()), None)
        x = (t or {}).get("extensions", {}).get("KHR_texture_transform", {})
        a, (sx, sy), (ox, oy) = x.get("rotation", 0), x.get("scale", [1, 1]), x.get("offset", [0, 0])
        c, n = np.cos(a), np.sin(a)
        u = uv * [sx, sy]
        return np.stack([c * u[:, 0] + n * u[:, 1] + ox, -n * u[:, 0] + c * u[:, 1] + oy], 1)

    # ---- written again
    def own_mesh(s, q):
        """Its node gets a mesh of its own, so that no other copy changes with it."""
        nd = s.doc["nodes"][q.node]
        if getattr(s, "_own", None) is None: s._own = {}
        if q.node not in s._own:
            old = s.doc["meshes"][nd["mesh"]]
            new = copy.deepcopy(old)
            s.doc["meshes"].append(new)
            for r in s.prims:
                if r.node == q.node: r.src = new["primitives"][next(k for k, p in enumerate(old["primitives"]) if p is r.src)]
            nd["mesh"] = len(s.doc["meshes"]) - 1
            s._own[q.node] = True
    def add(s, name, at, way, uv, tris, mat, node=True):
        """A new thing beside the others."""
        a = {"POSITION": s.put(at), "NORMAL": s.put(way)}
        if uv is not None: a["TEXCOORD_0"] = s.put(uv)
        p = {"attributes": a, "indices": s.put(np.asarray(tris).ravel(), np.uint32)}
        if mat is not None: p["material"] = mat
        s.doc["meshes"].append({"name": name, "primitives": [p]})
        s.doc["nodes"].append({"name": name, "mesh": len(s.doc["meshes"]) - 1})
        if node: s.doc["scenes"][s.doc.get("scene", 0)]["nodes"].append(len(s.doc["nodes"]) - 1)
        return len(s.doc["nodes"]) - 1
    def write(s, path):
        for q in s.prims:
            if not q.dirty: continue
            s.own_mesh(q)
            back = np.linalg.inv(q.m)
            a = {k: v for k, v in q.src["attributes"].items() if k not in ("POSITION", "NORMAL", "TANGENT", f"TEXCOORD_{q.uvset}", "JOINTS_0", "WEIGHTS_0")}
            if len(q.at) != s.doc["accessors"][q.src["attributes"]["POSITION"]]["count"]:
                src = q.src_of                                  # each new point is a copy of one there was
                a = {k: s.put(s.numbers(v)[src]) for k, v in a.items()}
                q.src.pop("targets", None)
            a["POSITION"] = s.put(q.at @ back[:3, :3].T + back[:3, 3])
            if q.way is not None: a["NORMAL"] = s.put(s.unit(q.way @ q.m[:3, :3]))
            if q.uv is not None: a[f"TEXCOORD_{q.uvset}"] = s.put(q.uv)
            if q.bones is not None: a["JOINTS_0"], a["WEIGHTS_0"] = s.put(q.bones, np.uint16), s.put(q.by)
            if "TANGENT" in q.src["attributes"] and getattr(q, "tan", True) and not getattr(q, "new_way", False) and "TANGENT" not in a:
                t = s.numbers(q.src["attributes"]["TANGENT"])
                a["TANGENT"] = s.put(t if len(t) == len(q.at) else t[q.src_of])
            q.src["attributes"] = a
            q.src["indices"] = s.put(q.tris.ravel(), np.uint32)
            if q.mat is None: q.src.pop("material", None)
            else: q.src["material"] = q.mat
        while len(s.bin) % 4: s.bin.append(0)
        s.doc["buffers"] = [{"byteLength": len(s.bin)}]
        j = json.dumps(s.doc, separators=(",", ":")).encode()
        j += b" " * (-len(j) % 4)
        with open(path, "wb") as f:
            f.write(struct.pack("<4sIIII", b"glTF", 2, 28 + len(j) + len(s.bin), len(j), 0x4E4F534A) + j + struct.pack("<II", len(s.bin), 0x004E4942))
            f.write(s.bin)

    # ---- its shape
    def split(s, q):
        """Every triangle with points of its own: what each corner has can then be changed alone."""
        i = q.tris.ravel()
        q.src_of = q.src_of[i] if hasattr(q, "src_of") else i
        for k in ("at", "way", "uv", "bones", "by"):
            if getattr(q, k) is not None: setattr(q, k, getattr(q, k)[i])
        q.tris = np.arange(len(i)).reshape(-1, 3)
        q.dirty = True
    def keep(s, q, faces):
        q.tris = q.tris[faces]
        q.dirty = True
    def box(s):
        l = np.concatenate([q.at[q.tris.ravel()] for q in s.prims])
        return l.min(0), l.max(0)


def pieces_of(at, tris, tol):
    """Which loose piece each triangle belongs to: those that share a place."""
    _, w = np.unique(np.round(at / tol).astype(np.int64), axis=0, return_inverse=True)
    w = w.ravel()
    t = w[tris]
    up = np.arange(w.max() + 1)
    while True:
        lo = up[t].min(1)
        new = up.copy()
        np.minimum.at(new, t.ravel(), np.repeat(lo, 3))
        new = new[new]
        if (new == up).all(): break
        up = new
    _, p = np.unique(up[t[:, 0]], return_inverse=True)
    return p.ravel(), t
def areas(at, tris): return np.linalg.norm(np.cross(at[tris[:, 1]] - at[tris[:, 0]], at[tris[:, 2]] - at[tris[:, 0]]), axis=1) / 2
def ways(at, tris): return Glb.unit(np.cross(at[tris[:, 1]] - at[tris[:, 0]], at[tris[:, 2]] - at[tris[:, 0]]))
