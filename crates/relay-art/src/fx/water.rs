//! Water in the air, as a surface that light goes through: a splash (a crown that rises, breaks into fingers and falls,
//! a jet after it, drops, rings that run out) and a ribbon of water along a path, with drops beside it.
//!
//! What was thrown flies as thrown things do, so a splash of a metre takes longer than one of a hand.

use super::ask::Kind;
use super::curve::{ends, Curve};
use super::flying::Solid;
use super::noise::{luck, step, Noise};
use super::Now;
use crate::render::material::Material;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::Mesh;
use std::f32::consts::{PI, TAU};

const G: f32 = 9.81;

/// Faces with the ways of their corners, put together.
#[derive(Default)]
struct Skin {
    at: Vec<V3>,
    tris: Vec<[u32; 3]>,
}

impl Skin {
    /// Rows of points that go round, one after another, closed at both ends: a tube, a drop.
    fn tube(&mut self, rows: &[Vec<V3>]) {
        let (n, from) = (rows[0].len() as u32, self.at.len() as u32);
        rows.iter().for_each(|r| self.at.extend(r));
        for i in 0..rows.len() as u32 - 1 {
            for j in 0..n {
                let (a, b) = (from + i * n + j, from + i * n + (j + 1) % n);
                self.tris.extend([[a, b, b + n], [a, b + n, a + n]]);
            }
        }
        let mid = |r: &[V3]| mul(r.iter().fold([0.; 3], |a, p| add(a, *p)), 1. / n as f32);
        let (a, b) = (self.at.len() as u32, self.at.len() as u32 + 1);
        self.at.extend([mid(&rows[0]), mid(&rows[rows.len() - 1])]);
        let last = from + (rows.len() as u32 - 1) * n;
        for j in 0..n {
            let k = (j + 1) % n;
            self.tris.extend([[a, from + k, from + j], [b, last + j, last + k]]);
        }
    }

    /// Rows that go round and come back to the first of them: a ring.
    fn ring(&mut self, rows: &[Vec<V3>]) {
        let (n, m, from) = (rows[0].len() as u32, rows.len() as u32, self.at.len() as u32);
        rows.iter().for_each(|r| self.at.extend(r));
        for i in 0..m {
            for j in 0..n {
                let (a, b) = (from + i * n + j, from + i * n + (j + 1) % n);
                let on = |x: u32| if i + 1 == m { x - i * n } else { x + n };
                self.tris.extend([[a, b, on(b)], [a, on(b), on(a)]]);
            }
        }
    }

    /// A drop, drawn out by as much as it is fast.
    fn drop(&mut self, p: V3, r: f32, v: V3, fine: bool) {
        let fast = len(v);
        let up = if fast > 1e-3 { unit(v) } else { [0., 0., 1.] };
        let u = unit(cross(up, if up[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }));
        let w = cross(up, u);
        let long = 1. + (fast * 0.09).min(0.5);
        let (n, m) = if fine { (16, 9) } else { (8, 5) };
        let rows: Vec<Vec<V3>> = (1..m).map(|i| {
            let th = PI * i as f32 / m as f32;
            // Fuller ahead, thinner behind.
            let (z, k) = (-th.cos() * long, th.sin() / long.sqrt() * (1. + 0.12 * -th.cos()));
            (0..n).map(|j| { let (s, c) = (TAU * j as f32 / n as f32).sin_cos(); add(p, mul(add(mul(up, z), add(mul(u, c * k), mul(w, s * k))), r)) }).collect()
        }).collect();
        self.tube(&rows);
    }

    fn mesh(self) -> Mesh {
        let mut face = vec![[0f32; 3]; self.at.len()];
        for t in &self.tris {
            let [a, b, c] = t.map(|i| self.at[i as usize]);
            let w = cross(sub(b, a), sub(c, a));
            t.iter().for_each(|i| face[*i as usize] = add(face[*i as usize], w));
        }
        let ways: Vec<V3> = self.tris.iter().flatten().map(|i| { let w = face[*i as usize]; if dot(w, w) > 0. { unit(w) } else { [0., 0., 1.] } }).collect();
        let mut m = Mesh::from_triangles(self.at, &self.tris);
        m.set_layer("normal", relay_mesh::Domain::Corner, relay_mesh::Data::V3(ways.into()));
        m
    }
}

/// What it is made of: clear, and as deep a colour as is asked for, a hand's breadth of it.
fn water(n: &Now, thick: f32) -> Material {
    let c = n.ask.ramp[1];
    Material { name: n.ask.name.clone(), color: [1.; 3], rough: 0.01, glass: 1., ior: 1.33, absorb: c.map(|c| -c.clamp(0.004, 0.995).ln() / thick), ..Material::default() }
}

/// How a splash as wide as `size` goes: how fast its crown is thrown up, and how long all of it takes.
struct Goes {
    up: f32,
    out: f32,
    /// How long the crown is being thrown.
    feeds: f32,
    /// When the jet starts, and how fast.
    jet: f32,
    leaps: f32,
}

impl Goes {
    fn of(size: f32) -> Goes {
        let up = (2. * G * size * 0.62).sqrt();
        let flies = 2. * up / G;
        Goes { up, out: size * 0.5 / flies * 0.72, feeds: flies * 0.62, jet: flies * 0.62, leaps: up * 0.95 }
    }
}

/// How long a splash as wide as this takes, until its last drops are down.
pub fn lasts(size: f32) -> f32 {
    let g = Goes::of(size);
    ((g.jet + 2. * g.leaps * 1.12 / G) * 1.05).clamp(0.5, 30.)
}

/// When it is at its best: what a still picture shows.
fn prime(size: f32) -> f32 {
    let g = Goes::of(size);
    g.up / G * 0.86
}

fn crown(s: &mut Skin, foot: V3, size: f32, [t, mid]: [f32; 2], g: &Goes, seed: u32) {
    const ROUND: usize = 168;
    const HIGH: usize = 18;
    let flies = 2. * g.up / G;
    if mid <= 0.02 * flies || mid >= flies * 1.02 { return }
    let t = t.max(1e-4);
    let noise = Noise::new(seed ^ 0x6372, 0., 1.);
    let fingers = 13 + (luck(seed, 1, 1) * 7.) as i32;
    let turn = TAU * luck(seed, 1, 2);
    let shift: Vec<f32> = (0..fingers).map(|i| (luck(seed, 2, i as u32) - 0.5) * 0.75).collect();
    let height: Vec<f32> = (0..fingers).map(|i| 0.55 + 0.6 * luck(seed, 3, i as u32)).collect();
    // How near the middle of a finger a place round it is, and how large that finger.
    let finger = |th: f32| -> f32 {
        let x = (th / TAU).rem_euclid(1.) * fingers as f32;
        let i = x as i32;
        (-1..=1).map(|d| { let k = (i + d).rem_euclid(fingers) as usize; let off = x - (i + d) as f32 - 0.5 - shift[k]; height[k] * (-(off * off) * 9.).exp() }).fold(0f32, f32::max)
    };
    let a = size * 0.17;
    let aged = t / flies;
    // The rim draws back between its fingers, and at last they are all there is.
    let back = 0.10 + 0.95 * step(0.35, 0.98, aged);
    let born = |k: f32| -> f32 { let last = t.min(g.feeds); last * (1. - k) };
    let place = |th: f32, k: f32| -> (V3, V3) {
        let e = born(k);
        let age = t - e;
        let (c, sn) = (th.cos(), th.sin());
        let wob = noise.at([c * 1.6 + 3., sn * 1.6 + 5., 7.]);
        let fine = noise.at([c * 5. + 3., sn * 5. + 9., 2. + k * 2.]);
        let slow = (1. - (e / g.feeds) * 0.86).max(0.);
        let up = g.up * slow.powf(0.75) * (1. + 0.12 * wob);
        let out = g.out * (0.75 + 0.5 * slow) * (1. + 0.16 * wob);
        let r = a * (0.55 + 0.75 * (e / g.feeds).sqrt()) + out * age * (1. + 0.05 * fine) + 0.10 * size * (age / flies).powi(2);
        let z = up * age - G * age * age / 2.;
        ([r, z, 0.], [out, up - G * age, 0.])
    };
    let mut inner: Vec<Vec<V3>> = Vec::new();
    let mut outer: Vec<Vec<V3>> = Vec::new();
    for i in 0..=HIGH {
        let k = i as f32 / HIGH as f32;
        let (mut a, mut b) = (Vec::with_capacity(ROUND), Vec::with_capacity(ROUND));
        for j in 0..ROUND {
            let th = TAU * j as f32 / ROUND as f32;
            let f = finger(th + turn);
            let top = (1. - back * (1. - f.min(1.))).clamp(0.02, 1.);
            let q = k * top;
            let (p, _) = place(th, q);
            let (p1, _) = place(th, (q + 0.02).min(1.));
            let (p0, _) = place(th, (q - 0.02).max(0.));
            let along = [p1[0] - p0[0], p1[1] - p0[1]];
            let l = along[0].hypot(along[1]).max(1e-9);
            let side = [along[1] / l, -along[0] / l];
            // Thick where it leaves the water, a film above, a bead along its rim, and more of it in the fingers.
            let rim = (-((1. - k) * HIGH as f32 / 1.6).powi(2)).exp();
            let wide = size * (0.0045 + 0.016 * (1. - q).powi(4) + rim * (0.004 + 0.0085 * f) + 0.0035 * f * q) * (1. - 0.45 * step(0.5, 1., aged));
            // Fingers lean out, and draw together toward their ends.
            let lean = size * 0.05 * f * q * q;
            let end = if i == HIGH { 0.25 } else { 1. };
            let (c, sn) = (th.cos(), th.sin());
            let z = p[1].max(-0.004 * size);
            let put = |o: f32| -> V3 { let r = p[0] + lean + side[0] * wide * o * end; add(foot, [r * c, r * sn, z + side[1] * wide * o * end]) };
            a.push(put(-1.));
            b.push(put(1.));
        }
        inner.push(a);
        outer.push(b);
    }
    // Up its outside and down its inside: round about it is a ring.
    let rows: Vec<Vec<V3>> = outer.into_iter().chain(inner.into_iter().rev()).collect();
    s.ring(&rows);
}

fn jet(s: &mut Skin, foot: V3, size: f32, [t, mid]: [f32; 2], g: &Goes, seed: u32) {
    let [t, mid] = [(t - g.jet).max(1e-4), mid - g.jet];
    let flies = 2. * g.leaps / G;
    if mid <= 0.03 * flies || mid >= flies { return }
    let high = (g.leaps * t - G * t * t / 2.).max(0.);
    let lean = [(luck(seed, 5, 1) - 0.5) * 0.14, (luck(seed, 5, 2) - 0.5) * 0.14];
    let base = size * 0.075 * (1. - 0.35 * t / flies);
    let neck = 0.32 + 0.5 * step(0.5, 0.95, t / flies);
    const M: usize = 26;
    let rows: Vec<Vec<V3>> = (0..=M).map(|i| {
        let x = i as f32 / M as f32;
        // Wide at its foot, a neck, a head that is a drop nearly.
        let head = 0.62 * (1. - ((x - 0.90) / 0.10).powi(2)).max(0.).sqrt();
        let r = base * (1.7 * (-x * 6.5).exp() + (0.55 * (1. - x * neck * 1.3)).max(0.10) * step(1.0, 0.86, x) + head * step(0.8, 0.9, x) * (0.75 + 0.25 * step(0.2, 0.6, t / flies)));
        let r = if i == M { base * 0.05 } else { r * (1. + 0.10 * (x * 19. + t * 30.).sin() * step(0.1, 0.4, x)) };
        (0..20).map(|j| { let (sn, c) = (TAU * j as f32 / 20.).sin_cos(); add(foot, [r * c + lean[0] * high * x * x, r * sn + lean[1] * high * x * x, high * x - 0.003 * size * (i == 0) as u32 as f32]) }).collect()
    }).collect();
    s.tube(&rows);
}

/// Everything of a splash `t` seconds after something fell in, of a picture whose middle is at `mid`: what there is
/// then there is at each of its moments, so that they have the same faces.
fn splash(n: &Now, t: f32, mid: f32) -> Skin {
    let a = n.ask;
    let (size, foot) = (a.size, n.mid().at[0]);
    let g = Goes::of(size);
    let mut s = Skin::default();
    crown(&mut s, foot, size, [t, mid], &g, a.seed);
    jet(&mut s, foot, size, [t, mid], &g, a.seed);
    // Drops: off the fingers' ends as they fly, a few off the jet.
    let flies = 2. * g.up / G;
    let many = (110. * a.sparks) as u32;
    for i in 0..many {
        let u = |k: u32| luck(a.seed ^ 0x6472, i, k);
        let of_jet = i % 12 == 11;
        let (from, th) = (if of_jet { g.jet + 0.1 * flies * u(1) } else { flies * (0.02 + 0.42 * u(1) * u(1)) }, TAU * u(2));
        if mid <= from { continue }
        let k = 0.72 + 0.62 * u(3);
        let (up, out) = if of_jet { (g.leaps * (1.02 + 0.10 * u(3)), g.out * 0.25 * u(4)) } else { (g.up * k * (1. - 0.5 * from / flies), g.out * (0.8 + 1.5 * u(4))) };
        let r0 = if of_jet { 0. } else { size * 0.15 + out * from };
        let z = |age: f32| (if of_jet { 0. } else { up * from * 0.6 }) + up * age - G * age * age / 2.;
        let r = size * (0.0035 + 0.0135 * u(5).powi(3)) * if of_jet { 1.6 } else { 1. };
        if z(mid - from) < -r { continue }
        let age = t - from;
        let way = [th.cos(), th.sin()];
        let far = r0 + out * age;
        s.drop(add(foot, [way[0] * far, way[1] * far, z(age)]), r, [way[0] * out, way[1] * out, up - G * age], n.pixel(foot) * 9. < r);
    }
    // Rings that run out over what it fell on.
    if a.rings > 0 {
        for i in 0..a.rings {
            let from = flies * 0.28 * i as f32;
            if mid - from <= 0.02 { continue }
            let age = (t - from).max(0.01);
            let r = size * 0.2 + (size * 1.1).sqrt() * 0.62 * age;
            let high = size * 0.020 * (-age * 1.9 / size.sqrt()).exp() * step(0., 0.1, age) * step(lasts(size), lasts(size) * 0.55, mid);
            if high < size * 2e-4 { continue }
            let wide = size * (0.045 + 0.03 * age / flies);
            let rows: Vec<Vec<V3>> = (0..14).map(|k| {
                let (o, z) = if k <= 10 { let x = k as f32 / 5. - 1.; (-x, (1. - x * x).powi(2) * high) } else { ((k as f32 - 12.) / 2.5 * 1.0, -high * 0.05) };
                (0..96).map(|j| { let (sn, c) = (TAU * j as f32 / 96.).sin_cos(); add(foot, [(r + o * wide) * c, (r + o * wide) * sn, z + 0.0006 * size]) }).collect()
            }).collect();
            s.ring(&rows);
        }
    }
    s
}

/// A ribbon of water along its path, as it is at a part `ph` of its loop; `mid` is that of the picture's middle.
fn ribbon(n: &Now, ph: f32, mid: f32, at: &[V3]) -> Skin {
    let a = n.ask;
    let way = Curve::new(at, a.bend * 0.25);
    let mut s = Skin::default();
    let (r, long) = (a.size / 2., way.long);
    let u = |k: u32| luck(a.seed ^ 0x7277, 0, k);
    // Waves that run along it a whole number of times in a loop: slow and long, quick and short.
    let runs = |per: f32| -> (f32, f32) { let k = (long / (r * per)).max(0.5); (k, (0.55 * a.speed * a.round * per / 9. / (r * per) * 0.9 * r.max(0.02) / 0.03).round().clamp(1., 60.)) };
    let waves: Vec<(f32, f32, f32, f32, f32)> = [(26., 0.30), (13., 0.20), (7.3, 0.11), (4.1, 0.05)].iter().enumerate().map(|(i, (per, k))| { let (w, t) = runs(*per); (w, t, k * a.wild, TAU * u(i as u32), (u(9 + i as u32) - 0.5) * 2.) }).collect();
    let rows = ((long / (r * 0.22)) as usize).clamp(60, 700);
    let around = 28;
    let twist = a.twist * long / (r * 34.);
    let body: Vec<Vec<V3>> = (0..=rows).map(|i| {
        let x = i as f32 / rows as f32;
        // Drawn out to a point at both ends, longer behind.
        let full = ends(x, (r * 9. / long).min(0.45), (r * 5. / long).min(0.3)).powf(0.7);
        let swell = 1. + waves.iter().map(|w| w.2 * (TAU * (w.0 * x - w.1 * ph) + w.3).sin()).sum::<f32>();
        // It sways about its path, less where it is held.
        let off = |k: f32| (TAU * (long / (r * 31.) * x - k * ph) + TAU * u(20 + k as u32)).sin() * r * 0.55 * a.wild * full;
        let (ox, oy) = (off(1.), off(2.));
        let turn = TAU * (twist * x - ph) + u(30) * TAU;
        (0..around).map(|j| {
            let th = TAU * j as f32 / around as f32;
            let (sn, c) = th.sin_cos();
            let skin = 1. + waves.iter().skip(1).map(|w| 0.55 * w.2 * (TAU * (w.0 * x - w.1 * ph) + w.3 * 1.7 + th * w.4.signum() * (1. + (w.4.abs() * 2.).floor())).sin()).sum::<f32>();
            // Flat as a ribbon is, and turning.
            let (px, py) = (c * 1.25 * skin, sn * 0.72 * skin);
            let k = r * (full * swell).max(0.012);
            let (ts, tc) = turn.sin_cos();
            way.beside(x, ox + (px * tc - py * ts) * k, oy + (px * ts + py * tc) * k)
        }).collect()
    }).collect();
    s.tube(&body);
    // Drops that go with it, thrown off and falling behind.
    let many = (long / (r * 5.) * 2.2 * a.sparks).min(400.) as u32;
    for i in 0..many {
        let u = |k: u32| luck(a.seed ^ 0x6472, i, k);
        let often = 1. + (u(1) * 3.).floor();
        let gone = (mid * often + u(2)).fract();
        if gone * (1. - gone) < 0.01 { continue }
        let gone = (gone + (ph - mid) * often).clamp(0., 1.);
        let life = (4. * gone * (1. - gone)).max(0.01);
        let x = (0.04 + 0.9 * u(3) + 0.16 * (gone - 0.5)).clamp(0., 1.);
        let (sn, c) = (TAU * (u(4) + 0.3 * gone)).sin_cos();
        let off = r * (0.7 + (1.1 + 2.6 * u(5) * u(5)) * gone.sqrt());
        let mut p = way.beside(x, c * off, sn * off);
        p[2] -= r * 1.6 * gone * gone;
        let big = r * (0.05 + 0.22 * u(6).powi(3)) * life.sqrt();
        let v = mul(way.at(x).1[0], 1.5);
        s.drop(p, big, v, n.pixel(p) * 7. < big);
    }
    s
}

/// One of them, at each of these times from the picture's middle.
pub fn solid(n: &Now, offs: &[f32]) -> Option<Solid> {
    let a = n.ask;
    let made: Vec<Skin> = if a.kind == Kind::Splash {
        // The clock begins where a still shows it best.
        let mid = (n.phase() * a.round + prime(a.size)) % a.round * a.speed.max(1e-3);
        offs.iter().map(|o| splash(n, mid + o * a.speed.max(1e-3), mid)).collect()
    } else {
        let (mid, k) = (n.phase(), n.here.len());
        offs.iter().enumerate().map(|(i, o)| ribbon(n, mid + o / a.round, mid, &n.here[if offs.len() < 2 { k / 2 } else { i * (k - 1) / (offs.len() - 1) }].at)).collect()
    };
    (!made[0].tris.is_empty()).then(|| Solid { meshes: made.into_iter().map(Skin::mesh).collect(), mats: vec![water(n, if a.kind == Kind::Splash { a.size * 0.12 } else { a.size * 1.6 })] })
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::fx::{FxAsk, Here};
    use crate::render::eye::Eye;
    use serde_json::json;

    fn skin(more: serde_json::Value, t: f32) -> Skin {
        let a = FxAsk::read(&more, "").unwrap();
        let eye = Eye { at: [0., -4., 1.], right: [1., 0., 0.], up: [0., 0., 1.], back: [0., -1., 0.], half: [0.4, 0.4], off: [0.; 2], flat: false, lens: 0., focus: 4., goes: None };
        let at = if a.kind == Kind::Splash { vec![[0.; 3]] } else { vec![[-1., 0., 1.], [0., 0.2, 1.4], [1., 0., 0.8]] };
        let n = Now { ask: &a, time: 0., open: 0., here: vec![Here { at: at.clone(), past: Vec::new() }], body: Vec::new(), eye: &eye, across: 800, exposure: 1. };
        if a.kind == Kind::Splash { splash(&n, t, t) } else { ribbon(&n, t, t, &at) }
    }

    /// How much is in it: more than nothing when its faces look outward.
    fn holds(s: &Skin) -> f32 {
        s.tris.iter().map(|t| { let [a, b, c] = t.map(|i| s.at[i as usize]); dot(a, cross(b, c)) / 6. }).sum()
    }

    fn closed(s: &Skin) {
        assert!(s.at.iter().flatten().all(|x| x.is_finite()));
        let mut edges = std::collections::HashMap::new();
        for t in &s.tris {
            for (a, b) in [(t[0], t[1]), (t[1], t[2]), (t[2], t[0])] { *edges.entry((a, b)).or_insert(0) += 1 }
        }
        assert!(edges.iter().all(|((a, b), n)| *n == 1 && edges.get(&(*b, *a)) == Some(&1)), "light goes in and does not come out");
    }

    #[test]
    fn a_splash_rises_and_falls_and_is_closed() {
        let size = 0.5;
        let high = |t: f32| { let s = skin(json!({"kind": "splash", "size": size, "sparks": 0, "rings": 0}), t); closed(&s); if s.tris.is_empty() { 0. } else { assert!(holds(&s) > 0., "{t}: {}", holds(&s)); s.at.iter().map(|p| p[2]).fold(0f32, f32::max) } };
        let whole = lasts(size);
        let h: Vec<f32> = [0.05, 0.2, 0.5, 0.98].iter().map(|k| high(k * whole)).collect();
        assert!(h[0] < h[1] && h[1] > 0.4 * size && h[2] > 0.05 * size && h[3] < 0.3 * size, "{h:?}");
        closed(&skin(json!({"kind": "splash", "size": size}), prime(size)));
        // One twice as large takes longer, as it does.
        assert!((lasts(2. * size) / lasts(size) - 2f32.sqrt()).abs() < 0.01);
    }

    #[test]
    fn a_ribbon_keeps_to_its_path_and_meets_itself() {
        let ask = json!({"kind": "water", "at": [0, 0, 0], "to": [1, 0, 0], "size": 0.08, "sparks": 0});
        let (a, b) = (skin(ask.clone(), 0.), skin(ask.clone(), 1.));
        closed(&a);
        assert!(holds(&a) > 0.);
        assert!(a.at.iter().zip(&b.at).all(|(p, q)| len(sub(*p, *q)) < 1e-4), "it is not as it was after its loop");
        let way = Curve::new(&[[-1., 0., 1.], [0., 0.2, 1.4], [1., 0., 0.8]], 0.);
        for p in &a.at {
            let off = (0..=400).map(|i| len(sub(*p, way.at(i as f32 / 400.).0))).fold(f32::MAX, f32::min);
            assert!(off < 0.12, "{off}");
        }
    }
}
