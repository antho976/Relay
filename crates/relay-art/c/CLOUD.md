# Work for cloud sessions, fourth batch (30 Dec 2026)

Nineteen pieces of work, 76 to 94, on relay-art's C version (`crates/relay-art/c`), each for one session of its own. You were given a number: do that one, whole, without asking in between.
relay-art is a 3D art tool that AI agents use to make game assets, for Unreal first. Reports of the three batches before lie in `c/cloud/` (51 to 75 were the last).

**The tool is a workbench now, by the word of the person who asks for it.** Its user is a strong model (Opus 5.6) that writes shapes and textures in its OWN code; blind judges gave that as much as or more than what our generators made. So the tool shows, measures, checks and does the heavy work on the maker's own mesh.
- **Say more when something is WRONG, and nothing when all is well.** Which part, where, how much, what was expected; worst first, few lines; a small picture where a picture tells more. A false alarm costs more than a small fault that is missed: count both on real files before you call a check done.
- Everything works on any .glb or .npz, not only on recipes.
- **No new ready shapes, recipes, generators or guides that hold the hand.** Those there are stay as they are. Ask of all you build: would a stronger model still want this?
- Speed is last, save where a maker really stands waiting.
- Helpers and test makers of your own: Opus 5.6 only.

## Rules for all
- Begin on branch `art-c-cloud4`, end on one of your own: `art-c-cloud-<number>` (or whatever name you are allowed), pushed. Push early and often: what is not pushed is lost when a session ends. Never push to `main`, `dev`, `art-c-next` or any `art-c-cloud`, `art-c-cloud2`, `art-c-cloud3`, `art-c-cloud4` or `art-c-join..`, and open no pull request. Somebody else joins the branches.
- Read first: `c/PLAN.md` (how the C is written, the memory rules), `spec` as an agent sees it, and the topics in `c/told/` that touch yours.
- **First find out what is there already.** Much is, under another name (`target/relay-art spec <word>`, `grep` in `c/call/`). Widen, mend or make findable what there is; no second way to do one thing.
- Your own files: a new folder or new files wherever you can, and in shared ones (`call/`, `recipe/`, `told/`) as few lines as will do. **Others change these now, leave them alone** (their branches: `art-c-look`, `-moulded`, `-fur`, `-eyes`, `-settle`, `-fine`, `-honest`): `eye/`, `since/`, `look/`, `groom/`, `comb/`, `cloth/`, `dress/`, `fig/eye*`, `paint/uv.c`, `paint/pack.c`, `solid/sparse.c`, `built/far*`, and `told/` as a whole (the guide is written anew by somebody else). A fault you see there goes into your report.
- What agents read (`told/`, error messages, answers) is paid for by each of them each time: a new topic of at most 600 tokens, or a few lines in one that is there. Prefer information to orders: numbers, places, what looks wrong and where. Every new call needs its example in `c/call/advice.c` (`call_EXAMPLES`), and `c/names.sh` stays quiet.
- Recipes that do not use what is new stay the same to the byte (`c/answers/two.sh`), unless your task is to change them.
- **Try all of it through the program itself, with its shelf (cache), twice in a row**, not only in tests: faults have hidden there. And try yours together with two things that are new since batch 3 (glass, `open`, `comb`, `keys`, one budget for all parts): two sessions that did not know of each other made a crash.
- gcc is stricter than clang: no two statements on one line after an `if`; braces for each level of an initializer; no pointer to a compound literal made in a loop; two random numbers drawn inside one call, sum or list come out in another order. Give things names that nobody else will take.
- No `cargo fmt`; match the code around you. Commit in sensible pieces, each message saying what and why. Fetch nothing from the network but the compiler, unless your number says so; what is fetched never goes into the repository.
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
Build the program of `art-c-cloud4` once and keep it as "before". `c/answers/answers.py hold` compares with answers written on another machine; other maths in the C library differ there in last bits, so `two.sh` is the judge. Each difference is either wanted and explained, or a fault. A recipe takes 1 to 6 GB: few at once. No graphics card is needed: `RELAY_ART_GPU=0`.

clang 20 warns of vectors handed over in `clay/field.c`: add `-Wno-psabi` to your own copy of the flags, change nothing there.
Watch the order of evaluation: two random numbers drawn inside one call come out in another order with gcc. Draw them one after another.

## Report
At most 15 lines in your last message, and the same in `c/cloud/<number>.md` on your branch: what can be made now that could not before (the calls), with two or three small pictures in `c/cloud/<number>/`; what you ran and its exact outcome; what differs in the answers and why; what is left; memory faults found.

---

# Making with one's own code, and what the tool says of it

## 76. Makers with their own code: things
The tool's new user, tried. Write 40 things down first (props, tools, furniture, vehicles, odd ones; none that a ready generator makes), draw 12 by dice, and give each to a fresh helper of your own on **Opus 5.6** in an empty folder: it writes shape and paint in its OWN Python (numpy, Pillow), writes a .glb, and may use the program only to look, measure and check (`view`, `render`, `check`, `query`), and for heavy work on its own mesh. Give them one sentence of what is wanted and the program's path, no hints. Afterwards ask each: what did the tool tell you that was right, what was wrong or useless, what did you find yourself that it had not said, what did you write yourself that it could have done, what did you wait for. Read their steps too: words and deeds differ. Then look at each piece hard yourself and write down each fault you see that the tool was silent on. Mend what several met; the rest goes in the report as a table: how many, what.
Files: `c/cloud/76/` for their words, and mendings.

## 77. Makers with their own code: people and creatures
As number 76 with 10 living things (a person in plain clothes, an old face, a hand, a dog, a bird, an insect, invented ones): own code for shape and paint; the program for looking, checking, strands, cloth, eyes, bones and a clip. These have been the weakest by far in blind tests: eyes that are paint and not clear, fur like wool, fine detail that is there and badly drawn. Say exactly where in the work each goes wrong.
Files: `c/cloud/77/`, and mendings.

## 78. False alarms on sound models
A finding that is wrong costs more than one that is missing. Fetch 150 good models from official places with free licences (Khronos' glTF-Sample-Assets, Poly Haven, Kenney, Quaternius; keep none of them in the repository) and run `check` and all that judges over each. Sort every finding: true and useful, true and useless, false. Count for each kind. Then mend: no finding of a kind that is false more than once in twenty; thresholds from these files and not from the air; a finding that is true and useless goes. What a maker plainly meant (open edges on leaves and cloth, mirrored pictures, things of one plane) is no fault.
Files: `check/`, `judge/`; new measurements in files of their own. Number 79 works at the other half.

## 79. What it misses
Take 20 sound models (made with the tool, and free ones as in 78), and spoil each in 40 ways an agent does by mistake: a face turned round, a hole, a part 2 cm in the air, one part through another, a wall without thickness, scale ten times off, wrong axis up, normals flipped in one part, a normal map with green the wrong way, roughness all one, colour with light painted in, a stretched picture, a seam that shows, letters mirrored, pictures too small for one part, bones with no weights, a joint in the wrong place, clip that slides or jumps, a far version without its handle, collision that shuts an opening, paths, names. A table: told, told unclearly, silent. Mend the silent ones that a player would see, each in one line with part, place and number, and tried on sound models for false alarms.
Files: a new folder `spoil/` for the script, new files in `check/`.

## 80. One door for one's own code
Whoever writes shapes in Python now goes through a recipe to get anything done to them. Make the short way: one small file `relay_art.py` (standard library and numpy, no more) that hands arrays to the running program and gets arrays back: thin to so many triangles, unwrap, bake high onto low, normals and tangents, cut and join, smooth skin over parts, strands, cloth, bones and weights, far versions, collision, check, look (a picture as an array), write a .glb with materials by name. Each call one line, plain arguments, errors as exceptions that say what is wrong with the array (which triangle, which number). By file or socket, whichever is quicker; large meshes without copying to text. Others are now making single calls take a maker's own mesh (branches `art-c-settle` for cloth, `art-c-fur` for strands, `art-c-eyes`): read those, take their form, do not make a second one. Prove it by making three things with it, start to end, and say how many lines each took.
Files: a new folder `door/`, and its topic in `told/`.

## 81. Bones on one's own mesh
Own mesh in, skinned .glb out, for ten bodies nobody planned and five plain people, made in your own Python and not with the tool: bones found or given by the maker, weights, hard parts whole. Compare each joint bent to what it should be: volume lost, folds, skin through skin, parts left behind. What is wrong is told by joint, with a small picture of that joint bent; nothing when well. See `bones/` (from the last batch), `rig/`; much is there: make it right, short and findable.
Files: `bones/`, `rig/` as few lines as will do.

## 82. Clips judged as the engine plays them
Every check of a movement reads the written .glb and not our own idea of it, so that it works for anybody's file: feet that slide or sink, a jump in the loop, a joint that goes past what it can, parts that pass through each other that did not at rest, a hand that leaves what it holds, stiff all-at-once movement, a body whose weight stands on nothing. By clip, second, part, how far, with one small strip of pictures at the worst moment. Try on free files with skeletons (Khronos, Quaternius, CMU's motion capture) for false alarms.
Files: a new folder `played/`; not `motion/stance.c`.

## 83. A face that moves, on any head
Heavy work a maker's own head needs: from a head mesh and a few named points (eye corners, mouth corners, chin), or found on it: jaw that opens with the mouth's inside there, lids that close with no gap and slide over the ball, brows, smile, and the 52 face shapes engines know by name, made by moving the maker's own skin; checked: lids that do not meet, lips through teeth, skin through the eye, told with a picture. On human heads made four ways, on a cat's, on a goblin's.
Files: a new folder `mimic/`; not `eyes/` or `fig/eye*` (somebody is at them).

## 84. Unwrapping and baking what is one's own
High mesh and low mesh of a maker, pictures out: measured on 20 pairs you make yourself. Rays that miss, a cage that is too wide between fingers, skew at edges, seams on hard edges, too little room between pieces, waves on flat walls, detail finer than a pixel lost, pieces of picture too small for what is seen from near. Find each, tell each by part and place, and mend what the tool itself causes. What a pixel cannot hold is said beforehand: "threads of 0.4 mm, pixels of 1.1 mm: they will be blur".
Files: `paint/bake.c`, new files in `paint/`; not `paint/uv.c`, `paint/pack.c`. A branch `art-c-fine` is at tiles over a part's picture: leave that.

## 85. Pictures that are wrong
A maker's own textures, checked as pictures on the model and not as recipes: colours no real thing has (too dark, too bright, light painted in), roughness of one value or the reverse of what is there, metal half metal, a normal map that is no normal map or has its green reversed, the same noise everywhere at one size, a pattern that repeats where one sees it, edges of pieces that bleed, wear that is alike on every edge, blur where all beside it is sharp. With real numbers for 30 common materials as facts, asked for by name and never shown unasked. False alarms counted on free models as in 78.
Files: a new folder `skin_of/` or another free name. `eye/` (branch `art-c-look`) finds a few of these: read it first, share it.

## 86. How far from the photograph
Own model and a photograph of what it should be: find the camera, lay one over the other, and say where they differ, largest first, in the maker's own terms: "the handle is 12% too long, its bend begins too low; the cap is 8% too wide; the wood is redder and lighter than there". A small picture of the outline difference. What cannot be known from one picture is said to be a guess. Make test pictures by drawing known models with other cameras and spoil the model by known amounts: is it found, and is nothing told when nothing is wrong?
Files: `match/` if it is there, else a new folder `beside/`; `photo/` as few lines as will do.

## 87. Ready for a game, from any .glb
All that an engine wants beyond the look, for a file from anywhere: collision that fits and leaves openings open (convex pieces, few), a second set of picture places for baked light, pivot and axes, true size, names, sockets, one material where one will do, pictures packed, budget for hero, prop and background. One call says what is missing and does it when asked. Unreal first. Far versions are somebody else's just now.
Files: a new folder `ready/`; not `built/`.

## 88. Fall, break, pile
Heavy work on own meshes: things let fall until they lie (books, bottles, bones, rubble, coins in a chest) so that nothing floats or sinks in; a mesh broken as its stuff breaks (glass, wood along the grain, stone, plaster off brick, bent sheet) with inner faces that can be painted; dents where it was hit. In: any closed meshes; out: where each lies, or the pieces. See `shatter`, `physics`, `wreck` first. Thousand coins in under a minute, nothing deeper in another than a hundredth of its size.
Files: where these are now.

# What it says

## 89. Three hundred mistakes
Write 300 wrong uses an agent makes (wrong name, wrong order, metres for centimetres, a list for a number, a part that is not there, an empty choice, a file that is cut short, NaN in an array, options that do not go together), from the calls' own lists and by dice, over all calls. For each: is it refused, in the right line, with words that lead to the mending in one step? Or taken in silence, which is worst? Mend by kind and not one by one. Unknown options are always told, with the nearest that is there.
Files: `call/`, and the words where they are. `told/` pages stay.

# Sound

## 90. The new C, read by one who trusts nobody
What came in since the last such reading: `edit/ retopo/ bones/ keys/ brush/ comb/ open/ hull/ others/`, `solid/spare.c`, `solid/sparse.c`, `solid/brushes.c`, `mesh/sights.c`, `paint/pack.c`, `paint/shelf.c`, `render/` (glass, the tree of triangles, cleaning), `folk/`. Every number from outside that becomes a size or an index, sums that can overflow, memory opened and not closed on any way out (one such was found today in `paint/bake.c`), what lives in which arena, locks, what happens when a call fails half way. And **joins**: two changes each right alone and wrong together (today: what one session poured on the shelf lacked the seal another had changed, so nothing was found again and only one test knew). clang-tidy, both analyzers, cppcheck. Each fault with a test that fails before.
Files: mendings anywhere, small.

## 91. A night of fuzzing, the new parts
As number 69 (its report: `c/cloud/69.md`) for what came since: every new folder's calls, any .glb and .npz handed in as one's own mesh with NaN, infinite, empty, a million points in one place, indices past the end, layers of the wrong length; whole recipes by dice; the service's messages. New targets where coverage shows none reach. Under the checkers for memory, unset memory, races, undefined.
Files: `fuzz/`, and mendings.

## 92. A service that runs for days
Six agents at once on one service for hours: builds, looks, exports, checks, edits, calls that are cut off, a client that dies, a full shelf, the clock turned, two roots, the program replaced while it runs. Watched: memory that grows and never falls, files and threads left open, answers mixed up, locks waited for, one agent's long job that stops the others' small ones. And **what is kept**: everything asked twice must come from the shelf the second time and be the same to the byte; find all that is made anew each time or, worse, old when it should be new.
Files: `service/`, and mendings.

# Is it all as it was

## 93. Against the Rust: the quoted recipes
The C version was proven equal to the Rust at `art-c-as-rust`; three hundred merges came since. Build the program of `art-c-as-rust` and that of `art-c-cloud4`; `c/answers/two.sh` over all of `c/answers/quoted.txt` (some 540; in pieces of 60, few at once). For each that differs find the commit that made it so (`git log -S`, or programs of the `art-c-joinN` branches between, by halves) and whether that was meant: the commit or a report in `c/cloud/` says so. The end is a table: which, what differs, which commit, meant or not. Look at pictures of both for the 40 that differ most: better, alike or worse? What is worse and not meant is a fault: mend it.
Files: `c/cloud/93.md` with the table, and mendings.

## 94. Against the Rust: the whole recipes
As number 93 for the recipes in `recipes/` and `tests/whole`, `tests/mixed` (saint, sea, serpents, street, town, valley, wood, world and the rest): larger, one at a time, 6 to 13 GB each. If a machine is too small for one, say which.
Files: `c/cloud/94.md` with the table, and mendings.
