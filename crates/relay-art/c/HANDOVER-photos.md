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
