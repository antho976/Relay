# Fixes 2026-12-21: what moved on the shared branch

`behind.rs` (D198), new. Cloud machine: 4 cores of an Intel Xeon at 2.30 GHz, 16 GB, Ubuntu 24.04,
rustc 1.99.0, dev profile. The looks are on a clone of this repository (940 commits), a session with
changes in `lib.rs`, `handlers/session.rs` and `DECISIONS.md`.

## Tokens, for one `relay submit` with four other sessions open

| | before | after |
|---|---:|---:|
| a session none of whose files moved | one mail, some 45 tokens, and in a chat at rest a whole turn to read it | nothing |
| a session on the base whose file moved | the mail hint, `mailbox.list`, `mailbox.ack`: two calls, some 250 tokens | one line with its next tool's answer, 45 to 90 tokens, no call |
| a file that moved from another PC or on GitHub | found at the rebase | the same line |

Tokens are counted as four bytes each.

## Time

| | |
|---|---:|
| a look when the base has not moved (nearly every turn) | 0.2 to 0.3 ms |
| a look that finds something to say, 1 to 60 merges behind | 59 to 75 ms (110 to 126 ms the first time) |
| a look with it said already | 12 to 19 ms |
| a tool call that writes a file that did not move | one lookup in memory |
| requests to GitHub | none added: the base is one more name in the pull requests' query |

All but one of these are on a thread beside the turn. The exception is the first write of a file that
moved and that the session had not touched: that call waits for the look, once for each version of the
file, so that the agent hears before it goes on.

Most of the 60 ms is `git log` finding the titles of the commits that moved the files. It is asked only
when there is something to say.
