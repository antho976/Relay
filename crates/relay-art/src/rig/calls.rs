//! The calls about things that move: what a figure is and what is wrong with it (`rig`), a strip
//! of pictures (`film`), and a file read in and written out as one a game takes (`convert`). Each
//! takes a file (`.glb`, `.fbx`) or a recipe's figure.

use super::film::{self, Paint};
use super::{motion, Figure};
use crate::service::{fail, inside, write_atomic, Service};
use crate::view;
use crate::want::{enough, Left, Want};
use serde_json::{json, Value};
use std::cell::RefCell;
use std::path::Path;
use std::sync::Arc;

/// The most pixels a strip from `film` holds: frames times views times a cell squared.
const FILM_PIXELS: f64 = 8_000_000.;

type Answer = Result<Value, Value>;

fn s<'a>(req: &'a Value, k: &str) -> Option<&'a str> {
    req.get(k).and_then(Value::as_str)
}

fn names(v: Option<&Value>) -> Vec<String> {
    match v {
        Some(Value::String(s)) => s.split(',').map(|s| s.trim().to_string()).collect(),
        Some(Value::Array(a)) => a.iter().filter_map(|v| v.as_str().map(str::to_string)).collect(),
        _ => Vec::new(),
    }
}

fn numbers(v: Option<&Value>) -> Vec<f32> {
    v.and_then(Value::as_array).map(|a| a.iter().filter_map(|x| x.as_f64().map(|x| x as f32)).collect()).unwrap_or_default()
}

pub fn is_figure_file(path: &str) -> bool {
    let p = path.to_lowercase();
    p.ends_with(".glb") || p.ends_with(".fbx")
}

impl Figure {
    /// Turned round Z and made larger, bones, skin and clips alike.
    pub fn turned(&self, degrees: f32, scale: f32) -> Figure {
        use super::math::{axis, qmul, turn};
        use relay_mesh::math::mul;
        let q = axis([0., 0., 1.], degrees.to_radians());
        let mut f = self.clone();
        let one = |j: &super::Joint, t: &mut super::math::Trs| {
            t.t = mul(t.t, scale);
            if j.parent.is_none() {
                (t.t, t.r) = (turn(q, t.t), qmul(q, t.r));
            }
        };
        f.joints.iter_mut().for_each(|j| { let k = j.clone(); one(&k, &mut j.rest) });
        for frame in f.clips.iter_mut().flat_map(|c| &mut c.frames) {
            self.joints.iter().zip(frame).for_each(|(j, t)| one(j, t));
        }
        f.mesh.positions = Arc::new(self.mesh.positions.iter().map(|p| turn(q, mul(*p, scale))).collect());
        if let Some(n) = self.mesh.v3s("normal") {
            f.mesh.set_layer("normal", relay_mesh::Domain::Corner, relay_mesh::Data::V3(Arc::new(n.iter().map(|n| turn(q, *n)).collect())));
        }
        f.morphs.iter_mut().flat_map(|m| &mut m.moves).for_each(|(_, d)| *d = turn(q, mul(*d, scale)));
        f
    }

    /// The clip named, or the only one; an error that says which there are.
    pub fn need(&self, clip: Option<&str>) -> Result<&super::Clip, String> {
        let all: Vec<&str> = self.clips.iter().map(|c| c.name.as_str()).collect();
        match clip {
            Some(n) => self.clip(n).ok_or_else(|| format!("no clip named {n}; it has {}", all.join(", "))),
            None if self.clips.len() == 1 => Ok(&self.clips[0]),
            None if all.is_empty() => Err("it has no clips".into()),
            None => Err(format!("name a clip: {}", all.join(", "))),
        }
    }
}

impl Service {
    /// A file's or a recipe's figure. A file's is kept while the file does not change.
    pub fn figure(&self, root: &Path, rel: &str, name: Option<&str>) -> Result<Arc<Figure>, Value> {
        self.figure_for(root, rel, name, &Want::All, &Default::default())
    }

    /// The same, as much of a recipe's as `want` says; what is left out of it is put in `left`.
    pub(crate) fn figure_for(&self, root: &Path, rel: &str, name: Option<&str>, want: &Want, left: &RefCell<Left>) -> Result<Arc<Figure>, Value> {
        if !is_figure_file(rel) {
            return self.made(root, rel, name, want, left);
        }
        let p = inside(root, rel)?;
        let bad = |e: std::io::Error| fail(format!("{rel}: {e}"));
        let meta = std::fs::metadata(&p).map_err(bad)?;
        let key = (p.clone(), meta.len(), meta.modified().ok());
        let mut kept = self.figures.lock().unwrap_or_else(|e| e.into_inner());
        if let Some(i) = kept.iter().position(|(k, _)| *k == key) {
            let hit = kept.remove(i);
            kept.insert(0, hit);
            return Ok(kept[0].1.clone());
        }
        drop(kept);
        let stem = p.file_stem().and_then(|s| s.to_str()).unwrap_or("figure").to_string();
        let f = Arc::new(Figure::read(&std::fs::read(&p).map_err(bad)?, &stem).map_err(|e| fail(format!("{rel}: {e}")))?);
        let mut kept = self.figures.lock().unwrap_or_else(|e| e.into_inner());
        kept.insert(0, (key, f.clone()));
        kept.truncate(4);
        Ok(f)
    }

    pub(crate) fn op_rig(&self, root: &Path, req: &Value) -> Answer {
        enough(s(req, "clip").map_or(Want::All, |c| Want::of(Some(c))), |want, left| self.rig(root, req, want, left))
    }

    fn rig(&self, root: &Path, req: &Value, want: &Want, left: &RefCell<Left>) -> Answer {
        let rel = s(req, "path").ok_or_else(|| fail("rig needs path: a .glb, an .fbx or a recipe"))?;
        let f = self.figure_for(root, rel, s(req, "figure"), want, left)?;
        if let Some(c) = s(req, "clip") {
            let c = f.need(Some(c)).map_err(fail)?;
            let mut m = motion::measure(&f.unhaired(), c);
            super::broken::with(&mut m.findings, super::broken::one(&f, c));
            if let Some(i) = f.clips.iter().position(|x| x.name == c.name) { m.findings.extend(super::swing::wild(&f, i)) }
            m.ok = !m.findings.iter().any(|f| f.severity == crate::check::Severity::Error);
            let mut v = serde_json::to_value(&m).unwrap_or_default();
            let (bones, gaps) = (names(req.get("bones")), req.get("contacts").and_then(Value::as_array).cloned().unwrap_or_default());
            if !bones.is_empty() || !gaps.is_empty() {
                let mut times = numbers(req.get("times"));
                if times.is_empty() && !bones.is_empty() {
                    times = (0..9).map(|i| c.length() * i as f32 / 8.).collect();
                }
                let t = motion::track(&f, c, &bones, &times, &gaps).map_err(fail)?;
                v["track"] = t;
            }
            let told = super::watch::events(&f, c);
            if !told.is_empty() { v["events"] = json!(told); }
            if req.get("timing") == Some(&json!(true)) { v["timing"] = json!(super::watch::timing(&f, c)); }
            // The answer came: `ok` of the call is not the clip's.
            v["clip_ok"] = v["ok"].take();
            v["ok"] = json!(true);
            return Ok(v);
        }
        Ok(self.said(&f, req.get("tree") == Some(&json!(true))))
    }

    /// A figure in a few lines: its size, its faults, a line a clip.
    pub fn said(&self, f: &Figure, tree: bool) -> Value {
        use rayon::prelude::*;
        let r3 = |v: [f32; 3]| v.map(|x| (x * 1e3).round() / 1e3);
        let mut findings = super::check::check(f);
        let (still, moving) = super::broken::all(f);
        super::broken::with(&mut findings, still);
        // Strips of hair are open sheets beside the body: no hand is in it for being behind one.
        let own = f.unhaired();
        let clips: Vec<Value> = f.clips.par_iter().zip(moving).enumerate().map(|(i, (c, seen))| {
            let mut m = motion::measure(&own, c);
            super::broken::with(&mut m.findings, seen);
            m.findings.extend(super::swing::wild(f, i));
            m.ok = !m.findings.iter().any(|f| f.severity == crate::check::Severity::Error);
            let mut v = json!({"clip": m.clip, "seconds": m.seconds, "fps": m.fps, "ok": m.ok});
            if m.looped { v["looped"] = json!(true); }
            if let Some(g) = m.ground_speed { v["ground_speed"] = json!(g); }
            if let Some(g) = m.goes { v["goes"] = json!(g); }
            if let Some(g) = m.turn_rate { v["turn_rate"] = json!(g); }
            if !m.findings.is_empty() { v["findings"] = json!(m.findings); }
            v
        }).collect();
        let mut v = json!({
            "figure": f.name, "bones": f.joints.len(), "tris": f.mesh.faces(), "materials": f.mats, "rig_ok": !findings.iter().any(|f| f.severity == crate::check::Severity::Error),
            "findings": findings, "clips": clips,
        });
        if let Some((lo, hi)) = f.mesh.bounds() {
            v["min"] = json!(r3(lo));
            v["max"] = json!(r3(hi));
        }
        if !f.morphs.is_empty() {
            v["face_shapes"] = json!(f.morphs.iter().map(|m| &m.name).collect::<Vec<_>>());
        }
        let owed = super::taken::owed(f);
        if !owed.is_empty() { v["credits"] = json!(owed) }
        let holds = super::holds::said(f);
        if !holds.is_empty() { v["holds"] = json!(holds); }
        if tree || f.joints.len() <= 90 {
            // Each bone with what it hangs on said once: `spine_01 (pelvis)`.
            let g = super::globals(&f.joints, &f.rest());
            v["tree"] = json!(f.joints.iter().zip(&g).map(|(j, g)| format!("{} < {} [{:.2} {:.2} {:.2}]", j.name, j.parent.map_or("-", |p| &f.joints[p].name), g.t[0], g.t[1], g.t[2])).collect::<Vec<_>>());
        }
        v
    }

    pub(crate) fn op_film(&self, root: &Path, req: &Value) -> Answer {
        let clip = s(req, "clip");
        enough(if clip.is_some() || req.get("rest") == Some(&json!(true)) { Want::of(clip) } else { Want::All }, |want, left| self.film(root, req, want, left))
    }

    fn film(&self, root: &Path, req: &Value, want: &Want, left: &RefCell<Left>) -> Answer {
        let rel = s(req, "path").ok_or_else(|| fail("film needs path: a .glb, an .fbx or a recipe"))?;
        if let Some(fx) = self.effect_named(root, rel, s(req, "figure"))? {
            return self.effect_look(root, rel, &fx, req, true);
        }
        let f = self.figure_for(root, rel, s(req, "figure"), want, left)?;
        let still = s(req, "clip").is_none() && (f.clips.is_empty() || req.get("rest") == Some(&json!(true)));
        let clip = if still { None } else { Some(f.need(s(req, "clip")).map_err(fail)?) };
        let paint: Paint = serde_json::from_value(req.get("paint").cloned().unwrap_or(json!("materials"))).map_err(|_| fail("paint is materials, weights or bones"))?;
        let mut views = names(req.get("views"));
        if views.is_empty() {
            views = if still { vec!["front".into(), "side".into(), "35".into()] } else { vec!["side".into(), "front".into()] };
        }
        let views = views.iter().map(|v| film::sight(v).ok_or_else(|| fail(format!("{v}: a view is front, side, top, back, solid, or degrees to turn it")))).collect::<Result<Vec<_>, _>>()?;
        // A bone, or a bone and how much of what is round it.
        let near = match req.get("near") {
            None | Some(Value::Null) => None,
            Some(v) => {
                let (n, r) = match v { Value::Array(a) => (a.first().and_then(Value::as_str), a.get(1).and_then(Value::as_f64)), v => (v.as_str(), None) };
                let n = n.ok_or_else(|| fail("near is a bone, or [bone, metres]: \"hand_r\", [\"head\", 0.25]"))?;
                Some((f.joint(n).ok_or_else(|| fail(format!("no bone named {n}")))?, r.map_or(0., |r| r.clamp(0.01, 100.)) as f32))
            }
        };
        let mut times = numbers(req.get("times"));
        let Some(end) = clip.map(|c| c.length()) else {
            let sheet = film::strip(&f, None, &film::Ask { paint, views, cell: req.get("size").and_then(Value::as_u64).unwrap_or(480).clamp(64, 1400) as u32, times: vec![0.], trails: Vec::new(), tips: Vec::new(), onion: false, follow: false, only: None, near, open: 0. });
            return self.shown(root, &f.name, "rest", &sheet, req);
        };
        // How much of a picture's time the lens is open.
        let shutter = match req.get("shutter") {
            None | Some(Value::Null) => 0.,
            Some(Value::Bool(b)) => *b as u32 as f32 * 0.5,
            Some(v) => v.as_f64().filter(|x| (0. ..=4.).contains(x)).ok_or_else(|| fail(format!("shutter is how much of a frame the lens is open, 0 to 4 (.5 as a film has it), not {v}")))? as f32,
        };
        if req.get("video") == Some(&json!(true)) {
            return self.moving(root, &f, clip, end, paint, views, near, shutter, req);
        }
        if times.is_empty() {
            let n = req.get("frames").and_then(Value::as_u64).unwrap_or(8).clamp(1, 32) as usize;
            let (a, b) = match numbers(req.get("between"))[..] { [a, b] => (a, b), _ => (0., end) };
            times = (0..n).map(|i| if n == 1 { a } else { a + (b - a) * i as f32 / (n - 1) as f32 }).collect();
        }
        times.truncate(32);
        // "hand_r.tip" is the hand and the far end of what it holds.
        let asked = names(req.get("trails"));
        let trails = asked.iter().map(|b| { let b = b.trim_end_matches(".tip"); f.joint(b).ok_or_else(|| fail(format!("no bone named {b}"))) }).collect::<Result<Vec<_>, _>>()?;
        let tips = asked.iter().zip(&trails).map(|(b, j)| b.ends_with(".tip").then(|| super::watch::tip(&f, *j)).flatten()).collect();
        let onion = req.get("onion") == Some(&json!(true));
        let asked = req.get("size").and_then(Value::as_u64).unwrap_or(260).clamp(64, 1024) as u32;
        if views.len() > 6 {
            return Err(fail(format!("{} views; a strip shows at most 6", views.len())));
        }
        // At most about 8 million pixels in all, so a strip stays a picture a model can read.
        let fits = ((FILM_PIXELS / (if onion { 1 } else { times.len() } * views.len()).max(1) as f64).sqrt() as u32).saturating_sub(2).max(64);
        let cell = asked.min(fits);
        let sheet = film::strip(&f, clip, &film::Ask { paint, views, cell, times, trails, tips, onion, follow: req.get("follow") == Some(&json!(true)), only: None, near, open: shutter / 30. });
        let mut v = self.shown(root, &f.name, clip.map_or("rest", |c| &c.name), &sheet, req)?;
        if cell < asked {
            v["size"] = json!(cell);
            v["note"] = json!(format!("each picture is {cell} px, not {asked}: so many frames and views at that size would be too large a strip"));
        }
        Ok(v)
    }

    /// The clip whole, at the pace it is played at, as a film; and what is shown of it to an agent.
    #[allow(clippy::too_many_arguments)]
    fn moving(&self, root: &Path, f: &Figure, clip: Option<&super::Clip>, end: f32, paint: Paint, views: Vec<relay_solid::Sight>, near: Option<(usize, f32)>, shutter: f32, req: &Value) -> Answer {
        let views: Vec<_> = views.into_iter().take(3).collect();
        // No more than what a sheet of them all leaves room for in memory.
        let fps = if end > 8. { 15. } else { 30f32 };
        let n = ((end * fps).round() as usize).clamp(2, 300);
        let fps = if end > 0. { n as f32 / end } else { fps };
        let times: Vec<f32> = (0..n).map(|i| end * i as f32 / n as f32).collect();
        let most = ((48e6 / (n * views.len()) as f64).sqrt() as u32).clamp(96, 720);
        let cell = req.get("size").and_then(Value::as_u64).unwrap_or(420).clamp(96, 720) as u32;
        let sheet = film::strip(f, clip, &film::Ask { paint, views, cell: cell.min(most), times, trails: Vec::new(), tips: Vec::new(), onion: false, follow: req.get("follow") == Some(&json!(true)), only: None, near, open: shutter / fps });
        let [_, _, w, h] = sheet.panes[0].area.map(|x| x as usize);
        let frames: Vec<Vec<u8>> = sheet.panes.iter().map(|p| {
            let (x, y) = (p.area[0] as usize, p.area[1] as usize);
            (0..h).flat_map(|r| { let a = ((y + r) * sheet.width as usize + x) * 4; sheet.rgba[a..a + w * 4].as_chunks::<4>().0.iter().flat_map(|p| [p[0], p[1], p[2]]) }).collect()
        }).collect();
        let what = clip.map_or("rest", |c| &c.name);
        let plain = |s: &str| s.chars().map(|c| if c.is_alphanumeric() || c == '_' || c == '-' { c } else { '_' }).collect::<String>();
        let stem = format!(".relay-art/views/{}.{}", plain(&f.name), plain(what));
        let film = crate::video::Film { frames: &frames, size: [w, h], fps };
        let room = inside(root, ".relay-art/views")?;
        std::fs::create_dir_all(&room).map_err(|e| fail(format!("{}: {e}", room.display())))?;
        let e = crate::video::encode(&film, false, &room);
        let (small, size) = crate::video::strip(&film, 8, 1024);
        let (mut path, see) = (format!("{stem}{}", if e.end == ".png" { ".film.png" } else { e.end }), format!("{stem}.png"));
        for (p, b) in [(&path, &e.bytes), (&see, &crate::video::png_rgb(&small, size))] {
            write_atomic(&inside(root, p)?, b).map_err(|e| fail(format!("{p}: {e}")))?;
        }
        if let Some(out) = s(req, "out") {
            if !out.ends_with(&path[path.len() - 4..]) { return Err(fail(format!("out is a {} file here, not {out}{}", &path[path.len() - 4..], e.note.as_ref().map_or(String::new(), |n| format!(": {n}"))))) }
            write_atomic(&inside(root, out)?, &e.bytes).map_err(|e| fail(format!("{out}: {e}")))?;
            path = out.to_string();
        }
        let mut v = json!({"figure": f.name, "clip": what, "video": path, "path": see, "frames": n, "fps": (fps * 100.).round() / 100., "seconds": end, "width": size[0], "height": size[1], "tokens": (size[0] * size[1]).div_ceil(750)});
        if let Some(n) = e.note {
            v["note"] = json!(n);
        }
        Ok(v)
    }

    fn shown(&self, root: &Path, name: &str, what: &str, sheet: &view::Sheet, req: &Value) -> Answer {
        let plain = |s: &str| s.chars().map(|c| if c.is_alphanumeric() || c == '_' || c == '-' { c } else { '_' }).collect::<String>();
        let rel = match s(req, "out") {
            Some(o) if !o.to_lowercase().ends_with(".png") => return Err(fail(format!("out is a .png inside the worktree, not {o}; an .mp4 with video=true"))),
            Some(o) => o.to_string(),
            None => format!(".relay-art/views/{}.{}.png", plain(name), plain(what)),
        };
        write_atomic(&inside(root, &rel)?, &view::png(sheet)).map_err(|e| fail(format!("{rel}: {e}")))?;
        Ok(json!({"figure": name, "clip": what, "path": rel, "width": sheet.width, "height": sheet.height, "tokens": view::tokens(sheet)}))
    }

    pub(crate) fn op_convert(&self, root: &Path, req: &Value) -> Answer {
        let rel = s(req, "path").ok_or_else(|| fail("convert needs path"))?;
        let out = s(req, "out").filter(|o| o.ends_with(".glb")).ok_or_else(|| fail("convert needs out, a .glb inside the worktree"))?;
        let mut f = (*self.figure(root, rel, s(req, "figure"))?).clone();
        let n = |k: &str, d: f64| req.get(k).and_then(Value::as_f64).unwrap_or(d) as f32;
        let (turn, scale) = (n("turn", 0.), n("scale", 1.));
        if scale <= 0. {
            return Err(fail("scale is more than 0"));
        }
        if turn != 0. || scale != 1. {
            f = f.turned(turn, scale);
        }
        let keep = names(req.get("clips"));
        if !keep.is_empty() {
            for k in &keep {
                f.need(Some(k)).map_err(fail)?;
            }
            f.clips.retain(|c| keep.contains(&c.name));
        }
        let bytes = super::glb::write(&f);
        write_atomic(&inside(root, out)?, &bytes).map_err(|e| fail(format!("{out}: {e}")))?;
        let mut v = self.said(&f, false);
        v.as_object_mut().map(|o| o.remove("tree"));
        v["written"] = json!(out);
        v["bytes"] = json!(bytes.len());
        Ok(v)
    }
}
