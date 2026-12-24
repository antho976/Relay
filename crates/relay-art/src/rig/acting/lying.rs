//! A body on the ground by its skin: its lowest point on the floor, whatever of it that is, and its
//! hands and head not through it.

use super::super::act::bend;
use super::super::math::Trs;
use super::super::{blend, globals, Figure, Hang};
use super::doll::Doll;
use relay_mesh::math::V3;

pub struct Floor<'a> {
    f: &'a Figure,
    /// Points of the trunk, head and legs, of each arm and of each foot.
    body: Vec<(V3, Hang)>,
    arms: [Vec<(V3, Hang)>; 2],
    feet: [Vec<(V3, Hang)>; 2],
}

impl<'a> Floor<'a> {
    pub fn new(f: &'a Figure, d: &Doll) -> Floor<'a> {
        let of = |j: usize| -> usize { (0..2).find(|k| d.arms[*k].is_some_and(|a| super::super::motion::under(f, j, a[1]))).map_or_else(|| (0..2).find(|k| super::super::motion::under(f, j, d.legs[*k][1])).map_or(0, |k| k + 3), |k| k + 1) };
        let own: Vec<usize> = (0..f.joints.len()).map(of).collect();
        // What it holds is not its body.
        let held: Vec<bool> = { let mut v = vec![false; f.joints.len()]; for h in &f.holds { if let Some(o) = &h.on { (0..v.len()).for_each(|j| if super::super::motion::under(f, j, o.joint) { v[j] = o.joint != h.hand.joint }) } } v };
        let step = (f.skin.len() / 6000).max(1);
        let mut out = Floor { f, body: Vec::new(), arms: [Vec::new(), Vec::new()], feet: [Vec::new(), Vec::new()] };
        for (h, p) in f.skin.iter().zip(f.mesh.positions.iter()).step_by(step) {
            let j = h[0].0 as usize;
            if held[j] { continue }
            match own[j] { 0 => out.body.push((*p, *h)), k if k > 2 => { if super::super::motion::under(f, j, d.legs[k - 3][2]) { out.feet[k - 3].push((*p, *h)) } out.body.push((*p, *h)) } k => out.arms[k - 1].push((*p, *h)) }
        }
        out
    }

    fn low(&self, at: &[(V3, Hang)], pose: &[Trs]) -> f32 {
        let by = self.f.moves(pose);
        at.iter().map(|(p, h)| blend(&by, h).point(*p)[2]).fold(f32::MAX, f32::min)
    }

    /// Put down or up so that it lies on the floor.
    pub fn put(&self, d: &Doll, pose: &mut [Trs], floor: f32, much: f32) {
        if self.body.is_empty() { return }
        let off = self.low(&self.body, pose) - floor;
        // Never in it, even as it only begins to be put down.
        let off = off * if off < 0. { (much * 5.).min(1.) } else { much };
        let up = self.f.joints[d.pelvis].parent.map_or(Trs::HERE, |p| globals(&self.f.joints, pose)[p]);
        let g = up.then(&pose[d.pelvis]);
        pose[d.pelvis] = Trs { t: [g.t[0], g.t[1], g.t[2] - off], ..g }.from(&up);
        self.arms(d, pose, floor);
    }

    /// Feet not through the floor. A knee that is, is not brought out of it by its foot: `put` has it.
    pub fn legs(&self, d: &Doll, pose: &mut [Trs], floor: f32) {
        for k in 0..2 {
            for _ in 0..4 {
                let under = floor - self.low(&self.feet[k], pose);
                if self.feet[k].is_empty() || under < 0.001 { break }
                let to = globals(&self.f.joints, pose)[d.legs[k][2]].t;
                bend(self.f, pose, d.legs[k], [to[0], to[1], to[2] + under * 1.1], None, 1., 0.);
            }
        }
    }

    /// Hands and forearms not through the floor.
    pub fn arms(&self, d: &Doll, pose: &mut [Trs], floor: f32) {
        for k in 0..2 {
            let Some(a) = d.arms[k] else { continue };
            // Nowhere near it: nothing to look through.
            { let g = globals(&self.f.joints, pose); if a[1..].iter().all(|j| g[*j].t[2] > floor + 0.22 * d.size) { continue } }
            for _ in 0..4 {
                let under = floor - self.low(&self.arms[k], pose);
                if self.arms[k].is_empty() || under < 0.001 { break }
                let g = globals(&self.f.joints, pose);
                let to = g[a[2]].t;
                bend(self.f, pose, a, [to[0], to[1], to[2] + under * 1.1], None, 1., 0.);
            }
        }
    }
}
