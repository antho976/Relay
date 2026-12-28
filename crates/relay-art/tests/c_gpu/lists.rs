//! What the graphics card is told of a picture's things, as c/gpu/gpu.h has it: made of the Rust's own by what the card asks of it there, and
//! as plain numbers, so that what the C tells of its own (c/gpu/told.h) can be held against it. For any test that has both.
#![allow(dead_code)]
use relay_art as rust;
use relay_mesh::math::V3;
use std::ffi::c_void;

pub type P = *const c_void;
pub type M = *mut c_void;
type V2 = [f32; 2];
#[repr(C)] #[derive(Clone, Copy, Default)] pub struct MaybeV3 { pub is: bool, pub at: V3 }
impl From<Option<V3>> for MaybeV3 { fn from(a: Option<V3>) -> Self { MaybeV3 { is: a.is_some(), at: a.unwrap_or_default() } } }
#[repr(C)] pub struct List<T> { pub p: *mut T, pub n: usize, pub cap: usize }
impl<T> List<T> { pub fn of(v: &[T]) -> List<T> { List { p: v.as_ptr().cast_mut(), n: v.len(), cap: v.len() } } }
#[repr(C)] #[derive(Clone, Copy)] pub struct Strips { pub dense: f32, pub shine: f32, pub wet: f32, pub thin: f32, pub kind: u32 }
/// Keeps what a list looks into.
#[derive(Default)]
pub struct Keep(Vec<Box<dyn std::any::Any>>);
impl Keep { pub fn put<T: 'static>(&mut self, t: T) -> *const T { let b = Box::new(t); let p = &*b as *const T; self.0.push(b); p } }

pub type U3 = [usize; 3];
#[repr(C)] pub struct Tile { pub levels: usize, pub side: *const usize, pub px: *const P }
#[repr(C)] pub struct Coat { pub tile: Tile, pub high: bool, pub metres: f64, pub up: [f64; 2], pub height: [f64; 2], pub share: f64, pub patch: f64, pub ragged: f64, pub low: f64, pub bed: f64, pub path: f64, pub mean: [f64; 4], pub dry: f64, pub far: f64, pub open: f32 }
#[repr(C)] pub struct Cover { pub seed: u32, pub along: bool, pub is_wet: bool, pub wide: f32, pub bands: f64, pub band: f64, pub streaks: f64, pub uneven: f64, pub wear: f64, pub dirt: f64, pub wet: f64, pub stain: [f64; 3], pub rain: f64, pub coats: *const Coat, pub n: usize }
#[repr(C)] pub struct Water { pub falls: bool, pub ripples: Tile, pub white: Tile, pub ripple: f32, pub foam: f32, pub metres: V2, pub murk: MaybeV3, pub per: f32 }
#[repr(C)] pub struct Grain { pub side: usize, pub px: P, pub metres: f32, pub strength: f32 }
#[repr(C)] pub struct Fine { pub size: V2, pub side: usize, pub copies: usize, pub px: *const P }
#[repr(C)] pub struct Opens {
    pub of: P, pub cover: extern "C" fn(P, M, *const P, *mut Cover) -> bool, pub water: extern "C" fn(P, M, *const P, *mut Water) -> bool,
    pub grain: extern "C" fn(P, *const P, *mut Grain) -> bool, pub tile: extern "C" fn(P, u32, *mut Fine) -> bool,
}      // c: GpuOpens
#[repr(C)] #[derive(Clone, Copy)] pub struct Places { pub n: U3, pub lo: V3, pub per: V3 }
#[repr(C)] pub struct Cloud { pub n: U3, pub lo: V3, pub step: f32, pub thick: List<f32>, pub heat: List<f32>, pub blocks: List<f32>, pub wide: U3, pub lost: bool }
#[repr(C)] pub struct Puff { pub cloud: *const Cloud, pub at: V3, pub size: f32, pub thick: f32, pub color: V3, pub ahead: f32, pub fire: [V3; 2], pub glow: f32 }
#[repr(C)] pub struct HazeLayer { pub thick: f32, pub color: V3, pub far: MaybeV3, pub lies: bool, pub low: [f32; 2], pub uneven: f32, pub billows: f32, pub seed: u32 }
#[repr(C)] pub struct Haze { pub mid: V3, pub reach: f32, pub ahead: f32, pub layers: List<HazeLayer>, pub sharp: V3, pub turns: V3, pub turned: f32 }
#[repr(C)] pub struct Hung { pub puff: *const Puff, pub soft: *const f32, pub soft_n: U3, pub lo: V3, pub hi: V3, pub step: f32, pub eye: Places, pub coarse: Places, pub light: usize, pub flame: *const u32, pub flames: usize }
#[repr(C)] pub struct Air { pub haze: *const Haze, pub places: Places, pub clouds: *const Hung, pub n: usize, pub stir: *const [f32; 4], pub stirs: usize, pub fine: f32, pub rounds: usize }
#[repr(C)] pub struct Far { pub n: U3, pub words: [u32; 32], pub shafts: bool, pub stir: *const [f32; 4], pub stirs: usize, pub spray: *const [f32; 5], pub sprays: usize, pub skies: *const [V3; 2] }
#[repr(C)] pub struct Line { pub at: [V3; 2], pub r: V2, pub c: [V3; 2], pub dot: bool, pub hides: f32 }
#[repr(C)] pub struct Node { pub lo: V3, pub hi: V3, pub from: u32, pub many: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Skin { pub n: usize, pub v: *const [f32; 4], pub many: usize }
#[repr(C)] #[derive(Clone, Copy)] pub struct Noise { pub seed: u32, pub slopes: *const V3, pub many: usize }
#[repr(C)] pub struct Fire { pub lo: V3, pub hi: V3, pub mid: V3, pub blue: V3, pub round: f32, pub much: f32, pub r: f32, pub much_blue: f32, pub axis: [V3; 33], pub wide: f32, pub n: U3, pub v: *const V3, pub many: usize }
#[repr(C)] pub struct Ball { pub at: V3, pub goes: V3, pub r: f32, pub reach: f32, pub kind: u32, pub ramp: [V3; 3], pub px: f32, pub wild: f32, pub rise: f32, pub by: f32, pub licks: V2, pub rims: u32, pub skins: [Skin; 3], pub noises: [Noise; 2], pub celled: bool, pub side: usize, pub nears: usize, pub cells: usize, pub near: *const [u32; 3], pub cell: *const [f32; 4], pub fire: Fire }
#[repr(C)] pub struct Mist { pub lo: V3, pub step: f32, pub n: U3, pub heat: *const f32, pub many: usize, pub ramp: [V3; 3], pub glow: f32 }
#[repr(C)] pub struct Cast { pub light: usize, pub flame: *const u32, pub flames: usize, pub lo: V3, pub wide: f32, pub n: U3, pub burns: *const V3, pub many: usize }
#[repr(C)] pub struct Char { pub foot: V3, pub round: f32, pub high: f32, pub block: f32, pub seed: u32, pub breath: f32, pub ramp: [V3; 3], pub by: f32 }
#[repr(C)] pub struct Glows { pub lines: List2<Line>, pub moments: usize, pub nodes: List2<Node>, pub order: List2<u32>, pub balls: List2<Ball>, pub mists: List2<Mist>, pub casts: List2<Cast>, pub chars: List2<Char>, pub tiles: [u64; 4], pub lo: V3, pub hi: V3 }
/// A list with no room beyond it.
#[repr(C)] pub struct List2<T> { pub p: *const T, pub n: usize }
pub fn l2<T: 'static>(k: &mut Keep, v: Vec<T>) -> List2<T> { let v = unsafe { &*k.put(v) }; List2 { p: v.as_ptr(), n: v.len() } }
#[repr(C)] pub struct HairKind { pub numbers: [f32; 26], pub table: *const [f32; 4], pub many: usize }
#[repr(C)] pub struct Hair { pub parts: P, pub n: usize, pub own: List2<[u32; 3]>, pub kinds: List2<HairKind>, pub named: List2<Strips>, pub lo: V3, pub cell: f32, pub cells: U3, pub at: P, pub n_at: usize, pub open: *const f32, pub n_open: usize }
pub fn tile(k: &mut Keep, t: &rust::render::cover::Tile) -> Tile {
    let side: Vec<usize> = t.levels.iter().map(|l| l.0).collect();
    let px: Vec<P> = t.levels.iter().map(|l| l.1.as_ptr().cast()).collect();
    let (side, px) = (l2(k, side), l2(k, px));
    Tile { levels: side.n, side: side.p, px: px.p }
}
pub fn keep<'a>(of: P) -> &'a mut Keep { unsafe { &mut *of.cast_mut().cast() } }
pub extern "C" fn cover(k: P, _: M, a: *const P, out: *mut Cover) -> bool {
    let (of, tiles, open, wide) = unsafe { &*(*a).cast::<rust::render::cover::Cover>() }.parts();
    let k = keep(k);
    let coats: Vec<Coat> = of.coats.iter().zip(tiles).zip(open).map(|((c, t), open)| Coat {
        tile: tile(k, t), high: c.height.is_some(), metres: c.metres, up: c.up, height: c.height.unwrap_or_default(), share: c.share, patch: c.patch, ragged: c.ragged, low: c.low, bed: c.bed, path: c.path, mean: c.mean, dry: c.dry, far: c.far, open: *open }).collect();
    let coats = l2(k, coats);
    unsafe { out.write(Cover { seed: of.seed, along: of.along, is_wet: of.wet.is_some(), wide, bands: of.bands, band: of.band, streaks: of.streaks, uneven: of.uneven, wear: of.wear, dirt: of.dirt, wet: of.wet.unwrap_or(0.), stain: of.stain, rain: of.rain.unwrap_or(0.), coats: coats.p, n: coats.n }) }
    true
}
pub extern "C" fn water(k: P, _: M, a: *const P, out: *mut Water) -> bool {
    let w = unsafe { &*(*a).cast::<rust::render::water::Water>() };
    let (ripples, white, by) = w.parts();
    let k = keep(k);
    unsafe { out.write(Water { falls: w.falls, ripples: tile(k, ripples), white: tile(k, white), ripple: by[0], foam: by[1], metres: [by[2], by[3]], murk: w.murk.map(|m| m.0).into(), per: w.murk.map_or(0., |m| m.1) }) }
    true
}
pub extern "C" fn grain(_: P, a: *const P, out: *mut Grain) -> bool {
    let g = unsafe { &*(*a).cast::<rust::tex::grain::Laid>() };
    let (side, px) = g.parts();
    unsafe { out.write(Grain { side, px: px.as_ptr().cast(), metres: g.metres, strength: g.strength }) }
    true
}
pub extern "C" fn fine(k: P, n: u32, out: *mut Fine) -> bool {
    let Some(t) = rust::tex::grain::drawn(n as u8) else { return false };
    let px: Vec<P> = t.copies().iter().map(|c| c.as_ptr().cast()).collect();
    let px = l2(keep(k), px);
    unsafe { out.write(Fine { size: t.size, side: t.copies()[0].len().isqrt(), copies: px.n, px: px.p }) }
    true
}
pub fn words(k: &mut Keep, w: Vec<u32>) -> (*const u32, usize) { let w = l2(k, w); (w.p, w.n) }
pub fn air(k: &mut Keep, a: &rust::render::volume::Air) -> *const Air {
    if a.is_empty() { return std::ptr::null() }
    let places = |p: (U3, V3, V3)| Places { n: p.0, lo: p.1, per: p.2 };
    let mut o: Air = unsafe { std::mem::zeroed() };
    if let Some((h, p)) = a.haze() {
        let layers = l2(k, h.layers.iter().map(|l| HazeLayer { thick: l.thick, color: l.color, far: l.far.into(), lies: l.low.is_some(), low: l.low.unwrap_or_default(), uneven: l.uneven, billows: l.billows, seed: l.seed }).collect());
        o.haze = k.put(Haze { mid: h.mid, reach: h.reach, ahead: h.ahead, layers: List { p: layers.p.cast_mut(), n: layers.n, cap: layers.n }, sharp: h.turns.0, turns: h.turns.1, turned: h.turns.2 });
        o.places = places(p);
    }
    let clouds: Vec<Hung> = a.clouds().map(|h| {
        let (p, c) = (h.puff, &h.puff.cloud);
        let cloud = k.put(Cloud { n: c.n, lo: c.lo, step: c.step, thick: List::of(&c.thick), heat: List::of(&c.heat), blocks: List::of(&c.blocks), wide: c.wide, lost: false });
        let puff = k.put(Puff { cloud, at: p.at, size: p.size, thick: p.thick, color: p.color, ahead: p.ahead, fire: p.fire, glow: p.glow });
        let (flame, flames) = h.fire.map_or((std::ptr::null(), 0), |f| words(k, f.1.words().to_vec()));
        Hung { puff, soft: h.soft.0.as_ptr(), soft_n: h.soft.1, lo: h.ends[0], hi: h.ends[1], step: h.step, eye: places(h.eye), coarse: places(h.coarse), light: h.fire.map_or(usize::MAX, |f| f.0), flame, flames }
    }).collect();
    let clouds = l2(k, clouds);
    (o.clouds, o.n) = (clouds.p, clouds.n);
    let (stir, fine) = a.stir();
    (o.stir, o.stirs, o.fine, o.rounds) = (stir.as_ptr(), stir.len(), fine, a.rounds());
    k.put(o)
}
pub fn far(k: &mut Keep, f: &rust::render::far::Net) -> *const Far {
    let (n, words, stir, spray, skies) = f.parts();
    let spray = l2(k, spray);
    k.put(Far { n, words, shafts: f.shafts(), stir: stir.as_ptr(), stirs: stir.len(), spray: spray.p, sprays: spray.n, skies: skies.as_ptr() })
}
pub fn glows(k: &mut Keep, g: &rust::fx::Glows) -> *const Glows {
    let p = g.parts();
    let balls: Vec<Ball> = p.balls.iter().map(|(b, goes)| {
        let o = b.own.as_ref().expect("a ball with its paint");
        let mut a: Ball = unsafe { std::mem::zeroed() };
        (a.at, a.goes, a.r, a.reach, a.ramp, a.px, a.wild, a.rise, a.by, a.licks, a.rims) = (b.at, *goes, b.r, b.reach, o.ramp, o.px, o.wild, o.rise, o.by, o.licks, o.rims);
        a.kind = match &o.fire { Some(f) => 2 + f.smoke as u32, None if o.bed => 4, None => o.shield as u32 };
        for (a, s) in a.skins.iter_mut().zip(&o.skins) { let (n, v) = s.parts(); *a = Skin { n, v: v.as_ptr(), many: v.len() } }
        for (a, s) in a.noises.iter_mut().zip(&o.noises) { let (seed, v) = s.parts(); *a = Noise { seed, slopes: v.as_ptr(), many: v.len() } }
        if let Some(t) = &o.cells { (a.celled, a.side, a.nears, a.cells, a.near, a.cell) = (true, t.side, t.near.len(), t.cells.len(), t.near.as_ptr(), t.cells.as_ptr()) }
        if let Some(f) = &o.fire {
            (a.fire.lo, a.fire.hi, a.fire.mid, a.fire.blue, a.fire.round, a.fire.much, a.fire.r, a.fire.much_blue, a.fire.axis) = (f.lo, f.hi, f.mid, f.blue, f.round, f.much, f.r, f.much_blue, f.axis.0);
            if let Some(b) = &f.boxes { (a.fire.wide, a.fire.n, a.fire.v, a.fire.many) = (b.wide, b.n, b.v.as_ptr().cast(), b.v.len() * std::mem::size_of_val(&b.v[0]) / 12) }
        }
        a
    }).collect();
    let casts: Vec<Cast> = p.casts.iter().map(|(light, flame, lo, wide, n, burns)| { let (flame, flames) = words(k, flame.words().to_vec()); Cast { light: *light, flame, flames, lo: *lo, wide: *wide, n: *n, burns: burns.as_ptr().cast(), many: burns.len() } }).collect();
    let lines: Vec<Line> = p.lines.iter().map(|l| Line { at: l.at, r: l.r, c: l.c, dot: l.dot, hides: l.hides }).collect();
    let nodes: Vec<Node> = p.nodes.iter().map(|n| Node { lo: n.0, hi: n.1, from: n.2, many: n.3 }).collect();
    let mists: Vec<Mist> = p.mists.iter().map(|m| Mist { lo: m.lo, step: m.step, n: m.n, heat: m.heat.as_ptr(), many: m.heat.len(), ramp: m.ramp, glow: m.glow }).collect();
    let chars: Vec<Char> = p.chars.iter().map(|c| Char { foot: c.foot, round: c.round, high: c.high, block: c.block, seed: c.seed, breath: c.breath, ramp: c.ramp, by: c.by }).collect();
    let mut o = Glows { lines: l2(k, lines), moments: p.moments, nodes: l2(k, nodes), order: List2 { p: p.order.as_ptr(), n: p.order.len() }, balls: l2(k, balls), mists: l2(k, mists), casts: l2(k, casts), chars: l2(k, chars), tiles: rust::fx::char::tiles(), lo: p.ends[0], hi: p.ends[1] };
    o.lines.n = p.many;
    k.put(o)
}
pub fn hair(k: &mut Keep, h: &rust::render::hair::Comb) -> *const Hair {
    let (parts, own, kinds, grid) = h.lists();
    let kinds: Vec<HairKind> = kinds.into_iter().map(|(numbers, table)| { let t = l2(k, table); HairKind { numbers, table: t.p, many: t.n } }).collect();
    let named: Vec<Strips> = h.named.iter().map(|s| Strips { dense: s.dense, shine: s.shine, wet: s.wet, thin: s.thin, kind: s.kind.unwrap_or(u32::MAX) }).collect();
    let o = Hair { parts: parts.as_ptr().cast(), n: parts.len(), own: l2(k, own), kinds: l2(k, kinds), named: l2(k, named), lo: grid.lo, cell: grid.cell, cells: grid.n, at: grid.at.as_ptr().cast(), n_at: grid.at.len(), open: grid.open.as_ptr(), n_open: grid.open.len() };
    k.put(o)
}

// ---- one after another as numbers
/// What a list comes to, each part of it by its name.
#[derive(Default)]
pub struct Flat(Vec<(String, Vec<u32>)>);
impl Flat {
    /// Plain numbers of four bytes, or more of them.
    fn some<T>(&mut self, name: &str, p: *const T, n: usize) {
        assert!(size_of::<T>() % 4 == 0);
        let many = n * size_of::<T>() / 4;
        self.0.push((name.into(), if many == 0 { Vec::new() } else { unsafe { std::slice::from_raw_parts(p.cast::<u32>(), many) }.to_vec() }));
    }
    fn one<T: Copy>(&mut self, name: &str, v: T) { self.some(name, &v, 1) }
    fn tile(&mut self, t: &Tile) {
        let side = unsafe { std::slice::from_raw_parts(t.side, t.levels) };
        self.some("a tile's sides", t.side, t.levels);
        for (i, s) in side.iter().enumerate() { self.some("a tile", unsafe { *t.px.add(i) }.cast::<[u32; 2]>(), s * s) }
    }
    pub fn cover(a: &Cover) -> Flat {
        let mut o = Flat::default();
        o.one("a cover", ([a.seed, a.along as u32, a.is_wet as u32, a.n as u32], a.wide));
        o.one("a cover's numbers", [a.bands, a.band, a.streaks, a.uneven, a.wear, a.dirt, a.wet, a.stain[0], a.stain[1], a.stain[2], a.rain]);
        for c in unsafe { std::slice::from_raw_parts(a.coats, a.n) } {
            o.tile(&c.tile);
            o.one("a coat", ([c.high as u32], c.open));
            o.one("a coat's numbers", ([c.metres, c.up[0], c.up[1], c.height[0], c.height[1], c.share, c.patch, c.ragged, c.low, c.bed, c.path], c.mean, [c.dry, c.far]));
        }
        o
    }
    pub fn water(a: &Water) -> Flat {
        let mut o = Flat::default();
        o.one("water", (a.falls as u32, a.ripple, a.foam, a.metres, a.murk.is as u32, a.murk.at, a.per));
        o.tile(&a.ripples); o.tile(&a.white);
        o
    }
    pub fn grain(a: &Grain) -> Flat { let mut o = Flat::default(); o.one("a grain", (a.side, a.metres, a.strength)); o.some("a grain's picture", a.px.cast::<u32>(), a.side * a.side); o }
    pub fn fine(a: &Fine) -> Flat {
        let mut o = Flat::default();
        o.one("a fine tile", (a.side, a.copies, a.size));
        for i in 0..a.copies { o.some("a fine tile's copy", unsafe { *a.px.add(i) }.cast::<u32>(), (a.side >> i).max(1).pow(2)) }
        o
    }
    fn places(&mut self, name: &str, p: &Places) { self.one(name, (p.n, p.lo, p.per)) }
    pub fn air(a: *const Air) -> Flat {
        let mut o = Flat::default();
        let Some(a) = (unsafe { a.as_ref() }) else { return o };
        o.one("air", (a.n, a.rounds, a.fine, !a.haze.is_null() as u32));
        o.some("its whirls", a.stir, a.stirs);
        if let Some(h) = unsafe { a.haze.as_ref() } {
            o.places("the haze's places", &a.places);
            o.one("haze", (h.mid, h.reach, h.ahead, h.sharp, h.turns, h.turned));
            for l in unsafe { std::slice::from_raw_parts(h.layers.p, h.layers.n) } { o.one("a layer", (l.thick, l.color, l.far.is as u32, l.far.at, l.lies as u32, l.low, (l.uneven, l.billows, l.seed))) }
        }
        for h in unsafe { std::slice::from_raw_parts(if a.n == 0 { std::ptr::NonNull::dangling().as_ptr() } else { a.clouds }, a.n) } {
            let (p, c) = unsafe { (&*h.puff, &*(*h.puff).cloud) };
            o.one("a puff", (p.at, p.size, p.thick, p.color, p.ahead, p.fire, p.glow));
            o.one("its cloud", (c.n, c.wide, c.lo, c.step));
            o.some("how thick it is", c.thick.p, c.thick.n); o.some("how hot", c.heat.p, c.heat.n); o.some("its blocks", c.blocks.p, c.blocks.n);
            o.one("where it hangs", (h.soft_n, h.light, h.lo, h.hi, h.step, 0u32));
            o.some("softly", h.soft, h.soft_n.iter().product());
            o.places("its places for the eye", &h.eye); o.places("its coarse ones", &h.coarse);
            o.some("its fire", h.flame, h.flames);
        }
        o
    }
    pub fn far(a: &Far) -> Flat {
        let mut o = Flat::default();
        o.one("a wide view", (a.n, a.words, a.shafts as u32, 0u32));
        o.some("its whirls", a.stir, a.stirs); o.some("its spray", a.spray, a.sprays); o.some("its skies", a.skies, a.n[0] * a.n[1]);
        o
    }
    pub fn glows(a: &Glows) -> Flat {
        let mut o = Flat::default();
        let g = |n: usize| -> [u32; 2] { [n as u32, (n >> 32) as u32] };
        o.one("glows", ([a.lines.n, a.moments], a.tiles, a.lo, a.hi));
        for i in 0..a.lines.n * a.moments { let l = unsafe { &*a.lines.p.add(i) }; o.one("a line", (l.at, l.r, l.c, l.dot as u32, l.hides)) }
        o.some("the tree", a.nodes.p, a.nodes.n); o.some("its order", a.order.p, a.order.n);
        for i in 0..a.balls.n {
            let b = unsafe { &*a.balls.p.add(i) };
            o.one("a ball", (b.at, b.goes, b.r, b.reach, b.kind, b.ramp, (b.px, b.wild, b.rise, b.by, b.licks, b.rims)));
            for s in &b.skins { o.one("how large a skin is", s.n); o.some("a skin", s.v, s.many) }
            for s in &b.noises { o.one("a noise's seed", s.seed); o.some("a noise", s.slopes, s.many) }
            o.one("its cells", (b.celled as u32, g(b.side), g(b.nears), g(b.cells)));
            o.some("the nearest", b.near, b.nears); o.some("each cell", b.cell, b.cells);
            let f = &b.fire;
            o.one("its fire", (f.lo, f.hi, f.mid, f.blue, [f.round, f.much, f.r, f.much_blue], f.axis, f.wide));
            o.one("the fire's boxes", f.n); o.some("what burns", f.v, f.many);
        }
        for i in 0..a.mists.n { let m = unsafe { &*a.mists.p.add(i) }; o.one("a mist", (m.lo, m.step, m.ramp, m.glow)); o.one("its size", m.n); o.some("its heat", m.heat, m.many) }
        for i in 0..a.casts.n { let c = unsafe { &*a.casts.p.add(i) }; o.one("a cast", (c.light, c.n)); o.one("where", (c.lo, c.wide)); o.some("its flame", c.flame, c.flames); o.some("its burns", c.burns, c.many) }
        for i in 0..a.chars.n { let c = unsafe { &*a.chars.p.add(i) }; o.one("a char", (c.foot, c.round, c.high, c.block, c.seed, c.breath, (c.ramp, c.by))) }
        o
    }
    pub fn hair(a: &Hair) -> Flat {
        let mut o = Flat::default();
        o.one("hair", (a.cells, a.lo, a.cell));
        o.some("its parts", a.parts.cast::<[u32; 11]>(), a.n);
        o.some("its strands", a.own.p, a.own.n);
        for i in 0..a.kinds.n { let k = unsafe { &*a.kinds.p.add(i) }; o.one("a kind", k.numbers); o.some("its table", k.table, k.many) }
        o.some("its strips", a.named.p, a.named.n);
        o.some("how dense", a.at.cast::<[u32; 4]>(), a.n_at); o.some("how open", a.open, a.n_open);
        o
    }
}
pub static TOLD: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
#[allow(improper_ctypes)]
extern "C" {
    fn fx_told(m: M, g: P) -> *const Glows;
    fn gpu_told_air(m: M, a: P) -> *const Air;
    fn gpu_told_hair(m: M, h: P, parts: List<[u32; 11]>) -> *const Hair;
    fn far_told(m: M, w: P, ask: P, eye: P, size: *const [u32; 2], low: f32, span: *const V2, fine: f32, spray: P, sprays: usize, threads: u32) -> *const Far;
    fn laid_cover_told(m: M, c: P, out: *mut Cover) -> bool;
    fn laid_water_told(m: M, c: P, out: *mut Water) -> bool;
    fn fine_told(g: P, out: *mut Grain) -> bool;
    fn fine_tile_told(shelf: M, number: u32, out: *mut Fine) -> bool;
}
/// Each: what the Rust tells of its own, and the C of the same made by the C.
pub fn told_glows<T>(what: &str, a: &rust::fx::Glows, m: *mut T, c: P) { let mut k = Keep::default(); same_lists(what, Flat::glows(unsafe { &*glows(&mut k, a) }), Flat::glows(unsafe { &*fx_told(m.cast(), c) })) }
pub fn told_air<T>(what: &str, a: &rust::render::volume::Air, m: *mut T, c: P) { let mut k = Keep::default(); same_lists(what, Flat::air(air(&mut k, a)), Flat::air(unsafe { gpu_told_air(m.cast(), c) })) }
pub fn told_hair<T>(what: &str, a: &rust::render::hair::Comb, m: *mut T, c: P, parts: P, n: usize) { let mut k = Keep::default(); same_lists(what, Flat::hair(unsafe { &*hair(&mut k, a) }), Flat::hair(unsafe { &*gpu_told_hair(m.cast(), c, List { p: parts.cast_mut().cast(), n, cap: n }) })) }
#[allow(clippy::too_many_arguments)]
pub fn told_far<T>(what: &str, a: &rust::render::far::Net, m: *mut T, w: P, ask: P, eye: P, size: [u32; 2], low: f32, span: V2, fine: f32, spray: P, sprays: usize, threads: u32) {
    let mut k = Keep::default();
    same_lists(what, Flat::far(unsafe { &*far(&mut k, a) }), Flat::far(unsafe { &*far_told(m.cast(), w, ask, eye, &size, low, &span, fine, spray, sprays, threads) }))
}
/// What a hook opens to: `a` is what the Rust's hook goes by, `c` the C's.
macro_rules! opened { ($name:ident $list:ident $flat:ident $told:ident $by:ident $of:ty) => {
    pub fn $name<T>(what: &str, a: &$of, m: *mut T, c: P) {
        let (mut k, mut x, mut y) = (Keep::default(), std::mem::MaybeUninit::<$list>::uninit(), std::mem::MaybeUninit::<$list>::uninit());
        let of: P = (a as *const $of).cast();
        assert!($by((&raw mut k).cast(), std::ptr::null_mut(), &of, x.as_mut_ptr()) && unsafe { $told(m.cast(), c, y.as_mut_ptr()) }, "{what}: told of");
        same_lists(what, Flat::$flat(unsafe { x.assume_init_ref() }), Flat::$flat(unsafe { y.assume_init_ref() }))
    } } }
opened!(told_cover Cover cover laid_cover_told cover rust::render::cover::Cover);
opened!(told_water Water water laid_water_told water rust::render::water::Water);
pub fn told_grain(what: &str, a: &rust::tex::grain::Laid, c: P) {
    let (mut x, mut y) = (std::mem::MaybeUninit::<Grain>::uninit(), std::mem::MaybeUninit::<Grain>::uninit());
    let of: P = (a as *const rust::tex::grain::Laid).cast();
    assert!(grain(std::ptr::null(), &of, x.as_mut_ptr()) && unsafe { fine_told(c, y.as_mut_ptr()) }, "{what}: told of");
    same_lists(what, Flat::grain(unsafe { x.assume_init_ref() }), Flat::grain(unsafe { y.assume_init_ref() }))
}
/// All of the library, and the numbers there are none of.
pub fn told_tiles<T>(shelf: *mut T) {
    for n in 0..70 {
        let mut k = Keep::default();
        let (mut x, mut y) = (std::mem::MaybeUninit::<Fine>::uninit(), std::mem::MaybeUninit::<Fine>::uninit());
        let is = fine((&raw mut k).cast(), n, x.as_mut_ptr());
        assert_eq!(is, unsafe { fine_tile_told(shelf.cast(), n, y.as_mut_ptr()) }, "tile {n}");
        if is { same_lists(&format!("tile {n}"), Flat::fine(unsafe { x.assume_init_ref() }), Flat::fine(unsafe { y.assume_init_ref() })) }
    }
}
pub fn told() -> String { format!("{} numbers the card is told of it are the same", TOLD.load(std::sync::atomic::Ordering::Relaxed)) }
/// The same names, and in each the same bits.
pub fn same_lists(what: &str, rust: Flat, c: Flat) {
    let names = |f: &Flat| f.0.iter().map(|(n, v)| (n.clone(), v.len())).collect::<Vec<_>>();
    assert_eq!(names(&rust), names(&c), "{what}: which lists there are, and how long");
    for (i, ((name, a), (_, b))) in rust.0.iter().zip(&c.0).enumerate() {
        if let Some(k) = (0..a.len()).find(|k| a[*k] != b[*k]) { panic!("{what}: {name} (list {i}) is otherwise at {k} of {}: {:x} by the Rust, {:x} by the C", a.len(), a[k], b[k]) }
        TOLD.fetch_add(a.len(), std::sync::atomic::Ordering::Relaxed);
    }
}
