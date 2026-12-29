# A blacksmith's corner: hearth and hood, great bellows, anvil on its stump, slack tub, tools on the wall, bench with a leg vice.
n = tex.noise
IRON = tex.like("iron", wear=.45, dirt=.5, rust=.25)
DARK = tex.like("steel", kind="black", wear=.5, dirt=.5)
OAK = tex.like("wood", kind="oak", color="#6d4c30", wear=.5, dirt=.6, age=.6)
SOOT = tex.layer(color="#17120e", rough=.95, metal=0, mask=(tex.axis("z").step(.7, 1.5) * .7 + n("fbm", .3, rough=.65) - .35).step(.1, .7) * .85)
COAL = [tex.layer(color=tex.ramp(n("fbm", .03, rough=.7), ["#0c0b0b", "#26211e", "#4a433d"]), rough=.85, metal=0),
        tex.layer(glow=tex.ramp(n("fbm", .05, rough=.6, seed=5), ["#000000", "#8a1a02", "#ff5a12", "#ffc25a"]), mask=tex.ball((0, 0, .84), .30).invert().pow(.8))]

# ---- shell of the room
room.build("WallN", room.wall("medieval", "solid", length=5, height=3, of="stone"), at=(-2, 0, 0, 0))
room.build("WallW", room.wall("medieval", "window", length=4, height=3, of="stone"), at=(-2, -4, 0, 90))
room.build("Corner", room.corner("medieval", of="stone"), at=(-2, 0, 0, 0))
room.build("Ceiling", room.ceiling("medieval", size=(5, 4), of="beams"), at=(-2, -4, 3, 0))
room.build("Floor", room.floor("medieval", size=(5, 4), of="flagstone"), at=(-2, -4, 0, 0))
room.build("Window", room.window("medieval", "leaded"), at=(-2, -4, 0, 90))

# what is behind the joints, so that no day comes through them
bk = Asset("SM_Backing")
bk.box((5.6, .1, 3.3), at=(.4, .20, 1.45), mat="Mortar")
bk.box((.1, .45, 3.3), at=(-2.20, 0, 1.45), mat="Mortar")
bk.box((5.6, 4.6, .05), at=(.4, -1.9, -.17), mat="Mortar")
bk.box((.1, 4.3, .55), at=(-2.12, -2.0, .10), mat="Mortar")
bk.done()
material("Mortar", color="#4a4036", rough=.95, metal=0)
put("SM_Backing", at=(0, 0, 0))

# ---- hearth
HX, HW, HD, HH = -.95, 1.5, 1.0, .82
h = Asset("SM_Hearth")
base = solid.box((HW, HD, HH), at=(0, -HD / 2, HH / 2))
arch = solid.box((.62, .8, .34), at=(0, -HD, .17)).join(solid.cyl(.31, .8, at=(0, -HD, .34), rot=(90, 0, 0), seg=48))
pan = solid.cyl(.34, .3, at=(0, -HD * .52, HH + .05), r2=.42, seg=48)
base = base.cut(arch, pan)
h.add(base.weather("stone", age=.4, seed=2), "Brick")
# a kerb of dressed stone round the top
kerb = solid.box((HW + .1, HD + .06, .09), at=(0, -HD / 2 - .02, HH + .045)).cut(solid.cyl(.40, 1, at=(0, -HD * .52, HH), seg=48))
h.add(kerb.weather("stone", age=.6, seed=7), "Stone")
# hood: a skirt of riveted sheet on a flue
def ring(w, d, z, y):
    return flat(rr(w, d, .03, seg=4, cx=0, cy=y), z)
hood = solid.loft([ring(1.36, .96, 1.62, -.49), ring(1.36, .96, 1.74, -.49), ring(.46, .42, 2.42, -.23), ring(.46, .42, 3.0, -.23)])
hood = hood.cut(solid.loft([ring(1.35, .95, 1.60, -.49), ring(1.35, .95, 1.735, -.49), ring(.45, .41, 2.415, -.23), ring(.45, .41, 3.1, -.23)]))
h.add(hood, "HoodIron")
band = solid.box((1.39, .99, .05), at=(0, -.49, 1.66), bev=.004).cut(solid.box((1.355, .955, .2), at=(0, -.49, 1.66)))
h.add(band.join(band.move(at=(0, 0, .0))), "HoodIron")
h.add(band.rivets(every=.11, r=.009, side="front"), "HoodIron")
for s in (-1, 1):
    h.add(solid.tube([(s * .6, -.95, 1.68), (s * .6, -.02, 2.35)], .012, seg=16), "HoodIron")
h.texture({"Brick": tex.like("brick", wear=.4, dirt=.6, age=.6).add(SOOT), "Stone": tex.like("granite", wear=.5, dirt=.6).add(SOOT),
           "HoodIron": tex.like("iron", rust=.2, wear=.3, dirt=.5)}, size=2048)
h.done(collide="convex")
put("SM_Hearth", at=(HX, 0, 0))

# ---- the fire: a bed of coal, hot in its middle
c = Asset("SM_Coals")
bed = solid.ball((.40, .40, .10), at=(0, 0, .80), seg=48)
lump = [solid.box((.05, .045, .04), rot=(20 * i, 33 * i, 0)).weather("stone", age=.9, seed=i, scale=.05).fewer(tris=160) for i in range(3)]
c.add(bed, "Coal")
c.add(solid.scatter(lump, on=bed, n=420, scale=(.6, 1.3), seed=4, sink=.008, slope=(0, 60)), "Coal")
c.texture({"Coal": COAL}, size=1024)
c.done(collide="none")
put("SM_Coals", at=(HX, -HD * .52, 0))

# ---- anvil, its own origin under its feet
def anvil():
    def r2(w, d, z, cx=0):
        return flat(rr(w, d, .012, seg=4, cx=cx, cy=0), z)
    foot = solid.loft([r2(.27, .23, 0), r2(.27, .23, .035), r2(.20, .15, .065), r2(.155, .095, .11), r2(.155, .09, .15), r2(.25, .105, .19), r2(.33, .112, .205), r2(.33, .112, .285)])
    step = solid.box((.07, .096, .062), at=(.195, 0, .236), bev=.004)
    def hoop(x, r, zc):
        return [(x, r * math.cos(math.radians(t * 15)), zc + r * math.sin(math.radians(t * 15))) for t in range(24)]
    horn = solid.loft([hoop(.225 + .25 * t, .047 * math.sqrt(1 - t * t * .985), .2635 - .047 * math.sqrt(1 - t * t * .985)) for t in [0, .1, .2, .3, .4, .5, .6, .7, .8, .88, .95, .99, 1]])
    heel = solid.loft([[(x, y * w, z) for (y, z) in [(-1, z0), (1, z0), (1, .285), (-1, .285)]] for (x, w, z0) in [(-.15, .056, .20), (-.29, .05, .245)]])
    body = foot.join(step, horn, heel).cut(solid.box((.022, .022, .2), at=(-.235, 0, .27)), solid.cyl(.007, .2, at=(-.265, .025, .27), seg=16))
    return body.worn(.004, uneven=.6).dents(size=.03, deep=.0012, share=.3)
a = Asset("SM_Anvil")
a.add(anvil(), "Anvil")
a.texture({"Anvil": tex.like("steel", kind="black", wear=.75, dirt=.4, rust=.2).add(
    tex.layer(color="#a9a7a3", rough=.28, metal=1, mask=tex.axis("z").step(.279, .283) * tex.facing((0, 0, 1)).step(.8, .97) * (n("fbm", .05, rough=.7) + .45).clamp(0, 1)))}, size=2048)
a.used([(-.1, 0, .285), (.12, 0, .285)], r=.08)
a.done()
AX, AY, SH = .35, -1.75, .50
put("SM_Anvil", at=(AX, AY, SH), yaw=-20)

st = Asset("SM_Stump")
st.add(solid.cyl(.27, SH, at=(0, 0, SH / 2), r2=.25, seg=96).rough(.012, .25, seed=3).weather("wood", age=.7, grain="z"), "Oak")
for z in (.10, .40):
    st.add(solid.lathe([(.255, z - .02), (.281, z - .02), (.278, z + .02), (.252, z + .02)], seg=96), "Iron")
st.texture({"Oak": OAK, "Iron": IRON}, size=2048)
st.done()
put("SM_Stump", at=(AX, AY, 0))

# ---- hand tools
def hammer(kind):
    a = Asset("SM_Hammer" + kind)
    if kind == "Cross":
        head = solid.box((.05, .042, .042), bev=.004).join(solid.cyl(.021, .035, at=(.04, 0, 0), rot=(0, 90, 0), seg=32),
            solid.loft([[(x, -y, -z), (x, y, -z), (x, y, z), (x, -y, z)] for (x, y, z) in [(-.02, .02, .02), (-.07, .02, .004)]]))
    elif kind == "Ball":
        head = solid.cyl(.019, .05, rot=(0, 90, 0), seg=32).join(solid.cyl(.022, .02, at=(.03, 0, 0), rot=(0, 90, 0), seg=32), solid.ball(.018, at=(-.036, 0, 0)))
    else:
        head = solid.box((.15, .062, .062), bev=.012, seg=3)
    a.add(head.worn(.002).move(at=(0, 0, .0)), "Steel")
    L = .75 if kind == "Sledge" else .34
    a.add(solid.sweep("round", path.spline([(0, 0, .03), (0, 0, -.05), (0, 0, -L * .6), (0, 0, -L)], 24), size=(.026, .034), scale=lambda t: 1 - .25 * math.sin(math.pi * min(1, t * 1.4)) + .1 * t), "Ash")
    a.texture({"Steel": DARK, "Ash": tex.like("ash", wear=.6, dirt=.5)}, size=1024)
    a.used((0, 0, -L * .8), r=.09)
    a.done()
[hammer(k) for k in ("Cross", "Ball", "Sledge")]

TONG = tex.like("steel", kind="brushed", wear=.5, dirt=.6, rust=.3)
def tongs(name, open, jaw):
    a = Asset("SM_Tongs" + name)
    for s in (-1, 1):
        p = path.spline([(s * -.05 * open, s * .004, -.50), (s * -.045 * open, s * .004, -.25), (s * -.018, s * .004, -.05), (0, s * .004, 0), (s * .022, s * .004, .035), (s * .016 * jaw, s * .002, .08), (s * .006 * jaw, 0, .12)], 40)
        a.add(solid.sweep("round", p, size=(.013, .010), seg=24, scale=lambda t: .75 + .55 * t), "Iron")
    a.add(solid.cyl(.011, .02, rot=(90, 0, 0), seg=24).bevel(.003), "Iron")
    a.texture({"Iron": TONG}, size=1024)
    a.done()
tongs("Flat", .7, 1); tongs("Wide", 1.0, 2.2)

rk = Asset("SM_ToolRack")
rk.add(solid.box((1.5, .03, .12), at=(0, -.02, 0), bev=.003).weather("wood", grain="x", age=.5), "Oak")
bar = solid.tube([(-.68, -.10, .0), (.68, -.10, .0)], .008, seg=20)
rk.add(bar, "Iron")
for x in (-.68, 0, .68):
    rk.add(solid.tube(path.round([(x, -.03, .0), (x, -.10, .0)], .01), .009, seg=16), "Iron")
rk.texture({"Oak": OAK, "Iron": IRON}, size=1024)
rk.done()
RX, RZ = 1.05, 1.72
put("SM_ToolRack", at=(RX, .002, RZ))
put("SM_TongsFlat", at=(RX - .55, -.10, RZ - .045), rot=(0, 3, 0))
put("SM_TongsWide", at=(RX - .33, -.10, RZ - .045), rot=(0, -4, 0))
put("SM_HammerBall", at=(RX + .10, -.10, RZ + .03), rot=(0, 2, 90))
put("SM_HammerSledge", at=(RX + .36, -.10, RZ + .04), rot=(0, 0, 90))

# ---- work in hand: a bar, its end at a yellow heat, and the hammer beside it
b = Asset("SM_HotBar")
b.add(solid.box((.62, .022, .012), bev=.002), "Bar")
b.texture({"Bar": tex.like("steel", kind="black", dirt=.3).add(tex.layer(glow=tex.ramp(tex.axis("x").step(-.05, .31), ["#000000", "#6a0f00", "#ff4a0a", "#ffb640"]), mask=tex.axis("x").step(0, .2)))}, size=1024)
b.done()
put("SM_HotBar", at=(AX + .12, AY - .13, SH + .2915), yaw=70)
put("SM_HammerCross", at=(AX - .12, AY + .0, SH + .285 + .021), rot=(90, 0, 40))

# ---- slack tub, half a barrel of water
t = Asset("SM_SlackTub")
t.add(solid.lathe([(0, .02), (.25, .02), (.25, 0), (.27, 0), (.31, .30), (.315, .52), (.29, .52), (.285, .30), (.25, .05), (0, .05)], seg=96), "Oak")
for (z, r) in ((.10, .286), (.42, .3155)):
    t.add(solid.lathe([(r - .004, z - .018), (r + .004, z - .018), (r + .006, z + .018), (r, z + .018)], seg=96), "Iron")
t.add(solid.cyl(.287, .004, at=(0, 0, .47), seg=96), "Water")
t.texture({"Oak": OAK, "Iron": IRON}, size=2048)
t.done()
material("Water", like="water")
put("SM_SlackTub", at=(.10, -.75, 0))

# ---- bench with a leg vice
bn = Asset("SM_Bench")
BW, BD, BH = 1.45, .58, .82
for i in range(3):
    bn.add(solid.box((BW, BD / 3 - .003, .07), at=(0, -BD / 2 + BD / 3 * (i + .5), BH - .035), bev=.004).weather("wood", grain="x", age=.8, seed=20 + i), "Oak")
for x in (-1, 1):
    for y in (-1, 1):
        bn.add(solid.box((.10, .10, BH - .07), at=(x * (BW / 2 - .12), y * (BD / 2 - .07), (BH - .07) / 2), bev=.005).weather("wood", grain="z", age=.6, seed=30 + 2 * x + y), "Oak")
    bn.add(solid.box((.06, BD - .22, .09), at=(x * (BW / 2 - .12), 0, .20), bev=.004), "Oak")
bn.add(solid.box((BW - .30, BD - .16, .03), at=(0, 0, .26), bev=.003).weather("wood", grain="x", age=.6, seed=41), "Oak")
# the vice: two jaws, a long leg to the floor, screw, handle
vx = -.42
fr = -BD / 2
back = solid.box((.05, .03, .30), at=(vx, fr - .015, BH - .06), bev=.004).join(solid.box((.12, .05, .05), at=(vx, fr - .02, BH + .10), bev=.006))
front = solid.box((.045, .035, .52), at=(vx, fr - .105, BH - .17), bev=.004).join(solid.box((.12, .05, .05), at=(vx, fr - .085, BH + .10), bev=.006))
leg = solid.cyl(.02, BH - .16, at=(vx, fr - .02, (BH - .16) / 2), seg=32)
screw = solid.cyl(.017, .20, at=(vx, fr - .12, BH - .03), rot=(90, 0, 0), seg=32).join(solid.ball(.032, at=(vx, fr - .215, BH - .03)))
bn.add(back.worn(.002), "Iron"); bn.add(front.worn(.002), "Iron"); bn.add(leg, "Iron"); bn.add(screw, "Iron")
bn.add(solid.tube([(vx - .13, fr - .215, BH - .06), (vx + .13, fr - .215, BH - .00)], .008, seg=20).join(solid.ball(.014, at=(vx - .13, fr - .215, BH - .06)), solid.ball(.014, at=(vx + .13, fr - .215, BH))), "Iron")
bn.add(solid.box((.05, .10, .02), at=(vx, fr - .06, BH - .38), bev=.003), "Iron")
bn.texture({"Oak": OAK, "Iron": DARK}, size=2048)
bn.used([(-.4, -.1, BH), (.4, -.1, BH)], r=.2)
bn.done()
BX, BY = 1.22, -.36
put("SM_Bench", at=(BX, BY, .004))

# ---- horseshoes, two on the wall, three on the bench
hs = Asset("SM_Horseshoe")
shoe = path.spline([(-.036, -.062, 0), (-.052, -.02, 0), (-.050, .028, 0), (-.026, .062, 0), (0, .070, 0), (.026, .062, 0), (.050, .028, 0), (.052, -.02, 0), (.036, -.062, 0)], 48)
body = solid.sweep("square", shoe, size=(.024, .009))
for (x, y) in ((-.051, -.015), (-.052, .012), (-.044, .040), (.051, -.015), (.052, .012), (.044, .040)):
    body = body.cut(solid.box((.005, .008, .05), at=(x, y, 0)))
hs.add(body.worn(.001), "Iron")
hs.texture({"Iron": tex.like("iron", rust=.3, wear=.5, dirt=.4)}, size=512)
hs.done()
for (x, z, r) in ((1.60, 1.50, 4), (1.75, 1.46, -7), (1.67, 1.31, 2)):
    put("SM_Horseshoe", at=(x, -.012, z), rot=(90, r, 0))
for i in range(3):
    put("SM_Horseshoe", at=(BX + .10 + .02 * i, BY + .03 - .01 * i, .004 + BH + .0045 + .0092 * i), yaw=35 * i)

# chisels, punches and a file laid out on the bench
ch = Asset("SM_Chisels")
for i in range(5):
    x = i * .05
    l = .17 + .02 * (i % 3)
    ch.add(solid.loft([flat(rr(.016, .016, .004, seg=3), 0), flat(rr(.016, .016, .004, seg=3), l * .7), flat(rr(.018, .003, .001, seg=3), l)]).move(at=(x, 0, .008), rot=(-90, 0, 6 * (i % 2) - 3)), "Steel")
ch.texture({"Steel": DARK}, size=512)
ch.done()
put("SM_Chisels", at=(BX + .34, BY - .12, .004 + BH))

# ---- great bellows: three boards and pleated leather, on a trestle, its pipe into the hearth
bw = Asset("SM_Bellows")
L = 1.25
def tear(k, d0=0):
    out = []
    for i in range(48):
        t = 2 * math.pi * i / 48
        d = .5 - .5 * math.cos(t)
        wide = .50 * math.pow(d, .85) * math.sqrt(max(0, 1 - d * d * d * d)) + .05 * (1 - d)
        out.append((math.copysign(1, math.sin(t)) * wide * k * (1 if abs(math.sin(t)) > .02 else 0), d * L * (1 + (k - 1) * .5)))
    return out
def lift(t, d):
    return .62 + .02 * (1 - d / L) + (t - .4) * .52 * (d / L)
def board(t, th):
    o = tear(1.04)
    return solid.loft([[(x, -d, lift(t, d) - th / 2) for (x, d) in o], [(x, -d, lift(t, d) + th / 2) for (x, d) in o]])
for t in (0, .45, 1):
    bw.add(board(t, .028), "Oak")
def skin(t0, t1, folds):
    loops = []
    for i in range(folds * 4 + 1):
        t = t0 + (t1 - t0) * i / (folds * 4)
        k = 1.0 - .13 * (.5 - .5 * math.cos(2 * math.pi * i / 4))
        loops.append([(x, -d, lift(t, d)) for (x, d) in tear(k)])
    return solid.loft(loops)
bw.add(skin(0, .448, 2), "Leather"); bw.add(skin(.452, 1, 3), "Leather")
bw.add(solid.box((.13, .22, .12), at=(0, .02, .625), bev=.01), "Oak")
bw.add(solid.tube([(0, .10, .625), (0, .34, .66)], lambda t: .035 - .012 * t, seg=32), "Iron")
for x in (-.36, .36):
    bw.add(solid.box((.07, .07, 1.25), at=(x + (.10 if x > 0 else -.10), -.62, .625), bev=.004).weather("wood", grain="z", age=.6), "Oak")
bw.add(solid.box((1.06, .07, .08), at=(0, -.62, .40), bev=.004).weather("wood", grain="x", age=.6), "Oak")
bw.add(solid.box((1.06, .07, .08), at=(0, -.62, 1.21), bev=.004).weather("wood", grain="x", age=.6), "Oak")
bw.add(solid.rope([(0, -.62, 1.17), (0, -.62, .82)], r=.009), "Rope")
bw.add(forge.handle("ring", wide=.05).move(at=(0, -1.23, .62)))
bw.texture({"Oak": OAK, "Leather": tex.like("leather", color="#7a5232", wear=.35, dirt=.35, age=.3), "Iron": IRON, "Rope": tex.like("rope")}, size=2048)
bw.done(collide="convex")
put("SM_Bellows", at=(-1.44, -1.32, 0))

# ---- a pail of coal, and split wood under the hearth
pl = Asset("SM_CoalPail")
pl.add(solid.lathe([(0, .0), (.11, 0), (.15, .26), (.155, .265), (.146, .265), (.105, .012), (0, .012)], seg=64), "Iron")
heap = solid.ball((.135, .135, .05), at=(0, 0, .225), seg=32)
pl.add(heap, "Coal")
pl.add(solid.scatter(lump, on=heap, n=90, scale=(.5, 1), seed=9, sink=.006, slope=(0, 70)), "Coal")
pl.add(forge.wire(path.spline([(-.15, 0, .25), (-.12, -.07, .33), (0, -.12, .37), (.12, -.07, .33), (.15, 0, .25)], 32), on=pl, r=.004))
pl.texture({"Iron": IRON, "Coal": COAL[0]}, size=1024)
pl.done()
put("SM_CoalPail", at=(-1.02, -1.30, .004))
wd = Asset("SM_SplitWood")
R = Rng("logs")
for (x, z) in ((-.17, .05), (-.05, .05), (.07, .05), (.18, .05), (-.11, .14), (.01, .14), (.12, .14), (-.04, .23)):
    wd.add(solid.cyl(.052, .62 + R.uniform(-.05, .05), at=(x, R.uniform(-.03, .03), z), rot=(90, R.uniform(0, 90), 0), seg=20).rough(.008, .1, seed=int(100 * x + 50)), "Bark")
wd.texture({"Bark": tex.like("bark")}, size=1024)
wd.done(collide="none")
put("SM_SplitWood", at=(HX, -.72, .012))
room.build("Chains", room.things("medieval", "chains"), at=(2.25, 0, 2.2, 0))

render("smithy", light="none", lights=[{"area": (-2.6, -1.9, 2.1), "to": (.2, -1.6, .3), "size": [.9, 1.1], "power": 420, "color": "#c3d8ee"},
       {"ball": (HX, -.55, 1.02), "r": .10, "power": 75, "color": "#ff7a2a"}, {"area": (2.6, -3.8, 2.5), "to": (.4, -.4, 1), "size": 2, "power": 110, "color": "#ffdcb8"}],
       effects=[{"kind": "flame", "like": "campfire", "at": (HX, -.52, .90), "size": .24, "wide": .5, "coals": 0, "light": .3}],
       motes={"kind": "embers", "many": .4}, haze=.10, exposure=1.2, camera={"from": (2.25, -3.95, 1.62), "to": (-.18, -.7, 1.02), "lens": 30}, size=[1600, 1200], background="#9fb4c4")
