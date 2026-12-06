//! The store in the app: one worker thread owns the one [`Avex`] (`avex.db`); the UI thread sends
//! it [`Cmd`]s and takes [`Reply`]s back without ever waiting on it. The worker opens the store,
//! makes the program, writes and reads, and after each command answers with the whole new
//! [`State`] (already worded by [`crate::today`]), then wakes the app's loop ([`crate::wake`]) so
//! a sleeping app draws it at once.
//!
//! Every command carries the UI's "today", the time now and the time zone, so the worker never
//! reads a clock either: shots and tests pin them.

use std::path::PathBuf;
use std::sync::mpsc::{Receiver, Sender, TryRecvError, channel};
use std::sync::{Arc, Mutex, OnceLock};
use std::time::Duration;

use jiff::civil::Date;
use jiff::tz::TimeZone;
use std::collections::HashMap;

use relay_gym::avex::{
    Avex, HistoryCounts, HistoryKind, HistoryQuery, HistoryRow, LiftPoint, LogSet, MonthCount,
    NewRest, NoteTarget, RestEnd, SessionDetail, SetEdit, SwapScope, WarmupOff,
};
use relay_gym::library::MuscleGroup;
use relay_gym::generator::{self, GenerationParams, Preferences};
use relay_gym::rest::RestTimer;

use crate::today::{self, Snapshot, State};

/// Where the worker gets its store.
#[derive(Clone, Debug)]
pub enum Source {
    /// `avex.db` in this folder (made if missing).
    Dir(PathBuf),
    /// An empty store in memory (tests, the first-run shot).
    Memory,
    /// A throwaway store in memory seeded with [`crate::seed::demo`] from this seed. The coach
    /// does not run on it (it is stage 2's fixture); its reads are still shown.
    Demo(u64),
    /// The demo with the coach lived in ([`crate::seed::coach_demo`]): this seed, and the variant
    /// (0: the changes and their outcomes; 1: a standing gear advice as well).
    CoachDemo(u64, u8),
}

/// What the UI asks for.
#[derive(Clone, Debug)]
pub enum Cmd {
    /// Read everything the pages show.
    Load,
    /// First run: make a program for these weekdays (Monday first) with this seed, save it and
    /// the weekdays.
    Build { days: [bool; 7], seed: i64 },
    /// Open a workout on this program day (or the one already open).
    Start(String),
    /// Throw this open workout away.
    Discard(i64),
    /// Log a set. The rest that was running ends (logged as a rest, `log_rest`) and the next
    /// starts from `rest_for_next_set`, saved in the draft.
    Log(Box<LogSet>),
    /// Change a logged set (the row edited in place).
    Edit(i64, SetEdit),
    /// Delete a logged set (a swipe; Undo is [`Cmd::Restore`]).
    Delete(i64),
    /// Undo of a delete: the same set back at its place (`restore_set`).
    Restore(i64),
    /// A set's RPE (6 to 10 in halves), or none.
    Rpe(i64, Option<f64>),
    /// "How many more could you have done?" on a logged exercise.
    RepsLeft(i64, u32),
    /// Skip or un-skip a lift: session, lift, slot.
    Skip(i64, String, Option<String>, bool),
    /// "Done with this exercise", or back.
    DoneWith(i64, String, bool),
    /// The rest timer as it is now (`None`: no rest), saved in the draft.
    Timer(i64, Option<RestTimer>),
    /// −30s / +30s: the timer as it is now and the seconds added (carried to the rest's
    /// `seconds_added` when it ends).
    Nudge(i64, RestTimer, i32),
    /// A preset ("rest 2:00 from now"): the timer, and what was added so far is forgotten.
    Preset(i64, RestTimer),
    /// End the rest now: logged as skipped, the timer cleared.
    EndRest(i64, RestTimer),
    /// "Always rest m:ss on <lift>" (`Some`), or "Use the automatic rest again" (`None`).
    SaveRest(String, Option<u32>),
    /// Tick a warm-up drill.
    Tick(i64, String, bool),
    /// "Start lifting": the warm-up page is done for this workout (`complete_warmup`).
    StartLifting(i64),
    /// The lift the screen shows, kept in the draft (`set_open_lift`).
    OpenLift(i64, Option<String>),
    /// A lift's note for this workout: session, lift, slot, words (`save_exercise_note`).
    Note(i64, String, Option<String>, String),
    /// The cue pinned on a lift's card (empty unpins).
    Pin(String, String),
    /// The workout's note.
    SessionNote(i64, String),
    /// Swap a slot's lift: session, slot, to, every week.
    Swap(i64, String, String, bool),
    /// Add a lift from the pool to today's workout.
    Add(i64, String),
    /// "Not today" / "Not this week".
    WarmupOff(i64, WarmupOff),
    /// "Short on time?": fit to these minutes, or undo the fit.
    Fit(i64, Option<u32>),
    /// Finish the workout (it lands in Recent). Answered with [`Reply::Finished`]: the summary
    /// and the new state.
    Finish(i64),
    /// "Back to <lift>": the slot swapped for every week takes back the plan's lift (session, slot).
    RestoreSlot(i64, String),
    /// "Hide" on the post-swap prompt: the lift swapped out is disliked.
    Dislike(String),
    /// "Never ask" on the post-swap prompt.
    NeverAskDislike,
    /// "Show again" on Settings' Hidden lifts: the lift is neither liked nor disliked.
    ShowAgain(String),
    /// Settings ▸ Training ▸ Holidays: set one, first and last day.
    AddHoliday(jiff::civil::Date, jiff::civil::Date),
    /// Take a holiday away (its row).
    RemoveHoliday(i64),
    /// The notifications feed was opened: what the coach did before now no longer counts on the
    /// bell.
    FeedSeen,
    /// A lesson opened or finished (`record_lesson`, once each).
    Lesson(String, relay_gym::academy::EventKind),
    /// A page of History (answered with [`Reply::History`], the state untouched).
    History(HistoryAsk),
    /// One finished workout's page (answered with [`Reply::Session`]).
    Session(i64),
    /// First run: bring the Kotlin app's backup in (`backup::run`), replacing the store. Answered
    /// with [`Reply::Imported`] or [`Reply::Failed`] (the store as it was), with
    /// [`Reply::Progress`] on the way, which is not an answer.
    Import(crate::backup::Picked),
    /// The app opened or came back to the front: the device's zone into `time_zone`, then the
    /// coach's watch, the week's pass (once a week by itself) and a deload's restore, then the read.
    Front,
    /// Undo a coach change (answered with [`Reply::Said`]).
    UndoChange(i64),
    /// Put back a change just undone (the snackbar's key).
    RedoChange(i64),
    /// Today's check-in, and a weigh-in with it.
    Checkin(relay_gym::avex::CheckinInput, Option<f64>),
    /// What these answers would do to today (answered with [`Reply::Preview`], the state untouched).
    Preview(u64, relay_gym::avex::CheckinInput),
    /// "Bought them": the open advice change, or (none open) the pair of this size added.
    GearBought(Option<i64>, Option<f64>),
    /// "Not now" on the gear advice.
    GearNotNow,
    /// How many plates the stack holds.
    StackPlates(Option<u32>),
    /// A dumbbell pair added by hand.
    AddPair(f64),
    /// Train's two readings: what each shows.
    Shown([today::Shown; 2]),
    /// The day page's reads (answered with [`Reply::Plan`], the state untouched).
    Plan,
    /// The day page's edits, each on a slot of the plan: its sets; one place up (true) or down;
    /// out of its day, and back (Undo); the coach's again; another lift every week, and back to
    /// the plan's own.
    PlanSets(String, u32),
    PlanMove(String, bool),
    PlanRemove(String),
    PlanPutBack(String),
    PlanRelease(String),
    PlanSwap(String, String),
    PlanRestore(String),
    /// Gear: the pair at this weight is no longer owned.
    RemovePair(f64),
    /// A page of the coach's record from this week back (answered with [`Reply::Record`]).
    Record(Option<String>),
    /// Log a cardio session (stage 5).
    LogCardio(Box<relay_gym::avex::CardioInput>),
    /// Change a logged cardio session.
    EditCardio(i64, Box<relay_gym::avex::CardioInput>),
    /// Delete a cardio session (softly; Undo is [`Cmd::RestoreCardio`]).
    DeleteCardio(i64),
    RestoreCardio(i64),
    /// One cardio session for its sheet (answered with [`Reply::Cardio`], the state untouched).
    OpenCardio(i64),
    /// One cardio session's page with its type's other sessions ([`Reply::CardioPage`]).
    CardioPage(i64),
    /// Profile's rows and the settings (answered with [`Reply::Profile`], the state untouched).
    Profile,
    /// One lift's page (answered with [`Reply::Lift`]).
    Lift(String),
    /// A weigh-in on a date (a second that day replaces the first); Undo of a delete logs it again.
    LogWeight(Date, f64),
    DeleteWeight(Date),
    /// A body metric (`relay_gym::avex::METRICS`' kinds) on a date, and its delete.
    LogMetric(String, Date, f64),
    DeleteMetric(String, Date),
    /// A photo picked or taken (its file), with its pose (`FRONT`, `SIDE`, `BACK` or empty): copied
    /// into the photos folder, then its row.
    AddPhoto(PathBuf, String),
    DeletePhoto(i64),
    RestorePhoto(i64),
    /// One setting changed (validated by the store; a refusal answers [`Reply::Failed`] in words).
    Setting(relay_gym::avex::SettingEdit),
    /// Keep the program and move its days to these weekdays (Monday first).
    MoveDays([bool; 7]),
    /// Leave a body part out of the plan for this long, or put it back (Settings ▸ Training).
    /// A body part out of the plan, back in it, or out for this many days (today the first).
    LeaveOut(relay_gym::avex::SkipPart, relay_gym::avex::SkipFor, u32),
    /// Build a new program: weekdays, goal, experience, session minutes, seed.
    Rebuild([bool; 7], String, String, Option<i32>, i64),
    /// Several settings at once (Undo of a reset puts back what the group held).
    Settings(Vec<relay_gym::avex::SettingEdit>),
    /// A group of settings back to the defaults.
    ResetSettings(relay_gym::avex::SettingsGroup),
    /// Settings ▸ Your data: delete every row of one kind (a copy of the store is kept first).
    ClearData(relay_gym::avex::ClearKind),
    /// Start over: a copy of the store is kept, then everything goes (`Avex::erase_all`).
    EraseAll,
    /// Write one export into the data folder's `exports/`; answered with [`Reply::Exported`].
    Export(ExportKind),
    /// Stage 9: the app came to the front with Health Connect as the shell found it; answered by
    /// [`Reply::HealthAsk`] with what to read (`relay_gym::health::request`).
    HealthFront(relay_gym::health::Access),
    /// Health Connect's answer, as the shell serialised it (`relay_gym::health::parse`).
    HealthIn(String),
    /// Appearance's look (`appearance.rs`): read it (`None`), or keep this one and read it back.
    /// Local settings rows, never synced; answered by [`Reply::Look`].
    Look(Option<crate::appearance::Look>),
    /// Tests only: the worker sleeps this long before its answer.
    #[doc(hidden)]
    Stall(Duration),
}

impl Cmd {
    /// Whether this command can change what syncs: an edit outside a workout starts a sync a few
    /// seconds after the last one (`sync::State::edited`). Reads, the workout's own draft and the
    /// import (which has its own way, `sync::State::import_confirmed`) do not.
    pub fn writes(&self) -> bool {
        !matches!(
            self,
            Cmd::Load | Cmd::Export(_) | Cmd::EraseAll | Cmd::History(_) | Cmd::Session(_) | Cmd::Preview(..) | Cmd::Record(_) | Cmd::OpenCardio(_) | Cmd::Profile
                | Cmd::Lift(_) | Cmd::HealthFront(_) | Cmd::Import(_) | Cmd::Stall(_) | Cmd::OpenLift(..) | Cmd::Timer(..)
                | Cmd::Look(_) | Cmd::CardioPage(_) | Cmd::Shown(_) | Cmd::Plan
        )
    }
}

/// What History asks for: a page of rows for a lens and a search. `n` numbers the query, so an
/// answer to an older one is dropped.
#[derive(Clone, Debug, PartialEq)]
pub struct HistoryAsk {
    pub n: u64,
    pub kind: HistoryKind,
    pub text: String,
    pub offset: usize,
    pub limit: usize,
}

/// A page of History: the rows from `offset`, and on the first page the month headers and the
/// count line for the whole query.
#[derive(Clone, Debug, PartialEq)]
pub struct HistoryPage {
    pub n: u64,
    pub offset: usize,
    pub rows: Vec<HistoryRow>,
    pub head: Option<(Vec<MonthCount>, HistoryCounts)>,
    /// On the first page: this month's days for the strip (`history::heat`).
    pub heat: Option<Vec<crate::history::Day>>,
    /// Fewer rows than asked: nothing more to page in.
    pub done: bool,
    pub plate_lb: f64,
}

/// A workout's page: what the store says of it (`None`: gone), the sets per muscle for the body
/// map, and each lift's chart sheet.
#[derive(Clone, Debug, PartialEq)]
pub struct SessionPage {
    pub id: i64,
    pub detail: Option<Box<SessionDetail>>,
    pub muscles: Vec<(MuscleGroup, u32)>,
    pub plate_lb: f64,
    pub history: HashMap<String, Vec<(LiftPoint, String)>>,
}

/// When a command is sent: the UI's today, the time now (epoch ms) and the zone.
#[derive(Clone, Debug)]
pub struct When {
    pub today: Date,
    /// The wall clock, epoch ms.
    pub now: i64,
    /// The boot clock, ms ([`crate::clock::boot_ms`]): the rest's clock.
    pub boot: i64,
    pub tz: TimeZone,
}

impl When {
    pub fn clocks(&self) -> relay_gym::rest::Clocks {
        relay_gym::rest::Clocks { boot_ms: self.boot, wall_ms: self.now }
    }
}

/// The worker's answer to a command.
#[derive(Clone, Debug, PartialEq)]
pub enum Reply {
    State(State),
    /// The workout was finished: its summary, and the state after it.
    Finished(Box<crate::summary::Summary>, State),
    /// The store could not be opened: every page says this, with the path.
    Unopened(String),
    /// A command failed; the state is unchanged.
    Failed(String),
    History(Box<HistoryPage>),
    Session(Box<SessionPage>),
    /// The day page's reads.
    Plan(Box<crate::plan::PlanData>),
    /// Where an import has got to: not an answer (the command is still pending).
    Progress(crate::backup::Step),
    /// The import is done: what it did, and the state after it.
    Imported(Box<ImportDone>, State),
    /// A coach command's words for the snackbar, and the state after it.
    Said(Said, State),
    /// The check-in sheet's last line for the answers numbered `n`.
    Preview(u64, String),
    /// A page of the record, newest first, from the week asked for.
    Record(Option<String>, Vec<relay_gym::avex::WeekReport>),
    /// A cardio session for its sheet (`None`: gone).
    Cardio(i64, Option<Box<relay_gym::cardio::CardioEntry>>),
    /// Profile's rows and settings.
    Profile(Box<crate::profile::ProfileData>),
    /// One lift's page (`None`: no such lift).
    Lift(String, Option<Box<relay_gym::avex::LiftPage>>),
    /// Not an answer: a sync changed the store (rows from the server, `settle`, a whole copy). The
    /// state after it.
    Synced(State),
    /// Not an answer: the watch changed the store (a set logged from the wrist, an undo, its rest
    /// controls). The state after it, and the lift a wrist set went on, for the open workout page
    /// to show.
    Watched(State, Option<String>),
    /// What to ask Health Connect for, in the shell's request format (empty: nothing now).
    HealthAsk(String),
    /// The look as the store keeps it.
    Look(crate::appearance::Look),
    /// A cardio session's page (`None`: gone).
    CardioPage(i64, Option<Box<CardioPage>>),
    /// An export written: the file, the name to offer, its type.
    Exported(PathBuf, String, &'static str),
    /// Everything was erased (a copy kept first): the state after it.
    Erased(State),
}

/// The exports Settings ▸ Your data offers.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ExportKind {
    /// A whole copy of the store, one SQLite file.
    Backup,
    Workouts,
    Cardio,
    Body,
    /// `avex_export.json`, the training history Relay reads.
    Relay,
}

impl ExportKind {
    pub const ALL: [ExportKind; 5] = [ExportKind::Backup, ExportKind::Workouts, ExportKind::Cardio, ExportKind::Body, ExportKind::Relay];

    /// The file's name on a day (`2026-12-04`) and its type.
    pub fn file(self, day: &str) -> (String, &'static str) {
        match self {
            ExportKind::Backup => (format!("avex-backup-{day}.db"), "application/vnd.sqlite3"),
            ExportKind::Workouts => (format!("avex-workouts-{day}.csv"), "text/csv"),
            ExportKind::Cardio => (format!("avex-cardio-{day}.csv"), "text/csv"),
            ExportKind::Body => (format!("avex-body-{day}.csv"), "text/csv"),
            ExportKind::Relay => (format!("avex-history-{day}.json"), "application/json"),
        }
    }
}

impl Reply {
    /// The state this reply carries, if any.
    pub fn state_mut(&mut self) -> Option<&mut State> {
        match self {
            Reply::State(s) | Reply::Finished(_, s) | Reply::Imported(_, s) | Reply::Said(_, s) | Reply::Watched(s, _) | Reply::Synced(s) | Reply::Erased(s) => Some(s),
            _ => None,
        }
    }
}

/// What a coach command says on the snackbar.
#[derive(Clone, Debug, PartialEq)]
pub enum Said {
    /// Undone: the change's id, what it was, and whether it can be put back now.
    Undone { id: i64, what: String, redo: bool },
    /// Put back after an undo.
    Redone(String),
    /// The store refused, in these words.
    Refused(String),
    /// Every row of this kind went (this many of its counted table).
    Cleared(relay_gym::avex::ClearKind, u32),
}

/// An import's result for the page: the summary of the store's report.
#[derive(Clone, Debug, PartialEq)]
pub struct ImportDone {
    pub summary: crate::backup::Summary,
    /// The backup carried a look (an accent, a theme or an icon picked in the Kotlin app): the
    /// store holds it now, and it is the phone's look from here.
    pub look: bool,
}

/// What the worker is sent: a command from the screen, or something from the watch (a message's
/// path and bytes, the watch nodes changing), with a channel told once it is handled.
pub enum Job {
    Ui(Cmd, When),
    Watch(crate::watch::In, When, Option<Sender<()>>),
    /// Sync's own thread asking the store (`sync_store`), answered on its own channel. Queued with
    /// the screen's commands and the watch's: a watch command sent while a sync talks to the server
    /// is handled between the sync's read and its apply, never lost behind it.
    Sync(SyncJob, When, Sender<SyncReply>),
}

/// What sync's thread asks of the store.
#[derive(Debug)]
pub enum SyncJob {
    /// What the next sync carries ([`crate::sync_store::plan`]).
    Plan(crate::sync_store::Choice),
    /// The server's answer, applied with `settle` ([`crate::sync_store::apply`]).
    Apply(Box<crate::sync_store::Answer>, crate::sync_store::Mark),
    /// A disconnect: where sync stood is forgotten; both copies stay.
    Forget,
    /// The import's confirm was given while connected ([`crate::sync_store::mark_import`]).
    MarkImport,
}

#[derive(Debug)]
pub enum SyncReply {
    Plan(Result<crate::sync_store::Plan, crate::sync_net::Failure>),
    Applied(Result<crate::sync_store::Applied, crate::sync_net::Failure>),
    Done,
}

/// Where the worker's writes for the watch go (the Wearable Data Layer on Android), and the shell
/// when no screen is attached to take it (a wrist command with the app closed).
pub trait Out: Send {
    fn put(&self, path: &str, data: &[u8]);
    fn delete(&self, path: &str);
    fn shell(&self, shell: &crate::shell::Shell);
}

type UiSlot = Arc<Mutex<Option<Sender<(u64, Reply)>>>>;
type OutSlot = Arc<Mutex<Option<Box<dyn Out>>>>;

/// The one worker and its doors. Cloned freely; every clone sends to the same thread, which owns the
/// one [`Avex`], so the screen and the watch never touch the store at once.
#[derive(Clone)]
pub struct Shared {
    tx: Sender<Job>,
    ui: UiSlot,
    out: OutSlot,
}

impl Shared {
    /// Start a worker on `source`, the export written to `export` (or not at all).
    pub fn start(source: Source, export: Option<PathBuf>) -> Shared {
        let (tx, rx) = channel::<Job>();
        let ui: UiSlot = Arc::new(Mutex::new(None));
        let out: OutSlot = Arc::new(Mutex::new(None));
        let (u, o) = (ui.clone(), out.clone());
        std::thread::Builder::new()
            .name("avex-store".into())
            .spawn(move || work(source, export, rx, u, o))
            .expect("the store's thread starts");
        Shared { tx, ui, out }
    }

    /// A screen's end: its replies come to this [`Link`] (a later attach takes them over).
    pub fn attach(&self) -> Link {
        let (tx, rx) = channel();
        *self.ui.lock().unwrap_or_else(|e| e.into_inner()) = Some(tx);
        Link { tx: self.tx.clone(), rx, sent: 0, answered: 0 }
    }

    /// Where the watch's writes and a screenless shell go.
    pub fn set_out(&self, out: Box<dyn Out>) {
        *self.out.lock().unwrap_or_else(|e| e.into_inner()) = Some(out);
    }

    /// Something from the watch, handled in turn with the screen's commands. Waits up to `limit`
    /// for it to be handled (the listener service must not let the process go mid-write); false
    /// when it was not handled in that time.
    pub fn watch(&self, input: crate::watch::In, when: When, limit: Duration) -> bool {
        let (done, wait) = channel();
        if self.tx.send(Job::Watch(input, when, Some(done))).is_err() {
            return false;
        }
        wait.recv_timeout(limit).is_ok()
    }
}

impl Shared {
    /// Something from the watch, not waited for (the nodes changing, told on the main thread).
    pub fn tell(&self, input: crate::watch::In, when: When) {
        let _ = self.tx.send(Job::Watch(input, when, None));
    }
}

static PROCESS: OnceLock<Shared> = OnceLock::new();

/// The process's worker, once a door has started it.
pub fn running() -> Option<&'static Shared> {
    PROCESS.get()
}

/// The process's one worker on `avex.db` in `dir`, started by whichever door comes first: the
/// activity (`android_main`) or the watch's listener service (the app closed).
pub fn process(dir: PathBuf) -> &'static Shared {
    PROCESS.get_or_init(|| Shared::start(Source::Dir(dir.clone()), Some(dir)))
}

/// The UI's end of the worker.
pub struct Link {
    tx: Sender<Job>,
    rx: Receiver<(u64, Reply)>,
    sent: u64,
    answered: u64,
}

impl Link {
    /// Start the worker on `source`. It opens the store at once; the first [`Cmd::Load`] answers
    /// whether that worked.
    pub fn spawn(source: Source) -> Link {
        let export = match &source {
            Source::Dir(d) => Some(d.clone()),
            _ => None,
        };
        Link::spawn_with_export(source, export)
    }

    /// [`Link::spawn`] with the export written to `export` (tests: a store in memory exporting to
    /// a folder), or not at all.
    pub fn spawn_with_export(source: Source, export: Option<PathBuf>) -> Link {
        Shared::start(source, export).attach()
    }

    /// The worker's queue, for sync's own thread ([`Job::Sync`]).
    pub fn jobs(&self) -> Sender<Job> {
        self.tx.clone()
    }

    pub fn send(&mut self, cmd: Cmd, when: When) {
        self.sent += 1;
        // A worker that has gone (a panic) answers nothing; `poll` then says so.
        let _ = self.tx.send(Job::Ui(cmd, when));
    }

    /// Commands sent and not answered yet.
    pub fn pending(&self) -> u64 {
        self.sent - self.answered
    }

    /// Every answer that has arrived, without waiting.
    pub fn poll(&mut self) -> Vec<Reply> {
        let mut out = Vec::new();
        loop {
            match self.rx.try_recv() {
                Ok((n, r)) => {
                    // Numbered 0: progress, not an answer.
                    if n != 0 {
                        self.answered += 1;
                    }
                    out.push(r);
                }
                Err(TryRecvError::Empty) => break,
                Err(TryRecvError::Disconnected) => {
                    if self.pending() > 0 {
                        self.answered = self.sent;
                        out.push(Reply::Unopened(
                            "The store's thread stopped. Close the app and open it again.".into(),
                        ));
                    }
                    break;
                }
            }
        }
        out
    }

    /// Wait up to `limit` for one answer. Never called on the app's frame path: shots and tests
    /// use it to let the worker finish before they draw.
    pub fn wait(&mut self, limit: Duration) -> Option<Reply> {
        let (n, r) = self.rx.recv_timeout(limit).ok()?;
        if n != 0 {
            self.answered += 1;
        }
        Some(r)
    }
}

fn open(source: &Source, when: &When) -> Result<Avex, String> {
    match source {
        Source::Dir(dir) => {
            let path = dir.join("avex.db");
            std::fs::create_dir_all(dir)
                .map_err(|e| format!("Avex RS could not make the folder {}: {e}", dir.display()))?;
            Avex::open(&path).map_err(|e| format!("Avex RS could not open {}: {e}", path.display()))
        }
        Source::Memory => Avex::open_in_memory()
            .map_err(|e| format!("Avex RS could not open a store in memory: {e}")),
        Source::Demo(seed) => {
            let mut a = Avex::open_in_memory()
                .map_err(|e| format!("Avex RS could not open a store in memory: {e}"))?;
            crate::seed::demo(&mut a, when.today, &when.tz, *seed)
                .map_err(|e| format!("The demo store could not be made: {e}"))?;
            Ok(a)
        }
        Source::CoachDemo(seed, variant) => {
            let mut a = Avex::open_in_memory()
                .map_err(|e| format!("Avex RS could not open a store in memory: {e}"))?;
            crate::seed::coach_demo(&mut a, when.today, &when.tz, *seed, *variant)
                .map_err(|e| format!("The demo store could not be made: {e}"))?;
            Ok(a)
        }
    }
}

/// What the worker remembers between commands: the seconds −30s / +30s added to the rest that is
/// running (Kotlin's `OpenRestEvent.secondsAdded`, in memory as there).
#[derive(Default)]
pub(crate) struct Worker {
    pub(crate) added: i64,
    /// The summary of the workout just finished, for the answer to [`Cmd::Finish`].
    finished: Option<crate::summary::Summary>,
    /// A coach command's words, for the answer to it ([`Reply::Said`]).
    said: Option<Said>,
    /// The coach runs when the app comes to the front; not on [`Source::Demo`], the stage 2 demo
    /// the workout's tests and shots were written against (the coach's demo is
    /// [`Source::CoachDemo`]).
    no_coach: bool,
}

/// The export Relay's Avex pages read, in the data folder.
pub const EXPORT_FILE: &str = "avex_export.json";
/// Kotlin's `swapDislikePromptEnabled`.
pub const DISLIKE_PROMPT_KEY: &str = "swap_dislike_prompt";
/// Kotlin's `rest_timer_alert_enabled` (carried by the import): "false" silences the buzz and the
/// "Rest done" notification at the rest's end; anything else, or nothing, leaves them on.
pub const REST_ALERT_KEY: &str = "rest_timer_alert_enabled";
/// When the notifications feed was last opened, in ms.
pub const FEED_SEEN_KEY: &str = "feed_seen";

/// The command changed a finished workout (or finished one): the export is written again.
fn touches_history(a: &Avex, cmd: &Cmd) -> bool {
    let live = |id: i64| {
        a.active_workout()
            .ok()
            .flatten()
            .is_some_and(|w| w.exercises.iter().any(|e| e.sets.iter().any(|s| s.id == id)))
    };
    match cmd {
        Cmd::Finish(_) | Cmd::LogCardio(_) | Cmd::EditCardio(..) | Cmd::DeleteCardio(_) | Cmd::RestoreCardio(_) | Cmd::HealthIn(_)
            | Cmd::ClearData(relay_gym::avex::ClearKind::Workouts | relay_gym::avex::ClearKind::Cardio) => true,
        Cmd::Rpe(id, _) | Cmd::Edit(id, _) | Cmd::Delete(id) | Cmd::Restore(id) => !live(*id),
        _ => false,
    }
}

/// `avex_export.json` written beside the store: to a `.part` file, then renamed over the old one,
/// so a reader never sees half of it.
pub fn write_export(a: &Avex, dir: &std::path::Path, now: i64) -> Result<(), String> {
    let at = jiff::Timestamp::from_millisecond(now)
        .map(|t| t.to_string())
        .unwrap_or_default();
    let json = a
        .export_json(&at, env!("CARGO_PKG_VERSION"))
        .map_err(|e| format!("The export was not made: {e}"))?;
    let part = dir.join(format!("{EXPORT_FILE}.part"));
    std::fs::write(&part, json).map_err(|e| format!("{}: {e}", part.display()))?;
    std::fs::rename(&part, dir.join(EXPORT_FILE)).map_err(|e| format!("{}: {e}", part.display()))
}

/// One export written into `<data>/exports/` (emptied of older ones first, so the folder holds
/// only what was asked for last): the file, the name to offer and its type.
fn write_one(a: &Avex, data: Option<&std::path::Path>, k: ExportKind, when: &When) -> Result<(PathBuf, String, &'static str), String> {
    let dir = data.ok_or("This store is in memory: there is nothing to export.")?.join("exports");
    let fail = |e: std::io::Error| format!("The export was not made: {e}");
    if dir.is_dir() {
        for f in std::fs::read_dir(&dir).map_err(fail)?.flatten() {
            let _ = std::fs::remove_file(f.path());
        }
    } else {
        std::fs::create_dir_all(&dir).map_err(fail)?;
    }
    let day = format!("{}", when.today);
    let (name, mime) = k.file(&day);
    let to = dir.join(&name);
    let e = |e: relay_gym::avex::AvexError| format!("The export was not made: {}", words(e));
    match k {
        ExportKind::Backup => a.copy_to(&to).map_err(e)?,
        ExportKind::Workouts => std::fs::write(&to, a.csv_workouts(&when.tz).map_err(e)?).map_err(fail)?,
        ExportKind::Cardio => std::fs::write(&to, a.csv_cardio(&when.tz).map_err(e)?).map_err(fail)?,
        ExportKind::Body => std::fs::write(&to, a.csv_body().map_err(e)?).map_err(fail)?,
        ExportKind::Relay => {
            let at = jiff::Timestamp::from_millisecond(when.now).map(|t| t.to_string()).unwrap_or_default();
            std::fs::write(&to, a.export_json(&at, env!("CARGO_PKG_VERSION")).map_err(e)?).map_err(fail)?
        }
    }
    Ok((to, name, mime))
}

/// "Erase everything": a copy of the store kept first (refused without one), then every row and
/// setting goes; the photo files stay in their folder. The Relay export is written again (empty).
fn erase(a: &mut Avex, data: Option<&std::path::Path>, when: &When) -> Result<State, String> {
    a.snapshot().map_err(|e| format!("Nothing was erased: {}", words(e)))?;
    a.erase_all(when.now).map_err(|e| format!("Nothing was erased: {}", words(e)))?;
    // The cover goes beside the store's copy: an erased app must not open on the old picture,
    // and nothing of the owner's is deleted for it.
    if let Some(d) = data {
        let cover = d.join(crate::photos::COVER);
        if cover.is_file() {
            let kept = d.join("avex-backups");
            let _ = std::fs::create_dir_all(&kept);
            if let Err(e) = std::fs::rename(&cover, kept.join(format!("cover-{}.jpg", when.now))) {
                eprintln!("avex-rs: the cover was not put aside: {e}");
            }
        }
    }
    if let Some(d) = data
        && let Err(e) = write_export(a, d, when.now)
    {
        eprintln!("avex-rs: {e}");
    }
    read(a, when)
}

/// Sends to the attached screen; a screen gone (its [`Link`] dropped) is forgotten, the worker goes
/// on. False when no screen took it.
fn to_ui(ui: &UiSlot, msg: (u64, Reply)) -> bool {
    let mut slot = ui.lock().unwrap_or_else(|e| e.into_inner());
    let sent = slot.as_ref().is_some_and(|t| t.send(msg).is_ok());
    if !sent {
        *slot = None;
    }
    sent
}

fn work(source: Source, export: Option<PathBuf>, rx: Receiver<Job>, ui: UiSlot, out: OutSlot) {
    let mut store: Option<Result<Avex, String>> = None;
    let mut wk = Worker { no_coach: matches!(source, Source::Demo(_)), ..Default::default() };
    let mut side = crate::watch::Side::default();
    let mut n = 0u64;
    while let Ok(job) = rx.recv() {
        let (cmd, when) = match job {
            Job::Ui(cmd, when) => (cmd, when),
            Job::Sync(job, when, back) => {
                let avex = store.get_or_insert_with(|| open(&source, &when));
                let reply = match avex {
                    Err(e) => match job {
                        SyncJob::Plan(_) => SyncReply::Plan(Err(crate::sync_net::fail("avex.store", e.clone()))),
                        SyncJob::Apply(..) => SyncReply::Applied(Err(crate::sync_net::fail("avex.store", e.clone()))),
                        _ => SyncReply::Done,
                    },
                    Ok(a) => sync_job(a, job, &when, export.as_deref(), &ui, &out, &mut side),
                };
                let _ = back.send(reply);
                continue;
            }
            Job::Watch(input, when, done) => {
                let avex = store.get_or_insert_with(|| open(&source, &when));
                if let Ok(a) = avex {
                    let out = out.lock().unwrap_or_else(|e| e.into_inner());
                    let h = crate::watch::handle(a, &mut wk, &mut side, &input, &when);
                    let mut ops = h.ops;
                    if h.changed {
                        match read(a, &when) {
                            Ok(mut state) => {
                                ops.extend(side.publish(&state, &when));
                                side.stamp(&mut state);
                                let shell = crate::watch::shell_of(&state, &when);
                                if !to_ui(&ui, (0, Reply::Watched(state, h.lift)))
                                    && let Some(o) = out.as_ref()
                                {
                                    o.shell(&shell);
                                }
                            }
                            Err(e) => eprintln!("avex-rs: {e}"),
                        }
                    }
                    if let Some(o) = out.as_ref() {
                        crate::watch::carry(o.as_ref(), &ops);
                    }
                }
                if let Some(d) = done {
                    let _ = d.send(());
                }
                crate::wake::wake();
                continue;
            }
        };
        n += 1;
        let avex = store.get_or_insert_with(|| open(&source, &when));
        let mut reply = match avex {
            Err(e) => Reply::Unopened(e.clone()),
            Ok(a) => match &cmd {
                Cmd::History(ask) => match history_page(a, ask, &when) {
                    Ok(p) => Reply::History(Box::new(p)),
                    Err(e) => Reply::Failed(e),
                },
                Cmd::Session(id) => match session_page(a, *id, &when) {
                    Ok(p) => Reply::Session(Box::new(p)),
                    Err(e) => Reply::Failed(e),
                },
                Cmd::Preview(k, input) => match a.checkin_preview(when.today, input, when.now, &when.tz) {
                    Ok(p) => Reply::Preview(*k, p.line),
                    Err(e) => Reply::Failed(e.to_string()),
                },
                Cmd::CardioPage(id) => match cardio_page(a, *id) {
                    Ok(p) => Reply::CardioPage(*id, p.map(Box::new)),
                    Err(e) => Reply::Failed(e),
                },
                Cmd::OpenCardio(id) => match a.cardio_entry(*id) {
                    Ok(e) => Reply::Cardio(*id, Some(Box::new(e))),
                    Err(relay_gym::avex::AvexError::NotFound(_)) => Reply::Cardio(*id, None),
                    Err(e) => Reply::Failed(e.to_string()),
                },
                Cmd::Plan => match plan_data(a, &when) {
                    Ok(p) => Reply::Plan(Box::new(p)),
                    Err(e) => Reply::Failed(e),
                },
                Cmd::Profile => match profile_data(a, export.as_deref(), &when) {
                    Ok(p) => Reply::Profile(Box::new(p)),
                    Err(e) => Reply::Failed(e),
                },
                Cmd::Lift(ex) => match a.lift_page(ex, &when.tz, when.now) {
                    Ok(p) => Reply::Lift(ex.clone(), Some(Box::new(p))),
                    Err(relay_gym::avex::AvexError::NotFound(_)) => Reply::Lift(ex.clone(), None),
                    Err(e) => Reply::Failed(e.to_string()),
                },
                Cmd::AddPhoto(from, pose) => match add_photo(a, export.as_deref(), from, pose, &when) {
                    Ok(()) => match read(a, &when) {
                        Ok(s) => Reply::State(s),
                        Err(e) => Reply::Failed(e),
                    },
                    Err(e) => Reply::Failed(e),
                },
                Cmd::HealthFront(access) => match a.health_last_read() {
                    Ok(last) => Reply::HealthAsk(relay_gym::health::encode_request(&relay_gym::health::request(&last, access, true, when.now, &when.tz))),
                    Err(e) => Reply::Failed(e.to_string()),
                },
                Cmd::Look(set) => match look(a, set.as_ref(), when.now) {
                    Ok(l) => Reply::Look(l),
                    Err(e) => Reply::Failed(e),
                },
                Cmd::Record(from) => match a.coach_record(from.as_deref(), today::RECORD_PAGE) {
                    Ok(r) => Reply::Record(from.clone(), r),
                    Err(e) => Reply::Failed(e.to_string()),
                },
                Cmd::Export(k) => match write_one(a, export.as_deref(), *k, &when) {
                    Ok((path, name, mime)) => Reply::Exported(path, name, mime),
                    Err(e) => Reply::Failed(e),
                },
                Cmd::EraseAll => match erase(a, export.as_deref(), &when) {
                    Ok(s) => Reply::Erased(s),
                    Err(e) => Reply::Failed(e),
                },
                Cmd::Import(from) => {
                    let mut step = |s| {
                        to_ui(&ui, (0, Reply::Progress(s)));
                        crate::wake::wake();
                    };
                    match import(a, from, export.as_deref(), &when, &mut step) {
                        Ok(done) => match read(a, &when) {
                            Ok(s) => Reply::Imported(Box::new(done), s),
                            Err(e) => Reply::Failed(e),
                        },
                        Err(e) => Reply::Failed(e),
                    }
                }
                _ => {
                let history = touches_history(a, &cmd);
                match apply(a, &mut wk, &cmd, &when) {
                    Ok(()) => {
                        // Photos deleted over a day ago (Undo's time long past): their rows and
                        // files go for good when the app comes to the front.
                        if matches!(cmd, Cmd::Front)
                            && let Some(dir) = &export
                        {
                            match a.purge_photos(when.now - 86_400_000) {
                                Ok(files) => {
                                    for f in files {
                                        let _ = std::fs::remove_file(dir.join(crate::photos::DIR).join(f));
                                    }
                                }
                                Err(e) => eprintln!("avex-rs: {e}"),
                            }
                        }
                        // Off the UI thread (this is the worker), after the write it follows.
                        if history
                            && let Some(dir) = &export
                            && let Err(e) = write_export(a, dir, when.now)
                        {
                            eprintln!("avex-rs: {e}");
                        }
                        match read(a, &when) {
                            Ok(s) => match (wk.finished.take(), wk.said.take()) {
                                (Some(sum), _) => Reply::Finished(Box::new(sum), s),
                                (None, Some(said)) => Reply::Said(said, s),
                                (None, None) => Reply::State(s),
                            },
                            Err(e) => Reply::Failed(e),
                        }
                    }
                    Err(e) => Reply::Failed(e),
                }
                }
            },
        };
        if let Some(state) = reply.state_mut() {
            let ops = side.publish(state, &when);
            side.stamp(state);
            if let Some(o) = out.lock().unwrap_or_else(|e| e.into_inner()).as_ref() {
                crate::watch::carry(o.as_ref(), &ops);
            }
        }
        to_ui(&ui, (n, reply));
        crate::wake::wake();
    }
}

/// One of sync's jobs on the worker. An apply that changed the store answers the screen with the
/// state after it ([`Reply::Synced`]), writes the export again and tells the watch.
fn sync_job(a: &mut Avex, job: SyncJob, when: &When, export: Option<&std::path::Path>, ui: &UiSlot, out: &OutSlot, side: &mut crate::watch::Side) -> SyncReply {
    match job {
        SyncJob::Plan(choice) => SyncReply::Plan(crate::sync_store::plan(a, choice)),
        SyncJob::Apply(answer, mark) => {
            let r = crate::sync_store::apply(a, &answer, &mark, when.now);
            if let Ok(applied) = &r
                && (applied.received > 0 || answer.whole && applied.ask.is_none() && !applied.after_workout || applied.settled != (0, 0, 0))
            {
                if let Some(dir) = export
                    && let Err(e) = write_export(a, dir, when.now)
                {
                    eprintln!("avex-rs: {e}");
                }
                match read(a, when) {
                    Ok(mut state) => {
                        let ops = side.publish(&state, when);
                        side.stamp(&mut state);
                        if let Some(o) = out.lock().unwrap_or_else(|e| e.into_inner()).as_ref() {
                            crate::watch::carry(o.as_ref(), &ops);
                        }
                        to_ui(ui, (0, Reply::Synced(state)));
                        crate::wake::wake();
                    }
                    Err(e) => eprintln!("avex-rs: {e}"),
                }
            }
            SyncReply::Applied(r)
        }
        SyncJob::Forget => {
            crate::sync_store::forget(a);
            SyncReply::Done
        }
        SyncJob::MarkImport => {
            if let Err(f) = crate::sync_store::mark_import(a, when.now) {
                eprintln!("avex-rs: {}", f.message);
            }
            SyncReply::Done
        }
    }
}

/// One cardio session and every other of its type, for its page (`cardio_page.rs`).
#[derive(Clone, Debug, PartialEq)]
pub struct CardioPage {
    pub entry: relay_gym::cardio::CardioEntry,
    /// The type's other sessions, oldest first.
    pub same: Vec<relay_gym::cardio::CardioEntry>,
}

fn cardio_page(a: &Avex, id: i64) -> Result<Option<CardioPage>, String> {
    let entry = match a.cardio_entry(id) {
        Ok(e) => e,
        Err(relay_gym::avex::AvexError::NotFound(_)) => return Ok(None),
        Err(e) => return Err(e.to_string()),
    };
    let same = a.cardio_between(i64::MIN, i64::MAX).map_err(|e| e.to_string())?.into_iter().filter(|x| x.kind == entry.kind && x.id != id).collect();
    Ok(Some(CardioPage { entry, same }))
}

/// Keeps `set` (when given) in the settings under the Kotlin app's keys, then reads the look back.
fn look(a: &mut Avex, set: Option<&crate::appearance::Look>, now: i64) -> Result<crate::appearance::Look, String> {
    if let Some(l) = set {
        for (k, v) in l.rows() {
            a.set_setting(k, &v, now).map_err(|e| format!("The look was not kept: {}", words(e)))?;
        }
    }
    let mut failed = None;
    let l = crate::appearance::Look::read(|k| a.setting(k).unwrap_or_else(|e| { failed = Some(e.to_string()); None }));
    failed.map_or(Ok(l), Err)
}

fn apply(a: &mut Avex, wk: &mut Worker, cmd: &Cmd, when: &When) -> Result<(), String> {
    match cmd {
        Cmd::Load | Cmd::History(_) | Cmd::Session(_) | Cmd::Import(_) | Cmd::Preview(..) | Cmd::Record(_) | Cmd::OpenCardio(_)
        | Cmd::Profile | Cmd::Plan | Cmd::Lift(_) | Cmd::AddPhoto(..) | Cmd::HealthFront(_) | Cmd::Look(_) | Cmd::Export(_) | Cmd::EraseAll | Cmd::CardioPage(_) => Ok(()),
        Cmd::HealthIn(text) => {
            let rows = relay_gym::health::rows(&relay_gym::health::parse(text), &when.tz);
            a.apply_health(&rows, when.now).map(|_| ()).map_err(|e| format!("Health Connect's readings were not saved: {e}"))
        }
        Cmd::LogWeight(d, lb) => {
            if !(50.0..=700.0).contains(lb) {
                return Err("A weigh-in is 50 to 700 lb.".into());
            }
            a.log_body_weight(*d, *lb, when.now).map_err(|e| format!("The weight was not saved: {}", words(e)))
        }
        Cmd::DeleteWeight(d) => a.delete_body_weight(*d, when.now).map_err(|e| format!("The weigh-in was not deleted: {}", words(e))),
        Cmd::LogMetric(k, d, v) => a.log_body_metric(k, *d, *v, when.now).map_err(|e| format!("Not saved: {}.", words(e))),
        Cmd::DeleteMetric(k, d) => a.delete_body_metric(k, *d, when.now).map_err(|e| format!("Not deleted: {}", words(e))),
        Cmd::DeletePhoto(id) => a.delete_photo(*id, when.now).map_err(|e| format!("The photo was not deleted: {}", words(e))),
        Cmd::RestorePhoto(id) => a.restore_photo(*id, when.now).map_err(|e| format!("The photo did not come back: {}", words(e))),
        Cmd::Setting(e) => a.set_profile(e, when.now).map_err(|e| format!("{}.", words(e))),
        Cmd::Settings(list) => list.iter().try_for_each(|e| a.set_profile(e, when.now)).map_err(|e| format!("{}.", words(e))),
        Cmd::ResetSettings(g) => a.reset_settings(*g, when.now).map_err(|e| format!("The settings were not reset: {}", words(e))),
        Cmd::ClearData(k) => {
            a.snapshot().map_err(|e| format!("Nothing was deleted: {}", words(e)))?;
            // Said on the answer, so the snackbar never says it went when the store refused.
            let n = a.clear_kind(*k, when.now).map_err(|e| format!("Nothing was deleted: {}", words(e)))?;
            wk.said = Some(Said::Cleared(*k, n));
            Ok(())
        }
        Cmd::MoveDays(days) => a.move_days(*days, when.now).map_err(|e| format!("{}.", words(e))),
        Cmd::LeaveOut(part, how, days) => a.set_skip_for(*part, *how, *days, when.now, &when.tz).map_err(|e| format!("{} stayed as they were: {}", part.name(), words(e))),
        Cmd::Rebuild(days, goal, exp, minutes, seed) => a
            .rebuild_program(*days, goal, exp, *minutes, *seed, when.now)
            .map(|_| ())
            .map_err(|e| format!("The program was not rebuilt: {}.", words(e))),
        Cmd::LogCardio(c) => a.log_cardio(c, when.now).map(|_| ()).map_err(|e| format!("The session was not logged: {}", words(e))),
        Cmd::EditCardio(id, c) => a.edit_cardio(*id, c, when.now).map_err(|e| format!("The session was not changed: {}", words(e))),
        Cmd::DeleteCardio(id) => a.delete_cardio(*id, when.now).map_err(|e| format!("The session was not deleted: {}", words(e))),
        Cmd::RestoreCardio(id) => a.restore_cardio(*id, when.now).map_err(|e| format!("The session did not come back: {}", words(e))),
        Cmd::Front if wk.no_coach => Ok(()),
        Cmd::Front => front(a, when),
        Cmd::UndoChange(id) => {
            let what = a.coach_change(*id).map_err(|e| e.to_string())?.map(|c| crate::coach::row_title(&c)).unwrap_or_default();
            let done = a.undo_coach_change(*id, when.now).map_err(|e| format!("The change was not undone: {e}"))?;
            wk.said = Some(if done {
                let redo = a.can_redo_coach_change(*id, when.now, &when.tz).map_err(|e| e.to_string())?;
                Said::Undone { id: *id, what, redo }
            } else {
                Said::Refused(crate::coach::REFUSED.replace("{}", &what))
            });
            Ok(())
        }
        Cmd::RedoChange(id) => {
            let what = a.coach_change(*id).map_err(|e| e.to_string())?.map(|c| crate::coach::row_title(&c)).unwrap_or_default();
            let done = a.redo_coach_change(*id, when.now, &when.tz).map_err(|e| format!("The change was not put back: {e}"))?;
            wk.said = Some(if done { Said::Redone(what) } else { Said::Refused(crate::coach::NOT_REDONE.replace("{}", &what)) });
            Ok(())
        }
        Cmd::Checkin(input, weight) => {
            a.log_checkin(when.today, input, when.now).map_err(|e| format!("The check-in was not saved: {e}"))?;
            if let Some(lb) = weight {
                a.log_body_weight(when.today, *lb, when.now).map_err(|e| format!("The weight was not saved: {e}"))?;
            }
            Ok(())
        }
        Cmd::GearBought(change, size) => match (change, size) {
            (Some(id), _) => a.gear_bought(*id, when.now).map_err(|e| format!("The pair was not added: {e}")),
            (None, Some(lb)) => a.add_dumbbells(*lb, when.now).map_err(|e| format!("The pair was not added: {e}")),
            (None, None) => Ok(()),
        },
        Cmd::GearNotNow => a.quiet_gear_advice(when.now).map_err(|e| e.to_string()),
        Cmd::StackPlates(n) => a.set_stack_plates(*n, when.now).map_err(|e| e.to_string()),
        Cmd::AddHoliday(from, to) => a.add_holiday(*from, *to, when.now).map(|_| ()).map_err(|e| format!("The holiday was not set: {}", words(e))),
        Cmd::RemoveHoliday(id) => a.remove_holiday(*id, when.now).map_err(|e| e.to_string()),
        Cmd::PlanSets(slot, n) => a.set_slot_sets(slot, *n, when.now).map_err(words),
        Cmd::PlanMove(slot, up) => a.move_slot(slot, *up, when.now).map_err(words),
        Cmd::PlanRemove(slot) => a.remove_slot(slot, when.now).map_err(words),
        Cmd::PlanPutBack(slot) => a.put_back_slot(slot, when.now).map_err(words),
        Cmd::PlanRelease(slot) => a.release_slot(slot, when.now).map_err(words),
        // With the day's workout open the swap is the workout's own (refused once the lift has
        // sets); the page does not offer it then, and the store holds the rule either way.
        Cmd::PlanSwap(slot, to) => {
            let s = open_on_slot(a, slot)?;
            a.swap(s, slot, to, SwapScope::EveryWeek, when.now).map_err(words)
        }
        Cmd::PlanRestore(slot) => {
            let s = open_on_slot(a, slot)?;
            a.restore_slot(s, slot, when.now).map_err(words)
        }
        Cmd::Shown(p) => a.set_setting(today::SHOWN_KEY, &today::Shown::encode(*p), when.now).map_err(|e| e.to_string()),
        Cmd::AddPair(lb) => a.add_dumbbells(*lb, when.now).map_err(|e| format!("The pair was not added: {e}")),
        Cmd::RemovePair(lb) => a.remove_dumbbells(*lb, when.now).map_err(|e| format!("The pair was not removed: {e}")),
        Cmd::Stall(d) => {
            std::thread::sleep(*d);
            Ok(())
        }
        Cmd::Build { days, seed } => build(a, days, *seed, when.now),
        Cmd::Start(day) => a
            .start_workout(day, when.now)
            .map(|_| ())
            .map_err(|e| format!("The workout did not start: {e}")),
        Cmd::Discard(s) => a
            .discard_workout(*s, when.now)
            .map_err(|e| format!("The workout was not thrown away: {e}")),
        Cmd::Log(set) => log(a, wk, set, when).map(|_| ()),
        Cmd::Restore(id) => a
            .restore_set(*id, when.now)
            .map_err(|e| format!("The set did not come back: {e}")),
        Cmd::Nudge(s, t, d) => {
            wk.added += *d as i64;
            a.save_rest_timer(*s, Some(t), when.clocks(), when.now)
                .map_err(|e| e.to_string())
        }
        Cmd::Preset(s, t) => {
            wk.added = 0;
            a.save_rest_timer(*s, Some(t), when.clocks(), when.now)
                .map_err(|e| e.to_string())
        }
        Cmd::OpenLift(s, ex) => a
            .set_open_lift(*s, ex.as_deref(), when.now)
            .map_err(|e| e.to_string()),
        Cmd::Note(s, ex, slot, text) => a
            .save_exercise_note(*s, ex, slot.as_deref(), text, when.now)
            .map(|_| ())
            .map_err(|e| format!("The note was not saved: {e}")),
        Cmd::Pin(ex, text) => a
            .save_note(&NoteTarget::Pinned(ex.clone()), text, when.now)
            .map_err(|e| format!("The cue was not pinned: {e}")),
        Cmd::SessionNote(s, text) => a
            .save_note(&NoteTarget::Session(*s), text, when.now)
            .map_err(|e| format!("The note was not saved: {e}")),
        Cmd::Swap(s, slot, to, every) => a
            .swap(
                Some(*s),
                slot,
                to,
                if *every {
                    SwapScope::EveryWeek
                } else {
                    SwapScope::Today
                },
                when.now,
            )
            .map_err(|e| match e {
                relay_gym::avex::AvexError::Invalid(m) => m,
                e => e.to_string(),
            }),
        Cmd::Add(s, ex) => a
            .add_exercise(*s, ex, when.now)
            .map(|_| ())
            .map_err(|e| format!("The lift was not added: {e}")),
        Cmd::Edit(id, e) => a
            .edit_set(*id, e, when.now)
            .map_err(|e| format!("The set was not changed: {e}")),
        Cmd::Delete(id) => a
            .delete_set(*id, when.now)
            .map_err(|e| format!("The set was not deleted: {e}")),
        Cmd::Rpe(id, r) => a.set_rpe(*id, *r, when.now).map_err(|e| e.to_string()),
        Cmd::RepsLeft(le, n) => a
            .answer_reps_left(*le, *n, when.now)
            .map(|_| ())
            .map_err(|e| e.to_string()),
        Cmd::Skip(s, ex, slot, on) => a
            .skip_exercise(*s, ex, slot.as_deref(), *on, when.now)
            .map(|_| ())
            .map_err(|e| e.to_string()),
        Cmd::DoneWith(s, ex, on) => a
            .finish_exercise_early(*s, ex, *on, when.now)
            .map_err(|e| e.to_string()),
        Cmd::Timer(s, t) => a
            .save_rest_timer(*s, t.as_ref(), when.clocks(), when.now)
            .map_err(|e| e.to_string()),
        Cmd::EndRest(s, t) => {
            end_rest(a, wk, *s, t, RestEnd::Skipped, when.now, when.clocks())?;
            a.save_rest_timer(*s, None, when.clocks(), when.now)
                .map_err(|e| e.to_string())
        }
        Cmd::SaveRest(ex, secs) => a.set_rest(ex, *secs, when.now).map_err(|e| e.to_string()),
        Cmd::Tick(s, item, on) => a
            .tick_warmup(*s, item, *on, when.now)
            .map_err(|e| e.to_string()),
        Cmd::StartLifting(s) => a.complete_warmup(*s, when.now).map_err(|e| e.to_string()),
        Cmd::WarmupOff(s, off) => {
            let until = relay_gym::avex::warmup_off_until(when.now, &when.tz, *off);
            a.disable_warmup(until, when.now)
                .map_err(|e| e.to_string())?;
            a.complete_warmup(*s, when.now).map_err(|e| e.to_string())
        }
        Cmd::Fit(s, Some(m)) => a
            .fit_workout_to_time(*s, *m, when.now)
            .map(|_| ())
            .map_err(|e| e.to_string()),
        Cmd::Fit(s, None) => a.undo_time_fit(*s, when.now).map_err(|e| e.to_string()),
        Cmd::Finish(s) => finish(a, wk, *s, when),
        Cmd::RestoreSlot(s, slot) => a
            .restore_slot(Some(*s), slot, when.now)
            .map_err(|e| format!("The slot was not put back: {e}")),
        Cmd::Dislike(ex) => a
            .set_liking(ex, Some(relay_gym::avex::Liking::Disliked), when.now)
            .map_err(|e| e.to_string()),
        Cmd::ShowAgain(ex) => a.set_liking(ex, None, when.now).map_err(|e| e.to_string()),
        Cmd::NeverAskDislike => a
            .set_setting(DISLIKE_PROMPT_KEY, "0", when.now)
            .map_err(|e| e.to_string()),
        Cmd::Lesson(id, kind) => a.record_lesson(id, *kind, when.now).map(|_| ()).map_err(|e| e.to_string()),
        Cmd::FeedSeen => a
            .set_setting(FEED_SEEN_KEY, &when.now.to_string(), when.now)
            .map_err(|e| e.to_string()),
    }
}

/// Profile's reads: the rows (one batch), the settings, where the store is and when the export
/// was last written.
pub fn profile_data(a: &Avex, data: Option<&std::path::Path>, when: &When) -> Result<crate::profile::ProfileData, String> {
    let e = |e: relay_gym::avex::AvexError| e.to_string();
    let mut rows = a.profile_rows(&when.tz).map_err(e)?;
    // Photo files do not travel with the store (RS_SYNC.md, review decision 3): a row synced from
    // another phone whose file is not here is not shown.
    if let Some(d) = data {
        rows.photos.retain(|p| crate::photos::present(d, &p.file_name));
    }
    let settings = a.profile_settings(when.now).map_err(e)?;
    let export_at = data
        .and_then(|d| std::fs::metadata(d.join(EXPORT_FILE)).ok())
        .and_then(|m| m.modified().ok())
        .and_then(|t| t.duration_since(std::time::UNIX_EPOCH).ok())
        .map(|d| d.as_millis() as i64);
    let counts = relay_gym::avex::ClearKind::ALL.iter().map(|k| a.clear_count(*k).map(|n| (*k, n))).collect::<Result<Vec<_>, _>>().map_err(e)?;
    Ok(crate::profile::ProfileData {
        rows,
        settings,
        counts,
        gear: a.gear().map_err(e)?,
        store_path: data.map(|d| d.join("avex.db").display().to_string()),
        export_at,
        data_dir: data.map(|d| d.to_path_buf()),
        watch: a.watch_week(when.today, &when.tz).map_err(e)?,
        cardio_days: cardio_days(a, when)?,
        holidays: a.holidays(when.today).map_err(e)?,
        breaks: a.holidays(jiff::civil::Date::MIN).map_err(e)?.iter().map(|h| (h.start, h.end)).collect(),
        hidden: hidden_named(a)?,
        today: when.today,
        skip_back: a.skips().map_err(e)?.week_until.map(|ms| crate::today::date_of(ms, &when.tz)),
    })
}

/// The lifts hidden from swaps, by name (id, name), in the alphabet's order.
fn hidden_named(a: &Avex) -> Result<Vec<(String, String)>, String> {
    let mut h: Vec<(String, String)> = a.hidden_lifts().map_err(|e| e.to_string())?.into_iter()
        .map(|id| {
            // A lift outside the library (old history) by its id in words, never the raw id.
            let name = relay_gym::library::by_id(&id).map_or_else(|| {
                let w = id.replace(['-', '_'], " ");
                let mut c = w.chars();
                c.next().map(|f| f.to_uppercase().chain(c).collect()).unwrap_or_default()
            }, |d| d.name.to_string());
            (id, name)
        })
        .collect();
    h.sort_by_key(|x| x.1.to_lowercase());
    Ok(h)
}

/// Days with a cardio session (rest days left out), oldest first, each with its first session.
fn cardio_days(a: &Avex, when: &When) -> Result<Vec<(jiff::civil::Date, i64)>, String> {
    let mut out: Vec<(jiff::civil::Date, i64)> = Vec::new();
    for c in a.cardio_between(i64::MIN, when.now.saturating_add(86_400_000)).map_err(|e| e.to_string())? {
        if c.rest_reason.is_some() {
            continue;
        }
        let Ok(t) = jiff::Timestamp::from_millisecond(c.date) else { continue };
        let d = t.to_zoned(when.tz.clone()).date();
        if out.last().is_none_or(|l| l.0 != d) {
            out.push((d, c.id));
        }
    }
    Ok(out)
}

/// A photo picked or taken: copied into the photos folder (`photos::bring_in`, which refuses a
/// file that is not a JPEG or PNG), then its row with today's weigh-in when there is one.
fn add_photo(a: &mut Avex, data: Option<&std::path::Path>, from: &std::path::Path, pose: &str, when: &When) -> Result<(), String> {
    let dir = data.ok_or("Photos are kept beside the store, and this store is in memory.")?;
    let name = crate::photos::bring_in(dir, from, when.now)?;
    let weight = a.body_weights(when.today, when.today).map_err(|e| e.to_string())?.first().map(|b| b.weight_lb);
    a.add_photo(&name, when.now, pose, weight, when.now).map(|_| ()).map_err(|e| format!("The photo was not added: {}", words(e)))
}

/// The store's words for a refusal (its own sentence, not the error's prefix).
fn words(e: relay_gym::avex::AvexError) -> String {
    match e {
        relay_gym::avex::AvexError::Invalid(m) => m,
        e => e.to_string(),
    }
}

/// What the Cardio tab and Train's cardio read at `when` (stage 5).
pub fn cardio_data(a: &Avex, when: &When) -> Result<today::CardioData, String> {
    let e = |e: relay_gym::avex::AvexError| e.to_string();
    let (now, tz) = (when.now, &when.tz);
    let week = a.cardio_week(now, tz).map_err(e)?;
    let mut progress = Vec::new();
    for k in a.cardio_progress_kinds().map_err(e)? {
        progress.push(a.cardio_progress(&k, now, tz).map_err(e)?);
    }
    let all = a.cardio_between(now - 120 * 86_400_000, now + 1).map_err(e)?;
    let mut recent: Vec<relay_gym::cardio::CardioEntry> = all.iter().filter(|x| x.kind != "rest").cloned().collect();
    recent.reverse();
    recent.truncate(3);
    Ok(today::CardioData {
        now,
        today: when.today,
        week,
        progress,
        recent,
        recent_types: relay_gym::cardio::recent_types(&all, 3),
        weekly_minutes: relay_gym::cardio::weekly_minutes(&all, tz, when.today, 12),
    })
}

/// The app came to the front: the zone, the watch, the week's pass, the deload's restore, in that
/// order, each at the time passed in. Nothing runs without a program.
pub fn front(a: &mut Avex, when: &When) -> Result<(), String> {
    let e = |e: relay_gym::avex::AvexError| format!("The coach did not run: {e}");
    if a.program().map_err(e)?.is_none() {
        return Ok(());
    }
    if let Some(name) = when.tz.iana_name()
        && a.setting(relay_gym::avex::TIME_ZONE).map_err(e)?.as_deref() != Some(name)
    {
        a.set_setting(relay_gym::avex::TIME_ZONE, name, when.now).map_err(e)?;
    }
    a.watch_outcomes(when.now, &when.tz).map_err(e)?;
    a.run_weekly_pass(when.now, &when.tz).map_err(e)?;
    a.restore_deload(when.now, &when.tz).map_err(e)?;
    // After the deload: one may have replaced the week's variant (relay-gym's skip.rs).
    a.restore_week_skip(when.now, &when.tz).map_err(e)?;
    Ok(())
}

/// What the coach's pages read at `when`.
pub fn coach_data(a: &Avex, when: &When) -> Result<today::CoachData, String> {
    let e = |e: relay_gym::avex::AvexError| e.to_string();
    let (now, tz) = (when.now, &when.tz);
    let record = a.coach_record(None, today::RECORD_PAGE).map_err(e)?;
    let (advice, quiet_until) = a.standing_gear_advice(now, tz).map_err(e)?;
    let advice_change = record
        .iter()
        .flat_map(|w| &w.changes)
        .find(|c| c.kind == "gear_advice" && c.status == "proposed")
        .map(|c| c.id);
    let recent = a.recent_sessions(60).map_err(e)?;
    let tried = record
        .iter()
        .flat_map(|w| &w.changes)
        .filter(|c| {
            c.applied_at.is_some_and(|at| {
                recent.iter().any(|r| {
                    r.session.started_at > at
                        && (c.day_key.is_empty() || r.session.day_key == c.day_key)
                })
            })
        })
        .map(|c| c.id)
        .collect();
    Ok(today::CoachData {
        now,
        today: a.today(now, tz).map_err(e)?,
        week: a.coach_week(now, tz).map_err(e)?,
        record,
        block: a.block_state(now, tz).map_err(e)?,
        fatigue: a.fatigue_reading(now, tz).map_err(e)?,
        advice: advice.filter(|_| quiet_until.is_none()),
        advice_change,
        quiet_until,
        checkin: a.checkin(when.today).map_err(e)?.map(|c| c.0),
        weight: a
            .body_weights(when.today, when.today)
            .map_err(e)?
            .last()
            .map(|w| w.weight_lb),
        tried,
        gear: a.gear().map_err(e)?,
        hidden: hidden_named(a)?,
        reminders: {
            let r = a.reminder_week(now, tz).map_err(e)?;
            relay_gym::reminder::encode(&relay_gym::reminder::plan(&r.prefs, &r.week, now, tz))
        },
    })
}

/// The Kotlin backup into the store (`backup::run`): unpacked beside the picked file (on the phone,
/// the app's cache), the photos into `data`, and the export written again for Relay.
fn import(
    a: &mut Avex,
    from: &crate::backup::Picked,
    data: Option<&std::path::Path>,
    when: &When,
    step: &mut dyn FnMut(crate::backup::Step),
) -> Result<ImportDone, String> {
    let work = match from {
        crate::backup::Picked::Zip { path, .. } => path
            .parent()
            .unwrap_or(std::path::Path::new("."))
            .join("avex-import"),
        crate::backup::Picked::Folder(d) => d.clone(),
    };
    let opts = relay_gym::avex::ImportOptions {
        now: when.now,
        ..Default::default()
    };
    let done = crate::backup::run(a, from, &work, data, &opts, step)?;
    // A backup with no weekdays (the Kotlin app trained "next day up"): the week is read from when
    // each day was trained, so the week strip, the calendar and the cardio plan have days to stand
    // on from the first screen. Settings ▸ Training changes it.
    let week = crate::backup::week_from_history(a, &when.tz, when.now)?;
    let look = crate::appearance::KEYS.iter().any(|k| a.setting(k).ok().flatten().is_some_and(|v| !v.is_empty()));
    if let Some(dir) = data
        && let Err(e) = write_export(a, dir, when.now)
    {
        eprintln!("avex-rs: {e}");
    }
    let counts = a
        .history_counts(&HistoryQuery {
            kind: HistoryKind::Gym,
            ..Default::default()
        })
        .ok();
    let first = counts.as_ref().and_then(|c| c.first_at);
    // Settings' "Old Avex backup" row: when it came in, and the workouts it held.
    let held = counts.map_or(0, |c| c.workouts);
    a.set_setting(relay_gym::avex::IMPORTED_KEY, &format!("{}|{held}", when.now), when.now)
        .map_err(|e| e.to_string())?;
    let mut summary = crate::backup::summary(&done, first);
    if let Some(w) = &week {
        summary.lines.insert(0, crate::backup::week_line(w));
    }
    Ok(ImportDone { summary, look })
}

/// A page of History for `ask`: its rows, and on the first page the month headers and the count
/// line (the store's `history_rows`, `history_months`, `history_counts`).
pub fn history_page(a: &Avex, ask: &HistoryAsk, when: &When) -> Result<HistoryPage, String> {
    let e = |e: relay_gym::avex::AvexError| e.to_string();
    let q = HistoryQuery {
        kind: ask.kind,
        text: ask.text.clone(),
        limit: ask.limit,
        offset: ask.offset,
        ..Default::default()
    };
    let rows = a.history_rows(&q).map_err(e)?;
    let head = if ask.offset == 0 {
        Some((
            a.history_months(&q, &when.tz).map_err(e)?,
            a.history_counts(&q).map_err(e)?,
        ))
    } else {
        None
    };
    // The strip: every workout and cardio session of this month, whatever the lens.
    let heat = if ask.offset == 0 {
        let ms = |d: Date| crate::seed::at(d, jiff::civil::Time::midnight(), &when.tz);
        let (from, to) = crate::history::month_span(when.today);
        let span = a.week(ms(from), ms(to)).map_err(e)?;
        let lifted: Vec<Date> = span.sessions.iter().filter(|s| !s.is_untracked).map(|s| today::date_of(s.started_at, &when.tz)).collect();
        let cardio: Vec<Date> = span.cardio.iter().filter(|c| c.kind != "rest").map(|c| today::date_of(c.date, &when.tz)).collect();
        let first = a.history_counts(&HistoryQuery::default()).map_err(e)?.first_at.map(|f| today::date_of(f, &when.tz));
        let breaks: Vec<(Date, Date)> = a.holidays(Date::MIN).map_err(e)?.iter().map(|h| (h.start, h.end)).collect();
        Some(crate::history::heat(when.today, &lifted, &cardio, a.schedule().map_err(e)?.as_ref(), first, &breaks))
    } else {
        None
    };
    Ok(HistoryPage {
        n: ask.n,
        offset: ask.offset,
        done: rows.len() < ask.limit,
        rows,
        head,
        heat,
        plate_lb: a.gear().map_err(e)?.plate_lb,
    })
}

/// A workout's page: `session(id)`, the working sets per muscle (the body map), each lift's chart
/// sheet (`lift_history`, eight sessions).
pub fn session_page(a: &Avex, id: i64, when: &When) -> Result<SessionPage, String> {
    let e = |e: relay_gym::avex::AvexError| e.to_string();
    let plate_lb = a.gear().map_err(e)?.plate_lb;
    let detail = match a.session(id) {
        Ok(d) => d,
        Err(relay_gym::avex::AvexError::NotFound(_)) => {
            return Ok(SessionPage {
                id,
                detail: None,
                muscles: Vec::new(),
                plate_lb,
                history: HashMap::new(),
            });
        }
        Err(x) => return Err(x.to_string()),
    };
    let mut muscles: Vec<(MuscleGroup, u32)> = Vec::new();
    let mut history = HashMap::new();
    for x in &detail.exercises {
        let working = x
            .logged
            .sets
            .iter()
            .filter(|s| s.set_type.as_deref() != Some("warmup"))
            .count() as u32;
        if let Some(m) = relay_gym::library::by_id(&x.logged.exercise_id).map(|d| d.muscle)
            && working > 0
        {
            match muscles.iter_mut().find(|p| p.0 == m) {
                Some(p) => p.1 += working,
                None => muscles.push((m, working)),
            }
        }
        if !history.contains_key(&x.logged.exercise_id) {
            let h = a
                .lift_history(&x.logged.exercise_id, 8)
                .map_err(e)?
                .into_iter()
                .map(|p| {
                    let d = today::short_date(p.started_at, &when.tz);
                    (p, d)
                })
                .collect();
            history.insert(x.logged.exercise_id.clone(), h);
        }
    }
    // Busiest first (Kotlin's `muscleSplit`).
    muscles.sort_by_key(|m| std::cmp::Reverse(m.1));
    Ok(SessionPage {
        id,
        detail: Some(Box::new(detail)),
        muscles,
        plate_lb,
        history,
    })
}

/// Finish: the day as it stands (today's sets in its slots) is read first, then the workout is
/// finished, then the summary is made from both and the day's earlier sessions.
fn finish(a: &mut Avex, wk: &mut Worker, s: i64, when: &When) -> Result<(), String> {
    let e = |e: relay_gym::avex::AvexError| e.to_string();
    let active = a.active_workout().map_err(e)?.filter(|w| w.session.id == s);
    let day = match &active {
        Some(w) => a.day_with_targets(&w.session.day_key).map_err(e)?,
        None => None,
    };
    let fin = a
        .finish_workout(s, when.now)
        .map_err(|e| format!("The workout was not finished: {e}"))?;
    if let (Some(w), Some(day)) = (active, day) {
        let earlier: Vec<f64> = a
            .recent_sessions(500)
            .map_err(e)?
            .into_iter()
            .filter(|r| r.session.day_key == w.session.day_key && r.session.id != s && !r.session.is_untracked)
            .map(|r| r.session.total_volume_lb)
            .collect();
        let before = crate::summary::Before {
            previous_lb: earlier.first().copied(),
            best_lb: earlier.iter().copied().reduce(f64::max),
        };
        wk.finished = Some(crate::summary::build(&day.day.name, &day, &fin, before));
    }
    Ok(())
}

/// The rest that was running ends: one `rest_event`, measured from the set that started it. A
/// rest of no length is dropped, and so is the rest after a light set (Kotlin `closeOpenRestEvent`:
/// a feeler's short rest would teach the tuner the wrong pace). The rest planned is what was
/// prescribed (or the preset picked, from the set), apart from what −30s / +30s added, which
/// goes in `seconds_added`. The timer's end is on the boot clock; `at` puts it on the wall clock
/// the sets are stamped with.
pub(crate) fn end_rest(
    a: &mut Avex,
    wk: &mut Worker,
    s: i64,
    t: &RestTimer,
    how: RestEnd,
    now: i64,
    at: relay_gym::rest::Clocks,
) -> Result<(), String> {
    let added = std::mem::take(&mut wk.added);
    let Some(ex) = a
        .active_workout()
        .map_err(|e| e.to_string())?
        .and_then(|w| {
            w.exercises
                .iter()
                .flat_map(|e| {
                    e.sets
                        .iter()
                        .map(move |x| (x.completed_at, x.set_index, e.exercise_id.clone()))
                })
                .max_by_key(|x| x.0)
        })
    else {
        return Ok(());
    };
    let realized = ((now - ex.0) / 1000).max(0);
    if realized == 0 {
        return Ok(());
    }
    if a.rest_for_next_set(s, &ex.2)
        .map_err(|e| e.to_string())?
        .light
    {
        return Ok(());
    }
    let planned = if t.is_paused() {
        t.total_seconds as i64
    } else {
        ((t.ends_wall(at) - ex.0) / 1000 - added).max(0)
    };
    let how = if how == RestEnd::NextSet && realized > planned + added {
        RestEnd::Expired
    } else {
        how
    };
    a.log_rest(&NewRest {
        session: s,
        exercise_id: ex.2,
        set_index: ex.1,
        planned_seconds: planned,
        realized_seconds: realized,
        ended_by: how,
        seconds_added: added,
        logged_at: now,
    })
    .map(|_| ())
    .map_err(|e| e.to_string())
}

/// The Log key's path, the wrist's too: the running rest ends (logged as a rest), the set is
/// written, the next rest starts. A set already logged under its uid (a wrist resend) is answered
/// as it stands, and nothing else is done.
pub(crate) fn log(a: &mut Avex, wk: &mut Worker, set: &LogSet, when: &When) -> Result<relay_gym::avex::Logged, String> {
    let s = set.session;
    let now = set.completed_at;
    let w = a.active_workout().map_err(|e| e.to_string())?;
    if let Some(uid) = &set.uid
        && let Some(x) = w.iter().flat_map(|w| w.exercises.iter()).flat_map(|e| e.sets.iter()).find(|x| &x.uid == uid)
    {
        return Ok(relay_gym::avex::Logged { set_id: x.id, is_pr: x.is_pr });
    }
    if let Some(t) = a.rest_timer_now(s, when.clocks()).map_err(|e| e.to_string())? {
        end_rest(a, wk, s, &t, RestEnd::NextSet, now, when.clocks())?;
    }
    wk.added = 0;
    let logged = a.log_set(set).map_err(|e| match e {
        relay_gym::avex::AvexError::NotOwned(m) => format!("{m}. The set was not logged."),
        e => format!("The set was not logged: {e}"),
    })?;
    let rest = a
        .rest_for_next_set(s, &set.exercise_id)
        .map_err(|e| e.to_string())?;
    a.save_rest_timer(s, Some(&RestTimer::start(when.boot, rest.seconds)), when.clocks(), now)
        .map_err(|e| e.to_string())?;
    Ok(logged)
}

/// The first run's program: the generator at its default goal, for a beginner, for as many days
/// as weekdays chosen, with the store's gear; saved, then the weekdays as `schedule_weekly`.
/// A beginner, because the first run asks nothing about experience and someone on a first plan
/// most likely is one: less volume, no advanced lift, one change a week from the coach. Settings ›
/// Training › Goal and experience changes it.
pub fn build(a: &mut Avex, days: &[bool; 7], seed: i64, now: i64) -> Result<(), String> {
    let n = days.iter().filter(|d| **d).count();
    if n == 0 {
        return Err("Pick at least one day.".into());
    }
    let mut params = GenerationParams::new(n as i32);
    params.experience = "beginner".into();
    params.max_lifts = Some(relay_gym::avex::MAX_LIFTS_PER_DAY);
    params.adapt = true;
    let prefs = Preferences::default();
    let gear = a.gear().map_err(|e| e.to_string())?;
    let made = generator::generate(&params, &gear, &prefs, seed);
    a.save_program(&params, &prefs, seed, &made, now)
        .map_err(|e| format!("The plan was not saved: {e}"))?;
    let keys: Vec<String> = made.iter().map(|d| d.key.clone()).collect();
    let sched = today::schedule_from(days, &keys);
    a.set_setting(today::SCHEDULE_KEY, &today::encode_schedule(&sched), now)
        .map_err(|e| e.to_string())?;
    a.set_setting(today::MODE_KEY, "weekday", now)
        .map_err(|e| e.to_string())?;
    Ok(())
}

/// Everything the pages read: Train's narrow reads (`week`, `recent_sessions`,
/// `last_vs_same_day`, `schedule`) and the open workout's day.
/// `clocks` puts the draft's rest on this boot's clock (`rest_timer_now`).
pub fn snapshot(
    a: &Avex,
    today: Date,
    tz: &TimeZone,
    clocks: relay_gym::rest::Clocks,
) -> Result<Snapshot, String> {
    let e = |e: relay_gym::avex::AvexError| e.to_string();
    let program = a.program().map_err(e)?;
    let schedule = a.schedule().map_err(e)?;
    let active = a.active_workout().map_err(e)?;
    let monday = today
        .checked_sub(jiff::Span::new().days(today::weekday(today) as i64))
        .unwrap_or(today);
    let ms = |d: Date| crate::seed::at(d, jiff::civil::Time::midnight(), tz);
    let sunday_end = monday
        .checked_add(jiff::Span::new().days(7))
        .unwrap_or(monday);
    // Seven weeks in one read: this week's workouts, and each week's volume (the "This week"
    // reading's bars).
    const WEEKS: i64 = 7;
    let first_monday = monday.checked_sub(jiff::Span::new().days(7 * (WEEKS - 1))).unwrap_or(monday);
    let mut weeks = a.week(ms(first_monday), ms(sunday_end)).map_err(e)?.sessions;
    weeks.retain(|s| !s.is_untracked);
    let mut week_volumes = vec![0.0; WEEKS as usize];
    for s in &weeks {
        let i = ((s.started_at - ms(first_monday)).max(0) / (7 * 86_400_000)).min(WEEKS - 1) as usize;
        week_volumes[i] += s.total_volume_lb;
    }
    let this_week = ms(monday);
    let week: Vec<_> = weeks.into_iter().filter(|s| s.started_at >= this_week).collect();
    let mut recent = a.recent_sessions(40).map_err(e)?;
    recent.retain(|r| !r.session.is_untracked);
    let same_day = a.last_vs_same_day().map_err(e)?;
    let trend: Vec<f64> = match &same_day {
        Some(d) => {
            let mut v: Vec<f64> = recent
                .iter()
                .filter(|r| r.session.day_key == d.last.day_key)
                .take(7)
                .map(|r| r.session.total_volume_lb)
                .collect();
            v.reverse();
            v
        }
        None => Vec::new(),
    };
    recent.truncate(3);
    // Each one's working sets per muscle, busiest first (the Recent rows' figures).
    let mut recent_muscles = HashMap::new();
    for r in &recent {
        let mut m: Vec<(MuscleGroup, u32)> = Vec::new();
        for (lift, n) in a.session_lift_sets(r.session.id).map_err(e)? {
            if let Some(g) = relay_gym::library::by_id(&lift).map(|d| d.muscle) {
                match m.iter_mut().find(|x| x.0 == g) {
                    Some(x) => x.1 += n,
                    None => m.push((g, n)),
                }
            }
        }
        m.sort_by_key(|x| std::cmp::Reverse(x.1));
        recent_muscles.insert(r.session.id, m);
    }
    let gear = a.gear().map_err(e)?;
    let workout = match (&active, &program) {
        (Some(w), Some(p)) => Some(workout(a, w, p, &gear, tz, clocks)?),
        _ => None,
    };
    let feed_seen = a.setting(FEED_SEEN_KEY).map_err(e)?.and_then(|v| v.parse().ok());
    let weights = a
        .body_weights(today.checked_sub(jiff::Span::new().days(120)).unwrap_or(today), today)
        .map_err(e)?
        .into_iter()
        .map(|b| (b.date.parse().unwrap_or(today), b.weight_lb))
        .collect();
    Ok(Snapshot {
        shown: today::Shown::pair(a.setting(today::SHOWN_KEY).map_err(e)?.as_deref()),
        week_volumes,
        watch: a.watch_week(today, tz).map_err(e)?,
        breaks: a.holidays(jiff::civil::Date::MIN).map_err(|e| e.to_string())?.iter().map(|h| (h.start, h.end)).collect(),
        weights,
        recent_muscles,
        feed_seen,
        skips: a.skips().map_err(e)?,
        names: {
            let keys: Vec<&str> = week.iter().map(|s| s.day_key.as_str()).chain(recent.iter().map(|r| r.session.day_key.as_str())).collect();
            a.day_names_of(&keys).map_err(e)?
        },
        coach: None,
        cardio: None,
        academy: None,
        program,
        schedule,
        active,
        week,
        recent,
        same_day,
        trend,
        gear,
        workout,
    })
}

/// The open workout, when it is on the day that holds the plan's slot `slot`.
fn open_on_slot(a: &Avex, slot: &str) -> Result<Option<i64>, String> {
    let e = |e: relay_gym::avex::AvexError| e.to_string();
    let Some(w) = a.active_workout().map_err(e)? else { return Ok(None) };
    let on = a.program().map_err(e)?.is_some_and(|p| p.days.iter().any(|d| d.day_key == w.session.day_key && d.slots.iter().any(|s| s.slot_key == slot)));
    Ok(on.then_some(w.session.id))
}

/// The day page's reads (`plan.rs`): every day of the plan in the order it comes, from today,
/// each with its lifts as the coach has them now (sets, reps, the first set's target) and what
/// each could be swapped for.
pub fn plan_data(a: &Avex, when: &When) -> Result<crate::plan::PlanData, String> {
    use crate::plan::{PlanData, PlanDay, PlanLift, PlanSwap};
    let e = |e: relay_gym::avex::AvexError| e.to_string();
    let Some(p) = a.program().map_err(e)? else { return Ok(PlanData::default()) };
    let open = a.active_workout().map_err(e)?.map(|w| w.session.day_key);
    let ms = |d: Date| crate::seed::at(d, jiff::civil::Time::midnight(), &when.tz);
    let tomorrow = when.today.tomorrow().unwrap_or(when.today);
    let done_today: Vec<String> = a.week(ms(when.today), ms(tomorrow)).map_err(e)?.sessions.into_iter().map(|s| s.day_key).collect();
    let has = |k: &str| p.days.iter().any(|d| d.day_key == k);
    let mut order: Vec<(String, Option<Date>)> = Vec::new();
    match a.schedule().map_err(e)? {
        Some(sch) => {
            for i in 0..14 {
                let Ok(d) = when.today.checked_add(jiff::Span::new().days(i)) else { break };
                let k = &sch[today::weekday(d)];
                // A day already trained today comes round again next week.
                let done = i == 0 && done_today.contains(k) && open.as_deref() != Some(k.as_str());
                if !k.is_empty() && !done && has(k) && !order.iter().any(|o| &o.0 == k) {
                    order.push((k.clone(), Some(d)));
                }
            }
        }
        None => {
            // No week set: the days in the plan's order, from the one after the last trained.
            let last = a.recent_sessions(1).map_err(e)?.first().and_then(|r| p.days.iter().position(|d| d.day_key == r.session.day_key));
            let from = last.map_or(0, |i| i + 1);
            for i in 0..p.days.len() {
                order.push((p.days[(from + i) % p.days.len()].day_key.clone(), None));
            }
        }
    }
    // A day of the plan the week does not hold still shows, after the others.
    for d in &p.days {
        if !order.iter().any(|o| o.0 == d.day_key) {
            order.push((d.day_key.clone(), None));
        }
    }
    let gear = a.gear().map_err(e)?;
    let mut days = Vec::new();
    for (key, date) in order {
        let Some(v) = a.day_with_targets_at(&key, Some(when.now)).map_err(e)? else { continue };
        let is_open = open.as_deref() == Some(key.as_str());
        let mut lifts = Vec::new();
        for s in &v.slots {
            let Some(slot) = s.slot_key.clone() else { continue };
            let target = s.targets.first().map(|t| crate::plan::target_words(t, gear.plate_lb)).unwrap_or_default();
            let swaps = if is_open {
                Vec::new()
            } else {
                a.swap_options(None, &slot).map_err(e)?.into_iter()
                    .map(|d| PlanSwap { id: d.id.to_string(), name: d.name.to_string(), note: d.muscle_target.unwrap_or(d.note).to_string() })
                    .collect()
            };
            lifts.push(PlanLift {
                slot,
                id: s.exercise_id.clone(),
                name: s.name.clone(),
                // The hinge kept in a week without the legs is there for the lower back, and says so.
                muscle: relay_gym::library::by_id(&s.exercise_id).map(|d| p.params.trains(d).to_string()).unwrap_or_default(),
                sets: s.sets,
                reps: s.reps.clone(),
                target,
                original: s.original.as_deref().map(|o| relay_gym::library::display_name(o).unwrap_or(o).to_string()),
                yours: s.locked && s.source == "user",
                swaps,
            });
        }
        let removed = a.removed_slots(&key).map_err(e)?.into_iter()
            .map(|(slot, id)| (slot, relay_gym::library::display_name(&id).unwrap_or(&id).to_string()))
            .collect();
        days.push(PlanDay {
            removed,
            when: crate::plan::when_words(date, when.today),
            line: today::plan_line(&v.day),
            name: v.day.name.clone(),
            open: is_open,
            key,
            lifts,
        });
    }
    let skips = a.skips().map_err(e)?;
    Ok(PlanData { days, skip_back: skips.week_until.map(|ms| today::date_of(ms, &when.tz)), skips, today: when.today })
}

/// The open workout for the workout page.
fn workout(
    a: &Avex,
    w: &relay_gym::avex::ActiveWorkout,
    p: &relay_gym::avex::Program,
    gear: &relay_gym::gear::Gear,
    tz: &TimeZone,
    clocks: relay_gym::rest::Clocks,
) -> Result<today::Workout, String> {
    let e = |e: relay_gym::avex::AvexError| e.to_string();
    let s = w.session.id;
    let mut day = a
        .day_with_targets(&w.session.day_key)
        .map_err(e)?
        .ok_or_else(|| format!("The workout's day {} is not in the plan", w.session.day_key))?;
    // Avex RS's own warm-up for the home gym in place of Kotlin's drills; an import's own stays.
    if !a.has_own_warmup(&w.session.day_key).map_err(e)? {
        day.warmup = relay_gym::avex::home_warmup(&day.slots, gear);
    }
    let name = p
        .days
        .iter()
        .find(|d| d.day_key == w.session.day_key)
        .map_or_else(|| w.session.day_key.clone(), |d| d.name.clone());
    let timer = a.rest_timer_now(s, clocks).map_err(e)?;
    let last = w
        .exercises
        .iter()
        .flat_map(|x| {
            x.sets
                .iter()
                .map(move |st| (st.completed_at, x.exercise_id.clone()))
        })
        .max_by_key(|x| x.0)
        .map(|x| x.1);
    let rest_reason = match &last {
        Some(ex) => a
            .rest_for_next_set(s, ex)
            .map(|r| r.reason)
            .unwrap_or_default(),
        None => String::new(),
    };
    let next_rest = day
        .slots
        .iter()
        .map(|sl| {
            a.rest_for_next_set(s, &sl.exercise_id)
                .map(|r| r.seconds)
                .unwrap_or(relay_gym::rest::DEFAULT_REST_SECONDS)
        })
        .collect();
    let prompt = today::Prompt::from_code(a.setting("effort_prompt").map_err(e)?.as_deref());
    let lifting = day.lifting;
    let mut swap_options = std::collections::HashMap::new();
    for sl in &day.slots {
        if let Some(k) = &sl.slot_key {
            swap_options.insert(k.clone(), a.swap_options(Some(s), k).map_err(e)?);
        }
    }
    let mut history = std::collections::HashMap::new();
    for sl in &day.slots {
        if !history.contains_key(&sl.exercise_id) {
            let h = a.lift_history(&sl.exercise_id, 8).map_err(e)?;
            let h = h
                .into_iter()
                .map(|p| {
                    let d = today::short_date(p.started_at, tz);
                    (p, d)
                })
                .collect();
            history.insert(sl.exercise_id.clone(), h);
        }
    }
    // What each lift's next set has to beat to be a record ("PR at 9 reps" under the weight).
    let mut pr_bests = std::collections::HashMap::new();
    for sl in &day.slots {
        if !pr_bests.contains_key(&sl.exercise_id)
            && let Some(f) = a.pr_frontier(&sl.exercise_id, Some(s)).map_err(e)?
        {
            pr_bests.insert(sl.exercise_id.clone(), f);
        }
    }
    let dislike_prompt = a.setting(DISLIKE_PROMPT_KEY).map_err(e)?.as_deref() != Some("0");
    let any_set = w.exercises.iter().any(|x| !x.sets.is_empty());
    let off = a.warmup_off(w.session.started_at).map_err(e)?;
    let easing = easing(a, w.session.started_at, tz).map_err(e)?;
    Ok(today::Workout {
        session: s,
        started_at: w.session.started_at,
        name,
        day: Box::new(day),
        timer,
        rest_reason,
        rest_exercise: last,
        next_rest,
        pr_bests: Box::new(pr_bests),
        prompt,
        gear: gear.clone(),
        warmup_open: !lifting && !any_set && !off,
        journal: w.session.journal.clone(),
        swap_options: Box::new(swap_options),
        history: Box::new(history),
        dislike_prompt,
        rest_alert: a.setting(REST_ALERT_KEY).map_err(e)?.as_deref() != Some("false"),
        easing,
        handoff: crate::shell::Handoff::default(),
    })
}

/// The comparison line's word on an eased day, at the workout's start: back from a layoff (the
/// life state's ramp note, Kotlin's `easingBackNote`) or inside a deload week.
fn easing(a: &Avex, at: i64, tz: &TimeZone) -> relay_gym::avex::Result<Option<String>> {
    let (_, life) = a.readiness(at, tz)?;
    if let Some(n) = life.ramp_note() {
        return Ok(Some(format!("EASING BACK IN · {}", n.to_uppercase())));
    }
    Ok(a.deload_running(at, tz)?.map(|_| "DELOAD WEEK · FEWER SETS, A REP OR TWO SHORT".to_string()))
}

fn read(a: &Avex, when: &When) -> Result<State, String> {
    let mut snap = snapshot(a, when.today, &when.tz, when.clocks())?;
    if snap.program.is_some() {
        snap.coach = Some(Box::new(coach_data(a, when)?));
        snap.cardio = Some(Box::new(cardio_data(a, when)?));
        snap.academy = Some(Box::new(a.academy_reads(when.now, &when.tz).map_err(|e| e.to_string())?));
    }
    Ok(today::state(
        &snap,
        when.today,
        &when.tz,
    ))
}
