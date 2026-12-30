# An oil can with a peacock's tail of files
a = Asset("SM_PeacockOiler")
R = Rng("files")
# the body: a pump oiler, its spout a neck, its handle a leg
a.lathe([(0, 0), (.044, 0), (.0465, .002), (.0465, .007), (.0445, .009), (.0440, .048), (.0420, .056), (.030, .068), (.0150, .074), (.0120, .077), (.0120, .084), (0, .084)], "Tin", seg=112)
for z in (.012, .044):
    a.lathe([(.0435, z - .0018), (.0452, z - .0010), (.0452, z + .0010), (.0435, z + .0018), (.0435, z - .0018)], "Tin", seg=96)
a.add(solid.nut(.0135, .010, sides=6), "Brass", at=(0, 0, .082))
a.lathe([(0, 0), (.0085, 0), (.0080, .010), (.0060, .014), (0, .014)], "Brass", at=(0, 0, .091), seg=40)
# spout: long neck, S-bent forward to a beak
neck = path.spline([(0, 0, .100), (0, -.006, .126), (0, -.028, .150), (0, -.042, .176), (0, -.036, .204), (0, -.050, .226), (0, -.074, .224)], 60)
a.tube(neck, lambda t: .0062 - .0024 * t, "Copper", seg=24)
E1 = neck[-1]
hd = solid.clay(fine=.0006).ball((0, -.052, .2265), (.0085, .0115, .0088)).limb([(0, -.060, .2255, .0058), (0, -.074, .2235, .0032), (0, -.088, .2195, .0016)], join=.003)
hd = hd.cut(solid.cyl(.0007, .03, at=(0, -.09, .219), rot=(78, 0, 0), seg=12))
a.add(hd, "Copper")
for s in (-1, 1):
    a.add(solid.lathe([(0, 0), (.0034, 0), (.0036, .0006), (.0028, .0012), (0, .0014)], seg=24), "Brass", at=(s * .0076, -.054, .229), rot=(0, s * 78, 0))
    a.add(solid.ball(.0014, at=(s * .0090, -.054, .2292), seg=16), "Black")
for k in range(5):
    t = radians(-34 + 17 * k)
    p, q = (0, -.049, .2340), (.0150 * sin(t), -.046, .2340 + .0175 * cos(t))
    a.tube([p, q], .00045, "Brass", seg=6)
    a.add(solid.nut(.0024, .0014, sides=6), "Steel", at=q, rot=(90, 0, 0))
# pump lever and a thumb ring behind, a wing each side made of a spanner's jaw
a.tube(path.spline([(0, .008, .097), (0, .030, .108), (0, .052, .104), (0, .066, .088), (0, .070, .066)], 30), lambda t: .0034, "Steel", seg=14)
a.add(solid.box((.012, .0030, .020), at=(0, .0715, .062), bev=.0012), "Steel")
for s in (-1, 1):
    w = solid.sheet([(-.022, -.004), (.010, -.006), (.018, -.012), (.030, -.010), (.026, -.003), (.021, -.001), (.021, .005), (.027, .007), (.030, .013), (.018, .014), (.010, .007), (-.022, .005), (-.028, .0005)], [[(-.0225 + .0026 * cos(radians(g)), .0005 + .0026 * sin(radians(g))) for g in range(0, 360, 30)]], .0040, bev=.0008)
    a.add(w, "Steel", at=(s * .0465, .004, .034), rot=(90, 0, 90 * s + (0 if s > 0 else 0)))
# the tail: files in three ranks, a fan behind the can, tangs riveted in an iron half-round
FAN = (0, .052, .060)
def file_(l, w, t, kind, seed):
    # blade along +z from the ferrule, teeth cut across; tang below
    if kind == 0:
        o = [(-w / 2, 0), (w / 2, 0), (w / 2, l * .72), (w * .34, l * .93), (w * .14, l), (-w * .14, l), (-w * .34, l * .93), (-w / 2, l * .72)]
        b = solid.sheet(o, [], t, rot=(90, 0, 0), at=(0, t / 2, 0), bev=.0003)
        c = solid.box((w * 2, .0008, .00045), rot=(0, 28, 0))
        n = int(l * .92 / .0019)
        return b.cut(c.move(at=(0, -t / 2, .006)).array(n, (0, 0, .0019)))
    b = solid.cyl(w * .36, l, r2=w * .16, seg=20, at=(0, 0, l / 2))
    return b.cut(solid.tube([(w * .37 * (1 - .55 * k / 199) * cos(k * .62), w * .37 * (1 - .55 * k / 199) * sin(k * .62), .004 + (l - .008) * k / 199) for k in range(200)], .00035, seg=4))
KIND = [file_(.150, .0125, .0030, 0, 1), file_(.118, .0110, .0028, 0, 2), file_(.086, .0100, .0026, 0, 3), file_(.135, .0105, .003, 1, 4)]
KIND = [k.fewer(tris=2400) for k in KIND]
def eye(m, z, k):
    # the peacock's eye: washers in washers, with a blue glass heart, at the file's end
    for (r, h, mat) in [(.0092 * k, .0012, "Copper"), (.0072 * k, .0020, "Brass"), (.0050 * k, .0028, "Verd")]:
        a.add(solid.cyl(r, h, rot=(90, 0, 0), at=(0, -.0016 - h / 2, z), seg=28).bevel(.0002), mat, m=m)
    a.add(solid.ball((.0032 * k, .0022, .0032 * k), at=(0, -.0050, z), seg=28), "Blue", m=m)
for (rank, n, spread, r0, dy) in [(0, 13, 78, .020, .012), (1, 12, 72, .017, .005), (2, 9, 60, .014, -.002)]:
    for k in range(n):
        t = -spread + 2 * spread * k / (n - 1)
        round_ = rank == 0 and k % 2
        m = xf((FAN[0], FAN[1] + dy, FAN[2]), (-9 + rank * 2.0, t, 0))
        f = KIND[3] if round_ else KIND[rank]
        a.add(f.move(at=(0, 0, r0 + .012)), "File", m=m)
        a.add(solid.lathe([(0, r0 - .012), (.0036, r0 - .012), (.0046, r0 + .002), (.0050, r0 + .012), (.0044, r0 + .0145), (0, r0 + .0145)], seg=20), "Brass", m=m)
        if not round_:
            eye(m, r0 + .012 + [.150, .118, .086][rank] * .90, [1.0, .86, .74][rank])
a.add(solid.sheet([(0, -.020)] + [(.034 * cos(radians(g)), .034 * sin(radians(g))) for g in range(-20, 201, 10)], [], .0045, rot=(90, 0, 0), bev=.0008), "Steel", at=(0, FAN[1] + .021, FAN[2]))
for k in range(7):
    t = radians(15 + 25 * k)
    a.add(solid.ball((.0026, .0018, .0026), seg=14), "Brass", at=(.028 * cos(t), FAN[1] + .0160, FAN[2] + .028 * sin(t)))
a.add(solid.box((.012, .034, .0045), at=(0, .052, .050), bev=.0008), "Steel")
# a drop of oil at the beak
a.lathe([(0, 0), (.0011, .0005), (.0016, .0017), (.0012, .0031), (.0003, .0048), (0, .0052)], "Oil", at=(0, -.0890, .2135), seg=24)
a.texture(alike=True, mats={"Tin": tex.like("paint", under="steel", color="#1f5a63", wear=.6, rust=.3, dirt=.5), "Copper": tex.like("copper", wear=.5, dirt=.45, age=.4, rust=.25), "Brass": tex.like("brass", wear=.45, dirt=.5, age=.4), "Steel": tex.like("steel", wear=.5, dirt=.5, rust=.2), "Black": tex.like("lacquer", color="#080808"),
    "File": tex.like("steel", kind="browned", wear=.6, rust=.25, dirt=.4), "Verd": tex.like("paint", under="brass", color="#2f8f6a", wear=.35), "Blue": tex.like("lacquer", color="#143f9c", wear=.05)}, size=2048)
a.done(tris=30000)
material("Oil", glass=1, ior=1.47, color="#c98a1a", depth=.004)
render("oilcan", of="SM_PeacockOiler", light="product", floor="#7d7a75", size=(1000, 900), camera=[{"name": "whole", "turn": 24, "tilt": 12}, {"name": "near", "turn": 12, "tilt": 8, "on": (.05, .05, .165), "near": .055}])
