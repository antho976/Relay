# Fixes 2026-12-21: undo points

`undo.*` (D197), new. Cloud machine: 4 cores of an Intel Xeon at 2.30 GHz, 16 GB, Ubuntu 24.04, ext4
(no shared blocks, so every kept file is a whole copy: the worst case), rustc 1.99.0, dev profile,
`main` at e8b2bbbe against this branch, two runs each, taken in turn.

| | before | after |
|---|---:|---:|
| `op.guardrail.gate` (what every tool call waits for) | 394, 394 µs | 392, 387 µs |
| `op.session.report` (every hook) | 161, 161 µs | 163, 159 µs |
| `op.session.create` | 67.5, 68.9 ms | 60.3, 65.0 ms |
| `op.session.input` (a key typed), 8 runs of 3,000 | 0.7 to 8.7 µs | 0.7 to 9.6 µs |
| `path.turn.first_tool`: a prompt, and a tool call in the same instant | 0.7 ms | 9.5 to 12.2 ms |
| `path.undo.back`: going back over 20 files, and that taken back | cannot | 21.6 ms |
| looking at a checkout: this repository, 27 files changed | | 24 ms (86 ms the first time) |
| looking at a checkout: game-test, nothing changed | | 8 ms |
| tokens each chat starts with | | 12, one line about `relay undo` |

The look at a turn's beginning runs beside it. A model takes a second or more to its first tool call,
so that call finds it done; only a tool call sent with the prompt waits, for as long as the look takes.
The look at the end is after the answer.

## What keeps it cheap

- git is asked nothing: the changed files come from the status the engine reads in its own process.
- A version of a file is copied once, by its inode, size and times. An unchanged file costs a `stat`.
- On Btrfs and XFS a copy shares its blocks: a 2 GB asset takes no time and no room. Elsewhere a file
  over 64 MB is named and not kept.
- Comparing reads committed files in the same process. A Git LFS file is compared by its pointer (its
  size, then its hash), so it is neither written out nor fetched.
- A turn that ran no tool is not looked at when it ends.
