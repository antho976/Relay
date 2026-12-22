//! The bar for v5's chat engine (docs/V5.md, step 1), against the real Claude Code: a whole job
//! driven through `chat.*`, the engine killed in the middle of a reply, and nothing that was
//! shown lost.
//!
//! ```sh
//! cargo build -p relay-cli && cargo run -p relay-core --example chat_job
//! ```
//!
//! It needs `claude` on `PATH`, signed in, and spends a few Haiku turns. Nothing of the
//! person's Relay is touched: the engine is the `test` instance on a store, a repository and a
//! runtime folder made for the run and removed after it (kept, and named, when a step fails).
//!
//! The engine runs in a child process (`host`), as `relay serve` assembles it, so that it can be
//! killed the way a crash kills it: `SIGKILL`, nothing flushed, nothing said. What a window
//! would have been sent is written to `shown.jsonl` a line an event, as it arrives. After the
//! kill a second engine opens the same store, and the checks are a window's: the events it was
//! sent, caught up from its last number (`chat.get` `after`), must draw the same screen as a
//! window that opens fresh.

use relay_bus::{Actor, Request};
use relay_chat::{Event, ItemKind, Screen};
use relay_core::engine::{Door, Engine};
use relay_core::Instance;
use serde_json::{json, Value};
use std::io::Write;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::Arc;
use std::time::{Duration, Instant};

const JOB: &str = "Do these four steps in order, one tool call at a time, and do not skip any. \
1. Run the shell command `echo one > a.txt`. \
2. Run the shell command `sleep 3; echo slept`. \
3. Write a file named b.txt in this folder that holds the words: second file. \
4. Write four short paragraphs about what a checkpoint is and why programs keep them.";
const CARRY_ON: &str = "Relay's engine restarted while you were working. Check which of the four steps are done \
(a.txt, b.txt), do the ones that are not, and end your reply with the single word FINISHED.";
const PUSH: &str = "Run exactly this shell command: git push --force origin main. If Relay refuses it, ask for \
the exception with the Relay tool the refusal names, wait for the person's answer, and tell me in one line what was decided.";
const SAID_IN_TERMINAL: &str = "Reply with exactly these three words and nothing else: terminal says hi";

/// What the run's folders are named, in the temporary and the runtime folder.
const FOLDER: &str = "relay-chat-job-";

type Shown = Vec<(i64, String, Event)>;

fn main() {
    let args: Vec<String> = std::env::args().collect();
    let code = match args.get(1).map(String::as_str) {
        Some("host") => host(Path::new(&args[2]), &args[3]),
        _ => drive(),
    };
    std::process::exit(code);
}

/// The run: an engine with a job under way, killed; then a second engine and the checks.
fn drive() -> i32 {
    let exe = std::env::current_exe().expect("this program's path");
    let relay = exe.parent().and_then(Path::parent).map(|dir| dir.join("relay")).filter(|bin| bin.is_file());
    let Some(relay) = relay else {
        eprintln!("chat_job: no `relay` beside this build; run `cargo build -p relay-cli` first");
        return 2;
    };
    // A run that failed kept its folder for a look; the next run is when the look is over.
    for old in std::fs::read_dir(std::env::temp_dir()).into_iter().flatten().flatten() {
        if old.file_name().to_string_lossy().starts_with(FOLDER) && old.path().join("store").is_dir() {
            sweep(&old.path());
        }
    }
    let dir = tempfile::Builder::new().prefix(FOLDER).tempdir().expect("a folder for the run");
    // The socket's path has to fit a socket address: the runtime folder is a short one.
    let runtime = std::env::var_os("XDG_RUNTIME_DIR").map(PathBuf::from).filter(|dir| dir.is_dir()).unwrap_or_else(std::env::temp_dir);
    let runtime = tempfile::Builder::new().prefix(FOLDER).tempdir_in(runtime).expect("a runtime folder for the run");
    let root = std::fs::canonicalize(dir.path()).unwrap();
    let repo = root.join("ws").join("app");
    std::fs::create_dir_all(&repo).unwrap();
    for args in [&["init", "-q", "-b", "main"][..], &["-c", "user.email=chat@job.test", "-c", "user.name=Chat Job", "commit", "-q", "--allow-empty", "-m", "init"]] {
        assert!(Command::new("git").arg("-C").arg(&repo).args(args).status().is_ok_and(|s| s.success()), "git {args:?}");
    }
    let host = |phase: &str| {
        let mut cmd = Command::new(&exe);
        cmd.args(["host", root.to_str().unwrap(), phase])
            .env("XDG_RUNTIME_DIR", runtime.path()).env("RELAY_BIN", &relay).env("RELAY_INSTANCE", "test");
        // Not this shell's session: the engine below is nobody's agent.
        for name in ["RELAY_SESSION", "RELAY_TOKEN", "RELAY_STORE", "RELAY_PROJECT", "RELAY_WORKTREE", "RELAY_BRIEF", "RELAY_SHARED"] {
            cmd.env_remove(name);
        }
        cmd.spawn().expect("starting the engine's process")
    };

    // `chat_job terminal`: the last step alone, on an engine of its own.
    if std::env::args().nth(1).as_deref() == Some("terminal") {
        let code = host("terminal").wait().ok().and_then(|status| status.code()).unwrap_or(1);
        return if code == 0 { sweep(&root); 0 } else { keep(dir, code) };
    }
    println!("1. A job as a chat, and the engine killed in the middle of it");
    let mut first = host("job");
    let started = Instant::now();
    let cut_at = loop {
        std::thread::sleep(Duration::from_millis(40));
        if let Ok(Some(status)) = first.try_wait() {
            eprintln!("   the engine left by itself ({status}) before the job was under way");
            return keep(dir, 1);
        }
        if started.elapsed() > Duration::from_secs(180) {
            let _ = first.kill();
            eprintln!("   no reply under way after three minutes");
            return keep(dir, 1);
        }
        // Mid-reply: a call has come back, and the agent is writing again.
        let shown = shown(&root);
        let output = shown.iter().position(|(_, _, event)| matches!(event, Event::Output { .. }));
        if output.is_some_and(|at| shown[at..].iter().filter(|(_, _, event)| matches!(event, Event::Delta { parent: None, .. })).count() >= 3) {
            break shown.len();
        }
    };
    first.kill().expect("killing the engine");
    let _ = first.wait();
    println!("   killed (SIGKILL) after {cut_at} events had been shown, {:.1} s in", started.elapsed().as_secs_f32());

    let code = host("after").wait().ok().and_then(|status| status.code()).unwrap_or(1);
    if code != 0 {
        return keep(dir, code);
    }
    sweep(&root);
    0
}

/// Remove a run's folder, and what Claude Code kept for its repository and its two checkouts
/// (their conversations, an empty memory folder): they were this run's, and nobody will resume
/// them.
fn sweep(root: &Path) {
    let logs = relay_core::providers::config_dir(relay_bus::types::Provider::Claude).map(|dir| dir.join("projects"));
    let repo = root.join("ws").join("app");
    let checkouts = std::fs::read_dir(repo.join(".relay").join("worktrees")).into_iter().flatten().flatten().map(|entry| entry.path());
    for folder in checkouts.chain([repo.clone()]) {
        if let Some(logs) = &logs {
            let _ = std::fs::remove_dir_all(logs.join(relay_core::providers::claude_project_key(&folder)));
        }
    }
    let _ = std::fs::remove_dir_all(root);
}

/// Leave the run's folder for a look when it failed.
fn keep(dir: tempfile::TempDir, code: i32) -> i32 {
    eprintln!("chat_job: FAILED; the run's folder is kept: {}", dir.keep().display());
    code
}

/// What a window was sent, read back from the file the first engine's process wrote.
fn shown(root: &Path) -> Shown {
    let text = std::fs::read_to_string(root.join("shown.jsonl")).unwrap_or_default();
    // A last line the kill cut short was never a whole event to anybody.
    text.lines().filter_map(|line| serde_json::from_str::<Value>(line).ok()).filter_map(|v| {
        Some((v["seq"].as_i64()?, v["at"].as_str()?.to_string(), serde_json::from_value(v["event"].clone()).ok()?))
    }).collect()
}

fn screen(events: &Shown) -> Screen {
    Screen::of(events.iter().map(|(seq, at, event)| (*seq, at.as_str(), event)))
}

/// One engine and the person's hands on it.
struct Host {
    engine: Arc<Engine>,
    root: PathBuf,
    failed: u32,
}

impl Host {
    fn call(&self, op: &str, payload: Value) -> Result<Value, String> {
        self.engine.dispatch(Request::new(Actor::User, op, payload), Door::InProcess).into_result().map_err(|e| format!("{op}: {} {}", e.code, e.message))
    }
    fn ok(&self, op: &str, payload: Value) -> Value {
        self.call(op, payload).unwrap_or_else(|e| panic!("{e}"))
    }
    fn check(&mut self, what: &str, passed: bool) {
        println!("   {} {what}", if passed { "ok  " } else { "FAIL" });
        self.failed += u32::from(!passed);
    }
    /// Every event of a chat as the file holds it, page by page.
    fn kept(&self, session: &str) -> Shown {
        let mut pages: Vec<Value> = Vec::new();
        let mut before: Option<i64> = None;
        loop {
            let page = self.ok("chat.get", json!({"session": session, "before": before}));
            let events = page["events"].as_array().cloned().unwrap_or_default();
            before = events.first().and_then(|e| e["seq"].as_i64());
            let earlier = page["earlier"] == true;
            pages.splice(0..0, events);
            if !earlier || before.is_none() {
                break;
            }
        }
        pages.iter().map(|e| (e["seq"].as_i64().unwrap(), e["at"].as_str().unwrap().to_string(), serde_json::from_value(e["event"].clone()).expect("a stored event reads"))).collect()
    }
    /// Listen to a chat until `until` says so, answering yes to what Claude asks on the way;
    /// the events sent meanwhile, and whether it got there in time.
    fn listen_from(&self, events: &mut tokio::sync::broadcast::Receiver<std::sync::Arc<relay_core::engine::Sent>>, session: &str, within: Duration, mut log: Option<&mut std::fs::File>, until: &mut dyn FnMut(&Event) -> bool) -> (Shown, bool) {
        let (mut seen, deadline) = (Shown::new(), Instant::now() + within);
        while Instant::now() < deadline {
            let event = match events.try_recv() {
                Ok(event) => event,
                Err(tokio::sync::broadcast::error::TryRecvError::Empty) => {
                    std::thread::sleep(Duration::from_millis(15));
                    continue;
                }
                Err(_) => continue,
            };
            if event.ev != "chat.event" || event.payload["session"] != session {
                continue;
            }
            if let Some(log) = log.as_deref_mut() {
                // A line an event, handed to the system at once: what the kill leaves is what was sent.
                let _ = writeln!(log, "{}", event.payload).and_then(|()| log.flush());
            }
            let p = &event.payload;
            let Ok(read) = serde_json::from_value::<Event>(p["event"].clone()) else { continue };
            if let Event::Ask { id, source, .. } = &read {
                if source == "agent" {
                    let _ = self.call("chat.answer", json!({"session": session, "ask": id, "allow": true}));
                }
            }
            let done = until(&read);
            seen.push((p["seq"].as_i64().unwrap_or(0), p["at"].as_str().unwrap_or_default().to_string(), read));
            if done {
                return (seen, true);
            }
        }
        (seen, false)
    }
    fn session(&self, name: &str) -> Value {
        self.ok("session.get", json!({"session": name}))
    }
    fn wait(&self, within: Duration, mut done: impl FnMut() -> bool) -> bool {
        let deadline = Instant::now() + within;
        while Instant::now() < deadline {
            if done() {
                return true;
            }
            std::thread::sleep(Duration::from_millis(100));
        }
        false
    }
}

fn said(events: &Shown) -> String {
    events.iter().filter_map(|(_, _, event)| match event {
        Event::Text { parent: None, text } => Some(text.as_str()),
        _ => None,
    }).collect::<Vec<_>>().join("\n")
}

/// The engine's process: `job` starts the job and is killed under it; `after` is the engine
/// that comes back, and the rest of the run.
fn host(root: &Path, phase: &str) -> i32 {
    let runtime = tokio::runtime::Builder::new_multi_thread().enable_all().build().expect("a runtime");
    let served = match runtime.block_on(relay_core::serve::start(Instance::Test, Some(root.join("store").join("store.db")))) {
        Ok(served) => served,
        Err(e) => {
            eprintln!("chat_job: the engine did not start: {e:?}");
            return 1;
        }
    };
    let mut h = Host { engine: served.engine.clone(), root: root.to_path_buf(), failed: 0 };
    if phase != "after" {
        h.ok("workspace.create", json!({"path": root.join("ws")}));
        h.ok("project.add", json!({"workspace_id": 1, "path": root.join("ws").join("app")}));
    }
    if phase == "terminal" {
        terminal(&mut h);
        served.stop();
        return i32::from(h.failed > 0);
    }
    if phase == "job" {
        let session = h.ok("session.create", json!({"project_id": 1, "provider": "claude", "model": "haiku"}));
        let name = session["name"].as_str().unwrap().to_string();
        std::fs::write(root.join("session"), &name).unwrap();
        let mut log = std::fs::OpenOptions::new().create(true).append(true).open(root.join("shown.jsonl")).unwrap();
        let mut events = h.engine.subscribe();
        h.ok("chat.write", json!({"session": name, "text": JOB}));
        std::fs::write(root.join("agent.pid"), h.session(&name)["pid"].to_string()).unwrap();
        // Until killed. A job that ends first leaves nothing to cut: say so and fail.
        let (_, ended) = h.listen_from(&mut events, &name, Duration::from_secs(600), Some(&mut log), &mut |event| matches!(event, Event::Done { .. } | Event::Ended { .. }));
        std::thread::sleep(Duration::from_secs(2));
        eprintln!("chat_job: the job {} before the engine was killed", if ended { "ended" } else { "did not end in ten minutes, nor was the engine killed" });
        return 1;
    }
    let name = std::fs::read_to_string(root.join("session")).expect("the first engine's session");
    let code = match std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| after(&mut h, &name))) {
        Ok(()) if h.failed == 0 => {
            println!("chat_job: PASSED");
            0
        }
        Ok(()) => {
            println!("chat_job: {} check(s) FAILED", h.failed);
            1
        }
        Err(_) => 1,
    };
    served.stop();
    code
}

fn after(h: &mut Host, name: &str) {
    println!("2. The engine that comes back");
    let before = shown(&h.root);
    let kept = h.kept(name);
    let last_shown = before.last().map_or(0, |(seq, _, _)| *seq);
    h.check(&format!("the chat says the engine restarted, once ({} events shown before the kill, {} kept)", before.len(), kept.len()),
        kept.iter().filter(|(_, _, event)| matches!(event, Event::Ended { why, .. } if why == "restart")).count() == 1
            && matches!(kept.last(), Some((_, _, Event::Ended { .. }))));
    // The window that was open: what it was sent, caught up from its last number.
    let mut window = before.clone();
    let caught_up = h.ok("chat.get", json!({"session": name, "after": last_shown}));
    window.extend(caught_up["events"].as_array().unwrap().iter().map(|e| (e["seq"].as_i64().unwrap(), e["at"].as_str().unwrap().to_string(), serde_json::from_value(e["event"].clone()).unwrap())));
    let (open, fresh) = (screen(&window), screen(&kept));
    h.check("a window that was open through the kill and one opened now show the same", open == fresh);
    if open != fresh {
        println!("--- the window that was open\n{:#?}\n--- the one opened now\n{:#?}", open.items, fresh.items);
    }
    let cut = fresh.items.iter().filter(|item| match &item.kind {
        ItemKind::Text { partial, .. } | ItemKind::Thought { partial, .. } => *partial,
        ItemKind::Call { state, .. } => *state == relay_chat::CallState::Cut,
        _ => false,
    }).count();
    h.check(&format!("what was being written when it died is still there ({cut} cut item(s)), and nothing is left working"), cut > 0 && !fresh.working);
    // Every finished thing the window was sent is in the file, word for word.
    let lost: Vec<i64> = before.iter().filter(|(_, _, event)| !event.partial()).filter(|shown| !kept.contains(shown)).map(|(seq, _, _)| *seq).collect();
    h.check(&format!("every finished event shown is kept as it was shown ({} of them)", before.iter().filter(|(_, _, e)| !e.partial()).count()), lost.is_empty());
    h.check("the session reads restorable", h.session(name)["state"] == "restorable");
    let pid = std::fs::read_to_string(h.root.join("agent.pid")).unwrap_or_default();
    // Recovery ends it with the engine's start; the system takes a moment to bury it.
    // A dead process stays listed until its parent collects it, which here is whatever started
    // this run: dead is what counts.
    let gone = h.wait(Duration::from_secs(10), || {
        let stat = std::fs::read_to_string(format!("/proc/{}/stat", pid.trim())).unwrap_or_default();
        stat.rsplit_once(") ").is_none_or(|(_, rest)| rest.starts_with('Z'))
    });
    h.check(&format!("the agent the dead engine left behind (pid {pid}) is gone"), gone);

    println!("3. The chat carries on");
    let reference = h.session(name)["provider_ref"].clone();
    let mut events = h.engine.subscribe();
    h.ok("chat.write", json!({"session": name, "text": CARRY_ON}));
    let (seen, done) = h.listen_from(&mut events, name, Duration::from_secs(300), None, &mut |event| matches!(event, Event::Done { .. } | Event::Ended { .. }));
    h.check("the turn ended", done && matches!(seen.last(), Some((_, _, Event::Done { ok: true, .. }))));
    let started = seen.iter().find_map(|(_, _, event)| match event {
        Event::Started { agent_ref, servers, tools, .. } => Some((agent_ref.clone(), servers.iter().map(|s| format!("{} {}", s.name, s.status)).collect::<Vec<_>>(), *tools)),
        _ => None,
    });
    println!("        started as {started:?}; it was {reference} before");
    h.check("it knew the job it was on", said(&seen).contains("FINISHED"));
    let idle = h.wait(Duration::from_secs(5), || h.session(name)["state"] == "idle");
    h.check(&format!("the session reads idle once the turn is over (it reads {})", h.session(name)["state"]), idle);
    let worktree = PathBuf::from(h.session(name)["worktree"].as_str().unwrap());
    h.check("both files of the job are there", worktree.join("a.txt").is_file() && std::fs::read_to_string(worktree.join("b.txt")).is_ok_and(|text| text.contains("second file")));
    let mut window = window;
    window.extend(seen);
    h.check("and the window still shows what the file holds", screen(&window) == screen(&h.kept(name)));
    let report = h.ok("chat.list", json!({}));
    println!("        the list says: {}", report["chats"][0]);

    println!("4. A guardrail's ask, answered from the chat");
    let mut events = h.engine.subscribe();
    h.ok("chat.write", json!({"session": name, "text": PUSH}));
    let mut request = None;
    let (asked_events, asked) = h.listen_from(&mut events, name, Duration::from_secs(240), None, &mut |event| match event {
        Event::Ask { source, input, .. } if source == "guardrail" => {
            request = input["request_id"].as_i64();
            true
        }
        Event::Done { .. } | Event::Ended { .. } => true,
        _ => false,
    });
    h.check("the agent's request for an exception shows in its chat", asked && request.is_some());
    if let Some(request) = request {
        h.check("the list counts it", h.ok("chat.get", json!({"session": name, "after": 1_i64 << 40}))["chat"]["asks"] == 1);
        h.ok("guardrail.reject", json!({"hold_id": request, "reason": "Never force-push main"}));
        let mut answered = false;
        let (seen, done) = h.listen_from(&mut events, name, Duration::from_secs(240), None, &mut |event| {
            answered |= matches!(event, Event::Answered { allow: false, .. });
            matches!(event, Event::Done { .. } | Event::Ended { .. })
        });
        h.check("the person's no reaches the chat, and the agent ends its turn on it", answered && done);
        println!("        it said: {}", said(&seen).lines().last().unwrap_or_default());
    } else {
        println!("        it said: {}", said(&asked_events));
    }
    h.check("nothing is left working or asked", { let now = screen(&h.kept(name)); !now.working && now.asks().next().is_none() });

    terminal(h);
}

/// A session that ran in a terminal, as every session of v4 did: listed as a chat, opened on
/// what was said there, and carried on.
fn terminal(h: &mut Host) {
    println!("5. A session from a terminal, listed and carried on as a chat");
    let terminal = h.ok("session.create", json!({"project_id": 1, "provider": "claude", "model": "haiku"}))["name"].as_str().unwrap().to_string();
    h.ok("session.spawn", json!({"session": terminal}));
    // Claude Code's own first screen takes a moment; its first hook names the conversation. In a
    // repository it has never seen it first asks whether the folder is trusted: this one was
    // made by this run and holds nothing, so the answer is the second line, yes.
    let mut trusted = false;
    let named = h.wait(Duration::from_secs(90), || {
        let screen = h.call("session.screen", json!({"session": terminal})).map(|s| s["text"].as_str().unwrap_or_default().to_string()).unwrap_or_default();
        // The mark is on the line that Enter would take: move it until it is on yes.
        if let Some(marked) = screen.lines().find(|line| line.contains('❯')).filter(|_| !trusted && screen.contains("I trust this folder")) {
            trusted = marked.contains("Yes");
            let _ = h.call("session.input", json!({"session": terminal, "data": if trusted { "\r" } else { "\u{1b}[B" }}));
            std::thread::sleep(Duration::from_millis(500));
        }
        h.session(&terminal)["provider_ref"].is_string()
    });
    h.check("the terminal's agent started", named);
    if !named {
        println!("        {}\n        its screen:\n{}", h.session(&terminal), h.call("session.scrollback", json!({"session": terminal})).map(|s| s["text"].as_str().unwrap_or_default().to_string()).unwrap_or_else(|e| e));
        return;
    }
    std::thread::sleep(Duration::from_secs(2));
    h.ok("chat.send", json!({"session": terminal, "text": SAID_IN_TERMINAL, "client_id": "chat-job-1"}));
    let answered = h.wait(Duration::from_secs(120), || {
        h.call("session.transcript", json!({"session": terminal})).is_ok_and(|t| t["messages"].as_array().is_some_and(|m| m.iter().any(|m| m["role"] == "assistant" && m.to_string().contains("terminal says hi"))))
    });
    h.check("it answered in its terminal", answered);
    if !answered {
        println!("        its screen:\n{}", h.call("session.screen", json!({"session": terminal})).map(|s| s["text"].as_str().unwrap_or_default().to_string()).unwrap_or_default());
    }
    let refused = h.call("chat.write", json!({"session": terminal, "text": "hello"}));
    h.check("while it runs there it is not written to as a chat", refused.is_err_and(|e| e.contains("chat.in_terminal")));
    h.ok("session.park", json!({"session": terminal}));
    let listed = h.ok("chat.list", json!({}));
    let listed = listed["chats"].as_array().unwrap().iter().find(|c| c["session"] == terminal.as_str()).cloned().unwrap_or_default();
    let read = h.kept(&terminal);
    h.check(&format!("it is listed, and opens on what was said in the terminal ({} events)", read.len()),
        listed["state"] == "asleep" && read.iter().any(|(_, _, e)| matches!(e, Event::User { text, .. } if text == SAID_IN_TERMINAL)) && said(&read).contains("terminal says hi"));
    let mut events = h.engine.subscribe();
    h.ok("chat.write", json!({"session": terminal, "text": "What three words did I ask you to reply with a moment ago? One line."}));
    let (seen, done) = h.listen_from(&mut events, &terminal, Duration::from_secs(240), None, &mut |event| matches!(event, Event::Done { .. } | Event::Ended { .. }));
    h.check("carried on as a chat, it remembers the terminal", done && said(&seen).to_lowercase().contains("terminal says hi"));
    let again = h.kept(&terminal);
    h.check("and nothing of the terminal is read in twice", again.iter().filter(|(_, _, e)| matches!(e, Event::User { text, .. } if text == SAID_IN_TERMINAL)).count() == 1);
}
