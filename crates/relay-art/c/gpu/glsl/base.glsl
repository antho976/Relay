// What all kernels that follow light share: the scene as it lies on the card, and the numbers paths are drawn by.
// The words are those of the processor's tracer (render/sample.h, render/scene.c), which this is held to.

struct Setup {
    uvec2 size;
    uint seed;
    uint depth;
    /// The eye: where, its ways, half of what it sees and how far the middle of that is off, its lens and focus.
    vec3 at; uint flat_;
    vec3 right; float lens;
    vec3 up; float focus;
    vec3 back; float clamp_;
    vec2 sees; vec2 off;
    vec3 behind; float exposure;
    /// What it goes about while the lens is open: round where, and how much it turns, looks aside and moves.
    vec3 about; float spin;
    vec3 shift; float pan_x;
    vec3 pool_mid; float pool_reach;
    uint flags; uint lights; uint groups; float pan_y;
    float catch_z; float catch_color; float world_mean; float world_turn;
    vec3 world_even; uint world_px;
    uint world_wide; uint world_high; uint world_rows; uint world_cols;
    uint table; uint pool_mask; uint samples; uint tiles;
    float noise; float goes_wide; uint band_top; uint band_rows;
    /// The box of all that goes about, how many parts its time has, and where in `heap` its moments lie.
    vec3 goes_lo; uint steps;
    vec3 goes_hi; uint movers;
    /// How wide a point of the picture is at the eye, and how much wider for each metre on; where in `heap` the lists of
    /// its hair are said (hair.glsl), and the sky an eye sees; and where the air of a wide view (far.glsl).
    vec2 pixel; uint hair; uint plate;
    uint far;
    /// Where the light with a shape is said (glow.glsl).
    uint glows; uint pad0; uint pad1;
};

/// Whether there is air in the picture, whether things go about in it and whether there is hair: one without has a shader
/// without.
layout(constant_id = 0) const bool AIRY = true;
layout(constant_id = 1) const bool GOING = true;
layout(constant_id = 2) const bool HAIRY = true;
/// Whether it has a sky of its own behind it.
layout(constant_id = 3) const bool WIDE = true;
/// Whether light with a shape hangs in it.
layout(constant_id = 4) const bool GLOWS = true;

const uint CAUSTICS = 1u;
const uint SEE_WORLD = 2u;
const uint ASKS = 4u;
const uint EVEN = 8u;
const uint CATCH = 16u;
const uint POOL = 32u;
const uint MOVES = 64u;
const uint LIT_SEEN = 128u;
const uint CLEANS = 256u;
const uint TRIS_GO = 512u;
const uint HAZE = 1024u;
const uint AIR_READY = 2048u;
const uint EYE_GOES = 4096u;
const uint NET = 8192u;
/// Light with a shape goes about.
const uint GLOWS_GO = 16384u;

/// A mesh put somewhere: three rows of its place, and `geo`, first material, first of all triangles, and flags; from the
/// ninth bit of these on, one more than which of what goes about it is.
/// Of one of many copies, what its colours are times and what sets its luck apart from the others'.
struct Inst { vec4 m0; vec4 m1; vec4 m2; uvec4 id; uvec4 twin; };
const uint FLIPPED = 1u;
const uint SEEN = 2u;
const uint SUBJECT = 4u;

/// Where in `heap` what a mesh is made of begins, `NONE` where it has none of it.
struct Geo { uint pos; uint vert; uint normal; uint uv; uint color; uint mat; uint order; uint first; uint mats; uint second; uint pad1; uint pad2; };
const uint NONE = 0xffffffffu;

struct Mat {
    vec3 color; float alpha;
    vec3 emit; float metal;
    vec3 absorb; float rough;
    vec3 sheen; float soft;
    vec3 wear; float coat;
    vec3 dirt; float coat_rough;
    float glass; float ior; float shine; float over;
    uint flags; float cut; float bumpy; uint group;
    /// Of its pictures (colour, roughness and metal, normal, glow), where in `heap` each is said.
    uvec4 pics;
    /// Where its fine tiles are said (grain.glsl), and how many times these go over one of its UVs.
    uint table; float table_ior; uint grain; float grain_by;
    /// The other colour of its leaves; and where a cover on it is said, and water (cover.glsl).
    vec3 other; uint cover;
    /// `strips`: of strips of hair, which of the picture's kinds of hair it is (hair.glsl). `soft_on`: light goes under it only
    /// where this fine tile lies; 0 for all of it. `back`: of the clear of an eye, what the eye behind it sends back, 8 bits a colour.
    uint water; uint strips; uint soft_on; uint back;
};
const uint HOLES_CUT = 1u;
const uint HOLES_BLEND = 2u;
const uint HOLES = 3u;
const uint THIN = 4u;
const uint TINT = 8u;
const uint WEAR = 16u;
const uint DIRT = 32u;
const uint OTHER = 64u;
/// Water that falls: how much of it is there goes by what the mesh says.
const uint FALLS = 128u;
/// Clear, thin and flat: a light may be aimed for and found through it alike.
const uint PANE = 256u;
/// How much of it is there goes by the mesh's fourth channel too: a coat's layers.
const uint LAYERED = 2048u;
/// The clear of an eye: what lies in it is lit through it, by light it bends (`through_lens`).
const uint LENS = 4096u;

layout(std430, set = 0, binding = 0) readonly buffer Setup_ { Setup S; };
/// Meshes and pictures, kept from one picture to the next, and what is this one's own: tables, what glows, where
/// each of its materials' pictures lies.
layout(std430, set = 0, binding = 2) readonly buffer Heap_ { uint heap[]; };
layout(std430, set = 0, binding = 3) readonly buffer Insts_ { Inst insts[]; };
layout(std430, set = 0, binding = 4) readonly buffer Geos_ { Geo geos[]; };
layout(std430, set = 0, binding = 5) readonly buffer Mats_ { Mat mats[]; };

// A number too large for the kind it becomes is the largest of that kind: without this it is whatever the card makes of it.
uint to_uint(float x) { return uint(clamp(x, 0., 4294967040.)); }
uvec2 to_uvec2(vec2 x) { return uvec2(clamp(x, vec2(0.), vec2(4294967040.))); }
uvec3 to_uvec3(vec3 x) { return uvec3(clamp(x, vec3(0.), vec3(4294967040.))); }
int to_int(float x) { return int(clamp(x, -2147483648., 2147483520.)); }
ivec2 to_ivec2(vec2 x) { return ivec2(clamp(x, vec2(-2147483648.), vec2(2147483520.))); }
ivec3 to_ivec3(vec3 x) { return ivec3(clamp(x, vec3(-2147483648.), vec3(2147483520.))); }
/// The four bytes of a word, the lowest first.
uvec4 unpacked(uint w) { return uvec4(w & 255u, (w >> 8u) & 255u, (w >> 16u) & 255u, w >> 24u); }
/// What others may be adding to at the same time.
#define loaded(x) atomicLoad(x, gl_ScopeDevice, 0, 0)

const float PI = 3.14159265358979;
const float TAU = 6.28318530717959;
const float OVER_PI = 0.318309886183791;
/// So far that nothing is there.
const float FAR = 3.0e38;

float f(uint i) { return uintBitsToFloat(heap[i]); }
vec3 f3(uint i) { return vec3(f(i), f(i + 1u), f(i + 2u)); }
bool has(uint flag) { return (S.flags & flag) != 0u; }
float lum(vec3 c) { return c.x * 0.2126 + c.y * 0.7152 + c.z * 0.0722; }
float most(vec3 c) { return max(max(c.x, c.y), c.z); }
vec3 unit(vec3 v) { float l = length(v); return mix(vec3(0., 0., 1.), v / l, bvec3(l > 1e-20)); }
vec3 dimmed(vec3 l, float top) { float m = most(l); return mix(l, l * (top / m), bvec3(m > top)); }

/// Where a ray goes in and out of a box: nowhere when the second is not the larger.
vec2 boxed(vec3 lo, vec3 hi, vec3 o, vec3 d, float far) {
    float a = 0.;
    float b = far;
    for (uint k = 0u; k < 3u; k++) {
        if (abs(d[k]) < 1e-12) {
            if (o[k] < lo[k] || o[k] > hi[k]) { return vec2(1., 0.); }
            continue;
        }
        float x = (lo[k] - o[k]) / d[k];
        float y = (hi[k] - o[k]) / d[k];
        a = max(a, min(x, y));
        b = min(b, max(x, y));
    }
    return vec2(a, b);
}
bool sound(float x) { return (floatBitsToUint(x) & 0x7f800000u) != 0x7f800000u; }

// ------------------------------------------------------------------ numbers

struct Sampler { uint seed; uint index; uint pair; float when; };
Sampler r = {};

uint hash(uint a) {
    uint x = a;
    x ^= x >> 16u;
    x *= 0x7feb352du;
    x ^= x >> 15u;
    x *= 0x846ca68bu;
    return x ^ (x >> 16u);
}

uint scramble(uint a, uint seed) {
    uint x = a + seed;
    x ^= x * 0x6c50b47cu;
    x ^= x * 0xb82f1e52u;
    x ^= x * 0xc7afe638u;
    return x ^ (x * 0x8d22f6e6u);
}

uint second(uint a) {
    uint i = a;
    i ^= (i & 0xffff0000u) >> 16u;
    i ^= (i & 0xff00ff00u) >> 8u;
    i ^= (i & 0xf0f0f0f0u) >> 4u;
    i ^= (i & 0xccccccccu) >> 2u;
    i ^= (i & 0xaaaaaaaau) >> 1u;
    return i;
}

float part(uint x) { return float(x >> 8u) * (1. / 16777216.); }

Sampler sampler_at(uint x, uint y, uint seed, uint index) {
    return Sampler(hash(x ^ hash(y ^ hash(seed))), index, 0u, 0.5);
}

Sampler aside(Sampler s, uint k) {
    return Sampler(hash(s.seed ^ hash(s.pair ^ (k * 0x9e3779b9u) ^ 0x2545f491u)), s.index, 0u, s.when);
}

uvec2 next() {
    r.pair += 1u;
    uint s = hash(r.seed ^ (r.pair * 0x9e3779b9u));
    return uvec2(s, bitfieldReverse(scramble(bitfieldReverse(r.index), s)) & 16383u);
}

vec2 two() {
    uvec2 n = next();
    return vec2(part(bitfieldReverse(scramble(n.y, hash(n.x ^ 0x51abc04du)))), part(bitfieldReverse(scramble(second(n.y), hash(n.x ^ 0xa3c59ac3u)))));
}

float one() {
    uvec2 n = next();
    return part(bitfieldReverse(scramble(n.y, hash(n.x ^ 0x51abc04du))));
}

/// With a moment of its own.
void timed() {
    Sampler was = r;
    r = aside(was, 0x74696d65u);
    float w = one();
    r = was;
    r.when = w;
}

vec2 disc(vec2 u) { float a = u.y * TAU; return sqrt(u.x) * vec2(cos(a), sin(a)); }
vec3 cosine(vec2 u) { vec2 q = disc(u); return vec3(q, sqrt(max(1. - q.x * q.x - q.y * q.y, 0.))); }
vec3 ball(vec2 u) {
    float z = 1. - 2. * u.x;
    float q = sqrt(max(1. - z * z, 0.));
    float a = u.y * TAU;
    return vec3(q * cos(a), q * sin(a), z);
}

vec3 coned(float wide, vec2 u);
vec3 cone(float c, vec2 u) { return coned(1. - c, u); }
/// `wide`: one less the cosine of its edge, which is far below what one can be told apart from for the sun.
vec3 coned(float wide, vec2 u) {
    vec2 q = disc(u);
    float r2 = dot(q, q);
    float down = r2 * wide;
    float k = mix(0., sqrt(max(down * (2. - down) / r2, 0.)), r2 > 0.);
    return vec3(q * k, 1. - down);
}

struct Frame { vec3 a; vec3 b; };
Frame frame(vec3 n) {
    float s = mix(1., -1., n.z < 0.);
    float a = -1. / (s + n.z);
    float b = n.x * n.y * a;
    return Frame(vec3(1. + s * n.x * n.x * a, s * b, -s * n.x), vec3(b, s + n.y * n.y * a, -n.y));
}

/// A point moved off its surface, by as little as numbers can tell there.
vec3 off(vec3 p, vec3 n) {
    ivec3 i = to_ivec3(256. * n);
    vec3 moved = intBitsToFloat(floatBitsToInt(p) + mix(i, -i, lessThan(p, vec3(0.))));
    return mix(moved, p + n / 65536., lessThan(abs(p), vec3(1. / 32.)));
}

// ------------------------------------------------------------------ the eye

struct Ray { vec3 o; vec3 d; };

/// Turned round an axis (one long) by so many radians.
vec3 turned(vec3 v, vec3 axis, float a) {
    float c = cos(a);
    return v * c + cross(axis, v) * sin(a) + axis * (dot(axis, v) * (1. - c));
}

/// The ray from the middle of the lens to what the eye's own is to show, until that has met something.
Ray pin = {};
bool pinned = false;

/// Through a place of the picture, 0 to 1 across and down.
Ray eye_ray(vec2 q) {
    vec3 at = S.at;
    vec3 right = S.right;
    vec3 up = S.up;
    vec3 back = S.back;
    if (has(EYE_GOES)) {
        float by = r.when - 0.5;
        vec3 z = vec3(0., 0., 1.);
        at = S.about + turned(at - S.about, z, S.spin * by) + S.shift * by;
        vec3 own_right = right;
        vec3 own_up = up;
        right = turned(turned(turned(right, own_right, S.pan_y * by), own_up, -S.pan_x * by), z, S.spin * by);
        up = turned(turned(turned(up, own_right, S.pan_y * by), own_up, -S.pan_x * by), z, S.spin * by);
        back = turned(turned(turned(back, own_right, S.pan_y * by), own_up, -S.pan_x * by), z, S.spin * by);
    }
    pinned = false;
    vec3 across = right * ((q.x * 2. - 1.) * S.sees.x + S.off.x) + up * ((1. - q.y * 2.) * S.sees.y + S.off.y);
    if (S.flat_ != 0u) { return Ray(at + across, -back); }
    vec3 d = across - back;
    if (S.lens <= 0.) { return Ray(at, normalize(d)); }
    if (GLOWS) {
        pin = Ray(at, normalize(d));
        pinned = true;
    }
    vec2 l = disc(two());
    vec3 o = at + right * (l.x * S.lens) + up * (l.y * S.lens);
    return Ray(o, normalize(at + d * S.focus - o));
}

/// Which way in the picture something goes that a ray `d` meets, twice as far round.
vec2 eye_along(vec3 way, vec3 d) {
    vec3 w = vec3(dot(way, S.right), dot(way, S.up), dot(way, S.back));
    vec3 e = vec3(dot(d, S.right), dot(d, S.up), dot(d, S.back));
    vec2 q = mix(vec2(e.x * w.z - w.x * e.z, w.y * e.z - e.y * w.z), vec2(w.x, -w.y), bvec2(S.flat_ != 0u));
    float all = dot(q, q);
    return mix(vec2(q.x * q.x - q.y * q.y, 2. * q.x * q.y) / max(all, 1e-20), vec2(0.), bvec2(all <= 1e-20));
}

/// A place in a pixel and a little over its edge, most often near its middle.
vec2 tent(vec2 u) { return mix(1. - sqrt(2. - 2. * u), sqrt(2. * u) - 1., lessThan(u, vec2(0.5))); }

// ------------------------------------------------------------------ what a kernel is given, and what it makes

/// Which part of a kernel's work this is.
struct Chunk { uint first; uint mode; uint round; uint most; };
layout(push_constant) uniform Chunk_ { Chunk C; };

/// What the samples of a pixel brought.
struct Sum {
    vec3 light; float square;
    vec3 color; float square_color;
    vec3 normal; float square_normal;
    vec3 glow; float square_clear;
    vec3 air; float veil;
    float clear; float subject; vec2 shade;
    vec3 shades; uint n;
    float dull; uint rest; vec2 hair;
};
