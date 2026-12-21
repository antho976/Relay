//! Claude Code's lines, read as [`Event`]s.
//!
//! Two sources share one shape. A running agent writes a stream (`--output-format stream-json`
//! with partial messages): [`Reader::read`]. A past session left a log
//! (`projects/<folder>/<id>.jsonl`): [`Reader::logged`], which also reads what the person typed,
//! since nobody was there to store it as they wrote.
//!
//! What the stream promises, and `tests/stream.rs` holds it to on a recorded one: a finished block
//! (`assistant`) comes before the next block of the same agent begins, so every partial event
//! before it is that block's own.

use crate::{cut, cut_strings, Block, Event, Parent, Piece, Server, Who, MAX_INPUT, MAX_OUTPUT};
use serde::Deserialize;
use serde_json::Value;
use std::borrow::Cow;
use std::collections::HashMap;

/// A line that adds a piece to a block, typed: most lines of a stream are one.
#[derive(Deserialize)]
struct PieceLine<'a> {
    #[serde(default)]
    parent_tool_use_id: Parent,
    #[serde(borrow)]
    event: PieceEvent<'a>,
}

#[derive(Deserialize)]
struct PieceEvent<'a> {
    #[serde(rename = "type", borrow)]
    kind: Cow<'a, str>,
    #[serde(default)]
    index: u32,
    #[serde(borrow)]
    delta: Delta<'a>,
}

#[derive(Deserialize)]
struct Delta<'a> {
    #[serde(rename = "type", borrow)]
    kind: Cow<'a, str>,
    #[serde(default)]
    text: String,
    #[serde(default)]
    thinking: String,
    #[serde(default)]
    partial_json: String,
}

/// Reads one agent's lines in order. It remembers only how far each agent has thought, which
/// the stream counts as it goes and the finished block does not repeat.
#[derive(Default)]
pub struct Reader {
    thinking: HashMap<Parent, u64>,
}

impl Reader {
    /// The piece a line of a running agent's stream adds, read without making the line's JSON a
    /// tree; `None` for any other line, which [`Reader::read`] reads. It leaves the reader as it is.
    pub fn piece(line: &str) -> Option<Event> {
        if !line.starts_with(r#"{"type":"stream_event""#) {
            return None;
        }
        let PieceLine { parent_tool_use_id: parent, event } = serde_json::from_str(line).ok()?;
        let (piece, text) = match &*event.delta.kind {
            "text_delta" => (Piece::Text, event.delta.text),
            "thinking_delta" => (Piece::Thinking, event.delta.thinking),
            "input_json_delta" => (Piece::Input, event.delta.partial_json),
            _ => return None,
        };
        (event.kind == "content_block_delta" && !text.is_empty()).then_some(Event::Delta { parent, index: event.index, piece, text })
    }

    /// One line of a running agent's stream.
    pub fn read(&mut self, line: &Value) -> Vec<Event> {
        let parent: Parent = line["parent_tool_use_id"].as_str().map(str::to_string);
        match line["type"].as_str() {
            Some("system") => self.system(parent, line),
            Some("stream_event") => self.partial(parent, &line["event"]),
            Some("assistant") => self.blocks(parent, line),
            Some("user") => outputs(parent, &line["message"]["content"]),
            Some("rate_limit_event") => limit(&line["rate_limit_info"]).into_iter().collect(),
            Some("result") => vec![done(line)],
            Some("control_request") => ask(line).into_iter().collect(),
            _ => Vec::new(),
        }
    }

    /// One record of a past session's log.
    pub fn logged(&mut self, record: &Value) -> Vec<Event> {
        if record["isSidechain"] == true || record["isMeta"] == true {
            return Vec::new();
        }
        match record["type"].as_str() {
            Some("assistant") => self.blocks(None, record),
            Some("system") if record["subtype"] == "compact_boundary" => vec![compacted(&record["compactMetadata"])],
            Some("user") => {
                let content = &record["message"]["content"];
                let mut events = outputs(None, content);
                if events.is_empty() {
                    events.extend(typed(record, content));
                }
                events
            }
            _ => Vec::new(),
        }
    }

    fn system(&mut self, parent: Parent, line: &Value) -> Vec<Event> {
        let text = |key: &str| line[key].as_str().unwrap_or_default().to_string();
        let count = |key: &str| line["usage"][key].as_u64().unwrap_or(0);
        let helper = |state: &str| Event::Helper {
            id: text("tool_use_id"), state: state.to_string(), kind: text("subagent_type"), description: text("description"),
            tool: line["last_tool_name"].as_str().map(str::to_string),
            tokens: count("total_tokens"), tools: count("tool_uses"), ms: count("duration_ms"),
        };
        let event = match line["subtype"].as_str() {
            Some("init") => Event::Started {
                agent_ref: text("session_id"), model: text("model"), mode: text("permissionMode"),
                tools: line["tools"].as_array().map_or(0, |t| t.len() as u32),
                servers: line["mcp_servers"].as_array().into_iter().flatten().map(|s| Server {
                    name: s["name"].as_str().unwrap_or_default().to_string(), status: s["status"].as_str().unwrap_or_default().to_string(),
                }).collect(),
            },
            Some("thinking_tokens") => {
                let tokens = line["estimated_tokens"].as_u64().unwrap_or(0);
                self.thinking.insert(parent.clone(), tokens);
                Event::Thinking { parent, tokens }
            }
            Some("task_started") => helper("started"),
            Some("task_progress") => helper("working"),
            // `task_updated` says the same a moment earlier, without the usage.
            Some("task_notification") => helper(line["status"].as_str().unwrap_or("completed")),
            Some("compact_boundary") => compacted(&line["compact_metadata"]),
            Some("api_retry") => {
                let attempt = line["attempt"].as_u64().unwrap_or(0);
                let why = line["error"].as_str().or(line["error"]["message"].as_str()).unwrap_or("the provider did not answer");
                note("retry", &format!("Try {attempt}: {}", cut(why, 300).0))
            }
            _ => return Vec::new(),
        };
        // A helper's event with no call to hang on says nothing a screen can show.
        match &event {
            Event::Helper { id, .. } if id.is_empty() => Vec::new(),
            _ => vec![event],
        }
    }

    fn partial(&mut self, parent: Parent, event: &Value) -> Vec<Event> {
        let index = event["index"].as_u64().unwrap_or(0) as u32;
        match event["type"].as_str() {
            Some("content_block_start") => {
                let block = &event["content_block"];
                let block = match block["type"].as_str() {
                    Some("text") => Block::Text,
                    Some("thinking") => {
                        self.thinking.remove(&parent);
                        Block::Thinking
                    }
                    Some("tool_use") => Block::Call {
                        id: block["id"].as_str().unwrap_or_default().to_string(), name: block["name"].as_str().unwrap_or_default().to_string(),
                    },
                    _ => return Vec::new(),
                };
                vec![Event::Open { parent, index, block }]
            }
            Some("content_block_delta") => {
                let delta = &event["delta"];
                let (piece, text) = match delta["type"].as_str() {
                    Some("text_delta") => (Piece::Text, &delta["text"]),
                    Some("thinking_delta") => (Piece::Thinking, &delta["thinking"]),
                    Some("input_json_delta") => (Piece::Input, &delta["partial_json"]),
                    _ => return Vec::new(),
                };
                match text.as_str().filter(|t| !t.is_empty()) {
                    Some(text) => vec![Event::Delta { parent, index, piece, text: text.to_string() }],
                    None => Vec::new(),
                }
            }
            _ => Vec::new(),
        }
    }

    /// The finished blocks of an `assistant` line.
    fn blocks(&mut self, parent: Parent, line: &Value) -> Vec<Event> {
        let mut events = Vec::new();
        for block in line["message"]["content"].as_array().into_iter().flatten() {
            let parent = parent.clone();
            match block["type"].as_str() {
                Some("text") => {
                    if let Some(text) = block["text"].as_str().filter(|t| !t.trim().is_empty()) {
                        events.push(Event::Text { parent, text: text.to_string() });
                    }
                }
                Some("thinking") => events.push(Event::Thought {
                    text: block["thinking"].as_str().unwrap_or_default().to_string(),
                    tokens: self.thinking.remove(&parent).unwrap_or(0),
                    ms: line["thinking_duration_ms"].as_u64(),
                    parent,
                }),
                Some("tool_use") => {
                    let name = block["name"].as_str().unwrap_or_default();
                    let (plus, minus) = crate::lines(name, &block["input"]);
                    events.push(Event::Call {
                        parent, id: block["id"].as_str().unwrap_or_default().to_string(), name: name.to_string(),
                        summary: crate::summary(name, &block["input"]), input: cut_strings(&block["input"], MAX_INPUT), plus, minus,
                    });
                }
                _ => {}
            }
        }
        events
    }
}

fn note(kind: &str, text: &str) -> Event {
    Event::Note { kind: kind.to_string(), text: text.to_string() }
}

/// Claude Code summed the conversation up for its agent. Asked for, the note's row words it;
/// done because the context was full, it says so.
fn compacted(meta: &Value) -> Event {
    note("compacted", if meta["trigger"] == "auto" { "Its context was full: the chat so far was summarized for the agent." } else { "" })
}

/// The answers to calls in a `user` line's content.
fn outputs(parent: Parent, content: &Value) -> Vec<Event> {
    content.as_array().into_iter().flatten().filter(|b| b["type"] == "tool_result").map(|block| {
        let text = match &block["content"] {
            Value::String(s) => s.clone(),
            Value::Array(parts) => parts.iter().map(|p| match p["type"].as_str() {
                Some("text") => p["text"].as_str().unwrap_or_default(),
                Some("image") => "[picture]",
                _ => "",
            }).filter(|t| !t.is_empty()).collect::<Vec<_>>().join("\n"),
            _ => String::new(),
        };
        let (mut text, longer) = cut(&text, MAX_OUTPUT);
        if longer {
            text.push_str("\n…");
        }
        Event::Output { parent: parent.clone(), id: block["tool_use_id"].as_str().unwrap_or_default().to_string(), error: block["is_error"] == true, text, pictures: Vec::new() }
    }).collect()
}

/// A usage limit that is not simply allowed.
fn limit(info: &Value) -> Option<Event> {
    let status = info["status"].as_str()?;
    (status != "allowed").then(|| Event::Limit {
        status: status.to_string(), kind: info["rateLimitType"].as_str().unwrap_or_default().to_string(), resets_at: info["resetsAt"].as_i64(),
    })
}

fn done(line: &Value) -> Event {
    let stop = line["subtype"].as_str().unwrap_or("success").to_string();
    let ok = line["is_error"] != true && stop == "success";
    let error = (!ok).then(|| {
        line["result"].as_str().filter(|r| !r.trim().is_empty()).map(str::to_string)
            .or_else(|| line["errors"].as_array().map(|e| e.iter().filter_map(Value::as_str).collect::<Vec<_>>().join("; ")).filter(|e| !e.is_empty()))
            .map(|why| cut(&why, 2_000).0)
    }).flatten();
    let usage = &line["usage"];
    let count = |key: &str| usage[key].as_u64().unwrap_or(0);
    // The context is what the turn's last request read and wrote; the most it holds, the window
    // of the model that read the most, the chat's own: a helper's model may hold more or less.
    let last = usage["iterations"].as_array().and_then(|all| all.last()).unwrap_or(&Value::Null);
    let context = ["input_tokens", "cache_creation_input_tokens", "cache_read_input_tokens", "output_tokens"].iter().map(|key| last[key].as_u64().unwrap_or(0)).sum();
    let window = line["model_usage_since_last_result"].as_object().or(line["modelUsage"].as_object()).into_iter().flatten()
        .max_by_key(|(_, model)| ["inputTokens", "cacheReadInputTokens", "cacheCreationInputTokens"].iter().map(|key| model[*key].as_u64().unwrap_or(0)).sum::<u64>())
        .and_then(|(_, model)| model["contextWindow"].as_u64()).unwrap_or(0);
    Event::Done {
        ok, stop, error,
        ms: line["duration_ms"].as_u64().unwrap_or(0), turns: line["num_turns"].as_u64().unwrap_or(0), cost: line["total_cost_usd"].as_f64(),
        tokens_in: count("input_tokens") + count("cache_creation_input_tokens") + count("cache_read_input_tokens"), tokens_out: count("output_tokens"),
        context, window,
    }
}

/// Claude asking before a call (`--permission-prompt-tool stdio`). Its other requests are the
/// program's own business with whoever runs it.
fn ask(line: &Value) -> Option<Event> {
    let request = &line["request"];
    if request["subtype"] != "can_use_tool" {
        return None;
    }
    let tool = request["tool_name"].as_str().unwrap_or_default();
    let title = request["description"].as_str().filter(|d| !d.trim().is_empty()).map(str::to_string)
        .unwrap_or_else(|| crate::summary(tool, &request["input"]));
    Some(Event::Ask {
        id: line["request_id"].as_str()?.to_string(), source: "agent".into(), tool: Some(tool.to_string()),
        call: request["tool_use_id"].as_str().map(str::to_string), title,
        input: cut_strings(&request["input"], MAX_INPUT), reason: request["decision_reason"].as_str().map(str::to_string),
    })
}

/// What a log's `user` record says the person wrote, or a note for what was written in their
/// place; nothing for context Claude Code added for the model.
fn typed(record: &Value, content: &Value) -> Option<Event> {
    let text = match content {
        Value::String(s) => s.clone(),
        Value::Array(parts) => parts.iter().filter(|p| p["type"] == "text").filter_map(|p| p["text"].as_str()).collect::<Vec<_>>().join("\n"),
        _ => return None,
    };
    let text = unpasted(&text);
    let text = text.trim();
    if record["isCompactSummary"] == true || text.starts_with("This session is being continued from a previous conversation") {
        return Some(note("compacted", ""));
    }
    if text.starts_with("[Request interrupted") {
        return Some(note("interrupt", ""));
    }
    match record["origin"]["kind"].as_str() {
        Some("human") | None => {}
        Some("task-notification") => return Some(note("task", between(text, "<summary>", "</summary>").unwrap_or("A background task finished").trim())),
        Some(_) => return None,
    }
    if let Some(name) = between(text, "<command-name>", "</command-name>") {
        let args = between(text, "<command-args>", "</command-args>").unwrap_or_default().trim();
        let name = name.trim().trim_start_matches('/');
        return Some(Event::User { text: if args.is_empty() { format!("/{name}") } else { format!("/{name} {args}") }, from: Who::Person, about: None, pictures: Vec::new() });
    }
    if text.starts_with("<task-notification>") {
        return Some(note("task", between(text, "<summary>", "</summary>").unwrap_or("A background task finished").trim()));
    }
    // `<local-command-stdout>…</local-command-stdout>`, `<system-reminder>…` and the like:
    // context, not words. Claude Code closes what it opens; a person's "<div> renders twice"
    // opens a tag and closes none, and is the person's words.
    if text.starts_with('<') && text.split_once('>').is_some_and(|(tag, _)| tag.len() > 1 && tag[1..].chars().all(|c| c.is_ascii_lowercase() || c == '-') && text.contains(&format!("</{}>", &tag[1..]))) {
        return None;
    }
    (!text.is_empty()).then(|| Event::User { text: text.to_string(), from: Who::Person, about: None, pictures: Vec::new() })
}

fn between<'a>(text: &'a str, open: &str, close: &str) -> Option<&'a str> {
    let start = text.find(open)? + open.len();
    let end = text[start..].find(close)? + start;
    Some(&text[start..end])
}

/// `text` without the tags Claude Code logs a paste in (`<pasted_content id="d72e">`): the person
/// sees only what they pasted.
fn unpasted(text: &str) -> String {
    let mut out = String::with_capacity(text.len());
    let mut rest = text;
    while let Some(at) = rest.find("<pasted_content").into_iter().chain(rest.find("</pasted_content")).min() {
        out.push_str(&rest[..at]);
        match rest[at..].find('>') {
            Some(end) => rest = &rest[at + end + 1..],
            None => {
                rest = &rest[at..];
                break;
            }
        }
    }
    out.push_str(rest);
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    #[test]
    fn a_log_gives_the_persons_words_and_leaves_out_what_was_added_for_the_model() {
        let mut reader = Reader::default();
        let mut said = |record: Value| reader.logged(&record);
        let user = |content: Value, more: Value| {
            let mut record = json!({"type": "user", "message": {"role": "user", "content": content}});
            record.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
            record
        };
        assert_eq!(said(user(json!("fix the build"), json!({"origin": {"kind": "human"}}))), [Event::User { text: "fix the build".into(), from: Who::Person, about: None, pictures: Vec::new() }]);
        assert_eq!(said(user(json!([{"type": "text", "text": "<pasted_content id=\"a1\">cargo: error</pasted_content id=\"a1\"> why?"}]), json!({}))),
            [Event::User { text: "cargo: error why?".into(), from: Who::Person, about: None, pictures: Vec::new() }]);
        assert_eq!(said(user(json!("<command-name>/model</command-name><command-args>opus</command-args>"), json!({}))), [Event::User { text: "/model opus".into(), from: Who::Person, about: None, pictures: Vec::new() }]);
        assert_eq!(said(user(json!("<local-command-stdout>Set model</local-command-stdout>"), json!({}))), []);
        assert_eq!(said(user(json!("Base directory for this skill: /x"), json!({"isMeta": true}))), []);
        assert_eq!(said(user(json!("[Subagent hand-back] …"), json!({"origin": {"kind": "peer"}}))), []);
        assert_eq!(said(user(json!("[Request interrupted by user]"), json!({}))), [note("interrupt", "")]);
        assert_eq!(said(user(json!("<task-notification><summary>Background command \"tests\" completed</summary></task-notification>"), json!({"origin": {"kind": "task-notification"}}))),
            [note("task", "Background command \"tests\" completed")]);
        assert_eq!(said(user(json!("This session is being continued from a previous conversation that ran out of context."), json!({}))), [note("compacted", "")]);
        assert_eq!(said(json!({"type": "assistant", "isSidechain": true, "message": {"content": [{"type": "text", "text": "a helper's"}]}})), []);
        assert_eq!(said(json!({"type": "assistant", "message": {"content": [{"type": "text", "text": "Done."}, {"type": "tool_use", "id": "t1", "name": "Bash", "input": {"command": "ls"}}]}})),
            [Event::Text { parent: None, text: "Done.".into() }, Event::Call { parent: None, id: "t1".into(), name: "Bash".into(), summary: "ls".into(), input: json!({"command": "ls"}), plus: 0, minus: 0 }]);
        assert_eq!(said(user(json!([{"type": "tool_result", "tool_use_id": "t1", "content": [{"type": "text", "text": "a"}, {"type": "image"}], "is_error": true}]), json!({}))),
            [Event::Output { parent: None, id: "t1".into(), error: true, text: "a\n[picture]".into(), pictures: Vec::new() }]);
    }

    #[test]
    fn a_compaction_says_when_the_context_was_full_and_a_command_cut_short_is_marked() {
        let mut reader = Reader::default();
        let compact = |trigger: &str| json!({"type": "system", "subtype": "compact_boundary", "compact_metadata": {"trigger": trigger, "pre_tokens": 160_000}});
        assert_eq!(reader.read(&compact("auto")), [note("compacted", "Its context was full: the chat so far was summarized for the agent.")]);
        assert_eq!(reader.read(&compact("manual")), [note("compacted", "")]);
        assert_eq!(reader.logged(&json!({"type": "system", "subtype": "compact_boundary", "compactMetadata": {"trigger": "auto"}})), reader.read(&compact("auto")));
        let ask = |command: String| json!({"type": "control_request", "request_id": "r1", "request": {"subtype": "can_use_tool", "tool_name": "Bash", "tool_use_id": "t1", "input": {"command": command}}});
        let [Event::Ask { input, .. }] = &reader.read(&ask(format!("echo {}\nrm -rf target", "x".repeat(5000))))[..] else { panic!() };
        assert!(crate::cut_off(input) && input["command"].as_str().unwrap().chars().count() == MAX_INPUT + 1);
        let [Event::Ask { input, .. }] = &reader.read(&ask("cargo clean\ncargo build".into()))[..] else { panic!() };
        assert!(!crate::cut_off(input) && input["command"] == "cargo clean\ncargo build");
    }

    #[test]
    fn a_turn_that_ended_badly_says_why_and_a_limit_is_told_only_when_it_bites() {
        let mut reader = Reader::default();
        let stopped = reader.read(&json!({"type": "result", "subtype": "error_during_execution", "is_error": true, "errors": ["Request was aborted."], "duration_ms": 900, "num_turns": 2}));
        assert_eq!(stopped, [Event::Done { ok: false, stop: "error_during_execution".into(), error: Some("Request was aborted.".into()), ms: 900, turns: 2, cost: None, tokens_in: 0, tokens_out: 0, context: 0, window: 0 }]);
        assert_eq!(reader.read(&json!({"type": "rate_limit_event", "rate_limit_info": {"status": "allowed", "rateLimitType": "five_hour"}})), []);
        assert_eq!(reader.read(&json!({"type": "rate_limit_event", "rate_limit_info": {"status": "rejected", "rateLimitType": "seven_day", "resetsAt": 1797390000}})),
            [Event::Limit { status: "rejected".into(), kind: "seven_day".into(), resets_at: Some(1797390000) }]);
        // How full the context is: the turn's last request, and the window of the model that read
        // the most (the chat's, not its helper's larger one).
        let full = reader.read(&json!({"type": "result", "subtype": "success", "usage": {"input_tokens": 8, "iterations": [
            {"input_tokens": 2, "cache_read_input_tokens": 100, "cache_creation_input_tokens": 0, "output_tokens": 5},
            {"input_tokens": 2, "cache_read_input_tokens": 109_000, "cache_creation_input_tokens": 150, "output_tokens": 48}]},
            "model_usage_since_last_result": {"claude-haiku-5-5": {"contextWindow": 1_000_000, "inputTokens": 40, "cacheReadInputTokens": 9_000},
                "claude-opus-5-5": {"contextWindow": 400_000, "inputTokens": 12, "cacheReadInputTokens": 209_000, "cacheCreationInputTokens": 300}}}));
        assert!(matches!(full[..], [Event::Done { context: 109_200, window: 400_000, .. }]));
        // Claude's other requests to its host are not asks.
        assert_eq!(reader.read(&json!({"type": "control_request", "request_id": "r", "request": {"subtype": "hook_callback"}})), []);
    }
}
