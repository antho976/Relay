//! Learns one test program without cargo: `learn <program> <package folder> <package~target> <where to keep it>`.
use relay_coding::{change, learned::Learned, program::Program, trace};
use std::sync::{atomic::{AtomicUsize, Ordering}, Mutex};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let root = std::env::current_dir().unwrap();
    let program = Program::read(std::path::Path::new(&a[1]), &root).unwrap();
    let names: Vec<String> = String::from_utf8_lossy(&std::process::Command::new(&a[1]).args(["--list", "--format", "terse"]).output().unwrap().stdout).lines().filter_map(|l| l.strip_suffix(": test")).map(str::to_owned).collect();
    let (next, done) = (AtomicUsize::new(0), Mutex::new(Vec::new()));
    std::thread::scope(|s| for _ in 0..10 { s.spawn(|| loop {
        let n = next.fetch_add(1, Ordering::Relaxed);
        let Some(name) = names.get(n) else { return };
        let mut c = std::process::Command::new(&a[1]); c.args(["--exact", name]).current_dir(root.join(&a[2])).env("CARGO_MANIFEST_DIR", root.join(&a[2]));
        for (k, _) in std::env::vars() { if k.starts_with("CLAUDE") || k.starts_with("GIT_") { c.env_remove(k); } }
        let (_, _, ran) = trace::run(&mut c, &program).unwrap();
        done.lock().unwrap().push((name.clone(), ran));
    }); });
    let done = done.into_inner().unwrap();
    let held = change::keep(&root, &program.files);
    let (p, t) = a[3].split_once('~').unwrap();
    Learned::of(&program, &done, held).save(&Learned::place(std::path::Path::new(&a[4]), p, if t == "unit" { "" } else { t })).unwrap();
}
