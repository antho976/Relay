// The last millimetre of what is painted: fine tiles laid over a set by true metres (render/fine.c).

struct Fine { bool ok; vec2 lean; float tone; float rough; uint one; uint two_; float over; float near_; float spread; };

/// How much of a place is of one tile: less from so far off that no tile is seen.
float share_of(Fine g, uint tile) { return g.near_ * ((1. - g.over) * float(g.one == tile) + g.over * float(g.two_ == tile)); }

/// A pixel wider than this, in metres, sees nothing of any tile.
const float LOST_FINE = 0.006;
const uint TILE_SIDE = 512u;
/// A tile and each half as large, down to one pixel.
const float TILE_COPIES = 10.;
const uint TILE_PIXELS = (TILE_SIDE * TILE_SIDE * 4u - 1u) / 3u;
const uint TILE_OWN = 62u;

vec4 bytes_of(uint x) { return vec4(unpacked(x)); }

vec4 tile_pixel(uint at, uint copy, vec2 q) {
    uint n = TILE_SIDE >> copy;
    uint base = at + (TILE_SIDE * TILE_SIDE - n * n) / 3u * 4u;
    vec2 x = fract(q) * float(n) - 0.5;
    vec2 i = floor(x);
    vec2 t = x - i;
    uvec2 a = uvec2(to_ivec2(i) + int(n)) % n;
    uvec2 b = (a + 1u) % n;
    vec4 one = bytes_of(heap[base + a.y * n + a.x]) * (1. - t.x) + bytes_of(heap[base + a.y * n + b.x]) * t.x;
    vec4 two_ = bytes_of(heap[base + b.y * n + a.x]) * (1. - t.x) + bytes_of(heap[base + b.y * n + b.x]) * t.x;
    vec4 m = one * (1. - t.y) + two_ * t.y - 128.;
    return vec4(m.x / 127., -m.y / 127., m.z / 256., m.w / 256.);
}

vec2 heap2(uint i);
/// What a tile adds at a place on it, in metres, seen by a pixel so wide: how far the surface leans along the grain and
/// across it (down), tone and roughness, all round 0.
/// `own`: where the set says its own tiles, the last two numbers. `lost`: how much of its leaning is too fine for this copy, and for the last of all.
vec4 tile_at(uint own, uint number, vec2 m, float wide, out vec2 lost) {
    lost = vec2(0.);
    if (number == 0u) { return vec4(0.); }
    uint told_ = mix(S.tiles + (number - 1u) * 3u, own + (number - TILE_OWN) * 3u, number >= TILE_OWN);
    uint at = heap[told_];
    if (at == NONE) { return vec4(0.); }
    vec2 size = heap2(told_ + 1u);
    float small = min(log2(max(wide * float(TILE_SIDE) / sqrt(size.x * size.y), 1.)), TILE_COPIES - 1.);
    uint k = to_uint(small);
    float t = fract(small);
    uint said = at + TILE_PIXELS;
    lost = vec2(mix(f(said + k), f(said + min(k + 1u, to_uint(TILE_COPIES) - 1u)), t), f(said + to_uint(TILE_COPIES) - 1u));
    vec4 a = tile_pixel(at, k, m / size);
    if (t < 0.02) { return a; }
    vec4 b = tile_pixel(at, min(k + 1u, to_uint(TILE_COPIES) - 1u), m / size);
    return a + (b - a) * t;
}

/// `at`: where the set's picture lies, its side, how many metres it goes across and how strong its tiles are; whether they lie by the second set of UVs (1) and
/// what is too fine goes to the roughness (2); its own tiles. `second`: the place on that set, `has` it.
Fine grain_at(uint at, vec2 uv, vec2 second, bool has, float wide) {
    Fine o = {};
    // Fades where a pixel holds more than a tile can show.
    float seen = clamp((LOST_FINE - wide) / (LOST_FINE * 0.5), 0., 1.);
    float much = f(at + 3u) * seen;
    uint how = heap[at + 4u];
    if ((much <= 0. && (how & 2u) == 0u) || ((how & 1u) != 0u && !has)) { return o; }
    uint px = heap[at];
    uint side = heap[at + 1u];
    vec2 q = fract(uv) * float(side);
    uvec2 near_ = min(to_uvec2(q), uvec2(side - 1u));
    uint mark = heap[px + near_.y * side + near_.x];
    uint one = mark & 63u;
    uint two_ = (mark >> 8u) & 63u;
    if ((one | two_) == 0u) { return o; }
    // How much of the second lies over the first: softly, between the pixels.
    vec2 x = q - 0.5;
    vec2 i = floor(x);
    vec2 t = x - i;
    uvec2 a = uvec2(to_ivec2(i) + int(side)) % side;
    uvec2 b = (a + 1u) % side;
    vec4 c = vec4(uvec4(heap[px + a.y * side + a.x], heap[px + a.y * side + b.x], heap[px + b.y * side + a.x], heap[px + b.y * side + b.x]) >> uvec4(24u));
    float first = (c.x * (1. - t.x) + c.y * t.x) * (1. - t.y) + (c.z * (1. - t.x) + c.w * t.x) * t.y;
    float over_ = clamp((255. - first) / 254., 0., 1.);
    // Metres on the surface, turned the way the grain runs.
    float step_ = float((((mark >> 6u) & 3u) << 2u) | ((mark >> 14u) & 3u));
    float size = f(at + 2u) / exp2((step_ - 8.) / 4.);
    float turn = float((mark >> 16u) & 255u) / 254. * PI;
    float sin_ = sin(turn);
    float cos_ = cos(turn);
    vec2 w = mix(uv, second, bvec2((how & 1u) != 0u)) * size;
    vec2 m = vec2(w.x * cos_ + w.y * sin_, w.y * cos_ - w.x * sin_);
    // Many rays go through a pixel: a smaller copy is looked at from twice as far.
    float fine = mix(wide, wide * 0.5, (how & 2u) != 0u);
    vec4 g = vec4(0.);
    vec4 h = vec4(0.);
    vec2 la = vec2(0.);
    vec2 lb = vec2(0.);
    if (over_ < 0.996) { g = tile_at(at + 5u, one, m, fine, la); }
    if (over_ > 0.004) { h = tile_at(at + 5u, two_, m, fine, lb); }
    float spread = 0.;
    if ((how & 2u) != 0u) { spread = f(at + 3u) * f(at + 3u) * mix(la.y - seen * seen * (la.y - la.x), lb.y - seen * seen * (lb.y - lb.x), over_); }
    g = (g + (h - g) * over_) * much;
    // Back into the picture's frame; its rows go down, and green goes up.
    return Fine(true, vec2(g.x * cos_ - g.y * sin_, -(g.x * sin_ + g.y * cos_)), 1. + 2. * g.z, g.w, one, two_, over_, seen, spread);
}
