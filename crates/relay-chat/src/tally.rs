//! What a chat took: its time split three ways, its tokens, its calls and its helpers, counted
//! from its events in one pass.

use crate::{millis, Event};
use serde::{Deserialize, Serialize};
use std::collections::{HashMap, HashSet};

/// A helper (a sub-agent) as last heard of.
#[derive(Debug, Clone, Default, PartialEq, Eq, Serialize, Deserialize)]
pub struct Helper {
    /// The call that started it.
    pub id: String,
    /// `started`, `working`, then `completed`, `failed` or `stopped`.
    pub state: String,
    pub kind: String,
    pub description: String,
    /// The model the call asked for (`haiku`, `opus`, a full name), when it named one.
    #[serde(default)]
    pub model: String,
    /// The tool it used last.
    pub tool: Option<String>,
    pub tokens: u64,
    pub tools: u64,
    pub ms: u64,
}

/// The call that took longest.
#[derive(Debug, Clone, Default, PartialEq, Eq, Serialize, Deserialize)]
pub struct Slowest {
    pub name: String,
    pub summary: String,
    pub ms: u64,
}

#[derive(Debug, Clone, Default, PartialEq, Eq, Serialize, Deserialize)]
pub struct Tally {
    /// Turns begun.
    pub turns: u64,
    /// Turns that said what they took (a session read from a terminal's log says nothing):
    /// the tokens below are theirs alone.
    pub measured: u64,
    /// Time in turns by what held it: the model thinking and writing, calls running, and an
    /// ask waiting for the person. Counted between events, so each moment is in one of them.
    pub model_ms: u64,
    pub tools_ms: u64,
    pub waiting_ms: u64,
    /// Tokens read (cached ones included) and written.
    pub tokens_in: u64,
    pub tokens_out: u64,
    /// The agent's own calls; a helper's are in its `tools`.
    pub calls: u64,
    /// Calls that answered with an error.
    pub failed: u64,
    /// Asks the person said no to.
    pub refused: u64,
    pub slowest: Option<Slowest>,
    /// The helpers of the turn under way, or of the last one.
    pub helpers: Vec<Helper>,
    #[serde(skip)]
    last: Option<i64>,
    #[serde(skip)]
    in_turn: bool,
    /// Calls that have not answered: when each began, and what it is.
    #[serde(skip)]
    open: HashMap<String, (Option<i64>, String, String)>,
    /// The model each helper's call named, by the call's id: a helper's event says none.
    #[serde(skip)]
    models: HashMap<String, String>,
    #[serde(skip)]
    asks: HashSet<String>,
}

impl Tally {
    /// The tally of `events`, each `(at, event)` in order.
    pub fn of<'a>(events: impl IntoIterator<Item = (&'a str, &'a Event)>) -> Tally {
        let mut tally = Tally::default();
        for (at, event) in events {
            tally.apply(at, event);
        }
        tally
    }

    /// The time since the last event goes to what held it. `quiet`: also when nothing was
    /// asked and no call ran, which is the model's time.
    fn pass(&mut self, now: Option<i64>, quiet: bool) {
        let Some(now) = now else { return };
        let span = self.last.map_or(0, |last| (now - last).max(0) as u64);
        if !self.asks.is_empty() {
            self.waiting_ms += span;
        } else if !self.open.is_empty() {
            self.tools_ms += span;
        } else if self.in_turn && quiet {
            self.model_ms += span;
        }
        self.last = Some(now);
    }

    fn rest(&mut self) {
        self.in_turn = false;
        self.open.clear();
        self.asks.clear();
    }

    pub fn apply(&mut self, at: &str, event: &Event) {
        let now = millis(at);
        match event {
            // A log read from a terminal never says a turn is over, so the quiet before new
            // words is not counted: it is the person's own time more often than the model's.
            Event::User { .. } => {
                self.pass(now, false);
                if !self.in_turn {
                    self.in_turn = true;
                    self.turns += 1;
                    self.helpers.clear();
                }
            }
            // Nobody knows when the process went.
            Event::Ended { .. } => {
                self.rest();
                self.pass(now, false);
            }
            _ => self.pass(now, true),
        }
        match event {
            Event::Call { parent: None, id, name, summary, input, .. } => {
                self.calls += 1;
                self.open.insert(id.clone(), (now, name.clone(), summary.clone()));
                if let (true, Some(model)) = (matches!(name.as_str(), "Agent" | "Task"), input["model"].as_str()) {
                    self.models.insert(id.clone(), model.to_string());
                }
            }
            Event::Output { id, error, .. } => {
                if let Some((began, name, summary)) = self.open.remove(id) {
                    self.failed += u64::from(*error);
                    let ms = now.zip(began).map_or(0, |(now, began)| (now - began).max(0) as u64);
                    if self.slowest.as_ref().is_none_or(|slowest| ms > slowest.ms) {
                        self.slowest = Some(Slowest { name, summary, ms });
                    }
                }
            }
            Event::Helper { id, state, kind, description, tool, tokens, tools, ms } => {
                let at = self.helpers.iter().position(|helper| &helper.id == id).unwrap_or_else(|| {
                    self.helpers.push(Helper { id: id.clone(), ..Helper::default() });
                    self.helpers.len() - 1
                });
                let helper = &mut self.helpers[at];
                helper.state = state.clone();
                if let Some(model) = self.models.get(id) {
                    helper.model = model.clone();
                }
                // Later lines repeat less than the first: what one leaves out stays.
                if !kind.is_empty() {
                    helper.kind = kind.clone();
                }
                if !description.is_empty() {
                    helper.description = description.clone();
                }
                if tool.is_some() {
                    helper.tool = tool.clone();
                }
                (helper.tokens, helper.tools, helper.ms) = (helper.tokens.max(*tokens), helper.tools.max(*tools), helper.ms.max(*ms));
            }
            Event::Ask { id, .. } => {
                self.asks.insert(id.clone());
            }
            Event::Answered { id, allow, .. } => {
                if self.asks.remove(id) && !allow {
                    self.refused += 1;
                }
            }
            Event::Done { tokens_in, tokens_out, .. } => {
                self.measured += 1;
                self.tokens_in += tokens_in;
                self.tokens_out += tokens_out;
                self.rest();
            }
            _ => {}
        }
    }

    /// Counts a turn under way up to `now` (milliseconds since the epoch): for a chat whose
    /// agent is known to be working.
    pub fn until(&mut self, now: i64) {
        if self.in_turn {
            self.pass(Some(now), true);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::Who;
    use serde_json::Value;

    fn at(second: u32) -> String {
        format!("2026-12-15T10:{:02}:{:02}.000Z", second / 60, second % 60)
    }

    fn user() -> Event {
        Event::User { text: "Fix it".into(), from: Who::Person, about: None, pictures: Vec::new() }
    }

    fn call(id: &str, name: &str) -> Event {
        Event::Call { parent: None, id: id.into(), name: name.into(), summary: format!("{name} this"), input: Value::Null, plus: 0, minus: 0 }
    }

    fn output(id: &str, error: bool) -> Event {
        Event::Output { parent: None, id: id.into(), error, text: String::new(), pictures: Vec::new() }
    }

    fn done() -> Event {
        Event::Done { ok: true, stop: "success".into(), error: None, ms: 0, turns: 1, cost: None, tokens_in: 1000, tokens_out: 50, context: 0, window: 0 }
    }

    #[test]
    fn every_moment_of_a_turn_is_the_models_a_calls_or_the_persons() {
        let ask = Event::Ask { id: "a1".into(), source: "agent".into(), tool: None, call: Some("c2".into()), title: String::new(), input: Value::Null, reason: None };
        let no = Event::Answered { id: "a1".into(), allow: false, reason: None };
        let events = [
            (at(0), user()),
            (at(4), call("c1", "Bash")), (at(5), call("c2", "Edit")),    // two calls at once are one stretch
            (at(10), output("c1", true)),
            (at(11), ask), (at(41), no),                                // 30 s waiting, inside a call
            (at(42), output("c2", false)),
            (at(50), done()),
            (at(600), user()),                                          // the quiet between turns is nobody's
            (at(603), done()),
        ];
        let tally = Tally::of(events.iter().map(|(at, event)| (at.as_str(), event)));
        assert_eq!((tally.turns, tally.measured, tally.calls, tally.failed, tally.refused), (2, 2, 2, 1, 1));
        assert_eq!((tally.model_ms, tally.tools_ms, tally.waiting_ms), (4_000 + 8_000 + 3_000, 7_000 + 1_000, 30_000));
        assert_eq!((tally.tokens_in, tally.tokens_out), (2000, 100));
        assert_eq!(tally.slowest, Some(Slowest { name: "Edit".into(), summary: "Edit this".into(), ms: 37_000 }));
    }

    #[test]
    fn a_log_that_never_says_done_does_not_count_the_person_away_and_a_turn_under_way_counts_to_now() {
        let said = Event::Text { parent: None, text: "Done.".into() };
        let events = [(at(0), user()), (at(6), said.clone()), (at(900), user()), (at(905), said)];
        let mut tally = Tally::of(events.iter().map(|(at, event)| (at.as_str(), event)));
        assert_eq!((tally.turns, tally.measured, tally.model_ms), (1, 0, 11_000));
        tally.until(millis(&at(910)).unwrap());
        assert_eq!(tally.model_ms, 16_000);
        // A process that went takes its unanswered calls with it, and its last stretch is not counted.
        let gone = [(at(0), user()), (at(2), call("c1", "Bash")), (at(500), Event::Ended { why: "restart".into(), detail: None }), (at(510), user())];
        let mut tally = Tally::of(gone.iter().map(|(at, event)| (at.as_str(), event)));
        tally.until(millis(&at(512)).unwrap());
        assert_eq!((tally.turns, tally.model_ms, tally.tools_ms), (2, 2_000 + 2_000, 0));
    }

    #[test]
    fn helpers_are_the_last_turns_each_as_last_heard_of() {
        let helper = |id: &str, state: &str, description: &str, tokens: u64| Event::Helper {
            id: id.into(), state: state.into(), kind: if description.is_empty() { String::new() } else { "Explore".into() }, description: description.into(),
            tool: None, tokens, tools: tokens / 100, ms: tokens,
        };
        let events = [
            (at(0), user()), (at(1), helper("old", "started", "Read the old code", 0)), (at(9), done()),
            (at(20), user()), (at(21), helper("h1", "started", "Find the callers", 0)), (at(25), helper("h1", "working", "", 900)), (at(30), helper("h1", "completed", "", 400)),
        ];
        let tally = Tally::of(events.iter().map(|(at, event)| (at.as_str(), event)));
        assert_eq!(tally.helpers, [Helper { id: "h1".into(), state: "completed".into(), kind: "Explore".into(), description: "Find the callers".into(), model: String::new(), tool: None, tokens: 900, tools: 9, ms: 900 }]);
        let wire = serde_json::to_value(&tally).unwrap();
        assert!(wire.get("open").is_none() && wire.get("models").is_none() && wire["helpers"][0]["tokens"] == 900);
    }

    #[test]
    fn a_helper_takes_the_model_its_call_named() {
        let agent = Event::Call { parent: None, id: "h2".into(), name: "Agent".into(), summary: "Explore".into(), input: serde_json::json!({"model": "haiku"}), plus: 0, minus: 0 };
        let events = [
            (at(0), user()), (at(1), agent), (at(2), Event::Helper { id: "h2".into(), state: "started".into(), kind: "Explore".into(), description: "Read the docs".into(), tool: None, tokens: 0, tools: 0, ms: 0 }),
        ];
        let tally = Tally::of(events.iter().map(|(at, event)| (at.as_str(), event)));
        assert_eq!(tally.helpers[0].model, "haiku");
        assert_eq!(tally.calls, 1);
    }
}
