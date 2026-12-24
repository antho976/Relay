# Scenery: where it stands on 24 December

Branch `art-scenery`, with `art-join` 25f61203 merged. For the merger, who removes this file.

**The bar is not met.** A fresh reviewer who built none of it, shown seven draft pictures an hour before the end, gave **5 out of 10** over all, where 8
was asked: views from afar and outlines are good, and what is near the eye does not hold up. Nothing here was ever run in a real Unreal.

## What there is, in one line each

Times are of four slow cores in the cloud with no graphics card. "Once" is kept and not made again until its line changes.

| What | The line | Time |
| --- | --- | --- |
| A place: ground, eye, things put on it | `p = world.place(land, eye=(0, -90), look=(20, 300))`, `p.put(tower, at=(30, 320))` | laid out in 1 to 5 s |
| Copies by rule, in the hundred thousands | `p.strew(grass, per_m2=9, far=(1, 60), thin=14)` | 100,000 copies under 20 MB |
| What comes by itself (new) | nothing to write; `wild=0` leaves it out | below |
| Sky, clouds, air, mist | `p.sky("cumulus", air="valley")`, `p.mist((x, y), r=12)` | 4 to 9 s of a picture |
| Rain on all of it | `p.rain(.8)` | no more than without |
| Covers: rock, moss, turf, stone, streets | `tex.cover("Rock", "mossy cliff")` | 0.4 to 4 s a stuff, once |
| Rock as large as a hill, any triangles | `world.rock(200, "tower")`, `.done(tris=20000)` | 3 to 16 s, once |
| Streams with falls, their stones and banks | `world.terrain(300, 40, "valley", streams=[(30, 128)])`, `world.water(land)` | 2 to 6 s, once |
| Falls down a rock, terraces of pools | `world.falls(on=tower, face=20)`, `world.terraces()` | 1 to 7 s, once |
| Trees from words, exactly as high as asked | `world.tree("oak", height=11)`, `"umbrella"`, `"giant", heart=.6` | 0.3 to 3 s, once |
| Ivy, vines, ferns, flowers, moss, roots, logs | `world.ivy(on=wall)`, `world.plant("fern")` | under 2 s, once |
| Gothic doors, windows, temple, paving | `world.portal(20)`, `world.temple(9)` | 0.7 to 1.5 s, once |
| Castles, towers, aqueducts | `world.castle(170, on=rock)`, `world.tower(40)` | 1 to 8 s, once |
| Any building as a ruin | `world.ruin(world.portal(20), gone=.45, tilt=5)` | 1 to 4 s, once |
| Town houses in rows: a street | `world.house("timber", lit=.5)`, `p.row(homes, line, wide=7)` | 1.5 to 7 s a house, once |
| An answer that says what costs the time, and a quick look | `render ... {"draft": true}` | 21 to 97 s for a whole place at 1000 to 1280 wide, first making included |

**By itself**, from a stranger's short recipe (`place/near.rs`, `world::bare`): short grass, stones and fallen leaves before the eye on turf; blocks,
crumbs and moss at a ruin's foot; bark, stone, carving, mortar and plaster nobody painted; between two rows of houses a kerb, gutters, drains,
a pavement, ropes, goods by the walls, and houses across the far end.

## The two lists

The reviewer's: water (rebuilt: torn sheets over clear water, foam, spray, stones, wet banks), leaves (ivy with five lobes, ferns of leaflets, vines in
bunches), near ground, the mountain in its haze, wet setts, the street's end, stars, the ruin in its ground. All are done and looked at but these: mist
lies between the trees at dawn, but not in banks; **readable steps** of a ruin were not touched.

The stranger's: 3 (rocks keep to `tris=`), 10 (houses, temples and shops pass; they are held to 1,500,000 triangles and 16 materials as other things
outdoors are), 24 (a fall stays before its rock), 25 (shingle is brown), 36 (the message names the way round), the tower with `lods="auto"`.
The street's 14 findings are gone and the valley has none: the checks
say nothing of how the tool itself made a house, a kerb, goods or a lit heart, unless an engine would refuse it, and a test holds that.
37: `world.rock(160, "mount")` alone took 14 s here with another build running. A temple nobody said `collide=` of can be walked into.

## Scores

| Picture (recipe) | Score | Worst, in the reviewer's words |
| --- | --- | --- |
| Valley (`valley.star`) | 6 | the ground is a soft green carpet, not layered plants; the slab's edge is ruler-straight; the blue window lights hardly any rock |
| Gold tree at dusk (`dusk.star`) | 5.5 | the gold is a flat ribbon with no depth in the bark; the ground before the eye is red-brown mush |
| Street at night (`street.star`) | 5.5 | gold flecks on the road (a draft's noise: gone in a crop at 64 samples); windows alike; nothing at its end |
| Castle at dawn (`dawn.star`) | 5 | the glowing tree is a burnt-out cut-out (with less than half the light, drawn again, it still is one); an even field before it |
| Brook, near (`brook.star`) | 5 | the water is marbled: surface, mirror image and bed cannot be told apart; the falls are even like a weir |
| Ivy and ferns at a wall | 4 | pale flat mortar (painted since, not scored again); ferns a tangle |
| A stranger's plain valley | 3.5 | the lower half is empty and flat; rock like wax; trees in a row |

Earlier rounds had street 6 and 5.5, valley 4.5, ruin 4, forest 5, castle 5, golden tree 4, by other reviewers and of other pictures, so a point up or
down between them says little. The forest floor and the tree in mist were not scored again.

Changed after that round, not scored: sacks (they looked like bottles: dry they are sacks now, wet in the street they still shine too much), and spray
over falls too small to throw any. Ferns against the sun were made less of a mirror (`tex/stuff.rs`), and that was not enough: in the valley's near views some fronds are still nearly white.

**What I would do next, by what it costs the pictures:** ground in layers (low, middle, high growth, bare earth, trodden ways) in place of one
strewing; the clear part of water told apart from its foam; rock seen from 3 m; a glow that lights the mist and bark by it; steps of a ruin.

## In Unreal: written, never run in a real editor

`art_export` of a recipe with a place, then `ue_model {art: "out", place: "/Game/Maps/Vale"}` (`place: true` for the open level). What is put comes as
actors, what is strewn as one instanced component a kind with its tint in custom numbers; `M_Art_Cover`, `_Plant`, `_Water`, `_Falls`, `_Sky` are made by
`unreal_py/art_grown.py`. It was run against a stand-in for the editor, and its HLSL compiles in `cargo test -p relay-cli unreal` (111 passed). The covers'
HLSL was set beside the renderer by numbers before the wet ground was changed, and not after.

**To check in a real 5.9 editor, in this order:** every parent compiles; `TEXCOORD_1` and `_2` (bytes, normalised) arrive as UV1 and UV2; the sun in the
sky's picture stands where the directional light comes from; how bright it all is beside the render (it has a meter of its own, `metered` in the answer);
water flows and is lit; copies have their tint (`set_num_custom_data_floats` from Python); a component added through `SubobjectDataSubsystem` is still
there after the level is saved; local fog volumes; leaves under Nanite with wind; what `M_Art_Cover` costs a frame; rain on covers; that small
lamps and lit windows light the street with Lumen; that one can walk into a house and a temple (`collide="mesh"`).

## Undone or suspected

- Quick look "in under 10 s": not reached for a whole place. A brook took 21 s, the valley's near views 27 to 51 s of drawing at 1000x600 with tests running beside them.
- A cover's rain reaches Unreal; other materials stay dry there. Stones of a stream have no collision when its water has `collide="none"`.
- `tris` in a render's answer does not count copies. A stream hidden behind a hill still gives a note.
- Ferns with the low sun before the eye are too pale in the valley. One by itself is green: it is the light and the exposure, and I have not found which.
- `done(tris=)` does nothing on a terrain or a tree; the warning now names the word that does.
- The forest floor (278 s, before the round's last mends) was not drawn again on this build. The street was (55 s, a draft): the gold flecks are as many
  as before at a draft's 8 to 16 samples.

## Tests

On the merged tree, all green: `scenery` 29, `world` 9, `materials` 6, `checks` 8, `render` 19, `recipe` 8, `street` 7, `yard` 5, `broken` 14, `kept` 1,
`takes` 4, `relay-cli unreal` 111 (before the last merge), and `gpu` 13 on a software card (24 minutes). `--lib` 208 and one red, `honest` 24 and one red,
below. Of the last commit only `scenery`, `checks` and `recipe` were run again. The other test files were not run by me on this tree.

## Red, and by the files not from scenery

- `rig::beast::nap::tests::short_hair_covers_the_skin_it_is_baked_in` (`left: 0.288, right: 0.0`) and `tests/honest.rs`
  `the_advice_is_of_the_thing_it_is_about` (`Skirt` for `Cloth`). This branch has no line in `rig/`, `cloth/`, `groom/` or `honest.rs` that the round's
  has not. I did not run them on the round's branch itself.
- Clippy with Rust 1.99.1: 36 faults in `rig/` (28), `review/`, `physics/`, `fluid/`, `groom/`, `hide/`, `render/hair.rs` and `engine.rs`; none in files of scenery.

## For the others

- `fx/flying.rs` (effects): one line of mine there.
- Lamps that were thought to lose light: it is noise that goes, within 3 % at 32 samples and 0.4 % at 1024.
- Mesa's software card takes both sides of a branch in water and glass; written so that it does not matter.
- Answers to the round's helper were refused by the tool from this session, so this file is the answer.

## Commits of this branch, newest first

- 21d420f2 the checks are quiet about what the tool built; sacks; spray by height of a fall
- fc635f1c, 414558b6 whole places to start from: `recipes/` dusk, dawn, street, brook, wood; `valley` brought up to date
- d9baf8cf, 333d3d93 water with its stones, leaves near by, what comes by itself, rocks obey `done(tris=)`
- 1e0bb78c the same on every graphics card; clefts of covers dark in Unreal
- 0c4f709a, b216d63b, 815337ba, f7ea1cb5, b1312f99, adcf7648, 16280514 light, trees, goods, lamps, houses, rain, great copies
- da700328, ecd51a85, 2cd73584, f980f0e1, 2cca7cce: castles, near views, places to Unreal, gothic, covers, rock, sky
