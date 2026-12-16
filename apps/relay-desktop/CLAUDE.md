# Relay's v5 window: `apps/relay-desktop`

The window of Relay v5 (`docs/V5.md`, design 55), in Rust on GPUI. It is a second window on the
engine Relay runs today: it connects to the engine's socket and links none of its code. Until v4
is taken away (step 9 of the plan), `apps/relay-native` is the window the owner works in.

## Its parts

| File | What it holds |
|---|---|
| `src/link.rs` | The socket: requests on one thread's reader, events to the window. Never called on the window's thread. |
| `src/shell.rs` | The window: title bar, side list of chats by project, the new-chat page, history. |
| `src/chat.rs` | One chat: its rows, the line of what is happening, ask cards, the field. |
| `src/theme.rs`, `src/icons.rs` | Design 55's colours and type, and Relay's outline icons served as SVG. |

What a chat shows is not decided here. `relay_chat::rows` turns a chat's events into rows
(stretches of work, what was said, asks, notices) and `relay_chat::status` into the line above the
field; both are tested in `crates/relay-chat` without a window. A change to how a chat reads
belongs there, and the phone will draw the same rows.

## Build and check

Its own Cargo workspace, with its own `Cargo.lock`, so plain `cargo test` at the root never builds
GPUI. Keep the target folder on disk (`/tmp` is memory here):

```fish
cd apps/relay-desktop
set -x CARGO_TARGET_DIR $PWD/../../target/relay-desktop
cargo build --release
cargo clippy --release --all-targets -- -D warnings
```

No CI job builds it yet: say so in a summary, and say which of the checks below you ran.

## See it, without opening a window on the desktop

`scripts/stage.py` starts a throwaway engine with seeded chats and a stand-in agent
(`crates/relay-core/examples/chat_stage.rs`), a hidden compositor, and the window inside it:

```fish
cargo build -p relay-core --example chat_stage      # at the root, once
python3 apps/relay-desktop/scripts/stage.py up --turns 1000 --live   # in the background
python3 apps/relay-desktop/scripts/stage.py shot <a folder on disk>/home.png
python3 apps/relay-desktop/scripts/stage.py click 120 125            # also: drag, type, key, stat
python3 apps/relay-desktop/scripts/stage.py down
```

Look at the picture before calling a change done. The fake wheel does nothing in a GPUI window
(it carries no click steps): drag the scrollbar's thumb instead.

## The bars it must keep

`python3 apps/relay-desktop/scripts/bars.py` measures them (about four minutes) and exits 1 when
one is missed: at rest under 150 MiB and under 1 ms of processor a second; every event drawn
within 1 s; a 2,000-message chat scrolled without a late frame. Readings are in
`docs/perf/V5-WINDOW-2026-12-15.md`; add to it in the same form when a step changes the window.
Do not time anything while the owner plays (`machine.turns` says `playing`).

Three things that cost a bar before, so they do not come back:

- A timer that never ends. The caret stands still after 8 s without typing; the clock in the
  status line runs only while a turn does. Nothing else may tick at rest.
- The whole list told about one changed row. `Pane::changed` splices only the rows that differ,
  at either end.
- A request on the window's thread. Every `Link::call` runs on the background executor.

## Rules of the look

Load `house-style` before changing what it draws. Colours and type come from `theme.rs`, never a
literal in a view. One accent, for what waits on the person. Nothing that does nothing: a key or
a row appears when the step that makes it work lands (the panel tabs, Settings, Notes and Library
are steps 3 and 5).
