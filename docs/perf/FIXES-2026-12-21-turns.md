# Fixes 2026-12-21: turns that follow the editor, late builds, memory for the game

Findings 6 to 8 of the v5 engine report (D196). Cloud machine: 4 cores of an Intel Xeon at 2.30 GHz,
16 GB, Ubuntu 24.04, rustc 1.99.0, dev profile, `main` at e8b2bbbe against this branch, runs taken
in turn.

| | before | after |
|---|---:|---:|
| `relay turn -- true`, whole process, p50 of 40, three runs | 10.0, 10.1, 7.7 ms | 8.9, 10.6, 8.6 ms |
| what it says to the agent | 15 bytes | 15 bytes |
| `path.chat.turn` (an answer of 40 pieces through a live chat), 7 runs | 1.9 to 2.9 ms | 1.9 to 2.9 ms |
| `path.chat.first` (opening a 1,000-turn chat to its last rows) | 0.5 to 0.8 ms | 0.5 to 0.9 ms |
| `op.session.input` (a key typed), 8 runs of 3,000 | 0.7 to 8.7 µs | 0.7 to 9.6 µs |
| an editor started by a script that ends | turn given back at once: the next one starts beside it | the turn is its until it exits |
| a command three times past its usual length | nothing | one note, one line of mail |
| tokens each chat starts with | | none added |

`op.session.input` reads at one of two speeds in both builds (whether the terminal's reader is
already awake), so the range is the reading and not an average.

## What it costs

- **A turn** gained one look at its own children when its command ends, and nothing while it runs.
- **How long commands take** is one row in the chats' file when a shell command ends, by the same
  write that keeps the command's output. The usual length is worked out from the last runs in memory;
  one timer waits for the next command to be late, and none runs when nothing is.
- **Gaming mode's memory** is taken once, when a game starts, 256 MB at a time, and the ceiling is set
  after it. Nothing polls.

## Not measured here

This machine has no systemd user manager, game or Unreal Editor. `memory.reclaim` and `MemoryHigh`
under a real session, and a turn around a real `Tools/restart.sh`, need the PC.
