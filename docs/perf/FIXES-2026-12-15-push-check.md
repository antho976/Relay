# Fixes 2026-12-15: the check before a push

An agent's `git push` first runs the project's check (`guardrails.check_on_push`). For this
repository that is `cargo test --locked`, `cargo clippy --locked --all-targets` and the native
client's clippy, on every push, whatever the push changes. AMD Ryzen 7 9800X3D, CachyOS, rustc
1.100.0, dev profile.

**Every reading taken "here" was under gaming mode:** a game was open, so agents and what they
run shared two CPU threads (`relay-agents.slice`, `cpu.max` 200000 100000; `gaming.rs`). The
check was read again the same evening with the game closed (below). The numbers from use mix both
states.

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

Under the two-thread cap, the test harness runs two tests at a time, and most of the slow tests
wait rather than compute, so each one holds half the lane. `relay-core`'s `tests/all.rs`, one
run each, under the cap: 2 test threads 59.4 s, 8 threads 33.8 s, 16 threads 78.0 s, 32 threads
101.7 s. Per test (`--report-time`): 116 s summed over 795 tests, 24 of them a second or more
(74 s): a fake app crashing 10.2 s, an Android capture 8.7 s, Aide's rule settling 7.5 s, the
resource watch 6.6 s. `relay-cli`: 41 s summed, 39 s of it five tests (Blender on a real rig
15.0 s, an editor that will not save 12.3 s, a waiting turn 6.2 s). `relay-remote`'s
`tests/remote.rs`: 22 s summed, 21 s of it seven tests of timeouts.

**Without the cap** (game closed, nothing to compile, two runs): tests 69.2 and 69.3 s, clippy
0.3 s, native clippy 0.1 s. So the cap costs about 60 s of the 129, and 69 s is there on an idle
machine: the tests that wait, and test programs that run one after another.

To do, in this order: run the test programs side by side (the longest is the floor), then shorten
the waits in the tests above. More test threads only help while capped.

