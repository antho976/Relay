// Hair as strands (render/hair.c): parts of them in a tree of their own, met as slim cylinders, and what light does there. What
// has gone through other hairs first is reckoned, by how dense the hair is on the way.

const uint MASK_HAIR = 16u;
/// Words a part takes in its list, and a kind of hair in its own.
const uint HAIR_PART = 11u;
const uint KIND = 28u;
const uint DARKS = 40u;
const uint SLANTS = 12u;
const float HAIR_IOR = 1.55;

/// Where the lists of a picture's hair lie, `S.hair` on: its parts, what each strand has of its own, its kinds, how dense
/// it is and how open, and what cells these go by.
uint hair_at(uint k) { return heap[S.hair + k]; }
/// How many boxes each part lies in, one behind another.
uint hair_cuts() { return hair_at(12u); }
struct Cells { uvec3 n; vec3 lo; float wide; };
Cells cells() { return Cells(uvec3(hair_at(5u), hair_at(6u), hair_at(7u)), f3(S.hair + 8u), f(S.hair + 11u)); }

/// A strand met: how far off, which, how far along it, how far from its middle to the side, the way it goes, and how thick.
struct Meets { bool ok; float t; uint strand; float along; float h; vec3 way; float wide; };

/// Two ways across a ray.
Frame across(vec3 d) {
    vec3 u = unit(cross(d, mix(vec3(1., 0., 0.), vec3(0., 0., 1.), bvec3(abs(d.z) < 0.8))));
    return Frame(u, cross(d, u));
}

/// Where a ray passes a part by less than its width: how far off, how far along the part, how far to the side; nought or
/// less where it does not.
vec3 past(uint at, vec3 o, vec3 d, Frame e) {
    vec3 a = f3(at) - o;
    vec3 b = f3(at + 3u) - o;
    float wide_ = f(at + 6u);
    vec2 p = vec2(dot(a, e.a), dot(a, e.b));
    vec2 q = vec2(dot(b, e.a), dot(b, e.b)) - p;
    float s = clamp(-dot(p, q) / (dot(q, q) + 1e-20), 0., 1.);
    vec2 g = p + q * s;
    float dist = dot(g, g);
    if (!(dist < wide_ * wide_)) { return vec3(-1.); }
    float z = dot(a, d);
    return vec3(z + (dot(b, d) - z) * s, s, sqrt(dist) / wide_ * mix(-1., 1., p.x * q.y - p.y * q.x >= 0.));
}

/// A way laid down in 32 bits.
vec3 told_way(uint p) {
    vec2 q = vec2(ivec2(uvec2(p >> 16u, p & 0xffffu)) - 32768) / 32767.;
    float z = 1. - abs(q.x) - abs(q.y);
    return unit(vec3(mix((1. - abs(q.yx)) * mix(vec2(-1.), vec2(1.), greaterThanEqual(q, vec2(0.))), q, bvec2(z >= 0.)), z));
}

Meets hair_first(vec3 o, vec3 d, float far) {
    uint parts = hair_at(0u);
    if (parts == NONE) { Meets none = {}; return none; }
    Frame e = across(d);
    uint cuts = hair_cuts();
    vec3 best = vec3(min(far, 1e30), 0., 0.);
    uint which = NONE;
    rayQueryEXT q;
    rayQueryInitializeEXT(q, tlas, 0u, MASK_HAIR, o, 0., d, best.x);
    while (rayQueryProceedEXT(q)) {
        if (Q_KIND(q, false) != gl_RayQueryCandidateIntersectionAABBEXT) { continue; }
        uint part = Q_FACE(q, false) / cuts;
        // Another box of the same one.
        if (part == which) { continue; }
        vec3 m = past(parts + part * HAIR_PART, o, d, e);
        if (m.x > 0. && m.x < best.x) {
            best = m;
            which = part;
            rayQueryGenerateIntersectionEXT(q, m.x);
        }
    }
    if (which == NONE) { Meets none = {}; return none; }
    uint at = parts + which * HAIR_PART;
    uint id = heap[at + 7u];
    return Meets(true, best.x, id >> 12u, float(id & 4095u) / 4095. + best.y * f(at + 10u), clamp(best.z, -0.999, 0.999), unit(mix(told_way(heap[at + 8u]), told_way(heap[at + 9u]), best.y)), f(at + 6u));
}

// ------------------------------------------------------------------ what a hair is like

struct Shade { vec3 color; vec3 glow; };

float ease(float x) { float t = clamp(x, 0., 1.); return t * t * (3. - 2. * t); }

uint kind_of(uint strand);
/// A strand's colour a share of the way from root to tip, and the light it gives itself (groom, `Look::at`).
Shade look_at(uint strand, float u) {
    uint own = hair_at(1u) + strand * 4u;
    uint marks = heap[own];
    uint k = kind_of(strand);
    uint has_ = heap[k + 3u];
    vec3 c = f3(k);
    // One of its own colour: the root of each part, in ten bits.
    uint tone = heap[own + 2u];
    if (tone != NONE) { vec3 t = vec3(uvec3(tone, tone >> 10u, tone >> 20u) & uvec3(1023u)) / 1023.; c = t * t; }
    float banded = f(k + 26u);
    if (banded > 0.) {
        float b = mix(1., mix(1.28, 1., ease((u - 0.10) / 0.40)) * mix(1., 0.62, ease((u - 0.58) / 0.30)), banded);
        c = mix(c * b, vec3(1.1, 1., 0.88) * lum(c) * b, 0.35 * banded * (1. - ease(u / 0.4)));
    }
    if ((has_ & 1u) != 0u) { c = mix(f3(k + 4u), c, ease((u - 0.04) / 0.42)); }
    if ((has_ & 2u) != 0u) { c = mix(c, f3(k + 8u), ease((u - 0.30) / 0.62)); }
    tone = heap[own + 3u];
    if (tone != NONE) { vec3 t = vec3(uvec3(tone, tone >> 10u, tone >> 20u) & uvec3(1023u)) / 1023.; c = mix(c, t * t, ease((u - 0.15) / 0.75)); }
    bool streak = (marks & 0x10000u) != 0u;
    if ((has_ & 4u) != 0u && streak) { c = mix(c, f3(k + 12u), 0.25 + 0.75 * ease(u / 0.3)); }
    c = mix(c, vec3(0.52, 0.50, 0.46), float((marks >> 17u) & 0xffu) / 255.);
    vec3 glow = vec3(0.);
    if ((has_ & 8u) != 0u) { glow = f3(k + 16u) * (f(k + 19u) * mix(0.12 * ease((u - 0.5) / 0.5), ease((u - 0.15) / 0.85), streak || (has_ & 4u) == 0u)); }
    return Shade(clamp(c * (f(own + 1u) * f(k + 7u)), vec3(0.003), vec3(0.95)), glow);
}

uint kind_of(uint strand) { return hair_at(2u) + (heap[hair_at(1u) + strand * 4u] & 0xffffu) * KIND; }

/// How much of a colour's strength one hair has of what a head of them is to have.
const float STAIN = 0.84;

/// How dark a hair is within for hair like it to be seen in a colour.
vec3 darkness(uint kind, vec3 c) {
    float l = max(lum(c), 1e-6);
    vec3 own = pow(max(c, vec3(0.)) / l, vec3(STAIN)) * l;
    vec3 d = log(clamp(own * (0.6 + 0.4 * l), vec3(0.002), vec3(0.985))) / f(kind + 15u);
    return d * d;
}

vec4 f4(uint i);
/// How much light goes on ahead and comes back, and how far each strays, of a hair so dark met at so much of a slant.
vec4 spread_at(uint kind, float dark, float slant_) {
    float x = (sqrt(dark * dark + 12. * dark) - dark) / 6. * float(DARKS);
    float y = asin(min(abs(slant_), 1.)) / 1.45 * float(SLANTS - 1u);
    uint i = min(to_uint(x), DARKS - 2u);
    uint j = min(to_uint(y), SLANTS - 2u);
    uint at = heap[kind + 24u] + (j * DARKS + i) * 4u;
    return mix(mix(f4(at), f4(at + 4u), min(x - float(i), 1.)), mix(f4(at + DARKS * 4u), f4(at + DARKS * 4u + 4u), min(x - float(i), 1.)), min(y - float(j), 1.));
}
vec4 f4(uint i) { return vec4(f(i), f(i + 1u), f(i + 2u), f(i + 3u)); }

/// What each hair leaves of the light that goes on through it, of each colour.
vec3 goes_on(uint kind, vec3 dark) { return vec3(spread_at(kind, dark.x, 0.2).x, spread_at(kind, dark.y, 0.2).x, spread_at(kind, dark.z, 0.2).x); }

/// The same on its way to what lies under hair, half as strongly stained.
vec3 under(vec3 on) { return mix(on, vec3(lum(on)), 0.5) * 0.92; }

// ------------------------------------------------------------------ how many lie on a way

/// How many hairs a ray goes through; `luck`: where in the first cell it is looked.
float hair_through(vec3 o0, vec3 d, float far, float luck) {
    Cells g = cells();
    float a = 0.;
    float b = far;
    for (uint k = 0u; k < 3u; k++) {
        if (d[k] == 0.) {
            if (o0[k] < g.lo[k] || o0[k] > g.lo[k] + float(g.n[k]) * g.wide) { return 0.; }
            continue;
        }
        float x = (g.lo[k] - o0[k]) / d[k];
        float y = (g.lo[k] + float(g.n[k]) * g.wide - o0[k]) / d[k];
        a = max(a, min(x, y));
        b = min(b, max(x, y));
    }
    if (!(a < b)) { return 0.; }
    // Looked at a little aside, another way each time, so that its cells do not show.
    vec3 o = o0 + (fract(luck * vec3(17.31, 43.73, 97.13)) - 0.5) * g.wide - g.lo;
    uint at = hair_at(3u);
    float sum = 0.;
    float t = a + g.wide * luck;
    while (t < b) {
        uvec3 c = min(to_uvec3(max((o + d * t) / g.wide, vec3(0.))), g.n - 1u);
        uint q = at + ((c.z * g.n.y + c.y) * g.n.x + c.x) * 4u;
        float much = f(q);
        if (much > 0.) {
            float s = dot(d, f3(q + 1u));
            sum += much * sqrt(max(1. - s * s, 0.));
            // Past this nothing is left of the light.
            if (sum * g.wide > 40.) { break; }
            t += g.wide;
        } else {
            // So far there is nothing (`past_nothing`).
            t += g.wide * max(f(q + 1u), 1.);
        }
    }
    return sum * g.wide;
}

/// The same from a hair so wide, itself not among them.
float hair_many(vec3 o, vec3 d, float far, float luck, float own) { return max(hair_through(o, d, far, luck) - own / f(S.hair + 11u), 0.); }

/// What is left of light that goes to a place that is no hair: each strand on its way keeps some and stains it.
vec3 hair_shade(vec3 o, vec3 d, float far) {
    // Strips are in the way themselves.
    if (hair_at(0u) == NONE) { return vec3(1.); }
    // Where no one strand's shadow shows any more, how many there are is enough; and most ways meet none.
    float n = hair_through(o, d, far, 0.5);
    if (n <= 0.) { return vec3(1.); }
    if (n > 7.) {
        uint kind = hair_at(2u);
        return exp(-n * (1. - under(goes_on(kind, darkness(kind, f3(kind))))));
    }
    uint parts = hair_at(0u);
    Frame e = across(d);
    uint cuts = hair_cuts();
    vec3 left = vec3(1.);
    // Two parts of one strand where they join are one; they are met in no order.
    uint[8] met_ = {};
    uint many = 0u;
    rayQueryEXT q;
    rayQueryInitializeEXT(q, tlas, 0u, MASK_HAIR, o, 1e-5, d, min(far, 1e30));
    while (rayQueryProceedEXT(q)) {
        if (Q_KIND(q, false) != gl_RayQueryCandidateIntersectionAABBEXT) { continue; }
        uint part = Q_FACE(q, false) / cuts;
        uint at = parts + part * HAIR_PART;
        vec3 m = past(at, o, d, e);
        // Once, by the box it is met in.
        if (!(m.x > 1e-5 && m.x < far) || min(to_uint(m.y * float(cuts)), cuts - 1u) != Q_FACE(q, false) - part * cuts) { continue; }
        uint id = heap[at + 7u];
        uint strand = id >> 12u;
        bool had = false;
        for (uint k = 0u; k < min(many, 8u); k++) { had = had || met_[k] == strand; }
        if (had) { continue; }
        met_[many & 7u] = strand;
        many += 1u;
        uint kind = kind_of(strand);
        left *= under(goes_on(kind, darkness(kind, look_at(strand, float(id & 4095u) / 4095.).color)));
        if (most(left) < 4e-3) { return vec3(0.); }
    }
    return left;
}

// ------------------------------------------------------------------ light on a strand

/// A strand where a ray met it: its own way and two sides of it, the first toward the eye; the way to the eye by these.
struct Strand { vec3 at; float wide; vec3 a; float h; vec3 b; uint kind; vec3 c; float open; vec3 v; vec3 dark; };
Strand hs = {};

void lies(uint kind, vec3 color, vec3 way, float h, float wide_, vec3 at, vec3 d);
/// Its colour and the light it gives, once `hs` is that strand.
Shade strand_at(Meets m, vec3 at, vec3 d) {
    Shade l = look_at(m.strand, m.along);
    lies(kind_of(m.strand), l.color, m.way, m.h, m.wide, at, d);
    return l;
}

/// `hs`, of a kind and a colour, where it goes a way.
void lies(uint kind, vec3 color, vec3 way, float h, float wide_, vec3 at, vec3 d) {
    vec3 o = -d;
    vec3 side = o - way * dot(o, way);
    float long_ = length(side);
    if (long_ > 1e-20) { side /= long_; } else { side = unit(cross(way, vec3(0.31, 0.7, 0.64))); }
    vec3 c = cross(way, side);
    Cells g = cells();
    uvec3 q = min(to_uvec3(max((at - g.lo) / g.wide, vec3(0.))), g.n - 1u);
    hs = Strand(at, wide_, way, h, side, kind, c, f(hair_at(4u) + (q.z * g.n.y + q.y) * g.n.x + q.x), vec3(dot(o, way), dot(o, side), dot(o, c)), darkness(kind, color));
}

float hair_fresnel(float c0) {
    float c = clamp(c0, 0., 1.);
    float t = sqrt(max(1. - (1. - c * c) / (HAIR_IOR * HAIR_IOR), 0.));
    float a = (HAIR_IOR * c - t) / (HAIR_IOR * c + t);
    float b = (c - HAIR_IOR * t) / (c + HAIR_IOR * t);
    return (a * a + b * b) / 2.;
}

/// The first Bessel function's logarithm, whole.
float log_i0(float x) {
    if (x > 12.) { return x + 0.5 * (-1.8378770664 + log(1. / x) + 1. / (8. * x)); }
    float sum = 0.;
    float x2i = 1.;
    float fact = 1.;
    float four = 1.;
    for (uint i = 0u; i < 10u; i++) {
        if (i > 1u) { fact *= float(i); }
        sum += x2i / (four * fact * fact);
        x2i *= x * x;
        four *= 4.;
    }
    return log(sum);
}

/// How much light goes from one slant to another along a hair that strays by `v`.
float lengthwise(float cos_i, float cos_o, float sin_i, float sin_o, float v) {
    float a = cos_i * cos_o / v;
    float b = sin_i * sin_o / v;
    if (v <= 0.1) { return exp(log_i0(a) - b - 1. / v + 0.69314718 + log(1. / (2. * v))); }
    return exp(-b) * exp(log_i0(a)) / (sinh(1. / v) * 2. * v);
}

float whole(float x, float s) { return 1. / (1. + exp(-x / s)); }
/// How much light goes round a hair by an angle from where it would.
float round_by(float x, float s) {
    float e = exp(-abs(x) / s);
    return e / (s * (1. + e) * (1. + e)) / (whole(PI, s) - whole(-PI, s));
}
float wound(float x0) {
    float x = x0;
    for (uint i = 0u; i < 8u && x > PI; i++) { x -= TAU; }
    for (uint i = 0u; i < 8u && x < -PI; i++) { x += TAU; }
    return x;
}
/// How far round a ray comes out that was turned back `p` times in it.
float rounds(uint p, float into, float within) { return 2. * float(p) * within - 2. * into + float(p) * PI; }

/// Of the light a hair met at `h` gives: how much by its outside, through it, and back round its inside, and the rest.
struct Lobes { vec3[4] by; float into; float within; };
Lobes lobes(float cos_o, float sin_o) {
    float cos_g = sqrt(max(1. - hs.h * hs.h, 0.));
    float sin_t = sin_o / HAIR_IOR;
    float cos_t = sqrt(max(1. - sin_t * sin_t, 0.));
    float e = sqrt(max(HAIR_IOR * HAIR_IOR - sin_o * sin_o, 0.)) / max(cos_o, 1e-4);
    float sin_gt = clamp(hs.h / e, -1., 1.);
    float cos_gt = sqrt(max(1. - sin_gt * sin_gt, 0.));
    vec3 go = exp(-hs.dark * 2. * cos_gt / max(cos_t, 1e-4));
    float f_ = hair_fresnel(cos_o * cos_g);
    float off = f_ * f(hs.kind + 25u);
    vec3 a1 = go * ((1. - off) * (1. - f_));
    vec3 a2 = a1 * go * f_;
    return Lobes(vec3[4](vec3(off), a1, a2, a2 * f_ * go / max(1. - go * f_, vec3(1e-4))), asin(clamp(hs.h, -1., 1.)), asin(sin_gt));
}

/// The slant light comes out at for each part, by its scales: they stand off by three degrees, toward the tip.
vec2 slanted(uint p, float sin_o, float cos_o) {
    vec2 q = vec2(sin_o, cos_o);
    if (p == 0u) { q = vec2(sin_o * 0.9945219 - cos_o * 0.10452846, cos_o * 0.9945219 + sin_o * 0.10452846); }
    if (p == 1u) { q = vec2(sin_o * 0.99862953 + cos_o * 0.05233596, cos_o * 0.99862953 - sin_o * 0.05233596); }
    if (p == 2u) { q = vec2(sin_o * 0.9781476 + cos_o * 0.20791169, cos_o * 0.9781476 - sin_o * 0.20791169); }
    return vec2(q.x, abs(q.y));
}

/// How much of the light from `i` it sends to the eye by one hair alone; `more`: how much further than its own it strays.
vec3 lobes_from(vec3 i, float more) {
    float sin_o = clamp(hs.v.x, -1., 1.);
    float sin_i = clamp(i.x, -1., 1.);
    float cos_o = sqrt(1. - sin_o * sin_o);
    float cos_i = sqrt(1. - sin_i * sin_i);
    float phi = atan(i.z, i.y) - atan(hs.v.z, hs.v.y);
    Lobes l = lobes(cos_o, sin_o);
    float s = f(hs.kind + 11u);
    vec3 sum = vec3(0.);
    for (uint p = 0u; p < 4u; p++) {
        vec2 q = slanted(p, sin_o, cos_o);
        float m = lengthwise(cos_i, q.y, sin_i, q.x, f(hs.kind + 20u + p) + more);
        float n = 1. / TAU;
        if (p < 3u) { n = round_by(wound(phi - rounds(p, l.into, l.within)), s); }
        sum += l.by[p] * (m * n);
    }
    return sum;
}

/// The scales' three degrees as an angle, and what light through others is reckoned by: render/hair.c has the same.
const float HAIR_SCALES = 0.05235988;
const float HAIR_ROUND = 1.3;
const float HAIR_LEAN = 0.65;
const float HAIR_LOST = 0.045;
const float HAIR_BACK = 0.9;
float met_of(float x) { return mix(x / max(1. - exp(-x), 1e-6), 1., x < 1e-3); }

/// What of the light from a way it sends to the eye, `n` other hairs before it on that way; `u` for what is left to luck.
vec3 strand_answer(vec3 way, float n, float u) {
    vec3 i = vec3(dot(way, hs.a), dot(way, hs.b), dot(way, hs.c));
    // So much of it comes straight, met by no other.
    float clear = exp(-n);
    vec3 sum = vec3(0.);
    if (clear > 1e-3) { sum = lobes_from(i, 0.) * clear; }
    // Each hair on its way sent on a part of the rest.
    float slant_ = sin((asin(clamp(i.x, -1., 1.)) - asin(clamp(hs.v.x, -1., 1.))) / 2.);
    vec4 s0 = spread_at(hs.kind, hs.dark.x, slant_);
    vec4 s1 = spread_at(hs.kind, hs.dark.y, slant_);
    vec4 s2 = spread_at(hs.kind, hs.dark.z, slant_);
    vec3 on_ = vec3(s0.x, s1.x, s2.x);
    float cos_i = sqrt(max(1. - i.x * i.x, 0.));
    // How many it met is luck: the mean over it, less what met none.
    vec3 scattered = max(exp(-n * (1. - on_) - HAIR_LOST * n * n / (n + 6.)) - clear, vec3(0.));
    if (most(scattered) > 1e-4) {
        // Nearly straight on through each, or thrown anywhere by one of them (render/hair.c, `hair_answer`).
        float many = met_of(n * s1.x);
        float thrown = many * s1.z;
        float some = 1. - exp(-thrown);
        float wide = many * f(hs.kind + 21u);
        float round_ = min(HAIR_ROUND * sqrt(many), PI);
        float x = (u - some) / max(1. - some, 1e-6);
        if (u < some) { wide += met_of(thrown) * s1.w; round_ = PI; x = u / some; }
        float turn = (x - 0.5) * round_;
        float lean = asin(clamp(i.x, -1., 1.)) + many * HAIR_SCALES * HAIR_LEAN;
        float less = max(cos(lean), 0.) / max(cos_i, 1e-3);
        vec3 j = vec3(sin(lean), (i.y * cos(turn) - i.z * sin(turn)) * less, (i.y * sin(turn) + i.z * cos(turn)) * less);
        sum += scattered * lobes_from(j, min(wide, 2.)) * 1.1;
    }
    // And what goes from hair to hair until it finds the way out, by then from everywhere.
    vec3 all_ = min(on_ + vec3(s0.y, s1.y, s2.y), vec3(0.995));
    vec3 deep = min(sqrt(2. * (1. - all_)) * n, vec3(30.));
    vec3 there = 1. / (cosh(deep) + 0.155 * n * mix(vec3(1.), sinh(deep) / max(deep, vec3(1e-9)), greaterThan(deep, vec3(1e-3))));
    vec3 again = 1. / (1. - all_ * (1. - hs.open)) - 1.;
    float back = 1. + HAIR_BACK * (i.y * hs.v.y + i.z * hs.v.z) / max(cos_i * sqrt(max(1. - hs.v.x * hs.v.x, 0.)), 1e-4);
    return sum + there * all_ * all_ * all_ * again * (0.34 * back * cos_i / (PI * PI));
}

struct Onward { vec3 way; vec3 keep; };
/// A way on from it, and what goes there.
Onward strand_bounce(float pick, vec3 u) {
    float sin_o = clamp(hs.v.x, -1., 1.);
    float cos_o = sqrt(1. - sin_o * sin_o);
    Lobes l = lobes(cos_o, sin_o);
    vec4 w = vec4(lum(l.by[0]), lum(l.by[1]), lum(l.by[2]), lum(l.by[3]));
    float sum = max(w.x + w.y + w.z + w.w, 1e-9);
    uint p = 3u;
    float x = pick * sum;
    for (uint k = 0u; k < 4u; k++) {
        if (x < w[k]) { p = k; break; }
        x -= w[k];
    }
    vec2 q = slanted(p, sin_o, cos_o);
    float v = f(hs.kind + 20u + p);
    float s = f(hs.kind + 11u);
    float u0 = max(u.x, 1e-5);
    float cos_t = 1. + v * log(u0 + (1. - u0) * exp(-2. / v));
    float sin_t = sqrt(max(1. - cos_t * cos_t, 0.));
    float sin_i = clamp(-cos_t * q.x + sin_t * cos(TAU * u.y) * q.y, -1., 1.);
    float cos_i = sqrt(1. - sin_i * sin_i);
    float dphi = TAU * u.z;
    if (p < 3u) {
        float k = whole(PI, s) - whole(-PI, s);
        dphi = rounds(p, l.into, l.within) + clamp(-s * log(1. / clamp(u.z * k + whole(-PI, s), 1e-6, 1. - 1e-6) - 1.), -PI, PI);
    }
    float phi = atan(hs.v.z, hs.v.y) + dphi;
    // All its parts could have sent it there.
    vec3 much = vec3(0.);
    float pdf = 0.;
    for (uint k = 0u; k < 4u; k++) {
        vec2 g = slanted(k, sin_o, cos_o);
        float m = lengthwise(cos_i, g.y, sin_i, g.x, f(hs.kind + 20u + k));
        float n = 1. / TAU;
        if (k < 3u) { n = round_by(wound(dphi - rounds(k, l.into, l.within)), s); }
        much += l.by[k] * (m * n);
        pdf += m * n * w[k] / sum;
    }
    return Onward(hs.a * sin_i + hs.b * (cos_i * cos(phi)) + hs.c * (cos_i * sin(phi)), mix(vec3(0.), much / max(pdf, 1e-9), bvec3(pdf > 1e-9)));
}
