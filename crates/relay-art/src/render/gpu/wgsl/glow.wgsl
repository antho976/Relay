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

struct Stroke { a: vec3f, ra: f32, b: vec3f, rb: f32, ca: vec3f, spark: bool, cb: vec3f, hides: f32 }
const STROKE = 16u;
const STROKE_REACH = 2.7;
const ROOT_PI = 1.7724539;

fn stroke_of(i: u32) -> Stroke {
    let k = glow_word(8u) + i * STROKE;
    return Stroke(f3(k), f(k + 3u), f3(k + 4u), f(k + 7u), f3(k + 8u), heap[k + 11u] != 0u, f3(k + 12u), f(k + 15u));
}

/// The error function (Abramowitz and Stegun 7.1.27).
fn erf(x: f32) -> f32 {
    let a = min(abs(x), 4.);
    var d = 1. + a * (0.278393 + a * (0.230389 + a * (0.000972 + a * 0.078108)));
    d *= d;
    return select(1., -1., x < 0.) * (1. - 1. / (d * d));
}

/// What a ray sees of a line, and how far off that is.
/// How much of what is behind the last one looked at it hides.
var<private> stroke_hides: f32;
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
    stroke_hides = min(l.hides * k, 1.);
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

/// Where a way out from a middle lies on a square folded round a ball, `n` places a side.
fn fx_place(n: u32, d: vec3f) -> vec2f {
    let k = 1. / max(abs(d.x) + abs(d.y) + abs(d.z), 1e-12);
    var q = d.xy * k;
    if d.z < 0. { q = (1. - abs(q.yx)) * select(vec2f(1.), vec2f(-1.), q < vec2f(0.)); }
    let m = f32(n - 1u);
    return clamp((q + 1.) * 0.5 * m, vec2f(0.), vec2f(m - 1e-3));
}
/// Something worked out once for every way out from a middle, on a square folded round a ball: where it lies, and its side.
fn fx_skin(skin: vec2u, d: vec3f) -> vec4f {
    let q = fx_place(skin.y, d);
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
// it is times, then its colours (9), its skins (2 each, three) and its noises (2 each, two); of an orb, how often its
// tongues have gone up and how high they get.
const BALL_WORDS = 40u;
const ORB_SKIN = array<u32, 4>(0u, 1u, 2u, 0u);
const ORB_SIZE = array<f32, 3>(0.97, 0.8, 0.58);
const ORB_MUCH = array<f32, 4>(0.9, 0.7, 0.7, 0.35);
const ORB_FROM = 0.93;
const ORB_TALL = 0.66;
const ORB_LOOKS = 20u;

/// How much of an orb's tongues there is at a place, and how far up them that is.
fn orb_tongues(slow: vec2u, fast: vec2u, q: vec3f, rise: f32, climbs: f32, licks: f32) -> vec2f {
    let r = length(q);
    let h = r - ORB_FROM;
    if h <= 0. { return vec2f(0.); }
    let d = q / r;
    let s_ = sin(-1.5 * h);
    let c_ = cos(-1.5 * h);
    let sn = sin(0.5 * h);
    let cs = cos(0.5 * h);
    var e = vec3f(d.x * c_ - d.y * s_, d.x * s_ + d.y * c_, d.z);
    e = vec3f(e.x, e.y * cs - e.z * sn, e.y * sn + e.z * cs - 0.55 * h);
    let lump = fx_noise(slow, e * 1.7 + vec3f(2., 5., -rise));
    let tall = (0.004 + ORB_TALL * pow(eased(-0.18, 0.85, lump + 0.28 * d.z), 1.4)) * licks;
    let x = h / max(tall, 1e-4);
    if x >= 1.45 { return vec2f(0.); }
    let p = q * 2.3 + vec3f(1., 2., 3. - rise);
    e += vec3f(fx_noise(slow, p), fx_noise(slow, p.yzx + vec3f(5.31, 1.7, 8.23)), fx_noise(slow, p.zxy + vec3f(2.77, 11.13, 6.41))) * (0.42 * h);
    var sum = 0.;
    var all_ = 0.;
    for (var i = 0u; i < 2u; i++) {
        let s2 = 3.3 + 3.5 * f32(i);
        let c = fract(climbs + 0.5 * f32(i));
        let w = eased(0., 1., 1. - abs(2. * c - 1.));
        sum += w * (1. - abs(fx_noise(fast, e * (4.4 + h * 1.1 - c * 0.9) + vec3f(s2, 0., 0.)) * 1.15 + 0.42 * fx_noise(fast, e * (9.5 + h * 2. - c * 1.6) + vec3f(0., s2, 0.))));
        all_ += w;
    }
    let from_ = 0.4 + 0.52 * x;
    return vec2f(eased(from_, from_ + 0.26, sum / all_) * (1. - eased(0.8, 1.45, x)), x);
}

/// A burning ball (src/fx/orb.rs): what it shows a ray, and how much of what is behind it it hides.
fn paint_orb(b: u32, q: By) -> vec4f {
    let px = f(b + 9u);
    let wild = f(b + 10u);
    let rise = f(b + 11u);
    let ramp = b + 14u;
    let slow = u2_at(b + 29u);
    let fast = u2_at(b + 31u);
    let climbs = f(b + 33u);
    let licks = f(b + 34u);
    var o = vec3f(0.);
    let deep = sqrt(max(1. - q.off * q.off, 0.));
    var hides = 0.;
    // From the nearest to the farthest: what burns in front covers what is behind, so that dark stays dark.
    for (var j = 0u; j < 4u; j++) {
        let k = ORB_SKIN[j];
        let back = j >= 3u;
        let size = ORB_SIZE[k];
        let h2 = size * size - q.off * q.off;
        if h2 <= 0. { continue; }
        let x = q.near + select(-sqrt(h2), sqrt(h2), back);
        let shows = by_shows(q, x, 0.05);
        let on = shows * ORB_MUCH[j] * (1. - hides);
        if on <= 0. { continue; }
        // The clouds of it, the gaps in it, and the threads on it.
        let c = fx_skin(u2_at(b + 23u + k * 2u), (q.o + q.d * x) / size);
        let base = eased(-0.35, 1.05, c.x * 1.25 + 0.35 * deep - 0.3);
        let h = (0.03 + 0.3 * base + c.z * (0.2 + 0.62 * base)) * (1. - 0.85 * c.y);
        o += heat_of(ramp, h) * on;
        hides = 1. - (1. - hides) * (1. - shows * select(0.75, 0.3, back) * eased(0.05, 0.5, h) * (1. - 0.7 * pow(deep, 6.)));
    }
    let by_ = q.o + q.d * q.near;
    // What is white hot in its middle, ragged, through what is before it.
    if q.off < 0.95 && q.near > 0. {
        let rag = q.off * (1. + 0.45 * fx_noise(fast, by_ * 5. + vec3f(0., 2., 0.)) + 0.3 * fx_noise(slow, by_ * 3.));
        let k = by_shows(q, q.near, 0.3) * (1. - 0.6 * hides);
        o += f3(ramp) * (k * (5. * exp(-(rag / 0.17) * (rag / 0.17)) + 0.6 * exp(-(rag / 0.33) * (rag / 0.33))));
        o += f3(ramp + 3u) * (k * 0.8 * exp(-(q.off / 0.45) * (q.off / 0.45)));
    }
    if q.near > 0. && q.far > q.near && abs(q.off - 1.) < 0.3 {
        let at = by_ / q.off;
        let shows = by_shows(q, q.near, 0.1);
        // Its skin seen along, here and there brighter.
        let lit_ = eased(-0.45, 0.6, fx_noise(slow, at * 2.1 + vec3f(2., rise, 0.)) + 0.4 * fx_noise(fast, at * 5.5));
        let rim = 0.955 + 0.015 * fx_noise(slow, at * 1.4 + vec3f(0., 0., -rise));
        let y = (q.off - rim) / max(0.018, px * 0.8);
        let k = select(exp(-y * y), exp(-(rim - q.off) / 0.06), q.off < rim);
        o += heat_of(ramp, 0.5) * (k * (0.1 + 0.75 * lit_) * shows);
        // Hoops that came off it, ragged and not whole.
        for (var i = 1u; i < heap[b + 12u]; i++) {
            let j = f32(i);
            let s_ = j * 4.7;
            var line_ = 0.985 + 0.032 * j;
            if abs(q.off - line_) > (0.03 + 0.09 * j) * max(wild, 1.) { continue; }
            let rough = fx_noise(slow, at * (1.1 + 0.2 * j) + vec3f(s_, 0., -rise)) * (0.012 + 0.05 * j) + fx_noise(fast, at * 5. + vec3f(s_, rise, 0.)) * (0.006 + 0.012 * j) + fx_noise(fast, at * 13. + vec3f(0., s_, 0.)) * 0.005 * (1. + j);
            line_ += rough * min(wild, 1.4);
            let wide_ = max(0.005, px * 0.6);
            let z = (q.off - line_) / wide_;
            let on = eased(-0.05, 0.4, fx_noise(slow, at * 1.4 + vec3f(s_ + 2., 0., rise))) * (0.6 + 0.4 * fx_noise(fast, at * 9.));
            o += heat_of(ramp, 0.6) * (exp(-z * z) * 0.005 / wide_ * on * shows / (1. + 0.5 * j));
        }
    }
    // Its tongues, all through the air it has them in.
    let reach = min(ORB_FROM + ORB_TALL * 1.45 * licks, 2.15);
    let r2 = reach * reach - q.off * q.off;
    if licks > 0.01 && r2 > 0. {
        let from_ = max(q.near - sqrt(r2), 0.);
        let in_ = ORB_FROM * ORB_FROM - q.off * q.off;
        let to_ = min(q.near + select(sqrt(r2), -sqrt(max(in_, 0.)), in_ > 0.), q.far);
        let go = (to_ - from_) / f32(ORB_LOOKS);
        var sum = vec3f(0.);
        var lets = 1.;
        for (var i = 0u; i < ORB_LOOKS && go > 0.; i++) {
            let x = from_ + (f32(i) + 0.5) * go;
            let t = orb_tongues(slow, fast, q.o + q.d * x, rise, climbs, licks);
            if t.x <= 0. { continue; }
            // Looked at from above there is little of one.
            let k = t.x * go * (1. - 0.8 * deep * deep) * by_shows(q, x, 0.1);
            let up = 1. - t.y / 1.5;
            sum += heat_of(ramp, 0.3 + 0.42 * up * up) * (k * lets * 3.4);
            lets *= exp(-3.2 * k);
        }
        o = o * lets + sum;
        hides = 1. - (1. - hides) * lets;
    }
    // What the air round it catches, uneven as smoke is.
    if q.off > 0.9 && q.near > 0. && q.off < 2.2 {
        let c = fx_cloudy(slow, by_ * 2. + vec3f(0., 7., -rise * 2.), 3u);
        let k = exp(-max(q.off - 0.95, 0.) / 0.36) * (1. - eased(1.6, 2.2, q.off)) * eased(0.9, 1., q.off);
        o += f3(ramp + 6u) * (k * (0.12 + 0.32 * eased(-0.2, 0.9, c)) * by_shows(q, q.near, 0.6) * (1. - hides));
    }
    return vec4f(o * f(b + 13u), min(hides, 0.95));
}

/// How far off the wall between two cells of a shield is, in the size of a cell, and how much this one lights up by itself.
fn shield_cell(b: u32, q: vec3f) -> vec2f {
    let near = heap[b + 33u];
    let n = heap[b + 34u];
    let cells = heap[b + 35u];
    let at = vec2u(fx_place(n, q));
    var best = -2.;
    var next_ = -2.;
    var who = 0u;
    for (var k = 0u; k < 4u; k++) {
        let a = near + (at.x + (k & 1u) + n * (at.y + (k >> 1u))) * 3u;
        for (var j = 0u; j < 3u; j++) {
            let i = heap[a + j];
            let c = dot(q, f3(cells + i * 4u));
            if c > best { next_ = best; best = c; who = i; } else if c > next_ && i != who { next_ = c; }
        }
    }
    // One angle less the other, by what they are to each other: a shader's own acos is not fine enough for so little.
    let u = clamp(next_, -1., 1.);
    let v = clamp(best, -1., 1.);
    let su = sqrt(1. - u * u);
    let sv = sqrt(1. - v * v);
    return vec2f(atan2(su * v - u * sv, u * v + su * sv) * f32(heap[b + 12u]) * 0.9, f(cells + who * 4u + 3u));
}

/// A ball of cells round a place (src/fx/ring.rs, `shield`): all but clear where one looks straight through it, there at its
/// rim and where it is struck.
fn paint_shield(b: u32, q: By) -> vec4f {
    let ramp = b + 14u;
    var o = vec3f(0.);
    let h2 = 1. - q.off * q.off;
    if h2 > 0. {
        let c_ = sqrt(h2);
        let rim = (1. - c_) * (1. - c_) * (1. - c_);
        for (var back = 0u; back < 2u; back++) {
            let x = q.near + select(-c_, c_, back == 1u);
            // It thins out before what it goes into, so that it ends nowhere in a line.
            let on = by_shows(q, x, 0.004) * select(1., 0.4, back == 1u);
            if on <= 0. { continue; }
            let deep = select(4., q.far - x, q.far < 1e20);
            let ends_ = 0.2 + 0.8 * eased(0., 0.16, deep);
            // The line between two cells, a cloud, a cell that lights up, and what has struck it.
            let p_ = q.o + q.d * x;
            let on_it = fx_skin(u2_at(b + 23u), p_);
            var line_ = 0.;
            var cell = 0.;
            if heap[b + 12u] > 0u {
                let e = shield_cell(b, p_);
                let thin = f(b + 10u);
                let y = e.x / thin;
                let z = e.x / 0.2;
                line_ = exp(-y * y) * 0.05 / thin + 0.2 * exp(-z * z);
                cell = e.y;
            }
            let c = eased(-0.7, 0.9, on_it.x);
            let flow = eased(0.05, 0.6, on_it.z);
            let struck = on_it.w;
            // How much of its pattern is seen here.
            let clear_ = eased(0.08, 0.34, 1. - c_) * select(0.3 + 0.7 * eased(0.95, 1.7, deep), 1., back == 1u);
            let hit = on_it.y * (0.06 + 0.94 * clear_);
            let show = min(eased(0.35, 0.95, 1. - c_) * (0.3 + 0.7 * c) + struck * struck * clear_ * (0.3 + 0.7 * c), 1.2) * ends_;
            let stream = eased(0.16, 0.75, 1. - c_) * flow * (0.25 + 0.75 * c) * ends_;
            let along = min(1. / max(c_, 0.22), 2.5);
            o += f3(ramp + 6u) * (on * stream * 0.30);
            o += f3(ramp + 3u) * (on * (0.002 + 0.07 * stream + (0.03 + 0.1 * cell) * show * (0.3 + c)) * along);
            o += heat_of(ramp, 0.55) * (on * line_ * show * (0.55 + 0.7 * rim + 0.35 * cell));
            o += heat_of(ramp, 0.5) * (on * rim * ends_ * (0.2 + 0.75 * c * c));
            o += heat_of(ramp, 0.8) * (on * hit * (0.2 + 1.3 * line_));
            // Where it goes into what stands there it is brighter, in shreds.
            if deep < 3. {
                let y = deep / 0.016;
                let z = deep / 0.07;
                o += heat_of(ramp, 0.7) * (select(1., 0.4, back == 1u) * (1.3 * exp(-y * y) * c * c + 0.26 * exp(-z * z) * (0.2 + c * flow)));
            }
        }
        // Its edge, there more and there less.
        if q.near > 0. && q.far > q.near && q.off > 0.9 {
            let wide_ = max(0.0035, f(b + 9u) * 0.6);
            let y = (q.off - 0.998) / wide_;
            let c = eased(-0.6, 0.7, fx_skin(u2_at(b + 23u), q.o + q.d * q.near).x);
            o += heat_of(ramp, 0.75) * (0.8 * c * c * exp(-y * y) * 0.0035 / wide_);
        }
    }
    if q.near > 0. && q.far > q.near && abs(q.off - 1.) < 0.1 { o += f3(ramp + 3u) * (0.12 * exp(-abs(q.off - 0.998) / 0.02)); }
    return vec4f(o * f(b + 13u), 0.);
}

// A flame, or smoke off one (src/fx/flame.rs), in its own height from its foot. The ball's word 9 is where it lies: its box
// (lo 3, how wide a place in it, none when it is worked out; hi 3, how much a metre of it is), its middle (3) and how far
// round it goes, places each way (3) and where they lie, its blue (3) and how much of that, how wide it is, its axis (33 times 3).
fn fire_axis(k: u32, v: f32) -> vec3f {
    let x = clamp(v * 16., 0., 31.999);
    let i = u32(x);
    let at = k + 21u + i * 3u;
    let a = f3(at);
    return a + (f3(at + 3u) - a) * (x - f32(i));
}
/// How deep in it a place is, how far up, and how much of a thread of fire there is; of smoke how thick it is.
fn fire_box(k: u32, p: vec3f) -> vec3f {
    let n = vec3u(heap[k + 12u], heap[k + 13u], heap[k + 14u]);
    let q = (p - f3(k)) / f(k + 3u) - 0.5;
    if any(!(q >= vec3f(0.))) || any(!(q < vec3f(n) - 1.)) { return vec3f(-1., 1., 0.); }
    let a = vec3u(q);
    let t_ = q - vec3f(a);
    let at = heap[k + 15u] + (a.x + n.x * (a.y + n.y * a.z)) * 3u;
    let on = n.x * 3u;
    let up = on * n.y;
    let r0 = mix(mix(f3(at), f3(at + 3u), t_.x), mix(f3(at + on), f3(at + on + 3u), t_.x), t_.y);
    let r1 = mix(mix(f3(at + up), f3(at + up + 3u), t_.x), mix(f3(at + up + on), f3(at + up + on + 3u), t_.x), t_.y);
    return mix(r0, r1, t_.z);
}
/// What a place of one that is worked out gives, and how much it hides.
fn fire_burns(ramp: u32, blue: vec3f, deep: vec3f) -> vec4f {
    let d = deep.x;
    let u = deep.y;
    if d <= -0.6 { return vec4f(0.); }
    let up = 1. - eased(0.42, 1., u);
    let foot = 1. - eased(0.02, 0.4, u);
    let s_ = max(1. - d, 0.);
    let in_ = max(1. - s_ * s_, 0.);
    let k = in_ * sqrt(in_) * eased(0.1, 0.46, u + 0.26 * s_ * s_ - 0.02) * (0.16 + 0.84 * up);
    let o = heat_of(ramp, 0.3 + 0.62 * sqrt(in_) * (0.12 + 0.88 * up)) * (k * 1.25);
    let hides = 0.55 * k + 0.12 * in_ * foot;
    let v = min(d, 0.) / 0.22;
    let e = (d - 0.1) / 0.13;
    let veil = exp(-v * v) * (1. - eased(0.7, 1., u)) * eased(-0.05, 0.12, u) * 0.05;
    let edge = exp(-e * e) * foot * eased(-0.04, 0.03, u) + 0.35 * eased(0., 0.5, d) * (1. - eased(0.03, 0.2, u));
    return vec4f(o + f3(ramp + 6u) * veil + blue * (edge * 0.85), hides);
}
/// How much of a sheet at `at`, `w` thick, there is between two depths.
fn fire_over(a: f32, b: f32, at: f32, w: f32) -> f32 {
    let x = (a - at) / w;
    let y = (b - at) / w;
    let m = 0.5 * (x + y);
    if abs(y - x) < 0.05 { return exp(-m * m); }
    return 0.886227 * (erf(y) - erf(x)) / (y - x);
}
/// What a stretch of a torn one looks like, from one depth to the next, and how much of it there is to a metre.
fn fire_soot(ramp: u32, before: f32, deep: vec3f) -> vec4f {
    let d = deep.x;
    if max(d, before) <= -0.05 { return vec4f(0.); }
    let mid = 0.5 * (d + before);
    let sheet = fire_over(before, d, 0.1, 0.06);
    let inner = fire_over(before, d, 0.27, 0.11);
    let full = eased(0., 0.3, mid);
    let close = deep.z * deep.z;
    let low = 1. - eased(0.3, 1.05, deep.y);
    let much = (7. * sheet + 9. * inner * close + full * (0.4 + 5. * close * close)) * (0.4 + 0.6 * low) * eased(-0.02, 0.2, deep.y);
    let hot = (0.1 + 0.22 * full + 0.5 * close * full + 0.22 * eased(0.3, 0.8, mid)) * (0.3 + 0.7 * low);
    let c = mix(1.3 * f3(ramp + 6u), 2.4 * f3(ramp + 3u), eased(0.08, 0.5, hot));
    return vec4f(mix(c, 5. * f3(ramp), eased(0.42, 1., hot)), much);
}
fn paint_flame(b: u32, q: By) -> vec4f {
    let k = heap[b + 9u];
    let o = q.o * f(k + 11u) + f3(k + 8u);
    let far = q.far * f(k + 11u);
    let s_ = boxed(f3(k), f3(k + 4u), o, q.d, far);
    if s_.y <= s_.x { return vec4f(0.); }
    let torn = heap[k + 12u] != 0u;
    let blue = f3(k + 16u) * f(k + 19u);
    let r_ = f(k + 20u);
    let steps = ceil(select(clamp((s_.y - s_.x) / (r_ * 0.05), 8., 90.), clamp((s_.y - s_.x) / (f(k + 3u) * 0.6), 8., 220.), torn));
    let go = (s_.y - s_.x) / steps;
    var sum = vec3f(0.);
    var lets = 1.;
    var was = -1.;
    for (var i = 0u; i < u32(steps); i++) {
        let x = s_.x + (f32(i) + 0.5) * go;
        let p_ = o + q.d * x;
        // Soft against what it touches.
        let much = go * f(k + 7u) * eased(0., 0.05, far - x);
        if torn {
            let at = fire_box(k, p_);
            let c = fire_soot(b + 14u, was, at);
            was = at.x;
            let kept = exp(-c.w * much);
            let e = (at.x - 0.1) / 0.13;
            let foot = exp(-e * e) * (1. - eased(0.02, 0.4, at.y)) * eased(-0.04, 0.03, at.y) * 0.85;
            sum += lets * (c.xyz * (r_ * (1. - kept)) + blue * (foot * go * eased(0., 0.05, far - x)));
            lets *= kept;
            if lets < 0.01 { break; }
            continue;
        }
        if p_.z < 0. { continue; }
        let up = p_.z - fire_axis(k, p_.z).z;
        if up > 1. { continue; }
        let u = clamp(up, 0., 1.);
        let wide_ = sqrt(min(u + 0.012, 1.)) * (1. - u) * 2.598;
        let deep = vec3f(1. - length(p_.xy - fire_axis(k, up).xy) / max(r_ * wide_, r_ * 0.02), up, 0.);
        let c = fire_burns(b + 14u, blue, deep);
        sum += c.xyz * (much * lets);
        lets *= exp(-c.w * go * f(k + 7u) * 0.4);
        if lets < 0.02 { break; }
    }
    return vec4f(sum * f(b + 13u), 1. - lets);
}

// The coals under a flame and what it does to what is near (src/fx/bed.rs): one table, and whether there are coals.
const BED_COALS = 0.5;
fn bed_at(b: u32, x: f32, y: f32) -> vec4f {
    let u = clamp(x, -1., 1.) * 0.5;
    let v = clamp(y, -1., 1.) * 0.5;
    return fx_skin(u2_at(b + 23u), vec3f(u, v, 1. - abs(u) - abs(v)));
}
fn paint_bed(b: u32, q: By) -> vec4f {
    let ramp = b + 14u;
    var sum = vec3f(0.);
    var lets = 1.;
    if heap[b + 12u] != 0u {
        let per = 1. / select(q.d.z, select(1e-6, -1e-6, q.d.z < 0.), abs(q.d.z) < 1e-6);
        let a = (-0.06 - q.o.z) * per;
        let e = (0.2 - q.o.z) * per;
        var t0 = max(min(a, e), 0.);
        var t1 = min(max(a, e), q.far);
        // Within a ring round it.
        let c = max(dot(q.d.xy, q.d.xy), 1e-9);
        let h = dot(q.o.xy, q.d.xy);
        let in_ = h * h - c * (dot(q.o.xy, q.o.xy) - (BED_COALS * 1.3) * (BED_COALS * 1.3));
        if in_ > 0. {
            t0 = max(t0, (-h - sqrt(in_)) / c);
            t1 = min(t1, (-h + sqrt(in_)) / c);
            if t1 > t0 {
                let go = (t1 - t0) / 36.;
                for (var i = 1u; i <= 36u; i++) {
                    let x = t0 + f32(i) * go;
                    let p_ = q.o + q.d * x;
                    if p_.z > bed_at(b, p_.x, p_.y).x { continue; }
                    var lo = x - go;
                    var hi = x;
                    for (var j = 0u; j < 5u; j++) {
                        let m = (lo + hi) / 2.;
                        let w = q.o + q.d * m;
                        if w.z > bed_at(b, w.x, w.y).x { lo = m; } else { hi = m; }
                    }
                    let at = q.o + q.d * hi;
                    let on = bed_at(b, at.x, at.y);
                    let n = normalize(vec3f((on.x - bed_at(b, at.x + 0.007, at.y).x) / 0.007, (on.x - bed_at(b, at.x, at.y + 0.007).x) / 0.007, 1.));
                    let rho = length(at.xy) / BED_COALS;
                    let here = eased(1.08, 0.86, rho);
                    // Lit by the fire over its middle.
                    let lit = max(dot(n, normalize(vec3f(0., 0., 0.75) - at)), 0.) * 0.85 + 0.12;
                    let grey = 0.03 + 0.42 * on.z * eased(0.35, 0.9, n.z);
                    let hot = on.y * eased(1.15, 0.35, rho) * (1. - 0.55 * on.z * max(n.z, 0.));
                    sum = here * (grey * lit * (0.35 * f3(ramp + 3u) + 0.3 * f3(ramp)) + heat_of(ramp, 0.3 + 0.62 * hot) * (2.6 * hot * hot));
                    lets = 1. - here;
                    break;
                }
            }
        }
    }
    if lets > 0. && q.far < 1e20 {
        let at = q.o + q.d * q.far;
        if dot(at, at) < 1. {
            // Down a side the pattern goes on aslant, so that it is not drawn out.
            let on = bed_at(b, 1.3 * at.x + 0.5 * at.z, 1.3 * at.y + 0.8 * at.z);
            let rho = length(at.xy) + 0.2 * (on.w - 0.5);
            let char_ = eased(BED_COALS * 1.45, BED_COALS * 0.85, rho) * eased(1.3, 0.85, at.z + 0.3 * (on.w - 0.5)) * eased(1., 0.88, length(at));
            let soot = eased(1., BED_COALS * 1.45, rho) * eased(0.85, 0.2, at.z + 0.6 * (on.w - 0.5)) * min(0.75 + 0.4 * on.w, 1.);
            let hot = on.y * char_ * eased(BED_COALS * 1.3, BED_COALS * 0.5, rho) * eased(0.85, 0.15, at.z);
            let grey = 0.07 * char_ * on.z;
            sum += lets * (heat_of(ramp, 0.3 + 0.55 * hot) * (2.2 * hot * hot) + grey * max(f3(ramp + 3u), 0.3 * f3(ramp)));
            lets *= (1. - 0.94 * char_) * (1. - 0.96 * soot);
        }
    }
    return vec4f(sum * f(b + 13u), 1. - lets);
}
fn paint_smoke(b: u32, q: By) -> vec4f {
    let k = heap[b + 9u];
    let o = q.o * f(k + 11u) + f3(k + 8u);
    let s_ = boxed(f3(k), f3(k + 4u), o, q.d, q.far * f(k + 11u));
    if s_.y <= s_.x { return vec4f(0.); }
    let steps = ceil(clamp((s_.y - s_.x) / f(k + 3u), 4., 90.));
    let go = (s_.y - s_.x) / steps;
    var sum = vec3f(0.);
    var lets = 1.;
    for (var i = 0u; i < u32(steps); i++) {
        let deep = fire_box(k, o + q.d * (s_.x + (f32(i) + 0.5) * go));
        if deep.x <= 1e-3 { continue; }
        let kept = exp(-deep.x * f(k + 7u) * go);
        // Lit from below by what it comes from.
        let z = max(deep.y - 0.7, 0.);
        sum += (0.11 + f3(b + 17u) * (0.5 / (1. + z * z * 3.))) * (lets * (1. - kept));
        lets *= kept;
    }
    return vec4f(sum * f(b + 13u), 1. - lets);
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
        switch heap[b + 8u] {
            case 0u: { c = paint_orb(b, by); }
            case 1u: { c = paint_shield(b, by); }
            case 2u: { c = paint_flame(b, by); }
            case 4u: { c = paint_bed(b, by); }
            default: { c = paint_smoke(b, by); }
        }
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
    // No tree has more to look at than this.
    for (var turns = 0u; turns < 4u * many + 8u && n > 0u; turns++) {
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
                x = Stroke(x.a + (y.a - x.a) * t_, x.ra + (y.ra - x.ra) * t_, x.b + (y.b - x.b) * t_, x.rb + (y.rb - x.rb) * t_, x.ca + (y.ca - x.ca) * t_, x.spark, x.cb + (y.cb - x.cb) * t_, x.hides + (y.hides - x.hides) * t_);
            }
            let c = stroke_seen(x, po, pd, pfar);
            if c.w <= 0. { continue; }
            var left = glow_seen(c.w);
            for (var h = 0u; h < min(balls, 8u); h++) { if c.w > hides[h].x { left *= hides[h].y; } }
            sum.light = sum.light * (1. - stroke_hides) + c.xyz * left;
            sum.lets *= 1. - stroke_hides;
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
        for (var turns = 0; turns < n.x + n.y + n.z + 3 && x < s_.y; turns++) {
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

/// How much of a fire's own image in clear glass is shown (trace.rs).
const GLANCED = 0.25;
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
    var l = t.keep * got.light;
    if is(GLANCE) && !is(LAST) { l *= GLANCED; }
    if is(EYE) { out.air += l; } else { out.light += select(l, dimmed(l, limit()), t.bounced > 1u || (t.bounced == 1u && is(THROUGH))); }
    return got.lets;
}
