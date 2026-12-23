//! `art_snap`: what a recipe makes, kept as numbers and small pictures, so that the next look says
//! what an edit changed anywhere, also where nobody meant to. The same against git's HEAD.

use super::body::Body;
use super::matching::plain;
use super::measure::{box_of, cm};
use super::s;
use super::see::{eye, photo, Light, Paper, Photo};
use crate::service::{fail, inside, names, write_atomic, Service};
use rayon::prelude::*;
use relay_mesh::math::{len, sub};
use serde_json::{json, Value};
use std::io::Read;
use std::path::Path;
use std::sync::Arc;
use std::time::{Duration, Instant};

type Answer = Result<Value, Value>;

const THUMB: usize = 144;
/// Snapshots of one recipe that are kept.
const KEEP: usize = 8;

/// A thing's numbers, and its picture.
struct Print {
    name: String,
    said: Value,
    thumb: Photo,
}

fn r(x: f32) -> f64 {
    (x as f64 * 1e4).round() / 1e4
}

fn print(b: &Body) -> Result<Print, String> {
    let st = b.stand(None)?;
    let (lo, hi) = b.mesh.bounds().unwrap_or_default();
    let parts: Vec<Value> = b.parts.iter().filter(|p| !p.tris.is_empty()).map(|p| {
        let (a, c) = box_of(&st, &p.tris);
        json!([p.name, p.mat, p.tris.len(), [r((a[0] + c[0]) / 2.), r((a[1] + c[1]) / 2.), r((a[2] + c[2]) / 2.)], [r(c[0] - a[0]), r(c[1] - a[1]), r(c[2] - a[2])]])
    }).collect();
    // A clip as where some of the bones are at five moments of it.
    let clips: Vec<Value> = b.figure.iter().flat_map(|f| f.clips.iter().map(move |c| {
        let mut h = blake3::Hasher::new();
        for i in 0..5 {
            let bones = crate::rig::globals(&f.joints, &c.at(c.length() * i as f32 / 4.));
            bones.iter().for_each(|g| g.t.iter().for_each(|x| { h.update(&((x * 2000.).round() as i32).to_le_bytes()); }));
        }
        json!([c.name, r(c.length()), h.finalize().to_hex()[..12]])
    })).collect();
    let cam = eye(&st, 35., 14., [THUMB, THUMB], 0.9);
    let thumb = photo(b, &st, &cam, [THUMB, THUMB], 2, Light::default());
    Ok(Print { name: b.name.clone(), said: json!({"name": b.name, "key": crate::cache::hex(&b.key), "tris": b.mesh.faces(), "lo": lo.map(r), "hi": hi.map(r), "parts": parts, "clips": clips}), thumb })
}

/// One line of what changed: not meant, how much, what is said, and before and after.
type Row<'a> = (bool, f32, Value, Option<(&'a Print, &'a Print)>);

/// How much of what is seen in either picture is another in the two, from 0 to 1.
fn unlike(a: &Photo, b: &Photo) -> f32 {
    let (mut odd, mut all) = (0u32, 0u32);
    for (p, q) in a.rgba.iter().zip(&b.rgba) {
        if p[3] < 128 && q[3] < 128 { continue }
        all += 1;
        odd += u32::from((p[3] < 128) != (q[3] < 128) || (0..3).any(|k| p[k].abs_diff(q[k]) > 14));
    }
    odd as f32 / all.max(1) as f32
}

/// What is another between two prints of one thing, in words.
fn told(a: &Value, b: &Value, unlike: f32) -> Vec<String> {
    let mut out = Vec::new();
    let num = |v: &Value, k: usize| v[k].as_f64().unwrap_or(0.) as f32;
    let size = |v: &Value| -> [f32; 3] { std::array::from_fn(|k| num(&v["hi"], k) - num(&v["lo"], k)) };
    let (x, y) = (size(a), size(b));
    let whole = x.iter().chain(&y).copied().fold(1e-6f32, f32::max);
    for (k, side) in ["wide", "deep", "high"].iter().enumerate() {
        if (x[k] - y[k]).abs() > whole * 0.003 { out.push(format!("{} to {} cm {side}", cm(x[k]), cm(y[k]))) }
    }
    if a["tris"] != b["tris"] { out.push(format!("{} to {} triangles", a["tris"], b["tris"])) }
    let list = |v: &Value| v["parts"].as_array().cloned().unwrap_or_default();
    let (pa, pb) = (list(a), list(b));
    let find = |l: &[Value], n: &Value| l.iter().find(|p| p[0] == *n).cloned();
    let name = |p: &Value| p[0].as_str().unwrap_or("").to_string();
    let gone: Vec<String> = pa.iter().filter(|p| find(&pb, &p[0]).is_none()).map(name).collect();
    let new: Vec<String> = pb.iter().filter(|p| find(&pa, &p[0]).is_none()).map(name).collect();
    let few = |v: Vec<String>| if v.len() > 4 { format!("{} and {} more", v[..3].join(", "), v.len() - 3) } else { v.join(", ") };
    if !gone.is_empty() { out.push(format!("gone: {}", few(gone))) }
    if !new.is_empty() { out.push(format!("new: {}", few(new))) }
    let mut moved: Vec<(f32, String)> = Vec::new();
    for p in &pa {
        let Some(q) = find(&pb, &p[0]) else { continue };
        let v3 = |v: &Value| -> [f32; 3] { std::array::from_fn(|k| num(v, k)) };
        let d = len(sub(v3(&p[3]), v3(&q[3])));
        let g = (0..3).map(|k| num(&q[4], k) - num(&p[4], k)).max_by(|a, b| a.abs().total_cmp(&b.abs())).unwrap_or(0.);
        if g.abs() > whole * 0.004 { moved.push((g.abs(), format!("{} is {} cm {}", name(p), cm(g.abs()), if g > 0. { "larger" } else { "smaller" }))) }
        else if d > whole * 0.004 { moved.push((d, format!("{} moved {} cm", name(p), cm(d)))) }
        if p[1] != q[1] { moved.push((whole, format!("{} is {} now, not {}", name(p), q[1].as_str().unwrap_or(""), p[1].as_str().unwrap_or("")))) }
    }
    moved.sort_by(|a, b| b.0.total_cmp(&a.0));
    out.extend(moved.into_iter().take(4).map(|m| m.1));
    let clips = |v: &Value| v["clips"].as_array().cloned().unwrap_or_default();
    let (ca, cb) = (clips(a), clips(b));
    for c in &ca {
        match find(&cb, &c[0]) {
            None => out.push(format!("clip {} gone", name(c))),
            Some(d) if d[1] != c[1] => out.push(format!("clip {} {} to {} s", name(c), c[1], d[1])),
            Some(d) if d[2] != c[2] => out.push(format!("clip {} moves otherwise", name(c))),
            _ => {}
        }
    }
    cb.iter().filter(|c| find(&ca, &c[0]).is_none()).for_each(|c| out.push(format!("clip {} new", name(c))));
    if out.is_empty() {
        if unlike < 0.002 { return out }
        out.push("its look only".into());
    }
    out.push(format!("{}% of its picture", (unlike * 100.).round().max(1.)));
    out
}

/// The text of a recipe as git's HEAD has it.
fn head(root: &Path, rel: &str) -> Result<String, String> {
    let mut c = std::process::Command::new("git").arg("-C").arg(root).args(["show", "--no-textconv"]).arg(format!("HEAD:./{rel}"))
        .stdin(std::process::Stdio::null()).stdout(std::process::Stdio::piped()).stderr(std::process::Stdio::null()).spawn().map_err(|e| format!("git: {e}"))?;
    let mut from = c.stdout.take().ok_or("git: no output")?;
    let read = std::thread::spawn(move || { let mut b = Vec::new(); from.by_ref().take(8 << 20).read_to_end(&mut b).map(|_| b) });
    let from = Instant::now();
    // One that never ends, as on a lost network disk, is stopped.
    let ok = loop {
        match c.try_wait() {
            Ok(Some(s)) => break s.success(),
            Ok(None) if from.elapsed() < Duration::from_secs(10) => std::thread::sleep(Duration::from_millis(3)),
            _ => { let _ = c.kill(); let _ = c.wait(); return Err("git did not answer".into()) }
        }
    };
    let b = read.join().map_err(|_| "git: no output".to_string())?.map_err(|e| e.to_string())?;
    if !ok { return Err(format!("git's HEAD has no {rel}: commit it once, or compare with a snapshot")) }
    String::from_utf8(b).map_err(|_| format!("{rel} in HEAD is not text"))
}

impl Service {
    fn prints(&self, root: &Path, rel: &str, text: &str, only: &[String]) -> Result<Vec<Print>, Value> {
        let (recipe, out, _) = self.engine.build_in(Some(root), rel, text, only).map_err(|e| json!({"ok": false, "error": e}))?;
        let mut all: Vec<Arc<Body>> = out.iter().map(|o| Body::asset(&o.built, recipe.assets.iter().find(|a| a.name == o.name), text)).collect();
        all.extend(self.bodies(root, &recipe, only)?.iter().map(|m| Body::figure(m, recipe.figures.iter().find(|f| f.name == m.figure.name), text)));
        all.par_iter().map(|b| print(b)).collect::<Result<_, String>>().map_err(fail)
    }

    fn snaps(root: &Path, rel: &str) -> Result<(std::path::PathBuf, Vec<Value>), Value> {
        let dir = inside(root, &format!(".relay-art/snap/{}", plain(rel.trim_end_matches(".star"))))?;
        let all: Value = std::fs::read(dir.join("snaps.json")).ok().and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default();
        Ok((dir, all.as_array().cloned().unwrap_or_default()))
    }

    fn kept(dir: &Path, snap: &Value) -> Vec<Print> {
        snap["things"].as_array().into_iter().flatten().filter_map(|t| {
            let name = t["name"].as_str()?;
            let bytes = std::fs::read(dir.join(format!("{}-{}.png", snap["id"], plain(name)))).ok();
            let p = bytes.and_then(|b| crate::render::material::Picture::read(&b).ok());
            let rgba = p.filter(|p| p.whole().0 == THUMB && p.whole().1 == THUMB).map_or_else(|| vec![[0; 4]; THUMB * THUMB], |p| p.whole().2.as_chunks::<4>().0.to_vec());
            Some(Print { name: name.into(), said: t.clone(), thumb: Photo { w: THUMB, h: THUMB, rgba } })
        }).collect()
    }

    /// Two states of a recipe beside each other: rows of what changed, and a sheet of it.
    fn changes(root: &Path, rel: &str, then: &[Print], now: &[Print], meant: &[String]) -> Answer {
        let mut rows: Vec<Row> = Vec::new();
        let mut same = 0;
        for a in then {
            let Some(b) = now.iter().find(|b| b.name == a.name) else { rows.push((true, 1., json!({"of": a.name, "change": "gone"}), None)); continue };
            if a.said["key"] == b.said["key"] { same += 1; continue }
            let d = unlike(&a.thumb, &b.thumb);
            let t = told(&a.said, &b.said, d);
            if t.is_empty() { same += 1; continue }
            let stray = !meant.is_empty() && !meant.contains(&a.name);
            let mut v = json!({"of": a.name, "change": t.join("; ")});
            if stray { v["not_meant"] = json!(true) }
            rows.push((stray, d, v, Some((a, b))));
        }
        for b in now.iter().filter(|b| then.iter().all(|a| a.name != b.name)) { rows.push((false, 0., json!({"of": b.name, "change": "new"}), None)) }
        rows.sort_by(|a, b| b.0.cmp(&a.0).then(b.1.total_cmp(&a.1)));
        let mut v = json!({"same": same, "changed": rows.iter().take(16).map(|r| r.2.clone()).collect::<Vec<_>>()});
        if rows.len() > 16 { v["more"] = json!(rows.len() - 16) }
        let still: Vec<&String> = meant.iter().filter(|m| !rows.iter().any(|r| r.2["of"] == json!(m))).collect();
        if !still.is_empty() { v["meant_and_same"] = json!(still) }
        let shown: Vec<(&Print, &Print)> = rows.iter().filter_map(|r| r.3).take(6).collect();
        if !shown.is_empty() {
            let (cols, cell) = (shown.len().min(3), THUMB * 2 + 5);
            let mut p = Paper::new(cols * cell - 3, shown.len().div_ceil(3) * (THUMB + 11) - 2);
            for (i, (a, b)) in shown.iter().enumerate() {
                let (x, y) = (i % 3 * cell, i / 3 * (THUMB + 11));
                p.say(&format!("{} BEFORE", a.name.to_uppercase()), x as isize + 1, y as isize + 1, 1, [232, 234, 238, 255]);
                p.say("AFTER", (x + THUMB) as isize + 3, y as isize + 1, 1, [232, 234, 238, 255]);
                for (k, t) in [a, b].iter().enumerate() {
                    p.fill(x + k * (THUMB + 2), y + 9, THUMB, THUMB, [58, 60, 66, 255]);
                    p.put(&t.thumb, x + k * (THUMB + 2), y + 9);
                }
            }
            let out = format!(".relay-art/snap/{}.png", plain(rel.trim_end_matches(".star")));
            write_atomic(&inside(root, &out)?, &p.png()).map_err(|e| fail(format!("{out}: {e}")))?;
            v["path"] = json!(out);
            v["tokens"] = json!(p.tokens());
        }
        Ok(v)
    }

    /// Now against a snapshot (`"last"`, a label or an id) or git's `"HEAD"`.
    pub(crate) fn since(&self, root: &Path, rel: &str, with: &str, meant: &[String]) -> Answer {
        let (_, text) = Self::read_recipe(root, rel)?;
        let now = self.prints(root, rel, &text, &[])?;
        let mut v = if with == "HEAD" {
            let then = self.prints(root, rel, &head(root, rel).map_err(fail)?, &[])?;
            Self::changes(root, rel, &then, &now, meant)?
        } else {
            let (dir, all) = Self::snaps(root, rel)?;
            let one = if with == "last" { all.last() } else { all.iter().rev().find(|x| x["label"].as_str() == Some(with) || x["id"].as_u64().is_some_and(|i| with.parse() == Ok(i))) };
            let one = one.ok_or_else(|| fail(if all.is_empty() { format!("{rel} has no snapshot yet: art_snap(path) before the edit, or against=\"HEAD\"") } else { format!("no snapshot {with:?}: {}", all.iter().map(|x| x["label"].as_str().map_or_else(|| x["id"].to_string(), str::to_string)).collect::<Vec<_>>().join(", ")) }))?;
            Self::changes(root, rel, &Self::kept(&dir, one), &now, meant)?
        };
        v["against"] = json!(with);
        Ok(v)
    }

    pub(crate) fn op_snap(&self, root: &Path, req: &Value) -> Answer {
        let rel = s(req, "path").or(s(req, "recipe")).ok_or_else(|| fail("snap needs path: a recipe"))?;
        if crate::rig::calls::is_figure_file(rel) { return Err(fail("snap keeps what a recipe makes; a file is its own copy")) }
        let meant = names(req, "meant");
        let (_, text) = Self::read_recipe(root, rel)?;
        let (dir, mut all) = Self::snaps(root, rel)?;
        let with = s(req, "against").map(str::to_string).or_else(|| (!all.is_empty()).then(|| "last".into()));
        let mut v = with.map_or_else(|| Ok(json!({"first": true})), |w| self.since(root, rel, &w, &meant))?;
        if req.get("keep") == Some(&json!(false)) { return Ok(v) }
        let now = self.prints(root, rel, &text, &[])?;
        if now.is_empty() { return Err(fail(format!("{rel} makes nothing to keep: no asset has done()"))) }
        let things: Vec<Value> = now.iter().map(|p| p.said.clone()).collect();
        // Nothing is another: the last one stays, and its label may change.
        let last = all.last().filter(|l| l["things"] == json!(things)).and_then(|l| l["id"].as_u64());
        let id = last.unwrap_or_else(|| all.last().and_then(|l| l["id"].as_u64()).unwrap_or(0) + 1);
        let was = if last.is_some() { all.pop().map(|l| l["label"].clone()) } else { None };
        std::fs::create_dir_all(&dir).map_err(|e| fail(format!("{}: {e}", dir.display())))?;
        now.par_iter().try_for_each(|p| write_atomic(&dir.join(format!("{id}-{}.png", plain(&p.name))), &Paper::clear_png(&p.thumb))).map_err(|e| fail(e.to_string()))?;
        all.push(json!({"id": id, "label": s(req, "label").map(|l| json!(l)).or(was), "things": things}));
        while all.len() > KEEP {
            let old = all.remove(0);
            for t in old["things"].as_array().into_iter().flatten() {
                let _ = std::fs::remove_file(dir.join(format!("{}-{}.png", old["id"], plain(t["name"].as_str().unwrap_or("")))));
            }
        }
        write_atomic(&dir.join("snaps.json"), json!(all).to_string().as_bytes()).map_err(|e| fail(e.to_string()))?;
        v["kept"] = json!({"id": id, "things": now.len()});
        Ok(v)
    }
}
