# From the Rust to the C: the switch, step by step

Nothing below happens without the user's yes. All of it lies ready on the branch `art-c-switch`; the yes takes about ten minutes of work, and going back one command.

## Before anybody asks for the yes
These are open while this is written (28 Dec); the first three are musts.
1. **The answers of the Rust are written down whole** (`c/answers/answers.py write <the Rust>`: 18 recipes, 544 quoted ones; `ANSWERS=write c/service/beside.sh`). So far 2 recipes and
   3 quoted ones are. After the switch the Rust can still be asked (its tag), but nobody will.
2. **`c/check.sh` has gone through whole**, once on this PC and once in CI, on the very commit that is switched to. CI has (run 52255460104, commit 96c1cf7ee), this PC has not.
3. **The helpers' branches are joined** (art-c-figure, art-c-tool, art-c-rest, the readers') and merged into this one. On 28 Dec they still found mistakes: a long gown stopped the program.
4. A night of `c/fuzz/run.sh all 600`.

## The steps
| | What | How | Back |
|---|---|---|---|
| 1 | The Rust gets its tag: the last one on `dev`, whose CI was green | `git tag relay-art-rust 497e1b89a; git push origin relay-art-rust` | |
| 2 | Tried first, beside the tool in use | `TO=$HOME/.cache/art-try c/install.sh`, then `RELAY_ART_SOCKET=$XDG_RUNTIME_DIR/art-try.sock ~/.cache/art-try/relay-art build ..`: without a socket of its own it would be answered by the Rust's daemon, if one runs | delete the folder |
| 3 | The user's own work by both: the recipes of their game exported by each into a folder of its own and compared | `diff -r` | |
| 4 | The working tool is the C | `c/install.sh` (on this PC to `~/.cargo/bin`, where the Rust is; that becomes `relay-art-rust`). A daemon of the Rust goes by itself once it is idle. `--checked` too, if a strange answer should be looked into at once | `c/install.sh --back`: seconds |
| 5 | Some days of use. `~/.cache/relay-art/stopped/` has a text for every call that a mistake of the C ended | look there every day; each one becomes a test | `--back` |
| 6 | The Rust out of the tree, in a commit of its own | `c/rust-out.sh; git commit` | `git revert` |
| 7 | To `dev` | merge `origin/dev`, start the workflow on the branch, and when it is green `git push origin HEAD:dev` | revert the merge; `cargo install --locked --git https://github.com/antho976/Relay --tag relay-art-rust relay-art` builds the last Rust anew |

4 can come before 7 by days, and should: the yes for the working tool and the yes for `dev` are two. 6 goes with 7 or some weeks later; until then the Rust's sources lie in the tree with
nothing that builds or tests them, which is why it should not be long.

**The program in use on this PC is not the last Rust.** It was built on 22 Dec; `dev` has had changes of what recipes give since (engine 305). So on the day of the switch files change for that
reason, not because of the C, and `--back` goes back to 22 Dec's. Whoever wants to tell the two apart compares with the Rust of the tag in step 3.

## What is where afterwards
- **Files in a project** (`.relay-art/accepted.json`, the briefs, snaps and the Viewport's steps, `manifest.json`) are read and written by both alike.
- **The cache** (`~/.cache/relay-art`): each has names and formats of its own and reads nothing of the other's. The first call of each recipe after the switch, and after `--back`, makes all anew.
- **Relay** needs no change to find it: `relay art` and `relay art-mcp` start the `relay-art` beside `relay`, else the one on PATH, whatever it was written in. Only its words for "not installed" name
  `c/install.sh` now, so they reach the user with Relay's next build. Nothing packs relay-art or updates it by itself: no package, no self-update of Relay, no script but `scripts/perf/art-bench.fish`.
- `cargo uninstall relay-art` would delete the C, as cargo believes the program of that name to be its own; `cargo install` of the old crate would write over it.

## What stays of the Rust
- The tag `relay-art-rust`: builds, and its CI starts by hand (`.github/workflows/relay-art-rust.yml`).
- Its answers: `c/answers/`.
- The answer key: `c/key/make.sh` makes it from the tag (cargo, once). For `c/against.sh` the tests/c_*.rs want the Rust's sources too: `git checkout relay-art-rust -- crates/relay-art/src
  crates/relay-art/tests`, uncommitted, for as long as it is needed.
- `src/rig/acting/*.txt`, `src/godot/*` and `src/render/gpu/wgsl`: no Rust. The C has the first two in it; the third is what the card's programs (`c/gpu/spirv`) were made of.
- `crates/relay-solid`: the design tools and the v5 window draw with it. `crates/relay-mesh` is used by **nothing but relay-art's Rust**: a crate of the root workspace that costs a little test time.
  `rust-out.sh` leaves it; it can go, with its two lines in the root `Cargo.toml` and its line in CLAUDE.md, whenever the user likes.

## What is lost or weaker
- **Speed.** Most parts take 30 to 90 % of the Rust's time. Slower, from PLAN.md ("Slower than the Rust, for later"), most of it read on a busy PC:

  | What | Of the Rust's time |
  |---|---|
  | places, whole programs | were 170 to 370 %, exports of dusk and wood 220 %; since 28 Dec 55 to 67 % of its instructions building, 40 to 80 % exporting (PLAN.md) |
  | an export after its build in another process (`--local`): figures were made anew | rooms 308 s for 8.7, acting 50 for 1.2, robots 50 for 2.6. art-c-figure keeps a figure on the disk since 28 Dec: read again when joined |
  | figures with clothes that swing, or many garments | 120 to 150 % |
  | views, 21 of them | 130 % |
  | a marked skin on many threads; a rifle with a scope; a torch as files | 112 %; 120 %; 145 % |
  | `figure` asked for twice, the same view of a stopped call | made twice: nothing is kept between |
  | physics.star again by a new process | as long as the first time (25 s, 21): nothing of it is kept on the disk; textures.star 7 s for 40 |

  The first two are what a person working with the tool feels. PLAN.md has them as the first thing to mend.
- **The program's size**: 125 MB, 51 without what says where one stopped; the Rust's 18 MB.
- **Only Linux on x86-64**, and compilers of the last two years. The Rust would build on ARM.
- **The programs for the graphics card cannot be changed** without the Rust: naga made them from the .wgsl. PLAN.md, Later: they are to be written in GLSL for `glslc`.
- `art-bench`, `art-latency` and `art-features`, which timed single steps from inside. `scripts/perf/art-bench.py` times whole calls instead, and either program.
- The Rust's own 75 test files, which said in words what a thing should be. What they gave is in the answers; what they meant is only at the tag. `tests/godot.rs` read exports back in a real Godot.
- **Memory safety is no longer the compiler's.** What stands in its place is in PLAN.md: the checkers for every change, the fuzzer, guards in the program itself, each call in a process of its own.

## What is added to the repository
| | Files | MB | MB as git keeps it |
|---|---|---|---|
| `c/` without other people's sources | 1,290 | 19.8 | 8.2 |
| other people's (`c/other`: ufbx, Vulkan's headers, libwebp, miniz, meshoptimizer, blake3) | 124 | 4.6 | 1.2 |
| `tests/c_*`, what the fuzzer found | 190 | 2.9 | 1.1 |
| taken out with the Rust (it stays in the history) | 636 | 13.4 | 3.5 |

The answers grow by some MB when all are written. About 700 commits come along; the history of the steps is worth more than its size. The repository is public: each of `c/other` has its licence beside it.

## What CI can judge
Two things a file depends on besides our code: the C library's maths, and nothing else that was found.

What was read and tried (28 Dec), with `c/answers/test_libm.c`, which hashes what 36 functions give for some 100 million floats and 20 million doubles each up to four million:

| glibc | Differs from this PC's in the last bit of |
|---|---|
| 2.44 of CachyOS (this PC; three builds since the autumn) | nothing: a small update did not change it |
| 2.44, built for any x86-64 (Flatpak's) | `exp2`, `hypot`: CachyOS builds it for x86-64-v4, where the compiler joins a product and a sum into one step |
| 2.42 and 2.41, built for any x86-64 | those, and `cosh`, `sinh`, `tanh`: 2.44 took these from CORE-MATH (its NEWS; commits of March 2026) |
| 2.44, on a processor without FMA | nearly all doubles, and `cosf`: glibc picks its functions by the processor |

2.44 also mended `sin`, `cos` and `tan` for very large numbers (July 2026), which no recipe comes near. The floats are the same in all of them but for that `cosf`. ubuntu-latest is 26.04 with glibc 2.43, and `libm.sh` found
there on 28 Dec that only `cosh`, `sinh` and `tanh` differ.

How much of that reaches a file was tried too: this commit's program with Flatpak's 2.44 in place of this PC's gave all 49 files of validate.star as the Rust gave them here. So the two functions
seldom matter, but nothing says they never do.

So CI judges in three ways:
1. **Memory, warnings, names, threads, the fuzzer's finds: on every machine.** They ask for no exact numbers.
2. **This commit's program against the one before it, both built and asked on the same machine** (`c/answers/two.sh`): any libm will do. A change that is meant to change files says so in its message, in
   a line that begins `Other files:`; then what differs is told and passes.
3. **The written answers bind only where `c/answers/libm.sh` finds the same maths**: on this PC, before a push to `dev`. CI asks them in Arch's container, which has glibc 2.44 as well, and
   there a file that differs is a warning with its name, not a fault.

The day CachyOS brings another libm the answers hold here no longer. `libm.sh` says so. Then: build the program of a commit that held before, `two.sh` it against the newest, and if they are alike write all the
answers anew by it, with `libm.sh -w`, in one commit.

The machines (4 threads, 16 GB; ubuntu-latest, 28 Dec): the objects of each of the five builds 1 to 7 minutes with nothing kept, under one after; the parts over ten machines 7 to 25 minutes each; the fuzzer's
finds 4; gcc's analyzer 11, in Arch's container, as gcc 15 takes sound code for wrong; the program by both compilers 8. Its first whole run found the mistake in `cloth/shell.c` (a list grown in another
memory than its own) that a helper had mended an hour before on another branch. Later ones found two faults of tests alone: a limit of time too short for a slow machine, and a division by the size of
an emptied file that shows only in some orders of a folder. In Arch's container the 5 recipes written down (137 files) came out as the Rust gave them, though `exp2` and `hypot` differ there.

## Why one might not switch, or not yet
- The first three points at the top. A tool that others still find mistakes in every few hours is not done, however alike its files are.
- The slow places and exports, if the user is about to work on just those.
- `--back` is there for the first weeks only as long as nobody deletes `relay-art-rust`.
