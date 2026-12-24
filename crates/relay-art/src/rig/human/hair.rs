//! Hair: a cap over the scalp that gives it its fullness, and locks on it that run the way the
//! style combs them, bend round the head and fall past it. Meshes, not cards: they need no
//! alpha, throw a shadow and look the same in every engine.

use super::build::Hair;
use super::field::Field;
use super::head::Face;
use super::skin::Skin;
use crate::tex::noise;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

pub const STYLES: [&str; 10] = ["crop", "short", "swept", "curly", "bob", "long", "bun", "ponytail", "mohawk", "bald"];

/// How a style is combed. Lengths are centimetres on a head 23 cm tall.
struct Comb {
    /// How far the cap stands off the scalp, and its lumps.
    cap: f32,
    lumps: f32,
    /// How long a lock is, how wide, how thick, and how far it lifts off the cap.
    long: f32,
    wide: f32,
    thick: f32,
    lift: f32,
    flow: Flow,
}

#[derive(Clone, Copy, PartialEq)]
enum Flow {
    /// Out from the crown and forward over the brow.
    Crown,
    /// Back from the brow.
    Back,
    /// Gathered at a point behind.
    Tied(V3),
    /// To both sides of a parting, then down.
    Fall,
    /// Up out of the middle.
    Up,
    /// Any way.
    Curl,
}

fn comb(style: &str) -> Option<Comb> {
    let c = |cap, lumps, long, wide, thick, lift, flow| Some(Comb { cap, lumps, long, wide, thick, lift, flow });
    match style {
        "crop" => c(0.45, 0.10, 1.8, 1.1, 0.16, -0.06, Flow::Crown),
        "short" => c(0.75, 0.12, 5.2, 1.75, 0.60, 0.35, Flow::Crown),
        "swept" => c(0.95, 0.10, 8.5, 1.8, 0.62, 0.45, Flow::Back),
        "curly" => c(2.1, 0.75, 3.2, 1.5, 0.95, 0.35, Flow::Curl),
        "bob" => c(0.95, 0.06, 19., 3.3, 0.62, 0.25, Flow::Fall),
        "long" => c(0.95, 0.06, 40., 3.2, 0.66, 0.25, Flow::Fall),
        "bun" => c(0.50, 0.04, 17., 1.8, 0.42, 0.12, Flow::Tied([0., 9.6, 5.2])),
        "ponytail" => c(0.50, 0.04, 17., 1.8, 0.42, 0.12, Flow::Tied([0., 9.8, 4.6])),
        "mohawk" => c(0.30, 0.03, 7.0, 1.5, 0.75, 0.3, Flow::Up),
        _ => None,
    }
}

fn ease(x: f32) -> f32 {
    let x = x.clamp(0., 1.);
    x * x * (3. - 2. * x)
}

/// A number for a lock, 0 to 1.
fn die(i: u32, k: i32, seed: u32) -> f32 {
    noise::unit(noise::hash(i as i32, k, 17, seed.wrapping_mul(131).wrapping_add(7)))
}

/// Its pieces, and for each whether it goes with the face as the skin does: a beard does.
pub fn hair(x: &Hair, f: &Face, field: &Field, scalp: &Skin) -> Vec<(Skin, bool)> {
    let mut out = Vec::new();
    if let Some(c) = comb(&x.style) {
        let cap = cap(x, f, field, scalp, &c);
        // The cap is as fine as the skin it is lifted off: on a body of many triangles it would leave the locks none.
        let left = (x.tris as usize).saturating_sub(cap.tris.len()).max(x.tris as usize / 2);
        out.push((cap, false));
        out.extend(locks(x, f, field, &c, left).into_iter().map(|s| (s, false)));
    }
    if x.beard > 0. {
        out.extend(beard(x, f, field, scalp).into_iter().map(|s| (s, true)));
    }
    out.retain(|s| !s.0.tris.is_empty());
    out
}

fn over_ear(f: &Face, l: V3) -> bool {
    l[0].abs() > f.cm_of(f.ear)[0] + 0.75 && l[2] < 2.4 * f.ear_size && (l[1] - 1.6).abs() < 2.9
}

/// The skin inside the line where `edge` (centimetres, about) is nothing, lifted by `by`.
fn lifted(f: &Face, field: &Field, skin: &Skin, edge: &(dyn Fn(V3) -> f32 + Sync), by: &dyn Fn(V3) -> f32) -> Skin {
    let mut s = skin.clone();
    s.keep(&|p| edge(p) * f.cm, 0.2 * f.cm);
    s.at.iter_mut().for_each(|p| *p = add(*p, mul(unit(field.slope(*p, f.cm * 0.25)), by(*p) * f.cm)));
    s
}

fn cap(x: &Hair, f: &Face, field: &Field, scalp: &Skin, c: &Comb) -> Skin {
    let (thick, size) = (x.thick as f32, 0.55 + 0.45 * x.long as f32);
    // Left out over the ears, and beside a crest.
    let edge = |p: V3| {
        let l = f.cm_of(p);
        let (ear, up) = (f.cm_of(f.ear)[0] + 0.75 - l[0].abs(), f.above_hairline(p) + 0.2);
        let up = if l[2] < 2.4 * f.ear_size && (l[1] - 1.6).abs() < 2.9 { up.min(ear) } else { up };
        if c.flow == Flow::Up { up.min(2.4 - l[0].abs()) } else { up }
    };
    lifted(f, field, scalp, &edge, &|p| {
        let l = f.cm_of(p);
        let up = f.above_hairline(p);
        let mid = if c.flow == Flow::Up { ease((2.6 - l[0].abs()) / 0.8) } else { 1. };
        let side = if c.flow == Flow::Curl { 0.72 + 0.28 * ease((l[2] - 1.) / 6.) } else { 1. };
        let bumps = noise::smooth(mul(l, 1. / 1.7), x.seed, [0; 3]) + 0.5 * noise::smooth(mul(l, 1. / 0.8), x.seed + 3, [0; 3]);
        (c.cap * mid * side * if c.flow == Flow::Curl { size } else { 1. } + c.lumps * bumps * size * mid) * thick * ease((up + 0.25) / if c.flow == Flow::Curl { 2.6 } else { 1.7 }).max(0.06)
    })
}

/// Which way a lock runs at a place, in the head's centimetres.
fn flow(c: &Comb, l: V3, side: f32, turn: f32) -> V3 {
    match c.flow {
        Flow::Crown => {
            // A whorl a little to one side; on top it is all combed forward.
            let d = sub(l, [0.8, 5.0, 10.6]);
            let ahead = ease((l[2] - 5.) / 4.) * ease((6. - l[1]) / 5.);
            add(add(unit([d[0] + turn, d[1] + 0.6, d[2] * 0.5 - 1.2]), [0., -1.5 * ahead, 0.]), [side * 0.25 * ahead, 0., -0.25])
        }
        Flow::Back => {
            let low = ease((2. - l[2]) / 5.);
            [0.12 * side + 0.25 * turn, 1., -0.25 - 0.8 * low - 0.5 * ease((l[1] - 5.) / 4.)]
        }
        Flow::Tied(t) => unit(sub(t, l)),
        Flow::Fall => {
            let top = ease((l[2] - 5.5) / 4.);
            let brow = ease((-3. - l[1]) / 3.);
            [side * (0.10 + 1.0 * top + 0.4 * brow), 0.32 * top + 0.12 + 0.75 * brow, -0.25 - 1.2 * (1. - top)]
        }
        Flow::Up => [0.15 * turn, 0.55, 1.],
        Flow::Curl => { let a = turn * std::f32::consts::PI * 1.3; [a.cos(), a.sin() * 0.6, a.sin()] }
    }
}

fn locks(x: &Hair, f: &Face, field: &Field, c: &Comb, tris: usize) -> Vec<Skin> {
    let (long, thick) = (x.long as f32, x.thick as f32);
    let hangs = c.flow == Flow::Fall;
    // Hair this short is only the cap.
    if c.long < 2. {
        return Vec::new();
    }
    let steps = if hangs { 9 + (long * c.long / 9.) as usize } else { 7 };
    let each = steps * 6 + 2;
    let want = (tris / each).clamp(8, 1200);
    // Roots spread evenly over the head, only those where hair grows kept.
    let mid = [0., 0.9, 2.4];
    let root = |i: usize, n: usize| -> Option<V3> {
        let t = (i as f32 + 0.5) / n as f32;
        let up = 1. - 1.75 * t;
        let a = i as f32 * 2.399_963;
        let r = (1. - up * up).max(0.).sqrt();
        let d = [r * a.cos(), r * a.sin(), up];
        let p = f.p(mid[0] + d[0] * 9., mid[1] + d[1] * 9., mid[2] + d[2] * 9.);
        let p = field.onto(p, f.cm * 0.2, f.cm * 5.);
        let l = f.cm_of(p);
        let high = f.above_hairline(p);
        let on = high > 0.15 && !over_ear(f, l) && len(sub(l, mid)) < 14. && match c.flow {
            Flow::Up => l[0].abs() < 1.5 && l[2] > -2.,
            // A lock that would fall over the eyes starts further up; the back is covered from above.
            Flow::Fall => (l[2] > 5.0 || l[1] > -1. && l[2] > 1.) && (l[0] - 0.9).abs() > 0.25,
            Flow::Tied(_) => high < 5. || l[2] > 6.,
            _ => true,
        };
        on.then_some(p)
    };
    let kept = (0..400).filter(|i| root(*i, 400).is_some()).count().max(1);
    let n = want * 400 / kept;
    let mut out = Vec::new();
    for i in 0..n {
        let Some(p) = root(i, n) else { continue };
        let r = |k: i32| die(i as u32, k, x.seed);
        let l = f.cm_of(p);
        let side = if l[0] - if hangs { 0.9 } else { 0. } < 0. { -1. } else { 1. };
        let turn = 2. * r(0) - 1.;
        let mut far = c.long * long * (0.75 + 0.5 * r(1));
        if hangs {
            // Every lock ends at about the same height, whatever its root.
            let end = 3.0 - c.long * long * (0.92 + 0.16 * r(1)) + 7.5 * ease((-1.5 - l[1]) / 5.) * f32::from(c.long < 25.);
            far = (l[2] - end).max(4.) + ease((l[2] - 6.) / 4.) * 5.;
        }
        if matches!(c.flow, Flow::Crown | Flow::Back) {
            // No longer than to a little past where hair grows, or it would hang over the ears.
            let (mut q, mut gone) = (p, 0.);
            while gone < far {
                let up = unit(field.slope(q, f.cm * 0.5));
                let l = f.cm_of(q);
                if f.above_hairline(q) < if l[1] < -5. { -2.6 } else { -0.5 } || over_ear(f, l) { break }
                let d = unit(flow(c, l, side, turn));
                q = field.onto(add(q, mul(unit(sub(d, mul(up, dot(d, up)))), 0.4 * f.cm)), f.cm * 0.2, f.cm);
                gone += 0.4;
            }
            far = far.min(gone);
            if far < 0.8 { continue }
        }
        let ds = far / steps as f32;
        let base = c.cap * thick + (c.lift + 0.55 * r(2) * c.thick) * thick;
        let mut q = p;
        let mut line = Vec::with_capacity(steps + 1);
        let mut out_of = Vec::with_capacity(steps + 1);
        let mut dir = [0.; 3];
        for s in 0..=steps {
            let t = s as f32 / steps as f32;
            let up = unit(field.slope(q, f.cm * 0.5));
            // It rises out of the scalp and comes down at its end, or stands free.
            let off = if hangs { base * ease(t * 5. + 0.35) } else if c.flow == Flow::Up { base + t * far * 0.9 } else { base * ease(t * 3. + 0.4) * (1. - 0.35 * t) + c.lift * thick * 0.8 * (t * std::f32::consts::PI).sin() };
            let gap = field.at(q) / f.cm;
            if c.flow == Flow::Up {
                line.push(add(p, mul(up, (c.cap * 0.3 + off) * f.cm)));
                q = p;
                let l = f.cm_of(p);
                line[s] = add(line[s], mul([0.3 * turn, 0.6 * t * t * far * 0.35, 0.], f.cm));
                if l[2] < 4. { line[s] = add(line[s], [0., 0., -t * t * far * 0.25 * f.cm]) }
                out_of.push([0., -1., 0.]);
                continue;
            }
            // Kept so far off the head; past it, where it hangs, only kept out of it.
            if gap < off || !hangs || f.cm_of(q)[2] > 1. {
                q = add(q, mul(up, (off - gap) * f.cm));
            }
            line.push(q);
            out_of.push(if gap < off + 2.5 { up } else { *out_of.last().unwrap_or(&up) });
            let l = f.cm_of(q);
            let mut d = unit(flow(c, l, side, turn));
            // Along the head while it is on it.
            if !(hangs && gap > off + 0.6 && l[2] < 1.) { d = unit(sub(d, mul(up, dot(d, up)))) }
            if hangs && l[2] < 0. { d = unit(add(mul(d, 0.35), [0.03 * turn * (l[2] * 0.5).sin(), 0., -1.])) }
            // It does not turn in its own length.
            dir = if s == 0 { d } else { unit(add(mul(dir, 0.55), mul(d, 0.65))) };
            q = add(q, mul(dir, ds * f.cm));
        }
        // The bends it was pushed into are eased.
        for _ in 0..2 {
            let had = line.clone();
            (1..line.len() - 1).for_each(|k| line[k] = add(mul(had[k], 0.5), mul(add(had[k - 1], had[k + 1]), 0.25)));
        }
        let wide = c.wide * (0.75 + 0.5 * r(3)) * (0.75 + 0.25 * thick) * f.cm;
        out.push(lock(&line, &out_of, wide, c.thick * thick * (0.8 + 0.4 * r(4)) * f.cm, hangs));
    }
    if let Flow::Tied(t) = c.flow {
        out.extend(tied(x, f, field, t, x.style == "bun"));
    }
    out
}

/// A lock along a line: round on top, flat beneath, drawn to a point.
pub fn lock(line: &[V3], out: &[V3], wide: f32, thick: f32, blunt: bool) -> Skin {
    let n = line.len();
    let mut s = Skin::default();
    for (i, (p, o)) in line.iter().zip(out).enumerate() {
        let t = i as f32 / (n - 1) as f32;
        let along = unit(sub(line[(i + 1).min(n - 1)], line[i.saturating_sub(1)]));
        let across = unit(cross(along, *o));
        let up = unit(cross(across, along));
        // Narrow at the root, full in the middle, a point at the end.
        let full = if blunt { ease(t * 3. + 0.45) * (1. - 0.75 * ease((t - 0.8) / 0.2)) } else { ease(t * 2.6 + 0.4) * (1. - ((t - 0.35) / 0.65).max(0.).powf(1.6) * 0.94) };
        let (w, h) = (wide * 0.5 * full, thick * (0.35 + 0.65 * full));
        s.at.extend([add(*p, mul(across, w)), add(*p, mul(up, h)), add(*p, mul(across, -w))]);
    }
    for i in 0..n as u32 - 1 {
        for k in 0..3 {
            let (a, b, c, d) = (i * 3 + k, i * 3 + (k + 1) % 3, i * 3 + 3 + (k + 1) % 3, i * 3 + 3 + k);
            s.tris.extend([[a, d, c], [a, c, b]]);
        }
    }
    let e = (n as u32 - 1) * 3;
    s.tris.extend([[0, 1, 2], [e, e + 2, e + 1]]);
    let vol: f32 = s.tris.iter().map(|t| { let [a, b, c] = t.map(|v| sub(s.at[v as usize], s.at[0])); dot(a, cross(b, c)) }).sum();
    if vol < 0. {
        s.tris.iter_mut().for_each(|t| t.swap(1, 2));
    }
    s
}

/// What a head's hair is gathered into: a coil, or a tail with the band round it.
fn tied(x: &Hair, f: &Face, field: &Field, at: V3, bun: bool) -> Vec<Skin> {
    let (long, thick) = (x.long as f32, x.thick as f32);
    let foot = field.onto(f.p(at[0], at[1], at[2]), f.cm * 0.2, f.cm * 4.);
    let up = unit(field.slope(foot, f.cm * 0.5));
    let mut out = Vec::new();
    if bun {
        // Locks wound round a ball.
        let mid = add(foot, mul(up, 2.0 * f.cm * thick.sqrt()));
        let r = 2.7 * f.cm * thick.sqrt();
        let (a, b) = { let a = unit(cross(up, [1., 0., 0.])); (a, cross(up, a)) };
        for i in 0..14 {
            let k = i as f32 / 14.;
            let (line, outs): (Vec<V3>, Vec<V3>) = (0..=8).map(|s| {
                let t = s as f32 / 8.;
                let turn = std::f32::consts::TAU * (k + 0.42 * t);
                // From its foot to its middle, winding.
                let high = -0.75 + 1.65 * t;
                let round = (1. - high * high).max(0.02).sqrt();
                let d = add(mul(up, high), mul(add(mul(a, turn.cos()), mul(b, turn.sin())), round));
                (add(mid, mul(d, r * 0.9)), d)
            }).unzip();
            out.push(lock(&line, &outs, 2.0 * f.cm * thick, 0.6 * f.cm * thick, false));
        }
        let egg = |i: u32, j: u32| { let (a1, b1) = (i as f32 / 8. * std::f32::consts::PI, j as f32 / 10. * std::f32::consts::TAU); add(mid, mul(add(mul(up, a1.cos()), mul(add(mul(a, b1.cos()), mul(b, b1.sin())), a1.sin())), r * 0.93)) };
        let mut s = Skin::default();
        (0..=8).for_each(|i| (0..10).for_each(|j| s.at.push(egg(i, j))));
        for i in 0..8u32 {
            for j in 0..10u32 {
                let (p, q, t, u) = (i * 10 + j, i * 10 + (j + 1) % 10, i * 10 + 10 + (j + 1) % 10, i * 10 + 10 + j);
                if i > 0 { s.tris.push([p, t, q]) }
                if i < 7 { s.tris.push([p, u, t]) }
            }
        }
        s.compact();
        out.push(s);
    } else {
        for i in 0..18 {
            let a = i as f32 * 2.4;
            let r = 1.25 * f.cm * thick * ((i as f32 + 0.5) / 18.).sqrt();
            let far = (19. + 5. * die(i, 5, x.seed)) * long;
            let (mut line, mut outs) = (Vec::new(), Vec::new());
            for s in 0..=9 {
                let t = s as f32 / 9.;
                // Out from the band, over, and down; fullest a third of the way.
                let run = add(mul([0., 1., 0.], (1.0 + 4.2 * ease(t * 2.2) - 1.2 * t) * f.cm), [0., 0., (1.8 * ease(t * 4.) - far * t * t.powf(0.35)) * f.cm]);
                let swell = 0.75 + 1.1 * (t * std::f32::consts::PI * 0.9).sin();
                let d = [a.cos(), a.sin() * (0.4 + 0.6 * t), a.sin() * (1. - t)];
                let mut p = add(add(foot, run), mul(d, r * swell));
                let gap = field.at(p);
                if gap < 0.8 * f.cm { p = add(p, mul(unit(field.slope(p, f.cm)), 0.8 * f.cm - gap)) }
                line.push(p);
                outs.push(unit(add(d, [0., 0.2, 0.])));
            }
            out.push(lock(&line, &outs, 1.9 * f.cm * thick, 0.75 * f.cm * thick, false));
        }
    }
    out
}

/// A beard: the skin of the jaw lifted, and short locks down from it.
fn beard(x: &Hair, f: &Face, field: &Field, skin: &Skin) -> Vec<Skin> {
    let by = x.beard as f32;
    let on = |p: V3| crate::tex::skin::FaceIs::Beard.at(f, p);
    let mut out = vec![lifted(f, field, skin, &|p| on(p) - 0.4, &|p| {
        let k = on(p);
        let l = f.cm_of(p);
        let chin = ease((-6. - l[2]) / 4.) * ease((-3. - l[1]) / 4.);
        ((0.25 + 0.5 * by) + chin * 1.6 * by * by + 0.10 * noise::smooth(mul(l, 1.1), x.seed + 5, [0; 3])) * ease((k - 0.3) / 0.5).max(0.1)
    })];
    let n = 60 + (150. * by) as usize;
    let roots: Vec<V3> = skin.at.iter().copied().filter(|p| on(*p) > 0.75).collect();
    for i in 0..n.min(roots.len()) {
        let p = roots[i * roots.len() / n.min(roots.len())];
        let l = f.cm_of(p);
        let r = |k: i32| die(i as u32, k, x.seed + 9);
        let low = ease((-6. - l[2]) / 4.) * ease((-2. - l[1]) / 5.);
        let far = (1.6 + 1.2 * r(0)) * (0.7 + 0.6 * by) + low * by * by * 6.;
        let (mut q, mut line, mut outs) = (p, Vec::new(), Vec::new());
        for s in 0..=5 {
            let t = s as f32 / 5.;
            let up = unit(field.slope(q, f.cm * 0.4));
            let off = 0.12 + (0.25 + 0.5 * by + low * 1.4 * by * by) * ease(t * 3. + 0.2);
            let gap = field.at(q) / f.cm;
            if gap < off { q = add(q, mul(up, (off - gap) * f.cm)) }
            line.push(q);
            outs.push(if gap < 3. { up } else { [0., -1., 0.2] });
            let d = unit([-l[0] * 0.05 + 0.3 * (r(1) - 0.5), if low > 0.3 { -0.12 } else { 0.15 }, -1.]);
            let d = if low > 0.3 && t > 0.2 { d } else { unit(sub(d, mul(up, dot(d, up)))) };
            q = add(q, mul(d, far / 5. * f.cm));
        }
        out.push(lock(&line, &outs, (0.8 + 0.5 * r(2)) * f.cm, 0.32 * f.cm, false));
    }
    out
}

/// How much of a hair's point goes with each bone, by how far down it hangs: all with the head
/// down to the chin, then the neck, then the top of the back, so that it does not swing through them.
pub fn hang(p: V3, bones: [V3; 4]) -> [f32; 4] {
    let mut w = [0.; 4];
    let z: Vec<f32> = bones.iter().map(|b| b[2]).collect();
    if p[2] >= z[0] {
        w[0] = 1.;
        return w;
    }
    let k = (0..3).find(|k| p[2] >= z[k + 1]).unwrap_or(3);
    if k == 3 {
        w[3] = 1.;
    } else {
        let t = (z[k] - p[2]) / (z[k] - z[k + 1]).max(1e-6);
        (w[k], w[k + 1]) = (1. - t, t);
    }
    w
}
