//! What a chat's screen shows, worked out from its events.
//!
//! A screen built from the events as they arrive and one built later from the stored ones are
//! the same, although the stored ones no longer hold the partial events a finished block took
//! the place of: a finished block is always a new item at the end, with its own event's number
//! and time, whether or not it was seen being written. That is what "nothing shown is lost" is
//! checked against after the engine restarts.

use crate::{Block, Event, Parent, Piece, Who};
use serde_json::Value;
use std::sync::Arc;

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
    User { text: Arc<str>, from: Who, about: Option<String>, pictures: Vec<String> },
    /// `partial`: still being written, or cut off there when its turn is over. The words are
    /// shared with the row that shows them.
    Text { text: Arc<str>, partial: bool },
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
        /// The pictures it answered with, as kept files (`Event::Output`'s).
        pictures: Vec<String>,
    },
    Ask { id: String, source: String, tool: Option<String>, call: Option<String>, title: String, input: Value, reason: Option<String>, answer: Option<(bool, Option<String>)> },
    Limit { status: String, kind: String, resets_at: Option<i64> },
    Note { kind: String, text: String },
    /// A turn's end: how it went and what it took.
    Done { ok: bool, stop: String, error: Option<String>, ms: u64, tokens_in: u64, tokens_out: u64, context: u64, window: u64 },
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
    track: Track,
}

/// What moved since a window last drew the screen, so it brings its rows up to date without
/// reading the whole chat again. No part of what a screen shows: two that show the same are equal.
#[derive(Debug, Clone, Default)]
struct Track {
    /// The first item that may differ in what a row says of it; `None` when none does.
    from: Option<usize>,
    /// Items before that one whose words alone grew.
    grown: Vec<usize>,
    /// No call before this item is under way: its turn is over.
    settled: usize,
    /// Only what rows show is held ([`Screen::lean`]).
    lean: bool,
    /// A turn ended here: a call still under way on a page put before this one was cut.
    ended: bool,
    /// Answers, helpers' lines and replies to asks whose call or ask is on a page not read yet,
    /// each as it came: applied again when that page is put before ([`Screen::precede`]). A
    /// helper's lines are one, as its call would take them.
    orphans: Vec<(i64, String, Event)>,
    /// Blocks this screen begins part way through (pieces with no start), before their parent
    /// finished a block or a turn ended: `(parent, index)` and their item's number. An older page
    /// that ends with such a block open holds its start ([`Screen::precede`]).
    began: Vec<(Parent, u32, i64)>,
    /// Parents that finished a block here before a turn ended: one of theirs an older page ends
    /// with still open was finished here.
    closed: Vec<Parent>,
}

/// At most this many helpers' [`Track::orphans`] are kept: they come at the start of a page, a few
/// at most. An answer and a reply to an ask always are.
const ORPHANS: usize = 32;

impl PartialEq for Track {
    fn eq(&self, _: &Track) -> bool {
        true
    }
}

/// [`Screen::changes`].
#[derive(Debug, Default)]
pub(crate) struct Changes {
    pub from: Option<usize>,
    pub grown: Vec<usize>,
}

/// An item of `screen` taken away, its turn's mark kept on the items it marked.
fn drop_item(screen: &mut Screen, at: usize) {
    screen.items.remove(at);
    if at < screen.track.settled {
        screen.track.settled -= 1;
    }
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

    /// An empty screen that holds only what its rows show: a window's. What a call was given, what
    /// it answered when it went well, the words of a thought and a helper's own words are in the
    /// engine's copy, and were most of what a long chat held in a window's memory.
    pub fn lean() -> Screen {
        Screen { track: Track { lean: true, ..Track::default() }, ..Screen::default() }
    }

    pub fn apply(&mut self, seq: i64, at: &str, event: &Event) {
        self.take(seq, at.to_string(), event.clone());
    }

    /// [`Screen::apply`] for an event nobody else needs: its words move in, uncopied.
    pub fn take(&mut self, seq: i64, at: String, event: Event) {
        self.seq = seq;
        let lean = self.track.lean;
        let item = |at: String, parent: Parent, kind: ItemKind| Item { seq, at, parent, kind };
        match event {
            Event::User { text, from, about, pictures } => {
                self.push(item(at, None, ItemKind::User { text: text.into(), from, about, pictures }));
                self.working = true;
            }
            Event::Started { agent_ref, model, .. } => self.agent = Some((model, agent_ref)),
            Event::Open { parent, index, block } => {
                self.own(&parent);
                self.open.push((parent.clone(), index, seq));
                self.push(item(at, parent, match block {
                    Block::Text => ItemKind::Text { text: "".into(), partial: true },
                    Block::Thinking => ItemKind::Thought { text: String::new(), tokens: 0, ms: None, partial: true },
                    Block::Call { id, name } => writing(id, name),
                }));
            }
            Event::Delta { parent, index, piece, text } => {
                self.own(&parent);
                let found = self.open.iter().find(|(p, i, _)| *p == parent && *i == index).map(|(_, _, seq)| *seq);
                // A page that begins in the middle of a block has its pieces without its start.
                let at_seq = found.unwrap_or_else(|| {
                    if !self.track.ended && !self.track.closed.contains(&parent) {
                        self.track.began.push((parent.clone(), index, seq));
                    }
                    self.open.push((parent.clone(), index, seq));
                    self.push(item(at, parent, match piece {
                        Piece::Text => ItemKind::Text { text: "".into(), partial: true },
                        Piece::Thinking => ItemKind::Thought { text: String::new(), tokens: 0, ms: None, partial: true },
                        Piece::Input => writing(String::new(), String::new()),
                    }));
                    seq
                });
                let Some(found) = self.items.iter().rposition(|i| i.seq == at_seq) else { return };
                // Lean, a helper's words are not kept: no row shows them, its call says what it is on.
                let unshown = lean && self.items[found].parent.is_some();
                match &mut self.items[found].kind {
                    ItemKind::Text { .. } if unshown => {}
                    ItemKind::Text { text: so_far, .. } => {
                        *so_far = [&**so_far, text.as_str()].concat().into();
                        self.grew(found);
                    }
                    // No row says how much of a thought or of a call's input is written.
                    ItemKind::Thought { text: so_far, .. } if !lean => so_far.push_str(&text),
                    ItemKind::Call { writing: so_far, .. } => so_far.push_str(&text),
                    _ => {}
                }
            }
            Event::Thinking { parent, tokens } => {
                self.own(&parent);
                let open = &self.open;
                let thought = self.items.iter_mut().rev().find(|i| i.parent == parent && open.iter().any(|(_, _, seq)| *seq == i.seq) && matches!(i.kind, ItemKind::Thought { .. }));
                if let Some(Item { kind: ItemKind::Thought { tokens: so_far, .. }, .. }) = thought {
                    *so_far = tokens;
                }
            }
            Event::Text { parent, text } => {
                let text = if lean && parent.is_some() { "".into() } else { text.into() };
                self.finish(item(at, parent, ItemKind::Text { text, partial: false }));
            }
            Event::Thought { parent, text, tokens, ms } => self.finish(item(at, parent, ItemKind::Thought { text: if lean { String::new() } else { text }, tokens, ms, partial: false })),
            Event::Call { parent, id, name, summary, input, plus, minus } => self.finish(item(at, parent, ItemKind::Call {
                // Lean, a command keeps its line: the row shows it whole when opened.
                input: match (lean, crate::rows::command(&name, &input)) {
                    (false, _) => input,
                    (true, Some(command)) => serde_json::json!({"command": command}),
                    (true, None) => Value::Null,
                },
                id, name, summary, writing: String::new(),
                state: CallState::Running, output: None, helper: None, plus, minus, done_at: None, pictures: Vec::new(),
            })),
            Event::Output { parent, id, error, text, pictures: shown } => {
                let Some(ItemKind::Call { name, state, output, done_at, pictures, .. }) = self.call(&id) else {
                    return self.orphan(seq, at, Event::Output { parent, id, error, text, pictures: shown });
                };
                // Lean or not: a picture is a short path, and the reason to keep the row.
                *pictures = shown;
                *state = if error { CallState::Failed } else { CallState::Done };
                // Lean, what a command printed is kept as its row shows it, and a failed
                // call's last lines.
                *output = match (lean, error) {
                    (false, _) => Some(text),
                    _ if crate::rows::kind(name) == crate::rows::What::Run => crate::rows::printed(&text),
                    (true, true) => crate::rows::tail(&text),
                    (true, false) => None,
                };
                *done_at = Some(at);
            }
            Event::Helper { id, state, kind, description, tool, tokens, tools, ms } => {
                let Some(ItemKind::Call { helper, .. }) = self.call(&id) else {
                    return self.orphan(seq, at, Event::Helper { id, state, kind, description, tool, tokens, tools, ms });
                };
                let before = helper.take();
                // Later lines repeat less than the first: what one leaves out stays.
                let kept = |new: String, old: fn(&HelperView) -> &String| if new.is_empty() { before.as_ref().map(old).cloned().unwrap_or_default() } else { new };
                *helper = Some(HelperView {
                    state, kind: kept(kind, |h| &h.kind), description: kept(description, |h| &h.description),
                    tool: tool.or_else(|| before.as_ref().and_then(|h| h.tool.clone())),
                    tokens: tokens.max(before.as_ref().map_or(0, |h| h.tokens)), tools: tools.max(before.as_ref().map_or(0, |h| h.tools)),
                    ms: ms.max(before.as_ref().map_or(0, |h| h.ms)),
                });
            }
            Event::Ask { id, source, tool, call, title, input, reason } => {
                if let Some(ItemKind::Call { state, .. }) = call.as_deref().and_then(|call| self.call(call)) {
                    *state = CallState::Asking;
                }
                self.push(item(at, None, ItemKind::Ask { id, source, tool, call, title, input, reason, answer: None }));
            }
            Event::Answered { id, allow, reason } => {
                let asked = self.items.iter_mut().enumerate().rev().find_map(|(at, i)| match &mut i.kind {
                    ItemKind::Ask { id: ask, answer, call, .. } if *ask == id => {
                        *answer = Some((allow, reason.clone()));
                        Some((at, call.clone()))
                    }
                    _ => None,
                });
                let Some((ask, call)) = asked else {
                    return self.orphan(seq, at, Event::Answered { id, allow, reason });
                };
                self.touch(ask);
                if let Some(ItemKind::Call { state, .. }) = call.and_then(|call| self.call(&call)) {
                    if *state == CallState::Asking && allow {
                        *state = CallState::Running;
                    }
                }
            }
            Event::Limit { status, kind, resets_at } => self.push(item(at, None, ItemKind::Limit { status, kind, resets_at })),
            Event::Note { kind, text } => self.push(item(at, None, ItemKind::Note { kind, text })),
            Event::Done { ok, stop, error, ms, tokens_in, tokens_out, context, window, .. } => {
                self.settle();
                self.push(item(at, None, ItemKind::Done { ok, stop, error, ms, tokens_in, tokens_out, context, window }));
            }
            Event::Ended { why, detail } => {
                self.settle();
                self.push(item(at, None, ItemKind::Ended { why, detail }));
            }
        }
    }

    /// Puts an older page before what is shown: the screen reads as if both were read in order.
    /// What answered a call, a helper or an ask of the older page from this one is applied to it
    /// now, and a call of it still under way when a turn ended on this page is cut.
    pub fn precede(&mut self, mut older: Screen) {
        let began = self.join(&mut older);
        let before = older.items.len();
        // A turn ended on this page: nothing of the older one is under way. Else what was under
        // way there still is, and a turn's end to come cuts it.
        self.track.settled = if self.track.ended { self.track.settled + before } else { older.track.settled };
        // A turn under way on the older page still is when this one has not ended it: a first page
        // of a helper's lines alone holds nothing of the agent's own that says so.
        if !self.track.ended {
            self.working |= older.working;
        }
        self.items.splice(0..0, older.items);
        self.touch(0);
        if self.agent.is_none() {
            self.agent = older.agent;
        }
        // The older page's own orphans wait for the page before it.
        let (orphans, seq) = (std::mem::replace(&mut self.track.orphans, older.track.orphans), self.seq);
        for (at_seq, at, event) in orphans {
            self.take(at_seq, at, event);
        }
        self.seq = seq;
        if self.track.ended {
            for item in &mut self.items[..before] {
                match &mut item.kind {
                    ItemKind::Call { state, .. } if matches!(state, CallState::Writing | CallState::Asking | CallState::Running) => *state = CallState::Cut,
                    ItemKind::Thought { partial, .. } => *partial = false,
                    _ => {}
                }
            }
        }
        // What starts the screen now is the older page: a page put before it next is joined to
        // what that page began, closed and ended, and to what this one did where it did not.
        let (ended, closed) = (older.track.ended, older.track.closed);
        if !ended {
            for parent in std::mem::take(&mut self.track.closed) {
                if !closed.contains(&parent) {
                    self.track.closed.push(parent);
                }
            }
        } else {
            self.track.closed.clear();
        }
        self.track.closed.splice(0..0, closed);
        self.track.began = older.track.began;
        if !ended {
            for (parent, index, at) in began {
                if !self.track.closed.contains(&parent) && !self.track.began.iter().any(|(p, i, _)| *p == parent && *i == index) {
                    self.track.began.push((parent, index, at));
                }
            }
        }
        self.track.ended |= ended;
    }

    /// The blocks `older` ends with still open, joined to this screen before it is put after it:
    /// one this screen goes on writing takes what this screen has of it, one this screen finished
    /// is gone as a finished block takes its place, and one still open is open here. What this
    /// screen began that `older` did not hold the start of is given back.
    fn join(&mut self, older: &mut Screen) -> Vec<(Parent, u32, i64)> {
        let mut began = std::mem::take(&mut self.track.began);
        let mut still = Vec::new();
        for (parent, index, written) in std::mem::take(&mut older.open) {
            let Some(at) = older.items.iter().rposition(|item| item.seq == written) else { continue };
            let went_on = began.iter().position(|(p, i, _)| *p == parent && *i == index).map(|went_on| began.remove(went_on).2);
            match went_on.map(|seq| self.items.iter().position(|item| item.seq == seq)) {
                // Its pieces here go on its own, and it stands in their place.
                Some(Some(here)) => {
                    let gone = self.items.remove(here);
                    if here < self.track.settled {
                        self.track.settled -= 1;
                    }
                    match (&mut older.items[at].kind, gone.kind) {
                        (ItemKind::Text { text, .. }, ItemKind::Text { text: more, .. }) => *text = [&**text, &*more].concat().into(),
                        (ItemKind::Thought { text, tokens, .. }, ItemKind::Thought { text: more, tokens: counted, .. }) => {
                            text.push_str(&more);
                            *tokens = (*tokens).max(counted);
                        }
                        (ItemKind::Call { writing, .. }, ItemKind::Call { writing: more, .. }) => writing.push_str(&more),
                        _ => {}
                    }
                    if let Some(open) = self.open.iter_mut().find(|(.., seq)| Some(*seq) == went_on) {
                        open.2 = written;
                    }
                }
                // Its pieces here were finished: so is it.
                Some(None) => drop_item(older, at),
                None if self.track.closed.contains(&parent) => drop_item(older, at),
                // A turn ended here: it stays as far as it got.
                None if self.track.ended => {}
                None => still.push((parent, index, written)),
            }
        }
        self.open.splice(0..0, still);
        began
    }

    /// An event for a call or ask this screen does not hold (yet): kept for [`Screen::precede`].
    fn orphan(&mut self, seq: i64, at: String, event: Event) {
        let Event::Helper { id, state, kind, description, tool, tokens, tools, ms } = event else {
            return self.track.orphans.push((seq, at, event));
        };
        // A helper's lines as its call takes them: what a later one leaves out stays.
        let Some(held) = self.track.orphans.iter().position(|(.., held)| matches!(held, Event::Helper { id: of, .. } if *of == id)) else {
            if self.track.orphans.len() < ORPHANS {
                self.track.orphans.push((seq, at, Event::Helper { id, state, kind, description, tool, tokens, tools, ms }));
            }
            return;
        };
        let (held_seq, held_at, Event::Helper { state: was, kind: old_kind, description: old_description, tool: old_tool, tokens: old_tokens, tools: old_tools, ms: old_ms, .. }) = &mut self.track.orphans[held] else { return };
        (*held_seq, *held_at, *was) = (seq, at, state);
        if !kind.is_empty() {
            *old_kind = kind;
        }
        if !description.is_empty() {
            *old_description = description;
        }
        if tool.is_some() {
            *old_tool = tool;
        }
        (*old_tokens, *old_tools, *old_ms) = ((*old_tokens).max(tokens), (*old_tools).max(tools), (*old_ms).max(ms));
    }

    /// What moved since this was last asked: for [`crate::Rows`], which holds the rows of it.
    pub(crate) fn changes(&mut self) -> Changes {
        Changes { from: self.track.from.take(), grown: std::mem::take(&mut self.track.grown) }
    }

    fn touch(&mut self, at: usize) {
        self.track.from = Some(self.track.from.map_or(at, |from| from.min(at)));
    }

    fn grew(&mut self, at: usize) {
        // A helper's own words are no row.
        if self.items[at].parent.is_none() && self.track.from.is_none_or(|from| at < from) && !self.track.grown.contains(&at) {
            self.track.grown.push(at);
        }
    }

    fn push(&mut self, item: Item) {
        if item.parent.is_none() {
            self.touch(self.items.len());
        }
        self.items.push(item);
    }

    /// The call `id` to change, newest first: a call is answered soon after it is made.
    fn call(&mut self, id: &str) -> Option<&mut ItemKind> {
        let at = self.items.iter().rposition(|i| matches!(&i.kind, ItemKind::Call { id: call, .. } if call == id))?;
        self.touch(at);
        self.track.settled = self.track.settled.min(at);
        Some(&mut self.items[at].kind)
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
        if !self.track.ended && !self.track.closed.contains(&item.parent) {
            self.track.closed.push(item.parent.clone());
        }
        let mut at = 0;
        while at < self.open.len() {
            if self.open[at].0 != item.parent {
                at += 1;
                continue;
            }
            let (_, _, written) = self.open.remove(at);
            // Found from the end, where it was written: the chat before it is not walked.
            if let Some(gone) = self.items.iter().rposition(|i| i.seq == written) {
                self.items.remove(gone);
                self.touch(gone);
                self.track.grown.retain(|grown| *grown < gone);
                if gone < self.track.settled {
                    self.track.settled -= 1;
                }
            }
        }
        self.push(item);
    }

    /// A turn is over: what was being written stays as far as it got, and a call that never
    /// answered is cut.
    fn settle(&mut self) {
        self.working = false;
        self.track.ended = true;
        self.open.clear();
        for at in self.track.settled..self.items.len() {
            match &mut self.items[at].kind {
                ItemKind::Call { state, .. } if matches!(state, CallState::Writing | CallState::Asking | CallState::Running) => {
                    *state = CallState::Cut;
                    self.touch(at);
                }
                // A thought cut off is no longer being thought.
                ItemKind::Thought { partial, .. } if *partial => {
                    *partial = false;
                    self.touch(at);
                }
                _ => {}
            }
        }
        self.track.settled = self.items.len();
    }

    /// No agent runs for the chat, as the engine says (`asleep`, `terminal`, `new`): a turn
    /// that never said it ended is over. A chat read from a log before the engine ended such a
    /// read, or whose engine stopped without saying so, ends on what was said, and its line said
    /// "Working" from then on, the clock counting days. True when that changed anything.
    pub fn agent_gone(&mut self) -> bool {
        let was = self.working;
        if was {
            self.settle();
        }
        was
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
        let turn = &self.items[self.track.settled.min(self.items.len())..];
        let call = turn.iter().rev().filter(|i| i.parent.is_none()).find(live).or_else(|| turn.iter().rev().find(live));
        if let Some(Item { at, kind: ItemKind::Call { name, summary, state, helper, .. }, .. }) = call {
            let on = match helper {
                Some(helper) if summary.is_empty() => helper.description.clone(),
                _ => summary.clone(),
            };
            // Waiting for the person whichever call asks: another of the agent's own may run
            // beside it, and a helper's ask leaves the agent's own call running.
            let asking = turn.iter().any(|i| matches!(i.kind, ItemKind::Call { state: CallState::Asking, .. }));
            return Some(Doing { what: name.clone(), on, since: at.clone(), asking: asking || *state == CallState::Asking });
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

/// A call whose input is being written.
fn writing(id: String, name: String) -> ItemKind {
    ItemKind::Call {
        id, name, summary: String::new(), input: Value::Null, writing: String::new(),
        state: CallState::Writing, output: None, helper: None, plus: 0, minus: 0, done_at: None, pictures: Vec::new(),
    }
}
