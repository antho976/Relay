//! A recipe's figure as its file would have it. That is what a picture is drawn from, so that it shows what a game gets;
//! but a file of a whole knight takes seconds to write and to read, and all that comes back changed is what its materials
//! are. So one small face of each goes that way, and the rest stays as it lies.

use crate::groom::cards::Bald;
use crate::rig::{glb, hang, smooth_normals, Clip, Figure, Joint};
use crate::tex::Maps;
use relay_mesh::math::{dot, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

/// What a file has of a mesh's faces, and what they were made of before they were painted, to be found by.
const KEPT: [&str; 5] = ["mat", "uv", "normal", "color", "named"];

/// `f` painted with `maps`, as it is once it was written and read.
pub fn filed(f: &Figure, maps: Arc<Maps>, name: &str) -> Result<Figure, String> {
    let slots = f.mats.len().max(1) as u32;
    let mut one = Mesh::from_triangles((0..slots * 3).map(|i| [i as f32, (i % 3 == 1) as u8 as f32, (i % 3 == 2) as u8 as f32]).collect(), &(0..slots).map(|s| [s * 3, s * 3 + 1, s * 3 + 2]).collect::<Vec<_>>());
    let corners = slots as usize * 3;
    one.set_layer("mat", Domain::Face, Data::U32(Arc::new((0..slots).collect())));
    one.set_layer("uv", Domain::Corner, Data::V2(Arc::new(vec![[0.; 2]; corners])));
    one.set_layer("normal", Domain::Corner, Data::V3(Arc::new(vec![[0., 0., 1.]; corners])));
    let color = f.mesh.rgba8s("color");
    if color.is_some() { one.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(vec![[0; 4]; corners]))) }
    let root = f.joints.first().map_or_else(|| Joint { name: "root".into(), parent: None, rest: crate::rig::math::Trs::HERE }, |j| Joint { parent: None, ..j.clone() });
    let small = Figure { name: name.into(), joints: vec![root], skin: vec![hang(vec![(0, 1.)]); corners], mesh: one, mats: f.mats.clone(), look: f.look.clone(), maps: Some(maps), ..Default::default() };
    let read = Figure::read(&glb::write(&small), name)?;
    // Whose points keep their colour: a painted face has it in its pictures.
    let keeps: Vec<bool> = (0..slots as usize).map(|s| read.mesh.rgba8s("color").is_some_and(|c| c.get(s * 3).is_some_and(|c| *c == [0; 4]))).collect();
    let mesh = drawn(&f.mesh, &keeps);
    // What lies under its strands by itself, with the arrays it has.
    let bald = f.bald.as_ref().and_then(|b| b.of(&f.mesh)).map(|m| Arc::new(Bald::new(drawn(m, &keeps), &mesh)));
    Ok(Figure {
        name: name.into(), named: f.named.clone(), joints: f.joints.clone(), skin: f.skin.clone(), mesh, morphs: f.morphs.clone(), mats: read.mats, look: read.look,
        // A file does not say which of its clips go round. What is round the body in them no file has either, and a
        // picture does: one who sits, sits on the bench.
        clips: f.clips.iter().filter(|c| !c.frames.is_empty()).map(|c| Clip { name: c.name.clone(), fps: c.fps, frames: c.frames.clone(), morphs: c.morphs.clone(), events: c.events.clone(), stage: c.stage.clone(), props: c.props.clone(), ..Default::default() }).collect(),
        hairy: f.hairy.clone(), bald, pitch: f.pitch.clamp(0., 90.), high: f.high, fluff: f.fluff, ..Default::default()
    })
}

/// A mesh with what a file has of it: `keeps` says of which materials the points keep their colour.
fn drawn(of: &Mesh, keeps: &[bool]) -> Mesh {
    let mut mesh = of.clone();
    mesh.layers.retain(|l| KEPT.contains(&l.name.as_str()));
    let mat = of.u32s("mat");
    let slot = |t: usize| mat.map_or(0, |m| m[t] as usize);
    let n = mesh.corners();
    match of.rgba8s("color") {
        Some(_) if !keeps.contains(&true) => mesh.layers.retain(|l| l.name != "color"),
        Some(c) if (0..mesh.faces()).any(|t| !keeps[slot(t)]) => {
            let c = (0..n).map(|k| if keeps[slot(k / 3)] { c[k] } else { [255; 4] }).collect();
            mesh.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(c)));
        }
        _ => {}
    }
    if mat.is_none() { mesh.set_layer("mat", Domain::Face, Data::U32(Arc::new(vec![0; n / 3]))) }
    if mesh.v2s("uv").is_none() { mesh.set_layer("uv", Domain::Corner, Data::V2(Arc::new(vec![[0.; 2]; n]))) }
    // A normal is one long, and where there is none it is that of the faces round it.
    let normal = match mesh.v3s("normal") {
        None => Some(vec![[0f32, 0., 1.]; n]),
        Some(own) if own.iter().any(|x| (dot(*x, *x) - 1.).abs() > 1e-3) => {
            let mut round: Option<Vec<V3>> = None;
            Some(own.iter().enumerate().map(|(c, x)| match unit(*x) {
                [0., 0., 0.] => round.get_or_insert_with(|| smooth_normals(&mesh))[mesh.corner_verts[c] as usize],
                x => x,
            }).collect())
        }
        Some(_) => None,
    };
    if let Some(x) = normal { mesh.set_layer("normal", Domain::Corner, Data::V3(Arc::new(x))) }
    mesh
}

#[cfg(test)]
mod tests {
    use super::*;

    type Face = ([V3; 3], u32, [V3; 3], [[f32; 2]; 3], [[u8; 4]; 3]);

    /// What is said of each face, in the order a file has them: by their materials.
    fn faces(f: &Figure) -> Vec<Face> {
        let m = &f.mesh;
        let (mat, n, uv, c) = (m.u32s("mat").unwrap(), m.v3s("normal").unwrap(), m.v2s("uv").unwrap(), m.rgba8s("color"));
        let mut all: Vec<_> = (0..m.faces()).map(|t| {
            let k = [t * 3, t * 3 + 1, t * 3 + 2];
            (k.map(|k| m.positions[m.corner_verts[k] as usize]), mat[t], k.map(|k| n[k]), k.map(|k| uv[k]), k.map(|k| c.map_or([255; 4], |c| c[k])))
        }).filter(|t| t.0[0] != t.0[1] && t.0[1] != t.0[2] && t.0[0] != t.0[2]).collect();
        all.sort_by_key(|t| t.1);
        all
    }

    #[test]
    fn it_is_what_a_file_written_and_read_has() {
        let e = crate::engine::Engine::default();
        let r = e.recipe("t.star", "f = Figure('A')\nf.human(tris=8000)\nf.plate('pauldron', 'Gold')\nf.done()\nf.clip('Ease', loop=True).idle(.5)\n").unwrap();
        let f = &e.figures(None, &r, &[]).unwrap()[0].figure;
        let maps = super::super::calls::within(f.maps.as_ref().expect("the strips of its brows are painted"));
        let long = Figure::read(&glb::write(&Figure { maps: Some(maps.clone()), ..(**f).clone() }), "A").unwrap();
        let short = filed(f, maps, "A").unwrap();
        assert_eq!((&long.mats, long.look == short.look, long.joints.len(), long.clips.len()), (&short.mats, true, short.joints.len(), short.clips.len()));
        assert_eq!((&long.clips[0].name, long.clips[0].frames.len(), long.clips[0].looped), (&short.clips[0].name, short.clips[0].frames.len(), short.clips[0].looped));
        // What it sits on is in no file, and in every picture.
        let mut sits = (**f).clone();
        sits.clips[0].stage.put("bench".into(), Mesh::from_triangles(vec![[0.; 3], [1., 0., 0.], [0., 1., 0.], [0., 0., 1.]], &[[0, 2, 1], [0, 1, 3], [1, 2, 3], [0, 3, 2]]));
        assert_eq!(filed(&sits, super::super::calls::within(f.maps.as_ref().unwrap()), "A").unwrap().clips[0].stage.things.len(), 1);
        assert_eq!(long.morphs.iter().map(|m| &m.name).collect::<Vec<_>>(), short.morphs.iter().map(|m| &m.name).collect::<Vec<_>>());
        let (a, b) = (faces(&long), faces(&short));
        assert_eq!(a.len(), b.len());
        for (a, b) in a.iter().zip(&b) {
            assert!(a.0 == b.0 && a.1 == b.1 && a.4 == b.4, "{a:?}\n{b:?}");
            let far = |x: &[f32], y: &[f32]| x.iter().zip(y).map(|(x, y)| (x - y).abs()).fold(0f32, f32::max);
            assert!((0..3).all(|k| far(&a.2[k], &b.2[k]) < 1e-5 && far(&a.3[k], &b.3[k]) < 1e-6), "{a:?}\n{b:?}");
        }
        // What a painted face was made of before is still told.
        let mut told = (**f).clone();
        told.named = vec!["Wick".into(), "Wax".into()];
        told.mesh.set_layer("named", Domain::Face, Data::U32(Arc::new((0..told.mesh.faces() as u32).map(|t| t % 2).collect())));
        let was = filed(&told, super::super::calls::within(f.maps.as_ref().unwrap()), "A").unwrap();
        assert!(was.named == told.named && was.mesh.u32s("named") == told.mesh.u32s("named"));
        // Under its strands it is what is left without the strips, where it lay before they were put on it.
        let (kept, cut) = (short.in_strands(), Figure { bald: None, ..short.clone() }.in_strands());
        assert!(Arc::ptr_eq(&kept.mesh.positions, &e.figures(None, &r, &[]).unwrap()[0].figure.in_strands().mesh.positions));
        assert!(faces(&kept) == faces(&cut), "its faces are others");
        assert_eq!((kept.mesh.vertices(), kept.skin.len()), (cut.mesh.vertices(), cut.skin.len()));
        assert!(kept.skin == cut.skin, "its weights are others, at {:?}", kept.skin.iter().zip(&cut.skin).position(|(a, b)| a != b));
        assert_eq!(kept.morphs, cut.morphs);
    }
}
