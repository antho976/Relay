//! What a clip's scene has round the body (`c/level/round.c`) beside `src/render/around.rs`: bit for bit.
#[path = "c_mesh/both.rs"]
mod mesh;
#[path = "c_rig/both.rs"]
mod rig;
#[path = "c_motion/both.rs"]
mod both;
use both::{bodies, Rng, M};
use mesh::c::{CMesh, List, Mem};
use relay_art::render::{ask::ThingAsk, around, draw::Given};
use relay_art::rig::grab::Prop;
use relay_art::rig::Figure;
use relay_mesh::math::{Xf, V3};
use std::ffi::{c_char, c_void, CStr};
use std::sync::Arc;

#[repr(C)] #[derive(Clone, Copy)] struct Round { name: *const c_char, mesh: CMesh, color: V3, rough: f32, carried: *const c_void }
#[repr(C)] struct X([[f64; 4]; 3]);
#[allow(improper_ctypes)]
extern "C" {
    fn level_round(m: M, clip: *const c_void, put: *const [[f64; 4]; 3], from: f32, there: *const List<[V3; 2]>, threads: u32) -> List<Round>;
    fn level_carried(of: *const c_void, t: f32) -> X;
}
fn given(f: Figure, put: Xf, time: f32) -> Given {
    Given { figure: Arc::new(f), combed: None, mats: Vec::new(), ask: ThingAsk { time, ..ThingAsk::plain("x") }, put, many: Arc::default(), beside: false, carried: None }
}
#[test]
fn round_a_body() {
    let mut r = Rng(41);
    let (mut things, mut gone, mut carried, mut places, mut faces) = (0, 0, 0, 0, 0);
    for (what, f) in bodies() {
        for i in 0..40 {
            let (mut keep, mut mem) = (rig::Keep::default(), Mem::new());
            let m = &mut *mem as M;
            let mut clip = both::said_clip(f, &mut r);
            if clip.stage.things.is_empty() || i % 3 == 0 { for (n, x, _) in both::things(&mut r, 1.) { clip.stage.put(if r.below(5) == 0 { "the water".into() } else { n }, x) } }
            clip.looped = r.below(2) == 0;
            for _ in 0..r.below(4) { clip.props.push(Prop { name: "p".into(), thing: (r.below(4) > 0).then(|| r.below(clip.stage.things.len().max(1))), at: (0..[0, 1, 2, 9, 40][r.below(5)]).map(|_| r.trs()).collect(), by: Vec::new(), led: Vec::new() }) }
            let c = both::said_full(m, &mut keep, &clip);
            let put = if i % 4 == 0 { Xf::at_rot([0.; 3], [0.; 3]) } else { Xf::at_rot([r.s() as f64, r.s() as f64, 0.], [0., 0., r.s() as f64 * 180.]) };
            let from = [0., 0.4, r.f() * 3.][i % 3];
            let g = given(Figure { name: "g".into(), ..Default::default() }, put, from);
            // Some of the scene is in the picture already, a little beside where it is; a figure there takes nothing's place.
            let some: Vec<_> = clip.stage.things.iter().filter(|_| r.below(3) == 0).collect();
            let there: Vec<Given> = some.into_iter().map(|t| {
                let mut x = relay_mesh::Mesh::clone(&t.mesh);
                let by = r.s() * 0.1;
                x.positions = Arc::new(x.positions.iter().map(|p| [p[0] + by, p[1], p[2]]).collect());
                let joints = if r.below(4) == 0 { f.joints.clone() } else { Default::default() };
                given(Figure { mesh: x, joints, ..Default::default() }, put, 0.)
            }).collect();
            let boxes: Vec<[V3; 2]> = there.iter().filter(|o| o.figure.joints.len() < 3).map(|o| { let x = o.stands(); around::boxed(o.figure.mesh.positions.iter().map(|p| x.point(*p))) }).collect();
            let a = around::round(&g, &clip, &there.iter().collect::<Vec<_>>());
            let k = unsafe { level_round(m, (&raw const c).cast(), &g.stands().0, from, &List::of(&boxes), 1 + i as u32 % 3) };
            assert_eq!(a.len(), k.n, "{what} {i}");
            gone += clip.stage.things.len() - a.len();
            for (a, k) in a.iter().zip(k.get()) {
                let said = format!("{what} {i}: {}", a.figure.name);
                assert_eq!(a.figure.name, unsafe { CStr::from_ptr(k.name) }.to_str().unwrap(), "{said}");
                mesh::same(&said, &a.figure.mesh, &mesh::take(&k.mesh));
                assert_eq!((a.mats[0].color.map(f32::to_bits), a.mats[0].rough.to_bits()), (k.color.map(f32::to_bits), k.rough.to_bits()), "{said}");
                assert_eq!(a.carried.is_some(), !k.carried.is_null(), "{said}");
                things += 1;
                faces += a.figure.mesh.faces();
                let Some(x) = &a.carried else { continue };
                carried += 1;
                for j in 0..60 {
                    let t = [r.s() * 4., j as f32 / clip.fps - from, 0., 1e9, -1e9, r.f() * clip.length()][j % 6];
                    assert_eq!(x.place(t).0.map(|v| v.map(f64::to_bits)), unsafe { level_carried(k.carried, t) }.0.map(|v| v.map(f64::to_bits)), "{said}: at {t}");
                    places += 1;
                }
            }
        }
    }
    println!("{things} things round a body alike, {faces} faces; {gone} there already; {carried} carried, {places} places of those");
    assert!(things > 0 && gone > 0 && carried > 0);
}
