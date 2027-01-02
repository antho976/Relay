"""What goes along: python3 along.py <relay-art>. One mesh with bones, clips, shapes, uv, colours and two stuffs through every call that gives a mesh back; of each is printed what it kept, held
against the same thing done to the posed and shaped body. A call that is not in the lists below is BAD: whoever makes one says here what it keeps."""
import atexit
import contextlib
import io
import os
import shutil
import subprocess
import sys
import tempfile

import numpy as np

PROGRAM = os.path.abspath(sys.argv[1])
os.chdir(tempfile.mkdtemp())
atexit.register(shutil.rmtree, os.getcwd(), True)
os.environ.update(RELAY_ART=PROGRAM, RELAY_ART_NOW="1", RELAY_ART_SOCKET=os.path.abspath("s"), XDG_CACHE_HOME=os.path.abspath("store"))
subprocess.run([PROGRAM, "door", "relay_art.py"], check=True, stdout=subprocess.DEVNULL)        # the whole of it, with the names of a solid's calls
sys.path.insert(0, os.getcwd())
import relay_art as ra  # noqa: E402

bad = []


def told(what, ok, more=""):
    print("ok  " if ok else "BAD ", what, more)
    if not ok:
        bad.append(what)


# ---- the body: a trunk with a long arm to the left and a short one to the right, nothing in it alike
def field(p):
    return ra.strokes(p, [[[0, 0, 0], [0, 0, .5]], [[0, 0, .4], [.4, 0, .45]], [[0, 0, .4], [-.25, .05, .4]]], [[.08, .1], [.05, .035], [.05, .04]], .03)


def hue(v):
    return np.clip(np.c_[.5 + v[:, 0], .5 + 3 * v[:, 1], v[:, 2] * 1.4 + .15], 0, 1)


def ease(x):
    return np.clip(x, 0, 1) ** 2 * (3 - 2 * np.clip(x, 0, 1))


body = ra.surface(field, (-.35, -.15, -.15), (.5, .2, .65), .0125, mat="Skin")
body.mats, body.mat = ["Skin", "Horn"], (body.v[body.f].mean(1)[:, 2] > .5).astype(int)
body.c = np.uint8(hue(body.v) * 255)
arm, short = ease((body.v[:, 0] - .06) / .08), ease((-body.v[:, 0] - .06) / .06)
turn = np.float32([.1, .2, .3, .9])
body.bones = ra.Bones(["root", "arm_l", "arm_r"], [-1, 0, 0], [(0, 0, 0), (.1, 0, .41), (-.09, .02, .4)], np.tile(turn / np.linalg.norm(turn), (3, 1)))
body.joints, body.weights = np.tile([0, 1, 2, 0], (len(body.v), 1)), np.stack([1 - arm - short, arm, short, 0 * arm], 1).astype(np.float32)
body.shapes = {"up": np.stack([arm[:, None] * [.01, .02, .0], arm[:, None] * [0, .01, .05]]).astype(np.float32), "lid_l": (arm[:, None] * np.float32([0, .03, 0]))}
ways = np.zeros((9, 3, 3), np.float32)
ways[:, 1] = np.linspace(0, 1, 9)[:, None] * [20, 10, 40]
body.clips = {"Wave": {"turn": ways, "move": np.linspace(0, 1, 9)[:, None, None] * np.float32([[.05, 0, .1], [0, .02, 0], [0, 0, 0]]), "fps": 8, "loop": True, "shapes": {"up": np.linspace(0, 1, 9)}}}
body.looks = {"Skin": {"color": (200, 150, 120), "rough": .6}, "Horn": {"color": (40, 30, 20), "rough": .3}}
body = body.unwrap(512)
body.hulls, body.sockets = [ra.solid.box((.9, .3, .8), at=(.1, 0, .25))], {"tip": ((.3, .01, .44), (0, 0, 30))}
TURNS = {"arm_l": (10, 20, 50), "arm_r": (0, -30, 0)}
ALL = "bones clips shapes colours stuffs looks uv hulls sockets"


def near(p, m, v):
    """How far places lie from a mesh whose points are at v, metres: what most of them stay under."""
    p = np.float32(p)
    p = np.concatenate([p, p[:1].repeat(-len(p) % 3, 0)])
    a = np.asarray(v, float)[m.f]
    on = ra.Mesh(np.float32(v), m.f if np.einsum("ij,ij", a[:, 0], np.cross(a[:, 1], a[:, 2])) > 0 else m.f[:, ::-1])
    r = ra._job("hung", [on._arrays(), {"v": p, "f": np.arange(len(p), dtype=np.uint32).reshape(-1, 3)}], whole=False, strips=False)["arrays"]
    q = np.einsum("nk,nkj->nj", r["share"].reshape(-1, 3), on.v[on.f[r["tri"].reshape(-1)]])
    return float(np.percentile(np.linalg.norm(q - p, axis=1), 99))


def kept(o, how, off):
    """What of ALL is there and right. how: where a place of the body lies now."""
    flat = how(np.zeros((1, 3)))[0]
    lies = np.stack([how(x[None])[0] - flat for x in np.eye(3)])
    back, over = np.linalg.inv(lies), None if np.linalg.det(lies) > 0 else "xyz"[int(np.diag(lies).argmin())]
    has = []
    side = (lambda n: n[:-1] + {"l": "r", "r": "l"}[n[-1]] if n[-2:] in ("_l", "_r") else n) if over == "x" else str
    if o.bones is not None:
        t = {side(n): np.array(x) * ([1 if k == over else -1 for k in "xyz"] if over else 1) for n, x in TURNS.items()}
        x = near(o.posed(t).v, body, how(body.posed(TURNS).v))
        has += ["bones"] if x < off else [f"BONES OFF {x * 1e3:.1f} mm"]
        if o.clips:
            x = max(near(o.posed("Wave", s).v, body, how(body.posed("Wave", s).v)) for s in (.5, 1.))
            has += ["clips"] if x < off and {k for k, y in o.clips["Wave"].get("shapes", {}).items() if np.ptp(y) > .99} == {"up"} and o.clips["Wave"].get("loop") else [f"CLIPS OFF {x * 1e3:.1f} mm"]
    if set(o.shapes) == {side(n) for n in body.shapes}:
        x = max(near(o.shaped(**{side(n): much}).v, body, how(body.shaped(**{n: much}).v)) for n in body.shapes for much in (.5, 1))
        has += ["shapes"] if x < off else [f"SHAPES OFF {x * 1e3:.1f} mm"]
    if o.c is not None:
        x = np.percentile(np.abs(o.c[:, :3] / 255. - hue((o.v - flat) @ back)).max(1), 95)
        has += ["colours"] if x < .06 else [f"COLOURS OFF {x:.2f}"]
    if set(o.mats) >= {"Skin", "Horn"}:
        x = ((((o.v[o.f].mean(1) - flat) @ back)[:, 2] > .5) == (np.array(o.mats)[o.mat] == "Horn")).mean()
        has += ["stuffs"] if x > .97 else [f"STUFFS OFF {x:.2f}"]
    its = (["hulls"] if o.hulls and max(np.abs(np.sort(x.v, 0) - np.sort(how(body.hulls[0].v), 0)).max() for x in o.hulls) < 1e-3 or over and o.hulls else ["HULLS OFF"] if o.hulls else []) + (["sockets"] if o.sockets and max(np.linalg.norm(np.array(x[0]) - how(np.float64([body.sockets["tip"][0]]))[0]) for x in o.sockets.values()) < 1e-3 else ["SOCKETS OFF"] if o.sockets else [])
    return " ".join(has + (["looks"] if {"Skin", "Horn"} <= set(o.looks) else []) + (["uv"] if o.uv is not None else []) + its)


still = lambda v: np.asarray(v, float)                                                        # noqa: E731
bare = body.copy(uv=None, n=None)
saw = ra.solid.box((.2, .4, .2), at=(-.25, 0, .4)).copy(c=(90, 80, 70))
plain = ra.solid.box((.05, .05, .05), at=(0, 0, .6), mat="Skin")
ground = ra.Mesh([(-1, -1, -.2), (1, -1, -.2), (1, 1, -.2), (-1, 1, -.2)], [(0, 1, 2), (0, 2, 3)])
half = body.v[:, 1][body.f].max(1) < .02
open_ = body.copy(f=body.f[half], mat=body.mat[half], uv=body.uv[half], n=None)
less = lambda *go: " ".join(x for x in ALL.split() if x not in go)                          # noqa: E731

# What it is asked, what it keeps, where a place of the body lies then, what is said (a piece of it, or "": nothing is to be), and how far off what is made of it may lie.
GIVES = {
    "copy": (lambda: body.copy(), ALL, still, "", .001), "fewer": (lambda: body.fewer(tris=3000), ALL, still, "", .004), "fewer keep=": (lambda: bare.fewer(tris=3000, keep=2), less("uv"), still, "", .004),
    "fewer, far too few": (lambda: bare.fewer(tris=60), less("uv"), still, "its shape", .1), "unwrap": (lambda: bare.unwrap(256), ALL, still, "", .001), "normals": (lambda: body.normals(), ALL, still, "", .001),
    "smooth": (lambda: body.smooth(.01), ALL, still, "", .004), "outward": (lambda: body.outward(), ALL, still, "", .001), "dense": (lambda: body.dense(.03), ALL, still, "", .003),
    "cut": (lambda: bare.cut(saw), less("uv", "hulls"), still, "", .01), "keep": (lambda: bare.keep(ra.solid.box((.9, .4, .9), at=(0, 0, .6)).copy(c=(90, 80, 70))), less("uv", "hulls"), still, "", .03),
    "move": (lambda: body.move(at=(1, 2, 3), rot=(10, 20, 30)), ALL, "fit", "", .001), "move scale=": (lambda: body.move(scale=3), ALL, lambda v: still(v) * 3, "", .003),
    "mirror": (lambda: body.mirror("x"), ALL, lambda v: still(v) * [-1, 1, 1], "", .001), "mirror y": (lambda: body.mirror("y"), ALL, lambda v: still(v) * [1, -1, 1], "", .001),
    "painted": (lambda: body.painted({"Skin": ra.tex.like("leather"), "Horn": ra.tex.like("oak")}, 256), less("colours"), still, "", .001), "painted, one stuff": (lambda: body.copy(mat="Skin").painted({"Skin": ra.tex.like("leather")}, 256), "bones clips shapes uv hulls sockets", still, "", .001),
    "edit": (lambda: body.edit().smooth(1).done(), ALL, still, "", .01), "mend": (lambda: bare.mend(), less("uv"), still, "", .002), "remesh": (lambda: bare.remesh(.012), less("uv"), still, "", .006),
    "retopo": (lambda: bare.retopo(3000), less("uv"), still, "", .008), "rough": (lambda: bare.rough(.002, .05), less("uv"), still, "", .006), "weather": (lambda: bare.weather("stone", fine=.01), less("uv"), still, "", .02),
    "pits": (lambda: bare.pits(fine=.01), less("uv"), still, "", .02), "offset": (lambda: bare.offset(.002), less("uv"), still, "", .006), "soften": (lambda: bare.soften([(0, 0, .5, .03)], by=.1), less("uv"), still, "", .01),
    "far": (lambda: body.far([.5])[0], ALL, still, "", .006), "+": (lambda: body + body.copy(), ALL, still, "", .001), "_only": (lambda: body._only(body.mat >= 0), ALL, still, "", .001),
    "__getitem__": (lambda: body[body.mat >= 0], less("hulls"), still, "", .001),
    "outside": (lambda: body.outside(), ALL, still, "", .001), "plate": (lambda: open_.plate(.003), ALL, still, "", .006), "settled": (lambda: open_.settled(floor=-2, gravity=.0001, hold=1.), ALL, still, None, .01),
    "settled thick=": (lambda: open_.settled(floor=-2, gravity=.0001, hold=1., thick=.002), ALL, still, None, .01), "tailored": (lambda: open_.tailored({"side": lambda p: p[:, 2] - .25, "arm": (lambda p: p[:, 0] - .1, lambda p: p[:, 2] - .25)}), ALL, still, None, .002),
    "drawn in write() and read()": (lambda: (bare.unwrap(256).write("SK_a.glb"), ra.read("SK_a.glb"))[1], less("colours", "hulls", "sockets"), still, None, .001), "stand": (lambda: body.stand("up").stand("up"), ALL, still, "", .001),
    "undercoat": (lambda: body.undercoat(body.strands("fur", length=.01, tris=4000)), ALL, still, None, .001), "under": (lambda: body.under(plain.hung(body, "root")), ALL, still, None, .001),
    "hung": (lambda: body.copy(bones=None, joints=None, weights=None, shapes={}, clips={}).hung(body, whole=False), ALL, still, "", .002), "a half and its mirror": (lambda: bare + bare.mirror("y").mirror("y"), less("uv"), still, "", .001),
    # What no bones can go along with is said.
    "join": (lambda: body.join(plain), "", None, "hung(body)", 0), "join, the bones on the other": (lambda: plain.join(bare), "", still, "join first", 0), "add": (lambda: body.add(plain), "", None, "hung(body)", 0),
    "around": (lambda: bare.around(3), None, None, "one set of bones", 0), "array": (lambda: bare.array(2, (1, 0, 0)), None, None, "one set of bones", 0), "mirror weld=": (lambda: bare.mirror("x", weld=True), None, None, "one set of bones", 0),
    "bend": (lambda: bare.bend(60, axis="x"), None, None, "bend() first", 0), "twist": (lambda: bare.twist(90), None, None, "twist() first", 0), "snap": (lambda: body.snap((.3, 0, .43), (1, 0, 0)), "", None, "snap() first", 0),
    "rig": (lambda: body.rig(at={"spine": [(0, 0, 0), (0, 0, .4)]}), None, None, "moved the bones it had", 0), "broken": (lambda: body.broken(of="stone", at=(0, 0, .5), bite=.1)[0], None, None, "has bones or shapes", 0),
    "heap": (lambda: ra.heap([body], on=[ground]).mesh, None, None, "has bones or shapes", 0),
}
# No mesh of theirs, or one with nothing of this one's; and what is a solid's of cloth, clay or a figure, and refused or a step of those above.
ELSE = ("right on_photo carried point_ways to_rim by_line grown taut bake dented strands crackle touched collide posed shaped pulled write check look view render drawn_to "
        "along ball belt bevel blend bounds buckle burst buttons chips comb cord cracks dents draw drips extrude fit flap follow frill greeble grooves inset lattice limb mark meld on over pits place pull push ribbon rivets row scatter "
        "sculpt set strokes swell taper thicken tooled trim tufts worn wrap zip").split()

mine = {x for x in dir(ra.Mesh) if x[0] != "_"} | {"__getitem__"} | set(ra._CALLS["m"].split())
tried = {x.split(",")[0].split(" ")[0] for x in GIVES}
told("every call of a mesh is known here", not mine - tried - set(ELSE), sorted(mine - tried - set(ELSE)))
if len(sys.argv) > 2:
    GIVES = {k: x for k, x in GIVES.items() if k.split(",")[0].split(" ")[0] in sys.argv[2:]}
for what, (make, keeps, how, says, off) in GIVES.items():
    ra._heard.clear()
    said = io.StringIO()
    try:
        with contextlib.redirect_stderr(said):
            o = make()
    except ra.Wrong as e:
        told(what, keeps == "" and says in str(e), f"refused: {e}")
        continue
    said = said.getvalue().strip()
    if how == "fit":                # where move() lays it is the points' own word
        a = np.linalg.lstsq(np.c_[body.v, np.ones(len(body.v))].astype(float), o.v.astype(float), rcond=None)[0]
        how = lambda v, a=a: np.c_[v, np.ones(len(v))] @ a                                    # noqa: E731
    have = kept(o, how, off) if keeps is not None and how else ""
    right = (keeps is None or keeps == "" or have.split() == keeps.split()) and (says is None or (not said if says == "" else says in said))
    told(what, right, f"keeps {have}" * bool(have) + f"  said: {said[:400]}" * bool(said))

# A mesh with a bone for each part that moves (ra.works) goes the same ways: its parts lie where they were made, and its bones turn them as go() and at() do.
bar, post = ra.solid.box((.02, .3, .02), at=(0, .15, .1)).copy(mat="Iron", c=(90, 80, 70)), ra.solid.box((.04, .04, .1), at=(.04, 0, .05)).copy(mat="Oak", c=(40, 30, 20))
w = ra.works({"post": post, "bar": bar, "knob": ra.solid.ball(.02, at=(0, .3, .1)).copy(mat="Iron", c=(9, 9, 9))}, {"bar": ((0, 0, .1), (1, 0, 0))}, on={"knob": "bar"})
m = w.mesh
told("works: its mesh is its parts", m.bones.names == ["root", "bar"] and len(m.f) == sum(len(x.f) for x in w.parts.values()) and np.abs(m.posed({"bar": (70, 0, 0)}).v - w.at({"bar": 70}).v).max() < 1e-6 and m.mats == ["Oak", "Iron"] and m.c is not None, m.bones.names)

print("all well" if not bad else f"{len(bad)} BAD: {', '.join(bad)}")
sys.exit(bool(bad))
