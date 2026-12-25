//! A thing put down: on which of its sides it lies still, and whether as it was placed it would fall over. A sword drawn level hangs on the
//! tip of its guard, with its shadow beside it; put down it lies on that, its pommel and its blade.

use crate::hull::sound_hull;
use relay_mesh::math::{add, cross, dot, len, sub, unit, Xf, V3};
use relay_mesh::Mesh;

/// What falls when it is tipped by less than three degrees does not stand: a sword on the tip of its guard.
const TIPS: f32 = 0.05;

/// The middle of its weight: of what it holds, or of its skin when it does not close.
fn heart(m: &Mesh, at: &[V3]) -> V3 {
    let (mut v, mut s, mut a, mut t) = (0f64, [0f64; 3], 0f64, [0f64; 3]);
    let o = at.first().copied().unwrap_or_default();
    for f in m.tris() {
        let [p, q, r] = f.map(|v| sub(at[v as usize], o));
        let vol = f64::from(dot(p, cross(q, r))) / 6.;
        let area = f64::from(len(cross(sub(q, p), sub(r, p)))) / 2.;
        v += vol;
        a += area;
        for k in 0..3 { let c = f64::from(p[k] + q[k] + r[k]); s[k] += vol * c / 4.; t[k] += area * c / 3. }
    }
    let size = a.sqrt();
    let c = if v > size.powi(3) * 1e-4 { s.map(|x| x / v) } else { t.map(|x| x / a.max(1e-12)) };
    add(o, c.map(|x| x as f32))
}

/// How far inside of what it touches the ground with its weight lies, `down` being the way down; below nothing, it falls.
fn holds(hull: &[V3], heart: V3, down: V3, near: f32) -> f32 {
    let low = hull.iter().map(|p| dot(*p, down)).fold(f32::MIN, f32::max);
    let x = unit(cross(down, if down[0].abs() < 0.8 { [1., 0., 0.] } else { [0., 1., 0.] }));
    let y = cross(down, x);
    let flat: Vec<[f64; 2]> = hull.iter().filter(|p| dot(**p, down) > low - near).map(|p| { let d = sub(*p, heart); [f64::from(dot(d, x)), f64::from(dot(d, y))] }).collect();
    let ring = crate::cloth::wear::hull(flat);
    if ring.len() < 3 { return -1. }
    let turn = (0..ring.len()).map(|i| { let (a, b) = (ring[i], ring[(i + 1) % ring.len()]); a[0] * b[1] - b[0] * a[1] }).sum::<f64>().signum();
    (0..ring.len()).map(|i| { let (a, b) = (ring[i], ring[(i + 1) % ring.len()]); let d = [b[0] - a[0], b[1] - a[1]]; ((d[1] * a[0] - d[0] * a[1]) * turn / d[0].hypot(d[1]).max(1e-12)) as f32 }).fold(f32::MAX, f32::min)
}

fn placed(m: &Mesh, put: &Xf, rot: V3) -> (Vec<V3>, Xf) {
    let to = Xf::at_rot([0.; 3], rot.map(f64::from)).then_after(put);
    (m.positions.iter().map(|p| to.point(*p)).collect(), to)
}

/// Where it lies still, from how it was turned: the least turn that puts it on a side it does not fall from, lying on z = 0 with its weight over
/// the place where that was.
pub fn down(m: &Mesh, put: &Xf, rot: V3) -> Option<Xf> {
    let (at, to) = placed(m, put, rot);
    let (hull, tris) = sound_hull(&at)?;
    let heart = heart(m, &at);
    let size = hull.iter().map(|p| len(sub(*p, heart))).fold(0f32, f32::max);
    // One that its weight is well inside of; of a thing that is nowhere so, a sword that balances at its guard, the best it has.
    let mut best: Option<(f32, V3)> = None;
    let mut firm: Option<(f32, V3)> = None;
    for t in &tris {
        let [a, b, c] = t.map(|v| hull[v as usize]);
        let n = cross(sub(b, a), sub(c, a));
        if len(n) < size * size * 1e-7 { continue }
        let n = unit(n);
        if holds(&hull, heart, n, size * 1e-3) < size * 0.004 {
            // By what truly touches there, or it would lie on air.
            let by = holds(&hull, heart, n, size * 2e-5);
            if by >= 0. && firm.is_none_or(|b| by > b.0) { firm = Some((by, n)) }
            continue;
        }
        // Down is -Z: the more of it this side looks that way, the less it turns.
        if best.is_none_or(|b| n[2] < b.0) { best = Some((n[2], n)) }
    }
    let n = best.or(firm)?.1;
    let q = crate::rig::math::between(n, [0., 0., -1.]);
    let turned = Xf(std::array::from_fn(|r| { let c = [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]].map(|e| crate::rig::math::turn(q, e)); [f64::from(c[0][r]), f64::from(c[1][r]), f64::from(c[2][r]), 0.] }));
    let low = at.iter().map(|p| turned.point(*p)[2]).fold(f32::MAX, f32::min);
    let now = turned.point(heart);
    Some(Xf::translate([f64::from(heart[0] - now[0]), f64::from(heart[1] - now[1]), f64::from(-low)]).then_after(&turned).then_after(&to))
}

/// What is wrong with how it stands on a floor `up` metres under the place it was put at; the floor is under the lowest of it when that is
/// not said. None if it would stay.
pub fn wrong(m: &Mesh, put: &Xf, rot: V3, scale: f32, up: Option<f32>) -> Option<String> {
    let (at, _) = placed(m, put, rot);
    let low = up.map_or(0., |up| at.iter().map(|p| p[2]).fold(f32::MAX, f32::min) * scale + up);
    if low > 0.003 { return Some(format!("hangs {:.0} mm over the floor", low * 1000.)) }
    let (hull, _) = sound_hull(&at)?;
    let size = hull.iter().map(|p| len(sub(*p, hull[0]))).fold(0f32, f32::max);
    if low < -0.02 * size * scale { return None }
    let heart = heart(m, &at);
    let high = heart[2] - hull.iter().map(|p| p[2]).fold(f32::MAX, f32::min);
    let by = holds(&hull, heart, [0., 0., -1.], size * 0.004);
    if by < 0. { return Some("touches the floor at one side only, and would fall over".into()) }
    (by < TIPS * high).then(|| format!("stands on {:.0} mm at its weight's height of {:.0} mm, and would fall over at a touch", by * scale * 1000., high * scale * 1000.))
}
