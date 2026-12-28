// Tile by tile (shoot.rs, `Tile::more`): what each pixel still wants, guessed from what its samples brought and those
// round it; and at the end what was found, as the cleaning takes it.

const uint FIRST_FEW = 16u;
const uint BLUR = 32u;
const float THIN_ = 0.3;
const float PLAIN = 1.6;
const float POWER = 1.5;
const float AIM = 0.85;

layout(std430, set = 1, binding = 0) buffer Sums_ { Sum sums[]; };
layout(std430, set = 1, binding = 1) buffer Wants_ { uint wants[]; };
layout(std430, set = 1, binding = 2) buffer List_ { uint list[]; };
/// Of each tile: samples, the error squared, that of its worst quarter, the most samples.
layout(std430, set = 1, binding = 3) buffer Told_ { uvec4 told[]; };
layout(std430, set = 1, binding = 6) buffer Counts_ { uint counts[]; };

float seen_as(float l) { return mix(0.4545 * pow(max(l, 0.02), -0.545), 0.15, l > 2.); }

bool plain_of(Sum s) {
    float k = 1. / float(s.n);
    return s.square_color * k - dot(s.color, s.color) * k * k < 2e-3 && s.square_normal * k - dot(s.normal, s.normal) * k * k < 2e-3;
}

float spread_of(Sum s) {
    float n = float(max(s.n, 2u));
    float m = lum(s.light) / n;
    return max(s.square / n - m * m, 0.) / (n - 1.);
}

float doubt_of(Sum s) {
    if (s.shade.y <= 0.) { return 0.; }
    float k = s.shade.x / s.shade.y;
    return max((s.shades.x - 2. * k * s.shades.y + k * k * s.shades.z) / (s.shade.y * s.shade.y), 0.);
}

float error_of(Sum s) {
    float l = (lum(s.light) + lum(s.air)) / float(max(s.n, 1u)) * S.exposure;
    // A shadow on nothing is noise too.
    return sqrt(spread_of(s)) * S.exposure * seen_as(l) + sqrt(doubt_of(s)) * 0.7;
}

/// The variance of how much of the pixel anything is in.
float thin_of(Sum s) {
    float k = 1. / float(max(s.n, 1u));
    return max(s.square_clear * k - s.clear * k * s.clear * k, 0.) / float(max(s.n, 2u) - 1u);
}

shared float[256] own;
shared uint[256] plain;
shared uint[256] active_;
shared float shared_;
shared uint first_;

/// How many more every pixel of a tile wants, and the list of those that do. `C.mode` nought: the first of all.
#ifdef IS_WANTING
layout(local_size_x = 16, local_size_y = 16) in;
void main() {
    uvec3 group = gl_WorkGroupID;
    uvec3 id = gl_LocalInvocationID;
    uint me = gl_LocalInvocationIndex;
    // `first`: the row this part of them begins at.
    uvec2 tile = uvec2(group.x, group.y + C.first / 16u);
    uvec2 at = tile * 16u + id.xy;
    bool there = at.x < S.size.x && at.y < S.band_rows;
    uint px = at.y * S.size.x + at.x;
    uint top = S.samples;
    if (C.mode == 0u) {
        if (there) {
            Sum none = {};
            sums[px] = none;
            wants[px] = min(top, FIRST_FEW);
        }
        active_[me] = mix(0u, wants[px], there);
    } else {
        bool moves = has(MOVES);
        own[me] = -1.;
        plain[me] = 0u;
        uint n = 0u;
        if (there) {
            Sum s = sums[px];
            n = s.n;
            bool q = plain_of(s);
            float e = error_of(s) + mix(0., THIN_ * sqrt(thin_of(s)), moves);
            own[me] = e * e * float(n) / mix(1., PLAIN * PLAIN, has(CLEANS) && q);
            plain[me] = mix(0u, 1u, q);
        }
        barrier();
        // Where light comes by rarely, most pixels of a wall saw none yet and think themselves done: what all the
        // plain ones of a tile saw between them counts for each. Added up by one, in one order.
        if (me == 0u) {
            float some = 0.;
            float many = 0.;
            for (uint i = 0u; i < 256u; i++) { if (plain[i] != 0u) { some += own[i]; many += 1.; } }
            shared_ = some / max(many, 1.);
        }
        barrier();
        active_[me] = 0u;
        if (there) {
            float sum = 0.;
            float all = 0.;
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    ivec2 q = ivec2(id.xy) + ivec2(dx, dy);
                    if (q.x < 0 || q.y < 0 || q.x > 15 || q.y > 15) { continue; }
                    float o = own[q.y * 16 + q.x];
                    if (o < 0.) { continue; }
                    float k = float((2 - abs(dx)) * (2 - abs(dy)));
                    sum += o * k;
                    all += k;
                }
            }
            // The deviation of one sample, over what is let pass.
            float much = sqrt(max(max(sum / all, own[me] * 0.5), mix(0., shared_, plain[me] != 0u))) / max(S.noise * AIM, 1e-5);
            uint need = n;
            if (n < top) { need = (to_uint(min(float(FIRST_FEW) * pow(much / sqrt(float(FIRST_FEW)), POWER), float(top))) + 3u) / 4u * 4u; }
            if (moves && plain[me] == 0u) { need = max(need, min(BLUR, top)); }
            uint want = n;
            if (need > n) { want = min(clamp(need, n + 4u, n * 2u), top); }
            wants[px] = want;
            active_[me] = want - n;
        }
    }
    barrier();
    if (me == 0u) {
        uint many = 0u;
        uint more_ = 0u;
        uint worst = 0u;
        for (uint i = 0u; i < 256u; i++) { many += mix(0u, 1u, active_[i] > 0u); more_ += active_[i]; worst = max(worst, active_[i]); }
        first_ = atomicAdd(counts[0], many);
        atomicAdd(counts[1], more_);
        atomicMax(counts[2], worst);
    }
    barrier();
    if (active_[me] > 0u) {
        uint before = 0u;
        for (uint i = 0u; i < me; i++) { before += mix(0u, 1u, active_[i] > 0u); }
        list[first_ + before] = px;
    }
}
#endif

shared vec2[256] quarter;

/// What is said of a tile when all is done.
#ifdef IS_TELLING
layout(local_size_x = 16, local_size_y = 16) in;
void main() {
    uvec3 group = gl_WorkGroupID;
    uvec3 id = gl_LocalInvocationID;
    uint me = gl_LocalInvocationIndex;
    // `first`: the row this part of them begins at.
    uvec2 tile = uvec2(group.x, group.y + C.first / 16u);
    uvec2 at = tile * 16u + id.xy;
    uvec2 end = uvec2(S.size.x, S.band_rows);
    quarter[me] = vec2(-1., 0.);
    if (all(lessThan(at, end))) {
        Sum s = sums[at.y * S.size.x + at.x];
        quarter[me] = vec2(error_of(s), float(s.n));
    }
    barrier();
    if (me != 0u) { return; }
    uvec2 size = min(end - min(tile * 16u, end), uvec2(16u));
    vec2[4] parts = {};
    float n = 0.;
    float top = 0.;
    float all_ = 0.;
    for (uint i = 0u; i < 256u; i++) {
        vec2 q = quarter[i];
        if (q.x < 0.) { continue; }
        uint k = min(i % 16u * 2u / max(size.x, 1u), 1u) + min(i / 16u * 2u / max(size.y, 1u), 1u) * 2u;
        parts[k] += vec2(q.x * q.x, 1.);
        n += q.y;
        top = max(top, q.y);
        all_ += q.x * q.x;
    }
    // The worst quarter of a tile speaks for it: a speck in a corner is not lost in the rest.
    float worst = 0.;
    for (uint i = 0u; i < 4u; i++) { if (parts[i].y > 0.) { worst = max(worst, sqrt(parts[i].x / parts[i].y)); } }
    told[tile.y * ((S.size.x + 15u) / 16u) + tile.x] = uvec4(to_uint(n), floatBitsToUint(all_), floatBitsToUint(worst), to_uint(top));
}
#endif
