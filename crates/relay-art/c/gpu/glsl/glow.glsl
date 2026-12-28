// Light that hangs in the air by itself, in shapes (src/fx/glow.rs): strokes and sparks, balls with something going on in
// them, and glowing mist. What a ray finds of it is worked out, not sampled. A path that aimed for it counts what lies on
// its way from the boxes that light was put in (`Cast`), so that the two share it.

// In `heap` at `S.glows`: the box of all (lo 3, how many lines; hi 3, at how many moments), where its lines, the tree
// over them and that one's order lie, then how many balls, mists and casts there are and where.
uint glow_word(uint i) { return heap[S.glows + i]; }

struct Glowing { vec3 light; float lets; };

/// What the air lets through is asked for at a few places of a way, once.
float[9] glow_dims = {};
vec2 glow_span = {};
float glow_seen(float x) {
    if (!(AIRY && has(HAZE))) { return 1.; }
    float q = clamp((x - glow_span.x) / max(glow_span.y - glow_span.x, 1e-9) * 8., 0., 7.999);
    uint i = to_uint(q);
    return glow_dims[i] + (glow_dims[i + 1u] - glow_dims[i]) * (q - float(i));
}

/// What heat looks like: the outer colour, dark, then the middle one, then the core's, brighter than a screen.
vec3 heat_of(uint ramp, float h0) {
    float h = clamp(h0, 0., 2.5);
    vec3 low = f3(ramp + 6u) * (h * 0.9);
    vec3 c = low + (f3(ramp + 3u) * (0.35 + h * 1.35) - low) * (eased(0.05, 0.5, h) * min(h * 2., 1.));
    return c + (f3(ramp) * (3.2 * h * h) - c) * eased(0.55, 1.05, h);
}

// ------------------------------------------------------------------ strokes

struct Stroke { vec3 a; float ra; vec3 b; float rb; vec3 ca; bool spark; vec3 cb; float hides; };
const uint STROKE = 16u;
const float STROKE_REACH = 2.7;
const float ROOT_PI = 1.7724539;

Stroke stroke_of(uint i) {
    uint k = glow_word(8u) + i * STROKE;
    return Stroke(f3(k), f(k + 3u), f3(k + 4u), f(k + 7u), f3(k + 8u), heap[k + 11u] != 0u, f3(k + 12u), f(k + 15u));
}

/// The error function (Abramowitz and Stegun 7.1.27).
float erf(float x) {
    float a = min(abs(x), 4.);
    float d = 1. + a * (0.278393 + a * (0.230389 + a * (0.000972 + a * 0.078108)));
    d *= d;
    return mix(1., -1., x < 0.) * (1. - 1. / (d * d));
}

/// What a ray sees of a line, and how far off that is.
/// How much of what is behind the last one looked at it hides.
float stroke_hides = {};
vec4 stroke_seen(Stroke l, vec3 o, vec3 d, float far) {
    vec3 va = l.a - o;
    vec3 vb = l.b - o;
    float za = dot(va, d);
    float zb = dot(vb, d);
    vec3 pa = va - d * za;
    vec3 e = vb - va - d * (zb - za);
    float l2 = dot(e, e);
    float x = 0.5;
    if (l2 > 1e-18) { x = -dot(pa, e) / l2; }
    float xc = clamp(x, 0., 1.);
    float z = za + (zb - za) * xc;
    float wide_ = l.ra + (l.rb - l.ra) * xc;
    if (z <= 0. || z > far + wide_) { return vec4(0.); }
    vec3 q = pa + e * x;
    float side = dot(q, q);
    if (side > wide_ * wide_ * STROKE_REACH * STROKE_REACH) { return vec4(0.); }
    float long_ = sqrt(l2);
    float k = {};
    if (l.spark && long_ < wide_ * 0.05) {
        vec3 m = pa + e * 0.5;
        k = exp(-dot(m, m) / (wide_ * wide_));
    } else {
        float y = x * long_;
        // A spark drawn out is as much fainter as it is longer; a line seen from its end is brighter.
        if (l.spark) { k = wide_ * ROOT_PI / long_; } else {
            float real = sqrt(l2 + (zb - za) * (zb - za));
            k = real / max(long_, real * 0.4);
        }
        k *= 0.5 * (erf(y / wide_) - erf((y - long_) / wide_)) * exp(-side / (wide_ * wide_));
    }
    // Soft where it goes into something, and right before the eye.
    k *= eased(-wide_, wide_, far - z) * eased(0., 6. * wide_, z);
    if (!(k > 1e-5)) { return vec4(0.); }
    stroke_hides = min(l.hides * k, 1.);
    return vec4((l.ca + (l.cb - l.ca) * xc) * k, z);
}

// ------------------------------------------------------------------ what balls are painted with

/// Noise that moves (src/fx/noise.rs), as it is in this picture: where its slopes lie, and its seed.
vec3 fx_slope(uvec2 n, ivec3 i) {
    uvec3 q = uvec3(i & ivec3(15));
    uint h = (q.x * 0x9e3779b1u) ^ (q.y * 0x85ebca77u) ^ (q.z * 0xc2b2ae3du) ^ n.y;
    h = (h ^ (h >> 15u)) * 0x2c1b3c6du;
    return f3(n.x + (((h ^ (h >> 13u)) >> 7u) & 255u) * 3u);
}
float fx_noise(uvec2 n, vec3 at) {
    vec3 base = floor(at);
    vec3 x = at - base;
    ivec3 i = to_ivec3(base);
    vec3 w = x * x * x * (x * (x * 6. - 15.) + 10.);
    float[2] face = {};
    for (uint z = 0u; z < 2u; z++) {
        float[2] row = {};
        for (uint y = 0u; y < 2u; y++) {
            ivec3 c = ivec3(0, int(y), int(z));
            float a = dot(fx_slope(n, i + c), x - vec3(c));
            float b = dot(fx_slope(n, i + c + ivec3(1, 0, 0)), x - vec3(c) - vec3(1., 0., 0.));
            row[y] = a + (b - a) * w.x;
        }
        face[z] = row[0] + (row[1] - row[0]) * w.y;
    }
    return (face[0] + (face[1] - face[0]) * w.z) * 1.6;
}
float fx_cloudy(uvec2 n, vec3 at, uint times) {
    float sum = 0.;
    float k = 1.;
    vec3 q = at;
    for (uint i = 0u; i < times; i++) {
        sum += fx_noise(n, q) * k;
        k *= 0.5;
        q = q * 2. + vec3(3.7, 9.1, 1.3);
    }
    return sum;
}

/// Where a way out from a middle lies on a square folded round a ball, `n` places a side.
vec2 fx_place(uint n, vec3 d) {
    float k = 1. / max(abs(d.x) + abs(d.y) + abs(d.z), 1e-12);
    vec2 q = d.xy * k;
    if (d.z < 0.) { q = (1. - abs(q.yx)) * mix(vec2(1.), vec2(-1.), lessThan(q, vec2(0.))); }
    float m = float(n - 1u);
    return clamp((q + 1.) * 0.5 * m, vec2(0.), vec2(m - 1e-3));
}
vec4 f4_at(uint i);
/// Something worked out once for every way out from a middle, on a square folded round a ball: where it lies, and its side.
vec4 fx_skin(uvec2 skin, vec3 d) {
    vec2 q = fx_place(skin.y, d);
    uvec2 i = to_uvec2(q);
    vec2 x = q - vec2(i);
    uint a = skin.x + (i.x + skin.y * i.y) * 4u;
    uint b = a + skin.y * 4u;
    vec4 p0 = f4_at(a) + (f4_at(a + 4u) - f4_at(a)) * x.x;
    vec4 p1 = f4_at(b) + (f4_at(b + 4u) - f4_at(b)) * x.x;
    return p0 + (p1 - p0) * x.y;
}
vec4 f4_at(uint i) { return vec4(f(i), f(i + 1u), f(i + 2u), f(i + 3u)); }
uvec2 u2_at(uint i) { return uvec2(heap[i], heap[i + 1u]); }

/// How a ray goes by a ball, measured from its middle in its own radius.
struct By { vec3 o; vec3 d; float near; float off; float far; };
float by_shows(By q, float x, float soft) { if (x <= 0.) { return 0.; } return eased(0., soft, q.far - x); }

// A ball: its middle (3), its radius, how far it goes while the lens is open (3), how far out of it there is anything (in
// its radius), which kind it is, how wide a pixel is on it, how wild it is, how far it has boiled up, its rims, what all of
// it is times, then its colours (9), its skins (2 each, three) and its noises (2 each, two); of an orb, how often its
// tongues have gone up and how high they get.
const uint BALL_WORDS = 40u;
const uint[4] ORB_SKIN = uint[4](0u, 1u, 2u, 0u);
const float[3] ORB_SIZE = float[3](0.97, 0.8, 0.58);
const float[4] ORB_MUCH = float[4](0.9, 0.7, 0.7, 0.35);
const float ORB_FROM = 0.93;
const float ORB_TALL = 0.66;
const uint ORB_LOOKS = 20u;

/// How much of an orb's tongues there is at a place, and how far up them that is.
vec2 orb_tongues(uvec2 slow, uvec2 fast, vec3 q, float rise, float climbs, float licks) {
    float r = length(q);
    float h = r - ORB_FROM;
    if (h <= 0.) { return vec2(0.); }
    vec3 d = q / r;
    float s_ = sin(-1.5 * h);
    float c_ = cos(-1.5 * h);
    float sn = sin(0.5 * h);
    float cs = cos(0.5 * h);
    vec3 e = vec3(d.x * c_ - d.y * s_, d.x * s_ + d.y * c_, d.z);
    e = vec3(e.x, e.y * cs - e.z * sn, e.y * sn + e.z * cs - 0.55 * h);
    float lump = fx_noise(slow, e * 1.7 + vec3(2., 5., -rise));
    float tall = (0.004 + ORB_TALL * pow(eased(-0.18, 0.85, lump + 0.28 * d.z), 1.4)) * licks;
    float x = h / max(tall, 1e-4);
    if (x >= 1.45) { return vec2(0.); }
    vec3 p = q * 2.3 + vec3(1., 2., 3. - rise);
    e += vec3(fx_noise(slow, p), fx_noise(slow, p.yzx + vec3(5.31, 1.7, 8.23)), fx_noise(slow, p.zxy + vec3(2.77, 11.13, 6.41))) * (0.42 * h);
    float sum = 0.;
    float all_ = 0.;
    for (uint i = 0u; i < 2u; i++) {
        float s2 = 3.3 + 3.5 * float(i);
        float c = fract(climbs + 0.5 * float(i));
        float w = eased(0., 1., 1. - abs(2. * c - 1.));
        sum += w * (1. - abs(fx_noise(fast, e * (4.4 + h * 1.1 - c * 0.9) + vec3(s2, 0., 0.)) * 1.15 + 0.42 * fx_noise(fast, e * (9.5 + h * 2. - c * 1.6) + vec3(0., s2, 0.))));
        all_ += w;
    }
    float from_ = 0.4 + 0.52 * x;
    return vec2(eased(from_, from_ + 0.26, sum / all_) * (1. - eased(0.8, 1.45, x)), x);
}

/// A burning ball (src/fx/orb.rs): what it shows a ray, and how much of what is behind it it hides.
vec4 paint_orb(uint b, By q) {
    float px = f(b + 9u);
    float wild = f(b + 10u);
    float rise = f(b + 11u);
    uint ramp = b + 14u;
    uvec2 slow = u2_at(b + 29u);
    uvec2 fast = u2_at(b + 31u);
    float climbs = f(b + 33u);
    float licks = f(b + 34u);
    vec3 o = vec3(0.);
    float deep = sqrt(max(1. - q.off * q.off, 0.));
    float hides = 0.;
    // From the nearest to the farthest: what burns in front covers what is behind, so that dark stays dark.
    for (uint j = 0u; j < 4u; j++) {
        uint k = ORB_SKIN[j];
        bool back = j >= 3u;
        float size = ORB_SIZE[k];
        float h2 = size * size - q.off * q.off;
        if (h2 <= 0.) { continue; }
        float x = q.near + mix(-sqrt(h2), sqrt(h2), back);
        float shows = by_shows(q, x, 0.05);
        float on = shows * ORB_MUCH[j] * (1. - hides);
        if (on <= 0.) { continue; }
        // The clouds of it, the gaps in it, and the threads on it.
        vec4 c = fx_skin(u2_at(b + 23u + k * 2u), (q.o + q.d * x) / size);
        float base = eased(-0.35, 1.05, c.x * 1.25 + 0.35 * deep - 0.3);
        float h = (0.03 + 0.3 * base + c.z * (0.2 + 0.62 * base)) * (1. - 0.85 * c.y);
        o += heat_of(ramp, h) * on;
        hides = 1. - (1. - hides) * (1. - shows * mix(0.75, 0.3, back) * eased(0.05, 0.5, h) * (1. - 0.7 * pow(deep, 6.)));
    }
    vec3 by_ = q.o + q.d * q.near;
    // What is white hot in its middle, ragged, through what is before it.
    if (q.off < 0.95 && q.near > 0.) {
        float rag = q.off * (1. + 0.45 * fx_noise(fast, by_ * 5. + vec3(0., 2., 0.)) + 0.3 * fx_noise(slow, by_ * 3.));
        float k = by_shows(q, q.near, 0.3) * (1. - 0.6 * hides);
        o += f3(ramp) * (k * (5. * exp(-(rag / 0.17) * (rag / 0.17)) + 0.6 * exp(-(rag / 0.33) * (rag / 0.33))));
        o += f3(ramp + 3u) * (k * 0.8 * exp(-(q.off / 0.45) * (q.off / 0.45)));
    }
    if (q.near > 0. && q.far > q.near && abs(q.off - 1.) < 0.3) {
        vec3 at = by_ / q.off;
        float shows = by_shows(q, q.near, 0.1);
        // Its skin seen along, here and there brighter.
        float lit_ = eased(-0.45, 0.6, fx_noise(slow, at * 2.1 + vec3(2., rise, 0.)) + 0.4 * fx_noise(fast, at * 5.5));
        float rim = 0.955 + 0.015 * fx_noise(slow, at * 1.4 + vec3(0., 0., -rise));
        float y = (q.off - rim) / max(0.018, px * 0.8);
        float k = mix(exp(-y * y), exp(-(rim - q.off) / 0.06), q.off < rim);
        o += heat_of(ramp, 0.5) * (k * (0.1 + 0.75 * lit_) * shows);
        // Hoops that came off it, ragged and not whole.
        for (uint i = 1u; i < heap[b + 12u]; i++) {
            float j = float(i);
            float s_ = j * 4.7;
            float line_ = 0.985 + 0.032 * j;
            if (abs(q.off - line_) > (0.03 + 0.09 * j) * max(wild, 1.)) { continue; }
            float rough = fx_noise(slow, at * (1.1 + 0.2 * j) + vec3(s_, 0., -rise)) * (0.012 + 0.05 * j) + fx_noise(fast, at * 5. + vec3(s_, rise, 0.)) * (0.006 + 0.012 * j) + fx_noise(fast, at * 13. + vec3(0., s_, 0.)) * 0.005 * (1. + j);
            line_ += rough * min(wild, 1.4);
            float wide_ = max(0.005, px * 0.6);
            float z = (q.off - line_) / wide_;
            float on = eased(-0.05, 0.4, fx_noise(slow, at * 1.4 + vec3(s_ + 2., 0., rise))) * (0.6 + 0.4 * fx_noise(fast, at * 9.));
            o += heat_of(ramp, 0.6) * (exp(-z * z) * 0.005 / wide_ * on * shows / (1. + 0.5 * j));
        }
    }
    // Its tongues, all through the air it has them in.
    float reach = min(ORB_FROM + ORB_TALL * 1.45 * licks, 2.15);
    float r2 = reach * reach - q.off * q.off;
    if (licks > 0.01 && r2 > 0.) {
        float from_ = max(q.near - sqrt(r2), 0.);
        float in_ = ORB_FROM * ORB_FROM - q.off * q.off;
        float to_ = min(q.near + mix(sqrt(r2), -sqrt(max(in_, 0.)), in_ > 0.), q.far);
        float go = (to_ - from_) / float(ORB_LOOKS);
        vec3 sum = vec3(0.);
        float lets = 1.;
        for (uint i = 0u; i < ORB_LOOKS && go > 0.; i++) {
            float x = from_ + (float(i) + 0.5) * go;
            vec2 t = orb_tongues(slow, fast, q.o + q.d * x, rise, climbs, licks);
            if (t.x <= 0.) { continue; }
            // Looked at from above there is little of one.
            float k = t.x * go * (1. - 0.8 * deep * deep) * by_shows(q, x, 0.1);
            float up = 1. - t.y / 1.5;
            sum += heat_of(ramp, 0.3 + 0.42 * up * up) * (k * lets * 3.4);
            lets *= exp(-3.2 * k);
        }
        o = o * lets + sum;
        hides = 1. - (1. - hides) * lets;
    }
    // What the air round it catches, uneven as smoke is.
    if (q.off > 0.9 && q.near > 0. && q.off < 2.2) {
        float c = fx_cloudy(slow, by_ * 2. + vec3(0., 7., -rise * 2.), 3u);
        float k = exp(-max(q.off - 0.95, 0.) / 0.36) * (1. - eased(1.6, 2.2, q.off)) * eased(0.9, 1., q.off);
        o += f3(ramp + 6u) * (k * (0.12 + 0.32 * eased(-0.2, 0.9, c)) * by_shows(q, q.near, 0.6) * (1. - hides));
    }
    return vec4(o * f(b + 13u), min(hides, 0.95));
}

/// How far off the wall between two cells of a shield is, in the size of a cell, and how much this one lights up by itself.
vec2 shield_cell(uint b, vec3 q) {
    uint near = heap[b + 33u];
    uint n = heap[b + 34u];
    uint cells = heap[b + 35u];
    uvec2 at = to_uvec2(fx_place(n, q));
    float best = -2.;
    float next_ = -2.;
    uint who = 0u;
    for (uint k = 0u; k < 4u; k++) {
        uint a = near + (at.x + (k & 1u) + n * (at.y + (k >> 1u))) * 3u;
        for (uint j = 0u; j < 3u; j++) {
            uint i = heap[a + j];
            float c = dot(q, f3(cells + i * 4u));
            if (c > best) { next_ = best; best = c; who = i; } else if (c > next_ && i != who) { next_ = c; }
        }
    }
    // One angle less the other, by what they are to each other: a shader's own acos is not fine enough for so little.
    float u = clamp(next_, -1., 1.);
    float v = clamp(best, -1., 1.);
    float su = sqrt(1. - u * u);
    float sv = sqrt(1. - v * v);
    return vec2(atan(su * v - u * sv, u * v + su * sv) * float(heap[b + 12u]) * 0.9, f(cells + who * 4u + 3u));
}

/// A ball of cells round a place (src/fx/ring.rs, `shield`): all but clear where one looks straight through it, there at its
/// rim and where it is struck.
vec4 paint_shield(uint b, By q) {
    uint ramp = b + 14u;
    vec3 o = vec3(0.);
    float h2 = 1. - q.off * q.off;
    if (h2 > 0.) {
        float c_ = sqrt(h2);
        float rim = (1. - c_) * (1. - c_) * (1. - c_);
        for (uint back = 0u; back < 2u; back++) {
            float x = q.near + mix(-c_, c_, back == 1u);
            // It thins out before what it goes into, so that it ends nowhere in a line.
            float on = by_shows(q, x, 0.004) * mix(1., 0.4, back == 1u);
            if (on <= 0.) { continue; }
            float deep = mix(4., q.far - x, q.far < 1e20);
            float ends_ = 0.2 + 0.8 * eased(0., 0.16, deep);
            // The line between two cells, a cloud, a cell that lights up, and what has struck it.
            vec3 p_ = q.o + q.d * x;
            vec4 on_it = fx_skin(u2_at(b + 23u), p_);
            float line_ = 0.;
            float cell = 0.;
            if (heap[b + 12u] > 0u) {
                vec2 e = shield_cell(b, p_);
                float thin = f(b + 10u);
                float y = e.x / thin;
                float z = e.x / 0.2;
                line_ = exp(-y * y) * 0.05 / thin + 0.2 * exp(-z * z);
                cell = e.y;
            }
            float c = eased(-0.7, 0.9, on_it.x);
            float flow = eased(0.05, 0.6, on_it.z);
            float struck = on_it.w;
            // How much of its pattern is seen here.
            float clear_ = eased(0.08, 0.34, 1. - c_) * mix(0.3 + 0.7 * eased(0.95, 1.7, deep), 1., back == 1u);
            float hit = on_it.y * (0.06 + 0.94 * clear_);
            float show = min(eased(0.35, 0.95, 1. - c_) * (0.3 + 0.7 * c) + struck * struck * clear_ * (0.3 + 0.7 * c), 1.2) * ends_;
            float stream = eased(0.16, 0.75, 1. - c_) * flow * (0.25 + 0.75 * c) * ends_;
            float along = min(1. / max(c_, 0.22), 2.5);
            o += f3(ramp + 6u) * (on * stream * 0.30);
            o += f3(ramp + 3u) * (on * (0.002 + 0.07 * stream + (0.03 + 0.1 * cell) * show * (0.3 + c)) * along);
            o += heat_of(ramp, 0.55) * (on * line_ * show * (0.55 + 0.7 * rim + 0.35 * cell));
            o += heat_of(ramp, 0.5) * (on * rim * ends_ * (0.2 + 0.75 * c * c));
            o += heat_of(ramp, 0.8) * (on * hit * (0.2 + 1.3 * line_));
            // Where it goes into what stands there it is brighter, in shreds.
            if (deep < 3.) {
                float y = deep / 0.016;
                float z = deep / 0.07;
                o += heat_of(ramp, 0.7) * (mix(1., 0.4, back == 1u) * (1.3 * exp(-y * y) * c * c + 0.26 * exp(-z * z) * (0.2 + c * flow)));
            }
        }
        // Its edge, there more and there less.
        if (q.near > 0. && q.far > q.near && q.off > 0.9) {
            float wide_ = max(0.0035, f(b + 9u) * 0.6);
            float y = (q.off - 0.998) / wide_;
            float c = eased(-0.6, 0.7, fx_skin(u2_at(b + 23u), q.o + q.d * q.near).x);
            o += heat_of(ramp, 0.75) * (0.8 * c * c * exp(-y * y) * 0.0035 / wide_);
        }
    }
    if (q.near > 0. && q.far > q.near && abs(q.off - 1.) < 0.1) { o += f3(ramp + 3u) * (0.12 * exp(-abs(q.off - 0.998) / 0.02)); }
    return vec4(o * f(b + 13u), 0.);
}

// A flame, or smoke off one (src/fx/flame.rs), in its own height from its foot. The ball's word 9 is where it lies: its box
// (lo 3, how wide a place in it, none when it is worked out; hi 3, how much a metre of it is), its middle (3) and how far
// round it goes, places each way (3) and where they lie, its blue (3) and how much of that, how wide it is, its axis (33 times 3).
vec3 fire_axis(uint k, float v) {
    float x = clamp(v * 16., 0., 31.999);
    uint i = to_uint(x);
    uint at = k + 21u + i * 3u;
    vec3 a = f3(at);
    return a + (f3(at + 3u) - a) * (x - float(i));
}
/// How deep in it a place is, how far up, and how much of a thread of fire there is; of smoke how thick it is.
vec3 fire_box(uint k, vec3 p) {
    uvec3 n = uvec3(heap[k + 12u], heap[k + 13u], heap[k + 14u]);
    vec3 q = (p - f3(k)) / f(k + 3u) - 0.5;
    if (any(not((greaterThanEqual(q, vec3(0.))))) || any(not((lessThan(q, vec3(n) - 1.))))) { return vec3(-1., 1., 0.); }
    uvec3 a = to_uvec3(q);
    vec3 t_ = q - vec3(a);
    uint at = heap[k + 15u] + (a.x + n.x * (a.y + n.y * a.z)) * 3u;
    uint on = n.x * 3u;
    uint up = on * n.y;
    vec3 r0 = mix(mix(f3(at), f3(at + 3u), t_.x), mix(f3(at + on), f3(at + on + 3u), t_.x), t_.y);
    vec3 r1 = mix(mix(f3(at + up), f3(at + up + 3u), t_.x), mix(f3(at + up + on), f3(at + up + on + 3u), t_.x), t_.y);
    return mix(r0, r1, t_.z);
}
/// What a place of one that is worked out gives, and how much it hides.
vec4 fire_burns(uint ramp, vec3 blue, vec3 deep) {
    float d = deep.x;
    float u = deep.y;
    if (d <= -0.6) { return vec4(0.); }
    float up = 1. - eased(0.42, 1., u);
    float foot = 1. - eased(0.02, 0.4, u);
    float s_ = max(1. - d, 0.);
    float in_ = max(1. - s_ * s_, 0.);
    float k = in_ * sqrt(in_) * eased(0.1, 0.46, u + 0.26 * s_ * s_ - 0.02) * (0.16 + 0.84 * up);
    vec3 o = heat_of(ramp, 0.3 + 0.62 * sqrt(in_) * (0.12 + 0.88 * up)) * (k * 1.25);
    float hides = 0.55 * k + 0.12 * in_ * foot;
    float v = min(d, 0.) / 0.22;
    float e = (d - 0.1) / 0.13;
    float veil = exp(-v * v) * (1. - eased(0.7, 1., u)) * eased(-0.05, 0.12, u) * 0.05;
    float edge = exp(-e * e) * foot * eased(-0.04, 0.03, u) + 0.35 * eased(0., 0.5, d) * (1. - eased(0.03, 0.2, u));
    return vec4(o + f3(ramp + 6u) * veil + blue * (edge * 0.85), hides);
}
/// How much of a sheet at `at`, `w` thick, there is between two depths.
float fire_over(float a, float b, float at, float w) {
    float x = (a - at) / w;
    float y = (b - at) / w;
    float m = 0.5 * (x + y);
    if (abs(y - x) < 0.05) { return exp(-m * m); }
    return 0.886227 * (erf(y) - erf(x)) / (y - x);
}
/// What a stretch of a torn one looks like, from one depth to the next, and how much of it there is to a metre.
vec4 fire_soot(uint ramp, float before, vec3 deep) {
    float d = deep.x;
    if (max(d, before) <= -0.05) { return vec4(0.); }
    float mid = 0.5 * (d + before);
    float sheet = fire_over(before, d, 0.1, 0.06);
    float inner = fire_over(before, d, 0.27, 0.11);
    float full = eased(0., 0.3, mid);
    float heart = eased(0.22, 0.55, mid);
    float close = deep.z * deep.z;
    float low = 1. - eased(0.2, 0.95, deep.y);
    float foot = eased(-0.04, 0.2, deep.y);
    float much = (5. * sheet * (0.45 + 0.55 * close) + 9. * inner * close + full * (0.3 + 6. * close * close) + 80. * heart * low) * (0.3 + 0.7 * low) * foot;
    float hot = 0.03 + (0.4 + 0.6 * foot) * (0.16 * full + 0.42 * close * full + 0.2 * heart) * (0.35 + 0.65 * low) + 0.42 * heart * low * foot * (0.35 + 0.65 * close);
    vec3 c = mix(0.75 * f3(ramp + 6u), 2.1 * f3(ramp + 3u), eased(0.05, 0.4, hot));
    return vec4(mix(c, 6. * f3(ramp), eased(0.5, 1.12, hot)), much);
}
vec4 paint_flame(uint b, By q) {
    uint k = heap[b + 9u];
    vec3 o = q.o * f(k + 11u) + f3(k + 8u);
    float far = q.far * f(k + 11u);
    vec2 s_ = boxed(f3(k), f3(k + 4u), o, q.d, far);
    if (s_.y <= s_.x) { return vec4(0.); }
    bool torn = heap[k + 12u] != 0u;
    vec3 blue = f3(k + 16u) * f(k + 19u);
    float r_ = f(k + 20u);
    float steps = ceil(mix(clamp((s_.y - s_.x) / (r_ * 0.05), 8., 90.), clamp((s_.y - s_.x) / (f(k + 3u) * 0.6), 8., 220.), torn));
    float go = (s_.y - s_.x) / steps;
    vec3 sum = vec3(0.);
    float lets = 1.;
    float was = -1.;
    for (uint i = 0u; i < to_uint(steps); i++) {
        float x = s_.x + (float(i) + 0.5) * go;
        vec3 p_ = o + q.d * x;
        // Soft against what it touches.
        float much = go * f(k + 7u) * eased(0., 0.05, far - x);
        if (torn) {
            vec3 at = fire_box(k, p_);
            vec4 c = fire_soot(b + 14u, was, at);
            was = at.x;
            float kept = exp(-c.w * much);
            float e = (at.x - 0.1) / 0.13;
            float foot = exp(-e * e) * (1. - eased(0.02, 0.4, at.y)) * eased(-0.04, 0.03, at.y) * 0.85;
            sum += lets * (c.xyz * (r_ * (1. - kept)) + blue * (foot * go * eased(0., 0.05, far - x)));
            lets *= kept;
            if (lets < 0.01) { break; }
            continue;
        }
        if (p_.z < 0.) { continue; }
        float up = p_.z - fire_axis(k, p_.z).z;
        if (up > 1.) { continue; }
        float u = clamp(up, 0., 1.);
        float wide_ = sqrt(min(u + 0.012, 1.)) * (1. - u) * 2.598;
        vec3 deep = vec3(1. - length(p_.xy - fire_axis(k, up).xy) / max(r_ * wide_, r_ * 0.02), up, 0.);
        vec4 c = fire_burns(b + 14u, blue, deep);
        sum += c.xyz * (much * lets);
        lets *= exp(-c.w * go * f(k + 7u) * 0.4);
        if (lets < 0.02) { break; }
    }
    return vec4(sum * f(b + 13u), 1. - lets);
}

// The coals under a flame (src/fx/bed.rs): one table.
const float BED_COALS = 0.5;
vec4 bed_at(uint b, float x, float y) {
    float u = clamp(x, -1., 1.) * 0.5;
    float v = clamp(y, -1., 1.) * 0.5;
    return fx_skin(u2_at(b + 23u), vec3(u, v, 1. - abs(u) - abs(v)));
}
vec4 paint_bed(uint b, By q) {
    uint ramp = b + 14u;
    vec3 sum = vec3(0.);
    float lets = 1.;
    if (heap[b + 12u] != 0u) {
        float per = 1. / mix(q.d.z, mix(1e-6, -1e-6, q.d.z < 0.), abs(q.d.z) < 1e-6);
        float a = (-0.06 - q.o.z) * per;
        float e = (0.2 - q.o.z) * per;
        float t0 = max(min(a, e), 0.);
        float t1 = min(max(a, e), q.far);
        // Within a ring round it.
        float c = max(dot(q.d.xy, q.d.xy), 1e-9);
        float h = dot(q.o.xy, q.d.xy);
        float in_ = h * h - c * (dot(q.o.xy, q.o.xy) - (BED_COALS * 1.3) * (BED_COALS * 1.3));
        if (in_ > 0.) {
            t0 = max(t0, (-h - sqrt(in_)) / c);
            t1 = min(t1, (-h + sqrt(in_)) / c);
            if (t1 > t0) {
                float go = (t1 - t0) / 36.;
                for (uint i = 1u; i <= 36u; i++) {
                    float x = t0 + float(i) * go;
                    vec3 p_ = q.o + q.d * x;
                    if (p_.z > bed_at(b, p_.x, p_.y).x) { continue; }
                    float lo = x - go;
                    float hi = x;
                    for (uint j = 0u; j < 5u; j++) {
                        float m = (lo + hi) / 2.;
                        vec3 w = q.o + q.d * m;
                        if (w.z > bed_at(b, w.x, w.y).x) { lo = m; } else { hi = m; }
                    }
                    vec3 at = q.o + q.d * hi;
                    vec4 on = bed_at(b, at.x, at.y);
                    vec3 n = normalize(vec3((on.x - bed_at(b, at.x + 0.007, at.y).x) / 0.007, (on.x - bed_at(b, at.x, at.y + 0.007).x) / 0.007, 1.));
                    float rho = length(at.xy) / BED_COALS;
                    float here = eased(1.08, 0.86, rho);
                    // Lit by the fire over its middle.
                    float lit = max(dot(n, normalize(vec3(0., 0., 0.75) - at)), 0.) * 0.85 + 0.12;
                    float grey = 0.03 + 0.42 * on.z * eased(0.35, 0.9, n.z);
                    float hot = on.y * eased(1.15, 0.35, rho) * (1. - 0.55 * on.z * max(n.z, 0.));
                    sum = here * (grey * lit * (0.35 * f3(ramp + 3u) + 0.3 * f3(ramp)) + heat_of(ramp, 0.3 + 0.62 * hot) * (2.6 * hot * hot));
                    lets = 1. - here;
                    break;
                }
            }
        }
    }
    return vec4(sum * f(b + 13u), 1. - lets);
}
vec4 paint_smoke(uint b, By q) {
    uint k = heap[b + 9u];
    vec3 o = q.o * f(k + 11u) + f3(k + 8u);
    vec2 s_ = boxed(f3(k), f3(k + 4u), o, q.d, q.far * f(k + 11u));
    if (s_.y <= s_.x) { return vec4(0.); }
    float steps = ceil(clamp((s_.y - s_.x) / f(k + 3u), 4., 90.));
    float go = (s_.y - s_.x) / steps;
    vec3 sum = vec3(0.);
    float lets = 1.;
    for (uint i = 0u; i < to_uint(steps); i++) {
        vec3 deep = fire_box(k, o + q.d * (s_.x + (float(i) + 0.5) * go));
        if (deep.x <= 1e-3) { continue; }
        float kept = exp(-deep.x * f(k + 7u) * go);
        // Lit from below by what it comes from.
        float z = max(deep.y - 0.7, 0.);
        sum += (f3(b + 14u) + f3(b + 17u) * (0.5 / (1. + z * z * 3.))) * (lets * (1. - kept));
        lets *= kept;
    }
    return vec4(sum * f(b + 13u), 1. - lets);
}

// ------------------------------------------------------------------ mist

// Where it begins (3), how wide a place is, places each way (3), where their heat lies, its colours (9) and how bright a
// metre of it is.
const uint MIST_WORDS = 20u;
vec3 glow_mist(uint m, vec3 o, vec3 d, float far) {
    vec3 lo = f3(m);
    float wide_ = f(m + 3u);
    uvec3 n = uvec3(heap[m + 4u], heap[m + 5u], heap[m + 6u]);
    vec2 s_ = boxed(lo, lo + vec3(n) * wide_, o, d, far);
    if (s_.y <= s_.x) { return vec3(0.); }
    float many = max(ceil((s_.y - s_.x) / wide_), 1.);
    float go = (s_.y - s_.x) / many;
    vec3 sum = vec3(0.);
    for (uint i = 0u; i < to_uint(many); i++) {
        float x = s_.x + (float(i) + 0.5) * go;
        vec3 q = (o + d * x - lo) / wide_ - 0.5;
        if (any(not((greaterThanEqual(q, vec3(0.))))) || any(not((lessThan(q, vec3(n) - 1.))))) { continue; }
        uvec3 a = to_uvec3(q);
        vec3 t_ = q - vec3(a);
        uint at = heap[m + 7u] + a.x + n.x * (a.y + n.y * a.z);
        uint up = n.x * n.y;
        float r0 = mix(mix(f(at), f(at + 1u), t_.x), mix(f(at + n.x), f(at + n.x + 1u), t_.x), t_.y);
        float r1 = mix(mix(f(at + up), f(at + up + 1u), t_.x), mix(f(at + up + n.x), f(at + up + n.x + 1u), t_.x), t_.y);
        float h = mix(r0, r1, t_.z);
        if (h > 1e-3) { sum += heat_of(m + 8u, h) * (f(m + 17u) * go * glow_seen(x)); }
    }
    return sum;
}

// ------------------------------------------------------------------ all of it

/// The light a ray finds on its way, and how much of what is behind gets through. `pins`: its lines are looked for from
/// the middle of the lens, whatever part of it the ray came through.
Glowing glow_along(vec3 o, vec3 d, float far, bool pins) {
    Glowing sum = Glowing(vec3(0.), 1.);
    vec3 po = o;
    vec3 pd = d;
    float pfar = far;
    if (pins) {
        po = pin.o;
        pd = pin.d;
        if (far < FAR) { pfar = dot(o + d * far - po, pd); }
    }
    vec2 inside_ = boxed(f3(S.glows), f3(S.glows + 4u), o, d, far);
    bool some = inside_.y > inside_.x;
    if (!some && !pins) { return sum; }
    if (AIRY && has(HAZE)) {
        glow_span = mix(vec2(0., min(far, 1e6)), inside_, bvec2(some));
        for (uint i = 0u; i < 9u; i++) { glow_dims[i] = air_lets(o, d, glow_span.x + (glow_span.y - glow_span.x) * float(i) / 8.); }
    }
    // Balls first: what is behind a thick one is hidden by it, lines too, half way.
    vec2[8] hides = {};
    uint balls = glow_word(11u);
    for (uint i = 0u; i < balls; i++) {
        uint b = glow_word(12u) + i * BALL_WORDS;
        if (i < 8u) { hides[i] = vec2(FAR, 1.); }
        float wide_ = f(b + 3u);
        float reach = f(b + 7u);
        vec3 q = (o - (f3(b) + f3(b + 4u) * (r.when - 0.5))) / wide_;
        float near_ = -dot(q, d);
        float off_ = sqrt(max(dot(q, q) - near_ * near_, 0.));
        if (off_ >= reach || near_ < -reach || (near_ - reach) * wide_ > far) { continue; }
        By by = By(q, d, near_, off_, min(far, 1e30) / wide_);
        vec4 c = {};
        switch (heap[b + 8u]) {
            case 0u: { c = paint_orb(b, by); break; }
            case 1u: { c = paint_shield(b, by); break; }
            case 2u: { c = paint_flame(b, by); break; }
            case 4u: { c = paint_bed(b, by); break; }
            default: { c = paint_smoke(b, by); break; }
        }
        sum.light = sum.light * (1. - c.w) + c.xyz * glow_seen(max(near_, 0.) * wide_);
        sum.lets *= 1. - c.w;
        if (i < 8u) { hides[i] = vec2(near_ * wide_, 1. - c.w); }
    }
    for (uint i = 0u; i < glow_word(13u); i++) { sum.light += glow_mist(glow_word(14u) + i * MIST_WORDS, o, d, far) * sum.lets; }
    // The lines by the tree over them.
    uint many = glow_word(3u);
    if (many == 0u) { return sum; }
    uint moments = glow_word(7u);
    float on = r.when * float(moments - 1u);
    uint k = min(to_uint(on), max(moments, 2u) - 2u);
    uint nodes = glow_word(9u);
    uint order = glow_word(10u);
    uint[48] todo = {};
    uint n = 1u;
    // No tree has more to look at than this.
    for (uint turns = 0u; turns < 4u * many + 8u && n > 0u; turns++) {
        n -= 1u;
        uint i = todo[n];
        uint a = nodes + i * 8u;
        vec2 s_ = boxed(f3(a), f3(a + 3u), po, pd, pfar);
        if (s_.x > s_.y) { continue; }
        uint first = heap[a + 6u];
        uint holds = heap[a + 7u];
        if (holds == 0u) {
            todo[n] = first;
            todo[n + 1u] = i + 1u;
            n += 2u;
            continue;
        }
        for (uint j = first; j < first + holds; j++) {
            uint l = heap[order + j];
            Stroke x = stroke_of(k * many + l);
            if (moments > 1u) {
                Stroke y = stroke_of((k + 1u) * many + l);
                float t_ = on - float(k);
                x = Stroke(x.a + (y.a - x.a) * t_, x.ra + (y.ra - x.ra) * t_, x.b + (y.b - x.b) * t_, x.rb + (y.rb - x.rb) * t_, x.ca + (y.ca - x.ca) * t_, x.spark, x.cb + (y.cb - x.cb) * t_, x.hides + (y.hides - x.hides) * t_);
            }
            vec4 c = stroke_seen(x, po, pd, pfar);
            if (c.w <= 0.) { continue; }
            float left = glow_seen(c.w);
            for (uint h = 0u; h < min(balls, 8u); h++) { if (c.w > hides[h].x) { left *= hides[h].y; } }
            sum.light = sum.light * (1. - stroke_hides) + c.xyz * left;
            sum.lets *= 1. - stroke_hides;
        }
    }
    return sum;
}

// One cast: which of the picture's lights it is, where its flame lies (`fire_aim`), where it begins (3), how wide a place
// is, places each way (3), and where what they give lies.
const uint CAST = 10u;
/// What a path that aimed for the lights where it came from counts of it.
vec3 glow_share(vec3 o, vec3 d, float far, bool dims) {
    vec3 all_ = vec3(0.);
    for (uint c = 0u; c < glow_word(15u); c++) {
        uint a = glow_word(16u) + c * CAST;
        uint flame = heap[a + 1u];
        vec3 lo = f3(a + 2u);
        float wide_ = f(a + 5u);
        ivec3 n = ivec3(uvec3(heap[a + 6u], heap[a + 7u], heap[a + 8u]));
        vec2 s_ = boxed(lo, lo + vec3(n) * wide_, o, d, far);
        if (s_.y <= s_.x) { continue; }
        picks[0] = fire_picks(flame, o);
        float deep = fire_deep(flame);
        // From place to place along the ray.
        vec3 q = o + d * (s_.x + wide_ * 1e-4);
        ivec3 i = clamp(to_ivec3((q - lo) / wide_), ivec3(0), n - 1);
        bvec3 up = greaterThanEqual(d, vec3(0.));
        vec3 on = wide_ / max(abs(d), vec3(1e-9));
        vec3 next_ = (lo + vec3(i + mix(ivec3(0), ivec3(1), up)) * wide_ - o) / mix(d, vec3(1.), lessThan(abs(d), vec3(1e-9)));
        next_ = mix(next_, vec3(FAR), lessThan(abs(d), vec3(1e-9)));
        float x = s_.x;
        vec3 sum = vec3(0.);
        for (int turns = 0; turns < n.x + n.y + n.z + 3 && x < s_.y; turns++) {
            uint k = 2u;
            if (next_.x < next_.y && next_.x < next_.z) { k = 0u; } else if (next_.y < next_.z) { k = 1u; }
            float to = min(next_[k], s_.y);
            vec3 b = f3(heap[a + 9u] + uint(i.x + n.x * (i.y + n.y * i.z)) * 3u);
            if (to > x && any(notEqual(b, vec3(0.)))) {
                float m = (x + to) / 2.;
                float u = odds[heap[a]] * fire_chance(flame, 0u, o + d * m) * m * m;
                float v = t.last_pdf / deep;
                sum += b * (fire_counts(flame, m) * (to - x) * v * v / max(u * u + v * v, 1e-30));
            }
            x = to;
            i[k] += mix(-1, 1, up[k]);
            next_[k] += on[k];
            if (i[k] < 0 || i[k] >= n[k]) { break; }
        }
        if (dims && any(notEqual(sum, vec3(0.)))) { sum *= air_lets(o, d, (s_.x + s_.y) / 2.); }
        all_ += sum;
    }
    return all_;
}

/// The chance of a way gone from which on a surface is as good as a mirror to light with a shape.
const float CLEAR = 60.;

/// How much of a fire's own image in clear glass is shown (trace.rs).
const float GLANCED = 0.25;
/// Adds what the light with a shape on a path's way gives it; how much of what is behind that lets through.
float glow_met(vec3 o, vec3 d, float far) {
    bool pins = pinned;
    pinned = false;
    bool whole = true;
    Glowing got = Glowing(vec3(0.), 1.);
    if (is(LAST)) {
        if (is(THROUGH)) { whole = has(CAUSTICS); } else {
            weigh_last();
            // What is all but a mirror shows it as it is; the rest, as much of it as was not aimed for.
            whole = t.last_pdf > CLEAR;
            vec3 some = glow_share(o, d, far, !whole && AIRY && has(HAZE));
            if (whole) { whole = any(notEqual(some, vec3(0.))); } else { got.light = some; }
        }
    }
    if (whole) { got = glow_along(o, d, far, pins && !is(LAST)); }
    vec3 l = t.keep * got.light;
    if (is(GLANCE) && !is(LAST)) { l *= GLANCED; }
    if (is(EYE)) { brought.air += l; } else { brought.light += mix(l, dimmed(l, limit()), bvec3(t.bounced > 1u || (t.bounced == 1u && is(THROUGH)))); }
    return got.lets;
}
