# Avex RS: the plan

Asked for on 2026-12-01: a full port of Avex to Rust drawn with wgpu, rethought as the owner's own
app. It is not shared and not published. This is the plan; what is built so far is under "Where it
stands". Where it says "default", the owner has not decided and the plan goes on with the default
until told otherwise.

## What the owner asked for

- Devices: Galaxy S21 Ultra, Galaxy Watch 6 Classic, the PC, the server.
- An app that teaches (Academy).
- An app that does all the thinking: it creates the workout and plans the changes.
- Cardio.
- A nice looking UI, which Avex mostly has already.
- A Profile tab.
- The workout as it is today.
- Only "Build me a plan" for making a program, around the owner's own machines.

## What "my own app" removes

The Kotlin app is 125,000 lines (plus 42,000 of tests) because it serves any lifter on any phone
through Google Play. One owner on one phone drops most of that.

| Goes | Why it existed | Kotlin lines, roughly |
|---|---|---|
| Onboarding (becomes one first-run page) | strangers with unknown gear and goals | 3,800 |
| "I'll make my own" program builder, freestyle sessions, custom exercises | the two paths the owner does not use | 3,500 |
| Importers for other apps' files | people arriving from other trackers | 3,300 |
| Most of Settings (units, themes, accents, formats, privacy mode, reset options) | other people's preferences | 8,000 |
| Coach modes Suggest and Earn auto-apply, with the trust ladder, ledger and calibrator | approving first | 600 |
| App lock, backup encryption, the weekly backup ZIP, CSV and PDF export | a phone that is the only copy | 2,000 |
| Equipment presets and the equipment picker | other gyms | small |
| TalkBack, 200% font scale, RTL, monochrome, AMOLED and accent choices as requirements | Play users | spread through every screen |
| No `INTERNET` permission, the privacy policy, Play release steps, the baseline profile, the icon family | publishing | n/a |
| Home screen widget | default: dropped, can come back late | 400 |

The promise "the coach shows its work and anything can be undone" stays: hands-off mode keeps the
evidence, the 14-day watch window and undo (`PRODUCT.md`).

## How it works, rethought

**One mode: the app decides.** The program is generated from the owner's gear. Each Monday the
coach's pass applies its changes itself (progression, volume, deload, rotation, rep-range shift) and
reports what changed and why. Each training day opens on today's session already adapted. Undo
stays on every change.

**The gear is fixed in the app.** The owner's machine list already exists:
`ExerciseLibrary.DEVELOPER_FROZEN_IDS` (`program/ExerciseLibrary.kt:1162`), the MWM-989 home gym
snapshot of 2026-06-11 (dumbbells, flat bench, the machine's cable and stations, 58 movements), with
the plate-count unit that machine uses. Avex RS ships that pool as its library. Changing the gear is
an edit to one list, with like and dislike per movement kept.

The owner's gear, as told on 2026-12-01: the MWM-989, a flat bench (no incline, which the frozen
pool already assumes) and dumbbells of **10 and 20 lb only**. The Kotlin app cannot say that: it
knows one "heaviest dumbbell" (`maxDbWeightLb`) and steps dumbbell lifts by 5 lb, so it asks for 15
lb, which the owner does not have. Avex RS stores the dumbbells owned as a list, and a dumbbell lift
is only ever set to a weight on it. Between 10 and 20 the coach moves the lift by its other levers,
which it already has: reps inside a wider range, a set added, and rotation to a harder movement in
the pool (one arm or one leg at a time). It moves to 20 only when the reps at 10 show the jump is
safe, and at 20 it keeps adding reps and rotating, as the Kotlin coach does at the ceiling today.
The machine's stack lifts move one plate at a time (15 lb by Avex's setting). How each part works
is in `RS_SPEC.md`.

**Tabs (default): Train, Cardio, Academy, Profile.** Today's Home and Coach tabs merge into Train:
today's session first, then "This week" (what the coach changed, its reason, undo), with the full
record one tap away. Stats moves into Profile. Today's five tabs are Cardio, Stats, Home, Coach,
Academy, with Profile behind a key.

**The phone is no longer the only copy.** The app may use the network, so the PC and the server
stop reading a stale export. The rules and the SQLite store go into `crates/relay-gym`, the way
Tally's are `crates/relay-money`: the phone, the PC and the server run the same code over the same
rows, and a two-way `gym.sync` (modelled on `money.sync`) replaces `gym.upload`. The server's copy
is the backup. Until sync is built, Avex RS writes the same `avex_export.json` (`exportVersion` 1)
after each workout, so Relay's Avex pages and the thread agent keep working unchanged.

**The rules stay rules.** The coach is the existing deterministic engine, ported, so it works with
no signal in the gym and every call can be tested. No language model sits in the decision path;
Relay's thread agent can already read the history and answer questions about it.

## What it is made of

| Piece | What |
|---|---|
| `crates/relay-gym` (root workspace) | Grows from the export reader into the gym rules and store: exercise library, program generator, session and set rules, records, estimated max, the coach (weekly pass, advisors, deload, blocks, today's directive), cardio and conditioning, Academy's lesson data, readings. Plain Rust, tested by `cargo test` at the root. |
| `apps/avex/native` | Its own Cargo workspace and `Cargo.lock`, like `apps/tally/native`. One app crate, `avex-rs`: renderer, canvas, kit, theme, screens, a desktop window with `--shot`, and the Android entry. |
| `apps/avex/native/android` | GameActivity plus the small Java shell Android insists on: the workout foreground service and rest-timer alarm, notifications, the watch bridge, Health Connect, the photo picker. |
| `apps/avex/forge-android/wear` and `shared` | The watch app stays Kotlin (default). Tiles, complications and the heart-rate service are Kotlin-only Android APIs, and the 3,500 lines there work. It is rebuilt under Avex RS's package, since the watch link only joins apps with the same package and signing key. |

The renderer and kit start as a copy of the newest of the three Rust apps (Leaf or Relay Code; read
both in stage 0), taking Relay Code's rule that no tap falls through an overlay. A shared kit crate
for all four apps is not part of this plan.

The look is Avex's own "open editorial" (`.claude/DESIGN.md`): near-black page, big serif figures,
quiet sans prose, mono small-caps labels, one accent, no boxes round passive content. The 173
Roborazzi captures in `forge-android/app/src/test/screenshots` are the references each ported
screen is held beside, with the 43 screens of Relay design 48 exported to `docs/rs-design-ref/`
(named `<page>--<artboard>.png`, 2x) and the old workout screen's renders in `docs/rs-workout-ref/`. The Kotlin app uses the system fonts, so Avex RS must bundle its own serif,
sans and mono.

It installs as **Avex RS** (`com.quietsoftware.avex.rs`) beside the Kotlin app until it replaces it.

## Stages

Built in order, one stage per pull request or a few, each ending in something that runs.

| # | Stage | Done when |
|---|---|---|
| 0 | **Skeleton.** The workspace, the copied renderer and kit, Avex's theme and fonts, the tab bar, a desktop window, `--shot`, the Android shell, CI. | An empty Avex RS with its four tabs opens on the S21 Ultra and in a desktop window. |
| 1 | **Rules and store.** In `relay-gym`: the library with the owner's pool, the program generator ("build me a plan" only), the store's schema, logging, records, estimated max, pounds and plate counts, warm-ups, the rest timer's rules. The Kotlin tests for each rule are ported with it. A one-time import of the Kotlin app's backup (it holds the Room database, version 40, and the photos). | `cargo test` passes the ported tests, and a real backup imports with the same session count, volume and records the Kotlin app shows. |
| 2 | **Workout.** Train: today's day, set-by-set logging, the rest timer (alive with the phone locked), swaps inside the pool, the plate calculator, effort, notes and tags, the finish page; history and one session's page. | A full workout can be logged on the phone, screen off between sets, and reads back right. |
| 3 | **The coach, hands-off.** The weekly pass, the advisors, deload, blocks, today's directive, the outcome watch; "This week" on Train and the record page with evidence and undo. | Run over the imported history, the Rust pass makes the calls the Kotlin pass makes for the same weeks. |
| 4 | **Watch.** The wire in Rust (the JSON of `shared/protocol`, held to bytes the Kotlin codec wrote), the phone bridge, heart rate in, the watch app under the new package. | Sets and RPE logged from the Watch 6 Classic land in the session; the rest timer buzzes the wrist; tiles show today. **From here the owner can switch.** |
| 5 | **Cardio.** Log and edit, the activity types, history, the weekly goal, pace and records, the conditioning plan, sessions the watch recorded. | The Cardio tab matches its captures and the coach plans cardio into the week. |
| 6 | **Academy.** The 18 lessons as data (the feature list's 35 is an older count), three new ones for this gear, the gallery, the reader, the drawn figures and sketches (2,500 lines of Compose drawing to redo as canvas calls), and lessons surfaced by what the coach just did. | Every lesson opens with its figures. |
| 7 | **Profile.** Lifetime figures, the stats pages, records, body weight, progress photos, the activity grid and streaks, the short settings page. | Profile and its pages match their captures. |
| 8 | **PC and server.** `gym.sync`, the server's copy, Relay's Avex pages reading the live store. | A workout appears on the PC without an export. |
| 9 | **Recovery signals and the rest.** Sleep, resting heart rate, HRV and weight from Health Connect (the Watch 6 Classic feeds it through Samsung Health), reminders, then retiring the Kotlin app. | Readiness uses last night's sleep; the Kotlin app is no longer needed. |

Until stage 4 the Kotlin app stays the one the owner trains with, and Avex RS is checked against
fresh imports of its backup (an import replaces everything, so it can be repeated).

## Where it stands

Started 2026-12-01 on `relay/snug-narwhal`, committed there 2026-12-03; the design 52 round (2026-12-04,
decisions 9 to 11 below) on `relay/merry-dingo`. Not pushed.

| Stage | Piece | State |
|---|---|---|
| 0 | `apps/avex/native`: workspace, renderer and kit copied from Relay Code, theme, bundled fonts, four-tab shell, Train page with placeholder content, `--shot` | Built. 17 tests, clippy clean, the Train shot held beside design 48. The window itself has not been opened. |
| 0 | Android shell (`apps/avex/native/android`, its own Gradle project; `tools/build-lib.sh`) | Built: the debug APK assembles with `libavex.so` for arm64, id `com.quietsoftware.avex.rs`, no permissions. **Never run on a device or emulator**: touch, Back, insets and the surface lifecycle are compiled only. Installing on the S21 Ultra waits for the owner. |
| 0 | CI workflow | Not started: needs the owner's approval. |
| 1 | `relay-gym`: `library` (the 58-movement pool), `units`, `gear` (owned weights), `e1rm`, `records` | Built. 101 tests, the pool's ids diffed against the Kotlin list. |
| 1 | `relay-gym`: the program generator (`generator`, `volume`, `splits`, `program`, `session`, `recovery`, `rng`) | Built. 204 tests. The agent ran the real Kotlin generator over 840 configurations and the Rust picks were identical; a test holds a hash of them. Kotlin's seeded random is ported bit for bit, so a seed the Kotlin app stored gives the same program. |
| 1 | `relay-gym`: `warmup` and `rest` | Built. 310 tests in the crate. Ramp sets only name owned loads (4 plates: 2 then 3; 20 lb: one set with the 10s). The rest rule matches the Kotlin line for line; the timer is pure arithmetic over a passed-in time, one implementation for the phone, the watch and the screen. |
| 1 | The store (`avex.db`): design | Done and reviewed: `RS_STORE.md`. |
| 1 | The store: opening and logging (`relay-gym/src/avex/`) | Built. 336 tests in the crate. 28 tables in migration 1, the owner's dumbbells seeded, every write one stamped transaction, records and totals from the ported rules, a load the gear does not have refused. `relay-bus` still builds with no SQLite. |
| 1 | The store: the export writer and the backup import | Built. 340 unit tests and 6 import tests against a generated Room v40 database. The export round-trips through `relay_gym::export::read`. **Not yet run on a real backup**: the only one on the PC (10 Oct 2026) is Room version 36 and is refused by design. A fresh backup from the phone closes stage 1: `AVEX_BACKUP=<unzipped folder> cargo test -p relay-gym --test avex_import real_backup -- --ignored --nocapture`. |
| 2 | The app on the real store: worker thread, first run, Train from the program and history, Start / Resume / Discard | Built. 31 tests in the app crate, shots of each state checked. Never run on a device. The desktop entry refuses unknown flags (one once opened the window by accident). |
| 2 | `relay-gym`: the store's stage 2 API (a day with its targets, swaps, effort, notes, the rest timer's saved state, the time fit, the week, History, one workout, body weight) | Built. 365 tests in the crate, migration 2. Until the coach is ported a set's target is last time's set, the load passed through the gear. |
| 2 | The workout screen (the Kotlin screen ported exactly): the card, the set table, logging with steppers held to owned weights, edit and swipe-delete with Undo, RPE and reps-left, rest as a line with the bubble and controls, skip, Up next, Done, warm-up, "Short on time?", Finish and Back | Built. 50 tests in the app crate. Its shots held beside the Kotlin renders: the structure, order and copy match; it draws about 5% larger at 390 wide than the render scaled down (on the phone the density decides). Never run on a device. |
| 2 | Typed entry and the keyboard ("20x12" fills both), notes and the pinned cue, the swap sheet, the hold menu with warm-up sets, add exercise, the warm-up's drills by rule, a sans italic | Built. 61 tests in the app crate, 371 in `relay-gym` (migration 3). Shots checked. The soft keyboard and the sheets' ease-in have never been seen running on a phone. |
| 2 | The lift's chart, the finish summary with the body map and the coach's line (`relay-gym/src/opinion.rs`, a pure rule ported word for word), the video key, "Different day" (removed 2026-12-04 at the owner's word, design 52), "Back to" on the swap sheet, the export written after a workout, the page scrolling a focused field above the keyboard | Built. 78 tests in the app crate, 378 in `relay-gym` (migration 4). The finish sheet held beside the Kotlin render: same figures, same body map. Confetti on a PR is left out. |
| 2 | Design 52 on the workout and History (2026-12-04): the red primary key, a confirm before finishing short ("Finish the workout?" with what is logged), "PR at 9 reps" under the weight (`records::reps_for_pr`), the warm-up's skips worded as skips, PR lifts named on the summary, the screen kept on in a workout, the phone buzzing on sets, records and the rest's last ten seconds and end (`haptic.rs`); History's 30-day strip and weeks | Built. 258 tests in the app crate at the round's end, 978 in `relay-gym`. The Java for the haptics and the screen is written, not built on a device. |
| 2 | History and a workout's page, ported from the Kotlin captures; the store's reads for them batched to a fixed number of statements | Built. 91 tests in the app crate, 381 in `relay-gym`. Shots held beside the captures. A finished workout can only have its effort changed, and cannot be deleted, exactly as in the Kotlin app. |
| 2 | The rest timer alive with the phone locked (a foreground service, an exact alarm on the boot clock, the notifications; one tested Rust function decides what Android shows and schedules) and importing the Kotlin backup on the phone (picker, unzip with its refusals, the first-run history question, photos and avatar copied) | Built. 116 tests in the app crate, 387 in `relay-gym` (migration 5). The APK holds five permissions and no `INTERNET`. **Nothing of this slice can be tried off a phone**: the owner's checklist is in `apps/avex/native/README.md`. |
| 3 | The coach's set-by-set rules: `progression` (the Kotlin advisor, effort model, plateau ladder, layoff and stale-lift scaling) and `coach` (the owner's gear on top: rep bands, the fixed-weight ladder, gear advice) | Built. 525 tests in `relay-gym`. The agent ran the real Kotlin over 6,017 generated cases and the Rust output was identical line for line; a test holds the hash. `day_with_targets` now uses it. |
| 3 | The weekly pass (`relay-gym/src/week/`: fatigue, planner, review, the 14-day watch, the block, life events, readiness, today's directive) and the store that applies and undoes it (`avex/coach.rs`) | Built. 738 tests in `relay-gym`. The agent ran the real Kotlin over 600 generated histories read on four days each: 21,600 output lines identical; a test holds the hash. One mode: every surviving call is applied, with its evidence and an undo. No migration. Not yet compared on the owner's real history: `AVEX_BACKUP=<unzipped folder> cargo test -p relay-gym --test coach_backup -- --ignored --nocapture`. |
| 3 | Train's coach section and block (since 2026-12-04 in the bell's feed, `notify.rs`, with today's planned cardio), the Coach page (This week, Record, Readings), Undo with put back, the check-in sheet, the Gear page with its advice, the cue on the workout card; the coach run on the worker each time the app opens or comes to the front | Built. 129 tests in the app crate, 742 in `relay-gym`. Shots held beside the drawings. The gap left here (Train's body-weight reading at zero though a check-in logs a weight) was closed in stage 7. |
| 4 | The watch: the wire in Rust (`relay-gym/src/wire.rs`, identical to the real Kotlin codec over 2,241 cases), the phone end's rules (`watch.rs`, `avex/watch.rs`: sets, undo and RPE from the wrist, the rewritten big-jump rule, the glance, heart rate in, the buzz handoff), one worker for the screen and the watch, the Java listener, and the wear app as an extra `rs` build type (`com.quietsoftware.avex.rs`) | Built. 774 tests in `relay-gym` (migration 6), 137 in the app crate; the Kotlin project's `:shared:test :wear:testDebugUnitTest :wear:lintRelease` pass and its existing variants are unchanged. **Never run on a watch or a phone.** The unchanged wear app's ± can show a weight the owner does not have; the phone refuses such a set in words. |
| 5 | Cardio: the rules (`relay-gym/src/cardio*`: types, pace, bests, the weekly goal, the conditioning plan and load, the aerobic base, `with_week` on today's answer), the store, the tab as drawn (week, progress, the log sheet), cardio on Train and in History | Built. 885 tests in `relay-gym`, 147 in the app crate. The agent ran the real Kotlin over 500 generated histories: 17,541 lines identical. Shots held beside the drawings. Left out: the zone coach, custom types. Since built: the weekly goal's control (Settings › Cardio) and, 2026-12-04, a session's own page (Kotlin's, without its standings strips, heart rate and route). |
| 6 | Academy: the 18 Kotlin lessons as data (`relay-gym/src/academy/`), 18 sentences corrected to what Avex RS does, three new gear lessons whose numbers come from the coach's thresholds at draw time, all 23 figures and the per-lesson drawings redrawn as paths, "Your numbers" blocks, the tab and reader as drawn, lesson links from Coach and Gear, the pass writing a lesson on each change | Built. 902 tests in `relay-gym`, 158 in the app crate. Lesson and figure counts checked against the Kotlin (18 and 23). Shots held beside the drawings. The new lessons' sources were cited from memory and are unchecked. Not ported: the draw-in animation, a list page per track. The thumbnails were ported on 2026-12-04, when the tab became the old app's hub (design 52). |
| 7 | Profile: the rules (`relay-gym/src/stats.rs`), the store reads (a page costs a fixed number of statements), the tab as drawn (overview with the consistency month, Progress with Strength, Volume and Effort, a lift's own page, Body, Photos with the system camera and picker, then and now), Settings as one page (an index of categories since 2026-12-04, decision 10), and the debts from earlier stages (Train's body-weight reading, Gear off Profile, the import's later way in) | Built. 923 tests in `relay-gym`, 169 in the app crate. Shots held beside the drawings. No parity run against the compiled Kotlin for the stats rules (its tests were ported). The camera, the picker and the system-settings keys compile and pass lint but were never run on a phone. HEIC photos are refused. The sets-per-muscle ranges are a table the builder wrote. |
| 7 | Design 52 on Profile, Gear and Settings (2026-12-04): the cover photo back, the red data and tags, the calendar stepping through months with cardio days lit and opened, the lift page's records and coach calls, Gear as a drawn rack with its Hidden list, Settings' categories with a reset each, Holidays, Your data (five exports, a delete per kind, Erase everything), Appearance (accent, Monochrome, AMOLED, the launcher icon's skins) | Built. 258 tests in the app crate. Save to, the icon swap and the photo picker compile but have never run on a phone. |
| 8 | PC and server: `gym.sync`, the server's copy, Relay's Avex pages on the live store | Designed and reviewed: `RS_SYNC.md`. The server itself is in another repository: deploying it is the owner's step. |
| 8 | Slice A, the store side: `relay_gym::sync_wire`, `avex/sync.rs` (the column spec, apply with natural keys, paging, the generation, the probe, one shared snapshot, the settings lists, `settle`), migration 8 turning the four local ids hidden in saved coach changes into uids, derived uids for coach changes, the active program picked by stamp | Built. 970 tests in `relay-gym`, the app's 173 still pass. Two and three real stores syncing in-process, and a property test over generated edits. |
| 8 | Slice B, Relay's bus and engine: the op `gym.sync` (declared as `money.sync` is, user only), its staged handler on an `avex.db` slot with its own mutex, the gym readings switching to the live store once a device has synced and it holds a finished workout, the op in `CLOUD_OPS` and `PHONE_OPS` | Built. The root `cargo test` passes (3,485 tests), clippy clean, `relay-native` checks, Tally untouched. The diff to Relay is about 120 lines outside tests, schema and docs. |
| 8 | Slice C, the cloud link (`relay-remote/src/cloud.rs`: a gym counterpart of the money merge, the link's saved state gaining gym fields with defaults, a hold on a replace that would more than halve the PC's history, `relay cloud accept cloud\|pc --gym`), the old export path kept until the cloud holds a live store | Built. The root `cargo test` passes (3,488 tests), clippy clean, `relay-native` checks, Tally untouched; money's merge and its tests are unchanged. Two real engines behind a real rendezvous in the test. Never run against the owner's server. |
| 8 | Slice D, the app's connection (ported from Tally RS: wire, network behind traits, pairing, the state machine), `sync_store.rs` making a replace unrepresentable except from the owner's explicit choice, the first-sync table, the triggers (front, after a workout, after an edit, "Sync now"; never per set), the "Your server" section in Settings, the `INTERNET` permission | Built. 208 tests in the app crate, 35 of them for sync against a fake server running the real `Avex::sync_page`; tests cannot reach a real network. **Never tried against the owner's server**: it needs the server image redeployed and the bot's enrol endpoint accepting `kind: "avex"` (`RS_SYNC.md`, "As built", the owner's steps). |

| 9 | Health Connect (read only: sleep, resting heart rate, HRV, steps, weigh-ins, recorded cardio; `relay-gym/src/health.rs` decides what to ask for and turns records into rows; the owner's own entries always win) and the training reminder (`reminder.rs`), with "From the watch" on Body, live readings on the Coach page and their Settings rows | Built. 947 tests in `relay-gym` (migration 7), 173 in the app crate. The APK holds six health read permissions, the boot permission, and no `INTERNET`. **Never run on a phone**: what Samsung Health actually writes to Health Connect is unknown. |

**Every stage is built as of 2026-12-01, and design 52 as of 2026-12-04. Nothing has run on a phone
or a watch, and nothing has been imported from a real backup (the one on the PC is Room version 36;
the import reads 40).** The owner's checklists are in `apps/avex/native/README.md`.

Open questions from the port, each with the default in use:

1. How many plates the MWM-989 stack holds. Default: no top, so the coach could ask for a plate
   that is not there.
2. Whether a logged dumbbell load is one dumbbell or the pair. Default: one (the Kotlin coach
   compares it with the heaviest single dumbbell). It decides how old history imports.
3. A rule landing exactly between two owned weights. Default: the lighter.
4. Where a new program's first target weight comes from. The Kotlin generator names no weight; the
   progression does, from history. With no history the target is a starting guess that says so
   (3 plates or 20 lb for a compound lift, 2 plates or 10 lb for an isolation one; 2026-12-04, it
   was the lightest owned load, one plate on a bench press).
5. Two focused muscles: Kotlin applies them in the order chosen, the port in a fixed muscle order.
   Default: left as it is until it matters.
6. **The gap between 10 and 20 lb.** Decided 2026-12-04 (the owner asked for the coach's defects
   to be fixed; RS_SPEC 1.2 has the rules). By the standard estimate a lift needs about 46 reps at
   10 lb to predict 8 at 20, so by rule it never moved. Now the 20s are tried on set 1 at 15
   reps and taken a set at a time if they hold; the same rule covers a light stack lift's
   two-plates-to-three. Still open: the advice to buy 15s almost never fires.
7. The changes-per-week cap. Kotlin's is 1 for a beginner and 2 otherwise, read from the program's
   experience; the spec says two. Default: Kotlin's.
8. A deload falling due while a workout is open. Kotlin deferred it; the port applies it. Default:
   as built.

## Size

A rough reading, not a promise: about 16,000 lines of the Kotlin rules are kept, and about 48,000
lines of Compose cover the screens that stay. Tally RS redid every Tally screen in 39,000 lines of
Rust, so Avex RS should land between 45,000 and 60,000 lines of Rust with its tests, plus 2,000 to
3,000 of Java for the shell. Stages 1 to 3 are the largest.

## Easy to get wrong

- **The rest timer must fire with the app in the background and the phone locked.** That is the
  foreground service and an exact alarm in the Java shell, not the render loop.
- **Nothing slow on the UI thread.** The weekly pass, the import and sync run off it, as in the
  other Rust apps.
- **The coach's calls must not drift in the port.** Stage 3 is checked by replaying the same
  history through both engines, not by reading the code.
- **The coach never names a weight the owner does not have.** Every dumbbell target, in the program,
  the weekly pass, a deload and on the watch's stepper, comes from the owned list; a test holds it.
- **The export's shape is a contract** with `relay_gym::export::read` until stage 8 replaces it.
- **The owner's real backup never enters the repository.** Tests use a generated one.
- **`apps/avex/forge-android` is left alone** except the watch module's package in stage 4, so the
  Play build and its doctrine tests stay green.
- A new CI workflow under `.github/workflows/` needs the owner's approval before it can be committed.

## Decisions waiting on the owner

Each has a default the plan uses until told otherwise.

1. **Trophies, XP and the rank ladder.** Settled 2026-12-01: out of this version; a small badge
   beside the name may come later. Monthly recaps and share cards: default left out.
2. **The watch app.** Default: keep the Kotlin one, rebuilt under the new package.
3. **Old history.** Default: imported once from the Kotlin app's backup.
4. **Rules in `crates/relay-gym` with two-way sync.** Default: yes.
5. **Tabs.** Train, Cardio, Academy, Profile, with the coach's report inside Train. Settled
   2026-12-01 with the design: Editorial look, Train layout A, the workout screen kept exactly as
   the Kotlin app's (`RS_SPEC.md` section 10, Relay design 48).
6. **Goals per lift.** Default: the coach sets its own targets; setting one by hand comes later if missed.
7. **The Play listing of the Kotlin app.** Default: untouched; unpublishing is the owner's to do.
8. **The dumbbells.** Settled 2026-12-01: a pair of each (two 10s, two 20s).
9. **The old app's heat on the RS layouts.** Settled 2026-12-04 with Relay design 52 ("Avex · old
   + new mix"): RS layouts with a red filled primary (dark ink), red mono tags (`kit::tag`) and red
   data bars. The coach's report leaves Train for the bell's feed (`notify.rs`); "Different day" is
   gone; the week strip stays RS's; Profile has its cover photo back; Academy is the old hub;
   Gear is a drawn rack; History has a 30-day strip. The workout page stays the Kotlin one with the
   heat added (frame `w`'s steppers were drawn but not built; the owner's 1 Dec word stands).
10. **Settings.** Settled 2026-12-04: an index of categories (Training, In a workout, Cardio, Gear,
   Phone, Your server, Your data, and Appearance), each its own page ending in a reset with Undo
   (Training's rebuilds, so it asks). Your data: five exports through Android's Save to sheet, a
   delete per kind with a store copy kept first, and Erase everything, which disconnects sync first
   so the server's copy is never touched.
11. **Accents and app icons.** Settled 2026-12-04 (design 52 page 2): the accent, AMOLED and the
   Kotlin app's icon skins come back, read at run time (`t::accent()` and friends, never consts).
