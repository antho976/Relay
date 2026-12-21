# Painted by code: an axe, a crate, a leather vest and four tiles that repeat.
# relay-art build recipes/textures.star; relay-art view recipes/textures.star SM_Axe

# ---- a felling axe: worn steel edge, forged cheeks, ash handle, leather on the grip
def axe():
    a = Asset("SM_Axe")
    # The handle runs along X, head at the far end, bit down (-Z).
    n = 13
    def ring(t):
        x = t * .72
        drop = .022 * math.sin(t * math.pi * 1.1) - .012 * t
        w = .0125 + .004 * math.pow(abs(2 * t - 1), 3) + (.006 if t < .04 else 0)
        h = .019 + .006 * math.pow(abs(2 * t - 1), 2) + (.007 if t < .04 else 0)
        return [(x, w * math.cos(k * math.pi / 8), drop + h * math.sin(k * math.pi / 8)) for k in range(16)]
    a.loft([ring(i / (n - 1)) for i in range(n)], "Ash")
    # The head: from the poll to a thin bit that flares.
    def sec(z, half, deep):
        return [(.665 + half, -deep, z), (.665 + half, deep, z), (.665 - half, deep, z), (.665 - half, -deep, z)]
    head = solid.loft([sec(.045, .021, .016), sec(.02, .024, .0185), sec(-.02, .027, .018), sec(-.065, .038, .0095), sec(-.105, .054, .0042), sec(-.122, .06, .0004)])
    a.add(head.bevel(.0018, seg=2, sharp=40), "Head")
    return a.texture(
        mats={
            "Ash": tex.like("wood", color="#b98d5a", wear=.6, dirt=.5),
            "Head": tex.like("iron", wear=.6, dirt=.5, rust=.25).add(
                # Ground and honed: bright from the bit up, with the stone's lines in it.
                tex.layer(color="#b4b6b8", rough=.24 + tex.noise("fibres", .0008, stretch=60) * .22, metal=1, fill=.9,
                          height=tex.noise("fibres", .0008, stretch=60) * .00002,
                          mask=(tex.axis("z") + tex.noise("fbm", .03) * .012).step(-.088, -.094)),
            ),
        },
        size=2048,
        over=[tex.layer(color="#3b2f22", rough=.8, mask=tex.noise("spots", .02, share=.25, seed=5) * tex.noise("fbm", .06).step(.5, .7) * .5)],
    ).done(ao=.06)
axe()

# ---- a wooden crate with iron corners, light for the game: its bevels are in the normal map
def crate(w=.6, d=.4, h=.36, t=.018):
    a = Asset("SM_Crate")
    rnd = Rng("crate")
    for s in (-1, 1):
        for i in range(3):
            z = h / 3 * (i + .5)
            wob = rnd.uniform(-.0015, .0015)
            a.box((w, t, h / 3 - .005), at=(0, s * (d / 2 - t / 2) + wob, z), mat="Planks", bev=.003)
            a.box((t, d - 2 * t - .001, h / 3 - .005), at=(s * (w / 2 - t / 2 - .03) + wob, 0, z), mat="Planks", bev=.003, grain="y")
        for x in (-1, 1):
            a.box((.045, .016, h + .004), at=(x * (w / 2 - .035), s * (d / 2 + .0075), h / 2), mat="Planks", bev=.003, grain="z")
            for z in (.05, h - .05):
                a.lathe([(0, .006), (.005, .0055), (.0085, .003), (.0095, 0), (0, 0)], "Iron", at=(x * (w / 2 - .035), s * (d / 2 + .0155), z), rot=(-90 * s, 0, 0), seg=12)
    for i in range(4):
        y = (d - 2 * t) / 4 * (i - 1.5)
        a.box((w - .06, (d - 2 * t) / 4 - .004, t), at=(0, y, t / 2 + .004), mat="Planks", bev=.002)
    a.texture(
        mats={"Planks": tex.like("wood", color="#94683c", wear=.7, dirt=.8, scale=1.6), "Iron": tex.like("iron", rust=.6)},
        light=True, size=2048,
        over=[
            # A brand burnt in the front.
            tex.layer(color="#1d1510", rough=.9, height=-.0006, mask=tex.stamp((0, -d / 2, h / 2), .13, "shield", ring=.008) * tex.noise("fbm", .01).step(.2, .45) * .92),
            tex.layer(color="#1d1510", rough=.9, height=-.0006, mask=tex.stamp((0, -d / 2, h / 2 + .006), .06, "star") * tex.noise("fbm", .01).step(.2, .45) * .92),
        ],
    ).done(collide="hull")
crate()

# ---- a leather vest on nobody: panels, seams with thread, a belt
def vest():
    a = Asset("SM_Vest")
    n = 40
    def ring(z, rx, ry, fold=0.0):
        out = []
        for k in range(n):
            t = 2 * math.pi * k / n
            wob = 1 + fold * math.sin(t * 7 + z * 23) + fold * .6 * math.sin(t * 11 - z * 31)
            out.append((rx * math.cos(t) * wob, ry * math.sin(t) * wob, z))
        return out
    rings = [ring(0, .185, .135, .02), ring(.05, .178, .128, .016), ring(.1, .165, .117, .02), ring(.15, .16, .112, .012), ring(.21, .168, .118, .012),
             ring(.28, .183, .127, .01), ring(.35, .195, .13, .006), ring(.41, .19, .118, .004), ring(.45, .16, .095), ring(.475, .11, .075)]
    a.loft(rings, "Hide", cap=(False, False))
    belt = [ring(.115, .1685, .1205), ring(.118, .172, .124), ring(.15, .1705, .1225), ring(.153, .167, .119)]
    a.loft(belt, "Belt", cap=(False, False))
    a.add(solid.sheet(rr(.05, .046, .006), [rr(.034, .03, .004)], .004, bev=.001).move(at=(0, -.1235, .134), rot=(90, 0, 0)), "Buckle")
    front = [(0, -.13 + .04 * max(0, z - 38) / 8, z / 100.0) for z in range(0, 49, 3)]
    side = lambda s: [(s * .2, .0, z / 100.0) for z in range(0, 49, 3)]
    chest = lambda s: [(s * x, -.2, .33 + .05 * (x / .16)) for x in (.0, .04, .08, .12, .16)]
    hide = tex.like("leather", color="#54341f", wear=.65, dirt=.5).add(
        tex.seam(front, thread="#b39a6b", rows=[-.006, .006]),
        tex.seam(side(1), thread="#b39a6b"), tex.seam(side(-1), thread="#b39a6b"),
        tex.seam(chest(1), thread="#b39a6b"), tex.seam(chest(-1), thread="#b39a6b"),
        tex.layer(color="#8f8577", rough=.9, mask=tex.axis("z").step(.09, .0) * tex.noise("fbm", .03).step(.35, .75) * .5),
    )
    a.texture(mats={"Hide": hide, "Belt": tex.like("leather", color="#2a1c14", wear=.8, seed=4), "Buckle": tex.like("brass", wear=.6)}, size=2048, dense={"Buckle": 2}).done()
vest()

# ---- pictures that repeat
brick = tex.noise("bricks", .075, stretch=2.9, shift=.5)
own = tex.noise("brick", .075, stretch=2.9, shift=.5)
rough_brick = brick - tex.noise("fbm", .03) * .006
tex.tile("T_Brick", [
    tex.layer(color=tex.ramp(tex.noise("fbm", .05), ["#8f867a", "#aaa294"]), rough=.92, metal=0, height=tex.noise("fbm", .012) * .0012),
    tex.layer(color=tex.ramp(own * .7 + tex.noise("fbm", .04) * .3, ["#5e2a1d", "#8c4330", "#a4573d"]), rough=.8 + tex.noise("fbm", .02) * .15,
              height=.007 + own * .0015 + tex.noise("fbm", .02) * .0016 - tex.noise("spots", .012, share=.3) * .0015, fill=1, mask=rough_brick.step(.0025, .006)),
    tex.layer(color="#4a4238", multiply=True, mask=tex.sunk(.02, .004) * .8),
    tex.layer(color="#c9b8a0", mask=tex.raised(.012, .0012) * tex.noise("fbm", .05).step(.4, .8) * .35),
], metres=.9, size=1024)

plank = tex.noise("bricks", .125, stretch=8, shift=-1)
each = tex.noise("brick", .125, stretch=8, shift=-1)
tex.tile("T_Planks", [
    tex.layer(color=tex.ramp(tex.noise("fibres", .006, stretch=24) * .6 + tex.noise("fibres", .004, stretch=30, seed=3) * .25 + each * .3, ["#c0966a", "#8d6238", "#553419"]), rough=.55 + each * .12, metal=0,
              height=tex.noise("fibres", .004, stretch=30, seed=3) * -.0002 + .002),
    tex.layer(color="#1a120b", rough=.9, height=-.002, mask=plank.step(.0022, .0008)),
    tex.layer(color="#5b4630", multiply=True, mask=plank.step(.012, .001) * tex.noise("fbm", .05) * .9),
], metres=1.0, size=1024)
tex.tile("T_Canvas", tex.like("cloth", color="#8a7f66", weave="plain", scale=1.4), metres=.12, size=1024)
diamonds = tex.max(((tex.axis("u") + tex.axis("v")).wave(.05) * (tex.axis("u") - tex.axis("v")).wave(.05)).step(.62, .85), 0)
tex.tile("T_Plate", [tex.like("steel", color="#8d9094", wear=.6, dirt=.7), tex.layer(height=diamonds * .0016), tex.layer(color="#c4c6c8", rough=.25, mask=tex.raised(.012, .0011))], metres=.4, size=1024)
