"""relay_art.py against the program itself: python3 tried.py <relay-art>. What goes there and back is the same, what is lost is told, and what is wrong is refused with its reason."""
import os
import sys
import tempfile

import numpy as np

os.environ.update(RELAY_ART=os.path.abspath(sys.argv[1]), RELAY_ART_NOW="1")
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
os.chdir(tempfile.mkdtemp())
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
told("its looks too", b.looks["Eye"]["rough"] == .1 and off(b.looks["Eye"]["color"], (64 / 255, 32 / 255, 16 / 255)) < .003, b.looks["Eye"])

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
way = lambda x: (lambda y: y / np.linalg.norm(y, axis=-1, keepdims=True))(x / 127.5 - 1)
angle = np.degrees(np.arccos((way(low.dented(small(b["p"]), normal=b["normal"])) * way(a["normal"])).sum(-1).clip(-1, 1)))[on]
told("heights give the relief that triangles do", np.median(angle) < 1 and np.percentile(angle, 95) < 3, f"{np.median(angle):.2f} and {np.percentile(angle, 95):.2f} degrees")

# Where most of an egg is to be fine by many shades of it, and its underside coarse, what is seen is fine.
egg = ball()
side = egg.v[egg.f].mean(1)[:, 2] / .08
u = egg.unwrap(1024, dense=np.where(side < -.35, .2, 1 + .1 * np.random.default_rng(1).random(len(side))))
e, p = u.uv[:, 1:] - u.uv[:, :1], u.v[u.f[:, 1:]] - u.v[u.f[:, :1]]
fine = np.sqrt(np.abs(e[:, 0, 0] * e[:, 1, 1] - e[:, 0, 1] * e[:, 1, 0]) / np.maximum(np.linalg.norm(np.cross(p[:, 0], p[:, 1]), axis=1), 1e-12))
told("a coarse underside does not blur what is seen", np.median(fine[side > 0]) > 3 * np.median(fine[side < -.8]), f"{np.percentile(fine[side > 0], 5):.3g} {np.median(fine[side < -.8]):.3g}")

for what, call, word in (("by of another length", lambda: low.bake(high, 256, by={"x": np.zeros(3)}), "by: x is (3,)"), ("by that is no number", lambda: low.bake(high, 256, by={"x": np.full(len(high.v), np.nan)}), "no number"),
                         ("heights that are no square", lambda: low.dented(np.zeros((4, 8), np.float32)), "size, size"), ("a file that is none", lambda: ra.read("none.glb"), ""),
                         ("c of another length", lambda: ra.Mesh(low.v, low.f, c=np.zeros((5, 3))).write("x.glb"), "c is (5, 3)")):
    try:
        call()
        told(what, False, "nothing is said")
    except (ra.Wrong, OSError) as e:
        told(what, word in str(e), str(e)[:90])
print("all well" if not bad else f"{len(bad)} BAD")
sys.exit(bool(bad))
