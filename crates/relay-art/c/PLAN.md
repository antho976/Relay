# relay-art in C: the plan and the rules

A test the user asked for (27 Dec 2026), to see whether the art tool is better off in C. The aim is a tool that is all C:
a change is built in about a second, with the same models, pictures and files as the Rust makes. The Rust stays the tool in use, on
`dev`, until the C does everything it does. Relay itself stays in Rust.

## How a part moves
1. The Rust is the answer key. A part is written in C, then both run on the same input and every bit of the result is compared:
   on what the real recipes and tests give it, and on made up input. "Nearly the same" is a bug until its cause is named here.
2. The C does what the Rust does, no more: no new features, no better ideas on the way. Ideas go in "Later" below.
3. A part is done when: the comparison is bit for bit; `c/check.sh <part>` is clean; it is no slower than the Rust; its
   `test.c` also gives it broken input. Then it is joined here, and the next one that needs it may start.
4. Its header is its contract: plain C, short, no Rust in mind. Parts are in layers and include only what is below them:
   the Rust's one big loop of 75 parts is not carried over. What a low part wants of a high one is handed to it.
5. Written in C by others already and well kept (ufbx, meshoptimizer, mikktspace, blake3, stb, miniz, libwebp, manifold): taken as it is,
   version and licence noted in `c/other/README.md`, not rewritten. Nothing is downloaded that is not on that list.

## The memory rules (base/safe.h)
- All memory of a call belongs to one `Mem` and goes with it at once. No malloc, realloc or free anywhere but base/safe.c.
- Lists know their length; `AT` checks each place, in the released build too. `place()` for a number that becomes a place.
- A list is grown by the `Mem` it began in: by another, or when it begins inside somebody else's memory (`(List){p, n, n}`), the program stops there (`mem_grow`).
  What one `Mem` holds goes to another by `mem_over`, never by hand.
  Under the address checker every `PUSH` asks that, not only one that finds no room left.
- A step that makes much on its way to little works in a `Mem` of its own and ends with `MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*why), ..)`: what the results reach
  goes over to `m`, where it stays as it lies, all else is freed. `MEM_SIFT` does it in the midst of long work. **The roots are all that outlives the step**: every
  thing handed back, reasons too, and in the midst every local that is still used. What an older list, not a root, points to in there is freed under it: hand such things back
  first, then PUSH them. (Whatever looks like a place in it is taken for one, so what is reached never goes by mistake.) `mem_most()` says the most that was held at once.
- One large list that a step is done with goes before the rest with `LET_GO(m, list)`; `mem_hand(to, from, list.p)` hands one on as it lies. A mesh nobody wants
  any more is cut and finished list by list (`mesh_triangulate_last`, `finish_last`), a layer whose list is already the mesh's own is given (`mesh_give`), and a
  tree is made over triangles where they lie (`bvh_wide_of` with `mesh_places`) instead of over a list of them. How much an ask takes and what holds it: `answers/peaks.py`.
- `X b = *a` has a's lists, not lists of its own as the Rust's `clone()` has: what is written into b's is written into a's, and a `PUSH` onto both
  puts two things in one place. No checker sees it. What is going to be changed is copied whole first (`member_clip`, `mesh_copy`), or its list set
  to nothing and made anew; one more thing on a list that may be shared goes on with `ADDED`. One element put in a list twice is one list twice too.
  A test that makes b from a looks whether a is as it was (roam/test.c, `apart`).
- What deletes files deletes by the names it gives itself, never all there is in a folder: somebody named that folder, and their own files may lie in it.
- What comes from outside (a file, a recipe, a request) is checked before anything is made of it. File readers get random files.
- A mistake in a recipe or a file is an answer with its reason, never a crash. `give_up` is for what cannot be.
- A saved file is written beside the old one, read back and checked, and only then takes its place.
- No order left to the compiler: one change of a thing per statement; no two calls that change something among one call's arguments
  (gcc and clang differ there; it bit us once). No reading of memory as another type but through memcpy. No global state that changes, but
  for the threads of base/safe.c.
- C has one name for one thing in the whole program: what others see is called `word_rest`, no two parts share a first word, the rest is `static`
  (`names.sh`, part of check.sh; two parts both had a `room`, and only linking them together told).
- Threads only through `share`, each piece writing only its own; the result is the same on one thread and on many.
  A piece may share out work of its own: whoever is free helps with what was opened last. So a job never counts on its inner work being one thread's, and
  who waits for the last pieces does only what those shared out: hold no lock over a `share` whose pieces ask for it.
- Every part passes: two compilers with warnings as errors, gcc's analyzer, the address, unwritten, undefined and thread checkers, and spoilt input.

## Numbers
`-ffp-contract=off`, no fast-math; float stays float (`1.f`), sums in the Rust's order, `least`/`most`/`within` for min, max and clamp (what
Rust does with a NaN; of 0 and -0 the second of the two, which Rust leaves open and rustc 1.100 does), Rust's saturating casts through helpers. sin, exp and the like are the system's, as the Rust's are.

What every part shares is in `base/vec.h` (points, triangles, plain lists, V3 with the short names, D3 with a d before them, `Xf`,
`rank` for Rust's `total_cmp`, `whole` for its `as i64`) and `base/sort.h`. Where the order a Rust sort leaves is part of the answer its
steps are carried over: `select_nth_unstable_by` is (mesh/winding.c), as it is in core 1.100; a newer Rust may change it.
A list that is written byte by byte in a hot loop: take the lists into locals first, or all of them are read again after each byte.
- Of what comes from outside, only what the Rust's `compiler_builtins` has as well can be hidden by linking both into one program (against.sh): `cbrt ceil floor trunc round rint fma fmod sqrt fmin fmax`, each also with f.
  All else (sin, pow, exp, hypot, log1p ..) is glibc's in both programs. Held against each other by numbers on 27 Dec, the C's by dlsym: every float there is for the roundings, `cbrtf` and `sincosf` beside
  `sinf` and `cosf`; 20 million each, odd ones among them, for the doubles; a million `%.*f`, `%.*e` and `strtod`. Only `cbrt` differed, and `fmin`/`fmax` of the two zeros and of a signalling NaN: names.sh finds those by name.
  A `%f` writes nan where the Rust writes NaN: numbers from a recipe are refused before that. `qsort` keeps no order of equals: whatever is sorted here is told apart by its whole key, or its equals are the same.

## The order
Waves follow each other without waiting for a word; what the user is asked is only whether it goes to `dev`.

| Wave | Parts | State |
|---|---|---|
| 1 | base; mesh; star (the recipe language); file (JSON, .glb, PNG); tex-base; the cloth's fall | done, gate passed 27 Dec |
| 2 | props: solids, models, ornament, all of the textures, the recipe and what it calls; vehicles and fluids beside them, as they lean on little | done, gate passed 27 Dec: every asset of props from its recipe to its files by the C alone, byte for byte (tests/c_whole.rs), whole recipes clean under the address and the unwritten checker |
| 3 | pictures: render, fx, effects, review's looking | the path tracer, fx and effects are in; asks and review at work |
| 4 | bodies: rig, cloth, groom, hide, forge, motion | skeletons, human bodies, beasts, forge and cloth are in; movement, what is worn, hair, a recipe's figures at work |
| 5 | worlds, places, physics, mechanisms; checks, service, daemon, mcp; the graphics card | worlds and rooms, physics and mechanisms, the tool round it at work; the graphics card draws |
| 6 | the whole tool against the whole tool: every recipe, every test; then the switch, on the user's word | |

## Comparing (against.sh, key/)
`c/against.sh <part>` runs tests/c_<part>.rs on a Rust built once with everything in it public (`key/make.sh`, from the tag relay-art-rust, into target/key; KEY= another place): seconds, no cargo. Private
functions and fields can be called from the test. The Rust's sources are never changed for a comparison.
What a test hands the C are copies of its structs, and a copy that is behind is a write or a read past somebody's memory, or a test that says nothing. So before a test that was built anew runs,
`c/sizes.sh <part>` holds every `#[repr(C)]` struct of it against the C's own by size and by where each number and pointer lies, down through what they point to, and refuses it when one differs.
It reads both sides out of what the compilers leave for a debugger. A struct no function of the test is called with says whose copy it is: `// c: HideNail`, `// c: Op.halves` (`, its head`: only ever
seen through the C's pointer; `, and more`: the test's own words lie behind it). Not seen by it: two of one sort and size that changed places; what is hidden behind a `*const c_void`; the order of an enum.

## When there is no Rust to hold it against
The Rust finds wrong results; memory bugs are found without it, and all of that stays:
1. **Every change**: check.sh (address, unwritten memory, undefined arithmetic, threads, two compilers, analyzer, spoilt input), before it is joined.
2. **Every night or before a release**: libFuzzer on all that reads from outside (recipes, .glb, PNG, JSON, .stl, .fbx, .exr, fonts, requests, kept files), its finds kept as tests for good:
   `c/fuzz/run.sh all 600`, one process, about seven hours for all (AT_ONCE=4: two), CHECK=unset and CHECK=threads under the other checkers, CHECK=quick for what makes whole things (mine, acts, drawn), ON=2 goes on past a find and tells each once (finds.sh); now and then
   `c/fuzz/faults.sh` (a full disk, no memory, killed, a spoilt shelf), `faults.sh storm`, `faults.sh vary 3600 at=4` (whole recipes changed by dice), `reach.sh` (what is never reached); tests/fuzz/<target>/ is played again by `check.sh fuzz`;
   every recipe of the repository, whole, under the address and the unwritten checker.
3. **The tool in use is guarded too** (art/build.sh does it since 28 Dec; whole programs 0 to 8 % slower, the same bytes; ART_PLAIN=1 without): `AT` always; `-ftrivial-auto-var-init=zero -D_FORTIFY_SOURCE=3
   -fstack-protector-strong -fsanitize=bounds,null,integer-divide-by-zero,object-size -fsanitize-trap=all`. A place outside a list then stops the job, it does not write over something else.
4. **A stop costs one call**: each runs in a process of its own (service/guard.h); the one that holds the sockets says what happened, keeps the recipe that did it as a test, and goes on. Files are only ever replaced whole (saving, file/save.c).
5. **Every bug found becomes a test** that fails without its mending, and if it is a kind, a rule here or a line in check.sh.
6. **Answers kept** (c/answers/answers.py for whole recipes and files, ANSWERS=write|hold for beside.py's asks): before the switch the Rust's answers for every recipe and test are written down (hashes, and the numbers for small ones), so later changes are still held against them. The last Rust stays in git under a tag and can always be built. Exact answers hold only with the C library's maths they were written with: `answers/libm.sh` says whether it is that, `answers/two.sh` holds two programs against each other where it is not (SWITCH.md, What CI can judge).
What planted bugs showed (27 Dec): reading a freed list and reading leftovers in a list used again are caught by the checkers only, not by the guards in use: hence 1 and 2 are never skipped, and all memory of a call goes at once.

## State
| Part | Rust lines | C | Compared | Checks | Speed |
|---|---|---|---|---|---|
| cloth: the fall, layers, contact | 1,240 | cloth/ | 213 real falls, bit for bit | clean | 79 to 86 % of the Rust's time |
| clothes: patterns, fits, how they are laid, hung, worn, sewn, trimmed, let out, and how they sway | 9,800 | cloth/ | 31 garments let fall on a body and laid on four, 36 sewn in folds on four, 25 cloths on things, 17 garments with some 110 trims each and rows, straps, ribbons (17.6 million faces), sway (1.7 million places): bit for bit | clean | on a busy PC, whole garments: 74 to 109 % of the Rust's time at one thread, 87 to 126 % at eight; sewn 52 %, sway 84 % |
| dress: what is worn and moves with a body: weights, clothes cut from the skin and their creases, pressed under one another, belts, what swings, plates that fit, their lames and straps, what shoes and gloves share, hands in a lap, shapes and faces that go, tears, linings, thinner ones | 6,900 | dress/ | 24 outfits on 4 bodies pressed (21 million values), 20 garments from the skin, 7 sets of things that swing in clips, 3 suits put on and moved, 66 plates with straps bare and over clothes, 3 bodies mended: bit for bit | clean | whole garments 90 %, creases 36 %, swing 46 to 57 %, armour 68 %, on a busy PC |
| what a recipe says of clothes: `cloth.*`, rows, ribbons, frills, `tex.suit`, straps, shoes, gloves | 1,130 | call/ | 27,384 wrong uses of 64 calls, 12,648 garments, 96 recipes, 4,257 quoted: the same recipe, or the same words and place | clean | not measured |
| tex-base: noise, fields, block compression, tone | 2,625 | tex/ | 144 million numbers, 85 files, 212,000 blocks, bit for bit | clean | noise 16 to 95 %, blocks 20 to 30 % |
| file: JSON, PNG, .glb, saving | 950, and what is used of serde_json, png and fdeflate | file/, other/miniz | 160,000 texts, 120,000 pictures, 81,000 .glb files (made up and spoilt) and the repository's own, bit for bit; small PNGs the same pixels, not always the same bytes | clean; ten minutes of libFuzzer a reader (`file/fuzz.sh`) | JSON read 27 %, .glb 65 to 75 %, PNG 95 to 103 % of the Rust's time |
| mesh: points and faces, weld, triangles, edges, report, winding, the four trees | 2,870, and 1,080 of earcutr | mesh/, base/vec, base/sort | 862 meshes of the recipes (14.5 million faces), and made up ones: 24 million answers, bit for bit | clean | weld 53 to 88 %, trees 63 to 107 %, nearest 92 to 106 %, rays 80 to 89 %, wide rays 97 to 111 % |
| star: the recipe language | crates starlark, starlark_syntax | star/ | 96 recipes (stand-ins for the tool's calls), 1,214 small programs, 200,000 made or spoilt: the same but for what tests/c_star.rs names and counts | clean | saint.star 79 %, sculpt.star 106 % (0.1 ms), the other 16 recipes less than the Rust, a loop-heavy program 111 % |
| paint: textures' machinery: UV layout and packing, baking, painting, what is kept, files, tiles, pictures of models | 5,300 of src/tex, src/shelf.rs and src/cache.rs as far as they need it | paint/ | layouts of 2.5 million faces, 32 whole ways through with every file (.png, .dds), 184 tiles, 872 pictures of models, the disk with 163 spoilt files, bit for bit | clean | whole sets of textures.star and world.star, one thread 57 and 44 %, eight 65 and 71 %; tangents 32 %, tiles 24 to 60 %, layouts 103 % (a busy machine), pictures of models 60 %; small models the first time 41 to 51 % on eight threads |
| mats: the ready materials, the words for a stuff, checks of pictures | 2,400: src/tex/mats, words, check, rig/graft/paint.rs | mats/ | 6,829 materials, 1,009 words, 53,651 findings, word for word | clean | 4.4 us a material, 76 % |
| stuff: the special surfaces: grain, scans, boards, bricks, seams, leaves, water, ready grounds and stuffs, covers, faces, persons' and beasts' coats, hides, skins' marks, ornament; a recipe's coats to what paints | 5,607 | stuff/, other/webp | fine tiles, scans, leaves, 105,688 coats of beasts, 22,442 of persons, 5.3 million numbers of skins, 1,673 panels; whole pictures of the recipes, every ready stuff, 10 ornaments, 79 tiles, 4 beasts, 3 persons, each painted anew with other colours and heights: bit for bit | clean | whole pictures, one thread and six: recipes 58 and 57 %, ready stuffs 76 and 62 %, ornament 56 and 64 %, persons 57 and 72 % of the Rust's time |
| recipe, call: what a recipe says, and what it can call (starlib, star_physics, _solid, _model, _tex, _vehicle, _room, _world; `eval`; the cache's keys) | 7,280, and what they use of world, tex, room, vehicle | recipe/, call/, other/blake3 | the finished recipe, settled and not, as `{:?}`, as JSON and its keys: 68 of the repository's 96 recipes (21 want the rest of Figure, 7 tex.cover), 3,741 quoted or made ones, 52 written for it; 94,935 wrong uses the same words and place | clean | one thread about 70 % of the Rust's time; eight 107 % at best on a busy machine (81 to 243 %): to be read again on a quiet one |
| solid: shapes, solids cut and joined, bevels, fewer triangles, hulls, sculpting, what broke, burst or was spilled | 4,775, and what is reached of manifold-rust (69,000) | solid/, other/meshoptimizer | 925 of the 2,923 shapes of the recipes, all 24 sculptings among them (the others have cloth, bodies or models in them, which are not of this part); made up: 20,000 cuts and bevels, 3,000 shops of bodies, 6,000 grids, 6,000 steps, 4,000 thinnings, 292 sculptings, 600 hulls, 1,500 models that were read, 6,000 broken, burst or spilled: bit for bit | clean | one thread 43 to 108 % of the Rust's time (sculptings 74 %), eight threads 43 to 108 % (sculptings 70 %); a cut of twice 5,000 triangles into 575,000 69 % |
| vehicle: nine kinds drawn, wrecked, made into meshes, painted, their clips; delaunay (the crate delaunator, and what it takes of robust) | 5,088, and the crates | vehicle/, delaunay/ | 21 million triangles, 6,277 meshes, 25 million letters of layers, clips and settled recipes, 610,195 triangles of strewn points, bit for bit | clean | 64 % of the Rust's time |
| sums: what a maker's own Python asks of millions of places: noise, cells, strokes, outlines, ellipsoids, one field flowing into another (strokes and balls round only where two meet at an angle: sums.c, bends; relay_art.py does the same for two functions), the nearest of many points, and relief: strokes of a given width, height and section laid on, grown out of or cut into a form, one over another (ra.carve lays them on the skin and says how high each lies on those before it). A library in the program, which `door sums` writes out and door/relay_art.py loads; an answer hangs on the place alone, to the bit | 930 | sums/ | nothing in the Rust: against the plain formulas in sums/test.c | clean | none |
| craze: how a thin layer that shrinks cracks, on any mesh: one crack after another, each where the pull is first more than the layer bears, across that pull, until it ends on an older one or the pull is spent; a crack takes the pull away across itself over two and a half thicknesses, which is all that makes the right angles and the spacing. `m.crackle` (door/relay_art.py) strews the places, asks (door/cracks.c), and says by pixel how far, how wide, how old, which plate, how far the rim has lifted, what has fallen (sums_cracks). Connected pieces of skin go to threads, a single one does not: 1.7 s for 50,000 places. Weak: curved-over (120 degree) nets of mud wetted many times are not worked out; layers are thin against the mesh. `m.touched`, beside it, is python alone: what touches, what a finger reaches, where water runs and lies | 560 | craze/ | real ones as the literature has them: ends at a right angle to within 7 degrees for half and 26 for nine in ten, 3.5 thicknesses apart, twice as thick twice as far; 95 of 100 junctions are a T, of a net of cells 39 to 48; how much the sizes differ does not tell the two apart (.57 both) | clean | |
| turns: what happens when a part moves: one stiff body led past another through up to 20,000 steps, where it first comes into it, where deepest, on which steps, how near it comes, whether it reaches it. What was filled at the start is no news (a pin in its hole). `ra.works` (door/relay_art.py) puts parts on pins and slides, asks, draws the poses, and writes a bone for each: bones, for `ue_model` joins still meshes into one and their own places go. The bodies are taken as they are, stiff; between two places of a skin, about 1/600 of the whole apart, and for sheets of no thickness, nothing is known | 260 | turns/, door/turned.c | nothing in the Rust: against a pencil in turns/test.c, and six crossbows by eye | clean | a lever past a stock of 110,000 triangles, 140 degrees: 2 s; two balls of 170,000, one wholly through the other: 8 s |
| fluid: moving air, what stands in its way, smoke, fire's film | 2,300 | fluid/ | the air at every step (262 million numbers), 60 small plumes and 2 as large as they are, each at 3 to 23 of its steps (516 million), walls, films, on one thread and on eight, bit for bit | clean | of the Rust's time, the PC busy: smoke on one thread 55 to 72 %, on eight 72 to 78 %; fire's film 43 to 52 % and 62 to 104 % |
| effect: sheets of frames for a game | 600 | effect/ | 30 sheets, 151 million bytes of pixels, every file alike to the byte; what a shader reads of ten kinds | clean | one thread 40 to 58 % of the Rust's time, eight 35 % (one sheet of dust) |
| orn: ornament for a border, a field, a rank's plates, openwork | 1,757 | orn/ | 527 panels of the recipes and made up ones: 3,117 million numbers, bit for bit | clean | one thread 86 to 106 % of the Rust's time, eight mostly 54 to 95 % |
| model: twenty steps on bodies (copies, sweeps, rope, wrap, fuse, mend ..), letters and drawn paths, finishing (normals, dirt, hulls), tangents, .glb and .stl read | 3,770; the crates bevy_mikktspace (1,000) and of ttf-parser what a letter needs | model/ | **347 assets of the recipes made, joined and finished by the C: 2,260 million numbers**, 4,000 made up steps, 2,500 bodies finished, tangents of 48 assets and 4,000 made up ones, 20,000 .glb and 6,000 .stl (whole and spoilt), fonts and paths: bit for bit | clean | steps 15 to 90 % on one thread, finishing 39 to 66 % (one of three 130 % in pieces), eight threads 18 to 83 %; tangents 34 % |
| rig: skeletons, skins and clips: poses, normals, two skeletons matched, a clip onto another body, what rests, parts, put on a body, feet and size | 2,189 of src/rig, and of motion.rs what measures | rig/ | the figures and clips of acting, physics and robots.star, made up ones: 2.1 million answers (each a point, a skin or a pose), bit for bit | clean | of the Rust's time, the PC busy, one thread and six: the skin in 60 poses 77 and 74 %, with its normals 29 and 21 %, a clip onto a body 44 and 49 % |
| human: people: flesh, muscle, fat, the skin's net, head, face, eyes, teeth, lids, hair, hands, feet, what grows, what moves, the seam at a neck | 10,681 of src/rig/human, grow.rs, neck.rs, `add_eyes` | human/ | 70 whole people of all ten kinds (60 million answers), 45 bodies below the head, 80 laid with flesh, 40 heads (1,500 once), 36 that cannot be (16 refused, in the same words), all 7 people of the 18 .star files and the 47 different ones quoted in sources and tests, through figure, finish and morphs, bit for bit | clean | of the Rust's time, the PC busy, the least of 8 to 20 readings by turns, both on six threads: toon 82 %, troll 57 %, orc 80 %, ogre 69 %; on one: toon 68 %, troll 72 %, orc 59 % (least of 3); human, child, elf, dwarf, goblin, giant 60 to 97 % (once each, before the last quickening) |
| forge: weapons, guns, fittings, boards, lamps, dials, straps and wires, what is fastened and carried, helmets, hats, sheet metal and its light makes, what lies loose; and what a recipe calls of it, on a figure too | 13,003, and 1,660 of src/star_*.rs | forge/, call/forge, arms, guns, worn, figure | every weapon, gun and fitting of the repository's recipes, 4,000 made up of every kind with every word, 2,462 ties and fastenings, 480 hats, 277 helmets, 3,000 sheets and their light makes, 1,200 things looked over for what lies loose; every coat, bone, clip and box; the calls: 4,500 good uses and 41,000 wrong ones (a recipe with a figure in it up to where it is settled): bit for bit | clean | the PC busy: one thread 35 to 92 % of the Rust's time, a rifle with a scope 120 % (cuts of solid/); eight 26 to 85 % |
| hide, graft, beast: a skin's lines, veins, scars, spots, stains and drawings; horns, maws, eyes and crusts put on a body; the twelve kinds of beast, their hides, coats, what is strewn on them, their flight; `f.skin`, `ink`, `stain`, `maw`, `eye`, `crust`, `horn`, `fat`, `forge.beast`, a beast's looks | 9,670: src/hide, rig/graft, rig/beast but for motion.rs's strides, star_beast, star_flesh | hide/, graft/, beast/, call/flesh, beast, lists | every kind of mark, stain and drawing at places all over three bodies (1,663 million numbers on one of them alone), 72 graftings on six bodies, 72 beasts whole with sliders at random and 480 plans and heads, hides asked and strewn on for all twelve (93 million), 600 flights, 74,500 calls good and wrong; marked skins and beasts' coats as whole pictures, bit for bit | clean | of the Rust's time, the PC busy: marks 55 to 62 % on one core, 50 to 118 % on many; grafts 73 %; beasts 86 % and 94 % |
| render: the picture maker: samples, eyes, lights and many lamps, moods, skies and clouds, .exr and .hdr, materials, surfaces, scenes, crowds, paths, kept light, metering, cleaning and printing, hair by the strand, the air of a wide view, a thing put down | 9,700 | render/ | the inner steps on random input, and whole pictures on one thread and on eight: every mood, light, sky, air and effect (91 pictures), 60 made up scenes, and saint (Mist), rooms (Chairs, Corner), brook, dusk of the recipes at 64 x 36: some 900 million numbers, bit for bit, clang (gcc without the recipes) | clean | of the Rust's time: rays 75 to 76 % on one thread, 60 to 73 % on eight; kept light 70 to 80 % and 70 to 114 %; cleaning 75 to 91 % and 75 to 101 %; an eye's sky 36 to 44 %, on eight 47 to 113 %; hair made ready 69 and 94 %, its rays 81 and 95 % |
| fx: the effects of a picture and what a game gets of them; of render the air, covers, water, flames, a sky told to an engine | 8,245 (with the parts for the graphics card, which are not here) | fx/, render/volume, cover, water, flame, opts, aloft; effect/read, keep | 46 effects of the repository and some hundreds made up, by every number and 1.8 million rays; films and pictures by the byte; 24 airs, 457 covers, 305 waters, 600 skies told, 550 million numbers of kept smoke | clean | of the Rust's time, the PC busy: effects made 42 to 47 % on one thread, 45 to 49 % on eight; the air lit 54 to 78 %; covers and water not read |
| over, talk, reel, judge, flex: what lies over a body (panels, cords, covers, rings of mail, straps), what is seen of it, comes through, crosses, hangs or is broken, and what to write instead; faces that speak, feel, look and live; strips of a clip's frames; what is wrong with a rig and a clip, a recipe by its shape alone, a clip of a file taken; what lies under clothes and is never seen, the shapes clothes take where a body bends far | 5,650 of src/rig: panel, cover, rings, look, poke, cross, pend, advice, broken, face, film, check, names, hide, flex, motion's measuring, act's `soon` and `take` | over/, talk/, reel/, judge/, flex/ | same to the bit: 497,762 of panels and cords, 668,676 of straps, 96,930 of mail's rings, 2,757,124 of looks, 47,069 of covers, 6,932,624 of what is broken, 4,150 crossings; a face's 20,000 sounds, 741 acts, 450 lives; 5,000 words for a sight and 2,082,939 pixels of strips; `rig`, `film` and `convert` (service/figure.c, moves.c): some 500 calls and the files they write beside the Rust, of nine figures as files and out of their recipe, spoilt files and wrong uses; 693 figures, 207 clips, 108 tracks, 1,008 clips taken, 656 names, 360 figures told of; 38,956 faces never seen, 1,022,633 moves of shapes | all clean | on two threads a clip judged 39 % of the Rust's time, strips 64 %, faces never seen 76 %, shapes 76 % |
| adopt: a model no recipe made, its form mended, its look found again by marks, light painted in found (new, no Rust before it) | none | adopt/, stuff/adopted, service/adopt | adopt/test.c | clean | - |
| fine: tiles of threads, grain and the maker's own pictures laid at true size on any .glb, lines of stitches, what is told of a weave too large or askew (new, no Rust before it) | none | fine/, service/fine | fine/test.c, fuzz fine | clean | - |
| caught: what the light does not catch in a model's own pictures: cracks, grain and chips only in the colour, strokes of wear strewn as by dice; `look` and `eye` tell it (new, no Rust before it) | none | caught/, eye/ | caught/test.c, fuzz caught; the bounds and what is not told: caught/tell.c | clean | - |
| world, room, place: trees, plants, rocks, land, water, kits, houses, Gothic, castles, ruins, props; furniture and rooms in four styles with their stuffs; places: what lies where, its sun, what is told, what an engine gets | 18,554 (src/world, src/place, star_place.rs) | world/, room/, place/, call/place.c | every shape the recipes ask of them and some 8,700 made up ones (2,500 million numbers), 5,040 stuffs, 99,000 wrong uses of calls, 6 places of the recipes and 227 made up ones (570,000 things put), one sky's files, bit for bit | clean | one thread, on a busy PC: land 93 % of the Rust's time, trees 46 %, the rest 36 to 62 %; places 72 to 105 %. Eight threads (two runs): land 58 and 66 %, trees 28 %, rocks 49 %, water 55 %. A castle on a rock was not told apart from the rock, which the Rust hands in |
| tree, told, built, check, query, godot, service: JSON that is changed; the texts an agent reads; a finished asset with all that is said of it; checks and a project's rules; questions; what goes to Godot; the calls (build, check, query, where, export, diff, show, spec, stats, now), the daemon, MCP, the command line, each call in a process of its own | 5,900: src/check, accept, query, asked, now, jobs, threads, spec, start, show, godot, service, daemon, mcp, main | tree/, told/, built/, check/, query/, godot/, service/, art/main.c | 180 calls of every kind (114 refused in the same words), 12,000 wrong ones (10,198 refused; links, `..`, absolute paths, write roots), 31 exports and 35 shown pages with 3,735 files, every call on 27 recipes and 2,512 files; 4,017 whole and spoilt lines at both daemons, 138 command lines, MCP, how a daemon ends (service/beside.sh): alike but for times; view, render, effect, grain, film of an effect, a diff's picture, review, match, brief, snap and more questions: 156 asks answered and refused alike straight and again through a daemon, their pictures byte for byte, and 17 calls whose pictures go by MCP; 39 texts of 180,000 letters; 30,000 spoilt art.toml | clean | see below |
| gpu: the same pictures by the graphics card: Vulkan, memory, trees, programs, what a scene is as lists, all passes | 3,092 of src/render/gpu, and wgpu; the 6,097 of WGSL stay as they are, made into SPIR-V beforehand | gpu/, other/vulkan (headers) | on this PC's card, C against Rust: the 259 pictures of tests/gpu.rs, their lists byte for byte (1,592 million words); 129 asked for as people ask: every light, mood, sky and effect, films, 8 recipes, no time left; 465 made-up scenes: each bit the same, but for the last bits of a shadow's share and of a relief, now and then (below). As whole programs with a daemon each (`service/beside.sh card`): every light, mood, sky, air, smoke and effect, films, sheets, relief, crop, meter, what is kept and for whom, 240 in a row, two at once, one who leaves, told to end in the middle; and pictures of rooms, brook, dawn, dusk (RUST_THREADS=1), street, valley, wood, home, textures, sculpt, modelling, physics and validate (CARD_RECIPES), and saint's figure, one program after the other. The lists of covers, water, fine tiles, air, hair and 319 effects that the C makes itself against the Rust's: 1,190 million numbers | clean, on a card that is not there (test.c); the real one only draws two plain pictures there | over the 259, the PC busy: 71 and 82 % of the Rust's time (clang), 80 % (gcc); tiny made-up pictures once 130 % |
| make, flat, art: a recipe into its files, outlines cut and grown, the program | build.rs, gltf.rs, what props need of engine.rs, mem.rs, cache.rs | make/, flat/, art/ | home, textures, sculpt, modelling (5 of 6 assets), 23 made to try every way, 273 single calls: every .glb and picture byte for byte; ten makings on eight threads the same | clean; 149 files of whole recipes made under the address and the unwritten checker, the same files | of the Rust's time, two threads each, busy PC: home 79 %, textures 39 %, sculpt 62 % |
| ask, view, review: an ask into a finished picture (what it says, the camera, things put down, effects, smoke, what is drawn early), views and films, sheets of effects on disk; a review's looking: subjects cut out, two pictures told apart, bodies seen, measured and found fault with, the match with its search for the camera, snapshots, briefs, verdicts; `art render`, `view`, `effect` | 4,660 of src/render, view.rs, video.rs and effect/sheet.rs; 5,470 of src/review; the crates jpeg-decoder and image as far as a picture is read | ask/, view/, review/, art/ | asks: 76,332 read alike and 73,668 refused in the same words; whole pictures and .exr of ten recipes, every option, every sky, 21 kinds of things, byte for byte; 224 JPEG files; views 21, review: 31 subjects, 65 pictures of bodies, 13 kinds of faults, 989 questions, 47 matches, 26 verdicts, 24 snapshots, 27 briefs, with every file they leave; bodies with bones (review/bones.c): whole programs side by side, service/beside.py weighed, weighed_bodies, weighed_real and reached | clean | recipes' pictures 36 to 102 % of the Rust's time, seeing a body 28 %, faults 50 %, a match as the Rust, views 130 % |
| motion, act, roam: how a figure stands, walks, turns, runs, limps, flies; hands, holds, things taken; acts, blows, falls, beasts' acts; down and up, stairs, ladders, ledges, ropes, water, air; a clip as its recipe tells it; the set of f.locomotion() | about 19,000 | motion/, act/, roam/ | 60 clips of acting.star and 12 of the robots; some thousands made up, on 15 bodies: every act, gait, roam and step, every bone and frame, bit for bit, by clang and by gcc; seven planted errors caught, three of them by the wide runs alone | clean | acting.star's 60 clips: one thread 67 % of the Rust's time, eight 54 % |
| groom: hair and fur: styles, how it grows, combs, lies, hangs, strands in a pose, strips, coats and their pictures, .abc files, rows that swing, what is known again; its calls | 6,926: src/groom, src/star_groom.rs | groom/, call/hair.c | every kind on a head, 97 made up on twelve people, fur on beasts, 17 of the repository's on its own bodies: 1,240 million numbers; strips with their pictures and files byte for byte, 1,110 million more, 6,000 calls, right and wrong ones, word for word | clean | work of all processors, four heads of hair of 70,000 to 97,000 strands, one thread and eight: growing 32 to 42 %, strands 75 to 85 %, strips and pictures 48 to 81 %, file 56 to 77 % of the Rust's; most memory (the Rust's): long 206 MB (230), afro 307 (296), braids 260 (245), crop 147 (169) |
| shoe: shoes, boots and sandals, high heels and how a body stands in them | 2,591: src/rig/shoe | shoe/ | 12 kinds on 10 bodies, 103 made up, 39 pairs of shoes and gloves the repository asks for: 75 million numbers, bit for bit | clean | work: 99 to 103 % of the Rust's, at one thread and at eight |
| glove: gloves, gauntlets, mittens | 1,029: src/rig/glove.rs | glove/ | 5 kinds on 10 bodies, 96 made up: 39 million numbers, bit for bit | clean | work: 70 % at one thread, 43 % at eight |
| physics: what falls, hangs, meets and lies: shapes, the ground, touches, joints, blows, what breaks, chains, ragdolls, a body of a figure, sims as clips, things let fall in a place, what a thing answers | 5,137 | physics/ | 12 worlds step by step on one thread and three, every touch, joint and blow at every step (up to 330 steps, 48,760 touches); 404,546 turns, 48,750 pairs of shapes, 29 grounds, 216 things, 37 clips let go (1,992 frames), 11 sims, 9 hung things, 7 levels, bit for bit | clean but for others' files | one thread mostly 30 to 92 % of the Rust's time, eight 13 to 111 %, the PC very busy |
| mech: drones, spiders, humanoids and walkers: built, painted, moved, their rams and hoses, their boxes; `f.robot`, `clip.robot`, `forge.robot` | 3,667 | mech/, call/robot | 74 robots (2.5 million points, 16,005 meshes), 336 clips and 192 laid (20,979 frames), 444 paints (28 million letters), 84 recipes of them and 2,101 with something wrong in them, word for word | clean but for others' files | built 26 to 90 %, a clip 63 to 114 % |
| level: a recipe's place with what falls on it, kept between calls; an eye in a place, pictures of places; what an export writes of places, lands and effects; what a clip's stage shows round a figure; a review's camera and lines; hair kept on the disk | 1,700: engine.rs `level`, service.rs `scene` and its export, render/stand.rs, around.rs, review/trace.rs without its figure, groom/near.rs | level/, make/whole.c, groom/disk.c, and places in ask/ | 88 made-up places with falls, 21 small and wrong ones; 3,000 cameras' asks, 1,500 cameras from pins, 2,483 lines; 1,323 things round clips; 5.9 million answers of kept hair; whole programs: pictures of six recipes at 160x90 and 12 asks of a made-up place, exports of street, wood, dusk, valley, dawn, rooms, brook and world byte for byte (1,278 files, 3.1 GB, but for dusk's land: "Left to chance") | clean but for others' files | pictures of places 0.9 to 3.7 times the Rust's time on a full PC, exports 1.1 to 2.3 times: below |
| figure: a person, beast, robot or anything with bones: what a recipe says of one; made of all that is in the parts above, worn, armoured, haired, painted, moved, its sparser versions and files; .glb and .fbx read, .glb written | 4,840: star_figure, _human, _act, _roam, _lines, _panel, rig/glb, fbx, make, the figures of engine.rs | call/figure, person, panel, garb, seams, beast, acts, roams, clip; fig/; make/figure, forged; other/ufbx | the calls: 19,139 wrong uses of a clip and those of a figure, 4,256 quoted recipes, 96 whole ones, the same words and places; files: 12,240 made and spoilt, 4,001 of others; whole figures: over 100 quoted in the tests, 12 of recipes/ and 19 written for it, every file byte for byte; since then dressed ones: swinging, belted, tucked in boots, over high heels, painted under plates, a hat, `high=`, pictures beside the file, and one in memory as it stands or in one clip (the manifest is not written; the quoted ones were not all run again after the last changes) | clean: c/fig and c/call | a person in mail and plate, painted, once each on a crowded PC: 68 % of the Rust's time on one thread, 65 % on eight; to be read again on a quiet one |
| shown and what joined the parts: figures in pictures, by their files too; pictures of places; review/trace over a figure; places and figures in build, export, check, rig, film; how the cloth of an asset fell | src/render/calls.rs, trace.rs, around.rs, filed.rs and the rest of service.rs | shown/, service/figure, whole, body, moves, cloth/told.h; art/outside.sh | whole programs side by side, build and both exports byte for byte: 15 recipes and 232 quoted ones; 1,027 asks of service/beside.py | clean | exports of a figure after a build make it again |
| photo, sight: new here, no Rust before them. photo: a thing beside its photographs, each camera found (Gauss-Newton on both outlines, along the valley of tilt by what lies within), kept in `.relay-art/cameras.json`, where the outline is off and the move that mends it. sight: `view` of any file: each picture, layout, stretch, density, turned faces, close to a place, as a game shows it; and a model on the photograph it is made after (sight/traced.c), made as a draft of its form alone (make/draft.c: `Makers.look`, `Makers.close`), without a build or pictures; clay has a light of its own (review/see_clay.c), set by what is seen and with no cast shadows | none | photo/, sight/ | their own tests: cameras of made-up pictures found within 4 degrees, a box whose layout and turned faces are known | see the commit | a match 1.3 s of processor time with its camera kept, 3 finding it (Rust's way 7 to 10); a sheet of looks 0.3 to 0.9 s, of 59,000 triangles; a clay of 1,300 strokes on its photograph 1.8 s, close up 6 to 17 |
| hairs: new here, no Rust before it: the real hairs beside a .glb (`<name>_Groom.abc`, `.json`) read back and drawn by `view`, `look` and `render` in place of the strips the list names (`hair="strips"`, `cards` show those), by the path tracer in the light and the camera of review/see; at a moment of a clip each hair is carried stiff by the skin its root stands on, by bones and face shapes alike, and turned by the corners' normals as Unreal's binding `Skinning` does (hairs/carry.c: by the triangle's own way out an elbow was whole here and bald there); `view` says where a bend makes them sink under the skin, sends more than one in fifty through flesh or draws their skin out over three times. `render`'s kept answers know the two files | none | hairs/ | its own tests: what groom_curves writes comes back, 6,000 spoilt files, one picture on one thread and on three, hairs on a skin turned, drawn out and lifted at a corner to 2e-6 m; beside Unreal 5.9 at the same moments of a clip, a furred body and a beast; held to Cycles' picture of the same .abc in the same light, three kittens and a beast: mean brightness within 9 of 255 (one back 16), a pixel off by 6 to 19 where strips are off by 11 to 54 | address, unwritten, threads: clean | 300,000 to 520,000 hairs at 620 pixels: 3 to 5 s on the card, 18 to 51 s on three threads; at a moment of a clip 1.2 to 3 s on the card |

Where mesh is not the Rust, on purpose: a mesh with places that are not there is refused by `mesh_wrong` (the Rust stops at it); a face of
five corners or more whose corners are no numbers is cut as a fan (the Rust's cutter stops); a point as far off as cells can be
counted has none beside it (the Rust's weld stops, or wraps round); a face of no corners stays as it is when turned over (the Rust gives it one). No hash map's order shows in what relay-mesh makes: it has none. A NaN is a NaN, whichever.

Where stuff is not the Rust, on purpose: ornament, strokes and what is strewn on a beast are kept with the painting they were found for, not for
the whole program (the Rust keeps 192 MB of ornament); pictures of leaves are drawn anew each time they are asked for; all scans a painting asks for
are unpacked before its first pixel, by all its threads.

Where paint is not the Rust, on purpose: kept files are in a format of the C's own, under other names, so neither reads the other's, and they are
written at once and not by a thread beside; a mesh that is not of triangles, a size outside 1 to 32768 and a packing of what is no number are refused with a reason (the
Rust stops); an edge so long that its rim covers over 2^26 cells is no rim, nor is one drawn in a layout's picture; stopping is told by a flag; sets are painted one after
another, each with all threads. Not here: `Maps::put` (pictures inside a .glb), waiting
for memory another call uses (src/mem.rs), and src/jobs.rs (the service's).

Where recipe and call are not the Rust, on purpose: a name or word with a NUL in it (`"M\x00a"`) ends there, so two such materials are one;
`solid.text` and `solid.svg` refuse it as the Rust does; a loop that never ends is told at the statement the C is at (star's own count, not the
Rust's bytecode); of several names equally near a misspelt one, "did you mean" takes the first in the order of the table (the Rust's comes
from a hash table's). What a call asks of paints, rooms,
fonts and the like is handed in (`CallHelp` in call/call.h); where a test of call/ by itself leaves one out, the recipe ends with "not in C yet: " and the call's name. When stuff/ is here, `stuff_like` answers one of those, and
`water_settle` and `stuff_settle` take the place of `water` and `made_of` in call/settle.c, which are the same rules written twice.

Where dress is not the Rust, on purpose: a sheet with nothing free to swing, a clip without a frame, a plate without `along` and a place with degrees where nobody
reads such are told in words; an empty sheet is creased to an empty one (the Rust goes on for ever); a point past the layer `worn` is no cloth and a loop of one
frame is not divided by nothing (girth.c); lap_calm on fewer than two frames does nothing. What a call kept for the next (`Kept`, the keys, the disk) is left out, and how
long a thing took (`ms`); plates are made one after another. A cloth laid by a function that is of more points than there is room for is refused in words, where the
Rust takes all the memory there is. Handed in: `NearAsk` (starlib::nearest), `PlaceAsk` (a place with degrees), `TearLook` (which faces show), `LevelAsk` (the ground of
a clip), `MendAsk` (rig/flex.rs `flexed`, rig/hide.rs `never`). `raised` of fitted/mod.rs is c/fig's `fig_raised`; `lies_as` only shares memory, so there is none. `hoop_` is how far round (girth.rs), as girth_ is c/forge's.

Where cloth is not the Rust, on purpose: a piece of more than four million points, or longer than 10 km, lengths of sewn cloth over 20 m, no points,
tiers or size, are refused with a reason (the Rust runs out of memory or stops); a waist whose places are no numbers ends (the Rust may turn for
good); a row or a sheet that has nothing to go by says so. Nothing is kept in memory or on disk (the Rust's blake3 keys): what is handed back has
what the Rust's has when it comes from there. Two faults of the Rust are mended here alone: a shirt's own placket buttons
were read as triangles before they were cut into them and came out scrambled (`plainly` in trim.rs), and a skirt's hem was never levelled, as `land`
asked the wrong body for its height (mod.rs). Handed in: where a name is on a body and a spot of a recipe (`ClothAsk`), the lines cloth is sewn along
and the frill's garment (`ClothSewing`: star_lines.rs, star_panel.rs), a row's solid as a mesh, a strap's leather with its buckle (`ClothMake.strap`: forge/join.rs).
Not here: what the recipe calls (star_cloth, _sew, _suit, _fitted), which want a figure in call/, and src/rig's dress and harness.
What is kept free between two legs never goes up into the body, whichever few faces it has there (`under_side`): the Rust cuts the body's underside away and lays
trousers within it; and further than 4 mm in (the Rust: 20) a place is in a body only where all of it goes round it, not by its nearest face alone. Cloth the last touches leave
more than 2 mm in what it lies on goes back there to how it fell, where that clears it (`cloth_put_back`).

Where vehicle is not the Rust, on purpose: the last three made are not kept (whoever calls keeps them); `f.vehicle` and `forge.vehicle` belong to
call/. Handed in: fewer triangles (`solid_fewer`) and the ready materials with their grain (`VehicleMats`). delaunay: points of 1e75 and
more, or none, give no triangles, and sides are turned over n*n + 1000 times at most: with such points the crate stops or goes on for good.

Where fluid is not the Rust, on purpose: a cloud handed over is there only until the call for it is done (`cloud_copy` keeps it); what was made
before is asked of a `PlumeKeep` (cache, shelf and blake3 are handed in); `Walls.key`, which nothing reads, is not made; a box of air is 512
cells a side at most (the Rust stops at such rows too). effect: `Ask::read` waits for render's ask, `op_effect` for the service and the film
writer; an ask out of its limits is refused in words. A NaN there is passed over, where the Rust's place for it is 0.

Where solid is not the Rust, on purpose: solids are cut by a port of the crate manifold-rust, not by the C++ Manifold it was itself ported
from (the crate's notes tell of places where the two do not give the same triangles). Where the crate or the Rust stops, or never comes
back, there is an answer: a cut that comes to a place that is not there, a body with a place that is no number or all gone before the last step (sculpting it: "nothing is
left of it"), something to burst so large that a length squared is no number any more, a shape with no point, no step or no side. A net's
area and room are summed one after another (the Rust's sum is by threads, and differs in the last bits of a double before it is made a
float). `net_thin` cuts a mesh that is not all triangles into them first. What other parts make or know is handed in: `Makers` in solid.h
(cloth, bodies, openwork, models, files that were read) and `SculptNeeds.numbers` in sculpt.h (the paint's fields at a net's points).

Where orn is not the Rust, on purpose: a panel with a number that is none, or endless, is refused; openwork's strips are laid before its
points are made one, which takes them along; of two sewn seams as near as each other the first is taken. Handed in: `Thin`, fewer triangles.

Where model is not the Rust, on purpose. Refused in words, where the Rust stops or never comes back: sections of different lengths in one
sweep, a thread of more turns than there is room for, wrap() of or on what has no measure, greeble() with a size of 0 or less, text that is
no UTF-8, a chain along no path. A .glb with a corner past its own surface's points, or more things than bytes, is "out of range" (the Rust
stops, or takes another surface's point). Of fonts only single files with a cmap of format 4 are read (both of ours). The faces round an
.stl's point are summed in the file's order (the Rust's sort leaves like ones in any order: where more than twenty corners meet, a last bit
may differ; held against the Rust with its sort made steady). Letters no screen shows stand in a message as they are. A mesh that is not all
triangles, or has a place that is no number, has (1, 0, 0, 1) for its tangents; a grid of leaves over 1e9 cells is left out.
Handed in: `Flatwork` (outlines grown, cut and sliced: the crate's CrossSection), `ModelNeeds.other` (what world, forge, vehicle and
figures make), `SculptNeeds.numbers`, the fonts' bytes, and `Hollows`, the memory of what is shut in, which the caller opens and closes.
Rust's `atanh` is `0.5 * log1p(2x / (1 - x))`, not C's: whoever ports one writes it so.

Where forge is not the Rust, on purpose: a ring too small to have a line is left out (the Rust stops there), and so is what the crate earcutr
falls over in a nameplate's letters. Handed in: how letters are written (`ForgeNeeds.written`; c/forge/write.c does it with model/), the head a
hat or a helmet is made for and its points, what a tie or a fastening is on, a robot's stuffs (`ForgeRobotLike`). c/call/figure.c is as much of a
Figure as the forge needs; a human's height and hair, and `forge.robot`, wait for what makes those. Names: `smith_..` is sheet metal, as
`sheet_..` is paint's, `spare_..` a light make, `wick_..` a lamp.

Where rig and human are not the Rust, on purpose: a sole with nothing on it is empty; `moved_onto` refuses a clip of more frames than 2^24 (fps 0);
`rind_count` sums one after another (the Rust's sum is by threads); a skin of no triangles, or in too many blocks, stops. The head everyone is made
from (`HeadLore`, by `skull_lore`) is made once by the caller and handed to all; that the last bodies made are kept, in memory or on the disk, is
the caller's too. The nearest triangle in stand.c is looked for four at a time, by the same sums in the same order of boxes. human/beside.h is
all of rig and human for a file that has the other parts too: after stuff/said.h or make/all.h, with RigWords, RigClip .. for what others name so. Not here: hand, palm, elbow and feet (motion/).

Where render is not the Rust, on purpose: the tables of shine and of linear light, and the sky's grain, are made by whoever draws and handed
in (`SceneTables`, `SkyGrain`), where the Rust makes them once for a program; after `shoot_develop` a film no longer has the lists its cleaning
went by. A .hdr whose header is parted by other than ASCII white space, or that leaves no rows, is refused; an .exr's message tells 160 bytes
of its channels at most, and no more room is made for a block than its bytes can hold. An unknown name of a mood's step or a sky is `false`
(the Rust stops, or takes the first). `aloft_picture` wants an even width (the Rust writes a broken file of an odd one, which nobody asks for).
Handed in: the air (`SceneAir`: volume.h has it), what glows (`SceneGlows`), a flame as a lamp (`LampFire`), a set's fine tiles (fine.h joins
stuff/grain.h), a hull for a thing put down (`RestHull`), `Stop` in place of jobs::go_on. All of it is joined in ask/ (thing.c, draw.c, made.c), which
also reads moods, skies, airs, JPEG and WebP.

Where ask, view and review are not the Rust, on purpose: nothing is kept from one call to the next (keep.rs, the cut references and the seen bodies of
a review). A broken PNG, JPEG or WebP is refused in words of the C's
own; of spoilt JPEGs the Rust mends about half (a stretch it cannot read is grey) where the C refuses them, and a progressive one spoilt within its
numbers, yet readable, may differ in its pixels. Letters that are not ASCII stay in the names of files as they are, and in the capitals of a sheet. Where
the Rust stops there is an answer: a trail on a thing with one place, a match so narrow that its numbers find no room, a match kept with an empty
`other`. A recipe's figure lies on the shelf from one call to the next, as the Rust's does (`make_figure_all`). How large a body is painted for a small picture goes by names the Rust has stand-ins for at that
moment, so `dense=` does not count there for most of what is put on it; in the C it counts. Handed in: whoever makes a recipe's bodies (`SnapMaker`, `BriefMaker`, `MatchMaker`), a review's findings of a check.

Where fx is not the Rust, on purpose: what is kept on the shelf goes by the C's own words for it, so neither reads the other's files, and it is
kept picture by picture (the Rust keeps a whole effect's facts.json too). Not here: `Service::effect_named` and `effect_look` (the service's),
what goes to the graphics card, mod.rs's text for the reader. Still to be joined, by whoever writes draw.rs: `FxGlows` to the `SceneGlows` of
render/scene.h (FxCharred to Charred, FxPin to V3[2]).

Where level is not the Rust, on purpose: `art build` writes what an export says of lands, effects, places and scenes to level.json, as the manifest is the
service's; hair kept on the disk has a format of its own; the key of a kept level is made of the spans in the recipe too, so a moved line lays it again.
**A test beside the Rust shares the Rust's own maths.** Rust's library has a `cbrt` (rounded right) of its own, and in one program with it the C's `cbrt` is
that one. The program art took glibc's, a last bit off now and then, and a heap of seven crates fell otherwise. base/vec.h has `cube_root` now, and `cbrt` means it.
Of what else the C alone takes from glibc all is exact (floor, round, fma, fmod ..): `nm -D` of both programs, compared, says so. Hold the *programs* against each other too.

**What stops a call** (service/guard.h, guard.c, guard_in.c). One process holds the sockets and the list of calls, and reads nothing of what goes by: a line and an answer are files in memory that it
hands on. Others, started by it (this program again, `art asks ..`), each answer *one call at a time* and stay for the next with all they kept; the one that had this recipe last is asked first. Why this and not one
process with many calls in it: whatever ends one is then surely the fault of the call it had, so nobody else's has to be started again, and nothing has to be guessed. What it costs: the same recipe asked twice at the
same moment is made twice, unless the shelf has it. Whoever asked is told which call it was, at what, by what it ended; `<cache>/stopped/<when>-<process>.txt` has the ask, the build, the signal and where it was as
`addr2line` reads it, with the recipe beside it, the last twenty. What is written is flushed to the drive before it
gets its name, and the names before a manifest speaks of them: a power cut leaves the old file or the new one, whole (`service/flushed.py <program> <recipe>` sees to it with strace). A client that goes away, a `stop`, the end of the daemon: the process is told, and ended if it is not done in 2 s. `--local` and `mcp` are the same with one
process. When memory is short those that wait go first. One that has had no ask for 100 s gives back all it kept, for the shelf has it, and between two asks what is over 2 GB, or over half of one when the machine has less than 3 GB left. A lock beside the socket (`<socket>.lock`) is held by the one daemon that serves there. One whose program was replaced, or that a folder told to stop while others wait, shuts its door at once: what it was asked it answers, whoever comes next starts the new one. A call waits for memory by what it, or its recipe's build, took before; only one that nobody has seen counts as 2.4 GB. The other shapes that were thought of: a process per asset (as it was: what a call does besides, a view, a figure, a check, still ended the daemon), and a process per
call that ends with it (nothing kept, so the same view twice takes as long twice).
**The graphics card** is one process's at a time (a lock on a file they share, gpu/card.c), and which had it last is asked first for the next picture. One that is to end lets go of it first and has 12 s for that;
one that falls gives what the card is at .4 s, for a program taken from under it is a fault of the desktop's too. How often it was lost all of them know: twice, and it is left alone.
**The same under the checkers**: `art/build.sh --checked <program>`, then `RELAY_ART_CHECKED=1` before any call of that program: a daemon of its own whose calls are answered by `<program>-checked`, with the address and
undefined checkers; what they say comes in the answer and the .txt. `art/build.sh --trials` is one that stops where it is told to (service/trial.h), for `beside.sh falls`.
**Files**: whole or not there. What is written lies beside its place under a name with the process's number, and is moved in; an export's old files go only once the new manifest is there; what a dead process left half
written is taken away by its number: when it ends, when the daemon ends, and when the next one begins, should that have been killed too. `service/pair.py <program> 40` kills a daemon with two agents at it sixty times and looks; `service/day.py` times an agent's day, `service/days.py <program> <out> <hours>` has six agents at one daemon for hours, with kills, stops, a program that is replaced and a clock that is turned if told to, and looks whether all that is asked twice is the same.

Where the service is not the Rust, on purpose: the above, and an id of more than 64 KB is refused. Nothing the Rust answers is refused as
not in C yet: the words that are still there are said only where a part is tested without what is handed in to it (each place says why). Figures and a level are made
one after another, and let go of when the call is over (service/body.c). A draft of a figure takes what lies whole on the shelf, or else its body, and is then none, as the Rust's and like the Rust's it wears what its clothes were given for its clips when one of this body was last made whole, by whatever clips
that was, and is painted as large as that was painted (kinds "mended", "mends", "mark" and "size" on the shelf, fig/ask.h). So one that stands is not taken whole while there is such. (The Rust writes that down only where it took 250 ms, and a daemon of it remembers
the last in any case, even that one that stands was given nothing: its answer after a finished picture of one that stands is another with a daemon than with `--local`. Here it is always that of `--local`.) A prop's draft is painted at 1024 at most, unless it was laid out whole before, in whatever colours: then over the pictures it has, however large (`make_sized`, make/kept.c; the Rust notes that only of what took 250 ms, here of all that a draft would paint smaller). Where neither lies there all its cloth falls coarser. (The Rust falls anew only the garment that was changed and those over it, and a material of what is worn that is only called otherwise makes no body anew there, rig/names.rs: such a draft has finer cloth than here, until the next finished one.) view, render, effect, grain,
match, review, brief, snap and a diff's picture are joined in service/join.c, pictures.c and judge.c: a render's `scene_mb` and key are the C's own. A finished asset is kept whole, not its parts (`stats`: `parts` are zeros), and `cached` is said of
one from the disk too when it is painted or breaks. A request is one line of at most 256 MB, a file 2 GB (the Rust has no end); a `root` or a path with a zero in it is refused. A kept asset whose part numbers go past a million is taken for spoilt and made anew. A date in an
art.toml that is no date is told of in fewer words. A daemon that is started is always this very program (the Rust looks for `relay-art` beside it first). `now`'s file, the socket's place and rights, `stop`, idling and a
new build in the program's place are as they were. A picture goes with MCP's answer, at most 2048 a side.

Where gpu is not the Rust, on purpose: it asks Vulkan 1.3 itself (libvulkan.so.1, opened with dlopen), so a driver older than that is "there is no
graphics card"; what wgpu saw to is in vk.c: lists begin as noughts, a barrier stands before every step, sizes are held to the card's, no wait
is longer than 20 s. A list is always known by what is in it (the Rust remembers where one lay, too, which is only faster). It does not say
"waits for the graphics card" while it waits. The programs a driver made are kept where `gpu_keep_in` says, in a format of the C's own. Told no,
where the Rust goes on or stops: a picture of no size, samples that come to no end. A hook nobody opened is a no in words, and the processor
draws. **Other last bits, now and then**: of all a film holds only `shade` (a shadow's share on a floor that catches it) and the relief are at
times apart by their last bits, for a few scenes of some runs, from lists that are the same to the byte. For the
shade it is the Rust that is odd: in all nine cases looked into the C gave what both give in ten other runs, and the Rust once changed in the middle of a run.
Whose relief is odd was not caught. Where only a solid box throws the shadow no tree can bring that about, only the sums of the program: so the
driver is taken to have more than one machine code for a program and to change them by itself (inferred, not seen; programs made afresh did not show it in 6 runs).
tests/c_gpu lets these two be 1e-5 apart, counts and tells it. As whole programs (`service/beside.sh card`) a PNG may then have a few numbers one step off.
The same few numbers of a picture in the mood crypt change from one drawing to the next in both programs alike; what in it does that was not looked into.
The programs themselves are GLSL, gpu/glsl, made by its build.sh into gpu/glsl/spirv (`build.sh check` holds them to their sources). Handed in: all lists of gpu.h; gpu/told.h, fx.h (`fx_told`) and far.h
(`far_told`) make them of what the C has, hair with `hair_combs`. ask/card.c asks for a picture by it (nothing else does,
as in the Rust); why the processor drew instead stands in `drawn_by`, in the Rust's words. `service_rest` calls `gpu_rest` before a daemon ends, and `stop` tells what it said.

Where world, room and place are not the Rust, on purpose: how steep a land is is summed in two halves, as the Rust does on one thread (its sum over
threads differs in the last bits); a room's piece of a size of 0 or less, or over 1,000 m, an age or fill outside 0 to 1 and an `open` that is
no number are refused; so is a ruin that says of fewer things than it has whether they are brittle (the Rust stops). The last lands and castles are
remembered in a `WorldKept` which the caller opens and closes. Handed in: `WorldNeeds.thinned` (what ivy climbs, a castle stands on, a ruin was:
c/model's), and to `stead_lay` the meshes of what is put and the sky as it was read. For the whole tool: `stead_help(CallHelp *)` answers
rooms, skies and places for a recipe's calls, and `room_grow` is `ModelNeeds.other` for all of world and room.

Where hide, graft and beast are not the Rust, on purpose: marks on a skin are printed as their key (the Rust prints all of them); graft_add on a
figure that is not of triangles stops; more than 2^32 marks on a skin stop. As in the Rust, a mark as wide as a hand among fine ones is held by
millions of boxes, some gigabytes: worth a limit (Later). Handed in: a head's face (`HideFace`), what a human() body has (`HidePerson`), places
on bones (`PlaceAsk`), letters and paths (`HidePen`), and to the calls a figure with its human and places (`FleshOf`). A flight's bones
(`FlightGear`: motion/wings.c's `Gear`) and how a leg is bent (limb_bend) are handed in too. A flight that goes on from a clip of no frames begins
one (the Rust stops). Not here: the rest of motion.rs, which is motion/wings.c; the methods of Figure that end in these calls (src/star_figure.rs). hide.h and beast.h each have a `HideLine`, beast.h and
paint/bake.h a `Spot`: not to be read by one file.

Where make is not the Rust, on purpose: whole finished assets are kept on the shelf (the Rust keeps their parts and meshes); a few messages name another
equally near word; `render` in a recipe is not checked until ask/ is joined.
A disk that is full, a folder that may not be written in: the file's name and the reason, and only whole files are left.

Where motion, act and roam are not the Rust, on purpose: a clip of over a million frames is refused (the Rust asks for all the memory there is); a hand
asked to hold by the name of a material on a mesh that names none finds nothing (the Rust stops); a trunk of over 40 bones is refused; an event's length is never
below zero; a move told on no numbers goes on (the Rust's clamp stops); a clip that is refused half way may be left less changed. The mean way of a mesh's
faces is added up by one thread (the Rust's sum of 4,096 triangles or more is by threads, and so not always the same itself).
Sines of constants: the Rust's compiler works them out itself, and rightly rounded, where glibc's sinf is a last bit off (half of 26, 38, 44 and 85 degrees among
others): roam/ledge.c has such as numbers. Whoever writes `turn_by(axis, <a number>)` and sees a last bit differ looks there first.
Handed in: `MadeHelp`, `LapAsk` (roam/roam.h). What was left of src/rig (pend, motion's measuring, check, names, `soon`, `take`) is over/ and judge/.

Where over, talk, reel and judge are not the Rust, on purpose: how often a thing that hangs or a poke is tried ends at a number of its own; a face blinks 100,000 times
in a clip at most, and a looped clip shorter than its look ahead goes round (the Rust stops); a clip of no frames is drawn as the figure stands (the Rust stops).
What two moments of a clip leave of a garment is added up in their order (`flex_shapes`); the Rust adds in the order of a hash map, not always the same itself.
Handed in: the figure without its hair (`Figure::unhaired`) to broken_*, seem_*, judge_clip and judge_figure; names near a misspelt one (`NearAsk`); what a cloth's fall
said (`judge_figure`); the figures of files (`JudgeFiles`); the body `judge_bare` asks for (fig/) and its clips (`made_clip`), of which `judge_soon` says what is told at once.
The seam at a neck is human/seam.c's; what starts ffmpeg is view/film.c's. src/rig/calls.rs, whose `rig`, `film` and `convert` put these together, is
service/figure.c (what is answered) and service/moves.c (where a recipe's figure comes from). On purpose there: a figure of a file is read anew for each
call (the Rust keeps four of them in memory); a recipe's comes from the shelf.

Where groom, shoe and glove are not the Rust, on purpose: nothing made is kept from one call to the next; the ground hair grows on (`GrowthGround`, by
`skull_lore`) and a pair already measured are the caller's to keep. What hair is known again by (`near.h`) is the same keys, but the words that go into one,
the version and the recipe as JSON, are handed in, and what of it lies on the disk (`near::read`, `Grown::write`) is for the part that keeps things there.
The lists of a figure that strips and bones are put on (`groom_cards_onto`, `groom_swayed_onto`) grow in place: they lie in the `Mem` that is given and no
other figure shares them. Handed in: a beast's hide (`GroomHide`), fewer triangles of a skin (`GroomCardsWith.fewer`), how rows fall (`GroomFall`), a
figure's paint as one colour (`GroomPaint`), the number of a material (`FittedSlot`). A strand's own colours: `groom_places`, then tone_at, then `groom_painted`.
groom/look.h and groom/maps.h stand by themselves: render's and paint's headers cannot be read beside rig's.

Where physics and mech are not the Rust, on purpose: skin of a figure at places that are no numbers gives a small ball, and a broken thing with a piece of no
size is refused in words (the Rust stops at both); a thing let fall where there is nothing under it but other things is lost at once (the Rust feels for the ground for ever); a robot's clip of over a million frames is refused (the Rust asks for all the memory there is); the last four robots
built are not kept: whoever calls keeps the `MechBuilt`, so a clip asked by itself builds the robot again. Handed in: the letters of a number (`ForgeNeeds.written`); the assets of a
recipe, a maker of links, what each stuff is and the way to a figure's skin (`PhShop`, `NearAsk`, `LevelAsk`). Whoever makes meshes sends a `FORGED_THING_ROBOT` to `mech_make`
(c/forge does not make it), calls `mech_rams` on each finished clip, and puts `mech_collision` in the manifest; `mech_SPEC` and `phys_SPEC` are for art_spec.

Where figure is not the Rust, on purpose: where the Rust stops at a file or a recipe it is refused in words; two clips of one name with fewer face
shapes than the body give 0 for the rest; an event of a file that lasts less than nothing lasts nothing; names end at a NUL; which of two mistakes in a
clip is told first may differ (`act::soon`); what to write instead (`fix`) is not carried for a shape too thin and for physics; marks on a skin are known
by the whole figure's recipe, so they are found again more often; what hangs on a figure is built for each figure anew. Not in C yet, and refused
as such: hair in the colours of a beast's paint.
In the Rust (src/rig/make.rs, where `pressed` is laid on what `cloth::detailed` makes) an inner `i` hides the outer one, so a painted garment's fine make is
pressed by the thickness of the first part of the figure; here by its own.
Cloth and the bodies it falls on are made once a recipe and kept to its end (fig/cloths.h), one asker at a time: the Rust keeps six bodies and lets two
be made at once. Of a figure whose cloth fails the first garment in the recipe's order is told.

## Left to chance in the Rust
- src/world/land.rs, `mesh`: how steep a land is is a sum of floats over threads, so how finely crags are cut may differ between two runs: dusk's land has 357,183 points or 357,185.
  The C has what one thread gives.
  So a difference of whole programs is tried again with RELAY_ART_THREADS=1 (THREADS=1 for service/beside.sh; the Rust does not heed RAYON_NUM_THREADS) before a mistake
  is looked for in the C. The Rust's other sums cut among threads: rig/motion.rs `around`, rig/human/skin.rs `count`, two in sculpt/net.rs.
- src/rig/glove.rs, `keep`: where an edge of the leather touches itself, which way its ring goes on is the last of a `HashSet`'s, so another from one run to the next (a fingerless
  glove on a giant: 6,798 or 6,830 points, about half of the times each). The C keeps every edge there, and each ring is closed and whole. tests/c_shoe/both.rs asks the Rust again, and says so.
  A comparison that fails one time and not the next: make it a dozen times on each side first, and look for a hash map gone through in its own order.

## Memory, before and after (27 Dec)
Most held at once, in MB: what lies in memory and what the PC had put on its disk (swap) together, looked at all the time; memory alone says too little on a full PC. Pictures:
`--local render`, 2 samples, by the processor, one reading each. Where the C could make it before, the picture or file is the same as before.

| | C before | C now | the Rust | |
|---|---|---|---|---|
| street, its picture | 7,594 | 4,396 | 4,076 | the same picture |
| dawn | 11,673 | 5,331 | 5,755 | the same picture |
| dusk | 9,405 | 4,413 | 4,307 | 89 of 1,440,000 points differ, by 4 of 255 at most: not looked into; its land is one of those left to chance in the Rust (above) |
| wood | 11,544 | 4,520 | 5,979 | the same picture |
| valley | stopped at a limit of 9 GB | 5,540 | 6,406 | the same picture |
| saint, its picture Mist | over 10 GB | 3,663 | 4,506 | the same picture |
| saint, built | stopped at 9 GB | 4,185 | 4,942 | the 7 models the same |
| all sorts at once (m1) | 1,397 | 593 | refused by its own checks | |
| an officer in uniform (w4) | 2,402 | 756 | refused by its own checks: 528 till then | |
| a person, painted (p1) | 768 | 351 | refused by its own checks: 282 till then | |
| shoes, gloves, a clip (clad) | 580 | 352 | 175 | twice the Rust, and still to be looked into |
| a bare human(), built (28 Dec) | 453 | 212 | 210 | the same files |
| flesh.star, built (28 Dec) | 2,466 | 1,191 | 2,089 | the same files; the marks on a skin are put in their boxes slab by slab |
| physics.star, built (28 Dec) | 411 | 257 | 250 | the same files |

Where it went: a figure kept all that its steps made on the way till it was done; a place built its assets for the level and once more for its picture, and a scene kept trees, files and
unpacked pictures it was done with. Now a step has a `Mem` of its own and hands out what its result reaches (`MEM_KEEP`, `MEM_SIFT`). c/fig/test.c `held` makes a figure in plates under a
limit: 199 MB of ours, 348 when only the body's own steps (c/human `mould_stand`, `rind_even`, the cuts of `whole_make`) keep what they worked with, the limit 270.

## Speed, before and after (28 Dec, art-c-fast)
Every recipe of the repository and an agent's small prop, each call a process of its own, four threads, new caches for each recipe: thousand million instructions, and for the building
seconds of processor time too; the last column is the most MB any of its calls held. Read with `scripts/perf/art-table.py` (6bcd6cfda, for any x86-64, against this branch, for AVX-512), on
a busy PC, one reading each: instructions are sure to a hundredth or so, seconds are a hint. All together 34,006 to 22,195, which is 65 %, and 3,340 to 2,426 s.

| | build | built again | a picture | export | build, s | most MB |
|---|---|---|---|---|---|---|
| small | 137 to 80 | 0.06 to 0.04 | 32 to 27 |  | 12 to 8.6 | 1,138 to 1,389 |
| acting | 745 to 387 | 2.0 to 0.08 |  | 63 to 52 | 72 to 37 | 247 to 457 |
| brook | 526 to 350 | 97 to 7.9 | 380 to 231 | 303 to 168 | 47 to 36 | 2,025 to 2,069 |
| dawn | 1,061 to 746 | 107 to 31 | 339 to 207 | 276 to 162 | 102 to 81 | 4,615 to 4,761 |
| dusk | 1,020 to 702 | 103 to 22 | 330 to 203 | 402 to 254 | 96 to 72 | 3,583 to 2,774 |
| flesh | 1,677 to 1,103 | 1.8 to 1.7 |  | 20 to 17 | 159 to 120 | 1,664 to 1,717 |
| home | 3.3 to 2.6 | 3.3 to 0.7 |  | 3.3 to 0.5 | 0.3 to 0.3 | 72 to 94 |
| modelling | 185 to 136 | 1.3 to 0.4 |  | 1.3 to 0.4 | 16 to 12 | 573 to 772 |
| physics | 217 to 113 | 58 to 39 |  | 63 to 45 | 20 to 12 | 252 to 482 |
| robots | 3,757 to 2,141 | 15 to 13 |  | 67 to 59 | 331 to 212 | 2,958 to 2,849 |
| rooms | 5,342 to 3,190 | 152 to 176 | 24 to 18 | 4.6 to 2.9 | 459 to 305 | 2,753 to 2,588 |
| saint | 5,170 to 3,790 | 19 to 18 | 196 to 172 | 168 to 135 | 503 to 395 | 3,843 to 2,748 |
| sculpt | 4,091 to 2,869 | 3.0 to 1.8 |  | 3.0 to 1.8 | 402 to 297 | 3,742 to 2,871 |
| street | 343 to 218 | 41 to 7.8 | 453 to 364 | 556 to 402 | 35 to 22 | 3,976 to 3,864 |
| textures | 549 to 351 | 0.2 to 0.1 |  | 1.1 to 0.9 | 47 to 32 | 1,250 to 1,396 |
| validate | 139 to 56 | 1.5 to 2.6 |  | 2.0 to 3.0 | 14 to 6.2 | 220 to 349 |
| valley | 1,261 to 905 | 258 to 118 | 569 to 363 | 404 to 224 | 129 to 97 | 4,842 to 4,736 |
| wood | 556 to 390 | 125 to 37 | 618 to 455 | 206 to 102 | 62 to 48 | 5,094 to 5,097 |
| world | 684 to 500 | 10 to 3.9 |  | 50 to 4.8 | 64 to 48 | 2,079 to 1,452 |

- What is on the disk hangs on how long it took to make (`SHELF_WORTH`), so on how busy the PC was: "built again" and "export" are partly chance. validate's 2.6 for 1.5: by turns on one
  PC it is 2.9 for 3.9. rooms' 176 for 152: read again 93, and by turns 2.9 for 7.5. Why a first build of rooms at times leaves so much to do again is not proven; its things come near
  the folder's 4 GB, past which the oldest go.
- Small calls hold up to 230 MB more: large blocks wait for a next use (base/safe.c, 256 MB at most). A daemon gives them back once it has nothing to do.
- The small prop's build by what it is built for: any x86-64 97, `FOR=v3` (AVX2) 84, `FOR=v4` (AVX-512) 80. art/build.sh takes what the processor it runs on has; all three give the same 544 answers.
  A program for a newer processor than it is started on says so and ends (126). One that is to go to other PCs is built with FOR=any.

Where it went: a lattice's places (mesh/close.c), rays that go together (mesh/bunch.c) and noise (tex/layers.h, tex/broad.c) are worked out eight or sixteen at a time; the scattered points of a
cell are kept from one place to the next; a cover's tile is by table and on all threads; blur goes down strips; a bite looks only where it can reach; a finished asset's report lies on the shelf with it
(kind "whole"), a raised land and a cover's mean colours by themselves ("land", "mean"). Each of these gives the bits of the one by one: the tests of mesh/, tex/ and base/ ask both ways.
Of a picture: what no triangle reaches has no rays (render/blank), the cleaning goes by 8 or 16 pixels (render/tidy), walks under a skin ask the few triangles round them (mesh/nook.c); a draft has
4 rays where all is plain and quiet, 8 on what is rough and 16 elsewhere (render/shoot.c, `borders`). A form that took long ("form"), a cover's small tile and what a crowd shares ("crowd") lie on the shelf for the next look. Read c/cloud/65.md.
Under the checkers no block waits for a next user, so that they see what is used after it was given back; `MEM_WAITS` (base/test.c) puts that part itself under them.

## What a small change costs (30 Dec, art-c-cloud-64)
`c/answers/edits.py cost <program> <out.json>` changes thirty recipes in five ways (a colour, one number of the paint, one of a part, one of a clip, one more part), each after the
whole was made once, and reads the seconds of the build and of a picture after it; `edits.py same <program> [recipes]` makes many random changes one after the other on one shelf, and each of
them whole from nothing beside it, and holds every file and every word of the two against each other (SEED=, MANY=). Numbers: cloud/64.md.

Kept by what they are made of, never by a name or a place in the recipe (fig/ask.h `had_known`, `keep_known`: what took 100 ms or more):
- "hide", "stain", "ink": the marks on a skin, by the skin's points and what was asked of them. They lie on the disk without the boxes that find them
  (`HideGrid`, hide/marks.c), which were most of it: those are made by all threads just before pixels are painted (`Above.ready`, `Marked.ready`), or when a place first asks, and not at all
  for a clip or a picture. The price: a paint number on such a skin takes 5.5 s where it took 5.0.
- "seen": which faces of a body are seen from outside in any of its clips. "thinner": a figure's sparser versions, by skin, bones, poses and how many triangles.
- So a clip, a colour or a picture asks for none of them again. A part of a body that moves changes what all of them were made of, and they are made again: so is the packing of the pictures.

Sooner, bit for bit the same (each has a test that asks both ways):
- Many rays from one place (`Sights`, mesh/sights.h): the faces are listed once by the direction they lie in; one face there is looked at by itself, two or a ray that grazes a box ask `bvh_ray`.
  What slips through what in a clip (motion/slip.c) asks there. Whether a thing is seen at all asks `bvh_meets`.
- A place's way along a run and the edges near it (paint/way.c, paint/rim.c) and stamps strewn on a thing (tex/field.c) look at the few that can matter, eight or sixteen at a time.

## Slower than the Rust, for later
- Places, whole programs: were 1.7 to 3.7 times the Rust's time when first read; 28 Dec, by turns on four threads, they take 55 to 67 % (building)
  and 40 to 80 % (exporting) of its instructions (the key, built without the last link step: the tool in use may be somewhat faster; not read, the one installed is older than places). What it was: a piece's own `share` ran on
  one thread while the work round it was open, so the last large asset was one thread's; tiles were painted anew by every process; checks, pictures and lamps of an export one by one.
- human, toon (the lightest body): 82 % of the Rust's time in the least of 20 readings by turns, but 105 % in 9 of them, both on six threads and the PC busy: about a third goes to
  closing and turning edges (rind.c, one thread's work; the Rust does the parts of a body side by side), the rest to `of_some`, `strand_at` and `flesh_far`. Troll, orc and ogre were slower and are not now.
- figure, dressed (read once each on a crowded PC, so a hint only): with clothes that swing or many garments 1.2 to 1.5 times the Rust's time, with a shirt or trousers alone about the same.
- service: a layout lies on the shelf once it is laid (kind "level", level/level.c), if that took 250 ms, and in memory for the last eight. One asset with a 1024 px texture, `--local`, one thread: 1.36 s, the Rust 3.0 s.
- A whole marked skin on many threads, 112 %. A rifle with a scope on one thread, 120 % (mostly solid/'s cuts). A torch as a game's files, 145 % on unequal threads: read again.
- recipe and call on eight threads, 81 to 243 % on a busy PC: read again; look first whether the test has the Rust answer for a part.
- view: 21 views of an urn of 60 192 triangles with 2048 pictures took 3.20 s on four threads and take 1.65; a lit one 0.48 and 0.20 (view/lit.c). What is left of a view is mostly
  its pictures unpacked (40 ms each at 2048, file/png) and the kept asset copied twice on its way (30 ms of each call: `kept_get`, then `built_back`).
- render, a close picture of the same: 6.4 s, now 5.9, by the rays alone. Of those 4.4 are drawing, of which the rays are about a quarter and the shading of render/ the rest, 0.8 cleaning,
  0.3 light and air; ask/draw.c itself is 20 ms. Before all that ask/call.c takes 0.25 s to have the asset and unpack its pictures: a fifth of a draft.
- `shot_lit` and `shot_maps` of paint/shot.c are asked by tests alone since view/lit.c: they are what view/test.c holds that against.
- service, an export after its build in another process (`--local`): figures now lie on the disk as the Rust's do (fig/kept.h, `make_figure_all`), and what the clips are measured to be too
  (kind "said"): saint.star's export 309 s before, 2.3 s now (the Rust 10.7), acting.star 23.4 s before, 0.3 s now (1.2). Pictures, `film`,
  `rig` and `convert` ask there too since 28 Dec, through `make_figure_all`, the one door to a recipe's figure. What asks for some of the clips, or none, gets no part cut out of
  the whole figure, for clothes are fitted to all clips at once: it is made from the body and the hair, which lie there by themselves (kinds "body", "hair"), and then lies there itself; where
  the whole one is the same all the same (things that swing, a base file's clips, no clips), kind "alike" says so. `test parts` of fig holds it. Tiles lie on the disk too (kind "tile").

## No more the same as the Rust (28 Dec 2026, art-c-mends)
Mistakes the C had copied and has no more; the answers written from the Rust differ where a recipe meets one of them. Each has its test in the part's
test.c, but for the garment's thickness (fig/garb.c), seen in a figure only.
- Work kept in a file: a `snaps.json`, a match's `.json`, an `accepted.json` or an export's `manifest.json` that is there and cannot be read is told of and
  left as it lies (view/folder.c, `folder_json`); it was taken for none and written over. Pictures of many frames do not write over a `.json` that is not theirs
  (`folder_ours`). Who writes into a folder holds it (`folder_hold`, a lock on the folder itself): two exports into one lose nothing of each other. Who waits for it goes when told (`folder_hold_while`); a picture's model is made once by those who ask at once.
- What is seen: a shirt's buttons, a hem that hangs too low, a painted garment's thickness, `dense=` in small pictures, a second beast in one stuff, and a
  glove's edge where it touches itself (glove/sheet.c: one of two edges at such a point was dropped).
- The cleaning of a picture asks first whether light has anything to do with the colour under it (render/tidy_steps.h, `strays`; the card's `stray`): in bent glass it has not,
  and dividing by it left specks and upright lines there (31 Dec).
- What had no end: a fire of more than 8 parts (it ended the program), a flat crown with `clear=0`, a cut of no end in a layout, a band of next to no width, a hole in a
  sheet of cloth of kilometres, a face near a crust that reaches 2^31 boxes away.

## Cloth (28 Dec 2026, art-c-drape)
- The solver is still small steps with hard threads (XPBD, one pass a step), not vertex block descent, projective dynamics or a multigrid: what clothes
  need most is threads that do not stretch and contact that never lets go, the small steps give both, and no published test on clothes shows another way
  ahead at that. What was slow was not the way but what was done in each step.
- `cloth/pull.c`: threads and bends in eights, floats, groups that share no point; 3000 steps a second for what is worn. Contact and self contact at 1000 (500
  once a coarse fall has shown where all lies). Points, triangles and threads lie in the order of space (`sorted`), so a look round is a look near in memory.
- Cloth over poles and ropes (1 Jan 2027). A thin pole has no nearest way out for a cloth: half of it goes out at one side and half at the other, and it hangs speared.
  So `drape/post.c` takes the thin closed pieces (1 to 80 mm half thick) out of what the cloth falls on, `drape_cleared` moves the whole cloth off each to ONE side before it falls, by
  how it was laid, and in the fall they are faces in the cloth's own `Apart` (`apart_posts`), edge against edge, which nothing slips through. Cloth held where it lies (`hold`) has none.
- A pin is where the maker meant it, not where the cloth begins: far ones are led there (`ClothLed`), all pins of one eyelet go together, one within a pole is tied to its side.
- On poles cloth rubs by 0.6, on all else by 0.4 (`grip`; who says friction= means both): an awning that only its foot is pegged slides off its ridge at 0.4. The old one stayed up
  because a rafter had speared it. What slides off a pole all the same is told of (`slid_post`): "0 edges through" says nothing of a cloth that lies on the ground, so look at the picture.
- Torn is what stays torn: 8 looks in a row, not drawing in, and more than a few threads. What a pattern is too short for lies drawn out, and it is said between which two points.
- `cloth/apart.c` is where the time goes: boxes in floats, cells looked at once, and only points that may have come near are looked at anew.
- Folds of worn clothes are no longer drawn on (`cloth_folded` is gone): the cloth is cut with real slack, bends as little as real stuff does, and buckles by
  itself on a grid of 10 mm. What a game's mesh is too coarse for is baked in the normal picture, as before.
- A cloak (`flare` 1 and up) is part of a round and cut so that its foot hangs level. What hangs from a line swings without being told.
- A body and a fall lie on the shelf by all they are made from: a garment changed makes neither its wearer nor the others anew.
- A figure of which one clip is another takes all else from the shelf, three ways. (1) `dress/hoard.h`: one file a figure (kind "hoard", 64 MB at the
  most) of small pieces: how each thing swung through each clip, what was seen of the clothes in each pose, how a fold's shape moved. A piece goes by the
  BLAKE3 of all it was made from, and by nothing else; what a making did not ask for goes first. (2) A clip lies there however soon it was made, and hangs
  only on the clips it names (`named`, fig/made.c): it is handed those alone, so it cannot look at another. (3) What is wrong with a clip (kind "judged",
  service/figure.c) goes by the body and that clip, and `judge_clip` is given a body without its other clips, its colours and its hair's sway: what
  is not in the key is not there to be asked. A new thing that a judge needs of a figure must go in both. Tests: dress `worn`, flex `hoard`, judge `kept`
  change every input after it was kept; motion `within` holds the quick look inside a skin (`clear_inside`) against the winding number.
- The vertex colour's alpha of what swings says how free it is, for an engine's own cloth.
- Folds of gathered cloth (31 Dec, art-c-pleats; read on a cotton skirt cut 2.2 times as wide, 50 cm long). What theory gives (Cerda, Mahadevan and Pasini
  2004): some 72 mm of cloth a fold 5 cm under the seam, 190 at 25 cm, 270 at the hem. Ours is within a third of it half way and the same at the hem, and a
  fine fold that nothing holds runs into the next one: the many folds makers want down to the hem are pressed in, so `folds=` lays them (drape/fold.c)
  and `crease` keeps the bends it was laid with (`set` in cloth/pull.c). Points of cloth with a `rest` are chosen by how far apart they are as it was cut
  (`cut` in drape_few): by how it lies they were 2.2 times too far apart across the folds. Tried, and no help: softer threads, more air, thinner contact,
  an uneven start; friction in the bends gave a few folds more for a third more time.
- A garment of a maker's own (31 Dec, art-c-sewn; read on two makers' busts and one of ours). A form that is settled as it is has no more cloth across the arm than the arm has room
  for: its sleeves come out smooth whatever `slack` says evenly. What gives a worn shirt's folds is its cut: flat pieces (`tailored`, door/tailored.c, laid by `uv_laid` with a free
  edge), more cloth in the sleeve than in the body, `rest=` those pieces. Folds then begin at armhole, elbow and cuff by themselves. A sleeve 45,000 points fine takes 15 to 26 s, 3 without that ease.
- The way between two points over a seam went over one seam only: where a side seam and a sleeve's meet the armhole beside each other, 1 cm became 48 cm and the cloth was torn. Two seams now
  (`drape_cut_far`), and a piece sewn to itself.
- What is told after a fall is told where it can be seen (drape/seen.c): a body that comes out through the cloth, ringed by crossings, and cloth through itself every place it goes through itself (none is usual now). A body open at both ends is a garment one is within: no hole. Two meshes fallen apart from each other cannot be known here; `look` tells of them once they are together (`enters`).
- How settled cloth falls (1 Jan, art-c-clothfall; read on four makers' cloaks, a skirt, a table, a banner). Cloaks hung like boards because the usual bends were two and a half to seven times those of real stuff
  for its weight: the same cuts in two makers' own solvers, with real bends, had half as many folds again. settle takes `bends` (mats/fabric.c, from remembered bending lengths, not a table that was read: a better
  one goes there); ready garments keep what they were tried with. Once it is soft, 4000 points in the first fall and a quarter of the rub (`FIRST`, `LOOSE`) deepen folds; alone neither does anything.
  A maker's stiff=.06, set against the old wool, is now thinner than silk and pinches at the shoulder. Cloth that is held (`hold`) falls as before: it stays where it was made.
- Folds of held cloth (2 Jan, art-c-sleeves): `crease` of a stuff (mats/fabric.c) is what tells linen from wool, not `bends`: with the same limit for every stuff both folded alike.
  The limits were chosen by eye. Measured tables (KES B and 2HB by fibre) were looked for and not found open to read; `bends` stays as it was for want of one. Crests are evened on the
  maker's own points (drape/even.c), since a fold sharper than they can hold runs in teeth.
- Cords drawn tight (1 Jan, art-c-taut; cord/, `ra.cords`). Lines of short pieces, each step solved at once over a whole line (a band, and conjugate gradients for what ties turns to each other), no small steps in time:
  a wound line of a metre is at rest in some hundred. Three things made it come to rest. Whether two touch is decided by where the whole step would take them, not by where they are; the same for what sticks and
  what slides; and no place goes farther than half way to the next turn, so what lies over stays over. A strap has a side to each place as well, hardly bends in its plane and is not sheared: without that it folded up.
  Tried and left out: telling of a finished model that a lashing stands off. In 54 saved models it was right of lashings and as sure of a lantern's guard wires, its bail and its springs.
- Cloth through itself came after the fall, never in it: from moving points clear of the body, and most from thick=, which grew outward into the next layer. Now what falls is the middle of a thick cloth, its layers as
  far apart as it is thick where the points allow it, each later move is stopped short of a crossing, and the shell is thinner where a fold has no room (to nothing in a fold shut within one triangle).
  Test drape `layers` counts for itself. Tried and dropped: lifting the cloth further off where an edge still shows, which put it 2 mm wrong elsewhere.
- Not cured: puckers beside a seam are finer than a grid of 5 mm and go in the normal picture (`by_line`); creases of a shirt that lay folded in a chest are not there but by `crease` and hand.
- What counts threads counts metres now: weights are evened out as far, and a tear is as long, on a fine sheet as on a coarse one (dress/weigh.c, `THREAD`).
- A small face in a lapel's roll may turn over as a coat is settled for a clip, and put its lining on the wrong side, 3 cm into the chest: there the
  other side goes along and no more (`flex_other_side`).
- Not cured: a cloak worn over a shirt and trousers still turns its wide folds in the air at some 7 cm a second when its fall ends (told as `speed_mm`; a
  finding from 10 cm a second only). A coat over a breastplate lets the trousers show in a long stride, 12 cm2 at the thigh: it is settled on what is
  under it for each frame, evened out, and settled once more (flex/shapes.c, `swung_some`), and that is not enough there.

## Faces (31 Dec 2026, art-c-faces2)
- `ra.face` (door/relay_art.py) measures a maker's own head against `_FACE`. Read there: NIOSH's table 8, MediaPipe's and OpenFace's mean faces. Quoted from memory, for their pages refuse to be read: Arnett's
  depths, Hertel's measure, and that the ear lies half way (ANSUR 1988): a better table goes in there. People drawn by dice from NIOSH's spreads: 2 to 3 in 100 are told a line.
- A seam at the side of the face (31 Dec, art-c-headform): how tightly the skin turns inward between eye and ear (`_seam`). The eight ready people have 1.3 / the way between the pupils at the most, a lean
  head drawn by lines 1.1, heads of melted balls (own-warden-mirufi, -satobu, a first trial) 3 to 7: said from 2.2 on. Not held against a scan of anybody.
- Not seen by it: cheekbones, a jaw's corner, how round a nose's ridge or a lip's edge is, a groove at the temple, whether a woman looks one. A face it is silent about may be a bad one.

## A form by where its skin is (31 Dec 2026, art-c-headform)
- Why heads were mannequins: a model knows where a face's skin is (a profile, a brow, a cheekbone, in millimetres) and could only say where balls lie whose melted sum may come there. With much the same
  numbers as balls the head had seams at every joint after four rounds; by lines it was a man at the first. `ra.through` is that: the smoothest field (distance cubed of each point, `sums_through`) that is 0 on
  the lines and rises outward from them. Out is square to the line on the side the rough form says; solved a second time with the ways the first skin has.
- Tried, and no use: that smooth field taken off a rough form's own (it gives back the rough form and all is 0), and places moved so that a rough form comes to lie on the lines (it folds beside a nose).
- numpy solves for all points at once: 1700 (a head by 35 lines, a place each 4 mm, one half) 0.5 s a turn, 6000 the most. Each place asked costs all points: some 2 million places a second on four threads; were it too slow, a grid
  of it in bricks would do, for nothing in it is finer than half a step.
- Lines that cross a few tenths of a mm apart leave a dent one sees: they are led together, and from a quarter of a step on it is said.
- Clay in `view` has hard black shadows with steps in them, and hides a face's form: Blender's clay of the same head shows what is good and bad there. Left as it is (view/lit.c was in another's hands that day).

## Horn, claws, teeth (31 Dec 2026, art-c-horny)
- Three makers' monsters (one made in Blender, without this program) had horn grained like wood, teeth stuck in and a broken fang like a sawn pipe: a habit of the maker and not of the tool. Wanting was a
  number to paint layers by. `Mesh.grown(skin)`: metres from the line where a part leaves the skin, along its own surface (a wave from triangle to triangle), on to its free end, and where on that line it began.
  200,000 triangles 2.6 s, 560,000 4.4 s, 1.5 million 43 s: a snapped tooth is thinned first. The seat is `carve().rim(g.lines, much=)`, which was there but for the line.
- 31 Dec, what two makers of warners stumbled on: one_skin() eases only what it moved, and leaves out an end that comes out again in a hollow of the other part, and says so (union_.c `hollowed`);
  a stroke that leaps to what lies near it is led on over its own skin (relay_art `_kept`); a front of an eye that lies in the flesh is not looked through (orbs.c); a whisker of horn has no seat;
  knots that stay are the maker's lines, drawn up to 37 mm off the skin beside a cleft: said (`_to_and_fro`; silent on 270 strokes of three good heads, over a lip and back under it too);
  `m.snap()` of a horn, tooth or bone is a break of its own, cut out with a block whose underside is the break (`_break`); of stone and wood it is the solid's.
  Horn and claw break blunt: a shell in low steps, a few flakes, a core of bone (long splinters over the whole face read as wood); `old=` wears it round. `.core` and the colours tell bone and dentine from the shell. An open root is shut with a lid for the saw and opened after.
- Means "not found" (31 Dec, six makers of own-warner, own-monster and own-climber, their calls read): all six read the whole python page at their second or third call, and went through the names of relay_art.py
  by grep. It was seen, and not taken. Five of six write one big function with numbers inside (`d = smin(d, ..)`, 198 times; 54 smax): they use all that takes numbers (strokes, balls, noise, cells: 6 of 6) and
  little that takes a function (melt 2, opening 3, carve 3, through 2, seen 1). So: `smin`, `smax`, `lids`, `lips` beside melt and opening, and one line on the page that the whole function goes in. A smooth min
  by hand is the same numbers as ours, to the bit of a float, so nothing can or need be said of it. grown (0 of 4): their own claws are tubes that know root and foot already. A break of horn: was not there yet.
- Measured on those three: the roots are NOT outside the skin (one fang of some 230 parts is, by 7 mm). What is seen is a bare crossing: the skin comes to the part flat. eye/seat.c: how far the skin within half
  the part's width of the crossing leaves its straight way, the middle of all round it, in hundredths of that width. Bare: 0 to 3, a few to 5; a fold or gum: 5 and over, mine 5.3 and 14; told under 4. Asked by the
  maker's own names only (horn claw tooth .. in skin hide body ..). 43 other models, armour and animals among them: silent. A part of another name goes unsaid.
- Not told: grain along horn. Cow horn, hooves and pangolin scales do have ribs along; a measure of streaks would call a true one wrong.
- Light under a surface (`soft=`): render and Unreal (profile SSP_) had it, `view` and `look` not, and `read` lost it: review/see.c, `under`, a ray towards the main lamp, 0.1 to 0.2 s a picture. view/lit.c
  (recipes) does not have it. Blender's importer does not read it: pictures by phase2/kit/shoot.py show such a file opaque.
- Nine monsters judged with "little muscle and bone under the coat, legs smooth heavy tubes". Their makers did write muscles: capsules with one radius, melted into their neighbours (melt .012 to .035) and the
  whole melted again (.024 to .055), round a core as thick as the limb. A melt fills the furrow between two muscles and swells where they cross; no belly, no tendon, nothing lies on what is under it. Hence
  `ra.flesh`: union by the least (nothing swells), muscles laid one over another (`_laid`: pushed out of what is there, the push evened over their own width), and the skin over all by a ball rolled on it
  (sums_skin, a closing by true distance): hollow where two are near, left alone where they stand out. sums_evened is twice a mean less the mean of the mean, so a limb is not thinned.
  A cell's nearest place is found by rows, columns and then twice by all 26 round it: to .15 cell where the skin is smooth, .6 in the crease midway between two things.
  The next day: how thick the body is at a place (on every fourth cell) says there how much fat, how wide the ball and how thick the skin is, so a belly is soft and a shin bare with nothing said; `fed` shifts all three.
  Between muscles lies filler a little under their tops, and a cage of ribs is flooded from outside and full within. A sheet is strips edge over edge that dive under at every border and end in points: with
  broad ends they stood out over the back as a comb. The evening is by thickness too: three evenings, mixed. Where the field goes straight, only every second cell is asked (a tenth of a cell off at most).
- Flesh on its bones (`hung`, `bent`): joints are the bones' ends, each bone on the one it touches, from the thickest out; a rib or an elbow's knob goes with the bone it stands on. Weights alone fold the skin over
  itself at an elbow in the flank and thin a knee by a tenth. `bent` takes bones and laid muscles along into the pose (laid anew there, they stood out as knobs on rump and shoulder), draws the skin over them and leads the mesh there in small turns; laid there at once it stays folded, and laid on the skin in a crease to the last it
  is specks: so it ends with an easing there. One shape a pose: a shape for a knee and one for the hip above add up wrongly where both are felt, say them together.
- Mouths of the same nine: pegs with gaps, corners cut like slits, horns like tubes stuck in. `ra.row` sets a maker's own pieces by the true room between neighbours (`_room_between`: both skins seen along
  the line, cell by cell) and fits the size till the line is full; between= a second row by the first one's contacts with the jaw shut. `opening(corner=)`: a sheet from lip to lip with a bowed free edge, set
  in from the skin, in the cut itself, so to() folds it when the jaw shuts. `ra.risen`: f less a height by metres from g; carve().rim did the same only along a line and some mm wide.
- An opening measured how far a place is from its edges on its own sheet only: a snout or brow before the lids counted as lid and was cut, square where its reach ended. Now by depth too (`_flat`, `_edge`);
  12 heads by dice in tried.py. A fold on fewer than two cells comes out in notches: `surface` says which and what cell. The field itself is smooth there.
- Moves are shape keys on the finished mesh: `opening.to` (lids round their ball, a jaw about its hinge), `Mesh.pulled` (skin drawn at lines, the rest an elastic sheet held to the bone by `hold`, folds where it is
  pushed together more than a tenth, as high as the skin left over needs). A shape goes straight in a file, a lid goes round: hence two, `blink` and `blink_mid`, the second with 4 x (1 - x) of the first's x; who
  drives them in Unreal by hand does so too, a clip has both. Shapes are added: snarl with gape is their sum. No wrinkle maps: folds are as fine as the low mesh. Fur is grown on the lid as it is shut (`stand`).
- Two files with a material of one name (`Skin`) brought by ue_model into one folder in one call share the first one's pictures, and only a note says so: a folder each. Not mended here.
- Three monsters: "the face meets the fur at one line, like a mask put on". Four causes. Short fur went by cards (groom/weft.c), each drawn as full as the next, so its rim was a row of brushes; long fur by strips
  bent along its locks (grow.c), paper with skin between; what a maker says for BARE points, a black, ran into the last of the hair; and the skin kept its own colour up to the first strip. Now all fur by
  numbers is strips of its own hairs (crop.c), cards only where triangles are too few; groom/edge.c thins a coat out over two lengths of its hair by itself; door/under.c paints its colour and finest down.
- Four blind judges of every coat: bare skin between the strips, no underfur. Now a sixteenth of its triangles is wool (groom/wool.c): the furred skin again, of few triangles, in pictures of short hair in the coat's own colours. It also keeps a
  coat shut at its far levels, where strips alone were tufts on skin. What was tried and is worse: wool drawn into each strip's picture (shut tufts, shingles); sparse pictures at the coat's end (seen as cut cloth);
  wool lifted by a share of the locks' length (it covers locks that lie flat: it goes by how high they stand); wool on a large body of few triangles, or of locks with under 36 each (cords, and strips as paddles: there is none). Thick and fine hairs, and
  the change of colour in the outer half, are for hair under 3 cm: longer ones came out as paddles. Two blind judges then saw where it ends, so it runs out: within a picture's width of its end it lies on one that goes from shut to nothing, by how
  much is covered (by the number of hairs it shuts at once, and dark strokes left alone draw a line round the coat), and its hair goes one way, darker than what is over it. Far off a hair of one triangle was taken for a bit of the ground and
  the ground was squeezed on the scrap of one near triangle: a sponge. Now it has the whole picture, and its end lies as a near one that ends to the same side. Under drawn locks over 8 cm there is none: a brown board in the gaps.
  Hairs near by are flat and their ends break because one is 2 pixels wide on its sheet (4 a millimetre in long coats): whole blunt ends were tried, and are worse; only more pixels help. Slow patches of tone were hardly seen and made files 8 % larger.
- Fur from half a metre (1 Jan, art-c-finehair; engine 414). First all at once, and two blind judges found one beast better and five of eight pictures worse; then part by part, each against the same picture before. What stayed: a picture of fur has more pixels across
  than along (15 a millimetre, was 12, in 12 mm fur; 8 to 11, was 5 to 8, in long), hairs that hold to their ends and run out at the end of their strip; seven tenths as many kinds, only where a hair would have under 8 pixels a millimetre (fuller, wavier locks; with half, hues
  of elsewhere); and where a coat of up to 3 cm ends (from 6 on all is as it was: of long hair the locks are seen there) the steps of the skin's triangles are smoothed, only ever taking hair back, a hair between a bare and a furred point has the length of the furred one
  (it was dust), stands alone and is nearly as pale at its root as at its tip (it was stubble). Strips of long coats are the same ones, point for point, but on a beast that has short hair too.
  What went, and why: strips only as wide as nine in ten of their hairs (scales with holes in locks, crumples in long fur, a twisted tuft on a chest); hairs dark at their sides (all greyer and flatter); darker roots and lighter tips (rows of tufts from afar); an end
  three lengths wide (bare patches at the far levels); clumps of two sizes, roots at heights of luck (nothing to see). Before that: bays in the end of short fur (islands), hairs squeezed onto a shorter strip (they hook), straightening bent strips.
  Then a net on one beast's chest (engine 418), of two causes: its coat of 6 cm ends in spots of 9 mm on the bare skin, was taken for a short one there, and its hairs let go of their locks and crossed. Short is now told of the whole coat, by its mean length on
  the skin (1.5 cm, to 3): a long one has its strips as before, point for point. And a width was reckoned in pixels across: with pixels 4 times as high as wide a hair that crosses came out that much too thick (`groom_sheet_aslant`). More pixels along are no better.
  Open: bunches in long fur that seem to fold sideways. No strip does (under 1 in 1000 turns over 90 degrees from one piece to the next), none wears a picture stretched by more than a third, and strips half as wide for their length show as many.
- "tris= are few" is told of fur by numbers up to 2.9 times over (was 2.2): on red balls skin is seen between the strips to 3.0 and is gone at 3.5; sound coats have 3.9 and more. Hair of 6 mm on 6000
  triangles, where nothing was told before, did show it. Drawn lines go as before.
- Long fur on 60,000 triangles came out as feathers, kinked sheets or slabs. Causes: (1) a strip went to hairs by how close they stand, so short legs had 95 % of them and a mane strips as wide as a hand: `groom_strips_for`
  gives hair over 3 cm up to three times as many. (2) A strip took hairs of several locks that part, and was as wide as all: now of one lock each (groom/skein.c), and a lock is as wide as three strips at least where lock= is said; where that is 1.5 times
  what was said, it is told with the number. (3) The picture of a strip had its 20 hairs, thick, with skin between: now as many more as it takes lie between two of them each (`beside` in crop.c), until they are 0.9 times
  as wide side by side as the strip. More than that and a strip is a feather again. (4) All hairs of a lock ended in a row. (5) locks= drew pictures of its own without one hair in them: it makes hairs now, and crop.c strips of them.
  Short strips keep their own hairs: filled ones are tufts, and a back of them is spotted. Locks of hair under 5 cm are not made wider, or they are shingles.
- And then again (engine 382), as judges liked neither those shut strips (blades, tufts) nor the old ones (thick white wires, bald slits). What did it, the most first: (1) the picture: 30 to 45 kinds of strip in place of 80 to 100, so 8 to 12 pixels
  a mm across in place of 4 to 6, and no hair thicker than .15 mm: what was called too thick hair was a pixel. (2) No strip is shut: its hairs cover .26 to .62 of it, the less the more strips lie over each other (`full`, OVER_ in crop.c), short ones .85 at most.
  A lock is some such strips through all of it, not side by side. (3) Strips lay IN the skin, as they are flat and it is round: those were the bald slits (`raise_some`). (4) Wool: the under hairs of long hair lie every way, are darker and ask for more
  strips; so locks may part. Straight, or in the colour of the grey hairs, wool is straw. (5) Dark at the root and under others in the colour too, as an engine's AO does nothing in the sun. (6) Ways, clumps and light drift by a hand's breadth.
  Of short and long in one coat all of that comes by and by with length (`long_as`): with a step between them a back is spotted. Blind, 2 judges, 3 rounds, six coats against both older furs: 70 of 72 won, the two lost in the first round.
- Lines on a skin (31 Dec, engine 386). Makers with the workbench lost the bare head to one who drew 980 tapered lines in chosen places; `carve` could do it and was called 0 times: its name, its page line and its
  first words spoke of locks, a box and sections. Now `ra.wrinkles` (folds), `ra.veins`, `ra.scars`(f or a Mesh, lines, wide): points near the skin, no box, thin ends, a branch where one begins on a line before it,
  `.high(p)` for relief and `.mask(p, "veins")` for colour. What made them skin and not slashes, by two blind judges on one head with the same 142 lines (before 4.5 and 3.5, now 5.5 and 5, noise alone 3.5 and 3.5; now taken clearly by both):
  the roll beside the groove, soft ends, and width that swells by place. Within a call hollows and crests are joined each for itself by a 4-norm (SUMS_FLOW), so a crossing is at most a fifth deeper and no order counts. Lines led onto a line they
  run BESIDE gave hooks: a branch must come in at an angle. Still weak, and said by both: where three sets cross they run through each other like layers, none gives way; scars are flat bands; patches end abruptly (the maker's lines).
  `ra.around(lines, f)`: which limb, how far along, at what angle, and `.at()` back onto the skin. My own nose lines lay 20 mm inside the form until they came from it.
- What does nothing is said: a `smax()` of ours (by file and line) whose cut stays off the skin all over, but within 3 % of the size and 8 cells; when the run ends, as a form skinned in two pieces is cut in one of them (the first try said two falsehoods of a kept beast: where the skin is another piece's, hardly a place near it is asked, and that tells); an opening whose middle is solid under the skin; a muscle of flesh wholly under what was there;
  lines finer than a picture's pixels or a mesh's triangles. NOT said, as it cannot be known: that a maker's own mask took most of its relief (the nostril was missed by 3 mm, the folds kept 12 %: a mask that fades is also what a smooth brow
  is made with; only the maker's wish tells them apart); strokes covered by later ones (locks are); a smin part buried inside; a smooth max written by hand, which we never see.
  Over 12 makers' kept forms (their own smax led to ours, some 110 skins, one of them only in part): newly said of two, a nostril 3.1 mm off the skin and an eye socket 18 mm off the skull, both true by asking all places round them; nothing of the other ten.
- The edge of a coat: the painted band was flat (colour and relief of the skin both gone) and reached 2 lengths out, dark as roots and, on a coarse picture, one blot: each hair of it is a pixel wide. Now colour is laid only from 0.4 of the way in, thin under short hair, with the skin's light and dark and its whole relief
  kept; beyond it lie single hairs, frayed; and strips begin in bays (edge.c). past= from 2 to 22 mm looks alike. "Skin shows between the hairs" counted hairs as thin as said, but on a strip none is thinner than a pixel (0.11 mm).
- Not told: a coat that ends in a hard line. Tried on finished files (how many roots at the rim have long hair, of another hue than the skin beside them): old coats .26 to .53, new ones .01 to .23, a person's
  hairline .02 to .08; but a fluffy cat, whose rim nobody sees, .67 to .93, and one of a few loose hairs .39: 9 false of 46 files. It would have to know whether the line is SEEN.
- 31 Dec (art-c-wadermend, engine 385), what two makers of a horse-sized marsh beast stumbled on:
  "Terminated" and no more: at a cap of memory the kernel kills ONE program, mostly relay-art's worker, systemd then ends the rest by SIGTERM, and python goes with 143; who waits for 137 never hears of it. relay_art.py now looks (memory.events) and says it.
  undercoat() over two 4096 skins: 5.1 GB for both programs, now 2.8 (only pixels near hair, in bands; the door makes down slab by slab across the longest way, and reads places where they lie). To the bit the same picture.
  "Comes out through" a beak: its palate looked through the air at the tongue and was "under" the head. Now both sides of the rim must be near what is gone through, or it must lie between them. "Sunk" horn: what is SEATED goes down steeply (how deep / how wide the place is: seats .21 to 1, leather sunk in plate .06 to .19) or is held from behind too.
  Both over 611 kept models (177 last ones, 434 older): nothing newly said; "comes out through" told of 89 in place of 108, "sunk" of 4 in place of 7. Looked at each form that fell silent: cords in their holes, a bolt on its rim, lips over gums, a blade in its wrap, teeth in gums: right. One is a loss: a dragon's scale
  through the root of a horn (1 of 22). A cloth out from under a hood's flap looked like another, and was not: nothing of the hood lay between.
  "begins again": gone; bake() takes a value that goes round (`by=`) past its seam by itself.
  Flesh: both said slack in metres, as the page showed them, and got every muscle of the trunk as a lump. Unsaid it goes by how thick the body is, the same at 4 % and at 220 % of a horse: the page's numbers are gone.
  "tris= are few": told where strips lie apart as flakes (to 1.5 times over, 2 of finer hairs), which no undercoat helps; before, to 2.2 and 2.9, where undercoat() does it for nothing and "hides it" was not even true. That takes back what stands above on 2.9.
- Not told: fur inside a mouth. Tried: roots from where less than a tenth of the sky is free of the same skin, with room before them: two beasts with fur in the mouth 1.0 and .47 % of the coat, mended 0 and .03, hair in nostrils 1.8; but a curled cat 2.0 (under its chin), and a jacket's lining 5 to 10. A mouth
  is a hollow like others, to who does not know it is one. A pit in a flank: nothing tried; by form it is an armpit.
- Light in the air (1 Jan, engine 390). Four makers made a lamp's flame of 3 to 10 clear shells in one another; every judge saw steps and a flat inside. A shell's light jumps where a ray first meets it, however many there are
  (rms .24 to .32 of the light with 8). glTF has no glow by depth, and a game has: fog cards, or a flipbook that turns to the eye. What works in all three: `ra.glowing` cuts the light by some 64 planes in ALL directions, each a BLEND card with
  the light's own section; a ray meets, on average, as much as it looks through (Crofton), so .05 to .09 with 128 triangles. Spread the planes in a room stretched to a cube, or a tall flame has too few. They are hardly there
  (alpha of a few hundredths), so their order does not matter. Price: some 20 to 30 layers over each pixel of it: for a flame seen near, not for a burning house; far away one card does.
  In our look each card's light is added as met, not by chance (`material_sheds`), or it is a picture of dots. Found with it, older than it: emission took no heed of opacity when lamps were
  told off, so one see-through "Flame" lit a room as if solid. In Unreal such a material is `Glow` (unlit; `Sheer` thickens a card that is looked at along its edge). Seen in 5.9.0: soft from three sides, and the soot on the glass as painted.
  Blind, two judges (1 Jan): from the side 6.3 against the shells' 2.5, from above 5.5 against 6.5, whole equal: flat where a maker gives one colour and power 5; a hot core, an orange rim, a dark place over the wick and power 14 are theirs to write, and come out.
  A thin tip was met by three or four cards and looked chewed off: half the cards now stand where the light is, each layer of its length as much as any other, and weigh less for it: unevenness at the tip .41 -> .23, body .10 as before, 64 cards as before.
- Glass with soot on it is ONE skin with a picture of clearness: `"glass": picture`. Both makers wrote a .glb writer of their own for it: `_stuff` took no picture there, and said nothing of where one goes. JPEG never on
  what light goes through: its blocks of 8 are stairs in what is seen behind. Normals are PNG always.
- Where a maker's minutes went (the lamp: 52 and 40 min against 24 and 26 of own code alone): 3.3 min for each change all the way to a file, four to six times, against .7 with a switch for a coarse draft; the first painted
  picture at 18 min against 8 to 11; not the tool's answers (2 to 7 s). A field in Python ran on one thread: now a skin and `ra.lots` take all (that lamp's chain 192 s, now 142, and 45 at twice the cell and half the pictures). A field that keeps something of its own between lines is found out by asking twice, and runs alone.
- Not told, as it cannot be known: strokes cut right through a pan's wall, a neck that comes out through a cap. Both were of one field, so one closed skin; a wall with slits is also a grating, and a cap with a neck through it also a collar.

- What goes with a mesh (engine 387): `door/along.py` takes one boned mesh with shapes, clips, uv, colours and mats through every call that gives a mesh back and says what each keeps; a new call goes into its table. Bones, weights, shapes,
  clips and a pivot are carried by `_from` and `_put`, or `_without` says what is gone and why. Copies of a solid (mirror, around, array, weld) asked the ORIGINAL's nearest place for their colours and weights: 50 to 99 % wrong, `whence` in make.c now asks the copy's own.
- A .glb there and back (engine 434): `door/back.py` builds files with every field glTF has that a mesh can be of, reads, writes and reads them again, and holds each against sums of its own; FIELDS there names all of them, and one it does not
  name makes it fail: a new field is written there first. `python3 door/back.py <program> a.glb b.glb ..` says what differs in files of yours. How it is kept: a number beside a picture goes into the picture (colour in linear light); what no word of a look
  says lies in the look as "came", and `_put_back` lays it into the written file, as it does with what nobody changed; what a mesh has no place for (another uv, COLOR_1, cameras, lights) is said once. Clips of odd times are read at the even rate on which each key lies.
- Remarks that ask the made thing and not the words (surface, flesh, through, fewer): from where a wall is thinner than 1.7 cells its middle is followed two cells on, and only if f goes on there and the mesh does not is it told, and for a good part (.22) of all that is thin, so a blade's edge and flakes of rust are silent (.07 to .18 in makers' forms; lids, ears, shells .29 and more); a large part is
  lost when its size is gone while 20 small ones hold the triangles (a ring cannot go under about 20, so a hundred of them eat a horn to nothing); metres are millimetres when larger than the thing itself, and nothing less is said.
- The same form left and right needs the SAME questions: flesh asked its grid from one corner and its neighbours in one order, 3.6 to 9 mm. Now x < 0 asks what x > 0 asked.

## Later (ideas, not now)
- over/panel.c has its own of what dress/crease.c does too (`finer`, what lies over what); reel/strip.c its own colours for bones. One of each is enough.
- gpu/spirv/ (the Rust's shaders as wgpu gives them) is only what gpu/glsl/held.sh holds the GLSL to since 28 Dec 2026: 20 made-up scenes on an RTX 4070 word for
  word the same, as quick. With the Rust it goes, and held.sh, tests/c_spirv.rs and src/render/gpu/wgsl; gpu/vk.c then need not ask for `shaderInt8`.
- Vulkan's own checker found nothing in 111 pictures by lavapipe (cloud/11.md; `c/gpu/checked.py <program>` does it again, 10 to 15 minutes); on a real
  card it was never on: `pacman -S vulkan-validation-layers`, then the same. A barrier for all stages before every step is wider than needed: not measured.
- A land of few points (`res` of 50 and less) with crags stops the Rust: `clamp(step * 6, (n - 1) * step * 0.12)` has its least over its most
  there. The C answers. And both lay stones without end for a size of 0.
- `whole_body`, `whole_finish` and `whole_morphs` do for beasts too, and `facial_hairline` for groom: one of each is enough.
- A write that fails leaves the Rust's .tmp file behind. A kept match gets the last one's number and one, so two of them may have the same; in the C the highest number and one.
- `file()` of a .glb whose surfaces share one list of points reads it again for each: a small file asks for any amount of memory. The C stops after its own
  size and 128 million numbers more ("too many points"); the Rust does not.
- The Rust's `trim_disk` counts and deletes any file in the folder it is given, whoever's it is. The C's touches only its own names.
- `stairs()` with a `rise` and `tread` of next to nothing counts how many are taken at a time without end. The C ends; the Rust does not.
- A ray that goes through face after face goes by `bvh_next`, from its own beginning each time: one that begins anew a hair behind each face stands
  still for good hundreds of metres out, where a hair more is no more, or meets that face twice. paint/way.c and rig/mount.c still begin anew; they end.
- `.push()` and `mark` halve a skin's sides until none is longer than `fine`, whatever the body's size: a box 10^9 metres long takes all memory. The C refuses, with
  the size that fits, what has 5*10^7 faces at the very least; the Rust goes on. A box a kilometre long at 1.2 mm is let through by both, and wants more than 6 GB.
- Hair tied at a place (`knot`) whose tie has but two points may be read past them; the C would stop there, as the Rust would. Read, not seen.
