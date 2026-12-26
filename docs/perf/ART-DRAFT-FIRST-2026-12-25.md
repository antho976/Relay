# relay-art: a draft first after a change of shape, and hair on the card, 2026-12-25

The recipes, edits and way of `ART-EDIT-SIX-2026-12-25.md`: a daemon under 6 GB with 4 threads, a Ryzen 7 9800X3D, RTX 4070, release build **without LTO and with overflow and
debug checks on**, before and after alike. Before: art-wave7 merged into art-swift2 (`3a9f3c7e0`). **The machine was never quiet** (load 11 to 73, all jobs held to 12 to 15 threads, other
programs on the card), so seconds swing by three times and more; the load stands beside each. One run of each. The build as it ships (LTO, no checks) was **not measured**: its compile was
stopped after 17 minutes to make room for the tests.

"Draft" is when all pictures of the call lie there as drafts: made by itself in the same call, or, in the rows "a length, draft asked", the whole call with `draft=True`.

| Picture, then | Build | Draft s | Whole call s | CPU s | Load |
| --- | --- | ---: | ---: | ---: | ---: |
| knight: nothing kept | before | - | 174.1 | 309.3 | 22 |
| knight: nothing kept | drafts, hair as before | 31.7 | 130.0 | 332.2 | 25 |
| knight: a length, draft asked | before | 56.7 | - | 131.9 | 11 |
| knight: a length | drafts, hair as before | 34.2 | 175.9 | 326.0 | 33 |
| face_w: nothing kept | before | - | 155.7 | 217.4 | 32 |
| face_w: nothing kept | drafts, hair as before | 214.6 | 405.8 | 431.6 | 36 |
| face_w: nothing kept | drafts, hair | 45.5 | 307.9 | 311.0 | 32 |
| face_w: a colour | before | - | 66.0 | 22.7 | 27 |
| face_w: a colour | drafts, hair | - | 36.9 | 25.8 | 29 |
| face_w: a length, draft asked | before | 15.9 | - | 31.0 | 26 |
| face_w: a length | drafts, hair as before | 22.0 | 570.5 | 574.8 | 56 |
| face_w: a length, draft asked | drafts, hair | 24.4 | - | 29.7 | 34 |
| typewriter: nothing kept | before | - | 61.1 | 107.4 | 50 |
| typewriter: nothing kept | after | 27.0 | 85.9 | 124.7 | 73 |
| typewriter: a colour | after | - | 14.9 | 8.6 | 73 |
| typewriter: a length, draft asked | after | 13.1 | - | 15.8 | 73 |
| walk: nothing kept | before | - | 193.9 | 278.7 | 37 |
| walk: nothing kept | after | none | 233.9 | 285.1 | 57 |
| walk: a colour | after | - | 17.4 | 20.1 | 58 |
| walk: a length, draft asked | after | 39.8 | - | 41.5 | 57 |

"Drafts, hair" is after but for the smallest piece of a path's work (`MANY`), which came last. No draft made by itself was there within ten seconds. The walk's picture is a sheet, of which
none is made by itself. The wolf and the dress were not measured. In one run of the face the rays down to its detailed mesh took 187 s where they take 1 to 17; it was not met again and is not explained.

Hair, the face's three pictures (whole, two close-ups) at 1000 x 1300, milliseconds the card was at work on them by its own timestamps, samples alike:

| Paths sent as | whole | close 1 | close 2 |
| --- | ---: | ---: | ---: |
| before: 16 steps, pace not learnt | 9357 | 19879 | 16012 |
| the same, later | 14770 | 20587 | 16412 |
| 16 steps, pace learnt | 16812 | 13973 | 18872 |
| the same, later | 4510 | 10627 | 9962 |
| 8 steps, pace learnt, 5 ms a piece (taken) | 3465 | 8127 | 6368 |
| 8 steps, 8 ms a piece | 3348 | 7063 | 5649 |

What it waited for was work: some 4000 paths went out at a time, about a tenth of what fills this card (64 W of 200 at "97% busy"), because its pace was only learnt from pieces larger than it was ever given.
Where others use the card too, a close-up still took 10 to 12 s, and one was stopped by its two minutes with 26 of 64 samples; pieces have four times the least size since, which was not measured again.

Finished pictures before against after: the face's (with its colour changed), the typewriter's three and the walk's sheet are the same to the pixel; the knight's, before the hair's part, by 13 of 255 at most on single pixels of one. Of
the face with nothing kept, one of three differs: the one the clock stopped. The wolf's and the dress's were not compared.
