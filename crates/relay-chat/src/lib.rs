//! A chat as Relay keeps and shows it (docs/V5.md).
//!
//! An agent runs as a stream of JSON lines. [`Reader`] turns those lines, or the lines of a past
//! session's log, into [`Event`]s: the one vocabulary the engine stores (`chats.db`), sends
//! (`chat.event`) and answers with (`chat.get`). [`Screen`] is what a window shows of them: the
//! messages, the calls with what each is doing, the asks, and the one line of what is happening
//! now, and [`Tally`] what the chat took. All are plain data, so the whole of a chat is tested with no window and no engine.
//!
//! Events are kept in order, and three of them are **partial**: [`Event::Open`], [`Event::Delta`]
//! and [`Event::Thinking`] say what is being written before it is finished. The finished block
//! ([`Event::Text`], [`Event::Thought`], [`Event::Call`]) takes their place, so the engine drops
//! them once it has stored it; a turn cut short keeps them, and that is what was on screen.

pub mod asked;
pub mod chart;
pub mod links;
pub mod note;
pub mod past;
mod read;
mod rows;
mod screen;
mod state;
mod summary;
mod tally;
pub mod wire;

pub use read::Reader;
pub use rows::{folded, millis, relayed, rows, span, status, Row, Rows, Splice, Status, Step, What, Work, SHOWS};
pub use state::{context, rest, tokens, Context, How, Phase, Rest};
pub use screen::{CallState, Doing, HelperView, Item, ItemKind, Screen};
pub use summary::{lines, summary};
pub use tally::{Helper, Slowest, Tally};

use serde::{Deserialize, Serialize};
use serde_json::Value;

/// The call a helper's event belongs to (Claude's `parent_tool_use_id`); `None` for the chat's
/// own agent.
pub type Parent = Option<String>;

/// The most of a call's answer an event keeps, in characters. The agent has the whole of it.
pub const MAX_OUTPUT: usize = 20_000;
/// The kind of note that says what a command of the agent's waits for on the machine (memory, a
/// game being played), or with no words that it waits no more: read by [`status`], shown in no row.
pub const HOLD: &str = "hold";
/// The kind of note that says a command runs far past its usual time: a row of the chat, and the
/// status line while that command runs.
pub const LATE: &str = "late";
/// The most of one string of a call's input an event keeps, in characters.
pub const MAX_INPUT: usize = 4_000;

/// Whose words a [`Event::User`] carries.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum Who {
    #[default]
    Person,
    /// Relay's own: mail it hands over, a wake.
    Relay,
}

impl Who {
    fn is_person(&self) -> bool { *self == Who::Person }
}

fn is_zero(n: &u32) -> bool { *n == 0 }

/// What a block being written is.
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
#[serde(tag = "kind", rename_all = "snake_case")]
pub enum Block {
    Text,
    Thinking,
    /// A call: its name is known before any of its input.
    Call { id: String, name: String },
}

/// Which part of a block a [`Event::Delta`] adds to.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum Piece {
    Text,
    Thinking,
    /// A call's input, as the JSON text written so far.
    Input,
}

/// A server of tools the agent started with.
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
pub struct Server {
    pub name: String,
    pub status: String,
}

/// One thing that happened in a chat.
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize)]
#[serde(tag = "t", rename_all = "snake_case")]
pub enum Event {
    /// Words written into the chat.
    User {
        text: String,
        #[serde(default, skip_serializing_if = "Who::is_person")]
        from: Who,
        /// What the words are about when they were written somewhere other than the chat's
        /// own field (a layer picked on a design): a few words to show over them.
        #[serde(default, skip_serializing_if = "Option::is_none")]
        about: Option<String>,
        /// Pictures sent with the words: files in the chat's own folder.
        #[serde(default, skip_serializing_if = "Vec::is_empty")]
        pictures: Vec<String>,
    },
    /// The agent's process started and said what it runs as.
    Started {
        /// The provider's own id for the conversation: what a later start resumes.
        agent_ref: String,
        model: String,
        /// Claude's permission mode (`auto`, `default`, …).
        #[serde(default)]
        mode: String,
        tools: u32,
        #[serde(default)]
        servers: Vec<Server>,
    },
    /// Partial: a block began.
    Open {
        #[serde(default, skip_serializing_if = "Option::is_none")]
        parent: Parent,
        index: u32,
        block: Block,
    },
    /// Partial: a piece of the block being written.
    Delta {
        #[serde(default, skip_serializing_if = "Option::is_none")]
        parent: Parent,
        index: u32,
        piece: Piece,
        text: String,
    },
    /// Partial: how much it has thought so far, in tokens (an estimate).
    Thinking {
        #[serde(default, skip_serializing_if = "Option::is_none")]
        parent: Parent,
        tokens: u64,
    },
    /// Finished words.
    Text {
        #[serde(default, skip_serializing_if = "Option::is_none")]
        parent: Parent,
        text: String,
    },
    /// Finished thinking. `text` is empty when the provider keeps the words to itself.
    Thought {
        #[serde(default, skip_serializing_if = "Option::is_none")]
        parent: Parent,
        #[serde(default)]
        text: String,
        #[serde(default)]
        tokens: u64,
        #[serde(default, skip_serializing_if = "Option::is_none")]
        ms: Option<u64>,
    },
    /// A call, its input written: it runs from here.
    Call {
        #[serde(default, skip_serializing_if = "Option::is_none")]
        parent: Parent,
        id: String,
        name: String,
        /// One line of what it acts on: the command, the file, the pattern ([`summary`]).
        summary: String,
        /// Its input, each string cut to [`MAX_INPUT`] ([`cut_strings`]).
        input: Value,
        /// Lines an edit or a write adds and takes away, counted on the whole input ([`lines`]).
        #[serde(default, skip_serializing_if = "is_zero")]
        plus: u32,
        #[serde(default, skip_serializing_if = "is_zero")]
        minus: u32,
    },
    /// A call's answer, cut to [`MAX_OUTPUT`].
    Output {
        #[serde(default, skip_serializing_if = "Option::is_none")]
        parent: Parent,
        id: String,
        #[serde(default)]
        error: bool,
        text: String,
        /// The pictures it answered with, as files the engine kept of them in the chat's own
        /// folder (a design's render, a picture sheet, a shot of the game), shown under the call.
        #[serde(default, skip_serializing_if = "Vec::is_empty")]
        pictures: Vec<String>,
    },
    /// A helper (a sub-agent) of the call `id`: `started`, `working`, then `completed`, `failed`
    /// or `stopped`.
    Helper {
        id: String,
        state: String,
        #[serde(default, skip_serializing_if = "String::is_empty")]
        kind: String,
        #[serde(default, skip_serializing_if = "String::is_empty")]
        description: String,
        /// The tool it used last.
        #[serde(default, skip_serializing_if = "Option::is_none")]
        tool: Option<String>,
        #[serde(default)]
        tokens: u64,
        #[serde(default)]
        tools: u64,
        #[serde(default)]
        ms: u64,
    },
    /// Something waits for the person's yes or no. `source` is `agent` (Claude asks before a call;
    /// `chat.answer` answers it) or `guardrail` (the agent asked Relay for an exception;
    /// `guardrail.confirm` or `guardrail.reject` answers it).
    Ask {
        id: String,
        source: String,
        #[serde(default, skip_serializing_if = "Option::is_none")]
        tool: Option<String>,
        /// The call that waits on it.
        #[serde(default, skip_serializing_if = "Option::is_none")]
        call: Option<String>,
        title: String,
        #[serde(default, skip_serializing_if = "Value::is_null")]
        input: Value,
        #[serde(default, skip_serializing_if = "Option::is_none")]
        reason: Option<String>,
    },
    /// The answer to an [`Event::Ask`].
    Answered {
        id: String,
        allow: bool,
        #[serde(default, skip_serializing_if = "Option::is_none")]
        reason: Option<String>,
    },
    /// The provider's usage limit said something other than "allowed".
    Limit {
        status: String,
        #[serde(default, skip_serializing_if = "String::is_empty")]
        kind: String,
        /// Unix seconds.
        #[serde(default, skip_serializing_if = "Option::is_none")]
        resets_at: Option<i64>,
    },
    /// A turn ended.
    Done {
        ok: bool,
        /// `success`, `error_during_execution` (stopped), `error_max_turns`, …
        stop: String,
        /// Why, when it did not end well.
        #[serde(default, skip_serializing_if = "Option::is_none")]
        error: Option<String>,
        #[serde(default)]
        ms: u64,
        #[serde(default)]
        turns: u64,
        #[serde(default, skip_serializing_if = "Option::is_none")]
        cost: Option<f64>,
        /// Tokens read (cached ones included) and written over the turn.
        #[serde(default)]
        tokens_in: u64,
        #[serde(default)]
        tokens_out: u64,
        /// What the context held at the turn's last request (read, cached and written), and the
        /// most it holds: the ring by the model's name. 0 when the turn did not say.
        #[serde(default, skip_serializing_if = "nothing")]
        context: u64,
        #[serde(default, skip_serializing_if = "nothing")]
        window: u64,
    },
    /// The agent's process is gone: `closed` (by the person or Relay), `restart` (Relay
    /// restarted under it), `exited` (by itself).
    Ended {
        why: String,
        #[serde(default, skip_serializing_if = "Option::is_none")]
        detail: Option<String>,
    },
    /// A line that is neither side's words: `compacted`, `retry`, `no_tools`, `interrupt`. Its
    /// `text` may be empty for `compacted` and `interrupt`, which a row words itself.
    Note {
        kind: String,
        #[serde(default, skip_serializing_if = "String::is_empty")]
        text: String,
    },
}

impl Event {
    /// Whether a finished block will take this one's place.
    pub fn partial(&self) -> bool {
        matches!(self, Event::Open { .. } | Event::Delta { .. } | Event::Thinking { .. })
    }

    /// Whether this is a finished block: its parent's partial events before it are done with.
    pub fn finishes(&self) -> bool {
        matches!(self, Event::Text { .. } | Event::Thought { .. } | Event::Call { .. })
    }

    /// The call a helper's event belongs to.
    pub fn parent(&self) -> Option<&str> {
        match self {
            Event::Open { parent, .. } | Event::Delta { parent, .. } | Event::Thinking { parent, .. } | Event::Text { parent, .. }
            | Event::Thought { parent, .. } | Event::Call { parent, .. } | Event::Output { parent, .. } => parent.as_deref(),
            _ => None,
        }
    }

    /// Whether the agent's turn is over with this event.
    pub fn ends_turn(&self) -> bool {
        matches!(self, Event::Done { .. } | Event::Ended { .. })
    }
}

/// `text` cut to `max` characters; whether it was longer.
fn nothing(n: &u64) -> bool {
    *n == 0
}

pub fn cut(text: &str, max: usize) -> (String, bool) {
    match text.char_indices().nth(max) {
        Some((at, _)) => (text[..at].to_string(), true),
        None => (text.to_string(), false),
    }
}

/// What ends a string of a call's input that [`cut_strings`] cut short, so what shows it can say
/// that it is not whole.
pub const CUT: char = '…';

/// `value` with every string inside cut to `max` characters, and [`CUT`] after each one that was.
pub fn cut_strings(value: &Value, max: usize) -> Value {
    match value {
        Value::String(s) => Value::String(match cut(s, max) {
            (mut kept, true) => {
                kept.push(CUT);
                kept
            }
            (kept, false) => kept,
        }),
        Value::Array(items) => Value::Array(items.iter().map(|v| cut_strings(v, max)).collect()),
        Value::Object(map) => Value::Object(map.iter().map(|(k, v)| (k.clone(), cut_strings(v, max))).collect()),
        other => other.clone(),
    }
}

/// Whether some string of an input was cut to [`MAX_INPUT`] on its way here ([`cut_strings`]):
/// what is shown of it is its start alone. A field of the input's own named `cut` is the tool's.
pub fn cut_off(input: &Value) -> bool {
    match input {
        Value::String(s) => s.ends_with(CUT) && s.chars().count() > MAX_INPUT,
        Value::Array(items) => items.iter().any(cut_off),
        Value::Object(map) => map.values().any(cut_off),
        _ => false,
    }
}
