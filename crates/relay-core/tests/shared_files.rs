//! Big files every checkout of a project sees (D175): who put each there, when, from which commit.

mod common;

use common::{call_as as call, committed_repo, engine_with_project, ok_as as ok, refused};
use relay_bus::Actor;
use serde_json::json;
use std::path::{Path, PathBuf};

#[test]
fn a_shared_file_says_whose_it_is_and_only_they_or_the_person_change_it() {
    let root = tempfile::tempdir().unwrap();
    let base = std::fs::canonicalize(root.path()).unwrap();
    let (ws, repo) = (base.join("ws"), base.join("ws/app"));
    committed_repo(&repo, &[("README.md", "hi\n")]);
    let e = engine_with_project(&base, &ws, &repo);
    let made = || ok(&e, Actor::User, "session.create", json!({"project_id": 1, "provider": "claude", "role": "builder"}));
    let (a, b) = (made(), made());
    let (me, peer) = (a["name"].as_str().unwrap().to_string(), b["name"].as_str().unwrap().to_string());
    let at = PathBuf::from(a["worktree"].as_str().unwrap());
    std::fs::write(at.join("Area1.umap"), vec![7u8; 4096]).unwrap();

    let put = |who: &str, payload: serde_json::Value| call(&e, Actor::agent(who), "shared.put", payload);
    let file = put(&me, json!({"project_id": 1, "path": "Area1.umap", "name": "maps/Area1.umap", "note": "built from area1.json"})).into_result().unwrap();
    let head = String::from_utf8(std::process::Command::new("git").args(["rev-parse", "HEAD"]).current_dir(&at).output().unwrap().stdout).unwrap();
    assert_eq!((&file["made_by"], &file["size"], &file["commit"], &file["recorded"]), (&json!(me), &json!(4096), &json!(head.trim()), &json!(true)));
    let shared = repo.join(".relay/shared");
    assert_eq!(std::fs::read(shared.join("maps/Area1.umap")).unwrap().len(), 4096, "every checkout reads it here");

    // Someone else's is not replaced; one's own only when asked to; names stay inside.
    std::fs::write(base.join("other.umap"), b"x").unwrap();
    let theirs = json!({"project_id": 1, "path": base.join("other.umap"), "name": "maps/Area1.umap", "replace": true});
    assert_eq!(refused(put(&peer, theirs)).code, "shared.taken");
    assert_eq!(refused(put(&me, json!({"project_id": 1, "path": "Area1.umap", "name": "maps/Area1.umap"}))).code, "shared.exists");
    assert!(put(&me, json!({"project_id": 1, "path": "Area1.umap", "name": "maps/Area1.umap", "replace": true})).ok);
    for name in ["../x", "/etc/x", ".hidden", "maps/../../x", "maps/"] {
        assert_eq!(refused(put(&me, json!({"project_id": 1, "path": "Area1.umap", "name": name}))).code, "shared.name", "{name}");
    }
    assert_eq!(refused(put(&me, json!({"project_id": 1, "path": "."}))).code, "shared.source");
    assert!(std::fs::read_dir(shared.join("maps")).unwrap().count() == 1, "nothing half copied is left");

    // The folder is in no root a session may write to (this test's project is in the temporary
    // directory, which always is one), so a file gets there with its record or by hand.
    let cfg = relay_core::guardrail::config(&e.store.lock(), Some(1)).unwrap();
    let roots = relay_core::guardrail::write_roots(&cfg, &at);
    assert!(roots.iter().filter(|root| **root != std::env::temp_dir()).all(|root| !shared.starts_with(root)), "{roots:?}");

    // A file put there by hand is listed, with nobody's name on it.
    std::fs::write(shared.join("by-hand.bin"), b"abc").unwrap();
    let list = ok(&e, Actor::agent(&peer), "shared.list", json!({"project_id": 1}));
    assert_eq!(list["dir"], json!(shared));
    let files = list["files"].as_array().unwrap();
    assert_eq!(files.len(), 2, "{list}");
    assert_eq!((&files[0]["name"], &files[0]["recorded"], &files[0]["size"]), (&json!("by-hand.bin"), &json!(false), &json!(3)));
    assert_eq!((&files[1]["made_by"], &files[1]["note"]), (&json!(me), &json!(null)));

    // Removed by whoever put it there, or the person; not by a peer.
    let remove = |actor: Actor| call(&e, actor, "shared.remove", json!({"project_id": 1, "name": "maps/Area1.umap"}));
    assert_eq!(refused(remove(Actor::agent(&peer))).code, "actor.scope");
    assert!(remove(Actor::agent(&me)).ok);
    assert!(!Path::new(&shared.join("maps/Area1.umap")).exists());
    assert!(call(&e, Actor::User, "shared.remove", json!({"project_id": 1, "name": "by-hand.bin"})).ok);
}
