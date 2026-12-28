//! `c/view` beside `src/view.rs` (and so relay-solid) and `src/video.rs`: assets built by the Rust's engine and pictured by both, every overlay and
//! view; made-up meshes; films of made-up frames. Run by `c/against.sh view`.
use relay_art::engine::Engine;
use relay_art::finish::Finished;
use relay_art::gltf::Overlay;
use relay_art::view::{self, Sheet, Views};
use relay_mesh::{Data, Domain, Mesh};
use std::ffi::{c_char, c_void, CStr, CString};

#[repr(C)] #[derive(Clone, Copy)] pub struct L<T> { p: *const T, n: usize, cap: usize }
impl<T> L<T> { fn of(v: &[T]) -> L<T> { L { p: v.as_ptr(), n: v.len(), cap: v.len() } } fn get(&self) -> &[T] { if self.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(self.p, self.n) } } } }
#[repr(C, align(16))] pub struct Mem([u64; 16]);
#[repr(C)] #[derive(Clone, Copy)] struct CData { kind: u32, list: L<u32> }
#[repr(C)] #[derive(Clone, Copy)] struct CLayer { name: *const c_char, by: u32, data: CData }
#[repr(C)] #[derive(Clone, Copy)] struct CMesh { at: L<[f32; 3]>, from: L<u32>, corners: L<u32>, layers: L<CLayer> }
#[repr(C)] struct CPane { view: *const c_char, flat: bool, across: f32, up: f32, area: [u32; 4] }
#[repr(C)] struct CSheet { wide: u32, high: u32, rgba: L<u8>, panes: L<CPane> }
#[repr(C)] struct CFilm { frames: *const *const u8, n: usize, size: [usize; 2], fps: f32 }
#[repr(C)] struct CMade { bytes: L<u8>, end: *const c_char, note: *const c_char }
#[repr(C)] struct CBy { of: *const c_void, through: *const c_void }
extern "C" {
    fn mem_open(m: *mut Mem);
    fn mem_close(m: *mut Mem);
    fn view_picture(m: *mut Mem, mesh: *const CMesh, mats: *const *const c_char, many: usize, overlay: u32, views: u32, size: u32, turn: f32, tilt: f32, threads: u32, out: *mut CSheet) -> bool;
    fn view_compare(m: *mut Mem, a: *const CSheet, b: *const CSheet, out: *mut CSheet) -> f32;
    fn view_png(m: *mut Mem, s: *const CSheet, threads: u32) -> L<u8>;
    fn view_fit(m: *mut Mem, png: *const u8, n: usize, side: u32, threads: u32, out: *mut L<u8>, size: *mut [u32; 2]) -> bool;
    fn film_encode(m: *mut Mem, f: *const CFilm, webm: bool, by: *const CBy, threads: u32) -> CMade;
    fn film_strip(m: *mut Mem, f: *const CFilm, most: usize, wide: usize, size: *mut [usize; 2]) -> L<u8>;
    fn film_run();
}
fn mem() -> Mem { let mut m = Mem([0; 16]); unsafe { mem_open(&mut m) }; m }
/// A mesh as the C has it, with what it points to.
struct Held { mesh: CMesh, _names: Vec<CString>, _layers: Vec<CLayer>, _from: Vec<u32> }
fn held(m: &Mesh) -> Held {
    fn raw<T>(v: &[T]) -> L<u32> { let l = L::of(v); L { p: l.p.cast(), n: l.n, cap: l.cap } }
    let names: Vec<CString> = m.layers.iter().map(|l| CString::new(&*l.name).unwrap()).collect();
    let layers: Vec<CLayer> = m.layers.iter().zip(&names).map(|(x, n)| {
        let (kind, list) = match &x.data { Data::F32(v) => (0, raw(v)), Data::V2(v) => (1, raw(v)), Data::V3(v) => (2, raw(v)), Data::Rgba8(v) => (3, raw(v)), Data::U32(v) => (4, raw(v)) };
        CLayer { name: n.as_ptr(), by: match x.domain { Domain::Point => 0, Domain::Face => 1, Domain::Corner => 2 }, data: CData { kind, list } }
    }).collect();
    let from: Vec<u32> = (0..=m.faces() as u32).map(|i| i * 3).collect();
    Held { mesh: CMesh { at: L::of(&m.positions), from: L::of(&from), corners: L::of(&m.corner_verts), layers: L::of(&layers) }, _names: names, _layers: layers, _from: from }
}
const OVER: [Overlay; 4] = [Overlay::Materials, Overlay::Wear, Overlay::Dirt, Overlay::Parts];
const VIEWS: [Views; 5] = [Views::Sheet, Views::Front, Views::Side, Views::Top, Views::Solid];
fn first(a: &[u8], b: &[u8]) -> Option<usize> { if a.len() != b.len() { return Some(usize::MAX) } a.iter().zip(b).position(|p| p.0 != p.1) }
fn one(f: &Finished, o: usize, v: usize, size: u32, eye: Option<(f32, f32)>, seen: &mut [usize; 2]) {
    let a = view::picture(f, OVER[o], VIEWS[v], size, eye);
    let (h, names) = (held(&f.mesh), f.mats.iter().map(|m| CString::new(m.as_str()).unwrap()).collect::<Vec<_>>());
    let ptrs: Vec<*const c_char> = names.iter().map(|n| n.as_ptr()).collect();
    let (turn, tilt) = eye.unwrap_or((35., 25.));
    unsafe {
        let (mut m, mut b): (Mem, CSheet) = (mem(), std::mem::zeroed());
        assert!(view_picture(&mut m, &h.mesh, ptrs.as_ptr(), ptrs.len(), o as u32, v as u32, size, turn, tilt, 3, &mut b));
        let what = format!("{} {o} {v} {size} {eye:?}", f.name);
        assert_eq!((a.width, a.height), (b.wide, b.high), "{what}");
        for (p, q) in a.panes.iter().zip(b.panes.get()) {
            assert_eq!((p.view.as_str(), p.area), (CStr::from_ptr(q.view).to_str().unwrap(), q.area), "{what}");
            assert_eq!((p.across.map(f32::to_bits), p.up.map(f32::to_bits)), if q.flat { (Some(q.across.to_bits()), Some(q.up.to_bits())) } else { (None, None) }, "{what} {}", p.view);
        }
        let at = first(&a.rgba, b.rgba.get());
        assert_eq!(at.map(|i| (i / 4 % a.width as usize, i / 4 / a.width as usize, a.rgba[i / 4 * 4..].first_chunk::<4>().copied(), b.rgba.get()[i / 4 * 4..].first_chunk::<4>().copied())), None, "{what}");
        assert_eq!(a.panes.len(), b.panes.n);
        if size < 200 { assert_eq!(first(&view::png(&a), view_png(&mut m, &b, 2).get()), None, "{what}") }
        (seen[0], seen[1]) = (seen[0] + 1, seen[1] + a.rgba.len() / 4);
        mem_close(&mut m);
    }
}
#[test]
fn assets_as_both_picture_them() {
    let (e, mut seen, mut n) = (Engine::default(), [0; 2], 0usize);
    for file in ["modelling.star", "home.star", "robots.star", "sculpt.star", "textures.star", "brook.star"] {
        let text = std::fs::read_to_string(format!("recipes/{file}")).unwrap();
        let recipe = match e.recipe(file, &text) { Ok(r) => r, Err(x) => { println!("{file}: {}", x.message); continue } };
        for a in recipe.assets.iter().filter(|a| a.done.is_some() && a.texture.is_none()).take(6) {
            let Ok((_, o, _)) = e.build(file, &text, &[a.name.clone()]) else { continue };
            let Some(o) = o.first() else { continue };
            for k in 0..4 { one(&o.built.finished, k, 0, 200 + 37 * (n as u32 % 5), None, &mut seen); one(&o.built.finished, (n + k) % 4, k + 1, 64 + 61 * (n as u32 % 3), Some((n as f32 * 47.3 - 200., 91. - n as f32 * 13.7 % 190.)), &mut seen); n += 1 }
        }
    }
    println!("{} pictures alike, {} pixels", seen[0], seen[1]);
    assert!(seen[0] > 40);
}
/// Loose triangles of any size and way, some flat, some doubled, points that no number is near.
#[test]
fn made_up_meshes() {
    let (mut s, mut seen) = (7u64, [0; 2]);
    let mut r = move || { s ^= s << 13; s ^= s >> 7; s ^= s << 17; (s >> 40) as f32 / 16777216. };
    for i in 0..160usize {
        let (points, faces) = (3 + (r() * 40.) as usize, 1 + (r() * 60.) as usize);
        let by = [1., 1e-3, 1e4, 0.2][i % 4];
        let at: Vec<[f32; 3]> = (0..points).map(|_| [0; 3].map(|_| if r() < 0.15 { 0. } else if r() < 0.1 { -0. } else { (r() - 0.5) * by })).collect();
        let corners: Vec<u32> = (0..faces * 3).map(|_| (r() * points as f32) as u32).collect();
        let mut m = Mesh::from_triangles(at, corners.as_chunks::<3>().0);
        let n = corners.len();
        if i % 5 > 0 { m.set_layer("normal", Domain::Corner, Data::V3((0..n).map(|_| [0; 3].map(|_| r() * 2. - 1.)).collect::<Vec<_>>().into())) }
        if i % 3 > 0 { m.set_layer("color", Domain::Corner, Data::Rgba8((0..n).map(|_| [0; 4].map(|_| (r() * 256.) as u8)).collect::<Vec<_>>().into())) }
        if i % 7 > 1 { m.set_layer("uv", Domain::Corner, Data::V2((0..n).map(|_| [r().round(), r()]).collect::<Vec<_>>().into())) }
        if i % 2 > 0 { m.set_layer("part", Domain::Face, Data::U32((0..faces).map(|_| (r() * 9.) as u32).collect::<Vec<_>>().into())) }
        m.set_layer("mat", Domain::Face, Data::U32((0..faces).map(|k| (k % 3) as u32).collect::<Vec<_>>().into()));
        let mut f = Engine::default().build("x.star", "a = Asset(\"SM_X\")\na.box((1, 1, 1))\na.done()\n", &["SM_X".into()]).unwrap().1[0].built.finished.clone();
        (f.mesh, f.mats) = (m, vec!["Oak".into(), "Fern".into(), "LEAF_x".into()]);
        for k in 0..3 { one(&f, (i + k) % 4, (i / 4 + k) % 5, 64 + (r() * 200.) as u32, Some((r() * 720. - 360., r() * 200. - 100.)), &mut seen) }
    }
    println!("{} made-up pictures alike, {} pixels", seen[0], seen[1]);
}
#[test]
fn compared_and_made_to_fit() {
    let mut s = 3u64;
    let mut r = move || { s ^= s << 13; s ^= s >> 7; s ^= s << 17; (s >> 40) as usize };
    for i in 0..40 {
        let mut make = |w: u32, h: u32| Sheet { width: w, height: h, rgba: (0..w * h).flat_map(|_| if r() % 3 == 0 { [46, 48, 52, 255] } else { [(r() % 60) as u8, 48, 52, if i % 4 == 0 { r() as u8 } else { 255 }] }).collect(), panes: Vec::new() };
        let (a, b) = (make(60 + i, 50), make(64, 40 + i));
        let c = |s: &Sheet| CSheet { wide: s.width, high: s.height, rgba: L::of(&s.rgba), panes: L { p: std::ptr::null(), n: 0, cap: 0 } };
        let (d, share) = view::compare(&a, &b);
        unsafe {
            let (mut m, mut o): (Mem, CSheet) = (mem(), std::mem::zeroed());
            assert_eq!(view_compare(&mut m, &c(&a), &c(&b), &mut o).to_bits(), share.to_bits());
            assert_eq!((first(&d.rgba, o.rgba.get()), d.width, d.height), (None, o.wide, o.high));
            let (png, side, mut size, mut out) = (view::png(&a), 20 + i * 3, [0; 2], L { p: std::ptr::null(), n: 0, cap: 0 });
            let is = view_fit(&mut m, png.as_ptr(), png.len(), side, 2, &mut out, &mut size);
            assert_eq!(view::fit(&png, side), is.then(|| (out.get().to_vec(), size[0], size[1])));
            assert!(!view_fit(&mut m, png.as_ptr(), png.len() / 2, side, 2, &mut out, &mut size) && view::fit(&png[..png.len() / 2], side).is_none());
            mem_close(&mut m);
        }
    }
}
#[test]
fn films() {
    use relay_art::video;
    let room = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("target/against/room-film");
    std::fs::create_dir_all(&room).unwrap();
    let dir = CString::new(room.to_str().unwrap()).unwrap();
    for (i, (w, h, n, fps, webm)) in [(32, 18, 7, 12.0f32, false), (33, 21, 3, 7.5, false), (24, 24, 5, 30., true), (16, 16, 1, 0.5, false), (64, 40, 20, 24., false)].into_iter().enumerate() {
        let frames: Vec<Vec<u8>> = (0..n).map(|k| (0..w * h * 3).map(|j| ((j * 7 + k * 31 + j * j / 97) % 256) as u8).collect()).collect();
        let a = video::Film { frames: &frames, size: [w, h], fps };
        let ptrs: Vec<*const u8> = frames.iter().map(|f| f.as_ptr()).collect();
        let f = CFilm { frames: ptrs.as_ptr(), n, size: [w, h], fps };
        unsafe {
            let mut m = mem();
            for path in [true, false] {
                // With no ffmpeg on the PATH both make a PNG that moves.
                if !path { std::env::set_var("PATH", "/nonexistent") }
                let was = video::encode(&a, webm, &room);
                let is = film_encode(&mut m, &f, webm, &CBy { of: dir.as_ptr().cast(), through: film_run as *const c_void }, 2);
                if !path { std::env::set_var("PATH", "/usr/bin:/bin") }
                assert_eq!((first(&was.bytes, is.bytes.get()), was.end, was.note.clone()), (None, CStr::from_ptr(is.end).to_str().unwrap(), (!is.note.is_null()).then(|| CStr::from_ptr(is.note).to_str().unwrap().to_string())), "{i} {path}");
                println!("film {i}: {} bytes {}", was.bytes.len(), was.end);
            }
            let mut size = [0; 2];
            for most in [1, 4, 8] { let (s, z) = video::strip(&a, most, 100); assert_eq!((first(&s, film_strip(&mut m, &f, most, 100, &mut size).get()), z), (None, size)) }
            mem_close(&mut m);
        }
    }
    let _ = std::fs::remove_dir(&room);
}
