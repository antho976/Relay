//! What is worked into a body's skin and drawn on it: its numbers at places of its mesh.
use super::{l, L};
use art::hide::{self, ink, marks, HideRecipe};
use art::tex::field::{Batch, Field, Scene};
use rayon::prelude::*;
use relay_art as art;
use relay_mesh::math::{add, cross, mul, sub, unit, V3};
use std::ffi::c_void;
use std::sync::Arc;

#[repr(C)] #[derive(Clone, Copy)] struct Here { is: [f32; 8], way: V3 }
type Round = ([u32; 3], V3);
#[repr(C)] struct CMarked {
    of: *const marks::Marks, s: f32, skin: L<Here>, charts: usize,
    within: extern "C" fn(&marks::Marks, usize, &Round) -> f32, cover: extern "C" fn(&marks::Marks, usize, f32, f32) -> f32, run: extern "C" fn(&marks::Marks, L<V3>, L<V3>, f32, *mut [f32; 10]),
}
#[repr(C, align(16))] struct CBatch { mem: [u64; 6], px: f32, mat: u32, turned: bool, turn: [f32; 4], p: L<V3>, n: L<V3>, flat: L<[f32; 2]>, uv: L<[f32; 2]>, part: L<u32>, at: L<u32>, of: L<Round>, had: *mut c_void }
#[allow(improper_ctypes)]
extern "C" {
    fn marked_run(h: *const CMarked, is: u32, b: *mut CBatch, out: L<f32>);
    fn batch_open(b: *mut CBatch);
    fn batch_close(b: *mut CBatch);
}
extern "C" fn within(m: &marks::Marks, c: usize, at: &Round) -> f32 { m.charts[c].within(&at.0, &at.1) }
extern "C" fn cover(m: &marks::Marks, c: usize, far: f32, px: f32) -> f32 { m.charts[c].cover(far, px) }
extern "C" fn run(m: &marks::Marks, p: L<V3>, n: L<V3>, px: f32, out: *mut [f32; 10]) { m.run(p.get(), n.get(), px, unsafe { std::slice::from_raw_parts_mut(out, p.n) }) }

#[test]
fn a_skins_marks_are_the_same() {
    use art::engine::Engine;
    use marks::Is::*;
    const ALL: [marks::Is; 20] = [Tall, Red, Dark, Pale, Blue, Brown, Raw, Ink, Nail, Quick, Pore, Grain, Worn, Fair, Flush, Wet, Folded, Netted, Sunk, Drawn];
    let e = Engine::default();
    let r = e.recipe("t.star", "f = Figure('SK_P')\nf.human(kind='human', tris=20000)\nf.done()").unwrap();
    let f = e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}"))[0].figure.clone();
    let human = r.figures[0].human.as_deref();
    let kinds: Vec<HideRecipe> = [("wrinkles", "face"), ("veins", "arms"), ("freckles", "face"), ("moles", "chest"), ("warts", "back"), ("stretchmarks", "belly"), ("pores", "face")].iter().map(|(k, at)| HideRecipe::one(k, at, 0.8, true, 5, Default::default())).collect();
    let mut all = vec![hide::made(&f, &f.mesh, &f.skin, human, &kinds, [1; 32], |_| true).unwrap_or_else(|e| panic!("{}", e.1)), hide::made(&f, &f.mesh, &f.skin, human, &kinds[..2], [4; 32], |i| i % 3 > 0).unwrap_or_else(|e| panic!("{}", e.1)), marks::Marks::named([2; 32])];
    for (at, kind, round) in [("chest", "tattoo", false), ("back", "paint", false), ("chest", "brand", false)] {
        let h = ink::InkRecipe { what: ink::What::Text { text: "Mark".into(), font: String::new() }, at: at.into(), kind: kind.into(), size: None, turn: 20., round, color: None, much: 1., worn: 0.4, glow: 0., both: false, seed: 1, on: vec![], span: Default::default() };
        match ink::made(&f, &f.mesh, &f.skin, human, &h, [3; 32], |_| true) { Ok(m) => all.push(m), Err(e) => println!("{at}: {}", e.1) }
    }
    // Two drawings that lie over each other.
    let both = { let mut one = marks::Marks::named([5; 32]); one.s = 1.; one.charts = all[3].charts.iter().chain(&all[5].charts).cloned().collect(); one };
    all.push(both);
    println!("skins {:?}", all.iter().map(|m| (m.skin.len(), m.charts.len(), m.count())).collect::<Vec<_>>());
    assert!(all.iter().any(|m| !m.charts.is_empty()) && all.iter().any(|m| !m.skin.is_empty()));
    let tris: Vec<[u32; 3]> = (0..f.mesh.faces()).map(|i| { let c = f.mesh.face_offsets[i] as usize; [0, 1, 2].map(|k| f.mesh.corner_verts[c + k]) }).collect();
    let n: usize = all.into_iter().map(|m| {
        let m = Arc::new(m);
        let skin: Vec<Here> = m.skin.iter().map(|h| Here { is: h.is, way: h.way }).collect();
        let cm = CMarked { of: &*m, s: m.s, skin: l(&skin), charts: m.charts.len(), within, cover, run };
        let at = std::ptr::from_ref(&cm) as usize;
        (0..90usize).into_par_iter().map(|round| {
            let cm = at as *const CMarked;
            let px = [0.0002, 0.0008, 0.003, 0.02][round % 4] * (1. + round as f32 * 0.01);
            let count = [256, 7, 1000][round % 3];
            let mut b = Batch { px, ..Default::default() };
            let mut die = round as u32 * 7919 + 13;
            let mut roll = || { die = die.wrapping_mul(1_664_525).wrapping_add(1_013_904_223); (die >> 8) as f32 / 16_777_216. };
            let first = (roll() * tris.len() as f32) as usize;
            for i in 0..count {
                let t = tris[if round % 2 == 0 { (first + i / 4) % tris.len() } else { (roll() * tris.len() as f32) as usize % tris.len() }];
                let (u, v) = { let (u, v) = (roll(), roll()); if u + v > 1. { (1. - u, 1. - v) } else { (u, v) } };
                let w = [1. - u - v, u, v];
                let q = t.map(|k| f.mesh.positions[k as usize]);
                b.p.push(add(add(mul(q[0], w[0]), mul(q[1], w[1])), mul(q[2], w[2])));
                b.n.push(unit(cross(sub(q[1], q[0]), sub(q[2], q[0]))));
                b.of.push((t, w));
            }
            let mut c: CBatch = unsafe { std::mem::zeroed() };
            unsafe { batch_open(&mut c) };
            c.px = px;
            (c.p, c.n, c.of) = (l(&b.p), l(&b.n), l(&b.of));
            // In any order: what one leaves behind is there for the next.
            for k in 0..ALL.len() * 2 {
                let is = (k * 7 + round) % ALL.len();
                let (mut x, mut y) = (vec![0f32; count], vec![7f32; count]);
                Field::Hide { of: Some(m.clone()), is: ALL[is] }.run(&b, &Scene::default(), &mut x);
                unsafe { marked_run(cm, is as u32, &mut c, super::lm(&mut y)) };
                if let Some(i) = (0..count).find(|i| x[*i].to_bits() != y[*i].to_bits()) { panic!("{:?} at {px}, {i}: {} and {}", ALL[is], x[i], y[i]) }
            }
            // Its lists were lent.
            (c.p, c.n, c.of) = Default::default();
            unsafe { batch_close(&mut c) };
            count * ALL.len()
        }).sum::<usize>()
    }).sum();
    println!("{n} numbers of a skin");
}
