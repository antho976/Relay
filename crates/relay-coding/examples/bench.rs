//! How often `relay where` names the right place, over a file of questions.
use relay_coding::find::{answer, Ask, Project};
fn main() {
    let args: Vec<String> = std::env::args().collect();
    let project = Project::open(std::path::Path::new(&args[1])).unwrap();
    let asked: serde_json::Value = serde_json::from_str(&std::fs::read_to_string(&args[2]).unwrap()).unwrap();
    let only = args.get(3).map(|a| a == "dev");
    let loud = args.len() > 4;
    let (mut hit, mut first, mut all, mut bytes, mut every) = (0, 0, 0, 0, 0);
    let at = std::time::Instant::now();
    for one in asked.as_array().unwrap() {
        if let Some(only) = only { if one["dev"].as_bool().is_some_and(|dev| dev != only) { continue; } }
        let told = answer(&project, &Ask { words: one["q"].as_str().unwrap(), under: "", all: false });
        all += 1; bytes += told.len();
        let lines: Vec<&str> = told.lines().filter(|l| !l.starts_with(' ')).collect();
        if let Some(files) = one["files"].as_array() {
            let place = lines.iter().position(|l| files.iter().any(|f| l.starts_with(f.as_str().unwrap())));
            if place.is_some() { hit += 1; } if place == Some(0) { first += 1; }
            if files.iter().all(|f| lines.iter().any(|l| l.starts_with(f.as_str().unwrap()))) { every += 1; }
            if loud { println!("{:?} {} {:?}", place, one["q"], files); }
        } else {
            let want = one["want"].as_array().unwrap();
            let ok = want.iter().all(|w| told.contains(w.as_str().unwrap()));
            if ok { hit += 1; }
            if lines.first().is_some_and(|l| l.contains(want.first().map_or("", |w| w.as_str().unwrap()))) { first += 1; }
            if !ok { println!("MISS {} {want:?}\n{}", one["q"], if loud { told.lines().take(8).collect::<Vec<_>>().join("\n") } else { String::new() }); }
        }
    }
    println!("found {hit}/{all}, first {first}, every file {every}, {} bytes each, {:.0} ms each", bytes / all.max(1), at.elapsed().as_secs_f64() * 1e3 / all.max(1) as f64);
}
