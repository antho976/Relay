//! What follows of itself in a robot's clips, whatever moved the rest: a ram's two halves lie along the line between their
//! ends, a kneecap goes half as far round as its knee, and a hose hangs between its two with the length it has.

use super::kit::{bow, hosed, LINKS};
use crate::rig::math::{between, inv, norm, qmul, turn, Trs};
use relay_mesh::math::{add, len, mul, sub, unit, V3};

/// The pairs and the hoses of a skeleton, and how they are at rest.
pub struct Held {
    up: Vec<Option<usize>>,
    rest: Vec<Trs>,
    own: Vec<Trs>,
    rams: Vec<(usize, usize)>,
    hoses: Vec<Hose>,
    /// What goes half as far round as the joint it covers: itself, and that joint.
    caps: Vec<(usize, usize)>,
}

struct Hose {
    links: Vec<usize>,
    /// Which way it leaves either end, how long it is and where its bones would be by that alone.
    ways: [V3; 2],
    long: f32,
    line: Vec<V3>,
}

impl Held {
    /// Of joints: name, the one over it, and how it is on that one.
    pub fn of(joints: &[(&str, Option<usize>, Trs)]) -> Held {
        let find = |n: &str| joints.iter().position(|j| j.0 == n);
        let rams = joints.iter().enumerate().filter_map(|(i, j)| {
            let n = j.0.strip_prefix("piston_")?;
            let other = if let Some(x) = n.strip_suffix("_a") { format!("piston_{x}_b") } else { let k = n.rfind("_a_")?; format!("piston_{}_b_{}", &n[..k], &n[k + 3..]) };
            Some((i, find(&other)?))
        }).collect();
        let mut h = Held { up: joints.iter().map(|j| j.1).collect(), rest: Vec::new(), own: joints.iter().map(|j| j.2).collect(), rams, hoses: Vec::new(), caps: joints.iter().enumerate().filter_map(|(i, j)| Some((i, find(&format!("calf_{}", j.0.strip_prefix("kneecap_")?))?))).collect() };
        h.rest = h.globals(&h.own);
        for (n, _) in joints.iter().filter_map(|j| hosed(j.0)).filter(|n| n.1 == 1) {
            let links: Vec<usize> = (1..=LINKS).filter_map(|i| find(&format!("hose_{n}_{i}"))).collect();
            if links.len() < LINKS as usize { continue }
            let p: Vec<V3> = links.iter().map(|j| h.rest[*j].t).collect();
            let m = p.len();
            let way = |a: V3, b: V3, c: V3| unit(sub(sub(mul(b, 4.), mul(a, 3.)), c));
            let mut ways = [way(p[0], p[1], p[2]), way(p[m - 1], p[m - 2], p[m - 3])];
            let chords = |p: &[V3]| p.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>();
            let mut long = chords(&p);
            // The ways and the length that lay it where its bones are.
            for _ in 0..24 {
                let l = bow(p[0], ways[0], p[m - 1], ways[1], long, m);
                ways[0] = unit(add(ways[0], sub(unit(sub(p[1], p[0])), unit(sub(l[1], l[0])))));
                ways[1] = unit(add(ways[1], sub(unit(sub(p[m - 2], p[m - 1])), unit(sub(l[m - 2], l[m - 1])))));
                long *= chords(&p) / chords(&l);
            }
            h.hoses.push(Hose { line: bow(p[0], ways[0], p[m - 1], ways[1], long, m), links, ways, long });
        }
        h
    }

    fn globals(&self, pose: &[Trs]) -> Vec<Trs> {
        let mut g: Vec<Trs> = Vec::with_capacity(pose.len());
        for (p, up) in pose.iter().zip(&self.up) { g.push(match up { Some(k) => g[*k].then(p), None => *p }) }
        g
    }

    /// A pose with all of them laid as they must be.
    pub fn lay(&self, p: &mut [Trs]) {
        for (cap, of) in &self.caps {
            let [x, y, z, w] = norm(qmul(p[*of].r, inv(self.own[*of].r)));
            let s = if w < 0. { -1. } else { 1. };
            p[*cap] = Trs { r: norm(qmul(norm([x * s, y * s, z * s, w * s + 1.]), self.own[*cap].r)), ..self.own[*cap] };
        }
        let mut g = self.globals(p);
        for (a, b) in &self.rams {
            for (i, j) in [(*a, *b), (*b, *a)] {
                let (was, now) = (sub(self.rest[j].t, self.rest[i].t), sub(g[j].t, g[i].t));
                let Some(up) = self.up[i].filter(|_| len(was) > 1e-6 && len(now) > 1e-6) else { continue };
                // As it would stand with its bone, then the shortest way round to the other end.
                let own = g[up].then(&self.own[i]);
                let carried = norm(qmul(own.r, inv(self.rest[i].r)));
                let r = norm(qmul(between(unit(turn(carried, was)), unit(now)), own.r));
                p[i] = Trs { r, ..own }.from(&g[up]);
            }
        }
        for h in &self.hoses {
            let m = h.links.len();
            let ends = [h.links[0], h.links[m - 1]];
            // Its first and last bone go with what they are on.
            let on = ends.map(|e| self.up[e].map_or(self.own[e], |u| g[u].then(&self.own[e])));
            let by = [0, 1].map(|k| norm(qmul(on[k].r, inv(self.rest[ends[k]].r))));
            let line = bow(on[0].t, turn(by[0], h.ways[0]), on[1].t, turn(by[1], h.ways[1]), h.long, m);
            // How it is turned at each bone: carried along it from its first end, as it is at rest and as it is now, with what is
            // left to its other end's own turn shared out about it.
            let way = |l: &[V3], i: usize| unit(sub(l[(i + 1).min(m - 1)], l[i.saturating_sub(1)]));
            let along = |l: &[V3]| { let mut q = crate::rig::math::STILL; (0..m).map(|i| { if i > 0 { q = norm(qmul(between(way(l, i - 1), way(l, i)), q)) } q }).collect::<Vec<_>>() };
            let (was, now) = (along(&h.line), along(&line));
            let start = norm(qmul(between(turn(by[0], way(&h.line, 0)), way(&line, 0)), by[0]));
            let carried = |i: usize| norm(qmul(now[i], qmul(start, inv(was[i]))));
            let axis = way(&line, m - 1);
            let left = norm(qmul(by[1], inv(carried(m - 1))));
            let twist = 2. * (left[0] * axis[0] + left[1] * axis[1] + left[2] * axis[2]).atan2(left[3]);
            let twist = twist - (twist / std::f32::consts::TAU).round() * std::f32::consts::TAU;
            for (i, j) in h.links.iter().enumerate() {
                let to = if i == 0 { on[0] } else if i == m - 1 { on[1] } else {
                    let q = norm(qmul(crate::rig::math::axis(way(&line, i), twist * i as f32 / (m - 1) as f32), carried(i)));
                    Trs { t: add(line[i], turn(q, sub(self.rest[*j].t, h.line[i]))), r: norm(qmul(q, self.rest[*j].r)), s: on[0].s }
                };
                p[*j] = match self.up[*j] { Some(u) => to.from(&g[u]), None => to };
                g[*j] = to;
            }
        }
    }
}
