//! A stream Claude Code 2.1.348 really wrote (Haiku, 2026-12-15; paths and ids scrubbed): two
//! calls at once, a helper, a write Claude asked about, thinking, and the answer. When a new
//! Claude Code changes the stream, record it again and this says what moved.

use relay_chat::{wire, Block, CallState, Event, ItemKind, Piece, Reader, Row, Rows, Screen, Splice, Who};

/// The stream's events in order, numbered from 1.
fn recorded() -> Vec<(i64, String, Event)> {
    let mut reader = Reader::default();
    let mut events = Vec::new();
    for line in include_str!("stream-2.1.348.jsonl").lines() {
        let piece = Reader::piece(line);
        let line: serde_json::Value = serde_json::from_str(line).expect("a line of JSON");
        let read = reader.read(&line);
        // The short way reads a piece, and every piece, as the long way does.
        assert_eq!(piece.as_ref(), read.first().filter(|event| matches!(event, Event::Delta { .. })));
        for event in read {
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
    // A window's screen keeps none of a helper's own words, which no row shows.
    let parent = Some(helper.1.clone());
    let said = [
        Event::Open { parent: parent.clone(), index: 0, block: Block::Text },
        Event::Delta { parent: parent.clone(), index: 0, piece: Piece::Text, text: "Ran it: ".into() },
        Event::Text { parent: parent.clone(), text: "Ran it: from-helper".into() },
        Event::Delta { parent: parent.clone(), index: 1, piece: Piece::Text, text: "And".into() },
    ];
    let helpers = |screen: &Screen| screen.items.iter().filter(|i| i.parent.is_some() && matches!(&i.kind, ItemKind::Text { text, .. } if !text.is_empty())).count();
    let (mut whole, mut lean) = (Screen::default(), Screen::lean());
    for (seq, at, event) in events.iter().map(|(seq, at, event)| (*seq, at.as_str(), event)).chain(said.iter().zip(1..).map(|(event, n)| (events.len() as i64 + n, "2026-12-15T23:07:00Z", event))) {
        whole.apply(seq, at, event);
        lean.apply(seq, at, event);
    }
    assert_eq!((helpers(&whole), helpers(&lean)), (2, 0));
    assert!(relay_chat::rows(&whole, "/work") == relay_chat::rows(&lean, "/work"));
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
    assert!(relay_chat::status(&shown).is_none(), "the turn is over");
}

/// Follows `events` in a window's screen, told in runs of `step(n)` events, and says whenever the
/// rows kept up differ from rows made whole, or a splice does not turn the rows before into them.
fn followed(events: &[(i64, String, Event)], mut step: impl FnMut() -> usize) {
    let (mut whole, mut lean, mut rows) = (Screen::default(), Screen::lean(), Rows::default());
    let mut shown: Vec<Row> = Vec::new();
    let mut at = 0;
    while at < events.len() {
        let run = step().clamp(1, events.len() - at);
        for (seq, when, event) in &events[at..at + run] {
            whole.apply(*seq, when, event);
            lean.take(*seq, when.clone(), event.clone());
        }
        at += run;
        let splice = rows.follow(&mut lean, "/work");
        let last = &events[at - 1];
        if let Some(Splice { at, removed, added }) = splice {
            shown.splice(at..at + removed, rows[at..at + added].iter().cloned());
        }
        assert!(shown == *rows, "the splice {splice:?} after {last:?}:\n{shown:#?}\nis not\n{:#?}", &*rows);
        let made = relay_chat::rows(&whole, "/work");
        if let Some(at) = (0..made.len().max(rows.len())).find(|at| made.get(*at) != rows.get(*at)) {
            panic!("after {last:?}, row {at}:\n{:#?}\nis not\n{:#?}", rows.get(at), made.get(at));
        }
        assert_eq!(relay_chat::status(&whole), relay_chat::status(&lean), "after {last:?}");
        assert!(rows.follow(&mut lean, "/work").is_none(), "nothing moved since");
    }
}

#[test]
fn rows_kept_up_are_the_rows_made_whole() {
    let events = recorded();
    for run in [1, 2, 3, 7, 40, 1000] {
        followed(&events, || run);
    }
}

/// A chat no agent has written: every event in an order `seed` gives, answers that come late or
/// never, calls that share an id, blocks that begin in the middle.
fn made_up(seed: u64) -> Vec<(i64, String, Event)> {
    let mut state = seed.wrapping_mul(0x9E37_79B9_7F4A_7C15);
    let mut dice = move |sides: u64| {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        state % sides
    };
    let mut events = Vec::new();
    for seq in 1..=120i64 {
        let parent = (dice(5) == 0).then(|| format!("c{}", dice(12)));
        let (id, index) = (format!("c{}", dice(12)), dice(3) as u32);
        let words = ["one ", "two\n", "three", ""][dice(4) as usize].to_string();
        let event = match dice(26) {
            0 => Event::User { text: words, from: Who::Person, about: None, pictures: vec![] },
            1 => Event::Open { parent, index, block: Block::Text },
            2 => Event::Open { parent, index, block: Block::Thinking },
            3 => Event::Open { parent, index, block: Block::Call { id, name: "Read".into() } },
            4..=7 => Event::Delta { parent, index, piece: [Piece::Text, Piece::Text, Piece::Thinking, Piece::Input][dice(4) as usize], text: words },
            8 => Event::Thinking { parent, tokens: dice(900) },
            9 | 10 => Event::Text { parent, text: words },
            11 => Event::Thought { parent, text: words, tokens: 40, ms: Some(dice(9000)) },
            12..=15 => {
                let name = ["Read", "Grep", "Edit", "Bash", "Agent", "mcp__relay__relay_design"][dice(6) as usize];
                let summary = ["/work/a/b.rs", "/work/a/c/d.rs", "/work/x.rs", "/etc/hosts"][dice(4) as usize];
                Event::Call { parent, id, name: name.into(), summary: summary.into(), input: serde_json::json!({ "file_path": summary }), plus: dice(9) as u32, minus: dice(9) as u32 }
            }
            16..=18 => Event::Output { parent, id, error: dice(4) == 0, text: "word ".repeat(dice(900) as usize) + "\nlast line", pictures: Vec::new() },
            19 => Event::Helper { id, state: "running".into(), kind: String::new(), description: words, tool: None, tokens: 3, tools: 1, ms: 5 },
            20 => {
                let source = ["agent", "proposal", "question"][dice(3) as usize];
                Event::Ask { id: format!("a{}", dice(4)), source: source.into(), tool: (source == "agent").then(|| "Write".into()), call: Some(id), title: "a thing".into(), input: serde_json::json!({ "file_path": "/work/n.txt" }), reason: None }
            }
            21 => Event::Answered { id: format!("a{}", dice(4)), allow: dice(2) == 0, reason: None },
            22 => Event::Note { kind: ["stopped", "local", "error", "model"][dice(4) as usize].into(), text: words },
            23 => Event::Limit { status: "rejected".into(), kind: "five_hour".into(), resets_at: None },
            24 => Event::Done { ok: dice(2) == 0, stop: "error".into(), error: None, ms: 4, tokens_in: 1, tokens_out: 1, turns: 1, cost: None, context: 0, window: 0 },
            _ => Event::Ended { why: ["closed", "restart", "exited"][dice(3) as usize].into(), detail: None },
        };
        events.push((seq, format!("2026-12-15T23:{:02}:{:02}Z", seq / 60, seq % 60), event));
    }
    events
}

#[test]
fn rows_are_kept_up_through_any_order_of_events() {
    for seed in 1..=400u64 {
        let events = made_up(seed);
        let (mut step, most) = (seed, 1 + seed % 5);
        followed(&events, || {
            step = step.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
            1 + ((step >> 33) % most) as usize
        });
        // Older pages put before a newer one.
        let (older, newer) = events.split_at(60);
        let (mut lean, mut rows) = (Screen::lean(), Rows::default());
        newer[..30].iter().for_each(|(seq, at, event)| lean.apply(*seq, at, event));
        rows.follow(&mut lean, "/work");
        let mut page = Screen::lean();
        older.iter().for_each(|(seq, at, event)| page.apply(*seq, at, event));
        lean.precede(page);
        for (seq, at, event) in &newer[30..] {
            rows.follow(&mut lean, "/work");
            lean.apply(*seq, at, event);
        }
        rows.follow(&mut lean, "/work");
        assert!(relay_chat::rows(&lean, "/work") == *rows, "seed {seed}: an older page");
    }
}

#[test]
fn an_event_read_off_the_wire_is_the_one_stored() {
    let events: Vec<_> = recorded().into_iter().chain((1..=60).flat_map(made_up)).collect();
    let (mut whole, mut lean) = (Screen::lean(), Screen::lean());
    for (seq, at, event) in &events {
        let json = serde_json::to_string(event).unwrap();
        assert_eq!(wire::event(&json, false).as_ref(), Some(event), "{json}");
        whole.apply(*seq, at, event);
        lean.take(*seq, at.clone(), wire::event(&json, true).unwrap());
        let payload = serde_json::json!({ "session": "calm-otter", "session_id": 1, "seq": seq, "at": at, "event": event }).to_string();
        assert_eq!(wire::heard(&payload, "calm-otter"), Some((*seq, at.clone(), event.clone())));
        assert_eq!(wire::heard(&payload, "other"), None);
    }
    assert!(whole == lean, "what a lean screen passes over is what it does not hold");
    for other in [r#"{"t":"from_a_newer_engine"}"#, r#"{"t":"delta"}"#, "[]", ""] {
        assert_eq!(wire::event(other, false), None);
    }
    // A page of them as an answer, whole or with an event of a newer engine's in it.
    let told = |extra: &str| {
        let told: Vec<String> = events.iter().take(200).map(|(seq, at, event)| serde_json::json!({ "seq": seq, "at": at, "event": event }).to_string()).chain([extra.to_string()]).filter(|e| !e.is_empty()).collect();
        format!(r#"{{"v":1,"id":"x","ok":true,"result":{{"chat":{{"title":"a"}},"events":[{}],"earlier":true,"later":false}}}}"#, told.join(","))
    };
    for extra in ["", r#"{"seq":900,"at":"x","event":{"t":"new"}}"#, r#"{"seq":900,"at":"x","event":{"t":"helper","id":7,"kind":{"a":1}}}"#] {
        let line = told(extra);
        let line = wire::Line::read(&line).unwrap();
        assert!(line.ok && &*line.id == "x");
        let page = wire::Page::lean(line.result).unwrap();
        assert!(page.earlier && page.chat.get() == r#"{"title":"a"}"#);
        assert_eq!(page.events.len(), 200, "{extra}");
        assert!(page.events.iter().zip(&events).all(|(a, b)| a.0 == b.0 && a.2 == wire::event(&serde_json::to_string(&b.2).unwrap(), true).unwrap()));
    }
    for (line, result) in [
        (r#"{"v":1,"id":"x","ok":true,"result":{"a":[1]},"mail":{"priority":2}}"#, r#"{"a":[1]}"#),
        (r#"{"v":1,"id":"x","ok":true,"result":"é","replayed":true}"#, "\"é\""),
        (r#"{"v":1,"id":"x","ok":true,"result":{"mail":{"b":1}}}"#, r#"{"mail":{"b":1}}"#),
        (r#"{"v":1,"id":"x","ok":false,"error":{"code":"a"}}"#, "null"),
    ] {
        assert_eq!(wire::Line::read(line).unwrap().result, result);
    }
    let odd = r#"{"v":1,"ev":"a\u0062","payload":{"x":[1]},"later":{"a":2}}"#;
    let line = wire::Line::read(odd).unwrap();
    assert_eq!((&*line.ev, line.payload.unwrap().get(), &*line.id), ("ab", r#"{"x":[1]}"#, ""));
}

#[test]
fn a_page_that_begins_in_the_middle_of_a_block_joins_the_page_before_it() {
    // As the engine holds a chat while it is written: every piece of a block is an event, so a
    // page can begin and end in the middle of one, of a reply, a thought or a call's input.
    let events = recorded();
    let read = |events: &[(i64, String, Event)], lean: bool| {
        let mut screen = if lean { Screen::lean() } else { Screen::default() };
        events.iter().for_each(|(seq, at, event)| screen.apply(*seq, at, event));
        screen
    };
    for lean in [false, true] {
        let whole = read(&events, lean);
        let rows = relay_chat::rows(&whole, "/work");
        let step = (events.len() / 60).max(1);
        for cut in (1..events.len()).step_by(step) {
            let (older, newer) = events.split_at(cut);
            let mut shown = read(newer, lean);
            shown.precede(read(older, lean));
            assert!(relay_chat::rows(&shown, "/work") == rows, "cut before event {} (lean: {lean})", events[cut].0);
            assert_eq!((shown.working, shown.seq, shown.doing()), (whole.working, whole.seq, whole.doing()), "cut before event {}", events[cut].0);
            // In three pages, the oldest put before last.
            for second in (cut + 1..events.len()).step_by(step * 3) {
                let (middle, newest) = (&events[cut..second], &events[second..]);
                let mut shown = read(newest, lean);
                shown.precede(read(middle, lean));
                shown.precede(read(older, lean));
                assert!(relay_chat::rows(&shown, "/work") == rows, "cut before events {} and {} (lean: {lean})", events[cut].0, events[second].0);
                assert_eq!((shown.working, shown.doing()), (whole.working, whole.doing()), "cut before events {} and {}", events[cut].0, events[second].0);
            }
        }
    }
}

#[test]
fn a_chat_read_in_pages_reads_as_one_read_whole() {
    // The engine pages a chat at any event: a call's answer, a helper's line or the reply to an
    // ask can be on a newer page than what it answers, and the turn's end too.
    let events = kept(&recorded());
    let whole = screen(&events);
    let rows = relay_chat::rows(&whole, "/work");
    for cut in 1..events.len() {
        let (older, newer) = events.split_at(cut);
        for lean in [false, true] {
            let read = |events: &[(i64, String, Event)]| {
                let mut screen = if lean { Screen::lean() } else { Screen::default() };
                events.iter().for_each(|(seq, at, event)| screen.apply(*seq, at, event));
                screen
            };
            let mut shown = read(newer);
            shown.precede(read(older));
            assert!(relay_chat::rows(&shown, "/work") == rows, "cut before event {} (lean: {lean})", events[cut].0);
            assert_eq!((shown.working, shown.agent.clone(), shown.seq), (whole.working, whole.agent.clone(), whole.seq), "cut before event {}", events[cut].0);
        }
    }
}
