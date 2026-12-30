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

CHECKED
