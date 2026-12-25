//! Shields: boards or steel bowed to an outline, a rim round them, a boss where the hand is, and straps behind.

use super::body::{boxed, ease, mix, oval, steps, Body, Kind, Lay, V2, Way};
use super::{Arm, Make, Sort, Table, ROOT};
use relay_mesh::math::{len, mul, sub, unit, V3};
use std::f32::consts::{PI, TAU};

pub static SHIELD: Table = Table {
    weapon: "shield",
    nums: &[("wide", 0.15, 1.2), ("tall", 0.15, 1.8), ("bow", 0., 0.4), ("thick", 0.002, 0.03), ("boss", 0., 0.2), ("arm", 0., 0.09)],
    words: &[("face", &["wood", "steel"]), ("rim", &["iron", "leather", "none"])],
    sorts: &[
        Sort { name: "round", also: &["viking"], nums: &[0.84, 0.845, 0.030, 0.010, 0.085, 0.], words: &["wood", "leather"] },
        Sort { name: "heater", also: &["knight"], nums: &[0.58, 0.72, 0.085, 0.011, 0., 0.], words: &["wood", "iron"] },
        Sort { name: "kite", also: &["norman"], nums: &[0.60, 1.16, 0.075, 0.011, 0.062, 0.], words: &["wood", "leather"] },
        Sort { name: "tower", also: &["scutum", "pavise"], nums: &[0.66, 1.04, 0.150, 0.012, 0.082, 0.], words: &["wood", "iron"] },
        Sort { name: "buckler", also: &["small"], nums: &[0.33, 0.33, 0.026, 0.0028, 0.066, 0.], words: &["steel", "iron"] },
    ],
    make,
};

/// The outline, once round from the top, evenly.
fn outline(kind: &str, w: f32, t: f32, n: usize) -> Vec<V2> {
    let half: Vec<V2> = match kind {
        "heater" => vec![[0., t * 0.5], [w * 0.25, t * 0.496], [w * 0.435, t * 0.490], [w * 0.470, t * 0.482], [w * 0.492, t * 0.464], [w * 0.5, t * 0.435], [w * 0.5, t * 0.28], [w * 0.488, t * 0.08], [w * 0.42, -t * 0.14], [w * 0.27, -t * 0.34], [w * 0.09, -t * 0.47], [0., -t * 0.5]],
        "kite" => vec![[0., t * 0.5], [w * 0.22, t * 0.482], [w * 0.40, t * 0.405], [w * 0.49, t * 0.29], [w * 0.495, t * 0.16], [w * 0.43, -t * 0.04], [w * 0.29, -t * 0.26], [w * 0.13, -t * 0.43], [w * 0.035, -t * 0.493], [0., -t * 0.5]],
        "tower" => {
            // Places as far from one another on its straight sides as in its corners, or a curve through them swings out where they meet.
            let r = w * 0.11;
            let straight = |a: V2, b: V2| -> Vec<V2> { let n = ((b[0] - a[0]).hypot(b[1] - a[1]) / (r * 0.2)).ceil() as usize; (0..n).map(|i| super::body::mix2(a, b, i as f32 / n as f32)).collect() };
            let round = |z: f32, from: f32| -> Vec<V2> { (0..8).map(|i| { let g = (from + 90. * i as f32 / 8.).to_radians(); [w * 0.5 - r + r * g.sin(), z + r * g.cos()] }).collect() };
            let mut p = straight([0., t * 0.5], [w * 0.5 - r, t * 0.5]);
            p.extend(round(t * 0.5 - r, 0.));
            p.extend(straight([w * 0.5, t * 0.5 - r], [w * 0.5, -t * 0.5 + r]));
            p.extend(round(-t * 0.5 + r, 90.));
            p.extend(straight([w * 0.5 - r, -t * 0.5], [0., -t * 0.5]));
            p.push([0., -t * 0.5]);
            p
        }
        _ => (0..=24).map(|i| { let g = PI * i as f32 / 24.; [w * 0.5 * g.sin(), t * 0.5 * g.cos()] }).collect(),
    };
    let whole: Vec<V2> = half.iter().copied().chain(half.iter().rev().skip(1).map(|p| [-p[0], p[1]])).collect();
    let way = Way::shut(&whole);
    // Closer together where it turns, so that a corner is round.
    let l: Vec<V2> = (0..=1200).map(|i| way.at(i as f32 / 1200.)).collect();
    let mut sum = vec![0f32];
    for i in 1..l.len() {
        let (p, q) = ([l[i][0] - l[i - 1][0], l[i][1] - l[i - 1][1]], if i + 1 < l.len() { [l[i + 1][0] - l[i][0], l[i + 1][1] - l[i][1]] } else { [l[1][0] - l[0][0], l[1][1] - l[0][1]] });
        let turn = (p[0] * q[1] - p[1] * q[0]).atan2(p[0] * q[0] + p[1] * q[1]).abs();
        sum.push(sum[i - 1] + p[0].hypot(p[1]) / (w + t) + turn.min(0.6) * 0.42);
    }
    let whole = sum[1200];
    (0..n).map(|i| { let x = whole * i as f32 / n as f32; let k = sum.partition_point(|s| *s <= x).clamp(1, 1200); super::body::mix2(l[k - 1], l[k], ((x - sum[k - 1]) / (sum[k] - sum[k - 1]).max(1e-9)).clamp(0., 1.)) }).collect()
}

/// How straps are made to an arm that is so broad.
pub struct Arms {
    limb: f32, fist: f32, near: f32, low: f32, high: f32, pad: f32,
    /// How far the boards are turned from the hand that has them, degrees, so that they lie along the arm.
    pub turn: f64,
}

/// Half the breadth of a bare forearm where its strap goes round it, and of one in plates.
pub const ARMS: [f32; 2] = [0.033, 0.047];

impl Arms {
    pub fn of(a: &Arm) -> Arms {
        let limb = if a.n("arm") > 0. { a.n("arm") } else { (ARMS[0] + ARMS[1]) / 2. };
        let k = (limb - ARMS[0]) / (ARMS[1] - ARMS[0]);
        // A plate on an elbow is as broad as a hand, and boards that are bowed more come nearer to one.
        let q = 2. * (0.328 / a.n("wide") - 0.17);
        let rise = a.n("bow") * (q * q * (1. + 0.12 * q * q)) / 1.12 + a.n("thick") - 0.0515;
        Arms { turn: f64::from(124.8 - 8.5 * k - (rise / 0.33).clamp(-0.12, 0.6).asin().to_degrees()), limb, fist: 0.065 + 0.023 * k, near: 0.185 + 0.062 * k, low: 0.015 + 0.005 * k, high: 0.097 + 0.073 * k, pad: 0.021 + 0.009 * k }
    }
}

/// How high its boss, its straps and the cross of its bars are over its middle.
pub fn middle(kind: &str, tall: f32) -> f32 { match kind { "kite" => tall * 0.14, "heater" => tall * 0.07, _ => 0. } }

fn make(a: &Arm, o: &mut Make) {
    let (wide, tall, bow, thick, boss, kind, fine) = (a.n("wide"), a.n("tall"), a.n("bow"), a.n("thick"), a.n("boss"), a.kind.as_str(), a.fine());
    let steel = a.w("face") == "steel";
    let dish = matches!(kind, "round" | "buckler");
    let n = a.many(if dish { 88 } else { 112 }, 24) / 4 * 4;
    let edge = outline(kind, wide, tall, n);
    // How far behind its middle it lies there: a bowl, or a sheet bent round the body.
    let back = |x: f32, z: f32| -> f32 { if dish { let q = (x / wide).hypot(z / tall) * 2.; bow * q * q } else { let q = x / wide * 2.; bow * (q * q * (1. + 0.12 * q * q)) / 1.12 + if kind == "heater" { 0.02 * (z / tall * 2.).powi(2) * 0.5 } else { 0. } } };
    // Boards seen from before, their backs behind.
    let face: &'static str = if steel { "Steel" } else { "Face" };
    let m = a.many(9, 4);
    // Where a fist goes behind a boss the boards are cut away, or no hand could close on the bar.
    let mid = middle(kind, tall);
    let hole = if boss > 0.045 && kind != "kite" { boss * 0.93 } else { 0. };
    // Boards are as thick from front to back wherever they lie, and a rim is as thick through them: where they are steep their own edge would
    // look out at the side of it, so it ends a little within.
    let out: Vec<V2> = (0..n).map(|i| {
        let (p, q) = (edge[(i + n - 1) % n], edge[(i + 1) % n]);
        let l = (q[0] - p[0]).hypot(q[1] - p[1]).max(1e-9);
        [-(q[1] - p[1]) / l, (q[0] - p[0]) / l]
    }).collect();
    let within: Vec<f32> = (0..n).map(|i| {
        let ([x, z], w, e) = (edge[i], out[i], 0.002);
        let steep = (back(x, z) - back(x - w[0] * e, z - w[1] * e)) / e;
        if a.w("rim") == "none" { 0. } else { (thick * steep.abs()).min(0.009) + 0.0006 }
    }).collect();
    // Never so far in at a corner that the outline goes over itself there: less than how tightly it turns, and no sudden step beside it.
    let room: Vec<f32> = (0..n).map(|i| {
        let j = (i + 1) % n;
        let turn = (out[i][0] * out[j][1] - out[i][1] * out[j][0]).abs();
        (edge[j][0] - edge[i][0]).hypot(edge[j][1] - edge[i][1]) / turn.max(1e-6) * 0.6
    }).collect();
    let lip: Vec<V2> = (0..n).map(|i| {
        let far = |j: usize| { let (a, b) = (edge[i], edge[j]); (a[0] - b[0]).hypot(a[1] - b[1]) };
        let by = (0..n).map(|j| within[j].min(room[j]).min(room[(j + n - 1) % n]) + far(j) * 0.5).fold(f32::MAX, f32::min).min(within[i]);
        [edge[i][0] - out[i][0] * by, edge[i][1] - out[i][1] * by]
    }).collect();
    let front = |k: f32, i: usize, d: f32| -> V3 {
        let [x, z] = lip[i % n];
        let (x, z) = if hole > 0. { let l = x.hypot(z - mid).max(1e-6); (mix(x / l * hole, x, k), mix(mid + (z - mid) / l * hole, z, k)) } else { (x * k, z * k) };
        [x, back(x, z) + d, z]
    };
    let ks: Vec<f32> = steps(if hole > 0. { 0. } else { 0.02 }, 1., m);
    let (x, up) = ([1f32, 0., 0.], [0f32, 0., 1.]);
    for (d, way) in [(0f32, -1f32), (thick, 1.)] {
        let rows: Vec<Vec<V3>> = ks.iter().map(|k| (0..n).map(|i| front(*k, i, d)).collect()).collect();
        let b = o.of(if way > 0. && !steel { "Back" } else { face });
        let ways = [mul(x, -way), up];
        b.patch(&rows, true, Kind::Soft(1), if way < 0. { Lay::Panel(ways[0], ways[1]) } else { Lay::Flat(ways[0], ways[1]) }, &|_| [0., way, 0.]);
        if hole == 0. { b.cap(&rows[0], [0., way, 0.], Kind::Soft(1)) }
    }
    if hole > 0. {
        let wall: Vec<Vec<V3>> = [0f32, thick].iter().map(|d| (0..n).map(|i| front(0., i, *d)).collect()).collect();
        o.of(if steel { face } else { "Back" }).patch(&wall, true, Kind::Soft(4), Lay::Strip, &|p| [-p[0], 0., mid - p[2]]);
    }
    let side: Vec<Vec<V3>> = [0f32, thick].iter().map(|d| (0..n).map(|i| front(1., i, *d)).collect()).collect();
    o.of(if steel { face } else { "Back" }).patch(&side, true, Kind::Soft(4), Lay::Strip, &|p| [p[0], 0., p[2]]);

    o.lies.extend(["Face", "Back", "Steel"].map(|m| (m, [0.; 3], up)));

    // ---- its rim: a channel folded over the edge, nailed
    let rim = a.w("rim");
    let around = |i: usize| -> (V3, V3) {
        // Out of the outline there, in its own plane.
        let (p, q) = (edge[(i + n - 1) % n], edge[(i + 1) % n]);
        let t = [q[0] - p[0], q[1] - p[1]];
        let l = t[0].hypot(t[1]).max(1e-9);
        (front(1., i, thick / 2.), [-t[1] / l, 0., t[0] / l])
    };
    let ring = |b: &mut Body, prof: &[V2], kind: Kind| {
        // (in from the edge, out through the thickness): an open outline drawn all the way round, square to the boards however they bow.
        let mut rows: Vec<Vec<V3>> = prof.iter().map(|_| Vec::with_capacity(n)).collect();
        for (i, &[ex, ez]) in edge.iter().enumerate() {
            let (_, w) = around(i);
            let e = 0.002;
            let nrm = unit([-(back(ex + e, ez) - back(ex - e, ez)) / (2. * e), 1., -(back(ex, ez + e) - back(ex, ez - e)) / (2. * e)]);
            let lean = relay_mesh::math::dot(w, nrm);
            let out = unit(sub(w, mul(nrm, lean)));
            for (r, [inward, y]) in rows.iter_mut().zip(prof) {
                let (px, pz) = (ex - out[0] * inward, ez - out[2] * inward);
                let inside = (thick / 2.).min(y.abs());
                let up = y.signum() * (inside * nrm[1] + y.abs() - inside);
                r.push([px + nrm[0] * up, back(px, pz) + thick / 2. + nrm[1] * up, pz + nrm[2] * up]);
            }
        }
        // The way out: from the middle of the channel.
        b.patch(&rows, true, kind, Lay::Strip, &|p| { let y = p[1] - back(p[0], p[2]) - thick / 2.; let i = (0..n).min_by(|a, b| (edge[*a][0] - p[0]).hypot(edge[*a][1] - p[2]).total_cmp(&(edge[*b][0] - p[0]).hypot(edge[*b][1] - p[2]))).unwrap_or(0); let w = around(i).1; let d = (edge[i][0] - p[0]).hypot(edge[i][1] - p[2]); if d > 0.003 { [0., y, 0.] } else { [w[0], y * 0.4, w[2]] } });
    };
    let h = thick / 2.;
    let trim: &'static str = if fine == 0 { "Iron" } else { "Brass" };
    let metal: &'static str = if rim == "leather" && fine < 2 { "Strap" } else { trim };
    let (deep, t) = if rim == "leather" && fine < 2 { (0.020f32, 0.0026f32) } else if kind == "buckler" { (0.007, 0.0022) } else { (0.016, 0.0022) };
    if rim != "none" {
        let l: Vec<V2> = vec![[deep, -h + 0.0002], [deep, -h - t * 0.7], [deep - 0.0016, -h - t], [0.004, -h - t * 1.1], [0.0005, -h - t * 0.8], [-t, -h * 0.5], [-t, h * 0.5], [0.0005, h + t * 0.8], [0.004, h + t * 1.1], [deep - 0.0016, h + t], [deep, h + t * 0.7], [deep, h - 0.0002]];
        let b = o.of(metal);
        b.held = 0.5;
        ring(b, &l, Kind::Soft(6));
        if fine > 0 { ring(o.of("Brass"), &[[deep + 0.0016, -h + 0.0002], [deep + 0.0010, -h - t * 0.9], [deep - 0.0014, -h - t * 1.7], [deep - 0.0038, -h - t * 1.0]], Kind::Soft(7)) }
        // Its nails.
        let gap = if metal == "Strap" { 0.040 } else { 0.075 };
        let long: f32 = (0..n).map(|i| (edge[(i + 1) % n][0] - edge[i][0]).hypot(edge[(i + 1) % n][1] - edge[i][1])).sum();
        let many = ((long / gap) as usize).max(8);
        let far: Vec<f32> = (0..n).scan(0f32, |s, i| { let was = *s; *s += (edge[(i + 1) % n][0] - edge[i][0]).hypot(edge[(i + 1) % n][1] - edge[i][1]); Some(was) }).collect();
        if kind != "buckler" || fine > 0 { for k in 0..many {
            let want = long * (k as f32 + 0.5) / many as f32;
            let i = far.partition_point(|f| *f < want).clamp(1, n) - 1;
            let q = super::body::mix2(edge[i], edge[(i + 1) % n], ((want - far[i]) / (edge[(i + 1) % n][0] - edge[i][0]).hypot(edge[(i + 1) % n][1] - edge[i][1]).max(1e-9)).clamp(0., 1.));
            let (_, w) = around(i);
            let p = [q[0] - w[0] * deep * 0.52, 0., q[1] - w[2] * deep * 0.52];
            let y = back(p[0], p[2]);
            let r = if fine == 2 { 0.0046 } else { 0.0036 };
            o.of(if metal == "Brass" { "Steel" } else { "Iron" }).dome([p[0], y - t, p[2]], [0., -1., 0.], r, r * 0.62, a.many(10, 6));
        } }
    }
    // ---- its boss
    if boss > 0.005 {
        let y = back(0., mid);
        let r = boss;
        let flange = r * if kind == "buckler" { 1.18 } else { 1.42 };
        let high = r * if kind == "tower" { 0.74 } else { 0.66 };
        let c = a.many(48, 16);
        let mat: &'static str = if fine == 2 { "Brass" } else if steel { "Steel" } else if fine == 0 { "Iron" } else { "Steel" };
        // It lies on the boards however they bow.
        let lift = |x: f32, z: f32| back(x, mid + z) - y;
        let prof: Vec<V2> = std::iter::once([flange, 0.0004]).chain([[flange, 0.0018], [flange - 0.0012, 0.0026], [r * 1.06, 0.0028], [r * 1.0, 0.0042]]).chain((1..=a.many(16, 6)).map(|i| { let g = i as f32 / a.many(16, 6) as f32; let t = PI / 2. * g; [r * t.cos().powf(0.80), 0.0042 + high * t.sin().powf(1.25)] })).collect();
        let last = prof.len() - 1;
        let rows: Vec<Vec<V3>> = prof.iter().enumerate().map(|(j, [q, d])| (0..c).map(|i| { let g = i as f32 / c as f32 * TAU; let q = if j == last { 0.0004 } else { *q }; let (x, z) = (q * g.cos(), q * g.sin()); let k = ease((q - r * 0.9) / (r * 0.3)); [x, y - d + lift(x, z) * k, mid + z] }).collect()).collect();
        let b = o.of(mat);
        b.rub = 0.2;
        b.patch(&rows, true, Kind::Angle, Lay::Strip, &|p| [p[0], -0.6 * r, p[2] - mid]);
        b.rub = 0.;
        if hole > 0. {
            // Its inside, where the fist is.
            let m = a.many(8, 4);
            let rows: Vec<Vec<V3>> = (0..=m).map(|j| { let t = PI / 2. * j as f32 / m as f32; let (q, d) = (if j == m { 0.0004 } else { r * 0.965 * t.cos().max(0.).powf(0.80) }, (high - 0.0020) * t.sin().powf(1.25)); (0..c).map(|i| { let g = i as f32 / c as f32 * TAU; let (x, z) = (q * g.cos(), q * g.sin()); [x, y - d + lift(x, z) * if j == 0 { 1. } else { 0. }, mid + z] }).collect() }).collect();
            o.of("Iron").patch(&rows, true, Kind::Soft(0), Lay::Strip, &|p| [-p[0], 0.6 * r, mid - p[2]]);
        }
        let many = if kind == "buckler" { 8 } else { 10 };
        for i in 0..many { let g = (i as f32 + 0.5) / many as f32 * TAU; let q = (r + flange) / 2.; let (x, z) = (q * g.cos(), q * g.sin()); o.of(if fine == 2 { "Steel" } else { trim }).dome([x, y - 0.0026 + lift(x, z), mid + z], [0., -1., 0.], 0.0040, 0.0027, a.many(12, 6)) }
        let tip = y - 0.0042 - high;
        match (kind, fine) {
            ("buckler", _) | (_, 1) => o.of(if fine == 0 { "Steel" } else { "Brass" }).turned([0., tip + 0.002, mid], [0., -1., 0.], up, &[[r * 0.24, 0.], [r * 0.25, 0.002], [r * 0.17, 0.006], [r * 0.10, 0.013], [r * 0.12, 0.017], [0., 0.026]], a.many(20, 8), 1., Kind::Angle),
            (_, 2) => { o.of("Steel").turned([0., tip + 0.004, mid], [0., -1., 0.], up, &[[r * 0.44, 0.], [r * 0.44, 0.003], [r * 0.40, 0.0050], [r * 0.25, 0.0050]], a.many(28, 10), 1., Kind::Soft(0)); super::haft::set(o, a, [0., tip - 0.0010, mid], [0., -1., 0.], r * 0.26, 0.002) }
            _ => {}
        }
        if steel && kind == "buckler" {
            // Rings beaten into its plate.
            for q in [0.60f32, 0.80] { let l: Vec<V3> = (0..=c).map(|i| { let g = i as f32 / c as f32 * TAU; let (x, z) = (wide / 2. * q * g.cos(), tall / 2. * q * g.sin()); [x, back(x, z) - 0.0002, z] }).collect(); o.of(if fine == 0 { "Steel" } else { "Brass" }).sweep(&l, [0., 1., 0.], &|_| oval(0.0016, 0.0030, 1., 8), Kind::Soft(0), false) }
        }
    }
    // ---- bars of metal across a rich or a great one
    let bars = !steel && (fine > 0 || kind == "tower") && kind != "round";
    if bars || (kind == "round" && fine == 2) {
        let (w, t) = (0.030f32, 0.0018f32);
        let hole = if boss > 0.005 { boss * 1.30 } else { 0. };
        let reach = |dx: f32, dz: f32| -> f32 { (0..n).map(|i| { let (p, q) = (edge[i], edge[(i + 1) % n]); let (p, q) = ([p[0], p[1] - mid], [q[0], q[1] - mid]); let d = [q[0] - p[0], q[1] - p[1]]; let det = dx * d[1] - dz * d[0]; if det.abs() < 1e-9 { return 0. } let s = (p[0] * d[1] - p[1] * d[0]) / det; let u = (p[0] * dz - p[1] * dx) / det; if s > 0. && (-0.001..=1.001).contains(&u) { s } else { 0. } }).fold(0f32, f32::max) };
        let ways: Vec<V2> = if kind == "round" { (0..4).map(|i| { let g = i as f32 / 4. * TAU; [g.cos().round(), g.sin().round()] }).collect() } else { vec![[1., 0.], [-1., 0.], [0., 1.], [0., -1.]] };
        for d in ways {
            // On under the rim, pressed flat there.
            let whole = reach(d[0], d[1]);
            let l = whole - 0.004;
            let k = a.many(20, 8);
            let at = steps(hole, l, k);
            let e = [-d[1], d[0]];
            let rows: Vec<Vec<V3>> = at.iter().map(|s| {
                let s = *s;
                // As broad all the way, and under the rim at its end.
                let w = w / 2. * if kind == "round" { 0.7 } else { 1. };
                [(-1f32, 0f32), (-1., 0.7), (-0.86, 1.), (0., 1.15), (0.86, 1.), (1., 0.7), (1., 0.)].iter().map(|(q, h)| { let (x, z) = (d[0] * s + e[0] * w * q, mid + d[1] * s + e[1] * w * q); [x, back(x, z) - t * h + if *h == 0. { 0.0004 } else { 0. }, z] }).collect()
            }).collect();
            o.of(trim).patch(&rows, false, Kind::Angle, Lay::Flat([1., 0., 0.], up), &|_| [0., -1., 0.]);
            let l = l - deep;
            let many = ((l - hole) / 0.07) as usize;
            for i in 0..many.max(1) { let s = mix(hole, l, (i as f32 + 0.5) / many.max(1) as f32); let (x, z) = (d[0] * s, mid + d[1] * s); o.of(if fine == 2 { "Steel" } else { "Iron" }).dome([x, back(x, z) - t * 1.1, z], [0., -1., 0.], 0.0050, 0.0036, a.many(10, 6)) }
        }
        if boss < 0.005 {
            // Where they cross.
            let y = back(0., mid) - t;
            o.of(trim).turned([0., y + 0.002, mid], [0., -1., 0.], up, &[[0.040, 0.], [0.040, 0.0024], [0.036, 0.0040], [0.029, 0.0042], [0.026, 0.0062], [0.020, 0.0064]], a.many(36, 12), 1., Kind::Angle);
            if fine == 2 { o.of("Gem").gem([0., y - 0.0030, mid], [0., -1., 0.], [0.0195; 2], 0.0110, true) } else { o.of("Steel").dome([0., y - 0.0030, mid], [0., -1., 0.], 0.020, 0.010, a.many(24, 10)) }
        }
    }
    // ---- behind it: a bar for the fist, or two straps for the arm
    let behind = |x: f32, z: f32| back(x, z) + thick;
    if boss > 0.005 && kind != "kite" {
        let l = if kind == "round" { wide * 0.36 } else { (boss * 1.9).min(wide * 0.42) };
        let across = kind != "round";
        // How far its middle is off the boards: a fist's room, then down on the battens of a round one, then on the boards.
        let batten = if kind == "round" { 0.24 * tall / l } else { 2. };
        let off = |k: f32| -> f32 { let k = k.abs(); let low = if k < batten { if batten < 1.5 { 0.0175 } else { 0.0095 } } else { mix(0.0175, 0.0080, ease((k - batten - 0.03) / (0.97 - batten))) }; mix(low, 0.036, 1. - ease((k - 0.30) / 0.30)) };
        let pts: Vec<V3> = steps(-1., 1., 28).iter().map(|k| { let s = l * k; if across { [s, behind(s, mid) + off(*k), mid] } else { [0., behind(0., s) + off(*k), s] } }).collect();
        let g = o.of("Wood");
        g.held = 0.6;
        g.sweep(&pts, if across { up } else { [1., 0., 0.] }, &|k| { let q = (k * 2. - 1.).abs(); let e = ease((q - 0.30) / 0.3); oval(mix(0.0145, 0.0200, e), mix(0.0135, 0.0085, e), mix(1., 0.6, e), a.many(18, 8)) }, Kind::Soft(0), true);
        for s in if kind == "round" { [-0.93f32, -batten, batten, 0.93] } else { [-0.90, -0.66, 0.66, 0.90] } { let q = l * s; let y = off(s) + 0.0082; let p = if across { [q, behind(q, mid) + y, mid] } else { [0., behind(0., q) + y, q] }; o.of("Iron").dome(p, [0., 1., 0.], 0.0042, 0.0028, a.many(10, 6)) }
        if kind == "round" {
            // Two battens that keep the boards together.
            for z in [-0.24f32, 0.24] { let w = ((0.5f32 * 0.5 - z * z).max(0.).sqrt() * 0.86) * wide; let l: Vec<V3> = steps(-1., 1., 16).iter().map(|k| { let x = w * k; [x, behind(x, z * tall) + 0.004, z * tall] }).collect(); o.of("Wood").sweep(&l, up, &|_| boxed(0.0170, 0.0055, 0.0018), Kind::Angle, true); for k in [-0.85f32, -0.42, 0., 0.42, 0.85] { let x = w * k; o.of("Iron").dome([x, behind(x, z * tall) + 0.0095, z * tall], [0., 1., 0.], 0.0044, 0.0026, a.many(10, 6)) } }
        }
        o.point("grip_l", ROOT, [0., behind(0., mid) + 0.036, mid], if across { [0., 90., 0.] } else { [0.; 3] });
    } else {
        // The forearm lies level: a broad strap near the elbow, and one for the fist, rolled round so that it can be held.
        // They are made to an arm, half so broad: a bare one lies close to the boards, one in plates stands off them.
        let Arms { limb, fist, near, low, high, pad, .. } = Arms::of(a);
        let near = near - wide * 0.17;
        for (x, w, high, r, held) in [(near, 0.021f32, high, limb + 0.004, false), (-wide * 0.17, 0.0095, fist, 0.056, true)] {
            // The elbow is a little lower than the fist.
            let mid = if held { mid } else { mid - low };
            let on = |z: f32, y: f32| -> V3 { [x, behind(x, mid + z) + y, mid + z] };
            let flat = 0.0024f32;
            let mut l: Vec<V3> = vec![on(r + 0.034, flat), on(r + 0.022, flat), on(r + 0.010, flat), on(r + 0.003, flat * 1.3)];
            l.extend(steps(0.06, 0.94, a.many(22, 8)).iter().map(|k| { let g = PI * k; on(r * g.cos().signum() * g.cos().abs().powf(if held { 0.80 } else { 0.72 }), flat + (high - flat) * g.sin().powf(0.72)) }));
            l.extend([on(-r - 0.003, flat * 1.3), on(-r - 0.010, flat), on(-r - 0.022, flat), on(-r - 0.034, flat)]);
            let whole: f32 = l.windows(2).map(|p| len(sub(p[1], p[0]))).sum();
            let s = o.of("Strap");
            s.held = 0.6;
            // Flat where it is nailed; the fist's own is round between.
            s.sweep(&l, [1., 0., 0.], &|k| { let end = (k.min(1. - k) * whole - 0.034) / 0.022; let q = if held { ease(end) } else { 0. }; let (w, t) = (mix(if held { 0.0130 } else { w }, 0.0078, q), mix(0.0019, 0.0062, q)); oval(w, t, mix(0.30, 0.95, q), a.many(20, 10)) }, Kind::Soft(0), true);
            for z in [-1f32, 1.] {
                let y = z * (r + 0.020);
                let p = [x, behind(x, mid + y) + flat + 0.0018, mid + y];
                let ways: &[f32] = if held { &[0.] } else { &[-0.0115, 0.0115] };
                for d in ways { o.of(trim).turned([p[0] + d, p[1] - 0.0006, p[2]], [0., 1., 0.], up, &[[0.0066, 0.], [0.0066, 0.0008], [0.0040, 0.0012], [0.0038, 0.0024], [0.0024, 0.0036], [0., 0.0038]], a.many(18, 8), 1., Kind::Soft(0)) }
            }
            if !held {
                // Its buckle, on the outer side.
                let j = l.len() / 3;
                let t = unit(sub(l[j + 1], l[j - 1]));
                let out = unit(relay_mesh::math::cross([1., 0., 0.], t));
                let out = if out[1] < 0. { mul(out, -1.) } else { out };
                let at = relay_mesh::math::add(l[j], mul(out, 0.0034));
                let q = |a: f32, b: f32| relay_mesh::math::add(at, relay_mesh::math::add([a, 0., 0.], mul(t, b)));
                let b = o.of(trim);
                b.bar(&[q(-0.024, -0.011), q(0.024, -0.011), q(0.0252, -0.0095), q(0.0252, 0.0095), q(0.024, 0.011), q(-0.024, 0.011), q(-0.0252, 0.0095), q(-0.0252, -0.0095), q(-0.024, -0.011)], &|_| 0.0019, 8);
                b.bar(&[q(0., 0.011), relay_mesh::math::add(q(0., -0.013), mul(out, 0.0010))], &|_| 0.0016, 7);
            }
        }
        // A pad for the arm, from its wrist to its elbow.
        let (from, long) = (near - 0.022, 0.092);
        let pad: Vec<Vec<V3>> = steps(0., 1., 8).iter().map(|k| (0..24).map(|i| { let g = i as f32 / 24. * TAU; let q = 1. - k; let (x, z) = (from + long * g.cos().signum() * g.cos().abs().powf(0.6) * q, mid - low * 0.7 + 0.055 * g.sin().signum() * g.sin().abs().powf(0.6) * q); [x, behind(x, z) + pad * ease(k * 3.5) - 0.0004, z] }).collect()).collect();
        o.of("Strap").patch(&pad, true, Kind::Soft(0), Lay::Flat([-1., 0., 0.], up), &|_| [0., 1., 0.]);
        let l: Vec<V3> = (0..=24).map(|i| { let g = i as f32 / 24. * TAU; let (x, z) = (from + long * g.cos().signum() * g.cos().abs().powf(0.6), mid - low * 0.7 + 0.055 * g.sin().signum() * g.sin().abs().powf(0.6)); [x, behind(x, z) + 0.0016, z] }).collect();
        o.of("Strap").sweep(&l, [0., 1., 0.], &|_| oval(0.0026, 0.0026, 1., 7), Kind::Soft(0), false);
        o.point("grip_l", ROOT, [-wide * 0.17, behind(-wide * 0.17, mid) + fist, mid], [0.; 3]);
        o.point("forearm_l", ROOT, [near, behind(near, mid) + high - limb, mid - low], [0., 90., 0.]);
    }
}
