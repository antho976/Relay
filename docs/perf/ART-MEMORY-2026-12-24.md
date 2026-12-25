# What `relay-art serve` holds, 2026-12-24

22 different subjects one after the other in one daemon: nine painted people and beasts (two at 4096 px), eight of
`crates/relay-art/recipes`, a castle, an oak, two rocks, a valley. Each is built, pictured as a draft and, but for two, reviewed; 5.5 s
later the program's own memory (`RssAnon`) is read. Four cores of a shared machine with 16 GB that told the daemon it has 32,
release build without LTO, no graphics card. Before: `9b55731`. After: `1a91d04`.

| After | Before MB | After MB |
| --- | ---: | ---: |
| 1 person | 821 | 820 |
| 5 people | 4,206 | 1,985 |
| 9 figures | 5,191 | 1,981 |
| and the saint, 13 materials at 4096 px | 6,457 | 3,930 |
| and eight sculpted props | 7,595 | 4,313 |
| 14 subjects | 5,324 | 1,531 |
| 19 subjects | 5,812 | 1,519 |
| 22, the valley last | 9,409 | 4,097 |
| the same, 100 s later | not read | 2,593 |
| the most it had at any time | 11,318 | 6,895 |

What it was, after all 22: each store emptied in turn, and what the C library said it had given out before and after.

| Store | MB | Its cap before |
| --- | ---: | --- |
| Models and pictures unpacked for renders (`render/keep.rs`) | 2,633 | a tenth of the machine's memory, 90 s |
| Assets, parts (`cache.rs`) | 1,946 + 1,068 | an eighth of the machine's memory: 4 GB of 32, not the 1 GB it reads as |
| Marks on skins (`Engine::hides`) | 984 | 12 of them; an ogre's alone is 629 |
| Bodies as reviewed (`review/body.rs`) | 621 | 24 of them, each holding its whole model |
| Figures (`Engine::bodies`) | 415 | 12 of them |
| Bakes and their noise (`tex::Kept`) | 399 + 394 | 300 and 384 MB |
| Bodies clothes were made on (`rig/make.rs`) | 361 | 6 of them |
| All others together | 730 | by number or by bytes, each its own |

`stats` showed parts and assets alone: 0 bytes after nine figures that took 5 GB.

One small change at a time, the middle of four, after a few models were made; then its memory.

| Edit, then `build` / `render` draft | Before s | After s | Before MB | After MB |
| --- | ---: | ---: | ---: | ---: |
| a person's skin colour | 2.97 / 1.36 | 3.28 / 1.60 | 3,397 | 2,448 |
| a clip's speed | 0.74 / 1.37 | 0.74 / 1.54 | 3,761 | 2,416 |
| moss on a rock, 4096 px | 11.46 / 2.87 | 12.61 / 2.86 | 5,800 | 4,271 |
| the colour of a knight's plate, 4096 px | 37.62 / 5.31 | 40.28 / 5.21 | 8,324 | 5,482 |

Those were run one version after the other, which on this machine differs by as much by itself. With both daemons up and each edit made
in one and then the other, their order changing each time:

| Edit | Rounds | Before s | After s | Quickest before | Quickest after |
| --- | ---: | ---: | ---: | ---: | ---: |
| a person's skin colour | 12 | 3.06 / 1.51 | 3.16 / 1.50 | 2.80 / 1.27 | 2.94 / 1.34 |
| moss on a rock, 4096 px | 5 | 11.77 / 2.97 | 11.92 / 2.87 | 11.17 / 2.61 | 11.10 / 2.70 |

The files that a person, Home, the modelling recipe, a castle and a cliff export (46) are the same byte for byte in both, and again in
the new one after what they were made from had been let go of.

**What it costs.** A model left for others is no longer there to come back to: the first build after going back to a person was
16 s here where it had been 0.03, and as quick as ever from then on.

**What is left.** Most of what repeated edits at 4096 px still hold is `render/keep.rs`, which keeps the unpacked pictures of every
version of the last 90 s. Known to the same limit as the rest, with `rig/make.rs`, the rock's edits end at 2,982 MB and the knight's at 4,525.
