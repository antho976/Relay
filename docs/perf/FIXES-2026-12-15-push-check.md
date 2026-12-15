# Fixes 2026-12-15: the check before a push

An agent's `git push` first runs the project's check (`guardrails.check_on_push`). For this
repository that is `cargo test --locked`, `cargo clippy --locked --all-targets` and the native
client's clippy, on every push, whatever the push changes. AMD Ryzen 7 9800X3D, CachyOS, rustc
1.100.0, dev profile; a game was open during the readings here (load 4 to 6).

## Before

- **In use, 21 days of agents' pushes in this repository** (from their transcripts): 159 pushes
  timed, p50 71 s, p95 277 s, 4.3 hours. Where the hook printed its own time (30 pushes) the
  check was 71 s at p50 and 97% of the wait; the push itself is about 3 s.
- **Here, nothing to compile:** 129.4 s (tests 128.9 s, clippy 0.3 s, native clippy 0.1 s). The
  time is the tests running, not the build.
- **What the pushes change:** 281 of the last 344 commits on `main` (82%) change only Avex, Leaf,
  Relay Code or Tally, which have their own builds and CI and which the root workspace does not
  read, apart from two Avex files `relay-gym`'s tests include. (Counted per commit; a push can
  hold several.)

## What changed

`crates/relay-core/src/check.rs`, used by the pre-push hook and by `relay submit`:

- **A push that changes nothing the check reads is not checked.** The project lists the paths
  its check never reads in `.relay-check-skip` at its root (a path a line, `!` brings one back,
  the last match decides). What a push changes is the difference between the remote branch as it
  is and the commit sent; for a branch the remote does not have, the difference from the commits
  some remote branch already holds. Anything that cannot be told is checked, and so is a push
  that changes the list.
- **A tree that passed is not checked again.** A pass is kept by tree, command and the changes
  the command was told of (`RELAY_CHANGED_FILES`: it may have run only part of itself) beside the
  repository's objects, for every worktree, for seven days, and only when the checkout held
  exactly the commit sent. It covers the same commits going to a second branch and a push tried
  again.
- A test fails when a crate of the root workspace names a file under a skipped path, so the list
  cannot quietly go stale. It was run against the list with one `!` line taken out, and failed.

## After

| | before | after |
|---|---:|---:|
| the check, for a push that changes only `apps/leaf` (5 files; 7 runs, new `relay hook pre-push` against the live engine) | 129.4 s here, 71 s p50 in use | **5 ms** (4 to 6) |
| the check, for a push that changes a root crate | 129.4 s | unchanged |

The first row is the hook alone; the push after it was not timed here and was about 3 s in use.
Neither takes effect for agents until Relay is rebuilt: the hook runs the installed `relay`.

## Not done: the check itself

A push that touches the root workspace still waits for all of it. 37 test programs run one after
another, 124 s summed: `relay-core`'s `tests/all.rs` 60.1 s (795 tests, 49%), `relay-cli`'s own
tests 23.1 s (129 tests), `relay-remote`'s `tests/remote.rs` 11.8 s (30 tests), `relay-core`'s
unit tests 11.2 s. Next: find the slow tests in those three programs, and run the programs side
by side. A push that changes one small crate (`relay-gym` alone was 6% of the commits) could run
that crate's tests only; the list has no way to say so yet.
