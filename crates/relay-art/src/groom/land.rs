//! What hair lies on and what presses on it: the skin, what is worn over it, and a hat.

use super::near::Room;
use crate::rig::Figure;
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};
use std::collections::HashSet;

pub struct Land {
    skin: Bvh,
    up: Vec<[V3; 3]>,
    /// Cloth and what else is worn, which hair lies over.
    over: Option<Bvh>,
    /// What is on the head, which it lies under.
    hat: Option<Bvh>,
    size: f32,
    /// Where it was asked.
    pub room: Room,
}

/// What a point of a hair has round it.
#[derive(Debug, Clone, Copy)]
pub struct Under {
    /// How far out of what is under it, less than 0 in it; and the way out.
    pub d: f32,
    pub up: V3,
    /// How far it is up to a hat.
    pub roof: f32,
}

/// Further than hair is asked about.
pub const FAR: f32 = 9.;

/// Names of what hair neither lies on nor is pressed by.
pub fn is_hairy(mat: &str) -> bool {
    let m = mat.to_lowercase();
    ["hair", "lash", "brow", "beard", "fur", "mane", "eye", "teeth", "tongue", "mouth", "cornea"].iter().any(|n| m.contains(n))
}

impl Land {
    /// `bare`: the whole skin, what clothes hide of it too. `on`: places hair grows from, by which a hat is told from a
    /// collar. `size`: the head's centimetre.
    pub fn new(f: &Figure, bare: &Figure, on: &[(V3, V3)], size: f32) -> Land {
        let hairy: Vec<bool> = bare.mats.iter().map(|m| is_hairy(m)).collect();
        let mat = bare.mesh.u32s("mat").unwrap_or_default();
        let tris: Vec<[u32; 3]> = bare.mesh.tris().enumerate().filter(|(t, _)| mat.get(*t).is_none_or(|m| !hairy.get(*m as usize).copied().unwrap_or(false))).map(|(_, t)| t).collect();
        let normal = crate::rig::smooth_normals(&relay_mesh::Mesh::from_triangles(bare.mesh.positions.to_vec(), &tris));
        let skin = Bvh::new(tris.iter().map(|t| t.map(|v| bare.mesh.positions[v as usize])).collect());
        let up = tris.iter().map(|t| t.map(|v| normal[v as usize])).collect();
        // What is worn, by its part and material.
        let own: HashSet<[u32; 3]> = bare.mesh.positions.iter().map(|p| p.map(f32::to_bits)).collect();
        let slot = f.mesh.u32s("named").or_else(|| f.mesh.u32s("mat")).unwrap_or_default();
        let names = if f.named.is_empty() { &f.mats } else { &f.named };
        let part = f.mesh.u32s("part").unwrap_or_default();
        #[allow(clippy::type_complexity)]
        let mut worn: Vec<((u32, u32), Vec<[V3; 3]>)> = Vec::new();
        for (t, v) in f.mesh.tris().enumerate() {
            let p = v.map(|v| f.mesh.positions[v as usize]);
            let key = (part.get(t).copied().unwrap_or(0), slot.get(t).copied().unwrap_or(0));
            if p.iter().all(|p| own.contains(&p.map(f32::to_bits))) || names.get(key.1 as usize).is_some_and(|n| is_hairy(n)) { continue }
            match worn.iter_mut().find(|w| w.0 == key) { Some(w) => w.1.push(p), None => worn.push((key, vec![p])) }
        }
        let (mut over, mut hat) = (Vec::new(), Vec::new());
        for (_, tris) in worn {
            let tree = Bvh::new(tris.clone());
            let covered = on.par_iter().filter(|(p, n)| tree.ray(*p, *n, 9. * size).is_some()).count();
            if covered * 12 > on.len() { hat.extend(tris) } else { over.extend(tris) }
        }
        let tree = |t: Vec<[V3; 3]>| (!t.is_empty()).then(|| Bvh::new(t));
        let room = Room::default();
        on.iter().for_each(|x| room.add(x.0));
        Land { skin, up, over: tree(over), hat: tree(hat), size, room }
    }

    pub fn has_hat(&self) -> bool { self.hat.is_some() }

    /// Whether a hat is between two places.
    pub fn through(&self, a: V3, b: V3) -> bool { self.hat.as_ref().is_some_and(|h| h.segment_hits(a, b).is_some()) }

    /// The nearest place of the skin: how far, where, and its way out.
    pub fn skin(&self, p: V3, most: f32) -> Option<(f32, V3, V3)> {
        let (d, q, t) = self.skin.nearest(p, most)?;
        let [a, b, c] = self.skin.triangles()[t as usize];
        // Its share of each corner's.
        let n = relay_mesh::math::cross(sub(b, a), sub(c, a));
        let all = dot(n, n).max(1e-20);
        let v = dot(relay_mesh::math::cross(sub(q, a), sub(c, a)), n) / all;
        let w = dot(relay_mesh::math::cross(sub(b, a), sub(q, a)), n) / all;
        let k = &self.up[t as usize];
        let up = unit(add(mul(k[0], 1. - v - w), add(mul(k[1], v), mul(k[2], w))));
        let up = if len(up) < 0.5 { unit(n) } else { up };
        Some((d, q, up))
    }

    pub fn under(&self, p: V3) -> Under {
        let far = FAR * self.size;
        let mut u = Under { d: far, up: [0., 0., 1.], roof: far };
        self.room.add(p);
        let Some((d, q, n)) = self.skin(p, far) else {
            // A cloak further off the body than that is still lain on.
            if let Some((d, q, _)) = self.over.as_ref().and_then(|t| t.nearest(p, 2. * self.size)) {
                u.d = d;
                u.up = unit(sub(p, q));
                self.room.lies();
            }
            return u;
        };
        self.room.add(q);
        let inside = dot(sub(p, q), n) < 0.;
        u.d = if inside { -d } else { d };
        // Straight off the skin, but where it is near it and that is not to be told.
        u.up = if !inside && d > 0.2 * self.size { unit(sub(p, q)) } else { n };
        let from = add(q, mul(u.up, -0.02 * self.size));
        if let Some(over) = &self.over {
            // The outermost of what is worn over the skin there is the ground.
            let mut at = 0.;
            for _ in 0..6 {
                let Some(h) = over.ray(add(from, mul(u.up, at)), u.up, 6. * self.size) else { break };
                at += h.t + 0.02 * self.size;
            }
            if at > 0. {
                let high = at - 0.04 * self.size;
                if u.d - high < u.d { u.d -= high }
            }
            if let Some((d, q, _)) = over.nearest(p, (u.d.max(0.)).min(3. * self.size)) {
                // Beside a fold it is nearer than straight down.
                if u.d > 0. && d < u.d { u.d = d; u.up = unit(add(unit(sub(p, q)), mul(u.up, 0.2))); self.room.lies() }
            }
        }
        if let Some(hat) = &self.hat {
            if let Some(h) = hat.ray(from, n, 9. * self.size) {
                u.roof = h.t - 0.02 * self.size - if inside { -d } else { d };
            }
        }
        u
    }
}
