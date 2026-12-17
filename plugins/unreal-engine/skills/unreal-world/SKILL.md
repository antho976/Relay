---
name: unreal-world
description: Places in Unreal 5.9, built by agents and scripts. Load before planning a level, sizing doors, corridors or cover, making a grey version, modelling or dressing an environment, landscape, foliage or PCG, World Partition, lighting indoors, outdoors or at night, collision, navmesh, or checking a map by machine. Also when a place looks fake, too dark or leaks light.
---

# Places that play well and look real

Tags: [tested] measured or seen in our test project, [source] read in the 5.9 engine source, [docs] Epic's documentation, [practice] studios and practitioners, [judgement] our opinion, [calculated] arithmetic from tagged numbers.

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_screenshot,mcp__unreal__ue_level_actors,mcp__unreal__ue_search_assets,mcp__unreal__ue_property,mcp__unreal__ue_python,mcp__unreal__ue_asset_audit,mcp__unreal__ue_profile`.

| Tool | What it gives you |
|---|---|
| `ue_screenshot` | a picture from any place in the level |
| `ue_level_actors` | what stands in the open level, and where |
| `ue_search_assets` | find assets by name, class or folder |
| `ue_property` | read or set one property of an object |
| `ue_python` | run Python in the editor: create, change and save assets |
| `ue_asset_audit` | oversized textures, missing references, source files newer than their import |
| `ue_profile` | frame, game, draw and GPU times while the game runs |

## Which page to read

| You are about to | Read |
|---|---|
| Plan a place, size doors, cover and jumps, place fights, loot and locks | `reference/layout-and-pacing.md` |
| Model, texture, add wear, dress a room, use scans | `reference/art-that-looks-real.md` |
| Light a room or a night street, set exposure, fix leaks | `reference/lighting.md` |
| Daylight, landscape, plants, World Partition, data layers | `reference/outdoor-and-large-maps.md` |
| Script a map: ground, lines, swaps, collision, navmesh, saving | `reference/level-scripting.md` |
| Build from a plan, pick an engine toolset, check a map by machine | `reference/build-and-check.md` |

Elsewhere: material graphs in `unreal-materials-vfx`, enemies and fear systems in `unreal-gameplay`, frame cost in `unreal-performance`, running the engine in `unreal-pipeline`, stories in `unreal-narrative`.

Our example is a third-person horror and action game at 1440p, 30 frames a second, on a 12 GB card under Linux. Change the numbers for your camera and your character.

## What to expect

**Agents reach this alone:** a correct layout from one data file, a walkable grey version, hundreds of clean modular pieces from Blender scripts, a believable night mood, and checks for holes, widths and unreachable things. In our test project, composition, coloured lamps as guides and wet ground came out well. [tested]

**This stays weak:** anything people know by heart. Cars, upholstery, plants, rubbish and paper came out as smooth, clean shapes. Wear came out as the same noise on every wall. [tested] Use scans for those, put them in shadow, or leave them out.

**An agent can't tell** whether a place is frightening, confusing or fun. Give a person a grey version and one question.

**Small and finished beats large.** Finish one room to the final standard first. It sets the look and the cost of everything after it. [judgement]

## Choose a way

| You need | Do this | Not when |
|---|---|---|
| A layout | One data file in metres that builds the grey boxes, the models, the map and the tests | Never place by hand in two tools: they drift apart |
| Walls, doors, trims, shelves, tiles | Your own modular pieces from a Blender script | The piece is organic or famous |
| Rock, rubble, bark, plants, food, cloth | Scans. Megascans has been free again since November 2026 [practice], Poly Haven is CC0 | The licence of that exact listing is not recorded |
| Booleans, bevels, noise on a mesh in the editor | Geometry Script through Python | The agent toolset for geometry: it only adds six basic shapes [source] |
| Gravel, leaves, litter over an area | PCG, with rules about causes (along walls, under trees) | A thing the player looks at or uses: place it by name |
| A small area of 10 minutes | A normal level, streamed as one piece | World Partition: it earns its cost in big worlds |
| Relief on a wall seen at arm's length | Model it, with Nanite | The outline never shows: use a normal map |
| Relief on ground | Nanite displacement in the material | Feet and bullets must match it: collision does not move |
| Light bounce | Lumen, software tracing, thick walls | Mirrors or many thin walls matter: test hardware tracing |
| Many lamps with shadows | Fewer lamps, small ranges, virtual shadow maps | More than about four shadows fall on one spot: test MegaLights |
| Exposure at night | Manual, one value for the area | The player walks from noon sun into a cellar |

## The steps that work

### 1. Write the beats before the plan
List 8 to 12 beats for ten minutes: what the player wants, learns, fears and gets. Mark each one tense, loud or quiet. Never put two loud ones together.

Distance does not fill time. One of our test areas had a main route of about 100 m. That is 43 seconds at a walk of 2.3 m/s. [calculated] Ten minutes came out at about 10 m of route per minute. The rest must be searching, waiting, fighting, opening and coming back.

### 2. Draw a loop with one lock
- Show the lock first, the key later. [practice]
- The way back must have changed: a light is out, a door is open, something is gone.
- End with a shortcut that opens from the far side.
- Give two ways through the middle: one quick and loud, one slow and quiet.

`reference/layout-and-pacing.md` has the sizes, a worked plan and rules for fights.

### 3. Build it grey and walk it with the real body
Build from the data file with plain boxes, real collision, real doors, and the final lamp positions with rough light. Run the machine checks. Then a person plays it.

**Stop changing the layout when** a person who has never seen it reaches the end without help, both ways get used, and nothing in the last two sessions made you move a wall. [judgement] After the art pass a moved wall means new models, new light and new tests, so freeze the plan in writing.

### 4. Light the grey version
If it has no mood in grey, art won't save it. Fix exposure first, then one main light per room, then the guide light. See `reference/lighting.md`.

### 5. Art, in this order
1. Big shapes and scale, with a person standing in the picture.
2. Construction: what holds it up, where two materials meet, what covers the joint. Frames, skirting, gutters, pipes, hinges.
3. Edges: a bevel on every edge the light can catch, 3 to 8 mm on joinery and masonry. [tested]
4. Surfaces at an even texel density.
5. Wear with a cause: water from above, hands at 1 m, feet in the middle, wheels at the corner, sun on one side.
6. Objects that tell one event per room.
7. Dirt and litter last, gathered where wind, water and people leave it.

`reference/art-that-looks-real.md` has the recipes.

### 6. Look at it like a stranger
Take eight pictures at eye height from the real camera, full size. Never judge from a contact sheet: it hides the faults. [tested] For each picture write down the three things that look most fake. Fix those, not what you feel like making.

### 7. Run the checks, then give it to a person
See `reference/build-and-check.md` for the scripts and which engine toolset does what.

## Numbers and limits

Sizes are for a capsule 72 cm wide and 184 cm tall, 116 cm crouched, camera 2.5 m behind.

| Thing | Use | Why |
|---|---|---|
| Door opening | 120 × 220 cm, main doors 150 to 250 | 120 passed the body and camera [tested] |
| Corridor | 220 cm and up, 180 for one deliberate squeeze | Narrower pushes the camera into the neck [judgement] |
| Ceiling | 280 to 335 cm | [tested] |
| Low cover, standing | 100 to 125 cm | Uncharted 4 range [practice] |
| Cover that hides a crouched body | Higher than the crouched capsule, so 125 cm here | [calculated] |
| High cover | 175 cm and up | [practice] |
| Never | Objects between 50 and 100 cm that look like cover | The player can't tell [judgement] |
| Wall thickness | 40 cm outside, 20 cm inside with the same light on both sides | The Lumen field has cells of about 20 cm near the camera [source] |
| Texel density | 1024 px/m within reach, 512 px/m elsewhere | [practice], checked below |
| Night street, manual | EV100 about 3 | [calculated] from real lamps |
| Shadowed lamps on one point | Up to 4 | [judgement] |
| Displacement default | 4 cm, centre 0.5 | [source] |

Why 1024: at 1440p with a 78° view, the screen shows about 16 pixels per cm of wall at 1 m, and 6 at 2.5 m. [calculated] 1024 px/m is 10 per cm. A wall at the player's shoulder needs a detail texture on top.

## Mistakes, and how you notice them

| You see | It is | Do |
|---|---|---|
| Every wall has the same stains | Noise used as dirt | Drive dirt by cause: edges, drips under ledges, distance to the ground |
| Holes in plaster with the same outline | One scar shape, reused | At least five shapes, turned, cut by the edge of the wall |
| Objects look like soap | No joints, no thickness, no second material | Add panel gaps, rubber, screws, glass with an edge, or use a scan |
| Bricks too big, or with no vertical joints | Wrong texture scale, or stretched projection | Measure one brick: about 21.5 × 6.5 cm in Britain, 19 × 5.7 cm modular in the US |
| White, flat, evenly spread paper | Litter scattered at random | Fewer sheets, bent, wet, torn, in corners |
| Ceiling tiles all perfect | No accident | Move one, stain two, remove one |
| A black picture after switching to manual exposure | The physical camera setting is on: f/4, 1/60, ISO 100 is EV 9.9 [source] | Turn it off, or set a night camera |
| Light along the foot of a wall | The wall is thinner than a cell of the distance field | Thicken it, or put a hidden solid behind |
| A lamp shines through a head or a wall | It casts no shadow | Shadows on, or a range that ends before the next surface |
| A pale film over the whole night | Fog too dense, or the sky light fills the room | Less fog, then fewer fill lights |
| Grey checkerboard only in the package | A material usage flag was never saved | Save the material with the usage set |
| Enemies stand still after a map build | The map was saved before the navmesh was ready | Wait until the tile count stays the same |
| Objects solid again after loading | Only "collision enabled" was set | Set the collision **profile** to `NoCollision` [tested] |
| A streamed place is silent and dead | Its actors never got `BeginPlay` [tested] | Check one door and one sound after each load |
| A hidden area still costs time | Hidden is not stopped. Its actors tick, its particles turn to the camera [tested] | Unload it, or stop ticks and effects too |

## Checklist

By machine:
- [ ] Every point of the route, every item and every exit is reachable by the navmesh, from the start and back.
- [ ] No passage on the route is narrower than the plan says.
- [ ] No object floats, and none that the player can touch lacks collision.
- [ ] No mesh on the route is outside 400 to 1500 px/m, unless it is on a written list. [judgement]
- [ ] No more than four shadowed lamps reach any point of the route.
- [ ] No lamp lacks a shadow unless it is on a written list with a reason.
- [ ] The map was loaded fresh after saving, and its counts are the same.

By looking at full-size pictures:
- [ ] In a grey copy of the picture, the way out is the brightest or most contrasting thing.
- [ ] A person standing in the darkest playable spot still has an outline.
- [ ] Shrunk to a thumbnail, the picture still has a clear shape.
- [ ] No texture repeats visibly, and no two scars are the same.
- [ ] Every stain has a reason you can name.
- [ ] You can say what happened in each room in one sentence.

By a person:
- [ ] They reached the end without being told how.
- [ ] They can draw the place from memory, roughly.
