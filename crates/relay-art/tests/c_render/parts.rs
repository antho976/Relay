//! The parts of a picture one by one, on made-up numbers.
use crate::c::{self, *};
use relay_art::render::eye::{Eye, View};
use relay_art::render::light::{self as l, Group, Lights, Lit, World};
use relay_art::render::material::{self as m, Holes, Material};
use relay_art::render::sample::Sampler;
use relay_art::render::surface::{self as s, GlassTable, Surface};
use relay_mesh::math::{unit, V3};
use std::sync::Arc;

/// Numbers by luck, the same each time.
pub struct Luck(pub u64);
impl Luck {
    pub fn next(&mut self) -> u64 { self.0 = self.0.wrapping_add(0x9e37_79b9_7f4a_7c15); let z = (self.0 ^ self.0 >> 30).wrapping_mul(0xbf58_476d_1ce4_e5b9); let z = (z ^ z >> 27).wrapping_mul(0x94d0_49bb_1331_11eb); z ^ z >> 31 }
    pub fn one(&mut self) -> f32 { (self.next() >> 40) as f32 / 16_777_216. }
    pub fn of(&mut self, n: usize) -> usize { (self.next() % n as u64) as usize }
    pub fn by(&mut self, a: f32, b: f32) -> f32 { a + (b - a) * self.one() }
    pub fn odd(&mut self, of: usize) -> bool { self.of(of) == 0 }
    /// A share, often none or all of it.
    pub fn part(&mut self) -> f32 { match self.of(6) { 0 => 0., 1 => 1., _ => self.one() } }
    pub fn v3(&mut self, r: f32) -> V3 { std::array::from_fn(|_| self.by(-r, r)) }
    pub fn part3(&mut self) -> V3 { std::array::from_fn(|_| self.part()) }
    pub fn two(&mut self) -> [f32; 2] { [self.part().min(0.99999994), self.part().min(0.99999994)] }
    /// A way, now and then straight along an axis.
    pub fn way(&mut self) -> V3 { match self.of(12) { 0 => { let mut v = [0.; 3]; v[self.of(3)] = if self.odd(2) { 1. } else { -1. }; v } _ => unit(self.v3(1.)) } }
}

pub fn sampler(s: &Sampler) -> c::Sampler { c::Sampler { seed: s.seed, index: s.index, pair: s.pair, when: s.when } }
pub fn eye(e: &Eye) -> c::Eye {
    c::Eye { at: e.at, right: e.right, up: e.up, back: e.back, half: e.half, off: e.off, flat: e.flat, lens: e.lens, focus: e.focus, goes: e.goes.is_some(), go: e.goes.map(goes).unwrap_or_default() }
}
fn goes(g: relay_art::render::eye::Goes) -> c::Goes { c::Goes { about: g.about, spin: g.spin, pan: g.pan, shift: g.shift } }
impl Bits for c::Goes { fn bits(&self, to: &mut Vec<u64>) { (self.about, self.spin, self.pan, self.shift).bits(to) } }
impl Bits for c::Eye { fn bits(&self, to: &mut Vec<u64>) { (self.at, self.right, self.up, self.back, self.half, self.off, self.flat, self.lens).bits(to); (self.focus, self.goes.then_some(self.go)).bits(to) } }

/// Eyes of every kind, and rays through them (which are the sampler's too).
pub fn eyes() {
    let mut r = Luck(1);
    for i in 0..4000 {
        let v = View {
            turn: r.by(-400., 400.), tilt: [0., 90., -90., r.by(-95., 95.)][r.of(4)], roll: if r.odd(3) { r.by(-180., 180.) } else { 0. }, from: r.odd(4).then(|| r.v3(5.)), to: r.odd(3).then(|| r.v3(1.)), lens: [24., 50., 200., r.by(5., 400.)][r.of(4)], flat: r.odd(3),
            across: r.odd(4).then(|| r.by(0.1, 5.)), fill: r.by(0.2, 1.2), fstop: r.odd(2).then(|| r.by(0.7, 22.)), focus: r.odd(4).then(|| r.v3(2.)), spin: if r.odd(2) { r.by(-90., 90.) } else { 0. }, pan: if r.odd(3) { [r.by(-30., 30.), r.by(-30., 30.)] } else { [0.; 2] }, speed: if r.odd(3) { r.v3(2.) } else { [0.; 3] },
            ..Default::default()
        };
        let cv = c::View { turn: v.turn, tilt: v.tilt, roll: v.roll, from: v.from.into(), to: v.to.into(), lens: v.lens, flat: v.flat, across: v.across.into(), fill: v.fill, fstop: v.fstop.into(), focus: v.focus.into(), spin: v.spin, pan: v.pan, speed: v.speed };
        let (size, mid, reach) = ([1 + r.of(900) as u32, 1 + r.of(900) as u32], r.v3(1.), r.by(0.001, 3.));
        let points: Vec<V3> = (0..1 + r.of(60)).map(|_| r.v3(reach)).collect();
        let mut o = [[0.; 3]; 3];
        unsafe { eye_ways(&cv, V3_(mid), &mut o) };
        same!(v.ways(mid), o, "ways {i}");
        let a = v.fit(size, points.iter().copied(), mid, reach);
        let b = unsafe { eye_fit(&cv, &size, points.as_ptr(), points.len(), V3_(mid), reach) };
        same!(eye(&a), b, "fit {i}: {v:?}");
        let (f, l) = (r.by(-1., 1.), r.by(0., 0.1));
        same!(eye(&a.clone().over(f, l)), unsafe { eye_over(b, f, l) }, "over {i}");
        let mut g = c::Goes::default();
        let is = unsafe { eye_goes(&cv, V3_(mid), &mut g) };
        same!(v.goes(mid).map(goes), is.then_some(g), "goes {i}");
        let by = r.by(-1., 1.);
        let mut a = a;
        if let Some(g) = v.goes(mid) { same!(eye(&a.gone(&g, by)), unsafe { eye_gone(&eye(&a), &goes(g), by) }, "gone {i}"); if r.odd(2) { a.goes = Some(g) } }
        if r.odd(3) { let p = [r.by(0., 0.5), r.by(0., 0.5), r.by(0.5, 1.), r.by(0.5, 1.)]; let e = a.part(p); same!(eye(&e), unsafe { eye_part(&eye(&a), &p) }, "part {i}"); a = e }
        let e = eye(&a);
        let across = 1 + r.of(4000) as u32;
        let (mut o, p) = ([0.; 2], r.v3(4.));
        unsafe { eye_pixels(&e, across, &mut o) };
        same!(a.pixels(across), o, "pixels {i}");
        same!(a.pixel(p, across), unsafe { eye_pixel(&e, V3_(p), across) }, "pixel {i}");
        unsafe { eye_see(&e, V3_(p), &mut o) };
        same!(a.see(p), o, "see {i}");
        for k in 0..40 {
            let mut q = Sampler::new(r.of(5000) as u32, r.of(5000) as u32, r.next() as u32, r.of(1 << 14) as u32);
            if r.odd(2) { q = q.timed() }
            if r.odd(4) { q = q.aside(r.next() as u32) }
            let (x, y) = (r.by(-0.01, 1.01), r.by(-0.01, 1.01));
            let mut cq = sampler(&q);
            let (mut o, mut d) = ([0.; 3], [0.; 3]);
            let w = a.ray_at(x, y, q.when, || q.two());
            unsafe { eye_ray(&e, x, y, cq.when, &mut cq, &mut o, &mut d) };
            same!((w, q.pair), ((o, d), cq.pair), "ray {i} {k}");
            unsafe { eye_ray(&e, x, y, cq.when, std::ptr::null_mut(), &mut o, &mut d) };
            same!(a.ray_at(x, y, q.when, || [0.; 2]), (o, d), "ray {i} {k} through the middle");
            let way = r.v3(1.);
            let mut al = [0.; 2];
            unsafe { eye_along(&e, V3_(way), V3_(d), &mut al) };
            same!(a.along(way, d), al, "along {i} {k}");
        }
    }
}

pub fn surface(a: &Surface) -> c::Surface { c::Surface { color: a.color, metal: a.metal, alpha: a.alpha, shine: a.shine, coat: a.coat, coat_alpha: a.coat_alpha, glass: a.glass, ior: a.ior, thin: a.thin, bare: a.bare, over: a.over, sheen: a.sheen } }
impl Bits for c::Surface { fn bits(&self, to: &mut Vec<u64>) { (self.color, self.metal, self.alpha, self.shine, self.coat, self.coat_alpha, self.glass, self.ior).bits(to); (self.thin, self.bare, self.over, self.sheen).bits(to) } }
impl Bits for c::Bounce { fn bits(&self, to: &mut Vec<u64>) { (self.way, self.keep, self.pdf, self.alpha, self.glass).bits(to) } }
pub fn glass(ior: f32) -> (GlassTable, Box<Glass>) { let mut g: Box<Glass> = unsafe { Box::new(std::mem::zeroed()) }; unsafe { surface_glass(&mut *g, ior, 3) }; (GlassTable::new(ior), g) }

pub fn surfaces() {
    let mut t: Box<Shine> = unsafe { Box::new(std::mem::zeroed()) };
    unsafe { surface_shine(&mut *t) };
    same!(s::table().0, t.0[..], "the table of shine");
    let tables: Vec<_> = [1.33, 1.5, 2.4].map(glass).into_iter().collect();
    for (a, b) in &tables { same!((a.ior, &a.t), (b.ior, &b.t[..]), "the table of glass {}", a.ior); }
    let mut r = Luck(2);
    let mut met = [0; 4];
    for i in 0..300_000 {
        let rough = |r: &mut Luck| match r.of(5) { 0 => 0., 1 => 1., 2 => r.by(0.0008, 0.001), _ => r.one() * r.one() };
        let a = Surface { color: r.part3(), metal: r.part(), alpha: rough(&mut r), shine: r.part() * 0.2, coat: if r.odd(3) { r.part() } else { 0. }, coat_alpha: rough(&mut r), glass: if r.odd(2) { r.part() } else { 0. }, ior: [1.5, 1. / 1.5, 1.33, 1., r.by(0.4, 2.6)][r.of(5)], thin: r.odd(3), bare: r.odd(4), over: if r.odd(4) { r.part() } else { 0. }, sheen: if r.odd(4) { r.part3() } else { [0.; 3] } };
        let b = surface(&a);
        let table = r.odd(2).then(|| &tables[r.of(3)]);
        let (g, cg) = (table.map(|t| &t.0), table.map_or(std::ptr::null(), |t| &*t.1 as *const Glass));
        let mut v = r.way(); v[2] = v[2].abs();
        if r.odd(20) { v = unit([1., 0.2, 1e-5]) }
        let (l, cos) = (r.way(), r.part());
        let (mut o3, mut o1) = ([0.; 3], 0f32);
        unsafe { surface_halves(&b, &*t, cos, &mut o3, &mut o1) };
        same!(a.halves(cos), (o3, o1), "halves {i}: {a:?}");
        same!(a.split(cos), unsafe { surface_split(&b, cos) }, "split {i}");
        same!(s::fresnel(l[2], a.ior), unsafe { surface_fresnel(l[2], a.ior) }, "fresnel {i}");
        let c = unsafe { surface_answer(&b, &*t, V3_(v), V3_(l), cg, &mut o1) };
        same!(a.answer(v, l, g), (c, o1), "answer {i}: {a:?} from {v:?} to {l:?}");
        let (pick, u, side) = (r.two()[0], r.two(), r.two()[0]);
        let mut o = c::Bounce::default();
        let is = unsafe { surface_bounce(&b, &*t, V3_(v), pick, V2_(u), side, cg, &mut o) };
        let w = a.bounce(v, pick, u, side, g).map(|b| c::Bounce { way: b.way, keep: b.keep, pdf: b.pdf, alpha: b.alpha, glass: b.glass });
        met[w.is_some() as usize] += 1; met[2 + w.is_some_and(|w| w.way[2] < 0.) as usize] += 1;
        same!(w, is.then_some(o), "bounce {i}: {a:?} seen from {v:?} by {pick} {u:?} {side}");
        same!(s::cone(cos, u), unsafe { surface_cone(cos, V2_(u)) }, "cone {i}");
    }
    assert!(met.iter().all(|n| *n > 1000), "{met:?}");
}

/// A light by luck, made by both.
pub fn some_light(r: &mut Luck) -> (l::Light, c::Light) {
    let (at, to, w, size) = (r.v3(3.), r.v3(0.5), r.part3().map(|x| x * 30.), [r.by(0.01, 2.), r.by(0.01, 2.)]);
    let (rad, a, b) = (r.by(0.001, 0.5), r.by(1., 170.), r.part());
    let (mut a, mut b) = unsafe { match r.of(5) {
        0 => (l::Light::area(at, to, size, false, w), light_area(V3_(at), V3_(to), &size, false, V3_(w))),
        1 => (l::Light::area(at, to, size, true, w), light_area(V3_(at), V3_(to), &size, true, V3_(w))),
        2 => (l::Light::ball(at, rad, w), light_ball(V3_(at), rad, V3_(w))),
        3 => (l::Light::spot(at, to, rad, a, b, w), light_spot(V3_(at), V3_(to), rad, a, b, V3_(w))),
        _ => { let d = r.by(0.1, 40.); (l::Light::sun(at, d, w), light_sun(V3_(at), d, V3_(w))) }
    } };
    if r.odd(2) { let k = r.of(5); let n = l::Gobo::NAMES[k]; a = a.through(l::Gobo::named(n).unwrap()); if b.kind == 3 { b.gobo = unsafe { light_gobo(std::ffi::CString::new(n).unwrap().as_ptr()) } as u32 } }
    (a.seen, a.ghost) = (r.odd(2), r.odd(5));
    (b.seen, b.ghost) = (a.seen, a.ghost);
    (a, b)
}
impl Bits for c::Light {
    fn bits(&self, to: &mut Vec<u64>) {
        (self.kind, self.at, self.glow, self.seen, self.ghost).bits(to);
        match self.kind { 0 => (self.a, self.b, self.n).bits(to), 1 => (self.r, self.n).bits(to), 2 => self.r.bits(to), 3 => (self.r, self.n, self.inner, self.outer, self.gobo).bits(to), 4 => self.edge.bits(to), _ => {} }
    }
}
/// `f`: what a fire is to the C.
pub fn light(a: &l::Light) -> c::Light {
    let mut o: c::Light = unsafe { std::mem::zeroed() };
    (o.at, o.glow, o.seen, o.ghost) = (a.at, a.glow, a.seen, a.ghost);
    match &a.shape {
        l::Shape::Rect { a, b, n } => (o.kind, o.a, o.b, o.n) = (0, *a, *b, *n),
        l::Shape::Disc { r, n } => (o.kind, o.r, o.n) = (1, *r, *n),
        l::Shape::Ball { r } => (o.kind, o.r) = (2, *r),
        l::Shape::Spot { r, n, inner, outer, gobo } => (o.kind, o.r, o.n, o.inner, o.outer, o.gobo) = (3, *r, *n, *inner, *outer, *gobo as u32),
        l::Shape::Sun { edge } => (o.kind, o.edge) = (4, *edge),
        l::Shape::Fire(f) => (o.kind, o.fire) = (5, c::Fire { of: Arc::as_ptr(f).cast(), glow: f.glow, worth: Some(fire_worth), aim: Some(fire_aim) }),
    }
    o
}
extern "C" fn fire_worth(of: P, p: V3, n: *const V3) -> f32 { unsafe { (*of.cast::<relay_art::render::flame::Flame>()).worth(p, n.as_ref().copied()) } }
extern "C" fn fire_aim(of: P, p: V3, u: V2_, out: *mut c::Aim) -> bool { unsafe { match (*of.cast::<relay_art::render::flame::Flame>()).aim(p, u.0) { Some(a) => { *out = aim(&a); true } None => false } } }
pub fn aim(a: &l::Aim) -> c::Aim { c::Aim { way: a.way, far: a.far, glow: a.glow, pdf: a.pdf, sole: a.sole, deep: a.deep } }
impl Bits for c::Aim { fn bits(&self, to: &mut Vec<u64>) { (self.way, self.far, self.glow, self.pdf, self.sole, self.deep).bits(to) } }

/// The Rust's world as the C has it, and the C's own memory of nothing: the lists are the Rust's.
pub fn world(w: &World) -> c::World { c::World { wide: w.wide, high: w.high, px: List::of(&w.px), rows: List::of(&w.rows), cols: List::of(&w.cols), mean: w.mean, turn: w.turn, even: w.even.is_some(), all: w.even.unwrap_or_default() } }
impl Bits for c::World { fn bits(&self, to: &mut Vec<u64>) { (self.wide, self.high, self.px, self.rows, self.cols, self.mean, self.turn, self.even.then_some(self.all)).bits(to) } }

pub fn some_world(r: &mut Luck, mem: M) -> (World, c::World) {
    let (mut a, mut b) = match r.of(4) {
        0 => { let c = r.part3(); (World::even(c), unsafe { world_even(mem, V3_(c)) }) }
        1 => {
            let (w, h) = (2 + r.of(60), 1 + r.of(40));
            let px: Vec<V3> = (0..w * h).map(|_| if r.odd(3) { [0.; 3] } else { r.part3().map(|x| x * 4.) }).collect();
            // What the C keeps is of its own memory: here the Rust's, which outlives it.
            let own: &'static [V3] = Box::leak(px.clone().into_boxed_slice());
            (World::of(w, h, px), unsafe { world_of(mem, w, h, List::of(own)) })
        }
        _ => {
            let s = l::Sky { top: r.part3(), horizon: r.part3(), ground: r.part3(), fall: r.by(0., 2.), windows: (0..r.of(4)).map(|_| { let f = r.by(0., 60.); l::Window { way: r.way(), full: f, end: f + r.by(0., 40.), glow: r.part3().map(|x| x * 9.) } }).collect() };
            let ws: Vec<c::Window> = s.windows.iter().map(|w| c::Window { way: w.way, full: w.full, end: w.end, glow: w.glow }).collect();
            (World::sky(&s), unsafe { world_sky(mem, &c::Sky { top: s.top, horizon: s.horizon, ground: s.ground, fall: s.fall, windows: List::of(&ws) }) })
        }
    };
    if r.odd(2) { let (d, by) = (r.by(-400., 400.), r.by(0., 3.)); a = a.turned(d, by); unsafe { world_turn(&mut b, d, by) } }
    (a, b)
}

pub fn worlds() {
    let mut r = Luck(3);
    for i in 0..60 {
        let mut mem = Mem::new();
        let (a, b) = some_world(&mut r, &mut *mem);
        same!(world(&a), b, "world {i}");
        for k in 0..3000 {
            let (d, u) = (r.way(), r.two());
            same!((a.see(d), a.chance(d)), unsafe { (world_see(&b, V3_(d)), world_chance(&b, V3_(d))) }, "world {i} seen {k}: {d:?}");
            same!(aim(&a.aim(u)), unsafe { world_aim(&b, V2_(u)) }, "world {i} aimed at {k}: {u:?}");
        }
    }
}

pub fn lights() {
    let mut r = Luck(4);
    for i in 0..60_000 {
        let (a, b) = some_light(&mut r);
        same!(light(&a), b, "light {i}: {a:?}");
        for k in 0..6 {
            let (p, n, u, far) = (r.v3(4.), r.odd(2).then(|| r.way()), r.two(), if r.odd(4) { f32::MAX } else { r.by(0., 8.) });
            let cn = n.as_ref().map_or(std::ptr::null(), |n| n as *const V3);
            same!(a.worth(p, n), unsafe { light_worth(&b, V3_(p), cn) }, "worth {i} {k}");
            let mut o = c::Aim::default();
            let is = unsafe { light_aim(&b, V3_(p), V2_(u), &mut o) };
            let w = a.aim(p, u);
            same!(w.as_ref().map(aim), is.then_some(o), "aim {i} {k}: {a:?}");
            let way = match &w { Some(w) if r.odd(2) => w.way, _ => r.way() };
            let mut t = 0f32;
            let is = unsafe { light_meet(&b, V3_(p), V3_(way), &mut t) };
            same!(a.meet(p, way), is.then_some(t), "meet {i} {k}: {a:?}");
            same!(a.chance(p, way, far), unsafe { light_chance(&b, V3_(p), V3_(way), far) }, "chance {i} {k}: {a:?}");
        }
    }
}

pub fn lit(l: &[Lit]) -> Vec<c::Lit> { l.iter().map(|l| c::Lit { tri: l.tri, corners: l.corners, area: l.area }).collect() }
impl Bits for c::Lit { fn bits(&self, to: &mut Vec<u64>) { (self.tri, self.corners, self.area).bits(to) } }
impl Bits for c::Group { fn bits(&self, to: &mut Vec<u64>) { (self.glow, self.tris, self.sums, self.area, self.mid, self.reach, self.size, self.placed.then_some(self.at)).bits(to) } }
/// A group with its lists where the Rust has them; `t` holds its triangles.
pub fn group(g: &Group, t: &mut Vec<Vec<c::Lit>>) -> c::Group {
    t.push(lit(&g.tris));
    c::Group { glow: g.glow, tris: List::of(t.last().unwrap()), sums: List::of(&g.sums), area: g.area, mid: g.mid, reach: g.reach, size: g.size, placed: g.at.is_some(), at: g.at.unwrap_or_default() }
}
impl Bits for c::Node { fn bits(&self, to: &mut Vec<u64>) { (self.mid, self.reach, self.power, self.kids, self.up).bits(to) } }
pub fn nodes(t: &relay_art::render::lamps::Tree) -> Vec<c::Node> { t.all.iter().map(|n| c::Node { mid: n.mid, reach: n.reach, power: n.power, kids: n.kids, up: n.up }).collect() }
fn odds(o: &l::Odds) -> ([f32; 32], Vec<u32>, Option<V3>, u32) { (o.of, o.cut.0[..o.cut.1].to_vec(), o.n, o.aims) }
fn odds_c(o: &c::Odds) -> ([f32; 32], Vec<u32>, Option<V3>, u32) { (o.of, o.cut[..o.cuts as usize].to_vec(), o.faces.then_some(o.n), o.aims) }

/// Triangles that glow in heaps: `heaps` of them, up to so many each.
fn heaps(r: &mut Luck, heaps: usize, most: usize) -> Vec<Lit> {
    let (mut v, spread) = (Vec::new(), r.by(0.2, 6.));
    for _ in 0..heaps {
        let (at, size) = (r.v3(spread), r.by(0.001, 0.2));
        for _ in 0..1 + r.of(most) {
            let p = r.v3(size);
            let c: [V3; 3] = std::array::from_fn(|k| { let q = if k == 0 { [0.; 3] } else { r.v3(size) }; std::array::from_fn(|j| at[j] + p[j] + q[j]) });
            let area = relay_mesh::math::len(relay_mesh::math::cross(relay_mesh::math::sub(c[1], c[0]), relay_mesh::math::sub(c[2], c[0]))) / 2.;
            v.push(Lit { tri: v.len() as u32, corners: c, area });
        }
    }
    v
}

pub fn lamps() {
    let mut r = Luck(5);
    let mut many = 0;
    for i in 0..400 {
        let mut mem = Mem::new();
        let mm: M = &mut *mem;
        let n = [0, 1, 3, 40, 300][r.of(5)];
        let glow: Vec<Lit> = if n == 0 { Vec::new() } else { heaps(&mut r, n, 5) };
        let cl = lit(&glow);
        let f = unsafe { lamp_flames(mm, List::of(&cl)) };
        same!(relay_art::render::lamps::flames(&glow), f.get().iter().map(|l| (l.mid, l.reach, l.power)).collect::<Vec<_>>(), "flames {i}");
        let most = [1, 4, 256][r.of(3)];
        let ap = unsafe { lamp_apart(mm, List::of(&cl), most) };
        let ra = relay_art::render::lamps::apart(glow, most);
        same!(ra.iter().map(|l| lit(l)).collect::<Vec<_>>(), ap, "apart {i}, at most {most}");
        // Each heap a lamp, some of them again on copies.
        let (mut groups, mut cg): (Vec<Group>, Vec<c::Group>) = (Vec::new(), Vec::new());
        for (a, b) in ra.into_iter().zip(ap.get()) {
            let g = r.part3().map(|x| x * 5.);
            groups.push(Group::new(g, a)); cg.push(unsafe { light_group(mm, V3_(g), *b) });
        }
        let single = groups.len();
        let (mut first, mut of) = (Vec::new(), Vec::new());
        if single > 0 { for _ in 0..r.of(30) {
            if r.odd(5) { first.push(u32::MAX); continue }
            first.push(of.len() as u32);
            let at: Rows = std::array::from_fn(|k| { let v = r.v3(2.); [v[0], v[1], v[2], r.by(-5., 5.) + k as f32] });
            for _ in 0..2 { let k = r.of(single); of.push(groups.len() as u32); groups.push(groups[k].put(at)); let g = unsafe { light_put(&cg[k], &at) }; cg.push(g); }
        } }
        let mut hold = Vec::new();
        same!(groups.iter().map(|g| group(g, &mut hold)).collect::<Vec<_>>(), cg, "groups {i}");
        let (list, clist): (Vec<_>, Vec<_>) = (0..r.of(12)).map(|_| some_light(&mut r)).unzip();
        let (w, cw) = some_world(&mut r, mm);
        let c = unsafe { light_all(mm, List::of(&clist), List::of(&cg), &cw, List::of(&first), List::of(&of)) };
        let a = Lights::new(list, groups, w.into(), first.clone(), of);
        same!((nodes(&a.tree), a.tree.root), (c.tree.all, c.tree.root), "the tree of lamps {i}");
        many += a.many() as usize;
        for k in 0..300 {
            let (p, n) = (r.v3(6.), r.odd(2).then(|| r.way()));
            let (oa, mut ob) = (a.odds(p, n), c::Odds::default());
            unsafe { light_odds(&c, V3_(p), n.as_ref().map_or(std::ptr::null(), |n| n), &mut ob) };
            same!(odds(&oa), odds_c(&ob), "odds {i} {k}");
            let (pick, u) = (r.two()[0], r.two());
            let mut o = c::Found::default();
            let is = unsafe { light_find(&c, V3_(p), &ob, pick, V2_(u), std::ptr::null(), std::ptr::null(), &mut o) };
            let found = a.aim(p, &oa, pick, u);
            same!(found.as_ref().map(|f| (aim(&f.aim), f.on.map(|o| (o.0 as u32, o.1, o.2)))), is.then_some((o.aim, (o.lamp != u32::MAX).then_some((o.lamp, o.tri, o.at)))), "found {i} {k}");
            let (far, cos, way) = (r.by(0.01, 9.), r.by(-1., 1.), match &found { Some(f) if r.odd(2) => f.aim.way, _ => r.way() });
            if !a.groups.is_empty() { let g = r.of(a.groups.len()); same!(a.group_chance(&oa, p, g, far, cos), unsafe { light_group_chance(&c, &ob, V3_(p), g as u32, far, cos) }, "a lamp's chance {i} {k}"); }
            same!(a.world_chance(&oa, way), unsafe { light_world_chance(&c, &ob, V3_(way)) }, "the world's chance {i} {k}");
            let (camera, with) = (r.odd(2), r.odd(2));
            let (mut x, mut y, mut at, mut g, mut ch) = (Vec::new(), Vec::new(), 0usize, [0.; 3], 0f32);
            a.met(p, way, far, camera, with.then_some(&oa), |g, c| x.push((g, c)));
            while unsafe { light_met(&c, V3_(p), V3_(way), far, camera, if with { &ob } else { std::ptr::null() }, &mut at, &mut g, &mut ch) } { y.push((g, ch)) }
            same!(x, y, "lamps met {i} {k}");
            if !first.is_empty() { let (g, q) = (r.of(2) as u32, r.of(first.len()) as u32); same!(a.lamp(g, q), unsafe { light_lamp(&c, g, q) }, "whose lamp {i} {k}"); }
        }
    }
    assert!(many > 50);
    // One of no size, and a place right in it or so near that it hardly is another.
    for i in 0..2000 {
        let (mid, p) = (r.v3(1.), r.v3(1e-6));
        let (reach, power, n) = ([0., 1e-7, 0.1][r.of(3)], r.one(), r.odd(2).then(|| r.way()));
        let p = if r.odd(3) { mid } else { std::array::from_fn(|k| mid[k] + p[k]) };
        let a = relay_art::render::lamps::Node { mid, reach, power, kids: [u32::MAX; 2], up: u32::MAX };
        same!(a.worth(p, n), unsafe { lamp_worth(&c::Node { mid, reach, power, kids: [u32::MAX; 2], up: u32::MAX }, V3_(p), n.as_ref().map_or(std::ptr::null(), |n| n)) }, "worth {i}");
    }
}

// ------------------------------------------------------------------ materials

/// What a C description points to, for as long as it is asked about.
#[derive(Default)]
pub struct Keep(Vec<Box<dyn std::any::Any>>);
impl Keep { pub fn put<T: 'static>(&mut self, t: T) -> *const T { let b = Box::new(t); let p = &*b as *const T; self.0.push(b); p } }

pub fn laid(a: Option<&m::Laid>, k: &mut Keep) -> c::Laid {
    let Some(a) = a else { return c::Laid { of: std::ptr::null(), by: [[0.; 3]; 2] } };
    let (wide, high, px) = a.of.whole();
    c::Laid { of: k.put(c::Picture { wide, high, px: px.as_ptr() }), by: a.by }
}
extern "C" fn grain_at(of: P, uv: V2_, wide: f32, tile: u8, out: *mut GrainAdds) -> bool {
    match unsafe { &*of.cast::<relay_art::tex::grain::Laid>() }.at(uv.0, wide) { Some(f) => { unsafe { *out = GrainAdds { lean: f.lean, tone: f.tone, rough: f.rough, share: f.share(tile) } }; true } None => false }
}
extern "C" fn grain_number(of: P, uv: V2_) -> u8 { unsafe { &*of.cast::<relay_art::tex::grain::Laid>() }.number_at(uv.0, relay_art::fx::char::tiles()[3]) }
extern "C" fn cover_lies(of: P, p: V3_, n: V3_, marks: *const [f32; 5], foot: f32, far: bool, uv: *const V2, ways: *const [V3; 2], out: *mut Lies) {
    unsafe { let l = (*of.cast::<relay_art::render::cover::Cover>()).lies(p.0, n.0, *marks, foot, far, uv.as_ref().map(|u| (*u, *ways))); *out = Lies { color: l.color, rough: l.rough, ns: l.ns } }
}
extern "C" fn water_top(of: P, uv: V2_, v: V3_, wide: f32, out: *mut WaterTop) { unsafe { let t = (*of.cast::<relay_art::render::water::Water>()).top(uv.0, v.0, wide); *out = WaterTop { lean: t.lean, white: t.white, rough: t.rough, color: t.color } } }
extern "C" fn water_there(of: P, uv: V2_, v: V3_, foot: f32) -> f32 { unsafe { (*of.cast::<relay_art::render::water::Water>()).there(uv.0, v.0, foot) } }

pub fn material(a: &Material, k: &mut Keep) -> c::Material {
    let name = std::ffi::CString::new(a.name.replace('\0', "")).unwrap();
    let p = name.as_ptr();
    k.put(name);
    let water = a.water.as_ref().map(|w| { let (murk, per) = w.murk.map_or((None, 0.), |m| (Some(m.0), m.1)); c::Water { of: (w as *const relay_art::render::water::Water).cast(), falls: w.falls, murk: murk.into(), per, top: water_top, there: water_there } });
    let cover = a.cover.as_ref().map(|w| c::Cover { of: (w as *const relay_art::render::cover::Cover).cast(), follows: w.follows(), lies: cover_lies });
    c::Material {
        name: p, color: a.color, color_map: laid(a.color_map.as_ref(), k), alpha: a.alpha, holes: match a.holes { Holes::None => 0, Holes::Cut(_) => 1, Holes::Blend => 2 }, cut: if let Holes::Cut(x) = a.holes { x } else { 0. }, metal: a.metal, rough: a.rough,
        orm_map: laid(a.orm_map.as_ref(), k), normal_map: laid(a.normal_map.as_ref().map(|n| &n.0), k), bump: a.normal_map.as_ref().map_or(0., |n| n.1),
        grain: a.grain.as_ref().map_or(GrainAt { of: std::ptr::null(), at: None, number: None, by: 0. }, |(g, by)| GrainAt { of: Arc::as_ptr(g).cast(), at: Some(grain_at), number: Some(grain_number), by: *by }),
        emit: a.emit, emit_map: laid(a.emit_map.as_ref(), k), coat: a.coat, coat_rough: a.coat_rough, glass: a.glass, ior: a.ior, shine: a.shine, thin: a.thin, absorb: a.absorb, dye: a.dye, soft: a.soft, soft_on: a.soft_on, over: a.over, sheen: a.sheen,
        other: a.other.into(), wear: a.wear.into(), dirt: a.dirt.into(), tint: a.tint,
        table: a.table.as_ref().map_or(std::ptr::null(), |t| k.put(Glass { ior: t.ior, t: std::array::from_fn(|i| t.t[i]) })), cover: cover.map_or(std::ptr::null(), |c| k.put(c)), water: water.map_or(std::ptr::null(), |w| k.put(w)),
        hair: a.strips.is_some(), strips: a.strips.map_or(c::Strips { kind: u32::MAX, ..Default::default() }, |s| c::Strips { dense: s.dense, shine: s.shine, wet: s.wet, thin: s.thin, kind: s.kind.unwrap_or(u32::MAX) }), layered: a.layered, burns: a.burns as u8,
    }
}
impl Bits for c::Laid { fn bits(&self, to: &mut Vec<u64>) { if self.of.is_null() { return 0u8.bits(to) } let p = unsafe { &*self.of }; (p.wide, p.high, p.px as usize, self.by).bits(to) } }
/// All a material says but its name, and what hooks are of.
impl Bits for c::Material {
    fn bits(&self, to: &mut Vec<u64>) {
        (self.color, self.color_map, self.alpha, self.holes, self.cut, self.metal, self.rough, self.orm_map).bits(to);
        (self.normal_map, self.bump, self.emit, self.emit_map, self.coat, self.coat_rough, self.glass, self.ior).bits(to);
        (self.shine, self.thin, self.absorb, self.dye, self.soft, self.soft_on, self.over, self.sheen).bits(to);
        (self.other, self.wear, self.dirt, self.tint, self.table.is_null(), self.cover.is_null(), self.water.is_null(), self.hair).bits(to);
        (self.layered, self.burns, self.grain.of as usize).bits(to);
        if self.hair { (self.strips.dense, self.strips.shine, self.strips.wet, self.strips.thin, self.strips.kind).bits(to) }
        if !self.table.is_null() { let t = unsafe { &*self.table }; (t.ior, t.t).bits(to) }
    }
}
impl Bits for c::Read { fn bits(&self, to: &mut Vec<u64>) { (self.surface, self.emit, self.bumped.then_some(self.bump), self.soft).bits(to) } }

pub fn some_picture(r: &mut Luck) -> Arc<m::Picture> {
    let (wide, high) = (1 + r.of(20), 1 + r.of(20));
    Arc::new(m::Picture { wide, high, rgba: (0..wide * high * 4).map(|i| if i % 4 == 3 && r.odd(2) { 255 } else { r.next() as u8 }).collect() })
}
pub fn some_laid(r: &mut Luck) -> m::Laid { let mut l = m::Laid::plain(some_picture(r), r.by(0.2, 4.)); if r.odd(2) { l.by = [[r.by(-2., 2.), r.by(-2., 2.), r.by(-3., 3.)], [r.by(-2., 2.), r.by(-2., 2.), r.by(-3., 3.)]] } l }
/// Fine tiles by luck, as a small picture of their numbers.
pub fn some_grain(r: &mut Luck) -> Arc<relay_art::tex::grain::Laid> {
    let side = 32usize;
    let n = relay_art::tex::grain::names().len();
    let patch: Vec<u8> = (0..16).map(|_| r.of(n) as u8).collect();
    let px: Vec<u8> = (0..side * side).flat_map(|i| { let k = i / side / 8 * 4 + i % side / 8; [patch[k], patch[(k + 1) % 16], r.next() as u8, r.next() as u8] }).collect();
    Arc::new(relay_art::tex::grain::Laid::new(&relay_art::tex::paint::png(&px, side, png::ColorType::Rgba), r.by(0.05, 2.), r.by(0.2, 1.5)).expect("tiles"))
}
pub fn some_material(r: &mut Luck, grain: &[Arc<relay_art::tex::grain::Laid>]) -> Material {
    let mut a = Material { name: "made up".into(), color: r.part3(), alpha: r.part(), metal: r.part(), rough: r.part(), ior: [1.5, 1.33, 2.4, r.by(1., 2.6)][r.of(4)], shine: r.by(0., 3.), soft: if r.odd(4) { r.by(0.001, 0.02) } else { 0. }, tint: r.odd(2), over: if r.odd(4) { r.part() } else { 0. }, layered: r.odd(6), ..Default::default() };
    if r.odd(2) { a.color_map = Some(some_laid(r)) }
    if r.odd(2) { a.orm_map = Some(some_laid(r)) }
    if r.odd(2) { a.normal_map = Some((some_laid(r), r.by(-2., 2.))) }
    if r.odd(3) { (a.emit, a.emit_map) = (r.part3().map(|x| x * 6.), r.odd(2).then(|| some_laid(r))) }
    if r.odd(4) { (a.coat, a.coat_rough) = (r.part(), r.part()) }
    if r.odd(4) { (a.glass, a.thin) = (r.part(), r.odd(2)) }
    if r.odd(4) { a.sheen = r.part3() }
    a.holes = [Holes::None, Holes::Cut(r.one()), Holes::Blend][r.of(3)];
    (a.other, a.wear, a.dirt) = (r.odd(3).then(|| r.part3()), r.odd(2).then(|| r.part3()), r.odd(2).then(|| r.part3()));
    if !grain.is_empty() && r.odd(2) { a.grain = Some((grain[r.of(grain.len())].clone(), r.by(0.5, 4.))); a.soft_on = if r.odd(2) { r.of(20) as u8 } else { 0 } }
    a
}

pub fn materials() {
    let mut t: Box<Tables> = unsafe { Box::new(std::mem::zeroed()) };
    unsafe { scene_tables(&mut *t) };
    same!(m::linear(), t.linear, "how bright each step is");
    let mut r = Luck(6);
    for i in 0..200_000 { let x = if i < 70_000 { i as f32 / 65535. } else { r.by(0., 4.) }; same!((m::to_linear(x), m::to_srgb(x)), unsafe { (material_to_linear(x), material_to_srgb(x)) }, "to linear and back {x}"); }
    let mut k = Keep::default();
    let mut plain = material(&Material::default(), &mut k);
    same!(plain, unsafe { material_plain() }, "a plain one");
    plain.glass = 1.;
    let grain: Vec<_> = (0..6).map(|_| some_grain(&mut r)).collect();
    for i in 0..3000 {
        let (mut k, mut mem) = (Keep::default(), Mem::new());
        let mut a = some_material(&mut r, &grain);
        let mut b = material(&a, &mut k);
        if r.odd(3) { let (c, d) = (r.part3(), r.by(0., 0.5)); a.tint_over(c, d); unsafe { material_tint_over(&mut b, V3_(c), d) } }
        if i < 40 { a = a.ready(); unsafe { material_ready(&mut *mem, &mut b, 2) } }
        same!(material(&a, &mut k), b, "material {i}");
        same!((a.pane(), a.needs_uv(), a.mean_emit()), unsafe { (material_pane(&b), material_needs_uv(&b), material_mean_emit(&b, &t.linear)) }, "what material {i} is on the whole");
        for j in 0..100 {
            let (uv, v, ior, least, wide) = ([r.by(-3., 3.), r.by(-3., 3.)], r.part3(), r.by(0.5, 2.), r.part() * 0.3, r.one() * r.one() * r.one() * 0.1);
            let mut o = c::Read::default();
            unsafe { material_read(&b, &t.linear, V2_(uv), V3_(v), ior, least, wide, &mut o) };
            let w = a.read(uv, v, ior, least, wide);
            same!((surface(&w.surface), w.emit, w.bump, w.soft), o, "material {i} read {j} at {uv:?}");
            same!(a.there_by(uv, v[0]), unsafe { material_there(&b, &t.linear, V2_(uv), v[0]) }, "how much of material {i} is there {j}");
            let (x, y) = (r.way(), r.way());
            same!(a.runs(uv, x, y), unsafe { material_runs(&b, V2_(uv), V3_(x), V3_(y)) }, "which way hair runs on {i} {j}");
        }
    }
}

// ------------------------------------------------------------------ light in files
fn why(e: &[u8; 240]) -> String { e.iter().take_while(|b| **b != 0).map(|b| *b as char).collect() }
fn exr_both(what: &str, f: &[u8]) -> bool {
    let (mut mem, mut w, mut h, mut px, mut e) = (Mem::new(), 0, 0, List::default(), [0u8; 240]);
    let is = unsafe { exr_read(&mut *mem, f.as_ptr(), f.len(), &mut w, &mut h, &mut px, &mut e) };
    match relay_art::render::exr::read(f) {
        Ok(a) => { assert!(is, "{what}: the C says {}", why(&e)); same!(a, (w, h, px), "{what}"); true }
        Err(a) => { assert!(!is, "{what}: the C reads it, the Rust says {a}"); if a.len() < 200 { assert_eq!(a, why(&e), "{what}") } false }
    }
}
fn world_both(what: &str, f: &[u8]) -> bool {
    let (mut mem, mut e) = (Mem::new(), [0u8; 240]);
    let mut o: c::World = unsafe { std::mem::zeroed() };
    let is = unsafe { world_read(&mut *mem, f.as_ptr(), f.len(), &mut o, &mut e) };
    match World::read(f) {
        Ok(a) => { assert!(is, "{what}: the C says {}", why(&e)); same!(world(&a), o, "{what}"); true }
        Err(a) => { assert!(!is, "{what}: the C reads it, the Rust says {a}"); if a.len() < 60 && !a.contains('"') { assert_eq!(a, why(&e), "{what}") } false }
    }
}
/// A .hdr of so many across and down; packed by runs or not.
fn hdr(r: &mut Luck, w: usize, h: usize, runs: bool) -> Vec<u8> {
    let mut v = format!("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\nEXPOSURE=1.0\n\n-Y {h} +X {w}\n").into_bytes();
    for _ in 0..h {
        let px: Vec<[u8; 4]> = { let mut p = [0u8; 4]; (0..w).map(|_| { if r.odd(3) { p = [r.next() as u8, r.next() as u8, r.next() as u8, if r.odd(3) { r.next() as u8 } else { 120 + r.of(20) as u8 }] } p }).collect() };
        if !runs { v.extend(px.iter().flatten()); continue }
        v.extend([2, 2, (w >> 8) as u8, w as u8]);
        for k in 0..4 {
            let mut i = 0;
            while i < w {
                let mut n = 1;
                while i + n < w && n < 127 && px[i + n][k] == px[i][k] { n += 1 }
                if n > 2 { v.extend([128 + n as u8, px[i][k]]); i += n } else { let n = (w - i).min(1 + r.of(20)); v.push(n as u8); v.extend(px[i..i + n].iter().map(|p| p[k])); i += n }
            }
        }
    }
    v
}

pub fn files() {
    let mut r = Luck(7);
    let mut read = [0; 2];
    let files: Vec<(String, Vec<u8>)> = std::fs::read_dir("tests/exr").unwrap().map(|f| { let p = f.unwrap().path(); (p.file_name().unwrap().to_string_lossy().into_owned(), std::fs::read(&p).unwrap()) }).collect();
    assert!(files.len() >= 9);
    for (n, f) in &files { assert!(exr_both(n, f), "{n}"); assert!(world_both(n, f)); }
    // Every exponent a .hdr has, and each colour of it.
    let mut all = b"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 256 +X 256\n".to_vec();
    (0..65536).for_each(|i| all.extend([i as u8, (i * 7) as u8, 255, (i >> 8) as u8]));
    assert!(world_both("every exponent", &all));
    let mut worlds = Vec::new();
    for i in 0..60 {
        let (w, h) = ([1, 7, 8, 9, 300, 4100][r.of(6)], 1 + r.of(20));
        let f = hdr(&mut r, w, h, i % 2 == 0 && w >= 8);
        read[world_both(&format!("made-up .hdr {i}, {w} by {h}"), &f) as usize] += 1;
        if f.len() < 100_000 { worlds.push(f) }
    }
    // Written, and read again.
    for i in 0..60 {
        let (w, h) = (1 + r.of([5, 200, 5000][i % 3]), 1 + r.of(40));
        let mut v = [0.; 3];
        let px: Vec<V3> = (0..w * h).map(|_| { if r.odd(4) { v = match r.of(8) { 0 => [f32::NAN, -1., 1e9], 1 => r.part3().map(|x| x * 1e-6), _ => r.part3().map(|x| x * 9.) } } v }).collect();
        let (mut mem, mut out) = (Mem::new(), List::default());
        unsafe { exr_write(&mut *mem, w, h, &List::of(&px), 1 + i as u32 % 4, &mut out) };
        let a = relay_art::render::exr::write(w, h, &px);
        same!(a, out, "written {i}, {w} by {h}");
        assert!(exr_both(&format!("written and read {i}"), &a));
    }
    // Spoilt ones: refused by both alike, or read alike.
    for i in 0..12_000 {
        let exr = i % 3 != 0;
        let mut f = if exr { files[r.of(files.len())].1.clone() } else { worlds[r.of(worlds.len())].clone() };
        match r.of(4) {
            0 => f.truncate(r.of(f.len())),
            1 => for _ in 0..1 + r.of(4) { let k = r.of(f.len().min(500)); f[k] = r.next() as u8 },
            2 => for _ in 0..1 + r.of(4) { let k = r.of(f.len()); f[k] = r.next() as u8 },
            _ => { let k = r.of(f.len()); f[k] ^= 1 << r.of(8); let j = r.of(f.len().min(400)); f[j] ^= 1 << r.of(8) }
        }
        // A size of thousands by thousands is seen elsewhere: it takes the Rust seconds.
        let ok = if exr { exr_both(&format!("spoilt .exr {i}"), &f) } else { world_both(&format!("spoilt .hdr {i}"), &f) };
        read[ok as usize] += 1;
    }
    println!("files: {} read, {} refused", read[1], read[0]);
}
