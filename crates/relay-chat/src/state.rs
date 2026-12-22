//! What a chat is doing, at a glance: its phase in the side list and the head of its page, the
//! line above its field when no turn runs, and how full its context is.
use crate::screen::{ItemKind, Screen};
use crate::rows::millis;

/// A chat's phase, from what the engine says of it (`ChatView::state`, `asks`) and whether its
/// last turn ended since the person last looked at it.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Phase {
    /// Something waits for the person: an ask.
    Waiting,
    /// A turn runs.
    Working,
    /// A turn ended that the person has not seen.
    Done,
    /// Its agent runs and waits for the next message.
    Idle,
    /// No agent runs: the next message wakes it.
    Asleep,
    /// No agent runs, and its last turn was cut off mid-work: its agent went, or Relay restarted
    /// under it, before the turn said it ended.
    Cut,
    /// It runs in a terminal.
    Terminal,
    /// Nothing was said in it yet.
    New,
}

impl Phase {
    /// `cut`: the engine says the chat's last turn was cut off (`ChatView::cut`); only an asleep
    /// chat can be cut off.
    pub fn of(state: &str, asks: u32, unseen: bool, cut: bool) -> Phase {
        match state {
            _ if asks > 0 => Phase::Waiting,
            "working" => Phase::Working,
            "terminal" => Phase::Terminal,
            "new" => Phase::New,
            "asleep" if cut => Phase::Cut,
            _ if unseen => Phase::Done,
            "idle" => Phase::Idle,
            _ => Phase::Asleep,
        }
    }

    /// The phase in a word, as a pointer over its mark reads it.
    pub fn word(self) -> &'static str {
        match self {
            Phase::Waiting => "Needs you",
            Phase::Working => "Working",
            Phase::Done => "Done, not seen yet",
            Phase::Idle => "Idle",
            Phase::Asleep => "Asleep",
            Phase::Cut => "Cut off mid-turn, asleep",
            Phase::Terminal => "In a terminal",
            Phase::New => "New",
        }
    }
}

/// How a turn ended, as far as the events say.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum How {
    /// It finished.
    Finished,
    /// It stopped before it finished (`error_during_execution`).
    Stopped,
    /// Its result was an error.
    Failed,
    /// Claude's usage limit stopped it: a limit said `rejected` in the turn.
    Limit,
    /// Relay restarted under it.
    Restart,
    /// Its agent stopped by itself, with what it printed last.
    Exited,
    /// Its model was unloaded under it.
    Unloaded,
    /// Its chat was closed (or parked) before it finished.
    Closed,
    /// Its agent went and nothing said how: its events simply stop.
    Unrecorded,
}

/// The line above the field of a chat at rest: how its last turn ended.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Rest {
    /// "Done", "Stopped", "Failed", "Cut off" (its agent went in the middle of the turn), "Closed"
    /// (the person closed it in the middle), "Ended" (nothing said how: no agent runs for it, and
    /// its events stop without an end).
    pub word: &'static str,
    pub how: How,
    /// What came with the end: a failure's error, what an agent that stopped by itself last said.
    pub detail: Option<String>,
    /// When it ended, as the event says; for a turn cut off, the last thing it did (the engine may
    /// have noticed days later).
    pub at: String,
    /// What the turn took, in milliseconds; 0 when not known.
    pub took: u64,
    /// The agent's own calls in it.
    pub calls: usize,
}

impl Rest {
    /// How the turn ended, in words: when (`when`, the time of day as the window reads it), and
    /// what the chat does next. `asleep`: no agent runs for the chat.
    pub fn words(&self, asleep: bool, when: &str) -> String {
        let next = if asleep { "it carries on when you write" } else { "its agent waits for the next message" };
        let cut = format!("Cut off mid-turn (last activity {when})");
        // A time of day, or an earlier day: "at 14:32", "on Mon 14:32", "on Dec 14".
        let at = format!("{} {when}", if when.starts_with(char::is_uppercase) { "on" } else { "at" });
        match (self.how, &self.detail) {
            (How::Finished, _) => format!("Finished {at}; {next}."),
            (How::Stopped, _) => format!("Stopped {at} before it finished; {next}."),
            (How::Failed, Some(error)) => format!("Failed {at}: {error}; {next}."),
            (How::Failed, None) => format!("Failed {at}; {next}."),
            (How::Limit, _) => format!("Stopped {at}: Claude's usage limit; {next}."),
            (How::Restart, _) => format!("{cut}: Relay restarted under it; {next}."),
            (How::Exited, Some(last)) => format!("{cut}: the agent stopped by itself: {last}; {next}."),
            (How::Exited, None) => format!("{cut}: the agent stopped by itself; {next}."),
            (How::Unloaded, _) => format!("{cut}: its model was unloaded; {next}."),
            (How::Closed, _) => format!("Closed mid-turn (last activity {when}); {next}."),
            (How::Unrecorded, _) => format!("No end was recorded after {when}, so the turn may have been cut off; {next}."),
        }
    }
}

/// How the last turn ended; `None` while one runs, or before anything was said.
pub fn rest(screen: &Screen) -> Option<Rest> {
    if screen.working {
        return None;
    }
    let mut items = screen.items.iter().rev().filter(|item| item.parent.is_none());
    // What may follow a turn's end and is no turn: the engine's `ended` (it restarted, or the chat
    // was closed, after the turn was done), a limit, a note. The turn is the one before them. The
    // newest `ended` is the one that says how the agent went; a rejected limit in the turn says it
    // was the usage limit that stopped it.
    let (mut ended, mut limited, mut last) = (None, false, None);
    for item in items.by_ref() {
        match &item.kind {
            ItemKind::Ended { why, detail } => {
                ended.get_or_insert((why.as_str(), detail.clone()));
            }
            ItemKind::Limit { status, .. } => limited |= status == "rejected",
            ItemKind::Note { .. } => {}
            _ => {
                last = Some(item);
                break;
            }
        }
    }
    let last = last?;
    // A turn whose end was never said: its agent went under it, or Relay did, or it was read from a
    // log or no agent runs for it now ("Ended"). It ended with the last thing in it, not when the
    // engine noticed, which may be days later.
    let ends = matches!(last.kind, ItemKind::Done { .. });
    let (mut calls, mut began, mut limited_turn) = (0, None, limited);
    for item in (!ends).then_some(last).into_iter().chain(items) {
        match &item.kind {
            ItemKind::Done { .. } | ItemKind::Ended { .. } => break,
            ItemKind::Call { name, .. } => calls += usize::from(name != "relay.load" && name != "relay.checkout"),
            ItemKind::Limit { status, .. } => limited_turn |= status == "rejected",
            _ => {}
        }
        began = Some(&item.at);
        if matches!(item.kind, ItemKind::User { .. }) {
            break;
        }
    }
    let (word, how, ms, detail) = match &last.kind {
        ItemKind::Done { ok: true, ms, .. } => ("Done", How::Finished, *ms, None),
        ItemKind::Done { ms, error, .. } if limited_turn => ("Stopped", How::Limit, *ms, error.clone()),
        ItemKind::Done { stop, ms, .. } if stop == "error_during_execution" => ("Stopped", How::Stopped, *ms, None),
        ItemKind::Done { ms, error, .. } => ("Failed", How::Failed, *ms, error.clone()),
        _ => {
            let (word, how, detail) = match &ended {
                Some(("restart", _)) => ("Cut off", How::Restart, None),
                Some(("exited", detail)) => ("Cut off", How::Exited, detail.clone()),
                Some(("unloaded", _)) => ("Cut off", How::Unloaded, None),
                Some(("closed", _)) => ("Closed", How::Closed, None),
                Some(_) => ("Cut off", How::Exited, None),
                None => ("Ended", How::Unrecorded, None),
            };
            (word, how, 0, detail)
        }
    };
    // A turn that said nothing of its length: from its start to its end.
    let took = match (ms, began) {
        (0, Some(began)) => millis(&last.at).zip(millis(began)).map_or(0, |(end, began)| (end - began).max(0) as u64),
        (ms, _) => ms,
    };
    Some(Rest { word, how, detail, at: last.at.clone(), took, calls })
}

/// How full the chat's context is, as its last turn to say so left it.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Context {
    pub used: u64,
    /// The most it holds.
    pub window: u64,
    /// When Claude last made it smaller (`compacted`), in the turn measured or after it.
    pub compacted: Option<String>,
    /// That was after the turn measured: `used` is what it held before, more than it holds now.
    pub since: bool,
}

impl Context {
    pub fn share(&self) -> f64 {
        if self.window == 0 { 0. } else { (self.used as f64 / self.window as f64).min(1.) }
    }
}

/// The chat's context; `None` before a turn said how full it is (a model of this PC, a log).
pub fn context(screen: &Screen) -> Option<Context> {
    let mut items = screen.items.iter().rev().filter(|item| item.parent.is_none());
    let mut compacted = None;
    let compaction = |item: &crate::screen::Item| matches!(&item.kind, ItemKind::Note { kind, .. } if kind == "compacted");
    for item in items.by_ref() {
        match &item.kind {
            _ if compaction(item) && compacted.is_none() => compacted = Some(item.at.clone()),
            ItemKind::Done { context, window, .. } if *context > 0 && *window > 0 => {
                let (used, window, since) = (*context, *window, compacted.is_some());
                // Else one in the turn it measured, which ends at the turn before.
                if compacted.is_none() {
                    compacted = items.take_while(|item| !matches!(item.kind, ItemKind::Done { .. })).find(|item| compaction(item)).map(|item| item.at.clone());
                }
                return Some(Context { used, window, compacted, since });
            }
            _ => {}
        }
    }
    None
}

/// A count of tokens as the ring's card reads it: "830", "21.1K", "1M".
pub fn tokens(n: u64) -> String {
    match n {
        n if n >= 1_000_000 && n % 1_000_000 == 0 => format!("{}M", n / 1_000_000),
        n if n >= 1_000_000 => format!("{:.1}M", n as f64 / 1e6),
        n if n >= 1_000 && n % 1_000 == 0 => format!("{}K", n / 1_000),
        n if n >= 1_000 => format!("{:.1}K", n as f64 / 1e3),
        n => n.to_string(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{Event, Who};

    fn at(second: u32) -> String {
        format!("2026-12-15T10:{:02}:{:02}.000000000Z", second / 60, second % 60)
    }
    fn screen(events: &[Event]) -> Screen {
        let times: Vec<String> = (0..events.len() as u32).map(at).collect();
        Screen::of(events.iter().enumerate().map(|(n, event)| (n as i64 + 1, times[n].as_str(), event)))
    }
    fn user() -> Event {
        Event::User { text: "Go".into(), from: Who::Person, about: None, pictures: Vec::new() }
    }
    fn call(id: &str) -> Event {
        Event::Call { parent: None, id: id.into(), name: "Read".into(), summary: String::new(), input: serde_json::Value::Null, plus: 0, minus: 0 }
    }
    fn done(ok: bool, stop: &str, ms: u64, context: u64) -> Event {
        Event::Done { ok, stop: stop.into(), error: None, ms, turns: 1, cost: None, tokens_in: 0, tokens_out: 0, context, window: if context > 0 { 400_000 } else { 0 } }
    }

    #[test]
    fn a_phase_puts_what_waits_for_the_person_first_and_tells_idle_from_asleep() {
        assert_eq!(Phase::of("working", 1, false, false), Phase::Waiting);
        assert_eq!(Phase::of("working", 0, true, false), Phase::Working);
        assert_eq!(Phase::of("idle", 0, true, false), Phase::Done);
        assert_eq!(Phase::of("asleep", 0, true, false), Phase::Done);
        assert_eq!(Phase::of("idle", 0, false, false), Phase::Idle);
        assert_eq!(Phase::of("asleep", 0, false, false), Phase::Asleep);
        assert_eq!(Phase::of("terminal", 0, true, false), Phase::Terminal);
        assert_eq!(Phase::of("new", 0, false, false), Phase::New);
        // Cut off is what an asleep chat says of its last turn, ahead of the unseen mark; an agent
        // that runs is never cut off.
        assert_eq!(Phase::of("asleep", 0, true, true), Phase::Cut);
        assert_eq!(Phase::of("asleep", 0, false, true), Phase::Cut);
        assert_eq!(Phase::of("idle", 0, false, true), Phase::Idle);
        assert_eq!(Phase::of("asleep", 1, false, true), Phase::Waiting);
    }

    /// The line at rest of `events`, as `(word, how, at, took, calls)`.
    fn at_rest(events: &[Event]) -> Option<(&'static str, How, String, u64, usize)> {
        rest(&screen(events)).map(|r| (r.word, r.how, r.at, r.took, r.calls))
    }

    #[test]
    fn a_chat_at_rest_says_how_its_last_turn_ended_and_what_it_took() {
        let mut events = vec![user(), call("a"), call("b")];
        assert_eq!(rest(&screen(&events)), None, "no line of rest while a turn runs");
        events.push(done(true, "success", 4_000, 0));
        assert_eq!(at_rest(&events), Some(("Done", How::Finished, at(3), 4_000, 2)));
        events.extend([user(), done(false, "error_during_execution", 900, 0)]);
        assert_eq!(at_rest(&events).map(|r| (r.0, r.4)), Some(("Stopped", 0)), "only the last turn's calls");
        // An engine restarted after the turn was done: the turn was still done.
        let restarted = [user(), call("a"), done(true, "success", 4_000, 0), Event::Limit { status: "allowed_warning".into(), kind: "five_hour".into(), resets_at: None }, Event::Ended { why: "restart".into(), detail: None }];
        assert_eq!(at_rest(&restarted), Some(("Done", How::Finished, at(2), 4_000, 1)));
        // An agent gone in the middle of a turn: from its start to the last thing in it, not to
        // when the engine said so, which may be days later.
        let cut = [user(), call("a"), Event::Ended { why: "restart".into(), detail: None }];
        assert_eq!(at_rest(&cut), Some(("Cut off", How::Restart, at(1), 1_000, 1)));
        assert_eq!(rest(&screen(&[Event::Ended { why: "closed".into(), detail: None }])), None, "nothing was said");
        // A chat whose agent is gone with no end said: its line rests too, once the engine says so.
        let mut gone = screen(&[user(), call("a")]);
        gone.agent_gone();
        assert_eq!(rest(&gone).map(|r| (r.word, r.how, r.at, r.took, r.calls)), Some(("Ended", How::Unrecorded, at(1), 1_000, 1)), "the last turn, not the one before it");
        assert!(crate::status(&gone).is_none());
    }

    /// The end of a turn that was cut, read from what each kind of end says of how the agent went.
    #[test]
    fn a_turn_cut_off_says_how_its_agent_went_and_what_it_did_next() {
        let exited = [user(), call("a"), Event::Ended { why: "exited".into(), detail: Some("exit code 1".into()) }];
        assert_eq!(rest(&screen(&exited)).map(|r| (r.word, r.how, r.detail)), Some(("Cut off", How::Exited, Some("exit code 1".into()))));
        let closed = [user(), call("a"), Event::Ended { why: "closed".into(), detail: None }];
        assert_eq!(rest(&screen(&closed)).map(|r| (r.word, r.how)), Some(("Closed", How::Closed)), "the person closed it, not the agent");
        let unloaded = [user(), call("a"), Event::Ended { why: "unloaded".into(), detail: None }];
        assert_eq!(rest(&screen(&unloaded)).map(|r| r.how), Some(How::Unloaded));
        // The usage limit stopped the turn: its result was an error, and a limit was said in it.
        let limit = [user(), Event::Limit { status: "rejected".into(), kind: "five_hour".into(), resets_at: None }, call("a"), done(false, "error_during_execution", 900, 0)];
        let limited = rest(&screen(&limit)).unwrap();
        assert_eq!((limited.word, limited.how), ("Stopped", How::Limit));
        let failed = [user(), call("a"), done(false, "error_max_turns", 900, 0)];
        assert_eq!(rest(&screen(&failed)).map(|r| r.how), Some(How::Failed));
        // Nothing said how it ended: the events simply stop.
        assert_eq!(rest(&screen(&[user(), call("a")])).map(|r| (r.word, r.how)), None, "a turn running has no line at rest");
        let mut gone = screen(&[user(), call("a")]);
        gone.agent_gone();
        assert_eq!(rest(&gone).map(|r| (r.word, r.how)), Some(("Ended", How::Unrecorded)));
        // The words of the line, as the window puts them after the time of day.
        let words = |events: &[Event], asleep| rest(&screen(events)).unwrap().words(asleep, "14:32");
        assert_eq!(words(&limit, true), "Stopped at 14:32: Claude's usage limit; it carries on when you write.");
        assert_eq!(words(&exited, true), "Cut off mid-turn (last activity 14:32): the agent stopped by itself: exit code 1; it carries on when you write.");
        assert_eq!(words(&[user(), call("a"), Event::Ended { why: "restart".into(), detail: None }], true), "Cut off mid-turn (last activity 14:32): Relay restarted under it; it carries on when you write.");
        assert_eq!(words(&[user(), done(true, "success", 1, 0)], false), "Finished at 14:32; its agent waits for the next message.");
        assert_eq!(words(&[user(), done(true, "success", 1, 0)], true), "Finished at 14:32; it carries on when you write.");
        assert_eq!(rest(&screen(&[user(), done(true, "success", 1, 0)])).unwrap().words(true, "Dec 14"), "Finished on Dec 14; it carries on when you write.");
    }

    #[test]
    fn the_context_is_the_last_turn_that_measured_it() {
        assert_eq!(context(&screen(&[user(), done(true, "success", 1, 0)])), None, "a turn that said nothing of it");
        let compacted = || Event::Note { kind: "compacted".into(), text: String::new() };
        // Compacted after the turn measured: the figure is from before.
        let events = [user(), done(true, "success", 1, 109_200), user(), compacted(), done(true, "success", 1, 0)];
        let got = context(&screen(&events)).unwrap();
        assert_eq!((got.used, got.window, got.compacted.clone(), got.since), (109_200, 400_000, Some(at(3)), true));
        assert!((got.share() - 0.273).abs() < 0.001);
        // Compacted in the turn measured, and once in a turn before it, which is not looked for.
        let events = [user(), compacted(), done(true, "success", 1, 0), user(), compacted(), done(true, "success", 1, 50_000)];
        let got = context(&screen(&events)).unwrap();
        assert_eq!((got.used, got.compacted, got.since), (50_000, Some(at(4)), false));
        let events = [user(), compacted(), done(true, "success", 1, 0), user(), done(true, "success", 1, 50_000)];
        assert_eq!(context(&screen(&events)).unwrap().compacted, None);
        assert_eq!((tokens(830), tokens(21_100), tokens(400_000), tokens(1_000_000)), ("830".into(), "21.1K".into(), "400K".into(), "1M".into()));
    }
}
