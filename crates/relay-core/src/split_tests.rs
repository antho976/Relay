use super::*;

fn part(text: &str, files: &[&str], after: &[u32]) -> Part {
    Part { text: text.into(), brief: "Do it.".into(), files: files.iter().map(|file| file.to_string()).collect(), after: after.to_vec() }
}

fn check(parts: Vec<Part>) -> Result<Vec<Part>, BusError> {
    checked(parts, |raw| Ok(raw.trim_start_matches("./").to_string()))
}

fn sh(dir: &Path, args: &[&str]) -> String {
    let (code, out) = git(dir, args).unwrap();
    assert_eq!(code, 0, "git {args:?}");
    out.trim().to_string()
}

fn commit(dir: &Path, files: &[(&str, &str)]) -> String {
    for (path, text) in files {
        let path = dir.join(path);
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(path, text).unwrap();
    }
    sh(dir, &["add", "-A"]);
    sh(dir, &["commit", "-q", "-m", "work"]);
    sh(dir, &["rev-parse", "HEAD"])
}

fn repo() -> tempfile::TempDir {
    let dir = tempfile::tempdir().unwrap();
    sh(dir.path(), &["init", "-q", "-b", "main"]);
    sh(dir.path(), &["config", "user.name", "T"]);
    sh(dir.path(), &["config", "user.email", "t@example.com"]);
    dir
}

#[test]
fn parts_that_run_at_once_share_no_file() {
    let refused = check(vec![part("a", &["src/a.rs", "src/ui"], &[]), part("b", &["src/ui/page.rs"], &[]), part("c", &["./src/a.rs"], &[2])]).unwrap_err();
    assert_eq!(refused.code, "chat.split_shares");
    assert!(refused.message.contains("src/ui (parts 1 and 2)") && refused.message.contains("src/a.rs (parts 1 and 3)"), "{}", refused.message);
    // One that comes after another, through a third too, starts from its work: it may have its files.
    let parts = check(vec![part("a", &["src/a.rs"], &[]), part("b", &["src/b.rs"], &[1]), part("c", &["src/a.rs", "src/c.rs"], &[2, 2])]).unwrap();
    assert_eq!(parts[2].after, [2]);
    // A name that only begins like a folder's is not in it.
    assert!(check(vec![part("a", &["src/ui"], &[]), part("b", &["src/ui.rs"], &[])]).is_ok());
    for bad in [
        vec![part("alone", &["a"], &[])],
        (0..9).map(|n| part("many", &[&format!("f{n}")], &[])).collect(),
        vec![part("a", &["a"], &[2]), part("b", &["b"], &[])],
        vec![part("a", &["a"], &[]), part("b", &[], &[])],
        vec![part("a", &["a"], &[]), Part { brief: " ".into(), ..part("b", &["b"], &[]) }],
    ] {
        assert_eq!(check(bad).unwrap_err().code, "chat.split");
    }
}

#[test]
fn branches_are_joined_with_no_checkout_touched() {
    let dir = repo();
    let base = commit(dir.path(), &[("a", "1\n"), ("b", "1\n")]);
    let branch = |name: &str, files: &[(&str, &str)]| {
        sh(dir.path(), &["checkout", "-q", "-b", name, &base]);
        commit(dir.path(), files);
        (name.to_string(), format!("Join {name}"))
    };
    let (one, two, clash) = (branch("one", &[("a", "2\n")]), branch("two", &[("b", "2\n")]), branch("clash", &[("a", "3\n")]));
    sh(dir.path(), &["checkout", "-q", "main"]);
    let (joined, left) = join(dir.path(), &base, &[one.clone(), two.clone()]).unwrap();
    assert!(left.is_empty());
    assert_eq!((sh(dir.path(), &["show", &format!("{joined}:a")]), sh(dir.path(), &["show", &format!("{joined}:b")])), ("2".into(), "2".into()));
    assert_eq!((sh(dir.path(), &["status", "--porcelain"]), sh(dir.path(), &["rev-parse", "HEAD"])), (String::new(), base.clone()));
    // Joined again, there is nothing to do; one that conflicts is left out and named.
    assert_eq!(join(dir.path(), &joined, &[one, two]).unwrap().0, joined);
    assert_eq!(join(dir.path(), &joined, &[clash]).unwrap(), (joined.clone(), vec![("clash".to_string(), vec!["a".to_string()])]));
    // A name that is taken is never moved.
    assert_eq!(new_branch(dir.path(), "one", &joined).unwrap(), "one-2");
}

#[test]
fn what_the_person_reads_fits_a_question() {
    let files: Vec<String> = (0..FILES).map(|n| format!("crates/relay-core/src/handlers/{n}é.rs")).collect();
    let long = Part { files, text: "é".repeat(TEXT), ..part("", &[], &[]) };
    let told = proposal(&vec![long; PARTS], &vec!["x".repeat(400); 14], false);
    assert!(told.len() <= 4000 && told.starts_with("1. é"), "{} bytes", told.len());
    let short = proposal(&[part("The store", &["a.rs", "b.rs", "c.rs", "d.rs"], &[]), part("The page", &["p.rs"], &[1])], &[], false);
    assert_eq!(short, "1. The store: a.rs, b.rs, c.rs and 1 more\n2. The page, after 1: p.rs\n\nEach works on a branch of its own, and this chat gets their work joined.");
}

/// A job under way is there after Relay restarts, and a closed chat's is gone for good.
#[test]
fn a_job_outlives_the_engine_that_started_it() {
    let dir = tempfile::tempdir().unwrap();
    let engine = || Engine::new(crate::Instance::Test, crate::Store::open(&dir.path().join("relay.db"), false).unwrap());
    let kept = Job { chat: 7, name: "calm-otter".into(), agreed: true, parts: vec![Piece { state: Stage::Done, ..Piece::default() }, Piece::default()], ..Job::default() };
    put(&engine(), 7, Some(kept));
    let next = engine();
    assert_eq!(under_way(&next, 7), Some(1));
    assert_eq!(unanswered(&next, 7).unwrap_err().code, "chat.split_going");
    put(&next, 7, None);
    // The thread that was moving it on when its chat closed does not bring it back.
    go_on(&next, &Job { chat: 7, agreed: true, ..Job::default() });
    assert_eq!((under_way(&next, 7), under_way(&engine(), 7)), (None, None));
}
