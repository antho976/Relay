//! Things with weight: bodies that fall, lie on each other, hang, break and are knocked about.

pub mod ask;
pub mod bake;
pub mod contact;
pub mod flesh;
pub mod hang;
pub mod m;
pub mod place;
pub mod ragdoll;
pub mod shape;
pub mod stuff;
pub mod thing;
pub mod world;

/// `art_spec("physics")`.
pub const SPEC: &str = r##"Things that weigh what they are made of. Mass comes from volume and material name (steel, gold, oak, stone,
brick, glass, wax, cloth, flesh, ..; WroughtIron and OakPlanks are understood); say made_of="oak" or mass=3.2 when it is not.
Same recipe, same result, always. Metres, kilograms, seconds, newtons; +Z up.

PLACED BY WEIGHT, into the level beside put(); what comes out touches and does not float:
  physics.drop(asset, at=(x,y,z), rot=, push=(m/s))        let go of there, left where it comes to rest
  physics.pile(asset or [assets], n=24, at=, on=table, wide=)     a heap: skulls, coins, sacks
  physics.scatter(assets, n=12, at= or on=table, wide=2 or (x,y), tumble=False)     strewn, standing as they do
  physics.settle([assets], push={crate: (2,0,0)})          what put() placed let go of; push= knocks some over first
  all: seed=, floor=0 (None: no floor), mass=, made_of=. The build's "physics" says how it went.

MOVED, AND MADE A CLIP: a figure of its own with a bone a body, exported like any other
  s = physics.sim("Crate_Falls", seconds=None, fps=30, floor=0, water=None, wind=(0,0,0))   no seconds: until all lies still
  n = s.add(asset, at=, rot=, breaks=4, push=, spin=, start=0)     its name comes back. breaks: the m/s of a fall that breaks it,
      into its shatter() pieces, or its own parts when it has none
  s.ground(asset, at=)            does not move, met by its own triangles; in pictures, not in the file
  s.push(n, (m/s), at=point, start=)   s.blast(at, speed=9, reach=3, start=.3)   s.thrust(n, (newtons), own=True, start=, end=)
  s.hinge(n, at=, axis="z", limits=(0,100), to=other, motor=(deg/s, Nm), snaps=newtons, until=seconds)
  s.slide  s.ball  s.weld (same words)      s.rope(n, at_on_it, to_place, on=other, long=, link=.05 or rope=.01, mat=)
  The manifest's clip has "hits" [{t, at, bone, on, stuff, speed, push}] for sounds and dust, and "broke".

HANGING FROM A FIGURE: bones put in, at rest as it hangs, swung in every clip, off the body, loops closed. Before the clips or after.
  f.chain("hand_r", holds=censer, strands=3, long=.5)       a flail, a lantern, a censer; at= a bone or "hand_r+0,0,-.05"
  f.chain("belt", to="thigh_l", long=.4, link=.02)          held at both ends; rope=.004 instead of links; link=an asset: beads
  f.necklace(holds=pendant, long=.6)                        lies on the skin
  holds_at=(x,y,z) where it is held (its top when left out), swing=.5 calmer, 2 wilder, spread=, bones=, mass=, mat=

A BODY LET GO, in a clip, after what moves it; it goes on as it was going, and lies on the floor or on scene() things:
  c.ragdoll(start=.5, push=(0, 2, .3), at="spine_03", fade=.45)   push: how fast the blow has the body going, 1 a shove, 5 a horse
      fade: how long its muscles last (over 1: it throws its arms out). The clip grows until it lies still.
  c.ragdoll(start=.1, push=(0, 1.2, 0), back=.7)                  staggers and is in the clip again .7 s later: a hit
  c.ragdoll(.1, (0, 1.5, 0), only="spine_01", back=.6)            the upper body alone; the legs go on
  The manifest's figure has "ragdoll": bodies, joint limits and what passes through what; ue_model {art} makes Unreal's own of it.

ASKED: art_query {"physics": "SM_X"}: mass, what of, how many degrees tip it over, how hard a push. {"physics": true}: does the level hold.

```
crate = Asset("SM_Box")
crate.box((.4, .4, .4), at=(0, 0, .2), mat="PinePlanks", bev=.004)
crate.done(shatter=shatter(9))
lamp = Asset("SM_Lamp")
lamp.box((.12, .12, .2), mat="WroughtIron", bev=.004)
lamp.done()
for i in range(3):
    put(crate, (0, 0, .4 * i))
physics.settle(crate)
physics.scatter(lamp, n=3, at=(2, 0, 0), wide=1)
s = physics.sim("Box_Falls")
s.add(crate, at=(0, 0, 2), rot=(20, 10, 0), breaks=4)
f = Figure("SK_Guard")
f.human(tris=4000)
f.done()
f.chain("hand_l", holds=lamp, long=.25)
w = f.clip("Walk", loop=True)
w.walk(speed=1.4)
d = f.clip("Death")
d.use(clip="Walk")
d.ragdoll(start=.5, push=(.4, 2, 0))
```
Look: art_film(recipe, "SK_Guard", "Death"). Weak: one body a bone, so no cloth or flesh gives; a chain does not wrap round a limb well."##;
