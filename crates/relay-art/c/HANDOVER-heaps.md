# ra.heap and ra.broken (branch art-c-heaps, 30 December)

What it does and how it is called: `told/heaps.txt` (topic heaps). Where it is:

- `physics/heap.c`: a net of heights of ground and walls; sand thrown about each place, slid down to `steep`; what lies deeper than `cover` is the core; the rest
  falls in lots of up to 700, each onto what lies already and is still. Pieces that still move go on in the next lot. `physics/seen.c`: how much of a piece shows
  (pictures from 14 sides), and which triangles anybody sees (rays).
- `door/heap.c`, `door/breaks.c`: the jobs `heap`, `shown`, `broken`. `door/heap.py`: the Python side, set behind relay_art.py by `door/files.c`. `tris=` is met there:
  unseen sides go, then lighter pieces (`fewer` to .3), then pieces go, the most covered first.
- `crack/torn.c`: bricks (a list, or one mesh cut into bricks), wood, stone, glass. `crack/flake.c`: plaster.
- `physics/world.c`: pairs are looked for from what moves only; static ones never meet one another. Recipes are to answer as before.

The trial: `~/.local/share/relay-art-lessons/non-procedural/round7/tries/heap/`: `house3.py` (vabovole's house with rubble, a wall end and its plaster by these calls),
`b.sh` builds the program, `run.sh house3.py new.glb 60000`, `comp.py` lays `three.png` together, `t1.py` a slope of 17 m, `t2.py` walls, plaster, wood, stone each alone.

Weak or left:
- Within a small `tris=` a heap shows its core between the bricks: 40 bricks to a square metre hide it, about 400 triangles. The house stands at 316,000 triangles,
  the brief's limit is 250,000: the rubble is 50,000 of them, the wall end 35,000, its plaster 26,000 (`fewer` stops at some 4,000 a sheet: every crack is an edge).
- A chip costs as many triangles as a brick, so within `tris=` there are few chips; dust and grit are the picture on the core.
- A broken wall end keeps whole courses: seen close, some lumps are held by one brick. No weight is reckoned, only what touches what.
- Wood is snapped through; it does not split along its length into long splinters as a torn joist does.
- Great lumps are let fall by themselves after the rubble (told so in heaps.txt); in one go with it they are kept from spots with little room.
- `three.png` was drawn before the last two changes to `crack/torn.c`; both leave a brick wall and plaster within ordinary measures as they were.

Checked: `check.sh` over door, crack, physics, told and fuzz: clean, but for one signed overflow in `grouped` (`crack/torn.c`), mended, and crack run again clean.
door's six builds are from before the last two changes to `torn.c`; after them only its `jobs` and `spoilt` in the plain build.
`fuzz/run.sh door` for 20 minutes, 16,070 runs: no fault; one slow input (9 s alone with the checkers in): the job `bones`, not the new ones.
`answers/two.sh` on 21 recipes with physics, shatter or crack: 1275 files, none unlike. gccfirst (FAST=1) on the final code: clean.
