//! A mouth cut into a body: a lip that rolls in, gums, teeth in rows round it, and a throat that
//! goes down into the dark, no deeper and no wider than the body it is in.

use super::soup::{Point, Soup};
use super::{ease, round, Site};
use crate::hide::marks::chance;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use serde::Serialize;
use std::f32::consts::{PI, TAU};

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Maw {
    /// From side to side and from top to bottom, in metres; 0: as wide as the body lets it be, and as high as wide.
    pub wide: f64,
    pub high: f64,
    /// 0: as deep as the body lets it be.
    pub deep: f64,
    pub turn: f64,
    /// How thick the lip is, in metres; 0 is by its size.
    pub lip: f64,
    pub teeth: u32,
    pub rows: u32,
    pub long: f64,
    /// How much the teeth curve inward, in degrees, and how unlike they are, 0 to 1.
    pub bend: f64,
    pub uneven: f64,
    /// The share of them that is gone.
    pub missing: f64,
    /// How long, in metres; none for 0.
    pub tongue: f64,
    pub flesh: String,
    pub fang: String,
}

/// A place on the gums a tooth may stand on.
#[derive(Clone)]
struct Root {
    at: V3,
    /// Into the mouth, out of the body, and along the gum.
    into: V3,
    out: V3,
    way: V3,
    hold: Point,
}

fn mean(p: &[&Point]) -> Point {
    let k = 1. / p.len().max(1) as f32;
    let mut out = Point::default();
    for q in p {
        for (b, w) in &q.hang { match out.hang.iter_mut().find(|x| x.0 == *b) { Some(x) => x.1 += w * k, None => out.hang.push((*b, w * k)) } }
        for (b, d) in &q.moves { match out.moves.iter_mut().find(|x| x.0 == *b) { Some(x) => x.1 = add(x.1, mul(*d, k)), None => out.moves.push((*b, mul(*d, k))) } }
    }
    out.hang.sort_by(|a, b| b.1.total_cmp(&a.1));
    out.hang.truncate(4);
    out
}

pub fn cut(site: &mut Site, m: &Maw) -> Result<Vec<String>, String> {
    let tree = site.tree();
    let f0 = site.frame;
    // Which way the skin faces there on the whole, not at one point of it.
    let reach = if m.wide > 0. { m.wide as f32 * 0.5 } else { 0.12 * site.size };
    let whole = site.s.p.iter().filter(|p| len(sub(p.at, f0.at)) < reach && dot(p.up, f0.z) > 0.2).fold([0f32; 3], |s, p| add(s, p.up));
    let z = if len(whole) > 0. { unit(add(unit(whole), f0.z)) } else { f0.z };
    let mut f = super::Frame::new(f0.at, z, m.turn as f32);
    // How far the skin goes on facing out, each way from the middle.
    let far = |f: &super::Frame, way: V3| -> f32 {
        let step = 0.01 * site.size;
        let (mut last, mut lost) = (0., 0);
        // Beside the middle a little: a ray right down a seam can slip between its triangles.
        let by = mul(add(f.x, f.y), 7e-4 * site.size);
        for k in 1..90 {
            let r = k as f32 * step;
            let from = add(add(add(f.at, by), mul(way, r)), mul(f.z, 0.25 * site.size));
            let Some(h) = tree.ray(from, mul(f.z, -1.), 0.7 * site.size) else { lost += 1; if lost > 1 { break } continue };
            let [a, b, c] = tree.triangles()[h.tri as usize];
            // No farther than where it turns away or something else begins.
            let up = unit(cross(sub(b, a), sub(c, a)));
            if dot(up, f.z) < 0.34 || (h.t - 0.25 * site.size).abs() > 0.05 * site.size + 1.1 * r { break }
            last = r;
        }
        last
    };
    // As large as it can be, its middle is the middle of the room there is.
    for _ in 0..2 {
        let (rx, lx, uy, dy) = (far(&f, f.x), far(&f, mul(f.x, -1.)), far(&f, f.y), far(&f, mul(f.y, -1.)));
        let to = add(mul(f.x, if m.wide > 0. { 0. } else { (rx - lx) / 2. }), mul(f.y, if m.high > 0. { 0. } else { (uy - dy) / 2. }));
        if len(to) < 0.01 * site.size { break }
        let from = add(add(f.at, to), mul(f.z, 0.25 * site.size));
        let Some(h) = tree.ray(from, mul(f.z, -1.), 0.7 * site.size) else { break };
        f.at = add(from, mul(f.z, -h.t));
    }
    let (rx, lx, uy, dy) = (far(&f, f.x), far(&f, mul(f.x, -1.)), far(&f, f.y), far(&f, mul(f.y, -1.)));
    let (fits_w, fits_h) = (rx.min(lx) * 2., uy.min(dy) * 2.);
    let wide = if m.wide > 0. { m.wide as f32 } else { fits_w * 0.92 };
    let high = if m.high > 0. { m.high as f32 } else { (if m.wide > 0. { wide } else { wide.max(fits_h * 0.7) }).min(fits_h * 0.96) };
    if wide < 0.012 * site.size || high < 0.004 * site.size { return Err(format!("there is no room for a maw here: the skin round this place faces out for {:.2} m by {:.2} m", fits_w, fits_h)) }
    if wide > fits_w * 1.02 || high > fits_h * 1.02 { return Err(format!("a maw {wide:.2} m wide and {high:.2} m high does not fit here: the body faces out for {:.2} m by {:.2} m round this place. Leave wide= and high= out for as large as fits", fits_w * 0.95, fits_h * 0.95)) }
    let (a, b) = (wide / 2., high / 2.);
    let small = a.min(b);
    let about = PI * (3. * (a + b) - ((3. * a + b) * (a + 3. * b)).sqrt());
    let cell = about / if site.fine { 420. } else { 110. };
    let lip = if m.lip > 0. { m.lip as f32 } else { (small * 0.075).clamp(0.002, 0.03) };
    // ---- the skin made fine near it, and cut
    let seed = site.seed;
    let turn = |l: V3| (l[1] / b).atan2(l[0] / a).rem_euclid(TAU) / TAU;
    let edge = |t: f32| 1. + 0.030 * round(seed, 1, 5., t) + 0.012 * round(seed, 2, 13., t);
    let off = |l: V3| ((l[0] / a).hypot(l[1] / b) - edge(turn(l))) * small;
    let near = |p: V3| { let l = f.of(p); if l[2] < -1.2 * a.max(b) { f32::MAX } else { off(l).abs() } };
    let band = 0.35 * small + 2. * cell;
    site.s.finer(&|p| { let d = near(p); if d > small * 2.5 + 0.1 * site.size { f32::MAX } else { cell + 0.45 * (d - band).max(0.) } });
    site.s.flip(&|p| near(p) < band * 1.5);
    let inside = |p: &Point| {
        let l = f.of(p.at);
        (-off(l)).min((dot(p.up, f.z) - 0.02) * small * 2.).min(l[2] + 1.3 * a.max(b))
    };
    let mut loops = site.s.carve(&inside);
    if loops.is_empty() { return Err("the skin could not be cut here".into()) }
    let ring = loops.remove(0);
    if loops.iter().any(|l| l.len() > 9) || ring.len() < 12 { return Err("something else of the body is before this place, an arm or a leg: make the maw smaller, or move it".into()) }
    for l in loops { fill(site.s, &l) }
    // ---- the lip swells and the skin behind it is drawn toward it in folds
    let folds = (about / (0.085 * a.max(b)).max(1e-4)).round().clamp(9., 60.);
    let wave = |t: f32, k: u32, n: f32| ((t * n + 0.35 * round(seed, 20 + k, 7., t)) * TAU).cos();
    let swell = |l: V3| -> f32 {
        let d = off(l);
        if d > small * 1.1 { return 0. }
        let t = turn(l);
        let u = (d / (small * 0.85)).clamp(0., 1.);
        let bump = lip * 1.1 * ((1. - ((d - lip * 0.9) / (lip * 2.6)).powi(2)).max(0.)).powi(2);
        // Sharp furrows between round folds; they part again farther out.
        let fold = |w: f32| 1. - (1. - (w * 0.5 + 0.5)).powf(2.6) * 1.35;
        let own = 0.7 + 0.5 * round(seed, 31, 9., t);
        let folds = lip * 0.62 * own * (fold(wave(t, 0, folds)) * (1. - ease((u - 0.15) / 0.5)) + 0.7 * fold(wave(t, 1, (folds * 0.5).round())) * ease(u / 0.25) * (1. - ease((u - 0.35) / 0.65)));
        bump + folds
    };
    for (v, p) in site.s.p.iter_mut().enumerate() {
        let l = f.of(p.at);
        if l[2] < -1.2 * a.max(b) || dot(p.up, f.z) < -0.1 { continue }
        let h = swell(l) * ease(0.3 + 2. * dot(p.up, f.z));
        if h != 0. { p.at = add(p.at, mul(p.up, h)); site.s.touched[v] = true }
    }
    // ---- the way round it, smoothed
    let n = ring.len();
    let (i0, at) = (|i: usize, k: isize| (i as isize + k).rem_euclid(n as isize) as usize, |s: &Soup, i: usize| s.p[ring[i] as usize].at);
    let mut ways: Vec<[V3; 2]> = (0..n).map(|i| {
        let t = unit(sub(at(site.s, i0(i, 2)), at(site.s, i0(i, -2))));
        let up = site.s.p[ring[i] as usize].up;
        let mut c = unit(cross(up, t));
        if dot(c, sub(f.at, at(site.s, i))) < 0. { c = mul(c, -1.) }
        [c, up]
    }).collect();
    for _ in 0..4 {
        ways = (0..n).map(|i| [0, 1].map(|k| unit(add(ways[i][k], mul(add(ways[i0(i, 1)][k], ways[i0(i, -1)][k]), 0.5))))).collect();
    }
    let turns: Vec<f32> = (0..n).map(|i| turn(f.of(at(site.s, i)))).collect();
    // ---- where teeth stand
    let long = if m.long > 0. { m.long as f32 } else { small * 0.42 };
    let teeth = m.teeth.max(1);
    let space = about / teeth as f32;
    let thick = (long * 0.16).min(space * 0.44);
    let places: Vec<Vec<(f32, u32)>> = (0..m.rows).map(|r| (0..m.teeth).filter_map(|k| {
        let id = r * 1000 + k;
        (chance(seed, 5000 + id) >= m.missing as f32).then(|| (((k as f32 + 0.5 * r as f32 + (chance(seed, 6000 + id) - 0.5) * 0.7 * m.uneven as f32) / teeth as f32).rem_euclid(1.), id))
    }).collect()).collect();
    // The gum is high round a root and low between two.
    let gummed = |t: f32, r: usize| places.get(r).map_or(0.35, |p| p.iter().map(|(at, _)| { let d = ((t - at + 0.5).rem_euclid(1.) - 0.5).abs() * about; (1. - (d / (space * 0.55)).powi(2)).max(0.) }).fold(0f32, f32::max));
    // ---- lip, gums, throat: ring after ring on as many points
    let (flesh, fang) = ((site.mats)(&m.flesh), (site.mats)(&m.fang));
    let own: Vec<Point> = ring.iter().map(|v| site.s.p[*v as usize].clone()).collect();
    let all: Point = mean(&own.iter().collect::<Vec<_>>());
    let skin = site.s.t.iter().rev().find(|t| t.v.iter().any(|v| ring.contains(v))).map_or(0, |t| t.mat);
    let gum = (lip * 1.25).max(thick * 1.15);
    let mut rows: Vec<(Vec<V3>, u32, [f32; 2])> = Vec::new();
    let mut at0: Vec<V3> = own.iter().map(|p| p.at).collect();
    let arc = if site.fine { 7 } else { 3 };
    for k in 1..=arc {
        let (s, c) = (k as f32 / arc as f32 * 2.45).sin_cos();
        rows.push(((0..n).map(|i| {
            // Torn along its inner edge.
            let rag = 1. + 0.18 * round(seed, 41, 23., turns[i]) * (k as f32 / arc as f32);
            add(at0[i], add(mul(ways[i][0], lip * s * rag), mul(ways[i][1], lip * (c - 1.) * rag)))
        }).collect(), if (k as f32) < arc as f32 * 0.45 { skin } else { flesh }, [0., 0.]));
    }
    at0 = rows.last().map(|r| r.0.clone()).unwrap_or(at0);
    let mut roots: Vec<Vec<Root>> = Vec::new();
    for r in 0..m.rows.max(1) as usize {
        let steps = if site.fine { 9 } else { 4 };
        let g = gum * (1. - 0.18 * r as f32);
        for k in 1..=steps {
            let x = k as f32 / steps as f32 * PI;
            rows.push(((0..n).map(|i| {
                let high = g * (0.55 + 0.75 * gummed(turns[i], r)) * (1. + 0.12 * round(seed, 42 + r as u32, 31., turns[i]));
                add(at0[i], add(mul(ways[i][0], g * (1. - x.cos())), add(mul(ways[i][1], high * x.sin()), mul(f.z, -0.35 * g * (1. - x.cos()) * r as f32))))
            }).collect(), flesh, [0.02, 0.]));
            if k == steps / 2 {
                let crest = &rows[rows.len() - 1].0;
                roots.push((0..n).map(|i| Root { at: crest[i], into: ways[i][0], out: ways[i][1], way: unit(sub(crest[i0(i, 1)], crest[i0(i, -1)])), hold: own[i].clone() }).collect());
            }
        }
        at0 = rows.last().map(|r| r.0.clone()).unwrap_or(at0);
    }
    // The throat, inside the body all the way: rays from its middle say how much room there is.
    let mid = at0.iter().fold([0f32; 3], |s, p| add(s, mul(*p, 1. / n as f32)));
    let back = tree.ray(add(mid, mul(f.z, -1e-3)), mul(f.z, -1.), 3. * site.size).map_or(0.5 * a, |h| h.t);
    let deep = if m.deep > 0. {
        if m.deep as f32 > back * 0.96 { return Err(format!("a throat {:.2} m deep would come out at the back: the body is {back:.2} m thick behind this maw", m.deep)) }
        m.deep as f32
    } else { back * 0.80 };
    let many = if site.fine { 54 } else { 13 };
    let ribs = (deep / (0.16 * a.max(b).max(deep * 0.4))).round().clamp(4., 11.);
    let round_mid: Vec<V3> = at0.iter().map(|p| { let d = sub(*p, mid); sub(d, mul(f.z, dot(d, f.z))) }).collect();
    let fall: Vec<f32> = at0.iter().map(|p| dot(sub(*p, mid), f.z)).collect();
    // Two points close together have rolled past each other in the lip here and there: in order again, or all the throat
    // below them is a strip with its back out.
    let round_in: Vec<V3> = {
        let mut a: Vec<f32> = round_mid.iter().map(|d| dot(*d, f.y).atan2(dot(*d, f.x))).collect();
        for i in 1..n { a[i] = a[i - 1] + (a[i] - a[i - 1] + PI).rem_euclid(2. * PI) - PI }
        let whole = 2. * PI * (a[n - 1] - a[0]).signum();
        let step = |a: &[f32], i: usize| if i + 1 < n { a[i + 1] - a[i] } else { a[0] + whole - a[i] };
        for _ in 0..400 {
            if (0..n).all(|i| step(&a, i) / whole * n as f32 > 0.3) { break }
            a = (0..n).map(|i| a[i] + 0.25 * (step(&a, i) - step(&a, i0(i, -1)))).collect();
        }
        a.iter().map(|a| add(mul(f.x, a.cos()), mul(f.y, a.sin()))).collect()
    };
    for k in 1..=many {
        let s = k as f32 / many as f32;
        // Steep at first and then on in, narrowing.
        let down = deep * (0.18 * s + 0.82 * s.powf(1.35));
        let hub = add(mid, mul(f.z, -down));
        let shut = (1. - s.powf(1.9)).max(0.).powf(0.62) * 0.94 + 0.05;
        rows.push(((0..n).map(|i| {
            let t = turns[i];
            let (l, way) = (len(round_mid[i]), round_in[i]);
            let wob = 1. + 0.06 * round(seed, 60, 4., t) * s + 0.05 * round(seed, 61, 9., t) * (s * PI).sin();
            let rib = if site.fine {
                let x = (s.powf(0.8) * ribs + 0.22 * round(seed, 62, 5., t) + 0.1 * round(seed, 63, 17., t)).fract();
                // Round ridges with tight creases between them.
                (1. - (2. * x - 1.).powi(2)).max(0.).sqrt() * 0.085 * ease(s * 5.) * (1. - 0.6 * s) + 0.02 * round(seed, 64 + (s * 9.) as u32, 29., t)
            } else { 0.045 * ease(s * 5.) * (1. - 0.6 * s) };
            let r = l * shut * wob * (1. - rib);
            let room = tree.ray(hub, way, 4. * site.size).map_or(r, |h| h.t * 0.93 - 0.004 * site.size);
            add(add(hub, mul(way, r.min(room.max(0.02 * a)))), mul(f.z, fall[i] * (1. - s).powi(3)))
        }).collect(), flesh, [0.05 + 0.95 * s, 0.]));
    }
    let part = site.part;
    let mut before = ring.clone();
    let count = rows.len();
    for (j, (pts, mat, mark)) in rows.into_iter().enumerate() {
        let s = mark[0].max(0.);
        let ids: Vec<u32> = pts.into_iter().enumerate().map(|(i, at)| {
            let hold = Point::between(&Point { at: [0.; 3], ..own[i].clone() }, &Point { at: [0.; 3], up: own[i].up, ..all.clone() }, ease(s * 1.6));
            site.s.push(Point { at, up: [0.; 3], mark: [mark[0], turns[i]], hang: hold.hang, moves: hold.moves, crust: [0.; 2], face: hold.face })
        }).collect();
        site.s.band(&before, &ids, mat, if mat == flesh { part } else { 0 });
        if j + 1 == count { fill(site.s, &ids) }
        before = ids;
    }
    // ---- teeth, each with its torn collar of gum
    for (r, row) in places.iter().enumerate() {
        for (t, id) in row {
            let root = stand(&roots[r], &turns, *t);
            tooth(site, m, &root, [long * (1. - 0.28 * r as f32), thick * (1. - 0.2 * r as f32)], *id, [fang, flesh], part);
        }
    }
    let mut names = vec![m.flesh.clone(), m.fang.clone()];
    if m.tongue > 0. {
        let low = -b * 0.45;
        tongue(site, (f, mid), [m.tongue as f32, a, b, deep, low], &all, flesh, part + 2);
        names.push(m.flesh.clone());
    }
    Ok(names)
}

/// A ring closed over: a fan about its middle. Its points go as [`Soup::carve`] gives them.
fn fill(s: &mut Soup, ring: &[u32]) {
    let k = 1. / ring.len() as f32;
    let at = ring.iter().fold([0f32; 3], |a, v| add(a, mul(s.p[*v as usize].at, k)));
    let of = s.t.iter().rev().find(|t| t.v.contains(&ring[0])).copied();
    let mid = Point { at, up: [0.; 3], ..s.p[ring[0] as usize].clone() };
    let mid = s.push(mid);
    for i in 0..ring.len() { s.face([ring[i], mid, ring[(i + 1) % ring.len()]], of.map_or(0, |t| t.mat), of.map_or(0, |t| t.part)) }
}

/// The gum at a share of the way round.
fn stand(ring: &[Root], turns: &[f32], t: f32) -> Root {
    let n = ring.len();
    let apart = |x: f32| (x + 0.5).rem_euclid(1.) - 0.5;
    let i = (0..n).min_by(|a, b| apart(turns[*a] - t).abs().total_cmp(&apart(turns[*b] - t).abs())).unwrap_or(0);
    let j = [(i + 1) % n, (i + n - 1) % n].into_iter().find(|j| apart(turns[*j] - t) * apart(turns[i] - t) <= 0.).unwrap_or(i);
    let (a, b) = (apart(turns[i] - t).abs(), apart(turns[j] - t).abs());
    let k = if a + b > 1e-9 { a / (a + b) } else { 0. };
    let (p, q) = (&ring[i], &ring[j]);
    Root { at: lerp(p.at, q.at, k), into: unit(lerp(p.into, q.into, k)), out: unit(lerp(p.out, q.out, k)), way: unit(lerp(p.way, q.way, k)), hold: Point::between(&p.hold, &q.hold, k) }
}

fn tooth(site: &mut Site, m: &Maw, r: &Root, [long, thick]: [f32; 2], id: u32, [fang, flesh]: [u32; 2], part: u32) {
    let c = |k: u32| chance(site.seed, 9000 + id * 16 + k);
    let un = m.uneven as f32;
    let long = long * (1. - 0.62 * un * c(0).powf(1.4)) * (1. + 0.12 * un * c(1));
    let thick = thick * (1. - 0.3 * un * c(2)) * (0.75 + 0.25 * (long / thick / 6.).min(1.));
    let broken = c(3) < 0.09 * un;
    let bend = (m.bend as f32).to_radians() * (1. + 0.5 * un * (c(4) - 0.5));
    // Out and a little in at the root, then over toward the middle.
    let lean = add(mul(r.way, (c(5) - 0.5) * 0.9 * un), mul(r.into, 0.42 + (c(6) - 0.5) * 0.6 * un));
    let first = unit(add(r.out, lean));
    let side = unit(cross(first, r.into));
    let toward = cross(side, first);
    let toward = if dot(toward, r.into) < 0. { mul(toward, -1.) } else { toward };
    let (rings, sides) = if site.fine { (18, 18) } else { (6, 8) };
    let end = if broken { 0.52 } else { 1. };
    let mut path = Vec::new();
    let mut at = sub(r.at, mul(first, thick * 1.1));
    let whole = long + thick * 1.1;
    let steps = 48;
    for k in 0..=steps {
        let s = k as f32 / steps as f32;
        let (sn, cs) = (bend * s.powf(0.9)).sin_cos();
        let d = add(mul(first, cs), mul(toward, sn));
        path.push((at, d));
        at = add(at, mul(d, whole / steps as f32));
    }
    let on = |s: f32| { let x = s * steps as f32; let i = (x as usize).min(steps - 1); let k = x - i as f32; (lerp(path[i].0, path[i + 1].0, k), unit(lerp(path[i].1, path[i + 1].1, k))) };
    let wave = c(7) * TAU;
    let shape: Vec<Vec<Point>> = (0..=rings).map(|k| {
        let s = (k as f32 / rings as f32).powf(0.9) * end * 0.985;
        let (p, d) = on(s);
        let front = unit(cross(side, d));
        // Fullest a little over the gum, then to a point.
        let r0 = thick * ((1. - s.powf(1.55)).max(0.).powf(0.8) * (0.86 + 0.22 * (s * 9.).min(1.)) + 0.02);
        (0..sides).map(|j| {
            let t = j as f32 / sides as f32;
            let (sn, cs) = (t * TAU).sin_cos();
            // An edge down its inner side, and shallow flutes.
            let r1 = r0 * (1. + 0.035 * (cs * 5. + wave).sin() * (1. - s) + if site.fine { 0.02 * (t * TAU * 7. + wave).sin() * (1. - s) } else { 0. });
            let jag = if broken && k == rings { (chance(site.seed, 40_000 + id * 40 + j as u32) - 0.6) * thick * 0.7 } else { 0. };
            Point { at: add(add(p, mul(d, jag)), add(mul(side, cs * r1 * 1.06), mul(front, sn * r1 * 0.80))), up: [0.; 3], mark: [s, t], ..r.hold.clone() }
        }).collect()
    }).collect();
    let (p, d) = on(end);
    let tip = Point { at: if broken { sub(p, mul(d, thick * 0.25)) } else { p }, up: [0.; 3], mark: [end, 0.], ..r.hold.clone() };
    site.tube(shape, fang, part + 1, Some(tip));
    // The gum stands up round it, torn.
    let (rings, sides) = if site.fine { (6, 20) } else { (2, 8) };
    let collar: Vec<Vec<Point>> = (0..=rings).map(|k| {
        let x = k as f32 / rings as f32;
        (0..sides).map(|j| {
            let t = j as f32 / sides as f32;
            let (sn, cs) = (t * TAU).sin_cos();
            let tall = thick * (0.55 + 0.75 * chance(site.seed, 50_000 + id * 64 + (j * 20 / sides) as u32) + 0.4 * sn.max(0.)) * (0.7 + 0.6 * un);
            let (p, d) = on(((x * tall + thick * 0.75) / whole).min(0.6));
            let front = unit(cross(side, d));
            let r1 = thick * (1.75 - 0.70 * ease(x * 1.15)) * if k == rings { 0.93 } else { 1. };
            Point { at: add(p, add(mul(side, cs * r1), mul(front, sn * r1 * 0.86))), up: [0.; 3], mark: [0.02, t], ..r.hold.clone() }
        }).collect()
    }).collect();
    site.tube(collar, flesh, part, None);
}

fn tongue(site: &mut Site, (f, mid): (super::Frame, V3), [long, a, _b, deep, low]: [f32; 5], hold: &Point, mat: u32, part: u32) {
    let (rings, sides) = if site.fine { (40, 32) } else { (14, 12) };
    let (wide, thick) = (a * 0.42, a * 0.15);
    let start = (deep * 0.55).min(long * 0.6);
    // Up from the throat's floor, over the lower lip and down at its end.
    let path = |s: f32| -> (V3, V3) {
        let of = |s: f32| { let y = s * long - start; add(add(mid, mul(f.z, y)), mul(f.y, low * 0.75 + a * 0.10 * (s * PI).sin() - 0.30 * long * (s - 0.62).max(0.).powf(1.5))) };
        (of(s), unit(sub(of(s + 0.02), of(s - 0.02))))
    };
    let of = |s: f32, t: f32| -> Point {
        let (p, d) = path(s);
        let up = unit(cross(d, f.x));
        let up = if dot(up, f.y) < 0. { mul(up, -1.) } else { up };
        let taper = (1. - (s - 0.12).max(0.).powf(2.6) * 1.35).max(0.).powf(0.55);
        let (sn, cs) = (t * TAU).sin_cos();
        let groove = 0.35 * (1. - (cs / 0.35).powi(2)).max(0.) * sn.max(0.);
        let sway = 0.10 * a * (s * 4. + chance(site.seed, 77) * 6.).sin() * s;
        Point { at: add(p, add(mul(f.x, cs * wide * taper + sway), mul(up, (sn - groove) * thick * (0.4 + 0.6 * taper)))), up: [0.; 3], mark: [0.10 * (1. - s), t], ..hold.clone() }
    };
    let rows: Vec<Vec<Point>> = (0..rings).map(|k| { let s = k as f32 / rings as f32; (0..sides).map(|j| of(s, j as f32 / sides as f32)).collect() }).collect();
    let tip = Point { at: path(1.).0, up: [0.; 3], mark: [0., 0.], ..hold.clone() };
    let rows = rows.into_iter().map(|mut r| { r.reverse(); r }).collect();
    site.tube(rows, mat, part, Some(tip));
}
