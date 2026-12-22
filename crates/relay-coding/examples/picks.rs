//! What `relay test` would run for a change to each function, against which tests really run it,
//! as told by marks put in the source (probe.rs): `picks <maps> <probe.tsv> <truth folder> <every nth>`.
//! `<maps>` holds what `relay test --all` learned here (`~/.cache/relay/tests/…/relay-core~*.json`
//! and `relay-cli~*.json`), of the same commit the marks were put in. How it is run: docs/CODING.md.
use relay_coding::{learned::Learned, reach::{Change, Package, Pick, Target, Workspace}};
use std::collections::{BTreeMap, BTreeSet};
fn main() {
    let args: Vec<String> = std::env::args().collect();
    let run = |args: &[&str]| String::from_utf8_lossy(&std::process::Command::new(args[0]).args(&args[1..]).output().unwrap().stdout).into_owned();
    let meta: serde_json::Value = serde_json::from_str(&run(&["cargo", "metadata", "--no-deps", "--format-version", "1"])).unwrap();
    let root = std::env::current_dir().unwrap().display().to_string() + "/";
    let within = |p: &serde_json::Value| p.as_str().unwrap().replace(&root, "");
    let all = meta["packages"].as_array().unwrap();
    let packages: Vec<Package> = all.iter().map(|p| Package {
        name: p["name"].as_str().unwrap().into(), folder: within(&p["manifest_path"]).replace("/Cargo.toml", ""),
        uses: p["dependencies"].as_array().unwrap().iter().map(|d| d["name"].as_str().unwrap().to_owned()).filter(|n| all.iter().any(|p| p["name"] == n.as_str() ) && *n != p["name"].as_str().unwrap()).collect(),
        tests: p["targets"].as_array().unwrap().iter().filter(|t| t["kind"][0] == "test").map(|t| (t["name"].as_str().unwrap().to_owned(), within(&t["src_path"]))).collect(),
    }).collect();
    let files: Vec<String> = run(&["git", "ls-files"]).lines().map(str::to_owned).collect();
    let mut maps = BTreeMap::new();
    for e in std::fs::read_dir(&args[1]).unwrap().flatten() {
        let name = e.file_name().to_string_lossy().trim_end_matches(".json").to_owned();
        let (package, target) = name.split_once('~').unwrap();
        maps.insert((package.to_owned(), if target == "unit" { Target::Unit } else { Target::Test(target.into()) }), Learned::read(&e.path()).unwrap());
    }
    let now: BTreeMap<String, String> = maps.values().flat_map(|m| m.files.clone()).collect();
    let mut truth: BTreeMap<usize, BTreeSet<String>> = BTreeMap::new();
    for e in std::fs::read_dir(&args[3]).unwrap().flatten() { let test = e.file_name().to_string_lossy().replace('@', "::"); for id in std::fs::read_to_string(e.path()).unwrap().lines() { if let Ok(id) = id.parse() { truth.entry(id).or_default().insert(test.clone()); } } }
    let list = std::fs::read_to_string(&args[2]).unwrap();
    let lines: Vec<&str> = list.lines().filter(|l| !l.contains("relay-cli/")).step_by(args[4].parse().unwrap()).collect();
    let next = std::sync::atomic::AtomicUsize::new(0);
    let told = std::sync::Mutex::new(Vec::new());
    std::thread::scope(|s| for _ in 0..4 { s.spawn(|| loop {
        let Some(line) = lines.get(next.fetch_add(1, std::sync::atomic::Ordering::Relaxed)) else { return };
        let f: Vec<&str> = line.split('\t').collect();
        let (id, head, to): (usize, usize, usize) = (f[0].parse().unwrap(), f[3].parse().unwrap(), f[4].parse().unwrap());
        let Some(real) = truth.get(&id) else { continue };
        let was = std::fs::read_to_string(f[1]).unwrap();
        let source = relay_coding::source::Source::new(f[1].into(), relay_coding::source::Lang::Rust, was.clone());
        let at = (head + 1..to).find(|line| !source.silent(*line)).unwrap_or(head);
        let text: String = was.lines().enumerate().map(|(n, l)| if n == at { format!("{l} ;\n") } else { format!("{l}\n") }).collect();
        let workspace = Workspace::read(packages.clone(), &files, |path| if path == f[1] { Some(text.clone()) } else { std::fs::read_to_string(path).ok() });
        let mut now = now.clone(); now.insert(f[1].into(), "changed".into());
        let (picks, _) = workspace.choose(&maps, &[Change { path: f[1].into(), lines: Some(std::iter::once(at..at + 1).collect()) }], &now, |_| Some(was.clone()));
        let mut picked = BTreeSet::new(); let mut whole = 0;
        for ((package, target), pick) in &picks {
            let name = match target { Target::Unit => "unit", Target::Test(n) => n };
            let Some(map) = maps.get(&(package.clone(), target.clone())) else { continue };
            match pick { Pick::All(_) => { whole += 1; picked.extend(map.tests.iter().map(|t| format!("{package}~{name}~{t}"))) } Pick::Some(tests) => picked.extend(tests.iter().map(|t| format!("{package}~{name}~{t}"))) }
        }
        let missed: Vec<String> = real.difference(&picked).cloned().collect();
        told.lock().unwrap().push((missed.len(), real.len(), picked.len(), whole, format!("{}:{} {}: {} of {} missed, {} picked: {}", f[1], head + 1, f[2], missed.len(), real.len(), picked.len(), missed.first().cloned().unwrap_or_default())));
    }); });
    let mut told = told.into_inner().unwrap();
    told.sort_by_key(|t| std::cmp::Reverse(t.0));
    for t in told.iter().take(15).filter(|t| t.0 > 0) { println!("{}", t.4); }
    told.sort_by_key(|t| std::cmp::Reverse(t.2 as i64 - t.1 as i64));
    println!("-- most picked for nothing");
    for t in told.iter().take(25) { println!("{}", t.4); }
    let n = told.len() as f64;
    let mut sizes: Vec<usize> = told.iter().map(|t| t.2).collect(); sizes.sort_unstable();
    println!("{n} functions; all of its tests picked for {:.1}%; {:.2}% of tests picked over all; {:.1} really run one on average, {:.1} picked (median {}); a whole program {} times", 100.0 * told.iter().filter(|t| t.0 == 0).count() as f64 / n, 100.0 * told.iter().map(|t| 1.0 - t.0 as f64 / t.1 as f64).sum::<f64>() / n, told.iter().map(|t| t.1).sum::<usize>() as f64 / n, sizes.iter().sum::<usize>() as f64 / n, sizes[sizes.len() / 2], told.iter().filter(|t| t.3 > 0).count());
}
