# relay-art: game art as code, without starting Blender

relay-art builds a game's 3D props, rooms, characters and their animation from Starlark recipes that read like game-test's
`Art/Home/kit.py`, natively and through a content cache. It is the build of the report "A fast,
agent-first 3D tool for game dev" (briefs R to Y and AA), without its viewport: pictures come from
relay-solid, the drawing the v5 window already uses.

| Piece | Where in `crates/relay-art/c` | What it does |
| --- | --- | --- |
| Mesh kernel | `mesh/`, `base/vec.h` | Flat arrays (positions, face offsets, corner vertices), typed layers by domain behind `Arc`, edges from sorted `u64` keys, the report (open, flipped, non-manifold edges, shells, genus, volume, first leak), weld, triangulation with holes, a BVH for rays and nearest points |
| Recipes | `star/` (the language), `call/` (what it can call), `recipe/` | Starlark: `Asset` with box, span, sheet, lathe, tube, loft, bolt, hull, done; rr, rect, arc, flat, put, xf, Rng, `math`, `vec`. Calls record parts with their line and column; nothing is built during evaluation |
| Shapes | `solid/`, `make/` | Each call as kit.py builds it: rounded boxes with Blender's bevel triangle count, sheets with holes and rounded rims, lathe, tube (parallel transport, turned corners), loft; kit.py's UVs and wear |
| Sculpting | `solid/` | Props seen close: worn, chipped, snapped, dripping, pitted, cracked, any field pushed, at a million triangles; marks; thinned and baked by `done()` |
| Solids | `solid/`, `flat/`, `call/solid.c` | Shapes worked on before they join an asset: cut, join, keep, bevel, thicken, smooth, fewer, dense, bend, twist, taper, rough; models read from `.glb`/`.fbx`; `done(lods=, shatter=)` |
| Modelling | `model/`, `call/model.c` | More to do with a solid: `place.rs` (copies in rows, rings and along paths, scattering, rivets), `curve.rs` (paths, sweeps, rope, braid, chain, springs, threads), `form.rs` (lattice, bending along a path, wrapping, panels, grooves, greebles, melting), `order.rs` (mirror with weld, remeshing, mending, fitting, trim UVs, LOD shares, convex pieces, simple collision), `text.rs` (letters, runes, SVG paths) |
| Generators | `world/`, `place/`, `call/world.c` | One call, one thing: `rock.rs`, `land.rs` (terrain and its landscape files), `tree.rs`, `plant.rs`, `kit.rs` (walls, arches, columns, stairs, roofs, floors, fences), `prop.rs` (barrels to ladders) |
| Figures | `rig/`, `human/`, `beast/`, `motion/`, `roam/`, `act/`, `fig/` | Bodies on bones: `skeleton.rs` (templates), `grow.rs` (one skin over muscles), `wear.rs` (clothes cut from the skin), `human/` (people ready made: `body.rs`, `head.rs`, `hair.rs`, `field.rs` and `skin.rs` for the mesh, `hang.rs` for the weights), `helpers.rs` (twist and half bones), `make.rs` (weights, things held, face shapes), `act.rs` and `feet.rs` (clips), `moved.rs` (a clip on another body), `check.rs` and `motion.rs` (what is wrong), `film.rs` (strips), `glb.rs`, `fbx.rs` |
| Cloth | `cloth/`, `dress/`, `flex/` | `pattern.rs` (cloth cut and laid), `wear.rs` (garments round a body), `solve.rs` (the solver), `hit.rs` (what it lies on), `mod.rs` (one fall and its report, kept by content; thickness, hems, UVs, piping) |
| Vehicles | `vehicle/`, `call/` | `f.vehicle()`, `forge.vehicle()`: `shell.rs` (surfaces unrolled to metres, panels cut out of them, sweeps), `rig.rs` (parts, bones, points), `gear.rs` (wheels, seats, steering), one file a kind, `wreck.rs`, `coat.rs` (paint, mud, rust), `moves.rs` (clips) |
| Finishing | `model/`, `built/` | `done()`: weld 1e-6, sharp edges, weighted normals (weight 60, keep sharp; a point that a bevel, a hole or a join left on the side of something round takes its normal from the round edges beside it, not from its one flat facet), AO from kit.py's 14 rays on all cores with no vertex cap, asked again only at points something changed near, one linear colour (R wear, G dirt, B part), UCX_ hulls thinned at 4.5%, hull() boxes, or for `"mesh"` its own shape in convex pieces (a hull for each nearly convex part, boxes on its corners' lines, or past 65 of them on its flat faces' planes, for the rest: a room's doorways and windows stay open and its walls' faces are the boxes' faces) |
| Cache | `recipe/key.c`, `paint/`, `service/` | BLAKE3 keys per part and per asset from what they are made of (not their line); memory LRU under a byte cap; on disk in `~/.cache/relay-art` only what is read back (what took over 250 ms, `shelf.rs`), within `RELAY_ART_DISK_MB` (4 GB) |
| glTF | `file/`, `make/` | `.glb` for UE5: a primitive per material slot, COLOR_0 linear, UCX_ siblings, Y up; same recipe, same bytes. `import` reads any `.glb` for the checks |
| Models from outside | `adopt/`, `stuff/adopted.c`, `service/adopt.c` | A model no recipe made becomes an asset, and a recipe to go on in (see Models from outside) |
| Checks | `check/`, `mats/`, `judge/` | Rules per asset class from the worktree's `art.toml` |
| Queries | `query/` | bbox, clearance and contact, section, ray, at (with the recipe line), layout faults |
| Reviewing | `review/`, `service/` | Against a reference picture (`cut.rs`, `aim.rs`, `compare.rs`, `matching.rs`), the gate before done (`model.rs`, `verdict.rs`), briefs (`brief.rs`), what an edit moved (`snap.rs`), parts measured (`measure.rs`) (see Reviewing) |
| Textures | `tex/`, `paint/`, `mats/`, `stuff/` | `texture()` and `tex.*`: UVs, baking, painting by code, repeating tiles, their checks and pictures (see Textures) |
| Pictures | `view/`, `paint/`, `reel/` | A 2x2 sheet (front, side, top, three-quarter) coloured by material, wear, dirt or part; before/after compare |
| Renders | `render/`, `ask/`, `gpu/` | Finished pictures: a CPU path tracer over relay-mesh's BVH, its cleaning filter, tone curves, sprite sheets (see Renders) |
| Air and effects | `fluid/`, `fx/`, `effect/`, `render/` | Smoke and fire from a small simulation, light in haze, moods; flipbooks for the game; films through ffmpeg (see Atmosphere) |
| Showing | `service/show.c` | What the person sees in the Viewport tab of Relay's window: the last eight steps and their `.glb` files, kept up with builds (see Showing it) |
| Daemon | `service/daemon.c`, `service/guard.c` | One per user and cache folder at `$XDG_RUNTIME_DIR/relay-art.sock` (with another `$XDG_CACHE_HOME` than the usual one: `relay-art-<8 letters of it>.sock`), JSON lines; started by the first call in a process group of its own, outside the calling chat's, gone after 10 idle minutes or once a new build is installed over it; every path confined to the request's worktree, and in a Relay session to its write roots |
| Faces | `art/main.c`, `service/words.c`, `service/mcp.c`, `plugins/art` | `relay-art <call>` and `relay art <call>`; `relay art-mcp` (the Art plugin's MCP server) with art_spec, art_build, art_check, art_query, art_where, art_view, art_diff, art_export, art_rig, art_film, art_convert, art_adopt, art_render, art_effect, art_match, art_trace, art_review, art_brief, art_snap, art_show |

relay-art is C since the switch of December 2026, with nothing of Relay's Rust in it: `crates/relay-art/c`, whose rules and
what each folder is are in its `PLAN.md`. It was written in Rust before, and gives the same files to the byte; that Rust is at
the tag `relay-art-rust`, and where this page names a `.rs` file it is one of those: `PLAN.md` says which folder is the C of it.
CI: `.github/workflows/relay-art.yml`; `relay-art-rust.yml` tries the old one, when somebody asks for it.

**Building and testing it** needs Linux on x86-64, bash, binutils, and clang with clang++ (19 or later; 21 and 23 are tried) or
gcc with g++ (15 or later). There is no library to install. In `crates/relay-art`:

```fish
c/install.sh                        # builds it, tries it, puts it in ~/.cargo/bin; three minutes the first time, then seconds
c/install.sh --back                 # the Rust program that was there is in use again; c/install.sh turns it round once more
c/art/build.sh $PWD/target/relay-art   # the program alone
c/check.sh cloth fuzz               # these parts' tests under every checker; with no name all of them, which takes hours
c/names.sh                          # one name for one thing: some seconds
c/answers/answers.py hold target/relay-art home.star   # are the files still those the Rust made (PLAN.md, SWITCH.md)
```

What is built is kept in `crates/relay-art/target/kept`, each file under a hash of all that went into it, so a second build takes
what has not changed. Several worktrees may share one: `KEPT=<folder>`.

## Using it

```fish
crates/relay-art/c/install.sh                      # puts relay-art on PATH; `relay art` finds it there
cd <your worktree>
relay-art spec                                     # the recipe API, for an agent to read once
relay-art spec start                               # a first person and a first prop, whole: read this one first
relay-art build art/home.star                      # one line per asset: ok, tris, cached, ms
relay-art query art/home.star '{"clearance": ["SM_Tap", "SM_Kitchen"]}'
relay-art where art/home.star 2.02 0.3 0.95        # which recipe line made the nearest surface
relay-art view art/home.star SM_Tap --overlay parts  # writes .relay-art/views/SM_Tap.parts.png
relay-art export art/home.star Content/Art/Home     # .glb files + manifest.json, all or nothing
relay-art rig art/guard.star clip=Walk              # a clip measured: feet, joints, loop, ground speed
relay-art film art/guard.star clip=Walk 'views=["front", "side"]'   # a strip of its frames; or all of it as one JSON object
relay-art convert art/in/run.fbx art/in/run.glb     # any figure as a .glb
relay-art adopt art/in/dog.glb height=0.4           # a model no recipe made: mended, laid out, painted, checked, exported
relay-art render art/home.star of=SM_Tap light=studio floor=shadow  # a finished picture
relay-art match art/guard.star '{"reference": "refs/guard.png"}'   # what is not like the picture
relay-art review art/guard.star                     # every check, one verdict, one sheet
relay-art brief art/guard.star '{"asset": "SK_Guard", "set": {"must": ["halo behind the head"]}}'
relay-art snap art/guard.star                       # what moved since the last time
relay-art show art/guard.star '{"of": "Guard", "clip": "Walk"}'   # for the person, in the Viewport tab
relay-art effect fire '{"out": "Content/FX/T_Fire.png"}'   # a flipbook of a simulated fire, lit for Unreal and Godot
relay-art stop
```

`relay-art spec solids`, `spec sculpt`, `spec figures`, `spec clips` and `spec physics` are the whole recipe API of each, with an
example a test builds. `crates/relay-art/recipes/saint.star` is a whole character to copy from: body, suit, plates, ornament, cloth that
swings, a clip and its picture. What follows is how they work and what to expect of them.

`--local` runs a call in the CLI's own process instead of the daemon; `--pretty` spreads the JSON
out. Recipes go in git; `.relay-art/` (pictures) and exported files do not.

What keeps a call safe to make:

- **Names.** An asset, figure or tile the recipe does not have is an error that lists those it has;
  it never answers ok with nothing built. A word that is not there is answered with where the call really is (`words.rs`).
- **Options.** One that was given and that the call never looked at is an error at its place in the recipe, with what to write instead
  (`unread.rs`: `starlib::Bound` marks what is read, the next statement stops on what was not); so is a key of a call that nothing
  reads (`asked.rs`, by what the tool's own schema lists). What Python has and Starlark has not (`**`, `while`, `raise=` as a name) is
  answered with what to write (`words.rs`). A kind or a cloth asked of `tex.like` by its own name ("oak", "linen") is answered with the call that
  paints it.
- **Places.** `"hand_r+x,y,z"` is off a bone in the bone's own axes, `"hand_r^x,y,z"` in the world's, which is what a halo over a head or a
  seat behind a hip wants. `f.bone(at=)` counts from the origin, `f.socket(at=)` from its bone. A camera may stand on the ground:
  `{"from": (x, y), "to": (x, y), "up": 1.7}`, in a call and in a recipe's `render()`.
- **Early.** What the recipe's text can tell is said before anything is built: a name a picture asks for that is not there
  (`render/early.rs`), an open lathe that is cut, and, from the bare body alone, a clip shorter than its moves (`act::soon`). A thing
  worn that is larger both ways than its body, or a lattice that pulls further than what it pulls is long, is refused as metres mistaken.
- **Long ones.** After four seconds a call says what it is at, on stderr or as the MCP's `notifications/progress` (`now.rs`): the body,
  its paint, a clip, a picture. One killed (a memory limit, a kill) is told of with what it was at and what it held, by the
  client that waited for it or, with `--local`, by the next call.
- **Exports.** `manifest.json` lists everything the folder holds from that recipe: exporting some
  assets updates their entries and keeps the rest, and a whole export removes the files of assets
  the recipe no longer makes (named in `removed`).
- **Checks that fail.** An export is refused while a failing check is not accepted, and lists only those, what a viewer sees first.
  `accept` (`--accept '[{"check": "poke", "of": "Robe", "why": "..."}]'`) names one with its reason: `of` is the model, the clip or a
  word of the message (a garment, a bone), and is needed when that check fails in several places. A reason that says nothing is
  refused. What was accepted stands in `manifest.json` and in `.relay-art/accepted.json`, where `ue_film` finds it, until an export of
  that model passes. `force` waives nothing any more: it answers what to send instead.
- **Limits.** A recipe stops after 50 million statements or 60 s (`RELAY_ART_EVAL_STEPS`,
  `RELAY_ART_EVAL_SECS`), with the line it was on. A fault inside a call is answered as an error
  that says so, and the daemon goes on. A picture over 2,048 px a side goes to the agent as a smaller
  copy; `art_film` draws its frames smaller rather than make a strip over 8 million pixels.
- **Versions.** `ping` answers the build's `version` and `engine`. A daemon whose program file is
  replaced (`c/install.sh`) stops once no call is running, and the next call starts the new one.
- **Calls that end** (`jobs.rs`). A call whose client went away ends at the next part, step, tile or sample it comes to, and what
  is finished by then is kept. One that comes to none for 10 s takes a daemon with it that works for nobody else. `stop` ends what its own folder
  (`--root`) has being made; while calls of other folders are at work it is refused, says whose they are, and the daemon goes once
  they are done; `stop force=true` ends those too. Whoever waits for a call that was ended is told who ended it, so one who hears
  nothing had the daemon killed under it, and is told that. With nobody else at work `stop` ends the
  daemon within a second or two and says which calls it `left` and how the graphics card was (`card`): it takes no new work, what
  it is at is waited for, and it is let go of, for a shader that still runs when its program ends is a fault of the whole card,
  the desktop's part of it too. `kill` (SIGTERM) does the same; `kill -9` is for one that does not listen. `stats` lists every
  call and what it is at as `calls`. What goes on for long asks `jobs::go_on()` now and then, and what others may wait for says so with
  `jobs::doing(..)`, or `now::doing(..)` where the recipe is at hand.
- **Write roots.** `relay art` and `relay art-mcp` pass a Relay session's write roots
  (`RELAY_ART_WRITE_ROOTS`); a call on a worktree outside them is refused, as the Blender plugin's
  sandbox refuses writes there.

Threads: a request uses every thread the machine has, unless `RELAY_ART_THREADS` asks for fewer
(`set -x RELAY_ART_THREADS 4`), or the process's cgroup has a CPU quota. The daemon is started by
an agent, so it sits in that agent's scope under `relay-agents.slice`, which gaming mode caps:
while a game runs, a build uses the cap's threads (2 by default) instead of all of them taking
turns (`threads.rs`). `relay-art stats` shows the width a request would get now. Two requests never share a
pool: a thread that waits for the rest of what it split takes up whatever else its pool has to do, and were that another request
which waits for what the first one holds, both would wait for ever.

Memory: besides the parts and assets it keeps (`cache.rs`), the daemon keeps the last few texture
bakes (300 MB) and the noise their paintings worked out (384 MB, `RELAY_ART_NOISE_MB` to change
it), so a recipe edit that keeps a painted model's shape (a colour, a roughness, a layer's mix)
repaints without working its noise out again.

All of it together is held to 1 GB (`keep.rs`). Each store is an `Lru` with a cap of its own, and every use of anything in any
of them is counted by one count; after a call, with its answer already out, what was used longest ago goes, from whichever store,
until the program holds no more. How much it holds is asked of the C library (`mallinfo2`), not added up from what each store says
of itself. What the recipe worked on now used in its last three edits is never let go of for that limit's sake, and where work goes
back and forth between two recipes neither is what the other used: a place of 700,000 triangles is edited as fast as a chair. Parts
and assets have a cap of their own above that, an eighth of the machine's memory (`shelf::room`, 1 to 8 GB). What pictures are made
of (`render/keep.rs`) and the last bodies clothes were made on (`rig/make.rs`) are counted, but go only by their own rules. A new
kind of thing to keep between calls belongs in an `Lru` (`engine.rs`, `Kept`), never in a list that goes by how many it has.

Disk (`~/.cache/relay-art`, a quarter of what the disk has left, 4 to 32 GB, or `RELAY_ART_DISK_MB`; the oldest goes first): every stage of a figure that took over 250 ms, each by all it came from and
nothing else, so that a call with `--local`, or a daemon started anew, makes again what an edit changed and no more: what fell
(`cloth/`), the weights of each garment (`dress/`), the body (`bodies/`), its clips, how its cloth swings (`swings/`, `swung/`), the shapes and hidden faces
of its clothes (`mended/`), its hair (`hair/`, found by the room it grew in, `rooms/`) and the strips of that (`cards/`), the smoke of a still (`smoke/`), the layout and
rays under its pictures (`baked/`, `probes/`), the last painting (`painted/`: a new colour paints its own material's pixels over
it), whole sets of pictures (`maps/`) and what was measured of it (`said/`). They are written by a thread of their own once the answer is out; `--local` ends when that is done
(`shelf.rs`, `later`, `settled`). A stage is a type that says itself how it is written (serde, `postcard`), read by `Engine::had` and
written by `Engine::keep`; `tests/disk.rs` edits one thing at a time and holds what is read back against one made anew, byte for byte. The keys hold the program itself: another build reads none of it.
What was not asked for longest goes first; it is trimmed as it is written, by a call with no daemon too.

What a call takes while it works (`mem.rs`): the C library gives large pieces back as they are freed; sets of pictures that would
take over 1 GB together are painted one after the other; and before a painting begins it waits for those of other calls when both
would not fit into what the machine, or the limit the program runs under, has left. It does not wait for a call that is drawing, so three 4096 px figures at once can still go past 4 GB. While other calls are at work what is kept is held to 2.5 GB.
A finished picture that shows all of one figure is painted no larger than it can show (`Texture::enough`), unless the whole of it is in hand, and its answer says so; files and nearer views have the size the recipe says.

## Solids

A solid is a shape that is still being worked on: `solid.box(..).cut(..).bevel(..)`. The whole chain
is one cached part, built again when any step of it changes. Cuts are made on closed bodies (an open surface is told to `thicken()` first)
and faces a cut made can have their own material (`inside=`). `bevel` works after any cut, on the
edges that point outward. `done(shatter=shatter(8))` gives the whole asset and its pieces, which
fit together, as `SM_X_S00` and on; `done(lods=[.5])` gives `SM_X_LOD1.glb`. A figure's plain `done()`
gives two, `lods=[.5, .2]`, its hair made again for each; `lods=[]` gives none.

## Modelling and generators

`art_spec("modelling")` and `art_spec("generators")` are their whole APIs; `recipes/modelling.star` and `recipes/world.star` use them.
What a maintainer needs beside those:

- **One hook each.** A modelling call is `Solid::Model(Op)`, worked in `model::work`; a generator is `Op::Grown(world::Grown)`. Both are
  parts like any other: cached by content, cut, bent, scattered and mirrored after.
- **A kit** is what a generator of several materials returns: a solid for each, under its material's name. Each part is the whole
  generator run again with the others left out, from the same seed, so parts agree with no state between them.
- **Far away.** `done(lods="auto")` thins a mesh by triangles for its size on the screen, but grows a generator again with its `level`
  one higher: fewer, larger leaves, stones without their bevels, then the wall without its stones. Draws that place things come from one
  row of dice (`Works::d`) and draws that shape them from another (`Works::cut`), so a stone left out moves no other.
- **Grids and edges.** `blend`, `offset` and `remesh(voxel=)` go through the sculptor's grid. Where only one body is near, points are
  put back where the planes of its true faces meet (`form::keened`), so a melted box keeps its edges.
- **Land.** Heights are noise raised by kind, then worn by water (what drains through each place cuts it), by gullies that follow the
  slope and by slopes sliding to rest, from a coarse grid to the full one. It is meshed by halving triangles where the error allows, which
  leaves no seams. `name=` writes 16-bit heights and four masks with the scale and place Unreal's Landscape import asks for; the default
  1,009 places a side is a size it takes. `ue_model {art, landscape: true}` makes it one in the open level ("In Unreal", below).
- **Wind** is a point layer (`model::WIND`) that ends in the vertex colour's alpha: 0 where it is rooted, 1 on everything no wind
  moves in assets that have none. Collision is made only of what does not sway.
- **Letters** are Literata and Geist, cut down to the letters used, under the SIL Open Font License (`assets/fonts`); the elder runes are drawn
  from their strokes.

## Sculpting

What made Blender's props look better than Art's was not Blender: its scripts moved a million points by functions, noted where
they had, and baked all of it onto a light mesh, where Art cut 14,000 triangles with rough boxes and repeated a tile over them.
`sculpt/` does that natively. `relay-art spec sculpt` is its whole API; `recipes/sculpt.star` holds five props made against their Blender
twins (a block, a slab, an altar's top, candles, a sword) and three that never had one (a broken bench, an iron door, a clay pot).

```python
a.add(solid.box((1, .5, .5)).weather("stone", age=.6, seed=5), "Stone")
a.texture({"Stone": tex.like("limestone")}).done()
```

- **Two ways to hold a body.** What takes away or puts on (`worn`, `chips`, `snap`, `drips`) is done on a grid of distances to the skin
  (`grid.rs`): wearing round is the distance blurred and only ever added, a break is the larger of two numbers, a run the smaller. The skin is
  then drawn anew, one point a cell where the planes about it meet, so it comes back closed, one sheet, and never through itself. What only
  moves the skin (`push`, `pits`, `cracks`, `tooled`, `dents`, and all of metal) is done on its points (`net.rs`, `skin.rs`), split until they are
  fine enough; faces a move would turn over are eased. Steps that follow each other share one grid. Sharp thin things (a blade) never go on the
  grid, which would blunt them.
- **How fine.** 620,000 squares over the skin (1.2 million triangles; a block of 1 m: 2 mm), shared out between an asset's sculpted parts; `fine=`
  says otherwise. A grid holds 110 million places at most, then it gets coarser.
- **Sizes** left out follow the body: a cube root of its box, and how thick its walls are (twice its volume over its skin).
- **Marks** are point layers (`mark:broken`, `edge`, `low`, `run`), carried through cut, join, move, bend, dense, smooth and fewer.
- **Baked without asking** (`engine.rs`). `done()` keeps the fine body, thins a copy whose small lumps were eased away first (or its few faces would
  fold over every pit), all smooth, and hands the fine one to `tex::apply` as the detailed model: `.fewer()` on the solid or `done(tris=)` say how
  many. Fields of the paint (cavity, edge, marks) are worked out on the fine body. With no `texture()` the build says `unbaked`.
- **Said when it looks unfinished** (`check.rs`): `coarse` (corners on what should be round stand out by half a millimetre, or by more than about half a pixel of the thing's own pictures where those are finer), and of what is painted,
  sculpted or `close = true` in `art.toml`: `untouched` (a large side dead flat, as it was cut) and `unbaked` (only tiles on it). The build adds one line,
  `unfinished`, naming props with nothing but tiles (not those of a mesh of the maker's own, or whose `material()` is said).
- **Same recipe, same bytes,** on any number of threads.

Against Blender's scripts, on a Ryzen 7 9800X3D with other work running (2026-12-22, release without LTO, one process each, nothing cached):

| Prop | Art: triangles, picture | whole run | peak memory | Blender: triangles, picture |
| --- | --- | --- | --- | --- |
| Block 1 x .5 x .5 m | 41,780, 2048 | 4.0 s | 1.0 GB | 40,000, 2048; 92 s on 6 threads |
| Slab .8 x .8 x .2 m | 40,000, 2048 | 3.6 s | 1.0 GB | 40,000, 2048 |
| Altar's top 1 x 2.44 m | 58,670, 4096 | 7.5 s | 1.9 GB | 60,000, 4096 |
| Three candles | 39,994, 2048 | 4.1 s | 1.2 GB | 45,000, 2048; 93 s on 6 threads |
| Sword | 27,952, 4096 | 7.2 s | 2.3 GB | 60,000, 4096 |
| Bench, five planks | 34,916, 2048 | 2.9 s | 1.0 GB | |
| Iron door, seven parts | 58,366, 4096 | 9 to 11 s | 2.7 GB | |
| Clay pot | 40,000, 2048 | 6.3 s | 1.4 GB | |

All eight in one run: 45 to 55 s, 3.9 GB. Not as good yet: splinters are coarse close to, and a thinned mesh shows small steps at a break's sharp rim under a
light that grazes it; wax, skin and marble let no light in, which is the game material's to do.

Once built, a changed colour paints again in under a second at 2048; the sculpted body stays in the memory cache.

## Models from outside

`art_adopt` takes a model that no recipe made (AI-made from a photo, sculpted, scanned, bought) and makes an asset of it in one call. `art_spec("adopt")`
is the whole API. It writes a recipe of three lines beside the file, so whoever goes on works on a recipe; one that somebody edited is not written over.

- **The form** (`adopt/body.c`): read whole as the viewer reads it, welded, closed (`solid.mend`'s way), pieces inside others and the walls of shut
  hollows left out by winding number, one new skin (`form_fuse`) only where it cannot be closed or `skin=True` asks; then up, front, size, ground.
- **How it finds its look again** (`stuff/adopted.c`): each point of the body has four marks, whether it is the file's skin and where in the file it
  was. Marks go along with every step on a solid, so the look follows cuts, joins, bends and sculpting; a pixel of the new layout asks for its place and reads the
  file's pictures there, with their own smaller steps and what no face shows filled in. New skin takes the mean look near it. No second bake.
- **Light painted in** (`adopt/light.c`): pairs of near places of one hue and different ways to face are fitted with eight direction terms and depth; the
  fit is held against parts it was not made on, and what it explains there is the share taken out. Under 6 % nothing is touched. It cannot tell light from
  paint that goes with the way a face looks (snow on top of things): `unlit=0` keeps all of it. Shadows with an edge stay.
- **Few triangles**: a model within `tris` keeps its triangles; one of flat sides is thinned with its edges kept; the rest as a sculpted body.
  `.mark("fine", field)` gives a place about four times the triangles and twice the pixels each way, on any sculpted body.
- **What is lost**: bones and clips (`art_convert` keeps them), cut-outs (leaves on cards come out as sheets).

A generator is a program of the project's own, named in `art.toml`, never part of relay-art:

```toml
[generate]
command = "~/bin/gen {picture} {out} {seed}"   # no shell reads it; {out} is the .glb it has to write
name = "TripoSG"
licence = "MIT"
seconds = 900                                  # then it is stopped, with all it started
seeds = 1                                      # how many models a picture gets, 1 to 16
```

`art_adopt("dog.jpg", seeds=3)` makes three, one after another, and takes the one whose outline is nearest the picture less what is torn about it. A model
that is there already is not made again. By whom, from what, which seed and what licence are kept in `<file>.origin.json` and in the export's manifest.
As with a build script, whoever writes `art.toml` says what runs.

| Model | Raw | What was mended | Processor time |
|---|---|---|---|
| Beagle (TripoSG) | 30,000 | nothing | 13 s |
| Griffin's head | 30,000 | 469 open edges | 15 s |
| Rubber boots (TRELLIS) | 30,000 | 1,671 open edges, 2 shut hollows | 18 s |
| Lantern (TRELLIS) | 30,000 | 3,144 open edges, 2 inner pieces | 27 s |

## Characters

Everything is in metres, +Z up, facing -Y, with the feet on z = 0; exported files are Y up as glTF
asks. The two-legged templates carry the names of Unreal's mannequin.

- **People ready made.** `human()` gives skeleton and skin in one call: ten kinds (human, child, elf,
  dwarf, goblin, giant, orc, ogre, troll, toon; the three brutes have a skull, a stoop, arms and a hide of their own,
  gums and a tongue that fills the maw, great hands that hang half closed, `human/brute.rs`, and a body laid muscle by muscle over its bones on a back that `hunch=`
  bends, 0 to 1, `human/sinew.rs`), sliders for frame, muscle, weight, age and 27 parts of the face, `hair()`
  and `face("blink")`. The shape is a field of muscles, bones and creases (`human/field.rs`), meshed as
  the left half, evened to triangles sized by what they are for (fine at eyes, lips and fingers), cut
  open at the eye and the mouth and mirrored, so the two sides are the same to the bit. Eyes, teeth,
  tongue, brows, lashes and each lock of hair are pieces of their own; the head has a material of its
  own. Weights come from where a point is along each joint, not from the nearest bone.
- **Heads of people** (`human/scan.rs`: human, child, elf, dwarf, giant) come from scans of real heads: a mesh of 6,472 faces for the left half and sixty
  ways people differ, each a standard deviation, from [ICT-FaceKit](https://github.com/ICT-VGL/ICT-FaceKit)'s light model (MIT, © 2020 USC
  Institute for Creative Technologies; `assets/scan/LICENSE`). `seed=` throws how far somebody goes along each, `masc`, weight and each slider go the way
  real faces do that have more of it, and the total is held to what people are. What nobody scanned has (a child, great age, a pointed ear) is the
  cage's own change, carried over. Every point knows its place on the cage's usual head, so paint, hair, brows and hats lie as before. The ball is moved
  up to the lids and they lie on it; blink, smile and the rest are the scans' own shapes. `assets/scan/make.py` writes `head.bin` from the model.
- **Heads from the cage.** The head of a goblin, orc, ogre or troll (`human/head.cage`) is a sculpted control cage, not melted shapes: 690
  points and 640 faces for the left half, rings of edges round eye, mouth, nostril and ear, smoothed three times by
  Catmull and Clark's rule and solved so that the smooth surface goes through the written points (`cage.rs`). Sliders push regions of it
  (`bust.rs`), and a face's shapes push the same cage, so every shape is smooth and exact at each level of detail; a lid turns
  about the ball. `cast.rs` lays the neck's rim on the body, where the neck is slender, and spends triangles where
  the smooth surface is missed most, lids, lips and nostrils first; below 2,400 the cage itself loses points where they are missed least.
  `tris=` is the whole figure: eyes, teeth, brows and lashes are paid out of it first, with fewer in a small one, then the head, and the body has the rest. The base is written by hand for this tool
  and is of no person. `face="old, gaunt, broken nose"` (`words.rs`) and `seed=` move the same
  sliders, so what they give can be worked on; the two sides always differ by a millimetre or so (`uneven.rs`). Horns and snouts
  melted in are meshed where they stand out of the head and lie on it (`lump.rs`).
- **A face's paint** (`tex/visage.rs`) goes by where a place is on the usual head, kept on the mesh as point layers, so
  red cheeks, brows and folds lie right on whoever's face it is: zones of red, yellow and blue, blotches, pores by zone, folds by age,
  moles, oil; brows, stubble and scalp drawn hair by hair along `growth.rs`, which strands may ask the same. A head
  gets 3.6 times the body's pixels a metre.
- **Flesh that hangs.** `fat()`, and `human(weight=)` past 1, lay rolls on the body before it is meshed
  (`human/fat.rs`): each is a strip of flesh that hangs from a line on the skin to a lower one, with a
  crease under it where skin meets skin (`human/roll.rs`), marched outward over what is there already, so
  they fit any build. A place on a roll takes its weights from where the roll hangs, eased in from the
  crease, so folds close when the body bends and are not torn; the belly rides on the thighs, a slit
  keeps the legs apart, and upper arms stand off a wide trunk in every clip (`rig/girth.rs`). It is of
  `human()` alone, and the same on both sides. Under a belly that hangs `tex.body`'s shorts go below it.
  Head and body stay on each other whatever hangs there: the check `neck` (`rig/neck.rs`) is an error when their rims are over
  a millimetre apart, or when skin is drawn to the seam in edges eight times as long as the net's usual ones.
- **Hands and feet** (`human/hand.rs`, `human/foot.rs`) are built from their bones out: a finger is three
  lengths with joints wider than what is between them, a pad under each and a web to the next; a foot falls
  in one line down five rays into toes that stand apart, by the mean measures of men's and women's (a test holds them). Nails are laid by the skin marks, a plate in a fold
  (`hide/marks.rs`). The bones say what holds each point (`hand::Holds`), evened out over the mesh, so a web
  stretches in a fist. Both have twice the pixels a metre of the rest (`uv::CLOSER`), and a body asked for
  under 22,000 triangles spends fewer on them.
- **What shows through the skin** (`human/muscle.rs`, `human/strand.rs`): muscles, tendons and bones as strands,
  each a row of places along and round a limb or the trunk with a width and how proud it stands, laid on the skin
  of the body as it is, so they fit any frame. `muscle` and little `weight` bring them out. They are finer than the
  triangles of a body for a game, so from `size=2048` a `human()` is made a second time at 200,000 and baked into
  its normals (`person` in `engine.rs`); `light=False` leaves that out.
- **Drawings on skin** (`f.ink`, `hide/ink.rs`, `hide/motifs.rs`): the skin about a place is laid flat by walking
  over it, each point placed by those before it, or unrolled round a limb, where a band is stretched to close. The
  drawing is a field of distances, sharp at any size of picture; `Is::Drawn` reads it by a face's corners.
- **What a skin has on it.** `skin()` puts lines, pores, veins, scars, warts and more on any figure
  (`src/hide/`). They are found on the finished mesh, by its bones and, on a head, its face: a crease is
  walked over the surface across the limb or round the feature it belongs to, and drawn a pixel at a
  time as a height and a tint when the figure is painted. So they cost no triangle, an edit of one makes
  no body again, and without `texture()` there is nothing to see (the check `skin` says so). Finer than a pixel they fade and do
  not shimmer.
- **Blood, wet and dirt.** `stain()` lays drops, blots, runs, smears, mud, grime, dust, sweat or the
  greys of the dead over whatever is outermost at a place, skin or cloth (`src/hide/stain.rs`). Drops
  fly one way or out from the middle, each run is walked down over the surface to a bead, dried ones go
  brown and flake at the rim. Coats of the picture, so no triangle and no second material.
- **Mouths, eyes and horns anywhere.** `maw()`, `eye()` and `horn()` work on the finished skin of any
  figure (`src/rig/graft/`): it is made finer there, cut along a line, and the lip, gums and throat are
  sewn on ring by ring, so skin and throat are one closed surface with one set of weights. A maw is as
  large as the body faces out for, and rays keep its throat inside. Each tooth, horn and eyeball goes with
  one place of the skin, so it never bends. `human(without=)` leaves out head, arms or trunk with their
  bones. A clip that needs what is not there (a hand to wave) says so. `recipes/flesh.star` has two creatures
  whole: a drowned glutton, and a belly with a mouth on an old man's legs.
- **Hair is strands** (below), but where a recipe says `solid=True` or the kind is toon: there each lock is a piece of mesh.
- **Beasts ready made.** `f.beast("wolf")`, `"dog"`, `"cat"`, `"lion"`, `"horse"`, `"deer"`, `"boar"`, `"bear"`, `"rat"`, `"dragon"`, and on two legs
  `"raptor"` and `"wyvern"` (`rig/beast/`), is the same for beasts: bones, skin over an
  anatomy, a head with lids, lips, teeth and tongue, weights, face shapes. `kinds.rs` holds each kind's own proportions, all in heights at
  the withers: where the blade, elbow, wrist, stifle and hock sit, trunk and neck as rings, each leg's outline, the muscles that show, the
  skull; `build.rs` the sliders over them. The flesh goes through the same field, mesher, evening and mirror as a person's
  (`human/field.rs`, `human/skin.rs`). What stands clear of the skin is a mesh of its own: claws, horns, a crest, whiskers, wings (arm, four fingers,
  membrane held at the flank), and hair long enough to have a shape: locks over a long coat (`Fur`), mane, forelock and tail (`Hair`).
  `coat.rs` says of any place which way hair or scales lie there, how long and how thick; paint, locks and anything that draws strands
  read it, so they lie the same way (`Hide::hair(place, normal)`, metres in and out). Once painted, a beast with hair grows its coat from it
  as strands, unasked (`groom/coat.rs`): short on face and legs, long at the neck, hanging where a mane or a horse's tail does, each strand
  of the colour the paint has at its root (`tex/tone.rs`). `f.groom("fur", ...)` says otherwise how it is to be, and `f.beast(hair="solid")`
  keeps the locks of mesh. A game gets it as layers and strips. The layers (`groom/pelt.rs`) are the skin's own surface twelve times over itself wherever hair
  grows, face, ears and paws too, each farther out along the hair's lie, up to 3.4 of the groom's cm; one tiling picture of hairs says how high each reaches and a
  layer's vertex colour how high it is, so they thin outward, and has the coat's colour as well. Strips lie over them only where the coat is longer than 3.6 cm (`TALL`). A coat has 126,000 triangles unasked, three
  quarters of them its layers', and never more than half of what `done(tris=)` gives the figure; `f.groom("fur", tris=)` says another number. A sparser version has fewer and coarser layers, and under 12 % of
  the triangles it is the painted skin with a few strips for its outline. Unreal gets a material of its own for both, `M_Art_Fur` (`unreal_py/art_fur.py`), rough and plain as here: `"cards": True` in a picture's `of` shows what a game has. Under it all, on legs, face and in the ear the hair is baked into the skin's own pictures (`rig/beast/nap.rs`: colour, height, roughness), each as fine as the picture is there (`uv.rs::FINER`: skin under long hair is laid half as fine as the rest, legs half as fine again, feet twice), grown by the
  same `Hide::hair` as the strands, so that no place is bare. Strands and strips go
  with the bones and with the shapes of the face (`Groom.stir`). A coat is drawn by the strand while a pixel is under 6 mm, which is a whole
  animal in a picture; farther off, and in a game, as strips (`groom/lay.rs`). A strip is cut along the
  lie: from a root through strand after strand that lies in line, until it is some six times as long as wide, and then the next is begun from a hair none
  covers yet, so that they lie like tiles; as narrow as its triangles allow. Its picture has the locks of those strands in rows, few hairs side by side, each with a
  point, a width and a shade of its own: a lock that ran together into one point would be a leaf from farther off; it is made as light as the skin's paint is there, its roots ragged,
  so that no line shows where strips begin. Over the edge of a furred ear hair grows outward; in its hollow none is long enough for a strip. The material says `coat`: it lies on a body, so Unreal lets no light through it.
  `motion.rs` is what such a body does by itself in every gait and act: shoulder blades that ride with the forelegs, wrists and hocks that
  fold in the swing, a neck that nods, a tail that follows, ears that go back at a gallop, wings that lie shut along the flanks and spread
  for a roar or a leap; and `fly()` on its own wings. `Kind.stands` says whether what is before its hind legs is two more of them, arms
  with a person's bone names (a raptor) or wings alone (a wyvern): on two legs it strides as a bird does, on its toes, hips over the foot
  that bears it and the tail against its head, and its arms are the first two of the same four limbs, that never stand. A hoofed animal's back bends less in the gallop than a dog's.
- **Bone that grows out of skin.** `crust()` strews plates in space and brings them down onto the skin
  (`src/rig/graft/crust.rs`), so a body of few triangles and the fine one its pictures are made of have the
  same. The skin itself is made finer there and moved out; each plate hangs on the bone that has most of it
  and stays stiff, the cracks take up the bend. What is bone and what is sore skin is painted on the skin's
  own material from marks the mesh carries, so the edge is sharp at any count of triangles.
- **Joints that keep their shape.** `twist()` adds helper bones under the limbs (`lowerarm_twist_01_l`,
  `calf_half_l`), hands them part of the skin and writes their motion into every clip, so a game needs
  no rig code for them. A pose a game makes itself (its own IK, a ragdoll) does not move them; there
  Unreal wants its own twist correction on the same bones. Skin kept round a joint against rest, by
  volume, without and with them (`tests/human.rs`):

  | | without | `twist()` |
  |---|---|---|
  | Elbow 90° / 130° | 84% / 76% | 93% / 88% |
  | Knee 90° / 130° | 88% / 78% | 100% / 97% |
  | Hip forward 90° | 88% | 99% |
  | Arm forward 80° / rolled 80° | 90% / 86% | 96% / 92% (96% with `count=2`) |
  | Palm turned 90° / 160° | 91% / 83% | 94% / 89% |
- **Skin.** Muscles (`cap`, `egg`) hang on bones and melt into one closed skin. Each remembers its
  bone, so weights come from the muscles and are smoothed over the joints: at most four bones a
  point, summing to one. Thin gaps between two parts melt shut: keep fingers and thighs apart.
- **What is worn or held.** `add()` at a bone or a socket rides that bone, and stands in a socket's own
  axes just as a game would hang it there. `add()` at a point moves as the skin under it does.
  `wear()` cuts clothes out of the body's own skin, so they bend exactly as it does, and leaves out
  the skin they hide. It suits a body of one skin; on an imported body that is already dressed in
  many shells it picks up all of them. `weights(path)` copies weights from another body.
- **Checks.** One root at the origin, bones of both sides, sides that are named for the side they
  are on, points held by nothing or by a bone far away, more than four bones a point, size, feet on
  the floor, and which way it faces.

### Hair

```python
f.hair("tousled", "#5b3a1e", beard=.4)                 # a cut, its colour; brows, lashes are there anyway
f.hair("long", "#2f7f8c", length=.9, tip="#7ff0f0", wind=(4, 2, 0))
f.groom("fur", "#6b5a48", on="Collar", length=.03)     # and brows, lashes, moustache, goatee, stubble, on any head
```

`groom/` grows it (`relay-art spec hair` lists what a call takes).

- **Kept as guides.** `comb.rs` walks some hundred guides from the scalp, a step at a time: combed along the head by the cut, then
  falling, or going with the wind, out of what lies under them (skin, clothes) and below what presses on them (a hat). A head of
  90,000 strands is those guides and 40 bytes a strand: which three guides it goes by, its large and its small lock. Its points
  are made when they are asked for, from the guides as they stand in a pose. All luck is from a strand's own number, so
  the same words give the same hair on any number of threads.
- **Where long hair falls.** From a parting it rises before it falls; what grows in the front third comes down before the shoulders, the rest
  down the back, and drawn back it goes over the ears. The edge on the skin is of short fine hairs, and closer along a parting,
  as one looks into it there. Long hair waves from beside the face on, for above that its weight draws it straight, and neighbours wave nearly together.
- **Grown by places of the face**, not by numbers of one skull: the hairline, the brow, the rims of the lids and the beard are asked of
  the face `human()` made. On another body the head is read off the skin its `head` bone holds; there brows and beards need `lines=`.
- **Drawn** (`render/hair.rs`) as round lines in a tree of their own. Light off a hair, through it and back round its inside
  is Marschner's, as Chiang has it; what goes through many hairs is reckoned from how dense the hair is (Zinke's dual scattering)
  and not followed, which is where the speed and the quiet come from. `"exact": true` in the tests follows it. A strand thinner than a fifth
  of a pixel is drawn as fewer, thicker ones. Where a pixel is wider than 1.2 mm of a person, which is a whole figure in a picture of 1,000,
  the strips of a game are drawn instead: there they look the same and cost less.
- **For a game** (`groom/cards.rs`, `sheet.rs`) small locks that lie together become one strip, a dread a tube, a hanging plait three of them that go over
  and under each other; the most seen get the most triangles. Under them lie a few wide full ones, so that between two one sees hair; loose hairs have strips of their own, and so have the
  short ones at the hairline. Curls closer than 3 cm are on the picture, and the strip goes along their middle;
  round wider ones it winds like a ribbon, with its face outward, over full strips that hang straight. A point of a strip hangs on the bones of both places
  of its guide that it lies between: by the nearer one alone, a lock that swings is bent into a zigzag. One picture a material
  (2048 or 4096 a side) holds real strands drawn flat, tuft by tuft with gaps between, for from a metre away tufts are what is seen: colour with
  alpha, normal, and (occlusion, roughness, how far across the picture the hair goes on its way down: a half is straight down). Each hair is a little
  rougher or smoother than `extras.relay.hair.rough`, which tells it from the next. A strip takes the picture drawn for one as wide and as dense, or a
  part of it, so a hair is as thick on each; the roots on it are laid where its own are, so that a parting stays a line. Under it lies a cap, the scalp with roots painted on it that thin out at the hairline. Each lod is cut anew from the
  same strands. A wide curl's first strip is a band of all its hairs, with a round back. Under a beard, and as all of a stubble, lie patches of short
  hairs drawn on the skin's own shape. Strips are in the mesh like all else, so weights, face shapes, `.glb` and Unreal need nothing more.
- **Strips are lit as the hair on them** (`render/hair.rs`: `Strips`, `Sheaf`, `combed`), not as cloth: where a ray meets one it meets a hair of the
  picture's colour that goes the picture's way, with the hair round it as dense as the strips say (`extras.relay.hair.dense`: how much hair there is over
  what is shown of it). So a picture of the strips is as light as one of the strands, within a tenth. Of a thing there are many of (a crowd) they are cloth.
- **Moved** (`groom/sway.rs`): what hangs free of the head is gathered to at most 8 lines of 2 to 5 bones, and those swing in each clip as a
  rope does (below, "Cloth that swings"), out of the body. Wind and water add waves with whole turns in the clip, so a loop still closes.
- **In Unreal** the strips get `M_Art_Hair`, of the engine's hair shading: which way a hair runs, how light strays in it and how much comes
  through. Its mask is dithered: as many pixels as hairs cover, others in each frame, which temporal smoothing (TSR, TAA; on by default)
  makes thin hair of. Without it (FXAA, MSAA) it shows as grain. It reads the way of each hair from the picture too.
  Near by a hair of the picture is there or not, as it is cut here (`Cut`), so that brows are hairs and no haze; a strip throws the shadow of
  so many of its hairs (`Casts`), not of a board; the cap under the strips has no shine and is darker; and `Richer` keeps chestnut from the
  grey the engine makes of it. The engine throws no light from hair on hair between strips, so every point of one says how much gets to it
  through all the hair round it (`Air`; the first number of the second UV set): `Open` darkens colour and shine by that, which is what sets one
  lock off from the next. Dark hair strays little (`Strays` goes by its colour), or its crown is straw. `Density`, `Shine`, `Spread`, `Strays`, `Deep`, `Vary`, `Uneven` of its instance are to be played with too.
- **By the strand in Unreal.** Beside a figure with hair the export writes `SK_X_Groom.abc` (`groom/abc.rs`: Alembic, written by hand): up to 50,000
  strands of a head, 200,000 of a coat (nearly all of a face's, three in ten where it is long), 27,000 of a beard and every brow and lash, each as much wider as there are fewer, with its own colour at each
  point. A coat by a maker's own numbers (`skin=`, `m.strands(real=True)`) has every hair that was asked for (`strands=`), as thick as was said. Beside the `.abc`
  lies `SK_X_Groom.json`: how many hairs, and which materials of the mesh are the strips they stand in place of. In a file that `write()` made those
  strips are a mesh and a node of their own, `<name>_Strips`; the Unreal import makes one asset of both.
  Long hair, a mane, is by drawn locks (`m.strands(locks=)`, `c/groom/locks.c`): the maker draws the middle of each, and the hairs that fill them and the
  strips for games without hair are made of the same ones. `m.write`
  puts those of `real=True` beside the `.glb` in the same way, with `SK_X_Groom.json` saying what is in them. `ue_model {art}` makes of it the engine's own groom (`unreal_py/art_groom.py`): `GR_X`, `GRB_X` (what holds each root to the skin),
  `MI_X_Groom` (of `M_Art_Groom`) and `BP_X`, the figure to put in a level: strands at its first version, its strips from the second on, never both.
  A maker's own coat gets a grid for its shade (voxels), without which it is one flat white. Both, strands and strips, are held against Cycles' picture of the same
  hairs (dark, brown, grey and white balls of fur in the sun, under a sky, in open shade, under a roof, by a lamp). Some things no asset can say, only the project
  (`[SystemSettings]` of `DefaultEngine.ini`; the import says so once and sets nothing): `r.HairStrands.SkyLighting.IntegrationType=1` (Unreal's own takes the sky from the eye's side
  alone: half again too light in open shade, or black), `r.HairStrands.SkyLighting.SampleCount=4` (looks as 16 do) and `r.HairStrands.Voxelization.Virtual.VoxelWorldSize=0.8`
  (at 0.3 a bear's coat has more cells than there are, and patches of it flicker), and with Lumen `r.Lumen.ScreenProbeGather.RadianceCache.ClipmapWorldExtent=500` with
  `.NumClipmaps=6` (hair has its light from the probes in the world alone, and by the engine's own those see nothing nearer than 1.8 m: no light from the ground under it; the price is stronger blotches of light on walls in the first seconds, so weigh it). The strips of `m.strands` say in the file that they are hair (`extras.relay.strips`, how wide
  their picture is; `material(strips=)`), and are `M_Art_Fur` there: hairs finer than a pixel cover as much of it as they are, and are not cut to paper scales.
  Each hair has a way of its own along itself in the normal picture, so that it shines from somewhere else than the next one, and the material says its light is wide across the hairs and
  narrow along them (`KHR_materials_anisotropy`, .85, no turn): a band that wanders with the light. Blender reads both; `M_Art_Fur` reads the normal picture alone, as Unreal's anisotropy is for
  default lit materials and these strips are not; relay-art's own pictures have the normals and no anisotropy either.
  A hair has two lights, a narrow white one off its face and a wider one that was inside it and has its colour; all of it white was a grey film over a brown coat. The file says
  both: what the plain face throws back has the hair's colour (`KHR_materials_specular`, `_ior`), and a thin coat over it is the white (`KHR_materials_clearcoat`). One number of the maker's
  rules both, `rough` (the smoother quarter of its picture: roots are rougher, and not seen to shine): groomed hair, to .55, has both whole (the smoother, the narrower); from there they fade and spread, and from .85 no white is left. Before, a dry coat of .8 kept the
  whole white one and shone along its back like frost. By the same hairs drawn one by one, black ones throw as much light back as brown: how dark a coat is does not come into it. `coat`,
  `coat_rough`, `ior` and `specular` in a strip's look rule over that (`coat=0`: no white). `M_Art_Fur` takes the same `rough` from the picture. Read again,
  neither is the maker's own gloss. What no viewer shows as it is: strips throw hard shadows on one another, and a .glb cannot say that one
  throws none. In Blender the gaps of a shag are a tenth as light as the coat, among real hairs near a half; neither paint nor light let through mends it, and both made the whole coat darker. In Unreal a coat's gaps are as light as among real hairs. There too
  light let through the strips in the coat's own colour was tried, and nearer to real hairs by the numbers: of two pairs of blind judges one had it better on pale coats, the other too orange, all four worse or the same on dark ones.
  `SK_X` by itself has strips at every distance. It needs the plugins Groom (`HairStrands`) and Alembic Groom Importer (`AlembicHairImporter`), both off
  in a new project; without them the import says so and brings the strips. The strands go with the skin at their roots: they do not swing.

Weak: hair does not lie on hair as it swings, only on the body; strips show as strips where few of them stand alone in front of light, and at the parting,
which ends in steps.

## Shoes and gloves

`f.shoes(kind, mat, ...)` and `f.gloves(kind, mat, ...)` make a pair on the feet or hands of any body with the mannequin's bone names, whatever its
size (`rig/shoe/`, `rig/glove.rs`, what both share in `rig/fitted/`, the words in `star_fitted.rs`; `relay-art spec figures` lists them).

```python
f.shoes("combat", "BlackLeather")                                    # ankle riding combat shoe turnshoe sandal
f.shoes("riding", "Leather", cuff=.08, slouch=.6, straps=1, mats={"sole": "BlackLeather", "metal": "Brass"})
f.shoes("pump", "RedLeather")                                        # in high heels: pump bootie dress_boot thigh_boot wedge heeled_sandal
f.shoes("combat", "BlackLeather", heel=.10, platform=.03)            # any closed kind stands up in one; shape= block stacked stiletto cone wedge
f.gloves("gauntlet", "Leather", trim="Brass", cuff=.16)              # fitted fingerless work gauntlet mitten
```

- **How a shoe is made.** The foot and leg are measured (length, width, instep, the leg's thickness all round), and from that a last is made: one
  smooth closed form with a toe box, never five toes. The upper is one sheet of rings over it; caps, counters and facings are parts of that
  sheet raised by a leather's thickness, so nothing lies in the same plane. Sole, welt, heel, laces, buckles and stitches are pieces of their own. A
  sandal's straps are drawn taut over the skin itself; a `heeled_sandal` is the same on a pump's shank and heel, its bed narrower and the straps
  thin, two over the toes and one round the ankle. The right shoe is the left one mirrored where the bones are.
- **The body is raised, the foot is not pressed into the sole.** All of it, cloth and plates and painted maps too, is made barefoot with the sole
  under z = 0. Then `Figure::raised` lifts skin, bones, sways and holds by `lift` (half the sole's thickness and nearly half the heel's; `lift=` says another), once, before
  any clip is made. So the soles are on z = 0, clips plant them there, and the foot-slide and ground checks need know nothing of shoes. The root stays on the floor.
- **A high heel stands the foot up in it.** That is one more than 3.4 cm over the sole and the platform (on a foot of 26.5 cm); a lower one leaves the foot
  flat, as it was. The shoe is made on the flat foot all the same. As the body is raised, an `Arch` (`rig/shoe/arch.rs`) bends foot, shoe and
  the hem over them together: down from the heel along the shank, flat again at the ball, the skin behind the ankle drawn after it. How steep follows
  from the heel and the foot's own length, 62 degrees at most, and an error says the highest heel this foot can take. Under it is a
  sole with its shank and a heel or a wedge of its own (`rig/shoe/post.rs`). The skin in a thin shoe is pressed in to its leather and hangs on the shoe's bones.
- **No bone is turned for it.** Only the ball's bone is put elsewhere and the body stands higher, so with its foot bone at rest a shoe stands flat on
  heel and ball. That is why a clip from elsewhere looks right: "foot flat" in it is the shoe flat on the floor. Bring one in with `use()`, which
  sets the hips higher and tips the foot less at push-off than a bare one. A barefoot clip played in an engine as it is has its own hips' place in it, and this body
  sinks by its heels. In Unreal set the translation retargeting to Skeleton for all bones but root and pelvis and to
  Animation Relative for the pelvis, and let no retargeter line up the foot bones. (That is by its rules: it was not tried there.)
- **Clips know of it** (`Figure::pitch`, `Figure::heels`). A walk takes shorter steps, sets heel and ball down nearly together, sways more and bobs less, the
  back a little hollow; a foot is tipped by what is left of its way (`feet::worn`); kneeling, lying and hanging feet too. `use()` puts a barefoot clip on
  a body in heels and the other way round, and takes the heels' height off the hips while a knee or the seat is down. A `.glb` keeps
  both numbers in `asset.extras.heels`, so that holds for files too; a `base()` in heels takes no second pair.
- **On any body.** Feet that stand a little over the floor or in it, as grown ones may, are stood on it. What is taken from the skin is taken from this leg's:
  on big feet the other one is nearer than its own side is, and on long arms a hand hangs beside a boot. A leg of few long
  faces is cut finer under a boot that lies on it (`grow::finer`), as fine as its own length asks and never to more than four times its faces and 60,000; a
  base's shapes move the points put in as they do those beside them. A body whose legs lie down at rest is refused shoes, with what to do. Gloves need fingers to go by, and say so.
- **Weak:** a blunt heel grown from one bar bulges over the edge of a pump, and a goblin's makes a lump in a thigh boot. The hands of a goblin or a dwarf
  reach the floor as it kneels, and slide there; the finding `touch` says so. Children and dwarfs, barefoot, lean out past their knees for a third of a second on the way to hands and knees, and giants and
  dwarfs that stay on their heels are said to fall back: `balance` counts a foot by its sole, not by a thick instep that lies on the floor.
- **Weights** come from the leg's own skin, evened along the sheet, so ankle and ball bend without a pinch; the sole bends at the ball only.
- **What is in it is left out**: the bare foot, and trousers that go into a boot. Trousers over a shoe are brought clear of it, and what they cover of
  it is left out. `tuck=` says which. That is for clothes added before the shoes, and for trousers added after high ones; other cloth added after them falls on the figure
  in its shoes, so it lies over them. What still comes through is the finding `poke`, as for clothes.
- **How a glove is made.** The hand is laid out straight with its fingers apart, each finger felt all round and made one tapered tube, the palm and the arm one
  form, and all of it melted together, meshed, cut, hemmed and sewn there. Each point is put back by the bones it hangs on. A
  mitten's four fingers hang on all four by how near they are, and a hand in one closes as one (`Hand::together`).
- **Grips** are worked out on the glove's skin, not the hand's, so `f.gloves` works with every `f.grip` with no other word.
  A thing of the forge says where its handle is (point layer `mark:held`: 1 where the first hand goes, a half on the rest), so a sword that is
  put on a socket by its guard is gripped below that, a second hand goes further down it, and guard and blade are none of what is measured for
  the fist. A gauntlet's lames are never taken for what is held, and a hold no finger reaches is an error of the build.

## Tailoring

What makes a suit look made: creases, raised panels, piping. `relay-art spec armour` is the whole API.

```python
SEAMS = f.seams("princess", "sleeve")
f.wear("Suit", ["spine", "pelvis", "clavicle", "upperarm", "lowerarm", "thigh", "calf", "neck"], out=.005, folds=1, seams=SEAMS)
f.panel("Bodice", "White", ["spine_04@0!", "spine_03:.5@50", "spine_01@52", "pelvis:-.9@0!", "spine_01@-52", "spine_03:.5@-50"], trim="Gold", layers=2)
f.panel("Cuff", "White", f.ring("lowerarm_l:.6") + f.ring("lowerarm_l:.85"), trim="Gold")
f.cord("Gold", SEAMS, wide=.004)
```

- **Creases** (`rig/crease.rs`). A suit is the skin moved outward, so it has no more cloth than the body has skin, and real clothes do: a sleeve is cut
  long enough to bend. How much more, and which way, is asked of the body: it is put through its own range of poses (`rig/range.rs`), and where the
  skin stretches in one of them the cloth has to have that length to spare in rest. The sheet is subdivided (Loop) and finds the shape that holds its
  spare length with the least bending while the body holds it lightly and never lets it in, the way a thin sheet on something soft buckles; how broad
  the creases come out follows from the fabric's stiffness, or `crease=`. Lines in `seams=` are held to the body, so the cloth puckers beside them. A trunk's cloth creases at under half that: it slides over
  a belly where a sleeve gathers. What poses do not know, `pulls=` says: lines the cloth is drawn tight along, each from where it is held (an armpit,
  a clasp). It has some length to spare across each, most near the start and none at the end, and starts out folded there, so a crease runs down it.
  Hems lie flat. The folds go into the normal map through the same bake as a sculpt; `fine=1` also gives the game's mesh one cut in four, enough for
  the broad ones to show in the outline. It is worked out once: a change elsewhere reuses it.
- **Panels and cords** (`rig/panel.rs`). The outline is laid on the skin, every point of the body near it learns how far inside it is, and the body's own
  surface is cut along the lines where that number is what the edge needs (its foot, its crown, where it meets the panel), so an edge is as smooth
  as the outline and there is nothing to line up. It is raised over whatever is worn there, spans hollows by `stiff`, and bends with the body, which
  a plate does not. Each lies on what was put on before it. `on="Helm"` lays one on a solid that a bone holds instead of on the body.
- **Suits of two tones** (`star_suit.rs`, `tex.suit(f)`). A pattern is closed curves through places of the body, so it lies the same on any `human()`; the
  body's are drawn as their left half and mirrored, a limb's are drawn on the left and mirrored. Which side of the nearest curve a place is says its
  tone, and how far off it where a rib, a stud or a stitch goes, so one garment carries the whole pattern over its seams with no shell a patch.
  Arms go by their own curves: hanging, an arm is nearer to the side than to its own cut. A place past a thorn's point is as near to both of its
  sides; the one it lies more squarely beside decides (`tex/way.rs`).
- **Hats** (`forge/hat.rs`, `f.hat(..)`). Every kind is a profile taken round a ring measured on the head: its brow, its width and depth, how far back it goes. The
  ring is as wide as the head there wants, so a hat sits on a child and on a giant. A circlet lies on the skin itself. What goes on it, a crest, tassels,
  is a kit put at its front or sides by the same measure. It is held by the head's bone.

## Armour and ornament

Armour fits the body it is made on (`rig/plate.rs`, the ready pieces in `star_plate.rs`; `relay-art spec armour` is the whole API).

```python
f.armor(["full", "helm"], "Plate", trim="Gold", without="fingers")
f.plate("breastplate", "Plate", trim="Gold", keel=.02)            # one piece, any word of it said again
f.plate("Guard_l", "Plate", along=["lowerarm_l", "hand_l"], over="lowerarm_l", hold="lowerarm_l", both=True)   # one's own
```

- **How a plate is made.** It stands round a line through some bones (or a point, as a helm does). Rays from outside find the skin, the
  clothes and the plates under it, all round and all along; a sheet is drawn taut over what they find, as stiff as `stiff` says, and put `out`
  metres off it, more where the skin slopes. So it spans hollows, as metal does. It gets an inner side, a rolled rim, rivets, a keel, flutes, lames.
  The planes it is measured in turn along its line no faster than they can: on the inner side of a bend two of them would cross within the
  plate, and it would lie on itself there in a strip that looks the other way.
- **What it hangs on.** Each lame moves whole, by its own share between the bones of the first and the last: nothing bends. Lames that slide get a
  bone each, whose turn is that share of the joint's (`rig/harness.rs`): mixing two bones' places would shrink and shear a plate. Faulds and tassets
  hang: in every frame of every clip they fall plumb, then lift until they are clear of the thigh under them, with some weight to it (in
  the thigh is what has some of it further out from the bone: a place over the edge of its plate is not). A pouch or a scabbard is hung after them and lies on
  them as on the leg; once the cloth of a clip has swung it is worked out again as what it is, a stiff thing on a strap (`rig/pend.rs`): a pendulum as long as
  the thing is, moved by how its belt gathers speed, rubbing on what it lies on, held to its strap, and pushed out from under whatever is outside of its
  inner side then: the coat as it flies, a tasset, a thigh, the seat, the floor. What lay over it when it was made (a cloak) is not in its way, nor are arms.
  A round is swung until it repeats. Where the lowest lame of a skirt would stand up over the lip of a knee's plate, those above it rise with it. A plate over a knee or an
  elbow is part of what that rests on (`rig/parts.rs`), so a plated kneel has the poleyn and both feet on the floor. A sabaton's lames each turn by what the foot under them does, for a foot bends in one place,
  and gives outward by what comes up under it there. The lames above one that rises rise with it, up to the first: none is pressed into the shoe. In `go()` a foot
  in lames is tipped 54 degrees on its toes, not 68. Two plates that hang side by side meet in the middle. All of this is
  written into the clips as they are made, so a game needs nothing but the bones. Skin and clothes well under a plate are left out. What still comes through in a clip is the finding `poke`, with the plate's name: each covered point is put where it is to
  its plate now and asked of the plate as it was made, so a suit of 60 plates costs one tree and not one for each pose.
- **How many triangles** (`forge/light.rs`). A figure with a `texture()` has every sheet and kit made twice. The whole make, with its border's step,
  roped edges and rivets, is only what the pictures are baked from; the figure gets the same sheet by the rows and columns its shape needs, thinned to
  within a millimetre for a breastplate and less than half of one for a finger's scale, its inner side coarser still, though it is looked at every
  few millimetres and stays as fine as it was where it would come out through the other. What is held or hangs from a belt, and every kit on an `Asset`,
  keeps to 0.15 mm: its outline fills a screen, and there a normal map hides nothing. Rivets under 3 mm, stitches and
  the wire round a grip lie so close on something else that they are in its pictures alone. Its points face as the whole make does there, and
  its rows stay further apart than what was thinned away between them, so no strip of it can turn over. How a point looks counts as
  well as where it is, for the inner side is a millimetre behind the outer.
  `f.done(full=True)`, or no `texture()`, keeps every triangle.
  `f.done(tris=)` thins the whole once more, after its pictures are baked (`solid.rs`, `thinned`): creases may go for that, but never an edge at which
  a picture is cut or one material meets another. A face with a corner on another piece of the picture shows a strip of everything between the two.
- **Fingers.** One scale over each bone, whose upper end is a ball about the knuckle there (`cap=80`): it turns under the lip of the scale before it, or
  of the plate on the back of the hand, so nothing opens in a fist. Each stands a little nearer to the finger than the one before it.
- **A collar** is narrow lames round the neck over one broad plate (`yoke=.52`, the share of the last lame). What the shoulders take of its length they take
  of that plate, so the lames above it stay level. A vambrace under a gauntlet ends inside its cuff.
- **A gorget** is three plates: `gorget_neck`, three lames that stand round the neck, and under it `gorget` on the chest and `gorget_back`, hinged on the left
  shoulder and shut by a hasp with a turning pin on the right (`strap.rs`, `shut`). A word for `gorget` is for the plate on the chest; the collar takes its lames and rims.
- **Cloth under plates** (`rig/press.rs`). A plate that is strapped on is made round the cloth as its straps draw it in (`drawn`), and the cloth then goes in under it
  (`strapped`), between its points too. What hangs, a tasset, is made round the cloth as it hangs.
- **Where blows land** (`mark:struck`): shoulders, knees, elbows and fists, and what looks up or ahead. Metals put their dents and scratches there, and rust stays off it.
- **Room in the picture.** On a figure with plates what hardly anybody sees, the inside and under another piece, is laid out up to three times coarser, and small lames up to twice finer (`uv::SEEN`).
- **A word for a whole suit** (`flutes=`, `rim=`, `cusp=`) is of its great plates: fingers, the back of the hand and the foot take it as far as they are large
  enough, and flutes are never deeper than a fifth of how far apart they are.
- **Lames that slip** (`rig/slip.rs`). A turn alone would lift one end of a shoulder's lame through the one over it, for a shoulder is not round about
  its joint. In every frame each slips under the one above by the least that keeps its sheet and its rivets below that. A gorget's, held above and below, give half each.
  Of what hangs, a lame that would lie through the one above it pushes that one round on its straps (`harness.rs`).
- **Order.** Clothes added before a plate are under it; cloth that falls on the figure afterwards lies on the plates. Plates are made in the order they
  lie on each other (`above`), whichever was asked for first: a gorget rests on its breastplate.
- **What is drawn on a plate** goes by how it would lie flat (`forge/sheet.rs`, `lays`): along its middle by the length it really has there, unrolled where it
  goes far out as it goes down, and left as it was where that would only pull it out of shape.
- **What closes it.** What is open at its side, one's own plate too unless it lies on another, gets leather straps with a buckle, a keeper and rivets at both ends (`rig/strap.rs`): each is drawn
  taut round the plates and the limb, as the hull of what rays find there. Bare hands and feet get gloves and shoes under gauntlets and sabatons.
  `armor("belt")` is such a strap all the way round, its buckle in front: of the material it was asked in, or of the straps' in a set.
- **Helmets** (`forge/helm.rs`). `f.helmet("armet")` is made on this head of sheets that overlap: skull, bevor, visor with sights and breaths, neck
  lames, each with its thickness, a turned edge and the shadow between them. The visor is on a bone "visor", so a clip opens it.

Ornament is drawn, not tiled (`ornament/`, `tex/orn.rs`): `tex.engrave(...)` finds the panels of its material by itself, a plate by what its
corners say of it, a flat face by its plane, a cloth by its piece, and draws for each: bands follow its edge, a medallion takes its roomiest place, and
filigree grows into the rest as circles that touch, the largest first, each turning the other way from the one it grew from, with leaves and buds in the
gaps. A panel that is the same on both sides gets a pattern that is. With no `fill=` it draws in ranks (`ornament/rank.rs`): a plate that has a
good share of its material's surface and room for it gets one main motif in a field of its own (a drop, an ogee, a lozenge), the plates after it a
small one, the rest only their borders, and between them stays plain metal. Of a piece of armour in lames the great plate and the
outermost lame have a border and one of them the motif, however the design is said: with a gilt line on every lame none stands out (`every=True` puts it there). What is long and draws in to one end, a blade, has
a field by its guard that runs out to a point, and is bare from there on. All of it is of one `family`, so a suit reads as one hand's work. `how=`
says how it is done: etched and gilt on a dark ground, raised, cut, inlaid or pierced. `solid.openwork(...)` is the same design as wires, joined into one piece.

Mounting (`rig/mount.rs`): `f.add(medal, "Gold", at="spine_04:.5@0")`, a place with degrees round its bone, puts a thing on the outermost of what is
worn there. A grid of 25 by 25 looks down on the ground under it: the thing is turned to that ground's mean slope and stands on its highest point, or
with `bend=True` each of its points goes as high as the ground is there and out along its slope, so lace lies over a chest.

A solid that is shut and that a bone holds, a helmet, may say `hide=True`: the head, hair and clothes inside it are left out. `.add(b)` puts pieces
together as they are, where `+` cuts them into one skin: forty beads take no time.

Lines (`star_lines.rs`, `tex/way.rs`): `tex.inlay(f.seams("suit"))` lets gold into a suit along the seams a tailor would sew. `f.seams` knows some
thirty by name; `f.line(["spine_05@50", "pelvis@10"])` and `f.ring("calf_l:.3")` are one's own, by bone, share along it and degrees round it. Such a
point is a place inside the body and the way out from it, so the same line is right on a thin body and a stout one. It is looked for on the material
that asks for it and lies there under a cape or a plate; a ray that goes three times as far as the line's others has met something else, a chest
from an arm, and the line is broken there. A line mostly without its material under it is said in the build's notes.

## Hard things: blades, fittings, fasteners

`forge.*` (`src/forge/`, `star_forge.rs`; `relay-art spec forge` is the whole API) makes what a smith makes the way it is made: by drawing sections
along lines, with every corner of it laid out flat as it is drawn, so ornament and wear know where they are.

- **Swords** (`blade.rs`). A blade is a section (diamond, fuller, hollow, lens, single) taken along its length, narrower and thinner as it goes, with a
  ground facet that ends in an edge of a few tenths of a millimetre and a point where the facets meet. Guard, grip and pommel are separate: a wire
  wrap starts and ends in a ferrule, leather is wound over cord, the tang is peened over the pommel.
- **Scabbards** are made from the sword they are for, so it fits. On a figure one hangs from the belt by its own bone and is kept plumb in every clip.
- **Fittings** (`fit.rs`). Hinges turn on a pin through knuckles that take turns; a hasp comes down over a staple, which a lock goes through.
- **`forge.fasten(a, b, kind)`** (`fasten.rs`) holds one part to another. It finds the faces of `a` whose other side lies on `b` (rays through `a`), walks
  round each outline a little in from its edge, puts one in every corner and shares the rest out evenly between, and drops those with nothing under
  them. A face that lies on `b` in less than half of itself is a lath across others: it gets one in the middle of each place where they
  meet, or two from corner to corner where there is room. A weld follows the line where the surface of `a` leaves `b`: where the signed distance to `b` goes through nought over the triangles of `a`.
  If the two do not touch, the error says how far apart they are.
- **Blades in the round** (`horned.rs`: `forge.blade`, `forge.ornament`, `forge.wing`). An outline laid along a spine that may turn, bend and lift; across it a
  section with an edge, a bevel and a ridge, tapering to the point. A cluster is blades by their place round a stone in its setting, a wing is
  rows of feathers with a quill and split vanes, each a little over the next. They stand up out of what they are put on (`at=`, `sink=`).
- **Hung things** (`charm.rs`: `forge.tassel`, `forge.medallion`) hang plumb from the belt as a scabbard does, or sit at the side of a hat.
- **What a belt carries** (`carry.rs`). A pouch, a flask and a quiver have loops that go over the belt, and hang from it as a scabbard does.
  With a plate `belt` on, they hang from that and not at the bone's height (`mount.rs`, `Ground::at_belt`), and lean out until they are clear of the
  tassets under them, and stand off until what is over the belt is clear of the trunk (`Ground::clear`); more than 60 mm of that is an error that names the plate.
- **Gauges** (`gauge.rs`). A dial's lines, numbers and name, a knob's skirt and white line, a switch's plate: `scale=(from, to, every)` is all one says.
  The print stands clear of the knob, whose size it is laid out by; the name is over it, or far enough below that the knob does not hide it from above.
- **Guns** (`gun*.rs`, `star_gun.rs`; `relay-art spec guns` is the whole API). Nine kinds for games (a western's single-action revolver is one, and `cowboy` or `six-shooter` finds it): how they look outside and how they visibly
  move, no brands and nothing inside. Each is put together on a bench in millimetres (`gun_bench.rs`): milled from an outline with holes, drawn along
  the barrel, turned, or skinned over rings, then eased and cut, every solid shut. The corners of an outline are laid out so that easing never turns one
  inside out. `gun_parts.rs` has what several share (barrel, rail, screws, trigger, grip scales let in between straps along one line that the frame ends at too, magazine, sights), `gun_short.rs`, `gun_west.rs` and `gun_long.rs` the
  kinds, `gun_fit.rs` what goes on them and where. What a word changes is a number there, not another model.
- **A gun that moves** is `figure.gun(..)`: each moving part has a bone where it turns or slides, hands, muzzle, ejection port and mounts are sockets,
  and `gun_act.rs` keys Fire, Reload and Inspect on those bones, by where the parts really go. The magazine leaves along its own well, the revolver's
  cylinder turns by one chamber, the hammer falls as the trigger ends its way. Fire and Reload leave the root still, for a hand to move.
- **How a gun is painted** (`gun_paint.rs`): its finish is one coat over steel, gone by its wear at outer corners alone
  (`Field::Proud`, `tex.proud`: rays down from a little over the surface miss it where a hand or a holster would meet a corner, and meet the walls of a slot); what the hand holds is a
  material of its own (`Grip`) with its hold painted in: stipple on polymer, diamonds on rubber and wood. Glass, the dot and what glows stay materials of their own.
- **Said when it is left out** (`loose.rs`): `unfastened` is a sheet of metal that lies on something larger with no nail, rivet, screw or small part near.
- **Cut and chipped.** `tex.engrave(how="cut")` with no `metal=` is grooves in the metal's own colour, bright at the lips the graver left and black where the
  wax stays; `metal="gold"` lays gold in them. Paint on steel and iron goes in torn chips, with a rim of red primer and bright metal inside.
- **Where it wears.** What a hand holds, a chape that drags and the lip of a hasp say so in a point layer (`mark:use`), which the ready materials wear
  first; an edge in the shelter of something else wears last. Blows dent what is a sheet, an armour's plates and a helmet (`mark:beaten`),
  and no blade; dirt keeps to the few millimetres round a rivet's head and along a rolled edge, where no cloth gets at it. `a.used(at, r=)` says the same of any asset, a point or a line, and is read a
  pixel at a time (`Field::used`), so it needs no points in the shape. `tex.like("steel", kind="blued")` is a skin that rubs through there.
- **A strap ends on something** (`lash.rs`): `forge.strap` folds its ends round the rings its line ends in and sews them, or rivets them down.
  With `on=` (a solid, a kit or the asset so far) `forge.wire` and `forge.strap` make the joints themselves (`tie.rs`): a wire ends in an eye through
  a riveted lug, in a collar or in solder, a strap in a loop through a staple.
- **Put down** (`render/rest.rs`): `"rest": true` on a thing in a picture lays it on the side of its hull that is nearest to how it was turned and that
  its weight stays on; a turned thing without it that hangs over the floor or would fall over is named in the picture's notes.
- **The edge of mail** (`rig/rings.rs`): `f.wear` in a stuff named mail hangs a row of real rings in each hem, 54 triangles a ring; the woven ones are in
  the fine tile. Under a whole suit of plates no hem is seen, so there it is only done when asked (`rings=True`).
- **What a picture says**: the notes of a render name an empty grip, an end that stops in the air and metal that nothing holds, as the build does.
- **A lamp's glass** (`lamp.rs`): `forge.chimney` is blown, a wall with a bead at each lip, and stands in a gallery whose springs lean on it.
- **Carving** (`carve.rs`): `forge.carving` is one skin of heights over a plane, leaves, stems and flowers of it each a field of its own, the highest
  taken; its rim stands steep and is drawn in under its edge, so it casts a shadow all round and nothing of it is stuck on.
- **Works** (`works.rs`): `forge.burner`, `cage`, `column` and `typebars` are put together of parts that bear on one another: bars beaten flat and
  riveted to hoops, a rod through a gland that fits it, a shaft between two blocks, a slot for each type bar.
  `forge.handle("leather")` is a padded strap sewn round its middle, its ends folded through two eyes screwed down.
- **A clock's face** (`gauge.rs`): `forge.clock` sinks the dial under its bezel, bows the glass over the hands and sets them by one time, so the short
  hand stands between its hours. Ink and enamel are kept to a quarter of the usual thinning error (`light.rs::hair`), or a letter shows its corners.
- **What nobody could put there** (`loose.rs`, check `buried`): a screw or rivet of `forge.fasten` under a part put on later is named with its line.
- **Boards** (`wood.rs`). `forge.boards` and `forge.chest` are put together from boards, each a part of the asset by itself: the wood's grain is laid along
  the longest way of a part, so it runs along each board and its end grain shows only where that was sawn. Corners are worn unevenly; a broken
  board ends in splinters on both sides of the gap (`mark:broken`: pale, dry, all fibres). The walls of a chest pass each other's ends row by row.
- **A letter off its key** (`loose.rs`, check `off_centre`): three marks or more that sit off the middle of the small face they lie on by over a
  seventh of it are named with how far. One letter alone has its middle at `at`; words stand on their line, `solid.text(.., mid=True)` centres them.
- **A pattern that runs with the part** (`Lie` in `tex/field.rs`): paint chips and pile go along a part's long way through the solid, across on its
  ends (`Combed`: no seam); threads, brush hairs and creases along each piece as it is unrolled (`Piece`). Neither stretches at a band or a dome.
- **Wood beside iron** (`Field::Beside`): how near a material of metal lies, for the ink that iron and oak make.
- **An end in the air** (`loose.rs`, check `loose_end`): a bar, a wire or a strap whose end touches nothing is named with its place and how far it is
  from the nearest part.
- **A plate that is read** (`forge.nameplate`): its letters are fitted between its rivets, and refused in words when they would be too small.

## Weapons

Beside the swords, `forge.axe`, `mace`, `hammer`, `spear`, `halberd`, `dagger`, `bow`, `arrow`, `crossbow`, `staff` and `shield` (`src/forge/arms/`,
`star_arms.rs`; `relay-art spec weapons` is the whole API) make 54 kinds of weapon, each a kit in one call, each plain, fine or ornate (`dress=`).
Nine lines make one that is ready for a game: the call, an asset, `texture(forge.paint(kit))` and `done(lods=[.4, .12])`.

- **How they are drawn** (`body.rs`). A head is a plate between two outlines: its thickness falls to a ground bevel of its own material (`Edge`) and
  ends a few tenths of a millimetre thick; sides that cut nothing are eased. Hafts, limbs and shafts are sections along a line. Every corner is laid
  out flat as it is drawn, as a sword's is, and what a panel has room for says so, which is where `engrave=` goes.
- **Dress** changes what is on it, never what it is: iron, bare wood and hammer marks; then collars, langets and brass; then gold let into the steel,
  a carved haft, pearls and stones. Outline, reach and grip stay, so one set of clips and hit shapes does for all three.
- **Paint** (`forge.paint`) is a dict for `texture()` by the weapon's kind and dress, so another stuff goes over any one of them with `|`. Wear starts at the
  edges; what a hand holds is polished; a shield's boards each have a tone of their own under its device. Its stones are no picture but a stuff light goes through.
- **Where hands go.** The strong hand is always at the origin, and on what takes two it is the rear one, the other ahead of it. `forge.grips` gives that and every other place by name (the other hand, nock, rest, tip,
  strike, muzzle), and `forge.rig` makes a socket of each. `forge.hold(f, kit)` puts it in a figure's hand by its grip, not by its
  middle, with the second hand where it takes two; `both=False` takes a pole where it is in balance. Behind a shield's boss the boards are cut away, so a fist has room on the bar;
  a kite and a heater hang on two straps, far enough off the arm for the plate on an elbow. The second hand comes from behind a pole and from under a stock.
- **What moves** is a part with its pivot where it turns: a bow's three bones a limb and the two halves of its string, each a chain of short stiff pieces, a crossbow's limbs, nut, trigger and
  windlass, an arrow, a stone in a crescent. `forge.moving(kit, name)` is one of them alone, its pivot at the origin; `forge.rig(f, kit)` is all of it on a
  figure with its clips. A string keeps its length: the turn of the limbs is solved for each key so that its halves meet at the nock, and where a limb
  curls back the string lies on its skin and comes off it piece by piece as it is drawn.
- **How heavy.** Plain ones are 2,000 to 20,000 triangles, ornate ones up to 42,000; `detail=` takes that up or down before anything is drawn, and
  `lods=` after.

## Robots

`f.robot(kind)` (`src/mech/`, `star_mech.rs`; `relay-art spec robots` is the whole API) makes a drone, a spider, a humanoid or a walking mech
with its own bones, paint and clips, in some eight lines. `crates/relay-art/recipes/robots.star` has all four.

- **How they are built** (`kit.rs`, then a file for each). Every part sits on one bone and never bends: plates with a groove round them, drums and
  forks at the joints, bolts, slots, a hatch. A plate that is said for the left is made for the right too, the lettering the right way round.
  A bolt or a letter is set down on the plate that is under it, also on a round one. A test holds every piece to its own bone's others.
- **Rams and hoses** (`hold.rs`) are laid after a clip is settled, also one written by hand. A ram has a bone at each end, and each is turned to
  look at the other. A hose has five bones between its two nuts: it leaves both the way it is screwed in, and hangs with the length it has.
- **Triangles** (`tris=`). The robot is made anew at a lower level of detail until it fits: round things get fewer sides, small work is left out.
  `done()` thins the result to `lods=[.5, .2]` by itself; `lods=[]` leaves that out.
- **Clips** (`moves.rs`). Each frame puts the feet first, where the walk's plan has them, then bends the legs to reach. A foot that carries stays
  where it is, and the body leans and sinks over it. A spider has two sets of legs that take turns. `speed` changes the length of a step and how
  many there are.
- **Paint** (`paint.rs`) goes at the edges first, over a primer that shows round what is bare: `wear=`. `dirt=` is dust, runs, dark corners and
  mud as high as the robot wades; guns and outlets are black with soot. How large a chip is goes with the size of the robot.
- **In the game.** `manifest.json` has a box for each bone with much on it (`figures[].collision`), for simple collision, and an event for each shot,
  blow and step. What glows has bones of its own, so shutting down can put it out. A mech's missiles have theirs: in the attack they leave their
  tubes, and are back behind the lids once those are shut.
- `forge.robot(kind)` is the same thing standing still, as parts for an `Asset`.

## Fish and what else lives in the sea

`f.fish(kind)` (`c/fish/`, C only; `relay-art spec fish` is the whole API) gives a figure its bones, skin, fins, paint and LODs, and `clip.swim(act)` moves it. There
are 15 kinds of five builds: a tail and fins, flukes, wings, arms, a bell. `crates/relay-art/recipes/sea.star` has one of each build and three shoals.

- **How they are built** (`body.c`, `disc.c`, `soft.c`). A fish is a line of sections from its snout to where its tail fin begins, read off a side and a top view. Its mouth is
  cut into that and lined, its fins are rays that are told one by one, and a lid shuts over its gills. `bulk= head= fins= tail=` change the measures, and all is made anew.
- **How they swim** (`moves.c`). A wave runs along the body: each bone turns by the slope of the wave where it is, so that nothing slides, and the wave is as fast as the way it
  goes asks for. Fins, lids and jaw go with it. A ray has two waves out along its wings, an octopus a wave in each arm, a jellyfish a pulse of its bell.
- **Paint** (`coat.c`, `scales.c`) is put where marks on the skin say how far along and round it a place is, so any coat fits any kind. Scales are laid in rows
  that overlap. The skin has a clear film; the fins are a stuff light comes through, in Unreal two-sided foliage and in Godot backlight.
- **A shoal** (`shoal.c`) is one mesh without a bone. Two more UV sets say of each point how far along its fish it is, which fish that is and how far out on a wing, and
  the material works out where the fish is by now: `M_Art_Shoal` in Unreal (world position offset), `relay_art_shoal.gdshader` in Godot. All wear one picture of 1024.
  800 sardines are 64,000 triangles and one draw. A sparser version is the same fish made plainer, so it wears the same picture.

## Vehicles

`f.vehicle(kind, state=, color=)` on a Figure (`src/vehicle/`, `star_vehicle.rs`; `relay-art spec vehicles` is the whole API) makes one whole: car,
pickup, truck, motorbike, armoured carrier, rowing boat, sailing ship, hovercraft, spaceship. `forge.vehicle(..)` is the same standing still, for an Asset.

- **Bodywork** (`shell.rs`). A body is one smooth surface (a cubic B-spline over a grid of points) unrolled to metres. Doors, bonnet, wings and glass
  are outlines on it, cut out with a gap of a few millimetres between them and a rim that is rolled in, so a panel line is geometry and catches light.
  Every point keeps the surface's own way out, not its triangles', so a reflection runs over a gap unbroken.
- **What moves** (`rig.rs`). Each part that moves is on a bone that stands where it turns, and hangs on nothing else: `wheel_*` rolls on `hub_*`,
  which steers and springs. Points (`seat_1_l`, `hand_l`, `muzzle`, `waterline`) are sockets for a driver, an effect, a sea.
- **States** (`coat.rs`, `wreck.rs`). *Clean* has wear on the edges that are touched, down to primer and metal. *Dirty* has mud thrown up from below,
  dust on what faces up and what rain made of both. *Wrecked* changes the shape: blows push the sheet in and crease it (triangles are split there first),
  glass is gone but for its shards, tyres are pressed flat, wheels, oars and masts are missing, planks are stove in, sails hang in rags; then soot
  where it burnt, rust that starts at edges, and paint the sun has bleached. `seed` says where. The bones stay the same, so a clip for one fits the other.
- **Clips** (`moves.rs`): `drive`, `steer`, and one for all that opens. They are ordinary clips; `f.clip()` adds more, and a game may turn the bones itself.
- **Paint** is a texture like any other (`f.texture()` after it replaces it), with a clear coat on what shines. Clean paint is `Paint`, any other `OldPaint`,
  because a coat holds for a material wherever it is used. `texture=False` leaves plain colours, for a quick look.
- **For a game.** 46,000 to 130,000 triangles by itself and `tris=` for any other number: points are then set wider everywhere, no part goes missing.
  Sparser versions at a half, a fifth and a sixteenth. Collision is one convex body a bone, as for any figure, or `collide="hull"` for a parked one.

## Furniture and rooms

`room.*` (`src/world/room/`, `star_room.rs`; `relay-art spec rooms` is the whole API) makes furniture as a joiner does, board by board, and rooms from
pieces that snap to a grid. A piece is one call and a style: `room.chair("worn")`, `room.kitchen("modern", units=["tall", "base", "sink"])`. The four
styles are not four paints: a medieval chair is pegged oak, a modern one bent and slim, a worn one has lost its varnish and some of its stuffing, one of a
station is plates on a column.

- **The bench** (`shop.rs`). Every board of what has a grain is a part of its own, so the grain runs along it and no two boards match; stones, bricks and
  slabs share nine tones. Rims are round where hands go, edges broken as a plane leaves them. Cushions are stuffed (`Pad`): crown, sag, folds from
  the seams, buttons that pull in. A blanket is cloth that fell on the bed.
- **What moves** is a `Mover`: a name, a pivot, an axis, how far. `room.build()` makes `SM_<name>` of what stands still and one asset for each door,
  drawer, lid, casement or seat, its origin on its hinge or its middle, and puts it with `kind="Moves"` and `axis`, `turns` (degrees) or `slides`
  (metres). `open=` stands them open.
- **Paint** (`paint.rs`) knows each stuff in each style: lacquer over wood, enamel over iron that rusts where it chipped, a rug knotted in borders
  round a medallion, the backs of books. `age=` is wear, dirt and years at once. `it.paint()` is the same for `a.texture()`.
- **Walls** (`shell.rs`) run from x = 0 to their length with their face at y = 0 and their body behind it, so walls put end to end leave whole metres
  inside. Every second row of stones and boards reaches into the next piece, where a neighbour's runs on. A wall with a hole stops a body with
  boxes round the hole. Doors and windows stand where their wall does.
- **Whole rooms** (`plan.rs`). `room.whole("tavern")` lays out a tavern, bedroom, cell, laboratory or office on tiles of 2 m, lights it by its own
  lamps, candles and windows and adds three pictures of it. A larger `size=` leaves more floor.
- **How many triangles.** `detail="mid"` or `"low"` makes a piece with fewer from the start; sparser versions for far away are grown again in
  the same way, with fewer steps round what is round and without nails, pages and laths. `recipes/rooms.star` has some of each.

## Animation

A clip is a list of things done in order, each on what is there so far. Turns are degrees from rest
about the *model's* axes, never the bone's own, so the same numbers mean the same on any rig.

- **Walks and runs** (`walk(speed)`) plan the feet on the ground first and carry the body over them.
  The sole's own skin rolls over the floor from heel to toe, so nothing slides or sinks. Two legs,
  four, or any set with its own beats.
  What is above a person's legs is `rig/stride.rs`: every size in it goes by the speed for those legs (v / sqrt(g l)), so a child, a
  man and a giant go alike. The free hip drops and goes ahead with its leg, the chest turns against the hips, the head corrects for
  both, the weight goes over the foot that stands. A run leans from the ankles (7 degrees at a jog, 19 at a sprint) with elbows about
  square and loose fists, stands 42% of its cycle at a jog, a third at a run and a fifth at a sprint, and the foot in the air goes where thigh and knee take it
  instead of along an arch.
- **Manner** (`rig/manner.rs`, `style=`): eighteen words (proud, tired, old, sneaking, drunk, heavy, elegant, wounded, pushing, wading, balancing ...) each a row of one table: how it leans,
  sinks, lifts its feet, opens its arms, carries its head, how uneven its steps are. The same row bends walks, runs, stands, idles and the guard an act starts from.
  `walk(kg=30)` adds what kilograms do to that row: before it (`stance="carry"`) the body leans back from them, on a shoulder or its back it goes
  under them; steps get shorter and quicker, knees give, feet stay low and wide, arms hang on to it. A load counts by the size of who carries it.
- **Hands at rest** (`rig/loose.rs`, `rig/lap.rs`): a free hand has a relaxed curl, tighter the faster it runs, and its fingers follow the wrist
  a beat late. One that comes to lie on a thigh is brought down until its palm is on what is worn there, and each finger bent until it touches.
- **Recorded movement** (`rig/taken.rs`, `assets/motion/`). On those planned feet, what a body does from its hips up and with the leg that swings is as people
  were recorded to do it: an even cycle of 32 moments for each walk, run and walk back, the mean of a take's most usual strides, said in angles and leg lengths, so it
  fits any body with a person's bones. The laws of `stride.rs` say how all of it grows with speed, load and hill; the recording is laid on as what it does
  otherwise than they say at its own speed. With no `style` it goes between an easy walk and a hurried one; `sneak`, `limp`, `heavy`, `proud`, `drunk`, `old`, `cocky`, `angry`, `happy`
  and `sad` have takes of their own, the other styles the plain ones under their words. Whoever stands sways as somebody stood, and `block()` with something long in the hand
  goes as a sword was put in a blow's way (`acting/recorded.txt`). Not recorded, so still written by hand: cuts, thrusts, sideways steps, sitting, lying, creatures on four legs.
- **Whose movement that is.** Both sets are [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) and changed here (`assets/motion/LICENSE`): *100STYLE* by Ian Mason, Sebastian Starke and
  Taku Komura (2022, <https://doi.org/10.5281/zenodo.8127870>), and the recordings of *Touché: Data-Driven Interactive Sword Fighting in Virtual Reality* by Javier Dehesa, Andrew Vidler,
  Christof Lutteroth and Julian Padget (CHI 2020, <https://researchdata.bath.ac.uk/754>). **A game that ships such clips names them in its credits.** So nobody misses it, a clip says it
  under `did` (`recorded`), a figure and its entry in an export under `credits`, and the .glb in its own `asset.copyright`.
- **Turning** (`rig/turning.rs`): `walk(turn=60)` goes round a curve, `walk(path=[...])` along a line,
  `start=` and `stop=` lead from and to a standing pose, `turn(90)` steps round on the spot. The way
  is planned first, each foot is put down on it as it goes at the middle of its stand, and the root's
  heading follows it. The body leans by as much as its speed on that curve asks (the turn's pull against
  gravity), the head looks ahead round it, and a body that starts or turns shifts over the foot that stays.
  Who gets going leans into it; who stops brakes, leant back on knees that give, more the faster it went, then
  swings once past how it stands and settles: after a run the clip goes on for most of a second.
- **Reaching** (`reach`, `aim`) solves two bones exactly and longer chains by turns. Near full stretch it
  slows down instead of snapping straight; what it cannot reach is a finding with the distance.
  With `body=True` (`rig/whole.rs`) hips, back, heels and shoulders help where the limb alone is too
  short: the least they must, feet held, the middle of the body's weight kept over the feet (`art_rig`
  says by how much in `did`).
- **Resting on something** (`rig/touch.rs`, `touch()`): feet, knees and shins, hands, elbows, seat, back and head are parts of
  the skin (`rig/parts.rs`). When one is near a surface and hardly moves it rests there; while it does its lowest skin is on the
  surface, nothing of it is in it, and what touches does not slide. Between two stays it goes as the clip has it, moved over by
  as much as the one it leaves and then the one it comes to, and clear of the floor. The pose for that is found by least squares
  (`rig/settle.rs`), all joints at once, each giving as readily as a body's does: hips and back first, elbows and knees
  about their hinges, none past its end, no bone longer; then every frame is held to those round it. A hand that would lie in a
  knee lies beside it. `did` has each stay's sinking, floating and sliding before and after, in millimetres. A 41 s take of
  342 bones takes 3 s, a 13 s one of 100 bones 1 s (16 threads, load 9).
- **Down and up** (`rig/go.rs`, `go()`): a move is where hips, back, feet and hands go and when, sized by the body's own bones and
  skin, and what rests from when until when; `touch()`'s search then puts the skin there. The way from one pose to another is
  the shortest through those a body passes: to its back by way of a seat on the floor, to its front by knees and hands. Time goes
  with the root of size: a 5.2 m giant takes 1.8 times as long as a person. The hips stay over what carries the body: over the knees while
  both feet are off the floor on the way to its heels, and over one knee the further the more the free leg weighs. Before it lets itself down
  on its front each hand steps ahead to where the ribs will lie.
- **What stands round it** (`rig/stage.rs`, `scene()`): solids or files in the figure's space, for `touch()`, `go("sit")`, `reach()`
  (a hand goes over an edge, not through it), cloth that swings, the checks and `art_film`. No file has them. `go("sit")` looks for a seat over the
  whole depth behind its feet: the nearest run of it as high as one sits is stepped to, half a metre at most; a thing beside it is an error that says where
  its middle should be, as is a clip shorter than its moves, both tried on a bare body before anything it wears is made (`act::soon`).
- **A hand's turn in words** (`rig/palm.rs`): `reach(.., palm="up", fingers="front")` turns the hand so that its palm looks and its fingers
  point there in the model's axes, whichever hand it is and however the arm brought it; `fingers=` gives way where both cannot be. `rot=` with
  either is refused: each says the whole turn.
- **Another body's clip** (`use`) pairs bones by plain name (Unreal, Mixamo, Blender and plain ones;
  `map=` for the rest), tells left from right by where they are when a file names them the wrong way
  round, turns each bone as the other's turned, scales its way over the ground by leg length, and
  puts the feet down where they stood. Hands may miss what they touched on a body of other
  proportions: add a `reach()` after it.
- **Motion capture put right** (`rig/clean.rs`, `clean()`): poses that leap away and back within a
  tenth of a second and bones that flip over and back are mended; each bone is smoothed over as many
  frames as its own noise allows, so a still arm is smoothed wide and a blow not at all, and a clip
  that does not shake is left as it is; the floor is put where the feet stand and each stand held to one
  place. On asking, a loop is cut out of a long take, a steady wander taken out, and keys left out to a
  stated error (linear keys, written to the `.glb` only where they say something). `art_rig` gives the
  numbers before and after in `did`. What it cannot know it leaves: a body that sways slowly over its feet
  may have meant to, and a foot that goes more than 15 cm while low is taken for a slide that is meant.
- **Hands that hold** (`rig/grip.rs`, `grip()`; `rig/grab.rs` for a clip's own): the thing's surface where the hand is to have
  it is cut into points, and their spread says how thick it is, which way it goes and whether a hand goes round it. From that
  comes the kind of grip (power, pistol, hook, pinch, tripod, ball, flat; a word forces one). The thing is laid in the palm until
  skin and surface touch, each finger bends joint by joint until its own skin does, and the thumb is found by least squares, its pad
  across from the fingers. `did` has the gap of each finger in millimetres and the attach transform for the game. One at rest
  holds in every clip, the second hand on the same thing too. In a clip the hand goes there, has it, puts it down or hands it over.
- **Acting** (`rig/acting/`, `idle()`, `strike()`, `block()`, `dodge()`, `jump()`, `hurt()`, `fall()`, `gesture()`): an act is a
  handful of key poses in the body's own terms (hips in lengths of its leg, arms by where the hand is from the shoulder), each part of the body
  arriving a little before or after the next, hips first and hands last. A blow is wound up the other way; one told `at=` a place is solved to
  hit it, and what the arm lacks the feet step. Every blow, hit taken and longer gesture is a table of poses in words (`acting/blows.txt`,
  `acting/scores.txt`) and not code: on its way up, wound up, half way, at the hit, past it, still creeping while it is held, on its way
  home. The hips leave the top of a blow some 0.07 s before the hand. A jump's way in the air is what gravity makes it. The time of all goes with the root of
  size. Blows in a row lead into each other. The hands and what they hold are kept out of the body afterwards.
- **Where the floor is not flat, or not there** (`rig/roam/`; `art_spec("moving")`): `walk(slope=)` turns the flat plan of the feet to the
  slope and lets steps, lean and knees follow it; `walk(over=)` puts each planned step on what `scene()` has there, moved a few centimetres to
  where a sole lies best, laid at its slant, and swings it clear of what is between. `stairs()`, `climb()`, `swim()` and `fly()` are planned
  the other way round (`roam/body.rs`): limbs *hold* places (a rung, an edge, a tread) from when until when, hips, chest and head have key
  poses, and arms and legs are solved to what they hold, going round what is in the way in between. Afterwards the skin of hips, knees and feet is
  measured against the thing each frame and pushed out of it, smoothly. Hands are closed on a rung or hooked over an edge by their own skin
  (`roam/hold.rs`). A fall, a jump and a drop take as long as gravity makes them. What is gone about on is made with the move and stands in the
  clip's scene. Times go with the root of size, distances with the legs and arms. A loop stays on its spot and says how far it `goes`; hands
  and feet in it are checked as if it went there. One clip can hang, then pull up, on the same edge; acting goes on where the climb ended.
  A long foot takes as many treads at a time as it needs (`by`, when it is not told). What a hand has in it goes over the shoulder onto the back
  before that hand climbs and comes back after (`roam/stow.rs`); it is there from the first frame where a move does not begin standing (a drop, a
  vault, a loop), and stays there after a hang. A move down goes over the edge of the floor it began on, which stays where it was walked on.
  `speed()`, `trim()`, `reverse()`, `mirror()`, `use()` and `then()` take along what a clip goes over, holds and stands on.
  Weak: a pull up and a shimmy are one way of doing it, always the same foot first; a child's head comes 1.6 cm into the ledge as it goes along
  one; a quick walk (1.6 m/s) over a thin curb of .30 m has a knee some 3 cm in it; acting and `go("sit")` know the floor and not what stands on
  it, so one who sits down at the foot of stairs sits into them; the water is a level and not a thing (no splash, no drag on cloth); wings are
  beaten by turning their bones, so feathers do not spread. Not there: getting on and off a rope or a cliff, and holds put where a game has them (a cliff's are its own; `seed=` moves them). `wading` parts no water and slows nothing.
- **Faces** (`rig/face.rs`): expressions over time, a line of text or its sounds as mouth shapes, eyes that lead the head, and blinks that come by themselves.
- **Polish** (`rig/polish.rs`): `overlap()`, `arcs()`, `exaggerate()`, `alive()`, `beat()`, `ease()`, `copy()`, `blend()` with the feet in step and
  `then()`, which steps a foot that must stand elsewhere. Before a loop that stays on its spot (an idle, a guard) `then()` only leads into it and
  ends at its first frame, so the game's own idle goes on from there; `whole=True` plays it. They work on any clip, brought-in ones too, and move its events along.
- **A set for a game** (`rig/set.rs`, `locomotion()`): idle, walk and run each eight ways, starts, stops, turns and the three parts of
  a jump, all in step. `manifest.json` has `blend_spaces`: each clip's speed and direction. Clips carry `events` (footsteps, hits, cues) that the Unreal
  importer makes sync markers and curves of. `real_import.py` in relay-cli holds that to a real Unreal editor (5.9), run by hand.
- **Checks** (`art_build`, `art_rig`): feet that slide while they stand, sink or never stand; joints that
  jump a frame, stretch, or bend backwards; hands inside the body; a loop that does not meet; a
  reach that fell short; hands, knees and the rest in a surface, over it or sliding on it while they rest, a hand or a foot beside the
  rung or edge it is told to hold (`touch`). A body that hangs, swims or flies is asked for no balance and no foot on the floor. They measure the skin, and allow for a body's size. And what one would see
  watching (`rig/sense.rs`): weight held 6 cm or more outside the feet, knees and hands that bear it (`balance`),
  a blow from the arms or legs over 6 m/s with the hips still (`weight`), a clip of 1.5 s or more
  that never moves or a walk whose spine holds still (`lifeless`), something held in a hand going
  into the body (`held`, at 16 times), and what the recipe asked with `c.expect()` (`expect`).
  `rig/watch.rs` adds what an animator would say: a blow out of nothing (`anticipation`), all of it stopping in one frame (`settle`), a hand that
  turns a corner (`arc`), both arms the same (`twins`), a blow on a body like a post (`line`), a blow that misses its place (`reach`), and two walks
  blended out of step (`step`). `art_rig` with `timing` says in a dozen lines when each part starts, peaks and stops. Each
  is one finding at most, with its time and how far. Arms that move as one piece are not said:
  `reach()` and `walk()` make them so. Models are told of a part that floats clear of the rest
  (`floats`), a figure of what was put on it and touches neither it nor anything that does (`rig/pieces.rs`; plate stands off skin, so less than
  1.5 % of its size is none). Sides that mirror but for one place are not: the Home kit's own were all meant, and
  the look cost a tree a model.
- **In the game.** A walk made without `travel` stays on the spot: move the body at the `ground_speed`
  that `art_rig` gives, and turn it by the `turn_rate` (degrees a second to its left) of one that goes
  round a curve. With `travel=True` and `root_motion()` the root bone goes over the ground, and with
  `path=`, `turn=` or `root_motion(turn=True)` it turns with the body.

- **Triangles.** A figure is held to the budget of its class in `art.toml` as an asset is, all it wears counted: over it is a warning
  that names the three things that have most, as Nanite draws a skinned model of a million too. `f.done(tris=60000)` thins the whole of it
  where that is missed least, after its pictures were baked from all of it; `lods=` are shares of what is left.

Not built: a muscle that bulges as it bends.

## Physics

What a thing is made of says what it weighs, and what it weighs says how it lies, falls, hangs and is
knocked about. `relay-art spec physics` lists every option; `crates/relay-art/recipes/physics.star` has a crypt's
heap and table, a crate, a door, a chandelier and a wall that go, and a body with a censer and a pendant.

```python
physics.pile(skull, n=60, at=(1.9, 0, 0))                   # into the level, each left where it came to rest
physics.scatter(books, n=9, on=table)
s = physics.sim("Crate_Falls"); s.add(crate, at=(0, 0, 2), breaks=5)     # a figure with a clip, a bone a piece
f.chain("hand_l", holds=censer, strands=3); f.necklace(holds=pendant)    # hang, and swing in every clip
c.ragdoll(start=.5, push=(.6, 2.2, .2))                     # from the clip into a fall
```

- **The solver** (`physics/world.rs`): 120 steps a second of four small ones (soft contacts and joints, warm
  started, then relaxed), GJK between convex pieces with a way out for those inside each other, contacts
  kept four to a pair, friction, rolling resistance and bounce by material, and what is quiet for 0.35 s sleeps
  with all it touches. A fast thing is met before it is there, so it does not pass a wall. Pairs are looked at
  on every thread and solved in one order: the same recipe gives the same bytes.
- **Shapes** are the asset's own collision pieces and parts, and the mass, its middle and its inertia come from
  its triangles and the density of its material's name (`physics/stuff.rs`). `s.ground()` is met by its
  triangles.
- **Placing.** Things are poured a few at a time from above, come to rest, and are parted at the end with
  hardly any weight on them (4%), so that `{"layout": true}` finds nothing floating and nothing in anything. The
  places are worked out once for a recipe and go to `manifest.json` as `placed`.
- **Clips.** A sim ends when the eye sees nothing move. What `breaks` does so along its `shatter()` pieces or its
  parts, only where the blow was; pieces that hold go on as one. A clip's `hits` are the blows one would
  hear, at most 120: when, where, on which bone, what on what, how fast (m/s) and how hard (kg m/s).
- **What hangs** is simulated through each clip against the body's limbs and the floor. A loop is run round until
  a lap ends as it began, for 6 s at most, and the rest is led over: `loop_mm` says how much. What hangs
  from a fast hand may never repeat itself; the build then says how high it flies, and `swing=.5` calms it.
- **Ragdolls** have one body a limb, a man's share of the mass each, and joints that bend as his do: a knee and
  an elbow one way. They start with the speed the clip had. Muscles hold the pose and fade over
  `fade`; `back=` brings them in again. The figure's `ragdoll` in the manifest has the same bodies (bone, box or
  capsule, size, mass), joint limits and `pass`, the pairs that lie in each other though no joint is between them.
  `ue_model {art}` makes the mesh's Unreal Physics Asset of it ("In Unreal", below).
- **Checked** against what is known (`tests/physics.rs`): a free fall, a pendulum's time, a slope at the angle of
  friction, what floats, momentum in a blow, ten boxes standing, a heavy weight on a light chain, a chain let go of.
- **Asked.** `{"physics": "SM_X"}`: mass, middle, how many degrees tip it over and how hard a push does.
  `{"physics": true}`: whether the level holds as it stands, and what moved.

Not built: things that bend (a body is stiff), cloth and a body in one simulation, water that moves, and chains
that wrap round a limb and stay there.

## Textures

A recipe says what each material is; the build lays the model out flat, bakes what it needs, paints
the pictures and puts them in the `.glb`. `relay-art spec textures` is the whole API; the worked
examples are in `crates/relay-art/recipes/textures.star` (an axe, a crate, a leather vest, four tiles).

```python
a.texture({"Blade": tex.like("steel", wear=.6), "Grip": tex.like("leather", color="#40251a")}, size=1024).done()
tex.tile("T_Brick", tex.like("stone"), size=1024, metres=1.0)
```

**Ready materials** (`mats.rs`) are what an agent should use first, untouched: six stones, plaster, brick, earth, six woods,
seven metals and rust, paint, leather, cloth, clay, glazed ceramic, wax, bone, plastic, rubber. Each has tone, shine and height at three
scales or more, and the years laid over it by its shape: `wear` on edges, `dirt` where nothing rubs, `age` in stains, streaks and patina,
`moss` in some of the damp places. `tex.age(...)` is those years alone, for a material of the recipe's own.
A tool that works a shape marks its points (mesh layers `mark:broken`, `mark:edge`, `mark:low`, `mark:run`, `mark:use`, `mark:beaten`, 0 to 1); `tex.mark(name)` reads them, 0
on a shape with none, and the ready materials use them: a fresh break is paler, rougher and has a grain of its own. A 2K tile of
limestone takes 1.6 s on 8 threads, a 1 m block's 2K set 0.8 s to paint.

What holds for all of them (`tex/mats/`): broad calm places and small crisp marks, with little of middling size between, which reads
as camouflage; wear follows edges, bends and handled places through a ragged mask, never a line along the edge and never a cloud on an
open face; a spot is right through or not there, since half metal and half dirt shines brighter than either (pits are dark a little
wider than they are dull). **Metals** are one recipe (`metal.rs`): rubbed streaks, a skin of its own, pits in swarms, scratches,
polished edges, oil in the corners. Armour and helms carry `mark:beaten`, so `steel` shows the hammer there, as swells without a crease between them, and nowhere else;
`tex.like("steel", "plate")` has them all over, `"brushed"` the lines of a machine, `"black"` its fire skin. The streaks are
`tex.noise("strokes")`, which lie along the surface whichever way it faces, so no seam cuts them. A little `rust` stays where water
does; above .4 it takes the open sides. **Skin**'s red, yellow and freckles are fractions of its own colour, so any tone is one hue.
**Cloth** fades thread by thread; `weave=` also knows `wool`, `canvas`, `cotton`, `felt` and `velvet`. A tree's name is its wood: `tex.like("oak")`.

**Wood** has the size it has in a yard, not that of the thing (`tex/planks.rs`): each loose piece has its own grain, along its longest
way; a flat piece wider than two boards is of boards `.16` m wide, or as wide as the grooves cut into it, each from a tree of its own,
with its joint, dirt and worn edge; year rings show only where a piece is sawn off. `boards=.1` says the width, `boards=0` one piece.

**One word** (`tex/words.rs`) does wherever a stuff is said: `tex.like("wool")`, `material("Rug", like="wool")`, `fabric="wool"`,
`tex.layer(grain="wool")`, `tex.like("cloth", weave="wool")`. A colour may be a word too: `color="brown"`. `tex.like("glass")` and
`("velvet")` are what they are in the light as well, with no `material()`; one said goes before it. What `shoes()` and `gloves()` bring of
themselves (thread, rubber, buckles) is painted with a figure's `texture()` unless the recipe names it.

**A flame** that is modelled (a glowing `material()` with "flame" in its name, not painted by the recipe) gets a small set of its own: blue at the foot,
white in the middle, orange at the tip. Unreal's importer makes a `BP_` of such a mesh beside the `SM_`, with a lamp where the flame is: place that one.

A body from `human()` is painted by `tex.body(f, skin=..., eyes=...)` (`tex/skin.rs`): one material each for
body, head, eyes, teeth, mouth and hair, whose lips, cheeks, brows, stubble, knuckles and nails are laid by the
measures the body was made from, so they stay in place whatever its sliders say.
It wears plain shorts and a top, painted on, under whatever is put over them; `top=False` leaves a grown body
its shorts alone.

A beast is painted by `tex.body(f, coat=..., pattern=..., marks=...)` (`tex/hide.rs`): the colours of a kind's coat laid by where a place is on
the body (over or under, how far down a leg, along the head), a pattern on them, then hair or scales. Locks and scales are strewn over the
finished mesh (`rig/beast/strewn.rs`), each its own size from the next, so they run over the seams of the texture; strands run together to
each lock's point, as many as the picture can show.

What happens, in order (`tex/mod.rs`, `apply`):

1. **UVs** (`uv.rs`, `pack.rs`). Faces are joined into pieces as long as their directions stay near
   one plane (a flat side, a pipe, a gentle dome), each piece is opened to one rim and unrolled as
   rigidly as it can be. One that folds, laps itself or stretches by more than 9% is cut, a box at its
   edges and a bent bar across, and neighbours that still unroll together are joined again. Shading breaks,
   materials and parts are always cut. The packer tries a scale on a grid of bits, so pieces go into
   each other's hollows, with `margin` pixels between them. Same mesh, same UVs.
2. **Baking** (`bake.rs`). Tangents are MikkTSpace's (`bevy_mikktspace`), as Unreal and Godot make them,
   and written to the file. With `light=True`, `high=` or a thinned figure, a ray a pixel (and four
   for the direction) reads the detailed model from a cage, part by part, so neighbours are never hit; `missed` is
   the share that found nothing. Shade, worn edges, corners and thickness are rays too, at half size.
3. **Painting** (`paint.rs`, `field.rs`, `noise.rs`, `mats.rs`). Heights first, then colour,
   roughness and metal, each a sum of coats with masks. Patterns live in space, so they cross seams
   unbroken; woven ones and scratches lie on the unrolled piece in metres. A pattern finer than two
   pixels fades to its mean and is named in the build's `notes`. Noise told `rough=` or `warp=` (`noise::rich`)
   is laid layer over layer down to the pixels, each turned another way (on a tile by whole numbers, so that it
   still meets itself), which leaves no grid to see; its spread is the same whatever it is told, so a mask's
   limits mean the same share of a surface. Where the processor has AVX2 it is worked out eight places at a time,
   to the same bytes.
4. **Files**. Base colour (sRGB), normal, ORM (occlusion R, roughness G, metal B), glow when used; 8-bit PNG.
   The pictures in the `.glb` have green up, as glTF says and both engines expect of it. The PNGs beside it have green
   down for Unreal unless `green="godot"`; an export for Godot has it up without asking. In Unreal: BC sRGB on, N as normal map, ORM sRGB off.

**Pictures packed for the card.** `out="dds"` (also in `tex.tile`) writes `T_<Asset>_BC.dds`, `_N.dds`, `_ORM.dds` beside
the model and none in it, when `art_export` runs: colour, ORM and glow in BC7, normals in BC5 (red and green; the shader finds blue,
as Godot's and Unreal's normal maps do), with every smaller copy down to one pixel, colour averaged as light and normals made whole again.
The packer is our own (`bc.rs`, no other crate; ways 1, 3, 5 and 6 of BC7). Godot 4.7 loads the files directly, with no import step, and
shows them as they are (BPTC and RGTC, 11 levels at 2K; checked headless). Against the PNGs, measured by Godot itself:

| 2K set of a crate (wood, rusty iron, gold) | Colour | ORM | Normal (red, green) |
| --- | --- | --- | --- |
| Our `.dds` | 52.7 dB | 52.6 dB | 54.7 dB |
| Godot's import, "high quality" (BC7) | 49.8 dB | 47.9 dB | 53.6 dB (BC7) |
| Godot's import, as it comes (BC1, half the size; BC5) | 34.8 dB | 32.1 dB | 47.4 dB |

Packing takes 0.2 s a 2K picture (16 threads, load 10; nine pictures of 29 million pixels: 1.7 s and 25 s of processor time). Use it for Godot
on a desktop or an engine of your own. Phones do not read these formats, and Godot does not convert a `.dds` for them: ship PNGs there. **For Unreal
keep PNGs:** its texture asset is packed again for each platform from what it was given, so a packed source only loses twice; this was not tried,
as there is no Unreal here. There is no KTX2, as a second file of the same blocks would add nothing that Godot does not take from the `.dds`.

`out="png16"` writes the normal map with 16 bits a channel. Eight bits turn a normal by 0.2 degrees on average (0.3 for the worst twentieth), which only shows
as steps on large, smooth, shiny shapes; the file is four to six times larger (10 MB for 1.6 at 2K). A packed one is off by 0.3 degrees on average.
The `.dds` normals are made from 16 bits without asking.

**Several sets on one model.** `sets={"Head": ["Skin", "Eyes"]}` takes materials out of the rest: they are
laid out, baked and painted on pictures of their own (`T_<Asset>_Head_BC` and so on) with a material of their own,
`M_<Asset>_Head`; `{"mats": [...], "size": 1024, "margin": 4}` gives a set its own size. Every material left
in `mats` stays on `M_<Asset>`; where none is left there is no such material. Sparser versions and broken pieces name
the same materials. The detailed model is made ready once for all sets. `art_view` shows each set beside the other,
named by its material; checks say which set they are about, and `texture_memory` counts them together. The build line
has the first set in `texture`, the others in `texture.sets`.

The layout and the baked data are kept in memory by content (300 MB at most), so a new colour only paints
(the 2K chest: 0.55 to 0.68 s in place of 1.2 to 1.5 s).

### What a stuff does by itself

A pattern alone reads as a pattern. Four things in the paint are there so that a stuff behaves as it does:

- **Courses** (`courses.rs`). `bricks` and `brick` lie in level rows by the asset's own height, so parts of a wall go on into each other. A
  box turns its corners half a brick on, with whole or half bricks at each; something round about an upright axis (a tower, a well, a dome) gets a
  whole number of bricks a ring, as wide as the ring asks. Which it is, is told from the way its sides face. A flat top is laid in rows, or in rings on a round part. On a
  `tex.tile` they lie as before.
- **Veins** (`noise::veins`). Slanting sheets that wander, swell and end, two lots of them a fifth of a right angle apart, so that one
  runs into the other. Ridged noise, which marble had before, closes into loops.
- **Level coats** (`tex.layer(level=.014)`). The painted height under such a coat is brought to the mean of what is so far round it, by its mask, and no
  shade is left in the hollows it fills. `damp=` uses it for water on any ready material: a soak that darkens what takes water in, a film that gathers in
  hollows, where rain lies and in runs down the sides, and drops between.
- **A coat that leans** (`Layer.lean`, inside the tool): a normal said outright in the part's own axes, for a pile stroked one way here and another there.
  Velvet is made of it.
- **What there is little of is laid finer**: a material with under 1.5 % of a set's faces gets 1.9 times the density, under 5 % 1.5 times, unless the
  recipe says any density itself.
- **Threads follow the part**, not the way a piece was packed: the fine tile of cloth, leather and brushed metal runs along the part's long way on
  every piece, and along another of its ways on a cap that the long one comes out of.

### The last millimetre

A painted set has 1,000 to 4,000 pixels a metre, so from 0.3 m a pixel of it is as wide as three of the screen's: smooth paint, whatever is
drawn on it. Games lay a second, repeating picture over the first for that, and so do these (`tex/grain.rs`, `tex/grain/tiles.rs`).

- **57 fine tiles**, one for each stuff or state of it (`oak`, `endgrain`, `brushed`, `machined`, `forged`, `rust`, `leather`, `twill`, `skin`, `granite` ...), drawn by code
  when first asked for: 512 pixels over 3 to 12 cm at true size, seamless, leaning (red, green), tone (blue) and roughness (alpha) in one picture, each
  as much over its middle as under it. All models share them. All of them take 1.0 s to draw on 16 threads; one is 1.4 MB in memory.
- **The set's own small picture**, a quarter of its side, says at each place which two tiles lie there, how much of each, which way the grain
  runs and how dense the pixels are (byte by byte in `Laid`, which reads it). Every coat of a ready material brings its tile, so rust over iron has rust's grain, a rubbed edge is
  polished, and dirt is dull. The way is one for a whole UV piece, from the long way of its part, so grain does not shear and planks run along themselves
  however they were packed; of machined metal (`brushed`, `machined`) from the long way of its own solid, for each was held in the vice by itself, and a small one lies as it was screwed in; ends sawn across get `endgrain`.
  Every piece begins its tiles anew: where a smooth side had to be cut, the long lines of wood and brushed metal fade out over one pixel of this
  picture, and what is painted goes on beneath; pores, cells and threads hide the cut by themselves.
- **It fades** where a pixel is wider than 3 mm and is gone at 6 mm: some 3 to 6 m off at 1080p.
- `grain=False` (or 0 to 3) on `a.texture`, and `tex.layer(grain="oak")` for a coat of one's own. Weaves, knit, pebbles and pores that a tile draws are not
  painted as well; with `grain=False` they are, as before.
- **In the file** it is `extras.relay_grain` of the material (`texture`, `metres`, `strength`, `library`) and a picture that no other slot names, so other tools pass
  it by. Beside a model it is `T_<Asset>_Grain.png` with the same words in the PNG itself (a text named `relay_grain`). Godot gets none yet.
- `relay-art grain <dir>` writes the library for an engine: one `.dds` array with its smaller copies and `grain.json`, which names the tiles and their sizes.
  `LIBRARY` goes up whenever a tile is drawn otherwise, and a game with older ones is then given the new.

**On a model no recipe made** (`fine`, `art_fine`; `c/fine`): `lay` puts a tile over a material, a piece, a box or where a mask says, `stitch` sews threads along
lines of points. The model's own UVs are left as they are: a second set, in metres, is laid flat over the surface, level or along each strap, so what the first set
skews or squeezes lies straight and at its size. `extras.relay_grain` then has `texCoord` (that set), `rests` (what is too fine to be seen makes the surface rougher)
and `own` (a maker's own tiles, numbers 62 and 63). What shows it:

- our own pictures, on the processor and the card: all of it;
- any other viewer: the stitches, which are triangles, always; the tiles only of `plain=true`, which lays each as an ordinary normal picture on the second set
  (`KHR_texture_transform`). glTF has room for one normal picture, so there it stands in for the material's own, which is kept in `relay_grain.normal`;
- Unreal by `ue_model`: tile and own relief together, by the second set in full precision, the tiles once for the whole game.

Without `lay` and `stitch` it only looks: a weave of threads over 2.5 mm, one that the UVs pull askew, pieces side by side of far different density.

Checks (limits in `art.toml`: `texels`, `texture_max`, `texture_mb`): `uv_overlap`, `uv_outside`,
`uv_stretch`, `unpainted`, `texels`, `texture_size`, `texture_memory`, `black`, `white`, `bake_miss`. A `.glb`
from elsewhere gets the ones on size and memory. Godot 4.7 (headless import) and Blender 5.2 (a render of the
light crate) read the files as meant. Unreal 5.9.0 (its usual Interchange import, on the 9800X3D) passed
all six checks of brief BA: 26 static meshes at 0.0 cm size error, 26 hulls as 26 convex shapes,
colours and UVs exact, the normal map's green right, 62 of 72 bones named as in its mannequin (the
other 10 are the `_half_` helpers), and a walk 0.00 cm off on the spot and 1,120.0 cm in 8.00 s with
root motion. Root motion is off after import and is turned on clip by clip. Unreal makes one block
of a model with no UCX_, so `"mesh"` now sends its shape in pieces. In play, its default character walks
through `home.star`'s front door both ways and the walls stop it; its boxes lie on the walls' own planes,
not on an even grid that left some 3 to 11 cm in front of a wall or behind it. The mannequin's own clips on these
bodies are not tried: their main bones' axes differ by 55 degrees or more.

Measured on a Ryzen 7 9800X3D (16 threads) with other builds taking most of it (load 15; 2026-12-21,
release without LTO, the best of three runs, one process each):

| What | Triangles | Maps | UVs | Bake | Paint | Whole run | Peak memory |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Chest of bevelled planks | 11,544 | 1K | 0.14 s | 0.14 s | 0.14 s | 0.43 s | 103 MB |
| The same | 11,544 | 2K | 0.14 s | 0.46 s | 0.57 s | 1.2 s | 314 MB |
| The same | 11,544 | 4K | 0.12 s | 0.88 s | 1.9 s | 2.9 s | 1,042 MB |
| Axe | 1,100 | 2K | 0.04 s | 0.36 s | 0.50 s | 0.93 s | 331 MB |
| Game outfit (jacket, jeans, boots) | 137,939 | 4K | 3.5 s | 3.3 s | 2.0 s | 8.8 s | 1,212 MB |

Sparser versions and broken pieces wear the same pictures as the whole: their files name its material
(`M_Crate`) and hold no copy, so the game gives them the one material (in Godot they have it on by themselves). What a break opens is
`shatter(mat=)`, which is not painted.

What it does not do: (no UDIMs), no compressed pictures for phones
(ASTC), no separate position or id maps, no text on decals.

### Hide and skin near by

A body's hide is laid by zones (`hide/mod.rs zones`): thick, brown and creased where sun, rubbing and bending are (back, shoulders,
knuckles, elbows), pale and thin on belly, throat and palms, red where blood is near (nose, ears, lips, joints), wet at lips, nose
and eyes. Folds and the fine net between them are drawn along the way the skin is folded there, at least a pixel and a half wide, with
a depth of their own size; veins branch and sink away along their length. All of it is by the size of the body: an ogre's pores are
an ogre's. `f.skin(age=, pores=, wrinkles=, veins=)` says more or less of it.

**Light goes under painted skin by itself.** A set says `extras.relay.soft` and `soft_on`, the number of the fine tile that is skin, so
a body and its clothes stay one set and one draw; the renderer looks that number up in the set's grain picture, and in Unreal
`M_Art_Skin` puts it in the pin that says how much a subsurface profile does (`SkinTile`). Godot has no such place and leaves it out:
say `material("Skin", like="skin")` there, which gives the skin a set of its own.

### What no picture says

`material("Veil", like="veil")`, anywhere in a recipe, says what a slot is beyond colour, shine and metal: seen through,
glass, light under the surface, a coat, a sheen, a glow over 1, holes. `relay-art spec materials` has the 23 ready ones
and every option. It is said once (`tex/stuff.rs`) and read by all that draws or writes the slot:

| Said | In the `.glb` | In Unreal (`ue_model {art}`) | In Godot 4.7 (the `.tres` beside the model) |
| --- | --- | --- | --- |
| `sheer` | alpha, BLEND, two-sided, `diffuse_transmission` | `M_Art_Sheer`: translucent, lit at each pixel, two-sided foliage, denser from the side as the eye here has it | alpha (over half dense: also in the depth picture and in shadow), two-sided, backlight |
| `glass` | `transmission`, `volume`, `ior` | `M_Art_Glass`: thin translucent, its tint by its depth, and what is behind it bent by how thick and how round the mesh is | alpha and refraction by `ior`; its colour is laid on so that white behind it has it |
| `glass` that is the clear skin of one or two eyes: untinted, a part of a ball, close over a painted ball (known by its shape, not by its name) | as other glass | `M_Art_Cornea`, a film that hides nothing, and the painted ball under it is `M_Art_Eye`: it mirrors as that skin is turned, and its iris is seen bent. Unreal leaves no RectLight's shine on what is seen through and mirrors a room in it as a smear | as other glass |
| `soft` | `extras.relay` (`soft`, `under`; `soft_on` where only one fine tile of the set is skin) | `M_Art_Skin` and a profile `SSP_<name>` in true size; on a living skin less wide and with two sharper shines, so that pores show, and as red as here (`Flesh`) | subsurface scattering, skin mode for what is red under it, light through what is thin; a leaf gets backlight |
| `coat` | `clearcoat` | `M_Art_Coat`: clear coat | clear coat |
| `sheen` | `sheen` | `M_Art_Cloth`: a plain surface with the sheen laid over its colour, not the engine's cloth, which has no shine | a small shader, `relay_art_cloth.gdshader`; with `sheer`, `soft` or a coat a faint rim |
| `tex.layer(clear=)`, `tex.own(clear=)` on glass: 1 glass, 0 none of it (dust, grime, paint) | `transmissionTexture`, a picture `_T` | `M_Art_Glass`: its opacity is painted too | `relay_art_glass.gdshader` |
| `cut` and `tex.layer(alpha=)` | MASK, two-sided, alpha in the colour picture | `M_Art_Leaf`: masked, two-sided foliage | alpha scissor, two-sided |
| `glow`, `power` | emissive and `emissive_strength` | the strength on the instance | emission and its energy |

- `manifest.json` lists the same under `materials`, for each asset that has any, so a script for another engine need not read
  the `.glb`.
- A slot that is painted and is one of these gets a set of pictures of its own, and a material with it (`M_Shrine_Lace`).
- **Sheer cloth is not drawn by chance.** The eye's path parts in two, one lit on the cloth and one going on through it, each
  weighed by its share, so a veil has the noise of a wall. From the side it is denser, as weave is. In Unreal it is
  translucent and lit at each pixel for the same reason: a dithered mask needs frames to settle, and a still has one.
- Unreal draws no Nanite mesh with a translucent part, so the import leaves it off for a mesh that has one: make a lantern's glass
  an asset of its own.
- **Run in real editors**, 5.9.0 and 5.8.2, without a window: all of these parents compile, are of the shading model meant, and the same
  file again changes nothing (`lamp` in `real_import.py`).

**Beside the eye's own picture** (5.9.0 with Substrate and Lumen, the same lamps and sky in both, linear light at the middle of a ball, red):

| | relay-art | Unreal before | Unreal now |
| --- | --- | --- | --- |
| Velvet | .252 | .305 | .251 |
| Silk, and its highlight | .577, .812 | .528, .657 | .574, .809 |
| Cloth, its highlight | .970 | .725 | .954 |
| Glass, water | bent stripes | the whole screen, small, in the ball | bent stripes |
| Veil, gauze, all of the piece, by day before a wall | .596, .667 | .610, .682 | .501, .549 |
| Veil on a figure, all of it and all colours, by lamps | .492 | .83 | .61 |
| Leaf (green), at a fold | .089 | .145, yellow-grey | .098, green |
| Skin (green), marble, pearl | .360, .797, .776 | bled red | .373, .780, .780 |

Gold, lacquer, varnish, wool, white and what glows have .92 to 1.0 of it over the whole ball (a plain mirror .91), and a figure of 330,000 triangles in five sets of pictures has its gold, engraving, suit
and folds as here. What still differs there:

- **A veil is a middle between two wrongs.** The engine lets the light of lamps through from its far side and none of the sky's: with the shares as they are
  here it is right by a lamp and has .57 of what it should under a sky alone. So its near side gets a little more than its share, and it is a fifth too dark
  by day and 1.1 to 1.2 times too bright by lamps.
- **A veil that lies over itself** shows its far folds over its near ones until *Sort Triangles* is ticked on the component in the level. No mesh can say
  that, so the import has a note for it; the plugin's own previews tick it.
- **Glass bends only what is on the screen**, once in and once out: no glass seen in glass, the rim of a ball is ragged, and frosted glass is even
  where here it is still a little streaked. A gem has no lights inside.
- **Rect lights do not light glass or veils** unless the project sets `r.Translucent.UsesRectLights=1` (DefaultEngine.ini, off by default).
- **Skin, wax, marble, pearl and leaves** are within a tenth of each other in the middle of a ball (wax .11 darker there). Beside the game it was found that the eye here
  counted a lamp's matte light twice on what is `soft`: skin had .629 of green where Unreal had .373, and has .360 now. Pictures made before that show skin too bright.

`M_Art` and its kin say which drawing they are. The import draws one of an older make anew where it stands, and those from before they said so too, which
it knows by their drawing; one that somebody changed stays, with a note.

### In Unreal

`ue_model {art, into}` of the Unreal plugin brings an export in and again after each change (`crates/relay-cli/src/unreal_art.rs` and
`unreal_py/`). `real_import.py` holds it to a real editor, with files `relay-art` on the PATH writes for it:
`RELAY_UE_ENGINE=/path/to/UE_5.9.0 cargo test -p relay-cli --bin relay what_a_real_editor -- --ignored --nocapture`. Beside meshes, clips and
materials, 5.9 (5.8.2 gives Python no way to either, and the import says so) gets:

**What is worn on a MetaHuman** or any body of the game (`unreal_py/art_worn.py`, `door/worn.c`). `ue_model {asset, to, clips}` writes that body with clips as a `.glb`; the maker's code hangs
each piece on it (`hung`), `body.under(pieces)` leaves out the skin that no clip shows and says what comes through, bends or is drawn out, and `write(hides=)` puts that beside the outfit as a
picture in the body's uv. `ue_model {art, on}` then uses the body's own skeleton (compared by name, parent and rest first), makes a copy of the body without the hidden triangles in every LOD (needs the
plugin GeometryScripting) and `BP_<name>`, whose construction script has the body lead the outfit: Unreal saves a leader pose in no asset. Nothing of the engine's or a plugin's is written.
A point of an imported piece hangs on four bones, as Interchange's glTF reader takes no more; MetaHuman's own skin has up to eight. Measured on `SKM_Body`: the four strongest put the skin 4 mm off at the
99th hundredth of points and 26 mm at worst, in the armpits and groin of the range-of-motion clip.

**What swings on it** (`hung(loose=, stiff=)`, `unreal_py/art_swing.py`). By the skin alone a skirt clings in a squat, and a cloak is a board. The maker says by point what is loose (0 where it is
belted or sewn), and how stiff the stuff is; the rest is measured. `write` puts two files beside `SK_X.glb`: `SK_X_Swing.glb`, one coarse open sheet for each loose piece (triangles of 4.5 cm; a strap
or a pouch as a ribbon), with how far each point may get in its colour (1.2 times its way along the cloth from where it is held), and `SK_X_Swing.json`: which materials it leads, which piece lies over
which, and what of the body it hits. A material that is loose here and held there becomes two. `ue_model` makes of them, with no window, `CA_X` (a Chaos Cloth Asset, by its graph: every number is in
a node), `PHYS_X_Swing` (the shapes) and clothing data `Swing` on those sections of `SK_X`, at its nearest version by
the fine sheet, and at the next three by a second one of triangles 1.4 times as long; versions after those go by the skin. So for people seen near write the outfit with `far=`: a mesh without farther
versions swings by its fine sheet however far off it is. It swings under a leader
pose, so nothing of the MetaHuman is changed. It needs the plugins ChaosClothAsset and ChaosClothAssetEditor, which MetaHuman brings, and 5.9.
What was learned on the way: a layer lies over another on that one's front, so each coarse sheet has to face outward, or the cloak is drawn into the body; a fine point is led by its own piece alone, or
it goes with the neighbour; legs are capsules and not hulls, as a hull puts what got into it out by its nearest face, which where two overlap is into the other; and cloth softer than
0.85 in bend knots itself round the tails of a coat in the first quick turn and stays so.
At 1.9 times a cloak folded over itself and showed tears from 3.5 m. A fine point is led by all coarse triangles within 5 cm of it: led by the nearest alone it took their edges, as dents in a cloak, dark smudges by a hem
and spots of a thigh in a squat. What is left of that: two spots 2 to 3 cm wide under the belt, in the deepest squat. Steps are as long at any pace of the game, 8 at most: with two at 10 frames a second the thighs
came right through the coat. The cloth meets the air (drag and lift .1), so a cloak flies behind a run, and a level's Wind Directional Source moves it.
Measured on `SKM_Body` in a coat split behind, a cloak, a sash and a pouch (1,198 coarse points), 17 s of walk, stop, turn, bend, squat: of the coat 0.03% of points were in the skin (0.42% by the skin alone), at
worst 0.4% (2.9%), and of the cloak 0.01%, 1.6 cm at most (8.8 cm was told before: points near the cut rim of the hidden body, which has no side).
**What it costs.** A figure's cloth took 6 to 7 ms of one thread, not the 2.7 it seemed: that was the length of a solve shared out over many threads, which ten at once cannot be. Of it, 4.7 ms went into
finding where cloth lies near cloth, at each of two steps, 1.3 into the body's shapes, at each round, and 1 into all else (skinning and fine by coarse: hundredths). Now cloth looks for cloth once a frame and
only where two layers are within 12 cm of each other at rest, and a shape counts as a plane until the next step. One step instead of two would save another .2 ms and puts 2.2% of a coat in the leg in a turn, not .2%.
Measured on 31 Dec on a PC with other work on it (load 17, 10 and 7), `-game -corelimit=6`, 60 frames a second, ten people 2 to 9 m from a camera of 90 degrees, before, after and without cloth in turns, three times, each
the middle frame / nine in ten under: before 18.0/22.6, 17.8/26.4, 12.7/15.2 ms; after 9.1/13.3, 5.3/9.2, 5.5/7.0; without 2.2/2.6, 2.2/2.7, 2.2/3.4. So ten cost 3.1 to 3.3 ms a frame where they cost 10 to 16, and 7 on a
PC that is full. One person at 2 m: cloth 2.0, 2.3, 2.1 ms before and 1.6, 1.1, 1.1 after. A person by the coarse sheet costs .2 ms, and ten of them .4 ms a frame: what is left is the near ones, by their number. The
change of sheet was measured with a far sheet of 1.9 times: nothing in a walk, and in standing 2 to 7 mm in the middle and 2 cm (a sash 4) at most places, once, at 3.5 m. People behind the player go on costing while their shadow is drawn.
The first ten had jumps (p90 31 ms) for a second reason: `lim` holds a job to six cores while the engine starts threads for sixteen, so their cloths were stopped in the midst. Measure with `-corelimit=6`.
Chains of bones are the cheaper way for farther figures and were left: a MetaHuman's skeleton has none to spare under a leader pose.

- **What the engine's own glTF import leaves out or turns** (a prop, a plant, a furred animal and a head written by `m.write`, both ways into 5.9): `_LODn`
  files as the mesh's far versions, face shapes with them; a clip's `loop`; eyes and fur as they are lit; and sockets as the file has them, which the engine
  leaves turned by -90 degrees and mirrored. Sizes, bones, weights, clips, hulls and cut-out leaves come right either way, within 0.3 mm.
  The far versions change at 1/2, 1/4 and 1/8 of the screen, for a still thing as for a body (the engine puts a still one at 3/4, 0.56 and 0.42). Drawn at
  those sizes beside the near one, thirteen models of that kind lost at most 3.5% of their outline at the third (17% before the seams of a body's picture
  were let go, its corners shaded anew and a coat's share held). Hair as strips is never Nanite, which makes large leaves of it, so give what wears fur its far versions.
  Every strip throws its shadow, and that is dear: two metres from a beast 22.2 ms, and 19.2 where one strip in three throws it (each whole, at every LOD; 8 ms of sun's shadow
  against 5.2), or half a millisecond less where the strips of the far LODs throw none. Blind judges found both worse: a hard body with loose tufts round it on the ground, and less depth between the locks.
- **What it costs in a game**, by a scene of eight furred beasts, nine dressed people and six props of 100,000 to 200,000 triangles (5.9, RTX 4070, 2560x1440, all at Epic): the sun's
  shadow of fur is the largest part of a beast near by. `r.Shadow.Virtual.ResolutionLodBiasDirectional 0` (and `..Moving 0`) in place of Epic's -1.5 took
  2.4 ms of 21 away where a beast stands 2 m off, and nothing from 8 m on; side by side the pictures were the same. That is the project's to set; the import
  leaves it alone. A flame's lamp throws shadows, however small: without virtual shadow maps each cost 2.5 ms at any distance, a lantern's as much as a
  fire's. Where many burn, take Cast Shadows off all but the nearest.
- **The last millimetre** (`art_grain.py`): `/Game/Relay/T_ArtGrain`, one array of the 57 fine tiles for the whole game, made the first time a painted
  thing comes in and again when relay-art has drawn others (`relay-art grain`, run by the import; without relay-art it says so, and tiles that are in the
  game stay in use; deleted ones are made again, and the parents that stood on them drawn anew). Every parent but glass and veils reads them behind the switch `Grain` of the instance, on where the thing has its picture `GrainMap`;
  `GrainStrength` (1) can be turned, `GrainMetres` is the picture's size. **Measured** in 5.9: the array takes 17.1 MB, a 2K set's picture 1 MB; the
  pixel shader has 696 instructions with it and 566 without; the same file again changes nothing. Seen from 2 m (1.35 mm a pixel) brightness
  is the same within 0.25 of 255. Lumen follows no reflection over a roughness of 0.4, so on metal near that a tile shows stronger than here.
- **The ragdoll** as the mesh's Physics Asset (`art_body.py`): the manifest's bodies on its bones instead of the capsules the engine
  guesses, their masses, a joint each with its own axes, and what passes through what. Unreal's limits are the same to both sides, so a
  knee's -3 to 145 degrees is 74 to either side of a middle that is turned into the parent's frame. A body or joint a person changes stays until the
  figure's own changes there; `all: true` puts the figure's back. **Measured** on a man in boots, 18 bodies and 60.2 kg, dropped 18 times on
  his feet, sides, back, face and head: he lies still at the end, his knees bend back and not forward, no hand or foot is thrown about, and no
  joint rests more than 0.7 degrees past its limit (2.1 in some 300 other falls). In the blow one goes up to 10 past it for some frames: the engine's
  solver gives. For that a body is made three times as hard to turn as its weight makes it, unless a person gave it a scale of its own. Its joints have no friction, so he falls limper than
  `c.ragdoll` does, and may end sitting. No muscles, no `fade`, no `back`: those are in the clip.
- **Land** as a Landscape in the open level (`art_land.py`), when `landscape` is true or names a material: heights and the four masks
  value for value, scale, place, and a layer each in `M_ArtLand`, plain colours to see them by. It goes into the lowest edit layer. What a person
  sculpts in a layer above stays over whatever land comes next; sculpted in the lowest, that layer is theirs. Another `res` is another
  Landscape, and is made only with `all: true`. The level is left for the person to save. 1,009 places a side take 11 s, and 0.2 s when
  nothing changed. No grass, trees, or paint from `tex.like("land")`: those are the mesh's.
- **A place** (`p = world.place(..)`) as a level (`art_place.py`), with `place: "/Game/Maps/Vale"`: a level of its own, made or opened, and
  saved. `place: true` stands it in the open level, which is left unsaved, and where that has a sun, a sky or a fog, none of the place's
  comes beside it. What is put is an actor each; what is strewn is one actor a kind with an instanced component, its tint in two custom numbers a
  copy; small things have no collision and are not drawn from far. The sky is the render's own, a picture of 4,096 by 2,048 on a sphere, with the sun as a
  directional light in lux and the air as height fog with a second layer for mist, both worked out so that the same metres hide the same. Spray is
  local fog, the eye a camera. Tags hold what was set: what a person moved, or erased of the copies, stays theirs; what the recipe has no more goes.
  How light it is shown is a post process volume over the whole level (`X_Look`, left out where the level has one): the engine's own metering with the
  curve of `render/meter.rs`, so night stays night. What shines in the recipe is a light too, 32 at most and the first 6 with shadows: a sign, a window or
  a lamp is measured from its glowing faces (`place/out.rs`, `lamps`), a flat one a rect light each way it faces, any other a point light, as strong as
  its brightness times its face; one shut in a room is none. The fog has one colour for all of it, so hills and houses that stand before the sun are
  counted in it (`open` in `place/mod.rs`).
- **Covers, leaves, water and falls** get a parent each (`art_grown.py`: `M_Art_Cover`, `M_Art_Plant`, `M_Art_Water`, `M_Art_Falls`) with the same
  arithmetic as `render/cover.rs` and `render/water.rs`, so they lie there as they do here. A change to one is a change to the other:
  `cargo test -p relay-cli unreal_art` compiles the HLSL when `glslangValidator` is installed. Water is Unreal's single layer water, which flows
  down its UVs; leaves move by the marks in their file. Seen in 5.9.0 on 25 December 2026, water and ferns again on the 26th. A picture read there with `Texture2DSampleGrad` is told
  how it changes with V turned over as V itself is, times `View.MaterialTextureDerivativeMultiply`: without the first all that is seen aslant is drawn
  out into streaks, without the second it is blurred wherever the engine draws small and makes large. Only there, since the render has it not: a cover has pits and
  grains down to millimetres where a pixel is finer than its pictures, and leaves are darker where the mesh says they are shut in, and mirror little.
- **Shoes and gloves** need nothing of their own there. The engine's own skinned man in boots and gloves, 24 moments a clip: his lowest
  point is 0 to 1 mm under the floor walking, creeping and standing, and 5.5 mm at most running, between flights of 43 mm.
  A woman in pumps walks there as here: her lowest point stays within 0.6 mm of the floor, her ankle 11.9 cm over the ball of the foot while the shoe is flat.
- **How long it takes.** The figure of 330,000 triangles with 15 pictures of its own, a clip and its ragdoll: 8 to 20 s the first time on a busy machine,
  0.1 s when nothing changed. The first glass, veil or skin in a project also waits for the engine's shaders, some minutes at worst.
- **What has only a name** in the file (`RedLeather` with no `material(..)`) is plain white there, though here it is drawn as the leather. The import says so.

## Renders

`art_render` draws finished pictures (icons, sprites, menu and promo art) by following paths of light
on the CPU, where the games' scripts used Blender's Cycles. `relay-art spec render` lists every
option; a recipe names a picture with `render(..)`, or a call asks for one of a recipe or a file:

```python
render("Trophy", of="SM_Trophy", light="studio", floor="shadow", size=1024, sizes=[256, 64])
render("Drill", of="SM_Drill", camera={"tilt": 90, "flat": True, "across": 2.4}, size=320, sheet={"turns": 4})
render("Case", of=["SM_Glass", {"of": "SM_Hollow", "mats": {"*": {"glass": 1, "ior": 1}}}, "SM_Cup"],
       mats={"Glass": {"glass": 1, "color": "#dff5ee", "depth": .6}}, light="product", floor="#e8ecf4", size=[1920, 1080])
```

To look at one place, `crop=[left, top, wide, high]` draws that part alone, `zoom` times as fine, with the light, blur, embers and
vignette it has in the whole picture (glow from what shines outside it is missing); a part of a 780 by 1310 picture of a whole character takes
under 3 s. `beside="refs/hero.png"` shows the same part of a reference at its left, which is how likeness is checked one detail at a time.

`camera=[{"name": "whole", ..}, {"name": "face", "on": "head"}]` takes a picture from each, `<name>.face.png`, of one scene built once. A
sheet's `times` are the seconds of its frames, or `"moments"`: the start and end of the clip, what its acts and feet say of note, then the poses
least like those already there (`watch::moments`). A strip or a film of a clip has among its `findings` every error `build` would refuse that clip for,
looked for on the figure as it was made and kept by its key. What `scene()` stands round a figure in its clip is drawn too, in grey, unless the
thing itself is in the picture at that place (`render/around.rs`); `"scene": False` beside `of` leaves it out.

Pictures land in `.relay-art/renders/` (or `out`), a copy of at most 768 px over grey in
`.relay-art/views/`. The answer has the noise left, how much of the picture the subject covers, how
much of it is burnt out or black, and `findings` that say what to change, so an agent can tell from
numbers whether to look again. A picture whose ask, models and textures have not changed is not drawn again.

- **Light:** every surface aims for a lamp and follows a bounce, weighed against each other; lamps
  are areas, balls, spots, suns, glowing surfaces and the world (a sky, soft windows in it, or a
  `.hdr` or `.exr` photograph). Watts are Blender's. The sets (`studio`, `product`, `icon`, `day`, `sunset`, `night`,
  `soft`, `even`) stand round the camera and grow with the subject.
- **Surfaces:** glTF's metal and roughness with its textures, a clear coat, glass that is rough or
  coloured by depth, thin panes, light under skin and wax, vertex wear and dirt. No light is made or
  lost: a white thing in white light cannot be seen (a test, within 2.5%, for eight materials).
- **What the file or `material()` says counts:** alpha, glow strength, transmission, coat, sheen and light under the surface of any
  `.glb`; `mats=` goes over it with the same words (`sheer`, `sheen`, `glow`).
- **Glass lets shadow rays straight through, tinted,** so what stands in a glass case is lit
  cleanly. Bright patterns gathered by a lens need `caustics=True`, which is slow and grainy.
- **Light found once is shared:** what falls on matte places a path meets second hand is kept in
  patches (6% of the subject's size) and read by the paths after it, so white rooms end after a bounce
  or two. What the eye sees itself is never read from there. `exact=True` follows every path to its end,
  to check against; the two agree within 4% part by part (a test).
- **Samples go where the noise is,** pixel by pixel: 16 everywhere, then more for each as its neighbours'
  noise says, up to `samples`. Most of a picture ends at 16 to 30, its edges and glass at the most.
- **Cleaning:** colour is divided out, five passes blend what is alike in colour, slant and clearness
  and no brighter than noise explains, and colour goes back in, so textures stay sharp. What light owes to scratches, pores and
  threads is taken off before and put back after: how it goes with their lean and dullness is found from the sixty pixels around at once
  (a line through them, as in Bitterli 2016). Brushed steel at 96 samples keeps .61 of its lines that way, and .32 without.
  `denoise=False` turns it all off. What shows
  nothing at all, no surface and no light, has no part in it: round a thing before a clear background it stays as clear as it was.
- **Clear backgrounds** have real alpha, through glass too. A PNG has one alpha for all three
  colours, so coloured glass keeps its tint as a thin layer of colour. `floor="shadow"` keeps only
  the shadow, faded out before the edge of the picture.
- **Sprites a game can light** (`relief=True`): `<name>.normal.png` holds the way each pixel faces the camera and
  `<name>.depth.png` how near it is, in the same cells and with the same edges as the picture. Both are looked up at the first
  surface, bumps included, so they have no noise; they cost half a second at 1024 px, mostly for writing the files.
  Draw such a sprite with `light="even"`, or the light in it and the game's will not agree. Glass counts as a surface.
- **Bumps by code:** a material, or the floor, may be a `tex.tile` of the recipe (`{"tile": "T_Hammered", "like": "Gold"}`),
  laid by the model's UVs (metres on all shapes but `uv="wrap"` ones).
- **Motion blur is in the rays** (`shutter=.5`: open for half a frame; off unless said). Each path has a moment of its own,
  and meets things, lights and camera as they are then, so shadows, mirrors and clear edges blur with them. What goes about is
  kept at 3 to 33 moments, as many as its way needs to be true to 0.3 px (a sword's arc is an arc), in one tree whose boxes and corners go from each to the
  next (`relay-mesh`'s `Moving`); what stands still stays in the plain one. It goes about by a clip (skin, swinging cloth and
  face shapes; a loop runs on past its end, another clip stands still there), by a thing's `speed` and `spin`, or by the
  camera's `spin`, `pan` and `speed`. In films it is of a frame, `art_film` has it too (its own quick pictures, up to 32 for each).
  A disc that goes by covers each pixel for as long as it was there (a test).
- **Same ask, same bytes,** on any number of threads, unless the clock stopped it (`stopped_by: time`).

Time and memory (release build, 16 threads, other work running) are in `docs/perf/ART-RENDERS-2026-12-21.md`:
a 512 px icon in a second or two, a 1080p studio picture in 5 to 7 s, glass in a white room at 1080p in 13 to 15 s,
all under 270 MB. A large picture is drawn and cleaned in bands, so its size costs little memory.

`draft=True` answers in half a second at 512 px, two with haze and smoke in it (24 samples at most, coarse air), to place things by. What is not painted yet is painted at 1024 px for it, whatever `size` the
texture has, so a colour or a wear tried out is seen in a second; the whole pictures are made when a render, a build or an export wants them.
An edit to a garment (a coat's length) does not wait for the finished cloth either: in a draft only the garments whose fall is not kept fall, those edited
and those over them, as a sheet of half as many threads each way that is let be once it nearly lies still. What follows is less too: tried in fewer poses, swung in the
clip that is shown only, not mended where it comes through in a pose, hair by the strand and hanging still. The answer's notes say that it is such a draft. It is kept
apart from the finished figure, which comes out the same bytes whether there was a draft or not (`tests/draft.rs`). What is there whole is shown whole.
A recipe's own `size` is made small for it, keeping its shape. A place under a sky has 8 samples a pixel and light that is thrown on twice: valleys,
streets and woods of millions of triangles are looked at in seconds once their things are made.

An answer that took five seconds or more says in `time` what they went on: making things (and which), setting up, light and air, metering, drawing (and
which things the eye met where it took longest) and cleaning. Things made are kept, on disk too, so they cost nothing the next time.

`.exr` is read by our own code (`render/exr.rs`): one part, lines or tiles, half, float or whole numbers, plain, RLE, ZIP, PIZ or PXR24;
B44, DWA, several parts and deep pictures are refused with what to save instead.

Weak: haze, smoke and motes are not blurred by `shutter` (they are drawn as in the middle of it), and a way is
made of 32 straight pieces at most: what goes all the way round in one frame, 500 px across, is about a pixel off its circle.

Not done: displacement, lamps seen through `caustics=False` glass as bright patterns, and an
alpha of its own for each colour.

### Only what is looked at is made

A picture of a figure that stands needs none of its clips, nor how cloth and hair swing in them, which take longer than all the
rest of it; a picture, a film or `rig` of one clip needs that one and those it starts from (`src/want.rs`). So a look makes no more
than that, and says what it left out: `"not_looked_at": "clips Walk, Kneel: not made for this, so not judged; build makes them
all"`. What is wrong with those is not known yet, so `build` before a figure is called done: it, `check`, `review`, `query` and
`export` make and judge all of it. A look is the same whether a build came before it or not. Where cloth or hair swings, a clip is
made with all the others, for the bones that carry it are fitted to them together; and a look that fails is made again with
everything, so that it says what is wrong of the whole figure.

### What an edit makes again

What a figure is made of is put in last (`src/rig/names.rs`): a trim that is `Gold` and was `Brass` makes no point, clip or hair
anew. A name that something else in the recipe asks after (`f.grip("Sword", ...)`) is part of the shape as before.

Hair of a person's head is known again by the body and by what is worn in the room it looked in (`src/groom/near.rs`): another
poleyn grows no brow anew. Hair that lies on what is worn grows again with every change of that.

And a body is not made anew as a whole. Each plate is known by itself, the body and clothes under it and the plates it lies on
(`src/rig/plates.rs`), so another helmet leaves the rest of a suit as it was, and those that lie on none of each other are made
side by side; and only points that something changed near ask again how shut in they are (`src/hollows.rs`).

Of a painted figure the names are put in before it is painted, for paint is laid by them. How it is laid out and what was found on
its fine shape do not go by what its materials are called, so another trim finds both there. And where coats differ from the last
painting's in no more than colour, gloss, metal and light, the pixels of those materials alone are painted, over the pictures there
are (`src/tex/again.rs`): where a scratch runs and what stands out stays, normal map and all.

### On the graphics card

Where there is a graphics card that follows rays by itself (Vulkan's ray query: NVIDIA from the 20 series on, AMD from
the RX 6000), it draws the picture and the processor is left alone (`src/render/gpu/`, wgpu; no window, no display). It is
the same picture: the shader is the processor's tracer over again, with the same numbers drawn in the same order, and a test
holds the two to each other for each material and light. `drawn_by` in the answer says who drew it.

- **What the card cannot draw, or not now, the processor draws whole,** and `drawn_by` says why: `processor: it has more than 8
  clouds`. So for no card, one without ray query, too little free memory, one that was lost, and what the shader does not
  know: more than 8 smokes, 8 layers of haze, 65,534 materials or 16 million things, light that parts more ways
  through glass and cloth than are kept, and strands of hair with `exact=True`, where each is to be met.
- **`gpu=False`** (or `RELAY_ART_GPU=0` for the whole program) leaves it alone: to compare, or while a game needs it.
  `RELAY_ART_GPU=any` takes a driver that runs on the processor too (Mesa's lavapipe): slow, but the tests of `tests/gpu.rs` then run where there is no card.
- **It keeps out of the way:** work goes out in pieces of about 5 ms, so the desktop has its turn between them. A picture begins
  with small ones, a piece that held the card for 200 ms makes the next ones up to 64 times smaller, and where even those take
  over a second the processor draws it; a card that was lost twice is left alone until the program is started again. A picture takes no
  more than 60% of the memory that is free; a picture larger than that is drawn in bands; after 20 s without a picture all of
  its memory is given back. The card is opened by the first picture, not when the program starts.
- **What does not change stays on it:** meshes and textures are known by what is in them, so a second picture of a model
  sends nothing but the camera and the lights, and a thing strewn in a hundred thousand copies lies there once. The processor keeps its side too: the last three figures as they were put together, and
  the models it read for a picture (`render/keep.rs`, 768 MB at most, gone after 90 s without one).
- **Its shaders are made once a machine:** the driver takes seconds for them the first time after an update of relay-art or of the
  driver; then they are read from `~/.cache/relay-art/gpu/`.
- **Air, motion, hair, a sky and effects have shaders of their own:** a picture without them pays for none. The light in haze and smoke is found on
  the card before the picture is drawn. What goes about has its boxes per moment on the card, and its triangles are met where
  they are at each path's moment.
- **Built without it** (`--no-default-features`), relay-art has the processor alone and none of wgpu.

A pixel's light is the same however the work was cut, for what it adds up is added in the order of its samples; so a busy card, a
small one and a picture in bands give the same bytes. Another card or driver may differ in the last digits, as another
processor does. What it costs beside the processor is in `docs/perf/ART-GPU-2026-12-24.md`: a character of 364,000 triangles
at 620 x 1040 in 0.7 s for 5 to 8, a draft in 0.2, 1080p in 1.7, a 900 x 900 portrait with 80,000 strands of hair in 9.4 for 27.
To teach it a new material, thing or volume, begin at the head of `src/render/gpu/mod.rs`. Until that is done
relay-art does not compile with a new field of a material, a light or the air: `named` in `gpu/load.rs` asks what to do with it.

## Atmosphere

A picture of a place has air in it. `relay-art spec atmosphere` lists all of this; each is an option of
`render()` like any other:

```python
render("Saint", of=["SK_Saint", "SM_Censer"], mood="saint", smoke="SM_Censer")
```

- **Moods.** `mood="saint"` (or `hero`, `forge`, `moonlit`, `crypt`, `battle`) is light, haze, motes, what
  is far behind, bloom, vignette, tone and grade in one word; whatever else is said goes over it.
- **Haze and fog** are said by how much they hide of what is far behind. The light in them is found
  before the picture is drawn: from the lamps, shadows and all, on a net of the eye's own (150 columns, 64
  deep), and what is thrown on and on, on a coarse one, a few rounds whose rest is worked out from how fast
  they fall. A ray of the eye then only reads along its way, so air adds no noise and is kept out of the
  cleaning filter: it cannot blotch.
- **Smoke** (`incense smoke steam chimney dust fire torch explosion magic`) is a real simulation: air on a
  grid of 48 to 96 places across, made free of pressure by multigrid, with its whirls kept up, and one to
  two million points carried by it, so that a thread stays a thread. From a name it leaves the top of
  that thing, a chain it hangs by left aside; from a bone it follows it. A cloud is made once in a process and kept.
- **Smoke goes round what stands there** (`fluid/walls.rs`): the picture's things, and figures in their pose, are in the air's grid by how
  open the sides of its cells are, so a sheet thinner than a cell stops it too. No air goes through a shut side; a point that meets a triangle
  goes along it, so none gets through however thin it is (a test: exactly none above a ceiling 2 mm thick). Under a ceiling the box is as low as that and as
  much wider, for there it spreads. In a film, figures and things part the smoke as they move. It is kept by what stood there. `solid=False` turns it off,
  and with nothing near the picture is the same to the byte.
- **Smoke over a fire begins in its flame** (`draw.rs`): a `smoke` told a place over a `torch`, `campfire` or `brazier` flame starts in the upper half of it and comes in as that goes
  out, so there is no gap. Of a crowd (`strew`) the one nearest stands in the smoke's way, where it stands. What reaches the side of its box thins out before it.
- **Fire gives light by its own shape** (`render/flame.rs`): paths aim for where it burns, in some thirty places up its height, more often for
  the parts that are near; close by, where that is a poor way, what a path finds along its own line through the fire counts instead,
  each by the chance it had. It agrees with looking every way from a place by it, in it and far off (a test, within 4%).
- **Haze turns blue far off** when asked (`haze={"much": .5, "far": True}`, or a colour): from what is sharp on to well before its end. No mood
  has it: tried in `hero`, `moonlit` and `battle`, it made them no better.
- **Motes** are as large as the lens would have them where the picture looks, whatever else stands far behind; near the eye they are large and soft. With a torn flame in the picture `embers` and `sparks` fly up out of that, few, and go out on their way. **Halo** is a thin ring that gives light.
  **Rays** is a beam cut by a pattern, which any spot can have (`gobo`).
- **What a test holds it to:** white smoke in white light cannot be seen (0.01 of 255 off in the mean),
  air that is not there changes no pixel, and the same ask is the same bytes on any number of threads.

**Effects for the game** (`art_effect`, no recipe): the same simulation as a flipbook with alpha, a power of two
a side, every place of its grid a frame. A loop's last frames give way to those before its first. Beside it: `_6P` and `_6N`, the light it
gives back from six sides (Unreal's six way lighting; the last one's alpha is what glows), `_MV`, how it moves
to the next frame, `_N` when asked, and a `.json` with cols, rows, fps, where its source is in a
frame, and what to type into Unreal and Godot. It looks straight through the smoke, so one sheet serves any light.

**Films** (`video=True`, or an `out` ending in `.mp4` or `.webm`): a picture that goes round its subject or plays its clip, and
`art_film` with `video=true`. ffmpeg on PATH writes it (H.264 at a quality that hides its own work); without it an animated .png is written and a note says so.

Weak: a floor that is only `floor=` is not in smoke's way;
haze takes on its far colour for the eye by depth and does not dim red and blue differently, as real air does.
Timings: `docs/perf/ART-ATMOSPHERE-2026-12-23.md`, and for motion blur, solids and firelight `docs/perf/ART-LIGHT-AND-AIR-2026-12-23.md`.

## Scenery

A place is a ground, an eye, things put on it and others strewn over it by rule, under a sky. `relay-art spec places`,
`sky`, `covers` and `generators` are the calls; what a maintainer needs beside those:

- **Copies** (`render/crowd.rs`). What is strewn is held once with a tree of boxes over its places (`relay-mesh`'s
  `bvh/boxes.rs`), so 100,000 copies take under 20 MB. A copy is a turn, a size and a tint. `tests/scenery.rs` holds them to the same
  picture as the things put one by one.
  The greatest of them are put in as their boughs (`apart`, up to 131,072 boxes more): where great trees stand in each other's boxes a ray need not
  look into each. A wood of 130 oaks with 16,600 small things on its floor, 480 x 270 on four cores: 38 s before, 27 s after, the same bytes.
- **The place** (`place/mod.rs`, `star_place.rs`) is worked out in `Engine::level`, after its assets are built and before what falls.
  Each strewing draws its places from its own dice, so another line above it moves nothing. `into=` puts a thing in the room
  `world.rock(hollow=)` cut, by the numbers the rock's own shape holds (`massif::Hollow`), a step before its back wall. A picture from
  another eye than the place's own (`render/stand.rs`) is lifted over the ground, and what is strewn by distance (`far=`, `thin=`) is
  drawn again from there (`Place::seen`): the same recipe is thick with grass wherever it is looked at. The file that goes out has the place's own eye's.
- **What comes by itself** (`place/near.rs`). A short recipe is a bare one, so a place is given what a careful hand would add, in the words a
  recipe has: they are run as a recipe of their own and its assets (`SM_Near...`) and lines join the place's. Turf before an eye has a sward,
  stones and fallen leaves; a ruin has blocks, crumbs and moss at its foot; two rows of houses have a street between them, which ends at houses.
  Bark, stone, carving, mortar and plaster nobody painted get a ready cover (`world::bare`). `wild=0` leaves the first three out.
  Shrubs come as thickets, along water and at the edge of the trees the place strews, with a few alone. Stones lie in the ground by a
  quarter of their height (`BEDDED`; `sink=` says otherwise) with earth, tufts and crumbs round them, moss is fitted to what it lies on and left
  out where nothing is under its rim. Small rolling land ends in outer hills (`SM_NearHorizon`), stone stairs over a slope stand on rubble
  (`SM_NearFooting_...`), and where a brook passes within about its own width of them water comes down over that side (`SM_NearRun`; none if the
  recipe has a `world.water(stairs)` of its own).
- **One sun** (`place::risen`). A low sun (up to 20 degrees) that a hill or a mountain keeps from three quarters of the land before the eye goes to
  the nearest place from which it reaches two fifths of it, for the sky, the shadows, the mist and the file for the engine alike; the picture's note
  says from where to where. `p.sky(hold=True)` leaves it. Trees and houses are not asked. Another eye's picture has the same sun.
  The checks say nothing of how the tool made these or a house of one line: no recipe could mend it.
- **Whole places to copy from**: `crates/relay-art/recipes/` `valley`, `dusk`, `dawn`, `street`, `brook`, `wood` (`.star`).
- **The sky** (`render/sky.rs`): the air's own light, raymarched heaped clouds and layers, stars. It gives the tracer three things: an
  even map all round for light, the sun, and a sharp plate for what the eye sees. **The air** (`render/far.rs`) is a grid of froxels,
  deeper the farther off, with the sun's shadows in it; low mist lies in it at a level.
- **Covers** (`tex/cover.rs`, `render/cover.rs`): a stuff and up to three over it, laid by how a surface faces, tiled in the world's
  metres from three sides. Marks come from the mesh's colours (R pale edges, G dark hollows). The stuffs of nature are `tex/nature.rs`.
  What grows is straw in one place and deep green in another (`dry=`, `cover::dry_at`), and copies of grass and fern strewn there take the same tint.
- **Rock as large as a hill** (`world/massif.rs`) is a distance on a grid like a sculpted body, so it overhangs: ribs between upright
  joints, each with a top of its own, tall blocks, chips, beds, and what fell at its foot. Places far from its skin are not worked out,
  which is most of them. `tex/noise.rs`'s `facets` is chipped stone: flat faces that break off at an edge.
- **Trees from words** (`world/tree.rs`). Every kind is the same growth (places that want light, each joined to the nearest wood)
  with other numbers; `crown=` says where those places are and `leaf=` what hangs on them. A flat crown gets a few great limbs first, or
  it would be a broom. A trunk that winds is drawn as strands and has three rings where others have one.
  It is stretched to the height it was asked, as growth itself ends a little otherwise from one machine's sines to another's. By itself a tree has no more than
  110,000 triangles, plainer and larger leaves for it, and as many as it grows where it is outdoors (`AssetRecipe::scenic`: over 20 m, or under a cover); `tris=` says otherwise.
  Needles of a flat crown lie in pads, shoots all round a twig's end. The trunk's foot runs out into its roots (`splay`).
  A broad crown's leaves stand in clumps (`Wood::clumps`), each lit as a dome of its own, with sky between them; a taller tree has more leaves, hardly larger ones.
- **Leaves near by** (`world/leaf.rs`): an ivy's has five lobes, a vein to each and a curl of its own, a fern's is leaflets in two rows, and
  vines hang in bunches; farther levels are plates.
- **Leaves** nobody painted are `foliage`, `needles`, `ivy`, `fern`, `fallen` or `petals` (`tex/stuff.rs`): each lies between two colours by the B of its
  vertex colour, and light comes through (`KHR_materials_diffuse_transmission`, two-sided foliage in Unreal).
- **Water** (`world/course.rs`, `world/water.rs`, `tex/water.rs`, `render/water.rs`). A land's streams, pools and paths are laid into its
  heights after they are at their full fineness, and `world.water(land)` makes the top from the same lines, so the two meet. A stream
  is nowhere over the ground: it cuts through what rises in its way. Its falls stand where the land is steep, its bed shallow at a lip and hollow
  under a fall. `world/spill.rs` lays its stones (great ones beside a fall, some in its lip, ledges, feet, shores, pebbles in banks) and lets the
  water down thread by thread: it leaves the lip as fast as it came, is met by ground and stones, and lands; the clear sheet (part 0) follows the
  threads, three torn white ones (part 1) hang before it and run out over the water below. Stones nobody gave a cover have `river rock`
  (`star_cover::plain`), wet below the water's height by B. What falls down a rock is
  threads marched down its skin, thrown off where it juts, and three sheets drawn over them. UVs are metres, v along the flow (seconds
  times 6 where it falls, so that a panner speeds up on its way down). `world.water(stairs, width=, at=, low=)` runs down a flight of steps: a thin
  sheet on each tread, thrown off its nose, foam where it lands; `at` is its middle along x, `low` how far it falls on under the lowest step.
- **What a point's colour says.** R worn, G dirt, B a number of its own, A wind. A land with water or paths: B wet, A half of how trodden
  (never over .5, so a full A says there is neither). Water: R white, B how fast. A mesh says so itself by the point layers
  `finish::OWN`. In a file whose material reads it (`Stuff.marks`: covers, water, leaves) it goes as `TEXCOORD_1` (R, G) and `TEXCOORD_2` (B, A), the same bytes: a viewer would lay
  `COLOR_0` over the colour, and Unreal keeps a mesh's colours as sRGB.
- **Gothic stonework** (`world/gothic.rs`) is lines on a wall's face with a moulding led along them (`Draw::led`): an arch is struck from two
  middles, every step round it is the same line farther out, tracery halves a window again and again and finds by bisection the ring that
  fits over each two. Whatever is drawn is a closed body, right side out, or `ruin` could not cut it. Paving is `world/paving.rs`.
- **Ruins** (`world/ruin.rs`). `Kind::Ruin` holds the shapes of all its parts and breaks them by one surface: a height for each stone's
  place on the plan, no steeper than a wall comes down, searched until `gone` of it is gone. Each body wholly over it goes, each it crosses
  is cut by manifold (`solid::Shop`), one with no width to speak of snaps at one height. Fallen pieces are cut out of what went; rubble is dropped stone by
  stone on a map of heights. What no longer touches anything that comes down to the ground falls as well (`held`). All parts are made at once and
  the last few kept, since each part is asked for on its own.
- **Castles** (`world/castle.rs`): a tower is a ring of storeys with a roof, a castle is a plan of them round halls with buttresses that
  run down (`root=`) into the rock it is put `on=`, an aqueduct is piers and rows of arches with one end broken. They take the same `Stone`, `Carved` and `Slate` covers.
- **What took long is kept on disk** (`shelf.rs`): a part's mesh, a cover's tile, a sky's weather and plate, or a whole finished
  asset that took more than a quarter of a second, by its key and the build of the program that made it, under the cache's cap. A finished one is kept
  whole only when nothing painted, shattered or sewn is in it. A large place opens again in seconds after a restart.
- **Beds** (`world/bed.rs`): flowers, moss, fallen leaves, a fallen trunk and a broken one that stands (`snag`), vines and dead roots that come over an edge along x.
  A `meadow` (`world/meadow.rs`) is blades, flat leaves and dry stalks in one tuft, two materials.
- **A mount** (`massif.rs`, `Body::steps`) goes up in buttresses, each with ledges at heights of its own and gullies between, so that a castle put `on=` it runs down
  into it and trees strewn `on=` it with `slope=(0, 34)` find where to stand.
- **Town houses** (`world/house.rs`): walls floor by floor, a roof, doors and shutters are `kit.rs` pieces moved into place; sashes, jetties, lamps and
  chimney pots are its own. Behind a window is a room (`Room`, a lamp in it when lit) and the glass is a pane with `depth=0`, so its light falls on the street.
  What stands before a wall is `world/yard.rs`: `world.goods()` heaps the props of `world/prop.rs` so that none is in another. `world.prop("tent")` (`world/tent.rs`) is pitched: cloth that sags, seams, guy ropes to pegs, one half of its door tied aside. **Rows** (`Place::Row`) put things edge to edge by how wide each is at a man's height, and are `put()`s from there on.
- **By what was strewn.** `on=`, `near=` and `off=` of a strewing may name copies too (`Many`): each is drawn as one and then a place on it, and what is
  near is found by squares of the map. Things that stand are held by their own triangles and a turn, once for all of one asset.
- **What the ground hides** (`place::behind`): a thing that was put and that the eye does not see for the land is said, with the `up=` that sees it.
- **What the eye goes on seeing.** `sight=tower` on a strewing leaves out all that would stand before it (by its angle from the eye and its height), and nothing
  strewn stands in the eye or round it (`CLEAR`).
- **Rain** (`Cover::rain`, set for all by `p.rain`): wet by how a surface faces, then water in what lies deep in the stuff, then puddles by a noise. The same lines are
  in `render/cover.rs`, `gpu/wgsl/cover.wgsl` and `unreal_py/art_grown.py`. What is no cover is only darker and smoother, in renders; in Unreal it stays dry.
- **Many lamps** (`render/lamps.rs`): what glows is taken apart where it lies apart, each lantern and window a lamp of its own, on copies too (131,072 at most). A place
  looks at 14 branches of a tree over them, the near ones opened, and goes down the one it picked by how much each side gives there; the way back up says how likely a
  lamp met by a bounce was. A street of 200 lamps has no specks at the samples a day has. The graphics card aims by material and hands a picture with more than 8 lamps on copies to the processor.
- **How light a place is shown** (`render/meter.rs`): measured on a picture 96 wide of the whole view, whatever part or size is drawn, and gone .42 of the way to a
  day's at a low sun and .78 at a high one (`"meter": 0..1`, 0 off; `"exposure"` goes on top). The answer says it as `metered`, in stops. A film keeps what its first picture found.
  What is there counts five times what sky does, so half a picture of sky does not leave a gorge black; it never opens so far that the sky turns white,
  and what is still too dark then is left to the local exposure (`local.rs`), which is raised for it unless `grade` says how much.
- **Local exposure** (`render/local.rs`): means of light among what is near in the picture and in brightness, brought toward the middle grey. On under a sky, as
  Unreal has it on.
- A tile named `T_Bark` lies on the material `Bark` in a render when nothing else is said of it, as it does in a game.

## Effects

`relay-art spec effects` lists it all. An effect with a shape is one line of a recipe, or said on the spot in a render:

```python
effect("Orb", "orb", color="blood")
render("Priest", of={"of": "SK_Priest", "clip": "Offer"}, effects="Orb")                       # over the higher hand
render("Duel", of=["SK_A", "SK_B"], effects=[{"kind": "beam", "at": "hand_r", "to": [2, 0, 1]}])
```

Shapes of light: `orb beam lightning stream ring trail aura shield flame`. In the air: `leaves petals feathers ash snow rain dust`.
Water: `splash water`. And `explosion`. Each stands where it makes sense when it is told nothing, follows the
bones it is put on, moves by the picture's clock and is as it was after `loop` seconds (4), to the byte.

- **Worked out, not sampled** (`fx/glow.rs`). All of them are strokes, balls and glowing mist whose light along a ray has a formula: a stroke is what a
  bell-shaped brush leaves that was drawn along it, cut so that the pieces of a bent line that meet are one line with no knots. So they
  bring a picture no noise, are kept out of the cleaning filter, and nothing in them is thinner than a pixel or twinkles for it. Rays that bounce find them too: they are seen in
  mirrors, metal and glass.
- **They light what is near** through a few boxes each that hold how much of it burns where; paths aim for those as they do for fire. A test holds that red
  light falls on a grey floor, more with `light=3` and none with `light=0`.
- **Bright in any light.** `glow=1` is measured in what the picture's exposure makes of it, so an orb looks the same by day and by night.
- **The lens.** They are drawn out by `shutter` along the way they and what they are on go, and are soft where the lens is not sharp, with as much light in all.
- **A trail** finds the two ends of what is made of a material (`on="Steel"`) and looks back along the clip by itself, for as long as `seconds` says.
- **An aura** is flame round where the posed body is: how far each place is from the skin, nearer upward, times folds of noise that rise.
- **Alone**, `render(of="Orb")` fits the picture to it, a film of it is one loop, and the answer says when it is too bright to read.
- **A quick look** (`fx/look.rs`): `art_view` with an effect's name shows four moments of its loop, `art_film` eight, or with `video` one loop as
  a film; light in the dark, things in studio light. The answer has `in_a_game`: how many particles there are at once and how many times over a pixel of
  it is drawn. `art_check`, `art_view` and `art_export` warn of what is slow in a game (`fx_many` over 5000 at once, `fx_overdraw` over 6 times), and a
  clip whose effect is not where it was when the clip starts again is told so.
- **An orb** (`fx/orb.rs`) is three skins of dark fire, one in another, with bright threads wound round them, and what is white hot in its middle seen through their gaps.
  Its tongues are no ribbons but a shell of fire a ray looks all through: they begin at the skin, are whipped round as it turns and blown up, before it and behind it.
- **Lightning** (`fx/beam.rs`) is a thin thread too bright to look at in a close sheath of its colour, straight for a way and then sharply turned, with thinner
  strands that part from it and come back, and arms that thin out. The air lights up along where it goes, not round each corner, or it reads as a soft tube.
- **A shield** (`fx/ring.rs`) shows at its rim, where it is struck (off to one side of what stands in it) and where it meets the ground; it clears where one looks
  straight in and before what stands in it. Its card's twin is `paint_shield`, its Unreal one `FX_SHIELD`.
- **A flame** has no surface: a ray adds up what each place on its way burns, so it is brightest where most of it is looked
  through and ends in nothing. A candle's or a lantern's hangs still and is worked out as it is: blue foot, dark over the
  wick, bright body, a tip that dims. A torch's, a campfire's and a brazier's are tongues bent and torn by two sizes of
  rising eddies, kept in boxes. What burns at a height left the wick a little before, so its axis goes by where the wick
  was then: carried, it trails, with no word said. A torn one is thin sheets of soot that shine and hide each other, white where they are thick and hot, with gaps between. Model no flame out of a glowing solid: it has an edge.
- **What a wood fire does to what is near** (`fx/bed.rs`) comes with the word `campfire`, `brazier` or `torch`: it is painted on what a ray
  meets round the fire's foot, and by what that is made of (`fx/char.rs`): wood is black and split into blocks, laid in the world and not along the
  log, that glow deep in the cracks on the side the fire is on and have ash on top; cloth is singed and embers creep in it; stone and metal only take
  soot, so a torch's iron stays iron. What a thing is made of is read from the tiles its texture lies on, through moss, dirt and wax, or from its
  material's name. A bed of coals lies under it, looked for by the ray in a table of heights. `coals=0` leaves all that away, for a recipe that
  models its own. A flame in a hand and a wick have none. In Unreal it is a decal (`M_FX_Coals`), which cannot tell wood from stone: near the
  fire all is charred, farther out all is sooty. What stands round a fire throws a shadow there only with
  MegaLights and hardware ray tracing on in the project; the import says so where they are off. An explosion scorches what is near it by the same code.
- A flame `at` a thing by its name burns at that thing's foot; one like a torch climbs to the height of what it burns on.
- **Film makes fire pale**: `tone="agx"` turns yellow to cream, so under it a fire's own colours are redder (`Now::film`).
- **In the air** (`fx/flying.rs`). They fill the world and not the picture: so many to a cube of it, the same cube over
  and over, and the camera only chooses which are made. So a leaf is where it should be in the next picture of a film, each goes
  whole cubes and whole turns in a loop, and it ends as it began. Each kind sinks as fast as the real thing (a leaf 1 m/s, a
  feather 0.3, rain 8), swings from side to side, some turn over and over; `wind` carries them. Leaves, petals, feathers and ash are
  faces, cut (maple, oak, oval), curled and coloured each by its own number, and light comes through them; snow, rain and dust
  are flecks drawn over the picture as lit as the air there is. Some are always near the lens, and where no `fstop` is told
  it is opened so that those are soft and the subject is not.
- **Water** (`fx/water.rs`) is glass of 1.33 that is as deep a colour as asked for. A splash is thrown: each height of its crown left
  the water at its own moment and flies as thrown things do, so a wide one takes longer; then fingers, drops, a jet, rings. A still shows its best moment.
  Its sheet is torn and no two of its fingers are alike; they run out into threads that bead and break, with white spray, mist at its foot and foam on the water: the
  spray and the mist are lit flecks in the air, so `sparks` says how many there are.
  `water` is a ribbon along a path, or wound round the figure when none is told; its waves run along it whole times in a loop.
- **An explosion** (`fx/blast.rs`) is a cloud by the simulation smoke is made with (`crate::fluid`): two dozen bursts of different size, one after another, each thrown its
  own way out of the middle and torn by large eddies with small ones in them, over a floor they spread along. It cools at its rim before its middle, so what burns is
  seen through what smokes. The smoke rises, leans, and falls apart in clumps, its thinnest threads first. Out of it fly a flash, sparks, pieces that each
  draw an arm of smoke (`many`), and a ring of dust that runs out along the ground and rolls over itself (`dust`, 0 for one in the air, which then has no floor). All go by one clock, which is slower the larger it is, by the root of its size,
  as real ones are. A still shows it at 0.36 of that clock's seconds; `time` goes on from there. Its heads are cauliflower by three sizes of balls
  (`billowed`), sooty on their tops and hot in their clefts, round a hot heart; the dust is one volume, lit by the fire. `light` says how brightly it
  lights what is near, `glow` how bright it is itself.
- **What was blown up** is `.burst(open=95, petals=7, start=.35, seed=1)` on the drum's or can's solid: its lid gone, its side torn into strips from
  that share of its height up, bent outward. Leave its lid and what sat on it out of the recipe. An explosion does it by itself:
  `effect("Boom", "explosion", bursts="SM_Drum")` makes of that asset's first part `SM_Drum_Torn`, `_Lid` and `_Scrap1` to `3`, painted as it is and burnt. Put the
  effect in the drum's middle; in the game the shell stands there after the flash and the rest flies, draws smoke, comes down and lies. Take the whole drum away as it goes off.
- **What runs** (`spill.rs`): `asset.spill("Blood", at=(x, y, z), runs=5, wide=.025, long=1, pool=1)` lets something wet go on what the asset has so far: it
  fills the hollow it falls in to the brim, leaves where that is lowest, runs down the steepest way over edges and ledges, and stands in pools. `tex.like("blood")` is wet, dark and
  shining where it is deep and brown and dull at its edges; any material goes. `draws=[x, y, z]` on an orb draws a thread of it up from there.
  Sculpted stone (`weather`) is made with fewer faces only at the end, after that was laid on it, and then covers thin runs: say `.fewer(tris=24000)` on it before it
  is added, and what runs lies on the faces that are kept.
- **Smoke, haze and motes go with the rest.** A thing that goes through smoke parts it, drags it along at its own speed and leaves an
  eddy; what smokes as it goes leaves its smoke behind it, in a still too (0.8 s before it are worked out). `shutter` draws out
  smoke and motes along their way; haze stands still, and only what the camera does blurs it.

Times at 900 x 900 with the PC busy, all of the render: beam 1.4 s, lightning 2.5, stream 2, orb 3.5, shield 2.4, ring 4.3; an aura on a figure 4 to 9. At 600 x 800, alone: candle 1.2 s, lantern 1.5, torch, campfire and brazier 5 to 6. Leaves, petals, feathers alone 0.5 to 1 s, in a scene 2 to 3.5, blown with a shutter 4.7; a splash 1.5 to 5, a ribbon of water 1 to 3. An explosion works its cloud out first: 20 to 30 s for a picture, and about a minute for its film when it is exported, each once.
Weak: only an orb and a flame hide what is behind them (of the rest light is added), smoke does not catch their light by its shape, and a stream does not go round what stands in its way.

**What `art_export` brings of them** (`fx/maps.rs`): no film of an orb or a beam but small tiling pictures of what they are made of, by the
hand that draws the render, four numbers in each (`T_FX_*.png`), for a material to move, bend and colour at any size and from every side; and in
`manifest.json` under `effects` what each was asked for in metres and seconds, its colours, its way, and `lights_cd`, how much it lights. A flame is
told by what the air does to it, which no small picture holds, so it has a film of 64 cells, one loop. A candle's and a lantern's holds core, main and edge of its
colours and how blue it is. A fire that is torn (torch, campfire, brazier, fire) is let burn for it (`fluid/burn.rs`): hot air that rises through a bed of fuel, and
on places twice as fine how much of what left the fuel is still to burn, which runs down by the clock, so that a tongue ends in an edge and not in a haze. Its film,
512 pixels a cell, holds the three colours and how much it hides; `T_FX_<name>_Way`, a quarter as wide, how far what is seen goes until the next picture, how
bright it is round there and how much of it there is. `beats` in the manifest is how its light goes up and down through that film. The film is made in two to four minutes and
goes by the fire's shape alone (`like`, `wide`, `wild`, `seed`): another colour, size or brightness takes the one that is there.
The cloud of an explosion has one too: how much light from the eye gets to it, its own light hot and warm, how much of it there is; quick at first and slower later.
Beside it, half as large, how much light gets to it from the right, from above, from the left and from behind, and a quarter as large its own `Way`.
Pictures that are the same for every effect are made once; what was made stays in the disk cache (`fx/`).

**In Unreal 5.9** (`crates/relay-cli/src/unreal_py/art_fx.py`, `art_fx_looks.py`) `ue_model` makes of each a Niagara system `NS_<name>`, emitter by
emitter, with materials that are the render's own formulas (`M_FX_*`, an instance for each effect with pictures of its own), and a light.

- **What a person can set** on the component is in its User parameters: `Color`, `Core`, `Edge`, `Size`, `Glow`, `Light`, and `To` for what goes from one
  place to another; what flies has `Wind`. Sizes go by the component's scale too.
- It needs the plugin **Niagara Toolsets** (experimental, off as Unreal comes; Edit, Plugins). Without it the pictures and materials come and
  a note says what is missing: Unreal's Python has no other way into Niagara.
- Brought in again, an effect that did not change is left alone, one that did is made again in place, so what refers to it still does, and one that
  somebody changed by hand is kept unless `all: true`. The same goes for its materials. A material that was deleted is made again and worn again.
- Each system is started once before the answer. One that the engine would not start or left something out of is under `wrong`.
- **Water** bends what is behind it by a lens of its own: the engine's refraction pass tears thin things apart. It is lit for each pixel, which costs:
  about 4,400 shader instructions, a leaf 2,700, a fleck 830, and 240 to 600 for flame, beam, shield and orb. Few and large, not many.
- **Room**: a torn fire's two pictures take 24 MB of the graphics card's memory, an explosion's three 29; the ones they share 1 more.
- **Snow, rain and dust** are never drawn thinner than 2.4 pixels; what would be thinner is dimmer instead, so that it does not flicker. Dust is seen
  where light falls through the dark, and hardly in the open, as in a render.
- **A torn fire** is its film on upright cards that face the eye: a body, and tufts round it, each at its own moment of the loop, turned round
  or not, and smaller; and where it is `at` a thing of the recipe, up to eighteen small licks off that thing's wood or cloth itself (`fx/seats.rs`: `seats` in the manifest).
  A torch's rag glows and is a crust (`M_FX_Rag`), a campfire's coals are lumps, each of its own shape (`M_FX_Lump`), and smoke leaves soot on whatever stands over it (`M_FX_Soot`). Between two pictures what is seen goes on from where it was, by the picture of how it goes, so it does not show double and does not blink.
  Its lamp flickers as its film does.
- **An explosion** goes off once and is over. Its cloud is the film on six cards in depth, each its own size, moment and way round, with the same way from picture to picture: the game lights its smoke, which has a lit and a shaded
  side by where the level's sun stands (the first atmosphere light), and what burns gives its own light. Sparks, pieces,
  arms and dust are particles whose places are worked out from their age, so one of any size goes as the render's does. One by the ground
  leaves soot on it, a decal that goes twenty seconds after the cloud, grit, and small fires that burn on and light what is near. A black pall climbs from it for twice as long
  as the cloud lasts. Its light stands on six places on the outside of the cloud: from its middle it lit only the inside of the drum it came from. What stands in the cloud is hidden by how much of it is before it, so a wall beside it does not cut it. Start it again for another: the pieces fly another way.
- **The light of a fire, an orb and an explosion** comes from six places in it, coloured by how high in the fire each is, that wander as it does: so a shadow's edge is as
  soft as the fire is large. A seventh, faint, cool and without shadows, stands for what the air gives back: what is near and turned away is dark and no hole.
- **A trail** shows only while what it is on moves: `From` and `To` are its two ends, in cm from the socket.
- **Times** in the editor, PC busy: all 20 kinds at once 100 s, one kind 5 to 12 s, nothing changed 3 s.
- **What it cannot do**: an aura is flame over the skin, and which mesh wears it is not known at the import: set `MI_FX_<name>` as the mesh's Overlay
  Material by hand. A trail follows the socket or component it is attached to, not a clip looked back along. Lamps cast no shadows, as Niagara's never do.

## Showing it

`art_show` (`src/show.rs`, `relay-art spec show`) puts a model before the person, in the Viewport tab
of Relay's window: an asset, a figure, several, the scene as the recipe places it, or a `.glb` or `.fbx`.
It takes a title, a note, a clip, a camera, pins on parts, bones or points, a reference picture and the
version to hold it against. The agent gets one short line and no picture.

- It writes `.relay-art/viewport/`: `state.json`, the last eight steps with the newest last, and one
  `.glb` for each model, named by what is in it. Each is put in place whole, and a file no step
  names any more is taken away. The folder keeps itself out of git.
- Shown again with nothing changed, nothing is built, written or drawn: 4 ms with the daemon up.
- What is shown follows the work: after `art_build`, `art_export` or `art_convert` of its file it is
  written again by itself, and what it was becomes the version before.
- Every part keeps its name and the recipe line that made it (`extras.parts`), so that what the
  person picks comes back to the agent as "Linen, line 7, at this point".
- A `.glb` with 4096 px textures is as large here as an export of it: eight sculpted props are 242 MB.

## Cloth

`cloth.*` makes a solid by letting cloth fall: it goes in an asset or on a figure with `add`, and can
be cut, moved and thinned like any other. `relay-art spec cloth` lists every option.

```python
bed = solid.box((1.2, 2, .42), at=(0, 0, .25), bev=.05, seg=4)
a.add(cloth.rect(1.7, 1.5, fabric="wool", rumple=1.2, at=(.05, -.25, .47), on=[bed], floor=0), "Wool")   # a blanket
p = cloth.pillow(.46, .46)
a.add(p, "Linen"); a.add(p.cord("seam", .0035), "Piping")
a.add(cloth.curtain(1.55, 2.44, span=.7), "Curtain")            # hangs from the origin
c = cloth.sheet([(-.2, 0), (.2, 0), (.2, 1), (-.2, 1)], lay=lambda u, v: (u * .6, .02 * math.sin(u * 40), v), pin="top")
a.add(c, "Silk"); a.add(c.cord([(-.1, .1), (0, .5), (-.1, .9)], .002), "Gold")   # cut to an outline; a cord along a line drawn on it
f.add(cloth.wear("trousers", on=f), "Denim")                    # on a Figure, with weights
f.add(cloth.wear("jacket", on=f, fabric="leather"), "Leather")  # over them
f.add(cloth.wear("apron", on=f, fabric="leather"), "Hide")       # a bib on a strap round the neck, tied behind in a bow; of cloth it is gathered
f.add(cloth.wear("shawl", on=f), "Wool")                         # round the shoulders, its ends crossed on the breast
k = cloth.wear("kilt", on=f, torn=.6); f.add(k, "Hide"); f.add(k.belt(), "Strap")   # an ogre's: leather in rags, with a belt
```

- **How it falls.** Points joined by threads (stretch, shear, bending in real units), 1,000 to 4,500
  small steps a second, one pass each (XPBD, "small steps"). It lies on any solid, figure or read
  model, on a floor, and on itself. It slows down in the second half of its `time`, for what is
  wanted is how it lies. The same recipe gives the same bytes on any number of threads.
- **Folds and trim.** `lay=` says where each place of the sheet starts: narrower than it is cut, or in waves, it
  falls into folds there. `c.cord(line, r)` puts a cord along its hem, a seam, or any line drawn on it in the
  metres it was cut in, wherever the cloth fell. On a figure a cord hangs from what its cloth hangs from, and sways with it.
- **Garments** need no pattern. A shell is laid round the body, cut at the neck, waist, cuffs and
  hem, parted at the shoulders and sides into pieces, each piece flattened, and then falls with those
  lengths times `wide` and `long`: that slack is where its folds come from. Its body is one outer
  skin made for it, so a figure of overlapping parts, or a read model, can be dressed.
  Garments go on in order: each lies on those added before it.
- **How it is cut.** `fit="tight" | "slim" | "regular" | "loose" | "baggy"` (the usual one per kind: a shirt is regular, a
  dress slim). Each measures the body it is for, clothes and all: a sleeve is as wide at the cuff as the word says and hangs
  from the arm, a trouser leg from the thigh, a shirt from the chest and not into the waist; the armhole is set in where a
  tailor sets it, and two legs in trousers keep a finger free between them.
- **Folds nobody asked for.** Where an arm or a leg bends, and where cloth is drawn from the armpit and the fork, a garment is
  cut with cloth to spare (`cloth/slack.rs`), a sleeve falls along its arm, and the fall makes the folds: heaped at the ankle
  and the wrist, slanting from armpit and fork, across at elbow and knee. `folds=1` is worn, 0 new, 2 rumpled. Where nothing under it holds the cloth up its folds are laid in (`cloth/slack.rs`, `creases`): under the arms, over the waist,
  from the hips to the hem, at fork, knee and shoe; thick cloth has fewer and wider ones. The narrow ones between them are in the normal map alone.
- **How it is sewn** is worked into the cloth and leather materials by themselves, from the garment's own cut (`tex/sewn.rs`):
  a hem turned in with its row of stitches, seams sunk with a stitched side, edges of pockets, cuffs and collars, two rows of
  orange thread on denim. Wear and dirt go where hands and the ground are: hems, cuffs, pockets.
- **What is sewn on by itself** (`cloth/trim.rs`, `USUAL`). A shirt has a collar, cuffs and a placket; a jacket a band as well; a
  coat rolled lapels and flapped hip pockets; trousers and shorts a waistband, curved front pockets, patch pockets behind, a fly,
  a yoke and belt loops that stand over a belt. `fly=False` leaves one out, `plain=True` all but what is asked for. Trouser legs hang
  from the waist and break on the shoe, so shoes go on first; `cuffs=True` holds them at the ankle.
- **Layers.** A garment lies within those worn over it: before it is thinned and trimmed it is pressed onto what is under it, a few
  millimetres thin, wherever another covers it. Where it comes out from under an edge it falls once more (`cloth/tuck.rs`), so a
  shirt in trousers hangs over the band in folds of its own and a sleeve comes out of a jacket's cuff loose. A shirt goes into trousers by itself.
- **Through itself.** Cloth is held off itself while it falls. What yet went through is taken apart after (`cloth/untangle.rs`):
  edges and faces that cut each other go the way that makes the line between them shorter, until there is none. What hangs from a
  line over plates starts from one nowhere steeper than cloth shears, so no two threads start in one place (`cloth/hang.rs`).
- **On a figure** a garment takes the weights of the skin under it, sleeves from the arm only, and the
  skin it hides is left out (`f.add(..., hide=False)` keeps it). It moves with the body as skin
  does, unless it swings (below). Where a pose would bring what is under it through, its weights are
  put right over a range of poses. With clips, each is then looked at from ten sides in 24 poses
  (`rig/look.rs`): what never shows of the body, a lining or a garment under another is cut away (`rig/hide.rs`,
  with the triangles it cost; a hand that only hangs beside a coat stays whole), and what still comes through gets shapes `fold_NN` that hold the cloth off it.
  The check `poke` says what one then sees of one garment through another: how many cm², how deep, when and near
  which bone. What nobody can see is no finding. The check `torn` says where one sees cloth drawn out to three times its
  length, as a sleeve that parts from its armhole is.
- **Details** are sewn on what has fallen, so to change them lets nothing fall again (`hood="up"` does: it is
  cut and falls with the rest). Buttons, a belt and its buckle are solids of their own, for a material of
  their own, and go where their garment goes, swinging too:

  ```python
  c = cloth.wear("coat", on=f, pockets=["chest", "hip"])         # collar, lapels, cuffs and flaps come with it
  f.add(c, "Wool", swing=True); f.add(c.buttons(5), "Brass"); f.add(c.belt(), "Leather"); f.add(c.buckle(), "Brass")
  f.add(cloth.wear("jacket", on=f, hood="down"), "Fleece")      # or "up"
  j = cloth.wear("jacket", on=f, lapels=True)                    # lapels fold back from an open front
  f.add(j, "Wool"); f.add(j.zip(), "Brass")                      # a zip: open down an open front, done up on a closed one
  ```
- **Straps** (`f.strap(..)`; `cloth/row.rs`, `forge/join.rs`). A flat strip is drawn tight round all that is worn there, the hull of it, and a strap is made
  along its middle in the round: its buckle with a tongue through a hole, the free end through a keeper, eyelets, stitches. A place on a limb goes
  round it, both sides at once when no side is named; a list of places goes from one to the next and is riveted at its ends. It takes the weights of the strip.
- **Pieces drawn by hand.** `pieces={"front": outline, "back": outline, "sleeve": .., "hood": ..}` gives
  pieces their shape: outlines in metres as each lies flat, up the body or down the arm. Each piece the
  garment is cut into takes the shape of its drawing, row by row up it: its width there and its whole
  height, so a hem drawn wider flares and one drawn shorter rides up. What it is sewn to stays sewn to
  its sides. Both of a pair (sleeves, a back of two halves) take the one drawing. Lengths stay within
  three quarters and one and a half times the body's, so a drawing far off the body still makes a
  garment, if not that one.
- **What comes out.** A closed sheet of the fabric's thickness with a turned hem, smooth, its UVs the
  flat cloth in metres, thinned to `tris`. Garments are thinned to 14,000 triangles unless told.
- **Faired.** What is narrower than about four points of the grid is the grid and not a fold: foil-like crumples, teeth along
  the edge of a larger fold. That goes once a sheet has fallen (Taubin's two steps, weighed by the flat cloth, so nothing slides
  along it and what lies flat stays), and its layers are kept on their own sides while it does. Garments are left as sewn.
  `fabric="satin"` is the one for long sleek folds; a stiffer one than its grid can bend (`stiff=`) goes through itself instead.
- **Rounded off.** Cloth falls in triangles about as wide as its narrowest folds. The sheet it leaves is cut in four
  and moved onto the smooth surface it is near (Loop's rule; the border onto the smooth line round it), then thinned to
  as many triangles as it fell with, which go where it bends or tilts, for a shine shows a tilt first; `tris=` keeps more. Folds shade round, but for one so tight that a triangle
  would be lit as if it faced away. Garments keep the shape they were sewn in.
- **Numbers.** Each build line has `cloth`: points, seconds until still, stretch %, how far inside
  something (mm), places where it passes through itself. More than 2 mm inside fails the check;
  still moving, stretched over 6% and crossing itself often are warnings that say what to change. Cloth
  that comes apart is an error that says when and where.
- **Kept.** By the cloth's own options, what it lies on and the files those are read from, in memory and in
  `~/.cache/relay-art/cloth`. Another material, place in the asset, thickness or triangle count does
  not let it fall again. What hangs on a body is kept by what is in its reach as well: no further from its line, or its ring,
  than it is long. Another pair of boots lets no scarf fall again.

### Cloth hung on a body

`cloth.hang(h, along=[places], on=f)` hangs cloth from a line of places on a Figure (`cloth/hang.rs`); `cloth.cape`, `cloth.tabard` and
`cloth.veil` are lines of it ready made. `cloth.scarf(on=f)` is a ring sewn shut, started as a stack of folds just off the skin and let fall. The line is brought out of the last thing there is that way, never into the gap between skin and
armour, and drawn taut. Each thread starts as far out as the outermost thing at its height, never goes back in under what it fell over, and comes
to a ledge at a slant; what is wider than its line starts in folds. So the fall begins clear of a body in plates, belts and collars. A body
is one skin to all cloth that falls on it (`wear::wrapped`): there is no getting between two plates, or between a head and the neck it is set in.

A cloth's own pattern is its layout: both sides and the hem go to the texture as they were cut (`cloth::panels`), so a cape is two pieces of the
picture and not two hundred, the weave runs straight, and `tex.engrave` borders its hem and goes on across a garment's seams. A piece that was laid
flat by force and lies over itself is unrolled anew as any other surface is.

### Cloth sewn in folds

Pleats, gathers, ruffles, tiers and puffed sleeves (`cloth/sew.rs`, `star_sew.rs`; options in `relay-art spec sewing`) are not dropped. A solver
finds how cloth lies; how it was folded and stitched is known, and worked out it is there in a third of a second with no fold through another.

- **A sheet, then folds.** From its line on what is worn a smooth sheet goes down over the hull of everything under it: straight over a hollow,
  out over a ledge, along the floor when it is longer than that (a train). Each row of the cloth is then folded in the plane across it: soft folds by how much
  longer the cloth is than the row, small by a seam and broad below; pressed pleats as strips of one length, each opening as far as the sheet widens.
  Rows keep the order of their layers, so they cannot cross, and tiers are made from the inside out, each lifted by what lies under it.
- **It moves as one.** Every point goes along with the sheet under it, on a grid of 3 cm: all layers over one place have one weight. A pleat
  stays a pleat in stride, and only the grid is worked out for a clip.
- **What is sewn on** (`cloth/row.rs`): `row()` cuts a flat shape out of the cloth itself by where the flat pattern has it, `ribbon()` a strip along an edge.
  They go over folds as the cloth does, for `cloth.wear` as well. In pressed pleats there is one shape on each pleat's own face.
- What would take more than 160,000 points is refused with the width that would do.

### Cloth that swings

```python
f.add(cloth.wear("skirt", on=f), "Wool", swing=True)          # or how freely, 0 to 2; bones=N: at most
f.add(cloth.rect(.8, 1, lay=round_the_shoulders, pin="top", on=[f]), "Cape", bone="body", swing=True)
f.add(solid.tube(ponytail, .03), "Hair", at="head+0,.08,.12", swing=True)      # hair, straps, tails
```

- **Worked out** for every clip of the figure with the cloth solver, on points 3 cm apart, against the
  body as it moves (without its arms). It meets itself too: what is folded over keeps the side it is on, and what still
  goes through is taken apart at each of 120 moments a second (`cloth/untangle.rs`, `Kept`). A garment swings from the hips down, a cape from its pins,
  anything else from its bone out. Air goes by at the clip's own speed. A loop is run round until its end is
  where it began, and what is left over is spread along it.
- **Played by bones.** Bones in chains (`skirt_01_01`, `skirt_01_02`, ..) are put in, placed and weighted so
  that skin on them goes where the cloth went: more of them until it is within 3 mm on average, or there are 32 (64 below). They
  are keyed in each clip as any bone is, so an engine needs nothing else.
- **Down on its knees.** A clip whose hips go down by a quarter of its legs, that sits, or that has a `scene()`, is worked out with
  more care: the cloth lies on the floor and on what stands there, is met between its points too, keeps to the side of a limb it was on, is
  held fast where a knee has it against the floor, and what is brought out of a limb is put there, not thrown. The fit counts
  a point on a limb eight times one in the air, on up to 64 bones. The cloth goes over from the body's bones to its own along a hand's
  length and not at once: the crease of the lap is the body's, and no bone of a skirt turns so sharply. A point that lies far from where the rest
  have it, deep in that crease, counts for little, or it would be drawn out in a spike. A body more than a third larger than a person is made and moved at
  a person's size with its own gravity, or points 3 cm apart and limits in millimetres would be a doll's for it. Other clips
  keep the bytes they had.
- **How clothes lie where the body bends far** is in shapes (`rig/flex.rs`): morph targets `fold_NN`, the clothes settled on the
  body and on each other, all layers together, with the hips set at a few angles (behind, 30, 60, 90 and 120 degrees ahead, both legs in
  each pairing, and out to the side) and the knees at 60, 110 and 140. How much of each a pose has goes by its joints' angles alone, so
  every clip has the same shapes and only those its clips come near to are written; each clip carries the amounts as curves. What
  swings has no place its joints' angles give: it is settled at up to 21 moments of each clip and goes from one to the next. Sleeves
  that do not swing have none. An engine that leaves morph targets out shows what the bones alone do.
  A clip added in the engine has no such curves, and nothing makes them there yet: in Unreal that takes a Pose Driver set up by hand.
- **Numbers.** `swing` in the build line: `bones`, `off_mm` (mean and worst), `on_limbs_mm` (the same where it lies on a limb), `swings_mm`, `loop_mm`, `ms`.
- **For a game that would rather move it itself** the manifest lists `swing` for each figure: the chains, the bone each hangs
  from and its `radius`, and `body`: capsules for the trunk and legs, in metres at rest. Any
  spring-bone or cloth-bone solver takes these; the clips' own keys on those bones are then not played.
- **Kept.** Each clip of each thing that swings is kept, in the daemon and, if it took long, on disk (`swings/`), by its own cloth, what is under it, the poses and
  the wind: an edit elsewhere, or of another clip, does not work it out again, nor does the next call with `--local`. The bones fitted to it are kept with it. Parts put on the body out of its reach are no part of what is under it.
- **Layers.** What swings lies on what swung before it as that swung, its outer side 1 cm out past
  its thickness: a coat over a skirt that both swing. Put the inner one on first.
- Clips added in the engine do not have it. A clip that puts a leg out at the side of a tight skirt
  can still bring it through: `poke` says so.

## Reviewing

An agent that judges its own work by eye calls it good too early. `relay-art spec review` lists the
calls; the loop is a brief, the build, the match, the review, the export. How they work:

- **The cut.** `cut.rs` takes the reference's alpha when it has one. Otherwise it learns the ground's
  colours from the borders and the subject's from the middle, smooths the answer along edges, and
  keeps what cannot be walked to from the border without crossing one. What is shut in but has the ground's colour right by it is seen through: the
  inside of a halo, the crook of an arm. `box`, `polygon` or `mask` say it outright.
- **The camera.** `aim.rs` draws the model's silhouette small, all round, and refines the best few over
  turn, tilt, roll, lens and place, with what is inside the outline deciding between two that fit alike.
  Arms count little until the outline agrees, since a painting seldom holds them as the model does.
  The same build, reference and question get the same camera again, so scores can be compared.
- **The differences.** `compare.rs` walks outward from my outline to theirs and gives each step to the
  part and body region drawn there, in cm at that depth. What only one of the two has is said as a
  thing, not as ten edges. Colours are compared in Oklab by region as shares of named colours, detail
  as energy in three bands, light as the lightness and its spread.
- **Traced lines.** `art_trace` (`trace.rs`) copies a design off the reference where `art_match` says how far off it is. Joints seen in the
  picture (`{"head": [x, y], "hand_r": ..}`, four or more) give the camera: Levenberg-Marquardt over place, way and lens, from nine
  turns round the body, the best of them kept. Each line drawn on the picture then goes through that camera to what it
  meets, on the body as it is posed, and comes back as places (`"spine_04:.57@50"`), so `f.line`, `f.cord`, `f.panel`, `pulls=` and `at=` draw it
  on the body at rest and it bends with it. `on=["Helm"]` looks only at that; `from="upperarm_l"` answers in metres from that joint too, to cut
  a solid to an outline. Trace on the body and its suit, before what hangs over them.
- **Photographs.** `c/photo` answers `art_match` for what has no bones to pose: it finds each photograph's camera from the outline (or from
  point pairs), keeps it by name in `.relay-art/cameras.json`, and says the worst places of the outline with the move in metres that mends each.
  From behind most things have the outline they have from the front, so every camera is judged by the lines within too (`c/photo/within.h`), and each good one is tried
  against its mirrored twin. Where two sides fit alike, or none does, the answer says so under `undecided` and nothing else of that photograph, with the text to send back (a turn, points, a polygon) in that picture's numbers.
  A place is told only where the photograph itself shows it (`c/beside/sure.c`): an edge, the ground's own colours, and no camera nearly as good that explains it.
  `art_view(from="photo:<name>")` and `art_render(camera="photo:<name>")` stand there again.
- **Looks.** `c/sight` answers `art_view` for any file: lit, clay, each picture on the model and flat with the layout over it, stretch, texel
  density, faces turned wrong, close to a place or a part, by grazing light, or as large as a game shows it from so many metres.
- **The review.** `model.rs` draws the model from 14 sides with an id per triangle, and asks what a player
  can see: a back face, two parts in one place, a triangle whose shading does not fit it. A plate that has
  the robe above it in one place and beneath it in another is `buried`. Parts are measured against each
  other over every clip, by winding number (`relay-mesh`'s `Winding`), not by the nearest triangle's
  normal. Findings come one row per check, worst first, at most ten.
- **The brief.** `art.brief.json` at the worktree's root, kept in git. A must-have is met only with a proof that
  is in the build and can be seen, or by a region of the match that scores enough; `drop` wants a reason and
  stays listed. An unmet brief is the check `brief`, so `art_export` refuses and `accept` works as for any other.
- **Snapshots.** `.relay-art/snap/` keeps the last eight as numbers and small pictures, not meshes.
  `against="HEAD"` builds the recipe as git has it; a file it loads is read as it is now.

Files under `.relay-art/`: `match/<asset>.png`, `review/<recipe>.png`, `snap/`.

What to know:

- Sizes from a match are good to a cm or two on a person, and only where the outline shows them. A pose
  that differs is said in `unsure`: a clip and time nearer to it, or landmarks, do more than any threshold.
- **Concept art** has a scene behind its subject, often as light as it is. `landmarks` then do three things: the subject is
  grown from the body's lines between them (`cut.rs`, `by_bones`: colours on the lines against colours near them, trusted only as
  far as they tell the two apart, and the cheapest outline along the picture's edges), the camera is laid on them at once, and hands and
  feet count little unless `clip` names the pose. A box alone is a fair guess and says so.
- Painted light is not the tool's: `light` and `colour` of the same model on a painted ground score about 78 to 93.
- `platform` limits are one thing's fair share on that machine, not a rule of any store.
- Not done: how plainly a tile repeats (the recipe does not know which tile the engine puts on a wall),
  mirrored text whose material is not named for it (text, label, logo), faces and hands judged by likeness.

## What a camera sees broken

`rig/broken.rs` looks at a body standing and in every clip, sixteen poses evenly apart and the four where most joints are bent
furthest, from ten sides, a face's number a 4 mm pixel. Counted is what those pictures show, in square centimetres on a person:

- **torn**: faces drawn out over four times their length that stand up from their neighbours or go to bones of both sides (a hand's
  shards, a web between two legs; what is drawn out and lies smooth is let be), six or more blades side by side of faces that were
  level (a crease the other way, skin on skin at an elbow, is as it should be; a tuft of fur is as long as all of it, not as one
  of its faces), and the wrong side of
  a closed piece, which is a hole. A cape or a lock of hair shows its back at rest and is let be. Seams that only lay edge on edge and
  parted, and weights on the other limb, are measured and need no picture. A garment drawn out over three times its length
  (`rig/tear.rs`) is told of under the same word, once: the worse of the two stands.
- **shows**: a face that a garment or plate lies over at rest, well in from its edge, seen in the middle of that garment and as near as
  it: what lies deeper is seen past an edge, as through a slit. The lames of one plate count as one. A plate that slides out over
  another with its own edge in sight is no hole in it. A `poke` of the same two is then left out.
- **crossed**: a swinging cloth's own inside, seen because its fold went through the next one: a warning, as it is seen for a moment, unless it is
  large.
- **loose**: a piece in sight with nothing within a centimetre, or what is named a strap or belt and ends in the air: an error with
  both ends, a warning with one.

From 5 cm2 on it is an error, which a person sees at two metres; from 3 a warning. What is seen only from above counts 0.4, only from below
0.08: nobody who stands looks up a skirt. Each says where (the place in that pose, so a camera set on it finds it), at what second, from which side, why, and what to change. A figure of 150,000 triangles takes about 0.1 s and 0.5 s a clip,
kept with what else is measured of it. Not seen: two sheets that cross without either showing, and what is wrong at rest and stays the same size.

## Godot

`art_export(..., engine="godot")` (`--godot` on the command line) into a folder of a Godot project, then the project's next
import (the editor on focus, or `godot --headless --import`): each model instances whole, with nothing to set by hand. Into any
other folder, copy all of it, the `.import` files too. Beside each `SM_X.glb` lie its materials as `.tres`, its pictures, and
`SM_X.glb.import`, which names `relay_art_import.gd`: a script Godot runs after it has read the model, for what its importer
does not read (`src/godot.rs` says why this way and not an addon or a wrapped scene). It reads what to do from the `.glb` itself.

| In the recipe | In the scene |
| --- | --- |
| any material, painted or not | its `.tres`, on the model, its `_LOD1` and its broken pieces alike; a slot that is only a name looks as it does in `art_render` |
| `tex.tile("T_Brick", metres=2)` | `Brick.tres`, tiled by its metres: on every slot named Brick, and for walls of your own |
| collision | a StaticBody3D with convex shapes |
| `loop=True`, `locomotion()` | clips that loop; `root=True` sets `root_motion_track` |
| footsteps, `hit`, cues | `$SK_X/Events.happened.connect(func(event, bone, seconds): ...)`, and markers in the clip (`footstep_foot_l`, `hit`, `hit_2`; a long one ends at `hit_end`) |
| `f.socket("grip_r", ..)` | a BoneAttachment3D `Skeleton3D/grip_r` |
| `locomotion()` | an AnimationTree `Locomotion`, off. `active = true`, then `parameters/blend_position` is metres a second `Vector2(right, ahead)`; one number, ahead, when the set has no other way |
| a body of flesh | `Skeleton3D/Ragdoll`, off. `active = true` and `physical_bones_start_simulation()` let it fall; `active` alone moves its bodies with the clips, for rays to hit |
| `swing=True` | `Skeleton3D/Swing`, spring bones with the limbs as collision, off: the clips hold the swing already |

- A model faces +Z, so its right is -X: ahead and right of a body's velocity `v` are `v.z` and `-v.x` in the model's space.
- `Locomotion` goes at the pace asked where a clip is (0.7 of a slow walk goes 0.72), and up to a tenth slower halfway between a walk and a run
  (2.5 goes 2.28): move the body by `get_root_motion_position()` and no foot slides.
- **What you change stays.** The manifest holds the mark of each `.tres` and script as written (`beside`); one that differs is left as it
  is and named in the answer's `kept`: delete it to have the recipe's again. An `.import` is written once and then yours; one that names a
  script of your own keeps it, and the answer says how to run ours from it. A material picked in the Advanced Import Settings stays on. The
  models, their pictures and the nodes the script makes are the recipe's: change those in an inherited scene. An export to another folder
  that is copied over the project knows nothing of this and does replace them.
- Two recipes in one folder may both have a `Flame`: the same look is one file, another look is `Flame_<Model>.tres`.
- Ragdoll bodies are on collision layer 32 alone and meet layer 1. They do not meet each other: neighbours overlap at a joint and would push
  each other apart, so an arm can lie in the chest. Its limits hold in both engines (GodotPhysics and Jolt; Godot counts a joint's angle the
  other way round, which the script turns), but GodotPhysics stops the second axis at 90 degrees.
- `Swing` keeps cloth out of the limbs: in a run a skirt's joints were 2 mm or more inside a thigh in 7 of 2,640 readings, and in 145 with its
  collisions off. It swings by Godot's own settings of stiffness and drag, not by the recipe's, so it does not move as the clips do.
- Pictures are packed as BC7 on import. That takes Godot 15 s for three of 2K (3 s as it packs by default, with colours 15 dB worse; busy machine), once;
  `out="dds"` takes none. Set `compress/high_quality=false` in an `.import` that should be quick.
- Weak: glass sees no other see-through thing behind it, and takes no colour from depth but from how thick the part is said to be. Light under
  a surface and through it is drawn by Forward+ alone and spreads over a share of the picture, not over metres: it is set for a head or a
  candle seen from under a metre. The cloth shader has its nap from lamps and the sun, not from the sky's light. None of the looks was
  seen: Godot was only run with no window, where every material, shader and property was read back and nothing was drawn.
- Wear and dirt stay in the vertex colours for a shader. Godot makes its own LODs; the `_LOD1` files are for one who wants them.
- An older export in a project is taken over; the pictures Godot took out of its models (`SM_X_T_X_BC.png`) are used no more and can go.

Proof: `RELAY_GODOT=/path/to/godot cargo test --test godot -- --ignored` exports, imports and reads every scene back.

## Differences from Blender's builds

- A sheet's rims (top and bottom) are rounded; the corners of its outline stay sharp. Blender's
  bevel also rounds outline corners sharper than 57°, so a `rect()` sheet has a few fewer triangles.
- An odd `seg` on a box bevel is rounded up to even (the cube edge lands on a vertex); with an even
  `seg` the triangle count is Blender's, 12 (seg + 1)^2.
- Random values per part (the B channel, UV offsets) come from the asset's name and the part's
  index, not from Python's random sequence, so a part keeps them when others change. Means match
  in distribution, not value by value.
- A thin asset whose thinned hull would be flat keeps a usable hull (Blender makes a flat one).
- A Blender object comes in as a file: export it once and use `solid.file()`.
- Parity against Blender (triangles within 2%, bbox within 0.5 mm, colour means within 0.02) is
  brief AA and needs Blender: run it on a machine that has it.

## Measuring

`scripts/perf/art-bench.fish` measures the program itself: a recipe made cold, again from the disk, a warm call to the daemon and a
small picture, one JSON line each in `docs/perf/art-runs/`. Until the switch to C it built in release and wrote one JSON line per step to
`docs/perf/art-runs/<date>-<host>.jsonl`: the kernel at 1M triangles, every Home asset step by
step (assemble, weld, normals, AO, collision, glTF), the cache (cold, warm, one edit), and warm
calls through the daemon's socket (median and p95 of 50). First readings: `docs/perf/ART-2026-12-20.md`; what each edit of a dressed character costs: `docs/perf/ART-EDITS-2026-12-23.md`; the dev upgrade and the new parts (`art-features`): `docs/perf/ART-2026-12-21.md`.

Leads for tuning, largest first (after the fourth round, `docs/perf/ART-2026-12-21.md`):

1. **Texture bakes cold** (12.9 s for `textures.star`): a third is single rays, the probes' shade and
   thickness rays; fewer of them changes the pictures.
2. **Cloth cold** (2.7 to 4 s): the solver's fall and keeping apart are half of it.
3. **AO in dense assets.** The Radiator's AO is 65 of its 73 ms here: its vertices have more than
   128 triangles within reach, so they fire one ray at a time. One walk shared by all 14 rays and a
   tighter gather were tried and gave nothing; spatial splits are what is left.
4. **Starlark evaluation** is paid only when a recipe's text changes (3 ms for Home): an edit
   could evaluate only the assets it touches.
