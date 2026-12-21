# Coding help for agents

Three things an agent does all day, made to cost it little: finding code, reading what a build or a
test run said, and testing a change. They are commands (`relay where`, `relay log`, `relay test`), so
they put no tool into every chat's start; a v5 chat is told of the first and the last in one line
(`told.rs`), and the middle one happens by itself. The code is `crates/relay-coding`, with the
commands in `relay-cli` (`coding.rs`, `quick.rs`). Readings: `docs/perf/FIXES-2026-12-21-coding-help.md`.

None of it runs in the engine, keeps a process or holds an index in memory, so none of it can slow a
chat's start or typing.

## `relay where`: where it is and what uses it

```fish
relay where Engine::register          # a name: where it is, its code, who calls it
relay where how long an idle chat is kept   # words: the places most about them
relay where src/chat.rs               # a file: its outline
relay where crates/relay-core/src     # a folder: its files, a line each
relay where --in Source FGTStrike     # only under a folder; --all for every use
```

The project's files are read afresh on each question (git's list of them, ignored files left out),
by as many threads as there are processors, and nothing is stored. That is quicker than keeping an
index true, and it is never stale. `source.rs` knows enough of each language to say where a thing
starts and ends: Rust, Kotlin, C++ (with Unreal's macros), C#, Java, TypeScript, JavaScript,
Svelte, Python, Go, shell and Markdown. It does not compile anything, so two things of one name are
both shown, and a call made through a macro is a use only where the name is written.

## Short logs

A shell line that only builds or tests (`builds.rs`: `cargo`, `gradlew`, `npm`, `cmake`, `ninja`,
Unreal's `Build.sh`, `pytest`, and the like, `cd` and variables before them), once Relay's guardrail
has let it through without asking, runs as it would have, with its output in a file under
`$TMPDIR`. The agent gets the file's path and:

- **It passed:** one line, and the warnings of the project's own code.
- **It failed:** each error once, with where and why, how to run the failed tests again, and how
  long the whole log is.
- **It failed in no form Relay knows:** it says so, and shows the lines that sound like an error and
  the log's end. A failure is never told as nothing.
- **It passed, but its output says something failed:** it says that.

Output under 1,500 bytes is given whole. A command in the background, a line that does more than
build, and one the person is asked about are left as they are. The chat shows the line the agent
wrote. If anything of this breaks, the end of the log is printed instead (`builds::shortened`).

`relay log build.log` tells any log so. The check before a push
and `relay submit` tell their failures the same way.

## `relay test`: the tests a change reaches

```fish
relay test          # what changed here since the branch left dev or main, and has not passed yet
relay test --dry    # say which tests, run nothing
relay test --all    # all of them, and learn again
```

For while the agent works. **The whole check still runs at the push**, so a test this leaves out is
found there.

**What it knows.** The first time, all tests of a program run, each in a process of its own, and
Relay follows which lines of the project each one runs (`trace.rs`: a stop at the start of each
line's code, taken out the first time it is met, in the ordinary build; nothing is built again).
That is kept per repository in `~/.cache/relay/tests`, for every checkout of it (4.8 MB for this
one). Each file is remembered by what it held, so its lines are found again after it changed (`learned.rs`).

**What it runs.** Tests that ran a changed line or one close to it, tests that are new or changed, and tests
that failed last time. What has no code of its own (a constant, a type, a file taken in with
`include_str!`) and small functions the compiler folds away are followed by name to the code that
uses them (`reach.rs`). When the change reaches over 60% of a program's tests, all of them run and it
learns again. It also learns again once a tenth of a program's tests are newer than what it knows.

**When it cannot tell, it runs everything the change may touch:** a manifest or `Cargo.lock`, a build
script, a file beside the code that nothing names, a program it has not learned yet, and anything
that is no Cargo project (there the project's own check runs, as `check::detect` finds it).

**What it can miss:** a test that a change reaches only by a way that was not there when it learned
and does not show in the changed lines (a value in a database, a trait object, a macro), and what a
test starts as another program. Measured, 99 of 100 tests that run a changed function are among
those it picks. A failure that goes away when the test is run alone is told as that.

It follows programs on Linux on x86-64. Elsewhere `relay test` runs all tests of the packages a
change can be seen from.

### Checking what it picks

`crates/relay-coding/examples/` holds the check that gave that number. `probe.rs` puts a mark at the
start of every function of a copy of the repository; each test of that copy, run alone with
`PROBE_OUT` naming a file, writes which functions it ran. `picks.rs` then changes a line in each function, asks
`reach.rs` which tests to run, and counts those that are missing. Run it after a change to
`reach.rs`, `learned.rs` or `trace.rs`.
