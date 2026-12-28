//! Where a picture of a place is seen from: `c/level/stand.c` beside `src/render/stand.rs`, on the lands and levels of made-up places.
use crate::*;
use relay_art::render::{eye::View, mood::Spot, stand};
use std::sync::Arc;

#[repr(C)] #[derive(Clone, Copy, Default)] struct May3 { is: bool, at: [f32; 3] }
#[repr(C)] #[derive(Clone, Copy, Default)] struct May { is: bool, x: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CView { turn: f32, tilt: f32, roll: f32, from: May3, to: May3, lens: f32, flat: bool, across: May, fill: f32, fstop: May, focus: May3, spin: f32, pan: [f32; 2], speed: [f32; 3] }
#[repr(C)] #[derive(Clone, Copy, Default)] struct Real { is: bool, v: f64 }
#[repr(C)] #[derive(Clone, Copy, Default)] struct CEye { at: [f64; 2], up: f64, z: Real, look: [f64; 2], look_z: Real, lens: f64 }
#[repr(C)] struct On { is: bool, named: bool, at: [f32; 3], boxed: bool, lo: [f32; 3], hi: [f32; 3], name: Text, near: May }
extern "C" {
    fn level_floor(land: *const Built, p: D2, out: *mut f64) -> bool;
    fn level_own_eye(m: *mut Mem, said: *mut c_void, e: *const CEye);
    fn level_on_ground(m: *mut Mem, said: *mut c_void, land: *const Built, up: f64);
    fn level_settle(m: *mut Mem, v: *mut CView, on: *mut On, l: *const CLevel, land: *const Built, size: *const u32, eye: *mut CEye, note: *mut *const c_char) -> bool;
    fn level_seen_from(m: *mut Mem, r: P, eyes: *const List<CEye>, out: *mut c_void) -> bool;
    fn json_read(m: *mut Mem, text: *const c_char, n: usize, out: *mut CJson, w: *mut [u64; 32]) -> bool;
    fn stuff_doc(m: *mut Mem, j: *const CJson) -> *mut c_void;
    fn stuff_doc_put(o: *mut Out, d: P);
}
#[repr(C)] #[derive(Clone, Copy)] struct D2([f64; 2]);
fn may3(x: Option<[f32; 3]>) -> May3 { May3 { is: x.is_some(), at: x.unwrap_or_default() } }
fn may(x: Option<f32>) -> May { May { is: x.is_some(), x: x.unwrap_or_default() } }
fn real(x: Option<f64>) -> Real { Real { is: x.is_some(), v: x.unwrap_or_default() } }
fn view(v: &View) -> CView { CView { turn: v.turn, tilt: v.tilt, roll: v.roll, from: may3(v.from), to: may3(v.to), lens: v.lens, flat: v.flat, across: may(v.across), fill: v.fill, fstop: may(v.fstop), focus: may3(v.focus), spin: v.spin, pan: v.pan, speed: v.speed } }
fn eye(e: &relay_art::place::Eye) -> CEye { CEye { at: e.at, up: e.up, z: real(e.z), look: e.look, look_z: real(e.look_z), lens: e.lens } }
fn bits(e: &CEye) -> Vec<u64> { [e.at[0], e.at[1], e.up, e.z.is as u8 as f64, e.z.v, e.look[0], e.look[1], e.look_z.is as u8 as f64, e.look_z.v, e.lens].iter().map(|x| x.to_bits()).collect() }
fn seen(v: &CView) -> Vec<u32> { let m = |m: &May3| [m.is as u8 as f32, m.at[0], m.at[1], m.at[2]]; [m(&v.from), m(&v.to), [v.tilt, v.turn, v.lens, v.fill]].iter().flatten().map(|x| x.to_bits()).collect() }
struct Dice(u32);
impl Dice {
    fn n(&mut self, n: usize) -> usize { self.0 = self.0.wrapping_mul(1664525).wrapping_add(1013904223); (self.0 >> 8) as usize % n }
    fn f(&mut self, lo: f32, hi: f32) -> f32 { lo + (hi - lo) * self.n(100_000) as f32 / 1e5 }
}
fn land(b: *mut c_void) -> *const Built { let p = unsafe { level_asset(b, Text::of("SM_Land"), &mut [0; 16]) }; assert!(!p.is_null()); p }

pub fn cameras() {
    let (e, t) = (relay_art::engine::Engine::default(), Tool::new());
    let (mut n, mut lifted, mut hid, mut none, mut again, mut same, mut floors) = (0, 0, 0, 0, 0, 0, 0);
    for i in num("SEED", 0)..num("SEED", 0) + num("N", 16) {
        let source = if i % 3 == 0 { made_place::made_up_place(i) } else { more::more(i) };
        let Ok(r) = e.recipe("c.star", &source) else { continue };
        let Ok(l) = e.level(None, &r) else { continue };
        let ground = e.some(None, &r, &[&"SM_Land".to_string()]).unwrap().remove("SM_Land").unwrap();
        let mut d = Dice(i.wrapping_mul(77_777) ^ 5);
        in_c(&t, "c.star", &source, |m, b, rc, cl, row| {
            drop(row);
            let (cl, lc) = (cl.unwrap(), land(b));
            for k in 0..200 {
                let p = [d.f(-60., 60.) as f64, d.f(-60., 60.) as f64];
                let p = if k % 5 == 0 { let q = ground.finished.mesh.positions[d.n(ground.finished.mesh.positions.len())]; [q[0] as f64, q[1] as f64] } else { p };
                let mut z = 0.;
                let is = unsafe { level_floor(lc, D2(p), &mut z) };
                assert_eq!(stand::floor(&ground.finished.mesh, p).map(f64::to_bits), is.then_some(z.to_bits()), "place {i} floor at {p:?}");
                floors += is as usize;
            }
            for k in 0..14 {
                let far = [8., 30., 90.][d.n(3)];
                let mut at = |z: f32| [d.f(-far, far), d.f(-far, far), d.f(-6., z)];
                let (from, to, spot) = (at(20.), at(8.), at(6.));
                let mut v = View { turn: d.f(-180., 180.), tilt: d.f(-5., 60.), lens: [24., 35., 85.][d.n(3)], ..View::default() };
                if d.n(2) == 0 { v.from = Some(from) }
                if d.n(2) == 0 { v.to = Some(to) }
                if d.n(9) == 0 { v.flat = true }
                if d.n(4) == 0 { v.near = Some(d.f(0.2, 9.)) }
                let names = ["SM_Rock", "SM_Tree", "SM_Box", "SM_Oak", "SM_Gate", "SM_Grass", "SM_Land", "SM_Nobody"];
                match d.n(5) { 0 => {} 1 | 2 => v.on = Some(Spot::At(spot)), 3 => v.on = Some(Spot::Of(names[d.n(8)].into(), [0.; 3])), _ => v.on = Some(Spot::Of(names[d.n(8)].into(), [0., 0., d.n(2) as f32])) }
                let size = [[160, 90], [64, 64], [30, 200]][d.n(3)];
                let boxed: Option<[[f32; 3]; 2]> = match &v.on { Some(Spot::Of(n, _)) => e.some(None, &r, &[n]).unwrap().get(n).and_then(|b| b.finished.mesh.bounds()).map(|(a, b)| [a, b]), _ => None };
                let mut on = On { is: v.on.is_some(), named: false, at: [0.; 3], boxed: false, lo: [0.; 3], hi: [0.; 3], name: Text::of(""), near: may(v.near) };
                let name = match &v.on { Some(Spot::Of(n, _)) => n.clone(), _ => String::new() };
                match &v.on { Some(Spot::At(p)) => on.at = *p, Some(Spot::Of(_, off)) => { (on.named, on.name) = (true, Text::of(&name)); if let (Some(b), true) = (boxed, *off == [0.; 3]) { (on.boxed, on.lo, on.hi) = (true, b[0], b[1]) } } None => {} }
                let (mut cv, asked) = (view(&v), format!("{v:?}"));
                let (want, said) = stand::settle(&mut v, &l, &ground.finished.mesh, size, &|_| boxed);
                let (mut ce, mut note) = (CEye::default(), std::ptr::null());
                let is = unsafe { level_settle(m, &mut cv, &mut on, cl, lc, size.as_ptr(), &mut ce, &mut note) };
                assert_eq!(said.clone().unwrap_or_default(), why(note), "place {i} camera {k}: {asked}");
                assert_eq!(want.as_ref().map(|e| bits(&eye(e))), is.then(|| bits(&ce)), "place {i} camera {k}: {asked}");
                assert!(seen(&view(&v)) == seen(&cv) && on.is == v.on.is_some(), "place {i} camera {k}: {asked}\n{v:?}");
                n += 1; none += want.is_none() as usize; hid += said.as_ref().is_some_and(|s| s.contains("hid")) as usize; lifted += said.is_some_and(|s| s.contains("would have")) as usize;
                let Some(want) = want else { continue };
                // And what is strewn as those see it.
                if k % 4 > 0 { continue }
                let eyes = List { p: &ce, n: 1, cap: 0 };
                let mut room = vec![0u128; 4096];
                let other = stand::seen_from(&r, vec![want]);
                let is = unsafe { level_seen_from(m, rc, &eyes, room.as_mut_ptr().cast()) };
                assert_eq!(other.is_some(), is, "place {i} camera {k}: {asked}");
                let Some(other) = other else { same += 1; continue };
                let (mut cl, mut w) = unsafe { (std::mem::zeroed::<CLevel>(), std::mem::zeroed::<Wrong>()) };
                let ok = unsafe { level_make(m, b, room.as_ptr().cast(), &mut cl, &mut w) };
                assert!(of_rust(&e.level(None, &Arc::new(other))) == of_c(m, ok, &cl, &w), "place {i} seen from camera {k}: {asked}");
                again += 1;
            }
        }).unwrap();
    }
    println!("{n} cameras alike ({none} that take in all, {hid} over a hill, {lifted} out of the ground), {floors} heights; {again} levels seen from elsewhere alike, {same} left as they are");
    assert!(n > 0 && again > 0 && lifted > 0 && hid > 0 && floors > 0);
}

/// What an ask says of its cameras, before and after the place has had its word.
pub fn asked() {
    let (e, t) = (relay_art::engine::Engine::default(), Tool::new());
    let source = format!("{THINGS}world.place(land, wild=0)\n");
    let r = e.recipe("c.star", &source).unwrap();
    let ground = e.some(None, &r, &[&"SM_Land".to_string()]).unwrap().remove("SM_Land").unwrap();
    let mut d = Dice(4711);
    let n = in_c(&t, "c.star", &source, |m, b, _, _, _| {
        let lc = land(b);
        for i in 0..3000 {
            let mut one = |d: &mut Dice| -> Value {
                if d.n(12) == 0 { return [json!(null), json!(3), json!("top"), json!([1, 2])][d.n(4)].clone() }
                let mut o = serde_json::Map::new();
                for k in ["up", "name", "from", "lens", "to", "focus", "tilt", "on", "fstop", "near"] {
                    if d.n(3) > 0 { continue }
                    let p = |d: &mut Dice| [json!([d.n(50) as i32 - 25, d.f(-25., 25.)]), json!([1, 2, 3]), json!([900, 900]), json!([1, 2, null]), json!(["a", 2]), json!("SM_K"), json!([]), json!(null)][d.n(8)].clone();
                    o.insert(k.into(), match k { "from" | "to" | "focus" => p(d), "up" => [json!(1.7), json!(null), json!("x"), json!(-3)][d.n(4)].clone(), "name" => json!("a"), _ => json!(d.n(90)) });
                }
                Value::Object(o)
            };
            let camera = if d.n(2) == 0 { one(&mut d) } else { Value::Array((0..d.n(4)).map(|_| one(&mut d)).collect()) };
            let mut said = json!({"size": 4, "camera": camera, "tone": "aces"});
            if d.n(20) == 0 { said.as_object_mut().unwrap().remove("camera"); }
            let may = |d: &mut Dice| (d.n(2) == 0).then(|| d.f(-3., 9.) as f64);
            let at = relay_art::place::Eye { at: [d.f(-9., 9.) as f64, 3.], up: 2., z: may(&mut d), look: [4., d.f(-9., 9.) as f64], look_z: may(&mut d), lens: 28. };
            let up = d.f(0.1, 3.) as f64;
            let text = said.to_string();
            let doc = unsafe { let mut j = std::mem::zeroed(); assert!(json_read(m, text.as_ptr().cast(), text.len(), &mut j, &mut [0; 32])); stuff_doc(m, &j) };
            let o = said.as_object_mut().unwrap();
            stand::own_eye(o, &at);
            stand::on_ground(o, &ground.finished.mesh, up);
            let mut out = json_to(m);
            unsafe { level_own_eye(m, doc, &eye(&at)); level_on_ground(m, doc, lc, up); stuff_doc_put(&mut out, doc) };
            assert_eq!(said.to_string(), std::str::from_utf8(out.to.get()).unwrap(), "ask {i}: {text}");
        }
        3000
    }).unwrap();
    println!("{n} asks changed alike");
}
