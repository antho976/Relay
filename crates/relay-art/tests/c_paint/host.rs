//! What the parts above c/paint find and answer, here from the Rust: what src/tex/paint.rs finds of the model before it paints, and its
//! fields asked for the places of a C batch.
use super::field::*;
use relay_art::tex::field::{self, Batch, Field, Scene};
use relay_art::tex::orn::{self, Place};
use relay_art::tex::paint::{self, Ask};
use relay_art::tex::way::Way;
use relay_art::tex::{courses, grain, hide, planks, scan, sewn, visage, Layer, Paint};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, mul, V3};
use std::ffi::{c_char, c_void, CStr};

pub struct Found { pub scene: Scene, pub sheets: Option<orn::Sheets>, pub skinned: bool, pub notes: Vec<String> }

/// src/tex/paint.rs, `paint`: all between the metres of its faces and its heights.
pub fn found(ask: &Ask) -> Found {
    let side = ask.side;
    let body = ask.high.map_or(ask.model.mesh, |h| &h.mesh);
    let (layout, mesh) = (ask.model.layout, ask.model.mesh);
    let metres: Vec<f32> = (0..mesh.faces()).map(|f| {
        let u = [0, 1, 2].map(|k| layout.uv[f * 3 + k]);
        let flat = ((u[1][0] - u[0][0]) * (u[2][1] - u[0][1]) - (u[1][1] - u[0][1]) * (u[2][0] - u[0][0])).abs() / 2.;
        if flat > 1e-14 { (mesh.face_area(f) / flat).sqrt() / side as f32 } else { 0.001 }
    }).collect();
    let mut sorted: Vec<f32> = metres.iter().zip(&layout.piece).filter(|(_, p)| **p != u32::MAX).map(|(m, _)| *m).collect();
    sorted.sort_unstable_by(f32::total_cmp);
    let px = sorted.get(sorted.len() / 2).copied().unwrap_or(0.001);
    let mut scene = Scene { tile: ask.tile, frames: paint::frames(body), ..Default::default() };
    let coats: Vec<&Layer> = ask.layers.iter().flatten().flatten().chain(&ask.over).copied().collect();
    let any = |l: &Layer, is: &dyn Fn(&Field) -> bool| l.fields().any(|x| { let mut any = false; x.each(&mut |x| any |= is(x)); any });
    let uses = |is: &dyn Fn(&Field) -> bool, all: bool| -> Vec<bool> { ask.layers.iter().map(|l| l.as_ref().is_some_and(|l| all || l.iter().any(|l| any(l, is)))).collect() };
    if ask.tile.is_none() {
        let wood = |x: &Field| matches!(x, Field::Noise(p) if p.boards > 0.);
        let uses = uses(&wood, ask.over.iter().any(|l| any(l, &wood)));
        let slot = mesh.u32s("mat");
        if uses.contains(&true) { scene.planks = planks::Planks::new(mesh, |f| uses.get(slot.map_or(0, |s| s[f] as usize)).copied().unwrap_or(false)).into() }
    }
    let mut named: Vec<&Field> = Vec::new();
    for l in &coats { for f in l.fields() { f.each(&mut |x| if matches!(x, Field::Line { .. } | Field::Stitch { .. } | Field::Stamp { .. } | Field::Ornament { .. } | Field::Raised { .. } | Field::Sunk { .. } | Field::Noise(_)) && !named.contains(&x) { named.push(x) }) } }
    let mut names: Vec<&str> = Vec::new();
    coats.iter().flat_map(|l| l.fields()).chain(&ask.shade).for_each(|f| f.each(&mut |x| match x {
        Field::Mark(n) if !names.contains(&n.as_str()) => names.push(n),
        Field::Visage(v) => { v.ready(); if !names.contains(&visage::MARKS[0]) { names.extend(visage::MARKS) } }
        _ => {}
    }));
    scene.marks = names.iter().filter_map(|n| body.f32s(&format!("mark:{n}")).map(|v| (n.to_string(), v.to_vec()))).collect();
    let skinned = coats.iter().any(|l| any(l, &|x| matches!(x, Field::Hide { of: Some(_), .. })));
    let mut strewn: Vec<(&hide::Beast, u8)> = Vec::new();
    coats.iter().flat_map(|l| l.fields()).for_each(|f| f.each(&mut |x| if let Field::Pelt { of, is } = x { if let Some(r) = is.strewn() { if !strewn.contains(&(of, r)) { strewn.push((of, r)) } } }));
    for (of, r) in strewn {
        let uses = uses(&|x| matches!(x, Field::Pelt { of: o, is } if is.strewn() == Some(r) && o == of), false);
        let slot = body.u32s("mat");
        let tris: Vec<[u32; 3]> = (0..body.faces()).filter(|f| slot.is_none_or(|s| uses.get(s[*f] as usize).copied().unwrap_or(false))).map(|f| { let v = body.face_verts(f); [v[0], v[1], v[2]] }).collect();
        if r == hide::NAP {
            let laid: Vec<usize> = (0..mesh.faces()).filter(|f| layout.piece[*f] != u32::MAX).collect();
            let near = Bvh::new(laid.iter().map(|f| [0, 1, 2].map(|k| mesh.positions[mesh.face_verts(*f)[k] as usize])).collect());
            let fine: Vec<f32> = tris.iter().map(|t| { let mid = mul(t.iter().fold([0.; 3], |s, v| add(s, body.positions[*v as usize])), 1. / 3.); near.nearest(mid, 0.1).map_or(px, |h| metres[laid[h.2 as usize]].clamp(0.2 * px, 5. * px)) }).collect();
            scene.naps.push((of.clone(), of.nap(&body.positions, &tris, &fine)))
        } else { scene.strewn.push((of.clone(), r, of.strew(r, &body.positions, &tris))) }
    }
    let worn = |w: &Way| {
        let asks = |x: &Field| match x { Field::Line { points, .. } | Field::Stitch { points, .. } => points == w, Field::Ornament { of, .. } => matches!(&of.place, Place::Along(p) if p == w), _ => false };
        let slot = body.u32s("mat").filter(|_| !ask.over.iter().any(|l| any(l, &asks)))?;
        let uses = uses(&asks, false);
        let on: Vec<bool> = slot.iter().map(|s| uses.get(*s as usize).copied().unwrap_or(false)).collect();
        (on.iter().any(|x| !x) && on.iter().any(|x| *x)).then_some(on)
    };
    paint::lay(&named, px, || Bvh::of(body), worn, &mut scene);
    let mut notes = Vec::new();
    if named.iter().any(|f| matches!(f, Field::Ornament { of, .. } if matches!(&of.place, Place::Along(w) if scene.lines.iter().any(|l| l.inside && l.is(w))))) {
        notes.push("an ornament's along= runs through the inside of what it is on, so that it lies now on one side of it and now on the other: put its points a little outside the side that is meant".to_string());
    }
    let sheets = named.iter().any(|f| matches!(f, Field::Ornament { of, .. } if of.place == Place::Panels)).then(|| orn::Sheets::new(ask.model));
    for f in &named {
        let Field::Ornament { of, .. } = f else { continue };
        if let Some(sheets) = sheets.as_ref().filter(|_| of.place == Place::Panels && !scene.sets.iter().any(|s| s.0 == **of)) {
            let asks = |x: &Field| matches!(x, Field::Ornament { of: o, .. } if o == of);
            let uses = uses(&asks, ask.over.iter().any(|l| any(l, &asks)));
            let found = orn::panels(of, mesh, sheets, &uses, px);
            if found.panels.is_empty() {
                let on: Vec<&str> = ask.names.iter().zip(&uses).filter(|x| *x.1).map(|x| x.0.as_str()).collect();
                notes.push(format!("an ornament on {} found no piece wide enough for it: along=[points] is a band down it, at= and across= one medallion, or a finer line=", if on.is_empty() { "all of it".to_string() } else { on.join(", ") }))
            }
            scene.sets.push(((**of).clone(), found));
        }
        if of.design.line < 2. * px as f64 { notes.push(format!("an ornament's lines are {:.1} mm and a pixel is {:.2} mm: too fine to be seen; a larger size= or line=", of.design.line * 1e3, px * 1e3)) }
    }
    if ask.tile.is_none() && named.iter().any(|f| matches!(f, Field::Noise(p) if matches!(p.kind, field::Kind::Bricks | field::Kind::Brick | field::Kind::Heads))) { scene.courses = courses::of(body, scene.frames.len()) }
    if coats.iter().any(|l| any(l, &|x| matches!(x, Field::Sewn { .. }))) { scene.seams = sewn::Seams::new(mesh) }
    Found { scene, sheets, skinned, notes }
}

#[repr(C)] pub struct CStuffs {
    pub of: *const c_void,
    along: extern "C" fn(*const c_void, *const CWhat) -> *const c_void,
    marks: extern "C" fn(*const c_void, *mut super::both::c::Mem, *const CWhat, *mut L<*const c_char>) -> bool,
    find: extern "C" fn(*const c_void, *const c_void, *mut L<*const c_char>) -> *const c_void,
    above: CAbove,
    grain: extern "C" fn(*const c_void, u32, V3, V3, *mut CGrain) -> bool,
    scans: CScans,
    mark: extern "C" fn(*const FineOf, usize) -> [u8; 3],
    fine: extern "C" fn(*const c_void, *mut super::both::c::Mem, *const FineAsk, *mut L<u8>) -> bool,
}
#[repr(C)] pub struct CGrain { axes: [V3; 3], cut: bool }
#[repr(C)] pub struct FineOf { tile: u8, much: f32 }
#[repr(C)] pub struct FineAsk { marks: L<[u8; 3]>, ask: *const c_void, frames: L<CFrame>, found: *const c_void, metres: L<f32>, large: L<f32>, threads: u32 }

/// One painting's: what is asked, and what was found for it.
pub struct Host<'a> { pub ask: &'a Ask<'a>, pub found: Found, pub kept: std::sync::Mutex<Kept>, pub more: Vec<&'static Host<'static>> }
unsafe extern "C" { fn mem_grow(m: *mut super::both::c::Mem, old: *mut u8, cap: *mut usize, want: usize, size: usize) -> *mut u8; }
unsafe fn push<T>(m: *mut super::both::c::Mem, to: *mut L<T>, x: T) {
    unsafe {
        let to = &mut *to;
        if to.n == to.cap { to.p = mem_grow(m, to.p.cast(), &mut to.cap, to.n + 1, size_of::<T>()).cast() }
        to.p.add(to.n).write(x);
        to.n += 1;
    }
}
// SAFETY of all of them: `of` is the `Host` of the painting at work, which outlives it, and the rest is of the C's own lists.
unsafe fn host<'a>(of: *const c_void) -> &'a Host<'a> { unsafe { &*of.cast() } }
unsafe fn it<'a>(w: *const CWhat) -> &'a Field { unsafe { &*(*w).of.cast() } }
fn batch(h: &Host, b: &CBatch) -> Batch {
    unsafe {
        let (a, side) = (h.ask, h.ask.side);
        let mut o = Batch::default();
        (o.px, o.mat, o.turn) = (b.px, b.mat, b.turned.then_some(b.turn));
        (o.p, o.n, o.flat, o.uv, o.part, o.at, o.of) = (b.p.get().to_vec(), b.n.get().to_vec(), b.flat.get().to_vec(), b.uv.get().to_vec(), b.part.get().to_vec(), b.at.get().to_vec(), b.of.get().to_vec());
        for at in b.at.get() {
            let at = *at as usize;
            let face = a.faces[at] as usize;
            let (_, k) = a.model.points(face as u32, side, (at % side) as f32 + 0.5, (at / side) as f32 + 0.5);
            if let Some(l) = &h.found.sheets { o.lay.push((l.id[face], [0, 1].map(|i| (0..3).map(|j| l.at[face * 3 + j][i] * k[j]).sum()))) }
            if let Some(l) = &h.found.scene.seams { o.sewn.push(l.place(face, k)) }
            if let Some(w) = h.found.scene.planks.of.get(face) { o.wood.push(*w) }
        }
        o
    }
}
extern "C" fn along(of: *const c_void, w: *const CWhat) -> *const c_void {
    unsafe { match it(w) { Field::Ornament { of: o, .. } => match &o.place { Place::Along(p) => way_c(p, &mut host(of).kept.lock().unwrap()), _ => std::ptr::null() }, _ => std::ptr::null() } }
}
extern "C" fn marks(of: *const c_void, m: *mut super::both::c::Mem, w: *const CWhat, to: *mut L<*const c_char>) -> bool {
    unsafe {
        if let Field::Visage(_) = it(w) { let mut k = host(of).kept.lock().unwrap(); for n in visage::MARKS { push(m, to, k.text(n)) } }
        matches!(it(w), Field::Hide { of: Some(_), .. })
    }
}
/// It begins with the memory what is found lives in.
extern "C" fn find(of: *const c_void, p: *const c_void, notes: *mut L<*const c_char>) -> *const c_void {
    // Of several pictures, the one whose pixels are on the same faces: `faces` is the third thing in what is asked, which is the second here.
    let of = unsafe {
        let faces = (*(*p.cast::<*const *const c_void>().add(1)).add(2).cast::<L<u32>>()).get();
        host(of).more.iter().find(|h| h.ask.faces == faces).map_or(of, |h| std::ptr::from_ref::<Host>(h).cast())
    };
    unsafe { let h = host(of); let m = *p.cast::<*mut super::both::c::Mem>(); for n in &h.found.notes { let t = h.kept.lock().unwrap().text(n); push(m, notes, t) } }
    of
}
extern "C" fn run(of: *const c_void, w: *const c_void, b: *mut CBatch, s: *const CScene, out: L<f32>) {
    unsafe {
        let _ = s;
        let h = host(of);
        it(w.cast()).run(&batch(h, &*b), &h.found.scene, std::slice::from_raw_parts_mut(out.p, out.n))
    }
}
extern "C" fn boards(of: *const c_void, b: *const CBatch, wide: f64, out: L<CBoard>) -> bool {
    unsafe {
        let (h, b) = (host(of), &*b);
        let w = &h.found.scene.planks;
        if w.all.is_empty() { return false }
        let none = planks::At { off: f32::MAX, ..Default::default() };
        for (i, o) in std::slice::from_raw_parts_mut(out.p, out.n).iter_mut().enumerate() {
            let a = w.get(h.ask.faces[b.at.get()[i] as usize]).map_or(none, |k| k.at(b.p.get()[i], b.n.get()[i], wide));
            *o = CBoard { p: a.p, seed: a.seed, off: a.off };
        }
        true
    }
}
extern "C" fn ends(of: *const c_void, b: *const CBatch, out: L<f32>) -> bool {
    unsafe {
        let (h, b) = (host(of), &*b);
        let w = &h.found.scene.planks;
        if w.all.is_empty() { return false }
        for (i, o) in std::slice::from_raw_parts_mut(out.p, out.n).iter_mut().enumerate() { *o = w.get(h.ask.faces[b.at.get()[i] as usize]).map_or(0., |w| w.end(b.p.get()[i], b.n.get()[i])) }
        true
    }
}
extern "C" fn course(of: *const c_void, b: *const CBatch, long: f32, high: f32, out: L<[f32; 2]>) -> bool {
    unsafe {
        let (h, b) = (host(of), &*b);
        for (i, o) in std::slice::from_raw_parts_mut(out.p, out.n).iter_mut().enumerate() { if let Some(c) = h.found.scene.courses.get(b.part.get()[i] as usize) { *o = c.at(b.p.get()[i], b.n.get()[i], long, high) } }
        true
    }
}
extern "C" fn wood(of: *const c_void, face: u32, at: V3, n: V3, out: *mut CGrain) -> bool {
    unsafe {
        let Some(p) = host(of).found.scene.planks.get(face) else { return false };
        let x = p.axes_at(at);
        *out = CGrain { axes: if p.along(n) == p.axes[1] { [x[1], x[2], x[0]] } else { x }, cut: p.cut };
        true
    }
}
extern "C" fn color(_: *const c_void, w: *const c_void, b: *const CBatch, s: *const CScene, out: L<V3>) -> bool {
    unsafe {
        let (Paint::Scan { of, tint, scale }, b, s) = (&*(*w.cast::<CWhat>()).of.cast::<Paint>(), &*b, &*s) else { return false };
        let Some(l) = scan::Laid::new(of, *scale, s.tiled.then_some(s.tile), b.px) else { return false };
        for (i, o) in std::slice::from_raw_parts_mut(out.p, out.n).iter_mut().enumerate() { *o = l.color(tint, b.p.get()[i], b.n.get()[i]) }
        true
    }
}
extern "C" fn mark(all: *const FineOf, n: usize) -> [u8; 3] {
    let m = grain::Mark::of(unsafe { std::slice::from_raw_parts(all, n) }.iter().map(|f| (f.tile, f.much)));
    [m.tile[0], m.tile[1], m.much]
}
extern "C" fn fine(of: *const c_void, m: *mut super::both::c::Mem, a: *const FineAsk, out: *mut L<u8>) -> bool {
    unsafe {
        let (h, a) = { let _ = of; (host((*a).found), &*a) };
        let (ask, mesh, layout) = (h.ask, h.ask.model.mesh, h.ask.model.layout);
        let marks: Vec<grain::Mark> = a.marks.get().iter().map(|m| grain::Mark { tile: [m[0], m[1]], much: m[2] }).collect();
        let runs = grain::runs(mesh, layout, &paint::frames(mesh), &h.found.scene.planks, ask.grain.unwrap(), a.metres.get());
        let (slot, large) = (mesh.u32s("mat"), a.large.get());
        let of = |f: u32| { let k = slot.map_or(0, |s| s[f as usize] as usize); (k, large.get(k).copied().unwrap_or(1.)) };
        for b in grain::compose(&marks, ask.faces, ask.side, &runs, &layout.piece, of, ask.margin, ask.tile.is_some()) { push(m, out, b) }
        true
    }
}
pub fn stuffs(h: &Host) -> CStuffs {
    let of = std::ptr::from_ref(h).cast();
    CStuffs { of, along, marks, find, above: CAbove { of: std::ptr::null(), run: Some(run), line: None, off: None, boards: Some(boards), ends: Some(ends), course: Some(course) }, grain: wood, scans: CScans { of: std::ptr::null(), color: Some(color) }, mark, fine }
}
pub fn words(l: &L<*const c_char>) -> Vec<String> { unsafe { l.get().iter().map(|p| CStr::from_ptr(*p).to_str().unwrap().to_string()).collect() } }
