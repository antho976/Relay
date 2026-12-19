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
    /// It runs in a terminal.
    Terminal,
    /// Nothing was said in it yet.
    New,
}

impl Phase {
    pub fn of(state: &str, asks: u32, unseen: bool) -> Phase {
        match state {
            _ if asks > 0 => Phase::Waiting,
            "working" => Phase::Working,
            "terminal" => Phase::Terminal,
            "new" => Phase::New,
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
            Phase::Terminal => "In a terminal",
            Phase::New => "New",
        }
    }
}

/// The line above the field of a chat at rest: how its last turn ended.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Rest {
    /// "Done", "Stopped", "Failed", "Cut off" (its agent went in the middle of the turn), "Ended"
    /// (nothing said how: no agent runs for it, and its events stop without an end).
    pub word: &'static str,
    /// When it ended, as the event says.
    pub at: String,
    /// What the turn took, in milliseconds; 0 when not known.
    pub took: u64,
    /// The agent's own calls in it.
    pub calls: usize,
}

/// How the last turn ended; `None` while one runs, or before anything was said.
pub fn rest(screen: &Screen) -> Option<Rest> {
    if screen.working {
        return None;
    }
    let mut items = screen.items.iter().rev().filter(|item| item.parent.is_none());
    // What may follow a turn's end and is no turn: the engine's `ended` (it restarted, or the chat
    // was closed, after the turn was done), a limit, a note. The turn is the one before them.
    let (mut gone, mut last) = (false, None);
    for item in items.by_ref() {
        match &item.kind {
            ItemKind::Ended { .. } => gone = true,
            ItemKind::Limit { .. } | ItemKind::Note { .. } => {}
            _ => {
                last = Some(item);
                break;
            }
        }
    }
    let last = last?;
    // A turn whose end was never said: its agent went under it (`ended` after it, "Cut off"), or
    // it was read from a log or no agent runs for it now ("Ended"). It ended with the last thing in
    // it, not when the engine noticed, which may be days later.
    let (word, ms, unended) = match &last.kind {
        ItemKind::Done { ok: true, ms, .. } => ("Done", *ms, None),
        ItemKind::Done { stop, ms, .. } if stop == "error_during_execution" => ("Stopped", *ms, None),
        ItemKind::Done { ms, .. } => ("Failed", *ms, None),
        _ => (if gone { "Cut off" } else { "Ended" }, 0, Some(last)),
    };
    let (mut calls, mut began) = (0, None);
    for item in unended.into_iter().chain(items) {
        match &item.kind {
            ItemKind::Done { .. } | ItemKind::Ended { .. } => break,
            ItemKind::Call { name, .. } => calls += usize::from(name != "relay.load" && name != "relay.checkout"),
            _ => {}
        }
        began = Some(&item.at);
        if matches!(item.kind, ItemKind::User { .. }) {
            break;
        }
    }
    // A turn that said nothing of its length: from its start to its end.
    let took = match (ms, began) {
        (0, Some(began)) => millis(&last.at).zip(millis(began)).map_or(0, |(end, began)| (end - began).max(0) as u64),
        (ms, _) => ms,
    };
    Some(Rest { word, at: last.at.clone(), took, calls })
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
        assert_eq!(Phase::of("working", 1, false), Phase::Waiting);
        assert_eq!(Phase::of("working", 0, true), Phase::Working);
        assert_eq!(Phase::of("idle", 0, true), Phase::Done);
        assert_eq!(Phase::of("asleep", 0, true), Phase::Done);
        assert_eq!(Phase::of("idle", 0, false), Phase::Idle);
        assert_eq!(Phase::of("asleep", 0, false), Phase::Asleep);
        assert_eq!(Phase::of("terminal", 0, true), Phase::Terminal);
        assert_eq!(Phase::of("new", 0, false), Phase::New);
    }

    #[test]
    fn a_chat_at_rest_says_how_its_last_turn_ended_and_what_it_took() {
        let mut events = vec![user(), call("a"), call("b")];
        assert_eq!(rest(&screen(&events)), None, "no line of rest while a turn runs");
        events.push(done(true, "success", 4_000, 0));
        assert_eq!(rest(&screen(&events)), Some(Rest { word: "Done", at: at(3), took: 4_000, calls: 2 }));
        events.extend([user(), done(false, "error_during_execution", 900, 0)]);
        assert_eq!(rest(&screen(&events)).map(|r| (r.word, r.calls)), Some(("Stopped", 0)), "only the last turn's calls");
        // An engine restarted after the turn was done: the turn was still done.
        let restarted = [user(), call("a"), done(true, "success", 4_000, 0), Event::Limit { status: "allowed_warning".into(), kind: "five_hour".into(), resets_at: None }, Event::Ended { why: "restart".into(), detail: None }];
        assert_eq!(rest(&screen(&restarted)), Some(Rest { word: "Done", at: at(2), took: 4_000, calls: 1 }));
        // An agent gone in the middle of a turn: from its start to the last thing in it, not to
        // when the engine said so, which may be days later.
        let cut = [user(), call("a"), Event::Ended { why: "restart".into(), detail: None }];
        assert_eq!(rest(&screen(&cut)), Some(Rest { word: "Cut off", at: at(1), took: 1_000, calls: 1 }));
        assert_eq!(rest(&screen(&[Event::Ended { why: "closed".into(), detail: None }])), None, "nothing was said");
        // A chat whose agent is gone with no end said: its line rests too, once the engine says so.
        let mut gone = screen(&[user(), call("a")]);
        gone.agent_gone();
        assert_eq!(rest(&gone), Some(Rest { word: "Ended", at: at(1), took: 1_000, calls: 1 }), "the last turn, not the one before it");
        assert!(crate::status(&gone).is_none());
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
