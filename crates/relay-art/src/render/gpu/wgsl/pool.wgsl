// Light kept and shared between pixels (pool.rs): how much falls on each small patch of what is matte. Summed in
// whole numbers, so that the order paths come in changes nothing; read from what the rounds before left.

/// Which part of a kernel's work this is.
struct Chunk { first: u32, mode: u32, round: u32, most: u32 }
var<immediate> C: Chunk;

/// A slot is eight words: the patch's name, how many paths met it, and three sums of two words each.
@group(1) @binding(4) var<storage, read_write> pool_sums: array<atomic<u32>>;
/// As it is read: the name, and the light.
@group(1) @binding(5) var<storage, read_write> pool_table: array<vec4u>;
/// Counted by all: pixels that want more, samples they want, what did not fit.
@group(1) @binding(6) var<storage, read_write> counts: array<atomic<u32>>;
const LOST = 4u;
const PATCHES = 5u;
const DROPPED = 6u;
/// Pixels that want more after a pass.
const MORE = 3u;
/// Runs that lie in spare places (paths.wgsl).
const SPARE = 7u;

const POOL_PATCH = 0.06;
const TRIES = 192u;

fn pool_wide(q: vec3f) -> f32 {
    let far = most(abs(q - S.pool_mid)) / (S.pool_reach * 2.5);
    return S.pool_reach * POOL_PATCH * select(1., exp2(floor(log2(max(far, 1e-9))) + 1.), far > 1.);
}

/// A patch's name in 32 bits and where in the table it is looked for first, both from all 63 bits of what it is.
fn pool_key(q: vec3f, n: vec3f) -> vec2u {
    let wide_ = pool_wide(q);
    let level = u32(round(log2(wide_ / (S.pool_reach * POOL_PATCH))));
    let at = (vec3u(vec3i(floor((q - S.pool_mid) / wide_)) + 65536) & vec3u(0x1ffffu));
    let way = vec3u(vec3i(round(n * 1.49))) & vec3u(3u);
    let hi = 0x80000000u | (min(level, 63u) << 25u) | (way.x << 23u) | (way.y << 21u) | (way.z << 19u) | (at.x << 2u) | (at.y >> 15u);
    let lo = (at.y << 17u) | at.z;
    return vec2u(max(hash(lo ^ hash(hi)), 1u), hash(hi ^ hash(lo ^ 0x9e3779b9u)));
}

/// The light that falls on what is matte at `q`, as bright as a white thing there looks; `w` nought where none is known.
fn pool_at(q: vec3f, n: vec3f, u: vec2f) -> vec4f {
    // Read from a little to the side, by luck: patches run into each other and show no edges.
    let wide_ = pool_wide(q);
    let key = pool_key(q + p.a * ((u.x - 0.5) * wide_) + p.b * ((u.y - 0.5) * wide_), n);
    var i = key.y & S.pool_mask;
    for (var k = 0u; k < TRIES; k++) {
        let got = pool_table[i];
        if got.x == key.x { return vec4f(bitcast<vec3f>(got.yzw), select(1., 0., (got.y & got.z & got.w) == 0xffffffffu)); }
        if got.x == 0u { break; }
        i = (i + 1u) & S.pool_mask;
    }
    return vec4f(0.);
}

fn pool_add(q: vec3f, n: vec3f, l: vec3f) {
    let key = pool_key(q, n);
    var i = key.y & S.pool_mask;
    for (var k = 0u; k < TRIES; k++) {
        var was = atomicLoad(&pool_sums[i * 8u]);
        if was == 0u {
            let got = atomicCompareExchangeWeak(&pool_sums[i * 8u], 0u, key.x);
            // One that failed by luck alone is tried again.
            if !got.exchanged && got.old_value == 0u { continue; }
            was = select(got.old_value, key.x, got.exchanged);
        }
        if was == key.x {
            atomicAdd(&pool_sums[i * 8u + 1u], 1u);
            for (var c = 0u; c < 3u; c++) {
                let x = min(l[c], 1e6);
                let hi = floor(x / 4096.);
                let lo = u32((x - hi * 4096.) * 1048576.);
                let old = atomicAdd(&pool_sums[i * 8u + 2u + c * 2u], lo);
                atomicAdd(&pool_sums[i * 8u + 3u + c * 2u], u32(hi) + select(0u, 1u, old + lo < old));
            }
            return;
        }
        i = (i + 1u) & S.pool_mask;
    }
    atomicAdd(&counts[LOST], 1u);
}

/// A patch met by fewer paths than this says nothing yet.
const ENOUGH = 12u;

/// After a round: what is known so far, as the next reads it. One that says nothing yet still stands in the way.
@compute @workgroup_size(64)
fn kept(@builtin(global_invocation_id) id: vec3u) {
    let i = C.first + id.x;
    if i > S.pool_mask { return; }
    let at = i * 8u;
    let key = atomicLoad(&pool_sums[at]);
    var light = vec3u(0xffffffffu);
    let n = atomicLoad(&pool_sums[at + 1u]);
    if n >= ENOUGH {
        var l: vec3f;
        for (var c = 0u; c < 3u; c++) { l[c] = (f32(atomicLoad(&pool_sums[at + 3u + c * 2u])) * 4096. + f32(atomicLoad(&pool_sums[at + 2u + c * 2u])) / 1048576.) / f32(n); }
        light = bitcast<vec3u>(l);
    }
    pool_table[i] = vec4u(key, light);
    if key != 0u { atomicAdd(&counts[PATCHES], 1u); }
}
