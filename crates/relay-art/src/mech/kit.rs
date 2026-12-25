//! What a machine is put together of: plates with ground edges and lines cut into them, shells round a limb, turned
//! joints, hoses, bolts, louvres, lenses and rams. Each lands on the bone and in the stuff that are at hand.

use crate::model::text;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::f32::consts::TAU;
use std::sync::Arc;

pub type P2 = [f32; 2];

/// What a part is made of; the names a recipe paints them by.
#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
pub enum Stuff {
    Armor,
    Trim,
    Frame,
    Steel,
    Rubber,
    Dark,
    Mark,
    Lens,
    Glass,
    Visor,
    Glow,
}

pub const STUFFS: [(Stuff, &str); 11] = [(Stuff::Glass, "Glass"), (Stuff::Visor, "Visor"), (Stuff::Armor, "Armor"), (Stuff::Trim, "Trim"), (Stuff::Frame, "Frame"), (Stuff::Steel, "Steel"), (Stuff::Rubber, "Rubber"), (Stuff::Dark, "Dark"), (Stuff::Mark, "Mark"), (Stuff::Lens, "Lens"), (Stuff::Glow, "Glow")];

impl Stuff {
    pub fn name(self) -> &'static str { STUFFS.iter().find(|s| s.0 == self).expect("one of them").1 }
}

/// Where something is and how it is turned: x, y and z of its own, right-handed.
#[derive(Debug, Clone, Copy)]
pub struct Fr {
    pub o: V3,
    pub x: V3,
    pub y: V3,
    pub z: V3,
}

impl Fr {
    pub fn at(o: V3) -> Fr { Fr { o, x: [1., 0., 0.], y: [0., 1., 0.], z: [0., 0., 1.] } }

    /// Its z that way, its y as near `up` as can be: what lies on a side that looks to `way`.
    pub fn face(o: V3, way: V3, up: V3) -> Fr {
        let z = unit(way);
        let y = unit(sub(up, mul(z, dot(up, z))));
        Fr { o, x: cross(y, z), y, z }
    }

    /// Along a limb: z from `a` to `b`, y to its front.
    pub fn along(a: V3, b: V3, front: V3) -> Fr { Fr::face(a, sub(b, a), front) }

    pub fn p(&self, [x, y, z]: V3) -> V3 { add(self.o, add(mul(self.x, x), add(mul(self.y, y), mul(self.z, z)))) }
    pub fn v(&self, [x, y, z]: V3) -> V3 { add(mul(self.x, x), add(mul(self.y, y), mul(self.z, z))) }
    pub fn go(&self, by: V3) -> Fr { Fr { o: self.p(by), ..*self } }

    /// Turned about its own axis (0 x, 1 y, 2 z) by so many degrees.
    pub fn turn(&self, axis: usize, deg: f32) -> Fr {
        let (s, c) = deg.to_radians().sin_cos();
        let mix = |a: V3, b: V3| (add(mul(a, c), mul(b, s)), sub(mul(b, c), mul(a, s)));
        match axis {
            0 => { let (y, z) = mix(self.y, self.z); Fr { y, z, ..*self } }
            1 => { let (z, x) = mix(self.z, self.x); Fr { x, z, ..*self } }
            _ => { let (x, y) = mix(self.x, self.y); Fr { x, y, ..*self } }
        }
    }

    /// The one that looks to its +x, -x, +y, -y, from a place in it; its y goes along this one's z.
    pub fn side(&self, way: V3, o: V3) -> Fr { Fr::face(self.p(o), self.v(way), self.z) }
}

/// Triangles of one stuff on one bone.
#[derive(Debug, Clone, Default)]
pub struct Skin {
    pub pts: Vec<V3>,
    pub tris: Vec<[u32; 3]>,
    used: Vec<f32>,
}

impl Skin {
    pub fn mesh(&self) -> Mesh {
        let mut m = Mesh::from_triangles(self.pts.clone(), &self.tris);
        if self.used.iter().any(|u| *u > 0.) { m.set_layer(crate::forge::loft::USED, Domain::Point, Data::F32(Arc::new(self.used.clone()))) }
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new(vec![0.; self.tris.len()])));
        m.weld(1e-6)
    }
}

/// Where a part goes: with a bone, or, a hose, with those nearest each place of it.
#[derive(Debug, Clone, PartialEq, Eq, PartialOrd, Ord)]
pub enum On {
    Bone(String),
    Free(u32),
}

#[derive(Debug, Clone)]
pub struct Bone {
    pub name: String,
    pub parent: Option<String>,
    pub at: V3,
    /// It holds parts and no hose.
    pub own: bool,
    /// A light's: the way it is drawn in when it goes out, so far that what it is set into hides it.
    pub sink: V3,
}

/// A hose between two bones: the bones along it, for a clip to lay it out by ([`super::hoses`]).
pub fn hosed(name: &str) -> Option<(u32, u32)> { let (n, i) = name.strip_prefix("hose_")?.split_once('_')?; Some((n.parse().ok()?, i.parse().ok()?)) }

/// How many bones lie along one.
pub const LINKS: u32 = 5;

/// A machine as it is built up.
pub struct Works {
    pub bones: Vec<Bone>,
    pub parts: std::collections::BTreeMap<(On, Stuff), Skin>,
    on: On,
    stuff: Stuff,
    /// Built on the left and put on the right.
    flip: bool,
    /// How round what is round is, and how much of the small work there is: 1 the usual.
    pub fine: f32,
    pub scale: f32,
    /// How high it stands, as it is drawn: what is round is as round as one sees from where all of it is seen.
    pub tall: f32,
    pub rub: f32,
    /// How long a ram's rod is, of the way between its ends: less for one that is pressed far in.
    pub rod: f32,
    /// Its hoses are ribbed, not smooth.
    pub ribbed: bool,
    hoses: u32,
    sink: V3,
    /// The last plate laid round something, to set studs on.
    clad: Option<Clad>,
    /// Where it is black from fire: the places and how far round them.
    pub soot: Vec<(V3, f32)>,
}

struct Clad { fr: Fr, sec: Vec<(f32, Vec<P2>)>, z: (f32, f32), a: (f32, f32), t: f32 }

/// A name of the left or the right: `*` is the side.
fn sided(name: &str, right: bool) -> String { name.replace('*', if right { "r" } else { "l" }) }

/// An outline moved inward by `d`, its corners mitred; it turns to the left.
pub fn inset(o: &[P2], d: f32) -> Vec<P2> {
    let n = o.len();
    (0..n).map(|i| {
        let (a, b, c) = (o[(i + n - 1) % n], o[i], o[(i + 1) % n]);
        let dir = |p: P2, q: P2| { let v = [q[0] - p[0], q[1] - p[1]]; let l = v[0].hypot(v[1]).max(1e-9); [v[0] / l, v[1] / l] };
        let (u, v) = (dir(a, b), dir(b, c));
        // The two sides' ways in, and as far along their middle as keeps both `d` off.
        let (nu, nv) = ([-u[1], u[0]], [-v[1], v[0]]);
        let m = [nu[0] + nv[0], nu[1] + nv[1]];
        let k = d * 2. / (m[0] * m[0] + m[1] * m[1]).max(0.35);
        [b[0] + m[0] * k, b[1] + m[1] * k]
    }).collect()
}

pub fn rect(w: f32, h: f32) -> Vec<P2> { vec![[-w / 2., -h / 2.], [w / 2., -h / 2.], [w / 2., h / 2.], [-w / 2., h / 2.]] }

/// A rectangle with its corners cut off.
pub fn cut(w: f32, h: f32, c: f32) -> Vec<P2> { corners(w, h, [c; 4]) }

/// The same, each corner by itself: right low, right high, left high, left low.
pub fn corners(w: f32, h: f32, c: [f32; 4]) -> Vec<P2> {
    let (x, y) = (w / 2., h / 2.);
    let mut o = Vec::new();
    for ([px, py], [ax, ay], [bx, by], c) in [([x, -y], [-1., 0.], [0., 1.], c[0]), ([x, y], [0., -1.], [-1., 0.], c[1]), ([-x, y], [1., 0.], [0., -1.], c[2]), ([-x, -y], [0., 1.], [1., 0.], c[3])] {
        if c < 1e-5 { o.push([px, py]) } else { o.push([px + ax * c, py + ay * c]); o.push([px + bx * c, py + by * c]) }
    }
    o
}

/// Across a limb: `w` to either side, `f` to its front and `b` to its back, corners taken off by `c`, `n` steps round each.
pub fn sect(w: f32, f: f32, b: f32, c: f32, n: usize) -> Vec<P2> {
    let c = c.min(w * 0.95).min((f + b) * 0.48);
    let mut o = Vec::new();
    for (k, [x, y]) in [[w - c, f - c], [-(w - c), f - c], [-(w - c), -(b - c)], [w - c, -(b - c)]].into_iter().enumerate() {
        for i in 0..=n {
            let (s, co) = ((k as f32 + i as f32 / n as f32) * TAU / 4.).sin_cos();
            o.push([x + co * c, y + s * c]);
        }
    }
    o
}

pub fn ring(r: f32, n: usize) -> Vec<P2> { (0..n).map(|i| { let (s, c) = (i as f32 / n as f32 * TAU).sin_cos(); [c * r, s * r] }).collect() }

fn centre(o: &[P2]) -> P2 { let n = o.len() as f32; o.iter().fold([0f32; 2], |s, p| [s[0] + p[0] / n, s[1] + p[1] / n]) }

/// Where a line out from `c` at so many degrees leaves an outline.
pub fn leaves(o: &[P2], c: P2, deg: f32) -> P2 {
    let (s, k) = deg.to_radians().sin_cos();
    let mut best = [c[0] + k * 1e-3, c[1] + s * 1e-3];
    for i in 0..o.len() {
        let (p, q) = (o[i], o[(i + 1) % o.len()]);
        let (u, v) = ([p[0] - c[0], p[1] - c[1]], [q[0] - c[0], q[1] - c[1]]);
        let (x, y) = (u[1] * k - u[0] * s, v[1] * k - v[0] * s);
        if (x <= 0. && y > 0.) || (x > 0. && y <= 0.) {
            let f = x / (x - y);
            let w = [u[0] + (v[0] - u[0]) * f, u[1] + (v[1] - u[1]) * f];
            if w[0] * k + w[1] * s > 0. { best = [c[0] + w[0], c[1] + w[1]] }
        }
    }
    best
}

impl Clad {
    fn at(&self, z: f32, deg: f32) -> Fr {
        let c = centre(&Works::across(&self.sec, (self.z.0 + self.z.1) / 2.));
        let at = |z: f32, d: f32| { let p = leaves(&inset(&Works::across(&self.sec, z), -self.t), c, d); self.fr.p([p[0], p[1], z]) };
        let e = (self.z.1 - self.z.0) * 0.05;
        let (up, over) = (sub(at(z + e, deg), at(z - e, deg)), sub(at(z, deg + 2.), at(z, deg - 2.)));
        Fr::face(at(z, deg), cross(over, up), up)
    }
}

/// A line of `n` places between `a` and `b`, that leaves each the way it is given and is `long` from end to end: a hose.
pub fn bow(a: V3, da: V3, b: V3, db: V3, long: f32, n: usize) -> Vec<V3> {
    let line = |h: f32, n: usize| -> Vec<V3> {
        let (p, q) = (add(a, mul(da, h)), add(b, mul(db, h)));
        (0..=n).map(|i| { let t = i as f32 / n as f32; let s = 1. - t; add(add(mul(a, s * s * s), mul(p, 3. * s * s * t)), add(mul(q, 3. * s * t * t), mul(b, t * t * t))) }).collect()
    };
    let far = |l: &[V3]| l.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>();
    let (mut lo, mut hi) = (long * 0.05, long * 1.3);
    for _ in 0..18 { let h = (lo + hi) / 2.; if far(&line(h, 16)) < long { lo = h } else { hi = h } }
    crate::forge::loft::even(&line((lo + hi) / 2., 32), n)
}

impl Works {
    pub fn new(fine: f32, scale: f32) -> Works { Works { bones: Vec::new(), parts: Default::default(), on: On::Bone("root".into()), stuff: Stuff::Frame, flip: false, fine, scale, tall: 1., rub: 0., rod: 0.685, ribbed: true, hoses: 0, sink: [0.; 3], clad: None, soot: Vec::new() } }

    // ---- bones and where one is

    pub fn bone(&mut self, name: &str, parent: &str, at: V3) { self.put(name, parent, at, false) }

    fn put(&mut self, name: &str, parent: &str, at: V3, own: bool) {
        let at = if self.flip { [-at[0], at[1], at[2]] } else { at };
        self.bones.push(Bone { name: sided(name, self.flip), parent: (!parent.is_empty()).then(|| sided(parent, self.flip)), at, own, sink: [0.; 3] });
    }

    /// Where a bone is, as if this side were the left.
    pub fn of(&self, name: &str) -> V3 {
        let n = sided(name, self.flip);
        let p = self.bones.iter().find(|b| b.name == n).unwrap_or_else(|| panic!("no bone {n}")).at;
        if self.flip { [-p[0], p[1], p[2]] } else { p }
    }

    /// The same on both sides: `f` builds the left.
    pub fn both(&mut self, mut f: impl FnMut(&mut Works)) {
        for flip in [false, true] { self.flip = flip; f(self) }
        self.flip = false;
    }

    pub fn right(&self) -> bool { self.flip }

    pub fn on(&mut self, bone: &str) -> &mut Works { self.on = On::Bone(sided(bone, self.flip)); self }
    pub fn of_stuff(&mut self, s: Stuff) -> &mut Works { self.stuff = s; self }

    /// What shines, and which way and how far it is drawn in when it goes out.
    pub fn glow(&mut self, into: V3) -> &mut Works { self.stuff = Stuff::Glow; self.sink = into; self }

    /// What shines hangs on a bone of its own beside what it is on, one for each way it goes: a clip that puts the machine
    /// out draws it in.
    fn lit(&mut self) -> On {
        let On::Bone(host) = &self.on else { return self.on.clone() };
        let sink = if self.flip { [-self.sink[0], self.sink[1], self.sink[2]] } else { self.sink };
        for more in ["", "b_", "c_", "d_", "e_", "f_", "g_", "h_"] {
            let name = format!("light_{more}{host}");
            match self.bones.iter().find(|b| b.name == name) {
                Some(b) if len(sub(b.sink, sink)) > 1e-5 => continue,
                Some(_) => {}
                None => { let at = self.bones.iter().find(|b| b.name == *host).expect("a bone that is there").at; self.bones.push(Bone { name: name.clone(), parent: Some(host.clone()), at, own: true, sink }) }
            }
            return On::Bone(name);
        }
        panic!("too many lights on {host}")
    }

    /// Black from fire about a place.
    pub fn sooty(&mut self, at: V3, r: f32) { let k = self.scale; self.soot.push((mul(if self.flip { [-at[0], at[1], at[2]] } else { at }, k), r * k)) }

    /// How many sides something round of that radius has.
    pub fn seg(&self, r: f32) -> usize {
        // Its flats stand off the round by less than one sees: more sides the larger a part of the whole it is.
        let round = std::f32::consts::PI / (1. - (self.tall * 0.00042 / r.max(1e-6)).min(0.5)).acos();
        // What is large in it stays round when the small work is thinned.
        let n = round.max(9.) * if self.fine >= 0.6 && r > self.tall * 0.028 { self.fine.max(0.95) } else { self.fine };
        ((n / 2.).round() as usize * 2).clamp(if self.fine < 0.4 { 6 } else { 8 }, 72)
    }

    /// Whether the small work of a size is worth its triangles.
    pub fn small(&self) -> bool { self.fine >= 0.6 }

    // ---- faces

    fn tris(&mut self, pts: &[V3], tris: &[[u32; 3]]) {
        let (k, flip, rub) = (self.scale, self.flip, self.rub);
        let on = if self.stuff == Stuff::Glow { self.lit() } else { self.on.clone() };
        let s = self.parts.entry((on, self.stuff)).or_default();
        let first = s.pts.len() as u32;
        s.pts.extend(pts.iter().map(|p| { let p = mul(*p, k); if flip { [-p[0], p[1], p[2]] } else { p } }));
        s.used.extend(std::iter::repeat_n(rub, pts.len()));
        s.tris.extend(tris.iter().map(|t| { let t = t.map(|v| v + first); if flip { [t[0], t[2], t[1]] } else { t } }));
    }

    /// A skin from ring to ring; each turns to the left seen from where they go. Its ends are shut as `caps` says.
    pub fn rings(&mut self, rings: &[Vec<V3>], caps: [bool; 2]) {
        let n = rings[0].len();
        let pts: Vec<V3> = rings.iter().flatten().copied().collect();
        let mut t: Vec<[u32; 3]> = Vec::new();
        for j in 1..rings.len() {
            for i in 0..n {
                let k = (i + 1) % n;
                let [a, b, c, d] = [(j - 1) * n + i, (j - 1) * n + k, j * n + i, j * n + k];
                let l = |x: usize, y: usize| len(sub(pts[x], pts[y]));
                let two = if l(a, d) <= l(b, c) * 1.001 { [[a, b, d], [a, d, c]] } else { [[a, b, c], [b, d, c]] };
                for f in two {
                    let p = f.map(|v| pts[v]);
                    if len(cross(sub(p[1], p[0]), sub(p[2], p[0]))) > 1e-12 { t.push(f.map(|v| v as u32)) }
                }
            }
        }
        for (end, on) in caps.into_iter().enumerate() {
            if !on { continue }
            let first = if end == 0 { 0 } else { (rings.len() - 1) * n };
            let r = &pts[first..first + n];
            let up = (0..n).fold([0f32; 3], |s, i| add(s, cross(r[i], r[(i + 1) % n])));
            if len(up) < 1e-12 { continue }
            let fr = Fr::face(r[0], up, if unit(up)[2].abs() < 0.9 { [0., 0., 1.] } else { [0., 1., 0.] });
            let flat: Vec<[f64; 2]> = r.iter().map(|p| { let d = sub(*p, r[0]); [f64::from(dot(d, fr.x)), f64::from(dot(d, fr.y))] }).collect();
            for f in relay_mesh::tri::polygon(&flat, &[]) {
                let [a, b, c] = f.map(|v| flat[v as usize]);
                let left = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) > 0.;
                let f = f.map(|v| v + first as u32);
                t.push(if left == (end == 1) { f } else { [f[0], f[2], f[1]] });
            }
        }
        self.tris(&pts, &t);
    }

    /// An outline raised along z by steps of (how far in, how high), shut at both ends.
    pub fn steps(&mut self, fr: &Fr, outline: &[P2], steps: &[P2]) {
        let rings: Vec<Vec<V3>> = steps.iter().map(|[d, z]| inset(outline, *d).into_iter().map(|[x, y]| fr.p([x, y, *z])).collect()).collect();
        self.rings(&rings, [true, true]);
    }

    /// A plate `t` thick with its upper edge ground off by `b`.
    pub fn plate(&mut self, fr: &Fr, outline: &[P2], t: f32, b: f32) {
        if self.fine < 0.4 { return self.steps(fr, outline, &[[0., 0.], [0., t - b], [b, t]]) }
        let u = b * 0.35;
        self.steps(fr, outline, &[[u, 0.], [0., u], [0., t - b], [b * 0.3, t - b * 0.3], [b, t]]);
    }

    /// A plate with a line cut into it `rim` in from its edge, and what is inside that a little lower or higher.
    pub fn panel(&mut self, fr: &Fr, outline: &[P2], t: f32, b: f32, rim: f32, lift: f32) {
        let (u, g) = (b * 0.35, (b * 0.9).min(rim * 0.4));
        let d = (g * 1.1).min(t * 0.6);
        if self.fine < 0.45 { return self.plate(fr, outline, t, b) }
        self.steps(fr, outline, &[[u, 0.], [0., u], [0., t - b], [b * 0.3, t - b * 0.3], [b, t], [rim, t], [rim + g * 0.2, t - d], [rim + g * 0.8, t - d], [rim + g, t + lift - g * 0.2], [rim + g * 1.25, t + lift]]);
    }

    /// A block about its middle, its edges ground off.
    pub fn block(&mut self, fr: &Fr, size: V3, b: f32) {
        let b = b.min(size.iter().fold(f32::MAX, |a, x| a.min(*x)) * 0.45);
        let o = cut(size[0], size[1], b);
        self.steps(&fr.go([0., 0., -size[2] / 2.]), &o, &[[b, 0.], [0., b], [0., size[2] - b], [b, size[2]]]);
    }

    /// Turned about z: (how far out, how high), from the low end up.
    pub fn turned(&mut self, fr: &Fr, prof: &[P2]) {
        let r = prof.iter().fold(0f32, |a, p| a.max(p[0]));
        let n = self.seg(r);
        self.turned_by(fr, prof, n);
    }

    pub fn turned_by(&mut self, fr: &Fr, prof: &[P2], n: usize) {
        let few: Vec<P2> = self.fewer(prof, false).into_iter().map(|i| prof[i]).collect();
        let prof = &few;
        let rings: Vec<Vec<V3>> = prof.iter().map(|[r, z]| ring(r.max(0.), n).into_iter().map(|[x, y]| fr.p([x, y, *z])).collect()).collect();
        self.rings(&rings, [prof[0][0] > 1e-6, prof[prof.len() - 1][0] > 1e-6]);
    }

    /// A drum from z = 0 to `h`.
    /// Which points of a line, or of an outline, a coarse robot keeps: those that are off it by more than a share of its size.
    fn fewer(&self, line: &[P2], round: bool) -> Vec<usize> {
        let n = line.len();
        if self.fine >= 0.6 || n < 4 { return (0..n).collect() }
        let size = (0..2).map(|k| { let (a, b) = line.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p[k]), b.max(p[k]))); b - a }).fold(0f32, f32::max);
        let off = size * if self.fine >= 0.5 { 0.02 } else if self.fine >= 0.4 { 0.035 } else if self.fine >= 0.3 { 0.06 } else { 0.09 };
        fn part(l: &[P2], a: usize, b: usize, off: f32, out: &mut Vec<usize>) {
            let (d, e) = ([l[b][0] - l[a][0], l[b][1] - l[a][1]], l[a]);
            let k = d[0].hypot(d[1]).max(1e-9);
            let Some((i, far)) = (a + 1..b).map(|i| (i, ((l[i][0] - e[0]) * d[1] - (l[i][1] - e[1]) * d[0]).abs() / k)).max_by(|x, y| x.1.total_cmp(&y.1)) else { return };
            if far > off { part(l, a, i, off, out); out.push(i); part(l, i, b, off, out) }
        }
        let mut out = vec![0];
        // An outline goes from its first point to the one farthest from that, and back.
        if round {
            let j = (1..n).max_by(|a, b| { let d = |i: usize| (line[i][0] - line[0][0]).hypot(line[i][1] - line[0][1]); d(*a).total_cmp(&d(*b)) }).unwrap_or(n / 2);
            part(line, 0, j, off, &mut out);
            out.push(j);
            let mut more: Vec<P2> = line[j..].to_vec();
            more.push(line[0]);
            let mut rest = Vec::new();
            part(&more, 0, n - j, off, &mut rest);
            out.extend(rest.into_iter().map(|i| i + j));
        } else {
            part(line, 0, n - 1, off, &mut out);
            out.push(n - 1);
        }
        out
    }

    pub fn drum(&mut self, fr: &Fr, r: f32, h: f32, b: f32) { self.turned(fr, &[[r - b, 0.], [r, b], [r, h - b], [r - b, h]]) }

    /// A pipe: open through its middle.
    pub fn pipe(&mut self, fr: &Fr, out: f32, inn: f32, h: f32, b: f32) {
        let n = self.seg(out);
        let mut p = vec![[inn + b, 0.], [out - b, 0.], [out, b], [out, h - b], [out - b, h], [inn + b, h], [inn, h - b], [inn, b], [inn + b, 0.]];
        p.dedup();
        let rings: Vec<Vec<V3>> = p.iter().map(|[r, z]| ring(*r, n).into_iter().map(|[x, y]| fr.p([x, y, *z])).collect()).collect();
        self.rings(&rings, [false, false]);
    }

    /// The joint of a hinge about z: a hub with a sunk face, bolts round it and a cap, both ends seen.
    pub fn hub(&mut self, fr: &Fr, r: f32, h: f32) {
        let was = self.stuff;
        let (b, f) = (r * 0.09, -h / 2.);
        let face = |z: f32, s: f32| [[r * 0.70, z - s * b * 1.2], [r * 0.76, z - s * b * 0.2], [r * 0.80, z], [r - b, z], [r, z - s * b]];
        let mut p: Vec<P2> = face(f, -1.).to_vec();
        p.push([r, f + h * 0.36]);
        if self.small() { p.extend([[r * 0.93, f + h * 0.40], [r * 0.93, f + h * 0.60]]) }
        p.push([r, f + h * 0.64]);
        p.extend(face(f + h, 1.).into_iter().rev());
        self.turned(fr, &p);
        for (s, fr) in [(1f32, fr.go([0., 0., h / 2.])), (-1., Fr { z: mul(fr.z, -1.), x: mul(fr.x, -1.), ..fr.go([0., 0., -h / 2.]) })] {
            let _ = s;
            self.of_stuff(Stuff::Steel).turned(&fr, &[[r * 0.36, -b * 1.3], [r * 0.36, b * 0.2], [r * 0.30, b * 0.6], [r * 0.16, b * 0.6], [r * 0.12, b * 0.1]]);
            if self.small() && r > self.tall * 0.026 { for k in 0..6 { let (s, c) = (k as f32 / 6. * TAU + 0.3).sin_cos(); self.bolt(&fr.go([c * r * 0.54, s * r * 0.54, -b * 1.2]), r * 0.085) } }
        }
        self.of_stuff(was);
    }

    /// How far along `way` from each of these places the skin of this bone is, the nearest to the place within `reach`: what is
    /// set on a face lies on it, also on a round one. With each, whether it is square to `way`.
    fn under(&self, at: &[V3], way: V3, reach: f32) -> Vec<Option<(f32, bool)>> {
        let (k, side) = (self.scale, |p: V3| if self.flip { [-p[0], p[1], p[2]] } else { p });
        let (at, way): (Vec<V3>, V3) = (at.iter().map(|p| side(mul(*p, k))).collect(), side(way));
        let far = reach * k;
        let (lo, hi) = at.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|i| a[i].min(p[i] - far)), std::array::from_fn(|i| b[i].max(p[i] + far))));
        let near: Vec<[V3; 3]> = [Stuff::Armor, Stuff::Trim, Stuff::Frame, Stuff::Steel].iter().filter_map(|s| self.parts.get(&(self.on.clone(), *s))).flat_map(|s| s.tris.iter().map(|t| t.map(|v| s.pts[v as usize]))).filter(|t| (0..3).all(|i| t.iter().any(|p| p[i] >= lo[i]) && t.iter().any(|p| p[i] <= hi[i]))).filter(|t| dot(cross(sub(t[1], t[0]), sub(t[2], t[0])), way) > 0.).collect();
        at.iter().map(|p| near.iter().filter_map(|t| {
            let (e, g) = (sub(t[1], t[0]), sub(t[2], t[0]));
            let q = cross(way, g);
            let det = dot(e, q);
            if det.abs() < 1e-14 { return None }
            let s = sub(*p, t[0]);
            let (u, w) = (dot(s, q) / det, cross(s, e));
            let (v, d) = (dot(way, w) / det, dot(g, w) / det);
            (u >= -1e-4 && v >= -1e-4 && u + v <= 1.0001 && d.abs() <= far).then(|| (d / k, dot(unit(cross(e, g)), way) > 0.9995))
        }).min_by(|a, b| a.0.abs().total_cmp(&b.0.abs()))).collect()
    }

    /// A hexagon's head on its washer, set down on what is there.
    pub fn bolt(&mut self, fr: &Fr, r: f32) {
        if !self.small() { return }
        let fr = &match self.under(&[fr.o], fr.z, r * 4.)[0] { Some((d, _)) => fr.go([0., 0., d - r * 0.12]), None => *fr };
        let was = self.stuff;
        self.of_stuff(Stuff::Steel);
        self.turned_by(fr, &[[r * 1.12, 0.], [r * 1.05, r * 0.66], [r * 0.84, r * 0.88]], 6);
        self.of_stuff(was);
    }

    pub fn bolts(&mut self, fr: &Fr, at: &[P2], r: f32) { for [x, y] in at { self.bolt(&fr.go([*x, *y, 0.]), r) } }

    /// A shell round a limb, section by section: how far along, and the outline there. Both ends ground off by `b`.
    pub fn shell(&mut self, fr: &Fr, sec: &[(f32, Vec<P2>)], b: f32) {
        // Coarse, it keeps those corners that its largest section needs.
        let wide = |o: &[P2]| o.iter().map(|p| p[0].hypot(p[1])).fold(0f32, f32::max);
        let most = sec.iter().max_by(|a, b| wide(&a.1).total_cmp(&wide(&b.1))).expect("a section");
        let keep = self.fewer(&most.1, true);
        let few: Vec<(f32, Vec<P2>)> = if keep.len() < most.1.len() && sec.iter().all(|s| s.1.len() == most.1.len()) { sec.iter().map(|(z, o)| (*z, keep.iter().map(|i| o[*i]).collect())).collect() } else { sec.to_vec() };
        let sec = &few;
        let n = sec.len();
        let at = |z: f32, o: &[P2]| -> Vec<V3> { o.iter().map(|[x, y]| fr.p([*x, *y, z])).collect() };
        let mut r = vec![at(sec[0].0, &inset(&sec[0].1, b))];
        r.push(at(sec[0].0 + b, &sec[0].1));
        for (z, o) in &sec[1..n - 1] { r.push(at(*z, o)) }
        r.push(at(sec[n - 1].0 - b, &sec[n - 1].1));
        r.push(at(sec[n - 1].0, &inset(&sec[n - 1].1, b)));
        self.rings(&r, [true, true]);
    }

    /// A shell that is open at its far end: `wall` thick there, and `deep` to its floor.
    pub fn tub(&mut self, fr: &Fr, sec: &[(f32, Vec<P2>)], b: f32, wall: f32, deep: f32) {
        let n = sec.len();
        let at = |z: f32, o: &[P2]| -> Vec<V3> { o.iter().map(|[x, y]| fr.p([*x, *y, z])).collect() };
        let (end, last) = (sec[n - 1].0, &sec[n - 1].1);
        let mut r = vec![at(sec[0].0, &inset(&sec[0].1, b)), at(sec[0].0 + b, &sec[0].1)];
        for (z, o) in &sec[1..n - 1] { r.push(at(*z, o)) }
        for (z, d) in [(end - b * 0.6, 0.), (end, b * 0.6), (end, wall - b * 0.4), (end - b * 0.4, wall), (end - deep, wall)] { r.push(at(z, &inset(last, d))) }
        self.rings(&r, [true, true]);
    }

    /// The same with a line cut round it at each of `at`, `w` wide.
    pub fn lined(&mut self, fr: &Fr, sec: &[(f32, Vec<P2>)], b: f32, at: &[f32], w: f32) {
        if self.fine < 0.45 { return self.shell(fr, sec, b) }
        let between = |z: f32| Works::across(sec, z);
        let mut all = sec.to_vec();
        for z in at {
            all.retain(|s| (s.0 - z).abs() > w * 0.7);
            for (d, i) in [(-0.5, 0.), (-0.28, 0.8), (0.28, 0.8), (0.5, 0.)] { all.push((z + w * d, inset(&between(z + w * d), w * i))) }
        }
        all.sort_by(|a, b| a.0.total_cmp(&b.0));
        self.shell(fr, &all, b);
    }

    /// The same shell with more sections between, on a curve through those it has: for what is round and not of flat sheets.
    pub fn rounder(&self, sec: &[(f32, Vec<P2>)]) -> Vec<(f32, Vec<P2>)> {
        let k = if self.fine >= 0.8 { 3 } else if self.fine >= 0.6 { 2 } else { return sec.to_vec() };
        let n = sec.len();
        let mut all = Vec::new();
        for i in 0..n - 1 {
            let (a, b) = (&sec[i], &sec[i + 1]);
            // How each point goes with z at a section: by those on either side of it.
            let slope = |j: usize, q: usize, x: usize| { let (l, r) = (&sec[j.saturating_sub(1)], &sec[(j + 1).min(n - 1)]); (r.1[q][x] - l.1[q][x]) / (r.0 - l.0) };
            for s in 0..k {
                let t = s as f32 / k as f32;
                let (h, d) = (t * t * (3. - 2. * t), b.0 - a.0);
                all.push((a.0 + d * t, (0..a.1.len()).map(|q| std::array::from_fn(|x| a.1[q][x] * (1. - h) + b.1[q][x] * h + d * (slope(i, q, x) * t * (1. - t) * (1. - t) - slope(i + 1, q, x) * t * t * (1. - t)))).collect()));
            }
        }
        all.push(sec[n - 1].clone());
        all
    }

    /// The section of a shell at `z`, between those it is given by.
    pub fn across(sec: &[(f32, Vec<P2>)], z: f32) -> Vec<P2> {
        let k = sec.partition_point(|s| s.0 <= z).clamp(1, sec.len() - 1);
        let ((za, a), (zb, c)) = (&sec[k - 1], &sec[k]);
        let t = (z - za) / (zb - za);
        a.iter().zip(c).map(|(p, q)| [p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t]).collect()
    }

    /// Studs on the plate last laid round something: how far up it and how far round it each is, 0 to 1.
    pub fn studs(&mut self, at: &[P2], r: f32) {
        let Some(q) = self.clad.take() else { return };
        for [u, v] in at {
            let (z, d) = (q.z.0 + (q.z.1 - q.z.0) * u, q.a.0 + (q.a.1 - q.a.0) * v);
            let f = q.at(z, d);
            self.bolt(&f.go([0., 0., -r * 0.12]), r);
        }
        self.clad = Some(q);
    }

    /// A place on that plate, looking out, its y up the plate.
    pub fn plated(&self, u: f32, v: f32) -> Fr { let q = self.clad.as_ref().expect("a plate"); q.at(q.z.0 + (q.z.1 - q.z.0) * u, q.a.0 + (q.a.1 - q.a.0) * v) }

    /// A plate laid round part of a shell: from `z.0` to `z.1` along it, over the angles `a.0` to `a.1` (degrees: 90 is its
    /// front, 0 its x), `t` thick. Gives the frame of the plate's middle, up its length, to put things on.
    pub fn clad(&mut self, fr: &Fr, sec: &[(f32, Vec<P2>)], z: (f32, f32), a: (f32, f32), t: f32, b: f32) -> Fr {
        let c = { let m = Works::across(sec, (z.0 + z.1) / 2.); let n = m.len() as f32; m.iter().fold([0f32; 2], |s, p| [s[0] + p[0] / n, s[1] + p[1] / n]) };
        let out = |o: &[P2], deg: f32| leaves(o, c, deg);
        let turns: Vec<f32> = {
            let mut v: Vec<f32> = Works::across(sec, (z.0 + z.1) / 2.).iter().map(|p| { let mut d = (p[1] - c[1]).atan2(p[0] - c[0]).to_degrees(); while d < a.0 { d += 360. } d }).filter(|d| *d > a.0 + 4. && *d < a.1 - 4.).collect();
            v.sort_by(f32::total_cmp);
            std::iter::once(a.0).chain(v).chain([a.1]).collect()
        };
        let ringed = |z: f32, less: f32| -> Vec<V3> {
            let o = Works::across(sec, z);
            let (over, under) = (inset(&o, -t), inset(&o, t * 0.6));
            let mut l: Vec<P2> = Vec::new();
            let n = turns.len();
            let (e0, e1) = (out(&inset(&o, -t + b), a.0), out(&inset(&o, -t + b), a.1));
            l.push(e0);
            for (i, d) in turns.iter().enumerate() {
                let p = out(&over, *d);
                // Its two ends are ground off.
                let q = if i == 0 { out(&over, turns[1]) } else { out(&over, turns[n - 2]) };
                if i == 0 || i == n - 1 { let v = [q[0] - p[0], q[1] - p[1]]; let k = b / v[0].hypot(v[1]).max(b * 2.); l.push([p[0] + v[0] * k, p[1] + v[1] * k]) } else { l.push(p) }
            }
            l.push(e1);
            for d in turns.iter().rev() { l.push(out(&under, *d)) }
            let l = if less > 0. { inset(&l, less) } else { l };
            l.into_iter().map(|[x, y]| fr.p([x, y, z])).collect()
        };
        let mut r = vec![ringed(z.0, b), ringed(z.0 + b, 0.)];
        for (at, _) in sec { if *at > z.0 + b * 2. && *at < z.1 - b * 2. { r.push(ringed(*at, 0.)) } }
        r.push(ringed(z.1 - b, 0.));
        r.push(ringed(z.1, b));
        self.rings(&r, [true, true]);
        self.clad = Some(Clad { fr: *fr, sec: sec.to_vec(), z, a, t });
        let (mid, deg) = ((z.0 + z.1) / 2., (a.0 + a.1) / 2.);
        let at = |z: f32, d: f32| { let p = out(&inset(&Works::across(sec, z), -t), d); fr.p([p[0], p[1], z]) };
        let e = (z.1 - z.0) * 0.2;
        let (up, over) = (sub(at(mid + e, deg), at(mid - e, deg)), sub(at(mid, deg + 6.), at(mid, deg - 6.)));
        Fr::face(at(mid, deg), cross(over, up), up)
    }

    // ---- lines

    /// Round bars along a line, its radius by how far along; its ends rounded.
    pub fn tube(&mut self, line: &[V3], r: impl Fn(f32) -> f32, n: usize) {
        let m = line.len();
        let far: Vec<f32> = std::iter::once(0.).chain(line.windows(2).scan(0f32, |a, w| { *a += len(sub(w[1], w[0])); Some(*a) })).collect();
        let whole = far[m - 1].max(1e-9);
        let mut side = { let w = unit(sub(line[1], line[0])); unit(cross(w, if w[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] })) };
        let mut rings = Vec::new();
        for i in 0..m {
            let w = unit(sub(line[(i + 1).min(m - 1)], line[i.saturating_sub(1)]));
            side = unit(sub(side, mul(w, dot(side, w))));
            let fore = cross(w, side);
            let round = |c: V3, r: f32| -> Vec<V3> { ring(r, n).into_iter().map(|[x, y]| add(c, add(mul(side, x), mul(fore, y)))).collect() };
            let q = r(far[i] / whole);
            if i == 0 { rings.push(round(sub(line[0], mul(w, q * 0.4)), q * 0.6)) }
            rings.push(round(line[i], q));
            if i + 1 == m { rings.push(round(add(line[i], mul(w, q * 0.4)), q * 0.6)) }
        }
        self.rings(&rings, [true, true]);
    }

    /// A ribbed hose from a place on one bone to a place on another, a nut on each: it leaves them the way it is given, has
    /// `slack` more length than there is between them, and has bones of its own that every clip lays between its ends.
    pub fn hose(&mut self, (from, a, da): (&str, V3, V3), (to, b, db): (&str, V3, V3), slack: f32, r: f32) {
        let (on, stuff) = (self.on.clone(), self.stuff);
        let (da, db) = (unit(da), unit(db));
        let long = len(sub(b, a)) * (1. + slack);
        self.hoses += 1;
        let k = self.hoses;
        let links = bow(a, da, b, db, long, LINKS as usize);
        for (i, p) in links.iter().enumerate() {
            // The last hangs on what the hose goes to.
            let up = if i == 0 { sided(from, self.flip) } else if i + 1 == LINKS as usize { sided(to, self.flip) } else { format!("hose_{k}_{i}") };
            self.put(&format!("hose_{k}_{}", i + 1), &up, *p, false);
        }
        let n = ((9. * self.fine).round() as usize).clamp(5, 12);
        let ribs = if self.fine >= 0.8 && self.ribbed { ((long / (r * 1.5)) as usize).clamp(4, 60) } else { 0 };
        self.on = On::Free(k);
        self.stuff = Stuff::Rubber;
        if ribs == 0 {
            self.tube(&bow(a, da, b, db, long, ((long / (r * 3.)) as usize).clamp(6, 24)), |_| r, n);
        } else {
            let k = ribs * 2;
            self.tube(&bow(a, da, b, db, long, k + 1), |t| if ((t * k as f32).round() as usize).is_multiple_of(2) { r } else { r * 0.82 }, n);
        }
        for (bone, p, d) in [(from, a, da), (to, b, db)] { self.on(bone).nut(p, d, r) }
        (self.on, self.stuff) = (on, stuff);
    }

    /// What a hose or a cable is screwed into: it stands at `p` and the hose leaves it along `d`.
    pub fn nut(&mut self, p: V3, d: V3, r: f32) {
        let was = self.stuff;
        let fr = Fr::face(p, d, if unit(d)[2].abs() < 0.9 { [0., 0., 1.] } else { [0., 1., 0.] });
        let n = if self.fine >= 0.6 { 6 } else { 5 };
        self.of_stuff(Stuff::Steel).turned_by(&fr, &[[r * 1.25, -r * 2.4], [r * 1.45, -r * 2.2], [r * 1.45, r * 0.5], [r * 1.25, r * 0.7]], n);
        self.of_stuff(Stuff::Frame).turned(&fr, &[[r * 1.22, r * 0.5], [r * 1.22, r * 1.9], [r * 1.05, r * 2.1]]);
        self.of_stuff(was);
    }

    /// Cables that lie on one bone.
    pub fn cable(&mut self, through: &[V3], r: f32) {
        let was = self.stuff;
        let line = crate::forge::loft::curve(through, if self.fine >= 0.8 { 6 } else { 3 });
        let n = ((7. * self.fine).round() as usize).clamp(5, 10);
        self.of_stuff(Stuff::Rubber).tube(&line, |_| r, n);
        // A socket at either end.
        if self.small() { let m = line.len(); for (p, q) in [(line[0], line[1]), (line[m - 1], line[m - 2])] { let f = Fr::face(p, sub(q, p), if unit(sub(q, p))[2].abs() < 0.9 { [0., 0., 1.] } else { [0., 1., 0.] }); self.of_stuff(Stuff::Frame).turned_by(&f, &[[r * 1.5, -r * 1.6], [r * 1.7, -r * 1.4], [r * 1.7, r * 1.2], [r * 1.3, r * 1.8]], 8) } }
        self.of_stuff(was);
    }

    /// A ram between two bones: a cylinder on the one, its rod on the other, each on a bone of its own that every clip
    /// turns to the other ([`super::rams`]).
    pub fn ram(&mut self, name: &str, (from, a): (&str, V3), (to, b): (&str, V3), r: f32) {
        let (on, stuff) = (self.on.clone(), self.stuff);
        let l = len(sub(b, a));
        let up = if unit(sub(b, a))[2].abs() < 0.9 { [0., 0., 1.] } else { [0., 1., 0.] };
        let (one, two) = if name.contains('*') { (name.replace("_*", "_a_*"), name.replace("_*", "_b_*")) } else { (format!("{name}_a"), format!("{name}_b")) };
        self.put(&one, from, a, true);
        self.put(&two, to, b, true);
        let (fa, fb) = (Fr::face(a, sub(b, a), up), Fr::face(b, sub(a, b), up));
        self.on(&one);
        self.of_stuff(Stuff::Frame);
        self.eye(&fa, r);
        let c = l * 0.60;
        self.turned(&fa, &[[r * 0.7, r * 0.9], [r * 0.95, r * 1.15], [r * 0.95, r * 1.7], [r * 1.0, r * 1.8]]);
        self.of_stuff(Stuff::Trim).turned(&fa, &[[r * 0.86, r * 1.6], [r, r * 1.8], [r, c - r * 0.9], [r * 0.86, c - r * 0.75]]);
        self.of_stuff(Stuff::Steel).turned(&fa, &[[r * 0.9, c - r * 0.95], [r * 1.16, c - r * 0.8], [r * 1.16, c - r * 0.15], [r * 0.98, c], [r * 0.62, c]]);
        let rod = l * self.rod;
        self.on(&two);
        self.of_stuff(Stuff::Steel).eye(&fb, r * 0.86);
        self.rub = 0.8;
        self.rub = 0.8;
        self.of_stuff(Stuff::Steel).turned(&fb, &[[r * 0.56, r * 0.6], [r * 0.56, rod], [r * 0.5, rod + l * 0.005]]);
        self.rub = 0.;
        (self.on, self.stuff) = (on, stuff);
    }

    /// The eye at a ram's end, on its pin.
    fn eye(&mut self, fr: &Fr, r: f32) {
        let side = Fr { x: fr.y, y: fr.z, z: fr.x, o: fr.o };
        self.drum(&side.go([0., 0., -r * 0.62]), r * 1.05, r * 1.24, r * 0.16);
        if self.small() {
            let was = self.stuff;
            self.of_stuff(Stuff::Steel).drum(&side.go([0., 0., -r * 0.95]), r * 0.5, r * 1.9, r * 0.1);
            self.of_stuff(was);
        }
    }

    // ---- what is set into it

    /// A field of louvres in a frame that stands on a face: `n` of them over `h`.
    pub fn louvres(&mut self, fr: &Fr, w: f32, h: f32, n: usize, deep: f32) {
        let was = self.stuff;
        let e = (w.min(h) * 0.09).max(deep * 0.35);
        self.of_stuff(Stuff::Dark).block(&fr.go([0., 0., deep * 0.12]), [w - e, h - e, deep * 0.24], deep * 0.02);
        self.of_stuff(was);
        for (x, y, sx, sy) in [(0., h / 2. - e / 2., w, e), (0., -h / 2. + e / 2., w, e), (w / 2. - e / 2., 0., e, h - e * 1.9), (-w / 2. + e / 2., 0., e, h - e * 1.9)] {
            self.block(&fr.go([x, y, deep * 0.5]), [sx, sy, deep], e * 0.22);
        }
        self.of_stuff(Stuff::Frame);
        let n = if self.fine < 0.6 { n.div_ceil(2) } else { n };
        let step = (h - 2. * e) / n as f32;
        for i in 0..n {
            let y = -h / 2. + e + step * (i as f32 + 0.5);
            self.block(&fr.go([0., y, deep * 0.5]).turn(0, -38.), [w - 1.6 * e, step * 0.78, step * 0.16], step * 0.04);
        }
        self.of_stuff(was);
    }

    /// An eye: a barrel in steps, a ring that glows and a domed glass; it looks along z.
    pub fn lens(&mut self, fr: &Fr, r: f32, deep: f32) {
        let was = self.stuff;
        // An eye is looked at: rounder than its size alone would have it.
        let n = self.seg(r).max(if self.fine >= 0.9 && r > self.tall * 0.02 { 40 } else if self.fine >= 0.6 { 24 } else { 8 });
        self.of_stuff(Stuff::Frame).turned_by(fr, &[[r * 1.04, -deep], [r * 1.12, -deep * 0.9], [r * 1.12, -deep * 0.3], [r * 1.24, -deep * 0.2], [r * 1.24, r * 0.10], [r * 1.16, r * 0.18], [r * 1.02, r * 0.18], [r * 0.94, r * 0.02], [r * 0.90, -r * 0.10]], n);
        self.glow(mul(fr.z, -(deep * 0.5).max(r * 0.35))).turned_by(fr, &[[r * 0.93, -r * 0.16], [r * 0.93, -r * 0.05], [r * 0.80, -r * 0.03], [r * 0.80, -r * 0.16]], n);
        let dome: Vec<P2> = (0..=5).map(|i| { let a = i as f32 / 5. * TAU / 4.; [r * 0.80 * a.cos(), -r * 0.05 + r * 0.24 * a.sin()] }).collect();
        self.of_stuff(Stuff::Lens).turned_by(fr, &std::iter::once([r * 0.80, -r * 0.14]).chain(dome).collect::<Vec<_>>(), n);
        self.of_stuff(was);
    }

    // ---- what is painted on it, as a skin of its own just over a flat face

    fn over(&self) -> f32 { (self.tall * 0.0008).min(0.0009) * self.scale.powf(-0.4) }

    fn sticker(&mut self, fr: &Fr, outline: &[P2], holes: &[Vec<P2>]) { self.laid(Stuff::Mark, fr, outline, holes) }

    fn laid(&mut self, s: Stuff, fr: &Fr, outline: &[P2], holes: &[Vec<P2>]) {
        let was = self.stuff;
        self.of_stuff(s);
        let pts: Vec<P2> = outline.iter().chain(holes.iter().flatten()).copied().collect();
        let (mut starts, mut n) = (Vec::new(), outline.len());
        for h in holes { starts.push(n); n += h.len() }
        let h = self.over();
        let t: Vec<[u32; 3]> = relay_mesh::tri::polygon(&pts.iter().map(|p| p.map(f64::from)).collect::<Vec<_>>(), &starts).into_iter().filter_map(|f| {
            let [a, b, c] = f.map(|v| pts[v as usize]);
            let k = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
            if k.abs() < 1e-9 { None } else { Some(if k > 0. { f } else { [f[0], f[2], f[1]] }) }
        }).collect();
        let pts: Vec<V3> = pts.iter().map(|[x, y]| fr.p([*x, *y, 0.])).collect();
        let lies = self.under(&pts, fr.z, self.tall * 0.006);
        // Where there is nothing under a corner of it, as far as the rest of it.
        let mut all: Vec<f32> = lies.iter().flatten().map(|d| d.0).collect();
        all.sort_by(f32::total_cmp);
        let usual = all.get(all.len() / 2).copied().unwrap_or(0.);
        // On a flat plate it goes straight over the lines cut into it.
        let flat = lies.iter().flatten().filter(|d| d.1 && (d.0 - usual).abs() < self.tall * 0.002).map(|d| d.0).reduce(f32::max).filter(|_| lies.iter().flatten().filter(|d| d.1).count() * 10 >= all.len() * 7);
        let pts: Vec<V3> = pts.iter().zip(&lies).map(|(p, d)| add(*p, mul(fr.z, flat.unwrap_or_else(|| d.map(|d| d.0).filter(|d| (d - usual).abs() < self.tall * 0.002).unwrap_or(usual)) + h))).collect();
        self.tris(&pts, &t);
        self.of_stuff(was);
    }

    /// Letters about the middle of a face, `high` metres; a machine's right side is written, not mirrored.
    pub fn letters(&mut self, fr: &Fr, what: &str, high: f32) {
        let Ok(l) = text::text(what, f64::from(high), "sans", 1., 0.5, 0.11) else { return };
        let all = || l.iter().flat_map(|x| &x.0);
        let mid: [f64; 2] = std::array::from_fn(|k| { let (a, b) = all().fold((f64::MAX, f64::MIN), |(a, b), p| (a.min(p[k]), b.max(p[k]))); (a + b) / 2. });
        let s = if self.flip { -1. } else { 1. };
        let to = |p: &[f64; 2]| [(p[0] - mid[0]) as f32 * s, (p[1] - mid[1]) as f32];
        for (rim, holes) in &l { self.sticker(fr, &rim.iter().map(to).collect::<Vec<_>>(), &holes.iter().map(|h| h.iter().map(to).collect()).collect::<Vec<_>>()) }
    }

    /// Slanted bars, a warning, over `w` by `h`.
    pub fn stripes(&mut self, fr: &Fr, w: f32, h: f32, n: usize) {
        let step = w / n as f32;
        for i in 0..n {
            let x = -w / 2. + step * i as f32;
            let k = h.min(step * 1.2);
            self.sticker(fr, &[[x, -h / 2.], [x + step * 0.5, -h / 2.], [x + step * 0.5 + k * 0.5, h / 2.], [x + k * 0.5, h / 2.]], &[]);
        }
    }

    pub fn bar(&mut self, fr: &Fr, outline: &[P2]) { self.sticker(fr, outline, &[]) }

    /// Small print on a face, from its left end: what a maker writes beside a hatch. Only where the small work is.
    pub fn print(&mut self, fr: &Fr, what: &str, high: f32) { if self.fine >= 0.8 { self.letters(fr, what, high) } }

    /// Dark lines drawn on a flat face, where one sheet meets the next.
    pub fn seams(&mut self, fr: &Fr, lines: &[&[P2]], w: f32) {
        if !self.small() { return }
        for l in lines {
            for p in l.windows(2) {
                let d = [p[1][0] - p[0][0], p[1][1] - p[0][1]];
                let k = w / 2. / d[0].hypot(d[1]).max(1e-9);
                let (n, e) = ([-d[1] * k, d[0] * k], [d[0] * k, d[1] * k]);
                self.laid(Stuff::Dark, fr, &[[p[0][0] - e[0] - n[0], p[0][1] - e[1] - n[1]], [p[1][0] + e[0] - n[0], p[1][1] + e[1] - n[1]], [p[1][0] + e[0] + n[0], p[1][1] + e[1] + n[1]], [p[0][0] - e[0] + n[0], p[0][1] - e[1] + n[1]]], &[]);
            }
        }
    }

    /// A row of slots: a dark bed with bars across it, let into a face.
    pub fn slots(&mut self, fr: &Fr, w: f32, h: f32, n: usize) {
        if !self.small() { return }
        let step = w / n as f32;
        for i in 0..n { let o: Vec<P2> = cut(step * 0.55, h, step * 0.2).into_iter().map(|p| [p[0] - w / 2. + step * (i as f32 + 0.5), p[1]]).collect(); self.laid(Stuff::Dark, fr, &o, &[]) }
    }

    /// A small door in a face: its lid, two latches and a hinge.
    pub fn hatch(&mut self, fr: &Fr, w: f32, h: f32) {
        let was = self.stuff;
        let e = w.min(h);
        self.plate(fr, &cut(w, h, e * 0.16), e * 0.055, e * 0.022);
        if self.small() {
            self.seams(fr, &[&[[-w * 0.54, -h * 0.54], [w * 0.54, -h * 0.54], [w * 0.54, h * 0.54], [-w * 0.54, h * 0.54], [-w * 0.54, -h * 0.54]]], e * 0.03);
            self.of_stuff(Stuff::Steel);
            for y in [-h * 0.24, h * 0.24] { self.block(&fr.go([w * 0.40, y, e * 0.07]), [e * 0.09, e * 0.17, e * 0.05], e * 0.012) }
            self.turned_by(&Fr::face(fr.p([-w * 0.5, -h * 0.32, e * 0.02]), fr.y, fr.z), &[[e * 0.035, 0.], [e * 0.035, h * 0.64]], 6);
        }
        self.of_stuff(was);
    }

    /// A bar to hold on by, standing off a face.
    pub fn grab(&mut self, fr: &Fr, w: f32, off: f32, r: f32) {
        let was = self.stuff;
        let l = crate::forge::loft::curve(&[fr.p([-w / 2., 0., 0.]), fr.p([-w / 2., 0., off * 0.8]), fr.p([-w / 2. + off * 0.3, 0., off]), fr.p([w / 2. - off * 0.3, 0., off]), fr.p([w / 2., 0., off * 0.8]), fr.p([w / 2., 0., 0.])], if self.fine >= 0.8 { 3 } else { 1 });
        let n = if self.fine >= 0.8 { 8 } else { 5 };
        self.of_stuff(Stuff::Steel).tube(&l, |_| r, n);
        self.of_stuff(was);
    }

    /// The frame of a side given by its four corners, to the left seen from outside, and its outline in it, `gap` in all round.
    pub fn quad(p: [V3; 4], up: V3, gap: f32) -> (Fr, Vec<P2>) {
        let c = mul(p.iter().fold([0.; 3], |a, b| add(a, *b)), 0.25);
        let f = Fr::face(c, cross(sub(p[2], p[0]), sub(p[3], p[1])), up);
        let o: Vec<P2> = p.iter().map(|q| { let d = sub(*q, c); [dot(d, f.x), dot(d, f.y)] }).collect();
        (f, inset(&o, gap))
    }

    pub fn faces(&self) -> usize { self.parts.values().map(|p| p.tris.len()).sum() }
}

pub fn mid(a: V3, b: V3, t: f32) -> V3 { lerp(a, b, t) }
