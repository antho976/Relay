//! The tools a chat's agent is given (docs/V5.md, "Relay's tools"): seven, named for what they are
//! for, in place of one tool per bus op. Of 215 ops named to every agent, 20 made nine calls in
//! ten; the rest stay a shell command away (`$RELAY_BIN`).
//!
//! Each tool stands for one or more ops and is answered by them, so a refusal reads as the op's
//! own. `relay mcp` offers these when it is started for a chat (`RELAY_MCP_STYLE=chat`, set by the
//! engine), with the ops of the plugins that are on for the project ([`PLUGIN_OPS`]).
//!
//! `data` of the plan comes with the step that makes it work (questions about data).

use serde_json::{Map, Value, json};

/// Ops a chat is offered as they are, each when its plugin is on for the project.
pub const PLUGIN_OPS: &[&str] = &["design.*", "video.*"];

/// What a call of one of the tools asks the bus for.
#[derive(Debug, PartialEq)]
pub enum Call {
    /// One op, answered as that op answers.
    Op(&'static str, Value),
    /// Who else works here: peers, devices and the machine, read and told in short.
    Who,
}

fn tool(name: &str, about: &str, properties: Value, required: &[&str]) -> Value {
    json!({
        "name": name, "title": name, "description": about,
        "inputSchema": {"type": "object", "properties": properties, "required": required, "additionalProperties": false},
    })
}

/// The tools, as `tools/list` names them.
pub fn tools() -> Vec<Value> {
    let texts = json!({"type": "array", "items": {"type": "string"}});
    vec![
        tool("plan", "Write this chat's plan: every step in order, each time. The files of steps not done are held for you; the answer names any that someone else holds.", json!({
            "steps": {"type": "array", "items": {"type": "object", "required": ["text"], "additionalProperties": false, "properties": {
                "text": {"type": "string", "description": "What the step does, in a line."},
                "files": {"type": "array", "items": {"type": "string"}, "description": "Files it touches, from the folder's root."},
                "state": {"enum": ["todo", "doing", "done"]},
            }}},
        }), &["steps"]),
        tool("who", "Who else works in this project, on which files, and what holds the phones and the machine.", json!({}), &[]),
        tool("ask", "Ask the person. It goes in their list and their answer comes to this chat: carry on meanwhile.", json!({
            "question": {"type": "string", "description": "One sentence they can answer without reading the chat."},
            "detail": {"type": "string", "description": "What it is about and what a yes sets off, when the question does not say."},
            "options": {"type": "array", "items": {"type": "string"}, "description": "Two to six answers. Without them it is yes or no."},
            "versions": {"type": "array", "items": {"type": "string"}, "description": "Two to six files of one kind to choose between."},
            "look_at": {"type": "string", "description": "One video, picture or sound for them to mark up."},
        }), &["question"]),
        tool("guardrail", "What would be refused here, before you do it (`paths`, `commands`); or, with `request`, ask the person for an exception.", json!({
            "paths": texts, "commands": texts,
            "request": {"type": "object", "required": ["kind", "value", "reason"], "additionalProperties": false, "properties": {
                "kind": {"enum": ["command", "path", "cap"]},
                "value": {"type": "string", "description": "The exact command, the path, or `files=N lines=M`."},
                "reason": {"type": "string", "description": "Why you cannot go on without it. They read this."},
            }},
        }), &[]),
        tool("wait", "Wait until something happens in Relay, instead of looking again and again.", json!({
            "for": {"type": "array", "items": {"type": "string"}, "description": "Event names, or `prefix.*`. Empty is anything."},
            "matching": {"type": "object", "description": "Only an event whose payload has these keys with these values."},
            "seconds": {"type": "number", "description": "How long at most. 60 when left out."},
        }), &[]),
        tool("show", "Open a file, or a file's changes, in the panel beside this chat, for the person to look at.", json!({
            "file": {"type": "string", "description": "A file, from the folder's root."},
            "change": {"type": "string", "description": "A file whose changes to show, from the folder's root."},
        }), &[]),
        tool("message", "Write to someone else working here, by name; `*` is everyone. It reaches them at once and starts their turn if they are idle: only when it changes what they do next. What others write to you arrives in this chat by itself.", json!({
            "to": {"type": "string"}, "text": {"type": "string"},
        }), &["to", "text"]),
    ]
}

/// `fields` of `args` that are there and not null.
fn taken(args: &Value, fields: &[(&str, &str)]) -> Map<String, Value> {
    fields.iter().filter_map(|(from, to)| args.get(*from).filter(|value| !value.is_null()).map(|value| (to.to_string(), value.clone()))).collect()
}

/// What a call of `name` asks for. `None` when it is not one of the tools; `Err` says what is
/// missing, in the words of the tool.
pub fn call(name: &str, args: &Value, session: Option<&str>, project: Option<i64>) -> Option<Result<Call, String>> {
    let with_project = |mut payload: Map<String, Value>| {
        if let Some(project) = project {
            payload.insert("project_id".into(), json!(project));
        }
        Value::Object(payload)
    };
    Some(Ok(match name {
        "plan" => Call::Op("chat.plan", Value::Object(taken(args, &[("steps", "steps")]))),
        "who" => Call::Who,
        "ask" => {
            if let Some(path) = args.get("look_at").filter(|path| !path.is_null()) {
                let mut payload = taken(args, &[("question", "question")]);
                payload.insert("path".into(), path.clone());
                Call::Op("ask.review", Value::Object(payload))
            } else if args.get("versions").is_some_and(|versions| !versions.is_null()) {
                Call::Op("ask.pick", Value::Object(taken(args, &[("question", "question"), ("detail", "detail"), ("versions", "versions")])))
            } else {
                Call::Op("ask.question", Value::Object(taken(args, &[("question", "question"), ("detail", "detail"), ("options", "options")])))
            }
        }
        "guardrail" => match args.get("request").filter(|request| request.is_object()) {
            Some(request) => {
                let Some(session) = session else { return Some(Err("only a chat asks for an exception".into())) };
                let mut payload = taken(request, &[("kind", "kind"), ("value", "value"), ("reason", "reason")]);
                payload.insert("session".into(), json!(session));
                Call::Op("guardrail.request", Value::Object(payload))
            }
            None => {
                let payload = taken(args, &[("paths", "paths"), ("commands", "commands")]);
                if payload.is_empty() {
                    return Some(Err("name the `paths` or `commands` you mean to use, or a `request`".into()));
                }
                Call::Op("guardrail.explain", with_project(payload))
            }
        },
        "wait" => {
            let mut payload = taken(args, &[("for", "events"), ("matching", "matching")]);
            if let Some(seconds) = args.get("seconds").and_then(Value::as_f64) {
                payload.insert("timeout_ms".into(), json!((seconds.max(0.) * 1000.) as u64));
            }
            Call::Op("bus.wait", Value::Object(payload))
        }
        "show" => Call::Op("chat.show", Value::Object(taken(args, &[("file", "file"), ("change", "change")]))),
        "message" => Call::Op("mailbox.send", with_project(taken(args, &[("to", "to"), ("text", "text")]))),
        _ => return None,
    }))
}

/// `value` without what says nothing: nulls, empty lists and empty text.
fn short(value: &Value, keep: &[&str]) -> Value {
    Value::Object(keep.iter().filter_map(|key| {
        let field = value.get(*key)?;
        let empty = field.is_null() || field.as_array().is_some_and(Vec::is_empty) || field.as_str().is_some_and(str::is_empty);
        (!empty).then(|| (key.to_string(), field.clone()))
    }).collect())
}

/// `who`'s answer, from what `session.peers`, `device.leases` and `machine.turns` said (each
/// `None` when it could not be read): only what someone holds or does.
pub fn who(peers: Option<&Value>, leases: Option<&Value>, machine: Option<&Value>) -> Value {
    let list = |from: Option<&Value>, key: &str, keep: &[&str]| -> Vec<Value> {
        from.and_then(|value| value[key].as_array()).map(|rows| rows.iter().map(|row| short(row, keep)).collect()).unwrap_or_default()
    };
    let mut out = Map::new();
    // A chat nobody has written in yet works on nothing.
    let working: Vec<Value> = list(peers, "peers", &["session", "state", "intent", "claimed", "branch"]).into_iter().filter(|peer| peer["state"] != "created").collect();
    out.insert("working_here".into(), json!(working));
    let held = list(leases, "leases", &["device", "session", "action", "since"]);
    if !held.is_empty() {
        out.insert("phones_held".into(), json!(held));
    }
    let turns = list(machine, "turns", &["session", "what", "state", "memory_mb", "gpu_mb", "position"]);
    if !turns.is_empty() {
        out.insert("machine".into(), json!(turns));
    }
    if machine.is_some_and(|machine| machine["playing"] == true) {
        out.insert("playing".into(), json!("The person is playing: nothing heavy starts until they stop."));
    }
    Value::Object(out)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn op(name: &str, args: Value) -> (&'static str, Value) {
        match call(name, &args, Some("calm-otter"), Some(3)).unwrap().unwrap() {
            Call::Op(op, payload) => (op, payload),
            Call::Who => panic!("{name} is not one op"),
        }
    }

    #[test]
    fn each_tool_asks_the_bus_for_what_it_stands_for() {
        assert_eq!(op("plan", json!({"steps": [{"text": "Read"}]})), ("chat.plan", json!({"steps": [{"text": "Read"}]})));
        assert_eq!(op("ask", json!({"question": "Ship it?"})), ("ask.question", json!({"question": "Ship it?"})));
        assert_eq!(op("ask", json!({"question": "Which?", "options": ["a", "b"], "detail": null})), ("ask.question", json!({"question": "Which?", "options": ["a", "b"]})));
        assert_eq!(op("ask", json!({"question": "Which cut?", "versions": ["a.mp4", "b.mp4"]})), ("ask.pick", json!({"question": "Which cut?", "versions": ["a.mp4", "b.mp4"]})));
        assert_eq!(op("ask", json!({"question": "Is the pace right?", "look_at": "out/a.mp4"})), ("ask.review", json!({"question": "Is the pace right?", "path": "out/a.mp4"})));
        assert_eq!(op("guardrail", json!({"commands": ["git push --force"]})), ("guardrail.explain", json!({"commands": ["git push --force"], "project_id": 3})));
        assert_eq!(
            op("guardrail", json!({"request": {"kind": "command", "value": "git push --force", "reason": "rebased"}})),
            ("guardrail.request", json!({"kind": "command", "value": "git push --force", "reason": "rebased", "session": "calm-otter"})),
        );
        assert_eq!(op("wait", json!({"for": ["ask.answered"], "seconds": 90})), ("bus.wait", json!({"events": ["ask.answered"], "timeout_ms": 90000})));
        assert_eq!(op("message", json!({"to": "jade-urchin", "text": "wire.rs is yours"})), ("mailbox.send", json!({"to": "jade-urchin", "text": "wire.rs is yours", "project_id": 3})));
        assert_eq!(op("show", json!({"change": "src/wire.rs"})), ("chat.show", json!({"change": "src/wire.rs"})));
        assert_eq!(call("who", &json!({}), None, None), Some(Ok(Call::Who)));
        assert!(call("guardrail", &json!({}), Some("calm-otter"), Some(3)).unwrap().is_err());
        assert!(call("session.bootstrap", &json!({}), None, None).is_none());
    }

    /// V5.md's bar: the names that are always there cost under 300 tokens. Their whole
    /// descriptions and fields are counted here, in words, since they travel with the names.
    #[test]
    fn the_tools_are_few_and_short() {
        let tools = tools();
        let names: Vec<&str> = tools.iter().map(|tool| tool["name"].as_str().unwrap()).collect();
        assert_eq!(names, ["plan", "who", "ask", "guardrail", "wait", "show", "message"]);
        let words = serde_json::to_string(&tools).unwrap().split(|c: char| !c.is_alphanumeric()).filter(|word| !word.is_empty()).count();
        assert!(words < 620, "{words} words in the tools' names, fields and descriptions");
    }

    #[test]
    fn who_tells_only_what_someone_holds_or_does() {
        let peers = json!({"peers": [
            {"session": "jade-urchin", "state": "running", "intent": "the phone's link", "claimed": ["src/wire.rs"], "task_title": null, "branch": "relay/jade-urchin"},
            {"session": "spry-walrus", "state": "idle", "intent": null, "claimed": [], "branch": ""},
            {"session": "new-chat", "state": "created", "intent": null, "claimed": [], "branch": "relay/new-chat"},
        ]});
        let machine = json!({"turns": [{"session": "jade-urchin", "what": "Unreal editor", "state": "running", "memory_mb": 9000.0, "gpu_mb": 4000.0, "why": null}], "playing": true});
        let told = who(Some(&peers), Some(&json!({"leases": []})), Some(&machine));
        assert_eq!(told["working_here"], json!([
            {"session": "jade-urchin", "state": "running", "intent": "the phone's link", "claimed": ["src/wire.rs"], "branch": "relay/jade-urchin"},
            {"session": "spry-walrus", "state": "idle"},
        ]));
        assert!(told.get("phones_held").is_none());
        assert_eq!(told["machine"][0]["what"], "Unreal editor");
        assert!(told["playing"].as_str().unwrap().contains("playing"));
        assert_eq!(who(None, None, None), json!({"working_here": []}));
    }
}
