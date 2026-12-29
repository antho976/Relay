# Work for cloud sessions (28 Dec 2026)

Twenty-five pieces of work on relay-art's C version (`crates/relay-art/c`), each for one session of its own, none in another's files. You were given a number: do that one, whole, without asking in between.
relay-art is a 3D art tool that AI agents use: they write a recipe (Starlark), it makes game assets. It was rewritten from Rust; the C is what counts now, the Rust in `../src` is only there to read.

## Rules for all
- Begin on branch `art-c-cloud`, end on one of your own: `art-c-cloud-<number>` (or whatever name you are allowed), pushed. Never push to `main`, `dev`, `art-c-next` or `art-c-cloud`, and open no pull request. Somebody else joins the branches.
- Read first: `c/PLAN.md` (how the C is written, the memory rules), and the topic files in `c/told/` of what you touch.
- Keep to the files your number names. Others are changing: `clay/`, `cloth/`, `dress/`, `flex/`, `fig/`, `human/stand.c`, `photo/`, `adopt/`, `sight/`, `solid/net*`, `make/asset.c`, `call/clay.c`, `told/core.txt`, `told/clay.txt`, `told/cloth.txt`, `told/adopt.txt`, `told/review.txt`, `told/tools.json`. A fault you see there goes into your report.
- What agents read (`told/`, error messages) is paid for by each of them each time: information, in the fewest plain words, no orders.
- No `cargo fmt`; match the code around you. Commit in sensible pieces, each message saying what and why.
- A test comes with each mending, seen failing before it. What you did not run, say so. Whether a fault was a memory fault of the C (read or write outside, use after free, unset memory, a race), say plainly.
- Look at pictures you make with your own eyes before you call anything better, before and after side by side.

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
Build the program of `art-c-cloud` once and keep it as "before". `c/answers/answers.py hold` compares with answers written on another machine; other maths in the C library differ there in last bits, so `two.sh` is the judge. Each difference is either wanted and explained, or a fault. A recipe takes 1 to 6 GB: few at once. No graphics card is needed: `RELAY_ART_GPU=0`.

## Report
At most 15 lines in your last message, and the same in `c/cloud/<number>.md` on your branch: what is better now, with numbers before and after; what you ran and its exact outcome; what differs in the answers and why; what is left; memory faults found.

---

## 1. Forms to begin from
Blind judges found the only animal made wholly with `solid.clay` the worst of six: its head was a cone with a tube for a nose. Agents build a head well only when they start near one. Give them that: a solid with anatomy to go on from in clay, `solid.like("hound" ..)` or a better name: whole animals and their heads (hound, wolf, cat, horse, cow, bear, bird, fish at least; more if they come cheaply), a human head, a human body, a hand, a foot, a skull. `beast/`, `human/` and `glove/` make such bodies already for figures; see what can be had from them as a closed solid, with named places (`eye_l`, `muzzle`, `withers`, `hock_l` ..) that `.pull`, `.draw`, `.ball` can use, and sliders for what makes breeds differ (muzzle long and square, ears hanging, lips, stop, build). A pose too, if it comes cheaply: sitting, lying, walking. Prove it: a sitting hound from it in under 40 lines of recipe, looked at from four sides beside one made of limbs and balls only.
Files: a new folder, `call/` a new file, `told/` a new topic `forms`, `beast/` and `human/` only to let something be asked of them.

## 2. Topics against the program, first half
Topics: start, solids, modelling, sculpt, textures, materials, covers, generators, buildings, rooms, places, water, sky. For each: does every option the calls take (`call/*.c`, `OPTIONS(..)`) stand in it with its unit, default and range, or is it left out for a reason; does every example run and look as it says; is anything said that is no longer so? An option nobody was told of made an agent's strokes come out as blocks. Then the same words shorter: the whole of each topic no longer than now, better 10 % less. Check it by giving yourself three tasks per topic and writing the recipe from the topic alone: where you had to guess, the topic lacks something. Make a program of the first part (`c/told/asked.py` or so) that `names.sh` can run from then on: options no topic names, and names in topics that are no option.
Files: `told/<those>.txt`.

## 3. Topics against the program, second half
As number 2, for figures, hair, armour, forge, weapons, guns, robots, vehicles, clips, acting, moving, physics, render, atmosphere, effects, show, checks, layout, perf. Leave the program of the first part to number 2.
Files: `told/<those>.txt`.

## 4. What wrong calls are answered
Agents learn from errors. For every family of calls (`call/*.c` but clay and cloth) write the 10 mistakes an agent makes most likely: a name nearly right, a number in centimetres or degrees where metres or shares are wanted, a list for a tuple, an option of a neighbour call, an option of the older words, a missing first argument, a solid where a part is wanted. Read what comes back as an agent would: does it name the line, what was wrong, and what to write instead? Mend those that do not. And those that are not refused but make nonsense silently (too fine, too thin, wholly outside, upside down): refuse or tell, but only what is surely wrong. Hold them in `tests/c_recipe/refused.txt` (`call/test.c refused`).
Files: `call/*.c` (not `clay.c`, not cloth's), `tests/c_recipe/refused.txt`.

## 5. Models from anywhere
Agents bring in .glb files from generators, scanners, shops and Blender. Run every model of Khronos' glTF-Sample-Assets (github.com/KhronosGroup/glTF-Sample-Assets, if you can reach it; else write files of each kind yourself) through `check`, `view`, `adopt` and `solid.file()`. Wanted: right, or refused with the reason; never silently wrong, never a crash, never gigabytes for a small file. Known suspicions: sparse accessors ignored; a texture that names a missing image taken as none; the probe unpacks all pictures at once; quantized and meshopt or Draco packed points; texture transforms; more than one UV set; vertex colours; negative scales; several scenes; skins. Each with a small file of your own in the tests. The Khronos files are not to be committed.
Files: `file/`, `probe/`, `glb` parts of `model/`; what lies in `adopt/` goes in your report.

## 6. Stuffs seen close
`tex.like(..)` and the stuffs of `stuff/` and `mats/`: draw each one on a sheet of its own (a ball, a flat, an edge, a worn corner) at 0.3 m distance, look at it, and compare with what the real thing looks like and with measured values (base colour, roughness, metal). Judges' words for cheap art: one cloudy mottle on every stuff; wear as one bright line round every edge; rust as camouflage; everything the same roughness; drawn-on lines; pattern of one size. Rank them all, worst first, mend the ten worst; the others stay byte for byte. Sheets before and after, small, in your report's folder.
Files: `stuff/`, `mats/`, `tex/` as far as those need it.

## 7. Creatures looked at
`f.human(kind=..)` as goblin, orc, ogre, troll, giant, dwarf, elf, and each `f.beast(..)`, from eight sides, bare and with fur, standing and in a clip. A known one: a jagged spike at the back of the goblin's neck. List what is wrong with a place and a picture, worst first, and mend it at the cause. Watch for: spikes, folds that cross, eyes, jaws and teeth, hands and feet, fur through the skin, joints in motion.
Begin on branch `art-c-bodies` instead (newer bodies). Files: `beast/`, `human/` (not `stand.c`), `hide/`, `groom/`.

## 8. Memory of big recipes
`recipes/robots.star` was seen at 6.7 GB, `dusk.star` at 3.3 to 4.0 GB where the Rust took 1.7. Measure the peak of each recipe in `recipes/` (build and export, one and four threads), find who holds what for how long, and let go of it sooner or make it smaller. Aim: half, no slower by more than 2 %, the same files.
Files: `place/`, `level/`, `make/` (not `asset.c`), `paint/`, `tex/`, `mech/`.

## 9. The service between calls
A layout is worked out anew by each call that asks of it: keep it while its recipe is the same. `folder_hold` waits without looking whether it was told to stop. Generators side by side write one `generate.log`. The numbering in `service/probed.c`, `built()`. "N more places" is too few over 400 groups. An export takes a manifest it cannot open for none. Then the whole of an agent's day: 200 calls (spec, build, view, query, check, a changed line, build ..) on one daemon: time of each, growth of memory, what is done twice; mend the worst three. Two agents at once on one folder, and a daemon that is killed in the middle: nothing lost, nothing half written.
Files: `service/`, `ask/`.

## 10. Rays and pictures
A ray with the largest float as its limit goes through the whole tree where nothing is met (`mesh/`, "Later" in PLAN.md): 340 us a ray in place of under one. A ray that steps on by a hair from each face stands still far from the middle. `view`: 21 views took 3.5 s, 2.7 s in the Rust. Agents look at a dozen pictures per asset and wait for each: make `view` and a finished close picture of a 60,000 triangle asset with 2048 pictures as quick as they can be on four threads, the same pixels.
Files: `mesh/`, `view/`, `tree/`, `ask/draw.c`.

## 11. The graphics card's part, looked at by Vulkan's own checker
Install Mesa's lavapipe (software Vulkan) and `VK_LAYER_KHRONOS_validation`. `RELAY_ART_GPU_CHECK=1` turns the layer on (PLAN.md, "Later"; `gpu/`). If lavapipe there can do ray queries, run `gpu/test.c`, a render and a bake through it, mend all the layer names, and compare the pictures with the processor's. If it cannot, say at once what is missing, and read `gpu/` against the specification: barriers, ends of lists, what is let go of while in use, limits asked for and not looked at, a lost device.
Files: `gpu/`.

## 12. Shaders without the Rust
The SPIR-V in `gpu/spirv/` is made by naga out of WGSL in `../src/render/gpu/wgsl`, in a Rust test. Write the shaders in GLSL, built by `glslc --target-env=vulkan1.3 -fshader-stage=compute` (package shaderc or glslc), kept beside its hash as now. PLAN.md, "Later", says what to mind. File by file, each held against the old one: the same numbers for the same inputs within last bits (lavapipe, if it can). The C keeps using the old SPIR-V until all are through; what is new lies in `gpu/glsl/`.
Files: `gpu/glsl/` (new), a build script there.

## 13, 14, 15. Fuzzing, long
`c/fuzz/run.sh <target> <seconds>`: each of your targets for an hour at least, the slow ones longer, several at once if there are cores. Each find is made small, understood, mended at the cause, and its file kept in `tests/fuzz/<target>/`. While they run, read the code behind them for what a fuzzer cannot reach: sums that wrap, sizes from a file believed, a list grown while a pointer into it is held. See how much of the code behind each target is reached (`-fprofile-instr-generate -fcoverage-mapping`), and give `fuzz/seeds.py` better beginnings where it stays outside.
- **13**: ask baked exr figure flat font glb hair json
- **14**: kept land lean left make model picture png
- **15**: probe recipe service star svg text whole
Files: `fuzz/`, `tests/fuzz/`, and the smallest mending wherever the fault is; a larger one in a file named under "Others are changing" goes in the report with its input file.

---

# Second batch
**Numbers 17 to 22 look at one kind of art each.** Make 12 different ones with the calls there are, as an agent would after reading the topic; draw each from several sides, near (0.3 to 0.5 m for what is held, 2 m for what is large) and bare (`overlay="clay"`). Judge as a strict lead artist of a AAA game would, against how the real thing looks: silhouette and proportions, middle-size form, detail that holds near by, stuffs that read as what they are, parts that could work, nothing floating, crossing or torn. List the faults, worst first; mend the ten worst at the cause, so that every such piece is better and not the one. Where a whole kind lacks something agents would ask for, add it if it is small. Sheets before and after, small, in `c/cloud/<number>/`. Recipes that change must be named in the report. Words for a topic go into the report, not the topic (2 and 3 hold those).

## 16. What other programs say of the exports
Export 60 recipes of every kind (recipes/ and c/answers/quoted.txt), for unreal and for godot, and give all to: Khronos' glTF validator, Godot 4 headless (import and open each scene), Blender headless or `bpy` (import), an FBX reader where there are .fbx files, an Alembic reader for the grooms. No error, no warning that means something, and what they read is what was meant: size, way up, names, bones, clips and their length, materials, LODs, collision, tangents. Mend what is not.
Files: `file/` (writing only; 5 has the reading), `godot/`, `make/figure.c` as far as needed.

## 17. Land, trees, rocks, covers
As above, for generators, covers, water, sky and places. Files: `world/` (land, rocks, trees), `place/` only what is wrong to look at (8 has its memory), `effect/` not.

## 18. Buildings, rooms, furniture
As above. Files: `world/` (houses, stonework, towers), `room/`, `roam/` not. If 17 runs too: it has rocks, land and trees, you have what masons and joiners make.

## 19. Weapons, armour, guns
As above, a gun with its moving parts in motion too. Files: `forge/`, `over/`, `mech/` (guns).

## 20. Robots and vehicles
As above, with their clips and wheels. Files: `mech/` (robots), `vehicle/`.

## 21. Movement
As above, for clips: idles, walk sets, turns, jumps, fights, grips, stairs, faces; for a tall, a short and a heavy body, and four beasts. Look at strips and films of frames. Watch feet that slide or sink, knees and elbows that snap, hands that miss what they hold, stiff spines, everything starting and ending at once, loops that jump. Numbers where they can be had (metres a planted foot slides). Files: `act/`, `motion/`, `reel/`, `rig/`.

## 22. Light, smoke, effects, finished pictures
As above, for render, atmosphere and effects: a product shot, a portrait, a night scene, glass, fog, fire, explosions as sheets, orbs and trails. Files: `render/`, `ask/` (not `draw.c`), `effect/`, `fx/`, `fluid/`.

## 23, 24, 25. A newcomer's day
You are an agent that never saw relay-art. Know only what `target/relay-art --local --root <your folder> spec` and its topics say: read no code, no PLAN.md, none of the recipes in the repository. Make the five things of your number, as good as you can, each until you would hand it to a strict art lead. After each write down, with the numbers of calls and minutes: what you looked for and did not find, what you misread, each error and whether it helped, what you did twice, what you wished to ask, where the picture did not show the fault, where you would rather have written your own code and why. Keep the recipes and one sheet of each. Only then, with the rest of your time, open the code and mend the three worst hindrances, if they lie outside "Others are changing" and outside the files of other numbers; else describe the mending. The report may be 60 lines here; it is what matters most.
- **23, props**: a worn leather satchel, a brass microscope, a chipped teapot with a pattern, a cordless drill, a carved wooden owl.
- **24, places**: a blacksmith's corner with its tools, a small shrine in a wood, a ship's cabin, a rooftop with pipes and tanks, a market stall under an awning.
- **25, characters**: a tired old fisherman, a girl in a raincoat, an armoured guard at rest, a draught horse with harness, a hooded thief climbing a wall.
