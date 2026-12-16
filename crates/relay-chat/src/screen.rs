//! What a chat's screen shows, worked out from its events.
//!
//! A screen built from the events as they arrive and one built later from the stored ones are
//! the same, although the stored ones no longer hold the partial events a finished block took
//! the place of: a finished block is always a new item at the end, with its own event's number
//! and time, whether or not it was seen being written. That is what "nothing shown is lost" is
//! checked against after the engine restarts.

use crate::{Block, Event, Parent, Piece, Who};
use serde_json::Value;

/// Where a call stands.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum CallState {
    /// Its input is being written.
    Writing,
    /// It waits for the person's yes.
    Asking,
    Running,
    Done,
    Failed,
    /// Its turn ended, or its agent went, before it answered.
    Cut,
}

/// A call's helper (a sub-agent), as last heard of.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct HelperView {
    pub state: String,
    pub kind: String,
    pub description: String,
    pub tool: Option<String>,
    pub tokens: u64,
    pub tools: u64,
    pub ms: u64,
}

#[derive(Debug, Clone, PartialEq)]
pub enum ItemKind {
    User { text: String, from: Who, about: Option<String>, pictures: Vec<String> },
    /// `partial`: still being written, or cut off there when its turn is over.
    Text { text: String, partial: bool },
    Thought { text: String, tokens: u64, ms: Option<u64>, partial: bool },
    Call {
        id: String,
        name: String,
        summary: String,
        input: Value,
        /// Its input as JSON text, while it is written.
        writing: String,
        state: CallState,
        output: Option<String>,
        helper: Option<HelperView>,
        /// Lines it adds and takes away, for an edit or a write.
        plus: u32,
        minus: u32,
        /// When it answered.
        done_at: Option<String>,
    },
    Ask { id: String, source: String, tool: Option<String>, call: Option<String>, title: String, input: Value, reason: Option<String>, answer: Option<(bool, Option<String>)> },
    Limit { status: String, kind: String, resets_at: Option<i64> },
    Note { kind: String, text: String },
    /// A turn's end: how it went and what it took.
    Done { ok: bool, stop: String, error: Option<String>, ms: u64, tokens_in: u64, tokens_out: u64 },
    Ended { why: String, detail: Option<String> },
}

/// One thing on the screen, in order.
#[derive(Debug, Clone, PartialEq)]
pub struct Item {
    /// The number and time of the event that made it (for a finished block, the finished one).
    pub seq: i64,
    pub at: String,
    /// The call it sits under, for a helper's.
    pub parent: Parent,
    pub kind: ItemKind,
}

/// The one line of what is happening now.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Doing {
    /// `Bash`, `Edit`, …; `thinking`, `writing` or `working` when no call is under way.
    pub what: String,
    /// What it acts on: a call's summary.
    pub on: String,
    /// Since when (the item's time).
    pub since: String,
    /// It waits for the person.
    pub asking: bool,
}

#[derive(Debug, Clone, PartialEq, Default)]
pub struct Screen {
    pub items: Vec<Item>,
    /// A turn is under way.
    pub working: bool,
    /// The agent as it last started: `(model, agent_ref)`.
    pub agent: Option<(String, String)>,
    /// The number of the last event applied.
    pub seq: i64,
    /// The blocks being written: `(parent, index)` and their item's number.
    open: Vec<(Parent, u32, i64)>,
}

impl Screen {
    /// The screen of `events`, each `(seq, at, event)` in order.
    pub fn of<'a>(events: impl IntoIterator<Item = (i64, &'a str, &'a Event)>) -> Screen {
        let mut screen = Screen::default();
        for (seq, at, event) in events {
            screen.apply(seq, at, event);
        }
        screen
    }

    pub fn apply(&mut self, seq: i64, at: &str, event: &Event) {
        self.seq = seq;
        let item = |parent: &Parent, kind: ItemKind| Item { seq, at: at.to_string(), parent: parent.clone(), kind };
        match event {
            Event::User { text, from, about, pictures } => {
                self.items.push(item(&None, ItemKind::User { text: text.clone(), from: *from, about: about.clone(), pictures: pictures.clone() }));
                self.working = true;
            }
            Event::Started { agent_ref, model, .. } => self.agent = Some((model.clone(), agent_ref.clone())),
            Event::Open { parent, index, block } => {
                self.own(parent);
                self.open.push((parent.clone(), *index, seq));
                self.items.push(item(parent, match block {
                    Block::Text => ItemKind::Text { text: String::new(), partial: true },
                    Block::Thinking => ItemKind::Thought { text: String::new(), tokens: 0, ms: None, partial: true },
                    Block::Call { id, name } => ItemKind::Call {
                        id: id.clone(), name: name.clone(), summary: String::new(), input: Value::Null, writing: String::new(),
                        state: CallState::Writing, output: None, helper: None, plus: 0, minus: 0, done_at: None,
                    },
                }));
            }
            Event::Delta { parent, index, piece, text } => {
                self.own(parent);
                let found = self.open.iter().find(|(p, i, _)| p == parent && i == index).map(|(_, _, seq)| *seq);
                // A page that begins in the middle of a block has its pieces without its start.
                let at_seq = found.unwrap_or_else(|| {
                    self.open.push((parent.clone(), *index, seq));
                    self.items.push(item(parent, match piece {
                        Piece::Text => ItemKind::Text { text: String::new(), partial: true },
                        Piece::Thinking => ItemKind::Thought { text: String::new(), tokens: 0, ms: None, partial: true },
                        Piece::Input => ItemKind::Call {
                            id: String::new(), name: String::new(), summary: String::new(), input: Value::Null, writing: String::new(),
                            state: CallState::Writing, output: None, helper: None, plus: 0, minus: 0, done_at: None,
                        },
                    }));
                    seq
                });
                if let Some(found) = self.items.iter_mut().rev().find(|i| i.seq == at_seq) {
                    match &mut found.kind {
                        ItemKind::Text { text: so_far, .. } | ItemKind::Thought { text: so_far, .. } | ItemKind::Call { writing: so_far, .. } => so_far.push_str(text),
                        _ => {}
                    }
                }
            }
            Event::Thinking { parent, tokens } => {
                self.own(parent);
                let open = &self.open;
                let thought = self.items.iter_mut().rev().find(|i| i.parent == *parent && open.iter().any(|(_, _, seq)| *seq == i.seq) && matches!(i.kind, ItemKind::Thought { .. }));
                if let Some(Item { kind: ItemKind::Thought { tokens: so_far, .. }, .. }) = thought {
                    *so_far = *tokens;
                }
            }
            Event::Text { parent, text } => self.finish(item(parent, ItemKind::Text { text: text.clone(), partial: false })),
            Event::Thought { parent, text, tokens, ms } => self.finish(item(parent, ItemKind::Thought { text: text.clone(), tokens: *tokens, ms: *ms, partial: false })),
            Event::Call { parent, id, name, summary, input, plus, minus } => self.finish(item(parent, ItemKind::Call {
                id: id.clone(), name: name.clone(), summary: summary.clone(), input: input.clone(), writing: String::new(),
                state: CallState::Running, output: None, helper: None, plus: *plus, minus: *minus, done_at: None,
            })),
            Event::Output { id, error, text, .. } => {
                if let Some(ItemKind::Call { state, output, done_at, .. }) = self.call(id) {
                    *state = if *error { CallState::Failed } else { CallState::Done };
                    *output = Some(text.clone());
                    *done_at = Some(at.to_string());
                }
            }
            Event::Helper { id, state, kind, description, tool, tokens, tools, ms } => {
                if let Some(ItemKind::Call { helper, .. }) = self.call(id) {
                    let before = helper.take();
                    // Later lines repeat less than the first: what one leaves out stays.
                    let kept = |new: &String, old: fn(&HelperView) -> &String| if new.is_empty() { before.as_ref().map(old).cloned().unwrap_or_default() } else { new.clone() };
                    *helper = Some(HelperView {
                        state: state.clone(), kind: kept(kind, |h| &h.kind), description: kept(description, |h| &h.description),
                        tool: tool.clone().or_else(|| before.as_ref().and_then(|h| h.tool.clone())),
                        tokens: (*tokens).max(before.as_ref().map_or(0, |h| h.tokens)), tools: (*tools).max(before.as_ref().map_or(0, |h| h.tools)),
                        ms: (*ms).max(before.as_ref().map_or(0, |h| h.ms)),
                    });
                }
            }
            Event::Ask { id, source, tool, call, title, input, reason } => {
                if let Some(ItemKind::Call { state, .. }) = call.as_deref().and_then(|call| self.call(call)) {
                    *state = CallState::Asking;
                }
                self.items.push(item(&None, ItemKind::Ask {
                    id: id.clone(), source: source.clone(), tool: tool.clone(), call: call.clone(), title: title.clone(), input: input.clone(),
                    reason: reason.clone(), answer: None,
                }));
            }
            Event::Answered { id, allow, reason } => {
                let asked = self.items.iter_mut().rev().find_map(|i| match &mut i.kind {
                    ItemKind::Ask { id: ask, answer, call, .. } if ask == id => {
                        *answer = Some((*allow, reason.clone()));
                        Some(call.clone())
                    }
                    _ => None,
                });
                if let Some(ItemKind::Call { state, .. }) = asked.flatten().and_then(|call| self.call(&call)) {
                    if *state == CallState::Asking && *allow {
                        *state = CallState::Running;
                    }
                }
            }
            Event::Limit { status, kind, resets_at } => self.items.push(item(&None, ItemKind::Limit { status: status.clone(), kind: kind.clone(), resets_at: *resets_at })),
            Event::Note { kind, text } => self.items.push(item(&None, ItemKind::Note { kind: kind.clone(), text: text.clone() })),
            Event::Done { ok, stop, error, ms, tokens_in, tokens_out, .. } => {
                self.settle();
                self.items.push(item(&None, ItemKind::Done { ok: *ok, stop: stop.clone(), error: error.clone(), ms: *ms, tokens_in: *tokens_in, tokens_out: *tokens_out }));
            }
            Event::Ended { why, detail } => {
                self.settle();
                self.items.push(item(&None, ItemKind::Ended { why: why.clone(), detail: detail.clone() }));
            }
        }
    }

    /// The call `id`, newest first: a call is answered soon after it is made.
    fn call(&mut self, id: &str) -> Option<&mut ItemKind> {
        self.items.iter_mut().rev().map(|i| &mut i.kind).find(|kind| matches!(kind, ItemKind::Call { id: call, .. } if call == id))
    }

    /// The chat's own agent writing is a turn under way, whoever started it (a background task
    /// that finished starts one too). A helper's lines say nothing of the turn: one that
    /// outlives it writes on after `done`.
    fn own(&mut self, parent: &Parent) {
        self.working |= parent.is_none();
    }

    /// A finished block: what was being written under its parent gives way to it.
    fn finish(&mut self, item: Item) {
        self.own(&item.parent);
        let written: Vec<i64> = self.open.iter().filter(|(parent, _, _)| *parent == item.parent).map(|(_, _, seq)| *seq).collect();
        if !written.is_empty() {
            self.open.retain(|(parent, _, _)| *parent != item.parent);
            self.items.retain(|i| !written.contains(&i.seq));
        }
        self.items.push(item);
    }

    /// A turn is over: what was being written stays as far as it got, and a call that never
    /// answered is cut.
    fn settle(&mut self) {
        self.working = false;
        self.open.clear();
        for item in &mut self.items {
            if let ItemKind::Call { state, .. } = &mut item.kind {
                if matches!(state, CallState::Writing | CallState::Asking | CallState::Running) {
                    *state = CallState::Cut;
                }
            }
        }
    }

    /// Asks still waiting for the person.
    pub fn asks(&self) -> impl Iterator<Item = &Item> {
        self.items.iter().filter(|i| matches!(i.kind, ItemKind::Ask { answer: None, .. }))
    }

    /// What is happening now; `None` when no turn is under way.
    pub fn doing(&self) -> Option<Doing> {
        if !self.working {
            return None;
        }
        // The chat's own agent first: a helper's calls are its call's business.
        let live = |i: &&Item| matches!(i.kind, ItemKind::Call { state: CallState::Writing | CallState::Asking | CallState::Running, .. });
        let call = self.items.iter().rev().filter(|i| i.parent.is_none()).find(live).or_else(|| self.items.iter().rev().find(live));
        if let Some(Item { at, kind: ItemKind::Call { name, summary, state, helper, .. }, .. }) = call {
            let on = match helper {
                Some(helper) if summary.is_empty() => helper.description.clone(),
                _ => summary.clone(),
            };
            return Some(Doing { what: name.clone(), on, since: at.clone(), asking: *state == CallState::Asking });
        }
        let last = self.items.last()?;
        let what = match last.kind {
            ItemKind::Thought { partial: true, .. } => "thinking",
            ItemKind::Text { partial: true, .. } => "writing",
            _ => "working",
        };
        Some(Doing { what: what.to_string(), on: String::new(), since: last.at.clone(), asking: false })
    }
}
