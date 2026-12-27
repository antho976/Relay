//! The fine tiles of a painted set, as a material asks for them.
use crate::c::{self, *};
use crate::parts::Luck;

#[repr(C, align(16))] struct Shelf([u64; 1024]);
#[repr(C)] struct CLaid { side: usize, px: List<[u8; 4]>, metres: f32, strength: f32, tiles: [P; 64] }
#[repr(C)] struct Fine { laid: *const CLaid, coats: u64 }
#[allow(improper_ctypes)]
extern "C" {
    fn grain_open(s: *mut Shelf);
    fn grain_close(s: *mut Shelf);
    fn grain_laid(m: M, s: *mut Shelf, png: *const u8, n: usize, metres: f32, strength: f32, threads: u32, out: *mut CLaid) -> bool;
    fn fine_grain(g: *const Fine, by: f32) -> c::GrainAt;
}
/// Fine tiles as a material asks for them, by the C alone.
pub fn grains() {
    let mut r = Luck(83);
    let (mut m, mut shelf) = (Mem::new(), Box::new(Shelf([0; 1024])));
    unsafe { grain_open(&mut *shelf) };
    let coats = relay_art::fx::char::tiles()[3];
    let mut there = 0;
    for i in 0..12 {
        let side = 32usize;
        let px: Vec<u8> = (0..side * side * 4).map(|k| if k % 4 < 2 { r.of(53) as u8 | (1 + r.of(3) as u8) << 6 } else { r.next() as u8 }).collect();
        let png = relay_art::tex::paint::png(&px, side, png::ColorType::Rgba);
        let (metres, strength) = (r.by(0.05, 2.), r.by(0.2, 1.5));
        let a = relay_art::tex::grain::Laid::new(&png, metres, strength).expect("tiles");
        let mut b: CLaid = unsafe { std::mem::zeroed() };
        assert!(unsafe { grain_laid(&mut *m, &mut *shelf, png.as_ptr(), png.len(), metres, strength, 4, &mut b) });
        let of = Fine { laid: &b, coats };
        let g = unsafe { fine_grain(&of, 2.) };
        crate::lists::told_grain(&format!("grain {i}"), &a, (&raw const g).cast());
        for j in 0..20_000 {
            let (uv, wide, tile) = ([r.by(-3., 3.), r.by(-3., 3.)], r.one() * r.by(0., 0.007), r.of(53) as u8);
            let mut o = c::GrainAdds { lean: [0.; 2], tone: 0., rough: 0., share: 0. };
            let is = g.at.unwrap()(g.of, V2_(uv), wide, tile, &mut o);
            there += is as usize;
            same!(a.at(uv, wide).map(|f| (f.lean, f.tone, f.rough, f.share(tile))), is.then_some((o.lean, o.tone, o.rough, o.share)), "fine tiles {i} at {j}: {uv:?} {wide}");
            same!(a.number_at(uv, coats), g.number.unwrap()(g.of, V2_(uv)), "which tile {i} at {j}");
        }
    }
    crate::lists::told_tiles(&raw mut *shelf);
    unsafe { grain_close(&mut *shelf) };
    assert!(there > 100_000, "{there}");
}
