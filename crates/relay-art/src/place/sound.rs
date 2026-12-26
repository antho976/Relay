//! What an eye catches at once and no asset's own check can see: things that hang over the ground they were strewn on, stones
//! that lie on the earth like eggs, and leaves whose facets go each their own way in the wind. Looked for where the eye is near.

use super::{near, Laid, Place, Stood};
use crate::engine::Built;
use crate::recipe::Recipe;
use relay_mesh::math::{Xf, V3};
use relay_mesh::Mesh;
use serde_json::{json, Value};
use std::collections::HashMap;
use std::sync::Arc;

/// Metres from an eye that are looked at, and copies of each asset.
const NEAR: f64 = 30.;
const SOME: usize = 160;

/// The share of a mesh's leaves that come apart: two of its triangles share an edge, and wind moves them by two numbers.
pub fn torn(m: &Mesh) -> f64 {
    let (Some(own), Some(_)) = (m.layers.iter().find(|l| l.name == "phase").and_then(|l| if let relay_mesh::Data::F32(v) = &l.data { Some(v.clone()) } else { None }), m.layers.iter().find(|l| l.name == crate::model::WIND)) else { return 0. };
    if own.len() * 3 != m.corner_verts.len() { return 0. }
    let mut of: HashMap<(u32, u32), f32> = HashMap::new();
    let (mut all, mut bad) = (0usize, 0usize);
    for (t, c) in m.corner_verts.as_chunks::<3>().0.iter().enumerate() {
        for k in 0..3 {
            let (a, b) = (c[k], c[(k + 1) % 3]);
            if let Some(o) = of.insert((a.min(b), a.max(b)), own[t]) { all += 1; bad += ((o - own[t]).abs() > 1e-4) as usize }
        }
    }
    bad as f64 / all.max(1) as f64
}

/// How far under it the ground is at its foot: in the middle of what it stands on, and on the side that stands off most.
fn gap(land: &Stood, foot: &[V3], xf: &Xf) -> Option<[f32; 2]> {
    let mut some: Vec<f32> = foot.iter().map(|q| xf.point(*q)).filter_map(|q| land.top(q[0] as f64, q[1] as f64).map(|t| q[2] - t.0)).collect();
    if some.len() < 6 { return None }
    some.sort_unstable_by(f32::total_cmp);
    Some([some[some.len() / 2], some[some.len() * 4 / 5]])
}

pub fn told(place: &Place, recipe: &Recipe, land: &Stood, laid: &Laid, built: &dyn Fn(&str) -> Option<Arc<Built>>) -> Vec<Value> {
    let mut out = Vec::new();
    for s in &laid.strewn {
        // What was strewn on a thing lies on that.
        if place.items.iter().any(|i| matches!(i, super::Item::Strew(x) if !x.on.is_empty() && x.things.iter().any(|t| t.0 == s.mesh))) { continue }
        let Some(b) = built(&s.mesh) else { continue };
        let m = &b.finished.mesh;
        let apart = torn(m);
        if apart > 0.02 { out.push(json!({"strew": s.mesh, "note": format!("{}: {:.0}% of its leaves are of facets that wind moves apart: one `phase` for each leaf", s.mesh, apart * 100.)})) }
        let (lo, hi) = (b.report.bbox_min[2], b.report.bbox_max[2]);
        // Its rim where it meets the ground: the lowest of it, for what lies flat all round it.
        let low = lo + (hi - lo) * 0.12;
        let mut foot: Vec<V3> = { let some: Vec<V3> = m.positions.iter().filter(|q| q[2] <= low).copied().collect(); some.iter().step_by(some.len().div_ceil(48).max(1)).copied().collect() };
        // A plain slab has four corners there: its edges are looked at too, in their middles.
        if foot.len() < 16 {
            for c in m.corner_verts.as_chunks::<3>().0 {
                let c = c.map(|v| m.positions[v as usize]);
                for k in 0..3 { let (a, b) = (c[k], c[(k + 1) % 3]); if a[2] <= low && b[2] <= low { foot.push(std::array::from_fn(|i| (a[i] + b[i]) / 2.)) } }
            }
        }
        let stone = near::stone(recipe, &s.mesh);
        let (mut n, mut hang, mut eggs) = (0usize, 0usize, 0usize);
        for t in s.twins.iter().filter(|t| place.eyes().iter().any(|e| (t.xf[0][3] as f64 - e.at[0]).hypot(t.xf[1][3] as f64 - e.at[1]) < NEAR)).take(SOME) {
            let xf = Xf(t.xf.map(|r| r.map(f64::from)));
            let size = super::scale(&xf) as f32;
            let Some([g, off]) = gap(land, &foot, &xf) else { continue };
            n += 1;
            hang += (g > 0.02 + 0.10 * (hi - lo) * size || off > 0.04 + 0.5 * (hi - lo) * size) as usize;
            // Its foot is a part of its own height under the ground.
            eggs += (stone.is_some() && g > -0.10 * (hi - lo) * size) as usize;
        }
        if n >= 5 && hang * 12 > n { out.push(json!({"strew": s.mesh, "note": format!("{}: {hang} of {n} before the eye hang over the ground: more tilt=, a sink=, or a smaller slope=", s.mesh)})) }
        else if n >= 5 && eggs * 5 > n { out.push(json!({"strew": s.mesh, "note": format!("{}: {eggs} of {n} stones before the eye lie on the ground and not in it: sink= a third of their height", s.mesh)})) }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_leaf_of_two_numbers_is_told() {
        let mut m = Mesh::from_triangles(vec![[0., 0., 0.], [1., 0., 0.], [1., 1., 0.], [0., 1., 0.]], &[[0, 1, 2], [0, 2, 3]]);
        m.set_layer(crate::model::WIND, relay_mesh::Domain::Point, relay_mesh::Data::F32(Arc::new(vec![0.; 4])));
        let with = |m: &Mesh, v: Vec<f32>| { let mut m = m.clone(); m.set_layer("phase", relay_mesh::Domain::Face, relay_mesh::Data::F32(Arc::new(v))); torn(&m) };
        assert_eq!((with(&m, vec![0.4, 0.4]), with(&m, vec![0.4, 0.5])), (0., 1.));
    }
}
