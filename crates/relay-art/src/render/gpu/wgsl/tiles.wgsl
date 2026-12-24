// Tile by tile (shoot.rs, `Tile::more`): what each pixel still wants, guessed from what its samples brought and those
// round it; and at the end what was found, as the cleaning takes it.

const FIRST_FEW = 16u;
const BLUR = 32u;
const THIN_ = 0.3;
const PLAIN = 1.6;
const POWER = 1.5;
const AIM = 0.85;

struct Chunk { first: u32, mode: u32, round: u32, most: u32 }
var<immediate> C: Chunk;
struct Sum {
    light: vec3f, square: f32,
    color: vec3f, square_color: f32,
    normal: vec3f, square_normal: f32,
    glow: vec3f, square_clear: f32,
    air: vec3f, veil: f32,
    clear: f32, subject: f32, shade: vec2f,
    shades: vec3f, n: u32,
    dull: f32, rest: u32, hair: vec2f,
}
@group(1) @binding(0) var<storage, read_write> sums: array<Sum>;
@group(1) @binding(1) var<storage, read_write> wants: array<u32>;
@group(1) @binding(2) var<storage, read_write> list: array<u32>;
/// Of each tile: samples, the error squared, that of its worst quarter, the most samples.
@group(1) @binding(3) var<storage, read_write> told: array<vec4u>;
@group(1) @binding(6) var<storage, read_write> counts: array<atomic<u32>>;

fn seen_as(l: f32) -> f32 { return select(0.4545 * pow(max(l, 0.02), -0.545), 0.15, l > 2.); }

fn plain_of(s: Sum) -> bool {
    let k = 1. / f32(s.n);
    return s.square_color * k - dot(s.color, s.color) * k * k < 2e-3 && s.square_normal * k - dot(s.normal, s.normal) * k * k < 2e-3;
}

fn spread_of(s: Sum) -> f32 {
    let n = f32(max(s.n, 2u));
    let m = lum(s.light) / n;
    return max(s.square / n - m * m, 0.) / (n - 1.);
}

fn doubt_of(s: Sum) -> f32 {
    if s.shade.y <= 0. { return 0.; }
    let k = s.shade.x / s.shade.y;
    return max((s.shades.x - 2. * k * s.shades.y + k * k * s.shades.z) / (s.shade.y * s.shade.y), 0.);
}

fn error_of(s: Sum) -> f32 {
    let l = (lum(s.light) + lum(s.air)) / f32(max(s.n, 1u)) * S.exposure;
    // A shadow on nothing is noise too.
    return sqrt(spread_of(s)) * S.exposure * seen_as(l) + sqrt(doubt_of(s)) * 0.7;
}

/// The variance of how much of the pixel anything is in.
fn thin_of(s: Sum) -> f32 {
    let k = 1. / f32(max(s.n, 1u));
    return max(s.square_clear * k - s.clear * k * s.clear * k, 0.) / f32(max(s.n, 2u) - 1u);
}

var<workgroup> own: array<f32, 256>;
var<workgroup> plain: array<u32, 256>;
var<workgroup> active_: array<u32, 256>;
var<workgroup> shared_: f32;
var<workgroup> first_: u32;

/// How many more every pixel of a tile wants, and the list of those that do. `C.mode` nought: the first of all.
@compute @workgroup_size(16, 16)
fn wanting(@builtin(workgroup_id) group: vec3u, @builtin(local_invocation_id) id: vec3u, @builtin(local_invocation_index) me: u32) {
    // `first`: the row this part of them begins at.
    let tile = vec2u(group.x, group.y + C.first / 16u);
    let at = tile * 16u + id.xy;
    let there = at.x < S.size.x && at.y < S.band_rows;
    let px = at.y * S.size.x + at.x;
    let top = S.samples;
    if C.mode == 0u {
        if there {
            var none: Sum;
            sums[px] = none;
            wants[px] = min(top, FIRST_FEW);
        }
        active_[me] = select(0u, wants[px], there);
    } else {
        let moves = has(MOVES);
        own[me] = -1.;
        plain[me] = 0u;
        var n = 0u;
        if there {
            let s = sums[px];
            n = s.n;
            let q = plain_of(s);
            let e = error_of(s) + select(0., THIN_ * sqrt(thin_of(s)), moves);
            own[me] = e * e * f32(n) / select(1., PLAIN * PLAIN, has(CLEANS) && q);
            plain[me] = select(0u, 1u, q);
        }
        workgroupBarrier();
        // Where light comes by rarely, most pixels of a wall saw none yet and think themselves done: what all the
        // plain ones of a tile saw between them counts for each. Added up by one, in one order.
        if me == 0u {
            var some = 0.;
            var many = 0.;
            for (var i = 0u; i < 256u; i++) { if plain[i] != 0u { some += own[i]; many += 1.; } }
            shared_ = some / max(many, 1.);
        }
        workgroupBarrier();
        active_[me] = 0u;
        if there {
            var sum = 0.;
            var all = 0.;
            for (var dy = -1; dy <= 1; dy++) {
                for (var dx = -1; dx <= 1; dx++) {
                    let q = vec2i(id.xy) + vec2i(dx, dy);
                    if q.x < 0 || q.y < 0 || q.x > 15 || q.y > 15 { continue; }
                    let o = own[q.y * 16 + q.x];
                    if o < 0. { continue; }
                    let k = f32((2 - abs(dx)) * (2 - abs(dy)));
                    sum += o * k;
                    all += k;
                }
            }
            // The deviation of one sample, over what is let pass.
            let much = sqrt(max(max(sum / all, own[me] * 0.5), select(0., shared_, plain[me] != 0u))) / max(S.noise * AIM, 1e-5);
            var need = n;
            if n < top { need = (u32(min(f32(FIRST_FEW) * pow(much / sqrt(f32(FIRST_FEW)), POWER), f32(top))) + 3u) / 4u * 4u; }
            if moves && plain[me] == 0u { need = max(need, min(BLUR, top)); }
            var want = n;
            if need > n { want = min(clamp(need, n + 4u, n * 2u), top); }
            wants[px] = want;
            active_[me] = want - n;
        }
    }
    workgroupBarrier();
    if me == 0u {
        var many = 0u;
        var more_ = 0u;
        var worst = 0u;
        for (var i = 0u; i < 256u; i++) { many += select(0u, 1u, active_[i] > 0u); more_ += active_[i]; worst = max(worst, active_[i]); }
        first_ = atomicAdd(&counts[0], many);
        atomicAdd(&counts[1], more_);
        atomicMax(&counts[2], worst);
    }
    workgroupBarrier();
    if active_[me] > 0u {
        var before = 0u;
        for (var i = 0u; i < me; i++) { before += select(0u, 1u, active_[i] > 0u); }
        list[first_ + before] = px;
    }
}

var<workgroup> quarter: array<vec2f, 256>;

/// What is said of a tile when all is done.
@compute @workgroup_size(16, 16)
fn telling(@builtin(workgroup_id) group: vec3u, @builtin(local_invocation_id) id: vec3u, @builtin(local_invocation_index) me: u32) {
    // `first`: the row this part of them begins at.
    let tile = vec2u(group.x, group.y + C.first / 16u);
    let at = tile * 16u + id.xy;
    let end = vec2u(S.size.x, S.band_rows);
    quarter[me] = vec2f(-1., 0.);
    if all(at < end) {
        let s = sums[at.y * S.size.x + at.x];
        quarter[me] = vec2f(error_of(s), f32(s.n));
    }
    workgroupBarrier();
    if me != 0u { return; }
    let size = min(end - min(tile * 16u, end), vec2u(16u));
    var parts: array<vec2f, 4>;
    var n = 0.;
    var top = 0.;
    var all_ = 0.;
    for (var i = 0u; i < 256u; i++) {
        let q = quarter[i];
        if q.x < 0. { continue; }
        let k = min(i % 16u * 2u / max(size.x, 1u), 1u) + min(i / 16u * 2u / max(size.y, 1u), 1u) * 2u;
        parts[k] += vec2f(q.x * q.x, 1.);
        n += q.y;
        top = max(top, q.y);
        all_ += q.x * q.x;
    }
    // The worst quarter of a tile speaks for it: a speck in a corner is not lost in the rest.
    var worst = 0.;
    for (var i = 0u; i < 4u; i++) { if parts[i].y > 0. { worst = max(worst, sqrt(parts[i].x / parts[i].y)); } }
    told[tile.y * ((S.size.x + 15u) / 16u) + tile.x] = vec4u(u32(n), bitcast<u32>(all_), bitcast<u32>(worst), u32(top));
}
