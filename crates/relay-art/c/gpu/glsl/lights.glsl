// What lights a picture, and how it is aimed for (render/light.c).

struct Lamp {
    vec3 at; uint kind;
    vec3 glow; uint flags;
    vec3 a; float r;
    vec3 b; float inner;
    vec3 n; float outer;
    float area; uint gobo; float wide; uint fire;
};
layout(std430, set = 0, binding = 6) readonly buffer Lamps_ { Lamp lamps[]; };
const uint RECT = 0u;
const uint DISC = 1u;
const uint BALL = 2u;
const uint SPOT = 3u;
const uint SUN = 4u;
const uint FIRE = 5u;
const uint LAMP_SEEN = 1u;
const uint GHOST = 2u;

const uint MOST_LIGHTS = 32u;

/// The chance of each light being aimed for from one place: lamps, then what glows, then the world.
float[32] odds = {};

struct Aim {
    bool ok; vec3 way; float far; vec3 glow; float pdf; bool sole; float deep;
    /// It is on a surface that glows.
    bool on;
};

float gap(float t, float a, float b) { return clamp((t - a) / 0.05, 0., 1.) * clamp((b - t) / 0.05, 0., 1.); }

float gobo(uint kind, float x, float y) {
    switch (kind) {
        case 1u: { return (gap(x, -0.52, -0.04) + gap(x, 0.04, 0.52)) * (gap(y, -0.78, -0.30) + gap(y, -0.22, 0.26) + gap(y, 0.34, 0.80)); }
        case 2u: { float t = fract(y * 3.5); return clamp((t - 0.05) / 0.12, 0., 1.) * clamp((0.62 - t) / 0.12, 0., 1.); }
        case 3u: { float s = sin(6.3 * x + 2.1 * sin(4.7 * y + 0.6)) + sin(8.1 * y + 1.7 * sin(5.9 * x + 1.3)) + 0.6 * sin(14. * x + 11. * y); return clamp((s - 0.25) / 0.35, 0., 1.); }
        case 4u: { float a = atan(y, x); float s = sin(5. * a + 0.7) + 0.8 * sin(11. * a + 2.1) + 0.6 * sin(17. * a); return clamp((s - 0.15) / 0.5, 0., 1.); }
        default: { return 1.; }
    }
}

/// How much of a spot's light goes along `way` (away from the place lit).
float beam(Lamp l, vec3 way) {
    if (l.kind != SPOT) { return 1.; }
    float c = -dot(way, l.n);
    float t = clamp((c - l.outer) / max(l.inner - l.outer, 1e-4), 0., 1.);
    t = t * t * (3. - 2. * t);
    if (l.gobo == 0u || t <= 0.) { return t; }
    float wide = max(c, 1e-4) * sqrt(max(1. - l.outer * l.outer, 1e-6)) / max(l.outer, 1e-4);
    return t * gobo(l.gobo, -dot(way, l.a) / wide, -dot(way, l.b) / wide);
}

/// How bright a place `q` from its middle is over how bright it is on the whole (render/light.c).
float fall(float x) { return clamp((1. - abs(x)) / 0.65, 0., 1.); }
/// A place from -1 to 1 made one that lies as often anywhere as a lamp is bright there.
float fallen(float x) {
    float m = abs(x) * 0.675;
    return sign(x) * mix(1. - 0.65 * sqrt(max(1. - (m - 0.35) / 0.325, 0.)), m, m < 0.35);
}
float face(Lamp l, vec3 q) {
    if ((l.flags & LAMP_SEEN) != 0u) { return 1.; }
    if (l.kind == RECT) { return fall(dot(q, l.a) / dot(l.a, l.a)) * fall(dot(q, l.b) / dot(l.b, l.b)) / (0.675 * 0.675); }
    if (l.kind == DISC) { return fall(length(q) / l.r) / 0.49083; }
    return 1.;
}

/// How far along `way` it is met; less than nought where it is not.
float meets(Lamp l, vec3 p, vec3 way) {
    vec3 to = l.at - p;
    switch (l.kind) {
        case RECT: case DISC: {
            float c = dot(way, l.n);
            if (c > -1e-6) { return -1.; }
            float t = dot(to, l.n) / c;
            if (t <= 0.) { return -1.; }
            vec3 q = way * t - to;
            if (l.kind == DISC) { return mix(-1., t, dot(q, q) <= l.r * l.r); }
            return mix(-1., t, abs(dot(q, l.a)) <= dot(l.a, l.a) && abs(dot(q, l.b)) <= dot(l.b, l.b));
        }
        case BALL: case SPOT: {
            float b = dot(to, way);
            vec3 q = to - way * b;
            float h = l.r * l.r - dot(q, q);
            if (h < 0.) { return -1.; }
            float k = sqrt(h);
            return mix(-1., b - k, b > k);
        }
        case SUN: { return mix(-1., FAR, dot(way, l.at) >= 1. - l.wide); }
        default: { return -1.; }
    }
}

/// One less the cosine of the edge of a ball `r` wide from `d2` (squared) away.
float rim(float r, float d2) {
    float sin2 = min(r * r / d2, 1.);
    return mix(1. - sqrt(max(1. - sin2, 0.)), sin2 / 2., sin2 < 1e-4);
}

float chance(Lamp l, vec3 p, vec3 way, float far) {
    switch (l.kind) {
        case RECT: case DISC: {
            float even = far * far / max(-dot(way, l.n) * l.area, 1e-12);
            return mix(even, even * face(l, p + way * far - l.at), l.kind == RECT);
        }
        case BALL: case SPOT: { vec3 to = l.at - p; return 1. / max(TAU * rim(l.r, dot(to, to)), 1e-12); }
        case SUN: { return 1. / max(TAU * l.wide, 1e-12); }
        default: { return 0.; }
    }
}

float fire_worth(uint at, vec3 p, vec4 n);
/// About how much light it can give `p`, whose surface faces `n.xyz`, or every way where `n.w` is nought.
float worth(Lamp l, vec3 p, vec4 n) {
    float b = lum(l.glow);
    bool turned_ = n.w != 0.;
    if (l.kind == SUN) {
        float flat_ = PI * l.wide * (2. - l.wide);
        float c = mix(1., dot(n.xyz, l.at), turned_);
        return mix(b * flat_ * max(c, 0.1), 0., c < -sqrt(l.wide * (2. - l.wide)));
    }
    if (l.kind == FIRE) { return fire_worth(l.fire, p, n); }
    vec3 to = l.at - p;
    float d2 = dot(to, to);
    float d = max(sqrt(d2), 1e-9);
    if (l.kind == SPOT) {
        float c = -dot(to, l.n) / d;
        return mix(b * PI * l.r * l.r / max(d2, l.r * l.r), 0., c < l.outer - l.r / d);
    }
    bool faces = l.kind != BALL;
    float c = -dot(to, l.n);
    float on = dot(to, n.xyz);
    if ((faces && c <= 0.) || (turned_ && on < -l.r)) { return 0.; }
    float slant_ = mix(1., max(c / d, 0.05), faces);
    float much = mix(1., clamp(on / d + l.r / d, 0.05, 1.), turned_);
    return b * l.area * slant_ / (d2 + l.r * l.r) * much;
}

Aim fire_aim(uint at, vec3 p, vec2 u);
Aim aim_lamp(Lamp l, vec3 p, vec2 u) {
    Aim o = {};
    o.glow = l.glow;
    o.sole = (l.flags & GHOST) != 0u;
    switch (l.kind) {
        case RECT: case DISC: {
            vec3 q = vec3(0.);
            if (l.kind == RECT) {
                // More often where it is brighter, so that what it lights is no noisier for that.
                vec2 k = u * 2. - 1.;
                if ((l.flags & LAMP_SEEN) == 0u) { k = vec2(fallen(k.x), fallen(k.y)); }
                q = l.at + l.a * k.x + l.b * k.y;
            } else {
                Frame e = frame(l.n);
                vec2 k = disc(u) * l.r;
                q = l.at + e.a * k.x + e.b * k.y;
            }
            float on = face(l, q - l.at);
            o.glow *= on;
            vec3 to = q - p;
            float d2 = dot(to, to);
            o.far = sqrt(d2);
            o.way = to / max(o.far, 1e-12);
            float c = -dot(o.way, l.n);
            o.ok = c > 1e-5 && on > 1e-4;
            o.pdf = d2 / (c * l.area) * mix(1., on, l.kind == RECT);
            break;
}
        case BALL: case SPOT: {
            vec3 to = l.at - p;
            float d = length(to);
            if (d <= l.r) { return o; }
            vec3 z = to / d;
            float down = rim(l.r, d * d);
            vec3 w = coned(down, u);
            Frame e = frame(z);
            o.way = normalize(e.a * w.x + e.b * w.y + z * w.z);
            float t = meets(l, p, o.way);
            o.far = mix(t, d, t < 0.);
            o.glow = l.glow * beam(l, o.way);
            o.pdf = 1. / max(TAU * down, 1e-12);
            o.ok = true;
            break;
}
        case SUN: {
            vec3 w = coned(l.wide, u);
            Frame e = frame(l.at);
            o.way = normalize(e.a * w.x + e.b * w.y + l.at * w.z);
            o.far = FAR;
            o.pdf = 1. / max(TAU * l.wide, 1e-12);
            o.sole = false;
            o.ok = true;
            break;
}
        default: { return fire_aim(l.fire, p, u); }
    }
    return o;
}

// ------------------------------------------------------------------ the world

vec3 way_of(float u, float v) { float a = u * TAU; float b = v * PI; return vec3(-sin(a) * sin(b), -cos(a) * sin(b), cos(b)); }

vec2 world_place(vec3 d) {
    return vec2(fract(atan(-d.x, -d.y) / TAU + S.world_turn), acos(clamp(d.z, -1., 1.)) / PI);
}

vec3 see_world(vec3 d) {
    if (has(EVEN)) { return S.world_even; }
    vec2 q = world_place(d);
    int wide = int(S.world_wide);
    float x = q.x * float(wide) - 0.5;
    float y = clamp(q.y * float(S.world_high) - 0.5, 0., float(S.world_high) - 1.);
    float i = floor(x);
    uint j = to_uint(y);
    vec2 t = vec2(x - i, y - float(j));
    uint x0 = uint((to_int(i) + wide) % wide);
    uint x1 = uint((to_int(i) + 1) % wide);
    uint r0 = S.world_px + j * uint(wide) * 3u;
    uint r1 = S.world_px + min(j + 1u, S.world_high - 1u) * uint(wide) * 3u;
    return mix(mix(f3(r0 + x0 * 3u), f3(r0 + x1 * 3u), t.x), mix(f3(r1 + x0 * 3u), f3(r1 + x1 * 3u), t.x), t.y);
}

/// The first of `n` rising sums from `at` on that is over `x`.
uint first_over(uint at, uint n, float x) {
    uint lo = 0u;
    uint hi = n - 1u;
    while (lo < hi) {
        uint mid = (lo + hi) / 2u;
        if (f(at + mid) <= x) { lo = mid + 1u; } else { hi = mid; }
    }
    return lo;
}

float by_angle(float p, float v) { return p * float(S.world_wide * S.world_high) / (2. * PI * PI * max(sin(v * PI), 1e-5)); }
float step_of(uint at, uint i) { if (i == 0u) { return f(at); } return f(at + i) - f(at + i - 1u); }

Aim aim_world(vec2 u) {
    Aim o = {};
    o.ok = true;
    o.far = FAR;
    uint y = first_over(S.world_cols, S.world_high, u.y);
    float py = step_of(S.world_cols, y);
    float fy = clamp((u.y - (f(S.world_cols + y) - py)) / max(py, 1e-12), 0., 0.9999);
    uint row = S.world_rows + y * S.world_wide;
    uint x = first_over(row, S.world_wide, u.x);
    float px = step_of(row, x);
    float fx = clamp((u.x - (f(row + x) - px)) / max(px, 1e-12), 0., 0.9999);
    float v = (float(y) + fy) / float(S.world_high);
    o.way = way_of((float(x) + fx) / float(S.world_wide) - S.world_turn, v);
    o.glow = see_world(o.way);
    o.pdf = by_angle(px * py, v);
    return o;
}

float world_chance(vec3 d) {
    if (has(EVEN)) { return 1. / (4. * PI); }
    vec2 q = world_place(d);
    uint x = min(to_uint(q.x * float(S.world_wide)), S.world_wide - 1u);
    uint y = min(to_uint(q.y * float(S.world_high)), S.world_high - 1u);
    return by_angle(step_of(S.world_cols, y) * step_of(S.world_rows + y * S.world_wide, x), q.y);
}

// ------------------------------------------------------------------ all of them

/// What glows, by its place in `heap`: its light, how large all of it is, its middle and reach, its triangles and their sums.
const uint GROUP = 12u;
uint group_at(uint g) { return S.groups + g * GROUP; }

uint count() { return S.lights & 0xffffu; }
uint glows() { return S.lights >> 16u; }

/// Fills `odds` for a place whose surface faces `n.xyz`, or every way where `n.w` is nought.
void weigh_lights(vec3 p, vec4 n) {
    uint lamps_ = count();
    uint all = lamps_ + glows() + 1u;
    float sum = 0.;
    for (uint i = 0u; i < lamps_; i++) {
        float x = worth(lamps[i], p, n);
        odds[i] = x;
        sum += x;
    }
    for (uint i = 0u; i < glows(); i++) {
        uint g = group_at(i);
        vec3 to = f3(g + 4u) - p;
        float reach = f(g + 7u);
        float x = mix(lum(f3(g)) * f(g + 3u) * 0.25 / max(dot(to, to) + reach * reach * 0.25, 1e-12), 0., n.w != 0. && dot(to, n.xyz) < -reach);
        odds[lamps_ + i] = x;
        sum += x;
    }
    // An even world is found as well by any way light goes on as by aiming for it.
    float world = mix(S.world_mean * PI, 0., has(EVEN));
    odds[all - 1u] = world;
    sum += world;
    if (sum > 0.) {
        // None that could give anything is left to chance alone.
        float least = sum * 0.02;
        float whole = 0.;
        for (uint i = 0u; i < all; i++) {
            if (odds[i] > 0.) { odds[i] = max(odds[i], least); whole += odds[i]; }
        }
        for (uint i = 0u; i < all; i++) { odds[i] /= whole; }
    }
}

/// What hangs in the air is lit by what glows as if all of its picture were its mean.
bool by_mean = false;

float shrunk(uint inst, uint face, Tri now);
/// One of the lights by `odds`, and a place on it.
Aim aim_at(vec3 p, float pick0, vec2 u) {
    uint lamps_ = count();
    uint all = lamps_ + glows() + 1u;
    float pick = pick0;
    uint i = all;
    for (uint k = 0u; k < all; k++) {
        if (odds[k] > 0.) {
            i = k;
            if (pick < odds[k]) { break; }
            pick -= odds[k];
        }
    }
    Aim o = {};
    if (i == all) { return o; }
    float by = odds[i];
    if (i == all - 1u) {
        o = aim_world(u);
        o.pdf *= by;
        o.ok = o.pdf > 0.;
        return o;
    }
    if (i < lamps_) {
        o = aim_lamp(lamps[i], p, u);
        o.pdf *= by;
        return o;
    }
    // The triangle and the place on it from the same pair, by what is left of the first number.
    uint g = group_at(i - lamps_);
    float area = f(g + 3u);
    float x = u.x * area;
    uint sums = heap[g + 10u];
    uint k = first_over(sums, heap[g + 8u], x);
    float own = step_of(sums, k);
    float left = clamp((x - (f(sums + k) - own)) / max(own, 1e-20), 0., 0.99999);
    float q = sqrt(left);
    float b = q * (1. - u.y);
    float c = q * u.y;
    uint at = heap[g + 9u] + k * 2u;
    uint inst = heap[at];
    uint face = heap[at + 1u];
    Tri t = tri_now(inst, face);
    vec3 to = t.a + (t.b - t.a) * b + (t.c - t.a) * c - p;
    float d2 = dot(to, to);
    o.far = sqrt(d2);
    o.way = to / max(o.far, 1e-12);
    float cos_ = abs(dot(o.way, unit(cross(t.b - t.a, t.c - t.a))));
    o.ok = cos_ > 1e-5;
    o.pdf = by * d2 / (cos_ * area) * shrunk(inst, face, t);
    o.on = true;
    o.glow = f3(g);
    uint mat = mat_of(inst, insts[inst].id.x, face);
    if ((mats[mat].pics.w != NONE || (mats[mat].flags & HOLES) != 0u) && !by_mean) {
        vec2 uv = uv_at(Met(true, 0., b, c, inst, face, mat));
        o.glow = emits(mat, uv) * there(mat, uv);
    }
    return o;
}

/// How large a triangle was in the middle of the picture's time over how large it is now.
float shrunk(uint inst, uint face, Tri now) {
    if (!GOING || (insts[inst].id.w >> 8u) == 0u) { return 1.; }
    Tri was = tri_of(inst, face, corners_of(inst, face));
    return length(cross(was.b - was.a, was.c - was.a)) / max(length(cross(now.b - now.a, now.c - now.a)), 1e-20);
}

/// The chance of having been aimed at a triangle of group `g`, met `far` along a way slanted `cos_` to it.
float group_chance(uint g, float far, float cos_) {
    return odds[count() + g] * far * far / max(abs(cos_) * f(group_at(g) + 3u), 1e-12);
}
