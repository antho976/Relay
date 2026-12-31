// Noise taken out by looking wider and wider round each pixel (render/clean.c), and what is given back.
// `C.mode`: how far apart the pixels looked at are, or for the last whether it was cleaned; `C.first`: the row begun at.

layout(std430, set = 1, binding = 0) buffer Sums_ { Sum sums[]; };
/// The way a pixel faces, and how much of it is clear.
layout(std430, set = 1, binding = 1) buffer Ways_ { vec4 ways[]; };
/// How unsure its colour, its way and that are; and 1 where there is nothing at all.
layout(std430, set = 1, binding = 2) buffer Unsure_ { vec4 unsure[]; };
/// Its colour, evened out, and how far that leads astray: from, and to.
layout(std430, set = 1, binding = 3) buffer Tint_ { vec4 tint[]; };
layout(std430, set = 1, binding = 4) buffer Tint2_ { vec4 tint2[]; };
/// Light without the colour, and how much is clear.
layout(std430, set = 1, binding = 5) buffer Light_ { vec4 light[]; };
layout(std430, set = 1, binding = 6) buffer Light2_ { vec4 light2[]; };
/// Its noise, how much of the floor's light gets there, the noise of that, and whether the floor is there.
layout(std430, set = 1, binding = 7) buffer Dim_ { vec4 dim[]; };
layout(std430, set = 1, binding = 8) buffer Dim2_ { vec4 dim2[]; };
/// What each step says to the next; at the end what is given back.
layout(std430, set = 1, binding = 9) buffer Told_ { vec2 told[]; };

const float[3] BELL = float[3](0.375, 0.25, 0.0625);

struct At { uint px; ivec2 q; bool there; };
At here(uvec3 id) {
    uvec2 q = uvec2(id.x, id.y + C.first);
    return At(q.y * S.size.x + q.x, ivec2(q), q.x < S.size.x && q.y < S.band_rows);
}
/// A pixel that far off; `NONE` past the edge.
uint beside(ivec2 q, ivec2 d) {
    ivec2 p = q + d;
    if (p.x < 0 || p.y < 0 || p.x >= int(S.size.x) || p.y >= int(S.band_rows)) { return NONE; }
    return uint(p.y) * S.size.x + uint(p.x);
}

vec3 variance(uint k) {
    Sum s = sums[k];
    float n = float(max(s.n, 1u));
    vec3 c = s.color / n;
    vec3 w = s.normal / n;
    float a = s.clear / n;
    return max(vec3(s.square_color / n - dot(c, c), s.square_normal / n - dot(w, w), s.square_clear / n - a * a), vec3(0.)) / float(max(s.n, 2u) - 1u);
}

vec2 hair_at(uint i);
/// How unlike two pixels are in colour, the way they face and how much shows through; as much as
/// they may differ by luck is no difference. A colour that leads the first of them astray says little.
float apart(uint i, uint j) {
    vec3 u = 4. * (unsure[i].xyz + unsure[j].xyz);
    vec4 w = ways[i] - ways[j];
    vec3 c = tint[i].xyz - tint[j].xyz;
    vec3 d = max(vec3(dot(c, c), dot(w.xyz, w.xyz), w.w * w.w) - u, vec3(0.));
    // Hair is not like what it hangs before, nor like hair that crosses it.
    vec2 h = hair_at(i) - hair_at(j);
    return d.y * 24. + d.x * 60. * (1. - 0.95 * tint[i].w) + d.z * 60. + dot(h, h) * 4.;
}

/// Whether there is nothing at a pixel, which then has no part in the cleaning (render/clean.c).
bool none(uint i) { return unsure[i].w > 0.5; }

vec2 hair_at(uint i) { return sums[i].hair / float(max(sums[i].n, 1u)); }
/// The way hair goes at a pixel that is mostly hair of one way; none is no way at all.
vec2 strand_of(uint i) {
    vec2 a = hair_at(i);
    float all = length(a);
    if (all <= 0.35) { return vec2(0.); }
    vec2 q = sqrt(max(vec2(1. + a.x / all, 1. - a.x / all) / 2., vec2(0.)));
    return vec2(q.x, mix(q.y, -q.y, a.y < 0.));
}
/// How far off the pixel is that is so many further on along a hair.
ivec2 on_(vec2 way, int by) { return to_ivec2(floor(way * float(by) + 0.5)); }

vec3 base(uint i) { return max(tint[i].xyz, vec3(0.)) + 0.02; }
/// How bright light is once the colour is back in it.
float bright(vec3 l, vec3 b) { return lum(l * b) / lum(b); }

/// The light of a pixel as another takes it: without its colour, or as far as that leads astray as it is seen
/// (render/tidy_steps.h, `strays`); and the noise of it.
vec3 taken(uint i, vec3 b, uint j) { return light[j].xyz * (1. - tint[i].w + tint[i].w / b * base(j)); }
float taken_noise(uint i, vec3 b, uint j) { float k = 1. - tint[i].w + tint[i].w / lum(b) * lum(base(j)); return k * k; }

/// Sixty places in a round of nine pixels, on no lattice that threads could fall in step with (render/clean.c, `graven`).
const ivec2[60] ROUND = ivec2[60](ivec2(-1, 1), ivec2(0, -2), ivec2(1, 2), ivec2(-2, 0), ivec2(2, -1), ivec2(-1, 3), ivec2(-1, -3), ivec2(3, 1), ivec2(-3, 1), ivec2(2, -3), ivec2(1, 4), ivec2(-3, -2), ivec2(4, -1), ivec2(-3, 4), ivec2(-1, -4), ivec2(4, 3), ivec2(-5, 0), ivec2(3, -3), ivec2(0, 5), ivec2(-3, -4), ivec2(5, 1), ivec2(-4, 3), ivec2(1, -5), ivec2(3, 5), ivec2(-6, -2), ivec2(5, -2), ivec2(-2, 6), ivec2(-2, -6), ivec2(6, 3), ivec2(-6, 2), ivec2(3, -5), ivec2(1, 6), ivec2(-5, -4), ivec2(7, -1), ivec2(-5, 5), ivec2(0, -7), ivec2(5, 5), ivec2(-7, -1), ivec2(6, -4), ivec2(-1, 7), ivec2(-4, -6), ivec2(7, 2), ivec2(-7, 3), ivec2(3, -7), ivec2(3, 7), ivec2(-7, -3), ivec2(8, -2), ivec2(-4, 7), ivec2(-2, -8), ivec2(7, 5), ivec2(-8, 1), ivec2(5, -6), ivec2(0, 8), ivec2(-6, -6), ivec2(9, 0), ivec2(-7, 6), ivec2(1, -9), ivec2(5, 7), ivec2(-9, -2), ivec2(8, -4));

#ifdef IS_RESOLVE
layout(local_size_x = 8, local_size_y = 8) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    At a = here(id);
    if (!a.there) { return; }
    float k = 1. / float(max(sums[a.px].n, 1u));
    ways[a.px] = vec4(sums[a.px].normal, sums[a.px].clear) * k;
    tint[a.px] = vec4(sums[a.px].color * k, 0.);
    // A pixel that by luck never saw what those round it saw now and then is no surer than they
    // are. More than a straight edge's three must say so, or a solid thing by glass would lose its edge.
    vec3 own = vec3(0.);
    vec3 sum = vec3(0.);
    vec3 count = vec3(0.);
    for (int y = -1; y <= 1; y++) {
        for (int x = -1; x <= 1; x++) {
            uint j = beside(a.q, ivec2(x, y));
            if (j == NONE) { continue; }
            vec3 v = variance(j);
            if (x == 0 && y == 0) { own = v; }
            bvec3 on = greaterThanEqual(v, vec3(1e-6));
            sum += mix(vec3(0.), v, on);
            count += mix(vec3(0.), vec3(1.), on);
        }
    }
    unsure[a.px] = vec4(mix(own, max(own, sum / max(count, vec3(1.))), greaterThanEqual(count, vec3(4.))), mix(0., 1., ways[a.px].w > 1. - 1e-6 && all(equal(sums[a.px].light, vec3(0.)))));
}
#endif

/// In glass a pixel's colour is itself found by luck; it is evened out with those like it, or
/// what is divided by it would keep its specks.
#ifdef IS_SETTLE
layout(local_size_x = 8, local_size_y = 8) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    At a = here(id);
    if (!a.there) { return; }
    if (unsure[a.px].x < 1e-6 || none(a.px)) { tint2[a.px] = tint[a.px]; return; }
    vec3 sum = vec3(0.);
    float all_ = 0.;
    for (int y = -2; y <= 2; y++) {
        for (int x = -2; x <= 2; x++) {
            uint j = beside(a.q, ivec2(x, y) * int(C.mode));
            if (j == NONE || none(j)) { continue; }
            // What is sure of its colour is another thing beside it.
            float k = BELL[abs(x)] * BELL[abs(y)] * exp(-apart(a.px, j)) * mix(1., 0.02, unsure[j].x < 1e-6);
            sum += tint[j].xyz * k;
            all_ += k;
        }
    }
    tint2[a.px] = vec4(sum / all_, 0.);
}
#endif

#ifdef IS_READY
float spread_of(Sum s) {
    float two = float(max(s.n, 2u));
    float m = lum(s.light) / two;
    return max(s.square / two - m * m, 0.) / (two - 1.);
}
/// Where light varies more without the colour than with it, by more than its noise explains, the colour leads astray, as in
/// bent glass (render/tidy_steps.h, `strays`). Hair goes its own way.
float stray(At a) {
    vec2 h = hair_at(a.px);
    if (none(a.px) || dot(h, h) > 0.1) { return 0.; }
    float n = 0.;
    vec2 much = vec2(0.);
    vec2 twice = vec2(0.);
    vec2 luck = vec2(0.);
    for (int e = -1; e < 60; e++) {
        uint j = a.px;
        if (e >= 0) { j = beside(a.q, ROUND[e]); }
        if (j == NONE || none(j)) { continue; }
        float by = 1. / lum(base(j));
        vec2 l = lum(sums[j].light) / float(max(sums[j].n, 1u)) * vec2(by, 1.);
        n += 1.;
        much += l;
        twice += l * l;
        luck += spread_of(sums[j]) * vec2(by * by, 1.);
    }
    vec2 mean = much / n;
    vec2 whole = max(mean * mean, vec2(1e-9));
    luck = luck / n / whole;
    vec2 vary = max((twice / n - mean * mean) / whole - luck, vec2(0.));
    return clamp((vary.x - 4. * vary.y - 0.2 * luck.x - 3e-4) * 500., 0., 1.);
}
layout(local_size_x = 8, local_size_y = 8) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    At a = here(id);
    if (!a.there) { return; }
    Sum s = sums[a.px];
    float n = float(max(s.n, 1u));
    vec3 b = base(a.px);
    float spread = spread_of(s);
    // Those beside it read the colour alone.
    tint[a.px].w = stray(a);
    light[a.px] = vec4(s.light / n / b, s.clear / n);
    vec3 shade = vec3(1., 0., 0.);
    if (s.shade.y > 0.) {
        float k = s.shade.x / s.shade.y;
        shade = vec3(clamp(k, 0., 1.), max((s.shades.x - 2. * k * s.shades.y + k * k * s.shades.z) / (s.shade.y * s.shade.y), 0.), 1.);
    }
    dim[a.px] = vec4(spread / (lum(b) * lum(b)), shade);
}
#endif

/// One sample too bright in a hundred leaves a speck no filter believes: it is brought down to the brightest it
/// stands by, where noise explains it, and what it had over that goes to those round it.
#ifdef IS_OVER
layout(local_size_x = 8, local_size_y = 8) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    At a = here(id);
    if (!a.there) { return; }
    if (none(a.px)) { told[a.px] = vec2(1., 0.); return; }
    vec3 b = base(a.px);
    float l = bright(light[a.px].xyz, b);
    float first = -1.;
    float second = -1.;
    uint n = 0u;
    // A hair is as bright as itself further on, not as the next one.
    vec2 way = strand_of(a.px);
    bool comb = any(notEqual(way, vec2(0.)));
    for (int y = mix(-1, 0, comb); y <= mix(1, 0, comb); y++) {
        for (int x = mix(-1, -4, comb); x <= mix(1, 4, comb); x++) {
            uint j = beside(a.q, mix(ivec2(x, y), on_(way, x), bvec2(comb)));
            if (j == NONE || (x == 0 && y == 0) || none(j)) { continue; }
            float q = bright(taken(a.px, b, j), b);
            if (q > first) { second = first; first = q; } else { second = max(second, q); }
            n += 1u;
        }
    }
    float top = mix(l, second, n > 2u);
    vec2 o = vec2(1., 0.);
    if (l > top * 1.2 && sqrt(dim[a.px].x) > l * 0.15) {
        float all_ = 0.;
        for (int y = -2; y <= 2; y++) {
            for (int x = -2; x <= 2; x++) {
                uint j = beside(a.q, ivec2(x, y));
                if (j != NONE && !none(j)) { all_ += BELL[abs(x)] * BELL[abs(y)] * exp(-apart(j, a.px)); }
            }
        }
        o = vec2(top / max(l, 1e-9), 1. / all_);
    }
    told[a.px] = o;
}
#endif

#ifdef IS_SPREAD
layout(local_size_x = 8, local_size_y = 8) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    At a = here(id);
    if (!a.there) { return; }
    float s = told[a.px].x;
    vec4 l = vec4(light[a.px].xyz * s, light[a.px].w);
    for (int y = -2; y <= 2; y++) {
        for (int x = -2; x <= 2; x++) {
            uint j = beside(a.q, ivec2(x, y));
            if (j == NONE || told[j].y <= 0. || none(a.px)) { continue; }
            l += vec4(taken(a.px, base(a.px), j) * (BELL[abs(x)] * BELL[abs(y)] * exp(-apart(a.px, j)) * told[j].y * (1. - told[j].x)), 0.);
        }
    }
    light2[a.px] = l;
    dim2[a.px] = vec4(dim[a.px].x * s * s, dim[a.px].yzw);
}
#endif

vec4 leans(uint i) { return vec4(ways[i].xyz, sums[i].dull / float(max(sums[i].n, 1u)) * 0.5); }
/// What the light of a pixel has of fine work, behind what the steps before and after say to each other.
uint work_at(uint i) { return S.size.x * S.band_rows + i * 2u; }

/// What of the light goes with fine work: scratches, pores, threads and brushed lines a pixel or a few wide, whose light
/// no single pixel can tell from noise. How light changes with the way a place leans and how dull it is, is the same for
/// those round it: it is found from them all at once, taken off before the cleaning and put back after it.
vec3 graven_at(At a) {
    uint i = a.px;
    // Not on an edge against nothing: how much light is there goes by how much of the thing is.
    // Nor where the light has little to do with the thing.
    if (ways[i].w > 0.01 || tint[i].w > 0. || any(notEqual(strand_of(i), vec2(0.)))) { return vec3(0.); }
    vec4 own = leans(i);
    vec3 bright_ = light[i].xyz;
    float dim_ = lum(bright_) + 1e-6;
    float all_ = 1.;
    float luck = dim[i].x;
    vec4 f_ = vec4(0.);
    vec3 l = vec3(0.);
    vec4[4] ff = {};
    vec3[4] fl = {};
    for (uint n = 0u; n < 60u; n++) {
        uint j = beside(a.q, ROUND[n]);
        if (j == NONE) { continue; }
        if (ways[j].w > 0.01) { continue; }
        float k = exp(-apart(i, j));
        if (k < 0.01) { continue; }
        // A lamp mirrored near by is no measure of how a place leans: what is far brighter than it has little to say.
        float much = lum(light[j].xyz) / max(4. * dim_, 1e-9);
        if (much > 1.) { k /= much * much; }
        vec4 g = leans(j) - own;
        vec3 q = light[j].xyz - bright_;
        all_ += k;
        luck += dim[j].x * k;
        l += q * k;
        f_ += g * k;
        for (uint x = 0u; x < 4u; x++) {
            ff[x] += g * (g[x] * k);
            fl[x] += q * (g[x] * k);
        }
    }
    f_ /= all_;
    l /= all_;
    // Nothing leans here, or too few are like it to say.
    if (all_ < 12. || dot(f_, f_) < 1e-8) { return vec3(0.); }
    for (uint x = 0u; x < 4u; x++) {
        ff[x] = ff[x] / all_ - f_ * f_[x];
        fl[x] = fl[x] / all_ - l * f_[x];
        // Leaning by less than this is no work of anybody's.
        ff[x][x] += 1.6e-5;
    }
    // Square root of a square, then down it and up again.
    for (uint x = 0u; x < 4u; x++) {
        for (uint y = 0u; y <= x; y++) {
            float s = ff[x][y];
            for (uint k = 0u; k < y; k++) { s -= ff[x][k] * ff[y][k]; }
            if (x == y) { ff[x][y] = sqrt(max(s, 1e-9)); } else { ff[x][y] = s / ff[y][y]; }
        }
    }
    vec3[4] s = {};
    for (uint x = 0u; x < 4u; x++) {
        vec3 v = fl[x];
        for (uint k = 0u; k < x; k++) { v -= s[k] * ff[x][k]; }
        s[x] = v / ff[x][x];
    }
    for (uint y = 0u; y < 4u; y++) {
        uint x = 3u - y;
        vec3 v = s[x];
        for (uint k = x + 1u; k < 4u; k++) { v -= s[k] * ff[k][x]; }
        s[x] = v / ff[x][x];
    }
    // No more than the pixel itself may have by luck and what it has.
    float most_ = 3. * sqrt(max(dim[i].x, luck / all_));
    return clamp(-(s[0] * f_.x + s[1] * f_.y + s[2] * f_.z + s[3] * f_.w), -l - most_, -l + most_);
}

#ifdef IS_GRAVEN
layout(local_size_x = 8, local_size_y = 8) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    At a = here(id);
    if (!a.there) { return; }
    vec3 w = graven_at(a);
    told[work_at(a.px)] = w.xy;
    told[work_at(a.px) + 1u] = vec2(w.z, 0.);
}
#endif

/// Takes the fine work off the light, or (`mode` 1) puts it back.
#ifdef IS_APART_FROM
layout(local_size_x = 8, local_size_y = 8) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    At a = here(id);
    if (!a.there) { return; }
    vec3 w = vec3(told[work_at(a.px)], told[work_at(a.px) + 1u].x);
    vec4 l = light[a.px];
    if (C.mode == 1u) { light[a.px] = vec4(max(l.xyz + w, vec3(0.)), l.w); } else { light[a.px] = vec4(l.xyz - w, l.w); }
}
#endif

/// The noise said of one pixel is itself a guess: that of its neighbours with it.
#ifdef IS_NEAR
layout(local_size_x = 8, local_size_y = 8) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    At a = here(id);
    if (!a.there) { return; }
    vec3 b = base(a.px);
    vec4 sum = vec4(0.);
    for (int y = -1; y <= 1; y++) {
        for (int x = -1; x <= 1; x++) {
            uint j = beside(a.q, ivec2(x, y));
            if (j == NONE) { continue; }
            float some = mix(1., 0., none(j));
            sum += vec4(dim[j].x * taken_noise(a.px, b, j) * some, dim[j].z, some, 1.) * (BELL[abs(x)] * BELL[abs(y)]);
        }
    }
    float noise = sum.x / max(sum.z, 1e-9);
    // Where few samples in a hundred bring most of the light, a pixel that had none of them takes itself for dark and sure,
    // and stays as a black speck: it is no surer than what is like it is on the whole.
    if (C.mode <= 2u && !none(a.px)) {
        vec2 far = vec2(0.);
        for (int y = -3; y <= 3; y++) {
            for (int x = -3; x <= 3; x++) {
                uint j = beside(a.q, ivec2(x, y) * 2);
                if (j == NONE || none(j)) { continue; }
                float k = exp(-apart(a.px, j));
                far += vec2(dim[j].x * taken_noise(a.px, b, j), 1.) * k;
            }
        }
        noise = max(noise, 0.6 * far.x / max(far.y, 1e-9));
    }
    told[a.px] = vec2(noise, sum.y / max(sum.w, 1e-9));
}
#endif

#ifdef IS_LEVEL
layout(local_size_x = 8, local_size_y = 8) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    At a = here(id);
    if (!a.there) { return; }
    uint i = a.px;
    vec3 b = base(i);
    float lp = bright(light[i].xyz, b);
    vec4 own = dim[i];
    vec2 mine = told[i];
    vec4 sum = vec4(0.);
    float noise = 0.;
    float all_ = 0.;
    vec2 dark = vec2(0.);
    float darks = 0.;
    // Of hair only the pixels along it (render/clean.c).
    vec2 way = strand_of(i);
    bool comb = any(notEqual(way, vec2(0.)));
    if (comb && C.mode > 8u) { light2[i] = light[i]; dim2[i] = own; return; }
    for (int y = mix(-2, 0, comb); y <= mix(2, 0, comb); y++) {
        for (int x = -2; x <= 2; x++) {
            uint j = beside(a.q, mix(ivec2(x, y) * int(C.mode), on_(way, x * int(C.mode)), bvec2(comb)));
            if (j == NONE) { continue; }
            float k0 = BELL[abs(x)] * mix(BELL[abs(y)], 1., comb);
            vec4 o = dim[j];
            vec2 theirs = told[j];
            if (own.w > 0. && o.w > 0.) {
                float d = abs(own.y - o.y) / (3. * sqrt(min(mine.y, theirs.y * 4.)) + 0.003);
                float s = k0 * exp(-d);
                dark += vec2(o.y * s, o.z * s * s);
                darks += s;
            }
            if (none(i) || none(j)) { continue; }
            vec4 q = vec4(taken(i, b, j), light[j].w);
            float more = taken_noise(i, b, j);
            // An edge looks as noise does, but only where it is: what is sure of itself on both
            // sides of it is left out of it.
            // On an outline each colour is asked for itself (render/tidy_steps.h).
            vec3 off = abs(light[i].xyz - q.xyz) * b;
            float l = mix(abs(lp - bright(q.xyz, b)), max(max(off.x, off.y), off.z) / lum(b), unsure[i].x >= 1e-6) / (2.5 * sqrt(min(mine.x, theirs.x * more * 2.)) + 1e-4 + abs(lp) * 0.004);
            float k = k0 * exp(-(apart(i, j) + l));
            sum += q * k;
            noise += o.x * more * k * k;
            all_ += k;
        }
    }
    vec4 d = own;
    light2[i] = light[i];
    if (all_ > 0.) { light2[i] = sum / all_; d.x = noise / (all_ * all_); }
    if (darks > 0.) { d.y = dark.x / darks; d.z = dark.y / (darks * darks); }
    dim2[i] = d;
}
#endif

/// What is given back of each pixel: light and how much is clear, the floor's light and how much is of the subject,
/// and its own glow where that is asked for. `mode`: 1 it was cleaned, 2 with its glow.
#ifdef IS_GIVEN
layout(local_size_x = 8, local_size_y = 8) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    At a = here(id);
    if (!a.there) { return; }
    Sum s = sums[a.px];
    float n = 1. / float(max(s.n, 1u));
    vec4 l = vec4(s.light, s.clear) * n;
    vec2 shade = s.shade * n;
    if ((C.mode & 1u) != 0u) {
        l = vec4(light[a.px].xyz * base(a.px), light[a.px].w);
        if (shade.y > 0.) { shade.x = dim[a.px].y * shade.y; }
    }
    // The air's part put back, once the rest is clean.
    l = vec4(l.xyz + s.air * n, l.w * mix(1., s.veil / s.clear, s.clear > 0.));
    uint wide = mix(4u, 6u, (C.mode & 2u) != 0u);
    uint at = a.px * wide;
    told[at] = l.xy;
    told[at + 1u] = l.zw;
    told[at + 2u] = shade;
    told[at + 3u] = vec2(s.subject * n, 0.);
    if (wide == 6u) {
        told[at + 4u] = s.glow.xy * n;
        told[at + 5u] = vec2(s.glow.z * n, 0.);
    }
}
#endif
