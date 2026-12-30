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
# A light mesh with its lower part cut away: what hangs below its end is not what it is to reach.
half_ = ball(60).copy()
over_ = half_.v[half_.f][:, :, 2].min(1) > 0
half_ = ra.Mesh(half_.v, half_.f[over_]).unwrap(512)
half_.bake(ball(300), 512, want="normal")
told("a cut edge does not set how far it looks", half_.told["cage"] < .1 * np.ptp(half_.v[:, 0]) and not half_.told.get("wrong"), str(half_.told))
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
told("one that is cut off is closed flat and says so", "goes out of lo..hi" in str(half.told) and "x = " in str(half.told) and gaps(half) == 0 and abs(half.v[:, 0].min() + .05) < .006, f"{half.told} {gaps(half)}")
steep = ra.surface(lambda p: 7 * egg(p), (-.12,) * 3, (.12,) * 3, .004)
told("a steep field is whole by itself", gaps(steep) == 0 and steep.told.get("loose", 0) > 2 and np.abs(egg(steep.v)).max() < .001, f"{steep.told} {gaps(steep)} open")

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
    told(f"{name} leaves no needles", (slim(thin_) > 30).sum() < 4 and open_(thin_) == 0 and (thin_.mat[np.abs(middle) > .006] == (middle > 0)[np.abs(middle) > .006]).all()
         and np.abs(ridged(thin_.v)).max() < .0006, f"{(slim(thin_) > 30).sum()} needles, {open_(thin_)} edges open, {np.abs(ridged(thin_.v)).max() * 1000:.2f} mm off")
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

for what, call, word in (("a photograph nobody knows", lambda: low.drawn_to("none"), "none"), ("by of another length", lambda: low.bake(high, 256, by={"x": np.zeros(3)}), "by: x is (3,)"), ("by that is no number", lambda: low.bake(high, 256, by={"x": np.full(len(high.v), np.nan)}), "no number"),
                         ("heights that are no square", lambda: low.dented(np.zeros((4, 8), np.float32)), "size, size"), ("a file that is none", lambda: ra.read("none.glb"), ""),
                         ("a field that is nowhere 0", lambda: ra.surface(lambda p: egg(p) + 1, (-.1,) * 3, (.1,) * 3, .01), "above 0 all over"),
                         ("c of another length", lambda: ra.Mesh(low.v, low.f, c=np.zeros((5, 3))).write("x.glb"), "c is (5, 3)")):
    try:
        call()
        told(what, False, "nothing is said")
    except (ra.Wrong, OSError) as e:
        told(what, word in str(e), str(e)[:90])
print("all well" if not bad else f"{len(bad)} BAD")
sys.exit(bool(bad))
