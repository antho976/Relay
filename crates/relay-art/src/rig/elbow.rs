//! An elbow bends about its own hinge, whatever put the hand where it is.

use super::act::turned_to;
use super::math::{axis, between, inv, norm, qmul, turn, Trs};
use super::{globals, Figure};
use relay_mesh::math::{cross, dot, len, mul, sub, unit, V3};

/// The upper arm and the forearm rolled about their own lines until the inside of the elbow is away from `pole`, the way the
/// elbow goes, the hand left as it is: half of its roll goes into the forearm. `thumb`: the way the thumb is at rest, ahead of
/// the arm. By the pole and not by how the arm is bent, which says nothing in one that is nearly straight.
pub(super) fn hinged(f: &Figure, rest: &[Trs], o: &mut [Trs], arm: [usize; 3], thumb: V3, pole: V3) {
    let g = globals(&f.joints, o);
    let [a, b, c] = arm.map(|j| g[j].t);
    let hand = g[arm[2]].r;
    let flat = |v: V3, n: V3| sub(v, mul(n, dot(v, n)));
    let hinge = cross(sub(c, a), sub(pole, a));
    if len(hinge) < 1e-6 * len(sub(pole, a)) { return }
    let hinge = unit(hinge);
    for (j, end) in [(0, 1), (1, 2)] {
        let now = unit(sub(g[arm[end]].t, g[arm[j]].t));
        let was = unit(sub(rest[arm[end]].t, rest[arm[j]].t));
        let q = between(was, now);
        let (u, v) = (turn(q, flat(thumb, was)), flat(cross(now, hinge), now));
        if len(u) < 1e-3 || len(v) < 1e-3 { return }
        let (u, v) = (unit(u), unit(v));
        turned_to(f, o, arm[j], norm(qmul(qmul(axis(now, dot(cross(u, v), now).atan2(dot(u, v))), q), rest[arm[j]].r)), 1.);
    }
    let fore = globals(&f.joints, o)[arm[1]].r;
    // How the hand is turned past where the forearm alone would have it, about the forearm's line.
    let r = norm(qmul(inv(norm(qmul(fore, inv(rest[arm[1]].r)))), norm(qmul(hand, inv(rest[arm[2]].r)))));
    let t = 2. * dot([r[0], r[1], r[2]], unit(sub(rest[arm[2]].t, rest[arm[1]].t))).atan2(r[3]);
    let t = (t + std::f32::consts::PI).rem_euclid(std::f32::consts::TAU) - std::f32::consts::PI;
    // As it is up to two thirds of a half turn, and from there back to none at the half: that one has two ways back.
    let (far, most) = (t.abs(), std::f32::consts::PI * 2. / 3.);
    let t = if far <= most { t } else { t.signum() * most * (std::f32::consts::PI - far).max(0.) / (std::f32::consts::PI - most) };
    turned_to(f, o, arm[1], norm(qmul(axis(unit(sub(c, b)), t * 0.5), fore)), 1.);
    turned_to(f, o, arm[2], hand, 1.);
}
