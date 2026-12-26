//! What hangs from a belt swings: a scabbard, a pouch, a flask. Each is a stiff thing on a strap, so it lags behind
//! the hips, goes on when they stop and comes to rest under its own weight. It stays outside of what the clip has there:
//! the coat as it flies, the legs under it, the seat it is sat down on, the floor. [`super::harness::drive`] hangs
//! it plumb as a clip is made; this comes after the cloth has swung, for only then is it known where that is.

use super::harness::Hung;
use super::math::{axis, inv, norm, qmul, slerp, turn, Trs, Q, STILL};
use super::{globals, moved, Clip, Figure};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

/// Where the bone of each thing that hangs is, by clip, by thing, by frame.
pub struct Swung(Vec<Vec<(usize, Vec<Trs>)>>);

impl Swung {
    pub fn onto(&self, f: &mut Figure) {
        for (c, all) in f.clips.iter_mut().zip(&self.0) {
            for (j, at) in all { c.frames.iter_mut().zip(at).for_each(|(p, t)| p[*j] = *t) }
        }
    }
}

const PULL: f32 = 9.81;
/// How near what is under it comes, metres.
const GAP: f32 = 0.003;
/// How far out one looks for what would be over it.
const OUT: f32 = 0.28;
/// How far up out of a thing it is lifted at most.
const LIFT: f32 = 0.4;
/// So many places all over it are asked of the seat and the floor: with 28 the edge of a bench went 28 mm into it between two.
const EVERY: usize = 220;
/// How far its straps let it off the belt.
const GIVE: f32 = 0.035;
/// How far it swings from the way it hangs on the belt, about.
const MOST: f32 = 1.45;

/// One thing that hangs, as it was made, from where it is hung.
struct Thing {
    joint: usize,
    base: usize,
    rest: Trs,
    /// Away from the body.
    out: V3,
    /// Places on its inner side with how deep each lay when it was made, and some all over it.
    inner: Vec<(V3, f32)>,
    all: Vec<V3>,
    /// How fast it swings by itself, radians a second, squared.
    quick: f32,
    /// The triangles it keeps clear of, and their points.
    tris: Vec<[u32; 3]>,
    pts: Vec<u32>,
}

/// So many of the points, each as far from the others as can be.
fn some(of: &[V3], n: usize) -> Vec<V3> {
    let Some(low) = of.iter().min_by(|a, b| a[2].total_cmp(&b[2])) else { return Vec::new() };
    let (mut out, mut far) = (vec![*low], of.iter().map(|p| len(sub(*p, *low))).collect::<Vec<f32>>());
    while out.len() < n {
        let Some((i, d)) = far.iter().enumerate().max_by(|a, b| a.1.total_cmp(b.1)) else { break };
        if *d < 1e-3 { break }
        let p = of[i];
        out.push(p);
        far.iter_mut().zip(of).for_each(|(d, q)| *d = d.min(len(sub(*q, p))));
    }
    out
}

/// How deep a place is under what lies outside of it.
fn deep(tree: &Bvh, p: V3, out: V3) -> f32 { tree.ray(add(p, mul(out, OUT)), mul(out, -1.), OUT).map_or(0., |h| OUT - h.t) }

fn thing(f: &Figure, h: &Hung, rest: &[Trs]) -> Option<Thing> {
    let (joint, base, side, inner) = h.over()?;
    let at = rest[joint];
    let main = |v: u32| f.skin[v as usize].iter().max_by(|a, b| a.1.total_cmp(&b.1)).map_or(0, |x| x.0 as usize);
    // It and all that hangs on its bone; and arms, which go past it and are not in its way.
    let mut own = vec![false; f.joints.len()];
    let mut arm = own.clone();
    for (j, b) in f.joints.iter().enumerate() {
        own[j] = j == joint || b.parent.is_some_and(|p| own[p]);
        arm[j] = ["clavicle", "upperarm", "lowerarm", "hand", "head", "neck"].iter().any(|w| moved::plain(&b.name).starts_with(w)) || b.parent.is_some_and(|p| arm[p]);
    }
    let pts: Vec<V3> = { let mut seen = vec![false; f.mesh.positions.len()]; f.mesh.corner_verts.iter().for_each(|v| seen[*v as usize] = true); (0..seen.len()).filter(|v| seen[*v] && own[main(*v as u32)]).map(|v| sub(f.mesh.positions[v], at.t)).collect() };
    if pts.len() < 4 { return None }
    let far = pts.iter().map(|p| len(*p)).fold(0f32, f32::max);
    // Its straps hold it at the slope it has, so it is as if its weight were straight under where it hangs.
    // Where that is, is told slice by slice: a mesh has most of its points where its detail is, not its weight.
    let (lo, hi) = pts.iter().fold((f32::MAX, f32::MIN), |(l, h), p| (l.min(p[2]), h.max(p[2])));
    const SLICES: usize = 14;
    let mut slices = [([f32::MAX; 3], [f32::MIN; 3]); SLICES];
    for p in &pts {
        let s = &mut slices[(((p[2] - lo) / (hi - lo).max(1e-6) * SLICES as f32) as usize).min(SLICES - 1)];
        for k in 0..3 { s.0[k] = s.0[k].min(p[k]); s.1[k] = s.1[k].max(p[k]) }
    }
    let mids: Vec<V3> = slices.iter().filter(|s| s.0[0] <= s.1[0]).map(|s| mul(add(s.0, s.1), 0.5)).collect();
    let n = mids.len() as f32;
    let depth = (mids.iter().map(|p| -p[2]).sum::<f32>() / n).max(0.03);
    let turns = (mids.iter().map(|p| dot(*p, *p)).sum::<f32>() / n).max(1e-3);
    let out = unit(cross([0., 0., 1.], side));
    let part = f.mesh.u32s("part");
    let mut by: std::collections::BTreeMap<u32, Vec<[u32; 3]>> = std::collections::BTreeMap::new();
    for (t, v) in f.mesh.tris().enumerate() {
        let j = v.map(&main);
        if j.iter().any(|j| own[*j] || arm[*j]) { continue }
        // Nothing further off than it and a leg are long comes to it.
        if v.iter().all(|v| len(sub(f.mesh.positions[*v as usize], at.t)) > far + 0.75) { continue }
        by.entry(part.map_or(0, |p| p[t])).or_default().push(v);
    }
    let inner: Vec<V3> = inner.iter().copied().filter(|p| p[2] < -0.05 && len(*p) > 0.07).collect();
    // What lay over it when it was made, a cloak, is not to be over it by a mistake.
    by.retain(|_, t| {
        let tree = Bvh::new(t.iter().map(|t| t.map(|v| f.mesh.positions[v as usize])).collect());
        inner.iter().filter(|p| deep(&tree, at.point(**p), out) > 0.012).count() * 4 <= inner.len()
    });
    let mut tris: Vec<[u32; 3]> = by.into_values().flatten().collect();
    if tris.is_empty() { return None }
    let tree = Bvh::new(tris.iter().map(|t| t.map(|v| f.mesh.positions[v as usize])).collect());
    let inner = inner.into_iter().map(|p| (p, deep(&tree, at.point(p), out))).filter(|p| p.1 < 0.012).collect();
    let mut on: Vec<u32> = tris.iter().flatten().copied().collect();
    on.sort_unstable();
    on.dedup();
    tris.iter_mut().flatten().for_each(|v| *v = on.binary_search(v).unwrap_or(0) as u32);
    Some(Thing { joint, base, rest: at, out, inner, all: some(&pts.into_iter().filter(|p| len(*p) > 0.07).collect::<Vec<_>>(), EVERY), quick: (PULL * depth / turns).min(220.), tris, pts: on })
}

/// How it is at a moment: turned, turning, and off its belt.
#[derive(Clone, Copy)]
struct Now { r: Q, w: V3, off: f32 }

impl Thing {
    fn frames(&self, f: &Figure, c: &Clip) -> Vec<Trs> {
        let n = c.frames.len();
        let round = c.round_again() && n > 4;
        let body: Vec<(Trs, Bvh)> = {
            let first = f.points(&c.frames[0], &self.pts);
            let tree = Bvh::new(self.tris.iter().map(|t| t.map(|v| first[v as usize])).collect());
            c.frames.par_iter().map(|p| {
                let (at, mut tree) = (f.points(p, &self.pts), tree.clone());
                tree.moved(|t| self.tris[t].map(|v| at[v as usize]));
                (globals(&f.joints, p)[self.base], tree)
            }).collect()
        };
        let own = f.joints[self.joint].rest;
        let hangs: Vec<Trs> = body.iter().map(|b| b.0.then(&own)).collect();
        // How what it hangs from gathers speed, evened out: keys are not that exact.
        let at = |v: &[V3], i: i64| if round { v[i.rem_euclid(n as i64 - 1) as usize] } else { v[i.clamp(0, n as i64 - 1) as usize] };
        // One whose root goes on in a round goes on past its end.
        let gone = if round { sub(hangs[n - 1].t, hangs[0].t) } else { [0.; 3] };
        let mut way: Vec<V3> = hangs.iter().enumerate().map(|(i, h)| sub(h.t, mul(gone, i as f32 / (n - 1).max(1) as f32))).collect();
        for _ in 0..2 { way = (0..n as i64).map(|i| mul(add(add(at(&way, i - 1), at(&way, i + 1)), mul(at(&way, i), 2.)), 0.25)).collect() }
        let pull: Vec<V3> = (0..n as i64).map(|i| {
            let a = mul(sub(add(at(&way, i - 1), at(&way, i + 1)), mul(at(&way, i), 2.)), c.fps * c.fps);
            let a = mul(a, (18. / len(a).max(1e-6)).min(1.));
            sub([0., 0., -PULL], a)
        }).collect();
        let tops: Vec<Bvh> = c.stage.things.iter().map(|t| Bvh::of(&t.mesh)).collect();
        const STEPS: usize = 8;
        let h = 1. / (c.fps * STEPS as f32);
        let mut now = Now { r: hangs[0].r, w: [0.; 3], off: 0. };
        // It hangs as it would before anything begins.
        for _ in 0..(1.5 / h) as usize { self.step(&mut now, [&hangs[0]; 2], [&body[0]; 2], 0., [0., 0., -PULL], [0.; 3], h, 2.5, c, &tops) }
        let laps = if round { (3.5 / c.length().max(0.1)).ceil().max(2.) as usize } else { 1 };
        let mut out = vec![now; n];
        for lap in 0..laps {
            if lap + 1 == laps { out[0] = now }
            for i in 1..n {
                let (a, b) = (&hangs[i - 1], &hangs[i]);
                let spun = { let q = norm(qmul(b.r, inv(a.r))); let s = if q[3] < 0. { -1. } else { 1. }; mul([q[0], q[1], q[2]], 2. * s * c.fps) };
                for k in 1..=STEPS {
                    let u = k as f32 / STEPS as f32;
                    let g = add(mul(pull[i - 1], 1. - u), mul(pull[i], u));
                    self.step(&mut now, [a, b], [&body[i - 1], &body[i]], u, g, spun, h, 1., c, &tops);
                }
                if lap + 1 == laps { out[i] = now }
            }
        }
        // Where a round meets itself again what is left between its ends goes over all of it.
        if round {
            let by = norm(qmul(out[0].r, inv(out[n - 1].r)));
            let off = out[0].off - out[n - 1].off;
            for (i, o) in out.iter_mut().enumerate() {
                let u = i as f32 / (n - 1) as f32;
                o.r = norm(qmul(slerp(STILL, by, u), o.r));
                o.off += off * u;
            }
            // That has turned it back into the coat where it only just lay clear of it. Both ends are one pose, and stay so.
            out.par_iter_mut().enumerate().for_each(|(i, o)| self.clear(o, [&hangs[i]; 2], [&body[i]; 2], 1., h, c, &tops));
        }
        (0..n).map(|i| {
            let (b, o) = (&body[i].0, &out[i]);
            let t = Trs { t: add(hangs[i].t, mul(self.way(&hangs[i]), o.off)), r: o.r, ..hangs[i] };
            Trs { s: own.s, ..t.from(b) }
        }).collect()
    }

    /// Away from the body, as that stands now.
    fn way(&self, hang: &Trs) -> V3 { turn(norm(qmul(hang.r, inv(self.rest.r))), self.out) }

    #[allow(clippy::too_many_arguments)]
    fn step(&self, now: &mut Now, hangs: [&Trs; 2], body: [&(Trs, Bvh); 2], u: f32, pull: V3, spun: V3, h: f32, thick: f32, c: &Clip, tops: &[Bvh]) {
        let hang = hangs[0].mix(hangs[1], u);
        let as_made = |r: Q| norm(qmul(r, inv(self.rest.r)));
        let (mine, belt) = (as_made(now.r), as_made(hang.r));
        let down = turn(mine, [0., 0., -1.]);
        let quick = self.quick.sqrt();
        let mut gain = mul(cross(down, pull), self.quick / PULL);
        // Its strap turns it round with the belt, looser than a hand would.
        let up = mul(down, -1.);
        let (a, b) = (flat(turn(mine, self.out), up), flat(turn(belt, self.out), up));
        if len(a) > 0.1 && len(b) > 0.1 { gain = add(gain, mul(up, dot(cross(unit(a), unit(b)), up).atan2(dot(unit(a), unit(b))) * 90.)) }
        // It rubs on what it lies on, which goes with the belt.
        let slows = 2. * 0.32 * quick * thick;
        gain = sub(gain, mul(sub(now.w, mul(spun, 0.55)), slows));
        let turns = dot(now.w, up);
        gain = sub(gain, mul(up, (turns - dot(spun, up)) * 7.));
        now.w = add(now.w, mul(gain, h));
        now.w = mul(now.w, (14. / len(now.w).max(1e-6)).min(1.));
        now.r = turned(now.r, mul(now.w, h));
        now.off = (now.off - 0.25 * h).max(0.);
        // As far as its strap lets it.
        let (down, held) = (turn(as_made(now.r), [0., 0., -1.]), turn(belt, [0., 0., -1.]));
        let past = dot(down, held).clamp(-1., 1.).acos() - MOST;
        if past > 0. {
            let about = unit(cross(down, held));
            now.r = turned(now.r, mul(about, past));
            now.w = sub(now.w, mul(about, dot(now.w, about).min(0.)));
        }
        self.clear(now, hangs, body, u, h, c, tops);
    }

    /// Turned out of all it is in.
    #[allow(clippy::too_many_arguments)]
    fn clear(&self, now: &mut Now, hangs: [&Trs; 2], body: [&(Trs, Bvh); 2], u: f32, h: f32, c: &Clip, tops: &[Bvh]) {
        let hang = hangs[0].mix(hangs[1], u);
        let out = self.way(&hang);
        // A place of now, as it lies to the body at either end of the step.
        let to: [Trs; 2] = std::array::from_fn(|k| hangs[k].then(&Trs::HERE.from(&hang)));
        let ways: [V3; 2] = std::array::from_fn(|k| self.way(hangs[k]));
        // Between a leg and the seat beside it each turns it back into the other, less every time: where it is out of both takes a few turns.
        // Where it never is, the strap gives: it goes off the leg, and the seat has the turning of it.
        let mut given = false;
        for turns in 0..16 {
            let from = add(hang.t, mul(out, now.off));
            let mut worst: Option<(f32, V3, V3)> = None;
            for (p, made) in self.inner.iter().filter(|_| !given) {
                let r = turn(now.r, *p);
                let q = add(from, r);
                let d = |k: usize| deep(&body[k].1, to[k].point(q), ways[k]);
                let d = if u >= 1. { d(1) } else { d(0) * (1. - u) + d(1) * u };
                if d <= 0. { continue }
                let d = d + GAP - made;
                if d > 1e-4 && worst.is_none_or(|w| d > w.0) { worst = Some((d, r, out)) }
            }
            for p in &self.all {
                let r = turn(now.r, *p);
                let Some(o) = c.stage.off(add(from, r), 0.02) else { continue };
                // It hangs from above, so up is the way out of what it is in: the nearest side of a bench is this one for its
                // middle and that one for its end, and it would stay in it between the two.
                let over = if o.of == 0 || o.far > 0. { None } else { tops[o.of - 1].ray(add(add(from, r), [0., 0., LIFT]), [0., 0., -1.], LIFT) };
                let (d, out) = over.map_or((GAP - o.far, o.out), |h| (GAP + LIFT - h.t, [0., 0., 1.]));
                if d > 1e-4 && worst.is_none_or(|w| d > w.0) { worst = Some((d, r, out)) }
            }
            let Some((d, r, n)) = worst else { break };
            let about = cross(r, n);
            let arm = len(about);
            let off_leg = n == out;
            let (about, by) = if off_leg && (arm < 0.05 || turns > 5 && now.off < GIVE) {
                if now.off >= GIVE { given = true; continue }
                now.off = (now.off + d).min(GIVE);
                continue;
            } else if !off_leg && arm < 0.3 * len(r) {
                // It stands on its end: it tips over the way it leans, or away from the body, as far as makes it so much shorter.
                let lean = if arm > 0.01 { about } else { cross(r, out) };
                (unit(lean), (2. * d / len(r).max(0.05)).sqrt().min(0.35))
            } else { (mul(about, 1. / arm), (d / arm).min(0.2)) };
            now.r = turned(now.r, mul(about, by));
            // It is carried along by what pushes it, and does not spring off.
            let goes = (by / h * 0.12).min(3.);
            let has = dot(now.w, about);
            if has < goes { now.w = add(now.w, mul(about, goes - has)) }
        }
    }
}

fn flat(v: V3, a: V3) -> V3 { sub(v, mul(a, dot(v, a))) }

fn turned(r: Q, by: V3) -> Q { let a = len(by); if a < 1e-9 { r } else { norm(qmul(axis(by, a), r)) } }

/// How all that hangs from a belt swings in every clip.
pub fn swung(f: &Figure) -> Swung {
    let rest = globals(&f.joints, &f.rest());
    let things: Vec<Thing> = f.hung.iter().filter_map(|h| thing(f, h, &rest)).collect();
    Swung(f.clips.par_iter().map(|c| {
        if c.frames.len() < 2 || c.physics.whole() || c.frames.iter().any(|p| p.len() != f.joints.len()) { return Vec::new() }
        things.par_iter().map(|t| (t.joint, t.frames(f, c))).collect()
    }).collect())
}
