//! A beast's flight (`c/beast/flight.c`) beside `rig/beast/motion.rs`. The bones it goes by and how a leg is bent are the Rust's, handed in.

use super::both::M;
use super::mesh::c::{List, Mem, V3f};
use super::rig::{self, CClip, CFigure, CTrs, Keep, Rng, Text};
use relay_art::rig::beast::motion::{fly, Gear, Part};
use relay_art::rig::roam::{Borne, How, Roam};
use relay_art::rig::{act, math::Trs, Clip, Figure};
use relay_mesh::math::V3;
use std::cell::RefCell;
use std::ffi::c_void;
use std::sync::Arc;

#[repr(C)] #[derive(Clone, Copy)] struct Wing { j: usize, side: f32, part: u32, folded: [f32; 4] }
type Bend = extern "C" fn(*const CFigure, List<CTrs>, *const [usize; 3], V3f, *const V3, f32, f32);
#[repr(C)] struct CGear { rest: List<CTrs>, spine: List<usize>, neck: List<usize>, head: usize, tail: List<usize>, wings: List<Wing>, bend: Bend }
#[repr(C)] struct Said { p: *const u8, n: usize }
extern "C" {
    fn mem_grow(m: M, old: *mut c_void, cap: *mut usize, want: usize, size: usize) -> *mut c_void;
    fn recipe_read(m: M, way: *const c_void, from: Said, out: *mut c_void) -> bool;
    fn recipe_way_RRoam() -> *const c_void;
    fn flight_fly(m: M, f: *const CFigure, g: *const CGear, c: *mut CClip, r: *const c_void, fresh: bool, why: *mut Text) -> bool;
}
fn owned<T: Copy>(m: &mut Mem, l: &mut List<T>) {
    if l.n == 0 { *l = rig::none(); return }
    let mut cap = 0;
    unsafe { let p: *mut T = mem_grow(m, std::ptr::null_mut(), &mut cap, l.n, size_of::<T>()).cast(); std::ptr::copy_nonoverlapping(l.p, p, l.n); *l = List { p, n: l.n, cap } }
}
thread_local!(static OF: RefCell<Option<Arc<Figure>>> = const { RefCell::new(None) });
extern "C" fn bend(_: *const CFigure, p: List<CTrs>, limb: *const [usize; 3], to: V3f, pole: *const V3, by: f32, soft: f32) {
    let p = unsafe { std::slice::from_raw_parts_mut(p.p, p.n) };
    let mut own: Vec<Trs> = p.iter().map(|t| Trs { t: t.t, r: t.r, s: t.s }).collect();
    OF.with_borrow(|f| act::bend(f.as_ref().unwrap(), &mut own, unsafe { *limb }, to.0, unsafe { pole.as_ref() }.copied(), by, soft));
    for (to, x) in p.iter_mut().zip(&own) { *to = rig::trs(x) }
}

pub fn figures() -> Vec<Arc<Figure>> {
    let e = relay_art::engine::Engine::default();
    ["dragon", "wyvern", "wolf"].iter().map(|k| {
        let r = e.recipe("t.star", &format!("f = Figure('SK_{k}')\nf.beast('{k}', tris=6000)\n")).unwrap_or_else(|e| panic!("{e}"));
        let mut r = (*r).clone();
        r.figures[0].texture = None;
        e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}"))[0].figure.clone()
    }).collect()
}
/// One flight and, half the time, one more after it.
pub fn flown(f: &Arc<Figure>, d: &mut Rng, good: &mut [usize; 2]) {
    OF.set(Some(f.clone()));
    let mut k = Keep::default();
    let g = Gear::new(f);
    let wings = g.wings.iter().map(|w| Wing { j: w.j, side: w.side, part: match w.part { Part::Upper => 0, Part::Fore => 1, Part::Finger(_) => 2, Part::Tip => 3 }, folded: w.folded }).collect();
    let gear = CGear { rest: k.pose(&g.rest), spine: k.list(g.spine.clone()), neck: k.list(g.neck.clone()), head: g.head.unwrap_or(usize::MAX), tail: k.list(g.tail.clone()), wings: k.list(wings), bend };
    let cf = k.figure(f);
    let looped = d.below(2) == 0;
    let mut clip = Clip { name: "fly".into(), fps: [24., 30., 60.][d.below(3)], looped, ..Default::default() };
    if d.below(3) == 0 { clip.frames = vec![f.rest(); 1 + d.below(4)]; let at = d.v(); clip.frames.last_mut().unwrap()[0].t = at; clip.morphs = vec![vec![0.5, 0.25]; clip.frames.len()]; }
    let mut m = Mem::new();
    for _ in 0..1 + d.below(2) {
        let fresh = clip.frames.is_empty() || d.below(4) == 0;
        let part = match d.below(12) { 0 => "backward", 1 => "", 2 => "forward", _ if looped => ["hover", "flap", "glide", "hover", "flap", "glide", "land"][d.below(7)], _ => ["take_off", "land", "take_off", "land", "glide"][d.below(5)] };
        let mut may = |n: usize, of: f32, from: f32| (d.below(n) == 0).then(|| f64::from(from + d.f() * of));
        let (seconds, speed, bank, high) = (may(3, 9., 0.), may(3, 20., 0.), may(3, 80., -40.), may(3, 30., 0.));
        let r = Roam { how: How::Fly, part: part.into(), seconds, speed, bank, high, travel: d.below(2) == 0, start: String::new(), stop: String::new(), way: String::new(), count: 1, deep: None, wide: None, hand: None, by: 1, power: 1. };
        let what = format!("{} {r:?} looped {looped} fresh {fresh} after {}", f.name, clip.frames.len());
        let mut c = k.clip(&clip);
        // Lists that the C makes longer lie in memory of its own.
        owned(&mut m, &mut c.frames); owned(&mut m, &mut c.events); owned(&mut m, &mut c.roam.borne); owned(&mut m, &mut c.morphs);
        let mut roam = vec![0u64; 256];
        let text = format!("{r:?}");
        assert!(unsafe { recipe_read(&mut *m, recipe_way_RRoam(), Said { p: text.as_ptr(), n: text.len() }, roam.as_mut_ptr().cast()) }, "the C cannot read {text}");
        let mut why = std::ptr::null();
        let is = unsafe { flight_fly(&mut *m, &cf, &gear, &mut c, roam.as_ptr().cast(), fresh, &mut why) };
        let a = fly(f, &mut clip, &r, fresh);
        good[a.is_err() as usize] += 1;
        match a {
            Err(e) => { assert!(!is, "{what}: {e}"); assert_eq!(e, rig::text(why), "{what}") }
            Ok(()) => {
                assert!(is, "{what}: {}", rig::text(why));
                rig::same_clip(&what, &clip, &c);
                let b = f32::to_bits;
                assert_eq!(clip.roam.goes.map(b), c.roam.goes.map(b), "{what}");
                assert_eq!(clip.roam.borne.iter().map(|(w, x)| (w.map(b), *x == Borne::Air)).collect::<Vec<_>>(), c.roam.borne.get().iter().map(|x| ([b(x.from), b(x.to)], x.by == 3)).collect::<Vec<_>>(), "{what}");
                assert_eq!(clip.events.iter().map(|e| (e.name.clone(), b(e.t))).collect::<Vec<_>>(), c.events.get().iter().map(|e| (rig::text(e.name), b(e.t))).collect::<Vec<_>>(), "{what}");
            }
        }
    }
}
