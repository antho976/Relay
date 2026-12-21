//! What the learned maps pick for a line of each function, against which tests really run it, as
//! told by marks put in the source (probe.rs): `picks <maps> <probe.tsv> <truth folder>`.
use relay_coding::learned::Learned;
use std::collections::{BTreeMap, BTreeSet};
fn main() {
    let args: Vec<String> = std::env::args().collect();
    let maps: Vec<(String, Learned)> = std::fs::read_dir(&args[1]).unwrap().flatten().filter_map(|e| { let n = e.file_name().to_string_lossy().trim_end_matches(".json").to_owned(); (n.starts_with("relay-core~") || n.starts_with("relay-cli~")).then(|| (n, Learned::read(&e.path()).unwrap())) }).collect();
    let mut truth: BTreeMap<usize, BTreeSet<String>> = BTreeMap::new();
    for e in std::fs::read_dir(&args[3]).unwrap().flatten() { let test = e.file_name().to_string_lossy().replace('@', "::"); for id in std::fs::read_to_string(e.path()).unwrap().lines() { if let Ok(id) = id.parse() { truth.entry(id).or_default().insert(test.clone()); } } }
    let mut folded = 0; let (mut n, mut real_sum, mut pick_sum, mut whole, mut lost, mut none) = (0, 0, 0, 0, 0.0, 0);
    let mut worst = Vec::new();
    for line in std::fs::read_to_string(&args[2]).unwrap().lines() {
        let f: Vec<&str> = line.split('\t').collect();
        if f[1].ends_with("relay-cli/src/main.rs") { continue; }
        let (id, head, to): (usize, usize, usize) = (f[0].parse().unwrap(), f[3].parse().unwrap(), f[4].parse().unwrap());
        let Some(real) = truth.get(&id) else { continue };
        let at = if to > head + 1 { head + 1 } else { head };
        let picked: BTreeSet<String> = maps.iter().filter_map(|(name, map)| Some(map.runs(f[1], at, head..=to)?.into_iter().map(move |t| format!("{name}~{t}")))).flatten().collect();
        n += 1; real_sum += real.len(); pick_sum += picked.len(); none += usize::from(picked.is_empty());
        let own = maps.iter().any(|(_, map)| map.starts(f[1], head..=(head + 3).min(to)));
        if !own { folded += 1; continue; }
        let not = real.difference(&picked).count();
        if not == 0 { whole += 1; } else { lost += not as f64 / real.len() as f64; worst.push((not, format!("{} {}: {not} of {} missed, {} picked: {}", f[1], f[2], real.len(), picked.len(), real.difference(&picked).next().unwrap()))); }
    }
    worst.sort_by(|a, b| b.0.cmp(&a.0));
    for (_, w) in worst.iter().take(12) { println!("{w}"); }
    println!("{n} functions; tests that run one: {:.1} on average, picked {:.1}; all of them picked for {:.2}%, {:.2}% of tests picked over all, nothing picked for {none}; folded {folded}", real_sum as f64 / n as f64, pick_sum as f64 / n as f64, 100.0 * whole as f64 / n as f64, 100.0 * (1.0 - lost / n as f64));
}
