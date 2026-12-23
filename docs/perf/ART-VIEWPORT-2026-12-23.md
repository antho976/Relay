# How smoothly the Viewport tab draws (2026-12-23)

The Viewport tab of Relay's window shows the 3D work the chat's agent makes with `art_show`
(`docs/ART.md`, "Showing it"). This is what it draws at, for three things: a prop turned by a drag,
the character `saint.star` (SK_Saint, 329,627 triangles, 92 bones) standing still while the view is
turned by a drag, and the same character playing its clip `Stand`. No code was changed: these are
the numbers of commit `7f9045019` (branch `viewport-fps`) as it stands.

Every number is from the hidden stage (`apps/relay-desktop/scripts/stage.py`, a private kwin virtual
compositor). Nothing was opened on the desktop.

**The machine was not quiet.** The one-minute load average was 16 to 32 for the whole run (other
sessions were building: relay-art, UnrealEditor and shader compilers). The wait for a load under 4 ran
its 15 minutes and the machine stayed above it, so these numbers were taken as the coordinator asked,
with the load written beside each run. They are a first set; re-run them on a quiet machine
(commands below) before reading small differences into them.

## What, how

- **The stage.** `stage.py up --repo <worktree> --size 1600x1000 --frames`, with `V5_TIMES=1` in the
  environment. `--repo` makes the stage's first project a clone of this worktree, so the chat's folder
  holds `crates/relay-art/recipes/`. `--frames` makes the window draw every frame it is offered, so
  its frame rate is the display's. The chat is `ivory-egret`, in the stage's first project.
- **The models.** `relay-art --local show <recipe> '<json>'`, run in the chat's folder. It writes
  `.relay-art/viewport/state.json` and the `.glb` there, which the tab reads. `--local` is needed on
  this machine: without it the call goes to the relay-art daemon on `$XDG_RUNTIME_DIR/relay-art.sock`,
  which is shared by the whole session, and an older daemon answered `no call named "show"`.
- **The tab.** The chat's side panel is opened (the toggle at the top right of the window, 1489,20),
  then the Viewport tab (the cube icon, 1003,62). The tab reads the file when it is first shown and
  again when the model is written: it picked up each new model without a click.
- **The measurement.** `viewport_run.py` reads the window's processor time and memory from
  `stage.py stat`, takes the byte offsets of `target/desktop-stage/window.log` around the action, and
  `viewport_stats.py` reads the `V5_TIMES` lines in that stretch:
  - `frame main`: the time the window's own thread takes over each frame (`times::frame`);
  - the gap between the stamps of consecutive frames: the frame interval;
  - `{"viewport":"moves"}` and `{"viewport":"still"}`: how long the studio (`relay-solid`, on the
    Viewport's thread, `viewport/stage.rs`) took for each picture, and the picture's size;
  - pictures a second: the studio's pictures, against the window's frames a second.
- **The actions.** (a) `stage.py drag 1200 500 400 0 90`: a drag 400 pixels to the right in 90 frames
  (about 1.5 s), then 1 s more. (b) The same drag on the standing character. (c) Nothing: the clip
  plays on its own for 40 s after it is shown (`ALONE`, `viewport.rs`), measured in three 12 s runs.
  Three repetitions of each; the view is not reset between them.

## Machine

AMD Ryzen 7 9800X3D (8 cores, 16 threads), CachyOS, kernel 7.3.6-3-cachyos, rustc 1.100.0 (Arch).
The virtual output is 1600 x 1000 at 60 Hz: the frame interval's median is 16.6 to 16.7 ms.

Builds: `relay-desktop` with `cargo build --release` (target folder in the worktree, the release
profile of `apps/relay-desktop/Cargo.toml`); `cargo build -p relay-cli` for the `relay` binary the stage
starts the engine with (the form `cargo build -p relay-cli -p relay-core --example chat_stage` builds
the example but not that binary); `cargo build -p relay-core --example chat_stage`; and
`cargo build --release --locked --manifest-path crates/relay-art/Cargo.toml`. The first builds ran with
`CARGO_BUILD_JOBS=5` and at normal priority; the relay-art build was lowered in place to `nice 19`
when the course correction came, and the window and the stage ran at normal priority throughout.

## Table

Window: frame main = the window's thread per frame. Interval = between frame stamps. Dropped = frame
intervals of 30 ms or more. Studio = one picture on the Viewport's thread, while it moves. CPU is the
window's processor time over the run, in per cent of one core. RSS is the window's resident memory.

| Scenario | Run | Load before | Frame main median / p95 / worst (ms) | Interval median / p95 / worst (ms) | Frames a second | Dropped | Studio median / p95 / worst (ms) | Pictures a second | Window CPU | RSS (MiB) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Prop SM_Horn, turned | 1 | 16.2 | 2.18 / 3.52 / 167.8 | 16.69 / 18.09 / 182.5 | 57.5 | 2 | 4.20 / 7.90 / 44.5 | 31.9 | 118% | 173.1 |
| | 2 | 16.2 | 2.31 / 6.40 / 11.7 | 16.66 / 18.87 / 24.4 | 60.9 | 0 | 4.60 / 22.70 / 81.7 | 30.5 | 110% | 173.1 |
| | 3 | 16.0 | 2.65 / 10.81 / 17.4 | 16.65 / 24.25 / 43.8 | 59.9 | 2 | 7.50 / 18.60 / 80.2 | 31.1 | 117% | 173.1 |
| SK_Saint standing, turned | 1 | 31.3 | 2.97 / 6.21 / 16.8 | 16.74 / 21.35 / 31.7 | 60.6 | 1 | 42.75 / 49.70 / 50.5 | 13.0 | 287% | 162.0 |
| | 2 | 31.3 | 5.97 / 19.33 / 33.8 | 16.72 / 31.13 / 37.0 | 57.7 | 11 | 61.30 / 140.00 / 148.7 | 6.8 | 165% | 164.8 |
| | 3 | 32.1 | 3.08 / 11.63 / 23.1 | 16.45 / 25.77 / 31.0 | 59.8 | 1 | 37.20 / 80.90 / 174.0 | 12.0 | 323% | 165.5 |
| SK_Saint playing `Stand` (12 s) | 1 | 26.8 | 4.77 / 13.52 / 31.8 | 17.01 / 26.05 / 43.2 | 59.1 | 11 | 55.10 / 96.50 / 204.3 | 16.9 | 239% | 174.5 |
| | 2 | 26.8 | 3.88 / 15.54 / 34.6 | 16.69 / 26.83 / 44.2 | 59.1 | 15 | 38.30 / 86.30 / 184.6 | 22.6 | 309% | 174.7 |
| | 3 | 26.5 | 4.38 / 14.04 / 45.0 | 16.81 / 25.34 / 52.4 | 59.2 | 13 | 47.90 / 93.10 / 349.8 | 18.5 | 240% | 175.7 |

Medians of the three runs:

| Scenario | Frame main median / p95 (ms) | Dropped | Studio median (ms) | Pictures a second | Window CPU |
|---|---:|---:|---:|---:|---:|
| Prop, turned | 2.3 / 6.4 | 2 | 4.6 | 31 | 117% |
| SK_Saint standing, turned | 3.1 / 11.6 | 1 | 42.8 | 12 | 287% |
| SK_Saint playing `Stand` | 4.4 / 14.0 | 13 | 47.9 | 19 | 240% |

Memory: the stage's `stat` also reports `held` (PSS plus swapped), 561 to 565 MiB across the nine runs.
That figure includes memory the graphics driver shares with other programs, which moves with them
(`stage.py`'s `stat` says so), so RSS is the number to compare. There is no reading of the window at
rest without a Viewport to set against it, so the memory cost of the tab is not separated out here.

## What is slow, and why

1. **The window's own thread is not what is slow.** Its frame main time has a median of 2 to 5 ms
   and a 95th percentile of 3.5 to 19 ms. The frames come at the display's rate (57 to 61 a second).
   Frames of 30 ms or more do happen: 0 to 2 in each 3 s drag of the prop, 1 to 11 in the saint's drags (11
   in one run), and 11 to 15 in 12 s of the saint playing (about one a second, with the worst at 45 ms). I did not find the cause of
   those spikes: they happen with 16 threads at a load of 16 to 32, where a preempted thread shows as
   a long frame, and I did not profile on a quiet machine. The frame main time itself is under 16.7 ms
   at the median in all nine runs.
2. **The character is what is slow.** While a prop turns, the studio takes 4 to 8 ms for each picture, and
   the picture is redrawn about 31 times a second. While the saint turns it takes 37 to 61 ms a picture
   (median 43 ms in the reported runs), so the turn is redrawn 7 to 13 times a second against the
   window's 60. Playing `Stand`, it is 38 to 55 ms a picture, 17 to 23 a second.
3. **Fewer pixels do not help.** Over the saint's pictures, the median at 656 x 836 is 44.3 ms and at
   524 x 668 it is 44.4 ms (696 pictures of the clip, 98 of the drags). So the cost is per model, not per
   pixel. `Pace` (`apps/relay-desktop/src/viewport/stage.rs`, `Pace::took`, lines 158 to 186) lowers the
   picture's scale when a picture is slow, and the pictures did get smaller, but it cannot buy back time
   the pixels do not cost. The per-model work is the studio's pass over the whole figure:
   `crates/relay-solid/src/studio/frame.rs`, `Studio::pass` (line 457), which runs `Studio::stand` first
   (line 458). While the clip plays the pose changes with every picture, so `stand` poses the whole
   figure again (line 434, `model.stand`); a turn with the pose still is not `stand`'s work (it is cached,
   line 431), and it still takes 37 to 61 ms, so the rest of `pass` (the triangles, 330,000 of them, for
   each picture) is most of it. I did not put a profiler on it, so which part of `pass` is the cost is a
   reading of the code, not a measurement.
4. **Processor.** The window takes about 115% of one core for the prop and 165 to 323% for the saint:
   the studio's threads working on each picture. On this machine, which was already busy, that work
   competes directly with everything else running on it.

## The same later, on a calmer machine

The studio alone, without the window (`cargo run --release -p relay-solid --example studio -- SK_Saint.glb out.png size=656x836 rounds=0 bench=1`:
120 pictures, turned 3 degrees each), at a load of 7 to 12:

| The saint, 329,627 triangles | Median / 95th (ms) | Processor time a picture |
|---|---:|---:|
| 656 x 836 | 16 to 19 / 18 to 27 | 100 to 116 ms |
| 328 x 418 | 12.1 / 13.8 | 66 ms |

So a machine with room draws the turn some 50 to 60 times a second, and point 3 above is an effect of the load: with every
thread taken, waiting is most of a picture, whatever its size. A profile puts 64 % of the time in the tiles (`scene::strip`: covering and lighting pixels),
5 % in the key light's shade and under 2 % in posing.

**Tried and taken out:** a lighter make of the model for pictures of it as it moves, corners within a small room that face one way
made one, seams kept shut. At 155,000 triangles 12 to 15 ms (from 16), at 93,000 11 to 14 ms with specks in the scarf's folds; 100 ms more for every
file read and 15 MB. The triangles that are left are still about a pixel each, so there is about as much to light. What would help is
the graphics card.

## Commands to repeat it

On the worktree root, with the machine quiet (`uptime` load under 4):

```sh
# builds (lower priority, 3 jobs; the window stays at normal priority when it runs)
cd apps/relay-desktop && CARGO_BUILD_JOBS=3 nice -n 19 ionice -c3 env CARGO_TARGET_DIR=$PWD/../../target/relay-desktop cargo build --release && cd ../..
CARGO_BUILD_JOBS=3 nice -n 19 ionice -c3 cargo build -p relay-cli
CARGO_BUILD_JOBS=3 nice -n 19 ionice -c3 cargo build -p relay-core --example chat_stage
CARGO_BUILD_JOBS=3 nice -n 19 ionice -c3 cargo build --release --locked --manifest-path crates/relay-art/Cargo.toml

# the stage, in the background (V5_TIMES=1 writes the window's times to target/desktop-stage/window.log)
V5_TIMES=1 python3 apps/relay-desktop/scripts/stage.py up --repo "$PWD" --size 1600x1000 --frames &

# the chat's folder: the stage's first project's chat ivory-egret
python3 apps/relay-desktop/scripts/stage.py ask session.list '{"project_id":1}'   # its "worktree"
F=<that worktree>; ART=$PWD/crates/relay-art/target/release/relay-art
# in the window: click the chat (60,302), the panel toggle (1489,20), the Viewport tab (1003,62)
python3 apps/relay-desktop/scripts/stage.py click 60 302; python3 apps/relay-desktop/scripts/stage.py click 1489 20; python3 apps/relay-desktop/scripts/stage.py click 1003 62

# the models (--local: no shared daemon)
(cd "$F" && "$ART" --local show crates/relay-art/recipes/modelling.star '{"of": "SM_Horn"}')
(cd "$F" && "$ART" --local show crates/relay-art/recipes/saint.star '{"of": "SK_Saint"}')                  # standing
(cd "$F" && "$ART" --local show crates/relay-art/recipes/saint.star '{"of": "SK_Saint", "clip": "Stand"}')  # playing

# the measurements: three of each
for n in 1 2 3; do python3 apps/relay-desktop/scripts/viewport_run.py prop-drag-$n drag 1200 500 400 0 90; done
for n in 1 2 3; do python3 apps/relay-desktop/scripts/viewport_run.py saint-still-drag-$n drag 1200 500 400 0 90; done   # after the standing show
for n in 1 2 3; do python3 apps/relay-desktop/scripts/viewport_run.py saint-clip-stand-$n still 12; done            # right after the clip show: the clip plays 40 s, enough for the three
python3 apps/relay-desktop/scripts/stage.py shot target/desktop-stage/viewport.png   # optional: the tab, for a look

python3 apps/relay-desktop/scripts/stage.py down
```

`viewport_run.py` prints the load before each run, the window's processor time and memory, and the
numbers of `viewport_stats.py` for the run. The scripts are `apps/relay-desktop/scripts/viewport_run.py`
and `apps/relay-desktop/scripts/viewport_stats.py`. The saint's first show takes about 45 s (its
build); the later shows of it are quick.

## Caveats

- The first pass of these runs had a units bug in `viewport_stats.py` (the stamps are milliseconds,
  and the studio's lines start with `@<time>`), so its picture numbers read as absent and its frame
  intervals were wrong. Its window frame times roughly agreed with the second pass. Only the second pass
  is in the table; the scripts in the repo are the fixed ones.
- `--frames` makes the window ask for a frame at every render, so with `--frames` the window draws at the
  display's rate even when nothing changes. I did not run the same actions without `--frames`, so I cannot
  say how much of the processor time it adds; the processor time with nothing moving was not measured.
- Three repetitions each, on a machine at a load of 16 to 32. Differences inside one scenario of a few
  milliseconds are not meaningful.
