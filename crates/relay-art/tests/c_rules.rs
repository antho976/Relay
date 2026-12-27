//! art.toml read by the C (c/check/rules.c) and by the Rust: every key, the tests' own files, and wrong ones in the same words.
use relay_art as art;
use std::ffi::c_void;
#[path = "c_check/more.rs"] mod more;
use more::*;
extern "C" { fn check_config_said(m: *mut Mem, toml: Text) -> *const c_void; }

fn c(text: &str) -> String { unsafe { let mut m = Box::new(Mem([0; 128])); mem_open(&mut *m); let s = json(&mut *m, check_config_said(&mut *m, Text::of(text))); mem_close(&mut *m); s } }
fn rust(text: &str) -> String {
    serde_json::to_string(&match art::check::Config::parse(text) { Ok(c) => serde_json::to_value(&c).unwrap(), Err(e) => serde_json::json!(e) }).unwrap()
}
fn texts() -> Vec<String> {
    let own = include_str!("../recipes/art.toml");
    let mut out: Vec<String> = vec![own.into(), own.replace('\n', "\r\n"), String::new()];
    for t in include_str!("c_check/tomls.txt").split("\n====\n") { out.push(t.into()) }
    out
}

#[test]
fn the_rules_are_read_the_same() {
    let show = said("SHOW").is_some();
    let (mut ok, mut wrong, mut words, mut bad) = (0, 0, 0, Vec::new());
    for t in texts() {
        let (r, c) = (rust(&t), c(&t));
        if r.starts_with('"') { wrong += 1 } else { ok += 1 }
        if show && r.starts_with('"') { println!("--- {t}\n{}", serde_json::from_str::<String>(&r).unwrap()) }
        if r == c { words += 1 } else { bad.push(format!("{t}\n  {r}\nC {c}")) }
    }
    println!("{ok} right and {wrong} wrong files, {words} the same");
    assert!(bad.is_empty(), "{} unlike:\n{}", bad.len(), bad.join("\n----\n"));
}

/// Files spoilt by a letter: whether they are right is the same always, and so is what is read; where they are wrong the words may differ (c/check/rules.c).
#[test]
fn spoilt_rules_are_refused_alike() {
    let (all, mut x) = (texts(), 88172645463325252u64);
    let mut next = |n: usize| { x ^= x << 13; x ^= x >> 7; x ^= x << 17; (x >> 11) as usize % n.max(1) };
    let bits: Vec<char> = "=[]{}\",.'#\n 01_-+eax\\\u{e9}\t".chars().collect();
    let (mut n, mut ok, mut same, mut bad) = (0, 0, 0, Vec::new());
    for i in 0..30000 {
        let mut t: Vec<char> = all[i % all.len()].chars().collect();
        for _ in 0..1 + next(2) {
            let at = next(t.len() + 1);
            match next(3) { 0 if at < t.len() => { t.remove(at); } 1 if at < t.len() => t[at] = bits[next(bits.len())], _ => t.insert(at.min(t.len()), bits[next(bits.len())]) }
        }
        let t: String = t.into_iter().collect();
        let (r, c) = (rust(&t), c(&t));
        n += 1;
        ok += !r.starts_with('"') as usize;
        same += (r == c) as usize;
        if r.starts_with('"') != c.starts_with('"') || (!r.starts_with('"') && r != c) { bad.push(format!("{t:?}\n  {r}\nC {c}")) }
        else if r != c && said("SHOW").is_some() && next(12) == 0 { println!("{t:?}\n  {r}\nC {c}") }
    }
    println!("{n} spoilt files, {ok} still right; {same} answered in the same words; {} taken by one and refused by the other", bad.len());
    assert!(bad.is_empty(), "{}", bad.iter().take(8).cloned().collect::<Vec<_>>().join("\n----\n"));
}
