//! Hands that hold nothing. Unless a clip says otherwise they hang half open, and close to a loose fist in a
//! run; and whatever they do, their fingers come after the wrist: they are carried, not driven, so each
//! is pulled about by how the hand is thrown, the little finger the most and the latest.

use super::hand::{mix, ready, Digits, Hand};
use super::math::{axis, degrees, inv, qmul, slerp, turn, Trs};
use super::{globals, Clip, Figure};
use relay_mesh::math::{add, cross, dot, mul, sub, V3};

/// How far each finger is thrown by the same, and how quick it is to come back, in turns a second: from the thumb.
const THROWN: [f32; 5] = [0.35, 0.8, 1., 1.15, 1.35];
const QUICK: [f32; 5] = [5.2, 4.4, 4.0, 3.7, 3.4];
/// No finger is thrown further than this, in degrees at its knuckle.
const MOST: f32 = 17.;

/// Hands no one gave a pose, `fist` of the way from hanging to shut, or to flat when it is below none. `late`: fingers come after the wrist.
pub fn lay(f: &Figure, c: &mut Clip, rest: &[Trs], fist: f32, late: bool) {
    let local = f.rest();
    for (side, name) in ["hand_l", "hand_r"].iter().enumerate() {
        if f.holds.iter().any(|h| h.hand.side == side) { continue }
        let Ok(h) = Hand::of(f, name, &[]) else { continue };
        if !h.has_fingers() { continue }
        // Fingers the clip moves are its own.
        let own: Vec<usize> = (0..f.joints.len()).filter(|j| *j != h.joint && super::motion::under(f, *j, h.joint)).collect();
        let moved = c.frames.iter().any(|p| own.iter().any(|j| p[*j].r.iter().zip(local[*j].r).any(|(a, b)| (a - b).abs() > 1e-4)));
        let told = c.free.iter().any(|x| x.0 == side);
        // How much of a frame's fingers is what the clip it came from had, and the longest run of frames with none of it: taken from the
        // clip it starts from or ends in, and nobody's in between, there they are ours. A walk's own come by there for a frame or two.
        let far = |p: &[Trs]| own.iter().map(|j| degrees(qmul(inv(local[*j].r), p[*j].r))).fold(0f32, f32::max);
        let n = c.frames.len();
        let mut theirs: Vec<f32> = if moved && !told { c.frames.iter().map(|p| far(p)).collect() } else { vec![0.; n] };
        let (mut head, mut tail, mut from) = (n, 0, 0);
        for i in 0..=n { if theirs.get(i).is_none_or(|x| *x >= 0.02) { if i > from && (tail <= head || i - from > tail - head) { (head, tail) = (from, i) } from = i + 1 } }
        let part = moved && !told && tail > head + 2;
        if !part { theirs.fill(0.) }
        if !moved && !told || part {
            // Bodies made with hands that hang already keep them so.
            let hangs: Digits = if h.straight() { super::hand::resting(f).unwrap_or_default() } else { std::array::from_fn(|k| h.digits[k].as_ref().map_or([0.; 5], |d| d.rest)) };
            let shut = ready("fist").unwrap_or_default();
            if h.straight() || fist != 0. {
                let d = if fist < 0. { mix(&hangs, &ready("flat").unwrap_or_default(), -fist) } else { mix(&hangs, &shut, fist) };
                // A clip that goes on from another is that one's to its last frame, and its fingers go over into these; one that fades from it has less and less of them.
                let most = |v: &[f32]| v.iter().copied().fold(0f32, f32::max);
                let cut = part && head > 0 && head < n && most(&theirs[head.saturating_sub(3)..head]) > 0.4 * most(&theirs[..head]);
                let own_end = part && tail < n && most(&theirs[tail..n.min(tail + 3)]) > 0.4 * most(&theirs[tail..]);
                let kept = [cut.then(|| c.frames[head - 1].clone()), own_end.then(|| c.frames[tail].clone())];
                let soft = 0.15 * c.fps;
                // Until a body falls it is all that clip's; from there they let go.
                let fell = c.physics.from.map(|x| (x[0] * c.fps).round() as usize).filter(|i| *i < head).unwrap_or(0);
                for (i, p) in c.frames.iter_mut().enumerate() {
                    if cut && i < head || own_end && i >= tail || i < fell { continue }
                    let whole = if i < head { theirs[fell..head].iter().copied().fold(0f32, f32::max) } else if i >= tail { theirs[tail..].iter().copied().fold(0f32, f32::max) } else if theirs[i] < 0.02 { 1. } else { theirs[i] };
                    let was = p.clone();
                    h.onto(f, rest, p, &d, |_| 1.);
                    let x = theirs[i] / whole.max(0.02);
                    if x > 1e-3 { for j in &own { p[*j].r = slerp(p[*j].r, was[*j].r, x.min(1.)) } }
                    for (k, far) in kept.iter().zip([(i + 1) as f32 - head as f32, tail as f32 - i as f32]) {
                        let Some(k) = k else { continue };
                        let u = (1. - far / soft).clamp(0., 1.);
                        if u > 0. { for j in &own { p[*j].r = slerp(p[*j].r, k[*j].r, u * u * (3. - 2. * u)) } }
                    }
                }
            }
        }
        if late && (!moved || told || part) { follow(f, c, rest, &h, if part { head..tail } else { 0..n }) }
        press(f, c, rest, &h);
    }
}

/// Fingers that would go into the floor lie out flat on it, or bent back from it, each by as much as it needs, eased in and out.
fn press(f: &Figure, c: &mut Clip, rest: &[Trs], h: &Hand) {
    let Some(floor) = c.stage.floor else { return };
    let flat = ready("flat").unwrap_or_default();
    let back: Digits = std::array::from_fn(|k| { let mut d = flat[k]; if k > 0 { d[0] = -46. } d });
    // Up to 1 it goes to flat, from there to 2 on to bent back.
    let lay = |p: &mut Vec<Trs>, k: usize, x: f32| { h.onto(f, rest, p, &flat, |i| if i == k { x.min(1.) } else { 0. }); if x > 1. { let d = mix(&flat, &back, x - 1.); h.onto(f, rest, p, &d, |i| if i == k { 1. } else { 0. }) } };
    let n = c.frames.len();
    let near: Vec<bool> = c.frames.iter().map(|p| globals(&f.joints, p)[h.joint].t[2] < floor + 0.24 * h.k).collect();
    if !near.contains(&true) { return }
    // Until a body falls it is all the clip's it falls out of: what eases in does so from there, and is whole by the first frame that needs it.
    let fell = c.physics.from.map(|x| (x[0] * c.fps).round() as usize).filter(|i| *i > 0 && *i < n);
    let from = |need: &[f32]| { let first = need.iter().position(|x| *x > 0.); move |i: usize| match (fell, first) { (Some(a), Some(b)) if i < b => if i < a { 0. } else { (i + 1 - a) as f32 / (b + 1 - a) as f32 }, _ => 1. } };
    let owner = |v: usize| f.skin[v][0].0 as usize;
    for (k, d) in h.digits.iter().enumerate() {
        let Some(d) = d else { continue };
        let skin: Vec<usize> = (0..f.skin.len()).filter(|v| d.joints.contains(&owner(*v))).collect();
        if skin.is_empty() { continue }
        let low = |p: &[Trs]| { let g = globals(&f.joints, p); skin.iter().map(|v| { let j = owner(*v); g[j].then(&Trs::HERE.from(&rest[j])).point(f.mesh.positions[*v])[2] }).fold(f32::MAX, f32::min) - floor };
        let need: Vec<f32> = c.frames.iter().zip(&near).map(|(p, near)| {
            if !near || low(p) > -0.001 * h.k { return 0. }
            let by = |x: f32| { let mut o = p.clone(); lay(&mut o, k, x); low(&o) };
            // As little as takes it out, or as much as brings it furthest.
            (1..=14).map(|i| i as f32 / 7.).find(|x| by(*x) > -0.001 * h.k).unwrap_or(2.)
        }).collect();
        let far = need.iter().copied().fold(0f32, f32::max);
        if far == 0. { continue }
        let own = from(&need);
        // One bent right back takes longer to it than one that is only flat.
        let r = ((0.12 * far.max(1.) * c.fps).round() as i64).max(1);
        let at = |i: i64| if c.looped { i.rem_euclid(n as i64 - 1) as usize } else { i.clamp(0, n as i64 - 1) as usize };
        let most: Vec<f32> = (0..n as i64).map(|i| (-r..=r).map(|j| need[at(i + j)]).fold(0., f32::max)).collect();
        for (i, p) in c.frames.iter_mut().enumerate() {
            let (mut x, mut all) = (0f32, 0f32);
            for j in -r..=r { let w = (r + 1 - j.abs()) as f32; x += most[at(i as i64 + j)] * w; all += w }
            let x = x / all * own(i);
            if x > 0. { lay(p, k, x) }
        }
    }
    // What no bend takes out the arm does: the hand as much higher.
    let Some((up, mid)) = super::act::limb(f, h.joint) else { return };
    let skin: Vec<usize> = (0..f.skin.len()).filter(|v| h.digits.iter().flatten().any(|d| d.joints.contains(&owner(*v)))).collect();
    let deep: Vec<f32> = c.frames.iter().zip(&near).map(|(p, near)| {
        if !near { return 0. }
        let g = globals(&f.joints, p);
        (floor - 0.002 * h.k - skin.iter().map(|v| { let j = owner(*v); g[j].then(&Trs::HERE.from(&rest[j])).point(f.mesh.positions[*v])[2] }).fold(f32::MAX, f32::min)).max(0.)
    }).collect();
    if deep.iter().all(|x| *x < 0.004 * h.k) { return }
    let own = from(&deep);
    let r = ((0.12 * c.fps).round() as i64).max(1);
    let at = |i: i64| if c.looped { i.rem_euclid(n as i64 - 1) as usize } else { i.clamp(0, n as i64 - 1) as usize };
    let most: Vec<f32> = (0..n as i64).map(|i| (-r..=r).map(|j| deep[at(i + j)]).fold(0., f32::max)).collect();
    for (i, p) in c.frames.iter_mut().enumerate() {
        let (mut x, mut all) = (0f32, 0f32);
        for j in -r..=r { let w = (r + 1 - j.abs()) as f32; x += most[at(i as i64 + j)] * w; all += w }
        x *= own(i);
        if x < 1e-5 { continue }
        let g = globals(&f.joints, p)[h.joint];
        super::act::bend(f, p, [up, mid, h.joint], add(g.t, [0., 0., x / all]), None, 1., 0.);
        super::act::turned_to(f, p, h.joint, g.r, 1.);
    }
}

/// The fingers thrown by how the hand goes, each on a spring.
fn follow(f: &Figure, c: &mut Clip, rest: &[Trs], h: &Hand, ours: std::ops::Range<usize>) {
    let n = c.frames.len();
    if n < 4 { return }
    let fps = c.fps;
    // The middle of the fingers and the hand's own way, each frame.
    let at: Vec<(V3, super::math::Q)> = c.frames.iter().map(|p| { let g = globals(&f.joints, p)[h.joint]; let q = qmul(g.r, inv(h.rest.r)); (add(g.t, turn(q, mul(h.ahead, h.long * 1.5))), q) }).collect();
    let round = |i: i64| -> usize { if c.looped { i.rem_euclid(n as i64 - 1) as usize } else { i.clamp(0, n as i64 - 2) as usize } };
    let gone: Vec<V3> = (0..n - 1).map(|i| mul(sub(at[i + 1].0, at[i].0), fps)).collect();
    // Bent about this at the knuckles, to the palm above zero.
    let flex = cross(h.ahead, h.palm);
    let bends: Vec<f32> = (0..n - 1).map(|i| { let r = qmul(at[i + 1].1, inv(at[i].1)); let s = if r[3] < 0. { -2. } else { 2. } * fps; dot([r[0] * s, r[1] * s, r[2] * s], turn(at[i].1, flex)) }).collect();
    let push: Vec<f32> = (0..n - 1).map(|i| {
        let a = mul(sub(gone[round(i as i64)], gone[round(i as i64 - 1)]), fps);
        // What is left behind goes the other way; so do fingers of a hand that turns.
        -dot(a, turn(at[i].1, h.palm)) / h.k.max(0.05) * 0.42 - 2.6 * bends[i]
    }).collect();
    let push: Vec<f32> = (0..n - 1).map(|i| { let g = |k: i64| push[round(i as i64 + k)]; let x = 0.25 * g(-1) + 0.5 * g(0) + 0.25 * g(1); MOST * (x / MOST).tanh() }).collect();
    for (k, d) in h.digits.iter().enumerate() {
        let Some(d) = d else { continue };
        let w = QUICK[k] * std::f32::consts::TAU / h.k.max(0.05).sqrt();
        let (mut x, mut v) = (0f32, 0f32);
        let mut out = vec![0f32; n];
        // A loop runs on until it goes as it went.
        for _ in 0..if c.looped { 4 } else { 1 } {
            for i in 0..n {
                out[i] = x;
                let u = push[round(i as i64)];
                const FINE: usize = 6;
                let dt = 1. / fps / FINE as f32;
                if i + 1 < n { for _ in 0..FINE { v += (w * w * (u - x) - 0.9 * w * v) * dt; x += v * dt } }
            }
            out[n - 1] = x;
        }
        // A loop begins and one that is played once ends as the clip has it: what leads from the one to the other meets.
        if c.looped { let z = out[0]; out[n - 1] = z; out.iter_mut().for_each(|x| *x -= z) } else { for (i, x) in out.iter_mut().enumerate() { let u = ((n - 1 - i) as f32 / fps / 0.25).min(1.); *x *= u * u * (3. - 2. * u) } }
        // What came from another clip has had this done to it, and stays as it is.
        let soft = |i: usize| if ours.len() == n { 1. } else if ours.contains(&i) { let u = (if ours.start == 0 { 1. } else { (i - ours.start) as f32 / fps / 0.15 }).min(if ours.end == n { 1. } else { (ours.end - 1 - i) as f32 / fps / 0.15 }).min(1.); u * u * (3. - 2. * u) } else { 0. };
        for (i, (p, x)) in c.frames.iter_mut().zip(&out).enumerate() {
            let x = x * soft(i);
            if x == 0. { continue }
            for (i, j) in d.joints.iter().enumerate() {
                if d.joints[..i].contains(j) { continue }
                // How far it is bent already: a shut hand does not flap, a straight finger goes back but little.
                let q = qmul(rest[*j].r, qmul(qmul(inv(f.joints[*j].rest.r), p[*j].r), inv(rest[*j].r)));
                let bent = 2. * dot([q[0], q[1], q[2]], d.flex).atan2(q[3]).to_degrees() + d.rest[[0, 2, 3][i.min(2)]];
                let by = x * THROWN[k] * [1., 1.25, 0.7][i.min(2)];
                let room = if by > 0. { ((70. - bent) / 45.).clamp(0.06, 1.) } else { ((bent + 8.) / 30.).clamp(0.10, 1.) };
                super::act::give(rest, p, *j, axis(d.flex, (by * room).to_radians()));
            }
        }
    }
}
