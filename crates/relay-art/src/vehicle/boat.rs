//! A rowing boat, clinker built: planks that lap over one another on steamed ribs, thwarts, oars in their rowlocks and a
//! rudder with its tiller.

use super::hull::*;
use super::rig::{Rig, M};
use super::shell::*;

pub fn hull() -> Hull {
    Hull {
        half: vec![[0., 0.020], [0.10, 0.235], [0.25, 0.485], [0.42, 0.655], [0.60, 0.705], [0.80, 0.665], [1., 0.520]],
        keel: vec![[0., 0.135], [0.12, 0.085], [0.35, 0.058], [0.70, 0.058], [1., 0.095]],
        rail: vec![[0., 0.800], [0.20, 0.645], [0.45, 0.545], [0.65, 0.530], [0.85, 0.570], [1., 0.635]],
        vee: vec![[0., 1.], [0.12, 0.86], [0.35, 0.42], [0.60, 0.30], [0.85, 0.36], [1., 0.42]],
        bow: vec![[0.0, -1.60], [0.13, -1.70], [0.30, -1.835], [0.55, -1.925], [0.90, -1.965]],
        stern: vec![[0., 1.70], [1., 1.90]],
        full: 2.35,
        lean: 0.,
    }
}

const STRAKES: usize = 7;
const THICK: f64 = 0.0115;

pub fn rowing(b: &mut Rig) {
    let h = hull();
    let c = "hull";
    b.bone(c, "root", [0., 0., 0.30], [0., 0., 1.]);
    let n = b.sides(30, 1);
    let edge = |i: usize| move |t: f64| { let v = i as f64 / STRAKES as f64; 0.015 + 0.985 * mix(v, v.powf(0.92), t) };
    b.pair(|b| {
        for i in 0..STRAKES {
            let mut skin = Shell::default();
            let mut inner = Shell::default();
            let (lo, hi) = (edge(i), edge(i + 1));
            let lap = if i == 0 { 0. } else { 0.024 };
            // The top one and what goes under water have colours of their own.
            h.plank(&mut skin, Some(&mut inner), &|t| lo(t) - lap * ease(0.01, 0.13, t), &hi, [0.004, 0.999], n, [if i == 0 { 0. } else { THICK }, 0.], [2. * THICK, THICK], 0.0025);
            b.on(c, if i + 1 == STRAKES { M::Second } else { M::Paint }).add(&skin);
            b.on(c, M::Wood).add(&inner);
            // Varnished inside down into every lap.
            if i + 1 < STRAKES { let l: Vec<(P, P)> = (0..=n).map(|k| { let t = mix(0.02, 0.995, k as f64 / n as f64); let v = hi(t) - 0.004; (h.off(t, v, -0.0005), h.out(t, v)) }).collect(); ribbon(b.on(c, M::Wood), &l, &[[-0.0075, -0.0022], [0.0075, -0.0022], [0.0100, THICK * 1.05], [-0.0075, THICK * 0.4]], false) }
        }
        // Ribs, and the copper that holds the planks to them.
        let k = b.sides(12, 1);
        for i in 0..17 {
            let t = 0.10 + 0.86 * i as f64 / 16.;
            h.rib(b.on(c, M::Wood), t, [0.05, 0.99], k, 0.022, 0.013, -0.0005);
            if b.coarse < 1.5 { for j in 1..STRAKES { let v = edge(j)(t) - 0.010; b.on(c, M::Metal).stud(h.off(t, v, THICK * 1.9), h.out(t, v), 0.0052, 7) } }
        }
        // Rails outside and in, along the top.
        let rail = |s: &mut Shell, a: f64, z: f64, w: f64, tall: f64| {
            let l: Vec<(P, P)> = (0..=n).map(|k| { let t = mix(0.012, 0.995, k as f64 / n as f64); let o = h.out(t, 1.); let o = unit([o[0], o[1], 0.]); (add(mad(h.at(t, 1.), o, a), [0., 0., z]), o) }).collect();
            ribbon(s, &l, &boxed(-tall / 2., -w / 2., tall / 2., w / 2., 0.006), false);
        };
        rail(b.on(c, M::Wood), 0.023, -0.010, 0.026, 0.040);
        rail(b.on(c, M::Wood), -0.022, -0.006, 0.024, 0.032);
        // Stringers under the thwarts.
        let l: Vec<(P, P)> = (0..=n).map(|k| { let y = mix(-1.35, 1.62, k as f64 / n as f64); let q = h.seen(y, 0.317); (h.off(q[0], q[1], -0.020), h.out(q[0], q[1])) }).collect();
        ribbon(b.on(c, M::Wood), &l, &boxed(-0.018, -0.008, 0.018, 0.007, 0.003), false);
        // The rowlock in its block, the oar through it.
        let y = 0.30;
        let q = h.seen(y, through(&h.rail, 0.59) - 0.002);
        let g = h.at(q[0], 1.);
        let top = g[2] + 0.044;
        b.on(c, M::Wood).block(&Frame::at([g[0] - 0.002, y, g[2] + 0.026]), [-0.034, -0.13, -0.018], [0.036, 0.13, 0.016], 0.008);
        b.on(c, M::Metal).block(&Frame::at([g[0], y, top]), [-0.020, -0.045, -0.004], [0.020, 0.045, 0.004], 0.002);
        for y in [y - 0.033, y + 0.033] { b.on(c, M::Metal).stud([g[0], y, top + 0.0035], [0., 0., 1.], 0.0055, 8) }
        let lock = [g[0], y, top + 0.052];
        b.bone("rowlock_l", c, [g[0], y, top], [0., 0., 1.]);
        let s = b.on("rowlock_l", M::Metal);
        s.rod([g[0], y, top - 0.02], [g[0], y, top + 0.022], 0.0085, 10);
        s.hoop(&Frame::at([g[0], y, top + 0.004]), &[[0.009, 0.], [0.016, 0.001], [0.016, 0.006], [0.009, 0.007]], 12);
        s.tube(&curve(&[[g[0], y - 0.050, top + 0.092], [g[0], y - 0.036, top + 0.078], [g[0], y - 0.030, top + 0.048], [g[0], y, top + 0.020], [g[0], y + 0.030, top + 0.048], [g[0], y + 0.036, top + 0.078], [g[0], y + 0.050, top + 0.092]], 4), &|t| 0.0085 - 0.0025 * (2. * t - 1f64).abs(), 8);
        b.bone("oar_l", "rowlock_l", lock, [0., 1., 0.]);
        oar(b, "oar_l", &Frame::along(lock, [0.955, 0.16, -0.235], [0., 1., 0.]));
        b.point("grip_l", "oar_l", [lock[0] - 0.60, y - 0.1, lock[2] + 0.15], [0.; 3]);
    });
    // ---- keel and stem in one curve, the stern board, knees at both ends
    let mut l: Vec<P> = (0..=n).map(|k| h.at(1. - k as f64 / n as f64, 0.)).map(|p| [0., p[1], p[2]]).collect();
    let z0 = l[l.len() - 1][2];
    let top = h.at(0., 1.)[2] + 0.075;
    l.extend((1..=10).map(|k| { let z = mix(z0, top, k as f64 / 10.); [0., through(&h.bow, z), z] }));
    // The bend from the one into the other is a sweep.
    for _ in 0..6 { let was = l.clone(); for i in n.saturating_sub(5)..(n + 5) { l[i] = lerp(was[i], lerp(was[i - 1], was[i + 1], 0.5), 0.6) } }
    let m = l.len();
    let way: Vec<(P, P)> = (0..m).map(|i| { let w = unit(sub(l[(i + 1).min(m - 1)], l[i.saturating_sub(1)])); (l[i], cross(w, [-1., 0., 0.])) }).collect();
    // Broad where the planks run into it, drawn in to its front, a band of metal round that from the ring to the heel.
    ribbon(b.on(c, M::Wood), &way, &round(&[(-0.030, -0.040, 0.006), (0.030, -0.040, 0.006), (0.031, 0.006, 0.004), (0.011, 0.050, 0.004), (-0.011, 0.050, 0.004), (-0.031, 0.006, 0.004)], 3), false);
    ribbon(b.on(c, M::Metal), &way[..m - 1], &[[-0.0105, 0.046], [0.0105, 0.046], [0.0085, 0.0525], [-0.0085, 0.0525]], false);
    for i in (2..m - 1).step_by(3) { b.on(c, M::Metal).stud(mad(way[i].0, unit(way[i].1), 0.0525), way[i].1, 0.0042, 8) }
    let r = (through(&h.stern, 1.) - through(&h.stern, 0.)) / 1.;
    let f = Frame { o: [0., through(&h.stern, 0.), 0.], x: [-1., 0., 0.], y: unit([0., r, 1.]), z: unit([0., 1., -r]) };
    let on = |p: P| { let d = sub(p, f.o); [dot(d, f.x), dot(d, f.y)] };
    let k = 16;
    let side: Vec<Q> = (0..=k).map(|i| on(h.off(1., 0.015 + 0.985 * i as f64 / k as f64, 0.004))).collect();
    let mut o: Vec<Q> = side.iter().map(|q| [-q[0], q[1]]).rev().collect();
    o.extend(&side[1..]);
    let (a, e) = (side[k], [-side[k][0], side[k][1]]);
    for i in 1..12 { let t = i as f64 / 12.; let u = 2. * t - 1.; o.push([mix(a[0], e[0], t), a[1] + 0.055 * (1. - u * u) - if u.abs() < 0.22 { 0.045 * (1. - (u / 0.22).powi(4)) } else { 0. }]) }
    b.on(c, M::Wood).plate(&f.move_([0., 0., 0.012]), &o, &[], 0.030, 0.004);
    let st = b.on(c, M::Metal);
    for x in [-0.30, 0.30] { st.block(&f.move_([x, 0.47, 0.012]), [-0.05, -0.012, 0.], [0.05, 0.012, 0.004], 0.0015); st.tube(&(0..=12).map(|i| { let a = std::f64::consts::PI * i as f64 / 12.; f.of([x + 0.028 * a.cos(), 0.47 - 0.034 * a.sin(), 0.022]) }).collect::<Vec<_>>(), &|_| 0.0055, 7) }
    // The breasthook in the bow with the ring in it.
    let z = h.at(0.04, 1.)[2] - 0.022;
    let w = |t: f64| { let p = h.at(t, 1.); [p[0] - 0.012, p[1]] };
    let hook: Vec<Q> = [w(0.02), w(0.055), w(0.10)].into_iter().collect::<Vec<_>>();
    let mut o = hook.clone(); o.push([0., hook[2][1] - 0.06]); o.extend(hook.iter().rev().map(|q| [-q[0], q[1]]));
    b.on(c, M::Wood).plate(&Frame::at([0., 0., z + 0.022]), &o, &[], 0.024, 0.003);
    // ---- thwarts, each with its knees, and the bench round the stern
    let seat = 0.336;
    for (y, wide) in [(-0.62, 0.21), (0.02, 0.23), (1.42, 0.36)] {
        let e = |y: f64| h.reach(y, seat + 0.01) - 0.010;
        let (y0, y1) = (y - wide / 2., y + wide / 2.);
        let planks = if wide > 0.3 { 2 } else { 1 };
        for i in 0..planks {
            let (p, q) = (mix(y0, y1, i as f64 / planks as f64) + 0.003, mix(y0, y1, (i + 1) as f64 / planks as f64) - 0.003);
            b.on(c, M::Deck).slab(&Frame::at([0., 0., seat]), &[[-e(p), p], [e(p), p], [e(q), q], [-e(q), q]], 0., 0.026, 0.005);
        }
        if wide > 0.3 { continue }
        b.pair(|b| for y in [y0 + 0.035, y1 - 0.035] {
            let line: Vec<Q> = (0..=6).map(|i| { let z = mix(seat + 0.026, h.at(h.seen(y, 0.4)[0], 1.)[2] - 0.030, i as f64 / 6.); [h.reach(y, z) - 0.012, z] }).collect();
            let foot = line[0];
            let mut inner: Vec<Q> = (0..=6).map(|i| { let t = i as f64 / 6.; let q = line[6 - i]; [q[0] - 0.024 - 0.115 * t.powi(3), mix(q[1], foot[1], t)] }).collect();
            let mut o = line.clone(); o.append(&mut inner);
            b.on(c, M::Wood).plate(&Frame { o: [0., y - 0.011, 0.], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }, &o, &[], 0.022, 0.003);
        });
        b.on(c, M::Wood).block(&Frame::at([0., y, 0.]), [-0.02, -0.024, 0.11], [0.02, 0.024, seat + 0.002], 0.005);
    }
    // Boards to stand on, and one to set the feet against.
    let z = 0.128;
    for i in -2i32..=2 {
        let x = i as f64 * 0.118;
        let fits = |y: f64| h.reach(y, z + 0.004) > x.abs() + 0.066;
        let ys: Vec<f64> = (0..=120).map(|k| mix(-1.35, 1.35, k as f64 / 120.)).filter(|y| fits(*y)).collect();
        if ys.len() < 2 { continue }
        b.on(c, M::Deck).block(&Frame::at([x, 0., z]), [-0.052, ys[0], 0.], [0.052, ys[ys.len() - 1], 0.014], 0.003);
    }
    for y in [-0.9, -0.3, 0.42, 1.0] { let w = h.reach(y, z - 0.012) - 0.02; b.on(c, M::Wood).block(&Frame::at([0., y, z - 0.018]), [-w, -0.018, 0.], [w, 0.018, 0.018], 0.003) }
    b.on(c, M::Wood).block(&Frame::at([0., 0.70, z + 0.075]).turn(0, 38.), [-0.27, -0.045, -0.010], [0.27, 0.045, 0.010], 0.004);
    // ---- the rudder, hung on the stern
    let p = f.of([0., 0.10, 0.075]);
    b.bone("rudder", c, p, f.y);
    let g = Frame { o: f.of([0., 0., 0.050]), x: f.z, y: f.y, z: [1., 0., 0.] };
    let blade = round(&[(0., 0.02, 0.02), (0.20, 0.03, 0.06), (0.235, 0.20, 0.08), (0.10, 0.40, 0.10), (0.092, 0.60, 0.10), (0.092, 0.795, 0.02), (0., 0.795, 0.01)], 4);
    b.on("rudder", M::Wood).plate(&g.move_([0.012, 0., 0.013]), &blade, &[], 0.026, 0.006);
    for y in [0.16, 0.46] {
        b.on("rudder", M::Metal).block(&g.move_([0.05, y, 0.]), [-0.062, -0.013, -0.0165], [0.13, 0.013, 0.0165], 0.003);
        for x in [0.02, 0.06, 0.10] { for s in [-1., 1.] { b.on("rudder", M::Metal).stud(g.of([0.05 + x, y, s * 0.0165]), mul(g.z, s), 0.0045, 8) } }
        // An eye on a plate across the stern, the pin of the rudder's strap down through it.
        b.on(c, M::Metal).block(&g.move_([-0.014, y - 0.030, 0.]), [-0.032, -0.011, -0.016], [0.022, 0.011, 0.016], 0.003);
        b.on(c, M::Metal).block(&Frame { o: f.of([0., y - 0.030, 0.012]), ..f }, [-0.095, -0.013, -0.002], [0.095, 0.013, 0.004], 0.002);
        for x in [-0.075, -0.042, 0.042, 0.075] { b.on(c, M::Metal).stud(f.of([x, y - 0.030, 0.016]), f.z, 0.0050, 8) }
        b.on("rudder", M::Metal).rod(g.of([-0.004, y - 0.070, 0.]), g.of([-0.004, y + 0.022, 0.]), 0.0085, 12);
    }
    // Its head stands over the board, so that the tiller swings clear above it.
    let head = g.of([0.046, 0.755, 0.]);
    let up = [0., head[1] - 0.72, head[2] + 0.055];
    b.on("rudder", M::Wood).swept(&curve(&[add(head, [0., 0.045, -0.002]), head, add(head, [0., -0.30, 0.030]), up], 5), &|t| { let r = mix(0.021, 0.013, ease(0.1, 0.8, t)) + 0.005 * ease(0.93, 0.97, t); round(&[(-r, -r, r * 0.7), (r, -r, r * 0.7), (r, r, r * 0.7), (-r, r, r * 0.7)], 2) }, [0., 0., 1.], false);
    b.point("tiller", "rudder", up, [0.; 3]);
    // ---- a coil of rope forward, its end through the ring; a bucket aft
    coil(b.on(c, M::Rope), [0.03, -1.03, 0.165], 0.115, 0.0085, 8, 1.);
    b.on(c, M::Rope).tube(&curve(&[[0.10, -1.10, 0.20], [0.10, -1.30, 0.24], [0.02, -1.50, 0.42], [0., -1.70, 0.655], [0., -1.795, 0.76], [0., -1.80, 0.79]], 7), &|_| 0.0085, 7);
    b.on(c, M::Metal).tube(&(0..=16).map(|i| { let a = std::f64::consts::TAU * i as f64 / 16.; [0.030 * a.cos(), -1.80 + 0.014 * a.sin(), 0.786 + 0.028 * a.sin()] }).collect::<Vec<_>>(), &|_| 0.0055, 7);
    let f = Frame::at([0.23, 1.02, 0.145]);
    let k = b.sides(24, 4);
    b.on(c, M::Steel).turned(&f, &[[0.088, 0.], [0.090, 0.004], [0.118, 0.210], [0.124, 0.214], [0.124, 0.222], [0.114, 0.222], [0.112, 0.21], [0.086, 0.012], [0., 0.011]], k);
    b.on(c, M::Metal).tube(&(0..=14).map(|i| { let a = std::f64::consts::PI * i as f64 / 14.; f.of([0.122 * a.cos(), -0.02 - 0.112 * a.sin(), 0.218 + 0.020 * a.sin()]) }).collect::<Vec<_>>(), &|_| 0.0035, 6);
}

/// An oar along a frame's z from its lock: grip and loom inboard, blade out; `x` of the frame is the blade's breadth.
fn oar(b: &mut Rig, bone: &str, f: &Frame) {
    let n = b.sides(12, 2);
    let s = b.on(bone, M::Wood);
    s.turned(f, &[[0.010, -0.700], [0.0165, -0.694], [0.0165, -0.585], [0.015, -0.575], [0.0235, -0.545], [0.0245, -0.15], [0.0245, 0.20], [0.0205, 0.90], [0.0185, 1.22], [0.012, 1.36]], n);
    // The blade: an eye-shaped cut, thin, a little hollow, its loom running out along the middle.
    let m = 14;
    let rings: Vec<Vec<P>> = (0..=m).map(|i| {
        let t = i as f64 / m as f64;
        let w = 0.018 + 0.068 * ease(0.03, 0.50, t) * (1. - 0.75 * ease(0.955, 1.0, t));
        let h = mix(0.0175, 0.0055, ease(0., 0.55, t)) * (1. - 0.5 * ease(0.95, 1., t));
        let spoon = 0.030 * ease(0.2, 1., t);
        (0..12).map(|k| { let a = std::f64::consts::TAU * k as f64 / 12.; let (x, y) = (a.cos(), a.sin()); let e = x.abs().powi(2); f.of([x * w, y * h * mix(1., 0.55, e) + spoon * e * 0.6, 1.18 + 0.56 * t]) }).collect()
    }).collect();
    s.loft(&rings, true, [true; 2]);
    b.on(bone, M::Second).loft(&rings[m - 4..=m].iter().map(|r| { let c = mul(r.iter().fold([0.; 3], |a, p| add(a, *p)), 1. / 12.); r.iter().map(|p| { let d = sub(*p, c); mad(*p, unit(d), 0.0012) }).collect::<Vec<P>>() }).collect::<Vec<_>>(), true, [true; 2]);
    // Leather where it lies in the lock, sewn along one side, nailed at its ends, and a ring of it that stops the oar.
    let k = b.sides(28, 4);
    let l = b.on(bone, M::Seat);
    l.hoop(f, &[[0.0240, -0.095], [0.0280, -0.092], [0.0288, -0.088], [0.0290, 0.088], [0.0282, 0.092], [0.0240, 0.095]], k);
    l.hoop(f, &[[0.028, -0.086], [0.036, -0.085], [0.0405, -0.081], [0.0415, -0.075], [0.0405, -0.069], [0.036, -0.065], [0.028, -0.064]], k);
    for i in 0..18 { let z = mix(-0.055, 0.080, i as f64 / 17.); b.on(bone, M::Rope).tube(&[f.of([0.0045, 0.0286, z]), f.of([0., 0.0300, z + 0.002]), f.of([-0.0045, 0.0286, z + 0.004])], &|_| 0.0011, 4) }
    for z in [-0.0905, 0.0885] { for i in 0..8 { let a = std::f64::consts::TAU * i as f64 / 8.; let d = add(mul(f.x, a.cos()), mul(f.y, a.sin())); b.on(bone, M::Metal).stud(mad(f.of([0., 0., z]), d, 0.0284), d, 0.0024, 6) } }
}

/// Which plank a place is on.
pub fn strake(h: &Hull, p: P) -> i64 { let v = h.seen(p[1], p[2])[1]; (0..STRAKES).rposition(|i| { let k = i as f64 / STRAKES as f64; 0.015 + 0.985 * mix(k, k.powf(0.92), 0.5) <= v + 0.004 }).unwrap_or(0) as i64 }
