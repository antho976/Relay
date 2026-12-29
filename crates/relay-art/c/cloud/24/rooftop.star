# A flat roof in a town: tar paper and gravel, parapet with coping, stair hut with a door, water tank on legs, ducts, pipes, fans, aerials.
n = tex.noise
BRICK = tex.like("brick", color="#7e4a38", wear=.35, dirt=.6, age=.6)
GALV = tex.like("steel", color="#9a9d9c", wear=.3, dirt=.55, age=.5, rust=.15)
PIPE = tex.like("paint", under="steel", color="#8b9296", wear=.35, dirt=.6, rust=.4)
RUST = tex.like("iron", rust=.55, wear=.3, dirt=.5)
CONC = tex.like("concrete", wear=.4, dirt=.6, age=.6, damp=.15)
W, D = 12.0, 9.0                                  # inside the parapet; x -W/2..W/2, y -D..0

# ---- the deck: felt in lapped strips, puddles
dk = Asset("SM_RoofDeck")
for i in range(9):
    y = -D + i * 1.0 + .5
    dk.add(solid.box((W, 1.06, .012), at=(0, y, -.004 + .0008 * (i % 2)), rot=(.5, 0, 0), bev=.002).remesh(.12).rough(.006, .8, seed=i), "Felt")
dk.box((W + .6, D + .6, .30), at=(0, -D / 2, -.17), mat="Concrete")
wet = n("fbm", 3.2, rough=.5, seed=8).step(.61, .67)
dk.texture({"Felt": tex.like("asphalt", color="#4b4a48", wear=.3, dirt=.4, age=.6).add(
              tex.layer(color="#6d6a63", rough=.95, mask=n("fbm", 1.6, rough=.65, seed=3).step(.48, .7) * .5),
              tex.layer(color=tex.ramp(n("fbm", 2, seed=8), ["#1a1b1c", "#242628"]), rough=.05, metal=0, mask=wet, level=.02, grain="none")), "Concrete": CONC}, size=2048)
dk.done(collide="boxes", tris=60000)
dk.hull((1, 1, 1)) if False else None
put("SM_RoofDeck", at=(0, 0, 0))

# ---- parapet: brick with a coping of cast stones, a scupper
pa = Asset("SM_Parapet")
H = .85
for (sx, sy, x, y) in ((W + .7, .34, 0, .17), (.34, D, -W / 2 - .17, -D / 2), (.34, D, W / 2 + .17, -D / 2)):
    pa.add(solid.box((sx, sy, H), at=(x, y, H / 2)), "Brick")
def coping(l, k):
    return solid.box((l - .008, .44, .09), bev=.008).weather("stone", age=.55, seed=k)
for i in range(12):
    l = (W + .8) / 12
    pa.add(coping(l, i).move(at=(-(W + .8) / 2 + l * (i + .5), .17, H + .045)), "Stone")
for i in range(9):
    for s in (-1, 1):
        pa.add(coping(1.0, 20 + i + (s + 1) * 6).move(rot=(0, 0, 90)).move(at=(s * (W / 2 + .17), -D + i + .45, H + .045)), "Stone")
pa.add(solid.box((W, .05, .22), at=(0, -.02, .10), rot=(12, 0, 0), bev=.01), "Flash")
pa.add(solid.box((.05, D, .22), at=(-W / 2 + .02, -D / 2, .10), rot=(0, 12, 0), bev=.01), "Flash")
pa.texture({"Brick": BRICK, "Stone": CONC, "Flash": tex.like("slate", color="#3a3a3a", dirt=.5)}, size=2048)
pa.done(collide="mesh", tris=60000)
put("SM_Parapet", at=(0, 0, 0))

# ---- stair hut: brick box, tin roof, steel door with a lamp over it
ht = Asset("SM_StairHut")
hw, hd, hh = 2.6, 2.4, 2.45
hut = solid.box((hw, hd, hh), at=(0, 0, hh / 2)).cut(solid.box((.98, .24, 2.08), at=(.25, -hd / 2, 1.04 + .10)))
ht.add(hut, "Brick")
ht.add(solid.box((hw + .30, hd + .34, .05), at=(0, -.02, hh + .10), rot=(4, 0, 0), bev=.006), "Tin")
for i in range(6):
    ht.add(solid.box((.03, hd + .34, .035), at=(-hw / 2 + .06 + i * .5, -.02, hh + .135), rot=(4, 0, 0), bev=.004), "Tin")
ht.add(solid.box((hw + .1, hd + .1, .10), at=(0, 0, hh + .02), bev=.004), "Tin")
ht.add(solid.box((1.10, .30, .10), at=(.25, -hd / 2 - .06, .05), bev=.008).weather("stone", age=.5), "Stone")
ht.add(solid.box((1.14, .14, .16), at=(.25, -hd / 2, 2.26), bev=.004).weather("stone", age=.4), "Stone")
door = solid.box((.90, .045, 1.98), at=(.25, -hd / 2 + .055, 1.10), bev=.003)
for z in (.62, 1.55):
    door = door.cut(solid.box((.66, .02, .62 if z > 1 else .66), at=(.25, -hd / 2 + .030, z)))
ht.add(door, "Door")
for (x, w, z, h) in ((-.215, .05, 1.10, 2.02), (.715, .05, 1.10, 2.02), (.25, .98, 2.115, .05)):
    ht.add(solid.box((w, .11, h), at=(x, -hd / 2 + .06, z), bev=.003), "Door")
ht.add(forge.handle("bar", wide=.16).move(rot=(0, 90, 0)).move(at=(-.10, -hd / 2 + .032, 1.12)))
for z in (.45, 1.10, 1.75):
    ht.add(solid.cyl(.011, .11, at=(.685, -hd / 2 + .026, z), seg=24), "Iron")
ht.add(solid.lathe([(0, 0), (.05, 0), (.05, .02), (.13, .10), (.135, .11), (.125, .105), (.04, .03), (0, .03)], seg=64).move(rot=(180, 0, 0)).move(at=(.25, -hd / 2 - .20, 2.62)), "Lampshade")
ht.add(solid.tube(path.round([(.25, -hd / 2 + .02, 2.52), (.25, -hd / 2 - .06, 2.68), (.25, -hd / 2 - .20, 2.68), (.25, -hd / 2 - .20, 2.61)], .05), .010, seg=20), "Iron")
ht.add(solid.ball(.033, at=(.25, -hd / 2 - .20, 2.545), seg=32), "Bulb")
material("Bulb", like="lamp", color="#ffd9a0", power=12)
ht.texture({"Brick": BRICK, "Tin": tex.like("steel", color="#8f9492", rust=.35, dirt=.6, age=.6), "Stone": CONC,
            "Door": tex.like("paint", under="steel", color="#3f6a5e", wear=.45, dirt=.5, rust=.5), "Iron": RUST, "Lampshade": tex.like("paint", under="steel", color="#2c4a3f", wear=.4)}, size=2048)
ht.done(collide="convex")
put("SM_StairHut", at=(-3.6, -1.75, 0), yaw=0)

# ---- the water tank: staves and hoops on a steel stand, a cone for a lid, ladder, riser
tk = Asset("SM_WaterTank")
R, Z, TH = 1.15, 2.05, 2.1
staves = 40
stave = [solid.box((.035, 2 * math.pi * R / staves - .004, TH), at=(R, 0, Z + TH / 2), bev=.006).weather("wood", grain="z", age=.7, seed=i).fewer(tris=1200) for i in range(4)]
for i in range(staves):
    tk.add(stave[i * 7 % 4].move(rot=(0, 0, 360 / staves * i)), "Staves")
tk.add(solid.cyl(R - .02, .06, at=(0, 0, Z + .10), seg=96), "Staves")
for k in range(9):
    z = Z + .10 + TH * .88 * math.pow(k / 8, 1.25)
    tk.add(solid.tube(path.circle(R + .028), .0085, seg=12, closed=True).move(at=(0, 0, z)), "Iron")
    tk.add(solid.box((.05, .10, .035), at=(R + .035, 0, z), bev=.004).move(rot=(0, 0, 40 * k)), "Iron")
cone = solid.lathe([(0, Z + TH + .66), (.05, Z + TH + .64), (R + .12, Z + TH + .02), (R + .12, Z + TH - .01), (R, Z + TH - .01), (0, Z + TH + .5)], seg=96)
tk.add(cone, "Tin")
tk.add(solid.lathe([(0, Z + TH + .62), (.10, Z + TH + .60), (.10, Z + TH + .72), (.16, Z + TH + .73), (0, Z + TH + .84)], seg=48), "Tin")
for i in range(9):
    tk.add(solid.box((.09, 2 * R + .1 if abs(i - 4) < 2 else 1.8 - .25 * (abs(i - 4) - 2), .12), at=(-1.0 + .25 * i, 0, Z + .0), bev=.006).weather("wood", grain="y", age=.7, seed=60 + i), "Beam")
s = .82
for y in (-s, s):
    tk.add(solid.sweep("i_beam", [(-1.15, y, Z - .14), (1.15, y, Z - .14)], size=(.10, .16)), "Steel")
for x in (-s, s):
    for y in (-s, s):
        tk.add(solid.sweep("i_beam", [(x, y, .02), (x, y, Z - .22)], size=(.12, .12)), "Steel")
        tk.add(solid.box((.30, .30, .02), at=(x, y, .012), bev=.003), "Steel")
        for (u, v) in ((-.11, -.11), (.11, .11), (-.11, .11), (.11, -.11)):
            tk.add(solid.bolt(.012, .03).move(at=(x + u, y + v, .035)), "Steel")
for (p, q) in (((-s, -s), (s, -s)), ((-s, s), (s, s)), ((-s, -s), (-s, s)), ((s, -s), (s, s))):
    tk.add(solid.tube([(p[0], p[1], .25), (q[0], q[1], Z - .35)], .013, seg=16), "Steel")
    tk.add(solid.tube([(p[0], p[1], Z - .35), (q[0], q[1], .25)], .013, seg=16), "Steel")
tk.add(solid.tube(path.round([(0, 0, Z + .1), (0, 0, .28), (0, -1.6, .28), (0, -1.6, -.02)], .12), .055, seg=48), "Pipe")
for z in (.95, 1.75):
    tk.add(solid.cyl(.085, .05, at=(0, 0, z), seg=48).bevel(.004), "Pipe")
for x in (-.19, .19):
    tk.add(solid.tube([(x, -R - .16, .05), (x, -R - .16, Z + TH - .05)], .016, seg=20), "Steel")
    for z in (Z + .5, Z + 1.6):
        tk.add(solid.tube([(x, -R - .16, z), (x * .98, -R + .0, z)], .010, seg=16), "Steel")
for i in range(13):
    tk.add(solid.tube([(-.19, -R - .16, .30 + .30 * i), (.19, -R - .16, .30 + .30 * i)], .011, seg=16), "Steel")
tk.texture({"Staves": tex.like("wood", kind="weathered", color="#6f5a45", dirt=.6, age=.8, boards=0), "Beam": tex.like("wood", kind="weathered", dirt=.7), "Iron": RUST, "Tin": tex.like("steel", color="#7e8583", rust=.5, dirt=.6),
            "Steel": tex.like("paint", under="iron", color="#4d5a5c", wear=.45, rust=.6, dirt=.5), "Pipe": PIPE}, size=2048)
tk.done(collide="convex")
put("SM_WaterTank", at=(3.3, -2.3, .012))

# ---- air plant: a cooler with a fan behind a grille, duct with flanges and a bend, on sleepers
ac = Asset("SM_Cooler")
ac.add(solid.box((1.5, .78, 1.05), at=(0, 0, .66), bev=.015, seg=3).cut(solid.cyl(.36, .3, at=(-.32, -.39, .70), rot=(90, 0, 0), seg=96), solid.box((.52, .1, .76), at=(.42, -.40, .68))), "Shell")
ac.add(solid.box((1.54, .82, .04), at=(0, 0, 1.20), bev=.01, seg=3), "Shell")
for k in range(5):
    b = solid.surface(lambda u, v: ((.05 + .28 * u) * math.cos(.9 * v - .2 * u), (.05 + .28 * u) * math.sin(.9 * v - .2 * u), .05 * v), nu=12, nv=10).thicken(.004)
    ac.add(b.move(rot=(0, 0, 72 * k)).move(rot=(90, 0, 0)).move(at=(-.32, -.27, .70)), "Blade")
ac.add(solid.cyl(.06, .10, at=(-.32, -.27, .70), rot=(90, 0, 0), seg=48).bevel(.006), "Blade")
for r in (.06, .12, .18, .24, .30, .365):
    ac.add(solid.tube(path.circle(r), .0035, seg=10, closed=True).move(rot=(90, 0, 0)).move(at=(-.32, -.400, .70)), "Wire")
for i in range(4):
    a = math.radians(45 * i)
    ac.add(solid.tube([(-.32 - .37 * math.cos(a), -.397, .70 - .37 * math.sin(a)), (-.32 + .37 * math.cos(a), -.397, .70 + .37 * math.sin(a))], .004, seg=10), "Wire")
for i in range(15):
    ac.add(solid.box((.52, .05, .004), at=(.42, -.375, .33 + .05 * i), rot=(-35, 0, 0)), "Shell")
for x in (-.55, .55):
    ac.add(solid.box((.12, .95, .12), at=(x, 0, .06), bev=.006).weather("wood", grain="y", age=.6), "Beam")
ac.add(forge.nameplate("NORDAIR\nMODEL 40 B", wide=.14).move(at=(.42, -.391, 1.12)))
ac.texture({"Shell": tex.like("paint", under="steel", color="#b9b7a8", wear=.35, dirt=.6, rust=.5, age=.6), "Blade": GALV, "Wire": GALV, "Beam": tex.like("wood", kind="weathered", dirt=.6), "Brass": tex.like("brass"), "Ink": tex.like("paint", color="#1a1a1a")}, size=2048)
ac.done(collide="box")
put("SM_Cooler", at=(.30, -1.10, .012), yaw=6)

du = Asset("SM_Duct")
def frame(x, y, z, axis):
    s = (.05, .62, .50) if axis == "x" else (.62, .50, .05)
    return solid.box(s, at=(x, y, z), bev=.004)
du.add(solid.box((3.2, .56, .44), at=(0, 0, .52), bev=.004), "Tin")
for i in range(5):
    du.add(frame(-1.5 + .75 * i, 0, .52, "x"), "Tin")
for i in range(4):                                # creases that stiffen the sheets
    for s in (-1, 1):
        x = -1.125 + .75 * i
        du.add(solid.tube([(x - .33, -.281, .52 - s * .18), (x + .33, -.281, .52 + s * .18)], .004, seg=8), "Tin")
        du.add(solid.tube([(x - .33, -s * .23, .741), (x + .33, s * .23, .741)], .004, seg=8), "Tin")
el = solid.box((.56, .56, .44), at=(1.88, 0, .52), bev=.004).join(solid.box((.56, .56, .9), at=(1.88, 0, .75), bev=.004))
du.add(el, "Tin")
du.add(solid.box((.72, .72, .05), at=(1.88, 0, 1.22), bev=.004), "Tin")
du.add(solid.loft([flat(rect(1.53, -.35, 2.23, .35), 1.33), flat(rect(1.53, -.35, 2.23, .35), 1.36), flat(rect(1.80, -.08, 1.96, .08), 1.52)]), "Tin")
for (x, y) in ((1.60, -.28), (2.16, -.28), (1.60, .28), (2.16, .28)):
    du.add(solid.box((.03, .03, .16), at=(x, y, 1.28)), "Tin")
for x in (-1.1, .3, 1.6):
    du.add(solid.box((.09, .74, .09), at=(x, 0, .245), bev=.004), "Steel")
    for y in (-.30, .30):
        du.add(solid.box((.05, .05, .25), at=(x, y, .10), bev=.003), "Steel")
        du.add(solid.box((.16, .16, .03), at=(x, y, .0), bev=.003), "Steel")
du.texture({"Tin": GALV, "Steel": RUST}, size=2048)
du.done(collide="convex")
put("SM_Duct", at=(-1.0, -3.05, .02), yaw=0)

# ---- pipes along the parapet, a valve, two flues with cowls, a cable, an aerial
pp = Asset("SM_Pipes")
def flange(at, rot, r):
    f = solid.cyl(r * 1.65, .022, seg=48).bevel(.002)
    f = f.add(solid.bolt(.007, .03).move(at=(r * 1.36, 0, .012)).around(6))
    return f.move(rot=rot).move(at=at)
for (y, z, r, m) in ((-.28, .34, .055, "PipeA"), (-.46, .30, .038, "PipeB"), (-.60, .285, .022, "PipeA")):
    pp.add(solid.tube(path.round([(-2.05, y, -.02), (-2.05, y, z), (1.9, y, z), (1.9, y - .0, z), (5.2, y, z), (5.2, y, -.02)], r * 2.4), r, seg=32), m)
    for x in (-1.2, .9, 3.0, 4.6):
        if r > .03:
            pp.add(flange((x, y, z), (0, 90, 0), r), m)
for x in (-1.6, .2, 2.0, 3.8):
    pp.add(solid.box((.10, .62, .16), at=(x, -.44, .085), bev=.006).weather("stone", age=.5), "Block")
    pp.add(solid.box((.05, .56, .10), at=(x, -.44, .20), bev=.004), "Rust")
pp.add(solid.cyl(.055, .14, at=(1.45, -.46, .30), rot=(0, 90, 0), seg=48).join(solid.cyl(.035, .15, at=(1.45, -.46, .38), seg=48)).bevel(.004), "PipeB")
pp.add(solid.cyl(.008, .10, at=(1.45, -.46, .49), seg=20), "Rust")
wheel = solid.tube(path.circle(.085), .009, seg=16, closed=True)
for i in range(3):
    wheel = wheel.join(solid.tube([(-.085, 0, 0), (.085, 0, 0)], .006, seg=12).move(rot=(0, 0, 60 * i)))
pp.add(wheel.move(at=(1.45, -.46, .54)), "Red")
pp.texture({"PipeA": PIPE, "PipeB": tex.like("copper", rust=.45, dirt=.5), "Rust": RUST, "Block": CONC, "Red": tex.like("paint", under="iron", color="#a5281d", wear=.5)}, size=2048)
pp.done(collide="none")
put("SM_Pipes", at=(0, 0, .015))

fl = Asset("SM_Flue")
fl.add(solid.lathe([(0, 0), (.24, 0), (.20, .10), (.135, .14), (.13, .16), (.13, 1.25), (0, 1.25)], seg=96), "Tin")
for z in (.5, .9):
    fl.add(solid.lathe([(.128, z), (.138, z), (.138, z + .03), (.128, z + .03)], seg=96), "Tin")
for i in range(4):
    a = math.radians(90 * i + 45)
    fl.add(solid.box((.02, .004, .22), at=(.125 * math.cos(a), .125 * math.sin(a), 1.33), rot=(0, 0, 90 * i + 135)), "Tin")
fl.add(solid.lathe([(0, 1.58), (.23, 1.42), (.232, 1.41), (0, 1.55)], seg=96), "Tin")
fl.texture({"Tin": GALV}, size=1024)
fl.done()
put("SM_Flue", at=(-1.75, -1.35, .01)); put("SM_Flue", at=(-1.20, -.95, .01), yaw=50)

ae = Asset("SM_Aerial")
ae.add(solid.tube([(0, 0, 0), (0, 0, 2.7)], .02, seg=24), "Tin")
ae.add(solid.tube([(-.75, 0, 2.45), (.75, 0, 2.45)], .011, seg=16), "Tin")
for i in range(9):
    l = .16 + .035 * i
    ae.add(solid.tube([(-.7 + .175 * i, -l, 2.462), (-.7 + .175 * i, l, 2.462)], .005, seg=12), "Tin")
ae.add(solid.box((.14, .14, .02), at=(0, 0, .01), bev=.003), "Tin")
for i in range(3):
    a = math.radians(120 * i + 30)
    ae.add(solid.tube([(0, 0, 1.75), (.9 * math.cos(a), .9 * math.sin(a), .0)], .002, seg=6), "Wire")
ae.add(solid.tube(path.spline([(.02, 0, 2.4), (.03, .01, 1.4), (.03, .0, .3), (.12, -.1, .02), (.6, -.5, .01), (1.3, -.5, .01)], 60), .005, seg=10), "Cable")
ae.texture({"Tin": GALV, "Wire": GALV, "Cable": tex.like("rubber")}, size=1024)
ae.done(collide="none")
put("SM_Aerial", at=(-4.3, -1.2, 2.62), yaw=25)

# ---- left behind: a chair, a crate, beer bottles, a bucket
room.build("DeckChair", room.chair("worn", "chair", seed=5), at=(-.75, -5.6, .012, 205))
cr = Asset("SM_BeerCrate")
cr.add(world.prop("crate", .42, age=.6, seed=3))
cr.texture({"Wood": tex.like("wood", kind="weathered"), "Iron": RUST}, size=1024)
cr.done()
put("SM_BeerCrate", at=(.05, -5.35, .012), yaw=20)

# ---- the town beyond
tex.cover("TBrick", "old brick"); tex.cover("TStone", "masonry"); tex.cover("TClay", "old tiles"); tex.cover("TBeams", "old beams")
tex.cover("TPlaster", "old plaster"); tex.cover("TWood", "old wood"); tex.cover("TMortar", "old plaster")

twn = []
for i in range(4):
    t = Asset("SM_Town%d" % i)
    t.add(world.house("brick", width=9 + 2 * i, depth=11, storeys=4 + i % 3, seed=10 + i, lit=.3), mats={"Brick": "TBrick", "Stone": "TStone", "Clay": "TClay", "Beams": "TBeams", "Wood": "TWood", "Mortar": "TMortar"})
    t.done(collide="none")
    twn.append("SM_Town%d" % i)
R2 = Rng("town")
for i in range(16):
    put(twn[i % 4], at=(-62 + 8.8 * i + R2.uniform(-1, 1), 20 + 12 * (i % 3) + R2.uniform(-3, 3), -13 + R2.uniform(-2, 2)), yaw=R2.choice([0, 0, 180, 90]))

render("rooftop", sky={"kind": "dusk", "sun": [-62, 9], "clouds": .5, "ranges": 0}, camera={"from": (2.1, -11.4, 3.45), "to": (.05, -1.6, 1.62), "lens": 28}, size=[1600, 1200], haze=.05)
