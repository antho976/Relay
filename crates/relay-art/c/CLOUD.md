# Work for cloud sessions, second batch (29 Dec 2026)

Twenty-five pieces of work, 26 to 50, on relay-art's C version (`crates/relay-art/c`), each for one session of its own. You were given a number: do that one, whole, without asking in between.
relay-art is a 3D art tool that AI agents use: they write a recipe (Starlark), it makes game assets for Unreal and Godot. The first batch (1 to 25, reports in `c/cloud/`) made what is there sound. This one is about what is NOT there: whoever makes a game shall never hear "I can not do that" from an agent that has this tool.
The person who asked for it waits for better models and readies the tools meanwhile: so build what lasts, general means with few options that go together with the rest, not one show piece.

## Rules for all
- Begin on branch `art-c-cloud2`, end on one of your own: `art-c-cloud-<number>` (or whatever name you are allowed), pushed. Never push to `main`, `dev`, `art-c-next`, `art-c-cloud` or `art-c-cloud2`, and open no pull request. Somebody else joins the branches.
- Read first: `c/PLAN.md` (how the C is written, the memory rules), `spec` as an agent sees it, and the topics in `c/told/` that touch yours.
- **First find out what is there already.** Much is, under another name (`target/relay-art spec <word>`, `grep` in `c/call/`). Widen or join that; no second way to do one thing.
- Your own files: a new folder or new files wherever you can, and in shared ones (`call/`, `recipe/`, `told/`) as few lines as will do. Others are changing: `fig/`, `flex/`, `dress/`, `cloth/`, `clay/`, `photo/`, `view/`, `sight/`, `check/`, `probe/`, `solid/thin.c`, `mats/`, `paint/`, `tex/`. A fault you see there goes into your report.
- Everything new comes whole: pictures (textures too), LODs, collision, for what moves its bones and clips, export for both engines without a refusal, a budget that fits a game.
- What agents read (`told/`, error messages) is paid for by each of them each time: a new topic of at most 700 tokens, or a few lines in one that is there, and one line in `core.txt`'s list only if it is a kind of thing nobody would find. Every new call needs its example in `c/call/advice.c` (`call_EXAMPLES`), and `c/names.sh` stays quiet.
- Recipes that do not use what is new stay the same to the byte (`c/answers/two.sh`).
- No `cargo fmt`; match the code around you. Commit in sensible pieces, each message saying what and why.
- A test comes with everything new and with each mending. Anything that reads data from outside gets a fuzz target. Whether a fault was a memory fault of the C (read or write outside, use after free, unset memory, a race), say plainly.
- Look at the pictures you make with your own eyes, from all sides and near by, beside photographs of the real thing in your mind, and be hard on them. A thing that looks cheap is not done.

## Setting up
`#embed` is needed: clang 19 or newer (21 is what CI has), gcc 15 or newer if there is one. Ubuntu 26.04 has both. On an older one: `apt-cache search '^clang-[0-9]+$'` and take the newest, with its `libclang-rt-<n>-dev` and `llvm-<n>`; put links named `clang` and `clang++` first in PATH. If there is Docker, `archlinux:base-devel` with `pacman -Syu clang gcc python python-numpy python-pillow git` is what the analyzer job of CI uses. Without a gcc that can do it, leave `gcc` out: `BUILD=` builds one kind (see `check.sh`), and say so.
From `crates/relay-art`:
```
c/art/build.sh $PWD/target/relay-art                       # the whole tool; some minutes the first time, seconds after
target/relay-art --local --root . spec                     # what an agent sees; build, view, check, export <recipe> ..
LONG=1200 AT_ONCE=1 c/check.sh <folders ..> fuzz           # strict compilers, the tests under the checkers for memory, unset memory, races
c/names.sh                                                 # must say "names: each its own"
c/answers/two.sh <program before> <program after> <recipes>  # the same files from both? names: wood.star .. (recipes/), or those of c/answers/quoted.txt
```
Build the program of `art-c-cloud2` once and keep it as "before". `c/answers/answers.py hold` compares with answers written on another machine; other maths in the C library differ there in last bits, so `two.sh` is the judge. Each difference is either wanted and explained, or a fault. A recipe takes 1 to 6 GB: few at once. No graphics card is needed: `RELAY_ART_GPU=0`.

clang 20 warns of vectors handed over in `clay/field.c`: add `-Wno-psabi` to your own copy of the flags, change nothing there.
Watch the order of evaluation: two random numbers drawn inside one call come out in another order with gcc. Draw them one after another.

## Report
At most 15 lines in your last message, and the same in `c/cloud/<number>.md` on your branch: what can be made now that could not before (the calls), with two or three small pictures in `c/cloud/<number>/`; what you ran and its exact outcome; what differs in the answers and why; what is left; memory faults found.

---

## 26. A hundred asks: fantasy, medieval, role playing
Before you read the tool's guide, write down 100 things a maker of such a game would ask an agent for, as they would say it, big and small, usual and odd ("a mimic chest that opens", "a village well with a rope that goes down", "a ghost you can see through", "a spell book whose pages turn"). Then take each through the tool as an agent would, to a picture or an export, at least far enough to know. Sort them: good; made but poor, and why; refused or not to be had, and why. Mend or build the ten gaps that are smallest for what they give, outside what numbers 30 to 50 make (read their titles). The full list with its verdicts goes to `c/cloud/26/asks.md`: it is worth as much as the mendings.

## 27. A hundred asks: shooters, science fiction, modern day
As number 26, for that ("a hologram map on a table", "a neon sign that flickers", "a keycard door", "a riot shield with a window", "a burning car").

## 28. A hundred asks: horror, survival, adventure
As number 26, for that ("a rotten fridge", "a doll whose head turns", "a rope bridge that sways", "a flooded cellar", "a campfire kit to be built by the player").

## 29. A hundred asks: small games, puzzle, racing, sport, strategy, for phones, drawn in 2D from 3D
As number 26, for that ("eight chess sets", "a race track with kerbs and tyre walls", "a football stadium", "a tower in five stages of being built", "candy pieces to match").

## 30. Birds
`f.beast` knows none; `solid.form("eagle")` is a form only. A bird as a figure: from sparrow and crow to eagle, owl, chicken, goose and ostrich by a few sliders, with true feathers (flight feathers that spread and fold one over another, down, crest), beak, feet that hold a branch. Clips: walk, hop, peck, take off, flap, glide, land, perch, dead. One wing that folds without tearing is the hard part.
Files: a new folder `bird/`.

## 31. Fish and what lives in the sea
Fish of several builds by sliders (trout, shark, ray, eel), dolphin or whale, octopus, jellyfish, crab only if number 32 does not; swim clips made from a wave along the body, a shoal that swims cheaply (one mesh moved by its material, both engines), scales and wet skin, fins that let light through.
Files: a new folder `fish/`.

## 32. Insects, spiders, crabs
Bodies of plates with six, eight or ten legs, from beetle, ant, bee, moth and mantis to a spider as large as a horse, scorpion and crab: joints that bend where they do, wings that are thin and shine, hair on legs, eyes. Clips: walk by the true order of steps on slopes too, strike, fold up when dead. `robots` has a spider of metal: see what of its steps serves.
Files: a new folder `insect/`.

## 33. Snakes, worms, tentacles, slime
Long bodies with many bones along a line: snake (coils, strikes, slides along its own way without sliding sideways), worm, tentacles that reach and wrap (alone, or as part of a creature or a kraken), a slime that squashes and walks. A general means: `chain of bones along a line` that others can use for tails, trunks, hoses.
Files: a new folder `serpent/`.

## 34. More animals on four legs
`f.beast` has wolf, dog, cat, lion, horse, deer, boar, bear, rat, dragon, raptor, wyvern. Add what games ask for: cow and ox, sheep, goat, pig, rabbit, fox, elephant, camel, crocodile, turtle, frog, ape. Each true to its kind in build, coat, feet, gait and voice of movement, not a wolf in another skin. A rider's saddle and a pack must sit on those that carry.
Files: `beast/` is yours.

## 35. What flies: aeroplanes, helicopters, airships, drones, balloons
`f.vehicle` has none of these. As it makes a car: whole with bones (propeller, flaps, wheels that go in, doors), cockpit seen through glass, clips, states clean, dirty and wrecked, LODs. Old and new: a biplane, a fighter, a transport plane, a helicopter, an airship, a hot air balloon, a small drone.
Files: `vehicle/`, new files; `vehicle.c` only its list. Number 36 adds to the same list: put yours after `spaceship`.

## 36. What rolls: tanks, trains, carriages, bicycles, tractors, buses
As number 35: a tank with moving tracks and turret, a steam engine and a modern train with wagons and rails that bend, a carriage and a cart that a horse draws, bicycle, tractor, bus, digger, a mine cart. Tracks as in games: rolled by their picture or by bones.
Files: `vehicle/`, new files; `vehicle.c` only its list (yours after number 35's: say them at the very end).

## 37. Decals
Marks thrown on whatever is there: blood, dirt, puddles, cracks, bullet holes, burns, leaves, moss at a wall's foot, footprints, tyre marks, posters, graffiti, road signs, blood writing. As pictures with colour, normal, roughness and edge, as decal materials in Unreal and Godot, in sheets of variants, and laid in a level by `put` or strewn by rules (at the foot of walls, under gutters, by doors).
Files: a new folder `decal/`.

## 38. Far away: impostors, billboards, whole quarters as one
What stands far is drawn as pictures or as one mesh: trees, houses, crowds, ships. Impostors from many sides with normals (octahedral), billboards that turn, a merged far version of a set of placed things with one material, and the distance at which each takes over, told by numbers of what it saves. Both engines.
Files: a new folder `far/`.

## 39. Caves, tunnels, mines, dungeons
Closed spaces that are entered: natural caves with dripstone, ledges, water and light from above; mined tunnels with props, rails and lamps; built dungeons with vaults, cells and stairs. From a sketch (points and widths, or a plan in letters) or by a seed; walkable, told so by the tool (clear height, steps, dead ends); in pieces an engine can cull.
Files: a new folder `cave/`.

## 40. Roads, paths, bridges, towns
Lines laid on land: road, track, path, river bank, wall, fence, railway, with junctions, kerbs, ditches, the land shaped under them; bridges where they cross water; then a town along them: plots, houses in rows that face the street, a square, lamps, signs. By points or by a seed.
Files: a new folder `road/`; `world/` only to ask.

## 41. Kits for whoever builds levels by hand
Sets of pieces on a grid that fit each other everywhere: walls, corners in and out, doors, windows, floors, roofs, stairs, pillars, trims, in one style, with pivots at the corner, sockets, the same texel size, sheets shared by all, and a check that every pair which should meet does (no gap, no step, no two faces in one place). Three styles to prove it: castle, space station, old town house.
Files: a new folder `kit/`.

## 42. Another look than real
One look chosen once and kept by all in a game: low poly with flat colours, hand painted, toon with ink lines, clay, paper, voxels, old console. `style=` or whatever fits best, for props, buildings, plants, people and beasts, with proportion, edge, palette and picture size going by it, and materials for both engines (ink line, steps of light). See what `toon` does for people already. Prove it with one small scene in four looks.
Files: a new folder `look/`.

## 43. Characters from elsewhere
A figure bought, scanned or from another program (Unreal's Mannequin and MetaHuman bones, Mixamo, VRM, Rigify): put our clips on it, its clips on ours, our clothes, armour, hair and weapons on it. By names of bones, else by their places; feet stay on the ground, hands meet; what does not fit is told with the bone. Write such skeletons yourself for tests; commit nobody's files.
Files: a new folder `retarget/`; what is in `fig/` and `motion/` goes in the report.

## 44. The whole set of moves a game wants
One call that gives a character everything a controller needs, each clip right at its ends and in its speed: idle, walk, jog and run in eight directions, starts, stops, turns in place, crouch, jump in its parts, climb, vault, swim, hit from four sides, dead in several ways, for bare hands, sword, two hands, rifle, pistol, bow; as sets by name with speeds, root motion or not, events for steps, ready for a blend space in Unreal and Godot. And the same for arms alone in first person: hold, sway, reload, aim, inspect. See `roam/`, `act/`, `reel/`.
Files: a new folder `moves/`.

## 45. Faces that speak, seen close
`c.say()` and `f.face()` are there. Look at them as a film would: lips that shut on m, b and p, tongue and teeth (teeth are plain blocks), skin that folds round eyes and mouth, eyes that are wet and keep still on a point, thirty moods that differ, two people who talk and listen. All 52 shapes by the names that face capture for Unreal and iPhones uses, so that recorded faces play on ours.
Files: `talk/`, `human/` for faces only.

## 46. Goods: food, drink, kitchen, shop, workshop, desk, toys
What fills rooms and shelves, by the hundred, each true near by: loaf, cheese, fruit cut and whole, roast, bottles and jars with what is in them, cans and boxes with printed labels, tools, books, papers, lamps, clocks, instruments, medicine, money, toys. A ready list by name with a few options (`kind`, `state`: new, used, rotten, half eaten), cheap to put by dozens, and shelves, tables and crates filled by one call.
Files: a new folder `goods/`; `room/` only to ask.

## 47. A crowd nobody sees twice
From one recipe, fifty people of a town or an army who differ in face, build, age, hair, clothes, colour and gait, and yet share skeleton, materials and pictures so that a hundred stand in a scene: numbers for draw calls, memory and triangles, and LODs down to a few hundred triangles that keep hair and dress. By rules: who, how many, what they wear, what may not go together.
Files: a new folder `folk/`.

## 48. For phones and the web
The same asset for weak machines: compressed pictures (KTX2 with ETC1S or UASTC, ASTC, written here in C without a library from elsewhere), meshes packed as glTF allows, one draw call, sheets shared by many assets, budgets by class with numbers told, a .glb of a few hundred kilobytes that still looks right. Prove what is written with a reader of your own and, where it can be had, with Khronos' tools.
Files: a new folder `small/`.

## 49. Pictures for the screen: icons, portraits, sprites, tiles
From the same models what a game shows flat: a set of icons all alike in light and frame, portraits, cards, sprite sheets of a figure's clips from eight sides, isometric tiles that fit, pixel art of a chosen palette and size without crawling, outlines, a paper doll, a map drawn from a level. See what `render` does already. One call for a whole set, with a file that says where each lies.
Files: a new folder `sheet2d/`.

## 50. Things in stages
One thing in several states that share place, pivot and pictures: whole, hurt, broken, ruined; built in five steps; new, old, overgrown; closed, open; full, half, empty; unlit, burning, burnt; summer, autumn, snow. For props, buildings and vehicles, by one word on what is there already, with the pieces that fall and the change ready as a clip or a swap in both engines.
Files: a new folder `stages/`.
