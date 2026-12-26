//! A pose changed as little as may be until what is asked of its skin holds: a knee on the floor,
//! a palm flat on an altar, nothing under either. The whole body gives way together, each joint
//! as readily as a body's own does: hips and back first, knees and elbows about their hinges, and
//! no bone longer or shorter. Found by least squares, a frame at a time, each frame then held to
//! the ones round it.

use super::helpers::Driven;
use super::math::{axis, inv, norm, qmul, turn, Trs, Q, STILL};
use super::moved::plain;
use super::parts::{Kind, Part};
use super::stage::Stage;
use super::{globals, Figure};
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, Xf, V3};

/// A joint that gives: about up to three axes, each one number of the search.
struct Give {
    joint: usize,
    /// In the space of the bone it hangs on.
    axes: Vec<V3>,
    /// Where its numbers begin.
    from: usize,
    /// How far it goes from rest about each.
    ends: Vec<[f32; 2]>,
}

/// The joints of a body and what they give.
pub struct Joints<'a> {
    f: &'a Figure,
    pub pelvis: usize,
    gives: Vec<Give>,
    pub n: usize,
    /// For each bone, the joints that move it and how much of their turn it has.
    lead: Vec<Vec<(usize, f32)>>,
    rest_moves: Vec<Xf>,
    rest: Vec<Trs>,
    pub size: f32,
    driven: &'a [Driven],
    /// Bones a chest carries that are held level: the head.
    head: Option<usize>,
    ease: Vec<f32>,
    pub hands: Vec<Hand>,
    /// The bones that anything asked hangs on: those of the parts, what moves them, and what they hang from.
    need: Vec<bool>,
    /// Legs and trunk as hands meet them: a bone, the one it runs to, and how thick it is at either end.
    flesh: Vec<(usize, usize, [f32; 2])>,
}

/// A hand's fingers, each bone's own number and skin.
pub struct Hand {
    pub bone: usize,
    pub fingers: Vec<usize>,
}

/// What is asked of one pose.
#[derive(Default, Clone)]
pub struct Ask {
    pub rests: Vec<Rest>,
    /// The parts that may touch something at all.
    pub near: Vec<usize>,
    /// How much nothing may be under a surface, 0 to 1.
    pub clear: f32,
    /// How high a part that steps from one place to another must be, by its place among the parts.
    pub lift: Vec<(usize, f32)>,
    /// How much hands are kept out of the legs and the trunk, by their place among the parts.
    pub beside: Vec<(usize, f32)>,
    /// Places of bones to be kept: which, where, how much.
    pub hold: Vec<(usize, V3, f32)>,
    /// The turn of bones to be kept from what it was, likewise.
    pub turned: Vec<(usize, Q, f32)>,
}

/// One part at rest on a surface.
#[derive(Clone)]
pub struct Rest {
    pub part: usize,
    pub on: usize,
    /// 0 not at all, 1 wholly there.
    pub by: f32,
    /// Points of it and where along the surface each is to be.
    pub pins: Vec<(usize, V3)>,
    /// A palm or a sole turned flat to it, how much.
    pub flat: f32,
    /// How far the finest of its skin is past the points looked at.
    pub less: f32,
    /// How high over the surface it is to be: on its way there or from there.
    pub high: f32,
    /// How hard it is held from sliding: less for a foot whose knee is down too, which has the shin's length to keep.
    pub grip: f32,
}

/// `a` of the way from hardly to wholly, on a scale of how hard it pulls.
fn tight(a: f32, loose: f32, whole: f32) -> f32 {
    (loose.ln() + (whole.ln() - loose.ln()) * a.clamp(0., 1.)).exp()
}

/// A turn as a vector.
pub fn vector(q: Q) -> V3 {
    let q = if q[3] < 0. { q.map(|x| -x) } else { q };
    let s = (q[0] * q[0] + q[1] * q[1] + q[2] * q[2]).sqrt();
    let k = if s < 1e-6 { 2. } else { 2. * s.atan2(q[3]) / s };
    [q[0] * k, q[1] * k, q[2] * k]
}

fn turned_by(v: V3) -> Q {
    let l = len(v);
    if l < 1e-7 { STILL } else { axis(v, l) }
}

/// How the turn `exp(v)` goes on as `v` grows by `d`: about what.
fn lead_of(v: V3, d: V3) -> V3 {
    let l = len(v);
    if l < 1e-4 { return add(d, mul(cross(v, d), 0.5)) }
    let (a, b) = ((1. - l.cos()) / (l * l), (l - l.sin()) / (l * l * l));
    let c = cross(v, d);
    add(d, add(mul(c, a), mul(cross(v, c), b)))
}

impl<'a> Joints<'a> {
    pub fn new(f: &'a Figure, parts: &[Part]) -> Result<Joints<'a>, String> {
        let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
        let rest = globals(&f.joints, &f.rest());
        let find = |n: &str| names.iter().position(|x| x == n);
        let pelvis = find("pelvis").ok_or("a body with a pelvis is needed")?;
        let size = super::motion::scale_of(&rest);
        let mut gives: Vec<Give> = Vec::new();
        let mut ease: Vec<f32> = vec![0.07 * size; 3];
        let up = |j: usize| f.joints[j].parent.map_or(STILL, |p| rest[p].r);
        let deg = |x: f32| x.to_radians();
        let mut put = |j: usize, axes: Vec<V3>, eases: &[f32], ends: &[[f32; 2]]| {
            let back = inv(up(j));
            gives.push(Give { joint: j, axes: axes.into_iter().map(|a| turn(back, a)).collect(), from: ease.len(), ends: ends.iter().map(|e| e.map(deg)).collect() });
            ease.extend(eases.iter().map(|x| deg(*x)));
        };
        let own = vec![[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]];
        const FREE: [f32; 2] = [-400., 400.];
        put(pelvis, own.clone(), &[12., 7., 8.], &[FREE; 3]);
        let spine: Vec<usize> = (0..names.len()).filter(|j| names[*j].strip_prefix("spine_").is_some_and(|n| n.len() == 2) && super::motion::under(f, *j, pelvis)).collect();
        let k = (spine.len().max(1) as f32).sqrt();
        for &j in &spine {
            put(j, own.clone(), &[13. / k, 6. / k, 7. / k], &[[-14., 24.], [-10., 10.], [-14., 14.]]);
        }
        for n in ["neck_01", "head"] {
            if let Some(j) = find(n) { put(j, own.clone(), &[9., 5., 6.], &[[-40., 45.], [-30., 30.], [-50., 50.]]) }
        }
        let toward = |j: usize, k: usize| unit(sub(rest[k].t, rest[j].t));
        let hinged = |a: V3, d: V3| { let a = unit(a); let d = unit(sub(d, mul(a, dot(a, d)))); vec![a, d, cross(a, d)] };
        let mut hands = Vec::new();
        for s in ["_l", "_r"] {
            let get = |n: &str| find(&format!("{n}{s}"));
            if let Some(j) = get("clavicle") { put(j, own.clone(), &[4., 5., 5.], &[FREE; 3]) }
            if let (Some(a), Some(b), Some(c)) = (get("upperarm"), get("lowerarm"), get("hand")) {
                put(a, own.clone(), &[18., 16., 16.], &[FREE; 3]);
                let d = toward(b, c);
                put(b, hinged(cross(d, [0., -1., 0.]), d), &[24., 8., 1.2], &[[-3., 148.], [-85., 85.], [-8., 8.]]);
                let palm = super::parts::palm(f, &rest, c);
                let ahead = (0..names.len()).find(|k| f.joints[*k].parent == Some(c) && names[*k].starts_with("middle")).map_or(d, |m| toward(c, m));
                // Palm toward the forearm above zero, the back of the hand below.
                let flex = palm.map_or([1., 0., 0.], |p| cross(ahead, p));
                put(c, hinged(flex, ahead), &[22., 8., 9.], &[[-78., 80.], [-40., 40.], [-25., 35.]]);
                let mut fingers = Vec::new();
                for j in 0..names.len() {
                    let Some(p) = palm else { break };
                    let Some(finger) = ["thumb", "index", "middle", "ring", "pinky"].iter().find(|t| names[j].strip_prefix(**t).is_some_and(|n| n.len() == 5 && n.ends_with(s))) else { continue };
                    // Bones that stand for a muscle or half a joint go with those that are keyed.
                    if !super::motion::under(f, j, c) { continue }
                    let on = (0..names.len()).find(|k| f.joints[*k].parent == Some(j)).map_or_else(|| f.joints[j].parent.map_or(ahead, |u| toward(u, j)), |k| toward(j, k));
                    let first = names[j].contains("_01");
                    // A thumb folds across the palm more than into it.
                    let a = cross(on, p);
                    let thumb = *finger == "thumb";
                    put(j, vec![unit(a)], &[if thumb { 12. } else { 26. }], &[[if first && !thumb { -45. } else { -14. }, if thumb { 50. } else { 95. }]]);
                    fingers.push(j);
                }
                hands.push(Hand { bone: c, fingers });
            }
            if let (Some(a), Some(b), Some(c)) = (get("thigh"), get("calf"), get("foot")) {
                put(a, own.clone(), &[15., 10., 9.], &[[-138., 28.], [-48., 48.], [-50., 50.]]);
                // A leg that bends the other way, as a beast's does, bends that way here too.
                let bends = if super::act::knee_back([a, b, c], &rest) { -1. } else { 1. };
                put(b, hinged([bends, 0., 0.], toward(b, c)), &[22., 5., 0.8], &[[-2., 158.], [-28., 28.], [-4., 4.]]);
                put(c, own.clone(), &[16., 8., 8.], &[[-42. - f.pitch, 68. - f.pitch], [-28., 28.], [-30., 30.]]);
                if let Some(t) = (0..names.len()).find(|k| f.joints[*k].parent == Some(c) && names[*k].starts_with("ball")) {
                    put(t, vec![[1., 0., 0.]], &[11.], &[[-68. + f.pitch, 32. + f.pitch]]);
                }
            }
        }
        let place: Vec<Option<usize>> = (0..names.len()).map(|j| gives.iter().position(|g| g.joint == j)).collect();
        let lead = (0..names.len()).map(|j| {
            let mut out = Vec::new();
            let half = f.driven.iter().map(Driven::follows).find(|d| d.0 == j && d.2 > 0.);
            if let Some((_, of, by)) = half {
                if let Some(g) = place[of] { out.push((g, by)) }
            }
            if let Some(s) = f.slides.iter().find(|s| s.joint == j) {
                if let Some(g) = place[s.of[1]] { out.push((g, s.share)) }
            }
            let mut k = Some(j);
            while let Some(i) = k {
                if let Some(g) = place[i] { out.push((g, 1.)) }
                k = f.joints[i].parent;
            }
            out
        }).collect();
        let mut need = vec![false; names.len()];
        parts.iter().flat_map(|p| &p.skin).flat_map(|s| s.1.iter().filter(|h| h.1 > 0.)).for_each(|h| need[h.0 as usize] = true);
        gives.iter().for_each(|g| need[g.joint] = true);
        f.driven.iter().map(Driven::follows).for_each(|d| if need[d.0] { need[d.1] = true });
        f.slides.iter().for_each(|s| if need[s.joint] { s.of.iter().for_each(|j| need[*j] = true) });
        for j in (0..names.len()).rev().filter(|j| f.joints[*j].parent.is_some()) {
            if need[j] { need[f.joints[j].parent.unwrap_or(0)] = true }
        }
        // Thighs, shins and trunk, as thick as their skin is.
        let mut flesh = Vec::new();
        for (a, b) in [("thigh_l", "calf_l"), ("thigh_r", "calf_r"), ("calf_l", "foot_l"), ("calf_r", "foot_r"), ("pelvis", "spine_03"), ("spine_03", "neck_01")] {
            let (Some(a), Some(b)) = (find(a), find(b)) else { continue };
            let mut thick: [Vec<f32>; 2] = Default::default();
            // A place where pictures meet, or materials, is one place, however many points a file has there.
            let mut had = std::collections::HashSet::new();
            for (h, p) in f.skin.iter().zip(f.mesh.positions.iter()) {
                let j = h[0].0 as usize;
                if j != a && !(super::motion::under(f, j, a) && !super::motion::under(f, j, b)) || names[j].starts_with("clavicle") || names[j].contains("arm") || names[j].starts_with("thigh") && names[a] == "pelvis" { continue }
                let (d, t) = super::check::to_segment(*p, rest[a].t, rest[b].t);
                if t > 0.02 && t < 0.98 && d < 0.3 * size && had.insert(p.map(f32::to_bits)) { thick[usize::from(t > 0.5)].push(d) }
            }
            if thick.iter().any(|t| t.len() < 8) { continue }
            flesh.push((a, b, thick.map(|mut t| { t.sort_unstable_by(f32::total_cmp); t[t.len() / 3] })));
        }
        let rest_moves = rest.iter().map(|r| super::math::invert(&r.xf())).collect();
        Ok(Joints { f, pelvis, n: ease.len(), gives, lead, rest_moves, rest, size, driven: &f.driven, head: find("head"), ease, hands, need, flesh })
    }

    /// Which of the numbers bend a finger.
    pub fn fingers(&self) -> Vec<usize> {
        self.gives.iter().filter(|g| self.hands.iter().any(|h| h.fingers.contains(&g.joint))).flat_map(|g| g.from..g.from + g.axes.len()).collect()
    }

    /// The pose `x` makes of `from`.
    pub fn pose(&self, from: &[Trs], x: &[f32]) -> Vec<Trs> {
        let mut p = from.to_vec();
        for g in &self.gives {
            let v = g.axes.iter().zip(&x[g.from..]).fold([0.; 3], |s, (a, x)| add(s, mul(*a, *x)));
            p[g.joint].r = norm(qmul(turned_by(v), from[g.joint].r));
        }
        let up = self.f.joints[self.pelvis].parent.map_or(STILL, |j| globals(&self.f.joints[..=j], &from[..=j])[j].r);
        p[self.pelvis].t = add(from[self.pelvis].t, turn(inv(up), [x[0], x[1], x[2]]));
        for d in self.driven {
            let j = d.follows().0;
            if j < p.len() { p[j] = d.local(self.f, &p) }
        }
        p
    }

    /// With the plates over its joints where the bones have them.
    fn plated<'g>(&self, g: &'g [Trs]) -> std::borrow::Cow<'g, [Trs]> {
        let mut g = std::borrow::Cow::Borrowed(g);
        if !self.f.slides.is_empty() && g.len() == self.rest.len() { self.f.slides.iter().for_each(|s| s.put(g.to_mut(), &self.rest)) }
        g
    }

    pub fn moves(&self, g: &[Trs]) -> Vec<Xf> {
        let g = &self.plated(g);
        g.iter().zip(&self.rest_moves).map(|(g, r)| g.xf().then_after(r)).collect()
    }

    /// How far points of a hand are in the legs or the trunk of a pose at most, and the way out along the ground.
    pub fn in_flesh(&self, g: &[Trs], at: &[V3], by: V3) -> V3 {
        let mut worst = (0f32, [0f32; 3]);
        for (from, to, thick) in &self.flesh {
            for p in at {
                let p = add(*p, by);
                let (d, t) = super::check::to_segment(p, g[*from].t, g[*to].t);
                let r = thick[0] + (thick[1] - thick[0]) * t;
                if d >= r || r - d < worst.0 { continue }
                let n = sub(p, add(g[*from].t, mul(sub(g[*to].t, g[*from].t), t)));
                let flat = [n[0], n[1], 0.];
                if len(flat) < 0.3 * d.max(1e-5) { continue }
                // Far enough along the ground to be as far from the middle as it is thick.
                worst = (r - d, mul(unit(flat), (r * r - n[2] * n[2]).max(0.).sqrt() - len(flat)));
            }
        }
        worst.1
    }

    /// Everything asked of the pose, each a number to be made small, and where it leads.
    #[allow(clippy::too_many_arguments)]
    fn sum(&self, from: &[Trs], x: &[f32], parts: &[Part], stage: &Stage, ask: &Ask, near: Option<(&[f32], f32)>, mut lead: Option<&mut Normal>) -> f64 {
        let pose = self.pose(from, x);
        let mut g = pose.clone();
        for (i, j) in self.f.joints.iter().enumerate().filter(|(i, _)| self.need[*i]) {
            if let Some(p) = j.parent { g[i] = g[p].then(&pose[i]) }
        }
        self.f.slides.iter().filter(|s| self.need[s.joint]).for_each(|s| s.put(&mut g, &self.rest));
        let mut by = vec![Xf::IDENTITY; g.len()];
        by.iter_mut().zip(g.iter().zip(&self.rest_moves)).zip(&self.need).filter(|x| *x.1).for_each(|((b, (g, r)), _)| *b = g.xf().then_after(r));
        let mut cost = 0f64;
        // The axis of each number, as it turns things now.
        let axes: Vec<Vec<V3>> = self.gives.iter().map(|v| {
            let up = self.f.joints[v.joint].parent.map_or(STILL, |p| g[p].r);
            let now = v.axes.iter().zip(&x[v.from..]).fold([0.; 3], |s, (a, x)| add(s, mul(*a, *x)));
            v.axes.iter().map(|a| turn(up, lead_of(now, *a))).collect()
        }).collect();
        let mut row: Vec<(usize, f32)> = Vec::with_capacity(self.n);
        // How each number moves a point of the skin along `n`.
        let arms = |h: &super::Hang, p: V3, out: &mut Vec<(usize, V3, f32)>| {
            out.clear();
            for (b, w) in h.iter().take_while(|w| w.1 > 0.) {
                let q = by[*b as usize].point(p);
                for (k, much) in &self.lead[*b as usize] {
                    let a = mul(sub(q, g[self.gives[*k].joint].t), w * much);
                    match out.iter_mut().find(|o| o.0 == *k) { Some(o) => { o.1 = add(o.1, a); o.2 += w } None => out.push((*k, a, *w)) }
                }
            }
        };
        let along = |arms: &[(usize, V3, f32)], n: V3, k: f32, row: &mut Vec<(usize, f32)>| {
            row.clear();
            (0..3).for_each(|i| if n[i] != 0. { row.push((i, n[i] * k)) });
            for (i, a, _) in arms {
                let t = cross(*a, n);
                for (e, axis) in axes[*i].iter().enumerate() { row.push((self.gives[*i].from + e, dot(*axis, t) * k)) }
            }
        };
        let mut say = |r: f32, row: &[(usize, f32)], lead: &mut Option<&mut Normal>| {
            cost += (r as f64) * (r as f64);
            if let Some(l) = lead { l.add(row, r) }
        };
        // ---- as little as may be, and as the frames round it
        for (i, (x, e)) in x.iter().zip(&self.ease).enumerate() {
            let rest = if near.is_some() { 0.35 } else { 1. };
            say(x / e * rest, &[(i, rest / e)], &mut lead);
            // Past what a body would do to get there it gives up getting there.
            let far = x.abs() / e - 2.5;
            if far > 0. { say(far * 6., &[(i, x.signum() * 6. / e)], &mut lead) }
            if let Some((m, k)) = near { say((x - m[i]) / e * k, &[(i, k / e)], &mut lead) }
        }
        // ---- joints that do not go past their ends, nor further past them than they were
        for v in &self.gives {
            let rest = self.f.joints[v.joint].rest.r;
            let (now, had) = (vector(qmul(pose[v.joint].r, inv(rest))), vector(qmul(from[v.joint].r, inv(rest))));
            for (k, (a, [lo, hi])) in v.axes.iter().zip(&v.ends).enumerate() {
                if *hi > 6. { continue }
                let (n, h) = (dot(now, *a), dot(had, *a));
                let past = if n > hi.max(h) { n - hi.max(h) } else if n < lo.min(h) { n - lo.min(h) } else { continue };
                say(past / 0.02, &[(v.from + k, 1. / 0.02)], &mut lead);
            }
        }
        // ---- the head as level as it was
        if let Some(h) = self.head {
            let v = vector(qmul(g[h].r, inv(globals_at(self.f, from, h).r)));
            for k in 0..3 {
                row.clear();
                for (i, much) in &self.lead[h] {
                    for (e, a) in axes[*i].iter().enumerate() { row.push((self.gives[*i].from + e, a[k] * much / 0.3)) }
                }
                say(v[k] / 0.3, &row, &mut lead);
            }
        }
        for (b, to, much) in &ask.hold {
            let w = 1. / tight(*much, 0.5 * self.size, 0.003 * self.size);
            let own = super::hang(vec![(*b as u16, 1.)]);
            let mut a = Vec::new();
            arms(&own, globals_rest(&self.rest_moves[*b]), &mut a);
            let d = sub(g[*b].t, *to);
            for (k, d) in d.into_iter().enumerate() {
                along(&a, std::array::from_fn(|i| f32::from(i == k)), w, &mut row);
                say(d * w, &row, &mut lead);
            }
        }
        for (b, to, much) in &ask.turned {
            let w = 1. / tight(*much, 3., 0.05);
            let v = vector(qmul(g[*b].r, inv(*to)));
            for k in 0..3 {
                row.clear();
                for (i, much) in &self.lead[*b] {
                    for (e, a) in axes[*i].iter().enumerate() { row.push((self.gives[*i].from + e, a[k] * much * w)) }
                }
                say(v[k] * w, &row, &mut lead);
            }
        }
        // ---- the skin
        let mut a = Vec::new();
        for (i, part) in ask.near.iter().map(|i| (*i, &parts[*i])) {
            let at = Part::at(&part.skin, &by);
            let rest = ask.rests.iter().find(|r| r.part == i);
            if ask.clear > 0. {
                let less = ask.lift.iter().find(|l| l.0 == i).map_or(rest.map_or(0., |r| r.less), |l| l.1);
                let w = 1. / tight(ask.clear, 0.3 * self.size, if ask.lift.iter().any(|l| l.0 == i) { 0.012 } else { 0.0015 } * self.size);
                for (p, (q, h)) in at.iter().zip(&part.skin) {
                    let Some(o) = stage.off(*p, less.max(0.)).filter(|o| o.far < less) else { continue };
                    arms(h, *q, &mut a);
                    along(&a, o.out, w, &mut row);
                    say((o.far - less) * w, &row, &mut lead);
                }
            }
            // A hand by a knee is beside it, not in it.
            if let Some((_, beside)) = ask.beside.iter().find(|b| b.0 == i && b.1 > 0.) {
                let w = 1. / tight(*beside, 0.3 * self.size, 0.02 * self.size);
                for (from, to, thick) in &self.flesh {
                    let (p0, p1) = (g[*from].t, g[*to].t);
                    for (p, (q, h)) in at.iter().zip(&part.skin) {
                        let (d, t) = super::check::to_segment(*p, p0, p1);
                        let r = thick[0] + (thick[1] - thick[0]) * t;
                        if d >= r || d < 1e-4 { continue }
                        let c = add(p0, mul(sub(p1, p0), t));
                        let n = mul(sub(*p, c), 1. / d);
                        arms(h, *q, &mut a);
                        // Less how the leg itself goes there.
                        for (k, much) in &self.lead[*from] {
                            let own = mul(sub(c, g[self.gives[*k].joint].t), -much);
                            match a.iter_mut().find(|o| o.0 == *k) { Some(o) => o.1 = add(o.1, own), None => a.push((*k, own, 0.)) }
                        }
                        along(&a, n, w, &mut row);
                        // Both go with the pelvis.
                        row.iter_mut().filter(|r| r.0 < 3).for_each(|r| r.1 = 0.);
                        say((d - r) * w, &row, &mut lead);
                    }
                }
            }
            let Some(r) = rest.filter(|r| r.by > 0.) else { continue };
            let w = 1. / tight(r.by, 0.5 * self.size, 0.0008 * self.size);
            let mut least: Option<(usize, super::stage::Off)> = None;
            for (k, p) in at.iter().enumerate().take(part.can) {
                if let Some(o) = stage.from(r.on, *p, 0.6 * self.size) {
                    if least.is_none_or(|l| o.far < l.1.far) { least = Some((k, o)) }
                }
            }
            let Some((k, o)) = least else { continue };
            arms(&part.skin[k].1, part.skin[k].0, &mut a);
            along(&a, o.out, w, &mut row);
            say((o.far - r.less - r.high) * w, &row, &mut lead);
            // Where along it: only that, not how high.
            let w = r.grip / tight(r.by, 0.5 * self.size, 0.0015 * self.size) / (r.pins.len().max(1) as f32).sqrt();
            let side = if o.out[2].abs() < 0.9 { unit(cross(o.out, [0., 0., 1.])) } else { unit(cross(o.out, [0., 1., 0.])) };
            for (k, to) in &r.pins {
                arms(&part.skin[*k].1, part.skin[*k].0, &mut a);
                let d = sub(at[*k], *to);
                for t in [side, cross(o.out, side)] {
                    along(&a, t, w, &mut row);
                    say(dot(d, t) * w, &row, &mut lead);
                }
            }
            if let (Some(palm), true) = (part.palm, r.flat > 0.) {
                let now = turn(qmul(g[part.bone].r, inv(rest_turn(&self.rest_moves[part.bone]))), palm);
                let to = mul(o.out, -1.);
                let v = cross(now, to);
                let w = r.flat / 0.12;
                for c in 0..3 {
                    row.clear();
                    for (i, much) in &self.lead[part.bone] {
                        for (e, x) in axes[*i].iter().enumerate() {
                            row.push((self.gives[*i].from + e, (now[c] * dot(*x, to) - x[c] * dot(now, to)) * much * w));
                        }
                    }
                    say(v[c] * w, &row, &mut lead);
                }
                // Each finger laid down on it, not only kept out of it.
                let Some(hand) = self.hands.iter().find(|h| h.bone == part.bone) else { continue };
                let w = r.flat / (0.009 * self.size);
                for j in &hand.fingers {
                    let own = part.skin.iter().zip(&at).filter(|((_, h), _)| h[0].0 as usize == *j).filter_map(|(s, p)| Some((s, stage.from(r.on, *p, 0.08 * self.size)?))).min_by(|a, b| a.1.far.total_cmp(&b.1.far));
                    let Some(((q, h), o)) = own.filter(|o| o.1.far > r.high) else { continue };
                    arms(h, *q, &mut a);
                    along(&a, o.out, w, &mut row);
                    say((o.far - r.high) * w, &row, &mut lead);
                }
            }
        }
        cost
    }

    /// The numbers that do what is asked of the pose `from`, starting at `x`. `near`: those of the
    /// frames round it and how much they count.
    #[allow(clippy::too_many_arguments)]
    pub fn least(&self, from: &[Trs], x: &mut Vec<f32>, parts: &[Part], stage: &Stage, ask: &Ask, near: Option<(&[f32], f32)>, steps: usize) {
        let mut damp = 1e-3f64;
        let mut l = Normal::new(self.n);
        // Never so far that a limb would come round to its place the other way, nor a knee or an elbow past where it ends.
        let mut most: Vec<[f32; 2]> = self.ease.iter().map(|e| [-e * 4., e * 4.]).collect();
        for v in self.gives.iter().filter(|v| v.ends.len() == 3 && v.ends[2][1] < 0.15) {
            let had = vector(qmul(from[v.joint].r, inv(self.f.joints[v.joint].rest.r)));
            for (k, (a, [lo, hi])) in v.axes.iter().zip(&v.ends).enumerate() {
                let (h, m) = (dot(had, *a), &mut most[v.from + k]);
                *m = [m[0].max((lo - h - 0.1).min(0.)), m[1].min((hi - h + 0.1).max(0.))];
            }
        }
        x.iter_mut().zip(&most).for_each(|(x, m)| *x = x.clamp(m[0], m[1]));
        for _ in 0..steps {
            l.clear();
            let cost = self.sum(from, x, parts, stage, ask, near, Some(&mut l));
            if cost < 1e-5 { return }
            let mut better = None;
            for _ in 0..5 {
                let mut step = l.solve(damp, &self.ease, &[]);
                // A number at its end stays there, and the others do without it.
                let stuck: Vec<bool> = x.iter().zip(&step).zip(&most).map(|((x, s), m)| *s < 0. && *x <= m[0] + 1e-5 || *s > 0. && *x >= m[1] - 1e-5).collect();
                if stuck.contains(&true) { step = l.solve(damp, &self.ease, &stuck) }
                let y: Vec<f32> = x.iter().zip(&step).zip(self.ease.iter().zip(&most)).map(|((x, s), (e, m))| (x + (*s as f32).clamp(-e * 3., e * 3.)).clamp(m[0], m[1])).collect();
                let c = self.sum(from, &y, parts, stage, ask, near, None);
                if c < cost {
                    better = Some((y, c));
                    damp = (damp * 0.2).max(1e-7);
                    break;
                }
                damp = (damp * 8.).max(1e-4);
            }
            let Some((y, c)) = better else { return };
            *x = y;
            if cost - c < 1e-4 * cost.max(1e-4) { return }
        }
    }
}

fn globals_at(f: &Figure, pose: &[Trs], j: usize) -> Trs {
    globals(&f.joints[..=j], &pose[..=j])[j]
}

/// Where a bone is at rest, from what undoes it.
fn globals_rest(back: &Xf) -> V3 {
    super::math::invert(back).point([0.; 3])
}

fn rest_turn(back: &Xf) -> Q {
    inv(Trs::of(back).r)
}

/// Least squares being summed up: only the lower half is kept.
struct Normal {
    n: usize,
    a: Vec<f64>,
    b: Vec<f64>,
}

impl Normal {
    fn new(n: usize) -> Normal {
        Normal { n, a: vec![0.; n * n], b: vec![0.; n] }
    }

    fn clear(&mut self) {
        self.a.fill(0.);
        self.b.fill(0.);
    }

    fn add(&mut self, row: &[(usize, f32)], r: f32) {
        for (i, x) in row {
            self.b[*i] -= *x as f64 * r as f64;
            for (j, y) in row.iter().filter(|(j, _)| j <= i) {
                self.a[i * self.n + j] += *x as f64 * *y as f64;
            }
        }
    }

    /// The step, by Cholesky; each number damped by how readily it is given.
    fn solve(&self, damp: f64, ease: &[f32], stuck: &[bool]) -> Vec<f64> {
        let n = self.n;
        let mut l = self.a.clone();
        for i in 0..n {
            l[i * n + i] += damp * self.a[i * n + i] + damp / (ease[i] as f64).powi(2);
        }
        let mut y = self.b.clone();
        for i in (0..n).filter(|i| stuck.get(*i) == Some(&true)) {
            (0..i).for_each(|j| l[i * n + j] = 0.);
            (i + 1..n).for_each(|j| l[j * n + i] = 0.);
            (l[i * n + i], y[i]) = (1., 0.);
        }
        for i in 0..n {
            for j in 0..=i {
                let mut s = l[i * n + j];
                for k in 0..j { s -= l[i * n + k] * l[j * n + k] }
                l[i * n + j] = if i == j { s.max(1e-12).sqrt() } else { s / l[j * n + j] };
            }
        }
        for i in 0..n {
            for k in 0..i { y[i] -= l[i * n + k] * y[k] }
            y[i] /= l[i * n + i];
        }
        for i in (0..n).rev() {
            for k in i + 1..n { y[i] -= l[k * n + i] * y[k] }
            y[i] /= l[i * n + i];
        }
        y
    }
}

/// Which way of a part looks at what it lies on, for telling a palm from a fist.
pub fn looks(part: &Part, joints: &Joints, g: &[Trs], out: V3) -> f32 {
    part.palm.map_or(1., |p| -dot(turn(qmul(g[part.bone].r, inv(rest_turn(&joints.rest_moves[part.bone]))), p), out)).clamp(-1., 1.)
}

/// Whether a part's own bone is turned so that it carries weight as it lies: all but hands do.
pub fn flat(part: &Part, looks: f32) -> f32 {
    if part.kind != Kind::Hand { return 0. }
    // Within 50 degrees of flat it is a palm put down; past 75 it is a fist, or fingertips.
    let x = ((looks - 0.26) / (0.64 - 0.26)).clamp(0., 1.);
    x * x * (3. - 2. * x)
}
