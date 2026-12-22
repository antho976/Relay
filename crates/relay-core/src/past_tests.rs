use super::*;
use serde_json::{json, Value};

fn session(id: Id, project: Id) -> Session {
    serde_json::from_value(json!({
        "id": id, "name": format!("calm-otter-{id}"), "project_id": project, "provider": "claude", "role": "builder", "branch": "relay/calm-otter", "worktree": "/x",
        "bus_writes": false, "allow_ui": false, "use_api_key": false, "state": "idle", "created_at": "", "updated_at": "",
    })).unwrap()
}

fn turn(at: &str, asked: &str, said: &str) -> Turn {
    Turn { at: at.into(), asked: asked.into(), said: said.into(), ..Turn::default() }
}

fn found(store: &Store, question: &str, project: Option<Id>, personal: bool) -> Vec<String> {
    let found = store.find(Among::Turns, question, project, personal, 5).unwrap();
    store.hits(&found, question).unwrap().into_iter().map(|hit| hit.asked).collect()
}

#[test]
fn a_turn_is_found_by_other_forms_of_its_words_and_by_the_parts_of_a_name() {
    let store = Store::open_in_memory().unwrap();
    let mut enemy = turn("2026-12-02T10:00:00.000000000Z", "The robot walks through walls", "GTEnemyController now sweeps its capsule, so walls stop it.");
    enemy.files = vec!["Source/GameTest/GTEnemyController.cpp".into()];
    store.keep(&session(1, 1), "Robots", &[
        turn("2026-12-01T10:00:00.000000000Z", "Rows jump when a chat ends", "Each row is keyed by its number, so none moves."),
        enemy,
    ], Taken::default()).unwrap();
    assert_eq!(found(&store, "why do the rows of the list keep jumping?", Some(1), false), ["Rows jump when a chat ends"]);
    assert_eq!(found(&store, "enemy controller collision", Some(1), false), ["The robot walks through walls"]);
    assert_eq!(found(&store, "GTEnemyController.cpp", Some(1), false), ["The robot walks through walls"]);
    assert_eq!(found(&store, "\"AND (NEAR* the:", Some(1), false), Vec::<String>::new(), "a question is never read as FTS5's own language");
    assert_eq!(terms_of("Why does the GTEnemy flag 4096 fail in ui_layout?"), ["gtenemy", "gt", "enemy", "flag", "fail", "ui", "layout"]);
}

#[test]
fn a_search_stays_in_its_project_and_leaves_out_what_read_the_persons_data() {
    let store = Store::open_in_memory().unwrap();
    let mine = Turn { personal: true, ..turn("2026-12-01T10:00:00.000000000Z", "Coffee spending this month", "You spent 42 dollars on coffee.") };
    store.keep(&session(1, 1), "", &[mine], Taken::default()).unwrap();
    store.keep(&session(2, 2), "", &[turn("2026-12-01T10:00:00.000000000Z", "Draw a coffee cup", "The cup is on the design.")], Taken::default()).unwrap();
    assert_eq!(found(&store, "coffee", Some(1), false), Vec::<String>::new());
    assert_eq!(found(&store, "coffee", Some(1), true), ["Coffee spending this month"]);
    assert_eq!(found(&store, "coffee", Some(2), false), ["Draw a coffee cup"]);
    assert_eq!(found(&store, "coffee", None, true).len(), 2);
}

/// A log read again (its session opened as a chat since) gives the same turns: each is kept once.
#[test]
fn a_turn_read_twice_is_kept_once_and_old_ones_go_past_the_most() {
    let store = Store::open_in_memory().unwrap();
    let one = turn("2026-12-01T10:00:00.000000000Z", "Fix the cache", "Its key names the model now.");
    for title in ["Cache", "The cache"] {
        store.keep(&session(1, 1), title, std::slice::from_ref(&one), Taken { seq: 9, ..Taken::default() }).unwrap();
    }
    assert_eq!((store.held(Some(1)).unwrap(), store.taken(1).unwrap().seq), (1, 9));
    let hits = store.hits(&store.find(Among::Turns, "cache", Some(1), false, 5).unwrap(), "cache").unwrap();
    assert_eq!(hits.iter().map(|hit| hit.title.as_str()).collect::<Vec<_>>(), ["The cache"]);
    // A project that is gone keeps its turns for a while, then loses them.
    store.trim(&HashSet::new(), "2026-11-01").unwrap();
    assert_eq!(store.held(None).unwrap(), 1);
    store.trim(&HashSet::new(), "2026-12-20").unwrap();
    assert_eq!((store.held(None).unwrap(), store.find(Among::Turns, "cache", None, true, 5).unwrap().len()), (0, 0));
}

#[test]
fn an_answer_is_a_few_lines_a_turn() {
    let hit = Hit {
        id: 812, project_id: 1, at: "2026-12-14T10:00:00.000000000Z".into(), session: "calm-otter".into(), title: "Fix the sidebar".into(), branch: "relay/calm-otter".into(),
        asked: "Rows jump".into(), said: "Keyed by number.".into(), files: (0..6).map(|n| format!("f{n}.rs")).collect(), commits: vec!["3f2a1b0 Key rows".into()],
    };
    let told = words("past.search", &serde_json::to_value(relay_bus::ops::past::SearchOut { answers: Vec::new(), hits: vec![hit], kept: 9 }).unwrap()).unwrap();
    assert!(told.ends_with("\n\n#812 14 Dec, \"Fix the sidebar\" (relay/calm-otter)\nAsked: Rows jump\nCame to: Keyed by number.\nFiles: f0.rs, f1.rs, f2.rs and 3 more\nCommits: 3f2a1b0 Key rows"), "{told}");
    let none = words("past.search", &json!({"answers": [], "hits": [], "kept": 9})).unwrap();
    assert!(none.starts_with("Nothing found in the 9 turns"), "{none}");
}

/// The whole way: a chat's turns come in as each ends, the one under way waits for its end, and
/// what the chat came to is still found once it is closed and forgotten.
#[test]
fn a_closed_chats_work_is_still_found() {
    use relay_chat::{Event, Who};
    let engine = Engine::new(crate::Instance::Test, crate::Store::open_memory().unwrap());
    engine.store.lock().execute_batch(
        "INSERT INTO workspaces(id, name, path, created_at, updated_at) VALUES (1, 'w', '/w', '', '');
         INSERT INTO projects(id, workspace_id, name, path, created_at, updated_at) VALUES (1, 1, 'p', '/w/p', '', '');
         INSERT INTO sessions(id, name, project_id, provider, role, branch, worktree, token, state, created_at, updated_at)
         VALUES (7, 'calm-otter', 1, 'claude', 'builder', 'relay/calm-otter', '/w/p', 't', 'idle', '', '');",
    ).unwrap();
    let say = |event: Event| { crate::chat::with_db(&engine, |db| db.append(7, &event, &crate::time::now())).unwrap(); };
    crate::chat::with_db(&engine, |db| db.ensure(7, "now")).unwrap();
    let person = |text: &str| Event::User { text: text.into(), from: Who::Person, about: None, pictures: Vec::new() };
    let text = |text: &str| Event::Text { parent: None, text: text.into() };
    let done = || Event::Done { ok: true, stop: "success".into(), error: None, ms: 1, turns: 1, cost: None, tokens_in: 0, tokens_out: 0, context: 0, window: 0 };
    say(person("The minimap flickers when the camera turns"));
    say(text("It was drawn twice a frame: once by the widget and once by the capture. The capture is off now."));
    say(done());
    say(person("Now the compass"));
    take_in(&engine, 7, false);
    let kept = |engine: &Engine| with_db(engine, |db| db.held(None)).unwrap();
    assert_eq!(kept(&engine), 1, "the turn under way waits for its end");
    say(text("The compass reads the camera's yaw, not the pawn's, which is what made it lag behind."));
    crate::chat::forget(&engine, 7);
    assert!(crate::chat::with_db(&engine, |db| db.kept(7)).unwrap().is_none(), "the chat itself is gone");
    assert_eq!(kept(&engine), 2);
    let found: Vec<Value> = with_db(&engine, |db| db.hits(&db.find(Among::Turns, "flickering minimap", Some(1), false, 5)?, "flickering minimap")).unwrap().iter().take(1).map(|hit| json!([hit.title, hit.asked])).collect();
    assert_eq!(found, [json!(["The minimap flickers when the camera turns", "The minimap flickers when the camera turns"])]);
}

fn asked(id: Id, kind: &str, more: Value) -> Ask {
    let mut ask = json!({"id": id, "project_id": 1, "session": "jade-urchin", "kind": kind, "title": "Which compass for the minimap?", "detail": null, "state": "answered",
        "answer": {"yes": null, "choice": null, "chosen": null, "note": null}, "created_at": "", "answered_at": "2026-12-14T10:00:00.000000000Z"});
    for (key, value) in more.as_object().unwrap() {
        match value.as_object() {
            Some(fields) => fields.iter().for_each(|(field, value)| ask[key][field] = value.clone()),
            None => ask[key] = value.clone(),
        }
    }
    serde_json::from_value(ask).unwrap()
}

/// A choice keeps what was passed over and the person's words; what says nothing past its moment
/// is not kept.
#[test]
fn an_answer_is_kept_for_what_it_says_of_the_persons_taste() {
    let said = |ask: Ask| taste(&ask).map(|answer| answer.said);
    let options = json!(["Round", "A strip", "None"]);
    assert_eq!(said(asked(1, "question", json!({"options": options, "answer": {"choice": 2, "chosen": "A strip", "note": "round hides the enemies"}}))).as_deref(),
        Some("Chose \"A strip\" over \"Round\", \"None\". \"round hides the enemies\""));
    assert_eq!(said(asked(1, "question", json!({"answer": {"yes": true}}))), None, "a plain yes is of its moment");
    assert_eq!(said(asked(1, "question", json!({"answer": {"yes": false, "note": "never on Fridays"}}))).as_deref(), Some("No. \"never on Fridays\""));
    let clip = |label: Value, source: &str| json!({"path": "/a/clip-1.mp4", "source": source, "label": label, "media": "video", "width": 1, "height": 1, "seconds": 1.0, "fps": 30.0, "poster": null});
    let takes = json!([clip(json!("calm"), "/x/a.mp4"), clip(Value::Null, "/x/take-7.mp4")]);
    assert_eq!(said(asked(1, "pick", json!({"clips": takes, "answer": {"choice": 1, "chosen": "calm"}}))).as_deref(), Some("Chose \"calm\" over \"take-7.mp4\"."));
    assert_eq!(said(asked(1, "pick", json!({"clips": takes, "answer": {"yes": false, "note": "both stiff"}}))).as_deref(), Some("None of \"calm\", \"take-7.mp4\". \"both stiff\""));
    let note = json!([{"text": "his hands float", "at_ms": 1200.0, "frame": 36, "spot": null}]);
    assert_eq!(said(asked(1, "review", json!({"answer": {"notes": note}}))).as_deref(), Some("Not yet. \"his hands float\""));
    assert_eq!(said(asked(1, "review", json!({"answer": {"yes": true}}))).as_deref(), Some("It looked good."));
    assert_eq!(taste(&asked(1, "review", json!({"state": "withdrawn", "answer": null}))), None);
}

/// A chat is handed an answer that bears on its words, once; one the person dropped, never.
#[test]
fn an_answer_reaches_the_chats_it_fits_once_and_a_dropped_one_none() {
    let engine = Engine::new(crate::Instance::Test, crate::Store::open_memory().unwrap());
    let answer = |id: Id, title: &str, choice: u32| answered(&engine, &asked(id, "question", json!({"title": title, "options": ["Round", "A strip"], "answer": {"choice": choice}})));
    answer(1, "Which compass for the minimap?", 2);
    for (n, title) in ["What colour is the menu?", "How loud should the rain be?", "Where does the lantern hang?", "Which font for subtitles?"].into_iter().enumerate() {
        answer(n as Id + 2, title, 1);
    }
    // Asked again of the store at a start: kept once.
    answer(1, "Which compass for the minimap?", 2);
    let told = |id: Id, text: &str| lead(&engine, &session(id, 1), text);
    let handed = told(7, "The compass covers half the minimap on small screens, make it smaller").unwrap();
    assert_eq!(handed, "from this project's past, in case it bears on this; it was true then, so check.\n- The person, 14 Dec, asked \"Which compass for the minimap?\": Chose \"A strip\" over \"Round\".");
    assert_eq!(told(7, "Now the compass of the minimap again"), None, "told once a chat");
    assert_eq!(told(8, "Fix the build on Windows, the linker cannot find zlib"), None);
    assert!(lead(&engine, &session(9, 2), "The minimap's compass").is_none(), "another project's");
    let id = with_db(&engine, |db| db.answers(1)).unwrap().iter().find(|answer| answer.asked.contains("compass")).unwrap().id;
    assert_eq!(with_db(&engine, |db| db.drop_answer(id)).unwrap(), Some(1));
    answer(1, "Which compass for the minimap?", 2);
    assert_eq!((told(10, "The minimap's compass is too big"), with_db(&engine, |db| db.answers(1)).unwrap().len()), (None, 4));
}

/// A new chat's first words bring the past turn that did the same; its later ones do not, and words
/// about something else bring nothing.
#[test]
fn a_new_chats_first_words_bring_the_turn_that_did_the_same() {
    let engine = Engine::new(crate::Instance::Test, crate::Store::open_memory().unwrap());
    let mut turns = vec![turn("2026-12-01T10:00:00.000000000Z", "Rows of the side list jump when a chat ends", "Each row is keyed by its number, so none moves.")];
    turns.extend(["mesh hull export", "rain loudness mix", "menu colour contrast", "lantern socket offset", "subtitle font size", "photo mode filter"].iter().enumerate()
        .map(|(n, about)| turn(&format!("2026-12-02T10:00:0{n}.000000000Z"), about, &format!("The {about} is done and measured."))));
    with_db(&engine, |db| db.keep(&session(1, 1), "", &turns, Taken::default())).unwrap();
    let handed = lead(&engine, &session(2, 1), "The rows in the side list still jump after a chat ends").unwrap();
    assert!(handed.ends_with("check. `data` {of: \"past\", with: {id: N}} has a turn whole.\n- Past turn #1, 1 Dec, \"Rows of the side list jump when a chat ends\": Each row is keyed by its number, so none moves."), "{handed}");
    assert_eq!(lead(&engine, &session(3, 1), "Add swimming with a breath meter"), None);
    let said = relay_chat::Event::User { text: "hi".into(), from: relay_chat::Who::Person, about: None, pictures: Vec::new() };
    crate::chat::with_db(&engine, |db| db.ensure(4, "now").and_then(|()| db.append(4, &said, "now"))).unwrap();
    assert_eq!(lead(&engine, &session(4, 1), "The rows in the side list still jump after a chat ends"), None);
}
