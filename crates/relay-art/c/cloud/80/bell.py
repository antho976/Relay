"""A bronze bell, start to end: form and paint in numpy, all else by relay_art. python3 bell.py"""
import sys
import numpy as np
import relay_art as ra
from own import curve, fbm, noise, turned

# Letters as a picture of heights: a square of its own uv, text laid on it, read back.
word = "VOCO  VENTOS  *  "
plate = ra.Mesh([[-.5, -.5, 0], [.5, -.5, 0], [.5, .5, 0], [-.5, .5, 0]], [[0, 1, 2], [0, 2, 3]], uv=np.float32([[0, 0], [1, 0], [1, 1], [0, 1]]))
text = ra.solid.text(word.strip(), size=.09, t=.02, align="centre").move((0, -.03, -.01))
text = text.join(ra.solid.box((1.2, 1.2, .01), at=(0, 0, -.006)))
letters = np.clip(plate.bake(text, 2048, want="height", cage=.05)["height"] / .01, 0, 1)
for k in (1, 2, 3):                                                     # cast, not cut: its edges are a little round
    letters = (letters + np.roll(letters, k, 0) + np.roll(letters, -k, 0) + np.roll(letters, k, 1) + np.roll(letters, -k, 1)) / 5

# The bell.
outer = curve([(0, .80), (.10, .80), (.185, .77), (.215, .70), (.225, .60), (.24, .45), (.27, .30), (.325, .15), (.395, .04), (.415, .005)], 640)
inner = curve([(.405, 0), (.37, .035), (.29, .16), (.235, .32), (.205, .5), (.195, .65), (.15, .735), (0, .745)], 160)
prof = np.vstack([outer, inner])
z = prof[:, 1]


def relief(a, s):
    h, out = z[s], s < 640
    up = np.zeros_like(a)
    for at, wide, high in ((.735, .006, .004), (.715, .004, .003), (.60, .005, .004), (.585, .003, .002), (.17, .006, .004), (.15, .004, .003), (.075, .008, .005)):
        up += high * np.sqrt(np.clip(1 - ((h - at) / wide) ** 2, 0, 1))
    x, y = (a / (2 * np.pi) * 2) % 1, (h - .655) / .09
    on = np.abs(y) < .5
    up += on * .005 * letters[np.clip(((.5 - y * .09) * 2048), 0, 2047).astype(int), (x * 2047).astype(int)]
    b = (a * 12 / (2 * np.pi)) % 1 - .5                                # twelve rosettes, eight petals
    q, w = b * .27 * 2 * np.pi / 12, (h - .375)
    r, t = np.hypot(q, w), np.arctan2(w, q)
    petal = .024 + .016 * np.abs(np.cos(4 * t))
    up += .006 * np.clip(1 - (r / petal) ** 4, 0, 1) * (.55 + .45 * np.abs(np.cos(4 * t))) * (r > .009) + .007 * np.sqrt(np.clip(1 - (r / .009) ** 2, 0, 1))
    c = (a * 40 / (2 * np.pi)) % 1                                      # a row of leaves over the lip
    up += .004 * np.clip(1 - np.abs(c - .5) * 2 - np.clip((h - .19) / .05, 0, 1), 0, 1) ** .5 * ((h > .185) & (h < .24))
    return up * out


v, f = turned(prof, 1000, relief)
v += (v / np.maximum(np.linalg.norm(v, axis=1, keepdims=True), .1)) * (fbm(v, .06)[:, None] * .0012 + noise(v, .006, 9)[:, None] * .00025)
bell = ra.Mesh(v, f, mat="Bronze")
crown = [ra.solid.tube([(x * .02, y * .02, .79), (x * .085, y * .085, .84), (x * .075, y * .075, .90), (0, 0, .92)], .017, seg=24, bend=.03) for x, y in ((1, 0), (-1, 0), (0, 1), (0, -1))]
crown = ra.solid.blend([*crown, ra.solid.cyl(.03, .15, at=(0, 0, .85), seg=48)], r=.012, mat="Bronze")
ball = turned(np.vstack([curve([(0, .30), (.014, .30), (.016, .10), (.05, .05), (.055, .01), (.03, -.04), (.018, -.07), (0, -.07)], 200)]), 200)
high = bell.join(crown).add(ra.Mesh(*ball, mat="Iron"), ra.solid.tube([(0, 0, .29), (0, 0, .76)], .008, mat="Iron"))
print(high)
if len(sys.argv) > 1:
    np.savez(sys.argv[1], v=high.v, f=high.f)

low = high.fewer(tris=12000).unwrap(2048)
maps = low.bake(high, 2048, want="normal ao edge=.006 cavity=.004 p n mat")
print(low, low.told)

# Paint: every pixel knows where it is, what is near and which way it looks.
p, n, ao, edge, dent = maps["p"], maps["n"], maps["ao"] / 255., maps["edge"] / 255., maps["cavity"] / 255.
big, small = fbm(p, .22), fbm(p, .03, 3, 5)
streak = fbm(p * [1, 1, .08], .02, 3, 8)
green = np.clip(.52 - ao * .55 + dent * .5 + big * .9 + streak * .5 + small * .25 - edge * .8 + .25 * np.clip(.3 - p[..., 2], 0, 1), 0, 1)
green = np.clip((green - .18) * 3, 0, 1)
rub = np.clip(edge * 1.6 - .35 + small * .4, 0, 1)[..., None]
bronze = np.array([.33, .22, .13]) * (1 + .35 * big[..., None]) + np.array([.05, .02, 0]) * small[..., None]
patina = np.array([.27, .43, .37]) * (1 + .45 * small[..., None]) + np.array([.08, .10, .06]) * streak[..., None]
color = bronze * (1 - green[..., None]) + patina * green[..., None]
color = color * (1 - rub) + np.array([.72, .50, .27]) * rub
iron = (maps["mat"] == high.mats.index("Iron"))[..., None]
color = np.where(iron, np.array([.16, .11, .085]) * (1 + .7 * small[..., None]) + np.array([.18, .07, .02]) * np.clip(streak * 2, 0, 1)[..., None], color)
grime = np.clip(1 - ao * 1.15 + dent * .3, 0, 1)[..., None] * .55
color = np.clip(color * (1 - grime), 0, 1)
rough = np.clip(.42 + .4 * green + .15 * small - .2 * rub[..., 0] + iron[..., 0] * .25, .12, 1)
metal = np.clip(1 - green * .95 - iron[..., 0], 0, 1)
look = dict(color=color, rough=rough, metal=metal, normal=maps["normal"], ao=maps["ao"])

# Its yoke: a beam of my own, painted by what the program knows of oak, and straps of iron.
beam = ra.solid.box((.95, .15, .14), at=(0, 0, .99), bev=.012, mat="Oak").weather("wood", age=.6)
beam = beam.fewer(tris=2500).painted({"Oak": ra.tex.like("oak", wear=.5, dirt=.5)}, 1024, high=beam)
strap = ra.solid.box((.05, .162, .152), at=(-.16, 0, .99), bev=.004, mat="Strap").add(ra.solid.box((.05, .162, .152), at=(.16, 0, .99), bev=.004, mat="Strap")).unwrap(512)
at = strap.bake(None, 512, want="p edge ao")
black = np.array([.13, .10, .085]) * (1 + .8 * fbm(at["p"], .03, 3))[..., None] + at["edge"][..., None] / 255 * np.array([.22, .19, .17])
low.mat, low.mats, low.looks = low.mat * 0, ["Bell"], {"Bell": look}         # one picture, one material
strap.looks = {"Strap": dict(color=np.clip(black, 0, 1), rough=np.clip(.75 - at["edge"] / 400., 0, 1), metal=0, ao=at["ao"])}

whole = low.add(beam, strap)
print(whole.write("SM_Bell.glb", far=[.4, .12], collide="mesh", sockets={"swing": (0, 0, .99)}))
print("\n".join(whole.check()))
