//! A chat on a model of this PC (docs/engine/CHAT.md, "A model on this PC").
//!
//! The agent is still Claude Code, pointed at the model's server (`local_models`), and its
//! stream is read as any chat's. What differs is what Threads learned a small model needs
//! (docs/THREADS.md, "Small models"), taken from there and not written twice: its own short
//! prompt and tools, the person's data read first and put before their first message, and the
//! figures of every answer checked against what it read.
//!
//! A model takes seconds to load, so `chat.write` does not wait for it: the message is stored,
//! the chat reads as working, and a thread loads the model and then starts the agent
//! (`chat.start`). To the money and gym ops the agent is a thread's agent: a thread no list shows
//! stands for the chat (`threads::of_chat`), so what it may read, add and propose is exactly what
//! a thread's agent may, checked by the same door.

use super::{agent, answered, emit_changed, lock, record, session_of, user_line, with_db, write_line, Agent};
use crate::engine::Engine;
use crate::local_models::{self, Model};
use crate::threads::{self, proposals, LocalStyle, Watch};
use relay_bus::ops::chat::About;
use relay_bus::ops::thread::ProposalView;
use relay_bus::types::{Id, Session};
use relay_bus::BusError;
use relay_chat::{Event, Who};
use serde_json::{json, Value};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex};

/// The call a chat shows while its model loads.
pub const LOAD: &str = "relay.load";
/// The source of an ask that is a proposal (`thread.propose`): `chat.answer` approves or declines it.
pub const PROPOSAL: &str = "proposal";
/// Why an agent was closed when its model's server stopped.
pub(super) const UNLOADED: &str = "unloaded";

/// What an agent on a local model carries beside its chat.
pub(crate) struct Local {
    /// The thread that stands for the chat (`threads::of_chat`).
    thread: Id,
    watch: Mutex<Watch>,
    /// It wrote the person words this turn.
    said: AtomicBool,
    /// When this turn's words reached it, and the tokens it has written since.
    began: Mutex<std::time::Instant>,
    wrote: std::sync::atomic::AtomicU64,
}

/// What a turn on this PC took, said under its answer: "Answered in 6 s · 38 tokens a second ·
/// Nothing left this PC".
fn took(ms: u64, tokens: u64) -> String {
    let time = if ms < 1000 { "Answered in under a second".to_string() } else { format!("Answered in {}", relay_chat::span(ms)) };
    let rate = (tokens > 0 && ms >= 1000).then(|| format!("{} tokens a second", (tokens * 1000 + ms / 2) / ms));
    [Some(time), rate, Some("Nothing left this PC".to_string())].into_iter().flatten().collect::<Vec<_>>().join(" \u{b7} ")
}

/// The model has loaded: where its server listens and what the agent reads first.
struct Ready {
    port: u16,
    content: String,
    /// How many of the waiting messages `content` holds.
    counted: usize,
    /// The proposals' answers `content` tells it of.
    answers: Vec<(Id, String)>,
}

/// A chat whose model loads, or has and whose agent starts.
pub(crate) struct Loading {
    /// Which load this is: one that was stopped must not carry on as the next.
    serial: u64,
    thread: Id,
    /// The person's messages that wait for the agent, oldest first.
    words: Vec<String>,
    ready: Option<Ready>,
}

/// The model on this PC the session's chat runs on, when it does.
pub(crate) fn model_of(session: &Session) -> Option<&'static Model> {
    session.model.as_deref().and_then(local_models::find)
}

/// Loads counted, so each knows itself.
static LOADS: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(1);

/// Whether the chat still waits on the load numbered `serial`.
fn mine(engine: &Engine, session_id: Id, serial: u64) -> bool {
    lock(&engine.chats.loading).get(&session_id).is_some_and(|waiting| waiting.serial == serial)
}

/// Whether the chat waits for its model or its agent to start.
pub(crate) fn loading(engine: &Engine, session_id: Id) -> bool {
    lock(&engine.chats.loading).contains_key(&session_id)
}

/// Each local agent's process and the thread it acts as (`peer::Peer::Thread`).
pub(crate) fn pids(engine: &Engine) -> Vec<(u32, Id)> {
    lock(&engine.chats.live).values().filter_map(|agent| agent.local.as_ref().map(|local| (agent.pid, local.thread))).collect()
}

/// Whether a chat is loading the model or one of its agents writes a reply: the server is not idle.
pub(crate) fn busy(engine: &Engine) -> bool {
    if !lock(&engine.chats.loading).is_empty() {
        return true;
    }
    let agents: Vec<Arc<Agent>> = lock(&engine.chats.live).values().filter(|agent| agent.local.is_some()).cloned().collect();
    agents.iter().any(|agent| lock(&agent.turn).working)
}

/// `chat.write` to a chat on a local model with no agent: the words are stored now, and the
/// returned step, run once nothing is locked, loads the model and starts the agent on them.
pub(crate) fn begin(engine: &Engine, session: &Session, model: &'static Model, text: &str, about: Option<&About>) -> Result<(i64, impl FnOnce(Arc<Engine>) + Send + 'static), BusError> {
    let thread = threads::of_chat(engine, session.id, model.id)?;
    let now = crate::time::now();
    with_db(engine, |db| db.ensure(session.id, &now))?;
    let seq = record(engine, session.id, &session.name, &Event::User { text: text.to_string(), from: Who::Person, about: about.map(|about| about.label.trim().to_string()), pictures: Vec::new() })
        .ok_or_else(|| BusError::internal("the chat could not store the message"))?;
    let told = super::as_told(text, about, &[]);
    let text = told.as_str();
    let first = {
        let mut loading = lock(&engine.chats.loading);
        match loading.get_mut(&session.id) {
            Some(waiting) => {
                waiting.words.push(text.to_string());
                None
            }
            None => {
                let serial = LOADS.fetch_add(1, Ordering::Relaxed);
                loading.insert(session.id, Loading { serial, thread, words: vec![text.to_string()], ready: None });
                Some(serial)
            }
        }
    };
    let session = session.clone();
    Ok((seq, move |engine: Arc<Engine>| {
        let Some(serial) = first else { return };
        emit_changed(&engine, session.id);
        let (waiting, its) = (engine.clone(), session.clone());
        let started = std::thread::Builder::new().name(format!("chat-{}-local", session.id)).spawn(move || load(&waiting, &its, model, serial));
        if let Err(e) = started {
            fail(&engine, &session, serial, &format!("Could not start the model: {e}"));
        }
    }))
}

/// The turn that waited for the model ends here, saying why.
fn fail(engine: &Engine, session: &Session, serial: u64, why: &str) {
    if !mine(engine, session.id, serial) || lock(&engine.chats.loading).remove(&session.id).is_none() {
        return;
    }
    record(engine, session.id, &session.name, &Event::Done { ok: false, stop: "error".into(), error: Some(why.to_string()), ms: 0, turns: 0, cost: None, tokens_in: 0, tokens_out: 0 });
    emit_changed(engine, session.id);
}

/// Load the model, read the person's data, and start the agent. On a thread of its own: a model
/// takes seconds to load.
fn load(engine: &Arc<Engine>, session: &Session, model: &'static Model, serial: u64) {
    let loaded = local_models::status(engine).is_some_and(|(running, ready)| running.id == model.id && ready);
    let call = format!("relay-load-{}", uuid::Uuid::new_v4().simple());
    if !loaded {
        // Written with the loads held: a stop takes this one out under the same lock before
        // it writes its own words, so the call stands before them or is not written at all
        // (after them, it would be a load nothing ever ends).
        let loading = lock(&engine.chats.loading);
        if !loading.get(&session.id).is_some_and(|waiting| waiting.serial == serial) {
            return;
        }
        record(engine, session.id, &session.name, &Event::Call { parent: None, id: call.clone(), name: LOAD.into(), summary: model.name.to_string(), input: json!({"model": model.id}), plus: 0, minus: 0 });
    }
    let port = local_models::ensure(engine, model);
    // Stopped while it loaded: the stop said so and ended the turn.
    if !mine(engine, session.id, serial) {
        return;
    }
    if !loaded {
        let (error, text) = match &port {
            Ok(_) => (false, String::new()),
            Err(why) => (true, why.clone()),
        };
        record(engine, session.id, &session.name, &Event::Output { parent: None, id: call, error, text });
    }
    let port = match port {
        Ok(port) => port,
        Err(why) => return fail(engine, session, serial, &why),
    };
    let Some((thread, words)) = lock(&engine.chats.loading).get(&session.id).filter(|waiting| waiting.serial == serial).map(|waiting| (waiting.thread, waiting.words.clone())) else { return };
    // How the person answered its proposals since it last heard goes first, as in a thread.
    let (heard, answers) = proposals::heard(engine, thread);
    let content = [heard.as_str(), &words.join("\n\n")].into_iter().filter(|part| !part.is_empty()).collect::<Vec<_>>().join("\n\n");
    // A small model starts with what the data says, so an easy question needs no tool call.
    let content = if LocalStyle::from_env().prefetch { threads::prefetched(engine, &content, None) } else { content };
    match lock(&engine.chats.loading).get_mut(&session.id).filter(|waiting| waiting.serial == serial) {
        Some(waiting) => waiting.ready = Some(Ready { port, content, counted: words.len(), answers }),
        None => return,
    }
    let start = relay_bus::Request::new(relay_bus::Actor::User, "chat.start", json!({"session": session.name}));
    if let Err(e) = engine.dispatch(start, crate::engine::Door::InProcess).into_result() {
        fail(engine, session, serial, &e.message);
    }
}

/// The server a chat's agent is about to be started on: its model's port, once it has loaded.
pub(crate) fn launching(engine: &Engine, session_id: Id) -> Option<u16> {
    lock(&engine.chats.loading).get(&session_id).and_then(|waiting| waiting.ready.as_ref().map(|ready| ready.port))
}

/// What the agent of a chat on a local model is started with, in place of a Claude agent's
/// arguments: Relay's short prompt for a small model and Relay's tools alone, as a thread's.
pub(crate) fn args(engine: &Engine, session: &Session, model: &Model) -> Vec<String> {
    let mut args: Vec<String> = [
        "--strict-mcp-config", "--mcp-config", &threads::mcp_config(engine),
        "--tools", "", "--allowedTools", "mcp__relay", "--setting-sources", "",
        "--system-prompt", threads::LOCAL_PROMPT, "--model", model.id,
    ].into_iter().map(str::to_string).collect();
    if let Some(reference) = session.provider_ref.as_deref().filter(|r| crate::providers::is_provider_ref(r)) {
        args.extend(["--resume".into(), reference.into()]);
    }
    args
}

/// Its environment beside a chat's own: the tools it is given and how they answer, and the
/// model's server in place of Anthropic's.
pub(crate) fn env(port: u16, model: &Model) -> Vec<(String, String)> {
    let style = LocalStyle::from_env();
    [("RELAY_MCP_OPS".to_string(), threads::local_ops().join(",")), ("RELAY_MCP_STYLE".to_string(), style.door())].into_iter()
        .chain(local_models::agent_env(port, model).into_iter().map(|(name, value)| (name.to_string(), value)))
        .collect()
}

/// The agent being started for `session_id`, as [`super::spawn`] registers it.
pub(super) fn starting(engine: &Engine, session_id: Id) -> Option<Local> {
    let loading = lock(&engine.chats.loading);
    let waiting = loading.get(&session_id)?;
    let ready = waiting.ready.as_ref()?;
    Some(Local {
        thread: waiting.thread, watch: Mutex::new(Watch::of(&ready.content)), said: AtomicBool::new(false),
        began: Mutex::new(std::time::Instant::now()), wrote: std::sync::atomic::AtomicU64::new(0),
    })
}

/// The agent has started: hand it what waited. After `chat.start` commits, with nothing locked.
pub(crate) fn deliver(engine: &Arc<Engine>, session_id: Id) {
    let Some(agent) = agent(engine, session_id) else { return };
    // Read as working before it stops reading as loading.
    lock(&agent.turn).working = true;
    let ready = lock(&engine.chats.loading).remove(&session_id).and_then(|waiting| waiting.ready.map(|ready| (ready, waiting.words)));
    let Some((ready, words)) = ready else {
        // Stopped as its agent started: it has nothing to answer.
        lock(&agent.turn).working = false;
        emit_changed(engine, session_id);
        return;
    };
    let mut content = ready.content;
    // Written while the data was read: after it, in order.
    for late in words.iter().skip(ready.counted) {
        content.push_str("\n\n");
        content.push_str(late);
    }
    match write_line(&agent, &user_line(&content)) {
        Ok(()) => {
            proposals::told(engine, &ready.answers);
            local_models::touch(engine);
        }
        Err(e) => {
            record(engine, session_id, &agent.name, &Event::Note { kind: "error".into(), text: format!("The agent did not take the message: {e}") });
        }
    }
    emit_changed(engine, session_id);
}

/// The person stopped a chat whose model was still loading: the turn ends, the model loads on.
pub(super) fn stop_loading(engine: &Engine, session_id: Id) {
    if lock(&engine.chats.loading).remove(&session_id).is_none() {
        return;
    }
    if let Some(session) = session_of(engine, session_id) {
        record(engine, session_id, &session.name, &Event::Note { kind: "stopped".into(), text: "You stopped it.".into() });
        record(engine, session_id, &session.name, &Event::Done { ok: false, stop: "error_during_execution".into(), error: None, ms: 0, turns: 0, cost: None, tokens_in: 0, tokens_out: 0 });
    }
    emit_changed(engine, session_id);
}

/// The model's server stopped (idle, another model picked, or it died): the agents that talked
/// to it are closed, and each chat's next message loads it again.
pub(crate) fn unloaded(engine: &Engine) {
    let agents: Vec<Arc<Agent>> = lock(&engine.chats.live).values().filter(|agent| agent.local.is_some()).cloned().collect();
    for agent in agents {
        super::shut(&agent, UNLOADED);
    }
}

impl Local {
    /// A message for a running agent: what it reads (the answers to its proposals first) and
    /// which answers those are.
    pub(super) fn turn(&self, engine: &Engine, text: &str) -> (String, Vec<(Id, String)>) {
        let (heard, answers) = proposals::heard(engine, self.thread);
        let content = [heard.as_str(), text].into_iter().filter(|part| !part.is_empty()).collect::<Vec<_>>().join("\n\n");
        lock(&self.watch).turn(&content);
        *lock(&self.began) = std::time::Instant::now();
        self.wrote.store(0, Ordering::SeqCst);
        self.said.store(false, Ordering::SeqCst);
        (content, answers)
    }

    /// One line the agent wrote, as the figure check keeps it: its answer so far, and what its
    /// tools gave it, whole (an event keeps only the start of a long answer).
    pub(super) fn observe(&self, line: &Value) {
        if !line["parent_tool_use_id"].is_null() {
            return;
        }
        let blocks = || line["message"]["content"].as_array().into_iter().flatten();
        match line["type"].as_str() {
            Some("assistant") => {
                let mut watch = lock(&self.watch);
                for block in blocks() {
                    match block["type"].as_str() {
                        Some("tool_use") => watch.answer.clear(),
                        Some("text") => {
                            if let Some(text) = block["text"].as_str().filter(|text| !text.trim().is_empty()) {
                                watch.answer.push_str(text);
                                watch.answer.push_str("\n\n");
                                self.said.store(true, Ordering::SeqCst);
                            }
                        }
                        _ => {}
                    }
                }
            }
            Some("user") => {
                for block in blocks().filter(|block| block["type"] == "tool_result") {
                    let text = match &block["content"] {
                        Value::String(text) => text.clone(),
                        Value::Array(parts) => parts.iter().filter_map(|part| part["text"].as_str()).collect::<Vec<_>>().join("\n"),
                        _ => String::new(),
                    };
                    lock(&self.watch).read(&text);
                }
            }
            _ => {}
        }
    }

    /// The agent finished a turn well. Figures that do not match what it read go back to it
    /// once, and this is true: the turn goes on. The second time, the chat says what still does
    /// not match. A turn that wrote the person nothing says so.
    pub(super) fn finished(&self, engine: &Engine, agent: &Agent, tokens: u64) -> bool {
        self.wrote.fetch_add(tokens, Ordering::SeqCst);
        let note = |kind: &str, text: String| {
            record(engine, agent.session_id, &agent.name, &Event::Note { kind: kind.into(), text });
        };
        if LocalStyle::from_env().check {
            let (read, asked, answer, again) = {
                let mut watch = lock(&self.watch);
                (watch.read.clone(), watch.asked.clone(), std::mem::take(&mut watch.answer), watch.asked_again)
            };
            let read: Vec<&str> = read.iter().map(|text| text.as_ref()).collect();
            let flags = crate::figures::check(&answer, &read, &asked, jiff::Zoned::now().date());
            if !flags.is_empty() && again {
                note("check", crate::figures::note(&flags, false));
            } else if !flags.is_empty() && write_line(agent, &user_line(&crate::figures::correction(&flags))).is_ok() {
                lock(&self.watch).asked_again = true;
                note("check", crate::figures::note(&flags, true));
                return true;
            }
        }
        if self.said.load(Ordering::SeqCst) {
            note("local", took(lock(&self.began).elapsed().as_millis() as u64, self.wrote.load(Ordering::SeqCst)));
        } else {
            note("error", threads::UNANSWERED.to_string());
        }
        false
    }
}

fn ask_id(proposal: Id) -> String {
    format!("proposal-{proposal}")
}

/// The proposal an ask of a chat stands for.
pub(crate) fn proposal_of(ask: &str) -> Option<Id> {
    ask.strip_prefix("proposal-")?.parse().ok()
}

/// A thread's agent proposed something. When the thread stands for a chat, the chat asks: the
/// person answers there (`chat.answer`). Never inside a handler: it reads the store.
pub(crate) fn proposed(engine: &Engine, proposal: &ProposalView) {
    let Some(session) = threads::chat_of(engine, proposal.thread_id).and_then(|id| session_of(engine, id)) else { return };
    let id = ask_id(proposal.id);
    if with_db(engine, |db| db.ask(session.id, &id, PROPOSAL)).unwrap_or(false) {
        record(engine, session.id, &session.name, &Event::Ask {
            id, source: PROPOSAL.into(), tool: None, call: None, title: proposal.summary.clone(),
            input: json!({"proposal": proposal.id}), reason: Some(proposal.why.clone()),
        });
        emit_changed(engine, session.id);
    }
}

/// A proposal was answered, here or by `thread.proposal.resolve`: its ask in the chat is too.
/// Never inside a handler.
pub(crate) fn resolved(engine: &Engine, proposal: &ProposalView) {
    let Some(session) = threads::chat_of(engine, proposal.thread_id).and_then(|id| session_of(engine, id)) else { return };
    let said = match proposal.status.as_str() {
        "approved" => Some((true, proposal.outcome.clone())),
        "declined" => Some((false, None)),
        "failed" => Some((false, Some(format!("Approved, but it could not be done: {}", proposal.outcome.as_deref().unwrap_or("no reason given"))))),
        "undone" => {
            record(engine, session.id, &session.name, &Event::Note { kind: "undone".into(), text: format!("Put back as it was: {}", proposal.summary) });
            None
        }
        _ => None,
    };
    if let Some((allow, reason)) = said {
        answered(engine, session.id, &session.name, &ask_id(proposal.id), allow, reason.as_deref());
    }
    emit_changed(engine, session.id);
}

#[cfg(test)]
mod tests {
    use super::took;

    #[test]
    fn what_an_answer_took_is_said_with_its_speed_when_the_server_counted() {
        assert_eq!(took(6_200, 236), "Answered in 6 s \u{b7} 38 tokens a second \u{b7} Nothing left this PC");
        assert_eq!(took(75_000, 0), "Answered in 1 m 15 s \u{b7} Nothing left this PC");
        assert_eq!(took(400, 30), "Answered in under a second \u{b7} Nothing left this PC");
    }
}
