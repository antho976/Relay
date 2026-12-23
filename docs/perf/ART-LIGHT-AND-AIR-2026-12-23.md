# relay-art motion blur, smoke round things and firelight, 2026-12-23

What `shutter`, solids in smoke's way, fire that lights by its own shape and `.exr` skies cost (`docs/ART.md`, Renders and
Atmosphere). A Ryzen 7 9800X3D (8 cores, 16 threads), release build without LTO (16 codegen units), each run in a new
process (`--local`), pictures not taken from the cache, before and after in turn, two or three times each, **while other builds ran**
(load 12 to 24): CPU seconds are the steadier number, seconds by the clock are the best of them. Before is `00830a601`.

Pictures with none of it, the same bytes before and after:

| Picture | Size | s before | s after | CPU s before | CPU s after |
| --- | --- | ---: | ---: | ---: | ---: |
| Figure, `light="studio"` | 1024 x 1024 | 2.0 | 1.8 | 17.7 | 16.5 |
| Gold bowl on a floor, `light="product"` | 1280 x 720 | 4.8 | 4.5 | 63.2 | 57.5 |
| Figure, `mood="hero"` (haze, motes) | 720 x 1024 | 1.8 | 1.7 | 18.8 | 17.6 |
| Hills by day | 800 x 450 | 0.55 | 0.50 | 5.8 | 5.0 |

They are quicker because of one thing found on the way: `[f32; 3]::map` in the walk of a ray and in a surface's shares was left a call
(6 to 10% of all cycles). `relay_mesh::math::each` writes the three out. Before that the new code was 1 to 3% slower, and at first 5 to 11%: small
functions (`lum`, the sampler) had stopped being inlined where the crate is cut into units, so they say `#[inline]` now.

| With it | Size | s without | s with | CPU s without | CPU s with |
| --- | --- | ---: | ---: | ---: | ---: |
| Sword swing, `shutter=.5` | 1024 x 1024 | 1.8 | 2.8 | 19.0 | 30.2 |
| Half a second of it as a film, 16 samples | 12 of 360 x 480 | 1.8 | 2.2 | 19.0 | 22.8 |
| `art_film(video=True)`, 88 frames, 32 moments each | 360 | 1.4 | 5.5 | 7.5 | 38.2 |
| Incense from a bowl, the bowl in its way | 640 x 900 | 3.1 | 3.3 | 38.8 | 42.3 |
| Kind `smoke` from it | 640 x 900 | 5.8 | 5.7 | 78.5 | 74.7 |
| Incense by a figure that swings a sword, a film | 12 of 360 x 480 | 8.1 | 8.7 | 106.9 | 102.5 |
| Haze that turns blue far off | 800 x 450 | 0.84 | 0.84 | 9.3 | 9.4 |

Firelight, before (three balls) and after (the flame's shape):

| Picture | Size | s before | s after | CPU s before | CPU s after |
| --- | --- | ---: | ---: | ---: | ---: |
| Tall fire a hand from a wall | 400 x 560 | 2.8 | 3.3 | 35.2 | 37.7 |
| Torch on a wall | 500 x 560 | 1.9 | 2.0 | 22.3 | 24.2 |

At 64 samples a pixel the wall by the tall fire is 1.0 of 255 off the converged picture, and was 6.5 (RMSE, cleaned; 2.0 and 6.9 before
cleaning). A swing at 512 px with 16 to 256 samples is 2.2 of 255 off one with 1024 a pixel (6.2 before cleaning).

`.exr` of 1500 x 701: 12 to 16 ms in half floats, 9 to 50 ms in floats (PIZ is the slow one).

Leads:

- **`art_film` with a shutter draws each frame up to 32 times.** It is a rasterizer's picture; what stands still could be drawn once.
- **Under a ceiling smoke takes about a quarter more** (165 CPU s and 129 without the ceiling in its way, size 2, `much` 2): air is kept from flowing in every
  cell beside it, and more points stay in the box.
- One round of pressure a step beside solids leaves as little flow through them as three (0.033 and 0.033 of a cell, 0.029 with none there).
