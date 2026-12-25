// Noise taken out by looking wider and wider round each pixel (shoot.rs, `Film::cleaned`), and what is given back.

/// `mode`: how far apart the pixels looked at are, or for the last whether it was cleaned; `first`: the row begun at.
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
/// The way a pixel faces, and how much of it is clear.
@group(1) @binding(1) var<storage, read_write> ways: array<vec4f>;
/// How unsure its colour, its way and that are; and 1 where there is nothing at all.
@group(1) @binding(2) var<storage, read_write> unsure: array<vec4f>;
/// Its colour, evened out: from, and to.
@group(1) @binding(3) var<storage, read_write> tint: array<vec4f>;
@group(1) @binding(4) var<storage, read_write> tint2: array<vec4f>;
/// Light without the colour, and how much is clear.
@group(1) @binding(5) var<storage, read_write> light: array<vec4f>;
@group(1) @binding(6) var<storage, read_write> light2: array<vec4f>;
/// Its noise, how much of the floor's light gets there, the noise of that, and whether the floor is there.
@group(1) @binding(7) var<storage, read_write> dim: array<vec4f>;
@group(1) @binding(8) var<storage, read_write> dim2: array<vec4f>;
/// What each step says to the next; at the end what is given back.
@group(1) @binding(9) var<storage, read_write> told: array<vec2f>;

const BELL = array<f32, 3>(0.375, 0.25, 0.0625);

struct At { px: u32, q: vec2i, there: bool }
fn here(id: vec3u) -> At {
    let q = vec2u(id.x, id.y + C.first);
    return At(q.y * S.size.x + q.x, vec2i(q), q.x < S.size.x && q.y < S.band_rows);
}
/// A pixel that far off; `NONE` past the edge.
fn beside(q: vec2i, d: vec2i) -> u32 {
    let p = q + d;
    if p.x < 0 || p.y < 0 || p.x >= i32(S.size.x) || p.y >= i32(S.band_rows) { return NONE; }
    return u32(p.y) * S.size.x + u32(p.x);
}

fn variance(k: u32) -> vec3f {
    let s = sums[k];
    let n = f32(max(s.n, 1u));
    let c = s.color / n;
    let w = s.normal / n;
    let a = s.clear / n;
    return max(vec3f(s.square_color / n - dot(c, c), s.square_normal / n - dot(w, w), s.square_clear / n - a * a), vec3f(0.)) / f32(max(s.n, 2u) - 1u);
}

/// How unlike two pixels are in colour, the way they face and how much shows through; as much as
/// they may differ by luck is no difference.
fn apart(i: u32, j: u32) -> f32 {
    let u = 4. * (unsure[i].xyz + unsure[j].xyz);
    let w = ways[i] - ways[j];
    let c = tint[i].xyz - tint[j].xyz;
    let d = max(vec3f(dot(c, c), dot(w.xyz, w.xyz), w.w * w.w) - u, vec3f(0.));
    // Hair is not like what it hangs before, nor like hair that crosses it.
    let h = hair_at(i) - hair_at(j);
    return d.y * 24. + d.x * 60. + d.z * 60. + dot(h, h) * 4.;
}

/// Whether there is nothing at a pixel, which then has no part in the cleaning (shoot.rs, `Film::none`).
fn none(i: u32) -> bool { return unsure[i].w > 0.5; }

fn hair_at(i: u32) -> vec2f { return sums[i].hair / f32(max(sums[i].n, 1u)); }
/// The way hair goes at a pixel that is mostly hair of one way; none is no way at all.
fn strand_of(i: u32) -> vec2f {
    let a = hair_at(i);
    let all = length(a);
    if all <= 0.35 { return vec2f(0.); }
    let q = sqrt(max(vec2f(1. + a.x / all, 1. - a.x / all) / 2., vec2f(0.)));
    return vec2f(q.x, select(q.y, -q.y, a.y < 0.));
}
/// How far off the pixel is that is so many further on along a hair.
fn on_(way: vec2f, by: i32) -> vec2i { return vec2i(floor(way * f32(by) + 0.5)); }

fn base(i: u32) -> vec3f { return max(tint[i].xyz, vec3f(0.)) + 0.02; }
/// How bright light is once the colour is back in it.
fn bright(l: vec3f, b: vec3f) -> f32 { return lum(l * b) / lum(b); }

@compute @workgroup_size(8, 8)
fn resolve(@builtin(global_invocation_id) id: vec3u) {
    let a = here(id);
    if !a.there { return; }
    let k = 1. / f32(max(sums[a.px].n, 1u));
    ways[a.px] = vec4f(sums[a.px].normal, sums[a.px].clear) * k;
    tint[a.px] = vec4f(sums[a.px].color * k, 0.);
    // A pixel that by luck never saw what those round it saw now and then is no surer than they
    // are. More than a straight edge's three must say so, or a solid thing by glass would lose its edge.
    var own: vec3f;
    var sum = vec3f(0.);
    var count = vec3f(0.);
    for (var y = -1; y <= 1; y++) {
        for (var x = -1; x <= 1; x++) {
            let j = beside(a.q, vec2i(x, y));
            if j == NONE { continue; }
            let v = variance(j);
            if x == 0 && y == 0 { own = v; }
            let on = v >= vec3f(1e-6);
            sum += select(vec3f(0.), v, on);
            count += select(vec3f(0.), vec3f(1.), on);
        }
    }
    unsure[a.px] = vec4f(select(own, max(own, sum / max(count, vec3f(1.))), count >= vec3f(4.)), select(0., 1., ways[a.px].w > 1. - 1e-6 && all(sums[a.px].light == vec3f(0.))));
}

/// In glass a pixel's colour is itself found by luck; it is evened out with those like it, or
/// what is divided by it would keep its specks.
@compute @workgroup_size(8, 8)
fn settle(@builtin(global_invocation_id) id: vec3u) {
    let a = here(id);
    if !a.there { return; }
    if unsure[a.px].x < 1e-6 || none(a.px) { tint2[a.px] = tint[a.px]; return; }
    var sum = vec3f(0.);
    var all_ = 0.;
    for (var y = -2; y <= 2; y++) {
        for (var x = -2; x <= 2; x++) {
            let j = beside(a.q, vec2i(x, y) * i32(C.mode));
            if j == NONE || none(j) { continue; }
            // What is sure of its colour is another thing beside it.
            let k = BELL[abs(x)] * BELL[abs(y)] * exp(-apart(a.px, j)) * select(1., 0.02, unsure[j].x < 1e-6);
            sum += tint[j].xyz * k;
            all_ += k;
        }
    }
    tint2[a.px] = vec4f(sum / all_, 0.);
}

@compute @workgroup_size(8, 8)
fn ready(@builtin(global_invocation_id) id: vec3u) {
    let a = here(id);
    if !a.there { return; }
    let s = sums[a.px];
    let n = f32(max(s.n, 1u));
    let b = base(a.px);
    let two = f32(max(s.n, 2u));
    let m = lum(s.light) / two;
    let spread = max(s.square / two - m * m, 0.) / (two - 1.);
    light[a.px] = vec4f(s.light / n / b, s.clear / n);
    var shade = vec3f(1., 0., 0.);
    if s.shade.y > 0. {
        let k = s.shade.x / s.shade.y;
        shade = vec3f(clamp(k, 0., 1.), max((s.shades.x - 2. * k * s.shades.y + k * k * s.shades.z) / (s.shade.y * s.shade.y), 0.), 1.);
    }
    dim[a.px] = vec4f(spread / (lum(b) * lum(b)), shade);
}

/// One sample too bright in a hundred leaves a speck no filter believes: it is brought down to the brightest it
/// stands by, where noise explains it, and what it had over that goes to those round it.
@compute @workgroup_size(8, 8)
fn over(@builtin(global_invocation_id) id: vec3u) {
    let a = here(id);
    if !a.there { return; }
    if none(a.px) { told[a.px] = vec2f(1., 0.); return; }
    let b = base(a.px);
    let l = bright(light[a.px].xyz, b);
    var first = -1.;
    var second = -1.;
    var n = 0u;
    // A hair is as bright as itself further on, not as the next one.
    let way = strand_of(a.px);
    let comb = any(way != vec2f(0.));
    for (var y = select(-1, 0, comb); y <= select(1, 0, comb); y++) {
        for (var x = select(-1, -4, comb); x <= select(1, 4, comb); x++) {
            let j = beside(a.q, select(vec2i(x, y), on_(way, x), comb));
            if j == NONE || (x == 0 && y == 0) || none(j) { continue; }
            let q = bright(light[j].xyz, b);
            if q > first { second = first; first = q; } else { second = max(second, q); }
            n += 1u;
        }
    }
    let top = select(l, second, n > 2u);
    var o = vec2f(1., 0.);
    if l > top * 1.2 && sqrt(dim[a.px].x) > l * 0.15 {
        var all_ = 0.;
        for (var y = -2; y <= 2; y++) {
            for (var x = -2; x <= 2; x++) {
                let j = beside(a.q, vec2i(x, y));
                if j != NONE && !none(j) { all_ += BELL[abs(x)] * BELL[abs(y)] * exp(-apart(a.px, j)); }
            }
        }
        o = vec2f(top / max(l, 1e-9), 1. / all_);
    }
    told[a.px] = o;
}

@compute @workgroup_size(8, 8)
fn spread(@builtin(global_invocation_id) id: vec3u) {
    let a = here(id);
    if !a.there { return; }
    let s = told[a.px].x;
    var l = vec4f(light[a.px].xyz * s, light[a.px].w);
    for (var y = -2; y <= 2; y++) {
        for (var x = -2; x <= 2; x++) {
            let j = beside(a.q, vec2i(x, y));
            if j == NONE || told[j].y <= 0. || none(a.px) { continue; }
            l += vec4f(light[j].xyz * (BELL[abs(x)] * BELL[abs(y)] * exp(-apart(a.px, j)) * told[j].y * (1. - told[j].x)), 0.);
        }
    }
    light2[a.px] = l;
    dim2[a.px] = vec4f(dim[a.px].x * s * s, dim[a.px].yzw);
}

/// Sixty places in a round of nine pixels, on no lattice that threads could fall in step with (shoot.rs, `Film::graven`).
const ROUND = array<vec2i, 60>(vec2i(-1, 1), vec2i(0, -2), vec2i(1, 2), vec2i(-2, 0), vec2i(2, -1), vec2i(-1, 3), vec2i(-1, -3), vec2i(3, 1), vec2i(-3, 1), vec2i(2, -3), vec2i(1, 4), vec2i(-3, -2), vec2i(4, -1), vec2i(-3, 4), vec2i(-1, -4), vec2i(4, 3), vec2i(-5, 0), vec2i(3, -3), vec2i(0, 5), vec2i(-3, -4), vec2i(5, 1), vec2i(-4, 3), vec2i(1, -5), vec2i(3, 5), vec2i(-6, -2), vec2i(5, -2), vec2i(-2, 6), vec2i(-2, -6), vec2i(6, 3), vec2i(-6, 2), vec2i(3, -5), vec2i(1, 6), vec2i(-5, -4), vec2i(7, -1), vec2i(-5, 5), vec2i(0, -7), vec2i(5, 5), vec2i(-7, -1), vec2i(6, -4), vec2i(-1, 7), vec2i(-4, -6), vec2i(7, 2), vec2i(-7, 3), vec2i(3, -7), vec2i(3, 7), vec2i(-7, -3), vec2i(8, -2), vec2i(-4, 7), vec2i(-2, -8), vec2i(7, 5), vec2i(-8, 1), vec2i(5, -6), vec2i(0, 8), vec2i(-6, -6), vec2i(9, 0), vec2i(-7, 6), vec2i(1, -9), vec2i(5, 7), vec2i(-9, -2), vec2i(8, -4));

fn leans(i: u32) -> vec4f { return vec4f(ways[i].xyz, sums[i].dull / f32(max(sums[i].n, 1u)) * 0.5); }
/// What the light of a pixel has of fine work, behind what the steps before and after say to each other.
fn work_at(i: u32) -> u32 { return S.size.x * S.band_rows + i * 2u; }

/// What of the light goes with fine work: scratches, pores, threads and brushed lines a pixel or a few wide, whose light
/// no single pixel can tell from noise. How light changes with the way a place leans and how dull it is, is the same for
/// those round it: it is found from them all at once, taken off before the cleaning and put back after it.
fn graven_at(a: At) -> vec3f {
    let i = a.px;
    // Not on an edge against nothing: how much light is there goes by how much of the thing is.
    if ways[i].w > 0.01 || any(strand_of(i) != vec2f(0.)) { return vec3f(0.); }
    let own = leans(i);
    let bright_ = light[i].xyz;
    let dim_ = lum(bright_) + 1e-6;
    var all_ = 1.;
    var luck = dim[i].x;
    var f_ = vec4f(0.);
    var l = vec3f(0.);
    var ff: array<vec4f, 4>;
    var fl: array<vec3f, 4>;
    for (var n = 0u; n < 60u; n++) {
        let j = beside(a.q, ROUND[n]);
        if j == NONE { continue; }
        if ways[j].w > 0.01 { continue; }
        var k = exp(-apart(i, j));
        if k < 0.01 { continue; }
        // A lamp mirrored near by is no measure of how a place leans: what is far brighter than it has little to say.
        let much = lum(light[j].xyz) / max(4. * dim_, 1e-9);
        if much > 1. { k /= much * much; }
        let g = leans(j) - own;
        let q = light[j].xyz - bright_;
        all_ += k;
        luck += dim[j].x * k;
        l += q * k;
        f_ += g * k;
        for (var x = 0u; x < 4u; x++) {
            ff[x] += g * (g[x] * k);
            fl[x] += q * (g[x] * k);
        }
    }
    f_ /= all_;
    l /= all_;
    // Nothing leans here, or too few are like it to say.
    if all_ < 12. || dot(f_, f_) < 1e-8 { return vec3f(0.); }
    for (var x = 0u; x < 4u; x++) {
        ff[x] = ff[x] / all_ - f_ * f_[x];
        fl[x] = fl[x] / all_ - l * f_[x];
        // Leaning by less than this is no work of anybody's.
        ff[x][x] += 1.6e-5;
    }
    // Square root of a square, then down it and up again.
    for (var x = 0u; x < 4u; x++) {
        for (var y = 0u; y <= x; y++) {
            var s = ff[x][y];
            for (var k = 0u; k < y; k++) { s -= ff[x][k] * ff[y][k]; }
            if x == y { ff[x][y] = sqrt(max(s, 1e-9)); } else { ff[x][y] = s / ff[y][y]; }
        }
    }
    var s: array<vec3f, 4>;
    for (var x = 0u; x < 4u; x++) {
        var v = fl[x];
        for (var k = 0u; k < x; k++) { v -= s[k] * ff[x][k]; }
        s[x] = v / ff[x][x];
    }
    for (var y = 0u; y < 4u; y++) {
        let x = 3u - y;
        var v = s[x];
        for (var k = x + 1u; k < 4u; k++) { v -= s[k] * ff[k][x]; }
        s[x] = v / ff[x][x];
    }
    // No more than the pixel itself may have by luck and what it has.
    let most_ = 3. * sqrt(max(dim[i].x, luck / all_));
    return clamp(-(s[0] * f_.x + s[1] * f_.y + s[2] * f_.z + s[3] * f_.w), -l - most_, -l + most_);
}

@compute @workgroup_size(8, 8)
fn graven(@builtin(global_invocation_id) id: vec3u) {
    let a = here(id);
    if !a.there { return; }
    let w = graven_at(a);
    told[work_at(a.px)] = w.xy;
    told[work_at(a.px) + 1u] = vec2f(w.z, 0.);
}

/// Takes the fine work off the light, or (`mode` 1) puts it back.
@compute @workgroup_size(8, 8)
fn apart_from(@builtin(global_invocation_id) id: vec3u) {
    let a = here(id);
    if !a.there { return; }
    let w = vec3f(told[work_at(a.px)], told[work_at(a.px) + 1u].x);
    let l = light[a.px];
    if C.mode == 1u { light[a.px] = vec4f(max(l.xyz + w, vec3f(0.)), l.w); } else { light[a.px] = vec4f(l.xyz - w, l.w); }
}

/// The noise said of one pixel is itself a guess: that of its neighbours with it.
@compute @workgroup_size(8, 8)
fn near(@builtin(global_invocation_id) id: vec3u) {
    let a = here(id);
    if !a.there { return; }
    var sum = vec4f(0.);
    for (var y = -1; y <= 1; y++) {
        for (var x = -1; x <= 1; x++) {
            let j = beside(a.q, vec2i(x, y));
            if j == NONE { continue; }
            let some = select(1., 0., none(j));
            sum += vec4f(dim[j].x * some, dim[j].z, some, 1.) * (BELL[abs(x)] * BELL[abs(y)]);
        }
    }
    var noise = sum.x / max(sum.z, 1e-9);
    // Where few samples in a hundred bring most of the light, a pixel that had none of them takes itself for dark and sure,
    // and stays as a black speck: it is no surer than what is like it is on the whole.
    if C.mode <= 2u && !none(a.px) {
        var far = vec2f(0.);
        for (var y = -3; y <= 3; y++) {
            for (var x = -3; x <= 3; x++) {
                let j = beside(a.q, vec2i(x, y) * 2);
                if j == NONE || none(j) { continue; }
                let k = exp(-apart(a.px, j));
                far += vec2f(dim[j].x, 1.) * k;
            }
        }
        noise = max(noise, 0.6 * far.x / max(far.y, 1e-9));
    }
    told[a.px] = vec2f(noise, sum.y / max(sum.w, 1e-9));
}

@compute @workgroup_size(8, 8)
fn level(@builtin(global_invocation_id) id: vec3u) {
    let a = here(id);
    if !a.there { return; }
    let i = a.px;
    let b = base(i);
    let lp = bright(light[i].xyz, b);
    let own = dim[i];
    let mine = told[i];
    var sum = vec4f(0.);
    var noise = 0.;
    var all_ = 0.;
    var dark = vec2f(0.);
    var darks = 0.;
    // Of hair only the pixels along it (shoot.rs, `Film::along`).
    let way = strand_of(i);
    let comb = any(way != vec2f(0.));
    if comb && C.mode > 8u { light2[i] = light[i]; dim2[i] = own; return; }
    for (var y = select(-2, 0, comb); y <= select(2, 0, comb); y++) {
        for (var x = -2; x <= 2; x++) {
            let j = beside(a.q, select(vec2i(x, y) * i32(C.mode), on_(way, x * i32(C.mode)), comb));
            if j == NONE { continue; }
            let k0 = BELL[abs(x)] * select(BELL[abs(y)], 1., comb);
            let o = dim[j];
            let theirs = told[j];
            if own.w > 0. && o.w > 0. {
                let d = abs(own.y - o.y) / (3. * sqrt(min(mine.y, theirs.y * 4.)) + 0.003);
                let s = k0 * exp(-d);
                dark += vec2f(o.y * s, o.z * s * s);
                darks += s;
            }
            if none(i) || none(j) { continue; }
            let q = light[j];
            // An edge looks as noise does, but only where it is: what is sure of itself on both
            // sides of it is left out of it.
            let l = abs(lp - bright(q.xyz, b)) / (2.5 * sqrt(min(mine.x, theirs.x * 2.)) + 1e-4 + abs(lp) * 0.004);
            let k = k0 * exp(-(apart(i, j) + l));
            sum += q * k;
            noise += o.x * k * k;
            all_ += k;
        }
    }
    var d = own;
    light2[i] = light[i];
    if all_ > 0. { light2[i] = sum / all_; d.x = noise / (all_ * all_); }
    if darks > 0. { d.y = dark.x / darks; d.z = dark.y / (darks * darks); }
    dim2[i] = d;
}

/// What is given back of each pixel: light and how much is clear, the floor's light and how much is of the subject,
/// and its own glow where that is asked for. `mode`: 1 it was cleaned, 2 with its glow.
@compute @workgroup_size(8, 8)
fn given(@builtin(global_invocation_id) id: vec3u) {
    let a = here(id);
    if !a.there { return; }
    let s = sums[a.px];
    let n = 1. / f32(max(s.n, 1u));
    var l = vec4f(s.light, s.clear) * n;
    var shade = s.shade * n;
    if (C.mode & 1u) != 0u {
        l = vec4f(light[a.px].xyz * base(a.px), light[a.px].w);
        if shade.y > 0. { shade.x = dim[a.px].y * shade.y; }
    }
    // The air's part put back, once the rest is clean.
    l = vec4f(l.xyz + s.air * n, l.w * select(1., s.veil / s.clear, s.clear > 0.));
    let wide = select(4u, 6u, (C.mode & 2u) != 0u);
    let at = a.px * wide;
    told[at] = l.xy;
    told[at + 1u] = l.zw;
    told[at + 2u] = shade;
    told[at + 3u] = vec2f(s.subject * n, 0.);
    if wide == 6u {
        told[at + 4u] = s.glow.xy * n;
        told[at + 5u] = vec2f(s.glow.z * n, 0.);
    }
}
