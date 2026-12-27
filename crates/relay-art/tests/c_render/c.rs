//! What c/render's headers say, for Rust; and the bits of an answer, to hold two against each other.
#![allow(dead_code, improper_ctypes)]

use relay_mesh::math::V3;
use std::ffi::{c_char, c_void};

pub type V2 = [f32; 2];
pub type P = *const c_void;

#[repr(C)] #[derive(Debug)]
pub struct List<T> { pub p: *mut T, pub n: usize, pub cap: usize }
impl<T> Clone for List<T> { fn clone(&self) -> Self { *self } }
impl<T> Copy for List<T> {}
impl<T> Default for List<T> { fn default() -> Self { List { p: std::ptr::null_mut(), n: 0, cap: 0 } } }
impl<T> List<T> {
    pub fn of(v: &[T]) -> List<T> { List { p: v.as_ptr().cast_mut(), n: v.len(), cap: v.len() } }
    pub fn get(&self) -> &[T] { if self.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(self.p, self.n) } } }
}

#[repr(C, align(16))]
pub struct Mem([u64; 16]);
impl Mem { pub fn new() -> Box<Mem> { let mut m = Box::new(Mem([0; 16])); unsafe { mem_open(&mut *m) }; m } }
impl Drop for Mem { fn drop(&mut self) { unsafe { mem_close(self) } } }

#[repr(C)] #[derive(Debug, Clone, Copy, Default)] pub struct MaybeV3 { pub is: bool, pub at: V3 }
#[repr(C)] #[derive(Debug, Clone, Copy, Default)] pub struct MaybeF { pub is: bool, pub x: f32 }
impl From<Option<V3>> for MaybeV3 { fn from(o: Option<V3>) -> MaybeV3 { MaybeV3 { is: o.is_some(), at: o.unwrap_or_default() } } }
impl From<Option<f32>> for MaybeF { fn from(o: Option<f32>) -> MaybeF { MaybeF { is: o.is_some(), x: o.unwrap_or_default() } } }

#[repr(C)] #[derive(Debug, Clone, Copy, Default)] pub struct Sampler { pub seed: u32, pub index: u32, pub pair: u32, pub when: f32 }
#[repr(C)] #[derive(Debug, Clone, Copy, Default)] pub struct Goes { pub about: V3, pub spin: f32, pub pan: V2, pub shift: V3 }
#[repr(C)] #[derive(Debug, Clone, Copy, Default)]
pub struct Eye { pub at: V3, pub right: V3, pub up: V3, pub back: V3, pub half: V2, pub off: V2, pub flat: bool, pub lens: f32, pub focus: f32, pub goes: bool, pub go: Goes }
#[repr(C)] #[derive(Debug, Clone, Copy, Default)]
pub struct View { pub turn: f32, pub tilt: f32, pub roll: f32, pub from: MaybeV3, pub to: MaybeV3, pub lens: f32, pub flat: bool, pub across: MaybeF, pub fill: f32, pub fstop: MaybeF, pub focus: MaybeV3, pub spin: f32, pub pan: V2, pub speed: V3 }

#[repr(C)] pub struct Shine(pub [V2; 1024]);
#[repr(C)] pub struct Glass { pub ior: f32, pub t: [V2; 1024] }
#[repr(C)] #[derive(Debug, Clone, Copy, Default)]
pub struct Surface { pub color: V3, pub metal: f32, pub alpha: f32, pub shine: f32, pub coat: f32, pub coat_alpha: f32, pub glass: f32, pub ior: f32, pub thin: bool, pub bare: bool, pub over: f32, pub sheen: V3 }
#[repr(C)] #[derive(Debug, Clone, Copy, Default)] pub struct Bounce { pub way: V3, pub keep: V3, pub pdf: f32, pub alpha: f32, pub glass: bool }

#[repr(C)] #[derive(Debug, Clone, Copy, Default)] pub struct Aim { pub way: V3, pub far: f32, pub glow: V3, pub pdf: f32, pub sole: bool, pub deep: f32 }
#[repr(C)] #[derive(Clone, Copy)]
pub struct Fire { pub of: P, pub glow: V3, pub worth: Option<extern "C" fn(P, V3, *const V3) -> f32>, pub aim: Option<extern "C" fn(P, V3, V2_, *mut Aim) -> bool> }
/// Two floats handed over by value.
#[repr(C)] #[derive(Debug, Clone, Copy, Default)] pub struct V2_(pub V2);
#[repr(C)] #[derive(Debug, Clone, Copy, Default)] pub struct V3_(pub V3);
#[repr(C)] #[derive(Clone, Copy)]
pub struct Light { pub kind: u32, pub a: V3, pub b: V3, pub n: V3, pub r: f32, pub inner: f32, pub outer: f32, pub edge: f32, pub gobo: u32, pub fire: Fire, pub at: V3, pub glow: V3, pub seen: bool, pub ghost: bool }
#[repr(C)] #[derive(Clone, Copy)]
pub struct World { pub wide: usize, pub high: usize, pub px: List<V3>, pub rows: List<f32>, pub cols: List<f32>, pub mean: f32, pub turn: f32, pub even: bool, pub all: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Window { pub way: V3, pub full: f32, pub end: f32, pub glow: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Sky { pub top: V3, pub horizon: V3, pub ground: V3, pub fall: f32, pub windows: List<Window> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Lit { pub tri: u32, pub corners: [V3; 3], pub area: f32 }
pub type Rows = [[f32; 4]; 3];
#[repr(C)] #[derive(Clone, Copy)] pub struct Group { pub glow: V3, pub tris: List<Lit>, pub sums: List<f32>, pub area: f32, pub mid: V3, pub reach: f32, pub size: f32, pub placed: bool, pub at: Rows }
#[repr(C)] #[derive(Clone, Copy)] pub struct Node { pub mid: V3, pub reach: f32, pub power: f32, pub kids: [u32; 2], pub up: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Tree { pub all: List<Node>, pub root: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Lights { pub list: List<Light>, pub groups: List<Group>, pub world: *const World, pub tree: Tree, pub first: List<u32>, pub of: List<u32> }
#[repr(C)] #[derive(Debug, Clone, Copy, Default)] pub struct Odds { pub of: [f32; 32], pub cut: [u32; 32], pub cuts: u32, pub faces: bool, pub n: V3, pub aims: u32 }
#[repr(C)] #[derive(Debug, Clone, Copy, Default)] pub struct Found { pub aim: Aim, pub lamp: u32, pub tri: u32, pub at: V2 }
#[repr(C)] #[derive(Debug, Clone, Copy, Default)] pub struct LampAt { pub mid: V3, pub reach: f32, pub power: f32 }

#[repr(C)] #[derive(Clone, Copy)] pub struct Picture { pub wide: usize, pub high: usize, pub px: *const u8 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Laid { pub of: *const Picture, pub by: [[f32; 3]; 2] }
#[repr(C)] #[derive(Clone, Copy, Default)] pub struct GrainAdds { pub lean: V2, pub tone: f32, pub rough: f32, pub share: f32 }
#[repr(C)] #[derive(Clone, Copy)]
pub struct GrainAt { pub of: P, pub at: Option<extern "C" fn(P, V2_, f32, u8, *mut GrainAdds) -> bool>, pub number: Option<extern "C" fn(P, V2_) -> u8>, pub by: f32 }
#[repr(C)] #[derive(Clone, Copy, Default)] pub struct Strips { pub dense: f32, pub shine: f32, pub wet: f32, pub thin: f32, pub kind: u32 }
#[repr(C)] #[derive(Clone, Copy, Default)] pub struct Lies { pub color: V3, pub rough: f32, pub ns: V3 }
#[repr(C)] #[derive(Clone, Copy)]
pub struct Cover { pub of: P, pub follows: bool, pub lies: extern "C" fn(P, V3_, V3_, *const [f32; 5], f32, bool, *const V2, *const [V3; 2], *mut Lies) }
#[repr(C)] #[derive(Clone, Copy, Default)] pub struct WaterTop { pub lean: V2, pub white: f32, pub rough: f32, pub color: V3 }
#[repr(C)] #[derive(Clone, Copy)]
pub struct Water { pub of: P, pub falls: bool, pub murk: MaybeV3, pub per: f32, pub top: extern "C" fn(P, V2_, V3_, f32, *mut WaterTop), pub there: extern "C" fn(P, V2_, V3_, f32) -> f32 }
#[repr(C)] #[derive(Clone, Copy)]
pub struct Material {
    pub name: *const c_char, pub color: V3, pub color_map: Laid, pub alpha: f32, pub holes: u32, pub cut: f32, pub metal: f32, pub rough: f32, pub orm_map: Laid, pub normal_map: Laid, pub bump: f32,
    pub grain: GrainAt, pub emit: V3, pub emit_map: Laid, pub coat: f32, pub coat_rough: f32, pub glass: f32, pub ior: f32, pub shine: f32, pub thin: bool, pub absorb: V3, pub dye: V3, pub soft: f32, pub soft_on: u8,
    pub over: f32, pub sheen: V3, pub other: MaybeV3, pub wear: MaybeV3, pub dirt: MaybeV3, pub tint: bool, pub table: *const Glass, pub cover: *const Cover, pub water: *const Water, pub hair: bool, pub strips: Strips, pub layered: bool, pub burns: u8,
}
#[repr(C)] #[derive(Debug, Clone, Copy, Default)] pub struct Read { pub surface: Surface, pub emit: V3, pub bumped: bool, pub bump: V3, pub soft: f32 }
#[repr(C)] pub struct Tables { pub shine: Shine, pub linear: [f32; 256] }

#[repr(C)] #[derive(Clone, Copy)] pub struct CData { pub kind: u32, pub list: List<u32> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CLayer { pub name: *const c_char, pub by: u32, pub data: CData }
#[repr(C)] #[derive(Clone, Copy)] pub struct CMesh { pub at: List<V3>, pub from: List<u32>, pub corners: List<u32>, pub layers: List<CLayer> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Twin { pub xf: Rows, pub tint: [u8; 4] }
#[repr(C)] #[derive(Clone, Copy)] pub struct Thing { pub mesh: *const CMesh, pub mats: List<Material>, pub xf: [[f64; 4]; 3], pub seen: bool, pub subject: bool, pub many: List<Twin> }

#[repr(C, align(16))] #[derive(Debug, Clone, Copy)] pub struct Node4 { pub lo: [[f32; 4]; 3], pub hi: [[f32; 4]; 3], pub child: [u32; 4] }
#[repr(C, align(16))] #[derive(Debug, Clone, Copy)] pub struct Tri4 { pub corner: [[f32; 4]; 3], pub edges: [[[f32; 4]; 3]; 2], pub ids: [u32; 4] }
#[repr(C)] #[derive(Debug, Clone, Copy)] pub struct Wide { pub nodes: List<Node4>, pub leaves: List<Tri4> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Boxes6 { pub lo: [[f32; 4]; 3], pub hi: [[f32; 4]; 3] }
#[repr(C)] #[derive(Clone, Copy)] pub struct Moving { pub steps: usize, pub child: List<[u32; 4]>, pub boxes: List<Boxes6>, pub leaves: List<[[[f32; 4]; 3]; 3]>, pub ids: List<[u32; 4]>, pub place: List<u32> }
#[repr(C)] #[derive(Clone, Copy)] pub struct SceneGoes { pub is: bool, pub first: u32, pub tree: Moving, pub normals: List<[u32; 3]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CrowdKind { pub tree: Wide, pub first: u32, pub of: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CrowdPut { pub out: Rows, pub back: Rows, pub kind: u32, pub tint: [u8; 4] }
#[repr(C)] #[derive(Clone, Copy)] pub struct Crowd { pub kinds: List<CrowdKind>, pub put: List<CrowdPut>, pub parts: List<[u32; 2]>, pub tree: List<Node4> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Face { pub normal: [V3; 3], pub uv: [V2; 3], pub color: [[u8; 4]; 3], pub mat: u32, pub group: u32, pub seen: bool, pub subject: bool, pub flat: bool }
#[repr(C)] #[derive(Clone, Copy, Default)] pub struct Catch { pub is: bool, pub z: f32, pub color: f32 }
#[repr(C)] #[derive(Clone, Copy, Default)] pub struct AirWay { pub lets: f32, pub light: V3, pub fire: V3 }
#[repr(C)] #[derive(Clone, Copy)]
pub struct Air { pub of: P, pub ready: bool, pub lets: extern "C" fn(P, V3_, V3_, f32) -> f32, pub along: extern "C" fn(P, V3_, V3_, f32, u32, *const Odds, f32, f32) -> AirWay }
#[repr(C)] #[derive(Clone, Copy, Default)] pub struct Charred { pub color: V3, pub rough: f32, pub metal: f32, pub glow: V3, pub n: V3, pub dull: f32 }
pub type Dim = Option<extern "C" fn(P, f32) -> f32>;
#[repr(C)] #[derive(Clone, Copy)]
pub struct Glows {
    pub of: P, pub moves: bool, pub chars: usize, pub of_tile: extern "C" fn(P, u8) -> u8,
    pub on: extern "C" fn(P, usize, V3_, V3_, u8, V3_, f32, f32, bool, *mut Charred) -> bool,
    pub along: extern "C" fn(P, V3_, V3_, f32, f32, *const [V3; 2], Dim, P, *mut f32) -> V3_,
    pub share: extern "C" fn(P, V3_, V3_, f32, *const Odds, f32, Dim, P) -> V3_,
}
#[repr(C)] #[derive(Clone, Copy, Default)] pub struct HairMet { pub t: f32, pub strand: u32, pub along: f32, pub h: f32, pub way: V3, pub wide: f32 }
#[repr(C)] #[derive(Clone, Copy, Default)] pub struct HairShown { pub kind: u32, pub color: V3, pub glow: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct HairStrand { pub color: V3, pub glow: V3, pub facing: V3, pub own: Own }
#[repr(C, align(16))] #[derive(Clone, Copy)] pub struct Own(pub [u8; 224]);
#[repr(C)] #[derive(Clone, Copy)]
pub struct Hair {
    pub of: P, pub exact: bool,
    pub first: extern "C" fn(P, V3_, V3_, f32, f32, *mut HairMet) -> bool,
    pub met: extern "C" fn(P, *const HairMet, *const HairShown, V3_, V3_, *mut HairStrand),
    pub many: extern "C" fn(P, V3_, V3_, f32, f32, f32) -> f32,
    pub shade: extern "C" fn(P, V3_, V3_, f32) -> V3_,
    pub answer: extern "C" fn(P, *const HairStrand, V3_, f32, f32) -> V3_,
    pub bounce: extern "C" fn(P, *const HairStrand, f32, V3_, *mut V3, *mut V3),
    pub leaves: extern "C" fn(P, *const HairStrand) -> V3_,
}
#[repr(C)] #[derive(Clone, Copy)] pub struct WideAir { pub of: P, pub along: extern "C" fn(P, V3_, V3_, f32, *mut V3) -> f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Plate { pub of: P, pub see: extern "C" fn(P, V3_, *mut V3) -> bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct Patch { pub key: u64, pub light: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Pool { pub mid: V3, pub reach: f32, pub mask: usize, pub table: List<Patch>, pub patches: usize }
#[repr(C)] #[derive(Clone, Copy)]
pub struct Scene {
    pub tables: *const Tables, pub tree: Wide, pub goes: SceneGoes, pub crowd: Crowd, pub tris: List<[V3; 3]>, pub faces: List<Face>, pub mats: List<Material>, pub whose: List<u32>, pub lights: Lights, pub catch: Catch,
    pub asks: bool, pub notes: List<*const c_char>, pub pool: *const Pool, pub air: *const Air, pub plate: *const Plate, pub wide: *const WideAir, pub hair: *const Hair, pub glows: *const Glows, pub pixel: V2,
}
#[repr(C)] #[derive(Clone, Copy, Default)] pub struct Rules { pub depth: u32, pub caustics: bool, pub clamp: f32, pub world: bool, pub behind: V3 }
#[repr(C)] #[derive(Debug, Clone, Copy, Default)]
pub struct Seen { pub light: V3, pub clear: f32, pub subject: f32, pub shade: V2, pub color: V3, pub normal: V3, pub dull: f32, pub hair: V3, pub glow: V3, pub air: V3, pub veil: f32, pub of: u32 }
#[repr(C)] #[derive(Debug, Clone, Copy, Default)] pub struct Matte { pub at: V3, pub n: V3, pub lift: V3, pub mats: [u32; 4], pub many: u32 }
#[repr(C)] #[derive(Debug, Clone, Copy, Default)] pub struct Mattes { pub p: [Matte; 4], pub n: usize }
#[repr(C)] #[derive(Clone, Copy)] pub struct Shot { pub size: [u32; 2], pub samples: u32, pub noise: f32, pub until: f64, pub seed: u32, pub rules: Rules, pub exposure: f32, pub clean: bool }
#[repr(C)] #[derive(Clone, Copy)]
pub struct Film {
    pub size: [usize; 2], pub light: List<V3>, pub spread: List<f32>, pub clear: List<f32>, pub subject: List<f32>, pub shade: List<V2>, pub doubt: List<f32>, pub color: List<V3>, pub normal: List<V3>, pub dull: List<f32>, pub hair: List<V2>,
    pub glow: List<V3>, pub unsure: List<V3>, pub air: List<V3>, pub veil: List<f32>, pub mean: f32, pub top: u32, pub noise: f32, pub worst: f32, pub worst_at: [u32; 2], pub done: bool, pub late: bool, pub sums: [f64; 3], pub spent: List<f64>, pub took: [f64; 2],
}
#[repr(C)] #[derive(Clone, Copy)] pub struct Print { pub size: [usize; 2], pub px: List<[f32; 4]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Relief { pub normal: Print, pub depth: Print }

pub type M = *mut Mem;
extern "C" {
    fn mem_open(m: M);
    fn mem_close(m: M);
    pub fn eye_view() -> View;
    pub fn eye_goes(v: *const View, mid: V3_, out: *mut Goes) -> bool;
    pub fn eye_ways(v: *const View, mid: V3_, out: *mut [V3; 3]);
    pub fn eye_fit(v: *const View, size: *const [u32; 2], p: *const V3, n: usize, mid: V3_, reach: f32) -> Eye;
    pub fn eye_over(e: Eye, floor: f32, least: f32) -> Eye;
    pub fn eye_gone(e: *const Eye, g: *const Goes, by: f32) -> Eye;
    pub fn eye_ray(e: *const Eye, x: f32, y: f32, when: f32, r: *mut Sampler, o: *mut V3, d: *mut V3);
    pub fn eye_along(e: *const Eye, way: V3_, d: V3_, out: *mut V2);
    pub fn eye_part(e: *const Eye, part: *const [f32; 4]) -> Eye;
    pub fn eye_pixels(e: *const Eye, across: u32, out: *mut V2);
    pub fn eye_pixel(e: *const Eye, p: V3_, across: u32) -> f32;
    pub fn eye_see(e: *const Eye, p: V3_, out: *mut V2);
    pub fn surface_shine(o: *mut Shine);
    pub fn surface_glass(o: *mut Glass, ior: f32, threads: u32);
    pub fn surface_fresnel(cos: f32, ior: f32) -> f32;
    pub fn surface_halves(s: *const Surface, t: *const Shine, cos: f32, matte: *mut V3, rest: *mut f32);
    pub fn surface_split(s: *const Surface, cos: f32) -> f32;
    pub fn surface_answer(s: *const Surface, t: *const Shine, v: V3_, l: V3_, g: *const Glass, pdf: *mut f32) -> V3_;
    pub fn surface_bounce(s: *const Surface, t: *const Shine, v: V3_, pick: f32, u: V2_, side: f32, g: *const Glass, out: *mut Bounce) -> bool;
    pub fn surface_cone(cos: f32, u: V2_) -> V3_;
    pub fn light_gobo(name: *const c_char) -> i32;
    pub fn light_area(at: V3_, to: V3_, size: *const V2, round: bool, w: V3_) -> Light;
    pub fn light_ball(at: V3_, r: f32, w: V3_) -> Light;
    pub fn light_spot(at: V3_, to: V3_, r: f32, angle: f32, soft: f32, w: V3_) -> Light;
    pub fn light_sun(way: V3_, deg: f32, w: V3_) -> Light;
    pub fn light_worth(l: *const Light, p: V3_, n: *const V3) -> f32;
    pub fn light_aim(l: *const Light, p: V3_, u: V2_, out: *mut Aim) -> bool;
    pub fn light_meet(l: *const Light, p: V3_, way: V3_, t: *mut f32) -> bool;
    pub fn light_chance(l: *const Light, p: V3_, way: V3_, far: f32) -> f32;
    pub fn world_even(m: M, c: V3_) -> World;
    pub fn world_sky(m: M, s: *const Sky) -> World;
    pub fn world_of(m: M, w: usize, h: usize, px: List<V3>) -> World;
    pub fn world_turn(w: *mut World, deg: f32, by: f32);
    pub fn world_see(w: *const World, d: V3_) -> V3_;
    pub fn world_aim(w: *const World, u: V2_) -> Aim;
    pub fn world_chance(w: *const World, d: V3_) -> f32;
    pub fn world_read(m: M, p: *const u8, n: usize, out: *mut World, w: *mut [u8; 240]) -> bool;
    pub fn light_group(m: M, glow: V3_, tris: List<Lit>) -> Group;
    pub fn light_put(g: *const Group, at: *const Rows) -> Group;
    pub fn light_all(m: M, list: List<Light>, groups: List<Group>, world: *const World, first: List<u32>, of: List<u32>) -> Lights;
    pub fn light_lamp(l: *const Lights, group: u32, copy: u32) -> u32;
    pub fn light_odds(l: *const Lights, p: V3_, n: *const V3, out: *mut Odds);
    pub fn light_find(l: *const Lights, p: V3_, odds: *const Odds, pick: f32, u: V2_, now: P, of: P, out: *mut Found) -> bool;
    pub fn light_group_chance(l: *const Lights, o: *const Odds, p: V3_, g: u32, far: f32, cos: f32) -> f32;
    pub fn light_world_chance(l: *const Lights, o: *const Odds, way: V3_) -> f32;
    pub fn light_met(l: *const Lights, p: V3_, way: V3_, far: f32, camera: bool, o: *const Odds, i: *mut usize, glow: *mut V3, chance: *mut f32) -> bool;
    pub fn lamp_worth(n: *const Node, p: V3_, faces: *const V3) -> f32;
    pub fn lamp_flames(m: M, l: List<Lit>) -> List<LampAt>;
    pub fn lamp_apart(m: M, l: List<Lit>, most: usize) -> List<List<Lit>>;
    pub fn exr_read(m: M, p: *const u8, n: usize, w: *mut usize, h: *mut usize, px: *mut List<V3>, e: *mut [u8; 240]) -> bool;
    pub fn exr_write(m: M, w: usize, h: usize, px: *const List<V3>, threads: u32, out: *mut List<u8>);
    pub fn scene_tables(t: *mut Tables);
    pub fn material_plain() -> Material;
    pub fn material_to_linear(c: f32) -> f32;
    pub fn material_to_srgb(c: f32) -> f32;
    pub fn material_ready(m: M, a: *mut Material, threads: u32);
    pub fn material_tint_over(a: *mut Material, c: V3_, d: f32);
    pub fn material_pane(a: *const Material) -> bool;
    pub fn material_needs_uv(a: *const Material) -> bool;
    pub fn material_mean_emit(a: *const Material, l: *const [f32; 256]) -> V3_;
    pub fn material_runs(a: *const Material, uv: V2_, across: V3_, down: V3_) -> V3_;
    pub fn material_there(a: *const Material, l: *const [f32; 256], uv: V2_, vertex: f32) -> f32;
    pub fn material_read(a: *const Material, l: *const [f32; 256], uv: V2_, vertex: V3_, ior: f32, least: f32, wide: f32, out: *mut Read);
    pub fn scene_new(m: M, t: *const Tables, moments: List<List<Thing>>, least: f32, list: List<Light>, world: *const World, catch: Catch, threads: u32) -> Scene;
    pub fn scene_cast(m: M, t: *const Tables, things: List<Thing>, room: usize) -> List<Light>;
    pub fn trace_path(s: *const Scene, o: V3_, d: V3_, pin: *const [V3; 2], rules: *const Rules, r: *mut Sampler) -> Seen;
    pub fn trace_scout(s: *const Scene, o: V3_, d: V3_, rules: *const Rules, r: *mut Sampler, places: *mut Mattes);
    pub fn trace_falls(s: *const Scene, p: *const Matte, rules: *const Rules, r: *mut Sampler) -> V3_;
    pub fn trace_around(s: *const Scene, p: V3_, d: V3_, odds: *const Odds, rules: *const Rules, r: *mut Sampler, light: *mut V3, front: *mut bool) -> f32;
    pub fn trace_open(s: *const Scene, o: V3_, d: V3_, far: f32, caustics: bool, when: f32, glass: *mut bool) -> V3_;
    pub fn trace_front(s: *const Scene, o: V3_, d: V3_, r: *mut Sampler, way: *mut V3, far: *mut f32) -> bool;
    pub fn trace_nearest(s: *const Scene, o: V3_, d: V3_, r: *mut Sampler, far: *mut f32) -> bool;
    pub fn pool_fill(m: M, s: *mut Scene, eye: *const Eye, shot: *const Shot, mid: V3_, reach: f32, threads: u32);
    pub fn shoot_film(m: M, s: *const Scene, eye: *const Eye, shot: *const Shot, stop: P, threads: u32) -> Film;
    pub fn shoot_develop(m: M, s: *const Scene, eye: *const Eye, shot: *const Shot, glow: bool, stop: P, threads: u32) -> Film;
    pub fn shoot_bands(m: M, s: *const Scene, eye: *const Eye, shot: *const Shot, glow: bool, rows: usize, stop: P, threads: u32) -> Film;
    pub fn shoot_cleaned(m: M, f: *const Film, threads: u32, light: *mut List<V3>, clear: *mut List<f32>, shade: *mut List<V2>);
    pub fn shoot_bloom(f: *mut Film, by: f32, exposure: f32, long: f32, threads: u32);
    pub fn shoot_now() -> f64;
    pub fn print_tone(tone: u32, c: V3_) -> V3_;
    pub fn print_of(m: M, f: *const Film, tone: u32, exposure: f32, on: *const V3, shadow: f32, threads: u32) -> Print;
    pub fn print_glow(m: M, f: *const Film) -> Print;
    pub fn print_smaller(m: M, p: *const Print, w: usize, h: usize, threads: u32) -> Print;
    pub fn print_rgba8(m: M, p: *const Print, threads: u32) -> List<u8>;
    pub fn print_png(m: M, p: *const Print, deep: bool, soon: bool, threads: u32) -> List<u8>;
    pub fn meter_small(size: *const [u32; 2], out: *mut [u32; 2]);
    pub fn meter_look(m: M, f: *const Film, exposure: f32, by: f32) -> V2_;
    pub fn meter_even(f: *mut Film, by: f32, exposure: f32, long: f32, threads: u32);
    pub fn sprite_of(m: M, s: *const Scene, eye: *const Eye, size: *const [u32; 2], seed: u32, span: *const V2, threads: u32) -> Relief;
    pub fn sprite_files(m: M, r: *const Relief, deep: bool, down: bool, out: *mut [List<u8>; 2]);
}

/// The bits of an answer; of what is no number only that it is none.
pub trait Bits { fn bits(&self, to: &mut Vec<u64>); }
impl Bits for f32 { fn bits(&self, to: &mut Vec<u64>) { to.push(if self.is_nan() { u64::MAX } else { self.to_bits() as u64 }) } }
impl Bits for f64 { fn bits(&self, to: &mut Vec<u64>) { to.push(if self.is_nan() { u64::MAX } else { self.to_bits() }) } }
macro_rules! whole { ($($t:ty)*) => { $(impl Bits for $t { fn bits(&self, to: &mut Vec<u64>) { to.push(*self as u64) } })* } }
whole!(u8 u16 u32 u64 usize i32 i64 bool);
impl<T: Bits, const N: usize> Bits for [T; N] { fn bits(&self, to: &mut Vec<u64>) { self.iter().for_each(|x| x.bits(to)) } }
impl<T: Bits> Bits for [T] { fn bits(&self, to: &mut Vec<u64>) { to.push(self.len() as u64); self.iter().for_each(|x| x.bits(to)) } }
impl<T: Bits> Bits for Vec<T> { fn bits(&self, to: &mut Vec<u64>) { self[..].bits(to) } }
impl<T: Bits> Bits for List<T> { fn bits(&self, to: &mut Vec<u64>) { self.get().bits(to) } }
impl<T: Bits + ?Sized> Bits for &T { fn bits(&self, to: &mut Vec<u64>) { (**self).bits(to) } }
impl<T: Bits> Bits for Option<T> { fn bits(&self, to: &mut Vec<u64>) { to.push(self.is_some() as u64); if let Some(x) = self { x.bits(to) } } }
impl Bits for V2_ { fn bits(&self, to: &mut Vec<u64>) { self.0.bits(to) } }
impl Bits for V3_ { fn bits(&self, to: &mut Vec<u64>) { self.0.bits(to) } }
impl Bits for MaybeV3 { fn bits(&self, to: &mut Vec<u64>) { self.is.then_some(self.at).bits(to) } }
macro_rules! tuple { ($($n:ident)*) => { impl<$($n: Bits),*> Bits for ($($n,)*) { #[allow(non_snake_case)] fn bits(&self, to: &mut Vec<u64>) { let ($($n,)*) = self; $($n.bits(to);)* } } } }
tuple!(A B); tuple!(A B C); tuple!(A B C D); tuple!(A B C D E); tuple!(A B C D E F); tuple!(A B C D E F G); tuple!(A B C D E F G H);

thread_local! { pub static HELD: std::cell::Cell<usize> = const { std::cell::Cell::new(0) }; }
/// Stops at the first bit that is not the same, and says which.
#[track_caller]
pub fn same(what: &dyn Fn() -> String, rust: &(impl Bits + ?Sized), c: &(impl Bits + ?Sized)) {
    let (mut a, mut b) = (Vec::new(), Vec::new());
    rust.bits(&mut a); c.bits(&mut b);
    HELD.set(HELD.get() + a.len());
    if a == b { return }
    let i = a.iter().zip(&b).position(|(x, y)| x != y).unwrap_or(a.len().min(b.len()));
    let show = |v: &[u64]| v.get(i).map(|x| format!("{x:#x} ({:e})", f32::from_bits(*x as u32)));
    let off = a.iter().zip(&b).filter(|(x, y)| x != y).count();
    panic!("{}: number {i} of {} and {}: Rust {:?}, C {:?}; {off} are not the same", what(), a.len(), b.len(), show(&a), show(&b));
}
#[macro_export]
macro_rules! same { ($rust:expr, $c:expr, $($what:tt)+) => { $crate::c::same(&|| format!($($what)+), &$rust, &$c) } }
pub fn held() -> usize { HELD.replace(0) }

/// How many numbers other threads held against each other, for [`held`] of the test's own.
static ELSE: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
pub fn same_said() { ELSE.fetch_add(HELD.replace(0), std::sync::atomic::Ordering::Relaxed); }
pub fn held_by_all() -> usize { same_said(); ELSE.swap(0, std::sync::atomic::Ordering::Relaxed) }
