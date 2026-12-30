"""A newt that walks, start to end: parts, warts, paint and walk in numpy, all else by relay_art. python3 newt.py"""
import numpy as np
import relay_art as ra
from own import curve, fbm, noise
rng = np.random.default_rng(5)


def limb(pts, radii, n=60, m=64, flat=1.):
    """A closed skin round a smooth line, its radii between those given, its ends round; flat: how high of how wide."""
    c, s = curve(pts, 400), (1 - np.cos(np.linspace(0, np.pi, n))) / 2
    c = np.stack([np.interp(s, np.linspace(0, 1, 400), c[:, k]) for k in range(3)], 1)
    r = np.interp(s, np.linspace(0, 1, len(radii)), radii)
    d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(c, axis=0), axis=1))]
    for way, end in ((d, r[0]), (d[-1] - d, r[-1])):
        r = r * np.sqrt(np.clip(1 - np.clip(1 - way / end, 0, 1) ** 2, .02, 1))
    t = np.gradient(c, axis=0)
    t /= np.linalg.norm(t, axis=1, keepdims=True)
    side = np.cross(t, [0, 0, 1.])
    side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-6)
    up = np.cross(side, t)
    a = np.arange(m) * 2 * np.pi / m
    v = c[:, None] + r[:, None, None] * (np.cos(a)[None, :, None] * side[:, None] + flat * np.sin(a)[None, :, None] * up[:, None])
    i, j = (x.ravel() for x in np.meshgrid(np.arange(n - 1), np.arange(m), indexing="ij"))
    k = (j + 1) % m
    f = np.vstack([np.c_[i * m + j, i * m + k, (i + 1) * m + k], np.c_[i * m + j, (i + 1) * m + k, (i + 1) * m + j],
                   np.c_[np.full(m, n * m), np.arange(m)[::-1], (np.arange(m)[::-1] - 1) % m][:, [0, 1, 2]], np.c_[np.full(m, n * m + 1), (n - 1) * m + np.arange(m), (n - 1) * m + (np.arange(m) + 1) % m]])
    return ra.Mesh(np.vstack([v.reshape(-1, 3), c[0], c[-1]]), f[:, ::-1], mat="Skin")


# Metres; it looks to -Y. Trunk and head in one, tail, four legs with toes.
parts = [limb([(0, -.062, .0125), (0, -.050, .0135), (0, -.036, .013), (0, -.015, .0135), (0, .012, .013), (0, .032, .0115)], [.0062, .0092, .0085, .0098, .0100, .0065], flat=.78),
         limb([(0, .008, .0125), (0, .032, .0112), (0, .058, .009), (0, .085, .0068), (0, .112, .005)], [.0060, .0058, .0048, .0036, .0011], flat=1.45)]
joints = {}
for s, x in (("l", 1), ("r", -1)):
    for name, y, way in (("arm", -.026, -1), ("leg", .026, 1)):
        hip, knee, foot = (x * .007, y, .011), (x * .0185, y + way * .003, .0125), (x * .0225, y - .004, .0022)
        parts.append(limb([hip, knee, foot], [.0036, .0028, .0024, .0018]))
        joints[f"{name}_{s}"] = [hip, knee, foot, (x * .027, y - .009, .001)]
        for a in (-50, -20, 10, 45):
            q = np.radians(a)
            parts.append(limb([foot, (foot[0] + x * .0045 * np.cos(q), foot[1] - .0045 * np.cos(q) * .6 + .005 * np.sin(q), .0014), (foot[0] + x * .0085 * np.cos(q), foot[1] - .0085 * np.cos(q) * .6 + .009 * np.sin(q), .0009)], [.0013, .0009, .0007], 24, 24))
    parts.append(limb([(x * .0052, -.0535, .0175), (x * .0058, -.0508, .0180), (x * .0052, -.0480, .0174)], [.0012, .0025, .0012], 24, 32))
body = ra.solid.blend(parts, r=.0022, fine=.0005, mat="Skin")

# Warts: rows of points on the skin, each a small dome, over a fine grain.
fine = body.dense(.00045)
v, n = fine.v, fine.point_ways()
seeds = v[rng.choice(len(v), 1500, replace=False)]
seeds = seeds[(np.abs(seeds[:, 0]) < .02) & (seeds[:, 2] > .008)]
size = rng.uniform(.0003, .0009, len(seeds))
high_ = np.zeros(len(v))
for p, r in zip(seeds, size):
    near = np.abs(v - p).max(1) < r
    high_[near] = np.maximum(high_[near], r * .55 * np.sqrt(np.clip(1 - (np.linalg.norm(v[near] - p, axis=1) / r) ** 2, 0, 1)))
fold = -.00025 * np.clip(np.sin(v[:, 1] * 2 * np.pi / .0062), .6, 1) * (np.abs(v[:, 1]) < .03) * (np.abs(v[:, 0]) > .006) * (np.abs(v[:, 0]) < .0105)
mouth = -.00045 * np.exp(-((v[:, 2] - .0112 - .0010 * np.cos(v[:, 0] / .0035)) / .00035) ** 2) * np.clip((-.0505 - v[:, 1]) / .003, 0, 1)
fine = fine.copy(v=v + n * (high_ + fold + mouth + fbm(v, .0012, 3) * .00012)[:, None])

eyes = [ra.Mesh(*(lambda e: (e.v, e.f))(ra.solid.ball(.0021, seg=48, at=(x * .0064, -.0512, .0182))), mat="Eye") for x in (1, -1)]
print(fine)
low = body.retopo(8000).unwrap(2048)          # the smooth body: its warts are in the pictures, not in its outline
maps = low.bake(fine, 2048, want="normal ao cavity=.0006 edge=.0006 p n")
print(low, low.told)

p, ao, dent, edge = maps["p"], maps["ao"] / 255., maps["cavity"] / 255., maps["edge"] / 255.
big, spots = fbm(p, .012), noise(p, .0052, 3) + .35 * noise(p, .002, 4)
belly = np.clip((.0085 - p[..., 2] + .0012 * big) / .0016, 0, 1) * (np.abs(p[..., 0]) < .012)
back = np.array([.17, .145, .085]) * (1 + .5 * big[..., None]) + np.array([.09, .075, .03]) * edge[..., None]
back = np.where((spots > .42)[..., None], np.array([.035, .03, .022]), back)
fire = np.array([.80, .25, .035]) * (1 + .2 * big[..., None])
fire = np.where((spots > .30)[..., None], np.array([.05, .03, .02]), fire)
color = back * (1 - belly[..., None]) + fire * belly[..., None]
crest = np.clip(1 - np.abs(p[..., 0]) / .0012, 0, 1) * (p[..., 2] > .012)
color = np.clip((color + crest[..., None] * np.array([.35, .22, .05])) * (1 - .5 * dent[..., None]), 0, 1)
skin = dict(color=color, rough=np.clip(.38 + .25 * dent - .12 * edge + .1 * big, .1, 1), metal=0., normal=maps["normal"], ao=maps["ao"], coat=.35)

# Eyes: gold with a slit pupil, wet.
eye = eyes[0].add(eyes[1]).unwrap(256)
at = eye.bake(None, 256, want="p")["p"]
q = np.stack([np.abs(at[..., 0]) - .0064, at[..., 1] + .0512, at[..., 2] - .0182], -1) / .0021
pupil = np.hypot(q[..., 1] * .8 + .12, q[..., 2] * 1.3) < .42
gold = np.array([.62, .40, .10]) * (1 + .5 * noise(at, .0003)[..., None])
eye.looks = {"Eye": dict(color=np.clip(np.where(pupil[..., None], .01, gold), 0, 1), rough=.08, metal=0., coat=1)}
low.looks = {"Skin": skin}

# Bones where its joints are; one skin of both; then a walk: the trunk bends, legs across from each other go together.
newt = low.add(eye).rig(at={**joints, "spine": [(0, .026, .0115), (0, .005, .0125), (0, -.014, .013)], "neck": [(0, -.034, .013), (0, -.044, .0135), (0, -.064, .0125)],
                            "tail": [(0, .034, .0112), (0, .055, .009), (0, .075, .0072), (0, .095, .006), (0, .113, .005)]}, root=(0, .026, .0115), only=True)
names = newt.bones.names
print(names)
T, t = 32, np.arange(32) * 2 * np.pi / 32
turn = np.zeros((T, len(names), 3))
for i, name in enumerate(names):
    k = int("".join(c for c in name if c.isdigit()) or 0)
    if name.startswith("spine"): turn[:, i, 2] = 9 * np.sin(t - k * .5)
    if name.startswith("neck"): turn[:, i, 2] = -8 * np.sin(t - 1.2)
    if name.startswith("tail") and k: turn[:, i, 2] = 15 * np.sin(t + 1.5 - k * .95)
    if name.startswith(("arm", "leg")):
        side, early = 1 if name.endswith("_l") else -1, 0 if name[:3] + name[-1] in ("arml", "legr") else np.pi
        if k == 1: turn[:, i, 2], turn[:, i, 1] = side * -24 * np.sin(t + early), side * -16 * np.clip(np.cos(t + early), 0, 1)
        if k == 2: turn[:, i, 2] = side * 14 * np.sin(t + early + .6)
print(newt.write("SK_Newt.glb", far=[.4], clips={"Walk": {"turn": turn, "fps": 32, "loop": True}}, shapes={"breath": newt.point_ways() * (np.exp(-((newt.v - [0, -.012, .008]) / [.011, .016, .009]) ** 2 @ np.ones(3)) * .0016)[:, None]}))
print("\n".join(newt.check()))
