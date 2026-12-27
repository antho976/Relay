//! Beasts and marked skins that the C itself made, for whole pictures: `c/beast/pelt.c` and `c/hide` joined to `c/stuff` by its `StuffKit`.
use super::{l, CMem, L};
use art::hide::marks::Marks;
use art::rig::beast::build::BeastRecipe;
use relay_art as art;
use relay_mesh::math::V3;
use std::ffi::{c_char, c_void, CStr};

#[repr(C)] #[derive(Clone, Copy)] struct Text { p: *const u8, n: usize }
#[repr(C)] struct CRecipe { kind: Text, sliders: [f64; 14], tris: u32, seed: u32, shapes: L<Text>, strands: bool, solid: bool }
pub type RBeast = [*const c_void; 2];
#[allow(improper_ctypes)]
extern "C" {
    fn beast_painted(m: *mut CMem, r: *const CRecipe, out: *mut RBeast, why: *mut *const c_char) -> bool;
    pub fn beast_pelt(bodies: *const c_void, of: *const RBeast) -> *const c_void;
    pub fn beast_strew(bodies: *const c_void, m: *mut CMem, of: *const RBeast, row: u32, at: L<V3>, tris: L<[u32; 3]>, px: L<f32>, threads: u32) -> *const c_void;
    pub fn beast_looks(of: *const RBeast, out: *mut c_void) -> bool;
    fn hide_marked(h: *const CMarks) -> CMarked;
}
/// A beast the C made, as a recipe holds it.
pub struct Beast { pub is: RBeast, _mem: Box<CMem>, _r: BeastRecipe }
impl Beast {
    pub fn new(r: &BeastRecipe) -> Beast {
        let mut r = r.clone();
        r.strands = true;
        let mut m = CMem::new();
        let c = CRecipe { kind: Text { p: r.kind.as_ptr(), n: r.kind.len() }, sliders: [r.height, r.bulk, r.muscle, r.age, r.legs, r.neck, r.head, r.muzzle, r.ears, r.tail, r.claws, r.fur, r.horns, r.wings], tris: r.tris, seed: r.seed, shapes: L::default(), strands: r.strands, solid: r.solid };
        let (mut is, mut why) = ([std::ptr::null(); 2], std::ptr::null());
        assert!(unsafe { beast_painted(&mut *m, &c, &mut is, &mut why) }, "{:?}", unsafe { CStr::from_ptr(why) });
        Beast { is, _mem: m, _r: r }
    }
}

#[repr(C)] #[derive(Clone, Copy)] struct Bit { line: u32, whole: u32, a: V3, b: V3, wide: [f32; 2], deep: [f32; 2], from: f32, long: f32, seed: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct Dot { spot: u32, at: V3, up: V3, way: V3, long: f32, r: f32, tall: f32, seed: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct Box_ { at: u64, from: u32, to: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct Here { is: [f32; 8], way: V3 }
#[repr(C)] #[derive(Clone, Copy)] struct Sheet { from: [f32; 2], step: f32, size: [usize; 2], far: L<f32> }
#[repr(C)] #[derive(Clone, Copy)] struct Chart { uv: L<[f32; 2]>, round: f32, every: f32, soft: f32, sheet: Sheet }
#[repr(C)] struct CMarks { key: [u8; 32], bits: L<Bit>, dots: L<Dot>, side: f32, boxes: L<Box_>, held: L<u32>, skin: L<Here>, s: f32, charts: L<Chart> }
#[repr(C)] pub struct CMarked { of: *const CMarks, s: f32, skin: L<Here>, charts: usize, calls: [*const c_void; 3] }
/// The marks of a skin as the C has them (c_hide.rs holds the making of them against the Rust's) and what a picture asks of them.
pub struct Skin { pub is: CMarked, _of: Box<CMarks>, _keep: (Vec<Bit>, Vec<Dot>, Vec<Box_>, Vec<Here>, Vec<Chart>, std::sync::Arc<Marks>) }
impl Skin {
    pub fn key(&self) -> &[u8] { &self._of.key }
    pub fn new(a: &std::sync::Arc<Marks>) -> Skin {
        let a = a.clone();
        let keep = (
            a.bits.iter().map(|x| Bit { line: x.line as u32, whole: x.whole, a: x.a, b: x.b, wide: x.wide, deep: x.deep, from: x.from, long: x.long, seed: x.seed }).collect::<Vec<_>>(),
            a.dots.iter().map(|x| Dot { spot: x.spot as u32, at: x.at, up: x.up, way: x.way, long: x.long, r: x.r, tall: x.tall, seed: x.seed }).collect::<Vec<_>>(),
            a.boxes.iter().map(|x| Box_ { at: x.0, from: x.1, to: x.2 }).collect::<Vec<_>>(),
            a.skin.iter().map(|x| Here { is: x.is, way: x.way }).collect::<Vec<_>>(),
            a.charts.iter().map(|x| Chart { uv: l(&x.uv), round: x.round, every: x.every, soft: x.soft, sheet: Sheet { from: x.sheet.from, step: x.sheet.step, size: x.sheet.size, far: l(&x.sheet.far) } }).collect::<Vec<_>>(), a.clone());
        let of = Box::new(CMarks { key: a.key, bits: l(&keep.0), dots: l(&keep.1), side: a.side, boxes: l(&keep.2), held: l(&a.held), skin: l(&keep.3), s: a.s, charts: l(&keep.4) });
        Skin { is: unsafe { hide_marked(&*of) }, _of: of, _keep: keep }
    }
}
