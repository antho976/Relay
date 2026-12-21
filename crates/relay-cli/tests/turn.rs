//! `relay turn` as a shell runs it: the built CLI against a real engine behind its socket.

use relay_bus::{Actor, Request};
use relay_core::{engine::{Door, Engine}, socket::SocketServer, store::Store, Instance};
use serde_json::{json, Value};
use std::process::{Command, Output, Stdio};
use std::sync::Arc;
use std::time::{Duration, Instant};

fn ask(e: &Engine, op: &str, payload: Value) -> Value {
    e.dispatch(Request::new(Actor::User, op, payload), Door::InProcess).into_result().unwrap_or_else(|error| panic!("{op}: {error:?}"))
}

fn until(what: &str, mut done: impl FnMut() -> bool) {
    let asked = Instant::now();
    while !done() {
        assert!(asked.elapsed() < Duration::from_secs(20), "{what}");
        std::thread::sleep(Duration::from_millis(20));
    }
}

/// A script that starts an editor and ends (game-test's `Tools/restart.sh`) gave the turn back at
/// once, and the next editor started beside the first.
#[tokio::test(flavor = "multi_thread", worker_threads = 4)]
async fn a_turn_lasts_as_long_as_the_editor_its_command_left_running() {
    let root = tempfile::tempdir().unwrap();
    let base = std::fs::canonicalize(root.path()).unwrap();
    let (repo, run) = (base.join("ws/app"), base.join("run"));
    std::fs::create_dir_all(&repo).unwrap();
    std::fs::create_dir(&run).unwrap();
    std::fs::set_permissions(&run, std::os::unix::fs::PermissionsExt::from_mode(0o700)).unwrap();
    for args in [&["init", "-q", "-b", "main"][..], &["-c", "user.name=T", "-c", "user.email=t@example.test", "commit", "-q", "--allow-empty", "-m", "init"]] {
        assert!(Command::new("git").args(args).current_dir(&repo).status().unwrap().success());
    }
    let e = Engine::new(Instance::Test, Store::open(&root.path().join("store.db"), false).unwrap());
    let _server = SocketServer::start_in(e.clone(), run.join("relay-v4")).await.unwrap();
    relay_core::turns::spawn_worker(&e);
    ask(&e, "workspace.create", json!({"path": base.join("ws")}));
    ask(&e, "project.add", json!({"workspace_id": 1, "path": repo}));
    let made = ask(&e, "session.create", json!({"project_id": 1, "provider": "claude", "role": "builder"}));
    let name = made["name"].as_str().unwrap().to_string();
    let token: String = e.store.lock().query_row("SELECT token FROM sessions WHERE name=?1", [&name], |r| r.get(0)).unwrap();
    let turn = move |args: &[&str]| -> Output {
        Command::new(env!("CARGO_BIN_EXE_relay")).args(["--instance", "test", "turn", "--memory", "0.01", "--kind", "unreal", "--at-once", "1"]).args(args)
            .env("XDG_RUNTIME_DIR", &run).env("RELAY_SESSION", &name).env("RELAY_TOKEN", &token).stdin(Stdio::null()).output().unwrap()
    };
    tokio::task::spawn_blocking(move || {
        let turns = |e: &Arc<Engine>| ask(e, "machine.turns", json!({}))["turns"].as_array().unwrap().clone();
        // Detached as an editor is: out of the shell's session and group, its output elsewhere.
        let out = turn(&["--", "sh", "-c", "setsid -f sleep 30 >/dev/null 2>&1 </dev/null; exit 3"]);
        assert_eq!(out.status.code(), Some(3), "the command's own code: {}", String::from_utf8_lossy(&out.stderr));
        let said = String::from_utf8_lossy(&out.stderr).into_owned();
        assert!(said.contains("left sleep (pid "), "{said}");
        let pid: i32 = said.split("(pid ").nth(1).unwrap().split(')').next().unwrap().parse().unwrap();
        let held = turns(&e);
        assert_eq!((held.len(), &held[0]["state"]), (1, &json!("running")), "{held:?}");
        // The next one waits for it, and starts once it is closed.
        let waits = std::thread::spawn({ let turn = turn.clone(); move || turn(&["--", "true"]) });
        until("the second stands in line", || turns(&e).len() == 2);
        std::thread::sleep(Duration::from_millis(300));
        assert!(!waits.is_finished(), "it went beside the editor");
        assert!(Command::new("kill").arg(pid.to_string()).status().unwrap().success());
        assert!(waits.join().unwrap().status.success());
        until("both gave their turns back", || turns(&e).is_empty());
        // A build daemon that stays for the next build is not what the turn was for.
        let out = turn(&["--", "bash", "-c", "setsid bash -c 'exec -a sccache sleep 5' >/dev/null 2>&1 </dev/null & exit 0"]);
        assert!(out.status.success() && !String::from_utf8_lossy(&out.stderr).contains("left"), "{}", String::from_utf8_lossy(&out.stderr));
        until("its turn went back", || turns(&e).is_empty());
    }).await.unwrap();
}
