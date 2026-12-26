//! A model goes out with a check that fails only when the export names that problem and says why it
//! may stay (`accept`). What was accepted stands in the manifest and in `.relay-art/accepted.json`
//! of the worktree, where `ue_film` finds it and says it again of what it filmed
//! (`relay-cli/src/unreal_accepted.rs`), until an export of the same model passes that check.

use crate::check::{Finding, Severity};
use crate::service::{fail, inside, write_atomic};
use serde_json::{json, Value};
use std::path::Path;

/// Where the accepted problems of a worktree stand, relative to it.
pub const RECORD: &str = ".relay-art/accepted.json";

/// How soon somebody who looks at the model sees what a check found, 0 first.
fn seen(check: &str) -> u8 {
    match check {
        "torn" | "shows" | "poke" | "plate" | "inside_out" | "flipped" | "clip" | "held" | "hinge" | "facing" | "brief" => 0,
        "loose" | "cloth" | "jump" | "stretch" | "slide" | "ground" | "balance" | "floats" | "open" | "loop" | "expect" => 1,
        "weights" | "uv_overlap" | "uv_outside" | "uv_stretch" | "black" | "white" | "weight" | "lifeless" | "size" | "bake_miss" | "scale" | "reach" => 2,
        _ => 3,
    }
}

/// What fails the export first, and of the rest what a viewer sees first.
pub fn sort(found: &mut [Finding]) {
    found.sort_by_key(|f| (f.severity != Severity::Error, seen(f.check)));
}

/// One finding that keeps a model from being exported.
pub struct Fault {
    /// The asset or figure, and the clip of it when it is about one.
    pub name: String,
    pub clip: Option<String>,
    /// The finding as an answer has it: check, message, fix, of, at.
    pub found: Value,
}

impl Fault {
    fn check(&self) -> &str {
        self.found["check"].as_str().unwrap_or("")
    }

    fn place(&self) -> String {
        self.clip.as_ref().map_or_else(|| self.name.clone(), |c| format!("{} {c}", self.name))
    }

    pub fn line(&self) -> String {
        format!("{}: {}: {}", self.place(), self.check(), self.found["message"].as_str().unwrap_or(""))
    }

    /// Whether `of` means this one: the model, the clip, or a word its message names (a material, a bone).
    fn is(&self, of: &str) -> bool {
        let same = |s: &str| s.eq_ignore_ascii_case(of);
        let word = |c: char| c.is_alphanumeric() || c == '_';
        same(&self.name) || self.clip.as_deref().is_some_and(same) || same(&self.place().replace(' ', "/")) || same(&self.place())
            || self.found["of"].as_array().into_iter().flatten().filter_map(Value::as_str).any(same)
            || self.found["message"].as_str().is_some_and(|m| m.split(|c| !word(c)).any(same))
    }

    fn said(&self) -> Value {
        let mut v = json!({"name": self.name});
        if let Some(c) = &self.clip { v["clip"] = json!(c); }
        v["check"] = self.found["check"].clone();
        v["says"] = self.found["message"].clone();
        v
    }

    /// As a refusal lists it: with the way to mend it.
    fn refused(&self) -> Value {
        let mut v = self.said();
        for k in ["fix", "at"] {
            if !self.found[k].is_null() { v[k] = self.found[k].clone(); }
        }
        v
    }
}

/// The faults in findings as an answer has them.
pub fn faults(name: &str, clip: Option<&str>, found: &Value) -> Vec<Fault> {
    found.as_array().into_iter().flatten().filter(|f| f["severity"] == "error").map(|f| Fault { name: name.into(), clip: clip.map(str::to_string), found: f.clone() }).collect()
}

/// A figure's faults, its clips' too, by what was said of it.
pub fn figure_faults(said: &Value) -> Vec<Fault> {
    let name = said["figure"].as_str().unwrap_or("");
    let mut out = faults(name, None, &said["findings"]);
    for c in said["clips"].as_array().into_iter().flatten() {
        out.extend(faults(name, c["clip"].as_str(), &c["findings"]));
    }
    out
}

pub fn worst_first(all: &mut [Fault]) {
    all.sort_by_key(|f| seen(f.check()));
}

/// One problem an agent takes along, and why.
#[derive(Debug)]
pub struct Accept {
    check: String,
    of: Option<String>,
    why: String,
}

/// Words that say nothing about the model: a reason made only of these is none.
const EMPTY: &str = "a accept accepted all already an and any anyway are as asked at be because been but by can check checks do does done enough error errors \
    export exported exporting fail failed failing fails false fine finding first fix fixed for force forced go good have i ignore ignored in intended is issue it its just \
    known later matter matters me minor my n na needed needs no none not now of ok okay on one only please positive problem reason required same skip small so some still \
    temporary test testing that the them then there these this those to todo true tbd understood user want warning was we well whatever why will with x yes yet";

pub(crate) fn says_nothing(why: &str) -> bool {
    let words: std::collections::BTreeSet<String> = why.split(|c: char| !c.is_alphanumeric()).filter(|w| !w.is_empty()).map(str::to_lowercase).collect();
    why.split_whitespace().count() < 4 || words.iter().filter(|w| w.len() > 1 && !EMPTY.split_whitespace().any(|e| e == *w)).count() < 2
}

/// The `accept` of a request.
pub fn read(req: &Value) -> Result<Vec<Accept>, Value> {
    const HOW: &str = "accept is a list: [{\"check\": \"poke\", \"of\": \"Robe\", \"why\": \"...\"}]";
    let list: Vec<Value> = match req.get("accept") {
        None | Some(Value::Null) => return Ok(Vec::new()),
        Some(Value::Array(a)) => a.clone(),
        Some(one @ Value::Object(_)) => vec![one.clone()],
        Some(_) => return Err(fail(HOW)),
    };
    list.iter().map(|a| {
        let text = |k: &str| a.get(k).and_then(Value::as_str).map(str::trim).filter(|s| !s.is_empty()).map(str::to_string);
        if let Some(k) = a.as_object().and_then(|o| o.keys().find(|k| !["check", "of", "why"].contains(&k.as_str()))) {
            return Err(fail(format!("accept has no {k:?}; {HOW}")));
        }
        let check = text("check").ok_or_else(|| fail(format!("each accept names its check; {HOW}")))?;
        let why = text("why").unwrap_or_default();
        if says_nothing(&why) {
            return Err(fail(format!("accept {check}: why {why:?} is no reason. Say what a player will see of it and why it may stay so, in a sentence: the film and your report repeat it")));
        }
        Ok(Accept { check, of: text("of"), why })
    }).collect()
}

/// Whether one of these means a finding of `art_review`: its check, and by `of` the model, part or a word of it.
pub fn stands(accept: &[Accept], name: &str, check: &str, part: &str, text: &str) -> bool {
    let f = Fault { name: name.into(), clip: None, found: json!({"check": check, "of": [part], "message": text}) };
    accept.iter().any(|a| a.check == check && a.of.as_ref().is_none_or(|of| f.is(of)))
}

/// What of the faults an export was given leave for, with the reason; what is left; and the accepts that met nothing.
pub struct Sifted {
    pub taken: Vec<(Fault, String)>,
    pub left: Vec<Fault>,
    pub unused: Vec<String>,
}

pub fn sift(mut all: Vec<Fault>, accept: &[Accept]) -> Sifted {
    worst_first(&mut all);
    let count = |c: &str| all.iter().filter(|f| f.check() == c).count();
    // Without `of` it is clear which one is meant only when that check fails once.
    let meant = |a: &Accept, f: &Fault| f.check() == a.check && a.of.as_ref().map_or_else(|| count(&a.check) == 1, |of| f.is(of));
    let by: Vec<Option<usize>> = all.iter().map(|f| accept.iter().position(|a| meant(a, f))).collect();
    let unused = accept.iter().filter(|a| !all.iter().any(|f| meant(a, f))).map(|a| {
        let which = a.of.as_ref().map_or(String::new(), |of| format!(" of {of}"));
        match count(&a.check) {
            0 => format!("{}{which}: that check does not fail here", a.check),
            n if a.of.is_none() => format!("{}: it fails in {n} places, so say which with of (a model, a clip, a material)", a.check),
            _ => format!("{}{which}: it fails, but not there", a.check),
        }
    }).collect();
    let mut out = Sifted { taken: Vec::new(), left: Vec::new(), unused };
    for (f, by) in all.into_iter().zip(by) {
        match by {
            Some(a) => out.taken.push((f, accept[a].why.clone())),
            None => out.left.push(f),
        }
    }
    out
}

impl Sifted {
    /// The refusal: only what is left, the most visible first.
    pub fn refusal(&self, force: bool) -> Value {
        let n = self.left.len();
        let first = &self.left[0];
        let of = first.found["of"][0].as_str().map_or_else(|| first.clip.as_ref().unwrap_or(&first.name).clone(), str::to_string);
        let mut message = format!("{}{n} {}, so nothing was written. Mend {}.", if force { "force no longer waives checks. " } else { "" }, if n == 1 { "check fails" } else { "checks fail" }, if n == 1 { "it" } else { "them" });
        message += &format!(" One that may stay is named with its reason, accept=[{}], and is repeated by ue_film", json!({"check": first.check(), "of": of, "why": "what a player sees of it, and why it may stay"}));
        let mut v = json!({"ok": false, "error": {"message": message}, "failed": self.left.iter().map(Fault::refused).collect::<Vec<_>>()});
        if !self.unused.is_empty() { v["accept_met_nothing"] = json!(self.unused); }
        v
    }

    fn entries(&self) -> Vec<Value> {
        self.taken.iter().map(|(f, why)| {
            let mut v = f.said();
            if !f.found["of"].is_null() { v["of"] = f.found["of"].clone(); }
            v["why"] = json!(why);
            v
        }).collect()
    }

    /// What the manifest says of one model.
    pub fn of(&self, name: &str) -> Option<Value> {
        let mut own: Vec<Value> = self.entries().into_iter().filter(|e| e["name"] == name).collect();
        own.iter_mut().for_each(|e| { e.as_object_mut().map(|o| o.shift_remove("name")); });
        (!own.is_empty()).then(|| json!(own))
    }

    pub fn lines(&self) -> Vec<String> {
        self.taken.iter().map(|(f, why)| format!("{} (accepted: {why})", f.line())).collect()
    }
}

/// Writes what was accepted of the models just exported in place of what stood there of them, and
/// answers what stood there and passes now. `whole`: the recipe made nothing else, so what is
/// recorded of a model it no longer has goes too.
pub fn record(root: &Path, recipe: &str, made: &[&str], whole: bool, now: &Sifted) -> Result<Vec<String>, Value> {
    // Two exports of one daemon at once: the second reads what the first wrote.
    static ONE: std::sync::Mutex<()> = std::sync::Mutex::new(());
    let _one = ONE.lock().unwrap_or_else(|e| e.into_inner());
    let path = inside(root, RECORD)?;
    let before: Vec<Value> = std::fs::read(&path).ok().and_then(|b| serde_json::from_slice::<Value>(&b).ok()).and_then(|v| v["accepted"].as_array().cloned()).unwrap_or_default();
    let mut fresh = now.entries();
    fresh.iter_mut().for_each(|e| e["recipe"] = json!(recipe));
    let own = |e: &Value| e["name"].as_str().is_some_and(|n| made.contains(&n));
    let still = |e: &Value| fresh.iter().any(|f| f["name"] == e["name"] && f["clip"] == e["clip"] && f["check"] == e["check"]);
    let passes = before.iter().filter(|e| own(e) && !still(e)).map(|e| format!("{}{}: {}", e["name"].as_str().unwrap_or(""), e["clip"].as_str().map_or(String::new(), |c| format!(" {c}")), e["check"].as_str().unwrap_or(""))).collect();
    let mut all: Vec<Value> = before.iter().filter(|e| !own(e) && !(whole && e["recipe"] == recipe)).cloned().collect();
    all.extend(fresh);
    if all == before { return Ok(passes) }
    let done = if all.is_empty() { std::fs::remove_file(&path) } else { write_atomic(&path, serde_json::to_string_pretty(&json!({"accepted": all})).unwrap_or_default().as_bytes()) };
    done.map_err(|e| fail(format!("{RECORD}: {e}")))?;
    Ok(passes)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn poke(clip: &str, garment: &str) -> Fault {
        Fault { name: "SK_Giant".into(), clip: Some(clip.into()), found: json!({"check": "poke", "severity": "error", "message": format!("Skin comes through {garment} by 30 mm at 2 s"), "fix": "more room", "of": [garment, "Skin", "calf_l"]}) }
    }

    fn asked(v: Value) -> Result<Vec<Accept>, String> {
        read(&json!({"accept": v})).map_err(|e| e["error"]["message"].as_str().unwrap().to_string())
    }

    #[test]
    fn a_reason_says_something() {
        for why in ["", "  ", "ok", "it is fine", "known issue, will fix later", "not needed for this test", "accepted because it is accepted", "because the user asked for it"] {
            assert!(asked(json!([{"check": "poke", "why": why}])).unwrap_err().contains("is no reason"), "{why}");
        }
        for why in ["his knees are in the dark behind the altar", "the robe hides it from the only camera"] {
            assert_eq!(asked(json!({"check": "poke", "why": why})).unwrap().len(), 1, "{why}");
        }
        assert!(asked(json!([{"of": "Robe", "why": "the robe hides it from the camera"}])).unwrap_err().contains("names its check"));
        assert!(asked(json!([{"check": "poke", "reason": "the robe hides it from the camera"}])).unwrap_err().contains("no \"reason\""));
        assert!(asked(json!(true)).unwrap_err().contains("is a list"));
    }

    #[test]
    fn an_accept_takes_only_what_it_names() {
        let why = "he stands in the dark behind a door";
        let sifted = |a: Value| { let s = sift(vec![poke("Rise", "Robe"), poke("Walk", "Robe"), poke("Rise", "Cape")], &asked(a).unwrap()); (s.taken.len(), s.left.len(), s.unused.len()) };
        assert_eq!(sifted(json!([{"check": "poke", "of": "Robe", "why": why}])), (2, 1, 0));
        assert_eq!(sifted(json!([{"check": "poke", "of": "rise", "why": why}])), (2, 1, 0));
        assert_eq!(sifted(json!([{"check": "poke", "of": "SK_Giant/Walk", "why": why}])), (1, 2, 0));
        assert_eq!(sifted(json!([{"check": "poke", "of": "SK_Giant", "why": why}])), (3, 0, 0));
        assert_eq!(sifted(json!([{"check": "poke", "why": why}])), (0, 3, 1), "which of three is not said");
        assert_eq!(sifted(json!([{"check": "slide", "of": "Robe", "why": why}])), (0, 3, 1));
        let one = sift(vec![poke("Rise", "Robe")], &asked(json!([{"check": "poke", "why": why}])).unwrap());
        assert_eq!((one.taken.len(), one.left.len()), (1, 0), "one alone needs no of");
    }

    #[test]
    fn what_a_viewer_sees_comes_first() {
        let f = |check, severity| Finding { check, severity, message: String::new(), fix: String::new(), of: Vec::new(), at: None };
        let mut all = vec![f("weights", Severity::Warning), f("file", Severity::Warning), f("budget", Severity::Error), f("poke", Severity::Error), f("poke", Severity::Warning)];
        sort(&mut all);
        assert_eq!(all.iter().map(|f| f.check).collect::<Vec<_>>(), ["poke", "budget", "poke", "weights", "file"]);
    }
}
