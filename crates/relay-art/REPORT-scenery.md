# Scenery: where it stands

Branch `art-scenery`. This file is for the merger, who removes it. It is brought up to date with each push.

## Done, tested, pushed

| What | One line | Time (4 slow cores in the cloud) |
| --- | --- | --- |
| Copies in the tracer | `p.strew(grass, per_m2=9, far=(1, 60), thin=14)` | 100,000 copies under 20 MB |
| A place | `p = world.place(land, eye=(0, -90), look=(20, 300))`, `p.put()`, `p.strew()` | a valley of about 10,000 plants, 960x540: 49 s of drawing |
| A sky with weather, air and mist | `p.sky("cumulus", air="valley")` | part of the above |
| Covers | `tex.cover("Rock", "mossy cliff")`, `tex.cover("Bark", "bark")` | tiles 1 to 4 s each, once |
| Rock as large as a hill | `world.rock(200, "tower")` | 3 to 6 s, once |
| Trees from words | `world.tree("umbrella")`, `world.tree("oak", crown="cone", leaf="needles", twist=1, roots=1)` | 0.3 to 2 s, once |
| Flowers, moss, vines, dead roots | `world.plant("flowers")`, `"moss"`, `"vines"`, `"rootfall"` | under 0.1 s |
| Streams, pools, a lake, paths in a land | `world.terrain(300, 40, "valley", streams=[(30, 128)], pools=[(40, 60, 14)])`, `world.water(land)` | 3.7 s with the land, once |
| Falls down a rock, terraces of pools | `world.falls(on=tower, face=20)`, `world.terraces()` | 1 to 7 s (the rock's own), once |
| Carved stone | `world.portal(20)`, `world.window(6, lights=6)`, `world.temple(9)`, `world.paving(14)` | 0.5 to 1.5 s, once |
| Any building as a ruin | `world.ruin(world.portal(20), gone=.45, tilt=5, sunk=1.5)` | 2 s with the portal, once |
| How water looks | `tex.water("Water", like="turquoise")` | tiles 1 to 3 s, once |

## In Unreal: written, tested against the stand-in editor, never run in a real one

`art_export` of a recipe with a place, then `ue_model {art: "out", place: "/Game/Maps/Vale"}` (or `place: true` for the open level).

- What is put comes as actors, what is strewn as one instanced component a kind, with its tint in two custom numbers a copy.
- `M_Art_Cover`, `M_Art_Plant`, `M_Art_Water`, `M_Art_Falls`, `M_Art_Sky` (`unreal_py/art_grown.py`). The HLSL of covers and water was run
  on a software graphics card beside the renderer at 12,000 places: colours differ by 0.0015 on the mean, 0.028 at worst (how a picture is filtered).
- `cargo test -p relay-cli unreal::model::art` compiles that HLSL when `glslangValidator` is installed, and says nothing when it is not.

**To check in a real 5.9 editor**, in this order: that every parent compiles; that `TEXCOORD_1` and `_2` (bytes, normalised) arrive as UV1 and UV2;
that the sun in the sky's picture stands where the directional light comes from; how bright it all is beside the render; that water flows and is
lit; that copies have their tint; `set_num_custom_data_floats` from Python; that a component added through `SubobjectDataSubsystem` stays after the
level is saved; local fog volumes; leaves under Nanite with wind; what `M_Art_Cover` costs a frame.

## Not done yet

The valley recipe and its near views (in work); a castle on its rock and the two added scenes. No fresh reviewer has scored anything yet.

## Known

- `cargo clippy --locked --all-targets -- -D warnings` with Rust 1.99.1 names faults in files this branch did not touch
  (`cloth/hang.rs`, `fluid/plume.rs`, `physics/hang.rs`, `review/`, `rig/`): they are on `dev` too.
- The count of triangles a render answers does not count copies.
- `tests/materials.rs` `a_chain_is_of_the_gold_that_is_painted` fails in a debug build (`src/hide/lines.rs:151` adds past what a number holds). It does on `dev` too.
