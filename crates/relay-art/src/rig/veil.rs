//! What keeps long hair out of a face: before it, from brow to throat and from cheek to cheek, a body nobody sees goes with the
//! head, and what hangs swings against that. A lock thrown round by a turn or fallen forward in a bow lies along the cheek then
//! and not over the eyes and the mouth, where a player reads it as a moustache; one that was laid there is as deep in it as it
//! was made ([`super::swing`] keeps a rope as near to its wall as at rest) and stays.

use super::moved::plain;
use super::{hang, Figure, Hang};
use relay_mesh::math::{add, mul, V3};
use relay_mesh::Mesh;

/// How far before the face it goes on, how far under the chin, and how far out its front is against its back, in widths of the head.
const AHEAD: f32 = 0.75;
const UNDER: f32 = 0.55;
/// Half as wide as this share of half the head: inside of the cheekbones, whose own skin keeps hair off further back.
const WIDE: [f32; 2] = [0.76, 0.86];
/// From how far back between the tip of the nose and the back of the head.
const BACK: f32 = 0.36;
/// Each side in so many squares: a wall is asked for its nearest places, and those of small faces are sooner found.
const FINE: usize = 3;

/// The wall with that before the face of `f`, for hair to swing on; as it was for one who has no such head.
pub fn guarded(wall: Figure, f: &Figure) -> Figure {
    let of = f.bare.as_deref().unwrap_or(f);
    let find = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n);
    let (Some(head), Some(_)) = (find("head"), find("clavicle_l")) else { return wall };
    if f.joints.iter().any(|j| plain(&j.name).starts_with("tail")) { return wall }
    let own: Vec<V3> = of.skin.iter().zip(of.mesh.positions.iter()).filter(|(h, _)| h.iter().filter(|x| x.0 as usize == head).map(|x| x.1).sum::<f32>() > 0.95).map(|x| *x.1).collect();
    if own.len() < 50 { return wall }
    let (lo, hi) = own.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(l, h), p| (std::array::from_fn(|k| l[k].min(p[k])), std::array::from_fn(|k| h[k].max(p[k]))));
    let (mid, half) = ((lo[0] + hi[0]) / 2., (hi[0] - lo[0]) / 2.);
    let (back, front) = (lo[1] + BACK * (hi[1] - lo[1]), lo[1] - AHEAD * half);
    let (low, high) = (lo[2] - UNDER * half, hi[2]);
    let at = |x: f32, y: usize, z: f32| -> V3 { [mid + x * half * WIDE[y], [back, front][y], z] };
    // Seen from outside each goes round against the clock.
    let sides: [[V3; 4]; 6] = [
        [at(-1., 1, low), at(1., 1, low), at(1., 1, high), at(-1., 1, high)],
        [at(1., 0, low), at(-1., 0, low), at(-1., 0, high), at(1., 0, high)],
        [at(1., 1, low), at(1., 0, low), at(1., 0, high), at(1., 1, high)],
        [at(-1., 0, low), at(-1., 1, low), at(-1., 1, high), at(-1., 0, high)],
        [at(-1., 1, high), at(1., 1, high), at(1., 0, high), at(-1., 0, high)],
        [at(-1., 0, low), at(1., 0, low), at(1., 1, low), at(-1., 1, low)],
    ];
    let mut tris: Vec<[u32; 3]> = wall.mesh.tris().collect();
    let mut points: Vec<V3> = wall.mesh.positions.to_vec();
    let mut skin: Vec<Hang> = wall.skin.clone();
    for s in sides {
        let base = points.len() as u32;
        let n = FINE as u32 + 1;
        for i in 0..n { for k in 0..n {
            let (u, v) = (k as f32 / FINE as f32, i as f32 / FINE as f32);
            points.push([((1. - u) * (1. - v), 0), (u * (1. - v), 1), (u * v, 2), ((1. - u) * v, 3)].iter().fold([0.; 3], |a, (w, c)| add(a, mul(s[*c], *w))));
        } }
        for i in 0..n - 1 { for k in 0..n - 1 {
            let a = base + i * n + k;
            tris.extend([[a, a + 1, a + n + 1], [a, a + n + 1, a + n]]);
        } }
    }
    skin.resize(points.len(), hang(vec![(head as u16, 1.)]));
    Figure { mesh: Mesh::from_triangles(points, &tris), skin, ..wall }
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_mesh::math::{cross, dot, sub};

    #[test]
    fn it_stands_before_the_face_and_looks_out() {
        let e = crate::engine::Engine::default();
        let r = e.recipe("t.star", "f = Figure(\"A\")\nf.human(tris=8000)\nf.done()\n").unwrap();
        let f = (*e.figures(None, &r, &[]).unwrap()[0].figure).clone();
        let w = guarded(Figure { joints: f.joints.clone(), ..Default::default() }, &f);
        let t: Vec<[V3; 3]> = w.mesh.tris().map(|t| t.map(|v| w.mesh.positions[v as usize])).collect();
        assert_eq!(t.len(), 6 * 2 * FINE * FINE);
        // Shut, and its outside out: as much room in it as a box of that size has.
        let room: f32 = t.iter().map(|[a, b, c]| dot(*a, cross(*b, *c)) / 6.).sum();
        let (lo, hi) = w.mesh.bounds().unwrap();
        let size = sub(hi, lo);
        assert!(room > 0.8 * size[0] * size[1] * size[2], "{room} of {size:?}");
        let head = f.joints.iter().position(|j| j.name == "head").unwrap();
        assert!(w.skin.iter().all(|h| h[0] == (head as u16, 1.)));
    }
}
