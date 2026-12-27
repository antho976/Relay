# C written by others, as it is

| What | Version | Licence | From | Used for |
|---|---|---|---|---|
| miniz (`miniz/`) | 3.1.2, `miniz-3.1.2.zip`, SHA-256 `f0446d863f9c19926ad9483c523fdc42e42b8d4a6a431d27e09d49c79a140d9a` | MIT (`miniz/LICENSE`) | the release on github.com/richgel999/miniz | packing PNG files at level 6 (`file/png_write.c`) |
| libwebp (`webp/`) | 1.6.0, `libwebp-1.6.0.tar.gz` of the tag v1.6.0, SHA-256 `93a852c2b3efafee3723efd4636de855b46f9fe1efddd607e1f42f60fc8f2136` | BSD, 3 clauses (`webp/COPYING`, `webp/PATENTS`) | github.com/webmproject/libwebp | reading the scans and leaves built into the program (`stuff/scan.c`) |
| blake3 (`blake3/`) | 1.8.9, the `c/` folder of the crate `blake3-1.8.9.crate`, SHA-256 `68fe79e887dd9b3d00ffb29973ff39df3d99b81e6fefbde49636989bd56264d6` | CC0-1.0 or Apache-2.0 (`blake3/LICENSE_CC0`, `blake3/LICENSE_A2`) | the crate the Rust tool is built with, as cargo keeps it here; its source is github.com/BLAKE3-team/BLAKE3 | the keys of what is kept (`recipe/key.c`) and of the pictures on disk (`paint/shelf.c`) |

`miniz_ask.h` says which of its parts are built (packing alone: it asks for no memory and opens no file), `miniz_code.h` takes its
code in without holding it to our warnings. Nothing in `miniz/` was changed.

`webp_dec.c`, `webp_dsp.c` and `webp_utils.c` take in the parts of libwebp a reader needs, and the rest of it is not here; nothing in
`webp/` was changed. It asks the system for its own memory and gives it back before it returns.

`blake3_code.h` takes in the parts of BLAKE3 for each kind of processor, one to a file of ours (`blake3.c`, `blake3_avx2.c` and so on). Its
files for Windows and for other machines were left out; nothing in `blake3/` was changed.

Not code but a table: `WORD` in `file/flate.c`, how long the 286 words of one fixed code are, is that of the Rust crate fdeflate 0.3.7
(MIT or Apache-2.0), whose files it has to equal.

