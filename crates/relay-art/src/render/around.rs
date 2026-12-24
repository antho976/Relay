//! What a clip's `scene()` has round the body, in the picture of that clip: the bench under one who sits, the cup in
//! a hand. A figure's file has none of it, so without this one sits on air.

use super::ask::ThingAsk;
use super::draw::Given;
use super::material::Material;
use crate::rig::math::Trs;
use crate::rig::{Clip, Figure};
use relay_mesh::math::{add, dot, unit, Xf, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

/// Where something that is carried is in each frame of a clip, from where its scene has it.
#[derive(Clone)]
pub struct Carried {
    at: Vec<Trs>,
    fps: f32,
    round: bool,
    from: f32,
}

impl Carried {
    pub fn place(&self, time: f32) -> Xf {
        let last = self.at.len() - 1;
        let k = (self.from + time) * self.fps;
        let k = if self.round && k > last as f32 { k.rem_euclid(last.max(1) as f32) } else { k.clamp(0., last as f32) };
        let i = (k as usize).min(last);
        self.at[i].mix(&self.at[(i + 1).min(last)], k - i as f32).xf()
    }
}

fn boxed(points: impl Iterator<Item = V3>) -> [V3; 2] {
    points.fold([[f32::MAX; 3], [f32::MIN; 3]], |[a, b], p| [std::array::from_fn(|k| a[k].min(p[k])), std::array::from_fn(|k| b[k].max(p[k]))])
}

/// How much of the smaller of two boxes is in the other, each a little thick.
fn shared(a: &[V3; 2], b: &[V3; 2]) -> f32 {
    let size = |x: &[V3; 2]| (0..3).map(|k| (x[1][k] - x[0][k]).max(0.) + 0.02).product::<f32>();
    let both = (0..3).map(|k| (a[1][k].min(b[1][k]) - a[0][k].max(b[0][k]) + 0.02).max(0.)).product::<f32>();
    both / size(a).min(size(b))
}

/// A normal a corner: round over what bends little, sharp at an edge.
fn lit(m: &Mesh) -> Vec<V3> {
    let own: Vec<V3> = (0..m.faces()).map(|f| m.face_normal_raw(f)).collect();
    let mut at: Vec<Vec<u32>> = vec![Vec::new(); m.vertices()];
    (0..m.faces()).for_each(|f| m.face_verts(f).iter().for_each(|v| at[*v as usize].push(f as u32)));
    (0..m.faces()).flat_map(|f| m.face_verts(f).iter().map(move |v| (f, *v)).collect::<Vec<_>>()).map(|(f, v)| {
        let n = unit(own[f]);
        unit(at[v as usize].iter().map(|o| own[*o as usize]).filter(|o| dot(unit(*o), n) > 0.8).fold([0.; 3], add))
    }).collect()
}

/// The things of its clip's scene as things of the picture, plain and grey. What the picture has there already, an
/// asset that is the bench, takes a thing's place.
pub fn round(g: &Given, clip: &Clip, rest: &[&Given]) -> Vec<Given> {
    let there: Vec<[V3; 2]> = rest.iter().filter(|o| o.figure.joints.len() < 3).map(|o| { let xf = o.stands(); boxed(o.figure.mesh.positions.iter().map(|p| xf.point(*p))) }).collect();
    let xf = g.stands();
    clip.stage.things.iter().enumerate().filter_map(|(i, t)| {
        let b = boxed(t.mesh.positions.iter().map(|p| xf.point(*p)));
        if there.iter().any(|o| shared(&b, o) > 0.5) { return None }
        let mut mesh = t.mesh.weld(1e-6);
        mesh.set_layer("normal", Domain::Corner, Data::V3(Arc::new(lit(&mesh))));
        mesh.set_layer("mat", Domain::Face, Data::U32(Arc::new(vec![0; mesh.faces()])));
        let water = t.name == "the water";
        let mut mat = Material { name: t.name.clone(), color: [0.30, 0.29, 0.275], rough: 0.8, ..Default::default() };
        if water { (mat.color, mat.rough) = ([0.05, 0.13, 0.2], 0.08) }
        let figure = Figure { name: t.name.clone(), mesh, mats: vec![t.name.clone()], ..Default::default() };
        let held = clip.props.iter().find(|p| p.thing == Some(i) && !p.at.is_empty());
        Some(Given {
            figure: Arc::new(figure), combed: None, mats: vec![mat], put: g.put, many: Arc::default(), beside: true,
            ask: ThingAsk { clip: None, of: t.name.clone(), mats: Vec::new(), ..g.ask.clone() },
            carried: held.map(|p| Carried { at: p.at.clone(), fps: clip.fps, round: clip.round_again(), from: g.ask.time }),
        })
    }).collect()
}
