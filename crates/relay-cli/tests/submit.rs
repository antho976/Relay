//! `relay submit` as an agent runs it (D172): the built CLI, a real engine behind its socket, the
//! hooks Relay installs, and a remote two sessions send their work to at the same moment.

use relay_bus::{Actor, Request};
use relay_core::{engine::{Door, Engine}, socket::SocketServer, store::Store, Instance};
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::process::{Command, Output, Stdio};
use std::sync::Arc;

const RELAY: &str = env!("CARGO_BIN_EXE_relay");

fn git(at: &Path, args: &[&str]) -> String {
    let out = Command::new("git").args(args).current_dir(at).output().unwrap();
    assert!(out.status.success(), "git {args:?}: {}", String::from_utf8_lossy(&out.stderr));
    String::from_utf8_lossy(&out.stdout).trim().to_string()
}

fn ask(e: &Engine, actor: Actor, op: &str, payload: Value) -> Value {
    e.dispatch(Request::new(actor, op, payload), Door::InProcess).into_result().unwrap_or_else(|error| panic!("{op}: {error:?}"))
}

struct Agent { name: String, token: String, at: PathBuf, run: PathBuf }

impl Agent {
    fn new(e: &Engine, run: &Path) -> Agent {
        let made = ask(e, Actor::User, "session.create", json!({"project_id": 1, "provider": "claude", "role": "builder"}));
        let name = made["name"].as_str().unwrap().to_string();
        let token = e.store.lock().query_row("SELECT token FROM sessions WHERE name=?1", [&name], |r| r.get(0)).unwrap();
        Agent { name, token, at: made["worktree"].as_str().unwrap().into(), run: run.into() }
    }
    fn commit(&self, file: &str, text: &str) {
        std::fs::write(self.at.join(file), text).unwrap();
        git(&self.at, &["add", "-A"]);
        git(&self.at, &["-c", "core.hooksPath=/dev/null", "commit", "-q", "-m", &format!("Write {file}")]);
    }
    fn submit(&self) -> Command {
        let mut command = Command::new(RELAY);
        command.args(["--instance", "test", "submit", "--memory", "0.01", "dev"]).current_dir(&self.at)
            .env("XDG_RUNTIME_DIR", &self.run).env("RELAY_SESSION", &self.name).env("RELAY_TOKEN", &self.token)
            .stdin(Stdio::null()).stdout(Stdio::piped()).stderr(Stdio::piped());
        command
    }
}

fn said(out: &Output) -> String {
    format!("{}{}", String::from_utf8_lossy(&out.stdout), String::from_utf8_lossy(&out.stderr))
}

#[tokio::test(flavor = "multi_thread", worker_threads = 4)]
async fn two_sessions_submit_at_once_and_both_land_checked() {
    let root = tempfile::tempdir().unwrap();
    let base = std::fs::canonicalize(root.path()).unwrap();
    let (repo, origin, run) = (base.join("ws/app"), base.join("origin.git"), base.join("run"));
    // SAFETY: the only test of this binary, before anything else runs: the hooks must name this build.
    unsafe { std::env::set_var("RELAY_BIN", RELAY) };

    std::fs::create_dir_all(&repo).unwrap();
    git(&base, &["init", "-q", "--bare", "-b", "main", "origin.git"]);
    git(&repo, &["init", "-q", "-b", "main"]);
    for (key, value) in [("user.name", "T"), ("user.email", "t@example.test"), ("commit.gpgsign", "false")] {
        git(&repo, &["config", key, value]);
    }
    std::fs::write(repo.join("one.txt"), "1\n").unwrap();
    git(&repo, &["add", "."]);
    git(&repo, &["commit", "-q", "-m", "init"]);
    git(&repo, &["remote", "add", "origin", origin.to_str().unwrap()]);
    git(&repo, &["push", "-q", "origin", "main"]);

    use std::os::unix::fs::PermissionsExt;
    std::fs::create_dir(&run).unwrap();
    std::fs::set_permissions(&run, std::fs::Permissions::from_mode(0o700)).unwrap();
    let e: Arc<Engine> = Engine::new(Instance::Test, Store::open(&base.join("store/store.db"), false).unwrap());
    ask(&e, Actor::User, "workspace.create", json!({"path": base.join("ws")}));
    ask(&e, Actor::User, "project.add", json!({"workspace_id": 1, "path": repo}));
    // The check refuses one thing, and leaves a line for each time it ran and on what.
    let log = base.join("checks");
    ask(&e, Actor::User, "project.update", json!({"project_id": 1, "build_cmd": format!("git rev-parse HEAD >> '{}'; sleep 0.3; ! test -e broken.txt", log.display())}));
    let _server = SocketServer::start_in(e.clone(), run.join("relay-v4")).await.unwrap();
    relay_core::turns::spawn_worker(&e);
    let (a, b) = (Agent::new(&e, &run), Agent::new(&e, &run));
    ask(&e, Actor::agent(&b.name), "session.claim", json!({"paths": ["two.txt"]}));

    tokio::task::spawn_blocking(move || {
        a.commit("two.txt", "2\n");
        b.commit("three.txt", "3\n");
        let (first, second) = (a.submit().spawn().unwrap(), b.submit().spawn().unwrap());
        for out in [first.wait_with_output().unwrap(), second.wait_with_output().unwrap()] {
            assert!(out.status.success() && said(&out).contains("pushed"), "{}", said(&out));
        }
        let dev = git(&origin, &["log", "--format=%s", "dev"]);
        assert!(dev.contains("Write two.txt") && dev.contains("Write three.txt"), "{dev}");
        // In line, each was checked once, and the last check was of what dev is.
        let checks = std::fs::read_to_string(&log).unwrap();
        assert_eq!((checks.lines().count(), checks.lines().last().unwrap()), (2, git(&origin, &["rev-parse", "dev"]).as_str()));
        let mail = ask(&e, Actor::agent(&b.name), "mailbox.list", json!({"unread_only": true}));
        assert!(mail.to_string().contains("files you hold: two.txt"), "{mail}");

        // A check that fails lands nothing and says what it said.
        a.commit("broken.txt", "x\n");
        let before = git(&origin, &["rev-parse", "dev"]);
        let out = a.submit().output().unwrap();
        assert!(!out.status.success() && said(&out).contains("push refused") && said(&out).contains("not pushed"), "{}", said(&out));
        assert_eq!(git(&origin, &["rev-parse", "dev"]), before);
        relay_core::turns::look(&e);
        let turns = ask(&e, Actor::User, "machine.turns", json!({}));
        assert_eq!((&turns["turns"], &turns["ended"]), (&json!([]), &json!([])), "a turn ends with its process, and none was lost");
        assert_eq!(git(&b.at, &["status", "--porcelain"]), "");

        // A background run whose turn Relay refuses never starts: it ends, and is not left waiting.
        let mut asked = Command::new(RELAY);
        asked.args(["--instance", "test", "turn", "--background", "--memory", "1000000", "--for", "too much", "--", "true"]).current_dir(&a.at)
            .env("XDG_RUNTIME_DIR", &a.run).env("RELAY_SESSION", &a.name).env("RELAY_TOKEN", &a.token).stdin(Stdio::null());
        let out = asked.output().unwrap();
        assert!(out.status.success(), "{}", said(&out));
        let run = ask(&e, Actor::agent(&a.name), "machine.run.get", json!({"run_id": 1, "wait_s": 10}));
        assert_eq!((run["state"].as_str(), run["what"].as_str()), (Some("ended"), Some("too much")), "{run}");
    }).await.unwrap();
}
