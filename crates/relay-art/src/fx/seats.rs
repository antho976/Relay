//! Where on its fuel a fire sits: places on the wood or the cloth of the thing it is put on, so that a game's small licks come
//! off that and go along it, and do not all stand in one disc.

use super::ask::{FxAsk, Kind};
use super::char::{of_name, Stuff};
use super::noise::luck;
use crate::render::mood::Spot;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::Mesh;

/// The most of them.
const MOST: usize = 18;

/// Places on it, from where the effect is put, and which way its skin faces there: metres, Z up. `things`: what the recipe made,
/// by name, with its materials as the recipe calls them and which of those each face is of. None where the effect is not on one of them.
pub fn seats<'a>(a: &FxAsk, things: impl Iterator<Item = (&'a str, &'a Mesh, Vec<String>, Vec<u32>)>) -> Vec<[V3; 2]> {
    let (Kind::Flame, true, Some(Spot::Of(name, off))) = (a.kind, a.like.churn > 0., &a.at) else { return Vec::new() };
    for (own, mesh, mats, slot) in things {
        let of = |f: usize| slot.get(f).and_then(|s| mats.get(*s as usize)).map_or("", String::as_str);
        let whole = own == name;
        if !whole && !mats.iter().any(|m| m == name) { continue }
        let tris: Vec<(usize, [V3; 3])> = (0..mesh.faces()).filter(|f| whole || of(*f) == name).flat_map(|f| {
            let v = mesh.face_verts(f);
            (2..v.len()).map(move |i| (f, [v[0], v[i - 1], v[i]])).collect::<Vec<_>>()
        }).map(|(f, t)| (f, t.map(|v| mesh.positions[v as usize]))).collect();
        let points: Vec<V3> = tris.iter().flat_map(|t| t.1).collect();
        let Some((top, _)) = crate::render::draw::top(&points) else { continue };
        let (lo, hi) = points.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|k| a[k].min(p[k])), std::array::from_fn(|k| b[k].max(p[k]))));
        // As a render puts it (`render::shaped`): a fire of wood among that, any other on top.
        let place = add(if a.like.name == "campfire" && hi[2] - lo[2] < a.size * 1.2 { [(lo[0] + hi[0]) / 2., (lo[1] + hi[1]) / 2., lo[2] + a.size * a.like.sunk + 0.01] } else { top }, *off);
        let burns: Vec<&(usize, [V3; 3])> = tris.iter().filter(|t| !whole || matches!(of_name(of(t.0)), Stuff::Wood | Stuff::Cloth)).collect();
        let far = (a.like.base + a.like.slim) * a.wide * a.size * if a.like.sunk > 0.2 { 1.5 } else { 1.05 };
        let (low, high) = (place[2] - (a.like.sunk + 0.12) * a.size, place[2] + 0.42 * a.size);
        // Many by chance, by how large each face is, then those that lie farthest from each other.
        let areas: Vec<f32> = burns.iter().map(|t| len(cross(sub(t.1[1], t.1[0]), sub(t.1[2], t.1[0])))).collect();
        let all: f32 = areas.iter().sum();
        if all <= 0. { continue }
        let tree = Bvh::of(mesh);
        let (mut some, mut i, mut sum) = (Vec::new(), 0, 0.);
        const TRIES: usize = 6000;
        for k in 0..TRIES {
            let want = (k as f32 + luck(a.seed, k as u32, 1)) / TRIES as f32 * all;
            while i + 1 < areas.len() && sum + areas[i] < want { sum += areas[i]; i += 1 }
            let [p, q, r] = burns[i].1;
            let (x, y) = (luck(a.seed, k as u32, 2).sqrt(), luck(a.seed, k as u32, 3));
            let at = add(add(mul(p, 1. - x), mul(q, x * (1. - y))), mul(r, x * y));
            let n = unit(cross(sub(q, p), sub(r, p)));
            if n[2] < -0.45 || at[2] < low || at[2] > high || (at[0] - place[0]).hypot(at[1] - place[1]) > far { continue }
            // Not where two things touch: there is no air there.
            if tree.meets(add(at, mul(n, 0.002)), n, 0.02 * a.size) { continue }
            some.push([sub(at, place), n]);
        }
        let mut out: Vec<[V3; 2]> = some.iter().max_by(|a, b| a[0][2].total_cmp(&b[0][2])).copied().into_iter().collect();
        while out.len() < MOST {
            let off = |s: &[V3; 2]| out.iter().map(|o| len(sub(o[0], s[0])) + 0.05 * a.size * (1. - dot(o[1], s[1]))).fold(f32::MAX, f32::min);
            let Some(next) = some.iter().max_by(|a, b| off(a).total_cmp(&off(b))).copied() else { break };
            if off(&next) < 0.01 * a.size { break }
            out.push(next);
        }
        return out;
    }
    Vec::new()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_fire_sits_on_the_wood_and_not_on_the_stones_round_it() {
        let block = |x: f32, z: f32, r: f32| Mesh::from_faces((0..8).map(|i| [x + if i & 1 == 0 { -r } else { r }, if i & 2 == 0 { -r } else { r }, z + if i & 4 == 0 { -r } else { r }]).collect(), &[&[0, 2, 3, 1], &[4, 5, 7, 6], &[0, 1, 5, 4], &[2, 6, 7, 3], &[0, 4, 6, 2], &[1, 3, 7, 5]]);
        let mut m = block(0., 0.1, 0.1);
        m.append(&block(0.35, 0.1, 0.1));
        let a = FxAsk::read(&serde_json::json!({"kind": "flame", "like": "campfire", "size": 1., "at": "SM_Fire"}), "Fire").unwrap();
        let of = |name| [(name, &m, vec!["Log".to_string(), "Stone".to_string()], (0..12).map(|f| f / 6).collect::<Vec<u32>>())].into_iter();
        let s = seats(&a, of("SM_Fire"));
        // The middle of both is at .175.
        assert!(s.len() > 8 && s.iter().all(|p| p[0][0] + 0.175 < 0.101 && p[1][2] > -0.45), "{s:?}");
        assert!(seats(&a, of("SM_Other")).is_empty());
    }
}
