//! A stream Claude Code 2.1.348 really wrote (Haiku, 2026-12-15; paths and ids scrubbed): two
//! calls at once, a helper, a write Claude asked about, thinking, and the answer. When a new
//! Claude Code changes the stream, record it again and this says what moved.

use relay_chat::{CallState, Event, ItemKind, Reader, Screen};

/// The stream's events in order, numbered from 1.
fn recorded() -> Vec<(i64, String, Event)> {
    let mut reader = Reader::default();
    let mut events = Vec::new();
    for line in include_str!("stream-2.1.348.jsonl").lines() {
        let line: serde_json::Value = serde_json::from_str(line).expect("a line of JSON");
        for event in reader.read(&line) {
            // What the engine stores survives a round trip.
            let stored = serde_json::to_string(&event).unwrap();
            assert_eq!(serde_json::from_str::<Event>(&stored).unwrap(), event, "{stored}");
            let seq = events.len() as i64 + 1;
            events.push((seq, format!("2026-12-15T23:06:{:02}Z", seq % 60), event));
        }
    }
    events
}

/// What the engine keeps of `events`: a finished block drops its parent's partial events
/// before it.
fn kept(events: &[(i64, String, Event)]) -> Vec<(i64, String, Event)> {
    let mut kept: Vec<(i64, String, Event)> = Vec::new();
    let mut from: std::collections::HashMap<Option<String>, i64> = Default::default();
    for (seq, at, event) in events {
        let parent = event.parent().map(str::to_string);
        if event.partial() {
            from.entry(parent).or_insert(*seq);
        } else if event.finishes() {
            if let Some(first) = from.remove(&parent) {
                kept.retain(|(seq, _, e)| !(e.partial() && *seq >= first && e.parent().map(str::to_string) == parent));
            }
        } else if event.ends_turn() {
            from.clear();
        }
        kept.push((*seq, at.clone(), event.clone()));
    }
    kept
}

fn screen(events: &[(i64, String, Event)]) -> Screen {
    Screen::of(events.iter().map(|(seq, at, event)| (*seq, at.as_str(), event)))
}

#[test]
fn the_recorded_job_reads_as_it_happened() {
    let events = recorded();
    let shown = screen(&events);
    assert!(!shown.working && shown.doing().is_none());
    assert_eq!(shown.agent.as_ref().map(|(model, agent)| (model.starts_with("claude-haiku"), agent.as_str())), Some((true, "00000000-0000-4000-8000-000000000001")));
    let calls: Vec<(&str, &str, CallState, bool)> = shown.items.iter().filter_map(|i| match &i.kind {
        ItemKind::Call { name, summary, state, .. } => Some((name.as_str(), summary.as_str(), *state, i.parent.is_some())),
        _ => None,
    }).collect();
    assert_eq!(calls, [
        ("Bash", "echo one", CallState::Done, false),
        ("Bash", "ls -la", CallState::Done, false),
        ("Agent", "Run echo from-helper", CallState::Done, false),
        ("Bash", "echo from-helper", CallState::Done, true),
        ("Write", "/work/note.txt", CallState::Done, false),
    ]);
    // The helper hangs on its call, and its own call sits under it.
    let helper = shown.items.iter().find_map(|i| match &i.kind {
        ItemKind::Call { name, helper: Some(helper), id, .. } if name == "Agent" => Some((helper, id)),
        _ => None,
    }).expect("the Agent call has its helper");
    assert_eq!((helper.0.state.as_str(), helper.0.kind.as_str(), helper.0.tools, helper.0.tool.as_deref()), ("completed", "general-purpose", 1, Some("Bash")));
    assert!(shown.items.iter().any(|i| i.parent.as_deref() == Some(helper.1.as_str())));
    // Thinking is counted though its words are kept back; nothing partial is left.
    assert!(shown.items.iter().any(|i| matches!(&i.kind, ItemKind::Thought { tokens: 338, partial: false, .. })));
    assert!(!shown.items.iter().any(|i| matches!(&i.kind, ItemKind::Text { partial: true, .. } | ItemKind::Thought { partial: true, .. } | ItemKind::Call { state: CallState::Writing, .. })));
    // Claude asked before the write; nobody has answered in the stream itself.
    let ask = shown.asks().next().expect("the ask");
    assert!(matches!(&ask.kind, ItemKind::Ask { tool: Some(tool), title, source, .. } if tool == "Write" && title == "note.txt" && source == "agent"));
    assert!(matches!(shown.items.last().map(|i| &i.kind), Some(ItemKind::Done { ok: true, .. })));
    assert!(shown.items.iter().rev().any(|i| matches!(&i.kind, ItemKind::Text { text, partial: false } if text.contains("note.txt"))));
}

#[test]
fn what_is_happening_is_said_at_every_point() {
    let events = recorded();
    let mut shown = Screen::default();
    let mut said = Vec::new();
    for (seq, at, event) in &events {
        shown.apply(*seq, at, event);
        if let Some(doing) = shown.doing() {
            let line = if doing.asking { format!("{} {} (asking)", doing.what, doing.on) } else { format!("{} {}", doing.what, doing.on) };
            if said.last() != Some(&line) {
                said.push(line);
            }
        }
    }
    // A call's name shows before its input does, then what it acts on.
    let at = |line: &str| said.iter().position(|s| s == line).unwrap_or_else(|| panic!("{line:?} is never said: {said:#?}"));
    assert!(at("thinking ") < at("Bash "));
    assert!(at("Bash ") < at("Bash echo one"));
    assert!(at("Agent Run echo from-helper") < at("Write /work/note.txt"));
    assert!(at("Write /work/note.txt") < at("Write /work/note.txt (asking)"));
    assert!(at("Write /work/note.txt (asking)") < at("writing "));
}

/// The engine may die after any event. What it kept, with the restart's own line, shows what
/// the screen showed.
#[test]
fn nothing_shown_is_lost_wherever_the_engine_stops() {
    let events = recorded();
    assert!(kept(&events).len() < events.len() / 2, "finished blocks take their partial events' place");
    for stop in 0..=events.len() {
        let mut seen = events[..stop].to_vec();
        let ended = (stop as i64 + 1, "2026-12-15T23:07:00Z".to_string(), Event::Ended { why: "restart".into(), detail: None });
        let mut live = screen(&seen);
        live.apply(ended.0, &ended.1, &ended.2);
        let mut stored = kept(&seen);
        stored.push(ended.clone());
        seen.push(ended);
        assert_eq!(screen(&stored), live, "stopped after event {stop}");
        // And a window that opens later reads the same from a page of them.
        assert_eq!(screen(&stored).items, screen(&seen).items);
    }
}

/// The rows a window draws of the job: its work in stretches, each step in words.
#[test]
fn the_job_is_drawn_as_stretches_of_work_between_what_was_said() {
    let events = recorded();
    let shown = Screen::of(events.iter().map(|(seq, at, event)| (*seq, at.as_str(), event)));
    let drawn: Vec<String> = relay_chat::rows(&shown, "/work").iter().map(|row| match row {
        relay_chat::Row::Work(work) => format!("work: {} [{}]", work.label(), work.steps.iter().map(|s| format!("{} {} {}", s.who, s.label, s.figure).trim().to_string()).collect::<Vec<_>>().join(" | ")),
        relay_chat::Row::Text { .. } => "text".into(),
        relay_chat::Row::Ask { title, detail, answer, .. } => format!("ask: {title} {detail} {:?}", answer.as_ref().map(|a| a.0)),
        relay_chat::Row::User { .. } => "user".into(),
        relay_chat::Row::Notice { text, .. } => format!("notice: {text}"),
        relay_chat::Row::Took { text, .. } => format!("took: {text}"),
    }).collect();
    assert_eq!(drawn, [
        "work: Edited 1 file, ran 2 commands, started 1 helper [Thought for 1 s | Ran echo one | Ran ls -la | general-purpose Run echo from-helper 1 call | Wrote note.txt +1]",
        // The recording is the agent's side alone: the answer is the engine's to write.
        "ask: Write a file note.txt None",
        "text",
    ], "{drawn:#?}");
    assert!(relay_chat::status(&shown, "/work").is_none(), "the turn is over");
}
