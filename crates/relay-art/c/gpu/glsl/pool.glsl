// Light kept and shared between pixels (render/pool.c): how much falls on each small patch of what is matte. Summed in
// whole numbers, so that the order paths come in changes nothing; read from what the rounds before left.

/// A slot is eight words: the patch's name, how many paths met it, and three sums of two words each.
layout(std430, set = 1, binding = 4) buffer Pool_sums_ { uint pool_sums[]; };
/// As it is read: the name, and the light.
layout(std430, set = 1, binding = 5) buffer Pool_table_ { uvec4 pool_table[]; };
/// Counted by all: pixels that want more, samples they want, what did not fit.
layout(std430, set = 1, binding = 6) buffer Counts_ { uint counts[]; };
const uint LOST = 4u;
const uint PATCHES = 5u;
const uint DROPPED = 6u;
/// Pixels that want more after a pass.
const uint MORE = 3u;
/// Runs that lie in spare places (paths.glsl).
const uint SPARE = 7u;

const float POOL_PATCH = 0.06;
const uint TRIES = 192u;

float pool_wide(vec3 q) {
    float far = most(abs(q - S.pool_mid)) / (S.pool_reach * 2.5);
    return S.pool_reach * POOL_PATCH * mix(1., exp2(floor(log2(max(far, 1e-9))) + 1.), far > 1.);
}

/// A patch's name in 32 bits and where in the table it is looked for first, both from all 63 bits of what it is.
uvec2 pool_key(vec3 q, vec3 n) {
    float wide_ = pool_wide(q);
    uint level = to_uint(roundEven(log2(wide_ / (S.pool_reach * POOL_PATCH))));
    uvec3 at = (uvec3(to_ivec3(floor((q - S.pool_mid) / wide_)) + 65536) & uvec3(0x1ffffu));
    uvec3 way = uvec3(to_ivec3(roundEven(n * 1.49))) & uvec3(3u);
    uint hi = 0x80000000u | (min(level, 63u) << 25u) | (way.x << 23u) | (way.y << 21u) | (way.z << 19u) | (at.x << 2u) | (at.y >> 15u);
    uint lo = (at.y << 17u) | at.z;
    return uvec2(max(hash(lo ^ hash(hi)), 1u), hash(hi ^ hash(lo ^ 0x9e3779b9u)));
}

/// The light that falls on what is matte at `q`, as bright as a white thing there looks; `w` nought where none is known.
vec4 pool_at(vec3 q, vec3 n, vec2 u) {
    // Read from a little to the side, by luck: patches run into each other and show no edges.
    float wide_ = pool_wide(q);
    uvec2 key = pool_key(q + p.a * ((u.x - 0.5) * wide_) + p.b * ((u.y - 0.5) * wide_), n);
    uint i = key.y & S.pool_mask;
    for (uint k = 0u; k < TRIES; k++) {
        uvec4 got = pool_table[i];
        if (got.x == key.x) { return vec4(uintBitsToFloat(got.yzw), mix(1., 0., (got.y & got.z & got.w) == 0xffffffffu)); }
        if (got.x == 0u) { break; }
        i = (i + 1u) & S.pool_mask;
    }
    return vec4(0.);
}

void pool_add(vec3 q, vec3 n, vec3 l) {
    uvec2 key = pool_key(q, n);
    uint i = key.y & S.pool_mask;
    for (uint k = 0u; k < TRIES; k++) {
        uint was = loaded(pool_sums[i * 8u]);
        if (was == 0u) {
            // Nought is what was there, and then it is this one's now.
            uint got = atomicCompSwap(pool_sums[i * 8u], 0u, key.x);
            was = got == 0u ? key.x : got;
        }
        if (was == key.x) {
            atomicAdd(pool_sums[i * 8u + 1u], 1u);
            for (uint c = 0u; c < 3u; c++) {
                float x = min(l[c], 1e6);
                float hi = floor(x / 4096.);
                uint lo = to_uint((x - hi * 4096.) * 1048576.);
                uint old = atomicAdd(pool_sums[i * 8u + 2u + c * 2u], lo);
                atomicAdd(pool_sums[i * 8u + 3u + c * 2u], to_uint(hi) + mix(0u, 1u, old + lo < old));
            }
            return;
        }
        i = (i + 1u) & S.pool_mask;
    }
    atomicAdd(counts[LOST], 1u);
}

/// A patch met by fewer paths than this says nothing yet.
const uint ENOUGH = 12u;

/// After a round: what is known so far, as the next reads it. One that says nothing yet still stands in the way.
#ifdef IS_KEPT
layout(local_size_x = 64) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uint i = C.first + id.x;
    if (i > S.pool_mask) { return; }
    uint at = i * 8u;
    uint key = loaded(pool_sums[at]);
    uvec3 light = uvec3(0xffffffffu);
    uint n = loaded(pool_sums[at + 1u]);
    if (n >= ENOUGH) {
        vec3 l = vec3(0.);
        for (uint c = 0u; c < 3u; c++) { l[c] = (float(loaded(pool_sums[at + 3u + c * 2u])) * 4096. + float(loaded(pool_sums[at + 2u + c * 2u])) / 1048576.) / float(n); }
        light = floatBitsToUint(l);
    }
    pool_table[i] = uvec4(key, light);
    if (key != 0u) { atomicAdd(counts[PATCHES], 1u); }
}
#endif
