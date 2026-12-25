// What a fire makes of what stands in it (src/fx/char.rs, which says what each number is for).

struct Made { some: bool, color: vec3f, rough: f32, metal: f32, glow: vec3f, n: vec3f, dull: f32 }
const CHAR_WORDS = 20u;

fn char_mixed(at: vec3i, seed: u32) -> u32 {
    let q = bitcast<vec3u>(at);
    var h = (q.x * 0x9e3779b1u) ^ (q.y * 0x85ebca77u) ^ (q.z * 0xc2b2ae3du) ^ seed;
    h = (h ^ (h >> 15u)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12u)) * 0x297a2d39u;
    return h ^ (h >> 15u);
}
fn char_cloud(p: vec3f, seed: u32) -> f32 {
    let base = floor(p);
    let x = p - base;
    let w = x * x * (3. - 2. * x);
    let i = vec3i(base);
    var v: array<f32, 8>;
    for (var k = 0u; k < 8u; k++) { v[k] = f32(char_mixed(i + vec3i(vec3u(k & 1u, (k >> 1u) & 1u, k >> 2u)), seed) >> 8u) / 8388608. - 1.; }
    return mix(mix(mix(v[0], v[1], w.x), mix(v[2], v[3], w.x), w.y), mix(mix(v[4], v[5], w.x), mix(v[6], v[7], w.x), w.y), w.z);
}
fn char_blocks(p: vec3f, seed: u32) -> vec2f {
    let base = floor(p);
    let x = p - base;
    let i = vec3i(base);
    var a = 9.;
    var b = 9.;
    var pa = vec3f(0.);
    var pb = vec3f(0.);
    var own = 0.;
    for (var k = 0; k < 27; k++) {
        let o = vec3i(k % 3, k / 3 % 3, k / 9) - 1;
        let h = char_mixed(i + o, seed);
        let q = vec3f(o) + 0.12 + 0.76 * vec3f(vec3u(h & 1023u, (h >> 10u) & 1023u, (h >> 20u) & 1023u)) / 1023. - x;
        let d = dot(q, q);
        if d < a { b = a; pb = pa; a = d; pa = q; own = f32(h >> 22u) / 1023.; } else if d < b { b = d; pb = q; }
    }
    return vec2f((b - a) * 0.5 / max(length(pb - pa), 1e-4), own);
}
fn char_cracked(p: vec3f, seed: u32) -> vec3f {
    let q = p + vec3f(char_cloud(p * 1.9, seed ^ 1u), char_cloud(p.yzx * 1.9, seed ^ 2u), char_cloud(p.zxy * 1.9, seed ^ 3u)) * 0.17;
    let c = char_blocks(q, seed);
    let small = char_blocks(q * 2.7, seed ^ 5u).x;
    return vec3f(0.17 * eased(0., 0.13, c.x) + 0.045 * eased(0., 0.16, small) + 0.014 * char_cloud(p * 9., seed ^ 7u) + 0.07 * c.y, c.x, c.y);
}

const CHAR_BESIDE = array<vec2i, 17>(vec2i(0, 0), vec2i(5, 0), vec2i(-5, 0), vec2i(0, 5), vec2i(0, -5), vec2i(14, 14), vec2i(-14, 14), vec2i(14, -14), vec2i(-14, -14), vec2i(40, 0), vec2i(-40, 0), vec2i(0, 40), vec2i(0, -40), vec2i(80, 80), vec2i(-80, 80), vec2i(80, -80), vec2i(-80, -80));
fn char_tile(what: u32, tile: u32) -> bool { return ((heap[glow_word(18u) + what * 2u + (tile >> 5u)] >> (tile & 31u)) & 1u) != 0u; }

/// Of what a place is that fine tiles lie on, or what its material's name says: 0 stone, 1 wood, 2 cloth, 3 metal.
fn char_stuff(mat: u32, uv: vec2f) -> u32 {
    let g = mats[mat].grain;
    if g != NONE {
        let side = heap[g + 1u];
        let at = vec2i(min(vec2u(fract(vec2f(uv.x, 1. - uv.y) * mats[mat].grain_by) * f32(side)), vec2u(side - 1u)));
        var beside = CHAR_BESIDE;
        for (var i = 0u; i < 17u; i++) {
            let q = vec2u((at + beside[i] + i32(side)) % i32(side));
            let mark = heap[heap[g] + q.y * side + q.x];
            let low = mark & 63u;
            let high = (mark >> 8u) & 63u;
            let first = (mark >> 24u) >= 128u;
            for (var j = 0u; j < 2u; j++) {
                let tile = select(high, low, first == (j == 0u));
                if tile == 0u || char_tile(3u, tile) { continue; }
                for (var k = 0u; k < 3u; k++) { if char_tile(k, tile) { return k + 1u; } }
                return 0u;
            }
        }
    }
    return (mats[mat].flags >> 9u) & 3u;
}

fn char_on(c: u32, at: vec3f, n: vec3f, of_: u32, color0: vec3f, rough: f32, metal: f32, whole: bool) -> Made {
    var o: Made;
    let q = at - f3(c);
    let r_ = f(c + 3u);
    let h = f(c + 4u);
    if q.z < -1.2 * r_ || q.z > 1.3 * h || dot(q.xy, q.xy) > 6.3 * r_ * r_ { return o; }
    let block = f(c + 5u);
    let seed = heap[c + 6u];
    let ramp = c + 8u;
    let by_ = f(c + 17u);
    let rho = length(q.xy) / r_;
    let uneven = char_cloud(q * (3.1 / r_), seed ^ 11u);
    let faces = dot(n, unit(vec3f(0., 0., 0.3 * h) - q));
    let z = q.z / h;
    let burnt = eased(-0.75 * r_, 0.05 * r_, q.z + 0.2 * r_ * uneven) * (1. - eased(0.6, 1.05, z + 0.12 * uneven)) * (1. - eased(0.8, 1.5, rho + 0.2 * uneven));
    let near_ = 1. - eased(0.3, 0.8, rho);
    let side = near_ + (1. - near_) * (0.12 + 0.88 * eased(-0.3, 0.5, faces));
    let hot = eased(-0.1 * r_, 0.45 * r_, q.z) * (1. - eased(0.12, 0.62, z + 0.1 * uneven)) * (1. - eased(0.35, 1.2, rho)) * side;
    o.n = n;
    o.metal = metal;
    if of_ == 0u || of_ == 3u {
        let soot = (1. - eased(0.9, 2.4, rho + 0.35 * uneven)) * eased(-1.1 * r_, 0., q.z) * (1. - eased(0.7, 1.25, z)) * (0.3 + 0.7 * eased(-0.35, 0.5, faces));
        if soot <= 0.004 { return o; }
        o.some = true;
        o.color = color0 * (1. - 0.82 * soot);
        o.rough = rough + max(0.88 - rough, 0.) * soot * 0.8;
        o.metal = metal * (1. - 0.75 * soot);
        o.dull = 1. - 0.6 * soot;
        return o;
    }
    if burnt <= 0.004 { return o; }
    o.some = true;
    let color = color0 * (1. + (vec3f(0.30, 0.20, 0.14) - 1.) * eased(0., 0.45, burnt));
    if whole {
        let k = eased(0.3, 0.6, burnt);
        o.color = mix(color, vec3f(0.022), k);
        o.rough = mix(rough, 0.75, k);
        o.dull = 1. - 0.75 * k;
        return o;
    }
    let p_ = q / block;
    let puff = char_cloud(p_ * 0.55, seed ^ 13u) + 0.5 * char_cloud(p_ * 1.7, seed ^ 17u);
    let breath = 0.8 + 0.2 * sin(TAU * (f(c + 7u) + 0.5 * puff));
    if of_ == 2u {
        let k = eased(0.12, 0.4, burnt + 0.12 * puff);
        let w = char_cloud(p_ * 0.9, seed ^ 19u) + 0.5 * char_cloud(p_ * 2.3, seed ^ 23u) + 0.25 * char_cloud(p_ * 5.9, seed ^ 29u);
        let line_ = 1. - eased(0.02, 0.10, abs(w));
        let warm = max(hot, 0.8 * side * eased(-0.8 * r_, 0.1 * r_, q.z) * (1. - eased(0.12, 0.62, z)));
        let ash = eased(0.08, 0.3, w) * eased(0.2, 0.75, warm + 0.25 * puff) * (0.35 + 0.65 * eased(-0.2, 0.6, n.z));
        let deep = line_ * eased(0.25, 0.7, warm + 0.2 * puff) * breath;
        o.color = mix(color, (0.009 + 0.14 * ash) * vec3f(1., 0.97, 0.93), k);
        o.rough = mix(rough, 0.86, k);
        o.dull = 1. - 0.8 * k;
        o.glow = heat_of(ramp, 0.2 + 0.42 * deep) * (1.5 * deep * k * by_);
        return o;
    }
    let l = char_cracked(p_, seed);
    let wall = l.y;
    let own = l.z;
    let k = eased(0.1, 0.62, burnt + 0.14 * (own - 0.5) + 0.12 * puff);
    let wide_ = 0.025 + 0.045 * clamp(0.5 + 0.5 * puff, 0., 1.);
    let crack = 1. - eased(0.25 * wide_, wide_, wall);
    let deep = crack * eased(0.27, 0.9, 0.85 * hot + 0.42 * puff + 0.12 * (own - 0.5)) * breath;
    let g = max(deep, exp(-wall / 0.09) * eased(0.55, 1., hot + 0.2 * puff) * 0.22);
    o.glow = heat_of(ramp, 0.16 + 0.5 * g) * (2.4 * g * sqrt(g) * k * by_);
    let top = eased(0.3, 1., n.z + 0.4 * puff) * eased(0.1, 0.6, burnt);
    let rim = (1. - eased(0.05, 0.17, wall)) * eased(0.35, 0.8, hot);
    let ash = min(0.75 * top * eased(-0.35, 0.5, puff + 0.5 * char_cloud(p_ * 6., seed ^ 31u)) + 0.25 * rim, 0.9) * (1. - crack);
    let black = (0.006 + 0.012 * own) * (1. - 0.75 * crack);
    o.color = mix(color, mix(black, 0.13, ash) * vec3f(1., 0.98, 0.96), k);
    o.rough = mix(rough, mix(0.6 + 0.26 * own, 0.92, max(ash, crack)), k);
    o.metal = metal * (1. - k);
    o.dull = 1. - 0.75 * k;
    let a = unit(cross(select(vec3f(1., 0., 0.), vec3f(0., 0., 1.), abs(n.z) < 0.9), n));
    let b = cross(n, a);
    let lean = vec2f(char_cracked(p_ + a * 0.045, seed).x - l.x, char_cracked(p_ + b * 0.045, seed).x - l.x) / 0.045 * k;
    o.n = unit(n - a * lean.x - b * lean.y);
    return o;
}
