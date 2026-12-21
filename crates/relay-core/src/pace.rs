//! How long a command usually takes here, and a word when one runs far past it.
//!
//! A build once hung at linking for 16 minutes with two more waiting behind it, and nobody knew:
//! the agent waits inside its call, and the window shows a command that runs, as it should. So each
//! finished call of a chat leaves its length under its name and project ("cargo test", "build.sh"),
//! and one that passes three times its usual length, and five minutes, is said once: a line in the
//! chat, its status line, and a notification. A background run is held to the time it was expected
//! to take, or to its own history, and its session is told too, since it can look and stop it.
//!
//! - **Fewer than three earlier runs say nothing.** The usual length is the median of the last
//!   [`KEPT`], so one slow day does not move it. Failures are not counted: they end early.
//! - **Waiting is not running.** A call on hold for its turn on the machine, or waiting for the
//!   person's yes, is counted from when that ends. A command that waits on purpose (`sleep`, a watch)
//!   is never held to anything.
//! - **Nothing polls.** The worker sleeps until the first of the running calls could be late, which
//!   is five minutes at least; nearly every call has ended by then, and the agent is told nothing.
//!
//! The lengths are in `chats.db` (`pace`), read once for a project when its first call runs.

use crate::chat;
use crate::engine::{Engine, IntoBus};
use crate::shell::{self, Word};
use relay_bus::types::Id;
use relay_chat::Event;
use serde_json::{json, Value};
use std::collections::HashMap;
use std::sync::{Arc, Mutex, MutexGuard, OnceLock};
use std::time::{Duration, Instant};

/// The lengths kept for a command, newest last, and how many it takes to know its usual one.
const KEPT: usize = 20;
const KNOWN: usize = 3;
/// Late is this many times the usual length, and never before [`LEAST`].
const TIMES: u32 = 3;
const LEAST: Duration = Duration::from_secs(5 * 60);
/// A run is late at this many times what its agent expected.
const TIMES_EXPECTED: u32 = 2;
/// A command nobody has run in this long is forgotten.
pub(crate) const FORGOTTEN_DAYS: i64 = 90;
/// Shorter than this is kept only until the command is known: a quick one stays quick, and most
/// calls are.
const QUICK: Duration = Duration::from_secs(2);

/// A command running now.
#[derive(Debug, Clone)]
struct Running {
    session: Id,
    project: Id,
    /// The call's id, or [`run_id`] of a background run.
    call: String,
    key: String,
    since: Instant,
    /// How long it may run before it is late; `None` while its usual length is not known.
    limit: Option<Duration>,
    /// Its usual length, or what was expected, to be said beside how long it has run.
    usual: Duration,
    expected: bool,
    /// It waits for the person's yes.
    asking: bool,
    told: bool,
}

#[derive(Default)]
struct State {
    running: Vec<Running>,
    /// Each project's lengths in seconds, by command, once read.
    known: HashMap<Id, HashMap<String, Vec<u32>>>,
    /// The worker sleeps with nothing to look at.
    resting: bool,
}

/// The commands running in one engine's chats. Its own lock, never held with another.
#[derive(Default)]
pub struct Pace {
    state: Mutex<State>,
    worker: OnceLock<std::thread::Thread>,
}

fn lock(engine: &Engine) -> MutexGuard<'_, State> {
    engine.chats.pace.state.lock().unwrap_or_else(|poison| poison.into_inner())
}

/// What runs nothing worth timing: a look, a word, a move between folders.
const SMALL: &[&str] = &[
    "cd", "pushd", "popd", "echo", "printf", "export", "set", "unset", "source", ".", "cat", "head", "tail", "less", "grep", "rg", "sed", "awk", "cut", "tr",
    "sort", "uniq", "wc", "tee", "ls", "pwd", "stat", "file", "test", "[", "[[", "true", "false", "mkdir", "rm", "cp", "mv", "ln", "touch", "chmod", "jq", "which",
    "command", "type", "date", "if", "then", "else", "elif", "fi", "for", "while", "do", "done", "case", "esac", "exit", "return", "kill", "ps", "pgrep", "{", "}", "!", ":",
];
/// What waits on purpose: how long says nothing of whether it is stuck.
const WAITS: &[&str] = &["sleep", "wait", "watch", "until", "tail -f", "relay q", "gh run", "gh pr", "inotifywait", "nc"];
/// Run another command, which is the one that counts, after their own options.
const WRAPPERS: &[&str] = &["sudo", "env", "time", "nice", "ionice", "nohup", "timeout", "stdbuf", "setsid", "xvfb-run", "exec", "taskset", "chrt"];
/// Programs whose first word says what they do: `cargo test` and `cargo build` are two commands.
const VERBS: &[&str] = &[
    "cargo", "git", "npm", "pnpm", "yarn", "bun", "deno", "make", "just", "go", "docker", "podman", "gh", "uv", "pip", "gradle", "gradlew", "mvn", "dotnet", "cmake",
    "meson", "ninja", "relay", "relay-art", "flatpak", "systemctl", "pacman", "paru", "poetry",
];

/// The name a call's length is kept under, or `None` for one that is not timed: `cargo test`,
/// `build.sh`, `cargo clippy + cargo test`, `ue_build`.
fn key(name: &str, input: &Value) -> Option<String> {
    if let Some(tool) = name.strip_prefix("mcp__") {
        let (server, tool) = tool.split_once("__")?;
        // Waiting for the person, or for Relay to say something, is what these do.
        if server == "relay" && matches!(tool, "ask" | "wait") {
            return None;
        }
        return Some(match input["action"].as_str() {
            Some(action) if action.len() <= 40 => format!("{tool} {action}"),
            _ => tool.to_string(),
        });
    }
    if name != "Bash" || input["run_in_background"] == true {
        return None;
    }
    of_line(input["command"].as_str()?)
}

/// [`key`] of a command line.
fn of_line(line: &str) -> Option<String> {
    let mut names: Vec<String> = Vec::new();
    for words in shell::commands(line) {
        let Some(name) = of_command(&words) else { continue };
        if WAITS.contains(&name.as_str()) {
            return None;
        }
        if !names.contains(&name) {
            names.push(name);
        }
    }
    names.truncate(3);
    (!names.is_empty()).then(|| relay_chat::cut(&names.join(" + "), 80).0)
}

/// One command's name: its program, or the script a shell or an interpreter runs, with its verb.
fn of_command(words: &[Word]) -> Option<String> {
    let mut words = words.iter().map(|word| word.text.as_str()).peekable();
    let program = loop {
        let word = words.next()?;
        // `RUST_LOG=debug cargo test`.
        if word.split_once('=').is_some_and(|(name, _)| !name.is_empty() && name.chars().all(|c| c.is_ascii_alphanumeric() || c == '_')) {
            continue;
        }
        let name = shell::program(word);
        if WRAPPERS.contains(&name) {
            // Its own options, and a number they take (`timeout 600`, `nice -n 10`).
            while words.peek().is_some_and(|word| word.starts_with('-') || word.starts_with(|c: char| c.is_ascii_digit())) {
                words.next();
            }
            continue;
        }
        // `relay turn … -- command`: the command, whose turn it is.
        if name == "relay" && words.peek() == Some(&"turn") {
            words.by_ref().find(|word| *word == "--")?;
            continue;
        }
        break name;
    };
    if program.is_empty() || SMALL.contains(&program) {
        let follows = program == "tail" && words.any(|word| word.starts_with("-f") || word == "--follow" || word == "-F");
        return follows.then(|| "tail -f".to_string());
    }
    let interpreter = matches!(program, "sh" | "bash" | "zsh" | "fish" | "dash" | "node" | "ruby" | "perl" | "uvx" | "npx") || program.starts_with("python");
    if interpreter {
        let script = words.next()?;
        return match script {
            // Its commands follow, read by themselves.
            _ if script.starts_with("-c") || script.starts_with("-lc") => program.starts_with("python").then(|| program.to_string()),
            "-m" => words.next().map(|module| format!("{program} -m {module}")),
            _ if script.starts_with('-') => Some(program.to_string()),
            _ => Some(shell::program(script).to_string()),
        };
    }
    if VERBS.contains(&program) {
        // `cargo +1.99 test`, `git -C dir push`, `./gradlew :app:test`.
        let mut skip = false;
        let verb = words.find(|word| {
            if std::mem::take(&mut skip) {
                return false;
            }
            skip = matches!(*word, "-C" | "-c" | "--manifest-path" | "-f" | "-p" | "--project");
            !word.starts_with(['-', '+']) && !word.contains('=')
        });
        return Some(match verb { Some(verb) => format!("{program} {verb}"), None => program.to_string() });
    }
    Some(program.to_string())
}

fn median(lengths: &[u32]) -> Option<Duration> {
    if lengths.len() < KNOWN {
        return None;
    }
    let mut sorted = lengths.to_vec();
    sorted.sort_unstable();
    Some(Duration::from_secs(u64::from(sorted[sorted.len() / 2])))
}

fn run_id(run: Id) -> String {
    format!("run:{run}")
}

/// What was just written into the chat of `session`: a call that starts, waits, goes on or ends.
/// Off the chats' file, whose lock its caller let go.
pub(crate) fn heard(engine: &Engine, session: Id, events: &[Event]) {
    for event in events {
        match event {
            Event::Call { id, name, input, .. } => {
                let Some((project, key)) = chat::project_of(engine, session).zip(key(name, input)) else { continue };
                begins(engine, session, project, id.clone(), key, None);
            }
            Event::Output { id, error, .. } => ends(engine, session, id, !error),
            Event::Ask { call, .. } => {
                for running in lock(engine).running.iter_mut().filter(|running| running.session == session && Some(&running.call) == call.as_ref()) {
                    running.asking = true;
                }
            }
            Event::Answered { .. } => {
                for running in lock(engine).running.iter_mut().filter(|running| running.session == session && running.asking) {
                    (running.asking, running.since) = (false, Instant::now());
                }
            }
            // What it ran went with it. A background run is a process of its own.
            Event::Ended { .. } | Event::Done { .. } => lock(engine).running.retain(|running| running.session != session || running.call.starts_with("run:")),
            _ => {}
        }
    }
}

/// The turn on the machine that `session` waited for has come: what it runs starts now.
pub(crate) fn turn_came(engine: &Engine, session: Id) {
    for running in lock(engine).running.iter_mut().filter(|running| running.session == session && !running.told) {
        running.since = Instant::now();
    }
}

/// Background run `run` of `session` started, expected to take `expect` minutes.
pub(crate) fn run_began(engine: &Engine, run: Id, session: Id, command: &str, expect: Option<u32>) {
    let project = engine.read_store("pace", |conn| crate::sessions::by_id(conn, session)).ok().flatten().map(|row| row.session.project_id);
    if let Some((project, key)) = project.zip(of_line(command)) {
        begins(engine, session, project, run_id(run), key, expect.map(|minutes| Duration::from_secs(u64::from(minutes) * 60)));
    }
}

pub(crate) fn run_ended(engine: &Engine, run: Id, session: Id, well: bool) {
    ends(engine, session, &run_id(run), well);
}

fn begins(engine: &Engine, session: Id, project: Id, call: String, key: String, expect: Option<Duration>) {
    if !lock(engine).known.contains_key(&project) {
        let read = chat::with_db(engine, |db| db.pace(project)).unwrap_or_default();
        lock(engine).known.entry(project).or_insert(read);
    }
    let wakes = {
        let mut state = lock(engine);
        let usual = state.known[&project].get(&key).and_then(|lengths| median(lengths));
        let (limit, usual, expected) = match (expect, usual) {
            (Some(expect), _) => (Some(expect * TIMES_EXPECTED), expect, true),
            (None, Some(usual)) => (Some(usual * TIMES), usual, false),
            (None, None) => (None, Duration::ZERO, false),
        };
        let limit = limit.map(|limit| limit.max(LEAST));
        state.running.push(Running { session, project, call, key, since: Instant::now(), limit, usual, expected, asking: false, told: false });
        limit.is_some() && std::mem::take(&mut state.resting)
    };
    if wakes || engine.chats.pace.worker.get().is_none() {
        wake(engine);
    }
}

fn ends(engine: &Engine, session: Id, call: &str, well: bool) {
    let kept = {
        let mut state = lock(engine);
        let Some(at) = state.running.iter().position(|running| running.session == session && running.call == call) else { return };
        let Running { project, key, since, .. } = state.running.swap_remove(at);
        let took = since.elapsed();
        let lengths = state.known.entry(project).or_default().entry(key.clone()).or_default();
        if !well || took < QUICK && lengths.len() >= KNOWN {
            return;
        }
        lengths.push(u32::try_from(took.as_secs()).unwrap_or(u32::MAX));
        let over = lengths.len().saturating_sub(KEPT);
        lengths.drain(..over);
        (project, key, lengths.clone())
    };
    let (project, key, lengths) = kept;
    if let Err(error) = chat::with_db(engine, |db| db.set_pace(project, &key, &lengths)) {
        tracing::debug!(%key, error = %error.message, "a command's length was not kept");
    }
}

/// The calls past their limit at `now`, marked as told; the next moment one could be.
fn late(state: &mut State, now: Instant, held: &dyn Fn(Id) -> bool) -> (Vec<Running>, Option<Instant>) {
    let (mut late, mut next) = (Vec::new(), None::<Instant>);
    for running in state.running.iter_mut().filter(|running| !running.told) {
        let Some(limit) = running.limit else { continue };
        if running.asking || held(running.session) {
            // It waits: counted from now at the earliest.
            running.since = now;
        }
        if now.saturating_duration_since(running.since) >= limit {
            running.told = true;
            late.push(running.clone());
        } else {
            let due = running.since + limit;
            next = Some(next.map_or(due, |next| next.min(due)));
        }
    }
    (late, next)
}

fn wake(engine: &Engine) {
    if let Some(worker) = engine.chats.pace.worker.get() {
        worker.unpark();
        return;
    }
    let Some(weak) = engine.arc().map(|engine| Arc::downgrade(&engine)) else { return };
    let spawned = std::thread::Builder::new().name("pace".into()).spawn(move || {
        crate::background_priority();
        loop {
            let Some(engine) = weak.upgrade() else { return };
            if engine.is_quitting() {
                return;
            }
            let next = look(&engine, Instant::now());
            drop(engine);
            match next {
                // One that starts meanwhile is late in five minutes at the earliest.
                Some(due) => std::thread::park_timeout(due.saturating_duration_since(Instant::now()).min(LEAST)),
                None => std::thread::park(),
            }
        }
    });
    if let Ok(handle) = spawned {
        let _ = engine.chats.pace.worker.set(handle.thread().clone());
    }
}

fn look(engine: &Arc<Engine>, now: Instant) -> Option<Instant> {
    let waiting = engine.turns.waiting();
    let (late, next) = {
        let mut state = lock(engine);
        let (late, next) = late(&mut state, now, &|session| waiting.contains(&session));
        state.resting = next.is_none();
        (late, next)
    };
    for running in late {
        tell(engine, &running, now);
    }
    next
}

/// Say that `running` takes long: once.
fn tell(engine: &Arc<Engine>, running: &Running, now: Instant) {
    let span = |time: Duration| crate::time::span(time.as_secs(), if time.as_secs() < 60 { crate::time::Unit::Second } else { crate::time::Unit::Minute });
    let ran = span(now.saturating_duration_since(running.since));
    let text = if running.expected {
        format!("{} has run {ran} and was expected to take {}", running.key, span(running.usual))
    } else {
        format!("{} has run {ran} and usually takes {}", running.key, span(running.usual))
    };
    let run = running.call.strip_prefix("run:");
    if run.is_none() {
        chat::note(engine, running.session, relay_chat::LATE, &text);
    }
    let told = engine.system_write("chat.late", None, Some(running.project), Some(running.session), json!({"command": running.key}), |tx, now| {
        let mut events = Vec::new();
        let Some(row) = crate::sessions::by_id(tx, running.session)? else { return Ok(((), events)) };
        let title = format!("{} is taking long", running.key);
        tx.execute(
            "INSERT INTO notifications(project_id,category,title,body,link,read,created_at) VALUES (?1,'system',?2,?3,NULL,0,?4)",
            rusqlite::params![running.project, title, format!("{}: {text}.", row.session.name), now],
        ).bus()?;
        events.push(("notify.new".to_string(), json!({"category": "system", "title": title, "project_id": running.project})));
        if let Some(run) = run {
            let text = format!("Relay: {text}. If it is stuck, `relay q machine.run.stop '{{\"run_id\":{run}}}'` ends it.");
            if let Some(message) = crate::handlers::notes::send_system_priority(tx, running.project, &row.session.name, &text, None, now)? {
                events.push(("mailbox.new".into(), serde_json::to_value(message).bus()?));
            }
        }
        Ok(((), events))
    });
    if let Err(error) = told {
        tracing::warn!(session_id = running.session, %error, "could not say that a command takes long");
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn bash(command: &str) -> Option<String> {
        key("Bash", &json!({"command": command}))
    }

    #[test]
    fn a_command_is_known_by_what_it_runs() {
        assert_eq!(bash("cd /w && RUST_LOG=debug cargo +1.99 test -p relay-core -- chat 2>&1 | tail -40").as_deref(), Some("cargo test"));
        assert_eq!(bash("cargo clippy --all-targets -- -D warnings && cargo test").as_deref(), Some("cargo clippy + cargo test"));
        assert_eq!(bash("bash Tools/build.sh Development").as_deref(), Some("build.sh"));
        assert_eq!(bash("relay turn --memory 11 --kind unreal -- bash Tools/build.sh").as_deref(), Some("build.sh"));
        assert_eq!(bash("timeout 600 ./gradlew :app:testDebugUnitTest").as_deref(), Some("gradlew :app:testDebugUnitTest"));
        assert_eq!(bash("python3 -m pytest -q").as_deref(), Some("python3 -m pytest"));
        assert_eq!(bash("bash -lc 'cd x; make film'").as_deref(), Some("make film"));
        assert_eq!(bash("git -C /w push origin dev").as_deref(), Some("git push"));
        assert_eq!(bash("ls -la; cat a.txt | grep b"), None, "nothing worth timing");
        // What waits on purpose is not stuck.
        for waits in ["sleep 900; cargo test", "tail -f log", "relay q machine.run.get '{\"run_id\":7,\"wait_s\":540}'", "gh run watch 7"] {
            assert_eq!(bash(waits), None, "{waits}");
        }
        assert_eq!(key("Bash", &json!({"command": "cargo test", "run_in_background": true})), None, "it answers at once");
        assert_eq!(key("mcp__relay__ue_editor", &json!({"action": "launch"})).as_deref(), Some("ue_editor launch"));
        assert_eq!(key("mcp__relay__ask", &json!({"question": "Which?"})), None);
        assert_eq!(key("Read", &json!({"file_path": "/a"})), None);
    }

    #[test]
    fn late_is_three_times_the_usual_and_five_minutes_and_waiting_does_not_count() {
        assert_eq!(median(&[60, 70]), None, "two runs are not a habit");
        assert_eq!(median(&[60, 3000, 70]), Some(Duration::from_secs(70)));
        let start = Instant::now();
        let running = |session, limit: Option<u64>, asking| Running {
            session, project: 1, call: format!("c{session}"), key: "cargo test".into(), since: start, limit: limit.map(Duration::from_secs),
            usual: Duration::from_secs(120), expected: false, asking, told: false,
        };
        let mut state = State { running: vec![running(1, Some(360), false), running(2, None, false), running(3, Some(360), true), running(4, Some(360), false)], ..State::default() };
        let after = |seconds| start + Duration::from_secs(seconds);
        let held = |session| session == 4;
        let (now, next) = late(&mut state, after(359), &held);
        assert_eq!((now.len(), next), (0, Some(after(360))));
        let (now, next) = late(&mut state, after(360), &held);
        assert_eq!(now.iter().map(|running| running.session).collect::<Vec<_>>(), [1]);
        assert_eq!(next, Some(after(720)), "the ones that waited are counted from now");
        assert!(late(&mut state, after(400), &held).0.is_empty(), "said once");
    }
    /// A run's lengths are kept for the next engine, and one past what was expected is said once: to
    /// the person, and to the session, which can stop it.
    #[test]
    fn a_run_far_past_its_time_is_told_once() {
        use relay_bus::{Actor, Request};
        let dir = tempfile::tempdir().unwrap();
        let repo = dir.path().join("ws/app");
        std::fs::create_dir_all(&repo).unwrap();
        for args in [&["init", "-q", "-b", "main"][..], &["-c", "user.name=T", "-c", "user.email=t@example.test", "commit", "-q", "--allow-empty", "-m", "init"]] {
            assert!(std::process::Command::new("git").args(args).current_dir(&repo).status().unwrap().success());
        }
        let store = dir.path().join("store.db");
        let engine = Engine::new(crate::Instance::Test, crate::store::Store::open(&store, false).unwrap());
        let ask = |op: &str, payload: Value| engine.dispatch(Request::new(Actor::User, op, payload), crate::engine::Door::InProcess).into_result().unwrap_or_else(|error| panic!("{op}: {error:?}"));
        ask("workspace.create", json!({"path": dir.path().join("ws")}));
        ask("project.add", json!({"workspace_id": 1, "path": repo}));
        ask("session.create", json!({"project_id": 1, "provider": "claude", "role": "builder"}));
        let said = || {
            let conn = engine.store.lock();
            let one = |sql: &str| conn.prepare(sql).unwrap().query_map([], |r| r.get::<_, String>(0)).unwrap().map(Result::unwrap).collect::<Vec<_>>();
            (one("SELECT title || ' | ' || body FROM notifications WHERE title LIKE '%taking long'"), one("SELECT text FROM messages WHERE text LIKE 'Relay:%' ORDER BY id"))
        };

        for run in 1..=3 {
            run_began(&engine, run, 1, "bash Tools/build.sh", None);
            assert!(look(&engine, Instant::now() + Duration::from_secs(86_400)).is_none(), "not known yet: held to nothing");
            for running in lock(&engine).running.iter_mut() {
                running.since -= Duration::from_secs(110 + 10 * run as u64);
            }
            run_ended(&engine, run, 1, true);
        }
        assert_eq!(chat::with_db(&engine, |db| db.pace(1)).unwrap()["build.sh"], [120, 130, 140]);
        assert_eq!(said().0.len(), 0);

        run_began(&engine, 4, 1, "bash Tools/build.sh", None);
        let start = Instant::now();
        assert!(look(&engine, start + Duration::from_secs(380)).is_some(), "a slow day is not a stuck build");
        look(&engine, start + Duration::from_secs(16 * 60));
        look(&engine, start + Duration::from_secs(17 * 60));
        let (told, mail) = said();
        assert_eq!((told.len(), mail.len()), (1, 1), "{told:?} {mail:?}");
        assert!(told[0].starts_with("build.sh is taking long | ") && told[0].ends_with(": build.sh has run 16m and usually takes 2m."), "{told:?}");
        assert!(mail[0].contains(r#"relay q machine.run.stop '{"run_id":4}'"#), "{mail:?}");

        // What its agent expected counts before its history does.
        run_ended(&engine, 4, 1, false);
        run_began(&engine, 5, 1, "bash Tools/build.sh", Some(30));
        assert!(look(&engine, start + Duration::from_secs(50 * 60)).is_some());
        look(&engine, start + Duration::from_secs(61 * 60));
        assert!(said().1[1].contains("has run 1h 0m and was expected to take 30m"), "{:?}", said().1);
    }
}
