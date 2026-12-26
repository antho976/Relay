//! `art_spec`: what an agent reads once to write recipes. The core stays under 1,500 tokens (a
//! test counts); deeper topics come on request.

pub const CORE: &str = r#"relay-art recipes: Starlark (Python syntax, no imports/files/clock). Metres, +Z up. kit.py's API.

a = Asset("SM_Name")                     # one mesh in the game; name starts SM_
a.box(size, at=(0,0,0), mat="BlackSteel", bev=.0015, seg=2, rot=(0,0,0), grain="x")
a.span(corner_a, corner_b, mat, bev=.0015)          # a box between two corners
a.sheet(outer, holes, t, mat, at, rot, bev=.0015, seg=2)  # 2D outline (+holes) in XY, t thick up from z=0
a.lathe(prof, mat, at, rot, seg=40, rim=(), uv="box"|"wrap", inside=False, sharp=40)  # (r, z) points turned round Z
  # points where it turns by less than sharp degrees are drawn as a curve, sharper ones stay corners; sharp=0 keeps every point
a.tube(pts, r, mat, seg=12, bend=0, at, rot, cap=True, closed=False)  # bar through 3D points; r a number or lambda t: ...
a.loft(loops, mat, cap=(True, True), wear=(), at, rot, m=xf(...))     # skin between equal-length 3D loops
a.bolt(at, rot=(0,0,0), r=.004, mat="Steel")
a.hull(size, at, rot)                     # a collision box, for done("boxes")
a.done(collide="hull"|"boxes"|"mesh", ao=.10, sharp=50)   # finish: normals, AO, wear/dirt/part colour, UCX_
  # with a texture() what forge makes comes out light, its fine shape in the pictures; full=True keeps every triangle
  # "mesh": its own shape in convex pieces, doorways open; one "hull" round a room seals it (a check says so)
Every shape also takes uv="box", uvscale=1.0, wear_all=0.0, offset=True; rot is degrees X then Y then Z.
Bevelled faces are painted worn (R). Dirt (G) is AO. B is a per-part random value.

Helpers: rr(w, h, r, seg=8, cx=0, cy=0) rounded rect; rect(x1, y1, x2, y2); arc(cx, cy, r, a0, a1, n=8);
flat(outline, z); xf(at, rot) with .point(p); Rng("seed").random()/uniform/gauss/randint/choice;
math.pow (there is no **) sin cos tan atan2 sqrt hypot radians degrees floor ceil copysign pi; vec.add sub mul dot cross length norm lerp;
put(mesh, at, yaw=0, kind="Static", rot=None, **props) places a mesh in the level.

Tools (MCP and `relay-art <cmd>` are the same calls; paths are inside your worktree):
art_build(recipe, assets?)   builds through the cache; one line per asset: ok, tris, cached, ms, failures
art_check(path)              the same checks on a recipe or any .glb
art_query(recipe, q)         numbers instead of pictures, q one of:
  {"bbox": "SM_X"} {"clearance": ["SM_A", "SM_B"]} {"section": ["SM_X", z]}
  {"ray": {"from": [x,y,z], "dir": [x,y,z]}} {"at": [x,y,z]} {"height": [x,y]} {"layout": true} {"physics": asset}
art_where(recipe, point)     which recipe line made the surface nearest a point
art_view(recipe, asset, overlay="materials"|"wear"|"dirt"|"parts"|"textured", views="sheet"|"front"|"side"|"top"|"solid", size=768)
art_diff(a, b)               two recipe files: what changed per asset, numbers first; picture=true adds a compare sheet
art_export(recipe, dir, assets?, engine="unreal"|"godot", accept?)  .glb + manifest.json, all or nothing; godot: whole, nothing to set there
art_render(path, ...)        a finished picture (icon, sprite sheet, promo) with real light and glass: art_spec("render")
art_match(path, reference), art_review(path), art_brief, art_snap: is it like the picture, is it done: art_spec("review")

Loop: write recipe -> art_build -> fix failures by their recipe line -> art_query for fit and contact ->
one art_view to look -> art_export. Errors give file:line:col and the fix; unknown options are errors.
Never written one? art_spec("start") first: a person and a prop, whole. Topics, each read before that kind of work, with its
tokens: {topics}.
"#;

/// Every topic, for the tools' own texts.
pub const TOPICS: &str = "core, start, solids, modelling, generators, buildings, sculpt, figures, hair, armour, forge, guns, weapons, robots, vehicles, rooms, cloth, sewing, physics, clips, acting, moving, textures, materials, covers, water, places, sky, render, atmosphere, effects, show, review, checks, layout or perf";

/// Shapes worked on after they are made.
const SOLIDS: &str = r#"A solid is a shape to work on before it joins an asset with a.add(solid, mat). Every call gives a new solid.
Make: solid.box(size, at, rot, bev=0, seg=2)   solid.cyl(r, h, at, rot, r2=r, seg=32)  along z, centred
  solid.ball(r or (x, y, z), at, rot, seg=24)   solid.sheet(outer, holes, t)   solid.lathe(prof)   solid.tube(pts, r)
  solid.loft(loops)   (these as on an Asset, without mat)   solid.mesh(points, tris)
  solid.surface(lambda u, v: (x, y, z), nu=16, nv=16, close_u=False)   open: give it .thicken(t) before cutting
  solid.file("art/in/rock.glb", only="Stone")   a .glb or .fbx in the worktree, or the faces of one material of it
Work: .cut(b, ...) .join(b, ...) .keep(b, ...)   out of it, one body with it, only what both hold
  .add(b, ...)   beside it, as they are, no cut where they meet: beads, links, ornament; quick for dozens
  .bevel(r, seg=2, sharp=35, within=[corner, corner])   outward edges, after any cut
  .thicken(t)   a sheet gets thickness; a closed body gets walls t thick     .smooth(steps=1, sharp=180)
  .fewer(tris=N) or .fewer(error=metres)     .dense(edge)   split, so that a bend or rough has points to move
  .bend(90, axis="x", start, end)   along x, up in z     .twist(deg, axis="z")   .taper(k, axis="z")
  .rough(amount, size, seed=1)   lumps, for what is seen from afar     .move(at, rot, scale)   .mirror("x")
More: copies, sweeps, rope, chain, bolts, gears, text, panels, melting, wrapping, remeshing, mending: art_spec("modelling")
  .weather("stone") .worn() .chips() .snap() .drips() .push(field) ...   sculpting: art_spec("sculpt")
a.add(solid, mat, at, rot, inside="Pine")   inside: the material of the faces a cut made.
a.ply(w, d, t, mat, bend=lambda x, y: z, k=.3)   pressed plywood with its plies at the edge.
a.spill("Blood", at=(x, y, z), runs=5, wide=.025, long=1, pool=1, seed=1)   something wet let go there on what the asset has so far: fills the hollow, runs down, pools. "Blood": tex.like("blood")
a.done(lods="auto")   sparser versions, written as SM_X_LOD1.glb ...; lods=[.5, .2] says how sparse
a.done(shatter=shatter(8, seed=1, along=None, mat="Fracture"))   also broken into 8 pieces that fit together.
```
a = Asset("SM_Crate")
body = solid.box((.6, .4, .3), at=(0, 0, .15)).cut(solid.box((.54, .34, .3), at=(0, 0, .19)))
body = body.cut(solid.cyl(.05, 1, at=(0, 0, .2), rot=(0, 90, 0))).bevel(.004)
a.add(body, "Pine", inside="PineCut")
a.done(lods=[.5], shatter=shatter(6))
```"#;

/// What a prop seen close is made with.
const SCULPT: &str = r#"A prop a player walks up to is a shape, sculpted, then painted. Three lines do it, and no Blender:
```
a = Asset("SM_Block")
a.add(solid.box((1, .5, .5)).weather("stone", age=.6, seed=5), "Stone")
a.texture({"Stone": tex.like("limestone")}).done()
```
The sculpted body has a million triangles. done() keeps it, thins a copy for the game and bakes all of it, colour, normals, shade
and marks, into that copy's pictures (their size too is chosen: a block of 1 m gets 2048). A few seconds a prop; colours after that are quick.

solid.weather("stone" | "wood" | "metal" | "clay", age=.6, seed=1, scale=1, grain=None)   all that years do, in the right order
Or piece by piece; every size is metres and suits the body when left out:
  .worn(r, uneven=.7)          outward edges worn round, here more and there less
  .chips(n, size)              pieces broken off edges and corners; size: how deep the deepest is
  .snap(at, way, rough, grain) all past a rough plane at `at` broken off; grain="x": in splinters along x (a plank, a beam)
  .drips(n=14, r, long=.7, pool=0)   runs down from its top edges, and the puddle it stands in, `pool` wide: wax, slime, tar
  .tooled(deep, wide)  .pits(size, deep, share=.4)  .cracks(size, deep, share=.4, grain)  .dents(size, deep, share=.35)  .burst(open=95, petals=7, start=.35) a drum blown open from within: lid gone, side torn into strips
  .push(field, low=, edge=, broken=, run=)   the surface moved out by any tex field, metres; a second field marks where
  .mark("low", field)          a mark alone. seed= and fine= (metres between points) go with all of them
Order: cut and join first, worn, chips, snap, drips, then push and pits. A cut after sculpting leaves a sharp new edge.
Marks: broken (fresh break) edge (rubbed) low (pit, crack, tool mark) run (melted), 0 to 1. Every ready material reads them;
your own coats do with tex.mark("low").

  cross = tex.stamp((0, 0, .5), .09, "cross", soft=.004)
  slab.push(-.0045 * cross, low=cross)                                    # carved in, dirt lies in it
  solid.box((1.7, .17, .045)).weather("wood", grain="x").snap((.6, 0, 0), (1, .2, 0), grain="x")
  solid.lathe(candle, seg=96).worn(.0015).drips(n=16, r=.004, pool=.02)

Triangles: done(tris=N) for all that is sculpted, .fewer(tris=N) on one solid. Left out: about 40,000, more for what is larger
than a man, fewer when its shape needs no more. In the hand or in a close shot 40,000 to 60,000; in a room 10,000 to 20,000;
from afar 2,000, or lods=[.4, .1]. With Unreal's Nanite do not save: tris=200000, no lods.
Round things that are not sculpted: seg=48 to 96 in close view, 24 in a room. The build says `coarse` (its sides show at the size its pictures are made for), `untouched` and `unbaked`.
Worked examples (block, altar, candles, sword, bench, iron door, pot): crates/relay-art/recipes/sculpt.star."#;

/// Strands.
const HAIR: &str = r##"f.hair(cut, color, long=1, thick=1, beard=0, ...) on a human() body; f.groom(kind, color, ...) the same on any head, for a second
colour or place, and for all that is no head of hair. Tens of thousands of strands grown from some hundred guides. A picture
near enough draws the strands; one from afar, a .glb and Unreal have strips cut from them, with a baked picture, a cap under them and lods.
Cuts: buzz crop short tousled swept slick curly afro bob shoulder ringlets long wavy wet bun ponytail pigtails braid braids
  dreads cornrows mohawk (bald). Others, by groom(): brows lashes beard moustache goatee stubble fur (fur wants on="Collar").
Colour, the second word: "#hex", or a name, truer than a colour picked from a photo, which has the lamp's in it: black, dark brown,
  brown, chestnut, light brown, dark blonde, blonde, light blonde, platinum, strawberry, ginger, red, auburn, dark grey, grey, silver,
  white, pink, purple, blue, teal, green; salt and pepper is dark with much white in it. tex.body(hair=, brows=) knows them too. tip=, root=;
  streaks=("#hex", .2) that share of locks; gray 0 to 1; glow=("#hex", 1); vary=.25; wet, shine.
  It wins over tex.body(f, hair=...), which it has when no colour is said; brows and beard follow. Said before f.texture(tex.body(f)) the scalp is painted
  to go with it. tex.body(f, stubble=.5) grows stubble too.
Shape, over what the cut has: length metres, thick times; part -1 right to 1 left; back, wave, curl, clump, frizz, layers, wisps
  (locks in the face), stand (the front up), fringe, under (ends turned in) 0 to 1; cut="ear|jaw|chin|neck|shoulder|chest" or
  metres below the middle of the head; high how far it stands off, metres; knot, tied: how much higher, how much of it is tied.
where=["top", "sides", "back", "front", "nape", "left", "right"]: two grooms on one head, braids at the left, waves elsewhere.
lines=[[(x, y, z), ...], ...], reach=.025: goes by lines you draw, each from its root.
It lies on shoulders and clothes, and under a hat put on before it. wind=(4, 0, 0) metres a second blows it, float=True as under water.
swing=0..2, bones=N: what hangs swings in every clip, on bones of its own, and wind and water play with it in one that stands still.
  swing=False: stiff. Lashes, brows and beards go with the face's shapes.
In a game: tris=N for its strips (long 36000, wavy or curly 46000, short 24000, beard 8000, brows 1000); done() makes them again for its two lods. render of
  {"of": "SK_X", "cards": true} shows that version from near, too.
f.hair("short", solid=True): thick locks as a plain mesh, some hundred triangles; a toon has that.
f.hair("ringlets", "dark blonde", root="brown")
f.hair("long", "#2f7f8c", length=.9, tip="#7ff0f0", glow=("#40e0ff", .3), wind=(4, 2, 0))
f.groom("cornrows", "#2c1a10", where="left"); f.groom("wavy", "#8a5a34", where=["right", "top"], tip="#d8b98a")
f.groom("fur", "#6b5a48", on="Collar", length=.03)"##;

/// Bodies on bones.
const FIGURES: &str = r##"A Figure is a mesh on bones with its clips. It faces -Y, +Z up, its left is +X, feet on z = 0.
f = Figure("SK_Guard")
f.skeleton("biped"|"giant"|"quadruped", height=1.8, legs=1, arms=1, width=1, head=1, neck=1, length=1, fingers=True, tail=0)
  legs, arms, width ... are shares of the usual. Biped bones are Unreal's: root pelvis spine_01..05 neck_01 neck_02 head
  clavicle_l upperarm_l lowerarm_l hand_l thumb|index|middle|ring|pinky_01..03_l thigh_l calf_l foot_l ball_l, and _r.
  Quadruped: root pelvis spine_01..03 neck_01 neck_02 head jaw scapula_l foreleg_upper_l foreleg_lower_l forefoot_l
  foretoe_l thigh_l calf_l foot_l ball_l tail_01... (art_rig with tree=true gives every bone's place)
f.bone(name, parent, at, rot)      any bone: doors, levers, lids, ears; the first is the root, at the origin. at is from the origin too; "arm+0,0,.3" is from a bone
f.socket("grip_r", "hand_r", at=(x, y, z) from the bone, rot)   where a game hangs things
f.base("art/in/body.glb", drop=["Hat"], clips=True, turn=0, scale=1)   start from a .glb or .fbx instead of a skeleton
A place is a point, a bone's name, or a bone and how far from it as the body stands: "head+0,-0.1,0.05" goes and turns with the bone.
  In clips, pictures and effects "middle_01_l^0,0,.15" is that far off in the world's axes however the hand turns: over an open palm.

A person ready made, skeleton and skin; then dress, paint and move it:
f.human(kind="human", height, masc=.5, muscle=.5, weight=.5, age=30, legs, arms, shoulders, hips, head, neck, hands, feet,
  face="", seed=0, tris=40000, brows=True)     kind: human child elf dwarf goblin orc ogre troll giant toon, each with its own usual
  masc muscle weight 0 to 1 (0 a woman's frame, 1 a man's), age in years, legs to feet shares of the usual.
  tris is all of it with eyes, teeth, brows and lashes, 4000 at least; the hair of its head has its own.
  face: a few words, "old, very gaunt, broken nose": young middle-aged old, soft round gaunt broad narrow bony strong noble rugged delicate stern tired,
  square jaw, weak chin, high cheekbones, heavy brow, big hooked snub flat nose, hooded deep-set wide-set eyes, full thin lips,
  african east asian south asian middle eastern european polynesian native american. slightly, rather, very before any.
  seed=1, 2, 3 ...: somebody else each time, words and sliders on top.
  Or sliders -1 to 1, {"words": "old", "nose_long": .3}: skull forehead brow eye_size eye_open eye_wide eye_tilt eye_deep lids nose_long nose_wide nose_bridge
  nose_tip cheekbones cheeks mouth_wide lips mouth_out jaw_wide jaw_long chin ears ears_out ears_point
  eye_fold (no crease in the lid) nose_bend face_wide profile (1 comes forward in the middle, -1 at brow and chin) uneven (0 as people are, -1 both sides alike)
  skull_long crown temples brow_high jaw_angle (1 low and square) chin_wide chin_long nose_root nose_ridge nose_ball nostrils lip_upper mouth_curve philtrum
  Materials Skin (body) Head Eye Teeth Mouth Hair; tex.body(f) paints them all, art_spec("textures").
  cap() and egg() melt more into it (both=True, or at x = 0): horns, a tail, a hump.
  weight goes on past 1 to 2: flesh that hangs. f.fat(at="all", much=1, sag=.5, folds, wide, drop) lays it where you say, in rolls with
  creases under them: belly waist chest back chins jowls neck hump shoulders arms forearms seat hips thighs knees ankles cheeks brow,
  a list of them, or one lobe at "spine_04:.5@140" (wide and drop in metres). much 0 to 2, folds: how many rolls. Its arms keep off it in clips.
f.skin(age=62)     what a skin has on it, painted by texture(): human() has pores, lines and veins of its age unasked; pores wrinkles
  veins (1 is usual) turn them. More: f.skin("warts", at="back", much=.5), or a list of kinds (stain() too). Many over a place: freckles moles spots warts pits
  boils sores bumps blotches pale bruises wrinkles veins sag stretchmarks cords pores. One at a place: scar cut stitches (long=.07,
  turn=degrees from across), drawn (skin pulled tight round a hole size= wide). size, reach, long in metres. at: a word (hands knees brow
  cheeks neck back belly ... all) or "bone:share@degrees" with reach=. Any body does: on a file's, on=["its skin material"].
f.stain("blood", at=["face", "chest"], much=.6)     what lies on it, skin and clothes, one call over another: blood spatter runs smear soaked
  wet sweat mud grime dust; dead: the skin itself grey, marbled and waxy. Places as skin()'s, reach= round one on a bone. dry=.35 from 0 fresh
  to 1, turn: the way it flew or was wiped, degrees from up; size 1; color= is any other liquid; on=["Shirt"] these materials alone. At a
  maw()'s place it is round its rim.
f.ink("skull", at="spine_05:.4@25", size=.13)     a drawing laid on the skin at a place, going with it. sun moon star eye skull serpent blades
  spiral wings flames tree cross; round the limb, size= its height: rings band zigzag wave thorns knot; an SVG path ("M0 0L..." filled), or
  text="...", font="serif" sans runes; round=True takes any of them round. kind="tattoo", or "brand" (raised scar), "paint". Face paint, by
  its features, no at=: half eyes stripes tears hand brow bone. turn= degrees as a clock's hand, color, much, worn=.25 (0 fresh 1 old),
  glow=, both=True, on="Shirt" on that instead. Fine lines want size=4096
Bodies that are no men (two whole ones: recipes/flesh.star): f.human(without=["head", "arms"]), or without="trunk": legs alone, spine_01 to 03 kept to hold what cap() and egg()
  put on them. On any skin, sewn into it or rising from it, painted by themselves (or name the material in texture(): Flesh Fang Eyeball Horn Bone):
  f.maw("spine_03:.35@0", teeth=26)   a mouth cut there with lip, gums, throat; as wide high deep as fits, or metres; a slit by high=,
    turn=90 stands it up; long bend uneven missing rows=1 are its teeth, tongue=metres, drawn=.6 how creased the skin round it is
  f.eye("spine_03:.9@70", size=.05, open=.75, sunk=.35, both=False)     with lids
  f.horn("temples", "horn", long, thick, bend=75, turn=0, lean, both=True)     horn spike claw tusk thorn; at brow temples crown (a pair), hands or feet (one
    on every finger or toe), or a place; bend 300 is a ring; turn: where it curves to, 0 up 180 down; to="spine_05:.5@180", many=9 a row
  f.crust(["shoulders", "forearms", "brow"], much=.5, spikes=.3)     cracked bone growing out of the skin and running out into it, each plate stiff
    as it bends; places as skin()'s, reach=.1 round one on a bone. "plates", "scutes" (small, close) or "knobs"; size across one, thick, long
    (the longest spike), color. From size=2048 on it is seen as it should
f.hair("short", "#4a3020", beard=.6)     thousands of strands, and light strips of them for a game: art_spec("hair") has 22 cuts,
  curls, wind, brows, lashes, beards, stubble, fur. Every person has brows and lashes.
f.beast(kind, height, bulk=.5, muscle=.5, age=.4, legs, neck, head, muzzle, ears, tail, claws, fur, horns, wings, hair="strands", tris=36000, seed=1)
  an animal or a monster ready made, in place of skeleton() and muscles: wolf dog cat (a great one) lion horse deer boar bear rat dragon; on two legs raptor wyvern. height: at the withers, in metres.
  bulk muscle age 0 to 1 (age 0 a young one); the rest shares of the kind's usual, 0 leaves out claws, fur, horns, wings.
  Bones as the quadruped's, with ear_l; a dragon's wing_01_l wing_02_l and fingers wing_a1_l .. wing_d2_l. Every gait of walk() works
  on it, and idle look strike("bite", "pounce", "claw") hurt fall gesture("roar", "howl", "sit", "lie", "sniff", "shake_off"); wings lie folded in them. Materials Skin Head Mouth Eye Teeth, and what it has of Claw Hoof Horn Membrane Whisker Fur (long coat) Hair
  (mane, tail); tex.body(f) paints them all, and once painted its coat grows as strands coloured
  as the paint, strips along them in a game where it is long (at most 50000 triangles, tris= says fewer), in the skin's own picture where it is short: f.groom("fur", length=, thick=, tris=) says how; f.groom("mane") the mane and tail alone. hair="solid" keeps locks of mesh. f.face("snarl"): blink jaw_open snarl ears_back sniff, blink_l. cap() and egg() melt more into it.
f.face("smile")     ready on it, no pulls: blink smile frown jaw_open pucker brow_up brow_down squint sneer; blink_l smile_r ...
f.twist(count=1, bend=True, fingers=False)     on any body with arms or legs: bones that keep them in shape, moved by the others in each clip.
  count in every forearm, upper arm and thigh share out its roll (lowerarm_twist_01_l); bend adds one at each elbow, knee,
  wrist, shoulder and hip (calf_half_l). 16 bones, or 22 with count=2. fingers=True: 24 more, at the knuckles (index_02_half_l), and a fist
  seen near is round. Say it again on a base() that came with them.
```
p = Figure("SK_Ranger")
p.human(masc=.2, muscle=.6, face={"nose_long": .3, "jaw_wide": -.2}, tris=16000)
p.hair("ponytail")
p.face("blink")
p.twist()
p.shoes("ankle", "Boot")
p.done(lods=[.4])
p.clip("Walk", loop=True).walk(1.4)
```

Skin grown over muscles that melt together; both=True adds the mirrored one, so make the left side only:
f.cap(a, b, r, r2=r, bone, melt=.02, mat="Skin", hollow=False, both=False)    a bar from place to place
f.egg(at, r or (x, y, z), rot, bone, melt, mat, hollow, both)     hollow=True melts it out of the body (eyes, a mouth)
  melt: how far round they run into each other; small for fingers (.006), large for hips (.05). A muscle moves with
  bone=, or the bone it starts from, so give a back several. Reach past a joint a little; thin gaps between parts melt shut.
f.grow(cell, soft=1, tris=14000)
Weights are automatic, sum to one, four bones at most a point.
f.add(solid, mat, at, rot, bone, both)     worn or held. at="grip_r": it rides that bone, made at the origin and set
  there, turned as the socket is, just as a game would hang it. At a point:
  it moves as the skin under it does (bone="body"); bone="hand_r" fixes it to one; bone="auto" takes the nearest bones
  Mounted on what is worn: at="spine_04:.5@0" (a bone, :how far along it, @degrees round it: 0 front, 90 outside, 180 behind)
  puts it on the outermost there, its z out of the surface and its y up; bend=True bends it to the surface, sink= sets it in.
  hide=True on a closed solid held by a bone (a helmet): the head and clothes inside it are left out.
  A medallion, a gem, a buckle, a badge: no offsets to guess. f.chain(at="spine_04@0") hangs from there too.
f.wear(mat, bones, out=.008, soft=2, hide=True)     clothes cut from the body's own skin with its weights. "upperarm" is
  both sides, "spine" the whole back, "calf:0.75" the first three quarters. For bodies of one skin, not dressed imports.
  Named Mail it ends in a row of rings (rings=False: not; under a whole suit of plates: only when rings=True).
  Quick and close as skin; for folds and looser cut, and on any body: f.add(cloth.wear("shirt", on=f), mat), art_spec("cloth")
f.hat(kind, mat, trim=, tall, brim, band, tilt, lean, swags=0, beads=, points, gems, gem=, front=, sides=, mats=)   made on this head: toque fez top brimmed
  witch beret beanie cap boater, of metal crown circlet; kerchief, tied behind. trim: its band, cords and edges; swags=6: strings of beads round it; front= and sides= kits:
  f.hat("toque", "Satin", trim="Red", beads="Gold", swags=6, front=forge.ornament("crest", size=.12), sides=forge.tassel(), mats={"Metal": "Bronze"})
f.shoes(kind, mat, trim, high, sole, heel, shape, platform, toe, long, loose, slouch, cuff, laces, straps, cap, lugs, stitch, mats={}, tuck, lift, hide, fine)
  a pair made on its own feet, sole and all: ankle riding combat shoe turnshoe sandal, and high-heeled pump bootie dress_boot
  thigh_boot wedge heeled_sandal (narrow straps over the toes and round the ankle, the foot bare; straps=2: over the toes alone;
  high=.7, straps=6: up the leg). Every word has its kind's usual. high: up the leg, 0 the ankle, 1 the knee, 1.5 half the thigh;
  toe: round almond pointed square; slouch 0 to 1; sole, heel, platform, cuff, loose, long in metres; shape, of a high heel:
  block stacked stiletto cone wedge; mats={"sole", "heel", "lining", "lace", "metal", "thread"}
  A heel more than 3.4 cm over sole and platform stands the foot up in any closed kind, and every clip made here walks so.
  The body is raised onto its soles; the floor stays z = 0. Give the height by heel=, never by turning foot bones.
  Trousers go into what is high and over what is low, added before or after, or say tuck=. Never wear() for footwear: that is a foot with toes, painted.
f.gloves(kind, mat, trim, cuff, flare, thick, fingers, straps, pads, stitch, mats={}, tuck, hide, fine)
  a pair on its hands: fitted fingerless work gauntlet mitten. cuff: up the arm in metres; fingers: share of them it covers.
  Say it before f.grip: hands close by the glove.
f.weights("art/in/body.glb")     weights copied from another body for what is added with no bone
f.face("blink", [(place, reach, (x, y, z)), ...], both)     a face shape: skin round a place pulled along
f.done(ao=.1, sharp=60, lods=[.4], tris=120000)   tris= at most so many for all of it, what it wears too (120000 for a person in clothes, unless said). done() alone gives lods=[.5, .2]; lods=[] none.
  With a texture(), armour and kits come out light and their fine shape is in the pictures; full=True keeps all of it
```
f = Figure("SK_Guard")
f.skeleton("biped", height=1.8, fingers=False)
f.socket("grip_r", "hand_r", at=(-.05, -.02, -.07), rot=(90, 0, 0))
for a, b, r, r2 in [("pelvis", "spine_02", .13, .125), ("spine_02", "spine_04", .125, .14), ("spine_04", "spine_05", .14, .14), ("neck_01", "head", .06, .055)]:
    f.cap(a, b, r, r2, melt=.05)
f.egg("head+0,-.01,.1", (.08, .1, .12), melt=.03)
for a, b, r, r2 in [("clavicle_l", "upperarm_l", .06, .06), ("upperarm_l", "lowerarm_l", .05, .04), ("lowerarm_l", "hand_l", .042, .03),
                    ("thigh_l", "calf_l", .085, .055), ("calf_l", "foot_l", .055, .036), ("foot_l+0,.02,-.05", "ball_l+0,-.05,.01", .035, .028)]:
    f.cap(a, b, r, r2, both=True, melt=.03)
f.egg("hand_l+.04,0,-.04", (.025, .045, .06), rot=(0, -45, 0), both=True)
f.grow(tris=9000)
f.wear("Wool", ["spine_02", "spine_03", "spine_04", "spine_05", "clavicle", "upperarm"])
f.wear("Denim", ["pelvis", "spine_01", "thigh", "calf:0.8"], out=.006)
f.add(solid.box((.03, .006, .7), at=(0, 0, .37), bev=.002), "Steel", at="grip_r")
f.done(lods=[.4])
w = f.clip("Walk", loop=True)
w.walk(1.4)
```
art_build checks it with its clips; art_film(rest=true) shows it standing, paint="weights" what moves with what.
art_export writes SK_Guard.glb with bones, weights, clips and face shapes. art_convert turns an .fbx into a .glb."##;

/// Moving bodies and things.
/// Plates, and the ornament on them or on anything.
const ARMOUR: &str = r##"Plates that fit the body they are made on, and ornament that fits what it is drawn on. Order matters: body, then
what is worn under, then armour, then cloth over it (cloth.tabard(.8, on=f) falls on the plates).
```
f = Figure("SK_Knight")
f.human(height=1.8)
f.wear("Mail", ["spine", "pelvis", "clavicle", "upperarm", "lowerarm", "neck", "thigh", "calf"], out=.004)
f.armor("full", "Plate", trim="Gold")
f.helmet("armet", "Plate", trim="Gold")
f.texture(tex.body(f) | {"Mail": tex.like("mail"), "Strap": tex.like("leather"), "Gold": tex.like("gold"),
  "Plate": tex.like("steel").add(tex.engrave(border=["line", "beads"], size=.08, line=.0035))}, size=2048)
f.done(tris=120000)
```
f.armor(pieces, mat, trim=mat, strap="Strap", without=, thick, rim, out, stiff, keel, flutes, flute, rivets, head, border, step, roped, cusp,
  straps, under, fine, hide)   sets: full torso arms legs light. Pieces: gorget breastplate backplate plackart faulds belt tasset rerebrace
  vambrace couter pauldron gauntlet fingers cuisse greave poleyn sabaton helm mask; _l or _r is one side. Trim: rolled edges, rivets, buckles.
  Of a piece in lames the great one and the outermost have a trimmed edge, the rest a plain one; every=True: all.
  Lames slide on bones of their own; faulds and tassets hang and lift off the thigh, in every clip, no further than it goes: a finding "plate"
  names one that stands up by itself or bends, and when. Leather straps with buckles close
  what is open (straps=False: none); a belt is one all round, its buckle in front. Bare hands and feet get leather gloves and shoes under gauntlets and sabatons (under=False: not).
f.helmet(kind, mat, trim=, open=0, border, roped, rivets, thick, rim)   on this head: armet (bevor, visor) bascinet (pointed, snouted visor)
  sallet (tail, half visor) barbute (one piece, open in a T) great. open=40: visor up; c.key(t, "visor", (-40, 0, 0)) turns it in a clip.
f.plate("breastplate", mat, trim=, keel=.02, ...)   one piece with any word said again
f.plate("Guard_l", mat, along=["lowerarm_l", "hand_l"], over="lowerarm_l", hold="lowerarm_l", both=True, ...)   one of your own:
  along: places its line runs through, inside the limb, upper end first: "bone", "bone:0.4" (that far along it), "bone+x,y,z".
    One place alone is the middle of a ball (a helm), up= its pole. over: bones whose skin it goes over. above: plates under it.
  hold: a bone, {bone: share}, or (first lame's, last lame's). Lames never bend; each hangs by its own share.
  face=(x, y, z) the way its middle looks   arc=180 degrees round (360 meets itself)   reach=(0, 1) shares of the line it covers,
    past 0 or 1 too; on a ball degrees from the pole   out=.008 off the SKIN, not the cloth: over clothes add theirs (f.wear(out=) and thickness)   thick=.0022   rim=.003 rolled edge (0 for none)
  border=.01 a band along its edges beaten down by step=.0012 (ornament keeps to it)   roped=.35 its rolled edge twisted
  cusp=.005 a point in the middle of each lame's edge   wing=(taller, broader, out) its outer side fans, as at a knee
  lames=4, lap=.25 of each under the one above   yoke=.5 the last of them so much of the whole: a collar's, that rests on the shoulders
  cap=80 its upper end so many degrees of a ball about the first place of its line, under the plate before it (reach from below 0)
  hang=True on straps from its upper edge: plumb, and up as far as the leg under it needs   straps=2 close its open side   head="rose" rivets
  outline, middle to side: top=[..] metres higher, low=[..] lower; upper end to lower: wide=[..] shares of arc; round=.012 corners
  stiff=.6 (0 follows the skin, 1 spans every hollow)   keel=.01 ridge   flutes=7, flute=.003   flare=(upper, lower)   bulge=.02, full=.7 a swell and where
    down it that is fullest
  lames=4, lap=.25   rivets=3   holes=[(across -1..1, down 0..1, half, half)]   fine=.018 triangles' sides   hide=True skin under it
The clip check "poke" names the plate and what came through it. Several plates cross at a joint: more out= on the outer, or lames.

Tailoring: what makes a suit look made.
f.wear(name, bones, folds=1, fabric="cotton", seams=, crease=, fine=1)   folds: 0 to 3, creases where it bends and hangs, worked out from
  how far each joint goes, into its normal map. fine=1 cuts its triangles in four once so the broad ones show in its outline too; 0
  keeps the game's mesh as light as without. fabric as cloth.*: leather creases broad, silk fine.
  crease=.02 their width, when the fabric's is not wanted. seams=f.seams("princess", "sleeve") hold it: it puckers beside them.
  pulls=f.line([..], both=True): drawn tight along these, a crease down each from where it is held (an armpit, a clasp) to where it is lost.
f.panel(name, mat, outline, trim=, layers=1, step=.012, thick=.0025, rim=.004, out=, inset=, both=, stiff=.5)   a raised piece inside a
  closed line of places, "bone:along@degrees from the front", "!" after one for a sharp corner; layers lays smaller ones on it, step in.
  Two rings, f.ring("lowerarm_l:.6") + f.ring("lowerarm_l:.9"), are a band all the way round. rim: a rolled edge of trim.
f.cord(mat, lines, wide=.005, high=, both=)   raised piping: f.seams(..), f.line(..), f.ring(..) or places
  f.panel("Bodice", "White", ["spine_04@0!", "spine_03:.5@50", "spine_01@52", "pelvis:-.9@0!", "spine_01@-52", "spine_03:.5@-50"],
    trim="Gold", layers=2)
Each lies on what was put on before it: after wear(), before what hangs over it. on="Helm": on that solid (held by a bone), not the body.

tex.suit(f, light="#e4dccb", dark="#232327", light_on="usual", thorns=1, ribs=1, studs=1, fade=0, edge=.0012, trim=, like="rubber", wear=.3, seed)
  a close suit of two tones: light pieces cut into the dark by flowing lines with thorns, the same on both sides, on any human(); painted and in relief.
  f.wear("Suit", ["neck_01:.6", "spine", "pelvis", "clavicle", "upperarm", "lowerarm", "thigh", "calf:.92"], out=.0015); f.texture(tex.body(f) | {"Suit": tex.suit(f)}, size=4096)
  light_on: "usual" (chest back forearms legs) "all", names of these, shoulders knees shins thighs hips, or closed lines f.line([..]) of your own
  ribs= studs= beside the cut, 0 to 2   fade=.05: metres over which the light goes out before hand and foot   trim: a metal cord in the cut
  like: rubber knit leather scales metal

Ornament. It finds each panel by itself (a plate, a cloth's piece, a flat face), mirrors it left to right, borders it.
tex.engrave(family="acanthus", how="etched", metal="gold")   layers for .add() on any material. In ranks: the greatest panels get a field with a
  medallion and two bands, long ones a band down their ridge, small ones a border, and the metal between stays plain.
  Of armour in lames the great plate and the outermost lame have a border, and one has the medallion; every=True: a border on all.
  A blade, and all that is long and draws in to one end, has a field by its guard that runs out to a point.
  family: acanthus sun lily rose knot star moon cross   metal: gold silver bronze brass copper steel iron "#hex"
  how: etched (its ground sunk and matted, deep=.0003; the drawing stands level with the plate) raised cut (grooves in the metal itself, black in the bottom; metal= lines them)
    inlaid (flush) pierced (through: the material is a mask)
tex.engrave(fill="filigree", border=[], centre=None, size=.08, line=.002, wide=.014, gap, round, high=.5, seed, rise=.0006, rough, shade, glow)
  the same on every panel: what is said here goes over all of it, but on a blade it keeps to the field by the guard, and of line + beads small plates have the line (every=True: all)
  fill: filigree vine scales lattice rays knot damask flutes plain    centre: sun rose cross star lily eye moon knot
  border, outside in: line beads rope key wave vine knot leaves chevron lozenge arches runes dots
  at=(x, y, z), across=.1   one medallion there    along=[points], wide=   a band along a line
tex.ornament(same, what="mask"|"crest"|"off"|"ground")   the same as a number, for your own layers, glow or sculpt()
Lines on a body: a suit's seams in gold, a hood's edge, a tattoo. They lie on the material that asks, under what is over it.
tex.inlay(lines, wide=.0035, metal="gold", rise, sunk=False, double=, rough, shade, glow)   a bead of metal; sunk: a groove
  "Suit": tex.like("porcelain", dirt=.1, wear=0).add(tex.inlay(f.seams("suit"), wide=.003))
f.seams(names...)   on both sides: suit bodice sleeves legs head, or centre_front centre_back princess princess_back side yoke
  bust chevron basque waist belt hips neck collar armhole sleeve forearm elbow cuff wrist thigh stocking knee kneecap shin calf
  ankle hood face crown ears cheeks brow
f.line(["spine_05@50", "spine_02@34!", "pelvis+0,0,-.05@10"], both=True)   your own: bone, :how far along it, @degrees round it; "!" a corner
  (0 front, 90 outside, 180 behind, less than 0 inside)    f.ring("calf_l:.3", tilt=.02, turn=0, both=True)   right round
  All of them go wherever a line does: tex.line, tex.seam, tex.stitch, tex.engrave(along=). + joins them.
solid.openwork(across or outline, t, hole=, border=["line"], size, line, tris=48000)   cut right through: a halo, a grille, a crown band
  halo = solid.openwork(.5, .006, hole=.36, border=["line"], size=.05, line=.003, rot=(90, 0, 0)); f.add(halo, "Gold", at="head+0,.1,.12")
A line needs two pixels: finer than line=.0035 on a whole body needs size=4096; the build's notes say when it is too fine."##;

const CLIPS: &str = r#"c = f.clip(name, seconds, fps=30, loop=False)     with no seconds it is as long as the walk or clip it starts with.
What is done to a clip is done in the order written, each on what is there so far.
Turns are degrees from rest about the MODEL's axes (X its left, -Y ahead, +Z up), the same for every bone and rig:
  +X  the back leans forward; a hanging arm or leg swings BACK (thigh forward -X, knee bends calf +X, elbow -X)
  +Y  the left arm goes down, the right arm up (arms rest at 45 degrees: 38 hangs the left one, -38 the right)
  +Z  turns to its own left
c.key(t, bone, rot, at, ease="smooth", add=False, both=False)     both: mirrored on the other side; at: moved, metres
c.keys(bone, [(t, rot), (t, rot, "stop")], add, both)     c.pose(t, {bone: rot, ...}, ease, add, both)
  ease: smooth through, stop (settles), linear, hold, in, out. add=True puts it on top of what the clip does.
c.face("blink", [(0, 0), (.1, 1), (.2, 0)])
Blows, idles, jumps, falls, gestures, faces, hands that take things, polish are one line each: art_spec("acting"). Stairs, ladders,
ledges, swimming, flying: art_spec("moving").
c.walk(speed, cycles=1, stand, lift, bob, sway, twist, swing, lean, narrow, crouch=0, legs={foot: when}, travel=False)
  walk or run on two or four legs at metres a second: the rest suits the body. Feet are planned first and never slide.
  A person's hips drop and turn, the chest goes against them, hands hang half open; from a jog up it leans from the ankles, elbows bent square,
  fists loose, and flies: more of it all the faster. Nothing has to be said. lift= bob= sway= (metres), twist= swing= lean= (degrees) say otherwise.
  style="old": how it carries itself, and the same word in idle() and every act (art_spec("acting"), Styles). Two of them mix: .blend("Walk", "Drunk", .5)
  On the spot for a game that moves the body at that speed; travel=True goes over the ground.
  turn=60: round a curve, degrees to its left in the whole clip, leaning into it; the game turns it by turn_rate too.
  path=[(0, -2), (2, -4)]: over the ground through these points. start="Idle", stop="Idle": from and to how that clip begins (True: just standing); a start ends where the plain walk begins.
  slope=15: up a hill, (0, 15) along its side. over=True: over what scene() holds, feet on it.
c.turn(90, stand="Idle")   turned on the spot in steps, degrees to its left; the root turns with it
c.reach(bone, to, pole, start, end, fade=.15, rot | palm="up"|"down"|"in"|"front", fingers= (as the forearm comes), chain)   a hand or foot at a place, or along [(t, place), ...]; the elbow
  or knee points at pole. A place may be a bone, so a hand can hold a prop. Out of reach is a finding, not a stretch.
  body=True: where the arm is too short the rest helps (leans, crouches, turns), feet held
c.aim("head", place, start, end, most=70)     its front turned at a place
c.plant(["foot_l"], start, end)     held where they are; c.plant() with no bones puts every standing foot down for good
c.go("kneel")  c.go("stand")     down and up again, one call after another one performance: "kneel" (knees=1: on one), "heels"
  (back on them), "sit" (on what scene() has behind it, a step or two off at most, or on=.45 high; else the floor), "fours", "crawl" (speed=.5, cycles=2),
  "belly" (flat along the floor on elbows and knees, speed=.3, cycles=2), "lie" (back=True: on its back), "stand". A clip with
  loop=True that ends in "crawl" or "belly" is only the crawling, on its spot, as a looped walk is. The weight goes over
  what carries it first, hands help (hands=False: they hang), a giant takes its time. seconds=, hold= (how long it then stays,
  breathing), knee="r" (down first, up last), start="Idle". It goes on from a walk that stops: w.walk(1.2, path=[(0, -2)], stop=True); w.go("kneel")
c.scene({"altar": solid.box(...), "bench": "art/bench.glb"}, floor=0)     what stands round it in this clip, where it stands in the
  figure's space: reached over, touched, never passed through, seen in art_film and art_render, left out of files. Say it first
c.touch()     every hand, knee, elbow, seat, back and foot that rests on the floor or the scene put ON it: its skin on the surface,
  nothing sliding, fingers flat, the body making up the difference. For motion brought in, right after c.use(..., feet=False) and
  c.clean(). c.touch(["hands"], start=1, end=3) names what rests when: feet knees hands elbows seat back head, or hand_l. After a
  reach() to a table it lays the palm down
c.expect("hand_r", near="grip_r", within=.03, start, end)   what the finished clip must keep, checked with its findings;
  or still=True, above=z, below=z. Moves nothing: a miss is an `expect` finding with how far and when
c.use("art/in/run.fbx", clip="Run", map={theirs: ours}, feet=True)     another body's clip moved onto this one: turns by
  bone, its way over the ground by leg length, feet put down where they stood. c.use(clip="Open"): one of its own
c.clean(jitter=1, pops=True, feet=True, loop, drift=False, thin)   motion capture put right: leaps mended, shaking smoothed but
  blows kept, the floor found, feet that stand held on it. Clean the take on its own body, or right after c.use(..., feet=False).
  loop=(.8, 1.4): the best loop so many seconds long cut out, on the spot; drift=True: a wander taken out of a clip that means to
  stay; thin=.001: keys left out where nothing moves by more than that
c.layer("Wave", ["clavicle_r"], weight=1, start=0, fade=.2, add=False)     an earlier clip on those bones and below
c.spring("tail_01", stiff=150, damp=8, heavy=0)     it and what hangs on it follow late: tails, ears, straps
c.loop(blend=.25)  c.speed(1.5)  c.trim(a, b)  c.reverse()  c.mirror()
c.root_motion()   the way the pelvis goes is given to the root, for a game that moves by it.  c.in_place() takes it out.
  turn=True on either: the way the body faces too
```
d = Figure("SK_Door")
d.bone("root")
d.bone("hinge", "root", at=(-.45, 0, 0))
d.bone("handle", "hinge", at=(.38, 0, 1))
d.add(solid.box((.9, .04, 2), at=(0, 0, 1), bev=.003), "Oak", bone="hinge")
d.add(solid.box((.12, .02, .02), at=(-.05, -.05, 0)).join(solid.cyl(.012, .09, rot=(90, 0, 0))), "Brass", at="handle")
d.done()
o = d.clip("Open", 1.2)
o.keys("handle", [(0, (0, 0, 0)), (.18, (0, 40, 0), "stop"), (.5, (0, 0, 0))])
o.keys("hinge", [(.2, (0, 0, 0), "stop"), (1.2, (0, 0, 90), "stop")])
d.clip("Close").use(clip="Open").reverse()

p = Figure("SK_Pal")
p.human(tris=6000)
v = p.clip("Wave", 1.4)
v.keys("upperarm_r", [(0, (0, -38, 0)), (.5, (0, 60, 0)), (.9, (0, 60, 0)), (1.4, (0, -38, 0))])
v.keys("lowerarm_r", [(0, (0, 0, 0)), (.5, (0, 55, 0)), (.7, (0, 25, 0)), (.9, (0, 55, 0)), (1.4, (0, 0, 0))])
w = p.clip("WalkWave", loop=True)
w.walk(1.4, cycles=2)
w.layer("Wave", ["clavicle_r"], start=.3)
l = p.clip("Press", 1.2)
l.pose(0, {"upperarm_l": (0, 38, 0)}, both=True)
l.reach("hand_r", (-.15, -.4, 1.15), pole=(-.6, .3, .9), start=.2, end=1, fade=.3)
l.aim("head", (-.15, -.4, 1.15), start=.2, end=1)
l.plant(["foot_l", "foot_r"])
s = p.clip("Rest")
s.scene({"bench": solid.box((1, .4, .5), at=(0, .4, .25))})
s.go("sit", hold=.5)
s.go("stand")
```
Loop: art_build measures every clip: feet that slide, sink or never stand, joints that jump, stretch or bend backwards,
hands in the body, hands, knees or a seat in, over or sliding on what they rest on (touch), a loop that does not meet, a reach that fell short. Fix those by their time and bone. Then one
art_film(path, figure, clip) and look: numbers do not see a stiff or odd pose. It is a strip in clay: frames or times, between=[a, b],
views=["front", "side"], trails=["hand_r"], follow for clips that travel, paint="weights", out="x.png". Painted and lit: art_render, sheet or video.
art_rig(path, figure, clip, bones, times) says where bones are; contacts=[{"a": "hand_r", "b": "handle", "within": .02,
"from": .4, "to": 1}] whether a hand stays on something, `did` what was done, in numbers; its `recorded`, and `credits` of the figure: whose recorded movement it is, to be named in the credits of the game (CC BY 4.0). ground_speed: how fast the game moves the body."#;

/// Pictures on a model, by code.
const TEXTURES: &str = r##"Textures by code. No UVs to lay, no picture to draw: say what each material is.

a.texture(mats, size=2048, light=False, over=[], high=[], grain=1, ...)   # before .done(); f.texture(...) on a Figure
  mats: {"Name used in mat=": material}. A material is a ready one, a tex.layer, or a list of them.
  Every painted material becomes one, M_<Asset>, with one set of pictures. Those not named stay as they were.
  size 256 to 4096; left out, a sculpted prop's is chosen by how much of it there is. What is sculpted is baked by itself. light=True:
  bevels are baked, not in the mesh (a figure: the skin before it was thinned; human() from size=2048 bakes its muscles by itself,
  light=False does not). high=[solid | (solid, "Mat")]: detail baked on and not kept. cage: metres rays start out.
  over: layers over all of it. dense={"Mat": 2}: more pixels there. uv="keep": the file's own UVs.
  out="glb" (inside) | "png" (T_<Asset>_BC/_N/_ORM.png beside it) | "both" | "png16" (beside, normals in 16 bits)
  | "dds" (beside: BC7 and BC5 with smaller copies, for Godot); green="unreal" (down) | "godot" (up)
  for those beside it (a .glb's is always up). lightmap=True: a second UV set. margin: pixels between pieces.
  lods= and shatter= wear the same pictures.
  sets={"Head": ["Skin", "Eyes"], "Trim": {"mats": ["Trim"], "size": 512}}: those materials get pictures and a material
  of their own, M_<Asset>_Head: a face sharper than the body. One more draw each.

Ready, and good as they are: start here.
tex.like(name, color="#8a6b4f" (or "brown"), kind, wear=.4, dirt=.4, age=.4, moss, damp=0, rough, scale=1, seed=1, rust, heat=0, weave, boards)
  steel iron brass bronze copper gold rust paint(under="steel") wood leather cloth webbing silk satin clay ceramic porcelain lacquer wax bone plastic rubber
  limestone sandstone granite marble slate concrete plaster brick earth skin hair   (stone is limestone)
  bark leaf grass moss snow crystal rope land: for what art_spec("generators") grows   paper glass bread lava
  wool linen cotton denim canvas felt velvet knit suede chrome silver tin terracotta shingle asphalt cork soil too: the word for a
  stuff is the same here, in material(like=), fabric=, grain= and weave=
  Kinds: wood oak|pine|walnut|ash|mahogany|weathered (the first five are names too: "oak"); steel polished|plate (hammered all over;
  armour is by itself)|brushed|black|blued|browned|parkerized (a gun's: a thin dark skin that rubs through); weave plain|twill|denim|knit|wool|canvas|cotton|felt|velvet. brick lies in level rows round
  corners, towers and domes, 7.5 cm a row (scale=.5 on something small). wood runs along each piece, end grain only where one is
  sawn off, and a wide flat piece is of boards .16 m wide or as its grooves have them: boards=.1, 0 for one piece.
  Each has tone, shine and height from the block down to the grain, and finds by itself what is rubbed (wear), hidden (dirt),
  old (age: stains, streaks, patina, cracks) and what the shape was marked with (tex.mark). moss 0 to 1 on stone; damp 0 to 1 on
  anything: darker where it soaks in, level shining water in the hollows, runs and drops (glass and paint only get the water); rust on
  iron and as patina on copper, heat colours steel. A worn metal is dented on armour's plates, a dirty one dark in a ring round each rivet
  and along a rolled edge. .add(layer, ...) puts coats over it: small broken masks, a wide soft one buries the grain. seed= for each of several alike.
a.used(at, r=.04, much=1)   where it is handled, before .done(): a point, or points of a line (a grip, a rail, a step, where a strap rubs).
  Every material there wears first, as its stuff does: blueing and paint to the metal, wood dark and smooth. Kits of forge say so themselves.
tex.age(age=.5, wear=.4, dirt=.5, moss=0, damp=0, color): those years alone, as layers over a material of your own.
A human() body: f.texture(tex.body(f, skin="#c68a6b", eyes="#5d6b3f", hair="#3a2618", lips, brows, blush=.5, stubble=0,
  freckles=0, scalp, rough=.5, seed=1, under="#6b7078", top=True) | {"Boot": tex.like("leather")}): pores, lips, cheeks, brows, knuckles, nails, eyes and
  teeth where that body has them, more pixels on the head and eyes. It wears plain shorts and a top of colour `under`, no top
  under a shirt or dress put on before; top=False: a grown one's shorts alone. Any "#hex" skin does; 2048 for a face seen close.
A beast(): f.texture(tex.body(f, coat="bay", pattern, eyes, nose, mane, horn, marks=["blaze", "socks"], rough, seed=1), size=2048).
  coat: wolf grey black white tan; horse bay chestnut black grey palomino dun white; bear brown black grizzled white; dog fawn black brindle brown
  white; cat tawny tiger leopard panther snow; lion tawny white; boar brown black red; deer red grey spotted white; dragon wyvern red green black
  blue gold white; rat brown black grey white; raptor green sand grey red; or a "#hex" the rest is made from. pattern: plain stripes spots rosettes dapples patches brindle. marks: star blaze socks
  mask ridge. Hair lies the way it grows, scales are small round the joints; light shows through a wing (material("Membrane", ..) says otherwise).
Close up: each ready material lays a fine tile of its own over its pictures (scratches, pores, threads in true size, along the
  grain, each coat its own), here and in Unreal, gone from some 5 m off. So a thing seen at arm's length needs no more than some
  1000 to 2000 pixels a metre. grain= on a.texture: 0 or False none, up to 3 stronger. A coat of yours leaves the one under it, or names its own:
  tex.layer(grain="brushed" | ("oak", 1.5), larger | "none"). They are
  oak finewood pine weathered endgrain bark brushed polished matted forged cast tarnish rust verdigris mail leather suede
  linen cotton canvas twill denim wool felt satin velvet knit rope hair skin bone leaf moss limestone sandstone
  granite marble slate concrete plaster brick earth clay snow paint (brushed on) sprayed (blown on) machined (fine, metal off a machine) plastic rubber wax glaze dirt
Coats: tex.layer(color, rough, metal, height, mask, fill=0, glow, multiply=False, alpha, grain, level=0)   alpha: 0 cuts a hole
  glow is a colour too; in patches, hot coals: tex.layer(glow="#ff6a1a", mask=n("cells", .03, seed=2).step(.5, .8)), or a tex.ramp
  color "#hex" or tex.ramp(field, [colours]); the rest numbers or fields; height is metres (grain .00003, plank gap -.002);
  mask 0 to 1; fill=1 buries the height under it. What is not named stays as it was. level=.014: what is under it lies as even as
  what is 14 mm round it, hollows filled: water, wax, thick varnish (with grain="none" and rough=.05).
Fields (numbers over the surface; + - * and tex.min/tex.max join them, field.invert() is 1 - field):
  tex.noise(kind, size, rough, warp=0, stretch=1, octaves, seed=1, share=.5)  0 to 1, size in metres of its largest feature
    smooth fbm ridge cells cracks spots grit crystals veins | fibres wood rings knots (run along each part's grain) end (its sawn
    ends) | strokes (rubbed by hand, one way and then another) | scratches weave warp knit |
    bricks (metres in from the joint; level rows round the part; stretch = length, shift = row offset, -1 random) brick (a number for each); veins are 1 in
    their middle: .step(.9, .98) is a thin line, warp= folds them
    rough=.5 cloud, .65 to .8 stone, rust, dirt: with it (or warp= .2 to .8) fbm and ridge go down to the
    pixels, half of it over .5, a sixth over .66, one in forty over .82. ridge.step(.97, 1) is thin cracks, a wide step veins.
    grit: .step(.58, .85) the light ones, .step(.42, .18) the dark.
  tex.edge(w) worn edges  tex.cavity(w) corners  tex.ao(reach)  tex.thin(reach)
  tex.rim(w) the same to a hair: a line along the edge itself, .0005 to .002  tex.crease(w) along edges that lie in, for dirt
  tex.proud(size) outer corners alone, those a hand or holster so large meets first: tex.edge(.003) * tex.proud(.012)
  tex.raised(wide, by) tex.sunk(wide, by): by the height painted so far
  tex.axis("x"|"y"|"z"|"u"|"v") metres  tex.facing((0,0,1))  tex.toward(a, b) 0 to 1  tex.ball(at, r)  tex.room(a, b)
  tex.line(points, "off"|"side"|"along") metres from a line laid on the surface  tex.stitch(points)  tex.part()  tex.mark("broken"|"edge"|"low"|"run"|"use"|"beaten"; on land "rock"|"soil"|"flow"|"high"; "wind")
  tex.stamp(at, size, shape, up, ring=0): 1 inside a disc square diamond triangle hexagon star gear cross shield
    heart arrow chevron bolt, or your own outline
  .step(a, b) 0 at a, 1 at b (a may be larger)  .curve([(x, y), ...])  .wave(period)  .pow(n)  .invert()  .clamp(a, b)
tex.seam(points, thread="#b39a6b", rows=[-.006, .006]): layers for a sewn seam. Points near the surface, 2 to 5 cm apart.
tex.tile("T_Brick", material, size=1024, metres=1.0): a picture that repeats; every pattern is fitted to meet itself.
  out="png" | "png16" | "dds".

A hero prop of a stuff that is not in the list: three scales, then the shape's own story.
n = tex.noise
old_bell = [
    tex.layer(color=tex.ramp(n("fbm", .30, rough=.62, warp=.3) * .6 + n("fbm", .03, rough=.75, seed=2) * .6 - .1, ["#4a3a28", "#7d6242", "#a88a5c"]),
              rough=.45 + n("fbm", .06, rough=.65, seed=3) * .35, metal=1, height=n("fbm", .008, rough=.7, seed=4) * .0003),
    tex.layer(color="#2a251d", rough=.9, metal=0, mask=(tex.cavity(.02) + tex.mark("low") + n("fbm", .02, rough=.7, seed=5) - .5).step(.1, .8)),
    tex.layer(color="#cfae78", rough=.3, mask=tex.max(tex.edge(.006), tex.mark("edge")) * n("fbm", .02, rough=.7, seed=6).step(.35, .6)),
]
Poor: one fbm in soft wide patches, one number for rough, dirt that ignores the shape. Blobs from across the room or smooth
paint at zoom=8: a scale is missing. Dirt is dark brown, never black; the brightest stone is about #c8c0b0; metal is 0 or 1,
and rust, dirt and paint on it are 0.

a.texture({"Blade": tex.like("steel", wear=.6), "Grip": tex.like("leather", color="#40251a").add(
    tex.layer(color="#c8a040", metal=1, rough=.3, mask=tex.stamp((0, -.02, .1), .02, "star")))}, size=1024).done()

See it: art_view(recipe, "SM_X") lit; overlay= uv (red: overlaps) checker clay maps color normal orm ao rough metal height
edge glow. zoom=4, at=[x,y,z] to look close; a tile by its name.
Glow, veils, glass, skin, wax, lace, velvet, lacquer: material("Name", like="wax"), art_spec("materials").
Size: 500 to 1000 px_per_m for what is held or worn, 250 for furniture; walls and floors want a tile."##;

/// Finished pictures: every option `render(..)` has.
const RENDER: &str = r##"Finished pictures, path traced: icons, sprites, menu and promo art. In a recipe:
render("Hero", of="SM_Trophy", light="studio", size=1024, floor="shadow")   # then art_render(path, name="Hero")
or on the spot: art_render(path="art/home.star" | "x.glb" | "x.fbx", of=..., any option below).
What a call says goes over what the recipe's render says.

of        "SM_X", a figure, a file, or a list of them or of {"of","at","rot","scale","clip","time","mats","seen","figure","cards","rest"}.
          cards: true draws a figure's hair as the strips a game has, false by the strand; unsaid, by the strand where a picture is near enough to show one.
          From other recipes too: of=["art/room.star", {"of": "art/hero.star", "figure": "SK_Hero", "clip": "Idle", "time": 1.2, "at": (0, -1, 0)}]
          (a recipe alone: all it placed). yaw=, or rot=(x, y, z), in degrees. Left out: all that put(..) placed, or the only asset. seen=False: lights and shadows but no picture of it. rest=True lays an asset down on the side nearest to how
          rot turned it that it lies still on (a sword on its guard, pommel and blade); without it one that would fall over is said.
          What a clip's scene() has stands there in grey, unless the thing itself is in `of` there; scene=False: without.
mats      {"MatName" | "*": what}. what: "#hex", a stuff by name ("Gold", "FrostedGlass", "RedPlastic", "Walnut"), or
          {like, color, rough, metal, coat, coat_rough, glass, ior, depth, thin, emit, power, soft, shine, alpha, sheer, sheen, wear, dirt,
          color_map, normal_map, orm_map, emit_map, tile, uvscale}. Not said: read from the file, or guessed from the name (notes say so).
          Glass: {"glass":1,"color":"#dff5ee","depth":.6} has that colour through .6 m of it; "thin":True is a pane with no
          thickness. tile="T_Stone": a tex.tile of this recipe, at its own size; a color, like or rough beside it keeps only its
          bumps. Floors take it too. A hollow in glass is a body inside with {"glass":1,"ior":1}. soft: metres light goes under skin, wax, jade.
light     studio (default: dark round it, clean shines) product (white, soft) icon day sunset night soft (a window) even (from no side: sprites) hero forge moon crypt none,
          or {preset, power, turn}. A set stands round the camera and grows with the subject.
lights    up to 16, watts as in Blender: {"area":at,"to":at,"size":m|[w,h],"round":False,"power":W,"color":c}
          {"ball":at,"r":m} {"spot":at,"to":at,"angle":deg,"soft":0..1} {"sun":way to it,"angle":deg,"power":W/m2}. seen: in the picture too.
env       a colour, "sky.hdr" or .exr, {"file","turn","power"}, or {"top","horizon","ground","fall","windows":[{"way","full","end","color","power"}]}.
          With lights or env there is no set, unless light is said too.
camera    fitted to the subject. {turn=30, tilt=15, lens=85 mm, fill=.86, roll, fstop, focus:at} or {from:at, to:at}, or
          {on:"head"} | {on:"Hood"} | {on:"spine_04:.5@0", near:.15}: close on a bone (a head: level with its eyes), a material, a thing or a place, near: metres round it; or
          {flat:True, across: metres} with no perspective. "front" "side" "back" "top" are flat. turn 0 is the front (-Y).
          [{name:"whole", ..}, {name:"face", ..}]: a picture from each, <name>.face.png, of one scene built once.
size      1024 | [w, h].   sizes=[256,64]: smaller copies of the same picture.   bits=16.   out="a/b.png"
crop      [left, top, wide, high], pixels of size or shares of it: that part alone, zoom=3 times as fine, in a fraction of the time. Saved as
          <name>.crop.png. beside="refs/hero.png": the same part of a reference shown at its left. To check one detail at a time.
floor     "shadow" (only what falls on it) | colour or mat (paper curving up behind; a tile lies flat, a plain sheet of its tone behind it) | {shadow:0..1, color or mat, curve, z}
background "clear" (default, real alpha, glass too) | colour | "env"
tone      neutral (colours as given) | agx (film) | aces (the usual under a sky= and with a fire) | plain (Blender's Standard: strong gold and pink). exposure=stops, bloom=.3
          under a sky= the eye opens in a wood and closes on snow, by day more than at dusk (meter=0..1, 0 off; `metered` in the answer), and exposure= goes on top
mood haze fog smoke rays motes halo vignette grade: art_spec("atmosphere"). mood="saint" is a whole look in one word.
effects   orb beam lightning stream ring trail aura shield flame (candle lantern torch campfire brazier), lit into the picture: effects=[{"kind": "orb", "at": "hand_r"}]: art_spec("effects")
shutter   .5: blurred by what goes about while the lens is open, half a frame of 1/24 s here (.5 is film's, up to 4). What goes:
          a figure in its clip at its time; a thing with "speed": [x,y,z] m/s or "spin": [x,y,z] deg/s; a camera with "spin" deg/s
          round what it looks at, "pan": [right, up] deg/s or "speed".
draft     True: a look in a second (a whole place in some), 512 px, before the real one. After an edit to clothes it takes longer, and its cloth is coarser (`notes` says so). `time` in a slow one's answer says what it went on.
video     True | {seconds, fps=24, turn=360, clip}: an .mp4 (out="x.webm" for that) that goes round it or plays its clip, and a strip to look at.
sheet     {"turns": 8 | [degrees], "frames": 8, "clip": "Walk", "cols", "gap"}: a grid, a row a turn, all at one scale, with a
          .json of each frame's x, y, turn, time and the pivot. size is one cell's. Turntable: {"turns": 24}, one row with "cols": 24.
          "times": [0, .4, .75] in place of frames, or "moments": where it starts, strikes, lands, turns and ends, up to frames.
glow      True: what gives light also alone, beside the picture, to add on top in the game.
relief    True (green up: Godot, Unity) | "unreal": <name>.normal.png and .depth.png (white near) too, the subject's, for a 2D game's
          lights. With sheet and sizes as well. depth_span in the answer: metres from the camera to its nearest and farthest.
Slower and cleaner: noise=.02 (default .04), samples=1024 (256), seconds=60 (of drawing, 120 at most unless said; making the things
and a smoke's rise come on top, and 4 samples a pixel are never cut short). denoise=False leaves grain.
caustics=True: light gathered by glass, slow. depth=32: surfaces a path meets. exact=True: no light shared between pixels, 1 to 3 times slower, to check against.
The graphics card draws it where one can follow rays, the processor else: drawn_by in the answer says which, and why. gpu=False: the processor.
Of a figure only the clips the picture is of are made: none for one that stands. not_looked_at in the answer names the others: they are not judged, build does that.

The answer, read before looking: findings (what to change; none is good), noise, stopped_by (clean | samples | time),
subject {covers %, box, brightness, white % burnt out, black %}. Of a clip's strip or film findings has what build would refuse it for. A picture that stopped by time is not the same twice.
"##;

/// Cloth that falls, and clothes.
const CLOTH: &str = r#"cloth.* lets cloth fall and gives a solid: a.add(cloth, mat), or f.add(cloth, mat) on a Figure.
cloth.rect(w, h, lay=None)     lay: lambda u, v: (x, y, z), where the place u metres along and v up it starts; else flat above what it falls on
cloth.sheet(outer, holes, lay=None)   any 2D outline: a drape cut to a neckline, a pennant. lay narrower than it is cut: folds
cloth.curtain(w, h, span=w/2, folds=N)   w of cloth gathered into span along x, hung from the origin down h
cloth.pillow(w, h, fill=.8, pucker=.1)   cloth.cushion(w, d, h, r=.05, fill=1.12, pucker=.03)   pucker: seams drawn in
cloth.wear(kind, on=f)         shirt tshirt jacket coat vest dress trousers shorts skirt kilt cowl apron shawl neckcloth neckerchief (waistcoat bodice breeches gown greatcoat.. too). On a Figure or a solid.
    who wears it, in words: "officer's coat" "naval officer's coat" "soldier's coat": facings and cuffs of a second colour, lace, brass buttons, epaulettes or cords, belt, sash
    each alone, True, False or a colour: trim= (lace, or facings of a colour) epaulettes= sash= belted= laced= (a bodice, a gown) underskirt= braces= (trousers, over a shirt put on before)
      patched=   sleeve="rolled"|"long"|"short"|"none". Their stuffs are painted unless f.texture names them. A neckcloth goes on after the shirt, before the coat
    cowl: over the shoulders and arms as one, down to sleeve= along the arm; with hood="up" a hood and its cape
    apron: a bib on a strap round the neck, tied behind in a bow, gathered at the waist (skirt=.3, more cloth; fabric="leather" is flat), down to
      leg=; neck=-1 has no bib.   shawl: round the shoulders, a point behind (leg=, how low), its ends crossed on the breast. On over what is worn
cloth.cape(h, on=f)   cloth.tabard(h, on=f, w=.32, top="waist"|"chest", back=False)   cloth.veil(h, on=f)   over whatever is worn
    a leather tabard longer than .6 from the chest is cut as a smith's apron, as wide as he is, and tied (w= is not read; flare= or face= keeps it a hung piece)
cloth.scarf(h=.42, on=f, w=, folds=5)   a ring of cloth bunched up round the neck; round="spine_02", h=.2 is a sash; w: metres round it
cloth.hang(h, along=["upperarm_l+0,.03,.05", "neck_01+0,.09,0", ..], on=f, w=, flare=0, face=)   any other: a sash, a loincloth, a banner. On a Figure only: a tent is world.prop("tent").
    along: places its top goes through, "pelvis:.1@-46" too, brought out of the body if they are in it. w: more than the line stands in folds.
    face=(x, y, z): the side of the line it falls to. flare: how much wider at its foot, a share. pin="ends" holds the two corners alone.
  sleeve leg neck: how far along each it goes, 0 to 1 (a dress leg=.6, to the ankle .95)   skirt: one tube round both legs, wider by
      this a metre down (dress .3, skirt .35, coat .12)   open: gap of an open front, m
  fit="regular"|tight slim loose baggy   how it is cut; ease (room round the body, m), wide, long (slack, 1.1 = 10%) come with it
  folds=1   cloth to spare where arms and legs bend, for folds at elbow, armpit, knee, hem; 0 new and pressed, 2 rumpled
  torn=.5   hem and cuffs in rags, 0 to 1 (seed= other rags)
  hold: edges that stay ("neck", "waist")
  cuts=[("hem", (0, 0, .15), (0, 0, -1)), ("neck", at, way)]   where it ends, instead of a kind; at: a point or "bone+x,y,z"
    with a kind, each is instead of the kind's own there (a cuff: that of the arm it is on); the others stay
  a body with no head has its neckline at the foot of the neck, or where it ends: open, capped, or with no neck bone
  sewn on by itself: shirt collar cuffs placket and six small buttons; jacket collar cuffs band placket; coat collar lapels cuffs flapped pockets; trousers, shorts
    band, front and back pockets, fly, yoke, belt loops. One of them =False leaves it out, plain=True all but what is said
  collar cuffs band placket=True, or how wide, m: folded over, turned back, round the waist, down the front
  hood="up"|"down"   pockets="chest" or [chest hip front back cargo]   flaps=True on them   lapels=True on an open front   fly yoke loops=True
  pieces={"front": [(x, y), ..], "back", "sleeve", "hood"}   a piece's shape drawn, m, as it lies flat: up the body, down the arm
c.buttons(n=6, r=.0075)  c.belt(w=.036, t=.0035)  c.buckle(w=.036)  c.zip(w=.006)   of a garment c, added beside it; they move and swing with it
All take: fabric=cotton linen wool silk satin (smooth, heavy folds) denim twill knit velvet felt gauze canvas suede leather, stiff=1 heavy=1 (times that), t (thickness),
  on=[solids, figures] floor=0   what it falls on      at rot   where it starts; over the middle of `on` when left out
  pin="top"|"corners"|(x, y) on the flat cloth|(x, y, z)|[several]   slack=.1   sag between pins
  rumple=0..3 seed   laid untidily, a rect or sheet cut flat (no lay)   friction   wind=(x, y, z) m/s   gravity=1   time=4   layers=False   may pass through itself
  step   the grid, m: smaller is finer and slower      hem=.008      tris=N   thinned (garments: 14000; 0 keeps all)
c.cord(line, r)   the cord along a line, to add beside it: pillow "seam", rect "hem" "top", garment "neck" "hem" "cuff";
  or along one drawn on it as it was cut, [(x, y), ..] in its own metres, as lay= gets them
Lines of a rect: bottom right top left. UVs are the flat cloth in metres. sharp=80 in done() keeps folds smooth.
  bed = solid.box((1.2, 2, .42), at=(0, 0, .25), bev=.05, seg=4)
  a.add(cloth.rect(1.7, 1.5, fabric="wool", rumple=1.2, at=(0, -.25, .47), on=[bed], floor=0), "Wool")
  a.add(cloth.rect(1.6, 1.2, fabric="canvas", pin="corners", slack=.08, at=(0, 0, 2)), "Tarp")
  s = cloth.wear("shirt", on=f, pockets="chest"); f.add(s, "Linen"); f.add(s.buttons(), "Horn")
  t = cloth.wear("trousers", on=f); f.add(t, "Denim"); f.add(t.belt(), "Leather"); f.add(t.buckle(), "Brass")   # shirt in the trousers
Clothes go on inside out, shoes first: a later one lies on those before it and presses them flat, what comes out from under it falls
loose. Skin under them is left out (hide=False keeps it). Bevel what cloth lies on (2 cm for a blanket): it cannot fold round an edge finer than step.
f.add(garment or hair or strap, mat, at, bone, swing=True)   swings in every clip, on bones of its own, in any engine:
  skirt dress coat from the hips down, without being told (swing=False: not); cape tabard veil hang from their top; a solid from its bone out.
  swing=0..2: how freely   bones=N: at most (usual 32)   Build line `swing`: bones, off_mm (skin from cloth: mean, worst), loop_mm.
  What swings lies on what swung before it: add the inner one first (a skirt, then the coat over it).
  What forge.scabbard(), pouch(), flask() hang from a belt swings by itself, outside of coat, legs and seat.
  A stiff thing of your own that hangs (scabbard, pouch, horn, flask): swing=True, bones=1: in one piece, about where it is mounted, late after each step
  A clip that kneels, sits or stands among scene() things lays it over the knees and on the floor (up to 64 bones; on_limbs_mm: how
  near where a limb would show); clothes lie on the body and on each other where hips and knees bend far by shapes of their own, fold_NN,
  morph targets the clip plays by itself. With clips, what never shows under clothes is cut away: add all of them before you judge a build; hide=False on a garment keeps it.
The clip checks look from ten sides, in cm2 one sees: "poke", what comes through a garment: more ease= or fit= on the outer one;
"torn", cloth drawn out to three times its length, mostly under an arm or at the fork: looser fit=, more tris=.
The build line's `cloth` says stretch %, inside_mm, crossings and settled. It falls once; other changes reuse it."#;

/// Cloth sewn in folds, and what is sewn on.
const SEWING: &str = r#"Pleats, gathers, ruffles, tiers, puffed sleeves. Not dropped but folded as cut: a third of a second each, no fold through another.
cloth.skirt(h=.45, on=f)              pleated, from the waist under a band; along="hips" "bust" "thigh:.3" ..: from there
cloth.frill(along, h=.05, on=f)       a ruffle on a line of the body: "neck" "wrist" "waist" "thigh:.4" (one on each side), or places ["neck_01@0", "spine_01@0"]
garment.frill("cuff", h=.05)          the same on an edge of a cloth.wear or cloth.skirt: neck cuff hem waist front
cloth.puff(on=f, to="upperarm:.62")   a puffed sleeve from the armhole to there, gathered at both ends; bulge= how far it stands off, m
cloth.drape(along, h=.8, on=f, tiers=3)   light cloth hung from a line, its hems cut in points, one tier over the next; to see
    through it: material("Veil", like="veil", sheer=.55) and leave Veil out of texture()
cloth.band(along, h=.03, on=f)        a flat strip: a waistband, a strap across the chest ["clavicle_l:.5@0", "spine_03@0", "spine_01@-80"]
f.strap(along, mat, w=.028, metal="Metal", thread="Thread", buckle=True, turn=, thick=, sewn=True)   a strap drawn tight over all that is worn there, with its
    buckle, holes, keeper, free end and stitches: "thigh:.3" (both legs) "upperarm_l:.5" "neck" "waist", or places it goes through. turn: degrees from
    the front to its outer side the buckle is. buckle=False: a choker (along "throat"), a garter. On it: f.add(forge.pouch(), at="thigh_l:.3@90")
All take:
  folds   gathered knife box inverted accordion flounce (flat at its seam, wavy at its hem) draped flat
  full=2  cloth to its line's length   wide=  one fold, m   sewn=  how far down pleats are stitched shut   uneven=0..1
  flare=  wider by this a metre down   stand=  degrees it stands off its line at first (a ruffle 35, a ruff 90)   out=  m off the body   up=True  goes up
  cut="straight"|"points"|"scallops", points=8 round, deep=.1   tiers=3, lap=.3   train=.5  longer behind   slant=.3  longer at its left
  band=.03  a flat band over its seam   head=.01  a gathered edge standing past it   fabric= t= seed= as cloth.* (art_spec("cloth"))
Put on with f.add(piece, mat); swing=1 for skirts and drapes. Each lies on what was put on before it.
Sewn on, for any of these and cloth.wear; add each beside its cloth, in its own material:
  c.row("star4", "hem", size=.03, up=.012)   flat shapes that go over the folds: one for each pleat, else n= or every=
     star4 petal leaf scale drop disc star diamond heart cross shield chevron .., an outline [(x, y), ..] from -1 to 1,
     or a solid (a stud, a bead, a tassel): its z out of the cloth, its y up it
  c.ribbon("hem", w=.012, up=.006)   c.cord("hem", .003) piping   edges: hem band (a skirt's) neck cuff waist front
```
f = Figure("SK_Dancer")
f.human(masc=.1, tris=30000)
f.add(cloth.wear("shirt", on=f, sleeve=0), "White")
s = cloth.skirt(.42, on=f)
f.add(s, "Red", swing=1); f.add(s.row("star4", size=.04, up=.03), "White"); f.add(s.ribbon(w=.006), "White")
f.add(cloth.puff(on=f), "Satin"); f.add(cloth.frill("upperarm:.62", h=.04, on=f, band=.02), "Red")
f.done()
```"#;

pub fn topic(name: &str) -> Option<&'static str> {
    Some(match name {
        "" | "core" => {
            static WHOLE: std::sync::OnceLock<String> = std::sync::OnceLock::new();
            WHOLE.get_or_init(|| CORE.replace("{topics}", &crate::start::topics()))
        }
        "start" | "first" => crate::start::START,
        "solids" | "solid" => SOLIDS,
        "modelling" | "modeling" | "model" => crate::model::MODELLING,
        "generators" | "generator" | "world" => crate::world::GENERATORS,
        "sculpt" | "sculpting" => SCULPT,
        "figures" | "figure" => FIGURES,
        "hair" | "fur" | "beard" | "groom" => HAIR,
        "armour" | "armor" | "plates" | "ornament" => ARMOUR,
        "show" | "viewport" => crate::show::SHOW,
        "clips" | "clip" => CLIPS,
        "acting" | "act" => crate::rig::acting::told::ACTING,
        "moving" | "move" | "climbing" | "swimming" | "flying" | "stairs" => crate::rig::roam::told::MOVING,
        "checks" => r#"Checks come from art.toml at the worktree root (all optional):
[defaults]
budget = 120000       # triangles; 300000 is fine with Nanite
max_materials = 12
max_hull_verts = 255
closed = false        # every edge two faces
size_min = [0.0005, 0.0005, 0.0005]
size_max = [50, 50, 20]
pivot = "any"         # "base": bottom at z=0; "center": centred on the origin
name_prefix = "SM_"
collision = "optional"  # "required" | "none"
texel = 1.0           # UV metres per metre
[[class]]             # first class whose match fits the name wins; unset keys come from [defaults]
name = "prop"
match = ["SM_Knob", "SM_Tap*"]
closed = true
[room]                # for layout checks
min = [0, 0, 0]
max = [7, 5.3, 2.7]
Failures: budget, materials, name, uv, texel, color, degenerate, flipped, inside_out, non_manifold, open, size, pivot, collision, hull.
[defaults] for texture(): texels = [150, 40000]  # pixels a metre
texture_max = 4096    # pixels a side
texture_mb = 90       # on the graphics card, one asset
close = true          # seen from arm's length (what is painted or sculpted is, unless false): coarse, untouched, unbaked, unfastened, loose_end, off_centre
A failing check stops art_export. One that must stay so: accept=[{"check": "poke", "of": "Robe", "why": "only his back is seen, in the dark"}].
of: the model, clip, garment or bone, when that check fails in several places. ue_film repeats what was accepted of the bodies it films.
Bodies are looked at from ten sides, standing and in each clip: torn (skin or cloth in shards, a web between legs, a hole, an open
seam, weights on the other limb), shows (what is under a garment or plate is seen through it), loose (a piece or a strap's end in the
air). An error is what one sees at two metres; the message has the place, the second and the side.
Texture findings: uv_overlap, uv_outside, uv_stretch, unpainted, texels, texture_size, texture_memory, black, white, bake_miss."#,
        "textures" => TEXTURES,
        "cloth" => CLOTH,
        "sewing" | "dressmaking" | "pleats" | "ruffles" => SEWING,
        "physics" => crate::physics::SPEC,
        "weapons" | "weapon" | "axe" | "mace" | "hammer" | "spear" | "halberd" | "dagger" | "bow" | "arrow" | "crossbow" | "staff" | "shield" => crate::forge::arms::told::SPEC,
        "vehicles" | "vehicle" | "cars" | "ships" => crate::vehicle::told::SPEC,
        "forge" | "swords" | "sword" | "scabbard" | "hinge" | "fasten" | "rivets" | "fittings" => crate::forge::told::SPEC,
        "guns" | "gun" | "firearms" => crate::forge::gun_told::SPEC,
        "robots" | "robot" | "drone" | "mech" => crate::mech::told::SPEC,
        "rooms" | "room" | "furniture" | "chair" | "table" | "interior" => crate::world::room::told::SPEC,
        "layout" => r#"put(mesh, at, yaw) lines are the level. art_query(recipe, {"layout": true}) reports things that float
(more than 2 mm from anything and above the floor), pass through each other, or leave [room]. clearance gives
"intersecting", "touching" (<= 0.5 mm), "near" (<= 1 cm) or "apart" with the gap in metres and the recipe lines.
Measure before you look: a bottle on a table is touching; 2 cm above it is near and floating."#,
        "render" => RENDER,
        "review" => crate::review::topic::REVIEW,
        "materials" | "material" | "look" | "looks" => crate::tex::stuff::SPEC,
        "covers" | "cover" => crate::tex::cover::SPEC,
        "water" | "falls" | "streams" => crate::tex::water::SPEC,
        "buildings" | "building" | "ruins" | "gothic" => crate::world::gothic::SPEC,
        "places" | "place" | "scene" | "scenery" => crate::place::SPEC,
        "sky" | "skies" | "air" | "clouds" => crate::render::sky::SPEC,
        "atmosphere" | "smoke" | "fire" => crate::render::mood::SPEC,
        "effects" | "effect" | "orb" | "beam" | "lightning" => crate::fx::SPEC,
        "perf" => r#"Everything is cached by content: a changed number rebuilds one part of one asset. Moving lines or adding
comments rebuilds nothing. Big costs: AO (ao=0 to skip, or smaller ao reach), many lathe/tube segments, and
pictures (each 768x768 sheet is about 790 tokens). A look at a figure (render, view, film or rig of one clip) makes only the
clips it needs and says which not (not_looked_at); build, check and export make and judge all. Prefer art_query and the build's numbers to pictures."#,
        _ => return None,
    })
}

#[cfg(test)]
mod tests {
    #[test]
    fn the_core_stays_small() {
        // About four characters a token for code-like English; 1,500 tokens is about 6,000 characters.
        let approx_tokens = super::CORE.len() / 4;
        assert!(approx_tokens < 1500, "the core spec is about {approx_tokens} tokens");
        println!("art_spec core: {} characters, about {approx_tokens} tokens", super::CORE.len());
    }
}
