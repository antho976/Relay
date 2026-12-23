# What `solid.` and `path.` make beyond boxes and cuts: art_spec("modelling") lists it all.

# A rope bridge: planks laid along the line the ropes hang in, and hand ropes tied to them.
span = path.hang((-3, 0, 1.2), (3, 0, 1.2), slack=.03)
bridge = Asset("SM_RopeBridge")
bridge.add(solid.box((.17, 1.1, .035), bev=.006).along(span, every=.2), "Wood")
for y in [-.5, .5]:
    bridge.add(solid.rope([(x, y, z - .035) for x, _, z in span], r=.022), "Rope")
    hand = path.hang((-3, y * 1.08, 2.15), (3, y * 1.08, 2.15), slack=.02)
    bridge.add(solid.rope(hand, r=.018), "Rope")
    ties = [hand[i] for i in range(4, len(hand) - 1, 5)]
    for x, _, z in ties:
        low = min([p for p in span], key=lambda p: abs(p[0] - x))
        bridge.add(solid.tube([(x, y * 1.08, z), (x, y, low[2] - .03)], .008, seg=6), "Rope")
    for x in [-3.05, 3.05]:
        bridge.add(solid.cyl(.075, 2.3, at=(x, y * 1.2, 1.15), r2=.062, seg=20).rough(.006, .25, seed=int(x + 9 * y)), "Wood")
bridge.hull((6, 1.1, .1), at=(0, 0, 1.12))
bridge.done(collide="boxes", lods="auto")

# A hatch: a sunk panel, a vent cut through it, rivets round its rim, bolts at its corners, its number cut in.
plate = solid.box((.9, .7, .05), bev=.006)
panel = plate.inset(.07, .012, side="top", bev=.004)
hatch = Asset("SM_Hatch")
hatch.add(panel.cut(solid.box((.34, .22, .2), at=(-.16, 0, 0))).cut(solid.text("07", .13, t=.02, font="sans", at=(.2, -.05, .010))), "Steel")
hatch.add(solid.grille(.35, .23, .032, how="hex", t=.012, at=(-.16, 0, .004)), "BlackSteel")
hatch.add(plate.rivets(.07, r=.008, side="top", inset=.02, corners=False), "Steel")
for x, y in [(-1, -1), (1, -1), (-1, 1), (1, 1)]:
    hatch.add(solid.bolt(.012, .05, at=(x * .415, y * .315, .025), rot=(180, 0, 0)), "Brass")
hatch.done(collide="box")

# Two gears that run together: the same module, their axes the sum of their radii apart.
small, large, tooth = 14, 30, .006
train = Asset("SM_GearTrain")
train.add(solid.gear(large, tooth, t=.022, spokes=5, hole=.012), "Brass")
train.add(solid.gear(small, tooth, t=.022, hole=.008, at=((small + large) * tooth / 2, 0, 0), rot=(0, 0, 180 / small)), "Steel")
train.done(collide="hull")

# A lamp on a chain that hangs from a hook: links in one another, a coil, a cage swept round.
lamp = Asset("SM_ChainLamp")
lamp.add(solid.chain([(0, 0, 1.5), (0, 0, .62)], wire=.006), "Iron")
lamp.add(solid.lathe([(0, .62), (.02, .61), (.03, .57), (.13, .50), (.15, .47), (.145, .46), (0, .47)], seg=48), "Iron")
lamp.add(solid.sweep("round", path.spline([(.13, 0, .465), (.155, 0, .30), (.10, 0, .13), (.02, 0, .08)]), size=.010).around(8), "Iron")
lamp.add(solid.sweep("strap", path.circle(.150, at=(0, 0, .31)), size=(.004, .018), closed=True), "Iron")
lamp.add(solid.ball((.075, .075, .11), at=(0, 0, .29), seg=40), "GlassFrosted")
lamp.done(collide="hull")

# A horn: a section run along a line, thinner as it goes, turned and ringed.
horn = Asset("SM_Horn")
line = path.spline([(0, 0, 0), (.06, 0, .16), (.22, 0, .30), (.42, 0, .32), (.56, 0, .22)])
horn.add(solid.sweep("round", line, size=.11, seg=40, scale=lambda t: (1 - t) * (1 + .06 * math.sin(150 * t * (1 - t * .3))) + .03), "Bone")
horn.add(solid.braid(path.circle(.058, at=(.003, 0, .02)), r=.008, closed=True), "Leather")
horn.done(collide="convex")

# A standing stone: runes laid on its uneven face and cut in, all as deep, then painted from its fine skin.
rock = world.rock((.8, .4, 1.7), "boulder", seed=6)
runes = solid.text("odin", .15, t=.04, font="runes", at=(0, -1, .9), rot=(90, 0, 0)).wrap(rock, way=(0, 1, 0), offset=-.014)
stone = Asset("SM_RuneStone")
stone.add(rock.cut(runes), "Stone")
stone.texture({"Stone": tex.like("limestone", moss=.2)}, size=2048)
stone.done(collide="hull")
