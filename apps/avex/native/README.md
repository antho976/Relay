# Avex RS

Avex, the gym app, in Rust drawn with wgpu (`../docs/RS_PLAN.md`, `../docs/RS_SPEC.md`), on the real
store (`crates/relay-gym`), on the desktop and as an Android APK. Every stage of the plan is built
(the sections below, by stage); on 2026-12-04 the screens took Relay design 52 ("Avex · old + new
mix": the old app's red on the RS layouts, the coach behind a bell, Settings as an index of
categories, the accent picked at run time). Nothing has run on a phone or a watch yet.

## What it is made of

Its own Cargo workspace and `Cargo.lock`, not a member of the root one, like `apps/tally/native`.
One crate, `crates/avex-rs` (library `avex`, binary `avex-rs`):

| File | What |
|---|---|
| `gfx.rs`, `shader.wgsl` | The GPU: one pipeline, instances of one quad with a signed-distance edge, a glyph atlas and an image atlas (progress photos). Unchanged from Relay Code. |
| `draw.rs` | The canvas: boxes, outlines, arcs, text (fontdue), icons, stroked paths (zeno) and pictures (Relay Code's picture atlas, stage 7). Units are 1/390 of the phone's width. Relay Code's, trimmed (no rich runs or text-size setting) and given letter spacing, Avex's faces and `stroke_path` for sparklines. |
| `ui.rs` | The finger: taps, presses, drags, scrolling, and the layers that keep a tap from falling through an overlay. Unchanged from Relay Code. |
| `motion.rs` | Motion for screens drawn anew every frame: a screen asks by name how far in a thing is (`appear`), where a value is on its way to its target (`follow`, `spring`) or whether a moment is still playing (`kick`, `pulse`); a name not asked for is forgotten, and the app draws on only while something moves. The values are the Kotlin app's (`ForgeMotion`: 150 / 240 / 320 ms, decelerating; a small bounce for a set, a record and a press). What moves: a page opened slides in from the right and back from the left, the workout and its summary rise, a tab's content only fades (`App::page_in`); every control dips to 97% under a finger and springs back (`App::dip_pressed`, found by where it is through `Ui::pressed_control`, so no page has code for it); sheets rise and slide back out, dialogs and snackbars ease in and out (`Canvas::region`, below), what opens in place slides open and shut (`kit::reveal`), a switch's knob glides, a sheet's height follows what it holds, the lens line glides between tabs; in a workout a logged set lands in its row (a record from 85% with an overshoot), the card slides in from the side of the list the next lift lies on, the rest's line and bubble come in, the strip's volume counts up; the summary's figures come in 45 ms apart. Off (every answer its end state) with the phone's "Remove animations" (`Host::animations_off`) and under a pinned clock, so shots and tests draw pages at rest; `--shot --motion MS` draws MS after the last step with motion running, and `--then press:NAME` rests a finger on a control. Nothing loops: the Kotlin rest timer's breathing ring, its smooth sweep between seconds and the confetti are left out. |
| `kit.rs` | Shared controls (the light key, a quiet key, the Undo pill, the meter, the tab bar, `above`/`hold`/`release`) and `Col`, the column layout every page is placed by. Relay Code's kit, trimmed. |
| `theme.rs` | Avex's colour tokens and type ramp. No hex anywhere else. The accent-bearing tokens are functions of one `Palette`, set at start and on each Appearance change. |
| `glyphs.rs` | The drawn icons (24-unit grid, 1.75-unit stroke), 32 of them (`glyphs::NAMES`): the tabs' four, arrows and chevrons, the workout's keys, the wrench, the cog, the bell. Relay Code's mechanism, hand-written paths. |
| `store.rs` | The store's worker thread: it owns the one `Avex` (`avex.db`), takes `Cmd`s, answers with the whole worded `State`, and wakes the loop. The UI thread never touches SQLite. One worker per process (`store::process`, a `Shared` both doors send `Job`s to): the screen's `Link` and the watch's listener. |
| `watch.rs` | The watch's phone end (stage 4): the wrist's messages handled on the worker (each command once per id, its ack kept in the store), what the wrist is sent worked out from the screen's own `State` and sent only when it changes, the buzz ack carried to the shell. Below. |
| `today.rs` | What the pages say, from a snapshot of the store: today's answer, the week, the readings, Recent, the interim workout's lifts. Pure; "today" is passed in. |
| `seed.rs` | The demo store (`--demo`, tests): a program and five weeks of workouts made through the store's own calls from a fixed seed. |
| `setup.rs` | The first run: the history question (bring in the Kotlin backup, or start empty), the import's steps and its summary, then the week and the gear; and the page that says the store did not open. |
| `backup.rs` | The Kotlin app's backup on its way in: the ZIP unzipped (the `zip` crate) with Kotlin's caps, an encrypted file, a path out of the backup (zip slip) and a cut-short ZIP refused before the store is touched, `import_kotlin` run, the photos and the avatar copied after the commit, the work folder deleted on every path; the summary the page draws. |
| `shell.rs` | What Android shows and schedules for a workout, decided in Rust (`decide`): the foreground service's notification (title, text, a countdown to an instant or a count-up), the exact alarm at the rest's end or none (or "leave it": the rest just reached zero), and what the alarm shows at zero. The Java shell only carries it out. |
| `clock.rs` | The frame clock (`now_ns`, CLOCK_MONOTONIC, pinned in tests) and the rest's clock (`boot_ms`, CLOCK_BOOTTIME, Android's `elapsedRealtime`). |
| `workout.rs` | The workout screen (RS_SPEC 3.2), ported from the Kotlin `DayContent`: bar and comparison line, the open card with its set table, rows edited in place and swiped away with Undo, the RPE picker, the reps-left row, the next set's box with owned-weight steppers, LOG SET with hold-to-repeat, the rest line, bubble and controls, SKIP, Up next, Done / skipped, the warm-up page and "Short on time?", the leave and finish dialogs. A set is drawn at once and settled when the worker answers. |
| `day.rs` | The workout screen's rules, pure: the lines it prints, the comparison, the stepper's owned weights, the rest between rows, when the effort row asks, VIDEO's YouTube search (`video_link`). |
| `chart.rs` | The lift's chart sheet (`ExerciseChartSheet`): the bests, the logged line with dots, the dashed two-session projection (`projection`, never under zero), RECENT SESSIONS. |
| `summary.rs` | The finish summary (`SessionSummarySheet`): built by the worker at the finish (`build`), drawn over the screen until Complete; the effort question for each lift with none (`unrated_set`). |
| `haptic.rs` | Which workout moments buzz the phone (Kotlin's `SetLogHapticCues` and `RestTimerHapticCues`), a pure tracker fed after every frame; `Host::haptic` plays it. |
| `body.rs`, `anatomy.rs` | The body map: Kotlin's front and back figures as path data (`anatomy.rs`, generated from `BodyAnatomy.kt`, its 155 region paths and two outlines unchanged), each region lit by `heat` (faint to the accent by sets over the busiest muscle's), and "less ⟶ more sets". |
| `train.rs` | Train (Relay design 52, page 1, frame A: design 48's layout A without the coach section and "Different day"): the answer, the red key, the week, the two readings (Last workout with its PR tag and volume bars), Recent, and the bell with its count. Since 2026-12-05 (the owner's notes): under the title only the plan's line, the reason said only when it changes the day (`today::said_of`: unwell, easing back, low readiness, a sore muscle, a deload); a Recent row leads with a small figure, the half of the body the workout trained most lit by its sets (`body::badge`, from `Avex::session_lift_sets`), with the day in its second line ("Yesterday · 38 min · 6 lifts · 14 sets"); "ALL HISTORY" sits at the Recent heading's right. |
| `notify.rs` | The notifications feed behind Train's bell (the Kotlin app's page, holding what Train's coach section held), one list since 2026-12-05 with no section headings (`feed`): the check-in, the coach's changes (Undo, days left or outcome, the hold reason), the gear advice, the cardio planned, then the block's meter and the way into the Coach page; the line under the title counts what needs you and the coach's changes. `groups` words it, `waiting` is the bell's count, `page` draws it. |
| `profile.rs`, `lift.rs`, `photo_view.rs`, `photos.rs`, `settings.rs` | Profile (stage 7, below): the tab and its four lenses, the Log and pose sheets; one lift's page; a photo full screen and then and now; the photos' decoder (JPEG by `jpeg-decoder`, PNG, EXIF orientation, demo placeholders); Settings with its sheets and confirms. |
| `cardio.rs`, `cardio_log.rs`, `cardio_page.rs` | The Cardio tab (stage 5): Week and Progress, the log sheet (new, edit, delete), and one session's page. Below. |
| `academy.rs`, `sketch.rs`, `sketches.rs`, `figures.rs` | The Academy (stage 6): the tab as the old app's hub and the reader; the drawings' grammar, each lesson's drawing and thumbnail, the figures inside the lessons. Below. |
| `appearance.rs` | Appearance (Settings): the preview and Colours (the accent, Monochrome, AMOLED). Below, under Profile and Settings. |
| `history.rs`, `session.rs`, `open.rs` | History (paged from the store, the lenses, search; since 2026-12-05 this month as a strip of cells, one a day with a dot under today's: red lifted, a red frame a lifting day today or to come (as Train's week draws today's), a grey frame one missed, with "1 of 16 planned" counting every lifting day of the month from the first thing logged, `history::heat`; rows under This week, Last week and then each month, a workout with nothing to compare drawing no bars and no bare baseline) and a finished workout's page (figures, heart rate or the no-watch line, the lenses with Bars / Line, lifts opening in place, late effort, ALL-TIME TREND opening the lift's page), ports of the Kotlin pages, drawn with `open.rs` (Kotlin's Open-panel type rungs, tabs, delta bars, columns; the red tag is `kit::tag`, the one every page draws). Opened from Train's Recent rows and ALL HISTORY; pushed over the tabs. Shots: `--then history`, `row:N`, `session:ID`, `tap:NAME` (any control the frame names), `wait:0` to let a page load. |
| `app.rs` | State and one frame; frames are drawn on demand (`Next::OnInput` when nothing moves). |
| `wake.rs` | How a worker thread wakes the loop when its answer lands, so a sleeping app draws it at once. |
| `desktop.rs` | A phone-shaped window (winit) and `--shot` with no window. |
| `android.rs` | The Android front end (GameActivity through android-activity 0.6 and jni 0.21, as Relay Code, Leaf and Tally RS): the surface made, resized and dropped with the window, frames only on demand, touches to the finger, Back to `App::back` (Train leaves the app), the status bar's or cut-out's and the gesture bar's insets, the density cap; the backup picker's answer (`nativePicked`) and the shell handed to Java (`applyShell`), with the worker's answers taken in the background (`App::idle`). Relay Code's, trimmed. |
| `coach.rs` | The coach on screen (stage 3): a change's words (row title, figure, reading, outcome word), the words the notifications feed lists them with (`notify.rs`: the days left or the outcome, the hold reason on a week with none, the standing gear advice, the block's line and meter), and the Coach page with This week, Record and Readings. |
| `checkin.rs` | The check-in sheet: four sliders (drag, tap, arrow keys), Feeling unwell, the weight, the store's line, Later and Save. |
| `plan.rs` | The day page (Train's title): the plan's days as tabs from today, each lift a row with the coach's first set, and a sheet to change its sets, its place, its lift (every week) or take it out; `relay_gym::avex::edit` holds the rules. |
| `gear.rs` | The Gear page (design 52's heat): the pairs on a drawn rack (owned in red, the sizes sold between them empty, the advised one outlined red with NEXT), "Add a pair" typed in place, the stack as its top weight and a row of plates (tap to count them), then the coach's advice with Bought them (the red key) and Not now. Back returns to the page it was opened over (Profile, Train, the Coach page or Settings). |
| `flows*.rs` (workout, import, coach, cardio, history, academy, profile, appearance, health, sync) | Tests that drive the app with taps (the workout page names its controls in `Ui::marks`); the host in them records links, picker opens and shells, and opens nothing. `flows_import.rs` zips relay-gym's Room v40 fixture into a backup. |
| `sync_wire.rs`, `sync_net.rs` | The link to the owner's server, copied from Tally RS: the door's lines and the request to connect (`sync_wire`), the WebSocket and HTTPS behind the `Dial` and `Http` traits, pairing, the request and its claim, the key (`Creds`) (`sync_net`). Below. |
| `sync_store.rs` | The store's side of sync, on the worker: what a sync asks (`Ask`, `ReplaceServer`), the first-sync table, the exchange in batches and pages, the apply with `settle`. |
| `sync.rs` | Sync's state on the UI thread: connecting, the key's file, the triggers, the retry, sync's own thread, the Settings section's words. |
| `flows_sync.rs` | Sync against a fake server running relay-gym's real `sync_page` in-process. |
| `assets/fonts` | Noto Serif regular and italic, Noto Sans Italic (the aside: Geist has no italic), Geist 400/500/600/700, Geist Mono 400/500, with their OFL licences. |

The renderer and kit come from Relay Code (`apps/relay-code/native/crates/relay-code`), the newer of
the two candidate apps (Relay Code was started 2026-11-26 on Leaf's renderer, Leaf on 2026-11-22). It
carries the layer rule (`ui.rs`, "Layers"; `kit::above`) that no tap falls through an overlay, and is
the smaller of the two to trim. Names and structure are kept so later ports from it stay easy.

## Running

```fish
cd apps/avex/native
cargo test --locked
cargo clippy --locked --all-targets -- -D warnings
cargo run                       # the desktop window, 390 × 868
cargo run -- --shot train.png   # offscreen: --tab train|cardio|academy|profile, --scale N (default 2)
cargo run -- --shot t.png --demo --today 2026-11-30 --then start,lift,log,wait:36   # Upper A, mid-rest
cargo run -- --data DIR --import BACKUP.zip   # the Kotlin backup (its ZIP, or the ZIP unzipped) into DIR/avex.db, then the window
```

A shot takes `--insets TOP,BOTTOM` to draw the phone's status and gesture bars' room (40,24 is
the S21 Ultra's), so what scrolls under them shows. `tap:NAME` on a Settings row opens the category
that holds it first (`App::reveal`). Steps added with design 52: `feed` (the bell's feed),
`appearance`, `hide:ID` (a lift hidden, for Settings' Hidden lifts), `reveal:NAME` (the Settings
page and sheet that hold a row, not tapped); the calendar's `month-prev`,
`month-next` and `day:N`, and a cardio page's `edit` and `delete`, are `tap:` marks.

The store is `avex.db` in `--data` (default `~/.local/share/avex-rs`) on the desktop and in the
app's internal data folder on Android. A shot reads an empty store in memory unless `--demo` or
`--data` is given. The chosen weekdays are kept in the `schedule_weekly` setting, in the Kotlin
app's format (seven comma-joined day keys, Monday first), with `schedule_mode` = `weekday`.

Train reads `week`, `recent_sessions`, `last_vs_same_day` and `schedule`; "Last workout" compares
with the last workout of the same day.

## What relay-gym lacks (the workout screen gets by without)

- `fn add_warmup_item(&mut self, day_key: &str, label: &str, hint: &str, now: i64) -> Result<String>`:
  nothing writes `warmup_item`; the warm-up page shows an import's own items, else Avex RS's home
  warm-up (`plan::home_warmup`, below). Kotlin's rule (`plan::rule_warmup`) still fills
  `DayView::warmup` and is left as it was.
- `fn set_slot_plan(&mut self, slot_key: &str, sets: u32, reps: &str, now: i64) -> Result<()>`: the
  demo cannot give Upper A the owner's sets and reps.

## The workout screen (stage 2d)

What it now has, besides the above:

- **The chart sheet**: a tap on the card's strip opens the lift's chart (`lift_history`, eight
  sessions at most): PERSONAL BESTS, the line of logged volume with dots and the dashed two-session
  projection in the accent over three dashed grid lines, "solid = logged" / "┈ projected" (the ┈ is
  drawn: Geist Mono has no such glyph), RECENT SESSIONS as one group of five, and Kotlin's two empty
  lines. A tap outside closes it. Kotlin's draw-in sweep is left out.
- **The finish summary**: Finish (or "Finish anyway") finishes the workout and the worker answers with
  the summary, drawn over the screen: WORKOUT COMPLETE, the day, the figures (new PRs only with one,
  the volume counting up over 0.9 s unless the clock is pinned, time, sets, exercises with
  "· n skipped"), WHAT YOU WORKED (the body map and a row per lift with its PR tag), COACH (Kotlin's
  `SessionOpinion` line, from `relay_gym::opinion`, and the effort question for each lift with none,
  its answer an RPE on that lift's last working set), and Complete, which lands on Train. A swipe, a
  tap outside and Back do nothing. "New PRs" names the lifts. Left out: the PR confetti and the
  PR-milestone notification. The coach line's "lighter than before the break" case needs the coach (stage 3).
- **VIDEO** under the card and on folded rows: Kotlin's YouTube search (the machine words for a stack
  lift), handed to the host (`Host::open_link`): on Android an `ACTION_VIEW` intent from
  `AvexActivity.openLink` (no permission is needed to hand a link over; the app still holds none), on
  the desktop `xdg-open` only in the real window. A shot prints the link and opens nothing.
- **Finishing short**: "Done, finish workout" on the last lift asks "Finish the workout?" with what
  is logged ("5 of 6 lifts have sets, this one 1 of 2") before it ends anything, and stands 22 units
  clear of LOG SET. Lifts with no sets still ask through the dialog they had.
- **"PR at 9 reps"** under the weight in the next set's box (and the stack's, in plates): the fewest
  reps at that load that would be a record (Kotlin `repsNeededForPr`, `relay_gym::records::reps_for_pr`
  over the lift's per-rep bests, read with the workout's snapshot). None on a lift's first workout.
- **The warm-up page** says "Skip warm-up today" and "Skip this week" (Kotlin's "Not today" and
  "Not this week" read as skipping the workout). Since 2026-12-05, at the owner's word ("normal
  warmup exercise, I have a home gym"), it lists `relay_gym::avex::home_warmup` in place of
  Kotlin's drills: "March in place" (2 min easy), then for an upper day "Arm circles" (10 forward,
  10 back) and "Wall push-ups" (10 reps), for a lower day "Bodyweight squats" and "Leg swings" (10
  each leg), for a mixed day arm circles and squats; then the first loaded lift's ramp, "<lift>,
  light", about half its first target for 8 and three quarters for 4, only at loads he owns and
  worded "2 plates × 8" or "10 lb × 8" (`home_ramp`). Five or six rows: no scrolling. Uids start
  `home-`; an import's own items still win (`Avex::has_own_warmup`).
- **"rested 1:45" under every row** (Kotlin's `RestBetweenSets` line), the last row of a lift and
  of the day included once its rest has ended. The figure is the store's `rest_event` for that set
  (`LoggedSet::rested_seconds`, filled for the open workout): from the set's stamp to Done or the
  next set logged, on any lift. It used to be Kotlin's gap to the lift's next set less 45 s, so Done
  at 1:00 and the next set 2:11 later read "rested 2:26"; that rule is now only the fallback for a
  set with no logged rest (after a light set, or from a Kotlin import).
- **The next set's box** opens on the coach's target for that set, load and reps (`day::seed`).
  Once the owner logs a set of the lift whose load departs from that set's target, the box keeps
  his last load and the coach's reps; reps departing alone keep the coach's load; both, both his.
  Only today's sets are read, so the next workout opens on the coach again. (It used to keep
  today's last load and last time's reps.)
- **The phone in the hand**: an open workout keeps the screen on (`FLAG_KEEP_SCREEN_ON`, set and
  cleared with the workout's notification), and the phone buzzes on a logged set (the hold to
  repeat included), long on a record, once as the rest enters its last ten seconds and at its end
  (`haptic.rs`, Kotlin's Strong mapping through `performHapticFeedback`). In the background only the
  alarm and the watch buzz. No setting for either; Kotlin's Feedback strength is not ported.
- **"Different day"** was removed on 2026-12-04 at the owner's word (design 52): the row under
  Train's key, its sheet, `Cmd::TodayDay` and the `today_day` setting's read. A store that still
  holds that setting ignores it.
- **"Back to <lift>"** on the swap sheet of a slot swapped for every week (`restore_slot`, migration
  4), and Kotlin's "Hide <lift>?" prompt after an every-week swap (Hide dislikes it, "Never ask" sets
  `swap_dislike_prompt` to 0, "Not this workout" mutes it until the screen is left). Its "Never ask"
  message says "Turned off." (Settings has no row for it; RS_SPEC 9 leaves likes out of it).
- **The export**: after a finish, or an effort answered or a set changed in a finished workout, the
  worker writes `avex_export.json` beside `avex.db` (`Avex::export_json`, to `.part` then renamed),
  for Relay's Avex pages.
- **The keyboard over a field**: when a field takes the keyboard, or the keyboard's height grows
  under it, the page scrolls so the field and its key (LOG SET under the weight and reps) sit 12
  units above the keyboard (`app::reveal`).

Still to come:

- The workout clock in the strip moves only when a frame is drawn (the rest ticks it each second);
  Kotlin ticks it every second.

## The coach's screens (stage 3)

When the app opens (`App::new`) and each time it comes back to the front (`App::front`: Android's
`Resume` after the first), the worker runs `store::front`: the device's zone into `time_zone` when it
differs, `watch_outcomes`, `run_weekly_pass` (once per ISO week by itself), `restore_deload`, each at
the time the command carries; nothing runs without a program. Then everything is read, the coach's
reads with it (`store::coach_data`: `today`, `coach_week`, the record's first 12 weeks,
`block_state`, `fatigue_reading`, `standing_gear_advice`, today's check-in and weigh-in, the gear),
and Train redraws when the answer lands. The UI thread never waits on it. `Source::Demo` (stage 2's
fixture, which the workout's tests were written against) does not run the coach; `--demo coach`,
`--demo gear` (a standing gear advice), `--demo deload` (today in the block's deload week) and
`--demo new` (one week: the pass holds and says why) are `seed::coach_demo`, whose weekly passes are
the store's own `run_weekly_pass` at 07:00 each Monday.

- **The day page** (`plan.rs`, 2026-12-05; the owner: "clicking on workout name ex: Upper B opens
  the workout of this day with access to the next days workout with ways to edit the exercises").
  Train's title is a key (`train-title`; no chevron since 2026-12-05, the owner: "its my personal
  app remove that") onto the plan day it names
  (`Train::plan_day`: the key's day, the open workout's, or on a cardio day the next lifting day).
  The page: the day's name, when it comes and its plan line, the plan's days as tabs in the order
  they come from today (`store::plan_data`: the week's schedule over the next 14 days, each day
  once; a day trained today comes round next week; with no week set, the plan's order from the
  one after the last trained), and each lift as a row: its name, muscle and the coach's first set
  as it stands today (`day_with_targets_at`), with sets × reps at the right. A row opens the
  lift's sheet:
  - **Sets**, 1 to 5 (`Avex::set_slot_sets`). The slot is then the owner's (`source = 'user'`,
    `locked = 1`, as an every-week swap leaves it), the row says "You set it", and the weekly pass
    leaves it alone until "Give it back to the coach" (`release_slot`).
  - **Order**, one place up or down (`move_slot`); the order locks nothing.
  - **Swap for another lift**, every week, from the store's swap candidates (at most nine listed,
    best first); "Back to <lift>" returns the plan's own (`restore_slot`).
  - **Take out of <day>** (`remove_slot`, a stamped soft delete; a day keeps one lift), said by the
    snackbar with Undo, and listed under the day as "Taken out" with "Put back" for as long as
    this plan lasts (a rebuilt plan does not carry it).
  A week of five or six days is wider than the page: the tab row slides so the day shown and the
  one after it stay in view.
  A day whose workout is open is read only here (the store refuses too: its cards read the plan
  as they go). Adding a lift that the plan never had is not built: the workout's own "add
  exercise" still adds one for the day. Under the lifts, Settings' Leave out row and sheet (below,
  under Settings): the place the owner looked for it. The page's reads are asked when it opens and again after
  every answer (`Cmd::Plan`, `Reply::Plan`), never built into the state every set would rebuild.
- **The app icon is the kettlebell** (2026-12-05; the owner asked for "a real icon, new direction",
  saw sixteen ideas on Relay design 53 and picked 04): a red bell on a flat base, an ink handle,
  the serif A cast in it, on the app's ground. `tools/app-icon.py` holds the one drawing and writes
  the adaptive foreground, the themed layer (`ic_launcher_rs_monochrome`, the A cut out), the
  status-bar silhouette (`ic_stat_avex`); change the drawing there, not the files. The H bell it
  replaces was a placeholder. The watch app's icon is the Kotlin project's and is not changed.
  It is the only icon: the Kotlin app's 23 skins and their picker went the same day (the owner:
  "remove app icons except the kettlebell"). The launcher still opens `.icon.Rs`, the one alias
  kept so a home-screen shortcut survives, and `LauncherIcons.restore` enables it again on a phone
  where an earlier build's pick had switched it off (at start, and after an update or a boot).
- **Train's readings are picked** (2026-12-05, the owner: "last workout + bodyweight can be changed
  for other metrics"). Each of the two is a key (a small chevron beside its label): a tap opens
  "Show here", a sheet of the eight it can show (`today::Shown`: Last workout, This week, Body
  weight, Cardio, Sleep, Resting heart rate, HRV, Steps), the current one ticked, the other side's
  marked "Beside it"; picking that one swaps the two, so they never show the same thing. The choice
  is the `train_readings` setting ("last,weight"), this phone's own (`DEVICE_SETTINGS`), written by
  `Cmd::Shown`. This week and Cardio draw the last seven weeks as bars; the Health Connect four
  have a figure and how it moved from the week before, no line. Each says its own zero.
- Train: today's answer is `Avex::today`'s (headline, reason, its second line, the deload's line),
  the red key, the week, the two readings (Last workout with its PR tag and volume bars), Recent,
  and the bell at the top right with its count (design 52; `train.rs`).
- The bell's feed (`notify.rs`) holds what Train's coach section held, as one list since
  2026-12-05 (the owner: "I don't like the fact that notifications are separated in sections"; no
  headings, `notify::feed` orders it): the check-in, the coach's changes and gear advice, the
  cardio planned, then the block and the way into the Coach page. A change no workout has trained yet offers Undo; once
  trained it shows the days left of its 14; settled or undone, its outcome (Held, On watch, Put
  back, Not followed). Undo answers with a snackbar ("Undone: …", with "Put back" when the store can
  redo it); a refusal says so in the snackbar. The bell counts the check-in while it is due and
  what the coach did since the feed was last opened.
- The check-in is the feed's first row until today's check-in is saved or put off with Later (for
  that day, in memory). Its last line is asked of the worker (`checkin_preview`) as the answers move.
- Shots: `--then feed`, `coach`, `record`, `readings`, `gear`, `checkin`, `slider:I=V`, `tap:NAME`.

## Cardio (stage 5)

The second tab, as Relay design 48 draws it (`cardio--cardio`, `cardio--cardio-progress`,
`cardio--cardio-log`), on `store::cardio_data` (the store's `cardio_week`, `cardio_progress` per
type, the latest sessions), read with the coach's data after every command.

- **Week** (design 52, "Cardio · mix"): this week's minutes against the goal (150 unless set), the
  distance in miles against last week's to the same weekday, the days and the week streak, the red
  day bars, the meter and "N min to go"; then Sessions: the week's, topped up from the latest to
  three, newest first (the day over its date in serif, the type with a red BEST tag when it holds
  its type's fastest or longest, "30 min · 2.9 mi", the pace or speed in serif at the right), "View
  all →" opening History on its Cardio lens; before a first session, three ways in (Walk 20, Run
  25, Cycle 30) that open the sheet set to them. Then the one red key, "Log cardio" in dark ink,
  against today's planned session when there is one. What the coach planned is not on the page:
  `cardio::planned_feed` words it (the day, "30 min easy", the zone, Steady / Hard / Done / Missed,
  the finishers in one line) for the notifications feed. The old app's "1 from watch" chip is not
  drawn: Health Connect sessions land in the store at once, so none ever wait.
- **Progress**: a type (the list under its name), its newest pace a mile (a ride's speed), against
  the earliest month in the window ("0:27 faster than October"), the red line over 12 weeks with a
  dot on each session, the newest ringed and the fastest tagged BEST, the bests (pace, longest,
  best week; a red NEW tag this month), the aerobic base, the minutes a week (every type) as
  columns against the dashed goal: red where the week reached it, this week a darker red while it
  runs short, the figure over each and its Monday under it. With nothing yet each section keeps
  its shape: the line's empty box, the bests at zero, dimmed.
- **A session's page** (`cardio_page.rs`, Kotlin `CardioSessionDetailSheet` 286-392): every tap on a
  logged session (Cardio's list, Train's Recent, the feed, History, Profile's calendar) opens it
  first. The date and time, the type as the title with BEST when it is the type's longest or
  fastest; Time, Distance and Pace (a ride's Speed), each against the type's other sessions
  ("Longest yet", "Best in 6 wk", "↑ 5 vs usual", "Your usual"; Kotlin `CardioReadings`); effort,
  zone and the rest of its tags; the note; Edit (outlined: the sheet below, over the page) and
  Delete (gone at once, the page closes, Undo on the snackbar). A rest day shows its reason. Left
  out: Kotlin's standing strips, the watch's heart rate and route, the day's steps.
- **The sheet**: the day (a tap steps back a day, a week at most) and the time (back half an hour),
  the type (the last three logged, then More with all twelve), the duration (20, 30, 45, 60, or the
  figure typed), the distance in miles, the effort; behind one row the zone, the type's own field
  (incline %, laps, elevation in feet, intervals), the conditions and a note; a rest day takes its
  reason. One commit in the accent; an edited session has Delete under it, gone at once with Undo
  on the snackbar.
- **Train**: a free day the coach planned cardio on answers with it ("37 min easy", Log cardio); an
  upper day says "Then 15 min easy cardio."; a rest day offers "Log cardio" under Train anyway; the
  week's marks show cardio done (the pulse in the accent) and planned (quiet); Recent lists cardio
  beside workouts. History's cardio rows open their page, and read in miles.
- Demo: `--demo coach` (and its variants) does cardio across its weeks and has this week planned;
  `--demo cardio-zero` is the same with none. Steps: `tab:NAME`, `cardio-log`, `cardio-open:N` (the
  session's page), and `tap:` on the named controls (desktop.rs lists them).

Not on a phone yet: the sheet's fields with the soft keyboard up (the sheet does not scroll; with
its details open it is about 820 units tall).

## Academy (stage 6)

The third tab, the old app's hub as design 52 has it (`academy.rs`): the masthead with lessons,
minutes and how many are new; one large drawing turning through up to four featured lessons every
ten seconds (what the coach points to, then unopened in page order), held still while the page
scrolls or a finger is down, running from the title's left edge to the column's right one
(`sketch::draw_wide`, its labels measured), with its title on one line, its answer on two, "FOR
YOU" and "N OF 4 · M MIN" (no Read key since 2026-12-05: the block is the tap); then each track
under its name, its lessons as rows with a drawn thumbnail (Kotlin's `AcademyThumbs`,
`sketches::thumb`, three new for the gear lessons), a one-line title (five titles were shortened
in `relay_gym::academy` to fit), a two-line answer, a red NEW tag and the minutes. The tab carries a count of lessons new for you. The reader is stage 6's: the
lesson's drawing, its blocks and figures, "Your numbers", its sources, the next lesson; opened
when it shows, finished when its end is on screen. Left out: Kotlin's draw-in animation, the
course meter and track bars (gone with the old layout), a page per track.

Demo: `--demo academy`, `--demo academy-zero`. Steps: `academy`, `lesson:ID`, `tap:featured`,
`tap:lesson:ID`, `figure-slider:N`. Tests: `flows_academy.rs`.

## Profile and Settings (stage 7)

The fourth tab (RS_SPEC 6; design 48's `profile--*`), read in one batch by the worker
(`Cmd::Profile` → `store::profile_data`: `Avex::profile_rows`, eleven statements, the settings,
where the store is and when the export was written), asked when Profile, Settings or a photo shows
and something changed since. Every figure is `relay_gym::stats` over those rows, so a lens or a
window reads nothing again.

- **Trimmed 2026-12-05** (the owner: "it looks way too bloated in profile also I can't change my
  names ... overviews the things are just too big and the chart doesn't align with the info
  below"): with no cover there is no band, the name starts under the top keys and an image key
  beside the wrench picks a cover; the name is 34 and is its own key, opening Settings' name sheet
  over Profile (`Act::Name`, `App::name_sheet`); lead figures are 32 to 36 and the counts 25
  (`LEAD`, `STAT`); every chart runs the column's width (`CX`, `CW`), its first label starting at
  the left edge and its last ending at the right one; Photos' tiles are shorter. This is a trim,
  not the redesign: the owner said "we'll redo designs for this", so the lenses' layout waits for
  that round on the design canvas. Consistency's count ("1 of 2 planned days") still reads the
  days come so far, unlike History's month strip; it was not named and was left.
- **Header** (Relay design 52, "pf"): the cover band (200 units) behind the name, fading into the
  page: `<data>/avatar.jpg`, the Kotlin app's cover, which the import already copies in. A tap
  above the name (or, with no cover, the image key) opens the photo picker with no
  pose sheet (`Act::Cover`, `App::cover_pick`). The answer is checked, written over `avatar.jpg`
  through a `.part` file and decoded on its own thread (`photos::Loader::set_cover`); a file that is
  not a JPEG or PNG keeps the old cover and says so. Then the name (`user_name`, "You" without one),
  "Training since <month>", the wrench (Gear, the stage 3 page) and the cog (Settings) over the band.
- **Overview**: all time with the last 30 days and the red area of all time lifted by the end of
  each month (`profile::lifted_by_month`, the last 12 months, flat at zero); workouts, sets, records
  with this week's and a red PR tag when one was set in the last 30 days, the streak in weeks with
  the best; the month against the plan, cardio days lit as lifting days are (Kotlin's
  `buildActivityByDay`), stepped with ‹ › back to the month of the first thing logged and forward
  to this month (last month on a month's first days until stepped); a lit day opens its workout or
  its cardio session's page.
- **Red data** (design 52): lines carry a faint red area, bars that are not the lit one are a quieter
  red (`profile::red_quiet`), and a record shows a red mono tag (`profile::tag`): PR on a lift
  whose last workout beat every one before it in the window's last four weeks (Strength's lead and
  its row, the lift page's best set), BEST on Volume's last full week when it is the window's
  heaviest. Tests and shots find them as `tag:records`, `tag:lift:ID`, `tag:lead:pr`,
  `tag:lead:best`, `tag:best-set`.
- **Progress**: Strength (one lift's line over 4W, 12W, 6M or All: the estimated max, or for a
  dumbbell lift at the heaviest pair the reps at it, or a bodyweight lift's reps; every lift with
  its change, each opening its page), Volume (each week, the last full week with the one before,
  deloads named; sets per muscle this week against `stats::MUSCLE_GROUPS`' ranges), Effort (the
  average RPE and its weeks, reps left by set, the sets with none).
- **One lift** (`lift.rs`, `Cmd::Lift`): best set, estimated max, the coach's next (the program's
  slot through `day_with_targets_at`), the last eight workouts as bars (a bodyweight lift's reps),
  at the heaviest pair how far from the gear advice's 20 with the lesson, the last three workouts
  with reps left; its records (heaviest set, most reps, best estimated max) on the day each was
  first reached, NEW on one from the last 30 days; what the coach changed on it and how each call
  ended. History's and
  a workout page's ALL-TIME TREND open it now (the chart sheet is left on the workout screen).
- **Body**: the weight's seven-day average with its trend and Log (weight, body fat, waist, one
  sheet), composition and size over 30 days, the last four weigh-ins with delete and Undo. Train's
  body-weight reading is the same average (`today::body_weight`).
- **Photos**: then and now and Compare (a slider), Take photo and Import (a pose sheet first), the
  gallery by month (All shows every one), a photo full screen with Delete and Undo. Files are copied
  into `<data>/progress_photos/` (`photos::bring_in`, refusing what is not JPEG or PNG), decoded on
  their own threads, shrunk to 900 px. Photos never leave the phone: nothing sends or shares them.
- **Gear** (`gear.rs`, the wrench on Profile, or Settings): the rack, the stack and the advice.
  A pair can be removed since 2026-12-05 (the owner's request): a tap on an owned pair picks it
  (underlined), its row with Remove shows under the rack, and Remove takes every pair of that
  weight off (`Avex::remove_dumbbells`, a stamped soft delete so it syncs), said by the snackbar
  with Undo (`Undo::Pair`, which adds it back). Nothing asks first: Undo is the way back.
  The Hidden list left it for Settings on 2026-12-05 (the owner: "hidden exercise shouldn't be in a
  gear but in settings").
- **Settings** (`settings.rs`, the cog): an index of categories, each a row with its summary:
  Training (name; week, moved with the program kept when the count is the same, else rebuilt;
  session length; goal and experience, both rebuild behind a confirm naming the days replaced;
  Leave out; Hidden lifts, the lifts "Hide" on the swap prompt took out of swaps, in a sheet with
  Show again on each, `Avex::hidden_lifts`, the row reading "None" and opening nothing when there
  are none; Holidays), In a workout (effort, rest, rest alert, warm-up), Cardio (weekly goal, age and max
  heart rate), Gear (the page above), Appearance (below), Phone (the reminder, Health Connect,
  notifications and alarms, with a key to the system page when off; "Not on this computer" on the
  desktop), Your server (sync, below), Your data. Each category page ends with its reset, Undo on
  the snackbar; Training's rebuilds the program, so it asks first. Counts read singular at one
  ("1 workout"). Since 2026-12-05 a category's rows are the index's own shape (the owner: "the sub
  pages of settings look extremely dull no icons nothing"): a drawn icon each (`row_icon`), the
  name over its mono value, then a chevron when it opens a sheet, the app's one switch
  (`kit::switch`) when the tap turns it (Rest alert, Warm-up), nothing when it is only read. The
  switch is ink when on, not the accent: a setting that is on asks for nothing.
- **Sheets**: every sheet (`workout::sheet_frame`) has a grab bar at its top; a drag that starts on
  the bar or the title's line pulls the sheet down with the finger. Let go, it closes only when it
  was flicked down (over 320 units a second) or is four fifths off the screen; pulled down and
  held still to look behind it, it springs back (the owner, 2026-12-05: "I drag it down to see
  behind it and release it without sliding down ... and it still goes down"). Closed, it slides
  out from where the finger left it, nothing saved (`sheet_out`).
- **What closes leaves with motion** (`Canvas::region`, `Canvas::exits`, 2026-12-05; the owner:
  "everything that close and open ... smooth animations"). A sheet, a dialog and a snackbar are
  drawn inside a named region; the frame a region is no longer drawn, the canvas replays its last
  picture moving out (a sheet down, 200 ms; a dialog or snackbar fading, 150 ms) with its scrim
  fading, over whatever the page draws now. The page's state is already closed, so nothing waits
  on the motion and a tap during it lands on the page. Before this a sheet let go was drawn once
  more at rest and then vanished: the flash the owner saw. What opens in place (`kit::reveal` and
  `reveal_end`: Appearance's More and custom colour, Up next, a session's lift, the cardio
  kinds, Profile's lifts) is clipped to a height that eases, pushing what is under it.
- **Leave out** (Training, and the foot of the day page since 2026-12-05; the owner: "can't seem
  to be able to say no legs or arms for this X days or forever besides the intro"): the legs, the
  arms (biceps and triceps) or the core out of the plan, each "In the plan", "N days" or "For
  good", with one stepper for how many days that is (1 to 28, today the first; a week to start
  from) and the day they are back under it. `Avex::set_skip_for`, relay-gym's `avex/skip.rs`; the sheet's body and rules are one
  (`settings::leave_out_body`, `leave_out_cmds`) for both places. The week is made whole round what
  is out (the owner, 2026-12-06: "Just making sure the training are adapted to something being
  removed"), the same week for days as for good: every training day stays a training day, no
  day is left under five lifts (an upper day without the arms takes one more back lift; only a
  pull day with the arms and the core both out stays at four), and
  without the legs the week is push and pull days that keep the lower back and the core. The
  lower back is the last lift of two pull days that are not back to back, the dumbbell Romanian
  deadlift on one and the Superman on the other, two sets each; the day page reads "Lower back"
  under them and swaps them for each other or the good morning, never a leg curl. The core is
  the last lift of the two push days, and both take the place of a day's second arm lift, so a
  day stays at six. Days save that week as another plan, Train says so under the week with the
  day it ends ("Legs are left out until Wed Dec 9."), and the plan it replaced comes back that
  day. Every part out for days shares the one end, the last set; saving other days moves it. For
  good changes the plan itself on its weekdays. Profile's sets per muscle drops the range of a
  part out for good. A plan left without the legs before 2026-12-06 (no lower back, no core) is
  made whole by saving the sheet once: Save sends a part out for good again, which does nothing
  to a plan already whole. Refused in a deload week and while a workout is open.
- **Holidays** (Training): the row reads "Dec 24 to Jan 2 · 1 more", "On holiday to Jan 2" or "None
  set"; its sheet lists the ones not over, each with Remove, and sets a new one by its first day and
  length with − and + (both days included, 90 at most; `Avex::add_holiday`, `remove_holiday`). The
  reminder, readiness and the weekly pass already read them.
- **Your data**: three rows since 2026-12-05 (the owner: "your data is so bloated have one button
  for export and import and have it show the options same for delete"): Export and Delete each
  open a sheet with their options, Import goes to its one source's confirm. The store's path under
  them. What they hold: five exports through Android's Save to sheet (the full SQLite
  backup, workouts, cardio and body as CSV dated on the phone's clock, the Relay JSON), an export
  that would be its header only reads "None yet" and is not offered; "Old Avex backup" (Import from
  Avex behind "Replace everything"); a delete per kind (workouts, cardio, body, photos, the coach's
  history, lessons read), each behind a confirm naming it, with its count and a store copy kept
  first, the snackbar coming with the store's answer; and Erase everything, which disconnects sync
  first so the server's copy is never touched, drops a snackbar still up, and lands on the first
  run with a copy kept. On the desktop an export says "Saved to exports/<name>". Left out per
  RS_SPEC 9: sore spots, a haptics setting.
- **Appearance** (`appearance.rs`, Relay design 52 "ap", opened from Settings by
  `App::open_appearance`): a live preview of today's card, drawn on the page with no tile round
  it, then one section, Colours: the accent (the Kotlin app's twelve presets, five showing and
  "More · 7" sliding the rest open, or a custom colour from a hue strip or a hex field; no
  wheel), Monochrome, and AMOLED. Pearl is the ground and AMOLED a switch over it (the owner,
  2026-12-05: "since there's just two make pearl the default and have a switch enable amoled ...
  put it in accent"); the launcher icons and "Match accent to icon" went the same day. The
  theme's tokens are functions of one `theme::Palette`, set at start and on each change; words in
  the accent take its 4.5:1 tint on the surface, and the ink on a filled accent is dark (red,
  ember) or white (copper, gold, rust) by contrast. Kept under the Kotlin keys
  (`accent_color_hex`, `accent_enabled`, `amoled_mode`), none synced; written back after an
  import, which clears settings. A store's `app_icon` and `accent_from_icon` are no longer read
  or written. Step: `appearance`; tests: `flows_appearance.rs`. The page is Settings' own style
  (the owner, 2026-12-05: "appearance has a different style from the rest? rounded box pick one
  style for all the app ... feels too big compared to the name"): no cards round the swatches or
  the switches, the custom colour and the two switches are rows in Settings' shape (icon, name
  over a mono line, chevron or `kit::switch`). Do not put a 12-radius surface card round passive
  content again.
- **Android**: `AvexActivity.takePhoto` (`ActivityResultContracts.TakePicture` into
  `files/progress_photos/cam-*.jpg` through a FileProvider limited to that folder; no CAMERA
  permission, since the app declares none), `pickPhoto` (`PickVisualMedia`, images only; no storage
  permission), `phoneState`, `openSystem`; answers through `nativePhoto`. No permission was added.
- **Overview's calendar** steps with `tap:month-prev` and `tap:month-next`; `tap:day:N` opens a day.
- Demo: `--demo profile` (16 weeks, 90 days of weigh-ins, metrics, 18 generated placeholder photos,
  the name), `--demo profile-zero` (a program and nothing else). Steps: `tap:lens:progress`,
  `tap:prog:volume`, `tap:window:4w`, `tap:lift:ID`, `tap:log`, `tap:settings`, `tap:set:NAME`,
  `nth:PREFIX:N`, `hide:ID`. Tests: `flows_profile.rs`.

## The rest with the phone locked (stage 2f)

The rest is timed on the boot clock (`clock::boot_ms`, CLOCK_BOOTTIME), the same number as
Android's `SystemClock.elapsedRealtime()`: it keeps counting in deep sleep, so a rest across a
locked phone ends on time, and the alarm is set on it (`ELAPSED_REALTIME_WAKEUP`) without a
conversion. `Instant` (CLOCK_MONOTONIC), which stops in deep sleep, is only the frame clock. The
draft keeps the rest's end on both clocks (relay-gym migration 5): reopened on the same boot it
reads the boot end; after a reboot (the boot clock starts again) or a wall clock set, the time left
is read from the wall clock and never exceeds the rest's total (`RestTimer::reclock`). On the
desktop the boot clock is Linux's CLOCK_BOOTTIME; tests pin both clocks (`Clock::shift`).

Every change (a frame, or an answer from the worker with the app in the background) runs
`shell::decide` over the open workout, the lift shown and the rest as the page runs it, and hands
the result to the shell when it differs from the last one:

| State | Ongoing notification | Alarm |
|---|---|---|
| No workout (never opened, finished, thrown away) | none: the service stops | cancelled |
| Workout, no rest | "Upper A", "Goblet Squat · set 3 of 4" (or "In progress"), counting up from the start | cancelled |
| Resting | "Rest · Upper A", "2:00 rest · next Goblet Squat · set 3 of 4", counting down to the end | at the end: "Rest done" / "Next set · Upper A" with the buzz, then the notification as between rests |
| Resting, alert off (`rest_timer_alert_enabled` = false, imported from Kotlin) | the same | at the end, no notification and no buzz; only the countdown ends |
| Paused | "Rest paused · Upper A", "1:30 left", no clock | cancelled |
| The rest just reached zero | as between rests | left alone (it has fired or is about to) |

±30 s, a preset and resume move the alarm; a set logged while resting replaces the rest and its
alarm; End rest cancels it. Reopened after the app was killed, the same rest decides the same
shell, so nothing is re-armed twice.

## Android

`android/` is the Gradle project, on its own (`settings.gradle.kts`, wrapper, one `:app` module): run
Gradle only from there, never from `../forge-android`, the Kotlin app's. Application id
`com.quietsoftware.avex.rs`, label "Avex RS", min SDK 26, target 36, compile 37 (Relay Code's),
debug-key signed in both build types. The fonts are `include_bytes!` in the library, so there are
no Android assets. Every Java string a person sees is in `res/values/strings.xml`; the
notification texts come from Rust (`shell.rs`).

| Java | Lines | What |
|---|---|---|
| `AvexActivity` | 416 | GameActivity: edge to edge, Back to Rust, `openLink`, `pickBackup` (the system's document picker, the file copied into `cache/import/picked.zip` off the UI thread, its path handed to Rust), `applyShell` (through `Shell`), the notification permission asked once, the one-time note when alarms cannot be exact, and `WatchLink.start`. Stage 7: `takePhoto`, `pickPhoto` (answered by `nativePhoto`), `phoneState`, `openSystem`. Stage 9: `healthState`, `askHealth` (the permission sheet, answered by `nativeHealthChanged`), `openHealth`, `readHealth` (answered by `nativeHealth`), `setReminders`. Design 52: `saveFile` (Android's Save to sheet for an export, answered by `nativeSaved`), `haptic`, the screen kept on in `applyShell`. |
| `LauncherIcons` | 29 | `restore`: enables the one launcher alias (`.icon.Rs`) again where an earlier build's icon pick switched it off. |
| `Shell` | 53 | Carries out shell.rs's decision: starts or stops `WorkoutService`, arms or cancels `RestAlarm`; ignores a call equal to the last (process-wide). From the activity, or from `WatchLink` when the watch changed a workout with no screen. |
| `WatchLink` | 92 | The watch's door: loads `libavex.so` and starts the process's worker (`nativeStart`), hands in the wrist's messages (`nativeMessage`, waited for) and whether a watch with the wear app is paired and in reach (`nativeNodes`, from the `avex_wear_app` capability); Rust calls its `put`, `delete` (Data Layer items) and `shell` back. |
| `WatchListener` | 23 | `WearableListenerService` for `/cmd`, `/haptic`, `/hr` messages: the system starts it, and the process, with the app closed. Bytes to `WatchLink`. |
| `WorkoutService` | 41 | The foreground service (`specialUse`) while a workout is open: shows the notification it is started with. `START_NOT_STICKY`, as Kotlin's. |
| `RestAlarm` | 68 | The alarm at the rest's end (`setExactAndAllowWhileIdle`, `ELAPSED_REALTIME_WAKEUP`; `setAndAllowWhileIdle` when exact alarms are not allowed) and its receiver, which shows "Rest done" with the buzz and puts the ongoing notification on the workout's clock. No native code runs in it, so it works with the app killed. |
| `HealthReader` | 224 | Stage 9: Health Connect through the platform API (Android 14+): which kinds are granted, and the request Rust sent carried out on one background thread, kind by kind, every page; each record a line back, `done` or `fail` per kind. Reads only. |
| `HealthRationale` | 27 | Stage 9: the page Health Connect opens for "why does this app want my data", in plain words. |
| `Reminders` | 112 | Stage 9: keeps the week's reminders Rust hands it, arms an inexact alarm at the next, posts it on "Training reminders" and arms the one after; re-arms after a reboot or an update. |
| `Notices` | 117 | The two channels (Kotlin's names: "Workout session", low; "Rest timer", high, with the channel's sound), the two notifications, and Kotlin's 0-300-100-300 buzz. |

Permissions, each for one thing (`aapt2 dump badging` lists them):

- `POST_NOTIFICATIONS`: the ongoing notification and "Rest done". Asked the first time a workout
  starts (Android 13 and later), after a dialog in plain words; a refusal holds nothing up.
- `FOREGROUND_SERVICE`, `FOREGROUND_SERVICE_SPECIAL_USE`: `WorkoutService`, type `specialUse` with
  its subtype property, as Kotlin's (the `health` type needs a body-sensor permission).
- `VIBRATE`: the buzz at zero.
- `SCHEDULE_EXACT_ALARM`: the alarm on time in Doze. Android 14 and later leave it off until the
  person allows "Alarms and reminders"; until then the alarm is inexact (it can come minutes late)
  and the app says so once, with a key to that setting.
- `INTERNET` since stage 8 (sync, below): the only use of the network. (`DYNAMIC_RECEIVER_NOT_EXPORTED_PERMISSION` is AndroidX's own, added by its
  manifest.) The watch needs no permission: `WatchListener` is guarded by Play services'
  `BIND_WEARABLE_LISTENER`, as the Kotlin app's `WearSyncService`, and
  `play-services-wearable:20.0.1` (the Kotlin app's version) adds none.

Ported from Kotlin: the service and its type, the channels and their words, "Rest done" /
"Next set · <day>", the buzz, the rest's titles ("Rest · ", "Rest paused · ", "<m:ss> left"), the
countdown and count-up chronometers, `rest_timer_alert_enabled`, the watch handoff (stage 4,
below). Left out: quiet hours (Kotlin buzzes without the notification then; the decision would
need the quiet-hours settings, which nothing in Avex RS reads yet), the notifications feed row that
reopens the system's notification settings. Kotlin's notification has no actions (+30s, End rest),
so none were added. Kotlin re-arms nothing after a reboot (it has no boot receiver), so neither does
this: after a reboot the rest comes back, from the wall clock, when the app is opened.

```fish
cd apps/avex/native
tools/build-lib.sh              # arm64-v8a; `tools/build-lib.sh arm64-v8a x86_64` for an emulator too
cd android && ./gradlew :app:assembleDebug
# → android/app/build/outputs/apk/debug/app-debug.apk
```

`build-lib.sh` (Relay Code's) builds with the official toolchain in `~/.local/share/rust-android`
(`$AVEX_RUST`) and the newest NDK under `~/Android/Sdk` (`$ANDROID_HOME`), 16 KB page alignment,
into `target/` here, then copies `libavex.so` to `android/app/src/main/jniLibs/<abi>/`. Gradle
refuses to build without it.

## The import on the phone

First run asks the drawing's question (`profile--setup.png`): "Bring it all in" (chosen at first)
or "Start empty". Continue with the first opens the system's file picker; the ZIP picked is copied
into the app's cache and handed to Rust, whose worker unzips it beside the copy, refuses a
password-protected backup and a database of another version in the store's own words, runs
`import_kotlin` (the page draws "Unpacking the backup", "Reading your history into Avex RS",
"Copying N photos"), copies the photos into `files/progress_photos/` and the avatar to
`files/avatar.jpg` after the commit, writes the export for Relay, deletes the unpacked folder and the
copy, and shows the report: workouts, sets, records, the month of the first workout and the volume,
what came with it, what was left out, and whether the totals match what Kotlin stored. A refusal
leaves the store as it was and says why under the question. Dumbbell loads are read as one dumbbell
(`DumbbellLoad::PerDumbbell`, `ImportOptions`' default); the switch to `Pair` is that field, in
`store.rs`'s `import` (and the desktop's in `desktop.rs`), with no control on the page.

An import replaces everything. The first run offers it; later, Settings → "Old Avex backup"
offers it again behind a confirm that says it replaces everything (stage 7). On the desktop `--import` takes the ZIP or its unzipped folder (the
ZIP is left where it is).

## Not tried on a phone

Nor have design 52's phone pieces: the haptics, the screen kept on, Save to for the exports, the
launcher alias put back after an update. None of stage 2f has run on a device: the service, the notifications, the alarm in Doze, the
permission dialogs, the picker and the copy, the import of the real backup. The Rust decisions and
the import are tested off the phone; the Java compiles and passes lint. The owner's checklist on
the S21 Ultra:

1. Install, open, Continue with "Bring it all in", pick the Kotlin backup ZIP: the steps show, then
   the summary; Continue lands on Train with the program. Photos are in place (Profile, later).
2. Start a workout: the plain-words dialog, then Android's notification prompt; allow it. The
   "Upper A" notification counts up.
3. Log a set: the notification turns to "Rest · …" counting down. Lock the phone and put it down:
   at zero it buzzes twice and "Rest done" shows on the lock screen, on time. (If it came late,
   Settings → Apps → Avex RS → Alarms and reminders; the app said so once.)
4. Log a set, swipe the app away mid-rest: the buzz still comes at zero. Reopen: the workout is
   there; the rest reads the same seconds left as it would have.
5. Log a set, restart the phone mid-rest, reopen the app: the rest reads the time left by the
   clock (or is over), never longer than it was.
6. ±30 s, a preset, pause and resume on the rest: the countdown in the notification follows.
   Finish or discard the workout: the notification goes.

A shot is 390 × 868 units at `--scale` pixels per unit (780 × 1736 by default), drawn on a headless
GPU device that is flushed after every frame. Hold it beside `../docs/rs-design-ref/train--train-a.png`.

## The watch (stage 4)

The Galaxy Watch 6 Classic keeps the Kotlin wear app (`../forge-android/wear`), unchanged, rebuilt
under Avex RS's package (`com.quietsoftware.avex.rs`, debug-key signed): the Data Layer joins only
apps with the same package and key. Avex RS is the phone end the Kotlin `WearSyncService`,
`WearStatePublisher` and `WearCommandHandler` were, in Rust.

**What the wrist does through Avex RS**

- Shows the open workout: the lift the phone's screen has open while it has sets to go (the wrist
  follows the screen), else Kotlin's rule (the last lift logged while short, else the next with sets
  to go, past skipped and finished ones); "set 2 of 3", the ticks, and the coach's target for that
  set in owned weights: pounds on a dumbbell lift, a plate count on the stack, no weight on a
  bodyweight lift. The ± and the bezel step from one owned pair to the next (10 lb with 10s and 20s)
  and by one plate. The rest's countdown (`/timer/state`), the config (pounds, Avex RS's red,
  heart-rate acks understood), and the glance: Train's answer ("Upper A", "Rest today", "Done for
  today") and its reason, the day it names, the week's count of the scheduled days and its volume,
  the readiness adjustment.
- Log set: written by the phone's own Log path (the rest that ran is logged, the set, the next rest
  starts), on the lift the wrist showed (another one: "exercise moved on"), as the wrist set it or
  as the coach prescribed. A load the owner does not have is refused in the store's words ("You have
  no 30 lb dumbbells"). The big-jump confirm is RS_SPEC's rewritten rule: two plates or more over the
  stack's best, or reps more than double and ten over the most ever logged (over 30 with no history);
  never a move from 10 to 20 lb. Timed holds are refused ("log timed holds on the phone"), as in
  Kotlin: the wire has no duration.
- Undo (the set its log ack named, within 15 s), RPE (6 to 10 in halves, within 10 minutes, after
  the finish too), the rest's Skip, +30 and Start, each as the screen's own controls do.
- Every command once per id: its ack is kept (`wear_command`, migration 6, seven days) and a resend
  is answered with it again, nothing done twice; each ack at its own path, the one that falls out
  of the newest ten deleted. A command from a newer wear app is refused by its id ("Update Avex RS
  on your phone"). Heart rate: stored for the open workout (25 to 240 bpm, not before its start,
  once per instant, at most about four hours), acked on `/hr/ack`; it shows on the finished
  workout's page with the per-lift averages the import's do.
- At the rest's end the wrist buzzes and says so; with a watch in reach the phone's alarm waits 2.5 s
  past the end, and once the wrist's ack for this very rest is in, it is set again with no alert:
  one buzz, on the wrist. No ack: the phone buzzes late, never nobody.

**One worker, two doors.** The worker that owns `avex.db` is the process's
(`store::process(dir)`): the activity (`android_main`) and the watch's listener (`WatchLink`, the
app closed) start it, whichever comes first, and both send it jobs. It handles them one at a time,
so a wrist set and a screen set cannot interleave inside the store
(`a_watch_command_and_a_screen_command_interleaved_never_lose_or_double_a_set`: twelve sets from
the screen and twelve from the wrist, each wrist command sent twice, land as exactly 24). After a
wrist command the worker reads the state again and sends the open screen a `Reply::Watched` (not an
answer: numbered 0), which it draws at once, opened on the lift the wrist set went on; with no
screen attached, the worker decides the shell itself and `WatchLink.shell` carries it out.
`nativeMessage` returns only once its message is handled (up to ten seconds), so the listener keeps
the process up for the write.

**Building and installing the wear variant** (the owner; nothing was installed here):

```fish
cd apps/avex/forge-android
./gradlew :wear:assembleRs
# → wear/build/outputs/apk/rs/wear-rs.apk (com.quietsoftware.avex.rs, debug key)
adb -s <watch> uninstall com.quietsoftware.avex      # the watch holds one or the other
adb -s <watch> install -r wear/build/outputs/apk/rs/wear-rs.apk
cd ../native && tools/build-lib.sh && cd android && ./gradlew :app:assembleDebug
adb -s <phone> install -r app/build/outputs/apk/debug/app-debug.apk
```

Both APKs must be built on the same machine (the same `~/.android/debug.keystore`): the watch link
pairs only apps signed with one key. `adb connect` to the watch over Wi-Fi debugging (Developer
options → Wireless debugging on the watch).

**Not tried here.** No watch or phone was touched: the Data Layer, the listener waking a closed
app, the capability lookups, the alarm's grace and silent re-arm, the foreground service started
from the listener (Android may refuse a background start; the code then updates the notification in
place), and the wear app built under the new package on a watch. The wire is held to the real
Kotlin codec, and every decision is tested in Rust off the devices.

**What the wear app cannot do with Avex RS as it stands** (it is unchanged):

- Its ± and bezel add the step to whatever is shown, so they can go past the owned weights (30 lb,
  0 lb, a seventeenth plate): the phone refuses such a set in words, and the wrist shows them. The
  wire has no list of owned weights.
- Timed holds cannot be logged from the wrist (no duration on the wire), as before.
- Its tiles' age stamp counts from the last glance sent, and a glance is sent only when it changes
  (Kotlin sent one at each app open and finish).

**Checklist for the owner** (Watch 6 Classic and S21 Ultra):

1. Pairing: uninstall the Play watch app, install `wear-rs.apk` on the watch and Avex RS on the
   phone (above). Open Avex RS on the phone; open Avex on the watch: the idle screen shows today's
   answer and the week ("2 of 4"), no "update the other app".
2. Start a workout on the phone: the watch shows the lift, "SET 1 OF n" and the target (pounds, or
   plates on the stack). Open another lift on the phone's screen: the watch follows.
3. With the phone's screen open on the workout, log a set on the watch: it ticks, the phone's set
   table shows it at once (opened on that lift), the rest starts on both.
4. Swipe Avex RS away on the phone (the app closed), log a set on the watch: it ticks; open the app:
   the set is there, the rest running. Do the same with the phone locked.
5. After a logged set, rate it from the wrist (RPE): the phone's row shows the chip.
6. Undo from the wrist within the 12 seconds: the set leaves the phone's table.
7. Turn the bezel past 20 lb: the wrist says "You have no 30 lb dumbbells". Type 25 reps over a
   lift of 10: "Big jump, tap to confirm"; confirm logs it.
8. Rest: let a rest run out with the watch on the wrist and the phone locked: the wrist buzzes, the
   phone stays quiet. Take the watch out of range (or turn its Bluetooth off) and let one run out:
   the phone buzzes about 2.5 s late. Skip and +30 on the wrist move the phone's rest.
9. Tiles: add the Avex "Today" and "Week" tiles; they show today's answer and the week's count.
   Finish a workout: the week's count moves.
10. Heart rate: let the watch read it through a workout (allow its heart-rate permission if asked),
    finish, open the workout from History: the heart-rate figures and the per-lift averages show.

## Typing

The weight and reps of the next set, a row edited in place, the NOTE well, the session note,
"Warm-up sets"' working load and the add-exercise search are text fields (`kit::Focus`, `kit::field`,
Relay Code's). A tap gives a field the keyboard with the caret after its text (Kotlin's fields do
not select all); a tap that reaches no field, Back, or LOG SET puts it away. In the weight, a number
then "x" moves to the reps (empty), and a whole "20x12" fills both (Kotlin `onWeightChange`); Enter
in the weight moves to the reps, Enter in the reps logs the set (in a row's edit, confirms it). The
weight is read by `units::parse_weight`: a plate count on the stack, pounds otherwise, "BW" or
nothing is no load. A load the owner does not have goes to the store, which refuses it in its own
words ("You have no 15 lb dumbbells. The set was not logged."); the steppers stay.

- Desktop: the physical keyboard types into the field (winit's text), Backspace deletes, Enter is
  the field's Next or Done (a new line in a note), Escape goes back.
- Android: GameActivity's text input, as Relay Code: `set_ime_editor_info` per field (the weight
  `TYPE_CLASS_TEXT | NO_SUGGESTIONS` with Next, since "20x12" and "BW" need letters, as Kotlin's
  `KeyboardType.Text`; the reps `TYPE_CLASS_NUMBER` with Done; notes multi-line), the whole text and
  selection read back from `TextEvent`, the corner key from `TextAction`. The activity resizes for
  the keyboard (`adjustResize`) and its inset is the page's foot while it shows. Not tried on a phone.

## Health Connect and the reminder (stage 9)

**What it reads, and never writes.** Through the platform API (`android.health.connect`, Android
14 and later; `HealthReader.java`), no Kotlin and no library: sleep sessions, resting heart rate,
HRV (RMSSD), steps (Health Connect's own daily total, so the phone and the watch count a walk
once), weight, and exercise sessions. Nothing is ever written to Health Connect (RS_SPEC 9 leaves
workouts, calories and weight out). Reads happen only when the app comes to the front, at most
once every 3 hours per kind, on the shell's own thread, the answer handed to the store's worker.
The first read reaches 45 days back; later ones two days before the last. Health Connect gives at
most the 30 days before the first grant (no history permission is asked).

**Where Rust decides.** `relay_gym::health::request` (what to ask for), `relay_gym::health::rows`
(the records as rows: nights to the date they end, naps left out, two sources counted once),
`Avex::apply_health` (the owner's own weigh-in or session always wins; a re-read writes nothing
new), `relay_gym::reminder::plan` (the reminders). Java only carries data: `HealthReader` reads and
serialises, `Reminders` keeps the list Rust hands it and arms an alarm. RS_STORE.md "As built:
stage 9" has the rules.

**Where it shows.** Profile › Body's "From the watch" (sleep, resting HR, HRV over the last seven
nights against the seven before; one line saying what to do when there is nothing, tappable to
Settings); the Coach's Readings lens (sleep debt, resting heart rate, HRV and daily movement read
live once readings exist; until then folded into the footnote); Train's readiness line and the
check-in sheet's last line ("short night (5h)" or "long night (8h)" when the check-in left sleep
unanswered, Kotlin's rule); Settings › Phone: **Health Connect** (its state; a tap asks for the
permissions, or once granted opens Health Connect's page for the app) and **Reminder** (on or off,
its hour, quiet hours 10 PM to 7 AM on or off).

**The reminder.** Kotlin's `TrainingReminder`: off by default, at 6 PM unless set, only on a
planned training day not yet trained (an open workout counts), never on a holiday or in quiet
hours, worded for the day ("Time to train · Upper A is on today", a three-day gap and a layoff
named). Different from Kotlin: a rest day is silent (RS_SPEC 8; Kotlin posted "Rest day"), no
streak wording, one quiet window for every day (Kotlin had one per day). Kotlin had no cardio or
check-in reminder; none here. Rust hands the shell the next seven days' reminders whenever they
change; `Reminders.java` arms an inexact alarm (`setAndAllowWhileIdle`, RTC) at the first, posts it
when it fires (on its own channel, "Training reminders") and arms the next; after a reboot or an
update it arms the kept list again. A list a week old with the app never opened runs out: the
next opening hands a new one.

**Permissions and why.**
- `health.READ_SLEEP`, `READ_RESTING_HEART_RATE`, `READ_HEART_RATE_VARIABILITY`, `READ_STEPS`,
  `READ_WEIGHT`, `READ_EXERCISE`: exactly the six record types read. Asked only from the Settings
  row, never at launch; a refusal leaves the app as it is today.
- `RECEIVE_BOOT_COMPLETED`: the reminder's alarm armed again after a reboot.
- Health Connect's rationale: `HealthRationale` (plain words: what is read, what for, that nothing
  is written or sent), behind `VIEW_PERMISSION_USAGE` + `HEALTH_PERMISSIONS`, guarded by
  `START_VIEW_PERMISSION_USAGE`; Health Connect will not show the sheet to an app without it.
- No `INTERNET` until stage 8's sync (below).

**Shots.** `--demo watch` is `--demo profile` with five weeks of generated readings brought in
through the phone's own path; `--health off|none|granted` pretends the phone's Health Connect.

**Not tried** (none of this ran on a phone): the platform reads themselves (record shapes as
Samsung Health writes them, whether it writes HRV and resting heart rate at all, the step
aggregate's day boundaries), the permission sheet and the rationale page, the "open Health
Connect" intent (`ACTION_MANAGE_HEALTH_PERMISSIONS`, then the settings action as a fallback), the
reminder's alarm firing, the boot receiver, Doze. Android 13 and earlier say "Needs Android 14 or
later" and read nothing (the Health Connect APK's own API is Kotlin-only).

**The owner's checklist on the S21 Ultra:**
1. Settings › Phone › Health Connect: tap, allow the six; the row lists them.
2. Profile › Body: "From the watch" shows last night's sleep (after Samsung Health has synced the
   watch), resting HR and HRV, with "7 nights" once a week is in.
3. Train › Coach › Readings: sleep debt, resting heart rate, HRV and daily movement have readings,
   not "no data".
4. A weigh-in from the scale or typed in Samsung Health appears once in Body's weigh-ins (open the
   app twice, 3 hours apart: still once); a date typed in Avex RS keeps its figure.
5. A walk recorded on the watch appears once in Cardio, marked as from Health Connect.
6. Settings › Phone › Reminder: on, set the hour to the next hour; on a planned training day not yet
   trained the reminder comes at that hour, naming the day's workout; none on a rest day.
7. Reboot the phone before that hour: the reminder still comes.

## Sync with the owner's server (stage 8, slice D)

What it is: Avex RS keeps its store (`avex.db`) in step with Relay's copy on the owner's server
(`gym.sync`, `apps/avex/docs/RS_SYNC.md`), which the PC's Relay syncs with in turn. The phone is
where the workouts are written; the server's copy is the backup and what Relay's Avex pages read.
Everything works offline: a sync that fails leaves both stores as they were and is tried again.

**Connecting.** Settings, "Your server", Connect. The phone asks the server's bot (`POST
/api/tally/enroll`, `kind: "avex"`), the bot sends the owner a Discord message, the owner taps
Allow, the phone collects a `relay://pair` link and pairs with Relay's door over the rendezvous
(`wss://<server>/relay`). The key (device id and token) is kept in `sync-secret.json` beside the
store (0600), never in the store and never logged. Avex RS never asks to connect by itself.
Disconnect forgets the key and where sync stood (the cursor and generations); both copies stay.

**The first sync** probes the server (`since` 0, no generation, `limit` 1) and goes by the
design's table: this phone's rows pushed into a server holding nothing (no replace); a server's
store taken whole into a phone holding nothing; both holding workouts or cardio, the section asks
"Keep this phone's" (the server's is replaced, a copy kept there) or "Take your server's" (this
phone's copied to `avex-backups/` first), with both sides' counts and last dates, and nothing is
sent until the owner answers. A replace of the server's copy happens only on that answer or after
"Import from Avex" confirmed while connected (its confirm says so).

**When it syncs:** on launch and on coming to the front (then the coach's weekly pass, once the
sync finished or failed), 5 s after a workout is finished, 5 s after the last edit outside a
workout, and Sync now. Never per set; a whole copy is never taken while a workout is open (the
section says it comes when the workout is finished). A failure is tried again after 30 s,
doubling to 5 min. Watch commands queue on the store's worker with the sync's read and apply, so
one arriving mid-sync lands once.

**What travels:** every synced table and the synced settings (RS_SYNC.md); this phone's own
settings (rest alert, reminder, quiet hours, the time zone) never leave. Photo files stay on the
phone; only their rows travel, and the Photos page leaves out a row whose file is not here.

**The permission:** `INTERNET`, for this only. Nothing else in the app uses the network.

**Shots:** `--shot … --tab profile --sync off|waiting|connected|question|unreachable|after-workout
--then tap:settings,wait:0,tap:cat:server,wait:0` draws Settings › Your server in that state with no
network.

**Never tried:** a real server, a real Discord Allow, a real rendezvous, TLS to a real host, the
phone on a real network, the APK on a phone with sync, the bot taking `kind: "avex"` at
`/api/tally`, the cloud engine's `gym.sync` deployed, the PC's link carrying it home. Everything
above was run against the fake in `flows_sync.rs` only.

## Not yet

- A release key.
- The system text size.
- A CI workflow (a new workflow under `.github/workflows/` needs the owner's approval).
