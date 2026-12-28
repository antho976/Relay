// What a fire makes of what stands in it (src/fx/char.rs, which says what each number is for).

struct Made { bool some; vec3 color; float rough; float metal; vec3 glow; vec3 n; float dull; };
const uint CHAR_WORDS = 20u;

uint char_mixed(ivec3 at, uint seed) {
    uvec3 q = uvec3(at);
    uint h = (q.x * 0x9e3779b1u) ^ (q.y * 0x85ebca77u) ^ (q.z * 0xc2b2ae3du) ^ seed;
    h = (h ^ (h >> 15u)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12u)) * 0x297a2d39u;
    return h ^ (h >> 15u);
}
float char_cloud(vec3 p, uint seed) {
    vec3 base = floor(p);
    vec3 x = p - base;
    vec3 w = x * x * (3. - 2. * x);
    ivec3 i = to_ivec3(base);
    float[8] v = {};
    for (uint k = 0u; k < 8u; k++) { v[k] = float(char_mixed(i + ivec3(uvec3(k & 1u, (k >> 1u) & 1u, k >> 2u)), seed) >> 8u) / 8388608. - 1.; }
    return mix(mix(mix(v[0], v[1], w.x), mix(v[2], v[3], w.x), w.y), mix(mix(v[4], v[5], w.x), mix(v[6], v[7], w.x), w.y), w.z);
}
vec2 char_blocks(vec3 p, uint seed) {
    vec3 base = floor(p);
    vec3 x = p - base;
    ivec3 i = to_ivec3(base);
    float a = 9.;
    float b = 9.;
    vec3 pa = vec3(0.);
    vec3 pb = vec3(0.);
    float own = 0.;
    for (int k = 0; k < 27; k++) {
        ivec3 o = ivec3(k % 3, k / 3 % 3, k / 9) - 1;
        uint h = char_mixed(i + o, seed);
        vec3 q = vec3(o) + 0.12 + 0.76 * vec3(uvec3(h & 1023u, (h >> 10u) & 1023u, (h >> 20u) & 1023u)) / 1023. - x;
        float d = dot(q, q);
        if (d < a) { b = a; pb = pa; a = d; pa = q; own = float(h >> 22u) / 1023.; } else if (d < b) { b = d; pb = q; }
    }
    return vec2((b - a) * 0.5 / max(length(pb - pa), 1e-4), own);
}
vec3 char_cracked(vec3 p, uint seed) {
    vec3 q = p + vec3(char_cloud(p * 1.9, seed ^ 1u), char_cloud(p.yzx * 1.9, seed ^ 2u), char_cloud(p.zxy * 1.9, seed ^ 3u)) * 0.17;
    vec2 c = char_blocks(q, seed);
    float small = char_blocks(q * 2.7, seed ^ 5u).x;
    return vec3(0.17 * eased(0., 0.13, c.x) + 0.045 * eased(0., 0.16, small) + 0.014 * char_cloud(p * 9., seed ^ 7u) + 0.07 * c.y, c.x, c.y);
}

const ivec2[17] CHAR_BESIDE = ivec2[17](ivec2(0, 0), ivec2(5, 0), ivec2(-5, 0), ivec2(0, 5), ivec2(0, -5), ivec2(14, 14), ivec2(-14, 14), ivec2(14, -14), ivec2(-14, -14), ivec2(40, 0), ivec2(-40, 0), ivec2(0, 40), ivec2(0, -40), ivec2(80, 80), ivec2(-80, 80), ivec2(80, -80), ivec2(-80, -80));
bool char_tile(uint what, uint tile) { return ((heap[glow_word(18u) + what * 2u + (tile >> 5u)] >> (tile & 31u)) & 1u) != 0u; }

/// Of what a place is that fine tiles lie on, or what its material's name says: 0 stone, 1 wood, 2 cloth, 3 metal.
uint char_stuff(uint mat, vec2 uv) {
    uint g = mats[mat].grain;
    if (g != NONE) {
        uint side = heap[g + 1u];
        ivec2 at = ivec2(min(to_uvec2(fract(vec2(uv.x, 1. - uv.y) * mats[mat].grain_by) * float(side)), uvec2(side - 1u)));
        ivec2[17] beside = CHAR_BESIDE;
        for (uint i = 0u; i < 17u; i++) {
            uvec2 q = uvec2((at + beside[i] + int(side)) % int(side));
            uint mark = heap[heap[g] + q.y * side + q.x];
            uint low = mark & 63u;
            uint high = (mark >> 8u) & 63u;
            bool first = (mark >> 24u) >= 128u;
            for (uint j = 0u; j < 2u; j++) {
                uint tile = mix(high, low, first == (j == 0u));
                if (tile == 0u || char_tile(3u, tile)) { continue; }
                for (uint k = 0u; k < 3u; k++) { if (char_tile(k, tile)) { return k + 1u; } }
                return 0u;
            }
        }
    }
    return (mats[mat].flags >> 9u) & 3u;
}

Made char_on(uint c, vec3 at, vec3 n, uint of_, vec3 color0, float rough, float metal, bool whole) {
    Made o = {};
    vec3 q = at - f3(c);
    float r_ = f(c + 3u);
    float h = f(c + 4u);
    if (q.z < -1.2 * r_ || q.z > 1.3 * h || dot(q.xy, q.xy) > 6.3 * r_ * r_) { return o; }
    float block = f(c + 5u);
    uint seed = heap[c + 6u];
    uint ramp = c + 8u;
    float by_ = f(c + 17u);
    float rho = length(q.xy) / r_;
    float uneven = char_cloud(q * (3.1 / r_), seed ^ 11u);
    float faces = dot(n, unit(vec3(0., 0., 0.3 * h) - q));
    float z = q.z / h;
    float burnt = eased(-0.75 * r_, 0.05 * r_, q.z + 0.2 * r_ * uneven) * (1. - eased(0.6, 1.05, z + 0.12 * uneven)) * (1. - eased(0.8, 1.5, rho + 0.2 * uneven));
    float near_ = 1. - eased(0.3, 0.8, rho);
    float side = near_ + (1. - near_) * (0.12 + 0.88 * eased(-0.3, 0.5, faces));
    float hot = eased(-0.1 * r_, 0.45 * r_, q.z) * (1. - eased(0.12, 0.62, z + 0.1 * uneven)) * (1. - eased(0.35, 1.2, rho)) * side;
    o.n = n;
    o.metal = metal;
    if (of_ == 0u || of_ == 3u) {
        float soot = (1. - eased(0.9, 2.4, rho + 0.35 * uneven)) * eased(-1.1 * r_, 0., q.z) * (1. - eased(0.7, 1.25, z)) * (0.3 + 0.7 * eased(-0.35, 0.5, faces));
        if (soot <= 0.004) { return o; }
        o.some = true;
        o.color = color0 * (1. - 0.82 * soot);
        o.rough = rough + max(0.88 - rough, 0.) * soot * 0.8;
        o.metal = metal * (1. - 0.75 * soot);
        o.dull = 1. - 0.6 * soot;
        return o;
    }
    if (burnt <= 0.004) { return o; }
    o.some = true;
    vec3 color = color0 * (1. + (vec3(0.30, 0.20, 0.14) - 1.) * eased(0., 0.45, burnt));
    if (whole) {
        float k = eased(0.3, 0.6, burnt);
        o.color = mix(color, vec3(0.022), k);
        o.rough = mix(rough, 0.75, k);
        o.dull = 1. - 0.75 * k;
        return o;
    }
    vec3 p_ = q / block;
    float puff = char_cloud(p_ * 0.55, seed ^ 13u) + 0.5 * char_cloud(p_ * 1.7, seed ^ 17u);
    float breath = 0.8 + 0.2 * sin(TAU * (f(c + 7u) + 0.5 * puff));
    if (of_ == 2u) {
        float k = eased(0.12, 0.4, burnt + 0.12 * puff);
        float w = char_cloud(p_ * 0.9, seed ^ 19u) + 0.5 * char_cloud(p_ * 2.3, seed ^ 23u) + 0.25 * char_cloud(p_ * 5.9, seed ^ 29u);
        float line_ = 1. - eased(0.02, 0.10, abs(w));
        float warm = max(hot, 0.8 * side * eased(-0.8 * r_, 0.1 * r_, q.z) * (1. - eased(0.12, 0.62, z)));
        float ash = eased(0.08, 0.3, w) * eased(0.2, 0.75, warm + 0.25 * puff) * (0.35 + 0.65 * eased(-0.2, 0.6, n.z));
        float deep = line_ * eased(0.25, 0.7, warm + 0.2 * puff) * breath;
        o.color = mix(color, (0.009 + 0.14 * ash) * vec3(1., 0.97, 0.93), k);
        o.rough = mix(rough, 0.86, k);
        o.dull = 1. - 0.8 * k;
        o.glow = heat_of(ramp, 0.2 + 0.42 * deep) * (1.5 * deep * k * by_);
        return o;
    }
    vec3 l = char_cracked(p_, seed);
    float wall = l.y;
    float own = l.z;
    float k = eased(0.1, 0.62, burnt + 0.14 * (own - 0.5) + 0.12 * puff);
    float wide_ = 0.025 + 0.045 * clamp(0.5 + 0.5 * puff, 0., 1.);
    float crack = 1. - eased(0.25 * wide_, wide_, wall);
    float deep = crack * eased(0.27, 0.9, 0.85 * hot + 0.42 * puff + 0.12 * (own - 0.5)) * breath;
    float g = max(deep, exp(-wall / 0.09) * eased(0.55, 1., hot + 0.2 * puff) * 0.22);
    o.glow = heat_of(ramp, 0.16 + 0.5 * g) * (2.4 * g * sqrt(g) * k * by_);
    float top = eased(0.3, 1., n.z + 0.4 * puff) * eased(0.1, 0.6, burnt);
    float rim = (1. - eased(0.05, 0.17, wall)) * eased(0.35, 0.8, hot);
    float ash = min(0.75 * top * eased(-0.35, 0.5, puff + 0.5 * char_cloud(p_ * 6., seed ^ 31u)) + 0.25 * rim, 0.9) * (1. - crack);
    float black = (0.006 + 0.012 * own) * (1. - 0.75 * crack);
    o.color = mix(color, mix(black, 0.13, ash) * vec3(1., 0.98, 0.96), k);
    o.rough = mix(rough, mix(0.6 + 0.26 * own, 0.92, max(ash, crack)), k);
    o.metal = metal * (1. - k);
    o.dull = 1. - 0.75 * k;
    vec3 a = unit(cross(mix(vec3(1., 0., 0.), vec3(0., 0., 1.), bvec3(abs(n.z) < 0.9)), n));
    vec3 b = cross(n, a);
    vec2 lean = vec2(char_cracked(p_ + a * 0.045, seed).x - l.x, char_cracked(p_ + b * 0.045, seed).x - l.x) / 0.045 * k;
    o.n = unit(n - a * lean.x - b * lean.y);
    return o;
}
