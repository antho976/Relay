//! What a body gets about on, made to measure: steps, rungs, ledges. They stand in the clip's scene, for its
//! checks and its pictures, and go into no file.

use relay_mesh::math::{add, cross, len, lerp, mul, sub, unit, V3};
use relay_mesh::Mesh;

/// A block between two corners.
pub fn block(lo: V3, hi: V3) -> Mesh {
    let at = (0..8).map(|i| std::array::from_fn(|k| if i >> k & 1 == 1 { hi[k] } else { lo[k] })).collect();
    Mesh::from_faces(at, &[&[0, 2, 3, 1], &[4, 5, 7, 6], &[0, 1, 5, 4], &[2, 6, 7, 3], &[0, 4, 6, 2], &[1, 3, 7, 5]]).triangulate()
}

/// A round bar from one end to the other, in pieces about as long as it is thick: on slivers a side is hard to tell.
pub fn bar(a: V3, b: V3, r: f32) -> Mesh {
    const N: u32 = 12;
    let along = unit(sub(b, a));
    let x = unit(cross(along, if along[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }));
    let y = cross(along, x);
    let n = ((len(sub(b, a)) / (3. * r)).ceil() as u32).clamp(1, 400);
    let at: Vec<V3> = (0..=n).flat_map(|k| { let end = lerp(a, b, k as f32 / n as f32); (0..N).map(move |i| { let t = i as f32 / N as f32 * std::f32::consts::TAU; add(end, add(mul(x, r * t.cos()), mul(y, r * t.sin()))) }) }).collect();
    let sides: Vec<Vec<u32>> = (0..n).flat_map(|k| (0..N).map(move |i| { let j = (i + 1) % N; vec![k * N + i, k * N + j, k * N + N + j, k * N + N + i] })).chain([(0..N).rev().collect(), (n * N..(n + 1) * N).collect()]).collect();
    Mesh::from_faces(at, &sides.iter().map(Vec::as_slice).collect::<Vec<_>>()).triangulate()
}

/// A thing with each of its points put elsewhere.
pub fn moved(m: &Mesh, to: impl Fn(V3) -> V3) -> Mesh {
    let faces: Vec<Vec<u32>> = (0..m.faces()).map(|f| m.face_verts(f).to_vec()).collect();
    Mesh::from_faces(m.positions.iter().map(|p| to(*p)).collect(), &faces.iter().map(Vec::as_slice).collect::<Vec<_>>())
}
