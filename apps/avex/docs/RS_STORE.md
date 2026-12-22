# Avex RS: the store

The design of `avex.db`, the SQLite store Avex RS keeps its training history in. Written
2026-12-01 by a design pass over relay-money's ledger, the Kotlin app's Room schema (version 40)
and its backup, then reviewed. It is the brief the store is built from; where the build finds it
wrong, this file is corrected in the same change.

## Review decisions (2026-12-01)

These settle the design's open points (its section 10) until the owner says otherwise.

1. The DataStore protobuf layout in section 5 is from memory. Before the import is written it is
   checked against the androidx `datastore-preferences` sources in the Gradle cache.
2. A logged dumbbell load is read as one dumbbell (`PerDumbbell`). It stays one switch.
3. Old history may name movements outside the 58-movement pool. A table of id to name for the
   whole Kotlin library (116 definitions, plus any seed ids found) goes into `library`, names only.
4. Measurements and cardio distance stay metric in the store, as Kotlin has them. What the screens
   show is decided with those screens.
5. The export writes `coachGoals: []`. If a Relay page reads goals, that is said in the build report.
6. How the export reaches the PC is not part of the store. It comes with the app's network use.
7. `session_break` and `advice_event` are dropped only after a search shows no kept rule reads them.
8. An unfinished workout's session row will sync; its draft stays on the device.
9. Whether warm-up sets count toward volume and records is whatever the ported `records` and
   `units` rules say; the import report shows any difference from the Kotlin totals.
10. "How many more could you have done" is stored as `rpe = 10 − reps left`, as Kotlin does.
11. The avatar is copied as a file; it has no table.
12. The stack's height stays unset until the owner gives it.

## As built: slices A and B (2026-12-01)

Slices A and B are in `crates/relay-gym/src/avex/` (`mod.rs`, `schema.rs`, `write.rs`, `read.rs`,
`records.rs`). Where the build departs from the design below, this list is what holds:

- **Decision 7, searched.** `session_break`: Kotlin only inserts it (`WorkoutRepository.kt:996`);
  `SessionBreakDao` has no query, so no rule reads it. `advice_event`: read by
  `AdaptationRepository.mutedAdviceIds()` (applied or dismissed advice is muted for 14 days) and fed
  to `RecommendationArbiter`. Nothing in relay-gym or RS_SPEC ports the arbiter, so no kept rule
  reads it; at worst, dropping it loses up to 14 days of mutes at import. Both stay dropped.
- **Dumbbells seeded by migration 1**, not by the import: `db:10` and `db:20`, one pair each,
  stamped 0 under their derived uids, so a fresh store has the owner's gear and any edit outranks them.
- **`AvexError` has a fifth variant, `NotOwned`**: `log_set` and `edit_set` refuse a dumbbell load
  that is not an owned pair and a stack load that is not whole plates within `stack_plates`.
- **`LogSet` has `assisted: bool`** (the records rule needs it); `completed_at` is also the write's
  stamp. A plates set's `weight_text` is `"<n> plates"`; a dumbbell set's is the pounds; bodyweight `"BW"`.
  Only library ids are logged (an id outside the pool is `Invalid`); `name` and `unit` come from it.
- **Times are passed in:** `edit_set(set, &SetEdit, now)`, `delete_set(set, now)` and
  `discard_workout(s, now)` take `now`. Only `open` reads the clock, for `repair_stamps` and the
  first generation.
- **The generation is created when the store is first opened**, not on first read as money's
  `generation()` does, so `generation(&self)` is a plain read. `clear` (for slice D) also empties
  `workout_draft`. Added: `cursor()`, `setting(key)`, `set_setting(key, value, now)`.
- **Slot keys** are Kotlin's `"<day key>-<position>"` (`ProgramRepository.kt:275`).
- **Warm-ups count** toward volume, `set_count` and records (decision 9: the ported rules take
  every set given; Kotlin's `LoggedSet` counts them).
- **`hit_full_target`** is new at finish (Kotlin only imported it): the exercise fills a slot of the
  active program and logged at least the slot's sets as working sets, each at least the low end of
  the rep range when the range is a count.
- **Totals.** A workout in progress keeps zero totals until `finish_workout`; after that, an edit,
  a delete or a replay that moves a flag rewrites `total_volume_lb`, `set_count` and `pr_count`
  (Kotlin's `count { it.wasPr }`: exercises with a record, not sets).
- **Reads.** `last_session_of` reads finished sessions only; `lift_sets` includes the workout in
  progress. `history()` was built in slice C (below).
- **`discard_workout`** now shares its body with stage 2's `delete_workout` (`write::soft_delete_session`).

## As built: slices C and D (2026-12-01)

Slice C is `src/avex/export_write.rs`; slice D is `src/avex/import/{mod.rs,room.rs,prefs_pb.rs}` and
`tests/avex_import.rs`. Where they depart from sections 5 and 7:

- **The export's extras.** `model::History` has no sittings and no drop notes, so `write` takes an
  `Extras` beside it: `write(h, &Extras, exported_at, app_version)`. `Avex::export_json(exported_at,
  app_version)` builds both. `history()` leaves `meta.exported_at`/`app_version` empty.
- **Export values as Kotlin writes them:** `difficulty` is the enum's constant name (`JUST_RIGHT`,
  Kotlin's `difficulty?.name`), not the stored code. `activeSeconds` falls back to the wall time
  when it is 0 (`activeSecondsOf`). Cardio is every non-deleted entry, oldest first. `coachGoals: []`.
  To test the key set, `export.rs`'s test module became `pub(crate)` so the SAMPLE can be read. No
  other change to it.
- **Decision 1, confirmed.** The DataStore layout is as section 5 says. It was checked against the
  generated classes in `androidx.datastore:datastore-preferences-proto:1.2.1` in the Gradle cache
  (`PreferencesProto$Value` field numbers 1 to 8, `PreferenceMap.preferences = 1`,
  `StringSet.strings = 1`), using `javap -constants`. A map entry is key 1, value 2. Unknown fields
  are skipped. Values become text: `true`/`false`, the shortest number, sets as sorted JSON arrays.
- **Decision 3.** `library::KOTLIN_NAMES` holds `(id, name, unit code)` for all 116 `ExerciseDef`s.
  `library::SEED_NAMES` holds the 25 seed slot ids (`ua1`..`lb6`, from `Program.defaultDays`).
  `display_name`, `unit_of` and `humanize_id` read them. The unit code is kept because an id
  outside the pool still needs a unit. A test counts the ids in the Kotlin file. **Name order follows
  Kotlin's `exerciseDisplayName`**: `swapped_name` first, then the pool, the Kotlin library and the
  seed split, then the id made readable (`Cable Crunch`). It does not use the table first. A row from
  before #11 kept the slot's id with the swapped name, so the table would give the wrong lift. The
  unit is `swapped_unit`, then the tables, then `db` (Kotlin's placeholder).
- **`ImportOptions { dumbbell_load, now, fail_before_commit }`.** `now` stamps every row and is the
  program's `created_at`, so a re-import writes identical rows (only `seq` and the generation
  differ). `fail_before_commit` is a hidden test seam.
- **`Pair` text.** A halved load's `weight_text` is Kotlin's one-decimal `trimDecimal`, so 12.5 lb
  becomes `weight_lb` 6.25 with text `"6.3"`.
- **Plates.** The count is stored as derived (`weight_lb / plate_weight_lb`), not rounded. A set more
  than `LOAD_EPS_LB` from a whole plate is listed in `plates_not_whole`.
- **Encryption** is checked on `database.db`'s first bytes. The app should check the picked file
  first with `KotlinBackup::is_encrypted`. A file that is not SQLite is refused.
- **The program.** If Room's `program_day` is empty (the seed program lives only in code), no program
  row is written. Otherwise one active program (`imp:program:1`) is written, with params from
  DataStore. Slots are ordered as `editablePlanForDay` orders them: `order_override` unless 999,
  else the plan position. A slot `removed` is dropped. A swap is applied from
  `exercise_customization.swapped_exercise_id`, else from `swapped_name` looked up in the pool.
  `source` comes from the swap, else the customization, else `coach`. `locked` is set only for a
  customized or swapped slot whose source is `user`. Hand-added `custom_…` rows are dropped and
  listed. `program_day.weekday` stays null; `schedule_weekly` is kept only as a setting.
- **Children of an unfinished or missing session are dropped.** The unfinished ones go with their
  session; the rest are counted as `orphans_dropped`.
- **The dumbbell seed.** `clear` empties `dumbbell`, so the import seeds `db:10` and `db:20` again
  with stamp 0.
- **Settings.** The kept keys are `KEPT_SETTINGS` (section 2's list, `quiet_hours_*` written out),
  plus `dumbbell_load_basis` = `per_dumbbell|pair`. Every other key is listed in `settings_dropped`.
- **Photos.** `index.json`'s file key is `file`, not `fileName`. Names with a slash or a leading dot
  are skipped, as are duplicates. Albums, tags and muscles are dropped.
- **The snapshot** is `VACUUM INTO <dir>/avex-backups/avex-<now>.db`. It is taken only for a file
  store holding a session, body weight or cardio row, and before the transaction.


## As built: stage 2 API (2026-12-01)

What the workout screen, Train, History and a workout's page read and write. Files in
`crates/relay-gym/src/avex/`: `plan.rs` (schedule, gear, the day with targets), `workout.rs` (writes
during a workout, notes, preferences, sittings), `timer.rs` (rest timer, rests, rest prescription,
warm-up, time fit), `train.rs` (Train's reads, body weight), `history.rs` (History, a workout's page,
deleting a workout). Every write is one transaction; an insert is stamped with `now`, an update with
the money rule (`records::stamp`); `workout_draft` (local) is written without stamps. Every read
filters `deleted = 0`. No method reads the clock; times are passed in.

**Migration 2** (`SCHEMA_VERSION = 2`) adds two local columns, no index:
`workout_draft.finished_early TEXT NOT NULL DEFAULT '[]'` and `workout_draft.fit_skipped TEXT NOT
NULL DEFAULT '[]'` (JSON arrays of library ids). Kotlin kept "done early" in memory
(`WearFocusHolder`) and the time fit in UI state; here both survive a killed app. `Draft` gains the two
fields and `Draft::rest_timer() -> Option<rest::RestTimer>`. Tested: a version 1 file (with and without
a draft row) opens, upgrades and reads.

### Schedule and gear (`plan.rs`)

| Signature | Tables |
|---|---|
| `set_schedule(&mut self, week: &[String; 7], now: i64) -> Result<()>`: writes `schedule_weekly` in Kotlin's format (seven comma-joined day keys, Monday first) and each active-program day's `weekday` (1 = Monday) to the first weekday naming its key, null when none; unchanged days are not rewritten | settings, program_day |
| `schedule(&self) -> Result<Option<[String; 7]>>`; pure `parse_schedule(&str) -> [String; 7]`, `encode_schedule(&[String; 7]) -> String`, `SCHEDULE_KEY` | settings |
| `dumbbell_pairs(&self) -> Result<Vec<DumbbellPair { weight_lb, pairs }>>` (`Gear` is unchanged; this is the read with the pair count) | dumbbell |
| `add_dumbbells(&mut self, lb: f64, now: i64) -> Result<()>`: "Bought them". An owned weight gains a pair, a removed row comes back with one, a new weight is a row with uid `db:<lb>` | dumbbell |
| `set_stack_plates(&mut self, plates: Option<u32>, now: i64) -> Result<()>`: `None` writes `""`, which `gear()` reads as unset (a settings row is never erased); `Some(0)` is refused | settings |

### The day with its targets (`plan.rs`)

`day_with_targets(&self, day_key: &str) -> Result<Option<DayView>>` (the design's `today: Date`
is the open workout's start; `day_with_targets_at(day_key, now: Option<i64>)` takes it). `None` without an active program or such
a day. Reads program, program_day, program_slot, session, logged_exercise, logged_set,
workout_draft, exercise_pref, dumbbell, settings, warmup_item.

- `DayView { day: ProgramDay, session: Option<SessionId> /* the open workout when it is on this day */,
  slots: Vec<SlotView>, warmup: Vec<WarmupItem>, warmup_done: Vec<String>, fit_minutes: Option<i64> }`.
- `SlotView { slot_key: Option<String>, position, planned_exercise_id, exercise_id /* today's swap
  applied */, swapped_today, name, unit, muscle: Option<MuscleGroup>, library_note, form_cue, timed,
  sets, reps, cue, source, locked, pref: ExercisePref, last: Option<LiftSession>, beat: Vec<Option<LoggedSet>>,
  targets: Vec<SetTarget>, logged: Option<LoggedExercise>, skipped, finished_early, fit_skipped }`.
  One per slot in order, then one per lift added today (`slot_key` None, the library's default sets
  and reps). `last` is the lift's last finished session before the open workout. `beat[i]` is the
  hint the input box prints: last time's working set at index `i`, separate from the target.
- `SetTarget { load: Option<Load>, reps: Option<i32>, duration_seconds: Option<i32> }`, one per
  planned set, from the coach (stage 3, below): `relay_gym::coach::plan_lift` over the lift's last
  finished bout. `load` is `None` only for a dumbbell lift with no dumbbells owned. A hold's
  seconds are last time's at that set, else the low end of its range. The interim rule
  (`interim_target`) is gone. `SlotView` also carries `target_reason: String`, `target_cue:
  Option<String>` ("try 20 lb", "try 11 reps") and `target_range: Option<String>` (the band today's
  reps come from, "12-15").

### During a workout (`workout.rs`, `timer.rs`)

| Signature | Tables |
|---|---|
| `set_effort(&mut self, le: i64, rating: Option<rest::Effort>, now) -> Result<()>`: the whole-exercise rating (codes `easy|just-right|hard|brutal`), in a workout or history | logged_exercise |
| `answer_reps_left(&mut self, le: i64, reps_left: u32, now) -> Result<i64>`: `rpe = 10 − min(reps_left, 4)` on the exercise's last working set (warm-ups never), as `EffortPrompt.rpeFor`; returns the set | logged_set |
| `set_rpe(&mut self, set: i64, rpe: Option<f64>, now) -> Result<()>`: 6 to 10 in halves; no replay (records do not read RPE) | logged_set |
| `skip_exercise(&mut self, s, exercise_id: &str, slot_key: Option<&str>, skipped: bool, now) -> Result<i64>`: skip and un-skip; makes the logged exercise when it has none (Kotlin `ensureLoggedExercise`) | logged_exercise |
| `finish_exercise_early(&mut self, s, exercise_id: &str, done: bool, now) -> Result<()>` | workout_draft.finished_early |
| `swap(&mut self, s: Option<SessionId>, slot_key: &str, to: &str, scope: SwapScope /* Today \| EveryWeek */, now) -> Result<()>` | workout_draft.today_swaps; EveryWeek also program_slot (`exercise_id`, `source = 'user'`, `locked = 1`); a set-less logged exercise is re-keyed |
| `add_exercise(&mut self, s, exercise_id: &str, now) -> Result<i64>`: a pool lift added to today, last in order; an extra set beyond the plan is plain `log_set` | logged_exercise |
| `save_note(&mut self, target: &NoteTarget /* Session(s) \| Exercise(le) \| Pinned(id) \| Lift(id) */, text: &str, now) -> Result<()>` | session.journal / logged_exercise.note / exercise_pref.pinned_note / exercise_pref.note |
| `set_liking(&mut self, exercise_id, liking: Option<Liking>, now)`, `set_rest(&mut self, exercise_id, seconds: Option<u32>, now)` (None clears), `exercise_pref(&self, exercise_id) -> Result<ExercisePref>` | exercise_pref (uid `ex:<id>`) |
| `pause_workout(&mut self, s, now)` closes the open sitting; `resume_workout(&mut self, s, now)` opens one unless one is open | session_segment |
| `set_rest_timer(&mut self, s, timer: Option<&rest::RestTimer>, now)`, `rest_timer(&self, s) -> Result<Option<RestTimer>>`: `rest_ends_at`, `rest_total`, `rest_paused_remaining` are `RestTimer`'s `end_at_ms`, `total_seconds`, `paused_remaining` | workout_draft |
| `log_rest(&mut self, e: &NewRest { session, exercise_id, set_index, planned_seconds, realized_seconds, ended_by: RestEnd /* next_set \| expired \| skipped */, seconds_added, logged_at }) -> Result<i64>`; a rest of no length is refused (Kotlin drops it; the caller drops a light set's rest, as Kotlin does) | rest_event |
| `rest_for_next_set(&self, s, exercise_id) -> Result<rest::RestPrescription>`: `rest::rest_for` with the saved rest, the slot's plan (default sets/reps for an added lift), the learned pace, the last set's effort (`effort_for_set`: RPE, tag, then the exercise rating) and the light-set check against the heavier of today's and last time's heaviest working weight; `rest_inputs(&self) -> Result<(RestSettings, RestTuning)>`: bases from `rest_compound_seconds` / `rest_isolation_seconds`, pace from the last 200 rests | exercise_pref, logged_exercise, logged_set, program_slot, rest_event, settings |
| `tick_warmup(&mut self, s, item_uid, done, now)` | workout_draft.warmup_done |
| `disable_warmup(&mut self, until_ms, now)`, `warmup_off(&self, now) -> Result<bool>`, pure `warmup_off_until(now_ms, tz, WarmupOff::Today \| ThisWeek) -> i64` (start of tomorrow / of next Monday, Kotlin's) | settings `warmup_disabled_until_ms` |
| `fit_workout_to_time(&mut self, s, minutes: u32, now) -> Result<TimeFit { minutes, skipped }>`: undoes the last fit, prices the remaining lifts (sets left × the plain rest, `session::exercise_seconds`), drops by pure `fit_to_time(&[TimedExercise], minutes) -> Vec<String>` (Kotlin `SessionAdaptor.fitToTime`: started, then compounds, then day order; at least `MIN_FIT_EXERCISES` = 2 kept) through the ordinary skip | logged_exercise, workout_draft.fit_skipped, minutes_left |
| `undo_time_fit(&mut self, s, now)`: un-skips what the fit skipped and is still skipped | same |

### Train (`train.rs`)

| Signature | Tables / index |
|---|---|
| `week(&self, from_ms, to_ms) -> Result<WeekView { sessions: Vec<SessionRow>, cardio: Vec<CardioMark> }>`: finished workouts started in `[from, to)` (untracked kept, flagged) and cardio in it | session (`session_started`), cardio (`cardio_date`) |
| `recent_sessions(&self, limit) -> Result<Vec<RecentSession { session, sets, lifts, top_set: Option<TopSet>, has_record }>>`, newest first | session (`session_started`), logged_exercise, logged_set |
| `last_vs_same_day(&self) -> Result<Option<SameDay { last, previous }>>`, `SameDay::volume_change_lb()`: the last finished tracked workout against the previous **of the same day key** (Kotlin `previousFinishedForDay`) | session (`session_day_finished`) |
| `log_body_weight(&mut self, date: jiff::civil::Date, lb, now)` (one per date, replaces, uid `bw:<date>`), `delete_body_weight(&mut self, date, now)` (soft), `body_weights(&self, from, to) -> Result<Vec<BodyWeight>>` | bodyweight |

### History and one workout (`history.rs`)

| Signature | Tables / index |
|---|---|
| `history_rows(&self, q: &HistoryQuery { from_ms, to_ms, kind: HistoryKind /* All \| Gym \| Cardio \| Records */, text, limit, offset }) -> Result<Vec<HistoryRow>>`: `Workout(Box<WorkoutRow { session, name, duration_minutes, top_set, has_record, lifts: Vec<LiftDelta { exercise_id, name, pct }> }>)` or `Cardio(CardioRow)`, newest first. Search is Kotlin's: day name, note, tags, lift names; cardio type, note and "cardio". A lift's `pct` is the change of best working e1RM against its own previous session (`StatsRepository.liftDeltas`), under 0.5% read as 0 | session (`session_started`), cardio (`cardio_date`), logged_exercise, logged_set, program_day |
| `history_months(&self, q, tz) -> Result<Vec<MonthCount { year, month, sessions, prs }>>` (paging ignored); pure `month_range(year, month, tz) -> Result<(i64, i64)>` for a month's query | same |
| `session(&self, id) -> Result<SessionDetail { session, name, duration_minutes, previous /* same day key */, avg_rpe, exercises: Vec<ExerciseDetail>, hr_samples, hr: Option<HrSummary> }>`; `volume_change_lb()`, `set_count_change()`, `duration_change_minutes()`. `ExerciseDetail { logged /* sets with RPE, record flags, note, effort */, top_weight_lb, top_set_index, volume_lb, e1rm_lb, e1rm_is_best, prev_top_weight_lb }`. `HrSummary { avg_bpm, max_bpm, per_exercise, avg_hrr60 }` from ten samples on (`buildSessionHrView`, without the chart's downsampling) | session, logged_exercise (`logged_exercise_session`), logged_set (`logged_set_exercise`), hr_sample, rest_event |
| `delete_workout(&mut self, s, now) -> Result<()>`: a finished workout, soft, with its exercises, sets, sittings, rests and HR samples; its lifts replayed so records come back. An open one is refused (use `discard_workout`) | session and children |
| pure `duration_minutes(&SessionRow) -> Option<i64>` (Kotlin `sessionDurationMinutes`) | |

### Kotlin behaviour not mapped, and limits

- **The rating `logged_exercise.difficulty`:** Kotlin reads it (rest, effort) but no screen writes it
  any more (`LoggedExerciseDao.setDifficulty` has no caller). `set_effort` exists for the finish
  sheet and the workout's page.
- **Not stored here:** the open rest interval (Kotlin `OpenRestEvent`, in memory) stays with the
  caller, who calls `log_rest` when the next set ends it. The set difficulty tag (easy/hard),
  AMRAP, to-failure, set type and drop annotation toggles have no stage 2 write (`edit_set` covers
  to-failure and warm-up). Reordering lifts in a workout, supersets, the sitting heartbeat
  (`last_seen_at`) and Kotlin's dangling-sitting repair are not built.
- **History:** Kotlin's duration and heavy filters and tag chips are not in RS_SPEC and are not built;
  tags are matched by the search only. A History row costs about two queries per lift (its sets and
  its previous session); the page is small, so they are not batched.
- **Rest tuning** reads the last 200 rests ordered by `logged_at` with no index for that order (the
  table is small); no migration was added for it.
- **The rest timer's clock** is `RestTimer`'s: the caller's monotonic clock. A reboot between closing
  and reopening makes the stored `end_at_ms` meaningless; the caller should restore a paused timer
  only, or through `RestTimer::restore`.

## As built: stage 2c, the workout screen's second slice (2026-12-01)

**Migration 3** (`SCHEMA_VERSION = 3`) adds two local columns to `workout_draft`, no index:
`lifting INTEGER NOT NULL DEFAULT 0` (the warm-up page is done for this workout) and `open_lift TEXT`
(the library id of the lift the screen shows; `open_exercise` names a logged exercise, which a lift
has only once it has a set, a skip or a note). `Draft` gains `lifting: bool` and
`open_lift: Option<String>`; `DayView` gains the same two fields. Tested: a version 2 file holding an
open workout's draft opens, upgrades, reads with the warm-up not done and no lift open, and takes
both writes; the version 1 tests still pass.

| Signature | Tables |
|---|---|
| `restore_set(&mut self, set: i64, now) -> Result<()>`: Undo of `delete_set`. The same row comes back at the `set_index` it was deleted from, the sets from there on moving up one, stamped as changes; the lift's record flags are replayed and the session's totals refreshed. A live set is answered as it stands; a set of a deleted exercise or session is `NotFound` | logged_set, session |
| `complete_warmup(&mut self, s, now) -> Result<()>`: "Start lifting" (and "Not today" / "Not this week", after `disable_warmup`) | workout_draft.lifting |
| `set_open_lift(&mut self, s, exercise_id: Option<&str>, now) -> Result<()>`: the lift the screen shows, `None` to let it pick the first not done | workout_draft.open_lift |
| `swap_options(&self, s: Option<SessionId>, slot_key: &str) -> Result<Vec<&'static library::ExerciseDef>>`: the swap sheet's candidates in the order Kotlin's sheet lists them (`library::swap_candidates`, best first), without disliked lifts and without any lift the day already holds (the active program's day, and with `s` today's swaps and every logged or added lift, the one swapped included). Each def carries `muscle_target`, `when_to_use` and `why` for the sheet. Empty for a slot whose lift is outside the pool | program_slot, program_day, workout_draft.today_swaps, logged_exercise, exercise_pref |
| `save_exercise_note(&mut self, s, exercise_id: &str, slot_key: Option<&str>, text: &str, now) -> Result<i64>`: the NOTE well's note for this workout, the logged exercise made first when the lift has none (a note before any set); blank clears it. Returns the logged exercise | logged_exercise.note |
| pure `rule_warmup(&[SlotView]) -> Vec<WarmupItem>`: the day's drills by Kotlin's rule (`warmup::day_warmup` over the lifts not skipped), each ticked by its rule id (`raise-upper`, `cat-cow`) with its dose as the hint | |

`day_with_targets` now fills `DayView::warmup` from `rule_warmup` when the day has no `warmup_item`
rows of its own (an import's drills still win), so the warm-up page always has the day's drills and
`tick_warmup` keeps them by id. Adding a lift for today stays `add_exercise`; pinning the cue and the
session note stay `save_note` (`NoteTarget::Pinned`, `NoteTarget::Session`).

Not mapped: Kotlin's "Back to <lift>" key on the swap sheet (clearing an every-week swap) needs the
slot's original lift, which `program_slot` does not keep; the post-swap "dislike it?" prompt is not
built. (Both are built in stage 2d, below.)

## As built: stage 2d, the workout screen's last slice (2026-12-01)

**Migration 4** (`SCHEMA_VERSION = 4`) adds `program_slot.original_exercise_id TEXT` (nullable, no
index): the lift the plan gave the slot, kept by `swap(.., EveryWeek)` the first time the slot is
swapped away (a later every-week swap keeps the first original; swapping back to it by hand clears
it). NULL means the slot holds the plan's lift. It is a column of a synced table, so it rides the
row's `updated_at`/`seq` like the others; a copy from before migration 4 reads NULL, which means
"nothing to go back to". The Kotlin import fills it when an `exercise_customization` swap replaced
the slot's library lift. `ProgramSlot` gains `original_exercise_id: Option<String>` and `SlotView`
gains `original: Option<String>`. Tested: a version 3 file holding a swapped slot and an open
draft opens, upgrades, reads NULL, keeps its draft, and takes `restore_slot`; the version 1 and 2
tests still pass.

| Signature | Tables |
|---|---|
| `lift_history(&self, exercise_id, limit) -> Result<Vec<LiftPoint>>`: the lift's finished, tracked sessions newest first (Kotlin `sessionAggregatesForExercise`): `LiftPoint { session, started_at, duration_min, volume_lb, top_weight_lb }`, timed holds left out of the volume and the top weight, warm-ups in, as Kotlin; `duration_min` by Kotlin's `sessionDurationMinutes` | session, logged_exercise, logged_set |
| `restore_slot(&mut self, s: Option<SessionId>, slot_key, now) -> Result<()>`: "Back to <lift>" (Kotlin `clearPersistentSwap`): the slot takes back `original_exercise_id`, `source = 'coach'`, `locked = 0`, the original cleared; with a workout open, today's swap of the slot goes and a logged exercise for it with no set is re-keyed back (`revertSwapToSlotIfEmpty`). `Invalid` for a slot never swapped | program_slot, workout_draft.today_swaps, logged_exercise |
| pure `relay_gym::opinion::session_opinion(&SessionFacts) -> Option<String>` and `honesty_pct(logged, planned)`: the finish sheet's COACH line, Kotlin `SessionOpinion.of` word for word. `easing_back` (the coach eased loads after a break) needs the coach and is false until stage 3 (the ease now exists as `progression::life_scale`; wiring it into the finish sheet is not done) | |

Settings the app writes through `set_setting` (no schema change): `feed_seen` = when the
notifications feed was last opened, in ms (Train's bell counts what the coach did after it; it
syncs like any setting, so the feed read on one device is read on the others). `today_day`
(`YYYY-MM-DD|day key`, Train's "Different day") was written until 2026-12-04, when the feature was
removed; nothing reads it now. `swap_dislike_prompt` = `0` after "Never ask" (Kotlin's
`swapDislikePromptEnabled`). The dislike itself is `set_liking(.., Disliked)`.

---

## As built: stage 2e, History and a workout's page (2026-12-01)

No migration. Reads only:

- `history_counts(&self, q: &HistoryQuery) -> Result<HistoryCounts>`: History's count line (Kotlin
  `historyMeta`) for a query, its paging ignored: `workouts`, `cardio`, and `first_at` (the oldest
  match's date, for "since Sep 2026"). Tested (`the_count_line_counts_what_the_query_matches`).
- `TopSet` gained `unit` (the lift's `db|wt|plates|bw` as logged), so a stack's heaviest set reads
  in plates ("Wide lat pulldown 5 plates×12").
- `history_rows` and `session` are batched: a page of rows is read in at most eight statements
  however many workouts and lifts it holds (the match, the sessions, the cardio rows, the
  exercises and their sets through `exercises_of_many`, each lift's last time and that time's
  sets through `last_sessions_of`, the day names), the ids passed as one JSON array to
  `json_each`; the heaviest set is picked in Rust from the sets already read, by `TOP_SET_SQL`'s
  order. `session(id)` reads every earlier set of all its lifts in one query and their last times
  in two. Their results are unchanged: the earlier tests pass as they were, and
  `batched_rows_and_page_equal_the_reads_one_lift_at_a_time` checks each row's lift deltas, top
  set and each lift's last top weight against `last_session_of` and `top_set`;
  `a_page_of_thirty_reads_in_a_fixed_number_of_statements` counts the statements SQLite runs
  (`sqlite3_trace_v2`) for 30 workouts of one lift and of four: equal, and at most eight.
- No undelete: the Kotlin app offers no way to delete a finished workout (its History rows and
  its workout page have no delete; `discardSession` is only used on the workout in progress), so
  Avex RS's pages offer none either and nothing brings one back. `delete_workout` stays unused by
  the app.

## As built: stage 2f, the rest with the phone locked, and the import on the phone (2026-12-01)

Migration 5 (`SCHEMA_VERSION` 5): `workout_draft.rest_ends_wall INTEGER`, local like the rest of the
draft.

- **Two clocks.** From this version a running rest's `rest_ends_at` is on the phone's boot clock
  (`CLOCK_BOOTTIME`, Android's `SystemClock.elapsedRealtime()`, in ms), which counts deep sleep
  and never jumps, and starts again at zero on every boot. `std::time::Instant` (CLOCK_MONOTONIC)
  stops in deep sleep, so it is not used for the rest. `rest_ends_wall` is the same end on the wall
  clock (epoch ms); NULL for a paused rest, no rest, and rows written before migration 5.
- `rest::Clocks { boot_ms, wall_ms }` is one moment read on both; `Clocks::booted_at` is
  `wall − boot`, constant within a boot unless the wall clock is set.
- `RestTimer::ends_wall(at)` puts a running rest's end on the wall clock.
  `RestTimer::reclock(ends_wall, at)` reads a saved rest back on this boot's clock:
  - a paused rest comes back as it was;
  - a rest saved on this same boot (its boot moment within `SAME_BOOT_SLACK_MS`, 10 s, of now's)
    keeps its end;
  - otherwise (a reboot, or a wall clock set since) the time left is `ends_wall − wall now`,
    clamped to 0 and to the rest's total, so a wall clock set backwards never lengthens a rest
    and a rest whose end passed comes back over;
  - a row with no wall end is trusted to this boot, at most its total.
- `Avex::save_rest_timer(s, timer, at: Clocks, now)` writes both ends (the app's only writer);
  `Avex::rest_timer_now(s, at)` reads the draft's rest through `reclock`. `set_rest_timer` stays
  and now clears `rest_ends_wall`. `Draft` gained `rest_ends_wall`.
- Tests: `rest/tests.rs` (a rest across a sleep ends on time; after a "reboot" (boot clock back to
  a few seconds) the time left is read by the wall clock, or the rest is over; a wall clock set
  backwards, same boot or after a reboot, never gives more than the total; a 2 s NTP correction
  keeps the boot end and its +30 s; a row with no wall end), and
  `a_version_4_rest_upgrades_and_reads` (every earlier version opens: a version 4 file mid-rest
  upgrades, reads with no wall end, and saves both).
- **The import's refusal in the store's words**: `ENCRYPTED_REFUSAL`, exported, is the one text
  for a password-protected backup, said by the app when it sees `ENCRYPTED_MAGIC` at the head of
  the picked file before it unzips anything, and by `import_kotlin` for an encrypted `database.db`.
- **The fixture is shared.** The Room v40 builder, the generated history and the DataStore
  encoder moved from `tests/avex_import.rs` to `tests/support/room_fixture.rs` (not a test target
  of its own), included by `#[path]` from `tests/avex_import.rs` and from Avex RS's
  `flows_import.rs`, which zips it into a backup. Its `include_str!` of `40.json` is relative to
  the file, so it reads the same from both.
- The app side of the import (unzip, caps, zip-slip and truncation refusals, photos and avatar
  copied after the commit) is `apps/avex/native/crates/avex-rs/src/backup.rs`; relay-gym still
  takes the parts unpacked and copies no files.

## As built: stage 3, the coach's set-by-set rules (2026-12-01)

No migration (`SCHEMA_VERSION` stays 5). Pure modules, built with `store` and `avex` off:

- `relay_gym::progression`: the Kotlin rules ported as they are (`ProgressionAdvisor`,
  `EffortModel`, the progression part of `AdaptThresholds`, `RepRange`, `BlockPhase.composedLoadScale`,
  `LifeEvents`' layoff, ramp and stale lift). Held to the real Kotlin by `progression/parity.rs`
  (6,017 generated cases, identical lines).
- `relay_gym::coach`: the owner's gear on top (RS_SPEC 1.2, 1.3, 2): `plan_lift` (each set's
  owned load and reps, the reason and the cue), `ladder` (the stall ladder: Kotlin's on a stack
  with a plate left, the fixed-weight rungs otherwise), `gear_advice` and `standing`, every number
  in `GearThresholds`.

`day_with_targets` reads, per card: the lift's last finished session (`last_session_of`) with its
`logged_exercise.difficulty` and `session.skipped`/`session_type` (`Avex::bout_of`); for the whole
day, every finished tracked session's start (`finished_session_starts`, for the layoff), the open
workout's `intensity` and its `started_at` as "now". Readiness and the block's phase have no source
until later stages and read as none. Calendar days for the layoff are UTC (the store keeps no zone).

Where the fixed-weight ladder's state lives (the weekly pass writes it; this pass only reads it):

| Rung | Column |
|---|---|
| Widen the range | `program_slot.reps` holds the band ("12-15", per-side suffix kept). Between ladder writes the band also moves by itself: `plan_lift` reads it from last time's reps, so no state is needed for that |
| Harder variation | `program_slot.exercise_id` holds it, `original_exercise_id` (migration 4) the lift it replaced; a slot with `original_exercise_id` set has used the rung |
| Slower reps | `program_slot.cue` ("3 second lowering"); a non-empty cue has used the rung |
| Gear advice | nothing on the slot; the "Not now" quiet period is the weekly pass's (`coach_decision`, stage 3's second half) |

## As built: stage 3 pass (2026-12-01)

The coach's slow loops. The rules are `crates/relay-gym/src/week/` (pure, no `store`/`avex`
feature): `fatigue` (DeloadAdvisor), `planner` (AutoCoachPlanner, with the plateau ladder as a
parameter), `review` (WeeklyReview), `watch` (OutcomeWatcher, the volume drift and decline memory of
CoachGenBias / assembleInputs), `block` (BlockPlanner), `life` (LifeEvents state, WeightPhase),
`readiness` (ReadinessAdvisor, ConditioningLoad.interferencePenalty), `directive`
(TodayDirective.compute) and `gearpass` (new: one mode on the owner's gear). Parity with the real
Kotlin: `week/parity.rs` against `week/parity_harness.kt`, 21,600 lines over 600 histories.

No migration: every column needed was already in migration 1 (`coach_pass.report`,
`coach_change.evidence/watch_until/outcome_at/undo_data`, `training_block`, `checkin`, `rest_day`).
`SCHEMA_VERSION` stays 5. Settings used: `deload_applied_at` (ms, kept after the restore as the
fatigue read's last deload), `deload_from_program` (the program a running deload replaced; empty
once restored), `gear_advice_quiet_until` (ms), `time_zone` (IANA name; UTC when unset).

### Signatures (`avex/coach.rs`, `impl Avex`)

```rust
pub fn run_weekly_pass(&mut self, now: i64, tz: &TimeZone) -> Result<PassOutcome>
pub fn undo_coach_change(&mut self, id: i64, now: i64) -> Result<bool>
pub fn watch_outcomes(&mut self, now: i64, tz: &TimeZone) -> Result<Vec<week::watch::Verdict>>
pub fn restore_deload(&mut self, now: i64, tz: &TimeZone) -> Result<bool>
pub fn log_checkin(&mut self, date: Date, c: &CheckinInput, now: i64) -> Result<()>   // one per date, replaces
pub fn checkin(&self, date: Date) -> Result<Option<(CheckinInput, i64)>>
pub fn set_rest_day(&mut self, date: Date, kind: &str, now: i64) -> Result<()>       // planned|travel|sick|sore
pub fn clear_rest_day(&mut self, date: Date, now: i64) -> Result<()>
pub fn coach_week(&self, now: i64, tz: &TimeZone) -> Result<Option<WeekReport>>
pub fn coach_record(&self, from_week: Option<&str>, limit: usize) -> Result<Vec<WeekReport>>  // newest first, paged by week id
pub fn coach_change(&self, id: i64) -> Result<Option<CoachChange>>
pub fn fatigue_reading(&self, now: i64, tz: &TimeZone) -> Result<FatigueReading>
pub fn block(&self) -> Result<Option<week::block::Block>>
pub fn block_state(&self, now: i64, tz: &TimeZone) -> Result<Option<BlockState>>
pub fn day_phase(&self, now: i64, tz: &TimeZone) -> Result<Option<BlockPhase>>       // Deload while one runs
pub fn readiness(&self, now: i64, tz: &TimeZone) -> Result<(Option<ReadinessScale>, LifeState)>
pub fn today(&self, now: i64, tz: &TimeZone) -> Result<Today>
pub fn standing_gear_advice(&self, now: i64, tz: &TimeZone) -> Result<(Option<GearAdvice>, Option<i64>)>
pub fn gear_bought(&mut self, change_id: i64, now: i64) -> Result<()>
pub fn gear_not_now(&mut self, change_id: i64, now: i64) -> Result<()>               // quiet 8 weeks
pub fn deload_running(&self, now: i64, tz: &TimeZone) -> Result<Option<i64>>
pub fn time_zone(&self) -> Result<TimeZone>
```

`day_with_targets_at(day, Some(now))` now reads readiness (`readiness`) and the phase (`day_phase`),
in `time_zone()`.

### The pass, in one transaction

Once per ISO week id (`2026-W05`, `coach_pass.uid = pass:<week>`); a second run returns the stored
week (`already_ran`) and writes nothing, except Kotlin's one exception (a learning hold whose session
count is stale, with no change that week). In order: restore a deload whose week is over; start a
block if none runs (5 weeks, Kotlin's defaults) and advance it (a week without a workout holds it;
entering the deload week serves the deload); judge pending changes; build the inputs as Kotlin's
repository does (locked = `program_slot.locked` plus put-back targets; volume locks; ±2 drift from
applied volume changes; decline memory over reverted structural changes; the block's phase; the
program's experience and days per week); hold on holiday (`vacation`); run the planner with the gear
ladder; apply each surviving call; record the gear advice; write `coach_pass` with the report.

Applying: `swap`/`harder_variant` write `exercise_id` (and `original_exercise_id`, if unset) on
every unlocked slot of that lift; `rep_shift`/`band_up` write `reps`, `tempo` writes `cue`,
`volume_up/down` write `sets ±1` (1..5) on that day's slot; `deload` makes the deload program;
`revert` undoes the failed change. Each applied change gets `applied_at`, `watch_until = +14 d`
(not for revert or gear advice), `outcome = pending`, `undo_data`. Gear advice is `status =
proposed` until "Bought them" (`applied`, outcome ok, the pair added) or "Not now" (`skipped`).

The deload week: a new program row (`deload = 1`) copied from the active one, days keep their keys,
each slot's sets from the generator run with the stored seed and `deload = true` when that slot is
the generator's own pick, else `max(1, round(sets × 0.55))`; the old program is kept untouched and
reactivated when the week ends (`deload_week_end_ms`, Kotlin's rule).

### `undo_data`

- slot kinds: `{"slots": [{"uid", "exercise_id", "original_exercise_id", "sets", "reps", "cue",
  "source", "locked"}]}`, the slots before; undo writes them back exactly.
- deload: `{"program": <replaced program id>}`.
- revert, gear advice: none (not undoable).

Undo is refused when a newer applied change holds one of the slots, a slot left the active program,
or the owner has since locked it. Undo sets `status = reverted`, `outcome = failed` if pending.

### `evidence` (JSON)

```json
{"kind": "band_up", "reason": "…", "lift": "db-bench-press",
 "series": [{"at": 1768000000000, "e1rm": 13.3, "skipped": false}],   // last 12 bouts of the lift
 "fatigue": {"score": 5, "drivers": ["…"], "checks": [FatigueCheck…]} }  // deload and volume_up only, else null
```
Gear advice: `{"kind": "gear_advice", "reason": text, "advice": {"size_lb": 25.0|null,
"unchanged": [names], "lifts": [{"name", "at_lb", "reps", "predicted_reps"}]}}`.
`FatigueCheck` = `{"name", "reading", "points", "fired", "gated", "driver"}`.

### `coach_pass.report` (JSON)

`{"review": WeeklyReview figures (sessions_last_week, sessions_target, volume_last_week_lb,
volume_prior_week_lb, prs_last_week, tracked_lifts, stalled_lifts, fatigue_score, fatigue_band,
focus_line, resting_hr_bpm, used_health_signals, cardio_minutes_last_week), "fatigue": {"score",
"threshold", "checks"}, "block": {"phase", "week_index", "planned_weeks", "describe"}, "verdicts":
[{"change", "outcome", "reason"}], "cardio_seam": null}`. `cardio_seam` is stage 5's (the week's
conditioning plan); `directive::Directive::cardio_seam` is its twin on today's answer.

Statuses written: pass `applied` or `hold`; change `applied`, `reverted`, `skipped`, `proposed`
(gear advice). Imported Kotlin rows keep theirs.

## As built: stage 3, the coach's screens (2026-12-01)

What the app's pages needed that the pass did not have. No migration; `SCHEMA_VERSION` stays 5.

```rust
pub fn checkin_preview(&self, date: Date, c: &CheckinInput, now: i64, tz: &TimeZone) -> Result<CheckinPreview>
pub fn redo_coach_change(&mut self, id: i64, now: i64, tz: &TimeZone) -> Result<bool>
pub fn can_redo_coach_change(&self, id: i64, now: i64, tz: &TimeZone) -> Result<bool>
pub fn quiet_gear_advice(&mut self, now: i64) -> Result<()>
pub fn checkin_line(percent: i32, sick: bool) -> String     // free function
pub fn parse_json(s: &str) -> Option<serde_json::Value>    // free function: undo_data for a page without a JSON crate
pub struct CheckinPreview { pub percent: i32, pub line: String, pub reason: String }
```

- `checkin_preview`: today's readiness (`readiness_of`, the whole of it, as the targets read it) with
  these answers in place of the date's check-in, written nowhere. Its line is Kotlin's
  `checkinEffectLine` ("Today: targets as planned", "Today: targets ease 3%", "Today: targets up
  1%", "Today: nothing pushed, targets ease 5%"); Kotlin's sheet spoke only for the answers, this
  speaks for today (a heavy session yesterday counts too). Under the 3-workout gate it is 0.
- `undo_coach_change` now keeps, in the change's `undo_data`, what the change had put in place:
  `"redo": {"put": {"slots": [...]} | {"program": <deload program id>}, "outcome", "outcome_at"}`
  (the slots in `undo_data`'s own shape). `redo_coach_change` writes them back, sets `status =
  applied` and the outcome and its time as they were (a pending change is watched again to the same
  `watch_until`), and drops `redo`. Refused (false) when the change is not `reverted`, has no
  `redo` (undone before this build, or a put-back's own row), was put back by the coach (a `revert`
  row names it), a newer applied change holds one of its slots, a slot left the active program or
  differs from what the undo wrote, or, for a deload, its week is over. `can_redo_coach_change` is
  the same test, written nowhere (the Undo snackbar offers "Put back" only then).
- `quiet_gear_advice`: "Not now" on the standing advice whether or not a pass recorded it: sets
  `gear_advice_quiet_until` (8 weeks) and puts off (`skipped`) any open advice change.

Tests (`avex/coach/tests.rs`): `an_undone_change_can_be_put_back_until_its_slot_moves`,
`a_deload_undone_is_put_back_inside_its_week_only`, `the_checkin_preview_follows_the_answers_and_saves_nothing`,
`not_now_on_the_standing_advice_quiets_it_and_puts_off_the_open_change`.

## As built: stage 4, the watch (2026-12-01)

Migration 6, `SCHEMA_VERSION` 6: the table deferred from stage 1.

```sql
CREATE TABLE wear_command (command_id TEXT PRIMARY KEY, ack_json TEXT NOT NULL, at_ms INTEGER NOT NULL);
CREATE INDEX wear_command_at ON wear_command (at_ms);
```

Kotlin's `wear_command` (the `WearCommandLedger`): one row per command the wrist sent and the phone
carried out, with the ack (`CmdAckDto`'s JSON) it was answered with. Local only, like the draft: no
`uid`, no `seq`, never synced or exported, not cleared by an import (command ids are UUIDs). Kept
seven days. Version 5 opens and upgrades (`a_version_5_store_upgrades_with_an_empty_watch_ledger`).

```rust
// avex/watch.rs
pub fn plan_watch_log(&self, cmd: &LogSetCommand, now: i64) -> Result<WatchLog>   // Log(LogSet) | Refuse(words) | Confirm
pub fn watch_undo(&mut self, cmd: &UndoSetCommand, now: i64) -> Result<CmdAck>
pub fn watch_rpe(&mut self, cmd: &SetRpeCommand, now: i64) -> Result<CmdAck>
pub fn watch_ack(&self, command_id: &str) -> Result<Option<CmdAck>>
pub fn record_watch_ack(&mut self, ack: &CmdAck, now: i64) -> Result<bool>    // false: the id was there (the first stays)
pub fn watch_ack_beyond(&self, keep: usize) -> Result<Option<String>>         // the ack that fell out of the newest `keep`
pub fn prune_watch_acks(&mut self, now: i64) -> Result<usize>                 // older than 7 days
pub fn ingest_hr(&mut self, b: &HrBatch, now: i64) -> Result<HrIngest>        // { ack, added, kcal }
pub fn current_lift(day: &DayView) -> Option<usize>                           // free functions from here
pub fn session_live(session: &SessionRow, day: &DayView, gear: &Gear) -> SessionLive
pub fn timer_state(t: &RestTimer, at: Clocks) -> TimerState
pub fn wrist_load(text: &str, unit: ExerciseUnit) -> Option<Load>
pub fn big_jump(load: Load, reps: i32, history: &[LiftSet], plate_lb: f64) -> bool
```

- A wrist set is not written here: `plan_watch_log` decides it, with the command id as the set's
  `uid`, and the app logs it by the Log key's path, so `log_set`'s uid check makes a resend a
  no-op even if the ack was never kept.
- Heart rate goes to `hr_sample` under its derived uid `hr:<session uid>:<at_ms>` with `INSERT OR
  IGNORE`: a resent batch, or a sample at an instant already stored, adds nothing.
- The wire (`crate::wire`) and the pure rules (`crate::watch`: the slot resolver, the publisher, the
  haptic identity and acks, the glance) need no feature.

## As built: stage 5, cardio (2026-12-01)

No migration: `SCHEMA_VERSION` stays 6. Stage 1's `cardio` table already had `planned_uid` and
`source`, and the planned sessions are not stored: the coach's week is laid out from the schedule,
the program and the cardio logged (Kotlin `WeekPlan.layout`, deterministic), so a planned session is
named by a derived uid, `plan:<ISO week>:<weekday>` (`planned_uid(week_id, weekday)`, weekday 0 is
Monday), and a session logged against it carries that uid in `planned_uid`. A planned session is
done when a live row carries its uid; deleting that row puts the plan back.

Distances stay kilometres in the table, as Kotlin stored them; the screen shows miles. The one place
that converts is `relay_gym::cardio` (`km_to_mi`, `mi_to_km`, `parse_miles`, `format_miles`,
`miles_number`, `distance_input`; `KM_PER_MILE` = 1.609344, Kotlin's). Elevation is typed in feet
and stored in metres (`cardio_log::FT_PER_M`, the app).

Settings read: `cardio_weekly_target_min` (the goal; unset or 0 is the 150-minute floor,
`plan::HEALTH_FLOOR_MINUTES`), `cardio_in_plan` ("false" keeps cardio out of the week), and for the
zones `user_age_years` and `max_hr_override` (Kotlin's keys, carried by the import; none of them has
a control in Avex RS yet), with the latest resting heart rate once Health Connect arrives.

```rust
// avex/cardio.rs
pub struct CardioInput { date, kind, duration_min, distance_km, effort, rest_reason, note, interval_count,
                         hr_zone, incline_pct, laps, elevation_m, conditions, planned_uid }
pub fn log_cardio(&mut self, input: &CardioInput, now: i64) -> Result<i64>
pub fn edit_cardio(&mut self, id: i64, input: &CardioInput, now: i64) -> Result<()>
pub fn delete_cardio(&mut self, id: i64, now: i64) -> Result<()>       // soft: `deleted = 1`
pub fn restore_cardio(&mut self, id: i64, now: i64) -> Result<()>      // Undo
pub fn cardio_entry(&self, id: i64) -> Result<CardioEntry>             // NotFound once deleted
pub fn cardio_between(&self, from_ms: i64, to_ms: i64) -> Result<Vec<CardioEntry>>   // oldest first
pub fn cardio_goal(&self) -> Result<(i32, bool)>                      // (minutes, set by the owner)
pub fn set_cardio_goal(&mut self, minutes: Option<i32>, now: i64) -> Result<()>
pub fn conditioning_week(&self, now: i64, tz: &TimeZone) -> Result<ConditioningWeek>
pub fn cardio_week(&self, now: i64, tz: &TimeZone) -> Result<CardioWeek>
pub fn cardio_progress_kinds(&self) -> Result<Vec<String>>            // types with a paced session
pub fn cardio_progress(&self, kind: &str, now: i64, tz: &TimeZone) -> Result<CardioProgress>
pub fn planned_uid(week_id: &str, weekday: usize) -> String           // free function
```

- `CardioInput` is checked against its type: a code outside the twelve is refused; a rest day keeps
  only its reason (planned, sore, sick, busy), with no minutes, distance, effort or zone; any other
  type takes 1 to 1,440 minutes, 0 to 1,000 km, easy/moderate/hard, zone 1 to 5; the type's own field
  is kept (incline on a treadmill or elliptical, laps on a swim, elevation outdoors, intervals on
  HIIT) and the others dropped, as Kotlin's save gated them; no distance on yoga, HIIT or rest;
  conditions are normalised to Kotlin's order; a blank note is none. A refusal is
  `AvexError::Invalid` in words ("A session lasts 1 to 1,440 minutes").
- `conditioning_week` is Kotlin `ConditioningRepository.week`: the 120 days before (and after) `now`
  read, the goal halved in a deload week (`day_phase`), the layout from a weekday schedule and the
  program (a day with two leg movements is a lower-body day), a hard session allowed only on 150
  minutes over the two weeks before, outside a deload and under the ramp; today's prescription from
  `minutes_today` (none when sick or away). `ConditioningWeek { week_id, days, today_index, goal,
  target_minutes, done_minutes, done_today, done_days, today, today_is_cardio_day, profile, phase }`.
- `cardio_week`: Monday's date, the goal and the target, this week's `WeekAggregate`, last week's
  distance to the same weekday, the week streak, the planned sessions (`PlannedCardio { uid,
  weekday, date, prescription, finisher, state: Done | Today | ToCome | Missed, logged }`, today's
  carrying what the week so far makes of it), this week's rows, and Kotlin's `describeWeek` line.
- `cardio_progress`: the type's pace (seconds a mile; a ride's miles an hour) over 12 weeks, or all
  of it when the window holds fewer than two (`pace_window`), `bests` (fastest, longest, biggest
  week), how many of those this month, the minutes of the last 12 weeks (every type), the aerobic
  base (`base::assess`) and the type's session count.
- `today` (stage 3's) now lays the week over its answer: `directive::with_week` with
  `conditioning_week`'s today, and sequence mode's `DayByDay` without a schedule. A free day the plan
  gave cardio answers "44 min easy"; an upper day with a finisher keeps its headline and says "Then
  15 min easy cardio."; legs never get one. `Directive::cardio` replaced stage 3's `cardio_seam`.
- The week's report (`coach_pass.report`) gained `cardio` where `cardio_seam` was null:
  `{"minutes_last_week", "goal", "target", "plan": [{"uid", "weekday", "kind": steady | intervals |
  finisher, "minutes"}], "load": describeWeek's line, "base": {"trend", "reading", "confident"}}`.
- The export writes cardio rows as before (`export_write`, every live row, `deleted = 0`), read back
  by `relay_gym::export::read` (`the_export_round_trips_cardio_rows`, and the app's
  `the_export_carries_the_cardio_logged`).

The rules (`relay_gym::cardio`, pure, no feature): the types and their fields, effort, rest reasons
and conditions; pace and speed; records, the week aggregate, pace series and windows, a session's
compare, the week streak, last week to date, the recent types and the bests (Kotlin's
`domain/cardio`); `cardio::plan` (Kotlin `WeekPlan`, `ConditioningPlanner`, `ConditioningProfile`,
`ConditioningLoad`); `cardio::base` (`AerobicBase`). Readiness's interference term stays
`week::readiness::cardio_load`, which `plan` reads. Parity with the Kotlin: `cardio/parity.rs`, 500
generated histories, 17,541 lines identical.

Not mapped: custom cardio types (RS_SPEC 9: a Kotlin `custom_…` code reads as Other); the zone
coach (needs live heart rate during cardio); Health Connect sessions (`source` stays `manual`);
Kotlin's session page with its standings (a session opens to its edit sheet); `planWeek`, which
Kotlin never called (ported and tested, unused).

## As built: stage 6, the Academy (2026-12-01)

No migration; `SCHEMA_VERSION` stays 6. `lesson_event` (migration 1) holds the ledger; imported
Kotlin rows keep their own (sometimes retired) ids and count through `academy::canonical`.

```rust
// relay_gym::academy (pure)
pub static LESSONS: [Lesson; 21]            // 18 Kotlin + 3 gear, page order
pub fn lesson(id) / canonical(id) / course() / by_track(t) / next_in_track / previous_in_track / place
pub fn states(&[Event]) -> Vec<State>       // opened / finished, retired ids folded in
pub fn next_course(&[Event]) / track_progress(t, &[Event])
pub fn lesson_for_change(kind) -> Option<&str>   // what the pass writes into coach_change.lesson_id
pub fn for_you(&[ChangeRef], &[Event], now) -> Vec<ForYou>   // last 14 days, applied or proposed, unfinished
pub struct Rules { gear: GearThresholds, adapt: AdaptThresholds, heaviest_lb, watch_days }
impl Rules { pub fn text(&self, s) -> String }    // the gear lessons' {tokens}
// impl Avex (avex/academy.rs)
pub fn lesson_events(&self) -> Result<Vec<Event>>
pub fn record_lesson(&mut self, id, EventKind, now) -> Result<bool>  // once per kind; finishing also opens
pub fn academy_reads(&self, now, tz) -> Result<AcademyReads>        // ledger, last workout, last dumbbell workout, week's sets per muscle
```

- `CoachChange` gains `lesson_id` (read from the column); `insert_change` writes
  `lesson_for_change(kind)`, so every change the pass makes carries its lesson.
- The 18 Kotlin lessons were ported by script from the Kotlin sources and corrected where Avex RS
  works otherwise (stack plates instead of a bar, no proposals or trust ladder, the five-week
  block, no goal portfolio, Train instead of Home, reps eased instead of 10% lighter, the warm-up
  calculator in plates). Kotlin's `{w:kg|lb}` tokens are the pound figure.

Tests: `academy/tests.rs` (ids, counts, figures, thresholds in the text, For you, course),
`avex/coach/tests.rs` (`every_change_the_pass_writes_carries_its_lesson`,
`a_lesson_is_opened_and_finished_once_and_old_ids_count`,
`the_academy_reads_the_last_dumbbell_workout_and_the_weeks_sets`).

## As built: stage 7, Profile and Settings (2026-12-01)

No migration; `SCHEMA_VERSION` stays 6. Profile reads `session`, `logged_set`, `bodyweight`,
`body_metric`, `photo`, `settings` and `dumbbell` as they are. The photo files live in
`<data>/progress_photos/` (where the import already copies Kotlin's); the rows hold the names.

```rust
// relay_gym::stats (pure; "today" passed in)
pub struct Workout { id, date, volume_lb, sets, records, deload }
pub fn lifetime(&[Workout], today) -> Lifetime          // totals, the last 30 days, this week's
pub fn streak_weeks(&[Date], today) -> Streak            // Kotlin currentStreakWeeks + the best run
pub fn consistency(month, plan: [bool; 7], &[Workout], today, since) -> Month   // Trained/Deload/Missed/Rest/Ahead, planned, hit
pub enum Window { W4, W12, M6, All } ; Window::weeks(today, first) -> Vec<Date>  // Mondays
pub fn measure_of(bodyweight, dumbbell, &[Bout], heaviest_pair) -> Measure  // EstMax | RepsAt(pair) | Reps
pub fn bout_figure(&Bout, Measure) / lift_trend(&[Bout], Measure, weeks) -> LiftTrend
pub fn weekly_volume(&[Workout], weeks) -> Vec<WeekVolume>   // deload weeks marked
pub const MUSCLE_GROUPS; pub fn muscle_bands(&[(MuscleGroup, u32)]) -> Vec<MuscleBand>
pub fn effort(sets) -> Effort ; steady_weeks(&[Option<f64>])   // by reps left 0..4+, unrated, avg RPE
pub fn weight_reading(&[(Date, f64)]) -> Option<WeightReading>  // Kotlin weightReading
pub fn metric_reading(&[(Date, f64)]) -> Option<MetricReading>  // Kotlin windowReading
pub fn outgrown(&[Bout], pair_lb, &GearThresholds) -> Option<Outgrown>  // reps + reps left vs outgrown_reps
pub fn then_and_now(&[Photo]) / gallery_by_month(&[Photo], all)    // Kotlin thenAndNow, galleryByMonth
// impl Avex (avex/profile.rs)
pub fn profile_rows(&self, tz) -> Result<ProfileRows>     // eleven statements, however long the history
pub fn photos(&self, tz) -> Result<Vec<Photo>>
pub fn lift_page(&self, exercise_id, tz, now) -> Result<LiftPage>  // working sets by workout + the coach's next target
pub fn log_body_metric(&mut self, kind, date, value, now) / delete_body_metric(kind, date, now)
pub fn add_photo(&mut self, file_name, taken_at, pose, weight_lb, now) -> Result<i64>
pub fn delete_photo / restore_photo(&mut self, id, now)    // soft, for Undo
pub fn purge_photos(&mut self, before) -> Result<Vec<String>>  // rows deleted before `before` go; the app deletes the files
pub fn profile_settings(&self, now) -> Result<ProfileSettings>
pub fn set_profile(&mut self, &SettingEdit, now) -> Result<()>  // validated, refusals in words
pub fn move_days(&mut self, [bool; 7], now)                // keep the program, move its days
pub fn rebuild_program(&mut self, days, goal, experience, session_minutes, seed, now) -> Result<i64>
```

- **One batch.** `profile_rows` runs a fixed eleven statements (the name, the first program's
  date, the schedule, the workouts, every working set with its workout, weights, metrics, photos,
  and the gear's three) and every lens and window is worked out from it; a lens or window change
  reads nothing. `lift_page` is its own fixed count (the lift's sets, the gear, the program and the
  day's targets). Both are held by `statements` tests at two history sizes.
- **Working sets** leave out warm-ups, timed holds and assisted sets, as the e1rm contract does.
- **Body metrics**: `METRICS` kinds and bounds (`body_fat` 2–70 %, `lean_mass` 40–400 lb, and
  Kotlin's `waist`, `chest`, `arms`, `thighs`, `hips` in centimetres, 5–300). One per kind and date,
  uid `<kind>:<date>` as the import names them; a delete is soft and Undo logs the value again.
- **Photos**: `add_photo` takes a plain file name already in the folder (no `/`, `\`, or leading
  `.`), a pose of `FRONT`, `SIDE`, `BACK` or empty, uid `ph:<file>`. Undo is `restore_photo`; the
  app calls `purge_photos(now − 1 day)` when it comes to the front and deletes those files.
- **Settings** (`SettingEdit`): `user_name` (1–40 letters), `cardio_weekly_target_min` (10–1,500,
  or none for 150), `user_age_years` (13–100, or none), `max_hr_override` (120–230, or none),
  `rest_compound_seconds` and `rest_isolation_seconds` (30–600 in 15 s steps),
  `rest_timer_alert_enabled`, `effort_prompt` (`last`, `every`, `off`), the warm-up
  (`warmup_disabled_until_ms` = 0, or year 9999 for off). A cleared number deletes its row.
  `avex_rs.imported` = `<ms>|<workouts>` is written by the app after an import.
- **The program** from Settings: `move_days` refuses a count unlike the program's; `rebuild_program`
  keeps the active program's other inputs and preferences (its lifts passed as `recent`), saves a
  new active program (the old one stays, inactive), and writes the schedule. History is untouched.
- **A body part left out** (`avex/skip.rs`, `set_skip(part, No | Week | Always, now, tz)`, read by
  `skips()` and `ProfileSettings::skips`). Both lengths plan the same week (`plan_with`): the
  generator's with the part's muscles in `skip_muscles` and `adapt` on, which is new in Avex RS
  and off in Kotlin's port (`GenerationParams::adapt`, the key `adapt` in the `params` JSON, read
  as false when absent, so no migration and nothing new on the wire; `splits::adapt`). With it a
  day left under five lifts takes one more lift for a muscle it trains, and a week without the
  legs keeps two lower-back slots (`MuscleSlot::lower_back`, filled from
  `library::LOWER_BACK_IDS`: the hinge then the extension, on back days that are not back to
  back, never dropped by the cap or the session's length; none with a lower-back problem area)
  and two core slots, each in the place of a day's second arm lift. Those lifts keep their
  library muscle in every stored row; `GenerationParams::leaves_out`, `swap_pool` and `trains`
  are what know the hinge is there for the lower back. `Week` saves that week as a variant
  and records what it replaced in four synced settings: `skip_from_program` (uid),
  `skip_from_schedule`, `skip_week_parts` ("legs,core") and `skip_week_until` (ms, next Monday).
  `restore_week_skip` (the weekly pass and `front`, after the deload's restore) reactivates that
  program and schedule once the week is over; it waits while a deload served over the variant
  runs or a workout is open. `Always` writes the part's muscles into the program's
  `skip_muscles`. Either way, when the generator's week keeps the same days the program's days are
  edited (`edited`: the part's lifts off, the generator's lifts in for a muscle that came back
  or while the day is shorter than the generator's, a lift off a muscle the day lost one of
  while it is longer; every other slot keeps its key, sets, reps and lock), otherwise the
  generator's week is saved on the same weekdays. `Always` asked again on a plan stored with
  `adapt` off re-plans it the same way, following the generator lift for lift. Under a variant `profile_settings` reads the plan that comes
  back, `move_days` is refused, and `rebuild_program` ends the variant first. `plan_since` is kept.

Tests: `stats/tests.rs` (Kotlin's ProfileReadingsTest and BodyweightAuditTest rules, ported, and
the new figures), `avex/profile/tests.rs` (the batch and its statement count, a lift's page,
metrics, photos, every setting and its refusal, the week kept or rebuilt). Not done: a parity run
against the compiled Kotlin (`week/parity.rs`' method) for these rules; the Kotlin ones ported are
short and their tests came with them.

## As built: stage 9, Health Connect and the reminder (2026-12-01)

**Migration 7** (`SCHEMA_VERSION` 7), local only like `wear_command` (no uid, no seq, never synced,
exported or cleared by an import; Health Connect on the phone is where the readings live):

```sql
CREATE TABLE health_reading (date TEXT, kind TEXT,   -- sleep|resting_hr|hrv|steps
    value REAL, at_ms INTEGER, source TEXT DEFAULT 'health_connect', read_at INTEGER,
    PRIMARY KEY (date, kind));
CREATE TABLE health_read (kind TEXT PRIMARY KEY, read_at INTEGER);   -- last read without error
```

A version 6 store opens and upgrades with its rows (`a_version_6_store_upgrades_with_empty_health_tables`).

**Pure rules, no store** (`relay_gym::health`, `relay_gym::reminder`, both without the `avex` feature):
- `health::request(last_read, access, foreground, now, tz) -> Vec<Read>`: nothing unless Health
  Connect is there, a kind is granted and the app is in front; a kind is due when its last read is
  3 hours old or there was none; the first read reaches 45 days back (the fatigue window and the
  month before it), a later one two days before the last; sleep reaches 16 hours further back than
  the first date it replaces; a granted kind past half the interval rides along. `encode_request`
  is the shell's format, `<kind>\t<from_ms>\t<to_ms>` a line.
- `health::parse(text) -> Answer` reads the shell's answer (one record a line, `done`/`fail` per
  kind; a bad line is skipped); `health::rows(answer, tz) -> Rows` turns it into rows: a night
  belongs to the date it ends on (Kotlin's attribution), every session ending that date counted
  together as the union of their spans (a night split in two is one; the phone and the watch
  recording the same night count once), capped at 16 hours; a nap (under 3 hours, ending 10:00 to
  20:00) is left out; resting HR (20 to 240) and HRV (0 to 500 ms) averaged per date; steps are
  Health Connect's own daily aggregate; only dates inside a kind's read are written; a date with
  nothing has no row. Weight: the date's latest, in pounds. Sessions: mapped cardio types only (not
  strength training), 5 minutes or more, the same session from two sources once (the longer).
- `health::snap` makes the coach's `HealthSnap`; `health::watch_week` is Body's seven dates against
  the seven before.
- `reminder::plan(prefs, week, now, tz) -> Vec<Reminder>` (see the README).

**Store** (`avex/health.rs`, `impl Avex`):
- `health_last_read() -> Vec<(Kind, i64)>`, `apply_health(&Rows, now) -> HealthApplied`,
  `health_readings(from_ms, to_ms)`, `watch_week(today, tz)`, `reminder_prefs()`,
  `reminder_week(now, tz)`.
- `apply_health`, one transaction: each daily kind's rows from its first date on are replaced;
  a weigh-in goes into `bodyweight` (uid `bw:<date>`, `source = 'health_connect'`) only on a date
  with no row, and updates only a live `health_connect` row whose figure changed (so a re-read
  writes nothing and takes no seq); a date the owner typed, or deleted, is never touched, and
  `log_body_weight` over a Health Connect row makes it `manual`. A session goes into `cardio`
  under uid `hc:<Health Connect record id>`: a uid already there (live, edited or deleted) is never
  touched again, and a session overlapping a live hand-logged one is not brought in.
- `coach_read` fills `snap.health` from the last 60 days of `health_reading` taken at or before
  `now`: with none, every rule reads exactly as before (`with_no_readings_the_coach_reads_exactly_as_before`,
  `stored_sleep_moves_readiness_and_the_fatigue_table_and_none_changes_nothing`).
- Resting HR and HRV reach the rules as one averaged reading a date, where Kotlin handed every
  sample: the "4 readings" and "5 readings" gates now count days.

**Settings** (Kotlin's keys, kept by the import): `training_reminder_enabled` (off unless "true"),
`training_reminder_hour` (18), `quiet_hours_enabled`, `quiet_hours_start` (22), `quiet_hours_end`
(7); `SettingEdit::Reminder`, `ReminderHour`, `QuietHours`; `ProfileSettings.reminder`. Kotlin's
per-day quiet windows (`quiet_hours_schedule`) are not read: one window for every day.

## As built: stage 8 slice A, the store side of sync (2026-12-01)

The sync itself is `avex/sync.rs`, described in `RS_SYNC.md` ("As built: slice A"). What changed in
the store around it:

- **Migration 8** (`schema::UIDS_FOR_IDS`, `SCHEMA_VERSION` 8): no local id is left in a synced
  value. A deload's `coach_change.undo_data` holds `{"program_uid": …}` (and its redo's
  `{"redo": {"put": {"program_uid": …}}}`, a fourth place the design missed), a `revert`'s `payload`
  the reverted change's uid, `deload_from_program` the program's uid. Existing rows are rewritten in
  place, unstamped; an id naming no row is left as it was. The readers take both shapes (an integer
  is a local id; uids are UUIDs or derived and never parse as one). The import runs the same SQL
  after it fills the store, since a Kotlin backup holds Room's ids.
- **Coach changes take derived uids**: `chg:<week>:<type>:<target_key>:<day_key>`, plus `:<payload>`
  for a `revert` and for `gear_advice`; a second identical call in one week on one copy takes the
  next free `:<n>`.
- **The active program** is `ORDER BY updated_at DESC, uid DESC LIMIT 1` everywhere it is picked
  (`program()`, the undo's running program, and every join that read `p.active = 1`, now
  `p.id = (that query)`), so two active rows after a merge read the same on every copy.
- **Settings**: `Avex::setting` (and the coach's `setting_in`) read an empty value as unset. Clearing
  a synced key (`set_profile`'s age and max heart rate) writes `""`, stamped; a device key's row is
  still deleted. `sync::SYNCED_SETTINGS` and `sync::DEVICE_SETTINGS` (with every `sync.` key) name
  every key; a test scans the store's source for the keys it writes.
- **One snapshot**: the import's copy is now `Avex::snapshot` (`avex-backups/avex-<time>-<n>.db`,
  0700/0600, newest 10 plus each of the last 14 days' first), taken when `holds_anything` (a live
  workout, cardio session or weigh-in; the import's old rule also counted deleted rows).
- `health_reading` and `health_read` stay local: no uid, not in `SYNCED_TABLES`, never synced.

## The design

Everything below comes from files I read in `/home/anthony/dev3/RelayV4/.relay/worktrees/snug-narwhal`, except where a line says "not read" or "from memory". I wrote nothing.

**What I read:**
- `apps/avex/docs/RS_PLAN.md` and `RS_SPEC.md` (§1–10)
- `crates/relay-money/src/ledger.rs` (lines 1–400, 1045–1090) and `sync.rs` (186–520)
- `docs/MONEY.md` "Sync"
- `apps/tally/native/crates/tally-rs/src/model.rs` `Store::open`, `settings_store.rs`, `android.rs` `data_dir`
- `crates/relay-gym`: `lib.rs`, `model.rs`, `export.rs`, the signatures in `store.rs`, and the headers and pub items of the new rule modules
- `docs/GYM.md` (first 60 lines)
- The Room v40 schema JSON, listed table by table: `apps/avex/forge-android/app/schemas/com.forge.app.data.db.ForgeDatabase/40.json`
- Entities `Session`, `LoggedSet`, `LoggedExercise`, `CoachPass`/`CoachDecision`, `TrainingBlock`, `ExerciseCustomization`, `ProgramSlot`, `OverlaySource`, `SessionBreak`, `EffortRating`
- `BackupRepository.kt` (ZIP layout, `exportFullDataJson`, constants), `ExportSetFields.kt`
- `PreferencesDataStore.kt` (the keys), the `ProgressPhoto` class
- Root `CLAUDE.md` invariants

---

## 1. Where it lives

- **Crate and modules.** Everything goes in `crates/relay-gym`, as a new module tree `src/avex/`:
  - `mod.rs`: `Avex` struct, open, migrations, stamps
  - `schema.rs`: the `MIGRATIONS` text
  - `write.rs`
  - `read.rs`
  - `records.rs`: recompute flags via `crate::records`
  - `export_write.rs`
  - `import/mod.rs`, `import/room.rs`, `import/prefs_pb.rs`
- **Feature flag.** Add `avex = ["dep:rusqlite", "dep:uuid"]` in `crates/relay-gym/Cargo.toml`, with `uuid = { workspace = true, optional = true }`, gated by `#[cfg(feature = "avex")] pub mod avex;`.
  - Keep it separate from the existing `store` feature. That one is the old `gym.db` copy, and `relay-core` enables it (`crates/relay-core/Cargo.toml:17`).
  - `relay-bus` takes relay-gym with `default-features = false` (root `Cargo.toml:32`), so it still builds without SQLite.
  - The default features become `["store", "avex"]` so the root `cargo test` covers it.
  - `apps/avex/native/crates/avex-rs` depends on it by path with `features = ["avex"]`, as tally-rs does with relay-money.
- **File on disk:**
  - Phone: `<internal_data_path>/avex.db`. This is the same place Tally RS puts `tally.db` (`tally-rs/src/android.rs:63`, `app.rs:186`).
  - PC, from stage 8: `avex.db` beside the store.
  - Before stage 8 the PC needs no file. The desktop window of Avex RS uses its `--data` dir, as Tally's `desktop.rs::data_dir` does.
- **The old `gym.db` and the gym.\* readings.** They sit beside the new store unchanged until stage 8:
  - Until stage 8, the phone's new store feeds them only through `avex_export.json` (section 7).
  - At stage 8, `Avex::history() -> model::History` (built for the export anyway) becomes the input to `views`, and `gym.db`/`store.rs` is retired.
  - The gym.\* contract never changes, because the views are pure functions of `model::History`.
- **Connection.** One `rusqlite::Connection` owned by `Avex`. The app holds `Mutex<Avex>` on one worker thread.
  - Do **not** copy Tally RS's second connection (`model.rs:93–96` opens the ledger and then a second `Connection`). It breaks the one-connection invariant. Every write Avex RS needs is a method on `Avex`.

## 2. Schema (migration 1)

**Conventions:**
- Every synced table ends with the literal columns shown below, written out in full in each `CREATE TABLE`. This is relay-money migration 2's shape, folded into the first migration.
- Every synced table gets the two seq triggers and the seq index. These are copied from `ledger.rs:82–85` with the table name swapped.
- References are local `INTEGER` ids with **no `FOREIGN KEY` clauses**, as in money. Sync applies rows in table order and skips a row whose reference is missing; cascades are done in code inside the same transaction.
- Times are epoch ms (`INTEGER`). Dates are `TEXT` `YYYY-MM-DD`. Weights are `REAL` pounds.
- Stored enum values are kept exactly as Kotlin writes them. Those are lowercase codes, not constant names: `"normal"`, `"applied"`, `"just-right"`, `"user"`, and unit codes `db|wt|plates|bw` (`library.rs:50`). The exceptions are `TrainingBlock.phase`, which Kotlin stores as `ACCUMULATE|INTENSIFY|PEAK|DELOAD`, and the measurement types, whose spelling I did not read.

```sql
-- appended to every synced table:
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0
CREATE INDEX <t>_seq ON <t> (seq);
CREATE TRIGGER <t>_seq_insert AFTER INSERT ON <t> BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE <t> SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER <t>_seq_update AFTER UPDATE ON <t> WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE <t> SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
```

```sql
CREATE TABLE sync_counter (n INTEGER NOT NULL); INSERT INTO sync_counter (n) VALUES (0);
CREATE TABLE tombstones (tbl TEXT NOT NULL, uid TEXT NOT NULL, updated_at INTEGER NOT NULL, seq INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (tbl, uid));
-- key/value; same shape as money's settings after its migration 2 (+ seq triggers keyed on key)
CREATE TABLE settings (key TEXT PRIMARY KEY, value TEXT NOT NULL, updated_at INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);

-- The generated program. One row per generation; active = 1 on exactly one. Old ones are kept so a
-- deload regenerate or "revert forward" can go back. NEW (Kotlin kept inputs in DataStore).
CREATE TABLE program (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE,
    created_at INTEGER NOT NULL,          -- ms
    seed INTEGER NOT NULL,                -- program_generation_seed
    days_per_week INTEGER NOT NULL, goal TEXT NOT NULL, experience TEXT NOT NULL, emphasis TEXT NOT NULL,
    session_minutes INTEGER,              -- null = "Any"
    deload INTEGER NOT NULL DEFAULT 0,    -- made at 55% for a deload week
    params TEXT NOT NULL,                 -- JSON of generator::GenerationParams + Preferences used (problem areas, priority/skip/light muscles, pinned, avoid, volume_bias, personal_caps, liked, disliked, recent)
    active INTEGER NOT NULL DEFAULT 0,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Room program_day. Kept: position, name, word, accent_hex, archetype. Room's text id becomes day_key.
CREATE TABLE program_day (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, program_id INTEGER NOT NULL,
    day_key TEXT NOT NULL,                -- what session.day_key holds (Kotlin program_day.id)
    position INTEGER NOT NULL, name TEXT NOT NULL, word TEXT NOT NULL, accent_hex TEXT NOT NULL, archetype TEXT NOT NULL,
    weekday INTEGER,                      -- NEW: 1=Mon..7, the day it falls on (from schedule_weekly)
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX program_day_program ON program_day (program_id, position);
-- Room program_slot with program_customization folded in (overrides applied at import).
CREATE TABLE program_slot (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, day_id INTEGER NOT NULL,
    slot_key TEXT NOT NULL,               -- Room program_slot.id; logged_exercise.slot_key points here
    position INTEGER NOT NULL, exercise_id TEXT NOT NULL,   -- library id
    sets INTEGER NOT NULL, reps TEXT NOT NULL,             -- "8-12"
    source TEXT NOT NULL DEFAULT 'coach', -- OverlaySource: 'user' | 'coach'
    locked INTEGER NOT NULL DEFAULT 0,    -- NEW: "keep it" swap; the coach leaves this slot alone
    cue TEXT NOT NULL DEFAULT '',         -- NEW: prescribed technique ("3 second lowering", one side)
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX program_slot_day ON program_slot (day_id, position);
-- Room warmup_routine_item (the day's prep drills).
CREATE TABLE warmup_item (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, day_key TEXT NOT NULL, label TEXT NOT NULL,
    position INTEGER NOT NULL, duration_hint TEXT NOT NULL DEFAULT '',
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);

-- Room session. Active workout = finished_at IS NULL (at most one, enforced in write.rs as Kotlin's
-- SessionDao.getActiveSession does).
CREATE TABLE session (
    id INTEGER PRIMARY KEY,               -- Kotlin id kept on import (export "id")
    uid TEXT NOT NULL UNIQUE,
    day_key TEXT NOT NULL,
    started_at INTEGER NOT NULL, finished_at INTEGER,
    active_seconds INTEGER NOT NULL DEFAULT 0,      -- sum of segments, stamped at finish
    total_volume_lb REAL NOT NULL DEFAULT 0,        -- denormalised at finish (lb x reps)
    pr_count INTEGER NOT NULL DEFAULT 0, set_count INTEGER NOT NULL DEFAULT 0,
    session_type TEXT NOT NULL DEFAULT 'normal',    -- normal|deload|first_back (test/technique dead)
    intensity TEXT NOT NULL DEFAULT 'normal',       -- light|normal|hard
    is_untracked INTEGER NOT NULL DEFAULT 0,
    journal TEXT NOT NULL DEFAULT '',               -- session note
    tags TEXT NOT NULL DEFAULT '',                  -- kept for export; no control in RS
    deload_marked_here INTEGER NOT NULL DEFAULT 0,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX session_started ON session (started_at);
CREATE INDEX session_day_finished ON session (day_key, finished_at);
CREATE INDEX session_active ON session (finished_at) WHERE finished_at IS NULL;
-- Room session_segment (sittings; active_seconds and "Resume later").
CREATE TABLE session_segment (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, session_id INTEGER NOT NULL,
    started_at INTEGER NOT NULL, ended_at INTEGER, last_seen_at INTEGER,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX session_segment_session ON session_segment (session_id);
-- Room logged_exercise.
CREATE TABLE logged_exercise (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, session_id INTEGER NOT NULL,
    exercise_id TEXT NOT NULL,            -- what was performed (library id, or a legacy id from history)
    slot_key TEXT,                        -- Room slot_id: the plan slot, null when not swapped
    name TEXT NOT NULL,                   -- NEW: display name snapshot (export "name"; legacy ids outside the 58)
    unit TEXT NOT NULL,                   -- NEW: db|wt|plates|bw snapshot (Room swapped_unit or library)
    order_index INTEGER NOT NULL,
    difficulty TEXT,                      -- EffortRating code: easy|just-right|hard|brutal
    hit_full_target INTEGER NOT NULL DEFAULT 0,
    was_pr INTEGER NOT NULL DEFAULT 0,    -- recomputed, = any set is_pr
    skipped INTEGER NOT NULL DEFAULT 0, note TEXT NOT NULL DEFAULT '', superset_group TEXT,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX logged_exercise_session ON logged_exercise (session_id, order_index);
CREATE INDEX logged_exercise_lift ON logged_exercise (exercise_id, session_id);
-- Room logged_set.
CREATE TABLE logged_set (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE,  -- uid = the watch's set id, so a resend is a no-op
    logged_exercise_id INTEGER NOT NULL, set_index INTEGER NOT NULL,
    weight_text TEXT NOT NULL,            -- notation in lb ("20", "5 plates", "BW")
    weight_lb REAL,                       -- total lb the rules read; per dumbbell for db; null = bodyweight
    plates REAL,                          -- NEW: plate count as logged, plates unit only
    reps INTEGER NOT NULL,
    rpe REAL,                             -- 6..10 in halves
    to_failure INTEGER NOT NULL DEFAULT 0,
    difficulty_tag TEXT,                  -- easy|hard
    set_type TEXT,                        -- null|warmup|drop|myo|rest_pause|negative|... (history; RS writes null|warmup)
    duration_seconds INTEGER,             -- timed hold
    is_assisted INTEGER NOT NULL DEFAULT 0, is_amrap INTEGER NOT NULL DEFAULT 0, drop_annotation TEXT,
    completed_at INTEGER NOT NULL,
    is_pr INTEGER NOT NULL DEFAULT 0,     -- NEW: recomputed by crate::records::pr_flags
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX logged_set_exercise ON logged_set (logged_exercise_id, set_index);
-- Room rest_event (the rest rule bends toward real rests after 8).
CREATE TABLE rest_event (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, session_id INTEGER NOT NULL, exercise_id TEXT NOT NULL,
    set_index INTEGER NOT NULL, planned_seconds INTEGER NOT NULL, realized_seconds INTEGER NOT NULL,
    ended_by TEXT NOT NULL, seconds_added INTEGER NOT NULL, logged_at INTEGER NOT NULL,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX rest_event_exercise ON rest_event (exercise_id, logged_at);
-- Room session_hr_sample. uid derived 'hr:<session uid>:<at_ms>'.
CREATE TABLE hr_sample (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, session_id INTEGER NOT NULL, at_ms INTEGER NOT NULL, bpm INTEGER NOT NULL,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX hr_sample_session ON hr_sample (session_id, at_ms);

-- The in-progress workout's screen state. LOCAL ONLY: no uid/seq, never synced, cleared at finish.
-- Replaces DataStore rest_timer_end_at / rest_timer_total / rest_timer_paused_remaining.
CREATE TABLE workout_draft (
    session_id INTEGER PRIMARY KEY, open_exercise INTEGER, rest_ends_at INTEGER, rest_total INTEGER,
    rest_paused_remaining INTEGER, warmup_done TEXT NOT NULL DEFAULT '[]', minutes_left INTEGER,
    today_swaps TEXT NOT NULL DEFAULT '{}', updated_at INTEGER NOT NULL);
-- (migration 2 adds finished_early and fit_skipped: see "As built: stage 2 API")

-- Per movement. From exercise_customization + DataStore liked/disliked/pinned sets. uid 'ex:<exercise_id>'.
CREATE TABLE exercise_pref (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, exercise_id TEXT NOT NULL UNIQUE,
    rest_seconds INTEGER,                 -- "always rest this long"; null = rule
    liking TEXT,                          -- 'liked' | 'disliked' | null
    pinned INTEGER NOT NULL DEFAULT 0,    -- generator `pinned`
    pinned_note TEXT NOT NULL DEFAULT '', -- cue in the card header
    note TEXT NOT NULL DEFAULT '',        -- NEW: standing note on the lift
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Gear. NEW. uid 'db:<lb>'. Plate weight and stack size are settings keys.
CREATE TABLE dumbbell (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, weight_lb REAL NOT NULL UNIQUE, pairs INTEGER NOT NULL DEFAULT 1,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);

-- Room bodyweight_entry. uid 'bw:<date>'.
CREATE TABLE bodyweight (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, date TEXT NOT NULL UNIQUE, weight_lb REAL NOT NULL,
    recorded_at INTEGER NOT NULL, note TEXT NOT NULL DEFAULT '', source TEXT NOT NULL DEFAULT 'manual',  -- NEW source: manual|health_connect
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Room body_fat (percent), lean_mass (lb), body_measurement (cm, Kotlin canonical) in one table.
-- uid '<kind>:<date>'. kind = 'body_fat' | 'lean_mass' | measurement type code as Kotlin stores it.
CREATE TABLE body_metric (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, kind TEXT NOT NULL, date TEXT NOT NULL, value REAL NOT NULL,
    recorded_at INTEGER NOT NULL, source TEXT NOT NULL DEFAULT 'manual',
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0, UNIQUE (kind, date));
-- Room checkin_entry. uid 'ci:<date>'.
CREATE TABLE checkin (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, date TEXT NOT NULL UNIQUE,
    sleep_quality INTEGER, soreness INTEGER, stress INTEGER, motivation INTEGER,
    sick INTEGER NOT NULL DEFAULT 0, sore_muscles TEXT NOT NULL DEFAULT '', skipped INTEGER NOT NULL DEFAULT 0, recorded_at INTEGER NOT NULL,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Room rest_day_entry (sick/sore flags the coach reads). uid 'rd:<date>'.
CREATE TABLE rest_day (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, date TEXT NOT NULL UNIQUE, type TEXT NOT NULL, note TEXT NOT NULL DEFAULT '',
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Room injury_restriction, vacation_period: unchanged columns.
CREATE TABLE injury (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, scope TEXT NOT NULL, target_key TEXT NOT NULL, note TEXT NOT NULL DEFAULT '',
    started_at INTEGER NOT NULL, cleared_at INTEGER, updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE TABLE vacation (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, start_date TEXT NOT NULL, end_date TEXT NOT NULL, label TEXT NOT NULL DEFAULT '',
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Room cardio_entry: same columns. distance_km and elevation_m stay Kotlin's canonical metric.
CREATE TABLE cardio (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, date INTEGER NOT NULL,  -- ms
    type TEXT NOT NULL, duration_min INTEGER NOT NULL, distance_km REAL, effort TEXT, rest_reason TEXT, note TEXT,
    interval_count INTEGER, hr_zone TEXT, incline_pct REAL, laps INTEGER, elevation_m REAL, conditions TEXT,
    planned_uid TEXT,                     -- NEW: the planned session it fulfilled (stage 5)
    source TEXT NOT NULL DEFAULT 'manual',-- NEW: manual|health_connect (stage 9)
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX cardio_date ON cardio (date);

-- Room coach_pass. uid 'pass:<week_id>'.
CREATE TABLE coach_pass (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, week_id TEXT NOT NULL UNIQUE, ran_at INTEGER NOT NULL,
    status TEXT NOT NULL, hold_reason TEXT,
    report TEXT,                          -- NEW: the week's report figures as JSON (stage 3 defines the shape)
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Room coach_decision.
CREATE TABLE coach_change (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, week_id TEXT NOT NULL,
    scope TEXT NOT NULL DEFAULT 'week', scope_key TEXT NOT NULL DEFAULT '',
    type TEXT NOT NULL,                   -- deload|swap|rep_shift|weight_nudge|volume_up|volume_down|revert (+ RS: band_up, harder_variant, tempo, gear_advice)
    target_key TEXT NOT NULL, target_name TEXT NOT NULL, day_key TEXT NOT NULL DEFAULT '',
    summary TEXT NOT NULL, reason TEXT NOT NULL,
    evidence TEXT NOT NULL DEFAULT '{}',  -- NEW: the readings behind it, JSON
    payload TEXT, status TEXT NOT NULL,   -- RS writes applied|reverted; history may hold shadow|proposed|skipped
    applied_at INTEGER, watch_until INTEGER,        -- NEW: applied_at + 14 d
    outcome TEXT NOT NULL DEFAULT 'pending',        -- pending|ok|failed|not_followed
    outcome_at INTEGER,                   -- NEW
    undo_data TEXT, undo_expires_at INTEGER, lesson_id TEXT,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX coach_change_week ON coach_change (week_id);
-- Room training_block, focus_goal_id dropped.
CREATE TABLE training_block (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, phase TEXT NOT NULL, week_index INTEGER NOT NULL,
    planned_weeks INTEGER NOT NULL, intent TEXT NOT NULL DEFAULT '', started_at INTEGER NOT NULL, last_advanced_week TEXT NOT NULL DEFAULT '',
    ended_at INTEGER, updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);

-- Progress photos: index rows; the files sit in <data>/photos/. From progress_photos/index.json. uid 'ph:<file_name>'.
CREATE TABLE photo (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, file_name TEXT NOT NULL UNIQUE, taken_at INTEGER NOT NULL,
    title TEXT NOT NULL DEFAULT '', note TEXT NOT NULL DEFAULT '', pose TEXT NOT NULL DEFAULT '', weight_lb REAL,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Room lesson_event (Academy "opened/finished").
CREATE TABLE lesson_event (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, lesson_id TEXT NOT NULL, kind TEXT NOT NULL, at_ms INTEGER NOT NULL,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
```

**Dropped Room columns:**

| Room | Dropped | Why |
|---|---|---|
| `session.draft_id` | yes | Freestyle draft idempotency. Freestyle is gone (§9), and the uid serves. |
| `logged_exercise.swapped_name`, `swapped_unit` | folded into `name`, `unit` | Swaps are inside the pool. Names and units are kept as a snapshot for history. |
| `exercise_customization.swapped_name`, `swapped_unit`, `swapped_exercise_id`, `source` | moved into `program_slot` (`exercise_id`, `source`, `locked`) | A persistent swap is now an edit of the slot. |
| `program_customization` (all) | folded into `program_slot` at import | The day editor is gone. Overlays become plain slot values. |
| `training_block.focus_goal_id` | yes | Hand-set goals are out (§9). |
| `coach_decision` | none | Gains `evidence`, `watch_until`, `outcome_at`. |

**Room tables not carried:**

| Room table | Fate | Why |
|---|---|---|
| `unlocked_trophy`, `trophy_near_miss` | dropped | Trophies are out (§9, settled). |
| `mood_entry` | dropped | Mood at the finish is dead in Kotlin (§9). The export writes `"mood": ""`. |
| `session_break` | dropped | Types water/rest/snack. I found no screen for it in the spec. Not verified as dead: question 7. |
| `suggestion_outcome`, `advice_event` | dropped | Feed `SuggestionCalibrator` (trust ladder) and advice dismissals. The trust ladder goes (§9). advice_event is not verified: question 7. |
| `exercise_goal`, `extended_goal`, `coach_goal`, `coach_project` | dropped | Goals by hand are out, and the coach sets its own targets (plan decision 6). Consequence: the export's `coachGoals` is written as `[]` (question 5). |
| `day_name_override` | dropped | The day editor is out. Default: generated names. |
| `article_event` | dropped | Articles are not in the Academy spec (18 lessons). |
| `wear_command` | migration 6 (stage 4) | Watch command ack log, local only. Transient, nothing to import. |
| `lean_mass` | in `body_metric` | |

**Deferred tables, and why it is safe:**
- Health Connect readings (stage 9): they can be fetched again from Health Connect at any time, so nothing to import. Added as migration 7 (`health_reading`, `health_read`), local only.
- The cardio plan (stage 5): planned sessions are computed from the week (`RS_SPEC` §4, 1.4); only the link is stored (`cardio.planned_uid`).
- `wear_command` (stage 4): added as migration 6.
- Everything else that holds the owner's history is in migration 1, **on purpose**. Once the owner switches at stage 4, a re-import would erase RS-made data, so any old data not imported by then is lost. That includes coach history, blocks, photos and lesson events. Only data that can be rebuilt may wait.

**DataStore keys that become `settings` rows** (key = the Kotlin key, value as text):
- Program inputs: `days_per_week`, `user_goal`, `program_experience`, `program_emphasis`, `program_generation_intent`, `session_minutes`, `program_generation_seed`, `priority_muscles`, `muscle_skip`, `muscle_light`, `problem_areas` (sets stored as JSON arrays)
- Gear: `plate_weight_lb`, plus new keys `stack_plates` and `dumbbell_load_basis`
- Rest and effort: `rest_compound_seconds`, `rest_isolation_seconds`, `effort_prompt`
- Coach and schedule: `deload_week_start_ms`, `block_deload_owed`, `schedule_weekly`, `schedule_mode`, `first_day_monday`, `cardio_weekly_target_min`, `cardio_in_plan`
- Reminders: `training_reminder_enabled`, `training_reminder_hour`, `quiet_hours_*`
- Other: `user_name`, `user_age_years`, `max_hr_override`, `member_since_ms`, `warmup_disabled_until_ms`, `haptic_strength`, `keep_screen_on`, `rest_timer_alert_enabled`

Everything else is dropped: themes, units, locks, Health Connect writes, onboarding, notices, `max_db_weight_lb` (replaced by the `dumbbell` table), `available_equipment`, `frozen_exercise_ids`, custom exercises and cardio types.

## 3. Sync-readiness: relay-money's mechanism, followed as is

What relay-money does, and where I read it:
- **Ids.** Each row has a local `id INTEGER PRIMARY KEY` plus a permanent `uid TEXT NOT NULL UNIQUE`, a v4 UUID from `ledger.rs::new_uid`. References travel as uids and never as local ids (`sync.rs` `Kind::Ref`, `id_of`/`uid_of`).
- **Derived uids.** Rows both devices derive use prefixed uids (`sync.rs::DERIVED`, `is_derived`). I use `ex:`, `db:`, `bw:`, `ci:`, `rd:`, `pass:`, `hr:`, `ph:`, `<kind>:` for natural keys, and `imp:<room table>:<kotlin id>` for imported rows, so a re-import gives the same uids.
- **Stamps.** `updated_at` is ms. A write stamps `MAX(now, MIN(updated_at, 4000000000000000) + 1)` (`ledger.rs::set_setting`; `STAMP_CEILING`, `STAMP_AHEAD_MS`, `stamp_ok`). `repair_stamps` runs on open. Copy all four.
- **Deletes.** A delete is a soft `deleted = 1`, which is a stamped edit. Rows erased outright go to `tombstones` (`tbl`, `uid`, `updated_at`, `seq`).
- **Change log.** There is no log table. One `sync_counter` row, and AFTER INSERT/UPDATE triggers give each changed row `seq = ++n` (`ledger.rs` migration 2, lines 72–135). `cursor()` reads n, and `changed_since` selects `seq > since` (`sync.rs`).
- **Generation.** `settings['sync.generation']` is a UUID, reset by `Ledger::clear` (`ledger.rs:1045–1078`). A stale device is refused (`LedgerError::Stale`).

Avex-specific rules:
- **Every read filters `deleted = 0`.** Deleting a session soft-deletes its exercises, sets, segments, rest events and HR samples in the same transaction, each a stamped change.
- **The import calls the equivalent of `clear`**, which renews the generation. After stage 8 an import therefore makes the server treat the phone as replaced, which is what the plan wants: "an import replaces everything".
- **Where money and Room disagree on ids, I follow money.** Room's autoincrement ids are unsafe across devices; integer ids stay local, and sync uses uids. On import I keep Room's integer ids as the local ids, as `Ledger::import_backup` keeps ids, so the export's `id` stays stable for Relay.
- **What stage 8 adds** is only `src/avex/sync.rs`: the column spec table plus apply/changed_since, a copy of `sync.rs` with Avex's tables. No schema rewrite.
- **`workout_draft` is local and not synced.** The in-progress `session` row does sync. Question 8 covers that.

## 4. Migrations and versioning

- `pub const SCHEMA_VERSION: i64 = 1;` (2 since stage 2 and 3 since stage 2c, each appending one migration) and `const MIGRATIONS: &[&str] = &[ <section 2 text> ];`.
- `migrate()` is copied from `ledger.rs:359–371`:
  - read `user_version`;
  - refuse a newer version with `AvexError::Invalid("avex.db is version N; this build reads up to M")`;
  - run each missing entry plus `pragma user_version = i+1` inside one transaction.
- **Rule for later migrations:**
  - Append only, never edit an entry, and bump `SCHEMA_VERSION`.
  - A new synced table brings its own seq triggers in the same entry.
  - An `ALTER ... ADD COLUMN` needs a default, and existing rows get `seq = 0` so the next sync carries them (`ledger.rs:136–145`).
  - A test opens a file at every earlier version.
- **Trigger SQL is written out literally**, as money does, not generated by a function, so old migration text never changes with the code. A test checks `sqlite_master`: every table in `SYNCED_TABLES` has `<t>_seq_insert`, `<t>_seq_update` and `<t>_seq`.
- **Errors.** Copy `LedgerError` as `AvexError { Sql, Invalid, NotFound, Stale }`.

## 5. One-time import of the Kotlin backup

**Input.** The ZIP holds:
- `database.db`: a VACUUM snapshot, so no WAL (`ZIP_DB_ENTRY`);
- `settings.preferences_pb`: DataStore `forge_settings` (`ZIP_PREFS_ENTRY`);
- `progress_photos/index.json`, `albums.json` and the image files (`PHOTOS_PREFIX`);
- `avatar.jpg` (the avatar entry name comes from `AvatarRepository.FILE_NAME`, which I did not read).

An encrypted backup (`BackupCrypto` magic) is refused with "make an unprotected backup", because backup passwords are out (§9). The workspace has no `zip` crate, so:
- relay-gym takes the parts already unpacked: `pub struct KotlinBackup<'a> { db: &'a Path, prefs: Option<&'a [u8]>, photo_index: Option<&'a [u8]> }`;
- the app crate unpacks the ZIP. Add `zip` to `apps/avex/native` (its own `Cargo.lock`) or use `java.util.zip` in the Java shell. Default: the `zip` crate.

**Reading the Room database.**
- Open it `SQLITE_OPEN_READ_ONLY`.
- Require `user_version == 40` and `room_master_table.identity_hash == '7ab0fc5f63598ee9b2d52bf834388a43'` (from `40.json`). Anything else is refused, naming the version.

**Room table mapping** (Room ids kept as local ids; uid `imp:<table>:<id>` unless a natural key applies):

| Room | → Avex | Notes |
|---|---|---|
| `session` where `finished_at` not null | `session` | An unfinished Kotlin session is dropped and listed in the report. |
| `session_segment`, `rest_event`, `session_hr_sample` | same | |
| `logged_exercise` | `logged_exercise` | `name` = library name, else `swapped_name`, else the display-name table (question 3). `unit` = `swapped_unit`, else the library unit. `slot_id` → `slot_key`. |
| `logged_set` | `logged_set` | See the load rules below. `is_pr` is recomputed. |
| `program_day` + `program_slot` + `program_customization` + `exercise_customization` (swaps) | one active `program`, plus `program_day` and `program_slot` | Overrides applied: `sets_override` (if >0), `rep_range_override`, `removed` → not inserted, a swap → slot `exercise_id`. `source` and `locked` = (`source == 'user'`). |
| `warmup_routine_item` | `warmup_item` | |
| `exercise_customization.rest_timer_override_seconds`, `pinned_note` + DataStore `liked_exercises`, `disliked_exercises`, `pinned_exercises` | `exercise_pref` | |
| `bodyweight_entry` | `bodyweight` | |
| `body_fat`, `lean_mass`, `body_measurement` | `body_metric` | |
| `checkin_entry`, `rest_day_entry`, `injury_restriction`, `vacation_period` | same | |
| `cardio_entry` | `cardio` | |
| `coach_pass`, `coach_decision` | `coach_pass`, `coach_change` | `evidence = '{}'`, `watch_until = applied_at + 14 d` where applied. |
| `training_block` | `training_block` | |
| `lesson_event` | `lesson_event` | |
| `index.json` | `photo` | The app copies the named files. Albums and tags are dropped. |
| DataStore `max_db_weight_lb` | ignored | The `dumbbell` table is seeded `10`, `20` (pairs = 1 each, settled). |

**Recomputed, not copied.**
- `logged_set.is_pr` and `logged_exercise.was_pr`: replay each lift oldest-first through `records::pr_flags`.
- `session.pr_count`, `set_count`, `total_volume_lb`: via `units::session_volume_lb`.
- Estimated max is never stored; it is read through `e1rm`.
- Kotlin's stored totals and PR counts are compared with the recomputed ones and written to the `ImportReport` as mismatches. That comparison is the stage-1 "same session count, volume and records" check.
- Watch for a known discrepancy: `LoggedSet.kt` says warm-ups count toward volume and PRs (GYMAP-46), while GYM.md says Relay's views exclude them. The ported `records`/`units` rule is what decides; the report shows any difference.

**Dumbbell load: one switch.**
- `pub enum DumbbellLoad { PerDumbbell, Pair }` in `ImportOptions { dumbbell_load: DumbbellLoad }`, default `PerDumbbell`, as RS_PLAN open question 2 says.
- The store's canonical meaning is always **one dumbbell**, which matches the `dumbbell` table and `Gear::dumbbells_lb`.
- With `Pair`, every set whose `logged_exercise.unit == "db"` gets `weight_lb / 2`, and `weight_text` is rewritten with `units::trim_decimal`.
- The choice is saved as `settings['dumbbell_load_basis']`, so the report and later code can say which was used.
- Volume stays `weight_lb × reps` as Kotlin computes it. `Pair` therefore halves imported dumbbell volume, and the acceptance comparison is run with `PerDumbbell`.
- Because the import is repeatable, changing the answer means re-importing. No migration is needed.

**Plate-count lifts: store both.**
- `weight_lb` holds total pounds (plates × plate weight). It is what e1rm, records, volume, the export and Relay read, as `units.rs` and Kotlin do today.
- `plates` holds the count logged.
- Why both: the plate weight is an unconfirmed setting (15 lb, RS_PLAN question 1). With the count kept, correcting the plate weight later means one `UPDATE logged_set SET weight_lb = plates * ?`, done in a migration or setting change, instead of a guess.
- On import, `plates = weight_lb / plate_weight_lb`, using DataStore `plate_weight_lb` (default `units::PLATE_LB`). A non-integer result beyond `gear::LOAD_EPS_LB` is listed in the report.

**Repeatable and atomic.**
- `Avex::import_kotlin(&mut self, src: &KotlinBackup, opts: &ImportOptions) -> Result<ImportReport>`.
- It reads and validates everything into memory first; a refusal leaves the store untouched.
- Then, in one transaction, it:
  1. hard-`DELETE`s every table, `workout_draft` and `tombstones` included;
  2. resets the generation (money's `clear`);
  3. inserts everything;
  4. recomputes flags and totals;
  5. commits.
- Before it starts, it copies `avex.db` to `avex-backups/` if the file holds anything (money's `snapshot`, `sync.rs`).
- Running it twice gives identical rows and uids. Photos are copied by the app into a temporary folder and swapped in after commit.

**DataStore decoding.** `import/prefs_pb.rs` is a hand-written reader of about 80 lines for the Preferences protobuf. **This is from memory, not read:**
- `PreferenceMap { map<string, Value> preferences = 1 }`
- `Value` is a oneof: `boolean = 1`, `float = 2`, `integer = 3`, `long = 4`, `string = 5`, `string_set = 6 { repeated string strings = 1 }`, `double = 7`, `bytes = 8`.

The builder should confirm this against `androidx.datastore.preferences` proto sources before trusting it.

**Testing without the real backup.**
- `tests/avex_import.rs` builds a Room v40 file in a temp dir:
  1. `include_str!("../../../apps/avex/forge-android/app/schemas/com.forge.app.data.db.ForgeDatabase/40.json")`;
  2. for each entity, run `createSql` with `${TABLE_NAME}` replaced, plus each index's `createSql`, plus `setupQueries` (`room_master_table` and the identity hash);
  3. `PRAGMA user_version = 40`.
- That is exactly what Room checks. The fixture then inserts a generated history: about 30 sessions over 10 weeks with dumbbell, plates and bodyweight lifts, a swap, a deleted-on-phone gap, cardio, check-ins and coach rows, from a fixed seed with `crate::rng`.
- Kotlin's stored `pr_count`/`total_volume_lb` are filled with hand-computed values, so the comparison is tested.
- The prefs fixture is protobuf bytes built in the test by a tiny encoder.
- An `#[ignore]` test reads `AVEX_BACKUP=/path/to/unzipped` from the environment and prints the `ImportReport`. It is run by hand, and nothing from it is committed.

## 6. API (`impl Avex`)

Every write is **one transaction** (`self.conn.transaction()`), stamps `updated_at` with the money rule, and uses `prepare_cached`.

| Signature | Tables | Stage |
|---|---|---|
| `open(path: &Path) -> Result<Avex>`, `open_in_memory()` | all | 1 |
| `save_program(&mut self, params: &GenerationParams, prefs: &Preferences, seed: i64, days: &[GeneratedDay], now: i64) -> Result<i64>` | program, program_day, program_slot (old program `active = 0`) | 1 |
| `start_workout(&mut self, day_key: &str, now: i64) -> Result<SessionId>`. Returns the open one if any. | session, session_segment, workout_draft | 1 |
| `log_set(&mut self, s: &LogSet) -> Result<Logged>`. `LogSet { session, exercise_id, slot_key: Option<String>, uid: Option<String> /* watch id: resend = no-op */, load: Load /* Lb(f64) \| Plates(f64) \| Bodyweight */, reps, rpe: Option<f64>, to_failure, duration_seconds, assisted: bool, warmup: bool, completed_at }`. `Logged { set_id, is_pr }`. | logged_exercise (created on first set), logged_set; is_pr recomputed for that lift in the session; workout_draft | 1 |
| `edit_set(&mut self, set: i64, e: &SetEdit, now: i64) -> Result<()>` | logged_set, plus PR flags of later sets of that lift; session totals if finished | 1 |
| `delete_set(&mut self, set: i64, now: i64) -> Result<()>` (soft; re-indexes `set_index`) | same | 1 |
| `finish_workout(&mut self, s: SessionId, now: i64) -> Result<FinishSummary>` | session totals, was_pr, hit_full_target, segments closed, workout_draft deleted | 1 |
| `discard_workout(&mut self, s: SessionId, now: i64)` | session and children soft-deleted, draft | 1 |
| `import_kotlin(...)` (section 5) | all | 1 |
| Stage 2 rows: built with the signatures in "As built: stage 2 API", which supersede these. `set_effort(le: i64, r: EffortRating)`, `skip_exercise(le)`, `pause_workout`/`resume_workout(s, now)` (segments) | logged_exercise / session_segment | 2 |
| `swap(&mut self, s: SessionId, slot_key: &str, to: &str, scope: SwapScope /* Today \| EveryWeek */)` | workout_draft.today_swaps; with EveryWeek also program_slot (`source = 'user'`, `locked = 1`) | 2 |
| `save_note(&mut self, target: NoteTarget /* Session \| Exercise(le) \| Pinned(exercise_id) \| Lift(exercise_id) */, text: &str)` | session.journal / logged_exercise.note / exercise_pref | 2 |
| `set_rest(exercise_id, Option<u32>)`, `set_liking(exercise_id, Option<Liking>)`, `log_rest(&RestEvent)` | exercise_pref / rest_event | 2 |
| `log_body_weight(date: Date, lb: f64)` / `delete_body_weight` | bodyweight | 2 (built) |
| `log_checkin(&Checkin)` | checkin | 3 |
| `record_coach_pass(&Pass, changes: &[NewChange], program_edits: &[SlotEdit]) -> Result<Vec<i64>>` | coach_pass, coach_change, program_slot / program, training_block | 3 |
| `undo_coach_change(&mut self, id: i64, now: i64) -> Result<()>` (applies `undo_data`, `status = 'reverted'`) | coach_change, program_slot | 3 |
| `set_outcome(id, outcome, now)` | coach_change | 3 |
| `log_cardio(&CardioEntry) -> Result<i64>`, `edit_cardio`, `delete_cardio` (soft, so Undo = un-delete) | cardio | 5 |
| `add_photo` / `delete_photo` | photo | 7 |
| `add_dumbbells(lb, now)` | dumbbell | 2 (built early, for the Gear page) |

**Reads:**

| Signature | Stage |
|---|---|
| `active_workout(&self) -> Result<Option<ActiveWorkout>>` (session, exercises, sets, draft) | 1 |
| `program(&self) -> Result<Option<Program>>` (active days and slots + params) | 1 |
| `last_session_of(&self, exercise_id: &str, before: Option<SessionId>) -> Result<Option<LiftSession>>` (date + sets) | 1 |
| `lift_sets(&self, exercise_id: &str) -> Result<Vec<(i64 /*started_at*/, LiftSet)>>` (for records and e1rm) | 1 |
| `history(&self) -> Result<model::History>` (feeds the export, later the gym.\* views) | 1 (slice C) |
| `gear(&self) -> Result<Gear>` (dumbbell + settings) | 1 |
| `history_rows(&self, q: &HistoryQuery /* month, filter gym/cardio/prs, text, limit */) -> Result<Vec<HistoryRow>>`, `session(&self, id) -> Result<SessionDetail>` | 2 (built; see "As built: stage 2 API") |
| `day_with_targets(&self, day_key) -> Result<Option<DayView>>`: slots + last session per slot, the coach's targets (`coach::plan_lift`). `day_with_targets_at(day_key, now)` gives "now" for the easing after a break. | 2, 3 (built) |
| `week(&self, from_ms, to_ms) -> Result<WeekView>` | 2 (built) |
| `coach_week(&self, week_id)`, `record()` | 3 |

## 7. The export

- `export_write.rs`: `pub fn write(h: &model::History, exported_at: &str, app_version: &str) -> String`. It writes the keys of `BackupRepository.exportFullDataJson` and `ExportSetFields.kt` exactly:
  - top level: `exportVersion: 1`, `exportedAt`, `appVersion`;
  - `settings`: `useKg: false`, `weightUnit: "lb"`, `userGoal`, `userName`, `daysPerWeek`, `firstDayMonday`;
  - each session: `id`, `dayKey`, `startedAt`, `finishedAt` (0 if none), `activeSeconds`, `totalVolumeLb`, `prCount`, `setCount`, `sessionType`, `intensity`, `isUntracked`, `tags`, `journal`, `mood: ""`, `segments: [{startedAt, durationSec}]`, `exercises`;
  - each exercise: `exerciseId`, `name`, `swappedName: ""`, `orderIndex`, `difficulty`, `skipped`, `note`, `wasPr`, `hitFullTarget`, optional `supersetGroup`, `sets`;
  - each set: `weightText`, optional `weightLb`, `reps`, optional `rpe`, `completedAt`, `difficultyTag`, `durationSeconds` (0), `isAssisted`, `isAmrap`, `toFailure`, `setType`, `dropAnnotation`;
  - `cardio` per `exportCardioFields` (nullables omitted);
  - `coachGoals: []`.
- Build it with `serde_json::Map`, which is enough at about 12 MB per GYM.md.
- `Avex::history()` produces `model::History` from finished, non-deleted sessions. It runs one query per table, grouped in Rust (no N+1, as Kotlin's P-01).
- The app writes `avex_export.json.part` and renames it, off the UI thread, after `finish_workout` and after an edit to a finished session.
- **Round-trip test:** fixture store → `history()` → `write` → `relay_gym::export::read` → equals `history()` except `meta.imported_at` and `meta.file`. Also assert that `read` does not refuse the file: it has `settings`, no `periodStart`, no `session`.

## 8. Performance

- **Pragmas,** as `Ledger::open`: `journal_mode = WAL`, `busy_timeout` 5 s, 0600 on the file and its `-wal` and `-shm` (`ledger.rs` `private`). Money sets no `synchronous`; keep the default.
- **One `Avex`, one connection, behind one `Mutex`, owned by a worker thread.** The UI posts commands and reads results, as Tally RS does with `std::thread::spawn` for slow work (`settings_files.rs:151`, `sync.rs:406`).
- **Never on the UI thread:** the import, `history()` with the export write, the photo copy, any `recompute_records` across history, the weekly pass, and sync.
  - `log_set` is one small transaction: one prepared insert plus a PR recompute over the lift's prior sets. That recompute is read through the `logged_exercise_lift` index.
  - Even so, run it on the worker and draw the set optimistically.
- **Indexes per query:**

| Query | Index |
|---|---|
| active workout | `session_active` (partial) |
| a lift's last session and its sets | `logged_exercise_lift` (exercise_id, session_id) → session pk → `logged_set_exercise` |
| one session's page | `logged_exercise_session`, `logged_set_exercise` |
| history by month | `session_started` |
| last time on a day | `session_day_finished` |
| rest bending | `rest_event_exercise` (stage 2's tuning reads the last 200 overall by `logged_at`, a scan of a small table) |
| History search and paging | `session_started` and `cardio_date` for a month; the text match scans the range |
| cardio week | `cardio_date` |
| program | `program_day_program`, `program_slot_day` |
| sync | `<t>_seq` |

- **Statements.** Use `prepare_cached` everywhere. For PR replays over a whole lift, use one query ordered by `started_at, set_index` rather than one per session.

## 9. Build order

| Slice | Files | Proven by |
|---|---|---|
| **A. Store opens** | `crates/relay-gym/Cargo.toml` (feature `avex`, uuid), `src/lib.rs`, `src/avex/{mod.rs,schema.rs}` | Tests: an empty db is at `SCHEMA_VERSION`; a newer version is refused; it reopens from disk; every synced table has both triggers and a seq index; an insert and an update each take the next `seq`; the stamp never goes backwards and saturates; `repair_stamps` fixes a far-future stamp; `cargo build -p relay-bus` still builds without rusqlite in its tree (`cargo tree -p relay-bus -e normal \| grep -c rusqlite` = 0). |
| **B. Logging and records** | `src/avex/{write.rs,read.rs,records.rs}` | `log_set` creates the exercise once; a resent watch uid logs nothing; edit and delete re-index and re-flag; editing an old set changes a later session's PR and `pr_count`; first time on a lift is no PR; bodyweight, timed and assisted sets are never PRs; `finish_workout` totals equal `units::session_volume_lb`; there is one active workout at most; a deleted session hides its children; `last_session_of` skips the current session; a plates load stores both columns. |
| **C. Export** | `src/avex/export_write.rs`, `Avex::history` | Round trip through `export::read`; key-set test against `export.rs`'s `SAMPLE`; untracked kept and flagged; an unfinished session is left out. |
| **D. Import** | `src/avex/import/{mod.rs,room.rs,prefs_pb.rs}`, `tests/avex_import.rs` (Room v40 fixture builder) | Counts and totals match the fixture; Kotlin stored-vs-recomputed mismatches are reported; importing twice gives identical rows and uids; a failure injected mid-insert leaves the earlier store intact; `Pair` halves db loads only; plates derived; customization overrides folded into slots; version 39, a wrong identity hash and an encrypted file are refused; prefs decoding of every value kind; `#[ignore]` real-backup test via `AVEX_BACKUP`. |

Each slice ends green on `cargo test -p relay-gym` and `cargo clippy`.

## 10. Not read, or not decided (each with the default I would use)

1. **The DataStore protobuf layout** is from memory, not read. Default: the layout in section 5; verify against the androidx proto before slice D.
2. **Whether a logged dumbbell load is one dumbbell or the pair** (owner). Default: `PerDumbbell`. It is one switch, and re-import changes it.
3. **Names for exercise ids outside the 58-movement pool** in old history (seed ids like `ua1`, other library ids). I did not read the full `ExerciseLibrary.kt` and `Program.exerciseDisplayName`. Default: generate a static id → name table from the Kotlin library into relay-gym and fall back to `swapped_name`, then the id. Needs your call on the size.
4. **Length and distance units** for measurements (Room `value_cm`) and cardio (`distance_km`) under "pounds only". Default: store metric as Kotlin does, show inches and miles or km per the owner (ask).
5. **Coach goals.** Dropping `coach_goal` makes the export's `coachGoals` empty. I did not check whether Relay's pages show goals (`views.rs` not read). Default: `[]`; keep the table if a Relay page shows them.
6. **How the export reaches the PC before sync.** The Kotlin personal build used `gym.upload`. Default: Avex RS writes the file and calls `gym.upload` when paired, the same as today. Needs the network permission, which the plan allows.
7. **`session_break` and `advice_event`:** I assumed they are not read by kept rules, but did not verify. Default: drop. Restore them before the stage-4 switch if a rule needs them.
8. **Whether an in-progress workout syncs at stage 8.** Default: yes, the session row syncs and `workout_draft` stays local.
9. **Warm-up sets in volume and PRs.** Kotlin's entity says they count; GYM.md's views exclude them. Default: whatever the ported `records`/`units` do; the import report shows the difference.
10. **The `effort_prompt` "how many more" answer:** I did not read where Kotlin stores it (RPE or a separate field). Default: stored as `rpe = 10 − reps_left` with no new column.
11. **Photo files and the avatar:** `AvatarRepository.FILE_NAME` not read. Default: copy the avatar to `<data>/avatar.jpg`, no table.
12. **Plate count and stack size** (owner). Default: `stack_plates` unset, `plate_weight_lb` taken from DataStore.

### Critical files for implementation
- /home/anthony/dev3/RelayV4/.relay/worktrees/snug-narwhal/crates/relay-money/src/ledger.rs (migrations, triggers, stamps, open, clear, generation)
- /home/anthony/dev3/RelayV4/.relay/worktrees/snug-narwhal/crates/relay-money/src/sync.rs (the stage 8 model)
- /home/anthony/dev3/RelayV4/.relay/worktrees/snug-narwhal/apps/avex/forge-android/app/schemas/com.forge.app.data.db.ForgeDatabase/40.json (Room v40: import source and fixture generator)
- /home/anthony/dev3/RelayV4/.relay/worktrees/snug-narwhal/crates/relay-gym/src/export.rs and /home/anthony/dev3/RelayV4/.relay/worktrees/snug-narwhal/apps/avex/forge-android/app/src/main/java/com/forge/app/data/repo/ExportSetFields.kt (the export contract)
- /home/anthony/dev3/RelayV4/.relay/worktrees/snug-narwhal/apps/avex/forge-android/app/src/main/java/com/forge/app/data/repo/BackupRepository.kt (ZIP entries, `exportFullDataJson`)
- /home/anthony/dev3/RelayV4/.relay/worktrees/snug-narwhal/apps/avex/forge-android/app/src/main/java/com/forge/app/data/prefs/PreferencesDataStore.kt (DataStore keys)
- /home/anthony/dev3/RelayV4/.relay/worktrees/snug-narwhal/crates/relay-gym/src/records.rs, units.rs, gear.rs (the rules the store recomputes with)
