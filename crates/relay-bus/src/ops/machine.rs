//! `machine.*` — turns on the machine (D170): a session that is about to start something large
//! asks first, and starts when there is memory and graphics memory for it. In memory only; every
//! role may call them. `relay turn -- command` is the same from a shell.
//!
//! A background run (`relay turn --background --expect 30m -- command`) is a command that outlives
//! the shell that started it: Relay keeps a record of it (`machine.run.*`), its output in a file,
//! and tells its session when it ends. Those records are kept on disk, for a week.

use crate::op;
use crate::registry::{Audit, OpMeta, Scope};
use crate::types::{Id, Ts};

result!(#[schemars(rename = "MachineTurn")] Turn {
    pub turn_id: Id,
    /// Absent for the person's own.
    pub session: Option<String>,
    pub what: String,
    /// `waiting` or `running`.
    pub state: String,
    pub memory_mb: f64,
    pub gpu_mb: f64,
    pub kind: Option<String>,
    pub asked_at: Ts,
    pub granted_at: Option<Ts>,
    /// Its place in the line, from 1.
    pub position: Option<u32>,
    /// Why it waits, in a sentence.
    pub why: Option<String>,
    /// A claim's time left; a command's turn lasts as long as the command.
    pub expires_in_s: Option<u64>,
    /// What `relay turn` runs, and where: how to start it again.
    pub command: Option<String>,
    pub cwd: Option<String>,
    /// The background run it is the turn of (`machine.run.get`).
    #[serde(default)]
    pub run_id: Option<Id>,
    /// How long its run is expected to take, as its session said.
    #[serde(default)]
    pub expect_minutes: Option<u32>,
});
result!(#[schemars(rename = "MachineEndedJob")] EndedJob {
    pub turn_id: Id,
    pub session: Option<String>,
    pub what: String,
    pub command: Option<String>,
    pub cwd: Option<String>,
    pub memory_mb: f64,
    pub gpu_mb: f64,
    pub ended_at: Ts,
    /// The signal that ended it, when its `relay turn` lived to say.
    pub signal: Option<i32>,
    /// Why, in a sentence: memory ran out, its session's limit, the graphics card was full.
    pub why: String,
});
result!(#[schemars(rename = "MachineTurnsOut")] TurnsOut {
    /// Running first, then the line in order.
    pub turns: Vec<Turn>,
    /// The person is playing (gaming mode): nothing new starts until they are done.
    pub playing: bool,
    /// The last jobs that were ended instead of finishing, newest first (at most 10, since Relay started).
    #[serde(default)]
    pub ended: Vec<EndedJob>,
    /// Background runs: those not ended, then the last 10 that did, newest first.
    #[serde(default)]
    pub runs: Vec<Run>,
});
result!(#[schemars(rename = "MachineRun")] Run {
    pub run_id: Id,
    /// Absent for the person's own.
    pub session: Option<String>,
    pub what: String,
    pub command: String,
    pub cwd: Option<String>,
    /// `starting` (its process has not asked for its turn yet), `waiting` (on hold for room),
    /// `running` or `ended`.
    pub state: String,
    /// How long it is expected to take, as its session said.
    pub expect_minutes: Option<u32>,
    pub asked_at: Ts,
    pub started_at: Option<Ts>,
    pub ended_at: Option<Ts>,
    /// Seconds it has run, or ran.
    pub ran_s: Option<u64>,
    /// Why it waits, while it is on hold.
    pub why: Option<String>,
    pub code: Option<i32>,
    pub signal: Option<i32>,
    /// How it ended, in a few words: "finished", "failed with exit code 2", "was stopped by the person".
    pub outcome: Option<String>,
    /// The file its output goes to, what it prints and what it says to the shell together.
    pub output: String,
    /// Its last lines, when asked for (`machine.run.get`'s `lines`).
    #[serde(default)]
    pub tail: Vec<String>,
});
op!(Turns, "machine.turns", crate::Empty => TurnsOut,
    OpMeta::query(Scope::Global, 10, "Who has a turn on the machine, who waits for one and why"));

payload!(#[schemars(rename = "MachineClaimIn")] ClaimIn {
    /// What you will run, in a few words: the others read it.
    pub what: String,
    /// Memory it will take at its largest, in GB.
    pub memory_gb: f64,
    /// Graphics memory it will take at its largest, in GB.
    pub gpu_gb: Option<f64>,
    /// A name shared by programs that should not all run at once, such as `unreal`.
    pub kind: Option<String>,
    /// How many of `kind` may run at once.
    pub at_once: Option<u32>,
    /// Nothing else that took a turn runs beside it: for measuring speed.
    pub alone: Option<bool>,
    /// The process the turn belongs to: it ends when that does. `relay turn` sets it.
    pub pid: Option<u32>,
    /// The command line it runs, to start it again after it was ended. `relay turn` sets it.
    pub command: Option<String>,
    /// Where it runs, absolute.
    pub cwd: Option<String>,
    /// Without a `pid`, how long to hold it once it starts. Default 60, at most 480.
    pub minutes: Option<u32>,
    /// A turn of yours that already runs: from now on it belongs to `pid`, with its `command` and
    /// `cwd`. For a program that had to be started after its turn came.
    pub turn_id: Option<Id>,
    /// The background run this turn is for (`machine.run.open`); `relay turn --background` sets it.
    pub run_id: Option<Id>,
});
op!(Claim, "machine.claim", ClaimIn => Turn,
    OpMeta::mutation(Scope::Global, 10, "Ask for a turn on the machine before starting something large (a game engine, a local model, a render). Answers `running`, or `waiting` with why; wait with bus.wait on machine.turn.granted, or end your turn and be woken. From a shell, `relay turn -- command` does all of it")
        .emits(&["machine.turns.changed", "machine.turn.granted"]));

payload!(#[schemars(rename = "MachineReleaseIn")] ReleaseIn {
    /// Omit to give back every turn you hold or wait for.
    pub turn_id: Option<Id>,
});
result!(#[schemars(rename = "MachineReleaseOut")] ReleaseOut { pub released: u32 });
op!(Release, "machine.release", ReleaseIn => ReleaseOut,
    OpMeta::mutation(Scope::Global, 10, "Give back a turn on the machine, or stop waiting for one (the person may give back any)")
        .audit(Audit::Never).emits(&["machine.turns.changed"]));

payload!(#[schemars(rename = "MachineEndedIn")] EndedIn {
    pub turn_id: Id,
    /// The background run it was: found by this when Relay restarted since and the turn is gone.
    pub run_id: Option<Id>,
    /// Its exit code, when it exited.
    pub code: Option<i32>,
    /// The signal that ended it, when one did.
    pub signal: Option<i32>,
});
result!(#[schemars(rename = "MachineEndedOut")] EndedOut {
    /// Why it was ended, when it was not stopped on purpose; the session and the person are told.
    pub why: Option<String>,
});
op!(Ended, "machine.ended", EndedIn => EndedOut,
    OpMeta::mutation(Scope::Global, 10, "A turn's command has ended: `relay turn` says how, and Relay says why when it was ended rather than finished")
        .audit(Audit::Never).emits(&["machine.turns.changed", "machine.run.ended", "mailbox.new", "notify.new"]));

payload!(#[schemars(rename = "MachineRunOpenIn")] RunOpenIn {
    /// What it is, in a few words: the others read it.
    pub what: String,
    /// The command line, as it is shown and started again.
    pub command: String,
    /// Where it runs, absolute.
    pub cwd: Option<String>,
    /// How long it is expected to take, in minutes.
    pub expect_minutes: Option<u32>,
});
op!(RunOpen, "machine.run.open", RunOpenIn => Run,
    OpMeta::mutation(Scope::Global, 10, "Open the record of a background run, which says where its output goes: `relay turn --background` does, then starts it in a process of its own that asks for its turn with `run_id`")
        .audit(Audit::Never).emits(&["machine.turns.changed"]));

payload!(#[schemars(rename = "MachineRunGetIn")] RunGetIn {
    pub run_id: Id,
    /// Answer when it has ended, or after this many seconds, whichever is first (at most 540).
    pub wait_s: Option<u32>,
    /// Its last lines of output to include (at most 200).
    pub lines: Option<u32>,
});
op!(RunGet, "machine.run.get", RunGetIn => Run,
    OpMeta::query(Scope::Global, 10, "A background run: running or ended, how, for how long, and its last lines. With `wait_s` it answers when the run ends or that time is up"));

payload!(#[schemars(rename = "MachineRunStopIn")] RunStopIn { pub run_id: Id });
op!(RunStop, "machine.run.stop", RunStopIn => Run,
    OpMeta::mutation(Scope::Global, 10, "Stop a background run: its command is asked to end, and made to after 10 seconds. Yours, or any for the person")
        .emits(&["machine.turns.changed", "machine.run.ended", "mailbox.new", "notify.new"]));

entries!(Turns, Claim, Release, Ended, RunOpen, RunGet, RunStop);
