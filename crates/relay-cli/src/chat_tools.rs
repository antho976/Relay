//! The tools a chat's agent is given (docs/V5.md, "Relay's tools"): eight, named for what they are
//! for, in place of one tool per bus op. Of 215 ops named to every agent, 20 made nine calls in
//! ten; the rest stay a shell command away (`relay`).
//!
//! Each tool stands for one or more ops and is answered by them, so a refusal reads as the op's
//! own. `relay mcp` offers these when it is started for a chat (`RELAY_MCP_STYLE=chat`, set by the
//! engine), with the ops of the plugins that are on for the project ([`PLUGIN_OPS`]).
//!
//! `data` is the person's own data (money, training, clips, notes, videos), read and never
//! changed. Nothing of it is told at a chat's start: a call with no name lists what there is
//! ([`DATA`]), and a reading comes worked out in words where Relay has the words
//! (`relay_core::readings`, the ones a model on this PC is given), so a question about a month's
//! spending costs a few hundred tokens and not the ledger.

use serde_json::{Map, Value, json};

/// Ops a chat is offered as they are, each when its plugin is on for the project. Of Design's,
/// the few a drawing takes (V5.md): the markup way in and out, finding, looking, and pictures.
/// The others stay a shell command away, design.apply's edit lists among them.
pub const PLUGIN_OPS: &[&str] = &[
    "design.draw", "design.read", "design.find", "design.render", "design.list", "design.asset.add", "design.icon.list", "design.icon.save", "design.picture.search", "design.picture.add",
    "video.*",
    // Any project's, a game's above all: no plugin brings them.
    "sound.*",
];

/// The plugin ops a chat's first move takes: Claude Code is told to load them with the chat
/// (`_meta`'s `anthropic/alwaysLoad`), as it is the chat's own few tools, where any other is
/// looked for before its first call (`ToolSearch`, a whole round of the model). A drawing asked
/// for is a `design.draw` straight away; revising one begins with `design.read`.
pub const AT_HAND: &[&str] = &["design.draw", "design.read"];

/// What a call of one of the tools asks the bus for.
#[derive(Debug, PartialEq)]
pub enum Call {
    /// One op, answered as that op answers.
    Op(&'static str, Value),
    /// Who else works here: peers, devices and the machine, read and told in short.
    Who,
    /// One read of the person's data, answered in words where Relay has them.
    Read(&'static str, Value),
    /// What `data` can read.
    Menu,
    /// Words of the tool's own: how to use a part of it that few chats need.
    Told(&'static str),
}

/// What `data` reads: its name, the op that answers, and a line for the list (`with` names the
/// arguments worth knowing; `relay schema <op>` has them all).
pub const DATA: &[(&str, &str, &str)] = &[
    ("past", "past.search", "How this project's earlier chats did something, closed ones too. with: query (the fault, a file, an error's words), or id for one whole."),
    ("money", "money.summary", "This budget month worked out: spent, income, left, pace, every category, the biggest expenses, last month, accounts, bills, goals."),
    ("money.entries", "money.tx.list", "The entries of a budget month or of days, added up by category, week and day. with: period_offset (0 this month, -1 last), or from and to (YYYY-MM-DD); query (a word of the note), category_id, account_id."),
    ("money.lists", "money.lists", "Accounts and categories with their ids, and the currency."),
    ("money.series", "money.series", "A figure month by month or week by week, for a trend or a chart. with: measure, by, periods, category, cumulative."),
    ("money.investments", "money.invest.summary", "Holdings: what each is worth, cost and gain, by account."),
    ("money.investments.activity", "money.invest.list", "Buys, sells, deposits and dividends, newest first. with: account_id, type, since, limit."),
    ("gym", "gym.summary", "Training lately: workouts a week, records, which lifts go up and which stall."),
    ("gym.workouts", "gym.sessions", "Workouts, newest first, each with its lifts, sets and volume. with: from, to, limit."),
    ("gym.workout", "gym.session.get", "One workout, every set. with: id."),
    ("gym.lifts", "gym.lifts", "Every lift: how often, its best set, the last four weeks beside the four before."),
    ("gym.lift", "gym.lift.get", "One lift's history, session by session. with: name, limit."),
    ("gym.cardio", "gym.cardio", "Cardio and rest days, newest first. with: limit."),
    ("gym.series", "gym.series", "A training figure over time, for a trend or a chart. with: measure, by, periods, lift."),
    ("clips", "clips.summary", "Clips: what waits for review, what is scheduled, what was posted."),
    ("clips.list", "clips.clip.list", "Clips, best first in each VOD. with: vod_id, states."),
    ("clips.vods", "clips.vod.list", "Every VOD and where its work stands."),
    ("notes", "notes.list", "This project's notes."),
    ("note", "notes.get", "One note, whole. with: id."),
    ("videos", "video.list", "This project's videos."),
];

/// How a job is split, told when asked for (`plan` with an empty `split`): one chat in many splits
/// one, and every chat pays for what a tool's description says on every request.
pub const SPLIT: &str = "A job too big for one chat: 2 to 8 parts, each done by a chat of its own once the person agrees. Read the code first, then call plan with `split`, a list of:
{\"text\": \"what the part does, one line\", \"brief\": \"what its chat must know, which has read nothing of this one: the goal, what is decided, where to look, how to check it\", \"files\": [\"every file or folder it changes, new ones too\"], \"after\": [1]}
- Parts that run at once share no file. What several need (a type, a registry, a schema, a lock file) you commit first yourself, or it is a part the others come `after` (by number, earlier in the list): they start from its work.
- Parts start from your last commit, on your model. Relay checks that no two share a file, asks the person, starts the chats, joins their work and tells you once, when all are done.
- Fewer, larger parts: each chat reads the code again, some 15,000 tokens before its first edit. A part under half an hour of work is a step of your own `plan`.";

/// How a chat shows a chart (`relay_chat::chart`): said with the list, since a chart is asked for
/// with a series' arguments.
const CHART: &str = "To show a chart, write a fenced block with the language `chart` holding one JSON object: `type` (bar, line or donut), \
`title`, and `query` with money.series' arguments or `gym` with gym.series'. Relay draws it from the data and again when the data changes, so copy no figures into it.";

/// What `data` answers when asked for nothing: every name with what it holds.
#[cfg(test)]
pub fn menu() -> String {
    menu_of(|_| true)
}

/// [`menu`] of what this chat may read (`readable`, by op): the person's money and training only
/// where Your data is on for its project (`plugins/your-data`), and saying so where it is not.
pub fn menu_of(readable: impl Fn(&str) -> bool) -> String {
    let mut lines = vec!["Call data again with `of`, and `with` for its arguments. Reading only: nothing here changes anything.".to_string()];
    lines.extend(DATA.iter().filter(|(_, op, _)| readable(op)).map(|(name, _, about)| format!("- {name}: {about}")));
    if DATA.iter().any(|(_, op, _)| !readable(op)) {
        lines.push("The person's budget, investments and training are not read in this project: Your data is off here, and only the person switches it on, under Plugins.".to_string());
    }
    if readable("money.series") || readable("gym.series") {
        lines.push(CHART.to_string());
    }
    lines.join("\n")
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
            "split": {"type": "array", "items": {"type": "object"}, "description": "In place of steps, for a job too big for one chat: its parts, a chat each. Send [] to read how."},
        }), &[]),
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
        tool("show", "Open a file, a file's changes or a design in the panel beside this chat, for the person to look at. In your reply, what you made is a card they press when it is a link on a line of its own: `[Desk](relay:design/12/desk-layer)`, `[The check](relay:change/src/check.rs)`, `relay:changes`, `relay:file/`, `relay:video/3`, or `![The page](shot.png)` for a picture.", json!({
            "file": {"type": "string", "description": "A file, from the folder's root."},
            "change": {"type": "string", "description": "A file whose changes to show, from the folder's root."},
            "design": {"type": "integer", "description": "A design's id."},
            "layer": {"type": "string", "description": "With design: the layer to go to."},
        }), &[]),
        tool("data", "Look up `past`: how earlier chats here solved or built something (with: {query}), before working it out again. Or the person's own data: money, training, clips, notes, videos. With nothing, it lists what there is.", json!({
            "of": {"type": "string", "description": "What to read, as the list names it: `money`, `gym.lift`."},
            "with": {"type": "object", "description": "That reading's own arguments."},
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
        "plan" => match args.get("split").filter(|split| !split.is_null()) {
            Some(split) if split.as_array().is_some_and(Vec::is_empty) && !args["steps"].as_array().is_some_and(|steps| !steps.is_empty()) => Call::Told(SPLIT),
            Some(split) if split.as_array().is_some_and(|parts| !parts.is_empty()) => Call::Op("chat.split", json!({"parts": split})),
            _ => Call::Op("chat.plan", Value::Object(taken(args, &[("steps", "steps")]))),
        },
        "who" => Call::Who,
        "ask" => {
            if let Some(path) = args.get("look_at").filter(|path| !path.is_null()) {
                let mut payload = taken(args, &[("question", "question"), ("detail", "detail")]);
                payload.insert("path".into(), path.clone());
                Call::Op("ask.review", Value::Object(payload))
            } else if let Some(versions) = args.get("versions").filter(|versions| !versions.is_null()) {
                // `ask.pick` takes each version as `{path, label}`; the tool's are paths.
                let versions = match versions {
                    Value::Array(all) => Value::Array(all.iter().map(|version| match version {
                        Value::String(path) => json!({"path": path}),
                        other => other.clone(),
                    }).collect()),
                    other => other.clone(),
                };
                let mut payload = taken(args, &[("question", "question"), ("detail", "detail")]);
                payload.insert("versions".into(), versions);
                Call::Op("ask.pick", Value::Object(payload))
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
        "show" => Call::Op("chat.show", Value::Object(taken(args, &[("file", "file"), ("change", "change"), ("design", "design_id"), ("layer", "layer")]))),
        "data" => {
            let Some(of) = args.get("of").and_then(Value::as_str).map(str::trim).filter(|of| !of.is_empty()) else { return Some(Ok(Call::Menu)) };
            let Some((_, op, _)) = DATA.iter().find(|(name, ..)| *name == of) else {
                let names: Vec<&str> = DATA.iter().map(|(name, ..)| *name).collect();
                return Some(Err(format!("there is no `{of}` to read; `of` is one of: {}", names.join(", "))));
            };
            let with = args.get("with").and_then(Value::as_object).cloned().unwrap_or_default();
            // One past turn, by the number a search gave it.
            if *op == "past.search" && with.contains_key("id") {
                return Some(Ok(Call::Read("past.get", Value::Object(with))));
            }
            // A project's own things are read for this chat's project.
            let payload = if matches!(*op, "notes.list" | "video.list") && !with.contains_key("project_id") { with_project(with) } else { Value::Object(with) };
            Call::Read(op, payload)
        }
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

/// `who`'s answer for the chat `me`, from what `session.peers`, `device.leases` and
/// `machine.turns` said (each `None` when it could not be read): only what someone holds or does.
/// The chat that asks is at work, asking: it is first of those working here, as itself
/// (`session.peers` leaves it out).
pub fn who(me: Option<&str>, peers: Option<&Value>, leases: Option<&Value>, machine: Option<&Value>) -> Value {
    let list = |from: Option<&Value>, key: &str, keep: &[&str]| -> Vec<Value> {
        from.and_then(|value| value[key].as_array()).map(|rows| rows.iter().map(|row| short(row, keep)).collect()).unwrap_or_default()
    };
    let mut out = Map::new();
    // A chat nobody has written in yet works on nothing. One between turns is not at work, but
    // its files are still its own; one asleep, or idle for half a day, holds nothing it claimed.
    let rows: Vec<&Value> = peers.and_then(|value| value["peers"].as_array()).map(|rows| rows.iter().filter(|peer| peer["state"] != "created" && me.is_none_or(|me| peer["session"] != me)).collect()).unwrap_or_default();
    let (stale, here): (Vec<&Value>, Vec<&Value>) = rows.into_iter().partition(|peer| peer["claims_stale"] == true);
    let (idle, working): (Vec<&Value>, Vec<&Value>) = here.into_iter().partition(|peer| peer["state"] == "idle");
    let you = me.filter(|me| !me.is_empty()).map(|me| json!({"session": me, "you": true}));
    out.insert("working_here".into(), json!(you.into_iter()
        .chain(working.iter().map(|peer| short(peer, &["session", "state", "intent", "claimed", "branch"])))
        .collect::<Vec<_>>()));
    if !idle.is_empty() {
        out.insert("idle_here".into(), json!({
            "note": "Between turns, not working now; the files they claimed are still theirs.",
            "sessions": idle.iter().map(|peer| short(peer, &["session", "intent", "claimed", "last_output_at"])).collect::<Vec<_>>(),
        }));
    }
    if !stale.is_empty() {
        out.insert("not_working".into(), json!({
            "note": "Asleep, or idle for half a day: the files they claimed are not held. If you change one, tell them with `message`.",
            "sessions": stale.iter().map(|peer| short(peer, &["session", "state", "last_output_at"])).collect::<Vec<_>>(),
        }));
    }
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
            Call::Op(op, payload) | Call::Read(op, payload) => (op, payload),
            Call::Who | Call::Menu | Call::Told(_) => panic!("{name} is not one op"),
        }
    }

    #[test]
    fn each_tool_asks_the_bus_for_what_it_stands_for() {
        assert_eq!(op("plan", json!({"steps": [{"text": "Read"}]})), ("chat.plan", json!({"steps": [{"text": "Read"}]})));
        let parts = json!([{"text": "The store", "brief": "Add a table.", "files": ["src/store.rs"]}, {"text": "The page", "brief": "Show it.", "files": ["src/page.rs"], "after": [1]}]);
        assert_eq!(op("plan", json!({"split": parts})), ("chat.split", json!({"parts": parts})));
        serde_json::from_value::<relay_bus::ops::chat::SplitIn>(json!({"parts": parts})).expect("chat.split takes what the tool sends");
        assert_eq!(call("plan", &json!({"split": []}), Some("calm-otter"), Some(3)), Some(Ok(Call::Told(SPLIT))));
        assert_eq!(op("plan", json!({"steps": [{"text": "Read"}], "split": []})).0, "chat.plan", "an empty split beside steps asks for nothing");
        assert!(SPLIT.split_whitespace().count() < 230, "{} words", SPLIT.split_whitespace().count());
        assert_eq!(op("ask", json!({"question": "Ship it?"})), ("ask.question", json!({"question": "Ship it?"})));
        assert_eq!(op("ask", json!({"question": "Which?", "options": ["a", "b"], "detail": null})), ("ask.question", json!({"question": "Which?", "options": ["a", "b"]})));
        assert_eq!(op("ask", json!({"question": "Which cut?", "versions": ["a.mp4", "b.mp4"]})), ("ask.pick", json!({"question": "Which cut?", "versions": [{"path": "a.mp4"}, {"path": "b.mp4"}]})));
        let (_, pick) = op("ask", json!({"question": "Which cut?", "versions": ["a.mp4", "b.mp4"]}));
        serde_json::from_value::<relay_bus::ops::ask::PickIn>(pick).expect("ask.pick takes what the tool sends");
        assert_eq!(op("ask", json!({"question": "Is the pace right?", "look_at": "out/a.mp4"})), ("ask.review", json!({"question": "Is the pace right?", "path": "out/a.mp4"})));
        assert_eq!(op("ask", json!({"question": "Is the pace right?", "detail": "The second half.", "look_at": "out/a.mp4"})),
            ("ask.review", json!({"question": "Is the pace right?", "detail": "The second half.", "path": "out/a.mp4"})));
        assert_eq!(op("guardrail", json!({"commands": ["git push --force"]})), ("guardrail.explain", json!({"commands": ["git push --force"], "project_id": 3})));
        assert_eq!(
            op("guardrail", json!({"request": {"kind": "command", "value": "git push --force", "reason": "rebased"}})),
            ("guardrail.request", json!({"kind": "command", "value": "git push --force", "reason": "rebased", "session": "calm-otter"})),
        );
        assert_eq!(op("wait", json!({"for": ["ask.answered"], "seconds": 90})), ("bus.wait", json!({"events": ["ask.answered"], "timeout_ms": 90000})));
        assert_eq!(op("message", json!({"to": "jade-urchin", "text": "wire.rs is yours"})), ("mailbox.send", json!({"to": "jade-urchin", "text": "wire.rs is yours", "project_id": 3})));
        assert_eq!(op("show", json!({"change": "src/wire.rs"})), ("chat.show", json!({"change": "src/wire.rs"})));
        assert_eq!(op("show", json!({"design": 12, "layer": "login"})), ("chat.show", json!({"design_id": 12, "layer": "login"})));
        assert_eq!(call("who", &json!({}), None, None), Some(Ok(Call::Who)));
        assert_eq!(op("data", json!({"of": "money.entries", "with": {"period_offset": -1, "query": "coffee"}})), ("money.tx.list", json!({"period_offset": -1, "query": "coffee"})));
        assert_eq!(op("data", json!({"of": "notes"})), ("notes.list", json!({"project_id": 3})));
        assert_eq!(op("data", json!({"of": "past", "with": {"query": "rows jump"}})), ("past.search", json!({"query": "rows jump"})));
        assert_eq!(op("data", json!({"of": "past", "with": {"id": 812}})), ("past.get", json!({"id": 812})));
        assert_eq!(call("data", &json!({}), Some("calm-otter"), Some(3)), Some(Ok(Call::Menu)));
        assert!(call("data", &json!({"of": "bank"}), None, None).unwrap().unwrap_err().contains("money.entries"));
        assert!(call("guardrail", &json!({}), Some("calm-otter"), Some(3)).unwrap().is_err());
        assert!(call("session.bootstrap", &json!({}), None, None).is_none());
    }

    /// V5.md's bar: the names that are always there cost under 300 tokens. Their whole
    /// descriptions and fields are counted here, in words, since they travel with the names.
    #[test]
    fn the_tools_are_few_and_short() {
        let tools = tools();
        let names: Vec<&str> = tools.iter().map(|tool| tool["name"].as_str().unwrap()).collect();
        assert_eq!(names, ["plan", "who", "ask", "guardrail", "wait", "show", "data", "message"]);
        let words = serde_json::to_string(&tools).unwrap().split(|c: char| !c.is_alphanumeric()).filter(|word| !word.is_empty()).count();
        assert!(words < 680, "{words} words in the tools' names, fields and descriptions");
    }

    /// Every reading `data` names is an op that exists and only reads, and what there is to read
    /// is told in a few hundred words, when asked.
    #[test]
    fn data_reads_ops_that_exist_and_change_nothing() {
        for (name, op, _) in DATA {
            let entry = relay_bus::Registry::global().get(op).unwrap_or_else(|| panic!("{name}: no op {op}"));
            assert_eq!(entry.meta.kind, relay_bus::OpKind::Query, "{name} reads {op}, which is no query");
        }
        let listed = menu();
        assert!(listed.lines().count() == DATA.len() + 2 && listed.split_whitespace().count() < 420, "{} words", listed.split_whitespace().count());
        // Where Your data is off, the person's money and training are not offered, and it says why.
        let mine = menu_of(|op| !(op.starts_with("money.") || op.starts_with("gym.")));
        assert!(!mine.contains("- money") && !mine.contains("- gym") && mine.contains("- notes:") && mine.contains("Your data is off here"), "{mine}");
        assert!(!mine.contains("```") && !mine.contains("chart"), "no chart of what it cannot read");
    }

    #[test]
    fn who_tells_only_what_someone_holds_or_does() {
        let peers = json!({"peers": [
            {"session": "jade-urchin", "state": "running", "intent": "the phone's link", "claimed": ["src/wire.rs"], "task_title": null, "branch": "relay/jade-urchin", "claims_stale": false},
            {"session": "spry-walrus", "state": "idle", "intent": null, "claimed": ["src/a.rs"], "branch": "", "last_output_at": "2026-12-17T10:00:00Z", "claims_stale": false},
            {"session": "new-chat", "state": "created", "intent": null, "claimed": [], "branch": "relay/new-chat", "claims_stale": false},
            {"session": "tidy-llama", "state": "restorable", "intent": "the first map", "claimed": ["Maps/A.umap"], "branch": "relay/tidy-llama", "last_output_at": "2026-12-12T10:00:00Z", "claims_stale": true},
            {"session": "calm-otter", "state": "idle", "intent": null, "claimed": ["src/b.rs"], "branch": "relay/calm-otter", "claims_stale": true},
        ]});
        let machine = json!({"turns": [{"session": "jade-urchin", "what": "Unreal editor", "state": "running", "memory_mb": 9000.0, "gpu_mb": 4000.0, "why": null}], "playing": true});
        let told = who(Some("swift-yak"), Some(&peers), Some(&json!({"leases": []})), Some(&machine));
        assert_eq!(told["working_here"], json!([
            {"session": "swift-yak", "you": true},
            {"session": "jade-urchin", "state": "running", "intent": "the phone's link", "claimed": ["src/wire.rs"], "branch": "relay/jade-urchin"},
        ]));
        assert_eq!(told["idle_here"]["sessions"], json!([{"session": "spry-walrus", "claimed": ["src/a.rs"], "last_output_at": "2026-12-17T10:00:00Z"}]));
        // Asleep or idle for long: named, with none of the files they left as if held.
        assert_eq!(told["not_working"]["sessions"], json!([
            {"session": "tidy-llama", "state": "restorable", "last_output_at": "2026-12-12T10:00:00Z"},
            {"session": "calm-otter", "state": "idle"},
        ]));
        assert!(!told.to_string().contains("Maps/A.umap") && !told.to_string().contains("src/b.rs"));
        assert!(told.get("phones_held").is_none());
        assert_eq!(told["machine"][0]["what"], "Unreal editor");
        assert!(told["playing"].as_str().unwrap().contains("playing"));
        assert_eq!(who(None, None, None, None), json!({"working_here": []}));
        // The one asking is at work, and only once, whatever `session.peers` says of it.
        let alone = who(Some("calm-otter"), Some(&peers), None, None);
        assert_eq!(alone["working_here"][0], json!({"session": "calm-otter", "you": true}));
        assert!(!alone["not_working"]["sessions"].as_array().unwrap().iter().any(|peer| peer["session"] == "calm-otter"));
    }
}
