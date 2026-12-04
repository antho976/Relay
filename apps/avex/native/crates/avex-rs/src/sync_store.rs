//! The store's side of sync (RS_SYNC.md sections 2 and 4): what a sync asks of the owner's server,
//! and what its answer does to this phone's `avex.db`. Tally RS's `sync_ledger.rs` over relay-gym's
//! own sync (`Avex::changes_since`, `Avex::apply_changes` with `settle`) in place of relay-money's.
//!
//! The first sync may push, unlike Tally's: Avex's history is on the phone on day one. What it may
//! never do by itself is erase the server's copy:
//!
//! - [`SyncIn`], the payload of every [`Ask`], has no `replace` field. The server reads a missing
//!   one as false.
//! - [`ReplaceServer`] is the only payload that carries `replace: true`, and it has no public way
//!   to make it. It is made in two places only: [`Question::keep_phone`], the owner's explicit
//!   answer to a question this module asked (both copies hold workouts; the server's was replaced
//!   with changes here unsent; a whole copy far smaller than this phone's), and [`plan`], when the
//!   import's confirm was given while connected ([`mark_import`]) and the store is the import's.
//! - Any answer that says `replaced` to a payload that did not ask it is refused as a fault.
//!
//! The first sync starts with a probe (`since` 0, no generation, nothing sent, `limit` 1), whose
//! answer says what the server holds ([`relay_gym::sync_wire::Holds`]), and goes by the design's
//! table: this phone's rows pushed into a server holding nothing; a server's store taken whole into
//! a phone holding nothing; both holding workouts or cardio, the owner is asked and nothing is sent
//! until they answer.
//!
//! Everything here that touches the store runs on the store's worker ([`crate::store`], the jobs
//! [`crate::store::SyncJob`]); [`exchange`] runs on sync's own thread with no store at all.

use relay_gym::avex::Avex;
use relay_gym::sync_wire::{Change, Holds};
use serde_json::Value;

use crate::sync_net::{Failure, Requester, code, fail};

/// Changes per request (Tally's): a few hundred kilobytes, far under the door's 8 MiB message.
pub const BATCH: usize = 1_500;
/// Changes per answer at most, as Relay's own cloud link asks.
pub const PAGE: u32 = 2_000;
/// The op.
pub const OP: &str = "gym.sync";
/// The server's store is not the one this phone last merged with.
pub const STALE: &str = "gym.sync_stale";
/// The server's store was replaced since the last sync and this phone holds changes it never sent.
pub const STALE_UNSENT: &str = "avex.sync_stale_unsent";
/// The name the server lists this phone's syncs under is the device name ([`crate::sync::device_name`]).
pub const TOOK_SERVER: &str = "Your server's history was replaced; this phone took it.";
pub const TOOK_SERVER_ASKED: &str = "This phone now holds your server's copy.";
pub const REPLACED_SERVER: &str = "Your server's copy is now this phone's; a copy of the old one is kept there.";

/// This phone's own prefs (settings under `sync.`, which never travel). Not `sync.generation`: that
/// is the store's own generation.
pub mod pref {
    /// The generation of the server's store this phone holds a copy of; set once a sync went
    /// through, so its presence says this phone has synced.
    pub const SERVER_GENERATION: &str = "sync.server_generation";
    /// The server's cursor: what to ask from.
    pub const SERVER_CURSOR: &str = "sync.server_cursor";
    /// This store's own cursor up to which its changes have gone (`Applied::mark`).
    pub const PUSHED: &str = "sync.pushed";
    /// This store's generation when it last synced: another means it was replaced here since.
    pub const LOCAL_GENERATION: &str = "sync.local_generation";
    /// The import's confirm was given while connected: the store's generation after that import.
    pub const REPLACE_PENDING: &str = "sync.replace_pending";
}

const ALL_PREFS: [&str; 5] = [pref::SERVER_GENERATION, pref::SERVER_CURSOR, pref::PUSHED, pref::LOCAL_GENERATION, pref::REPLACE_PENDING];

/// The generation of the server's store this phone holds a copy of.
#[derive(Clone, Debug, PartialEq)]
pub struct Generation(String);

impl Generation {
    pub fn as_str(&self) -> &str {
        &self.0
    }
}

/// What one sync asks of the server. None of them can erase the server's store.
#[derive(Debug)]
pub enum Ask {
    /// The first sync's probe: what the server holds. This phone's own rows ride along, to go out
    /// as a [`Ask::Merge`] from 0 when the table says so.
    Probe { changes: Vec<Change> },
    /// The server's whole store, to take in place of this phone's: `since` 0, no generation,
    /// nothing sent, paged.
    Whole,
    /// This phone's changes since the last push, and the server's since `since`.
    Merge { since: i64, generation: Generation, changes: Vec<Change> },
}

/// Why a [`ReplaceServer`] exists. Private: no other module can name one.
#[derive(Debug, Clone, Copy, PartialEq)]
enum Why {
    Owner,
    Import,
}

/// The one payload that erases the server's store and puts this phone's in its place. Its fields
/// are private and it has no public constructor: see the module's head.
#[derive(Debug)]
pub struct ReplaceServer {
    changes: Vec<Change>,
    why: Why,
}

impl ReplaceServer {
    /// The owner's answer (true) or the import's confirm (false).
    pub fn by_owner(&self) -> bool {
        self.why == Why::Owner
    }

    pub fn len(&self) -> usize {
        self.changes.len()
    }

    pub fn is_empty(&self) -> bool {
        self.changes.is_empty()
    }
}

/// What the owner is asked before anything is sent or taken whole.
#[derive(Clone, Debug, PartialEq)]
pub struct Question {
    pub kind: Asked,
    pub phone: Holds,
    pub server: Holds,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Asked {
    /// The first sync: both copies hold workouts or cardio.
    BothHold,
    /// The server's store was replaced since the last sync, and changes made here never went.
    Stale,
    /// A whole copy nobody asked for holds under half the workouts and cardio this phone does.
    Fewer,
    /// The server's copy came while this phone's changed: taking it would drop those changes.
    Moved,
}

/// The owner's answer to a [`Question`], as the worker is told it.
#[derive(Debug)]
pub enum Choice {
    /// Nothing asked: the next sync as the store says.
    None,
    /// "Take your server's".
    TakeServer,
    /// "Keep this phone's": a token only [`Question::keep_phone`] makes.
    KeepPhone(KeepPhone),
}

/// The owner said "Keep this phone's". Only [`Question::keep_phone`] makes one.
#[derive(Debug)]
pub struct KeepPhone(());

impl Question {
    /// "Keep this phone's (replaces your server's; a copy is kept there)": the owner's explicit
    /// choice, the one way besides the import's confirm to a [`ReplaceServer`].
    pub fn keep_phone(self) -> KeepPhone {
        KeepPhone(())
    }
}

/// `gym.sync`'s payload as Avex RS sends it for an [`Ask`]. There is no `replace`.
#[derive(serde::Serialize)]
struct SyncIn<'a> {
    device: &'a str,
    since: i64,
    #[serde(skip_serializing_if = "Option::is_none")]
    generation: Option<&'a str>,
    changes: &'a [Change],
    #[serde(skip_serializing_if = "Option::is_none")]
    limit: Option<u32>,
}

/// The first batch of a [`ReplaceServer`]: the only payload with `replace`, always true.
#[derive(serde::Serialize)]
struct ReplaceIn<'a> {
    device: &'a str,
    replace: bool,
    since: i64,
    changes: &'a [Change],
}

/// Where this phone's store stood when a sync read it, and what it held then (for a question).
/// Two marks are equal when the store's counter and generation are.
#[derive(Clone, Debug)]
pub struct Mark {
    pub cursor: i64,
    pub generation: String,
    pub phone: Holds,
    /// A workout, cardio session or weigh-in is here ([`Avex::holds_anything`]).
    pub phone_any: bool,
}

impl PartialEq for Mark {
    fn eq(&self, o: &Mark) -> bool {
        self.cursor == o.cursor && self.generation == o.generation
    }
}

impl Mark {
    pub fn now(a: &Avex) -> Result<Mark, Failure> {
        let generation = a.generation().map_err(err)?;
        let (phone, phone_any) = phone_holds(a)?;
        Ok(Mark { cursor: a.cursor().map_err(err)?, generation, phone, phone_any })
    }
}

/// What one sync carries, read on the worker: an ask or a replace, and where the store stood.
#[derive(Debug)]
pub enum Plan {
    Ask(Ask, Mark),
    Replace(ReplaceServer, Mark),
}

/// The server's answer to one sync, whole.
#[derive(Debug, Clone)]
pub struct Answer {
    /// The server's store, whole, to take in place of this phone's.
    pub whole: bool,
    /// This phone's store replaced the server's ([`ReplaceServer`]).
    pub replaced: bool,
    /// The owner asked for it (a whole taken on "Take your server's", a replace on "Keep this
    /// phone's"): a whole copy smaller than this phone's is not asked about again.
    pub asked: bool,
    pub cursor: i64,
    pub generation: Generation,
    pub changes: Vec<Change>,
    /// This phone's changes the server took.
    pub sent: usize,
    /// This phone's changes the server neither took nor holds anything newer of: they go again.
    pub not_taken: usize,
    pub note: Option<String>,
}

/// What [`exchange`] came back with: an answer, or a question for the owner (nothing sent).
#[derive(Debug)]
pub enum Exchanged {
    Answer(Answer),
    Ask(Question),
}

fn err(e: impl std::fmt::Display) -> Failure {
    fail("avex.store", format!("This phone's store could not take it: {e}"))
}

fn unreadable() -> Failure {
    fail(code::ANSWER, "Your server's answer did not read")
}

fn num(a: &Avex, key: &str) -> Result<Option<i64>, Failure> {
    Ok(a.setting(key).map_err(err)?.and_then(|v| v.parse().ok()))
}

/// Whether a workout, cardio session or weigh-in is here ([`Avex::holds_anything`]).
fn phone_holds(a: &Avex) -> Result<(Holds, bool), Failure> {
    Ok((a.holds().map_err(err)?, a.holds_anything().map_err(err)?))
}

/// The next sync, read on the worker: a probe while this phone never synced (or its store was
/// replaced here since, by an import done while not connected), a merge after, the whole on the
/// owner's "Take your server's", a [`ReplaceServer`] on their "Keep this phone's" or after an
/// import confirmed while connected.
pub fn plan(a: &mut Avex, choice: Choice) -> Result<Plan, Failure> {
    let local = a.generation().map_err(err)?;
    let synced = a.setting(pref::SERVER_GENERATION).map_err(err)?;
    let same = a.setting(pref::LOCAL_GENERATION).map_err(err)?.as_deref() == Some(local.as_str());
    // The import clears every setting but the devices that synced, these prefs with them; the
    // mark written after it, with the store's new generation, is what says the confirm was given
    // while connected.
    let import = !same && a.setting(pref::REPLACE_PENDING).map_err(err)?.as_deref() == Some(local.as_str());
    let why = match choice {
        Choice::KeepPhone(KeepPhone(())) => Some(Why::Owner),
        _ if import => Some(Why::Import),
        _ => None,
    };
    if let Some(why) = why {
        // The whole store, tombstones and all: what the server erases is replaced by exactly this.
        let (changes, _) = a.changes_since(0, None).map_err(err)?;
        return Ok(Plan::Replace(ReplaceServer { changes, why }, Mark::now(a)?));
    }
    if matches!(choice, Choice::TakeServer) {
        return Ok(Plan::Ask(Ask::Whole, Mark::now(a)?));
    }
    let Some(generation) = synced.filter(|_| same) else {
        // Never synced, or this store was replaced here since (an import while not connected):
        // what it holds against what the server holds decides ([`decide`]).
        forget(a);
        let (changes, _) = a.changes_since(0, None).map_err(err)?;
        return Ok(Plan::Ask(Ask::Probe { changes }, Mark::now(a)?));
    };
    let since = num(a, pref::SERVER_CURSOR)?.unwrap_or(0);
    let pushed = num(a, pref::PUSHED)?.unwrap_or(0);
    let cursor = a.cursor().map_err(err)?;
    let (changes, _) = a.changes_since(if pushed <= cursor { pushed } else { 0 }, None).map_err(err)?;
    let (phone, phone_any) = phone_holds(a)?;
    let mark = Mark { cursor, generation: local, phone, phone_any };
    Ok(Plan::Ask(Ask::Merge { since, generation: Generation(generation), changes }, mark))
}

/// The design's first-sync table, from what the probe found: `phone_any` is whether this phone
/// holds a workout, cardio session or weigh-in.
pub fn decide(phone_any: bool, server: &Holds) -> FirstSync {
    match (phone_any, !server.is_empty()) {
        (true, false) => FirstSync::Push,
        (false, true) => FirstSync::Whole,
        (false, false) => FirstSync::Merge,
        (true, true) => FirstSync::AskOwner,
    }
}

/// What a first sync does ([`decide`]).
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum FirstSync {
    /// This phone's rows go into a server that holds nothing: a merge from 0, no replace.
    Push,
    /// The server's store, whole, into a phone that holds nothing.
    Whole,
    /// Neither holds anything: a merge (the seed rows and settings).
    Merge,
    /// Both hold: nothing is sent until the owner answers.
    AskOwner,
}

/// One sync on an admitted connection: the network half, on sync's own thread.
pub fn exchange(r: &mut dyn Requester, device: &str, plan: Plan) -> Result<(Exchanged, Mark), Failure> {
    match plan {
        Plan::Replace(rep, mark) => Ok((Exchanged::Answer(replace(r, device, rep)?), mark)),
        Plan::Ask(Ask::Probe { changes }, mark) => {
            let probe = serde_json::to_value(SyncIn { device, since: 0, generation: None, changes: &[], limit: Some(1) }).unwrap_or(Value::Null);
            let out = r.request(OP, &probe, crate::sync_net::REQUEST_TIMEOUT)?;
            if out.get("replaced").and_then(Value::as_bool) == Some(true) {
                return Err(refused_replace());
            }
            let server: Holds = out.get("holds").cloned().and_then(|h| serde_json::from_value(h).ok()).ok_or_else(|| {
                fail(code::ANSWER, "Your server's Relay does not say what it holds. Update Relay on the server.")
            })?;
            let generation = out.get("generation").and_then(Value::as_str).filter(|g| !g.is_empty()).map(|g| Generation(g.into())).ok_or_else(unreadable)?;
            let answer = match decide(mark.phone_any, &server) {
                FirstSync::AskOwner => return Ok((Exchanged::Ask(Question { kind: Asked::BothHold, phone: mark.phone, server }), mark)),
                FirstSync::Whole => whole(r, device, None)?,
                FirstSync::Push | FirstSync::Merge => {
                    let s = send(r, device, 0, Some(&generation), &changes)?;
                    merged(s, changes.len())
                }
            };
            Ok((Exchanged::Answer(answer), mark))
        }
        Plan::Ask(Ask::Whole, mark) => Ok((Exchanged::Answer(Answer { asked: true, ..whole(r, device, None)? }), mark)),
        Plan::Ask(Ask::Merge { since, generation, changes }, mark) => match send(r, device, since, Some(&generation), &changes) {
            Ok(s) => Ok((Exchanged::Answer(merged(s, changes.len())), mark)),
            // The server's store was restored, erased or replaced since: with nothing unsent here
            // it is taken whole by itself (the phone's kept in a copy first); with changes here
            // unsent the owner is asked, with both sides' counts.
            Err(f) if f.code == STALE && changes.is_empty() => Ok((Exchanged::Answer(whole(r, device, Some(TOOK_SERVER))?), mark)),
            Err(f) if f.code == STALE => {
                let server = probe_holds(r, device)?;
                Ok((Exchanged::Ask(Question { kind: Asked::Stale, phone: mark.phone, server }), mark))
            }
            Err(f) => Err(f),
        },
    }
}

/// What the server holds, by a probe (which never fails stale).
fn probe_holds(r: &mut dyn Requester, device: &str) -> Result<Holds, Failure> {
    let probe = serde_json::to_value(SyncIn { device, since: 0, generation: None, changes: &[], limit: Some(1) }).unwrap_or(Value::Null);
    let out = r.request(OP, &probe, crate::sync_net::REQUEST_TIMEOUT)?;
    out.get("holds").cloned().and_then(|h| serde_json::from_value(h).ok()).ok_or_else(unreadable)
}

fn refused_replace() -> Failure {
    fail(code::ANSWER, "Your server says it replaced its copy, which this sync never asked. Nothing here was changed.")
}

fn merged(s: Sent, n: usize) -> Answer {
    Answer {
        whole: false,
        replaced: false,
        asked: false,
        cursor: s.cursor,
        generation: s.generation,
        changes: s.changes,
        sent: n.saturating_sub(s.skipped),
        not_taken: s.not_taken,
        note: None,
    }
}

/// The server's whole store, in pages.
fn whole(r: &mut dyn Requester, device: &str, note: Option<&str>) -> Result<Answer, Failure> {
    let s = send(r, device, 0, None, &[])?;
    Ok(Answer { whole: true, replaced: false, asked: false, cursor: s.cursor, generation: s.generation, changes: s.changes, sent: 0, not_taken: 0, note: note.map(str::to_string) })
}

/// A [`ReplaceServer`]: its first batch with `replace`, the rest as merges under the generation the
/// replace answered with. The server keeps a copy of what it held first (`Avex::sync_page`).
fn replace(r: &mut dyn Requester, device: &str, rep: ReplaceServer) -> Result<Answer, Failure> {
    let mut batches = rep.changes.chunks(BATCH);
    let first = batches.next().unwrap_or(&[]);
    let payload = serde_json::to_value(ReplaceIn { device, replace: true, since: 0, changes: first }).unwrap_or(Value::Null);
    let out = r.request(OP, &payload, crate::sync_net::REQUEST_TIMEOUT)?;
    if out.get("replaced").and_then(Value::as_bool) != Some(true) {
        return Err(fail(code::ANSWER, "Your server did not say it took this phone's copy. Nothing more was sent."));
    }
    let mut cursor = out.get("cursor").and_then(Value::as_i64).ok_or_else(unreadable)?;
    let mut generation = out.get("generation").and_then(Value::as_str).filter(|g| !g.is_empty()).map(|g| Generation(g.into())).ok_or_else(unreadable)?;
    let mut skipped = out.get("skipped").and_then(Value::as_u64).unwrap_or(0) as usize;
    let rest: Vec<Change> = batches.flatten().cloned().collect();
    let mut changes = Vec::new();
    if !rest.is_empty() {
        let s = send(r, device, cursor, Some(&generation), &rest)?;
        cursor = s.cursor;
        generation = s.generation;
        skipped += s.skipped;
        changes = s.changes;
    }
    let note = Some(REPLACED_SERVER.to_string());
    Ok(Answer { whole: false, replaced: true, asked: rep.by_owner(), cursor, generation, changes, sent: rep.changes.len().saturating_sub(skipped), not_taken: 0, note })
}

/// What one [`send`] came back with.
struct Sent {
    cursor: i64,
    generation: Generation,
    changes: Vec<Change>,
    skipped: usize,
    not_taken: usize,
}

/// One `gym.sync` of `changes` in batches, and the server's answer whole: Tally RS's `send`. The
/// server's pages are read first while it says `more`, with nothing sent; then each batch goes in a
/// request of its own. Avex's natural keys are matched by uid here (the server's newest-wins check
/// adopts the incoming uid, so a row taken comes back under its own).
fn send(r: &mut dyn Requester, device: &str, since: i64, generation: Option<&Generation>, changes: &[Change]) -> Result<Sent, Failure> {
    use std::collections::{HashMap, HashSet};
    let mut sent: HashMap<(&str, &str), Vec<(i64, usize)>> = HashMap::new();
    for (i, c) in changes.iter().enumerate() {
        sent.entry((c.table.as_str(), c.uid.as_str())).or_default().push((c.updated_at, i));
    }
    let mut outdated: HashSet<usize> = HashSet::new();
    let mut skipped = 0usize;
    let mut newest: Vec<Change> = Vec::new();
    let mut at: HashMap<(String, String), usize> = HashMap::new();
    let batches: Vec<&[Change]> = changes.chunks(BATCH).collect();
    let mut cursor = since;
    let mut gen_: Option<String> = generation.map(|g| g.0.clone());
    let mut pulling = true;
    let mut next_batch = 0;
    let mut unsure = false;
    loop {
        let batch: &[Change] = if pulling { &[] } else { batches[next_batch] };
        let limit = pulling.then_some(PAGE);
        let payload = serde_json::to_value(SyncIn { device, since: cursor, generation: gen_.as_deref(), changes: batch, limit }).unwrap_or(Value::Null);
        let result = r.request(OP, &payload, crate::sync_net::REQUEST_TIMEOUT)?;
        if result.get("replaced").and_then(Value::as_bool) == Some(true) {
            return Err(refused_replace());
        }
        let next = result.get("cursor").and_then(Value::as_i64).ok_or_else(unreadable)?;
        let more = result.get("more").and_then(Value::as_bool) == Some(true);
        if more && next <= cursor {
            return Err(unreadable());
        }
        unsure |= more && !batch.is_empty();
        cursor = next;
        if let Some(g) = result.get("generation").and_then(Value::as_str) {
            gen_ = Some(g.to_string());
        }
        skipped += result.get("skipped").and_then(Value::as_u64).map_or(0, |n| n as usize);
        for v in result.get("changes").and_then(Value::as_array).into_iter().flatten() {
            let Ok(c) = serde_json::from_value::<Change>(v.clone()) else { continue };
            let mut echo = false;
            for &(mine, i) in sent.get(&(c.table.as_str(), c.uid.as_str())).into_iter().flatten() {
                if c.updated_at > mine || (c.updated_at == mine && batch.is_empty()) {
                    outdated.insert(i);
                }
                echo |= c.updated_at == mine;
            }
            if echo {
                continue;
            }
            match at.get(&(c.table.clone(), c.uid.clone())) {
                Some(&k) if newest[k].updated_at >= c.updated_at => {}
                Some(&k) => newest[k] = c,
                None => {
                    at.insert((c.table.clone(), c.uid.clone()), newest.len());
                    newest.push(c);
                }
            }
        }
        if !batch.is_empty() {
            next_batch += 1;
        }
        pulling = more;
        if !more && next_batch >= batches.len() {
            break;
        }
    }
    let generation = gen_.filter(|g| !g.is_empty()).map(Generation).ok_or_else(unreadable)?;
    let not_taken = if unsure { skipped } else { skipped.saturating_sub(outdated.len()) };
    Ok(Sent { cursor, generation, changes: newest, skipped, not_taken })
}

/// What applying an answer did here.
#[derive(Clone, Debug, PartialEq, Default)]
pub struct Applied {
    pub received: usize,
    /// Rows changed here while the sync ran, or not taken by the server: sync again soon.
    pub again: bool,
    /// A whole copy was not applied because a workout is open: it comes when the workout is
    /// finished (RS_SYNC.md, review decision 10).
    pub after_workout: bool,
    /// A whole copy was not applied: the owner says first.
    pub ask: Option<Question>,
    /// Rows from the server stamped more than a day ahead of this phone's clock: not taken, and
    /// asked for again next time.
    pub ahead: usize,
    /// What `settle` did after the apply: workouts finished, programs deactivated, lifts replayed.
    pub settled: (usize, usize, usize),
}

fn weight(changes: &[Change]) -> u32 {
    changes.iter().filter(|c| !c.deleted && (c.table == "session" || c.table == "cardio")).count() as u32
}

fn last_at(changes: &[Change]) -> Option<i64> {
    changes
        .iter()
        .filter(|c| !c.deleted)
        .filter_map(|c| match c.table.as_str() {
            "session" => c.row.get("started_at").and_then(Value::as_i64),
            "cardio" => c.row.get("date").and_then(Value::as_i64),
            _ => None,
        })
        .max()
}

/// What the whole copy in `changes` holds.
pub fn holds_of(changes: &[Change]) -> Holds {
    let n = |t: &str| changes.iter().filter(|c| !c.deleted && c.table == t).count() as u32;
    Holds { sessions: n("session"), cardio: n("cardio"), last_at: last_at(changes) }
}

/// Applies the server's answer to this phone's store, `settle` on, and keeps where both stand.
/// A whole copy replaces this store (a copy of it kept in `avex-backups/` first, by
/// `apply_changes`), unless a workout is open, the store moved from `mark` while the copy came, or
/// (nobody asked) it holds under half the workouts and cardio this phone does. This phone's own
/// settings (`DEVICE_SETTINGS`) stay through a whole copy.
pub fn apply(a: &mut Avex, answer: &Answer, mark: &Mark, now: i64) -> Result<Applied, Failure> {
    let ahead = answer.changes.iter().filter(|c| c.updated_at > now.saturating_add(relay_gym::avex::STAMP_AHEAD_MS)).count();
    if answer.whole {
        if a.active_workout().map_err(err)?.is_some() {
            return Ok(Applied { after_workout: true, ..Default::default() });
        }
        let here = a.holds().map_err(err)?;
        let there = holds_of(&answer.changes);
        if Mark::now(a)? != *mark {
            return Ok(Applied { ask: Some(Question { kind: Asked::Moved, phone: here, server: there }), ..Default::default() });
        }
        if !answer.asked {
            let (w_here, w_there) = (here.sessions + here.cardio, weight(&answer.changes));
            if w_here > 0 && w_there * 2 < w_here {
                return Ok(Applied { ask: Some(Question { kind: Asked::Fewer, phone: here, server: there }), ..Default::default() });
            }
        }
        let mut own: Vec<(String, String)> = Vec::new();
        for k in relay_gym::avex::sync::DEVICE_SETTINGS {
            if let Some(v) = a.setting(k).map_err(err)? {
                own.push((k.to_string(), v));
            }
        }
        let out = a.apply_changes(&answer.changes, true, true, now).map_err(err)?;
        for (k, v) in own {
            a.set_setting(&k, &v, now).map_err(err)?;
        }
        let local = a.generation().map_err(err)?;
        save(a, answer, Some(if ahead > 0 { 0 } else { answer.cursor }), Some(out.mark), &local, now)?;
        return Ok(Applied {
            received: out.applied,
            ahead,
            settled: (out.settled.finished.len(), out.settled.deactivated.len(), out.settled.lifts),
            ..Default::default()
        });
    }
    let local = a.generation().map_err(err)?;
    if local != mark.generation {
        // Replaced here while the sync ran (an import): this answer is not for this store, and what
        // the store holds now is not sent by itself. The next sync asks again.
        forget(a);
        return Ok(Applied { again: true, ..Default::default() });
    }
    let moved = a.cursor().map_err(err)? != mark.cursor;
    let out = a.apply_changes(&answer.changes, false, true, now).map_err(err)?;
    // What `settle` stamped is numbered above `out.mark`, so it goes next time. Edits made here
    // while the sync ran are numbered between the mark and now: they go next time too (from the
    // mark the rows were read at). Rows the server did not take go again from where this push began.
    let pushed = if answer.not_taken > 0 {
        None
    } else if moved {
        Some(mark.cursor)
    } else {
        Some(out.mark)
    };
    let cursor = (ahead == 0).then_some(answer.cursor);
    save(a, answer, cursor, pushed, &local, now)?;
    let settled = (out.settled.finished.len(), out.settled.deactivated.len(), out.settled.lifts);
    Ok(Applied { received: out.applied, again: moved || answer.not_taken > 0 || settled != (0, 0, 0), ahead, settled, ..Default::default() })
}

fn save(a: &mut Avex, answer: &Answer, cursor: Option<i64>, pushed: Option<i64>, local: &str, now: i64) -> Result<(), Failure> {
    let first = a.setting(pref::SERVER_CURSOR).map_err(err)?.is_none();
    if let Some(c) = cursor.or(first.then_some(answer.cursor)) {
        a.set_setting(pref::SERVER_CURSOR, &c.to_string(), now).map_err(err)?;
    }
    if let Some(p) = pushed {
        a.set_setting(pref::PUSHED, &p.to_string(), now).map_err(err)?;
    }
    a.set_setting(pref::LOCAL_GENERATION, local, now).map_err(err)?;
    if answer.replaced {
        a.set_setting(pref::REPLACE_PENDING, "", now).map_err(err)?;
    }
    // Last: it says this phone has synced.
    a.set_setting(pref::SERVER_GENERATION, answer.generation.as_str(), now).map_err(err)
}

/// The import's confirm was given while connected, and the import is in: the next sync replaces the
/// server's copy with this store (one [`ReplaceServer`]). An import that failed left the generation
/// as it was, which [`plan`] does not take as an import.
pub fn mark_import(a: &mut Avex, now: i64) -> Result<(), Failure> {
    let g = a.generation().map_err(err)?;
    a.set_setting(pref::REPLACE_PENDING, &g, now).map_err(err)
}

/// Forget where sync stood with the server (a disconnect, a store replaced here): the next sync
/// probes again. Both copies stay as they are.
pub fn forget(a: &mut Avex) {
    for k in ALL_PREFS {
        let _ = a.set_setting(k, "", 0);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_payload_never_carries_replace() {
        let c = vec![Change { table: "session".into(), uid: "a".into(), updated_at: 1, deleted: false, row: Default::default() }];
        for (generation, changes, limit) in [(None, &vec![], Some(1)), (Some("g"), &c, None), (None, &vec![], Some(PAGE))] {
            let v = serde_json::to_value(SyncIn { device: "d", since: 0, generation, changes, limit }).unwrap();
            assert!(v.get("replace").is_none(), "{v}");
        }
        let v = serde_json::to_value(ReplaceIn { device: "d", replace: true, since: 0, changes: &c }).unwrap();
        assert_eq!(v["replace"], Value::Bool(true));
    }

    #[test]
    fn the_first_sync_table() {
        let none = Holds::default();
        let some = Holds { sessions: 3, cardio: 1, last_at: Some(5) };
        assert_eq!(decide(true, &none), FirstSync::Push);
        assert_eq!(decide(false, &some), FirstSync::Whole);
        assert_eq!(decide(false, &none), FirstSync::Merge);
        assert_eq!(decide(true, &some), FirstSync::AskOwner);
    }
}
