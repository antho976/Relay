// What hangs in the air (render/volume.c): haze in a ball about the subject, clouds in boxes of their own, and fire as a
// light (render/flame.c). Surfaces know nothing of it: a path asks `air_met` what is on its way and `air_lets` how much of
// a light gets through. The light in it is found once a picture, by `mist.glsl`, and lies in `rooms`.

/// Even places in the world, each with some light: where in `rooms` they begin, and how many each way.
struct Room { vec3 lo; uint at; vec3 per; uint pad0; uvec3 n; uint pad1; };

struct Layer {
    vec3 color; float thick;
    /// Its colour far off, and whether it has one.
    vec3 far; uint turns;
    vec2 low; uint lies_low; float uneven;
    float billows; float seed; uint pad0; uint pad1;
};

/// A cloud where it hangs. `thick`, `heat`, `soft` and `blocks` are lists in `heap`.
struct Hung {
    vec3 lo; float step;
    vec3 hi; float much;
    vec3 color; float ahead;
    vec3 hot; float glow;
    /// `light`: one more than which of the picture's lights its fire is.
    vec3 warm; uint light;
    uvec3 n; uint thick;
    uvec3 soft_n; uint soft;
    uvec3 wide; uint blocks;
    uint heat; uint flame; uint pad0; uint pad1;
    Room eye; Room lamps; Room rest;
};

/// The places light is worked out in, haze first and then each cloud: how many, where the new is put, where it is
/// evened out, and where what each of them sees lies.
struct Works { uint many; uint new_; uint other; uint rays; };

struct Air {
    vec3 mid; float reach;
    vec3 from_; float long_;
    vec3 way; float ahead;
    uint layers; uint hung; uint stir; uint some;
    /// The eye's own net through the haze.
    uvec3 net_n; uint net;
    float net_near; float net_far; uint rays; uint lights;
    uint new_; uint other; uint pad0; uint pad1;
    Room lamps; Room rest;
    Works[9] works;
    Layer[8] layer;
    Hung[8] cloud;
};
layout(std430, set = 0, binding = 7) readonly buffer Air_ { Air air; };
layout(std430, set = 1, binding = 7) buffer Rooms_ { vec4 rooms[]; };

const uint CLOUDS = 8u;
const float BLOCK = 8.;

vec4 lerp4(vec4 a, vec4 b, float t);
/// Between the eight places round `q` (in places, the middle of one at a half).
vec4 placed_in(uint at, uvec3 n, vec3 q0) {
    vec3 q = min(max(q0 - 0.5, vec3(0.)), vec3(n) - 1.001);
    uvec3 i = to_uvec3(q);
    vec3 t = q - vec3(i);
    uint a = at + i.x + n.x * (i.y + n.y * i.z);
    uint b = a + n.x * n.y;
    vec4 near_ = lerp4(lerp4(rooms[a], rooms[a + 1u], t.x), lerp4(rooms[a + n.x], rooms[a + n.x + 1u], t.x), t.y);
    vec4 far = lerp4(lerp4(rooms[b], rooms[b + 1u], t.x), lerp4(rooms[b + n.x], rooms[b + n.x + 1u], t.x), t.y);
    return lerp4(near_, far, t.z);
}
vec4 lerp4(vec4 a, vec4 b, float t) { return a + (b - a) * t; }
vec3 lerp3(vec3 a, vec3 b, float t) { return a + (b - a) * t; }

vec3 room_at(Room o, vec3 p) { return placed_in(o.at, o.n, (p - o.lo) * o.per).xyz; }
vec3 room_place(Room o, uint i) {
    uvec3 q = uvec3(i % o.n.x, i / o.n.x % o.n.y, i / (o.n.x * o.n.y));
    return o.lo + (vec3(q) + 0.5) / o.per;
}

/// Where a ray goes in and out of a ball: nowhere when the second is not the larger.
vec2 balled(vec3 mid, float r_, vec3 o, vec3 d, float far) {
    vec3 to = mid - o;
    float b = dot(to, d);
    vec3 q = to - d * b;
    float h = r_ * r_ - dot(q, q);
    if (h <= 0.) { return vec2(1., 0.); }
    return vec2(max(b - sqrt(h), 0.), min(b + sqrt(h), far));
}

// ------------------------------------------------------------------ haze

/// How much of it there is by how far from its middle.
float within(vec3 p) {
    vec3 q = p - air.mid;
    float k = max(1. - dot(q, q) / (air.reach * air.reach), 0.);
    return k * k;
}

float layer_at(uint l, vec3 p) {
    float thick = air.layer[l].thick;
    if (air.layer[l].lies_low == 0u) { return thick; }
    vec2 low = air.layer[l].low;
    if (p.z <= low.x) { return thick; }
    return thick * exp(-(p.z - low.x) / low.y * 0.6931472);
}

vec3 layer_color(uint l, vec3 p) {
    vec3 c = air.layer[l].color;
    if (air.layer[l].turns == 0u) { return c; }
    float t = clamp(dot(p - air.from_, air.way) / air.long_, 0., 1.);
    return lerp3(c, air.layer[l].far, t * t * (3. - 2. * t));
}

vec3 stir_at(uint at, vec3 p);
vec3 stirred(vec3 p) { return stir_at(air.stir, p); }
vec3 stir_of(uint at, uint x, uint y, uint z);
vec3 stir_at(uint at, vec3 p) {
    vec3 q = max(p + 4096., vec3(0.));
    uvec3 i = to_uvec3(q);
    vec3 t = q - vec3(i);
    uvec3 a = i & uvec3(31u);
    uvec3 b = (i + 1u) & uvec3(31u);
    vec3 near_ = lerp3(lerp3(stir_of(at, a.x, a.y, a.z), stir_of(at, b.x, a.y, a.z), t.x), lerp3(stir_of(at, a.x, b.y, a.z), stir_of(at, b.x, b.y, a.z), t.x), t.y);
    vec3 far = lerp3(lerp3(stir_of(at, a.x, a.y, b.z), stir_of(at, b.x, a.y, b.z), t.x), lerp3(stir_of(at, a.x, b.y, b.z), stir_of(at, b.x, b.y, b.z), t.x), t.y);
    return lerp3(near_, far, t.z);
}
vec3 stir_of(uint at, uint x, uint y, uint z) { return f3(at + (x + 32u * (y + 32u * z)) * 4u); }

/// Folded over itself: drifts and not spots.
float billow(uint l, vec3 p) {
    float uneven = air.layer[l].uneven;
    if (uneven <= 0.) { return 1.; }
    float k = 4. / air.layer[l].billows;
    vec3 q = vec3(p.x * k + air.layer[l].seed * 3.3, p.y * k, p.z * k * 1.4);
    vec3 a = stirred(q);
    vec3 b = stirred(vec3(q.x * 1.9 + a.x * 0.7 + 5.2, q.y * 1.9 + a.y * 0.7, q.z * 1.9 + a.z * 0.7));
    vec3 c = stirred(vec3(q.x * 4.3 + b.x * 0.5, q.y * 4.3 + b.y * 0.5 + 3.1, q.z * 4.3));
    return max(1. + uneven * (a.z * 0.75 + b.x * 0.55 + c.y * 0.25), 0.04);
}

/// How thick all of it is at a place, billows left out.
float even(vec3 p) {
    float k = within(p);
    if (k <= 0.) { return 0.; }
    float sum = 0.;
    for (uint l = 0u; l < air.layers; l++) { sum += layer_at(l, p); }
    return k * sum;
}

const vec2[5] GAUSS = vec2[5](vec2(0.046910077, 0.11846344), vec2(0.23076534, 0.23931434), vec2(0.5, 0.28444445), vec2(0.76923466, 0.23931434), vec2(0.9530899, 0.11846344));

float haze_lets(vec3 o, vec3 d, float far) {
    vec2 s = balled(air.mid, air.reach, o, d, far);
    if (s.y <= s.x) { return 1.; }
    float sum = 0.;
    for (uint i = 0u; i < 5u; i++) { vec2 g = GAUSS[i]; sum += even(o + d * (s.x + (s.y - s.x) * g.x)) * g.y; }
    return exp(-(s.y - s.x) * sum);
}

// ------------------------------------------------------------------ a cloud

float eighth(uint at, uvec3 n, vec3 q) {
    if (any(not((greaterThanEqual(q, vec3(0.))))) || any(not((lessThan(q, vec3(n) - 1.))))) { return 0.; }
    uvec3 i = to_uvec3(q);
    vec3 t = q - vec3(i);
    uint a = at + i.x + n.x * (i.y + n.y * i.z);
    uint b = a + n.x * n.y;
    float r0 = f(a) + (f(a + 1u) - f(a)) * t.x;
    float r1 = f(a + n.x) + (f(a + n.x + 1u) - f(a + n.x)) * t.x;
    float r2 = f(b) + (f(b + 1u) - f(b)) * t.x;
    float r3 = f(b + n.x) + (f(b + n.x + 1u) - f(b + n.x)) * t.x;
    float s = r0 + (r1 - r0) * t.y;
    float u = r2 + (r3 - r2) * t.y;
    return s + (u - s) * t.z;
}

/// In the cloud's own places.
vec3 own_place(uint h, vec3 p) { return (p - air.cloud[h].lo) / air.cloud[h].step; }
float softly(uint h, vec3 p) { return eighth(air.cloud[h].soft, air.cloud[h].soft_n, (p - air.cloud[h].lo) / (air.cloud[h].step * 2.) - 0.5); }
float finely(uint h, vec3 q) { return eighth(air.cloud[h].thick, air.cloud[h].n, q - 0.5); }

/// How far on along the ray the next block begins; less than nought where there is something near.
float empty(uint h, vec3 p, vec3 per) {
    vec3 q = own_place(h, p) / BLOCK;
    uvec3 wide_ = air.cloud[h].wide;
    uvec3 i = min(to_uvec3(max(q, vec3(0.))), wide_ - 1u);
    if (f(air.cloud[h].blocks + i.x + wide_.x * (i.y + wide_.y * i.z)) > 1e-3) { return -1.; }
    float step_ = air.cloud[h].step;
    vec3 to = max(mix(q - vec3(i), vec3(i) + 1. - q, greaterThanEqual(per, vec3(0.))), vec3(0.)) * BLOCK * step_ * abs(per);
    return max(min(to.x, min(to.y, to.z)), step_ * 0.5);
}

vec3 per_way(vec3 d) { return 1. / mix(d, vec3(1e-9), lessThan(abs(d), vec3(1e-9))); }

float cloud_lets(uint h, vec3 o, vec3 d, float far) {
    vec2 s = boxed(air.cloud[h].lo, air.cloud[h].hi, o, d, far);
    if (s.y <= s.x) { return 1.; }
    vec3 per = per_way(d);
    float much = air.cloud[h].much;
    float step_ = air.cloud[h].step * 3.;
    float most_ = 9. / max(much, 1e-9);
    float x = s.x;
    float sum = 0.;
    for (uint turns = 0u; turns < 8192u && x < s.y && sum < most_; turns++) {
        float on = empty(h, o + d * (x + step_ * 0.01), per);
        if (on >= 0.) { x += on; continue; }
        float go = max(min(step_, s.y - x), x * 2.4e-7);
        sum += softly(h, o + d * (x + go * 0.5)) * go;
        x += go;
    }
    return exp(-sum * much);
}

/// Its own light at a place, a metre of it.
vec3 burns(uint h, vec3 q, float thick) {
    if (air.cloud[h].heat == NONE) { return vec3(0.); }
    float x = eighth(air.cloud[h].heat, air.cloud[h].n, q - 0.5);
    float hot = clamp((x - 0.45) / 0.5, 0., 1.);
    float warm = clamp((x - 0.10) / 0.4, 0., 1.);
    return (air.cloud[h].hot * (hot * hot * 1.6) + air.cloud[h].warm * (warm * warm * (1. - hot * 0.5))) * (air.cloud[h].glow * air.cloud[h].much * thick);
}

/// How much of a light gets from one end to the other.
float air_lets(vec3 o, vec3 d, float far) {
    float k = 1.;
    if (air.layers > 0u) { k = haze_lets(o, d, far); }
    for (uint h = 0u; h < air.hung; h++) { k *= cloud_lets(h, o, d, far); }
    return k;
}

// ------------------------------------------------------------------ the eye's net

/// Where a place is in the eye's picture, and how deep.
vec3 seen_at(vec3 p) {
    vec3 q = p - S.at;
    float deep = -dot(q, S.back);
    vec2 x = vec2(dot(q, S.right), dot(q, S.up));
    if (S.flat_ == 0u) { x /= max(deep, 1e-9); }
    vec2 u = (x - S.off) / S.sees;
    return vec3((u.x + 1.) / 2., (1. - u.y) / 2., deep);
}

/// All that the haze sends from before `p`, and how much of what is at `p` gets through it.
vec4 net_at(vec3 p) {
    vec3 q = seen_at(p);
    return placed_in(air.net, uvec3(air.net_n.xy, air.net_n.z + 1u), vec3(q.xy * vec2(air.net_n.xy), (q.z - air.net_near) / (air.net_far - air.net_near) * float(air.net_n.z) + 0.5));
}

// ------------------------------------------------------------------ along a ray

/// Who asks: the eye; a path, by what of a fire it is to count (nothing, all, its share); the air itself.
const uint WHO_EYE = 0u;
const uint WHO_NONE = 1u;
const uint WHO_ALL = 2u;
const uint WHO_SHARE = 3u;
const uint WHO_SELF = 4u;

struct Along { float lets; vec3 light; vec3 fire; };

/// The chance of each part of a cloud's fire being aimed for from where the path last was.
float[8][8] picks = {};

float fire_chance(uint at, uint h, vec3 q);
float fire_deep(uint at);
void weigh_last();
float[8] fire_picks(uint at, vec3 p);
/// Along a ray: what gets through, and the light the air sends along it. `u` shifts where it looks.
Along along(vec3 o, vec3 d, float far, uint who, float u) {
    Along out_ = Along(1., vec3(0.), vec3(0.));
    vec2 hazy = vec2(1., 0.);
    if (air.layers > 0u) { hazy = balled(air.mid, air.reach, o, d, far); }
    bool has_haze = hazy.y > hazy.x;
    float x = mix(FAR, hazy.x, has_haze);
    float end = mix(0., hazy.y, has_haze);
    vec2[8] spans = {};
    bool any_ = false;
    for (uint h = 0u; h < air.hung; h++) {
        vec2 s = boxed(air.cloud[h].lo, air.cloud[h].hi, o, d, far);
        spans[h] = s;
        if (s.y > s.x) { x = min(x, s.x); end = max(end, s.y); any_ = true; }
    }
    if (x >= end) { return out_; }
    bool eye = who == WHO_EYE;
    // The eye's way through the haze is known already, all of it from any place to any other.
    bool net = eye && has_haze && has(NET);
    vec4 known_ = vec4(0., 0., 0., 1.);
    float from_ = 1.;
    if (net) {
        known_ = net_at(o + d * x);
        from_ = max(known_.w, 1e-4);
        if (!any_) {
            vec4 k = net_at(o + d * end);
            return Along(min(k.w / from_, 1.), max((k.xyz - known_.xyz) / from_, vec3(0.)), vec3(0.));
        }
    }
    if (who == WHO_SHARE && any_) {
        weigh_last();
        for (uint h = 0u; h < air.hung; h++) {
            if (spans[h].y > spans[h].x && air.cloud[h].light != 0u) { picks[h] = fire_picks(air.cloud[h].flame, t.last_p); }
        }
    }
    vec3 per = per_way(d);
    // Of the haze this far at a time, of a cloud a place at a time.
    float long_ = mix(mix(end - x, (hazy.y - hazy.x) / 6., has_haze), end - x, net);
    float first = u;
    // How much the clouds alone let through: what the net knows has the haze's own part in it.
    float clouds = 1.;
    for (uint turns = 0u; turns < 8192u && x < end && out_.lets > 2e-3; turns++) {
        float go = long_ * mix(1., max(first, 0.05), first < 1. && !net);
        uint inside_ = 0u;
        for (uint h = 0u; h < air.hung; h++) {
            vec2 s = spans[h];
            if (s.y <= s.x) { continue; }
            float step_ = air.cloud[h].step;
            if (x < s.x - 1e-6 * step_) { go = min(go, s.x - x); } else if (x < s.y) {
                float on = empty(h, o + d * (x + step_ * 0.01), per);
                if (on >= 0.) { go = min(go, on); } else {
                    float each = step_ * mix(4., 1.25, eye);
                    go = min(min(go, mix(each, each * max(first, 0.05), first < 1.)), max(s.y - x, step_ * 0.05));
                    inside_ |= 1u << h;
                }
            }
        }
        first = 1.;
        // Never less than a number so far out can tell from none: a ray that only just touched the haze stood still here for
        // good, and the card with it.
        go = max(min(go, end - x), max(1e-7, x * 2.4e-7));
        vec3 p_ = o + d * (x + go * 0.5);
        x += go;
        float stops = 0.;
        vec3 gives = vec3(0.);
        vec3 fires = vec3(0.);
        if (!net && has_haze && x - go * 0.5 >= hazy.x && x - go * 0.5 <= hazy.y) {
            float k = within(p_);
            if (k > 0.) {
                vec3 l = room_at(air.lamps, p_) + room_at(air.rest, p_);
                for (uint y = 0u; y < air.layers; y++) {
                    float s_ = k * layer_at(y, p_);
                    stops += s_;
                    gives += s_ * layer_color(y, p_) * l;
                }
            }
        }
        for (uint h = 0u; h < air.hung && inside_ != 0u; h++) {
            if ((inside_ & (1u << h)) == 0u) { continue; }
            vec3 q = own_place(h, p_);
            float thick = 0.;
            if (eye) { thick = finely(h, q); } else { thick = softly(h, p_); }
            if (thick <= 1e-5) { continue; }
            float s_ = thick * air.cloud[h].much;
            vec3 l = room_at(air.cloud[h].rest, p_);
            if (eye) { l += room_at(air.cloud[h].eye, p_); } else { l += room_at(air.cloud[h].lamps, p_); }
            stops += s_;
            gives += s_ * air.cloud[h].color * l;
            if (air.cloud[h].glow > 0.) {
                if (eye) { gives += burns(h, q, thick); }
                else if (who == WHO_ALL || (who == WHO_SHARE && air.cloud[h].light == 0u)) { fires += burns(h, q, thick); }
                else if (who == WHO_SHARE) {
                    // The chance of having aimed for this very place, against that of having come by it.
                    float on = x - go * 0.5;
                    float a = odds[air.cloud[h].light - 1u] * fire_chance(air.cloud[h].flame, h, p_) * on * on;
                    float b = t.last_pdf / fire_deep(air.cloud[h].flame);
                    fires += burns(h, q, thick) * (b * b / max(a * a + b * b, 1e-30));
                }
            }
        }
        float left = exp(-stops * go);
        if (stops > 0.) {
            float k = out_.lets * (1. - left) / stops;
            out_.light += gives * k;
            out_.fire += fires * k;
        }
        if (net) {
            vec4 k = net_at(o + d * x);
            out_.light += max(k.xyz - known_.xyz, vec3(0.)) * (clouds * (1. + left) * 0.5 / from_);
            known_ = k;
            clouds *= left;
            out_.lets = clouds * min(k.w / from_, 1.);
        } else { out_.lets *= left; }
    }
    return out_;
}

float limit();
/// What the path meets in the air before `far`: it is dimmed by it, and given its light.
void air_met(float far) {
    uint who = WHO_SHARE;
    if (is(EYE)) { who = WHO_EYE; } else if (!is(LAST)) { who = WHO_ALL; } else if (is(THROUGH)) { who = mix(WHO_NONE, WHO_ALL, has(CAUSTICS)); }
    Along w = along(t.o, t.d, far, who, one());
    if (any(notEqual(w.fire, vec3(0.)))) {
        vec3 l = t.keep * w.fire;
        brought.light += mix(l, dimmed(l, limit()), bvec3(t.bounced > 1u || (t.bounced == 1u && is(THROUGH))));
    }
    vec3 l = t.keep * w.light;
    if (is(EYE)) { brought.air += l; } else { brought.light += dimmed(l, limit()); }
    t.keep *= w.lets;
    t.veil *= w.lets;
}

// ------------------------------------------------------------------ fire as a light

// In `heap` (`Flame::words`): where it begins (3), how wide a place is, places each way (3), how deep it is, how many
// parts, how far on the chance and the part of each place of its box lie, and what burns; then each part: its middle (3), how
// wide it is squared, what it gives, and from where to where its places go.
const uint PART = 12u;
const uint PART_WORDS = 8u;
float fire_deep(uint at) { return f(at + 7u); }
/// How much of what a place so far off gives counts: a flame shown darker than it lights is soft near by.
float fire_counts(uint at, float far) { float soft = f(at + 11u); return mix(1., far * far / (far * far + soft), soft > 0.); }

float fire_worth(uint at, vec3 p, vec4 n) {
    float sum = 0.;
    for (uint k = 0u; k < heap[at + 8u]; k++) {
        uint a = at + PART + k * PART_WORDS;
        vec3 to = f3(a) - p;
        float r2 = f(a + 3u);
        float d2 = dot(to, to);
        sum += f(a + 4u) / (d2 + r2) * mix(1., clamp((dot(to, n.xyz) + 2. * sqrt(r2)) / sqrt(d2 + r2), 0., 1.), n.w != 0.);
    }
    return sum;
}

float[8] fire_picks(uint at, vec3 p) {
    float[8] o = {};
    float sum = 0.;
    for (uint k = 0u; k < heap[at + 8u]; k++) {
        uint a = at + PART + k * PART_WORDS;
        vec3 to = f3(a) - p;
        o[k] = f(a + 4u) / (dot(to, to) + f(a + 3u));
        sum += o[k];
    }
    for (uint k = 0u; k < 8u; k++) { o[k] /= max(sum, 1e-30); }
    return o;
}

/// The chance of a point in it, by a cubic metre, from where its parts have those of `picks`.
float fire_chance(uint at, uint h, vec3 q) {
    vec3 i = (q - f3(at)) / f(at + 3u);
    uvec3 n = uvec3(heap[at + 4u], heap[at + 5u], heap[at + 6u]);
    if (any(not((greaterThanEqual(i, vec3(0.))))) || any(not((lessThan(i, vec3(n)))))) { return 0.; }
    uvec3 k = to_uvec3(i);
    uint a = at + heap[at + 9u] + (k.x + n.x * (k.y + n.y * k.z)) * 2u;
    return picks[h][heap[a + 1u]] * f(a);
}

Aim fire_aim(uint at, vec3 p, vec2 u) {
    Aim o = {};
    float[8] odds_ = fire_picks(at, p);
    uint parts = heap[at + 8u];
    float x = u.x;
    uint k = 0u;
    while (k + 1u < parts && x >= odds_[k]) { x -= odds_[k]; k += 1u; }
    uint a = at + PART + k * PART_WORDS;
    // The part, the place in it and one way across that from the first number, by what is left of it each time.
    x = clamp(x / max(odds_[k], 1e-30), 0., 0.999999);
    uint from_ = heap[a + 5u];
    uint n = heap[a + 6u] - from_;
    // A place: where it begins (3), what a metre of it gives (3), what its part gives up to here, of all it does.
    uint places_ = at + heap[at + 10u] + from_ * 7u;
    uint lo = 0u;
    uint hi = n - 1u;
    while (lo < hi) { uint mid = (lo + hi) / 2u; if (f(places_ + mid * 7u + 6u) <= x) { lo = mid + 1u; } else { hi = mid; } }
    uint s_ = places_ + lo * 7u;
    float low = 0.;
    if (lo > 0u) { low = f(s_ - 1u); }
    float along_ = clamp((x - low) / max(f(s_ + 6u) - low, 1e-12), 0., 1.);
    float y = u.y * 256.;
    vec3 q = f3(s_) + vec3(along_, fract(y), (floor(y) + 0.5) / 256.) * f(at + 3u);
    vec3 to = q - p;
    o.far = length(to);
    o.ok = o.far > 1e-9;
    o.way = to / max(o.far, 1e-12);
    o.glow = f3(s_ + 3u);
    o.pdf = odds_[k] * lum(o.glow) / max(f(a + 4u), 1e-30) * o.far * o.far;
    o.glow *= fire_counts(at, o.far);
    o.deep = fire_deep(at);
    return o;
}
