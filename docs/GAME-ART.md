# Game art without starting Blender

## Where this stands (2026-12-21)

**Built: relay-art** (`crates/relay-art`, `docs/ART.md`). The plan below was written before it, on
2026-12-19, and is kept as the record of why; where the two differ, relay-art and ART.md are what is
true. It went further than this plan: game art is written as Starlark recipes and built natively by
one resident daemon per user, with no Blender call.

- **Faces.** `relay art-mcp` (the Art plugin's `art_*` tools) and `relay art <call>`; both run the
  `relay-art` program, installed with `cargo install --locked --path crates/relay-art` (it is a
  Cargo workspace of its own). A daemon of an older build stops by itself once a new one is installed.
- **What it makes.** Props and rooms (shapes, cuts, bevels, hulls, LODs, breaking), characters
  (`human()`, bones, weights, clips that walk, turn, reach and retarget, motion capture put right),
  cloth that falls and is worn, painted textures and their maps, and path-traced pictures. `.glb`
  for Unreal (UCX_ collision) and Godot.
- **Checks before pictures.** `art_build`, `art_check`, `art_query` and `art_rig` answer in numbers;
  `art_view`, `art_film` and `art_render` are for what numbers can't say.
- **Engine first: Unreal 5.** Read back in Godot 4.7; **not yet imported into Unreal**. Until it is
  (vertex colours, both UV sets, UCX_ hulls, facing, skins on the mannequin's names, clips with and
  without root motion), keep Blender's export path for anything the game ships.
- **Blender parity.** game-test's Home kit is ported in part (`crates/relay-art/recipes/home.star`,
  21 of its assets); a comparison with Blender's build of the same assets has not been made.

**What stays Blender's now:** editing an existing `.blend`, sculpting, and anything relay-art does
not make yet (ART.md lists what each part does not do). `relay blender-mcp` stays for those.

## The plan as written on 2026-12-19

Agents make and check a game's 3D art through Blender today (`relay blender-mcp`, D161):
every tool call starts Blender in the background, does one thing and ends. This moves the work
agents do most onto `relay-solid`, which already reads, draws and writes `.glb` files, so that a
call costs milliseconds and a few MB, and many chats can work on art at once. Blender stays for
what only it does well (below).

### Why: what a call costs

Measured on the owner's PC (16 cores, 31 GB) on 2026-12-19, Blender 5.2.1, `relay-solid` built
for release; times and peak memory from `hyperfine`:

| What | Time | Peak memory |
|---|---|---|
| Blender started and ended, nothing done (`blender -b --factory-startup`) | 264 ms | 302 MiB |
| Blender opening Game2's art library (`art/hub/hub_library.blend`, 21 MB) | 425 ms | 499 MiB |
| `relay-solid` reading Game2's `blacksmith.glb` (8,448 triangles, 3 clips) and drawing it | 13.7 ms | 16.7 MiB |
| `relay-solid` reading `schoolhouse.glb` (117,434 triangles) and drawing it | 39 ms | 42 MiB |

The Blender rows are before any work: a check or a render adds to them. A chat's own Claude Code
holds 140 to 245 MB; each Blender call adds 300 to 500 MB more while it runs, which is what limits
how many chats can work on art side by side. Reading and drawing a model is already 20 to 30 times
quicker in `relay-solid`, in a tenth of the memory.

### What Blender is used for

`relay blender-mcp`'s tools, each one Blender process on a file in the agent's checkout:

| Tool | Does |
|---|---|
| `blender_info` | what a file holds: objects, parents, sizes in cm, actions |
| `blender_mesh_check`, `blender_rig_check` | applied transforms, one root bone, deform bones, symmetry and naming, facing, unweighted vertices, too many influences, missing UVs, non-manifold or inside-out geometry, height |
| `blender_anim_inspect` | where bones and held items are at sampled frames, contacts, feet below the ground (rules shared with `ue_anim_inspect` in `anim_rules.py`) |
| `blender_render` | pictures from named views at frames of an action (Workbench, Eevee, Cycles) |
| `blender_export`, `blender_to_unreal` | the file as a game takes it, and handed to the Unreal editor |
| `blender_python` | any script: where modelling and keyframing happen |

Game2 (Godot) shows what the scripts do: its `tools/` (806 lines) add cubes, spheres and cones,
bevel edges, weight normals, join and apply transforms, skin a mesh to an armature, insert keys,
use image textures, export glTF, and open and save the `.blend` library its hub came from. Its
`assets/` are 30 `.glb` files: 24 props of up to 140,000 triangles, most of the hub's with image
textures, and 6 characters with one skin and 3 to 9 clips each.

### What Relay already has

- `relay-solid` reads a `.glb` (meshes, textures and their UVs, bones, skinned surfaces, up to 64
  clips), poses it at any time of a clip, draws it on the processor in bands across threads,
  picks the part under a point, joins clips exported apart into one file, and writes a design's
  model as a `.glb` (flat colours, real units).
- A design's model (`relay_bus::design::model::Model`) is Relay's own way to write a 3D object:
  box, cylinder, cone, sphere, ring, lathe, extrude, pipe and groups, with rounded edges, mirrors
  and repeats round an axis. Agents write it through `design.draw`; the Design tab shows it.

### The choices this rests on

- **The `.glb` is what agents work on**, with a Relay model where a thing is made in Relay. Relay
  does not read `.blend` files: the format is Blender's memory written out, and changes with its
  versions. A `.blend` that exists (Game2's library) is exported once, or stays Blender's.
- **No engine is assumed.** Godot and Unreal both take `.glb`; `blender_to_unreal`'s hand-over
  to the editor stays as it is and is given the file Relay wrote.
- **The work is a library, its edges are tools.** `relay-solid` does no IO of its own past
  reading bytes; a new MCP server, `relay art-mcp` (an `art` plugin beside `blender`), reads and
  writes the files in the agent's checkout, as `blender-mcp` does. Nothing runs in the engine's
  handlers, so nothing holds the store's lock.
- **What Bob does well is borrowed, not Bob** (`github.com/Bndrwe/bob`, read as a reference):
  meshes as flat arrays sized up front, edges matched by sorting packed `u64` keys rather than in
  hash maps, a uniform grid for which faces can overlap, a flat bounding-volume tree for rays.

### Steps

Each step replaces Blender calls agents make, and lands with a before and an after on the same
files, written to `docs/perf/` in the existing form. The test set is Game2's 30 `.glb` files,
read where they are; a few small ones are copied into `crates/relay-solid/tests` for `cargo test`.

#### 1. Look at a file: `art_info` and `art_check`

What a `.glb` holds (nodes, meshes, triangles, materials, textures, skins, bones, clips with
their lengths, size in cm, which way it faces) and the checks `blender_mesh_check` and
`blender_rig_check` make that a `.glb` can show: edges shared by more than two faces or by one,
faces turned inside out, missing UVs, scale left in a node, more than four influences, vertices
no bone moves, weights on bones that deform nothing, more than one root, left and right that do
not match. Edges are matched by sorted keys (Bob's way), which is what makes a 140,000-triangle
tree quick.

Done when, on the 30 files, `art_check` finds what `blender_rig_check` and `blender_mesh_check`
find on the same files imported into Blender (each difference explained or fixed), in under 50 ms and 50 MiB a file.

#### 2. Pictures: `art_render`

Named views (front, back, left, right, top, three-quarter, relative to the way the model faces),
at chosen times of a clip, and a strip of frames across a clip, since a move cannot be judged
from one still (the Unreal animation skill: never call a move good from stills). `relay-solid` draws all of
this already; the step is the views, the strip and the tool. Workbench pictures are what agents
ask for; Eevee and Cycles stay Blender's.

Done when an agent can check a model and a clip from pictures alone, with each picture under
100 ms at 800×600.

#### 3. Moves: `art_anim_inspect`

`blender_anim_inspect` on a `.glb`: bones and held items at sampled frames in the character's own
frame, contacts in a frame window, feet below the ground. The rules stay in `anim_rules.py`, one
source for both engines: `relay-solid` samples the positions and plain `python3` runs the rules
on them, with no Blender.

Done when its findings on Game2's six characters match `blender_anim_inspect`'s.

#### 4. Files a game takes: `art_export`

A Relay model written as a `.glb` a game can use as it is:
- materials with roughness and metal, not only a colour, and image textures;
- UVs made by each shape (a box's faces, a cylinder round and flat, a lathe along its outline),
  so a texture lands without unwrapping;
- normals smooth or flat by angle, weighted by face size as Game2's scripts ask of Blender;
- a pivot where it is asked for, names kept, centimetres or metres;
- simpler copies for distance (LODs) by collapsing edges, and collision shapes named as each
  engine reads them (Godot's `-col`, Unreal's `UCX_`).

Done when Godot imports and lights a Relay model as it does Blender's export of the same thing,
compared in pictures from the game, and the file passes step 1's check.

#### 5. Modelling: what Game2's scripts do, in a Relay model

The parts a model has now, with what the scripts need beside them:
- **cuts and unions** (a window through a wall, a door, a shelf joined to a desk), the hard part:
  exact enough that what is left is closed and has no slivers, with Bob's grid to find the faces
  that meet;
- **bevels** on any edge a part names, beyond today's rounded boxes and cylinders;
- **rows** of a part along a line, beside today's mirrors and repeats round an axis;
- parts **joined** into one mesh for export, as `bpy.ops.object.join` does.

Agents then write a model (through `design.draw`, or a file in the checkout that `art_export`
reads) where they now write a `bpy` script, and see it in the Design tab as they write it.

Done when Game2's `schoolhouse_model.py` and `village_details.py` are made again as Relay models
whose pictures match Blender's exports, and a change to one is drawn again in under 100 ms.

#### 6. Things that move: keys in a model

Doors, levers, a bell's swing, a well's bucket, a lantern: keys on a part's place, turn and size
over time, written in the model and exported as the file's clips (glTF animates a node's place,
turn and scale without bones). `relay-solid` plays clips already. People are not keyed this way:
the Unreal animation skill found arms moved by typed keys rejected every time, and their moves
come from a text-to-motion model, ready clips and IK (`plugins/unreal-engine/skills/unreal-animation`).

Done when Game2's moving props can be keyed in a model and play the same in the Design tab and
in Godot.

### What stays Blender's

- Rigging and skinning a new character: where the bones go and how much each moves each vertex.
  Blender's tools or a bought rig, then `art_check` on the result.
- Editing a `.blend` that exists, such as Game2's hub library, until what is in it is exported.
- Eevee and Cycles pictures, sculpting, and anything a step above does not name.

`blender-mcp` stays as it is for these, and its skills point agents to the `art_*` tools for a
`.glb`.

### Not chosen

- **One Blender kept running between calls.** It would save the 264 to 425 ms of each start, but
  keep 300 to 500 MiB held for good, the cost this plan is meant to take away.
- **Reading `.blend` files in Relay.** See the choices above.
- **Running Bob.** It is a reference: its CSG answers a different question (a part from a
  script, in its own language), and Relay's models are already what agents write.

### Order and size

Steps 1 to 3 mostly reuse what `relay-solid` reads and draws, and replace the calls agents make
most: the first wins. Step 4 is new writing, of moderate size. Step 5 is the largest and the one
with risk (cuts that stay closed). Step 6 is small once step 4 writes clips. Each step is useful
alone, and none needs the next.
