// What lights a picture, and how it is aimed for (light.rs).

struct Lamp {
    at: vec3f, kind: u32,
    glow: vec3f, flags: u32,
    a: vec3f, r: f32,
    b: vec3f, inner: f32,
    n: vec3f, outer: f32,
    area: f32, gobo: u32, wide: f32, fire: u32,
}
@group(0) @binding(6) var<storage, read> lamps: array<Lamp>;
const RECT = 0u;
const DISC = 1u;
const BALL = 2u;
const SPOT = 3u;
const SUN = 4u;
const FIRE = 5u;
const LAMP_SEEN = 1u;
const GHOST = 2u;

const MOST_LIGHTS = 32u;

/// The chance of each light being aimed for from one place: lamps, then what glows, then the world.
var<private> odds: array<f32, 32>;

struct Aim {
    ok: bool, way: vec3f, far: f32, glow: vec3f, pdf: f32, sole: bool, deep: f32,
    /// It is on a surface that glows.
    on: bool,
}

fn gap(t: f32, a: f32, b: f32) -> f32 { return clamp((t - a) / 0.05, 0., 1.) * clamp((b - t) / 0.05, 0., 1.); }

fn gobo(kind: u32, x: f32, y: f32) -> f32 {
    switch kind {
        case 1u: { return (gap(x, -0.52, -0.04) + gap(x, 0.04, 0.52)) * (gap(y, -0.78, -0.30) + gap(y, -0.22, 0.26) + gap(y, 0.34, 0.80)); }
        case 2u: { let t = fract(y * 3.5); return clamp((t - 0.05) / 0.12, 0., 1.) * clamp((0.62 - t) / 0.12, 0., 1.); }
        case 3u: { let s = sin(6.3 * x + 2.1 * sin(4.7 * y + 0.6)) + sin(8.1 * y + 1.7 * sin(5.9 * x + 1.3)) + 0.6 * sin(14. * x + 11. * y); return clamp((s - 0.25) / 0.35, 0., 1.); }
        case 4u: { let a = atan2(y, x); let s = sin(5. * a + 0.7) + 0.8 * sin(11. * a + 2.1) + 0.6 * sin(17. * a); return clamp((s - 0.15) / 0.5, 0., 1.); }
        default: { return 1.; }
    }
}

/// How much of a spot's light goes along `way` (away from the place lit).
fn beam(l: Lamp, way: vec3f) -> f32 {
    if l.kind != SPOT { return 1.; }
    let c = -dot(way, l.n);
    var t = clamp((c - l.outer) / max(l.inner - l.outer, 1e-4), 0., 1.);
    t = t * t * (3. - 2. * t);
    if l.gobo == 0u || t <= 0. { return t; }
    let wide = max(c, 1e-4) * sqrt(max(1. - l.outer * l.outer, 1e-6)) / max(l.outer, 1e-4);
    return t * gobo(l.gobo, -dot(way, l.a) / wide, -dot(way, l.b) / wide);
}

/// How bright a place `q` from its middle is over how bright it is on the whole (light.rs, `Light::face`).
fn fall(x: f32) -> f32 { return clamp((1. - abs(x)) / 0.65, 0., 1.); }
/// A place from -1 to 1 made one that lies as often anywhere as a lamp is bright there.
fn fallen(x: f32) -> f32 {
    let m = abs(x) * 0.675;
    return sign(x) * select(1. - 0.65 * sqrt(max(1. - (m - 0.35) / 0.325, 0.)), m, m < 0.35);
}
fn face(l: Lamp, q: vec3f) -> f32 {
    if (l.flags & LAMP_SEEN) != 0u { return 1.; }
    if l.kind == RECT { return fall(dot(q, l.a) / dot(l.a, l.a)) * fall(dot(q, l.b) / dot(l.b, l.b)) / (0.675 * 0.675); }
    if l.kind == DISC { return fall(length(q) / l.r) / 0.49083; }
    return 1.;
}

/// How far along `way` it is met; less than nought where it is not.
fn meets(l: Lamp, p: vec3f, way: vec3f) -> f32 {
    let to = l.at - p;
    switch l.kind {
        case RECT, DISC: {
            let c = dot(way, l.n);
            if c > -1e-6 { return -1.; }
            let t = dot(to, l.n) / c;
            if t <= 0. { return -1.; }
            let q = way * t - to;
            if l.kind == DISC { return select(-1., t, dot(q, q) <= l.r * l.r); }
            return select(-1., t, abs(dot(q, l.a)) <= dot(l.a, l.a) && abs(dot(q, l.b)) <= dot(l.b, l.b));
        }
        case BALL, SPOT: {
            let b = dot(to, way);
            let q = to - way * b;
            let h = l.r * l.r - dot(q, q);
            if h < 0. { return -1.; }
            let k = sqrt(h);
            return select(-1., b - k, b > k);
        }
        case SUN: { return select(-1., FAR, dot(way, l.at) >= 1. - l.wide); }
        default: { return -1.; }
    }
}

/// One less the cosine of the edge of a ball `r` wide from `d2` (squared) away.
fn rim(r: f32, d2: f32) -> f32 {
    let sin2 = min(r * r / d2, 1.);
    return select(1. - sqrt(max(1. - sin2, 0.)), sin2 / 2., sin2 < 1e-4);
}

fn chance(l: Lamp, p: vec3f, way: vec3f, far: f32) -> f32 {
    switch l.kind {
        case RECT, DISC: {
            let even = far * far / max(-dot(way, l.n) * l.area, 1e-12);
            return select(even, even * face(l, p + way * far - l.at), l.kind == RECT);
        }
        case BALL, SPOT: { let to = l.at - p; return 1. / max(TAU * rim(l.r, dot(to, to)), 1e-12); }
        case SUN: { return 1. / max(TAU * l.wide, 1e-12); }
        default: { return 0.; }
    }
}

/// About how much light it can give `p`, whose surface faces `n.xyz`, or every way where `n.w` is nought.
fn worth(l: Lamp, p: vec3f, n: vec4f) -> f32 {
    let b = lum(l.glow);
    let turned_ = n.w != 0.;
    if l.kind == SUN {
        let flat_ = PI * l.wide * (2. - l.wide);
        let c = select(1., dot(n.xyz, l.at), turned_);
        return select(b * flat_ * max(c, 0.1), 0., c < -sqrt(l.wide * (2. - l.wide)));
    }
    if l.kind == FIRE { return fire_worth(l.fire, p, n); }
    let to = l.at - p;
    let d2 = dot(to, to);
    let d = max(sqrt(d2), 1e-9);
    if l.kind == SPOT {
        let c = -dot(to, l.n) / d;
        return select(b * PI * l.r * l.r / max(d2, l.r * l.r), 0., c < l.outer - l.r / d);
    }
    let faces = l.kind != BALL;
    let c = -dot(to, l.n);
    let on = dot(to, n.xyz);
    if (faces && c <= 0.) || (turned_ && on < -l.r) { return 0.; }
    let slant_ = select(1., max(c / d, 0.05), faces);
    let much = select(1., clamp(on / d + l.r / d, 0.05, 1.), turned_);
    return b * l.area * slant_ / (d2 + l.r * l.r) * much;
}

fn aim_lamp(l: Lamp, p: vec3f, u: vec2f) -> Aim {
    var o: Aim;
    o.glow = l.glow;
    o.sole = (l.flags & GHOST) != 0u;
    switch l.kind {
        case RECT, DISC: {
            var q: vec3f;
            if l.kind == RECT {
                // More often where it is brighter, so that what it lights is no noisier for that.
                var k = u * 2. - 1.;
                if (l.flags & LAMP_SEEN) == 0u { k = vec2f(fallen(k.x), fallen(k.y)); }
                q = l.at + l.a * k.x + l.b * k.y;
            } else {
                let e = frame(l.n);
                let k = disc(u) * l.r;
                q = l.at + e.a * k.x + e.b * k.y;
            }
            let on = face(l, q - l.at);
            o.glow *= on;
            let to = q - p;
            let d2 = dot(to, to);
            o.far = sqrt(d2);
            o.way = to / max(o.far, 1e-12);
            let c = -dot(o.way, l.n);
            o.ok = c > 1e-5 && on > 1e-4;
            o.pdf = d2 / (c * l.area) * select(1., on, l.kind == RECT);
        }
        case BALL, SPOT: {
            let to = l.at - p;
            let d = length(to);
            if d <= l.r { return o; }
            let z = to / d;
            let down = rim(l.r, d * d);
            let w = coned(down, u);
            let e = frame(z);
            o.way = normalize(e.a * w.x + e.b * w.y + z * w.z);
            let t = meets(l, p, o.way);
            o.far = select(t, d, t < 0.);
            o.glow = l.glow * beam(l, o.way);
            o.pdf = 1. / max(TAU * down, 1e-12);
            o.ok = true;
        }
        case SUN: {
            let w = coned(l.wide, u);
            let e = frame(l.at);
            o.way = normalize(e.a * w.x + e.b * w.y + l.at * w.z);
            o.far = FAR;
            o.pdf = 1. / max(TAU * l.wide, 1e-12);
            o.sole = false;
            o.ok = true;
        }
        default: { return fire_aim(l.fire, p, u); }
    }
    return o;
}

// ------------------------------------------------------------------ the world

fn way_of(u: f32, v: f32) -> vec3f { let a = u * TAU; let b = v * PI; return vec3f(-sin(a) * sin(b), -cos(a) * sin(b), cos(b)); }

fn world_place(d: vec3f) -> vec2f {
    return vec2f(fract(atan2(-d.x, -d.y) / TAU + S.world_turn), acos(clamp(d.z, -1., 1.)) / PI);
}

fn see_world(d: vec3f) -> vec3f {
    if has(EVEN) { return S.world_even; }
    let q = world_place(d);
    let wide = i32(S.world_wide);
    let x = q.x * f32(wide) - 0.5;
    let y = clamp(q.y * f32(S.world_high) - 0.5, 0., f32(S.world_high) - 1.);
    let i = floor(x);
    let j = u32(y);
    let t = vec2f(x - i, y - f32(j));
    let x0 = u32((i32(i) + wide) % wide);
    let x1 = u32((i32(i) + 1) % wide);
    let r0 = S.world_px + j * u32(wide) * 3u;
    let r1 = S.world_px + min(j + 1u, S.world_high - 1u) * u32(wide) * 3u;
    return mix(mix(f3(r0 + x0 * 3u), f3(r0 + x1 * 3u), t.x), mix(f3(r1 + x0 * 3u), f3(r1 + x1 * 3u), t.x), t.y);
}

/// The first of `n` rising sums from `at` on that is over `x`.
fn first_over(at: u32, n: u32, x: f32) -> u32 {
    var lo = 0u;
    var hi = n - 1u;
    while lo < hi {
        let mid = (lo + hi) / 2u;
        if f(at + mid) <= x { lo = mid + 1u; } else { hi = mid; }
    }
    return lo;
}

fn by_angle(p: f32, v: f32) -> f32 { return p * f32(S.world_wide * S.world_high) / (2. * PI * PI * max(sin(v * PI), 1e-5)); }
fn step_of(at: u32, i: u32) -> f32 { if i == 0u { return f(at); } return f(at + i) - f(at + i - 1u); }

fn aim_world(u: vec2f) -> Aim {
    var o: Aim;
    o.ok = true;
    o.far = FAR;
    let y = first_over(S.world_cols, S.world_high, u.y);
    let py = step_of(S.world_cols, y);
    let fy = clamp((u.y - (f(S.world_cols + y) - py)) / max(py, 1e-12), 0., 0.9999);
    let row = S.world_rows + y * S.world_wide;
    let x = first_over(row, S.world_wide, u.x);
    let px = step_of(row, x);
    let fx = clamp((u.x - (f(row + x) - px)) / max(px, 1e-12), 0., 0.9999);
    let v = (f32(y) + fy) / f32(S.world_high);
    o.way = way_of((f32(x) + fx) / f32(S.world_wide) - S.world_turn, v);
    o.glow = see_world(o.way);
    o.pdf = by_angle(px * py, v);
    return o;
}

fn world_chance(d: vec3f) -> f32 {
    if has(EVEN) { return 1. / (4. * PI); }
    let q = world_place(d);
    let x = min(u32(q.x * f32(S.world_wide)), S.world_wide - 1u);
    let y = min(u32(q.y * f32(S.world_high)), S.world_high - 1u);
    return by_angle(step_of(S.world_cols, y) * step_of(S.world_rows + y * S.world_wide, x), q.y);
}

// ------------------------------------------------------------------ all of them

/// What glows, by its place in `heap`: its light, how large all of it is, its middle and reach, its triangles and their sums.
const GROUP = 12u;
fn group_at(g: u32) -> u32 { return S.groups + g * GROUP; }

fn count() -> u32 { return S.lights & 0xffffu; }
fn glows() -> u32 { return S.lights >> 16u; }

/// Fills `odds` for a place whose surface faces `n.xyz`, or every way where `n.w` is nought.
fn weigh_lights(p: vec3f, n: vec4f) {
    let lamps_ = count();
    let all = lamps_ + glows() + 1u;
    var sum = 0.;
    for (var i = 0u; i < lamps_; i++) {
        let x = worth(lamps[i], p, n);
        odds[i] = x;
        sum += x;
    }
    for (var i = 0u; i < glows(); i++) {
        let g = group_at(i);
        let to = f3(g + 4u) - p;
        let reach = f(g + 7u);
        let x = select(lum(f3(g)) * f(g + 3u) * 0.25 / max(dot(to, to) + reach * reach * 0.25, 1e-12), 0., n.w != 0. && dot(to, n.xyz) < -reach);
        odds[lamps_ + i] = x;
        sum += x;
    }
    // An even world is found as well by any way light goes on as by aiming for it.
    let world = select(S.world_mean * PI, 0., has(EVEN));
    odds[all - 1u] = world;
    sum += world;
    if sum > 0. {
        // None that could give anything is left to chance alone.
        let least = sum * 0.02;
        var whole = 0.;
        for (var i = 0u; i < all; i++) {
            if odds[i] > 0. { odds[i] = max(odds[i], least); whole += odds[i]; }
        }
        for (var i = 0u; i < all; i++) { odds[i] /= whole; }
    }
}

/// What hangs in the air is lit by what glows as if all of its picture were its mean.
var<private> by_mean: bool;

/// One of the lights by `odds`, and a place on it.
fn aim_at(p: vec3f, pick0: f32, u: vec2f) -> Aim {
    let lamps_ = count();
    let all = lamps_ + glows() + 1u;
    var pick = pick0;
    var i = all;
    for (var k = 0u; k < all; k++) {
        if odds[k] > 0. {
            i = k;
            if pick < odds[k] { break; }
            pick -= odds[k];
        }
    }
    var o: Aim;
    if i == all { return o; }
    let by = odds[i];
    if i == all - 1u {
        o = aim_world(u);
        o.pdf *= by;
        o.ok = o.pdf > 0.;
        return o;
    }
    if i < lamps_ {
        o = aim_lamp(lamps[i], p, u);
        o.pdf *= by;
        return o;
    }
    // The triangle and the place on it from the same pair, by what is left of the first number.
    let g = group_at(i - lamps_);
    let area = f(g + 3u);
    let x = u.x * area;
    let sums = heap[g + 10u];
    let k = first_over(sums, heap[g + 8u], x);
    let own = step_of(sums, k);
    let left = clamp((x - (f(sums + k) - own)) / max(own, 1e-20), 0., 0.99999);
    let q = sqrt(left);
    let b = q * (1. - u.y);
    let c = q * u.y;
    let at = heap[g + 9u] + k * 2u;
    let inst = heap[at];
    let face = heap[at + 1u];
    let t = tri_now(inst, face);
    let to = t.a + (t.b - t.a) * b + (t.c - t.a) * c - p;
    let d2 = dot(to, to);
    o.far = sqrt(d2);
    o.way = to / max(o.far, 1e-12);
    let cos_ = abs(dot(o.way, unit(cross(t.b - t.a, t.c - t.a))));
    o.ok = cos_ > 1e-5;
    o.pdf = by * d2 / (cos_ * area) * shrunk(inst, face, t);
    o.on = true;
    o.glow = f3(g);
    let mat = mat_of(inst, insts[inst].id.x, face);
    if mats[mat].pics.w != NONE && !by_mean { o.glow = emits(mat, uv_at(Met(true, 0., b, c, inst, face, mat))); }
    return o;
}

/// How large a triangle was in the middle of the picture's time over how large it is now.
fn shrunk(inst: u32, face: u32, now: Tri) -> f32 {
    if !GOING || (insts[inst].id.w >> 8u) == 0u { return 1.; }
    let was = tri_of(inst, face, corners_of(inst, face));
    return length(cross(was.b - was.a, was.c - was.a)) / max(length(cross(now.b - now.a, now.c - now.a)), 1e-20);
}

/// The chance of having been aimed at a triangle of group `g`, met `far` along a way slanted `cos_` to it.
fn group_chance(g: u32, far: f32, cos_: f32) -> f32 {
    return odds[count() + g] * far * far / max(abs(cos_) * f(group_at(g) + 3u), 1e-12);
}
