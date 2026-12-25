//! What becomes of a vehicle that was run into something, burnt and left: sheet pushed in and creased, glass gone but for
//! its shards, tyres flat, doors hanging, planks stove in, sails in rags.

use super::rig::{Rig, M};
use super::shell::*;
use std::collections::HashMap;

fn dice(p: [i64; 3], seed: u64) -> f64 {
    let mut h = seed.wrapping_mul(0x9E37_79B9_7F4A_7C15);
    for (v, k) in p.iter().zip([0x9E37_79B9_7F4A_7C15u64, 0xC2B2_AE3D_27D4_EB4F, 0x1656_67B1_9E37_79F9]) { h = (h ^ (*v as u64).wrapping_mul(k)).rotate_left(27).wrapping_mul(0x9FB2_1C65_1E98_DF25) }
    ((h ^ (h >> 29)) >> 11) as f64 / (1u64 << 53) as f64
}

/// -1 to 1, smooth, one hill about every `size` metres.
fn noise(p: P, size: f64, seed: u64) -> f64 {
    let q = p.map(|x| x / size);
    let i = q.map(f64::floor);
    let f = [0, 1, 2].map(|k| { let t = q[k] - i[k]; t * t * (3. - 2. * t) });
    let mut v = 0.;
    for c in 0..8 {
        let o = [c & 1, c >> 1 & 1, c >> 2 & 1];
        let w: f64 = (0..3).map(|k| if o[k] == 1 { f[k] } else { 1. - f[k] }).product();
        v += w * dice([0, 1, 2].map(|k| i[k] as i64 + o[k] as i64), seed);
    }
    v * 2. - 1.
}

fn rags(p: P, size: f64, seed: u64) -> f64 { noise(p, size, seed) + 0.55 * noise(p, size * 0.43, seed + 1) + 0.30 * noise(p, size * 0.19, seed + 2) }

/// Something that ran into it: where, how wide, which way and how far it pushed.
struct Blow(P, f64, P);

/// A triangle in parts, by what lies on its edges.
fn parted([a, b, c]: [u32; 3], m: [Option<u32>; 3]) -> Vec<[u32; 3]> {
    match m {
        [None, None, None] => vec![[a, b, c]],
        [Some(x), None, None] => vec![[a, x, c], [x, b, c]],
        [None, Some(y), None] => vec![[a, b, y], [a, y, c]],
        [None, None, Some(z)] => vec![[a, b, z], [z, b, c]],
        [Some(x), Some(y), None] => vec![[a, x, c], [x, y, c], [x, b, y]],
        [None, Some(y), Some(z)] => vec![[a, b, y], [a, y, z], [z, y, c]],
        [Some(x), None, Some(z)] => vec![[a, x, z], [x, b, z], [z, b, c]],
        [Some(x), Some(y), Some(z)] => vec![[a, x, z], [x, b, y], [z, y, c], [x, y, z]],
    }
}

/// An edge laid through it wherever `x` is a multiple of a half, so that it can fold there and nowhere else; nothing of it goes.
fn scored(s: &mut Shell, x: &dyn Fn(P) -> f64, there: &dyn Fn(P) -> bool) {
    let v: Vec<f64> = s.p.iter().map(|p| x(*p) * 2.).collect();
    let near: Vec<bool> = s.p.iter().map(|p| there(*p)).collect();
    let mut v = v;
    let mut near = near;
    // Again and again, for a long edge may cross several.
    for _ in 0..6 {
        let mut cut: HashMap<(u32, u32), u32> = HashMap::new();
        let (tris, soft) = (std::mem::take(&mut s.t), std::mem::take(&mut s.soft));
        for (t, soft) in tris.iter().zip(&soft) {
            let mut m = [None; 3];
            if t.iter().any(|k| near[*k as usize]) {
                // One line at a time: the lowest that runs through its inside.
                let w = t.map(|k| v[k as usize]);
                let (lo, hi) = (w[0].min(w[1]).min(w[2]), w[0].max(w[1]).max(w[2]));
                let line = (lo + 0.06).ceil();
                if line < hi - 0.06 && hi - lo < 6. {
                    for k in 0..3 {
                        let (a, b) = (t[k].min(t[(k + 1) % 3]), t[k].max(t[(k + 1) % 3]));
                        let (p, q) = (v[a as usize] - line, v[b as usize] - line);
                        if p * q >= 0. || p.abs() < 0.06 || q.abs() < 0.06 { continue }
                        m[k] = Some(*cut.entry((a, b)).or_insert_with(|| {
                            let u = p / (p - q);
                            let n = add(mul(s.n[a as usize], 1. - u), mul(s.n[b as usize], u));
                            s.p.push(lerp(s.p[a as usize], s.p[b as usize], u));
                            s.n.push(if len(n) > 1e-9 { unit(n) } else { [0.; 3] });
                            v.push(line);
                            near.push(near[a as usize] || near[b as usize]);
                            s.p.len() as u32 - 1
                        }));
                    }
                }
            }
            for t in parted(*t, m) { s.t.push(t); s.soft.push(*soft) }
        }
        if cut.is_empty() { break }
    }
}

/// Edges longer than `most` halved until none is, where `there` says so of a place on the edge.
pub(super) fn finer(s: &mut Shell, most: f64, there: &dyn Fn(P) -> bool) {
    for _ in 0..7 {
        let mut mids: HashMap<(u32, u32), u32> = HashMap::new();
        let (tris, soft) = (std::mem::take(&mut s.t), std::mem::take(&mut s.soft));
        let mut any = false;
        for (t, soft) in tris.iter().zip(&soft) {
            let mut m = [None; 3];
            for k in 0..3 {
                let (a, b) = (t[k], t[(k + 1) % 3]);
                let (p, q) = (s.p[a as usize], s.p[b as usize]);
                // Written so that both sides of an edge come to the same answer.
                let mid = [0, 1, 2].map(|k| (p[k] + q[k]) / 2.);
                let long = len(sub(p, q));
                let (p, q) = if p.partial_cmp(&q) == Some(std::cmp::Ordering::Greater) { (q, p) } else { (p, q) };
                let n = (long / most).ceil().clamp(2., 24.) as usize;
                if long > most && (there(mid) || (1..n).any(|i| there(lerp(p, q, i as f64 / n as f64)))) {
                    let key = (a.min(b), a.max(b));
                    m[k] = Some(*mids.entry(key).or_insert_with(|| { let n = add(s.n[a as usize], s.n[b as usize]); s.p.push(mid); s.n.push(if len(n) > 1e-9 { unit(n) } else { [0.; 3] }); s.p.len() as u32 - 1 }));
                    any = true;
                }
            }
            for t in parted(*t, m) { s.t.push(t); s.soft.push(*soft) }
        }
        if !any { break }
    }
}

fn keep(s: &mut Shell, f: &dyn Fn(P) -> bool) {
    let ok: Vec<bool> = s.t.iter().map(|t| f(mul(add(add(s.p[t[0] as usize], s.p[t[1] as usize]), s.p[t[2] as usize]), 1. / 3.))).collect();
    let mut i = 0;
    s.t.retain(|_| { i += 1; ok[i - 1] });
    let mut i = 0;
    s.soft.retain(|_| { i += 1; ok[i - 1] });
}

/// Cut off where `f` is under nought, straight through triangles that lie on both sides; `thick`: how deep the edge is seen to be.
pub(super) fn clip(s: &mut Shell, thick: f64, f: &dyn Fn(P) -> f64) {
    let v: Vec<f64> = s.p.iter().map(|p| f(*p)).map(|x| if x.abs() < 1e-9 { 1e-9 } else { x }).collect();
    let mut cut: HashMap<(u32, u32), u32> = HashMap::new();
    let (tris, soft) = (std::mem::take(&mut s.t), std::mem::take(&mut s.soft));
    let mut edges = Vec::new();
    for (t, soft) in tris.iter().zip(&soft) {
        let on = t.map(|k| v[k as usize] > 0.);
        let n = on.iter().filter(|x| **x).count();
        if n == 0 { continue }
        if n == 3 { s.t.push(*t); s.soft.push(*soft); continue }
        // Turned so that the odd one of the three comes first.
        let k = (0..3).find(|k| on[*k] == (n == 1)).expect("one is odd");
        let [a, b, c] = [t[k], t[(k + 1) % 3], t[(k + 2) % 3]];
        let mut at = |x: u32, y: u32| *cut.entry((x.min(y), x.max(y))).or_insert_with(|| {
            let (x, y) = (x.min(y) as usize, x.max(y) as usize);
            let q = v[x] / (v[x] - v[y]);
            let m = add(mul(s.n[x], 1. - q), mul(s.n[y], q));
            let p = lerp(s.p[x], s.p[y], q);
            s.p.push(p);
            s.n.push(if len(m) > 1e-9 { unit(m) } else { [0.; 3] });
            s.p.len() as u32 - 1
        });
        let (x, y) = (at(a, b), at(a, c));
        let out = unit(cross(sub(s.p[b as usize], s.p[a as usize]), sub(s.p[c as usize], s.p[a as usize])));
        if n == 1 { s.t.push([a, x, y]); s.soft.push(*soft); edges.push((x, y, out)) } else { s.t.push([x, b, c]); s.t.push([x, c, y]); s.soft.extend([*soft; 2]); edges.push((y, x, out)) }
    }
    if thick <= 0. { return }
    for (x, y, out) in edges {
        let (p, q) = (s.p[x as usize], s.p[y as usize]);
        if len(sub(p, q)) < 1e-6 { continue }
        let k = s.p.len() as u32;
        for a in [q, p, mad(p, out, -thick), mad(q, out, -thick)] { s.pt(a); }
        s.t.extend([[k, k + 1, k + 2], [k, k + 2, k + 3]]);
        s.soft.extend([false; 2]);
    }
}

/// Up and down in straight lines between -1 and 1, once every 1.
fn fold(x: f64) -> f64 { (x - x.floor() - 0.5).abs() * 4. - 1. }

/// The separate sheets it is made of.
fn pieces(s: &Shell) -> Vec<Shell> {
    let mut r: Vec<u32> = (0..s.p.len() as u32).collect();
    fn root(r: &mut [u32], mut a: u32) -> u32 { while r[a as usize] != a { r[a as usize] = r[r[a as usize] as usize]; a = r[a as usize] } a }
    for t in &s.t { let a = root(&mut r, t[0]); for v in &t[1..] { let b = root(&mut r, *v); r[b as usize] = a } }
    let mut at: HashMap<u32, usize> = HashMap::new();
    let mut out: Vec<Shell> = Vec::new();
    let mut new = vec![u32::MAX; s.p.len()];
    for (t, soft) in s.t.iter().zip(&s.soft) {
        let k = root(&mut r, t[0]);
        let i = *at.entry(k).or_insert_with(|| { out.push(Shell::default()); out.len() - 1 });
        let o = &mut out[i];
        let q = t.map(|v| { let v = v as usize; if new[v] == u32::MAX { new[v] = o.p.len() as u32; o.p.push(s.p[v]); o.n.push(s.n[v]) } new[v] });
        o.t.push(q);
        o.soft.push(*soft);
    }
    out
}

fn bounds(s: &Shell) -> (P, P) { s.p.iter().fold(([f64::MAX; 3], [f64::MIN; 3]), |(a, z), p| ([0, 1, 2].map(|k| a[k].min(p[k])), [0, 1, 2].map(|k| z[k].max(p[k])))) }

struct Wreck<'a> { b: &'a mut Rig, seed: u64 }

/// How many creases run out from a blow, how many lie round it, how broad the folds across it are, by its reach.
const RAYS: f64 = 7.;
const RINGS: f64 = 1.9;
const WIDE: f64 = 0.44;

impl Wreck<'_> {
    /// All of it moved by one rule: sheets, bones and points alike.
    fn moved(&mut self, only: &dyn Fn(&str, M) -> bool, f: &dyn Fn(P) -> P) {
        for (n, m, s) in &mut self.b.parts { if only(n, *m) { s.bent(f) } }
        for k in &mut self.b.bones { if only(&k.name, M::Paint) { k.at = f(k.at) } }
        for k in &mut self.b.points { if only(&k.bone, M::Paint) { k.at = f(k.at) } }
    }
    fn hit(&mut self, blows: &[Blow]) {
        let step = self.b.coarse;
        let round = |n: &str| n.starts_with("wheel_") || n.starts_with("propeller_");
        for (n, m, s) in &mut self.b.parts {
            if matches!(m, M::Rubber | M::Rope | M::Sail | M::Glow) || round(n) { continue }
            // What is seen gets its creases, what is behind it only goes along.
            let skin = matches!(m, M::Paint | M::Second | M::Metal | M::Trim);
            for b in blows { finer(s, if skin { (b.1 * 0.078).clamp(0.040, 0.105) } else { (b.1 * 0.13).clamp(0.05, 0.17) } * step, &|p| len(sub(p, b.0)) < b.1 * 1.05) }
        }
        let seed = self.seed;
        // Sheet folds, it does not flow: creases run out from where it was struck, others lie across them, and all are straight.
        let kinks: Vec<(P, P, f64, f64)> = blows.iter().enumerate().map(|(i, b)| {
            let f = Frame::along(b.0, b.2, [0.13, 0.27, 0.95]);
            let d = |k: i64| dice([i as i64, k, 7], seed);
            (f.x, f.y, d(1), d(2))
        }).collect();
        // The sheet is scored along every crease first: between two of them it stays as flat as it was.
        for (n, m, s) in &mut self.b.parts {
            if !matches!(m, M::Paint | M::Second | M::Metal | M::Trim) || round(n) { continue }
            for (Blow(at, r, _), (x, y, d1, d2)) in blows.iter().zip(&kinks) {
                let there = |p: P| len(sub(p, *at)) < *r;
                if !s.p.iter().any(|p| there(*p)) { continue }
                let uv = |p: P| { let o = sub(p, *at); (dot(o, *x), dot(o, *y)) };
                scored(s, &|p| { let (u, v) = uv(p); (u * (d1 * 6.).cos() + v * (d1 * 6.).sin()) / (r * WIDE) + d2 }, &there);
                scored(s, &|p| len(sub(p, *at)) / r * RINGS + d1, &there);
                // Where it goes round from one end of the count to the other no line is drawn.
                scored(s, &|p| { let (u, v) = uv(p); (v.atan2(u) / std::f64::consts::TAU + 0.5) * RAYS + d1 }, &there);
            }
        }
        let f = |p: P| blows.iter().zip(&kinks).fold(p, |q, (Blow(at, r, push), (x, y, d1, d2))| {
            let o = sub(p, *at);
            let d = len(o) / r;
            if d >= 1. { return q }
            let (u, v) = (dot(o, *x), dot(o, *y));
            let a = v.atan2(u) / std::f64::consts::TAU;
            let far = len(*push);
            let w = 0.55 * (1. - d) + 0.45 * (1. - d * d).powi(2);
            // Each crease its own height, the same from its root to its end.
            let n = RAYS;
            let k = ((a + 0.5) * n + d1).floor() as i64;
            let rays = fold((a + 0.5) * n + d1) * (0.55 + 0.9 * dice([k, 3, 1], seed));
            let rings = fold(d * RINGS + d1);
            let slant = fold((u * (d1 * 6.).cos() + v * (d1 * 6.).sin()) / (r * WIDE) + d2);
            let e = w.sqrt() * (0.25 + d).min(0.8) * (1. - d).min(0.35) / 0.35;
            let out = unit(*push);
            let side = mul(add(mul(*x, slant), mul(*y, rays)), 0.13 * far * e);
            add(add(mad(q, *push, w), mul(out, far * e * (0.40 * rays + 0.26 * rings + 0.26 * slant))), side)
        });
        // Wheels are too stiff for that: each goes back whole, knocked askew by as much.
        self.moved(&|n, _| !round(n), &f);
        for k in self.b.bones.iter().filter(|k| round(&k.name)).cloned().collect::<Vec<_>>() {
            let by = sub(f(k.at), k.at);
            if len(by) < 1e-6 { continue }
            let skew = Frame::at(add(k.at, by)).turn(2, -k.at[0].signum() * (len(by) * 95.).min(16.)).turn(1, k.at[0].signum() * (len(by) * 60.).min(9.));
            self.moved(&|n, _| n == k.name, &|p| skew.of(sub(p, k.at)));
        }
        // What was round and smooth there is so no more.
        for (n, m, s) in &mut self.b.parts {
            if matches!(m, M::Rubber | M::Rope | M::Sail | M::Seat) || round(n) { continue }
            let near: Vec<bool> = s.p.iter().map(|p| blows.iter().any(|b| len(sub(*p, add(b.0, b.2))) < b.1 * 0.93)).collect();
            for (n, k) in s.n.iter_mut().zip(near) { if k { *n = [0.; 3] } }
        }
    }
    /// A crack through some stuffs from a place to a place, open by `wide` in its middle, seen along `look`.
    fn crack(&mut self, of: &[M], a: P, z: P, wide: f64, look: P) {
        let seed = self.seed;
        let (l, dir) = (len(sub(z, a)), unit(sub(z, a)));
        let look = unit(look);
        let side = unit(cross(dir, look));
        for (_, m, s) in &mut self.b.parts { if of.contains(m) {
            let near = |p: P| { let o = sub(p, a); let t = dot(o, dir) / l; t > -0.05 && t < 1.05 && dot(o, side).abs() < wide * 2. + 0.05 && dot(o, look).abs() < 0.35 };
            finer(s, 0.030, &near);
            clip(s, 0.004, &|p| {
                let o = sub(p, a);
                let t = dot(o, dir) / l;
                if !near(p) || !(0. ..=1.).contains(&t) { return 0.1 }
                let jag = wide * 0.9 * fold(t * l * 4.1 + dice([1, 2, 3], seed)) + wide * 0.4 * fold(t * l * 11.3);
                (dot(o, side) - jag).abs() - wide * (4. * t * (1. - t)).sqrt()
            });
        } }
    }
    /// What hangs on a bone turned about its hinge, with all that hangs on that.
    fn swing(&mut self, bone: &str, deg: f64) {
        let Some(k) = self.b.bones.iter().find(|k| k.name == bone).cloned() else { return };
        // A ram that no longer holds it is not there.
        for r in ["ram", "rod"] { let n = format!("{r}_{bone}_"); for (b, _, s) in &mut self.b.parts { if b.starts_with(&n) { *s = Shell::default() } } }
        self.turn(bone, k.about, deg);
    }
    fn turn(&mut self, bone: &str, about: P, deg: f64) {
        let Some(k) = self.b.bones.iter().find(|k| k.name == bone).cloned() else { return };
        let mut all = vec![bone.to_string()];
        let mut i = 0;
        while i < all.len() { let n = all[i].clone(); all.extend(self.b.bones.iter().filter(|b| b.parent == n).map(|b| b.name.clone())); i += 1 }
        let f = Frame::along(k.at, about, [0.31, 0.92, 0.23]);
        let g = f.turn(2, deg);
        let to = |p: P| { let d = sub(p, f.o); g.of([dot(d, f.x), dot(d, f.y), dot(d, f.z)]) };
        self.moved(&|n, _| all.iter().any(|a| a == n), &to);
    }
    fn gone(&mut self, bone: &str, of: Option<M>) { for (n, m, s) in &mut self.b.parts { if n == bone && of.is_none_or(|o| o == *m) { *s = Shell::default() } } }
    /// Broken through: nothing of those stuffs left within about `r` of a place, its lips bent the way it was struck.
    fn hole(&mut self, of: &[M], at: P, r: f64) { self.pierced(of, at, r, [0.; 3], 0.004) }
    fn pierced(&mut self, of: &[M], at: P, r: f64, way: P, thick: f64) {
        let seed = self.seed;
        let f = Frame::along(at, if len(way) > 0. { way } else { [at[0], 0., 0.01] }, [0.1, 0.9, 0.3]);
        // As far as it reaches that way: straight from one point of a star to the next.
        // No two points of it alike: it is longer one way, some lips are wide, some hang on by a corner.
        let n = 15usize;
        let star: Vec<f64> = (0..n as i64).map(|i| if i % 2 == 0 { 0.84 + 0.72 * dice([i, 5, 5], seed).powi(2) } else { 0.55 + 0.34 * dice([i, 6, 5], seed) }).collect();
        let (lean, late) = (std::f64::consts::PI * dice([(at[1] * 100.) as i64, 7, 5], seed), 6.3 * dice([(at[2] * 100.) as i64, 8, 5], seed));
        let reach = |p: P| {
            let o = sub(p, at);
            let turn = dot(o, f.y).atan2(dot(o, f.x));
            let a = turn + 0.22 * (2. * turn + late).sin() + 0.13 * (3. * turn - late).sin();
            let a = (a / std::f64::consts::TAU + 0.5).rem_euclid(1.) * n as f64;
            let i = a.floor();
            let t = a - i;
            let t = if i as i64 % 2 == 0 { t.powf(0.6) } else { t.powf(1.6) };
            let (s, c) = (turn - lean).sin_cos();
            r * (mix(star[i as usize % n], star[(i as usize + 1) % n], t) / ((c / 1.28).powi(2) + (s / 0.86).powi(2)).sqrt() + 0.035 * fold(a * 2.7))
        };
        for (_, m, s) in &mut self.b.parts { if of.contains(m) {
            finer(s, (r * 0.16).max(0.02), &|p| len(sub(p, at)) < r * 1.9);
            clip(s, thick, &|p| len(sub(p, at)) - reach(p));
            if len(way) > 0. {
                s.bent(&|p| { let k = reach(p); let d = len(sub(p, at)); let t = ((d - k) / (r * 0.55)).clamp(0., 1.); mad(p, way, (1. - t).powi(2) * k / r) });
                for (p, n) in s.p.iter().zip(s.n.iter_mut()) { if len(sub(*p, at)) < r * 1.8 { *n = [0.; 3] } }
            }
        } }
    }
    /// What is seen behind a hole: ribs across it, a stringer, cables that hang, and dark behind.
    fn ribs(&mut self, at: P, inn: P, along: P, r: f64) {
        let f = Frame::along(at, inn, along);
        let h = r * 2.1;
        for i in -1..=1 { let g = f.move_([i as f64 * r * 0.85, 0., 0.05]); self.b.on("hull", M::Steel).block(&g, [-0.012, -h, 0.], [0.012, h, 0.07], 0.003); self.b.on("hull", M::Steel).block(&g, [-0.035, -h, 0.], [0.035, h, 0.006], 0.002) }
        self.b.on("hull", M::Metal).tube(&[f.of([-h, r * 0.35, 0.08]), f.of([h, r * 0.35, 0.08])], &|_| 0.018, 8);
        for (y, z, d) in [(-0.2, 0.14, 0.30), (0.05, 0.16, 0.45)] { let l: Vec<P> = (0..=8).map(|i| { let t = i as f64 / 8. * 2. - 1.; f.of([t * h, y * r - d * r * (1. - t * t), z]) }).collect(); self.b.on("hull", M::Rubber).tube(&l, &|_| 0.011, 6) }
        self.b.on("hull", M::Cabin).block(&f.move_([0., 0., 0.26]), [-h, -h, 0.], [h, h, 0.01], 0.);
    }
    /// One bone's things of one stuff, or of all, bent by a rule.
    fn shaped(&mut self, bone: &str, of: Option<M>, f: &dyn Fn(P) -> P) {
        for (n, m, s) in &mut self.b.parts { if n == bone && of.is_none_or(|o| o == *m) { s.bent(f); s.n.fill([0.; 3]); } }
    }
    /// Planks stove in along the grain: each ends where it broke, `many` strakes up and down from a place, sprung along `way`;
    /// nails go with their plank, a rib here and there is snapped, the rest stand across the hole.
    fn stove(&mut self, of: &[M], at: P, r: f64, many: i64, row: &dyn Fn(P) -> i64, way: P) {
        let seed = self.seed;
        let k0 = row(at);
        let rib = r * 0.5;
        for (n, m, s) in &mut self.b.parts { if n == "hull" && of.contains(m) {
            let mut out = Shell::default();
            for mut one in pieces(s) {
                let (lo, hi) = bounds(&one);
                let near = |p: P| p[0] * at[0] > 0. && len(sub(p, at)) < r * 1.7;
                let far = [0, 1, 2].iter().any(|k| lo[*k] > at[*k] + r * 1.7 || hi[*k] < at[*k] - r * 1.7);
                if far { out.add(&one); continue }
                let mut mine: Vec<P> = one.p.iter().copied().filter(|p| near(*p)).collect();
                let mid = mul(add(lo, hi), 0.5);
                if mine.is_empty() { if near(mid) || (lo[1] < at[1] && hi[1] > at[1] && mid[0] * at[0] > 0.) { mine.push([mid[0], at[1], mid[2]]) } else { out.add(&one); continue } }
                let c = mul(mine.iter().fold([0.; 3], |a, p| add(a, *p)), 1. / mine.len() as f64);
                let long = hi[1] - lo[1];
                let upright = long < rib && hi[2] - lo[2] > r * 0.6;
                let small = len(sub(hi, lo)) < rib;
                let k = row(c);
                let d = |j: i64| dice([k, j, (at[1] * 100.) as i64], seed);
                if upright {
                    // A timber: snapped short, or whole.
                    let e = dice([(mid[1] * 50.) as i64, 3, 9], seed);
                    if e < 0.42 { let z0 = at[2] + (e - 0.2) * r; finer(&mut one, r * 0.12, &near); clip(&mut one, 0.02, &|p| if near(p) { (p[2] - z0).abs() - r * (0.28 + 0.10 * fold(p[1] / (r * 0.05) + e * 9.)) } else { 1. }) }
                    out.add(&one);
                    continue;
                }
                let off = (k - k0) as f64 / (many as f64 + 1.);
                if off.abs() >= 1. { out.add(&one); continue }
                let half = r * (1. - off * off).sqrt() * (0.62 + 0.62 * d(1));
                let y = at[1] + (d(2) - 0.5) * 0.45 * r;
                if small { if (mid[1] - y).abs() > half { out.add(&one) } continue }
                let f = |p: P| if p[0] * at[0] <= 0. { 1. } else { (p[1] - y).abs() - half - r * (0.11 * fold(p[2] / (r * 0.13) + d(3) * 7.) + 0.05 * fold(p[2] / (r * 0.041) + d(4) * 5.)) };
                finer(&mut one, r * 0.07, &|p| near(p) && f(p) < r * 0.35);
                clip(&mut one, 0.006, &f);
                let spring = 0.4 + 0.9 * d(5);
                one.bent(&|p| { let t = ((p[1] - y).abs() - half).max(0.) / (r * 0.8); if t < 1. && p[0] * at[0] > 0. { mad(p, way, spring * (1. - t).powi(2)) } else { p } });
                out.add(&one);
            }
            *s = out;
        } }
    }
    /// Where timber broke across: splinters of all lengths that stand up from its end.
    fn splinters(&mut self, bone: &str, at: P, up: P, r: f64, long: f64) {
        let seed = self.seed;
        let f = Frame::along(at, up, [1., 0., 0.]);
        for i in 0..17i64 {
            let d = |j: i64| dice([i, j, (at[1] * 10.) as i64], seed);
            let a = i as f64 * 2.4;
            let q = r * (0.12 + 0.76 * ((i as f64 + 0.5) / 17.).sqrt());
            let w = r * (0.20 + 0.16 * d(1));
            let tall = long * (0.25 + 0.95 * d(2) * d(3));
            let ring = |k: f64, z: f64, lean: f64| -> Vec<P> { (0..4).map(|j| { let b = a + 0.8 + std::f64::consts::FRAC_PI_2 * j as f64; let t = if j % 2 == 0 { 1. } else { 0.55 }; f.of([q * (1. + lean) * a.cos() + w * k * t * b.cos(), q * (1. + lean) * a.sin() + w * k * t * b.sin(), z]) }).collect() };
            self.b.on(bone, M::Deck).loft(&[ring(1., -0.25 * long, 0.), ring(1., tall * 0.35, 0.02), ring(0.62, tall * 0.75, 0.05 + 0.1 * d(4)), ring(0.06, tall, 0.10 + 0.2 * d(4))], true, [true; 2]);
        }
    }
    /// Glass broken from one place in each pane: cracks run from there to the frame, and what still sits in the frame are points between them.
    fn glass(&mut self) {
        let seed = self.seed;
        for (i, (_, m, s)) in self.b.parts.iter_mut().enumerate() { if *m == M::Glass {
            let mut r: Vec<u32> = (0..s.p.len() as u32).collect();
            fn root(r: &mut [u32], mut a: u32) -> u32 { while r[a as usize] != a { r[a as usize] = r[r[a as usize] as usize]; a = r[a as usize] } a }
            for t in &s.t { let a = root(&mut r, t[0]); for v in &t[1..] { let b = root(&mut r, *v); r[b as usize] = a } }
            let of: Vec<u32> = (0..s.p.len() as u32).map(|v| root(&mut r, v)).collect();
            let mut panes: Vec<u32> = s.t.iter().map(|t| of[t[0] as usize]).collect();
            panes.sort_unstable();
            panes.dedup();
            let mut out = Shell::default();
            for (j, pane) in panes.iter().enumerate() {
                let mut one = s.clone();
                let mine: Vec<bool> = one.t.iter().map(|t| of[t[0] as usize] == *pane).collect();
                let mut k = 0;
                one.t.retain(|_| { k += 1; mine[k - 1] });
                let mut k = 0;
                one.soft.retain(|_| { k += 1; mine[k - 1] });
                let ps: Vec<P> = one.t.iter().flatten().map(|v| one.p[*v as usize]).collect();
                let mid = mul(ps.iter().fold([0.; 3], |a, p| add(a, *p)), 1. / ps.len() as f64);
                let first = { let [a, b, c] = one.t[0].map(|v| one.p[v as usize]); cross(sub(b, a), sub(c, a)) };
                let n = one.t.iter().fold([0.; 3], |s, t| { let [a, b, c] = t.map(|v| one.p[v as usize]); let k = cross(sub(b, a), sub(c, a)); if dot(k, first) > 0. { add(s, k) } else { sub(s, k) } });
                let f = Frame::along(mid, n, [1., 0.1, 0.]);
                let d = |k: i64| dice([i as i64 * 31 + j as i64, k, 17], seed);
                let flat = |p: P| { let o = sub(p, mid); [dot(o, f.x), dot(o, f.y)] };
                let wide = ps.iter().map(|p| { let q = flat(*p); q[0].hypot(q[1]) }).fold(0., f64::max);
                let from = [(d(1) - 0.5) * wide * 0.5, (d(2) - 0.5) * wide * 0.35];
                let polar = |p: P| { let q = flat(p); let (x, y) = (q[0] - from[0], q[1] - from[1]); ((y.atan2(x) / std::f64::consts::TAU + 0.5).min(0.999_999), x.hypot(y)) };
                finer(&mut one, 0.05, &|_| true);
                const FINE: usize = 72;
                let mut edge = [0f64; FINE];
                for t in &one.t { for v in t { let (a, q) = polar(one.p[*v as usize]); let k = (a * FINE as f64) as usize; edge[k] = edge[k].max(q) } }
                for k in 0..FINE { if edge[k] == 0. { edge[k] = edge[(k + FINE - 1) % FINE].max(edge[(k + 1) % FINE]) } }
                let rim = |a: f64| { let x = a * FINE as f64 - 0.5; let i = x.floor(); let g = |k: f64| edge[k.rem_euclid(FINE as f64) as usize % FINE]; mix(g(i), g(i + 1.), x - i) };
                // Cracks at uneven angles; between two of them a point that reaches in, or nothing.
                let mut cracks: Vec<f64> = (0..11).map(|k| (k as f64 + 0.75 * d(20 + k)) / 11.).collect();
                cracks.sort_by(f64::total_cmp);
                clip(&mut one, 0.003, &|p| {
                    let (a, q) = polar(p);
                    let k = cracks.iter().rposition(|c| *c <= a).unwrap_or(cracks.len() - 1);
                    let (lo, hi) = (cracks[k], if k + 1 < cracks.len() { cracks[k + 1] } else { cracks[0] + 1. });
                    let a = if a < lo { a + 1. } else { a };
                    let t = (a - lo) / (hi - lo);
                    let tip = 0.25 + 0.5 * d(60 + k as i64);
                    let up = if t < tip { t / tip } else { (1. - t) / (1. - tip) };
                    let long = if d(40 + k as i64) < 0.34 { 0.03 } else { 0.12 + 0.62 * d(80 + k as i64) };
                    let r = rim(a.rem_euclid(1.));
                    q - r * (1.005 - long * up)
                });
                out.add(&one);
            }
            *s = out;
        } }
    }
    /// It leans until what is left where a wheel was rests on the floor: down by `d` there, by `near` at the wheels beside it.
    fn lean(at: [f64; 2], d: f64, near: f64) -> impl Fn(f64, f64) -> f64 {
        let (c, x, y) = (near, (d - near) / 2. / at[0], (d - near) / 2. / at[1]);
        move |a, b| c + x * a + y * b
    }
    /// It stands lower by `f(x, y)`; tyres are pressed flat on the floor and bulge there.
    fn sink(&mut self, wheels: &str, f: &dyn Fn(f64, f64) -> f64) {
        let at: Vec<(String, P)> = self.b.bones.iter().filter(|k| k.name.starts_with(wheels)).map(|k| (k.name.clone(), k.at)).collect();
        for (n, m, s) in &mut self.b.parts {
            let w = at.iter().find(|a| a.0 == *n).map(|a| a.1);
            let drop = |p: P| match w { Some(w) => f(w[0], w[1]), None => f(p[0], p[1]) };
            if let (Some(w), M::Rubber) = (w, *m) {
                // The rim comes down until little is left under it; what was round there is squeezed: the tread flat on the
                // floor, each wall folded out over it in one roll with a crease under the rim's edge.
                let d = drop(w);
                let r = |p: P| (p[1] - w[1]).hypot(p[2] - w[2]);
                let (most, least) = s.t.iter().flatten().map(|k| r(s.p[*k as usize])).fold((0f64, f64::MAX), |a, r| (a.0.max(r), a.1.min(r)));
                let half = s.t.iter().flatten().map(|k| (s.p[*k as usize][0] - w[0]).abs()).fold(0f64, f64::max).max(1e-3);
                let tall = most - least;
                let foot = |y: f64| w[2] - (most * most - (y - w[1]).powi(2)).max(0.).sqrt() - d;
                finer(s, 0.030, &|p| p[2] - d < tall * 1.1 && foot(p[1]) < 0.01);
                s.bent(&|p| {
                    let z = p[2] - d;
                    let low = foot(p[1]);
                    if low >= 0. || z > low + tall { return [p[0], p[1], z.max(0.003)] }
                    let v = ((z - low) / tall).clamp(0., 1.);
                    let side = (p[0] - w[0]) / half;
                    let roll = (std::f64::consts::PI * v.powf(0.75)).sin().max(0.);
                    // Creased where it folds, a little slack along it.
                    let slack = 1. + 0.09 * ((p[1] - w[1]) * 34. + w[1]).sin() * roll;
                    let out = side.signum() * ease(0.35, 0.95, side.abs()) * (-low) * (0.50 * roll + 0.12 * (1. - v)) * slack;
                    [p[0] + out, p[1] + (p[1] - w[1]) * 0.05 * (1. - v), 0.003 + v.powf(1.25) * (low + tall - 0.003)]
                });
                continue
            }
            s.bent(&|p| { let z = p[2] - drop(p); [p[0], p[1], if z < 0.004 && p[2] > -0.001 { 0.004 } else { z }] });
        }
        for k in &mut self.b.bones { k.at[2] -= f(k.at[0], k.at[1]) }
        for k in &mut self.b.points { k.at[2] -= f(k.at[0], k.at[1]) }
    }
    /// What hangs on a bone comes down about a line until it touches the floor.
    fn fall(&mut self, bone: &str, about: P) {
        let low = |w: &Self| w.b.parts.iter().filter(|p| p.0 == bone).flat_map(|p| p.2.p.iter().map(|v| v[2])).fold(f64::MAX, f64::min);
        let (mut step, mut last) = (8., low(self));
        for _ in 0..60 {
            if last.abs() < 0.004 { break }
            self.turn(bone, about, step);
            let now = low(self);
            if now.abs() > last.abs() { self.turn(bone, about, -step); step *= -0.5 } else { last = now }
        }
    }
    /// Laid down on its left where it would stay, on its wheels, the end of its bar and what sticks out between them.
    /// What is `loose` holds nothing up.
    fn rest(&mut self, loose: &dyn Fn(&str, M) -> bool) {
        let set = |a: [f64; 2]| Frame::HERE.turn(1, a[0]).turn(0, a[1]);
        let down = |a: [f64; 2]| { let f = set(a); [f.x[2], f.y[2], f.z[2]] };
        // Of each group only what lies lowest in some pose.
        let kinds = |n: &str| match n { "wheel_rear" => 0, "fork" => 1, "wheel_front" => 3, _ => 2 };
        let mut low: [Vec<P>; 4] = Default::default();
        for (g, l) in low.iter_mut().enumerate() {
            let v: Vec<P> = self.b.parts.iter().filter(|p| kinds(&p.0) == g && !loose(&p.0, p.1)).flat_map(|p| p.2.t.iter().flatten().map(|v| p.2.p[*v as usize])).collect();
            for i in 0..=8 { for k in -4..=4 {
                let d = down([48. + 5. * i as f64, 5. * k as f64]);
                if let Some(p) = v.iter().min_by(|a, b| dot(**a, d).total_cmp(&dot(**b, d))) { l.push(*p) }
            } }
        }
        // It lies where both its wheels, its bar and something of its middle touch the floor at once.
        let foot = |a: [f64; 2]| { let d = down(a); low.each_ref().map(|l| l.iter().map(|p| dot(*p, d)).fold(f64::MAX, f64::min)) };
        let gap = |a: [f64; 2]| { let f = foot(a); let d = f.iter().fold(f64::MAX, |a, x| a.min(*x)); f.iter().map(|x| x - d).sum::<f64>() + 0.0002 * a[1].abs() };
        let mut at = [66., 0.];
        let mut best = gap(at);
        for (r, step) in [(24i32, 1.), (8, 0.15), (8, 0.025)] {
            let c = at;
            for i in -r..=r { for k in -r..=r { let a = [c[0] + step * i as f64, c[1] + step * k as f64]; let g = gap(a); if g < best { (best, at) = (g, a) } } }
        }
        let f = set(at);
        let d = foot(at).into_iter().fold(f64::MAX, f64::min);
        // However it rolled, it still looks the way it did.
        let g = Frame::HERE.turn(2, f.y[0].atan2(f.y[1]).to_degrees());
        self.moved(&|_, _| true, &|p| { let q = f.of(p); g.of([q[0], q[1], q[2] - d]) });
    }
    /// Laid over by degrees about y and x, and down on the floor again.
    fn lay(&mut self, over: f64, fore: f64) {
        let f = Frame::HERE.turn(1, over).turn(0, fore);
        let to = |p: P| f.of(p);
        self.moved(&|_, _| true, &to);
        let low = self.b.parts.iter().filter(|p| !p.0.starts_with("oar")).flat_map(|p| p.2.t.iter().flatten().map(|v| p.2.p[*v as usize][2])).fold(f64::MAX, f64::min);
        self.moved(&|_, _| true, &|p| [p[0], p[1], p[2] - low]);
    }
}

/// Where fire was, for the paint: (a place, how far it reached).
pub fn burnt(kind: &str) -> &'static [(P, f64)] {
    match kind {
        "car" => &[([0.2, -1.7, 0.8], 1.25)],
        "pickup" => &[([0.1, -2.0, 1.0], 1.35), ([0., 1.9, 0.8], 0.9)],
        "truck" => &[([0.6, -3.4, 1.5], 1.7), ([0.2, 3.0, 2.0], 1.3)],
        "armoured" => &[([0., -0.2, 2.2], 1.6), ([0.9, 2.4, 1.6], 1.3)],
        "motorbike" => &[([0., 0.0, 0.55], 0.55)],
        "ship" => &[([-3.0, -5.0, 6.8], 3.6), ([2.0, 8.0, 7.5], 3.0)],
        "hovercraft" => &[([-0.5, 1.9, 1.3], 1.7), ([0.9, 3.0, 1.9], 0.9)],
        "spaceship" => &[([1.6, 2.6, 1.4], 1.9), ([-0.6, -3.8, 1.7], 1.0)],
        _ => &[],
    }
}

/// What its wipers went over is cut out of its dusty glass as glass that is clear.
pub fn wiped(b: &mut Rig) {
    for (bone, f, r0, r1, deg) in b.wipes.clone() {
        let reach = |p: P| { let o = sub(p, f.o); let (x, y, z) = (dot(o, f.x), dot(o, f.y), dot(o, f.z)); (x.hypot(y), y.atan2(x).to_degrees().abs(), z.abs()) };
        // Inside its sweep: more than nought; the arc is rough where the rubber juddered.
        let on = |p: P| { let (r, a, z) = reach(p); if z > 0.35 { return -1. } let e = 0.004 * (r * 41.).sin(); (r - r0 + e).min(r1 - r + 0.006 * (a * 0.7).sin()).min((deg - a).to_radians() * r) };
        let mut clear = Shell::default();
        for (n, m, s) in &mut b.parts {
            if *n != bone || *m != M::Glass { continue }
            finer(s, 0.05, &|p| { let (r, a, z) = reach(p); z < 0.35 && r < r1 + 0.05 && r > r0 - 0.05 && a < deg + 8. });
            let mut one = s.clone();
            clip(&mut one, 0., &on);
            clear.add(&one);
            clip(s, 0., &|p| -on(p));
        }
        b.on(&bone, M::Clear).add(&clear);
    }
}

pub fn wreck(b: &mut Rig, kind: &str, seed: u64) {
    let mut w = Wreck { b, seed };
    match kind {
        "car" => {
            w.hit(&[Blow([0.62, -2.05, 0.62], 1.25, [-0.16, 0.40, 0.02]), Blow([-0.98, 0.35, 0.62], 0.62, [0.17, 0.03, 0.]), Blow([0.25, 0.25, 1.45], 0.75, [0., 0., -0.13]), Blow([-0.55, 2.0, 0.70], 0.55, [0.05, -0.14, 0.])]);
            w.swing("bonnet", -13.);
            w.swing("door_front_l", -47.);
            w.swing("tailgate", 9.);
            for m in [M::Rubber, M::Metal, M::Trim] { w.gone("wheel_rear_l", Some(m)) }
            // The bumper is torn from its corner, the wing behind it split.
            let skin = [M::Paint, M::Trim];
            w.crack(&skin, [0.18, -2.0, 0.74], [0.26, -1.9, 0.14], 0.016, [0., 1., 0.]);
            w.crack(&skin, [0.84, -1.55, 0.86], [0.88, -1.62, 0.52], 0.012, [1., 0.2, 0.]);
            w.glass();
            w.sink("wheel", &Wreck::lean([0.75, 1.31], 0.166, 0.085));
        }
        "pickup" => {
            w.hit(&[Blow([-0.5, -2.55, 0.85], 1.3, [0.12, 0.42, -0.03]), Blow([0.95, 1.6, 0.85], 0.70, [-0.17, 0., 0.03]), Blow([-0.2, 0.1, 1.78], 0.8, [0., 0., -0.14]), Blow([-0.95, -0.4, 0.8], 0.6, [0.13, 0., 0.])]);
            w.swing("bonnet", -20.);
            w.swing("door_rear_l", -55.);
            w.swing("tailgate", -96.);
            for m in [M::Rubber, M::Metal, M::Trim] { w.gone("wheel_front_r", Some(m)) }
            w.crack(&[M::Paint, M::Trim, M::Metal], [-0.42, -2.1, 1.05], [-0.30, -2.2, 0.42], 0.018, [0., 1., 0.]);
            w.crack(&[M::Metal, M::Paint], [0.35, -2.4, 0.78], [0.42, -2.4, 0.52], 0.014, [0., 1., 0.]);
            w.glass();
            w.sink("wheel", &Wreck::lean([-0.80, -1.60], 0.225, 0.095));
        }
        "truck" => {
            // Of the row of small lights under each lamp one or two still hang there.
            for (n, m, s) in &mut w.b.parts { if n == "chassis" && *m == M::Lamp { clip(s, 0.003, &|p| {
                if (p[2] - 0.558).abs() > 0.016 || p[1] > -3.2 { return 1. }
                [(0.845, 0.036), (-0.735, 0.060)].iter().map(|(x, half)| half - (p[0] + 0.9 * (p[2] - 0.558) - x).abs()).fold(f64::MIN, f64::max)
            }) } }
            w.hit(&[Blow([0.75, -3.65, 1.25], 1.35, [-0.14, 0.42, 0.04]), Blow([-1.2, 1.2, 2.3], 1.5, [0.26, 0., 0.]), Blow([1.25, 2.6, 1.7], 1.0, [-0.20, 0., 0.05]), Blow([-0.3, -2.7, 2.95], 0.9, [0., 0., -0.14])]);
            w.pierced(&[M::Second], [-1.02, 1.1, 2.45], 0.46, [0.16, 0., 0.02], 0.004);
            w.pierced(&[M::Second], [1.08, 2.6, 1.9], 0.30, [-0.12, 0., 0.], 0.004);
            // Posts of the box behind its torn sheet.
            for y in [0.62, 1.02, 1.42] { let x = -0.98 + 0.10 * (y - 1.0f64).abs(); w.b.on("chassis", M::Steel).swept(&[[-1.12, y, 1.16], [x + 0.04, y + 0.02, 2.3], [-1.10, y, 3.36]], &|_| vec![[-0.03, -0.025], [0.03, -0.025], [0.03, -0.018], [-0.022, -0.018], [-0.022, 0.018], [0.03, 0.018], [0.03, 0.025], [-0.03, 0.025]], [1., 0., 0.], false) }
            w.swing("door_l", -34.);
            w.turn("door_l", [1., 0.25, 0.], 8.);
            w.swing("cargo_door_l", 74.);
            for m in [M::Rubber, M::Metal] { w.gone("wheel_front_r", Some(m)) }
            w.crack(&[M::Paint, M::Trim], [0.30, -3.5, 1.62], [0.42, -3.6, 0.52], 0.020, [0., 1., 0.]);
            w.crack(&[M::Paint, M::Trim], [0.95, -3.4, 1.05], [0.62, -3.6, 0.98], 0.016, [0., 1., 0.]);
            w.glass();
            w.sink("wheel", &Wreck::lean([-0.98, -2.18], 0.28, 0.10));
        }
        "armoured" => {
            w.hit(&[Blow([1.35, 0.6, 1.3], 0.9, [-0.18, 0., 0.02]), Blow([-0.7, -3.0, 1.25], 0.9, [0.05, 0.20, 0.03]), Blow([0.7, 0.2, 2.3], 0.6, [-0.10, 0.03, -0.03])]);
            w.hole(&[M::Plate], [1.30, 1.62, 1.50], 0.50);
            w.pierced(&[M::Paint], [1.30, 1.62, 1.50], 0.40, [-0.12, 0., 0.01], 0.030);
            w.pierced(&[M::Second], [1.12, 1.62, 1.52], 0.34, [-0.10, 0., 0.], 0.004);
            w.pierced(&[M::Paint], [0.72, 0.3, 2.28], 0.16, [-0.06, 0., 0.], 0.040);
            w.pierced(&[M::Paint, M::Steel], [1.30, 2.75, 1.25], 0.30, [-0.10, -0.03, 0.], 0.020);
            w.gone("wheel_rear_l", Some(M::Rubber));
            w.swing("turret", 34.);
            w.turn("turret", [0.4, 1., 0.], 7.);
            w.swing("gun", -3.);
            w.swing("hatch_commander", -105.);
            w.swing("hatch_driver", -14.);
            w.swing("ramp", -128.);
            w.gone("wheel_front_l", Some(M::Rubber));
            w.sink("wheel", &|x, _| 0.13 + 0.125 * x);
        }
        "motorbike" => {
            w.hit(&[Blow([0.16, -0.18, 0.86], 0.24, [-0.055, 0., -0.01]), Blow([-0.12, 0.85, 0.70], 0.32, [0.06, -0.06, -0.05])]);
            w.hit(&[Blow([0.36, -0.42, 1.04], 0.26, [-0.03, 0.07, -0.03]), Blow([0.26, 0.11, 0.35], 0.14, [-0.115, 0.03, 0.05])]);
            // Its front wheel ran into something: cast metal does not fold, so a piece of the rim is broken out with the arms that
            // held it, the rest a little out of true; the flat tyre hangs in over the gap.
            let hub = w.b.bones.iter().find(|k| k.name == "wheel_front").map_or([0.; 3], |k| k.at);
            let polar = move |p: P| { let (y, z) = (p[1] - hub[1], p[2] - hub[2]); (y.hypot(z), z.atan2(y)) };
            let away = |a: f64, b: f64| { let d = (a - b).rem_euclid(std::f64::consts::TAU); d.min(std::f64::consts::TAU - d) };
            for m in [M::Metal, M::Steel, M::Trim] { for (n, k, s) in &mut w.b.parts { if n == "wheel_front" && *k == m { finer(s, 0.028, &|p| polar(p).0 > 0.05) } } }
            let bent = move |p: P| {
                let (q, a) = polar(p);
                let s = q * (a - 2.75).cos();
                let r = q - 0.055 * ease(0.62, 0.10, away(a, 3.45)) * ease(0.20, 0.27, q);
                let k = if q > 1e-6 { r / q } else { 1. };
                [p[0] - 0.13 * (s - 0.055).max(0.), hub[1] + (p[1] - hub[1]) * k, hub[2] + (p[2] - hub[2]) * k]
            };
            w.shaped("wheel_front", Some(M::Metal), &bent);
            w.shaped("wheel_front", Some(M::Steel), &bent);
            // Flat, it still sits on its rim, but for a stretch where one wall came off it: torn along a ragged line, its
            // lip curled back, the inside of the tyre open under it.
            const TORN: f64 = 2.35;
            let mid = 0.262;
            for (n, m, s) in &mut w.b.parts {
                if n != "wheel_front" || *m != M::Rubber { continue }
                let off = |p: P| ease(1.02, 0.42, away(polar(p).1, TORN));
                finer(s, 0.016, &|p| p[0] > -0.01 && away(polar(p).1, TORN) < 1.05);
                clip(s, 0., &|p| {
                    let (q, a) = polar(p);
                    if p[0] < 0.006 { return 1. }
                    let jag = 0.010 * fold(a * 3.7) + 0.007 * fold(a * 9.3 + 0.3) + 0.004 * fold(a * 23.1);
                    q - (0.150 + 0.158 * ease(0.86, 0.30, away(a, TORN)) + jag)
                });
                s.bent(&|p| {
                    let (q, a) = polar(p);
                    let o = off(p);
                    let flat = 0.86 - 0.10 * o;
                    let mut x = p[0] * flat;
                    let mut r = mid + (q - mid) * (1. - 0.05 * o);
                    // The lip stands up and out from the torn line.
                    if p[0] > 0.01 { let k = ease(0.314, 0.262, q) * o; x += 0.030 * k * (1. + 0.35 * fold(a * 2.3)); r += 0.012 * k }
                    [x, hub[1] + r * a.cos(), hub[2] + r * a.sin()]
                });
                // Its inner face, seen where it is open.
                let mut inside = Shell::default();
                inside.add(s);
                inside.bent(&|p| { let (q, a) = polar(p); let (x, r) = (p[0], q - mid); let l = x.hypot(r).max(0.02); let k = 1. - 0.007 / l; let r = mid + r * k; [x * k, hub[1] + r * a.cos(), hub[2] + r * a.sin()] });
                for t in &mut inside.t { t.swap(1, 2) }
                for v in &mut inside.n { *v = v.map(|v| -v) }
                s.add(&inside);
            }
            w.shaped("wheel_front", Some(M::Rubber), &bent);
            for (n, m, s) in &mut w.b.parts { if n == "wheel_front" && *m == M::Metal { clip(s, 0.008, &|p| { let (q, a) = polar(p); if q < 0.195 { return 1. } away(a, TORN) - 0.20 + 0.035 * fold(q * 70. + p[0] * 30.) }) } }
            // The mirror on the side it fell on broke off its stalk, the peg is folded up and the lever before it bent in.
            for (n, m, s) in &mut w.b.parts { if n == "fork" && matches!(m, M::Trim | M::Metal | M::Glass) { clip(s, 0.003, &|p| { let d = p[2] - 1.150 - 0.012 * fold(p[0] * 40.); if p[0] > 0.18 { -d } else { 1. } }) } }
            for m in [M::Rubber, M::Metal] { w.shaped("chassis", Some(m), &|p| if p[0] > 0.150 && p[1] > -0.10 && p[1] < 0.02 && p[2] > 0.28 && p[2] < 0.37 { [0.150 + (p[0] - 0.150) * 0.25, p[1] + (p[0] - 0.150) * 0.3, p[2]] } else { p }) }
            for m in [M::Rubber, M::Metal] { w.shaped("chassis", Some(m), &|p| {
                let d = p[0] - 0.160;
                if d < 0. || (p[1] - 0.110).abs() > 0.022 || (p[2] - 0.346).abs() > 0.022 { return p }
                let h = p[2] - 0.346;
                [0.160 + d * 0.17 - h * 0.98, p[1], 0.346 + d * 0.98 + h * 0.17]
            }) }
            // The guard over it went along with the tyre; its front end is folded up along one hard crease.
            for (n, k, s) in &mut w.b.parts { if n == "slider" && *k == M::Paint { finer(s, 0.024, &|p| p[0].abs() < 0.12) } }
            w.shaped("slider", Some(M::Paint), &|p| {
                let (_, a) = polar(p);
                let past = a - 1.72 + 1.3 * p[0];
                let p = if past > 0. {
                    let c = a - past;
                    let (o, turn) = ([hub[1] + 0.340 * c.cos(), hub[2] + 0.340 * c.sin()], -0.62 * ease(0., 0.03, past));
                    let (y, z) = (p[1] - o[0], p[2] - o[1]);
                    [p[0], o[0] + y * turn.cos() - z * turn.sin(), o[1] + y * turn.sin() + z * turn.cos()]
                } else { p };
                bent(p)
            });
            w.swing("fork", -21.);
            // The seat is gone: the pan under it with its bolts, a battery with its leads, a box of wires.
            w.gone("chassis", Some(M::Seat));
            let c = w.b.on("chassis", M::Steel);
            c.slab(&Frame::at([0., 0., 0.795]), &super::shell::round(&[(-0.085, 0.13, 0.02), (0.085, 0.13, 0.02), (0.095, 0.44, 0.02), (0.075, 0.70, 0.02), (-0.075, 0.70, 0.02), (-0.095, 0.44, 0.02)], 3), -0.004, 0., 0.);
            for (y, x) in [(0.16, 0.06), (0.16, -0.06), (0.66, 0.05), (0.66, -0.05)] { c.stud([x, y, 0.796], [0., 0., 1.], 0.010, 6) }
            for y in [0.38, 0.58] { c.block(&Frame::HERE, [-0.082, y - 0.008, 0.795], [0.082, y + 0.008, 0.806], 0.002) }
            w.b.on("chassis", M::Trim).block(&Frame::HERE, [-0.055, 0.20, 0.796], [0.055, 0.335, 0.868], 0.006);
            w.b.on("chassis", M::Metal).block(&Frame::HERE, [-0.060, 0.262, 0.796], [0.060, 0.274, 0.873], 0.002);
            for (x, m) in [(-0.035, M::Red), (0.035, M::Trim)] { w.b.on("chassis", M::Metal).stud([x, 0.225, 0.868], [0., 0., 1.], 0.009, 8); w.b.on("chassis", m).tube(&curve(&[[x, 0.225, 0.876], [x * 1.3, 0.19, 0.885], [x * 1.9, 0.17, 0.83], [x * 1.6, 0.13, 0.79]], 4), &|_| 0.0045, 6) }
            w.b.on("chassis", M::Trim).block(&Frame::HERE, [-0.04, 0.44, 0.796], [0.045, 0.53, 0.826], 0.006);
            for i in 0..4 { let x = -0.03 + 0.02 * i as f64; w.b.on("chassis", if i == 1 { M::Red } else { M::Rubber }).tube(&curve(&[[x, 0.44, 0.812], [x * 1.4, 0.40, 0.835], [x - 0.02, 0.36, 0.812], [x * 0.8, 0.335, 0.835]], 4), &|_| 0.0028, 5) }
            w.hole(&[M::Paint], [0., 0.86, 0.72], 0.12);
            w.hole(&[M::Lamp], [0., -0.72, 0.85], 0.2);
            w.glass();
            w.gone("stand", None);
            // It lies where it came to rest, on its left; the folded end of the guard gives under it.
            let guard = |n: &str, m: M| n == "slider" && m == M::Paint;
            w.rest(&guard);
            let low = w.b.parts.iter().filter(|p| guard(&p.0, p.1)).flat_map(|p| p.2.p.iter().map(|v| v[2])).fold(0., f64::min);
            w.shaped("slider", Some(M::Paint), &|p| [p[0], p[1], if p[2] < 0.05 { 0.002 + (p[2] - low) * 0.048 / (0.05 - low) } else { p[2] }]);
        }
        "rowboat" => {
            let h = super::boat::hull();
            let row = |p: P| super::boat::strake(&h, p);
            let skin = [M::Paint, M::Second, M::Wood, M::Metal];
            w.stove(&skin, [0.60, -0.50, 0.30], 0.34, 2, &row, [-0.035, 0., -0.006]);
            w.stove(&skin, [-0.55, 0.95, 0.26], 0.27, 1, &row, [0.030, 0., 0.]);
            w.stove(&skin, [0.36, -1.30, 0.52], 0.20, 1, &row, [-0.025, 0.01, 0.]);
            w.pierced(&[M::Deck], [0.16, -0.62, 0.35], 0.13, [0., 0., -0.04], 0.012);
            w.gone("oar_r", None);
            w.gone("rowlock_r", None);
            w.turn("oar_l", [0., 0., 1.], -52.);
            w.swing("rudder", 31.);
            // Over on the turn of its bilge, down in the ground it lies on.
            w.lay(21., 1.2);
            // The oar that is left lies with its blade on the ground.
            w.fall("oar_l", [0., 1., 0.]);
            w.moved(&|_, _| true, &|p| [p[0], p[1], p[2] - 0.035]);
        }
        "ship" => {
            super::ship::liner(w.b);
            let h = super::ship::hull();
            let row = |p: P| super::ship::strake(&h, p);
            let skin = [M::Paint, M::Second, M::Wood, M::Trim, M::Metal, M::Cabin];
            for (y, z, r, k) in [(-5.4, 4.6, 1.35, 3), (1.6, 2.5, 1.10, 2), (6.6, 5.4, 0.95, 1), (-1.4, 6.0, 0.80, 1)] {
                w.stove(&skin, [h.reach(y, z), y, z], r, k, &row, [-0.16, 0., -0.03]);
                w.stove(&skin, [-h.reach(y + 1.3, z - 0.5), y + 1.3, z - 0.5], r * 0.8, k, &row, [0.14, 0., -0.03]);
            }
            // The mainmast broke over its first yard, the foremast near its head. What stood there came down across the rail.
            let seed = w.seed;
            let main = |p: P| p[1] > -3. && p[1] < 4. && p[0].abs() < 1.4;
            let fore = |p: P| p[1] < -5. && p[0].abs() < 1.4;
            let left = |p: P| if main(p) { 20.3 - p[2] } else if fore(p) { 24.3 - p[2] } else { 1. };
            let mut down: Vec<(M, Shell)> = Vec::new();
            let mut ropes: Vec<P> = Vec::new();
            for (n, m, s) in &mut w.b.parts {
                if n == "yard_main_top" || n == "yard_main_topgallant" { if matches!(m, M::Wood | M::Trim | M::Steel) { down.push((*m, s.clone())) } *s = Shell::default(); continue }
                if n == "jib_3" || n == "yard_fore_topgallant" { *s = Shell::default(); continue }
                if n == "hull" && *m == M::Rope {
                    let mut out = Shell::default();
                    for one in pieces(s) {
                        let (lo, hi) = bounds(&one);
                        let cut = one.p.iter().any(|p| left(*p) < 0.35 && (main(*p) || fore(*p)));
                        let rung = len(sub(hi, lo)) < 3. && lo[2] > 16.9 && lo[1] > -3. && hi[1] < 4.;
                        if !cut && !rung { out.add(&one) } else if cut { let p = one.p.iter().copied().fold([0., 0., f64::MAX], |a, p| if p[2] < a[2] { p } else { a }); if p[0].abs() > 1.3 { ropes.push(p) } }
                    }
                    *s = out;
                } else if n == "hull" && matches!(m, M::Wood | M::Trim | M::Steel | M::Paint) {
                    if *m != M::Paint { let mut k = s.clone(); keep(&mut k, &|p| p[2] > 16. && main(p)); clip(&mut k, 0., &|p| p[2] - 20.35); down.push((*m, k)) }
                    clip(s, 0., &left);
                }
                if *m == M::Sail || (*m == M::Rope && n != "hull") {
                    let (lo, hi) = bounds(s);
                    if s.t.is_empty() { continue }
                    if *m == M::Sail {
                        finer(s, 0.34, &|_| true);
                        keep(s, &|p| { let t = (p[2] - lo[2]) / (hi[2] - lo[2]); let q = [p[0], p[1] * 0.15, p[2] * 0.42]; rags(q, 1.15, seed + 77) + 0.55 < 0.35 + 1.15 * t.powf(0.8) });
                        // No longer held by its lower corners it hangs, and swings back to its yard's upright.
                        if n.starts_with("yard") { let y = hi[1] - 0.35; s.bent(&|p| { let t = 1. - ((p[2] - lo[2]) / (hi[2] - lo[2])).clamp(0., 1.); let k = noise([p[0], 0., 0.], 1.3, seed + 5); [p[0] * (1. - 0.20 * t), mix(p[1], y + 0.45 * t * noise(p, 1.1, seed + 9), 0.75 * ease(0., 0.6, t)), p[2] - (0.5 + 0.7 * k) * t * t] }) }
                    } else if n.starts_with("yard") {
                        // Of its ropes only those over the yard and close under it.
                        let mut out = Shell::default();
                        for one in pieces(s) { let (a, z) = bounds(&one); if hi[2] - a[2] < (hi[2] - lo[2]) * 0.52 && len(sub(z, a)) > 0.3 { out.add(&one) } }
                        *s = out;
                    }
                }
            }
            w.splinters("hull", [0., 0.5 - 0.37 * 1.9, 20.25], [0.12, 0.05, 1.], 0.205, 1.5);
            w.splinters("hull", [0., -7.9 - 0.33, 24.25], [-0.1, 0.05, 1.], 0.115, 0.8);
            // Across the deck and over the left rail, its own end up on the hatch.
            let (e1, e2) = (unit([0.985, -0.12, 0.105]), [0., 1., 0.]);
            let e2 = unit(sub(e2, mul(e1, dot(e1, e2))));
            let e3 = cross(e1, e2);
            let base = [-3.3, -1.9, 6.22];
            let lie = move |p: P| { let q = sub(p, [0., -0.2, 20.35]); add(add(mad(base, e1, q[2]), mul(e2, q[0])), mul(e3, q[1])) };
            for (m, mut s) in down { s.bent(&lie); w.b.on("hull", m).add(&s) }
            w.splinters("hull", lie([0., -0.2, 20.4]), mul(e1, -1.), 0.205, 1.2);
            // Ropes that held it hang over the side.
            for (i, p) in ropes.iter().enumerate() {
                let d = |k: i64| dice([i as i64, k, 23], seed);
                let s = p[0].signum();
                let long = 1.6 + 2.8 * d(1);
                let l = curve(&[*p, add(*p, [s * 0.10, 0.10, 0.18]), add(*p, [s * 0.24, 0.25 * (d(2) - 0.4), -0.25 * long]), add(*p, [s * (0.22 + 0.1 * d(3)), 0.6 * (d(2) - 0.4), -0.62 * long]), add(*p, [s * (0.12 + 0.2 * d(4)), 0.8 * (d(2) - 0.4), -long])], 4);
                w.b.on("hull", M::Rope).tube(&l, &|_| 0.024, 5);
            }
            // Some of the lids are up, some hang by one hinge.
            for (n, d) in [("port_1_l", -70.), ("port_4_l", -95.), ("port_6_l", -48.), ("port_2_r", -84.), ("port_5_r", -60.)] { w.swing(n, d) }
            for (n, d) in [("port_3_l", 38.), ("port_5_l", -31.), ("port_3_r", -36.)] { w.turn(n, [1., 0., 0.12], d) }
            w.turn("yard_main_lower", [0., 1., 0.], 17.);
            w.turn("yard_fore_top", [0., 1., 0.], -9.);
            w.turn("yard_mizzen_top", [0., 1., 0.], -12.);
            w.swing("spanker", 24.);
            w.swing("rudder", 22.);
            w.lay(8., -1.5);
        }
        "hovercraft" => {
            w.hit(&[Blow([-1.0, -2.6, 1.9], 1.0, [0.12, 0.26, -0.04]), Blow([1.7, 3.0, 2.3], 0.75, [-0.20, 0.03, -0.03]), Blow([1.3, 0.2, 1.7], 0.7, [-0.14, 0., 0.])]);
            // The air is out of it: it lies on its hull with the skirt in folds about it.
            let seed = w.seed;
            let down = 0.50;
            for (n, m, s) in &mut w.b.parts {
                if n == "hull" && *m == M::Rubber {
                    s.bent(&|p| { if p[2] > 0.90 { return [p[0], p[1], p[2] - down] } let t = p[2] / 0.89; let k = (std::f64::consts::PI * t).sin(); let r = p[0].hypot(p[1]).max(1e-6); let o = 0.10 * (1. - t) + 0.05 * k * noise(p, 0.45, seed) + 0.035 * k * noise([p[0], p[1], p[2] * 2.], 0.16, seed + 3); [p[0] + p[0] / r * o, p[1] + p[1] / r * o, (p[2] - down * t.powf(1.5) - 0.10 * k * (1. + 0.5 * noise(p, 0.6, seed + 1))).max(0.004)] });
                } else { s.bent(&|p| [p[0], p[1], p[2] - down]) }
            }
            for k in &mut w.b.bones { k.at[2] -= down }
            for k in &mut w.b.points { k.at[2] -= down }
            w.hole(&[M::Rubber], [1.9, -1.2, 0.18], 0.30);
            w.hole(&[M::Rubber], [-1.95, 1.4, 0.15], 0.24);
            // Two of the left fan's blades are snapped short, its ring is torn open over them, the guard before it hangs in loops.
            let hub = w.b.bones.iter().find(|k| k.name == "propeller_l").map_or([0.; 3], |k| k.at);
            for (n, m, s) in &mut w.b.parts {
                if n == "propeller_l" && *m != M::Metal { finer(s, 0.05, &|_| true); clip(s, 0.004, &|p| { let (x, z) = (p[0] - hub[0], p[2] - hub[2]); let a = (z.atan2(x) / std::f64::consts::TAU + 1.05).fract(); let q = x.hypot(z); match (a * 5.) as i32 { 0 => 0.34 + 0.05 * fold(a * 90.) - q, 2 => 0.56 + 0.04 * fold(a * 110.) - q, _ => 1. } }) }
                if n == "hull" && *m == M::Steel { let cut = |p: P| { let o = sub(p, hub); o[1] < -0.2 && o[1] > -0.4 && o[0].hypot(o[2]) < 0.95 && o[2] > 0.1 && (o[0] - 0.35).abs() < 0.42 }; finer(s, 0.05, &cut); keep(s, &|p| !(cut(p) && noise(p, 0.22, seed) > -0.25)); s.bent(&|p| if cut([p[0], p[1], p[2].max(hub[2] + 0.15)]) { add(p, [0., -0.16 * noise(p, 0.4, seed + 4).abs(), -0.05]) } else { p }) }
            }
            w.pierced(&[M::Paint, M::Second, M::Trim], [hub[0] + 0.52, hub[1] + 0.02, hub[2] + 0.76], 0.36, [0.09, -0.02, 0.10], 0.006);
            // The cover over the left engine blew out: under it what is left of the engine, on the floor of its house.
            w.pierced(&[M::Paint], [0.50, 1.52, 1.82 - down], 0.46, [0.03, 0., 0.13], 0.006);
            w.pierced(&[M::Paint, M::Trim], [0.93, 1.72, 1.40 - down], 0.30, [0.10, 0., 0.02], 0.006);
            {
                let z = 1.07 - down;
                let g = Frame::at([0.50, 1.55, z]);
                let k = w.b.on("hull", M::Steel);
                k.block(&g, [-0.17, -0.36, 0.05], [0.17, 0.36, 0.36], 0.03);
                k.block(&g, [-0.10, -0.33, 0.35], [0.12, 0.33, 0.45], 0.02);
                for i in 0..4 { let y = -0.25 + 0.165 * i as f64; k.turned(&g.move_([0.01, y, 0.44]), &[[0.055, 0.], [0.055, 0.035], [0.030, 0.045], [0.012, 0.085], [0., 0.09]], 12); k.tube(&curve(&[g.of([0.11, y, 0.40]), g.of([0.20, y, 0.42]), g.of([0.24, y + 0.03, 0.30])], 4), &|_| 0.026, 9) }
                k.tube(&[g.of([0.24, -0.30, 0.28]), g.of([0.25, 0.34, 0.26])], &|_| 0.036, 10);
                k.turned(&Frame { o: g.of([0., -0.37, 0.22]), x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }, &[[0.14, 0.], [0.14, 0.03], [0.05, 0.04], [0.05, 0.07]], 18);
                k.block(&Frame::HERE, [-0.90, 1.04, z - 0.02], [0.90, 2.40, z + 0.01], 0.);
                for x in [0.30, 0.70] { k.block(&Frame::HERE, [x - 0.03, 1.10, z], [x + 0.03, 2.30, z + 0.07], 0.006) }
                k.block(&Frame::HERE, [-0.02, 1.05, z], [0., 2.38, z + 0.70], 0.);
                let k = w.b.on("hull", M::Rubber);
                for (x, y, d) in [(-0.10, 0.10, 0.18), (0.06, -0.20, 0.24), (0.14, 0.28, 0.12)] { k.tube(&curve(&[g.of([x, y, 0.42]), g.of([x + 0.08, y + 0.10, 0.52]), g.of([x + 0.20, y + 0.05, 0.40 - d]), g.of([x + 0.26, y - 0.08, 0.12])], 5), &|_| 0.011, 7) }
            }
            for (n, d) in [("vane_1_l", 28.), ("vane_2_l", -17.), ("vane_3_l", 40.), ("vane_2_r", 12.)] { w.swing(n, d) }
            w.turn("radar", [0., 1., 0.], 21.);
            w.glass();
        }
        "spaceship" => {
            w.hit(&[Blow([-0.3, -5.6, 1.7], 0.95, [0.16, 0.20, 0.08]), Blow([1.7, 4.4, 3.6], 0.8, [-0.26, 0.05, -0.12]), Blow([4.75, 2.9, 1.65], 0.50, [-0.10, 0.03, 0.05]), Blow([1.9, 1.0, 2.2], 0.55, [-0.10, 0., -0.12])]);
            let skin = [M::Paint, M::Second];
            // It came down on its nose: that is folded up and aside at a frame, its skin in rings behind the fold, its probe bent back.
            for (n, _, s) in &mut w.b.parts { if n == "hull" { finer(s, 0.075, &|p| p[1] < -4.35 && p[1] > -5.9) } }
            let seed = w.seed;
            w.moved(&|n, _| n == "hull", &|p| {
                if p[1] > -4.4 { return p }
                let back = ease(-4.4, -5.05, p[1]);
                let (o, up) = (p[0], p[2] - 1.55);
                let ring = 1. - 0.13 * back * fold(p[1] * 2.7 + 0.10 * (p[0] * 5.).sin()) * ease(-6.0, -5.2, p[1]) - 0.10 * back * noise([p[0], p[1] * 2., p[2]], 0.20, seed + 7).abs();
                let y = p[1] + 0.20 * back;
                let turn = |y0: f64, a: f64, q: Q| -> Q { let d = (y0 - q[0]).max(0.); let k = a * ease(0., 0.10, d); [q[0] + d * (1. - k.cos()) + q[1] * k.sin(), q[1] * k.cos() + d * k.sin()] };
                let q = turn(-5.0, 0.24, [y, up * ring]);
                let q = turn(-6.1, 0.55, q);
                let w = turn(-5.0, 0.20, [q[0], o * ring]);
                [w[1], w[0], 1.55 + q[1]]
            });
            // Shot through: the skin's lips bent in, frames and lines behind it.
            for (p, r, way) in [([-0.86, 0.6, 2.25], 0.30, [0.07, 0., -0.05]), ([0.98, -0.75, 1.95], 0.26, [-0.09, 0., 0.]), ([2.02, 1.5, 2.22], 0.26, [-0.05, 0., -0.05]), ([3.2, 2.4, 1.86], 0.30, [0., 0., -0.05]), ([-1.02, 3.2, 3.0], 0.20, [0.05, 0., 0.])] {
                let inn = unit(way);
                // A fin is too thin for that: its spars alone stand in the hole.
                if p[2] > 2.9 { let f = Frame::along(p, inn, [0., 0.25, 1.]); for x in [-0.55, 0.15, 0.75] { w.b.on("hull", M::Steel).block(&f.move_([x * r, 0., 0.030]), [-0.010, -r * 1.3, -0.012], [0.010, r * 1.3, 0.030], 0.002) } }
                else { w.ribs(mad(p, inn, 0.035), inn, [0., 1., 0.], r * 0.72) }
                w.pierced(&[M::Trim], p, r * 0.92, [0.; 3], 0.);
                w.pierced(&skin, p, r, way, 0.006);
            }
            // One wing is off short of its tip: its spars, a line and wires stand out of the torn skin.
            let seed = w.seed;
            let tear = |p: P| p[0] + 3.95 - 0.15 * fold(p[1] * 1.15 + 0.3) - 0.07 * fold(p[1] * 3.7);
            for (n, _, s) in &mut w.b.parts { if n == "hull" || n == "flap_r" { finer(s, 0.17, &|p| (p[0] + 3.95).abs() < 0.42); clip(s, 0.010, &tear); s.bent(&|p| { let t = ((0.5 - tear(p)) / 0.5).clamp(0., 1.); if p[0] > -3.2 { p } else { let up = if p[2] > 1.70 { 1. } else { -1. }; [p[0] + 0.05 * t * t, p[1], p[2] + up * 0.10 * t * t * (0.5 + 0.8 * noise(p, 0.5, seed).abs())] } }) } }
            let mid = |x: f64, v: f64| { let u = (x - 1.98) / 3.07; [-x, mix(mix(0.62, 2.55, u), mix(3.55, 3.95, u), v), mix(1.88, 1.60, u)] };
            for (v, long, tall) in [(0.20, 4.35, 0.050), (0.46, 4.62, 0.056), (0.72, 4.22, 0.040)] {
                let l: Vec<P> = (0..=8).map(|i| { let x = mix(3.3, long, i as f64 / 8.); let p = mid(x, v); let t = ((x - 3.95) / 0.7).max(0.); [p[0], p[1] + 0.10 * t * t, p[2] - 0.22 * t * t] }).collect();
                w.b.on("hull", M::Metal).swept(&l, &|t| { let h = tall * (1. - 0.25 * t); vec![[-0.030, -h], [0.030, -h], [0.030, -h + 0.008], [0.004, -h + 0.008], [0.004, h - 0.008], [0.030, h - 0.008], [0.030, h], [-0.030, h], [-0.030, h - 0.008], [-0.004, h - 0.008], [-0.004, -h + 0.008], [-0.030, -h + 0.008]] }, [0., 0., 1.], false);
            }
            for (x, d) in [(3.55, 0.), (3.85, 0.02)] { let (a, e) = (mid(x, 0.12), mid(x, 0.80)); w.b.on("hull", M::Steel).swept(&[a, e], &|_| boxed(-0.006, -0.055 + d, 0.006, 0.055 - d, 0.001), [0., 0., 1.], false) }
            for (i, v) in [0.28, 0.33, 0.38, 0.56, 0.60, 0.64].into_iter().enumerate() { let d = |k: i64| dice([i as i64, k, 41], seed); let a = mid(3.5, v); let e = mid(4.05, v); let l = curve(&[a, e, add(e, [-0.18, 0.10 * (d(1) - 0.5), -0.03]), add(e, [-0.26 - 0.1 * d(2), 0.3 * (d(3) - 0.5), -0.16 - 0.25 * d(4)])], 5); w.b.on("hull", if i == 3 { M::Metal } else { M::Rubber }).tube(&l, &|_| if i == 3 { 0.020 } else { 0.0095 }, 7) }
            // The other wing's tip is folded up on a line across it.
            for (n, _, s) in &mut w.b.parts { if n == "hull" || n == "flap_l" { finer(s, 0.09, &|p| p[0] > 3.4 && (p[0] - 3.95 - 0.10 * (p[1] - 3.)).abs() < 0.16) } }
            w.moved(&|n, _| n == "hull" || n == "flap_l", &|p| {
                let line = 3.95 + 0.10 * (p[1] - 3.);
                if p[0] < line - 0.06 || p[1] < 0.5 { return p }
                let a = 0.62 * ease(line - 0.06, line + 0.06, p[0]);
                let (o, z) = (p[0] - line, p[2] - 1.70);
                [line + o * a.cos() - z * a.sin(), p[1], 1.70 + o * a.sin() + z * a.cos()]
            });
            w.swing("canopy", -34.);
            w.glass();
            w.swing("flap_l", 24.);
            w.swing("nozzle_l", -9.);
            // Its legs gave way: it lies on its belly, over on the broken side.
            for g in ["gear_l", "gear_r", "gear_front"] { w.gone(g, None) }
            for g in ["gear_door_l", "gear_door_r", "gear_front_door"] { w.gone(g, None) }
            w.lay(-3.5, 0.5);
            w.moved(&|_, _| true, &|p| [p[0], p[1], p[2] - 0.05]);
        }
        _ => {}
    }
    // It rests on the ground: what would go into it lies flat there.
    for (_, _, s) in &mut w.b.parts { for p in &mut s.p { p[2] = p[2].max(-0.010) } }
}
