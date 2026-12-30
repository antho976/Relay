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
`run.sh house3.py new.glb 60000`, `comp.py` lays `three.png` together, `t1.py` a slope of 17 m, `t2.py` walls, plaster, wood, stone each alone.

