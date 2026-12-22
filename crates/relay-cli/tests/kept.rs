//! What Claude Code's hook answers in the project's own folder, end to end: the built CLI, a real
//! engine behind its socket, a folder with files of the person's that git does not have.

use relay_bus::{Actor, Request};
use relay_core::{engine::{Door, Engine}, socket::SocketServer, store::Store, Instance};
use serde_json::{json, Value};
use std::io::Write;
use std::path::{Path, PathBuf};
use std::process::{Command, Output, Stdio};
use std::sync::Arc;
use std::time::Duration;

fn ask(e: &Engine, op: &str, payload: Value) -> Value {
    e.dispatch(Request::new(Actor::User, op, payload), Door::InProcess).into_result().unwrap_or_else(|error| panic!("{op}: {error:?}"))
}

struct Chat { name: String, token: String, at: PathBuf, base: PathBuf }

impl Chat {
    fn relay(&self, args: &[&str], input: &str) -> std::process::Child {
        let mut child = Command::new(env!("CARGO_BIN_EXE_relay")).args(["--instance", "test"]).args(args).current_dir(&self.at)
            .env("XDG_RUNTIME_DIR", self.base.join("run")).env("HOME", self.base.join("home")).env("TMPDIR", self.base.join("tmp"))
            .env("RELAY_SESSION", &self.name).env("RELAY_TOKEN", &self.token).env("RELAY_WORKTREE", &self.at).env("RELAY_STORE", self.base.join("store/relay.db"))
            .env("RELAY_SANDBOXED", "1").env("RELAY_HOLD_WAIT", "20").env_remove("RELAY_WRITABLE")
            .stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::piped()).spawn().unwrap();
        child.stdin.take().unwrap().write_all(input.as_bytes()).unwrap();
        child
    }
    fn hook(&self, command: &str) -> std::process::Child {
        self.relay(&["hook", "claude-pre-tool"], &json!({"tool_name": "Bash", "cwd": self.at, "tool_input": {"command": command}}).to_string())
    }
}

/// `allow`, `ask`, or what else it said.
fn decision(out: Output) -> String {
    let said: Value = serde_json::from_slice(&out.stdout).unwrap_or_default();
    said["hookSpecificOutput"]["permissionDecision"].as_str().map_or_else(|| format!("{:?} {}", out.status.code(), String::from_utf8_lossy(&out.stderr)), str::to_string)
}

fn hold(e: &Arc<Engine>) -> i64 {
    for _ in 0..500 {
        if let Some(id) = ask(e, "guardrail.holds.list", json!({}))["holds"][0]["id"].as_i64() {
            return id;
        }
        std::thread::sleep(Duration::from_millis(20));
    }
    panic!("nothing was held");
}

#[tokio::test(flavor = "multi_thread", worker_threads = 4)]
async fn a_call_runs_once_its_files_are_kept_and_the_rest_is_one_card() {
    let root = tempfile::tempdir().unwrap();
    let base = std::fs::canonicalize(root.path()).unwrap();
    let repo = base.join("ws/game");
    for dir in ["run", "home", "tmp", "store", "ws/game/Saved"] {
        std::fs::create_dir_all(base.join(dir)).unwrap();
    }
    std::fs::set_permissions(base.join("run"), std::os::unix::fs::PermissionsExt::from_mode(0o700)).unwrap();
    std::fs::write(repo.join(".gitignore"), "Saved/\n").unwrap();
    for args in [&["init", "-q", "-b", "main"][..], &["add", "-A"], &["-c", "user.name=T", "-c", "user.email=t@t", "commit", "-qm", "one"]] {
        assert!(Command::new("git").args(args).current_dir(&repo).status().unwrap().success());
    }
    let long: String = (0..300).map(|n| format!("line {n}\n")).collect();
    std::fs::write(repo.join("Saved/poses.csv"), &long).unwrap();
    let engine = Engine::new(Instance::Test, Store::open(&base.join("store/relay.db"), true).unwrap());
    let _server = SocketServer::start_in(engine.clone(), base.join("run/relay-v4")).await.unwrap();
    ask(&engine, "workspace.create", json!({"path": base.join("ws")}));
    ask(&engine, "project.add", json!({"workspace_id": 1, "path": repo}));
    let made = ask(&engine, "session.create", json!({"project_id": 1, "provider": "claude", "role": "builder", "worktree": "primary"}));
    let name = made["name"].as_str().unwrap().to_string();
    let token = engine.store.lock().query_row("SELECT token FROM sessions WHERE name=?1", [&name], |r| r.get(0)).unwrap();
    let chat = Chat { name, token, at: repo.clone(), base: base.clone() };
    let held = |e: &Arc<Engine>| ask(e, "guardrail.holds.list", json!({}))["holds"].as_array().unwrap().len();
    let read = |path: &Path| std::fs::read_to_string(path).unwrap();

    // A file git ignores, written over whole and then deleted with its folder: allowed at once.
    for command in ["cat > Saved/poses.csv <<'E'\nx\nE", "cd Saved && rm -rf ../Saved/poses.csv", "rm -rf Saved"] {
        assert_eq!(decision(chat.hook(command).wait_with_output().unwrap()), "allow", "{command}");
        assert_eq!(held(&engine), 0, "{command}");
    }
    std::fs::remove_dir_all(repo.join("Saved")).unwrap();
    let listed = chat.relay(&["undo", "--copies"], "").wait_with_output().unwrap();
    let listed = String::from_utf8(listed.stdout).unwrap();
    assert!(listed.starts_with("  1  ") && listed.contains("Saved/poses.csv"), "{listed}");
    let back = chat.relay(&["undo", "--restore", "1"], "").wait_with_output().unwrap();
    assert!(back.status.success(), "{back:?}");
    assert_eq!(read(&repo.join("Saved/poses.csv")), long);

    // What no yes lets through is refused with no card.
    let said = decision(chat.hook("rm -rf .").wait_with_output().unwrap());
    assert!(said.contains("Some(2)") && held(&engine) == 0, "{said}");
    // What asks is one card, and its yes is all it takes, a large rewrite in the same line too.
    let waiting = chat.hook("echo x > Saved/poses.csv; git reset --hard HEAD~1; rm -rf Saved/$NAME");
    let id = hold(&engine);
    ask(&engine, "guardrail.confirm", json!({"hold_id": id}));
    assert_eq!(decision(waiting.wait_with_output().unwrap()), "allow");
    assert_eq!(held(&engine), 0);
    // Not answered, or no: it does not run.
    let waiting = chat.hook("git reset --hard HEAD~1");
    let id = hold(&engine);
    ask(&engine, "guardrail.reject", json!({"hold_id": id, "reason": "keep it"}));
    let said = decision(waiting.wait_with_output().unwrap());
    assert!(said.contains("Some(2)") && said.contains("keep it"), "{said}");
}
