//! The engine's lines as a window reads them: straight into what is shown, with no tree of JSON
//! values between. A reply being written is a line every few hundredths of a second, and a chat
//! opened is a megabyte of them.
use crate::{Block, Event, Parent, Piece, Who};
use serde::Deserialize;
use serde_json::value::RawValue;
use serde_json::Value;
use std::borrow::Cow;

/// One line from the engine's socket: an answer (`id`), an event (`ev`) or a terminal's frame
/// (`stream`), its contents not read yet.
#[derive(Debug, Deserialize)]
pub struct Line<'a> {
    #[serde(borrow, default)]
    pub ev: Name<'a>,
    #[serde(borrow, default)]
    pub id: Name<'a>,
    #[serde(borrow, default)]
    pub stream: Name<'a>,
    #[serde(borrow, default)]
    pub session: Name<'a>,
    #[serde(borrow, default)]
    pub data: Name<'a>,
    #[serde(default)]
    pub ok: bool,
    #[serde(borrow, default)]
    pub payload: Option<&'a RawValue>,
    #[serde(borrow, default, rename = "result")]
    raw: Option<&'a RawValue>,
    /// An answer's result, as JSON not looked at yet: whoever reads it says whether it is any.
    #[serde(skip)]
    pub result: &'a str,
    #[serde(borrow, default)]
    pub error: Option<&'a RawValue>,
}

impl<'a> Line<'a> {
    pub fn read(line: &'a str) -> Option<Line<'a>> {
        if let Some(line) = Line::answer(line) {
            return Some(line);
        }
        let mut line: Line = serde_json::from_str(line).ok()?;
        line.result = line.raw.map_or("null", RawValue::get);
        Some(line)
    }

    /// A good answer, told by how every one begins and ends (`relay_bus::Response`): the result
    /// is what stands between, with no search for where it stops. `None` for anything else.
    fn answer(line: &'a str) -> Option<Line<'a>> {
        let (id, rest) = line.strip_prefix(r#"{"v":1,"id":""#)?.split_once('"')?;
        let result = rest.strip_prefix(r#","ok":true,"result":"#)?.trim_end().strip_suffix('}')?;
        // What can follow a result is short and named; a result that ends like one is read whole.
        let mut tail = result.len().saturating_sub(80);
        while !result.is_char_boundary(tail) {
            tail -= 1;
        }
        if result[tail..].contains("\"mail\":") || result[tail..].contains("\"replayed\":") {
            return None;
        }
        Some(Line { ev: Name::default(), id: Name(Cow::Borrowed(id)), stream: Name::default(), session: Name::default(), data: Name::default(), ok: true, payload: None, raw: None, result, error: None })
    }
}

/// A string of the line itself where it has no escapes; empty when the line has none.
#[derive(Debug, Default, Deserialize)]
#[serde(from = "Option<Borrowed<'a>>", bound(deserialize = "'de: 'a"))]
pub struct Name<'a>(Cow<'a, str>);

#[derive(Deserialize)]
struct Borrowed<'a>(#[serde(borrow)] Cow<'a, str>);

impl<'a> From<Option<Borrowed<'a>>> for Name<'a> {
    fn from(name: Option<Borrowed<'a>>) -> Self {
        Name(name.map(|name| name.0).unwrap_or_default())
    }
}

impl std::ops::Deref for Name<'_> {
    type Target = str;
    fn deref(&self) -> &str {
        &self.0
    }
}

/// An event of a chat: its number, when it was, and what it says.
pub type Heard = (i64, String, Event);

#[derive(Deserialize)]
struct Told<'a, E> {
    #[serde(borrow, default)]
    session: Name<'a>,
    seq: i64,
    at: String,
    event: E,
}

/// A `chat.event`'s payload, when it is of the chat `session`; another's is not read further.
pub fn heard(payload: &str, session: &str) -> Option<Heard> {
    let told: Told<&RawValue> = serde_json::from_str(payload).ok()?;
    if *told.session != *session {
        return None;
    }
    Some((told.seq, told.at, event(told.event.get(), false)?))
}

/// A page of a chat as `chat.get` answers it.
#[derive(Debug)]
pub struct Page {
    /// A `ChatView`, unread.
    pub chat: Box<RawValue>,
    pub events: Vec<Heard>,
    pub earlier: bool,
}

#[derive(Deserialize)]
#[serde(bound(deserialize = "'de: 'a, E: Deserialize<'de>"))]
struct Got<'a, E> {
    #[serde(borrow)]
    chat: &'a RawValue,
    events: Vec<E>,
    #[serde(default)]
    earlier: bool,
}

/// An event of a page, made what it is as soon as it is read; `None` for one not known.
struct Lean(Option<Heard>);

impl<'de> Deserialize<'de> for Lean {
    fn deserialize<D: serde::Deserializer<'de>>(from: D) -> Result<Self, D::Error> {
        let told = Told::<Flat>::deserialize(from)?;
        Ok(Lean(told.event.event(true).map(|event| (told.seq, told.at, event))))
    }
}

impl Page {
    /// Reads `chat.get`'s result for a [`crate::Screen::lean`] one: what that does not hold (a
    /// call's input but for a command's, a thought's words) is passed over.
    pub fn lean(result: &str) -> Option<Page> {
        // In one pass; an event of a shape this version does not know costs a second, which
        // leaves out that one alone.
        Page::of(result, |lean: Lean| lean.0).or_else(|| Page::of(result, |told: Told<&RawValue>| Some((told.seq, told.at, event(told.event.get(), true)?))))
    }

    fn of<'a, E: Deserialize<'a>>(result: &'a str, read: impl Fn(E) -> Option<Heard>) -> Option<Page> {
        let got: Got<E> = serde_json::from_str(result).ok()?;
        let events = got.events.into_iter().filter_map(read).collect();
        Some(Page { chat: got.chat.to_owned(), events, earlier: got.earlier })
    }
}

/// An event's fields side by side, whichever kind it is: an enum told apart by a field inside
/// it is read by way of a list of everything in it. What only a few kinds hold, or kinds hold
/// differently, stays JSON until its kind is known.
#[derive(Deserialize)]
struct Flat<'a> {
    #[serde(borrow)]
    t: Name<'a>,
    #[serde(default)]
    parent: Parent,
    #[serde(default)]
    index: Option<u32>,
    #[serde(default)]
    piece: Option<Piece>,
    #[serde(borrow, default)]
    block: Option<&'a RawValue>,
    #[serde(borrow, default)]
    text: Option<&'a RawValue>,
    #[serde(borrow, default)]
    input: Option<&'a RawValue>,
    #[serde(borrow, default)]
    error: Option<&'a RawValue>,
    #[serde(default)]
    id: Option<String>,
    #[serde(default)]
    name: Option<String>,
    #[serde(default)]
    summary: Option<String>,
    #[serde(default)]
    tokens: Option<u64>,
    #[serde(default)]
    ms: Option<u64>,
    #[serde(default)]
    plus: Option<u32>,
    #[serde(default)]
    minus: Option<u32>,
    #[serde(default)]
    from: Option<Who>,
    #[serde(default)]
    about: Option<String>,
    #[serde(default)]
    pictures: Option<Vec<String>>,
    #[serde(default)]
    ok: Option<bool>,
    #[serde(default)]
    stop: Option<String>,
    #[serde(default)]
    turns: Option<u64>,
    #[serde(default)]
    cost: Option<f64>,
    #[serde(default)]
    tokens_in: Option<u64>,
    #[serde(default)]
    tokens_out: Option<u64>,
    #[serde(default)]
    context: Option<u64>,
    #[serde(default)]
    window: Option<u64>,
    #[serde(default)]
    agent_ref: Option<String>,
    #[serde(default)]
    model: Option<String>,
    #[serde(default)]
    mode: Option<String>,
    #[serde(default)]
    tools: Option<u64>,
    #[serde(borrow, default)]
    servers: Option<&'a RawValue>,
    #[serde(default)]
    state: Option<String>,
    #[serde(default)]
    kind: Option<String>,
    #[serde(default)]
    description: Option<String>,
    #[serde(default)]
    tool: Option<String>,
    #[serde(default)]
    source: Option<String>,
    #[serde(default)]
    call: Option<String>,
    #[serde(default)]
    title: Option<String>,
    #[serde(default)]
    reason: Option<String>,
    #[serde(default)]
    allow: Option<bool>,
    #[serde(default)]
    status: Option<String>,
    #[serde(default)]
    resets_at: Option<i64>,
    #[serde(default)]
    why: Option<String>,
    #[serde(default)]
    detail: Option<String>,
}

/// An event from its JSON; `None` for one this version does not know. `lean`: without what
/// [`crate::Screen::lean`] does not hold.
pub fn event(json: &str, lean: bool) -> Option<Event> {
    match serde_json::from_str::<Flat>(json) {
        Ok(flat) => flat.event(lean),
        Err(_) => serde_json::from_str(json).ok(),
    }
}

impl Flat<'_> {
    /// The event these are the fields of; `None` for a kind this version does not know, or one
    /// with a field missing.
    fn event(self, lean: bool) -> Option<Event> {
        let words = |raw: Option<&RawValue>| serde_json::from_str::<String>(raw?.get()).ok();
        let parent = self.parent;
        Some(match &*self.t {
            "delta" => Event::Delta { parent, index: self.index?, piece: self.piece?, text: words(self.text)? },
            "thinking" => Event::Thinking { parent, tokens: self.tokens? },
            "open" => Event::Open { parent, index: self.index?, block: serde_json::from_str::<Block>(self.block?.get()).ok()? },
            "text" => Event::Text { parent, text: words(self.text)? },
            "thought" => Event::Thought { parent, text: if lean || self.text.is_none() { String::new() } else { words(self.text)? }, tokens: self.tokens.unwrap_or(0), ms: self.ms },
            // A command's input is read lean too: its row shows the command whole.
            "call" => Event::Call {
                input: if lean && crate::rows::kind(self.name.as_deref()?) != crate::rows::What::Run { Value::Null } else { serde_json::from_str(self.input?.get()).ok()? },
                parent, id: self.id?, name: self.name?, summary: self.summary?,
                plus: self.plus.unwrap_or(0), minus: self.minus.unwrap_or(0),
            },
            "output" => {
                let error = self.error.is_some_and(|error| error.get() == "true");
                // Read whole: which call it answers is not known here, and what a command printed
                // is shown. The screen keeps of it only what a row shows.
                Event::Output { parent, id: self.id?, error, text: words(self.text)?, pictures: self.pictures.unwrap_or_default() }
            }
            "user" => Event::User { text: words(self.text)?, from: self.from.unwrap_or_default(), about: self.about, pictures: self.pictures.unwrap_or_default() },
            "done" => Event::Done {
                ok: self.ok?, stop: self.stop?, error: match self.error { Some(error) => serde_json::from_str(error.get()).ok()?, None => None }, ms: self.ms.unwrap_or(0),
                turns: self.turns.unwrap_or(0), cost: self.cost, tokens_in: self.tokens_in.unwrap_or(0), tokens_out: self.tokens_out.unwrap_or(0),
                context: self.context.unwrap_or(0), window: self.window.unwrap_or(0),
            },
            "started" => Event::Started {
                agent_ref: self.agent_ref?, model: self.model?, mode: self.mode.unwrap_or_default(), tools: self.tools? as u32,
                servers: self.servers.map_or(Some(Vec::new()), |servers| serde_json::from_str(servers.get()).ok())?,
            },
            "helper" => Event::Helper {
                id: self.id?, state: self.state?, kind: self.kind.unwrap_or_default(), description: self.description.unwrap_or_default(), tool: self.tool,
                tokens: self.tokens.unwrap_or(0), tools: self.tools.unwrap_or(0), ms: self.ms.unwrap_or(0),
            },
            "ask" => Event::Ask {
                id: self.id?, source: self.source?, tool: self.tool, call: self.call, title: self.title?,
                input: self.input.map_or(Some(Value::Null), |input| serde_json::from_str(input.get()).ok())?, reason: self.reason,
            },
            "answered" => Event::Answered { id: self.id?, allow: self.allow?, reason: self.reason },
            "limit" => Event::Limit { status: self.status?, kind: self.kind.unwrap_or_default(), resets_at: self.resets_at },
            "ended" => Event::Ended { why: self.why?, detail: self.detail },
            "note" => Event::Note { kind: self.kind?, text: if self.text.is_none() { String::new() } else { words(self.text)? } },
            _ => return None,
        })
    }
}
