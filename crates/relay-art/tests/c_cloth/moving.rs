//! Cloth on what moves (`c/cloth/sway.c`): garments of the Rust's making on bodies that step, sit and bend, ropes, seats, floors and wind.

use super::both::{alike, ds, reals, sewn, threads, Sewn, M};
use super::mesh::c::{List, Mem};
use super::rigs::{text, Keep, Rng, Text};
use relay_art::cloth::{pattern::Pattern, solve, sway};
use relay_mesh::math::V3;
use std::ffi::c_void;
use std::ptr::null;

#[repr(C)] struct CMoment { stiff: List<V3>, wall: List<V3>, down: solve::V }
#[repr(C)] struct CLoose { body: *const Sewn, free: List<f64>, over: List<u32>, back: f64, spring: f64, gap: List<f64>, wall: List<[u32; 3]>, stands: List<[V3; 3]>, wind: solve::V, air: f64, blow: f64, floored: bool, care: bool, floor: f64, rate: f64, steps: usize, threads: u32 }
extern "C" {
    fn cloth_sway(m: M, l: *const CLoose, x: List<solve::V>, v: List<solve::V>, moments: *const *const CMoment, many: usize, out: *mut List<List<solve::V>>) -> Text;
    fn cloth_swept(m: M, at: List<V3>, tris: List<[u32; 3]>, threads: u32) -> *mut c_void;
    fn cloth_swept_goes(w: *mut c_void, at: List<V3>);
    fn cloth_swept_far(w: *const c_void, p: super::mesh::c::V3f, most: f32, out: *mut f32) -> bool;
    fn cloth_swept_off(m: M, w: *const c_void, x: List<solve::V>) -> List<f64>;
    fn cloth_swept_pinched(w: *const c_void, p: super::mesh::c::V3f) -> bool;
    fn cloth_swept_clear(w: *mut c_void, x: List<solve::V>, gap: List<f64>);
}

/// A body whose legs are turned at the hip by `leg` and whose trunk bends over by `bow`, all of it `up` higher.
fn posed(p: V3, hip: f32, leg: [f32; 2], bow: f32, up: f32) -> V3 {
    let ease = |x: f32| { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) };
    let (low, high) = (ease((hip + 0.03 - p[2]) / 0.12), ease((p[2] - hip - 0.02) / 0.2));
    let side = ease(p[0] / 0.06 + 0.5);
    let a = low * (leg[0] * side + leg[1] * (1. - side)) - high * bow;
    let (y, z, s, c) = (p[1], p[2] - hip, a.sin(), a.cos());
    [p[0], y * c + z * s, hip + up - y * s + z * c]
}
fn far(p: &solve::V, q: V3) -> f64 { (0..3).map(|k| (p[k] - q[k] as f64).powi(2)).sum() }
struct Case { name: &'static str, care: bool, floor: bool, seat: bool, rope: bool, back: f64, spring: f64, wind: solve::V, blow: f64, moments: usize, leg: fn(f32) -> ([f32; 2], f32, f32) }
const CASES: &[Case] = &[
    Case { name: "steps", care: false, floor: false, seat: false, rope: false, back: 2., spring: 0., wind: [0.; 3], blow: 1., moments: 14, leg: |t| ([(t * 6.).sin() * 0.6, -(t * 6.).sin() * 0.6], 0., 0.) },
    Case { name: "steps with care", care: true, floor: true, seat: false, rope: false, back: 0., spring: 0., wind: [0.; 3], blow: 1., moments: 14, leg: |t| ([(t * 7.).sin() * 0.8, -(t * 7.).sin() * 0.8], 0.2, 0.) },
    Case { name: "sits", care: true, floor: true, seat: true, rope: false, back: 1., spring: 0., wind: [0.; 3], blow: 1., moments: 18, leg: |t| { let t = (t * 2.).min(1.); ([t * 1.6, t * 1.5], t * 0.7, -0.3 * t) } },
    Case { name: "in the wind", care: false, floor: false, seat: false, rope: false, back: 0., spring: 0., wind: [3., 6., 0.5], blow: 2.5, moments: 10, leg: |t| ([t * 0.3, 0.], 0., t * 0.1) },
    Case { name: "a rope", care: true, floor: false, seat: false, rope: true, back: 0., spring: 60., wind: [0.5, 0., 0.], blow: 1., moments: 16, leg: |t| ([(t * 9.).sin() * 0.9, 0.3], (t * 5.).sin() * 0.5, 0.) },
    Case { name: "a rope, no care", care: false, floor: true, seat: true, rope: true, back: 3., spring: 0., wind: [0.; 3], blow: 1., moments: 12, leg: |t| ([(t * 9.).sin() * 0.9, 0.3], 0., 0.) },
];
pub fn sways(what: &str, p: &Pattern, fabric: &relay_art::recipe::Fabric, step: f64, skin: &relay_mesh::Mesh, hip: f32, r: &mut Rng, times: &mut [f64; 2]) -> usize {
    let tris: Vec<[u32; 3]> = skin.tris().collect();
    let mut n = 0;
    for case in CASES {
        let what = format!("{what} {}", case.name);
        let body = if case.rope {
            // Three lines down over a thigh.
            let mut b = solve::Body { at: Vec::new(), tris: Vec::new(), ties: Vec::new(), bends: Vec::new(), mass: Vec::new(), held: Vec::new(), seams: Vec::new(), air: None, tethers: Vec::new(), pull: Vec::new(), step: 0.04 };
            for l in 0..3u32 { for i in 0..12u32 {
                b.at.push([0.07 + l as f64 * 0.04, -0.16 - 0.02 * l as f64, hip as f64 + 0.1 - i as f64 * 0.04]);
                b.mass.push(0.002);
                b.held.push(i == 0);
                let v = l * 12 + i;
                if i > 0 { b.ties.push(solve::Tie { v: [v - 1, v], rest: 0.04, k: 4000. }) }
                if i > 1 { b.ties.push(solve::Tie { v: [v - 2, v], rest: 0.08, k: 2. }) }
            } }
            b
        } else { p.body(fabric, step, 0.) };
        let points = body.at.len();
        let top = body.at.iter().map(|p| p[2]).fold(f64::MIN, f64::max);
        let free: Vec<f64> = body.at.iter().map(|p| ((top - 0.04 - p[2]) * 0.8).clamp(0., 0.45)).collect();
        let over: Vec<Option<u32>> = body.at.iter().map(|p| (r.f() > 0.1).then(|| (0..skin.vertices()).min_by(|a, b| far(p, skin.positions[*a]).total_cmp(&far(p, skin.positions[*b]))).unwrap() as u32)).collect();
        let gap: Vec<f64> = (0..points).map(|_| 0.004 + 0.006 * r.f() as f64).collect();
        let moments: Vec<sway::Moment> = (0..case.moments).map(|i| {
            let (leg, bow, up) = (case.leg)(i as f32 / 30.);
            let to = |p: V3| posed(p, hip, leg, bow, up);
            sway::Moment { stiff: body.at.iter().map(|p| to(p.map(|x| x as f32))).collect(), wall: skin.positions.iter().map(|p| to(*p)).collect(), down: [0., 0., -9.81] }
        }).collect();
        let at = |x: f32, y: f32| [x, y, hip - 0.42];
        let stands: Vec<[V3; 3]> = if case.seat { vec![[at(-0.4, -0.3), at(0.4, -0.3), at(0.4, 0.4)], [at(-0.4, -0.3), at(0.4, 0.4), at(-0.4, 0.4)]] } else { Vec::new() };
        let l = sway::Loose { body: &body, free: &free, over: &over, back: case.back, spring: case.spring, gap: &gap, wall: &tris, stands: &stands, wind: case.wind, air: 1.5, blow: case.blow, floor: case.floor.then_some(0.02), care: case.care, rate: 30., steps: 8 };
        let (mut x, mut v) = (body.at.clone(), vec![[0f64; 3]; points]);
        let t = std::time::Instant::now();
        let refs: Vec<&sway::Moment> = moments.iter().collect();
        let a = relay_art::threads::apart(threads() as usize, || sway::sway(&l, &mut x, &mut v, &refs)).unwrap();
        times[0] += t.elapsed().as_secs_f64();
        let (mut k, mut mem) = (Keep::default(), Mem::new());
        let cb = sewn(&mut k, &body);
        let c = CLoose { body: &cb, free: k.list(free.clone()), over: k.list(over.iter().map(|o| o.unwrap_or(u32::MAX)).collect()), back: l.back, spring: l.spring, gap: k.list(gap.clone()), wall: k.list(tris.clone()), stands: k.list(stands.clone()), wind: l.wind, air: l.air, blow: l.blow, floored: case.floor, care: case.care, floor: 0.02, rate: 30., steps: 8, threads: threads() };
        let cm: Vec<CMoment> = moments.iter().map(|m| CMoment { stiff: k.list(m.stiff.clone()), wall: k.list(m.wall.clone()), down: m.down }).collect();
        let cp: Vec<*const CMoment> = cm.iter().map(|m| std::ptr::from_ref(m)).collect();
        let (cx, cv) = (k.list(body.at.clone()), k.list(vec![[0f64; 3]; points]));
        let (cx2, cv2) = (List { p: cx.p, n: cx.n, cap: cx.cap }, List { p: cv.p, n: cv.n, cap: cv.cap });
        let mut out = super::rigs::none();
        let t = std::time::Instant::now();
        let bad = unsafe { cloth_sway(&mut *mem, &c, cx, cv, cp.as_ptr(), cp.len(), &mut out) };
        times[1] += t.elapsed().as_secs_f64();
        assert!(bad.is_null(), "{what}: {}", text(bad));
        assert_eq!(a.len(), out.get().len(), "{what}: moments");
        for (i, (a, c)) in a.iter().zip(out.get()).enumerate() { n += alike(&format!("{what}, moment {i}"), &ds(a), &ds(c.get())) }
        n += alike(&format!("{what}, points"), &ds(&x), &ds(cx2.get())) + alike(&format!("{what}, speeds"), &ds(&v), &ds(cv2.get()));
        // The wall by itself, moment after moment.
        let (mut wall, cw) = (sway::Wall::new(&moments[0].wall, &tris), unsafe { cloth_swept(&mut *mem, k.list(moments[0].wall.clone()), k.list(tris.clone()), threads()) });
        for (i, m) in moments.iter().enumerate() {
            if i > 0 { wall.goes(&m.wall); unsafe { cloth_swept_goes(cw, k.list(m.wall.clone())) } }
            for again in 0..2 {
                let x: Vec<solve::V> = a[i].iter().map(|p| p.map(|x| x + (r.f() as f64 - 0.5) * 0.02)).collect();
                let gaps: Vec<f64> = gap.iter().map(|g| if r.f() < 0.1 { -1. } else { g * 2. }).collect();
                let what = format!("{what}, wall {i}.{again}");
                n += alike(&format!("{what} off"), &reals(&wall.off(&x)), &reals(unsafe { cloth_swept_off(&mut *mem, cw, k.list(x.clone())) }.get()));
                for p in x.iter().step_by(7) {
                    let p = p.map(|x| x as f32);
                    let mut d = 0.;
                    let is = unsafe { cloth_swept_far(cw, super::mesh::c::V3f(p), 0.05, &mut d) };
                    assert_eq!((wall.far(p, 0.05).map(f32::to_bits), wall.pinched(p)), (is.then_some(d.to_bits()), unsafe { cloth_swept_pinched(cw, super::mesh::c::V3f(p)) }), "{what}");
                }
                let cx = k.list(x.clone());
                let see = List { p: cx.p, n: cx.n, cap: cx.cap };
                unsafe { cloth_swept_clear(cw, cx, k.list(gaps.clone())) };
                n += alike(&format!("{what} cleared"), &ds(&wall.clear(&x, &|i| gaps[i])), &ds(see.get()));
            }
        }
    }
    let _ = null::<u8>();
    n
}
