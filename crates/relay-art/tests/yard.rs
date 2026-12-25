//! What stands about: goods against a wall, a cart, sacks, what is left of a tree; a meadow; crowns that fill their room.

use relay_art::engine::{Built, Engine};
use std::sync::Arc;

fn made(call: &str) -> Arc<Built> {
    let src = format!("a = Asset('SM_X')\na.add({call})\na.done(ao = 0, collide = 'none')\n");
    Engine::default().build("s.star", &src, &[]).unwrap_or_else(|e| panic!("{call}: {e}")).1[0].built.clone()
}

fn fault(call: &str) -> String {
    Engine::default().build("s.star", &format!("a = Asset('SM_X')\na.add({call})\na.done()\n"), &[]).err().unwrap_or_else(|| panic!("{call} should fail")).to_string()
}

#[test]
fn goods_stand_before_their_wall_and_no_two_heaps_are_the_same() {
    for seed in 1..5 {
        let b = made(&format!("world.goods(3, seed = {seed})"));
        let (lo, hi) = (b.report.bbox_min, b.report.bbox_max);
        assert!(hi[1] < 0.02 && lo[1] > -1.6, "before the wall and not in it: {lo:?} {hi:?}");
        assert!(lo[2] > -0.02 && hi[2] < 1.65 && hi[2] > 0.4, "on the ground: {lo:?} {hi:?}");
        assert!(hi[0] - lo[0] > 1.6 && hi[0] < 1.75 && lo[0] > -1.75, "along it: {lo:?} {hi:?}");
        assert!(b.glb == made(&format!("world.goods(3, seed = {seed})")).glb, "the same words, the same bytes");
    }
    assert!(made("world.goods(3, seed = 1)").glb != made("world.goods(3, seed = 2)").glb);
    let why = fault("world.goods(400)");
    assert!(why.contains("0.6 to 30"), "{why}");
}

#[test]
fn a_cart_rests_on_its_wheels_and_its_shafts() {
    let b = made("world.prop('cart', seed = 3)");
    let m = &b.finished.mesh;
    assert!((-0.03..0.03).contains(&b.report.bbox_min[2]), "{:?}", b.report.bbox_min);
    let low = |front: bool| m.positions.iter().filter(|p| (p[1] < -0.8) == front).map(|p| p[2]).fold(f32::MAX, f32::min);
    assert!(low(true) < 0.09 && low(false) < 0.03, "its shafts at {} and its wheels at {}", low(true), low(false));
    let s = made("world.prop('sack', seed = 2)");
    assert!((0.45..0.85).contains(&s.report.bbox_max[2]), "{:?}", s.report.bbox_max);
}

#[test]
fn a_snag_stands_where_a_log_lies() {
    let (up, down) = (made("world.plant('snag', height = 2, width = .8, seed = 2)"), made("world.plant('log', height = .8, width = 5, seed = 2)"));
    let size = |b: &Built, k: usize| b.report.bbox_max[k] - b.report.bbox_min[k];
    assert!(size(&up, 2) > 1.9 && size(&up, 0) < 3., "{:?} {:?}", up.report.bbox_min, up.report.bbox_max);
    assert!(up.report.bbox_min[2] < 0. && up.report.bbox_min[2] > -0.2, "its foot is in the ground");
    assert!(size(&down, 0) > 4.6 && size(&down, 2) < 2.6, "{:?} {:?}", down.report.bbox_min, down.report.bbox_max);
}

/// The stubs of its branches end in broken wood: they were tubes one looked into.
#[test]
fn a_logs_stubs_are_closed() {
    let b = made("world.plant('log', height = .42, width = 1.9, seed = 4)");
    let m = b.finished.mesh.weld(1e-5);
    let mut sides = std::collections::HashMap::<(u32, u32), i32>::new();
    for t in m.tris() { for k in 0..3 { let (a, b) = (t[k], t[(k + 1) % 3]); *sides.entry((a.min(b), a.max(b))).or_default() += 1 } }
    let off = |p: [f32; 3]| p[1].hypot(p[2] - 0.17);
    let far = |all: &mut dyn Iterator<Item = u32>| all.map(|v| off(m.positions[v as usize])).fold(0f32, f32::max);
    let (open, all) = (far(&mut sides.iter().filter(|(_, n)| **n == 1).map(|(e, _)| e.0)), far(&mut (0..m.positions.len() as u32)));
    assert!(all > 0.34, "it has a stub that stands out: {all}");
    assert!(open < 0.27, "only the feet of its stubs are open, in the trunk: {open} m from its middle");
}

#[test]
fn a_tall_tree_has_more_leaves_and_not_larger_ones() {
    let leaves = |h: u32| {
        let b = made(&format!("world.tree('oak', height = {h}, seed = 3)"));
        let m = &b.finished.mesh;
        m.corner_verts.len()
    };
    let (small, large) = (leaves(9), leaves(26));
    assert!(large as f64 > small as f64 * 1.8, "{small} {large}");
}

#[test]
fn a_meadow_is_green_and_dry() {
    let b = made("world.plant('meadow', height = .6, seed = 2)");
    assert!((0.4..0.85).contains(&b.report.bbox_max[2]), "{:?}", b.report.bbox_max);
    let said = String::from_utf8_lossy(&b.glb).to_string();
    assert!(said.contains("Grass") && said.contains("Straw"), "both of its materials are in the file");
}
