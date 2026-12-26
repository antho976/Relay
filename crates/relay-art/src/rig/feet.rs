//! Feet on the ground: what of a foot touches it as the foot tips, so a planned step rolls over
//! its own sole whatever shape that is, and feet that slide or sink in a clip put right.

use super::math::{axis, inv, norm, qmul, turn, Trs};
use super::{globals, Clip, Figure};
use relay_mesh::math::{add, len, mul, sub, V3};

/// The points of a foot that may touch the floor, from its ankle at rest, in the model's axes.
pub struct Sole {
    /// Each point, and whether the toes carry it.
    points: Vec<(V3, bool)>,
    /// Where the toes' bone is from the ankle.
    toe: V3,
    /// The ankle's place at each degree of tip from `LOW`, over where a flat foot has it: rolled, never slid.
    rolled: Vec<[f32; 2]>,
    /// How far its shoe has it turned down already.
    pitch: f32,
}

const LOW: i32 = -50;
const HIGH: i32 = 70;

fn tip(degrees: f32) -> super::math::Q {
    axis([1., 0., 0.], degrees.to_radians())
}

/// [`Sole::worn`] for a foot turned down by `pitch` degrees.
fn worn(pitch: f32, t: f64) -> f64 {
    if pitch == 0. { return t }
    let p = pitch as f64;
    let up = (1. - p / 60.).max(0.25);
    // With its toes up, as one who lies has them, it is as it hangs.
    if t < 0. { t + (-t).min(24.) * (1. - (1. - p / 45.).max(0.2)) * (1. - ((-t - 40.) / 50.).clamp(0., 1.)) }
    else if t <= 70. { t * up } else { 70. * up + (t - 70.) / 80. * (150. - 0.75 * p - 70. * up) }
}

/// How a foot in one body's shoes is tipped when one in another's is tipped `t`, both told by how far they are turned down.
pub fn shod(t: f64, from: f32, to: f32) -> f64 {
    if from == to || t.abs() > 150. { return t }
    let (mut a, mut b) = (-150f64, 150f64);
    if from == 0. { a = t } else { for _ in 0..40 { let m = (a + b) / 2.; if worn(from, m) < t { a = m } else { b = m } } }
    worn(to, a)
}

impl Sole {
    pub fn new(f: &Figure, rest: &[Trs], foot: usize, toe: Option<usize>) -> Sole {
        let a = rest[foot].t;
        let of_toe = |j: usize| toe.is_some_and(|t| super::motion::under(f, j, t));
        let on: Vec<Option<bool>> = (0..f.joints.len()).map(|j| super::motion::under(f, j, foot).then(|| of_toe(j))).collect();
        let mut points: Vec<(V3, bool)> = f.skin.iter().zip(f.mesh.positions.iter()).filter(|(h, _)| h[0].1 > 0.5).filter_map(|(h, p)| Some((sub(*p, a), on[h[0].0 as usize]?))).collect();
        if points.is_empty() {
            // Bones alone: a heel, and the ball under the toes.
            points.push(([0., (a[2] * 0.5).min(0.05), -a[2]], false));
            points.push((toe.map_or([0., -a[2], -a[2]], |k| [rest[k].t[0] - a[0], rest[k].t[1] - a[1], -a[2]]), false));
        }
        let mut s = Sole { points, toe: toe.map_or([0.; 3], |k| sub(rest[k].t, a)), rolled: vec![[0.; 2]; (HIGH - LOW + 1) as usize], pitch: f.pitch };
        s.rolled[-LOW as usize][1] = -s.lowest(0., 0.).0[2];
        for way in [1, -1] {
            let mut at = 0;
            while at + way >= LOW && at + way <= HIGH {
                let [y, _] = s.rolled[(at - LOW) as usize];
                let next = at + way;
                // It turns about what touches: the skin there, or the toes' joint while they lie flat.
                let (_, i) = s.lowest(at as f32 + way as f32 * 0.5, 0.);
                let of = |d: i32| { let (p, toe) = s.points[i]; turn(tip(d as f32), if toe && way > 0 { s.toe } else { p }) };
                s.rolled[(next - LOW) as usize] = [y + of(at)[1] - of(next)[1], -s.lowest(next as f32, 0.).0[2]];
                at = next;
            }
        }
        s
    }

    /// The lowest point with the foot tipped `t` degrees, heel up above zero; from the ankle.
    /// The toes stay flat as the heel comes up, but for the share `with` of the tip.
    fn lowest(&self, t: f32, with: f32) -> (V3, usize) {
        let (q, k) = (tip(t), tip(if t > 0. { t * with } else { t }));
        let mut best = ([0., 0., f32::MAX], 0);
        for (i, (p, toe)) in self.points.iter().enumerate() {
            let w = if *toe { add(turn(q, self.toe), turn(k, sub(*p, self.toe))) } else { turn(q, *p) };
            if w[2] < best.0[2] {
                best = (w, i);
            }
        }
        best
    }

    /// Where it stands once its heel is up, from the ankle: the middle of what of its toes is on the floor then.
    pub fn stands(&self) -> V3 {
        let on: Vec<V3> = self.points.iter().filter(|p| p.1).map(|p| p.0).collect();
        let (low, k) = (on.iter().map(|p| p[2]).fold(f32::MAX, f32::min), len(self.toe) / 0.14);
        let on: Vec<V3> = on.into_iter().filter(|p| p[2] < low + 0.0015 * k).collect();
        if on.is_empty() { self.toe } else { mul(on.iter().fold([0.; 3], |a, p| add(a, *p)), 1. / on.len() as f32) }
    }

    pub fn pitch(&self) -> f32 { self.pitch }

    /// How far a foot is tipped that would be tipped so without a high heel. In one its ankle is turned
    /// down already: it comes down nearly flat, rises less over its ball, and hangs less from its shin.
    pub fn worn(&self, t: f64) -> f64 { worn(self.pitch, t) }

    /// Some of what a flat foot stands on, `n` a row along it, from its ankle's place on the floor.
    pub fn under(&self, n: usize) -> Vec<V3> {
        let low = self.points.iter().map(|(p, _)| p[2]).fold(f32::MAX, f32::min);
        let size = self.points.iter().map(|(p, _)| p[1]).fold(f32::MIN, f32::max) - self.points.iter().map(|(p, _)| p[1]).fold(f32::MAX, f32::min);
        let on: Vec<V3> = self.points.iter().map(|(p, _)| *p).filter(|p| p[2] < low + 0.06 * size.max(0.02)).collect();
        let (a, b) = on.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p[1]), b.max(p[1])));
        let mut out = Vec::new();
        for i in 0..n {
            let y = a + (b - a) * (i as f32 + 0.5) / n as f32;
            let row = on.iter().filter(|p| (p[1] - y).abs() <= (b - a) / n as f32);
            let (l, h) = row.fold((f32::MAX, f32::MIN), |(l, h), p| (l.min(p[0]), h.max(p[0])));
            if l <= h { out.extend([[l * 0.9, y, 0.], [(l + h) / 2., y, 0.], [h * 0.9, y, 0.]]) }
        }
        out
    }

    /// The rim of what it stands on, from the ankle, and whether the toes carry each point of it.
    pub fn rim(&self) -> Vec<(V3, bool)> {
        let mut out: Vec<(V3, bool)> = Vec::new();
        for i in 0..16 {
            let way = i as f32 / 16. * std::f32::consts::TAU;
            // Low down and far out: a point of the edge of the sole.
            let far = |p: &V3| p[0] * way.cos() + p[1] * way.sin() - 1.5 * p[2];
            if let Some(p) = self.points.iter().max_by(|a, b| far(&a.0).total_cmp(&far(&b.0))).filter(|p| !out.contains(p)) { out.push(*p) }
        }
        out
    }

    /// Those points with the foot tipped so.
    pub fn tipped(&self, rim: &[(V3, bool)], t: f64, with: f64) -> Vec<V3> {
        let (q, k) = (tip(t as f32), tip(if t > 0. { t * with } else { t } as f32));
        rim.iter().map(|(p, toe)| if *toe { add(turn(q, self.toe), turn(k, sub(*p, self.toe))) } else { turn(q, *p) }).collect()
    }

    /// How high the ankle must be for nothing of the foot to be under the floor.
    pub fn clear(&self, t: f64, with: f64) -> f32 {
        -self.lowest(t as f32, with as f32).0[2]
    }

    /// Where the ankle is, back and up, of a foot tipped on the ground, from flat with its ankle at 0.
    pub fn roll(&self, t: f64) -> [f32; 2] {
        let x = (t as f32 - LOW as f32).clamp(0., (HIGH - LOW) as f32);
        let i = (x.floor() as usize).min(self.rolled.len() - 2);
        let (a, b) = (self.rolled[i], self.rolled[i + 1]);
        std::array::from_fn(|k| a[k] + (b[k] - a[k]) * (x - i as f32))
    }
}

/// When a foot stands, in frames, both ends in: what [`super::motion::stands`] finds.
pub struct Stand {
    pub foot: usize,
    pub runs: Vec<(usize, usize)>,
    /// How high its sole should be each frame between them; as it is when empty.
    pub high: Vec<f32>,
}

/// Feet that stand held to the ground: rolled over what of them touches it and never slid, their
/// soles on the floor and never under it. The ground goes by at `way` metres a second and turns
/// round the root by its third number, in radians a second. Between
/// two stands a foot is led from where one ends to where the next begins, and the body comes down
/// where a leg would not reach.
pub fn hold(f: &Figure, c: &mut Clip, stands: &[Stand], way: [f32; 3]) {
    // Twice: a leg solved again bends the skin of its ankle a little otherwise.
    hold_once(f, c, stands, way);
    hold_once(f, c, stands, way);
}

fn hold_once(f: &Figure, c: &mut Clip, stands: &[Stand], way: [f32; 3]) {
    let n = c.frames.len();
    if n < 2 {
        return;
    }
    let rest = globals(&f.joints, &f.rest());
    // A loop's last frame is its first: a stand may go through it.
    let round = c.looped;
    let mut feet: Vec<([usize; 3], Vec<V3>)> = Vec::new();
    for Stand { foot, runs, high } in stands {
        let Some((up, mid)) = super::act::limb(f, *foot) else { continue };
        let sole = super::motion::Skin::of(f, *foot, &rest, 600);
        let globe: Vec<Vec<Trs>> = c.frames.iter().map(|p| globals(&f.joints, p)).collect();
        let at: Vec<Vec<V3>> = c.frames.iter().map(|p| sole.at(f, p)).collect();
        let low: Vec<f32> = at.iter().map(|s: &Vec<V3>| s.iter().map(|p| p[2]).fold(f32::MAX, f32::min)).collect();
        let tall = |i: usize| high.get(i).copied().unwrap_or(low[i]);
        let mut runs = runs.clone();
        // A sole hardly off the floor just before or after stands too, however fast it lands.
        for (a, b) in runs.iter_mut().filter(|_| !high.is_empty()) {
            while *a > 0 && tall(*a - 1) < 0.008 { *a -= 1 }
            while *b + 1 < n && tall(*b + 1) < 0.008 { *b += 1 }
        }
        runs.dedup_by(|b, a| b.0 <= a.1 && { a.1 = a.1.max(b.1); true });
        if let (true, true, Some(&(0, b)), Some(&(a, e))) = (round, runs.len() > 1, runs.first(), runs.last()) {
            if e == n - 1 {
                runs.pop();
                runs[0] = (a, b + n - 1);
            }
        }
        let i_of = |i: usize| if i < n { i } else { i - (n - 1) };
        let mut by: Vec<Option<[f32; 2]>> = vec![None; n];
        let mut ends: Vec<(usize, usize, [f32; 2], [f32; 2])> = Vec::new();
        for &(a, b) in &runs {
            let mut off = vec![[0f32; 2]];
            for i in a..b {
                let k = if i_of(i) + 1 < n { i_of(i) } else { 0 };
                let (p, q) = (&at[k], &at[k + 1]);
                let k = (0..p.len()).min_by(|x, y| (p[*x][2] + q[*x][2]).total_cmp(&(p[*y][2] + q[*y][2]))).unwrap_or(0);
                let last = off[off.len() - 1];
                let round = [-p[k][1] * way[2], p[k][0] * way[2]];
                off.push(std::array::from_fn(|x| last[x] + p[k][x] + (way[x] + round[x]) / c.fps - q[k][x]));
            }
            // As little moved as can be, over the whole stand.
            let mean: [f32; 2] = std::array::from_fn(|k| off.iter().map(|o| o[k]).sum::<f32>() / off.len() as f32);
            for (i, o) in (a..=b).zip(&mut off) {
                *o = [o[0] - mean[0], o[1] - mean[1]];
                by[i_of(i)] = Some(*o);
                if round && i_of(i) == 0 { by[n - 1] = Some(*o) }
                if round && i_of(i) == n - 1 { by[0] = Some(*o) }
            }
            ends.push((a, b, off[0], off[off.len() - 1]));
        }
        let to = (0..n).map(|i| {
            let (d, z) = match by[i] {
                Some(d) => (d, -low[i]),
                None => {
                    // The stands before and after, round the loop: how far off, and how much moved.
                    let turns = n - 1;
                    let gap = |from: usize, to: usize| if to >= from { Some(to - from) } else { round.then(|| to + turns - from) };
                    let before = ends.iter().filter_map(|e| Some((gap(i_of(e.1), i)?, e.3, i_of(e.1)))).min_by_key(|e| e.0);
                    let after = ends.iter().filter_map(|e| Some((gap(i, i_of(e.0))?, e.2, i_of(e.0)))).min_by_key(|e| e.0);
                    let ease = |x: f32| x * x * (3. - 2. * x);
                    let d = match (before, after) {
                        (Some(p), Some(q)) => { let x = ease(p.0 as f32 / (p.0 + q.0).max(1) as f32); std::array::from_fn(|k| p.1[k] + (q.1[k] - p.1[k]) * x) }
                        (Some(p), None) | (None, Some(p)) => p.1,
                        (None, None) => [0.; 2],
                    };
                    if high.is_empty() {
                        // As the clip has it, but for what its stands were put up or down by, let go within a tenth of a second.
                        let part = |e: &(usize, [f32; 2], usize)| -low[e.2] * (1. - ease((e.0 as f32 / (c.fps * 0.1)).min(1.)));
                        let z = before.iter().chain(&after).map(part).sum::<f32>().max(-low[i]);
                        return add(globe[i][*foot].t, [d[0], d[1], z]);
                    }
                    // As high over the floor as it should be, less what its stands were put down by, let go within a tenth of a second:
                    // it leaves the floor as fast as it does there, and is not dragged off it.
                    let part = |e: &(usize, [f32; 2], usize)| tall(e.2) * (1. - ease((e.0 as f32 / (c.fps * 0.1)).min(1.)));
                    (d, (tall(i) - before.iter().chain(&after).map(part).sum::<f32>()).max(0.) - low[i])
                }
            };
            add(globe[i][*foot].t, [d[0], d[1], z])
        }).collect();
        feet.push(([up, mid, *foot], to));
    }
    settle(f, c, &feet);
}

/// Limbs' ends put where they should be each frame, the body lowered smoothly by what they lack.
fn settle(f: &Figure, c: &mut Clip, feet: &[([usize; 3], Vec<V3>)]) {
    let n = c.frames.len();
    let short: Vec<f32> = c.frames.iter().enumerate().map(|(i, p)| {
        let g = globals(&f.joints, p);
        feet.iter().map(|([up, mid, end], to)| {
            // A little bent, or about as straight as the clip has it: a knee shows a millimetre there.
            let long = len(sub(g[*mid].t, g[*up].t)) + len(sub(g[*end].t, g[*mid].t));
            let far = (len(sub(g[*end].t, g[*up].t)) + long * 0.003).clamp(long * 0.995, long * 0.9995);
            let d = sub(g[*up].t, to[i]);
            // A foot further off than the leg is long is not reached by going down.
            d[2] - (far * far - (d[0] * d[0] + d[1] * d[1]).min(far * far * 0.75)).sqrt()
        }).fold(0f32, f32::max)
    }).collect();
    let body = f.joints.iter().position(|j| super::moved::plain(&j.name) == "pelvis");
    if let (Some(b), true) = (body, short.iter().any(|s| *s > 1e-4)) {
        let get = |v: &[f32], i: i64| if c.looped { v[i.rem_euclid(n as i64 - 1) as usize] } else { v[i.clamp(0, n as i64 - 1) as usize] };
        let w = ((c.fps * 0.1).round() as i64).max(1);
        let most: Vec<f32> = (0..n as i64).map(|i| (-w..=w).map(|k| get(&short, i + k)).fold(0., f32::max)).collect();
        for (i, p) in c.frames.iter_mut().enumerate() {
            let down = (-w..=w).map(|k| get(&most, i as i64 + k)).sum::<f32>() / (2 * w + 1) as f32;
            let g = globals(&f.joints, p);
            let to = Trs { t: add(g[b].t, [0., 0., -down]), ..g[b] };
            p[b].t = f.joints[b].parent.map_or(to, |p| to.from(&g[p])).t;
        }
    }
    for (i, p) in c.frames.iter_mut().enumerate() {
        for (limb, to) in feet {
            super::act::bend(f, p, *limb, to[i], None, 1., 0.);
        }
    }
}

/// Unreal's helper bones put where the hands and feet they stand for are.
pub fn helpers(f: &Figure, c: &mut Clip) {
    let own: Vec<(usize, usize)> = f.joints.iter().enumerate().filter_map(|(i, j)| Some((i, f.joint(j.name.strip_prefix("ik_")?)?))).filter(|(i, k)| i != k).collect();
    let rest = globals(&f.joints, &f.rest());
    for p in c.frames.iter_mut().filter(|_| !own.is_empty()) {
        for &(i, k) in &own {
            let g = globals(&f.joints, p);
            // Turned as the bone is turned, from its own rest.
            let to = Trs { t: g[k].t, r: norm(qmul(qmul(g[k].r, inv(rest[k].r)), rest[i].r)), s: [1.; 3] };
            p[i] = f.joints[i].parent.map_or(to, |u| to.from(&g[u]));
        }
    }
}

/// A way through a clip without its sway: each place the middle of those `wide` frames either
/// side, the way going on past its ends as it came, so they stay where they are.
pub fn eased(v: &[V3], wide: usize) -> Vec<V3> {
    let n = v.len() as i64;
    let at = |i: i64| -> V3 {
        let k = i.clamp(0, n - 1);
        // Past an end, as far beyond it as the same way back is before it.
        let back = v[(2 * k - i).clamp(0, n - 1) as usize];
        if k == i { v[i as usize] } else { sub(add(v[k as usize], v[k as usize]), back) }
    };
    let w = wide as i64;
    (0..n).map(|i| (-w..=w).fold([0.; 3], |s, k| add(s, at(i + k))).map(|x| x / (2 * w + 1) as f32)).collect()
}
