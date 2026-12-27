//! Cloth (docs/ART.md, "Cloth"): pieces of a fabric dropped on things, hung, blown up or worn,
//! simulated until they lie still, then given a thickness and a hem. [`make`] is what a recipe's
//! `cloth.*` becomes; what fell is kept by everything it depended on, in memory and on disk, so
//! the simulation runs once however often the recipe is built.

pub mod fit;
pub mod hang;
pub mod hit;
pub mod pattern;
pub mod row;
pub mod sew;
pub mod solve;
pub mod sway;
pub mod trim;
pub mod wear;
pub mod worn;
pub mod slack;
pub mod tuck;
pub mod untangle;
pub mod apart;
mod vee;
pub mod in_c;

use crate::cache::Key;
use crate::rig::Figure;
use crate::recipe::{Cloth, CordOn, Cut, Fabric, Fall, Pin, Shape};
use crate::shapes::shape_mesh;
use crate::solid::{files_of, Files};
use hit::Wall;
use pattern::Pattern;
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use solve::*;
use std::collections::HashMap;
use std::path::PathBuf;
use std::sync::{Arc, Mutex, OnceLock};

/// Bumped when the simulation would come out another way: what is on disk is then not used. Assets
/// made with it are kept by `cache::ENGINE_VERSION`, which goes up with it.
const VERSION: &str = "cloth 40";
/// Half as wide a pocket behind the edge of a plate cloth lies across.
const POCKET: f64 = 0.018;
/// How many fallen cloths stay in memory.
const KEPT: usize = 64;

/// Each with how thick it is.
pub const FABRICS: &[(&str, Fabric, f64)] = &[
    ("cotton", Fabric { weight: 0.18, stretch: 3000., shear: 60., bend: 1.5e-5, air: 1.2 }, 0.0016),
    ("linen", Fabric { weight: 0.24, stretch: 4000., shear: 90., bend: 4e-5, air: 1.2 }, 0.002),
    ("wool", Fabric { weight: 0.38, stretch: 1500., shear: 60., bend: 9e-5, air: 1.2 }, 0.0045),
    ("silk", Fabric { weight: 0.08, stretch: 2500., shear: 25., bend: 2.5e-6, air: 1.8 }, 0.0008),
    ("satin", Fabric { weight: 0.17, stretch: 3500., shear: 45., bend: 6e-6, air: 1.3 }, 0.0012),
    ("denim", Fabric { weight: 0.42, stretch: 6000., shear: 250., bend: 1.6e-4, air: 1. }, 0.0024),
    ("canvas", Fabric { weight: 0.5, stretch: 8000., shear: 400., bend: 4e-4, air: 1. }, 0.0026),
    ("twill", Fabric { weight: 0.3, stretch: 5000., shear: 150., bend: 6e-5, air: 1.1 }, 0.002),
    ("knit", Fabric { weight: 0.34, stretch: 500., shear: 30., bend: 3e-5, air: 1.2 }, 0.004),
    ("velvet", Fabric { weight: 0.36, stretch: 3000., shear: 70., bend: 3.5e-5, air: 1.1 }, 0.003),
    ("felt", Fabric { weight: 0.45, stretch: 3000., shear: 300., bend: 3e-4, air: 1. }, 0.004),
    ("gauze", Fabric { weight: 0.05, stretch: 1800., shear: 15., bend: 1.5e-6, air: 2.4 }, 0.0006),
    ("suede", Fabric { weight: 0.6, stretch: 5000., shear: 500., bend: 4.5e-4, air: 0.8 }, 0.002),
    ("leather", Fabric { weight: 0.85, stretch: 7000., shear: 900., bend: 1.1e-3, air: 0.8 }, 0.003),
];

/// What is said of a cloth after it fell.
#[derive(Debug, Clone, Serialize, serde::Deserialize)]
pub struct Said {
    pub points: usize,
    /// The cloth's own time until it lay still, and how long that took to work out.
    pub seconds: f64,
    pub ms: f64,
    pub settled: bool,
    /// How fast it still moves, millimetres a second: the fastest hundredth.
    pub speed_mm: f64,
    /// How much longer its threads are than they were, per cent: the worst twentieth. On the slant all cloth gives.
    pub stretch: f64,
    /// How far any of it is inside what it lies on, in millimetres.
    pub inside_mm: f64,
    /// Places where it passes through itself.
    pub crossings: usize,
    /// What is wrong with it, with what to change; none when it is good.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub findings: Vec<Finding>,
}

/// Something wrong with how a cloth fell.
#[derive(Debug, Clone, Serialize, serde::Deserialize)]
pub struct Finding {
    pub message: String,
    pub fix: String,
    /// It would be seen: the asset fails its check.
    pub bad: bool,
}

impl Said {
    /// What a build says of it: numbers only, its findings are among the asset's.
    pub fn brief(&self) -> serde_json::Value {
        let mut v = serde_json::to_value(self).unwrap_or_default();
        v.as_object_mut().map(|o| o.remove("findings"));
        v
    }
}

/// A cloth where it came to rest: the middle of it, as one sheet.
pub struct Fallen {
    pub pattern: Pattern,
    pub said: Said,
}

type Slot = Arc<OnceLock<Result<Arc<Fallen>, String>>>;
type Held = Mutex<(HashMap<Key, (Slot, u64)>, u64)>;

fn held() -> &'static Held {
    static HELD: OnceLock<Held> = OnceLock::new();
    HELD.get_or_init(Default::default)
}

static DISK: Mutex<Option<PathBuf>> = Mutex::new(None);

/// Where fallen cloth is kept between runs; the daemon's cache folder.
pub fn keep_in(dir: PathBuf) {
    let dir = dir.join("cloth");
    if std::fs::create_dir_all(&dir).is_ok() {
        *DISK.lock().unwrap_or_else(|e| e.into_inner()) = Some(dir);
    }
}

/// Lets go of all that fell, but for what is on the disk: for a test of what is made anew.
#[doc(hidden)]
pub fn forget() { held().lock().unwrap_or_else(|e| e.into_inner()).0.clear() }

fn key(f: &Fall, files: &Files) -> Key {
    let mut h = blake3::Hasher::new();
    h.update(VERSION.as_bytes()).update(serde_json::to_string(f).expect("cloth").as_bytes());
    let mut read = Vec::new();
    files_of_fall(f, &mut read);
    read.iter().for_each(|p| { h.update(&files.get(*p).map_or([0; 32], |(k, _)| *k)); });
    *h.finalize().as_bytes()
}

pub fn files_of_fall<'a>(f: &'a Fall, out: &mut Vec<&'a str>) {
    f.on.iter().for_each(|s| files_of(s, out));
    match &f.cut {
        Cut::Wear(w) => files_of(&w.on, out),
        Cut::Sewn(s) => s.edge.iter().for_each(|e| files_of(e, out)),
        _ => {}
    }
}

/// Lets the cloths of a figure fall at the same time; [`fallen`] then has each. What is wrong with one
/// is said there. One that lies on another waits for it.
pub fn ahead(falls: &[&Fall], files: &Files) {
    let next = std::sync::atomic::AtomicUsize::new(0);
    let many = (crate::threads::allowed() / 3).clamp(1, falls.len().max(1));
    if falls.len() < 2 || many < 2 { return }
    let job = crate::jobs::mine();
    std::thread::scope(|s| {
        let all: Vec<_> = (0..many).map(|_| { let job = job.clone(); s.spawn(|| { crate::jobs::hand(job); while let Some(f) = falls.get(next.fetch_add(1, std::sync::atomic::Ordering::Relaxed)) { let _ = fallen(f, files); } }) }).collect();
        // With its own word, which tells a call that was ended from one that failed: a scope says of either that a thread panicked.
        for t in all { if let Err(e) = t.join() { std::panic::resume_unwind(e) } }
    });
}

/// The cloth at rest, from what is kept when nothing it depends on changed.
pub fn fallen(f: &Fall, files: &Files) -> Result<Arc<Fallen>, String> {
    // On threads of its own: two parts of an asset may want one cloth (a pillow and its piping).
    kept(key(f, files), || crate::threads::apart(crate::threads::allowed().min(6), || drop(f, files)).map_err(|e| format!("no threads for the cloth: {e}"))?)
}

fn kept(key: Key, make: impl FnOnce() -> Result<Arc<Fallen>, String>) -> Result<Arc<Fallen>, String> {
    let slot = {
        let mut h = held().lock().unwrap_or_else(|e| e.into_inner());
        h.1 += 1;
        let now = h.1;
        if h.0.len() >= KEPT && !h.0.contains_key(&key) {
            // Never one still being made: someone is waiting for it.
            if let Some(old) = h.0.iter().filter(|(_, (s, _))| s.get().is_some()).min_by_key(|(_, (_, used))| *used).map(|(k, _)| *k) {
                h.0.remove(&old);
            }
        }
        let e = h.0.entry(key).or_insert_with(|| (Slot::default(), now));
        e.1 = now;
        e.0.clone()
    };
    let _now = slot.get().is_none().then(|| crate::jobs::doing(|| "lets a cloth fall, or waits for another call that does".into()));
    slot.get_or_init(|| {
        let file = DISK.lock().unwrap_or_else(|e| e.into_inner()).as_ref().map(|d| d.join(format!("{}.cloth", crate::cache::hex(&key))));
        if let Some(c) = file.as_ref().and_then(|p| std::fs::read(p).ok()).and_then(|b| read(&b)) {
            file.iter().for_each(|p| crate::cache::used(p));
            return Ok(Arc::new(c));
        }
        let made = make()?;
        // As it is read back, to the last digit, or a recipe's bytes would tell whether its cloth fell just now.
        // What is kept by its reach was read back already, and is one cloth and not two.
        let b = write(&made);
        let made = if Arc::strong_count(&made) > 1 { made } else { read(&b).map_or(made, Arc::new) };
        if let Some(p) = file {
            if crate::service::write_atomic(&p, &b).is_ok() { crate::cache::wrote(p.parent().and_then(|d| d.parent()).unwrap_or(&p), b.len() as u64) }
        }
        Ok(made)
    }).clone()
}

/// The cloth where it is made: as it fell, or as it lies under what is worn over it.
fn lies(c: &Cloth, files: &Files) -> Result<Arc<Fallen>, String> {
    let f = fallen(&c.fall, files)?;
    let Some(at) = c.under.as_ref().filter(|a| a.len() == f.pattern.at.len()) else { return Ok(f) };
    Ok(Arc::new(Fallen { pattern: Pattern { at: at.iter().map(|p| wide(*p)).collect(), ..f.pattern.clone() }, said: f.said.clone() }))
}

/// The pattern cut and laid.
fn cut(f: &Fall, files: &Files, body: Option<&Figure>, walls: &[Wall]) -> Result<Pattern, String> {
    let mut p = match &f.cut {
        Cut::Rect { w, h, lay } => {
            let (mut p, _) = pattern::rect(*w, *h, f.step);
            match lay {
                Some(l) => {
                    if l.len() != p.at.len() {
                        return Err("the cloth's lay is not of its grid".into());
                    }
                    p.at.clone_from(l);
                }
                None => p.at.iter_mut().for_each(|q| *q = [q[0] - w / 2., q[1] - h / 2., 0.]),
            }
            p
        }
        Cut::Sheet { outer, holes, lay } => {
            let mut p = pattern::outline(outer, holes, f.step)?.0;
            if let Some(l) = lay {
                if l.len() != p.at.len() { return Err("the cloth's lay is not of its grid".into()) }
                p.at.clone_from(l);
            }
            p
        }
        Cut::Pillow { w, h, fill, pucker } => pattern::pillow(*w, *h, f.step, *fill, *pucker),
        Cut::Cushion { w, d, h, r, fill, pucker } => pattern::cushion(*w, *d, *h, *r, f.step, *fill, *pucker)?,
        Cut::Curtain { w, h, span, folds } => pattern::curtain(*w, *h, *span, *folds, f.step, f.seed),
        Cut::Wear(w) if worn::known(&w.kind) => worn::laid(w, wear::laid(w, files)?.as_deref(), &walls[walls.len() - 1], f.step, f.gap, f.seed as u32)?,
        Cut::Wear(w) => wear::shell(w, files, &walls[walls.len() - 1], f.step, f.gap, f.seed as u32)?,
        Cut::Hang(h) => hang::hung(h, body, walls, f.step, f.gap + 0.002)?,
        Cut::Scarf(s) => hang::round(s, body, walls, f.step, f.gap + 0.002, f.seed)?,
        Cut::Sewn(_) => return Err("cloth sewn in folds does not fall".into()),
    };
    if f.rumple > 0. {
        p.rumple(f.rumple, f.seed);
    }
    if f.slack != 0. && !matches!(f.cut, Cut::Wear(_)) {
        let k = 1. / (1. + f.slack);
        p.at.iter_mut().for_each(|q| *q = mul(*q, k));
    }
    let xf = match f.at {
        Some(x) => Some(x),
        // Over the middle of what it falls on, just clear of it.
        None if !walls.is_empty() && !matches!(f.cut, Cut::Wear(_)) => {
            let (mut lo, mut hi) = ([f64::MAX; 3], [f64::MIN; 3]);
            for w in walls {
                let (a, b) = w.bounds();
                (0..3).for_each(|k| { lo[k] = lo[k].min(a[k] as f64); hi[k] = hi[k].max(b[k] as f64); });
            }
            let under = p.at.iter().map(|q| q[2]).fold(f64::MAX, f64::min);
            Some(relay_mesh::math::Xf::translate([(lo[0] + hi[0]) / 2., (lo[1] + hi[1]) / 2., hi[2] - under + f.gap + 0.004]))
        }
        None => None,
    };
    if let Some(x) = xf {
        let m = x.0;
        p.at.iter_mut().for_each(|q| *q = std::array::from_fn(|r| m[r][0] * q[0] + m[r][1] * q[1] + m[r][2] * q[2] + m[r][3]));
    }
    // ---- held points
    for pin in &f.pin {
        let near = |d: &dyn Fn(usize) -> f64| (0..p.at.len()).min_by(|a, b| d(*a).total_cmp(&d(*b))).map(|i| i as u32);
        match pin {
            Pin::Line(n) if n == "corners" => {
                let ends: Vec<u32> = p.lines.iter().filter(|l| !l.2).flat_map(|l| [l.1[0], l.1[l.1.len() - 1]]).collect();
                if ends.is_empty() {
                    return Err("pin=\"corners\" is for cloth.rect; pin a place of the pattern: (x, y)".into());
                }
                p.held.extend(ends);
            }
            Pin::Line(n) => {
                let mut l: Vec<u32> = p.lines.iter().filter(|l| l.0 == n).flat_map(|l| l.1.clone()).collect();
                // A cloth cut to an outline has one line round it; its top is what of that is highest on the flat cloth.
                if let (true, Some((k, high))) = (l.is_empty(), match n.as_str() { "top" => Some((1, true)), "bottom" => Some((1, false)), "left" => Some((0, false)), "right" => Some((0, true)), _ => None }) {
                    let mut at = vec![0f64; p.at.len()];
                    p.tris.iter().zip(&p.flat).for_each(|(t, f)| (0..3).for_each(|c| at[t[c] as usize] = if high { f[c][k] } else { -f[c][k] }));
                    let hem: Vec<u32> = p.lines.iter().filter(|l| l.0 == "hem").flat_map(|l| l.1.clone()).collect();
                    let (lo, hi) = hem.iter().map(|v| at[*v as usize]).fold((f64::MAX, f64::MIN), |(l, h), x| (l.min(x), h.max(x)));
                    l = hem.into_iter().filter(|v| hi - at[*v as usize] <= (hi - lo) * 0.02 + f.step * 0.25).collect();
                }
                if l.is_empty() {
                    return Err(format!("this cloth has no line named {n:?}; it has {}", names(&p)));
                }
                p.held.extend(l);
            }
            Pin::Flat(q) => {
                let mut at = vec![[f64::MAX; 2]; p.at.len()];
                p.tris.iter().zip(&p.flat).for_each(|(t, f)| (0..3).for_each(|k| at[t[k] as usize] = f[k]));
                p.held.extend(near(&|i| (at[i][0] - q[0]).powi(2) + (at[i][1] - q[1]).powi(2)));
            }
            Pin::At(q) => p.held.extend(near(&|i| len(sub(p.at[i], *q)))),
        }
    }
    p.held.sort_unstable();
    p.held.dedup();
    p.uneven(f.step * 0.03);
    Ok(p)
}

fn names(p: &Pattern) -> String {
    let mut n: Vec<&str> = p.lines.iter().map(|l| l.0).collect();
    n.dedup();
    n.join(", ")
}

fn rules<'a>(f: &Fall, walls: &'a [Wall]) -> Rules<'a> {
    Rules { walls, floor: f.floor, gap: f.gap, least: f.least, apart: if f.layers { (f.gap * 1.3).min(f.step * 0.6) } else { 0. }, friction: f.friction, gravity: 9.81 * f.gravity, wind: f.wind, air: f.fabric.air, time: f.time, from: 0., rate: (24. / f.step).clamp(1000., 3000.) * if matches!(f.cut, Cut::Wear(_)) { 1.5 } else { 1. }, easy: if f.quick { 5. } else { 1. } }
}

/// Only its end, with a little longer to come to rest: for a cloth that has fallen as a coarser one.
fn settle(r: &mut Rules) {
    r.from = (r.time - 1.).max(r.time * 0.5);
    r.time = r.from + if r.easy > 1. { 0.8 } else { 2. };
}

/// Where each point of a cloth comes to lie by a fall of the same cloth of half as many threads each
/// way, an eighth of the work: it does the falling, the fine one only what is too small for it. None
/// where it is not worth it or does not come out.
fn coarse(f: &Fall, files: &Files, walls: &[Wall], fine: &Pattern) -> Option<Vec<Vec<V>>> {
    if fine.at.len() < 2500 || fine.air.is_some() { return None }
    let mut g = f.clone();
    g.step = f.step * 2.;
    // A fold takes six threads to go round: in a scarf wound tighter than that they would go through
    // each other, and all of it be for nothing.
    if matches!(&f.cut, Cut::Scarf(s) if s.h / s.folds as f64 <= g.step * 6.) { return None }
    // By its place on the flat cloth; a garment's pieces lie elsewhere there, so by where it is worn.
    let worn = matches!(f.cut, Cut::Wear(_) | Cut::Hang(_) | Cut::Scarf(_));
    let flat = |p: &Pattern| -> Vec<V> {
        if worn { return p.at.clone() }
        let mut at = vec![[0.; 3]; p.at.len()];
        p.tris.iter().zip(&p.flat).for_each(|(t, f)| (0..3).for_each(|k| at[t[k] as usize] = [f[k][0], f[k][1], 0.]));
        at
    };
    let own = flat(fine);
    if let Cut::Rect { w, h, lay: Some(l) } = &mut g.cut {
        let (few, _) = pattern::rect(*w, *h, g.step);
        let (from, [nx, ny]) = pattern::rect(*w, *h, f.step);
        if from.at.len() != l.len() { return None }
        // The place on the fine grid's lay, between its points.
        let (w, h) = (*w, *h);
        *l = few.at.iter().map(|q| {
            let (x, y) = (q[0] / w * nx as f64, q[1] / h * ny as f64);
            let (i, j) = ((x as usize).min(nx - 1), (y as usize).min(ny - 1));
            let (u, v) = (x - i as f64, y - j as f64);
            let at = |i: usize, j: usize| l[j * (nx + 1) + i];
            add(mul(add(mul(at(i, j), 1. - u), mul(at(i + 1, j), u)), 1. - v), mul(add(mul(at(i, j + 1), 1. - u), mul(at(i + 1, j + 1), u)), v))
        }).collect();
    }
    if let Cut::Sheet { outer, holes, lay: Some(l) } = &mut g.cut {
        let few = pattern::outline(outer, holes, g.step).ok()?.0;
        let tree = relay_mesh::bvh::Bvh::new(fine.tris.iter().map(|t| t.map(|v| narrow(own[v as usize]))).collect());
        *l = few.at.iter().map(|q| {
            let t = fine.tris[tree.nearest(narrow(*q), 1.)?.2 as usize];
            let g = weights(*q, own[t[0] as usize], own[t[1] as usize], own[t[2] as usize]);
            Some((0..3).fold([0.; 3], |s, k| add(s, mul(l[t[k] as usize], g[k]))))
        }).collect::<Option<_>>()?;
    }
    let p = if worn { thinner(fine, &f.cut) } else { cut(&g, files, None, walls).ok()? };
    if p.at.len() < 200 { return None }
    let mut b = p.body(&f.fabric, g.step, 1.);
    let mut r = rules(&g, walls);
    // With room between its layers for what the fine one has there.
    r.apart = if f.layers { g.step * 0.3 } else { 0. };
    if !freed(&mut b, &r) { return None }
    // Where it was on the way, too: the finer one goes the same way down.
    let mut way = Vec::new();
    if let Some(at) = coarse(&g, files, walls, &p) {
        if taken(&mut b, at, &r, &mut way) { settle(&mut r) } else { way.clear() }
    }
    let was = flat(&p);
    let every = if way.is_empty() { 3 } else { 0 };
    tracked(&mut b, &r, every, &mut way).ok()?;
    way.push(b.at.clone());
    if r.apart == 0. && crossings(&b.at, &b.tris, g.step) > p.tris.len() / 200 { return None }
    let tree = relay_mesh::bvh::Bvh::new(p.tris.iter().map(|t| t.map(|v| narrow(was[v as usize]))).collect());
    use rayon::prelude::*;
    let of: Vec<([u32; 3], [f64; 3])> = own.par_iter().with_min_len(256).map(|q| {
        let (_, _, t) = tree.nearest(narrow(*q), 1.)?;
        let t = p.tris[t as usize];
        Some((t, weights(*q, was[t[0] as usize], was[t[1] as usize], was[t[2] as usize])))
    }).collect::<Option<_>>()?;
    Some(way.iter().map(|at| of.iter().map(|(t, g)| (0..3).fold([0.; 3], |s, k| add(s, mul(at[t[k] as usize], g[k])))).collect()).collect())
}

/// A cloth of a quarter of the points, all of them points of `p` where they start.
fn thinner(p: &Pattern, cut: &Cut) -> Pattern {
    let mut seen: std::collections::HashMap<(u32, [u64; 2]), u32> = Default::default();
    let mut from: Vec<(u32, [f64; 2])> = Vec::new();
    let index: Vec<u32> = p.tris.iter().zip(&p.flat).flat_map(|(t, f)| [0, 1, 2].map(|k| (t[k], f[k]))).map(|(v, f)| *seen.entry((v, f.map(f64::to_bits))).or_insert_with(|| { from.push((v, f)); from.len() as u32 - 1 })).collect();
    let at: Vec<[f32; 3]> = from.iter().map(|(v, _)| narrow(p.at[*v as usize])).collect();
    let kept = meshopt::simplify_decoder(&index, &at, index.len() / 4 / 3 * 3, f32::MAX, meshopt::SimplifyOptions::ErrorAbsolute | meshopt::SimplifyOptions::Regularize, None);
    let mut to = vec![u32::MAX; p.at.len()];
    let mut o = Pattern { woven: p.woven, ..Default::default() };
    for t in kept.as_chunks::<3>().0 {
        o.tris.push(t.map(|i| { let v = from[i as usize].0 as usize; if to[v] == u32::MAX { to[v] = o.at.len() as u32; o.at.push(p.at[v]) } to[v] }));
        o.flat.push(t.map(|i| from[i as usize].1));
    }
    o.held = p.held.iter().map(|v| to[*v as usize]).filter(|v| *v != u32::MAX).collect();
    o.held.sort_unstable();
    if let Cut::Wear(w) = cut { o.slack = p.slack.clone(); o.arms = p.arms.iter().map(|v| to[*v as usize]).filter(|v| *v != u32::MAX).collect(); o.sides = Some(if worn::known(&w.kind) { worn::sides(&w.kind, &o) } else { wear::sides(&o.at, &o.tris, &o.flat, w, 0.002, p.slack.as_deref().map(|s| (s, &o.arms[..]))) }) }
    o
}

/// Where a cloth hung on a body can get to: no further from the line it hangs from, or the ring it lies in, than it is
/// long. Nothing outside of that is anything to it.
fn reach(f: &Fall, body: &Figure) -> Result<Option<[V; 2]>, String> {
    if f.at.is_some_and(|x| x != relay_mesh::math::Xf::translate([0.; 3])) { return Ok(None) }
    let g = crate::rig::globals(&body.joints, &body.rest());
    let at = |s: &String| crate::rig::plate::place(body, &g, s).map(wide);
    let (places, side, down, up) = match &f.cut {
        Cut::Hang(h) => (h.along.iter().map(at).collect::<Result<Vec<_>, _>>()?, 0.45 + h.h * if f.wind == [0.; 3] { 0.5 } else { 1.1 } + h.w.max(1.) * h.flare / 2., 0.35 + h.h * 1.1, 0.25 + if f.wind[2] > 0. { h.h } else { 0. }),
        Cut::Scarf(s) => (vec![at(&s.at)?], 0.1 + s.w.max(0.8) * 0.3 + s.h * 0.6, 0.15 + s.h, 0.3),
        _ => return Ok(None),
    };
    let (lo, hi) = places.iter().fold(([f64::MAX; 3], [f64::MIN; 3]), |(l, h), p| (std::array::from_fn(|k| l[k].min(p[k])), std::array::from_fn(|k| h[k].max(p[k]))));
    Ok(Some([[lo[0] - side, lo[1] - side, lo[2] - down], [hi[0] + side, hi[1] + side, hi[2] + up]]))
}

/// The triangles of `m` in a box and a little round it.
fn part_in(m: &Mesh, [lo, hi]: [V; 2]) -> Mesh {
    const ROUND: f64 = 0.1;
    let m = &m.triangulate();
    m.select_faces(|t| {
        let p: Vec<V> = m.face_verts(t).iter().map(|v| wide(m.positions[*v as usize])).collect();
        (0..3).all(|k| p.iter().any(|p| p[k] > lo[k] - ROUND) && p.iter().any(|p| p[k] < hi[k] + ROUND))
    })
}

/// Whether some of `all` was left out of `part`, its triangles in a box.
fn less(part: &Mesh, all: &Mesh) -> bool { part.faces() < all.corners() - 2 * all.faces() }

fn drop(f: &Fall, files: &Files) -> Result<Arc<Fallen>, String> {
    if let Cut::Sewn(_) = f.cut { return sew::sewn(f, files).map(Arc::new) }
    let body = match f.cut { Cut::Hang(_) | Cut::Scarf(_) => f.on.first().map(|s| wear::figure(s, files)).transpose()?.flatten(), _ => None };
    let all = f.on.iter().map(|s| shape_mesh(s, files)).collect::<Result<Vec<_>, _>>()?;
    let Some((body, within)) = body.as_ref().map(|b| reach(f, b).map(|r| r.map(|r| (b, r)))).transpose()?.flatten() else { return land(f, files, body.as_deref(), &all, &all, None).map(Arc::new) };
    // What a change elsewhere on the body leaves as it was, it need not fall for again: kept by what is in its reach.
    let on: Vec<Mesh> = all.iter().map(|m| part_in(m, within)).collect();
    let mut h = blake3::Hasher::new();
    h.update(VERSION.as_bytes()).update(b"near").update(serde_json::to_string(&Fall { on: Vec::new(), ..f.clone() }).expect("cloth").as_bytes());
    for j in &body.joints {
        h.update(j.name.as_bytes()).update(&(j.parent.map_or(0, |p| p as u64 + 1)).to_le_bytes());
        j.rest.t.iter().chain(&j.rest.r).chain(&j.rest.s).for_each(|x| { h.update(&x.to_le_bytes()); });
    }
    for ((s, m), w) in f.on.iter().zip(&on).zip(&all) {
        h.update(&[armoured(s).map_or(0, |a| 1 + a as u8)]).update(&(m.faces() as u64).to_le_bytes());
        // Cut off at its reach it looks the same open as shut, and has an inside or not.
        if less(m, w) { h.update(&[hit::shut(w) as u8]); }
        m.tris().flatten().for_each(|v| m.positions[v as usize].iter().for_each(|x| { h.update(&x.to_le_bytes()); }));
    }
    let near = kept(*h.finalize().as_bytes(), || land(f, files, Some(body), &all, &on, Some(within)).map(Arc::new))?;
    // One that slipped off and went on falling meets what is below.
    let out = near.pattern.at.iter().any(|p| (0..3).any(|k| p[k] < within[0][k] || p[k] > within[1][k]));
    if out { land(f, files, Some(body), &all, &all, None).map(Arc::new) } else { Ok(near) }
}

/// Whether a figure wears plates; none for what is no figure.
fn armoured(s: &Shape) -> Option<bool> {
    match s { Shape::Solid(s) => match &**s { crate::recipe::Solid::Body(b) => Some(!b.plates.is_empty()), _ => None }, _ => None }
}

/// `all`: what it falls on, whole; `on`: what of that is in its reach, `within`.
fn land(f: &Fall, files: &Files, body: Option<&Figure>, all: &[Mesh], on: &[Mesh], within: Option<[V; 2]>) -> Result<Fallen, String> {
    // What it lies on may be cloth that had to fall first: that is not its own time.
    let t = std::time::Instant::now();
    let mut clock = crate::now::clock("cloth");
    // A body is several skins, one in the other where the head comes out of the neck, and armour many thin
    // plates over each other, which cloth could get between: one skin round all of it.
    let between = if let Cut::Wear(w) = &f.cut { wear::legs_of(w, files)? } else { None };
    let clear = |m: &Mesh| { let mut m = m.clone(); if let Some(b) = between { if let Some(w) = m.u32s("worn").filter(|w| w.iter().any(|w| *w > 0)) { m = b.slit(&m, w) } let of: Vec<bool> = m.tris().map(|t| !b.across(t.map(|v| m.positions[v as usize]))).collect(); if of.contains(&false) { m = m.select_faces(|t| of[t]) }  let mut at = m.positions.to_vec(); b.clear(&mut at); m.positions = at.into() } m };
    let on: Vec<Mesh> = on.iter().map(clear).collect();
    let mut on: Vec<Mesh> = f.on.iter().zip(&on).map(|(s, m)| armoured(s).map_or(Ok(m.clone()), |plates| wear::wrapped(m, if plates { POCKET } else { 0. }, within))).collect::<Result<_, _>>()?;
    let mut ends = Vec::new();
    if let Cut::Wear(w) = &f.cut {
        let (body, open) = wear::ended(wear::on(w, files)?);
        if body.faces() == 0 {
            return Err("what it is worn on has no skin".into());
        }
        on.push(wear::parted(&clear(&body), between)?);
        ends = open;
    }
    let mut walls: Vec<Wall> = on.iter().enumerate().map(|(i, m)| match (all.get(i), f.on.get(i)) {
        (Some(w), Some(s)) if within.is_some() && armoured(s).is_none() && less(m, w) => Wall::part(m, w),
        _ => Wall::new(m),
    }).collect();
    if let Some(w) = walls.last_mut() { w.ends = ends }
    clock.at("what it falls on");
    let mut p = cut(f, files, body, &walls)?;
    clock.at("cut");
    if p.at.len() > 60_000 {
        return Err(format!("{} points is more than cloth is worked with (60,000): use a larger step than {} m", p.at.len(), f.step));
    }
    // Where it starts inside something it would be thrown out of it.
    let deep = p.at.iter().enumerate().filter(|(i, _)| p.held.binary_search(&(*i as u32)).is_err()).filter_map(|(_, q)| walls.iter().filter_map(|w| w.look(*q, 0.5)).map(|l| (l.0, *q)).min_by(|a, b| a.0.total_cmp(&b.0))).min_by(|a, b| a.0.total_cmp(&b.0));
    if let Some((d, q)) = deep.filter(|d| d.0 < -0.03 && f.at.is_some()) {
        return Err(format!("the cloth starts {:.1} cm inside what it falls on, at ({:.3}, {:.3}, {:.3}): start it higher, or leave `at` out", -d * 100., q[0], q[1], q[2]));
    }
    // What holds it lies on the body, not in it.
    let onto = |p: &mut Pattern| if matches!(f.cut, Cut::Wear(_)) {
        for v in &p.held { let q = &mut p.at[*v as usize]; for w in &walls { if let Some((d, _, n)) = w.look(*q, 0.03).filter(|l| l.0 < f.least) { *q = add(*q, mul(n, f.least - d)) } } }
    };
    onto(&mut p);
    let mut b = p.body(&f.fabric, f.step, 1.);
    let mut rules = rules(f, &walls);
    freed(&mut b, &rules);
    let mut lies = coarse(f, files, &walls, &p);
    // Cloth cut across its threads draws out as it hangs: a hem that comes lower than it was asked for is levelled, as a dressmaker
    // does once the dress has hung.
    if let (Cut::Wear(w), Some(at)) = (&f.cut, lies.as_ref().and_then(|l| l.last())) {
        let mut low: Vec<f64> = p.lines.iter().filter(|l| l.0 == "hem").flat_map(|l| l.1.iter().map(|v| at[*v as usize][2])).collect();
        low.sort_unstable_by(f64::total_cmp);
        let ends = |leg: f64| { let mut w = w.clone(); w.leg = leg; w };
        let rises = |leg: f64| wear::hem_of(&ends(leg), body);
        if let (Some(low), Some(want), Some(more)) = (low.get(low.len() / 20), rises(w.leg), rises(w.leg - 0.05)) {
            if want - low > 0.015 && more > want {
                let up = ((want - low) / (more - want) * 0.05).min(w.leg * 0.3);
                p = cut(&Fall { cut: Cut::Wear(ends(w.leg - up)), ..f.clone() }, files, body, &walls)?;
                onto(&mut p);
                b = p.body(&f.fabric, f.step, 1.);
                freed(&mut b, &rules);
                lies = coarse(f, files, &walls, &p);
            }
        }
    }
    if let Some(at) = lies {
        let whole = taken(&mut b, at, &rules, &mut Vec::new());
        if whole { settle(&mut rules) }
    }
    clock.at("falls as a coarser one");
    let fell = fall(&mut b, &rules)?;
    clock.at("falls");
    // How far its threads are pulled, before the last touch: that slides the points of an uneven grid along the cloth.
    let mut long: Vec<f64> = b.ties.iter().filter(|t| t.k >= f.fabric.stretch * if p.woven { 0.8 } else { 0.4 }).map(|t| len(sub(b.at[t.v[0] as usize], b.at[t.v[1] as usize])) / t.rest - 1.).collect();
    long.sort_unstable_by(f64::total_cmp);
    let stretch = long.get(long.len() * 19 / 20).copied().unwrap_or(0.) * 100.;
    // ---- a last touch: creases too narrow for its grid faired out, then clear of everything, and never through itself on the way
    let mut own = (rules.apart > 0.).then(|| apart::Apart::new(b.at.len(), &b.tris, &b.seams, rules.apart, f.step));
    if p.air.is_some() || matches!(f.cut, Cut::Wear(_)) {
        let free: Vec<bool> = b.at.iter().map(|q| walls.iter().all(|w| w.look(*q, 0.03).is_none_or(|l| l.0 > f.gap * 2.)) && f.floor.is_none_or(|z| q[2] - z > f.gap * 2.)).collect();
        let was = b.at.clone();
        b.at = even(&b, 0.35, &free);
        if let Some(s) = &p.slack { folded(&mut b, s, &p.arms, f.fabric.bend) }
        gone(&mut b.at, was, own.as_mut(), 40);
    } else { fair(&mut b.at, &p, &b.held, FAIR, own.as_mut()) }
    // What lies on a body is moved off it and what lies on that off that, by turns.
    for _ in 0..4 {
        let was = b.at.clone();
        out_of(&mut b, &walls, f.floor, f.gap - 0.0005, f.least - 0.0003);
        if b.at == was { break }
        let to = b.at.clone();
        gone(&mut b.at, was, own.as_mut(), 40);
        if b.at == to { break }
        // It is in the way of itself: that gives way too.
        if let Some(own) = &mut own {
            let light: Vec<f64> = b.held.iter().map(|h| if *h { 0. } else { 1. }).collect();
            for _ in 0..6 { let was = b.at.clone(); own.start(&was); own.push(&was, &mut b.at, &light, 0.); own.stop(&was, &mut b.at); }
        }
    }
    clock.at("last touches");
    let x = std::mem::take(&mut b.at);
    use rayon::prelude::*;
    let skin = |q: V| walls.iter().filter_map(|w| w.look(q, 0.1)).map(|l| l.0).chain(f.floor.map(|z| q[2] - z)).fold(f64::MAX, f64::min);
    let (inside, deep) = b.tris.par_iter().with_min_len(256).map(|t| LOOKED.iter().map(|g| spot(&x, t, g)).chain(t.iter().map(|v| x[*v as usize])).map(|q| (-skin(q), q)).fold((0., [0.; 3]), |a, b| if b.0 > a.0 { b } else { a })).reduce(|| (0., [0.; 3]), |a, b| if b.0 > a.0 { b } else { a });
    let crossings = apart::Apart::new(x.len(), &b.tris, &b.seams, 1e-3, f.step).through(&x).len();
    p.at = x;
    if matches!(&f.cut, Cut::Wear(w) if w.vee) { vee::vee(&mut p) }
    let r = |x: f64, k: f64| (x * k).round() / k;
    let mut said = Said { points: p.at.len(), seconds: r(fell.seconds, 100.), ms: r(t.elapsed().as_secs_f64() * 1e3, 1.), settled: fell.speed[1] < 0.03, speed_mm: r(fell.speed[1] * 1e3, 10.), stretch: r(stretch, 10.), inside_mm: r(inside * 1e3, 10.), crossings, findings: Vec::new() };
    let mut say = |bad: bool, message: String, fix: String| said.findings.push(Finding { message, fix, bad });
    if fell.speed[1] >= 0.03 && !f.quick && f.wind == [0.; 3] {
        say(false, format!("the cloth still moves at {:.0} mm a second after {:.1} s", fell.speed[1] * 1e3, fell.seconds), format!("give it more time: time={}", f.time * 2.));
    }
    // What is blown up is meant to be tight.
    if stretch > if p.air.is_some() { 14. } else { 6. } {
        say(false, format!("the cloth is stretched {stretch:.0}%"), "it is held too far apart, or pulled over something larger than it: cut it larger".into());
    }
    if inside > 0.002 {
        say(true, format!("the cloth goes {:.1} mm inside what it lies on, at ({:.2}, {:.2}, {:.2})", inside * 1e3, deep[0], deep[1], deep[2]), format!("{}, or bevel the sharp edge under it", by_step(f)));
    }
    if crossings > p.tris.len() / 100 {
        say(false, format!("the cloth passes through itself in {crossings} places"), match &f.cut { Cut::Scarf(s) => format!("more room (w={:.2}) or fewer folds (folds={})", s.w.max(0.6) * 1.15, (s.folds.max(2) - 1).max(1)), _ => format!("lay it with more room, or {}", by_step(f)) });
    }
    // As exact as the file it is kept in, so what is read again makes the same bytes.
    p.flat.iter_mut().flatten().flatten().for_each(|x| *x = *x as f32 as f64);
    Ok(Fallen { pattern: p, said })
}

/// Takes a cloth that goes through itself apart, if it does: laid flat where it is folded over within a few threads, and drawn out
/// of itself where that is not enough. Whether it is clear of itself then.
fn freed(b: &mut Body, r: &Rules) -> bool {
    if r.apart <= 0. { return true }
    let own = apart::Apart::new(b.at.len(), &b.tris, &b.seams, r.apart, b.step);
    let left = own.flat(&mut b.at, &b.held);
    // Last of all what is held gives way too: it may be cut through itself where it is.
    left == 0 || untangle::untangle(b, r, left) == 0 || own.flat(&mut b.at, &[]) == 0
}

/// Lays a cloth out as a coarser one fell: every point goes there from where it was cut, the way that one went, and none
/// through the cloth. One that is caught on itself there is left as it was cut, and falls all the way. `way`: where it was in between.
fn taken(b: &mut Body, mut to: Vec<Vec<V>>, r: &Rules, way: &mut Vec<Vec<V>>) -> bool {
    let was = b.at.clone();
    let on = |b: &mut Body, to: Vec<V>| b.at.iter_mut().zip(&b.held).zip(to).filter(|((_, held), _)| !**held).for_each(|((p, _), q)| *p = q);
    let Some(last) = to.pop() else { return false };
    if r.apart > 0. {
        let mut own = apart::Apart::new(b.at.len(), &b.tris, &b.seams, r.apart, b.step);
        for to in to { let from = b.at.clone(); on(b, to); gone(&mut b.at, from, Some(&mut own), 30); way.push(b.at.clone()) }
    }
    let from = b.at.clone();
    on(b, last);
    out_of(b, r.walls, r.floor, r.gap, r.least);
    let Some(mut own) = (r.apart > 0.).then(|| apart::Apart::new(b.at.len(), &b.tris, &b.seams, r.apart, b.step)) else { return true };
    gone(&mut b.at, from, Some(&mut own), 400);
    // What was held up on the way is drawn after the rest by its threads, and the rest back to it.
    let w: Vec<f64> = b.held.iter().zip(&b.mass).map(|(h, m)| if *h { 0. } else { 1. / m }).collect();
    let long = |at: &[V]| b.ties.iter().map(|t| len(sub(at[t.v[0] as usize], at[t.v[1] as usize])) / t.rest.max(b.step * 0.4)).fold(0., f64::max);
    for _ in 0..200 {
        if long(&b.at) < 1.6 { return true }
        let from = b.at.clone();
        for t in &b.ties {
            let [p, q] = t.v.map(|v| v as usize);
            let (s, d) = (w[p] + w[q], sub(b.at[p], b.at[q]));
            let l = len(d);
            if s == 0. || l < t.rest * 1.2 { continue }
            let by = mul(d, (t.rest * 1.2 - l) / (s * l));
            b.at[p] = add(b.at[p], mul(by, w[p]));
            b.at[q] = sub(b.at[q], mul(by, w[q]));
        }
        own.start(&from);
        own.stop(&from, &mut b.at);
    }
    let whole = long(&b.at) < 3.;
    if !whole { b.at = was }
    whole
}

/// `at` as it was asked to be, gone to from where it `was` without a way through itself.
fn gone(at: &mut Vec<V>, was: Vec<V>, own: Option<&mut apart::Apart>, times: usize) {
    let Some(own) = own else { return };
    let to = std::mem::replace(at, was);
    own.go(at, &to, times);
}

/// Cloth already fine enough is not mended by more points, which only take longer.
fn by_step(f: &Fall) -> String {
    if f.step > 0.006 { format!("step={} (how far its threads are apart; now {})", (f.step * 700.).round() / 1e3, f.step) } else { "lay it higher or with more room".into() }
}

/// How often `fair` goes over a cloth: what is four of its points wide goes, what is eight wide stays.
const FAIR: usize = 8;

/// A fold narrower than about four points of its grid is not one: it is the grid that shows, as a crumple or as teeth along a
/// larger fold. Those go, and wider ones stay as deep as they are (Taubin's two steps, one in and one a little further out). Points are
/// weighed by the flat cloth, so one that lies flat does not move at all, however uneven its grid, and none slides along it.
fn fair(at: &mut Vec<V>, p: &Pattern, held: &[bool], times: usize, mut own: Option<&mut apart::Apart>) {
    use rayon::prelude::*;
    let n = at.len();
    let mut round: Vec<Vec<(u32, f64)>> = vec![Vec::new(); n];
    // How much cloth there is round each point, in radians.
    let mut about = vec![0f64; n];
    // The border by itself, along its own line: there is nothing on its other side to weigh it against.
    let mut edges: std::collections::HashMap<[u32; 2], (u32, f64)> = Default::default();
    for (t, v) in p.tris.iter().enumerate() {
        let s = p.sides(t);
        let h = (s[0] + s[1] + s[2]) / 2.;
        let area = (h * (h - s[0]) * (h - s[1]) * (h - s[2])).max(1e-18).sqrt();
        for k in 0..3 {
            let (a, b) = (v[k], v[(k + 1) % 3]);
            // The cotangent of the corner across from it.
            let cot = (s[(k + 1) % 3].powi(2) + s[(k + 2) % 3].powi(2) - s[k].powi(2)) / (4. * area);
            about[v[(k + 2) % 3] as usize] += 1f64.atan2(cot);
            let e = edges.entry([a.min(b), a.max(b)]).or_insert((0, s[k]));
            e.0 += 1;
            for (a, b) in [(a, b), (b, a)] {
                match round[a as usize].iter_mut().find(|r| r.0 == b) { Some(r) => r.1 += cot, None => round[a as usize].push((b, cot)) }
            }
        }
    }
    let mut rim: Vec<Vec<(u32, f64)>> = vec![Vec::new(); n];
    for ([a, b], (_, l)) in edges.iter().filter(|e| e.1.0 == 1) {
        rim[*a as usize].push((*b, 1. / l.max(1e-9)));
        rim[*b as usize].push((*a, 1. / l.max(1e-9)));
    }
    let to: Vec<Vec<(u32, f64)>> = (0..n).map(|i| {
        let mut r = if rim[i].is_empty() { std::mem::take(&mut round[i]) } else { rim[i].clone() };
        r.sort_unstable_by_key(|r| r.0);
        r.iter_mut().for_each(|r| r.1 = r.1.max(0.));
        let all: f64 = r.iter().map(|r| r.1).sum();
        // A corner of the border, where the cloth is much less or more than half way round it, stays one.
        let corner = !rim[i].is_empty() && (r.len() != 2 || (about[i] - std::f64::consts::PI).abs() > 0.6);
        if held[i] || all < 1e-9 || corner { return Vec::new() }
        r.iter_mut().for_each(|r| r.1 /= all);
        r
    }).collect();
    let mut from = at.to_vec();
    for by in [0.5, -0.53].into_iter().cycle().take(times * 2) {
        at.par_iter_mut().enumerate().with_min_len(512).for_each(|(i, q)| {
            if to[i].is_empty() { return }
            let mid = to[i].iter().fold([0.; 3], |s, (v, w)| add(s, mul(from[*v as usize], *w)));
            *q = add(from[i], mul(sub(mid, from[i]), by));
        });
        // Each layer is smoothed by itself: those that lie on each other go on doing so.
        if let Some(own) = own.as_mut() { let to = std::mem::replace(at, from.clone()); own.go(at, &to, 6) }
        from.copy_from_slice(at);
    }
}

/// The folds of what hangs from the shoulders, out along the cloth's own way out: see [`slack::Slack::stands`].
fn folded(b: &mut Body, s: &slack::Slack, arms: &[u32], bend: f64) {
    let mut out = vec![[0f64; 3]; b.at.len()];
    for t in &b.tris {
        let [p, q, r] = t.map(|v| b.at[v as usize]);
        let n = cross(sub(q, p), sub(r, p));
        t.iter().for_each(|v| out[*v as usize] = add(out[*v as usize], n));
    }
    let mut much: Vec<f64> = b.held.iter().map(|h| f64::from(!*h)).collect();
    let mut arm = vec![false; b.at.len()];
    arms.iter().for_each(|v| arm[*v as usize] = true);
    if !s.short() { arms.iter().for_each(|v| much[*v as usize] = 0.) }
    // It comes in from nothing beside a sleeve and what is held.
    for _ in 0..3 { let was = much.clone(); b.ties.iter().for_each(|t| { let [p, q] = t.v.map(|v| v as usize); much[p] = much[p].min(was[q] + 0.34); much[q] = much[q].min(was[p] + 0.34) }) }
    let heavy = slack::heavy(bend);
    for i in 0..b.at.len() { if much[i] > 0. && len(out[i]) > 1e-12 { b.at[i] = add(b.at[i], mul(unit(out[i]), much[i] * s.stands(b.at[i], heavy, arm[i], false))) } }
}

/// Each point that is `free` moved toward the middle of those round it.
fn even(b: &Body, by: f64, free: &[bool]) -> Vec<V> {
    let mut s = vec![([0f64; 3], 0f64); b.at.len()];
    for t in &b.ties {
        let [p, q] = t.v.map(|v| v as usize);
        s[p] = (add(s[p].0, b.at[q]), s[p].1 + 1.);
        s[q] = (add(s[q].0, b.at[p]), s[q].1 + 1.);
    }
    // The border has nothing on its other side to hold it: it stays.
    let mut rim = vec![0u8; b.at.len()];
    b.bends.iter().for_each(|e| { rim[e.v[0] as usize] += 1; rim[e.v[1] as usize] += 1; });
    let mut ties = vec![0u8; b.at.len()];
    b.ties.iter().for_each(|e| e.v.iter().for_each(|v| ties[*v as usize] += 1));
    (0..b.at.len()).map(|i| if b.held[i] || rim[i] != ties[i] || s[i].1 == 0. || !free[i] { b.at[i] } else { add(mul(b.at[i], 1. - by), mul(s[i].0, by / s[i].1)) }).collect()
}

/// Where a triangle is looked at, as shares of its corners: along its sides and in its middle. A
/// sharp edge under cloth comes through between points, not at them.
const LOOKED: [[f64; 3]; 10] = [[0.75, 0.25, 0.], [0.5, 0.5, 0.], [0.25, 0.75, 0.], [0., 0.75, 0.25], [0., 0.5, 0.5], [0., 0.25, 0.75], [0.25, 0., 0.75], [0.5, 0., 0.5], [0.75, 0., 0.25], [1. / 3., 1. / 3., 1. / 3.]];

fn spot(x: &[V], t: &[u32; 3], g: &[f64; 3]) -> V {
    (0..3).fold([0.; 3], |s, k| add(s, mul(x[t[k] as usize], g[k])))
}

/// Points and the triangles between them moved clear of what they lie on: `gap` at the points,
/// `least` between them. What moves takes those round it along, so the cloth goes over a sharp
/// edge without a dent at each triangle.
fn out_of(b: &mut Body, walls: &[Wall], floor: Option<f64>, gap: f64, least: f64) {
    use rayon::prelude::*;
    let n = b.at.len();
    // How much further each triangle may move before any of it can be too near: until then it is not looked at.
    const FAR: f64 = 0.06;
    let mut clear = vec![0f64; b.tris.len()];
    for _ in 0..10 {
        let x = &b.at;
        let near: Vec<(u32, [f64; 3], V)> = b.tris.par_iter().zip(&mut clear).enumerate().with_min_len(256).flat_map_iter(|(i, (t, clear))| {
            let mut out = Vec::new();
            if *clear > 0. { return out }
            let mid = spot(x, t, &LOOKED[9]);
            let wide = t.iter().map(|v| len(sub(x[*v as usize], mid))).fold(0., f64::max);
            *clear = walls.iter().map(|w| w.look(mid, FAR as f32).map_or(FAR, |l| l.0)).fold(FAR, f64::min) - wide - least;
            if *clear > 0. { return out }
            for w in walls {
                let from = out.len();
                let mut deep: Vec<[f64; 3]> = Vec::new();
                for g in &LOOKED {
                    if let Some((d, _, n)) = w.look(spot(x, t, g), FAR as f32).filter(|l| l.0 < least) {
                        if d < 0. { deep.push(*g) }
                        out.push((i as u32, *g, mul(n, least - d)));
                    }
                }
                // Across the crest of a thin fold its two sides push it two ways and it stays in: it goes off over the crest.
                if deep.is_empty() || !out[from..].iter().any(|a| dot(a.2, out[from].2) < -0.3 * len(a.2) * len(out[from].2)) { continue }
                let n = cross(sub(x[t[1] as usize], x[t[0] as usize]), sub(x[t[2] as usize], x[t[0] as usize]));
                let n = mul(n, 1. / len(n).max(1e-12));
                let over = |way: V| deep.iter().map(|g| (*g, w.ray(spot(x, t, g), way, FAR).map_or(FAR, |h| h.0))).collect::<Vec<_>>();
                let far = |o: &[([f64; 3], f64)]| o.iter().map(|o| o.1).fold(0., f64::max);
                let (up, down) = (over(n), over(mul(n, -1.)));
                let (by, way) = if far(&up) <= far(&down) { (up, n) } else { (down, mul(n, -1.)) };
                if far(&by) >= FAR { continue }
                out.truncate(from);
                out.extend(by.into_iter().map(|(g, d)| (i as u32, g, mul(way, d + least))));
            }
            out
        }).collect();
        if near.is_empty() {
            break;
        }
        // The furthest any of them asks each point to go, evened out over its neighbours.
        let mut by = vec![[0f64; 3]; n];
        for (t, g, d) in near {
            for (v, g) in b.tris[t as usize].iter().zip(g) {
                let d = mul(d, (g * 1.6).min(1.));
                if g > 0. && dot(d, d) > dot(by[*v as usize], by[*v as usize]) {
                    by[*v as usize] = d;
                }
            }
        }
        for _ in 0..2 {
            let mut s: Vec<(V, f64)> = by.iter().map(|d| (mul(*d, 3.), 3.)).collect();
            for t in &b.ties {
                let [p, q] = t.v.map(|v| v as usize);
                s[p] = (add(s[p].0, by[q]), s[p].1 + 1.);
                s[q] = (add(s[q].0, by[p]), s[q].1 + 1.);
            }
            by = s.into_iter().map(|(d, k)| mul(d, 1. / k)).collect();
        }
        for i in (0..n).filter(|i| !b.held[*i]) {
            b.at[i] = add(b.at[i], mul(by[i], 1.5));
        }
        for (t, clear) in b.tris.iter().zip(&mut clear) { *clear -= t.iter().map(|v| len(by[*v as usize])).fold(0., f64::max) * 1.5 }
    }
    let held = &b.held;
    b.at.par_iter_mut().enumerate().with_min_len(256).filter(|(i, _)| !held[*i]).for_each(|(_, p)| {
        for w in walls {
            if let Some((d, _, n)) = w.look(*p, 0.06).filter(|l| l.0 < gap) {
                *p = add(*p, mul(n, gap - d));
            }
        }
        if let Some(z) = floor {
            p[2] = p[2].max(z + gap);
        }
    });
}

/// How many triangles of a cloth pass through another of its own.
pub fn crossings(x: &[V], tris: &[[u32; 3]], step: f64) -> usize { crossed(x, tris, step).len() }

/// Where they do.
pub fn crossed(x: &[V], tris: &[[u32; 3]], step: f64) -> Vec<V> {
    let tree = relay_mesh::bvh::Bvh::new(tris.iter().map(|t| t.map(|v| narrow(x[v as usize]))).collect());
    let mut n = Vec::new();
    let mut seen = std::collections::HashSet::new();
    for (i, t) in tris.iter().enumerate() {
        for k in 0..3 {
            let (a, b) = (t[k], t[(k + 1) % 3]);
            if a > b && seen.contains(&(b, a)) {
                continue;
            }
            seen.insert((a, b));
            let (p, q) = (x[a as usize], x[b as usize]);
            // From the middle both ways, so the triangles at the edge's ends are met last if at all.
            let d = sub(q, p);
            if len(d) > step * 4. {
                continue;
            }
            for (from, to) in [(add(p, mul(d, 0.02)), add(p, mul(d, 0.98))), (add(p, mul(d, 0.98)), add(p, mul(d, 0.02)))] {
                if let Some(h) = tree.segment_hits(narrow(from), narrow(to)) {
                    let o = tris[h.tri as usize];
                    if !o.contains(&a) && !o.contains(&b) && h.tri as usize != i {
                        n.push(mul(add(p, q), 0.5));
                        break;
                    }
                }
            }
        }
    }
    n
}

// ------------------------------------------------------------------ what is made of it

/// The mesh of a cloth: a sheet with a thickness and a hem, or a cord along one of its lines.
pub fn make(c: &Cloth, files: &Files) -> Result<Mesh, String> {
    let f = lies(c, files)?;
    let p = &f.pattern;
    if let Some((line, r)) = &c.cord {
        return cord(p, line, *r);
    }
    let (m, border) = sheet(c, p)?;
    if let Some(e) = &c.extra {
        use crate::recipe::Extra;
        let half = |v| half(c.t as f32, &border, v);
        let on = row::On { pattern: p, sheet: &m, half: &half, t: c.t as f32 };
        match e { Extra::Row(r) => return row::row(r, &on, files), Extra::Ribbon(r) => return row::edging(r, &on), Extra::Strap(g) => return row::strap(g, &on), _ => {} }
        return trim::extra(e, c.trim.as_deref(), &laid(c, p, &m, &half)?, files);
    }
    if c.t > 0. && p.air.is_none() {
        let mut o = thick(&m, c.t as f32, &border, matches!(c.fall.cut, Cut::Wear(_)), c.hem as f32);
        if matches!(c.fall.cut, Cut::Wear(_) | Cut::Sewn(_)) {
            // Which side of it a face is on, for what is worn over and under it.
            let (n, front) = (o.faces(), m.faces());
            o.set_layer("worn", Domain::Face, Data::U32(Arc::new((0..n).map(|f| u32::from(f >= front)).collect())));
            if let Cut::Wear(w) = &c.fall.cut { if w.kind == "apron" { o.append(&worn::tied(w, p, c.t, files)?) } else if matches!(w.kind.as_str(), "neckcloth" | "neckerchief") { o.append(&worn::ends(w, p, c.t, files)?) } }
            if let Some(t) = &c.trim {
                if let Some(more) = trim::add_all(t, &laid(c, p, &m, &|v| half(c.t as f32, &border, v))?, files)? { o.append(&more) }
            }
            if let Some((n, r)) = c.holes { if let Some(more) = trim::holes(c.trim.as_deref(), &laid(c, p, &m, &|v| half(c.t as f32, &border, v))?, n as usize, r as f32)? { o.append(&more) } }
        }
        if let Cut::Wear(w) = &c.fall.cut { used(&mut o, w, files)? }
        Ok(o)
    } else { let mut m = m; let n = m.faces(); m.set_layer("wear", Domain::Face, Data::F32(Arc::new(vec![0.; n]))); Ok(m) }
}

/// Marks where a body wears its clothes: rubbed at elbow, knee and seat (`use`), creased where a limb bends (`bend`), damp under the
/// arms, down the back and at the neck (`sweat`).
fn used(m: &mut Mesh, w: &crate::recipe::Wear, files: &Files) -> Result<(), String> {
    use relay_mesh::math::{len, sub};
    let Some(f) = wear::figure(&w.on, files)? else { return Ok(()) };
    let g = crate::rig::globals(&f.joints, &f.rest());
    let bone = |n: &str| f.joints.iter().position(|j| crate::rig::moved::plain(&j.name) == n).map(|i| g[i].t);
    let (Some(neck), Some(hip), Some(foot)) = (bone("neck_01"), bone("pelvis"), bone("foot_l")) else { return Ok(()) };
    let k = ((neck[2] - foot[2]) / 1.4).clamp(0.2, 4.);
    let near = |p: [f32; 3], c: [f32; 3], r: f32| { let x = (1. - len(sub(p, c)) / (r * k)).clamp(0., 1.); x * x * (3. - 2. * x) };
    let (elbows, knees): (Vec<_>, Vec<_>) = (["lowerarm_l", "lowerarm_r"].iter().filter_map(|n| bone(n)).collect(), ["calf_l", "calf_r"].iter().filter_map(|n| bone(n)).collect());
    let arms: Vec<_> = ["upperarm_l", "upperarm_r"].iter().filter_map(|n| bone(n)).map(|a| [a[0] + (neck[0] - a[0]) * 0.12, a[1], a[2] - 0.075 * k]).collect();
    let hips: Vec<_> = ["thigh_l", "thigh_r"].iter().filter_map(|n| bone(n)).map(|h| [h[0], h[1] + 0.10 * k, h[2] - 0.02 * k]).collect();
    let hangs = w.skirt.is_some();
    let most = |of: &[[f32; 3]], p: [f32; 3], r: f32| of.iter().map(|c| near(p, *c, r)).fold(0f32, f32::max);
    let (mut rub, mut bend, mut sweat) = (Vec::new(), Vec::new(), Vec::new());
    for p in m.positions.iter() {
        // The outer side of an elbow is behind it, that of a knee before it.
        let behind = |c: &[f32; 3], way: f32| [c[0], c[1] + way * 0.045 * k, c[2]];
        let e = elbows.iter().map(|c| near(*p, behind(c, 1.), 0.115)).fold(0f32, f32::max);
        let n = if hangs { 0. } else { knees.iter().map(|c| near(*p, behind(c, -1.), 0.135)).fold(0f32, f32::max) };
        rub.push(e.max(n).max(most(&hips, *p, 0.13) * 0.8));
        bend.push(most(&elbows, *p, 0.13).max(if hangs { 0. } else { most(&knees, *p, 0.16) }));
        let spine = if p[1] > neck[1] { near([p[0] * 1.6 - neck[0] * 0.6, p[1], (p[2] - neck[2]) * 0.6 + neck[2]], [neck[0], neck[1] + 0.09 * k, neck[2] - 0.10 * k], 0.20) } else { 0. };
        sweat.push(most(&arms, *p, 0.165).max(near(*p, neck, 0.135) * 0.8).max(spine).max(near(*p, [hip[0], hip[1] + 0.11 * k, hip[2] + 0.13 * k], 0.12) * 0.7));
    }
    for (n, v) in [("mark:use", rub), ("mark:bend", bend), ("mark:sweat", sweat)] { m.set_layer(n, Domain::Point, Data::F32(Arc::new(v))) }
    Ok(())
}

/// A garment as it fell, before it was thinned, for a normal map to be baked from: the outer side made smooth and fine, the rest
/// of it as it is. None of what is no garment cut to a body.
pub fn detailed(s: &Shape, files: &Files) -> Result<Option<Mesh>, String> {
    use rayon::prelude::*;
    let Shape::Solid(s) = s else { return Ok(None) };
    let crate::recipe::Solid::Cloth(c) = s.as_ref() else { return Ok(None) };
    if c.cord.is_some() || c.extra.is_some() || c.t <= 0. || !matches!(&c.fall.cut, Cut::Wear(w) if w.fit.is_some()) { return Ok(None) }
    let f = lies(c, files)?;
    let front = sheet(c, &f.pattern)?.0.faces();
    let mut sheet = rounded(&whole(&f.pattern));
    // The narrow folds between the wide ones, which no game's triangles are spent on.
    if let Some(s) = &f.pattern.slack {
        let n = crate::rig::smooth_normals(&sheet);
        let mut arm = vec![false; sheet.vertices()];
        f.pattern.arms.iter().for_each(|v| arm[*v as usize] = true);
        // A point made in the middle of a side is of what the points of its face are.
        for t in sheet.tris() { if t.iter().any(|v| (*v as usize) < f.pattern.at.len() && arm[*v as usize]) { t.iter().for_each(|v| if *v as usize >= f.pattern.at.len() { arm[*v as usize] = true }) } }
        let heavy = slack::heavy(c.fall.fabric.bend);
        let at: Vec<[f32; 3]> = sheet.positions.par_iter().enumerate().map(|(i, p)| relay_mesh::math::add(*p, relay_mesh::math::mul(n[i], s.stands(p.map(|x| x as f64), heavy, arm[i], true) as f32))).collect();
        sheet.positions = at.into();
    }
    let n = crate::rig::smooth_normals(&sheet);
    let half = c.t as f32 * 0.5;
    let tris: Vec<[u32; 3]> = sheet.tris().collect();
    let mut o = Mesh::from_triangles(sheet.positions.iter().zip(&n).map(|(p, n)| relay_mesh::math::add(*p, relay_mesh::math::mul(*n, half))).collect(), &tris);
    o.set_layer("uv", Domain::Corner, Data::V2(Arc::new(sheet.v2s("uv").unwrap_or_default().to_vec())));
    o.set_layer("normal", Domain::Corner, Data::V3(Arc::new(o.corner_verts.iter().map(|v| n[*v as usize]).collect())));
    o.set_layer(crate::tex::sewn::SEWN, Domain::Face, Data::F32(Arc::new(vec![crate::tex::sewn::SHEET; tris.len()])));
    let mut rest = make(c, files)?.select_faces(|t| t >= front);
    // What is whole all round, as the thread of a buttonhole, stays so; all else is sewn down by its edge.
    let sewn: Vec<f32> = rest.f32s(crate::tex::sewn::SEWN).map_or_else(|| vec![crate::tex::sewn::PATCH; rest.faces()], |s| s.iter().map(|k| if *k == crate::tex::sewn::WHOLE { *k } else { crate::tex::sewn::PATCH }).collect());
    rest.set_layer(crate::tex::sewn::SEWN, Domain::Face, Data::F32(Arc::new(sewn)));
    rest.layers.retain(|l| matches!(l.name.as_str(), "uv" | "soft" | crate::tex::sewn::SEWN));
    rest = rest.compact();
    let own = crate::rig::smooth_normals(&rest);
    let soft = rest.f32s("soft").map(<[f32]>::to_vec);
    let normal = (0..rest.corners()).map(|c| if soft.as_ref().is_some_and(|s| s[c / 3] == 1.) { own[rest.corner_verts[c] as usize] } else { rest.face_normal(c / 3) }).collect();
    rest.set_layer("normal", Domain::Corner, Data::V3(Arc::new(normal)));
    rest.layers.retain(|l| l.name != "soft");
    o.append(&rest);
    Ok(Some(o))
}

/// How far each side is from the sheet at a point: more where it is folded over.
fn half(t: f32, border: &[f32], v: usize) -> f32 {
    t * 0.5 * (1. + 0.8 * border.get(v).copied().unwrap_or(0.))
}

fn laid<'a>(c: &'a Cloth, p: &'a Pattern, m: &'a Mesh, half: &'a dyn Fn(usize) -> f32) -> Result<trim::Laid<'a>, String> {
    let Cut::Wear(wear) = &c.fall.cut else { return Err("only a garment, cloth.wear(..), takes this".into()) };
    Ok(trim::Laid { wear, pattern: p, sheet: m, half, t: c.t as f32 })
}

/// All of a cloth as it fell, and where each corner of it is on the flat cloth.
fn whole(p: &Pattern) -> Mesh {
    let mut m = Mesh::from_triangles(p.at.iter().map(|q| narrow(*q)).collect(), &p.tris);
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(p.flat.iter().flatten().map(|q| q.map(|x| x as f32)).collect())));
    m
}

/// The one sheet a cloth is made from, thinned, and which of its points are where it is folded over.
fn sheet(c: &Cloth, p: &Pattern) -> Result<(Mesh, Vec<f32>), String> {
    let mut m = whole(p);
    // A sheet fell in triangles as wide as its narrowest folds: rounded off, it has the same number where it bends.
    let mut most = c.tris as usize;
    if !matches!(c.fall.cut, Cut::Wear(_)) && p.air.is_none() {
        let sides = if c.t > 0. { 2 } else { 1 };
        // Asked for more, it has them: up to four times as many are there to keep.
        if most == 0 { most = m.faces() * sides }
        // Folds that were worked out are as round as they were made.
        if !matches!(c.fall.cut, Cut::Sewn(_)) { m = rounded(&m) }
    }
    // How far each point is from the border, for the hem.
    let mut border: Vec<f32> = Vec::new();
    if c.hem > 0. && p.air.is_none() {
        border = from_border(&m, c.hem as f32);
    }
    let closed = p.air.is_some();
    let sides = if closed || c.t <= 0. { 1 } else { 2 };
    if most > 0 && m.faces() * sides > most {
        m.set_layer("was", Domain::Corner, Data::U32(m.corner_verts.clone()));
        m = if matches!(c.fall.cut, Cut::Wear(_)) || p.air.is_some() { crate::solid::fewer_sewn(&m, most / sides)? } else { crate::solid::fewer_flat(&m, most / sides)? }.compact();
        if !border.is_empty() {
            let was = m.u32s("was").ok_or("the cloth lost its points")?.to_vec();
            let mut b = vec![0f32; m.vertices()];
            m.corner_verts.iter().zip(&was).for_each(|(v, w)| b[*v as usize] = border[*w as usize]);
            border = b;
        }
        m.layers.retain(|l| l.name == "uv");
        if matches!(c.fall.cut, Cut::Wear(_)) { for _ in 0..2 { (m, border) = rims(&m, border, 0.006) } }
    }
    if let Some([edge, under]) = c.fine {
        // On the sheet, so that both of its sides are cut alike.
        if !border.is_empty() { m.set_layer("border", Domain::Point, Data::F32(Arc::new(border))); }
        m = crate::rig::swing::finer(m, edge as f32, under as f32);
        border = m.f32s("border").map(<[f32]>::to_vec).unwrap_or_default();
        m.layers.retain(|l| l.name == "uv");
    }
    Ok((m, border))
}

/// A sheet with each triangle cut in four and its points moved onto the smooth surface they are near (Loop's
/// rule), its border onto the smooth line that runs round it, but for the corners of that.
fn rounded(m: &Mesh) -> Mesh {
    use relay_mesh::math::{add, dot, lerp, mul, sub, unit};
    let e = relay_mesh::Edges::new(m);
    let (n, at) = (m.vertices(), &m.positions);
    let open: Vec<bool> = (0..e.len()).map(|i| e.kind(m, i) != relay_mesh::EdgeKind::Manifold).collect();
    let mut sum = vec![([0f32; 3], 0u32); n];
    // Along the border: the points on either side of each, and how many there are.
    let mut round = vec![([[0f32; 3]; 2], 0usize); n];
    for (v, open) in e.verts.iter().zip(&open) {
        for (a, b) in [(v[0] as usize, v[1] as usize), (v[1] as usize, v[0] as usize)] {
            sum[a] = (add(sum[a].0, at[b]), sum[a].1 + 1);
            if *open { let r = &mut round[a]; if r.1 < 2 { r.0[r.1] = at[b] } r.1 += 1 }
        }
    }
    let mut to: Vec<[f32; 3]> = (0..n).map(|v| match round[v] {
        (_, 0) if sum[v].1 >= 3 => {
            let k = sum[v].1 as f32;
            let b = if sum[v].1 == 3 { 3. / 16. } else { 3. / (8. * k) };
            add(mul(at[v], 1. - b * k), mul(sum[v].0, b))
        }
        ([a, b], 2) if dot(unit(sub(at[v], a)), unit(sub(b, at[v]))) > 0.5 => add(mul(at[v], 0.75), mul(add(a, b), 0.125)),
        _ => at[v],
    }).collect();
    to.extend((0..e.len()).map(|i| {
        let [a, b] = e.verts[i].map(|v| at[v as usize]);
        if open[i] { return lerp(a, b, 0.5) }
        let across = e.corners_of(i).iter().fold([0f32; 3], |s, c| { let c = *c as usize; add(s, at[m.corner_verts[c / 3 * 3 + (c + 2) % 3] as usize]) });
        add(mul(add(a, b), 0.375), mul(across, 0.125))
    }));
    let uv = m.v2s("uv").unwrap_or_default();
    let (mut tris, mut flat) = (Vec::with_capacity(m.faces() * 4), Vec::with_capacity(m.faces() * 12));
    for f in 0..m.faces() {
        let v = m.face_verts(f);
        let mid: [u32; 3] = std::array::from_fn(|k| n as u32 + e.corner_edge[f * 3 + k]);
        let u: [[f32; 2]; 3] = std::array::from_fn(|k| uv[f * 3 + k]);
        let half = |a: usize, b: usize| [(u[a][0] + u[b][0]) / 2., (u[a][1] + u[b][1]) / 2.];
        let h = [half(0, 1), half(1, 2), half(2, 0)];
        tris.extend([[v[0], mid[0], mid[2]], [mid[0], v[1], mid[1]], [mid[2], mid[1], v[2]], mid]);
        flat.extend([u[0], h[0], h[2], h[0], u[1], h[1], h[2], h[1], u[2], h[0], h[1], h[2]]);
    }
    let mut o = Mesh::from_triangles(to, &tris);
    o.set_layer("uv", Domain::Corner, Data::V2(Arc::new(flat)));
    o
}

/// A thinned sheet with the long sides of its border cut in two and brought onto the round line that goes through its points: a
/// cuff is looked at from near, and its corners show there before any others.
fn rims(m: &Mesh, border: Vec<f32>, long: f32) -> (Mesh, Vec<f32>) {
    use relay_mesh::math::{add, dot, len, lerp, mul, sub, unit};
    let e = relay_mesh::Edges::new(m);
    let at = &m.positions;
    let open: Vec<usize> = (0..e.len()).filter(|i| e.kind(m, *i) == relay_mesh::EdgeKind::Open).collect();
    let mut round: Vec<([u32; 2], usize)> = vec![([0; 2], 0); m.vertices()];
    for i in &open { let [a, b] = e.verts[*i]; for (a, b) in [(a, b), (b, a)] { let r = &mut round[a as usize]; if r.1 < 2 { r.0[r.1] = b } r.1 += 1 } }
    let mut to = at.to_vec();
    let mut border = border;
    let mut mid = vec![u32::MAX; e.len()];
    for i in open {
        let [a, b] = e.verts[i];
        let (p, q) = (at[a as usize], at[b as usize]);
        if len(sub(p, q)) < long { continue }
        // The next one along on either side, but past a corner.
        let next = |v: u32, from: u32| { let r = round[v as usize]; (r.1 == 2).then(|| at[r.0[usize::from(r.0[0] == from)] as usize]).filter(|n| dot(unit(sub(at[v as usize], at[from as usize])), unit(sub(*n, at[v as usize]))) > 0.6) };
        let one = match (next(a, b), next(b, a)) {
            (Some(s), Some(t)) => sub(mul(add(p, q), 9. / 16.), mul(add(s, t), 1. / 16.)),
            (Some(s), None) => sub(add(mul(p, 0.75), mul(q, 0.375)), mul(s, 0.125)),
            (None, Some(t)) => sub(add(mul(q, 0.75), mul(p, 0.375)), mul(t, 0.125)),
            _ => lerp(p, q, 0.5),
        };
        mid[i] = to.len() as u32;
        to.push(one);
        if !border.is_empty() { border.push(border[a as usize].min(border[b as usize])) }
    }
    let uv = m.v2s("uv").unwrap_or_default();
    let (mut tris, mut flat) = (Vec::with_capacity(m.faces()), Vec::with_capacity(m.corners()));
    for f in 0..m.faces() {
        // Its corners and the new points on its sides, in order round it: cut into a fan from a new one.
        let v = m.face_verts(f);
        let mut ring: Vec<(u32, [f32; 2], bool)> = Vec::with_capacity(6);
        for k in 0..3 {
            let (u, w) = (uv[f * 3 + k], uv[f * 3 + (k + 1) % 3]);
            ring.push((v[k], u, false));
            let n = mid[e.corner_edge[f * 3 + k] as usize];
            if n != u32::MAX { ring.push((n, [(u[0] + w[0]) / 2., (u[1] + w[1]) / 2.], true)) }
        }
        let k = ring.iter().position(|x| x.2).unwrap_or(0);
        ring.rotate_left(k);
        for i in 1..ring.len() - 1 { let t = [ring[0], ring[i], ring[i + 1]]; tris.push(t.map(|x| x.0)); flat.extend(t.map(|x| x.1)) }
    }
    let mut o = Mesh::from_triangles(to, &tris);
    o.set_layer("uv", Domain::Corner, Data::V2(Arc::new(flat)));
    (o, border)
}

/// How far in from the border each point is, along the cloth, up to a little past `hem`; 1 at
/// the border to 0 past the hem.
fn from_border(m: &Mesh, hem: f32) -> Vec<f32> {
    let e = relay_mesh::Edges::new(m);
    let mut far = vec![f32::MAX; m.vertices()];
    (0..e.len()).filter(|i| e.kind(m, *i) == relay_mesh::EdgeKind::Open).for_each(|i| e.verts[i].iter().for_each(|v| far[*v as usize] = 0.));
    let l: Vec<f32> = e.verts.iter().map(|v| relay_mesh::math::len(relay_mesh::math::sub(m.positions[v[0] as usize], m.positions[v[1] as usize]))).collect();
    for _ in 0..24 {
        for (v, l) in e.verts.iter().zip(&l) {
            let [a, b] = v.map(|v| v as usize);
            far[a] = far[a].min(far[b] + l);
            far[b] = far[b].min(far[a] + l);
        }
    }
    far.into_iter().map(|d| if d <= hem { 1. } else { 0. }).collect()
}

/// Both sides of a sheet, `t` apart, twice that where it is folded over, and its rim.
fn thick(m: &Mesh, t: f32, border: &[f32], sewn: bool, hem: f32) -> Mesh {
    use relay_mesh::math::{add, mul};
    let n = crate::rig::smooth_normals(m);
    let half = |v: usize| half(t, border, v);
    let count = m.vertices() as u32;
    let mut at: Vec<[f32; 3]> = (0..m.vertices()).map(|v| add(m.positions[v], mul(n[v], half(v)))).collect();
    at.extend((0..m.vertices()).map(|v| add(m.positions[v], mul(n[v], -half(v)))));
    let uv = m.v2s("uv").map(<[[f32; 2]]>::to_vec).unwrap_or_default();
    let mut tris: Vec<[u32; 3]> = Vec::with_capacity(m.faces() * 2);
    let mut u = Vec::with_capacity(m.corners() * 2);
    for (f, v) in m.tris().enumerate() {
        tris.push(v);
        u.extend(&uv[f * 3..f * 3 + 3]);
    }
    let front = tris.len();
    for (f, v) in m.tris().enumerate() {
        tris.push([v[0], v[2], v[1]].map(|v| v + count));
        u.extend([uv[f * 3], uv[f * 3 + 2], uv[f * 3 + 1]]);
    }
    let back = tris.len();
    let e = relay_mesh::Edges::new(m);
    for i in 0..e.len() {
        if e.kind(m, i) == relay_mesh::EdgeKind::Open {
            let c = e.corners_of(i)[0] as usize;
            let d = c / 3 * 3 + (c + 1) % 3;
            let (a, b) = (m.corner_verts[c], m.corner_verts[d]);
            tris.extend([[b, a, a + count], [b, a + count, b + count]]);
            u.extend([uv[d], uv[c], uv[c], uv[d], uv[c], uv[d]]);
        }
    }
    let faces = tris.len();
    let strips = panels(m, &uv, sewn, &tris[back..], &|v| half(v) * 2.);
    let mut o = Mesh::from_triangles(at, &tris);
    if let Some(s) = strips { o.set_layer(crate::ornament::STRIP, Domain::Corner, Data::V3(Arc::new(s))) }
    o.set_layer("uv", Domain::Corner, Data::V2(Arc::new(u)));
    o.set_layer("wear", Domain::Face, Data::F32(Arc::new((0..faces).map(|f| if f >= back { 1. } else { 0. }).collect())));
    o.set_layer("inner", Domain::Face, Data::F32(Arc::new((0..faces).map(|f| if f >= front && f < back { 1. } else { 0. }).collect())));
    // A hem is stitched near its inner edge; what has none, close to where it was turned in.
    let deep = if hem > 0. { (hem * 0.85).min(0.045) } else { 0.005 };
    o.set_layer(crate::tex::sewn::SEWN, Domain::Face, Data::F32(Arc::new((0..faces).map(|f| if f < back { crate::tex::sewn::SHEET + deep } else { 0. }).collect())));
    // A fold is round where two of its triangles meet sharply too, and a sheet lies in one piece for its paint; the rim has its edge.
    o.set_layer("soft", Domain::Face, Data::F32(Arc::new((0..faces).map(|f| if f < back { 1. } else { 2. }).collect())));
    o
}

/// How a cloth's two sides and its rim lie flat, for its paint and its ornament: see
/// [`crate::ornament::STRIP`]. Each piece as it was cut; `sewn` ones have edges that are no hems.
/// None of a piece that lies over itself.
fn panels(m: &Mesh, uv: &[[f32; 2]], sewn: bool, rim: &[[u32; 3]], thick: &dyn Fn(usize) -> f32) -> Option<Vec<[f32; 3]>> {
    let n = m.faces();
    if n == 0 || uv.len() != n * 3 { return None }
    // Faces of one piece have an edge at the same place on it.
    let mut whose: Vec<u32> = (0..n as u32).collect();
    fn root(w: &mut [u32], mut i: u32) -> u32 { while w[i as usize] != i { w[i as usize] = w[w[i as usize] as usize]; i = w[i as usize] } i }
    let mut edge: std::collections::HashMap<[u32; 2], (u32, [[f32; 2]; 2])> = std::collections::HashMap::with_capacity(n * 2);
    let v = &m.corner_verts;
    for c in 0..n * 3 {
        let d = c / 3 * 3 + (c + 1) % 3;
        let (a, b) = if v[c] < v[d] { (c, d) } else { (d, c) };
        let own = [uv[a], uv[b]];
        match edge.entry([v[a], v[b]]) {
            std::collections::hash_map::Entry::Vacant(e) => { e.insert((c as u32 / 3, own)); }
            std::collections::hash_map::Entry::Occupied(e) => {
                let (f, o) = *e.get();
                if (0..2).all(|k| (0..2).all(|x| (o[k][x] - own[k][x]).abs() < 1e-5)) {
                    let (p, q) = (root(&mut whose, f), root(&mut whose, c as u32 / 3));
                    whose[p.max(q) as usize] = p.min(q);
                }
            }
        }
    }
    let mut number: std::collections::BTreeMap<u32, u32> = Default::default();
    let mut of: Vec<u32> = (0..n as u32).map(|f| { let r = root(&mut whose, f); let next = number.len() as u32; *number.entry(r).or_insert(next) }).collect();
    // One that lies over itself is cut across, and its halves again, until none does.
    let mut faces: Vec<(Vec<u32>, u32)> = vec![(Vec::new(), 0); number.len()];
    (0..n).for_each(|f| faces[of[f] as usize].0.push(f as u32));
    let mut flat: Vec<bool> = Vec::new();
    while flat.len() < faces.len() {
        let k = flat.len();
        let at = |f: u32| [0, 1, 2].map(|c| uv[f as usize * 3 + c]);
        let ok = lies_flat(&faces[k].0.iter().map(|f| at(*f)).collect::<Vec<_>>());
        let times = faces[k].1;
        if ok || times >= 4 || faces[k].0.len() < 40 { flat.push(ok); continue }
        let own = std::mem::take(&mut faces[k].0);
        let mid = |f: u32, x: usize| at(f).iter().map(|p| p[x]).sum::<f32>();
        let long = |x: usize| { let (a, b) = own.iter().fold((f32::MAX, f32::MIN), |(a, b), f| (a.min(mid(*f, x)), b.max(mid(*f, x)))); b - a };
        let x = usize::from(long(1) > long(0));
        let mut all: Vec<f32> = own.iter().map(|f| mid(*f, x)).collect();
        all.sort_by(f32::total_cmp);
        let half = all[all.len() / 2];
        let (a, b): (Vec<u32>, Vec<u32>) = own.into_iter().partition(|f| mid(*f, x) < half);
        if a.is_empty() || b.is_empty() { faces[k] = (if a.is_empty() { b } else { a }, 4); continue }
        faces[k] = (a, times + 1);
        faces.push((b, times + 1));
    }
    faces.iter().enumerate().for_each(|(k, l)| l.0.iter().for_each(|f| of[*f as usize] = k as u32));
    let pieces = faces.len();
    if !flat.contains(&true) { return None }
    // The share after a panel's number says that what it is sewn to goes on with it.
    let mark = if sewn { crate::ornament::SEWN } else { 0. };
    let mut out = Vec::with_capacity((n * 2 + rim.len()) * 3);
    for f in 0..n {
        let k = if flat[of[f] as usize] { -(of[f] as f32 + 1. + mark) } else { 0. };
        (0..3).for_each(|c| { let u = uv[f * 3 + c]; out.push([u[0], u[1], k]) });
    }
    for f in 0..n {
        let k = if flat[of[f] as usize] { -((of[f] as usize + pieces) as f32 + 1. + mark) } else { 0. };
        [0, 2, 1].iter().for_each(|c| { let u = uv[f * 3 + c]; out.push([u[0], u[1], k]) });
    }
    // The rim, two faces a step: round each edge in lengths of a metre at most.
    let count = m.vertices() as u32;
    let mut next: std::collections::BTreeMap<u32, (u32, usize)> = Default::default();
    rim.iter().step_by(2).enumerate().for_each(|(i, t)| { next.insert(t[1], (t[0], i)); });
    let mut lay = vec![[0f32; 3]; rim.len() * 3];
    let mut strip = 1f32;
    while let Some(first) = { let ends: std::collections::HashSet<u32> = next.values().map(|x| x.0).collect(); next.keys().find(|k| !ends.contains(k)).or(next.keys().next()).copied() } {
        let (mut a, mut s) = (first, 0f32);
        while let Some((b, i)) = next.remove(&a) {
            let l = relay_mesh::math::len(relay_mesh::math::sub(m.positions[b as usize], m.positions[a as usize]));
            for (k, t) in rim[i * 2..i * 2 + 2].iter().enumerate() {
                for (c, v) in t.iter().enumerate() {
                    lay[(i * 2 + k) * 3 + c] = [if v % count == b { s + l } else { s }, if *v < count { thick(a as usize) } else { 0. }, strip];
                }
            }
            s += l;
            a = b;
            if s > 1. { (s, strip) = (0., strip + 1.) }
        }
        strip += 1.;
    }
    out.extend(lay);
    Some(out)
}

/// Whether a flat piece covers no place twice, but for a hair: garments laid flat by force may.
fn lies_flat(tris: &[[[f32; 2]; 3]]) -> bool {
    let area = |t: &[[f32; 2]; 3]| ((t[1][0] - t[0][0]) * (t[2][1] - t[0][1]) - (t[1][1] - t[0][1]) * (t[2][0] - t[0][0])) / 2.;
    let (all, up): (f32, f32) = tris.iter().map(area).fold((0., 0.), |(a, u), x| (a + x.abs(), u + x));
    if all <= 0. || up.abs() < all * 0.99 { return false }
    let (lo, hi) = tris.iter().flatten().fold(([f32::MAX; 2], [f32::MIN; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
    let cell = (all.sqrt() / 220.).max(1e-5);
    let n = [0, 1].map(|k| ((hi[k] - lo[k]) / cell) as usize + 1);
    if n[0] * n[1] > 4_000_000 { return false }
    let mut seen = vec![0u8; n[0] * n[1]];
    for t in tris {
        let whole = area(t) * 2.;
        if whole.abs() < 1e-14 { continue }
        let g = |k: usize| { let (a, b) = t.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p[k]), b.max(p[k]))); (((a - lo[k]) / cell - 0.5).ceil().max(0.) as usize, ((b - lo[k]) / cell - 0.5).floor().max(-1.) as isize) };
        let ((x0, x1), (y0, y1)) = (g(0), g(1));
        for y in y0 as isize..=y1.min(n[1] as isize - 1) {
            for x in x0 as isize..=x1.min(n[0] as isize - 1) {
                let p = [lo[0] + (x as f32 + 0.5) * cell, lo[1] + (y as f32 + 0.5) * cell];
                let side = |a: [f32; 2], b: [f32; 2]| ((b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])) / whole;
                if side(t[0], t[1]) > 0. && side(t[1], t[2]) > 0. && side(t[2], t[0]) > 0. { let s = &mut seen[y as usize * n[0] + x as usize]; *s = s.saturating_add(1) }
            }
        }
    }
    let (once, twice) = seen.iter().fold((0usize, 0usize), |(a, b), s| (a + usize::from(*s > 0), b + usize::from(*s > 1)));
    twice * 200 < once
}

/// A round cord along a line drawn on the cloth as it was cut, smooth through its places, wherever that fell.
fn drawn(p: &Pattern, line: &[[f64; 2]], r: f64) -> Result<Mesh, String> {
    let g = |i: isize| line[i.clamp(0, line.len() as isize - 1) as usize];
    let mut on: Vec<[f64; 2]> = Vec::new();
    for i in 0..line.len() as isize - 1 {
        let (a, b, c, d) = (g(i - 1), g(i), g(i + 1), g(i + 2));
        let n = ((c[0] - b[0]).hypot(c[1] - b[1]) / 0.004).ceil().clamp(1., 2000.) as usize;
        on.extend((0..n + usize::from(i + 2 == line.len() as isize)).map(|k| {
            let t = k as f64 / n as f64;
            [0, 1].map(|k| 0.5 * (2. * b[k] + (c[k] - a[k]) * t + (2. * a[k] - 5. * b[k] + 4. * c[k] - d[k]) * t * t + (3. * b[k] - a[k] - 3. * c[k] + d[k]) * t * t * t))
        }));
    }
    // The triangle it is in, looked for from the one before it on: a line stays near where it was.
    let mut last = 0;
    let found: Vec<Option<[f64; 3]>> = on.iter().map(|q| {
        let n = p.tris.len();
        let (t, w) = (0..n).map(|k| (last + k) % n).find_map(|t| {
            let [a, b, c] = p.flat[t];
            let all = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
            let v = ((q[0] - a[0]) * (c[1] - a[1]) - (q[1] - a[1]) * (c[0] - a[0])) / all;
            let w = ((b[0] - a[0]) * (q[1] - a[1]) - (b[1] - a[1]) * (q[0] - a[0])) / all;
            (v >= -1e-6 && w >= -1e-6 && v + w <= 1. + 1e-6).then_some((t, [1. - v - w, v, w]))
        })?;
        last = t;
        Some((0..3).fold([0.; 3], |s, k| add(s, mul(p.at[p.tris[t][k] as usize], w[k]))))
    }).collect();
    // Past the cloth at its ends it is cut off; over a hole it would hang in the air.
    let (from, to) = (found.iter().position(Option::is_some).unwrap_or(0), found.iter().rposition(Option::is_some).map_or(0, |i| i + 1));
    if let Some(k) = (from..to).find(|k| found[*k].is_none()) {
        return Err(format!("cord(): the line leaves the cloth at ({:.2}, {:.2}), over a hole or past its edge, and comes back: draw it in pieces, a cord for each", on[k][0], on[k][1]));
    }
    let pts: Vec<[f64; 3]> = found[from..to].iter().flatten().copied().collect();
    if pts.len() < 2 {
        let (lo, hi) = p.flat.iter().flatten().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), q| ([0, 1].map(|k| l[k].min(q[k])), [0, 1].map(|k| h[k].max(q[k]))));
        return Err(format!("cord(): the line is beside the cloth, which as it was cut goes from ({:.2}, {:.2}) to ({:.2}, {:.2})", lo[0], lo[1], hi[0], hi[1]));
    }
    let n = pts.len();
    let mut pts = pts;
    for _ in 0..2 { pts = (0..n).map(|i| if i == 0 || i == n - 1 { pts[i] } else { mul(add(add(pts[i - 1], pts[i]), pts[i + 1]), 1. / 3.) }).collect() }
    shape_mesh(&Shape::Tube { pts, radii: vec![r; n], seg: 7, cap: true, closed: false }, &Files::new())
}

/// A round cord along each of a cloth's lines of that name; "hem" of a rectangle is its four sides.
fn cord(p: &Pattern, line: &CordOn, r: f64) -> Result<Mesh, String> {
    let line = match line { CordOn::Named(n) => n.as_str(), CordOn::Drawn(l) => return drawn(p, l, r) };
    let mut of: Vec<_> = p.lines.iter().filter(|l| l.0 == line && l.1.len() > 2).cloned().collect();
    if of.is_empty() && line == "hem" && p.lines.len() == 4 && p.lines.iter().all(|l| !l.2) {
        let mut round = p.lines[0].1.clone();
        for (_, l, _) in &p.lines[1..] {
            let on = round[round.len() - 1];
            if l[0] == on { round.extend(&l[1..]) } else { round.extend(l.iter().rev().skip(1)) }
        }
        round.pop();
        of.push(("hem", round, true));
    }
    if of.is_empty() {
        return Err(format!("this cloth has no line named {line:?}; it has {}", names(p)));
    }
    let mut out: Option<Mesh> = None;
    for (_, l, closed) in &of {
        let mut pts: Vec<[f64; 3]> = l.iter().map(|v| p.at[*v as usize]).collect();
        for _ in 0..2 {
            let n = pts.len();
            pts = (0..n).map(|i| if !closed && (i == 0 || i == n - 1) { pts[i] } else { mul(add(add(pts[(i + n - 1) % n], pts[i]), pts[(i + 1) % n]), 1. / 3.) }).collect();
        }
        let n = pts.len();
        let m = shape_mesh(&Shape::Tube { pts, radii: vec![r; n], seg: 7, cap: true, closed: *closed }, &Files::new())?;
        match &mut out { Some(o) => o.append(&m), None => out = Some(m) }
    }
    out.ok_or_else(|| "no cord".into())
}

/// What is said of each cloth in a shape, once it is made.
pub fn said(s: &Shape, files: &Files, out: &mut Vec<Said>) {
    if let Shape::Solid(s) = s {
        match s.as_ref() {
            crate::recipe::Solid::Cloth(c) if c.cord.is_none() && c.extra.is_none() => out.extend(fallen(&c.fall, files).ok().map(|f| f.said.clone())),
            crate::recipe::Solid::Moved { of, .. } | crate::recipe::Solid::Smooth { of, .. } | crate::recipe::Solid::Fewer { of, .. } => said(of, files, out),
            _ => {}
        }
    }
}

/// Where a garment's edges are, and its points, each with whether it is of a sleeve.
#[derive(Default)]
pub struct Sewn {
    pub edges: Vec<[f32; 3]>,
    pub points: Vec<([f32; 3], bool)>,
    pub tris: Vec<[u32; 3]>,
    pub held: Vec<u32>,
    pub fabric: Option<Fabric>,
    /// How thick it is made.
    pub t: f32,
    /// What it goes along with as it moves, when it was sewn in folds.
    pub ride: Option<Arc<sew::Ride>>,
    /// It is a strap: it goes just as what it is drawn tight on does.
    pub strap: bool,
}

/// The points and triangles of a strip of cloth.
pub type Strip = (Vec<[f32; 3]>, Vec<[u32; 3]>);

/// The band an apron is tied round the waist by, as a strip; none of any other garment.
pub fn girt(s: &Shape, files: &Files) -> Option<Strip> {
    let Shape::Solid(s) = s else { return None };
    match s.as_ref() {
        crate::recipe::Solid::Cloth(c) => match &c.fall.cut { Cut::Wear(w) if w.kind == "apron" => worn::girt(w, &lies(c, files).ok()?.pattern, c.t, files), _ => None },
        crate::recipe::Solid::Smooth { of, .. } | crate::recipe::Solid::Fewer { of, .. } => girt(of, files),
        _ => None,
    }
}

pub fn sewn(s: &Shape, files: &Files) -> Sewn {
    let Shape::Solid(s) = s else { return Sewn::default() };
    match s.as_ref() {
        crate::recipe::Solid::Cloth(c) => lies(c, files).map_or(Sewn::default(), |f| {
            let p = &f.pattern;
            let mut points: Vec<_> = p.at.iter().map(|q| (narrow(*q), false)).collect();
            p.arms.iter().for_each(|v| points[*v as usize].1 = true);
            Sewn { edges: p.lines.iter().flat_map(|l| &l.1).map(|v| narrow(p.at[*v as usize])).collect(), points, tris: p.tris.clone(), held: p.held.clone(), fabric: Some(c.fall.fabric), t: c.t as f32, ride: p.ride.clone(), strap: is_strap(&Shape::Solid(s.clone())) }
        }),
        crate::recipe::Solid::Moved { of, xf } => {
            let mut s = sewn(of, files);
            s.edges.iter_mut().chain(s.points.iter_mut().map(|p| &mut p.0)).for_each(|p| *p = xf.point(*p));
            if let Some(r) = &mut s.ride { Arc::make_mut(r).at.iter_mut().for_each(|p| *p = xf.point(*p)) }
            // Its mirror image faces out only when it is turned round.
            if xf.determinant() < 0. {
                s.tris.iter_mut().for_each(|t| t.swap(1, 2));
                if let Some(r) = &mut s.ride { Arc::make_mut(r).tris.iter_mut().for_each(|t| t.swap(1, 2)) }
            }
            s
        }
        crate::recipe::Solid::Smooth { of, .. } | crate::recipe::Solid::Fewer { of, .. } => sewn(of, files),
        _ => Sewn::default(),
    }
}

/// Cloth keeps the UVs of its flat pattern unless told otherwise.
pub fn uv_of(s: &Shape) -> crate::recipe::Uv {
    let mut s = s;
    while let Shape::Solid(b) = s {
        match b.as_ref() {
            crate::recipe::Solid::Cloth(_) => return crate::recipe::Uv::Kept,
            crate::recipe::Solid::Moved { of, .. } | crate::recipe::Solid::Smooth { of, .. } | crate::recipe::Solid::Fewer { of, .. } => s = of,
            _ => break,
        }
    }
    crate::recipe::Uv::Box
}

/// Makes a shape something other cloth is to lie on; whether that has any use for it.
pub fn lain_on(s: &mut Shape) -> bool {
    use crate::recipe::{Extra, Solid};
    if let Shape::Solid(b) = s {
        match b.as_mut() {
            Solid::Cloth(c) => {
                if let Some(t) = &mut c.trim { t.under = true }
                return !matches!(&c.extra, Some(Extra::Buttons { .. })) && !matches!(&c.extra, Some(Extra::Strap(g)) if g.part > 0) && !matches!(&c.extra, Some(Extra::Dress { what, .. }) if !matches!(what.as_str(), "facing" | "sash"));
            }
            Solid::Moved { of, .. } | Solid::Smooth { of, .. } | Solid::Fewer { of, .. } => return lain_on(of),
            _ => {}
        }
    }
    true
}

/// What fell for it, when it is cloth or goes with some.
pub fn fall_of(s: &Shape) -> Option<&Fall> {
    let Shape::Solid(b) = s else { return None };
    match b.as_ref() {
        crate::recipe::Solid::Cloth(c) => Some(&c.fall),
        crate::recipe::Solid::Moved { of, .. } | crate::recipe::Solid::Smooth { of, .. } | crate::recipe::Solid::Fewer { of, .. } => fall_of(of),
        _ => None,
    }
}

/// Whether it is only a cord along a cloth's edge, or its buttons or belt.
pub fn is_cord(s: &Shape) -> bool {
    matches!(s, Shape::Solid(s) if matches!(s.as_ref(), crate::recipe::Solid::Cloth(c) if c.cord.is_some() || c.extra.is_some()))
}

/// Whether it is a strap, or its buckle or thread.
pub fn is_strap(s: &Shape) -> bool {
    matches!(s, Shape::Solid(s) if matches!(s.as_ref(), crate::recipe::Solid::Cloth(c) if matches!(c.extra, Some(crate::recipe::Extra::Strap(_)))))
}

/// The same shape with the triangles of its cloth below `under` no longer than `edge`.
pub fn finer(s: &Shape, edge: f64, under: f64) -> Shape {
    use crate::recipe::Solid;
    let Shape::Solid(b) = s else { return s.clone() };
    Shape::Solid(Box::new(match b.as_ref() {
        Solid::Cloth(c) => Solid::Cloth(Box::new(Cloth { fine: Some([edge, under]), ..(**c).clone() })),
        Solid::Moved { of, xf } => Solid::Moved { of: finer(of, edge, under), xf: *xf },
        _ => return s.clone(),
    }))
}

/// The same shape for a quick look: cloth in it that is not there yet is to fall as a sheet of half as many threads each
/// way, an eighth of the work, and less of everything after it. What fell already is taken as it is, so only a changed
/// garment and those over it fall. None where nothing changes.
pub fn drafted(s: &Shape, files: &Files) -> Option<Shape> {
    use crate::recipe::Solid;
    let Shape::Solid(b) = s else { return None };
    Some(Shape::Solid(Box::new(match b.as_ref() {
        Solid::Cloth(c) => Solid::Cloth(Box::new(Cloth { fall: coarser(&c.fall, files)?, under: None, ..(**c).clone() })),
        Solid::Body(f) => Solid::Body(Box::new(drafted_on(f, files)?)),
        Solid::Moved { of, xf } => Solid::Moved { of: drafted(of, files)?, xf: *xf },
        Solid::Smooth { of, steps, sharp } => Solid::Smooth { of: drafted(of, files)?, steps: *steps, sharp: *sharp },
        Solid::Fewer { of, tris, error } => Solid::Fewer { of: drafted(of, files)?, tris: *tris, error: *error },
        _ => return None,
    })))
}

/// A figure with its cloth so; none where all of it is there.
pub fn drafted_on(f: &crate::recipe::FigureRecipe, files: &Files) -> Option<crate::recipe::FigureRecipe> {
    let mut f = f.clone();
    let mut any = false;
    for w in &mut f.parts {
        if let Some(s) = drafted(&w.part.shape, files) { w.part.shape = s; any = true }
    }
    any.then_some(f)
}

fn coarser(f: &Fall, files: &Files) -> Option<Fall> {
    if there(&key(f, files)) { return None }
    let mut g = f.clone();
    g.on.iter_mut().for_each(|s| if let Some(d) = drafted(s, files) { *s = d });
    match &mut g.cut {
        Cut::Wear(w) => if let Some(d) = drafted(&w.on, files) { w.on = d },
        Cut::Sewn(s) => if let Some(d) = s.edge.as_ref().and_then(|e| drafted(e, files)) { s.edge = Some(d) },
        _ => {}
    }
    let loose = match &g.cut { Cut::Wear(_) | Cut::Hang(_) => true, Cut::Scarf(s) => s.h / s.folds as f64 > f.step * 12., _ => false };
    if loose { (g.step, g.quick) = (f.step * 2., true) }
    (g != *f).then_some(g)
}

/// Whether a cloth fell already, here or for another process.
fn there(key: &Key) -> bool {
    if held().lock().unwrap_or_else(|e| e.into_inner()).0.get(key).is_some_and(|(s, _)| matches!(s.get(), Some(Ok(_)))) { return true }
    DISK.lock().unwrap_or_else(|e| e.into_inner()).as_ref().is_some_and(|d| d.join(format!("{}.cloth", crate::cache::hex(key))).exists())
}

/// How many buttons it is a row of, and how large.
pub fn buttons(s: &Shape) -> Option<(u32, f64)> {
    let Shape::Solid(b) = s else { return None };
    match b.as_ref() { crate::recipe::Solid::Cloth(c) => match &c.extra { Some(crate::recipe::Extra::Buttons { n, r }) => Some((*n, *r)), _ => None }, _ => None }
}

/// One more thing beside a garment, `mat` its stuff: braces that were asked for with the trousers lie on the shirt.
pub fn with(s: &Shape, what: &str, w: f64) -> Option<Shape> {
    let Shape::Solid(b) = s else { return None };
    let crate::recipe::Solid::Cloth(c) = b.as_ref() else { return None };
    if c.extra.is_some() || c.cord.is_some() || !matches!(&c.fall.cut, Cut::Wear(w) if ["shirt", "tshirt"].contains(&w.kind.as_str())) { return None }
    Some(Shape::Solid(Box::new(crate::recipe::Solid::Cloth(Box::new(Cloth { extra: Some(crate::recipe::Extra::Dress { what: what.into(), w }), ..(**c).clone() })))))
}

/// A shirt without its collar.
pub fn collarless(s: &mut Shape) {
    let Shape::Solid(b) = s else { return };
    let crate::recipe::Solid::Cloth(c) = b.as_mut() else { return };
    if !matches!(&c.fall.cut, Cut::Wear(w) if w.kind == "shirt") { return }
    if let Some(t) = c.trim.as_mut() { t.collar = 0. }
}

/// The stuff of one thing of a garment's outfit.
pub fn outfit_mat(s: &Shape, what: &str) -> Option<String> {
    let Shape::Solid(b) = s else { return None };
    let crate::recipe::Solid::Cloth(c) = b.as_ref() else { return None };
    c.trim.as_ref().filter(|_| c.extra.is_none())?.outfit.iter().find(|o| o.0 == what).map(|o| o.1.clone())
}

/// Whether a garment, or what is beside it, came with that of itself.
pub fn outfit_has(s: &Shape, what: &str) -> bool {
    matches!(s, Shape::Solid(b) if matches!(b.as_ref(), crate::recipe::Solid::Cloth(c) if c.trim.as_ref().is_some_and(|t| t.outfit.iter().any(|o| o.0 == what))))
}

/// A coat with lapels, of which nothing was said of its trim, laced in a metal; whether it is one.
pub fn uniform(s: &mut Shape, metal: &str) -> bool {
    let Shape::Solid(b) = s else { return false };
    let crate::recipe::Solid::Cloth(c) = b.as_mut() else { return false };
    let Some(t) = c.trim.as_mut().filter(|t| t.lapels > 0. && t.outfit.is_empty()) else { return false };
    t.faced = true;
    t.outfit = vec![("facing".into(), format!("*_laced_{metal}")), ("lace".into(), format!("Braid_{metal}")), ("cords".into(), format!("Braid_{metal}"))];
    c.extra.is_none() && c.cord.is_none()
}

/// Whether it is a coat's two epaulettes.
pub fn epaulettes(s: &Shape) -> bool {
    matches!(s, Shape::Solid(b) if matches!(b.as_ref(), crate::recipe::Solid::Cloth(c) if matches!(&c.extra, Some(crate::recipe::Extra::Dress { what, .. }) if what == "epaulettes")))
}

/// What goes on beside a garment as it was asked for, each with the stuff it is of; its buttons among them.
pub fn outfit(s: &Shape) -> Vec<(Shape, String)> {
    use crate::recipe::{Extra, Solid};
    let Shape::Solid(b) = s else { return Vec::new() };
    let Solid::Cloth(c) = b.as_ref() else { return Vec::new() };
    if c.extra.is_some() || c.cord.is_some() { return Vec::new() }
    let Some(t) = &c.trim else { return Vec::new() };
    t.outfit.iter().filter(|o| o.0 != "plain" && (o.0 != "braces" || !matches!(&c.fall.cut, Cut::Wear(w) if w.kind == "trousers"))).map(|(what, mat)| {
        let w = match what.as_str() { "lace" if kind(s).is_some_and(|k| k == "dress") => 0.030, "lace" => 0.009, "baldric" | "plate" => 0.055, "sash" => 0.115, "braces" => 0.034, _ => 0. };
        let extra = if what == "buttons" { Extra::Buttons { n: 8, r: 0.0095 } } else { Extra::Dress { what: what.clone(), w } };
        (Shape::Solid(Box::new(Solid::Cloth(Box::new(Cloth { extra: Some(extra), ..(**c).clone() })))), mat.clone())
    }).collect()
}

/// The same garment with holes for its buttons in the edge across from them.
pub fn holed(s: &mut Shape, of: (u32, f64)) {
    use crate::recipe::Solid;
    let Shape::Solid(b) = s else { return };
    match b.as_mut() {
        Solid::Cloth(c) if c.cord.is_none() && c.extra.is_none() => c.holes = Some(of),
        Solid::Smooth { of: s, .. } | Solid::Fewer { of: s, .. } => holed(s, of),
        _ => {}
    }
}

/// How wide the belt is, when it is one that is worn round a garment's waist.
pub fn belt_of(s: &Shape) -> Option<f64> {
    let Shape::Solid(b) = s else { return None };
    match b.as_ref() {
        crate::recipe::Solid::Cloth(c) => match c.extra { Some(crate::recipe::Extra::Belt { w, .. }) => Some(w), _ => None },
        crate::recipe::Solid::Moved { of, .. } | crate::recipe::Solid::Smooth { of, .. } | crate::recipe::Solid::Fewer { of, .. } => belt_of(of),
        _ => None,
    }
}

/// The same garment, or what is sewn on it, where it lies under what is worn over it.
pub fn laid_under(s: &mut Shape, at: &Arc<Vec<[f32; 3]>>) {
    use crate::recipe::Solid;
    let Shape::Solid(b) = s else { return };
    match b.as_mut() {
        Solid::Cloth(c) => c.under = Some(at.clone()),
        Solid::Smooth { of, .. } | Solid::Fewer { of, .. } => laid_under(of, at),
        _ => {}
    }
}

/// The line it hangs from, when it is a cloth hung on a body, itself and no cord or strap of it.
pub fn hung(s: &Shape) -> Option<&crate::recipe::Hang> {
    let mut s = s;
    while let Shape::Solid(b) = s {
        match b.as_ref() {
            crate::recipe::Solid::Cloth(c) => return match &c.fall.cut { Cut::Hang(h) if c.cord.is_none() && c.extra.is_none() => Some(h.as_ref()), _ => None },
            crate::recipe::Solid::Moved { of, .. } | crate::recipe::Solid::Smooth { of, .. } | crate::recipe::Solid::Fewer { of, .. } => s = of,
            _ => break,
        }
    }
    None
}

/// What kind of garment it is, when it is one.
pub fn kind(s: &Shape) -> Option<String> {
    let mut s = s;
    while let Shape::Solid(b) = s {
        match b.as_ref() {
            crate::recipe::Solid::Cloth(c) => return match &c.fall.cut { Cut::Wear(w) if !w.kind.is_empty() => Some(w.kind.clone()), _ => None },
            crate::recipe::Solid::Moved { of, .. } | crate::recipe::Solid::Smooth { of, .. } | crate::recipe::Solid::Fewer { of, .. } => s = of,
            _ => break,
        }
    }
    None
}

/// Whether it is a sheet of cloth, worn or hung, not a cord along one.
pub fn is_sheet(s: &Shape) -> bool {
    matches!(uv_of(s), crate::recipe::Uv::Kept) && !is_cord(s)
}

/// Whether a shape is cloth that is worn: it moves as the skin under it does.
pub fn worn(s: &Shape) -> bool {
    match s {
        Shape::Solid(s) => match s.as_ref() {
            crate::recipe::Solid::Cloth(c) => matches!(c.fall.cut, Cut::Wear(_) | Cut::Sewn(_)),
            crate::recipe::Solid::Moved { of, .. } | crate::recipe::Solid::Smooth { of, .. } | crate::recipe::Solid::Fewer { of, .. } => worn(of),
            _ => false,
        },
        _ => false,
    }
}

/// Whether it is a garment that hangs from the hips round both legs: a skirt, a dress, a coat.
pub fn hangs(s: &Shape) -> bool {
    use crate::recipe::Solid::{Cloth, Fewer, Moved, Smooth};
    let Shape::Solid(s) = s else { return false };
    match s.as_ref() {
        Cloth(c) => c.cord.is_none() && c.extra.is_none() && matches!(&c.fall.cut, Cut::Wear(w) if w.skirt.is_some() && w.kind != "shawl"),
        Moved { of, .. } | Smooth { of, .. } | Fewer { of, .. } => hangs(of),
        _ => false,
    }
}

// ------------------------------------------------------------------ on disk

/// Every name a line of a cloth has. One that is missing here is written and never read again: the
/// cloth would fall anew in each build.
const LINES: [&str; 13] = ["seam", "hem", "hole", "top", "bottom", "left", "right", "ends", "neck", "waist", "cuff", "front", "band"];

fn write(f: &Fallen) -> Vec<u8> {
    let p = &f.pattern;
    let head = serde_json::json!({"said": f.said, "points": p.at.len(), "tris": p.tris.len(), "closed": p.air.is_some(), "lines": p.lines, "arms": p.arms, "held": p.held, "faces": p.faces, "slack": p.slack, "ride": p.ride.as_ref().map(|r| sew::Ride { on: Vec::new(), ..(**r).clone() })});
    let head = head.to_string();
    let mut o = Vec::with_capacity(head.len() + p.at.len() * 24 + p.tris.len() * 36 + 16);
    o.extend((head.len() as u32).to_le_bytes());
    o.extend(head.as_bytes());
    p.at.iter().flatten().for_each(|x| o.extend(x.to_le_bytes()));
    p.tris.iter().flatten().for_each(|x| o.extend(x.to_le_bytes()));
    p.flat.iter().flatten().flatten().for_each(|x| o.extend((*x as f32).to_le_bytes()));
    p.ride.iter().flat_map(|r| &r.on).for_each(|(k, x)| { o.extend(k.to_le_bytes()); x.iter().for_each(|x| o.extend(x.to_le_bytes())) });
    o
}

fn read(b: &[u8]) -> Option<Fallen> {
    let n = u32::from_le_bytes(b.get(..4)?.try_into().ok()?) as usize;
    let head: serde_json::Value = serde_json::from_slice(b.get(4..4 + n)?).ok()?;
    let (points, tris) = (head["points"].as_u64()? as usize, head["tris"].as_u64()? as usize);
    let rest = b.get(4 + n..)?;
    let ride: Option<sew::Ride> = serde_json::from_value(head["ride"].clone()).ok()?;
    let (rest, on) = rest.split_at_checked(points * 24 + tris * 12 + tris * 24)?;
    if on.len() != if ride.is_some() { points * 12 } else { 0 } {
        return None;
    }
    let ride = ride.map(|r| sew::Ride { on: on.as_chunks::<12>().0.iter().map(|b| { let at = |k: usize| std::array::from_fn(|i| b[k * 4 + i]); (u32::from_le_bytes(at(0)), [f32::from_le_bytes(at(1)), f32::from_le_bytes(at(2))]) }).collect(), ..r });
    if ride.as_ref().is_some_and(|r| r.on.iter().any(|o| o.0 as usize >= r.grids.len()) || r.tris.iter().flatten().chain(&r.held).any(|v| *v as usize >= r.at.len())) {
        return None;
    }
    let at: Vec<f64> = rest[..points * 24].as_chunks::<8>().0.iter().map(|x| f64::from_le_bytes(*x)).collect();
    let v: Vec<u32> = rest[points * 24..points * 24 + tris * 12].as_chunks::<4>().0.iter().map(|x| u32::from_le_bytes(*x)).collect();
    let u: Vec<f64> = rest[points * 24 + tris * 12..].as_chunks::<4>().0.iter().map(|x| f32::from_le_bytes(*x) as f64).collect();
    let lines = head["lines"].as_array()?.iter().map(|l| Some((LINES.iter().find(|k| Some(**k) == l[0].as_str()).copied()?, l[1].as_array()?.iter().filter_map(|x| x.as_u64().map(|x| x as u32)).collect(), l[2].as_bool()?))).collect::<Option<Vec<_>>>()?;
    let pattern = Pattern {
        at: at.as_chunks::<3>().0.to_vec(),
        tris: v.as_chunks::<3>().0.to_vec(),
        flat: u.as_chunks::<6>().0.iter().map(|u| [[u[0], u[1]], [u[2], u[3]], [u[4], u[5]]]).collect(),
        air: head["closed"].as_bool()?.then_some(0.),
        lines,
        slack: slack::Slack::again(&head["slack"]).map(Arc::new),
        arms: head["arms"].as_array()?.iter().filter_map(|x| x.as_u64().map(|x| x as u32)).collect(),
        held: head["held"].as_array()?.iter().filter_map(|x| x.as_u64().map(|x| x as u32)).collect(),
        ride: ride.map(Arc::new),
        faces: serde_json::from_value(head["faces"].clone()).ok()?,
        ..Default::default()
    };
    if pattern.tris.iter().flatten().chain(&pattern.arms).chain(&pattern.held).any(|v| *v as usize >= points) {
        return None;
    }
    Some(Fallen { pattern, said: serde_json::from_value(head["said"].clone()).ok()? })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn asked(expr: &str) -> Cloth {
        let src = format!("body = Figure('SK_B')\nbody.human(tris = 6000)\na = Asset('SM_X')\na.add({expr}, 'Wool')\na.done()\n");
        let r = crate::engine::Engine::default().recipe("t.star", &src).unwrap_or_else(|e| panic!("{e}"));
        let Shape::Solid(s) = &r.assets[0].parts[0].shape else { panic!("no solid") };
        let crate::recipe::Solid::Cloth(c) = s.as_ref() else { panic!("no cloth") };
        c.as_ref().clone()
    }

    #[test]
    fn it_falls_the_same_on_any_number_of_threads_and_from_disk() {
        for expr in ["cloth.rect(.8, .8, fabric = 'wool', rumple = 1, step = .025, pin = [(0, .4)], on = [solid.ball(.25, at = (0, 0, .25))], floor = 0)", "cloth.pillow(.4, .4, step = .03)", "cloth.curtain(.8, .6, .4, step = .03)", "cloth.tabard(.5, on = body, step = .03)", "cloth.scarf(on = body, h = .2, step = .025)"] {
            let c = asked(expr);
            let on = |n: usize| rayon::ThreadPoolBuilder::new().num_threads(n).build().unwrap().install(|| drop(&c.fall, &Files::new())).unwrap();
            let (one, four) = (on(1), on(4));
            assert!(one.pattern.at == four.pattern.at, "{expr}: threads change nothing");
            let kept = write(&one);
            let again = read(&kept).unwrap();
            assert!(again.pattern.at == one.pattern.at && again.pattern.flat == one.pattern.flat && again.pattern.lines == one.pattern.lines && again.pattern.held == one.pattern.held && again.pattern.air.is_some() == one.pattern.air.is_some());
            assert!(read(&kept[..kept.len() - 1]).is_none(), "half a file is none");
        }
    }

    #[test]
    fn a_drape_cut_to_a_neckline_hangs_from_where_it_was_laid() {
        // Laid a fifth narrower than it is cut, held along a V.
        let c = asked("cloth.sheet([(0, 0), (.6, 0), (.6, .8), (.3, .6), (0, .8)], lay = lambda u, v: (u * .8, u * u * .1, v), pin = [(0, .8), (.15, .7), (.3, .6), (.45, .7), (.6, .8)], step = .012)");
        let f = drop(&c.fall, &Files::new()).unwrap();
        let p = &f.pattern;
        assert_eq!(p.held.len(), 5);
        for v in &p.held {
            let (t, k) = p.tris.iter().enumerate().find_map(|(t, c)| c.iter().position(|x| x == v).map(|k| (t, k))).unwrap();
            let [u, w] = p.flat[t][k];
            let q = p.at[*v as usize];
            assert!((q[0] - u * 0.8).abs() < 0.004 && (q[2] - w).abs() < 0.004, "({u}, {w}) is held at {q:?}");
        }
        // What is too wide for where it hangs stands in folds.
        let foot: Vec<f64> = p.at.iter().filter(|q| q[2] < 0.1).map(|q| q[1]).collect();
        let (lo, hi) = foot.iter().fold((f64::MAX, f64::MIN), |(a, b), y| (a.min(*y), b.max(*y)));
        assert!(hi - lo > 0.02, "flat: {lo} to {hi}");
    }

    #[test]
    fn what_comes_apart_says_so() {
        // Held along two sides that are six times as far apart as it is wide.
        let c = asked("cloth.rect(.4, .4, lay = lambda u, v: (u * 6, v, 0), pin = ['left', 'right'], step = .04)");
        let e = drop(&c.fall, &Files::new()).err().expect("it is torn");
        assert!(e.contains("came apart") && e.contains("times its length at"), "{e}");
    }
}
