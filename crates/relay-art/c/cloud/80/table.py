"""A draped table with wine in glass, start to end: everything turned and woven in numpy, the rest by relay_art. python3 table.py"""
import numpy as np
import relay_art as ra
from own import curve, fbm, noise, turned


def lathe(pts, mat, n=80, m=120):
    """Turned from points of its section, those of a wall from within to without."""
    return ra.Mesh(*turned(curve(pts, m), n), mat=mat)


# The table, turned in one piece with its foot, its top flat.
top = ra.Mesh(*turned(np.vstack([[0, .74], curve([(.05, .74), (.40, .74), (.418, .732), (.418, .722), (.40, .712), (.30, .705), (.07, .700), (.045, .66), (.032, .60), (.048, .52), (.036, .45), (.030, .36), (.052, .26), (.060, .20), (.040, .14), (.06, .10), (.17, .055), (.21, .03), (.215, .008), (.20, 0)], 700), [0, 0]]), 256), mat="Walnut")
wood = top.point_ways()
top.v += wood * (fbm(top.v * [1, 1, .15], .02, 3) * .0006)[:, None]
table = top.fewer(tris=5000).painted({"Walnut": ra.tex.like("walnut", wear=.35, dirt=.3)}, 2048, high=top)

# The cloth falls on the bare table. Its uv lies flat in metres, so stripes and weave are painted straight on it.
cloth = ra.cloth.rect(1.02, 1.02, fabric="linen", at=(.03, -.02, .76), on=[top], rumple=.35, step=.014, mat="Linen")
cloth.uv = cloth.uv / cloth.uv.max()
N = 2048
U, V = np.meshgrid((np.arange(N) + .5) / N, 1 - (np.arange(N) + .5) / N)
P = np.stack([U, V, U * 0], -1)
warp, weft = np.sin(U * 256 * 2 * np.pi), np.sin(V * 256 * 2 * np.pi)
over = np.sin(U * 128 * 2 * np.pi) * np.sin(V * 128 * 2 * np.pi) > 0
thread = np.where(over, np.abs(warp), np.abs(weft)) * (1 + .3 * fbm(P * [1, 40, 1], .05, 3))
edge = np.minimum(np.minimum(U, 1 - U), np.minimum(V, 1 - V)) * 1.02
band = ((edge > .055) & (edge < .075)) | ((edge > .082) & (edge < .086)) | ((edge > .044) & (edge < .048))
stain = np.exp(-((np.hypot(U - .60, V - .37) - .045) / .003) ** 2) * (.4 + .6 * np.clip(noise(P, .06, 7) + .3, 0, 1))
linen = np.array([.80, .755, .665]) * (1 + .06 * fbm(P, .25))[..., None] * (.80 + .20 * thread)[..., None]
linen = np.where(band[..., None], np.array([.16, .20, .31]) * (.7 + .3 * thread)[..., None], linen)
linen = linen * (1 - stain[..., None] * [.25, .70, .60])
dy, dx = np.gradient(thread * 1.6)
way = np.stack([-dx, dy, np.ones_like(dx)], -1)
cloth.looks = {"Linen": dict(color=np.clip(linen, 0, 1), normal=way / np.linalg.norm(way, axis=2, keepdims=True), rough=np.clip(.92 - .1 * thread, 0, 1), sheen=.15, two_sided=True)}


def stands(m, x, y):
    """Set down on the cloth: as high as its highest thread there."""
    under = cloth.v[np.hypot(cloth.v[:, 0] - x, cloth.v[:, 1] - y) < .035]
    return m.copy(v=m.v + [x, y, under[:, 2].max() - m.v[:, 2].min()])


# A bottle with real walls, wine in it, a cork; a glass with a little left.
wall = [(0, .014), (.020, .012), (.034, .001), (.0375, .006), (.038, .03), (.038, .17), (.036, .19), (.020, .222), (.0145, .245), (.0142, .29), (.0165, .292), (.0165, .299), (.0140, .302), (.0105, .300), (.0105, .245), (.016, .222), (.0325, .188), (.0348, .17), (.0348, .03), (.032, .012), (.018, .018), (0, .020)]
bottle = lathe(wall[::-1], "Green")
wine = lathe([(0, .121), (.0342, .121), (.0346, .118), (.0346, .03), (.0318, .0125), (.018, .0185), (0, .0205)], "Wine", m=90)
side = np.linspace(.316, .27, 40)
cork = ra.Mesh(*turned(np.vstack([[0, .3172], np.c_[np.linspace(.001, .0098, 9), np.full(9, .3172)], np.c_[.0104 + 0 * side, side], [0, .269]]), 64), mat="Cork")
cork = cork.copy(v=cork.v + cork.point_ways() * np.minimum(noise(cork.v, .003), 0)[:, None] * .0006)
bowl = lathe([(0, .0005), (.032, .0005), (.0335, .0018), (.02, .004), (.0045, .009), (.0036, .02), (.0036, .07), (.006, .082), (.024, .094), (.0355, .118), (.0345, .150), (.0315, .172), (.0308, .1725), (.0302, .172), (.0332, .150), (.0341, .118), (.023, .0955), (.006, .086), (0, .0855)][::-1], "Clear", m=150)
rest = lathe([(0, .108), (.0312, .108), (.0318, .1075), (.0229, .0957), (.006, .0862), (0, .0857)], "Wine", m=70)
set_ = [stands(bottle.add(wine, cork), -.07, .06), stands(bowl.add(rest), .085, -.05)]

# An apple with its own skin, by the way it grew.
a = lathe([(0, .060), (.006, .066), (.018, .073), (.032, .068), (.039, .048), (.035, .024), (.022, .006), (.010, .002), (.004, .007), (0, .009)], "Apple", 128, 140)
a.v = a.v * [1.02, .97, 1] + a.point_ways() * (np.cos(5 * np.arctan2(a.v[:, 1], a.v[:, 0])) * .0007 + fbm(a.v, .03) * .0014)[:, None]
apple = a.fewer(tris=1800).unwrap(1024)
m = apple.bake(a, 1024, want="normal ao p n")
p, turn = m["p"], np.arctan2(m["p"][..., 1], m["p"][..., 0])
line = np.stack([np.cos(turn), np.sin(turn), p[..., 2] * 3], -1)
red = np.clip(.55 + .8 * fbm(line, .09, 3, 2) + .9 * noise(p, .07, 4), 0, 1)[..., None]
skin = np.array([.72, .60, .17]) * (1 - red) + np.array([.52, .055, .04]) * red
dots = np.clip(noise(p, .0022, 6) * 3 - 2.0, 0, 1)[..., None]
apple.looks = {"Apple": dict(color=np.clip(skin * (1 - dots) + np.array([.80, .66, .38]) * dots, 0, 1), rough=np.clip(.32 + .12 * fbm(p, .01), 0, 1), metal=0., normal=m["normal"], ao=m["ao"], coat=.2)}
stalk = ra.solid.tube([(0, 0, .058), (.001, 0, .07), (.005, .001, .083)], lambda t: .0012 + .0006 * (t - .4) ** 2, seg=10, mat="Stalk")
set_.append(stands(apple.add(stalk), .02, -.12))

whole = table.add(cloth, *set_)
clear = {"Green": dict(glass=1, ior=1.5, color="#8fb48a", depth=.03, rough=.02), "Clear": dict(glass=1, ior=1.5, rough=.01), "Wine": dict(glass=1, ior=1.34, color="#8a1226", depth=.05), "Cork": dict(color="#a77b4f", rough=.9), "Stalk": dict(color="#3d2a18", rough=.8)}
print(whole.write("SM_Table.glb", clear, far=[.5, .2], collide="convex"))
print("\n".join(whole.check(clear)))
