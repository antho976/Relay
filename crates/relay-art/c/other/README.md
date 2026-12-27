# C written by others, as it is

| What | Version | Licence | From | Used for |
|---|---|---|---|---|
| miniz (`miniz/`) | 3.1.2, `miniz-3.1.2.zip`, SHA-256 `f0446d863f9c19926ad9483c523fdc42e42b8d4a6a431d27e09d49c79a140d9a` | MIT (`miniz/LICENSE`) | the release on github.com/richgel999/miniz | packing PNG files at level 6 (`file/png_write.c`) |

`miniz_ask.h` says which of its parts are built (packing alone: it asks for no memory and opens no file), `miniz_code.h` takes its
code in without holding it to our warnings. Nothing in `miniz/` was changed.

Not code but a table: `WORD` in `file/flate.c`, how long the 286 words of one fixed code are, is that of the Rust crate fdeflate 0.3.7
(MIT or Apache-2.0), whose files it has to equal.
