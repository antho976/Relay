// Light that hangs in the air by itself, in shapes (src/fx/glow.rs): strokes and sparks, balls with something going on in
// them, and glowing mist. What a ray finds of it is worked out, not sampled. A path that aimed for it counts what lies on
// its way from the boxes that light was put in (`Cast`), so that the two share it.

// In `heap` at `S.glows`: the box of all (lo 3, how many lines; hi 3, at how many moments), where its lines, the tree
// over them and that one's order lie, then how many balls, mists and casts there are and where.
fn glow_word(i: u32) -> u32 { return heap[S.glows + i]; }

struct Glowing { light: vec3f, lets: f32 }

/// What the air lets through is asked for at a few places of a way, once.
var<private> glow_dims: array<f32, 9>;
var<private> glow_span: vec2f;
fn glow_seen(x: f32) -> f32 {
    if !(AIRY && has(HAZE)) { return 1.; }
    let q = clamp((x - glow_span.x) / max(glow_span.y - glow_span.x, 1e-9) * 8., 0., 7.999);
    let i = u32(q);
    return glow_dims[i] + (glow_dims[i + 1u] - glow_dims[i]) * (q - f32(i));
}

/// What heat looks like: the outer colour, dark, then the middle one, then the core's, brighter than a screen.
fn heat_of(ramp: u32, h0: f32) -> vec3f {
    let h = clamp(h0, 0., 2.5);
    let low = f3(ramp + 6u) * (h * 0.9);
    let c = low + (f3(ramp + 3u) * (0.35 + h * 1.35) - low) * (eased(0.05, 0.5, h) * min(h * 2., 1.));
    return c + (f3(ramp) * (3.2 * h * h) - c) * eased(0.55, 1.05, h);
}

// ------------------------------------------------------------------ strokes

struct Stroke { a: vec3f, ra: f32, b: vec3f, rb: f32, ca: vec3f, spark: bool, cb: vec3f }
const STROKE = 16u;
const STROKE_REACH = 2.7;
const ROOT_PI = 1.7724539;

fn stroke_of(i: u32) -> Stroke {
    let k = glow_word(8u) + i * STROKE;
    return Stroke(f3(k), f(k + 3u), f3(k + 4u), f(k + 7u), f3(k + 8u), heap[k + 11u] != 0u, f3(k + 12u));
}

/// The error function (Abramowitz and Stegun 7.1.27).
fn erf(x: f32) -> f32 {
    let a = min(abs(x), 4.);
    var d = 1. + a * (0.278393 + a * (0.230389 + a * (0.000972 + a * 0.078108)));
    d *= d;
    return select(1., -1., x < 0.) * (1. - 1. / (d * d));
}

/// What a ray sees of a line, and how far off that is.
fn stroke_seen(l: Stroke, o: vec3f, d: vec3f, far: f32) -> vec4f {
    let va = l.a - o;
    let vb = l.b - o;
    let za = dot(va, d);
    let zb = dot(vb, d);
    let pa = va - d * za;
    let e = vb - va - d * (zb - za);
    let l2 = dot(e, e);
    var x = 0.5;
    if l2 > 1e-18 { x = -dot(pa, e) / l2; }
    let xc = clamp(x, 0., 1.);
    let z = za + (zb - za) * xc;
    let wide_ = l.ra + (l.rb - l.ra) * xc;
    if z <= 0. || z > far + wide_ { return vec4f(0.); }
    let q = pa + e * x;
    let side = dot(q, q);
    if side > wide_ * wide_ * STROKE_REACH * STROKE_REACH { return vec4f(0.); }
    let long = sqrt(l2);
    var k: f32;
    if l.spark && long < wide_ * 0.05 {
        let m = pa + e * 0.5;
        k = exp(-dot(m, m) / (wide_ * wide_));
    } else {
        let y = x * long;
        // A spark drawn out is as much fainter as it is longer; a line seen from its end is brighter.
        if l.spark { k = wide_ * ROOT_PI / long; } else {
            let real = sqrt(l2 + (zb - za) * (zb - za));
            k = real / max(long, real * 0.4);
        }
        k *= 0.5 * (erf(y / wide_) - erf((y - long) / wide_)) * exp(-side / (wide_ * wide_));
    }
    // Soft where it goes into something, and right before the eye.
    k *= eased(-wide_, wide_, far - z) * eased(0., 6. * wide_, z);
    if !(k > 1e-5) { return vec4f(0.); }
    return vec4f((l.ca + (l.cb - l.ca) * xc) * k, z);
}

// ------------------------------------------------------------------ what balls are painted with

/// Noise that moves (src/fx/noise.rs), as it is in this picture: where its slopes lie, and its seed.
fn fx_slope(n: vec2u, i: vec3i) -> vec3f {
    let q = vec3u(i & vec3i(15));
    var h = (q.x * 0x9e3779b1u) ^ (q.y * 0x85ebca77u) ^ (q.z * 0xc2b2ae3du) ^ n.y;
    h = (h ^ (h >> 15u)) * 0x2c1b3c6du;
    return f3(n.x + (((h ^ (h >> 13u)) >> 7u) & 255u) * 3u);
}
fn fx_noise(n: vec2u, at: vec3f) -> f32 {
    let base = floor(at);
    let x = at - base;
    let i = vec3i(base);
    let w = x * x * x * (x * (x * 6. - 15.) + 10.);
    var face: array<f32, 2>;
    for (var z = 0u; z < 2u; z++) {
        var row: array<f32, 2>;
        for (var y = 0u; y < 2u; y++) {
            let c = vec3i(0, i32(y), i32(z));
            let a = dot(fx_slope(n, i + c), x - vec3f(c));
            let b = dot(fx_slope(n, i + c + vec3i(1, 0, 0)), x - vec3f(c) - vec3f(1., 0., 0.));
            row[y] = a + (b - a) * w.x;
        }
        face[z] = row[0] + (row[1] - row[0]) * w.y;
    }
    return (face[0] + (face[1] - face[0]) * w.z) * 1.6;
}
fn fx_cloudy(n: vec2u, at: vec3f, times: u32) -> f32 {
    var sum = 0.;
    var k = 1.;
    var q = at;
    for (var i = 0u; i < times; i++) {
        sum += fx_noise(n, q) * k;
        k *= 0.5;
        q = q * 2. + vec3f(3.7, 9.1, 1.3);
    }
    return sum;
}

/// Something worked out once for every way out from a middle, on a square folded round a ball: where it lies, and its side.
fn fx_skin(skin: vec2u, d: vec3f) -> vec4f {
    let k = 1. / max(abs(d.x) + abs(d.y) + abs(d.z), 1e-12);
    var q = d.xy * k;
    if d.z < 0. { q = (1. - abs(q.yx)) * select(vec2f(1.), vec2f(-1.), q < vec2f(0.)); }
    let m = f32(skin.y - 1u);
    q = clamp((q + 1.) * 0.5 * m, vec2f(0.), vec2f(m - 1e-3));
    let i = vec2u(q);
    let x = q - vec2f(i);
    let a = skin.x + (i.x + skin.y * i.y) * 4u;
    let b = a + skin.y * 4u;
    let p0 = f4_at(a) + (f4_at(a + 4u) - f4_at(a)) * x.x;
    let p1 = f4_at(b) + (f4_at(b + 4u) - f4_at(b)) * x.x;
    return p0 + (p1 - p0) * x.y;
}
fn f4_at(i: u32) -> vec4f { return vec4f(f(i), f(i + 1u), f(i + 2u), f(i + 3u)); }
fn u2_at(i: u32) -> vec2u { return vec2u(heap[i], heap[i + 1u]); }

/// How a ray goes by a ball, measured from its middle in its own radius.
struct By { o: vec3f, d: vec3f, near: f32, off: f32, far: f32 }
fn by_shows(q: By, x: f32, soft: f32) -> f32 { if x <= 0. { return 0.; } return eased(0., soft, q.far - x); }

// A ball: its middle (3), its radius, how far it goes while the lens is open (3), how far out of it there is anything (in
// its radius), which kind it is, how wide a pixel is on it, how wild it is, how far it has boiled up, its rims, what all of
// it is times, then its colours (9), its skins (2 each, three) and its noises (2 each, two).
const BALL_WORDS = 40u;
const ORB_SKIN = array<u32, 5>(0u, 1u, 2u, 1u, 0u);
const ORB_SIZE = array<f32, 3>(0.97, 0.84, 0.6);
const ORB_MUCH = array<f32, 5>(0.85, 0.7, 0.7, 0.2, 0.3);

/// A burning ball (src/fx/orb.rs): what it shows a ray, and how much of what is behind it it hides.
fn paint_orb(b: u32, q: By) -> vec4f {
    let px = f(b + 9u);
    let wild = f(b + 10u);
    let rise = f(b + 11u);
    let ramp = b + 14u;
    let slow = u2_at(b + 29u);
    let fast = u2_at(b + 31u);
    var o = vec3f(0.);
    let deep = sqrt(max(1. - q.off * q.off, 0.));
    var hides = 0.;
    // From the nearest to the farthest: what burns in front covers what is behind, so that dark stays dark.
    for (var j = 0u; j < 5u; j++) {
        let k = ORB_SKIN[j];
        let back = j >= 3u;
        let size = ORB_SIZE[k];
        let h2 = size * size - q.off * q.off;
        if h2 <= 0. { continue; }
        let x = q.near + select(-sqrt(h2), sqrt(h2), back);
        let shows = by_shows(q, x, 0.05);
        let on = shows * ORB_MUCH[j] * (1. - hides);
        if on <= 0. { continue; }
        // The clouds of it, its pits, the net between them, and where it is hottest.
        let c = fx_skin(u2_at(b + 23u + k * 2u), (q.o + q.d * x) / size);
        let base = eased(-0.8, 1.05, c.x * 1.15 + 0.75 * deep - 0.42);
        let h = (0.08 + base * 0.5 + c.z * (0.05 + 0.26 * base)) * (1. - c.y * (1. - 0.4 * base * base));
        o += heat_of(ramp, h) * on;
        let hot = c.w + (deep * deep - 1.) * 2.6 + f32(k) * 0.06;
        o += (f3(ramp + 3u) * 0.8 + f3(ramp) * 0.4) * (on * eased(0.15, 0.2, hot) * (1. - 0.7 * c.y));
        o += f3(ramp) * (on * eased(0.3, 0.36, hot) * (1. - 0.8 * c.y) * 9.);
        hides = 1. - (1. - hides) * (1. - shows * select(0.8, 0.4, back) * eased(0.1, 0.55, h));
    }
    // Rims: hoops just off each other, ragged and not whole.
    if q.near > 0. && q.far > q.near && abs(q.off - 1.) < 0.3 {
        let at = (q.o + q.d * q.near) / q.off;
        for (var i = 0u; i < heap[b + 12u]; i++) {
            let j = f32(i);
            let s_ = j * 4.7;
            var line_ = 0.985 + 0.032 * j;
            if abs(q.off - line_) > (0.03 + 0.09 * j) * max(wild, 1.) { continue; }
            let rough = fx_noise(slow, at * (1.1 + 0.2 * j) + vec3f(s_, 0., -rise)) * (0.012 + 0.05 * j) + fx_noise(fast, at * 5. + vec3f(s_, rise, 0.)) * (0.006 + 0.012 * j) + fx_noise(fast, at * 13. + vec3f(0., s_, 0.)) * 0.005 * (1. + j);
            line_ += rough * min(wild, 1.4);
            let thin = select(0.0075, 0.005, i > 0u);
            let wide_ = max(thin, px * 0.6);
            let y = (q.off - line_) / wide_;
            var lit_: f32;
            if i == 0u { lit_ = 0.4 + 0.6 * eased(-0.3, 0.4, fx_noise(slow, at * 1.7 + vec3f(2., rise, 0.))); }
            else { lit_ = eased(-0.05, 0.4, fx_noise(slow, at * 1.4 + vec3f(s_ + 2., 0., rise))) * (0.6 + 0.4 * fx_noise(fast, at * 9.)); }
            // Inside the first a glow that ends at the line.
            var within_ = 0.;
            if i == 0u && q.off < line_ { within_ = exp(-(line_ - q.off) / 0.045) * 0.28; }
            let k = lit_ * by_shows(q, q.near, 0.1) / (1. + 0.5 * j);
            o += heat_of(ramp, 0.66) * (exp(-y * y) * thin / wide_ * 1.7 * k) + f3(ramp + 3u) * (within_ * k);
        }
    }
    // What the air round it catches, uneven as smoke is.
    if q.off > 0.9 && q.near > 0. && q.off < 2.2 {
        let c = fx_cloudy(slow, (q.o + q.d * q.near) * 2.6 + vec3f(0., 7., -rise * 2.), 3u);
        let k = exp(-(q.off - 0.95) / 0.33) * (1. - eased(1.6, 2.2, q.off)) * eased(0.9, 1., q.off);
        o += f3(ramp + 6u) * (k * (0.14 + 0.3 * eased(-0.2, 0.9, c)) * by_shows(q, q.near, 0.6));
    }
    return vec4f(o * f(b + 13u), min(hides, 0.95));
}

/// A ball of cells round a place (src/fx/ring.rs, `shield`).
fn paint_shield(b: u32, q: By) -> vec4f {
    let ramp = b + 14u;
    var o = vec3f(0.);
    let h2 = 1. - q.off * q.off;
    if h2 > 0. {
        let c_ = sqrt(h2);
        let rim = (1. - c_) * (1. - c_) * (1. - c_);
        for (var back = 0u; back < 2u; back++) {
            let x = q.near + select(-c_, c_, back == 1u);
            let on = by_shows(q, x, 0.004) * select(1., 0.45, back == 1u);
            if on <= 0. { continue; }
            // The line between two cells, a cloud, a cell that lights up, and what has struck it.
            let k = fx_skin(u2_at(b + 23u), q.o + q.d * x);
            let c = eased(-0.7, 0.9, k.y);
            o += f3(ramp + 3u) * (on * (0.006 + 0.045 * c * c + 0.12 * k.z * (0.3 + c)) * min(1. / max(c_, 0.22), 2.5));
            o += heat_of(ramp, 0.55) * (on * k.x * (0.05 + 0.5 * c * c + 0.9 * rim + 0.4 * k.z) * 0.9);
            o += heat_of(ramp, 0.5) * (on * rim * (0.55 + 0.6 * c));
            o += heat_of(ramp, 0.8) * (on * k.w * (0.18 + 1.3 * k.x));
            // Where it goes into what stands there.
            if q.far < 1e20 { let y = (q.far - x) / 0.012; o += heat_of(ramp, 0.85) * (1.5 * select(1., 0.5, back == 1u) * exp(-y * y)); }
        }
    }
    if q.near > 0. && q.far > q.near && abs(q.off - 1.) < 0.1 {
        let wide_ = max(0.0035, f(b + 9u) * 0.6);
        let y = (q.off - 0.998) / wide_;
        o += heat_of(ramp, 0.85) * (1.5 * exp(-y * y) * 0.0035 / wide_) + f3(ramp + 3u) * (0.22 * exp(-abs(q.off - 0.998) / 0.025));
    }
    return vec4f(o * f(b + 13u), 0.);
}

// ------------------------------------------------------------------ mist

// Where it begins (3), how wide a place is, places each way (3), where their heat lies, its colours (9) and how bright a
// metre of it is.
const MIST_WORDS = 20u;
fn glow_mist(m: u32, o: vec3f, d: vec3f, far: f32) -> vec3f {
    let lo = f3(m);
    let wide_ = f(m + 3u);
    let n = vec3u(heap[m + 4u], heap[m + 5u], heap[m + 6u]);
    let s_ = boxed(lo, lo + vec3f(n) * wide_, o, d, far);
    if s_.y <= s_.x { return vec3f(0.); }
    let many = max(ceil((s_.y - s_.x) / wide_), 1.);
    let go = (s_.y - s_.x) / many;
    var sum = vec3f(0.);
    for (var i = 0u; i < u32(many); i++) {
        let x = s_.x + (f32(i) + 0.5) * go;
        let q = (o + d * x - lo) / wide_ - 0.5;
        if any(!(q >= vec3f(0.))) || any(!(q < vec3f(n) - 1.)) { continue; }
        let a = vec3u(q);
        let t_ = q - vec3f(a);
        let at = heap[m + 7u] + a.x + n.x * (a.y + n.y * a.z);
        let up = n.x * n.y;
        let r0 = mix(mix(f(at), f(at + 1u), t_.x), mix(f(at + n.x), f(at + n.x + 1u), t_.x), t_.y);
        let r1 = mix(mix(f(at + up), f(at + up + 1u), t_.x), mix(f(at + up + n.x), f(at + up + n.x + 1u), t_.x), t_.y);
        let h = mix(r0, r1, t_.z);
        if h > 1e-3 { sum += heat_of(m + 8u, h) * (f(m + 17u) * go * glow_seen(x)); }
    }
    return sum;
}

// ------------------------------------------------------------------ all of it

/// The light a ray finds on its way, and how much of what is behind gets through. `pins`: its lines are looked for from
/// the middle of the lens, whatever part of it the ray came through.
fn glow_along(o: vec3f, d: vec3f, far: f32, pins: bool) -> Glowing {
    var sum = Glowing(vec3f(0.), 1.);
    var po = o;
    var pd = d;
    var pfar = far;
    if pins {
        po = pin.o;
        pd = pin.d;
        if far < FAR { pfar = dot(o + d * far - po, pd); }
    }
    let inside_ = boxed(f3(S.glows), f3(S.glows + 4u), o, d, far);
    let some = inside_.y > inside_.x;
    if !some && !pins { return sum; }
    if AIRY && has(HAZE) {
        glow_span = select(vec2f(0., min(far, 1e6)), inside_, some);
        for (var i = 0u; i < 9u; i++) { glow_dims[i] = air_lets(o, d, glow_span.x + (glow_span.y - glow_span.x) * f32(i) / 8.); }
    }
    // Balls first: what is behind a thick one is hidden by it, lines too, half way.
    var hides: array<vec2f, 8>;
    let balls = glow_word(11u);
    for (var i = 0u; i < balls; i++) {
        let b = glow_word(12u) + i * BALL_WORDS;
        if i < 8u { hides[i] = vec2f(FAR, 1.); }
        let wide_ = f(b + 3u);
        let reach = f(b + 7u);
        let q = (o - (f3(b) + f3(b + 4u) * (r.when - 0.5))) / wide_;
        let near_ = -dot(q, d);
        let off_ = sqrt(max(dot(q, q) - near_ * near_, 0.));
        if off_ >= reach || near_ < -reach || (near_ - reach) * wide_ > far { continue; }
        let by = By(q, d, near_, off_, min(far, 1e30) / wide_);
        var c: vec4f;
        if heap[b + 8u] == 0u { c = paint_orb(b, by); } else { c = paint_shield(b, by); }
        sum.light = sum.light * (1. - c.w) + c.xyz * glow_seen(max(near_, 0.) * wide_);
        sum.lets *= 1. - c.w;
        if i < 8u { hides[i] = vec2f(near_ * wide_, 1. - c.w); }
    }
    for (var i = 0u; i < glow_word(13u); i++) { sum.light += glow_mist(glow_word(14u) + i * MIST_WORDS, o, d, far) * sum.lets; }
    // The lines by the tree over them.
    let many = glow_word(3u);
    if many == 0u { return sum; }
    let moments = glow_word(7u);
    let on = r.when * f32(moments - 1u);
    let k = min(u32(on), max(moments, 2u) - 2u);
    let nodes = glow_word(9u);
    let order = glow_word(10u);
    var todo: array<u32, 48>;
    var n = 1u;
    while n > 0u {
        n -= 1u;
        let i = todo[n];
        let a = nodes + i * 8u;
        let s_ = boxed(f3(a), f3(a + 3u), po, pd, pfar);
        if s_.x > s_.y { continue; }
        let first = heap[a + 6u];
        let holds = heap[a + 7u];
        if holds == 0u {
            todo[n] = first;
            todo[n + 1u] = i + 1u;
            n += 2u;
            continue;
        }
        for (var j = first; j < first + holds; j++) {
            let l = heap[order + j];
            var x = stroke_of(k * many + l);
            if moments > 1u {
                let y = stroke_of((k + 1u) * many + l);
                let t_ = on - f32(k);
                x = Stroke(x.a + (y.a - x.a) * t_, x.ra + (y.ra - x.ra) * t_, x.b + (y.b - x.b) * t_, x.rb + (y.rb - x.rb) * t_, x.ca + (y.ca - x.ca) * t_, x.spark, x.cb + (y.cb - x.cb) * t_);
            }
            let c = stroke_seen(x, po, pd, pfar);
            if c.w <= 0. { continue; }
            var left = glow_seen(c.w);
            for (var h = 0u; h < min(balls, 8u); h++) { if c.w > hides[h].x { left *= hides[h].y; } }
            sum.light += c.xyz * left;
        }
    }
    return sum;
}

// One cast: which of the picture's lights it is, where its flame lies (`fire_aim`), where it begins (3), how wide a place
// is, places each way (3), and where what they give lies.
const CAST = 10u;
/// What a path that aimed for the lights where it came from counts of it.
fn glow_share(o: vec3f, d: vec3f, far: f32, dims: bool) -> vec3f {
    var all_ = vec3f(0.);
    for (var c = 0u; c < glow_word(15u); c++) {
        let a = glow_word(16u) + c * CAST;
        let flame = heap[a + 1u];
        let lo = f3(a + 2u);
        let wide_ = f(a + 5u);
        let n = vec3i(vec3u(heap[a + 6u], heap[a + 7u], heap[a + 8u]));
        let s_ = boxed(lo, lo + vec3f(n) * wide_, o, d, far);
        if s_.y <= s_.x { continue; }
        picks[0] = fire_picks(flame, o);
        let deep = fire_deep(flame);
        // From place to place along the ray.
        let q = o + d * (s_.x + wide_ * 1e-4);
        var i = clamp(vec3i((q - lo) / wide_), vec3i(0), n - 1);
        let up = d >= vec3f(0.);
        let on = wide_ / max(abs(d), vec3f(1e-9));
        var next_ = (lo + vec3f(i + select(vec3i(0), vec3i(1), up)) * wide_ - o) / select(d, vec3f(1.), abs(d) < vec3f(1e-9));
        next_ = select(next_, vec3f(FAR), abs(d) < vec3f(1e-9));
        var x = s_.x;
        var sum = vec3f(0.);
        while x < s_.y {
            var k = 2u;
            if next_.x < next_.y && next_.x < next_.z { k = 0u; } else if next_.y < next_.z { k = 1u; }
            let to = min(next_[k], s_.y);
            let b = f3(heap[a + 9u] + u32(i.x + n.x * (i.y + n.y * i.z)) * 3u);
            if to > x && any(b != vec3f(0.)) {
                let m = (x + to) / 2.;
                let u = odds[heap[a]] * fire_chance(flame, 0u, o + d * m) * m * m;
                let v = t.last_pdf / deep;
                sum += b * (fire_counts(flame, m) * (to - x) * v * v / max(u * u + v * v, 1e-30));
            }
            x = to;
            i[k] += select(-1, 1, up[k]);
            next_[k] += on[k];
            if i[k] < 0 || i[k] >= n[k] { break; }
        }
        if dims && any(sum != vec3f(0.)) { sum *= air_lets(o, d, (s_.x + s_.y) / 2.); }
        all_ += sum;
    }
    return all_;
}

/// The chance of a way gone from which on a surface is as good as a mirror to light with a shape.
const CLEAR = 60.;

/// Adds what the light with a shape on a path's way gives it; how much of what is behind that lets through.
fn glow_met(o: vec3f, d: vec3f, far: f32) -> f32 {
    let pins = pinned;
    pinned = false;
    var whole = true;
    var got = Glowing(vec3f(0.), 1.);
    if is(LAST) {
        if is(THROUGH) { whole = has(CAUSTICS); } else {
            weigh_last();
            // What is all but a mirror shows it as it is; the rest, as much of it as was not aimed for.
            whole = t.last_pdf > CLEAR;
            let some = glow_share(o, d, far, !whole && AIRY && has(HAZE));
            if whole { whole = any(some != vec3f(0.)); } else { got.light = some; }
        }
    }
    if whole { got = glow_along(o, d, far, pins && !is(LAST)); }
    let l = t.keep * got.light;
    if is(EYE) { out.air += l; } else { out.light += select(l, dimmed(l, limit()), t.bounced > 1u || (t.bounced == 1u && is(THROUGH))); }
    return got.lets;
}
