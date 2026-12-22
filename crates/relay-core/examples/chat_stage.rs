//! A throwaway engine with chats in it, for looking at a window and timing it (docs/V5.md,
//! step 2). Nothing of the person's own Relay is touched and no Claude usage is spent: the agent
//! is `chat_stage_agent.py`, which writes what Claude Code writes at the pace of a real job.
//!
//! ```fish
//! cargo build -p relay-cli -p relay-core --example chat_stage
//! target/debug/examples/chat_stage              # prints the runtime folder, then serves
//! env XDG_RUNTIME_DIR=<that folder> RELAY_INSTANCE=test <the window>
//! ```
//!
//! It makes two projects and four chats: a long one (`--turns N`, 1,000 by default: 2,000
//! messages), a finished job with a failed step, one that never started, and one in the second
//! project. `--claude` runs the installed Claude Code in place of the stand-in. `--live` writes
//! to the third a second after it is ready, so a job is under way without a hand on the window. `--changes N` gives that chat's folder a file
//! changed in N places and 300 small ones, to time the Changes tab; `--files M` adds a commit made in the chat with
//! more, M in all, as a game's branch: one in five a texture or a font. `--prs` adds a chat and gives each a pull request in
//! another state (open, conflicts, merged, closed, its branch deleted), GitHub stood in for; the merged one's folder keeps two files
//! of its own and a `.env`, so its mark says what is left. `--repo PATH` makes the first project a copy of that repository, with no remote, to
//! time what grows with a folder's size (Files, Changes, a new chat's checkout). `--phone` mirrors the phones adb lists, for the
//! window's Phone tab (a test engine otherwise starts no mirror). It serves until it is ended; its folders go when it starts next.
use relay_bus::envelope::Request;
use relay_bus::Actor;
use relay_chat::Event;
use relay_core::engine::{Door, Engine};
use relay_core::Instance;
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::Arc;

const FOLDER: &str = "relay-chat-stage-";
const AGENT: &str = include_str!("chat_stage_agent.py");

/// llama-server as far as Relay can tell: after two seconds it answers `/health`.
const MODEL_SERVER: &str = r#"#!/usr/bin/env python3
import sys, time, http.server
port = int(sys.argv[sys.argv.index("--port") + 1])
time.sleep(2)
class Health(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def do_GET(self):
        self.send_response(200); self.send_header("Content-Length", "2"); self.end_headers(); self.wfile.write(b"{}")
    def log_message(self, *a): pass
http.server.HTTPServer(("127.0.0.1", port), Health).serve_forever()
"#;

fn main() {
    let args: Vec<String> = std::env::args().collect();
    match args.get(1).map(String::as_str) {
        Some("host") => host(Path::new(&args[2]), &args[3..]),
        _ => drive(&args[1..]),
    }
}

/// Makes the folders and starts this program again as the engine, in an environment that is
/// nobody's session.
fn drive(args: &[String]) {
    let exe = std::env::current_exe().expect("this program's path");
    let relay = exe.parent().and_then(Path::parent).map(|dir| dir.join("relay")).filter(|bin| bin.is_file())
        .expect("no `relay` beside this build; run `cargo build -p relay-cli` first");
    let runtime_base = std::env::var_os("XDG_RUNTIME_DIR").map(PathBuf::from).filter(|dir| dir.is_dir()).unwrap_or_else(std::env::temp_dir);
    for base in [std::env::temp_dir(), runtime_base.clone()] {
        for old in std::fs::read_dir(base).into_iter().flatten().flatten() {
            if old.file_name().to_string_lossy().starts_with(FOLDER) {
                let _ = std::fs::remove_dir_all(old.path());
            }
        }
    }
    let root = tempfile::Builder::new().prefix(FOLDER).tempdir().expect("a folder").keep();
    let runtime = tempfile::Builder::new().prefix(FOLDER).tempdir_in(runtime_base).expect("a runtime folder").keep();
    let root = std::fs::canonicalize(root).unwrap();
    for name in ["relay", "avex"] {
        let repo = root.join("ws").join(name);
        // `--repo`: the first project is a copy of a real repository, with the seed's files over its own.
        let real = args.iter().position(|a| a == "--repo").and_then(|at| args.get(at + 1)).filter(|_| name == "relay");
        if let Some(real) = real {
            std::fs::create_dir_all(root.join("ws")).unwrap();
            git(&root, &["clone", "-q", real, "ws/relay"]);
            git(&repo, &["checkout", "-q", "-B", "main"]);
            git(&repo, &["remote", "remove", "origin"]);
        } else {
            std::fs::create_dir_all(&repo).unwrap();
            git(&repo, &["init", "-q", "-b", "main"]);
        }
        for (path, text) in SEED {
            write(&repo, path, text);
        }
        if let Some(places) = changes(args) {
            many(&repo, places, false);
        }
        git(&repo, &["add", "-A"]);
        git(&repo, &["commit", "-q", "--allow-empty", "-m", "init"]);
    }
    println!("runtime {}", runtime.display());
    let mut cmd = Command::new(&exe);
    cmd.arg("host").arg(&root).args(args).env("XDG_RUNTIME_DIR", &runtime).env("RELAY_BIN", &relay).env("RELAY_INSTANCE", "test");
    for name in ["RELAY_SESSION", "RELAY_TOKEN", "RELAY_STORE", "RELAY_PROJECT", "RELAY_WORKTREE", "RELAY_BRIEF", "RELAY_SHARED"] {
        cmd.env_remove(name);
    }
    let code = cmd.status().ok().and_then(|status| status.code()).unwrap_or(1);
    std::process::exit(code);
}

fn ok(engine: &Arc<Engine>, op: &str, payload: Value) -> Value {
    engine.dispatch(Request::new(Actor::User, op, payload), Door::InProcess).into_result().unwrap_or_else(|e| panic!("{op}: {} {}", e.code, e.message))
}

fn event(value: Value) -> Event {
    serde_json::from_value(value).expect("an event")
}

/// A time `second` seconds into the chat's day.
fn at(second: u64) -> String {
    format!("2026-12-14T{:02}:{:02}:{:02}.000000000Z", 8 + second / 3600, second / 60 % 60, second % 60)
}

/// Stores `events` as chat `id`'s, one every few seconds from `from`.
fn keep(engine: &Arc<Engine>, id: i64, from: u64, events: &[(u64, Event)]) {
    relay_core::chat::with_db(engine, |db| {
        db.ensure(id, &at(from))?;
        for (after, event) in events {
            db.append(id, event, &at(from + after))?;
        }
        Ok(())
    }).expect("the chat is stored");
}

/// One turn of a long chat: a question, some work, an answer.
fn turn(n: u64, root: &str) -> Vec<(u64, Event)> {
    let file = |k: u64| format!("{root}/crates/relay-core/src/part{}.rs", (n * 7 + k) % 40);
    let call = |k: u64, name: &str, input: Value| {
        let (plus, minus) = relay_chat::lines(name, &input);
        event(json!({"t": "call", "id": format!("c{n}-{k}"), "name": name, "summary": relay_chat::summary(name, &input), "input": input, "plus": plus, "minus": minus}))
    };
    let out = |k: u64, text: &str| event(json!({"t": "output", "id": format!("c{n}-{k}"), "text": text}));
    let mut events = vec![(0, event(json!({"t": "user", "text": format!("Step {}: tidy part {} and tell me what you changed.", n + 1, n % 40)})))];
    let mut when = 1;
    for k in 0..(2 + n % 4) {
        events.push((when, call(k, "Read", json!({"file_path": file(k)}))));
        events.push((when + 1, out(k, "…")));
        when += 2;
    }
    events.push((when, call(8, "Edit", json!({"file_path": file(0), "old_string": "a\nb", "new_string": "a\nc\nd"}))));
    events.push((when + 1, out(8, "ok")));
    events.push((when + 2, call(9, "Bash", json!({"command": "cargo test -p relay-core"}))));
    events.push((when + 9 + n % 30, out(9, "test result: ok. 802 passed")));
    when += 10 + n % 30;
    events.push((when, event(json!({"t": "text", "text": format!(
        "Part {} is tidied. Two helpers that did the same thing are now one, `settle`, and the three call sites use it.\n\n\
         - `part{}.rs`: {} lines shorter\n- the tests pass: 802 of 802\n\nNothing else changed.", n % 40, (n * 7) % 40, 4 + n % 23)}))));
    events.push((when + 1, event(json!({"t": "done", "ok": true, "stop": "success", "ms": when * 1000, "tokens_in": 12000, "tokens_out": 600, "context": 109200, "window": 400000}))));
    events
}

/// What a project's folder holds before any chat works in it.
const SEED: &[(&str, &str)] = &[
    ("Cargo.toml", "[workspace]\nmembers = [\"crates/relay-core\"]\nresolver = \"2\"\n"),
    ("README.md", "# Relay\n\nA place to work with agents.\n\n## The check before a push\n\nEvery push runs the whole test suite first.\n"),
    ("docs/push.md", "# Pushing\n\nThe check is `cargo test`, whatever changed.\n"),
    ("scripts/perf.py", "#!/usr/bin/env python3\nimport sys\n\n\ndef main() -> int:\n    print(\"nothing measured yet\")\n    return 0\n\n\nsys.exit(main())\n"),
    ("crates/relay-core/src/check.rs", CHECK_RS),
];

const CHECK_RS: &str = r#"//! The check a push runs first.
use std::path::Path;
use std::process::Command;

/// Environment a hook sets that must not reach the check.
const GIT_LOCAL_ENV: &[&str] = &["GIT_DIR", "GIT_WORK_TREE", "GIT_INDEX_FILE"];

pub fn check_command(command: &str, worktree: &Path) -> Command {
    let mut check = Command::new("sh");
    check.arg("-c").arg(format!("exec 2>&1\n{command}")).current_dir(worktree);
    for name in GIT_LOCAL_ENV {
        check.env_remove(name);
    }
    check
}

/// The test command for the build tool at `root`, or `None` when nothing there names one.
pub fn detect(root: &Path) -> Option<String> {
    if root.join("Cargo.toml").is_file() {
        return Some("cargo test".into());
    }
    if root.join("go.mod").is_file() {
        return Some("go test ./...".into());
    }
    if root.join("gradlew").is_file() {
        return Some("./gradlew test".into());
    }
    None
}

/// Whether the push needs the check at all.
pub fn needed(changed: &[String]) -> bool {
    !changed.is_empty()
}

/// What the person is told when the check fails.
pub fn failed(command: &str, code: i32) -> String {
    format!("{command} ended with {code}; the push was not sent")
}
"#;

/// A chat's work in its checkout: two commits, an edit not committed and a file git does not
/// know, so the panel's Changes has something of every kind to show.
fn work(root: &Path) {
    let check = root.join("crates/relay-core/src/check.rs");
    let text = std::fs::read_to_string(&check).unwrap()
        .replace("pub fn needed(changed: &[String]) -> bool {\n    !changed.is_empty()", "pub fn needed(changed: &[String], skip: &[String]) -> bool {\n    // An app with its own build and CI is not read by this check.\n    changed.iter().any(|path| !skip.iter().any(|app| path.starts_with(app.as_str())))")
        .replace("    if root.join(\"go.mod\").is_file() {\n        return Some(\"go test ./...\".into());\n    }\n", "");
    std::fs::write(&check, text).unwrap();
    write(root, "crates/relay-core/src/skip.rs", "//! The paths a push check never reads.\nuse std::path::Path;\n\npub fn listed(root: &Path) -> Vec<String> {\n    std::fs::read_to_string(root.join(\".relay-check-skip\"))\n        .map(|text| text.lines().filter(|line| !line.starts_with('#')).map(str::to_owned).collect())\n        .unwrap_or_default()\n}\n");
    write(root, ".relay-check-skip", "# Apps with their own build and CI.\napps/avex\napps/tally\n");
    git(root, &["add", "-A"]);
    git(root, &["commit", "-q", "-m", "Push check: skip the apps it never reads"]);
    std::fs::remove_file(root.join("docs/push.md")).unwrap();
    write(root, "README.md", "# Relay\n\nA place to work with agents.\n\n## The check before a push\n\nA push runs the tests of what it changed. Apps with their own build are skipped.\n");
    git(root, &["add", "-A"]);
    git(root, &["commit", "-q", "-m", "Say what the check skips"]);
    write(root, "Cargo.toml", "[workspace]\nmembers = [\"crates/relay-core\", \"crates/relay-check\"]\nresolver = \"2\"\n");
    write(root, "notes.txt", "Ask whether Leaf belongs in the list.\n");
}

/// `--changes N`.
fn changes(args: &[String]) -> Option<usize> {
    args.iter().position(|a| a == "--changes").and_then(|at| args.get(at + 1)).and_then(|n| n.parse().ok())
}

/// The files `--changes` gives a folder, as first written or as `changed`: one with a change every
/// tenth line, `places` of them, one with a single change, and 300 of one line.
fn many(root: &Path, places: usize, changed: bool) {
    let now = |on: bool| if changed && on { " // now" } else { "" };
    let lines = |count: usize, every: usize| (0..count).map(|n| format!("    let value_{n} = {n};{}\n", now(n % every == 5))).collect::<String>();
    write(root, "aaa_big.rs", &lines(places * 10, 10));
    write(root, "aab_one.rs", &lines(60, 60));
    for n in 0..300 {
        write(root, &format!("many/f{n:03}.rs"), &format!("fn a() {{}}{}\n", now(true)));
    }
}

/// `--files`: `count` new files, as a game's branch brings them. One in five is a texture or a font,
/// 16 KiB to 1 MiB of what does not compress; the rest are scripts of 10 to 40 lines.
fn assets(root: &Path, count: usize) {
    let mut seed: u64 = 0x9e37_79b9_7f4a_7c15;
    let mut next = move || {
        seed ^= seed << 13;
        seed ^= seed >> 7;
        seed ^= seed << 17;
        seed
    };
    for n in 0..count {
        if n % 5 == 0 {
            let size = 16 * 1024 + (next() % (1008 * 1024)) as usize;
            let bytes: Vec<u8> = (0..size.div_ceil(8)).flat_map(|_| next().to_le_bytes()).take(size).collect();
            let path = root.join(if n % 10 == 0 { format!("assets/fonts/f{n:04}.ttf") } else { format!("assets/textures/t{n:04}.png") });
            std::fs::create_dir_all(path.parent().unwrap()).unwrap();
            std::fs::write(path, bytes).unwrap();
        } else {
            let lines = 10 + (next() % 31) as usize;
            write(root, &format!("assets/scripts/s{:02}/m{n:04}.gd", n % 40), &(0..lines).map(|line| format!("var value_{line} = {n}\n")).collect::<String>());
        }
    }
}

fn write(root: &Path, path: &str, text: &str) {
    let path = root.join(path);
    std::fs::create_dir_all(path.parent().unwrap()).unwrap();
    std::fs::write(path, text).unwrap();
}

/// Git as the stage itself: the work it stands in for was done before the picture starts, so a
/// session's commit hook, which asks an engine that is not serving yet, is not run.
fn git(root: &Path, args: &[&str]) {
    let done = Command::new("git").arg("-C").arg(root).args(["-c", "user.email=stage@relay.test", "-c", "user.name=Stage", "-c", "core.hooksPath=/dev/null"]).args(args).output().expect("git runs");
    assert!(done.status.success(), "git {args:?}: {}", String::from_utf8_lossy(&done.stderr));
}

/// The engine: the projects, the chats, then it serves until it is ended.
fn host(root: &Path, args: &[String]) {
    let turns: u64 = args.iter().position(|a| a == "--turns").and_then(|at| args.get(at + 1)).and_then(|n| n.parse().ok()).unwrap_or(1000);
    let runtime = tokio::runtime::Builder::new_multi_thread().enable_all().build().expect("a runtime");
    let served = runtime.block_on(relay_core::serve::start(Instance::Test, Some(root.join("store").join("store.db")))).expect("the engine starts");
    let engine = served.engine.clone();
    // `--phone`: the phones adb lists are mirrored, for the window's Phone tab. A test engine
    // records a mirror and starts nothing for it; the worker it leaves out starts here for each,
    // as a real engine starts it.
    if args.iter().any(|a| a == "--phone") {
        let (engine, mut heard) = (engine.clone(), engine.subscribe());
        std::thread::spawn(move || loop {
            match heard.blocking_recv() {
                Ok(sent) if sent.ev == "mirror.changed" => {
                    let said: Value = serde_json::from_str(sent.line()).unwrap_or_default();
                    let payload = &said["payload"];
                    let runtime = payload["mirror_id"].as_i64().filter(|_| payload["state"] == "starting")
                        .and_then(|id| relay_core::handlers::device::mirror_by_id(&engine, id).ok());
                    if let Some(runtime) = runtime {
                        let engine = engine.clone();
                        std::thread::spawn(move || relay_core::handlers::device::mirror_worker(engine, runtime));
                    }
                }
                Err(tokio::sync::broadcast::error::RecvError::Closed) => return,
                _ => {}
            }
        });
    }
    // Nothing here reaches ElevenLabs: any key is one of a plan of 100,000 credits, for Settings'
    // Sound. No sound is made.
    engine.video.use_elevenlabs(Arc::new(|call| {
        use relay_core::video::eleven::Answer;
        match call.path.as_str() {
            "/v1/user/subscription" => Answer { status: 200, body: json!({"tier": "creator", "character_count": 1_000, "character_limit": 100_000}).to_string().into_bytes(), credits: None },
            _ => Answer { status: 422, body: json!({"detail": "the stage makes no sounds"}).to_string().into_bytes(), credits: None },
        }
    }));
    // Its stand-in answers `initialize` with Claude Code's models, as the real one does.
    engine.provider_models.turn_on();
    let script = root.join("claude");
    std::fs::write(&script, AGENT).unwrap();
    {
        use std::os::unix::fs::PermissionsExt;
        std::fs::set_permissions(&script, std::fs::Permissions::from_mode(0o755)).unwrap();
    }
    ok(&engine, "workspace.create", json!({"path": root.join("ws")}));
    ok(&engine, "project.add", json!({"workspace_id": 1, "path": root.join("ws").join("relay")}));
    ok(&engine, "project.add", json!({"workspace_id": 1, "path": root.join("ws").join("avex")}));
    // The first project draws: its chats have the design tools and the window its Design tab.
    ok(&engine, "plugin.enable", json!({"plugin_id": "design", "project_id": 1, "enabled": true}));
    // `--rows FILE`: SQL for the main store, for what no op can make on a stage (a video that
    // was rendered, for the Library). The engine holds its store alone, so nothing outside can.
    if let Some(rows) = args.iter().position(|a| a == "--rows").and_then(|at| args.get(at + 1)) {
        engine.store.lock().execute_batch(&std::fs::read_to_string(rows).expect("the rows' file")).expect("the rows");
    }
    // `--claude`: the chats run the Claude Code that is installed, on its smallest model, to
    // measure what a real first turn takes. It spends the person's own usage: one turn at a time.
    let real = args.iter().any(|a| a == "--claude");
    // `--model M` and `--effort E` with it, for a reading on the model the person uses.
    let chosen = |flag: &str| args.iter().position(|a| a == flag).and_then(|at| args.get(at + 1)).cloned();
    let (model, effort) = (chosen("--model").unwrap_or_else(|| "haiku".into()), chosen("--effort"));
    if !real {
        ok(&engine, "settings.set", json!({"path": "providers.claude.path", "value": script}));
        // A model on this PC, as far as Relay can tell: a file of its name and a server that
        // says it is ready after two seconds. Nothing starts until a chat asks for it.
        let models = root.join("models");
        std::fs::create_dir_all(&models).unwrap();
        std::fs::write(models.join("Qwen3.5-4B-Q8_0.gguf"), b"stand-in").unwrap();
        let server = root.join("llama-server");
        std::fs::write(&server, MODEL_SERVER).unwrap();
        {
            use std::os::unix::fs::PermissionsExt;
            std::fs::set_permissions(&server, std::fs::Permissions::from_mode(0o755)).unwrap();
        }
        ok(&engine, "settings.set", json!({"path": "threads.local.dir", "value": models}));
        ok(&engine, "settings.set", json!({"path": "threads.local.server", "value": server}));
        // Something for it to look up: the same purchase entered twice.
        let today = relay_core::time::now()[..10].to_string();
        let account = ok(&engine, "money.account.add", json!({"name": "Chequing", "type": "CHEQUING", "opening_balance": 250_000}));
        let lists = ok(&engine, "money.lists", json!({}));
        let groceries = lists["categories"].as_array().and_then(|all| all.iter().find(|c| c["name"] == "Groceries")).map(|c| c["id"].clone()).unwrap_or(Value::Null);
        for _ in 0..2 {
            ok(&engine, "money.tx.add", json!({"type": "EXPENSE", "amount": 4_250, "date": today, "account_id": account["id"], "category_id": groceries, "note": "Metro"}));
        }
        // And enough of the weeks before for a chart to have a shape: a few categories, two months.
        let category = |at: usize| lists["categories"].as_array().and_then(|all| all.iter().filter(|c| c["kind"] == "EXPENSE").nth(at)).map(|c| c["id"].clone()).unwrap_or(Value::Null);
        for (days, cents, at, note) in [(3, 6_420, 0, "IGA"), (5, 1_890, 1, "Lunch"), (9, 12_000, 2, "Transit pass"), (12, 5_310, 0, "Metro"), (17, 2_640, 1, "Dinner"),
            (24, 7_150, 0, "Costco"), (31, 3_980, 3, "Pharmacy"), (38, 6_020, 0, "Metro"), (45, 2_250, 1, "Lunch"), (52, 12_000, 2, "Transit pass")] {
            let date = relay_core::time::days_ago(days)[..10].to_string();
            ok(&engine, "money.tx.add", json!({"type": "EXPENSE", "amount": cents, "date": date, "account_id": account["id"], "category_id": category(at), "note": note}));
        }
    }
    let chat = |project: i64| {
        let asked = if real { json!({"project_id": project, "provider": "claude", "model": model, "effort": effort}) } else { json!({"project_id": project, "provider": "claude", "model": "fable", "effort": "high"}) };
        let session = ok(&engine, "session.create", asked);
        (session["id"].as_i64().unwrap(), session["name"].as_str().unwrap().to_string(), session["worktree"].as_str().unwrap_or_default().to_string())
    };

    let (long, long_name, long_root) = chat(1);
    let mut when = 0;
    let mut events = Vec::new();
    for n in 0..turns {
        let turn = turn(n, &long_root);
        let last = turn.last().map_or(0, |(after, _)| *after);
        events.extend(turn.into_iter().map(|(after, event)| (when + after, event)));
        when += last + 20;
    }
    keep(&engine, long, 0, &events);

    work(Path::new(&long_root));
    // The long chat's agent keeps a plan, as a real one does.
    engine.dispatch(Request::new(Actor::agent(&long_name), "chat.plan", json!({"steps": [
        {"text": "Read how the push check decides what to run", "state": "done"},
        {"text": "List the apps with their own build in .relay-check-skip", "files": [".relay-check-skip"], "state": "done"},
        {"text": "Skip the check when a push changes only listed paths, and keep a path a root crate reads", "files": ["crates/relay-core/src/check.rs", ".relay-check-skip"], "state": "doing"},
        {"text": "Test both ways", "files": ["crates/relay-core/src/check.rs"]},
        {"text": "Say it in CLAUDE.md", "files": ["CLAUDE.md"]},
    ]})), Door::InProcess).into_result().unwrap_or_else(|e| panic!("chat.plan: {} {}", e.code, e.message));

    let (done, _, done_root) = chat(1);
    let call = |id: &str, name: &str, input: Value| {
        let (plus, minus) = relay_chat::lines(name, &input);
        event(json!({"t": "call", "id": id, "name": name, "summary": relay_chat::summary(name, &input), "input": input, "plus": plus, "minus": minus}))
    };
    keep(&engine, done, 0, &[
        (0, event(json!({"t": "user", "text": "Why does the sidebar repaint when nothing changed?"}))),
        (1, call("a1", "Grep", json!({"pattern": "queue_draw"}))),
        (2, event(json!({"t": "output", "id": "a1", "text": "14 matches"}))),
        (2, call("a2", "Read", json!({"file_path": format!("{done_root}/apps/relay-native/src/sidebar.rs")}))),
        (3, event(json!({"t": "output", "id": "a2", "text": "…"}))),
        (3, call("a3", "Bash", json!({"command": "cargo test -p relay-native sidebar::"}))),
        (41, event(json!({"t": "output", "id": "a3", "error": true, "text": "error[E0425]: cannot find value `rows` in this scope\n  --> apps/relay-native/src/sidebar.rs:212:9\n\nerror: could not compile `relay-native`"}))),
        (42, event(json!({"t": "text", "text": "A timer redraws the whole sidebar once a second to move the clock in its footer. The rows have not changed; only that one label has.\n\nThe fix is to redraw the label alone. My first try did not compile, so nothing is changed yet."}))),
        (43, event(json!({"t": "done", "ok": true, "stop": "success", "ms": 43000}))),
    ]);
    let (_, live, _) = chat(1);
    let (avex, _, _) = chat(2);
    keep(&engine, avex, 0, &[
        (0, event(json!({"t": "user", "text": "Coach review fixes"}))),
        (4, event(json!({"t": "text", "text": "All seven are in and the planner's parity tests pass."}))),
        (5, event(json!({"t": "done", "ok": true, "stop": "success", "ms": 5000}))),
    ]);
    // A chat with no folder, answered by a model on this PC.
    if !real {
        let home = ok(&engine, "project.home", json!({}));
        let local = ok(&engine, "session.create", json!({"project_id": home["id"], "provider": "claude", "model": "qwen35-4b"}));
        let looked = |id: &str, input: Value, found: &str, at: u64| [
            (at, event(json!({"t": "call", "id": id, "name": "mcp__relay__money_tx_list", "summary": relay_chat::summary("mcp__relay__money_tx_list", &input), "input": input}))),
            (at + 1, event(json!({"t": "output", "id": id, "text": found}))),
        ];
        let mut said = vec![
            (0, event(json!({"t": "user", "text": "How much did I spend on food this month, and is it more than November?"}))),
            (0, event(json!({"t": "call", "id": "l0", "name": "relay.load", "summary": "Qwen3.5 4B", "input": {"model": "qwen35-4b"}}))),
            (3, event(json!({"t": "output", "id": "l0", "text": ""}))),
        ];
        said.extend(looked("l1", json!({"query": "food", "from": "2026-12-01", "to": "2026-12-15"}), "41 entries", 3));
        said.extend(looked("l2", json!({"query": "food", "period_offset": -1}), "96 entries", 5));
        said.extend([
            (7, event(json!({"t": "text", "text": "$412 so far in December, against $655 for all of November. At this pace December ends near $850, about $195 more. Restaurants are the difference: $236 already, $210 in all of November."}))),
            (7, event(json!({"t": "note", "kind": "local", "text": "Answered in 6 s \u{b7} 38 tokens a second \u{b7} Nothing left this PC"}))),
            (7, event(json!({"t": "done", "ok": true, "stop": "success", "ms": 6000, "tokens_out": 228}))),
        ]);
        keep(&engine, local["id"].as_i64().unwrap(), 0, &said);
    }
    if let Some(places) = changes(args) {
        let sessions = ok(&engine, "session.list", json!({"project_id": 1}));
        let folder = sessions["sessions"].as_array().unwrap().iter().find(|s| s["name"] == live.as_str()).and_then(|s| s["worktree"].as_str()).expect("the live chat's folder");
        many(Path::new(folder), places, true);
        if let Some(files) = args.iter().position(|a| a == "--files").and_then(|at| args.get(at + 1)).and_then(|n| n.parse::<usize>().ok()) {
            assets(Path::new(folder), files.saturating_sub(302));
            git(Path::new(folder), &["add", "assets"]);
            git(Path::new(folder), &["commit", "-q", "-m", "Add the level's assets"]);
        }
    }
    // `--prs`: each chat's branch as GitHub would have it, one of each state, GitHub stood in for.
    if args.iter().any(|a| a == "--prs") {
        let (_, deleted, _) = chat(2);
        let states: Vec<(String, &str)> = [(long_name.as_str(), "open"), (live.as_str(), "conflicts"), (deleted.as_str(), "deleted")].into_iter()
            .map(|(name, state)| (name.to_string(), state))
            .chain(ok(&engine, "chat.list", json!({}))["chats"].as_array().into_iter().flatten()
                .filter(|c| c["session_id"].as_i64() == Some(done) || c["session_id"].as_i64() == Some(avex))
                .map(|c| (c["session"].as_str().unwrap_or_default().to_string(), if c["session_id"].as_i64() == Some(done) { "merged" } else { "closed" })))
            .collect();
        let branches: std::collections::HashMap<String, &str> = states.into_iter().map(|(name, state)| (format!("relay/{name}"), state)).collect();
        // The merged chat's folder holds what its pull request does not: two files of its own, and a
        // `.env` that is nothing to keep. It merged at its folder's commit, and when is not said, so
        // it is never closed for it.
        std::fs::write(Path::new(&done_root).join("notes.md"), "The clock label alone needs a redraw.\n").ok();
        std::fs::write(Path::new(&done_root).join("sidebar-timings.txt"), "before 16 ms\n").ok();
        std::fs::write(Path::new(&done_root).join(".env"), "STAGE=1\n").ok();
        let merged_head = Command::new("git").arg("-C").arg(&done_root).args(["rev-parse", "HEAD"]).output()
            .map(|out| String::from_utf8_lossy(&out.stdout).trim().to_string()).unwrap_or_default();
        relay_core::chat_pr::stand_in(&engine, move |_, asked| Ok(asked.iter().map(|branch| {
            let pr = |number: u64, state: &str, conflicting: bool| relay_core::chat_pr::Pr {
                number, state: state.into(), conflicting, draft: false, url: format!("https://github.com/relay/stage/pull/{number}"),
                title: "Make the push check skip the apps it never reads".into(),
                head: if state == "MERGED" { merged_head.clone() } else { String::new() }, merged_at: String::new(),
            };
            let found = match branches.get(branch).copied() {
                Some("open") => relay_core::chat_pr::Found { prs: vec![pr(41, "OPEN", false)], on_github: true, tip: None },
                Some("conflicts") => relay_core::chat_pr::Found { prs: vec![pr(42, "OPEN", true)], on_github: true, tip: None },
                Some("merged") => relay_core::chat_pr::Found { prs: vec![pr(38, "MERGED", false)], on_github: false, tip: None },
                Some("closed") => relay_core::chat_pr::Found { prs: vec![pr(35, "CLOSED", false)], on_github: true, tip: None },
                Some("deleted") => relay_core::chat_pr::Found { prs: vec![pr(33, "CLOSED", false)], on_github: false, tip: None },
                _ => relay_core::chat_pr::Found::default(),
            };
            (branch.clone(), found)
        }).collect()));
        for project in [1, 2] {
            relay_core::chat_pr::nudge(&engine, project);
        }
    }
    println!("ready live={live} turns={turns}");
    if args.iter().any(|a| a == "--live") {
        std::thread::sleep(std::time::Duration::from_secs(1));
        ok(&engine, "chat.write", json!({"session": live, "text": "Make the push check skip the apps it never reads."}));
    }
    loop {
        std::thread::sleep(std::time::Duration::from_secs(3600));
    }
}
