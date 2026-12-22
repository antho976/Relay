# 3D models

A `<model>` is a frame that shows a 3D object. The person turns it by dragging, flips it between
3D and a flat sheet (front, side and top, with its sizes), and clicks a part to say what to change
in it. You see it in the picture that comes back, as they do.

```text
<model id=stool name="Stool" w=400 h=400 turn=35>
  <cylinder id=seat size="36 4" at="0 45 0" round=1.5 color=#8B5A2B/>
  <pipe id=leg tube=3 points="11 45 11, 15 0 15" mirror=xz color=#5C3A1E/>
</model>
```

**Axes.** `x` goes right, `y` up, `z` towards the person. Pick one unit (a chair in centimetres, a
building in metres) and keep to it: the flat sheet writes the sizes in it.
**A part stands on its `at`**, the middle of its underside: a lamp on a table 74 high is at
`y` 74, not at 74 plus half its height.

| Tag | Is | Says |
| --- | --- | --- |
| `<box>` | a block | `size="w h d"`, `round` for soft edges |
| `<cylinder>` | a column, a disc, a leg | `size="w h"`, `round`, `top` (how wide its top is, as a share of its foot) |
| `<cone>`, `<sphere>` | | `size="w h d"`, or one number for all three |
| `<ring>` | a ring lying flat | `size="w h"`: as thick as it is high |
| `<lathe>` | an outline turned round the upright axis: a vase, a cup, a bottle, a lampshade | `points="radius y, radius y, …"` from the foot up, `smooth` |
| `<extrude>` | an outline cut from a sheet: a star, a bracket, a gable | `points="x y, …"`, `depth`, `smooth` |
| `<pipe>` | a bar along a path: a leg, a handle, a cable | `points="x y z, …"`, `tube` (how thick), `smooth` |
| `<group>` | parts moved, turned and repeated as one | the parts inside it |

Every part also takes `id`, `at="x y z"`, `color`, `turn="x y z"` (degrees, round its own middle;
a group's round its 0, 0, 0), `mirror=x`, `z` or `xz` (drawn again across the axis: four legs are
one with `xz`) and `around=6` (that many, evenly round the upright axis: spokes, petals, columns).

The `<model>` itself takes a frame's fields, and `view` (`3d`, `2d`, `front`, `side`, `top`),
`turn` and `tilt` for where it is first seen from.

**Give every part an id a person would use** (`seat`, `drawer`, `lamp`). With ids, a later call
says only what changes, and a part is taken out by its id:

```text
<model id=stool><cylinder id=seat color=#2E5E4E/><del id=leg/></model>
```

**A file** made elsewhere: `design.asset.add {design_id, path}` takes a `.glb` or `.stl` and
answers its `src`, its `size` in the file's units and its parts' names; `<model id=crate
src=<that src> w=400 h=400/>` shows it. Parts written inside stand beside it, in the same units: a
figure 1.8 high gives a building its scale. A `.gltf` of several files is exported as one `.glb`
first.

**Movement** comes in a `.glb`: its clips (a walk, a lid that opens) are told by `design.asset.add`
as `clips`, each with its length. The person plays them on the canvas, under the model.
`<model id=crab src=… clip=A_Crab_Walk w=400 h=400/>` is the one it is first seen in, still at its
beginning. To look at a moment of it, `design.render {at_ms: 400}`, or `frames: 8` for a contact
sheet of the whole clip. Bones and whole parts move; a face that moves by blend shapes stays still.
A model written as parts has no movement of its own.

**In an Unreal project** a drawn model becomes an asset of the game with `ue_model {design: "relay:design/12/stool",
into: "/Game/Props"}` (the Unreal plugin), in centimetres, and the game's own meshes are shown here with
`ue_model {asset}`, on the design "Game models".

**Making it look right**

- Build big to small: the mass, then what it stands on, then what a hand touches (knobs, handles,
  seams). Ten to forty parts read as the real thing; three read as a diagram.
- Real sizes: a seat is 45 cm high, a table 74, a door 203 by 82. Wrong proportions are what looks
  wrong first.
- A little `round` on every box and cylinder: nothing made has a perfect edge.
- Two or three materials, told apart by colour; one of them an accent.
- Parts touch or overlap a little: a leg that ends 1 short of the seat shows as a gap.

Limits: 500 parts written, 4,000 drawn once repeated, 512 points an outline, 20 MiB a file. The
phone app and Relay's older window show the frame without the object.
