//! Puts a mark at the start of every function of a copy of the engine, to learn which tests run it.
#![allow(clippy::needless_range_loop)]
use relay_coding::source::{lang, Source};
fn main() {
    let root = std::env::args().nth(1).unwrap();
    let mut id = 0;
    let mut table = String::new();
    let mut files: Vec<_> = Vec::new();
    let mut dirs = vec![format!("{root}/crates/relay-core/src"), format!("{root}/crates/relay-cli/src")];
    while let Some(dir) = dirs.pop() { for e in std::fs::read_dir(dir).unwrap().flatten() { let p = e.path(); if p.is_dir() { dirs.push(p.display().to_string()); } else if p.extension().is_some_and(|e| e == "rs") { files.push(p); } } }
    files.sort();
    for path in files {
        let text = std::fs::read_to_string(&path).unwrap();
        let rel = path.strip_prefix(&root).unwrap().display().to_string();
        let source = Source::new(rel.clone(), lang("a.rs").unwrap(), text.clone());
        let mut at = Vec::new();
        for (n, item) in source.items.iter().enumerate() {
            if item.kind != "fn" || item.inside.is_some_and(|o| source.items[o].kind == "fn") { continue; }
            let mut outer = item.inside; let mut test = false;
            while let Some(o) = outer { test |= source.items[o].kind == "mod" && source.items[o].name.contains("test"); outer = source.items[o].inside; }
            let head = source.code_line(item.head);
            if test || head.contains("const fn") || head.contains("extern ") || (item.from..item.head).any(|l| source.line(l).contains("ctor")) { continue; }
            let (mut round, mut found) = (0i32, None);
            for i in source.lines[item.head]..source.text.len() { match source.code[i] { b'(' | b'[' => round += 1, b')' | b']' => round -= 1, b'{' if round == 0 => { found = Some(i + 1); break; } b';' if round == 0 => break, _ => {} } }
            if let Some(i) = found { at.push((i, id)); table.push_str(&format!("{id}\t{rel}\t{}\t{}\t{}\n", source.full_name(n), item.head, item.to)); id += 1; }
        }
        let mut out = text;
        let own = if rel.contains("relay-core") { "crate" } else { "relay_core" };
        for (i, id) in at.into_iter().rev() { out.insert_str(i, &format!(" {own}::__probe({id}); ")); }
        if rel == "crates/relay-core/src/lib.rs" {
            out.push_str("\nstatic SEEN: [std::sync::atomic::AtomicBool; 20000] = [const { std::sync::atomic::AtomicBool::new(false) }; 20000];\npub fn __probe(id: usize) { if SEEN[id].swap(true, std::sync::atomic::Ordering::Relaxed) { return; } static OUT: std::sync::OnceLock<Option<std::fs::File>> = std::sync::OnceLock::new(); if let Some(mut f) = OUT.get_or_init(|| std::env::var_os(\"PROBE_OUT\").and_then(|p| std::fs::OpenOptions::new().append(true).create(true).open(p).ok())).as_ref() { use std::io::Write; let _ = f.write_all(format!(\"{id}\\n\").as_bytes()); } }\n");
        }
        std::fs::write(&path, out).unwrap();
    }
    std::fs::write(format!("{root}/probe.tsv"), table).unwrap();
    println!("{id} functions");
}
