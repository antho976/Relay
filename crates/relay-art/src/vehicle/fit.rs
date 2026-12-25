//! What a cabin is fitted with, the same in anything one drives: a card on the door, belts, stalks, pedals, vents, buttons,
//! sun visors. Each is set on a frame whose z points at who sits there.

use super::rig::{Rig, M};
use super::shell::*;

/// A frame seen by who drives: x to their right, y up, z at them. `lean` degrees back from upright.
pub fn facing(o: P, lean: f64) -> Frame { let f = Frame::at(o).turn(0, -lean); Frame { x: mul(f.x, -1.), y: f.z, z: f.y, ..f } }

/// A slotted vent in its surround.
pub fn vent(b: &mut Rig, bone: &str, f: &Frame, w: f64, h: f64) {
    b.on(bone, M::Trim).block(f, [-w, -h, -0.004], [w, h, 0.002], 0.);
    let r = 0.006;
    b.on(bone, M::Metal).swept(&boxed(-w, -h, w, h, h * 0.35).iter().map(|q| f.of([q[0], q[1], 0.003])).collect::<Vec<_>>(), &|_| boxed(-r * 0.6, -r, r * 0.6, r, r * 0.4), f.z, true);
    for i in 0..4 { let y = mix(-h, h, (i as f64 + 0.5) / 4.); b.on(bone, M::Cabin).block(&f.move_([0., y, 0.004]).turn(0, 28.), [-w * 0.95, -0.001, -0.007], [w * 0.95, 0.001, 0.007], 0.) }
    b.on(bone, M::Trim).block(f, [-0.006, -h * 0.5, 0.004], [0.006, h * 0.1, 0.014], 0.003);
}

/// Rows of buttons, one here and there lit.
pub fn buttons(b: &mut Rig, bone: &str, f: &Frame, n: [usize; 2], at: Q) {
    let (w, h) = (at[0] * n[0] as f64 / 2., at[1] * n[1] as f64 / 2.);
    b.on(bone, M::Trim).block(f, [-w - 0.004, -h - 0.004, -0.004], [w + 0.004, h + 0.004, 0.002], 0.002);
    for i in 0..n[0] { for j in 0..n[1] {
        let g = f.move_([-w + at[0] * (i as f64 + 0.5), -h + at[1] * (j as f64 + 0.5), 0.]);
        b.on(bone, M::Cabin).block(&g, [-at[0] * 0.42, -at[1] * 0.40, 0.], [at[0] * 0.42, at[1] * 0.40, 0.006], 0.0018);
        let m = match (i * 5 + j * 3) % 7 { 0 => M::Amber, 3 => M::Red, _ => M::Plate };
        b.on(bone, m).block(&g, [-at[0] * 0.15, -at[1] * 0.06, 0.005], [at[0] * 0.15, at[1] * 0.06, 0.0066], 0.);
    } }
}

/// A knob that is turned, its mark at the top.
pub fn knob(b: &mut Rig, bone: &str, f: &Frame, r: f64) {
    let n = b.sides(18, 6);
    b.on(bone, M::Trim).turned(f, &[[r * 1.15, 0.], [r * 1.15, 0.003], [r, 0.004], [r * 0.94, r * 0.9], [r * 0.82, r], [0., r]], n);
    b.on(bone, M::Plate).block(f, [-r * 0.06, r * 0.35, r * 0.9], [r * 0.06, r * 0.85, r * 1.04], 0.);
}

/// The two stalks behind a wheel, on their shroud: `f` is the wheel's own frame.
pub fn stalks(b: &mut Rig, bone: &str, f: &Frame, r: f64) {
    b.on(bone, M::Cabin).block(&f.move_([0., 0., -0.095]), [-0.048, -0.055, -0.075], [0.048, 0.045, 0.045], 0.018);
    for s in [-1., 1.] {
        let l = curve(&[f.of([s * 0.04, 0.008, -0.075]), f.of([s * r * 0.55, 0.020, -0.070]), f.of([s * r * 0.86, 0.030, -0.055])], 5);
        b.on(bone, M::Trim).tube(&l, &|t| 0.0062 + 0.0045 * ease(0.62, 0.72, t), 8);
        b.on(bone, M::Plate).tube(&[lerp(l[l.len() - 2], l[l.len() - 1], 0.1), lerp(l[l.len() - 2], l[l.len() - 1], 0.25)], &|_| 0.0112, 8);
    }
}

/// Pedals hanging from their arms: (out, wide, high) of each, on `f` with z at who drives.
pub fn pedals(b: &mut Rig, bone: &str, f: &Frame, each: &[(f64, f64, f64)]) {
    for (x, w, h) in each {
        let g = f.move_([*x, 0., 0.]);
        b.on(bone, M::Steel).swept(&curve(&[g.of([0., h + 0.16, -0.06]), g.of([0., h + 0.05, -0.02]), g.of([0., 0., -0.004])], 4), &|_| boxed(-0.005, -0.009, 0.005, 0.009, 0.002), g.x, false);
        b.on(bone, M::Steel).block(&g, [-w, -h, -0.004], [*w, *h, 0.002], 0.003);
        b.on(bone, M::Rubber).block(&g, [-w * 0.94, -h * 0.94, 0.001], [w * 0.94, h * 0.94, 0.008], 0.003);
        for i in 0..4 { let y = mix(-h, *h, (i as f64 + 0.5) / 4.) * 0.85; b.on(bone, M::Metal).block(&g, [-w * 0.8, y - 0.002, 0.007], [w * 0.8, y + 0.002, 0.010], 0.) }
    }
}

/// A belt that hangs from its upper mount past a seat to the floor beside it, with its tongue, and the buckle on its stalk.
pub fn belt(b: &mut Rig, bone: &str, top: P, foot: P, inn: P, buckle: P) {
    let n = unit(inn);
    let m = lerp(top, foot, 0.5);
    let l = curve(&[top, add(lerp(top, m, 0.5), mul(n, 0.012)), add(m, mul(n, 0.020)), add(lerp(m, foot, 0.6), mul(n, 0.010)), foot], 4);
    b.on(bone, M::Trim).swept(&l, &|_| boxed(-0.0012, -0.023, 0.0012, 0.023, 0.0006), n, false);
    let f = Frame::along(top, n, [0., 1., 0.]);
    b.on(bone, M::Trim).block(&f, [-0.030, -0.018, -0.008], [0.030, 0.035, 0.010], 0.005);
    b.on(bone, M::Metal).block(&Frame { o: add(m, mul(n, 0.021)), ..f }, [-0.026, -0.020, 0.], [0.026, 0.020, 0.004], 0.001);
    b.on(bone, M::Trim).block(&Frame { o: foot, ..f }, [-0.032, -0.03, -0.012], [0.032, 0.04, 0.014], 0.006);
    let g = Frame::along(buckle, n, [0., 1., 0.]);
    b.on(bone, M::Trim).block(&g, [-0.016, -0.13, -0.008], [0.016, 0.03, 0.010], 0.004);
    b.on(bone, M::Red).block(&g, [-0.011, 0.022, -0.004], [0.011, 0.033, 0.008], 0.001);
}

/// A sun visor under a roof, its mirror's flap and its pin.
pub fn visor(b: &mut Rig, bone: &str, f: &Frame, w: f64, h: f64) {
    b.on(bone, M::Seat).block(f, [-w, -h, -0.010], [w, h, 0.010], 0.009);
    b.on(bone, M::Cabin).block(f, [-w * 0.4, -h * 0.55, 0.008], [w * 0.4, h * 0.45, 0.012], 0.002);
    b.on(bone, M::Trim).rod(f.of([-w * 1.06, h * 0.92, 0.]), f.of([w * 1.06, h * 0.92, 0.]), 0.005, 6);
}

/// What covers a door inside: half as wide and high as `w` and `h`, z into the cabin, x towards the hinge. A soft pad sewn on, a
/// rest for the arm with its buttons, the handle in its cup, a pocket, a speaker behind its grille.
pub fn card(b: &mut Rig, bone: &str, f: &Frame, w: f64, h: f64) {
    b.on(bone, M::Cabin).slab(f, &boxed(-w, -h, w, h, 0.03), -0.012, 0.012, 0.006);
    let pad = boxed(-w * 0.90, h * 0.02, w * 0.90, h * 0.80, 0.03);
    b.on(bone, M::Seat).slab(f, &pad, 0.008, 0.024, 0.010);
    let seam = boxed(-w * 0.86, h * 0.07, w * 0.86, h * 0.75, 0.024);
    for q in walked(&seam, 0.013) { b.on(bone, M::Plate).block(&f.move_([q[0], q[1], 0.024]), [-0.003, -0.0008, -0.0005], [0.003, 0.0008, 0.0008], 0.) }
    b.on(bone, M::Cabin).block(f, [-w * 0.80, -h * 0.10, 0.008], [w * 0.42, h * 0.06, 0.066], 0.016);
    b.on(bone, M::Seat).block(f, [-w * 0.76, h * 0.03, 0.014], [w * 0.10, h * 0.09, 0.062], 0.010);
    let up = Frame { o: f.of([w * 0.26, h * 0.066, 0.038]), x: f.x, y: mul(f.z, -1.), z: f.y };
    buttons(b, bone, &up, [4, 1], [0.024, 0.026]);
    let g = f.move_([w * 0.55, h * 0.36, 0.022]);
    b.on(bone, M::Trim).block(&g, [-0.055, -0.026, -0.004], [0.055, 0.026, 0.004], 0.003);
    b.on(bone, M::Metal).swept(&curve(&[g.of([0.044, 0., 0.004]), g.of([0.03, 0., 0.016]), g.of([-0.03, 0., 0.018]), g.of([-0.046, 0., 0.013])], 4), &|_| boxed(-0.0035, -0.009, 0.0035, 0.009, 0.002), g.y, false);
    let s = f.move_([w * 0.55, -h * 0.55, 0.012]);
    let r = (h * 0.30).min(0.085);
    let n = b.sides(24, 8);
    b.on(bone, M::Trim).turned(&s, &[[r, 0.], [r, 0.006], [r * 0.92, 0.008], [r * 0.86, 0.003], [0., 0.005]], n);
    for i in 1..4 { b.on(bone, M::Cabin).hoop(&s, &[[r * 0.22 * i as f64 + 0.002, 0.004], [r * 0.22 * i as f64 + 0.001, 0.007], [r * 0.22 * i as f64 - 0.002, 0.007], [r * 0.22 * i as f64 - 0.003, 0.004]], n) }
    b.on(bone, M::Cabin).slab(f, &round(&[(-w * 0.86, -h * 0.86, 0.02), (w * 0.22, -h * 0.86, 0.02), (w * 0.16, -h * 0.34, 0.02), (-w * 0.86, -h * 0.34, 0.02)], 3), 0.010, 0.040, 0.008);
    b.on(bone, M::Trim).block(f, [-w * 0.82, -h * 0.40, 0.034], [w * 0.13, -h * 0.335, 0.037], 0.);
}
