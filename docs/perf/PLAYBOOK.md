# Working on Relay's performance

The Relay-specific half of performance work. The method — measure first, deterministic proxies,
ratchets, before-and-after from one machine — is the bundled **Performance** plugin's
(`plugins/performance/`, switch it on for the project on the Plugins page); this page is what that
method needs to know about Relay: which journeys matter, which invariants are cliffs, how to measure
each half, and where the next audit should look first.

## 1. What exists

| Thing | Where | Notes |
|---|---|---|
| Engine harness | `crates/relay-core/examples/perf.rs` | one disposable fixture (1 500-file repo, store on disk, fake providers, two live PTYs, a populated board); every bus op plus the non-op paths |
| Runner | `scripts/perf/baseline.py` (`--quick` ≈ 5 min; full ≈ 55 min with callgrind, less with perf sampling) | native wall/CPU/allocs, instruction counts from the CPU's counters, attribution (callgrind, or `perf record` where Valgrind cannot run), strace counts, ×10 rows, soak, the real `relay serve` process |
| Compare | `scripts/perf/compare.py <old run> <new run>` | trusts instruction counts and breakdowns over absolute times |
| Native client | `scripts/perf/native-baseline.py` | every page against a disposable engine: CPU at startup and at rest, wakeups, RSS, `perf` profile per page, `GDK_DEBUG=frames` log |
| Readings | `BASELINE-<date>.md`, `FIXES-<date>.md`, `runs/<date>/` | the format every new reading follows (see the plugin's `perf-audit` templates); `ATTRIBUTION-2026-10-14.md` is the first with CPU counts and sampled attribution: six leads, all fixed (two in part) |
| Design rows and their ratchet | `perf.rs` rows `op.design.*` and `path.design.*`, `scripts/perf/ratchet.py` (ceilings in `ratchet.json`), `scripts/perf/design-scale.py` | the design engine and the canvas's scene at 500 to 5,000 nodes: instruction counts, a ceiling per row, the native client's CPU per edit (`DESIGN-2026-10-20-scale.md`) |
| Asking for a design to seeing it | `scripts/perf/design-journey.py` (about 30 s), `apps/relay-desktop/scripts/design.py` for the window's half | the whole wait, the agent's part worked out from recorded turns: calls, tokens, Relay's own time; `DESIGN-JOURNEY-2026-12-24.md` |
| In-process lock budget | `engine.rs`: a handler holding the store lock ≥ 16 ms logs "store lock over budget" | read the log after any scenario run |

**Tools the full run wants** on the measuring machine: `valgrind` (callgrind pass; the 2026-10-07
run had none and skipped it), `perf` (native profiles), `strace`, and for deeper work `samply`,
`heaptrack`, `hyperfine` and `sysprof`. On Arch/CachyOS:
`sudo pacman -S valgrind perf heaptrack hyperfine sysprof` and `cargo install --locked samply`;
profiling needs `sysctl kernel.perf_event_paranoid=1`.

**Valgrind cannot run on CachyOS.** Its x86-64-v4 glibc builds the dynamic loader with AVX-512,
which Valgrind does not decode, so every dynamically linked program dies with SIGILL before its
first instruction. The runner notices and uses the CPU instead, with nothing to pass:

- **Instruction counts** come from the hardware counters (`perf run --counters`, `Counters` in
  `perf.rs`): one counter per thread, switched on around exactly the measured call, so the count
  is callgrind's Ir without the emulator, repeatable to about 0.1 % on every scenario that does
  not wait on a timer. It also counts the instructions of child processes the op starts
  (`git`), which callgrind never saw: `op.git.status` is 1.3 M in Relay and 4.7 M in `git`.
  This pass runs wherever `perf_event_paranoid` ≤ 2, Valgrind or not, and `compare.py` prefers
  it.
- **Attribution** comes from `perf record`: one sample per 400 009 user-space instructions with
  a frame-pointer call stack, from a frame-pointer copy of the harness (`target/perf-fp`, built
  by the runner), recording only while a scenario's loop runs and keeping only samples inside
  a measured region (the harness writes each region's `CLOCK_MONOTONIC` bounds with
  `--marks`), and only samples of this process or of processes the scenario started. Each
  scenario gets about 1 200 samples, as many iterations as that takes within what its setup can
  afford; two runs put a large bucket within 1–3 points of each other, so read a difference
  under 5 points as noise. Each profile's `coverage` (sampled ÷ counted instructions) checks the
  pass against the counters: about 1.0 for most scenarios; the report flags the few outside
  0.75–1.33 (some `git` ops, which start short-lived children, and ops that grow with what
  earlier iterations left behind).
  `profiles.json` has callgrind's shape, and `sampled/folded/` holds every sampled stack for a
  flame graph (`zcat sampled/folded/op.task.list.folded.gz | inferno-flamegraph > task-list.svg`). `--attribution callgrind|perf|none` overrides the choice.

**Profiles.** The harness measures the **dev** profile (`opt-level = 1` for the workspace, `3` for
dependencies), which is what `run.sh` launches — say so in every number. `[profile.release]` strips
symbols (`strip = "symbols"`), so profile a release-like build through a profile that keeps them:

```toml
[profile.profiling]
inherits = "release"
strip = false
debug = "line-tables-only"
```

## 2. Journeys and budgets

| Journey | Where it starts → ends | Budget | Last reading |
|---|---|---|---|
| Keystroke in a terminal | key press → glyph on screen (`session.input` → PTY → frame → VTE) | engine side ≪ 1 ms; whole path inside one frame (8–16 ms) with p99.9 near p50 | 1.1 µs in process, 7.1 µs through the socket (2026-10-07) |
| Terminal output flood | child writes → rendered; Ctrl-C stays responsive | 1 MiB end to end ≪ 100 ms; input never waits behind output | 37.6 ms / MiB |
| A v5 chat opened | click → its last rows (`chat.get` with `bytes`, read into rows) | ≤ 1 frame | 0.34 ms for a chat of 1,000 turns (was 29.6; `V5-SPEED-2026-12-17.md`) |
| A piece of an answer in a v5 chat | `chat.event` → rows | does not grow with the chat | 1.3 µs at 40 turns, 1.2 µs at 1,000 (was 129 and 2,992) |
| A v5 chat's Changes tab opened | click → its list drawn | ≤ 100 ms | 20 ms for a branch of 2,004 files, textures among them; the first in the engine's life 165 ms (was 400; `V5-CHANGES-2026-12-17.md`) |
| An everyday action in v5 (a chat, its panel, a file, a folder, the Library, a note, Settings) | press → the picture that answers it | ≤ 100 ms, and what was seen before at once | 10 to 90 ms on a machine with no graphics card, a new Notes window 259; the slowest was the Library, 767 (`V5-ACTIONS-2026-12-21.md`) |
| Any page open (Board, Code, Notes, Money, Threads, Devices) | click → content painted | ≤ 100 ms | not measured end to end yet |
| Session list refresh after `session.changed` | event → sidebar repainted | ≤ 1 frame | `session.list` 13.7 µs; the GTK rebuild is unmeasured |
| Board load | open board → cards painted | ≤ 100 ms at 400 tasks | cold 101 ms at 400 tasks, 83 ms at 2 000 (was 190 and 423; `V5-SPEED-2026-12-17.md`); reopen 2–6 ms |
| New session | create → first output on screen | ≤ 1 s (the worktree checkout is the work) | create 11 ms, first output 6 ms; a checkout of 4,400 files 107 ms more (2026-12-17); on btrfs its files are shared with the project's folder, 1,178 → 190 ms on a cloud machine (`WORKTREES-2026-12-21.md`) |
| First build in a new session's worktree | first `cargo test --no-run` → done | dependencies never compiled twice; only the project's own crates | 126.5 s cold → 70.4 s seeded, copy 0.7 s (`FIXES-2026-10-16.md`) |
| New Unreal worktree | `git worktree add` → every asset in place, `git status` clean | ≤ 1 s and no second copy of an asset | 6.2 s and 3.7 GB → 0.7 s and under 10 MB for 2,828 assets, 3.5 GB (`UNREAL-2026-12-21.md`) |
| First build in an Unreal worktree | first `ue_build` → done | only the files that differ from the checkout it starts from | 32.3 s for the whole game → 4.7 s, one compile and one link (Unreal 5.9) |
| C++ change in the running editor | `ue_build restart_editor` → the new editor answers | the build tool once, the editor's own quit and start, and ≤ 0.2 s of Relay's | build tool run 2 times → 1; 19.1 s → 16.1 s with stand-ins that take 16 s themselves; with Unreal 5.9 17.7–20.7 s: build 4, quit 3, start 12 |
| Does this file compile | `ue_build files` → the compiler's answer | the compiler's own time | 2.1–2.4 s with Unreal 5.9; 12.8 s and a wrong answer after a mistake, fixed since and not yet timed again |
| Are the assets what their sources make | every asset's record against its source, no editor | ≤ 25 ms once looked at | was only in the editor's audit; 2,828 assets: first look 172 ms, then 15 ms (`UNREAL-2026-12-21.md`) |
| A drawn screen as a widget | `ue_model {design}` → a compiled Widget Blueprint | one call; ≤ 50 ms of Relay's own for 50 layers | was made by hand, a call list of about 78,000 bytes for 50 layers; now a call of about 70 bytes, 10 ms before the editor (`UNREAL-2026-12-21.md`); not yet run with Unreal |
| What is wrong in a filmed scene | `ue_film` ends → the agent knows each fault | ≤ 2,800 bytes; ≤ 0.2 s of Relay's for 70 s of three people | ten planted kinds of fault: 2 named → 10 named, 13 KB → 2.7 KB, 453,324 traces → 170,579, by a stand-in for the game (`UNREAL-2026-12-21.md`); not yet timed with Unreal |
| Two versions of a scene | `ue_anim films` → what moved, which faults came | ≤ 0.3 s for two films of 70 s, ≤ 1,200 bytes for one changed hand | two full pictures of a guessed second, 2,392 tokens and no number → 0.17 s and 210 bytes; the picture of both hands about 250 tokens (`UNREAL-2026-12-21.md`) |
| A written scene as a film | `relay story cut` → a film the person can judge | ≤ 5 s for a minute of film, no engine | was seen when acted, in the engine; now 63 s of film in 3.3 s (`UNREAL-2026-12-21.md`) |
| Tools an Unreal chat starts with | schemas given whole at the start | ≤ 5,300 bytes, no look-up before the first build, log or Python | six tools, 5,228 bytes; were looked up, about 7,000 bytes and a round of the model |
| Edit the engine, rebuild its tests | save in `relay-core` → `cargo test --no-run -p relay-core` done | one link per test executable, and few executables: a new test file goes in `tests/all.rs` | 44.0 s → 13.0 s wall (median of 3, load 14–45), CPU 74.9 s → 18.0 s, 12.5 GB → 1.7 GB written, 67 executables → 8 (`FIXES-2026-10-20.md`) |
| Native cold start | launch → first frame → connected and interactive | first frame ≤ 500 ms, interactive ≤ 1 s | per-page CPU in `runs/*/native/` |
| Engine start | `relay serve` → socket answering | ≤ 20 ms on a populated store | 4.6 ms |
| At rest, N quiet sessions | 30 s idle | **0 % CPU, 0 wakeups** in engine *and* client | engine 0/0 (2026-09-19); client not yet zero (§5) |
| Agent edits a design | `design.apply` → the reply, and the open board repainted | engine lock ≤ 16 ms for a list; an edit of one node does not grow with the design | one node: 0.43 M instructions, 0.04 ms at 500, 2,000 and 5,000 nodes; the largest lists (group of 1,999 of 4,998 siblings 29.8 ms, delete of 4,998 42.0 ms) are linear in the list and still over 16 ms (`DESIGN-2026-10-20-scale.md`) |
| Another window's edit reaches an open board | `design.changed` → board repainted | the client's main thread inside a frame | 4.4 ms at 1,721 nodes, 10.7 ms at 4,903 (was 16.2 and 40.4); nothing at rest (`DESIGN-2026-10-20-scale.md`) |
| An agent renders a page | `design.render` → PNG, boxes and issues in the agent's hands (the desktop app draws; BUS.md §6.2) | each main-thread step (layout, boxes, content, paint) under 8 ms on the 1,721-node fixture at scale 1; the whole answer under 1 s at p95 (render-SPEC-v2 §9) | 1,721 nodes, dev profile: `render-paint` median 7.5 ms, p95 8.4–9.4 ms (just over), every other step under 3 ms at p95; the reply in about 50 ms with encode (31 ms) off the main thread (`DESIGN-2026-10-20-smoke.md`; `RELAY_DESIGN_TRACE=1` prints each step) |
| A frame of Play | frame clock tick → the page repainted with its movers posed | the frame's build under 8.3 ms at p95 (120 Hz) | 1,721 nodes, 50 movers: median 0.09–0.13 ms, p95 0.14–0.15 ms, against a whole rebuild at rest of 1.5–1.6 ms; the first frame costs a rebuild, once (`DESIGN-2026-10-20-play.md`) |
| Phone cold start | tap → start screen with cached data | TTID ≤ 1 s mid-range | not measured (no Macrobenchmark yet) |
| Phone reconnect | link up → replica current | no visible stall; UI never blocked | not measured |

## 3. Invariants — breaking these is a cliff, not a slope

- **One store connection behind one mutex; plain `Engine::register` handlers run inside a
  transaction holding it** (`BUS.md` §5.1). Anything slow there stalls every other request —
  including the session list and scrollback a person is watching. Slow reads go in
  `register_unlocked`; slow mutations in `register_staged` (`prepare` unlocked, `finish` locked).
  The 2026-09-19 baseline showed what a violation costs: `session.list` 35 ms during an overlap
  scan, 140 µs after the fix.
- **After-commit closures run after the lock is dropped but before the reply is sent.** A slow
  after-commit (e.g. `project.relink` runs `git worktree repair` there) does not block others but
  does block the caller.
- **One client connection serializes**: on a socket, up to 8 `register_unlocked` queries run
  concurrently, but every other op waits for in-flight queries to drain and then runs inline
  (`socket.rs`). Everything the GUI sends on its shared control connection that is not unlocked is
  serialized — a slow plain op delays the next page's read.
- **`session.input` never touches SQLite** (D148). Keystrokes answer from memory.
- **Every subprocess from a handler goes through `proc::output_with_timeout`**, which sleeps in `poll` on the
  child and its pipes. No timed look at whether a child has ended: each costs half its interval.
- **Files written in the same second as git's index are read whole at every `git status`** until the index is
  written again later. What makes a checkout quickly must settle it (`worktree::settle_index`).
- **Prefer `prepare_cached`**; the store's statement cache holds 128 (`store.rs`). Plain
  `query_row`/`execute` with SQL text recompile every call.
- **Adding a column** = a migration appended to `store::MIGRATIONS` + `SCHEMA_VERSION` bump; time a
  table-rebuild migration on a large store before shipping.
- **A reply is written once, as text.** On the socket a handler's result goes from its type to the
  line it is sent as (`Engine::dispatch_line`); a tree of values in between was most of a big
  query's cost. The same for events: one line is made and every subscriber is sent it.
- **The GTK main thread does no I/O**: parse and decode on the tokio reader task (the client
  already does), disk reads via `gio::spawn_blocking` or the runtime's blocking pool.

- **What grows with a chat or a design is a cliff.** Rows are kept and spliced (`relay_chat::Rows`),
  a scene's copy shares its parts (`relay_client::design::shards`), and a change lays out only its own
  artboards. A loop over all of them per event brings back what these took away.

## 4. Measuring each half

**Engine** — `python3 scripts/perf/baseline.py --quick` for a check, the full run for a reading;
add a scenario to `examples/perf.rs` for any new path; add a `path.*.during_*` scenario for any fix
that takes work out from under the lock (and check the slow op is still in flight when the hot one
goes out — the harness reports `overlap`).

With `--wire` the person's requests are answered to the line the socket sends, which is what a window
pays for; without it they stop at a tree of values. Say which a number is.

**The v5 window** — `apps/relay-desktop/scripts/bars.py` for its bars. For the cost of one thing the
window does, count its instructions (`perf stat -e instructions:u -p <pid>`) over the same scripted
scenario on two builds in the hidden stage, and ask who wants each frame before making a frame cheaper:
most of what was won there was frames nobody needed (`V5-SPEED-2026-12-17.md`). What each everyday action
takes: `scripts/actions.py` on the stage (`V5-ACTIONS-2026-12-21.md`).

**Native client** — builds on a developer machine with GTK 4.22 (not on CI or the usual agent
image; say so when you could not build). **Open windows only inside a private virtual compositor,
never on the person's desktop:**

```bash
SOCK=relay-headless-$$
kwin_wayland --virtual --no-lockscreen --socket=$SOCK --width 1440 --height 900 >/dev/null 2>&1 &
KWIN=$!
for i in $(seq 100); do [ -S "$XDG_RUNTIME_DIR/$SOCK" ] && break; sleep 0.05; done
WAYLAND_DISPLAY=$SOCK DISPLAY= GDK_BACKEND=wayland python3 scripts/perf/native-baseline.py
kill $KWIN
```

Keep `--no-lockscreen` (a locked virtual session never delivers frame callbacks). Useful lenses:
`GDK_DEBUG=frames` (frame log), the GTK Inspector's frame timings and recorder, `sysprof` with GTK
marks, `perf record -g -p <pid>` at rest and during a scripted interaction, and wakeups from
`/proc/<pid>/status` over 30 s.

**Design canvas** — three instruments, each in `DESIGN-2026-10-20-scale.md` or `-play.md`:

- *Engine and scene rows*: `perf run 'op.design*' 'path.design*' --counters` (add `--sql` for every
  statement's text, count and SQLite time). The rows are 37: one-node edits, a 1,000-edit batch and its
  undo, subtree deletes, group and ungroup of 1,999 of 4,998 siblings, `design.get`, and the canvas's
  commit and reread at 1,721 and 4,903 nodes. Compare instruction counts; three runs of one build agree
  within 0.7 %, and the load does not move them.
- *The ratchet*: `python3 scripts/perf/ratchet.py` takes three runs of those rows and fails when a
  row's median is over its ceiling in `scripts/perf/ratchet.json` by more than 1.5 %; `--lower` writes
  every row that came under, `--reset` sets all after a new toolchain. A ceiling is raised only by
  hand, with the reason in the commit. It needs the CPU's counters (`perf_event_paranoid` ≤ 2 and a
  PMU), which CI's virtual machines lack, so run it before merging a change to the design engine or
  the scene; it is not a CI job.
- *The client*: `scripts/perf/design-scale.py` (CPU per edit, gallery alone and board open, 1,721
  and 4,903 nodes) and `RELAY_DESIGN_TRACE=1` (`DESIGN_TRACE` lines for layout, content, draw,
  reread, commit, `play_frame` and a render's steps), both inside `kwin_wayland --virtual`. A frame of
  Play is also an ignored test, `a_play_frame_builds_within_its_budget` in `paint.rs`, which fails over
  8.3 ms at p95 and needs a display, so CI does not run it.

**Android** — no SDK in agent sessions: a change under `apps/relay-android` is written, not built,
and the summary says so. `:core` is plain JVM, so its terminal parser, replica and outbox rules can be
measured with JVM benchmarks without a device. Device-level numbers need the human's phone or an
emulator (`docs/ANDROID.md`); the app has no Macrobenchmark or Baseline Profile module yet (§5).

## 5. Leads for the next audit

From a read of the code on 2026-10-14 — **not measured**. Each is a hypothesis to measure first;
several may turn out to be cheap enough not to matter. File paths are current as of that date.

### Engine

1. **Frequent GUI reads are plain `register`** — `session.list`, `project.list`,
   `workspace.list`, `task.list`, `mailbox.list`, `module.list`, `notify.list`, `dashboard.get`,
   `settings.get`, `guardrail.holds.list` take the store lock and serialize on the control
   connection. Pure SQL, so short — but each `refresh()` and each mutation's follow-up `refresh()` +
   `refresh_page()` runs several. Measure the GUI's connect burst and one mutation's follow-up as
   scenarios; consider `register_unlocked` on a read connection for the hot reads.
2. **`usage.get` walks `~/.codex/sessions`** (up to 20 000 files) and reads the tail of up to 32 of
   them on every call (`usage.rs`, `provider.rs`) — and the status bar calls it on connect and on
   `usage.changed`. **Measured 2026-10-14, cleared:** ~1.3 ms of work on a real home (478 files,
   4.0 GB), unlocked (`BASELINE-2026-10-14.md` §2).
3. **Handlers that still do filesystem work under the lock**: `app.resources.get` (`/proc` per
   session), `app.backup.list` (`read_dir`), `device.build` preamble (signing profile, temp script,
   probes), `task.approve` (`gix::open` + `rev_parse`), `project.add` (canonicalize, `.git/HEAD`),
   PATH lookups via `which`. Each is probably sub-millisecond — confirm and move what is not.
4. **`git.fetch` every 300 s from the GUI** (staged, network in the unlocked phase) — confirm it
   never holds the lock while the network is slow, and skip it while the window is hidden.
5. **Background workers wake every second** (orphan reaper, purge, arbiter runner) to check a
   longer interval. Check the at-rest wakeup count with them running; sleep until the next deadline
   instead.
6. **`file.tree` badges and `git.status` still spawn `git status --porcelain`** per call (FIXES
   2026-09-20 "Not done") — the watcher's events are the invalidation signal for a memo.

### Native client

7. **Cleared 2026-10-14; regressed by a6701d2 (agents in the sidebar) and cleared again 2026-10-28** — agent rows and lamps update in place, 40.6 M → 2.9 M instructions per `session.intent` (`FIXES-2026-10-28.md`; `--burst-only` row `burst-intent-200` guards it). A signature guards the rebuild (BASELINE §2). Original lead: **the sidebar rebuilds on every `session.changed`**: `render_projects` serializes all projects
   and workspaces to JSON to hash them, then `clear()`s and rebuilds the whole box when anything
   changed (`shell/registry.rs`); status counts rebuild on every reconcile (`status.rs`). With many
   sessions emitting state changes, count widgets created per event and frame time during a burst.
8. **The board fixed 2026-12-17** (a screenful first, the rest between frames: 423 → 83 ms at 2 000 tasks,
   `V5-SPEED-2026-12-17.md`); the other lists open. Measured 2026-10-24 (`FIXES-2026-10-24.md`): the board's first opening is 352 ms at
   400 tasks and 577 ms at 2 000, all widget construction; `native-baseline.py --board-tasks`
   times it. Original lead: **No `GtkListView` anywhere.** Mailbox (200–1 000 rows) and git files (up to 500 per group)
   `clear()` and rebuild on change; file-tree rows are "a dozen widgets and controllers" each, 500
   per folder; Money reads a whole period's transactions with no limit. Measure page-open time and
   memory at realistic and 10× sizes; recycle rows (ListView + factory) where it is a measurable win.
9. **The folders fixed 2026-12-17** (asked at once: 1.2 → 0.3 ms for eleven); the Git panel's five reads not
   looked at. Original lead: **Editor invalidation fans out sequentially**: after a 1 s debounce, one `file.tree` for the
   root then one per expanded folder, one after another; the git panel then runs five reads
   (`editor.rs`, `code_git.rs`). Measure with ten folders expanded; batch or parallelize (they are
   unlocked queries, up to 8 concurrent per connection).
10. **Fixed 2026-10-24** — 272 → 4 path syscalls on the GTK thread per 100 file changes
    (`FIXES-2026-10-24.md`, `--events-only`). Original lead: **Synchronous `canonicalize` on the GTK thread** for every `file.changed` event (`editor.rs`
    `concerns()`, up to three per event) and per symlink while filling the tree. Cheap on a local
    disk, a stall on a slow or network one; canonicalize once and cache.
11. **Fixed 2026-10-24** — 0 requests in 325 s minimized (was a fetch and two drift reads per
    5 minutes); usage clock, wallpaper and Resources wait for the window too (`FIXES-2026-10-24.md`,
    `--hidden-only`). Original lead: **Timers that run while the window is hidden**: drift fetch (300 s), usage labels (30 s),
    wallpaper rotation (default 15 min), the start screen's endless tick callback. Only terminal
    streams detach when minimized. Measure client CPU and wakeups at rest, minimized and visible;
    the target is zero.
12. **Startup builds every page up front** (`Ui::build`: all pages, all Money/Arbiter/Avex/Threads
    pages), installs 14 fonts and icons, then **creates and presents the Notes window** before
    connecting; on connect it issues ~20 reads (six `settings.get`, three `notify.list`…).
    Measure launch → first frame → interactive; build pages lazily on first show; batch the
    connect reads.
13. **Measured 2026-10-24, no change** — a connection of its own costs ~44 µs over the shared one
    at p50 (`--connect`). Original lead: **Each lifecycle op and each `device.list` opens a new socket connection** (`client.rs`,
    `status.rs`). Connect + ping is ~24 µs on the engine side, so probably fine — confirm the
    client side.
14. **Terminal feed on the GTK thread** does base64 decode + a mode scan + `feed` per chunk with
    adaptive pacing (16 KiB–1 MiB per frame). Measure keystroke latency *during* a flood (the
    budget is p99.9, not p50) and Ctrl-C responsiveness. Related: the event loop
    (`while let Ok(notice) = notices.recv().await` in `app.rs`) and every `spawn_future_local`
    run at GLib's default priority, above redraw (120) — a burst of events or output that is
    drained without yielding can hold off painting. Check frame gaps during an event burst.
15. **Not attributable yet (2026-10-24)**: GTK here has no symbols; get them (debuginfod) before
    profiling style recalculation. Original lead: **CSS**: one ~2 600-line static provider; broad selectors (`*`, `window > box, stack,
    scrolledwindow`, `> *:not(button)`); transitions on every button. Measure style-recalc cost in
    sysprof during a sidebar rebuild before touching anything.
22. **Measured 2026-10-28, open** (`FIXES-2026-10-28.md`): the start screen's pulse. It now runs
    only while the window is focused and someone used it in the last 10 s (idle: 20 % → 0.07 % CPU),
    but while it runs each pulse (2.6 s of every 4.8 s) redraws the whole field in Cairo on the CPU,
    ~25–30 % CPU. Draw the field as GSK nodes with the dot layer cached (M).

### Android

16. **No Baseline Profile or Macrobenchmark** — the first, cheapest startup win (Google cites ~30 %);
    `profileinstaller` is already a dependency. Add a `:baselineprofile` module with the startup and
    board journeys; prove it with `CompilationMode.None` vs `Partial`.
17. **One `entity` table holds every kind**, and every `observe*` Flow queries it — any write
    re-runs every observer (`RelayDb.kt`). `ShellModel` combines 11 flows. Count re-emissions per
    synced event; add `distinctUntilChanged`, narrow queries, or split hot kinds into their own
    tables.
18. **`Fetch.All` on every connect** pages every task, then per project notes, mail and labels,
    plus the 12 newest threads in full. Measure on a large project set over a slow link; fetch
    deltas since the last sequence where the door can serve them.
19. **The terminal view draws under the same lock the feed takes**, per character, on the main
    thread (`TerminalView.kt`, `TerminalFeed.kt`), and the parser advances one byte at a time.
    Measure frame time during a flood on a mid-range phone; snapshot rows under the lock and draw
    outside it; batch runs of same-style text.
20. **Lists**: no keys on file search hits and `FileText` lines; Guardrails renders with `forEach`
    inside a scroll; all skills/plugins sit in one `LazyColumn` item. Fix where a profile shows
    jank.
21. **No StrictMode in debug builds** — add it to catch main-thread disk and network.

## 6. Guardrails

What exists: the harness and its readings, the "store lock over budget" log, `path.*.during_*`
scenarios, and a local ratchet on the design rows (§4, `scripts/perf/ratchet.py`). What does not
yet: a **ratchet in CI**. `ci.yml` runs no benchmark, and the design ratchet needs the CPU's counters. The next step after
the audit is a small deterministic gate — instruction counts (gungraun or the harness under
callgrind) for the hot ops (`session.list`, `task.list`, `session.input`, `session.scrollback`
tail, `file.tree`, engine startup), with a checked-in baseline lowered when it drops, run on the
headless crates CI already builds.
