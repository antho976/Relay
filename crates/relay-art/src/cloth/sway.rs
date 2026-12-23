//! Cloth on something that moves: the same lengths and bends as [`super::solve`], in the same small
//! steps, but what holds it and what it lies on is in another place at each. Each point has a place
//! it would be if it hung on the body stiffly and how far it may go from there, so a garment is
//! held where it is held and free further down, and never leaves the body whatever a clip does.

use super::solve::*;
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;

/// Where everything but the cloth is at one moment: the cloth's points if they were stiff, and
/// the points of what it lies on.
pub struct Moment {
    pub stiff: Vec<[f32; 3]>,
    pub wall: Vec<[f32; 3]>,
    /// What it weighs, and which way.
    pub down: V,
}

pub struct Loose<'a> {
    /// Its lengths are as it lies in `at`, and so are its folds: they are what it goes back to.
    pub body: &'a Body,
    /// How far each point may go from where it would be if it were stiff; 0 for what is held.
    pub free: &'a [f64],
    /// How fast it is drawn back there, a second; 0 for what hangs by itself.
    pub back: f64,
    /// How it springs back there, a second squared; for hair, which was made as it hangs and has no other weight.
    pub spring: f64,
    /// How near each point's middle comes to what it lies on.
    pub gap: &'a [f64],
    pub wall: &'a [[u32; 3]],
    /// How the air goes by, metres a second.
    pub wind: V,
    pub air: f64,
    /// How hard air pushes against what it would on cloth as heavy as it is: more on a small one that stands for a large one.
    pub blow: f64,
    /// A floor it lies on, in clips that go down to it.
    pub floor: Option<f64>,
    /// Folded over knees, met by the floor: looked at between its points too, and what a limb has gone past is brought back the way it came.
    pub care: bool,
    /// Moments a second, and steps between two of them.
    pub rate: f64,
    pub steps: usize,
}

/// A point against a triangle of the wall, by its corners' shares, for as long as one moment.
#[derive(Clone, Copy)]
struct Touch {
    v: u32,
    t: u32,
    by: [f64; 3],
    /// The way it is off the wall, for a point outside of it by more than nothing.
    way: Option<V>,
}

const REACH: f32 = 0.14;
const LAST: f64 = 0.05;
/// How far past its own gap a point may be from the face it is near and still be pushed by it.
const NEAR: f64 = 0.03;
/// The furthest a push out of a limb may send cloth on its way, a step: no faster than limbs themselves go.
const KICK: f64 = 0.002;
/// How much more easily a length is pushed together than pulled: cloth folds finer than its points show.
const SOFT: f64 = 300.;

/// Lets the cloth `x` go through the moments, and gives where it is at each. Faster than this it
/// does not go: 15 metres a second.
pub fn sway(l: &Loose, x: &mut [V], v: &mut [V], moments: &[&Moment]) -> Vec<Vec<V>> {
    let b = l.body;
    let n = x.len();
    let dt = 1. / (l.rate * l.steps as f64);
    let w: Vec<f64> = (0..n).map(|i| if l.free[i] <= 0. { 0. } else { 1. / b.mass[i] }).collect();
    let tie_a: Vec<f64> = b.ties.iter().map(|t| 1. / (t.k * dt * dt)).collect();
    let bend_a: Vec<f64> = b.bends.iter().map(|t| 1. / (t.k * dt * dt)).collect();
    let bend_w: Vec<f64> = b.bends.iter().map(|t| (0..4).map(|k| t.w[k] * t.w[k] * w[t.v[k] as usize]).sum()).collect();
    // How much each edge is folded as it lies, the way its two triangles face.
    let up = |x: &[V], v: &[u32; 4]| { let p = v.map(|v| x[v as usize]); unit(add(cross(sub(p[1], p[0]), sub(p[2], p[0])), cross(sub(p[0], p[1]), sub(p[3], p[1])))) };
    let bent = |x: &[V], e: &Bend| (0..4).fold([0.; 3], |c, k| add(c, mul(x[e.v[k] as usize], e.w[k])));
    let folds: Vec<f64> = b.bends.iter().map(|e| dot(bent(&b.at, e), up(&b.at, &e.v))).collect();
    let held: Vec<usize> = (0..n).filter(|i| w[*i] == 0.).collect();
    let mut out = Vec::with_capacity(moments.len());
    let mut was = x.to_vec();
    // Each moment's wall, its tree and its normals, made once: a moment's end is the next one's start.
    let made = |m: &Moment| (Bvh::new(l.wall.iter().map(|t| t.map(|v| m.wall[v as usize])).collect()), normals(&m.wall, l.wall));
    let mut last: Vec<Option<u32>> = vec![None; n];
    let mut now = moments.first().map(|m| made(m));
    if let Some((tree, up)) = &now {
        out.push(settled(l, x, tree, up));
    }
    for pair in moments.windows(2) {
        let (from, to) = (pair[0], pair[1]);
        let (tree, from_up) = now.take().expect("made for the first moment and each after");
        let next = made(to);
        let normals = [&from_up, &next.1];
        // What each point is near, for the whole of this moment: it then goes along with that.
        let tree = &tree;
        let touch = |v: u32, p: V, reach: f32| {
            let (_, q, t) = tree.nearest(narrow(p), reach)?;
            let h = share(tree, v, t, wide(q))?;
            let (d, way) = off(tree, &from_up, l.wall, &h, p, wide(q));
            Some(Touch { way: (d > 1e-4).then_some(way), ..h })
        };
        let mut touches: Vec<Touch> = x.par_iter().enumerate().with_min_len(128).filter(|(i, _)| w[*i] > 0.).filter_map(|(i, p)| touch(i as u32, *p, REACH)).collect();
        // Half way along each thread the same.
        let mids: Vec<Touch> = if !l.care { Vec::new() } else { b.ties.par_iter().enumerate().with_min_len(128).filter(|(_, t)| w[t.v[0] as usize] + w[t.v[1] as usize] > 0.).filter_map(|(i, t)| touch(i as u32, mul(add(x[t.v[0] as usize], x[t.v[1] as usize]), 0.5), REACH / 2.)).collect() };
        if l.care {
            // The side each point was last on: a limb that went past it is behind it, not in front.
            touches.iter_mut().for_each(|h| {
                let i = h.v as usize;
                let p = x[i];
                let side = |t: u32| { let [a, b, c] = tree.triangles()[t as usize].map(wide); let q = wide(relay_mesh::bvh::closest_on_tri(narrow(p), &tree.triangles()[t as usize])); (q, dot(sub(p, q), unit(cross(sub(b, a), sub(c, a)))), len(sub(p, q))) };
                let now = side(h.t);
                match last[i] {
                    Some(t) if now.1 < -0.006 => {
                        let was = side(t);
                        if was.2 < LAST {
                            if let Some(again) = share(tree, i as u32, t, was.0) { *h = again }
                        }
                    }
                    _ => last[i] = Some(h.t),
                }
            });
        }
        // How the body as a whole goes: air drags on what goes otherwise.
        let along = if held.is_empty() { [0.; 3] } else { mul(held.iter().fold([0.; 3], |s, i| add(s, sub(wide(to.stiff[*i]), wide(from.stiff[*i])))), l.rate / held.len() as f64) };
        // With no sides to blow on, it is carried along by the air itself.
        let along = if b.tris.is_empty() { l.wind } else { along };
        let slow = (-l.air * dt).exp();
        let back = 1. - (-l.back * dt).exp();
        for s in 0..l.steps {
            let at = (s + 1) as f64 / l.steps as f64;
            let mix = |a: [f32; 3], b: [f32; 3]| -> V { std::array::from_fn(|k| a[k] as f64 + (b[k] as f64 - a[k] as f64) * at) };
            if s % 2 == 0 {
                for f in &b.tris {
                    let [i, j, k] = f.map(|v| v as usize);
                    let area2 = cross(sub(x[j], x[i]), sub(x[k], x[i]));
                    let a = len(area2);
                    if a < 1e-14 { continue }
                    let n = mul(area2, 1. / a);
                    let blow = dot(sub(l.wind, mul(add(add(v[i], v[j]), v[k]), 1. / 3.)), n);
                    let push = mul(n, 0.6 * 1.2 * l.blow * blow * blow.abs() * a * 0.5 / 3. * dt * 2.);
                    for i in [i, j, k] {
                        v[i] = add(v[i], mul(push, w[i]));
                    }
                }
            }
            was.copy_from_slice(x);
            for (i, w) in w.iter().enumerate() {
                if *w == 0. {
                    x[i] = mix(from.stiff[i], to.stiff[i]);
                    continue;
                }
                v[i] = add(v[i], mul(to.down, dt));
                if l.spring > 0. { v[i] = add(v[i], mul(sub(mix(from.stiff[i], to.stiff[i]), x[i]), l.spring * dt)) }
                let mut m = add(along, mul(sub(v[i], along), slow));
                let fast = len(m);
                if fast > 15. { m = mul(m, 15. / fast) }
                x[i] = add(x[i], mul(m, dt));
            }
            for (t, a) in b.ties.iter().zip(&tie_a) {
                let [p, q] = t.v.map(|v| v as usize);
                let (s, d) = (w[p] + w[q], sub(x[p], x[q]));
                let l = len(d);
                if s == 0. || l < 1e-12 { continue }
                let a = if l < t.rest { a * SOFT } else { *a };
                let by = mul(d, (t.rest - l) / ((s + a) * l));
                x[p] = add(x[p], mul(by, w[p]));
                x[q] = sub(x[q], mul(by, w[q]));
            }
            for ((e, a), (s, fold)) in b.bends.iter().zip(&bend_a).zip(bend_w.iter().zip(&folds)) {
                if *s == 0. { continue }
                let c = sub(bent(x, e), mul(up(x, &e.v), *fold));
                let by = mul(c, -1. / (s + a));
                for (v, k) in e.v.iter().zip(e.w) {
                    let v = *v as usize;
                    x[v] = add(x[v], mul(by, k * w[v]));
                }
            }
            for i in (0..n).filter(|i| w[*i] > 0.) {
                let stiff = mix(from.stiff[i], to.stiff[i]);
                let d = mul(sub(x[i], stiff), 1. - back);
                let far = len(d);
                x[i] = add(stiff, if far > l.free[i] { mul(d, l.free[i] / far) } else { d });
            }
            for h in &mids {
                let ([p, q], t) = (b.ties[h.v as usize].v.map(|v| v as usize), l.wall[h.t as usize]);
                let part = |of: &dyn Fn(usize) -> V| (0..3).fold([0.; 3], |s, k| add(s, mul(of(t[k] as usize), h.by[k])));
                let n = face(h, [part(&|v| wide(normals[0][v])), part(&|v| mix(normals[0][v], normals[1][v]))]);
                let d = sub(mul(add(x[p], x[q]), 0.5), part(&|v| mix(from.wall[v], to.wall[v])));
                let deep = l.gap[p].min(l.gap[q]) - dot(d, n);
                if deep > 0. && len(d) <= NEAR {
                    let by = mul(n, deep * 0.8);
                    let still = mul(n, (deep * 0.8 - KICK).max(0.));
                    for i in [p, q] { if w[i] > 0. { (x[i], was[i]) = (add(x[i], by), add(was[i], still)) } }
                }
            }
            for h in &touches {
                let (i, t) = (h.v as usize, l.wall[h.t as usize]);
                let part = |of: &dyn Fn(usize) -> V| (0..3).fold([0.; 3], |s, k| add(s, mul(of(t[k] as usize), h.by[k])));
                let q = part(&|v| mix(from.wall[v], to.wall[v]));
                let n = face(h, [part(&|v| wide(normals[0][v])), part(&|v| mix(normals[0][v], normals[1][v]))]);
                let deep = l.gap[i] - dot(sub(x[i], q), n);
                // Between a knee and the floor it is held fast: pushed out by both it would creep up the leg.
                if let Some(z) = l.floor.filter(|z| deep > 0. && n[2] < -0.3 && q[2] < z + l.gap[i] + 0.012 && len(sub(x[i], q)) < 0.05) {
                    let went = mul(part(&|v| sub(wide(to.wall[v]), wide(from.wall[v]))), 1. / l.steps as f64);
                    x[i] = [was[i][0] + went[0], was[i][1] + went[1], z + 0.004];
                    continue;
                }
                // A face is a wall only near it: a hem 14 cm under a hip is under the plane of a face
                // there that looks up and back, and would be thrown up through the air by it.
                if deep > 0. && len(sub(x[i], q)) <= l.gap[i] + if l.care { 0.12 } else { NEAR } {
                    x[i] = add(x[i], mul(n, deep));
                    // Brought out from deep in a limb it is put there, not thrown there.
                    if l.care && deep > KICK { was[i] = add(was[i], mul(n, deep - KICK)) }
                    // What rubs goes along with what it rubs on, as much as the push is hard.
                    let went = mul(part(&|v| sub(wide(to.wall[v]), wide(from.wall[v]))), 1. / l.steps as f64);
                    let d = sub(sub(x[i], was[i]), went);
                    let slide = sub(d, mul(n, dot(d, n)));
                    let far = len(slide);
                    if far > 1e-12 {
                        x[i] = sub(x[i], mul(slide, (0.35 * deep / far).min(1.)));
                    }
                }
            }
            if let Some(z) = l.floor {
                for i in (0..n).filter(|i| w[*i] > 0.) {
                    let deep = z + 0.004 - x[i][2];
                    if deep > 0. {
                        // It lies there: it hardly slides unless it is pulled.
                        let slide = [x[i][0] - was[i][0], x[i][1] - was[i][1], 0.];
                        let far = len(slide);
                        x[i][2] += deep;
                        if far > 1e-12 { x[i] = sub(x[i], mul(slide, (0.6 * deep / far).min(1.))) }
                    }
                }
            }
            v.iter_mut().zip(x.iter().zip(&was)).for_each(|(v, (x, was))| *v = mul(sub(*x, *was), 1. / dt));
            // Shivers between two points die out.
            for t in &b.ties {
                let [p, q] = t.v.map(|v| v as usize);
                let s = w[p] + w[q];
                if s > 0. {
                    let d = mul(sub(v[p], v[q]), 0.03 / s);
                    v[p] = sub(v[p], mul(d, w[p]));
                    v[q] = add(v[q], mul(d, w[q]));
                }
            }
        }
        out.push(settled(l, x, &next.0, &next.1));
        now = Some(next);
    }
    out
}

/// Which way a wall pushes what touches it: straight off it for what is outside, as from a rim or a
/// corner, whose faces look elsewhere; that turns as the wall does. `up` is the wall's way there at
/// the start of the moment, and now.
fn face(h: &Touch, up: [V; 2]) -> V {
    unit(h.way.map_or(up[1], |way| add(way, sub(up[1], up[0]))))
}

/// How far a point is off a wall whose nearest place to it is `q`, below zero inside, and the way out.
/// On an edge or a corner the side is told by all the faces that meet there.
fn off(tree: &Bvh, up: &[[f32; 3]], tris: &[[u32; 3]], h: &Touch, p: V, q: V) -> (f64, V) {
    let [a, b, c] = tree.triangles()[h.t as usize].map(wide);
    let round = unit((0..3).fold([0.; 3], |s, k| add(s, mul(wide(up[tris[h.t as usize][k] as usize]), h.by[k]))));
    let n = if h.by.iter().all(|x| *x > 1e-3) { unit(cross(sub(b, a), sub(c, a))) } else { round };
    let d = sub(p, q);
    let far = len(d);
    if far < 1e-9 { return (0., round) }
    if dot(d, n) > 0. { (far, mul(d, 1. / far)) } else { (-far, mul(d, -1. / far)) }
}

/// A place on a wall's triangle by its corners' shares.
fn share(tree: &Bvh, v: u32, t: u32, q: V) -> Option<Touch> {
    let [a, b, c] = tree.triangles()[t as usize].map(wide);
    let whole = len(cross(sub(b, a), sub(c, a))).max(1e-14);
    Some(Touch { v, t, by: [len(cross(sub(b, q), sub(c, q))) / whole, len(cross(sub(c, q), sub(a, q))) / whole, len(cross(sub(a, q), sub(b, q))) / whole], way: None })
}

/// The cloth as it is shown: clear of what it lies on at that moment.
fn settled(l: &Loose, x: &[V], tree: &Bvh, up: &[[f32; 3]]) -> Vec<V> {
    clear_in(x, &|i| if l.free[i] > 0. { l.gap[i] } else { -1. }, tree, up, l.wall)
}

/// Points moved out of a wall, `gap` clear of it; one with a gap below zero stays.
pub fn clear(x: &[V], gap: &(dyn Fn(usize) -> f64 + Sync), wall: &[[f32; 3]], tris: &[[u32; 3]]) -> Vec<V> {
    let tree = Bvh::new(tris.iter().map(|t| t.map(|v| wall[v as usize])).collect());
    clear_in(x, gap, &tree, &normals(wall, tris), tris)
}

/// The same with the wall's tree and normals already made.
fn clear_in(x: &[V], gap: &(dyn Fn(usize) -> f64 + Sync), tree: &Bvh, up: &[[f32; 3]], tris: &[[u32; 3]]) -> Vec<V> {
    x.par_iter().enumerate().with_min_len(128).map(|(i, p)| {
        let gap = gap(i);
        if gap < 0. { return *p }
        let Some((_, q, t)) = tree.nearest(narrow(*p), 0.05) else { return *p };
        let Some(h) = share(tree, i as u32, t, wide(q)) else { return *p };
        let (far, n) = off(tree, up, tris, &h, *p, wide(q));
        let deep = gap - far;
        if deep > 0. { add(*p, mul(n, deep.min(0.04))) } else { *p }
    }).collect()
}

fn normals(at: &[[f32; 3]], tris: &[[u32; 3]]) -> Vec<[f32; 3]> {
    let mut n = vec![[0f64; 3]; at.len()];
    for t in tris {
        let [a, b, c] = t.map(|v| wide(at[v as usize]));
        let d = cross(sub(b, a), sub(c, a));
        t.iter().for_each(|v| n[*v as usize] = add(n[*v as usize], d));
    }
    n.into_iter().map(|n| narrow(unit(n))).collect()
}
