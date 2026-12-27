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
- What comes from outside (a file, a recipe, a request) is checked before anything is made of it. File readers get random files.
- A mistake in a recipe or a file is an answer with its reason, never a crash. `give_up` is for what cannot be.
- A saved file is written beside the old one, read back and checked, and only then takes its place.
- No order left to the compiler: one change of a thing per statement; no two calls that change something among one call's arguments
  (gcc and clang differ there; it bit us once). No reading of memory as another type but through memcpy. No global state that changes, but
  for the threads of base/safe.c.
- Threads only through `share`, each piece writing only its own; the result is the same on one thread and on many.
- Every part passes: two compilers with warnings as errors, gcc's analyzer, the address, undefined and thread checkers, and spoilt input.

## Numbers
`-ffp-contract=off`, no fast-math; float stays float (`1.f`), sums in the Rust's order, `least`/`most`/`within` for min, max and clamp (what
Rust does with a NaN), Rust's saturating casts through helpers. sin, exp and the like are the system's, as the Rust's are.

## The order
| Wave | Parts | Why now |
|---|---|---|
| 1 | base; mesh (relay-mesh: bvh, weld, winding, report); star (the recipe language); file (JSON, glTF, PNG); tex-base (noise, field, bc) | everything stands on them; the language is the greatest unknown |
| gate | is it going well? measured against the table below | stop here if not |
| 2 | shapes, solid, hull, sculpt, model, ornament, finish: a first prop, whole, from a recipe to a .glb, by C alone | the first thing a person can use |
| 3 | tex, render, fluid, fx | pictures |
| 4 | rig, cloth, groom, hide, forge | bodies, the largest |
| 5 | world, place, vehicle, mech, physics; check, review, service, mcp; the graphics card | the rest |

## The gate after wave 1
Go on when: all four are bit for bit; nothing found by the checkers is left open; a change to any one file is built and linked in under 2 s; it is as fast as the Rust;
and the recipe language runs every recipe of the repository as the Rust's does. What it took (time, usage) is set against what is left.

## State
| Part | Rust lines | C | Compared | Checks | Speed |
|---|---|---|---|---|---|
| cloth: the fall, layers, contact | 1,240 | cloth/ | 213 real falls, bit for bit | clean | 79 to 86 % of the Rust's time |
| tex-base: noise, fields, block compression, tone | 2,625 | tex/ | 144 million numbers, 85 files, 212,000 blocks, bit for bit | clean | noise 16 to 95 %, blocks 20 to 30 % |
| file: JSON, PNG, .glb, saving | 950, and what is used of serde_json, png and fdeflate | file/, other/miniz | 160,000 texts, 120,000 pictures, 81,000 .glb files (made up and spoilt) and the repository's own, bit for bit; small PNGs the same pixels, not always the same bytes | clean; ten minutes of libFuzzer a reader (`file/fuzz.sh`) | JSON read 27 %, .glb 65 to 75 %, PNG 95 to 103 % of the Rust's time |

## Later (ideas, not now)
