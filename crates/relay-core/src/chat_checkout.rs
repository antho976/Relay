//! A chat whose checkout is still being made (docs/engine/CHAT.md, "A chat starts at once").
//!
//! A checkout of its own takes a fetch and a `git worktree add`: most of a second on a large
//! repository, more on a slow network. `session.create` with `later` answers before either, so the
//! chat is in the list at once, and a thread makes the checkout (`session::make_checkout`). What
//! the person writes meanwhile is stored and shown as any message, and handed to the agent once it
//! has started there (`chat.start`), as a chat on a model of this PC hands over what waited for
//! its model.

use super::{agent, emit_changed, give, left_unread, lock, record, session_of, turn_of, with_db, with_unread};
use crate::engine::Engine;
use crate::handlers::design::ready::Ready;
use relay_bus::ops::chat::About;
use relay_bus::types::{Id, Session};
use relay_bus::BusError;
use relay_chat::{Event, Who};
use serde_json::json;
use std::sync::Arc;

/// The call a chat shows while its checkout is made.
pub const CHECKOUT: &str = "relay.checkout";

/// A chat whose checkout is being made.
#[derive(Default)]
pub(crate) struct Making {
    /// The branch it is made on, said in the chat.
    branch: String,
    /// What the agent reads first: the person's messages that wait, oldest first.
    words: Vec<String>,
    /// The checkout is there and the agent is being started on it.
    ready: bool,
    /// The call the chat shows for it, once words wait.
    call: Option<String>,
    /// All that waits asks for drawings: the turn runs at a drawing's effort.
    quick: bool,
    /// What waits holds the design-canvas skill.
    knows_design: bool,
}

/// Whether the design-canvas skill waits with the words for the agent.
pub(super) fn knows_design(engine: &Engine, session_id: Id) -> bool {
    lock(&engine.chats.making).get(&session_id).is_some_and(|making| making.knows_design)
}

/// The checkout of `session_id` is about to be made on `branch`. Before its `session.create`
/// answers: the first `chat.write` must find it.
pub(crate) fn begin(engine: &Engine, session_id: Id, branch: &str) {
    lock(&engine.chats.making).insert(session_id, Making { branch: branch.to_string(), ..Making::default() });
}

/// Whether the chat's checkout is being made.
pub(crate) fn making(engine: &Engine, session_id: Id) -> bool {
    lock(&engine.chats.making).contains_key(&session_id)
}

/// Whether words wait for the checkout: the chat reads as working.
pub(crate) fn waiting(engine: &Engine, session_id: Id) -> bool {
    lock(&engine.chats.making).get(&session_id).is_some_and(|making| !making.words.is_empty())
}

/// Whether the agent is about to start on the checkout, made (`chat.start`).
pub(crate) fn ready(engine: &Engine, session_id: Id) -> bool {
    lock(&engine.chats.making).get(&session_id).is_some_and(|making| making.ready)
}

/// `chat.write` while the checkout is made: the words are stored now, for the agent to read once
/// it starts, and `also` after them in Relay's own. `None` when the checkout is no longer being made: the caller writes as to any chat.
pub(crate) fn keep(engine: &Engine, session: &Session, text: &str, about: Option<&About>, pictures: Vec<String>, also: Option<&str>, ready: &Ready) -> Result<Option<i64>, BusError> {
    // Held while stored: what `deliver` takes is all that was kept, or this finds nothing.
    let mut making = lock(&engine.chats.making);
    let Some(waiting) = making.get_mut(&session.id) else { return Ok(None) };
    let now = crate::time::now();
    with_db(engine, |db| db.ensure(session.id, &now))?;
    let mut told = super::as_told(text, about, &pictures);
    if let Some(also) = also {
        told.push_str(&format!("\n\n[Relay: {also}]"));
    }
    if let Some(words) = &ready.told {
        told.push_str(&format!("\n\n[Relay: {words}]"));
    }
    let seq = record(engine, session.id, &session.name, &Event::User { text: text.to_string(), from: Who::Person, about: about.map(|about| about.label.trim().to_string()), pictures })
        .ok_or_else(|| BusError::internal("the chat could not store the message"))?;
    if waiting.call.is_none() && !waiting.ready {
        let call = format!("relay-checkout-{}", uuid::Uuid::new_v4().simple());
        record(engine, session.id, &session.name, &Event::Call { parent: None, id: call.clone(), name: CHECKOUT.into(), summary: waiting.branch.clone(), input: json!({"branch": waiting.branch}), plus: 0, minus: 0 });
        waiting.call = Some(call);
    }
    waiting.quick = ready.quick && (waiting.words.is_empty() || waiting.quick);
    waiting.knows_design |= ready.skill;
    waiting.words.push(with_unread(engine, session.id, &told));
    Ok(Some(seq))
}

/// `words` for an agent started now on a checkout that is there: its last one left with a
/// conversation Claude no longer has.
pub(super) fn again(engine: &Arc<Engine>, session_id: Id, words: Vec<String>) {
    lock(&engine.chats.making).insert(session_id, Making { words, ..Making::default() });
    made(engine, session_id, Ok(()));
}

/// The call shown for the checkout ends, as it went.
fn ended(engine: &Engine, session: &Session, waiting: &mut Making, error: Option<&str>) {
    if let Some(call) = waiting.call.take() {
        record(engine, session.id, &session.name, &Event::Output { parent: None, id: call, error: error.is_some(), text: error.unwrap_or_default().to_string(), pictures: Vec::new() });
    }
}

/// The thread that made the checkout is done with it. Made, the agent starts on what waited (or,
/// when nothing did, on the next message); not, the turn that waited ends saying why, and the
/// next message tries again (`chat.write` makes a missing checkout before it starts the agent).
pub(crate) fn made(engine: &Arc<Engine>, session_id: Id, outcome: Result<(), String>) {
    let Some(session) = session_of(engine, session_id) else {
        lock(&engine.chats.making).remove(&session_id);
        return;
    };
    {
        let mut making = lock(&engine.chats.making);
        let Some(waiting) = making.get_mut(&session_id) else { return };
        ended(engine, &session, waiting, outcome.as_ref().err().map(String::as_str));
        match &outcome {
            Ok(()) if !waiting.words.is_empty() => waiting.ready = true,
            Ok(()) => {
                making.remove(&session_id);
                return;
            }
            Err(why) => {
                let words = making.remove(&session_id).map(|waiting| waiting.words).unwrap_or_default();
                drop(making);
                if !words.is_empty() {
                    left_unread(engine, session_id, words);
                    record(engine, session_id, &session.name, &Event::Done { ok: false, stop: "error".into(), error: Some(why.clone()), ms: 0, turns: 0, cost: None, tokens_in: 0, tokens_out: 0, context: 0, window: 0 });
                }
                emit_changed(engine, session_id);
                return;
            }
        }
    }
    let start = relay_bus::Request::new(relay_bus::Actor::User, "chat.start", json!({"session": session.name}));
    if let Err(e) = engine.dispatch(start, crate::engine::Door::InProcess).into_result() {
        let waiting = lock(&engine.chats.making).remove(&session_id);
        if let Some(waiting) = waiting {
            left_unread(engine, session_id, waiting.words);
            record(engine, session_id, &session.name, &Event::Done { ok: false, stop: "error".into(), error: Some(e.message), ms: 0, turns: 0, cost: None, tokens_in: 0, tokens_out: 0, context: 0, window: 0 });
            emit_changed(engine, session_id);
        }
    }
}

/// The agent has started on the checkout: hand it what waited. After `chat.start` commits, with
/// nothing locked.
pub(crate) fn deliver(engine: &Arc<Engine>, session_id: Id) {
    let Some(agent) = agent(engine, session_id) else {
        // It left as it started. What waited for it is over: kept, the chat read as working for
        // good, each message was kept for an agent that never came, and the session could not be
        // closed while its checkout read as being made.
        let left = {
            let mut making = lock(&engine.chats.making);
            if making.get(&session_id).is_some_and(|waiting| waiting.ready) { making.remove(&session_id) } else { None }
        };
        if let Some(waiting) = left {
            // Words stopped as it started were said to be over already (`stop_waiting`).
            if !waiting.words.is_empty() {
                let name = session_of(engine, session_id).map(|session| session.name).unwrap_or_default();
                let error = Some("The agent stopped before it read the message. Write again to start it.".to_string());
                left_unread(engine, session_id, waiting.words);
                record(engine, session_id, &name, &Event::Done { ok: false, stop: "error".into(), error, ms: 0, turns: 0, cost: None, tokens_in: 0, tokens_out: 0, context: 0, window: 0 });
            }
            emit_changed(engine, session_id);
        }
        return;
    };
    // Read as working before it stops reading as waiting.
    turn_of(&agent).begin();
    let Making { words, quick, knows_design, .. } = lock(&engine.chats.making).remove(&session_id).unwrap_or_default();
    turn_of(&agent).knows_design |= knows_design;
    if words.is_empty() {
        // Stopped as its agent started: it has nothing to answer.
        turn_of(&agent).end();
    } else if let Err(e) = give(&agent, &words.join("\n\n"), quick) {
        record(engine, session_id, &agent.name, &Event::Note { kind: "error".into(), text: format!("The agent did not take the message: {e}") });
    }
    emit_changed(engine, session_id);
}

/// The person stopped a chat whose words waited for its checkout: the turn ends, the checkout is
/// still made (its call ends when it is).
pub(super) fn stop_waiting(engine: &Engine, session_id: Id) {
    let Some(session) = session_of(engine, session_id) else { return };
    {
        let mut making = lock(&engine.chats.making);
        let Some(waiting) = making.get_mut(&session_id).filter(|waiting| !waiting.words.is_empty()) else { return };
        waiting.words.clear();
        record(engine, session_id, &session.name, &Event::Note { kind: "stopped".into(), text: "You stopped it.".into() });
        record(engine, session_id, &session.name, &Event::Done { ok: false, stop: "error_during_execution".into(), error: None, ms: 0, turns: 0, cost: None, tokens_in: 0, tokens_out: 0, context: 0, window: 0 });
    }
    emit_changed(engine, session_id);
}

#[cfg(test)]
mod tests {
    use super::{deliver, lock, making, Making};
    use crate::engine::Engine;

    /// The agent started on a made checkout left before it was handed what waited: the chat no
    /// longer reads as waiting on it, says so, and the session can be closed. A checkout still
    /// being made is left be.
    #[test]
    fn an_agent_that_leaves_as_it_starts_leaves_nothing_waiting() {
        let engine = Engine::new(crate::Instance::Test, crate::Store::open_memory().unwrap());
        // No watcher: it takes a chat with no session as closed.
        engine.chats.watching.set(()).unwrap();
        let waiting = |ready| Making { branch: "b".into(), words: vec!["hello".into()], ready, ..Making::default() };
        lock(&engine.chats.making).insert(7, waiting(false));
        deliver(&engine, 7);
        assert!(making(&engine, 7), "its checkout is still being made");
        lock(&engine.chats.making).insert(7, waiting(true));
        deliver(&engine, 7);
        assert!(!making(&engine, 7) && !super::super::working(&engine, 7), "the chat read as working for good");
        let page = super::super::with_db(&engine, |db| db.page(7, None, None, super::super::GET_BUDGET)).unwrap();
        let kinds: Vec<_> = page.events().map(|event| (event.event()["t"].as_str().unwrap_or("").to_string(), event.event()["ok"].as_bool())).collect();
        assert_eq!(kinds, [("done".to_string(), Some(false))], "the turn that waited ends, failed");
    }
}
