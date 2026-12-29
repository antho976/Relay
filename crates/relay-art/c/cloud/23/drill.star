# A cordless drill driver, used on sites: two shells screwed together, rubber moulded on, clutch, keyless chuck, battery.
a = Asset("SM_Drill")
AX = .176                                          # the height of its axis; the chuck looks to -Y

def slab(outline, t, x=0, bev=0):                  # an outline in (y, z), t thick along x
    return solid.sheet(outline, [], t, bev=bev).move(at=(0, 0, -t / 2)).move(rot=(90, 0, 90)).move(at=(x, 0, 0))
def ring(prof, seg=96):                            # (r, y) turned round the drill's axis, y towards the back
    return solid.lathe(prof, seg=seg).move(rot=(-90, 0, 0)).move(at=(0, 0, AX))
def both(s): return s.add(s.mirror("x", weld=False))

def pchip(keys, ys):                               # sections (y, w, h, r ..) between those given, smooth and with no overshoot
    m = len(keys[0])
    n = len(keys)
    tang = []
    for i in range(n):
        row = [0]
        for k in range(1, m):
            if i == 0 or i == n - 1:
                j = 0 if i == 0 else n - 2
                row.append((keys[j + 1][k] - keys[j][k]) / (keys[j + 1][0] - keys[j][0]))
            else:
                a_ = (keys[i][k] - keys[i - 1][k]) / (keys[i][0] - keys[i - 1][0])
                b_ = (keys[i + 1][k] - keys[i][k]) / (keys[i + 1][0] - keys[i][0])
                row.append(0 if a_ * b_ <= 0 else 2 * a_ * b_ / (a_ + b_))
        tang.append(row)
    out = []
    for y in ys:
        for i in range(n - 1):
            lo, hi = min(keys[i][0], keys[i + 1][0]), max(keys[i][0], keys[i + 1][0])
            if y >= lo and y <= hi:
                h = keys[i + 1][0] - keys[i][0]
                t = (y - keys[i][0]) / h
                p = [y]
                for k in range(1, m):
                    p.append((1 + 2 * t) * (1 - t) * (1 - t) * keys[i][k] + t * (1 - t) * (1 - t) * h * tang[i][k] + t * t * (3 - 2 * t) * keys[i + 1][k] + t * t * (t - 1) * h * tang[i + 1][k])
                out.append(tuple(p))
                break
    return out
def fine(keys, step):
    ys = []
    for i in range(len(keys) - 1):
        n = max(1, int(abs(keys[i + 1][0] - keys[i][0]) / step))
        ys += [keys[i][0] + (keys[i + 1][0] - keys[i][0]) * j / n for j in range(n)]
    return pchip(keys, ys + [keys[-1][0]])

# ---- the two shells as one body
def across(y, w, h, r, z=AX): return [(p[0], y, z + p[1]) for p in rr(w, h, r, seg=10)]
HOUSE = [(.0640, .034, .038, .015), (.0630, .042, .046, .019), (.0600, .049, .053, .022), (.0530, .056, .060, .025), (.0400, .060, .064, .027), (.0150, .062, .066, .028),
                                         (-.0150, .061, .064, .028), (-.0320, .058, .060, .0275), (-.0420, .054, .055, .0265), (-.0450, .052, .052, .0255)]
house = solid.loft([across(*q) for q in fine(HOUSE, .003)])
def level(z, y, w, d, r): return [(p[0], y + p[1], z) for p in rr(w, d, r, seg=10)]
HAND = [(.0500, .0100, .068, .098, .014), (.0570, .0100, .070, .100, .015), (.0640, .0120, .066, .092, .015), (.0710, .0170, .052, .070, .016), (.0790, .0215, .0415, .0530, .0165),
                                       (.0900, .0225, .0365, .0460, .0165), (.1050, .0205, .0350, .0440, .0165), (.1200, .0175, .0345, .0440, .0165), (.1380, .0150, .0345, .0480, .0165), (.1600, .0130, .0345, .0500, .0165)]
hand = solid.loft([level(*q) for q in fine(HAND, .003)])
body = house.blend(hand, r=.010)
guard = slab([(-.0140, .1230), (-.0030, .1230), (-.0030, .1470), (-.0140, .1470)], .0225)
body = body.cut(guard)

# ---- rubber: the body a little larger, kept where the mould let it in
grip = slab(path.spline([(.0600, .0790, 0), (.0520, .1000, 0), (.0480, .1250, 0), (.0560, .1450, 0), (.0720, .1560, 0), (.0720, .2000, 0), (.0560, .2010, 0), (.0470, .1800, 0), (.0330, .1560, 0), (.0215, .1400, 0),
                          (.0150, .1220, 0), (.0040, .1180, 0), (-.0200, .1170, 0), (-.0200, .0860, 0), (.0050, .0830, 0), (.0250, .0740, 0), (.0600, .0790, 0)], 90)[:-1] if False else
            [(p[0], p[1]) for p in path.spline([(.0640, .0800, 0), (.0560, .1050, 0), (.0560, .1300, 0), (.0720, .1500, 0), (.0740, .1800, 0), (.0720, .2100, 0), (.0560, .2080, 0), (.0470, .1840, 0), (.0330, .1580, 0), (.0215, .1410, 0),
                          (.0130, .1230, 0), (.0000, .1175, 0), (-.0200, .1160, 0), (-.0230, .1000, 0), (-.0200, .0860, 0), (.0050, .0830, 0), (.0250, .0750, 0), (.0500, .0740, 0)], 90)], .12)
rubber = body.offset(.0008).keep(grip)
for i in range(9):                                 # ribs across the back of the hand
    z = .0920 + .0050 * i
    rubber = rubber.cut(solid.tube([(-.03, .0445 - .0005 * i, z), (.03, .0445 - .0005 * i, z)], .0009, seg=12))
plate = solid.box((.0007, .3, .3), at=(0, 0, .15)).cut(body.offset(-.0008))
shell = body.cut(plate)
for k in range(5):                                 # vents over the motor
    y = .0360 - .0072 * k
    shell = shell.cut(solid.box((.012, .0030, .0200), at=(.0300, y, AX + .0060), rot=(18, 0, 0), bev=.001), solid.box((.012, .0030, .0200), at=(-.0300, y, AX + .0060), rot=(18, 0, 0), bev=.001))
SCREWS = [(-.0330, AX + .0170), (.0400, AX - .0190), (-.0330, AX - .0200), (.0240, .1040), (.0420, .0620), (-.0240, .0610)]
def side(y, z):                                    # how far out the side is there
    if z > .15:
        _, w, h, r = pchip(HOUSE, [y])[0]
        c = abs(z - AX)
    else:
        _, m, w, h, r = pchip(HAND, [z])[0]
        c = abs(y - m)
    over = c - (h / 2 - r)
    return w / 2 if over <= 0 else w / 2 - r + math.sqrt(max(0, r * r - over * over))
for y, z in SCREWS:
    shell = shell.cut(solid.cyl(.0036, .008, at=(side(y, z), y, z), rot=(0, 90, 0), seg=32))
    rubber = rubber.cut(solid.cyl(.0041, .010, at=(side(y, z), y, z), rot=(0, 90, 0), seg=32))
    head = solid.cyl(.0030, .0020, bev=.0004, seg=32) if False else solid.lathe([(0, 0), (.0030, 0), (.0030, .0012), (.0024, .0018), (0, .0018)], seg=32)
    a.add(head.cut(solid.gear(6, .00062, .004)).move(rot=(0, 90, 0)).move(at=(side(y, z) - .0030, y, z)), "Screw")
a.add(shell, "Shell", inside="Shell")
a.add(rubber, "Rubber", inside="Rubber")
a.add(solid.box((.045, .070, .040), at=(0, .010, AX), bev=.008), "Dark")

# ---- gear case, clutch, chuck, bit
a.add(ring([(0, -.0440), (.0245, -.0440), (.0255, -.0470), (.0255, -.0490), (0, -.0490)]), "Dark")
clutch = ring([(0, -.0490), (.0262, -.0490), (.0270, -.0500), (.0270, -.0640), (.0255, -.0670), (0, -.0670)])
teeth = solid.box((.0024, .0100, .0026), at=(0, -.0592, .0272), bev=.0007).around(20, axis="y").move(at=(0, 0, AX))
a.add(clutch.cut(teeth), "Accent")
for i in range(1, 11):
    t = (i - 5.5) * 18
    num = solid.text(str(i * 2 - 1), size=.0030, t=.0003, font="sans", mid=True).move(at=(0, -.0521, .02705)).move(rot=(0, t + 9, 0)).move(at=(0, 0, AX))
    a.add(num, "Print")
a.add(solid.box((.0030, .0040, .0008), at=(0, -.0465, AX + .0256), bev=.0003), "Print")
chuck = ring([(0, -.0670), (.0200, -.0670), (.0212, -.0680), (.0212, -.0730), (.0205, -.0738), (.0205, -.0746), (.0214, -.0754), (.0214, -.0960), (.0200, -.0985), (.0150, -.1060), (.0110, -.1085), (.0075, -.1090), (.0075, -.1030), (0, -.1030)])
flutes = solid.tube([(0, -.0765, .0222), (0, -.0945, .0222)], .0014, seg=16).around(24, axis="y").move(at=(0, 0, AX))
a.add(chuck.cut(flutes), "Chuck")
a.add(ring([(.0112, -.1088), (.0135, -.1072), (.0135, -.1062), (.0070, -.1062), (.0070, -.1096), (.0105, -.1096)]), "Steel")
for i in range(3):
    jaw = solid.box((.0038, .0100, .0046), at=(0, -.1075, .0052), bev=.0006).cut(solid.box((.02, .02, .004), at=(0, -.1130, .0085), rot=(35, 0, 0)))
    a.add(jaw.move(rot=(0, 120 * i, 0)).move(at=(0, 0, AX)), "Steel")
hexa = [(.00365 * math.cos(math.radians(60 * i)), .00365 * math.sin(math.radians(60 * i))) for i in range(6)]
bit = solid.sheet(hexa, [], .0280, bev=.0003).move(rot=(90, 0, 0)).move(at=(0, -.1000, AX))
a.add(bit, "Bit")
a.add(ring([(0, -.1275), (.0028, -.1275), (.0028, -.1300), (.0022, -.1330), (.0022, -.1500), (.0030, -.1520), (.0030, -.1555), (.0008, -.1590), (0, -.1590)], 32)
      .cut(*[solid.tube([(.0036 * math.cos(t), -.1500, AX + .0036 * math.sin(t)), (.0021 * math.cos(t), -.1600, AX + .0021 * math.sin(t))], .0011, seg=12) for t in [math.radians(45 + 90 * i) for i in range(4)]]), "Bit")

# ---- trigger, direction, gear slide, lamp
trig = [(p[0], p[1]) for p in path.spline([(-.0040, .1445, 0), (-.0125, .1440, 0), (-.0135, .1380, 0), (-.0115, .1320, 0), (-.0130, .1262, 0), (-.0040, .1255, 0)], 26)]
a.add(slab(trig + [(.0050, .1255), (.0050, .1445)], .0205, bev=.0022), "Accent")
a.add(solid.box((.0440, .0110, .0085), at=(0, .0040, .1520), bev=.0020, seg=3), "Dark")
a.add(both(solid.svg("M0 -1 L.9 .6 L-.9 .6 Z", .0045, .0004).move(rot=(90, 0, 90)).move(at=(.0220, .0040, .1520))), "Print")
a.add(solid.box((.0190, .0300, .0040), at=(0, .0080, AX + .0317), bev=.0012, seg=3), "Dark")
a.add(solid.box((.0150, .0130, .0050), at=(0, .0010, AX + .0350), bev=.0014, seg=3).grooves(every=.0026, axis="y", w=.0010, deep=.0007), "Accent")
for s, y in (("1", .0125), ("2", .0185)):
    a.add(solid.text(s, size=.0050, t=.0003, mid=True).move(at=(0, y, AX + .0346)), "Print")
a.add(solid.lathe([(0, 0), (.0038, 0), (.0038, .0010), (.0030, .0022), (0, .0026)], seg=32).move(rot=(70, 0, 0)).move(at=(0, -.0385, .0560)), "Lamp")

# ---- the battery
def pack(z0, z1, g):
    return solid.loft([level(z, .0060, .0700 + g + e, .1080 + g + e, .0120) for z, e in ((z0, -.0060), (z0 + .0010, -.0025), (z0 + .0030, 0), (z1 - .0020, 0), (z1 - .0005, -.0010), (z1, -.0025))])
cell = pack(0, .0490, 0)
cell = cell.cut(both(solid.box((.0060, .0620, .0090), at=(.0365, .0080, .0120), bev=.0015)))
for i in range(6):
    cell = cell.cut(both(solid.box((.0040, .0032, .0150), at=(.0355, -.0350 + .0065 * i, .0350), rot=(-14, 0, 0), bev=.0010)))
a.add(cell, "Pack")
a.add(both(solid.box((.0050, .0600, .0070), at=(.0345, .0080, .0120), bev=.0010)), "Accent")
a.add(solid.box((.0340, .0060, .0130), at=(0, -.0485, .0400), bev=.0022, seg=3).grooves(every=.0026, axis="z", w=.0010, deep=.0008), "Accent")
a.add(solid.box((.0300, .0030, .0085), at=(0, -.0480, .0220), bev=.0010), "Dark")
for i in range(4):
    a.add(solid.box((.0034, .0010, .0034), at=(-.0095 + .0050 * i, -.0497, .0220), bev=.0004), "Lit" if i < 3 else "Unlit")
a.add(solid.cyl(.0021, .0014, at=(.0110, -.0496, .0220), rot=(90, 0, 0), seg=24), "Accent")

# ---- what is printed on it
def label(s, size, y, z, on):
    t = solid.text(s, size=size, t=.0003, font="sans", mid=True)
    r = t.move(rot=(90, 0, 90)).move(at=(.0600, y, z)).wrap(on, offset=.0000, way=(-1, 0, 0))
    l = t.move(rot=(90, 0, -90)).move(at=(-.0600, y, z)).wrap(on, offset=.0000, way=(1, 0, 0))
    return [r, l]
for p in label("KORVA", .0084, -.0160, AX - .0075, body): a.add(p, "Ink")
for p in label("18V", .0120, .0330, .0330, cell): a.add(p, "Print")

n = tex.noise
dust = tex.layer(color="#a59a86", rough=.9, metal=0, mask=(tex.cavity(.003) * .7 + n("fbm", .012, rough=.8, warp=.4, seed=4).step(.62, .9) * .22 + tex.facing((0, 0, 1)) * n("fbm", .02, rough=.75, seed=8).step(.35, .8) * .3) * .75)
def plastic(color, seed, wear=.45): return tex.like("plastic", color=color, wear=wear, dirt=.45, seed=seed).add(
    tex.layer(rough=.62, mask=n("scratches", .03, seed=seed).step(.70, .92) * .7), dust)
a.texture({"Shell": plastic("#b9b4a6", 1), "Rubber": tex.like("rubber", color="#1d1d1c", wear=.4, dirt=.4).add(dust), "Dark": plastic("#232322", 2), "Accent": plastic("#c8451c", 3),
           "Pack": plastic("#262625", 4), "Chuck": tex.like("plastic", color="#1b1b1b", wear=.5, dirt=.4), "Steel": tex.like("steel", kind="brushed", wear=.4, dirt=.5), "Bit": tex.like("steel", kind="black", wear=.6),
           "Screw": tex.like("steel", kind="black", wear=.5, dirt=.6), "Ink": tex.like("paint", color="#c8451c", under="plastic", wear=.25), "Print": tex.like("paint", color="#e9e5da", under="plastic", wear=.25)}, size=2048)
material("Lit", glow="#6dff5a", power=3)
material("Unlit", color="#2a3a28", rough=.3)
material("Lamp", like="glass")
a.done()
render("drill", of="SM_Drill", light="product", floor="#77736c", size=760, camera=[{"name": "a", "turn": -62, "tilt": 12}, {"name": "b", "turn": -20, "tilt": 18}, {"name": "c", "turn": 125, "tilt": 22}, {"name": "d", "on": [.02, -.045, AX], "near": .045, "turn": 48, "tilt": 22}])
