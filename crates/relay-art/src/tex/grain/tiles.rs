//! What each fine tile looks like: the last millimetre of a stuff, at its true size.

use super::plot::{dome, each, ease, weave, Plane, Plot, Strokes, Weave, MM};

/// Several planes as one, pixel by pixel.
macro_rules! put {
    // Stronger or weaker than it was drawn, all of it alike.
    ($p:ident, $by:literal, |$i:ident| $h:expr, $tone:expr, $rough:expr) => { put!($p, |$i| $by * ($h), $by * ($tone), $rough) };
    ($p:ident, |$i:ident| $h:expr, $tone:expr, $rough:expr) => {{
        let h = each(|$i| $h);
        let tone = each(|$i| $tone);
        let rough = each(|$i| { let _ = $i; $rough });
        ($p.h, $p.tone, $p.rough) = (h, tone, rough);
    }};
}

/// The whole tile `by` times as strong as it was drawn.
fn stronger(p: &mut Plot, by: f32) {
    p.h.iter_mut().chain(p.tone.iter_mut()).for_each(|x| *x *= by);
}

fn lines(n: usize, long: [f32; 2], wide: [f32; 2], lean: f32, salt: u32) -> Strokes {
    Strokes { n, long: long.map(|x| x * MM), wide: wide.map(|x| x * MM), lean, bend: 0.03, salt }
}

/// Dust and nicks in any way: what nearly every hard surface has, `n` of them.
fn hairs(p: &Plot, n: usize, long: f32, salt: u32) -> Plane {
    p.strokes(lines(n, [long * 0.15, long], [0.02, 0.09], 9., salt), None)
}

// ------------------------------------------------------------------ wood

pub fn oak(p: &mut Plot) {
    // Wide pores lie in the wood of each spring, long dark grooves; between them close fibres and pale rays.
    let bands = p.cloud([90. * MM, 5. * MM], 2, 0.5, 0.3, 1);
    let likely = each(|i| 0.10 + 0.90 * ease(-0.1, 0.9, bands[i]));
    let pores = p.strokes(lines(1500, [3., 16.], [0.14, 0.36], 0.012, 2), Some(&likely));
    let small = p.strokes(lines(2600, [1., 6.], [0.08, 0.16], 0.015, 3), None);
    let rays = p.strokes(lines(420, [1.5, 6.], [0.12, 0.30], 0.03, 4), None);
    let fibre = p.cloud([14. * MM, 0.34 * MM], 3, 0.75, 0., 5);
    let wool = p.cloud([3. * MM, 0.8 * MM], 3, 0.6, 0.2, 6);
    put!(p, |i| -0.10 * MM * pores[i] - 0.03 * MM * small[i] + 0.0055 * MM * fibre[i] + 0.004 * MM * wool[i],
        -0.62 * pores[i] - 0.27 * small[i] + 0.16 * rays[i] + 0.060 * fibre[i] + 0.025 * wool[i] + 0.05 * bands[i].clamp(-1., 1.),
        0.16 * pores[i] + 0.05 * small[i] - 0.07 * rays[i] + 0.030 * fibre[i]);
    stronger(p, 1.7);
}

pub fn fine_wood(p: &mut Plot) {
    // Walnut, mahogany: short pores spread evenly, ribbons that shine one way and the other.
    let pores = p.strokes(lines(2600, [1.5, 7.], [0.09, 0.20], 0.03, 2), None);
    let fibre = p.cloud([10. * MM, 0.22 * MM], 3, 0.75, 0., 5);
    let ribbon = p.cloud([26. * MM, 2.4 * MM], 3, 0.6, 0.4, 6);
    put!(p, |i| -0.07 * MM * pores[i] + 0.0035 * MM * fibre[i],
        -0.54 * pores[i] + 0.065 * fibre[i] + 0.05 * ribbon[i], 0.14 * pores[i] + 0.03 * fibre[i] - 0.03 * ribbon[i]);
    stronger(p, 1.7);
}

pub fn pine(p: &mut Plot) {
    // No pores: straight close fibres, the hard ones a little proud, a resin line here and there. Nothing in it is
    // both long and broad: where two pieces of a plank meet, such streaks would stop short.
    let fibre = p.cloud([11. * MM, 0.24 * MM], 3, 0.74, 0., 5);
    let hard = p.cloud([18. * MM, 0.62 * MM], 2, 0.6, 0.2, 7);
    let resin = p.strokes(lines(420, [0.8, 4.5], [0.06, 0.13], 0.01, 8), None);
    let torn = p.strokes(lines(460, [0.8, 5.], [0.05, 0.15], 0.03, 9), None);
    put!(p, |i| 0.0045 * MM * fibre[i] + 0.006 * MM * hard[i].max(0.) - 0.03 * MM * torn[i],
        0.055 * fibre[i] - 0.030 * hard[i] - 0.24 * resin[i] - 0.13 * torn[i], 0.035 * fibre[i] - 0.03 * hard[i] + 0.10 * torn[i]);
    stronger(p, 1.7);
}

pub fn weathered_wood(p: &mut Plot) {
    // The soft wood washed out between hard ridges, checked along the grain.
    let ridge = p.cloud([60. * MM, 1.1 * MM], 4, 0.72, 0.25, 1);
    let fibre = p.cloud([12. * MM, 0.3 * MM], 3, 0.8, 0., 2);
    let checks = p.strokes(lines(520, [4., 30.], [0.12, 0.55], 0.02, 3), None);
    put!(p, |i| 0.055 * MM * ridge[i] + 0.010 * MM * fibre[i] - 0.30 * MM * checks[i],
        0.085 * ridge[i] + 0.055 * fibre[i] - 0.55 * checks[i], 0.04 * fibre[i] + 0.12 * checks[i]);
    stronger(p, 1.6);
}

pub fn endgrain(p: &mut Plot) {
    // Wood sawn across: open tubes in arcs, rays across them, the marks of the saw.
    let rings = p.cloud([60. * MM, 2.6 * MM], 2, 0.5, 0.3, 1);
    let likely = each(|i| 0.40 + 0.60 * ease(-0.4, 0.9, rings[i]));
    let holes = p.strokes(lines(9000, [0.16, 0.34], [0.14, 0.30], 0.5, 2), Some(&likely));
    let q = Plot::new([p.wide, p.long], p.seed ^ 91);
    let up = { let s = q.strokes(lines(900, [2., 9.], [0.05, 0.13], 0.03, 3), None); each(|i| s[i % super::SIDE * super::SIDE + i / super::SIDE]) };
    let saw = { let s = q.cloud([40. * MM, 0.5 * MM], 3, 0.7, 0.1, 4); each(|i| s[i % super::SIDE * super::SIDE + i / super::SIDE]) };
    let rough = p.cloud([0.35 * MM, 0.35 * MM], 3, 0.7, 0., 6);
    put!(p, |i| -0.10 * MM * holes[i] + 0.012 * MM * saw[i] + 0.012 * MM * rough[i],
        -0.40 * holes[i] + 0.12 * up[i] - 0.03 * rings[i] + 0.04 * saw[i] + 0.05 * rough[i], 0.10 * holes[i] - 0.06 * up[i] + 0.03 * rough[i]);
}

pub fn bark(p: &mut Plot) {
    let flake = p.cloud([5. * MM, 2.2 * MM], 5, 0.72, 0.6, 1);
    let cracks = p.strokes(lines(700, [2., 14.], [0.12, 0.6], 0.25, 2), None);
    let dust = p.cloud([0.6 * MM, 0.4 * MM], 3, 0.8, 0., 3);
    put!(p, |i| 0.14 * MM * flake[i] - 0.30 * MM * cracks[i] + 0.018 * MM * dust[i],
        0.09 * flake[i] - 0.40 * cracks[i] + 0.07 * dust[i], 0.05 * cracks[i] + 0.02 * dust[i]);
}

// ------------------------------------------------------------------ metal

pub fn brushed(p: &mut Plot) {
    // Ground and drawn: lines all one way, no two as deep.
    let lie = p.cloud([70. * MM, 0.16 * MM], 4, 0.8, 0., 1);
    let cuts = p.strokes(lines(1500, [6., 45.], [0.03, 0.12], 0.012, 2), None);
    let hair = hairs(p, 160, 11., 3);
    // The shine changes from line to line and never along one: short patches of it look like fur, the more so
    // in Unreal, which stops following reflections at a roughness of 0.4.
    let bands = p.cloud([100. * MM, 0.7 * MM], 4, 0.72, 0., 4);
    put!(p, |i| 0.0016 * MM * lie[i] - 0.0075 * MM * cuts[i] - 0.007 * MM * hair[i],
        0.018 * lie[i] - 0.05 * cuts[i] + 0.05 * hair[i], 0.022 * lie[i] + 0.08 * cuts[i] + 0.06 * hair[i] + 0.026 * bands[i]);
}

pub fn polished(p: &mut Plot) {
    // Rubbed smooth by hands and cloth: hairlines every way, a faint haze, a nick or two.
    let hair = hairs(p, 1100, 9., 1);
    let fine = hairs(p, 3200, 4., 2);
    let haze = p.cloud([4. * MM, 4. * MM], 5, 0.66, 0.15, 3);
    let nicks = p.pits(90, [0.12 * MM, 0.45 * MM], 4);
    let soft = p.cloud([2.2 * MM, 2.2 * MM], 3, 0.55, 0.3, 5);
    put!(p, |i| -0.0055 * MM * hair[i] - 0.002 * MM * fine[i] - 0.030 * MM * nicks[i] + 0.0014 * MM * soft[i],
        0.022 * hair[i] - 0.22 * nicks[i] + 0.008 * haze[i], 0.05 * hair[i] + 0.025 * fine[i] + 0.12 * nicks[i] + 0.009 * haze[i]);
}

pub fn forged(p: &mut Plot) {
    // Fire scale on beaten iron: a close grain, plates of scale with edges, pits where some fell out.
    let skin = p.cloud([1.5 * MM, 1.5 * MM], 5, 0.72, 0.5, 1);
    let warp = p.cloud([2.4 * MM, 2.4 * MM], 3, 0.6, 0., 2);
    let plates = p.cells([3.2 * MM, 3.2 * MM], Some((&warp, &skin, 0.22)), 3);
    let pits = p.pits(700, [0.14 * MM, 0.5 * MM], 4);
    let hair = hairs(p, 380, 8., 5);
    put!(p, |i| 0.017 * MM * skin[i] + 0.012 * MM * ease(0., 0.10, plates[i][1]) * (0.3 + plates[i][2]) - 0.075 * MM * pits[i] - 0.006 * MM * hair[i],
        0.050 * skin[i] + 0.10 * (plates[i][2] - 0.5) - 0.30 * pits[i] + 0.17 * hair[i],
        -0.030 * skin[i] + 0.13 * (plates[i][2] - 0.5) + 0.14 * pits[i] - 0.10 * hair[i]);
}

pub fn cast(p: &mut Plot) {
    // The sand of the mould, all over it.
    let sand = p.cells([0.55 * MM, 0.55 * MM], None, 1);
    let lumps = p.cloud([1.8 * MM, 1.8 * MM], 4, 0.65, 0.3, 2);
    let pits = p.pits(260, [0.3 * MM, 0.8 * MM], 4);
    put!(p, |i| 0.035 * MM * (1. - sand[i][0]) * (0.4 + sand[i][2]) + 0.014 * MM * lumps[i] - 0.12 * MM * pits[i],
        0.12 * (0.5 - sand[i][0]) + 0.05 * (sand[i][2] - 0.5) + 0.03 * lumps[i] - 0.30 * pits[i], 0.06 * (sand[i][0] - 0.5) + 0.12 * pits[i]);
}

pub fn tarnish(p: &mut Plot) {
    // Old brass and bronze: a film gone in specks and small stains, hairlines bright through it. Its cloud hardly touches the
    // shine: off a highlight a metal is as bright as its roughness to the fourth, and a faint cloud there is camouflage.
    let film = p.cloud([2.6 * MM, 2.6 * MM], 6, 0.72, 0.25, 1);
    let specks = p.pits(2600, [0.07 * MM, 0.30 * MM], 2);
    let hair = hairs(p, 700, 10., 3);
    let soft = p.cloud([1.7 * MM, 1.7 * MM], 3, 0.55, 0.3, 5);
    put!(p, |i| 0.0024 * MM * soft[i] - 0.014 * MM * specks[i] - 0.006 * MM * hair[i],
        0.030 * film[i] - 0.26 * specks[i] + 0.10 * hair[i], -0.010 * film[i] + 0.15 * specks[i] - 0.03 * hair[i]);
}

pub fn rust(p: &mut Plot) {
    // Grown crust: grains on grains, dark holes between them, powder on what stands proud.
    let warp = p.cloud([1.1 * MM, 1.1 * MM], 4, 0.7, 0.4, 1);
    let warp2 = p.cloud([1.1 * MM, 1.1 * MM], 4, 0.7, 0.4, 2);
    let big = p.cells([1.15 * MM, 1.15 * MM], Some((&warp, &warp2, 0.24)), 3);
    let small = p.cells([0.36 * MM, 0.36 * MM], Some((&warp2, &warp, 0.30)), 4);
    let lumps = p.cloud([3.4 * MM, 3.4 * MM], 5, 0.7, 0.6, 5);
    let pits = p.pits(520, [0.2 * MM, 0.8 * MM], 6);
    let dust = p.cloud([0.3 * MM, 0.3 * MM], 2, 0.8, 0., 7);
    let grain = each(|i| 0.55 * (1. - big[i][0]) * (0.5 + big[i][2]) + 0.30 * (1. - small[i][0]) * (0.4 + small[i][2]) + 0.11 * lumps[i] - 0.65 * pits[i]);
    put!(p, |i| 0.165 * MM * grain[i] + 0.007 * MM * dust[i],
        0.42 * (grain[i] - 0.38) + 0.13 * (big[i][2] - 0.5) + 0.14 * (small[i][2] - 0.5) + 0.05 * dust[i] - 0.12 * pits[i], 0.06 * (grain[i] - 0.4));
}

pub fn verdigris(p: &mut Plot) {
    // Copper's own crust: powdery, cracked into flakes, thin where it was rubbed.
    let a = p.cloud([0.9 * MM, 0.9 * MM], 5, 0.74, 0.5, 1);
    let b = p.cloud([0.9 * MM, 0.9 * MM], 5, 0.74, 0.5, 2);
    let flakes = p.cells([1.3 * MM, 1.3 * MM], Some((&a, &b, 0.20)), 3);
    let grains = p.cells([0.26 * MM, 0.26 * MM], Some((&b, &a, 0.2)), 4);
    let pits = p.pits(420, [0.14 * MM, 0.45 * MM], 6);
    put!(p, |i| 0.030 * MM * ease(0., 0.22, flakes[i][1]) + 0.026 * MM * a[i] + 0.032 * MM * (1. - grains[i][0]) - 0.10 * MM * pits[i],
        0.10 * (ease(0., 0.22, flakes[i][1]) - 0.7) + 0.075 * a[i] + 0.12 * (0.5 - grains[i][0]) + 0.12 * (flakes[i][2] - 0.5) - 0.34 * pits[i], 0.03 * b[i]);
}

// ------------------------------------------------------------------ leather and cloth

pub fn leather(p: &mut Plot) {
    // Pebbles of the hide, no two alike, with creases round them, finer lines on them and pores.
    let a = p.cloud([3.2 * MM, 3.2 * MM], 2, 0.45, 0., 1);
    let b = p.cloud([3.2 * MM, 3.2 * MM], 2, 0.45, 0., 2);
    let big = p.cells([1.00 * MM, 0.78 * MM], Some((&a, &b, 0.28)), 3);
    let small = p.cells([0.44 * MM, 0.36 * MM], Some((&b, &a, 0.28)), 4);
    let pores = p.pits(700, [0.10 * MM, 0.24 * MM], 5);
    let folds = p.strokes(Strokes { bend: 0.10, ..lines(130, [2.5, 9.], [0.14, 0.34], 0.8, 6) }, None);
    let grit = p.cloud([0.30 * MM, 0.30 * MM], 3, 0.7, 0., 7);
    let crease = each(|i| ease(0., 0.42, big[i][1]));
    let line = each(|i| ease(0., 0.30, small[i][1]));
    put!(p, |i| 0.078 * MM * crease[i] * (0.75 + 0.5 * big[i][2]) + 0.020 * MM * line[i] + 0.018 * MM * a[i] - 0.06 * MM * pores[i] - 0.09 * MM * folds[i] + 0.0035 * MM * grit[i],
        0.17 * (crease[i] - 0.8) + 0.05 * (line[i] - 0.8) + 0.06 * (big[i][2] - 0.5) - 0.16 * pores[i] - 0.12 * folds[i] + 0.015 * grit[i],
        -0.17 * (crease[i] - 0.8) - 0.05 * (line[i] - 0.8) + 0.10 * pores[i] + 0.025 * grit[i]);
}

pub fn suede(p: &mut Plot) {
    // A nap: short fibres laid over in patches, this way and that.
    let nap = p.strokes(Strokes { bend: 0.2, ..lines(16000, [0.4, 1.6], [0.03, 0.08], 9., 1) }, None);
    let lie = p.cloud([4. * MM, 4. * MM], 5, 0.68, 0.6, 2);
    let fuzz = p.cloud([0.4 * MM, 0.4 * MM], 3, 0.75, 0.4, 3);
    put!(p, |i| 0.040 * MM * nap[i] + 0.016 * MM * fuzz[i], 0.20 * (nap[i] - 0.3) + 0.055 * lie[i] + 0.05 * fuzz[i], 0.02 * lie[i]);
}

/// Loose ends standing out of a thread.
fn fuzz(p: &mut Plot, n: usize, long: f32, bold: f32) {
    let s = p.strokes(Strokes { bend: 0.25, ..lines(n, [long * 0.3, long], [0.018, 0.035], 9., 88) }, None);
    p.h.iter_mut().zip(&s).for_each(|(h, s)| *h += bold * 0.03 * MM * s);
    p.tone.iter_mut().zip(&s).for_each(|(t, s)| *t += bold * 0.16 * s);
}

pub fn linen(p: &mut Plot) {
    // Threads thick and thin, a little apart.
    weave(p, &Weave { n: [80, 80], up: &|i, j| (i + j) % 2 == 0, fill: [0.92, 0.95], deep: 0.17 * MM, wild: 1., twist: 0.5, fibre: 1., warp: 0.02 });
    fuzz(p, 500, 3., 0.8);
    stronger(p, 1.6);
}

pub fn cotton(p: &mut Plot) {
    weave(p, &Weave { n: [96, 96], up: &|i, j| (i + j) % 2 == 0, fill: [1.0, 1.02], deep: 0.10 * MM, wild: 0.45, twist: 0.8, fibre: 0.9, warp: 0.01 });
    fuzz(p, 420, 1.8, 0.6);
    stronger(p, 1.6);
}

pub fn canvas(p: &mut Plot) {
    weave(p, &Weave { n: [44, 44], up: &|i, j| (i + j) % 2 == 0, fill: [1.0, 1.04], deep: 0.30 * MM, wild: 0.65, twist: 0.9, fibre: 1.1, warp: 0.01 });
    fuzz(p, 420, 3., 1.);
    stronger(p, 1.6);
}

pub fn twill(p: &mut Plot) {
    weave(p, &Weave { n: [84, 84], up: &|i, j| (i + j) % 4 < 2, fill: [1.04, 1.0], deep: 0.13 * MM, wild: 0.4, twist: 0.7, fibre: 0.9, warp: 0.02 });
    fuzz(p, 300, 2., 0.6);
    stronger(p, 1.6);
}

pub fn denim(p: &mut Plot) {
    // Three over, one under: dyed warp, and the white weft seen between.
    weave(p, &Weave { n: [72, 81], up: &|i, j| (i + j) % 3 != 0, fill: [1.06, 0.98], deep: 0.19 * MM, wild: 0.7, twist: 0.6, fibre: 1.1, warp: -0.17 });
    fuzz(p, 420, 2.4, 1.);
    stronger(p, 1.6);
}

pub fn wool(p: &mut Plot) {
    weave(p, &Weave { n: [44, 44], up: &|i, j| (i + j) % 4 < 2, fill: [1.15, 1.12], deep: 0.24 * MM, wild: 0.9, twist: 0.8, fibre: 1.5, warp: 0.02 });
    fuzz(p, 5200, 5., 1.5);
    stronger(p, 1.6);
}

pub fn felt(p: &mut Plot) {
    let a = p.strokes(Strokes { bend: 0.3, ..lines(12000, [2., 7.], [0.04, 0.10], 9., 1) }, None);
    let b = p.cloud([1.6 * MM, 1.6 * MM], 5, 0.7, 0.6, 2);
    put!(p, |i| 0.07 * MM * a[i] + 0.03 * MM * b[i], 0.22 * (a[i] - 0.45) + 0.04 * b[i], 0.);
}

pub fn satin(p: &mut Plot) {
    // Long floats side by side: one lies over seven before it dives.
    weave(p, &Weave { n: [80, 160], up: &|i, j| (j + 3 * i) % 8 != 0, fill: [1.1, 0.9], deep: 0.030 * MM, wild: 0.35, twist: 0., fibre: 0.7, warp: 0.01 });
    p.tone.iter_mut().for_each(|t| *t *= 0.45);
}

pub fn silk(p: &mut Plot) {
    // Reeled threads without twist, close and flat, and across them the slubs of thicker ones: long, thin, and each shines.
    weave(p, &Weave { n: [128, 104], up: &|i, j| (i + j) % 2 == 0, fill: [1.02, 1.06], deep: 0.035 * MM, wild: 0.55, twist: 0., fibre: 0.6, warp: 0.015 });
    let slubs = p.strokes(Strokes { bend: 0.02, ..lines(46, [4., 15.], [0.12, 0.34], 0.03, 7) }, None);
    p.tone.iter_mut().for_each(|t| *t *= 0.6);
    p.h.iter_mut().zip(&slubs).for_each(|(h, s)| *h += 0.05 * MM * s);
}

pub fn velvet(p: &mut Plot) {
    let pile = p.cells([0.20 * MM, 0.20 * MM], None, 1);
    let lie = p.cloud([5. * MM, 5. * MM], 5, 0.68, 0.8, 2);
    put!(p, |i| 0.020 * MM * (1. - pile[i][0]), 0.20 * (0.45 - pile[i][0]) + 0.022 * lie[i] + 0.06 * (pile[i][2] - 0.5), 0.);
}

pub fn knit(p: &mut Plot) {
    // Rows of Vs, each half a loop of two-ply yarn. Its ribs run along the tile.
    let (nx, ny) = (16i32, 12i32);
    let seed = p.seed;
    let got: Vec<[f32; 3]> = {
        let f = |i: usize| -> [f32; 3] {
            let n = super::SIDE;
            let (x, y) = (((i % n) as f32 + 0.5) / n as f32 * nx as f32, ((i / n) as f32 + 0.5) / n as f32 * ny as f32);
            let sway = 0.10 * crate::tex::noise::smooth([x * 0.5, y * 0.5, 0.5], seed ^ 5, [nx / 2, ny / 2, 0]);
            let (x, y) = (x + sway, y + 0.6 * sway);
            let across = y - y.floor() - 0.5;
            let side = if across < 0. { -1. } else { 1. };
            let q = across.abs() * 2.;
            // Each leg leans out from the middle of the V, and lies over the end of the one behind it.
            let mut best = [0f32; 3];
            for back in 0..4 {
                let t = x - x.floor() + back as f32 - 1.;
                let own = x.floor() as i32 - back + 1;
                if !(-0.2..1.25).contains(&t) { continue }
                let s = (t + 0.2) / 1.45;
                let line = 0.13 + 0.70 * s;
                let k = (q - line) / 0.40;
                let h = dome(k) * (0.62 + 0.38 * dome(s * 2. - 1.)) + 0.22 * (1. - s) - 0.11;
                if h > best[0] && k.abs() < 1. {
                    // Two plies twisted, and fibres in them.
                    let turn = t * 2.6 + side * k * 0.85;
                    let ply = turn - turn.floor();
                    let ply = 4. * ply * (1. - ply);
                    let f = crate::tex::noise::smooth([t * 5. + k * 3., k * 7. + own as f32 * 3.1, y.floor() * 5.7 + side], seed ^ 9, [0; 3]);
                    best = [h * (0.86 + 0.14 * ply), ply, f];
                }
            }
            let deep = ease(0., 0.75, best[0]);
            [0.75 * MM * best[0] + 0.05 * MM * best[2], 0.42 * (deep - 0.75) + 0.10 * (best[1] - 0.6) + 0.10 * best[2], 0.]
        };
        (0..super::SIDE * super::SIDE).map(f).collect()
    };
    put!(p, |i| got[i][0], got[i][1], got[i][2]);
    fuzz(p, 2600, 6., 1.6);
}

/// Mail: each ring through the four next to it, a row leaning one way and the next the other, each shut with a rivet.
pub fn mail(p: &mut Plot) {
    let (nx, ny) = (6i32, 10i32);
    let seed = p.seed;
    let (px, py) = (p.long / nx as f32, p.wide / ny as f32);
    // Radius to the middle of the wire, half the wire, and how a ring leans: its cosine and sine. Each reaches well into the rows
    // above and below it: rings that only touch are a net of six-sided holes.
    let (big, wire, c, s) = (4.7 * MM, 0.80 * MM, 0.90f32, 0.436f32);
    let got: Vec<[f32; 3]> = (0..super::SIDE * super::SIDE).map(|i| {
        let n = super::SIDE;
        let (x, y) = (((i % n) as f32 + 0.5) / n as f32 * p.long, ((i / n) as f32 + 0.5) / n as f32 * p.wide);
        let (cx, cy) = ((x / px).floor() as i32, (y / py).floor() as i32);
        let mut best = [-3.0 * MM, -0.62, 0.];
        for row in cy - 2..=cy + 2 {
            for col in cx - 1..=cx + 1 {
                let k = crate::tex::noise::hash(col.rem_euclid(nx), row.rem_euclid(ny), 3, seed);
                let r = |b: u32| ((k >> b) & 255) as f32 / 255. - 0.5;
                let odd = row.rem_euclid(2) == 1;
                let at = [(col as f32 + if odd { 1. } else { 0.5 } + 0.05 * r(0)) * px, (row as f32 + 0.5 + 0.05 * r(8)) * py];
                let (dx, dy) = (x - at[0], y - at[1]);
                let up = if odd { 1. } else { -1. };
                let far = (dx * dx + (dy / c) * (dy / c)).sqrt();
                // Flattened where its ends lap, with a rivet's head there.
                let lap = { let (ax, ay) = (dx - big * 0.7 * if r(16) > 0. { 1. } else { -1. }, dy + big * 0.68 * c * up); ax * ax + ay * ay };
                let w = wire * (1. + 0.45 * ease(1.5 * MM * MM * 1.6, 0., lap));
                let q = (far - big) / w;
                if q.abs() >= 1. { continue }
                let head = 0.42 * MM * ease(0.36 * MM * MM, 0.10 * MM * MM, lap);
                let h = up * s * dy / c + wire * dome(q) + head + 0.12 * MM * r(4);
                if h > best[0] { best = [h, 0.10 + 0.20 * dome(q) - 0.10 * (1. - ease(-1.6 * MM, 1.2 * MM, h)) - 0.38 * (1. - dome(q)).powf(1.5) + 0.10 * r(20), 0.05 * r(12)] }
            }
        }
        best
    }).collect();
    put!(p, |i| 0.8 * got[i][0], got[i][1], got[i][2]);
}

pub fn rope(p: &mut Plot) {
    let a = p.strokes(Strokes { bend: 0.05, ..lines(3000, [8., 34.], [0.06, 0.20], 0.10, 1) }, None);
    let b = p.cloud([24. * MM, 0.5 * MM], 3, 0.7, 0.1, 2);
    put!(p, |i| 0.10 * MM * a[i] + 0.03 * MM * b[i], 0.30 * (a[i] - 0.5) + 0.05 * b[i], 0.);
    fuzz(p, 260, 9., 1.6);
}

pub fn hair(p: &mut Plot) {
    let a = p.strokes(Strokes { bend: 0.02, ..lines(2600, [20., 60.], [0.07, 0.16], 0.03, 1) }, None);
    let b = p.cloud([50. * MM, 0.5 * MM], 3, 0.7, 0.1, 2);
    put!(p, |i| 0.045 * MM * a[i] + 0.010 * MM * b[i], 0.26 * (a[i] - 0.55) + 0.05 * b[i], -0.06 * (a[i] - 0.5));
}

// ------------------------------------------------------------------ what lives

pub fn skin(p: &mut Plot) {
    // Fine furrows that cross and make small lozenges, finer ones in them, a pore where some meet.
    let a = p.cloud([3. * MM, 3. * MM], 4, 0.6, 0.3, 1);
    let b = p.cloud([3. * MM, 3. * MM], 4, 0.6, 0.3, 2);
    let big = p.cells([0.95 * MM, 0.70 * MM], Some((&a, &b, 0.30)), 3);
    let small = p.cells([0.42 * MM, 0.36 * MM], Some((&b, &a, 0.25)), 4);
    let pores = p.pits(1150, [0.12 * MM, 0.24 * MM], 5);
    let grit = p.cloud([0.22 * MM, 0.22 * MM], 2, 0.7, 0., 7);
    let one = each(|i| ease(0., 0.26, big[i][1]));
    let two = each(|i| ease(0., 0.24, small[i][1]));
    put!(p, |i| 0.036 * MM * one[i] + 0.016 * MM * two[i] - 0.090 * MM * pores[i] + 0.0012 * MM * grit[i] + 0.006 * MM * a[i],
        0.045 * (one[i] - 0.8) + 0.018 * (two[i] - 0.8) - 0.24 * pores[i] + 0.02 * b[i], -0.22 * (one[i] - 0.8) - 0.09 * (two[i] - 0.8) + 0.22 * pores[i] + 0.04 * grit[i]);
}

pub fn bone(p: &mut Plot) {
    // Along it: short fine canals, open where it dried, hairline cracks.
    let canals = p.strokes(lines(3400, [0.3, 2.4], [0.05, 0.14], 0.10, 1), None);
    let cracks = p.strokes(Strokes { bend: 0.04, ..lines(46, [6., 24.], [0.04, 0.10], 0.07, 2) }, None);
    let soft = p.cloud([5. * MM, 2.6 * MM], 3, 0.55, 0.3, 3);
    let holes = p.pits(120, [0.12 * MM, 0.28 * MM], 4);
    put!(p, |i| -0.018 * MM * canals[i] - 0.05 * MM * cracks[i] - 0.08 * MM * holes[i] + 0.010 * MM * soft[i],
        -0.17 * canals[i] - 0.34 * cracks[i] - 0.36 * holes[i] + 0.025 * soft[i], 0.09 * canals[i] + 0.08 * cracks[i] + 0.035 * soft[i]);
}

pub fn leaf(p: &mut Plot) {
    let a = p.cloud([2. * MM, 2. * MM], 3, 0.6, 0.2, 1);
    let net = p.cells([1.5 * MM, 1.2 * MM], Some((&a, &a, 0.1)), 2);
    let small = p.cells([0.36 * MM, 0.34 * MM], None, 3);
    put!(p, |i| 0.040 * MM * ease(0., 0.3, net[i][1]) + 0.012 * MM * (1. - small[i][0]),
        -0.12 * (ease(0., 0.2, net[i][1]) - 0.8) + 0.05 * (0.5 - small[i][0]) + 0.05 * (net[i][2] - 0.5), 0.05 * (small[i][0] - 0.5));
}

pub fn moss(p: &mut Plot) {
    let a = p.strokes(Strokes { bend: 0.2, ..lines(9000, [0.8, 2.6], [0.10, 0.26], 9., 1) }, None);
    let b = p.cloud([2.4 * MM, 2.4 * MM], 4, 0.7, 0.5, 2);
    put!(p, |i| 0.28 * MM * a[i] + 0.10 * MM * b[i], 0.50 * (a[i] - 0.45) + 0.07 * b[i], 0.);
}

// ------------------------------------------------------------------ stone and earth

pub fn limestone(p: &mut Plot) {
    // Small round grains stuck together, bits of shell, holes where some fell out.
    let a = p.cloud([1.6 * MM, 1.6 * MM], 5, 0.7, 0.5, 1);
    let b = p.cloud([1.6 * MM, 1.6 * MM], 5, 0.7, 0.5, 2);
    let grain = p.cells([0.62 * MM, 0.62 * MM], Some((&a, &b, 0.16)), 3);
    let shell = p.strokes(Strokes { bend: 0.22, ..lines(260, [0.8, 3.2], [0.12, 0.34], 9., 4) }, None);
    let holes = p.pits(520, [0.18 * MM, 0.8 * MM], 5);
    let large = p.pits(11, [0.7 * MM, 2.2 * MM], 7);
    let holes = each(|i| holes[i].max(large[i]));
    let dust = p.cloud([0.3 * MM, 0.3 * MM], 2, 0.8, 0., 6);
    put!(p, 1.9, |i| 0.050 * MM * (1. - grain[i][0]) * (0.4 + grain[i][2]) + 0.034 * MM * a[i] + 0.03 * MM * shell[i] - 0.20 * MM * holes[i] + 0.006 * MM * dust[i],
        0.11 * (grain[i][2] - 0.5) + 0.10 * (0.5 - grain[i][0]) + 0.045 * a[i] + 0.12 * shell[i] - 0.34 * holes[i] + 0.03 * dust[i], 0.03 * b[i] - 0.10 * shell[i]);
}

pub fn sandstone(p: &mut Plot) {
    // Sand, each grain of its own colour, some of them bright quartz.
    let a = p.cloud([2. * MM, 1.2 * MM], 5, 0.7, 0.4, 1);
    let grain = p.cells([0.36 * MM, 0.36 * MM], None, 3);
    let holes = p.pits(700, [0.2 * MM, 0.55 * MM], 5);
    put!(p, 1.7, |i| 0.085 * MM * dome(grain[i][0] * 1.15) * (0.55 + 0.6 * grain[i][2]) + 0.034 * MM * a[i] - 0.13 * MM * holes[i],
        0.26 * (grain[i][2] - 0.5) + 0.16 * (0.45 - grain[i][0]) + 0.04 * a[i] - 0.26 * holes[i], if grain[i][2] > 0.93 { -0.34 } else { 0.03 * a[i] });
}

pub fn granite(p: &mut Plot) {
    // Crystals broken across: each a small flat face of its own lean, mica bright among them.
    let a = p.cloud([1.8 * MM, 1.8 * MM], 4, 0.65, 0.3, 1);
    let b = p.cloud([1.8 * MM, 1.8 * MM], 4, 0.65, 0.3, 2);
    let big = p.cells([2.7 * MM, 2.7 * MM], Some((&a, &b, 0.18)), 3);
    let small = p.cells([0.95 * MM, 0.95 * MM], Some((&b, &a, 0.18)), 4);
    let grit = p.cloud([0.35 * MM, 0.35 * MM], 3, 0.75, 0., 5);
    let mica = each(|i| if small[i][2] > 0.86 { ease(0., 0.12, small[i][1]) } else { 0. });
    put!(p, 1.6, |i| 0.050 * MM * big[i][0] * (big[i][2] - 0.5) * 2. + 0.030 * MM * small[i][0] * (small[i][2] - 0.3) + 0.016 * MM * ease(0., 0.12, big[i][1]) + 0.008 * MM * grit[i],
        0.24 * (big[i][2] - 0.5) + 0.15 * (small[i][2] - 0.5) + 0.06 * (ease(0., 0.12, big[i][1]) - 0.9) - 0.30 * mica[i] + 0.02 * grit[i], 0.12 * (big[i][2] - 0.5) - 0.34 * mica[i] + 0.02 * grit[i]);
}

pub fn marble(p: &mut Plot) {
    // Sugar: small crystals that catch the light one by one, under a polish with hairlines.
    let a = p.cloud([1.4 * MM, 1.4 * MM], 4, 0.65, 0.3, 1);
    let b = p.cloud([1.4 * MM, 1.4 * MM], 4, 0.65, 0.3, 2);
    let grain = p.cells([0.70 * MM, 0.70 * MM], Some((&a, &b, 0.20)), 3);
    let hair = hairs(p, 420, 9., 4);
    let nicks = p.pits(150, [0.10 * MM, 0.34 * MM], 5);
    put!(p, |i| 0.007 * MM * grain[i][0] * (grain[i][2] - 0.5) * 2. + 0.004 * MM * a[i] - 0.004 * MM * hair[i] - 0.05 * MM * nicks[i],
        0.055 * (grain[i][2] - 0.5) + 0.05 * (ease(0., 0.12, grain[i][1]) - 0.9) + 0.012 * a[i] - 0.16 * nicks[i], 0.10 * (grain[i][2] - 0.5) + 0.06 * hair[i] + 0.10 * nicks[i] + 0.02 * a[i]);
}

pub fn slate(p: &mut Plot) {
    // Split along its layers: thin steps with sharp edges, a silk on each.
    let a = p.cloud([11. * MM, 6. * MM], 6, 0.62, 0.7, 1);
    let steps = each(|i| { let t = a[i] * 2.2; let k = t.floor(); k + ease(0.72, 1., t - k) });
    let silk = p.cloud([2.6 * MM, 0.34 * MM], 4, 0.7, 0.2, 2);
    let grit = p.cloud([0.3 * MM, 0.3 * MM], 2, 0.8, 0., 3);
    let hair = hairs(p, 160, 7., 4);
    put!(p, 1.5, |i| 0.055 * MM * steps[i] + 0.006 * MM * silk[i] + 0.004 * MM * grit[i],
        0.055 * ((steps[i] * 0.37).fract().abs() - 0.5) + 0.035 * silk[i] + 0.02 * grit[i] + 0.12 * hair[i], -0.05 * silk[i] + 0.05 * hair[i]);
}

pub fn concrete(p: &mut Plot) {
    // Cement and sand, round holes of trapped air, a hairline.
    let a = p.cloud([2.4 * MM, 2.4 * MM], 6, 0.72, 0.5, 1);
    let sand = p.cells([0.52 * MM, 0.52 * MM], None, 2);
    let holes = p.pits(240, [0.3 * MM, 1.6 * MM], 3);
    let round = each(|i| ease(0., 0.35, holes[i]));
    let cracks = p.strokes(Strokes { bend: 0.12, ..lines(14, [8., 20.], [0.05, 0.12], 9., 4) }, None);
    put!(p, 1.7, |i| 0.026 * MM * a[i] + if sand[i][2] > 0.55 { 0.05 * MM * dome(sand[i][0] * 1.5) } else { 0. } - 0.24 * MM * round[i] - 0.05 * MM * cracks[i],
        0.050 * a[i] + if sand[i][2] > 0.55 { 0.20 * (sand[i][2] - 0.78) * dome(sand[i][0] * 1.5) } else { 0. } - 0.28 * round[i] - 0.26 * cracks[i], 0.03 * a[i] + 0.06 * round[i]);
}

pub fn plaster(p: &mut Plot) {
    // Trowelled lime: long soft sweeps, fine sand dragged under them, pinholes.
    let sweep = p.cloud([8. * MM, 2.6 * MM], 4, 0.60, 1.2, 1);
    let sand = p.cloud([0.42 * MM, 0.42 * MM], 3, 0.78, 0.2, 2);
    let drag = p.strokes(Strokes { bend: 0.06, ..lines(300, [2., 12.], [0.08, 0.28], 0.8, 3) }, None);
    let holes = p.pits(330, [0.12 * MM, 0.5 * MM], 4);
    put!(p, 1.4, |i| 0.020 * MM * sweep[i] + 0.012 * MM * sand[i] - 0.04 * MM * drag[i] - 0.12 * MM * holes[i],
        0.014 * sweep[i] + 0.036 * sand[i] - 0.05 * drag[i] - 0.22 * holes[i], -0.03 * sweep[i] + 0.02 * sand[i]);
}

pub fn brick(p: &mut Plot) {
    // Fired clay: gritty, torn by the wire that cut it, bits of sand and burnt specks in it.
    let a = p.cloud([1.7 * MM, 1.7 * MM], 6, 0.74, 0.6, 1);
    let torn = p.strokes(Strokes { bend: 0.04, ..lines(420, [1.2, 9.], [0.14, 0.5], 0.10, 2) }, None);
    let holes = p.pits(620, [0.18 * MM, 0.8 * MM], 3);
    let sand = p.cells([0.6 * MM, 0.6 * MM], None, 4);
    put!(p, 1.5, |i| 0.050 * MM * a[i] - 0.10 * MM * torn[i] - 0.24 * MM * holes[i] + if sand[i][2] > 0.8 { 0.07 * MM * dome(sand[i][0] * 1.6) } else { 0. },
        0.060 * a[i] - 0.09 * torn[i] - 0.28 * holes[i] + if sand[i][2] > 0.8 { (if sand[i][2] > 0.92 { 0.30 } else { -0.30 }) * dome(sand[i][0] * 1.6) } else { 0. }, 0.);
}

pub fn earth(p: &mut Plot) {
    // Crumbs of every size, bits of root.
    let a = p.cloud([2. * MM, 2. * MM], 5, 0.7, 0.5, 1);
    let b = p.cloud([2. * MM, 2. * MM], 5, 0.7, 0.5, 2);
    let big = p.cells([2.4 * MM, 2.4 * MM], Some((&a, &b, 0.2)), 3);
    let small = p.cells([0.75 * MM, 0.75 * MM], Some((&b, &a, 0.2)), 4);
    let roots = p.strokes(Strokes { bend: 0.2, ..lines(70, [2., 9.], [0.08, 0.2], 9., 5) }, None);
    put!(p, |i| 0.36 * MM * ease(0., 0.55, big[i][1]) * big[i][2] + 0.17 * MM * ease(0., 0.45, small[i][1]) * (0.3 + small[i][2]) + 0.04 * MM * a[i] + 0.10 * MM * roots[i],
        0.26 * (ease(0., 0.4, small[i][1]) * ease(0., 0.3, big[i][1]) - 0.6) + 0.14 * (small[i][2] - 0.5) + 0.10 * (big[i][2] - 0.5) + 0.03 * a[i] + 0.16 * roots[i], 0.);
}

pub fn clay(p: &mut Plot) {
    // Thrown on a wheel and fired: the potter's fingers all round it, fine grit dragged along.
    let lines_ = p.cloud([90. * MM, 0.75 * MM], 3, 0.6, 0., 1);
    let a = p.cloud([0.9 * MM, 0.6 * MM], 4, 0.75, 0.3, 2);
    let drag = p.strokes(Strokes { bend: 0.02, ..lines(260, [1., 8.], [0.08, 0.26], 0.02, 3) }, None);
    let holes = p.pits(360, [0.10 * MM, 0.4 * MM], 4);
    put!(p, |i| 0.013 * MM * lines_[i] + 0.013 * MM * a[i] - 0.05 * MM * drag[i] - 0.11 * MM * holes[i],
        0.020 * lines_[i] + 0.045 * a[i] - 0.09 * drag[i] - 0.24 * holes[i], 0.02 * a[i] - 0.02 * lines_[i]);
}

pub fn snow(p: &mut Plot) {
    let a = p.cells([0.45 * MM, 0.45 * MM], None, 1);
    let b = p.cloud([2. * MM, 2. * MM], 5, 0.7, 0.4, 2);
    put!(p, |i| 0.075 * MM * ease(0., 0.5, a[i][1]) * (0.4 + a[i][2]) + 0.05 * MM * b[i], 0.05 * (0.5 - a[i][0]) + 0.012 * b[i], if a[i][2] > 0.95 { -0.40 } else { 0. });
}

// ------------------------------------------------------------------ made smooth

pub fn paint(p: &mut Plot) {
    // Brushed on: the hairs' lines gone soft as it ran together, a grain of dust under it.
    let brush = p.cloud([45. * MM, 0.62 * MM], 3, 0.6, 0.15, 1);
    let peel = p.cloud([1.9 * MM, 1.9 * MM], 3, 0.5, 0.3, 2);
    let dust = p.pits(130, [0.10 * MM, 0.3 * MM], 3);
    let hair = hairs(p, 260, 8., 4);
    let haze = p.cloud([3.4 * MM, 3.4 * MM], 5, 0.68, 0.5, 5);
    put!(p, |i| 0.0085 * MM * brush[i] + 0.0075 * MM * peel[i] + 0.035 * MM * dust[i] - 0.004 * MM * hair[i],
        0.016 * brush[i] + 0.010 * haze[i] + 0.05 * hair[i], 0.025 * haze[i] + 0.09 * hair[i] - 0.015 * brush[i]);
}

pub fn sprayed(p: &mut Plot) {
    // Blown on: it drew together in shallow dimples as it dried, the last of the mist dry on top, dust caught in it.
    let peel = p.cloud([1.7 * MM, 1.7 * MM], 2, 0.4, 0.2, 1);
    let mist = p.cloud([0.24 * MM, 0.24 * MM], 2, 0.6, 0., 2);
    let dust = p.pits(110, [0.10 * MM, 0.26 * MM], 3);
    let hair = hairs(p, 240, 9., 4);
    let haze = p.cloud([3.4 * MM, 3.4 * MM], 5, 0.68, 0.5, 5);
    put!(p, |i| 0.0095 * MM * peel[i] + 0.0022 * MM * mist[i] + 0.03 * MM * dust[i] - 0.004 * MM * hair[i],
        0.008 * haze[i] + 0.006 * mist[i] + 0.05 * hair[i], 0.025 * haze[i] + 0.02 * mist[i] + 0.09 * hair[i]);
}

pub fn plastic(p: &mut Plot) {
    // The mould's own grain, etched, and what a year of hands left on it.
    let etch = p.cloud([0.42 * MM, 0.42 * MM], 3, 0.6, 0.3, 1);
    let hair = hairs(p, 420, 9., 2);
    let haze = p.cloud([3.4 * MM, 3.4 * MM], 5, 0.68, 0.5, 3);
    put!(p, |i| 0.0085 * MM * etch[i] - 0.004 * MM * hair[i], 0.012 * etch[i] + 0.07 * hair[i], 0.02 * haze[i] + 0.10 * hair[i]);
}

pub fn rubber(p: &mut Plot) {
    let grit = p.cloud([0.34 * MM, 0.34 * MM], 3, 0.72, 0.3, 1);
    let scuffs = p.strokes(Strokes { bend: 0.06, ..lines(420, [0.6, 5.], [0.06, 0.24], 9., 2) }, None);
    let bloom = p.cloud([3. * MM, 3. * MM], 5, 0.7, 0.6, 3);
    let pits = p.pits(300, [0.10 * MM, 0.36 * MM], 4);
    put!(p, |i| 0.010 * MM * grit[i] - 0.012 * MM * scuffs[i] - 0.06 * MM * pits[i], 0.03 * grit[i] + 0.17 * scuffs[i] + 0.035 * bloom[i] - 0.16 * pits[i], 0.05 * scuffs[i] + 0.03 * bloom[i]);
}

pub fn wax(p: &mut Plot) {
    let soft = p.cloud([3.4 * MM, 3.4 * MM], 2, 0.5, 0.3, 1);
    let hair = hairs(p, 260, 6., 2);
    let dust = p.pits(240, [0.07 * MM, 0.2 * MM], 3);
    put!(p, |i| 0.012 * MM * soft[i] - 0.008 * MM * hair[i], 0.012 * soft[i] - 0.16 * dust[i], 0.04 * soft[i] + 0.10 * hair[i] + 0.10 * dust[i]);
}

pub fn glaze(p: &mut Plot) {
    // Glass over clay: a slow ripple, pinholes, hairlines of wear.
    let soft = p.cloud([3.2 * MM, 3.2 * MM], 3, 0.5, 0.3, 1);
    let pins = p.pits(150, [0.08 * MM, 0.24 * MM], 2);
    let hair = hairs(p, 420, 8., 3);
    let haze = p.cloud([2.4 * MM, 2.4 * MM], 5, 0.7, 0.5, 4);
    put!(p, |i| 0.0009 * MM * soft[i] - 0.05 * MM * pins[i] - 0.002 * MM * hair[i], -0.28 * pins[i] + 0.002 * haze[i], 0.05 * hair[i] + 0.10 * pins[i] + 0.002 * haze[i]);
}

pub fn dirt(p: &mut Plot) {
    // What settles and is trodden on: grains, clots, a hair of lint.
    let a = p.cloud([1.5 * MM, 1.5 * MM], 6, 0.76, 0.6, 1);
    let grain = p.cells([0.5 * MM, 0.5 * MM], Some((&a, &a, 0.15)), 2);
    let lint = p.strokes(Strokes { bend: 0.25, ..lines(80, [1., 5.], [0.03, 0.07], 9., 3) }, None);
    let clots = p.pits(360, [0.18 * MM, 0.7 * MM], 4);
    put!(p, |i| 0.040 * MM * a[i] + 0.030 * MM * (1. - grain[i][0]) * grain[i][2] + 0.11 * MM * clots[i],
        0.080 * a[i] + 0.16 * (grain[i][2] - 0.5) + 0.07 * (0.5 - grain[i][0]) - 0.14 * clots[i] + 0.22 * lint[i], 0.02 * a[i]);
}

/// A ground matted with a round punch, blow by blow, as goldsmiths and etchers do round what is to stand out.
pub fn matted(p: &mut Plot) {
    let blow = p.cells([0.62 * MM, 0.62 * MM], None, 1);
    let lumps = p.cloud([1.6 * MM, 1.6 * MM], 3, 0.6, 0.3, 2);
    let bowl: Vec<f32> = blow.iter().map(|c| dome((c[0] * 1.25).min(1.))).collect();
    put!(p, |i| 0.085 * MM * (0.45 - bowl[i]) * (0.75 + 0.5 * blow[i][2]) + 0.012 * MM * lumps[i], 0.10 * bowl[i] + 0.05 * lumps[i] - 0.04, 0.10 * (0.5 - bowl[i]) + 0.03 * lumps[i]);
}

pub fn ground(p: &mut Plot) {
    // Metal that was milled, then gone over with a fine belt and carried since: lines closer than an eye parts them, which only
    // draw the light out a little; a hairline now and then.
    let lie = p.cloud([30. * MM, 0.10 * MM], 2, 0.6, 0., 1);
    let cuts = p.strokes(lines(2600, [3., 18.], [0.05, 0.10], 0.010, 2), None);
    let hair = hairs(p, 150, 6., 3);
    let haze = p.cloud([3.4 * MM, 3.4 * MM], 4, 0.66, 0.4, 4);
    put!(p, |i| 0.0009 * MM * lie[i] - 0.0016 * MM * cuts[i] - 0.004 * MM * hair[i],
        0.006 * lie[i] - 0.012 * cuts[i] + 0.03 * hair[i], 0.010 * lie[i] + 0.022 * cuts[i] + 0.06 * hair[i] + 0.012 * haze[i]);
}
