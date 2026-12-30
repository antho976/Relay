DONE 12:53, 30 Dec 2026 84c883b02 (the last commit of code)

1. Table, 31 real asks (31 makers' models, 8 pictures), judged by me on overlays. Before: 4 answered, 17 undecided, 10 refused with words for a person; of 22 firm words 20 were false or worthless, and the torch guesses too.
2. Now: 16 answered (4 backpacks, 5 barrels, 4 potions, 3 torches), 15 undecided, 0 refused. 17 firm words of form: none I judged false. 7 of colour, all plausible; the 2 on coals are the fire's light.
3. This is no blind test: the thresholds were set on these same pictures, and I judged them alone. Expect some false words on new ones.
4. Barrels: the lid places were false, an effect of the camera. True is that they stand too far apart: said for 3 of 5 (19-20 %, I measured about 14 %), for 2 only as a guess.
5. Undecided: 2 boats, 3 cats, 2 ruins, 8 soldiers: the picture cuts the thing off. 4 soldiers are asked front or back though a face is seen. Each says what to send back, with this picture's numbers.
6. Sending back: points (one cat) gave a camera and 2 likely places, but also 1 false colour word, NOT mended: it took the white ground for fur. A box was broken (it let the next bag in) and is mended. Turn helped 1 soldier of 8, no boat, no cat.
7. Spoiled, 8 models: 4 found by part: 465 mm (true 444), 369 (374), 884 (880), 62 (60). Rings 20 % too wide only by place. Not found: a roll 25 % too high, a clear bottle 20 % too tall, a helmet 20 % too large.
8. The drawn trial of 86, camera found anew each time: 47 of 59 found (before 48), 14 other words beside them (18), 0 undecided (3); two faults at once 23 of 28 (23).
9. Time on 4 threads, busy PC: 2 to 8 s, one ruin 17 s. Before 14 to 28 s, ruins 156 to 167 s (those on 1 thread).
10. Run on the final code: six checkers over beside, photo, review, told: all clean, 113 runs. Fuzz beside 600 s: 795 runs, nothing found. gcc over all changed files: clean, without its analyzer there; check.sh ran the analyzer.
11. one.sh was run before the last small changes to fit.c and sure.c (19 ok); check.sh ran the same lines after them.
12. NOT run: other parts' tests, cargo, a graphics card, the points on boat, ruin and soldiers. There is no test of its own for sure.c, the row of barrels or the box.
13. C memory bug: one, mine, never committed: two lists not set to {0} before use, a crash in many asks. Neither compiler's warnings told. None met in what was there.
14. A maker should not trust: silence about clear glass, flame, smoke, or dark things before a dark wall; colour words at fur's edge or in firelight; the exact number for things in a row; a lens over 1000 mm.
15. One slip: a cd failed (my folder in the shared scratchpad had become a file), so an rm -rf .relay-art and two copies ran in this worktree. Nothing was there to lose; the copies are gone.

# `match` on real photographs: what is left

Tried on 31 makers' models of round 7 (`round7/runs/<word>/out.glb`) with the real picture of each asset, every word judged by eye on the two laid over each other.

## How it goes now

- `photo/call.c`: `one_of` takes the likest of several things in a picture (the whole is asked too); `grown` finds the outline anew round the model once lines within say the camera is about
  right, and keeps that only where it fits plainly better; `to_send` writes the text to send back.
- `beside/fit.c`: a camera fits when 0.8 of the outlines lie near (`STANDS`), however many true faults there are. A fault is said only if the picture's own edges bear it out (`BORNE`), or if it
  takes most of what is off there away. `turned_same`: a table is not asked for its side.
- `beside/sure.c`: which places on the outline may be told. All thresholds of it are there, each with its reason.
- `review/cut.c`: a box holds, and in a tight one the ground is read from the whole picture's rim.

## What is left, the most useful first

1. **Soldiers, 4 of 8**: front or back is asked though anybody sees a face. The colours within (`aim_inner`) tell too little on dark gear. With `"turn": 0` said, tried on an earlier
   build of the day, most still had no camera that fits: the picture is cut at the chest and the models are whole.
2. **A thing that runs out of the picture** (boat, cat's head, ruin, soldiers) has no camera by its outline; points help. Tried once, on the cat `munenugo`: six rough points (eyes, nose,
   mouth, ear tips) sent back as the answer asks gave a camera and two places that look right. But the lens came out at 2127 mm, and one colour word was false: "darker, redder, photo
   #fbfaf9" is the white ground behind the ear's fur. Colours by place (`photo_toned`) should keep off the outline of fur. Boat, ruin and soldiers were not tried by points.
3. **Things in a row** (barrels): how far they stand apart is said too large (19 to 20 % where I measured about 14 %): the picture is put together of four, each by a camera of its own.
   Two models of five are taken for seen aslant, and the true word stands in `guess` only.
4. **Not found among the spoiled**: a bed roll 25 % too high, a bottle 20 % taller (clear glass, grown outline), a helmet 20 % larger. In all three the camera or the outline gives way.
   Rings 20 % too wide are told by place, not as a part.
5. `sure.c` leaves out "too much" where 0.3 of what lies near is as dark as the wall. True ones lie at 0.24 and 0.27, the false one at 0.32: a thin line, set on these same pictures.
6. Colours of glowing coal and of metal under coloured light are told ("bluer and greener"): true of the pictures, but it is the fire's light, not always the stuff.
7. The drawn trial (`beside/trial.py`, now with `"camera": "new"`): 47 of 59 found, 14 words beside them, none undecided; before 48, 18 and 3. Two at once: 23 of 28 both times.
