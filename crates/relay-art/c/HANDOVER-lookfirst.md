DONE 2026-12-30 13:43 1057759dc

1. The cat with its strips turned back to try: `look` now says first "47289 of the 47892 faces of Fur look the other way than their own normals: a game lights them from behind .. wound
   backwards: swap two corners of each". With only half turned it says so too. The right cat has no such line. `view` of a .glb says the same.
2. `look` and `view` tell at most three great faults: faces against normals, backs that show, no UVs, unreadable picture, all metal unsaid, green turned over, size, and NaN (which `look` was silent on).
3. False words: 145 files (113 sound, 32 makers') give 5 lines, all "green points down"; a second measure says all 5 are true, one of them seen by eye. None about winding, UVs or size.
4. `against` in `check`: 14 of the 113 sound models lose their quiet word; the other checks answer the same as before on all 145 (compared before the NaN lines were added).
   Strips or cards with bent normals are no fault; a part turned by .15 of itself and .02 of the whole is.
5. Seconds, the cat, three runs each, busy PC: `look` 4.9 to 6.1 before, 4.7 to 5.6 now; `view` 0.57 to 0.70 before, 0.64 to 0.91 now.
6. fewer(tris=, keep=) from Python: asked for 4 and 16 times the triangles in one place, a ball has 4.0 and 16.3. It takes tris= only, not error=.
7. `look(photo=)`: until the photo's camera is known it lies there once, and views keep their size. A last row can still have room left. `export <recipe>` goes to export/<recipe> and says so.
8. told: hair.txt (strips laid by hand), materials.txt (glass over an eye). Clear by transmission and grey film by BLEND were seen in look and render; for Unreal only its importer's code was read.
9. Run: tests of probe skin_of onlook sight solid door told service on the final code, all pass; check and eye before the last NaN change; the six checkers over probe skin_of onlook solid door, all clean;
   gcc's analyzer over the changed files alone. Not run: the six checkers over service, sight, check, eye, told; the fuzz part; Unreal itself; the whole test suite.
10. No fault met was a C memory bug.
11. Weak: `look` still says a false "drawn on: Head: cracks or chips are only in its colour" on the cat's painted coat (older, c/caught). No sound set of fur strips was at hand, so wrong fur is
    proven on turned copies of one cat. `view` still says only "expected value" for NaN in a file's JSON.
12. Joining: git merges cleanly with heaps2 and photos; it conflicts in texts and service/test.c with frontpage, in door/ with onebody and join66, in recipe/key.c with eyes2 (not changed here).
13. Deleted by mistake as mine: target/kept and target/one of this worktree. The folder is older than this task, so some of what lay in them was earlier workers' (kept objects, test programs and
    their logs from one.sh). Both are made again by building; the next build here is a full one (some 5 minutes). Everything else in target/ was left.
14. The judge's list is below; the best one to measure next: a colour border between two stuffs with no step in the form (plaster on brick).

## What is done
- `look`, and `view` of a .glb, tell the great faults of the file themselves: at most three lines, the worst first, each with its mending; before what a stranger finds wrong.
  All else stays with `check`. Measured by `probe/great.c` out of what probe/ and skin_of/ had. What is told: nan, nan_uv, normals, against, hole / one_sided / inside_out / turned /
  through, uv, picture, metal_unsaid, normal_green, normal_mirrored and other normal_ kinds (not normal_mixed), size (over 2 km, under 1 mm). `look` also says "10, 100, 1000 times
  too large" against size= and once when it jumped since the last look.
- `against` is another measure now (`probe_ways`, probe/form.c), for `check` as well: what a face is to its own normals (cos under -.5) and not to its neighbours. A both-sided stuff
  with leaning normals and a few turned ones is meant so; a face that is there both ways round is meant so; nearly all of a part turned is a fault.
- `fewer(tris=, keep=)` from Python; `look(photo=)` lays a photograph without a camera once; `export <recipe>` goes to export/<recipe>; told/hair.txt: strips laid by hand; told/materials.txt:
  the glass over an eye.

## Bounds, and the most that any sound model has (113 of Khronos and Poly Haven, 32 makers')
Share of the surface or of what one sees; the bound; the most met: hole .05, .0022 | sheet .05, .0213 (fokodopa) | inside .02, 0 | turned .02, .0001 | through .05, .0003 |
against .02, .0207 (SchoolDesk: a part has to have .15 of itself turned as well, so nothing is told) | normals 0 or none .02, 0 | size 2 km and 1 mm, .02 m to 39.8 m.
The cat's fur: .907 with all strips backwards, .488 with half of them.
A line on 5 of the 145, all "green points down": AntiqueCamera, DamagedHelmet, DiffuseTransmissionTeacup, medical_box, russian_food_cans. True by a second measure (curl of the picture at
five sizes) and, for the cans, by eye; the other three kinds of picture were not looked at one by one. `test_measure.c` prints all this: build by hand, as its head says.
`check` over the same 145, before and now: only `against` is another. Gone from the quiet `maybe` of 14 sound models (croissant, garden_gnome, jerrycan, crates, chair ..) and vabovole;
on makers' models munenugo 469 -> 399 faces, rabezazu 983 -> 980, femugena 133 -> quiet.

## What a strict judge sees at once and `look` is silent about (six models, `look` as it is now, 30 Dec)
Only looked at by one pair of eyes, mine. "Measure": whether a true one seems possible at all. None was built.
| Model | Seen | Measure |
|---|---|---|
| cat rabezazu | a tube of a body, no shoulder blade, no elbow, legs like posts | no: needs to know what a cat is; only against a photograph or a sound cat's outline |
| | the white bib ends in a hard edge, like a scarf | hardly: many real coats do |
| | fur in blots, all locks of one size and one width | perhaps: spread of strips' lengths and widths in one stuff; must be tried on sound fur, of which there is little |
| | eyes stare: no upper lid over the iris, no shadow of a lid | perhaps, for a part called eye or cornea: how much of the iris's rim is covered (eye/orbs.c has the parts) |
| | muzzle without pads, ears bald and pink inside, feet like socks | no |
| boats lanimogu, femarolo | the sail's colour is blotches with no reason: not along seams or folds | no |
| | the float is a smooth sausage in clay beside a hull with planks: detail in one place, none in another | perhaps: relief and edges per metre of each part against the median part; sound models have plain parts too, so say it only of large ones |
| | the painted band's pattern is noise, not a pattern | no |
| | lashings are rings that do not go round both poles | perhaps: a ring of rope that touches one body only; needs contact of parts, which probe_turned nearly has |
| torch nokovule | the flame is thin sheets, seen from the side as lines, and lights nothing | yes for sheets: few planes, all upright; the light is the scene's |
| | coals all of one size and glow evenly | perhaps: sizes of loose pieces of one stuff |
| | handle: grain, leather and iron in one brown | hardly: contrast between stuffs side by side; real old things are so |
| ruins vabovole, fokodopa | plaster falls off in rounded islands like a map, with no edge of plaster in the clay | yes: a border between two stuffs in the colour with no step in form or relief (caught/ does this for marks; here for borders). The best one to try |
| | the side wall is one flat sheet; its brick is the picture's alone (vabovole) | yes, the same measure |
| | floors end in saw teeth of bricks all alike, tops of walls too | perhaps: how often the same step comes back along an open edge |
| | dark round spots all over the brick at even distances (vabovole) | yes: the picture repeats, or spots as even as dice throw them; caught/strewn does it for light ones, not for dark |
| | rubble lies in a ring with bare ground beyond, and single crumbs float on nothing | in_air does the second, in `check` |

## Weak, and left
- **A word of `look` that is not true** (it was there before): "drawn on: Head: cracks, grain or chips are only in its colour" on the cat, whose Head is painted with a coat's stripes.
  caught/tell.c tells it; a coat's colour is no crack. Told on fur it should be silent; not changed, for its bounds are another's and there is no set of sound painted coats to try it on.
- `against` tells a part from .15 of itself on and .02 of the whole: one small part wound backwards in a large model stays with `check`.
- A both-sided model with faces and normals both turned over is told by nothing: it looks right in every viewer, and only collision and shadows from one side know.
- All bounds come from still props; there are few sound models with strips of fur among them, and no other maker's fur that was wrong by itself: the backward ones were made by turning a right one.
- `keep=` takes tris= only, not error=; a model whose own triangles are too large in that place cannot get more than it has.
- `view` of a file with NaN in its JSON says "expected value at line 1"; `look` and `check` say what it is.
