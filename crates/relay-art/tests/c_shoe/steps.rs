//! The last by itself: the Rust's own given to the C, and its surface asked for at places on it, near it and far off.

use super::both::M;
use super::mesh::b3;
use super::mesh::c::{List, Mem, V3f};
use super::rigs::{none, Keep, Rng};
use relay_art::recipe::ShoesRecipe;
use relay_art::rig::shoe::last::{Foot, Last};
use relay_art::rig::shoe::{self, details, Design};
use relay_art::rig::{globals, Figure};
use relay_mesh::math::{add, mul, unit, V3};
use std::ffi::c_void;
use std::ptr::null;

#[repr(C)] #[derive(Clone, Copy)] struct Limb { r: List<f32>, from: f32, to: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CFoot { o: V3, out: V3, ahead: V3, k: f32, long: f32, ankle: V3, ball: V3, knee: V3, wide: [f32; 2], top: List<[f32; 2]>, leg: Limb, low: f32, higher: bool, hip: V3, over: Limb }
#[repr(C)] struct CLast { foot: CFoot, y0: f32, y1: f32, out: [f32; 49], inn: [f32; 49], mid: [f32; 49], high: [f32; 49], seat: [f32; 49], toe: [f32; 3], room: [f32; 2], loose: f32, slouch: f32, slim: f32 }
#[repr(C)] struct S2 { at: V3, out: V3 }
extern "C" {
    fn shoe_f(l: *const CLast, p: V3f) -> f32;
    fn shoe_on(l: *const CLast, p: V3f) -> S2;
    fn shoe_meet(l: *const CLast, o: V3f, d: V3f, high: *const c_void, most: f32) -> V3f;
    fn shoe_profile(m: M, l: *const CLast, back: bool, top: f32) -> List<V3>;
    fn shoe_seat(l: *const CLast, y: f32) -> f32;
    fn shoe_middle(l: *const CLast, y: f32, z: f32) -> f32;
    fn shoe_half(l: *const CLast, y: f32, side: f32) -> f32;
}
fn foot(k: &mut Keep, f: &Foot) -> CFoot {
    let (hip, over) = f.over.as_ref().map_or(([0.; 3], Limb { r: none(), from: 0., to: 0. }), |x| (x.0, Limb { r: k.list(x.1.r.clone()), from: x.1.from, to: x.1.to }));
    CFoot { o: f.o, out: f.out, ahead: f.ahead, k: f.k, long: f.long, ankle: f.ankle, ball: f.ball, knee: f.knee, wide: f.wide, top: k.list(f.top.iter().map(|x| [x.0, x.1]).collect()), leg: Limb { r: k.list(f.leg.r.clone()), from: f.leg.from, to: f.leg.to }, low: f.low, higher: f.over.is_some(), hip, over }
}
/// How many answers of the last of `r` on `f`'s left foot are the same.
pub fn last(what: &str, r: &ShoesRecipe, f: &Figure, rng: &mut Rng) -> Result<usize, String> {
    let g = globals(&f.joints, &f.rest());
    let (bones, on) = shoe::leg(f, "l");
    let one = Foot::new(f, &g, bones, &on, &[f])?;
    let w = shoe::kind(&r.kind).unwrap();
    let l = Last::new(one.clone(), &Design::new(r, w, one.k));
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m = &mut *mem as M;
    let c = CLast { foot: foot(&mut keep, &one), y0: l.y0, y1: l.y1, out: l.out.0, inn: l.inn.0, mid: l.mid.0, high: l.high.0, seat: l.seat.0, toe: l.toe, room: l.room, loose: l.loose, slouch: l.slouch, slim: l.slim };
    let mut n = 0;
    unsafe {
        let mut line = Vec::new();
        for back in [false, true] {
            let (a, b) = (l.profile(back, one.knee[2]), shoe_profile(m, &c, back, one.knee[2]));
            assert!(a.iter().map(|x| b3(*x)).eq(b.get().iter().map(|x| b3(*x))), "{what}: profile, back: {back}");
            n += a.len() * 3;
            line.push(a);
        }
        for i in 0..6000 {
            let (a, b) = (line[0][rng.below(line[0].len())], line[1][rng.below(line[1].len())]);
            let mid = mul(add(a, b), 0.5);
            let v = rng.v();
            let p = match i % 3 { 0 => add(a, mul(v, 0.03)), 1 => add(b, mul(v, 0.03)), _ => add(mid, mul(v, 0.12)) };
            assert_eq!(l.f(p).to_bits(), shoe_f(&c, V3f(p)).to_bits(), "{what}: f {p:?}");
            assert_eq!([l.seat(p[1]), l.middle(p[1], p[2]), l.half(p[1], v[0])].map(f32::to_bits), [shoe_seat(&c, p[1]), shoe_middle(&c, p[1], p[2]), shoe_half(&c, p[1], v[0])].map(f32::to_bits), "{what}: seat {p:?}");
            let ((x, y), z) = (l.on(p), shoe_on(&c, V3f(p)));
            assert_eq!((b3(x), b3(y)), (b3(z.at), b3(z.out)), "{what}: on {p:?}");
            let d = unit(v);
            assert_eq!(b3(l.meet(mid, |r| add(mid, mul(d, r)), 0.19 * one.k)), b3(shoe_meet(&c, V3f(mid), V3f(d), null(), 0.19 * one.k).0), "{what}: meet {mid:?} {d:?}");
            if i % 8 == 0 {
                let ring = details::Ring::new(&l, a, b);
                let t = v[2] * 7.;
                let (q, w) = (add(mul([1., 0., 0.], t.sin()), mul(ring.ahead, t.cos())), ring.at(t));
                let z = shoe_on(&c, V3f(shoe_meet(&c, V3f(ring.mid), V3f(q), null(), 0.19 * one.k).0));
                assert_eq!(b3(w.1), b3(z.out), "{what}: ring {t} {q:?}");
            }
            n += 13;
        }
    }
    Ok(n)
}
