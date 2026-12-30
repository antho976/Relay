DONE 13:32 25b5275c2

- Broken walls are weighed now (`crack/weigh.c`): what the mortar cannot carry falls, with what rests on it, and comes back as pieces that fell. Wall ends step in and out
  by a brick; nothing hangs on one brick any more.
- Plaster is one scalloped sheet with a few cracks, its under coat showing in a band of uneven width (`band=`), and none without a wall behind it. The shards are gone.
- Wood splits along its grain into long splinters, with cracks running on into both ends and loose slivers.
- Mortar lies in all joints; before, those away from the break gaped.
- Pictures, in ~/.local/share/relay-art-lessons/non-procedural/round7/tries/heap2: `four.png` (photo, by hand, before, now, same cameras) and `look_near_own_lit.png`
  (wall end of 3 m, wall with a hole, what fell, a snapped joist).
- Triangles, same house: wall end 35,000 to 24,000, its plaster 26,000 to 15,600: a third less, not half. The new `tris=` does it by making far bricks plain boxes. To
  reach half, the wall away from the break would have to be a flat face with a picture of bricks. The whole house is at 303,000 against the brief's 250,000.
- Seconds: a wall of 1,400 bricks up to about 2, with tris= 3 to 6; the house's wall end 3, its twelve coats 1 (before 28); a wall of 13,700 bricks 7.
- New test `crack weight`: walls broken by dice, then judged by a second, separate reckoning. With the weighing switched off 43 of 60 failed; with it all pass. The second
  weighing from the start still differs on 1 to 2 walls of 100, which the test allows (1 in 20).
- Run: the six checkers on crack, door and told, all clean; fuzz door: 5,197 runs in 10 minutes, no fault. Not run: checkers on other parts, the recipes' comparison.
- Faults met: no memory bug of C (no read or write out of bounds). One harmless call on an empty list in my new code, found by the checkers; and an old endless loop in
  `crack/apart.c` with absurdly large numbers. Both mended.
- Still weak: plaster and boards are not weighed, only held where something is behind them; no load from floors or roof; stone is not weighed.

# ra.heap and ra.broken (branch art-c-heaps, 30 December)

What it does and how it is called: `told/heaps.txt` (topic heaps). Where it is:

- `physics/heap.c`: a net of heights of ground and walls; sand thrown about each place, slid down to `steep`; what lies deeper than `cover` is the core; the rest
  falls in lots of up to 700, each onto what lies already and is still. Pieces that still move go on in the next lot. `physics/seen.c`: how much of a piece shows
  (pictures from 14 sides), and which triangles anybody sees (rays).
- `door/heap.c`, `door/breaks.c`: the jobs `heap`, `shown`, `broken`. `door/heap.py`: the Python side, set behind relay_art.py by `door/files.c`. `tris=` is met there:
  unseen sides go, then lighter pieces (`fewer` to .3), then pieces go, the most covered first.
- `crack/torn.c`: bricks (a list, or one mesh cut into bricks), stone, glass. `crack/flake.c`: plaster. `crack/split.c`: wood.
- `crack/weigh.c`: what of a broken wall stands. Stiff blocks on joints of mortar; own weight, and a small shove either way along the wall; a joint asked for more than
  it bears cracks and only presses from then on, or lets go; what is joined to nothing that is held falls, and what lay on it. A brick with no sound joint that lies on
  others from end to end stays, and its weight counts on them. Solved by conjugate gradients with a coarse grid of patches (without it 2000 steps on a tall wall).
  `torn.c` tries up to five ways to break and takes the first where no more than a fifth falls by weight. Strengths are the `WEIGH_` numbers in `weigh.h`.
- `door/heap.py`, `_plainer`: `tris=` for a wall. `_squared`: a brick as its own box.
- `physics/world.c`: pairs are looked for from what moves only; static ones never meet one another. Recipes are to answer as before.

The trial: `~/.local/share/relay-art-lessons/non-procedural/round7/tries/heap2/`: `b.sh` builds the program, `run.sh house3.py new.glb` the house (35 s), `end.py` its wall
end alone, `four.py` lays `four.png` together, `near.py` two walls of 3 m near by, `w.py` wood, `h.py` a large wall. Draw with `taskset -c 0-2 round7/kit/look ruin <glb>
lit near=..`: it takes every core otherwise.

Weak or left:
- The house is at 303,000 triangles, the brief's limit is 250,000: the slabs are 65,000 of them, the rubble 50,000. The wall end is 24,000 (was 35,000), its plaster
  15,600 (was 26,000): two thirds, not the half asked for. 10,000 of the wall end is mortar, now in all its joints. The next step would be a flat face with a picture
  of bricks for what is away from the break, with single bricks only in the last half metre.
- `tris=` goes no lower than it can unseen; a wall may come back with more than was asked for.
- Weight: 1 to 2 walls of 100 lose a few bricks more when what stands is weighed anew from the start: it depends a little on the order in which joints crack.
  No wind, no floor or roof load, nothing out of the wall's own plane but its own weight.
- A mesh cut into bricks, 13,700 of them: 7 s. Weighing is by one thread.
- Plaster is not weighed: it holds where there is a wall behind it. Boards are not weighed either: a board is held where the maker holds it.
- Stone and glass break as before and are not weighed.
- Within a small `tris=` a heap shows its core between the bricks, and has few chips. Great lumps are let fall by themselves after the rubble.

Checked: `check.sh crack door told` all clean on the code as pushed; `fuzz/run.sh door 600`: 5,197 runs in 10 minutes, no fault. `torn` says the same on 1 and 8 threads. gccfirst (FAST=1) was
clean before the last small changes; check.sh built all with gcc and its analyzer after them. Not run: check.sh over the other parts, `answers/two.sh`, Windows, Mac.
