"""relay_art.py against the program itself: python3 tried.py <relay-art>. What goes there and back is the same, what is lost is told, and what is wrong is refused with its reason."""
import atexit
import contextlib
import io
import itertools
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time

import numpy as np

os.environ.update(RELAY_ART=os.path.abspath(sys.argv[1]), RELAY_ART_NOW="1")
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
os.chdir(tempfile.mkdtemp())
atexit.register(shutil.rmtree, os.getcwd(), True)  # 45 MB a run
os.environ.update(RELAY_ART_SOCKET=os.path.abspath("s"), XDG_CACHE_HOME=os.path.abspath("store"))
import relay_art as ra  # noqa: E402

bad = []


def told(what, ok, more=""):
    print("ok  " if ok else "BAD ", what, more)
    if not ok:
        bad.append(what)


def ball(n=40, size=(.05, .05, .08), at=(0, 0, 0), swell=None, **k):
    """An egg of n rings and 2 n columns, closed, seen from outside."""
    u, t = np.linspace(0, 2 * np.pi, 2 * n, endpoint=False), np.linspace(0, np.pi, n)[1:-1, None]
    v = np.concatenate([[[0, 0, 1]], np.stack([np.sin(t) * np.cos(u), np.sin(t) * np.sin(u), np.cos(t) * np.ones_like(u)], -1).reshape(-1, 3), [[0, 0, -1]]]) * size
    a, w = np.arange(2 * n), 2 * n
    b, last = (a + 1) % w, 1 + (n - 3) * w
    f = [np.c_[0 * a, 1 + a, 1 + b]] + [np.r_[np.c_[a, a + w, b], np.c_[b, a + w, b + w]] + 1 + r * w for r in range(n - 3)] + [np.c_[last + b, last + a, 0 * a + len(v) - 1]]
    if swell:
        out = v / np.square(size)
        v = v + out / np.linalg.norm(out, axis=1, keepdims=True) * swell(v)[:, None]
    return ra.Mesh(v + at, np.concatenate(f), **k)


def off(a, b):
    return float(np.abs(np.asarray(a, float) - np.asarray(b, float)).max()) if np.shape(a) == np.shape(b) else np.inf


def middles(m):
    return np.sort(m.v[m.f].mean(1).round(4), 0)


# A body of three parts on bones that are turned, with a loose eye and fur, written and read.
trunk, leg, head = ball(), ball(24, (.015, .015, .05), (.02, 0, -.09)), ball(24, (.03, .03, .03), (0, 0, .09))
o = ra.one_skin({"trunk": trunk, "leg": leg, "head": head})
turn = np.float32([.1, .2, .3, .927])
bones = ra.Bones(["root", "trunk", "leg", "head"], [-1, 0, 1, 1], [(0, 0, -.14), (0, 0, 0), (.02, 0, -.06), (0, 0, .07)], np.tile(turn / np.linalg.norm(turn), (4, 1)))
o = o.hold(bones)
eye = ball(12, (.008, .008, .008), (0, -.03, .09), mat="Eye").hung(o)
by = np.where(eye.joints == 3, eye.weights, 0).sum(1)
told("an eye hangs on the head in one piece", np.ptp(by) == 0 and by[0] > .7, by[0])
fur = o.strands("fur", length=.006, tris=3000)
told("fur has the skin's bones", fur.bones is not None and off(fur.weights.sum(1), np.ones(len(fur.v))) < 1e-3)
o = o + eye + fur
o.write("SK_a.glb", {"Eye": {"color": "#402010", "rough": .1}})
b = ra.read("SK_a.glb")
told("bones come back", b.bones is not None and b.bones.names == bones.names and off(b.bones.up, bones.up) == 0 and off(b.bones.at, bones.at) < 1e-6 and off(b.bones.turn, bones.turn) < 1e-6)
told("so do shape and stuffs", off(middles(o), middles(b)) < 2e-4 and b.mats == o.mats, f"{len(o.f)} {len(b.f)}")
told("and it moves as it did", off(middles(o.posed({"leg": (30, 10, 0), "head": (0, 0, 40)})), middles(b.posed({"leg": (30, 10, 0), "head": (0, 0, 40)}))) < 3e-4)
# Worn on a body that was read with its clips: by the skin, by one bone, what lies under it left out, and what is wrong with it said.
bend_ = np.zeros((31, 4, 3), np.float32); bend_[:, 3, 0] = np.linspace(0, 50, 31)
o.write("SK_worn.glb", clips={"Nod": {"turn": bend_, "move": np.linspace(0, 1, 31)[:, None, None] * np.float32([[0, 0, .01], [0, 0, 0], [0, 0, 0], [0, 0, 0]]), "fps": 30}})
worn_ = ra.read("SK_worn.glb").unwrap(512)
told("a file's clips come with it", list(worn_.clips) == ["Nod"] and worn_.clips["Nod"]["turn"].shape[1:] == (4, 4), str({k: x["turn"].shape for k, x in worn_.clips.items()}))
told("and pose it", abs(np.ptp(worn_.posed("Nod", 1.).v[:, 2]) - np.ptp(o.posed({"head": (50, 0, 0)}).v[:, 2])) < 1e-3 and off(worn_.posed("Nod", 0).v, worn_.v) < 1e-5, "")
helm = ball(24, (.036, .036, .036), (0, 0, .09), mat="Steel").copy(looks={"Steel": {"metal": 1, "rough": .4}})
stiff, soft = helm.hung(worn_, "head"), helm.hung(worn_, whole=False)
told("on one bone it is that bone's", (stiff.joints[:, 0] == 3).all() and (stiff.weights[:, 0] == 1).all() and list(stiff.clips) == ["Nod"])
x_ = worn_.under(stiff)
told("what is under it is left out, and nothing said", x_.hidden.any() and worn_.v[worn_.f[x_.hidden]][..., 2].min() > .05 and len(x_.f) + x_.hidden.sum() == len(worn_.f) and "Steel, a plate" not in str(x_.told), str(x_.told)[:300])
two_ = ra.Mesh(np.r_[helm.v * [1, 1, 2.2] - [0, 0, .14]], helm.f, mat="Steel"); two_.looks = {"Steel": {"metal": 1}}
told("a plate that bends is told", "is bent by" in str(worn_.under(two_.hung(worn_, whole=False)).told), "")
told("what is too small is told", "comes through Steel" in str(worn_.under(ball(24, (.028, .028, .028), (0, 0, .09), mat="Steel").hung(worn_, "head")).told), "")
in_ = ball(24, (.033, .033, .033), (0, 0, .09), mat="Wool")
sleeve_ = (ball(24, (.034, .034, .034), (0, 0, .09), mat="Wool") + in_.copy(f=in_.f[:, ::-1])).hung(worn_, "head")
told("and lining is not taken for it", "Wool comes through" not in str(sleeve_.under(ball(24, (.039, .039, .039), (0, 0, .09), mat="Steel").hung(worn_, "head")).told), "")
files_ = stiff.write("SK_helm.glb", hides=x_)
told("what it hides lies beside it", files_ == ["SK_helm.glb", "SK_helm_Hides.png"] and 0 < (ra.picture("SK_helm_Hides.png") < .5).mean() < .5, str(files_))
for name_, call_, says_ in (("no such bone", lambda: helm.hung(worn_, "haed"), "near it: head"), ("no bones", lambda: worn_.under(helm), "hangs on no bones"), ("no such clip", lambda: worn_.posed("Run", 1), "Nod"), ("nothing hidden", lambda: stiff.write("SK_x.glb", hides=worn_), "under(")):
    try: call_(); told(name_, False, "nothing was said")
    except ra.Wrong as e: told(name_, says_ in str(e), str(e))
for rough in (.02, np.full((8, 8), .02)):     # its colour is by depth, and stays so with a picture of anything else beside it
    ball(12).unwrap(64).write("SM_g.glb", {"Body": {"glass": 1, "color": "#eef7f3", "depth": .12, "rough": rough}})
    g = ra.read("SM_g.glb").looks["Body"]
    told("glass has its colour by depth", np.ndim(g["color"]) == 1 and off(g["color"], (238 / 255, 247 / 255, 243 / 255)) < .003 and abs(g["depth"] - .12) < 1e-6, g["color"] if np.ndim(g["color"]) == 1 else "a picture")
told("its looks too", b.looks["Eye"]["rough"] == .1 and off(b.looks["Eye"]["color"], (64 / 255, 32 / 255, 16 / 255)) < .003, b.looks["Eye"])

# Far versions of a body in fur, bones or none: the skin stays closed, the fur goes by whole strips, and shapes come along.
def edges(m, name):
    """How many edges of a stuff have a triangle on one side only, by where their points are."""
    f = np.unique(m.v.round(6), axis=0, return_inverse=True)[1].reshape(-1)[m.f[m.mat == m.mats.index(name)]] if name in m.mats else np.zeros((0, 3), int)
    f = f[(f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 2] != f[:, 0])]
    return int((np.unique(np.sort(np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), 1), axis=0, return_counts=True)[1] == 1).sum()), len(f)


body = ball(60, (.1, .1, .16), mat="Skin")
body = body.copy(bones=ra.Bones(["root", "top"], [-1, 0], [(0, 0, -.1), (0, 0, .02)]), joints=np.tile([0, 1, 0, 0], (len(body.v), 1)))
up_ = np.clip(body.v[:, 2] / .1 + .5, 0, 1)
body.weights = np.stack([1 - up_, up_, 0 * up_, 0 * up_], 1).astype(np.float32)
furred = body + body.strands("fur", length=.01, tris=20000)
smile = np.where(furred.v[:, 2:] > .05, [[0., 0, .01]], 0)
files = furred.write("SK_far.glb", far=[.5, .2], shapes={"smile": smile})
for i, share in ((1, .5), (2, .2)):
    x = ra.read(files[i])
    open_, skin = edges(x, "Skin")
    told(f"LOD{i} of a body in fur has a closed skin with its share", open_ == 0 and skin > share * .5 * len(body.f), f"{open_} open edges, {skin} of {len(body.f)}")
    told(f"and as many triangles as were asked for", abs(len(x.f) / (share * len(furred.f)) - 1) < .1, f"{len(x.f)} of {len(furred.f)}")
bare = furred.copy(bones=None, joints=None, weights=None)
for a, b in zip(furred.far([.5, .2]), bare.far([.5, .2])):
    told("bones or none, it is thinned the same", len(a.f) == len(b.f) and off(a.v, b.v) == 0)
    on = np.isin(np.arange(len(a.v)), a.f[a.mat == 0])
    told("its skin hangs as it did", off(a.weights[on].sum(1), np.ones(on.sum())) < 1e-5 and off((a.weights * (a.joints == 1)).sum(1)[on], np.clip(a.v[on, 2] / .1 + .5, 0, 1)) < 1e-4)
# A body painted in many small charts: their seams do not hold its triangles, so its form stays, it has the number asked for, and the coat on it its share.
def area(m, name):
    t = m.v[m.f[m.mat == m.mats.index(name)]] if name in m.mats else np.zeros((1, 3, 3))
    return float(np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1).sum() / 2)
def solid_(m, name):
    t = m.v[m.f[m.mat == m.mats.index(name)]].astype(float)
    return abs(np.einsum("ni,ni->n", t[:, 0], np.cross(t[:, 1], t[:, 2])).sum() / 6)
many_ = ball(90, (.1, .1, .16), mat="Skin")
t_ = many_.v[many_.f]
cell_ = np.floor(t_.mean(1) / .012).astype(int)
many_.uv = (((t_[..., :2] + t_[..., 1:]) * .8 + cell_[:, None, :2] * .037 + cell_[:, None, 2:] * .0113) % 1).astype(np.float32)
coat_ = many_.strands("fur", length=.01, tris=12000)
charts_ = many_ + coat_
x, = charts_.far([.05])
told("charts do not hold a body's triangles", .8 < len(x.f) / (.05 * len(charts_.f)) < 1.1, f"{len(x.f)} of {.05 * len(charts_.f):.0f}")
told("nor is its coat starved for it, or its form lost", area(x, "Fur") > .6 * area(charts_, "Fur") and abs(solid_(x, "Skin") / solid_(charts_, "Skin") - 1) < .06, f"fur {area(x, 'Fur') / area(charts_, 'Fur'):.2f}, body {solid_(x, 'Skin') / solid_(charts_, 'Skin'):.3f}")
# A box with its edges rounded is flat on its sides far off too: no side is shaded by what its corners were.
fine_ = ra.solid.box((.3, .2, .2), bev=.008, mat="Tin").normals(sharp=50).unwrap(512)
def flat_off(m):
    t = m.v[m.f].astype(float)
    w = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    l = np.linalg.norm(w, axis=1)
    return float((np.degrees(np.arccos(np.clip(np.einsum("nkj,nj->nk", m.n, w / np.maximum(l, 1e-20)[:, None]), -1, 1))).mean(1) * l).sum() / l.sum())
x, = fine_.far([24])
told("a box far off is shaded flat", flat_off(x) < flat_off(fine_) + 8, f"{len(x.f)} triangles, {flat_off(x):.1f} degrees off its faces, near {flat_off(fine_):.1f}")
# Whiskers, closed and thinner than a pixel, are each there at the first switch, of fewer triangles and as long; further off some are, and wider.
def whisker(at, way, long_=.07, r=.00012, seg=6, rings=8):
    s_, a_ = np.linspace(0, 1, rings), np.arange(seg) * 2 * np.pi / seg
    way = np.float64(way) / np.linalg.norm(way)
    x_ = np.cross(way, (0, 0, 1)); x_ /= np.linalg.norm(x_); y_ = np.cross(way, x_)
    mid = np.float64(at) + way * s_[:, None] * long_ + np.float64([0, 0, -.012]) * s_[:, None] ** 2
    v_ = np.concatenate([(mid[:, None] + (x_ * np.cos(a_)[:, None] + y_ * np.sin(a_)[:, None]) * r * (1 - .8 * s_[:, None, None])).reshape(-1, 3), mid[[0, -1]]])
    f_ = [q for i in range(rings - 1) for k in range(seg) for a, b, c, d in [(i * seg + k, i * seg + (k + 1) % seg, (i + 1) * seg + (k + 1) % seg, (i + 1) * seg + k)] for q in ((a, b, c), (a, c, d))]
    f_ += [(rings * seg, (k + 1) % seg, k) for k in range(seg)] + [(rings * seg + 1, (rings - 1) * seg + k, (rings - 1) * seg + (k + 1) % seg) for k in range(seg)]
    m = ra.Mesh(np.float32(v_), f_, mat="Whisker")
    m.uv = np.tile(np.float32([.5, .5]), (len(m.f), 3, 1))
    return m
whiskers_ = [whisker((.099 * np.cos(a), .099 * np.sin(a), z), (np.cos(a), np.sin(a), .1)) for a in np.linspace(-.9, .9, 8) for z in (-.02, 0, .02)]
cat_ = many_.copy()
for w in whiskers_:
    cat_ = cat_ + w
def long_ones(m):
    f = np.unique(m.v.round(7), axis=0, return_inverse=True)[1].reshape(-1)[m.f[m.mat == m.mats.index("Whisker")]] if "Whisker" in m.mats else np.zeros((0, 3), int)
    v_ = np.unique(m.v.round(7), axis=0)
    of = np.arange(len(v_))
    while True:
        was = of.copy()
        np.minimum.at(of, f, of[f].min(1, keepdims=True))
        if (of == was).all():
            break
    return [float(np.linalg.norm(np.ptp(v_[f[of[f[:, 0]] == k].reshape(-1)], 0))) for k in np.unique(of[f])], len(f)
(first_, n1), (last_, n3) = (long_ones(x) for x in cat_.far([.5, .05]))
told("whiskers are there at the first switch", len(first_) == len(whiskers_) and min(first_) > .062 and n1 < .5 * sum(len(w.f) for w in whiskers_), f"{len(first_)} of {len(whiskers_)}, the shortest {min(first_, default=0):.3f} m, {n1} triangles")
told("and some of them far off", len(last_) >= 6 and min(last_) > .055, f"{len(last_)}, the shortest {min(last_, default=0):.3f} m")
# Each is round, and shaded so; none has a side that is lit as if it looked elsewhere.
def askew(m, name):
    o_ = m.mat == m.mats.index(name)
    t = m.v[m.f[o_]].astype(float)
    w = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    return float(np.einsum("nkj,nj->nk", m.n[o_], w / np.maximum(np.linalg.norm(w, axis=1), 1e-20)[:, None]).min())
faced = askew(cat_.normals(sharp=5).far([.5])[0], "Whisker")
told("a whisker of few sides is shaded as a round one", faced > .3, f"{faced:.2f}")
# Hairs that lie in a bow, a few far from one another: as many as there is skin to show, and where they were.
def bow(x, wide=.00004):
    a_ = np.linspace(-1.2, 1.2, 13)
    mid = np.stack([np.full(13, x), .03 * np.sin(a_), .076 + .03 * np.cos(a_)], 1)
    m = ra.Mesh(np.float32(np.stack([mid - (wide, 0, 0), mid + (wide, 0, 0)], 1).reshape(-1, 3)), [q for i in range(12) for q in ((2 * i, 2 * i + 1, 2 * i + 3), (2 * i, 2 * i + 3, 2 * i + 2))], mat="Hair")
    m.uv = np.tile(np.float32([.5, .5]), (len(m.f), 3, 1))
    return m
ball_ = ball(90, (.1, .1, .1), mat="Skin")
bowed = ball_.copy()
for x in np.linspace(-.03, .03, 120):
    bowed = bowed + bow(x)
high = [float(np.linalg.norm(x.v[x.f[x.mat == x.mats.index("Hair")]], axis=-1).max()) for x in bowed.far([.5, .2, .05])]
told("a hair in a bow stays where it lay", max(high) < .112, f"{max(high):.4f} m from the middle, near .1101")
# A wet eye is round where its glint is seen, though it is small; what is dull is not.
eye_ = {n: ball(40, (.003, .003, .003), (0, -.1, .03), mat=n) for n in ("Wet", "Dull")}
rough_ = ball(160, (.1, .1, .1), mat="Skin")
rough_.v = np.float32(rough_.v * (1 + .01 * np.sin(rough_.v * 400).prod(1))[:, None])
def eyed(n):
    m = rough_ + eye_[n]
    m.looks = {"Skin": {"rough": .6}, "Wet": {"rough": .02, "glass": .9}, "Dull": {"rough": .6}}
    x, = m.far([.1])
    return int((x.mat == x.mats.index(n)).sum())
told("a wet eye keeps what its glint needs", eyed("Wet") > 185 and eyed("Dull") < 170, f"{eyed('Wet')} triangles, a dull one {eyed('Dull')}")
# Horns that stand out of a coat do so far off: the wool under it is not drawn up over them.
wool_ = ball(60, (.102, .102, .102), mat="Fur")
wool_.uv = np.float32(np.random.default_rng(3).random((len(wool_.f), 1, 2)) * .9 + [[[0, 0], [.03, 0], [0, .03]]])      # each triangle on its own scrap of the hair's picture
ways_ = np.array(list(itertools.product((-1, .2, 1), repeat=3)))
ways_ /= np.linalg.norm(ways_, axis=1)[:, None]
horned = ball(150, (.1, .1, .1), mat="Skin")
horned.v = np.float32(horned.v * (1 + .4 * np.exp(-(np.arccos(np.clip(horned.v @ ways_.T / .1, -1, 1)) / .07) ** 2).sum(1))[:, None])
horned = horned + ball_.strands("fur", length=.001, tris=8000) + wool_
high = [float(np.linalg.norm(x.v[x.f[x.mat == x.mats.index("Fur")]], axis=-1).max()) for x in [horned] + horned.far([.5, .2, .05])]
told("a horn stands out of the wool as it did", max(high[1:]) < high[0] + .01, " ".join(f"{x:.4f}" for x in high))
raw = [open(f, "rb").read() for f in files]
told("its far files have the shape", all(b'"smile"' in x for x in raw))
s_ = a.carried(smile)
told("which moves what it moved", off(s_[on & (a.v[:, 2] > .06)], np.tile([0, 0, .01], ((on & (a.v[:, 2] > .06)).sum(), 1))) < 1e-6 and not s_[on & (a.v[:, 2] < .04)].any())
hung_ = io.StringIO()
with contextlib.redirect_stderr(hung_):
    furred.write("SK_other.glb", far=[body.copy(v=body.v + 1)], shapes={"smile": smile})
told("shapes that cannot come along are told", "smile are not in its file" in hung_.getvalue(), hung_.getvalue()[:200])

# A wide stone under it that hangs on its head: a loose piece on one bone is held as it was meant, though its far end is nearer to others. And silence is the answer.
stone = ball(24, (.16, .16, .02), (.0, 0, -.16), mat="Stone")
stone.bones, stone.joints, stone.weights = bones, np.full((len(stone.v), 4), 3), np.tile(np.float32([1, 0, 0, 0]), (len(stone.v), 1))
said = str((o + stone).check())
told("a loose stone is no skin gone astray", "held by bones far" not in said, said[:200])

# Colours by point: one for all is the stuff's, many are told to be lost, and baked they are kept.
m = ball(c=(200, 100, 60))
m.write("one.glb")
told("one colour for all is in the file", off(ra.read("one.glb").looks["Body"]["color"], np.float32([200, 100, 60]) / 255) < .003 and not m.told)
m.c = np.uint8((m.v + .1) * 1200)
m.write("many.glb")
told("many are told to be lost", "colours by point" in str(m.told))
seen_ = m.view("front").reshape(-1, 3).astype(int)
told("a look has them all the same, and says nothing of a file", np.ptp(seen_, 1).max() > 60 and "colours by point" not in str(m.told), f"{np.ptp(seen_, 1).max()} {m.told}")
m = m.unwrap(512)
m.looks = {"Body": {"color": m.bake(size=512, want="color")["color"]}}
m.write("kept.glb")
told("and not when they are a picture", "colours by point" not in str(m.told) and ra.read("kept.glb").looks["Body"]["color"].shape[:2] == (512, 512))

# A maker's own numbers through a bake, and small relief from heights against the same in triangles.
small = lambda p: .0006 * np.sin(p[..., 0] * 700) * np.sin(p[..., 1] * 600 + 1) * np.sin(p[..., 2] * 500)
low, high = ball().unwrap(512), ball(300, swell=small)
own = high.v[:, :2]
a = low.bake(high, 512, want="normal p mask", by={"own": own, "one": own[:, 0]})
on = a["mask"] > 0
told("own numbers are where the pixels are", off(a["own"][on], a["p"][on][:, :2]) < 1e-3 and off(a["one"], a["own"][..., 0]) == 0)
a1 = low.bake(size=512, want="p", by={"one": low.v[:, 2]})
told("also without a finer one, and one number alone", off(a1["one"][on], a1["p"][on][:, 2]) < 1e-5)
b = low.bake(ball(300), 512, want="normal p")
# A light mesh with its lower part cut away: what hangs below its end is not what it is to reach.
half_ = ball(60).copy()
over_ = half_.v[half_.f][:, :, 2].min(1) > 0
half_ = ra.Mesh(half_.v, half_.f[over_]).unwrap(512)
half_.bake(ball(300), 512, want="normal")
# A number of one's own that begins again after a turn, and those that only jump.
pipe_ = ball(60, size=(.05, .05, .2)).unwrap(512)
turn_ = np.arctan2(pipe_.v[:, 1], pipe_.v[:, 0]) / (2 * np.pi) + .5
begins_ = lambda x, of=pipe_: ra._begins_again(np.asarray(x, np.float32), of)
told("a number that begins again is found, with its turn", [(x[0], x[3]) for x in begins_(turn_)] == [(0, 1)] and [x[3] for x in begins_(turn_ * .0754)] and abs(begins_(turn_ * .0754)[0][3] / .0754 - 1) < .01, str([x[3] for x in begins_(turn_ * .0754)]))
# A cosine with its sine is a whole turn told right, whatever it does at the middle of an end.
told("a number with its sine does not begin again", not begins_(np.c_[np.cos(turn_ * 2 * np.pi), np.sin(turn_ * 2 * np.pi)]))
told("a mask, planks and a sine do not", not any(begins_(x) for x in ((turn_ > .5) * 1., np.floor(turn_ * 7) * .618 % 1, np.sin(turn_ * 2 * np.pi), pipe_.v[:, 2])))
around_ = lambda o, u: np.abs((np.arctan2(o["p"][..., 1], o["p"][..., 0]) / (2 * np.pi) + .5 - u + .5) % 1 - .5)[(o["mask"] > 0) & (np.hypot(o["p"][..., 0], o["p"][..., 1]) > .01)]
plain_ = pipe_.bake(size=512, want="p mask normal ao edge cavity")
for how_, by_ in {"its turn given": {"u": (turn_, 1.)}, "nothing given": {"u": turn_, "z": pipe_.v[:, 2]}, "beside others": {"u": np.c_[pipe_.v[:, 0], turn_]}}.items():
    round_ = pipe_.bake(size=512, want="p mask normal ao edge cavity", by=by_)
    u_ = round_["u"] if round_["u"].ndim == 2 else round_["u"][..., 1]
    off_ = around_(round_, u_)
    told(f"a number that begins again is right on its seam too, {how_}", off_.max() < .01 and u_.max() < turn_.min() + 1.0001 and not any("begin" in x or "seam" in x for x in pipe_.told.get("wrong", ())) and all(off(round_[k], plain_[k]) <= 1 for k in ("normal", "ao", "edge", "cavity")) and ("z" not in round_ or off(round_["z"], round_["p"][..., 2]) < 1e-4),
         f"{off_.max():.4f} {u_.max():.4f} {[off(round_[k], plain_[k]) for k in ('normal', 'ao', 'edge', 'cavity')]}")
# Two things in one mesh, each with a turn of its own, as claws of two sizes have; and one that winds on.
far_ = pipe_.copy(v=pipe_.v + np.float32([1, 0, 0]))
two_ = (pipe_ + far_).unwrap(1024)
o_ = two_.bake(size=1024, want="p mask", by={"u": np.r_[turn_ * .04, turn_ * .1 - .05]})
near_ = o_["p"][..., 0] < .5
off_ = [around_({"p": o_["p"] - np.float32([0 if k else 1, 0, 0]), "mask": o_["mask"] * (near_ == k)}, (o_["u"] + (0 if k else .05)) / (.04 if k else .1)).max() for k in (True, False)]
told("two turns in one mesh", max(off_) < .01 and not two_.told.get("wrong"), str(off_))
told("a cut edge does not set how far it looks", half_.told["cage"] < .1 * np.ptp(half_.v[:, 0]) and not half_.told.get("wrong"), str(half_.told))
# What stands beside it in the heavy mesh is not its detail, though it hangs over it; what is laid on it is. Nobody says how far to look.
def slab(at, half):
    c = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)], np.float32) * half + at
    q = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    return ra.Mesh(np.float32(c), [t for a, b, c_, d in q for t in ((a, b, c_), (a, c_, d))], mat="Body")
plate = slab((0, 0, 0), (.1, .1, .01)).normals(sharp=50).unwrap(512)
bare_ = ra.Mesh(plate.v, plate.f, mat="Body")
got = plate.bake(bare_ + slab((.15, 0, .02), (.12, .05, .005)), 512, want="height mask")
told("a neighbour over a part of it is not baked onto it", np.abs(got["height"]).max() < 1e-4 and not plate.told.get("wrong"), f"{np.abs(got['height']).max() * 1e3:.2f} mm, {plate.told}")
got = plate.bake(bare_ + slab((.03, 0, .012), (.02, .02, .004)), 512, want="height mask")
told("and what is laid on it is", abs(got["height"].max() - .006) < 1e-4, f"{got['height'].max() * 1e3:.2f} mm")
# A place whose heavy skin lies farther off than cage= looks: said with the cage that reaches it, and filled from beside; with that cage nothing is said.
flat, up_ = plate, slab((-.025, 0, 0), (.075, .1, .01)) + slab((.075, 0, .002), (.025, .1, .012))
got = flat.bake(up_, 512, want="normal mask", by={"one": np.ones(len(up_.v))}, cage=.002)
line_ = [x for x in flat.told.get("wrong", ()) if x.startswith("bake_miss")]
told("a cage too small is said, and how large it is to be", len(line_) >= 1 and "mm off" in line_[0] and "Fix: cage=0.0" in line_[0], str(flat.told)[:300])
told("and no pixel of it is left at 0", (got["one"][got["mask"] > 0] > .99).all(), f"{(got['one'][got['mask'] > 0] < .99).mean():.3f}")
flat.bake(up_, 512, want="normal", cage=float(line_[0].split("cage=0")[-1].split(",")[0]) if line_ else None)
told("with that cage it is silent", not flat.told.get("wrong"), str(flat.told))
# An edge finer than a pixel fades and is said, one of a pixel and more is drawn as a picture four times as large has it.
egg_ = plate.bake(size=512, want="mask") and plate
px = 1 / plate.told.get("px_per_m", 1200) if plate.told else 1 / 1200
big, small_ = (egg_.bake(size=n, want=f"edge={1.5 * px:.5f} mask") for n in (2048, 512))
b4, over = big["edge"].reshape(512, 4, 512, 4).mean((1, 3)), big["mask"].reshape(512, 4, 512, 4).min((1, 3)) > 0
told("an edge of 1.5 pixels is where and as strong as in a larger picture", np.corrcoef(b4[over], small_["edge"][over])[0, 1] > .9 and abs(b4[over].mean() - small_["edge"][over].mean()) < 6, f"{np.corrcoef(b4[over], small_['edge'][over])[0, 1]:.2f}, {b4[over].mean():.1f} and {small_['edge'][over].mean():.1f}")
def thin(size):
    low.bake(size=size, want="edge=.00002")
    return sum(x.startswith("bake_thin") for x in low.told.get("wrong", ()))
def heard_of(f):
    with contextlib.redirect_stderr(io.StringIO()) as to, contextlib.redirect_stdout(to):
        f()
    return to.getvalue().count("bake_thin")
told("an edge too fine for any picture is printed once", [heard_of(lambda: thin(n)) for n in (256, 512, 256)] == [1, 0, 0])
fine_ = plate.copy(mats=["Fine"])
told("one that is so at a small try only is not printed", heard_of(lambda: fine_.bake(size=256, want="edge=.0012")) == 0 and any("bake_thin" in x for x in fine_.told.get("wrong", ())), str(fine_.told))
fine_.looks = {"Fine": {"rough": fine_.bake(size=256, want="edge=.0012")["edge"]}}
told("unless it is written as small as that", heard_of(lambda: fine_.write("fine.glb")) == 1 and heard_of(lambda: fine_.write("fine.glb")) == 0)
# Hard edges in the middle of a piece: hard as they are, and round once a normal is baked for them.
holed = slab((0, 0, 0), (.5, .2, .3)).cut(slab((.2, -.2, .1), (.01, .01, .01))).normals(sharp=30).unwrap(1024)
was = holed.n.copy()
told("unwrap leaves the shading as it is", holed.one is not None and (holed.one >= 0).any())
holed.bake(size=512, want="ao")
told("a bake of shade too", off(holed.n, was) == 0)
holed.bake(holed.copy(), 512, want="normal")
g = holed.one[holed.one >= 0]
told("one of a normal has it round at those alone", off(holed.n[holed.one < 0], was[holed.one < 0]) == 0 and max(np.ptp(holed.n[holed.one == k], 0).max() for k in np.unique(g)) < 1.9 and off(holed.n, was) > .05 and not any("bake_edge" in x for x in holed.told.get("wrong", ())), str(holed.told))
# Colour and roughness as JPEG: all else is as it was, holes and normals too.
try:
    import PIL  # noqa: F401
    pics_ = np.clip(120 + 60 * np.sin(np.arange(256)[:, None, None] / 9) + 20 * np.sin(np.arange(256)[None, :, None] / 5) * np.float32([1, .8, .6]), 0, 255).astype(np.uint8)
    pics_ = np.clip(pics_ + np.random.default_rng(3).integers(-6, 7, pics_.shape), 0, 255).astype(np.uint8)
    jp = low.copy(mats=["Iron"])
    jp.looks = {"Iron": {"color": pics_, "rough": pics_[..., 0], "metal": pics_[..., 1], "normal": pics_}}
    jp.write("png.glb")
    jp.write("jpg.glb", jpeg=92)
    x, y = ra.read("png.glb"), ra.read("jpg.glb")
    told("jpeg= has the file smaller and the mesh and normals the same", os.path.getsize("jpg.glb") < .8 * os.path.getsize("png.glb") and off(x.v, y.v) == off(x.uv, y.uv) == off(x.looks["Iron"]["normal"], y.looks["Iron"]["normal"]) == 0
         and 0 < np.abs(x.looks["Iron"]["color"].astype(int) - y.looks["Iron"]["color"]).mean() < 5, f"{os.path.getsize('jpg.glb')} of {os.path.getsize('png.glb')}")
    told("and the program finds it as sound", [str(f)[:12] for f in ra.ask("check", path="jpg.glb").get("findings", ())] == [str(f)[:12] for f in ra.ask("check", path="png.glb").get("findings", ())], str(ra.ask("check", path="jpg.glb").get("findings", ())))
    # What came as JPEG and nobody touched goes out as the bytes it came in as; what was painted on does not.
    def kept_(path):
        b = open(path, "rb").read()
        j = json.loads(b[20:20 + int.from_bytes(b[12:16], "little")])
        at = [(i["mimeType"], j["bufferViews"][i["bufferView"]]) for i in j["images"]]
        return [(k, hash(b[len(b) - j["buffers"][0]["byteLength"] + v.get("byteOffset", 0):][:v["byteLength"]])) for k, v in at], ["occlusionTexture" in m for m in j["materials"]]
    y.write("again.glb")
    told("a JPEG goes out as it came", kept_("again.glb") == kept_("jpg.glb") and sum(k == "image/jpeg" for k, _ in kept_("again.glb")[0]) == 2, f"{kept_('again.glb')} of {kept_('jpg.glb')}")
    y.write("worse.glb", jpeg=90)
    told("and is no JPEG of a JPEG for a little less", kept_("worse.glb") == kept_("jpg.glb"))
    y.looks["Iron"]["color"] = y.looks["Iron"]["color"].copy()
    y.looks["Iron"]["color"][5, 5] ^= 3
    y.write("painted.glb")
    told("unless it is painted on", off(ra.read("painted.glb").looks["Iron"]["color"], y.looks["Iron"]["color"]) == 0 and sum(k == "image/jpeg" for k, _ in kept_("painted.glb")[0]) == 1)
    jp.looks["Iron"]["color"] = np.dstack([pics_, np.where(pics_[..., :1] > 90, 255, 0).astype(np.uint8)])
    jp.write("cut.glb", jpeg=92)
    told("a cut-out keeps its holes", ra.read("cut.glb").looks["Iron"]["color"].shape[2] == 4)
except ImportError:
    print("no Pillow here: jpeg= is not tried")
# One closed plate turned over whole among right ones: said as that at a look, and at no other time.
body_, on_ = slab((0, 0, 0), (.2, .2, .2)), slab((0, -.203, 0), (.05, .002, .05))
for turned in (False, True):
    both = body_ + (on_ if not turned else on_.copy(f=on_.f[:, ::-1]))
    both.look()
    says_ = both.told.get("wrong", [])
    told(f"a plate {'turned over' if turned else 'as it is to be'}", any("inside out" in x for x in says_) == turned and not any("goes through itself" in x for x in says_), str(says_)[:400])
# Metal at one half: how light its colour is to be at 1 is said where it is painted dark, and not where it is light.
for dark in (True, False):
    grey_ = low.copy(mats=["Iron"])
    grey_.looks = {"Iron": {"color": np.full((64, 64, 3), 90 if dark else 190, np.uint8), "rough": np.full((64, 64), 120, np.uint8), "metal": np.full((64, 64), 150, np.uint8)}}
    grey_.write("grey.glb")
    says_ = [str(f) for f in ra.ask("check", path="grey.glb").get("findings", ()) if "metal_half" in str(f)]
    told(f"metal at one half, {'dark' if dark else 'light'}", len(says_) == 1 and ("is 90 of 255" in says_[0]) == dark == ("Too dark" in says_[0]), str(says_)[:300])
# An open sheet as a plate.
u, w = np.meshgrid(np.linspace(-1, 1, 41), np.linspace(0, .2, 21), indexing="ij")
i = (np.arange(40)[:, None] * 21 + np.arange(20)).ravel()
shell_ = ra.Mesh(np.stack([.2 * np.sin(u), -.2 * np.cos(u), w + .004 * np.sin(u * 30) * (w > .19)], -1).reshape(-1, 3), np.concatenate([np.c_[i, i + 21, i + 22], np.c_[i, i + 22, i + 1]]), mat="Steel")
far_ = shell_.to_rim()
told("how far it is to the rim", far_.reshape(41, 21)[0].max() == 0 and abs(far_.reshape(41, 21)[20, 10] - .1) < 5e-3 and far_.min() == 0, f"{far_.reshape(41, 21)[20, 10]}")
for rim in (None, .004):
    p = shell_.plate(.003, rim=rim)
    x = p.v[p.f].astype(float)
    holds, area = np.einsum("ij,ij->i", x[:, 0], np.cross(x[:, 1], x[:, 2])).sum() / 6, np.linalg.norm(np.cross(shell_.v[shell_.f[:, 1]] - shell_.v[shell_.f[:, 0]], shell_.v[shell_.f[:, 2]] - shell_.v[shell_.f[:, 0]]), axis=1).sum() / 2
    says_ = [str(f) for f in ra.ask("check", path=(p.write("plate.glb"), "plate.glb")[1]).get("findings", ())]
    told(f"a plate, rim {rim}: closed, right side out, as thick as said", .97 < holds / (area * .003) < 1.35 and not any(k in f for f in says_ for k in ("hole", "inside_out", "through")), f"{holds / (area * .003):.2f} {says_}")
    told("and what the sheet had goes along", off(p.carried(far_)[:len(shell_.v)], far_) < 1e-6 and set(np.unique(p.side)) == {-1, 0, 1} and p.carried(far_)[p.side == 0].max() == 0)
# One fin of a comb against the whole comb: the next fin is not its detail, though nothing light stands for it.
def comb(fins, step=.007, high=.06, thick=.002):
    at = [(0, -.01)] + [p for k in range(fins) for p in ((k * step, high), (k * step + thick, high), (k * step + thick, 0), ((k + 1) * step, 0))[:4 if k < fins - 1 else 3]] + [((fins - 1) * step + thick, -.01)]
    at = np.array(at)
    at = np.concatenate([a + (b - a) * np.arange(n)[:, None] / n for a, b in zip(at, np.roll(at, -1, 0)) for n in [max(int(np.linalg.norm(b - a) / .001), 1)]])
    n, m = len(at), 101
    i, j = [x.ravel() for x in np.meshgrid(np.arange(n), np.arange(m - 1), indexing="ij")]
    a, b, c, d = i * m + j, (i + 1) % n * m + j, (i + 1) % n * m + j + 1, i * m + j + 1
    return ra.Mesh(np.float32(np.stack([np.repeat(at[:, 0], m), np.tile(np.linspace(-.05, .05, m), n), np.repeat(at[:, 1], m)], -1)), np.concatenate([np.stack([a, b, c], -1), np.stack([a, c, d], -1)]), mat="Body")
whole_ = comb(5)
fin = ra.Mesh(whole_.v, whole_.f[whole_.v[whole_.f][:, :, 0].mean(1) < .0025], mat="Body").normals(sharp=50).unwrap(512)
rough_ = whole_.v + .0003 * np.float32(np.sin(whole_.v[:, 1:2] * 900) * np.sin(whole_.v[:, 2:] * 800)) * [1, 0, 0]
got = fin.bake(ra.Mesh(np.float32(rough_), whole_.f, mat="Body"), 512, want="height mask")
told("a part against the whole takes its own surface, not the next fin's", .0002 < np.abs(got["height"]).max() < .001 and not fin.told.get("wrong"), f"{np.abs(got['height']).max() * 1e3:.2f} mm, {fin.told}")
# Two pieces of UVs that touch: said where the pictures differ over the line, once for one mesh, and not where they are alike.
two = ra.Mesh(np.float32([[0, 0, 0], [.1, 0, 0], [.1, .1, 0], [0, .1, 0], [.2, 0, 0], [.3, 0, 0], [.3, .1, 0], [.2, .1, 0]]), [(0, 1, 2), (0, 2, 3), (4, 5, 6), (4, 6, 7)], mat="Body",
              uv=np.float32([[0, 0], [.5, 0], [.5, 1], [0, 0], [.5, 1], [0, 1], [.5, 0], [1, 0], [1, 1], [.5, 0], [1, 1], [.5, 1]]).reshape(4, 3, 2))
def crowded(c):
    two.bake(ra.Mesh(two.v, two.f, mat="Body", c=np.float32(c)), 256, want="color mask")
    return [x for x in two.told.get("wrong", ()) if x.startswith("bake_room")]
alike, first, again = crowded([[.5, .5, .5]] * 8), crowded([[1, 0, 0]] * 4 + [[0, 0, 1]] * 4), crowded([[1, 0, 0]] * 4 + [[0, 0, 1]] * 4)
told("pieces that touch are told of where it shows, and once", not alike and len(first) == 1 and not again, f"{alike} {first} {again}")
# The shade of a part among the others: how far off they lie is no matter then, nor are places of the picture that are shared on purpose; a mistake is one line.
def sheets(*rects):
    """Flat squares beside each other, each with its [left, low, right, top] of the picture."""
    v = np.float32([[x + i * .15, y, 0] for i in range(len(rects)) for x, y in ((0, 0), (.1, 0), (.1, .1), (0, .1))])
    uv = np.float32([[(a, b), (c, b), (c, d), (a, b), (c, d), (a, d)] for a, b, c, d in rects]).reshape(-1, 3, 2)
    return ra.Mesh(v, [t for i in range(len(rects)) for t in ((4 * i, 4 * i + 1, 4 * i + 2), (4 * i, 4 * i + 2, 4 * i + 3))], uv=uv, mat="Body")
def shaded(m, want="ao"):
    m.bake(ra.Mesh(m.v, m.f, mat="Body") + slab((0, 0, .02), (.3, .1, .005)), 256, want=want)
    return [x[:10] for x in m.told.get("wrong", ())]
some = [shaded(sheets(*x)) for x in (((0, 0, 1, .5), (.1, .1, .4, .4), (.5, .2, .9, .45)), ((0, 0, .2, .8), (0, .3, .2, 1)), ((0, 0, 1, 1), (.1, .1, .9, .9), (.2, .2, 1, .8), (0, .3, .7, 1), (.05, .1, .8, .9)))]
told("a part's shade in what others share on purpose is not told of", not any(some), str(some))
said_ = io.StringIO()
with contextlib.redirect_stderr(said_):
    some = [shaded(sheets((0, 0, .6, .6), (.3, .4, .9, .9))), shaded(sheets((0, 0, .5, .6), (.3, .4, .9, .9)))]
told("two places at once by mistake are, once", some == [["bake_twice"]] * 2 and said_.getvalue().count("bake_twice") == 1, f"{some} {said_.getvalue()[:200]}")
soft_, over_ = slab((0, 0, 0), (.1, .1, .1)).unwrap(256), slab((-.004, -.004, -.004), (.108, .108, .108))
soft_.n = (lambda x: x / np.linalg.norm(x, axis=-1, keepdims=True))(soft_.v[soft_.f] - .05).astype(np.float32)
bent_ = [[x for x in (soft_.bake(over_, 256, want=w), soft_.told.get("wrong", ()))[1]] for w in ("normal", "ao")]
told("nor is a shade said to be drawn aside, as a normal is", bent_[0] and not bent_[1], str(bent_)[:300])
# A face: MediaPipe's mean one by its places (its canonical model, centimetres, y up) is a human's in any unit and turn, and what is moved is told; a ready person's head on the mesh too, squeezed and laid flat.
mean_ = {"root": (0, 3.271, 5.236), "tip": (0, -1.127, 7.476), "base": (0, -2.522, 5.932), "lip": (0, -3.994, 5.98), "chin": (0, -9.403, 4.264)}
mean_ |= {k + s: (x * w, y, z) for k, (x, y, z) in {"outer": (4.446, 2.664, 3.173), "inner": (1.856, 2.585, 3.758), "mouth": (2.456, -4.343, 4.284), "eye": (3.15, 2.63, 2.7)}.items() for s, w in (("_l", 1), ("_r", -1))}
lean_ = np.array([[.8, .6, 0], [-.6, .8, 0], [0, 0, 1]])
said_ = io.StringIO()
with contextlib.redirect_stderr(said_):
    some = [ra.face(x) for x in (mean_, {k: lean_ @ v * 10 for k, v in mean_.items()}, {k[-1].upper() + "_" + k[:-2] if k[-2] == "_" else k: np.multiply(v, .01) for k, v in mean_.items()}, mean_ | {"tip": (0, -1.127, 6.3)}, mean_ | {"tail": (0, 0, 0)})]
told("a mean face is no fault, in any unit, turn or way of naming, and a flat nose is, and a name nobody knows", not some[0] and not some[1] and not some[2] and len(some[3]) == 1 and "the nose's tip stands before its base by 2.6 mm" in some[3][0] and len(some[4]) == 1 and "tail" in some[4][0], str(some))
told("a face within says what was measured", some[0] == [] and not some[0] and "measured lie as people have them" in repr(some[0]) and "nose" in some[0].measured, repr(some[0]))
told("and a longer nose may be meant", not ra.face(mean_ | {"tip": (0, -1.127, 9.6)}, scale={"tip": 1.5}) and ra.face(mean_ | {"tip": (0, -1.127, 9.6)}))
open("who.star", "w").write('f = Figure("SK_Who")\nf.human(height=1.7, masc=.4, age=40)\nf.done()\n')
ra.ask("export", recipe="who.star", dir="who")
who = ra.read("who/SK_Who.glb")
part = lambda *w: np.isin(who.mat, [i for i, x in enumerate(who.mats) if x in w])       # noqa: E731
ball_ = [who.v[np.unique(who.f[part("Eye") & (who.v[who.f].mean(1)[:, 0] * w > 0)])] for w in (1, -1)]
eyes_ = {"eye" + s: (b.max(0) + b.min(0)) / 2 for s, b in zip(("_l", "_r"), ball_)}
bare = who.copy(f=who.f[part("Skin", "Head")], mat=None, uv=None, n=None)
with contextlib.redirect_stderr(said_):
    some = [ra.face({k: v * w for k, v in eyes_.items()}, ra.Mesh(bare.v * w, bare.f), **o_) for w, o_ in (((1, 1, 1), {}), ((1, 1, 1), {"ball": float(np.ptp(ball_[0][:, 2]) / 2)}), ((1.4, 1, 1), {}), ((1, .3, 1), {}), ((1.5, 1, 1), {"drawn": True}))]
told("a head of the ready kind is no fault; one squeezed, and one laid flat, are told so, and a drawn one in a line at most", not some[0] and not some[1] and any("squeezed flat" in x for x in some[2]) and any("flat mask" in x for x in some[3]) and len(some[4]) == 1, str(some))
groove = bare.v.copy()
low_ = (eyes_["eye_l"][2] - groove[:, 2] - .022) / .005
groove[:, 0] *= 1 - .09 * np.exp(-low_ ** 2) * (np.abs(groove[:, 0]) > .04)
with contextlib.redirect_stderr(said_):
    seamed = ra.face(eyes_, ra.Mesh(groove, bare.f))
told("a cheek with a seam in it is told, and where", len(seamed) == 1 and "has a seam at [" in seamed[0], str(seamed))
# A ball on a photograph of white ground, by its camera: how far a wider one leaves it is said in millimetres, of a mesh as of its field; and of one that fits nothing.
photo_ = np.full((600, 800, 3), 255, np.uint8)
y_, x_ = np.mgrid[:600, :800] + .5
photo_[np.hypot(x_ - 400, y_ - 300) < 400 * .2 / np.sqrt(4 - .04) * 50 / 18] = (90, 60, 40)
ra._png("ball.png", photo_)
eye_ = {"from": [0, 0, 2], "to": [0, 0, 0], "lens": 50}
def left_out(call):
    said = io.StringIO()
    ra._heard.clear()
    with contextlib.redirect_stderr(said):
        call()
    return [x for x in said.getvalue().splitlines() if "beside the photo:" in x]
egg = lambda k: (lambda p: (np.linalg.norm(p / [k, 1, 1], axis=1) - .2) * .8)
some = [left_out(lambda: ball(80, (.2 * k, .2, .2)).view(photo="ball.png", camera=eye_)) for k in (1, 1.15)] + [left_out(lambda: ra.seen(egg(k), (-.25,) * 3, (.25,) * 3, photo="ball.png", camera=eye_)) for k in (1, 1.15)]
told("a ball 15 % too wide on its photograph is told so, in mm, and one that fits is not", not some[0] and not some[2] and all(len(x) == 1 and " wider than the photo: 3" in x[0] and " mm (15 %)" in x[0] for x in (some[1], some[3])), str(some))
near_ = ball(80, (.2, .2, .2)).view(photo="ball.png", camera=eye_, piece=[480, 260, 540, 300])
told("a piece of the photograph is shown large with the model's edge on it", near_.shape[1] > 900 and ((near_[..., 0] > 200) & (near_[..., 1] < 90)).sum() > 300, str(near_.shape))
# A hand of one's own: straight joints with nothing wrong, then each fault by its line; closed round a bar, and a tail that cannot reach it.
def body_(**k):
    o = {}
    for s, x in (("l", 1), ("r", -1)):
        o.update({f"shoulder_{s}": (.18 * x, 0, 1.42), f"elbow_{s}": (.24 * x, .02, 1.14), f"wrist_{s}": (.26 * x, -.05, .89), f"hip_{s}": (.09 * x, 0, .93), f"knee_{s}": (.1 * x, -.02, .5), f"ankle_{s}": (.1 * x, .02, .08), f"toe_{s}": (.12 * x, -.13, .02)})
        for i, f in enumerate(("index", "middle", "ring", "little")):
            o[f"{f}_{s}"] = [((.27 - .004 * j) * x, -.09 + .02 * i, .8 - (0, .042, .066, .088)[j]) for j in range(4)]
        o[f"thumb_{s}"] = [(.255 * x, -.075, .87), (.25 * x, -.105, .84), (.245 * x, -.12, .81), (.24 * x, -.13, .785)]
    return {**o, **k}
with contextlib.redirect_stderr(io.StringIO()):
    some = [ra.limbs(x) for x in (body_(), {k: np.multiply(v, 100) for k, v in body_().items()}, {"Left" + k[:-2].title() if k[-1] == "l" else k: v for k, v in body_().items()}, body_(wrist_r=(-.27, -.12, .77)), body_(ankle_l=(.1, -.25, .15)),
                                body_(index_r=[(-.27, -.09, .8), (-.266, -.09, .758), (-.27, -.114, .752), (-.265, -.136, .75)]), {k[:-1] + {"l": "r", "r": "l"}[k[-1]]: v for k, v in body_().items() if k[:-2] in ("wrist", "index", "middle", "ring", "little", "thumb")})]
told("joints a human has are not told of, in any unit and by other names", not any(some[:3]), str(some[:3])[:300])
told("a long forearm, a knee turned back, a finger bent sideways and hands changed are", all(any(w in x for x in s) for w, s in zip(("right forearm, ", "left knee bends the wrong way", "sideways", "hand is a"), some[3:])), str(some[3:])[:600])
told("a creature's own lengths are taken", not ra.limbs({k: v for k, v in body_(wrist_r=(-.27, -.12, .77), wrist_l=(.27, -.12, .77)).items() if k[:5] in ("shoul", "elbow", "wrist")}, scale={"forearm": 1.4}))
bar_ = ra.solid.cyl(.016, .3)
open_ = {k: np.float64([[-.03 + (0, .045, .072, .094)[j], -.026, z] for j in range(4)]) for k, z in (("index_r", .03), ("middle_r", .01), ("ring_r", -.01), ("little_r", -.03))}
bar_ = bar_ if isinstance(bar_, ra.Mesh) else bar_.mesh()
o_ = ra.grasp({"wrist_r": (-.115, -.03, 0), **open_}, .008, bar_)
told("four fingers close round a bar, each bone as long as it was", max(abs(x).max() for x in o_.off.values()) < .003 and not o_.told and max(abs(np.linalg.norm(np.diff(o_.joints[k], axis=0), axis=1) - np.linalg.norm(np.diff(open_[k], axis=0), axis=1)).max() for k in open_) < 1e-6
     and max(x.max() for x in o_.bend.values()) < 113, f"{o_.off} {o_.bend} {o_.told}"[:500])
# In a fist the thumb comes over the fingers, its inside on them and nothing through anything, at a child's size and a giant's; each bone's back is square to it and looks away from the bar.
for s_, wide_ in ((1, .013), (.5, .016), (20, .02)):
    pole_ = ra.Mesh((bar_.v - bar_.v.mean(0)) * [wide_ / .016, wide_ / .016, 1] * s_, bar_.f)
    fist_ = {"wrist": np.zeros(3), "thumb": np.cumsum([[.022, 0, .026], [.032, -.012, .030], [.024, -.008, .021], [.021, -.006, .017]], 0) * s_,
             **{k[:-2]: (np.cumsum([[.09, 0, x[0, 2]], [.03, -.032, 0], [-.01, -.024, 0], [-.018, -.010, 0]], 0)) * s_ for k, x in open_.items()}}
    pole_.v += np.array([.082, -.009 - wide_, 0]) * s_
    o_ = ra.grasp(fist_, {k: .009 * s_ for k in ("index", "middle", "ring", "little")} | {"thumb": np.array([.012, .011, .010, .009]) * s_}, pole_)
    j_, u_ = o_.joints["thumb"], o_.up
    lay_ = np.concatenate([j_[2] + (j_[3] - j_[2]) * np.linspace(.1, .5, 9)[:, None], j_[1] + (j_[2] - j_[1]) * np.linspace(.2, 1, 9)[:, None]])
    # The flesh ends where the tip is, as grasp has it.
    ends_ = [np.concatenate([x[:3], x[3:] + (x[2] - x[3]) / np.linalg.norm(x[2] - x[3]) * .009 * s_]) for x in (o_.joints[k] for k in ("index", "middle", "ring", "little"))]
    off_ = ra.strokes(lay_, ends_, .009 * s_) - np.r_[np.linspace(.0099, .0095, 9), np.linspace(.0108, .010, 9)] * s_
    told(f"a thumb closes over the fingers of a fist, {s_} times a hand", not o_.told and -.003 * s_ < off_.min() < .004 * s_ and o_.off["thumb"][1:].min() < .001 * s_, f"{o_.told} {off_ / s_} {o_.off} {o_.bend}"[:600])
    told("each bone's back is square to it, and that of a finger looks away from what it holds", all(np.abs((u_[k] * np.diff(o_.joints[k], axis=0)).sum(1)).max() < 1e-5 * s_ and np.allclose(np.linalg.norm(u_[k], axis=1), 1, atol=1e-5) for k in u_)
         and all((u_[k][1] * ((o_.joints[k][1] + o_.joints[k][2]) / 2 - pole_.v.mean(0)) * [1, 1, 0]).sum() > 0 for k in ("index", "middle", "ring", "little")), str(u_)[:500])
with contextlib.redirect_stderr(io.StringIO()):
    o_ = ra.grasp({"tail": open_["index_r"] + [0, -1, 0]}, .008, bar_)
told("a tail too far off is told so", len(o_.told) == 1 and "does not reach" in o_.told[0], str(o_.told))
# A strap drawn tight round a ball, and over two balls: straight between them, harder on the smaller, and the cloth under it goes in with its lining; what is not under it stays.
big = ball(120, (.1, .1, .1))
o_ = big.taut([(.1, 0, 0), (0, .1, 0), (-.1, 0, 0), (0, -.1, 0)], wide=.02, deep=.003, closed=True)
in_ = np.linalg.norm(o_.into, axis=1)
belt_ = np.abs(big.v[:, 2]) < .009
told("a strap round a ball presses alike all round, and its cloth goes in", abs(np.median(o_.press) - 10) < .6 and abs(o_.long - 2 * np.pi * .1005) < .01 and abs(np.median(in_[belt_]) - .003) < .0007 and in_[belt_].min() > .0015 and not in_[np.abs(big.v[:, 2]) > .031].any()
     and (o_.into * big.v).sum(1).max() <= 1e-9, f"{np.median(o_.press):.2f} {o_.long:.4f} {np.median(in_[belt_]) * 1e3:.2f} {in_[belt_].min() * 1e3:.2f}")
two_ = ball(100, (.1, .1, .1)) + ball(100, (.05, .05, .05), at=(.25, 0, .05))
o_ = two_.taut([(-.08, 0, .06), (.29, 0, .08)], wide=.02, deep=0)
mid_ = (o_.p[:, 0] > .09) & (o_.p[:, 0] < .2)
told("it hangs straight over a hollow and rests on both sides", o_.off[mid_].max() > .02 and o_.press[mid_].max() < 2 and (o_.off < .001).sum() > 5 and len(o_.into) == len(two_.v), f"{o_.off[mid_].max():.3f} {o_.press[mid_].max():.2f} {(o_.off < .001).sum()}")
thin_ = {r: ra.cords(np.c_[np.linspace(0, .2, 9), np.zeros((9, 2))], r).mesh() for r in (.0005, .002, .02)}
told("a thin cord is shaded round as a thick one is, none of its sides as an edge", all(len(np.unique((x.uv[..., 0] * 1e6).round())) > 8 for x in thin_.values()), str({r: len(np.unique((x.uv[..., 0] * 1e6).round())) for r, x in thin_.items()}))
# An open sheet over the ball that looks in bears a strap as one that looks out does; torn into triangles that look either way it is told.
small_ = ball(48, (.1, .1, .1))
cap_ = ra.Mesh(small_.v * 1.03, small_.f[(small_.v[small_.f][:, :, 2] > .03).all(1)], mat="Cap")
over_ = [(-.11, 0, 0), (0, 0, .11), (.11, 0, 0)]
with contextlib.redirect_stderr(io.StringIO()):
    a_, b_, c_ = (small_.taut(over_, wide=.02, on=[cap_.copy(f=f_)]) for f_ in (cap_.f, cap_.f[:, ::-1], np.where(np.arange(len(cap_.f))[:, None] % 2, cap_.f, cap_.f[:, ::-1])))
told("a strap lies alike on a sheet that looks in", np.abs(a_.p - b_.p).max() < .0005 and not a_.told and not b_.told, f"{np.abs(a_.p - b_.p).max():.4f} {a_.told} {b_.told}")
told("one thrown off by a torn sheet is told", any("taut: " in x and ". Fix: " in x for x in c_.told.get("wrong", [])), str(c_.told))
# Rough lines pulled tight: on a pole, over and under as laid, a strap flat, an end that hangs; the same lines again give the same; what cannot be is told, and nothing else.
pole_ = ra.solid.cyl(.03, .4).mesh() if not isinstance(ra.solid.cyl(.03, .4), ra.Mesh) else ra.solid.cyl(.03, .4)
pole_ = ra.Mesh(pole_.v - (pole_.v.min(0) + pole_.v.max(0)) / 2, pole_.f)
wound_ = lambda R, turns, pitch, at=0: np.array([(R * np.cos(w), R * np.sin(w), at + pitch * (w / 2 / np.pi - turns / 2)) for w in np.linspace(0, turns * 2 * np.pi, int(turns * 9) + 1)])
far_ = lambda p: np.hypot(p[:, 0], p[:, 1])
o_ = ra.cords([wound_(.036, 4, .0052), wound_(.042, 2, -.02)], .0025, on=pole_)
off_ = far_(o_.p[0]) - .0325
told("a cord lies on a pole, in it nowhere and off it nowhere", not o_.told and off_.min() > -.0005 and np.median(np.abs(off_)) < .0003 and (o_.on[0] == 0).mean() > .9, f"{off_.min() * 1e3:.2f} {np.median(off_) * 1e3:.2f} {(o_.on[0] == 0).mean():.2f} {o_.told}")
d_ = np.linalg.norm(o_.p[0][:, None] - o_.p[1][None], axis=2)
i_, j_ = np.nonzero(d_ < .0052)
told("the line laid outside lies over the other, and not through it", d_.min() > .0044 and len(i_) and (far_(o_.p[1][j_]) >= far_(o_.p[0][i_]) - .0008).all(), f"{d_.min() * 1e3:.2f} {len(i_)}")
m_ = o_.mesh(mat="Hemp")
told("its skin is closed, and its uv metres", all(c % 2 == 0 for c in np.unique(np.sort(np.concatenate([m_.f[:, [0, 1]], m_.f[:, [1, 2]], m_.f[:, [2, 0]]]), axis=1), axis=0, return_counts=True)[1]) and abs(m_.uv[..., 1].max() - max(x[-1] for x in o_.along)) < .01 and m_.mats == ["Hemp"], str(m_)[:200])
told("and the same again is the same", np.array_equal(o_.p[0], ra.cords([wound_(.036, 4, .0052), wound_(.042, 2, -.02)], .0025, on=pole_).p[0]))
o_ = ra.cords(wound_(.036, 2, .03), .001, on=pole_, wide=.02)
told("a strap lies flat", not o_.told and np.abs(far_(o_.p + o_.side * .009) - .031)[30:-30].max() < .001, str(np.abs(far_(o_.p + o_.side * .009) - .031)[30:-30].max()))
o_ = ra.cords(np.r_[wound_(.036, 2, .006), [(.2, 0, .01)]], .0025, on=[pole_], pin=[0])
told("an end that is free hangs down", not o_.told and o_.p[-1, 2] < -.1, f"{o_.p[-1]} {o_.told}")
loop_ = np.c_[wound_(.05, 1, 0)[:-1, :2], np.zeros(9)]
with contextlib.redirect_stderr(io.StringIO()):
    for what_, line_, words_ in (("through the middle", [(-.1, 0, 0), (.1, 0, 0)], "right through the middle"), ("a loop round nothing", np.r_[loop_, loop_[:1]] + [.3, 0, 0], "holds nothing"), ("a loop round the pole", np.r_[loop_, loop_[:1]], "")):
        o_ = ra.cords(line_, .0025, on=pole_)
        told(f"{what_} is {'told' if words_ else 'well'}", len(o_.told.get("wrong", [])) == bool(words_) and words_ in str(o_.told), str(o_.told))
# A sheet cut to a leaf with a hole, on a bent form: every rim point on the drawn outline, its lines edges, before and after fewer; relief on it; what cannot be is refused by name.
t_ = np.arange(48) * 2 * np.pi / 48
leaf_, hole_ = np.c_[.03 * np.cos(t_), .06 * np.sin(t_)], np.c_[.008 * np.cos(t_), .008 * np.sin(t_) + .02]
bent_ = lambda q: np.c_[q[:, 0], -.1 * np.cos(q[:, 0] / .1), q[:, 1]]
s_ = ra.sheet([leaf_, hole_], bent_, .004, lines={"crease": [[0, -.05], [0, 0]]}, rim=[.002])
rim_ = np.unique(s_._edge()[0])
long_ = lambda m, k: np.linalg.norm(m.v[m.lines[k][:, 0]] - m.v[m.lines[k][:, 1]], axis=1).sum()
told("a sheet's rim lies on its outline and its crease is edges", np.abs(ra.outline(s_.at[rim_], [leaf_, hole_])).max() < 2e-4 and abs(long_(s_, "crease") - .05) < 1e-4 and not s_.told and len(s_.at) == len(s_.v), f"{np.abs(ra.outline(s_.at[rim_], [leaf_, hole_])).max()} {long_(s_, 'crease')} {s_.told}")
f_ = s_.fewer(tris=len(s_.f) // 2, along={"crease": s_.lines["crease"]})
told("fewer keeps the line it is given", len(f_.f) <= len(s_.f) // 2 + 1 and abs(long_(f_, "crease") - .05) < 5e-4 and np.abs(f_.v[np.unique(f_.lines["crease"]), 0]).max() < 1e-5 and not f_.told, f"{len(f_.f)} {long_(f_, 'crease')} {f_.told}")
told("a plate of it keeps its places and lines", len((p_ := s_.plate(.002)).at) == len(p_.v) and abs(long_(p_, "crease") - .05) < .001)
with contextlib.redirect_stderr(io.StringIO()) as said_:
    c_ = ra.carve().stroke([bent_(np.float64([[-.02, y]]))[0] for y in (-.03, .03)], .02, .001, up=(0, -1, 0))
    c_.high(s_.v)
    wide_ = said_.getvalue()
    c_ = ra.carve().stroke([bent_(np.float64([[-.01, y]]))[0] for y in (-.03, .0)], .0008, -.0004, up=(0, -1, 0))
    c_.high(s_.v)
told("a groove finer than the triangles is told, a broad one is not", not wide_ and "carve: relief 0.57 mm across" in said_.getvalue() and ". Fix: " in said_.getvalue(), wide_ + said_.getvalue())
for how_, do_ in (("nothing to lie on", lambda: ra.sheet(leaf_, lambda q: bent_(q) * np.where(q[:, :1] > 0, 1, np.nan), .004)), ("outline[3, 0]", lambda: ra.sheet(np.where(np.arange(96).reshape(48, 2) == 6, np.nan, leaf_), bent_, .004)), ("millions", lambda: ra.sheet(leaf_, bent_, 1e-6)),
                  ("edges (k, 2), or points", lambda: s_.fewer(tris=100, along=np.zeros(3)))):
    try:
        do_()
        told("a sheet that cannot be: " + how_, False)
    except ra.Wrong as e_:
        told("a sheet that cannot be: " + how_, how_ in str(e_), str(e_))
# A thin blade with a sharp rim, the heavy one's rows ending raggedly at it: the picture is of the side each pixel is on.
def disc(rows, n):
    a, k = np.arange(n) * 2 * np.pi / n, len(rows)
    v = np.concatenate([np.stack([r * np.cos(a), r * np.sin(a), np.full(n, z) * s], -1) for s in (1, -1) for r, z in rows] + [[[0, 0, rows[0][1]], [0, 0, -rows[0][1]]]])
    i, j = [x.ravel() for x in np.meshgrid(np.arange(k - 1), np.arange(n), indexing="ij")]
    at = lambda i, j, s: np.where(i == k - 1, i * n + j % n, i * n + j % n + s * k * n)
    f = [np.concatenate([np.stack([at(i, j, s), at(i + 1, j, s), at(i + 1, j + 1, s)], -1), np.stack([at(i, j, s), at(i + 1, j + 1, s), at(i, j + 1, s)], -1)])[:, ::1 - 2 * s] for s in (0, 1)]
    f += [np.stack([np.full(n, 2 * k * n + s), s * k * n + np.arange(n), s * k * n + (np.arange(n) + 1) % n], -1)[:, ::1 - 2 * s] for s in (0, 1)]
    return np.float32(v), np.concatenate(f)
v, f = disc([(.05, .0004), (.085, .0004), (.1, 0.)], 64)
thin = ra.Mesh(v, f, mat="Body").normals(sharp=50).unwrap(512)
inner = .1 - .0001 - .0012 * (np.arange(400) * 7919 % 13 / 12)
v, f = disc([(.05, .0004), (.09, .0004), (inner, .0004), (.1, 0.)], 400)
got = thin.bake(ra.Mesh(v, f, mat="Body"), 512, want="normal mask")
steep = (got["normal"][..., 2] < 128 + 127 * .64)[got["mask"] > 0].mean()
told("a thin blade's rim is as its sides are, and no twisted rope", steep < .002, f"{steep * 100:.2f} % is steep")
way = lambda x: (lambda y: y / np.linalg.norm(y, axis=-1, keepdims=True))(x / 127.5 - 1)
# A leaf thinner than a cell for longer than an edge is followed: nothing is asked far out of the box.
asked_ = [0.]
def leaf_(p):
    asked_[0] = max(asked_[0], np.abs(p).max())
    return np.maximum(np.maximum(np.abs(p[:, 0]) - .02 * (.1 - p[:, 2]), np.abs(p[:, 1]) - .03), -p[:, 2] - .02)
ra.surface(leaf_, (-.02, -.05, -.04), (.02, .05, .12), .002)
assert asked_[0] < .2, asked_
# Lines of a few pixels keep their depth, a step gets no ripples, and a relief too faint for a picture is told, not a deep one nor a few scratches on a mirror.
flat_ = ra.Mesh(np.float32([[0, 0, 0], [.1, 0, 0], [.1, .1, 0], [0, .1, 0]]), [[0, 1, 2], [0, 2, 3]], uv=np.float32([[0, 0], [1, 0], [1, 1], [0, 1]]), mat="S")
across, px_ = np.arange(512), .1 / 512
lines_ = lambda deep, wide: np.tile(np.float32(deep * np.sin(2 * np.pi * across / wide + .4)), (512, 1))
got_ = flat_.dented(lines_(2e-5, 4)) / 127.5 - 1
assert .93 < (got_[..., 0] / got_[..., 2]).std() * 2 ** .5 / (2e-5 * 2 * np.pi / (4 * px_)) < 1.07
step_ = np.zeros((512, 512), np.float32); step_[:, 256:] = 5e-5
assert (np.abs(flat_.dented(step_)[9, :, 0].astype(int) - 128) > 1).sum() == 2
few_ = np.zeros((512, 512), np.float32); few_[:, 100:103] = -3e-5
for deep_, told_ in ((lines_(2e-7, 8), True), (lines_(2e-5, 8), False), (few_, False), (few_ + lines_(2e-8, 8), False), (np.zeros((512, 512), np.float32), False)):
    with contextlib.redirect_stderr(io.StringIO()) as said_:
        flat_.dented(deep_)
    assert ("dented: this relief" in said_.getvalue()) == told_, said_.getvalue()
angle = np.degrees(np.arccos((way(low.dented(small(b["p"]), normal=b["normal"])) * way(a["normal"])).sum(-1).clip(-1, 1)))[on]
told("heights give the relief that triangles do", np.median(angle) < 1 and np.percentile(angle, 95) < 3, f"{np.median(angle):.2f} and {np.percentile(angle, 95):.2f} degrees")

# Where most of an egg is to be fine by many shades of it, and its underside coarse, what is seen is fine.
egg = ball()
side = egg.v[egg.f].mean(1)[:, 2] / .08
u = egg.unwrap(1024, dense=np.where(side < -.35, .2, 1 + .1 * np.random.default_rng(1).random(len(side))))
e, p = u.uv[:, 1:] - u.uv[:, :1], u.v[u.f[:, 1:]] - u.v[u.f[:, :1]]
fine = np.sqrt(np.abs(e[:, 0, 0] * e[:, 1, 1] - e[:, 0, 1] * e[:, 1, 0]) / np.maximum(np.linalg.norm(np.cross(p[:, 0], p[:, 1]), axis=1), 1e-12))
told("a coarse underside does not blur what is seen", np.median(fine[side > 0]) > 3 * np.median(fine[side < -.8]), f"{np.percentile(fine[side > 0], 5):.3g} {np.median(fine[side < -.8]):.3g}")

# A bare end of a furred limb gets the pixels asked for it though it hangs on the limb; shades strewn all over cannot be had, and that is said.
limb_ = ra.surface(lambda p: ra.strokes(p, [np.float64([(0, 0, 0), (0, .03, .2), (0, 0, .45)])], r=[.03, .045, .05]), (-.1, -.1, -.06), (.1, .12, .52), .006)
def pixels(u):
    e, p = u.uv[:, 1:] - u.uv[:, :1], u.v[u.f[:, 1:]] - u.v[u.f[:, :1]]
    return np.sqrt(np.abs(e[:, 0, 0] * e[:, 1, 1] - e[:, 0, 1] * e[:, 1, 0]) / np.maximum(np.linalg.norm(np.cross(p[:, 0], p[:, 1]), axis=1), 1e-14))
end_ = limb_.v[limb_.f].mean(1)[:, 2] < .06
u = limb_.unwrap(1024, dense=np.where(end_, 1.25, .22))
told("a bare end is as fine as was asked", np.median(pixels(u)[end_]) > 4 * np.median(pixels(u)[~end_]) and "wrong" not in u.told, u.told)
u = limb_.unwrap(1024, dense=np.where(np.random.default_rng(1).random(len(limb_.f)) < .2, 1.2, .3))
told("shades strewn all over are said not to be had", "less than half of the pixels" in str(u.told), u.told)

# Rounded off, what is fine is gone and what is large has its place.
bumpy = ball(200, swell=lambda p: .0008 * np.sin(p[..., 0] * 1500) * np.sin(p[..., 1] * 1500) * np.sin(p[..., 2] * 1500))
plain = ball(200)
away = lambda m: np.linalg.norm(m.v - plain.v, axis=1)
even = np.abs(plain.v[:, 2]) < .06          # (at its poles the net is far finer than elsewhere)
told("smooth takes the fine and leaves the large", away(bumpy.smooth(.012))[even].max() < .35 * away(bumpy)[even].max() and away(plain.smooth(.012))[even].max() < 3e-4,
     f"{away(bumpy)[even].max():.2g} {away(bumpy.smooth(.012))[even].max():.2g} {away(plain.smooth(.012))[even].max():.2g}")

# The skin of a field: closed, facing out, where the field is 0, also where cells are crossed by two sheets; and it says where it is open.
def closed(m):
    e = m.f[:, [0, 1, 1, 2, 2, 0]].reshape(-1, 2)
    one, k = np.unique(np.sort(e, 1) @ np.int64([len(m.v), 1]), return_counts=True)
    return (k == 2).all() and len(np.unique(e @ np.int64([len(m.v), 1]))) == len(e)


egg = lambda p: np.linalg.norm(p, axis=1) - .1
m = ra.surface(egg, (-.12,) * 3, (.12,) * 3, .004)
volume = np.einsum("ij,ij->i", m.v[m.f[:, 0]], np.cross(m.v[m.f[:, 1]], m.v[m.f[:, 2]])).sum() / 6
told("a field's skin is closed and where it is 0", closed(m) and np.abs(egg(m.v)).max() < 3e-5 and abs(volume / (4 / 3 * np.pi * .001) - 1) < .004 and not m.told, f"{len(m.f)} triangles")
near = lambda p: np.minimum(egg(p - [.1015, 0, 0]), egg(p + [.1015, 0, 0]))
m = ra.surface(near, (-.22,) * 3, (.22,) * 3, .006)
told("two that nearly touch stay two", closed(m), f"{len(m.f)} triangles")
half = ra.surface(egg, (-.05, -.2, -.2), (.12,) * 3, .006)
def gaps(m):
    e = np.sort(np.concatenate([m.f[:, [k, (k + 1) % 3]] for k in range(3)]), 1)
    return int((np.unique(e, axis=0, return_counts=True)[1] != 2).sum())
told("one that is cut off where it goes on is closed flat, and nothing is said", not half.told and gaps(half) == 0 and abs(half.v[:, 0].min() + .05) < .006, f"{half.told} {gaps(half)}")
short = ra.surface(egg, (-.12, -.12, -.092), (.12,) * 3, .006)
told("a box a little too small is said, with the one that would do", "a little too small" in str(short.told) and "z = -0.08" in str(short.told) and "lo = (-0.12, -0.12, -0.1" in str(short.told) and "hi" not in str(short.told).split("Fix")[1], str(short.told))
# Two legs that go on below the box, as they flare: the sliver at its side by that open end goes when the end is trimmed.
flare_ = ra.surface(lambda p: np.maximum(np.hypot(p[:, 0], p[:, 1]) - .05 - .5 * np.maximum(-p[:, 2], 0), p[:, 2] - .06), (-.0985, -.12, -.1), (.12, .12, .08), .004)
told("a sliver beside an end that is cut open on purpose is not told", "too small" not in str(flare_.told), str(flare_.told))
whole = eval(short.told["cut"][0].split("lo = ")[1])
told("and that box does", not ra.surface(egg, whole, (.12,) * 3, .006).told, str(whole))
rod = lambda p: np.maximum(np.hypot(p[:, 0], p[:, 1]) - .02, np.abs(p[:, 2]) - .3)
told("a rod cut through is meant", not ra.surface(rod, (-.05, -.05, -.1), (.05, .05, .28), .004).told)


def lips(wide):      # a head with a mouth `wide` metres open
    def f(p):
        z = p[:, 2] - .13 * p[:, 0] - .3 * p[:, 0] ** 2
        return np.maximum(np.linalg.norm(p * [1, 1, .85], axis=1) - .1, -np.maximum(np.maximum(np.abs(z) - wide / 2, np.abs(p[:, 0]) - .04), p[:, 1] + .08))
    return f


for wide_, is_ in ((.0004, 1), (.0016, 1), (.0024, 0), (.004, 0)):
    a_ = ra.surface(lips(wide_), (-.12,) * 3, (.12, .12, .13), .002).told
    told(f"a mouth {wide_ * 1e3:.1f} mm open on cells of 2 mm", ("narrower than a cell" in str(a_)) == bool(is_), str(a_))
for name_, f_ in (("a roll on a slab", lambda p: np.minimum(np.maximum(np.hypot(p[:, 1], p[:, 2] - .04) - .04, np.abs(p[:, 0]) - .09), np.abs(p + [0, 0, .02]).__sub__([.1, .1, .02]).max(1))),
                  ("a thin sheet", lambda p: np.maximum(np.abs(p[:, 2] - .2 * p[:, 0]) - .0007, np.linalg.norm(p, axis=1) - .1)),
                  ("a rough stone", lambda p: np.linalg.norm(p, axis=1) - .1 + .004 * ra.noise(p, size=.008, octaves=5))):
    told(f"{name_} has no gap", not ra.surface(f_, (-.12,) * 3, (.12,) * 3, .002).told.get("wrong") if name_ != "a thin sheet" else "narrower than a cell" not in str(ra.surface(f_, (-.12,) * 3, (.12,) * 3, .002).told), name_)
specks = lambda p: np.minimum(egg(p), np.linalg.norm(p - np.round(np.clip(p, -.11, .11) / .11) * .11, axis=1) - .002)
many, few = ra.surface(specks, (-.12,) * 3, (.12,) * 3, .0015), ra.surface(specks, (-.12,) * 3, (.12,) * 3, .0015, crumbs=.006)
told("crumbs go, and the rest stays as it was", len(few.f) < len(many.f) and closed(few) and np.linalg.norm(few.v, axis=1).max() < .101, f"{len(many.f)} {len(few.f)}")
asked = [0]
def counted(f):
    def g(p):
        asked[0] += len(p)
        return f(p)
    asked[0] = 0
    return g
def skin(f, cell=.004, **k):
    """The skin, how many places were asked, and what was printed."""
    ra._heard.clear()
    with contextlib.redirect_stderr(io.StringIO()) as e:
        m = ra.surface(counted(f), (-.12,) * 3, (.12,) * 3, cell, **k)
    return m, asked[0], e.getvalue()
_, usual, _ = skin(egg)
for name, f in (("a steep field", lambda p: 7 * egg(p)), ("one steeper yet", lambda p: 100 * egg(p)), ("one that only says inside or not", lambda p: np.where(egg(p) < 0, -1., 1.)), ("one that is 1 metre from afar", lambda p: np.where(egg(p) < .01, egg(p), 1.))):
    m, many, said = skin(f)
    told(f"{name} is whole, asked no more, and nothing is said", closed(m) and np.abs(egg(m.v)).max() < .003 and many < 1.3 * usual and not said and not m.told, f"{many} of {usual} asked, {m.told} {said}")
# A field changed in a small place: only that is made anew, and it is what all of it would be.
wart = lambda p: np.minimum(egg(p) + .001 * np.sin(300 * p).prod(1), np.linalg.norm(p - on_, axis=1) - .009)
bare__ = lambda p: egg(p) + .001 * np.sin(300 * p).prod(1)
first_, usual, _ = skin(bare__, .002)
on_ = np.float64(first_.v[len(first_.v) // 3])
all_, _, _ = skin(wart, .002)
for name, o_ in (("found", {}), ("in a box", {"only": (on_ - .012, on_ + .012)}), ("in too small a box", {"only": (on_, on_ + .003)}), ("as single numbers", {"again": ra.Mesh(np.float32(first_.v), first_.f)})):
    m, many, said = skin(wart, .002, **{"again": first_, **o_})
    k = ra._alike(all_.v, m.v, .0001)
    kept = m.was >= 0
    told(f"a small change, {name}, is made alone and without a seam", closed(m) and len(m.f) == len(all_.f) and (k >= 0).all() and kept.sum() > .8 * len(m.v) and np.abs(m.v[kept] - first_.v[m.was[kept]]).max() < .0001 and "of" in m.told["again"], f"{len(m.f)} of {len(all_.f)}, {(k < 0).sum()} elsewhere, {many} for {usual} asked, {m.told}")
m, _, _ = skin(bare__, .002, again=first_)
told("no change is none", "nothing" in m.told["again"] and len(m.f) == len(first_.f), m.told)
m, _, _ = skin(lambda p: bare__(p) - .003, .002, again=first_)
told("a change everywhere is made whole", closed(m) and "all of it" in m.told["again"], m.told)
for o_, why in (({"cell": .0017}, "not what surface() gave"), ({"only": ((0, 0, 0), (0, 1, 1))}, "two corners"), ({"again": None, "only": ((0, 0, 0), (1, 1, 1))}, "mesh of before")):
    try:
        skin(wart, **{"cell": .002, "again": first_, **o_})
        told("a wrong again= is refused", False, o_)
    except ra.Wrong as e:
        told("a wrong again= is refused", why in str(e), e)
# A colour as it comes: 0..1, 0..255 or #hex, and what is none is refused with its reason.
for x in ("#b4783c", (180, 120, 60), (180., 120., 60.), (180 / 255, 120 / 255, 60 / 255), np.uint8([180, 120, 60])):
    m = ra.Mesh(first_.v, first_.f, c=x)
    told(f"a colour as {x!r} is that colour", np.abs(np.float64(m.c).reshape(-1, m.c.shape[-1])[0, :3] / (255 if np.max(m.c) > 1 else 1) - np.float64([180, 120, 60]) / 255).max() < .004, m.c[:1])
for x in ("brown", (300, 0, 0), (-1, 0, 0)):
    try:
        ra.Mesh(first_.v, first_.f, c=x)
        told(f"{x!r} is no colour", False)
    except ra.Wrong as e:
        told(f"{x!r} is no colour", "olour" in str(e) or "c=" in str(e) or "c is" in str(e), e)
m, one_ = first_.copy(), first_.copy()
m.mat, one_.mat = "Skin", np.where(np.arange(len(first_.f)) % 2, "Hide", "Gum")
two_c = first_ + m + one_
told("mat set after a mesh was made: a name for all, or a name a triangle", set(two_c.mats) == {*first_.mats, "Skin", "Hide", "Gum"} and two_c.mats[two_c.mat[-1]] == str(np.where((len(first_.f) - 1) % 2, "Hide", "Gum")), two_c.mats)
glass_ = ball(12)
glass_.write("glass.glb", {"Body": {"glass": 1, "depth": .003, "color": (255, 255, 255), "rough": .02}})
at_, one_ = ra.curve([(0, 0, 0), (0, 0, .05), (.02, 0, .1)], .002, .004)
told("one radius goes all along a curve", len(at_) == len(np.ravel(one_)) and np.allclose(one_, .004), np.shape(one_))
# Steep in one corner alone: no small piece there is lost, and the rest is not asked again for it.
spots = np.random.default_rng(1).uniform(-.1, .1, (40, 3))
dots = lambda p: np.min([np.linalg.norm(p - a, axis=1) - .004 for a in spots], 0)
plain_, usual, _ = skin(dots, .002)
m, many, said = skin(lambda p: np.where(p[:, 0] > .05, 9, 1) * dots(p), .002)
told("a steep corner loses nothing and costs its corner", closed(m) and len(m.f) == len(plain_.f) and many < 2 * usual and not said, f"{len(m.f)} of {len(plain_.f)} triangles, {many} for {usual} asked {said}")
rough = lambda p: egg(p) + (egg(p) > 0) * .06 * (1 + np.sin(1100 * p).prod(1))
m, many, said = skin(rough, .0006)
at_ = np.float64(said.split("at [")[-1].split("]")[0].split(",")) if "at [" in said else np.zeros(3)
told("what is steep all over and costs is told, with its place", "times as fast as metres do" in said and egg(at_[None])[0] > 0 and closed(m), said)
m, many, said = skin(lambda p: egg(p) + .02 * (p[:, 0] - p[:, 0].min()) * (len(p) % 3), .001)
told("an f that is another each time is told as that", "two numbers" in said and "two numbers" in str(m.told), said)

# The field itself, before any skin: its outline is where it is, however steep f is; a photo beside it, turned; and it is there as a file.
def outline(x): return int((x[..., 0] != x[0, 0, 0]).sum())
for name, f in (("a field", egg), ("a steep field", lambda p: 30 * egg(p)), ("a slow one", lambda p: egg(p) / 20)):
    x = ra.seen(counted(f), (-.12,) * 3, (.12,) * 3, size=480)
    told(f"{name} is seen without a skin", x.shape == (480, 480, 3) and abs(outline(x) / (np.pi * 200 ** 2) - 1) < .01 and asked[0] < 10 * 480 ** 2, f"{x.shape} {outline(x) / (np.pi * 200 ** 2):.4f} {asked[0]} asked")
x, y = ra.seen(dots, (-.12,) * 3, (.12,) * 3, [35, 20]), ra.seen(lambda p: np.where(p[:, 0] > .05, 9, 1) * dots(p), (-.12,) * 3, (.12,) * 3, [35, 20])
told("and small things in a steep corner", outline(x) > 5000 and abs(outline(y) / outline(x) - 1) < .05, f"{outline(x)} {outline(y)}")
told("lit from the left, front to -Y, up up", (lambda x: x[240, 60, 0] > x[240, 420, 0] + 60 and x[60, 240, 0] > x[420, 240, 0])(ra.seen(egg, (-.12,) * 3, (.12,) * 3, size=480)))
half_ball = lambda p: np.maximum(egg(p), p[:, 0])
told("the front has +X at its right, the side -Y at its left", outline(ra.seen(half_ball, (-.12,) * 3, (.12,) * 3, size=200)[:, 104:]) < 200 and outline(ra.seen(lambda p: np.maximum(egg(p), p[:, 1]), (-.12,) * 3, (.12,) * 3, "side", size=200)[:, 104:]) < 200)
card_ = np.zeros((60, 100, 3), np.uint8)
card_[:20, 80:] = 255, 0, 0
ra._png("card.png", card_)
told("a picture is written as it is", off(ra.picture("card.png")[..., :3], card_) == 0)
# By a photo's camera the field lies where the photo has it: a small ball off to a side, with the camera rolled and the photo turned back; places in a .glb's metres, Y up.
eye_, to_, ball_ = np.array([.3, .25, .8]), np.array([.02, .01, 0]), np.array([.05, .06, .04])
away = (to_ - eye_) / np.linalg.norm(to_ - eye_)
side_ = np.cross(away, [0, 1, 0]) / np.linalg.norm(np.cross(away, [0, 1, 0]))
r = np.radians(30)
ways = np.array([side_ * np.cos(r) + np.cross(side_, away) * np.sin(r), side_ * np.sin(r) - np.cross(side_, away) * np.cos(r)])
want = [320, 240] + ways @ (ball_ - eye_) / (away @ (ball_ - eye_)) * 640 * 70 / 36
_blank = np.zeros((480, 640, 3), np.uint8)
ra._png("blank.png", _blank)
by_ = {"from": eye_.tolist(), "to": to_.tolist(), "lens": 70, "roll": 30}
with open("by.json", "w") as file_:
    json.dump(by_, file_)
small = lambda p: np.linalg.norm(p - [.05, -.04, .06], axis=1) - .01      # the same place, Z up
x = ra.seen(small, (-.12,) * 3, (.12,) * 3, size=640, photo="blank.png", camera="by.json", piece=[0, 0, 1, 1])
is_ = np.argwhere(x[:, :640, 0] > 45).mean(0)[::-1] + .5
red = np.argwhere(x[:, 646:, 0] > 200).mean(0)[::-1] + .5
told("by a camera it lies where a photo has it", np.abs(red - want).max() < 1.5 and np.abs(is_ - want).max() < 4, f"{want.round(1)}, {is_.round(1)}, outline {red.round(1)}")
skin_ = ra.surface(small, (.03, -.06, .04), (.07, -.02, .08), .001)
skin_.view(photo="blank.png", camera=by_)
seen_ = ball(12).view(size=200)
told("a picture prints as one line, and part of it as numbers", len(repr(seen_)) < 200 and "\n" not in str(seen_) and str(seen_[0, 0]) == str(np.array(seen_)[0, 0]) and np.asarray(seen_).mean() > 1, str(seen_)[:60])
a, b = [[float(q) for q in k.split(" of ")[0].replace("x ", "").replace("y ", "").split(" to ")] for k in skin_.told["outline"].split(", ")]
told("and its skin too", np.abs([np.mean(a) - want[0], np.mean(b) - want[1]]).max() < 1.5, skin_.told["outline"])
x = ra.seen(egg, (-.12,) * 3, (.12,) * 3, size=200, photo="card.png", turn=90, piece=[0, 0, .5, .5])
# Turned a quarter to the left its upper right corner is the upper left one.
told("the photo beside, turned and cut", x.shape == (200, 200 + 6 + 120, 3) and off(x[10, 216], [255, 0, 0]) < 3 and off(x[190, 216], [0, 0, 0]) < 3 and off(ra.picture(".relay-art/look/seen.png")[..., :3], x) == 0, f"{x.shape}")
ra._heard.clear()
with contextlib.redirect_stderr(io.StringIO()) as e:
    try:
        ra.seen(lambda p: np.where(egg(p) < .01, egg(p), 1.), (-.12,) * 3, (.12,) * 3)
    except ra.Wrong:
        pass
told("an f that says not how far is told", "same number all round" in e.getvalue(), e.getvalue())

# Triangles laid any way: neighbours alike, bodies outward, a sheet as most of it was; what they have at their corners goes with them.
sound = (ball(20, at=(.3, 0, 0)).unwrap(256) + ball(12, mat="Two").unwrap(256)).normals()
spoilt = np.random.default_rng(1).random(len(sound.f)) < .4
swap = lambda x: np.where(spoilt.reshape((-1,) + (1,) * (x.ndim - 1)), x[:, ::-1], x)
m = sound.copy()
m.f, m.uv, m.n, m.t = swap(sound.f), swap(sound.uv), swap(sound.n), swap(sound.t)
said = str(m.check())
told("what check() found is in told as well", said == str(m.told["wrong"]) and len(said) > 9, str(m.told.get("wrong")))
back = m.outward()
told("outward() lays triangles right, and all by corner with them", (back.f == sound.f).all() and all(off(getattr(back, k), getattr(sound, k)) == 0 for k in ("uv", "n", "t")) and (back.mat == sound.mat).all() and "m.outward()" in said and "opposite ways" not in str(back.check()), said[:300])
m.n = np.where(spoilt[:, None, None], -m.n, m.n)
told("ways made of a turned triangle are turned too", off(m.outward().n, sound.n) == 0)
inside = sound.copy()
inside.f = sound.f[:, ::-1]
told("bodies that are all inside out too", (np.sort(inside.outward().f, 1) == np.sort(sound.f, 1)).all() and closed(ra.Mesh(sound.v, inside.outward().f)) and np.einsum("ij,ij->", sound.v[inside.outward().f[:, 0]], np.cross(sound.v[inside.outward().f[:, 1]], sound.v[inside.outward().f[:, 2]])) > 0)
i, j = [x.ravel() for x in np.meshgrid(np.arange(9), np.arange(9), indexing="ij")]
sheet = ra.Mesh(np.stack(np.meshgrid(np.arange(10) * .1, np.arange(10) * .1, [0.], indexing="ij"), -1).reshape(-1, 3), np.concatenate([np.c_[i * 10 + j, i * 10 + j + 10, i * 10 + j + 11], np.c_[i * 10 + j, i * 10 + j + 11, i * 10 + j + 1]]))
bent = sheet.copy()
bent.f = np.where((np.arange(len(sheet.f)) % 4 == 0)[:, None], sheet.f[:, ::-1], sheet.f)
told("an open sheet as most of it was", (bent.outward().f == sheet.f).all())

# What was said when a mesh was made is not lost by what says nothing itself; what a look said stays with the mesh that was looked at.
laid = ball(20).unwrap(256)
said = {k: laid.told[k] for k in ("pieces", "coverage", "px_per_m")}
for name, call in (("normals", lambda m: m.normals()), ("copy", lambda m: m.copy()), ("smooth", lambda m: m.smooth(.01)), ("outward", lambda m: m.outward()), ("rig and posed", lambda m: m.rig(at={"a": [(0, 0, -.07), (0, 0, 0), (0, 0, .07)]}).posed({}))):
    kept_ = call(laid)
    told(f"{name} keeps what unwrap said", all(kept_.told.get(k) == x for k, x in said.items()), str(kept_.told)[:200])
told("two together have what is wrong with either", "too small" in str((ball(8) + ra.Mesh(short.v, short.f).copy(told={"wrong": short.told["cut"]})).told))
crisp = ball(60, swell=lambda p: .01 * np.sin(p[..., 0] * 900) * np.sin(p[..., 1] * 900 + 1) * np.sin(p[..., 2] * 900))
told("what is lit from behind is said where the normals are made", "lit from behind" in str(crisp.normals(180).told) and "sharp=75" in str(crisp.normals(180).told), str(crisp.normals(180).told))
told("and not where it is not", not crisp.normals(75).told and not ball(60).normals(180).told and not slab((0, 0, 0), (.1, .1, .001)).normals(180).told)
def cut_out(n, outline, size=.05):
    """A flat piece as a grid leaves it when what lies outside of the outline is left out."""
    u = np.stack(np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, n), indexing="ij"), -1).reshape(-1, 2)
    k = np.arange(n * n).reshape(n, n)
    k = np.stack([k[:-1, :-1], k[1:, :-1], k[1:, 1:], k[:-1, 1:]], -1).reshape(-1, 4)
    k = np.concatenate([k[:, [0, 1, 2]], k[:, [0, 2, 3]]])
    k = k[(outline(u)[k] < 0).all(1)]
    at, k = np.unique(k, return_inverse=True)
    return ra.Mesh(np.float32(np.c_[u, 0 * u[:, 0]][at] * size / 2), k.reshape(-1, 3), mat="Leaf")
leaf = lambda u: np.hypot(*u.T) - .7 - .15 * np.sin(5 * np.arctan2(u[:, 1], u[:, 0]))
saw = ra._sawn("fewer", cut_out(60, leaf)) or ""
told("a leaf cut out of its grid is a saw, and which", "Leaf" in saw and "times as fine" in saw, saw)
told("a fine one is none, nor what is cut straight, nor a closed one", not any(ra._sawn("fewer", m) for m in (cut_out(520, leaf), cut_out(60, lambda u: np.abs(u).max(1) - .8), ball(60))))
stub = ball(120)
stub = ra.Mesh(stub.v, stub.f[(np.random.default_rng(3).random(len(stub.v)) * .004 + stub.v[:, 2] > -.05)[stub.f].all(1)])
told("nor a body's ragged open end", ra._sawn("fewer", stub) is None)
laid.look()
told("what a look said is not of the next mesh", not laid.normals().told, str(laid.normals().told)[:200])

# A blade's edge, slantwise over the grid: where it is and straight, though there it is far thinner than a cell; and nothing of it turned over.
turn_ = np.linalg.qr(np.float64([[.8, .1, .3], [.5, .9, -.2], [.33, -.3, 1]]))[0]


def blade(p, w=.03, t=.004):
    r = (w * w + t * t) / (2 * t)
    a, b, c = (p @ turn_).T
    return np.maximum(np.maximum(np.hypot(b, c + r - t) - r, np.hypot(b, c - r + t) - r), abs(a) - .15)


m = ra.surface(blade, (-.2,) * 3, (.2,) * 3, .004)
x = m.v @ turn_
rim = np.array([np.abs(x[np.abs(x[:, 0] - u) < .003, 1]).max() for u in np.linspace(-.13, .13, 40)])
y = x[m.f]
n_ = np.cross(y[:, 1] - y[:, 0], y[:, 2] - y[:, 0])
up = (y[:, :, 2] > -2e-5).all(1) & (y[:, :, 2] > 1e-4).any(1)
told("a blade thinner than the cells keeps its edge", not (np.unique(np.sort(m.f[:, [0, 1, 1, 2, 2, 0]].reshape(-1, 2), 1), axis=0, return_counts=True)[1] % 2).any() and np.abs(rim - .03).max() < 1e-4, f"{len(m.f)} triangles, off by {np.abs(rim - .03).max() * 1000:.2f} mm")
told("and nothing of it lies turned over", -n_[up & (n_[:, 2] < 0), 2].sum() < .01 * n_[up, 2].sum() and abs(n_[up, 2].sum() / 2 / .018 - 1) < .02 and not m.check(), f"{-n_[up & (n_[:, 2] < 0), 2].sum() / n_[up, 2].sum():.4f} {m.check()}")

# A skin of an even field, with a ridge round it: thinned there are no needles in it, it is as closed as it was, two stuffs stay apart and so do pieces of its picture.
def ridged(p):
    return np.linalg.norm(p / np.array([1, 1.5, 1.2]), axis=1) - .09 - .003 * np.exp(-((np.abs(p[:, 2] - .03) - .004) / .004) ** 2)
def slim(m):
    p = m.v[m.f]
    long_ = np.max([np.linalg.norm(p[:, k] - p[:, k - 1], axis=1) for k in range(3)], 0)
    return long_ ** 2 / np.maximum(np.linalg.norm(np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), axis=1), 1e-30)
def open_(m):
    e = np.sort(np.concatenate([m.f[:, [k, (k + 1) % 3]] for k in range(3)]), 1)
    return int((np.unique(e, axis=0, return_counts=True)[1] != 2).sum())
whole_ = ra.surface(ridged, (-.12, -.16, -.13), (.12, .16, .13), .002)
two = ra.Mesh(whole_.v, whole_.f, mat=(whole_.v[whole_.f].mean(1)[:, 0] > 0).astype(np.int64), mats=["Left", "Right"])
for name, thin_ in (("fewer", two.fewer(tris=8000)), ("fewer(keep=)", two.fewer(tris=8000, keep=1 + 3 * (two.v[:, 2] > 0)))):
    middle = thin_.v[thin_.f].mean(1)[:, 0]
    told(f"{name} leaves no needles", (slim(thin_) > 60).sum() < 4 and open_(thin_) == 0 and (thin_.mat[np.abs(middle) > .006] == (middle > 0)[np.abs(middle) > .006]).all()
         and np.abs(ridged(thin_.v)).max() < .0006, f"{(slim(thin_) > 60).sum()} needles, {open_(thin_)} edges open, {np.abs(ridged(thin_.v)).max() * 1000:.2f} mm off")
# A rib of a fan: thinned, its holes stay round, its rings and its ground edge smooth, whether its triangles share their points or not; what is open keeps its rim.
def rib(p):
    u, y, v = p.T * 1000
    r, e = np.hypot(u + 4, v - 20), 12 - u
    top = np.minimum(np.maximum(1, np.where(np.abs(r - 5) < 2, 1.9 - 1.3 * np.maximum(np.abs(r - 5) - .4, 0), 0)), .06 + .3 * np.maximum(e, 0))
    o = np.maximum.reduce([-u - 12, -e, np.abs(v) - 60, -y - top, y - np.minimum(1, .06 + .3 * np.maximum(e, 0))])
    for a, b in ((-4, 20), (4, -10), (-6, -30)):
        o = np.maximum(o, 1.5 - np.hypot(u - a, v - b))
    return o / 1800
dense_ = ra.surface(rib, (-.0135, -.0035, -.0615), (.0135, .0025, .0615), .0004)
for name, thin_ in (("a rib", dense_.fewer(tris=3000)), ("with keep=", dense_.fewer(tris=3000, keep=1 + (dense_.v[:, 2] > 0))), ("of loose triangles", ra.Mesh(dense_.v[dense_.f].reshape(-1, 3), np.arange(dense_.f.size).reshape(-1, 3)).fewer(tris=3000))):
    p = np.concatenate([np.einsum("k,nkj->nj", np.array(w), thin_.v[thin_.f].astype(float)) for w in ((1, 1, 1), (3, 3, 0), (0, 3, 3), (3, 0, 3), (4, 1, 1), (1, 4, 1), (1, 1, 4))])
    p = np.abs(rib(p / np.repeat([3, 6, 6, 6, 6, 6, 6], len(thin_.f))[:, None])) * 1800
    told(f"{name} is thinned along its edges", 2900 < len(thin_.f) <= 3000 and open_(thin_) == 0 and np.quantile(p, .99) < .12 and p.max() < .5, f"{len(thin_.f)}: {np.quantile(p, .99):.3f} mm off, at most {p.max():.2f}, {open_(thin_)} edges open")
# A long spike beside small blocks is cut across, though its longest triangles end in its tip; a rough skin is not cut into crumbs, and what still is says so.
def boxes(n):
    c = np.array([[x, y, z] for x in (0, 1) for y in (0, 1) for z in (0, 1)]) * .006
    f = np.array([[0, 1, 3], [0, 3, 2], [4, 6, 7], [4, 7, 5], [0, 4, 5], [0, 5, 1], [2, 3, 7], [2, 7, 6], [0, 2, 6], [0, 6, 4], [1, 5, 7], [1, 7, 3]])
    return np.concatenate([c + [.1 + .02 * i, 0, 0] for i in range(n)]), np.concatenate([f + 8 * i for i in range(n)])
z = np.repeat([0, .05, .1, .15, .2, .27], 4)[:, None]
spike = np.r_[np.tile([[.02, 0], [0, .02], [-.02, 0], [0, -.02]], (6, 1)) * (1 - z / .6), [[0, 0], [0, 0]]]
spike = np.c_[spike, np.r_[z[:, 0], .6, 0]]
f = [t for i in range(4) for j in [(i + 1) % 4] for t in [x for r in range(0, 20, 4) for x in ([r + i, r + j, r + 4 + j], [r + i, r + 4 + j, r + 4 + i])] + [[20 + i, 20 + j, 24], [j, i, 25]]]
v, g = boxes(8)
long_ = ra.Mesh(np.r_[spike, v], np.r_[f, g + 26]).unwrap(1024)
told("a long piece is cut across", long_.told["px_per_m"] > 2900, str(long_.told))
def coarse(p):
    q = p * 40
    return np.linalg.norm(p, axis=1) - .1 - .012 * np.sin(q[:, 0] * 2 + np.sin(q[:, 1] * 3)) * np.sin(q[:, 1] * 2.3 + q[:, 2]) * np.sin(q[:, 2] * 2.7 + np.cos(q[:, 0] * 2))
coarse_ = ra.surface(coarse, (-.13,) * 3, (.13,) * 3, .002).fewer(tris=5000).unwrap(1024)
told("a rough skin lies in few pieces", coarse_.told["pieces"] < 50 and coarse_.told["stretch"] < 1.25 and "wrong" not in coarse_.told, str(coarse_.told))
def knurled(n, high):
    """A plate of small pyramids, which turns by more than 50 degrees and less than 90 at each of its edges."""
    x, y = np.meshgrid(np.arange(n), np.arange(n), indexing="ij")
    a, even = (np.arange(n - 1)[:, None] * n + np.arange(n - 1)).ravel(), np.add.outer(np.arange(n - 1), np.arange(n - 1)).ravel() % 2 == 0
    v = np.stack([x, y, high * ((x % 2 == 0) & (y % 2 == 0))], -1).reshape(-1, 3) * .002
    return ra.Mesh(v, np.r_[np.c_[a, a + n, a + n + 1][even], np.c_[a, a + n + 1, a + 1][even], np.c_[a, a + n, a + 1][~even], np.c_[a + n, a + n + 1, a + 1][~even]])
torn = knurled(61, .8).unwrap(1024)
soft_torn = knurled(61, .8).normals(sharp=90).unwrap(1024)
told("one cut into crumbs says so, and what it costs", "crumbs" in str(torn.told.get("wrong")) and "sharp=90" in str(torn.told["wrong"]), str(torn.told)[:400])
told("and that is so", soft_torn.told["px_per_m"] > 1.15 * torn.told["px_per_m"] and "wrong" not in soft_torn.told, str(soft_torn.told)[:300])
torn = ball()
torn = ra.Mesh(torn.v * (1 + .1 * np.random.default_rng(2).standard_normal(len(torn.v))[:, None]), torn.f).unwrap(1024)
told("crumbs that cost next to nothing are not told", torn.told["pieces"] > 500 and "wrong" not in torn.told, str(torn.told)[:300])
sewn = whole_.fewer(tris=20000).unwrap(1024)
sewn_ = sewn.fewer(tris=6000)
def flat(m):
    a, b = m.uv[:, 1] - m.uv[:, 0], m.uv[:, 2] - m.uv[:, 0]
    return np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]).sum()
told("and none across a seam", abs(flat(sewn_) / flat(sewn) - 1) < .06, f"{flat(sewn_)} for {flat(sewn)}")

# Fur of two hues on a body with bones: it goes with them, its colours are where they were said, and nothing is said against sound fur.
egg_ = ball(40, size=(.06, .12, .06), mat="Skin")
egg_.looks = {"Skin": {"color": "#5a4030", "rough": .7}}
egg_ = egg_.rig()
hue = np.where(egg_.v[:, 1:2] > 0, np.uint8([[200, 140, 70]]), np.uint8([[50, 34, 26]]))
fur = egg_.strands("fur", length=.012, lie=np.tile([0, 1, .2], (len(egg_.v), 1)), root=hue, tip=hue, tris=40000)
(egg_ + fur).write("furred.glb")
said = [x for x in ra.ask("check", path="furred.glb")["shape"].get("findings", ()) if "Fur" in x]
told("fur has the body's bones and check nothing against it", fur.bones is not None and not said and not fur.told.get("wrong"), f"{said} {fur.told}"[:600])
# Nor when it moves, whatever its stuff is called: no wall and no seam of it is seen, and its strips have no rims that ought to meet.
PARTS = np.array([(0, 0, .3, .08, .22, .09), (0, -.24, .4, .055, .08, .055), (0, -.2, .33, .05, .07, .07), (0, .3, .3, .035, .14, .035)] + [(x, y, .13, a, b, .14) for y, a, b in ((-.13, .022, .025), (.14, .025, .03)) for x in (.05, -.05)])
def animal(p):
    return np.minimum.reduce([(np.linalg.norm((p - q[:3]) / q[3:], axis=1) - 1) * q[3:].min() for q in PARTS])
beast_ = ra.surface(animal, (-.12, -.36, -.03), (.12, .48, .5), .006, mat="Skin").fewer(tris=9000).unwrap(1024).rig()
dice = np.random.default_rng(4)
bend = np.zeros((31, len(beast_.bones), 3), np.float32)
bend[:, 1:] = np.sin(np.linspace(0, 2 * np.pi, 31))[:, None, None] * dice.uniform(-14, 14, (1, len(beast_.bones) - 1, 3))
said = []
for name, long_, many_ in (("Fur", .02, 40000), ("Coat", .012, 16000)):
    coat = beast_.strands("fur", name, length=np.where(beast_.v[:, 2] > .08, long_, long_ * .3), lie=np.tile([0, 1, -.2], (len(beast_.v), 1)), tris=many_)
    (beast_ + coat).write("SK_coat.glb", clips={"Walk": {"turn": bend, "fps": 30, "loop": True}})
    a = ra.ask("check", path="SK_coat.glb")
    said += [x for p in (a, a["shape"], *a.get("clips", ())) for x in p.get("findings", ()) if name in str(x)]
told("nor against a coat that moves", not said, str(said)[:400])
# Where a coat ends the skin has its colour before the first hair stands; far from it nothing is touched, and without pictures it is said.
half_l = np.where(egg_.v[:, 1] > 0, .012, 0)
ends_ = egg_.strands("fur", length=half_l, root="#c08040", tip="#c08040", tris=9000)
try:
    egg_.undercoat(ends_)
    told("undercoat() without uv is refused", False, "")
except ra.Wrong as e:
    told("undercoat() without uv is refused", "uv" in str(e), str(e))
skin_ = egg_.unwrap(256)
painted_ = skin_.undercoat(ends_)
b_ = skin_.bake(size=len(painted_.looks["Skin"]["color"]), want="p face")
p_, c_ = b_["p"][b_["face"] >= 0], painted_.looks["Skin"]["color"].astype(int)[b_["face"] >= 0]
told("undercoat() paints under the hair and not far from it", np.abs(c_[p_[:, 1] < -.05] - [0x5a, 0x40, 0x30]).max() <= 1 and c_[p_[:, 1] > .03][:, 0].mean() > 120 and isinstance(skin_.looks["Skin"]["color"], str), str((c_[p_[:, 1] < -.05].mean(0), c_[p_[:, 1] > .03].mean(0))))
# A colour of whole numbers stays that colour: it was taken for 0 to 1, and the skin came out white.
skin_.looks = {"Skin": {"color": (90, 64, 48), "rough": .7}}
told("undercoat() leaves a skin of whole numbers its colour", np.abs(skin_.undercoat(ends_).looks["Skin"]["color"].astype(int)[b_["face"] >= 0][p_[:, 1] < -.05] - [90, 64, 48]).max() <= 1, "")
# Between the strips of a coat there is wool and not bare skin, among its triangles: single ones, each by itself. What is thin as it was said has none, nor a head's hair (some 50 are single hairs).
def woolly(x):
    i, n = np.unique(x.f, return_counts=True)
    many = np.zeros(int(x.f.max()) + 1, int); many[i] = n
    return int((many[x.f] == 1).all(1).sum())
full_ = egg_.strands("fur", length=.012, tris=20000)
told("a short coat has wool under it", woolly(full_) > 600 and len(full_.f) <= 20000, f"{woolly(full_)} of {len(full_.f)}")
told("a thin coat has none, nor hair", max(few_ := [woolly(egg_.strands(k, length=.012, tris=20000, **o)) for k, o in (("fur", {"density": .4}), ("hair", {}))]) < 100, str(few_))
around_ = egg_.v[np.random.default_rng(3).permutation(len(egg_.v))[:400]]
out_ = around_ / np.linalg.norm(around_, axis=1, keepdims=True)
tufts_ = egg_.strands("fur", locks=np.float32(np.stack([around_ + out_ * .012 * np.sin(t * 2) + np.array([0, .04, 0]) * t for t in np.linspace(0, 1, 8)], 1)), lock=.01, tris=20000)
told("between drawn locks there is wool as well", woolly(tufts_) > 150 and len(tufts_.f) <= 20000, f"{woolly(tufts_)} of {len(tufts_.f)}")
# Long ones are looked into from near, and wool between them is a board: there is none.
trailing_ = egg_.strands("fur", locks=np.float32(np.stack([around_ + out_ * .012 * np.sin(t * 2) + np.array([0, .12, 0]) * t for t in np.linspace(0, 1, 8)], 1)), lock=.01, tris=20000)
told("between long ones there is none", woolly(trailing_) < 100, str(woolly(trailing_)))
# A hair is some pixels wide on its picture, or it is a flat ribbon from near, and its end is dots: 12 and 16 of them a millimetre across were those.
def fine(x):
    uv, e = x.uv * len(x.looks["Fur"]["color"]), x.v[x.f[:, 1:]] - x.v[x.f[:, :1]]
    a, l = uv[:, 1:] - uv[:, :1], np.linalg.norm(e[:, 0], axis=1)
    ex = e[:, 0] / np.maximum(l, 1e-12)[:, None]; u = (e[:, 1] * ex).sum(1); h = np.linalg.norm(e[:, 1] - ex * u[:, None], axis=1)
    k = np.minimum(l, h) > 2e-5
    flat_ = np.zeros((k.sum(), 2, 2)); flat_[:, 0, 0] = l[k]; flat_[:, 1, 0] = u[k]; flat_[:, 1, 1] = h[k]
    return np.median(np.linalg.svd(np.linalg.solve(flat_, a[k]), compute_uv=False)[:, 0]) / 1000
for what_, x, least_ in (("short fur", full_, 15), ("drawn locks", tufts_, 25)):
    told(f"a hair of {what_} has pixels across", fine(x) > least_, f"{fine(x):.1f} a mm")
# No end of it is seen: where it ends its picture has nothing, and inside it is shut, near and far. Far off, hairs of one triangle are still hairs and no ground.
def ended(x, picture):
    # It is the one sheet that hangs together, by where its points are.
    p = np.unique((x.v[x.f].reshape(-1, 3) * 1e6).round().astype(int), axis=0, return_inverse=True)[1].reshape(-1, 3)
    of, was = np.arange(p.max() + 1), None
    while was is None or (of != was).any():
        was = of.copy()
        np.minimum.at(of, p, of[p].min(1, keepdims=True))
    w = np.flatnonzero(np.bincount(of[p[:, 0]])[of[p[:, 0]]] > 50)
    p = p[w]
    e, back, n = np.unique(np.sort(np.stack([p, np.roll(p, -1, 1)], 2).reshape(-1, 2), 1), axis=0, return_inverse=True, return_counts=True)
    at_end = np.isin(p, e[n == 1])
    def there(uv): return picture[np.clip(((1 - uv[..., 1]) * len(picture)).astype(int), 0, len(picture) - 1), np.clip((uv[..., 0] * len(picture)).astype(int), 0, len(picture) - 1), 3] > 92
    uv, r = x.uv[w], np.random.default_rng(2).dirichlet((1, 1, 1), (len(w), 20))
    inside = ~at_end.any(1)
    return len(w), at_end.any(1).sum(), there(uv[at_end]).mean(), there(np.einsum("nkc,ncj->nkj", r[inside], uv[inside])).mean()
half_ = egg_.strands("fur", length=np.where(egg_.v[:, 1] < 0, .012, 0).astype(np.float32), tris=20000)
# Nor is there dust where it ends: between a bare point and a furred one a hair has a length, and is no dot.
ends_h = egg_.strands("fur", length=np.where(egg_.v[:, 1] < 0, .012, 0).astype(np.float32), tris=20000, real=True).hairs[0]
first_ = np.r_[0, np.cumsum(ends_h["hair_many"].astype(int))[:-1]]
short_h = np.add.reduceat(np.r_[np.linalg.norm(np.diff(ends_h["hair_at"], axis=0), axis=1), 0] * ~np.isin(np.arange(len(ends_h["hair_at"])), first_[1:] - 1), first_)
told("no hair at the end of a coat is a dot", (short_h < .0008).mean() < .0005, f"{(short_h < .0008).mean():.4f} under .8 mm, the shortest {short_h.min() * 1000:.2f} mm")
kept_ = half_.looks["Fur"]["color"]
levels_ = [half_] + [ra.read(x) for x in half_.write("half.glb", far=[.4, .12]) if "_LOD" in x]
for i, x in enumerate(levels_):
    n_, ends_n, bare_, shut_ = ended(x, kept_)
    told(f"the wool runs out at its end and is shut inside, level {i}", n_ > 50 and ends_n > 5 and bare_ < .05 and shut_ > (.9 if i == 0 else .97), f"{n_} triangles, {ends_n} at its end, {bare_:.2f} there at the end, {shut_:.2f} inside")
# Each hair by itself, beside the .glb: all that were asked for, as wide and of the hue that was said, and waving is no shorter.
near_ = {"length": .02, "lie": np.tile([0, 1, -.2], (len(beast_.v), 1)), "wide": 1e-4, "root": "#808080", "tip": "#808080", "strands": 250000, "tris": 40000, "vary": 0}
def bent(h):
    end = np.cumsum(h["hair_many"].ravel()).astype(int)
    step = np.linalg.norm(np.diff(h["hair_at"], axis=0), axis=1)
    step[end[:-1] - 1] = 0
    along = np.add.reduceat(step, np.r_[0, end[:-1]][:len(end)])
    return along, np.linalg.norm(h["hair_at"][end - 1] - h["hair_at"][np.r_[0, end[:-1]]], axis=1) / along
still, waved = (beast_.strands("fur", **near_, curl=c, **k, real=True).hairs[0] for c, k in ((0, {}), (.5, {"wave": .01})))
(a_, b_), (c_, d_) = bent(still), bent(waved)
told("every real hair is there", len(still["hair_many"]) == len(waved["hair_many"]) == 250000, f"{len(still['hair_many'])}")
told("as wide as was said", still["hair_wide"].max() <= 1.62e-4 and .6e-4 < still["hair_wide"].mean() < 1.1e-4, str(still["hair_wide"].max()))
told("in the hue that was said", np.abs(still["hair_color"] - .2159).max() < .02, str(still["hair_color"].min(0)) + str(still["hair_color"].max(0)))
told("a wave bends hair and leaves its length", abs(c_.mean() / a_.mean() - 1) < .1 and d_.mean() < b_.mean() - .05, f"{a_.mean():.4f} {c_.mean():.4f} {b_.mean():.3f} {d_.mean():.3f}")
from_ = beast_.v[[5, 60, 200]]
lines_ = np.linspace(from_, from_ + [.1, 0, .02], 6, axis=1)
whisk = beast_.strands("fur", "Whiskers", lines=lines_, wide=np.full(3, 3e-4), real=True)
w_ = whisk.hairs[0]
told("drawn lines are the hairs", len(w_["hair_many"]) == 3 and np.abs(w_["hair_at"][np.r_[0, np.cumsum(w_["hair_many"].ravel())[:-1]].astype(int)] - lines_[:, 0]).max() < 1e-5, str(w_["hair_many"].ravel()))
# Long hair by drawn locks: every lock filled about its own line, hairs and strips of the same ones, none in the skin.
# A coat by numbers: rings where they are asked for, straight beside them, drawn together as said; what is right says nothing, too thin a one does.
half_ = beast_.v[:, 0] > 0
wool_ = beast_.strands("fur", length=.025, lie=beast_.v / np.linalg.norm(beast_.v, axis=1, keepdims=True), curl=np.where(half_, 1., 0.), clump=np.where(half_, .9, .45), strands=60000, tris=60000, real=True)
h_ = wool_.hairs[0]
(_, e_), f_ = bent(h_), h_["hair_at"][np.r_[0, np.cumsum(h_["hair_many"].ravel())[:-1]].astype(int)][:, 0]
told("rings are rings and silk is straight", e_[f_ > .01].mean() < .65 and e_[f_ < -.01].mean() > .8, f"{e_[f_ > .01].mean():.2f} {e_[f_ < -.01].mean():.2f}")
told("a coat that is right says nothing", not wool_.told.get("wrong") and 30000 < len(wool_.f) <= 60000, f"{len(wool_.f)} {wool_.told}")
told("bare skin between thin hairs is said, and how many hide it", "strands=" in str(thin_ := beast_.strands("fur", length=.01, wide=6e-5, strands=3000, tris=20000).told.get("wrong")) and "skin shows" in str(thin_), str(thin_))
again_ = np.float32(np.split(h_["hair_at"], np.cumsum(h_["hair_many"].ravel())[:-1].astype(int)))[:30000]
many_ = beast_.strands("fur", lines=again_, root="#808080", tris=30000, real=True)
told("more drawn hairs than each could be a strip are all there", len(many_.hairs[0]["hair_many"]) == 30000 and np.abs(many_.hairs[0]["hair_at"][0] - again_[0, 0]).max() < 1e-5 and 15000 < len(many_.f) <= 30000, f"{len(many_.f)} {many_.told}")
at_ = beast_.v[::9]
out_ = at_ / np.linalg.norm(at_, axis=1, keepdims=True)
locks_ = np.stack([at_ + out_ * .02 * t + np.float32([0, 0, -.06]) * t * t for t in np.linspace(0, 1, 7)], 1)
head_ = {"length": np.where(beast_.v[:, 2] > .4, .012, 0), "lie": np.tile([0, 1, .4], (len(beast_.v), 1)), "root": "#30221a", "tip": "#503c30", "tris": 12000}
crop_ = beast_.strands("hair", "Hair", **head_, density=np.clip((beast_.v[:, 2] - .4) / .02, 0, 1), other="#a8a198", often=.3, real=True)
told("hair of a head by numbers", 9000 < len(crop_.f) <= 12000 and crop_.told["strands"] > 2000 and "wrong" not in crop_.told and len(crop_.hairs) == 1, str((len(crop_.f), crop_.told)))
told("grey is hair by hair", .2 < (crop_.hairs[0]["hair_color"].reshape(-1, 3).max(1) > .2).mean() < .4, str((crop_.hairs[0]["hair_color"].reshape(-1, 3).max(1) > .2).mean()))
stubble_ = beast_.strands("hair", "Stubble", **{**head_, "length": .0017, "strands": 3000})
told("few and short ones stand each alone", len(stubble_.f) == stubble_.told["strands"] == 3000, str((len(stubble_.f), stubble_.told)))
drawn_h = beast_.strands("hair", "Hair", lines=np.float32(again_), root="#808080", tris=30000)
told("hair takes lines as fur does", drawn_h.told["strands"] == len(again_) and len(drawn_h.f) <= 30000, str(drawn_h.told))
for by_, says_ in (({"kind": "hair", "lines": np.zeros((300, 4, 3)), "reach": .02}, "the hairs themselves"), ({"kind": "hair", "length": .01, "often": .3}, "other="), ({"length": .01, "wide": np.full(77, 1e-4)}, "one for each of the")):
    try:
        beast_.strands(**by_)
        told("what strands() cannot have is refused", False, says_)
    except ra.Wrong as e:
        told("what strands() cannot have is refused", says_ in str(e), str(e))
for x_ in (np.full(5000, 1e-4).tolist(), [True] * 5000):
    try:
        beast_.comb("fur", .02, wide=x_)
        told("a list for a number is refused", False, "")
    except ra.Wrong as e:
        told("and said in some lines", len(str(e)) < 1700, str(len(str(e))))
mane_ = beast_.strands("fur", "Mane", locks=locks_, lock=.012, root="#402010", tip="#e0d0b0", curl=.3, strands=30000, tris=9000, real=True)
m_ = mane_.hairs[0]
first_ = np.r_[0, np.cumsum(m_["hair_many"].ravel())[:-1]].astype(int)
last_ = np.cumsum(m_["hair_many"].ravel()).astype(int) - 1
told("locks hold the hairs asked for", abs(len(m_["hair_many"]) - 30000) < 30, str(len(m_["hair_many"])))
told("a lock's hairs begin about its root", np.sqrt(((m_["hair_at"][first_][::50, None] - at_[None]) ** 2).sum(-1)).min(1).max() < .012, "")
told("and are lighter at their tips, as said", m_["hair_color"][last_].mean() > 3 * m_["hair_color"][first_].mean(), "")
told("its strips keep to their triangles", 2000 < len(mane_.f) <= 9000 and not mane_.told.get("wrong"), f"{len(mane_.f)} {mane_.told}")
told("too few hairs for the locks is said", "a lock" in str(beast_.strands("fur", locks=locks_, strands=len(locks_) * 2, tris=9000, real=True).told.get("wrong")), "")
# The same as one body: lines side by side, and a tail.
top_ = beast_.v[beast_.v[:, 2].argmax()]
fan_ = np.stack([[top_ + [np.cos(a) * r, np.sin(a) * r, .01 - 8 * r * r] for r in np.linspace(.02, .1, 8)] for a in np.linspace(.4, 2.4, 12)])
tail_ = ra.tress(np.float32([top_ + [0, -.012 * k, .01 - .001 * k * k] for k in range(9)]), wide=np.r_[np.linspace(.01, .03, 5), np.linspace(.025, .004, 4)])
told("a tress is closed", tail_.shape == (11, 9, 3) and off(tail_[0], tail_[-1]) == 0, str(tail_.shape))
body_ = beast_.strands("fur", "Mane", sheets=[fan_, tail_], root="#402010", tip=["#e0d0b0", np.tile(np.uint8([90, 60, 30]), (11, 1))], ends=[1, 0], tris=9000, strands=2000, real=True)
told("bodies of lines keep to their triangles and say nothing", 7000 < len(body_.f) <= 9000 and not body_.told.get("wrong") and len(body_.hairs[0]["hair_many"]) == 2000, f"{len(body_.f)} {body_.told}")
told("and lie about their lines", np.sqrt(((body_.v[::7, None] - np.concatenate([fan_.reshape(-1, 3), tail_.reshape(-1, 3)])[None]) ** 2).sum(-1)).min(1).max() < .03, "")
told("a line drawn from its tip is said", "runs against" in str(beast_.strands("fur", sheets=[np.where(np.arange(12)[:, None, None] == 5, fan_[:, ::-1], fan_)], tris=5000).told.get("wrong")), "")
told("too few triangles for them are said", "are few for it" in str(beast_.strands("fur", sheets=[fan_, tail_] * 3, tris=300).told.get("wrong")), "")
# No two hairs throw the light back from the same place, and what light finds on them is wide across and narrow along: a band that wanders. The next one reads it as it was.
for what_, x_, n_ in (("fur", mane_, "Mane"), ("a person's", crop_, "Hair"), ("combed", body_, "Mane")):
    up_ = x_.looks[n_]["normal"][..., 1][x_.looks[n_]["color"][..., 3] > 128].astype(float)
    told("hairs have each a light of their own, " + what_, up_.std() > 6 and abs(up_.mean() - 128) < 6, f"{up_.std():.1f} {up_.mean():.1f}")
by_ = open(mane_.write("lit.glb")[0] if isinstance(mane_.write("lit.glb"), (list, tuple)) else "lit.glb", "rb").read()
told("and the file says how it lies", '"KHR_materials_anisotropy"' in by_[:200000].decode("latin1") and ra.read("lit.glb").looks["Mane"]["strips"] == mane_.looks["Mane"]["strips"], "")
# A white light off a hair's face and one in its own colour: all of it white was a grey film over a brown coat.
two_ = next(m for m in json.loads(by_[20:20 + int.from_bytes(by_[12:16], "little")])["materials"] if m["name"] == "Mane")["extensions"]
hue_, own_ = two_.get("KHR_materials_specular", {}).get("specularColorFactor", [1, 1, 1]), mane_.looks["Mane"]["color"][..., :3][mane_.looks["Mane"]["color"][..., 3] > 128].astype(float).mean(0)
told("and that it has two lights, one in its own colour", max(hue_) == 1 and min(hue_) < .9 and np.argsort(hue_).tolist() == np.argsort(own_).tolist() and two_["KHR_materials_clearcoat"]["clearcoatNormalTexture"]["index"] >= 0, str((two_, own_)))
told("read again neither is a lacquer", not {"coat", "ior", "sheen"} & set(ra.read("lit.glb").looks["Mane"]), str([k for k in ra.read("lit.glb").looks["Mane"]]))
ra.read("lit.glb").write("lit2.glb")
again_ = open("lit2.glb", "rb").read()
told("and written again it has both", next(m for m in json.loads(again_[20:20 + int.from_bytes(again_[12:16], "little")])["materials"] if m["name"] == "Mane")["extensions"] == two_, "")
# One number rules how hair shines, and what the maker says of its light rules over that: a dry dark coat of rough .8 shone white like frost, and coat=0 was not heard.
def lit_(**said):
    x = mane_.copy()
    x.looks = {"Mane": {**mane_.looks["Mane"], **said}}
    x.write("lit3.glb")
    b = open("lit3.glb", "rb").read()
    e = next(m for m in json.loads(b[20:20 + int.from_bytes(b[12:16], "little")])["materials"] if m["name"] == "Mane")["extensions"]
    c = e.get("KHR_materials_clearcoat", {})
    return [c.get("clearcoatFactor", 0), c.get("clearcoatRoughnessFactor"), e.get("KHR_materials_ior", {}).get("ior"), e["KHR_materials_specular"]["specularFactor"]], ra.read("lit3.glb").looks["Mane"]
grey_ = np.ones(mane_.looks["Mane"]["color"].shape[:2], np.float32)
told("groomed hair shines as it did", np.allclose(lit_(rough=.5)[0], [.25, .28, 1.9, .38]), str(lit_(rough=.5)[0]))
told("nor do rough roots under it make it dry", np.allclose(lit_(rough=np.where(np.arange(grey_.shape[1]) % 9 < 5, .9, .47).astype(np.float32) * grey_)[0], [.25, .28, 1.9, .38]), "")
told("dry hair has next to no white light, and dusty none", lit_(rough=grey_ * .8)[0][0] < .06 and lit_(rough=.8)[0][1] > .5 and lit_(rough=.8)[0][3] < .25 and lit_(rough=.9)[0][0] == 0, str([lit_(rough=x)[0] for x in (.8, .9)]))
told("and sleek hair a narrower one", lit_(rough=.25)[0][0] == .25 and lit_(rough=.25)[0][1] < .2, str(lit_(rough=.25)[0]))
for said_ in ({"coat": 0}, {"coat": .6, "coat_rough": .1}, {"ior": 1.5}, {"specular": .1}, {"coat": 0, "ior": 1.45, "specular": .5, "rough": .7}):
    got_, back_ = lit_(**said_)
    told(f"what the maker says of its light is so, and read again still said: {said_}", all(abs(got_[["coat", "coat_rough", "ior", "specular"].index(k)] - x) < 1e-3 and abs(back_.get(k, 9) - x) < 1e-3 for k, x in said_.items() if k != "rough") and not {"coat", "coat_rough", "ior", "specular"} & set(back_) - set(said_), str((got_, {k: x for k, x in back_.items() if np.ndim(x) == 0})))
told("by rough alone nothing more is said of it read again", not {"coat", "coat_rough", "ior", "specular", "sheen"} & set(lit_(rough=.7)[1]), str(list(lit_(rough=.7)[1])))
# A bust that ends in a sharp edge, and a tail that hangs past it: what is nearest there looks anywhere, and the tail is not in it.
cone_ = np.float32([[r * np.cos(a), r * np.sin(a), s * .02 * (1 - r / .1)] for s in (1, -1) for r in (1e-4, .03, .06, .09, .1) for a in np.arange(48) * np.pi / 24])
ring_ = lambda b, i, j: [[b + j * 48 + i, b + (j + 1) * 48 + (i + 1) % 48, b + j * 48 + (i + 1) % 48], [b + j * 48 + i, b + (j + 1) * 48 + i, b + (j + 1) * 48 + (i + 1) % 48]]
cone_ = ra.Mesh(cone_, np.uint32([t if not b else t[::-1] for b in (0, 240) for j in range(4) for i in range(48) for t in ring_(b, i, j)]))
hangs_ = ra.tress(np.float32([[.1 + .004 * k, 0, .002 - .016 * k] for k in range(12)]), wide=np.full(12, .02))
hung_ = cone_.strands("fur", "Tail", sheets=[hangs_], tris=6000, root="#402010")
told("a tail below a sharp edge stays by its lines", np.sqrt(((hung_.v[:, None] - hangs_.reshape(-1, 3)[None]) ** 2).sum(-1)).min(1).max() < .02, "")
both_ = beast_ + beast_.strands("fur", **{**near_, "strands": 5000}, real=True) + whisk
names_ = both_.write("SK_real.glb", far=[.5])
told("written beside it once", [n for n in names_ if "Groom" in n] == ["SK_real_Groom.abc", "SK_real_Groom.json"] and json.load(open("SK_real_Groom.json"))["strands"] == 5003 and open("SK_real_Groom.abc", "rb").read(5) == b"Ogawa", str(names_))
by_ = open("SK_real.glb", "rb").read()
by_ = json.loads(by_[20:20 + int.from_bytes(by_[12:16], "little")])["materials"]
told("the file says which stuff is strips of hair, and how wide their picture is", [m.get("extras", {}).get("relay", {}).get("strips", 0) >= 256 for m in by_] == [bool(m.get("alphaMode") == "MASK") for m in by_] and any(m.get("alphaMode") == "MASK" for m in by_), str([(m["name"], m.get("extras")) for m in by_]))
by_ = open("SK_real.glb", "rb").read()
by_ = json.loads(by_[20:20 + int.from_bytes(by_[12:16], "little")])
strips_ = [n for n in by_["nodes"] if n.get("extras", {}).get("relay", {}).get("strips")]
told("its strips are a node of their own, on the same bones", [n["name"] for n in strips_] == ["SK_real_Strips"] and {by_["materials"][p["material"]]["name"] for p in by_["meshes"][strips_[0]["mesh"]]["primitives"]} == {"Fur", "Whiskers"} and ("skin" in strips_[0]) == ("skin" in by_["nodes"][0]) and by_["nodes"].index(strips_[0]) in by_["scenes"][0]["nodes"], str(by_["nodes"][-1]))
told("read again it still says so", any(x.get("strips", 0) >= 256 for x in ra.read("SK_real.glb").looks.values()), str({n: {k: v for k, v in x.items() if np.ndim(v) == 0} for n, x in ra.read("SK_real.glb").looks.items()}))
said_ = json.load(open("SK_real_Groom.json"))
told("the hair file says its size, and whose numbers it is by", said_["mb"] == round(os.path.getsize("SK_real_Groom.abc") / 1e6, 2) and all(g["own"] for g in said_["groups"]), str(said_)[:300])
told("strips alone write none", not any("Groom" in n for n in (beast_ + coat).write("SK_strips.glb")))
# Its pictures show the hairs themselves, written or not, and the strips where those are asked for. So few hairs are each a strip of its own: near to alike.
near_it = {"near": [0, 0, .06, .03], "size": 200}
seen_ = both_.view(**near_it)
of_ = str(both_.told.get("hair"))
strip_ = both_.view(hair="strips", **near_it)
told("view shows real hairs of what is not written yet", "5003 real hairs" in of_ and seen_.shape == strip_.shape and np.abs(seen_.astype(int) - strip_).mean() > .2, f"{of_} {np.abs(seen_.astype(int) - strip_).mean():.2f} from the strips")
told("and of a file", "5003 real hairs" in ra.ask("view", path="SK_real.glb", size=128)["hair"] and ra.ask("view", path="SK_real.glb", size=128, hair="strips")["hair"].startswith("strips, "))
# In a clip each goes with the skin it stands on, in every picture of the file; what is written anew is drawn anew.
bent_ = beast_.copy()
bent_.bones, bent_.joints = ra.Bones(["low", "high"], [-1, 0], [(0, 0, 0), (0, 0, 0)]), np.tile(np.uint16([0, 1, 0, 0]), (len(bent_.v), 1))
bent_.weights = np.stack([bent_.v[:, 2] <= 0, bent_.v[:, 2] > 0, bent_.v[:, 0] * 0, bent_.v[:, 0] * 0], 1).astype(np.float32)
turn_ = np.zeros((2, 2, 3), np.float32)
turn_[1, 1, 1] = 70
bent_ = bent_ + bent_.strands("fur", **{**near_, "strands": 5000}, real=True)
bent_.write("SK_bent.glb", clips={"Bend": {"turn": turn_, "fps": 1}})
at_ = [ra.ask("view", path="SK_bent.glb", size=128, clip="Bend", time=t, near=[0, 0, 0, .4]) for t in (0, 1)]
told("view shows them in a clip, where the skin has gone", all("5000 real hairs" in x["hair"] for x in at_) and np.abs(ra.picture(at_[0]["path"]) - ra.picture(at_[1]["path"])).mean() > .004, str(at_))
draw_ = lambda out: ra.ask("render", path="SK_bent.glb", of={"of": "SK_bent.glb", "clip": "Bend", "time": 1}, size=96, samples=4, out=out)
drawn_ = [draw_("bent0.png"), draw_("bent0.png")]
os.utime("SK_bent_Groom.abc", (1, 1))
drawn_.append(draw_("bent0.png"))
told("render draws them too, keeps the picture, and draws it anew once they are other ones", [x.get("strands") for x in drawn_] == [5000] * 3 and [bool(x.get("cached")) for x in drawn_] == [False, True, False], str(drawn_))
both_.look(show=["lit", "clay"])
told("look too", "5003 real hairs" in str(both_.told.get("hair")), str(both_.told))
told("nothing of it stays", not [n for n in os.listdir(ra._real(ra._FOLDER)) if "Groom" in n])
try:
    both_.view(hair="cards")
    told("another word for it is refused", False)
except ra.Wrong as e:
    told("another word for it is refused", "hair is real" in str(e), str(e))
body_.write("SK_again.glb")
beast_.write("SK_again.glb")
told("written again without hairs, those of before go", not os.path.exists("SK_again_Groom.abc") and not os.path.exists("SK_again_Groom.json"))
with open("SK_again_Groom.json", "w") as f:
    f.write('{"strips": ["Fur"]}')
beast_.write("SK_again.glb")
told("but not a maker's own", os.path.exists("SK_again_Groom.json"))

# Drawn to the outline of a photograph whose camera match keeps.
as_shown = ball(80, size=(.07, .05, .08))
as_shown.write("shown.glb")
photo = ra.ask("render", path="shown.glb", light="studio", camera={"turn": 0, "tilt": 0}, size=[500, 500], samples=8, gpu=False)["path"]
ra.ask("match", path="shown.glb", reference=photo)
name = os.path.splitext(os.path.basename(photo))[0]
drawn = ball(80, size=(.06, .05, .08)).drawn_to(name)
told("drawn_to a photograph", abs(np.ptp(drawn.v[:, 0]) - .14) < .002 and abs(np.ptp(drawn.v[:, 2]) - .16) < .002, f"{np.ptp(drawn.v, axis=0).round(4)} {drawn.told}")
# What the photo shows of its own mesh: the thing's pixels are where its places are said to be, its back is hidden, its rim is seen askew.
taken = ra.picture(photo)[..., :3].astype(int)
on = as_shown.on_photo(name, as_shown.v)
dark = np.abs(taken - taken[3, 3]).sum(-1) > 24
seen = on[:, 2] > .3
at_ = on[seen][:, 1].astype(int), on[seen][:, 0].astype(int)
told("on_photo puts places where the photo has them", seen[as_shown.v[:, 1] < -.03].all() and (on[as_shown.v[:, 1] > .01][:, 2] == 0).all() and dark[at_].mean() > .97
     and abs(np.ptp(on[seen][:, 0]) / np.ptp(np.nonzero(dark)[1]) - .97) < .05 and on[:, 2].max() > .99, f"front {seen[as_shown.v[:, 1] < -.03].mean()}, back {on[as_shown.v[:, 1] > .01][:, 2].max()}, most {on[:, 2].max()}, {seen.sum()} seen, {dark[at_].mean()} on it, {np.ptp(on[seen][:, 0])} wide of {np.ptp(np.nonzero(dark)[1])}")

# Places a hair outside the picture are a computation's, not a mistake; what is truly outside is told with its stuff, how far and where.
plate = ra.Mesh(np.float32([[0, 0, 0], [1, 0, 0], [1, 1, 0], [0, 1, 0]]), [[0, 1, 2], [0, 2, 3]], uv=np.float32([[0, 0], [1, 0], [1, 1], [0, 1]]), mat="Tin")
plate.uv = plate.uv * np.float32(1.0006)
told("a uv a hair over 1 is baked on", plate.bake(size=1024, want="mask")["mask"].min() > 0)
plate.uv = plate.uv * np.float32(1.2)
try:
    plate.bake(size=1024, want="mask")
    told("one far out is refused", False)
except ra.Wrong as e:
    told("one far out is refused, and says where", "of Tin" in str(e) and "0.2" in str(e) and "2 of its 2" in str(e), str(e))
heavy_ = ball(300, size=(.3, .3, .3), at=(0, 0, .3), mat="Tin")
told("180,000 triangles of one's own are no fault", len(heavy_.f) > 125000 and not [x for x in heavy_.check() if "budget" in x], f"{len(heavy_.f)} {heavy_.check()[:3]}")

# A leaf card's shadow is that of what is left of it, in the quick picture as in the finished one: of a file, and of a recipe.
def shade(cut):
    """How many pixels of a white floor are dark under a white card that is there where cut is 1."""
    floor = ra.solid.box((1, 1, .02), at=(0, 0, -.01), mat="Floor")
    card = ra.Mesh(np.float32([[-.3, -.3, .3], [.3, -.3, .3], [.3, .3, .3], [-.3, .3, .3]]), [[0, 1, 2], [0, 2, 3]], uv=np.float32([[0, 0], [1, 0], [1, 1], [0, 1]]), mat="Leaf")
    both = ra.Mesh(floor.v, floor.f, mat="Floor") + card
    look = np.full((64, 64, 4), 255, np.uint8)
    look[..., 3] = cut
    seen = both.view("3/4", {"Floor": {"color": "#ffffff"}, "Leaf": {"color": look, "cut": .5, "two_sided": True}}, size=400).astype(int)
    top = seen[40:, :].max(2)
    return ((top > 90) & (top < 225)).sum()


half_cut = np.zeros((64, 64), np.uint8)
half_cut[:, ::4] = half_cut[:, 1::4] = 255
none, part, whole = shade(0), shade(half_cut), shade(255)
told("a card that is cut away throws no shadow, one half there about half", whole - none > 1500 and .3 < (part - none) / (whole - none) < .8, f"dark pixels: none {none}, half {part}, whole {whole}")
open("leaf.star", "w").write("""for name, there in [("SM_None", 0), ("SM_All", 1)]:
    a = Asset(name)
    a.box((1, 1, .02), at=(0, 0, -.01), mat="Floor")
    a.box((.6, .6, .002), at=(0, 0, .3), mat="Leaf")
    a.texture({"Floor": tex.like("plaster", color="#ffffff"), "Leaf": [tex.layer(color="#ffffff", alpha=there)]}, size=256).done(collide="none")
""")
dark = [(lambda p: ((p > 90) & (p < 200)).sum())(ra.picture(ra.ask("view", recipe="leaf.star", asset=n)["path"])[..., :3].astype(int).max(2)) for n in ("SM_None", "SM_All")]
told("nor in a recipe's picture", dark[1] - dark[0] > 1500, f"dark pixels: {dark}")

# look says what is wrong, view shows; the last picture is kept beside; an .npz is as good as a .glb.
open_ = ra.solid.box((.3, .2, .1), at=(0, 0, .05), mat="Tin")
open_ = ra.Mesh(open_.v, open_.f[:-1], mat="Tin")
sheet = open_.look("3/4", near=[.1, -.1, .05, .1], size=[.3, .2, .5])
said = str(open_.told.get("wrong"))
told("look has a hole and a wrong size in words", "hole" in said and "0.5" in said and sheet.ndim == 3 and "SM_in" not in said, said[:160])
left = [x for d in ("look", "snap", "door") for x in os.listdir(f".relay-art/{d}") if "SM_in" in x]
told("and leaves nothing of a mesh without a name", not left, left[:3])
first = open_.look(name="SM_Tin")
open_.v = open_.v * np.float32([1, 1, 1.2])
again = open_.look(name="SM_Tin", before=True)
told("with a name the last look lies beside", again.shape != first.shape and "first version" not in str(open_.told.get("before")), f"{first.shape} {again.shape} {open_.told.get('before')}")
near, far_ = (open_.view("3/4", near=[0, 0, .1, w], size=300) for w in (.05, 1))
told("view's near= takes how wide, as look's", off(near, far_) > 40 and "0.05 m" not in str(open_.told["near"]) and "1 m" in str(open_.told["near"]), open_.told["near"])
colours = np.where(open_.v[:, :1] > 0, np.uint8([[200, 40, 30]]), np.uint8([[30, 60, 200]]))
np.savez("tin.npz", v=open_.v, f=open_.f, c=colours)
a, b = ra.ask("view", path="tin.npz"), ra.ask("check", path="tin.npz")
red = ra.picture(a["path"])[..., :3].astype(int)
told("view and check read an .npz, its colours as a screen has them", a["tris"] == len(open_.f) and "tris" in b["is"] and not [x for x in b["findings"] if "normals" in x] and ((red[..., 0] > 150) & (red[..., 1] < 90)).sum() > 500, str(b)[:300])
told("so do look and render", ra.ask("look", path="tin.npz")["ok"] and ra.ask("render", path="tin.npz", draft=True, gpu=False)["ok"])
told("view keeps the picture it writes over", "before" not in a and ra.ask("view", path="tin.npz").get("before") is None)
np.savez("tin.npz", v=open_.v * 2, f=open_.f, c=255 - colours)
c = ra.ask("view", path="tin.npz")
told("under another name, and says which", c["path"] == a["path"] and off(ra.picture(c["before"])[..., :3], red) == 0, c)

# Faces and edges from Python.
top = ra.solid.box((.4, .4, .04), at=(0, 0, .4), mat="Oak")
stool = top.edit().inset("top", .05, name="seat").extrude("seat", by=-.01).bevel("sharp", .002).done()
told("edit() goes from Python, call after call", closed(stool) and stool.mats == ["Oak"] and len(stool.f) > 60 and top.edit().done().mats == ["Oak"], stool)

# What an engine finds in a file: sockets below the mesh's own node, for with hulls beside it Unreal drops every other; a bevelled doorway in as many hulls as
# it has walls, open, and each thing on it one of its own; a round that ends where it began, and says that it is one; far versions with the same face.
def beam(lo, hi):
    x = np.array([lo, hi], float)
    return ra.Mesh([[x[i & 1, 0], x[i >> 1 & 1, 1], x[i >> 2 & 1, 2]] for i in range(8)], [[0, 2, 1], [1, 2, 3], [4, 5, 6], [5, 7, 6], [0, 1, 4], [1, 5, 4], [2, 6, 3], [3, 6, 7], [0, 4, 2], [2, 4, 6], [1, 3, 5], [3, 7, 5]], mat="Oak")
def inside_of(path):
    with open(path, "rb") as f:
        b = f.read()
    return json.loads(b[20:20 + int.from_bytes(b[12:16], "little")])
way = beam((-.4, -.15, 0), (.4, .15, .9)).cut(beam((-.25, -.3, -.1), (.25, .3, .6))).bevel(.008) + ball(24, size=(.05, .05, .05), at=(.44, -.08, .7), mat="Oak")
way.write("way.glb", collide="mesh", sockets={"Grip": (.44, -.08, .7), "Top": ((0, 0, .9), (0, 0, 90))})
nodes = inside_of("way.glb")["nodes"]
told("sockets hang on the mesh", [nodes[i]["name"] for i in nodes[0].get("children", [])] == ["SOCKET_Grip", "SOCKET_Top"], str([(n["name"], n.get("children")) for n in nodes])[:300])
walls = [(h.v.min(0), h.v.max(0)) for h in way.collide("mesh")]
told("a bevelled doorway has a hull a wall", len(walls) == 4 and min((b - a).min() for a, b in walls) > .09, f"{len(walls)} hulls, the thinnest {min((b - a).min() for a, b in walls):.4f} m")
told("and stays open", not any((a < (.2, .1, .55)).all() and (b > (-.2, -.1, .05)).all() for a, b in walls), str(walls)[:300])
two_ = ball(24, mat="Skin").rig(at={"low": [(0, 0, -.08), (0, 0, 0)], "high": [(0, 0, 0), (0, 0, .08)]})
round_ = np.zeros((20, len(two_.bones), 3), np.float32)
round_[:, -1, 0] = 20 * np.sin(np.arange(20) / 20 * 2 * np.pi)
once = np.zeros_like(round_)
once[:, -1, 0] = np.arange(20)
grin = np.where(two_.v[:, 2:] > .03, [[0, -.01, 0]], 0)
two_.write("two.glb", far=[.5], clips={"Round": {"turn": round_, "loop": True}, "Closed": {"turn": np.concatenate([round_, round_[:1]]), "loop": True}, "Once": {"turn": once}, "Apart": {"turn": once, "loop": True}}, shapes={"grin": grin})
near_, far_ = inside_of("two.glb"), inside_of("two_LOD1.glb")
long_ = {a["name"]: (round(max(near_["accessors"][x["input"]]["max"][0] for x in a["samplers"]) * 30), a.get("extras", {}).get("loop")) for a in near_["animations"]}
told("a round is closed and said to be one", long_ == {"Round": (20, True), "Closed": (20, True), "Once": (19, None), "Apart": (19, True)}, str(long_))
moved = [abs(np.array(g["accessors"][g["meshes"][0]["primitives"][0].get("targets", [{"POSITION": 0}])[0]["POSITION"]]["max"])).max() for g in (near_, far_)]
told("a far version has the face's shapes", far_["meshes"][0].get("extras", {}).get("targetNames") == ["grin"] and abs(moved[0] - .01) < 1e-4 and abs(moved[1] - .01) < 1e-4, f"{far_['meshes'][0].get('extras')} {moved}")

# What is loose of clothes: a coarse cloth beside the file, held where it is held, each piece over what it lies on; and what cannot swing is told.
def tube(r, top=.05, foot=-.25, mat="Wool", around=64, down=40):
    t, z = np.meshgrid(np.arange(around) / around * 2 * np.pi, np.linspace(top, foot, down))
    wide = r + .1 * np.clip((top - z) / (top - foot), 0, 1)
    i = np.arange(around * (down - 1)).reshape(-1, around)
    a_, b_ = i.ravel(), np.roll(i, -1, 1).ravel()
    return ra.Mesh(np.stack([wide * np.cos(t), wide * np.sin(t), z], -1).reshape(-1, 3), np.concatenate([np.c_[a_, a_ + around, b_], np.c_[b_, a_ + around, b_ + around]]), mat=mat)
doll = ball(24, (.08, .08, .3)).rig()
skirt = tube(.1)
hung_ = skirt.hung(doll, whole=False, loose=skirt.v[:, 2] < 0)
s_ = hung_.sways[0]
free_ = s_["swing"] > 0
told("a skirt's coarse cloth", not hung_.told.get("wrong") and 100 < len(s_["v"]) < 700 and (free_ == (s_["v"][:, 2] < 0)).all() and np.corrcoef(s_["swing"][free_], s_["v"][free_, 2])[0, 1] < -.98 and .28 < s_["swing"].max() < .42, f"{len(s_['v'])} {s_['swing'].max():.3f} {hung_.told}")
q_ = s_["v"][s_["f"]]
long_ = np.linalg.norm(q_ - np.roll(q_, 1, 1), axis=2)
told("even, open above and below, and its front outward", np.percentile(long_, 95) < 2.2 * np.median(long_) and len(ra._pieces(ra._rims(s_["f"])[:, [0, 1, 1]], len(s_["v"]))) and (np.cross(q_[:, 1] - q_[:, 0], q_[:, 2] - q_[:, 0]) * q_.mean(1) * (1, 1, 0)).sum(1).min() > 0)
cape = tube(.13, mat="Wool")
purse = ra.solid.box((.03, .05, .06), bev=.005)
purse = ra.Mesh(purse.v + (.17, 0, -.03), purse.f, mat="Leather") + ra.Mesh(ra.solid.box((.004, .02, .05), bev=.001).v + (.17, 0, .02), ra.solid.box((.004, .02, .05), bev=.001).f, mat="Leather")
belt_ = tube(.105, .03, .01, "Leather")
all_ = cape.hung(doll, whole=False, loose=cape.v[:, 2] < .03) + belt_.hung(doll, whole=False) + purse.hung(doll, whole=False, loose=purse.v[:, 2] < .02, stiff=8) + hung_
files_ = all_.write("SK_doll.glb")
list_ = json.load(open("SK_doll_Swing.json"))
told("the outer over the inner, by where they hang", files_ == ["SK_doll.glb", "SK_doll_Swing.glb", "SK_doll_Swing.json"] and [x["layer"] for x in list_["pieces"]][::2] == [1, 0], str(list_["pieces"]))
told("what swings has a material of its own", [x["slots"] for x in list_["pieces"]] == [["Wool_2"], ["Leather_2"], ["Wool"]] or len({n for x in list_["pieces"] for n in x["slots"]} & {"Leather"}) == 0 and len({x["slots"][0] for x in list_["pieces"]}) == 3, str(list_["pieces"]))
told("a pouch and its strap hang as one", len(all_.sways[1]["v"]) < 20 and all_.sways[1]["swing"].max() > .03 and not (all_.sways[1]["swing"] == 0).all(), len(all_.sways[1]["v"]))
cloak_ = tube(.17, .28, -.3)
cloak_ = ra.Mesh(cloak_.v, cloak_.f[cloak_.v[cloak_.f][..., 0].max(1) < .1], mat="Felt")
bag_ = ra.Mesh(purse.v * [.3, 1, 1] + (.02, .12, 0), purse.f, mat="Leather")
both_ = [bag_.hung(doll, whole=False, loose=bag_.v[:, 2] < .02), cloak_.hung(doll, whole=False, loose=cloak_.v[:, 2] < .2)]
told("a cloak is over the pouch at its edge", ra._layers([x.sways[0] for x in both_]).tolist() == [0, 1], str(ra._layers([x.sways[0] for x in both_])))
back_ = ra.read("SK_doll_Swing.glb")
told("the coarse cloths in one file, on the same bones", back_.bones.names == doll.bones.names and back_.mats == [p[k] for k in ("sim", "far") for p in list_["pieces"]] and "says" not in str(back_.told) and off(np.sort(back_.v[:, 2])[[0, -1]], [min(x["v"][:, 2].min() for x in all_.sways), max(x["v"][:, 2].max() for x in all_.sways)]) < 1e-4)
told("a coarser sheet for farther off, held where the near one is", all(len(x["far"]["v"]) < .65 * len(x["v"]) and abs(x["far"]["swing"].max() - x["swing"].max()) < .08 and (x["far"]["swing"] == 0).any() for x in (all_.sways[0], all_.sways[2])), str([(len(x["v"]), len(x["far"]["v"])) for x in all_.sways]))
own_ = [ra.read(x) for x in all_.write("SK_doll.glb", far=(.5, .2)) if "_LOD" in x]
told("and farther versions have those materials too", len(own_) == 2 and all(set(x.mats) == {n for p in list_["pieces"] for n in p["slots"]} | {"Leather"} for x in own_), str([x.mats for x in own_]))
told("skin and hits", list_["shapes"] and all(len(x["p"]) >= 4 if "p" in x else len(x["r"]) == 2 for x in list_["shapes"]))
belt_.hung(doll, whole=False).write("SK_doll.glb")
told("and they go when nothing is loose any more", not os.path.exists("SK_doll_Swing.json") and not os.path.exists("SK_doll_Swing.glb"))
hose = tube(.08, foot=-.2)
hose.v = np.c_[hose.v[:, :2] / np.linalg.norm(hose.v[:, :2], axis=1)[:, None] * (.08 * np.sqrt(1 - (hose.v[:, 2] / .3) ** 2) + .004)[:, None], hose.v[:, 2]]
for what_, m_, loose_, says_ in (("above its belt", skirt, abs(skirt.v[:, 2] + .08) > .03, "cm above what holds it"), ("too tight", hose, hose.v[:, 2] < .04, "too tight to swing"), ("a piece held by nothing", skirt + tube(.2, -.05), np.r_[skirt.v[:, 2] < 0, np.ones(len(skirt.v), bool)], "hangs on nothing"),
                                ("inside the body", tube(.04), tube(.04).v[:, 2] < .03, "inside the body where it is loose")):
    said = str(m_.hung(doll, whole=False, loose=loose_).told.get("wrong"))
    told("loose and " + what_, says_ in said, said[:300])
for what_, loose_, stiff_, says_ in (("all of it", True, 1, "nothing holds it up"), ("none of it", 0, 1, "no point of it is loose"), ("half a list", [1, 0], 1, "(2,)"), ("a word for stiff", skirt.v[:, 2] < 0, "wool", "one number for the piece")):
    try:
        skirt.hung(doll, whole=False, loose=loose_, stiff=stiff_)
        said = "nothing"
    except ra.Wrong as e:
        said = str(e)
    told("loose: " + what_, says_ in said, said)
told("cloth that swings hides no skin", len(doll.under(hung_).f) >= len(doll.under(skirt.hung(doll, whole=False)).f))
# What check says reaches who asks, of a mesh with bones too; what is plain to see is told, and of sound work nothing.
def said_of(m):
    return str(m.check())
def block(size, at, mat="Body", turn=0.):
    m = ra.solid.box(size, bev=min(size) * .06)
    c, s = np.cos(np.radians(turn)), np.sin(np.radians(turn))
    return ra.Mesh(m.v @ np.array([[1, 0, 0], [0, c, s], [0, -s, c]]) + at, m.f, mat=mat)
def together(l):
    return sum(l[1:], l[0])
trunk = ball(20, (.06, .12, .06)).rig()
lump = ball(12, (.03, .03, .03), (0, 0, .2)).hung(trunk)
turned_ = trunk + lump
turned_.f[len(trunk.f):] = turned_.f[len(trunk.f):, ::-1].copy()
said = turned_.check()
told("a piece inside out is told of with bones too, and first", said and said[0].startswith("ERROR inside_out"), str(said)[:300])
for deep, name in ((.03, "an eye under its skin"), (.004, "an eye that is seen")):
    said = said_of(together([ball(30, (.09, .1, .12), mat="Skin")] + [ball(16, (.012,) * 3, (x, -.092 + deep, .01), mat="Eye") for x in (-.035, .035)]))
    told(name, ("buried: 2 eyes" in said) == (deep > .01), said[:300])
cube = block((.2, .2, .2), (0, 0, .1))
told("a cut beside it is told of", "took nothing" in str(cube.cut(block((.1, .1, .1), (.5, 0, .1))).told.get("wrong")))
told("a cut through it is not", not cube.cut(block((.1, .1, .3), (.1, 0, .1))).told.get("wrong"))
dice = np.random.default_rng(4)
for up in (5, 0):
    said = said_of(together([block((2, 2, .05), (0, 0, -.025), "Ground")] + [ball(6, (.02, .017, .012), (*dice.uniform(-.95, .95, 2), .008 + .06 * (i < up)), mat="Stone") for i in range(120)]))
    told(f"{up} of 120 stones over the ground", ("in_air: 5 pieces" in said) if up else "in_air" not in said, said[:300])
for seed in (3, 4, 6, 12):
    dice = np.random.default_rng(seed)
    wall = [block((.21, .1, .065), (i * .222 + .11 * (r % 2), dice.uniform(-.003, .003), .0325 + .077 * r + (0 if r else dice.uniform(0, .004))), "Brick", dice.normal(0, 1)) for r in range(5) for i in range(6)]
    said = said_of(together(wall + [block((1.39, .085, .365), (.61, 0, .2025), "Mortar")]))
    told("a brick wall stands", "foot" not in said and "tilted" not in said, said[:300])
pot = ra.solid.lathe([(0, 0), (.08, 0), (.11, .16), (.1, .16), (.075, .02), (0, .02)], seg=48)
said = said_of(together([ra.Mesh(pot.v, pot.f, mat="Clay"), ball(12, (.02, .02, .1), (0, 0, .12), mat="Stem"), block((.2, .16, .004), (.2, 0, .17), "Leaf"), block((.004, .16, .18), (.3, 0, .078), "Leaf")]))
told("a leaf that hangs below its pot tilts nothing", "tilted" not in said, said[:300])
stool = [block((1, .6, .04), (0, 0, .72))] + [block((.06, .06, .7 - low), (x * .42, y * .25, .35 + low / 2)) for x, y, low in ((-1, -1, 0), (1, -1, 0), (-1, 1, 0), (1, 1, .005))]
said = said_of(together(stool))
told("and a table with a short leg does not", "foot: " in said and "5 mm" in said, said[:300])

# The sums: against plain formulas, and a place is answered alike whatever is asked with it.
dice = np.random.default_rng(5)
p = dice.uniform(-1, 1, (4000, 3))
a, b = np.array([-.5, 0, 0]), np.array([.5, .2, .1])
t = np.linspace(0, 1, 4001)
rolled = np.min([np.linalg.norm(p - (a + (b - a) * x), axis=1) - (.1 + .1 * x) for x in t[::20]], 0)
d, which, along, wide = ra.strokes(p, [[a, b], [a + 5, b + 5]], [[.1, .2], [.1, .1]], where=True)
told("a tapered stroke", off(d, rolled) < 3e-4 and not which.any() and off(wide, .1 + .1 * along) < 1e-5 and 0 <= along.min() and along.max() <= 1, off(d, rolled))
told("a stroke asked again, in rows, by halves and in floats", (ra.strokes(p.reshape(40, 100, 3), [a, b], [.1, .2]).ravel() == ra.strokes(p, [a, b], [.1, .2])).all()
     and (np.r_[ra.strokes(p[:7], [a, b], .1), ra.strokes(p[7:], [a, b], .1)] == ra.strokes(p, [a, b], .1)).all() and (ra.noise(p.astype("f4"), .1) == ra.noise(p.astype("f4").astype(float), .1)).all())
square = [(-.5, -.5), (.5, -.5), (.5, .5), (-.5, .5)]
q = np.abs(p[:, :2]) - .5
box = np.linalg.norm(np.maximum(q, 0), axis=1) + np.minimum(q.max(1), 0)
told("an outline and a hole in it", off(ra.outline(p[:, :2], square), box) < 1e-6 and ra.outline([0, 0], [square, np.multiply(square, .5)]) > 0, "")
told("balls", off(ra.balls(p, (0, 0, 0), .3), np.linalg.norm(p, axis=1) - .3) < 1e-6 and (ra.balls(p, [a, b], [[.1], [.2]], where=True)[1] == (np.linalg.norm(p - a, axis=1) - .1 > np.linalg.norm(p - b, axis=1) - .2)).all()
     and off(ra.balls(p, a, (.1, .2, .3), turn=np.eye(3)[:, [1, 0, 2]]), ra.balls(p, a, (.2, .1, .3))) < 1e-6)
# Two pieces of one limb are not thicker where they meet, and are rounded where they stand at an angle; of functions, of strokes and of balls alike, and the same to the bit among others.
q = np.stack([np.zeros(200), np.zeros(200), np.linspace(.5, 1.5, 200)], 1)
u, w = (lambda x: ra.strokes(x, [[-9., 0, 0], [0, 0, 0]], 1)), (lambda x: ra.strokes(x, [[0, 0, 0], [9., 0, 0]], 1))
z, limb = np.minimum(u(q), w(q)), ra.melt(u, w, .8)
told("melt of one limb's two pieces", max(off(limb(q), z), off(ra.strokes(q, [[[-9., 0, 0], [0, 0, 0]], [[0, 0, 0], [9., 0, 0]]], 1, melt=.8), z), off(ra.balls(q, [[0, 0, 0], [0, 0, 0]], 1, melt=.8), z)) < .03 and off(ra.melt(u(q), w(q), .8), z) > .13)
corner = ra.melt(lambda x: x[:, 0], lambda x: x[:, 2], lambda x: np.full(len(x), .6))
told("melt at a right angle", abs(corner(np.zeros((1, 3)))[0] + .1) < 1e-5 and (limb(p) == np.r_[limb(p[:7]), limb(p[7:])]).all() and off(ra.melt(limb, corner, 0)(p), np.minimum(limb(p), corner(p))) < 1e-6)
many_ = [np.stack([np.linspace(0, 1, k), np.full(k, i * .5), np.zeros(k)], 1) for i, k in enumerate((2, 3, 5, 4, 7))]
told("five lines of unlike lengths with a section and a way at each point", [x.tolist() for x in ra.strokes([[.5, 1, .3], [.5, 2.1, 0]], many_, [np.tile([.1, .2], (len(x), 1)) for x in many_], up=[np.tile([0, 0, 1.], (len(x), 1)) for x in many_], where=True)][1] == [2, 4]
     and off(ra.strokes([[.5, 1, .3]], many_, [np.tile([.1, .2], (len(x), 1)) for x in many_], up=[np.tile([0, 0, 1.], (len(x), 1)) for x in many_]), [.1]) < 1e-6
     and off(ra.strokes([[.5, 1, .3]], many_, [np.full(len(x), .1) for x in many_]), [.2]) < 1e-6)
told("a stroke whose section is no circle", off(ra.strokes([[1, .3, 0], [1, 0, .2], [1, 0, -.1], [1, 0, .5]], [[0, 0, 0], [2, 0, 0]], (.3, .2, .1), up=(0, 0, 1)), [0, 0, 0, .3]) < 1e-6
     and off(ra.strokes(p, [a, b], .2), ra.strokes(p, [a, b], (.2, .2), up=np.cross(b - a, [1, 2, 3]))) < 1e-5 and off(ra.strokes([[1, 0, .3]], [[0, 0, 0], [2, 0, 0]], [(.1, .2), (.1, .4)], up=[(0, 0, 1), (0, 0, 2)]), [0]) < .02)
told("melt", off(ra.melt(p[:, 0], p[:, 1], .3), np.minimum(p[:, 0], p[:, 1]) - np.maximum(.3 - np.abs(p[:, 0] - p[:, 1]), 0) ** 3 / .54) < 1e-6 and ra.melt(np.zeros((3, 1)), np.zeros(4), 0).shape == (3, 4))
# Relief: a stroke has the section it was given, lies over what was drawn before it, and is not there on the form's other side; a rim goes by the distance from its edge, on a sheet and on the flat alike.
slab, x_ = (lambda p: np.abs(p[:, 1]) - .01), np.linspace(-.004, .004, 801)
cut_ = ra.carve(slab, (-.1, -.05, -.1), (.1, .05, .1)).stroke([(-.05, 0), (.05, 0)], .004, .001, lambda u: 1 - np.abs(u))
across_ = np.stack([0 * x_ + .01, 0 * x_ - .01, x_], 1)
told("a stroke has its section", off(cut_.high(across_), .001 * np.maximum(1 - np.abs(x_) / .002, 0)) < 4e-5 and not cut_.high(across_ * [1, -1, 1]).any() and off(cut_(across_), -cut_.high(across_)) < 1e-9, off(cut_.high(across_), .001 * np.maximum(1 - np.abs(x_) / .002, 0)))
cut_.stroke([(.01, -.05), (.01, .05)], .002, .0005, [1, 1])
h, which_, along_, side_ = cut_.high([[.01, -.01, 0], [.01, -.01, .02], [.03, -.01, 0], [.0104, -.01, .02], [.05, -.01, .05]], where=True)
told("a stroke lies over another", h[0] > .0012 and abs(h[1] - .0005) < 1e-5 and abs(h[2] - .001) < 1e-6 and which_.tolist() == [1, 1, 0, 1, -1] and abs(along_[1] - .07) < 1e-6 and abs(side_[3] - .4) < 1e-3, (h, which_, along_, side_))
cut_.stroke([(-.03, -.02), (-.03, .02)], .002, -.0005)
told("a cut goes into what is there, and strokes come one by one or all at once", abs(cut_.high([[-.03, -.01, 0]])[0] - .0005) < 1e-5 and abs(cut_.high([[-.03, -.01, .01]])[0] + .0005) < 1e-6)
u_, w_ = np.meshgrid(np.linspace(0, .1, 41), np.linspace(0, .06, 25), indexing="ij")
i_ = np.arange(41 * 25).reshape(41, 25)
quad = [i_[:-1, :-1], i_[1:, :-1], i_[1:, 1:], i_[:-1, 1:]]
open_ = ra.Mesh(np.stack([u_, 0 * u_, w_], -1).reshape(-1, 3), np.concatenate([np.stack([quad[k] for k in t_], -1).reshape(-1, 3) for t_ in ((0, 1, 2), (0, 2, 3))]))
from_, high_ = [0, .002, .003, .005], [.001, .001, -.0005, 0]
from_edge = np.minimum(np.minimum(u_, .1 - u_), np.minimum(w_, .06 - w_)).reshape(-1)
flat_ = ra.carve().rim([(0, 0), (.1, 0), (.1, .06), (0, .06), (0, 0)], from_, high_).high(np.stack([u_, w_], -1).reshape(-1, 2))
told("a rim by the distance from its edge", off(ra.carve().rim(open_, from_, high_).high(open_.v), np.interp(from_edge, from_, high_)) < 1e-5 and off(flat_, np.interp(from_edge, from_, high_)) < 1e-5)
# A claw that stands in a skin: how far from its root, how far to its point, where from; and a fold round it, above alone.
def toe_(p): return np.linalg.norm(p, axis=1) - .1
claw_ = ra.surface(lambda p: ra.strokes(p, [np.float64([(0, 0, .08), (0, 0, .15)])], r=[np.float64([.008, .001])]), (-.012, -.012, .07), (.012, .012, .156), .001)
g_ = claw_.grown(toe_); w_ = claw_.v[:, 2] - np.sqrt(np.maximum(.01 - (claw_.v[:, :2] ** 2).sum(1), 0)); o_ = g_.root > .004
told("how far from the root, by the skin", len(g_.lines) == 1 and np.abs(np.linalg.norm(g_.lines[0], axis=1) - .1).max() < 1e-5 and np.abs(g_.root[o_] - w_[o_]).max() < .002 and (g_.root[w_ < -.001] < 0).all(), f"{np.abs(g_.root[o_] - w_[o_]).max():.5f}")
told("on to the point, and from where", (np.abs(g_.root + g_.free - .05)[o_] < .004).all() and (np.sum(g_.foot[:, :2] * claw_.v[:, :2], 1)[o_ & (w_ < .03)] > 0).all() and np.abs(np.linalg.norm(g_.foot[o_], axis=1) - .1).max() < .001, f"{np.abs(g_.root + g_.free - .05)[o_].max():.5f}")
fold_ = ra.carve(toe_, (-.03, -.03, .08), (.03, .03, .12)).rim(g_.lines, at=[0, .002, .004, .006], high=[0, .002, .002, 0], much=lambda q: (q[:, 1] > 0) * 1.)
r_ = np.linalg.norm(g_.lines[0][:, :2], axis=1).mean() + .003
told("a fold on one side of a claw", *[abs(float(fold_(np.float32([[0, y, np.sqrt(.01 - r_ * r_)]]))[0]) - want) < 3e-4 for y, want in ((r_, -.002),)], "")
told("and none on the other", abs(float(fold_(np.float32([[0, -r_, np.sqrt(.01 - r_ * r_)]]))[0])) < 3e-4, "")
horn_ = ra.Mesh(claw_.v, claw_.f, mat="Horn")
horn_.looks = {"Horn": {"color": (.6, .5, .4), "soft": .003}}
horn_.write("claw_soft.glb")
told("light under a surface is read back out of a file", ra.read("claw_soft.glb").looks["Horn"].get("soft") == .003, "")
two_ = claw_ + ra.Mesh(claw_.v + (0, 0, .1), claw_.f)
told("a claw that does not come to the skin is told", "1 of 2 parts do not come to the skin" in str(two_.grown(toe_).told) and not g_.told, str(g_.told))
bend = ra.curve([(0, 0), (1, 0), (1, 0), (1, 1)], .1, [0, 1, 1, 2])
told("a smooth line, bent where a point stands twice", np.abs(bend[0] - [1, 0]).sum(1).min() < 1e-12 and np.abs(bend[0][:10, 1]).max() < 1e-9 and abs(bend[1].max() - 2) < 1e-12 and len(bend[0]) == len(bend[1]) > 19, bend)
# Bones, muscles and a skin: a belly lies over its bone with its tendon thin behind it; a sinew that stands free is skinned to the bone with a hollow between; what is large stays as large under a thick hide.
shin_ = {"shin": ([(0, 0, 0), (0, 0, .4)], .02)}
calf_ = {"calf": ([(0, .01, .4), (0, .012, .2), (0, .02, 0)], (.03, .025))}
leg_ = ra.flesh(shin_, calf_, fat=0, slack=.006, step=.004)
back_ = lambda f, z, y=np.linspace(0, .1, 2001): float(y[np.nonzero(f(np.stack([0 * y, y, 0 * y + z], 1)) < 0)[0].max()])        # noqa: E731
told("a muscle lies on its bone, belly and tendon", back_(leg_, .25) > .045 and back_(leg_, .03) < .034 and abs(back_(lambda p: leg_(p * [1, -1, 1]), .2) - .02) < .0012, f"{back_(leg_, .25):.4f} {back_(leg_, .03):.4f} {back_(lambda p: leg_(p * [1, -1, 1]), .2):.4f}")
sinew_ = {"heel": ([(0, .05, 0), (0, .05, .4)], (.006, .006), {"lift": None, "belly": (0, .01), "ends": (1, 1)})}
free_, skinned_ = (ra.flesh(shin_, sinew_, fat=0, slack=x, step=.003) for x in (.002, .03))
mid_ = np.float32([[0, .032, .2], [.0055, .032, .2], [0, .032, .1]])
told("a sinew is free, or its skin goes over to the bone", (free_(mid_) > .005).all() and skinned_(mid_[:1])[0] < 0 and skinned_(np.float32([[.016, .034, .2]]))[0] > 0, f"{free_(mid_)} {skinned_(mid_)}")
thick_ = ra.flesh(shin_, calf_, fat=0, slack=.006, hide=.008, step=.004)
told("under a thick hide the large stays", abs(back_(thick_, .25) - back_(leg_, .25)) < .0015 and abs(back_(lambda p: thick_(p * [1, -1, 1]), .2) - .02) < .0015, f"{back_(thick_, .25):.4f}")
# Nothing said of fat, slack and skin: the same body small and large is the same.
def beast_(k):
    at = lambda *p: [tuple(np.multiply(x, k)) for x in p]
    return ra.flesh({"back": (at((0, -.5, 1.5), (0, .5, 1.5)), .04 * k), "leg": (at((.2, .4, 1.3), (.2, .4, .5)), .04 * k)}, {"ham": (["back .8 out", "leg .6 back"], (.06 * k, .04 * k)), "lat": (["back .2 out", "leg .3 front"], (.05 * k, .03 * k))},
                    on={"chest": (at((0, -.5, 1.3), (0, .4, 1.3)), .25 * k)}, step=.02 * k)
at_ = np.random.default_rng(3).uniform((-.3, -.7, .5), (.4, .7, 1.6), (4000, 3))
same_ = [beast_(k)(at_ * k) / k for k in (.05, .4, 1, 2.5)]
told("flesh: nothing said, a mouse and an elephant are the same body", max(np.abs(x - same_[2]).max() for x in same_) < 2e-4, str([float(np.abs(x - same_[2]).max()) for x in same_]))
two_ = ra.flesh(shin_ and {"shin": ([(.05, 0, 0), (.05, 0, .4)], .02)}, {"calf": ([(.05, .01, .4), (.05, .012, .2), (.05, .02, 0)], (.03, .025))}, mirror=True, step=.005)
q_ = np.random.default_rng(1).uniform([-.1, -.05, -.05], [.1, .08, .45], (4000, 3)).astype(np.float32)
near_ = np.abs(two_(q_)) < .01
told("both sides alike", near_.sum() > 100 and off(two_(q_[near_]), two_(q_[near_] * [-1, 1, 1])) < 1.5e-3, off(two_(q_[near_]), two_(q_[near_] * [-1, 1, 1])))
on_ = ra.flesh(None, {"band": ([(0, -.05, .1), (.03, 0, .1), (0, .05, .1)], (.02, .006))}, on=lambda p: ra.balls(p, (0, 0, .1), .05), step=.003)
told("on a form of yours it is laid, and far from it that is as it was", .050 < on_.lines["band"][0][10:-10, 0].max() < .056 and off(on_(np.float32([[-.06, 0, .1]])), [.01]) < 1e-3 and on_(np.float32([[-.5, 0, .1]]))[0] > .3 and on_.which(np.float32([[.055, 0, .1], [-.05, 0, .1]]))[0].tolist() == ["band", ""], f'{on_.lines["band"][0][:, 0].max():.4f} {on_(np.float32([[-.06, 0, .1], [-.5, 0, .1]]))} {on_.which(np.float32([[.055, 0, .1], [-.05, 0, .1]]))}')
skin_ = ra.surface(leg_, leg_.lo, leg_.hi, .005)
told("and it is one closed skin", not skin_.told.get("wrong") and len(skin_.f) > 3000, str(skin_.told)[:200])
for what_, call_ in {"no bone and no muscle": lambda: ra.flesh(), "a muscle of one point": lambda: ra.flesh(shin_, {"a": ([(0, 0, 0)], (.01, .01))}), "a bone that is not there": lambda: ra.flesh(shin_, {"a": ["thigh .1", "shin .2"]}), "a place that is none": lambda: ra.flesh(shin_, {"a": ["shin .1 sideways", "shin .2"]}), "a sheet of one line": lambda: ra.flesh(shin_, {"a": ["shin .1-.4"]}),
                     "an unknown word": lambda: ra.flesh(shin_, {"a": ([(0, 0, 0), (0, 0, .1)], (.01, .01), {"bely": 1})}), "a grid too fine": lambda: ra.flesh(shin_, calf_, step=.0003), "a slack too wide": lambda: ra.flesh(shin_, calf_, slack=.5),
                     "a field that is none": lambda: ra.flesh(shin_, on=.3), "NaN": lambda: ra.flesh({"a": ([(0, 0, np.nan)], .1)})}.items():
    try:
        call_()
        told(f"flesh: {what_} is refused", False)
    except ra.Wrong as e:
        told(f"flesh: {what_} is refused", True, str(e)[:90])
# Muscles by places on bones: one for each leg, as they would be by hand; a sheet lies over a chest, high in its middle and flush at its borders; the better fed the thicker, and bones under it go.
legs_ = {f"thigh_{a}{b}": ([(x * s, y, .3), (x * s, y - .05, 0)], .02) for a, x, y in (("a", .1, 0), ("b", .1, .2), ("c", .1, .4)) for b, s in (("l", 1), ("r", -1))}
six_ = ra.flesh({**legs_, "back": ([(0, -.1, .35), (0, .5, .35)], .02)}, {"ham": (["back .5 out", "thigh .2 out", "thigh .9 back"], (.02, .02))}, step=.01)
told("a muscle on bones of one name is made for each leg", sorted(x for x in six_.names if x.startswith("ham")) == [f"ham_{a}{b}" for a in "abc" for b in "lr"]
     and off(six_.lines["ham_al"][0] * [-1, 1, 1], six_.lines["ham_ar"][0]) < .003 and six_.lines["ham_al"][0][-1, 1] > -.035, f"{six_.names} {off(six_.lines['ham_al'][0] * [-1, 1, 1], six_.lines['ham_ar'][0])} {six_.lines['ham_al'][0][-1]}")
trunk_ = {"chest": ([(0, -.3, 0), (0, .3, 0)], (.1, .12))}
sheet_ = {"broad": (["chest .2-.8 up", "chest .2-.8 out"], .01)}
bare_, broad_ = (ra.flesh(None if m else {"rod": ([(0, -.1, 0), (0, .1, 0)], .01)}, m, on=trunk_, fat=0, slack=.01, hide=0, step=.005) for m in (None, sheet_))
way_ = np.stack([np.sin(.7) * np.linspace(.05, .2, 1501), 0 * np.linspace(0, 1, 1501), np.cos(.7) * np.linspace(.05, .2, 1501)], 1)
high_ = [float(np.linspace(.05, .2, 1501)[np.nonzero(f(np.float32(way_ + (0, y, 0))) < 0)[0].max()]) for f in (bare_, broad_) for y in (0, .175, .24)]
told("a sheet between two lines lies on what is there", .007 < high_[3] - high_[0] < .02 and abs(high_[5] - high_[2]) < .0015 and high_[4] - high_[1] < .006, str(np.round(high_, 4)))
fed_ = [ra.flesh(legs_ | {"back": ([(0, -.1, .35), (0, .5, .35)], .02)}, {"ham": (["back .5 out", "thigh .2 out", "thigh .9 back"], (.02, .02))}, on={"belly": ([(0, -.1, .3), (0, .5, .3)], (.07, .08))}, fed=x, step=.01) for x in (0, 1, 2, lambda p: 2 * (p[:, 1] > .2))]
size_ = [(f(six_q) < 0).mean() for six_q in [np.random.default_rng(3).uniform([-.25, -.25, -.1], [.25, .65, .5], (60000, 3)).astype(np.float32)] for f in fed_]
told("starved, as it is, fat, and by place", 1.1 * size_[0] < size_[1] and 1.1 * size_[1] < size_[2] and size_[0] < size_[3] < size_[2], str(np.round(size_, 4)))
cage_ = ra.flesh({f"rib{i}": ([(s * .12 * np.cos(.42 * i) * np.sin(t), .05 * i, .12 * np.cos(.42 * i) * np.cos(t)) for t in np.linspace(0, np.pi, 9)], .008) for i, s in [(i, s) for i in range(-3, 4) for s in (1,)]}, mirror=True, step=.008)
told("a chest of ribs alone is full within", (cage_(np.float32([[0, 0, 0], [.03, .05, .03], [-.05, -.05, 0]])) < 0).all(), str(cage_(np.float32([[0, 0, 0], [.03, .05, .03], [-.05, -.05, 0]]))))
# Lines and ways by dice, sharply bent ones among them: laid all the same, a number everywhere.
wrong_ = []
for seed_ in range(24):
    dice_ = np.random.default_rng(seed_)
    walk_ = lambda k: np.cumsum(dice_.normal(0, .05, (k, 3)), 0)          # noqa: E731
    try:
        any_ = ra.flesh({f"b{i}": (walk_(dice_.integers(1, 5)), .005 + .02 * dice_.random()) for i in range(3)},
                        {f"m{i}": (walk_(dice_.integers(2, 6)), (.004 + .03 * dice_.random(), .003 + .03 * dice_.random()), {"lift": [None, .1, .5, 1.][dice_.integers(4)], "up": dice_.normal(0, 1, 3) if dice_.random() < .4 else None}) for i in range(5)}
                        | {f"s{i}": ([walk_(dice_.integers(1, 5)) for _ in range(dice_.integers(2, 4))] + [walk_(3)], .002 + .02 * dice_.random()) for i in range(2)},
                        **({"slack": .01, "fat": .001, "hide": .005} if seed_ % 2 else {"fed": 2.5 * dice_.random()}), step=.008)
        if not np.isfinite(any_(np.float32(walk_(50)))).all():
            wrong_.append(f"{seed_}: no number")
    except ra.Wrong as e:
        wrong_.append(f"{seed_}: {e}")
told("flesh on lines by dice", not wrong_, str(wrong_)[:300])
# A body hangs on its own bones, each on the one it touches; bent it keeps its form at the knee, and what does not bend stays.
hung_f = ra.flesh({"spine": ([(0, .3, .5), (0, 0, .52), (0, -.3, .5)], .03), "thigh": ([(.1, .25, .48), (.12, .15, .28)], .03), "shin": ([(.12, .15, .28), (.12, .28, .05)], .025), "heel": ([(.12, .28, .05), (.12, .32, .07)], .015)},
                  {"ham": ["spine .1 out", "thigh .5 back", "shin .2 back"], "calf": ["thigh .8 back", "shin .4 back", "heel 1 back"]}, on={"trunk": ([(0, .3, .47), (0, -.3, .47)], (.09, .1)), "tail": ([(0, .32, .48), (0, .5, .45), (0, .65, .35)], [.04, .03, .02])}, mirror=True, step=.01)
hung_m = ra.surface(hung_f, hung_f.lo, hung_f.hi, .01)
hung_b = hung_m.rig(hung_f)
up_ = {n: hung_b.bones.names[u] if u >= 0 else None for n, u in zip(hung_b.bones.names, hung_b.bones.up)}
told("flesh knows its own bones", sorted(up_) == ["root", "shin_l", "shin_r", "spine_01", "spine_02", "tail_01", "tail_02", "thigh_l", "thigh_r"] and [up_[n] for n in ("spine_01", "spine_02", "shin_l", "thigh_r", "tail_01")] == ["root", "spine_01", "thigh_l", "spine_01", "spine_01"]
     and np.allclose(hung_b.weights.sum(1), 1, atol=1e-5), str(up_))
turn_ = {"shin_l": (70, 0, 0), "thigh_l": (-30, 0, 0)}
hung_b.shapes["bent"] = hung_f.bent(hung_b, turn_)
knee_ = lambda m: m.v[np.linalg.norm(hung_b.v - [.12, .15, .28], axis=1) < .06]          # noqa: E731
pose_ = [hung_b.posed(turn_), hung_b.shaped(bent=1).posed(turn_)]
fold_ = [float((np.einsum("ij,ij->i", *(np.cross(m.v[m.f[:, 1]] - m.v[m.f[:, 0]], m.v[m.f[:, 2]] - m.v[m.f[:, 0]]) for m in (p, p))) < 1e-14).mean()) for p in pose_]
room_ = [float(np.linalg.norm(knee_(p) - knee_(p).mean(0), axis=1).mean()) for p in (hung_b, *pose_)]
told("bent by its flesh: the other side stays, a shape of both halves", hung_b.shapes["bent"].shape == (2, len(hung_b.v), 3) and np.abs(hung_b.shapes["bent"][:, hung_b.v[:, 0] < -.05]).max() < .01 and room_[1] < .92 * room_[0] < room_[2] and .002 < np.abs(hung_b.shapes["bent"][1]).max() < .12 and max(fold_) < .01,
     f"{np.abs(hung_b.shapes['bent'][:, hung_b.v[:, 0] < -.05]).max()} {np.abs(hung_b.shapes['bent'][1]).max()} {fold_} {room_}")
for what_, call_ in {"a bone that is not there": lambda: hung_f.bent(hung_b, {"knee": (60, 0, 0)}), "a mesh with other bones": lambda: hung_f.bent(hung_m, turn_), "no bones": lambda: hung_m.rig(on_),
                     "a field of one's own": lambda: (lambda f: f.bent(hung_m.rig(f), {"shin": (9, 0, 0)}))(ra.flesh(shin_, on=lambda p: ra.balls(p, (0, 0, .1), .05), step=.01))}.items():
    try:
        call_()
        told(f"flesh: bent() with {what_} is refused", False)
    except ra.Wrong as e:
        told(f"flesh: bent() with {what_} is refused", True, str(e)[:90])
wrong_ = []
for seed_ in range(8):
    dice_ = np.random.default_rng(seed_)
    walk_ = lambda k: np.cumsum(dice_.normal(0, .06, (k, 3)), 0)          # noqa: E731
    any_ = ra.flesh({f"b{i}": (walk_(dice_.integers(1, 5)), .01 + .02 * dice_.random()) for i in range(5)}, {"m": (walk_(3), (.02, .02))}, on={"s": (walk_(3), .05)} if seed_ % 2 else None, mirror=seed_ % 3 == 0, step=.01)
    m = ra.surface(any_, any_.lo, any_.hi, .01).rig(any_)
    if not np.isfinite(any_.bent(m, {m.bones.names[-1]: (40, 20, 0)})).all() or not np.allclose(m.weights.sum(1), 1, atol=1e-5):
        wrong_.append(seed_)
told("bones of flesh by dice", not wrong_, str(wrong_))
# Pieces in a row: each touches the next, the line is filled, both sides of a jaw alike, and a lower row stands between the upper and behind it.
tooth_ = ball(16, (.004, .003, .007))
way_ = ra.curve(np.array([(.01, -.08, 0), (.03, -.06, 0), (.035, -.02, 0), (.036, .0, 0)]), .002)
row_ = ra.row(way_, tooth_, size=[1, 1.5, 1], up=(0, 0, -1), mirror=True)
half_ = len(row_.each) // 2
near_ = [float(np.linalg.norm(a.v[:, None] - b.v[None], axis=2).min()) for a, b in zip(row_.each[:half_ - 1], row_.each[1:half_])]
told("pieces in a row touch each other, and fill the line", half_ > 6 and max(near_) < 1e-3 and row_.size[half_ // 2] > 1.3 * row_.size[0] and np.linalg.norm(row_.each[0].v - way_[0], axis=1).min() < 2e-3 and np.linalg.norm(row_.each[half_ - 1].v - way_[-1], axis=1).min() < 2e-3, f"{half_} {np.round(near_, 5)}")
told("those of the other side are these in a mirror, and no triangle is turned", off(row_.each[half_].v, row_.each[0].v * [-1, 1, 1]) < 1e-6 and all((np.cross(m.v[m.f[:, 1]] - m.v[m.f[:, 0]], m.v[m.f[:, 2]] - m.v[m.f[:, 0]]) * m.v[m.f[:, 0]]).sum() > 0 and np.einsum("ij,ij->", m.v[m.f[:, 0]] - m.v.mean(0), np.cross(m.v[m.f[:, 1]] - m.v.mean(0), m.v[m.f[:, 2]] - m.v.mean(0))) > 0 for m in row_.each))
five_ = ra.row(way_, [tooth_, ball(12, (.003, .003, .004))], many=5, which=lambda u: int(u > .5), gap=.002, turn=20)
told("so many, by which, so far apart", len(five_.each) == 5 and five_.which.tolist()[0] == 0 and five_.which.tolist()[-1] == 1 and .0015 < min(float(np.linalg.norm(a.v[:, None] - b.v[None], axis=2).min()) for a, b in zip(five_.each, five_.each[1:])) < .003 and five_.of.max() == 4)
low_ = ra.row(way_ + [0, 0, -.03], tooth_, between=row_, shut=lambda p: p + [0, 0, .028])
mids_ = (row_.at[:half_ - 1] + row_.at[1:half_]) / 2
told("a lower row stands between the upper, and inward of it", len(low_.each) == half_ - 1 and np.abs(low_.at[1:-1] - [0, 0, -.03] - mids_[1:-1]).max() < 3e-3 and low_.each[3].v[:, 0].max() < row_.each[3].v[:, 0].max() - .001, f"{np.abs(low_.at - [0, 0, -.03] - mids_).max():.4f}")
# The skin rises to what grows out of it, and nowhere else.
skin_, horn_ = (lambda p: ra.balls(p, (0, 0, 0), .1)), (lambda p: ra.strokes(p, [[(0, 0, .05), (0, 0, .2)]], r=.02))
risen_ = ra.risen(skin_, horn_, [0, .01, .04], [0, .006, 0])
at_ = np.float32([[np.sin(a) * .1, 0, np.cos(a) * .1] for a in np.radians([0, 17.457, 40, 90, 180])])
told("the skin rises to a horn by metres from it, and only there", off(risen_(at_), [0, -.006, 0, 0, 0]) < 3e-4, f"{risen_(at_)}")
# At the corner of a mouth a skin from lip to lip.
mouth_ = dict(thick=.006, roll=.002, into=lambda p: ra.balls(p, (0, 0, 0), (.06, .06, .02)))
lips_ = [np.array([(x, -.1 * np.sqrt(max(1 - (x / .1) ** 2, .05)), z * np.cos(x / .07 * np.pi / 2)) for x in np.linspace(-.07, .07, 15)]) for z in (.02, -.02)]
bare_, web_ = (ra.opening(skin_, *lips_, corner=c, **mouth_) for c in (None, .03))
deep_ = np.float32([(.06, -.08, 0), (0, -.1, 0)]) * np.linspace(.945, 1, 40, dtype=np.float32)[:, None, None]
told("a corner= closes a mouth at its corner and leaves it open in its middle", bare_(deep_[:, 0]).min() > 0 > web_(deep_[:, 0]).min() and web_(deep_[:, 1]).min() > 0, f"{bare_(deep_[:, 0]).min():.4f} {web_(deep_[:, 0]).min():.4f} {web_(deep_[:, 1]).min():.4f}")
for what_, call_, says_ in [("a row of nothing", lambda: ra.row(way_, []), "pieces"),
                            ("a row along one place", lambda: ra.row([(0, 0, 0), (0, 0, 0)], tooth_), "one place"),
                            ("a row up along its line", lambda: ra.row([(0, 0, 0), (0, 0, .1)], tooth_), "up"),
                            ("a row between no row", lambda: ra.row(way_, tooth_, between=tooth_), "between"),
                            ("a rise that ends as a step", lambda: ra.risen(skin_, horn_, [0, .01], [0, .006]), "step"),
                            ("a corner longer than the mouth", lambda: ra.opening(skin_, *lips_, corner=.2, **mouth_), "corner")]:
    try:
        call_()
        told(f"{what_} is refused", False)
    except ra.Wrong as e:
        told(f"{what_} is refused", says_ in str(e), str(e)[:90])
# One slack makes a bent sleeve a smooth bag: it says so there, with the two that fold it. A pair of trousers takes two as well: which way is along each leg is found.
def q_tube(rings, n=72):
    """Rings of points as a tube that is open at both ends: (middle, across, across, r) each."""
    a = np.arange(n) * 2 * np.pi / n
    v = np.concatenate([c + r * (np.cos(a)[:, None] * x + np.sin(a)[:, None] * y) for c, x, y, r in rings])
    i, j = np.meshgrid(np.arange(len(rings) - 1), np.arange(n), indexing="ij")
    p, q = (i * n + j).ravel(), (i * n + (j + 1) % n).ravel()
    return ra.Mesh(v, np.concatenate([np.c_[p, p + n, q], np.c_[q, p + n, q + n]])).outward()
def q_limb(deg, r, long=.5, step=.0055, over=0.):
    """A limb that comes straight down, bent in its middle by so many degrees on a curve of 5 cm."""
    o, c, t = [], np.zeros(3), 0.
    for s in np.arange(-over, long + over, step):
        d = np.float64([0, -np.sin(t), -np.cos(t)])
        o.append((c, np.float64([1, 0, 0]), np.float64([0, -np.cos(t), np.sin(t)]), r - .03 * max(s, 0)))
        c, t = c + d * step, min(t + step / .05, np.radians(deg)) if s > .2 else t
    return q_tube(o)
def q_heard(f):
    ra._heard.clear()
    said = io.StringIO()
    with contextlib.redirect_stderr(said):
        try:
            return f(), said.getvalue()
        except ra.Wrong as e:
            return None, f"refused: {e}"
q_says = [q_heard(lambda: q_limb(d, .062).settled(on=[q_limb(d, .05, over=.02)], fabric="wool", **k))[1] for d, k in ((70, {"slack": .16, "hold": .035}), (70, {"slack": (.3, .05)}), (0, {"slack": .16, "hold": .035}), (70, {"slack": .16, "hold": .8}))]
told("a bent sleeve of one slack came out a bag, and it says what makes folds of it; not with two, nor straight, nor held", ["slack=(0.3, 0.05)" in x for x in q_says] == [True, False, False, False], q_says)
def q_legs(r, top=.0):
    return ra.surface(lambda p: ra.smin(*(ra.strokes(p, [[(0, 0, .12), (0, 0, .0)], [(s * .09, 0, -.03), (s * .11, -.03, -.35), (s * .12, .08, -.72)]], [[r * 1.5, r * 1.4], [r * 1.15, r, r * .8]], .03) for s in (-1, 1)), .02), (-.3, -.25, -.62 - top), (.3, .25, .08 + top), .011)
def q_open(m):
    c = m.v[m.f]
    return ra.Mesh(m.v, m.f[~((np.ptp(c[..., 2], axis=1) < 1e-6) & ((c[..., 2].mean(1) < -.6) | (c[..., 2].mean(1) > .07)))])
q_worn, q_says = q_heard(lambda: q_open(q_legs(.085)).settled(on=[q_legs(.07, .03)], slack=(.3, .05)))
told("a pair of trousers takes slack along and round without way=", q_worn is not None and "bag" not in q_says, q_says)
# The two sheets are named while the form is cheap to change: at the first file with no paint on it, once; not of what is painted, nor of a trial of some few triangles.
if os.path.exists(".relay-art/form-said"): os.remove(".relay-art/form-said")
q_bare = ra.surface(lambda p: np.linalg.norm(p, axis=1) - .1, (-.12, -.12, -.12), (.12, .12, .12), .005)
q_worn = q_bare.unwrap(256)
q_says = [q_heard(f)[1] for f in (lambda: q_worn.write("form.glb", mats={"Body": {"color": np.full((256, 256, 3), 90, np.uint8) + (np.arange(256) % 9)[:, None].astype(np.uint8)}}), lambda: ball(4).write("form.glb"), lambda: q_bare.write("form.glb"), lambda: q_bare.write("form.glb"), lambda: q_bare.look("front"))]
told("the two sheets are named once, at the first file that has no paint yet", ["sheets=[4, .5]" in x for x in q_says] == [False, False, True, False, False], q_says)
# An eye that has not made it: named once at the check of a painted thing, not before there is paint, nor after somebody had it done; its folder has the pictures and the question.
if os.path.exists(".relay-art/look/stranger.json"): os.remove(".relay-art/look/stranger.json")
q_paint = lambda m, k=0: m.copy(looks={"Body": {"color": np.full((256, 256, 3), 90 + k, np.uint8) + (np.arange(256) % 9)[:, None].astype(np.uint8)}})     # noqa: E731
q_says = [q_heard(f)[1] for f in (lambda: q_worn.check(), lambda: q_paint(q_worn).check(), lambda: q_paint(q_worn).check(), lambda: q_paint(q_worn, 5).check())]
told("one who has not made it is named once, when there is paint", ["m.look(words=" in x for x in q_says] == [False, True, False, False], q_says)
q_in, q_said = q_heard(lambda: q_paint(q_worn).look(words="a ball for a dog, thrown and carried in its mouth"))
told("its folder has four pictures and the question", q_in is not None and sorted(os.listdir(q_in)) == ["ask.txt", "near-1.png", "near-2.png", "sides.png", "turned.png"] and "a ball for a dog" in open(q_in + "/ask.txt").read() and q_in in q_said and ra.picture(q_in + "/sides.png").shape[1] > 1000, (q_in, q_said))
q_tall = q_bare.copy(v=q_bare.v * np.float32([1, 1, 3])).unwrap(256)
told("and who had it done is not told again, but of another thing", "m.look(words=" not in q_heard(lambda: q_paint(q_worn, 7).check())[1] and "m.look(words=" in q_heard(lambda: q_paint(q_tall).check())[1])
told("words that say nothing are refused", "words is what it is" in q_heard(lambda: q_worn.look(words="ball"))[1])
# A sheet made thick behind its front: folded over itself nearer than that it comes out through its other layer; and the mirror of one before, whose front has gone inward with it.
q_grid = np.stack(np.meshgrid(np.linspace(0, .2, 41), np.linspace(0, .1, 21), indexing="ij"), -1).reshape(-1, 2)
q_cell = (np.arange(40)[:, None] * 21 + np.arange(20)).reshape(-1)
q_flat = np.concatenate([np.c_[q_cell, q_cell + 21, q_cell + 1], np.c_[q_cell + 1, q_cell + 21, q_cell + 22]])
def q_fold(gap):
    s, r = q_grid[:, 0], gap / 2
    a = np.clip((s - .1) / r, 0, np.pi)
    x = np.minimum(s, .1) + r * np.sin(a) - np.maximum(s - .1 - np.pi * r, 0)
    return ra.Mesh(np.stack([x, q_grid[:, 1], -r * (1 - np.cos(a))], 1), q_flat)
told("a folded sheet too thick for its fold is told, and only that", [("comes out through" in q_heard(lambda: q_fold(g).plate(t))[1]) for g, t in ((.002, .004), (.01, .004), (.02, .004))] == [True, False, False], q_heard(lambda: q_fold(.002).plate(.004))[1])
told("nor one whose layers lie the same way up, as a bandage's", "comes out" not in q_heard(lambda: ra.Mesh(np.concatenate([q_fold(.02).v[:400], q_fold(.02).v[:400] + [0, 0, .001]]), np.concatenate([(q_ := q_flat[(q_flat < 400).all(1)]), q_ + 400])).plate(.004))[1])
ra._plates.clear()
q_side = ra.Mesh(np.stack([.2 + .02 * np.sin(20 * q_grid[:, 0]), q_grid[:, 0], q_grid[:, 1]], 1), q_flat)
q_says = [q_heard(f)[1] for f in (lambda: q_side.plate(.003), lambda: q_side.copy(v=q_side.v * np.float32([-1, 1, 1]), f=q_side.f[:, ::-1]).plate(.003), lambda: q_side.copy(v=q_side.v + np.float32([0, .5, 0])).plate(.003), lambda: q_side.copy(v=q_side.v * np.float32([-1, 1, 1])).plate(.003))]
told("a mirrored sheet with its front inward is told, and not one that was turned too", ["its front looks the other way" in x for x in q_says] == [False, False, False, True], q_says)
# Where a post goes into a board the board ends at no edge; the board's own edge stays one.
q_box = ra.box((.2, .2, .02)) + ra.box((.05, .05, .2)).move((0, 0, .1)) if hasattr(ra, "box") else None
if q_box is None:
    def q_block(size, at=(0, 0, 0)):
        c = np.array(list(itertools.product((-.5, .5), repeat=3))) * size + at
        return ra.Mesh(c, [[0, 1, 3], [0, 3, 2], [4, 6, 7], [4, 7, 5], [0, 4, 5], [0, 5, 1], [2, 3, 7], [2, 7, 6], [0, 2, 6], [0, 6, 4], [1, 5, 7], [1, 7, 3]])
    q_box = q_block((.2, .2, .02)) + q_block((.05, .05, .2), (0, 0, .1))
q_box = q_box.unwrap(1024)
q_got = q_box.bake(size=1024, want="p n edge=.006 mask")
q_top = (q_got["mask"] > 0) & (np.abs(q_got["p"][..., 2] - .01) < 1e-4) & (q_got["n"][..., 2] > .9)
q_far = np.abs(q_got["p"][..., :2]).max(-1)
told("where a post enters a board no edge is drawn, and the board's own is", q_got["edge"][q_top & (q_far > .026) & (q_far < .029)].mean() < 12 and q_got["edge"][q_top & (q_far > .0985)].mean() > 90, (q_got["edge"][q_top & (q_far > .026) & (q_far < .029)].mean(), q_got["edge"][q_top & (q_far > .0985)].mean()))
told("an empty edge names its part and where", "is empty in Body, " in (q_said := q_heard(lambda: q_bare.copy(v=q_bare.v + np.float32([1, 0, 0])).unwrap(512).bake(size=512, want="edge=.005"))[1]) and "[1.0, " in q_said, q_said)
# The saw of a grid that nobody sees: within a closed box; the same one in the open is told.
q_wide = np.stack(np.meshgrid(np.arange(61), np.arange(61), indexing="ij"), -1).reshape(-1, 2) / 60. - .5
q_cell = (np.arange(60)[:, None] * 61 + np.arange(60)).reshape(-1)
q_disc = np.concatenate([np.c_[q_cell, q_cell + 61, q_cell + 1], np.c_[q_cell + 1, q_cell + 61, q_cell + 62]])
q_disc = ra.Mesh(np.c_[q_wide, 0 * q_wide[:, :1]], q_disc[np.linalg.norm(q_wide[q_disc].mean(1), axis=1) < .42])
q_wall = ra.surface(lambda p: np.abs(p).max(1) - .6, (-.7,) * 3, (.7,) * 3, .05)
told("a saw is told where one sees it", [("a saw of" in (ra._sawn("write", m) or "")) for m in (q_disc, q_disc + q_wall)] == [True, False])
ra._saws.clear()
q_says = [q_heard(f)[1] for f in (lambda: q_disc.fewer(tris=900), lambda: (q_disc.fewer(tris=900) + q_wall).write("saw.glb"), lambda: q_disc.fewer(tris=800), lambda: q_disc.fewer(tris=800).write("saw.glb"))]
told("and of what is made fewer when it is known what stands before it", ["a saw of" in x for x in q_says] == [False, False, False, True] and not ra._saws, q_says)
told("a guard is told of once, by its line", [ra._line_said("smax", __file__, n) for n in (12, 12, 13)] == [False, True, False])
# An answer names no file that is gone; a mesh whose stuff is None is as one that says none.
told("ask() gives arrays and no name of a file that is gone", "out" not in (q_a := ra.ask("rays", path=ra.npz(o=np.float32([[0, 0, 1]])), on=[q_bare])) and abs(float(q_a["arrays"]["t"][0]) - .9) < .01, q_a)
q_one, q_said = q_heard(lambda: ra.Mesh(q_bare.v, q_bare.f, mat=None))
told("mat=None is as none given", q_one is not None and q_one.mats == ["Body"], q_said)
# A skin through lines: a ball drawn by five rounds of it on a rough form that is none; a bend of a form that is there, which leaves it alone elsewhere; and lines that miss each other.
t_ = np.linspace(0, 2 * np.pi, 41)
ring = [np.stack([.1 * r_ * np.cos(t_), .1 * r_ * np.sin(t_), np.full(41, .1 * h_)], 1) for h_, r_ in ((-.8, .6), (0, 1), (.8, .6))] + [np.stack([.1 * np.cos(t_), 0 * t_, .1 * np.sin(t_)], 1), np.stack([0 * t_, .1 * np.cos(t_), .1 * np.sin(t_)], 1)]
rough_ = lambda p: ra.balls(p, (.01, 0, 0), (.08, .12, .1))        # noqa: E731
way_ = np.random.default_rng(5).normal(size=(3000, 3))
way_ /= np.linalg.norm(way_, axis=1, keepdims=True)
round_ball = ra.through(ring, rough_, step=.01)
s_ = np.linspace(-np.pi / 2, np.pi / 2, 21)
both = ra.through([np.stack([.1 * r_ * np.cos(s_), .1 * r_ * np.sin(s_), np.full(21, .1 * h_)], 1) for h_, r_ in ((-.8, .6), (0, 1), (.8, .6))] + [np.stack([.1 * np.cos(s_), 0 * s_, .1 * np.sin(s_)], 1), ring[4]], rough_, step=.01, mirror=True)
told("a skin through lines", np.abs(round_ball(.1 * way_)).max() < .0015 and np.abs(round_ball(np.concatenate(ring))).max() < 2e-4 and (round_ball(.09 * way_) < -.005).all() and (round_ball(.11 * way_) > .005).all() and off(both(way_ * .1), both(way_ * [-.1, .1, .1])) < 1e-6 and np.abs(both(.1 * way_)).max() < .0015,
     (np.abs(round_ball(.1 * way_)).max(), np.abs(round_ball(np.concatenate(ring))).max(), np.abs(both(.1 * way_)).max()))
plain_ = lambda p: ra.balls(p, (0, 0, 0), .1)      # noqa: E731
nose_ = ra.through([[(0, -.098, .02), (0, -.11, 0), (0, -.098, -.02)], [(-.02, -.098, 0), (0, -.11, 0), (.02, -.098, 0)]], plain_, step=.005, reach=.02)
told("a form bent where it is drawn on", abs(nose_(np.array([[0, -.11, 0]]))[0]) < 1e-4 and np.abs(nose_((.1 * way_)[way_[:, 1] > -.6])).max() < 1e-6 and (nose_(q) == np.r_[nose_(q[:7]), nose_(q[7:])]).all(), nose_(np.array([[0, -.11, 0]])))
# A part of the rough form whose middle lies before the line turns out to in there, and the skin with it: told with the place, and by how much; not where that part is on the line.
def before_(y):
    ra._heard.clear()
    said = io.StringIO()
    with contextlib.redirect_stderr(said):
        ra.through([[(0, -.1 * np.cos(x), .1 * np.sin(x)) for x in np.linspace(-1.2, 1.2, 15)], [(-.06, -.08, 0), (0, -.1, 0), (.06, -.08, 0)]], lambda p: np.minimum(plain_(p), ra.strokes(p, [[(0, y, -.03), (0, y, .03)]], .012)), step=.005)
    return said.getvalue()
says_ = [before_(x) for x in (-.108, -.095)]
told("a rough form that turns out to in along a line is told", "past the middle" in says_[0] and "along" in says_[0] and "past the" not in says_[1], says_)
with contextlib.redirect_stderr(io.StringIO()) as said_:
    ra.through({"one": [(-.05, -.0866, 0), (0, -.1, 0), (.05, -.0866, 0)], "two": [(0, -.0866, .05), (0, -.104, 0), (0, -.0866, -.05)], "three": ring[3]}, plain_, step=.01)
told("lines that miss each other", "'one' and 'two' by 4.0 mm" in said_.getvalue() and "three" not in said_.getvalue(), said_.getvalue())
# An opening in a living skin: closed skins whatever it is, parted as far as drawn, a crease when shut, lids on their ball, a hollow no nearer to the skin than said, and what is wrong with one.
up_, low_ = np.array([(-.04, .0), (-.02, .012), (0, .014), (.02, .012), (.04, .0)]), np.array([(-.04, .0), (-.02, -.008), (0, -.01), (.02, -.008), (.04, .0)])
hall_ = lambda p: ra.balls(p, (0, -.055, 0), (.03, .03, .02))       # noqa: E731
line_ = np.stack([np.zeros(200), -np.sqrt(.01 - np.linspace(-.05, .05, 200) ** 2), np.linspace(-.05, .05, 200)], 1)
maw_ = ra.opening(plain_, up_, low_, thick=.006, roll=.002, into=hall_)
free_ = line_[maw_(line_) > 0][:, 2]
told("an opening as wide as drawn, through to its hollow", -.0135 < free_.min() < -.0095 and .0135 < free_.max() < .0175 and maw_(np.array([[0, -.09, .002], [0, -.06, 0]])).min() > 0 and maw_(np.array([[.05, -.08, 0]]))[0] < 0, (free_.min(), free_.max()))
told("an opening leaves the rest alone, and takes any number of places", off(maw_(.1 * way_[way_[:, 1] > .2]), plain_(.1 * way_[way_[:, 1] > .2])) < 1e-6 and (maw_(q) == np.r_[maw_(q[:7]), maw_(q[7:])]).all())
shut_ = ra.opening(plain_, up_, low_, thick=.006, roll=.002, into=hall_, part=0, over=[(0, 0), (.006, .003), (.015, 0)])
told("an opening shut is a crease and no hole", (shut_(line_ * .97) < 0).all() and 0 < shut_(line_).max() < .0025 and shut_(line_ * 1.02).min() < 0 < plain_(line_ * 1.02).min(), (shut_(line_ * .97).max(), shut_(line_).max(), shut_(line_ * 1.02).min()))
ball_ = ((.03, -.075, .02), .02)
eyes_ = ra.opening(plain_, up_ * .45 + [.03, .02], low_ * .45 + [.03, .02], ball=ball_, thick=.002, mirror=True, over=[(0, 0), (.004, .0005), (.008, -.001), (.014, 0)])
near_ = ra.opening(plain_, up_ * .3 + [.013, 0], low_ * .3 + [.013, 0], thick=.006, into=lambda p: ra.balls(p, (.008, -.07, 0), .015), mirror=True)
lash_, out_, away_ = eyes_.along("upper", 9, ends=.2)
told("lids lie on the ball, as thick as said, and on both sides", np.abs(np.linalg.norm(lash_[1:] - ball_[0], axis=1) - .022).max() < .0003 and np.abs(np.linalg.norm(out_, axis=1) - 1).max() < 1e-6 and away_[:, 2].min() > .5 and off(eyes_(.1 * way_), eyes_(way_ * [-.1, .1, .1])) < 1e-6 and off(near_(.09 * way_), near_(way_ * [-.09, .09, .09])) < 1e-6 and eyes_(np.array([ball_[0]]))[0] > .015,
     (np.linalg.norm(lash_ - ball_[0], axis=1) - .022, away_[:, 2].min()))
edge_, side_, share_ = eyes_.near(lash_ * [-1, 1, 1])
told("how near an edge is, on the other side too", np.abs(edge_).max() < 1e-3 and np.abs(share_ - np.linspace(.2, .8, 9)).max() < .1, (edge_, side_, share_))
for what, o_ in (("a maw", maw_), ("a shut one", shut_), ("eyes", eyes_), ("one in another", ra.opening(eyes_, up_ * .5 - [0, .045], low_ * .5 - [0, .045], thick=.004))):
    m_ = ra.surface(o_, (-.12,) * 3, (.12,) * 3, .0008 if what == "eyes" else .0012)       # lids of 1.5 mm have holes at 1.2
    told(f"{what}: one closed skin", not o_.told and "wrong" not in m_.told and not [x for x in m_.check() if "budget" not in x], (o_.told, m_.told, m_.check()))
# Heads by dice, 4 mm to 2 m, a snout and a brow that stand before the eye: lids change nothing further from their lines than they reach, however deep the sheet they lie on goes through it, and leap nowhere.
def by_dice(seed):
    dice = np.random.default_rng(seed)
    big = 10 ** dice.uniform(-2.4, .3)
    at = np.array([(0, .05, .1), (0, -.7, dice.uniform(-.2, -.1)), (.28, -.5, .32), (-.28, -.5, .32), (.33, -.33, .5)]) * big
    wide = np.array([(.45, .55, .5), (.16 + .12 * dice.random(), .45, .16 + .1 * dice.random()), (.2, .12, .08), (.2, .12, .08), (.05, .07, .3)]) * big
    skull = lambda p: ra.balls(p, at, wide, melt=.05 * big)       # noqa: E731
    see = np.array([dice.uniform(.1, .7), -1, 0]) / np.hypot(1, .4)
    t, l = np.linspace(-1, 1, 7)[:, None], dice.uniform(.11, .2)
    lids = np.concatenate([[.27, -.42, .16] + t * l * [-see[1], see[0], 0] + s * l * (1 - t * t) * [0, 0, 1] for s in (.35, -.2)]) * big
    ray = np.linspace(.6, -.6, 400)[None, :, None] * see * big
    lids += ray[0][(skull((lids[:, None] + ray).reshape(-1, 3)).reshape(14, -1) < 0).argmax(1)]
    r = .9 * l * big
    lid = ra.opening(skull, lids[:7], lids[7:], ball=(lids[[3, 10]].mean(0) - see * r * .95, r), reach=.4 * r, part=seed % 3 / 2, over=[(0, .03 * r), (.2 * r, -.04 * r), (.5 * r, 0)])
    q = np.float32(np.concatenate([dice.uniform([-1, -1.5, -.8], [1, .8, 1], (30000, 3)) * big, lids[dice.integers(14, size=30000)] + dice.normal(size=(30000, 3)) * l * big]))
    a, b = lid(q), skull(q)
    went = (np.abs(a - b) > .002 * big) & ((a < 0) != (b < 0)) & (np.linalg.norm(q - lid.ball[0], axis=1) > 1.2 * r)
    far = float(ra.strokes(q, [np.float32(lids[:7] * (1 - k) + lids[7:] * k) for k in np.linspace(0, 1, 5)])[went].max(initial=0) / (.5 * r + float(lid.slack.max())))
    c = q + np.float32(dice.normal(size=q.shape)) * 1e-4 * big
    return far, float((np.abs(lid(c) - a) - 3 * np.abs(skull(c) - b))[np.minimum(np.abs(a), np.abs(b)) < .1 * big].max() / big)


far_, leap_ = zip(*map(by_dice, range(12)))
told("lids leave snout, brow and horn alone, and end softly", max(far_) < 1.1 and max(leap_) < .012, (np.round(far_, 2).tolist(), np.round(leap_, 4).tolist()))


def moving():
    """A head of two eyes and a mouth, finished, whose lids shut and whose jaw turns: nothing torn, no lid through its eye, far skin at rest; drawn into a snarl; and all of it in a file."""
    skull = ra.melt(lambda p: ra.balls(p, (0, 0, .02), (.08, .1, .09)), lambda p: ra.balls(p, (0, -.1, -.01), (.045, .07, .04)), .03)
    flip = np.array([-1, 1, 1])
    side = np.array([(.0, -.17, -.004), (.02, -.16, -.004), (.034, -.13, -.006), (.043, -.09, -.01)])
    lips = np.concatenate([side[:0:-1] * flip, side])
    low = lips - np.array([0, 0, .016]) * (1 - np.linspace(-1, 1, 7)[:, None] ** 2)
    maw = ra.opening(skull, lips, low, thick=.005, into=lambda p: ra.strokes(p, [[(0, -.15, -.012), (0, -.03, -.012)]], r=.016))
    at, r = np.array([.045, -.066, .045]), .016
    t = np.linspace(-1, 1, 5)
    edge = lambda h: np.stack([.045 + .013 * t, -.0855 + .006 * t, .045 + h * (1 - t * t)], 1)          # noqa: E731
    lids = ra.opening(maw, edge(.007), edge(-.005), thick=.0025, ball=(at, r), reach=.008, mirror=True)
    m = ra.surface(lids, (-.1, -.19, -.09), (.1, .12, .13), .002).fewer(tris=30000)
    blink, shut = lids.to(m, 0), maw.to(m, 0, hinge=(0, .01, -.01))
    e, long = ra._edges(m)
    s = lambda v: np.quantile(np.linalg.norm(v[e[:, 0]] - v[e[:, 1]], axis=1) / long, .99)          # noqa: E731
    on = lambda *p: np.array([m.v[np.argmin(np.linalg.norm(m.v - x, axis=1))] for x in p])          # noqa: E731
    far = np.linalg.norm(m.v * [1, 1, 1] - at, axis=1)
    out = np.linalg.norm(np.abs(m.v * [1, 0, 0]) + m.v * [0, 1, 1] - at, axis=1)
    told("lids shut over the eye and nothing tears", all(s(m.v + blink[k]) < 5 for k in (0, 1)) and .008 < np.abs(blink[1]).max() < .02 and np.abs(blink[1][out > .06]).max() < 1e-4
         and min((np.linalg.norm(np.abs((m.v + x) * [1, 0, 0]) + (m.v + x) * [0, 1, 1] - at, axis=1)[out > r].min() for x in blink)) > .97 * r, (s(m.v + blink[1]), np.abs(blink[1]).max(), np.abs(blink[1][out > .06]).max(), far.min()))
    seen = lids.near(m.v)[0]
    rim = np.abs(m.v[:, 0]) - at[0]
    up, down = (m.v + blink[1])[(np.abs(seen) < .001) & (np.abs(rim) < .003) & (out > r)][:, 2], m.v[(np.abs(seen) < .001) & (np.abs(rim) < .003) & (out > r)][:, 2]
    told("the rims meet", np.ptp(up) < .45 * np.ptp(down), (np.ptp(up), np.ptp(down)))
    m.shapes = {"blink": blink, "bite": shut, "gape": maw.to(m, hinge=(0, .01, -.01), turn=20)}
    chin = np.argmin(np.abs(m.v - low[3]).sum(1))
    told("a jaw turns about its hinge", m.shapes["gape"][1][chin, 2] < -.02 and shut[1][chin, 2] > .008 and s(m.v + m.shapes["gape"][1]) < 6
         and abs(np.linalg.norm((m.v[chin] + m.shapes["gape"][1][chin] - [0, .01, -.01])[1:]) - np.linalg.norm((m.v[chin] - [0, .01, -.01])[1:])) < 1e-3 and np.abs(m.shapes["gape"][1][m.v[:, 2] > .08]).max() < 1e-4, (m.shapes["gape"][1][chin], s(m.v + m.shapes["gape"][1])))
    tooth = np.array([[0, -.15, -.02]])
    told("teeth go with their jaw", np.allclose(maw.to(tooth, hinge=(0, .01, -.01), turn=20, goes="upper"), 0) and maw.to(tooth, hinge=(0, .01, -.01), turn=20, goes="lower")[1][0, 2] < -.04)
    drawn = ra.opening(maw.f, lips + np.array([0, 0, .008]) * (1 - np.linspace(-1, 1, 7)[:, None] ** 2), low, thick=.005)
    with contextlib.redirect_stderr(io.StringIO()) as said_:
        snarl = m.pulled((maw, maw.to(m, drawn)), (on((.02, -.09, .085), (.045, -.08, .08)), (0, -.002, -.006)), hold=.025, folds=.01)
        flat = m.pulled((maw, maw.to(m, drawn)), hold=.025)
        nought = m.pulled((side, (0, 0, 0)))
    lip = np.argmin(np.abs(m.v - lips[3]).sum(1))
    nose = np.argmin(np.abs(m.v - [0, -.165, .012]).sum(1))
    told("a lip drawn up takes the skin around it along", flat[1][lip, 2] > .005 and .001 < flat[1][nose, 2] < flat[1][lip, 2] and np.linalg.norm(flat[1][m.v[:, 1] > .06], axis=1).max() < .001 and np.abs(nought).max() == 0
         and np.linalg.norm(snarl[1] - flat[1], axis=1).max() > .002 and not said_.getvalue(), (flat[1][lip], flat[1][nose], said_.getvalue()))
    with contextlib.redirect_stderr(io.StringIO()) as said_:
        m.pulled((on((.05, -.02, .09), (.03, -.02, .1)), (0, .04, 0)), (on((.05, .0, .09), (.03, .0, .1)), (0, -.04, 0)), wide=.004)
    told("pulls that go against each other", "turned over" in said_.getvalue(), said_.getvalue())
    m.shapes["snarl"] = snarl
    fur = m.stand("blink").strands("fur", length=.004, density=1., tris=6000).stand("blink")
    told("fur goes with the lid", set(fur.shapes) == set(m.shapes) and np.abs(fur.shapes["blink"]).max() > .006 and np.isfinite(fur.shapes["snarl"]).all(), list(fur.shapes))
    few = m.fewer(tris=4000)
    told("a sparser one has the shapes", few.shapes["blink"].shape == (2, len(few.v), 3) and np.abs(few.shapes["blink"][1]).max() > .5 * np.abs(blink[1]).max())
    two = m + fur
    told("two in one", two.shapes["bite"].shape == (2, len(two.v), 3) and np.allclose(two.shapes["bite"][:, :len(m.v)], m.shapes["bite"]) and np.allclose(two.shaped(blink=1).v[:len(m.v)], m.v + blink[1], atol=1e-6))
    two = two.unwrap(256).copy(bones=ra.Bones(["root", "head"], [-1, 0], [(0, 0, -.1), (0, 0, 0)]), joints=np.full((0, 4), 1), weights=np.zeros((0, 4)))
    two.joints, two.weights = np.full((len(two.v), 4), 1), np.tile(np.float32([1, 0, 0, 0]), (len(two.v), 1))
    two.write("SK_Moves.glb", clips={"Blink": {"fps": 10, "shapes": {"blink": np.array([0, .5, 1, 0])}}})
    b = open("SK_Moves.glb", "rb").read()
    j = json.loads(b[20:20 + int.from_bytes(b[12:16], "little")])
    names = j["meshes"][0]["extras"]["targetNames"]
    ways = [c for c in j["animations"][0]["channels"] if c["target"]["path"] == "weights"]
    told("shapes and a clip of them in a file", {"blink", "blink_mid", "bite", "gape", "gape_mid", "snarl"} <= set(names) and len(ways) == 1, names)
    a = j["accessors"][j["animations"][0]["samplers"][ways[0]["sampler"]]["output"]]
    w = np.frombuffer(b, np.float32, a["count"], 28 + int.from_bytes(b[12:16], "little") + j["bufferViews"][a["bufferView"]].get("byteOffset", 0) + a.get("byteOffset", 0)).reshape(4, -1)
    told("half shut is on its way round", np.allclose(w[:, names.index("blink")], [0, .5, 1, 0]) and np.allclose(w[:, names.index("blink_mid")], [0, 1, 0, 0]), w.tolist())
    again = ra.read("SK_Moves.glb")
    told("and read again", set(again.shapes) == set(two.shapes) and np.allclose(np.abs(again.shapes["blink"]).max(1), np.abs(two.shapes["blink"]).max(1), atol=3e-5)
         and np.allclose(np.sort(again.shaped(gape=.5).v[again.f].reshape(-1, 3)[:, 2]), np.sort(two.shaped(gape=.5).v[two.f].reshape(-1, 3)[:, 2]), atol=1e-4), list(again.shapes))
    two.clips = {"Blink": {"fps": 10, "shapes": {"blink": np.array([0, .5, 1, 0])}}}
    told("a picture at a time of the clip", np.abs(two.view("front", clip="Blink", time=.2, size=300).astype(int) - two.view("front", clip="Blink", time=0, size=300)).max() > 20)
    for name, call, word in (("a shape that is not there", lambda: two.shaped(wink=1), "no shape wink"), ("a clip of a shape that is not there", lambda: two.write("SK_No.glb", clips={"A": {"shapes": {"wink": [0, 1]}}}), "the shape wink"),
                             ("a shape of another mesh", lambda: m.copy(shapes={"x": blink[:, :9]}).shaped(x=1), "x"), ("frames unlike", lambda: two.write("SK_No.glb", clips={"A": {"turn": np.zeros((3, 2, 3)), "shapes": {"blink": [0, 1]}}}), "frames long"),
                             ("to nowhere", lambda: lids.to(m), "where to"), ("a hinge that is none", lambda: maw.to(m, 0, hinge=3), "hinge"), ("a pull that is a line alone", lambda: m.pulled([(0, 0, 0), (1, 0, 0), (2, 0, 0)]), "no pair"),
                             ("a pull far off", lambda: m.pulled(([(1, 0, 0), (1, .1, 0)], (0, 0, .01))), "off the skin"), ("held by nothing", lambda: m.pulled((side, (0, 0, .01)), hold=0), "over 0")):
        try:
            call()
            told(name, False, "nothing is said")
        except ra.Wrong as x:
            told(name, word in str(x) and "\n" not in str(x), str(x)[:150])
    heard = []
    for cell, over in ((.003, [(0, .0004), (.003, .0014), (.006, 0)]), (.001, [(0, .0004), (.003, .0014), (.006, 0)]), (.003, [(0, 0), (.02, .002)])):
        with contextlib.redirect_stderr(io.StringIO()) as said_:
            ra.surface(ra.melt(ra.opening(skull, lips, low, thick=.005, over=over), lambda p: ra.balls(p, (0, .1, 0), .02), .001), (-.06, -.19, -.05), (.06, -.05, .04), cell)
        heard.append("ragged" in said_.getvalue())
    told("a fold finer than the cells", heard == [True, False, False], heard)


moving()
with contextlib.redirect_stderr(io.StringIO()) as said_:
    ra.opening(plain_, up_, low_, thick=.006, into=lambda p: ra.balls(p, (0, 0, 0), .02)), ra.opening(plain_, up_, low_ + [(0, 0), (0, .03), (0, 0), (0, 0), (0, 0)], thick=.006), ra.opening(plain_, up_, low_ + [.02, 0], thick=.006)
told("an opening that is wrong", all(x in said_.getvalue() for x in ("ends on a floor", "above the upper one", "mm apart")), said_.getvalue())
even_ = ra.melt(plain_, lambda p: ra.balls(np.c_[np.abs(p[:, 0]), p[:, 1:]], (.05, -.07, .04), (.02, .03, .035)), .03)
told("what is even stays so when it is melted", max(off(even_(.11 * way_), even_(way_ * [-.11, .11, .11])), off(ra.melt(even_, eyes_, .02)(.1 * way_), ra.melt(even_, eyes_, .02)(way_ * [-.1, .1, .1]))) < 1e-6)
near, second, own = ra.cells(p, .2)
told("cells and noise", (near <= second).all() and 0 <= own.min() and own.max() <= 1 and abs(ra.noise(p, .1).std() - .33) < .05 and ra.noise(p, .1, ridge=True).min() >= 0 and off(ra.noise(p, .1), ra.noise(p, .1, seed=1)) > .3)
# Grain finer than the pixels it is painted on is told, once, and so is one drawn out that is so fine across; coarser grain and strewn points are not. Pixels .8 mm apart.
pixels = np.stack(np.meshgrid(np.arange(300) * 8e-4, np.arange(200) * 8e-4), -1)
round_ = np.stack([.3 * np.sin(pixels[..., 0] / .3), pixels[..., 1], .3 * np.cos(pixels[..., 0] / .3)], -1)
heard = []
for call in (lambda: ra.cells(pixels, .0007), lambda: ra.cells(pixels, .0007), lambda: ra.noise(round_[np.hypot(*(pixels - .08).transpose(2, 0, 1)) < .07], .0006),
             lambda: ra.cells(pixels, .0022), lambda: ra.noise(pixels, (.02, .0005)), lambda: ra.noise(np.random.default_rng(3).random((60000, 3)), .0007), lambda: ra.cells(pixels[:9], .0007)):
    with contextlib.redirect_stderr(io.StringIO()) as said_:
        call()
    heard.append(said_.getvalue())
told("grain finer than the pixels", [bool(x) for x in heard] == [True, False, True, False, True, False, False] and "a pixel wide" in heard[4] and "3.6 pixels a mm" in heard[0], heard)
told("nothing asked and one place", ra.noise(np.zeros((0, 3))).shape == (0,) and ra.outline(np.zeros((0, 2)), square).shape == (0,) and np.shape(ra.strokes((0, 0, 0), [a, b])) == ())
for name, call, word in (("noise of one column", lambda: ra.noise(np.zeros(5)), "p is (5,)"), ("noise at NaN", lambda: ra.noise([[0, 0, 0], [0, np.nan, 0]]), "p[1"), ("no size", lambda: ra.noise(p, 0), "size"), ("words", lambda: ra.noise("here"), "p "),
                         ("half an octave", lambda: ra.noise(p, octaves=0), "octaves"), ("three sizes on the flat", lambda: ra.cells(p[:, :2], (1, 1, 1)), "size"), ("jitter", lambda: ra.cells(p, jitter=2), "jitter"),
                         ("a flat line in room", lambda: ra.strokes(p, square), "line 0 is (4, 2)"), ("radii of another line", lambda: ra.strokes(p, [a, b], [1, 2, 3]), "r of line 0 is (3,)"), ("a line below nothing", lambda: ra.strokes(p, [a, b], -1), "0 or more"),
                         ("melt by place", lambda: ra.strokes(p, [a, b], melt=np.ones(9)), "melt"), ("no line", lambda: ra.strokes(p, []), "no line"), ("an outline of two", lambda: ra.outline(p[:, :2], square[:2]), "3 points"), ("an outline in room", lambda: ra.outline(p, square), "p is (4000, 3)"),
                         ("a ball of nothing", lambda: ra.balls(p, a, 0), "over 0"), ("a turn that is none", lambda: ra.balls(p, a, 1, turn=np.ones((3, 3))), "turn"), ("three balls, three numbers", lambda: ra.balls(p, np.eye(3), (1, 2, 3)), "three balls"),
                         ("melt of a function and none", lambda: ra.melt(u, z, 1), "b is no function"), ("melt by an array of a function", lambda: ra.melt(u, w, z), "a function of places"), ("a section along its line", lambda: ra.strokes(p, [a, b], (1, 2), up=b - a), "between its points 0 and 1"),
                         ("a section of four", lambda: ra.strokes(p, [a, b], (1, 2, 3, 4), up=(1, 0, 0)), "r of line 0 is (4,)"), ("a section and no way", lambda: ra.strokes(p, [a, b], np.ones((2, 2))), "r of line 0 is (2, 2)"), ("melt of unlike", lambda: ra.melt(np.zeros(3), np.zeros(4), 1), "(3,)"), ("far out", lambda: ra.balls([[0, 0, 0], [2e9, 0, 0]], a, 1), "p[1"),
                         ("a stroke that misses", lambda: ra.carve(lambda p: np.ones(len(p))).stroke([(0, 0, 0), (0, .5, .1)], .001, .001).high(p), "does not come to the skin"), ("raised and cut", lambda: ra.carve().stroke([(0, 0), (1, 0)], .1, (1, -1)), "raises"),
                         ("carved with nothing", lambda: ra.carve().high(p), "nothing is drawn"), ("a line and no way out", lambda: ra.carve().stroke([a, b], .1, .1), "which way is out"), ("widths of another line", lambda: ra.carve(slab).stroke([a, b], (1, 2, 3), .1), "wide is (3,)"),
                         ("a rim by one number", lambda: ra.carve().rim([(0, 0), (1, 0)], .1, .1), "two or more"), ("a skin through nothing", lambda: ra.through([], plain_), "no line"), ("through and no form", lambda: ra.through(ring, None), "rough form"), ("a line on the other half", lambda: ra.through(ring, plain_, mirror=True), "x is over 0"),
                         ("an opening of one edge", lambda: ra.opening(plain_, up_, up_[:1]), "two points or more"), ("an opening in no form", lambda: ra.opening(ring, up_, low_), "a function of places"), ("an opening far from the skin", lambda: ra.opening(plain_, up_ + [5, 0], low_ + [5, 0]), "nearer to the form"),
                         ("a ball that is none", lambda: ra.opening(plain_, up_, low_, ball=(0, 0, 0)), "its radius"), ("a hollow that is no field", lambda: ra.opening(plain_, up_, low_, into=.1), "a field of yours"), ("part by another number of points", lambda: ra.opening(plain_, up_, low_, part=[1, 1, 1]), "one for each of the 5"), ("a fold going back", lambda: ra.opening(plain_, up_, low_, over=[(0, 0), (.01, .001), (.005, 0)]), "further off"),
                         ("a skin of one flat line", lambda: ra.through([[(-.06, -.08, 0), (0, -.1, 0), (.06, -.08, 0)]], plain_), "one plane"), ("a rough form that says nothing", lambda: ra.through(ring, lambda p: 0 * p[:, 0]), "which way is out"), ("a mesh that is carved, as a field", lambda: ra.carve(open_)(np.zeros((1, 3))), "m.point_ways()"), ("a curve of one point", lambda: ra.curve([(0, 0)], .1), "two or more")):
    try:
        call()
        told(name, False, "nothing is said")
    except ra.Wrong as e:
        told(name, word in str(e) and "\n" not in str(e), str(e)[:150])
r = subprocess.run([sys.executable, "-c", "import relay_art as ra, numpy as np\ntry: ra.noise(np.zeros((1, 3)))\nexcept ra.Wrong as e: print(e)"], env={**os.environ, "RELAY_ART": "/bin/true", "PYTHONPATH": os.path.dirname(ra.__file__)}, capture_output=True, text=True)
told("a program without them", "/bin/true is older" in r.stdout and r.stdout.count("\n") == 1, r.stdout[:200] + r.stderr[-200:])
# The middle of a flat side, seen from the front: what Blender 5 shows of it (studio lamps, Khronos PBR Neutral), as measured once.
for name, look, is_ in (("a grey metal", {"color": [.5, .5, .5], "rough": .4, "metal": 1}, 61), ("a bronze", {"color": [.55, .42, .18], "rough": .4, "metal": 1}, 57), ("a rough grey", {"color": [.5, .5, .5], "rough": .85}, 112)):
    plate = block((.054, .008, .054), (0, 0, 0), "Plate")
    seen = plate.view("front", {"Plate": look}, size=200).astype(float)
    y, x = np.nonzero(np.abs(seen - seen[-3, 2]).max(2) > 9)
    g = seen[int(np.median(y)) - 5:int(np.median(y)) + 5, int(np.median(x)) - 5:int(np.median(x)) + 5].reshape(-1, 3).mean(0) @ [.3, .59, .11]
    told(f"{name} is about as light as Blender's", abs(g - is_) < 26, f"{g:.0f}, there {is_}")

# A sleeve with a tenth more cloth than it has room for, fast at both ends, tied in the middle, an arm in it.
n, k = 60, 72
u, w = np.meshgrid(np.linspace(0, .4, n), np.arange(k) * 2 * np.pi / k, indexing="ij")
ring = np.arange(n * k).reshape(n, k)
side = np.stack([ring[:-1], np.roll(ring, -1, 1)[:-1], np.roll(ring, -1, 1)[1:], ring[1:]], -1).reshape(-1, 4)
sleeve = ra.Mesh(np.stack([.06 * np.cos(w), .06 * np.sin(w), u], -1).reshape(-1, 3), np.concatenate([side[:, :3], side[:, [0, 2, 3]]]))
hold = np.where((u < .01) | (u > .39), 1, np.where(abs(u - .2) < .008, .6, .04)).ravel()
arm = ra.surface(lambda p: np.hypot(p[:, 0], p[:, 1]) - .04, (-.05, -.05, -.05), (.05, .05, .45), .008)
worn = sleeve.settled(on=[arm], slack=.1, hold=hold)
moved = np.linalg.norm(worn.v - sleeve.v, axis=1)
told("cloth softly held folds where it lies", moved[hold == 1].max() < 1e-5 and .003 < moved[hold == .04].mean() < .04 and moved[hold == .6].mean() < moved[hold == .04].mean() * .6 and np.hypot(*worn.v[:, :2].T).min() > .038 and not worn.told.get("wrong"),
     f"{moved.mean() * 1e3:.1f} mm in the mean, {moved.max() * 1e3:.0f} at most, tied {moved[hold == .6].mean() * 1e3:.1f}, {worn.told.get('wrong')}")
# A puffed sleeve: a flat piece twice as wide as the rings it is pinned to, its closing seam one row of points, so that only the corners know its two places in the pattern.
wide = .06 * 2 * np.pi * 2
flat = np.stack([(np.arange(k) / k * wide)[None].repeat(n, 0), u * 1.3], -1).reshape(-1, 2)[sleeve.f]
flat[..., 0] += wide * ((flat[..., 0].max(1) - flat[..., 0].min(1) > wide / 2)[:, None] & (flat[..., 0] < wide / 2))
ends = np.flatnonzero((u.ravel() < .001) | (u.ravel() > .399))
puff = sleeve.copy(uv=np.float32(flat)).settled(pin=ends, rest=flat, press=9)
told("a sleeve cut twice as wide gathers", not puff.told.get("wrong") and np.hypot(*puff.v[:, :2].T).max() > .08 and np.allclose(puff.v[ends], sleeve.v[ends]), str(puff.told))
said = sleeve.copy(uv=np.float32(np.where(flat > [9, .3], [0, .3] + .4 * (flat - [0, .3]), flat))).settled(slack=.1, hold=hold).told.get("wrong", ())
told("cloth far longer than its uv is told of", any("times as long for its uv" in x["what"] for x in said), str(said)[:200])
finer = sleeve.copy(uv=np.float32(flat)).settled(pin=ends, rest=flat, press=9, finer=1, rough=True)
told("finer cloth brings its triangles and uv", len(finer.f) == 4 * len(sleeve.f) and finer.uv.shape == (len(finer.f), 3, 2) and finer.f.max() == len(finer.v) - 1 and not finer.told.get("wrong"), str(finer.told)[:200])
# The uv half as long as the cut, over a third of it, and nothing stretched in the fall: rest= is what is told of.
said = sleeve.copy(uv=np.float32(np.where(flat > [9, .3], [0, .3] + .4 * (flat - [0, .3]), flat))).settled(pin=ends, rest=flat, press=9).told.get("wrong", ())
told("uv that is not of the cut is laid to the cut", any("rest= cuts the cloth" in x["what"] for x in said), str(said)[:200])
# An awning on a pole that it was laid through, tied at two single points within it: the pole does not come through, and a pole that does is told of.
k_, u_ = 61, np.linspace(-1, 1, 61)
awn = np.stack([np.tile(u_[:, None], k_), np.tile(u_ * .7, (k_, 1)), 1.2 - np.tile(np.abs(u_ + .6) * .5, (k_, 1))], -1).reshape(-1, 3)
at_ = np.arange(k_ * k_).reshape(k_, k_)
q_ = [x.ravel() for x in (at_[:-1, :-1], at_[1:, :-1], at_[1:, 1:], at_[:-1, 1:])]
awn = ra.Mesh(np.float32(awn), np.r_[np.c_[q_[0], q_[1], q_[2]], np.c_[q_[0], q_[2], q_[3]]], mat="Cloth")



def pole(a, b, r, n=12, rows=24):
    """A closed round pole from a to b."""
    a, b = np.float64(a), np.float64(b)
    x = np.cross(b - a, (.3, .5, .8))
    x /= np.linalg.norm(x)
    y = np.cross(b - a, x) / np.linalg.norm(b - a)
    t = np.arange(n) / n * 2 * np.pi
    v = (a + (b - a) * np.linspace(0, 1, rows)[:, None])[:, None] + r * (np.cos(t)[:, None] * x + np.sin(t)[:, None] * y)
    i, j = np.arange(n * (rows - 1)).reshape(-1, n), np.arange(n)
    f = np.r_[np.c_[i.ravel(), np.roll(i, -1, 1).ravel(), i.ravel() + n], np.c_[np.roll(i, -1, 1).ravel(), np.roll(i, -1, 1).ravel() + n, i.ravel() + n],
              np.c_[np.full(n, n * rows), np.roll(j, -1), j], np.c_[np.full(n, n * rows + 1), j + n * (rows - 1), np.roll(j, -1) + n * (rows - 1)]]
    return ra.Mesh(np.float32(np.r_[v.reshape(-1, 3), [a, b]]), f, mat="Pole")


pole_ = pole((-1.2, -.42, 1.2), (1.2, -.42, 1.2), .02)
hung = awn.settled(on=[pole_], pin=[at_[6, 12], at_[-7, 12]], floor=0)
ray = ra.ask("rays", path=ra.npz(o=np.float32([[-1.3, -.42, 1.2]]), d=np.float32([[1, 0, 0]])), on=[hung], far=2.6)["arrays"]
told("a pole does not go through what hangs on it", ray["body"].reshape(-1)[0] < 0 and hung.v[:, 2].max() > 1.2, str(hung.told)[:300])
post_ = pole((0, 0, .1), (.1, .1, 1.1), .02)
told("check tells of a pole's end through a cloth", "speared" in str(ra.ask("check", path=awn + post_)) and "speared" not in str(ra.ask("check", path=hung + pole_)), str(ra.ask("check", path=awn + post_))[:600])
# The pole goes through it a step from the awning's middle; its end is 15 cm from there, and what is told is where it goes through.
told("and where the cloth is crossed, not where the pole ends", "(0.0" in (x_ := str(ra.ask("check", path=awn + pole((.02, 0, .1), (.02, 0, 1.3), .02))).split("speared")[-1].split("at ")[1][:24]) and abs(float(x_.split(",")[2].strip(" )")) - .9) < .03, x_)
# The same awning over its pole with a corner hauled to a place, lashed in the middle, and where the ground leans.
said = awn.settled(on=[pole_], pin=[at_[6, 12], at_[-7, 12]], to={int(at_[-1, -1]): (.7, .1, .6)})
told("a corner is hauled to its place as the cloth falls", np.allclose(said.v[at_[-1, -1]], (.7, .1, .6), atol=1e-5) and not said.told.get("wrong"), f"{said.v[at_[-1, -1]]} {said.told}"[:300])
lash = lambda o: np.percentile(np.hypot(o.v[at_[30], 1] + .42, o.v[at_[30], 2] - 1.2)[:24], 95)
said = awn.settled(on=[pole_], pin=[at_[6, 12], at_[-7, 12]], tie=[((0, -.42, 1.2), (1, 0, 0), .04, .04, .25)])
told("a tie closes round what hangs there", lash(said) < .6 * lash(hung) and not said.told.get("wrong"), f"{lash(said):.3f}, without {lash(hung):.3f}; {said.told}"[:300])
said = awn.settled(on=[pole_], pin=[at_[6, 12], at_[-7, 12]], gravity=(.5, 0, -.87))
told("gravity= is a way as well", (said.v - hung.v)[at_[:, -1], 0].mean() > .1, f"{(said.v - hung.v)[at_[:, -1], 0].mean():.3f}")
for what_, more_ in (("to", {"to": [1, 2, 3]}), ("tie", {"tie": [(0, 0, 1)]}), ("to", {"to": {99999: (0, 0, 0)}})):
    try:
        awn.settled(on=[pole_], **more_); said = "it was done"
    except ra.Wrong as e:
        said = str(e)
    told(f"{what_}= that is none is told of", said != "it was done" and "Traceback" not in said, said)
# Directions as a picture has them, 0 to 1, or as they are, -1 to 1: one picture in the file, and flat is flat.
y_, x_ = np.mgrid[:64, :64] / 6.
for name_, way_ in (("bumps", np.stack([np.sin(x_) * .4, np.cos(y_) * .4, np.ones_like(x_)], -1)), ("flat", np.stack([0 * x_, 0 * x_, 1 + 0 * x_], -1))):
    way_ = np.float32(way_ / np.linalg.norm(way_, axis=-1, keepdims=True))
    same_ = []
    for p_ in (np.rint((way_ * .5 + .5) * 255).astype(np.uint8), way_ * .5 + .5, way_):
        two_ = ball(20).unwrap(64); two_.looks = {"Body": {"normal": p_}}; two_.write("ways.glb")
        same_.append(np.int32(ra.read("ways.glb").looks["Body"]["normal"])[..., :3])
    told(f"a normal picture of numbers 0 to 1 is what it is, {name_}", abs(same_[0] - same_[1]).max() <= 1 and abs(same_[0] - same_[2]).max() <= 1, f"{same_[0][3, 3]} {same_[1][3, 3]} {same_[2][3, 3]}")
said = sleeve.copy(uv=np.float32(flat)).settled(pin=ends[ends > k], rest=flat, folds=8)
mid = np.hypot(*said.v[ring[n // 2], :2].T); over = mid > mid.mean()
told("folds laid across it stay", not said.told.get("wrong") and 7 <= (over & ~np.roll(over, 1)).sum() <= 9, f"{(over & ~np.roll(over, 1)).sum()} folds, {said.told}")
told("above is top", (ball().view("above") == ball().view("top")).all())
few = worn.fewer(tris=1500).unwrap(512)
folds = few.bake(worn, 512)
told("and its folds are baked onto fewer", folds["normal"].std() > 5 and few.told.get("missed", 0) < .03, str(few.told)[:150])

# As the program writes it the module knows every call: a guess is refused before anything is made, and what is there is not.
subprocess.run([os.environ["RELAY_ART"], "door", "written.py"], check=True, capture_output=True)
sys.path.insert(0, os.getcwd())
import written as wr  # noqa: E402

for who, at in (("m", "solid.box((1, 1, 1))"), ("edit", "solid.box((1, 1, 1)).edit()"), ("asset", "a"), *((k, k) for k in ("solid", "cloth", "forge", "world", "tex"))):
    try:
        ra._job("make", [], say=f"fail(str(dir({at})))")
        odd = "nothing"
    except ra.Wrong as e:
        odd = set(json.loads(e.why[e.why.index("["):e.why.rindex("]") + 1])) ^ set(wr._CALLS[who].split())
    told(f"every call of {who} is known", not odd, str(odd))
one = wr.Mesh(low.v, low.f)
told("only what is there is there", hasattr(one, "smooth") and hasattr(one, "comb") and hasattr(wr.solid, "box") and not any(hasattr(*x) for x in ((one, "nearest_to"), (wr.solid, "bx"), (wr.tex, "lik"), (wr.asset, "boltt"))))
for name, fix in wr._LEARNT.items():
    try:
        getattr(one, name)
        told(f"Blender's {name}", False, "is a call of its own now: take it out of _LEARNT")
    except AttributeError as e:
        calls = [x for x in re.findall(r"\b(?:m|ra)\.(\w+)", fix)]
        told(f"Blender's {name}", fix in str(e) and all(x in wr._CALLS["m"].split() or hasattr(wr.Mesh, x) or hasattr(wr, x) or x == "f" for x in calls), str(e))
for call, word in ((lambda: one.nearest(np.zeros((9, 3))), "a mesh has no nearest"), (lambda: one.unwarp(), "Fix: m.unwrap"), (lambda: one.decimate(9), "m.fewer(tris="), (lambda: one.vertices, "Fix: m.v"), (lambda: one.rotate(9), "m.move(rot="),
                   (lambda: wr.solid.sphere(.1), "ra.solid.ball"), (lambda: one.edit().extrud("top"), "Fix: .extrude")):
    try:
        call()
        told(word, False, "nothing is said")
    except AttributeError as e:
        told(word, word in str(e) and isinstance(e, wr.Wrong), str(e))
# Looks under a name that no triangle has.
named = ra.Mesh(low.v, low.f)
named.looks = {"Skin": {"color": "#aa7766"}}
named.write("named.glb")
said = named.told.get("wrong", [])
told("looks that nothing wears are told of", len(said) == 1 and said[0].startswith("material Body has no look; the looks given are Skin"), str(said))
named.look(show="color")
told("and in a look", said[0] in named.told.get("wrong", ()))
named.mats[0] = "Skin"
named.told = {}
named.write("named.glb")
bare = ra.Mesh(low.v, low.f)
bare.write("bare.glb")
told("but not looks that are worn, or none at all", not named.told.get("wrong") and not bare.told.get("wrong"), str((named.told, bare.told)))
# Hair on a ball that lies on a slab: hanging through the ground it stands on, or lying on it.
lies = ball(size=(.05, .05, .05), at=(0, 0, .05), mat="Skin")
way = lies.v - (0, 0, .05)
way = way / np.linalg.norm(way, axis=1, keepdims=True)
roots = np.repeat(lies.v[lies.f].mean(1), 8, 0) + np.random.default_rng(1).normal(size=(8 * len(lies.f), 3)) * 4e-4
out = roots - (0, 0, .05)
out /= np.linalg.norm(out, axis=1, keepdims=True)
flat = np.stack([-out[:, 1], out[:, 0], 0 * out[:, 0]], 1) + 1e-6
flat /= np.linalg.norm(flat, axis=1, keepdims=True)
t = np.linspace(0, 1, 8)[None, :, None]
up_, lay_ = roots[:, None] + .02 * t * out[:, None], roots[:, None] + .02 * t * (flat + .1 * out)[:, None]
for what, hair, stands, sinks in (("standing", up_, 90, True), ("lying", lay_, 6, False)):
    fur_ = lies.strands("fur", lines=hair, tris=8000)
    told(f"how {what} hair stands is told", abs(float(fur_.told["stand"].split()[0]) - stands) < 4, fur_.told["stand"])
    whole = lies + fur_
    whole.write("fur.glb")
    said = whole.told.get("wrong", [])
    told(f"{what} hair under the ground: {sinks}", any("under z = 0, where Skin stands" in x for x in said) == sinks, str(said))
    under = ra.ask("look", path="fur.glb", show="color", from_="front").get("under", "")
    told("and a look says how deep", ("Fur goes" in under) == sinks, under)
above = up_.copy()
above[..., 2] = np.maximum(above[..., 2], 0)
fur_ = lies.strands("fur", lines=above, tris=8000)
told("strips go no lower than their hairs", fur_.v[:, 2].min() > -5e-4, f"{fur_.v[:, 2].min() * 1e3:.2f} mm")
face = np.cross(*(fur_.v[fur_.f[:, k]] - fur_.v[fur_.f[:, 0]] for k in (1, 2)))
large = np.linalg.norm(face, axis=1)
face, skin_ = face / np.maximum(large, 1e-20)[:, None], fur_.v[fur_.f].mean(1) - (0, 0, .05)
steep = (large > 1e-6) & (np.abs((face * skin_).sum(1)) < .3 * np.linalg.norm(skin_, axis=1)) & (fur_.v[fur_.f].min(1)[:, 2] > .02)
told("a card that stands is lit by its own face", steep.sum() > 50 and np.percentile((fur_.n[steep].mean(1) * face[steep]).sum(1), 10) > .5, f"{steep.sum()} of them, {np.percentile((fur_.n[steep].mean(1) * face[steep]).sum(1), 10):.2f}")

# A form cut into flat pieces, sewn, let fall as such cloth; its seams known after.
def cross_(p):
    q = np.abs(p[:, 0])
    return np.minimum(np.hypot(p[:, 0], p[:, 1]) - .15, np.hypot(p[:, 1] * 1.25, (p[:, 2] - .1 + .5 * np.maximum(q - .1, 0)) * .9) - .075)
form_ = ra.surface(cross_, (-.5, -.25, -.35), (.5, .25, .35), .011, mat="Shirt")
c_ = form_.v[form_.f].mean(1)
on_ = (np.abs(c_[:, 0]) < .42) & (np.abs(c_[:, 2]) < .25)
used_, f_ = np.unique(form_.f[on_], return_inverse=True)
form_ = ra.Mesh(form_.v[used_], f_.reshape(-1, 3), mat="Shirt")
arm_ = lambda p: np.abs(p[:, 0]) - .16
cut_ = {"armhole": arm_, "side": (lambda p: p[:, 1] - .012, lambda p: np.where((arm_(p) < .001) & (p[:, 2] < .1), 1, -1)), "shoulder": (lambda p: p[:, 1], lambda p: np.where((arm_(p) < .001) & (p[:, 2] > .1), 1, -1)),
        "under": (lambda p: p[:, 1] - .001, lambda p: np.where((arm_(p) > -.001) & (p[:, 2] < .1 - .5 * np.maximum(np.abs(p[:, 0]) - .1, 0)), 1, -1))}
sewn_ = form_.tailored(cut_, along=lambda p: np.where((arm_(p) > 0)[:, None], np.c_[-np.sign(p[:, 0]), p[:, 0] * 0, p[:, 0] * 0 + .5], [0, 0, 1.]))
long_v = np.linalg.norm(sewn_.v[sewn_.f[:, 1]] - sewn_.v[sewn_.f[:, 0]], axis=1)
long_u = np.linalg.norm(sewn_.uv[:, 1] - sewn_.uv[:, 0], axis=1)
told("a form cut into four pieces as large as it is", sewn_.piece.max() == 3 and np.percentile(np.abs(long_u / np.maximum(long_v, 1e-9) - 1), 90) < .06 and set(sewn_.lines) == set(cut_), f"{sewn_.piece.max() + 1}, {np.percentile(np.abs(long_u / np.maximum(long_v, 1e-9) - 1), 90):.3f}, {sewn_.told}")
told("and it says where each point came from", np.abs(sewn_.carried(form_.v) - sewn_.v).max() < .004)
top_ = np.flatnonzero(sewn_.v[:, 2] > .235)
fell_ = sewn_.settled(pin=top_, rest=sewn_.uv, hold=np.where(np.abs(sewn_.v[:, 0]) > .4, 1., 0), fabric="linen")
told("sewn where two seams meet the armhole beside each other it falls and is not torn", np.isfinite(fell_.v).all() and np.abs(fell_.v - sewn_.v).max() < .2, str(fell_.told))
far_, along_, side_ = fell_.by_line("armhole")
told("metres from a seam, and along it", far_[np.unique(fell_.lines["armhole"])].max() == 0 and set(np.unique(side_)) == {-1, 0, 1} and .3 < along_.max() < .8 and abs(far_.max() - .3) < .15, f"{far_.max():.2f} {along_.max():.2f}")
back_ = fell_.plate(.002)
told("its plate has the cloth's own uv on both faces", back_.uv is not None and np.array_equal(back_.uv[:len(fell_.f)], fell_.uv) and np.isfinite(back_.uv).all() and np.array_equal(back_.uv[len(fell_.f):2 * len(fell_.f)], fell_.uv[:, ::-1]))
flat_ = fell_.copy(uv=(fell_.uv - fell_.uv.min((0, 1))) / np.ptp(fell_.uv, axis=(0, 1)).max() * .96 + .02, n=None)
seen_ = flat_.bake(size=256, want="mask", by={"cloth": fell_.uv, "far": far_})
is_ = seen_["mask"].reshape(256, 256, -1)[..., 0] > 0
u_ = (np.arange(256) + .5) / 256
want_ = (u_ - .02) / .96 * np.ptp(fell_.uv, axis=(0, 1)).max() + fell_.uv[..., 0].min()
told("numbers by corner are baked as they are", np.percentile(np.abs(seen_["cloth"][..., 0] - want_[None])[is_], 90) < .006, f"{np.percentile(np.abs(seen_['cloth'][..., 0] - want_[None])[is_], 90):.4f}")
for how, many in (({"thick": .002}, 2), ({"finer": 1}, 4), ({"finer": 1, "thick": .002}, 8)):
    more_ = shell_.settled(floor=float(shell_.v[:, 2].min()) - .01, rough=True, **how)
    told(f"settled({how}) says whose each point is", len(more_.f) >= many * len(shell_.f) and np.array_equal(more_.carried(np.arange(len(shell_.v), dtype=float))[:len(shell_.v)], np.arange(len(shell_.v))) and len(more_.side) == len(more_.v), f"{more_}")
rough_ = np.random.default_rng(3).normal(size=(1600, 3)) * (0, 0, .0008)
g_ = np.stack(np.meshgrid(np.linspace(-.1, .1, 40), np.linspace(-.1, .1, 40), indexing="ij"), -1).reshape(-1, 2)
i_ = np.arange(1600).reshape(40, 40)
g_ = ra.Mesh(np.c_[g_, np.full(1600, .003)] + rough_, np.concatenate([np.stack([i_[:-1, :-1], i_[1:, :-1], i_[1:, 1:]], -1).reshape(-1, 3), np.stack([i_[:-1, :-1], i_[1:, 1:], i_[:-1, 1:]], -1).reshape(-1, 3)]))
under_ = g_.copy(v=np.c_[np.float64(g_.v[:, :2]) * 1.5, np.full(1600, .0025)])
even_ = g_.smooth(.03, on=[under_], gap=.002)
told("smooth(on=) stays clear of what it lies on", even_.v[:, 2].min() > .0025 + .0019 and np.std(even_.v[:, 2]) < .0004, f"{even_.v[:, 2].min() * 1e3:.2f} mm, {np.std(even_.v[:, 2]) * 1e3:.2f}")
part_ = g_.smooth(np.where(g_.v[:, 0] > 0, .03, 0))
told("smooth() by point leaves the rest", np.abs(part_.v - g_.v)[g_.v[:, 0] < -.006].max() < 1e-6 and np.std(part_.v[g_.v[:, 0] > .02, 2]) < .0005)

# What two makers stumbled on. A stroke runs over the skin it was laid on, not over a ball that lies nearer to its line for a while.
both_ = lambda p: np.minimum(np.abs(p[:, 2]) - .01, np.linalg.norm(p - np.float64([0, .009, .019]), axis=1) - .006)
line_ = np.stack([np.linspace(-.05, .05, 41), np.zeros(41), np.full(41, .018)], 1)
over_ = ra.carve(both_, (-.06, -.03, -.02), (.06, .03, .03))
on_ = over_._on_skin(line_.copy(), np.full(41, .002), np.full(41, .016), np.array([0, 41]))[0]
told("a stroke stays on its skin", np.abs(on_[:, 2] - .01).max() < 2e-4 and np.abs(on_[:, 1]).max() < .002, on_.round(4).tolist())
ready_ = np.float32([.1, .2, .3, .25])
for what, call in (("a field that hands out ready numbers", lambda: ra.melt(lambda p: ready_, lambda p: p[:, 0], .5)(np.float32([[.1, 0, 0], [.2, 0, 0], [.3, 0, 0], [.9, 0, 0]]))),):
    try:
        call(); told(what, False, "nothing is said")
    except ra.Wrong as e:
        told(what, "ready numbers" in str(e), str(e)[:200])
# The names one writes by hand, and what they are: melt and opening.
spots_ = np.random.default_rng(2).uniform(-.03, .03, (4000, 3)).astype(np.float32)
higher_, lower_ = (lambda p, z=z: ra.strokes(p, [[[0, 0, 0], [0, 0, z]]], .01) for z in (.03, -.03))
told("smin is melt", np.array_equal(ra.smin(higher_, lower_, .01)(spots_), ra.melt(higher_, lower_, .01)(spots_)) and np.array_equal(ra.smin(higher_(spots_), lower_(spots_), .01), ra.melt(higher_(spots_), lower_(spots_), .01)))
told("smax cuts out", np.allclose(ra.smax(higher_(spots_), lower_(spots_), .01), -ra.melt(-higher_(spots_), -lower_(spots_), .01)) and (ra.smax(higher_, lower_, .004)(spots_) >= np.maximum(higher_(spots_), lower_(spots_)) - 1e-6).all())
plank_ = lambda p: np.abs(p[:, 1]) - .01                                       # noqa: E731
slit_ = [(-.015, -.01, 0), (0, -.01, .005), (.015, -.01, 0)], [(-.015, -.01, 0), (0, -.01, -.005), (.015, -.01, 0)]
told("lips and lids are openings", np.array_equal(ra.lips(plank_, *slit_, thick=.003)(spots_), ra.opening(plank_, *slit_, thick=.003)(spots_)) and np.array_equal(ra.lids(plank_, *slit_, ((0, 0, 0), .011), thick=.002)(spots_), ra.opening(plank_, *slit_, ball=((0, 0, 0), .011), thick=.002)(spots_)))
# Lines drawn under a bead beside another form come to lie round it, on this and on that: said. Straight over a lip and back under it: nothing is.
bead_ = lambda p: np.minimum(ra.balls(p, [(0, 0, 0)], .016), ra.balls(p, [(.034, 0, .004)], (.016, .03, .03))).astype(np.float32)
for what, field_, way_, word in (("a stroke in knots", bead_, [(-.010, -.004, .003), (.012, -.003, .001), (.022, .002, .006), (.040, -.004, .002)], True),
                                 ("a stroke over a lip", lambda p: np.maximum(np.abs(p[:, 2]) - .003, p[:, 1]).astype(np.float32), [(0, -.02, .004), (0, -.001, 0), (.001, -.02, -.004)], False),
                                 ("a stroke over a ball", lambda p: ra.balls(p, [(0, 0, 0)], .016), [(-.012, -.004, .002), (0, -.004, .002), (.012, -.004, .002)], False)):
    heard_ = []
    spoke_, ra._shown = ra._shown, heard_.append
    try:
        cut_ = ra.carve(field_, (-.05, -.05, -.05), (.08, .05, .05))
        cut_.stroke(way_, wide=.006, high=.001)
        cut_(np.zeros((1, 3), np.float32))
    finally:
        ra._shown = spoke_
    told(what, any("knot" in x for s_ in heard_ for x in s_.get("wrong", ())) == word, heard_)
# Lines on a skin: a groove with rolls where it is drawn, thin at its ends, a branch out of its trunk, crossings no deeper than the deepest, calls added; the same on a mesh; and a mask.
def hears(call):
    """What is said while it runs."""
    heard_, spoke_ = [], ra._shown
    ra._shown = lambda t: (heard_.extend(t.get("wrong", ())), t)[1]
    try:
        call()
        ra._at_end()                                   # what is said as a run ends
    finally:
        ra._shown = spoke_
    return " | ".join(map(str, heard_))


ball_ = lambda p: np.linalg.norm(p, axis=-1).astype(np.float32) - .1            # noqa: E731
on_ball = lambda a, b: .1 * np.stack([np.cos(a) * np.cos(b), np.sin(a) * np.cos(b), np.sin(b)], -1)     # noqa: E731
deg_ = lambda x: np.radians(np.asarray(x, float))                               # noqa: E731
over_ = lambda a: on_ball(deg_(a), 0 * deg_(a))                                 # noqa: E731
line_ = 1.15 * over_([-20, 0, 20])
w_ = ra.wrinkles(ball_, line_, .004, .002, uneven=0)
told("a wrinkle is pulled on, deep in its middle, with a roll to either side, and runs out", abs(w_.high(over_(0)) + .002) < 1.5e-4 and w_.high(on_ball(0., np.radians(1.8))) > 1e-4 and w_.high(on_ball(0., np.radians(-1.8))) > 1e-4
     and -.0013 < w_.high(over_(18.5)) < -1e-4 and w_.high(over_(25)) == 0 and abs(w_(over_(0)[None])[0] - .002) < 1.5e-4, [float(w_.high(over_(a))) for a in (0, 18.5, 25)])
up_ = [on_ball(deg_([0, 0, 0]), deg_([-15, 0, 15]))]
both_ = ra.wrinkles(ball_, [line_] + up_, .004, .002, uneven=0)
told("where two cross it is a little deeper, and the one goes on through the rolls of the other", -.0026 < both_.high(over_(0)) < -.002 and both_.high(on_ball(0., np.radians(1.2))) < -.0015, (both_.high(over_(0)), both_.high(on_ball(0., np.radians(1.2)))))
told("whichever is drawn first", off(both_.high(spots := on_ball(deg_(np.linspace(-9, 9, 999)), deg_(np.linspace(-9, 7, 999)))), ra.wrinkles(ball_, up_ + [line_], .004, .002, uneven=0).high(spots)) < 1e-7)
told("calls add up", off(ra.wrinkles(ball_, line_, .004, .002, uneven=0).veins(up_, .006, .002, uneven=0).high(spots), ra.wrinkles(ball_, line_, .004, .002, uneven=0).high(spots) + ra.veins(ball_, up_, .006, .002, uneven=0).high(spots)) < 1e-7)
tree_ = ra.veins(ball_, [line_, np.concatenate([line_[1:2], 1.1 * on_ball(deg_([4, 9]), deg_([8, 16]))])], .004, .0016, uneven=0)
told("a branch is whole where it leaves its trunk, and thinner", tree_.high(on_ball(*deg_([2., 4.]))) > .7 * .7 * .0016 and abs(tree_.high(over_(0)) - .0016) < 2e-4 and max(tree_.high(on_ball(*deg_([x, 8.]))) for x in (3, 3.5, 4, 4.5, 5)) < .00125,
     [float(tree_.high(on_ball(*deg_(x)))) for x in ([2., 4.], [0., 0.], [4., 8.])])
mask_ = ra.wrinkles(ball_, line_, .004, uneven=0).veins(up_, .004, uneven=0)
told("a mask for each", mask_.mask(over_(0), "folds") > .94 and mask_.mask(over_(8), "veins") == 0 and mask_.mask(over_(6), "wrinkles") > .94 and mask_.mask(on_ball(0., np.radians(1.8)), "wrinkles") < .06 and mask_.mask(on_ball(0., np.radians(4)), "veins") > .99 and 0 <= mask_.mask(spots).min() and mask_.mask(spots).max() <= 1)
globe_ = ra.surface(ball_, (-.11,) * 3, (.11,) * 3, .003)
told("on a mesh as on its field", off(ra.wrinkles(globe_, line_, .004, .002).high(spots), ra.wrinkles(ball_, line_, .004, .002).high(spots)) < 2.5e-4, off(ra.wrinkles(globe_, line_, .004, .002).high(spots), ra.wrinkles(ball_, line_, .004, .002).high(spots)))
told("seen from the front, and at -x too", (lambda c: c.high(np.float64([[.03, -np.sqrt(.01 - .0009), 0], [-.03, -np.sqrt(.01 - .0009), 0]])))(ra.scars(ball_, [(.03, -.02), (.03, .02)], .004, mirror=True, uneven=0)).max() < -.001)
u_, v_ = np.meshgrid(np.linspace(-12, 12, 200), np.linspace(-12, 12, 200))
picture_ = on_ball(deg_(u_), deg_(v_))
told("lines finer than a picture's pixels are told, others not", "finer than this picture's pixels" in hears(lambda: ra.wrinkles(ball_, line_, .0003).high(picture_)) and not hears(lambda: ra.wrinkles(ball_, line_, .002).high(picture_)), hears(lambda: ra.wrinkles(ball_, line_, .0003).high(picture_)))
# How far along a limb, and at which angle round it, and back.
bent_ = np.float64([(0, 0, 0), (.01, -.02, .2), (.02, .05, .4)])
limb_ = lambda p: ra.strokes(p, [ra.curve(bent_, .002), [(.2, 0, 0), (.2, 0, .3)]], r=.03)       # noqa: E731
ring_ = ra.around({"leg": bent_, "post": [(.2, 0, 0), (.2, 0, .3)]}, limb_)
along_, angle_ = np.random.default_rng(3).uniform(.1, .9, 500), np.random.default_rng(4).uniform(-179, 179, 500)
p_ = ring_.at(along_, angle_, which=np.arange(500) % 2)
which_, along2_, angle2_, far_ = ring_(p_)
told("round a limb and back", np.array_equal(which_, np.arange(500) % 2) and off(along_, along2_) < .01 and off(angle_, angle2_) < 1.5 and np.abs(limb_(p_)).max() < 1e-4 and abs(far_ - .03).max() < 2e-3, (off(along_, along2_), off(angle_, angle2_), np.abs(limb_(p_)).max()))
told("0 is its front where it stands, 90 its +x", ring_.at(.5, 0, which=1)[1] < -.029 and ring_.at(.5, 90, which=1)[0] > .229 and ring_.at(.5, 90, which=1, out=.01)[0] > .239 and ring_.names == ["leg", "post"])
meat_ = ra.flesh({"shin": ([(0, 0, 0), (0, 0, .3)], .02)}, {"calf": [(0, .02, .25), (0, .02, .1)]}, step=.008)
told("round bones and what lies on them", abs(meat_(ra.around(meat_).at([.3, .6], [0, 180]))).max() < 1e-3 and ra.around(meat_).names == ["shin"])
# A cut that goes by the skin is told, by its line; one that goes through is not, nor one that is far from all there is.
cuts_ = lambda x, r=.004: (lambda p: ra.smax(ball_(p), -ra.strokes(p, [[(x, -.02, 0), (x, .02, 0)]], r=r), .002))      # noqa: E731
skins_ = [hears(lambda: ra.surface(cuts_(x), (-.12,) * 3, (.12,) * 3, .003)) for x in (.112, .1, .3)]
told("a cut that misses is told", "of tried.py cuts nothing" in skins_[0] and " mm off the skin" in skins_[0] and not skins_[1] and not skins_[2], skins_)
half_ = lambda s: lambda p: np.maximum(cuts_(.1)(p), s * p[:, 0])               # noqa: E731
told("a form skinned in two pieces is cut in one of them", not hears(lambda: [ra.surface(half_(s), (-.12,) * 3, (.12,) * 3, .003) for s in (1, -1)]))
told("and one of functions", "cuts nothing" in hears(lambda: ra.surface(ra.smax(ball_, lambda p: .004 - np.linalg.norm(p - [.112, 0, 0], axis=1), .001), (-.12,) * 3, (.12,) * 3, .003)) and not hears(lambda: ra.surface(ra.smax(ball_, lambda p: p[:, 2] - .05, .001), (-.12,) * 3, (.12,) * 3, .003)))
told("a muscle under what is there is told", "flesh: deep does nothing" in hears(lambda: ra.flesh({"b": ([(0, 0, 0), (0, 0, .3)], .05)}, {"deep": ([(0, .01, .1), (0, .01, .15), (0, .01, .2)], (.01, .005), {"lift": None})}, step=.01))
     and not hears(lambda: ra.flesh({"b": ([(0, 0, 0), (0, 0, .3)], .05)}, {"calf": [(0, .05, .25), (0, .05, .1)]}, step=.01)))
for what, call, word in (("a line of one point", lambda: ra.wrinkles(ball_, [[(0, 0, .1)]], .004), "two points"), ("no such lines", lambda: w_.mask(spots, "hairs"), "no hairs"), ("widths of too few", lambda: ra.veins(ball_, [line_, line_], [.1]), "wide is one number"),
                         ("out to no skin", lambda: ra.around([(0, 0, 0), (0, 0, 1)]).at(.5, 0), "there is none"), ("a limb outside its form", lambda: ra.around([(1, 0, 0), (1, 0, 1)], ball_).at(.5, 0), "out of it"), ("up along the limb", lambda: ra.around([(0, 0, 0), (0, 0, 1)], up=(0, 0, 1)), "up runs along")):
    try:
        call()
        told(what, False, "nothing is said")
    except ra.Wrong as e:
        told(what, word in str(e), str(e)[:200])
# A horn breaks: what is left is closed and whole below, its break no even cut, and known by point.
horn_ = ra.surface(lambda p: ra.strokes(p, [[[0, 0, 0], [0, 0, .2]]], .02), (-.03, -.03, -.03), (.03, .03, .23), .002, mat="Horn")
for of_ in ("horn", "claw", "tooth", "bone"):
    left_ = horn_.snap((0, 0, .1), (0, 0, 1), of=of_)
    top_ = left_.v[left_.broken > 0]
    told(f"a break of {of_}", left_.mats == ["Horn"] and left_.v[:, 2].max() < .16 and np.ptp(top_[:, 2]) > .005 and 0 < (left_.core > .5).sum() < (left_.broken > 0).sum() and abs(left_.v[:, 2].min() - horn_.v[:, 2].min()) < 1e-6 and not [x for x in left_.check() if "open" in x or "ERROR" in x],
         (left_.mats, np.ptp(top_[:, 2]), left_.check()))
    dull_ = horn_.snap((0, 0, .1), (0, 0, 1), of=of_, old=1)
    brink_ = [x.v[(np.hypot(x.v[:, 0], x.v[:, 1]) > .0192) & (x.broken > 0)][:, 2].max() for x in (left_, dull_)]
    told(f"an old break of {of_} is worn round", brink_[1] < brink_[0] and not [x for x in dull_.check() if "open" in x or "ERROR" in x], (brink_, dull_.check()))
stub_ = horn_.copy(f=horn_.f[horn_.v[horn_.f][:, :, 2].mean(1) > 0], mat=horn_.mat[horn_.v[horn_.f][:, :, 2].mean(1) > 0])
left_ = stub_.snap((0, 0, .1), (0, 0, 1))
told("an open root stays open", left_.mats == ["Horn"] and -.003 < left_.v[:, 2].min() and not ((left_.v[left_.f].mean(1)[:, 2] < .002) & (np.hypot(*left_.v[left_.f].mean(1)[:, :2].T) < .015)).any(), (left_.mats, left_.v.min(0)))
rib_ = ra.surface(lambda p: ra.strokes(p, [[[0, 0, 0], [0, 0, .2]]], .02) - .0012 * np.sin(p[:, 2] * 900 + 2 * p[:, 0] / .01), (-.03, -.03, -.03), (.03, .03, .23), .001, mat="Horn")
rib_.c = np.full((len(rib_.v), 3), (92, 74, 52), np.uint8)
left_ = rib_.snap((0, 0, .1), (0, 0, 1))
told("a horn with ribs, and paler within", left_.v[:, 2].max() < .16 and left_.c[left_.core > .9].mean() > 1.3 * left_.c[left_.broken == 0].mean(), left_.v.max(0))
told("by its stuff's name", np.array_equal(horn_.snap((0, 0, .1), (0, 0, 1)).v, horn_.snap((0, 0, .1), (0, 0, 1), of="horn").v))
told("pictures of one height", {horn_.view(k, high=300).shape[0] for k in ("front", "top")} == {300})

# Glass with pictures of its own, light that stands in the air, and work cut in lots.
def pane_(name="Glass", at=0.):
    m = ra.Mesh(np.float32([[-.1, at, 0], [.1, at, 0], [.1, at, .2], [-.1, at, .2]]), [[0, 1, 2], [0, 2, 3]], mat=name)
    m.uv = np.float32([[0, 1], [1, 1], [1, 0], [0, 0]])[m.f]
    return m
across_ = np.tile(np.linspace(0, 1, 64, dtype=np.float32), (64, 1))
bumps_ = np.full((64, 64, 3), (128, 128, 255), np.uint8)
bumps_[::3, ::5, 0] = 150
glass_ = pane_()
glass_.looks = {"Glass": {"glass": across_, "color": np.full((64, 64, 3), (200, 180, 150), np.uint8), "rough": .1, "normal": bumps_, "depth": 0}}
def file_(path):
    raw = open(path, "rb").read()
    n = int.from_bytes(raw[12:16], "little")
    return json.loads(raw[20:20 + n])
told("copy(c=) takes one colour for all, as Mesh(c=) does", all(ball().copy(c=x).c.shape == (len(ball().v), 3) and len(ball().copy(c=x)._shades()) == len(ball().v) for x in ((.5, .2, .1), [.5, .2, .1], np.array([.5, .2, .1]))))
try:
    import PIL  # noqa: F401
    jpeg_ = 90
except ImportError:
    jpeg_ = None                                                          # and then all are PNG
glass_.write("glass.glb", jpeg=jpeg_)
back_ = ra.read("glass.glb").looks["Glass"]
told("a picture of clearness comes back", np.ptp(np.asarray(back_["glass"], np.float32)) > .9 * (255 if np.asarray(back_["glass"]).dtype == np.uint8 else 1), {k: getattr(x, "shape", x) for k, x in back_.items()})
told("no JPEG on glass", all(i["mimeType"] == "image/png" for i in file_("glass.glb")["images"]), [i["mimeType"] for i in file_("glass.glb")["images"]])
told("the bumps of glass to the bit", np.array_equal(np.asarray(back_["normal"])[..., :3], bumps_))
solid_ = pane_("Wood")
solid_.looks = {"Wood": {"color": (90 + 40 * np.sin(np.arange(256) / 30.)[:, None, None] + np.random.default_rng(2).normal(0, 2, (256, 256, 3))).astype(np.uint8)}}
solid_.write("wood.glb", jpeg=jpeg_)
told("JPEG elsewhere as before", ("image/jpeg" in [i["mimeType"] for i in file_("wood.glb")["images"]]) == bool(jpeg_), [i["mimeType"] for i in file_("wood.glb")["images"]])
veil_ = pane_("Veil")
veil_.looks = {"Veil": {"sheer": across_, "color": np.full((64, 64, 3), 120, np.uint8)}}
veil_.write("veil.glb")
told("a picture of see-through", file_("veil.glb")["materials"][0].get("alphaMode") == "BLEND" and "sheer" in ra.read("veil.glb").looks["Veil"], ra.read("veil.glb").looks["Veil"].keys())

def puff_(p): return np.clip(1 - (p[:, 0] ** 2 + p[:, 1] ** 2) / .01 ** 2 - (p[:, 2] / .02) ** 2, 0, 1)
glow_ = ra.glowing(puff_, (-.011, -.011, -.022), (.011, .011, .022), mat="Fire", power=3)
told("cards of light have nothing wrong", glow_.check() == [], glow_.check())
def through_(eye, way):
    """What a ray gathers of the cards: each one it meets by its own picture, glow times what is there."""
    look, way = glow_.looks["Fire"], np.asarray(way, float) / np.linalg.norm(way)
    lit, there = np.asarray(look["glow"]), 1 - np.asarray(look["sheer"], np.float32) / (255 if np.asarray(look["sheer"]).dtype == np.uint8 else 1)
    lit = np.where(lit / 255. <= .04045, lit / 255. / 12.92, ((lit / 255. + .055) / 1.055) ** 2.4) if lit.dtype == np.uint8 else lit
    t = glow_.v[glow_.f].astype(float)
    a, b, c = t[:, 0], t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]
    h = np.cross(way, c)
    d = (b * h).sum(1)
    d = np.where(np.abs(d) < 1e-12, 1e-12, d)
    u = ((eye - a) * h).sum(1) / d
    q = np.cross(eye - a, b)
    w = (q * way).sum(1) / d
    hit = (u >= 0) & (w >= 0) & (u + w <= 1)
    uv = (glow_.uv[:, 0] * (1 - u - w)[:, None] + glow_.uv[:, 1] * u[:, None] + glow_.uv[:, 2] * w[:, None])[hit]
    y, x = np.clip(((1 - uv[:, 1]) * lit.shape[0]).astype(int), 0, lit.shape[0] - 1), np.clip((uv[:, 0] * lit.shape[1]).astype(int), 0, lit.shape[1] - 1)
    return float((lit[y, x].reshape(len(y), -1).max(1) * there[y, x].reshape(len(y), -1).max(1)).sum())
dice_, got_, want_ = np.random.default_rng(4), [], []
for _ in range(300):
    way_ = dice_.normal(size=3)
    way_ /= np.linalg.norm(way_)
    at_ = dice_.uniform(-1, 1, 3) * (.006, .006, .012)
    got_.append(through_(at_ - way_ * .1, way_))
    want_.append(puff_(at_ + way_ * np.linspace(-.05, .05, 801)[:, None]).mean())
got_, want_ = np.array(got_) / np.mean(got_), np.array(want_) / np.mean(want_)
off_ = np.sqrt(np.mean((got_ - want_) ** 2)) / want_.max()                # of its brightest line; by chance alone, as many cards at any places, it is twice that
told("a ray gathers what it looks through", np.corrcoef(got_, want_)[0, 1] > .75 and off_ < .13, (np.corrcoef(got_, want_)[0, 1], off_, want_.max()))
both_ = glow_ + glass_
told("light joined to a thing keeps its pictures", {"Fire", "Glass"} <= set(both_.looks) and np.array_equal(both_.looks["Fire"]["glow"], glow_.looks["Fire"]["glow"]))
both_.write("both.glb")
told("and in a file", [m.get("alphaMode", "OPAQUE") for m in sorted(file_("both.glb")["materials"], key=lambda m: m["name"])] == ["BLEND", "OPAQUE"], file_("both.glb")["materials"])

both_.write("away.glb", far=[.5])
away_ = {m["name"]: m for m in file_("away_LOD1.glb")["materials"]}
told("far away glass is glass and light is seen through", "KHR_materials_transmission" in away_["Glass"].get("extensions", {}) and away_["Fire"].get("alphaMode") == "BLEND", away_)
far_ = np.random.default_rng(1).uniform(-1, 1, (200001, 3))
told("lots give what one call gives", np.array_equal(ra.lots(lambda p: np.sin(p).sum(1), far_), np.sin(far_).sum(1)))
two_ = ra.lots(lambda p, k: (p[:, 0] * k, p), far_, far_[:, 1])
told("lots of several", np.array_equal(two_[0], far_[:, 0] * far_[:, 1]) and np.array_equal(two_[1], far_))
told("lots of pictures, by rows", np.array_equal(ra.lots(lambda a: a * 2, np.arange(600 * 500 * 3).reshape(600, 500, 3)), np.arange(600 * 500 * 3).reshape(600, 500, 3) * 2))
kept_ = {}
def keeps_(p):
    kept_["p"] = p
    time.sleep(.0005)
    return np.linalg.norm(kept_["p"], axis=1) - .1
told("a field that keeps something of its own is right", np.array_equal(ra.surface(keeps_, (-.12,) * 3, (.12,) * 3, .002).v, ra.surface(lambda p: np.linalg.norm(p, axis=1) - .1, (-.12,) * 3, (.12,) * 3, .002).v))
# Found every time, not when two threads happen to meet: a shape that came out wrong once in fifty is never traced back to this.
room_, turns_, lock_ = np.zeros((1 << 17, 3)), [0], threading.Lock()
def one_line(p): kept_["p"] = p; return (kept_["p"] ** 2).sum(1)
def one_room(p): np.multiply(p, 2, out=room_[:len(p)]); return room_[:len(p)].sum(1)
def counts_(p): turns_[0] += 1; return p.sum(1)
def locks_(p):
    with lock_:
        kept_["p"] = p
        return kept_["p"].sum(1)
two_ = [(far_[:65536],), (far_[65536:131072],)]
for f_, free_ in ((keeps_, False), (one_line, False), (one_room, False), (counts_, True), (locks_, True), (lambda p: p.sum(1), True)):
    told(f"{f_.__name__} {'may' if free_ else 'may not'} run beside itself", all(ra._beside_itself(f_, two_) == free_ for _ in range(5)))
def late_(p):
    if threading.current_thread() is not threading.main_thread():
        raise ValueError("beside itself")
    return p.sum(1)
was_ = [True]
told("one that fails only beside itself is done again alone", np.array_equal(np.concatenate(ra._at_once(late_, two_, was_)), far_[:131072].sum(1)) and was_ == [False], was_)


# What a maker gets wrong is told, and what is well is not.
hull_ = lambda t: lambda p: np.abs(np.linalg.norm(p, axis=1) - .08) - t / 2       # noqa: E731
told("walls thinner than their cells", ["comes out torn" in str(ra.surface(hull_(t), (-.1,) * 3, (.1,) * 3, .005).told) for t in (.0035, .006, .009, .02)] == [True, True, False, False])
told("a field with its sign turned", ["hollow in it" in str(ra.surface(f_, (-.15,) * 3, (.15,) * 3, .01).told) for f_ in (lambda p: -egg(p), egg, lambda p: p[:, 2], lambda p: np.linalg.norm(p, axis=1) - 9)] == [True, False, False, False])
with contextlib.redirect_stderr(io.StringIO()) as said_:
    ra.through([[(x, y, .0866) for x, y in zip(.05 * np.cos(np.linspace(0, 6.2832, 25)), .05 * np.sin(np.linspace(0, 6.2832, 25)))], [(-.05, -.0866, 0), (0, -.1, 0), (.05, -.0866, 0)], [(0, -.0866, .05), (0, -.118, 0), (0, -.0866, -.05)]], plain_, step=.01)
told("lines that cross far apart", "one over the other: 1 and 2 by 18 mm" in said_.getvalue(), said_.getvalue())
both_ = ra.flesh({"spine": ([(0, -.4, 1), (0, .5, 1)], .03), **{f"leg_{e}": ([(.1 * k, .4, .98), (.12 * k, .35, .55)], .02) for e, k in (("l", 1), ("r", -1))}}, {"ham": ["leg .05 back", "leg .9 back"]}, step=.008)
where_ = np.random.default_rng(3).uniform([0, -.5, .5], [.3, .6, 1.1], (20000, 3))
told("a body's left is its right", np.abs(both_(where_) - both_(where_ * [-1, 1, 1])).max() < 1e-6)
ring_ = ra.surface(lambda p: np.hypot(np.hypot(p[:, 0], p[:, 1]) - .01, p[:, 2]) - .0015, (-.013,) * 3, (.013,) * 3, .001)
rings_ = ra.Mesh(np.concatenate([ring_.v + [.03 * i, .1 + .03 * k, 0] for i in range(10) for k in range(10)]), np.concatenate([ring_.f + i * len(ring_.v) for i in range(100)]), mat="Rings")
told("a large part that small ones leave nothing", ["Horn, 0." in str((horn_ + rings_).fewer(tris=t).__dict__.get("told")) for t in (1900, 20000)] == [True, False])
box_ = ra.solid.box((.6, .4, .3), at=(0, 0, .15))
toes_ = {"shoulder": (.19, 0, 1.45), "elbow": (.22, .02, 1.15), "wrist": (.24, -.03, .89), "hip": (.09, 0, .94), "knee": (.095, -.02, .5), "ankle": (.1, .03, .08), "toe": (.11, -.17, .02)}
with contextlib.redirect_stderr(io.StringIO()):
    sides_ = [ra.limbs({f"{n}_{e}": (k * x, y, z) for n, (x, y, z) in toes_.items() for e, k in (("l", w), ("r", -w))}) for w in (1, -1)]
told("left and right exchanged on a whole man", not sides_[0] and "exchanged" in str(sides_[1]), sides_)
down_ = [ball().strands("fur", tris=1500, length=x, root=(40, 20, 10), tip=(200, 160, 120)) for x in (.0005, .01)]
told("hair shorter than its strips are broad", ["mm high" in str(x.told) for x in down_] == [True, False], [x.told for x in down_])
told("fur with dark roots is not shaded twice", not [x for x in (ball() + down_[1]).check() if "dark_painted" in x])
told("edit() after dense()", "dense() after .done()" in str(box_.dense(.05).edit().done().told) and not ball().edit().done().__dict__.get("told") and not box_.edit().extrude("top", .1).done().__dict__.get("told"))
told("where a ray meets it, and how large it is", np.allclose(box_.on((.1, .1, 1)).point((0, 0, .01)), (.1, .1, .31), atol=1e-6) and np.allclose(box_.bounds(), ((-.3, -.2, 0), (.3, .2, .3)), atol=1e-6))

# Parts that turn and slide (ra.works): what a pencil says of a lever, a pin in its hole, a claw on the lever, a bolt in its groove.
def bar_(lo, hi):
    return ra.solid.box(tuple(np.subtract(hi, lo)), at=tuple(np.add(lo, hi) / 2))
base_, pin_ = bar_((-.1, -.3, 0), (.1, .3, .05)), ra.solid.rope([(-.03, 0, .1), (.03, 0, .1)], .004)
parts_ = {"base": base_, "post": bar_((-.05, -.01, .04), (-.02, .01, .12)), "lever": bar_((-.018, -.02, .09), (.018, .2, .11)), "pin": pin_, "claw": bar_((-.005, .19, .1), (.005, .28, .105)), "wall": bar_((-.1, -.3, .05), (.1, -.28, .3))}
with contextlib.redirect_stderr(io.StringIO()) as said_:
    w_ = ra.works(parts_, {"lever": ((0, 0, .1), (1, 0, 0)), "claw": ((0, .19, .1025), (1, 0, 0))}, on={"claw": "lever"})
    free_, down_, far_bar_ = w_.go({"lever": 90}), w_.go({"lever": -40}), w_.go({"lever": (0, 180), "claw": (0, 0)}, reach={"claw": "wall"})
    meant_, hand_ = w_.go({"lever": -40}, meant=["base"]), w_.go({"lever": 90}, reach={"claw": ((0, .28, .1025), (0, 0, .5))})
told("a lever that swings free is silent", free_ and not free_.hits and "nothing goes into" in str(free_), free_)
told("a lever pressed on its base", not down_ and {h["into"] for h in down_.hits} == {"base"} and down_.wrong[0].split(" goes")[0] in ("lever", "claw") and -12 < down_.hits[0]["from"][0][0]["lever"] < -7, down_)
told("what is meant is no news", bool(meant_), meant_)
told("a claw that gets to the wall goes into it only where that is not said", not [h for h in far_bar_.hits if {h["part"], h["into"]} == {"claw", "wall"}] and far_bar_.reach["claw"][0] == 0 and "claw reaches wall" in str(far_bar_), far_bar_)
told("one that does not get there, and how far off", not hand_ and abs(hand_.reach["claw"][0] - .12) < .002 and "does not reach" in str(hand_), hand_)
told("a pose is where the bones put it", np.abs(w_.at({"lever": 30, "claw": -50}).v - w_.mesh.posed({"lever": (30, 0, 0), "claw": (-50, 0, 0)}).v).max() < 1e-6 and not w_.mesh.check())
told("poses side by side", w_.view({"lever": [0, 45, 90]}, "left", near=(0, 0, .1, .6), size=128).shape[1] == 384)
groove_ = bar_((-.05, -.2, 0), (.05, .2, .05)).cut(bar_((-.0105, -.3, .04), (.0105, .15, .1)))
run_ = ra.works({"stock": groove_, "bolt": bar_((-.01, -.1, .04), (.01, 0, .06))}, slides={"bolt": (0, 1, 0)})
with contextlib.redirect_stderr(io.StringIO()):
    short_, long_ = run_.go({"bolt": .149}), run_.go({"bolt": .17})
told("a bolt in its groove, and past the end of it", bool(short_) and not long_ and abs(long_.hits[0]["from"][0][0]["bolt"] - .15) < .002, (short_, long_))
# Sheets that are open hang on closed parts: they have no inside and spoil none. A lever with a leaf on it goes as deep into its table as without, and a leaf led through a wall crosses it.
def leaf_(lo, hi, n=12):
    u, w = np.meshgrid(np.linspace(0, 1, n), np.linspace(0, 1, n), indexing="ij")
    g = np.arange(n * n).reshape(n, n)
    q = np.stack([g[:-1, :-1], g[1:, :-1], g[1:, 1:], g[:-1, 1:]], -1).reshape(-1, 4)
    v = np.stack([lo[0] + (hi[0] - lo[0]) * u, lo[1] + (hi[1] - lo[1]) * w, lo[2] + (hi[2] - lo[2]) * u * w + .004 * np.sin(6 * u)], -1)
    return ra.Mesh(np.float32(v.reshape(-1, 3)), np.r_[q[:, :3], q[:, [0, 2, 3]]])
table_, arm_2 = bar_((-.5, .05, -.2), (.5, 1, -.1)), bar_((-.02, 0, -.01), (.02, .4, .01))
with contextlib.redirect_stderr(io.StringIO()) as said_:
    bare_ = ra.works({"table": table_, "arm": arm_2}, {"arm": ((0, 0, 0), (1, 0, 0))}).go({"arm": -20})
    leafy_ = ra.works({"table": table_ + leaf_((-.4, .1, -.06), (.4, .9, -.04)) + leaf_((-.4, .1, -.19), (.4, .9, -.12)), "arm": arm_2 + leaf_((-.1, .05, .02), (.1, .3, .05))}, {"arm": ((0, 0, 0), (1, 0, 0))}).go({"arm": -20})
    paper_ = ra.works({"wall": bar_((-.3, .1, 0), (.3, .12, .3)), "page": leaf_((-.1, -.1, .1), (.1, 0, .13))}, slides={"page": (0, 1, 0)}).go({"page": .15})
told("open sheets spoil no depth", len(bare_.hits) == len(leafy_.hits) == 1 and abs(bare_.hits[0]["deep"] - leafy_.hits[0]["deep"]) < 2e-4 and abs(bare_.hits[0]["from"][0][0]["arm"] - leafy_.hits[0]["from"][0][0]["arm"]) < .2, (bare_, leafy_))
told("what a sheet crosses is told without a depth", not paper_ and not paper_.hits and [(h["part"], h["into"]) for h in paper_.crosses] == [("page", "wall")] and abs(paper_.crosses[0]["from"][0][0]["page"] - .1) < .003 and "an open sheet of page crosses wall" in str(paper_) and "deep" not in str(paper_), paper_)
told("where something hits it is said first and alone", "goes by" in str(free_) + str(short_) and "goes by" not in str(down_) + str(long_) and len(down_.wrong[0]) < 200 and down_.near, str(down_))
with contextlib.redirect_stderr(io.StringIO()) as said_:
    ra.works(parts_, {"lever": ((0, 3, .1), (1, 0, 0))})
told("a pin far from its part", "goes round that in the air" in said_.getvalue(), said_.getvalue())
# Every normal handed out has a length, at triangles without area too: two corners in one place, three in a line, and one that hangs on nothing else.
v_ = np.float32([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (.5, 0, 0), (5, 5, 5), (6, 5, 5), (7, 5, 5)])
flat_ = ra.Mesh(v_, np.array([(0, 4, 2), (4, 1, 2), (0, 2, 3), (0, 0, 2), (0, 4, 1), (5, 6, 7), (5, 5, 5)])).normals(sharp=50)
told("every normal has length 1", np.abs(np.linalg.norm(flat_.n, axis=-1) - 1).max() < 1e-5 and np.allclose(flat_.n[:5], (0, 0, 1)), flat_.n)
# Of a thin board with round edges, triangles eight times as long as high are everywhere: laid the other way none may go through the board.
def board_(half, round_, cell):
    lines = [np.unique(np.round(np.r_[np.linspace(-h, -h + round_, 3), np.linspace(-h + round_, h - round_, max(2, int(2 * h / cell)) + 1), np.linspace(h - round_, h, 3)], 7)) for h in half]
    v, f, k = [], [], 0
    for a in range(3):
        b, c = (a + 1) % 3, (a + 2) % 3
        for s in (-1, 1):
            B, C = np.meshgrid(lines[b], lines[c], indexing="ij")
            q = np.zeros((B.size, 3)); q[:, a], q[:, b], q[:, c] = s * half[a], B.ravel(), C.ravel()
            g = np.arange(B.size).reshape(B.shape) + k
            t = np.stack([g[:-1, :-1], g[1:, :-1], g[1:, 1:], g[:-1, 1:]], -1).reshape(-1, 4)
            t = np.r_[t[:, :3], t[:, [0, 2, 3]]]
            v.append(q); f.append(t if s > 0 else t[:, ::-1]); k += B.size
    v, inner = np.concatenate(v), np.array(half) - round_
    o = v - np.clip(v, -inner, inner)
    v = np.clip(v, -inner, inner) + o / np.maximum(np.linalg.norm(o, axis=1, keepdims=True), 1e-9) * round_
    v, back = np.unique(np.round(v, 7), axis=0, return_inverse=True)
    f = back.reshape(-1)[np.concatenate(f)]
    return ra.Mesh(np.float32(v), f[(f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 0] != f[:, 2])])
def within_(m, half):
    p = m.v[m.f]
    q = np.concatenate([p.mean(1), *((p[:, k] + p[:, k - 1]) / 2 for k in range(3))])
    return float((np.array(half) - np.abs(q)).min(1).max())
deep_ = [(half, error, within_(board_(half, by, cell), half), within_(board_(half, by, cell).fewer(error=error), half)) for half, by, cell, error in
         (((.284, .149, .003), .001, .05, .0001), ((.28, .15, .004), .0015, .03, .00023), ((.2, .3, .005), .0025, .05, .0001), ((.2, .3, .005), .002, .05, .0001))]
told("fewer(error=) lays nothing through a thin board", all(x < had + .0005 for _, _, had, x in deep_), deep_)
# Thousands of small pieces: the room between them is told, with what less of it gives, and a margin less than a cell of 512 is one.
many_2 = ra.solid.box((.1, .07, .03))
many_2 = ra.Mesh(np.concatenate([many_2.v + [.2 * (i % 30), .2 * (i // 30), 0] for i in range(900)]), np.concatenate([many_2.f + i * len(many_2.v) for i in range(900)])).normals()
with contextlib.redirect_stderr(io.StringIO()):
    wide_, close_, few_ = many_2.unwrap(4096), many_2.unwrap(4096, margin=8), ball().unwrap(4096)
told("what eats a picture of many small pieces", "pixels between two" in str(wide_.told.get("wrong")) and "margin=8" in str(wide_.told["wrong"]) and "wrong" not in close_.told and "wrong" not in few_.told, (wide_.told, close_.told))
told("and a small margin is a small one", close_.told["px_per_m"] > 1.15 * wide_.told["px_per_m"] and close_.told["coverage"] > 1.3 * wide_.told["coverage"], (wide_.told, close_.told))
near_ = []
high_ = many_2.copy(c=np.repeat(np.random.default_rng(1).integers(0, 2, (900, 1)) * np.ones((1, 3)), len(many_2.v) // 900, 0))
for margin_ in (8, 3):
    with contextlib.redirect_stderr(io.StringIO()) as x:
        many_2.unwrap(4096, margin=margin_).bake(high_, 4096, want="normal color")
    near_.append(x.getvalue())
told("what unwrap advises the bake takes without a word, and less it does not", "apart, along" not in near_[0] and "apart, along" in near_[1], [x[:400] for x in near_])
# A file with a lid and a flap on pivots of their own: one line says that one pose is judged. Not of a lid alone, nor of a solid.
def pivoted_(names):
    import struct
    bar_((-.1, -.1, 0), (.1, .1, .1)).write("pivots.glb")
    b = open("pivots.glb", "rb").read()
    n = struct.unpack("<I", b[12:16])[0]
    j, rest = json.loads(b[20:20 + n]), b[20 + n:]
    k = next(i for i, x in enumerate(j["nodes"]) if "mesh" in x)
    for i, x in enumerate(names):
        j["scenes"][0]["nodes"].append(len(j["nodes"]))
        j["nodes"].append({"name": x, "mesh": j["nodes"][k]["mesh"], "translation": [.3 * (i + 1), 0, 0]})
    t = json.dumps(j).encode()
    t += b" " * (-len(t) % 4)
    open("pivots.glb", "wb").write(struct.pack("<III", 0x46546C67, 2, 20 + len(t) + len(rest)) + struct.pack("<II", len(t), 0x4E4F534A) + t + rest)
    return "ra.works(..)" in str(ra.ask("check", path="pivots.glb"))
told("parts on pivots are judged in one pose, and it says so", [pivoted_(x) for x in (["Lid", "Flap_2"], ["Lid"], ["Solid", "Gateau"], [])] == [True, False, False, False])
told("some of its triangles", len(low[low.mats[0]].f) == (low.mat == 0).sum() and np.allclose(low[[0, 5]].v[low[[0, 5]].f], low.v[low.f[[0, 5]]]))

for what, call, word in (("steps for metres", lambda: box_.smooth(1), "1 m"), ("a ray beside it", lambda: box_.on((3, 0, 1)), "nothing of it"), ("a stroke in millimetres", lambda: ra.carve(egg, (-.12,) * 3, (.12,) * 3).stroke([(-.02, 0), (.02, 0)], wide=4, high=1), "wide is 4 m"), ("a pull in millimetres", lambda: ball().pulled(([(0, -.1, 0), (0, -.1, .01)], (0, 0, 6))), "6 m"),
                         ("a cell that no memory holds", lambda: ra.surface(egg, (-.12,) * 3, (.12,) * 3, .000002), "million triangles"),
                         ("light that is less than none", lambda: ra.glowing(lambda p: p[:, 0], (-1,) * 3, (1,) * 3), "light gave"), ("a room turned over", lambda: ra.glowing(puff_, (1,) * 3, (0,) * 3), "hi above lo"),
                         ("lots that give one number", lambda: ra.lots(lambda p: p.sum(), far_), "one row for each"), ("lots of unlike length", lambda: ra.lots(lambda p, n: p, far_, far_[:5]), "one row for each place"),
                         ("smax of a field and numbers", lambda: ra.smax(higher_, np.zeros(5), .01), "no function of places"), ("a break older than old", lambda: horn_.snap((0, 0, .1), (0, 0, 1), old=2), "old"), ("held more than fast", lambda: sleeve.settled(slack=.1, hold=2), "hold"), ("a hold of another length", lambda: sleeve.settled(slack=.1, hold=np.ones(5)), "hold"),
                         ("a corner that is no point", lambda: ball().copy(f=ball().f + 9999).fewer(tris=100), "points"), ("crumbs that are none", lambda: ra.surface(egg, (-.12,) * 3, (.12,) * 3, .01, crumbs=-1), "crumbs"), ("a photograph nobody knows", lambda: low.drawn_to("none"), "none"), ("by of another length", lambda: low.bake(high, 256, by={"x": np.zeros(3)}), "by: x is (3,)"), ("by that is no number", lambda: low.bake(high, 256, by={"x": np.full(len(high.v), np.nan)}), "no number"),
                         ("heights that are no square", lambda: low.dented(np.zeros((4, 8), np.float32)), "size, size"), ("a file that is none", lambda: ra.read("none.glb"), ""),
                         ("a field that is nowhere 0", lambda: ra.surface(lambda p: egg(p) + 1, (-.1,) * 3, (.1,) * 3, .01), "above 0 all over"),
                         ("locks in other units", lambda: low.strands("fur", locks=np.ones((4, 5, 3)) * 100), "begin nowhere near"), ("sheets of one line", lambda: low.strands("fur", sheets=[np.zeros((1, 5, 3))]), "2 lines or more"), ("sheets in other units", lambda: low.strands("fur", sheets=np.random.default_rng(1).random((1, 4, 5, 3)) * 100 + 50), "begin nowhere near"), ("sheets of other hair", lambda: low.strands("fur", sheets=[np.zeros((2, 5, 3))], curl=1), "and not curl"), ("a colour a sheet, one short", lambda: low.strands("fur", sheets=np.zeros((3, 2, 5, 3)), root=["#ffffff"] * 2), "2 colours for 3"),
                         ("sheets with no room", lambda: low.strands("fur", sheets=np.tile(low.v[:1, None], (1, 4, 5, 1))), "no room between"), ("locks that are points", lambda: low.strands("fur", locks=np.tile(low.v[:4, None], (1, 5, 1))), "every lock is a point"), ("locks and lines", lambda: low.strands("fur", locks=np.zeros((4, 5, 3)), lines=np.zeros((4, 5, 3))), "each in a call"),
                         ("real grass", lambda: low.strands("grass", real=True), "real=True goes with fur"), ("smooth below nothing", lambda: low.smooth(-1), "metres, over 0"), ("fur longer than the body", lambda: low.strands(length=2), "longer than all it grows on"),
                         ("a clip by bone names", lambda: o.write("SK_x.glb", clips={"Nod": {"head": np.zeros((9, 3))}}), "head, which is a bone"), ("before with no name", lambda: low.look(before=True), "name="),
                         ("view's word in look", lambda: low.look(overlay="uv"), "m.view()"), ("a face of nothing", lambda: ra.face({"horn": (0, 0, 1)}), "none of the places"), ("a face with one side", lambda: ra.face({"eye_l": (0, 0, 1)}), "both sides"), ("a place that is none", lambda: ra.face({"eye_l": (0, 1)}), "one place"), ("eyes at one place", lambda: ra.face({"eye_l": (0, 0, 1), "eye_r": (0, 0, 1)}), "are one place"),
                         ("list() of an edit", lambda: top.edit().list("top"), "answers a recipe"),
                         ("an .npz that is no mesh", lambda: (np.savez("no.npz", x=np.zeros(3)), ra.ask("check", path="no.npz")), "no array for its points"),
                         ("limbs with no name it knows", lambda: ra.limbs({"horn": (0, 0, 1)}), "none of the joints"), ("a joint that is no place", lambda: ra.limbs({"elbow_l": (0, 1)}), "one place"), ("a cord in millimetres", lambda: ra.cords([(0, 0, 0), (.1, 0, 0)], 3), "Fix: metres"), ("no line", lambda: ra.cords([], .003), "no line"), ("a pin it has not", lambda: ra.cords([(0, 0, 0), (1, 0, 0)], .003, pin=[5]), "the last also -1"), ("a strap too broad", lambda: ra.cords([(0, 0, 0), (1, 0, 0)], .001, wide=.5), "30 times"),
                         ("a grasp with no chain", lambda: ra.grasp({"wrist_l": (0, 0, 1)}, .01, ball()), "no chain"),
                         ("a sleeve with no seam that opens it", lambda: form_.tailored({"armhole": arm_}), "does not lie flat"), ("a seam that is nowhere", lambda: form_.tailored({"x": lambda p: p[:, 0] + 9}), "seam x is nowhere"), ("by a line it has not", lambda: fell_.by_line("hem"), "its lines are armhole"),
                         ("numbers by corner of another mesh", lambda: low.bake(size=64, by={"x": np.zeros((5, 3, 2))}), "by corner it is"), ("a plate of what is closed", lambda: ball().plate(.002), "no open edge"), ("a rim thinner than its plate", lambda: shell_.plate(.004, rim=.001), "no thinner than half"), ("jpeg of no kind", lambda: low.write("x.glb", jpeg=True), "1 to 100"),
                         ("a part that is not there moves", lambda: w_.go({"handle": 3}), "does not move"), ("parts on each other", lambda: ra.works(parts_, {"lever": ((0, 0, 0), (1, 0, 0))}, on={"lever": "claw", "claw": "lever"}), "on each other"),
                         ("a pin with no way", lambda: ra.works(parts_, {"lever": (0, 0, .1)}), "a place on its line"), ("millimetres for metres", lambda: run_.go({"bolt": 150}), "metres long"[:6]), ("meant for no part", lambda: w_.go({"lever": 3}, meant=["axle"]), "meant has"),
                         ("one pose asked with many", lambda: w_.at({"lever": [0, 3]}), "one number"), ("triangles it has not", lambda: low[[99999999]], "there are"), ("a stuff it has not", lambda: low["Cheese"], "no stuff"),
                         ("c of another length", lambda: ra.Mesh(low.v, low.f, c=np.zeros((5, 3))).write("x.glb"), "c is (5, 3)")):
    try:
        call()
        told(what, False, "nothing is said")
    except (ra.Wrong, OSError) as e:
        told(what, word in str(e), str(e)[:90])


def heard(call):
    """What is said in words while it runs, and what it gives."""
    ra._heard.clear()
    with contextlib.redirect_stderr(io.StringIO()) as t:
        got = call()
    return t.getvalue(), got


# What is said where something is wrong, and not where all is well.
n_ = 400
u_, w_ = np.meshgrid(np.linspace(-.05, .05, n_), np.linspace(-.05, .05, n_))
flank_ = np.stack([u_, -np.sqrt(.06 ** 2 - u_ ** 2), w_], -1)
mids_ = np.random.default_rng(1).uniform(-.04, .04, (40, 2))
on_ = [np.stack([x + np.linspace(-.005, .005, 5), -np.sqrt(.06 ** 2 - (x + np.linspace(-.005, .005, 5)) ** 2), np.full(5, z)], 1) for x, z in mids_]
off_ = [l - (0, .002, 0) for l in on_]
says_, got_ = heard(lambda: ra.strokes(flank_, off_, r=.0002))
told("lines off the skin are told, with how far", " of 40 lines lie " in says_ and "on=True" in says_, says_[:200])
says_, laid_ = heard(lambda: ra.strokes(flank_, off_, r=.0002, on=True))
dice_ = np.random.default_rng(5)
strewn_ = [flank_[i, j] + np.linspace(-.006, .006, 2)[:, None] * ra._unit(w) for (i, j), w in zip(dice_.integers(40, 360, (60, 2)), dice_.normal(size=(60, 3)))]
fingers_ = [np.array([(x, -.065, -.03), (x + .002, -.070, 0), (x, -.068, .03)]) for x in np.linspace(-.035, .035, 10)]
bones_ = [np.stack([np.full(5, x), -np.sqrt(.06 ** 2 - x ** 2) + np.full(5, .006), np.linspace(-.04, .04, 5)], 1) for x in np.linspace(-.03, .03, 9)]
told("tubes beside a skin and in it, and marks strewn through it: no word", not any(heard(lambda: ra.strokes(flank_, l, r=r))[0] for l, r in ((strewn_, .0004), (fingers_, .0036), (bones_, .005))),
     [heard(lambda: ra.strokes(flank_, l, r=r))[0][:150] for l, r in ((strewn_, .0004), (fingers_, .0036), (bones_, .005))])
told("on=True lays them on it, and nothing is said", not says_ and .8 < (laid_ < .0005).mean() / (ra.strokes(flank_, on_, r=.0002) < .0005).mean() < 1.2 and (laid_ < .0005).mean() > 5 * (got_ < .0005).mean(), f"{says_[:99]} {(laid_ < .0005).mean():.4f} {(got_ < .0005).mean():.4f} {(ra.strokes(flank_, on_, r=.0002) < .0005).mean():.4f}")
told("lines on the skin, and lines meant off it: silent", not heard(lambda: ra.strokes(flank_, on_, r=.0002))[0] and not heard(lambda: ra.strokes(flank_, off_, r=.0002, on=False))[0] and not heard(lambda: ra.strokes(flank_, [l - (0, .05, 0) for l in on_]))[0])
# Radii for all points of all lines in one array are as good as one array a line, with a section too; what fits neither is told how it is given.
lines_2, long_r = [np.cumsum(np.full((k, 3), .1), 0) + [0, .3 * k, 0] for k in (4, 7, 5)], np.linspace(.01, .05, 16)
told("one array of radii for all lines", (ra.strokes(p, lines_2, long_r) == ra.strokes(p, lines_2, np.split(long_r, [4, 11]))).all()
     and (ra.strokes(p, lines_2, np.stack([long_r, long_r / 2], 1), up=(0, 0, 1)) == ra.strokes(p, lines_2, np.split(np.stack([long_r, long_r / 2], 1), [4, 11]), up=(0, 0, 1))).all())
try:
    ra.strokes(p, lines_2, long_r[:9])
    told("radii that fit nothing", False)
except ra.Wrong as e:
    told("radii that fit nothing", "one array for all their 16 points" in str(e), e)
# Dice for whole rings are wanted, and a small trial of a picture says its sizes shortly and stops.
told("a size among counts is no pixel", not heard(lambda: ra.noise(np.stack([np.arange(9000) * .67, np.zeros(9000), np.zeros(9000)], 1), 1))[0])
x = heard(lambda: [ra.noise(pixels, s * 1e-4) for s in range(2, 11)])[0].splitlines()
told("many sizes too fine are four lines", len(x) == 4 and max(map(len, x[1:])) < 130 and "not told" in x[3], x)
x = heard(lambda: [ra.strokes(flank_[a:b], off_) for a, b in ((0, 200), (200, 400), (0, 400))])[0]
told("lines off the skin are told once, whichever places are asked", x.count("mm off the skin") == 1 and "drawn finer than that" in x, x)
told("noise too fine for a picture is told, and for cells it is not", "times the way" in heard(lambda: ra.noise(flank_, .0002))[0] and not heard(lambda: ra.surface(lambda p: np.linalg.norm(p, axis=-1) - .05 + .002 * ra.noise(p, .01), (-.07,) * 3, (.07,) * 3, .006))[0])
told("a ball turned by degrees", off(ra.balls(np.float32([[.05, 0, 0], [0, .05, 0]]), (0, 0, 0), (.05, .01, .01), turn=(0, 0, 90)), ra.balls(np.float32([[.05, 0, 0], [0, .05, 0]]), (0, 0, 0), (.01, .05, .01))) < 1e-5)
try:
    ra.balls(flank_, (0, 0, 0), .1, turn=5)
    told("a turn of one number", False)
except ra.Wrong as e:
    told("a turn of one number is refused with what it wants", "degrees about x, then y, then z" in str(e) and "turn=(0, 0, 30)" in str(e), str(e))
coats_ = [ball(24, at=(x, 0, 0)).strands("fur", length=.01, strands=2000, mat="Fur", root=c, tip=c) for x, c in ((0, "#302010"), (.3, "#c0b090"))]
told("two coats in one file: one call on both skins", "both have a Fur" in (says_ := heard(lambda: coats_[0] + coats_[1])[0]) and "one strands() on the two skins together" in says_, says_[:300])


def rods(r, soft):
    """Eight of them, 8 cm long, of a stuff that light goes into so far."""
    o = [ball(12, (r, r, .04), (.02 * i, 0, 0), mat="Horn") for i in range(8)]
    o = sum(o[1:], o[0])
    o.looks["Horn"] = {"color": "#40302a", "soft": soft}
    return heard(lambda: o.write("rods.glb"))[0]


told("whiskers that light shines through", "Horn: soft=0.002" in (says_ := rods(.0009, .002)) and "paler than their colour" in says_, says_[:300])
told("and not horns, nor whiskers with little of it", not rods(.006, .002) and not rods(.0009, .0002))
os.makedirs("held/git", exist_ok=True)
subprocess.run(["git", "init", "-q", "held/git"], check=True)
with open("held/git/.gitignore", "w") as h_:
    h_.write("out.glb\n")
opened_, asked_ = ra._opened, []
ra._opened = lambda path: asked_.append(path) or opened_("rods.glb")
for at_, is_ in (("held/big.glb", False), ("held/git/big.glb", True), ("held/git/out.glb", False)):
    with open(at_, "wb") as h_:
        h_.truncate(101 << 20)
    asked_.clear()
    with contextlib.suppress(Exception):
        ra._large(at_, None)
    told(f"{at_}, too large for GitHub: spoken of {is_}", bool(asked_) == is_)
    os.remove(at_)
ra._opened = opened_
# Ended by a cap while another program of the run was killed for want of memory: it says so, and ends as it would have.
says_ = subprocess.run([sys.executable, "-c", "import relay_art as ra, os, signal, sys\nra._killed = lambda: (ra._before + int(sys.argv[1]), 5 << 30)\nos.kill(os.getpid(), signal.SIGTERM)\nprint('on')", "1"], capture_output=True, text=True, env=(by_ := {**os.environ, "PYTHONPATH": os.path.dirname(os.path.abspath(ra.__file__))}))
none_ = subprocess.run([*says_.args[:3], "0"], capture_output=True, text=True, env=by_)
told("ended by the cap: said in words, once; ended by hand: nothing", says_.returncode == none_.returncode == -15 and "5 GB" in says_.stderr and says_.stderr.count("\n") == 1 and not none_.stderr + none_.stdout + says_.stdout, str((says_, none_))[:400])
# A cord of few sides and one of many unroll into strips: most of the picture is theirs, in few pieces.
def cords(sides, n=20):
    g, v, f = np.random.default_rng(3), [], []
    for i in range(n):
        s = np.linspace(0, g.uniform(.1, .8), 60)
        line = np.stack([s, .05 * np.sin(s * 9 + i), .05 * np.cos(s * 7 + 2 * i)], 1) + g.uniform(-.4, .4, 3)
        on = np.gradient(line, axis=0)
        u = np.cross(on, [0, 0, 1.])
        u /= np.linalg.norm(u, axis=1)[:, None]
        w, a, j = np.cross(on / np.linalg.norm(on, axis=1)[:, None], u), np.arange(sides) * 2 * np.pi / sides, np.arange(sides)
        v.append((line[:, None] + .004 * (np.cos(a)[:, None] * u[:, None] + np.sin(a)[:, None] * w[:, None])).reshape(-1, 3))
        q = [(r * sides + j, r * sides + (j + 1) % sides) for r in range(len(s) - 1)]
        f += [np.c_[x + i * 60 * sides, y + i * 60 * sides, z + i * 60 * sides] for p, k in q for x, y, z in ((p, k + sides, k), (p, p + sides, k + sides))]
    return ra.Mesh(np.concatenate(v), np.concatenate(f), mat="Cord")
for sides in (5, 6, 8, 12):
    m = cords(sides).unwrap(1024)
    told(f"cords of {sides} sides lie as strips", m.told["coverage"] > .5 and m.told["pieces"] < 150 and m.told["stretch"] < 1.5 and not m.told.get("wrong"), m.told)
told("the picture's use is told with the rest", ball().unwrap(512).told["coverage"] > .3)
# Where two stuffs touch, the other one is no detail of this one: its height and its colour are not taken, its shade is.
block = lambda at, half: ra.Mesh(np.float32([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]) * np.float32(half) + np.float32(at),
                                [t for a, b, c, d in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)) for t in ((a, b, c), (a, c, d))], mat="Body")
ash, iron = block((0, 0, 0), (.1, .1, .01)), block((.05, 0, .025), (.03, .1, .0151))
ash.mat, iron.mat = "Ash", "Iron"
low_ = ash.normals(sharp=50).unwrap(512)
got = low_.bake(ash + iron, 512, want="height normal ao mask")
told("a neighbour of another stuff is not baked onto it", np.abs(got["height"]).max() < 1e-4 and not low_.told.get("wrong"), f"{np.abs(got['height']).max() * 1e3:.2f} mm, {low_.told}")
told("and shades it", got["ao"][got["mask"] > 0].min() < 60 and got["ao"].max() > 240, f"{got['ao'][got['mask'] > 0].min()}")
stud = block((.03, 0, .01), (.02, .02, .003))
stud.mat = "Stud"
got = low_.bake(ash + stud, 512, want="height mask")
told("a small stuff laid on it that it has not is", abs(got["height"].max() - .003) < 1e-4, f"{got['height'].max() * 1e3:.2f} mm")
# An edge wider than the thing is thick: the width that finds something is named. Its picture goes by the name it was asked by, too.
thin_ = block((0, 0, 0), (.05, .002, .002)).unwrap(1024)
got = thin_.bake(size=1024, want="edge=.02")
said = [x for x in thin_.told.get("wrong", ()) if "edge=" in x]
told("an edge picture comes by the name asked and by its own", got["edge=.02"] is got["edge"] and "edge=.3" not in got)
told("one bright all over names a width that is not", len(said) == 1 and "Fix: edge=" in said[0], thin_.told)
if said:
    got = thin_.bake(size=1024, want=said[0].split("Fix: ")[1].split()[0] + " mask")
    told("and with that width nothing is said", not [x for x in thin_.told.get("wrong", ()) if "all over" in x], thin_.told)
round_ = ball(80).unwrap(1024)
round_.bake(size=512, want="edge=.002")
told("what is round all over has none at any width", "leave it out" in str(round_.told.get("wrong")), round_.told)
# A field answers a place the same whatever is asked beside it.
lay_ = ra.carve(lambda p: np.linalg.norm(p, axis=1) - .05, (-.06,) * 3, (.06,) * 3).scars([[(-.03, -.04, z), (0, -.05, z), (.03, -.04, z)] for z in (-.01, 0, .012)] + [[(-.01, .02, .045), (0, 0, .05), (.01, -.03, .04), (.0, -.05, 0)]], .008)
p = np.float32(np.random.default_rng(5).normal(size=(20000, 3)))
p *= np.float32(.05 / np.linalg.norm(p, axis=1))[:, None]
told("a carved skin answers a place the same among others", np.array_equal(lay_(p), np.concatenate([lay_(p[i:i + 37]) for i in range(0, len(p), 37)])))
m, _, said = skin(lambda p: egg(p) + 1e-7 * np.sin(len(p) * 1.7), .001)
told("two answers that differ by nothing are not told", not said, said)
# The web of a mouth's corner, thinner than the cells it is asked at, is a whole skin.
def shells(m):
    w = np.unique(m.v.round(7), axis=0, return_inverse=True)[1].ravel()[m.f]
    e = np.sort(np.r_[w[:, :2], w[:, 1:], w[:, [2, 0]]], 1)
    return len(np.unique(w)) - len(np.unique(e, axis=0)) + len(w)
ball_ = lambda p: ra.balls(p, (0, 0, 0), .1)
gape = [np.array([(x, -.1 * np.sqrt(max(1 - (x / .1) ** 2, .05)), z * np.cos(x / .07 * np.pi / 2)) for x in np.linspace(-.07, .07, 15)]) for z in (.02, -.02)]
webbed = ra.surface(ra.opening(ball_, *gape, corner=.03, thick=.006, roll=.002, into=lambda p: ra.balls(p, (0, 0, 0), (.06, .06, .02))), (-.11,) * 3, (.11,) * 3, .003)
told("a mouth's corners are not torn at large cells", shells(webbed) == 4, shells(webbed))
# Thinned by a keep= that jumps, no triangle turns its back to the skin it stands for.
bumpy = lambda p: np.linalg.norm(p, axis=1) - .1 - .006 * np.sin(p * 90).prod(1) - .002 * np.sin(p * 260).prod(1)
m = ra.surface(bumpy, (-.12,) * 3, (.12,) * 3, .0015)
for name, keep in (("a step", np.where(m.v[:, 2] > .02, 20, .3)), ("spots", np.where(np.sin(m.v * 60).prod(1) > .2, 25, .3))):
    l = m.fewer(tris=12000, keep=keep)
    at_, way = l.v[l.f].mean(1), np.cross(l.v[l.f[:, 1]] - l.v[l.f[:, 0]], l.v[l.f[:, 2]] - l.v[l.f[:, 0]])
    up_ = np.stack([bumpy(at_ + e) - bumpy(at_ - e) for e in np.eye(3, dtype=np.float32) * 5e-4], 1)
    told(f"fewer(keep=) by {name} folds nothing over", ((way * up_).sum(1) < 0).sum() < 4, f"{((way * up_).sum(1) < 0).sum()} of {len(l.f)}")
told("lots keep to floats where they were given them", ra.lots(lambda p: np.float64(p[:, 0]) * 2, np.float32(far_)).dtype == np.float32)
# A bake that ended because the limit of another program, which had started relay-art, was full is asked once more under this one's own; what fails there too is told as it is.
def ended_of(times, capped=None):
    """What bake says where the program ends for want of memory so many times, and how often it was asked."""
    line, cap, n = ra._line, ra._capped, [0]
    def one(o, again):
        n[0] += 1
        return {"ok": False, "ended": "for want of memory: full", "error": {"message": "ended for want of memory: full", "fix": "a smaller size="}} if n[0] <= times else line(o, again)
    ra._line, ra._capped = one, lambda: capped
    try:
        return ball().unwrap(128).told.get("pieces"), n[0]
    except ra.Wrong as e:
        return str(e), n[0]
    finally:
        ra._line, ra._capped = line, cap
told("ended once for another's limit, it is asked again", (x := ended_of(1))[0] and x[1] == 2, x)
told("ended twice, it is told with what makes it smaller", "want of memory" in str((x := ended_of(9))[0]) and "ask again" not in x[0] and x[1] == 2, x)
# Wood has as many pixels as before, finer across its grain; what has none, and a board's end, stay square.
def pixel(m, way):
    """Pixels a metre along a way, a triangle."""
    e, q = m.v[m.f[:, 1:]].astype(float) - m.v[m.f[:, :1]], m.uv[:, 1:].astype(float) - m.uv[:, :1]
    flat = np.abs(np.cross(e[:, 0], e[:, 1]) @ way) < 1e-3 * np.linalg.norm(np.cross(e[:, 0], e[:, 1]), axis=1)
    return np.array([np.linalg.norm(np.linalg.lstsq(a.T, way, rcond=None)[0] @ b) for a, b in zip(e[flat], q[flat])]) * 1024
board_ = ra.solid.box((.1, .8, .02))
def top(m):
    on = (m.v[m.f][:, :, 2] > m.v[:, 2].max() - 1e-4).all(1)
    return [float(np.median(pixel(ra.Mesh(m.v, m.f[on], uv=m.uv[on]), np.float64(w)))) for w in ((1, 0, 0), (0, 1, 0))]
plain_, wood_ = board_.unwrap(1024), board_.unwrap(1024, along=(0, 5, 0))
is_ = top(plain_) + top(wood_)
told("along= is finer across the grain", abs(is_[0] / is_[1] - 1) < .05 and abs(is_[2] / is_[3] / 1.7 ** 2 - 1) < .05 and is_[2] * is_[3] > .8 * is_[0] * is_[1], [round(x) for x in is_])
told("along= by triangle and by point is the same", all(off(board_.unwrap(1024, along=np.tile((0., 1, 0), (len(x), 1))).uv, wood_.uv) < 1e-4 for x in (board_.v, board_.f)))
is_ = top(board_.unwrap(1024, along=(0, 0, 1)))
told("a side its grain does not run in stays square", abs(is_[0] / is_[1] - 1) < .05, is_)
try:
    told("along= of nothing is refused", not board_.unwrap(64, along=(0, 0, 0)))
except ra.Wrong as e:
    told("along= of nothing is refused", "zeros" in str(e), e)

# Grain no wider than a pixel is said when it is drawn, whichever way the picture lies; a wide one, and what is no picture, are not.
y_, x_ = np.mgrid[:256, :256] * .0012
sheet_ = np.stack([x_, y_, 0 * x_], -1)
for q_, size_, is_ in ((sheet_, (.0011, .05, .0011), True), (sheet_, (.05, .0011, .05), True), (sheet_, (.004, .1, .004), False), (np.random.default_rng(1).random((65536, 3)), (.0011, .05, .0011), False)):
    ra._heard.clear()
    with contextlib.redirect_stderr(io.StringIO()) as said_:
        ra.noise(q_, size=size_)
    told("grain a pixel wide", ("a pixel wide" in said_.getvalue()) == is_, said_.getvalue() or size_)

# A rope round a bend is round: no side of a strand folded along its diagonal, and only its ends are edges.
a_ = np.linspace(0, 12, 300)
for r_ in (.004, .012, .02):
    m = ra.solid.rope([tuple(map(float, q)) for q in np.c_[.08 * np.cos(a_), .08 * np.sin(a_), a_ * .01]], r_)
    g = np.cross(*(m.v[m.f[:, k]].astype(float) - m.v[m.f[:, 0]] for k in (1, 2)))
    g /= np.maximum(np.linalg.norm(g, axis=1), 1e-20)[:, None]
    edge_ = np.sort(np.concatenate([m.f[:, [0, 1]], m.f[:, [1, 2]], m.f[:, [2, 0]]]).astype(np.int64), 1) @ (len(m.v), 1)
    order_ = np.argsort(edge_, kind="stable")
    two_ = np.nonzero(edge_[order_][1:] == edge_[order_][:-1])[0]
    bent_ = np.degrees(np.arccos(np.clip((g[order_[two_] % len(m.f)] * g[order_[two_ + 1] % len(m.f)]).sum(1), -1, 1)))
    told("a rope's strands are not folded", np.mean(bent_ > 75) < .02 and m.n is not None and np.mean((m.n * g[:, None]).sum(-1) > .9999) < .05, (r_, len(m.f), float(np.mean(bent_ > 75))))

# The nap of a painted cloth has its paint's colour, as that of a plain one has; paint that is no cloth gets none; and a file read and written keeps it.
two_ = np.zeros((32, 32, 3), np.uint8)
two_[:16], two_[16:] = (200, 20, 20), (20, 20, 200)
def sheet_(lo, hi, **looks):
    m = ra.Mesh([(0, 0, 0), (1, 0, 0), (1, 0, 1), (0, 0, 1)], [(0, 1, 2), (0, 2, 3)], uv=np.float32([(0, lo), (1, lo), (1, hi), (0, hi)]), mat="Cloth")
    m.looks = {"Cloth": looks}
    m.write("nap.glb")
    return ra.read("nap.glb")
for name_, lo_, hi_, paint_ in (("the upper half of its picture", .5, 1, (200, 20, 20)), ("the lower half", 0, .5, (20, 20, 200))):
    nap_, plain_ = (sheet_(lo_, hi_, color=c, sheen=.5).looks["Cloth"] for c in (two_, "#%02x%02x%02x" % paint_))
    told("painted cloth has a nap of its paint's colour: " + name_, off(nap_.get("sheen_color", 0), plain_.get("sheen_color", 1)) < .01 and off(nap_.get("sheen", 0), plain_.get("sheen", 1)) < .01, (nap_.get("sheen_color"), plain_.get("sheen_color")))
told("paint that is no cloth has no nap", "sheen" not in sheet_(0, 1, color=two_, like="oak").looks["Cloth"])
told("a nap of one's own colour stays", off(sheet_(0, 1, color=two_, sheen=.5, sheen_color=(1., 1., 1.)).looks["Cloth"].get("sheen_color", 0), (1, 1, 1)) < .01)
again_ = sheet_(0, 1, color=two_, sheen=.5, sheen_color=(.9, .3, .2))
was_ = again_.looks["Cloth"].get("sheen")
again_.write("nap2.glb")
now_ = ra.read("nap2.glb").looks["Cloth"]
told("a file read and written keeps its sheen", was_ and off(now_.get("sheen", 0), was_) < .01 and off(now_["sheen_color"], again_.looks["Cloth"]["sheen_color"]) < .01, (was_, now_.get("sheen")))

# Loose fibres and a frayed end, as spec("python") says it: off a skin where length is, for a few triangles each.
g_ = np.random.default_rng(1)
cord_ = ball(40, (.01, .01, .08), c="#96805a", mat="Rope")
at_end_ = cord_.v[:, 2] > .07
lint_ = cord_.strands("hair", mat="Loose", strands=400, tris=1600, length=.004 + .01 * g_.random(len(cord_.v)), lie=cord_.point_ways() + g_.normal(size=(len(cord_.v), 3)), wide=.0002, fly=1, edge=0)
told("loose fibres stand off for four triangles each", 400 <= len(lint_.f) <= 2000 and np.percentile(np.hypot(*lint_.v[:, :2].T), 99) > .012, (len(lint_.f), lint_.told))
fray_ = cord_.strands("hair", mat="Loose", strands=400, tris=2400, length=np.where(at_end_, .02, 0), lie=np.float32([0, 0, 1]) + .35 * g_.normal(size=(len(cord_.v), 3)), wide=.0004, fly=.6, edge=0)
told("an end frays where length is", fray_.v[:, 2].min() > .06 and fray_.v[:, 2].max() > .088, (len(fray_.f), fray_.v[:, 2].min(), fray_.v[:, 2].max()))

# A cord has the more sides the thicker it is.
many_ = [int((np.abs(ra.cords([(0, 0, 0), (.3, 0, 0)], r_, pin=[0, -1]).mesh().v[:, 0]) < .1 * r_).sum()) for r_ in (.002, .006, .02)]
told("a thick cord has more sides", many_ == [8, 10, 16], many_)

# A half cut by a field, its wall some tenths of a cell beside the plane: one closed skin when it is mirrored, no slit and no wall in it.
for cell_ in (.02, .01):
    bar_h = ra.surface(lambda p: np.maximum(ra.strokes(p, [np.array([(0, -.5, .8), (0, .5, .8)])], r=.16), -p[:, 0]), (-.05, -.8, .5), (.3, .8, 1.1), cell_).mirror("x", weld=True)
    e_ = np.unique(np.sort(np.concatenate([bar_h.f[:, [0, 1]], bar_h.f[:, [1, 2]], bar_h.f[:, [2, 0]]]), 1), axis=0, return_counts=True)[1]
    x_ = bar_h.v[bar_h.f].astype(float)
    n_ = np.cross(x_[:, 1] - x_[:, 0], x_[:, 2] - x_[:, 0])
    wall_ = (np.abs(x_[:, :, 0]) < cell_ / 3).all(1) & (np.abs(n_[:, 0]) > .8 * np.linalg.norm(n_, axis=1))
    told(f"a half by a field is mirrored to one skin, cells of {cell_}", (e_ == 2).all() and np.linalg.norm(n_[wall_], axis=1).sum() < 1e-3 and bar_h.v[np.abs(bar_h.v[:, 0]) < 1e-4, 2].max() > .959, (int((e_ != 2).sum()),))

# A door that slides through a thin post it touches at the start: in it no deeper than half of the post, and out of it behind it.
lamp_ = [ra.solid.lathe([(0, 0), (.06, 0), (.06, .02), (.045, .03), (0, .03)], mat="Iron"), ra.solid.lathe([(0, .16), (.045, .16), (.06, .17), (.02, .2), (0, .2)], mat="Iron"), ra.solid.cyl(.003, .14, at=(.045, 0, .095), mat="Iron").around(4)]
with contextlib.redirect_stderr(io.StringIO()):
    deep_ = ra.works({"body": lamp_[0] + lamp_[1] + lamp_[2], "door": ra.solid.box((.05, .003, .12), at=(0, -.047, .095), mat="Brass").bevel(.0008)}, pins={"door": ((.025, -.047, .095), (0, 0, 1))}).go({"door": (0, 110)}).hits
told("what has left a thin post is not in it in the open air", all(h["deep"] <= .003 for h in deep_), [h["deep"] for h in deep_])

# An eye shut by a shape is shut: of the ball that was seen open, no more than a speck in the corner.
at_ = (.03, -.07, .03)
ends_ = [(.0175, -.082, .03), (.045, -.074, .03)]
g_ = ra.lids(lambda p: ra.balls(p, (0, 0, 0), (.075, .085, .1)), [ends_[0], (.022, -.084, .036), (.032, -.082, .037), ends_[1]], [ends_[0], (.022, -.084, .025), (.032, -.082, .024), ends_[1]], ball=(at_, .012))
face_ = ra.surface(g_, (-.01, -.1, 0), (.07, -.04, .06), .0008)
face_.shapes = {"blink": g_.to(face_, 0)}
green_ = ball(30, (.0116,) * 3, at_, mat="Eye")
green_.looks = {"Eye": {"color": (20, 200, 20)}}
seen_ = [int((x[..., 1].astype(int) > x[..., 0].astype(int) + 25).sum()) for x in ((m + green_).view("front", near=[.03, -.08, .03, .04], size=500) for m in (face_, face_.shaped(blink=1)))]
told("lids.to(m, 0) shuts the eye", seen_[0] > 20000 and seen_[1] < .003 * seen_[0], seen_)

# Eyes too far apart are told of with nothing beside them that says how wide the face is, and a ball as large as a human's is not the one to change.
set_ = lambda apart: {"eye_l": (apart / 2, -.07, .03), "eye_r": (-apart / 2, -.07, .03), "root": (0, -.09, .03), "base": (0, -.1, -.02), "tip": (0, -.12, -.01), "lip": (0, -.1, -.043), "chin": (0, -.09, -.09)}  # noqa: E731
with contextlib.redirect_stderr(io.StringIO()), contextlib.redirect_stdout(io.StringIO()):
    wide_, sized_, fine_ = ra.face(set_(.1)), ra.face(set_(.1), ball=.012), ra.face(set_(.063), ball=.012)
told("eyes 100 mm apart are told of", any("pupil" in x for x in wide_) and not any("pupil" in x for x in fine_), (wide_, fine_))
told("and the eyes are to move, not the balls to grow", any("nearer together, and the balls" in x for x in sized_) and not any("eyeball's width" in x for x in sized_), sized_)

# What would never end is told at once, before it starts.
flag_ = ra.Mesh(np.float32([(x, 0, z) for z in np.linspace(1, 2, 20) for x in np.linspace(0, 1, 20)]), np.array([t for i in range(19) for j in range(19) for t in ((i * 20 + j, i * 20 + j + 1, i * 20 + j + 21), (i * 20 + j, i * 20 + j + 21, i * 20 + j + 20))]), mat="Flag")
ring_ = [(.11 * np.cos(a), .11 * np.sin(a), 0) for a in np.linspace(0, 2 * np.pi, 9)]
for what_, make_, word_ in (("cloth cut in centimetres", lambda: flag_.settled(pin=np.arange(380, 400), rest=flag_.v[:, [0, 2]] * 100), "centimetres"), ("a cord deep in a body in centimetres", lambda: ra.cords(ring_, .002, on=[ball(40, (10,) * 3)]), "scale=.01"),
                            ("a cord through a thing's middle", lambda: ra.cords(ring_, .002, on=[ball(40, (.5,) * 3)]), "near its skin")):
    t_ = time.time()
    try:
        make_()
        said_ = ""
    except ra.Wrong as e:
        said_ = str(e)
    told(what_ + ": refused at once", word_ in said_ and time.time() - t_ < 5, said_[:200])

# What gives no error and is seen in the result is told.
def said_of(make):
    with contextlib.redirect_stderr(io.StringIO()) as e, contextlib.redirect_stdout(io.StringIO()):
        try:
            make()
        except Exception as x:
            return f"{type(x).__name__}: {x}"
    return e.getvalue()


body_ = ball(20, (.3, .2, .9), (0, 0, .9)).rig({"spine": [(0, 0, .5), (0, 0, 1.4)]})
badge_ = ball(8, (.03,) * 3, (0, -.2, .9), mat="Badge")
glow_ = lambda p: np.exp(-(np.linalg.norm(p, axis=1) / .1) ** 2)        # noqa: E731
for what_, make_, word_ in (("a field below 0 everywhere", lambda: ra.surface(lambda p: np.full(len(p), -1.), (-.1,) * 3, (.1,) * 3, .02), "that box itself"), ("a badge 5 m from its body", lambda: badge_.move((0, -5, 0)).hung(body_), "lies"),
                            ("light cut at the walls", lambda: ra.glowing(glow_, (-.08,) * 3, (.08,) * 3, cards=16, size=256), "a larger lo..hi"), ("light in 0..255", lambda: ra.glowing(lambda p: 255 * glow_(p), (-.3,) * 3, (.3,) * 3, cards=16, size=256), "/ 255"),
                            ("a joint in centimetres", lambda: body_.rig({"spine": [(0, 0, 50), (0, 0, 140)]}), "outside of the mesh"),
                            ("bake of a list", lambda: body_.bake([badge_]), "one Mesh")):
    told(what_ + " is told", word_ in said_of(make_), said_of(make_)[:200])
for what_, make_ in (("a field", lambda: ra.surface(lambda p: np.linalg.norm(p, axis=1) - .08, (-.1,) * 3, (.1,) * 3, .01)), ("a badge on its body", lambda: badge_.hung(body_)), ("light", lambda: ra.glowing(glow_, (-.3,) * 3, (.3,) * 3, cards=16, size=256))):
    told(what_ + " as it should be: no word", not said_of(make_), said_of(make_)[:200])
x_ = np.linspace(0, .01, 50)
told("noise takes a column and numbers", not said_of(lambda: ra.noise((x_, 0, 0), .0006)) and np.array_equal(ra.noise((x_, 0, 0), .0006), ra.noise(np.c_[x_, 0 * x_, 0 * x_], .0006)))

# Cracks that come one after another, on a flat piece of 2 mm: a new one ends on an older one at a right angle, a piece has one number all over, and what is asked of a few places is as of all.
def box_(lo, hi):
    lo, hi = np.float64(lo), np.float64(hi)
    c_ = np.float64([[x, y, z] for x in (0, 1) for y in (0, 1) for z in (0, 1)])
    return ra.Mesh(np.float32(np.concatenate([(lo + (hi - lo) * c_)[list(f_)] for f_ in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3))])), np.concatenate([[(i * 4, i * 4 + 1, i * 4 + 2), (i * 4, i * 4 + 2, i * 4 + 3)] for i in range(6)]))


flat_ = ra.Mesh(np.float32([[0, 0, 0], [.2, 0, 0], [.2, .2, 0], [0, .2, 0]]), [[0, 1, 2], [0, 2, 3]])
u_ = (np.arange(800) + .5) / 800 * .2
p_ = np.float32(np.stack([*np.meshgrid(u_, u_), np.zeros((800, 800))], -1))
n_ = np.zeros_like(p_)
n_[..., 2] = 1
k_ = flat_.crackle(.002, much=.5, seed=3)
c_ = k_(p_, n_)
step_ = (c_.plate[:, 1:] != c_.plate[:, :-1]) & (np.minimum(*(c_.far[:, x] - .5 * c_.wide[:, x] for x in (slice(1, None), slice(-1)))) > 2e-4)
told("a plate ends at a crack and nowhere else", step_.mean() < 2e-5 and k_.plates > 600, f"{step_.mean():.1e} {k_}")
long_ = np.linalg.norm(k_.lines[:, 1] - k_.lines[:, 0], axis=1)
apart_ = 2 * .04 / long_.sum() / .002
told("cracks are 3 to 10 thicknesses apart", 3 < apart_ < 10, f"{apart_:.1f}")
told("a crack takes of the pixels what it is wide", abs(c_.line.sum() * (.2 / 800) ** 2 / (long_ * k_._wide).sum() - 1) < .12, f"{c_.line.sum() * (.2 / 800) ** 2 / (long_ * k_._wide).sum():.3f}")
few_, c_ = k_(p_[::97, ::31], n_[::97, ::31], pixel=.2 / 800), k_(p_, n_, pixel=.2 / 800)
told("a few places are answered as all are", all(np.array_equal(getattr(few_, x), getattr(c_, x)[::97, ::31]) for x in ("far", "plate", "line", "lift", "lost")))
bit_, wide_ = k_._rounded()
on_ = (bit_[1:, :3] == bit_[:-1, 3:6]).all(1)
told("seen near a crack goes round and grows thin by little", np.abs(np.diff(wide_))[on_].max() < .2 * wide_.max() and (unit_ := (lambda x: x / np.maximum(np.linalg.norm(x, axis=1, keepdims=True), 1e-12))(bit_[:, 3:6] - bit_[:, :3])) is not None and np.percentile((unit_[1:] * unit_[:-1]).sum(1)[on_], 2) > .97, f"{np.abs(np.diff(wide_))[on_].max() / wide_.max():.2f} {np.percentile((unit_[1:] * unit_[:-1]).sum(1)[on_], 2):.3f}")
told("down in a crack it is low and dark, its rim stands up", c_.high[c_.far < .2 * c_.wide].max() < 0 < np.median(c_.high[(c_.far > c_.wide) & (c_.far < .002)]) and c_.dark[c_.far > c_.wide + 5e-4].max() == 0, f"{c_.high[c_.far < .2 * c_.wide].max():.1e}")
end_ = np.append((k_._bit[1:, :3] != k_._bit[:-1, 3:6]).any(1), True)
told("a crack thins out towards its end", k_._ends[end_, 1].mean() < .6 * k_._ends[:, 0].mean(), f"{k_._ends[end_, 1].mean() / k_._ends[:, 0].mean():.2f}")
x_ = flat_.crackle(.002, much=.8, lost=.2, rub=lambda p: (p[:, 0] > .1) * 1., seed=3)(p_, n_).lost
told("what falls is what is rubbed, and as much as is said", abs(x_.mean() - .2) < .04 and x_[:, 400:].mean() > 2 * x_[:, :400].mean(), f"{x_.mean():.2f} {x_[:, :400].mean():.2f} {x_[:, 400:].mean():.2f}")
g_ = flat_.crackle(.002, much=.3, grain=(0, 1, 0), across=3).lines
told("along the grain", np.abs(g_[:, 1, 1] - g_[:, 0, 1]).sum() > 3 * np.abs(g_[:, 1, 0] - g_[:, 0, 0]).sum())
for what_, call_, says_ in (("no thickness", lambda: flat_.crackle(0), "thick"), ("a pull of another length", lambda: flat_.crackle(.002, pull=[1, 2, 3]), "pull is (3,)"), ("millions of plates", lambda: flat_.crackle(1e-5), "million plates"), ("a way that is none", lambda: flat_.crackle(.002, grain=(1, 2)), "grain"),
                            ("half a crack", lambda: flat_.crackle(.002, much=2), "much"), ("ways for other places", lambda: k_(p_, n_[0]), "one way for each"), ("a hand larger than the thing", lambda: flat_.touched(hand=3), "hand is 3"), ("water from nowhere", lambda: flat_.touched(source=[(9, 9, 9)]), "source"), ("a name for a mesh", lambda: flat_.touched("strap"), "other meshes")):
    try:
        call_()
        told(f"refused: {what_}", False)
    except ra.Wrong as e_:
        told(f"refused: {what_}", says_ in str(e_), str(e_)[:160])

# Where things touch: a box with a strap round it, a lid that stands over it and a nail; and a board that leans, with a rail at its foot.
chest_, lid_, strap_, nail_ = box_((-.4, -.25, 0), (.4, .25, .4)), box_((-.42, -.27, .4), (.42, .27, .45)), box_((-.03, -.256, 0), (.03, -.25, .4)), box_((.2, -.26, .3), (.21, -.25, .31))
front_ = lambda x, z: (np.float32([[x, -.25, z]]), np.float32([[0, -1, 0]]))
w_ = chest_.touched([lid_, strap_, nail_], hand=.02)
told("metres to what touches it", all(abs(w_(*front_(x, z)).touch[0] - d) < 4e-4 for x, z, d in ((.05, .2, .02), (-.2, .2, .17), (.1, .35, .05))), [float(w_(*front_(x, z)).touch[0]) for x, z in ((.05, .2), (-.2, .2), (.1, .35))])
told("a finger comes to what is open and not under a lid or beside a strap", w_(*front_(-.2, .2)).hand[0] > .95 and w_(*front_(-.2, .398)).hand[0] < .05 and w_(*front_(.0302, .2)).hand[0] < .7, [float(w_(*front_(x, z)).hand[0]) for x, z in ((-.2, .2), (-.2, .398), (.0302, .2))])
w_ = (chest_ + lid_ + nail_).touched(source=nail_)
told("rust runs from the nail down and nowhere else", w_(*front_(.205, .15)).runs[0] > .3 and w_(*front_(.205, .36)).runs[0] < .02 and w_(*front_(.3, .15)).runs[0] < .02, [float(w_(*front_(x, z)).runs[0]) for x, z in ((.205, .15), (.205, .36), (.3, .15))])
u_, v_ = np.meshgrid(np.linspace(-.3, .3, 200), np.linspace(0, .4, 200))
i_ = np.arange(40000).reshape(200, 200)
board_ = ra.Mesh(np.float32(np.stack([u_, v_, v_ * .12 + .012 * np.exp(-((v_ - .05) / .01) ** 2)], -1).reshape(-1, 3)), np.concatenate([np.stack([i_[:-1, :-1], i_[:-1, 1:], i_[1:, 1:]], -1).reshape(-1, 3), np.stack([i_[:-1, :-1], i_[1:, 1:], i_[1:, :-1]], -1).reshape(-1, 3)]))
o_ = board_.touched()(board_.v, np.float32(np.tile([0, 0, 1], (40000, 1)))).lies.reshape(200, 200)
told("water lies before the rail", o_[(v_ > .06) & (v_ < .09)].mean() > 10 * o_[v_ > .12].mean(), f"{o_[(v_ > .06) & (v_ < .09)].mean():.3f} {o_[v_ > .12].mean():.4f}")
# What is said while making names the maker's own line and the stuff, for each line and stuff anew; of a mesh that is only copied, or looked at again, it is not said twice.
def thin_(mat):
    return ra.surface(lambda p: np.maximum(np.abs(p[:, 0]) - .0005, np.abs(p[:, 1:]).max(1) - .05), (-.06,) * 3, (.06,) * 3, .004, mat=mat)


ra._heard.clear()
with contextlib.redirect_stderr(io.StringIO()) as said_:
    w_ = [thin_(x) for x in ("Stone", "Moss")]
    w_[0].copy().view(size=128)
at_ = said_.getvalue().splitlines()
told("a remark names line, caller and stuff", len(at_) == 2 and all(x.startswith("relay_art, tried.py:") and " < tried.py:" in x and f", {m}: surface: " in x for x, m in zip(at_, ("Stone", "Moss"))), at_)
# Of numbers no thing can have, each told at once; and the sensible use of the same call is without a word.
ball_, block_, flat_on = ra.solid.ball(.1), ra.solid.box((.6, .4, .3)), lambda q: np.c_[q, 0 * q[:, 0]]
sk_ = lambda p: ra.balls(p, (0, 0, 0), .1)
horn_ = lambda *z: ra.risen(sk_, lambda p: ra.strokes(p, [[(0, 0, z[0]), (0, 0, z[1])]], r=.02), at=[0, .01], high=[.003, 0])
star_ = [(np.cos(a) * .1, np.sin(a) * .1) for a in np.arange(5) * 4 * np.pi / 5]
few_ = np.random.default_rng(1).random((50, 3))
for what_, call_, says_ in (
        ("walls past each other", lambda: ball_.thicken(.11), "Fix: under 0.1"), ("walls", lambda: ball_.thicken(.01), ""), ("walls outward", lambda: ball_.thicken(-.15), ""), ("a sheet drawn out long", lambda: ra.sheet([(0, 0), (.01, 0), (.01, .01), (0, .01)], flat_on, .003).thicken(.1), ""),
        ("a bevel that eats its faces", lambda: block_.bevel(.2), "Fix: under 0.15"), ("a large bevel", lambda: block_.bevel(.1), ""), ("a plate's rim", lambda: ra.solid.box((.5, .3, .003)).bevel(.004), ""),
        ("bent with no points between", lambda: block_.bend(40), "m.dense(0.025)"), ("bent", lambda: block_.dense(.05).bend(40), ""), ("lumps on a bare box", lambda: block_.rough(.01, size=.1), "m.dense(0.025)"), ("lumps", lambda: block_.dense(.03).rough(.01, size=.1), ""),
        ("taut through the air", lambda: ball_.taut([(0, -1.1, 0), (1.1, 0, 0), (0, 1.1, 0)]), "place 0 of through="), ("taut", lambda: ball_.taut([(0, -.1, 0), (.15, 0, 0), (0, .1, 0)]), ""),
        ("four places out of turn", lambda: ra.sheet([(0, 0), (.1, .06), (.1, 0), (0, .06)], flat_on, .003), "crosses itself at [0.05, 0.03]"), ("a bow tie", lambda: ra.sheet([(0, 0), (.05, .03), (.1, .06), (.1, 0), (.05, .03), (0, .06)], flat_on, .003), ""),
        ("a star in one line", lambda: ra.sheet(star_, flat_on, .003), "goes round twice"), ("four places", lambda: ra.sheet([(0, 0), (.1, 0), (.1, .06), (0, .06)], flat_on, .003), ""),
        ("a horn off the skin", lambda: ra.surface(horn_(1, 1.2), (-.3,) * 3, (.3, .3, 1.4), .01), "0.88 m off it"), ("a horn", lambda: ra.surface(horn_(.05, .2), (-.3,) * 3, (.3, .3, .4), .01), ""), ("a piece without the horn's root", lambda: ra.surface(horn_(-.05, -.2), (-.3, -.3, 0), (.3, .3, .4), .01), ""),
        ("one end holds the other", lambda: ra.strokes(few_, [(0, 0, 0), (0, 0, .05)], r=(.1, .2)), "it is a ball"), ("a cone", lambda: ra.strokes(few_, [(0, 0, 0), (0, 0, .5)], r=(.1, .2)), ""),
        ("cracks as fine as pixels", lambda: flat_.crackle(.001, lost=.2)(p_[::4, ::4], n_[::4, ::4]), "")):
    ra._heard.clear()
    with contextlib.redirect_stderr(io.StringIO()) as said_:
        call_()
    told(f"{what_}: {'told, and what to write' if says_ else 'no word'}", says_ in said_.getvalue() if says_ else not said_.getvalue(), said_.getvalue()[:300])
try:
    ball_.thicken(2)
    told("refused: walls thicker than all of it", False)
except ra.Wrong as e_:
    told("refused: walls thicker than all of it", "t is 2 m" in str(e_), e_)
g_ = flat_.crackle(.002, much=.3, grain=np.tile([0, 1., 0], (len(flat_.v), 1)), across=3).lines
told("along a grain given by point", np.abs(g_[:, 1, 1] - g_[:, 0, 1]).sum() > 3 * np.abs(g_[:, 1, 0] - g_[:, 0, 0]).sum())
# A tube whose seam stands at 0 and at a whole turn, its ends shut: closed but for what sums leave, and so it has an outside.
turns_, up_z = np.meshgrid(np.linspace(0, 2 * np.pi, 25), np.linspace(0, .3, 9))
tube_v = np.r_[np.c_[(.05 * np.cos(turns_)).ravel(), (.05 * np.sin(turns_)).ravel(), up_z.ravel()], [[0, 0, 0], [0, 0, .3]]]
k_ = (np.arange(8)[:, None] * 25 + np.arange(24)).ravel()
tube_f = np.r_[np.c_[k_, k_ + 1, k_ + 26], np.c_[k_, k_ + 26, k_ + 25], [(225, i + 1, i) for i in range(24)], [(226, 200 + i, 201 + i) for i in range(24)]]
holds_ = lambda m: float(np.einsum("ij,ij->i", m.v[m.f[:, 0]], np.cross(m.v[m.f[:, 1]], m.v[m.f[:, 2]])).sum() / 6)
for kind_ in (np.float64, np.float32):
    tubes_ = [holds_(ra.Mesh((tube_v + .1).astype(kind_), f).outward()) for f in (tube_f, tube_f[:, ::-1])]
    told(f"outward() turns a tube with an unwelded seam, {kind_.__name__}", min(tubes_) > .002, tubes_)
sheet_ = ra.Mesh(tube_v[:225], tube_f[:384, ::-1]).outward()
told("and an open one stays as most of it was", (sheet_.f == tube_f[:384, ::-1]).all())
# What unwrap() left uncut is shaded round on its own mesh; on one made anew of its v, f and uv there are hard edges inside the pieces, and that is told with the cause.
rock_ = ra.surface(lambda p: np.linalg.norm(p * [1, .8, 1.3], axis=-1) - .25 + ra.noise(p, .12, 4) * .05 + np.abs(ra.noise(p, .05, 3, seed=4)) * .02, (-.4,) * 3, (.4,) * 3, .004)
low_ = rock_.fewer(tris=800).unwrap(2048)
says_ = [heard(lambda: m.bake(rock_, 2048, want="normal"))[0] for m in (low_, ra.Mesh(low_.v, low_.f, uv=low_.uv))]
told("hard edges inside the pieces: only on a mesh made anew", ["hard edges" in x for x in says_] == [False, True] and "made anew" in says_[1], [x[:300] for x in says_])
# A wrinkle's keen bottom is as round as the cells can show: no row of teeth. Too narrow for them it is told, and a depth below 0, which is a ridge.
def snout_(p):
    return ra.strokes(p, [[[0, -.1, 0], [0, .1, 0]]], .06)
mouth_ = [(-.03, -.155, .01), (0, -.16, -.005), (.03, -.155, .01)]
def mouthed_(wide, high, cell):
    ra._heard.clear()
    ra._ragged.clear()
    said = io.StringIO()
    with contextlib.redirect_stderr(said):
        for x in np.atleast_1d(cell):
            m = ra.surface(ra.wrinkles(snout_, [mouth_], wide, high), (-.08, -.18, -.08), (.08, -.06, .08), float(x))
        ra._raggedly()
    n = np.cross(m.v[m.f[:, 1]] - m.v[m.f[:, 0]], m.v[m.f[:, 2]] - m.v[m.f[:, 0]])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-30)
    e, t = np.sort(np.concatenate([m.f[:, :2], m.f[:, 1:], m.f[:, [2, 0]]]), 1), np.tile(np.arange(len(m.f)), 3)
    k = np.lexsort(e.T)
    e, t = e[k], t[k]
    k = np.flatnonzero((e[1:] == e[:-1]).all(1))
    near = m.v[e[k, 0], 1] < -.13
    return said.getvalue(), int(((n[t[k]] * n[t[k + 1]]).sum(1) < .2)[near].sum())
says_, keen_ = mouthed_(.007, .006, .002)
told("a mouth line .007 wide on cells of 2 mm is clean, without a word", keen_ < 15 and "wrinkles" not in says_, (keen_, says_[:200]))
for wide_, high_, word_ in ((.006, .0048, "ragged"), (.01, -.004, "ridge"), (.006, .001, "")):
    says_ = mouthed_(wide_, high_, .0028)[0]
    told(f"a line {wide_} wide, {high_} high: {word_ or 'no word'}", word_ in says_ if word_ else "wrinkles" not in says_, says_[:300])
# Two cells wide it is ragged only where it is steep; and made again on finer cells, as a head is that takes the place of the rough one, nothing of the rough one is said.
told("a shallow line two cells wide is no fault, a steep one is", ["ragged" in mouthed_(.0045, x, .0028)[0] for x in (.0021, .0036)] == [False, True])
told("nor is a narrow one that is made on finer cells too", ["ragged" in mouthed_(.0045, .0036, x)[0] for x in ((.0028, .0014), (.0014, .0028), .0028)] == [False, False, True])
# A check that finds nothing says what it has not judged, and where that is to be seen; the two pictures outlive the file that was there for one call.
def quiet_(f):
    ra._heard.clear()
    said = io.StringIO()
    with contextlib.redirect_stderr(said):
        o = f()
    return o, said.getvalue()
ball_ = ball(60)
found_, says_ = quiet_(ball_.check)
told("a silent check says what it has not judged, and where to look", not found_ and "form, proportion" in says_ and all(x in says_ and os.path.exists(x) for x in (ball_.told.get("whole", "-"), ball_.told.get("nearest", "-"))), (found_, says_))
told("and not for a trial of a few triangles, nor where it is not wanted", "whole" not in quiet_(lambda: ball(10).check())[1] and "whole" not in quiet_(lambda: ball_.check(sheets=False))[1])
was_ = ball_.look(name="SM_Sheets", sheets=[1, .2])
far_ = ball(60, size=(.05, .05, .11)).look(name="SM_Sheets", sheets=[1, .2])
told("look(sheets=) gives both as pictures, and how it was under the whole", len(was_) == len(far_) == 2 and all(x.ndim == 3 for x in far_) and len(far_[0]) > 1.4 * len(was_[0]), [x.shape for x in (*was_, *far_)])
# The nearest places show every stuff there is, small ones from the side where most of their pieces are seen; a flat end of one colour is no piece to judge while there is another.
body_ = ball(60, size=(.1, .1, .16), mat="Hide")
for x_ in (-.045, -.015, .015, .045):
    body_ = body_ + ball(16, size=(.008, .006, .012), at=(x_, .099 * (1 - (x_ / .1) ** 2) ** .5, 0), mat="Nail")
body_.look(sheets=[1, .3])
told("four nails on the far side have a place, and are seen side by side", any("] Nail: seen best" in x and "4 pieces" in x for x in body_.told["patches"]), body_.told["patches"])
def drum_(n=96, r=.1, y=.06):
    a = np.arange(n) * 2 * np.pi / n
    rim = np.c_[np.cos(a) * r, np.zeros(n), np.sin(a) * r]
    v = np.r_[*(rim + (0, y * (2 * k / 12 - 1), 0) for k in range(13)), [(0, -y, 0), (0, y, 0)]]
    i, j = np.arange(n), (np.arange(n) + 1) % n
    f = [np.c_[i + k * n, j + k * n, j + k * n + n] for k in range(12)] + [np.c_[i + k * n, j + k * n + n, i + k * n + n] for k in range(12)]
    f = np.concatenate(f + [np.c_[j, i, np.full(n, 13 * n)], np.c_[i + 12 * n, j + 12 * n, np.full(n, 13 * n + 1)]])
    return ra.Mesh(v, f, mat="Wool").outward()
drum = drum_()
drum.look(sheets=[1, .3])
at_ = [[float(y) for y in re.search(r"\[(.*?)\]", x)[1].split(",")] for x in drum.told["patches"] if "large bare" in x]
told("a large bare piece is not the flat end", at_ and abs(at_[0][1]) < .055, drum.told["patches"])
print("all well" if not bad else f"{len(bad)} BAD")
sys.exit(bool(bad))
