//! The texts the C has of the Rust's: each topic of `spec`, and the tools as MCP lists them. `TOLD=write` writes them anew into c/told, else
//! what lies there is held against them.

use relay_art as art;

#[test]
fn what_is_told_is_the_same() {
    let here = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("c/told");
    let write = std::env::var("TOLD").is_ok_and(|t| t == "write");
    let mut names: Vec<String> = art::spec::TOPICS.replace(" or ", ", ").split(", ").map(|t| t.trim().to_string()).collect();
    names.sort();
    let mut all: Vec<(String, String)> = names.iter().map(|n| (format!("{n}.txt"), art::spec::topic(n).unwrap().to_string())).collect();
    all.push(("tools.json".into(), serde_json::to_string(&art::mcp::tools()).unwrap()));
    all.push(("topics.txt".into(), art::spec::TOPICS.to_string()));
    all.push(("usage.txt".into(), include_str!("../src/main.rs").lines().skip(2).take_while(|l| l.starts_with("//!")).map(|l| l.trim_start_matches("//!").trim_start_matches(' ')).collect::<Vec<_>>().join("\n")));
    let mut bad = 0;
    for (name, text) in &all {
        let p = here.join(name);
        if write { std::fs::write(&p, text).unwrap() } else if std::fs::read_to_string(&p).ok().as_deref() != Some(text) { println!("{name} is not as the Rust has it"); bad += 1 }
    }
    println!("{} texts, {} letters, {bad} unlike", all.len(), all.iter().map(|a| a.1.len()).sum::<usize>());
    assert_eq!(bad, 0);
}
