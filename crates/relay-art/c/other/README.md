# C written by others, as it is

| What | Version | Licence | From | Used for |
|---|---|---|---|---|
| miniz (`miniz/`) | 3.1.2, `miniz-3.1.2.zip`, SHA-256 `f0446d863f9c19926ad9483c523fdc42e42b8d4a6a431d27e09d49c79a140d9a` | MIT (`miniz/LICENSE`) | the release on github.com/richgel999/miniz | packing PNG files at level 6 (`file/png_write.c`) |
| meshoptimizer (`meshoptimizer/`) | 1.3: `simplifier.cpp`, SHA-256 `719303b6970398631e30724e8eebc6cd2e7e08b67fe8ab7cbf7eecafdaa08616`; `meshoptimizer.h`, `e3688ef553f603391747895a5c221ef1528574cc7f8173782417a96cb531f61b` | MIT (at the end of `meshoptimizer.h`) | the Rust crate meshopt 0.7.0, which carries it (`vendor/src`; github.com/zeux/meshoptimizer) | fewer triangles (`solid/thin.c`, `solid/net.c`) |

`miniz_ask.h` says which of its parts are built (packing alone: it asks for no memory and opens no file), `miniz_code.h` takes its
code in without holding it to our warnings. Nothing in `miniz/` was changed.

meshoptimizer is C++. `meshopt.cpp` takes its simplifier in, under names of its own (the test program holds the Rust's copy of it
too) and with no need of C++'s library: no exceptions, memory by malloc, a call that ends the program when there is none.
`build.sh` builds what is `other/*.cpp` once for each compiler and its words, and keeps it in `target/other`. Nothing in
`meshoptimizer/` was changed.

Not code but a table: `WORD` in `file/flate.c`, how long the 286 words of one fixed code are, is that of the Rust crate fdeflate 0.3.7
(MIT or Apache-2.0), whose files it has to equal.
