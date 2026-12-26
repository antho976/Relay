//! What grows low: grass and reeds, ferns, ivy that climbs what it is given, roots, mushrooms, and
//! crystals, which grow too.

use super::tree::{frond, Leaves};
use crate::model::curve::{frames, inner, long, minus, outer, plus, small, times, turned, upright, way};
use crate::model::{Dice, Skin};
use crate::recipe::Shape;
use crate::tex::noise;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{D3, V3};
use relay_mesh::Mesh;
use serde::Serialize;
use std::f64::consts::{PI, TAU};



#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Plant {
    pub kind: String,
    /// How high, and how far round.
    pub high: f64,
    pub wide: f64,
    /// Blades, fronds, runners, roots, caps or crystals.
    pub n: u32,
    pub seed: u64,
    /// What ivy climbs, and where it starts.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub on: Option<Shape>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub at: Option<D3>,
}

/// One blade: a strip that narrows and falls over.
#[allow(clippy::too_many_arguments)]
pub fn blade(l: &mut Leaves, foot: D3, a: f64, lean: f64, high: f64, wide: f64, bow: f64, steps: usize, own: f32) {
    let (out, side) = ([a.cos(), a.sin(), 0.], [-a.sin(), a.cos(), 0.]);
    let at = |t: f64| -> D3 { let e = lean * t + bow * t * t; plus(foot, plus(times(out, high * e * 0.75), [0., 0., high * t * (1. - 0.34 * (e / 1.2).powi(2)).max(0.1)])) };
    let mut last: Option<[u32; 2]> = None;
    for i in 0..=steps {
        let t = i as f64 / steps as f64;
        let w = wide * 0.5 * (1. - t.powf(1.8)) * (0.72 + 0.28 * (t * 5.).min(1.));
        // Lit as the ground it stands on is, not as its thin side: a lawn then has one tone.
        let lit = |s: f64| small(way(plus([0., 0., 1.], plus(times(out, 0.35), times(side, 0.4 * s)))));
        let wind = (t * t) as f32;
        let mut v = |s: f64, p: D3| { l.ways.push(lit(s)); l.k.blown(small(p), wind) };
        // It comes out of the ground and does not stand on it: no two feet of ground are level.
        let p = if i == 0 { plus(at(t), [0., 0., -0.008 - 0.05 * high.min(0.4)]) } else { at(t) };
        let (u0, u1) = ((i as f32 - 1.) / steps as f32, t as f32);
        if i == steps {
            let e = v(0., p);
            if let Some([a, b]) = last { l.k.tri([b, a, e], [[u0, 1.], [u0, 0.], [u1, 0.5]]); l.own.push(own) }
        } else {
            let now = [v(-1., plus(p, times(side, -w))), v(1., plus(p, times(side, w)))];
            if let Some([a, b]) = last { l.k.quad([b, a, now[0], now[1]], [[u0, 1.], [u0, 0.], [u1, 0.], [u1, 1.]]); l.own.extend([own; 2]) }
            last = Some(now);
        }
    }
}

fn grass(s: &Plant, level: u8) -> Leaves {
    let mut d = Dice::new(s.seed, 0x6A);
    let mut l = Leaves::default();
    let (share, larger, steps) = [(1., 1., 4), (0.5, 1.7, 3), (0.22, 2.8, 2), (0.1, 4.5, 1)][level.min(3) as usize];
    let reed = s.kind == "reed";
    for _ in 0..s.n {
        // Thick in the middle, thin at the rim, each blade falling outward.
        let (r, a) = (d.next().powf(0.62), d.from(0., TAU));
        let h = s.high * d.from(0.55, 1.) * (1. - 0.38 * r * r);
        let face = a + d.from(-0.9, 0.9);
        let b: [f64; 5] = std::array::from_fn(|_| d.next());
        if b[4] > share { continue }
        let foot = [a.cos() * r * s.wide / 2. * 0.62, a.sin() * r * s.wide / 2. * 0.62, 0.];
        let wide = s.high * if reed { 0.016 } else { 0.026 } * (0.7 + 0.6 * b[1]) * larger;
        blade(&mut l, foot, face, 0.10 + 0.45 * r * b[0], h, wide, if reed { 0.15 + 0.3 * b[2] } else { 0.25 + 0.75 * b[2] }, steps, b[3] as f32);
    }
    l
}

fn fern(s: &Plant, level: u8) -> Leaves {
    let mut d = Dice::new(s.seed, 0xFE);
    let mut l = Leaves::default();
    for i in 0..s.n {
        let t = (i as f64 + 0.5) / s.n as f64;
        let a = i as f64 * 2.399_963 + d.from(-0.35, 0.35);
        let long = (s.high * 1.05 + s.wide * 0.32) * d.from(0.62, 1.08) * (1. - 0.18 * t);
        // The young stand, the old lie down; now and then one has been trodden.
        let old = if d.next() < 0.14 { d.from(0.35, 0.6) } else { 0. };
        frond(&mut l, [0.012 * a.cos() * s.high, 0.012 * a.sin() * s.high, 0.], a, (1.36 - 0.72 * t + d.from(-0.14, 0.14) - old).max(0.16), long, 0.62 + 0.46 * d.next(), [24, 13, 8, 5][level.min(3) as usize], 0.36, d.next(), [15, 6, 0, 0][level.min(3) as usize]);
    }
    // Those still rolled up, in the middle.
    if level < 2 { for _ in 0..(d.next() * 3.6) as usize {
        let (a, high, r) = (d.from(0., TAU), s.high * d.from(0.28, 0.6), s.high * d.from(0.035, 0.055));
        let (out, lean, own) = ([a.cos(), a.sin(), 0.], d.from(0.05, 0.22), d.next() as f32);
        let mut pts: Vec<D3> = (0..=6).map(|i| { let t = i as f64 / 6.; plus(times(out, 0.02 * s.high + high * lean * t * t), [0., 0., high * t]) }).collect();
        let top = plus(pts[6], times(out, r));
        pts.extend((1..=18).map(|i| { let t = i as f64 / 18.; let (e, q) = (PI - t * 2.1 * TAU, r * (1. - 0.82 * t)); plus(top, plus(times(out, e.cos() * q), [0., 0., e.sin() * q])) }));
        let n = pts.len();
        let side = [-a.sin(), a.cos(), 0.];
        let was = l.k.tris.len();
        let f: Vec<(D3, D3, D3)> = (0..n).map(|i| { let dir = way(minus(pts[(i + 1).min(n - 1)], pts[i.saturating_sub(1)])); (pts[i], side, way(outer(dir, side))) }).collect();
        let thick = |i: usize| s.high * 0.011 * if i > 6 { 1.25 - 0.55 * (i - 6) as f64 / 18. } else { 1. };
        crate::model::curve::bar(&mut l.k, &f, &(0..n).map(thick).collect::<Vec<_>>(), 5, &(0..n).map(|i| 0.5 + 0.001 * i as f32).collect::<Vec<_>>(), 0.49, false, false);
        for (i, (_, x, y)) in f.iter().enumerate() {
            l.k.wind.extend([0.25 * i as f32 / n as f32; 5]);
            l.ways.extend((0..5).map(|k| { let e = TAU * k as f64 / 5.; small(way(plus(plus(times(*x, e.cos()), times(*y, e.sin())), [0., 0., 0.4]))) }));
        }
        l.own.extend(std::iter::repeat_n(own, l.k.tris.len() - was));
    } }
    l
}

/// Runners over a surface, which keep to it, turn where it turns and lean toward up; leaves all along them.
fn ivy(s: &Plant, on: &Mesh, level: u8) -> (Skin, Leaves) {
    let mut d = Dice::new(s.seed, 0x1F1);
    let on = on.weld(1e-6).triangulate();
    let tree = Bvh::of(&on);
    let (lo, hi) = on.bounds().unwrap_or_default();
    let size = long(std::array::from_fn(|k| (hi[k] - lo[k]) as f64));
    let step = (s.high * 0.03).max(size * 1e-4);
    // Where nobody said, it comes up the front of it (to -y) at a place that is wall as high as it goes, not in a doorway: by one side for choice.
    let foot = s.at.unwrap_or_else(|| {
        let ground = (lo[2] as f64).max(0.).min(hi[2] as f64);
        let up = s.high.min(hi[2] as f64 - ground).max(step);
        let front = |x: f64, z: f64| tree.ray(small([x, lo[1] as f64 - 1., z]), [0., 1., 0.], hi[1] - lo[1] + 2.).map(|m| lo[1] as f64 - 1. + m.t as f64);
        (0..15).map(|i| {
            let x = lo[0] as f64 + (hi[0] - lo[0]) as f64 * (0.06 + 0.88 * i as f64 / 14.);
            let rows: Vec<Option<f64>> = (0..10).map(|k| front(x, ground + up * (0.04 + 0.92 * k as f64 / 9.))).collect();
            let y = rows[0].or(rows[1]).unwrap_or(lo[1] as f64);
            // What stands before it hides it, and what steps back lets it go.
            let holds = rows.iter().filter(|r| r.is_some_and(|r| (r - y).abs() < (hi[1] - lo[1]) as f64 * 0.2 + step)).count() as f64;
            (holds - 1.5 * (i as f64 / 14. - 0.2).abs(), [x, y, ground])
        }).max_by(|a, b| a.0.total_cmp(&b.0)).map_or([(lo[0] + hi[0]) as f64 / 2., lo[1] as f64, ground], |b| b.1)
    });
    let (mut k, mut l) = (Skin { soft: true, ..Default::default() }, Leaves::default());
    let (share, larger) = [(1., 1.), (0.45, 1.45), (0.18, 2.2), (0.07, 3.5)][level.min(3) as usize];
    let nearest = |p: D3| tree.nearest(small(p), f32::MAX).map(|(_, q, t)| { let c = tree.triangles()[t as usize].map(|v| v.map(f64::from)); (q.map(f64::from), way(outer(minus(c[1], c[0]), minus(c[2], c[0])))) });
    // It holds on where a wall or a top is; under a thing it looks a little higher first.
    let near = |p: D3| match nearest(p) { Some((_, n)) if n[2] < -0.6 => nearest(plus(p, [0., 0., step * 1.5])).or_else(|| nearest(p)), x => x };
    let side = nearest(plus(foot, [0., 0., step * 2.])).map_or([1., 0., 0.], |(_, n)| { let s = outer([0., 0., 1.], n); if long(s) > 0.1 { way(s) } else { [1., 0., 0.] } });
    // Each runner: where it starts, which way it goes, how far it has yet to go and how thick it is.
    let mut todo: Vec<(D3, D3, f64, f64)> = (0..s.n).map(|i| { let x = (i as f64 + 0.5) / s.n as f64 - 0.5; let p = plus(foot, plus(times(side, x * s.wide * 0.6), [0., 0., step * d.from(1.5, 3.)])); (p, way(plus(times(side, x * 1.1 + d.from(-0.35, 0.35)), [0., 0., 1.])), s.high * d.from(0.75, 1.2), s.high * d.from(0.004, 0.0085)) }).collect();
    let mut made = 0;
    while let Some((mut p, mut dir, mut left, r0)) = todo.pop() {
        made += 1;
        if made > 600 { break }
        let whole = left;
        let mut line: Vec<(D3, D3)> = Vec::new();
        let kinks = d.from(0., 100.);
        while left > 0. {
            let Some((q, n)) = near(p) else { break };
            line.push((q, n));
            // Along the surface, up when it can, and never straight.
            let t = whole - left;
            let wild = noise::smooth([(t / (s.high * 0.12)) as f32 + kinks as f32, 0.4, 0.], s.seed as u32, [0; 3]) as f64;
            let flat = |v: D3| way(minus(v, times(n, inner(v, n))));
            dir = flat(plus(plus(flat(dir), [0., 0., 0.10]), times(outer(n, flat(dir)), wild * 0.55)));
            if long(dir) < 0.5 { break }
            p = plus(plus(q, times(dir, step)), times(n, step * 0.15));
            left -= step;
            // Off its end: it goes no farther than there is to hold.
            if near(p).is_none_or(|(q, _)| long(minus(q, p)) > step * 2.) { break }
            if r0 > s.high * 0.0016 && left > whole * 0.15 && d.next() < 0.17 {
                let side = if d.next() < 0.5 { 1. } else { -1. };
                todo.push((p, turned(dir, n, side * d.from(0.5, 1.1)), left * d.from(0.45, 0.95), r0 * 0.72));
            }
        }
        if line.len() < 3 { continue }
        let r = |i: usize| r0 * (1. - 0.75 * i as f64 / line.len() as f64);
        let pts: Vec<D3> = line.iter().enumerate().map(|(i, (p, n))| plus(*p, times(*n, r(i) * 0.7))).collect();
        if level < 2 {
            let f = frames(&pts, false, None);
            if f.len() == pts.len() {
                let own: Vec<(D3, D3, D3)> = f.iter().map(|f| (f.at, f.x, f.y)).collect();
                crate::model::curve::bar(&mut k, &own, &(0..pts.len()).map(r).collect::<Vec<_>>(), if level == 0 { 5 } else { 3 }, &f.iter().map(|f| f.run as f32).collect::<Vec<_>>(), 0., false, false);
            }
        }
        for (i, (p, n)) in line.iter().enumerate() {
            let young = i as f64 / line.len() as f64;
            // Bushy in some places, close to the wall in others, thin at its young end.
            let bush = (0.55 + 0.9 * noise::smooth([(p[0] / s.high * 5.) as f32, ((p[1] + p[2]) / s.high * 5.) as f32, 0.7], s.seed as u32 ^ 21, [0; 3]) as f64).clamp(0.1, 1.2);
            for side in [1., -1., 0.8, -0.8, 0.5, -0.5, 0.2, -0.2] {
                let b: [f64; 5] = std::array::from_fn(|_| d.next());
                if b[0] > (0.40 + 0.42 * bush) * (1. - 0.4 * young) || b[4] > share { continue }
                let along = if i + 1 < line.len() { way(minus(line[i + 1].0, *p)) } else { dir };
                let out = outer(*n, along);
                // Hung from its stalk with its face out, tip down.
                let at = plus(*p, plus(times(*n, s.high.sqrt() * (0.012 + 0.075 * b[1] * bush)), plus(times(out, side * s.high.sqrt() * 0.05 * b[3]), times(along, s.high * 0.03 * b[2]))));
                let lie = way(plus(plus(times(out, side * (0.4 + 0.6 * b[2])), [0., 0., -0.75]), times(*n, 0.18 + 0.3 * b[3])));
                let up = way(plus(*n, plus([0., 0., 0.35], times(out, (b[2] - 0.5) * 0.7))));
                let up = if inner(up, lie).abs() > 0.95 { upright(lie) } else { up };
                let z = s.high.powf(0.35) * 0.056 * (1.15 - 0.6 * young) * (0.45 + 1.1 * b[3] * b[3] + 0.35 * b[1]) * larger;
                let (lit, own) = (way(plus(*n, [0., 0., 0.3])), (0.05 + 0.45 * b[0] + 0.5 * young) as f32);
                if level > 0 { l.leaf(at, lie, up, [z, z * 0.92], 0.14, false, lit, [0.05, 0.3], own, true) }
                else {
                    // On its stalk.
                    let stalk = minus(at, *p);
                    if long(stalk) > z * 0.05 { l.leaf(*p, way(stalk), if inner(way(stalk), up).abs() > 0.95 { upright(way(stalk)) } else { up }, [long(stalk) * 1.02, z * 0.035], 0., false, lit, [0., 0.05], own, true) }
                    super::leaf::Lies { at, dir: lie, up, size: [z, z], curl: [0.45 * b[2] - 0.05, 0.55 * (b[1] - 0.4), 0.7 * (b[0] - 0.35)], lit, wind: [0.05, 0.3], own }.ivy(&mut l)
                }
            }
        }
    }
    (k, l)
}

/// Roots that run out from a foot over the ground, fork, dip in and come up; a stump's are round what was cut.
fn roots(s: &Plant, level: u8) -> Skin {
    let mut d = Dice::new(s.seed, 0x5007);
    let mut k = Skin { soft: true, ..Default::default() };
    // How thick the foot is: a stump is half as high again as wide.
    let stump = s.kind == "stump";
    let r0 = if stump { s.high * 0.62 } else { s.high };
    let turn = d.from(0., TAU);
    let few = [1., 0.7, 0.5, 0.35][level.min(3) as usize];
    // The foot itself, drawn out toward each root.
    let seg = (44. * few) as usize;
    let top = if stump { s.high } else { r0 * 0.62 };
    let own: Vec<f64> = (0..s.n).map(|_| d.from(0.8, 1.2)).collect();
    let out = |a: f64, z: f64| -> f64 {
        let t = z / r0;
        let lobe = (0..s.n as usize).map(|i| { let b = turn + TAU * i as f64 / s.n as f64; ((a - b).cos().max(0.)).powf(s.n as f64 * 2.2) * own[i] }).fold(0., f64::max);
        r0 * 0.5 * (1. + (-t * 2.6).exp() * (0.25 + 0.9 * lobe) + 0.16 * lobe * (-t * 0.9).exp() + 0.06 * noise::smooth([(a.cos() * 1.7) as f32, (a.sin() * 1.7) as f32, (t * 0.8) as f32], s.seed as u32 ^ 5, [0; 3]) as f64)
    };
    let rows = if stump { vec![0., 0.12, 0.26, 0.45, 0.7, 1.] } else { vec![0., 0.2, 0.45, 0.7, 0.9] };
    // A saw goes through askew; without one it is a mound its tree stands on.
    let cut = |a: f64| if stump { 1. + 0.05 * (a - turn).cos() } else { 1. };
    let mut rings: Vec<Vec<V3>> = rows.iter().map(|t| (0..seg).map(|j| { let a = TAU * j as f64 / seg as f64; let z = top * t * cut(a); let r = out(a, z) * if stump { 1. } else { (1. - (t / 0.95f64).powi(3)).max(0.05).sqrt() }; small([a.cos() * r, a.sin() * r, z]) }).collect()).collect();
    let us: Vec<f32> = rows.iter().map(|t| (top * t) as f32).collect();
    let vs: Vec<f32> = (0..=seg).map(|j| (TAU * r0 * 0.6 * j as f64 / seg as f64) as f32).collect();
    if stump {
        let rim = rings[rings.len() - 1].clone();
        k.rings(&rings, &us, &vs, false);
        let flat: Vec<[f64; 2]> = rim.iter().map(|p| [p[0] as f64, p[1] as f64]).collect();
        k.soft = false;
        k.cap(&rim, &flat, true);
        k.soft = true;
    } else {
        rings.push(vec![small([0., 0., top * 0.93])]);
        k.rings(&rings, &[us, vec![top as f32]].concat(), &vs, false);
    }
    let mut todo: Vec<(D3, f64, f64, f64, bool)> = (0..s.n).map(|i| { let a = turn + TAU * i as f64 / s.n as f64; let r = r0 * 0.24 * own[i as usize]; ([a.cos() * r0 * 0.42, a.sin() * r0 * 0.42, r0 * 0.30], a, s.wide / 2. * d.from(0.7, 1.1), r, true) }).collect();
    while let Some((p0, a0, l, r, first)) = todo.pop() {
        let n = 26;
        let (mut p, mut a) = (vec![p0], a0);
        let wild = d.from(0., 100.);
        let mut last = 0;
        for i in 0..n {
            let t = (i + 1) as f64 / n as f64;
            a += noise::smooth([(t * 3.2 + wild) as f32, 0.3, 0.], s.seed as u32, [0; 3]) as f64 * 0.30;
            let q = p[i];
            // Down from the foot, then along: half out of the ground, wandering in and out of it.
            let own = r * (1. - t).powf(0.7);
            let ground = own * 0.25 + own * 0.9 * noise::smooth([(t * 4. + wild) as f32, 0.9, 0.], s.seed as u32 ^ 9, [0; 3]) as f64 - r0 * 0.10 * t.powi(3);
            let z = if first { ground + (p0[2] - ground) * (1. - (t * 4.).min(1.)).powf(1.6) } else { q[2] + (ground - q[2]) * 0.5 };
            p.push([q[0] + a.cos() * l / n as f64, q[1] + a.sin() * l / n as f64, z]);
            if r > r0 * 0.07 && (4..17).contains(&i) && i > last + 4 && d.next() < 0.22 {
                last = i;
                let to = if d.next() < 0.5 { 1. } else { -1. };
                todo.push((p[i + 1], a + to * d.from(0.35, 0.65), l * (1. - t) * d.from(0.8, 1.15), own * 0.72, false));
                a -= to * 0.14;
            }
        }
        let f = frames(&p, false, None);
        if f.len() != p.len() { continue }
        let own: Vec<(D3, D3, D3)> = f.iter().map(|f| (f.at, f.x, f.y)).collect();
        let rad: Vec<f64> = (0..p.len()).map(|i| { let t = i as f64 / n as f64; r * ((1. - t).powf(0.7) * (1. + 0.14 * noise::smooth([(t * 9. + wild) as f32, 0.1, 0.], 7, [0; 3]) as f64) + 0.03) }).collect();
        let every = [1, 2, 3, 5][level.min(3) as usize];
        let pick = |i: &usize| i.is_multiple_of(every) || *i == p.len() - 1;
        let own: Vec<(D3, D3, D3)> = own.into_iter().enumerate().filter(|(i, _)| pick(i)).map(|x| x.1).collect();
        let rad: Vec<f64> = rad.into_iter().enumerate().filter(|(i, _)| pick(i)).map(|x| x.1).collect();
        let us: Vec<f32> = f.iter().enumerate().filter(|(i, _)| pick(i)).map(|(_, f)| f.run as f32).collect();
        crate::model::curve::bar(&mut k, &own, &rad, (12. * few * (0.5 + 0.5 * (r / r0 / 0.24).min(1.))).round().max(3.) as usize, &us, 0., true, false);
    }
    k
}

/// Mushrooms in a troop: their caps (0), and their stems with the gills (1).
fn mushroom(s: &Plant, part: u8, level: u8) -> Skin {
    let mut d = Dice::new(s.seed, 0x3003);
    let mut k = Skin { soft: true, ..Default::default() };
    let seg = [28, 16, 10, 6][level.min(3) as usize];
    let mut stood: Vec<(D3, f64)> = Vec::new();
    for i in 0..s.n {
        let h = s.high * if i == 0 { 1. } else { d.from(0.35, 0.8) };
        let cap = h * d.from(0.36, 0.52);
        let (open, squash) = (d.from(0.55, 1.), d.from(0.9, 1.1));
        let mut foot = [0.; 3];
        for _ in 0..40 {
            if i == 0 { break }
            let (r, a) = (s.wide / 2. * d.next().sqrt(), d.from(0., TAU));
            foot = [r * a.cos(), r * a.sin(), 0.];
            if stood.iter().all(|(p, c)| long(minus(*p, foot)) > (c + cap) * 0.8) { break }
        }
        stood.push((foot, cap));
        let a = d.from(0., TAU);
        // Leaning away from the middle of the troop, its head upright again.
        let lean = h * d.from(0.05, 0.22);
        let at = |t: f64| plus(foot, [a.cos() * lean * (t * PI / 2.).sin(), a.sin() * lean * (t * PI / 2.).sin(), h * 0.86 * t]);
        let top = at(1.);
        let tilt = way([a.cos() * 0.18, a.sin() * 0.18, 1.]);
        let (x, y) = { let x = way(outer([0., 1., 0.2], tilt)); (x, outer(tilt, x)) };
        let phase = i * 31;
        // Rings of the head: out by r and up by z, waved at the rim.
        let ring = |r: f64, z: f64, wave: f64| -> Vec<V3> { (0..seg).map(|j| { let q = TAU * j as f64 / seg as f64; let w = 1. + wave * noise::smooth([(q.cos() * 1.4) as f32, (q.sin() * 1.4) as f32, 0.5], s.seed as u32 ^ phase, [0; 3]) as f64; small(plus(top, plus(times(tilt, z * h), plus(times(x, q.cos() * r * cap * w), times(y, q.sin() * r * cap * w))))) }).collect() };
        let dome = 0.16 + 0.16 * open;
        if part == 0 {
            let n = if level == 0 { 7 } else { 4 };
            let mut rings = vec![vec![small(plus(top, times(tilt, h * dome * squash)))]];
            for j in 1..=n { let t = j as f64 / n as f64; rings.push(ring((t * PI / 2.).sin(), dome * squash * (t * PI / 2.).cos().powf(0.8), 0.14 * t)) }
            // Round its rim and a little under.
            rings.push(ring(0.965, -0.016, 0.14));
            rings.push(ring(0.86, -0.004, 0.12));
            rings.reverse();
            let us: Vec<f32> = (0..rings.len()).map(|j| j as f32 / rings.len() as f32 * cap as f32 * 1.4).collect();
            let vs: Vec<f32> = (0..=seg).map(|j| (TAU * cap * 0.7 * j as f64 / seg as f64) as f32).collect();
            k.rings(&rings, &us, &vs, false);
        } else {
            let n = 7;
            let r = cap * 0.20;
            let mut rings: Vec<Vec<V3>> = (0..=n).map(|j| { let t = j as f64 / n as f64; let c = at(t); let r = r * (1.45 - 0.75 * (t * 1.5).min(1.) + 0.25 * t.powi(6)); (0..seg.min(16)).map(|q| { let q = TAU * q as f64 / seg.min(16) as f64; small(plus(c, [q.cos() * r, q.sin() * r, if j == 0 { -h * 0.03 } else { 0. }])) }).collect() }).collect();
            let vs: Vec<f32> = (0..=seg.min(16)).map(|j| (TAU * r * j as f64 / seg.min(16) as f64) as f32).collect();
            let us: Vec<f32> = (0..=n).map(|j| (h * j as f64 / n as f64) as f32).collect();
            k.rings(&rings, &us, &vs, false);
            rings.clear();
            if level < 2 {
                // Gills: folds from the stem to the rim.
                let g = if level == 0 { 44 } else { 20 };
                let p = |a: f64, r: f64, z: f64| small(plus(top, plus(times(tilt, z * h), plus(times(x, a.cos() * r * cap), times(y, a.sin() * r * cap)))));
                for j in 0..g {
                    let (a, b, c) = (TAU * j as f64 / g as f64, TAU * (j as f64 + 0.5) / g as f64, TAU * (j as f64 + 1.) / g as f64);
                    let v = [p(a, 0.18, 0.03), p(b, 0.18, -0.005), p(c, 0.18, 0.03), p(a, 0.90, 0.004), p(b, 0.90, -0.022), p(c, 0.90, 0.004)].map(|q| k.point(q));
                    let (w, u) = ((TAU * cap * 0.5 / g as f64 / 2.) as f32, (cap * 0.72) as f32);
                    let uv = |q: f32| [[0., q], [0., q + w], [u, q + w], [u, q]];
                    k.quad([v[0], v[1], v[4], v[3]], uv(j as f32 * w * 2.));
                    k.quad([v[1], v[2], v[5], v[4]], uv(j as f32 * w * 2. + w));
                }
            }
        }
    }
    k
}

/// Six-sided crystals out of one root, the largest near upright.
fn crystal(s: &Plant, level: u8) -> Skin {
    let mut d = Dice::new(s.seed, 0xC5);
    let mut k = Skin { hard: true, ..Default::default() };
    for i in 0..s.n {
        let f = i as f64 / s.n as f64;
        let l = s.high * if i == 0 { 1. } else { d.from(0.25, 0.85) * (1. - 0.45 * f) };
        let r = l * d.from(0.09, 0.15);
        let (a, e) = (i as f64 * 2.399_963 + d.from(-0.4, 0.4), if i == 0 { 0.06 } else { 0.25 + 0.85 * f.sqrt() + d.from(-0.12, 0.12) });
        let dir = [a.cos() * e.sin(), a.sin() * e.sin(), e.cos()];
        let foot = [a.cos() * s.wide / 2. * 0.45 * f.sqrt(), a.sin() * s.wide / 2. * 0.45 * f.sqrt(), 0.];
        if level > 1 && l < s.high * 0.4 { continue }
        let y = upright(dir);
        let x = outer(dir, y);
        let turn = d.from(0., TAU);
        // No two of its sides are alike, and its point sits off its middle.
        let sides: Vec<f64> = (0..6).map(|_| d.from(0.82, 1.12)).collect();
        let point = plus(foot, plus(times(dir, l), plus(times(x, r * d.from(-0.3, 0.3)), times(y, r * d.from(-0.3, 0.3)))));
        let ends: Vec<f64> = (0..6).map(|_| d.from(0.70, 0.80)).collect();
        let ring = |t: f64, w: f64, slant: bool| -> Vec<V3> { (0..6).map(|j| { let q = turn + TAU * j as f64 / 6.; let up = if slant { l * ends[j] } else { l * t }; small(plus(foot, plus(times(dir, up), plus(times(x, q.cos() * r * w * sides[j]), times(y, q.sin() * r * w * sides[j]))))) }).collect() };
        let rings = [ring(-0.12, 0.8, false), ring(0.25, 0.97, false), ring(0., 1., true), vec![small(point)]];
        let vs: Vec<f32> = (0..=6).map(|j| (j as f64 * r) as f32).collect();
        k.rings(&rings, &[0., (l * 0.37) as f32, (l * 0.87) as f32, (l * 1.12) as f32], &vs, false);
        let flat: Vec<[f64; 2]> = (0..6).map(|j| { let q = turn + TAU * j as f64 / 6.; [q.cos() * sides[j], q.sin() * sides[j]] }).collect();
        let flat: Vec<[f64; 2]> = flat.iter().map(|p| p.map(|x| x * r)).collect();
        k.cap(&rings[0], &flat, false);
    }
    k
}

pub fn plant(s: &Plant, part: u8, level: u8) -> Result<Mesh, String> {
    let m = match s.kind.as_str() {
        "grass" | "reed" => grass(s, level).mesh(),
        "fern" => fern(s, level).mesh(),
        "ivy" => {
            let on = crate::model::thinned(s.on.as_ref().ok_or("ivy needs something to climb")?, &Default::default(), 60_000)?;
            let (k, l) = ivy(s, &on, level);
            if part == 0 { if k.tris.is_empty() { l.mesh() } else { k.mesh() } } else { l.mesh() }
        }
        "meadow" => super::meadow::meadow(s, part, level).mesh(),
        "roots" | "stump" => roots(s, level).mesh(),
        "mushroom" => mushroom(s, part, level).mesh(),
        k if super::bed::KINDS.contains(&k) => super::bed::bed(s, part, level),
        _ => crystal(s, level).mesh(),
    };
    if m.faces() == 0 { return Err(format!("the {} came to nothing; make it larger", s.kind)) }
    Ok(m)
}
