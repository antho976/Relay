//! Does a past chat come back when it is asked for in other words? `bench/past/questions.json`
//! holds questions as an agent would put them and the commit that answers each; this repository's
//! own history stands in for the past chats: a commit's message is what a turn came to. Prints how
//! often the right one is first, among three and among five, what an answer costs to read, and how
//! long a search takes. Offline, no model:
//!
//! `cargo run --release -p relay-core --example past_bench [-- <questions.json>]`
//!
//! With `log <file.jsonl>`, it reads one of Claude Code's own logs as the engine's start does and
//! prints the turns it makes of it, their size and how long that took.

use relay_bus::ops::past::SearchOut;
use relay_bus::types::Session;
use relay_chat::past::Turn;
use relay_core::past::{Store, Taken};
use std::process::Command;
use std::time::Instant;

/// The turns of a log, as they are kept.
fn log(path: &str) {
    let (mut turns, mut ended) = (relay_chat::past::Turns::of("/home/user/relay"), Vec::new());
    let began = Instant::now();
    relay_core::chat::each_logged(path.as_ref(), 0, None, |begins, _, at, event| ended.extend(turns.apply(begins as i64, at, &event))).expect("the log");
    ended.extend(turns.end());
    let ms = began.elapsed().as_secs_f64() * 1000.0;
    for turn in &ended {
        println!("{turn:#?}");
    }
    let held: usize = ended.iter().map(|turn| turn.asked.len() + turn.said.len() + turn.along.len() + [&turn.files, &turn.commits, &turn.failed, &turn.ran].iter().flat_map(|all| all.iter()).map(String::len).sum::<usize>()).sum();
    println!("{} turns, {held} bytes kept of {} in {ms:.0} ms", ended.len(), std::fs::metadata(path).map_or(0, |meta| meta.len()));
}

fn main() {
    if let (Some("log"), Some(path)) = (std::env::args().nth(1).as_deref(), std::env::args().nth(2)) {
        return log(&path);
    }
    let path = std::env::args().nth(1).unwrap_or_else(|| "bench/past/questions.json".into());
    let asked: Vec<serde_json::Value> = serde_json::from_str(&std::fs::read_to_string(&path).expect("the questions")).expect("JSON");
    // The history as it was when the questions were written, so readings compare.
    let log = Command::new("git").args(["log", "--no-merges", "--name-only", "--format=%x00%h%x01%cI%x01%s%x01%b%x01", "e8b2bbbe"]).output().expect("git").stdout;
    let log = String::from_utf8_lossy(&log);
    let session: Session = serde_json::from_value(serde_json::json!({
        "id": 1, "name": "calm-otter", "project_id": 1, "provider": "claude", "role": "builder", "branch": "main", "worktree": "/x",
        "bus_writes": false, "allow_ui": false, "use_api_key": false, "state": "closed", "created_at": "", "updated_at": "",
    })).expect("a session");
    let file = std::env::temp_dir().join(format!("past-bench-{}.db", std::process::id()));
    let store = Store::open(&file).unwrap();
    let (mut turns, mut shas) = (Vec::new(), Vec::new());
    for (n, commit) in log.split('\0').skip(1).enumerate() {
        let parts: Vec<&str> = commit.splitn(5, '\x01').collect();
        let [sha, at, subject, body, files] = parts[..] else { continue };
        shas.push(sha.to_string());
        turns.push(Turn {
            at: format!("{at}#{n}"), said: relay_chat::cut(body.trim(), 4000).0, commits: vec![format!("{sha} {subject}")],
            files: files.lines().filter(|file| !file.is_empty()).take(40).map(str::to_string).collect(), ..Turn::default()
        });
    }
    let began = Instant::now();
    store.keep(&session, "", &turns, Taken::default()).unwrap();
    let kept = began.elapsed().as_secs_f64() * 1000.0;
    let mut wal = file.clone().into_os_string();
    wal.push("-wal");
    let bytes = [file.as_os_str(), &wal].iter().filter_map(|path| std::fs::metadata(path).ok()).map(|meta| meta.len()).max().unwrap_or(0);
    println!("{} turns kept in {kept:.0} ms, {:.1} MB on disk", turns.len(), bytes as f64 / 1e6);

    let (mut first, mut three, mut five, mut chars, mut ms) = (0, 0, 0, 0, Vec::new());
    let mut shares = (Vec::new(), Vec::new());
    for one in &asked {
        let (question, commit) = (one["q"].as_str().unwrap(), one["commit"].as_str().unwrap());
        let began = Instant::now();
        let found = store.find(question, Some(1), true, 5).unwrap();
        let hits = store.hits(&found, question).unwrap();
        ms.push(began.elapsed().as_secs_f64() * 1000.0);
        let at = hits.iter().position(|hit| hit.commits.iter().any(|known| known.starts_with(&commit[..7])));
        first += usize::from(at == Some(0));
        three += usize::from(at.is_some_and(|at| at < 3));
        five += usize::from(at.is_some());
        for (n, found) in found.iter().enumerate() {
            if Some(n) == at { shares.0.push((found.share, found.score)) } else { shares.1.push((found.share, found.score)) }
        }
        if at != Some(0) {
            println!("  {} {question}\n      first: {}", at.map_or("missed".into(), |at| format!("#{}", at + 1)), hits.first().map_or("nothing", |hit| hit.commits[0].as_str()));
        }
        chars += relay_core::past::words("past.search", &serde_json::to_value(SearchOut { hits, kept: turns.len() as i64 }).unwrap()).unwrap().len();
    }
    ms.sort_by(f64::total_cmp);
    let n = asked.len();
    println!("{n} questions: right one first {first}, in three {three}, in five {five}");
    println!("an answer: {} characters on average, about {} tokens; a search: {:.1} ms at the median, {:.1} at most", chars / n, chars / n / 4, ms[n / 2], ms[n - 1]);
    let middle = |of: &mut Vec<(f64, f64)>| { of.sort_by(|a, b| a.0.total_cmp(&b.0)); (of[of.len() / 10], of[of.len() / 2], of[of.len() * 9 / 10]) };
    drop(store);
    for end in ["", "-wal", "-shm"] {
        let _ = std::fs::remove_file(format!("{}{end}", file.display()));
    }
    println!("share and score, at 10, 50 and 90%: right {:.2?}, wrong {:.2?}", middle(&mut shares.0), middle(&mut shares.1));
}
