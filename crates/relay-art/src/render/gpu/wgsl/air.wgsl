// What hangs in the air (volume.rs): haze in a ball about the subject, clouds in boxes of their own, and fire as a
// light (flame.rs). Surfaces know nothing of it: a path asks `air_met` what is on its way and `air_lets` how much of
// a light gets through. The light in it is found once a picture, by `mist.wgsl`, and lies in `rooms`.

/// Even places in the world, each with some light: where in `rooms` they begin, and how many each way.
struct Room { lo: vec3f, at: u32, per: vec3f, pad0: u32, n: vec3u, pad1: u32 }

struct Layer {
    color: vec3f, thick: f32,
    /// Its colour far off, and whether it has one.
    far: vec3f, turns: u32,
    low: vec2f, lies_low: u32, uneven: f32,
    billows: f32, seed: f32, pad0: u32, pad1: u32,
}

/// A cloud where it hangs. `thick`, `heat`, `soft` and `blocks` are lists in `heap`.
struct Hung {
    lo: vec3f, step: f32,
    hi: vec3f, much: f32,
    color: vec3f, ahead: f32,
    hot: vec3f, glow: f32,
    /// `light`: one more than which of the picture's lights its fire is.
    warm: vec3f, light: u32,
    n: vec3u, thick: u32,
    soft_n: vec3u, soft: u32,
    wide: vec3u, blocks: u32,
    heat: u32, flame: u32, pad0: u32, pad1: u32,
    eye: Room, lamps: Room, rest: Room,
}

/// The places light is worked out in, haze first and then each cloud: how many, where the new is put, where it is
/// evened out, and where what each of them sees lies.
struct Works { many: u32, new_: u32, other: u32, rays: u32 }

struct Air {
    mid: vec3f, reach: f32,
    from_: vec3f, long: f32,
    way: vec3f, ahead: f32,
    layers: u32, hung: u32, stir: u32, some: u32,
    /// The eye's own net through the haze.
    net_n: vec3u, net: u32,
    net_near: f32, net_far: f32, rays: u32, lights: u32,
    new_: u32, other: u32, pad0: u32, pad1: u32,
    lamps: Room, rest: Room,
    works: array<Works, 9>,
    layer: array<Layer, 8>,
    cloud: array<Hung, 8>,
}
@group(0) @binding(7) var<storage, read> air: Air;
@group(1) @binding(7) var<storage, read_write> rooms: array<vec4f>;

const CLOUDS = 8u;
const BLOCK = 8.;

/// Between the eight places round `q` (in places, the middle of one at a half).
fn placed_in(at: u32, n: vec3u, q0: vec3f) -> vec4f {
    let q = min(max(q0 - 0.5, vec3f(0.)), vec3f(n) - 1.001);
    let i = vec3u(q);
    let t = q - vec3f(i);
    let a = at + i.x + n.x * (i.y + n.y * i.z);
    let b = a + n.x * n.y;
    let near_ = lerp4(lerp4(rooms[a], rooms[a + 1u], t.x), lerp4(rooms[a + n.x], rooms[a + n.x + 1u], t.x), t.y);
    let far = lerp4(lerp4(rooms[b], rooms[b + 1u], t.x), lerp4(rooms[b + n.x], rooms[b + n.x + 1u], t.x), t.y);
    return lerp4(near_, far, t.z);
}
fn lerp4(a: vec4f, b: vec4f, t: f32) -> vec4f { return a + (b - a) * t; }
fn lerp3(a: vec3f, b: vec3f, t: f32) -> vec3f { return a + (b - a) * t; }

fn room_at(o: Room, p: vec3f) -> vec3f { return placed_in(o.at, o.n, (p - o.lo) * o.per).xyz; }
fn room_place(o: Room, i: u32) -> vec3f {
    let q = vec3u(i % o.n.x, i / o.n.x % o.n.y, i / (o.n.x * o.n.y));
    return o.lo + (vec3f(q) + 0.5) / o.per;
}

/// Where a ray goes in and out of a ball: nowhere when the second is not the larger.
fn balled(mid: vec3f, r_: f32, o: vec3f, d: vec3f, far: f32) -> vec2f {
    let to = mid - o;
    let b = dot(to, d);
    let q = to - d * b;
    let h = r_ * r_ - dot(q, q);
    if h <= 0. { return vec2f(1., 0.); }
    return vec2f(max(b - sqrt(h), 0.), min(b + sqrt(h), far));
}

// ------------------------------------------------------------------ haze

/// How much of it there is by how far from its middle.
fn within(p: vec3f) -> f32 {
    let q = p - air.mid;
    let k = max(1. - dot(q, q) / (air.reach * air.reach), 0.);
    return k * k;
}

fn layer_at(l: u32, p: vec3f) -> f32 {
    let thick = air.layer[l].thick;
    if air.layer[l].lies_low == 0u { return thick; }
    let low = air.layer[l].low;
    if p.z <= low.x { return thick; }
    return thick * exp(-(p.z - low.x) / low.y * 0.6931472);
}

fn layer_color(l: u32, p: vec3f) -> vec3f {
    let c = air.layer[l].color;
    if air.layer[l].turns == 0u { return c; }
    let t = clamp(dot(p - air.from_, air.way) / air.long, 0., 1.);
    return lerp3(c, air.layer[l].far, t * t * (3. - 2. * t));
}

fn stirred(p: vec3f) -> vec3f { return stir_at(air.stir, p); }
fn stir_at(at: u32, p: vec3f) -> vec3f {
    let q = max(p + 4096., vec3f(0.));
    let i = vec3u(q);
    let t = q - vec3f(i);
    let a = i & vec3u(31u);
    let b = (i + 1u) & vec3u(31u);
    let near_ = lerp3(lerp3(stir_of(at, a.x, a.y, a.z), stir_of(at, b.x, a.y, a.z), t.x), lerp3(stir_of(at, a.x, b.y, a.z), stir_of(at, b.x, b.y, a.z), t.x), t.y);
    let far = lerp3(lerp3(stir_of(at, a.x, a.y, b.z), stir_of(at, b.x, a.y, b.z), t.x), lerp3(stir_of(at, a.x, b.y, b.z), stir_of(at, b.x, b.y, b.z), t.x), t.y);
    return lerp3(near_, far, t.z);
}
fn stir_of(at: u32, x: u32, y: u32, z: u32) -> vec3f { return f3(at + (x + 32u * (y + 32u * z)) * 4u); }

/// Folded over itself: drifts and not spots.
fn billow(l: u32, p: vec3f) -> f32 {
    let uneven = air.layer[l].uneven;
    if uneven <= 0. { return 1.; }
    let k = 4. / air.layer[l].billows;
    let q = vec3f(p.x * k + air.layer[l].seed * 3.3, p.y * k, p.z * k * 1.4);
    let a = stirred(q);
    let b = stirred(vec3f(q.x * 1.9 + a.x * 0.7 + 5.2, q.y * 1.9 + a.y * 0.7, q.z * 1.9 + a.z * 0.7));
    let c = stirred(vec3f(q.x * 4.3 + b.x * 0.5, q.y * 4.3 + b.y * 0.5 + 3.1, q.z * 4.3));
    return max(1. + uneven * (a.z * 0.75 + b.x * 0.55 + c.y * 0.25), 0.04);
}

/// How thick all of it is at a place, billows left out.
fn even(p: vec3f) -> f32 {
    let k = within(p);
    if k <= 0. { return 0.; }
    var sum = 0.;
    for (var l = 0u; l < air.layers; l++) { sum += layer_at(l, p); }
    return k * sum;
}

const GAUSS = array<vec2f, 5>(vec2f(0.046910077, 0.11846344), vec2f(0.23076534, 0.23931434), vec2f(0.5, 0.28444445), vec2f(0.76923466, 0.23931434), vec2f(0.9530899, 0.11846344));

fn haze_lets(o: vec3f, d: vec3f, far: f32) -> f32 {
    let s = balled(air.mid, air.reach, o, d, far);
    if s.y <= s.x { return 1.; }
    var sum = 0.;
    for (var i = 0u; i < 5u; i++) { let g = GAUSS[i]; sum += even(o + d * (s.x + (s.y - s.x) * g.x)) * g.y; }
    return exp(-(s.y - s.x) * sum);
}

// ------------------------------------------------------------------ a cloud

fn eighth(at: u32, n: vec3u, q: vec3f) -> f32 {
    if any(!(q >= vec3f(0.))) || any(!(q < vec3f(n) - 1.)) { return 0.; }
    let i = vec3u(q);
    let t = q - vec3f(i);
    let a = at + i.x + n.x * (i.y + n.y * i.z);
    let b = a + n.x * n.y;
    let r0 = f(a) + (f(a + 1u) - f(a)) * t.x;
    let r1 = f(a + n.x) + (f(a + n.x + 1u) - f(a + n.x)) * t.x;
    let r2 = f(b) + (f(b + 1u) - f(b)) * t.x;
    let r3 = f(b + n.x) + (f(b + n.x + 1u) - f(b + n.x)) * t.x;
    let s = r0 + (r1 - r0) * t.y;
    let u = r2 + (r3 - r2) * t.y;
    return s + (u - s) * t.z;
}

/// In the cloud's own places.
fn own_place(h: u32, p: vec3f) -> vec3f { return (p - air.cloud[h].lo) / air.cloud[h].step; }
fn softly(h: u32, p: vec3f) -> f32 { return eighth(air.cloud[h].soft, air.cloud[h].soft_n, (p - air.cloud[h].lo) / (air.cloud[h].step * 2.) - 0.5); }
fn finely(h: u32, q: vec3f) -> f32 { return eighth(air.cloud[h].thick, air.cloud[h].n, q - 0.5); }

/// How far on along the ray the next block begins; less than nought where there is something near.
fn empty(h: u32, p: vec3f, per: vec3f) -> f32 {
    let q = own_place(h, p) / BLOCK;
    let wide_ = air.cloud[h].wide;
    let i = min(vec3u(max(q, vec3f(0.))), wide_ - 1u);
    if f(air.cloud[h].blocks + i.x + wide_.x * (i.y + wide_.y * i.z)) > 1e-3 { return -1.; }
    let step_ = air.cloud[h].step;
    let to = max(select(q - vec3f(i), vec3f(i) + 1. - q, per >= vec3f(0.)), vec3f(0.)) * BLOCK * step_ * abs(per);
    return max(min(to.x, min(to.y, to.z)), step_ * 0.5);
}

fn per_way(d: vec3f) -> vec3f { return 1. / select(d, vec3f(1e-9), abs(d) < vec3f(1e-9)); }

fn cloud_lets(h: u32, o: vec3f, d: vec3f, far: f32) -> f32 {
    let s = boxed(air.cloud[h].lo, air.cloud[h].hi, o, d, far);
    if s.y <= s.x { return 1.; }
    let per = per_way(d);
    let much = air.cloud[h].much;
    let step_ = air.cloud[h].step * 3.;
    let most_ = 9. / max(much, 1e-9);
    var x = s.x;
    var sum = 0.;
    for (var turns = 0u; turns < 8192u && x < s.y && sum < most_; turns++) {
        let on = empty(h, o + d * (x + step_ * 0.01), per);
        if on >= 0. { x += on; continue; }
        let go = max(min(step_, s.y - x), x * 2.4e-7);
        sum += softly(h, o + d * (x + go * 0.5)) * go;
        x += go;
    }
    return exp(-sum * much);
}

/// Its own light at a place, a metre of it.
fn burns(h: u32, q: vec3f, thick: f32) -> vec3f {
    if air.cloud[h].heat == NONE { return vec3f(0.); }
    let x = eighth(air.cloud[h].heat, air.cloud[h].n, q - 0.5);
    let hot = clamp((x - 0.45) / 0.5, 0., 1.);
    let warm = clamp((x - 0.10) / 0.4, 0., 1.);
    return (air.cloud[h].hot * (hot * hot * 1.6) + air.cloud[h].warm * (warm * warm * (1. - hot * 0.5))) * (air.cloud[h].glow * air.cloud[h].much * thick);
}

/// How much of a light gets from one end to the other.
fn air_lets(o: vec3f, d: vec3f, far: f32) -> f32 {
    var k = 1.;
    if air.layers > 0u { k = haze_lets(o, d, far); }
    for (var h = 0u; h < air.hung; h++) { k *= cloud_lets(h, o, d, far); }
    return k;
}

// ------------------------------------------------------------------ the eye's net

/// Where a place is in the eye's picture, and how deep.
fn seen_at(p: vec3f) -> vec3f {
    let q = p - S.at;
    let deep = -dot(q, S.back);
    var x = vec2f(dot(q, S.right), dot(q, S.up));
    if S.flat_ == 0u { x /= max(deep, 1e-9); }
    let u = (x - S.off) / S.sees;
    return vec3f((u.x + 1.) / 2., (1. - u.y) / 2., deep);
}

/// All that the haze sends from before `p`, and how much of what is at `p` gets through it.
fn net_at(p: vec3f) -> vec4f {
    let q = seen_at(p);
    return placed_in(air.net, vec3u(air.net_n.xy, air.net_n.z + 1u), vec3f(q.xy * vec2f(air.net_n.xy), (q.z - air.net_near) / (air.net_far - air.net_near) * f32(air.net_n.z) + 0.5));
}

// ------------------------------------------------------------------ along a ray

/// Who asks: the eye; a path, by what of a fire it is to count (nothing, all, its share); the air itself.
const WHO_EYE = 0u;
const WHO_NONE = 1u;
const WHO_ALL = 2u;
const WHO_SHARE = 3u;
const WHO_SELF = 4u;

struct Along { lets: f32, light: vec3f, fire: vec3f }

/// The chance of each part of a cloud's fire being aimed for from where the path last was.
var<private> picks: array<array<f32, 8>, 8>;

/// Along a ray: what gets through, and the light the air sends along it. `u` shifts where it looks.
fn along(o: vec3f, d: vec3f, far: f32, who: u32, u: f32) -> Along {
    var out_ = Along(1., vec3f(0.), vec3f(0.));
    var hazy = vec2f(1., 0.);
    if air.layers > 0u { hazy = balled(air.mid, air.reach, o, d, far); }
    let has_haze = hazy.y > hazy.x;
    var x = select(FAR, hazy.x, has_haze);
    var end = select(0., hazy.y, has_haze);
    var spans: array<vec2f, 8>;
    var any_ = false;
    for (var h = 0u; h < air.hung; h++) {
        let s = boxed(air.cloud[h].lo, air.cloud[h].hi, o, d, far);
        spans[h] = s;
        if s.y > s.x { x = min(x, s.x); end = max(end, s.y); any_ = true; }
    }
    if x >= end { return out_; }
    let eye = who == WHO_EYE;
    // The eye's way through the haze is known already, all of it from any place to any other.
    let net = eye && has_haze && has(NET);
    var known_ = vec4f(0., 0., 0., 1.);
    var from_ = 1.;
    if net {
        known_ = net_at(o + d * x);
        from_ = max(known_.w, 1e-4);
        if !any_ {
            let k = net_at(o + d * end);
            return Along(min(k.w / from_, 1.), max((k.xyz - known_.xyz) / from_, vec3f(0.)), vec3f(0.));
        }
    }
    if who == WHO_SHARE && any_ {
        weigh_last();
        for (var h = 0u; h < air.hung; h++) {
            if spans[h].y > spans[h].x && air.cloud[h].light != 0u { picks[h] = fire_picks(air.cloud[h].flame, t.last_p); }
        }
    }
    let per = per_way(d);
    // Of the haze this far at a time, of a cloud a place at a time.
    let long = select(select(end - x, (hazy.y - hazy.x) / 6., has_haze), end - x, net);
    var first = u;
    // How much the clouds alone let through: what the net knows has the haze's own part in it.
    var clouds = 1.;
    for (var turns = 0u; turns < 8192u && x < end && out_.lets > 2e-3; turns++) {
        var go = long * select(1., max(first, 0.05), first < 1. && !net);
        var inside_ = 0u;
        for (var h = 0u; h < air.hung; h++) {
            let s = spans[h];
            if s.y <= s.x { continue; }
            let step_ = air.cloud[h].step;
            if x < s.x - 1e-6 * step_ { go = min(go, s.x - x); } else if x < s.y {
                let on = empty(h, o + d * (x + step_ * 0.01), per);
                if on >= 0. { go = min(go, on); } else {
                    let each = step_ * select(4., 1.25, eye);
                    go = min(min(go, select(each, each * max(first, 0.05), first < 1.)), max(s.y - x, step_ * 0.05));
                    inside_ |= 1u << h;
                }
            }
        }
        first = 1.;
        // Never less than a number so far out can tell from none: a ray that only just touched the haze stood still here for
        // good, and the card with it.
        go = max(min(go, end - x), max(1e-7, x * 2.4e-7));
        let p_ = o + d * (x + go * 0.5);
        x += go;
        var stops = 0.;
        var gives = vec3f(0.);
        var fires = vec3f(0.);
        if !net && has_haze && x - go * 0.5 >= hazy.x && x - go * 0.5 <= hazy.y {
            let k = within(p_);
            if k > 0. {
                let l = room_at(air.lamps, p_) + room_at(air.rest, p_);
                for (var y = 0u; y < air.layers; y++) {
                    let s_ = k * layer_at(y, p_);
                    stops += s_;
                    gives += s_ * layer_color(y, p_) * l;
                }
            }
        }
        for (var h = 0u; h < air.hung && inside_ != 0u; h++) {
            if (inside_ & (1u << h)) == 0u { continue; }
            let q = own_place(h, p_);
            var thick: f32;
            if eye { thick = finely(h, q); } else { thick = softly(h, p_); }
            if thick <= 1e-5 { continue; }
            let s_ = thick * air.cloud[h].much;
            var l = room_at(air.cloud[h].rest, p_);
            if eye { l += room_at(air.cloud[h].eye, p_); } else { l += room_at(air.cloud[h].lamps, p_); }
            stops += s_;
            gives += s_ * air.cloud[h].color * l;
            if air.cloud[h].glow > 0. {
                if eye { gives += burns(h, q, thick); }
                else if who == WHO_ALL || (who == WHO_SHARE && air.cloud[h].light == 0u) { fires += burns(h, q, thick); }
                else if who == WHO_SHARE {
                    // The chance of having aimed for this very place, against that of having come by it.
                    let on = x - go * 0.5;
                    let a = odds[air.cloud[h].light - 1u] * fire_chance(air.cloud[h].flame, h, p_) * on * on;
                    let b = t.last_pdf / fire_deep(air.cloud[h].flame);
                    fires += burns(h, q, thick) * (b * b / max(a * a + b * b, 1e-30));
                }
            }
        }
        let left = exp(-stops * go);
        if stops > 0. {
            let k = out_.lets * (1. - left) / stops;
            out_.light += gives * k;
            out_.fire += fires * k;
        }
        if net {
            let k = net_at(o + d * x);
            out_.light += max(k.xyz - known_.xyz, vec3f(0.)) * (clouds * (1. + left) * 0.5 / from_);
            known_ = k;
            clouds *= left;
            out_.lets = clouds * min(k.w / from_, 1.);
        } else { out_.lets *= left; }
    }
    return out_;
}

/// What the path meets in the air before `far`: it is dimmed by it, and given its light.
fn air_met(far: f32) {
    var who = WHO_SHARE;
    if is(EYE) { who = WHO_EYE; } else if !is(LAST) { who = WHO_ALL; } else if is(THROUGH) { who = select(WHO_NONE, WHO_ALL, has(CAUSTICS)); }
    let w = along(t.o, t.d, far, who, one());
    if any(w.fire != vec3f(0.)) {
        let l = t.keep * w.fire;
        out.light += select(l, dimmed(l, limit()), t.bounced > 1u || (t.bounced == 1u && is(THROUGH)));
    }
    let l = t.keep * w.light;
    if is(EYE) { out.air += l; } else { out.light += dimmed(l, limit()); }
    t.keep *= w.lets;
    t.veil *= w.lets;
}

// ------------------------------------------------------------------ fire as a light

// In `heap` (`Flame::words`): where it begins (3), how wide a place is, places each way (3), how deep it is, how many
// parts, how far on the chance and the part of each place of its box lie, and what burns; then each part: its middle (3), how
// wide it is squared, what it gives, and from where to where its places go.
const PART = 12u;
const PART_WORDS = 8u;
fn fire_deep(at: u32) -> f32 { return f(at + 7u); }
/// How much of what a place so far off gives counts: a flame shown darker than it lights is soft near by.
fn fire_counts(at: u32, far: f32) -> f32 { let soft = f(at + 11u); return select(1., far * far / (far * far + soft), soft > 0.); }

fn fire_worth(at: u32, p: vec3f, n: vec4f) -> f32 {
    var sum = 0.;
    for (var k = 0u; k < heap[at + 8u]; k++) {
        let a = at + PART + k * PART_WORDS;
        let to = f3(a) - p;
        let r2 = f(a + 3u);
        let d2 = dot(to, to);
        sum += f(a + 4u) / (d2 + r2) * select(1., clamp((dot(to, n.xyz) + 2. * sqrt(r2)) / sqrt(d2 + r2), 0., 1.), n.w != 0.);
    }
    return sum;
}

fn fire_picks(at: u32, p: vec3f) -> array<f32, 8> {
    var o: array<f32, 8>;
    var sum = 0.;
    for (var k = 0u; k < heap[at + 8u]; k++) {
        let a = at + PART + k * PART_WORDS;
        let to = f3(a) - p;
        o[k] = f(a + 4u) / (dot(to, to) + f(a + 3u));
        sum += o[k];
    }
    for (var k = 0u; k < 8u; k++) { o[k] /= max(sum, 1e-30); }
    return o;
}

/// The chance of a point in it, by a cubic metre, from where its parts have those of `picks`.
fn fire_chance(at: u32, h: u32, q: vec3f) -> f32 {
    let i = (q - f3(at)) / f(at + 3u);
    let n = vec3u(heap[at + 4u], heap[at + 5u], heap[at + 6u]);
    if any(!(i >= vec3f(0.))) || any(!(i < vec3f(n))) { return 0.; }
    let k = vec3u(i);
    let a = at + heap[at + 9u] + (k.x + n.x * (k.y + n.y * k.z)) * 2u;
    return picks[h][heap[a + 1u]] * f(a);
}

fn fire_aim(at: u32, p: vec3f, u: vec2f) -> Aim {
    var o: Aim;
    let odds_ = fire_picks(at, p);
    let parts = heap[at + 8u];
    var x = u.x;
    var k = 0u;
    while k + 1u < parts && x >= odds_[k] { x -= odds_[k]; k += 1u; }
    let a = at + PART + k * PART_WORDS;
    // The part, the place in it and one way across that from the first number, by what is left of it each time.
    x = clamp(x / max(odds_[k], 1e-30), 0., 0.999999);
    let from_ = heap[a + 5u];
    let n = heap[a + 6u] - from_;
    // A place: where it begins (3), what a metre of it gives (3), what its part gives up to here, of all it does.
    let places_ = at + heap[at + 10u] + from_ * 7u;
    var lo = 0u;
    var hi = n - 1u;
    while lo < hi { let mid = (lo + hi) / 2u; if f(places_ + mid * 7u + 6u) <= x { lo = mid + 1u; } else { hi = mid; } }
    let s_ = places_ + lo * 7u;
    var low = 0.;
    if lo > 0u { low = f(s_ - 1u); }
    let along_ = clamp((x - low) / max(f(s_ + 6u) - low, 1e-12), 0., 1.);
    let y = u.y * 256.;
    let q = f3(s_) + vec3f(along_, fract(y), (floor(y) + 0.5) / 256.) * f(at + 3u);
    let to = q - p;
    o.far = length(to);
    o.ok = o.far > 1e-9;
    o.way = to / max(o.far, 1e-12);
    o.glow = f3(s_ + 3u);
    o.pdf = odds_[k] * lum(o.glow) / max(f(a + 4u), 1e-30) * o.far * o.far;
    o.glow *= fire_counts(at, o.far);
    o.deep = fire_deep(at);
    return o;
}
