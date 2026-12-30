# A mask made of a split pumpkin and piano keys
a = Asset("SM_PumpkinMask")
W, H, D = .105, .112, .088
def pump(k, thin):
    def f(u, v):
        t = 2 * pi * u
        p = -pi / 2 + pi * v
        q = 1 - .050 * pow(abs(cos(t * 5.5)), 8) * cos(p)
        s = k * q
        z = sin(p) * (1 - .14 * pow(abs(sin(p)), 10))
        return ((W * s - thin) * cos(p) * sin(t), -(D * s - thin) * cos(p) * cos(t), (H * k - thin) * z)
    return solid.surface(f, nu=176, nv=72, close_u=True)
# outer less inner, front half only, holes for eyes and nose, a wide mouth for the keys
hull = pump(1, 0).cut(pump(1, .0105)).cut(solid.box((.4, .2, .4), at=(0, .1 - .008, 0)))
def eye(s):
    return solid.sheet([(s * .016, .010), (s * .030, .004), (s * .056, .016), (s * .066, .040), (s * .050, .036), (s * .028, .030)], [], .2, rot=(90, 0, 0), at=(0, .0, .004), bev=0)
mouth = [(-.068, -.022), (-.040, -.034), (0, -.038), (.040, -.034), (.068, -.022), (.064, -.050), (.040, -.070), (0, -.078), (-.040, -.070), (-.064, -.050)]
hull = hull.cut(eye(1)).cut(eye(-1)).cut(solid.sheet([(-.010, -.012), (.010, -.012), (.004, .010), (0, .016), (-.004, .010)], [], .2, rot=(90, 0, 0), bev=0)).cut(solid.sheet(mouth, [], .2, rot=(90, 0, 0), bev=0))
hull = hull.worn(.0012).push(tex.noise("fbm", .03, rough=.6) * .0012)
# the split: a crack from the brow to the crown, laced with piano wire
crk = [(-.006, .046), (.003, .060), (-.004, .075), (.004, .092), (0, .13), (.010, .13), (.009, .092), (.002, .075), (.009, .060), (0, .046)]
hull = hull.cut(solid.sheet([(x * 1.2 - .001, y) for (x, y) in crk], [], .2, rot=(90, 0, 0), bev=0))
a.add(hull, "Rind")
def skin(x, z, out=0):
    # the front of the pumpkin at x, z
    h = max(0, 1 - pow(z / H, 2))
    y = -D * sqrt(max(0, h - pow(x / W, 2))) * .975
    return (x, y - out, z)
for k in range(5):
    z = .055 + .0095 * k
    s = 1 if k % 2 else -1
    p = [skin(-.017, z, -.004), skin(-.016, z, .0016), skin(-.006, z + s * .002, .0035), skin(.012, z + s * .004, .0035), skin(.022, z + s * .005, .0016), skin(.023, z + s * .005, -.004)]
    a.tube(path.spline(p, 20), .0011, "Wire", seg=8)
    for q in (p[1], p[4]):
        a.add(solid.lathe([(.0013, 0), (.0030, 0), (.0032, .0007), (.0026, .0014), (.0015, .0014), (.0013, 0)], seg=24), "Brass", at=q, rot=(90, 0, degrees(atan2(q[0], -q[1] * 1.0)) * .8))
# teeth: white keys along the mouth's lower and upper rim, black ones between
def row(n, up, z0, l, tilt):
    for k in range(n):
        u = (k - (n - 1) / 2) / ((n - 1) / 2)
        x = u * .056
        z = z0 + up * -.012 * u * u * -1
        p = skin(x, z, -.004)
        turn = degrees(atan2(x * D * D, W * W * sqrt(max(.01, 1 - pow(x / W, 2) - pow(z / H, 2))) * D * .8)) * .62
        length = l * (1 - .28 * u * u)
        key = solid.box((.0112, .0085, length), at=(0, 0, -up * length / 2), bev=.0008, seg=2)
        a.add(key, "Ivory", at=p, rot=(tilt * up, 0, turn))
        if (k % 7) not in (2, 6) and k < n - 1:
            u2 = (k + .5 - (n - 1) / 2) / ((n - 1) / 2)
            x2 = u2 * .056
            p2 = skin(x2, z0 + up * .012 * u2 * u2, .0020)
            b = solid.box((.0062, .0075, length * .62), at=(0, 0, -up * length * .31), bev=.0010, seg=2)
            a.add(b, "Ebony", at=p2, rot=(tilt * up, 0, turn))
row(11, 1, -.030, .030, 5)
row(10, -1, -.073, .018, 4)
# brows of black keys, cheeks with tuning pins, a crest of hammers
for s in (-1, 1):
    for k in range(5):
        x = s * (.020 + .0105 * k)
        z = .052 + .0075 * sin(k * .9) + .002 * k
        q = skin(x, z, .0015)
        a.add(solid.box((.0085, .0078, .026 - .002 * k), bev=.0010, seg=2), "Ebony", at=q, rot=(-24, 0, s * (12 + 9 * k))) if False else a.add(solid.box((.0085, .0078, .026 - .002 * k), bev=.0010, seg=2), "Ebony", at=q, rot=(-14 - k, s * (14 + 7 * k), s * (8 + 8 * k)))
    for k in range(6):
        x, z = s * (.052 + .0085 * (k % 3)), -.004 - .010 * (k // 3) + .003 * (k % 3)
        q = skin(x, z, 0)
        m = xf(q, (90, 0, degrees(atan2(x, -q[1])) * .9))
        a.add(solid.cyl(.0022, .010, seg=20, at=(0, 0, .003)).bevel(.0004).add(solid.box((.0030, .0030, .004), at=(0, 0, .009), bev=.0003)), "Steel", m=m)
        a.add(solid.tube([(.0030 * cos(t * .5), .0030 * sin(t * .5), .0014 + .00016 * t) for t in range(30)], .00042, seg=6), "Copper", m=m)
for k in range(9):
    t = -52 + 13 * k
    m = xf((0, -.018, .0), (0, t, 0))
    b = .098 + .010 * cos(radians(t * 1.5))
    a.add(solid.box((.0042, .0042, .050), at=(0, 0, b + .018), bev=.0006), "Maple", m=m)
    a.add(solid.sheet([(-.006, -.010), (.006, -.010), (.0085, -.002), (.0070, .007), (0, .0105), (-.0070, .007), (-.0085, -.002)], [], .0095, rot=(90, 0, 0), at=(0, .00475, b + .050)).bevel(.0012), "Felt", m=m)
# stem, dry and bent, at the crown
st = solid.clay(fine=.0008).limb([(0, -.012, .098, .013), (.002, -.012, .108, .0085), (.006, -.014, .122, .0068), (.016, -.016, .134, .0072), (.022, -.017, .137, .0066)], strands=6, join=.003)
a.add(st, "Stem")
# leather straps at the sides
for s in (-1, 1):
    a.add(solid.sweep("strap", path.spline([(s * .099, -.010, .006), (s * .106, .012, .008), (s * .098, .045, .014), (s * .080, .070, .010)], 20), size=(.014, .0022)), "Leather")
    a.add(solid.cyl(.0045, .0032, seg=28, rot=(0, 90, 0)).bevel(.0008), "Brass", at=(s * .1035, -.006, .006))
a.texture({"Rind": [tex.layer(color=tex.ramp(tex.noise("fbm", .04, rough=.65, warp=.3) * .7 + tex.noise("spots", .003) * .3, ["#a8480f", "#d8701a", "#ea9433"]), rough=.42, height=tex.noise("fbm", .003, rough=.7) * .00012), tex.layer(color="#e8b45c", rough=.7, mask=tex.facing((0, 1, 0)).step(.05, .4)), tex.layer(color="#6b2f0c", mask=tex.cavity(.004) * .7), tex.layer(color="#f0c98a", mask=tex.edge(.0014) * .6)],
    "Ivory": tex.like("bone", color="#ece3cb", dirt=.4, wear=.2), "Ebony": tex.like("lacquer", color="#0d0b0a", wear=.35), "Wire": tex.like("steel", rust=.3), "Steel": tex.like("steel", rust=.2), "Copper": tex.like("copper"), "Brass": tex.like("brass", dirt=.5),
    "Maple": tex.like("ash"), "Felt": tex.like("felt", color="#e6ddc6", dirt=.4), "Stem": tex.like("bark", kind="dead", color="#7a6b42", scale=.2), "Leather": tex.like("leather", color="#3a2114", wear=.5)}, size=2048)
a.done(tris=70000)
render("mask", of="SM_PumpkinMask", light="product", floor="#6d6a66", size=(900, 1000), camera=[{"name": "whole", "turn": 24, "tilt": 6}, {"name": "near", "turn": 8, "tilt": 0, "on": (0, -.08, -.05), "near": .05}])
