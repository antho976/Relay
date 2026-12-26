// What is laid on a surface by the world's metres (cover.rs), and water (water.rs): tiles, each with its copies half as
// large, and what is made of them at a place.

struct Lay { color: vec3f, lean: vec2f, rough: f32, open: f32 }

fn lay_point(i: u32) -> array<vec4f, 2> { return array<vec4f, 2>(vec4f(unpack4xU8(heap[i])), vec4f(unpack4xU8(heap[i + 1u]))); }

/// A tile at a place in turns of it, as coarse as `foot` turns.
fn lay_at(tile: u32, u: f32, v: f32, foot: f32) -> Lay {
    let level = min(u32(log2(max(foot * f32(heap[tile + 2u]), 1.)) + 0.35), heap[tile] - 1u);
    let at = heap[tile + 1u + level * 2u];
    let n = heap[tile + 2u + level * 2u];
    // Its first row is its top.
    let q = fract(vec2f(u, 1. - v)) * f32(n) - 0.5;
    let i = floor(q);
    let t = q - i;
    let a = vec2u(vec2i(i) + i32(n)) % n;
    let b = vec2u(vec2i(i) + i32(n) + 1) % n;
    let p0 = lay_point(at + (a.y * n + a.x) * 2u);
    let p1 = lay_point(at + (a.y * n + b.x) * 2u);
    let p2 = lay_point(at + (b.y * n + a.x) * 2u);
    let p3 = lay_point(at + (b.y * n + b.x) * 2u);
    let w = vec4f((1. - t.x) * (1. - t.y), t.x * (1. - t.y), (1. - t.x) * t.y, t.x * t.y) / 255.;
    let x = p0[0] * w.x + p1[0] * w.y + p2[0] * w.z + p3[0] * w.w;
    let y = p0[1] * w.x + p1[1] * w.y + p2[1] * w.z + p3[1] * w.w;
    return Lay(x.xyz * x.xyz, vec2f(x.w, y.x) * 2. - 1.004, y.y, y.z);
}

// ------------------------------------------------------------------ noise

fn noise_mix(h0: u32) -> u32 {
    var h = h0;
    h ^= h >> 15u;
    h *= 0x2c1b3c6du;
    h ^= h >> 12u;
    h *= 0x297a2d39u;
    return h ^ (h >> 15u);
}

fn noise_end(h: u32, p: vec3f) -> f32 {
    let g = h & 15u;
    let a = select(p.y, p.x, g < 8u);
    let b = select(select(p.z, p.x, g == 12u || g == 14u), p.y, g < 4u);
    return select(-a, a, (g & 1u) == 0u) + select(-b, b, (g & 2u) == 0u);
}

/// Smooth noise, about -1 to 1 (tex/noise.rs, `smooth`).
fn smooth_noise(p: vec3f, seed: u32) -> f32 {
    let i = floor(p);
    let t = p - i;
    let e = t * t * t * (t * (t * 6. - 15.) + 10.);
    let a = bitcast<vec3u>(vec3i(i));
    let by = vec3u(0x8da6b343u, 0xd8163841u, 0xcb1ab31fu);
    let x = vec2u(a.x, a.x + 1u) * by.x;
    let y = vec2u(a.y, a.y + 1u) * by.y;
    let z = vec2u(a.z, a.z + 1u) * by.z;
    let s = seed * 0x9e3779b9u;
    var plane: array<f32, 2>;
    for (var k = 0u; k < 2u; k++) {
        let d = f32(k);
        let l = noise_end(noise_mix(x.x ^ y.x ^ z[k] ^ s), t - vec3f(0., 0., d));
        let m = noise_end(noise_mix(x.y ^ y.x ^ z[k] ^ s), t - vec3f(1., 0., d));
        let n = noise_end(noise_mix(x.x ^ y.y ^ z[k] ^ s), t - vec3f(0., 1., d));
        let o = noise_end(noise_mix(x.y ^ y.y ^ z[k] ^ s), t - vec3f(1., 1., d));
        let q = l + (m - l) * e.x;
        plane[k] = q + (n + (o - n) * e.x - q) * e.y;
    }
    return plane[0] + (plane[1] - plane[0]) * e.z;
}

fn eased(a: f32, b: f32, x: f32) -> f32 { let t = clamp((x - a) / (b - a), 0., 1.); return t * t * (3. - 2. * t); }

// ------------------------------------------------------------------ a cover

struct Lies { color: vec3f, rough: f32, ns: vec3f }
struct Coat { color: vec3f, rough: f32, open: f32, lean: vec3f }
/// How much larger the second reading of a tile is: it hides that the first repeats, and is what is seen from far.
const LARGER = 7.3;
/// The least part of a tile the large reading of what grows tells apart.
const SOFT = 1. / 64.;
/// How much of the large reading's relief there is where one look covers so many turns of the tile.
fn afar(foot: f32) -> f32 { return eased(1. / 700., 1. / 90., foot); }
/// How light the large reading is there, of its whole.
fn light_of(c: vec3f, mean: vec3f) -> f32 { return clamp((c.x + 2. * c.y + c.z) / max(mean.x + 2. * mean.y + mean.z, 0.04), 0.3, 2.2) - 1.; }
const COAT = 24u;
fn coat_of(cover: u32, i: u32) -> u32 { return cover + 16u + i * COAT; }

/// One tile from the three sides it is laid from.
fn coat_sides(at: u32, p: vec3f, w: vec3f, foot: f32) -> Coat {
    let tile = heap[at];
    let k = 1. / f(at + 1u);
    let mean = f3(at + 13u);
    let least = select(0., SOFT, f(at + 18u) > 0.);
    var o: Coat;
    var tone = vec3f(0.);
    let wide = afar(foot * k);
    for (var side = 0u; side < 3u; side++) {
        if w[side] <= 0. { continue; }
        let a = select(0u, 1u, side == 0u);
        let b = select(2u, 1u, side == 2u);
        let c = f32(side);
        let near_ = lay_at(tile, p[a] * k + c * 0.31, p[b] * k + c * 0.31 * 1.7, foot * k);
        let s = 1. / LARGER;
        let off_ = c * 0.17 + 0.5;
        let far_ = lay_at(tile, p[a] * k * s + off_, p[b] * k * s + off_ * 1.7, max(foot * k * s, least));
        let lean = (near_.lean + far_.lean * 0.8 * wide) * w[side];
        o.lean[a] += lean.x;
        o.lean[b] += lean.y;
        // The large one lightens and darkens the small one.
        o.color += near_.color * (1. + (0.18 + 0.37 * wide) * light_of(far_.color, mean)) * w[side];
        let much = f(at + 19u);
        if much > 0. {
            let q = 1. / (LARGER * LARGER);
            let r = c * 0.23 + 0.25;
            let whole = lay_at(tile, p[a] * k * q + r, p[b] * k * q + r * 1.7, foot * k * q);
            o.lean[a] += whole.lean.x * 0.9 * wide * much * w[side];
            o.lean[b] += whole.lean.y * 0.9 * wide * much * w[side];
            tone += clamp(whole.color / max(mean, vec3f(0.01)), vec3f(0.35), vec3f(1.8)) * w[side];
        }
        o.rough += w[side] * near_.rough;
        o.open += w[side] * mix(near_.open, far_.open, 0.45 * wide);
    }
    if f(at + 19u) > 0. { o.color *= 1. + 0.6 * wide * f(at + 19u) * (tone - 1.); }
    return o;
}

/// The first tile along the mesh's own UVs; `t` and `b` are the ways they go.
fn coat_along(at: u32, uv: vec2f, t: vec3f, b: vec3f, foot: f32) -> Coat {
    let k = 1. / f(at + 1u);
    let near_ = lay_at(heap[at], uv.x * k, uv.y * k, foot * k);
    let far_ = lay_at(heap[at], uv.x * k / LARGER + 0.5, uv.y * k / LARGER + 0.3, foot * k / LARGER);
    return Coat(near_.color * (1. + 0.4 * light_of(far_.color, f3(at + 13u))), near_.rough, near_.open, t * near_.lean.x + b * near_.lean.y);
}

struct Own { ok: bool, uv: vec2f, t: vec3f, b: vec3f }

/// How dry and how lush what grows is.
fn dryness(age: f32) -> vec2f { return vec2f(eased(-0.02, 0.42, age), eased(0.05, 0.50, -age)); }

/// What grows, gone over to straw or to deep green.
fn aged(color: vec3f, much: f32, age: f32) -> vec3f {
    if much <= 0. { return color; }
    let d = dryness(age) * much;
    let straw = mix(color, color.y * vec3f(1.42, 1.12, 0.42), d.x);
    return mix(straw, straw * vec3f(0.42, 0.66, 0.62), d.y * 0.75);
}

/// What lies at `p` facing `n`; `marks`: how worn and how dirty the mesh is there, how wet a land is and how much of a
/// path; `piece`: the number of its piece; `foot`: how many metres one look at it covers; `far`: only its colours on the whole, for light that comes by.
fn lies_at(c: u32, p: vec3f, n: vec3f, marks: vec4f, piece: f32, foot: f32, far: bool, own: Own) -> Lies {
    let seed = heap[c];
    let coats = heap[c + 1u];
    let wide_ = f(c + 3u);
    let a = smooth_noise(p / (wide_ * 0.9), seed + 1u);
    let b = smooth_noise(p / (wide_ * 4.1), seed + 2u);
    let d = smooth_noise(p / (wide_ * 17.), seed + 3u);
    var w = n * n;
    w *= w;
    w /= w.x + w.y + w.z;
    w = select(w, vec3f(0.), w < vec3f(0.04));
    w /= w.x + w.y + w.z;
    let first = coat_of(c, 0u);
    var it: Coat;
    if far { it = Coat(f3(first + 13u), f(first + 16u), f(first + 17u), vec3f(0.)); }
    else if own.ok { it = coat_along(first, own.uv, own.t, own.b, foot); }
    else { it = coat_sides(first, p, w, foot); }
    var color = it.color;
    var rough = it.rough;
    var lean = it.lean;
    let open_ = it.open;
    // Less of the sky's light gets down into a cleft than onto a ridge.
    color *= 0.30 + 0.82 * open_;
    // Where it is dry and where it is lush, in patches of ten metres and of a hundred.
    var dry = 0.;
    for (var i = 0u; i < coats; i++) { dry = max(dry, f(coat_of(c, i) + 18u)); }
    var age = 0.;
    if dry > 0. { age = 0.45 * smooth_noise(p / (wide_ * 47.), seed + 4u) + 0.40 * d + 0.28 * b + 0.10 * a; }
    color = aged(color, f(first + 18u), age);
    // Beds, each its own shade, bent a little.
    let bands = f(c + 4u);
    if bands > 0. {
        let q = p.z / f(c + 5u) + a * 0.10 + b * 0.45;
        let l = smooth_noise(vec3f(0.37, 0.61, q), seed + 11u) * 1.3 + smooth_noise(vec3f(0.13, 0.7, q * 3.1), seed + 12u) * 0.8;
        let k = 1. + bands * clamp(l, -1., 1.) * 0.75;
        let warm = bands * smooth_noise(vec3f(0.9, 0.2, q * 0.6), seed + 13u) * 0.35;
        color *= vec3f(k * (1. + warm), k, k * (1. - warm));
    }
    let uneven = f(c + 7u);
    // Each stone of a building is of its own shade.
    let shade_ = select(piece - 0.5, 0., marks.z + marks.w > 0.);
    color *= max(1. + uneven * (0.18 * a + 0.38 * b + 0.42 * d + 0.9 * shade_), 0.15);
    // What water left: long marks down what is steep, in some places and not in others.
    let streaks = f(c + 6u);
    if streaks > 0. {
        let steep = 1. - eased(0.30, 0.70, abs(n.z));
        if steep > 0. {
            let s = streak(p, a, wide_ * 0.55, seed + 21u) + 0.6 * streak(p, a, wide_ * 0.17, seed + 22u);
            let some = eased(-0.35, 0.35, b * 0.6 + d * 0.7 + 0.1);
            let dark = eased(0.05, 0.62, s) * some * steep * streaks;
            color = mix(color, color * min(f3(c + 12u) * 2.6, vec3f(1.)), dark * 0.85);
            rough -= 0.15 * dark;
            let pale = eased(0.30, 0.75, streak(p, a, wide_ * 0.35, seed + 23u)) * eased(0.0, 0.5, d - b * 0.5) * steep * streaks;
            color = mix(color, min(color * 1.5 + 0.05, vec3f(0.8)), pale * 0.45);
        }
    }
    color = mix(color, min(color * 1.55 + 0.02, vec3f(0.85)), marks.x * f(c + 8u) * 0.7);
    color *= 1. - vec3f(0.70, 0.76, 0.83) * marks.y * f(c + 9u);
    // What lies over it. A little of how it is broken near by counts for how it faces.
    let up = n.z * 0.6 + unit(n + lean * 0.5).z * 0.4;
    for (var i = 1u; i < coats; i++) {
        let k = coat_of(c, i);
        let ragged = f(k + 9u);
        let ups = f2(k + 2u);
        var t = eased(min(ups.x, ups.y), max(ups.x, ups.y), up + ragged * (0.10 * a + 0.12 * b));
        if ups.x > ups.y { t = 1. - t; }
        t = min(t + f(k + 10u) * eased(0.25, 0.85, marks.y + 0.2 * a), 1.);
        if heap[k + 4u] != 0u {
            let h = f2(k + 5u);
            let z = p.z + ragged * clamp(abs(h.y - h.x), 1., 30.) * 0.4 * (a * 0.5 + b);
            let s = eased(min(h.x, h.y), max(h.x, h.y) + 1e-3, z);
            t *= select(s, 1. - s, h.x > h.y);
        }
        let share_ = f(k + 7u);
        if share_ < 1. {
            let patch_ = f(k + 8u);
            let q = smooth_noise(p / patch_, seed + 31u + i) + 0.5 * smooth_noise(p * (3.1 / patch_), seed + 41u + i)
                // Its edge is as ragged as what grows.
                + 0.42 * smooth_noise(p * (9.7 / patch_), seed + 51u + i) + 0.30 * smooth_noise(p * (29. / patch_), seed + 61u + i);
            let cut_ = (0.5 - share_) * 1.3;
            t *= eased(cut_ - 0.30, cut_ + 0.30, q);
        }
        for (var j = 0u; j < 2u; j++) {
            // No gravel lies on a bank as steep as stones roll down.
            let much = f(k + 11u + j) * select(1., eased(0.60, 0.80, up + 0.08 * b), j == 0u);
            let m = marks[2u + j];
            if much > 0. && m > 0. { t = max(t, much * eased(0.30, 0.62, m + 0.22 * a + 0.14 * b)); }
        }
        if t <= 0.004 { continue; }
        // It fills what lies deep first.
        if !far { t = eased(0.30, 0.70, t + (0.5 - clamp((open_ - 0.55) / 0.45, 0., 1.)) * 0.55 * (1. - abs(2. * t - 1.))); }
        if t <= 0.004 { continue; }
        var o: Coat;
        if far { o = Coat(f3(k + 13u), f(k + 16u), f(k + 17u), vec3f(0.)); } else { o = coat_sides(k, p, w, foot); }
        o.color = aged(o.color, f(k + 18u), age);
        color = mix(color, o.color * (max(1. + uneven * (0.15 * a + 0.30 * b + 0.25 * d), 0.2) * (0.70 + 0.30 * o.open)), t);
        rough += (o.rough - rough) * t;
        lean = mix(lean, o.lean, t);
    }
    if heap[c + 11u] != 0u {
        let z = f(c + 10u);
        let k = 1. - eased(z, z + 1.6, p.z + 0.8 * a);
        color *= 1. - 0.5 * k;
        rough += (0.28 - rough) * 0.8 * k;
    }
    if marks.z > 0. {
        let k = eased(0.35, 0.95, marks.z + 0.15 * a);
        color *= 1. - 0.45 * k;
        rough += (0.30 - rough) * 0.75 * k;
    }
    var least = 0.12;
    let rain = f(c + 15u);
    if rain > 0. {
        // What faces the sky is wet through, and a wall down which it runs nearly so; what is rough drinks and darkens.
        let k = min(rain * 1.6, 1.) * eased(-0.55, 0.45, n.z + 0.25 * a);
        color *= 1. - 0.52 * k * clamp(rough, 0.2, 1.);
        rough += (0.24 - rough) * 0.70 * k;
        // The film on it lies smoother than what it is on.
        let level = eased(0.90, 0.985, n.z);
        lean *= 1. - (0.38 + 0.16 * level) * k;
        if level > 0. {
            // It stands in the joints first, then in the hollows, then wide.
            let pool = 0.80 * smooth_noise(p / 2.7, seed + 71u) + 0.35 * smooth_noise(p / 0.75, seed + 72u);
            let deep = 0.5 - clamp((open_ - 0.55) / 0.45, 0., 1.);
            let water = eased(0., 0.055, pool + 0.62 * deep + 0.5 * marks.y + 1.5 * (rain - 0.93)) * level;
            if water > 0. {
                color *= 1. - 0.45 * water;
                rough += (0.035 - rough) * water;
                lean = mix(lean, ringed(p, seed), water);
                least = 0.12 - 0.09 * water;
            }
        }
    }
    return Lies(clamp(color, vec3f(0.002), vec3f(0.92)), clamp(rough, least, 1.), select(unit(n + lean), n, far));
}
/// The rings that drops make on water that stands, one in some squares, and the breath of air over it: which way its face leans there.
fn ringed(p: vec3f, seed: u32) -> vec3f {
    let cell = 0.31;
    let at = floor(p.xy / cell);
    let turn = smooth_noise(vec3f(at.x * 0.731, at.y * 0.617, 0.5), seed + 73u) * 19.7;
    let age = fract(turn);
    let q = vec3f(at.x * 0.731, at.y * 0.617, 0.5 + 0.377 * floor(turn));
    let own = vec2f(fract(smooth_noise(q + vec3f(3.1, -3.1, 0.), seed + 73u) * 19.7), fract(smooth_noise(q + vec3f(7.7, -7.7, 0.), seed + 73u) * 19.7));
    let d = p.xy - (at + 0.22 + 0.56 * own) * cell;
    let r = max(length(d), 1e-4);
    let off = (r - age * 0.055) / 0.0075;
    let there = fract(smooth_noise(q + vec3f(5.3, -5.3, 0.), seed + 73u) * 19.7) < 0.45;
    let high = select(0., 0.30 * (1. - age) * exp(-off * off * 0.5) * sin(off * 2.2), there);
    let w = vec3f(p.x / 0.19, p.y / 0.13, 0.4);
    return vec3f(d / r * high + 0.022 * vec2f(smooth_noise(w, seed + 74u), smooth_noise(w + vec3f(9.7, 0., 0.), seed + 74u)), 0.);
}
fn f2(i: u32) -> vec2f { return vec2f(f(i), f(i + 1u)); }
fn streak(p: vec3f, a: f32, wide_: f32, seed: u32) -> f32 { return smooth_noise(vec3f(p.x / wide_ + a * 0.25, p.y / wide_, p.z / (wide_ * 16.)), seed); }

// ------------------------------------------------------------------ water

/// How much of a fall is there, `marks` saying how much of it there should be.
fn fall_there(w: u32, uv: vec2f, marks: vec3f, foot: f32) -> f32 {
    let k = 1. / f(w + 6u);
    let a = lay_at(heap[w + 2u], uv.x * k, uv.y * k, foot * k).open;
    // What is thick there stays to the end; what is thin goes first. No two breadths of it are alike.
    let some = lay_at(heap[w + 2u], uv.x * k * 0.23 + 0.41, uv.y * k * 0.11 + 0.67, foot * k * 0.23).open;
    return eased(0., 0.55, a * 1.75 + marks.x * 0.80 * min(f(w + 4u), 1.5) - 1.94 + 0.62 * some);
}

struct Top { lean: vec2f, white: f32, color: vec3f, rough: f32 }
/// White on what is under it: clear water, or as much of a film of it as `film` says, which darkens what it wets and shines.
fn top_laid(lean: vec2f, white: f32, color: vec3f, film: f32) -> Top {
    let all_ = white + (1. - white) * 0.78 * film;
    let part_ = white / max(all_, 1e-3);
    return Top(lean, all_, color * part_ + 0.012 * (1. - part_), 0.06 + 0.44 * part_);
}
fn water_top(at: u32, uv: vec2f, marks: vec3f, foot: f32) -> Top {
    // How small a water it is: a brook has no waves as long as a river's. Past a half it is a film over a step.
    let small = min(marks.y * 2., 1.);
    let film = max(marks.y * 2. - 1., 0.);
    var k = 1. / f(at + 5u);
    var w = 1. / f(at + 6u);
    let ripple = f(at + 3u);
    let white_ = heap[at + 2u];
    if heap[at] != 0u {
        let t = lay_at(white_, uv.x * w, uv.y * w, foot * w);
        return Top(t.lean * ripple, 1., t.color, 0.5);
    }
    k *= 1. + 1.6 * small;
    w *= 1. + 0.9 * small;
    let fast = marks.z;
    // Three trains of them, one across the others; long along the way it flows where it is fast.
    let long = 1. / (1.15 + 0.7 * fast);
    let a = lay_at(heap[at + 1u], uv.x * k, uv.y * k * long, foot * k);
    let b = lay_at(heap[at + 1u], uv.y * k * 2.3 * long + 0.37, uv.x * k * 2.3 + 0.61, foot * k * 2.3);
    let c = lay_at(heap[at + 1u], uv.x * k * 5.7 + 0.13, uv.y * k * 5.7 * long + 0.29, foot * k * 5.7);
    let lean = (a.lean + 0.45 * b.lean.yx + 0.40 * c.lean) * (ripple * (0.14 + 0.95 * fast));
    let near_ = lay_at(white_, uv.x * w, uv.y * w * long, foot * w).color.x;
    let fine = lay_at(white_, uv.x * w * 2.7 + 0.2, uv.y * w * 2.7 * long + 0.7, foot * w * 2.7).color.x;
    // Only where it breaks: lines of it drawn out down a calm river were scratches on it.
    let much = min(marks.x * f(at + 4u), 1.);
    // Little of it is a net of threads, all of it is white.
    let white = eased(0., 0.20, (near_ * 0.6 + fine * 0.4) * 0.95 + much * 0.98 - 0.90) * eased(0.02, 0.2, much);
    let foam = vec3f(0.84, 0.88, 0.90);
    // Where it falls it is drawn out into threads, dark water between them.
    let falls = eased(0.55, 0.95, fast);
    if falls <= 0. { return top_laid(lean, white, foam, film); }
    let thick = lay_at(white_, uv.x * w * 0.8 + 0.13, uv.y * w * 0.8 * 0.11 + 0.13 * 1.7, foot * w * 0.8).color.x * 0.6 + lay_at(white_, uv.x * w * 2.3 + 0.57, uv.y * w * 2.3 * 0.11 + 0.57 * 1.7, foot * w * 2.3).color.x * 0.4;
    let drawn = eased(0.02, 0.42, thick * 1.1 + much * 0.62 - 0.62);
    let q = 0.50 + 0.50 * eased(0.15, 0.75, thick);
    return top_laid(lean, white + (drawn - white) * falls, foam * (1. + (pow(vec3f(q), vec3f(1.25, 1.05, 0.95)) - 1.) * falls), film);
}
