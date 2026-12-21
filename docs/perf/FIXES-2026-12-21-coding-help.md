# 2026-12-21: finding code, reading logs, testing a change

What an agent spends on the three things it does most in a repository, before and after `relay where`,
short logs and `relay test` (`docs/CODING.md`). A token is counted as four bytes of text.

The machine is a cloud one with 4 cores and 16 GB, Ubuntu 24.04, rustc 1.99.0, dev profile, the disk's
cache warm. No paid run was made: what an agent reads and waits for is measured, how it goes about a
whole job with these is not yet (below).

## Readings

| What | Before | After | |
|---|---:|---:|---:|
| **A name looked up** (25 of the engine's functions, picked by chance): text read, middle one | 4,602 bytes, 2 calls | 1,002 bytes, 1 call | 4.6x less |
| The same, on average | 8,060 bytes | 1,148 bytes | 7x less |
| The largest of them | 39,596 bytes | 2,469 bytes | 16x less |
| **A failed CI job's log** (26 real ones of this repository, 36 to 516 KB) | 10,040 bytes, the middle cut out | 540 to 4,000 bytes, the errors | 2.5 to 18x less |
| `cargo test` with one of 400 tests failing, in a chat (490 KB of output) | 10,040 bytes, no cause | 707 bytes, the test, where and why | 14x less |
| **Tests after a change to one engine function**: how many run, middle one of 492 | 1,881 (all of `relay-core`'s and `relay-cli`'s) | 9 | |
| The same, seconds to run them, built already (`options_of`, 21 tests) | 133 to 154 s | 5.5 s | 25x less |
| **From the edit to the answer, build and all**, middle one of 11 planted faults (28 to 105 s) | 202 s | 45 s | 4.5x less |

What the new things cost themselves:

| What | Cost |
|---|---:|
| `relay where`, the whole command: a name, words, a file | 59, 101, 51 ms; 80 MB at most while it runs |
| A 490 KB log made short | 10 ms |
| Asking which tests a change reaches (`--dry`) | 0.9 s, 128 MB while it runs |
| Learning what each test runs (once for a repository, and again when a change reaches most of it) | 169 s, in place of the 133 s of a plain `cargo test` |
| What is kept of it | 4.8 MB on disk, nothing in memory |
| The line every chat is told | 11 words more in all, which stays within its 300 |

## How they were taken

- **Before, a name:** `rg -n -w <name>` over the repository, then sixty lines of the file around its
  declaration with their numbers, which is what an agent's search and its read give it. The bench's
  pilot has agents take 4 to 9 calls for a question of this kind, so this is the least it takes.
- **Questions in words:** 20 plain ones about this repository ("how long an idle chat is kept"),
  written before the ranking was tuned: 19 name the right place in the answer, 12 on its first line,
  in 1.8 KB. Harder ones, the subjects of 78 past commits asked of the repository as it was
  before each: 43 name a file the commit changed. Many of those ask for something that did not exist yet.
- **Logs:** the failed jobs of this repository's own CI. Claude Code 2.1.354 gives an agent a failed command's
  output cut to 10,000 characters, the middle taken out. The chat was a real one, with Relay's engine and
  Claude Code and a stand-in for the model that asks for the same commands each time.
- **Which tests:** marks were put at the start of every function of a copy of the repository, and
  each of 1,884 tests run alone, which tells which tests really run which function (54 of them on
  average, 7 for the middle one). Then a line was changed in every seventh function and `relay test`
  asked what it would run: 99.3% of the tests that run the function were among them, all of them for
  96.1% of the functions, and 86 were picked on average where 61 run it.
  The rules were shaped on other samples of the same functions, so another project may do a little worse.
- **Planted faults:** twelve one-line faults in the engine, one at a time. `relay test` caught eight. The
  other four were planted together and the whole of `cargo test` run on them: it misses them too. The 202 s is that run.
- Five tests fail on this machine on main too: its git is 2.43, and one of them says so.

## What it was

- **`cargo test -p <crate>` is no short way here.** For one crate alone cargo works out other
  features for what it builds on, and compiles much of the tree a second time (`target` went from
  15 to 26 GB, and a change to `relay-gym` took over nine minutes). `relay test` builds as plain
  `cargo test` does and starts only the tests it wants.
- **Guessing by names picks nearly everything.** Following who calls whom by name led from one engine
  function to 82% of the tests. What each test really ran is exact, and the debug build already
  holds what is needed to see it.
- **By function was too coarse, by line is not.** Known by function, a change to `is_live` reached 817 of 862
  tests; by line and with the names, a change picks 86 where 61 run it.
- **Building is now most of the wait.** After a change to `relay-core`, compiling it with its tests is
  about 40 to 60 s on this machine; the tests of the change are a few.

## Not done

- **Whether agents reach for them, and what a whole job costs with them**, needs paid runs. The bench
  has an arm for it:

  ```fish
  python3 bench/agents/agents.py compare --runs-dir /tmp/agent-runs --out coding.jsonl --arm coding --plan
  python3 bench/agents/agents.py compare --runs-dir /tmp/agent-runs --out coding.jsonl --arm coding
  ```

  and the same with `--arm plain` to set beside it.
- Kotlin, C++ and the rest get `relay where` and short logs. `relay test` knows only Cargo projects by
  test, and runs the whole of a project's check anywhere else.
- A build in the background, and one inside `relay turn`, still come back as they are.
