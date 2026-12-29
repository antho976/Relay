// What is laid on a surface by the world's metres (render/cover.c), and water (render/water.c): tiles, each with its copies half as
// large, and what is made of them at a place.

struct Lay { vec3 color; vec2 lean; float rough; float open; };

vec4[2] lay_point(uint i) { return vec4[2](vec4(unpacked(heap[i])), vec4(unpacked(heap[i + 1u]))); }

/// A tile at a place in turns of it, as coarse as `foot` turns.
Lay lay_at(uint tile, float u, float v, float foot) {
    uint level = min(to_uint(log2(max(foot * float(heap[tile + 2u]), 1.)) + 0.35), heap[tile] - 1u);
    uint at = heap[tile + 1u + level * 2u];
    uint n = heap[tile + 2u + level * 2u];
    // Its first row is its top.
    vec2 q = fract(vec2(u, 1. - v)) * float(n) - 0.5;
    vec2 i = floor(q);
    vec2 t = q - i;
    uvec2 a = uvec2(to_ivec2(i) + int(n)) % n;
    uvec2 b = uvec2(to_ivec2(i) + int(n) + 1) % n;
    vec4[2] p0 = lay_point(at + (a.y * n + a.x) * 2u);
    vec4[2] p1 = lay_point(at + (a.y * n + b.x) * 2u);
    vec4[2] p2 = lay_point(at + (b.y * n + a.x) * 2u);
    vec4[2] p3 = lay_point(at + (b.y * n + b.x) * 2u);
    vec4 w = vec4((1. - t.x) * (1. - t.y), t.x * (1. - t.y), (1. - t.x) * t.y, t.x * t.y) / 255.;
    vec4 x = p0[0] * w.x + p1[0] * w.y + p2[0] * w.z + p3[0] * w.w;
    vec4 y = p0[1] * w.x + p1[1] * w.y + p2[1] * w.z + p3[1] * w.w;
    return Lay(x.xyz * x.xyz, vec2(x.w, y.x) * 2. - 1.004, y.y, y.z);
}

// ------------------------------------------------------------------ noise

uint noise_mix(uint h0) {
    uint h = h0;
    h ^= h >> 15u;
    h *= 0x2c1b3c6du;
    h ^= h >> 12u;
    h *= 0x297a2d39u;
    return h ^ (h >> 15u);
}

float noise_end(uint h, vec3 p) {
    uint g = h & 15u;
    float a = mix(p.y, p.x, g < 8u);
    float b = mix(mix(p.z, p.x, g == 12u || g == 14u), p.y, g < 4u);
    return mix(-a, a, (g & 1u) == 0u) + mix(-b, b, (g & 2u) == 0u);
}

/// Smooth noise, about -1 to 1 (tex/noise.c).
float smooth_noise(vec3 p, uint seed) {
    vec3 i = floor(p);
    vec3 t = p - i;
    vec3 e = t * t * t * (t * (t * 6. - 15.) + 10.);
    uvec3 a = uvec3(to_ivec3(i));
    uvec3 by = uvec3(0x8da6b343u, 0xd8163841u, 0xcb1ab31fu);
    uvec2 x = uvec2(a.x, a.x + 1u) * by.x;
    uvec2 y = uvec2(a.y, a.y + 1u) * by.y;
    uvec2 z = uvec2(a.z, a.z + 1u) * by.z;
    uint s = seed * 0x9e3779b9u;
    float[2] plane = {};
    for (uint k = 0u; k < 2u; k++) {
        float d = float(k);
        float l = noise_end(noise_mix(x.x ^ y.x ^ z[k] ^ s), t - vec3(0., 0., d));
        float m = noise_end(noise_mix(x.y ^ y.x ^ z[k] ^ s), t - vec3(1., 0., d));
        float n = noise_end(noise_mix(x.x ^ y.y ^ z[k] ^ s), t - vec3(0., 1., d));
        float o = noise_end(noise_mix(x.y ^ y.y ^ z[k] ^ s), t - vec3(1., 1., d));
        float q = l + (m - l) * e.x;
        plane[k] = q + (n + (o - n) * e.x - q) * e.y;
    }
    return plane[0] + (plane[1] - plane[0]) * e.z;
}

float eased(float a, float b, float x) { float t = clamp((x - a) / (b - a), 0., 1.); return t * t * (3. - 2. * t); }

// ------------------------------------------------------------------ a cover

struct Lies { vec3 color; float rough; vec3 ns; };
struct Coat { vec3 color; float rough; float open; vec3 lean; };
/// How much larger the second reading of a tile is: it hides that the first repeats, and is what is seen from far.
const float LARGER = 7.3;
/// The least part of a tile the large reading of what grows tells apart.
const float SOFT = 1. / 64.;
/// How much of the large reading's relief there is where one look covers so many turns of the tile.
float afar(float foot) { return eased(1. / 700., 1. / 90., foot); }
/// How light the large reading is there, of its whole.
float light_of(vec3 c, vec3 mean) { return clamp((c.x + 2. * c.y + c.z) / max(mean.x + 2. * mean.y + mean.z, 0.04), 0.3, 2.2) - 1.; }
const uint COAT = 24u;
uint coat_of(uint cover, uint i) { return cover + 16u + i * COAT; }

/// One tile from the three sides it is laid from.
Coat coat_sides(uint at, vec3 p, vec3 w, float foot) {
    uint tile = heap[at];
    float k = 1. / f(at + 1u);
    vec3 mean = f3(at + 13u);
    float least = mix(0., SOFT, f(at + 18u) > 0.);
    Coat o = {};
    vec3 tone = vec3(0.);
    float wide = afar(foot * k);
    for (uint side = 0u; side < 3u; side++) {
        if (w[side] <= 0.) { continue; }
        uint a = mix(0u, 1u, side == 0u);
        uint b = mix(2u, 1u, side == 2u);
        float c = float(side);
        Lay near_ = lay_at(tile, p[a] * k + c * 0.31, p[b] * k + c * 0.31 * 1.7, foot * k);
        float s = 1. / LARGER;
        float off_ = c * 0.17 + 0.5;
        Lay far_ = lay_at(tile, p[a] * k * s + off_, p[b] * k * s + off_ * 1.7, max(foot * k * s, least));
        vec2 lean = (near_.lean + far_.lean * 0.8 * wide) * w[side];
        o.lean[a] += lean.x;
        o.lean[b] += lean.y;
        // The large one lightens and darkens the small one.
        o.color += near_.color * (1. + (0.18 + 0.37 * wide) * light_of(far_.color, mean)) * w[side];
        float much = f(at + 19u);
        if (much > 0.) {
            float q = 1. / (LARGER * LARGER);
            float r = c * 0.23 + 0.25;
            Lay whole = lay_at(tile, p[a] * k * q + r, p[b] * k * q + r * 1.7, foot * k * q);
            o.lean[a] += whole.lean.x * 0.9 * wide * much * w[side];
            o.lean[b] += whole.lean.y * 0.9 * wide * much * w[side];
            tone += clamp(whole.color / max(mean, vec3(0.01)), vec3(0.35), vec3(1.8)) * w[side];
        }
        o.rough += w[side] * near_.rough;
        o.open += w[side] * mix(near_.open, far_.open, 0.45 * wide);
    }
    if (f(at + 19u) > 0.) { o.color *= 1. + 0.6 * wide * f(at + 19u) * (tone - 1.); }
    return o;
}

/// The first tile along the mesh's own UVs; `t` and `b` are the ways they go.
Coat coat_along(uint at, vec2 uv, vec3 t, vec3 b, float foot) {
    float k = 1. / f(at + 1u);
    Lay near_ = lay_at(heap[at], uv.x * k, uv.y * k, foot * k);
    Lay far_ = lay_at(heap[at], uv.x * k / LARGER + 0.5, uv.y * k / LARGER + 0.3, foot * k / LARGER);
    return Coat(near_.color * (1. + 0.4 * light_of(far_.color, f3(at + 13u))), near_.rough, near_.open, t * near_.lean.x + b * near_.lean.y);
}

struct Own { bool ok; vec2 uv; vec3 t; vec3 b; };

/// How dry and how lush what grows is.
vec2 dryness(float age) { return vec2(eased(-0.02, 0.42, age), eased(0.05, 0.50, -age)); }

/// What grows, gone over to straw or to deep green.
vec3 aged(vec3 color, float much, float age) {
    if (much <= 0.) { return color; }
    vec2 d = dryness(age) * much;
    vec3 straw = mix(color, color.y * vec3(1.42, 1.12, 0.42), d.x);
    return mix(straw, straw * vec3(0.42, 0.66, 0.62), d.y * 0.75);
}

vec3 ringed(vec3 p, uint seed);
float streak(vec3 p, float a, float wide_, uint seed);
vec2 f2(uint i);
/// What lies at `p` facing `n`; `marks`: how worn and how dirty the mesh is there, how wet a land is and how much of a
/// path; `piece`: the number of its piece; `foot`: how many metres one look at it covers; `far`: only its colours on the whole, for light that comes by.
Lies lies_at(uint c, vec3 p, vec3 n, vec4 marks, float piece, float foot, bool far, Own own) {
    uint seed = heap[c];
    uint coats = heap[c + 1u];
    float wide_ = f(c + 3u);
    float a = smooth_noise(p / (wide_ * 0.9), seed + 1u);
    float b = smooth_noise(p / (wide_ * 4.1), seed + 2u);
    float d = smooth_noise(p / (wide_ * 17.), seed + 3u);
    vec3 w = n * n;
    w *= w;
    w /= w.x + w.y + w.z;
    w = mix(w, vec3(0.), lessThan(w, vec3(0.04)));
    w /= w.x + w.y + w.z;
    uint first = coat_of(c, 0u);
    Coat it = {};
    if (far) { it = Coat(f3(first + 13u), f(first + 16u), f(first + 17u), vec3(0.)); }
    else if (own.ok) { it = coat_along(first, own.uv, own.t, own.b, foot); }
    else { it = coat_sides(first, p, w, foot); }
    vec3 color = it.color;
    float rough = it.rough;
    vec3 lean = it.lean;
    float open_ = it.open;
    // Less of the sky's light gets down into a cleft than onto a ridge.
    color *= 0.30 + 0.82 * open_;
    // Where it is dry and where it is lush, in patches of ten metres and of a hundred.
    float dry = 0.;
    for (uint i = 0u; i < coats; i++) { dry = max(dry, f(coat_of(c, i) + 18u)); }
    float age = 0.;
    if (dry > 0.) { age = 0.45 * smooth_noise(p / (wide_ * 47.), seed + 4u) + 0.40 * d + 0.28 * b + 0.10 * a; }
    color = aged(color, f(first + 18u), age);
    // Beds, each its own shade, bent a little.
    float bands = f(c + 4u);
    if (bands > 0.) {
        float q = p.z / f(c + 5u) + a * 0.10 + b * 0.45;
        float l = smooth_noise(vec3(0.37, 0.61, q), seed + 11u) * 1.3 + smooth_noise(vec3(0.13, 0.7, q * 3.1), seed + 12u) * 0.8;
        float k = 1. + bands * clamp(l, -1., 1.) * 0.75;
        float warm = bands * smooth_noise(vec3(0.9, 0.2, q * 0.6), seed + 13u) * 0.35;
        color *= vec3(k * (1. + warm), k, k * (1. - warm));
    }
    float uneven = f(c + 7u);
    // Each stone of a building is of its own shade.
    float shade_ = mix(piece - 0.5, 0., marks.z + marks.w > 0.);
    color *= max(1. + uneven * (0.18 * a + 0.38 * b + 0.42 * d + 0.9 * shade_), 0.15);
    // What water left: long marks down what is steep, in some places and not in others.
    float streaks = f(c + 6u);
    if (streaks > 0.) {
        float steep = 1. - eased(0.30, 0.70, abs(n.z));
        if (steep > 0.) {
            float s = streak(p, a, wide_ * 0.55, seed + 21u) + 0.6 * streak(p, a, wide_ * 0.17, seed + 22u);
            float some = eased(-0.35, 0.35, b * 0.6 + d * 0.7 + 0.1);
            float dark = eased(0.05, 0.62, s) * some * steep * streaks;
            color = mix(color, color * min(f3(c + 12u) * 2.6, vec3(1.)), dark * 0.85);
            rough -= 0.15 * dark;
            float pale = eased(0.30, 0.75, streak(p, a, wide_ * 0.35, seed + 23u)) * eased(0.0, 0.5, d - b * 0.5) * steep * streaks;
            color = mix(color, min(color * 1.5 + 0.05, vec3(0.8)), pale * 0.45);
        }
    }
    color = mix(color, min(color * 1.55 + 0.02, vec3(0.85)), marks.x * f(c + 8u) * 0.7);
    color *= 1. - vec3(0.70, 0.76, 0.83) * marks.y * f(c + 9u);
    // What lies over it. A little of how it is broken near by counts for how it faces.
    float up = n.z * 0.6 + unit(n + lean * 0.5).z * 0.4;
    for (uint i = 1u; i < coats; i++) {
        uint k = coat_of(c, i);
        float ragged = f(k + 9u);
        vec2 ups = f2(k + 2u);
        float t = eased(min(ups.x, ups.y), max(ups.x, ups.y), up + ragged * (0.10 * a + 0.12 * b));
        if (ups.x > ups.y) { t = 1. - t; }
        t = min(t + f(k + 10u) * eased(0.25, 0.85, marks.y + 0.2 * a), 1.);
        if (heap[k + 4u] != 0u) {
            vec2 h = f2(k + 5u);
            float z = p.z + ragged * clamp(abs(h.y - h.x), 1., 30.) * 0.4 * (a * 0.5 + b);
            float s = eased(min(h.x, h.y), max(h.x, h.y) + 1e-3, z);
            t *= mix(s, 1. - s, h.x > h.y);
        }
        float share_ = f(k + 7u);
        if (share_ < 1.) {
            float patch_ = f(k + 8u);
            float q = smooth_noise(p / patch_, seed + 31u + i) + 0.5 * smooth_noise(p * (3.1 / patch_), seed + 41u + i)
                // Its edge is as ragged as what grows.
                + 0.42 * smooth_noise(p * (9.7 / patch_), seed + 51u + i) + 0.30 * smooth_noise(p * (29. / patch_), seed + 61u + i);
            float cut_ = (0.5 - share_) * 1.3;
            t *= eased(cut_ - 0.30, cut_ + 0.30, q);
        }
        for (uint j = 0u; j < 2u; j++) {
            // No gravel lies on a bank as steep as stones roll down.
            float much = f(k + 11u + j) * mix(1., eased(0.60, 0.80, up + 0.08 * b), j == 0u);
            float m = marks[2u + j];
            if (much > 0. && m > 0.) { t = max(t, much * eased(0.30, 0.62, m + 0.22 * a + 0.14 * b)); }
        }
        if (t <= 0.004) { continue; }
        // It fills what lies deep first.
        if (!far) { t = eased(0.30, 0.70, t + (0.5 - clamp((open_ - 0.55) / 0.45, 0., 1.)) * 0.55 * (1. - abs(2. * t - 1.))); }
        if (t <= 0.004) { continue; }
        Coat o = {};
        if (far) { o = Coat(f3(k + 13u), f(k + 16u), f(k + 17u), vec3(0.)); } else { o = coat_sides(k, p, w, foot); }
        o.color = aged(o.color, f(k + 18u), age);
        color = mix(color, o.color * (max(1. + uneven * (0.15 * a + 0.30 * b + 0.25 * d), 0.2) * (0.70 + 0.30 * o.open)), t);
        rough += (o.rough - rough) * t;
        lean = mix(lean, o.lean, t);
    }
    if (heap[c + 11u] != 0u) {
        float z = f(c + 10u);
        float k = 1. - eased(z, z + 1.6, p.z + 0.8 * a);
        color *= 1. - 0.5 * k;
        rough += (0.28 - rough) * 0.8 * k;
    }
    if (marks.z > 0.) {
        float k = eased(0.35, 0.95, marks.z + 0.15 * a);
        color *= 1. - 0.45 * k;
        rough += (0.30 - rough) * 0.75 * k;
    }
    float least = 0.12;
    float rain = f(c + 15u);
    if (rain > 0.) {
        // What faces the sky is wet through, and a wall down which it runs nearly so; what is rough drinks and darkens.
        float k = min(rain * 1.6, 1.) * eased(-0.55, 0.45, n.z + 0.25 * a);
        color *= 1. - 0.52 * k * clamp(rough, 0.2, 1.);
        rough += (0.24 - rough) * 0.70 * k;
        // The film on it lies smoother than what it is on.
        float level = eased(0.90, 0.985, n.z);
        lean *= 1. - (0.38 + 0.16 * level) * k;
        if (level > 0.) {
            // It stands in the joints first, then in the hollows, then wide.
            float pool = 0.80 * smooth_noise(p / 2.7, seed + 71u) + 0.35 * smooth_noise(p / 0.75, seed + 72u);
            float deep = 0.5 - clamp((open_ - 0.55) / 0.45, 0., 1.);
            float water = eased(0., 0.055, pool + 0.62 * deep + 0.5 * marks.y + 1.5 * (rain - 0.93)) * level;
            if (water > 0.) {
                color *= 1. - 0.45 * water;
                rough += (0.035 - rough) * water;
                lean = mix(lean, ringed(p, seed), water);
                least = 0.12 - 0.09 * water;
            }
        }
    }
    return Lies(clamp(color, vec3(0.002), vec3(0.92)), clamp(rough, least, 1.), mix(unit(n + lean), n, bvec3(far)));
}
/// The rings that drops make on water that stands, one in some squares, and the breath of air over it: which way its face leans there.
vec3 ringed(vec3 p, uint seed) {
    float cell = 0.31;
    vec2 at = floor(p.xy / cell);
    float turn = smooth_noise(vec3(at.x * 0.731, at.y * 0.617, 0.5), seed + 73u) * 19.7;
    float age = fract(turn);
    vec3 q = vec3(at.x * 0.731, at.y * 0.617, 0.5 + 0.377 * floor(turn));
    vec2 own = vec2(fract(smooth_noise(q + vec3(3.1, -3.1, 0.), seed + 73u) * 19.7), fract(smooth_noise(q + vec3(7.7, -7.7, 0.), seed + 73u) * 19.7));
    vec2 d = p.xy - (at + 0.22 + 0.56 * own) * cell;
    float r = max(length(d), 1e-4);
    float off = (r - age * 0.055) / 0.0075;
    bool there = fract(smooth_noise(q + vec3(5.3, -5.3, 0.), seed + 73u) * 19.7) < 0.45;
    float high = mix(0., 0.30 * (1. - age) * exp(-off * off * 0.5) * sin(off * 2.2), there);
    vec3 w = vec3(p.x / 0.19, p.y / 0.13, 0.4);
    return vec3(d / r * high + 0.022 * vec2(smooth_noise(w, seed + 74u), smooth_noise(w + vec3(9.7, 0., 0.), seed + 74u)), 0.);
}
vec2 f2(uint i) { return vec2(f(i), f(i + 1u)); }
float streak(vec3 p, float a, float wide_, uint seed) { return smooth_noise(vec3(p.x / wide_ + a * 0.25, p.y / wide_, p.z / (wide_ * 16.)), seed); }

// ------------------------------------------------------------------ water

/// How much of a fall is there, `marks` saying how much of it there should be.
float fall_there(uint w, vec2 uv, vec3 marks, float foot) {
    float k = 1. / f(w + 6u);
    float a = lay_at(heap[w + 2u], uv.x * k, uv.y * k, foot * k).open;
    // What is thick there stays to the end; what is thin goes first. No two breadths of it are alike.
    float some = lay_at(heap[w + 2u], uv.x * k * 0.23 + 0.41, uv.y * k * 0.11 + 0.67, foot * k * 0.23).open;
    return eased(0., 0.55, a * 1.75 + marks.x * 0.80 * min(f(w + 4u), 1.5) - 1.94 + 0.62 * some);
}

struct Top { vec2 lean; float white; vec3 color; float rough; };
/// White on what is under it: clear water, or as much of a film of it as `film` says, which darkens what it wets and shines.
Top top_laid(vec2 lean, float white, vec3 color, float film) {
    float all_ = white + (1. - white) * 0.78 * film;
    float part_ = white / max(all_, 1e-3);
    return Top(lean, all_, color * part_ + 0.012 * (1. - part_), 0.06 + 0.44 * part_);
}
Top water_top(uint at, vec2 uv, vec3 marks, float foot) {
    // How small a water it is: a brook has no waves as long as a river's. Past a half it is a film over a step.
    float small = min(marks.y * 2., 1.);
    float film = max(marks.y * 2. - 1., 0.);
    float k = 1. / f(at + 5u);
    float w = 1. / f(at + 6u);
    float ripple = f(at + 3u);
    uint white_ = heap[at + 2u];
    if (heap[at] != 0u) {
        Lay t = lay_at(white_, uv.x * w, uv.y * w, foot * w);
        return Top(t.lean * ripple, 1., t.color, 0.5);
    }
    k *= 1. + 1.6 * small;
    w *= 1. + 0.9 * small;
    float fast = marks.z;
    // Three trains of them, one across the others; long along the way it flows where it is fast.
    float long_ = 1. / (1.15 + 0.7 * fast);
    Lay a = lay_at(heap[at + 1u], uv.x * k, uv.y * k * long_, foot * k);
    Lay b = lay_at(heap[at + 1u], uv.y * k * 2.3 * long_ + 0.37, uv.x * k * 2.3 + 0.61, foot * k * 2.3);
    Lay c = lay_at(heap[at + 1u], uv.x * k * 5.7 + 0.13, uv.y * k * 5.7 * long_ + 0.29, foot * k * 5.7);
    vec2 lean = (a.lean + 0.45 * b.lean.yx + 0.40 * c.lean) * (ripple * (0.14 + 0.95 * fast));
    float near_ = lay_at(white_, uv.x * w, uv.y * w * long_, foot * w).color.x;
    float fine = lay_at(white_, uv.x * w * 2.7 + 0.2, uv.y * w * 2.7 * long_ + 0.7, foot * w * 2.7).color.x;
    // Only where it breaks: lines of it drawn out down a calm river were scratches on it.
    float much = min(marks.x * f(at + 4u), 1.);
    // Little of it is a net of threads, all of it is white.
    float white = eased(0., 0.20, (near_ * 0.6 + fine * 0.4) * 0.95 + much * 0.98 - 0.90) * eased(0.02, 0.2, much);
    vec3 foam = vec3(0.84, 0.88, 0.90);
    // Where it falls it is drawn out into threads, dark water between them.
    float falls = eased(0.55, 0.95, fast);
    if (falls <= 0.) { return top_laid(lean, white, foam, film); }
    float thick = lay_at(white_, uv.x * w * 0.8 + 0.13, uv.y * w * 0.8 * 0.11 + 0.13 * 1.7, foot * w * 0.8).color.x * 0.6 + lay_at(white_, uv.x * w * 2.3 + 0.57, uv.y * w * 2.3 * 0.11 + 0.57 * 1.7, foot * w * 2.3).color.x * 0.4;
    float drawn = eased(0.02, 0.42, thick * 1.1 + much * 0.62 - 0.62);
    float q = 0.50 + 0.50 * eased(0.15, 0.75, thick);
    return top_laid(lean, white + (drawn - white) * falls, foam * (1. + (pow(vec3(q), vec3(1.25, 1.05, 0.95)) - 1.) * falls), film);
}
