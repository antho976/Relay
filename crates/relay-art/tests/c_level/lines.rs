//! `c/level/trace.c` beside `src/review/trace.rs`: cameras found from pins, lines read, eased and drawn.
use crate::*;
use relay_art::review::trace::{self, Pin};

#[repr(C)] #[derive(Clone, Copy)] struct CPin { at: [f32; 3], seen: [f64; 2] }
#[repr(C)] #[derive(Clone, Copy)] struct Aim([f64; 6]);
#[repr(C)] #[derive(Clone, Copy)] struct V3([f32; 3]);
#[repr(C)] struct Found { from: [f32; 3], to: [f32; 3], lens: f32, off: *const [f64; 2] }
#[repr(C)] #[derive(Clone, Copy)] struct Spot { at: [f32; 2], own: bool, corner: bool }
extern "C" {
    fn level_aim_seen(a: *const Aim, across: f64, p: V3, out: *mut [f64; 2]);
    fn level_aim_ways(a: *const Aim, out: *mut [[f64; 3]; 3]);
    fn level_aimed(pins: *const List<CPin>, across: f64, lens: *const f64, turn: *const f64, off: *mut f64) -> Aim;
    fn level_found(m: *mut Mem, pins: *const List<CPin>, size: *const f32, lens: *const f64, turn: *const f64, root: V3, out: *mut Found) -> *const c_char;
    fn level_line(m: *mut Mem, said: *const CJson, name: *const c_char, out: *mut List<Spot>) -> *const c_char;
    fn level_eased(m: *mut Mem, line: *const List<Spot>, step: f32) -> List<Spot>;
    fn level_draw(px: *mut u8, w: usize, h: usize, left: usize, all: usize, a: *const f32, b: *const f32, c: *const u8);
    fn json_read(m: *mut Mem, text: *const c_char, n: usize, out: *mut CJson, w: *mut [u64; 32]) -> bool;
}
struct Dice(u32);
impl Dice {
    fn n(&mut self, n: usize) -> usize { self.0 = self.0.wrapping_mul(1664525).wrapping_add(1013904223); (self.0 >> 8) as usize % n }
    fn f(&mut self, lo: f64, hi: f64) -> f64 { lo + (hi - lo) * self.n(1_000_000) as f64 / 1e6 }
}
fn b(x: &[f64]) -> Vec<u64> { x.iter().map(|x| x.to_bits()).collect() }
fn list<T>(v: &[T]) -> List<T> { List { p: v.as_ptr(), n: v.len(), cap: v.len() } }

pub fn lines() {
    let mut d = Dice(99);
    let (mut cams, mut refused, mut near, mut said, mut bad, mut spots, mut drawn) = (0, 0, 0, 0, 0, 0, 0);
    let mut mem = Mem::new();
    let m: *mut Mem = &mut *mem;
    for i in 0..1500 {
        // Pins of a body as a made-up camera sees them, some said a little beside, some anywhere, some all in one place.
        let size = [[1600f32, 900.], [600., 1000.], [16., 16.], [1333., 7.]][d.n(4)];
        let wide = f64::from(size[0] / size[1]);
        let was = [d.f(-3., 3.), d.f(-9., -1.), d.f(-1., 4.), d.f(-80., 80.), d.f(-30., 30.), d.f(12., 300.).ln()];
        let slip = [0., 0., 0.01, 0.2][d.n(4)];
        let n = [1, 3, 4, 5, 8, 14][d.n(6)];
        let one = d.n(25) == 0;
        let pins: Vec<Pin> = (0..n).map(|_| {
            let at = [d.f(-0.5, 0.5) as f32, d.f(-0.2, 0.2) as f32, d.f(0., 1.8) as f32];
            let at = if one { [0., 0., 1.] } else { at };
            let s = trace::seen(&was, wide, at);
            let seen = if d.n(30) == 0 { [d.f(0., 1.), d.f(0., 1.)] } else { [s[0] + d.f(-slip, slip + 1e-9), s[1] + d.f(-slip, slip + 1e-9)] };
            Pin { name: String::new(), at, seen }
        }).collect();
        let c: Vec<CPin> = pins.iter().map(|p| CPin { at: p.at, seen: p.seen }).collect();
        let (lens, turn) = ((d.n(3) == 0).then(|| d.f(8., 2000.)), (d.n(4) == 0).then(|| d.f(-180., 180.)));
        let p = |x: &Option<f64>| x.as_ref().map_or(std::ptr::null(), |x| x as *const f64);
        for q in &pins { let mut s = [0.; 2]; unsafe { level_aim_seen(&Aim(was), wide, V3(q.at), &mut s) }; assert_eq!(b(&trace::seen(&was, wide, q.at)), b(&s), "{i}") }
        let mut w = [[0.; 3]; 3];
        unsafe { level_aim_ways(&Aim(was), &mut w) };
        assert_eq!(b(trace::ways(&was).as_flattened()), b(w.as_flattened()));
        let (a, e) = trace::aimed(&pins, wide, lens, turn);
        let mut off = 0.;
        let k = unsafe { level_aimed(&list(&c), wide, p(&lens), p(&turn), &mut off) };
        assert_eq!((b(&a), e.to_bits()), (b(&k.0), off.to_bits()), "camera {i}: {a:?} {e}, C {:?} {off}", k.0);
        cams += 1;
        near += (e < 1e-3) as usize;
        // And as `trace` goes on with it.
        let root = [d.f(-0.1, 0.1) as f32, 0., 0.9];
        let mut f = unsafe { std::mem::zeroed::<Found>() };
        let no = why(unsafe { level_found(m, &list(&c), size.as_ptr(), p(&lens), p(&turn), V3(root), &mut f) });
        let (lo, hi) = pins.iter().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), p| ([0, 1].map(|k| l[k].min(p.seen[k])), [0, 1].map(|k| h[k].max(p.seen[k]))));
        let want = if pins.len() < 4 { "say where the camera is, or four joints or more in the picture" } else if (hi[0] - lo[0]).max(hi[1] - lo[1]) < 0.03 { "the joints are all in one spot of the picture" } else { "" };
        assert!(if want.is_empty() { no.is_empty() } else { no.starts_with(want) }, "{i}: {no}");
        if !no.is_empty() { refused += 1; continue }
        let r3 = |x: f64| ((x * 1e3).round() / 1e3) as f32;
        let (at, back) = ([a[0], a[1], a[2]], trace::ways(&a)[2]);
        let far = -(0..3).map(|k| (f64::from(root[k]) - at[k]) * back[k]).sum::<f64>();
        let want = (at.map(r3), [0, 1, 2].map(|k| r3(at[k] - back[k] * far)), (a[5].exp() * 10.).round() as f32 / 10.);
        assert_eq!((want.0.map(f32::to_bits), want.1.map(f32::to_bits), want.2.to_bits()), (f.from.map(f32::to_bits), f.to.map(f32::to_bits), f.lens.to_bits()), "{i}");
        for (k, q) in pins.iter().enumerate() {
            let s = trace::seen(&a, wide, q.at);
            assert_eq!(b(&[0, 1].map(|j| ((s[j] - q.seen[j]) * f64::from(size[1])).round())), b(unsafe { &*f.off.add(k) }), "{i}");
        }
    }
    let odd = ["\"!\"", "true", "1", "1.0", "0", "null", "\"\"", "\"x\"", "[1]", "1e0"];
    for i in 0..4000 {
        let much = [1., 1., 2000., 99999.][d.n(4)];
        let one = |d: &mut Dice| -> String {
            match d.n(60) { 0 => return "7".into(), 1 => return "[1]".into(), 2 => return "[1, 2, 3, 4]".into(), 3 => return "[1e5, 2]".into(), 4 => return "[\"a\", 2]".into(), 5 => return "[null, 2]".into(), _ => {} }
            let (x, y) = (d.f(-much, much), d.f(0., much));
            if d.n(3) == 0 { format!("[{x}, {y}, {}]", odd[d.n(10)]) } else { format!("[{x}, {y}]") }
        };
        let text = match d.n(40) { 0 => "[]".to_string(), 1 => "{}".into(), 2 => "null".into(), _ => format!("[{}]", (0..1 + d.n(7)).map(|_| one(&mut d)).collect::<Vec<_>>().join(", ")) };
        let v: Value = serde_json::from_str(&text).unwrap();
        let mut out = List::none();
        let no = unsafe { let mut j = std::mem::zeroed(); assert!(json_read(m, text.as_ptr().cast(), text.len(), &mut j, &mut [0; 32])); level_line(m, &j, c"brow".as_ptr(), &mut out) };
        let l = match trace::line(&v, "brow") { Err(e) => { assert_eq!(e, why(no), "{text}"); bad += 1; continue } Ok(l) => l };
        assert!(no.is_null(), "{text}: {}", why(no));
        let bits = |p: [f32; 2]| p.map(f32::to_bits);
        assert_eq!(l.iter().map(|p| (bits(p.0), p.1)).collect::<Vec<_>>(), out.get().iter().map(|p| (bits(p.at), p.corner)).collect::<Vec<_>>(), "{text}");
        said += 1;
        let step = 0.006 * much as f32;
        let (a, c) = (trace::eased(&l, step), unsafe { level_eased(m, &out, step) });
        assert!(a.iter().map(|p| (bits(p.0), p.1, p.2)).eq(c.get().iter().map(|p| (bits(p.at), p.own, p.corner))), "eased {i}: {text}");
        spots += a.len();
        let (w, h) = (1 + d.n(60), 1 + d.n(40));
        let left = [0, w][d.n(2)];
        let (mut p, mut q) = (vec![0u8; w * 2 * h * 4], vec![0u8; w * 2 * h * 4]);
        for two in a.windows(2).step_by(3).take(40) {
            let [x, y] = [two[0].0, two[1].0].map(|z| [z[0] / much as f32 * w as f32, z[1] / much as f32 * h as f32]);
            let color = [d.n(256) as u8, 7, 9];
            trace::draw(&mut p, (w, h), left, w * 2, x, y, color);
            unsafe { level_draw(q.as_mut_ptr(), w, h, left, w * 2, x.as_ptr(), y.as_ptr(), color.as_ptr()) };
            drawn += 1;
        }
        assert!(p == q, "drawn {i}: {text}");
    }
    println!("{cams} cameras found alike ({near} that see their pins, {refused} asks refused); {said} lines read alike ({bad} refused in the same words), {spots} places between, {drawn} strokes drawn");
    assert!(cams > 0 && near > 0 && refused > 0 && said > 0 && bad > 0 && drawn > 0);
}
