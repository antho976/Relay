# Avex RS: sync with the PC and the server

The design of stage 8: the two-way `gym.sync`, the server's copy as the backup, and Relay's Avex
pages reading the live store. Written 2026-12-01 by a design pass over relay-money's sync, the
cloud link and the new store, then reviewed. It is the brief the stage is built from; where the
build finds it wrong, this file is corrected in the same change.

## Review decisions (2026-12-01)

These settle the design's open points (its section 7) until the owner says otherwise.

1. The first sync may push, unlike Tally's: only into a server that holds nothing, and a replace
   only on the owner's explicit choice. `apps/avex/CLAUDE.md` gains this as a promise that is easy
   to break when the stage lands.
2. Heart-rate samples sync, always after every other table, so a first sync shows the history
   before the samples arrive.
3. Photo files do not sync in this stage, only their rows. The Photos page hides a row whose file
   is missing. Said plainly on the Settings section.
4. A row with a natural key (a date, a lift, a week) is matched by uid, then by that key; the newer
   wins and takes its uid.
5. `gym.session.get` ids change at the switch-over. Accepted and documented.
6. Clearing a synced setting writes an empty value; a test walks every reader.
7. The phone enrols through the endpoint Tally RS uses unless the owner's server needs another.
   That, deploying the server image and restarting the PC's engine are the owner's steps: nothing
   outside this repository is changed by an agent.
8. Two phones at once are unsupported; the store still converges.
9. The migration takes the next free number when it is built.
10. A whole pull is never applied while a workout is open.
11. `gym.upload`, `gym.raw` and `gym.db` stay until the owner says the Kotlin personal build is gone.

## As built: slice A, the store side (2026-12-01)

Built in `crates/relay-gym`: `sync_wire.rs` (pure, no feature) and `avex/sync.rs` (behind `avex`),
with migration 8 and the store changes in RS_STORE.md "As built: stage 8 slice A". Slices B to D
are not started: no op, no engine slot, no `relay-remote` change, nothing in the app.

**API.**

```rust
// relay_gym::sync_wire (serde + schemars, no SQLite)
pub struct Change { table: String, uid: String, updated_at: i64, deleted: bool, row: Map<String, Value> }
pub struct Holds { sessions: u32, cardio: u32, last_at: Option<i64> }      // + is_empty()
pub struct SyncOut { cursor, generation, changes, replaced, applied, skipped,
                     more: bool /* left out when false */, holds: Option<Holds> /* left out when None */ }

// relay_gym::avex::sync
impl Avex {
    pub fn sync_page(&mut self, device: &str, replace: bool, since: i64, generation: Option<&str>,
                     changes: &[Change], limit: Option<usize>, now: i64) -> Result<SyncOut>;
    pub fn apply_changes(&mut self, changes: &[Change], replace: bool, settle: bool, now: i64) -> Result<Applied>;
    pub fn changes_since(&self, since: i64, limit: Option<usize>) -> Result<(Vec<Change>, Option<i64>)>;
    pub fn holds_anything(&self) -> Result<bool>;
    pub fn holds(&self) -> Result<Holds>;
    pub fn snapshot(&self) -> Result<Option<PathBuf>>;
    pub fn synced_devices(&self) -> Result<Vec<(String, String)>>;
}
pub struct Applied { applied, skipped, mark: i64, settled: Settled }
pub struct Settled { finished: Vec<String>, deactivated: Vec<String>, lifts: usize }
pub const SNAPSHOTS_KEPT, SNAPSHOT_DAYS, NEVER_TRAVEL, SYNCED_SETTINGS, DEVICE_SETTINGS, DEVICE_PREFIXES, DERIVED;
pub fn is_synced_setting, is_device_setting, is_derived, order, tables, device_ok;
```

`sync_page` is the server's and the PC's (the op in slice B). `apply_changes` is the phone's own
apply of an answer, or of a whole store's pages with `replace` (snapshot first, quiet clear, derived
tombstones kept), and is where `settle` runs. `changes_since` is the phone's collect. `Applied::mark`
is the store's cursor after the changes went in and before `settle` wrote: a phone keeps it as
"sent or received up to here", so what `settle` stamped is sent next time.

**Spec.** Columns travel under their SQL names (money's travel in camelCase, for Kotlin; Avex has no
Kotlin peer); a reference under the name of what it points at: `program_day.program`,
`program_slot.day`, `session_segment.session`, `logged_exercise.session`, `logged_set.exercise`,
`rest_event.session`, `hr_sample.session`. Apply order: program, program_day, program_slot,
warmup_item, session, session_segment, logged_exercise, logged_set, rest_event, exercise_pref,
dumbbell, bodyweight, body_metric, checkin, rest_day, injury, vacation, cardio, coach_pass,
coach_change, training_block, photo, lesson_event, hr_sample (last, decision 2); settings before
all. Never travel: `id`, `uid`, `updated_at`, `deleted`, `seq` (the uid, stamp and delete travel in
the envelope). Kinds: money's less `OptRef` and `TextOrEmpty` (unused here), plus `Real` and
`OptReal`. Tests: the spec's tables equal `SYNCED_TABLES`; every column of every synced table is in
the spec or `NEVER_TRAVEL`; a reference points at a table applied earlier; every UNIQUE index but
the uid is a natural key the apply knows. `health_reading` and `health_read` (migration 7) are
local: no uid, never synced.

**Natural keys** (`exercise_pref.exercise_id`, `dumbbell.weight_lb`, `bodyweight.date`,
`body_metric(kind, date)`, `checkin.date`, `rest_day.date`, `coach_pass.week_id`, `photo.file_name`):
after the uid's own newest-wins check, another row holding the incoming row's key is compared: a
live one loses when `(updated_at, uid)` of the incoming is greater (the uid breaks a tie of stamps),
a soft-deleted one when the incoming stamp is at least its own (so a row adopted elsewhere lands
even when the old uid's tombstone arrived first). The loser is deleted outright and tombstoned at
the incoming stamp; the incoming row is then written under its own uid. This is the design's
"overwrites, adopts the incoming uid, tombstones the old one", done as delete and insert: the
tables have no children, so the local id does not matter. Deletes match by uid only, as money's.

**Settings.** `SYNCED_SETTINGS`: the program's inputs (`days_per_week`, `user_goal`,
`program_experience`, `program_emphasis`, `program_generation_intent`, `session_minutes`,
`program_generation_seed`, `priority_muscles`, `muscle_skip`, `muscle_light`, `problem_areas`),
gear (`plate_weight_lb`, `stack_plates`, `dumbbell_load_basis`), `rest_compound_seconds`,
`rest_isolation_seconds`, `effort_prompt`, `schedule_weekly`, `schedule_mode`, `first_day_monday`,
`cardio_weekly_target_min`, `cardio_in_plan`, `user_name`, `user_age_years`, `max_hr_override`,
`member_since_ms`, `warmup_disabled_until_ms`, `deload_week_start_ms`, `block_deload_owed`,
`deload_applied_at`, `deload_from_program`, `gear_advice_quiet_until`. `DEVICE_SETTINGS`:
`today_day`, `time_zone`, `swap_dislike_prompt`, `rest_timer_alert_enabled`, `haptic_strength`,
`keep_screen_on`, `training_reminder_enabled`, `training_reminder_hour`, `quiet_hours_enabled`,
`quiet_hours_start`, `quiet_hours_end`, `quiet_hours_schedule`, `avex_rs.imported`, and every key
under `sync.`. Decision 6 is built in the reader, not in each caller: `Avex::setting` reads `""` as
unset, and a test reads seventeen of the store's reads with each synced key absent and then empty
and finds them equal. A test scans the crate's source for every key a `set_setting`, `set_setting_in`
or `set_in` writes, plus the import's `KEPT_SETTINGS` and `dumbbell_load_basis`, and fails on one in
neither list or in both.

**Departures from the design, and from relay-money, with why.**

1. *The clock.* `sync_page` and `apply_changes` take `now: i64` (ms) from the caller, as every write
   in this store does; money reads its own clock and takes `now: &str` for the device record.
   `sync.device.<name>` holds the ms as text, and `synced_devices` sorts by it as a number.
2. *Validation in the store.* A device name of 1 to 64 printable characters and `limit: Some(0)` are
   refused by `sync_page` with `Invalid` (money's handler checks the name; money's page clamps 0 to
   1), so slice B cannot forget them.
3. *`settle` is not a flag on `sync_page`.* The server and PC never settle, so the flag lives on the
   phone's own `apply_changes`. `settle` also writes the totals of a workout it finishes and drops
   that workout's draft. When two phones settle the same thing they stamp it at their own times,
   so a third round can be needed before both agree (the test shows it).
4. *A fourth local id.* A deload's undo kept the running program's id in its redo (`redo.put.program`);
   it is a uid now too.
5. *The derived change uid* is `chg:<week>:<type>:<target>:<day>` plus `:<payload>` for a `revert`
   (two put-backs of one lift in a week differ only by what they revert) and `gear_advice`; a local
   repeat takes `:<n>`, so a local insert can never fail on the uid.
6. *Answers in apply order.* A whole answer is sorted by `order` too (money's sends tombstones after
   every row); within a table rows still come before its tombstones.
7. *Heart-rate samples last* holds within any one apply and any one answer. A paged answer goes in
   the server's numbering, so a sample can arrive in an early page; the pages are applied together,
   so the phone still shows them with the history. The phone's own push (slice D) keeps
   `changes_since`'s order when it cuts batches, which puts the samples in the last ones.
8. *Import snapshot.* The import now uses the shared `snapshot` and its names and retention; its
   "holds anything" is live rows only (it counted deleted ones). The import test reads the copy by
   listing the folder.
9. *`holds`* counts live sessions, open or finished, and live cardio; `last_at` is the latest session
   start or cardio date.
10. Migration 8's rewrite is unstamped: no copy synced before it.

**Not built or not certain.**

- `settle` replays the lifts that a touched set, logged exercise or session holds now. A logged
  exercise whose lift changed on the other copy leaves the old lift's flags unreplayed until its
  next write.
- Two open `training_block` rows after a merge (`ended_at IS NULL`) are not settled; `block()` reads
  the highest local id. Two phones at once is unsupported (decision 8).
- The rule "a whole pull is never applied while a workout is open" (decision 10) is the app's to
  keep; `apply_changes(replace: true)` does not check it.
- `hr_sample` volume on the owner's store was not measured (section 3's step).

**Tests.** `avex/sync/tests.rs` (22) with stores syncing through `sync_page` in-process, paged at 7:
the spec; first push into an empty server (with the probe); whole pull into an empty phone; edits on
both sides converge, newer winning; deletes travel and an older edit stays out; a resent batch is a
no-op; stale generation and never-given cursor; paging reassembles exactly once; a replace snapshots
first (0600/0700, retention) and a failed snapshot refuses it; a derived row's tombstone survives a
replace; a deload's undo on the other copy; a revert's reference on the other copy; the same coach
calls on two phones collide; natural-key collisions (an imported weigh-in against a typed one, a
dumbbell, a body metric) end as one row; per-device settings never leave; every written key is
listed; an empty synced setting reads as unset; stamps far ahead or below zero are skipped and
counted; `settle` over two open workouts, two active programs and a set that changes a record; a
version 7 file with a deload and a revert upgrades; the active program by stamp then uid; and the
property: forty generated edit sequences on two phones, synced both ways twice, end equal to each
other and the server. `tests/avex_sync.rs` (1): an import on the phone, the owner's replace of the
server, and the PC taking it whole. `sync_wire` (1): the JSON shape. Every earlier schema version
opening is the existing `avex/mod.rs` tests (1 to 6) plus the version 7 one here.

## As built: slice B, the bus and the engine (2026-12-01)

- **The op** `gym.sync` (`crates/relay-bus/src/ops/gym.rs`): `GymSyncIn { device, replace?, since,
  generation?, changes: [GymChange], limit? }` → `GymSyncOut` (`relay_gym::sync_wire`), declared as
  `money.sync`: `OpMeta::mutation(Scope::Global, 12, …).actors(Actors::UserOnly).emits(&["gym.changed"])`.
  Errors `gym.sync_stale` (conflict) and `gym.invalid`. `schema/bus.v1.json` regenerated with
  `cargo run -p relay-bus --example dump_schema`. relay-bus still builds relay-gym without features.
- **The engine:** `engine.avex`, a `Mutex<Option<Avex>>` opened on first use as money's ledger
  (`crate::gym::avex`), `avex.db` beside the store, in memory when the store is. relay-core now
  enables relay-gym's `avex` feature.
- **The handler** is `register_staged`: `prepare` logs out-of-range stamps, runs `sync_page` under
  `avex.db`'s mutex only (validation, the snapshot before a replace and the stale check are
  `sync_page`'s own), then drops the cached reading source; `finish` emits `gym.changed {synced,
  applied}` when `applied > 0 || replaced`. Nothing runs under the store's mutex but the emit.
- **The readings:** `crate::gym::live` decides (a `sync.device.*` row and a finished workout in
  `avex.db`, else `gym.db`), caches the answer on the `Shelf` and is reset by every `gym.sync`.
  `Imported` from `avex.db`: `exported_at` = `imported_at` = the newest device's sync time as RFC 3339
  (not the phone's local time the export wrote), `file = "avex.db"`, `app_version = ""`.
- **Ops lists:** `gym.sync` in `PHONE_OPS` and `CLOUD_OPS`, and in the cloud door's allowed test.
- **Tests** (`crates/relay-core/tests/gym.rs`, 5 new): a first push after a probe, the readings
  staying on `gym.db` until a finished workout arrives and then switching, a resend a no-op, an
  upload afterwards harmless, a stale generation; paging and the refused `limit: 0` and blank name;
  a replace on a disk store keeping one copy in `avex-backups/`; an agent refused; and every reading
  (`gym.summary`, `gym.sessions`, `gym.session.get`, `gym.lifts`, `gym.lift.get`, `gym.cardio`,
  two `gym.series`) equal from an export of a store and from that store synced, ids and `imported`
  aside.
- **Not built:** the cloud link (slice C), the app (slice D). The decision is not cached across a
  restart; the first read after one builds the history again.

## As built: slice C, the cloud link (2026-12-01)

All in `crates/relay-remote/src/cloud.rs` (docs/CLOUD.md, "Avex RS's store"), plus `relay cloud
accept --gym` in `crates/relay-cli/src/cloud.rs`. relay-remote now depends on relay-gym (with
`avex`, for `sync_wire` and the apply `order`); relay-core already built it that way, so the build
gains no crate and `Cargo.lock` one line.

- **`merge_gym`** is a copy of `merge_money` and its helpers (`send_noting` → `gym_send`,
  `side_of` → `gym_side`, `generation_of` → `gym_holds`, `from_cloud` → `gym_from_cloud`,
  `replace` → `gym_replace`), over `gym.sync` and `gym.sync_stale`. Money's functions are
  unchanged. Differences: the PC never replaces the cloud by itself (a stale PC takes the cloud's,
  through the same hold); no sweep check; no `landed` resume (a cut replace runs again whole);
  no `bus.schema` fallback for `limit`.
- **`Link`** gains `gym_pc`, `gym_cloud` (`Side`, `#[serde(default)]`), `gym_replacing`
  (`Option<Whole>`) and `gym_held` (`Option<Held>`, its rows counting workouts plus cardio
  sessions). A `cloud.json` from before loads (tested from a file on disk). `Report` gains
  `gym_replaced_by`.
- **The hold:** a replace from the cloud (the cloud stale, or the PC stale) is held when the PC's
  probe counts some workouts and cardio sessions and the cloud's probe under half as many.
  Rounds then fail with `cloud.gym_replace_held` until `relay cloud accept cloud --gym` or
  `relay cloud accept pc --gym` (written by `decide_gym`, carried out by the next round). An agent
  session is refused, as for every `accept`.
- **The switch in `round()`:** `gym_round` merges when the link has a gym generation, a marker or
  a hold, or the cloud's probe holds a workout or cardio session; otherwise `fetch_gym` exactly as
  before (also for a cloud engine answering `bus.unknown_op` or `remote.op`). This departs from
  "the PC's `avex.db` is live": the PC is not probed before the switch, because each `gym.sync`
  on the PC drops its cached history. The PC's store can only be filled by a sync anyway (a phone
  paired straight to the PC is the one case not seen here).
- **`wakes`** now skips a `gym.changed` whose `synced` is the link's own name, as for money.

**Tests:** `cloud.rs` (2 new): an old `cloud.json` from disk; the link's own `gym.changed` wakes
nothing. `tests/remote.rs` (1 new, two real engines behind a real rendezvous):
`the_link_carries_avex_rs_store_from_the_cloud_copy_to_the_pc`. The existing
`a_cloud_copy_takes_the_phones_data_and_the_pc_link_brings_it_home` is the old export path for a
cloud holding no live store, unchanged; money's cloud tests are unchanged.

**Not built:** the app (slice D). The PC is not probed for its own store before the switch (above).

**The owner's steps, in order, before the phone syncs for real** (none is done by an agent):

1. Merge this stage into Relay and install the new `relay` on the PC; restart `relay serve
   --remote` (or Relay) so the cloud link runs the new round. Until the cloud has an Avex RS
   store, nothing changes: the export keeps coming home.
2. Build and deploy the server's image (antho976/antho-s-bot, `deploy/relay/`) with this Relay,
   so the cloud engine knows `gym.sync` and has it in `CLOUD_OPS`. Nothing in that repository needs
   changing for the link; an older cloud engine just keeps the PC on the export path.
3. Confirm the bot's enrol endpoint takes Avex RS (`/api/tally`, or a new `/api/avex` there), then
   in Avex RS (slice D): Settings → Connect, tap Allow on Discord, and answer the first-sync
   question if both copies hold data.
4. If `relay cloud status` shows a held Avex store: `relay cloud accept cloud --gym` to take the
   cloud's, or `relay cloud accept pc --gym` to keep this PC's. Typed by the owner, in a terminal
   that is not an agent's.
5. Later, once the Kotlin `personal` build is uninstalled: say so, to retire `gym.upload` and
   `gym.raw`.

## As built: slice D, the app (2026-12-01)

All in `apps/avex/native` (README "Sync with the owner's server"); `crates/relay-gym` unchanged
(the store needed nothing more), so RS_STORE.md is unchanged. New files `sync_wire.rs`,
`sync_net.rs`, `sync_store.rs`, `sync.rs`, `flows_sync.rs`; changes in `store.rs` (the `Job::Sync`
door, `Cmd::writes`, `Reply::Synced`, photo rows without a file left out of Profile's reads),
`app.rs` (`App::with_sync`, the triggers, the coach after the sync), `settings.rs` (the section),
`photos.rs` (`present`), `desktop.rs` (`--sync` shots; the real window syncs), `android.rs`, the
manifest (`INTERNET`).

**Copied from Tally RS.** `sync_wire.rs` unchanged but for `AVEX_SERVER` (Tally's
`TALLY_SERVER`) and words; `api()` is still `/api/tally` and `hello` still expects the bot's
`service: "tally-cloud"`. `sync_net.rs` unchanged in mechanism (the traits `Dial`, `Lines`, `Http`,
`Requester`; `WsDial` over rustls and tungstenite; `UreqHttp`; `connect`, `open`, `pair`, `hello`,
`enroll`, `claim`, `Creds`, `Enrollment`; `Net::real()` refusing everything under `cfg(test)`); the
codes are `avex.*`, the words say Avex RS, `Failure` lives here, and the request to connect sends
`kind: "avex"` (Tally sends `"tally"`). `sync.rs` keeps Tally's connect thread, the key's 0600 file,
the hand-off of a key paired after the activity went away, and its `Connect` states and wording;
it differs in where the store is touched (sync's own thread asks the worker, below), the clock
(the app's, passed in), the triggers (no periodic sync), a doubling retry (30 s to 5 min), and
sync's record (last success, last error, note) kept in the key's file, not the store. The device
name is "Avex RS on <host>" ("on a phone" on Android), not the design's "Avex (<model>)".

**The store side (`sync_store.rs`, on the worker).** `Ask::{Probe, Whole, Merge}`; `SyncIn` has no
`replace`. `ReplaceServer` has private fields and is built in one place, `plan`, from either
`Choice::KeepPhone(KeepPhone)` (a token only `Question::keep_phone` makes, from a question this
module asked) or `sync.replace_pending` equal to the store's generation (written by `mark_import`,
which the app queues after an import confirmed while connected; the import's clear wipes the
other prefs, so this is checked without them). Its first batch is the only payload with
`replace: true`; the rest go as merges under the generation that answer gave. Any answer saying
`replaced` to another payload is refused. Prefs: `sync.server_generation`, `sync.server_cursor`,
`sync.pushed`, `sync.local_generation`, `sync.replace_pending` (device settings, never travel).

**The first-sync table as built** (`decide`, after the probe; "data" on the phone is
`holds_anything`: a workout, cardio session or weigh-in; on the server `holds` non-empty):

| Phone | Server | Built |
|---|---|---|
| data | nothing | merge from 0 with the probe's generation, every row in batches of 1,500, no replace |
| nothing | data | whole, paged at 2,000, applied together with `replace` (snapshot first if it holds anything) |
| nothing | nothing | merge from 0 (the seed rows and settings) |
| data | data | `Question { BothHold, phone, server }`; nothing sent until "Keep this phone's" (one `ReplaceServer`) or "Take your server's" (whole) |

After that: a merge sends `changes_since(pushed)` and asks from the server's cursor. A stale
server (`gym.sync_stale`) with nothing unsent is taken whole (note "Your server's history was
replaced; this phone took it."); with changes unsent, a probe gets the server's counts and the
owner is asked (`Stale`). A whole copy is not applied while a workout is open (the section says
"Your server's copy comes in when this workout is finished."; the finish's sync takes it), nor when
the store moved while it came (`Moved`), nor, when nobody asked, when it holds under half this
phone's workouts and cardio (`Fewer`, a departure: Tally's guard, which the design did not name).
A whole copy keeps this phone's `DEVICE_SETTINGS` through the clear (written back after).

**Marks and `settle`.** Every apply is `apply_changes(…, settle: true)`. `pushed` becomes
`Applied::mark` (so what `settle` stamped goes next time), or the collect's cursor when the store
moved while the sync ran (a watch set: it goes next time), or stays when the server did not take
everything. The server's cursor stays put when a row came stamped more than a day ahead.

**Threads.** The UI's `sync::State` starts sync's thread, which sends `Job::Sync(Plan)` to the
store's worker and waits, talks to the server with no store, then sends `Job::Sync(Apply)` and
waits. Screen and watch jobs queue between them. An apply that changed the store answers the
screen with `Reply::Synced(State)`, writes the export and tells the watch.

**Triggers.** `App::front` (launch and Resume): connected, a sync now and `Cmd::Front` (the coach)
only once it finished or failed; not connected, the coach at once. A finish: a sync 5 s later. An
edit outside a workout (`Cmd::writes`, `Front` included): 5 s after the last; while failing, it
waits for the retry. "Sync now". A sync that leaves rows to send again triggers one 5 s later, but
not while a workout is open. Nothing else; `wake_at` asks for a frame only when one is due.

**Settings, "Your server".** Not connected: "Not connected", the server's host, Connect and "Your
server's bot sends you a message on Discord; tap Allow there. Avex RS never asks by itself.";
connecting: "Reaching your server", "Allow on Discord · 7F3A" with "Your bot sent you a message.
Tap Allow if it shows 7F3A.", "Connecting", "Your server declined this phone", "The request ran
out"; connected: "Connected to <host>" (or "Syncing", "Waiting for your answer"), "<host> · Last
synced 3 min ago" / "Not synced yet", one problem line ("Your server can't be reached; your
workouts are safe on this phone and go when it's back.", the whole-copy wait, a note), the question
(its title, "This phone: 412 workouts · 30 cardio sessions · last 30 Nov 2026", "Your server: …",
"Nothing is sent until you choose.", Keep this phone's / Take your server's each with a line on
what it does), Sync now and Disconnect (behind a confirm: "This phone stops syncing and forgets
where it stood. Your workouts stay on this phone, and your server's copy stays as it is."), and
"Photo files stay on this phone and are not part of the copy." The import's confirm adds, while
connected, that the server's copy is replaced at the next sync with a copy kept there.

**Dependencies** (`avex-rs/Cargo.toml`, Tally RS's sync crates at its versions): `tungstenite 0.30`
(handshake only), `rustls 0.23` (ring), `webpki-roots 1`, `ureq 3` (rustls), `sha2 0.11`, `serde 1`,
`serde_json 1` (moved from dev), `getrandom 0.3`, `uuid 1` (v4). The lock gained 33 packages, each
at the version Tally's lock holds (`http` and `sha2` pinned down to Tally's 1.5.0 and 0.11.1).

**Tests** (`flows_sync.rs`, 19, plus the copied `sync_net` (6) and `sync_wire` (6) tests, `sync_store` (2) and
`sync` (2); 208 in the crate): the fake server runs `Avex::sync_page` on a store on disk behind fake `Dial` and
`Http`; no socket is opened, the app's clock is pinned. The source scan (only `plan` builds a
`ReplaceServer`; no other file writes `replace: true`); data into an empty server row for row, the
probe first, no replace, then no frame asked for; an empty phone takes a server's store in pages of
7; both hold, nothing sent, Keep (one replace, one server snapshot, equal) and Take (no replace,
this phone's snapshot, equal); a stale server taken whole with a snapshot here, and asked about
over an unsent edit; the server unreachable (the line, nothing changed, the coach ran, the retry
after 30 s, then it goes); the coach held behind a sync held at the server; a watch set during a
held sync lands once, a sync while resting leaves the rest and the workout, a resent watch command
lands once, no sync per set; a finish syncs 5 s later; a whole copy waits for the open workout; an
import confirmed while connected (by taps) makes exactly one replace and one server snapshot;
per-device settings never leave and synced ones do; Disconnect by taps; Connect by taps (the
request says `kind: "avex"`, the key's file is 0600); an edit's quiet five seconds; between two
phones through the fake, a deload undone on the other copy and two open workouts settled to one;
record flags replayed after an applied set and a stamp two days ahead left out and counted; the
Photos page leaving out a row with no file.

**Never tried:** the owner's server, his bot's `/api/tally` with `kind: "avex"`, Discord, the
rendezvous, TLS to a real host, a phone with sync on it, the desktop window syncing. The snapshot's
file name reads the real clock inside relay-gym (`Avex::snapshot`, slice A), so the server-snapshot
tests do; nothing in this slice does.

**Not built.** The owner's yes is not kept through a failed sync (the next sync asks again). No
address field: the server is the build's (`AVEX_SERVER`, default `https://anthobot.bid`). The
retry and debounce run only while the app draws or is woken; in the background a due sync waits
for the next front.

**The owner's steps to try it for real** (none done by an agent), after slice C's steps 1 and 2:

1. Confirm the bot's `/api/tally/enroll` takes `kind: "avex"` (or change `ENROLL_KIND` and
   rebuild), and that `GET /api/tally` answers `service: "tally-cloud"`.
2. Build and install the debug APK (`tools/build-lib.sh`, then `./gradlew :app:assembleDebug` in
   `native/android`, `adb install -r`), the store already holding the import.
3. Settings, "Your server", Connect; tap Allow on Discord when the bot asks (code shown on both).
4. If the server's copy is empty, the first sync pushes; check `relay cloud status` and Relay's
   Avex pages on the PC. If it says both hold, choose.
5. Log a workout, finish it, wait five seconds, and look for it on the PC.

---

## The design

I only read files; nothing was written. Paths are relative to `/home/anthony/dev3/RelayV4/.relay/worktrees/snug-narwhal`.

## What I read, and what I did not

**Read:**
- **Avex docs:**
  - `apps/avex/docs/RS_PLAN.md`: "The phone is no longer the only copy", "Easy to get wrong", the decisions.
  - `apps/avex/docs/RS_STORE.md`: the review decisions, every "As built" section, section 2 (schema), section 3 (sync-readiness), section 4 (migrations).
- **relay-gym, new store:**
  - `crates/relay-gym/src/avex/mod.rs`: `init`, `repair_stamps`, `cursor`, `generation`, `clear`, `stamp_ok`, `AvexError::Stale`.
  - `crates/relay-gym/src/avex/schema.rs`: `SYNCED_TABLES`, migrations 4 to 6.
  - `crates/relay-gym/src/avex/export_write.rs`: `history`, `history_with_extras`.
  - `crates/relay-gym/src/avex/coach.rs`: `insert_change`, the deload and revert paths, `DELOAD_FROM_PROGRAM`.
- **relay-gym, old side:**
  - `crates/relay-gym/Cargo.toml`.
  - `crates/relay-gym/src/model.rs`: `Meta`.
  - `crates/relay-gym/src/views.rs`: `Summary`, `Imported`.
- **relay-money:**
  - `crates/relay-money/src/sync.rs`, lines 1 to 520 (TABLES, `DERIVED`, `sync_page`, `snapshot`, `apply`, `derived_buried`, `changed_since`).
  - `crates/relay-money/src/views.rs`: `Change`, `SyncOut`.
- **Bus ops and handlers:**
  - `crates/relay-bus/src/ops/gym.rs` (all of it) and `crates/relay-bus/src/ops/money.rs` (`SyncIn`).
  - `crates/relay-core/src/handlers/money.rs`: `ledger()`, the `Sync` handler and its comment on why it is staged.
  - `crates/relay-core/src/handlers/gym.rs` (all of it) and `crates/relay-core/src/gym.rs` (the `Shelf`).
  - `crates/relay-core/src/engine.rs`: `register_unlocked`, `register_staged`.
- **relay-remote:**
  - `crates/relay-remote/src/wire.rs`: `PHONE_OPS`, `CLOUD_OPS` and their tests.
  - `crates/relay-remote/src/cloud.rs`: its outline (`merge_money`, `from_cloud`, `sweeping`, `Held`, `replacing`, `fetch_gym`, `keep_gym`, `round`, `wakes`). I did not read the bodies line by line.
- **Docs:**
  - `docs/MONEY.md` "Sync".
  - `docs/CLOUD.md` lines 1 to 160, plus grep hits after that.
  - `docs/GYM.md` lines 1 to 60.
  - Root `CLAUDE.md` invariants; `apps/tally/CLAUDE.md` "The promise that is easy to break"; `apps/avex/CLAUDE.md` (grep).
- **Tally RS:**
  - `sync_ledger.rs`: header, `Ask`, `SyncIn`, `Answer`, `collect`, `apply` (opening only), `next_ask`, `forget`, and the test that no payload carries `replace`.
  - `sync.rs` and `sync_net.rs`: headers and signatures.
  - `sync_wire.rs`: `normalize`, `api` (`/api/tally`).
  - `tests/sync_guards.rs`: its fake `Server`.
  - The `INTERNET` line in its manifest.
- **The Avex app:**
  - `apps/avex/native/crates/avex-rs/src/store.rs`: header, `Cmd`, the settings keys.
  - The app's `AndroidManifest.xml` permissions (no `INTERNET` today).

**Not read:**
- `RS_SPEC.md` section 8.
- `docs/ANDROID.md`.
- `docs/BUS.md` (I relied on the root CLAUDE.md summary of it).
- The relay-server or bot repository (antho976/antho-s-bot, `deploy/relay/`, the `/api/tally` endpoint). These are not in this repository.
- `views.rs` beyond `Summary` and `Imported`.
- The bodies of `cloud.rs`, `sync.rs` (Tally) and `sync_net.rs` past their signatures.
- Avex's `settings.rs` and `backup.rs` in the app.
- `relay-client` and `relay-cli` call sites of `gym_*`. I found them by grep: `relay-cli/src/mcp.rs`, `relay-client/src/thread_view.rs`, `relay-core/src/threads.rs`, `readings.rs`, `aide/*`. I did not open them.

## 1. The shape

| Copy | File | Writes | Talks to |
|---|---|---|---|
| Phone (Avex RS) | `<app data>/avex.db` | Everything: workouts, the coach's weekly pass, settings | The server's cloud copy only, over the rendezvous `wss://<server>/relay`, as Tally RS does |
| Server (cloud copy, `relay serve --remote --remote-ops cloud`) | `avex.db` beside its `money.db`; snapshots in `avex-backups/` | Nothing but what `gym.sync` applies | The phone (`gym.sync` in `CLOUD_OPS`); the PC's cloud link |
| PC engine | `avex.db` beside `money.db` and `gym.db` (`store.with_file_name("avex.db")`) | Nothing but what `gym.sync` applies | The cloud link (`cloud.rs`) runs `gym.sync` both ways each round, in place of `gym.raw` → `gym.upload` |

- **Same as money:** the server and PC run `Avex::sync_page` (a port of `Ledger::sync_page`) over the same rows. The phone uses the same function locally to collect its changes and apply answers, as `sync_ledger.rs` does with relay-money.
- **Difference 1: the server and PC never write `avex.db`.** There is no coach, no import and no edit op for it. The PC is a reader: Relay's pages and the agent. That keeps every coach rule single-writer and removes most conflict cases (section 2).
- **Difference 2: the phone talks to the server only, not straight to the PC.** Tally RS does the same; the PC gets everything through the cloud link. I still add `gym.sync` to `PHONE_OPS`, mirroring `money.sync`, so a phone paired straight to the PC works. The app will not use that path.

**"The server's copy is the backup", in operations:**
- The file is the server's `avex.db`.
- Every destructive act snapshots it with `VACUUM INTO avex-backups/avex-<ms>-<n>.db` before erasing: a replace, or the link's "accept". Same retention as money: newest 10 plus the first of each of the last 14 days, folder 0700, files 0600. The import already writes to `avex-backups/`, so share the function and rename the import's files to the same pattern.
- **Restoring to a new phone:** install Avex RS, then Settings → Connect, and the owner taps Allow. The first sync sees an empty phone and a server holding data, so it takes the server's store whole (paged). Photo files do not travel, only their rows: that is a known gap, see Risks.
- **Recovering an older copy by hand:** stop the server engine and put the snapshot in place of `avex.db`. The generation then differs from what the PC and phone hold, so the PC's link sees "cloud replaced" (held if it shrinks), and the phone sees `gym.sync_stale` and takes the server's store.

## 2. `crates/relay-gym/src/avex/sync.rs`

### Wire types and the column spec

- **Wire types go in a new pure module, `relay_gym::sync_wire`** (no feature). It holds `Change { table, uid, updated_at, deleted, row }`, the same JSON shape as money's, and `SyncOut`.
- **Why not relay-money's types:** relay-gym must not depend on relay-money (Tally's lock), and relay-bus needs the types without SQL.
- **The spec:** a copy of money's `Kind`/`Col`/`TABLES`. Add `Kind::Real` and `Kind::OptReal`; money has no REAL columns.
- **Columns that never travel, in every table:** `id`, `seq`, `updated_at` and `deleted`. The last two travel as envelope fields, not row fields.

| table (apply order) | references (`Kind::Ref`, by uid) | notes |
|---|---|---|
| program | – | `active` travels; fixed up afterwards (below) |
| program_day | `program` → program_id | `day_key` is text and travels as is |
| program_slot | `day` → day_id | `slot_key`, `exercise_id`, `original_exercise_id` are text and travel as is |
| warmup_item | – | `day_key` is text |
| session | – | `total_volume_lb`, `set_count`, `pr_count` travel (derived; recomputed on the phone, below) |
| session_segment | `session` | |
| logged_exercise | `session` | `slot_key` is text; `was_pr`, `hit_full_target` are derived |
| logged_set | `exercise` → logged_exercise_id | `is_pr` is derived; `uid` is the watch's set id |
| rest_event, hr_sample | `session` | `hr_sample` is the size risk |
| exercise_pref, dumbbell, bodyweight, body_metric, checkin, rest_day, injury, vacation | – | natural-key UNIQUE columns (see below) |
| cardio | – | `planned_uid` is a derived plan key (`plan:<week>:<wd>`), text |
| coach_pass, coach_change, training_block, photo, lesson_event | – | `coach_change.undo_data`, `payload` and `evidence` are JSON or text (see below) |

- **Local-only tables, never synced:** `workout_draft`, `wear_command`, `sync_counter`. A test asserts that `TABLES` equals `SYNCED_TABLES`, so a table added by the Health Connect migration is either listed in both or in neither.

### Local ids hidden in text or JSON

There are three, all from `coach.rs`:

| Where | Today it holds | Fix |
|---|---|---|
| `coach_change.undo_data` for a deload | `{"program": <program id>}` (lines 606, 751, 814) | Store a uid |
| `coach_change.payload` for a revert | the reverted change's local id (line 754, `payload.parse::<i64>()`) | Store a uid |
| setting `deload_from_program` | a program id (line 700) | Store a uid |

- **Decision: change the store to write uids** rather than translate JSON at the wire. Write `{"program_uid": …}`, the change's uid in `payload`, and the program uid in the setting.
- **A migration rewrites existing rows.** That is a new `SCHEMA_VERSION`: the next free number, since the Health Connect stage is likely taking 7.
- **The readers accept both shapes** for one version (an int means a local id).
- **Why this beats translating:** every copy holds the same bytes, and a JSON column needs no special `Kind`.
- **Already safe:** the slot entries of `undo_data` hold slot uids. `evidence` and `report` hold no ids.
- **Where relay-money's mechanism and this schema disagree** (money has no JSON blobs), the schema is changed so money's rule ("references travel as uids") holds unchanged.

### Derived uids and natural keys

- **`DERIVED` for Avex:** `ex:`, `db:`, `bw:`, `ci:`, `rd:`, `pass:`, `hr:`, `ph:`, `imp:`, `plan:`, and each `METRICS` kind followed by `:` (`body_fat:`, `lean_mass:`, `waist:` …).
- **New: coach changes get a derived uid** `chg:<week>:<type>:<target_key>:<day_key>`, so the same decision made twice collides instead of applying twice.
- **Tables with a UNIQUE natural key beside the uid:** `dumbbell.weight_lb`, `bodyweight.date`, `body_metric(kind,date)`, `checkin.date`, `rest_day.date`, `exercise_pref.exercise_id`, `photo.file_name`, `coach_pass.week_id`.
- For these, `apply` matches by uid, then by the natural key, as money's budgets are matched by category. A newer incoming row overwrites, adopts the incoming uid, and tombstones the old one. Otherwise a UNIQUE violation would abort the whole transaction.

### Conflict rule

Newest `updated_at` wins per row, with `stamp_ok`, the `+1` floor and tombstones exactly as money. Where that is wrong for this data:

| Case | Rule |
|---|---|
| An open workout edited on two devices | Cannot happen with one writer. With two phones (a reinstall racing the old one), sets have distinct uids and both survive; session fields are newest-wins. After an apply on the phone, a `settle` step keeps at most one session with `finished_at IS NULL`: the newest `started_at` stays open, and the others are finished at their last set's `completed_at` (a stamped edit). |
| Record flags and totals (`is_pr`, `was_pr`, `pr_count`, `total_volume_lb`, `set_count`, `hit_full_target`) | Never merged meaningfully. They travel so the PC reads what the phone shows. After an apply that touched `logged_set`, `logged_exercise` or `session`, the phone re-runs the existing records replay for the affected `exercise_id`s and rewrites totals of the affected finished sessions, stamped, so they flow back. Server and PC never recompute. |
| Weekly pass in the same week on two devices | Only the phone runs the pass. With two phones: `pass:<week>` is newest-wins, so the later run's report is shown. Changes with the new derived uid collide, so they are not duplicated. Slot edits are newest-wins per slot. Reads must not assume a pass and its changes came from one device (`coach_week` reads changes by `week_id`). Rule as with money's bills: once a phone syncs, the pass runs only after the sync on coming to the front has finished or failed. |
| `program.active` | Newest-wins can leave two active programs. `settle` on the phone keeps the one with the highest `(updated_at, uid)` active and clears the rest (stamped). Reads that pick the active program use `ORDER BY updated_at DESC, uid DESC`, not `id DESC`, so a server or PC reading in that window agrees. Today it is `read.rs:321` and `coach.rs:815`. |
| Settings | An allowlist, `SYNCED_SETTINGS`, as money. |

- **`settle`** runs inside the apply transaction on the phone only, via a flag `settle: bool` on the local apply.

**Settings allowlist:**
- **Synced:** program inputs, gear (`plate_weight_lb`, `stack_plates`, `dumbbell_load_basis`), rest and effort, `schedule_weekly`, `schedule_mode`, `first_day_monday`, `cardio_*`, `user_*`, `max_hr_override`, `member_since_ms`, `warmup_disabled_until_ms`, `deload_week_start_ms`, `block_deload_owed`, `deload_applied_at`, `deload_from_program`, `gear_advice_quiet_until`.
- **Per device, never synced:** `today_day`, `time_zone`, `swap_dislike_prompt`, `rest_timer_alert_enabled`, `haptic_strength`, `keep_screen_on`, `training_reminder_*`, `quiet_hours_*`, `avex_rs.imported`, `sync.*`.
- **Problem with deletions:** money's `changed_since` never emits deleted settings, and Avex's `set_profile` deletes the row for a cleared number. Rule: clearing a synced key writes `""`, and readers treat `""` as unset. I did not check that every reader does: that needs a test.

### Tombstones, the generation and the import's `clear`

- Tombstones and soft deletes work as money's. A cascade delete (a session) soft-deletes its children, each a stamped change, so they travel.
- An import on the phone runs `clear(quietly)`, which renews the phone's generation.

What each side does next:

| Side | What happens |
|---|---|
| Phone | Sees its local generation is not the one it last synced (Tally's `STALE_HERE`). Because the owner confirmed an import while connected, a pref `sync.replace_pending = <new local generation>` was written at the import's confirm. The next sync sends `replace: true` with the whole store, in batches: the first `replace: true`, the rest merges under the answer's generation. Without that pref (an import done before connecting), the first-sync rules below apply. |
| Server | Snapshots, erases, takes the phone's rows, renews its generation. |
| PC (link) | The cloud answers `gym.sync_stale`, so the cloud's store replaces the PC's (snapshot first). It is held as `cloud.replace_held` if the cloud's has fewer than half the PC's sessions plus cardio. The owner runs `relay cloud accept cloud`. |

### First sync: not "only pulls"

Avex is the one with the data on day one: the server holds only the old `gym.db` export copy and no `avex.db`. A pure pull would erase the owner's history. So the first sync starts with a probe: `since: 0`, no generation, no changes, `limit: 1`. The answer carries a new field, `holds: { sessions, cardio, last_at }`, present only for a probe.

| Phone holds | Server holds | Action |
|---|---|---|
| data | nothing | **Merge push**: `replace: false` with the probe's generation, `since: 0`, every phone row in batches. No erase is needed. The server's seed dumbbells (`db:10`, `db:20`, stamp 0) lose to the phone's. |
| nothing | data | Take the server's store whole (Tally's `Ask::Whole`), paged. |
| nothing | nothing | Merge (nothing to send). |
| data | data | Ask the owner, showing both counts and last dates: "Keep this phone's (replaces your server's; a copy is kept there)" or "Take your server's". |

- **`replace: true` is unrepresentable except by construction.** `sync_ledger`'s `SyncIn` has no `replace`. A separate `ReplaceServer` value is the only payload with `replace: true`, and only the confirm dialog or the import's confirm can make one.
- **Tests pin this:** no other path sends `replace`, as Tally's `the_payload_never_carries_replace`.
- **This departs from Tally on purpose:** Tally's server is where the ledger lives; Avex's phone is. The owner's explicit choice is the only way to erase.

### Snapshot before a destructive apply

- **Server and PC:** `Avex::snapshot()` before any `replace` while `holds_anything` (any live session, cardio or bodyweight, as the import's rule). A failed copy refuses the replace with `gym.invalid`, as money.
- **Phone:** taking the server's store whole snapshots `avex.db` first (that rule already exists for the import).

## 3. The ops

```
gym.sync { device: String, replace?: bool, since: i64, generation?: String,
           changes: [GymChange], limit?: u32 }
  -> GymSyncOut { cursor, generation, changes: [GymChange], replaced, applied, skipped,
                  more?: bool, holds?: { sessions: u32, cardio: u32, last_at: Option<i64> } }
```

**The op definition** (`crates/relay-bus/src/ops/gym.rs`):
- `OpMeta::mutation(Scope::Global, 12, …).actors(Actors::UserOnly).emits(&["gym.changed"])`.
- Errors: `gym.sync_stale` (conflict), `gym.invalid`.
- The types come from `relay_gym::sync_wire`; the schema names `GymSyncIn` and `GymSyncOut`.

**Registration: `register_staged`, exactly as money's handler.** `avex.db` has its own mutex (a new `engine.avex` slot, opened beside the store, in memory when the store is). A replace's `VACUUM INTO` and a 2,000-row apply must not hold the store lock. Per the root CLAUDE.md invariant, nothing slow runs under the store mutex. `finish` emits `gym.changed {synced, applied}` when `applied > 0 || replaced`, and drops the cached history (below).

**Idempotency:**
- Resending a batch is a no-op: an equal stamp is ignored.
- Device names are 1 to 64 printable characters, as money.
- `limit: Some(0)` is refused.
- `sync.device.<name>` is recorded.

**Size and paging:**
- Phone batches are 1,500 changes (Tally's `BATCH`); the rendezvous takes 8 MiB per message.
- Answers come in pages of 2,000 with `more`, as `money.sync`; a 15 MiB line is the rendezvous limit.
- A first sync of a few years is roughly 600 sessions, 4,000 exercises, 16,000 sets and 16,000 rest events: about 20 to 40 batches.
- `hr_sample` can be hundreds of thousands of rows. **Default:** sync it. Before building, count the owner's imported store (`SELECT COUNT(*) FROM hr_sample`). If it is over 100,000 rows, the fallback is to keep `hr_sample` out of the first push and send it after, oldest first.

**Ops lists** (`crates/relay-remote/src/wire.rs`):
- Add `"gym.sync"` to `CLOUD_OPS` (needed) and `PHONE_OPS` (parity with `money.sync`). Both lists must stay sorted; tests at lines 444 and 614 check it.
- Add `gym.sync` to the "allowed on cloud" assertion list at line 603.

**Switch-over for `gym.upload`, `gym.raw`, `gym.import`, `gym.reset` and `gym.db`:**
- Keep all of them in this stage.
- The readings serve from `avex.db` once it holds a finished session and a `sync.device.*` row. Until then they serve from `gym.db`. One function, `crate::gym::history(engine)`, decides. A test covers both branches.
- The cloud link stops calling `gym.raw` once the PC's `avex.db` is live.
- Retiring `gym.upload` and `gym.raw` from `CLOUD_OPS`, and deleting `gym.db`, is a later cleanup after the owner confirms the Kotlin `personal` build is uninstalled. A Kotlin upload meanwhile only replaces `gym.db`, which is no longer read, so it is harmless.

**Readings from `avex.db`, with the contract unchanged:**
- The `Shelf` caches `Arc<History>` from `Avex::history()` and rebuilds it lazily after `gym.changed`.
- `views::*` and the `gym.*` ops stay unchanged.

Fields that differ:

| Reading | Field | From `avex.db` |
|---|---|---|
| `gym.summary` | `imported.exported_at` / `imported_at` / `file` / `app_version` | `history()` leaves them empty. Fill them on the PC: `exported_at` and `imported_at` = the last `gym.sync` time (the `sync.device.*` value), `file = "avex.db"`, `app_version = ""`. |
| `gym.summary` | `goals` | Always `[]` (decision 5: goals are out) |
| all | `unit` | Always `lb`: `meta.use_kg` is false, and Avex RS is pounds only |
| `gym.session.get` | `id` | A PC-local id. It differs from the phone's and from the old `gym.db` ids, so an id an agent or thread kept from before the switch-over stops resolving. Accepted; noted in `docs/GYM.md`. |
| `gym.sessions` | `untracked` | Present (`is_untracked`) |
| `gym.cardio` | distance | km, as the export wrote it: unchanged |

## 4. The app side

**Connecting:**
- **Copied** from Tally RS into avex-rs: `sync_wire.rs`, `sync_net.rs` (`Dial`/`Http`/`Requester` traits, `WsDial`, `UreqHttp`, `Creds`, `pair`, `enroll`, `claim`) and the `sync.rs` state machine.
- **Why copy rather than share:** they live inside the `tally-rs` crate, in Tally's own workspace. Extracting them would touch Tally's lock.
- **Renames:** codes become `avex.*` and the device name becomes "Avex (<model>)".
- **Endpoint:** `api()` stays `/api/tally` unless the owner says the bot needs `/api/avex` (owner step).
- **Shared code:** `relay_gym::avex::sync` and `relay_gym::sync_wire`. These replace `sync_ledger.rs`'s use of relay-money: a new `avex-rs/src/sync_store.rs` with `Ask::{Probe, Whole, Merge}` and `ReplaceServer`.
- Avex RS never asks to connect by itself, as Tally.

**When it syncs:**
- On launch and on coming to the front: sync first, then the weekly pass.
- 5 s after a workout is finished.
- After an edit outside a workout, debounced 5 s.
- From "Sync now".
- Never per set during a workout. The open session row goes on finish or on the next front.

**What the owner sees** (Settings, "Your server" section):
- Connected to `<host>`, or Connect.
- "Last synced 3 min ago".
- One line for a problem, in plain words: "Your server can't be reached; your workouts are safe on this phone and go when it's back." "Your server's history was replaced; this phone took it."
- The both-hold question (section 2).
- Disconnect, which forgets the cursor and generation (Tally's `forget`).

**Threads:**
- Network on sync's own thread, as Tally.
- The store worker gets two commands: `Cmd::SyncCollect`, which answers changes, cursor and mark, and `Cmd::SyncApply(Answer)`, which applies, settles and answers the new `State`.
- Watch commands queue behind an apply on the same worker. Merges are small. A whole pull is deferred while a workout is open, and applied pages together as Tally does (the mid-stream reference problem).
- Pending sync state lives in `settings` under `sync.*` keys (local, never synced).

**Permission:** `INTERNET` arrives in `apps/avex/native/android/app/src/main/AndroidManifest.xml` in this stage. The Kotlin `forge-android` main and release builds stay untouched, so the public promise holds there.

**Offline:** everything works. A failed sync leaves the cursor in place, and the next trigger retries with backoff (Tally's).

**Tests,** `avex-rs/tests/sync_guards.rs`, modelled on Tally's, with a fake `Requester` running `Avex::sync_page` in-process:
- No payload carries `replace` except a `ReplaceServer`.
- Phone has data, server empty: merge push, the server ends equal row for row, `replaces == 0`.
- Phone empty, server has data: whole pull equals the server.
- Both hold: nothing is sent until the owner answers.
- An import while connected leads to one replace and a snapshot on the server.
- Server stale: the phone takes it; with unsent changes, it asks.
- Pages with `more` reassemble.
- A deload's `undo_data` round-trips and undo works on the other copy.
- `settle`: two open sessions become one, two active programs become one.
- PR flags are recomputed after an applied set.
- Per-device settings never leave.
- A stamp a day ahead is skipped and counted.
- Plus `sync_net` and `sync_wire` unit tests copied with the code.

## 5. The server

| Change | File |
|---|---|
| Wire types | `crates/relay-gym/src/sync_wire.rs` (new), `lib.rs` (one `pub mod`) |
| Sync engine | `crates/relay-gym/src/avex/sync.rs` (new); `mod.rs` (`snapshot`, `holds_anything`, `synced_devices`); `coach.rs` and `schema.rs` (the uid migration, derived change uids, active-program ordering) |
| Op | `crates/relay-bus/src/ops/gym.rs` (`Sync`); regenerate `schema/bus.v1.json` with whatever test or tool generates it (not checked) |
| Handler | `crates/relay-core/src/handlers/gym.rs` (`register_staged::<Sync>`); `crates/relay-core/src/gym.rs` (the `avex.db` slot, history source switch, cache invalidation); `crates/relay-core/src/engine.rs` (the field) |
| Ops lists | `crates/relay-remote/src/wire.rs` |
| Cloud link | `crates/relay-remote/src/cloud.rs`: see below |
| Docs | `docs/GYM.md`, `docs/CLOUD.md`, `apps/avex/docs/RS_STORE.md` (an "As built: stage 8" section), `apps/avex/CLAUDE.md` (the native build now holds `INTERNET`) |

**The cloud link change:**
- Generalise `merge_money` over a `Book { op, stale_code, counted: fn(&SyncOut) }`, or copy it as `merge_gym`. Default: copy, to leave money's tested path untouched; deduplicate later.
- `Link` gains `gym_pc: Side`, `gym_cloud: Side`, `gym_replacing`, `gym_held`, all `#[serde(default)]` so old `cloud.json` files load.
- `round()` runs `merge_gym` in place of `fetch_gym` once live. The hold rule counts sessions and cardio.
- `relay cloud accept cloud|pc` gains a `--gym` scope, or a separate hold key.

**Owner steps** (not agent steps):
1. Rebuild and deploy the server image (the antho-s-bot container, `deploy/relay/`) so the cloud engine has `gym.sync` in `CLOUD_OPS`.
2. Restart `relay serve --remote` on the PC with the new build.
3. Confirm or add the bot's enrol endpoint for Avex (`/api/tally` or a new `/api/avex`), and tap Allow in Discord when the phone asks.
4. On the phone: Settings → Connect. Answer the first-sync question if both copies hold data.
5. Later: uninstall the Kotlin `personal` build, then approve retiring `gym.upload`.
6. If any hold fires: `relay cloud accept …`. An agent cannot run it.

## 6. Slices

| # | Slice | Files | Tests to run | Others editing? |
|---|---|---|---|---|
| A | Store side: `sync_wire`, `avex/sync.rs` (spec, apply with natural keys, `changed_since`, `sync_page`, `snapshot`, `holds`, settings allowlist, `settle`), the uid migration in `coach.rs`, derived change uids, active-program ordering | `crates/relay-gym/src/{sync_wire.rs, lib.rs, avex/sync.rs, avex/mod.rs, avex/schema.rs, avex/coach.rs, avex/read.rs, avex/profile.rs}` | `cargo test -p relay-gym`; two-store round-trip tests in `avex/sync/tests.rs` | **Yes:** the Health Connect agent is adding a migration in `schema.rs`. Rebase and take the next number. |
| B | Bus and engine: `gym.sync` op, staged handler, the `avex.db` slot, readings switch, `Imported` fill, `wire.rs` lists, schema regeneration | `crates/relay-bus/src/ops/gym.rs`, `crates/relay-core/src/{handlers/gym.rs, gym.rs, engine.rs}`, `crates/relay-remote/src/wire.rs`, `schema/bus.v1.json`, `crates/relay-core/tests/gym.rs` | Root `cargo test` (workspace); relay-key-proxy untouched; Tally's lock untouched (no relay-money change) | **Yes:** relay-bus ops and relay-core handlers are hot files. Keep the diff to the new op, one handler and the shelf. |
| C | Cloud link: `merge_gym`, `Link` fields, hold, accept, `round` switch | `crates/relay-remote/src/cloud.rs`, `crates/relay-cli` (accept flag; path not read), `docs/CLOUD.md`, `crates/relay-remote/tests/remote.rs` | `cargo test -p relay-remote` (extend `a_cloud_copy_takes_the_phones_data…` with an Avex store) | Moderate |
| D | App: copied net/wire, `sync_store.rs`, `sync.rs`, Settings section, worker `Cmd`s, triggers, `INTERNET`, fake-server tests | `apps/avex/native/crates/avex-rs/src/{sync*.rs, store.rs, settings.rs, flows_import.rs, app.rs}`, `android/app/src/main/AndroidManifest.xml` | `cargo test` in `apps/avex/native`; the Android build | **Yes:** the Health Connect agent is in `apps/avex/native` now. Keep the `store.rs` and `settings.rs` edits additive. |

## 7. Risks and what I could not decide (default in brackets)

1. **First sync pushes**, unlike Tally's pull-only promise. [Push only into an empty server; erase only on the owner's explicit choice. Add an "easy to break" line to `apps/avex/CLAUDE.md`.]
2. **`hr_sample` volume** could make the first sync and the PC's history load slow. [Measure on the owner's store first; above 100,000 rows, send it last.]
3. **Photo files are not synced**, so a restored phone has photo rows without images. [Rows sync; the Photos page hides a row whose file is missing. File sync is a later stage.]
4. **Natural-key collisions** (`bw:<date>` vs an `imp:` uid for the same date). [Match by natural key; newer wins and takes its uid. The import's uid scheme for these tables was not verified.]
5. **`gym.session.get` ids change** at switch-over. [Accept; document.]
6. **Settings deletes don't propagate** in money's mechanism. [Write `""`; I have not audited the readers.]
7. **The bot's `/api/tally` endpoint** may name the app or refuse a second device kind; I could not read it. [Reuse it; an owner step to confirm.]
8. **Two phones at once** (old install still running). [Unsupported. `settle` plus derived change uids keep it convergent, not pretty.]
9. **Migration number** will clash with the Health Connect stage landing in parallel. [Take the next free number at build; the test that every earlier version opens catches it.]
10. **`schema/bus.v1.json` regeneration:** I did not find how it is generated. [Find the test that diffs it and follow it.]
11. **The `RS_SPEC.md` section 8 requirements** were not read; they may add triggers or Settings copy. [This design.]
12. **Applying a whole pull blocks the worker**, so watch commands wait. [Never apply a whole pull while a workout is open; merges are small.]

### Critical files for implementation
- `crates/relay-gym/src/avex/sync.rs` (new), with `crates/relay-money/src/sync.rs` as its template
- `crates/relay-gym/src/avex/coach.rs` and `crates/relay-gym/src/avex/schema.rs` (the local ids in `undo_data`, `payload` and `deload_from_program`; the migration)
- `crates/relay-core/src/handlers/gym.rs` and `crates/relay-core/src/gym.rs` (the staged `gym.sync`, the `avex.db` slot, the readings switch)
- `crates/relay-remote/src/cloud.rs` and `crates/relay-remote/src/wire.rs` (`merge_gym`, `CLOUD_OPS`/`PHONE_OPS`)
- `apps/avex/native/crates/avex-rs/src/store.rs`, plus new `sync*.rs` copied from `apps/tally/native/crates/tally-rs/src/sync_ledger.rs`, `sync_net.rs` and `sync_wire.rs`
