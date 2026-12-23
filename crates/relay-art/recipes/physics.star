# Things left to their own weight: a crypt's heap and table, what breaks and falls as clips, and a body with things that hang on it. docs/ART.md, "Physics".


def planks(a, size, at, n, mat="WoodPlanks", gap=.004):
    """A side of boards, `n` across Y."""
    x, y, z = size
    for i in range(n):
        a.box((x, y / n - gap, z), at=(at[0], at[1] - y / 2 + (i + .5) * y / n, at[2]), mat=mat, bev=.003)


a = Asset("SM_Crate")
planks(a, (.5, .5, .022), (0, 0, .011), 4)
planks(a, (.5, .5, .022), (0, 0, .489), 4)
for i in range(4):
    z = .022 + (i + .5) * .114
    for k in (-1, 1):
        a.box((.5, .022, .11), at=(0, k * .239, z), mat="WoodPlanks", bev=.003)
        a.box((.022, .456, .11), at=(k * .239, 0, z), mat="WoodPlanks", bev=.003)
for x in (-.253, .253):
    for y in (-.253, .253):
        a.box((.05, .05, .51), at=(x, y, .25), mat="OakFrame", bev=.005)
crate = a.done()

a = Asset("SM_Table")
planks(a, (1.6, .85, .04), (0, 0, .76), 5, mat="OakPlanks")
for x in (-.66, .66):
    a.box((.09, .74, .05), at=(x, 0, .715), mat="OakPlanks", bev=.004)
    for y in (-.32, .32):
        a.box((.09, .09, .69), at=(x, y, .345), mat="OakPlanks", bev=.005)
table = a.done()

head = solid.ball((.069, .088, .066), at=(0, .018, .122), seg=32)
for at, r in [((0, -.044, .088), (.05, .044, .05)), ((0, -.052, .052), (.034, .042, .03)), ((0, -.052, .024), (.032, .044, .022)), ((0, -.02, .045), (.044, .044, .03))]:
    head = head.join(solid.ball(r, at=at, seg=24))
for x in (-1, 1):
    head = head.join(solid.ball((.014, .034, .009), at=(x * .043, -.036, .079), seg=20))
    head = head.join(solid.ball((.024, .018, .011), at=(x * .022, -.064, .117), seg=20))
    head = head.cut(solid.ball((.0175, .03, .0165), at=(x * .0255, -.092, .099), seg=20))
head = head.cut(solid.ball((.0085, .022, .014), at=(0, -.095, .070), seg=14))
head = head.cut(solid.box((.06, .03, .0025), at=(0, -.092, .038)))
for i in range(7):
    head = head.cut(solid.box((.0016, .02, .018), at=(-.021 + i * .007, -.094, .038)))
a = Asset("SM_Skull")
a.add(head.fewer(2200), "Bone")
skull = a.done()


def book(i, w, h, t):
    a = Asset("SM_Book%d" % i)
    for z in (.002, t - .002):
        a.box((w, h, .004), at=(0, 0, z), mat="LeatherCover", bev=.001)
    a.box((.005, h, t), at=(-w / 2 + .0025, 0, t / 2), mat="LeatherCover", bev=.001)
    a.box((w - .012, h - .012, t - .008), at=(-.001, 0, t / 2), mat="PaperPages", bev=.001)
    return a.done()


books = [book(1, .16, .23, .035), book(2, .13, .19, .05), book(3, .2, .27, .028)]

a = Asset("SM_Goblet")
a.lathe([(0, 0), (.04, 0), (.042, .006), (.012, .016), (.008, .06), (.014, .075), (.04, .1), (.045, .15), (.042, .15), (.037, .102), (0, .085)], "Gold", seg=28)
goblet = a.done()

# ---- a level: nothing here says where it lies, only where it was let go of
put(table, (0, 0, 0))
physics.scatter(books + [goblet], n=9, on=table)
physics.pile(skull, n=60, at=(1.9, 0, 0), mass=.8)
physics.pile(crate, n=7, at=(-2.7, .2, 0))

# ---- a crate that falls and comes apart in its own boards
s = physics.sim("Crate_Falls")
s.add(crate, at=(0, 0, 2.2), rot=(24, 12, 0), breaks=5)

# ---- a door kicked open, off its hinges
a = Asset("SM_Door")
for i in range(5):
    a.box((.176, .04, 2), at=(-.36 + i * .18, 0, 1), mat="OakPlanks", bev=.004)
for z in (.35, 1.65):
    a.box((.88, .012, .07), at=(0, -.026, z), mat="IronStrap", bev=.002)
door = a.done()
s = physics.sim("Door_Kicked")
s.add(door, at=(0, 0, .012))
s.hinge("Door", at=(-.45, .02, .35), snaps=900)
s.hinge("Door", at=(-.45, .02, 1.65), snaps=900)
s.push("Door", (0, 4.5, 0), at=(.2, -.03, 1.1), start=.3)

# ---- a chandelier cut loose over the table
a = Asset("SM_Chandelier")
a.lathe([(.528, 0), (.538, .018), (.562, .018), (.572, 0), (.562, -.018), (.538, -.018), (.528, 0)], "WroughtIron", seg=36)
a.add(solid.ball(.06, seg=18), "WroughtIron")
a.tube([(0, 0, 0), (0, 0, .32)], .016, "WroughtIron")
for i in range(6):
    x, y = .55 * math.cos(math.radians(60 * i)), .55 * math.sin(math.radians(60 * i))
    a.tube([(0, 0, 0), (x, y, 0)], .011, "WroughtIron")
    a.tube([(0, 0, .3), (x, y, .02)], .006, "WroughtIron")
    a.lathe([(0, .018), (.05, .024), (.052, .034), (0, .03)], "WroughtIron", at=(x, y, 0), seg=16)
    a.lathe([(0, .03), (.016, .03), (.015, .15), (0, .152)], "Wax", at=(x, y, 0), seg=12)
chandelier = a.done()
s = physics.sim("Chandelier_Falls")
s.add(chandelier, at=(0, 0, 2.3), push=(.7, .25, 0))
s.add(table, breaks=2.5)
s.rope("Chandelier", (0, 0, 2.62), (0, 0, 3.6), link=.07, mat="WroughtIron", until=1)

# ---- a wall blown in
a = Asset("SM_Wall")
for r in range(14):
    for c in range(8):
        a.box((.244, .12, .115), at=(-.94 + c * .25 + (.0625 if r % 2 else -.0625), 0, .0575 + r * .118), mat="RedBrick", bev=.004)
wall = a.done()
s = physics.sim("Wall_Blown")
s.add(wall, breaks=5)
s.blast((0, -.9, .6), speed=11, reach=2.4)

# ---- an acolyte: a censer on three chains, a pendant, and a blow that ends the walk
a = Asset("SM_Censer")
a.lathe([(0, 0), (.03, 0), (.034, .008), (.026, .016), (.055, .032), (.07, .06), (.066, .08), (.058, .08), (0, .07)], "Gold", seg=32)
a.lathe([(.062, .082), (.07, .084), (.066, .096), (.05, .118), (.024, .134), (.018, .15), (.008, .16), (0, .162)], "Gold", seg=32)
censer = a.done()
a = Asset("SM_Pendant")
a.add(solid.ball((.011, .005, .016), at=(0, 0, -.019), seg=20), "Ruby")
a.tube([(.004 * math.cos(math.radians(i * 40)), 0, .004 * math.sin(math.radians(i * 40))) for i in range(9)], .0012, "Gold", seg=6, closed=True)
pendant = a.done()

f = Figure("SK_Acolyte")
f.human(tris=8000)
f.done()
f.chain("hand_l+0,0,-.03", holds=censer, strands=3, long=.42, link=.018, mat="Gold", name="censer")
f.necklace(holds=pendant)
w = f.clip("Walk", loop=True)
w.walk(speed=1.2)
d = f.clip("Struck_Down")
d.use(clip="Walk")
d.ragdoll(start=.5, push=(.6, 2.2, .2))
