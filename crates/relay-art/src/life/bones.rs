//! A person's bones and nothing else, on a person's skeleton: so whatever moves `human()` moves it.
//! Each bone is a closed piece that goes whole with the joint it is by; what joins the ribs to the
//! breast and one part of the back to the next is gristle, and gives.

use super::flesh::*;
use super::skull;
use super::LifeRecipe;
use crate::rig::grow::{rows, Form};
use crate::rig::human::body::Make;
use crate::rig::human::build::HumanRecipe;
use crate::rig::human::field::{Node, Path, Piece, Shape, What};
use crate::rig::human::skin::Skin;
use crate::rig::human::Human;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use std::f32::consts::PI;

/// What a point is of, in the last of its numbers.
pub mod kind {
    pub const BONE: f32 = 0.;
    pub const SKULL: f32 = 1.;
    pub const JAW: f32 = 2.;
    pub const TOOTH: f32 = 3.;
    pub const GRISTLE: f32 = 4.;
}

/// The person whose bones these are.
pub fn person(r: &LifeRecipe) -> HumanRecipe {
    let g = |w: &str| f64::from(r.get(w));
    HumanRecipe { height: r.size, legs: g("legs"), arms: g("arms"), shoulders: g("shoulders"), hips: g("hips"), ..HumanRecipe::of("human").unwrap_or_else(|| unreachable!("there is always a human")) }
}

/// Where its joints are, on the left and in the middle.
struct Joints { all: Vec<(String, V3)>, k: f32 }

impl Joints {
    fn at(&self, n: &str) -> V3 { self.all.iter().find(|b| b.0 == n).map_or([0.; 3], |b| b.1) }
    /// So many metres of a person 1.8 m tall.
    fn m(&self, x: f32) -> f32 { x * self.k }
    fn off(&self, n: &str, d: V3) -> V3 { add(self.at(n), mul(d, self.k)) }
}

/// Told of a bone by how far along its longest way a place is: its ends are paler and more pitted than its shaft.
fn along_it(s: &Skin, up: &[V3], a: V3, b: V3, own: f32, kind: f32) -> Vec<Told> {
    let d = sub(b, a);
    let l = dot(d, d).max(1e-9);
    s.at.iter().zip(up).map(|(q, n)| { let t = (dot(sub(*q, a), d) / l).clamp(0., 1.); [t, (1. - 2. * (t - 0.5).abs()).clamp(0., 1.), n[2], own, 0., kind] }).collect()
}

fn path(m: &mut Make, line: &[(V3, [f32; 2])], over: V3, melt: f32) {
    let nodes: Vec<Node> = line.iter().map(|(at, r)| Node { at: *at, r: [r[0], r[0], r[1], r[1]], square: 2. }).collect();
    let e = line[0].1[0].min(line[0].1[1]);
    m.put(Shape::Path(Box::new(Path::new(&nodes, over, [e, line[line.len() - 1].1[0]]))), What::Join(melt), false);
}

fn take(m: &mut Make, at: V3, r: V3, rot: [f64; 3], melt: f32) {
    m.pieces.push(Piece::new(Shape::Lump(Form::Egg { at, r, turn: rows(rot) }), What::Take(melt), m.part));
}

pub fn make(r: &LifeRecipe, names: Vec<String>) -> Result<Human, String> {
    let all: Vec<(String, V3)> = person(r).bones()?.into_iter().map(|b| (b.0, b.2)).collect();
    let j = Joints { k: r.size as f32 / 1.8, all };
    let mut b = Body::new(names);
    let thick = r.get("thick");
    // Of 50,000 triangles, so many a part; fewer or more in the same shares.
    let share = r.tris as f32 / 50_000.;
    head(&j, &mut b, share, r.seed);
    back(&j, &mut b, share);
    chest(&j, &mut b, share, thick);
    hips(&j, &mut b, share, thick);
    arm(&j, &mut b, share, thick);
    leg(&j, &mut b, share, thick);
    Ok(b.done(1.))
}

fn head(j: &Joints, b: &mut Body, share: f32, seed: u32) {
    // From the neck's top to the crown it is as high as the body has room for.
    let at = j.at("head");
    let k = (j.m(1.8) - at[2]) / 0.2245;
    let put = |s: &mut Skin| s.at.iter_mut().for_each(|q| *q = add(at, mul(*q, k)));
    let (mut s, up, told) = skull::cranium(5600. * share);
    put(&mut s);
    let n = s.at.len();
    let head = b.id("head");
    b.put(s, "Bone", false, vec![vec![(head, 1.)]; n], told, Some(up));
    let (mut s, up, told) = skull::jaw(1500. * share);
    put(&mut s);
    let n = s.at.len();
    let jaw = b.names.iter().position(|n| n == "jaw").map_or(head, |i| i as u16);
    b.put(s, "Bone", false, vec![vec![(jaw, 1.)]; n], told, Some(up));
    for (upper, bone) in [(true, head), (false, jaw)] {
        let (mut s, told) = skull::teeth(upper, seed);
        put(&mut s);
        let n = s.at.len();
        b.put(s, "Bone", false, vec![vec![(bone, 1.)]; n], told, None);
    }
}

/// The line of the back from the sacrum to the skull, and which joints hold a height of it.
fn column(j: &Joints) -> Vec<(V3, &'static str)> {
    // Its bodies lie behind the middle of the trunk, in the double bow a back has.
    let p = |n: &'static str, y: f32| (j.off(n, [0., y, 0.]), n);
    vec![p("pelvis", 0.030), p("spine_01", 0.018), p("spine_02", 0.014), p("spine_03", 0.026), p("spine_04", 0.044), p("spine_05", 0.042), p("neck_01", 0.022), p("neck_02", 0.022), (j.off("head", [0., 0.026, 0.054]), "head")]
}

fn on_column(j: &Joints, z: f32) -> (V3, V3, f32) {
    let c = column(j);
    let i = c.windows(2).position(|w| z < w[1].0[2]).unwrap_or(c.len() - 2);
    let t = ((z - c[i].0[2]) / (c[i + 1].0[2] - c[i].0[2])).clamp(0., 1.);
    let line: Vec<V3> = c.iter().map(|x| x.0).collect();
    let x = (i as f32 + t) / (line.len() - 1) as f32;
    (curve(&line, x), unit(sub(curve(&line, (x + 0.01).min(1.)), curve(&line, (x - 0.01).max(0.)))), i as f32 + t)
}

/// The joints that hold a height of the back: the one under it, and by a share the one over it.
fn held_at(j: &Joints, b: &Body, z: f32) -> Held {
    let c = column(j);
    let (_, _, x) = on_column(j, z);
    let ids: Vec<u16> = c.iter().map(|c| b.id(c.1)).collect();
    held_on(&ids, x, 0.45)
}

/// One piece of the back as it lies at the middle, facing ahead: from the neck, the chest or the loins.
fn vertebra(what: usize, tris: f32) -> (Skin, Vec<V3>, Vec<Told>) {
    let mut m = pieces();
    // Half as wide, deep and high its drum is; its spine's end; how far its wings go and where to.
    let (d, spine, wing): ([f32; 3], V3, V3) = [([0.0105, 0.0080, 0.0068], [0., 0.0340, -0.0080], [0.0240, 0.0070, -0.0020]), ([0.0145, 0.0135, 0.0098], [0., 0.0490, -0.0270], [0.0290, 0.0240, 0.0030]), ([0.0230, 0.0165, 0.0135], [0., 0.0540, -0.0060], [0.0390, 0.0170, 0.0010])][what];
    m.egg([0., 0., 0.], [d[0] * 0.92, d[1] * 0.92, d[2] * 1.9], [0.; 3], 0.002, false);
    // A drum with rims that stand out over a waist.
    for z in [-1f32, 1.] { m.egg([0., 0., z * d[2] * 0.80], [d[0] * 1.08, d[1] * 1.08, d[2] * 0.42], [0.; 3], 0.0045, false) }
    let back = d[1] + 0.0085;
    path_both(&mut m, &[([d[0] * 0.62, d[1] * 0.70, 0.002], [0.0036, 0.0048]), ([d[0] * 0.80, back, 0.002], [0.0036, 0.0055]), ([0.0045, back + 0.0085, -0.0010], [0.0034, 0.0070])], 0.004);
    path(&mut m, &[([0., back + 0.0070, 0.0000], [0.0036, 0.0080]), (lerp([0., back + 0.0070, 0.], spine, 0.6), [0.0028, 0.0070]), (spine, [0.0042, 0.0060])], [0., 0., 1.], 0.004);
    path_both(&mut m, &[([d[0] * 0.80, back - 0.001, 0.0015], [0.0040, 0.0042]), (lerp([d[0] * 0.8, back, 0.], wing, 0.6), [0.0032, 0.0036]), (wing, [0.0046, 0.0046])], 0.004);
    // Where it bears on those over and under it.
    for z in [-1f32, 1.] { m.egg([d[0] * 0.85, back + 0.002, z * d[2] * 1.05], [0.0044, 0.0038, d[2] * 0.62], [0.; 3], 0.004, true) }
    // Flat over and under: no egg's end shows.
    for z in [-1f32, 1.] { m.pieces.push(Piece::new(Shape::Lump(Form::Egg { at: [0., -0.002, z * (d[2] * 1.02 + 0.10)], r: [d[0] * 1.6, d[1] * 1.15, 0.10], turn: STRAIGHT }), What::Take(0.0015), m.part)) }
    let (s, up, _) = skin(m, [d[0], 0., 0.], 0.0016, tris, &|q| if q[1] < d[1] { 0.006 } else { 0.0055 });
    let told = s.at.iter().zip(&up).map(|(q, n)| [(q[1] / 0.055 + 0.2).clamp(0., 1.), 0.3, n[2], 0.5, ease((0.011 - len([q[0], q[1] - d[1] - 0.005, 0.])) / 0.006), kind::BONE]).collect();
    (s, up, told)
}

fn path_both(m: &mut Make, line: &[(V3, [f32; 2])], melt: f32) {
    let nodes: Vec<Node> = line.iter().map(|(at, r)| Node { at: *at, r: [r[0], r[0], r[1], r[1]], square: 2. }).collect();
    m.put(Shape::Path(Box::new(Path::new(&nodes, [0., 0., 1.], [0.002, 0.002]))), What::Join(melt), true);
}

/// Where the pieces of the back are, from the lowest up: how high, which kind, and how large beside the usual.
fn pieces_of_back(j: &Joints) -> Vec<(f32, usize, f32)> {
    let (low, high) = (j.at("pelvis")[2] + j.m(0.030), j.at("head")[2] + j.m(0.049));
    // As high as they are in a back: the loins' are twice the neck's.
    let h: Vec<(usize, f32, f32)> = (0..5).map(|i| (2, 0.0368 - 0.0008 * i as f32, 1.04 - 0.03 * i as f32)).chain((0..12).map(|i| (1, 0.0295 - 0.0009 * i as f32, 1.16 - 0.030 * i as f32))).chain((0..7).map(|i| (0, 0.0172 - 0.0003 * i as f32, 1.12 - 0.03 * i as f32))).collect();
    let all: f32 = h.iter().map(|x| x.1).sum();
    let k = (high - low) / all;
    h.iter().scan(low, |z, (what, high, size)| { let at = *z + high * k / 2.; *z += high * k; Some((at, *what, *size)) }).collect()
}

fn back(j: &Joints, b: &mut Body, share: f32) {
    let made: Vec<_> = (0..3).map(|k| vertebra(k, [230., 260., 300.][k] * share)).collect();
    let all = pieces_of_back(j);
    let turned = |a: V3, v: V3| { let [z, y, x] = axes(a, [0., 1., 0.]); let x = mul(x, -1.); let x = if x[0] < 0. { mul(x, -1.) } else { x }; add(mul(x, v[0]), add(mul(y, v[1]), mul(z, v[2]))) };
    let (mut s, mut up, mut told, mut held) = (Skin::default(), Vec::new(), Vec::new(), Vec::new());
    for (i, (z, what, size)) in all.iter().enumerate() {
        let (at, way, _) = on_column(j, *z);
        let (v, n, t) = &made[*what];
        let k = j.k * size;
        // The spines lean most in the middle of the chest, and less at both ends of it.
        let mut one = Skin { at: v.at.iter().map(|q| {
            let lean = if *what == 1 { let x = (i as f32 - 5.) / 11.; 1.25 - 1.6 * (x - 0.5).abs() } else { 1. };
            let q = if q[1] > 0.02 { [q[0], q[1], q[2] * lean] } else { *q };
            add(at, mul(turned(way, q), k))
        }).collect(), tris: v.tris.clone() };
        let w = held_at(j, b, *z);
        held.extend(vec![w; one.at.len()]);
        up.extend(n.iter().map(|n| turned(way, *n)));
        told.extend(t.iter().map(|t| { let mut t = *t; t[3] = (i as f32 * 0.37).fract(); t }));
        join(&mut s, std::mem::take(&mut one));
    }
    b.put(s, "Bone", false, held, told, Some(up));
    // Gristle between them, a little within their rims.
    let (mut s, mut told, mut held) = (Skin::default(), Vec::new(), Vec::new());
    for w in all.windows(2) {
        let (z0, z1) = (w[0].0, w[1].0);
        let r = |k: usize, s: f32| { let d = [[0.0105, 0.0080], [0.0145, 0.0135], [0.0230, 0.0165]][k]; [d[0] * s * j.k * 0.97, d[1] * s * j.k * 0.97] };
        let (a, c) = (r(w[0].1, w[0].2), r(w[1].1, w[1].2));
        let ring = |t: f32| { let (at, _, _) = on_column(j, z0 + (z1 - z0) * t); Ring { at, r: [a[0] + (c[0] - a[0]) * t, a[1] + (c[1] - a[1]) * t] } };
        let (one, uv) = tube(&[ring(0.30), ring(0.5), ring(0.70)], [0., 1., 0.], 10, [0.; 2]);
        let below = held_at(j, b, z0);
        let above = held_at(j, b, z1);
        held.extend(uv.iter().map(|[_, v]| mixed(&below, &above, *v)));
        told.extend(uv.iter().map(|[u, v]| [*v, *u, 0., 0.5, 0., kind::GRISTLE]));
        join(&mut s, one);
    }
    b.put(s, "Gristle", false, held, told, None);
}

fn mixed(a: &Held, b: &Held, t: f32) -> Held {
    let mut w: Held = a.iter().map(|x| (x.0, x.1 * (1. - t))).collect();
    for x in b { match w.iter_mut().find(|y| y.0 == x.0) { Some(y) => y.1 += x.1 * t, None => w.push((x.0, x.1 * t)) } }
    w.retain(|x| x.1 > 0.004);
    w
}

/// Half as wide and as deep as each rib's hoop is, how far round it is bone, how far it falls to its end.
const RIBS: [[f32; 4]; 12] = [[0.058, 0.044, 158., 0.030], [0.084, 0.064, 152., 0.052], [0.102, 0.078, 147., 0.072], [0.115, 0.087, 143., 0.088], [0.124, 0.093, 139., 0.100], [0.130, 0.097, 135., 0.110], [0.133, 0.099, 131., 0.118], [0.132, 0.098, 126., 0.124], [0.126, 0.094, 119., 0.124], [0.114, 0.087, 111., 0.114], [0.098, 0.078, 84., 0.080], [0.080, 0.068, 60., 0.048]];

fn chest(j: &Joints, b: &mut Body, share: f32, thick: f32) {
    let all = pieces_of_back(j);
    let some = |n: f32, least: usize| ((n * share.sqrt()).round() as usize).max(least);
    let wide = (j.at("upperarm_l")[0] / j.m(0.181)).clamp(0.85, 1.25);
    // The breastbone: a handle, a blade and a point, leaning out as it goes down.
    let top = j.off("spine_05", [0., -0.066, 0.052]);
    let low = add(top, mul([0., -0.052, -0.158], j.k));
    let plate = |t: f32| lerp(top, low, t);
    let bone = |b: &Body| -> Held { vec![(b.id("spine_05"), 0.45), (b.id("spine_04"), 0.55)] };
    {
        let k = j.k;
        let mut m = pieces();
        let line: Vec<(V3, [f32; 2])> = [(0.02, 0.022, 0.0052), (0.10, 0.0255, 0.0056), (0.24, 0.0150, 0.0050), (0.30, 0.0135, 0.0050), (0.55, 0.0175, 0.0046), (0.80, 0.0180, 0.0044), (0.90, 0.0110, 0.0036), (1.04, 0.0045, 0.0028)].iter().map(|(t, w, d)| (plate(*t), [w * k * thick, d * k * thick])).collect();
        path(&mut m, &line, [0., -1., 0.], 0.004 * k);
        // Notched at its top and where each rib comes to it.
        m.pieces.push(Piece::new(Shape::Lump(Form::Egg { at: add(plate(-0.02), [0., 0., 0.004 * k]), r: [0.0095 * k, 0.02 * k, 0.0075 * k], turn: STRAIGHT }), What::Take(0.003 * k), m.part));
        let (s, up, _) = skin(m, plate(0.5), 0.0022 * k, 520. * share, &|_| 0.008);
        let told = along_it(&s, &up, top, low, 0.3, kind::BONE);
        let n = s.at.len();
        b.put(s, "Bone", false, vec![bone(b); n], told, Some(up));
    }
    // ---- the ribs, and their gristle on to the breastbone
    let (mut s, mut told, mut held) = (Skin::default(), Vec::new(), Vec::new());
    let (mut gs, mut gtold, mut gheld) = (Skin::default(), Vec::new(), Vec::new());
    let mut before: [V3; 4] = [[0.; 3]; 4];
    for (i, [w, d, round, fall]) in RIBS.iter().enumerate() {
        let (z, ..) = all[16 - i];
        let (at, _, _) = on_column(j, z);
        let k = j.k;
        let hoop = |t: f32| -> V3 {
            // From beside its piece of the back, out behind that, round the flank and in to the front.
            let a = (1.5 + (round - 1.5) * t).to_radians();
            let (sn, cs) = a.sin_cos();
            let mid = at[1] + 0.012 * k - d * k * 0.86;
            let x = 0.011 * k * (1. - ease(t / 0.12)) + w * wide * k * sn.powf(0.86);
            let y = mid + d * k * if cs > 0. { cs.powf(0.80) * 1.04 } else { -(-cs).powf(0.92) * 1.02 };
            [x, y, z + 0.006 * k - fall * k * (0.10 * t + 0.90 * ease(t * 0.96))]
        };
        let n = some(12., 8);
        // Tall and thin, its height along the flank, a knob at the back where it turns.
        let rings: Vec<Ring> = (0..n).map(|q| {
            let t = q as f32 / (n - 1) as f32;
            let h = between(&[[0., 0.0062], [0.05, 0.0044], [0.10, 0.0062], [0.3, 0.0066], [0.75, 0.0072], [1., 0.0080]], t) * if i == 0 { 1.25 } else if i > 9 { 0.8 } else { 1. };
            Ring { at: hoop(t), r: [h * k * thick.sqrt(), between(&[[0., 0.0056], [0.08, 0.0046], [0.4, 0.0036], [1., 0.0038]], t) * k * thick] }
        }).collect();
        let out = unit(sub(hoop(0.05), hoop(0.10)));
        let start = cross([0., 0., 1.], out);
        let start = if start[1] < 0. { mul(start, -1.) } else { start };
        let (one, uv) = tube(&rings, start, some(8., 6), [0.4, 0.4]);
        let root = held_at(j, b, z);
        let front = bone(b);
        let give = if i < 10 { 0.80 } else { 0. };
        held.extend(uv.iter().map(|[_, v]| mixed(&root, &front, give * ease((v - 0.15) / 0.85))));
        told.extend(uv.iter().map(|[u, v]| [*v, 0.8 - 0.6 * (2. * v - 1.).abs(), (u * 2. * PI).cos() * 0.5, (i as f32 * 0.29).fract(), 0., kind::BONE]));
        join(&mut s, one);
        let end = hoop(1.);
        if i < 10 {
            // Seven go to the breastbone, three to the one above them.
            let to = if i < 7 {
                let t = [0.13f32, 0.27, 0.41, 0.54, 0.66, 0.76, 0.84][i];
                let p = plate(t);
                [p[0] + [0.024f32, 0.0145, 0.0155, 0.0165, 0.0170, 0.0150, 0.0110][i] * k, p[1] + 0.001 * k, p[2]]
            } else { curve(&before, 0.50 + 0.04 * (i - 7) as f32) };
            let way = unit(sub(end, hoop(0.97)));
            let l = len(sub(to, end));
            let mid = add(add(end, mul(way, 0.45 * l)), [0., -0.004 * k, -0.10 * l * (i as f32 / 6.).min(1.5)]);
            let line = [sub(end, mul(way, 0.004 * k)), lerp(end, mid, 0.55), lerp(mid, to, 0.40), to];
            before = line;
            let h = (0.0064 + 0.0003 * i as f32) * k;
            let rings: Vec<Ring> = (0..some(7., 5)).map(|q| { let t = q as f32 / (some(7., 5) - 1) as f32; Ring { at: curve(&line, t), r: [h * (1. - 0.12 * t), 0.0040 * k] } }).collect();
            let (one, uv) = tube(&rings, [0., -1., 0.], some(8., 6), [0.2, 0.3]);
            let tip = mixed(&root, &front, give);
            gheld.extend(uv.iter().map(|[_, v]| mixed(&tip, &front, *v)));
            gtold.extend(uv.iter().map(|[u, v]| [*v, *u, 0., 0.5, 0., kind::GRISTLE]));
            join(&mut gs, one);
        }
    }
    b.put(s, "Bone", true, held, told, None);
    b.put(gs, "Gristle", true, gheld, gtold, None);
    girdle(j, b, share, thick, top);
}

/// The collarbone, and the blade behind the shoulder.
fn girdle(j: &Joints, b: &mut Body, share: f32, thick: f32, breast: V3) {
    let k = j.k;
    let shoulder = j.at("upperarm_l");
    let tip = add(shoulder, mul([-0.004, 0.006, 0.030], k));
    let from = add(breast, mul([0.022, 0.002, 0.004], k));
    let line = [from, add(lerp(from, tip, 0.33), mul([0., -0.012, 0.004], k)), add(lerp(from, tip, 0.68), mul([0., 0.012, 0.008], k)), tip];
    let (s, uv) = along(&line, &[[0., 0.0100 * k * thick], [0.12, 0.0068 * k * thick], [0.6, 0.0056 * k * thick], [0.85, 0.0080 * k * thick], [1., 0.0085 * k * thick]], 0.80, ((13. * share.sqrt()) as usize).max(8), [0., 0., 1.], ((9. * share.sqrt()) as usize).max(6), [0.35, 0.35]);
    let n = s.at.len();
    let id = b.id("clavicle_l");
    b.put(s, "Bone", true, vec![vec![(id, 1.)]; n], uv.iter().map(|[u, v]| [*v, 1. - (2. * v - 1.).abs(), (u * 2. * PI).cos(), 0.6, 0., kind::BONE]).collect(), None);
    // The blade: a thin three-cornered plate on the back of the ribs, with a ridge that ends over the shoulder.
    let mut m = pieces();
    let q = |x: f32, y: f32, z: f32| add(shoulder, mul([x, y, z], k));
    let (upper, lower, socket) = (q(-0.112, 0.064, 0.022), q(-0.094, 0.082, -0.122), q(-0.022, 0.012, -0.006));
    // A web of thin bars between its corners.
    let n = unit(cross(sub(lower, upper), sub(socket, upper)));
    let n = if n[1] < 0. { mul(n, -1.) } else { n };
    for t in [0.05f32, 0.18, 0.36, 0.54, 0.72] {
        let (a, c) = (lerp(upper, lower, t), lerp(socket, lower, (t * 1.05 - 0.05).max(0.)));
        let c2 = lerp(a, c, 0.5);
        path(&mut m, &[(a, [0.016 * k, 0.0026 * k * thick]), (add(c2, mul(n, 0.004 * k)), [0.018 * k, 0.0022 * k * thick]), (c, [0.014 * k, 0.0030 * k * thick])], n, 0.010 * k);
    }
    path(&mut m, &[(upper, [0.0050 * k * thick, 0.0034 * k * thick]), (lerp(upper, lower, 0.5), [0.0046 * k * thick, 0.0034 * k * thick]), (lower, [0.0080 * k * thick, 0.0046 * k * thick])], n, 0.006 * k);
    path(&mut m, &[(lower, [0.0070 * k * thick, 0.0046 * k * thick]), (add(lerp(lower, socket, 0.5), mul([0.004, 0., -0.004], k)), [0.0056 * k * thick, 0.0052 * k * thick]), (socket, [0.0100 * k * thick, 0.0090 * k * thick])], n, 0.006 * k);
    path(&mut m, &[(upper, [0.0040 * k * thick, 0.0030 * k * thick]), (q(-0.066, 0.040, 0.026), [0.0040 * k * thick, 0.0030 * k * thick]), (q(-0.034, 0.012, 0.012), [0.0070 * k * thick, 0.0060 * k * thick])], n, 0.006 * k);
    m.egg(q(-0.018, 0.010, -0.004), mul([0.0080, 0.0130, 0.0190], k), [0., 0., 0.], 0.008 * k, false);
    // Ridge and roof, and the beak before it.
    path(&mut m, &[(q(-0.112, 0.066, 0.004), [0.0052 * k, 0.0046 * k]), (q(-0.076, 0.072, 0.006), [0.0050 * k, 0.0130 * k]), (q(-0.036, 0.058, 0.016), [0.0054 * k, 0.0130 * k]), (q(-0.006, 0.040, 0.026), [0.0070 * k, 0.0080 * k]), (q(0.008, 0.014, 0.029), [0.0110 * k, 0.0052 * k])], n, 0.006 * k);
    path(&mut m, &[(q(-0.030, 0.006, 0.012), [0.0070 * k, 0.0070 * k]), (q(-0.028, -0.014, 0.014), [0.0058 * k, 0.0056 * k]), (q(-0.014, -0.024, 0.004), [0.0048 * k, 0.0046 * k])], [0., 0., 1.], 0.006 * k);
    let (s, up, _) = aside(m, lower, 0.0021 * k, 1350. * share, &|_| 0.008);
    let told = along_it(&s, &up, upper, lower, 0.2, kind::BONE);
    let n = s.at.len();
    b.put(s, "Bone", true, vec![vec![(id, 1.)]; n], told, Some(up));
}

/// The ring of the hips: a wing either side, the sacrum between them behind, the bars that meet in front and those one sits on.
fn hips(j: &Joints, b: &mut Body, share: f32, thick: f32) {
    let k = j.k;
    let hip = j.at("thigh_l");
    let w = hip[0] / (0.0955 * k);
    let q = |x: f32, y: f32, z: f32| [x * w * k, hip[1] + y * k, hip[2] + z * k];
    let mut m = pieces();
    let t = thick;
    let mut both = |line: &[(V3, [f32; 2])], over: V3, melt: f32| {
        let nodes: Vec<Node> = line.iter().map(|(at, r)| Node { at: *at, r: [r[0] * k * t, r[0] * k * t, r[1] * k * t, r[1] * k * t], square: 2. }).collect();
        m.put(Shape::Path(Box::new(Path::new(&nodes, over, [0.004 * k, 0.004 * k]))), What::Join(melt * k), true);
    };
    // The wing: its crest from front to back, and a thin hollow blade under that.
    let crest = [q(0.122, -0.046, 0.066), q(0.138, -0.026, 0.092), q(0.137, 0.008, 0.112), q(0.112, 0.044, 0.114), q(0.070, 0.074, 0.096), q(0.046, 0.082, 0.066)];
    both(&crest.map(|c| (c, [0.0066, 0.0062])), [0., 0., 1.], 0.008);
    let neck = [q(0.086, -0.016, 0.026), q(0.086, 0.004, 0.030), q(0.078, 0.022, 0.032), q(0.064, 0.040, 0.034)];
    for i in 0..8 {
        let t = i as f32 / 7.;
        let (n, c) = (curve(&neck, t), curve(&crest, 0.05 + 0.82 * t));
        let mid = add(lerp(n, c, 0.55), mul([0.008, -0.002, -0.004], k));
        // Flat along the crest, whichever way that runs there.
        let on = sub(curve(&crest, 0.09 + 0.82 * t), curve(&crest, 0.01 + 0.82 * t));
        both(&[(n, [0.0150, 0.0080]), (mid, [0.0185, 0.0046]), (c, [0.0170, 0.0054])], unit(cross(on, sub(c, n))), 0.012);
    }
    // Thick behind, where it is grown to the sacrum.
    both(&[(q(0.064, 0.036, 0.034), [0.0150, 0.0110]), (q(0.050, 0.052, 0.046), [0.0170, 0.0110]), (q(0.030, 0.058, 0.050), [0.0150, 0.0100])], [0., 1., 0.4], 0.012);
    both(&[(crest[4], [0.0110, 0.0080]), (q(0.050, 0.070, 0.066), [0.0130, 0.0090]), (q(0.030, 0.062, 0.062), [0.0110, 0.0080])], [0., 1., 0.4], 0.010);
    // Round the socket; then down to what it sits on, and the bars to the front.
    both(&[(q(0.074, 0.020, 0.026), [0.0150, 0.0130]), (q(0.074, 0.016, -0.014), [0.0140, 0.0140]), (q(0.066, 0.026, -0.052), [0.0110, 0.0130]), (q(0.058, 0.022, -0.082), [0.0120, 0.0150])], [0., 1., 0.], 0.014);
    both(&[(q(0.076, -0.018, 0.010), [0.0100, 0.0100]), (q(0.048, -0.040, -0.006), [0.0066, 0.0074]), (q(0.020, -0.050, -0.012), [0.0084, 0.0080])], [0., 0., 1.], 0.012);
    both(&[(q(0.014, -0.050, -0.012), [0.0096, 0.0080]), (q(0.012, -0.044, -0.034), [0.0084, 0.0070]), (q(0.030, -0.022, -0.062), [0.0048, 0.0074]), (q(0.054, 0.010, -0.084), [0.0070, 0.0100])], [0., -1., 0.], 0.009);
    m.egg(q(0.086, 0., 0.), mul([0.0260, 0.0310, 0.0310], k), [0.; 3], 0.012 * k, true);
    // The cup its thigh bone turns in, open to the side and ahead.
    for s in [1f32, -1.] { m.pieces.push(Piece::new(Shape::Lump(Form::Egg { at: [hip[0] * s + 0.004 * k * s, hip[1] - 0.002 * k, hip[2] - 0.002 * k], r: [0.0268 * k; 3], turn: STRAIGHT }), What::Take(0.004 * k), m.part)) }
    // The sacrum, a wedge that curves back under itself.
    let c = |y: f32, z: f32| [0., hip[1] + y * k, hip[2] + z * k];
    let line = [(c(0.034, 0.082), [0.040, 0.0170]), (c(0.056, 0.060), [0.037, 0.0150]), (c(0.074, 0.030), [0.026, 0.0115]), (c(0.076, 0.000), [0.016, 0.0080]), (c(0.062, -0.026), [0.0085, 0.0056]), (c(0.048, -0.040), [0.0042, 0.0040])];
    let nodes: Vec<Node> = line.iter().map(|(at, r)| Node { at: *at, r: [r[0] * w * k, r[0] * w * k, r[1] * k, r[1] * k], square: 2.3 }).collect();
    m.put(Shape::Path(Box::new(Path::new(&nodes, [0., 1., 0.3], [0.006 * k, 0.003 * k]))), What::Join(0.008 * k), false);
    m.egg(c(0.030, 0.090), mul([0.026, 0.018, 0.010], k), [14., 0., 0.], 0.008 * k, false);
    for i in 0..4 { let t = i as f32 / 3.; m.egg(add(lerp(c(0.076, 0.058), c(0.090, 0.004), t), [0., 0., 0.]), mul([0.0052, 0.0090, 0.0075], k), [0.; 3], 0.006 * k, false) }
    for i in 0..4 {
        // Two rows of holes down it.
        let t = i as f32 / 3.;
        let at = lerp([0.022 * w * k, hip[1] + 0.066 * k, hip[2] + 0.062 * k], [0.0115 * w * k, hip[1] + 0.084 * k, hip[2] + 0.010 * k], t);
        for s in [1f32, -1.] { m.pieces.push(Piece::new(Shape::Lump(Form::Egg { at: [at[0] * s, at[1], at[2]], r: mul([0.0036, 0.03, 0.0036], k), turn: STRAIGHT }), What::Take(0.002 * k), m.part)) }
    }
    let (s, up, _) = skin(m, c(0.055, 0.060), 0.0025 * k, 4000. * share, &|_| 0.0085);
    let told = s.at.iter().zip(&up).map(|(p, n)| [((p[2] - hip[2]) / (0.23 * k) + 0.45).clamp(0., 1.), 0.4, n[2], 0.4, 0., kind::BONE]).collect();
    let (n, id) = (s.at.len(), b.id("pelvis"));
    b.put(s, "Bone", false, vec![vec![(id, 1.)]; n], told, Some(up));
}

/// A long bone made of a line with thickness and lumps at its ends, on the left.
fn long_bone(b: &mut Body, bone: &str, line: &[(V3, [f32; 2])], over: V3, lumps: &[(V3, V3, f32)], cuts: &[(V3, V3, f32)], [cell, tris, own]: [f32; 3]) {
    let mut m = pieces();
    path(&mut m, line, over, cell * 4.);
    for (at, r, melt) in lumps { m.egg(*at, *r, [0.; 3], *melt, false) }
    for (at, r, melt) in cuts { take(&mut m, *at, *r, [0.; 3], *melt) }
    let (a, z) = (line[0].0, line[line.len() - 1].0);
    let d = sub(z, a);
    let l = dot(d, d);
    // Finer at its ends, where its shape is.
    let (s, up, _) = aside(m, lerp(a, z, 0.5), cell, tris, &|q| { let t = dot(sub(q, a), d) / l; 0.6 + 1.6 * ease((0.5 - (t - 0.5).abs()) / 0.32) });
    let told = along_it(&s, &up, a, z, own, kind::BONE);
    let (n, id) = (s.at.len(), b.id(bone));
    b.put(s, "Bone", true, vec![vec![(id, 1.)]; n], told, Some(up));
}

fn arm(j: &Joints, b: &mut Body, share: f32, t: f32) {
    let k = j.k;
    let (shoulder, elbow, wrist) = (j.at("upperarm_l"), j.at("lowerarm_l"), j.at("hand_l"));
    let r = |a: f32, c: f32| [a * k * t, c * k * t];
    let way = unit(sub(elbow, shoulder));
    // In the arm's own ways: down it, to the back, and out from the body.
    let [_, back, _] = axes(way, [0., 1., 0.]);
    let out = { let o = cross(back, way); if o[0] < 0. || o[2] < 0. { mul(o, -1.) } else { o } };
    let at = |d: f32, o: f32, y: f32| add(add(shoulder, mul(way, d * len(sub(elbow, shoulder)))), mul(add(mul(out, o), mul(back, y)), k));
    let e = 0.0215 * k * t;
    long_bone(b, "upperarm_l", &[(at(0.02, 0.004, 0.), r(0.0170, 0.0170)), (at(0.12, 0.008, 0.), r(0.0145, 0.0150)), (at(0.30, 0.005, 0.), r(0.0108, 0.0115)), (at(0.60, 0.001, 0.), r(0.0098, 0.0100)), (at(0.84, 0., 0.002), r(0.0150, 0.0080)), (at(0.975, 0., 0.), r(0.0225, 0.0085))], back,
        &[(at(-0.005, -0.006, 0.), [e; 3], 0.006 * k), (at(0.030, 0.017, -0.006), [0.0095 * k; 3], 0.008 * k), (at(0.985, -0.014, -0.002), [0.0105 * k; 3], 0.005 * k), (at(0.985, 0.012, -0.004), [0.0110 * k; 3], 0.005 * k), (at(0.945, -0.027, 0.002), [0.0070 * k; 3], 0.008 * k), (at(0.945, 0.024, 0.002), [0.0058 * k; 3], 0.008 * k)],
        &[(at(0.94, -0.004, 0.016), [0.0085 * k; 3], 0.004 * k)], [0.0027 * k, 640. * share, 0.1]);
    // Two in the forearm: the one the elbow is, and the one that turns about it to the thumb.
    let l = len(sub(wrist, elbow));
    let down = unit(sub(wrist, elbow));
    let thumb = j.at("thumb_01_l");
    let side = { let s = sub(thumb, wrist); unit(sub(s, mul(down, dot(s, down)))) };
    let face = { let f = cross(down, side); if f[1] < 0. { mul(f, -1.) } else { f } };
    let at = |d: f32, s: f32, y: f32| add(add(elbow, mul(down, d * l)), mul(add(mul(side, s), mul(face, y)), k));
    long_bone(b, "lowerarm_l", &[(at(-0.045, -0.007, 0.012), r(0.0095, 0.0085)), (at(0.04, -0.008, 0.008), r(0.0105, 0.0105)), (at(0.16, -0.010, 0.003), r(0.0082, 0.0088)), (at(0.55, -0.014, 0.001), r(0.0060, 0.0062)), (at(0.90, -0.015, 0.), r(0.0050, 0.0050)), (at(0.965, -0.015, 0.), r(0.0076, 0.0076))], face,
        &[(at(0.085, -0.007, -0.006), [0.0070 * k; 3], 0.006 * k), (at(0.985, -0.021, 0.004), [0.0034 * k; 3], 0.004 * k)], &[(at(0.012, -0.007, -0.011), [0.0125 * k; 3], 0.003 * k)], [0.0022 * k, 380. * share, 0.7]);
    long_bone(b, "lowerarm_l", &[(at(0.045, 0.012, -0.001), r(0.0112, 0.0112)), (at(0.085, 0.011, 0.), r(0.0072, 0.0072)), (at(0.16, 0.008, 0.), r(0.0080, 0.0076)), (at(0.50, 0.013, 0.), r(0.0066, 0.0060)), (at(0.82, 0.009, 0.), r(0.0086, 0.0070)), (at(0.955, 0.006, 0.), r(0.0148, 0.0090))], face,
        &[(at(0.145, 0.003, -0.002), [0.0060 * k; 3], 0.006 * k), (at(0.985, 0.017, 0.), [0.0050 * k; 3], 0.006 * k)], &[(at(1.02, 0.003, 0.), [0.012 * k, 0.008 * k, 0.012 * k], 0.003 * k)], [0.0022 * k, 380. * share, 0.45]);
    hand(j, b, share, t);
}

/// A finger's or a toe's bone: a waist between two ends, the further one a pulley.
fn small_bone(a: V3, z: V3, r: f32, over: V3, last: bool, rows: usize, sides: usize) -> (Skin, Vec<[f32; 2]>) {
    let gap = 0.05;
    let line = [lerp(a, z, gap), add(lerp(a, z, 0.5), mul(over, 0.10 * r)), lerp(a, z, 1. - gap)];
    let thick: &[[f32; 2]] = if last { &[[0., 1.12], [0.16, 1.02], [0.45, 0.62], [0.74, 0.60], [0.90, 0.80], [1., 0.52]] } else { &[[0., 1.12], [0.15, 1.08], [0.40, 0.70], [0.62, 0.66], [0.84, 0.94], [0.95, 1.0], [1., 0.80]] };
    let t: Vec<[f32; 2]> = thick.iter().map(|k| [k[0], k[1] * r]).collect();
    along(&line, &t, 0.84, rows, over, sides, [0.35, 0.45])
}

fn hand(j: &Joints, b: &mut Body, share: f32, t: f32) {
    let k = j.k;
    let some = |n: f32, least: usize| ((n * share.sqrt()).round() as usize).max(least);
    let wrist = j.at("hand_l");
    let names = ["thumb", "index", "middle", "ring", "pinky"];
    let joint = |f: &str, i: usize| j.at(&format!("{f}_0{i}_l"));
    let on = unit(sub(joint("middle", 1), wrist));
    let across = unit(sub(joint("pinky", 1), joint("index", 1)));
    let palm = unit(cross(on, across));
    // Out of its back, whichever way that is.
    let over = if dot(palm, [1., 0., 1.]) < 0. { mul(palm, -1.) } else { palm };
    let hand_id = b.id("hand_l");
    let stiff = |b: &mut Body, s: (Skin, Vec<[f32; 2]>), id: u16, own: f32| {
        let n = s.0.at.len();
        let told = s.1.iter().map(|[u, v]| [*v, 1. - (2. * v - 1.).abs(), (u * 2. * PI).cos(), own, 0., kind::BONE]).collect();
        b.put(s.0, "Bone", true, vec![vec![(id, 1.)]; n], told, None);
    };
    for (i, f) in names.iter().enumerate() {
        let r = [0.0062, 0.0056, 0.0058, 0.0053, 0.0047][i] * k * t.sqrt();
        let (rows, sides) = (some(8., 6), some(8., 6));
        // In the palm: from the wrist's small bones to the knuckle.
        let knuckle = joint(f, 1);
        if i > 0 {
            let root = add(wrist, add(mul(on, 0.027 * k), mul(across, (i as f32 - 2.45) * 0.0108 * k)));
            stiff(b, small_bone(root, knuckle, r * 1.12, over, false, rows, sides), hand_id, i as f32 * 0.17);
        }
        let mut at = [knuckle, joint(f, 2), joint(f, 3), [0.; 3]];
        at[3] = add(at[2], mul(unit(sub(at[2], at[1])), [0.0235, 0.0172, 0.0185, 0.0176, 0.0148][i] * k));
        for q in 0..3 {
            let id = b.id(&format!("{f}_0{}_l", q + 1));
            let thin = [1., 0.90, 0.78][q] * if i == 0 && q == 0 { 1.12 } else { 1. };
            stiff(b, small_bone(at[q], at[q + 1], r * thin, over, q == 2, rows, sides), id, (i * 3 + q) as f32 * 0.13 % 1.);
        }
    }
    // Eight pebbles in two rows.
    let mut m = pieces();
    let at = |d: f32, s: f32, o: f32| add(wrist, mul(add(mul(on, d), add(mul(across, s), mul(over, o))), k));
    for (d, s, r) in [(0.0070, -0.0100, 0.0080), (0.0060, 0.0015, 0.0080), (0.0075, 0.0115, 0.0068), (0.0185, -0.0165, 0.0074), (0.0200, -0.0075, 0.0060), (0.0190, 0.0020, 0.0080), (0.0190, 0.0130, 0.0078)] {
        m.egg(at(d, s, -0.0006), [r * k * 0.94; 3], [0.; 3], 0.0004 * k, false);
    }
    let (s, up, _) = aside(m, at(0.006, 0.0015, 0.), 0.0015 * k, 620. * share, &|_| 0.004);
    let told = s.at.iter().zip(&up).map(|(_, n)| [0.1, 0.1, n[2], 0.5, 0., kind::BONE]).collect();
    let n = s.at.len();
    b.put(s, "Bone", true, vec![vec![(hand_id, 1.)]; n], told, Some(up));
}

fn leg(j: &Joints, b: &mut Body, share: f32, t: f32) {
    let k = j.k;
    let (hip, knee, ankle, ball) = (j.at("thigh_l"), j.at("calf_l"), j.at("foot_l"), j.at("ball_l"));
    let r = |a: f32, c: f32| [a * k * t, c * k * t];
    let at = |d: f32, o: f32, y: f32| add(lerp(hip, knee, d), mul([o, y, 0.], k));
    // The head on its neck, out to the knob one feels at the hip, and down in a slight bow to two rounds.
    long_bone(b, "thigh_l", &[(at(0.055, 0.052, 0.006), r(0.0150, 0.0165)), (at(0.14, 0.038, 0.002), r(0.0158, 0.0160)), (at(0.30, 0.026, -0.006), r(0.0132, 0.0138)), (at(0.60, 0.011, -0.008), r(0.0130, 0.0134)), (at(0.82, 0.002, -0.004), r(0.0190, 0.0160)), (at(0.945, 0., 0.), r(0.0340, 0.0210))], [0., 1., 0.],
        &[(hip, [0.0246 * k; 3], 0.003 * k), (lerp(hip, at(0.050, 0.046, 0.004), 0.45), mul([0.0170, 0.0140, 0.0150], k), 0.010 * k), (lerp(hip, at(0.055, 0.050, 0.004), 0.75), mul([0.0170, 0.0150, 0.0165], k), 0.010 * k), (at(0.028, 0.060, 0.008), mul([0.0120, 0.0170, 0.0180], k), 0.010 * k), (at(0.135, 0.020, 0.016), mul([0.0085, 0.0085, 0.0110], k), 0.010 * k), (at(0.962, -0.0225, 0.010), mul([0.0150, 0.0245, 0.0205], k), 0.007 * k), (at(0.962, 0.0225, 0.010), mul([0.0150, 0.0240, 0.0205], k), 0.007 * k)],
        &[(at(0.985, 0., 0.030), mul([0.0085, 0.0170, 0.0160], k), 0.005 * k), (at(0.950, 0., -0.030), mul([0.0100, 0.0090, 0.0200], k), 0.006 * k)], [0.0030 * k, 860. * share, 0.15]);
    let at = |d: f32, o: f32, y: f32| add(lerp(knee, ankle, d), mul([o, y, 0.], k));
    long_bone(b, "calf_l", &[(at(0.048, 0., 0.006), r(0.0345, 0.0220)), (at(0.11, -0.003, 0.003), r(0.0215, 0.0200)), (at(0.25, -0.006, -0.004), r(0.0128, 0.0160)), (at(0.60, -0.008, -0.004), r(0.0108, 0.0125)), (at(0.88, -0.007, 0.), r(0.0140, 0.0130)), (at(0.955, -0.006, 0.), r(0.0195, 0.0170))], [0., 1., 0.],
        &[(at(0.036, -0.0190, 0.006), mul([0.0180, 0.0210, 0.0100], k), 0.006 * k), (at(0.036, 0.0190, 0.006), mul([0.0180, 0.0210, 0.0100], k), 0.006 * k), (at(0.120, 0.002, -0.020), mul([0.0095, 0.0080, 0.0160], k), 0.010 * k), (at(1.015, -0.0240, -0.002), mul([0.0065, 0.0110, 0.0130], k), 0.008 * k)],
        &[(add(ankle, mul([0., -0.003, -0.003], k)), mul([0.0172, 0.0215, 0.0237], k), 0.003 * k)], [0.0030 * k, 720. * share, 0.55]);
    long_bone(b, "calf_l", &[(at(0.085, 0.031, 0.022), r(0.0100, 0.0105)), (at(0.15, 0.031, 0.020), r(0.0064, 0.0066)), (at(0.50, 0.027, 0.012), r(0.0058, 0.0062)), (at(0.86, 0.024, 0.008), r(0.0066, 0.0070)), (at(0.985, 0.024, 0.006), r(0.0072, 0.0115)), (at(1.045, 0.024, 0.006), r(0.0052, 0.0080))], [0., 1., 0.], &[], &[], [0.0022 * k, 340. * share, 0.85]);
    // The cap over the knee goes with the shin.
    let mut m = pieces();
    m.egg(add(knee, mul([0., -0.041, 0.012], k)), mul([0.0200, 0.0088, 0.0210], k), [0.; 3], 0.002, false);
    m.egg(add(knee, mul([0., -0.039, -0.006], k)), mul([0.0100, 0.0068, 0.0110], k), [0.; 3], 0.006 * k, false);
    let (s, up, _) = aside(m, add(knee, mul([0., -0.041, 0.012], k)), 0.0020 * k, 200. * share, &|_| 0.006);
    let told = s.at.iter().zip(&up).map(|(_, n)| [0.5, 0.2, n[2], 0.35, 0., kind::BONE]).collect();
    let n = s.at.len();
    let (calf, thigh) = (b.id("calf_l"), b.id("thigh_l"));
    b.put(s, "Bone", true, vec![vec![(calf, 0.62), (thigh, 0.38)]; n], told, Some(up));
    foot(j, b, share, t, ankle, ball);
}

fn foot(j: &Joints, b: &mut Body, share: f32, t: f32, ankle: V3, ball: V3) {
    let k = j.k;
    let some = |n: f32, least: usize| ((n * share.sqrt()).round() as usize).max(least);
    let (id, toes) = (b.id("foot_l"), b.id("ball_l"));
    let q = |x: f32, y: f32, z: f32| [ankle[0] + x * k, ankle[1] + y * k, z * k];
    // The heel, the bone on it that the shin stands on, and the wedges of the arch.
    let mut m = pieces();
    path(&mut m, &[(q(0.002, 0.050, 0.0300), [0.0165 * k * t, 0.0235 * k]), (q(0.003, 0.026, 0.0330), [0.0150 * k * t, 0.0215 * k]), (q(0.008, -0.004, 0.0310), [0.0155 * k * t, 0.0150 * k]), (q(0.013, -0.030, 0.0290), [0.0130 * k * t, 0.0125 * k])], [0., 0., 1.], 0.008 * k);
    m.egg(q(0.001, 0.056, 0.0170), mul([0.0170, 0.0160, 0.0168], k), [0.; 3], 0.010 * k, false);
    let top = ankle[2] / k;
    m.egg([ankle[0], ankle[1] - 0.004 * k, ankle[2] - 0.0170 * k], mul([0.0165, 0.0235, 0.0165], k), [0.; 3], 0.0006 * k, false);
    // Its dome is up in the joint: with the foot let down it is the foremost, and not the shin, which would hold the foot off a floor.
    m.egg([ankle[0], ankle[1] - 0.003 * k, ankle[2] - 0.003 * k], mul([0.0150, 0.0190, 0.0215], k), [0.; 3], 0.004 * k, false);
    m.egg(q(-0.010, -0.030, top - 0.0270), mul([0.0125, 0.0140, 0.0130], k), [0.; 3], 0.003 * k, false);
    for (x, y, z, r) in [(-0.016, -0.0480, top - 0.0335, [0.0145, 0.0082, 0.0145]), (0.015, -0.0480, 0.0315, [0.0135, 0.0155, 0.0115]), (-0.019, -0.0680, top - 0.0400, [0.0090, 0.0125, 0.0145]), (-0.004, -0.0665, top - 0.0365, [0.0070, 0.0100, 0.0130]), (0.0055, -0.0640, top - 0.0395, [0.0072, 0.0115, 0.0125])] {
        m.egg(q(x, y, z), mul(r, k), [0.; 3], 0.0006 * k, false);
    }
    let (s, up, _) = aside(m, q(0.002, 0.030, 0.030), 0.0023 * k, 980. * share, &|_| 0.007);
    let mut s = s;
    s.at.iter_mut().for_each(|p| p[2] = p[2].max(0.));
    let told = s.at.iter().zip(&up).map(|(_, n)| [0.1, 0.25, n[2], 0.45, 0., kind::BONE]).collect();
    let n = s.at.len();
    b.put(s, "Bone", true, vec![vec![(id, 1.)]; n], told, Some(up));
    // Five rays: one bone each to the ball, then toes that lie flat.
    let stiff = |b: &mut Body, s: (Skin, Vec<[f32; 2]>), id: u16, own: f32| {
        let (mut s, uv) = s;
        s.at.iter_mut().for_each(|p| p[2] = p[2].max(0.));
        let n = s.at.len();
        let told = uv.iter().map(|[u, v]| [*v, 1. - (2. * v - 1.).abs(), (u * 2. * PI).cos(), own, 0., kind::BONE]).collect();
        b.put(s, "Bone", true, vec![vec![(id, 1.)]; n], told, None);
    };
    let (rows, sides) = (some(8., 6), some(8., 6));
    for i in 0..5 {
        let x = i as f32;
        let r = [0.0098, 0.0062, 0.0060, 0.0060, 0.0064][i] * k * t.sqrt();
        let root = q([-0.021, -0.006, 0.0045, 0.0145, 0.0250][i], [-0.082, -0.080, -0.078, -0.066, -0.056][i], [top - 0.0480, top - 0.0410, top - 0.0440, 0.0320, 0.0240][i]);
        let head = [ball[0] + (-0.0225 + 0.0145 * x) * k, ball[1] + [0.000, -0.0040, 0.0010, 0.0090, 0.0200][i] * k, r * 1.02];
        stiff(b, small_bone(root, head, r, [0., 0., 1.], false, rows, sides), id, x * 0.21);
        let way = unit([-0.02 + 0.035 * x, -1., 0.]);
        let long: &[f32] = if i == 0 { &[0.032, 0.025] } else { &[[0.025, 0.013, 0.011], [0.023, 0.0115, 0.0105], [0.021, 0.0095, 0.0100], [0.019, 0.0080, 0.0095]][i - 1] };
        let mut at = head;
        for (n, l) in long.iter().enumerate() {
            let small = r * [0.92, 0.78, 0.72][n.min(2)];
            let lift = if n == 0 && i > 0 { 0.0060 * k } else { 0. };
            let mut to = add(at, mul(way, l * k));
            to[2] = small + lift;
            stiff(b, small_bone(at, to, small, [0., 0., 1.], n + 1 == long.len(), rows, sides), toes, (x * 0.31 + n as f32 * 0.4) % 1.);
            at = to;
        }
    }
}
