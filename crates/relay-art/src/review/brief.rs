//! `art_brief`: what a piece must be, said before it is made and kept in the worktree beside
//! art.toml (`art.brief.json`, in git). `art_review` checks it, and `art_export` writes nothing
//! while something of it is unmet: silence never passes, only a proof that is there.

use super::body::Body;
use super::see::NONE;
use super::{s, see};
use crate::accept::Fault;
use crate::service::{fail, inside, write_atomic, Service};
use serde_json::{json, Map, Value};
use std::path::Path;
use std::sync::Arc;

type Answer = Result<Value, Value>;

pub const FILE: &str = "art.brief.json";

const HOW: &str = "art_brief(path, asset, set={\"reference\": \"refs/x.png\", \"must\": [\"halo ring behind the head\"], \"size\": [w, d, h], \"tris\": 60000, \"score\": {\"all\": 70, \"shape\": 80}, \"clips\": [\"Walk\"]})";

/// How a brief stands with what was built.
pub struct Stand {
    /// What is not as it must be: which thing, and what about it.
    pub open: Vec<(String, String, String)>,
    pub met: usize,
}

impl Stand {
    pub fn unmet(&self) -> usize {
        self.open.len()
    }

    pub fn said(&self) -> Value {
        if self.open.is_empty() { return json!(format!("all {} met", self.met)) }
        json!({"met": self.met, "open": self.open.iter().map(|(n, t, fix)| json!({"of": n, "must": t, "do": fix})).collect::<Vec<_>>()})
    }
}

fn read(root: &Path) -> Result<Value, Value> {
    match std::fs::read(root.join(FILE)) {
        Ok(b) => serde_json::from_slice(&b).ok().filter(Value::is_object).ok_or_else(|| fail(format!("{FILE} is not JSON as art_brief writes it: mend it by hand or take it from git"))),
        Err(_) => Ok(json!({})),
    }
}

fn number(v: &Value, k: &str) -> Result<f64, Value> {
    v.as_f64().filter(|x| x.is_finite() && *x > 0.).ok_or_else(|| fail(format!("{k} is a number above 0")))
}

/// A must-have as it is stored.
fn must(text: &str) -> Value {
    json!({"what": text})
}

fn same(a: &str, b: &str) -> bool {
    let plain = |s: &str| s.split_whitespace().map(str::to_lowercase).collect::<Vec<_>>().join(" ");
    plain(a) == plain(b)
}

/// Which of the must-haves is meant: all of it, its number, or words only it has.
fn which(list: &[Value], say: &str) -> Result<usize, Value> {
    if let Some(i) = list.iter().position(|m| m["what"].as_str().is_some_and(|w| same(w, say))) { return Ok(i) }
    if let Some(i) = say.parse::<usize>().ok().filter(|i| (1..=list.len()).contains(i)) { return Ok(i - 1) }
    let low = say.to_lowercase();
    let of: Vec<usize> = (0..list.len()).filter(|i| list[*i]["what"].as_str().is_some_and(|w| w.to_lowercase().contains(&low))).collect();
    if of.len() == 1 && low.len() > 2 { return Ok(of[0]) }
    Err(fail(format!("no must-have {say:?}: {}", list.iter().enumerate().map(|(i, m)| format!("{}. {}", i + 1, m["what"].as_str().unwrap_or(""))).collect::<Vec<_>>().join("; "))))
}

/// Whether a proof is there in what was built: what is wrong with it, when it is not.
fn proven(b: &Body, proof: &Value, score: &dyn Fn() -> Option<Value>) -> Result<(), String> {
    let o = proof.as_object().filter(|o| o.len() == 1).ok_or("a proof is one of {\"part\"}, {\"material\"}, {\"bone\"}, {\"clip\"}, {\"region\", as in \"region\": \"chest\"} of the match")?;
    let (k, name) = o.iter().next().map(|(k, v)| (k.as_str(), v.as_str().unwrap_or(""))).unwrap_or_default();
    if name.is_empty() { return Err(format!("the {k} is named, as {{\"{k}\": \"...\"}}")) }
    match k {
        "part" | "material" => {
            let of: Vec<usize> = if k == "part" { b.find(name)? } else { (0..b.parts.len()).filter(|p| b.parts[*p].mat.eq_ignore_ascii_case(name)).collect() };
            if of.is_empty() || matches!(name, "all" | "body") { return Err(format!("{} has no {k} {name:?}: it has {}", b.name, b.parts.iter().map(|p| if k == "part" { p.name.as_str() } else { p.mat.as_str() }).collect::<std::collections::BTreeSet<_>>().into_iter().take(24).collect::<Vec<_>>().join(", "))) }
            // It is there only if it can be seen.
            let st = b.stand(None)?;
            let shown = [(0., 5.), (90., 5.), (180., 5.), (-90., 5.), (30., 40.)].iter().any(|(t, p)| {
                let g = see::seen(&st, &see::eye(&st, *t, *p, [256, 256], 0.94), [256, 256], None, None);
                g.tri.iter().filter(|t| **t != NONE && of.contains(&(b.part[**t as usize] as usize))).count() >= 12
            });
            if shown { Ok(()) } else { Err(format!("{k} {name} is there and cannot be seen from any side")) }
        }
        "bone" => b.figure.as_ref().and_then(|f| f.joint(name)).map(|_| ()).ok_or_else(|| format!("{} has no bone {name:?}", b.name)),
        "clip" => {
            let f = b.figure.as_ref().ok_or_else(|| format!("{} has no clips", b.name))?;
            let c = f.clips.iter().find(|c| c.name == name).ok_or_else(|| format!("no clip {name:?}: {}", f.clips.iter().map(|c| c.name.as_str()).collect::<Vec<_>>().join(", ")))?;
            // A clip in which nothing moves is a name only.
            let still = c.frames.first().zip(c.frames.get(c.frames.len() / 2)).zip(c.frames.get(c.frames.len() / 3)).is_none_or(|((a, m), t)| a == m && a == t);
            if still { Err(format!("clip {name} is there and nothing moves in it")) } else { Ok(()) }
        }
        "region" => {
            let all = score().ok_or("there is no match of this build yet: art_match(path, asset, reference)")?;
            let z = &all["kept"]["zones"][name];
            let (c, d) = z[0].as_i64().zip(z[1].as_i64()).ok_or_else(|| format!("the match has no region {name:?}: {}", all["kept"]["zones"].as_object().map_or(String::new(), |o| o.keys().cloned().collect::<Vec<_>>().join(", "))))?;
            if c >= 60 && d >= 50 { Ok(()) } else { Err(format!("{name} is not like the reference yet: colour {c} (60), detail {d} (50)")) }
        }
        k => Err(format!("a proof is a part, material, bone, clip or region, not {k:?}")),
    }
}

/// The last match of exactly this build with the brief's reference.
fn last_match(root: &Path, b: &Body, reference: &str) -> Option<Value> {
    let file = format!(".relay-art/match/{}.json", super::matching::plain(&b.name));
    let all: Value = serde_json::from_slice(&std::fs::read(inside(root, &file).ok()?).ok()?).ok()?;
    let of = json!(crate::cache::hex(&b.key)[..12]);
    let bytes = std::fs::read(root.join(reference)).ok()?;
    let with = json!(blake3::hash(&bytes).to_hex()[..12]);
    all["looks"].as_array()?.iter().rev().find(|l| l["of"] == of && l["reference"] == with).cloned()
}

impl Service {
    /// How the brief of a recipe stands with these builds; `None` when it has none for them.
    pub(crate) fn brief_of(&self, root: &Path, rel: &str, made: &[Arc<Body>]) -> Result<Option<Stand>, Value> {
        let all = read(root)?;
        let Some(of) = all[rel].as_object() else { return Ok(None) };
        let mut st = Stand { open: Vec::new(), met: 0 };
        let mut any = false;
        for b in made {
            let Some(want) = of.get(&b.name).and_then(Value::as_object) else { continue };
            any = true;
            let mut put = |ok: Result<(), (String, String)>| match ok { Ok(()) => st.met += 1, Err((t, fix)) => st.open.push((b.name.clone(), t, fix)) };
            let found = || want.get("reference").and_then(Value::as_str).and_then(|r| last_match(root, b, r));
            for m in want.get("must").and_then(Value::as_array).into_iter().flatten() {
                if m.get("dropped").is_some() { continue }
                let what = m["what"].as_str().unwrap_or("").to_string();
                put(match m.get("proof") {
                    None => Err((what.clone(), format!("make it, then art_brief(path, asset=\"{}\", met={{\"{what}\": {{\"part\": \"...\"}}}})", b.name))),
                    Some(p) => proven(b, p, &found).map_err(|e| (what, format!("its proof does not hold: {e}"))),
                });
            }
            if let Some(size) = want.get("size").and_then(Value::as_array).filter(|a| a.len() == 3) {
                let (lo, hi) = b.mesh.bounds().unwrap_or_default();
                let off: Vec<String> = (0..3).filter_map(|k| {
                    let (w, is) = (size[k].as_f64()? as f32, hi[k] - lo[k]);
                    ((is / w - 1.).abs() > 0.12).then(|| format!("{} {} cm, not {}", ["wide", "deep", "high"][k], super::measure::cm(is), super::measure::cm(w)))
                }).collect();
                put(if off.is_empty() { Ok(()) } else { Err((format!("size: {}", off.join(", ")), "within 12% of the brief's on each side".into())) });
            }
            if let Some(t) = want.get("tris").and_then(Value::as_u64) {
                put(if b.mesh.faces() as u64 <= t { Ok(()) } else { Err((format!("{} triangles, over the {t} it may have", b.mesh.faces()), "done(tris=)".into())) });
            }
            for c in want.get("clips").and_then(Value::as_array).into_iter().flatten().filter_map(Value::as_str) {
                put(proven(b, &json!({"clip": c}), &|| None).map_err(|e| (format!("clip {c}: {e}"), "f.clip(\"name\")".into())));
            }
            if let Some(least) = want.get("score").and_then(Value::as_object) {
                let r = want.get("reference").and_then(Value::as_str).unwrap_or("");
                match found() {
                    None => put(Err((format!("a match with {r}"), format!("art_match(path, asset=\"{}\", reference=\"{r}\") of this build", b.name)))),
                    Some(m) => for (k, v) in least {
                        let (is, want) = (m["score"][k].as_i64().unwrap_or(0), v.as_i64().unwrap_or(0));
                        put(if is >= want { Ok(()) } else { Err((format!("{k} scores {is} beside {r}, not {want}"), "art_match says what differs most".into())) });
                    },
                }
            }
        }
        // Something a brief is for that the recipe does not make at all.
        for n in of.keys().filter(|n| !made.iter().any(|b| b.name == **n)) {
            if Self::read_recipe(root, rel).is_ok_and(|(_, t)| !t.contains(n.as_str())) {
                any = true;
                st.open.push((n.clone(), "to be made at all".into(), format!("{rel} does not make {n}")));
            }
        }
        Ok(any.then_some(st))
    }

    /// What of a brief keeps a recipe from being exported, as faults that `accept` may name.
    pub(crate) fn brief_faults(&self, root: &Path, rel: &str, only: &[String]) -> Result<Vec<Fault>, Value> {
        let all = read(root)?;
        let Some(of) = all[rel].as_object() else { return Ok(Vec::new()) };
        let made: Vec<Arc<Body>> = of.keys().filter(|n| only.is_empty() || only.contains(n)).filter_map(|n| self.thing(root, rel, Some(n)).ok()).collect();
        let st = self.brief_of(root, rel, &made)?;
        Ok(st.into_iter().flat_map(|s| s.open).filter(|o| only.is_empty() || only.contains(&o.0)).map(|(n, t, fix)| Fault { name: n, clip: None, found: json!({"check": "brief", "severity": "error", "message": format!("the brief asks for {t}"), "fix": fix}) }).collect())
    }

    pub(crate) fn op_brief(&self, root: &Path, req: &Value) -> Answer {
        let rel = s(req, "path").or(s(req, "recipe")).ok_or_else(|| fail("brief needs path: the recipe it is for"))?.trim_start_matches("./");
        inside(root, rel)?;
        let mut all = read(root)?;
        let (set, met, drop) = (req.get("set").filter(|v| !v.is_null()), req.get("met").filter(|v| !v.is_null()), req.get("drop").filter(|v| !v.is_null()));
        let named = s(req, "asset").or(s(req, "figure")).map(str::to_string).or_else(|| all[rel].as_object().filter(|o| o.len() == 1).and_then(|o| o.keys().next().cloned()));
        if set.is_none() && met.is_none() && drop.is_none() {
            let Some(o) = all[rel].as_object() else { return Err(fail(format!("{rel} has no brief yet: {HOW}"))) };
            let made: Vec<Arc<Body>> = o.keys().filter_map(|n| self.thing(root, rel, Some(n)).ok()).collect();
            let st = self.brief_of(root, rel, &made)?;
            return Ok(json!({"brief": all[rel], "stands": st.map(|s| s.said())}));
        }
        let name = named.ok_or_else(|| fail("say which it is for: asset=\"SK_X\""))?;
        let mut mine: Map<String, Value> = all[rel][&name].as_object().cloned().unwrap_or_default();
        if let Some(set) = set {
            let set = set.as_object().ok_or_else(|| fail(HOW))?;
            for (k, v) in set {
                let v = match k.as_str() {
                    "reference" => { let r = v.as_str().ok_or_else(|| fail("reference is a picture in the worktree"))?; if !inside(root, r)?.is_file() { return Err(fail(format!("reference {r} is not there"))) } json!(r) }
                    "must" => {
                        let list: Vec<&str> = v.as_array().into_iter().flatten().filter_map(Value::as_str).map(str::trim).filter(|t| t.len() > 2).collect();
                        if list.is_empty() || list.len() != v.as_array().map_or(0, Vec::len) { return Err(fail("must is a list of what has to be there, each in a few words: [\"halo ring behind the head\"]")) }
                        // Added to those there are: none is lost by leaving it out.
                        let mut now = mine.get("must").and_then(Value::as_array).cloned().unwrap_or_default();
                        for t in list { if !now.iter().any(|m| m["what"].as_str().is_some_and(|w| same(w, t))) { now.push(must(t)) } }
                        json!(now)
                    }
                    "size" => { let a = v.as_array().filter(|a| a.len() == 3).ok_or_else(|| fail("size is [wide, deep, high] in metres"))?; for x in a { number(x, "size")?; } v.clone() }
                    "tris" => json!(number(v, "tris")? as u64),
                    "clips" => { let a: Vec<&str> = v.as_array().into_iter().flatten().filter_map(Value::as_str).collect(); if a.is_empty() { return Err(fail("clips is a list of names: [\"Walk\"]")) } json!(a) }
                    "score" => {
                        let o = v.as_object().cloned().or_else(|| v.as_f64().map(|x| Map::from_iter([("all".to_string(), json!(x as i64))]))).ok_or_else(|| fail("score is {\"all\": 70, \"shape\": 80}, of 100"))?;
                        for (k, x) in &o { if !["all", "shape", "colour", "detail", "light"].contains(&k.as_str()) || !(1. ..=95.).contains(&x.as_f64().unwrap_or(0.)) { return Err(fail("score holds all, shape, colour, detail or light, each 1 to 95")) } }
                        json!(o)
                    }
                    k => return Err(fail(format!("a brief has no {k:?}: {HOW}"))),
                };
                mine.insert(k.clone(), v);
            }
            if mine.contains_key("score") && !mine.contains_key("reference") { return Err(fail("score needs reference: the picture it is scored beside")) }
            if mine.get("must").is_none() && mine.get("score").is_none() && mine.get("clips").is_none() && mine.get("size").is_none() { return Err(fail(format!("this brief asks for nothing that could be missing. {HOW}"))) }
        }
        let list = |m: &Map<String, Value>| m.get("must").and_then(Value::as_array).cloned().unwrap_or_default();
        if let Some(met) = met {
            let o = met.as_object().ok_or_else(|| fail("met is {\"must-have\": {\"part\": \"halo\"}}: the proof is a part, material, bone, clip, or region of the match"))?;
            let b = self.thing(root, rel, Some(&name))?;
            let mut l = list(&mine);
            let r = mine.get("reference").and_then(Value::as_str).unwrap_or("").to_string();
            for (say, proof) in o {
                let i = which(&l, say)?;
                proven(&b, proof, &|| last_match(root, &b, &r)).map_err(|e| fail(format!("{}: {e}", l[i]["what"].as_str().unwrap_or(""))))?;
                l[i]["proof"] = proof.clone();
            }
            mine.insert("must".into(), json!(l));
        }
        if let Some(drop) = drop {
            let o = drop.as_object().ok_or_else(|| fail("drop is {\"must-have\": \"why it is not needed after all\"}"))?;
            let mut l = list(&mine);
            for (say, why) in o {
                let why = why.as_str().unwrap_or("");
                if crate::accept::says_nothing(why) { return Err(fail(format!("drop {say:?}: why {why:?} is no reason. Say what changed and who wanted it so: it stays in the brief, and your report repeats it"))) }
                let i = which(&l, say)?;
                l[i]["dropped"] = json!(why);
            }
            mine.insert("must".into(), json!(l));
        }
        if !all[rel].is_object() { all[rel] = json!({}) }
        all[rel][&name] = Value::Object(mine.clone());
        write_atomic(&root.join(FILE), (serde_json::to_string_pretty(&all).unwrap_or_default() + "\n").as_bytes()).map_err(|e| fail(format!("{FILE}: {e}")))?;
        let dropped: Vec<String> = list(&mine).iter().filter_map(|m| Some(format!("{}: {}", m["what"].as_str()?, m["dropped"].as_str()?))).collect();
        let open = list(&mine).iter().filter(|m| m.get("proof").is_none() && m.get("dropped").is_none()).count();
        let mut v = json!({"asset": name, "file": FILE, "must": list(&mine).len(), "open": open, "next": if open > 0 { "make them; then met={must-have: {\"part\" | \"material\" | \"bone\" | \"clip\" | \"region\": name}}. art_export waits for all of them" } else { "art_review" }});
        if !dropped.is_empty() { v["dropped"] = json!(dropped) }
        Ok(v)
    }
}
