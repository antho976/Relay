// What all kernels that follow light share: the scene as it lies on the card, and the numbers paths are drawn by.
// The words are those of the processor's tracer (sample.rs, scene.rs), which this is held to.

struct Setup {
    size: vec2u,
    seed: u32,
    depth: u32,
    /// The eye: where, its ways, half of what it sees and how far the middle of that is off, its lens and focus.
    at: vec3f, flat_: u32,
    right: vec3f, lens: f32,
    up: vec3f, focus: f32,
    back: vec3f, clamp_: f32,
    sees: vec2f, off: vec2f,
    behind: vec3f, exposure: f32,
    /// What it goes about while the lens is open: round where, and how much it turns, looks aside and moves.
    about: vec3f, spin: f32,
    shift: vec3f, pan_x: f32,
    pool_mid: vec3f, pool_reach: f32,
    flags: u32, lights: u32, groups: u32, pan_y: f32,
    catch_z: f32, catch_color: f32, world_mean: f32, world_turn: f32,
    world_even: vec3f, world_px: u32,
    world_wide: u32, world_high: u32, world_rows: u32, world_cols: u32,
    table: u32, pool_mask: u32, samples: u32, tiles: u32,
    noise: f32, goes_wide: f32, band_top: u32, band_rows: u32,
    /// The box of all that goes about, how many parts its time has, and where in `heap` its moments lie.
    goes_lo: vec3f, steps: u32,
    goes_hi: vec3f, movers: u32,
    /// How wide a point of the picture is at the eye, and how much wider for each metre on; where in `heap` the lists of
    /// its hair are said (hair.wgsl), and the sky an eye sees; and where the air of a wide view (far.wgsl).
    pixel: vec2f, hair: u32, plate: u32,
    far: u32,
    /// Where the light with a shape is said (glow.wgsl).
    glows: u32, pad0: u32, pad1: u32,
}

/// Whether there is air in the picture, whether things go about in it and whether there is hair: one without has a shader
/// without.
override AIRY: bool = true;
override GOING: bool = true;
override HAIRY: bool = true;
/// Whether it has a sky of its own behind it.
override WIDE: bool = true;
/// Whether light with a shape hangs in it.
override GLOWS: bool = true;

const CAUSTICS = 1u;
const SEE_WORLD = 2u;
const ASKS = 4u;
const EVEN = 8u;
const CATCH = 16u;
const POOL = 32u;
const MOVES = 64u;
const LIT_SEEN = 128u;
const CLEANS = 256u;
const TRIS_GO = 512u;
const HAZE = 1024u;
const AIR_READY = 2048u;
const EYE_GOES = 4096u;
const NET = 8192u;
/// Light with a shape goes about.
const GLOWS_GO = 16384u;

/// A mesh put somewhere: three rows of its place, and `geo`, first material, first of all triangles, and flags; from the
/// ninth bit of these on, one more than which of what goes about it is.
/// Of one of many copies, what its colours are times and what sets its luck apart from the others'.
struct Inst { m0: vec4f, m1: vec4f, m2: vec4f, id: vec4u, twin: vec4u }
const FLIPPED = 1u;
const SEEN = 2u;
const SUBJECT = 4u;

/// Where in `heap` what a mesh is made of begins, `NONE` where it has none of it.
struct Geo { pos: u32, vert: u32, normal: u32, uv: u32, color: u32, mat: u32, order: u32, first: u32, mats: u32, pad0: u32, pad1: u32, pad2: u32 }
const NONE = 0xffffffffu;

struct Mat {
    color: vec3f, alpha: f32,
    emit: vec3f, metal: f32,
    absorb: vec3f, rough: f32,
    sheen: vec3f, soft: f32,
    wear: vec3f, coat: f32,
    dirt: vec3f, coat_rough: f32,
    glass: f32, ior: f32, shine: f32, over: f32,
    flags: u32, cut: f32, bumpy: f32, group: u32,
    /// Of its pictures (colour, roughness and metal, normal, glow), where in `heap` each is said.
    pics: vec4u,
    /// Where its fine tiles are said (grain.wgsl), and how many times these go over one of its UVs.
    table: u32, table_ior: f32, grain: u32, grain_by: f32,
    /// The other colour of its leaves; and where a cover on it is said, and water (cover.wgsl).
    other: vec3f, cover: u32,
    /// `strips`: of strips of hair, which of the picture's kinds of hair it is (hair.wgsl). `soft_on`: light goes under it only
    /// where this fine tile lies; 0 for all of it.
    water: u32, strips: u32, soft_on: u32, pad1: u32,
}
const HOLES_CUT = 1u;
const HOLES_BLEND = 2u;
const HOLES = 3u;
const THIN = 4u;
const TINT = 8u;
const WEAR = 16u;
const DIRT = 32u;
const OTHER = 64u;
/// Water that falls: how much of it is there goes by what the mesh says.
const FALLS = 128u;
/// Clear, thin and flat: a light may be aimed for and found through it alike.
const PANE = 256u;
/// How much of it is there goes by the mesh's fourth channel too: a coat's layers.
const LAYERED = 2048u;

@group(0) @binding(0) var<storage, read> S: Setup;
@group(0) @binding(1) var tlas: acceleration_structure;
/// Meshes and pictures, kept from one picture to the next, and what is this one's own: tables, what glows, where
/// each of its materials' pictures lies.
@group(0) @binding(2) var<storage, read> heap: array<u32>;
@group(0) @binding(3) var<storage, read> insts: array<Inst>;
@group(0) @binding(4) var<storage, read> geos: array<Geo>;
@group(0) @binding(5) var<storage, read> mats: array<Mat>;

const PI = 3.14159265358979;
const TAU = 6.28318530717959;
const OVER_PI = 0.318309886183791;
/// So far that nothing is there.
const FAR = 3.0e38;

fn f(i: u32) -> f32 { return bitcast<f32>(heap[i]); }
fn f3(i: u32) -> vec3f { return vec3f(f(i), f(i + 1u), f(i + 2u)); }
fn has(flag: u32) -> bool { return (S.flags & flag) != 0u; }
fn lum(c: vec3f) -> f32 { return c.x * 0.2126 + c.y * 0.7152 + c.z * 0.0722; }
fn most(c: vec3f) -> f32 { return max(max(c.x, c.y), c.z); }
fn unit(v: vec3f) -> vec3f { let l = length(v); return select(vec3f(0., 0., 1.), v / l, l > 1e-20); }
fn dimmed(l: vec3f, top: f32) -> vec3f { let m = most(l); return select(l, l * (top / m), m > top); }

/// Where a ray goes in and out of a box: nowhere when the second is not the larger.
fn boxed(lo: vec3f, hi: vec3f, o: vec3f, d: vec3f, far: f32) -> vec2f {
    var a = 0.;
    var b = far;
    for (var k = 0u; k < 3u; k++) {
        if abs(d[k]) < 1e-12 {
            if o[k] < lo[k] || o[k] > hi[k] { return vec2f(1., 0.); }
            continue;
        }
        let x = (lo[k] - o[k]) / d[k];
        let y = (hi[k] - o[k]) / d[k];
        a = max(a, min(x, y));
        b = min(b, max(x, y));
    }
    return vec2f(a, b);
}
fn sound(x: f32) -> bool { return (bitcast<u32>(x) & 0x7f800000u) != 0x7f800000u; }

// ------------------------------------------------------------------ numbers

struct Sampler { seed: u32, index: u32, pair: u32, when: f32 }
var<private> r: Sampler;

fn hash(a: u32) -> u32 {
    var x = a;
    x ^= x >> 16u;
    x *= 0x7feb352du;
    x ^= x >> 15u;
    x *= 0x846ca68bu;
    return x ^ (x >> 16u);
}

fn scramble(a: u32, seed: u32) -> u32 {
    var x = a + seed;
    x ^= x * 0x6c50b47cu;
    x ^= x * 0xb82f1e52u;
    x ^= x * 0xc7afe638u;
    return x ^ (x * 0x8d22f6e6u);
}

fn second(a: u32) -> u32 {
    var i = a;
    i ^= (i & 0xffff0000u) >> 16u;
    i ^= (i & 0xff00ff00u) >> 8u;
    i ^= (i & 0xf0f0f0f0u) >> 4u;
    i ^= (i & 0xccccccccu) >> 2u;
    i ^= (i & 0xaaaaaaaau) >> 1u;
    return i;
}

fn part(x: u32) -> f32 { return f32(x >> 8u) * (1. / 16777216.); }

fn sampler_at(x: u32, y: u32, seed: u32, index: u32) -> Sampler {
    return Sampler(hash(x ^ hash(y ^ hash(seed))), index, 0u, 0.5);
}

fn aside(s: Sampler, k: u32) -> Sampler {
    return Sampler(hash(s.seed ^ hash(s.pair ^ (k * 0x9e3779b9u) ^ 0x2545f491u)), s.index, 0u, s.when);
}

fn next() -> vec2u {
    r.pair += 1u;
    let s = hash(r.seed ^ (r.pair * 0x9e3779b9u));
    return vec2u(s, reverseBits(scramble(reverseBits(r.index), s)) & 16383u);
}

fn two() -> vec2f {
    let n = next();
    return vec2f(part(reverseBits(scramble(n.y, hash(n.x ^ 0x51abc04du)))), part(reverseBits(scramble(second(n.y), hash(n.x ^ 0xa3c59ac3u)))));
}

fn one() -> f32 {
    let n = next();
    return part(reverseBits(scramble(n.y, hash(n.x ^ 0x51abc04du))));
}

/// With a moment of its own.
fn timed() {
    let was = r;
    r = aside(was, 0x74696d65u);
    let w = one();
    r = was;
    r.when = w;
}

fn disc(u: vec2f) -> vec2f { let a = u.y * TAU; return sqrt(u.x) * vec2f(cos(a), sin(a)); }
fn cosine(u: vec2f) -> vec3f { let q = disc(u); return vec3f(q, sqrt(max(1. - q.x * q.x - q.y * q.y, 0.))); }
fn ball(u: vec2f) -> vec3f {
    let z = 1. - 2. * u.x;
    let q = sqrt(max(1. - z * z, 0.));
    let a = u.y * TAU;
    return vec3f(q * cos(a), q * sin(a), z);
}

fn cone(c: f32, u: vec2f) -> vec3f { return coned(1. - c, u); }
/// `wide`: one less the cosine of its edge, which is far below what one can be told apart from for the sun.
fn coned(wide: f32, u: vec2f) -> vec3f {
    let q = disc(u);
    let r2 = dot(q, q);
    let down = r2 * wide;
    let k = select(0., sqrt(max(down * (2. - down) / r2, 0.)), r2 > 0.);
    return vec3f(q * k, 1. - down);
}

struct Frame { a: vec3f, b: vec3f }
fn frame(n: vec3f) -> Frame {
    let s = select(1., -1., n.z < 0.);
    let a = -1. / (s + n.z);
    let b = n.x * n.y * a;
    return Frame(vec3f(1. + s * n.x * n.x * a, s * b, -s * n.x), vec3f(b, s + n.y * n.y * a, -n.y));
}

/// A point moved off its surface, by as little as numbers can tell there.
fn off(p: vec3f, n: vec3f) -> vec3f {
    let i = vec3i(256. * n);
    let moved = bitcast<vec3f>(bitcast<vec3i>(p) + select(i, -i, p < vec3f(0.)));
    return select(moved, p + n / 65536., abs(p) < vec3f(1. / 32.));
}

// ------------------------------------------------------------------ the eye

struct Ray { o: vec3f, d: vec3f }

/// Turned round an axis (one long) by so many radians.
fn turned(v: vec3f, axis: vec3f, a: f32) -> vec3f {
    let c = cos(a);
    return v * c + cross(axis, v) * sin(a) + axis * (dot(axis, v) * (1. - c));
}

/// The ray from the middle of the lens to what the eye's own is to show, until that has met something.
var<private> pin: Ray;
var<private> pinned: bool;

/// Through a place of the picture, 0 to 1 across and down.
fn eye_ray(q: vec2f) -> Ray {
    var at = S.at;
    var right = S.right;
    var up = S.up;
    var back = S.back;
    if has(EYE_GOES) {
        let by = r.when - 0.5;
        let z = vec3f(0., 0., 1.);
        at = S.about + turned(at - S.about, z, S.spin * by) + S.shift * by;
        let own_right = right;
        let own_up = up;
        right = turned(turned(turned(right, own_right, S.pan_y * by), own_up, -S.pan_x * by), z, S.spin * by);
        up = turned(turned(turned(up, own_right, S.pan_y * by), own_up, -S.pan_x * by), z, S.spin * by);
        back = turned(turned(turned(back, own_right, S.pan_y * by), own_up, -S.pan_x * by), z, S.spin * by);
    }
    pinned = false;
    let across = right * ((q.x * 2. - 1.) * S.sees.x + S.off.x) + up * ((1. - q.y * 2.) * S.sees.y + S.off.y);
    if S.flat_ != 0u { return Ray(at + across, -back); }
    let d = across - back;
    if S.lens <= 0. { return Ray(at, normalize(d)); }
    if GLOWS {
        pin = Ray(at, normalize(d));
        pinned = true;
    }
    let l = disc(two());
    let o = at + right * (l.x * S.lens) + up * (l.y * S.lens);
    return Ray(o, normalize(at + d * S.focus - o));
}

/// Which way in the picture something goes that a ray `d` meets, twice as far round.
fn eye_along(way: vec3f, d: vec3f) -> vec2f {
    let w = vec3f(dot(way, S.right), dot(way, S.up), dot(way, S.back));
    let e = vec3f(dot(d, S.right), dot(d, S.up), dot(d, S.back));
    let q = select(vec2f(e.x * w.z - w.x * e.z, w.y * e.z - e.y * w.z), vec2f(w.x, -w.y), S.flat_ != 0u);
    let all = dot(q, q);
    return select(vec2f(q.x * q.x - q.y * q.y, 2. * q.x * q.y) / max(all, 1e-20), vec2f(0.), all <= 1e-20);
}

/// A place in a pixel and a little over its edge, most often near its middle.
fn tent(u: vec2f) -> vec2f { return select(1. - sqrt(2. - 2. * u), sqrt(2. * u) - 1., u < vec2f(0.5)); }
