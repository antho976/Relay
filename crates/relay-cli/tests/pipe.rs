//! `relay … | head`: a reader that has had enough is no fault of the command's.

use relay_core::{engine::Engine, socket::SocketServer, store::Store, Instance};
use std::os::unix::fs::PermissionsExt;
use std::process::{Command, Stdio};

/// The exit code and stderr of the built CLI when nobody reads its output.
fn unread(run: &std::path::Path, args: &[&str]) -> (Option<i32>, String) {
    let mut child = Command::new(env!("CARGO_BIN_EXE_relay")).args(["--instance", "test"]).args(args)
        .env("XDG_RUNTIME_DIR", run).env("RELAY_SESSION", "ghost").env("RELAY_TOKEN", "tok-ghost")
        .stdin(Stdio::null()).stdout(Stdio::piped()).stderr(Stdio::piped()).spawn().unwrap();
    drop(child.stdout.take());
    let out = child.wait_with_output().unwrap();
    (out.status.code(), String::from_utf8_lossy(&out.stderr).into_owned())
}

/// It panicked on stderr, four lines of an agent's context, or said "Broken pipe" with the exit
/// code of an engine that is not there. It ends as any program in a pipe does: 128 + SIGPIPE.
#[tokio::test(flavor = "multi_thread", worker_threads = 2)]
async fn a_reader_that_leaves_ends_the_command_without_a_word() {
    let root = tempfile::tempdir().unwrap();
    std::fs::set_permissions(root.path(), std::fs::Permissions::from_mode(0o700)).unwrap();
    let engine = Engine::new(Instance::Test, Store::open_memory().unwrap());
    engine.store.lock().execute_batch(
        "INSERT INTO workspaces(id, path, name, created_at, updated_at) VALUES (1, '/ws', 'ws', 'now', 'now');
         INSERT INTO projects(id, workspace_id, path, name, created_at, updated_at) VALUES (1, 1, '/ws/one', 'one', 'now', 'now');
         INSERT INTO sessions(name, project_id, provider, role, state, token, created_at, updated_at) VALUES
           ('ghost', 1, 'claude', 'builder', 'running', 'tok-ghost', 'now', 'now');",
    ).unwrap();
    let _server = SocketServer::start_in(engine, root.path().join("relay-v4")).await.unwrap();
    for args in [&["schema"][..], &["ops", "--mine"], &["ping"], &["q", "bus.ops"], &["cmd", "bus.ping"]] {
        assert_eq!(unread(root.path(), args), (Some(141), String::new()), "relay {}", args.join(" "));
    }
}
