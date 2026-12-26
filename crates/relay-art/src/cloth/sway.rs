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
    /// The point of the wall each hangs over, none for what hangs over nothing: where that goes into a fold of the body, the lap of one
    /// who sits, the cloth is let go to come out of it.
    pub over: &'a [Option<u32>],
    /// How fast it is drawn back there, a second; 0 for what hangs by itself.
    pub back: f64,
    /// How it springs back there, a second squared; for hair, which was made as it hangs and has no other weight.
    pub spring: f64,
    /// How near each point's middle comes to what it lies on.
    pub gap: &'a [f64],
    pub wall: &'a [[u32; 3]],
    /// What stands round it and does not move, by its triangles' corners: a seat. It gives way to the body, as what sits there does.
    pub stands: &'a [[[f32; 3]; 3]],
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
    /// The way the wall looks at the triangle's corners, at the start of the moment and at its end:
    /// once it is asked for, which it is not of most that is near and never touches.
    up: Option<[[[f32; 3]; 3]; 2]>,
}

/// Which triangles of a wall meet at each of its points, to know which way it looks there: asked for
/// only where cloth is near.
struct Round<'a> {
    tris: &'a [[u32; 3]],
    from: Vec<u32>,
    of: Vec<u32>,
}

impl Round<'_> {
    fn new(tris: &[[u32; 3]], points: usize) -> Round<'_> {
        let mut from = vec![0u32; points + 1];
        tris.iter().flatten().for_each(|v| from[*v as usize + 1] += 1);
        (0..points).for_each(|i| from[i + 1] += from[i]);
        let mut at = from.clone();
        let mut of = vec![0; tris.len() * 3];
        for (t, v) in tris.iter().enumerate().flat_map(|(t, c)| c.iter().map(move |v| (t, *v as usize))) {
            of[at[v] as usize] = t as u32;
            at[v] += 1;
        }
        Round { tris, from, of }
    }

    /// The way the wall `at` looks at the corners of its triangle `t`.
    fn up(&self, at: &[[f32; 3]], t: u32) -> [[f32; 3]; 3] {
        self.tris[t as usize].map(|v| {
            let v = v as usize;
            narrow(unit(self.of[self.from[v] as usize..self.from[v + 1] as usize].iter().fold([0.; 3], |s, t| {
                let [a, b, c] = self.tris[*t as usize].map(|v| wide(at[v as usize]));
                add(s, cross(sub(b, a), sub(c, a)))
            })))
        })
    }
}

pub const REACH: f32 = 0.14;
/// How near one part of the cloth comes to another, and how far apart its points are taken to be.
const SELF: f64 = 0.007;
const EACH: f64 = 0.03;
const LAST: f64 = 0.05;
/// How near cloth comes to what stands there.
const SEAT: f64 = 0.004;
/// How near what is shown is looked at.
const CLEAR: f32 = 0.05;
/// A fold of a body is this deep at the most: past it what a way out of the skin meets is another limb.
const FOLD: f32 = 0.09;
/// And one part of a body goes this far into another.
const BURIED: f32 = 0.25;
/// A fold no deeper than the first, along the skin, is a crease; from the second on it is a lap.
const LAP: [f64; 2] = [0.06, 0.09];
/// Fewer points than this are looked at on one thread: to wake another takes longer.
const ALONE: usize = 1024;
/// How far past its own gap a point may be from the face it is near and still be pushed by it.
const NEAR: f64 = 0.03;
/// The furthest a push out of a limb may send cloth on its way, a step: no faster than limbs themselves go.
const KICK: f64 = 0.002;
/// From so far outside to inside, both together, no point of a line comes in one moment.
const LEAP: f64 = 0.03;
/// How much more easily a length is pushed together than pulled: cloth folds finer than its points show.
const SOFT: f64 = 300.;

/// Lets the cloth `x` go through the moments, and gives where it is at each. Faster than this it
/// does not go: 15 metres a second.
pub fn sway(l: &Loose, x: &mut [V], v: &mut [V], moments: &[&Moment]) -> Vec<Vec<V>> {
    let b = l.body;
    let n = x.len();
    let dt = 1. / (l.rate * l.steps as f64);
    // A line of hair, a strap: a few points far apart, that go round a jaw's corner into it between two moments.
    let line = b.tris.is_empty();
    // Which of the body's skin is in the body itself at each moment, and how much further each point may go for it.
    let within: Vec<Vec<bool>> = if l.care && !line { inside(l, moments) } else { Vec::new() };
    let more: Vec<Vec<f64>> = within.par_iter().zip(moments).map(|(b, m)| let_go(l, b, &m.wall)).collect();
    let may = |k: usize| -> Vec<f64> { l.free.iter().enumerate().map(|(i, f)| f + more.get(k).map_or(0., |m| m[i])).collect() };
    let ever: Vec<bool> = (0..n).map(|i| l.free[i] > 0. || more.iter().any(|m| m[i] > 0.)).collect();
    let mut w: Vec<f64> = (0..n).map(|i| if l.free[i] <= 0. { 0. } else { 1. / b.mass[i] }).collect();
    let tie_a: Vec<f64> = b.ties.iter().map(|t| 1. / (t.k * dt * dt)).collect();
    let bend_a: Vec<f64> = b.bends.iter().map(|t| 1. / (t.k * dt * dt)).collect();
    let bends = |w: &[f64]| -> Vec<f64> { b.bends.iter().map(|t| (0..4).map(|k| t.w[k] * t.w[k] * w[t.v[k] as usize]).sum()).collect() };
    let mut bend_w = bends(&w);
    // How much each edge is folded as it lies, the way its two triangles face.
    let up = |x: &[V], v: &[u32; 4]| { let p = v.map(|v| x[v as usize]); unit(add(cross(sub(p[1], p[0]), sub(p[2], p[0])), cross(sub(p[0], p[1]), sub(p[3], p[1])))) };
    let bent = |x: &[V], e: &Bend| (0..4).fold([0.; 3], |c, k| add(c, mul(x[e.v[k] as usize], e.w[k])));
    let folds: Vec<f64> = b.bends.iter().map(|e| dot(bent(&b.at, e), up(&b.at, &e.v))).collect();
    let held: Vec<usize> = (0..n).filter(|i| w[*i] == 0.).collect();
    let mut out = Vec::with_capacity(moments.len());
    let mut was = x.to_vec();
    let mut last: Vec<Option<u32>> = vec![None; n];
    let Some(first) = moments.first() else { return out };
    // One tree over the wall, which goes along with it: a moment's end is the next one's start.
    let mut wall = Bvh::new(l.wall.iter().map(|t| t.map(|v| first.wall[v as usize])).collect());
    let round = Round::new(l.wall, first.wall.len());
    // With all of its skin, to tell which of that is in the body itself as it sits.
    let mut skin = (l.care && !line).then(|| wall.clone());
    if let Some(skin) = &skin { bared(&mut wall, skin, l.wall, &within[0]) }
    // Its own layers keep their sides, as it folds between two legs or is blown against itself. Only what is free of it: a sleeve
    // goes where its arm does, through a coat's skirt as the hand in it.
    let loose: Vec<usize> = (0..n).filter(|i| ever[*i]).collect();
    let folded: Vec<[u32; 3]> = b.tris.iter().filter(|t| t.iter().all(|v| ever[*v as usize])).map(|t| t.map(|v| loose.partition_point(|i| *i < v as usize) as u32)).collect();
    let mut lies: Vec<V> = loose.iter().map(|i| x[*i]).collect();
    let mut own = (!folded.is_empty()).then(|| super::untangle::Kept::new(&lies, folded, SELF, EACH));
    // What stands there is looked at by itself: cloth between a seat and who sits on it is near both, and of the two together a point
    // would be pushed off the one, then the other, and through.
    let corners: Vec<[u32; 3]> = (0..l.stands.len() as u32).map(|t| [t * 3, t * 3 + 1, t * 3 + 2]).collect();
    let stands: Vec<[f32; 3]> = l.stands.iter().flatten().copied().collect();
    let (seat, seat_round) = (Bvh::new(l.stands.to_vec()), Round::new(&corners, stands.len()));
    let mut pressed: Vec<V> = vec![[0.; 3]; n];
    // What each point is near as a moment starts, which is as the one before it ended.
    let mut near = look(l, &may(0), x, &wall, &round, &first.wall, &[]);
    out.push(settled(l, x, &near));
    for (k, pair) in moments.windows(2).enumerate() {
        let (from, to) = (pair[0], pair[1]);
        let free = [may(k), may(k + 1)];
        if !more.is_empty() {
            w = (0..n).map(|i| if free[0][i] <= 0. && free[1][i] <= 0. { 0. } else { 1. / b.mass[i] }).collect();
            bend_w = bends(&w);
        }
        // What each point is near, for the whole of this moment: it then goes along with that.
        let tree = &wall;
        let mut touches: Vec<Touch> = near.iter().flatten().map(|n| n.0).collect();
        // Half way along each thread the same; not of a line, whose few points are so far apart that what is between them lies in a neck at rest.
        let mut mids: Vec<Touch> = if !l.care || line { Vec::new() } else { b.ties.par_iter().enumerate().with_min_len(ALONE).filter(|(_, t)| w[t.v[0] as usize] + w[t.v[1] as usize] > 0.).filter_map(|(i, t)| touch(tree, &round, &from.wall, i as u32, mul(add(x[t.v[0] as usize], x[t.v[1] as usize]), 0.5), REACH / 2., near[t.v[0] as usize].map(|n| n.0.t)).map(|n| n.0)).collect() };
        let mut seats: Vec<Touch> = if l.stands.is_empty() { Vec::new() } else { x.par_iter().enumerate().with_min_len(ALONE).filter(|(i, _)| w[*i] > 0.).filter_map(|(i, p)| touch(&seat, &seat_round, &stands, i as u32, *p, CLEAR, None)).map(|n| n.0).collect() };
        if l.care {
            // The side each point was last on: a limb that went past it is behind it, not in front.
            touches.iter_mut().for_each(|h| {
                let i = h.v as usize;
                let p = x[i];
                let side = |t: u32| { let [a, b, c] = tree.triangles()[t as usize].map(wide); let q = wide(relay_mesh::bvh::closest_on_tri(narrow(p), &tree.triangles()[t as usize])); (q, dot(sub(p, q), unit(cross(sub(b, a), sub(c, a)))), len(sub(p, q))) };
                let now = side(h.t);
                match last[i] {
                    // Beside a face, off its corner, a lock is under its plane and yet outside.
                    Some(t) if now.1 < -0.006 && !(line && h.way.is_some()) && tree.triangles()[t as usize][0][0].is_finite() => {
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
                    let hard = len(push);
                    // Air stops what is thrown at it; it does not throw it back faster than it came.
                    for i in [i, j, k] { v[i] = add(v[i], mul(push, w[i].min(0.5 * blow.abs() / hard.max(1e-30)))) }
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
                let most = free[0][i] + (free[1][i] - free[0][i]) * at;
                x[i] = add(stiff, if far > most { mul(d, most / far) } else { d });
            }
            if let Some(own) = own.as_mut().filter(|_| s % 2 == 0) {
                lies.iter_mut().zip(&loose).for_each(|(p, i)| *p = x[*i]);
                if own.hold(&mut lies) {
                    // Put there, not thrown there.
                    for (p, i) in lies.iter().zip(&loose) {
                        let d = sub(*p, x[*i]);
                        let far = len(d);
                        x[*i] = *p;
                        if far > KICK / 4. { was[*i] = add(was[*i], mul(d, 1. - KICK / 4. / far)) }
                    }
                }
            }
            // The way out at a touch as the wall turns: its corners' shares of the way it looks there.
            let looks = |h: &mut Touch, mix: &dyn Fn([f32; 3], [f32; 3]) -> V| {
                let [a, b] = *h.up.get_or_insert_with(|| [round.up(&from.wall, h.t), round.up(&to.wall, h.t)]);
                let part = |of: &dyn Fn(usize) -> V| (0..3).fold([0.; 3], |s, k| add(s, mul(of(k), h.by[k])));
                face(h, [part(&|k| wide(a[k])), part(&|k| mix(a[k], b[k]))])
            };
            // Off what stands there first: what lies on a body is never pushed into it by a seat.
            if !seats.is_empty() { pressed.fill([0.; 3]) }
            for h in &mut seats {
                let (i, [a, b, c]) = (h.v as usize, l.stands[h.t as usize].map(wide));
                let up = *h.up.get_or_insert_with(|| [seat_round.up(&stands, h.t); 2]);
                let n = face(h, [(0..3).fold([0.; 3], |s, k| add(s, mul(wide(up[0][k]), h.by[k]))); 2]);
                let d = sub(x[i], add(add(mul(a, h.by[0]), mul(b, h.by[1])), mul(c, h.by[2])));
                let deep = SEAT - dot(d, n);
                if deep <= 0. || len(d) > CLEAR as f64 { continue }
                pressed[i] = n;
                x[i] = add(x[i], mul(n, deep));
                let slide = sub(x[i], was[i]);
                let slide = sub(slide, mul(n, dot(slide, n)));
                let far = len(slide);
                if far > 1e-12 { x[i] = sub(x[i], mul(slide, (0.6 * deep / far).min(1.))) }
            }
            for h in &mut mids {
                let ([p, q], t, by) = (b.ties[h.v as usize].v.map(|v| v as usize), l.wall[h.t as usize], h.by);
                let part = |of: &dyn Fn(usize) -> V| (0..3).fold([0.; 3], |s, k| add(s, mul(of(t[k] as usize), by[k])));
                let d = sub(mul(add(x[p], x[q]), 0.5), part(&|v| mix(from.wall[v], to.wall[v])));
                if len(d) > NEAR { continue }
                let n = looks(h, &mix);
                let deep = l.gap[p].min(l.gap[q]) - dot(d, n);
                if deep > 0. {
                    let by = mul(n, deep * 0.8);
                    let still = mul(n, (deep * 0.8 - KICK).max(0.));
                    for i in [p, q] { if w[i] > 0. { (x[i], was[i]) = (add(x[i], by), add(was[i], still)) } }
                }
            }
            for h in &mut touches {
                let (i, t, by) = (h.v as usize, l.wall[h.t as usize], h.by);
                let part = |of: &dyn Fn(usize) -> V| (0..3).fold([0.; 3], |s, k| add(s, mul(of(t[k] as usize), by[k])));
                let q = part(&|v| mix(from.wall[v], to.wall[v]));
                // A face is a wall only near it: a hem 14 cm under a hip is under the plane of a face
                // there that looks up and back, and would be thrown up through the air by it. So is the hem of
                // a dress by a heel that comes up beside it: reached for from 12 cm, all the skirt wound itself round it.
                let near = len(sub(x[i], q));
                if near > (l.gap[i] + NEAR).max(if l.floor.is_some() { 0.05 } else { 0. }) { continue }
                let n = looks(h, &mix);
                let deep = l.gap[i] - dot(sub(x[i], q), n);
                // Between a knee and the floor it is held fast: pushed out by both it would creep up the leg.
                if let Some(z) = l.floor.filter(|z| deep > 0. && n[2] < -0.3 && q[2] < z + l.gap[i] + 0.012 && near < 0.05) {
                    let went = mul(part(&|v| sub(wide(to.wall[v]), wide(from.wall[v]))), 1. / l.steps as f64);
                    x[i] = [was[i][0] + went[0], was[i][1] + went[1], z + 0.004];
                    continue;
                }
                if deep > 0. && near <= l.gap[i] + NEAR {
                    let went = mul(part(&|v| sub(wide(to.wall[v]), wide(from.wall[v]))), 1. / l.steps as f64);
                    let thrown = sub(x[i], was[i]);
                    x[i] = add(x[i], mul(n, deep));
                    // Brought out from deep in a limb it is put there, not thrown there.
                    if line { was[i] = add(was[i], unthrown(thrown, went, n, deep)) } else if l.care && deep > KICK { was[i] = add(was[i], mul(n, deep - KICK)) }
                    // What rubs goes along with what it rubs on, as much as the push is hard.
                    let d = sub(sub(x[i], was[i]), went);
                    let slide = sub(d, mul(n, dot(d, n)));
                    let far = len(slide);
                    // What is pressed between it and a seat is held fast.
                    let rub = if dot(pressed[i], n) < -0.3 { 1. } else { (0.35 * deep / far).min(1.) };
                    if far > 1e-12 { x[i] = sub(x[i], mul(slide, rub)) }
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
        // What went through itself all the same, pinched between two legs, is taken apart again.
        if let Some(own) = own.as_mut() {
            lies.iter_mut().zip(&loose).for_each(|(p, i)| *p = x[*i]);
            if own.part(&mut lies, 1) { lies.iter().zip(&loose).for_each(|(p, i)| x[*i] = *p) }
        }
        match &mut skin {
            Some(skin) => { skin.moved(|t| l.wall[t].map(|v| to.wall[v as usize])); bared(&mut wall, skin, l.wall, &within[k + 1]) }
            None => wall.moved(|t| l.wall[t].map(|v| to.wall[v as usize])),
        }
        near = look(l, &free[1], x, &wall, &round, &to.wall, &near);
        out.push(settled(l, x, &near));
    }
    out
}

/// Which way a wall pushes what touches it: straight off it for what is outside, as from a rim or a
/// corner, whose faces look elsewhere; that turns as the wall does. `up` is the wall's way there at
/// the start of the moment, and now.
fn face(h: &Touch, up: [V; 2]) -> V {
    unit(h.way.map_or(up[1], |way| add(way, sub(up[1], up[0]))))
}

/// How much of a push `deep` out of a wall along `n` is not to send a point on its way: all that would have it leave
/// faster than the wall itself goes there, or than it did. `moved`, `went`: how far it and the wall went in this step.
fn unthrown(moved: V, went: V, n: V, deep: f64) -> V {
    let was = dot(moved, n);
    mul(n, (was + deep - dot(went, n).max(was)).max(0.))
}

/// How far a point is off a wall whose nearest place to it is `q`, below zero inside, and the way out.
/// On an edge or a corner the side is told by all the faces that meet there: `up`, at the triangle's corners.
fn off(tree: &Bvh, up: &dyn Fn() -> [[f32; 3]; 3], h: &Touch, p: V, q: V) -> (f64, V) {
    let [a, b, c] = tree.triangles()[h.t as usize].map(wide);
    let round = || { let up = up(); unit((0..3).fold([0.; 3], |s, k| add(s, mul(wide(up[k]), h.by[k])))) };
    let n = if h.by.iter().all(|x| *x > 1e-3) { unit(cross(sub(b, a), sub(c, a))) } else { round() };
    let d = sub(p, q);
    let far = len(d);
    if far < 1e-9 { return (0., round()) }
    if dot(d, n) > 0. { (far, mul(d, 1. / far)) } else { (-far, mul(d, -1. / far)) }
}

/// The nearest place on a wall within `reach`. `hint` is a triangle likely to be near: nothing
/// further off than that one is looked at, and the answer is the same.
fn nearest(tree: &Bvh, p: [f32; 3], reach: f32, hint: Option<u32>) -> Option<(f32, [f32; 3], u32)> {
    let far = hint.map_or(reach, |t| relay_mesh::math::len(relay_mesh::math::sub(relay_mesh::bvh::closest_on_tri(p, &tree.triangles()[t as usize]), p)) * 1.0001 + 1e-6);
    tree.nearest(p, far.min(reach))
}

/// Where a body folds, a belly on the thighs of one who sits, its skin is inside of it: cloth there comes out where the body
/// ends, and is not held in the fold between two walls that each push it into the other.
fn out_of_fold(tree: &Bvh, q: [f32; 3], t: u32) -> Option<([f32; 3], u32)> {
    let way = |t: u32| { let [a, b, c] = tree.triangles()[t as usize].map(wide); unit(cross(sub(b, a), sub(c, a))) };
    let n = way(t);
    let hit = tree.ray(narrow(add(wide(q), mul(n, 0.0005))), narrow(n), FOLD)?;
    (dot(way(hit.tri), n) > 0.1).then(|| (narrow(add(wide(q), mul(n, 0.0005 + hit.t as f64))), hit.tri))
}

/// Which points of a body are inside of it: where a thigh comes up into a belly both have skin in the other. Out from
/// such a place the first there is to meet looks the same way.
fn buried(tree: &Bvh, round: &Round, at: &[[f32; 3]]) -> Vec<bool> {
    (0..at.len()).into_par_iter().with_min_len(256).map(|v| {
        let own = &round.of[round.from[v] as usize..round.from[v + 1] as usize];
        if own.is_empty() { return false }
        let way = |t: u32| { let [a, b, c] = tree.triangles()[t as usize].map(wide); cross(sub(b, a), sub(c, a)) };
        let n = unit(own.iter().fold([0.; 3], |s, t| add(s, way(*t))));
        tree.ray(narrow(add(wide(at[v]), mul(n, 0.001))), narrow(n), BURIED).is_some_and(|h| dot(way(h.tri), n) > 0.)
    }).collect()
}

/// The same at each moment.
fn inside(l: &Loose, moments: &[&Moment]) -> Vec<Vec<bool>> {
    let Some(first) = moments.first() else { return Vec::new() };
    let corners = |m: &Moment, t: usize| l.wall[t].map(|v| m.wall[v as usize]);
    let (tree, round) = (Bvh::new((0..l.wall.len()).map(|t| corners(first, t)).collect()), Round::new(l.wall, first.wall.len()));
    moments.par_chunks(32).flat_map_iter(|some| { let mut tree = tree.clone(); let round = &round; some.iter().map(move |m| { tree.moved(|t| corners(m, t)); buried(&tree, round, &m.wall) }).collect::<Vec<_>>() }).collect()
}

/// How much further than usual each point may go at a moment: as far as it is from the skin it hangs over along that to where it
/// comes out of the fold, and the cloth round it less and less.
fn let_go(l: &Loose, buried: &[bool], wall: &[[f32; 3]]) -> Vec<f64> {
    let mut more = vec![0f64; l.free.len()];
    if !buried.contains(&true) { return more }
    let mut deep: Vec<f64> = buried.iter().map(|b| if *b { f64::MAX } else { 0. }).collect();
    let sides: Vec<(usize, usize, f64)> = l.wall.iter().flat_map(|t| (0..3).map(|k| (t[k] as usize, t[(k + 1) % 3] as usize))).filter(|(a, b)| buried[*a] || buried[*b]).map(|(a, b)| (a, b, len(sub(wide(wall[a]), wide(wall[b]))))).collect();
    // Both ways through them by turns: a few times is enough.
    let least = |of: &mut [f64], (a, b, d): (usize, usize, f64)| { let (x, y) = (of[a].min(of[b] + d), of[b].min(of[a] + d)); let new = x < of[a] || y < of[b]; (of[a], of[b]) = (x, y); new };
    for _ in 0..24 {
        let a = sides.iter().fold(false, |any, s| least(&mut deep, *s) | any);
        if !(sides.iter().rev().fold(false, |any, s| least(&mut deep, *s) | any) || a) { break }
    }
    // Out of the crease of a leg that is lifted as it runs cloth finds its way by itself ([`out_of_fold`]): let go there with every step, a skirt
    // let the thigh through. Only a lap is so deep that what is held to it cannot.
    let far = |o: &Option<u32>| o.map(|o| deep[o as usize]).filter(|d| *d > 0. && *d < BURIED as f64 * 2.);
    let most = ((l.over.iter().filter_map(far).fold(0., f64::max) - LAP[0]) / (LAP[1] - LAP[0])).clamp(0., 1.);
    if most == 0. { return more }
    for (m, o) in more.iter_mut().zip(l.over) { if let Some(d) = far(o) { *m = (d + 0.01) * most } }
    for _ in 0..12 {
        let mut any = false;
        for t in &l.body.ties {
            let ([a, b], d) = (t.v.map(|v| v as usize), t.rest * 2.);
            if more[a] < more[b] - d { more[a] = more[b] - d; any = true }
            if more[b] < more[a] - d { more[b] = more[a] - d; any = true }
        }
        if !any { break }
    }
    more
}

/// The tree with only what of a wall is not buried in it: cloth never lies on the rest, and one held to it would be led in with it.
fn bared(tree: &mut Bvh, skin: &Bvh, tris: &[[u32; 3]], buried: &[bool]) { tree.moved(|t| if tris[t].iter().all(|v| buried[*v as usize]) { [[f32::NAN; 3]; 3] } else { skin.triangles()[t] }) }

/// A place on a wall's triangle by its corners' shares.
fn share(tree: &Bvh, v: u32, t: u32, q: V) -> Option<Touch> {
    let [a, b, c] = tree.triangles()[t as usize].map(wide);
    let whole = len(cross(sub(b, a), sub(c, a))).max(1e-14);
    Some(Touch { v, t, by: [len(cross(sub(b, q), sub(c, q))) / whole, len(cross(sub(c, q), sub(a, q))) / whole, len(cross(sub(a, q), sub(b, q))) / whole], way: None, up: None })
}

/// What a point is near on a wall, how far off it is (less than 0 inside) and the way out.
type Near = Option<(Touch, f64, V)>;

fn touch(tree: &Bvh, round: &Round, wall: &[[f32; 3]], v: u32, p: V, reach: f32, hint: Option<u32>) -> Near {
    let (far, q, t) = nearest(tree, narrow(p), reach, hint)?;
    let (q, t) = if far < CLEAR { out_of_fold(tree, q, t).unwrap_or((q, t)) } else { (q, t) };
    let h = share(tree, v, t, wide(q))?;
    let (d, way) = off(tree, &|| round.up(wall, t), &h, p, wide(q));
    Some((Touch { way: (d > 1e-4).then_some(way), ..h }, d, way))
}

/// Off the corner of a jaw or a collar's edge the faces that meet there may have a point in the air behind them, and one 34 mm off
/// was taken for one 34 mm in and drawn through the head. Nothing goes so far in one moment past what pushes it: it is still outside.
fn still_out((h, d, way): (Touch, f64, V), was: Option<f64>) -> (Touch, f64, V) {
    if d < 0. && was.is_some_and(|w| w > 0. && w - d > LEAP) { let way = mul(way, -1.); (Touch { way: Some(way), ..h }, -d, way) } else { (h, d, way) }
}

/// What each point that is free is near. `was`: what it was near a moment ago, which is not far from that.
fn look(l: &Loose, free: &[f64], x: &[V], tree: &Bvh, round: &Round, wall: &[[f32; 3]], was: &[Near]) -> Vec<Near> {
    x.par_iter().enumerate().with_min_len(ALONE).map(|(i, p)| {
        if free[i] <= 0. { return None }
        let was = was.get(i).copied().flatten();
        let n = touch(tree, round, wall, i as u32, *p, REACH, was.map(|n| n.0.t))?;
        Some(if l.body.tris.is_empty() { still_out(n, was.map(|n| n.1)) } else { n })
    }).collect()
}

/// The cloth as it is shown: clear of what it lies on at that moment.
fn settled(l: &Loose, x: &[V], near: &[Near]) -> Vec<V> {
    x.iter().zip(near).enumerate().map(|(i, (p, n))| match n {
        Some((_, far, way)) if far.abs() <= CLEAR as f64 && l.gap[i] > *far => add(*p, mul(*way, (l.gap[i] - far).min(0.04))),
        _ => *p,
    }).collect()
}

/// A wall that goes along with a clip, for cloth to be moved out of it frame after frame.
pub struct Wall<'a> {
    tree: Bvh,
    round: Round<'a>,
    at: &'a [[f32; 3]],
    /// Where each point that was cleared was when it was last looked at, how far off then, and what it was near.
    was: Vec<(V, f64, Option<u32>)>,
}

impl<'a> Wall<'a> {
    pub fn new(at: &'a [[f32; 3]], tris: &'a [[u32; 3]]) -> Wall<'a> {
        Wall { tree: Bvh::new(tris.iter().map(|t| t.map(|v| at[v as usize])).collect()), round: Round::new(tris, at.len()), at, was: Vec::new() }
    }

    pub fn goes(&mut self, at: &'a [[f32; 3]]) {
        self.tree.moved(|t| self.round.tris[t].map(|v| at[v as usize]));
        self.at = at;
        // What is known of how far off a point is was of the wall where it was.
        self.was.iter_mut().for_each(|w| w.1 = f64::MIN);
    }

    /// How far each point is from it, `most` at most.
    pub fn far(&self, p: [f32; 3], most: f32) -> Option<f32> {
        self.tree.nearest(p, most).map(|n| n.0)
    }

    /// How far off it points are, less than 0 inside; as far as it is looked at for one that is nowhere near.
    pub fn off(&self, x: &[V]) -> Vec<f64> {
        x.par_iter().enumerate().map(|(i, p)| touch(&self.tree, &self.round, self.at, i as u32, *p, CLEAR, None).map_or(CLEAR as f64, |n| n.1)).collect()
    }

    /// Whether a place is between two parts of it that close on it: the lap of one who sits and bends over.
    pub fn pinched(&self, p: [f32; 3]) -> bool {
        let Some((_, q, t)) = self.tree.nearest(p, CLEAR) else { return false };
        let [a, b, c] = self.tree.triangles()[t as usize].map(wide);
        let n = unit(cross(sub(b, a), sub(c, a)));
        self.tree.ray(narrow(add(wide(q), mul(n, 0.002))), narrow(n), FOLD / 2.).is_some()
    }

    /// Points moved out of it, `gap` clear of it; one with a gap below zero stays. The same points each time.
    pub fn clear(&mut self, x: &[V], gap: &(dyn Fn(usize) -> f64 + Sync)) -> Vec<V> {
        self.was.resize(x.len(), ([0.; 3], f64::MIN, None));
        let (tree, round, at) = (&self.tree, &self.round, self.at);
        x.par_iter().zip(&mut self.was).enumerate().with_min_len(if x.len() > ALONE { ALONE / 4 } else { ALONE }).map(|(i, (p, was))| {
            let gap = gap(i);
            // As far off as it was, less how far it went since, at the least.
            if gap < 0. || was.1 > gap && was.1 - len(sub(*p, was.0)) > gap { return *p }
            let n = touch(tree, round, at, i as u32, *p, CLEAR, was.2);
            *was = (*p, n.map_or(CLEAR as f64, |n| n.1), n.map(|n| n.0.t));
            match n { Some((_, far, way)) if gap > far => add(*p, mul(way, (gap - far).min(0.04))), _ => *p }
        }).collect()
    }
}
