# C written by others, as it is

| What | Version | Licence | From | Used for |
|---|---|---|---|---|
| miniz (`miniz/`) | 3.1.2, `miniz-3.1.2.zip`, SHA-256 `f0446d863f9c19926ad9483c523fdc42e42b8d4a6a431d27e09d49c79a140d9a` | MIT (`miniz/LICENSE`) | the release on github.com/richgel999/miniz | packing PNG files at level 6 (`file/png_write.c`) |
| meshoptimizer (`meshoptimizer/`) | 1.3: `simplifier.cpp`, SHA-256 `719303b6970398631e30724e8eebc6cd2e7e08b67fe8ab7cbf7eecafdaa08616`; `meshoptimizer.h`, `e3688ef553f603391747895a5c221ef1528574cc7f8173782417a96cb531f61b` | MIT (at the end of `meshoptimizer.h`) | the Rust crate meshopt 0.7.0, which carries it (`vendor/src`; github.com/zeux/meshoptimizer) | fewer triangles (`solid/thin.c`, `solid/net.c`) |
| libwebp (`webp/`) | 1.6.0, `libwebp-1.6.0.tar.gz` of the tag v1.6.0, SHA-256 `93a852c2b3efafee3723efd4636de855b46f9fe1efddd607e1f42f60fc8f2136` | BSD, 3 clauses (`webp/COPYING`, `webp/PATENTS`) | github.com/webmproject/libwebp | reading the scans and leaves built into the program (`stuff/scan.c`) |
| blake3 (`blake3/`) | 1.8.9, the `c/` folder of the crate `blake3-1.8.9.crate`, SHA-256 `68fe79e887dd9b3d00ffb29973ff39df3d99b81e6fefbde49636989bd56264d6` | CC0-1.0 or Apache-2.0 (`blake3/LICENSE_CC0`, `blake3/LICENSE_A2`) | the crate the Rust tool is built with, as cargo keeps it here; its source is github.com/BLAKE3-team/BLAKE3 | the keys of what is kept (`recipe/key.c`) and of the pictures on disk (`paint/shelf.c`) |
| ufbx (`ufbx/`) | 0.25.0, `ufbx/ufbx.c` and `ufbx.h` of the crate `ufbx-0.11.8.crate`, SHA-256 `57c3d27f38be3c988016adb527b782f326ec92aa528fbc1c730412cf64ea21db` | MIT or Unlicense (as the crate says; at the end of its project's `ufbx.h`) | the crate the Rust tool is built with, as cargo keeps it here; its source is github.com/ufbx/ufbx | reading `.fbx` files (`fig/fbx.c`). One sign was changed, in `ufbxi_f64_to_i64` (`<` for `<=`): a file's number of 2^63 was made an int64_t, which C does not define |
| Vulkan's headers (`vulkan/`) | 1.4.362: `vulkan_core.h`, SHA-256 `a98e440889e790573a0f77c77bbc2d5b3de6fc33d066f879d4b2df2f11cf468b`; `vk_platform.h`, `a2cd9085c66776845d2524c3b0e73ccf4827ba046aa6f676c4b8ddbed47d6552`; the twelve of `vk_video/` that the first asks for | Apache-2.0 or MIT (the head of each file) | github.com/KhronosGroup/Vulkan-Headers, commit `ee2ec5fd83dafce291024683b50dc89219333076` | the names and numbers of what is asked of the graphics card (`gpu/`); the library itself is the system's, opened when it is needed |

`miniz_ask.h` says which of its parts are built (packing alone: it asks for no memory and opens no file), `miniz_code.h` takes its
code in without holding it to our warnings. Nothing in `miniz/` was changed.

meshoptimizer is C++. `meshopt.cpp` takes its simplifier in, under names of its own (the test program holds the Rust's copy of it
too) and with no need of C++'s library: no exceptions, memory by malloc, a call that ends the program when there is none.
`build.sh` builds what is `other/*.cpp` once for each compiler and its words, and keeps it in `target/other`. Nothing in
`meshoptimizer/` was changed.

`webp_dec.c`, `webp_dsp.c` and `webp_utils.c` take in the parts of libwebp a reader needs, and the rest of it is not here; nothing in
`webp/` was changed. It asks the system for its own memory and gives it back before it returns.

`blake3_code.h` takes in the parts of BLAKE3 for each kind of processor, one to a file of ours (`blake3.c`, `blake3_avx2.c` and so on). Its
files for Windows and for other machines were left out; nothing in `blake3/` was changed.

Not code but a table: `WORD` in `file/flate.c`, how long the 286 words of one fixed code are, is that of the Rust crate fdeflate 0.3.7
(MIT or Apache-2.0), whose files it has to equal.

