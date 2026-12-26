//! What grows and lies on the ground before an eye by itself. A cover is a picture: seen from a man's height its turf
//! is a sheet, whatever is painted on it. So where a place's land bears turf, short grass, leaves and stones are strewn
//! close by, thick in some places and thin in others, fewer the farther off; `world.place(.., wild=0)` has none.

use super::{Item, Row, Strew};
use crate::recipe::Recipe;
use crate::world::{self, Kind};

/// The same words a recipe would say, so that it is cached, drawn, exported and checked as those are. In layers, as ground is: what
/// covers it all, low and thick; what stands over that in clumps; what lies about in it; and along water its stones and reeds.
/// Each line's seed says what it is ([`grow`]).
const ONE: &str = r##"
g = Asset("SM_NearGround")
g.add(solid.box((1, 1, 1)), "G")
def one(name, what, mat=None, mats=None):
    a = Asset(name)
    if mat: a.add(what, mat)
    elif mats: a.add(what, mats=mats)
    else: a.add(what)
    a.done(collide="none", lods="auto")
    return a
p = world.place(g, eye=(0, 0), look=(0, 1))
"##;

const WORDS: &str = r##"
sward = [one("SM_NearSward%d" % k, world.plant("meadow", height=h, width=w, n=n, seed=70 + k)) for k, h, w, n in [(1, .21, .95, 460), (2, .14, .80, 420), (3, .33, .90, 380)]]
stones = [one("SM_NearStone%d" % k, world.rock(s, "boulder", seed=80 + k), "NearPebble" if k < 3 else "NearStone") for k, s in [(1, (.17, .12, .10)), (2, (.30, .22, .17)), (3, (.62, .50, .40))]]
herbs = one("SM_NearHerbs", world.plant("flowers", height=.17, width=.55, n=30, seed=92), mats={"Leaves": "NearHerbs", "Petals": "NearPetals"})
fern = one("SM_NearFern", world.plant("fern", height=.42, n=11, seed=93), mats={"Leaves": "NearFern"})
twigs = one("SM_NearTwigs", world.plant("litter", height=.12, width=1.3, n=70, seed=94).solid("Bark"), "NearTwig")
bush = [one("SM_NearBush%d" % k, world.tree("bush", height=h, width=w, seed=95 + k, gnarl=g, leaves=l, leaf=f, tris=120000), mats={"Leaves": "NearBush%d" % k, "Bark": "NearTwig"}) for k, h, w, g, l, f in [(1, 1.35, 2.1, 1.9, .5, "oval"), (2, .6, 1.5, 1.6, .5, "oval"), (3, 1.9, 1.8, 1.7, .55, "narrow")]]
tall = one("SM_NearTussock", world.plant("meadow", height=.62, width=.5, n=230, seed=74))
p.strew({sward[0]: 4, sward[1]: 3, sward[2]: 2}, per_m2=18, slope=(0, 47), far=(0, 150), thin=13, clump=.18, patch=2.4, scale=(.6, 1.4), tint=.30, tilt=.7, seed=71)
p.strew({stones[0]: 7, stones[1]: 2}, per_m2=3, slope=(0, 50), far=(0, 40), thin=8, clump=.8, patch=2.8, scale=(.25, 1.1), sink=.04, tint=.3, tilt=1, seed=72)
p.strew(stones[2], per_m2=.05, slope=(0, 48), far=(0, 90), clump=.6, patch=6, scale=(.4, 1.3), tint=.25, seed=74)
p.strew(herbs, per_m2=.35, slope=(0, 40), far=(0, 40), thin=12, clump=.85, patch=3.5, scale=(.6, 1.2), tint=.25, tilt=.6, seed=75)
p.strew(fern, per_m2=.22, slope=(0, 48), far=(0, 60), thin=16, clump=.92, patch=5, scale=(.5, 1.25), tint=.3, tilt=.4, seed=76)
p.strew(twigs, per_m2=.16, slope=(0, 45), far=(0, 30), thin=9, clump=.8, patch=3, scale=(.3, .62), tint=.3, tilt=1, seed=77)
p.strew(tall, per_m2=.8, slope=(0, 42), far=(0, 55), thin=16, clump=.85, patch=4.5, scale=(.6, 1.3), tint=.3, tilt=.4, seed=89)
p.strew({bush[0]: 2, bush[1]: 3, bush[2]: .5}, per_m2=.012, slope=(0, 42), far=(4, 180), thin=60, clump=.97, patch=9, scale=(.35, 1.35), tint=.35, tilt=.3, seed=78)
"##;

/// The floor of a wood: leaves that lie on one another, and what comes up through them.
const WOOD: &str = r##"
sward = one("SM_NearBlades", world.plant("meadow", height=.17, width=.7, n=110, seed=70))
stones = [one("SM_NearStone%d" % k, world.rock(s, "boulder", seed=80 + k), "NearPebble" if k < 3 else "NearStone") for k, s in [(1, (.17, .12, .10)), (2, (.30, .22, .17)), (3, (.62, .50, .40))]]
fallen = [one("SM_NearFallen%d" % k, world.plant("litter", height=h, width=1.05, n=150, seed=90 + k).solid("Leaves"), "NearFallen") for k, h in [(1, .085), (3, .07)]]
twigs = one("SM_NearTwigs", world.plant("litter", height=.12, width=1.3, n=70, seed=94).solid("Bark"), "NearTwig")
fern = one("SM_NearFern", world.plant("fern", height=.38, n=10, seed=93), mats={"Leaves": "NearFern"})
moss = one("SM_NearMoss", world.plant("moss", height=.05, width=.42, seed=61), "NearMoss")
herbs = one("SM_NearHerbs", world.plant("flowers", height=.14, width=.5, n=26, seed=92).solid("Leaves"), "NearHerbs")
p.strew(sward, per_m2=2.6, slope=(0, 45), far=(0, 45), thin=11, clump=.75, patch=2.6, scale=(.6, 1.3), tint=.3, tilt=.7, seed=71)
p.strew({stones[0]: 7, stones[1]: 2}, per_m2=1.6, slope=(0, 50), far=(0, 40), thin=8, clump=.8, patch=2.8, scale=(.25, 1.1), sink=.04, tint=.3, tilt=1, seed=72)
p.strew(stones[2], per_m2=.05, slope=(0, 48), far=(0, 80), clump=.6, patch=6, scale=(.4, 1.3), tint=.25, seed=74)
p.strew({fallen[0]: 1, fallen[1]: 1}, per_m2=3.6, slope=(0, 46), far=(0, 45), thin=9, clump=.2, patch=2.6, scale=(.75, 1.2), tint=.25, tilt=1, seed=79)
p.strew(twigs, per_m2=.4, slope=(0, 45), far=(0, 30), thin=9, clump=.6, patch=3, scale=(.3, .7), tint=.4, tilt=1, seed=78)
p.strew(herbs, per_m2=.5, slope=(0, 42), far=(0, 35), thin=11, clump=.85, patch=2.2, scale=(.6, 1.2), tint=.25, tilt=.6, seed=75)
p.strew(fern, per_m2=.2, slope=(0, 48), far=(0, 60), thin=16, clump=.92, patch=4, scale=(.45, 1.2), tint=.3, tilt=.4, seed=76)
p.strew(moss, per_m2=.8, slope=(0, 50), far=(0, 35), thin=10, clump=.85, patch=2, scale=(.5, 1.4), tint=.2, tilt=1, seed=77)
"##;

/// Leaves under what throws some.
/// Trunks that lie in a wood, and a dead one that still stands.
const DOWN: &str = r##"
log = [one("SM_NearLog%d" % k, world.plant("log", height=h, width=w, seed=130 + k), mats={"Bark": "NearDead", "Wood": "NearDead"}) for k, h, w in [(1, .5, 7), (2, .34, 9.5)]]
snag = one("SM_NearSnag", world.plant("snag", height=5.5, seed=133), mats={"Bark": "NearDead", "Wood": "NearDead"})
p.strew({log[0]: 2, log[1]: 3}, per_m2=.0045, slope=(0, 34), far=(5, 260), clump=.7, patch=26, keep=5, scale=(.55, 1.25), sink=.06, tilt=1, tint=.3, seed=134)
p.strew(snag, per_m2=.0008, slope=(0, 36), far=(9, 320), keep=12, scale=(.6, 1.5), tint=.25, seed=135)
"##;

const FALLEN: &str = r##"
fallen = one("SM_NearFallen", world.plant("litter", seed=91), mats={"Leaves": "NearFallen", "Bark": "NearTwig"})
p.strew(fallen, per_m2=1.1, slope=(0, 40), far=(0, 40), thin=10, clump=.5, patch=3, scale=(.6, 1.1), tint=.2, tilt=1, seed=73)
"##;

/// The shore of its water: what a flood left there, stones of all sizes, and reeds in the wet behind them.
const SHORE: &str = r##"
pebbles = [world.rock((s, s * (.62 + i % 3 * .12), s * (.38 + i % 4 * .07)), "boulder", seed=100 + i, fine=20).move(at=(x, y, -s * .14), rot=(0, 0, i * 67)) for i, (x, y, s) in enumerate([(0, 0, .21), (.17, .06, .10), (-.15, .10, .055), (.05, -.16, .075), (-.13, -.08, .04), (.25, -.08, .035), (-.02, .17, .03), (.13, .17, .05), (-.24, .02, .028), (-.07, -.19, .035), (.16, -.17, .025), (-.21, .17, .022), (.3, .1, .022), (.09, .25, .024)])]
gravel = one("SM_NearGravel", pebbles[0].join(*pebbles[1:]), "NearPebble")
cobble = one("SM_NearCobble", world.rock((.42, .33, .24), "boulder", seed=121), "NearPebble")
cobble2 = one("SM_NearCobble2", world.rock((.85, .6, .42), "boulder", seed=127), "NearPebble")
drift = one("SM_NearDrift", world.plant("log", height=.12, width=2.2, seed=141), mats={"Bark": "NearDead", "Wood": "NearDead"})
reed = one("SM_NearReed", world.plant("reed", height=.8, width=.34, n=46, seed=122), mats={"Grass": "NearReed"})
p.strew(gravel, per_m2=11, slope=(0, 55), far=(0, 40), thin=11, near={"water": 1}, clump=.62, patch=2.2, scale=(.25, 1.5), tint=.35, tilt=1, seed=81)
p.strew({cobble: 3, cobble2: 1, drift: .22}, per_m2=.9, slope=(0, 55), far=(0, 70), thin=20, near={"water": 1}, clump=.88, patch=2.6, scale=(.25, 1.6), tint=.3, tilt=.6, seed=82)
p.strew(reed, per_m2=.9, slope=(0, 45), far=(0, 70), thin=20, near={"water": 1}, clump=.92, patch=4, scale=(.55, 1.15), tint=.3, seed=83)
"##;

/// Round the foot of every stone that lies on it: the ground heaped against it, and what grows where rain runs off it and no hoof goes.
const FEET: &str = r##"
heap = one("SM_NearHeap", solid.lathe([(1.12, -.12), (.97, -.03), (.84, .022), (.72, .062), (.6, .105), (.48, .145), (.34, .165), (0, .17)], seg=40).dense(.08).rough(.035, .3, seed=5), "LAND")
p.strew(heap, n=1, slope=(0, 60), far=(0, 120), tint=0, seed=84)
"##;

/// What lies at the foot of a ruin: blocks of its own stone, crumbs of it, and moss over the line where it meets the ground.
const FOOT: &str = r##"
g = Asset("SM_NearGround")
g.add(solid.box((1, 1, 1)), "G")
def one(name, what, mat=None):
    a = Asset(name)
    if mat: a.add(what, mat)
    else: a.add(what)
    a.done(collide="none", lods="auto")
    return a
blocks = [one("SM_NearBlock%d_NAME" % k, solid.box(s, bev=.035, seg=2).dense(.09).rough(.035, .22, seed=k), "STONE") for k, s in [(1, (.72, .44, .36)), (2, (.46, .40, .30))]]
crumbs = [one("SM_NearCrumb%d_NAME" % k, world.rock(s, "slab" if k == 1 else "boulder", seed=60 + k), "STONE" if k == 1 else "NearPebble") for k, s in [(1, (.24, .19, .08)), (2, (.13, .09, .065))]]
moss = one("SM_NearMoss", world.plant("moss", seed=61), "NearMoss")
bank = one("SM_NearBank_NAME", solid.lathe([(1.0, -.22), (.93, -.05), (.80, .012), (.62, .05), (.42, .085), (.2, .11), (0, .118)], seg=36).dense(.07).rough(.03, .22, seed=8), "LAND")
p = world.place(g, eye=(0, 0), look=(0, 1))
p.strew({blocks[0]: 1, blocks[1]: 1.4}, per_m2=.32, slope=(0, 40), clump=.7, patch=3.5, keep=.5, scale=(.6, 1.5), tumble=True, sink=.11, tint=.12, seed=62)
p.strew({crumbs[0]: 1, crumbs[1]: 2}, per_m2=6, slope=(0, 45), clump=.65, patch=1.8, scale=(.25, 1.2), sink=.032, tilt=1, tint=.2, seed=63)
p.strew({moss: 1, bank: 1.6}, per_m2=2.8, slope=(0, 45), clump=.25, patch=1.5, scale=(.45, 1.15), tint=.05, tilt=1, seed=64)
"##;

/// A street between two rows of houses: a pavement of slabs behind a kerb, a gutter of long stones with a drain now
/// and then, ropes from house to house, and something left standing by a wall.
const STREET: &str = r##"
material("NearIron", like="iron", color="#2b2a29", rough=.62)
material("NearRope", like="hemp")
material("NearBlackPlastic", color="#0e0f10", rough=.34)
material("NearPaper", color="#b9b3a2", rough=.9)
material("NearCreamPaper", color="#c9b98f", rough=.7)
material("NearBrownPaper", color="#8a6238", rough=.9)
material("NearBlackPaint", color="#191c1b", rough=.72)
material("NearCreamPaint", color="#d8cfb6", rough=.85)
material("NearWood", like="wood", color="#5b3d25")
material("NearRedPaint", color="#7d1712", rough=.42)
material("NearClay", color="#8a4a30", rough=.8)
material("NearDirt", color="#241c14", rough=.92)
g = Asset("SM_NearGround")
g.add(solid.box((1, 1, 1)), "G")
luck = [.13, .71, .42, .93, .27, .58, .06, .84, .36, .65, .19, .77, .49, .02, .88, .31]
def l(i, a, b): return a + (b - a) * luck[i % 16]
def strip(k):
    a = Asset("SM_NearKerb%d_NAME" % k)
    cut = l(k, -.12, .12)
    for i, (x, w) in enumerate([((cut - .5) / 2, .5 + cut), ((cut + .5) / 2, .5 - cut)]):
        a.add(solid.box((w - .012, .165, .26), at=(x, .085 + l(k * 3 + i, -.006, .006), -.13 + l(k + i * 5, .083, .1)), bev=.022, seg=3), "NearKerb")
    y = .18
    for i in range(3):
        d = [.36, .30, .34][i] * WALK
        s = l(k * 5 + i, -.2, .2)
        for j, (x, w) in enumerate([((s - .5) / 2, .5 + s), ((s + .5) / 2, .5 - s)]):
            a.add(solid.box((w - .010, d - .010, .2), at=(x, y + d / 2, -.1 + l(k * 7 + i * 3 + j, .066, .078)), bev=.009, seg=2), "NearKerb")
        y += d
    for i in range(2):
        s = l(k * 11 + i, -.15, .15)
        for j, (x, w) in enumerate([((s - .5) / 2, .5 + s), ((s + .5) / 2, .5 - s)]):
            a.add(solid.box((w - .014, .148, .2), at=(x, -.085 - i * .16, -.1 + l(k * 2 + i + j * 3, .012, .022) + i * .012), bev=.012, seg=2), "NearKerb")
    # The joint of wall and pavement is no line: silt has washed into it, and what was dropped lies there.
    y = .18 + WALK
    silt = solid.box((1.04, .30, .12), at=(0, 0, 0)).dense(.045).rough(.030, .19, seed=k + 20).move(rot=(38, 0, 0)).move(at=(0, y + .045, -.028 + l(k, -.012, .012)))
    a.add(silt, "NearDirt")
    a.add(solid.box((1.0, .5, .1), at=(0, y + .24, -.05)), "NearKerb")
    for i in range(7):
        s = l(k * 3 + i, .018, .05)
        a.add(solid.box((s, s * .7, s * .55), bev=s * .16).rough(s * .12, s * .8, seed=i).move(rot=(l(i, 0, 90), l(i + 3, 0, 60), 50 * i)).move(at=(l(k * 7 + i * 5, -.48, .48), y - l(k + i * 3, .02, .15), .078)), "NearKerb")
    if k % 2: a.add(solid.box((.10, .07, .002)).move(rot=(6, 3, 33 * k)).move(at=(l(k * 9, -.35, .35), y - .13, .088)), "NearPaper")
    if k == 1:
        for i in range(6): a.add(solid.box((.026, .27, .03), at=(-.17 + i * .068, -.165, .028), bev=.004), "NearIron")
        for y in (-.31, -.02): a.add(solid.box((.42, .03, .034), at=(0, y, .028), bev=.004), "NearIron")
    a.done(collide="none")
    return a
kerbs = [strip(k) for k in range(1, 6)]
def rope(k, high, sag):
    a = Asset("SM_NearRope%d_NAME" % k)
    a.add(solid.box((.16, .11, .1), at=(0, 0, -.035), bev=.012, seg=2), "NearKerb")
    at = lambda t, s=1: (.25 * t * (k - 1.5), t * (WIDE / 2 + .15), high - sag * s * (1 - t * t))
    a.add(solid.tube([at(i / 12. - 1) for i in range(25)], .011, seg=6), "NearRope")
    if k == 1: a.add(solid.tube([at(i / 12. - 1, 1.7) for i in range(25)], .007, seg=6), "NearRope")
    a.done(collide="none")
    return a
ropes = [rope(1, 5.4, .42), rope(2, 6.3, .30)]
left = [Asset("SM_NearGoods%d_NAME" % k) for k in (1, 2)]
for k in (0, 1):
    left[k].add(world.goods([1.3, 1.9][k], seed=31 + k))
    left[k].done(collide="none")
def close(line, most):
    out = [line[0]]
    for i in range(1, len(line)):
        (p, q), (r, s) = line[i - 1], line[i]
        n = max(1, int(math.sqrt((r - p) * (r - p) + (s - q) * (s - q)) / most + .9))
        out += [(p + (r - p) * j / n, q + (s - q) * j / n) for j in range(1, n + 1)]
    return out
def bin(a, x, y, turn, k):
    r, h = l(k, .23, .27), l(k + 3, .60, .70)
    ribs = []
    for i in range(3):
        z = h * (.26 + .24 * i)
        ribs += [(r * (.90 + .04 * i), z - .028), (r * (.90 + .04 * i) + .011, z - .014), (r * (.90 + .04 * i) + .011, z + .014), (r * (.905 + .04 * i), z + .028)]
    # Sheet that has been thrown about: knocked in here and there, and bent at its foot.
    body = solid.lathe(close([(0, .02), (r * .84, .02), (r * .86, 0), (r * .89, .012), (r * .885, .05)] + ribs + [(r * 1.02, h - .012), (r * 1.06, h - .008), (r * 1.06, h + .008), (r * 1.0, h + .01), (0, h + .008)], .035), seg=56)
    a.add(body.rough(.016, .21, seed=k).move(at=(x, y, 0), rot=(0, 0, turn)), "NearZinc")
    lid = solid.lathe(close([(0, 0), (r * 1.11, 0), (r * 1.12, -.04), (r * 1.145, -.038), (r * 1.13, .010), (r * .98, .022), (r * .80, .052), (r * .74, .050), (r * .3, .074), (0, .076)], .04), seg=56).rough(.010, .17, seed=k + 9)
    grip = solid.tube([(-.075, 0, .058), (-.066, 0, .098), (-.04, 0, .112), (.04, 0, .112), (.066, 0, .098), (.075, 0, .058)], .008, seg=8)
    for o in (lid, grip): a.add(o.move(at=(x + l(k + 7, -.03, .03), y, h + .034), rot=(l(k + 5, -9, 9), l(k + 6, -9, 9), turn)), "NearZinc")
    for s in (-1, 1):
        a.add(solid.tube([(s * r * 1.02, -.07, h * .84), (s * (r * 1.02 + .035), -.066, h * .79), (s * (r * 1.02 + .045), 0, h * .775), (s * (r * 1.02 + .035), .066, h * .79), (s * r * 1.02, .07, h * .84)], .007, seg=8).move(at=(x, y, 0), rot=(0, 0, turn)), "NearIron")
        for t in (-.07, .07): a.add(solid.box((.012, .036, .05), at=(s * r * 1.012, t, h * .85), bev=.003).move(at=(x, y, 0), rot=(0, 0, turn)), "NearZinc")
def sack(a, x, y, k):
    a.add(world.prop("sack", size=(l(k, .46, .56), l(k + 1, .42, .50), l(k + 2, .56, .70)), seed=40 + k), at=(x, y, 0), rot=(0, 0, 70 * k), mats={"Sack": "NearBlackPlastic", "Rope": "NearBlackPlastic"})
def flat(a, x, y, w, d, turn, k, mat, z=.012):
    a.add(solid.box((w, d, .003)).move(at=(x, y, z + .001 * k), rot=(l(k, -1.5, 1.5), l(k + 1, -1.5, 1.5), turn)), mat)
stuff = []
bins = Asset("SM_NearBins1_NAME")
bin(bins, -.34, .05, 20, 1); bin(bins, .27, 0, 75, 6)
sack(bins, .84, .06, 2); sack(bins, 1.22, -.10, 5)
flat(bins, -.1, -.52, .30, .42, 28, 1, "NearPaper"); flat(bins, .7, -.45, .22, .31, -40, 2, "NearPaper")
stuff.append(bins)
box = Asset("SM_NearBins2_NAME")
bin(box, .42, 0, 130, 9)
box.add(solid.box((.52, .38, .34), at=(-.22, .04, .17), bev=.004).move(rot=(0, 0, 8)), "NearBrownPaper")
box.add(solid.box((.40, .32, .22), at=(-.20, .06, .455), bev=.004).move(rot=(0, 0, -9)), "NearBrownPaper")
box.add(solid.box((.05, .385, .345), at=(-.22, .04, .171)).move(rot=(0, 0, 8)), "NearCreamPaper")
flat(box, -.3, -.42, .62, .44, 17, 0, "NearBrownPaper")
stuff.append(box)
for k, word in enumerate(["OPEN", "SOUP 4", "TODAY"]):
    b = Asset("SM_NearBoard%d_NAME" % (k + 1))
    for s in (-1, 1):
        t = 11 * s
        turn = 0 if s < 0 else 180
        b.add(solid.box((.56, .022, .92), at=(0, 0, .46), bev=.003).move(at=(0, .21 * s, 0), rot=(t, 0, 0)), "NearBlackPaint")
        for x in (-.285, .285): b.add(solid.box((.035, .036, 1.0), at=(x, 0, .5), bev=.004).move(at=(0, .21 * s, 0), rot=(t, 0, 0)), "NearWood")
        for z in (.10, .93): b.add(solid.box((.56, .036, .04), at=(0, 0, z), bev=.004).move(at=(0, .21 * s, 0), rot=(t, 0, 0)), "NearWood")
        b.add(solid.text(word, size=.45 / len(word), t=.002, font="serif").move(at=(0, -.0125, .62), rot=(90, 0, 0)).move(rot=(0, 0, turn)).move(at=(0, .21 * s, 0), rot=(t, 0, 0)), "NearCreamPaint")
        for i in range(4): b.add(solid.box((l(k * 4 + i, .18, .38), .002, .012), at=(0, -.0125, .48 - .075 * i)).move(rot=(0, 0, turn)).move(at=(0, .21 * s, 0), rot=(t, 0, 0)), "NearCreamPaint")
    stuff.append(b)
tub = Asset("SM_NearTub1_NAME")
tub.add(world.prop("bucket", size=(.62, .62, .46), seed=51), mats={"Wood": "NearWood", "Iron": "NearIron"})
tub.add(solid.lathe([(0, .30), (.26, .30), (.27, .36), (.12, .40), (0, .405)], seg=24).dense(.05).rough(.02, .08, seed=3), "NearDirt")
tub.add(world.plant("fern", height=.62, n=13, seed=52), at=(0, 0, .36), mats={"Leaves": "NearTubFern"})
tub.add(world.prop("pot", style="jar", size=(.30, .30, .30), seed=53), at=(.52, -.06, 0), mats={"Clay": "NearClay"})
tub.add(world.plant("flowers", height=.24, width=.46, n=30, seed=54), at=(.52, -.06, .22), mats={"Leaves": "NearHerbs", "Petals": "NearPetals"})
stuff.append(tub)
post = Asset("SM_NearPost1_NAME")
post.add(solid.lathe([(0, 0), (.235, 0), (.235, .13), (.215, .15), (.205, .17), (.205, 1.19), (.225, 1.21), (.25, 1.23), (.25, 1.27), (.23, 1.29), (.19, 1.34), (.10, 1.385), (0, 1.395)], seg=56), "NearRedPaint")
post.add(solid.box((.20, .03, .012), at=(0, -.212, 1.125), bev=.003), "NearIron")
post.add(solid.box((.17, .02, .034), at=(0, -.206, 1.10), bev=.003), "NearBlackPaint")
post.add(solid.box((.26, .016, .50), at=(0, -.200, .70), bev=.006), "NearRedPaint")
post.add(solid.box((.12, .010, .17), at=(0, -.210, .82), bev=.002), "NearCreamPaint")
for i in range(5): post.add(solid.box((l(i, .06, .095), .003, .009), at=(0, -.2165, .875 - i * .026)), "NearBlackPaint")
for z in (.52, .88): post.add(solid.box((.02, .03, .07), at=(.135, -.196, z), bev=.004), "NearIron")
post.add(solid.lathe([(0, 0), (.014, 0), (.014, .012), (0, .012)], seg=16).move(at=(-.09, -.207, .70), rot=(90, 0, 0)), "NearIron")
stuff.append(post)
seat = Asset("SM_NearSeat1_NAME")
for i in range(4): seat.add(solid.box((1.5, .085, .028), at=(0, -.12 + i * .105 - .12, .45 - .008 * i), bev=.006, seg=2), "NearWood")
for i in range(3): seat.add(solid.box((1.5, .024, .085), at=(0, .145 + .028 * i, .56 + i * .115), bev=.006, seg=2).move(), "NearWood")
for x in (-.62, .62):
    seat.add(solid.tube([(x, -.30, 0), (x, -.27, .22), (x, -.29, .40), (x, -.20, .425), (x, .06, .415), (x, .13, .46), (x, .215, .84)], .015, seg=8), "NearIron")
    seat.add(solid.tube([(x, .24, 0), (x, .16, .16), (x, .06, .30), (x, .06, .415)], .015, seg=8), "NearIron")
    seat.add(solid.tube([(x, -.27, .42), (x, -.31, .58), (x, -.24, .655), (x, .02, .65), (x, .165, .60)], .012, seg=8), "NearIron")
flat(seat, .3, -.22, .30, .21, 12, 1, "NearPaper", z=.468)
stuff.append(seat)
for a in stuff: a.done(collide="none", lods="auto")
p = world.place(g, eye=(0, 0), look=(0, 1))
line = [(0, 0), (0, 10)]
p.row(kerbs, line, every=1, wide=INNER, seed=5)
p.row(ropes, line, every=11, wide=0, seed=6)
p.row(left, line, every=13, wide=GOODS, seed=7)
p.row(stuff, [(0, 5.5), (0, 10)], every=8.5, wide=GOODS, seed=11)
"##;

/// What its assets' names begin with.
pub const NAME: &str = "SM_Near";

/// Trees that throw broad leaves.
const BROAD: [&str; 5] = ["oak", "birch", "poplar", "willow", "giant"];

/// Where a long street turns: metres before it does, and how long it must be.
const BEND: [f64; 3] = [26., 60., 22.];

/// A street whose far end is seen from its near one is a corridor. A long one goes straight first, and then turns; whatever else lies along it goes with it.
fn bends(r: &mut Recipe) {
    let Some(p) = &r.place else { return };
    let house = |n: &String| r.assets.iter().any(|a| a.name == *n && a.parts.iter().any(|p| matches!(world::grown(&p.shape), Some(world::Grown { what: Kind::House(_), .. }))));
    let eye = p.eye.as_ref().map_or([0.; 2], |e| e.at);
    let Some((line, by, wide)) = p.items.iter().find_map(|i| match i {
        Item::Row(w) if w.wide >= 4. && w.line.len() == 2 && w.things.iter().any(house) && w.long() >= BEND[1] => Some((w.line.clone(), w.bend.unwrap_or(BEND[2]), w.wide)), _ => None }) else { return };
    if by == 0. { return }
    let far = |q: [f64; 2]| (q[0] - eye[0]).hypot(q[1] - eye[1]);
    let (a, b) = if far(line[0]) <= far(line[1]) { (line[0], line[1]) } else { (line[1], line[0]) };
    let long = (b[0] - a[0]).hypot(b[1] - a[1]);
    let way = [(b[0] - a[0]) / long, (b[1] - a[1]) / long];
    let round = (long - BEND[0]) / by.to_radians();
    // Along it and to its left, before and after.
    let goes = |q: [f64; 2]| -> ([f64; 2], f64) {
        let d = [q[0] - a[0], q[1] - a[1]];
        let (s, l) = (d[0] * way[0] + d[1] * way[1], d[1] * way[0] - d[0] * way[1]);
        if s <= BEND[0] { return (q, 0.) }
        let e = ((s - BEND[0]) / round).clamp(-1.4, 1.4);
        let (sn, cs) = e.sin_cos();
        let (s, l) = (BEND[0] + (round - l) * sn, round - (round - l) * cs);
        ([a[0] + way[0] * s - way[1] * l, a[1] + way[1] * s + way[0] * l], e.to_degrees())
    };
    let near = |q: [f64; 2]| { let d = [q[0] - a[0], q[1] - a[1]]; (d[1] * way[0] - d[0] * way[1]).abs() < wide * 0.5 && d[0] * way[0] + d[1] * way[1] < long + 1. };
    let Some(p) = &mut r.place else { return };
    for i in &mut p.items {
        match i {
            Item::Row(w) if w.line.len() == 2 && w.line.iter().all(|q| near(*q)) => {
                let (p, q) = (w.line[0], w.line[1]);
                let n = ((q[0] - p[0]).hypot(q[1] - p[1]) / 3.).ceil().max(1.) as usize;
                w.line = (0..=n).map(|k| { let t = k as f64 / n as f64; goes([p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t]).0 }).collect();
            }
            Item::Put(q) if near(q.at) => { let (at, turn) = goes(q.at); q.at = at; q.rot[2] += turn }
            _ => {}
        }
    }
}

/// What a bent street leads to: a gate of the old town across it, its clock tower lit, and light behind its arch.
const GATE: &str = r##"
material("NearClock", glow="#ffdf9e", power=6)
material("NearSlate", color="#2f343b", rough=.55)
g = Asset("SM_NearTownGate_NAME")
g.add(world.wall("ashlar", length=LONG, height=7.2, thick=2.6, door=(LONG / 2, 3.8, 5.4), arch=True, age=.28, seed=3), at=(-LONG / 2, 0, 0))
g.add(world.wall("ashlar", length=5.6, height=5.2, thick=.7, age=.25, seed=4), at=(-2.8, -1.3, 7.1))
for k in (-1, 1): g.add(world.wall("ashlar", length=4.8, height=5.2, thick=.7, age=.25, seed=6 + k), at=(2.45 * k, -.95 if k > 0 else 3.85, 7.1), rot=(0, 0, 90 * k))
g.add(world.roof("slate", length=4.4, span=6.3, height=4.3, seed=5).move(rot=(0, 0, 90)), at=(0, -1.55, 12.2), mats={"Slate": "NearSlate"})
g.add(world.wall("ashlar", length=5.2, height=.3, thick=.5, gable=3.75, seed=8), at=(-2.6, -1.3, 12.2))
g.add(world.wall("plaster", length=5.2, height=.3, thick=.4, gable=3.75, seed=9), at=(-2.6, 3.0, 12.2))
for z, o in ((7.05, .22), (12.0, .20)): g.add(solid.box((5.6 + 2 * o, 5.7 + 2 * o, .28), at=(0, 1.15, z), bev=.05), "Stone")
for k in (-1, 1):
    g.add(solid.box((LONG / 2 - 2.9, 3.0, .22), at=(k * (LONG / 4 + 1.45), 0, 7.24), bev=.04), "Stone")
    for i in range(int((LONG / 2 - 2.9) / 1.25)): g.add(solid.box((.72, .5, .85), at=(k * (3.4 + 1.25 * i), -1.2, 7.7), bev=.05, seg=2), "Stone")
g.add(solid.lathe([(0, 0), (1.05, 0), (1.05, .05), (0, .05)], seg=48).move(at=(0, -1.70, 10.4), rot=(90, 0, 0)), "NearClock")
g.add(solid.lathe([(1.02, 0), (1.22, 0), (1.22, .12), (1.02, .12)], seg=48).move(at=(0, -1.66, 10.4), rot=(90, 0, 0)), "Iron")
for a, l in ((62, .55), (-30, .82)): g.add(solid.box((.07, .03, l), at=(0, 0, l / 2 - .1)).move(rot=(0, a, 0)).move(at=(0, -1.79, 10.4)), "Iron")
for k in range(12): g.add(solid.box((.05, .03, .16), at=(0, 0, .88)).move(rot=(0, 30 * k, 0)).move(at=(0, -1.78, 10.4)), "Iron")
for k in (-1, 1): g.add(world.prop("lamp", seed=9), at=(k * 2.9, -2.2, 0))
g.add(solid.ball(.10), "NearClock", at=(0, .2, 4.6))
g.done(collide="box", lods="auto")
p = world.place(g, eye=(0, 0), look=(0, 1))
"##;

/// The streets of a place are streets: whatever row of houses faces another over a width.
fn street(r: &mut Recipe) {
    bends(r);
    let Some(p) = &r.place else { return };
    let house = |n: &String| r.assets.iter().any(|a| a.name == *n && a.parts.iter().any(|p| matches!(world::grown(&p.shape), Some(world::Grown { what: Kind::House(_), .. }))));
    let rows: Vec<Row> = p.items.iter().filter_map(|i| match i { Item::Row(w) if w.wide >= 4. && w.things.iter().any(house) => Some(w.clone()), _ => None }).take(4).collect();
    let eye = p.eye.as_ref().map_or([0.; 2], |e| e.at);
    // Who set things out on the ground has furnished the street; signs and lamps over it have not.
    let low = p.items.iter().any(|i| matches!(i, Item::Put(q) if !matches!(q.high, super::High::At(z) if z > 1.8)));
    let puts: Vec<[f64; 2]> = p.items.iter().filter_map(|i| match i { Item::Put(q) => Some(q.at), _ => None }).collect();
    let (mut made, mut items) = (Vec::new(), Vec::new());
    for (k, row) in rows.iter().enumerate() {
        let walk = (row.wide * 0.12).clamp(0.45, 1.6);
        let num = |x: f64| format!("{x:.3}");
        let text = STREET.replace("NAME", &format!("{}", k + 1)).replace("WALK", &num(walk)).replace("WIDE", &num(row.wide)).replace("INNER", &num(row.wide - 2. * (walk + 0.18 + 0.33))).replace("GOODS", &num(row.wide - 1.9));
        let mut own = crate::eval("near", &text).expect("these words are a recipe");
        let lines = own.place.take().map(|p| p.items).unwrap_or_default();
        for (i, l) in lines.into_iter().enumerate() {
            let Item::Row(mut l) = l else { continue };
            // Every line begins where the row does, or so much farther on.
            let on = l.line[0][1];
            l.line = row.line.clone();
            let mut on = on;
            while on > 0. {
                let (a, b) = (l.line[0], l.line[1]);
                let d = (b[0] - a[0]).hypot(b[1] - a[1]).max(1e-9);
                if on >= d && l.line.len() > 2 { l.line.remove(0); on -= d; continue }
                let t = (on / d).min(0.5);
                l.line[0] = [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t];
                on = 0.;
            }
            l.span = row.span.clone();
            // Ropes hang between two walls, and what stands by one is on the side that has it.
            if i == 1 && !(row.sides[0] && row.sides[1]) { continue }
            if i != 1 { l.sides = row.sides }
            if i >= 2 && low { continue }
            items.push(Item::Row(l));
        }
        made.extend(own.assets);
        // It ends at houses that stand across it, and not at the bare horizon, unless something was put there.
        let n = row.line.len();
        let far = |q: [f64; 2]| (q[0] - eye[0]).hypot(q[1] - eye[1]);
        let (end, before) = if far(row.line[n - 1]) >= far(row.line[0]) { (row.line[n - 1], row.line[n - 2]) } else { (row.line[0], row.line[1]) };
        let l = (end[0] - before[0]).hypot(end[1] - before[1]).max(1e-9);
        let way = [(end[0] - before[0]) / l, (end[1] - before[1]) / l];
        // A long one that bends has its gate there, and houses behind that.
        let gate = n > 2 && row.long() >= BEND[1];
        let (on, side) = (row.wide * 0.9 + if gate { 13. } else { 0. }, row.wide / 2. + 9.);
        let mid = [end[0] + way[0] * on, end[1] + way[1] * on];
        if puts.iter().any(|q| (q[0] - mid[0]).hypot(q[1] - mid[1]) < 22.) { continue }
        if gate {
            let text = GATE.replace("NAME", &format!("{}", k + 1)).replace("LONG", &num(row.wide + 5.));
            let own = crate::eval("near", &text).expect("these words are a recipe");
            made.extend(own.assets);
            let at = [end[0] + way[0] * 1.5, end[1] + way[1] * 1.5];
            items.push(Item::Put(super::Put { mesh: format!("SM_NearTownGate_{}", k + 1), at, high: super::High::On { sink: 0.05, on: Vec::new() }, rot: [0., 0., way[1].atan2(way[0]).to_degrees() - 90.], lean: 0., kind: "Static".into(), props: Default::default(), span: row.span.clone() }));
        }
        let line = vec![[mid[0] - way[1] * side, mid[1] + way[0] * side], [mid[0] + way[1] * side, mid[1] - way[0] * side]];
        items.push(Item::Row(Row { line, every: None, gap: 0., wide: 0.1, sides: [true, false], seed: row.seed + 17, ..row.clone() }));
    }
    for mut a in made {
        if a.name == "SM_NearGround" || r.assets.iter().any(|b| b.name == a.name) { continue }
        if !items.iter().any(|i| matches!(i, Item::Row(w) if w.things.contains(&a.name)) || matches!(i, Item::Put(q) if q.mesh == a.name)) { continue }
        a.parts.iter_mut().for_each(|p| p.span = a.span.clone());
        r.assets.push(a);
    }
    if items.is_empty() { return }
    if !r.covers.iter().any(|c| c.name == "NearKerb") { crate::star_cover::plain(r, "NearKerb", "paving stone", rows[0].span.clone()) }
    if r.assets.iter().any(|a| a.name.starts_with("SM_NearBins")) && !r.covers.iter().any(|c| c.name == "NearZinc") { crate::star_cover::plain(r, "NearZinc", "old zinc", rows[0].span.clone()) }
    if let Some(p) = &mut r.place { p.items.extend(items) }
}

/// Metres from its water that a land's shore goes, by how wide its streams are.
fn shore(m: &crate::world::course::Marks) -> f64 {
    m.streams.iter().map(|s| s.width * 0.28).chain(m.pools.iter().map(|p| p.r * 0.2)).chain(m.lake.map(|_| 3.)).fold(0f64, f64::max).clamp(0.5, 4.)
}

/// Whether an asset is a stone that was made to lie on the ground, and how high it is.
pub fn stone(r: &Recipe, name: &str) -> Option<f64> {
    let a = r.assets.iter().find(|a| a.name == name)?;
    let [p] = &a.parts[..] else { return None };
    match &world::grown(&p.shape)?.what { Kind::Rock(k) if k.kind != "cliff" && k.kind != "pebble" => Some(k.size[2]), _ => None }
}

/// What lies round a small land whose hills go on: more of them, lower and coarse, with its trees, till the air has taken it all. Without it a
/// land ends as a table does, and bare sky stands under its trees.
fn round_about(r: &mut Recipe) {
    let Some(p) = &r.place else { return };
    if p.sky.is_none() { return }
    let lands: Vec<(&String, &String, &crate::world::land::Land)> = r.assets.iter().filter(|a| super::asks(p).any(|n| *n == a.name)).flat_map(|a| a.parts.iter().filter_map(move |p| match &world::grown(&p.shape)?.what { Kind::Land(l) => Some((&a.name, &p.mat, l)), _ => None })).collect();
    let [(name, mat, l)] = lands[..] else { return };
    if *name != p.land || l.kind != "hills" || l.size > 500. || l.marks.lake.is_some() || l.plan.is_some() { return }
    if !r.covers.iter().any(|c| c.name == *mat) { return }
    let wide = (l.size * 6.).clamp(600., 1600.);
    let trees: Vec<(String, f64)> = r.assets.iter().filter(|a| p.items.iter().any(|i| matches!(i, Item::Strew(s) if s.on.is_empty() && s.things.iter().any(|t| t.0 == a.name))))
        .filter_map(|a| a.parts.iter().find_map(|p| match &world::grown(&p.shape)?.what { Kind::Tree(t) if t.high > 5. => Some((a.name.clone(), 1.)), _ => None })).collect();
    // It lies a little under the land's own rim, so that nowhere it comes through.
    let text = format!("a = Asset(\"SM_NearHorizon\")\na.add(world.terrain({wide}, {}, \"hills\", seed={}, res=257, tris=30000, pads=[(0, 0, {}, {})]), \"{mat}\")\na.done(collide=\"none\")\n", (wide * 0.045).max(l.high * 1.5), l.seed + 31, l.size * 0.75, wide * 0.12);
    let (land, span) = (name.clone(), p.span.clone());
    let Ok(own) = crate::eval("near", &text) else { return };
    for mut a in own.assets { a.span = span.clone(); a.parts.iter_mut().for_each(|p| p.span = span.clone()); r.assets.push(a) }
    let Some(p) = &mut r.place else { return };
    p.items.push(Item::Put(super::Put { mesh: "SM_NearHorizon".into(), at: [0.; 2], high: super::High::Under(land.clone()), rot: [0.; 3], lean: 0., kind: String::new(), props: Default::default(), span: span.clone() }));
    if !trees.is_empty() {
        p.items.push(Item::Strew(Strew { things: trees, n: None, per: 0.010, on: vec!["SM_NearHorizon".into()], round: Vec::new(), slope: [0., 40.], height: None, near: Vec::new(), off: vec![(land, 14.)], far: Some([0., wide * 0.42]), thin: None, keep: Some(6.), clump: 0.6, patch: Some(50.), scale: [0.75, 1.2], tint: 0.2, tilt: 0., tumble: false, sink: 0.3, sight: Vec::new(), seed: 88, span }));
    }
}

/// Steps of stone by a bank do not hang over it: what they stand on goes down into the ground, and is seen only where the ground falls away.
fn footings(r: &mut Recipe) {
    let Some(p) = &r.place else { return };
    let steps: Vec<(super::Put, String, [f64; 3])> = p.items.iter().filter_map(|i| {
        let Item::Put(q) = i else { return None };
        if !matches!(&q.high, super::High::On { on, .. } if on.is_empty()) || q.lean != 0. || q.rot[0] != 0. || q.rot[1] != 0. { return None }
        let a = r.assets.iter().find(|a| a.name == q.mesh)?;
        a.parts.iter().find_map(|p| match &world::grown(&p.shape)?.what { Kind::Kit(k) if k.what == "stairs" && k.kind == "stone" => Some((q.clone(), p.mat.clone(), k.size)), _ => None })
    }).take(4).collect();
    for (put, mat, [x, y, z]) in steps {
        let name = format!("SM_NearFooting_{}", put.mesh.trim_start_matches("SM_"));
        let deep = (z * 1.2).clamp(1.2, 4.);
        if !r.assets.iter().any(|a| a.name == name) {
            let text = format!("a = Asset(\"{name}\")\na.add(world.wall(\"rubble\", length={}, height={deep}, thick={}, seed=7).solid(\"Stone\").move(at=(0.03, {}, {})), \"{mat}\")\na.done(lods=\"auto\")\n", x - 0.06, y - 0.06, y / 2., 0.01 - deep);
            let Ok(own) = crate::eval("near", &text) else { continue };
            for mut a in own.assets { a.span = put.span.clone(); a.parts.iter_mut().for_each(|p| p.span = put.span.clone()); r.assets.push(a) }
        }
        let same = |mesh: String| Item::Put(super::Put { mesh, at: [0.; 2], high: super::High::Same(put.mesh.clone()), rot: [0.; 3], ..put.clone() });
        // A brook that comes by at their side comes down over that side of them, as it does over all that stands in its way.
        let brook = r.assets.iter().find(|a| Some(&a.name) == r.place.as_ref().map(|p| &p.land)).and_then(|a| a.parts.iter().find_map(|p| match &world::grown(&p.shape)?.what { Kind::Land(l) => Some(l.marks.streams.clone()), _ => None })).unwrap_or_default();
        let wet = r.assets.iter().any(|a| a.parts.iter().any(|p| matches!(world::grown(&p.shape), Some(world::Grown { what: Kind::Water(w), .. }) if matches!(**w, world::water::Water::Down(_)))))
            // Or a sheet of the recipe's own that stands where they do: two of them came through each other as white shards.
            || r.place.iter().flat_map(|p| &p.items).any(|i| matches!(i, Item::Put(q) if matches!(&q.high, super::High::Same(of) if *of == put.mesh) && r.assets.iter().any(|a| a.name == q.mesh && a.parts.iter().any(|p| r.waters.iter().any(|w| w.name == p.mat) || p.mat == "Falls"))));
        let (sn, cs) = put.rot[2].to_radians().sin_cos();
        let side = brook.iter().filter(|_| !wet).flat_map(|b| b.at.windows(2).flat_map(|w| (0..=40).map(|k| { let t = k as f64 / 40.; [w[0][0] + (w[1][0] - w[0][0]) * t, w[0][1] + (w[1][1] - w[0][1]) * t] })).map(|q| (q, b.width)).collect::<Vec<_>>()).filter_map(|(q, wide)| {
            let d = [q[0] - put.at[0], q[1] - put.at[1]];
            let own = [d[0] * cs + d[1] * sn, d[1] * cs - d[0] * sn];
            let off = (own[0] - own[0].clamp(0., x)).hypot(own[1] - own[1].clamp(0., y));
            (off < wide * 1.2).then_some((off, own[0], wide))
        }).min_by(|a, b| a.0.total_cmp(&b.0));
        let mut run = None;
        if let Some((_, from, wide)) = side {
            let w = wide.min(x * 0.6);
            let at = from.clamp(w / 2. + 0.04, x - w / 2. - 0.04);
            let n = r.assets.iter().find(|a| a.name == put.mesh).and_then(|a| a.parts.iter().find_map(|p| match &world::grown(&p.shape)?.what { Kind::Kit(k) => Some(k.n), _ => None })).unwrap_or(0);
            let text = format!("a = Asset(\"SM_NearRun\")\na.add(world.water(world.stairs(\"stone\", height={z}, width={x}, run={y}, steps={n}), width={w}, at={at}, low={}, seed=5))\na.done(collide=\"none\")\n", deep * 0.8);
            if let Ok(own) = crate::eval("near", &text) {
                for mut a in own.assets { a.span = put.span.clone(); a.parts.iter_mut().for_each(|p| p.span = put.span.clone()); r.assets.push(a) }
                run = Some("SM_NearRun".to_string());
            }
        }
        if let Some(p) = &mut r.place { p.items.push(same(name)); p.items.extend(run.map(same)) }
    }
}

/// A brook brings its own stones and calls them Stone, as a wall calls its blocks: in a place that has both they lay about like eggs of pale
/// masonry with a cap of moss. They are stones of the field there.
fn stones(r: &mut Recipe) {
    if r.place.is_none() || r.covers.iter().all(|c| c.name != "Stone") { return }
    let what = |p: &crate::recipe::Part| world::grown(&p.shape).map(|g| matches!(g.what, Kind::Water(_)));
    if !r.assets.iter().flat_map(|a| &a.parts).any(|p| p.mat == "Stone" && what(p) == Some(false) && !matches!(world::grown(&p.shape), Some(world::Grown { what: Kind::Rock(_), .. }))) { return }
    let Some(span) = r.assets.iter().flat_map(|a| &a.parts).find(|p| p.mat == "Stone" && what(p) == Some(true)).map(|p| p.span.clone()) else { return };
    r.assets.iter_mut().flat_map(|a| a.parts.iter_mut()).filter(|p| p.mat == "Stone" && what(p) == Some(true)).for_each(|p| p.mat = "NearPebble".into());
    if !r.covers.iter().any(|c| c.name == "NearPebble") { crate::star_cover::plain(r, "NearPebble", "field stone", span) }
}

/// A valley ends where its land does, and an eye sees the edge of a table there: ridges close it, one behind another and lower than the sun, and
/// where its floor leads to stands a mountain to go to.
fn closes(r: &mut Recipe) {
    let Some(p) = &r.place else { return };
    let (Some(sky), Some(eye)) = (&p.sky, &p.eye) else { return };
    let Some((mat, l)) = r.assets.iter().find(|a| a.name == p.land).and_then(|a| a.parts.iter().find_map(|p| match &world::grown(&p.shape)?.what { Kind::Land(l) if l.kind == "valley" && l.size >= 300. => Some((p.mat.clone(), l.clone())), _ => None })) else { return };
    if !r.covers.iter().any(|c| c.name == mat) || r.assets.iter().any(|a| a.name == "SM_NearHorizon") { return }
    let ahead = eye.ahead();
    let sun = sky["sun"].as_array().and_then(|s| Some((s.first()?.as_f64()?, s.get(1)?.as_f64()?)));
    let turn = |a: f64| (a + 180.).rem_euclid(360.) - 180.;
    // Along x its floor leads out, to the end that is looked at; the mountain stands a little aside of that, away from the sun.
    let on = if ahead.to_radians().sin() >= 0. { 1. } else { -1. };
    let aside = if sun.is_some_and(|(a, _)| turn(a) * on > 0.) { 1. } else { -1. };
    let peak = [on * l.size * 0.80, aside * l.size * 0.13];
    let wide = l.size * 3.2;
    const N: usize = 65;
    let rows: Vec<String> = (0..N).map(|j| {
        let row: Vec<String> = (0..N).map(|i| {
            let [x, y] = [i, j].map(|k| (k as f64 / (N - 1) as f64 - 0.5) * wide);
            let d = x.abs().max(y.abs()) / (l.size / 2.);
            let rise = |a: f64, b: f64| { let t = ((d - a) / (b - a)).clamp(0., 1.); t * t * (3. - 2. * t) };
            let ridge = 0.30 * rise(1.08, 1.9) * (0.75 + 0.25 * (x * 0.0021 + y * 0.0037).sin());
            let top = (-((x - peak[0]).powi(2) + (y - peak[1]).powi(2)) / (2. * (l.size * 0.17).powi(2))).exp() * rise(1.02, 1.25);
            // Where the sun stands low its light comes in.
            let to = (x - eye.at[0]).atan2(y - eye.at[1]).to_degrees();
            let low = sun.filter(|s| s.1 < 25.).map_or(1., |(a, _)| { let o = turn(to - ahead - a).abs(); 0.10 + 0.90 * ((o - 9.) / 16.).clamp(0., 1.) });
            format!("{:.4}", (ridge.max(top) * low).clamp(0., 1.))
        }).collect();
        format!("[{}]", row.join(","))
    }).collect();
    let text = format!("a = Asset(\"SM_NearHorizon\")\na.add(world.terrain({wide}, {}, \"mountains\", seed={}, res=513, tris=90000, plan=[{}]), \"{mat}\")\na.done(collide=\"none\")\n", l.high.clamp(l.size * 0.12, l.size * 0.40) * 1.25, l.seed + 53, rows.join(","));
    let (land, span) = (p.land.clone(), p.span.clone());
    let Ok(own) = crate::eval("near", &text) else { return };
    for mut a in own.assets { a.span = span.clone(); a.parts.iter_mut().for_each(|p| p.span = span.clone()); r.assets.push(a) }
    if let Some(p) = &mut r.place { p.items.push(Item::Put(super::Put { mesh: "SM_NearHorizon".into(), at: [0.; 2], high: super::High::Under(land), rot: [0.; 3], lean: 0., kind: String::new(), props: Default::default(), span })) }
}

/// What stands behind a broken gate: one more, smaller and farther gone, with its columns. A door into nothing asks nobody in.
const BEYOND: &str = r##"
a = Asset("SM_NearBeyond_NAME")
a.add(world.ruin(world.kit([world.wall("ashlar", length=5.4, height=5.2, thick=1.1, door=(2.7, 2.3, 4.0), arch=True, age=.7, seed=13).move(at=(-2.7, 0, 0))]
    + [world.column("doric", height=h, width=.75).move(at=(x, y, 0)) for x, y, h in ((-4.6, -2.2, 4.4), (4.4, -2.6, 4.4), (-4.9, -5.6, 4.4), (4.8, -5.8, 4.4))]), gone=.22, seed=6, sunk=.25))
a.done(collide="mesh", lods="auto")
"##;

fn beyond(r: &mut Recipe) {
    let Some(p) = &r.place else { return };
    let (Some(_), Some(eye)) = (&p.sky, &p.eye) else { return };
    let puts: Vec<[f64; 2]> = p.items.iter().filter_map(|i| match i { Item::Put(q) => Some(q.at), _ => None }).collect();
    let Some((i, at, name, span)) = p.items.iter().enumerate().find_map(|(i, it)| {
        let Item::Put(q) = it else { return None };
        let a = r.assets.iter().find(|a| a.name == q.mesh)?;
        let part = a.parts.iter().find(|p| matches!(world::grown(&p.shape), Some(world::Grown { what: Kind::Ruin(_), .. })))?;
        // A wall with a way through it.
        serde_json::to_string(&part.shape).ok().filter(|t| t.contains("\"open\":[[") || t.contains("\"arch\""))?;
        Some((i, q.at, a.name.clone(), q.span.clone()))
    }) else { return };
    let d = [at[0] - eye.at[0], at[1] - eye.at[1]];
    let far = d[0].hypot(d[1]);
    if !(4. ..=60.).contains(&far) { return }
    let to = [at[0] + d[0] / far * 21., at[1] + d[1] / far * 21.];
    if puts.iter().any(|q| (q[0] - to[0]).hypot(q[1] - to[1]) < 9.) { return }
    let size = r.assets.iter().find(|a| a.name == p.land).and_then(|a| a.parts.iter().find_map(|p| match &world::grown(&p.shape)?.what { Kind::Land(l) => Some(l.size), _ => None }));
    if size.is_none_or(|s| to.iter().any(|q| q.abs() > s * 0.45)) { return }
    let Ok(own) = crate::eval("near", &BEYOND.replace("NAME", name.trim_start_matches("SM_"))) else { return };
    let mesh = own.assets[0].name.clone();
    for mut a in own.assets { a.span = span.clone(); a.parts.iter_mut().for_each(|p| p.span = span.clone()); r.assets.push(a) }
    let trees: Vec<String> = r.assets.iter().filter(|a| a.parts.iter().any(|p| matches!(world::grown(&p.shape), Some(world::Grown { what: Kind::Tree(t), .. }) if t.high > 4.))).map(|a| a.name.clone()).collect();
    let Some(p) = &mut r.place else { return };
    p.items.insert(i + 1, Item::Put(super::Put { mesh: mesh.clone(), at: to, high: super::High::On { sink: 0.15, on: Vec::new() }, rot: [0., 0., d[1].atan2(d[0]).to_degrees() - 90. + 9.], lean: 0., kind: String::new(), props: Default::default(), span }));
    // The wood stands open round it.
    for s in p.items.iter_mut().skip(i + 2).filter_map(|i| match i { Item::Strew(s) if s.things.iter().any(|t| trees.contains(&t.0)) => Some(s), _ => None }) {
        s.off.push((mesh.clone(), 3.5));
        s.sight.push(mesh.clone());
    }
}

pub fn grow(r: &mut Recipe) {
    let Some(p) = &r.place else { return };
    let (much, span) = (p.wild, p.span.clone());
    if much <= 0. || p.eye.is_none() { return }
    street(r);
    footings(r);
    stones(r);
    round_about(r);
    closes(r);
    beyond(r);
    let Some(p) = &r.place else { return };
    let Some(land) = r.assets.iter().find(|a| a.name == p.land) else { return };
    let Some(marks) = land.parts.iter().find_map(|p| match world::grown(&p.shape)?.what { Kind::Land(ref l) => Some(l.marks.clone()), _ => None }) else { return };
    let Some(cover) = r.covers.iter().find(|c| land.parts.iter().any(|p| p.mat == c.name)) else { return };
    // Turf or the floor of a wood, not moss on a rock, and not paving.
    let wood = cover.coats[0].tile.starts_with("T_Litter");
    if !wood && (!cover.coats.iter().any(|c| c.dry >= 0.5) || cover.coats[0].dry <= 0.) { return }
    let of = cover.name.clone();
    let trees: Vec<(String, f64)> = r.assets.iter().filter_map(|a| a.parts.iter().find_map(|p| match &world::grown(&p.shape)?.what { Kind::Tree(t) if BROAD.contains(&t.kind.as_str()) => Some((a.name.clone(), (t.high * 0.35).min(9.))), _ => None }))
        .filter(|(n, _)| super::asks(p).any(|a| a == n)).collect();
    // What is built of stone and broken, or carved, and stands on this land; its stone is its first part's.
    let ruins: Vec<(String, String)> = r.assets.iter().filter(|a| p.items.iter().any(|i| matches!(i, Item::Put(q) if q.mesh == a.name)))
        .filter_map(|a| a.parts.iter().find(|p| matches!(world::grown(&p.shape), Some(world::Grown { what: Kind::Ruin(_), .. }))).map(|p| (a.name.clone(), p.mat.clone()))).filter(|r| !r.0.starts_with(NAME)).take(4).collect();
    let words = |text: &str| -> (Vec<crate::recipe::AssetRecipe>, Vec<Strew>) {
        let mut own = crate::eval("near", text).expect("these words are a recipe");
        let items = own.place.take().map(|p| p.items).unwrap_or_default();
        (own.assets, items.into_iter().filter_map(|i| match i { Item::Strew(s) => Some(s), _ => None }).collect())
    };
    let one = |text: &str| words(&format!("{ONE}{text}"));
    let (mut made, mut said) = one(if wood { WOOD } else { WORDS });
    // An eye that stands high has its nearest ground far off: what a man sees at his feet is there too, only farther out. Else it looks on a bare sheet.
    let up = p.eye.as_ref().map_or(0., |e| e.up);
    if up > 6. && !wood {
        for s in &mut said {
            let turf = s.things[0].0.starts_with("SM_NearSward");
            if !turf && !["SM_NearTussock", "SM_NearStone3", "SM_NearBush1"].contains(&s.things[0].0.as_str()) { continue }
            s.far = s.far.map(|[a, b]| [a, b + up * if turf { 7. } else { 5. }]);
            s.thin = s.thin.map(|t| t + up * 0.6);
        }
    }
    // Shrubs grow in thickets: along water, and at the edge of its trees; few stand alone.
    if let Some(alone) = said.iter().rfind(|s| s.things[0].0 == "SM_NearBush1").cloned() {
        let woods: Vec<(String, f64)> = r.assets.iter().filter(|a| super::asks(p).any(|n| *n == a.name)).filter_map(|a| a.parts.iter().find_map(|p| match &world::grown(&p.shape)?.what { Kind::Tree(t) if t.high > 4. => Some((a.name.clone(), 3.5)), _ => None })).collect();
        let by = |near: Vec<(String, f64)>, things: [f64; 3], seed: u32| Strew { near, things: (1..=3).map(|k| (format!("SM_NearBush{k}"), things[k - 1])).collect(), per: 0.16, clump: 0.9, patch: Some(5.), far: Some([6., 110.]), seed, ..alone.clone() };
        if marks.wet() { said.push(by(vec![("water".into(), shore(&marks) * 3.)], [1., 1., 2.5], 90)) }
        if !woods.is_empty() {
            // Seen from a height, as far as that shows it.
            let far = 1. + (p.eye.as_ref().map_or(0., |e| e.up) / 20.).clamp(0., 3.);
            let low = by(woods.clone(), [2., 3., 0.2], 91);
            said.push(Strew { far: low.far.map(|[a, b]| [a, b * far]), ..low.clone() });
            // Their young stand about them, thickest where the wood ends: without them every tree is as old as the next.
            let few: Vec<(String, f64)> = woods.iter().map(|w| (w.0.clone(), 1.)).collect();
            said.push(Strew { near: woods.iter().map(|w| (w.0.clone(), 13.)).collect(), things: few, per: 0.016, clump: 0.6, patch: Some(16.), keep: Some(1.6), scale: [0.10, 0.46], slope: [0., 38.], far: Some([5., 170. * far]), thin: None, seed: 136, ..low.clone() });
            // Where trees have stood for long some have come down, and some died where they stand.
            let (a, mut s) = one(DOWN);
            for s in &mut s { (s.near, s.far) = (woods.iter().map(|w| (w.0.clone(), 9.)).collect(), s.far.map(|[a, b]| [a, b * far])) }
            made.extend(a);
            said.extend(s);
        }
    }
    if !wood && !trees.is_empty() {
        let (a, mut s) = one(FALLEN);
        s[0].near.clone_from(&trees);
        made.extend(a);
        said.extend(s);
    }
    for (name, stone) in &ruins {
        let (a, mut s) = words(&FOOT.replace("NAME", name.trim_start_matches("SM_")).replace("STONE", stone).replace("\"LAND\"", &format!("{of:?}")));
        // The crumbs reach farther than the blocks, and the moss lies in the corner itself.
        for (s, reach) in s.iter_mut().zip([2.6, 3.4, 0.7]) { s.near = vec![(name.clone(), reach)] }
        made.extend(a);
        said.extend(s);
    }
    let dry = said.len();
    if marks.wet() {
        let (a, mut s) = one(SHORE);
        let wide = shore(&marks);
        for (s, k) in s.iter_mut().zip([1., 1.5, 2.2]) { s.near = vec![("water".into(), wide * k)] }
        made.extend(a);
        said.extend(s);
    }
    // At the foot of all stones there are, the recipe's and these.
    let mut stones: Vec<String> = super::asks(p).filter(|n| **n != p.land && stone(r, n).is_some()).cloned().collect();
    stones.dedup();
    stones.push("SM_NearStone3".into());
    if marks.wet() { stones.extend(["SM_NearCobble".into(), "SM_NearCobble2".into()]) }
    let (a, mut s) = one(&FEET.replace("LAND", &of));
    s[0].round.clone_from(&stones);
    made.extend(a);
    // Of what grows here already: tufts, thick, and small stones that rolled there.
    let tufts = said[0].things.clone();
    let foot = |things: Vec<(String, f64)>, per: f64, scale: [f64; 2], far: f64, seed: u32, sink: f64| Strew { things, per, round: stones.clone(), scale, far: Some([0., far]), thin: Some(far * 0.4), seed, sink, clump: 0.25, patch: Some(1.2), n: None, ..said[0].clone() };
    let mut feet = vec![foot(tufts, 5., [0.45, 1.05], 70., 85, 0.), foot(vec![("SM_NearStone1".into(), 3.), ("SM_NearStone2".into(), 1.)], 1.6, [0.25, 0.9], 45., 86, 0.04)];
    if wood { feet.push(foot(vec![("SM_NearFallen1".into(), 1.)], 1.4, [0.5, 0.9], 45., 87, 0.)) } else { feet.push(foot(vec![("SM_NearHerbs".into(), 1.), ("SM_NearFern".into(), 0.5)], 0.5, [0.4, 0.9], 45., 87, 0.)) }
    said.extend(s);
    said.extend(feet);
    for (i, s) in said.iter_mut().enumerate() {
        if s.n.is_none() { s.per *= much }
        s.span = span.clone();
        if !marks.paths.is_empty() { s.off.push(("path".into(), 0.2)) }
        // On the shore its own stones lie, and into the water; the turf stops short of it.
        if marks.wet() && i < dry { s.off.push(("water".into(), shore(&marks) * if i == 0 { 0.32 } else { 0.25 })) }
    }
    let used: Vec<&String> = said.iter().flat_map(|s| s.things.iter().map(|t| &t.0)).collect();
    for mut a in made {
        if !used.contains(&&a.name) || r.assets.iter().any(|b| b.name == a.name) { continue }
        a.span = span.clone();
        a.parts.iter_mut().for_each(|p| p.span = span.clone());
        r.assets.push(a);
    }
    for (name, like) in [("NearStone", "river rock"), ("NearPebble", "field stone"), ("NearTwig", "bark"), ("NearDead", "dark bark")] {
        // Only what lies there is made of something: by a brook there is no dead wood.
        let quoted = format!("{name:?}");
        let there = r.assets.iter().any(|a| a.name.starts_with("SM_Near") && serde_json::to_string(a).is_ok_and(|t| t.contains(&quoted)));
        if there && !r.covers.iter().any(|c| c.name == name) { crate::star_cover::plain(r, name, like, span.clone()) }
    }
    if let Some(p) = &mut r.place { p.items.extend(said.into_iter().map(Item::Strew)) }
}
