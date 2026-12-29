# A brass microscope of about 1890: horseshoe foot, joint to lean it, rack and pinion, three objectives.
a = Asset("SM_Microscope")
JOINT = (0, .057, .088)
LEAN = -20

def leaning(s):                                    # all above the joint, leaned to who looks through it
    return s.move(at=vec.mul(JOINT, -1)).move(rot=(LEAN, 0, 0)).move(at=JOINT)
def up(s, mat): a.add(leaning(s), mat)

def knurled(r, t, teeth=0):                        # a milled head, along z, its middle at 0
    n = teeth or int(r * 2 * pi / .0013)
    m = 2 * r / n
    g = solid.gear(n, m, t)
    dome = solid.lathe([(0, -t / 2 - .0012), (r * .80, -t / 2 - .0012), (r * .93, -t / 2), (r * .93, t / 2), (r * .80, t / 2 + .0012), (r * .3, t / 2 + .0020), (0, t / 2 + .0021)], seg=64)
    return g.add(dome)

# ---- the foot and the pillar
def shoe(ro, ri, front):
    o = [(ro * math.cos(t), ro * math.sin(t)) for t in [math.radians(180 * i / 40) for i in range(41)]]
    i_ = [(ri * math.cos(t), ri * math.sin(t)) for t in [math.radians(180 - 180 * i / 32) for i in range(33)]]
    toe = (ro - ri) / 2
    mid = (ro + ri) / 2
    l = [(-mid + toe * math.cos(t), -front + toe * math.sin(t)) for t in [math.radians(180 + 180 * i / 14) for i in range(15)]]
    r = [(mid + toe * math.cos(t), -front + toe * math.sin(t)) for t in [math.radians(180 + 180 * i / 14) for i in range(15)]]
    return o + l + i_ + r
a.add(solid.sheet(shoe(.074, .042, .058), [], .009, at=(0, 0, .0015), bev=.0022, seg=4)
      .join(solid.sheet(shoe(.0715, .0445, .058), [], .0045, at=(0, 0, .0100), bev=.0018, seg=4)), "Brass")
for x, y in ((-.058, -.056), (.058, -.056), (0, .066)):   # cork pads
    a.add(solid.cyl(.007, .002, at=(x, y, .001), seg=32), "Cork")
pillar = [(0, .013), (.0155, .013), (.0160, .0150), (.0150, .0172), (.0120, .0182), (.0098, .0205), (.0088, .026), (.0082, .036), (.0084, .046), (.0094, .0530), (.0118, .0545), (.0122, .0562), (.0118, .0580), (.0098, .0592), (.0100, .066), (0, .066)]
a.add(solid.lathe(pillar, at=(0, JOINT[1], 0), seg=96), "Brass")
cheek = [(-.0095, -.026), (.0095, -.026), (.0095, 0)] + [(.0095 * math.cos(math.radians(10 * i)), .0095 * math.sin(math.radians(10 * i))) for i in range(1, 18)] + [(-.0095, 0)]
for k in (-1, 1):
    a.add(solid.sheet(cheek, [], .0045, bev=.0007).move(at=(0, 0, -.00225)).move(rot=(90, 0, 90)).move(at=(k * .0098, JOINT[1], JOINT[2])), "Brass")
    a.add(knurled(.0085, .0045).move(rot=(0, k * 90, 0)).move(at=(k * .0150, JOINT[1], JOINT[2])), "Brass")
a.add(solid.cyl(.0035, .03, at=JOINT, rot=(0, 90, 0), seg=32), "Steel")

# ---- the limb
limb = path.spline([(0, .057, .082), (0, .0605, .100), (0, .0640, .125), (0, .0620, .155), (0, .0540, .182), (0, .0420, .200), (0, .0300, .212)], 40)
sec = rr(.0140, .0150, .0035, seg=5)
up(solid.sweep(sec, limb, scale=lambda t: 1.0 + .15 * math.cos(t * 2 * pi)), "Brass")
up(solid.cyl(.0092, .0145, at=JOINT, rot=(0, 90, 0), seg=64), "Brass")

# ---- the tube, its rack, the focusing heads
up(solid.box((.017, .015, .088), at=(0, .0265, .2150), bev=.0012, seg=3), "Brass")
up(solid.box((.0058, .0040, .098), at=(0, .0175, .2200)).grooves(every=.0016, axis="z", w=.0008, deep=.0009), "Steel")
up(solid.cyl(.0035, .058, at=(0, .0265, .2070), rot=(0, 90, 0), seg=32), "Steel")
for k in (-1, 1):
    up(knurled(.0145, .0065).move(rot=(0, k * 90, 0)).move(at=(k * .0280, .0265, .2070)), "Brass")
    up(solid.lathe([(0, 0), (.0075, 0), (.0070, .006), (.0052, .0085), (.0050, .013), (0, .013)], rot=(0, k * 90, 0), at=(k * .0085, .0265, .2070), seg=48), "Brass")
up(solid.lathe([(0, .0), (.0060, 0), (.0060, .004), (.0045, .006), (0, .006)], at=(0, .0565, .1870), seg=48), "Brass")
up(knurled(.0075, .0055).move(at=(0, .0565, .1965)), "Brass")

tube = [(0, .172), (.0165, .172), (.0172, .1730), (.0172, .1770), (.0165, .1780), (.0146, .1785), (.0146, .2760), (.0158, .2768), (.0163, .2785), (.0163, .2825), (.0158, .2842), (.0132, .2850), (0, .2850)]
body = solid.lathe(tube, seg=128)
word = solid.text("H. Marlow\nLondon", size=.0036, t=.0009, font="serif", mid=True).move(rot=(90, 0, 0)).move(at=(0, -.03, .2440))
up(body.remesh(.004).cut(word.wrap(body, offset=-.0004, way=(0, 1, 0))), "Brass")
draw = [(0, .283)]
for i in range(5):                                 # a ring every 4 mm, to read how far it is out
    draw += [(.0120, .2835 + .004 * i), (.0120, .2870 + .004 * i), (.0117, .2872 + .004 * i), (.0117, .2874 + .004 * i)]
draw = solid.lathe(draw + [(.0120, .3036), (.0120, .3050), (0, .3050)], seg=128)
up(draw, "Bright")
eye = [(0, .3045), (.0140, .3045), (.0146, .3055), (.0146, .3095), (.0138, .3105), (.0122, .3112), (.0122, .3165)]
up(solid.lathe(eye + [(0, .3165)], seg=128), "Brass")
cup = solid.lathe([(0, .3160), (.0128, .3160), (.0150, .3185), (.0155, .3215), (.0150, .3232), (.0120, .3236), (.0070, .3215), (.0055, .3200), (0, .3200)], seg=128)
up(cup, "Ebonite")
up(solid.lathe([(0, .3190), (.0056, .3190), (.0056, .3203), (.0030, .3211), (0, .3213)], seg=64), "Lens")

# ---- the nosepiece: three objectives on a cone round a leaning axis, one of them straight down
P = (0, 0, .1900)
ALPHA = 24
def lens(s, i):                                    # made along -z from the origin
    return s.move(rot=(ALPHA, 0, 0)).move(rot=(0, 0, 120 * i)).move(rot=(-ALPHA, 0, 0)).move(at=P)
cap = solid.lathe([(0, -.0120), (.0140, -.0125), (.0200, -.0200), (.0205, -.0240), (.0190, -.0262), (.0120, -.0290), (0, -.0300)], seg=128)
up(cap.move(rot=(-ALPHA, 0, 0)).move(at=P), "Brass")
up(solid.cyl(.0135, .0100, at=(0, 0, .1700), seg=96), "Brass")
for i, long in ((0, .0760), (1, .0640), (2, .0560)):
    top = -.0225
    e = -long
    o = [(0, top), (.0100, top), (.0100, top - .0060), (.0092, top - .0068), (.0084, top - .0072), (.0084, e + .0150), (.0078, e + .0135), (.0062, e + .0125), (.0060, e + .0050), (.0048, e + .0010), (.0040, e), (.0022, e), (.0020, e + .0006), (0, e + .0006)]
    up(lens(solid.lathe(o, seg=96), i), "Brass")
    up(lens(knurled(.0104, .0040, 48).move(at=(0, 0, top - .0032)), i), "Brass")
    up(lens(solid.lathe([(.0070, e + .0180), (.0086, e + .0180), (.0086, e + .0195), (.0070, e + .0195)], seg=96), i), "Ebonite")
    up(lens(solid.ball((.0021, .0021, .0007), at=(0, 0, e + .0006), seg=24), i), "Lens")

# ---- the stage, its clips, a slide
ST = .1080                                         # its top
stage = solid.box((.088, .078, .0050), at=(0, .002, ST - .0025), bev=.0012, seg=3).cut(solid.cyl(.0090, .02, at=(0, 0, ST), seg=64))
up(stage, "Japan")
up(solid.lathe([(.0091, ST - .0002), (.0118, ST - .0002), (.0118, ST + .0003), (.0091, ST + .0003)], seg=64), "Brass")
up(solid.box((.030, .024, .012), at=(0, .0480, ST - .0085), bev=.0015, seg=3), "Brass")
under = solid.lathe([(.0086, ST - .0050), (.0165, ST - .0050), (.0165, ST - .0080), (.0140, ST - .0090), (.0140, ST - .0180), (.0150, ST - .0185), (.0150, ST - .0215), (.0060, ST - .0215), (.0060, ST - .0200), (.0086, ST - .0190)], seg=96, inside=False)
up(under, "Brass")
up(solid.box((.0762, .0254, .0011), at=(0, -.0010, ST + .0009), bev=.0002), "Slide")
up(solid.box((.0180, .0180, .0002), at=(0, -.0010, ST + .0016), bev=.00005), "Slide")
up(solid.cyl(.0036, .0001, at=(.0004, -.0012, ST + .00151), seg=40), "Specimen")
up(solid.box((.0190, .0225, .0001), at=(-.0275, -.0010, ST + .0015), bev=.00002), "Label")
for k in (-1, 1):
    x = k * .0290
    clip = path.spline([(x, .0300, ST + .0030), (x, .0180, ST + .0050), (x - k * .002, .0060, ST + .0032), (x - k * .004, -.0040, ST + .0016), (x - k * .0055, -.0110, ST + .0030)], 24)
    up(solid.sweep(rr(.0060, .0007, .0003, seg=2), clip), "Steel")
    up(knurled(.0050, .0030).move(at=(x, .0300, ST + .0052)), "Brass")
    up(solid.cyl(.0025, .0060, at=(x, .0300, ST + .0020), seg=24), "Brass")

# ---- the mirror on its tail
up(solid.box((.0075, .0050, .0480), at=(0, .0380, ST - .0380), bev=.0008), "Brass")
M = (0, .0020, .0560)
up(solid.tube(path.round([(0, .0380, .0560), (0, .0300, .0480), (0, .0020, .0330)], .006), .0024, seg=20), "Brass")
fork = [(.0215 * math.cos(t), .0020, .0560 + .0225 * math.sin(t)) for t in [math.radians(180 + 180 * i / 28) for i in range(29)]]
up(solid.sweep(rr(.0050, .0022, .0006, seg=2), fork), "Brass")
def swing(s): return s.move(rot=(58, 0, 0)).move(at=M)
up(swing(solid.lathe([(0, -.0028), (.0170, -.0028), (.0188, -.0015), (.0190, .0018), (.0182, .0026), (.0172, .0026), (.0170, -.0004), (0, -.0018)], seg=96)), "Brass")
up(swing(solid.lathe([(0, .0002), (.0169, .0016), (.0169, .0004), (0, -.0008)], seg=96)), "Mirror")
for k in (-1, 1):
    up(knurled(.0036, .0030).move(rot=(0, k * 90, 0)).move(at=(k * .0238, .0020, .0560)), "Brass")
    up(solid.cyl(.0012, .006, at=(k * .0205, .0020, .0560), rot=(0, 90, 0), seg=16), "Brass")

n = tex.noise
old = tex.like("brass", color="#b98a3e", age=.45, wear=.45, dirt=.45)
a.used([leaning(solid.cyl(.001, .002, at=(k * .028, .0265, .207))).bounds()[0] for k in (-1, 1)], r=.018)
a.texture({"Brass": old, "Bright": tex.like("brass", color="#cfa452", age=.15, wear=.2, dirt=.15), "Steel": tex.like("steel", kind="polished", wear=.4, dirt=.4),
           "Japan": tex.like("paint", color="#15130f", under="brass", wear=.28, dirt=.3), "Ebonite": tex.like("plastic", color="#14110f", wear=.4, dirt=.2),
           "Cork": tex.like("cork"), "Label": tex.like("paper", color="#d9cba4", age=.6),
           "Specimen": tex.mat(tex.layer(color=tex.ramp(n("veins", .002, warp=.4), ["#a65a78", "#d9b3bd"]), rough=.4, metal=0)),
           "Mirror": tex.mat(tex.layer(color="#dfe5e6", rough=.04, metal=1, grain="none"), tex.layer(rough=.3, mask=n("spots", .003, seed=4).step(.8, .95) * .5))}, size=4096)
material("Slide", like="glass")
material("Lens", like="optic")
a.done()
render("microscope", of="SM_Microscope", light="product", floor="#6d675e", size=[640, 860], camera=[{"name": "a", "turn": 32, "tilt": 12}, {"name": "b", "turn": -75, "tilt": 6}, {"name": "c", "turn": 205, "tilt": 25}, {"name": "d", "on": [0, .01, .125], "near": .045, "turn": 25, "tilt": 18}])
