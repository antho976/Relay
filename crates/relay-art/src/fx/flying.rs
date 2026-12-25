//! What the wind carries: leaves, petals, feathers and flakes of ash as things with a face, lit and shaded as all else
//! in the picture; snow, rain and dust as flecks drawn over it.
//!
//! They fill the world, not the picture: so many to a cube of it, the same cubes over and over. Where the camera is
//! only chooses which of them are made, so what is seen in one picture of a film is where it should be in the next.
//! Each goes a whole number of cubes in a loop and turns a whole number of times, so a loop ends as it began.

use super::ask::{FxAsk, Kind};
use super::noise::{luck, step};
use super::{Line, Now};
use crate::render::eye::Eye;
use crate::render::material::Material;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::Mesh;
use std::f32::consts::{PI, TAU};

/// Something of an effect that is a surface: the same faces at each moment of the picture.
pub struct Solid {
    pub meshes: Vec<Mesh>,
    pub mats: Vec<Material>,
}

/// How one kind of thing goes through the air.
struct Way {
    /// Metres a second it sinks, and how unlike each other they are in it.
    falls: f32,
    unlike: f32,
    /// Swings a second, how far aside in its own length, and how far over it leans at the end of one.
    swings: f32,
    aside: f32,
    leans: f32,
    /// How many of them turn over and over instead.
    tumbles: f32,
    /// How much an eddy moves it, in metres.
    stirs: f32,
    /// How many there are in a picture's air.
    many: f32,
    /// The wind it is in when none is told.
    wind: V3,
}

fn way(kind: Kind) -> Way {
    let leaf = Way { falls: 0.95, unlike: 0.35, swings: 0.75, aside: 1.1, leans: 1.05, tumbles: 0.62, stirs: 0.22, many: 120., wind: [1.3, 0.35, 0.] };
    match kind {
        Kind::Petals => Way { falls: 0.7, swings: 1.05, aside: 1.8, leans: 1., tumbles: 0.6, many: 170., wind: [0.8, 0.2, 0.], ..leaf },
        Kind::Feathers => Way { falls: 0.32, unlike: 0.25, swings: 0.42, aside: 0.9, leans: 0.55, tumbles: 0.15, stirs: 0.16, many: 40., wind: [0.2, 0.05, 0.] },
        Kind::Ash => Way { falls: 0.22, unlike: 0.6, swings: 0.6, aside: 2., leans: 1.1, tumbles: 0.6, stirs: 0.3, many: 220., wind: [0.35, 0.1, 0.05] },
        Kind::Snow => Way { falls: 0.95, unlike: 0.35, swings: 0.5, aside: 7., leans: 0., tumbles: 0., stirs: 0.12, many: 900., wind: [0.45, 0.1, 0.] },
        Kind::Rain => Way { falls: 8., unlike: 0.1, swings: 0., aside: 0., leans: 0., tumbles: 0., stirs: 0., many: 1100., wind: [0.7, 0.1, 0.] },
        Kind::Dust => Way { falls: 0.02, unlike: 1., swings: 0.12, aside: 14., leans: 0., tumbles: 0., stirs: 0.1, many: 420., wind: [0.03, 0.01, 0.01] },
        _ => leaf,
    }
}

/// How long one is by itself, in metres, when it is not said.
pub fn usual(kind: Kind) -> f32 {
    match kind { Kind::Petals => 0.019, Kind::Feathers => 0.10, Kind::Ash => 0.007, Kind::Snow => 0.006, Kind::Rain => 0.0016, Kind::Dust => 0.0014, _ => 0.055 }
}

/// Their own colours, each thing somewhere between the three: names, and what each is.
pub const SHADES: &[(&str, [V3; 3])] = &[
    ("autumn", [[0.72, 0.27, 0.02], [0.45, 0.075, 0.012], [0.30, 0.15, 0.03]]),
    ("green", [[0.10, 0.22, 0.03], [0.045, 0.13, 0.018], [0.20, 0.26, 0.04]]),
    ("blossom", [[0.93, 0.58, 0.64], [0.86, 0.38, 0.48], [0.96, 0.82, 0.83]]),
    ("rose", [[0.55, 0.012, 0.03], [0.34, 0.006, 0.016], [0.68, 0.05, 0.07]]),
    ("white", [[0.86, 0.84, 0.80], [0.72, 0.70, 0.66], [0.92, 0.91, 0.89]]),
    ("crow", [[0.018, 0.018, 0.022], [0.010, 0.010, 0.013], [0.035, 0.034, 0.040]]),
    ("grey", [[0.20, 0.19, 0.18], [0.055, 0.052, 0.05], [0.36, 0.35, 0.33]]),
];

/// Which of them a kind has when no colour is told.
pub fn shade(kind: Kind) -> &'static str {
    match kind { Kind::Petals => "blossom", Kind::Feathers | Kind::Snow | Kind::Rain | Kind::Dust => "white", Kind::Ash => "grey", _ => "autumn" }
}

/// One of them, as it is at each moment.
pub struct One {
    pub at: V3,
    /// Metres a second.
    pub speed: V3,
    pub size: f32,
    /// Which it is, for more numbers of its own.
    pub own: u32,
    /// How it lies: along it, across it, and out of its face.
    pub lies: [V3; 3],
    /// How far before the eye.
    pub deep: f32,
}

/// The cube that is the same over and over.
struct Cube {
    side: f32,
    many: u32,
}

/// How far off there is anything of them to see: past what the picture is of, and none smaller than a pixel shows. Of snow
/// over a wide place those near the eye are what is seen of it: finer than a pixel all of it would be nothing.
fn far(a: &FxAsk, eye: &Eye, across: u32) -> f32 {
    let one = eye.pixel(sub(eye.at, eye.back), across);
    if eye.flat { eye.focus * 1.8 } else { (eye.focus * 1.9).min(a.size / (one * match a.kind { Kind::Snow => 0.9, k if small(k) => 0.3, _ => 2.5 }).max(1e-9)) }
}

impl Cube {
    fn new(n: &Now, w: &Way, part: f32, far: f32) -> Cube {
        let a = n.ask;
        let [x, y] = n.eye.half;
        // How much air there is before the camera.
        let air = if n.eye.flat { 4. * x * y * far } else { 4. * x * y * far.powi(3) / 3. };
        let lasts = w.falls * a.speed.max(0.05) * a.round;
        // It sinks through two of them in a loop or more, so that they need not all go alike; and a cube has a few.
        let much = w.many * part * a.many / air.max(1e-9);
        let side = (far * 0.6).min(lasts / 2.).max(far * 0.1).max((3. / much.max(1e-12)).cbrt().min(far)).max(a.size * 6.);
        let many = much * side.powi(3);
        Cube { side, many: (many.round() as u32).clamp(1, 6000) }
    }
}

/// How one of them is laid out over the world: at the corners of a leaning box, no other's leaning so. In the same
/// upright cubes they would stand in rows for all to see.
struct Net {
    by: [V3; 3],
    /// What says how many of each of those a place is.
    back: [V3; 3],
}

impl Net {
    /// As large as a cube `l` a side, by seven numbers of its own.
    fn new(l: f32, u: [f32; 7]) -> Net {
        let (s, c) = (TAU * u[0]).sin_cos();
        let side = |i: usize| u[i] - 0.5;
        let by = [mul([c, s, 0.7 * side(3)], 0.8 + 0.5 * u[1]), mul([-s, c, 0.7 * side(4)], 0.8 + 0.5 * u[2]), [0.9 * side(5), 0.9 * side(6), 1.]];
        let k = l / dot(by[0], cross(by[1], by[2])).cbrt();
        let by = by.map(|b| mul(b, k));
        let all = l * l * l;
        Net { by, back: [cross(by[1], by[2]), cross(by[2], by[0]), cross(by[0], by[1])].map(|b| mul(b, 1. / all)) }
    }

    fn at(&self, q: V3) -> V3 {
        std::array::from_fn(|k| (0..3).map(|i| self.by[i][k] * q[i]).sum())
    }

    fn told(&self, p: V3) -> V3 {
        self.back.map(|b| dot(b, p))
    }
}

/// How an eddy moves what is at a place: the same from cube to cube, and after a loop.
fn stir(seed: u32, p: V3, phase: f32, times: f32) -> V3 {
    let mut out = [0f32; 3];
    for i in 0..5u32 {
        let u = |k: u32| luck(seed ^ 0x7374, i, k);
        let m: V3 = std::array::from_fn(|k| (u(k as u32) * 4.99 - 2.5).round());
        let to = unit(cross(if m == [0.; 3] { [0., 0., 1.] } else { m }, [u(4) - 0.5, u(5) - 0.5, u(6) - 0.3]));
        let turn = (times * (1. + 1.5 * u(7))).round().max(1.) * if u(8) < 0.5 { 1. } else { -1. };
        out = add(out, mul(to, (TAU * (dot(m, p) + phase * turn + u(9))).sin() * 0.55));
    }
    out
}

/// All of them that are before the camera at the middle of the picture, or round its place where it has one, as they
/// are `off` seconds from then.
pub fn some(n: &Now, offs: &[f32]) -> Vec<Vec<One>> {
    let far = far(n.ask, n.eye, n.across).max(1e-3);
    let mut out = layer(n, offs, far, 1., 0);
    // Air alike all through would have next to none by the lens: there are more of them near it, large and soft.
    // Not of rain: a drop at the lens is a smear over what is behind it.
    if n.ask.at.is_none() && !n.eye.flat && n.ask.kind != Kind::Rain {
        for (all, more) in out.iter_mut().zip(layer(n, offs, far * 0.36, NEAR, 1 << 16)) { all.extend(more) }
    }
    out
}

/// How many more of them there are near the lens, beside all there are.
const NEAR: f32 = 0.16;

/// Those as far as `far`, `part` of as many as the kind has; `from_own` is the number of the first.
fn layer(n: &Now, offs: &[f32], far: f32, part: f32, from_own: u32) -> Vec<Vec<One>> {
    let a = n.ask;
    let w = way(a.kind);
    let eye = n.eye;
    let cube = Cube::new(n, &w, part, far);
    let l = cube.side;
    let round = a.round;
    let wind = if !a.told { w.wind } else { a.wind };
    // The room it is in when it has a place: so far round it.
    let room = a.at.is_some().then(|| (n.mid().at[0], a.wide));
    // The box of the world that the camera looks into, or the room.
    let corners: Vec<V3> = match room {
        Some((c, r)) => (0..8).map(|i| std::array::from_fn(|k| c[k] + if i >> k & 1 == 1 { r } else { -r })).collect(),
        None => [0.02f32, 1.].iter().flat_map(|d| (0..4).map(move |i| { let z = far * d; let k = if eye.flat { 1. } else { z }; let s = |b: bool| if b { 1.08 } else { -1.08 }; add(add(eye.at, mul(eye.back, -z)), add(mul(eye.right, eye.half[0] * k * s(i & 1 == 1)), mul(eye.up, eye.half[1] * k * s(i & 2 == 2)))) })).collect(),
    };
    let whole = |x: f32| x.round();
    let phase = |off: f32| n.phase() + off / round;
    let mut out: Vec<Vec<One>> = offs.iter().map(|_| Vec::new()).collect();
    if a.many <= 0. { return out }
    for i in from_own..from_own + cube.many {
        let u = |k: u32| luck(a.seed ^ 0x666c_7969, i, k);
        let net = Net::new(l, [u(22), u(23), u(24), u(25), u(26), u(27), u(28)]);
        let ends: Vec<V3> = corners.iter().map(|c| net.told(*c)).collect();
        let edge = |max: bool| -> [i32; 3] { std::array::from_fn(|k| { let v = ends.iter().map(|c| c[k]); if max { v.fold(f32::MIN, f32::max).floor() as i32 } else { v.fold(f32::MAX, f32::min).floor() as i32 } }) };
        let (from, to) = (edge(false), edge(true));
        // Whole cubes in a loop, each way.
        let mine = 1. + w.unlike * (2. * u(3) - 1.);
        let v: V3 = std::array::from_fn(|k| (wind[k] * (0.75 + 0.5 * u(4 + k as u32)) - if k == 2 { w.falls * mine } else { 0. }) * a.speed * round);
        let v = net.told(v);
        let mut goes: V3 = std::array::from_fn(|k| whole(v[k] + (u(7 + k as u32) - 0.5) * 0.8));
        if w.falls > 0.1 && net.at(goes)[2] >= 0. { goes[2] -= 1. }
        let first: V3 = std::array::from_fn(|k| u(k as u32));
        let size = a.size * (0.6 + 0.75 * u(10).powf(1.5));
        let swing = whole(w.swings * a.speed * round * (0.7 + 0.6 * u(11))).max(if w.swings > 0. { 1. } else { 0. });
        let tumbles = u(12) < w.tumbles;
        let (yaw, yaws) = (TAU * u(13), whole((u(14) - 0.5) * round * 0.5 * a.speed));
        let over = whole(round * a.speed * (0.8 + 1.1 * u(15))).max(1.) * if u(16) < 0.5 { 1. } else { -1. };
        let lie = (u(17) - 0.5) * 0.7;
        // As it is at a part of its loop, in the cube it is in at the middle of the picture, from that cube's corner.
        let at = |ph: f32| -> (V3, [V3; 3]) {
            let p: V3 = std::array::from_fn(|k| first[k] + goes[k] * ph);
            let g = stir(a.seed, p, ph, 0.25 * round * a.speed);
            let th = TAU * (swing * ph + u(18));
            let (s, c) = (yaw + TAU * yaws * ph).sin_cos();
            let (ahead, side) = ([c, s, 0.], [-s, c, 0.]);
            let k = if tumbles { 0.35 } else { 1. };
            // Out and up at the end of each swing, down through its middle.
            let mut q = add(net.at(p), mul(g, w.stirs * a.wild));
            q = add(q, mul(side, th.sin() * w.aside * size * k * a.wild.min(1.6)));
            q[2] += (2. * th).cos() * -0.16 * w.aside * size * k;
            let turn = if tumbles { TAU * (over * ph + u(19)) } else { th.sin() * w.leans * (0.6 + 0.7 * u(20)) + lie };
            let (ts, tc) = turn.sin_cos();
            let nose = lie * 0.8 + if tumbles { 0.25 * th.sin() } else { 0.22 * (th + 0.9).cos() };
            let (ns, nc) = nose.sin_cos();
            // Along it, nose up or down; then over about that.
            let x = [ahead[0] * nc, ahead[1] * nc, ns];
            let up = [-ahead[0] * ns, -ahead[1] * ns, nc];
            (q, [x, add(mul(side, tc), mul(up, ts)), add(mul(up, tc), mul(side, -ts))])
        };
        let mid = at(phase(0.));
        let home: V3 = net.at(net.told(mid.0).map(f32::floor));
        let each: Vec<(V3, [V3; 3])> = offs.iter().map(|o| at(phase(*o))).collect();
        let next = at(phase(1e-3));
        let speed = mul(sub(next.0, mid.0), 1e3);
        for cz in from[2]..=to[2] {
            for cy in from[1]..=to[1] {
                for cx in from[0]..=to[0] {
                    let corner = net.at([cx as f32, cy as f32, cz as f32]);
                    let p = add(sub(mid.0, home), corner);
                    let q = sub(p, eye.at);
                    let deep = -dot(q, eye.back);
                    let k = if eye.flat { 1. } else { deep };
                    // Not in the lens, nor so large in the picture that there is nothing else.
                    if deep < (size * 6.).max(far * 0.05) || deep > far { continue }
                    let reach = size * 1.2;
                    if dot(q, eye.right).abs() > eye.half[0] * k + reach || dot(q, eye.up).abs() > eye.half[1] * k + reach { continue }
                    if room.is_some_and(|(c, r)| len(sub(p, c)) > r * (0.75 + 0.25 * u(21))) { continue }
                    let own = i;
                    for (o, (at, lies)) in out.iter_mut().zip(&each) {
                        o.push(One { at: add(sub(*at, home), corner), speed, size, own, lies: *lies, deep });
                    }
                }
            }
        }
    }
    out
}

// ------------------------------------------------------------------ what they look like

/// A face of one, laid out flat: along it (0 at its stem, 1 at its tip) and across it, how it is bent out of the flat,
/// and how light it is there; its triangles.
#[derive(Default)]
struct Cut {
    at: Vec<[f32; 2]>,
    /// How far from its middle rib toward its edge.
    out: Vec<f32>,
    tris: Vec<[u32; 3]>,
}

impl Cut {
    /// Strips across, as wide as `half` says at each of `n` places along, `across` faces from side to side.
    fn strips(n: usize, across: usize, half: impl Fn(f32, f32) -> f32) -> Cut {
        let mut c = Cut::default();
        for i in 0..=n {
            let s = i as f32 / n as f32;
            for j in 0..=across {
                let y = j as f32 / across as f32 * 2. - 1.;
                c.at.push([s, y * half(s, y.signum())]);
                c.out.push(y.abs());
            }
        }
        let w = across as u32 + 1;
        for i in 0..n as u32 {
            for j in 0..across as u32 {
                let a = i * w + j;
                c.tris.extend([[a, a + w, a + w + 1], [a, a + w + 1, a + 1]]);
            }
        }
        c
    }

    /// A star of lobes, as a maple's: its outline by how far it is from its middle each way round.
    fn round(n: usize, middle: [f32; 2], edge: impl Fn(f32) -> f32) -> Cut {
        let mut c = Cut { at: vec![middle], out: vec![0.], tris: Vec::new() };
        for (ring, k) in [0.5f32, 1.].iter().enumerate() {
            for i in 0..n {
                let th = TAU * i as f32 / n as f32;
                let r = edge(th) * k;
                c.at.push([middle[0] - r * th.cos(), middle[1] + r * th.sin()]);
                c.out.push(*k);
                let (a, b) = (1 + (ring * n + i) as u32, 1 + (ring * n + (i + 1) % n) as u32);
                if ring == 0 { c.tris.push([0, b, a]) } else { let m = n as u32; c.tris.extend([[a - m, b - m, b], [a - m, b, a]]) }
            }
        }
        c
    }

    fn stem(mut self, long: f32, thick: f32) -> Cut {
        let a = self.at.len() as u32;
        for i in 0..=3 {
            let s = 0.03 - long * i as f32 / 3.;
            for y in [-thick, thick] { self.at.push([s, y]); self.out.push(0.) }
        }
        for i in 0..3 { let b = a + i * 2; self.tris.extend([[b, b + 1, b + 3], [b, b + 3, b + 2]]) }
        self
    }
}

/// A maple's outline: how far its edge is from where its ribs meet, `th` from its stem round.
fn maple(th: f32) -> f32 {
    // Where its five lobes point, how long each is, how wide.
    let lobes = [(PI, 0.60, 0.36), (2.16, 0.53, 0.33), (4.12, 0.53, 0.33), (1.20, 0.35, 0.30), (5.08, 0.35, 0.30)];
    let mut r = 0.2f32;
    for (at, long, wide) in lobes {
        let d = (th - at).abs() / wide;
        if d < 1.6 {
            // A point, with a tooth on either side of it.
            let tooth = 0.14 * (1. - ((d - 0.62).abs() / 0.2).min(1.));
            r = r.max(long * ((1. - d * 0.92).max(0.) + tooth).max(0.24 * (1.6 - d)));
        }
    }
    r
}

/// What one of a kind is cut like, by its own number.
fn cut(kind: Kind, own: u32, near: bool) -> Cut {
    let u = |k: u32| luck(0x6375_7421, own, k);
    match kind {
        Kind::Petals => {
            let (wide, notch) = (0.36 + 0.08 * u(1), if u(2) < 0.7 { 0.09 } else { 0. });
            let mut c = Cut::strips(if near { 8 } else { 5 }, 4, |s, _| wide * (0.16 + 0.84 * step(0., 0.62, s)) * (1. - ((s - 0.55).max(0.) / 0.45).powi(2) * 0.72).max(0.).sqrt());
            // Cleft at its tip.
            for (p, o) in c.at.iter_mut().zip(&c.out) { p[0] -= notch * (1. - o) * step(0.75, 1., p[0]) + 0.05 * o * step(0.7, 1., p[0]) }
            c
        }
        Kind::Feathers => {
            let (wide, lean) = (0.085 + 0.03 * u(1), 0.25 + 0.5 * u(2));
            let splits = [0.35 + 0.2 * u(3), 0.6 + 0.2 * u(4), 0.45 + 0.4 * u(5)];
            Cut::strips(if near { 44 } else { 16 }, 4, |s, side| {
                let vane = step(0.1, 0.24, s) * (1. - ((s - 0.45).max(0.) / 0.55).powf(2.6)).max(0.).powf(0.6);
                // One side of it narrower, here and there parted, loose and downy at its foot.
                let part = splits.iter().map(|x| 0.45 * (1. - ((s - x) / 0.02).abs()).max(0.)).fold(0f32, f32::max);
                let down = 0.3 * (1. - step(0.15, 0.4, s)) * ((s * 160. + side * 40.).sin() * 0.5 + 0.5);
                0.006 * (1. - s) + wide * vane * if side < 0. { 1. - 0.6 * lean } else { 1. } * (1. - part - down * vane)
            })
        }
        Kind::Ash => {
            let r: Vec<f32> = (0..9).map(|k| 0.22 + 0.32 * u(10 + k)).collect();
            Cut::round(9, [0.5, 0.], |th| r[(th / TAU * 9.).round() as usize % 9])
        }
        _ => match (u(1) * 100.) as u32 {
            0..=44 => Cut::round(if near { 60 } else { 30 }, [0.36, 0.], |th| maple(th) * (0.9 + 0.2 * u(4))).stem(0.42, 0.011),
            45..=69 => {
                // Lobed all along, as an oak's.
                let wide = 0.27 + 0.05 * u(2);
                Cut::strips(if near { 28 } else { 14 }, 4, |s, side| wide * (s * 1.06).min(1.).powf(0.75) * (1. - s.powi(5)).max(0.).sqrt() * 1.25 * (0.72 + 0.28 * (s * 26. + side * 0.6).sin())).stem(0.16, 0.012)
            }
            _ => {
                let (wide, full) = (0.25 + 0.1 * u(2), 0.75 + 0.35 * u(3));
                Cut::strips(if near { 20 } else { 10 }, 4, |s, _| wide * (PI * s.powf(full)).sin().max(0.) * if near { 1. + 0.05 * (s * 90.).sin() } else { 1. }).stem(0.24, 0.011)
            }
        },
    }
}

/// How far out of its flat a place of one is: curled along it, and up or down to its edges.
fn bent(kind: Kind, own: u32, s: f32, y: f32) -> f32 {
    let u = |k: u32| luck(0x6265_6e74, own, k);
    let side = |k: u32| u(k) * 2. - 1.;
    match kind {
        Kind::Petals => 1.5 * (0.6 + 0.6 * u(1)) * y * y + 0.28 * (0.5 + u(2)) * (s - 0.45).powi(2) + 0.06 * side(3) * y,
        Kind::Feathers => 0.34 * (0.6 + 0.7 * u(1)) * (s - 0.35).powi(2) * 1.4 - 1.6 * y * y,
        Kind::Ash => 0.8 * side(1) * (s - 0.5).powi(2) + 0.9 * side(2) * y * y + 0.5 * side(3) * y * (s - 0.5),
        _ => (0.3 + 0.7 * u(1)) * y.abs() * 0.4 + 0.5 * side(2) * (s - 0.4).powi(2) + 0.3 * side(3) * y * (s - 0.4) + 0.025 * ((s * 11. + own as f32).sin() + (y * 14.).cos()),
    }
}

/// Its colour at a place of it.
fn color(kind: Kind, ramp: &[V3; 3], own: u32, s: f32, out: f32) -> V3 {
    let u = |k: u32| luck(0x636f_6c6f, own, k);
    let mix = |a: V3, b: V3, t: f32| -> V3 { std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t) };
    let base = if u(1) < 0.5 { mix(ramp[0], ramp[1], u(2)) } else { mix(ramp[0], ramp[2], u(2)) };
    let base = mul(base, 0.8 + 0.4 * u(3));
    match kind {
        // Deeper where it was held.
        Kind::Petals => mix(ramp[1], base, 0.25 + 0.75 * step(0., 0.45, s)),
        // Its rib is pale, and its foot.
        Kind::Feathers => mix(mul(ramp[2], 1.04), base, 0.25 + 0.75 * step(0., 0.25, out) * step(0.05, 0.3, s)),
        Kind::Ash => mul(base, 0.8 + 0.4 * out),
        // Ribs lighter; its edge and tip gone brown.
        _ => { let c = mix(mix(base, ramp[0], 0.3), base, step(0., 0.18, out)); mul(mix(c, mul(ramp[2], 0.7), 0.55 * u(4) * step(0.6, 1., out) * step(0.3, 1., s)), 1. + 0.25 * (1. - step(0., 0.1, out))) }
    }
}

/// Those that have a face, as one mesh a moment.
pub fn solid(n: &Now, offs: &[f32]) -> Option<Solid> {
    let a = n.ask;
    let all = some(n, offs);
    let mid = &all[all.len() / 2];
    if mid.is_empty() { return None }
    let cuts: Vec<Cut> = mid.iter().map(|o| cut(a.kind, o.own, n.pixel(o.at) < o.size / 34.)).collect();
    let meshes = all.iter().map(|some| {
        let (mut points, mut tris, mut ways, mut tints) = (Vec::new(), Vec::<[u32; 3]>::new(), Vec::new(), Vec::new());
        for (o, c) in some.iter().zip(&cuts) {
            let base = points.len() as u32;
            let [x, y, z] = o.lies;
            let mine: Vec<V3> = c.at.iter().map(|p| {
                let h = bent(a.kind, o.own, p[0], p[1]);
                add(o.at, mul(add(add(mul(x, p[0] - 0.45), mul(y, p[1])), mul(z, h)), o.size))
            }).collect();
            let mut face = vec![[0f32; 3]; mine.len()];
            for t in &c.tris {
                let [p, q, r] = t.map(|i| mine[i as usize]);
                let w = cross(sub(q, p), sub(r, p));
                t.iter().for_each(|i| face[*i as usize] = add(face[*i as usize], w));
            }
            for t in &c.tris {
                tris.push(t.map(|i| base + i));
                for i in t {
                    ways.push(unit(face[*i as usize]));
                    let k = color(a.kind, &a.ramp, o.own, c.at[*i as usize][0], c.out[*i as usize]);
                    tints.push([(k[0].clamp(0., 1.) * 255.) as u8, (k[1].clamp(0., 1.) * 255.) as u8, (k[2].clamp(0., 1.) * 255.) as u8, 255]);
                }
            }
            points.extend(mine);
        }
        let mut m = Mesh::from_triangles(points, &tris);
        m.set_layer("normal", relay_mesh::Domain::Corner, relay_mesh::Data::V3(ways.into()));
        m.set_layer("color", relay_mesh::Domain::Corner, relay_mesh::Data::Rgba8(tints.into()));
        m
    }).collect();
    let (rough, over, sheen) = match a.kind { Kind::Petals => (0.55, 0.45, 0.10), Kind::Feathers => (0.6, 0.35, 0.25), Kind::Ash => (0.95, 0.05, 0.), _ => (0.5, 0.35, 0.) };
    let mat = Material { name: a.name.clone(), color: [1.; 3], rough, over, sheen: [sheen; 3], tint: true, ..Material::default() };
    Some(Solid { meshes, mats: vec![mat] })
}

// ------------------------------------------------------------------ flecks

/// Small ones, drawn over the picture where they are, at each of its moments: `c` is how much of the light there each
/// gives back ([`super::Glows::lit`]).
pub fn flecks(n: &Now) -> Vec<Vec<Line>> {
    let a = n.ask;
    // Snow is white and thick; a drop of rain is a lens, and shows the sky; dust is seen where light is behind it.
    let (hides, gives) = match a.kind { Kind::Snow => (0.92, 2.2), Kind::Rain => (0.10, 0.9), _ => (0.12, 5.) };
    let offs: Vec<f32> = (0..n.here.len()).map(|k| n.off(k)).collect();
    some(n, &offs).into_iter().map(|some| some.into_iter().map(|o| {
        let u = luck(0x666c_6563, o.own, 1);
        let c: V3 = std::array::from_fn(|k| (a.ramp[0][k] + (a.ramp[2][k] - a.ramp[0][k]) * u) * gives * a.glow);
        // Rain is a streak in every picture: what an eye makes of a hundredth of a second.
        let tail = if a.kind == Kind::Rain { mul(o.speed, -0.011) } else { [0.; 3] };
        Line { at: [o.at, add(o.at, tail)], r: [o.size * 0.5; 2], c: [c; 2], dot: a.kind != Kind::Rain, hides }
    }).collect()).collect()
}

/// Whether a kind is made of flecks, or of things with a face.
pub fn small(kind: Kind) -> bool {
    matches!(kind, Kind::Snow | Kind::Rain | Kind::Dust)
}

/// How open a lens is that nobody told: so that what is near it is soft, and what the picture is of is not.
pub fn lens(a: &FxAsk, eye: &Eye, across: u32) -> f32 {
    // What is at a third of the way is spread over a thirtieth of the picture's height.
    let near = far(a, eye, across).min(eye.focus) / 3.;
    if eye.flat { 0. } else { eye.half[1] * near / 60. / (1. - near / eye.focus) }
}

// ------------------------------------------------------------------ for a game

/// How much of a card one covers: the card's side in its length, and where its middle is along it.
pub fn card(kind: Kind) -> [f32; 2] {
    if kind == Kind::Leaves { [1.5, 0.29] } else { [1.12, 0.5] }
}

/// Sixteen of them laid flat, four by four: their colours by the root, and how much of each pixel they cover.
pub fn shapes(a: &FxAsk, side: usize) -> Vec<u8> {
    const FINE: usize = 3;
    let (one, big) = (side / 4, side / 4 * FINE);
    let [wide, middle] = card(a.kind);
    let cells: Vec<Vec<u8>> = (0..16u32).map(|own| {
        let c = cut(a.kind, own, true);
        let mut fine = vec![[0f32; 4]; big * big];
        let put = |p: [f32; 2]| [((p[0] - middle) / wide + 0.5) * big as f32, (p[1] / wide + 0.5) * big as f32];
        let tint: Vec<V3> = c.at.iter().zip(&c.out).map(|(p, o)| color(a.kind, &a.ramp, own, p[0], *o)).collect();
        for t in &c.tris {
            let [p, q, r] = t.map(|i| put(c.at[i as usize]));
            let turn = |a: [f32; 2], b: [f32; 2], c: [f32; 2]| (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
            let all = turn(p, q, r);
            if all.abs() < 1e-9 { continue }
            let ends = |k: usize| { let (a, b) = (p[k].min(q[k]).min(r[k]), p[k].max(q[k]).max(r[k])); (a.floor().max(0.) as usize, (b.ceil().max(0.) as usize).min(big - 1)) };
            let ((x0, x1), (y0, y1)) = (ends(0), ends(1));
            for y in y0..=y1 {
                for x in x0..=x1 {
                    let at = [x as f32 + 0.5, y as f32 + 0.5];
                    let w = [turn(q, r, at) / all, turn(r, p, at) / all, turn(p, q, at) / all];
                    if w.iter().all(|w| *w >= -1e-4) {
                        let k: V3 = std::array::from_fn(|k| (0..3).map(|i| w[i] * tint[t[i] as usize][k]).sum());
                        fine[y * big + x] = [k[0], k[1], k[2], 1.];
                    }
                }
            }
        }
        // What is not covered has the colour of the whole, so that its edge is not dark when it is made small.
        let sum = fine.iter().fold([0f32; 4], |a, p| std::array::from_fn(|k| a[k] + p[k]));
        let mean: V3 = std::array::from_fn(|k| sum[k] / sum[3].max(1.));
        (0..one * one).flat_map(|i| {
            let (x, y) = (i % one * FINE, i / one * FINE);
            let s = (0..FINE * FINE).fold([0f32; 4], |a, j| { let p = fine[(y + j / FINE) * big + x + j % FINE]; std::array::from_fn(|k| a[k] + p[k]) });
            let c: V3 = std::array::from_fn(|k| if s[3] > 0. { s[k] / s[3] } else { mean[k] });
            [c[0].sqrt(), c[1].sqrt(), c[2].sqrt(), s[3] / (FINE * FINE) as f32].map(|x| (x.clamp(0., 1.) * 255. + 0.5) as u8)
        }).collect()
    }).collect();
    let mut out = Vec::with_capacity(side * side * 4);
    for y in 0..one * 4 {
        for x in 0..4 {
            out.extend_from_slice(&cells[y / one * 4 + x][y % one * one * 4..][..one * 4]);
        }
    }
    out
}

/// What a game needs to know to have them fly alike: metres and seconds.
pub fn told(a: &FxAsk) -> serde_json::Value {
    let w = way(a.kind);
    let r = |x: f32| ((x as f64) * 1e4).round() / 1e4;
    serde_json::json!({"falls": r(w.falls * a.speed), "unlike": r(w.unlike), "swings": r(w.swings * a.speed), "aside": r(w.aside), "leans": r(w.leans), "tumbles": r(w.tumbles), "stirs": r(w.stirs * a.wild), "many": r(w.many * a.many), "wind": (if a.told { a.wind } else { w.wind }).map(r), "card": card(a.kind).map(r)})
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::fx::Here;
    use serde_json::json;

    fn eye() -> Eye {
        Eye { at: [0., -4., 1.], right: [1., 0., 0.], up: [0., 0., 1.], back: [0., -1., 0.], half: [0.4, 0.4], off: [0.; 2], flat: false, lens: 0., focus: 4., goes: None }
    }

    fn seen(more: serde_json::Value, time: f32, offs: &[f32]) -> Vec<Vec<One>> {
        let ask = FxAsk::read(&more, "").unwrap();
        let eye = eye();
        some(&Now { ask: &ask, time, open: 0., here: vec![Here { at: vec![[0., 0., 1.]], past: Vec::new(), bare: false }], body: Vec::new(), eye: &eye, across: 800, exposure: 1. }, offs)
    }

    #[test]
    fn they_go_with_the_wind_and_fall_as_fast_as_what_they_are() {
        for (kind, falls) in [("leaves", 0.95), ("feathers", 0.32), ("snow", 0.95), ("rain", 8.)] {
            // As far as they get in a loop, over all of them.
            let two = seen(json!({"kind": kind, "wind": [3, 0, 0], "many": 4}), 1., &[0., 8.]);
            let n = two[0].len() as f32;
            assert!(n > 30., "{kind}: {n}");
            let went = two[0].iter().zip(&two[1]).fold([0f32; 3], |a, (p, q)| add(a, mul(sub(q.at, p.at), 1. / 8. / n)));
            assert!((went[0] - 3.).abs() < 0.8 && went[1].abs() < 0.5 && (went[2] + falls).abs() < 0.35 * falls + 0.1, "{kind}: {went:?}");
        }
    }

    #[test]
    fn they_stand_in_no_rows() {
        // As high as one another to a hair: a few by chance, and not a tenth of them.
        let all = seen(json!({"kind": "leaves", "many": 4}), 0., &[0.]).remove(0);
        let mut z: Vec<f32> = all.iter().map(|o| o.at[2]).collect();
        z.sort_by(f32::total_cmp);
        let same = z.windows(2).filter(|w| w[1] - w[0] < 1e-4).count();
        assert!(all.len() > 200 && same * 10 < all.len(), "{same} of {}", all.len());
        let net = Net::new(2., [0.3, 0.9, 0.1, 0.8, 0.2, 0.7, 0.4]);
        assert!(len(sub(net.told(net.at([3., -2., 0.5])), [3., -2., 0.5])) < 1e-4);
    }

    #[test]
    fn so_many_are_asked_for_and_none_is_in_the_lens() {
        let count = |many: f32| seen(json!({"kind": "leaves", "many": many}), 0., &[0.])[0].len() as f32;
        assert!((90. ..260.).contains(&count(1.)), "{}", count(1.));
        assert!((count(3.) / count(1.) - 3.).abs() < 1., "{} {}", count(3.), count(1.));
        assert_eq!(count(0.), 0.);
        // Told a place, they are round it.
        let near = seen(json!({"kind": "leaves", "at": [0, 0, 1], "wide": 0.6, "many": 10}), 0., &[0.]);
        assert!(!near[0].is_empty() && near[0].iter().all(|o| len(sub(o.at, [0., 0., 1.])) < 0.8));
        assert!(near[0].iter().all(|o| o.deep > 0.2));
    }

    #[test]
    fn each_kind_has_faces_and_a_card_of_its_shapes() {
        for (kind, k) in [("leaves", Kind::Leaves), ("petals", Kind::Petals), ("feathers", Kind::Feathers), ("ash", Kind::Ash)] {
            let ask = FxAsk::read(&json!({"kind": kind}), "").unwrap();
            for own in 0..40 {
                for near in [true, false] {
                    let c = cut(k, own, near);
                    assert!(c.at.iter().flatten().all(|x| x.is_finite() && x.abs() < 1.2), "{kind} {own}");
                    let area: f32 = c.tris.iter().map(|t| { let [a, b, d] = t.map(|i| c.at[i as usize]); ((b[0] - a[0]) * (d[1] - a[1]) - (b[1] - a[1]) * (d[0] - a[0])) / 2. }).sum();
                    // All its faces look one way.
                    assert!((0.04..0.8).contains(&area.abs()), "{kind} {own}: {area}");
                }
            }
            let card = shapes(&ask, 256);
            assert_eq!(card.len(), 256 * 256 * 4);
            for cell in 0..16 {
                let covered = (0..64 * 64).map(|i| card[((cell / 4 * 64 + i / 64) * 256 + cell % 4 * 64 + i % 64) * 4 + 3] as f32 / 255.).sum::<f32>() / 4096.;
                assert!((0.03..0.7).contains(&covered), "{kind} {cell}: {covered}");
            }
        }
    }
}
