# Art that looks real

Tags as in `SKILL.md`.

## Why scripted models look fake

We looked at full-size pictures of a finished area in our test project and listed what gave it away. [tested]

| What we saw | Why it happens | How to avoid it |
|---|---|---|
| Vehicles like bars of soap | A script makes the outline and stops | Panel gaps of 4 to 6 mm, rubber round the glass, lamps with depth, a darker underside. Or a scan, or a cover over it |
| The same blotches on every front | One noise, one scale, one strength | Noise only breaks up a mask that has a cause |
| Plaster holes like biscuits from one cutter | One function with a new seed | Shapes that follow the cause, cut by corners, joints and pipes |
| Star-shaped holes in the windows | Drawn by formula | Cracks run from the hit to the frame, pieces stay in the putty, the rest lies on the floor |
| Flat, clean, white paper everywhere | Random scatter | Few, bent, wet, gathered in a corner |
| A wall texture stretched in a niche | Box mapping on a thin side | Check the texel density per triangle |
| Wood grain as wide as a finger | Wrong scale | Measure one real object per material |
| Perfect ceiling tiles | Nobody lives there | One moved, two stained, one gone |
| Razor-sharp road markings | A decal with a hard mask | Wear it where the wheels run |
| A lamp seen as a white ball | The glow is hundreds of times brighter than the room | Model the cover. The eye should see a lamp, not a light |

What worked: bottles and boxes with their own labels, shelves with gaps, cobbles with real height, and one lamp that fails.

**The test that finds most of it**: cut the picture into nine parts and look at each at full size. Ask "what is this made of, how was it put together, what happened to it?" If you can't answer, it looks fake to the player too.

## Scale

Put a figure of 180 cm into every preview picture. Common sizes to check against: door leaf 200 to 210 cm, door handle about 100 cm, light switch 105 to 120, worktop 90, table 74, chair seat 45, window sill 85 to 95, step 17 to 18 cm. These vary by country.

A game door is wider than a real one. Keep the handle, the frame and the hinges at real size, and the eye accepts the rest. [judgement]

## Edges

A real edge is never sharp, and the small highlight on it is most of what says "solid". In our test project bevels of 3 to 8 mm worked on wood, plaster and stone. [tested]

| Edge | Bevel [judgement] |
|---|---|
| Sheet metal | 1 to 2 mm |
| Furniture, door frame | 2 to 4 mm |
| Concrete, kerb | 8 to 20 mm, chipped |
| Worn stone step | 10 to 30 mm, in the middle only |

Two ways:
- **Geometry**, when Nanite carries it. One segment for small bevels, weighted normals on. This is our standard.
- **A trim sheet** with the bevel in the normal map, as Insomniac did in Sunset Overdrive: strips with 45° edges in a fixed order, so any material fits any model. [practice] Worth it with several artists and hundreds of models. For one small place, geometry is simpler.

```python
import bpy, math
def finish(ob, width=0.004, angle=35):
    """Bevel and clean normals. Metres. Triangles at export, because faces with many corners arrived empty in the engine."""
    b = ob.modifiers.new("bevel", "BEVEL"); b.width = width; b.segments = 2
    b.limit_method = "ANGLE"; b.angle_limit = math.radians(angle); b.harden_normals = True
    ob.modifiers.new("weighted", "WEIGHTED_NORMAL").keep_sharp = True
    ob.modifiers.new("tris", "TRIANGULATE").keep_custom_normals = True
```
Count the triangles after the import. Zero, or far fewer than in Blender, means it failed without an error. [tested]

## Texel density

No single standard exists. Guides give about 512 px/m for third person and 1024 for first person, and modern games go to 1024 to 2048. [practice] Use 1024 px/m for what the camera can touch and 512 for the rest. [judgement]

- A 2048 texture at 1024 px/m covers 2 m. A wall of 8 m repeats it four times, so break it up.
- A whole building front in one texture never holds. Tile the surface, and put the individual parts on top with paint, decals and geometry.
- Even is more important than high. One blurred box beside a sharp one is what people see.
- Add a detail normal map, about 4 times finer, for what is closer than 1 m.

The script that measures it is in `build-and-check.md`.

## Pieces that fit together

- One grid: 100 cm, 50 for fine interiors. Walls of 100, 200 and 400, storeys of 300 to 400.
- Pivot at a lower corner, on the grid. Props: middle of the underside. Never the centre of the mesh.
- Openings on the grid too, and one wall thickness per kit.
- Few materials, many instances. Vary colour by vertex paint or custom primitive data, not by new materials.
- Names: `SM_<Kit>_<Piece>_<Size>`.
- In grey, give colours a meaning and keep it: grey walk, orange climb, red harm, green goal.

## Wear with a cause

Work in this order. Each layer is a mask, and each mask has a source.

| Layer | Where | How to get the mask |
|---|---|---|
| Fading | The side to the sun, not behind things | Direction, minus shade |
| Water | Below sills, pipes, broken gutters, at the foot of walls | Trace down from each ledge, fade over 0.5 to 2 m |
| Rust | Where water meets a screw or a joint, running down | Same trace, from the metal parts |
| Hands | Around handles, switches, at corners, 90 to 130 cm high | Distance to a marked point |
| Feet | Middle of steps, along the shortest way, at the door | Distance to the walking route |
| Knocks | Outside corners, 10 to 60 cm and 80 to 100 cm (trolleys, chairs) | Convex edges × height band |
| Dust | Upward faces nobody touches | Normal up × far from the route |
| Dirt in corners | Where floor meets wall | Concave edges, ambient occlusion |

Then multiply by noise of **two** sizes to break the edge of the mask. Noise is never the source.

Amounts: leave about two thirds of a surface quiet. [judgement] Wear everywhere is as false as none.

**Vertex paint** carries these masks cheaply: red for wear, green for dirt, blue for wet, alpha for a tint. It needs points. We cut walls every 17 to 30 cm. [tested] That is too coarse for a drip of 3 cm, so do drips with decals. In the material, blend by height (`HeightLerp`), so that dirt fills joints first.

**Decals** for what happens once: a leak, a hit, a poster, a tyre mark. Keep them small, and don't stack more than two or three. A mesh decal, a thin strip on an edge, gives broken corners without a new model.

## Breaking repetition

- At least three versions of any piece that shows more than four times in one view, and turn or mirror them where that is possible.
- Large variation in the material: a very soft noise in world space, 3 to 8 m wide, ±5 % brightness. [judgement]
- Cover joints between modules with something real: a pipe, a column, a pillar.
- Break the grid once per view: one leaning thing, one open door, one gap.
- Change rhythm: 3 windows, 1 blocked, 2 windows.
- Scale things only a little, about ±5 %. A bottle at 130 % looks like a toy. [judgement]

## Telling what happened

The classic talk on this says: arrange the space so the player can put the pieces together, build a chain of events that he can read, and leave room to imagine. [practice, Worch and Smith, GDC 2010]

Write one sentence per room before dressing it: *who, what they wanted, what stopped them.* Then place:
1. The **result** (the biggest thing: a barricade, pushed over from outside).
2. Two or three **traces** that point to the cause.
3. One thing that is **personal** and doesn't fit.
4. Ordinary things that were there before. Without them nothing is out of place.

Don't hint at something the player can't do. A motorbike with a key in it is a promise.

## Dense models and displacement

Nanite is on for everything solid. Translucent materials are off by default (`r.Nanite.AllowTranslucency` 0), skinned meshes are allowed (`r.Nanite.AllowSkinnedMeshes` 1). [source, `NaniteResources.cpp`] It costs more with masked materials and with world position offset. Say which meshes are the exception.

- **Model relief** that changes an outline or that the hand would feel: bricks at a broken corner, door panels, cobbles in front of the camera.
- **Displacement in the material** for relief on large flat ground. `r.Nanite.Tessellation` is 1 by default, the material needs *Enable Tessellation* and a map in *Displacement*, magnitude starts at 4 cm with centre 0.5, and it fades out when the relief gets smaller than 4 to 1 pixels. [source, `NaniteCullRaster.cpp`, `EngineTypes.h`] Collision, distance fields and shadows on other things' feet don't follow it, so keep walkable ground under about 2 cm. [judgement]
- Nanite makes triangles cheap, not unlimited: memory, disk and the import remain. Put them where the camera goes.
- Lumen and ray tracing see the simpler fallback mesh. A hole that vanishes there lets no light through.

## Scans, and what you may do with them

As of December 2026. Read the licence on the listing before you use it.

| Source | Facts |
|---|---|
| Megascans on Fab | Announced on 5 November 2026: the whole library, about 23,000 assets, is free again under the Fab Standard License. Reported by several trade sites. We did not read Epic's own post |
| Fab Standard License | Any engine, commercial games, changes allowed, sharing with people on the project, also through a private repository. No selling or giving away the asset on its own. [Fab's own summary] Other listings have a personal tier, under 100,000 dollars a year, and a professional one |
| Public repository | Not mentioned in the summary. Anyone can take the raw asset from one, so treat it as forbidden |
| AI training | Reported as allowed for Megascans since November 2026. A listing with the NoAI tag forbids it |
| Poly Haven, ambientCG | CC0. No conditions |

On Linux: 5.9's notes describe a Fab interface for agents, with search and free downloads. [docs] We found no Fab plugin in a Linux 5.9 installation. [source] Download in the browser (FBX or glTF) and import with a script.

Keep a list in the repository: name, link, licence, date, files.

**Make scans belong.** Give them your dirt, your wet mask, your colour range, the same texel density. A perfect scan beside a plain model makes both look wrong. Three scans used well in ten places beat thirty used once.
