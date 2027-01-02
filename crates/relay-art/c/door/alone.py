"""What the tool makes by itself is right by its own check: python3 alone.py <relay-art> [name ..]. Every means, with sensible numbers and nothing wrong, through m.check(), and no remark is
allowed: one would send a maker to mend what the tool made. A means that is in none of the lists below is BAD: whoever makes one says here how it is made."""
import atexit
import contextlib
import io
import os
import shutil
import subprocess
import sys
import tempfile
import time

import numpy as np

PROGRAM = os.path.abspath(sys.argv[1])
os.chdir(tempfile.mkdtemp())
atexit.register(shutil.rmtree, os.getcwd(), True)
os.environ.update(RELAY_ART=PROGRAM, RELAY_ART_NOW="1", RELAY_ART_SOCKET=os.path.abspath("s"), XDG_CACHE_HOME=os.path.abspath("store"))
subprocess.run([PROGRAM, "door", "relay_art.py"], check=True, stdout=subprocess.DEVNULL)
sys.path.insert(0, os.getcwd())
import relay_art as ra  # noqa: E402

bad, MADE, only = [], {}, sys.argv[2:]
dice = np.random.default_rng(1)


def made(*names):
    """What follows makes a thing by these means, or several, each by its name."""
    def to(f):
        MADE[f] = names
        return f
    return to


# ---- what they are tried on
def ball(r=.1, at=(0, 0, 0), cell=None, mat="Body"):
    r = np.broadcast_to(np.float64(r), 3)
    return ra.surface(lambda p: ra.balls(p, at, r), at - r * 1.2, at + r * 1.2, cell or r.min() / 12, mat=mat)


def painted(m, mat=None, **looks):
    m.looks = {**m.looks, mat or m.mats[0]: {"color": (150, 110, 80), "rough": .7, **looks}}
    return m


def grid(wide, high, n=40, z=0., mat="Cloth", up=False):
    x, y = np.meshgrid(np.linspace(-wide / 2, wide / 2, n), np.linspace(-high / 2, high / 2, n))
    i = (np.arange(n - 1)[:, None] * n + np.arange(n - 1)).ravel()
    v = np.c_[x.ravel(), y.ravel(), np.full(n * n, z)]
    return ra.Mesh(v[:, [0, 2, 1]] if up else v, np.r_[np.c_[i, i + 1, i + n + 1], np.c_[i, i + n + 1, i + n]], uv=np.c_[x.ravel() / wide + .5, y.ravel() / high + .5], mat=mat)


def line(a, b, n=24):
    return np.linspace(a, b, n)


turns_ = np.linspace(0, 6 * np.pi, 120)
COIL = np.c_[.2 * np.cos(turns_), .2 * np.sin(turns_), .02 + .045 * turns_ / 6.28]
STRAIGHT = [(0, 0, .02), (1, 0, .02)]
S = ra.solid


def beast():
    """A trunk with two legs, its bones and how it stands."""
    f = ra.flesh({"spine": ([(0, -.4, 1), (0, 0, 1.02), (0, .5, 1)], .03), "thigh_l": ([(.1, .4, .98), (.12, .35, .55)], .02), "shin_l": ([(.12, .35, .55), (.12, .42, .0)], .015),
                  "thigh_r": ([(-.1, .4, .98), (-.12, .35, .55)], .02), "shin_r": ([(-.12, .35, .55), (-.12, .42, .0)], .015)},
                 {"ham": ["thigh .05 back", "shin .2 back"], "calf": ["thigh .85 back", "shin .35 back"], "quad": ["thigh .1 front", "shin .05 front"]},
                 on={"chest": ([(0, -.4, .95), (0, 0, .95), (0, .5, .95)], [(.12, .15), (.16, .2), (.1, .14)])}, step=.012)
    return f, ra.surface(f, (-.5, -.8, 0), (.5, .9, 1.4), .012, mat="Hide")


_kept = {}


def once(f):
    """The same thing for all that ask for it, made once."""
    if f not in _kept:
        _kept[f] = f()
    return _kept[f]


def person():
    """A figure of tubes, its skin and its bones."""
    def f(p):
        return ra.strokes(p, [[(0, 0, .9), (0, 0, 1.45)], [(0, 0, 1.4), (0, 0, 1.68)], [(0, 0, 1.38), (.5, 0, 1.3)], [(0, 0, 1.38), (-.5, 0, 1.3)], [(.09, 0, .95), (.1, 0, .06)], [(-.09, 0, .95), (-.1, 0, .06)]],
                          r=[np.float64(x) for x in ([.15, .17], [.06, .09], [.06, .04], [.06, .04], [.08, .05], [.08, .05])], melt=.04)
    return painted(ra.surface(f, (-.7, -.3, -.1), (.7, .3, 1.9), .012, mat="Skin")).rig()


def tunic():
    f = lambda p: np.maximum(np.hypot(p[:, 0], p[:, 1] / .9) - .2, np.abs(p[:, 2] - 1.1) - .2)  # noqa: E731
    return painted(ra.surface(f, (-.3, -.3, .8), (.3, .3, 1.4), .012, mat="Tunic"))


def skull():
    """A head with an eye's lids and a mouth, open."""
    e = np.float64([.03, -.07, .03])
    f = lambda p: ra.balls(p, (0, 0, 0), (.075, .085, .1))  # noqa: E731
    f = ra.lids(f, [(.0175, -.082, .03), (.022, -.084, .036), (.032, -.082, .037), (.045, -.074, .03)], [(.0175, -.082, .03), (.022, -.084, .025), (.032, -.082, .024), (.045, -.074, .03)], ball=(tuple(e), .012))
    return f, painted(ra.surface(f, (-.1, -.11, -.12), (.1, .11, .12), .002, mat="Skin")), ball(.0117, e, .0012, "Eye")


# ---- by a field
@made("surface", "balls", "strokes", "smin", "smax", "melt", "noise", "cells", "outline", "curve", "lots")
def fields():
    yield "a ball", painted(ball())
    yield "a limb", painted(ra.surface(ra.melt(lambda p: ra.strokes(p, [ra.curve([(0, 0, 0), (.1, 0, .2), (0, 0, .4)], .01)], .04), lambda p: ra.balls(p, (0, 0, .4), .07), .03), (-.15, -.15, -.1), (.2, .15, .55), .006))
    yield "a stone", painted(ra.surface(lambda p: ra.smax(ra.balls(p, (0, 0, 0), .1), p[:, 2] - .05, .01) + .006 * ra.noise(p, .05), (-.13,) * 3, (.13,) * 3, .004))


@made("lids", "lips", "opening")
def lids():
    f, m, eye = once(skull)
    yield "lids round an eye", m + painted(eye, color=(240, 240, 235), rough=.05)
    lips = ra.lips(lambda p: ra.balls(p, (0, 0, 0), (.075, .085, .1)), [(-.025, -.079, -.03), (0, -.082, -.024), (.025, -.079, -.03)], [(-.025, -.079, -.03), (0, -.08, -.038), (.025, -.079, -.03)],
                   into=lambda p: ra.balls(p, (0, -.045, -.03), (.03, .035, .02)))
    yield "lips", painted(ra.surface(lips, (-.1, -.11, -.12), (.1, .11, .12), .002, mat="Skin"))


@made("sheet", "Mesh.plate", "Mesh.to_rim", "Mesh.carried")
def sheets():
    s = ra.sheet([(-.1, -.1), (.1, -.1), (.12, .1), (0, .14), (-.12, .1)], lambda q: np.c_[q[:, 0], .02 * np.cos(q[:, 0] * 8), q[:, 1]], cell=.006, rim=[.002, .004], mat="Leather")
    yield "a sheet", painted(s, two_sided=True)
    yield "a plate of it", painted(s.plate(.003, rim=.003))


@made("wrinkles", "veins", "scars", "folds", "carve", "Mesh.dented")
def relief():
    f = lambda p: ra.balls(p, (0, 0, 0), .1)  # noqa: E731
    a = ra.wrinkles(f, [line((-.03, -.095, .03), (.03, -.095, .03), 9)], wide=.004).veins([line((-.03, -.095, -.03), (.03, -.095, -.02), 9)], .004).scars([line((0, -.1, .01), (.02, -.098, -.01), 9)], .005)
    yield "wrinkles, veins, scars", painted(ra.surface(a, (-.12,) * 3, (.12,) * 3, .0015))
    c = ra.carve(f, (-.12,) * 3, (.12,) * 3)
    c.stroke([(-.04, .02), (.04, .02)], wide=.008, high=.002)
    yield "carved", painted(ra.surface(c, (-.12,) * 3, (.12,) * 3, .0015))
    u = ball().unwrap(512)
    p = u.bake(None, 512, want="p n")["p"]
    yield "dented", painted(u, normal=u.dented(a.high(p.reshape(-1, 3)).reshape(512, 512)))


@made("risen", "row", "Mesh.grown", "tress")
def horns():
    skin = lambda p: ra.balls(p, (0, 0, 0), .1)  # noqa: E731
    horn = lambda p: ra.strokes(p, [ra.curve([(0, 0, .08), (0, .02, .14), (0, .06, .19)], .005)], .015)  # noqa: E731
    yield "skin risen to a horn", painted(ra.surface(ra.risen(skin, horn, at=[0, .003, .012, .05], high=[.002, .006, .008, 0]), (-.14,) * 3, (.14,) * 3, .003, mat="Skin")) + painted(ra.surface(horn, (-.05, -.05, .05), (.05, .1, .23), .003, mat="Horn"))
    tooth = ra.surface(lambda p: ra.balls(p, (0, 0, .004), (.004, .003, .009)), (-.006, -.006, -.008), (.006, .006, .015), .0008, mat="Tooth")
    yield "teeth in a row", painted(ra.row(ra.curve([(-.03, 0, 0), (0, -.02, 0), (.03, 0, 0)], .002), tooth))


@made("flesh", "through", "around", "Mesh.rig", "Mesh.posed", "Mesh.shaped")
def bodies():
    f, m = once(beast)
    yield "flesh", painted(m)
    b = painted(m.fewer(tris=6000).rig(f))
    yield "flesh on its bones", b
    yield "and posed", b.posed({"shin_l": (40, 0, 0)})
    yield "a figure by its shape", once(person)
    b = b.copy()
    b.shapes = {"knee": f.bent(b, {"shin_l": (60, 0, 0)})}
    yield "a knee bent as a shape", b.shaped(knee=.5)
    arm = ra.flesh({"upper_arm_l": ([(.2, .1, .1), (.25, -.15, .05)], .02), "lower_arm_l": ([(.25, -.15, .05), (.15, -.4, .1)], .016), "hand_l": ([(.15, -.4, .1), (.13, -.5, .11)], .014)}, {"biceps": ["upper_arm .1 front", "lower_arm .1 front"]}, step=.008)
    yield "one arm by itself", painted(ra.surface(arm, (0, -.6, -.05), (.4, .25, .25), .006, mat="Skin").rig(arm))


@made("one_skin", "Skin", "Bones")
def joined():
    o = ra.one_skin({"trunk": ball((.05, .05, .08), cell=.005), "leg": ball((.015, .015, .05), (.02, 0, -.09), .002), "head": ball(.03, (0, 0, .09), .003)})
    yield "parts as one skin", painted(o)
    yield "and on bones", painted(o.hold(ra.Bones(["root", "trunk", "leg", "head"], [-1, 0, 1, 1], [(0, 0, -.14), (0, 0, 0), (.02, 0, -.06), (0, 0, .07)])))


@made("glowing")
def light():
    yield "a flame", ra.glowing(lambda p: np.clip(1 - np.linalg.norm((p - [0, 0, .1]) / [.03, .03, .09], axis=1), 0, 1), (-.05, -.05, 0), (.05, .05, .2), "Flame", power=6)


# ---- cord and cloth
@made("cords", "solid.rope", "solid.braid", "solid.chain", "solid.tube", "solid.sweep", "solid.spring", "Mesh.taut")
def cords():
    yield "a rope", painted(S.rope(STRAIGHT, .02, mat="Hemp"))
    yield "a coil of rope", painted(S.rope(COIL, .02, mat="Hemp"))
    yield "a thin one in a coil, of two", painted(S.rope(COIL, .006, strands=2, mat="Hemp"))
    yield "a braid", painted(S.braid(STRAIGHT, .02, mat="Hair"))
    yield "a braid in a coil", painted(S.braid(COIL, .015, mat="Hair"))
    yield "a chain", painted(S.chain(STRAIGHT, .004, mat="Iron"), metal=1, rough=.4)
    yield "a tube", painted(S.tube(COIL.tolist(), .01, mat="Hose"))
    yield "a spring", painted(S.spring(.02, .08, mat="Iron"), metal=1, rough=.4)
    haft = S.cyl(.02, .4, at=(0, 0, .2), mat="Haft")
    a = np.linspace(0, 10 * np.pi, 80)
    yield "a cord round a haft", painted(ra.cords([np.c_[.026 * np.cos(a), .026 * np.sin(a), .15 + .006 * a / 6.28 * 1.1]], .0025, on=[haft]).mesh(mat="Cord")) + painted(haft)
    yield "one cord, straight", painted(ra.cords([(0, 0, 0), (.3, 0, 0)], .004, pin=[0, -1]).mesh(mat="Cord"))
    s = haft.taut([(.05, 0, .1), (0, -.05, .1), (-.05, 0, .1), (0, .05, .1)], wide=.02, deep=.002, closed=True)
    p, n = s.p.reshape(-1, 3), len(s.p.reshape(-1, 3))
    beside = np.cross(np.roll(p, -1, 0) - np.roll(p, 1, 0), s.n.reshape(-1, 3))
    beside *= .01 / np.linalg.norm(beside, axis=1)[:, None]
    i, j = np.arange(n), np.roll(np.arange(n), -1)
    strap = ra.Mesh(np.r_[p - beside, p + beside], np.r_[np.c_[i, i + n, j], np.c_[j, i + n, j + n]], mat="Strap").outward().thicken(.002)
    yield "a strap round it", painted(strap) + painted(haft)


@made("Mesh.settled", "solid.settled")
def falls():
    table = S.cyl(.2, .02, at=(0, 0, .5), seg=64, mat="Top")
    cloth = painted(grid(.8, .8, 60, .52), two_sided=True)
    yield "a cloth over a table", cloth.settled(on=[table]) + painted(table)
    n = 50
    sail = painted(grid(1.6, 1.2, n, 0, "Sail", True), two_sided=True)
    sail.v[:, 2] += 1.2
    pins = np.flatnonzero(sail.v[:, 2] > 1.79)
    yield "a sail, its corners hauled", sail.settled(pin=pins, to={0: (-.5, -.3, 1.2), n - 1: (.5, -.3, 1.2)})
    yield "a curtain in folds", sail.settled(pin=pins, rest=np.c_[sail.v[:, 0] * 2, sail.v[:, 2]], folds=10, finer=1)
    yield "thick", cloth.settled(on=[table], thick=.006)


@made("Mesh.tailored", "Mesh.smooth", "Mesh.by_line", "Mesh.outward")
def sewn():
    t = ra.surface(lambda p: np.hypot(p[:, 0], p[:, 1]) - .15, (-.2, -.2, 0), (.2, .2, .5), .012, mat="Cloth")
    t = t[(t.v[t.f].mean(1)[:, 2] > .03) & (t.v[t.f].mean(1)[:, 2] < .47)]
    g = t.tailored({"side": (lambda p: p[:, 1], lambda p: p[:, 0])}, along=(0, 0, 1))
    yield "a sleeve cut and sewn", painted(g, two_sided=True)
    yield "held all over", painted(g, two_sided=True).settled(hold=1)
    yield "more cloth where it lies", painted(g, two_sided=True).settled(slack=.08, hold=.1, pin=np.flatnonzero(g.v[:, 2] > .46), finer=1)
    yield "ironed", painted(g.smooth(.01), two_sided=True)


@made("cloth.rect", "cloth.curtain", "cloth.hang", "cloth.cape", "cloth.pillow", "cloth.cushion")
def cloths():
    box = S.box((.5, .5, .4), at=(0, 0, .2), mat="Box")
    yield "cloth.rect", painted(ra.cloth.rect(.9, .9, on=[box])) + painted(box)
    yield "cloth.curtain", painted(ra.cloth.curtain(1, 1.5))
    yield "cloth.pillow", painted(ra.cloth.pillow(.5, .4))
    yield "cloth.cushion", painted(ra.cloth.cushion(.5, .4, .1))


# ---- hair, fur and what else grows
@made("Mesh.strands", "Mesh.undercoat", "Mesh.stand", "Mesh.comb", "solid.comb", "Mesh.hairs")
def grown():
    b = painted(ball()).unwrap(512)
    up = b.v[:, 2]
    dark, pale = np.where(up[:, None] > -.02, (70, 45, 28), (190, 165, 130)), np.where(up[:, None] > -.02, (150, 110, 70), (230, 210, 180))
    for name, k in {"fur": {"length": .02}, "fur, dark roots and a pale belly": {"length": .015, "root": (35, 22, 14), "tip": pale}, "fur of two colours": {"length": .012, "root": dark, "tip": pale, "lie": (0, .7, -.3)},
                    "fur on a half": {"length": np.where(up > 0, .02, 0)}, "wool": {"length": .025, "curl": 1, "clump": .9}, "hounds' short fur": {"length": .006, "tris": 30000}}.items():
        fur = b.strands("fur", **{"tris": 12000, **k})
        yield name, fur
        skin = b.undercoat(fur)
        yield name + ", its skin", skin
        yield name + ", both", skin + fur
    p = b.bake(None, 512, want="p")["p"]
    two = painted(b.copy(), color=np.where(p[..., 2:] > 0, (90, 60, 35), (150, 120, 90)).astype(np.uint8))
    fur = two.strands("fur", length=np.where(up > -.05, .01, 0), lie=(0, .6, -.6), tris=6000, root=(60, 40, 25), tip=(60, 40, 25))
    yield "fur on a skin of two colours", two.undercoat(fur) + fur
    hair = b.strands("hair", length=.03, lie=(0, .5, -1), root=(50, 30, 20), tip=(90, 60, 40), tris=12000)
    yield "hair", b.undercoat(hair) + hair
    yield "stubble", b + b.strands("hair", strands=4000, length=.0017, tris=8000)
    yield "real hairs", b + b.strands("fur", length=.02, tris=3000, real=True, strands=5000)
    yield "loose fibres", b + b.strands("hair", mat="Loose", strands=400, tris=1600, length=.004 + .01 * dice.random(len(b.v)), lie=b.point_ways() + dice.normal(size=(len(b.v), 3)), wide=.0002, fly=1, edge=0)
    tail = ra.tress(line((0, .1, 0), (0, .18, -.12)), .02)
    yield "a tail", b + b.strands("fur", sheets=[tail], tris=6000, root=(50, 30, 20), tip=(90, 60, 40))
    yield "locks", b + b.strands("hair", locks=[np.linspace((x, -.02, .098), (x * 2.5, -.15, -.05), 10) for x in (-.02, 0, .02)], lock=.02, tris=4000)
    for kind, k in {"grass": {"length": .03}, "moss": {"length": .01}, "feather": {"length": .04}, "bristle": {"length": .02}, "wool": {"length": .02}}.items():
        yield kind, b + b.strands(kind, tris=8000, **k)


# ---- what goes with a body
@made("Mesh.under", "Mesh.hung", "Mesh.pulled")
def worn():
    b, t = once(person), once(tunic)
    h = t.hung(b, whole=False)
    yield "a tunic hung on a body", h
    u = b.under(h)
    yield "the body under it, and it", u + h              # by itself it is open where the other lies
    b = painted(ball(cell=.004))
    b.shapes = {"snarl": b.pulled((line((-.02, -.098, 0), (.02, -.098, 0), 9), (0, .002, .006)), hold=.03)}
    yield "skin pulled at a line", b.shaped(snarl=1)


@made("works", "Mesh.view")
def moving():
    plate, lever = S.box((.1, .02, .1), at=(0, .03, .05), bev=.002, mat="Plate"), S.box((.02, .01, .08), at=(0, 0, .08), bev=.001, mat="Lever")
    pin = S.cyl(.004, .04, at=(0, .01, .05), rot=(90, 0, 0), mat="Pin")
    yield "a lever on its pin", ra.works({"plate": painted(plate), "pin": painted(pin), "lever": painted(lever)}, pins={"lever": ((0, 0, .05), (0, 1, 0))}).mesh


@made("heap", "Heap", "broken", "Mesh.broken", "Mesh.snap")
def breaks():
    stones = [painted(ra.surface(lambda p, k=k: ra.balls(p, (0, 0, 0), (.03, .025, .02)) + .004 * ra.noise(p, .03, seed=k), (-.045,) * 3, (.045,) * 3, .004, mat="Stone")) for k in range(3)]
    ground = painted(grid(1, 1, 40, mat="Ground"))
    h = ra.heap(stones, on=[ground], n=40, at=(0, 0), over=.3)
    yield "a heap of stones", h.mesh + ground
    yield "a horn snapped", painted(S.cyl(.02, .3, seg=48, mat="Horn").dense(.004)).snap((0, 0, .05), (0, .2, 1), of="horn")


# ---- solids by themselves, and what is done to one
SOLIDS = {"box": ((.3, .2, .1),), "ball": (.1,), "cyl": (.1, .3), "lathe": ([(0, 0), (.1, 0), (.08, .1), (.1, .2), (0, .2)],), "bolt": (.005, .03), "nut": (.005, .004), "rivet": (.004,), "gear": (20, .002, .006), "grille": (.3, .2, .03, .004, .004), "text": ("Inn", .1, .01),
          "thread": (.01, .03), "sheet": ([(-.1, -.1), (.1, -.1), (.1, .1), (-.1, .1)], [], .02), "openwork": (.3, .006)}


@made(*(f"solid.{k}" for k in SOLIDS))
def solids():
    for k, a in SOLIDS.items():
        yield f"solid.{k}", painted(getattr(S, k)(*a))


DONE = {"cut": lambda b: b.cut(S.cyl(.03, .5, seg=48)), "bevel": lambda b: b.bevel(.004), "thicken": lambda b: painted(grid(.3, .2)).thicken(.004), "mirror": lambda b: b.move((.15, 0, 0)).mirror("x", weld=True), "chips": lambda b: b.chips(8), "dents": lambda b: b.dents(),
        "move": lambda b: b.move((0, 0, .1), (0, 30, 0), 1.5), "add": lambda b: b.add(S.cyl(.03, .1, at=(0, 0, .09), seg=48)), "join": lambda b: b.join(S.cyl(.03, .1, at=(0, 0, .09), seg=48)), "blend": lambda b: b.blend(S.cyl(.03, .1, at=(0, 0, .09), seg=48), r=.01),
        "array": lambda b: b.array(3, (.4, 0, 0)), "around": lambda b: b.around(5, r=.4), "along": lambda b: b.along([(0, 0, 0), (1, 0, 0)], 3), "worn": lambda b: b.worn(.006), "pits": lambda b: b.pits(), "cracks": lambda b: b.cracks(), "tooled": lambda b: b.tooled(),
        "weather": lambda b: b.weather("stone", age=.5), "grooves": lambda b: b.grooves(every=.03), "inset": lambda b: b.inset(.01, .004, side="top"), "extrude": lambda b: b.extrude(.05, side="top"), "rivets": lambda b: b.rivets(every=.05, r=.004), "remesh": lambda b: b.remesh(.01),
        "retopo": lambda b: painted(ball()).retopo(2000), "offset": lambda b: b.offset(.004), "fit": lambda b: b.fit(.5), "mend": lambda b: b.mend(), "twist": lambda b: b.dense(.01).twist(30), "taper": lambda b: b.dense(.01).taper(.6), "bend": lambda b: b.dense(.01).bend(30),
        "rough": lambda b: b.dense(.004).rough(.001, size=.02), "dense": lambda b: b.dense(.01), "drips": lambda b: b.drips(6), "scatter": lambda b: b + S.ball(.01, mat="Pea").scatter(b, 12), "greeble": lambda b: b.greeble(.03, .004, "top"),
        "follow": lambda b: b.dense(.01).follow([(0, 0, 0), (.2, 0, .05), (.4, 0, 0)]), "lattice": lambda b: b.dense(.01).lattice(ra.said("lambda x, y, z: (.02 * z, 0, 0)")), "edit": lambda b: b.edit().extrude("top", by=.05).done(),
        "fewer": lambda b: painted(ball(cell=.003)).fewer(tris=2000), "unwrap": lambda b: b.unwrap(512), "normals": lambda b: b.normals(40), "far": lambda b: painted(ball()).far([.3])[0], "copy": lambda b: b.copy(), "trim": lambda b: b.trim(0, .5)}


@made(*(f"Mesh.{k}" for k in DONE))
def done():
    b = painted(S.box((.3, .2, .1), mat="Wood"))
    for k, f in DONE.items():
        o = f(b.copy())
        o = o if len(o.f) < 1e5 else o.fewer(tris=30000)        # the fine form, as it goes into a game
        yield f"m.{k}()", painted(o) if not o.looks else o


@made("Mesh.painted", "Mesh.bake")
def pictures():
    high = ball(cell=.003)
    low = high.fewer(tris=2000).unwrap(1024)
    yield "painted", low.painted({"Body": ra.tex.like("oak")}, 1024, high=high)
    maps = low.bake(high, 1024, want="normal ao")
    yield "baked", painted(low, normal=maps["normal"], ao=maps["ao"])


# ---- what makes no mesh, or none of its own
NONE = {
    "Mesh Row Wrong ask npz picture read said seen face limbs grasp": "no thing is made by it, or it is the maker's own",
    "Mesh.right Mesh.bounds Mesh.on Mesh.drawn_to Mesh.on_photo Mesh.point_ways Mesh.collide Mesh.write Mesh.check Mesh.look Mesh.render": "it looks, or writes",
    "outside Mesh.outside": "what stands outside it, by ray",
    "Mesh.crackle Mesh.touched": "numbers for the maker to paint with",
    "solid.adopt solid.clay solid.file solid.form solid.label solid.mesh solid.pictures solid.surface solid.svg solid.blend solid.loft solid.scatter": "a maker's own shape or file goes in, or it is another's way",
    "cloth.band cloth.drape cloth.frill cloth.puff cloth.scarf cloth.sheet cloth.skirt cloth.tabard cloth.veil cloth.wear cloth.hang cloth.cape": "needs a figure of a recipe",
    "Mesh.ball Mesh.belt Mesh.buckle Mesh.burst Mesh.buttons Mesh.cord Mesh.draw Mesh.flap Mesh.frill Mesh.keep Mesh.limb Mesh.mark Mesh.meld Mesh.over Mesh.place Mesh.pull Mesh.push Mesh.ribbon Mesh.row Mesh.sculpt Mesh.set Mesh.soften Mesh.strokes Mesh.swell "
    "Mesh.tufts Mesh.wrap Mesh.zip": "clay, panels and marks of a recipe",
}


# Remarks that another has in hand: {what it begins with: (the things, why)}. To be empty.
WAITS = {}


def all_means():
    yield from (n for n in dir(ra) if not n.startswith("_") and callable(getattr(ra, n)) and getattr(getattr(ra, n), "__module__", "") == ra.__name__)
    m = ball()
    yield from (f"Mesh.{n}" for n in dir(m) if not n.startswith("_") and callable(getattr(m, n)))
    for s in ("solid", "cloth"):                  # forge and world make whole things by recipe: kept as they are, and not looked at here
        yield from (f"{s}.{n}" for n in dir(getattr(ra, s)))


known = {n for names in MADE.values() for n in names} | {n for names in NONE for n in names.split()}
if not only:
    for n in sorted(set(all_means()) - known):
        bad.append(n)
        print("BAD ", n, "is in no list here: say how it is made, or that it makes nothing")
for f in MADE:
    if only and f.__name__ not in only:
        continue
    t, had, n = time.time(), len(bad), 0
    try:
        for name, m in f():
            n += 1
            with contextlib.redirect_stderr(io.StringIO()), contextlib.redirect_stdout(io.StringIO()):
                said = m.check()
            # What the call itself told of what it made is a remark too.
            told = [x for x in getattr(m, "told", {}).get("wrong", ()) if x not in said]
            said = [x for x in said if not any(x.startswith(k) and name in of.split() for k, (of, _) in WAITS.items())]
            if said or told:
                bad.append(name)
                print("BAD ", f"{f.__name__}: {name}:", *(f"\n      {str(x)[:400]}" for x in [*said, *told]), flush=True)
    except Exception as e:
        bad.append(f.__name__)
        print("BAD ", f"{f.__name__}, after {n}: {type(e).__name__}: {str(e)[:600]}", flush=True)
    print("ok  " if len(bad) == had else "    ", f"{f.__name__}: {n}, {time.time() - t:.0f} s", flush=True)
# A line that goes by what it is to break: told when the run ends, unless it broke another thing.
for z_, says_ in ((3, 1), (1, 0)):
    ra._misses.clear()
    wall_ = ra.solid.box((2, .24, 1.4), at=(0, 0, .7))
    for x_ in (0, 9):                       # asked of two walls, and only one is reached
        wall_.move(at=(x_, 0, 0)).broken(of="brick", along=[(-1.2, 0, z_), (1.2, 0, z_)])
    what_, right_ = f"broken along a line {'over the wall: told' if says_ else 'through one of two: no word'}", sum(x is not True for x in ra._misses.values()) == says_
    print("ok  " if right_ else "BAD ", what_, "" if right_ else ra._misses, flush=True)
    bad += [] if right_ else [what_]
ra._misses.clear()
print("all well" if not bad else f"{len(bad)} BAD")
sys.exit(bool(bad))
