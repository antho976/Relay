# relay-art renders, 2026-12-21

First numbers for `art_render` (`docs/ART.md`, Renders). A Ryzen 7 9800X3D (8 cores, 16 threads),
release build with fat LTO, each run once in a new process (`--local`), cache not used, **while other
work used 6 to 20 threads**: CPU seconds are the steadier number. Defaults unless said: noise 0.04,
256 samples at most, cleaned.

| Picture | Size | s | CPU s | Peak MB | Samples a pixel |
| --- | --- | ---: | ---: | ---: | ---: |
| Medal, `icon` light | 512 x 512 | 2.1 | 24 | 65 | 52 |
| Medal, lamps by hand | 512 x 512 | 1.4 | 20 | 67 | 46 |
| Medal, six lamps and halo | 1024 x 1024 | 3.7 | 54 | 198 | 36 |
| Plastic case, lamps by hand | 968 x 920 | 5.8 | 84 | 210 | 47 |
| Plastic case, studio | 1920 x 1080 | 8.0 | 110 | 454 | 29 |
| Balls and a glass cube, studio | 1920 x 1080 | 11.8 | 176 | 374 | 38 |
| Balls and a glass cube, white paper | 1920 x 1080 | 36 | 494 | 373 | 52 |
| Glass case with a gold cup, studio | 768 x 768 | 8.4 | 125 | 117 | 68 |
| Glass case with a gold cup, white paper | 1920 x 1080 | 35 | 501 | 364 | 53 |
| Drill from above, 4 turns | 4 of 320 x 320 | 1.1 | 14.5 | 89 | 24 |
| Villager walking, 8 turns by 8 frames | 64 of 128 x 128 | 0.8 | 9.4 | 133 | 16 |

Against the same scenes at 2,048 samples and not cleaned (480 x 270, values 0 to 255), the default
picture is off by 2.7 (white paper) and 3.8 (studio), root mean square; half the pixels are the same
to the last step.

Memory is mostly the picture: about 180 bytes a pixel while it is drawn. White rooms are slow since
light goes on between paper and things for many bounces.

## The same day, second reading: light shared, samples pixel by pixel, bands

Same machine and settings, the two builds one after the other, 19 to 41 threads' worth of other work
running: compare CPU seconds.

| Picture | Size | s before | after | CPU s before | after | Peak MB before | after |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Glass case with a gold cup, white paper | 1920 x 1080 | 62.6 | 15.3 | 507 | 194 | 361 | 183 |
| Balls and a glass cube, white paper | 1920 x 1080 | 48.8 | 13.0 | 500 | 158 | 369 | 235 |
| Balls and a glass cube, studio | 1920 x 1080 | 15.7 | 10.4 | 179 | 95 | 371 | 232 |
| Plastic case, studio | 1920 x 1080 | 9.9 | 6.8 | 110 | 60 | 450 | 264 |
| Glass case with a gold cup, studio | 768 x 768 | 12.3 | 6.0 | 126 | 58 | 113 | 130 |

Error against 4,096 samples with every path followed to its end (`exact=True`), not cleaned, 480 x 270 or
near it, values 0 to 255, root mean square; "low" is the error left when 8 x 8 pixels are averaged, which
is what an eye sees as a wrong shade rather than grain. Before is at `depth=32` too, or its glass is wrong.

| Picture | CPU s before | after | RMS before | after | low before | after |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Balls, white paper | 39.2 | 12.0 | 2.80 | 2.77 | 1.27 | 1.09 |
| Glass case, white paper | 38.2 | 14.3 | 2.35 | 2.35 | 1.23 | 0.84 |
| Balls, studio | 16.8 | 7.5 | 4.35 | 3.82 | 1.57 | 1.19 |
| Plastic case, studio | 12.5 | 5.5 | 4.60 | 5.01 | 1.20 | 1.32 |
| Glass case, studio | 27.6 | 11.6 | 5.25 | 4.63 | 1.83 | 1.49 |
| A closed room lit by one window | 27.3 | 5.1 | 2.72 | 2.64 | 1.88 | 1.71 |
| Twelve materials | 15.4 | 5.2 | 4.22 | 3.28 | 1.95 | 0.97 |
| Balls, soft light | 11.0 | 5.2 | 2.04 | 2.37 | 0.68 | 0.77 |

What did it, by what it saved on the white paper pictures:

- **Samples pixel by pixel**, about half. 53% of the squared error was in 1% of the pixels (edges,
  mirrors, glass), and whole tiles were sampled for them.
- **Going both ways at clear glass** near the eye, the mirrored way more often than its share.
- **Four triangles at once** and a box test the compiler no longer takes apart: a third off each ray. Same
  hits, to the bit; baked occlusion walks the same tree.
- **Shared light**: 12% on paper, half in the closed room.
- **An even world is found, not aimed for:** white paper needs no shadow ray for it.
- **Specks keep their light:** what the cleaning takes off a bright sample goes to those round it. It used
  to be dropped, which left a room lit by few samples too dark.

Tried and left out: lighting what the eye sees several times for each look at it (no gain: the noise is
in edges and glass), a wider guess of the noise before cleaning (worse everywhere but the room).

`depth` is 32 unless said and was 16: light ends by luck long before, so it costs nothing, and the edges
of a glass case are no longer black where they were cut off.

Leads left, largest first:

1. **Rays still go one at a time** down the tree, half of the time; first rays could go down together.
2. **Dark rooms** lit by a small window keep a faint mottle at the default noise; `noise=.02` takes a third of it off for twice the time.
3. **`bloom`** still holds the whole picture four times over while it spreads.
