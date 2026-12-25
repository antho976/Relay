// The last millimetre of what is painted: fine tiles laid over a set by true metres (tex/grain.rs).

struct Fine { ok: bool, lean: vec2f, tone: f32, rough: f32, one: u32, two_: u32, over: f32, near_: f32 }

/// How much of a place is of one tile: less from so far off that no tile is seen.
fn share_of(g: Fine, tile: u32) -> f32 { return g.near_ * ((1. - g.over) * f32(g.one == tile) + g.over * f32(g.two_ == tile)); }

/// A pixel wider than this, in metres, sees nothing of any tile.
const LOST_FINE = 0.006;
const TILE_SIDE = 512u;
/// A tile and each half as large, down to one pixel.
const TILE_COPIES = 10.;

fn bytes_of(x: u32) -> vec4f { return vec4f(unpack4xU8(x)); }

fn tile_pixel(at: u32, copy: u32, q: vec2f) -> vec4f {
    let n = TILE_SIDE >> copy;
    let base = at + (TILE_SIDE * TILE_SIDE - n * n) / 3u * 4u;
    let x = fract(q) * f32(n) - 0.5;
    let i = floor(x);
    let t = x - i;
    let a = vec2u(vec2i(i) + i32(n)) % n;
    let b = (a + 1u) % n;
    let one = bytes_of(heap[base + a.y * n + a.x]) * (1. - t.x) + bytes_of(heap[base + a.y * n + b.x]) * t.x;
    let two_ = bytes_of(heap[base + b.y * n + a.x]) * (1. - t.x) + bytes_of(heap[base + b.y * n + b.x]) * t.x;
    let m = one * (1. - t.y) + two_ * t.y - 128.;
    return vec4f(m.x / 127., -m.y / 127., m.z / 256., m.w / 256.);
}

/// What a tile adds at a place on it, in metres, seen by a pixel so wide: how far the surface leans along the grain and
/// across it (down), tone and roughness, all round 0.
fn tile_at(number: u32, m: vec2f, wide: f32) -> vec4f {
    if number == 0u { return vec4f(0.); }
    let told_ = S.tiles + (number - 1u) * 3u;
    let at = heap[told_];
    if at == NONE { return vec4f(0.); }
    let size = heap2(told_ + 1u);
    let small = min(log2(max(wide * f32(TILE_SIDE) / sqrt(size.x * size.y), 1.)), TILE_COPIES - 1.);
    let k = u32(small);
    let t = fract(small);
    let a = tile_pixel(at, k, m / size);
    if t < 0.02 { return a; }
    let b = tile_pixel(at, min(k + 1u, u32(TILE_COPIES) - 1u), m / size);
    return a + (b - a) * t;
}

/// `at`: where the set's picture lies, its side, how many metres it goes across and how strong its tiles are.
fn grain_at(at: u32, uv: vec2f, wide: f32) -> Fine {
    var o: Fine;
    // Fades where a pixel holds more than a tile can show.
    let seen = clamp((LOST_FINE - wide) / (LOST_FINE * 0.5), 0., 1.);
    let much = f(at + 3u) * seen;
    if much <= 0. { return o; }
    let px = heap[at];
    let side = heap[at + 1u];
    let q = fract(uv) * f32(side);
    let near_ = min(vec2u(q), vec2u(side - 1u));
    let mark = heap[px + near_.y * side + near_.x];
    let one = mark & 63u;
    let two_ = (mark >> 8u) & 63u;
    if (one | two_) == 0u { return o; }
    // How much of the second lies over the first: softly, between the pixels.
    let x = q - 0.5;
    let i = floor(x);
    let t = x - i;
    let a = vec2u(vec2i(i) + i32(side)) % side;
    let b = (a + 1u) % side;
    let c = vec4f(vec4u(heap[px + a.y * side + a.x], heap[px + a.y * side + b.x], heap[px + b.y * side + a.x], heap[px + b.y * side + b.x]) >> vec4u(24u));
    let first = (c.x * (1. - t.x) + c.y * t.x) * (1. - t.y) + (c.z * (1. - t.x) + c.w * t.x) * t.y;
    let over_ = clamp((255. - first) / 254., 0., 1.);
    // Metres on the surface, turned the way the grain runs.
    let step_ = f32((((mark >> 6u) & 3u) << 2u) | ((mark >> 14u) & 3u));
    let size = f(at + 2u) / exp2((step_ - 8.) / 4.);
    let turn = f32((mark >> 16u) & 255u) / 254. * PI;
    let sin_ = sin(turn);
    let cos_ = cos(turn);
    let w = uv * size;
    let m = vec2f(w.x * cos_ + w.y * sin_, w.y * cos_ - w.x * sin_);
    var g = vec4f(0.);
    var h = vec4f(0.);
    if over_ < 0.996 { g = tile_at(one, m, wide); }
    if over_ > 0.004 { h = tile_at(two_, m, wide); }
    g = (g + (h - g) * over_) * much;
    // Back into the picture's frame; its rows go down, and green goes up.
    return Fine(true, vec2f(g.x * cos_ - g.y * sin_, -(g.x * sin_ + g.y * cos_)), 1. + 2. * g.z, g.w, one, two_, over_, seen);
}
