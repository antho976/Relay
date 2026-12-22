"""Closes a hand on a thing: finds the wrist and the finger bends at which the skin lies on the surface and not in it.

    in the editor:  hand_from_editor("/Game/.../SKM_Hands", "r", "hand_r.json")     a hand's skin, weights and bones (needs the GeometryScripting plugin)
                    thing_from_editor(["/Game/.../SM_Frame", ...], "thing.json")    the thing, as one or more meshes that fit together
    python3 grasp.py recipe.json                                                    solves every grip in the recipe, says how good it is, draws it from four sides

Needs numpy, scipy, torch (the processor is enough: about a minute a grip) and Pillow for the picture. All places are centimetres in the thing's own space, in Unreal's axes.
Bone names are those of the UE5 mannequin (hand_r, index_01_r ... thumb_03_r).

Recipe:
{"thing": "thing.json", "out": "grips", "grips": {
  "right": {"hand": "hand_r.json", "fingers": [1, 0, -0.1], "palm": [0, -1, 0],      where the fingers point and where the palm faces: rough is enough
            "web": [-6, 0, 3],                                                        where the skin between thumb and index goes
            "start": {"all": [35, 0, 45, 25], "index": [15, 0, 25, 15]},              degrees: first joint, sideways, second, third. START OPEN
            "touch": {"palm": 0.5, "middle3": 3, "middle2": 3, "thumb3": 3},          which pads should lie on the surface, and how much it matters
            "pins": [["web", [-6, 0, 3], 0.5], ["index3", [3, 0, 2], 3], ["middle2", [2, null, -1], 2]]},     null: free along that axis
  "left":  {"hand": "hand_l.json", "over": ["right"], ...},                           the right hand is now part of the thing
  "press": {"hand": "hand_r.json", "from": "right", "only": ["thumb"], "pins": [...]}  the same grip with one finger somewhere else
}}

Writes <out>.json: for each grip "thing_in_hand" (place and turn of the thing under the hand bone: what you type into the attachment or socket) and "bones"
(each finger bone's turn under its parent), and <out>.png. A grip that is good has "deepest" under about 0.3 cm and gaps near 0. Then LOOK at the picture: numbers are also
good when a finger lies on the wrong side of a handle."""
import json, sys

FING = ("index", "middle", "ring", "pinky")


# ------------------------------------------------------------ inside the editor

def _mesh(asset, skeletal):
    import unreal as u
    m = u.DynamicMesh(); o = u.GeometryScriptCopyMeshFromAssetOptions(); lod = u.GeometryScriptMeshReadLOD(); f = u.GeometryScript_AssetUtils
    (f.copy_mesh_from_skeletal_mesh if skeletal else f.copy_mesh_from_static_mesh)(asset, m, o, lod); q = u.GeometryScript_MeshQueries; m = u.GeometryScript_MeshRepair.compact_mesh(m) or m
    n, t = q.get_vertex_count(m), q.get_num_triangle_i_ds(m); v = [q.get_vertex_position(m, i) for i in range(n)]; v = [x[0] if isinstance(x, tuple) else x for x in v]; tri = [q.get_triangle_indices(m, i) for i in range(t)]; tri = [x[0] if isinstance(x, tuple) else x for x in tri]
    return m, [[round(p.x, 4), round(p.y, 4), round(p.z, 4)] for p in v], [[x.x, x.y, x.z] for x in tri if x.x >= 0]


def thing_from_editor(paths, out):
    import unreal as u
    v, f = [], []
    for p in paths: _, a, b = _mesh(u.load_asset(p), False); f += [[i + len(v) for i in t] for t in b]; v += a
    json.dump(dict(v=v, f=f), open(out, "w")); return f"{len(v)} points, {len(f)} triangles"


def hand_from_editor(path, side, out):
    import unreal as u
    mesh = u.load_asset(path); m, v, f = _mesh(mesh, True); hand = "hand_" + side
    B = u.GeometryScript_BoneWeights; _, info = B.get_all_bones_info(m); info = list(info); names = [str(b.get_editor_property("name")) for b in info]; parent = [b.get_editor_property("parent_index") for b in info]; world = [b.get_editor_property("world_transform") for b in info]
    mine = [names.index(hand)]; [mine.append(k) for k in range(len(names)) if parent[k] in mine and k not in mine]; at = {k: i for i, k in enumerate(mine)}; keep, W = {}, []
    for i in range(len(v)):
        r = B.get_vertex_bone_weights(m, i); ws = next(x for x in (r if isinstance(r, tuple) else (r,)) if isinstance(x, (list, u.Array))); ws = [(x.get_editor_property("bone_index"), x.get_editor_property("weight")) for x in ws]
        if sum(b for a, b in ws if a in at) > .98: keep[i] = len(keep); W.append([[at[a], round(b, 4)] for a, b in ws if a in at and b > .001])
    x = lambda t: dict(p=[t.translation.x, t.translation.y, t.translation.z], q=[t.rotation.x, t.rotation.y, t.rotation.z, t.rotation.w])
    json.dump(dict(side=side, v=[v[i] for i in keep], f=[[keep[a] for a in t] for t in f if all(a in keep for a in t)], w=W, bones=[dict(name=names[k], parent=at.get(parent[k], -1) if k != mine[0] else -1, **x(world[k])) for k in mine]), open(out, "w")); return f"{len(keep)} points, {len(mine)} bones"


# ------------------------------------------------------------ outside

try:
    import numpy as np, torch
    from scipy.spatial import cKDTree
    torch.set_num_threads(min(6, torch.get_num_threads()))
except ImportError: np = torch = None      # the editor's Python has none of them and only needs the part above


def T_(a): return torch.as_tensor(np.asarray(a), dtype=torch.float32)
def unit(v): return v / np.linalg.norm(v, axis=-1, keepdims=True).clip(1e-9)


def q2m(q):
    x, y, z, w = unit(np.array(q, float)); return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def m2q(m):
    from scipy.spatial.transform import Rotation
    return Rotation.from_matrix(m).as_quat()


def rvm(v):
    """Turn vector to matrix."""
    a = torch.sqrt((v * v).sum() + 1e-12); x, y, z = v / a; o = torch.zeros(()); K = torch.stack([o, -z, y, z, o, -x, -y, x, o]).reshape(3, 3); return torch.eye(3) + torch.sin(a) * K + (1 - torch.cos(a)) * (K @ K)


def frame(x, z): x = unit(np.array(x, float)); y = unit(np.cross(z, x)); return np.stack([x, y, np.cross(x, y)], -1)


def sample(v, f, gap=.1):
    """Points all over the surface, with the way each one faces."""
    a, b, c = v[f[:, 0]], v[f[:, 1]], v[f[:, 2]]; n = np.cross(b - a, c - a); area = np.linalg.norm(n, axis=1) / 2; k = np.maximum(1, (area / gap ** 2).astype(int)); i = np.repeat(np.arange(len(f)), k); r = np.random.default_rng(0).random((len(i), 2)); s = np.sqrt(r[:, :1]); r = r[:, 1:]
    return np.concatenate([a[i] * (1 - s) + b[i] * s * (1 - r) + c[i] * s * r, v[np.unique(f)]]), np.concatenate([unit(n)[i], np.full((len(np.unique(f)), 3), np.nan)])


class Field:
    """Distance to the thing on a grid: positive outside, negative inside, however many loose shells it is made of."""
    def __init__(self, v, f, step=.2, room=4.):
        self.lo = v.min(0) - room; self.n = np.ceil((v.max(0) + room - self.lo) / step).astype(int) + 1; self.step = step; self.q = self.lo + step * np.stack(np.meshgrid(*[np.arange(k) for k in self.n], indexing="ij"), -1).reshape(-1, 3); d = cKDTree(sample(v, f)[0]).query(self.q, workers=6)[0]
        # inside or not: how often the surface goes round the point. Only asked inside the box of the thing.
        inbox = np.flatnonzero(((self.q > v.min(0)) & (self.q < v.max(0))).all(1)); tri = T_(v[f]); w = []
        for c in np.array_split(inbox, max(1, len(inbox) * len(f) // 40_000_000)):
            a, b, e = [tri[None, :, k] - T_(self.q[c])[:, None] for k in range(3)]; la, lb, le = a.norm(dim=-1), b.norm(dim=-1), e.norm(dim=-1); w.append(torch.atan2((a * torch.linalg.cross(b, e)).sum(-1), la * lb * le + (a * b).sum(-1) * le + (b * e).sum(-1) * la + (e * a).sum(-1) * lb).sum(1) / (2 * np.pi))
        w = torch.cat(w).numpy(); d[inbox[np.abs(w) > .5]] *= -1; self.g = [self.grid(d)]
    def grid(self, d): return T_(d.reshape(self.n))[None, None]
    def add(self, v, n):
        """A hand that is there already becomes part of the thing."""
        d, k = cKDTree(v).query(self.q, k=4, workers=6); s = np.einsum("nka,nka->nk", self.q[:, None] - v[k], n[k]).mean(1); self.g.append(self.grid(np.where(s < 0, -d[:, 0], d[:, 0]))); return self
    def __call__(self, p):
        n = T_(self.n); u = (p - T_(self.lo)) / self.step / (n - 1) * 2 - 1; far = (torch.relu(u.abs() - 1) * (n - 1) / 2 * self.step).norm(dim=-1)
        return torch.stack([torch.nn.functional.grid_sample(g, u.flip(-1)[None, None, None], align_corners=True, padding_mode="border")[0, 0, 0, 0] for g in self.g]).min(0).values + far


class Hand:
    def __init__(self, path):
        d = json.load(open(path)); s = d["side"]; self.v0, self.f = np.array(d["v"]), np.array(d["f"]); self.names = [b["name"] for b in d["bones"]]; self.par = [b["parent"] for b in d["bones"]]; P = np.array([b["p"] for b in d["bones"]]); R = np.stack([q2m(b["q"]) for b in d["bones"]]); J = {n[:-2]: k for k, n in enumerate(self.names)}
        self.J = J; H, o = R[0], P[0]; self.v0 = (self.v0 - o) @ H; P = (P - o) @ H; R = np.einsum("ba,nbc->nac", H, R); W = np.zeros((len(self.v0), len(R)))      # all of it as the hand bone sees it
        for i, w in enumerate(d["w"]):
            for k, x in w: W[i, k] += x
        W /= W.sum(1, keepdims=True); n = np.zeros_like(self.v0); c = np.cross(self.v0[self.f[:, 1]] - self.v0[self.f[:, 0]], self.v0[self.f[:, 2]] - self.v0[self.f[:, 0]]); [np.add.at(n, self.f[:, k], c) for k in range(3)]; n = unit(n); mid = W @ P; n *= np.sign(((self.v0 - mid) * n).sum()); self.n0 = n
        p = lambda f, k: P[J[f"{f}_0{k}"]]; e = unit(np.mean([p(f, 1) for f in FING], 0)); N = unit(np.cross(p("index", 1), p("pinky", 1))); bend = sum((unit(p(f, 3) - p(f, 2)) - unit(p(f, 2) - p(f, 1))) @ N for f in FING); N = N * np.sign(bend); N = unit(N - e * (N @ e)); self.F = np.stack([e, unit(np.cross(N, e)), N], -1)      # ahead, aside, out of the palm
        self.P, self.R = P, R; ax = {}; self.pad = {}; top = W.argmax(1)
        for f in FING + ("thumb",):
            for k in (1, 2, 3):
                way = unit(p(f, k + 1) - p(f, k) if k < 3 else p(f, 3) - p(f, 2)); face = N if f != "thumb" else unit(p("middle", 2) - p("thumb", 3)); face = unit(face - way * (face @ way)); ax[f, k] = R[J[f"{f}_0{k}"]].T @ unit(np.cross(way, face)); a = np.flatnonzero([self.names[t].startswith(f"{f}_0{k}") for t in top]); self.pad[f"{f}{k}"] = a[n[a] @ face > .45]
                if k == 3: a = self.pad[f"{f}3"]; a = a[np.argsort((self.v0[a] - p(f, 3)) @ way)]; self.pad[f] = a[len(a) // 4:max(len(a) * 3 // 4, len(a) // 4 + 1)]      # "index": the middle of its last pad
        self.ax = {k: T_(a) for k, a in ax.items()}; self.side = {f: T_(R[J[f + "_01"]].T @ N) for f in FING}; palm = [k for k, x in enumerate(self.names) if x.startswith("hand_") or "meta" in x or "palm" in x]; self.pad["palm"] = np.flatnonzero(np.isin(top, palm) & (n @ N > .5)); m = .5 * (p("index", 1) + p("thumb", 2)); self.pad["web"] = np.argsort(np.linalg.norm(self.v0 - m, axis=1) + 2 * (n @ N))[:12]
        self.W, self.v, self.nb = T_(W), T_(self.v0), T_(n); self.lr = T_(np.stack([np.eye(3) if q < 0 else R[q].T @ R[k] for k, q in enumerate(self.par)])); self.lp = T_(np.stack([np.zeros(3) if q < 0 else R[q].T @ (P[k] - P[q]) for k, q in enumerate(self.par)])); rng = np.random.default_rng(1); self.some = np.unique(np.concatenate([rng.choice(len(self.v0), min(2200, len(self.v0)), replace=False), *self.pad.values()]))
    def local(self, a):
        """Angles (radians) to turns under the parent: 4 for each finger (first joint, sideways, second, third), then 3 for the root of the thumb and one for each of its others."""
        J, t = self.J, {}
        for q, f in enumerate(FING): t[J[f + "_01"]] = rvm(self.side[f] * a[4 * q + 1]) @ rvm(self.ax[f, 1] * a[4 * q]); t[J[f + "_02"]] = rvm(self.ax[f, 2] * a[4 * q + 2]); t[J[f + "_03"]] = rvm(self.ax[f, 3] * a[4 * q + 3])
        t[J["thumb_01"]] = rvm(a[16:19]); t[J["thumb_02"]] = rvm(self.ax["thumb", 2] * a[19]); t[J["thumb_03"]] = rvm(self.ax["thumb", 3] * a[20]); return [self.lr[k] @ t[k] if k in t else self.lr[k] for k in range(len(self.par))]
    def skin(self, a, ids=None):
        R, P = [], []
        for k, (p, l) in enumerate(zip(self.par, self.local(a))): R.append(l if p < 0 else R[p] @ l); P.append(self.lp[k] if p < 0 else P[p] + R[p] @ self.lp[k])
        R, P = torch.stack(R), torch.stack(P); M = R @ T_(self.R).transpose(1, 2); t = P - torch.einsum("jab,jb->ja", M, T_(self.P)); s = slice(None) if ids is None else ids; X = torch.einsum("nj,jab->nab", self.W[s], M); return torch.einsum("nab,nb->na", X, self.v[s]) + self.W[s] @ t, torch.einsum("nab,nb->na", X, self.nb[s]), P


LOW, HIGH = [-15, -10, 0, 0] * 4, [85, 10, 105, 70] * 4      # degrees
RADIUS = dict(index=(.95, .85, .75, .62), middle=(.97, .87, .77, .63), ring=(.92, .82, .72, .6), pinky=(.82, .72, .64, .52))      # how thick a grown man's fingers are at each joint


def solve(h, thing, how, steps=700, seed=None):
    if seed: H0, p0, a0 = T_(seed["H"]), T_(seed["p"]), T_(seed["a"])
    else:
        H0 = T_(frame(how["fingers"], how["palm"]) @ h.F.T); st = how.get("start", {}); a0 = torch.cat([T_(np.radians(st.get(f, st.get("all", (30, 0, 40, 25))))) for f in FING] + [T_(np.radians(st.get("thumb", (0, 0, 0, 10, 10))))]); key = "web" if "web" in how else "at"; p0 = T_(how[key]) - H0 @ h.skin(a0)[0][h.pad["web" if key == "web" else "palm"]].mean(0)
    a = a0.clone().requires_grad_(True); dr = torch.zeros(3, requires_grad=True); p = p0.clone().requires_grad_(True); opt = torch.optim.Adam([dict(params=[a], lr=.02), dict(params=[dr], lr=.012), dict(params=[p], lr=.05)]); slow = torch.optim.lr_scheduler.CosineAnnealingLR(opt, steps, 1e-4); lo, hi = T_(np.radians(LOW)), T_(np.radians(HIGH)); only = how.get("only"); move = torch.ones(21)
    if only: move[:] = 0; [move.__setitem__(slice(16, 21) if f == "thumb" else slice(4 * FING.index(f), 4 * FING.index(f) + 4), 1.) for f in only]
    touch = [(np.flatnonzero(np.isin(h.some, h.pad[k])), w) for k, w in how.get("touch", {}).items()]; free = torch.ones(21); free[16:19] = .6; J = [[h.J[f"{f}_0{k}"] for k in (1, 2, 3)] for f in FING]
    for it in range(steps):
        opt.zero_grad(); R = H0 @ rvm(dr); v, _, P = h.skin(a, h.some); d = thing(v @ R.T + p); deep = torch.relu(-(d + how.get("squash", .1)))
        # Going through the thing costs little at first and fifteen times as much at the end: a finger may pass a corner early and can't stay in it late.
        L = (1 + 14 * it / steps) * ((deep ** 2).sum() * .4 + 4 * deep.max() ** 2)
        for ids, w in touch: L = L + w * (d[ids].clamp(min=-.1).topk(min(len(ids), max(4, len(ids) // 5)), largest=False).values ** 2).mean()
        for what, at, w in how.get("pins", []): c = (h.skin(a, h.pad[what])[0] @ R.T + p).mean(0); L = L + w * sum((c[k] - x) ** 2 for k, x in enumerate(at) if x is not None)
        x = a[:16]; b = x.reshape(4, 4); L = L + 40 * (torch.relu(lo - x) ** 2 + torch.relu(x - hi) ** 2).sum() + how.get("keep", .1) * ((a - a0) ** 2 * free).sum() + how.get("stiff", 1.) * (dr ** 2).sum() + .25 * ((b[:, 3] - .6 * b[:, 2]) ** 2).sum() + 40 * (torch.relu(-.2 - a[19:21]) ** 2 + torch.relu(a[19:21] - 1.1) ** 2).sum() + 4 * torch.relu(a[16:19].norm() - .75) ** 2
        line = []
        for f, j in zip(FING, J): q = [P[k] for k in j]; q.append(q[2] + (q[2] - q[1]) / (q[2] - q[1]).norm() * 2); line.append((torch.cat([q[m] + (q[m + 1] - q[m]) * T_([0, .33, .66])[:, None] for m in range(3)] + [q[3][None]]), T_(np.interp(np.arange(10) / 3, range(4), RADIUS[f]))))
        for (A, ra), (B, rb) in zip(line, line[1:]): L = L + 3 * (torch.relu((ra[:, None] + rb[None]) * .93 - torch.cdist(A, B)) ** 2).sum()      # fingers don't go through each other
        L.backward()
        if only: a.grad *= move; dr.grad.zero_(); p.grad.zero_()
        opt.step(); slow.step()
    with torch.no_grad():
        R = H0 @ rvm(dr); v, n, _ = h.skin(a); v, n = v @ R.T + p, n @ R.T; d = thing(v); H = R.numpy().astype(float); p = p.numpy().astype(float); l = h.local(a)
        return dict(H=H, p=p, a=a.numpy(), v=v.numpy(), n=n.numpy(), say=dict(deepest=round(float(-d.min()), 2), gaps={k: round(float(d[h.pad[k]].min()), 2) for k in how.get("touch", {})}, pins_off={k: round(float(np.linalg.norm([c - x for c, x in zip(v[h.pad[k]].mean(0).tolist(), at) if x is not None])), 1) for k, at, _ in how.get("pins", [])}, bends=np.degrees(a.numpy()).round().astype(int).tolist()),
                    thing_in_hand=dict(location=(-H.T @ p).round(4).tolist(), quat=m2q(H.T).round(5).tolist()), bones={h.names[k]: m2q(l[k].numpy()).round(5).tolist() for k in range(1, len(l)) if h.names[k].split("_")[0] in FING + ("thumb",) and "meta" not in h.names[k]})


def picture(rows, out, size=420):
    """Each grip from four sides, as a cloud of points with light on it: rough, but a finger on the wrong side is plain to see."""
    from PIL import Image, ImageDraw
    S = Image.new("RGB", (4 * size, len(rows) * size), (28, 30, 34)); pen = ImageDraw.Draw(S)
    for y, (name, shells) in enumerate(rows):
        c = shells[-1][0].mean(0); wide = 24.
        for x, (way, say) in enumerate((((0, 1, .15), "from its right"), ((0, -1, .15), "from its left"), ((-1, -.2, .45), "from behind"), ((.6, .5, -.8), "from below"))):
            e = unit(np.array(way, float)); r = unit(np.cross(e, (0, 0, 1.))); u = np.cross(r, e); r = -r; z = np.full((size, size), -1e9); im = np.zeros((size, size, 3)) + (28, 30, 34)
            for v, f, n0, col in shells:
                p, n = sample(v, f, .045); ok = ~np.isnan(n[:, 0]); p, n = p[ok], n[ok]; q = p - c; i = ((.5 + q @ r / wide) * size).astype(int); j = ((.5 - q @ u / wide) * size).astype(int); t = q @ e; k = np.flatnonzero((i >= 0) & (j >= 0) & (i < size) & (j < size)); k = k[np.argsort(t[k])]; k = k[t[k] >= z[j[k], i[k]]]; z[j[k], i[k]] = t[k]; im[j[k], i[k]] = np.array(col) * (.25 + .75 * np.abs(n[k] @ unit(e + .5 * u + .3 * r)))[:, None]
            S.paste(Image.fromarray(im.clip(0, 255).astype(np.uint8)), (x * size, y * size)); pen.text((x * size + 8, y * size + 6), f"{name}, {say}", fill=(255, 220, 90))
    S.save(out)


def main(path):
    import os
    R = json.load(open(path)); here = os.path.dirname(os.path.abspath(path)); at = lambda p: os.path.join(here, p); t = json.load(open(at(R["thing"]))); tv, tf = np.array(t["v"], float), np.array(t["f"]); hands, done, rows = {}, {}, []; base = Field(tv, tf)
    for name, how in R["grips"].items():
        h = hands.setdefault(how["hand"], None) or Hand(at(how["hand"])); hands[how["hand"]] = h; thing = base; shells = [(tv, tf, None, (120, 125, 135))]
        if how.get("over"): thing = Field.__new__(Field); thing.__dict__ = {**base.__dict__, "g": list(base.g)}; [(thing.add(done[o]["v"], done[o]["n"]), shells.append((done[o]["v"], hands[R["grips"][o]["hand"]].f, None, (170, 110, 80)))) for o in how["over"]]
        done[name] = g = solve(h, thing, how, seed=done.get(how.get("from"))); s = g["say"]; print(f"{name}: deepest {s['deepest']} cm{'  TOO DEEP' if s['deepest'] > .35 else ''}, gaps {s['gaps']}, pins off by {s['pins_off']}" + ''.join(f"  {k} IS STUCK: pin its second joint too, or start it more open" for k, x in s['pins_off'].items() if x > 3.5 and k != 'web'), flush=True); rows.append((name, shells + [(g["v"], h.f, None, (235, 175, 140))]))
    json.dump({n: dict(thing_in_hand=g["thing_in_hand"], bones=g["bones"], **g["say"]) for n, g in done.items()}, open(at(R["out"] + ".json"), "w"), indent=1); picture(rows, at(R["out"] + ".png")); print("now look at", at(R["out"] + ".png"))


if __name__ == "__main__":
    if len(sys.argv) < 2: print(__doc__)
    else: main(sys.argv[1])
