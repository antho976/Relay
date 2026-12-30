# Work for cloud sessions, third batch (29 Dec 2026)

Twenty-five pieces of work, 51 to 75, on relay-art's C version (`crates/relay-art/c`), each for one session of its own. You were given a number: do that one, whole, without asking in between.
relay-art is a 3D art tool that AI agents use: they write a recipe (Starlark), it makes game assets for Unreal and Godot. The first batch (1 to 25) made what was there sound, the second (26 to 50) added ready things: birds, tanks, towns, crowds. Reports of both lie in `c/cloud/`.

**This batch goes another way, by the word of the person who asks for it.** Ready generators make a few subjects easy, because much knowledge went into them, and leave every other subject alone: one perfect, the other not. They shall be phased out later. What counts now is what helps EVERY subject alike: shaping by hand, half-made start shapes to begin from, clear information on what is wrong, speed, and soundness.
So: **no new generator for one subject.** Before you build, ask: does a thing nobody has thought of gain as much from this as a sword does? If not, build it otherwise. In blind tests agents with their own code still beat agents with this tool by about a point of ten: whatever makes an agent choose its own code instead is a fault of ours.

## Rules for all
- Begin on branch `art-c-cloud3`, end on one of your own: `art-c-cloud-<number>` (or whatever name you are allowed), pushed. Push early and often: what is not pushed is lost when a session ends. Never push to `main`, `dev`, `art-c-next` or any `art-c-cloud`, `art-c-cloud2`, `art-c-cloud3`, and open no pull request. Somebody else joins the branches.
- Read first: `c/PLAN.md` (how the C is written, the memory rules), `spec` as an agent sees it, and the topics in `c/told/` that touch yours.
- **First find out what is there already.** Much is, under another name (`target/relay-art spec <word>`, `grep` in `c/call/`). Widen, mend or make findable what there is; no second way to do one thing.
- Your own files: a new folder or new files wherever you can, and in shared ones (`call/`, `recipe/`, `told/`) as few lines as will do. **Others change these now, leave them alone**: `cloth/`, `dress/`, `folk/`, `look/`, `act/fight.c`, `motion/stance.c`, `moves/wield.c`, `paint/uv.c`, the glossy side of `render/material.c`, and the wording of `told/` as a whole (it is being shortened by a third). A fault you see there goes into your report.
- What agents read (`told/`, error messages, answers) is paid for by each of them each time: a new topic of at most 600 tokens, or a few lines in one that is there. Prefer information to orders: numbers, places, what looks wrong and where. Every new call needs its example in `c/call/advice.c` (`call_EXAMPLES`), and `c/names.sh` stays quiet.
- Recipes that do not use what is new stay the same to the byte (`c/answers/two.sh`), unless your task is to change them.
- **Try all of it through the program itself, with its shelf (cache), twice in a row**, not only in tests: faults have hidden there. And try yours together with two things that are new since batch 2 (a crowd, a look, a kit): two sessions that did not know of each other made a crash.
- gcc is stricter than clang: no two statements on one line after an `if`; braces for each level of an initializer; no pointer to a compound literal made in a loop; two random numbers drawn inside one call, sum or list come out in another order. Give things names that nobody else will take.
- No `cargo fmt`; match the code around you. Commit in sensible pieces, each message saying what and why. Fetch nothing from the network but the compiler, unless your number says so.
- A test comes with everything new and with each mending. Anything that reads data from outside gets a fuzz target. Whether a fault was a memory fault of the C (read or write outside, use after free, unset memory, a race), say plainly.
- Look at the pictures you make with your own eyes, from all sides and near by, and be hard on them. Say what you see and what is still wrong; do not call it good: strangers judge that later, blind.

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
Build the program of `art-c-cloud3` once and keep it as "before". `c/answers/answers.py hold` compares with answers written on another machine; other maths in the C library differ there in last bits, so `two.sh` is the judge. Each difference is either wanted and explained, or a fault. A recipe takes 1 to 6 GB: few at once. No graphics card is needed: `RELAY_ART_GPU=0`.

clang 20 warns of vectors handed over in `clay/field.c`: add `-Wno-psabi` to your own copy of the flags, change nothing there.
Watch the order of evaluation: two random numbers drawn inside one call come out in another order with gcc. Draw them one after another.

## Report
At most 15 lines in your last message, and the same in `c/cloud/<number>.md` on your branch: what can be made now that could not before (the calls), with two or three small pictures in `c/cloud/<number>/`; what you ran and its exact outcome; what differs in the answers and why; what is left; memory faults found.

---

# Making by hand

## 51. Start shapes: what lives
Half-made shapes to begin from, so that nobody starts at a ball: a smooth whole person (man, woman, child; stout, thin), head, hand (flat, fist, holding), foot, torso; four-legged body (light, heavy, long), bird's body and wing, fish, insect, snake; hoof, paw, claw, horn, ear, eye, beak, muzzle, tail; trunk with branches, leaf, flower, mushroom. Low in detail, right in proportion and in the big forms, clean to shape further, no hair, no skin, no costume. `start("hand")` with three or four sliders at most, named places on each ("wrist", "thumb tip"), landing in clay, sculpt and solids alike. Where the tool can make it already (`solid.form`, `f.human`), take it from there and make it plain. The point is that a sea cucumber gets as good a beginning as a cat: so also a way to join any of them into one body with one skin.
Files: a new folder `start/`, with number 52 (yours: `start/live_*.c`, theirs: `start/made_*.c`; the call is yours).

## 52. Start shapes: what is made
As number 51 for made things: blade, haft, grip, guard; vessel (bottle, jar, cup, bucket), lid, handle, spout; box, crate, drawer, book; wheel, gear, pipe with bends, valve, spring, chain, hinge, latch, buckle, screw; chair, table, lamp, door, window, arch, column, stair, roof; hull, wing, cabin, tyre; strap, pouch, shoe, hat, helmet shell. By profile and few sliders, with true thickness, edges that can be chosen later, places by name to hang the next part on. Not finished things: what an agent would block out in the first ten minutes, made in one line.
Files: as number 51; until its call is there, one of your own in `start/made.c` with the same form.

## 53. The sculptor's brushes
What a sculptor has in ZBrush or Blender, by text: build up, crease, pinch, inflate, scrape flat, trim, move, pull out a horn, twist, smooth, polish, layer of even height, stamp with a relief; along a line on the surface, at named places, by a rule (where it is hollow, where it faces up), mirrored, with a mask and a falloff, weak and repeated. On a mesh fine enough for it, finer only where needed. See `sculpt`, `clay`: what is there, what is clumsy, what is missing. Measure: a face, a dragon's foot, a carved lion and a torn sack, each only by brushes from a plain start.
Files: `solid/sculpt.c`, `solid/touch.c` and new ones beside them; `clay/` only to ask. `spec sculpt` and `spec clay` first.

## 54. Modelling by faces and edges
What a modeller does by hand in Blender: choose faces, edges and points by rule and place (facing up, within a box, sharp, the loop through this edge, the rim), then extrude, inset, bevel only these, cut a loop, bridge two openings, slide, dissolve, flatten, crease, mirror, array, bend along a curve, subdivide with creases held. Each step keeps names for what it made, so that the next can choose it. Works on any mesh: ours, a solid, an imported one. Few words, clear messages when a choice is empty, with what was nearest.
Files: a new folder `edit/`.

## 55. Clean meshes from any shape
From a dense or messy mesh (sculpt, scan, solid, an AI's raw model) to the one a game has: faces that follow the form, loops round eyes, mouth, joints and openings, even or finer where it bends, sharp edges and thin parts kept, a number of triangles hit within a hundredth, symmetrical where the shape is. Quads inside, for whoever goes on in another program. Then the fine form baked onto it. Compare with what `done(tris=)` gives now: outline, look near by, how it bends.
Files: a new folder `retopo/`.

## 56. Bones for any shape
A skeleton and weights for a body nobody planned: six arms, a walking tree, a lamp that hops, a purse with a mouth, a jellyfish: found from the shape (its limbs, its joints, what is stiff, what is soft), corrected by a few named points, weights that bend without candy-wrapper or collapsing, hard parts whole. A test pose sheet that shows each joint bent, and numbers on what tears. For meshes from outside too.
Files: a new folder `bones/`; `rig/` as few lines as will do.

## 57. Moving things by hand
An animator's means for any skeleton, also that of number 56: poses told in words or by where a hand, foot or tip shall be, keys in time with easing, arcs, overlap that follows by itself (tail after hip), weight on what stands, layers over a clip, mirrored, slower, looped cleanly, cut together; a gait for any number of legs found on it; a strip of pictures with the path of a point drawn in, to see arcs and timing. See `act/`, `motion/`, `reel/` first.
Files: a new folder `keys/`; not `act/fight.c`, `motion/stance.c`.

## 58. Painting by hand
What a texture painter does in Substance or on a tablet, by text: strokes along lines on the surface, dabs, gradients between points, stencils and own pictures laid on from one side, masks by cause (where hands go, where rain runs down, where it is hollow, where parts rub), each layer with its own colour, roughness, height, over and under others, mixing as paint does. Wear that has a reason and differs from edge to edge. Judges name "one blotch pattern everywhere" and "a bright line on every edge" as what makes things cheap: make that hard to do by mistake. See `tex/`, `paint/`, `tex.marks`, `decal/`: much is there and not found.
Files: a new folder `brush/`; `paint/` as few lines as will do, not `paint/uv.c`.

## 59. Combing by hand
Hair, fur, feathers, grass, bristles, moss, fringe on ANY surface by the same few means: lines that show the way, length and thickness by place, clumps, curl, parting, swirl, wet, stiff, cut by a shape, braids and knots; as strands, as strips, as shells, as needed for near and far, with the numbers of what each costs. A brush, a mammoth, a rug, a helmet crest and an eyebrow come out of the same call. See `groom/`, `tuft`, `pelt`, `bird/` first and say what of them could go.
Files: a new folder `comb/`; `groom/` as few lines as will do.

## 60. Take anything apart and change it
Whatever the tool or a file gives ready (a sword, a car, a wolf, a bought model) can be opened: named parts listed, one taken out, changed by hand (sculpted, cut, painted, scaled), put back, with bones, weights, pictures, LODs and clips still right for the rest. The generators then are only one more beginning. A wolf that gets a second head, a car with its door torn off, a chair with one leg replaced by a crutch: each in a few lines.
Files: a new folder `open/`.

## 61. A first shape from pictures
From one, two or five pictures of a thing (front, side, anything) to a rough volume in the right proportion, in seconds: outlines cut from each other, inflated where only one is there, sections read off, halves mirrored, with a plain word on what is guessed. Then given to clay or sculpt with the pictures laid over it. See `photo/`, `match`, `solid.form(seen=)`. Make test pictures by drawing known models with the tool, and measure how far the volume is off.
Files: a new folder `hull/`; `photo/` as few lines as will do.

# Information instead of help

## 62. What a stranger would find wrong
Judges of a hundred models name the same faults: blank slabs where the real thing has form, blotches of one size everywhere, wear alike on every edge, parts that only enter each other, the same thing twice side by side, corners on round things, everything equally sharp, texture that ignores the form, colours too dark or too even. Make a call that measures these on any .glb and says the worst three, each with place, number and a close picture, and nothing when nothing is wrong. Make many good and spoilt models yourself to tune it; count false alarms, which cost trust. It informs and refuses nothing.
Files: a new folder `eye/`.

## 63. What changed since the last time
An agent works in rounds: it needs to know what its last change did. One call: this version against the one before (or any kept one): what moved, grew, lost detail, which part's colour or triangles changed, by how much and where, a picture of both side by side at the place that changed most; keep, name and bring back versions; and for a thing made after a photograph, whether the change brought it nearer. Ten lines at most.
Files: a new folder `since/`.

# Fast

## 64. Only what changed is made anew
An agent changes one line and waits for everything. Measure on 30 recipes of all kinds what a small change costs (a colour, one number of one part, one clip, one more part) and where the time goes; then let parts, their pictures and their checks be kept by what they are made of, so that a small change costs a small time. Same bytes as made whole: prove it by many random edits, each made both ways.
Files: `file/`, `make/`, and what your measurements point at.

## 65. Pictures sooner
Agents look dozens of times for one model. Measure what a `view`, a close look, a clay sheet and a film strip cost, on small and huge things; then make them faster on the processor: the tree of triangles, how rays go together, light by importance, noise taken out of a draft without wiping detail, less work for what is flat, the vector units of a common processor with a way for older ones. The final picture stays the same to the byte or you say why; a draft may differ if it shows the same. Numbers before and after as instructions and seconds.
Files: `render/`, `view/`; not the glossy materials.

## 66. Half the memory
A big scene takes 5 to 13 GB, a person drawn very near as well. Find the peaks (which stage, which lists) over 30 recipes, then halve them: free sooner, hold smaller kinds of numbers, work in pieces, write out as it goes. Same bytes. An agent with 8 GB should never be stopped.
Files: where your measurements point.

# Sound

## 67. Everything with everything: people
Two sessions that did not know of each other made a crash: a look over a crowd. Write a program that makes recipes by joining two or three features at random, from the examples of the guide and the calls' own lists (bodies, faces, hair, clothes, armour, weapons, moves, crowds, looks, first person, retargeting, beasts, riders), runs each through the real program with its shelf, twice, build and export, and sorts what comes: a crash, a hang, a refusal without a reason, a refusal of something natural, two answers that differ, an export its own check refuses. Hours of it. Mend what you find, smallest first; what lies in others' folders goes into the report with the shortest recipe that shows it. The program stays, in `pairs/`.
Files: a new folder `pairs/`, and mendings.

## 68. Everything with everything: things and places
As number 67 for props, solids, sculpts, textures, materials, decals, goods, kits, vehicles, rooms, caves, roads, towns, terrain, weather, effects, far versions, stages, phones, 2D pictures, each with the looks. Use its program if it is pushed, else your own in `pairs/things.py`.

## 69. Days of fuzzing
Every fuzz target there is, long, with coverage: which code do they never reach? New targets and seeds for that: whole recipes, every reader of files (glb, obj, png, jpeg, svg, tape, fonts, bvh, vrm, toml, json), the service's messages, the shelf's files half written or spoilt, a full disk, no memory left, a process killed in the middle. All under the checkers for memory, unset memory and races. Each fault mended with its test.
Files: `fuzz/`, and mendings.

## 70. A second pair of eyes on the C
Read the C as a reviewer who trusts nobody: every place where a number from outside becomes a size, an index or a length; sums that can overflow; lifetimes across arenas; locks and threads; what happens when a call fails half way. Use what other tools find too (clang-tidy, clang's analyzer, cppcheck, gcc's analyzer, a build for 32 bits, another order of bytes under qemu): you may fetch these from the system's package source. Sort: true faults, mended with a test; doubtful places made plain; false alarms listed once.
Files: mendings anywhere, small.

## 71. In a real Godot
Nobody has yet opened what the last fifty sessions make in the real engine. You may fetch the official Godot 4 release (from its GitHub releases page) and run it headless, with `xvfb-run` and a software driver for pictures. Import exports of every kind (props, people with clips and faces, crowds, cloth, water, decals, impostors, effects, weather, kits, vehicles, looks, phone versions), run them in a small game that walks, drives, plays clips and switches LODs, take pictures and hold them against the tool's own. Mend what differs: the import script, the shaders, the export.
Files: `godot/`, and mendings.

## 72. In other people's programs
What we write must open everywhere and look the same: the Khronos glTF validator, Blender (headless), three.js or Babylon in a headless browser, assimp, Windows' 3D rules as far as they are written down. You may fetch these from their official places. Exports of every kind through all of them: errors, warnings, missing pictures, wrong axes, skins and morphs that break, extensions nobody knows. And the other way: files those programs write, read by `adopt`, `convert` and `rig`. Mend ours; keep a script that repeats it.
Files: a new folder `others/` for the script, and mendings.

# What is missing

## 73. A hundred odd things by hand: made things
Before you read the guide, write down 100 things no list has: "a clock made of bones", "a suitcase that is also an aquarium", "a crane built from cutlery", "a throne of roots and radios". Then make 30 of them, drawn by dice, WITHOUT the ready generators (no `Figure`, `forge`, `world`, `cloth`, `room`, `goods`, `vehicle`, `kit`, `folk`, `effect`): only solids, sculpt, clay, curves, meshes, textures and materials. Note each time where you wanted your own code instead, lost time, or were misled. Sort the gaps by how many things they held up and mend or build the ten that give most. `c/cloud/73/things.md` holds the list, the pictures and the gaps.

## 74. A hundred odd things by hand: living things, plants, places
As number 73: "a snail whose shell is a chapel", "a plant that hunts", "a two-headed heron", "a garden inside a skull", with the same calls forbidden.

## 75. Strangers' wishes
Fresh agents who know nothing of all this get something to make, drawn by dice from a list you write first (60 things: props, creatures, people, plants, rooms, odd ones), and are asked afterwards what would have helped or could be better. Start 20 of them one after another or a few at a time, as helpers of your own, half on Opus 5.6 and half on Sonnet 5.6, each in an empty folder with the program, one sentence of what to make and nothing else: no advice, no hint that it is a test. Then ask each: what was unclear, slow, missing, in the way; what did you do with your own code and why; what one thing would you change. Their answers are opinions, some of them not good: write them all down as said in `c/cloud/75/wishes.md`, with the picture of what they made and the tokens and minutes it took. Then try each wish yourself: true or not, how often said, worth it or not. Build the five that two or more had and that help every subject.
