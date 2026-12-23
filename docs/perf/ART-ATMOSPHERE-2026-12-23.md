# relay-art atmosphere and materials, 2026-12-23

First numbers for air in `art_render`, the flipbooks of `art_effect`, films and see-through cloth (`docs/ART.md`,
Atmosphere). A Ryzen 7 9800X3D (8 cores, 16 threads), release build without LTO, each run in a new process (`--local`),
pictures not taken from the cache, the best of three by the clock, **while other builds used 12 to 27 threads**: CPU seconds
are the steadier number. Defaults unless said: noise 0.04, 256 samples at most, cleaned.

| Picture | Size | s | CPU s | Peak MB | Samples a pixel |
| --- | --- | ---: | ---: | ---: | ---: |
| Hall with pillars, haze, censer with incense, beams from behind | 1024 x 1024 | 6.2 | 74 | 385 | 16 |
| The same, `draft=True` | 512 x 512 | 2.1 | 27 | 131 | 16 |
| Body in gold and white, `mood="saint"` (haze, motes, halo) | 1024 x 1024 | 1.9 | 21 | 377 | 18 |
| The same, `draft=True` | 512 x 512 | 0.6 | 5 | 153 | 16 |
| Dish of incense, close | 700 x 1000 | 2.6 | 36 | 266 | 16 |
| Veil before a post, lit from behind | 700 x 900 | 5.7 | 84 | 218 | 21 |
| Body behind a veil, `mood="saint"` | 720 x 1000 | 4.4 | 61 | 310 | 18 |
| 18 balls, one of each kind of material | 1200 x 800 | 5.1 | 69 | 235 | 22 |
| The body going round, 24 frames, .mp4 | 24 of 320 x 460 | 8.6 | 105 | 762 | 17 |

| Flipbook, 64 frames | Size | s | CPU s | Peak MB |
| --- | --- | ---: | ---: | ---: |
| fire | 2048 x 1024 | 6.5 | 74 | 704 |
| fire, `size=1024` | 1024 x 512 | 3.3 | 34 | 266 |
| torch | 2048 x 1024 | 4.0 | 43 | 464 |
| smoke | 2048 x 1024 | 11.6 | 93 | 717 |
| steam | 2048 x 1024 | 8.8 | 103 | 1061 |
| explosion | 2048 x 2048 | 5.8 | 62 | 931 |
| magic | 2048 x 1024 | 7.8 | 95 | 789 |

What did it, by what it saved:

- **Sheer cloth drawn as both, not by chance.** A path of the eye that meets a veil goes on through it and is lit on it, each
  weighed by its share, instead of one or the other by a throw of dice. The veil before a post: 49 samples a pixel before, 21 after,
  and no speckle left for the cleaning to smear.
- **Points no finer than the pixels.** A frame of smoke is laid on a grid as fine as its pixels, no longer a quarter finer:
  20.3 s and 202 CPU s before, 11.6 s and 93 after, 1286 MB and 717. Side by side the frames look the same.
- **A draft of a picture with a size of its own is small too.** The hall's draft was drawn at the recipe's 1024 px:
  4.5 s and 60 CPU s before, 2.1 s and 27 after.

What air costs, on the hall (same samples a pixel in all three):

| Hall | s | CPU s |
| --- | ---: | ---: |
| no air | 2.4 | 26 |
| with haze | 3.0 | 36 |
| with haze and the censer's smoke | 6.2 | 74 |

So the smoke is the lead for tuning: half of a hazy picture that has some. It is kept for the life of the process, so the
second picture of the same smoke from the daemon does not pay for it.
