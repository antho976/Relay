//! Does a past chat come back when it is asked for in other words? `bench/past/questions.json`
//! holds questions as an agent would put them and the commit that answers each, and some nothing here answers; this repository's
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
use relay_core::past::{Among, Found, Store, Taken};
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
    // What a new chat would be handed unasked: the best one, when it holds enough of the words.
    let mut best: Vec<(Found, bool)> = Vec::new();
    for one in &asked {
        let (question, commit) = (one["q"].as_str().unwrap(), one["commit"].as_str().unwrap_or_default());
        let began = Instant::now();
        let found = store.find(Among::Turns, question, Some(1), true, 5).unwrap();
        let hits = store.hits(&found, question).unwrap();
        ms.push(began.elapsed().as_secs_f64() * 1000.0);
        let at = hits.iter().position(|hit| hit.commits.iter().any(|known| !commit.is_empty() && known.starts_with(commit)));
        first += usize::from(at == Some(0));
        three += usize::from(at.is_some_and(|at| at < 3));
        five += usize::from(at.is_some());
        if let Some(found) = found.first() {
            best.push((found.clone(), at == Some(0)));
        }
        if commit.is_empty() {
            continue;
        }
        if at != Some(0) {
            println!("  {} {question}\n      first: {}", at.map_or("missed".into(), |at| format!("#{}", at + 1)), hits.first().map_or("nothing", |hit| hit.commits[0].as_str()));
        }
        chars += relay_core::past::words("past.search", &serde_json::to_value(SearchOut { answers: Vec::new(), hits, kept: turns.len() as i64 }).unwrap()).unwrap().len();
    }
    ms.sort_by(f64::total_cmp);
    let n = asked.iter().filter(|one| one["commit"].is_string()).count();
    println!("{n} questions: right one first {first}, in three {three}, in five {five}");
    println!("an answer: {} characters on average, about {} tokens; a search: {:.1} ms at the median, {:.1} at most", chars / n, chars / n / 4, ms[n / 2], ms[n - 1]);
    drop(store);
    for end in ["", "-wal", "-shm"] {
        let _ = std::fs::remove_file(format!("{}{end}", file.display()));
    }
    let sure = best.iter().filter(|(found, _)| found.sure());
    println!("handed to a new chat unasked: {} of {} questions, {} right", sure.clone().count(), best.len(), sure.filter(|(_, right)| *right).count());
    answers();
}

/// The person's answers handed to new chats: `bench/past/answers.json` holds answers and first
/// messages, each with the answer that bears on it, or none.
fn answers() {
    let kept: serde_json::Value = serde_json::from_str(&std::fs::read_to_string("bench/past/answers.json").expect("the answers")).expect("JSON");
    let store = Store::open_in_memory().unwrap();
    for (n, one) in kept["answers"].as_array().unwrap().iter().enumerate() {
        store.try_answer(n as i64 + 1, one["asked"].as_str().unwrap(), one["said"].as_str().unwrap()).unwrap();
    }
    for near in [1.0, 1.3, 1.6, 1.9] {
        let (mut fits, mut brought, mut other) = (0, 0, 0);
        for one in kept["messages"].as_array().unwrap() {
            let found = store.find(Among::Answers, one["m"].as_str().unwrap(), Some(1), true, 3).unwrap();
            let handed: Vec<i64> = found.iter().filter(|found| found.words >= near).map(|found| found.id - 1).collect();
            let right = one["answer"].as_i64();
            fits += usize::from(right.is_some());
            brought += usize::from(right.is_some_and(|right| handed.contains(&right)));
            other += handed.iter().filter(|id| Some(**id) != right).count();
            if near == 1.6 && (right.is_some_and(|right| !handed.contains(&right)) || handed.iter().any(|id| Some(*id) != right)) {
                println!("  {} -> {handed:?}, wanted {right:?}", one["m"]);
            }
        }
        println!("answers handed to a new chat at {near} words: {brought} of the {fits} that fit, {other} that do not");
    }
}
