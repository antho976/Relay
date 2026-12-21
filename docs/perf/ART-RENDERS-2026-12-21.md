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

Leads for tuning, largest first:

1. **White rooms and glass** take 3 to 4 times a studio picture: light found on the first bounces kept
   and shared between pixels (a radiance cache) would shorten the paths.
2. **Rays go one at a time** down the 4-wide tree; the first rays of a tile could go down together.
3. **Memory:** sums are kept for the whole picture until the end; bands would halve the peak.
