// Hair as strands (hair.rs): parts of them in a tree of their own, met as slim cylinders, and what light does there. What
// has gone through other hairs first is reckoned, by how dense the hair is on the way.

const MASK_HAIR = 16u;
/// Words a part takes in its list, and a kind of hair in its own.
const HAIR_PART = 11u;
const KIND = 28u;
const DARKS = 40u;
const SLANTS = 12u;
const HAIR_IOR = 1.55;

/// Where the lists of a picture's hair lie, `S.hair` on: its parts, what each strand has of its own, its kinds, how dense
/// it is and how open, and what cells these go by.
fn hair_at(k: u32) -> u32 { return heap[S.hair + k]; }
/// How many boxes each part lies in, one behind another.
fn hair_cuts() -> u32 { return hair_at(12u); }
struct Cells { n: vec3u, lo: vec3f, wide: f32 }
fn cells() -> Cells { return Cells(vec3u(hair_at(5u), hair_at(6u), hair_at(7u)), f3(S.hair + 8u), f(S.hair + 11u)); }

/// A strand met: how far off, which, how far along it, how far from its middle to the side, the way it goes, and how thick.
struct Meets { ok: bool, t: f32, strand: u32, along: f32, h: f32, way: vec3f, wide: f32 }

/// Two ways across a ray.
fn across(d: vec3f) -> Frame {
    let u = unit(cross(d, select(vec3f(1., 0., 0.), vec3f(0., 0., 1.), abs(d.z) < 0.8)));
    return Frame(u, cross(d, u));
}

/// Where a ray passes a part by less than its width: how far off, how far along the part, how far to the side; nought or
/// less where it does not.
fn past(at: u32, o: vec3f, d: vec3f, e: Frame) -> vec3f {
    let a = f3(at) - o;
    let b = f3(at + 3u) - o;
    let wide_ = f(at + 6u);
    let p = vec2f(dot(a, e.a), dot(a, e.b));
    let q = vec2f(dot(b, e.a), dot(b, e.b)) - p;
    let s = clamp(-dot(p, q) / (dot(q, q) + 1e-20), 0., 1.);
    let g = p + q * s;
    let dist = dot(g, g);
    if !(dist < wide_ * wide_) { return vec3f(-1.); }
    let z = dot(a, d);
    return vec3f(z + (dot(b, d) - z) * s, s, sqrt(dist) / wide_ * select(-1., 1., p.x * q.y - p.y * q.x >= 0.));
}

/// A way laid down in 32 bits.
fn told_way(p: u32) -> vec3f {
    let q = vec2f(vec2i(vec2u(p >> 16u, p & 0xffffu)) - 32768) / 32767.;
    let z = 1. - abs(q.x) - abs(q.y);
    return unit(vec3f(select((1. - abs(q.yx)) * select(vec2f(-1.), vec2f(1.), q >= vec2f(0.)), q, z >= 0.), z));
}

fn hair_first(o: vec3f, d: vec3f, far: f32) -> Meets {
    let parts = hair_at(0u);
    if parts == NONE { return Meets(); }
    let e = across(d);
    let cuts = hair_cuts();
    var best = vec3f(min(far, 1e30), 0., 0.);
    var which = NONE;
    var q: ray_query;
    rayQueryInitialize(&q, tlas, RayDesc(0u, MASK_HAIR, 0., best.x, o, d));
    while rayQueryProceed(&q) {
        let c = rayQueryGetCandidateIntersection(&q);
        if c.kind != RAY_QUERY_INTERSECTION_AABB { continue; }
        let part = c.primitive_index / cuts;
        // Another box of the same one.
        if part == which { continue; }
        let m = past(parts + part * HAIR_PART, o, d, e);
        if m.x > 0. && m.x < best.x {
            best = m;
            which = part;
            rayQueryGenerateIntersection(&q, m.x);
        }
    }
    if which == NONE { return Meets(); }
    let at = parts + which * HAIR_PART;
    let id = heap[at + 7u];
    return Meets(true, best.x, id >> 12u, f32(id & 4095u) / 4095. + best.y * f(at + 10u), clamp(best.z, -0.999, 0.999), unit(mix(told_way(heap[at + 8u]), told_way(heap[at + 9u]), best.y)), f(at + 6u));
}

// ------------------------------------------------------------------ what a hair is like

struct Shade { color: vec3f, glow: vec3f }

fn ease(x: f32) -> f32 { let t = clamp(x, 0., 1.); return t * t * (3. - 2. * t); }

/// A strand's colour a share of the way from root to tip, and the light it gives itself (groom, `Look::at`).
fn look_at(strand: u32, u: f32) -> Shade {
    let own = hair_at(1u) + strand * 3u;
    let marks = heap[own];
    let k = kind_of(strand);
    let has_ = heap[k + 3u];
    var c = f3(k);
    // One of its own colour: the root of each part, in ten bits.
    let tone = heap[own + 2u];
    if tone != NONE { let t = vec3f(vec3u(tone, tone >> 10u, tone >> 20u) & vec3u(1023u)) / 1023.; c = t * t; }
    let banded = f(k + 26u);
    if banded > 0. {
        let b = mix(1., mix(1.28, 1., ease((u - 0.10) / 0.40)) * mix(1., 0.62, ease((u - 0.58) / 0.30)), banded);
        c = mix(c * b, vec3f(1.1, 1., 0.88) * lum(c) * b, 0.35 * banded * (1. - ease(u / 0.4)));
    }
    if (has_ & 1u) != 0u { c = mix(f3(k + 4u), c, ease((u - 0.04) / 0.42)); }
    if (has_ & 2u) != 0u { c = mix(c, f3(k + 8u), ease((u - 0.30) / 0.62)); }
    let streak = (marks & 0x10000u) != 0u;
    if (has_ & 4u) != 0u && streak { c = mix(c, f3(k + 12u), 0.25 + 0.75 * ease(u / 0.3)); }
    c = mix(c, vec3f(0.52, 0.50, 0.46), f32((marks >> 17u) & 0xffu) / 255.);
    var glow = vec3f(0.);
    if (has_ & 8u) != 0u { glow = f3(k + 16u) * (f(k + 19u) * select(0.12 * ease((u - 0.5) / 0.5), ease((u - 0.15) / 0.85), streak || (has_ & 4u) == 0u)); }
    return Shade(clamp(c * (f(own + 1u) * f(k + 7u)), vec3f(0.003), vec3f(0.95)), glow);
}

fn kind_of(strand: u32) -> u32 { return hair_at(2u) + (heap[hair_at(1u) + strand * 3u] & 0xffffu) * KIND; }

/// How much of a colour's strength one hair has of what a head of them is to have.
const STAIN = 0.84;

/// How dark a hair is within for hair like it to be seen in a colour.
fn darkness(kind: u32, c: vec3f) -> vec3f {
    let l = max(lum(c), 1e-6);
    let own = pow(max(c, vec3f(0.)) / l, vec3f(STAIN)) * l;
    let d = log(clamp(own * (0.6 + 0.4 * l), vec3f(0.002), vec3f(0.985))) / f(kind + 15u);
    return d * d;
}

/// How much light goes on ahead and comes back, and how far each strays, of a hair so dark met at so much of a slant.
fn spread_at(kind: u32, dark: f32, slant_: f32) -> vec4f {
    let x = (sqrt(dark * dark + 12. * dark) - dark) / 6. * f32(DARKS);
    let y = asin(min(abs(slant_), 1.)) / 1.45 * f32(SLANTS - 1u);
    let i = min(u32(x), DARKS - 2u);
    let j = min(u32(y), SLANTS - 2u);
    let at = heap[kind + 24u] + (j * DARKS + i) * 4u;
    return mix(mix(f4(at), f4(at + 4u), min(x - f32(i), 1.)), mix(f4(at + DARKS * 4u), f4(at + DARKS * 4u + 4u), min(x - f32(i), 1.)), min(y - f32(j), 1.));
}
fn f4(i: u32) -> vec4f { return vec4f(f(i), f(i + 1u), f(i + 2u), f(i + 3u)); }

/// What each hair leaves of the light that goes on through it, of each colour.
fn goes_on(kind: u32, dark: vec3f) -> vec3f { return vec3f(spread_at(kind, dark.x, 0.2).x, spread_at(kind, dark.y, 0.2).x, spread_at(kind, dark.z, 0.2).x); }

/// The same on its way to what lies under hair, half as strongly stained.
fn under(on: vec3f) -> vec3f { return mix(on, vec3f(lum(on)), 0.5) * 0.92; }

// ------------------------------------------------------------------ how many lie on a way

/// How many hairs a ray goes through; `luck`: where in the first cell it is looked.
fn hair_through(o0: vec3f, d: vec3f, far: f32, luck: f32) -> f32 {
    let g = cells();
    var a = 0.;
    var b = far;
    for (var k = 0u; k < 3u; k++) {
        if d[k] == 0. {
            if o0[k] < g.lo[k] || o0[k] > g.lo[k] + f32(g.n[k]) * g.wide { return 0.; }
            continue;
        }
        let x = (g.lo[k] - o0[k]) / d[k];
        let y = (g.lo[k] + f32(g.n[k]) * g.wide - o0[k]) / d[k];
        a = max(a, min(x, y));
        b = min(b, max(x, y));
    }
    if !(a < b) { return 0.; }
    // Looked at a little aside, another way each time, so that its cells do not show.
    let o = o0 + (fract(luck * vec3f(17.31, 43.73, 97.13)) - 0.5) * g.wide - g.lo;
    let at = hair_at(3u);
    var sum = 0.;
    var t = a + g.wide * luck;
    while t < b {
        let c = min(vec3u(max((o + d * t) / g.wide, vec3f(0.))), g.n - 1u);
        let q = at + ((c.z * g.n.y + c.y) * g.n.x + c.x) * 4u;
        let much = f(q);
        if much > 0. {
            let s = dot(d, f3(q + 1u));
            sum += much * sqrt(max(1. - s * s, 0.));
            // Past this nothing is left of the light.
            if sum * g.wide > 40. { break; }
            t += g.wide;
        } else {
            // So far there is nothing (`past_nothing`).
            t += g.wide * max(f(q + 1u), 1.);
        }
    }
    return sum * g.wide;
}

/// The same from a hair so wide, itself not among them.
fn hair_many(o: vec3f, d: vec3f, far: f32, luck: f32, own: f32) -> f32 { return max(hair_through(o, d, far, luck) - own / f(S.hair + 11u), 0.); }

/// What is left of light that goes to a place that is no hair: each strand on its way keeps some and stains it.
fn hair_shade(o: vec3f, d: vec3f, far: f32) -> vec3f {
    // Strips are in the way themselves.
    if hair_at(0u) == NONE { return vec3f(1.); }
    // Where no one strand's shadow shows any more, how many there are is enough; and most ways meet none.
    let n = hair_through(o, d, far, 0.5);
    if n <= 0. { return vec3f(1.); }
    if n > 7. {
        let kind = hair_at(2u);
        return exp(-n * (1. - under(goes_on(kind, darkness(kind, f3(kind))))));
    }
    let parts = hair_at(0u);
    let e = across(d);
    let cuts = hair_cuts();
    var left = vec3f(1.);
    // Two parts of one strand where they join are one; they are met in no order.
    var met_: array<u32, 8>;
    var many = 0u;
    var q: ray_query;
    rayQueryInitialize(&q, tlas, RayDesc(0u, MASK_HAIR, 1e-5, min(far, 1e30), o, d));
    while rayQueryProceed(&q) {
        let c = rayQueryGetCandidateIntersection(&q);
        if c.kind != RAY_QUERY_INTERSECTION_AABB { continue; }
        let part = c.primitive_index / cuts;
        let at = parts + part * HAIR_PART;
        let m = past(at, o, d, e);
        // Once, by the box it is met in.
        if !(m.x > 1e-5 && m.x < far) || min(u32(m.y * f32(cuts)), cuts - 1u) != c.primitive_index - part * cuts { continue; }
        let id = heap[at + 7u];
        let strand = id >> 12u;
        var had = false;
        for (var k = 0u; k < min(many, 8u); k++) { had = had || met_[k] == strand; }
        if had { continue; }
        met_[many & 7u] = strand;
        many += 1u;
        let kind = kind_of(strand);
        left *= under(goes_on(kind, darkness(kind, look_at(strand, f32(id & 4095u) / 4095.).color)));
        if most(left) < 4e-3 { return vec3f(0.); }
    }
    return left;
}

// ------------------------------------------------------------------ light on a strand

/// A strand where a ray met it: its own way and two sides of it, the first toward the eye; the way to the eye by these.
struct Strand { at: vec3f, wide: f32, a: vec3f, h: f32, b: vec3f, kind: u32, c: vec3f, open: f32, v: vec3f, dark: vec3f }
var<private> hs: Strand;

/// Its colour and the light it gives, once `hs` is that strand.
fn strand_at(m: Meets, at: vec3f, d: vec3f) -> Shade {
    let l = look_at(m.strand, m.along);
    lies(kind_of(m.strand), l.color, m.way, m.h, m.wide, at, d);
    return l;
}

/// `hs`, of a kind and a colour, where it goes a way.
fn lies(kind: u32, color: vec3f, way: vec3f, h: f32, wide_: f32, at: vec3f, d: vec3f) {
    let o = -d;
    var side = o - way * dot(o, way);
    let long = length(side);
    if long > 1e-20 { side /= long; } else { side = unit(cross(way, vec3f(0.31, 0.7, 0.64))); }
    let c = cross(way, side);
    let g = cells();
    let q = min(vec3u(max((at - g.lo) / g.wide, vec3f(0.))), g.n - 1u);
    hs = Strand(at, wide_, way, h, side, kind, c, f(hair_at(4u) + (q.z * g.n.y + q.y) * g.n.x + q.x), vec3f(dot(o, way), dot(o, side), dot(o, c)), darkness(kind, color));
}

fn hair_fresnel(c0: f32) -> f32 {
    let c = clamp(c0, 0., 1.);
    let t = sqrt(max(1. - (1. - c * c) / (HAIR_IOR * HAIR_IOR), 0.));
    let a = (HAIR_IOR * c - t) / (HAIR_IOR * c + t);
    let b = (c - HAIR_IOR * t) / (c + HAIR_IOR * t);
    return (a * a + b * b) / 2.;
}

/// The first Bessel function's logarithm, whole.
fn log_i0(x: f32) -> f32 {
    if x > 12. { return x + 0.5 * (-1.8378770664 + log(1. / x) + 1. / (8. * x)); }
    var sum = 0.;
    var x2i = 1.;
    var fact = 1.;
    var four = 1.;
    for (var i = 0u; i < 10u; i++) {
        if i > 1u { fact *= f32(i); }
        sum += x2i / (four * fact * fact);
        x2i *= x * x;
        four *= 4.;
    }
    return log(sum);
}

/// How much light goes from one slant to another along a hair that strays by `v`.
fn lengthwise(cos_i: f32, cos_o: f32, sin_i: f32, sin_o: f32, v: f32) -> f32 {
    let a = cos_i * cos_o / v;
    let b = sin_i * sin_o / v;
    if v <= 0.1 { return exp(log_i0(a) - b - 1. / v + 0.69314718 + log(1. / (2. * v))); }
    return exp(-b) * exp(log_i0(a)) / (sinh(1. / v) * 2. * v);
}

fn whole(x: f32, s: f32) -> f32 { return 1. / (1. + exp(-x / s)); }
/// How much light goes round a hair by an angle from where it would.
fn round_by(x: f32, s: f32) -> f32 {
    let e = exp(-abs(x) / s);
    return e / (s * (1. + e) * (1. + e)) / (whole(PI, s) - whole(-PI, s));
}
fn wound(x0: f32) -> f32 {
    var x = x0;
    for (var i = 0u; i < 8u && x > PI; i++) { x -= TAU; }
    for (var i = 0u; i < 8u && x < -PI; i++) { x += TAU; }
    return x;
}
/// How far round a ray comes out that was turned back `p` times in it.
fn rounds(p: u32, into: f32, within: f32) -> f32 { return 2. * f32(p) * within - 2. * into + f32(p) * PI; }

/// Of the light a hair met at `h` gives: how much by its outside, through it, and back round its inside, and the rest.
struct Lobes { by: array<vec3f, 4>, into: f32, within: f32 }
fn lobes(cos_o: f32, sin_o: f32) -> Lobes {
    let cos_g = sqrt(max(1. - hs.h * hs.h, 0.));
    let sin_t = sin_o / HAIR_IOR;
    let cos_t = sqrt(max(1. - sin_t * sin_t, 0.));
    let e = sqrt(max(HAIR_IOR * HAIR_IOR - sin_o * sin_o, 0.)) / max(cos_o, 1e-4);
    let sin_gt = clamp(hs.h / e, -1., 1.);
    let cos_gt = sqrt(max(1. - sin_gt * sin_gt, 0.));
    let go = exp(-hs.dark * 2. * cos_gt / max(cos_t, 1e-4));
    let f_ = hair_fresnel(cos_o * cos_g);
    let off = f_ * f(hs.kind + 25u);
    let a1 = go * ((1. - off) * (1. - f_));
    let a2 = a1 * go * f_;
    return Lobes(array<vec3f, 4>(vec3f(off), a1, a2, a2 * f_ * go / max(1. - go * f_, vec3f(1e-4))), asin(clamp(hs.h, -1., 1.)), asin(sin_gt));
}

/// The slant light comes out at for each part, by its scales: they stand off by three degrees, toward the tip.
fn slanted(p: u32, sin_o: f32, cos_o: f32) -> vec2f {
    var q = vec2f(sin_o, cos_o);
    if p == 0u { q = vec2f(sin_o * 0.9945219 - cos_o * 0.10452846, cos_o * 0.9945219 + sin_o * 0.10452846); }
    if p == 1u { q = vec2f(sin_o * 0.99862953 + cos_o * 0.05233596, cos_o * 0.99862953 - sin_o * 0.05233596); }
    if p == 2u { q = vec2f(sin_o * 0.9781476 + cos_o * 0.20791169, cos_o * 0.9781476 - sin_o * 0.20791169); }
    return vec2f(q.x, abs(q.y));
}

/// How much of the light from `i` it sends to the eye by one hair alone; `more`: how much further than its own it strays.
fn lobes_from(i: vec3f, more: f32) -> vec3f {
    let sin_o = clamp(hs.v.x, -1., 1.);
    let sin_i = clamp(i.x, -1., 1.);
    let cos_o = sqrt(1. - sin_o * sin_o);
    let cos_i = sqrt(1. - sin_i * sin_i);
    let phi = atan2(i.z, i.y) - atan2(hs.v.z, hs.v.y);
    let l = lobes(cos_o, sin_o);
    let s = f(hs.kind + 11u);
    var sum = vec3f(0.);
    for (var p = 0u; p < 4u; p++) {
        let q = slanted(p, sin_o, cos_o);
        let m = lengthwise(cos_i, q.y, sin_i, q.x, f(hs.kind + 20u + p) + more);
        var n = 1. / TAU;
        if p < 3u { n = round_by(wound(phi - rounds(p, l.into, l.within)), s); }
        sum += l.by[p] * (m * n);
    }
    return sum;
}

/// The scales' three degrees as an angle, and what light through others is reckoned by: hair.rs has the same.
const HAIR_SCALES = 0.05235988;
const HAIR_ROUND = 1.3;
const HAIR_LEAN = 0.65;
const HAIR_LOST = 0.045;
const HAIR_BACK = 0.9;
fn met_of(x: f32) -> f32 { return select(x / max(1. - exp(-x), 1e-6), 1., x < 1e-3); }

/// What of the light from a way it sends to the eye, `n` other hairs before it on that way; `u` for what is left to luck.
fn strand_answer(way: vec3f, n: f32, u: f32) -> vec3f {
    let i = vec3f(dot(way, hs.a), dot(way, hs.b), dot(way, hs.c));
    // So much of it comes straight, met by no other.
    let clear = exp(-n);
    var sum = vec3f(0.);
    if clear > 1e-3 { sum = lobes_from(i, 0.) * clear; }
    // Each hair on its way sent on a part of the rest.
    let slant_ = sin((asin(clamp(i.x, -1., 1.)) - asin(clamp(hs.v.x, -1., 1.))) / 2.);
    let s0 = spread_at(hs.kind, hs.dark.x, slant_);
    let s1 = spread_at(hs.kind, hs.dark.y, slant_);
    let s2 = spread_at(hs.kind, hs.dark.z, slant_);
    let on_ = vec3f(s0.x, s1.x, s2.x);
    let cos_i = sqrt(max(1. - i.x * i.x, 0.));
    // How many it met is luck: the mean over it, less what met none.
    let scattered = max(exp(-n * (1. - on_) - HAIR_LOST * n * n / (n + 6.)) - clear, vec3f(0.));
    if most(scattered) > 1e-4 {
        // Nearly straight on through each, or thrown anywhere by one of them (hair.rs, `answer`).
        let many = met_of(n * s1.x);
        let thrown = many * s1.z;
        let some = 1. - exp(-thrown);
        var wide = many * f(hs.kind + 21u);
        var round_ = min(HAIR_ROUND * sqrt(many), PI);
        var x = (u - some) / max(1. - some, 1e-6);
        if u < some { wide += met_of(thrown) * s1.w; round_ = PI; x = u / some; }
        let turn = (x - 0.5) * round_;
        let lean = asin(clamp(i.x, -1., 1.)) + many * HAIR_SCALES * HAIR_LEAN;
        let less = max(cos(lean), 0.) / max(cos_i, 1e-3);
        let j = vec3f(sin(lean), (i.y * cos(turn) - i.z * sin(turn)) * less, (i.y * sin(turn) + i.z * cos(turn)) * less);
        sum += scattered * lobes_from(j, min(wide, 2.)) * 1.1;
    }
    // And what goes from hair to hair until it finds the way out, by then from everywhere.
    let all_ = min(on_ + vec3f(s0.y, s1.y, s2.y), vec3f(0.995));
    let deep = min(sqrt(2. * (1. - all_)) * n, vec3f(30.));
    let there = 1. / (cosh(deep) + 0.155 * n * select(vec3f(1.), sinh(deep) / max(deep, vec3f(1e-9)), deep > vec3f(1e-3)));
    let again = 1. / (1. - all_ * (1. - hs.open)) - 1.;
    let back = 1. + HAIR_BACK * (i.y * hs.v.y + i.z * hs.v.z) / max(cos_i * sqrt(max(1. - hs.v.x * hs.v.x, 0.)), 1e-4);
    return sum + there * all_ * all_ * all_ * again * (0.34 * back * cos_i / (PI * PI));
}

struct Onward { way: vec3f, keep: vec3f }
/// A way on from it, and what goes there.
fn strand_bounce(pick: f32, u: vec3f) -> Onward {
    let sin_o = clamp(hs.v.x, -1., 1.);
    let cos_o = sqrt(1. - sin_o * sin_o);
    let l = lobes(cos_o, sin_o);
    var w = vec4f(lum(l.by[0]), lum(l.by[1]), lum(l.by[2]), lum(l.by[3]));
    let sum = max(w.x + w.y + w.z + w.w, 1e-9);
    var p = 3u;
    var x = pick * sum;
    for (var k = 0u; k < 4u; k++) {
        if x < w[k] { p = k; break; }
        x -= w[k];
    }
    let q = slanted(p, sin_o, cos_o);
    let v = f(hs.kind + 20u + p);
    let s = f(hs.kind + 11u);
    let u0 = max(u.x, 1e-5);
    let cos_t = 1. + v * log(u0 + (1. - u0) * exp(-2. / v));
    let sin_t = sqrt(max(1. - cos_t * cos_t, 0.));
    let sin_i = clamp(-cos_t * q.x + sin_t * cos(TAU * u.y) * q.y, -1., 1.);
    let cos_i = sqrt(1. - sin_i * sin_i);
    var dphi = TAU * u.z;
    if p < 3u {
        let k = whole(PI, s) - whole(-PI, s);
        dphi = rounds(p, l.into, l.within) + clamp(-s * log(1. / clamp(u.z * k + whole(-PI, s), 1e-6, 1. - 1e-6) - 1.), -PI, PI);
    }
    let phi = atan2(hs.v.z, hs.v.y) + dphi;
    // All its parts could have sent it there.
    var much = vec3f(0.);
    var pdf = 0.;
    for (var k = 0u; k < 4u; k++) {
        let g = slanted(k, sin_o, cos_o);
        let m = lengthwise(cos_i, g.y, sin_i, g.x, f(hs.kind + 20u + k));
        var n = 1. / TAU;
        if k < 3u { n = round_by(wound(dphi - rounds(k, l.into, l.within)), s); }
        much += l.by[k] * (m * n);
        pdf += m * n * w[k] / sum;
    }
    return Onward(hs.a * sin_i + hs.b * (cos_i * cos(phi)) + hs.c * (cos_i * sin(phi)), select(vec3f(0.), much / max(pdf, 1e-9), pdf > 1e-9));
}
