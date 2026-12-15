//! What the other sessions hear when one pushes to a shared branch (D172).

mod common;

use common::{call_as as call, committed_repo, engine_with_project, ok_as as ok, refused};
use relay_bus::Actor;
use serde_json::{json, Value};
use std::path::Path;
use std::process::Command;

fn git(at: &Path, args: &[&str]) -> String {
    let out = Command::new("git").args(args).current_dir(at).output().unwrap();
    assert!(out.status.success(), "git {args:?}: {}", String::from_utf8_lossy(&out.stderr));
    String::from_utf8_lossy(&out.stdout).trim().to_string()
}

#[test]
fn a_push_is_told_to_everyone_and_first_to_whoever_holds_its_files() {
    let root = tempfile::tempdir().unwrap();
    let base = std::fs::canonicalize(root.path()).unwrap();
    let (ws, repo) = (base.join("ws"), base.join("ws/app"));
    committed_repo(&repo, &[("src/a.rs", "1\n"), ("docs/x.md", "1\n"), ("docsy.md", "1\n")]);
    let e = engine_with_project(&base, &ws, &repo);
    let made = || ok(&e, Actor::User, "session.create", json!({"project_id": 1, "provider": "claude", "role": "builder"}));
    let (me, holder, other) = (made(), made(), made());
    let name = |s: &Value| s["name"].as_str().unwrap().to_string();
    let (me_name, holder, other) = (name(&me), name(&holder), name(&other));
    ok(&e, Actor::agent(&holder), "session.claim", json!({"paths": ["docs"]}));
    ok(&e, Actor::agent(&other), "session.claim", json!({"paths": ["src/b.rs"]}));

    let at = Path::new(me["worktree"].as_str().unwrap()).to_path_buf();
    let from = git(&at, &["rev-parse", "HEAD"]);
    std::fs::write(at.join("docs/x.md"), "2\n").unwrap();
    std::fs::write(at.join("docsy.md"), "2\n").unwrap();
    git(&at, &["-c", "user.name=T", "-c", "user.email=t@example.test", "-c", "core.hooksPath=/dev/null", "commit", "-qam", "The second page"]);
    let to = git(&at, &["rev-parse", "HEAD"]);
    let landed = |who: &str, from: &str| call(&e, Actor::agent(who), "git.landed", json!({"worktree": at, "branch": "dev", "from": from, "to": to}));

    assert_eq!(refused(landed(&other, &from)).code, "actor.scope", "only whose checkout it is says what left it");
    assert_eq!(refused(landed(&me_name, "--output=x")).code, "git.commit", "never an option to git");

    let told = landed(&me_name, &from).into_result().unwrap();
    let mut everyone = vec![holder.clone(), other.clone()];
    everyone.sort();
    assert_eq!((&told["told"], &told["touching"]), (&json!(everyone), &json!([holder])));
    let mail = |who: &str| ok(&e, Actor::agent(who), "mailbox.list", json!({"unread_only": true}))["messages"][0].clone();
    let (first, second) = (mail(&holder), mail(&other));
    assert_eq!((&first["priority"], &second["priority"]), (&json!(true), &json!(false)));
    let words = first["text"].as_str().unwrap();
    assert!(words.contains("The second page") && words.contains("files you hold: docs/x.md.") && words.contains("origin/dev"), "{words}");
    assert!(second["text"].as_str().unwrap().contains("None of the files you hold"), "{second}");
}
