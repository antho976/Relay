---
name: art-recipes
description: Writing and fixing relay-art Starlark recipes (.star) for game art - props, rooms, characters with bones and clips, cloth and clothes, painted textures, and finished pictures such as icons, sprite sheets and promo art. Use before writing or changing any art recipe, before animating, texturing or rendering a game model, when an art_build check fails, and before reporting an asset as done.
---

# Art recipes

You write art as a recipe and the tool builds it; you never see a viewport, the person does (`art_show`). Read `art_spec` once
(under 1,500 tokens) for props and rooms, and then only the topic you need:

| You make | `art_spec` topic |
|---|---|
| a prop seen close: worn stone, wood, metal | `sculpt` |
| cuts, bevels, bends, files, LODs, broken pieces; hard surface, curves, insets, arrays | `solids`, `modelling` |
| trees, plants, rocks, walls, stairs, roofs, fences, barrels, chests, jars, terrain | `generators` |
| a person or creature, boots, shoes, gloves; armour, seams, gems, fine gold work, things mounted on a body | `figures`, `armour` |
| clothes, capes, veils, scarves, sashes, curtains | `cloth` |
| things that fall, heap up, hang, swing or break; chains; a ragdoll | `physics` |
| moving it: walks, keys, taking over motion | `clips` |
| blows, idles, jumps, falls, gestures, faces, a hand that holds or takes something | `acting` |
| paint, wear, inlay, engraving; glass, veil, glow, skin | `textures`, `materials` |
| a finished picture; smoke, haze, embers, halo, mood; flipbooks for the game | `render`, `atmosphere` |
| like a picture, and the gate before done | `review` |

Whole characters, rooms and props to copy from are in `crates/relay-art/recipes/` where the tool's source is at hand (`saint.star`: a concept
picture made into a character, with her clip and her picture).

Before you model something by hand, look whether a call makes it: guessing offsets, placing links one by one or drawing trim as geometry
is nearly always a call you have not read about yet.

## The loop

0. A picture to match, or a list of what it must have? `art_brief(recipe, asset, set={"reference": .., "must": [..], "size": ..,
   "tris": .., "clips": [..]})` first: it holds `art_export` to it.
1. Write or edit the recipe. Metres, +Z up, one `Asset("SM_Name")` per mesh, ending in `.done()`.
2. `art_build(recipe)`. Each asset is one line; a failure names the check, the fix and the recipe
   line of the part to blame. Fix those first. Unknown options are errors that name the right one.
3. Measure with `art_query`: `{"bbox": a}` for size, `{"clearance": [a, b]}` for fit and contact
   ("touching" is within 0.5 mm), `{"section": [a, z]}` for a slice, `{"layout": true}` for things
   that float, cross or leave the room. `art_where(point)` says which line made a surface.
4. Look once with `art_view` (about 790 tokens at 768 px): `overlay="parts"` shows which call made
   what, `"wear"` and `"dirt"` show the vertex colour channels the materials use.
5. `art_show(path, of=, note=)` once there is something to see: it is in the person's Viewport tab from then on, and every build
   refreshes it. Show again for another thing or a real step (`before=true` holds it against the last). It gives you no picture.
6. With a reference: `art_match(recipe, reference=..)`. Concept art has a scene behind its subject, so say five or six `landmarks` you see in it
   (head_top, chin, shoulder_l, shoulder_r, pelvis, wrists; `_l` is the body's own left) with the first call. Read `unsure` first (a wrong cut or view makes every number wrong), mend the first
   two or three of `shape`, then `colour` and `detail`, and match again: `since` says what got better or worse. Never judge likeness by eye alone.
   To copy a design off it (seams, trim, an outline, creases): `art_trace` with the joints you see and the lines you draw on it gives places for `f.line`,
   `f.cord`, `f.panel`, `pulls=`. Then check one detail at a time with `art_render(name=, crop=[left, top, wide, high], zoom=3, beside="refs/x.png")`.
7. `art_review(recipe)`: every check, at most ten findings with their fixes, one sheet. Look at the sheet. `stops` means not done.
   Then prove the brief: `art_brief(recipe, met={"halo": {"part": "halo"}})`. After a later edit `art_snap` says what else moved.
8. `art_export(recipe, dir)` when the build has no failures and the brief is met. Mend what `fails` says: skin through a robe is what a
   player sees. One that may stay is named: `accept=[{"check": "poke", "of": "Robe", "why": "only his back is seen"}]`.
   The film's answer repeats it, and so does your report. In an Unreal project `ue_model {art: recipe, into: "/Game/..."}` exports
   and brings all of it into the game, the first time and after every change; an import script of your own loses clips and placed actors.

## A prop seen close

What a player walks up to is never a cut shape with a tile on it. `art_spec("sculpt")` first; there is nothing here that needs Blender.

1. Block it out with solids, true in size: round things with `seg=48` to `96`, no `.rough()`, no broken bits cut out with boxes.
2. `.weather("stone" | "wood" | "metal" | "clay", age=, seed=)` on each solid, or `.worn`, `.chips`, `.snap`, `.drips`, `.cracks`,
   `.push(field)` where this one thing was hurt. Another `seed=` for each of several alike.
3. `.texture({"Stone": tex.like("limestone"), ...})` with no size, then `.done()`: the detail is baked for you, on about 40,000 triangles.
   `done(tris=)` by how near it is seen (12,000 in a room, 60,000 in a close shot, 200,000 for Nanite).
4. Look at it lit, whole and at `zoom=4`. Fix what the build calls `coarse`, `untouched` or `unbaked`. `age=.3` for what is kept, `.8` for a ruin.

## Characters

1. Start from what there is: `f.base("art/in/body.glb")` for a body the game has, `f.human(...)` for a
   person or a humanlike creature (then `f.hair`, `f.face("blink")`, `f.twist()`, `tex.body`), `f.skeleton(...)`
   and muscles for anything else. `art_rig(path)` on a file first: its bones, size, faults and clips.
2. Without `human()`, block the body out with a few `cap` and `egg` calls, left side only with `both=True`, and look at
   `art_film(rest=true, views=["front", "side", "back"])` once before adding detail. Give the back
   several muscles, or it moves as a board.
3. Clothes with `f.wear` on a body of one skin; `f.shoes("combat", mat)` and `f.gloves("fitted", mat)` for feet and hands, never `f.wear`; hard things with `f.add(..., at=<bone or socket>)`. Armour that fits is `f.armor([..])` and
   `f.plate(..)`, not cut balls. A medallion, gem or buckle goes on the surface by itself: `at="spine_04:.5@0"`. Seams and gold lines on a
   suit are paint: `tex.inlay(f.seams("suit"))`, `f.line([..])`. Fine gold is `solid.openwork`, `tex.engrave`. Chains hang: `f.chain`.
4. `paint="weights"` on a bent pose shows a wrong weight sooner than reading numbers.

## Animation

In an Unreal project load `unreal-animation` before the first clip or grip: `scripts/grasp.py` there closes a hand on the
real mesh. Finger angles typed without the thing there are wrong.

1. Take a clip that exists before keying one: `c.use("art/in/run.fbx")` moves it onto this body; then
   `c.clean()` if it is raw motion capture (`loop=(.8, 1.4)` cuts a cycle out of a take),
   `c.reach()` for hands that must touch something (`body=True` when the arm is too short), `c.layer()` for an arm over a walk.
2. A walk or run is `c.walk(speed)`, not keys. Give the game its `ground_speed`
   (and `turn_rate` for `turn=`). Starts, stops, paths and turns on the spot are its options too: `art_spec("clips")`.
   Kneeling, sitting, lying down, crawling and getting up are `c.go("kneel")`, `c.go("stand")`, one after another, not keys.
   Motion brought in that kneels or leans on its hands: `c.use(..., feet=False)`, `c.clean()`, then `c.touch()`. What it leans on
   or sits on goes in `c.scene({"altar": ...})` first.
3. Keyed clips: a bone holds its last key to the end. Arms rest at 45 degrees, so
   hang them first (`{"upperarm_l": (0, 38, 0)}`, `both=True`). End with `c.plant()` or
   `c.plant(["foot_l", "foot_r"])` so that leaning does not move the feet.
4. Moves that sell weight: wind up the other way first, let hips, chest, arm and hand follow each
   other by 2 to 4 frames, go a little past the pose and settle ("stop" on the last key).
5. `art_build`, fix each finding at its time and bone, then one `art_film` from two sides. Check a hand
   on a handle with `art_rig` `contacts`, not by eye.

## Finished pictures

For icons, sprites, menu and promo art use `art_render`, not Blender; `art_view` stays the way to check
a model. Read `art_spec("render")` once for the options.

- Start with only `of`, `light` and `size`: the camera fits itself. `floor="shadow"` grounds a thing.
- Read `findings` and `subject` before the picture: too small, burnt out, dark and noisy are said there
  with the option to change. Try things out at `size=384`, then draw the real size once.
- Chrome, lacquer and glass want `light="studio"`; goods on white want `"product"` with a light floor.
  For gold and pinks as strong as the games' Blender pictures, `tone="plain"` with `bloom=.3`.
- Sprites: `sheet={"turns": 8, "frames": 8, "clip": "Walk"}` gives one PNG and a JSON of every frame.
  `camera={"tilt": 90, "flat": True, "across": 2}` for top-down games; `glow=True` for a layer to add on top.
- Close on something without numbers: `camera={"on": "head"}`, or a material, a part, `"spine_04:.5@0"` with `near=.15`.
- A mood in one word is `mood="saint"` (hero, forge, moonlit, crypt, battle); `draft=True` while you place, colour and paint things: a second instead of ten, painted at 1024 px. Build and render whole once it is right. Smoke and fire are `smoke=`.
- Glass, veils, glow, wax and skin are said once in the recipe, `material("Veil", like="veil")`: pictures, the file, Unreal and the Viewport all have it.
- Keep the `render(..)` in the recipe, so the picture can be made again when the model changes.
- A sprite that 2D lights fall on: `relief=True` (its normal and depth sheets) with `light="soft"`.

## Cloth

Read `art_spec("cloth")` first. Blankets, tablecloths, curtains, pillows and clothes are simulated, not modelled.

1. Give it what it lies on (`on=[bed]`, `floor=0`) with bevelled edges, and leave out what it never
   touches. Try a coarse `step` first; a blanket takes a few seconds, a garment up to ten or so.
2. Read `cloth` in the build line: `inside_mm` under 2, `stretch` under 6, `settled` true, few `crossings`.
3. Look at it from two sides. Too stiff: a softer fabric or `stiff=.3`. Too neat: `rumple=1`. Clothes too
   tight: `wide=1.15`; no folds in the sleeves: `long=1.1`.
4. Clothes on a figure: inner ones first, then a clip that lifts the arms and bends the knees, and look for skin coming through (the check `poke` says where and when).
5. Skirts, dresses, coats, capes and long hair: `f.add(..., swing=True)`, then a film of a walk and a run, and of the deepest pose it has to take. It adds bones and a few seconds.
6. A plain garment reads as a tube: give it `collar=`, `cuffs=`, `placket=`, `pockets=`, `band=`, `lapels=` or `hood=`, and `c.buttons()`, `c.zip()` and `c.belt()` beside it. `pieces={"front": outline, ..}` gives pieces a shape of your own. They cost no new fall, so add them last.

## Rules of thumb

- Bevel what a hand touches (`bev=` 1 to 4 mm); `bev=0` on what is never seen close.
- `seg` 12 to 16 on what is thinner than a finger, 24 to 32 in a room, 48 and more on what is round and seen close.
- A thing that rests on another should be "touching", not "near": check with clearance.
- A figure's findings are real until you know why not: a jump clip never stands, a carried prop may touch.
- Never report an asset done until `art_review` says it is, and say in the report what `art_match` still finds.

## Textures

Read `art_spec("textures")` before the first `texture()`. Then:

1. Name materials by what they are (`mat="Blade"`), and end with `.texture({"Blade": tex.like("steel"), ...}, size=2048).done()`.
   Start from `tex.like(...)` with a colour; add coats with `.add(tex.layer(...))` only for what makes this thing its own.
2. Read the build line: `coverage` over .5, `worst_stretch` under 1.35, `px_per_m` 500 to 1000 for what is held or worn, and `notes`.
3. Look at the lit picture once whole and once close (`zoom=4, at=[x, y, z]`); wear or dirt that reads as noise from afar is too strong.
   `overlay="uv"` or `"checker"` only when a check complains.
4. Low-poly for the game: `light=True` bakes the bevels instead of modelling them. Walls, floors and cloth by the metre: `tex.tile`.
5. Colours are what the surface is, not what the light does: nothing near black or white, metals bright, dirt low.
