#include "render/exr.h"
#include "render/in.h"
#include "render/light.h"
#include "render/surface.h"

static const char *const GOBOS[] = {"none", "window", "slats", "leaves", "rays"};
int light_gobo(const char *name) { for (int i = 0; i < 5; i++) if (!strcmp(name, GOBOS[i])) return i; return -1; }

static float held(float x) { return withinf(x, 0.f, 1.f); }
/// Open from `a` to `b`, its edges a little soft.
static float gap(float t, float a, float b) { return held((t - a) / .05f) * held((b - t) / .05f); }
/// How much gets through at a place of the cone, -1 to 1 across and up.
static float gobo_lets(Gobo g, float x, float y) {
    if (g == GOBO_WINDOW) return (gap(x, -.52f, -.04f) + gap(x, .04f, .52f)) * (gap(y, -.78f, -.30f) + gap(y, -.22f, .26f) + gap(y, .34f, .80f));
    if (g == GOBO_SLATS) { float t = round_one(y * 3.5f); return held((t - .05f) / .12f) * held((.62f - t) / .12f); }
    if (g == GOBO_LEAVES) { float s = sinf(6.3f * x + 2.1f * sinf(4.7f * y + .6f)) + sinf(8.1f * y + 1.7f * sinf(5.9f * x + 1.3f)) + .6f * sinf(14.f * x + 11.f * y); return held((s - .25f) / .35f); }
    if (g == GOBO_RAYS) { float a = atan2f(y, x), s = sinf(5.f * a + .7f) + .8f * sinf(11.f * a + 2.1f) + .6f * sinf(17.f * a); return held((s - .15f) / .5f); }
    return 1.f;
}

/// The mean of what falls off from a third of the way out (`face`), over a disc.
#define DISC_FALL .49083f
/// A place from -1 to 1 as it is, made one that lies as often anywhere as a lamp is bright there.
static float fallen(float x) {
    float m = fabsf(x) * .675f;
    return copysignf(m < .35f ? m : 1.f - .65f * sqrtf(mostf(1.f - (m - .35f) / .325f, 0.f)), x);
}
/// Its height leans up, whichever way it faces.
static V3 across(V3 n) { V3 side = cross(n, v3(0.f, 0.f, 1.f)); return len(side) < 1e-4f ? v3(1.f, 0.f, 0.f) : unit(side); }

/// Watts spread evenly over it, as Blender counts them.
Light light_area(V3 at, V3 to, const float size[2], bool round, V3 watts) {
    Light l = {.kind = round ? LIGHT_DISC : LIGHT_RECT, .n = unit(sub(to, at)), .at = at};
    float area;
    if (round) { l.r = size[0] / 2.f; area = PI_F * l.r * l.r; }
    else { V3 a = across(l.n); l.a = mul(a, size[0] / 2.f); l.b = mul(cross(a, l.n), size[1] / 2.f); area = size[0] * size[1]; }
    l.glow = mul(watts, 1.f / (PI_F * area));
    return l;
}
Light light_ball(V3 at, float r, V3 watts) { return (Light){.kind = LIGHT_BALL, .r = r, .at = at, .glow = mul(watts, 1.f / (4.f * PI_F * PI_F * r * r))}; }
Light light_fire(const LampFire *f) { return (Light){.kind = LIGHT_FIRE, .fire = *f, .glow = f->glow, .ghost = true}; }
/// `angle` across the whole cone, in degrees; `soft` the share of it that fades.
Light light_spot(V3 at, V3 to, float r, float angle, float soft, V3 watts) {
    float half = withinf(to_radians(angle / 2.f), .01f, PI_F / 2.f), inner = half * (1.f - held(soft));
    return (Light){.kind = LIGHT_SPOT, .r = r, .n = unit(sub(to, at)), .inner = cosf(inner), .outer = cosf(half), .at = at, .glow = mul(watts, 1.f / (4.f * PI_F * PI_F * r * r))};
}
/// `watts` a square metre, on a surface that faces it.
Light light_sun(V3 way, float degrees, V3 watts) {
    float edge = cosf(to_radians(withinf(degrees, .1f, 90.f) / 2.f));
    return (Light){.kind = LIGHT_SUN, .edge = edge, .at = unit(way), .glow = mul(watts, 1.f / (PI_F * (1.f - edge * edge)))};
}

/// About how much light it can give `p`, whose surface faces `n` (every way when none).
float light_worth(const Light *l, V3 p, const V3 *n) {
    float k = lum(l->glow);
    if (l->kind == LIGHT_FIRE) return l->fire.worth(l->fire.of, p, n);
    if (l->kind == LIGHT_SUN) {
        float c = n ? dot(*n, l->at) : 1.f, e = l->edge;
        return c < -sqrtf(1.f - e * e) ? 0.f : k * PI_F * (1.f - e * e) * mostf(c, .1f);
    }
    V3 to = sub(l->at, p);
    float d2 = dot(to, to), d = mostf(sqrtf(d2), 1e-9f), area, r = l->r;
    bool flat = l->kind == LIGHT_RECT || l->kind == LIGHT_DISC;
    if (l->kind == LIGHT_SPOT) { float c = -dot(to, l->n) / d; return c < l->outer - r / d ? 0.f : k * PI_F * r * r / mostf(d2, r * r); }
    if (l->kind == LIGHT_RECT) { area = 4.f * len(l->a) * len(l->b); r = hypotf(len(l->a), len(l->b)); } else area = PI_F * r * r;
    if ((flat && -dot(to, l->n) <= 0.f) || (n && dot(to, *n) < -r)) return 0.f;
    float slant = flat ? mostf(-dot(to, l->n) / d, .05f) : 1.f;
    return k * area * slant / (d2 + r * r) * (n ? withinf(dot(to, *n) / d + r / d, .05f, 1.f) : 1.f);
}

/// How much of a spot's light goes along `way` (away from the place lit).
static float beam(const Light *l, V3 way) {
    if (l->kind != LIGHT_SPOT) return 1.f;
    float c = -dot(way, l->n), t = smooth3(held((c - l->outer) / mostf(l->inner - l->outer, 1e-4f)));
    if (l->gobo == GOBO_NONE || t <= 0.f) return t;
    V3 a = across(l->n);
    float wide = mostf(c, 1e-4f) * sqrtf(mostf(1.f - l->outer * l->outer, 1e-6f)) / mostf(l->outer, 1e-4f);
    return t * gobo_lets(l->gobo, -dot(way, a) / wide, -dot(way, cross(a, l->n)) / wide);
}

static float fall(float x) { return held((1.f - fabsf(x)) / .65f); }
/// How bright a place `q` from its middle is over how bright it is on the whole. A lamp that is only seen in mirrors is a
/// photographer's: its cloth is brightest before the bulb and falls off to its frame, and what shines shows it with no hard edge.
static float face(const Light *l, V3 q) {
    if (l->seen) return 1.f;
    if (l->kind == LIGHT_RECT) return fall(dot(q, l->a) / dot(l->a, l->a)) * fall(dot(q, l->b) / dot(l->b, l->b)) / (.675f * .675f);
    return l->kind == LIGHT_DISC ? fall(len(q) / l->r) / DISC_FALL : 1.f;
}

/// How far along `way` it is met.
bool light_meet(const Light *l, V3 p, V3 way, float *t) {
    if (l->kind == LIGHT_FIRE) return false;
    if (l->kind == LIGHT_SUN) { *t = FLT_MAX; return dot(way, l->at) >= l->edge; }
    V3 to = sub(l->at, p);
    if (l->kind == LIGHT_BALL || l->kind == LIGHT_SPOT) {
        float b = dot(to, way);
        V3 off = sub(to, mul(way, b));
        float h = l->r * l->r - dot(off, off);
        if (!(h >= 0.f && b > sqrtf(h))) return false;
        *t = b - sqrtf(h);
        return true;
    }
    float c = dot(way, l->n);
    if (c > -1e-6f) return false;
    *t = dot(to, l->n) / c;
    if (!(*t > 0.f)) return false;
    V3 q = sub(add(p, mul(way, *t)), l->at);
    return l->kind == LIGHT_RECT ? fabsf(dot(q, l->a)) <= dot(l->a, l->a) && fabsf(dot(q, l->b)) <= dot(l->b, l->b) : dot(q, q) <= l->r * l->r;
}

static V3 by_axes(const V3 ab[2], V3 z, V3 w) { return unit(add(add(mul(ab[0], w.c[0]), mul(ab[1], w.c[1])), mul(z, w.c[2]))); }

bool light_aim(const Light *l, V3 p, V2 u, Aim *out) {
    V3 ab[2];
    if (l->kind == LIGHT_FIRE) return l->fire.aim(l->fire.of, p, u, out);
    if (l->kind == LIGHT_SUN) {
        V3 w = surface_cone(l->edge, u);
        frame(l->at, ab);
        *out = (Aim){.way = by_axes(ab, l->at, w), .far = FLT_MAX, .glow = l->glow, .pdf = 1.f / mostf(TAU_F * (1.f - l->edge), 1e-12f)};
        return true;
    }
    if (l->kind == LIGHT_BALL || l->kind == LIGHT_SPOT) {
        V3 to = sub(l->at, p);
        float d = len(to), r = l->r;
        if (d <= r) return false;
        V3 z = mul(to, 1.f / d);
        // From afar the edge's cosine is 1 as near as numbers go: work from its sine.
        float sin2 = (r / d) * (r / d), down = sin2 < 1e-4f ? sin2 / 2.f : 1.f - sqrtf(mostf(1.f - sin2, 0.f)), far;
        V3 w = surface_cone(1.f - down, u);
        frame(z, ab);
        V3 way = by_axes(ab, z, w);
        if (!light_meet(l, p, way, &far)) far = d;
        *out = (Aim){.way = way, .far = far, .glow = mul(l->glow, beam(l, way)), .pdf = 1.f / mostf(TAU_F * down, 1e-12f), .sole = l->ghost};
        return true;
    }
    V3 q;
    float area, x, y;
    if (l->kind == LIGHT_RECT) {
        // More often where it is brighter, so that what it lights is no noisier for that.
        x = u.c[0] * 2.f - 1.f; y = u.c[1] * 2.f - 1.f;
        if (!l->seen) { x = fallen(x); y = fallen(y); }
        q = add(l->at, add(mul(l->a, x), mul(l->b, y))); area = 4.f * len(l->a) * len(l->b);
    } else {
        V2 d = sample_disc(u);
        frame(l->n, ab);
        q = add(l->at, add(mul(ab[0], d.c[0] * l->r), mul(ab[1], d.c[1] * l->r))); area = PI_F * l->r * l->r;
    }
    V3 to = sub(q, p);
    float d2 = dot(to, to), far = sqrtf(d2);
    V3 way = mul(to, 1.f / mostf(far, 1e-12f));
    float c = -dot(way, l->n), f = face(l, sub(q, l->at));
    if (!(c > 1e-5f && f > 1e-4f)) return false;
    *out = (Aim){.way = way, .far = far, .glow = mul(l->glow, f), .pdf = d2 / (c * area) * (l->kind == LIGHT_RECT ? f : 1.f), .sole = l->ghost};
    return true;
}

float light_chance(const Light *l, V3 p, V3 way, float far) {
    if (l->kind == LIGHT_FIRE) return 0.f;
    if (l->kind == LIGHT_SUN) return 1.f / mostf(TAU_F * (1.f - l->edge), 1e-12f);
    if (l->kind == LIGHT_BALL || l->kind == LIGHT_SPOT) {
        V3 to = sub(l->at, p);
        float sin2 = leastf(l->r * l->r / dot(to, to), 1.f), down = sin2 < 1e-4f ? sin2 / 2.f : 1.f - sqrtf(1.f - sin2);
        return 1.f / mostf(TAU_F * down, 1e-12f);
    }
    float area = l->kind == LIGHT_RECT ? 4.f * len(l->a) * len(l->b) : PI_F * l->r * l->r, c = far * far / mostf(-dot(way, l->n) * area, 1e-12f);
    return l->kind == LIGHT_RECT ? c * face(l, sub(add(p, mul(way, far)), l->at)) : c;
}

// ------------------------------------------------------------------ the world
V3 world_way(float u, float v) {
    float a = u * TAU_F, b = v * PI_F, sp = sinf(a), cp = cosf(a), st = sinf(b), ct = cosf(b);
    return v3(-sp * st, -cp * st, ct);
}
static V3 sky_at(const Sky *s, V3 d) {
    float t = powf(fabsf(d.c[2]), mostf(s->fall, .05f));
    V3 to = d.c[2] >= 0.f ? s->top : s->ground, c;
    // Below the horizon its glow is gone soon: a floor is lit, not lit up.
    if (!(d.c[2] >= 0.f)) t = powf(leastf(-d.c[2] * 6.f, 1.f), .7f);
    for (int k = 0; k < 3; k++) c.c[k] = s->horizon.c[k] + (to.c[k] - s->horizon.c[k]) * t;
    for (size_t i = 0; i < s->windows.n; i++) {
        Window w = AT(s->windows, i);
        float a = to_degrees(acosf(withinf(dot(d, w.way), -1.f, 1.f))), k = smooth3(held((w.end - a) / mostf(w.end - w.full, 1e-3f)));
        for (int j = 0; j < 3; j++) c.c[j] += w.glow.c[j] * k;
    }
    return c;
}
World world_even(Mem *m, V3 c) {
    V3s px = {0};
    PUSH(m, px, c);
    World w = world_of(m, 1, 1, px);
    w.even = true; w.all = c;
    return w;
}
static bool alike(V3 a, V3 b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2]; }
World world_sky(Mem *m, const Sky *s) {
    enum { W = 512, H = 256 };
    if (!s->windows.n && alike(s->top, s->horizon) && alike(s->top, s->ground)) return world_even(m, s->top);
    V3s px = {0};
    SIZED(m, px, W * H);
    for (size_t i = 0; i < W * H; i++) px.p[i] = sky_at(s, world_way(((float)(i % W) + .5f) / (float)W, ((float)(i / W) + .5f) / (float)H));
    return world_of(m, W, H, px);
}
World world_of(Mem *m, size_t wide, size_t high, V3s px) {
    World w = {.wide = wide, .high = high, .px = px};
    if (!wide || !high || px.n / wide < high) give_up("a world of no size");
    double sum = 0., all = 0., area = 0., mean = 0.;
    for (size_t i = 0; i < px.n; i++) mean += (double)lum(px.p[i]);
    mean = mean / (double)px.n;
    SIZED(m, w.rows, wide * high);
    SIZED(m, w.cols, high);
    for (size_t y = 0; y < high; y++) {
        double slant = (double)sinf(((float)y + .5f) / (float)high * PI_F), row = 0.;
        float *r = SPAN(w.rows, y * wide, wide);
        const V3 *p = SPAN(w.px, y * wide, wide);
        for (size_t x = 0; x < wide; x++) {
            double l = (double)lum(p[x]);
            all += l * slant; area += slant;
            // A little for the dark: what lies between two points is lit by both.
            row += l + mean * .02 + 1e-9;
            r[x] = (float)row;
        }
        for (size_t x = 0; x < wide; x++) r[x] /= (float)row;
        sum += row * slant;
        AT(w.cols, y) = (float)sum;
    }
    for (size_t y = 0; y < high; y++) AT(w.cols, y) /= (float)sum;
    w.mean = (float)(all / most(area, 1e-9));
    return w;
}
/// Turned round Z, and its light made `by` as much.
void world_turn(World *w, float degrees, float by) {
    w->turn = degrees / 360.f;
    for (size_t i = 0; i < w->px.n; i++) w->px.p[i] = mul(w->px.p[i], by);
    w->mean *= by;
    w->all = mul(w->all, by);
}
static V2 world_place(const World *w, V3 d) {
    float u = atan2f(-d.c[0], -d.c[1]) / TAU_F + w->turn;
    return (V2){{over_floor(u), acosf(withinf(d.c[2], -1.f, 1.f)) / PI_F}};
}
V3 world_see(const World *w, V3 d) {
    if (w->even) return w->all;
    V2 q = world_place(w, d);
    float x = q.c[0] * (float)w->wide - .5f, y = withinf(q.c[1] * (float)w->high - .5f, 0.f, (float)w->high - 1.f), i = floorf(x);
    size_t j = place((double)y);
    float fx = x - i, fy = y - (float)j;
    int64_t at = whole((double)i);
    size_t x0 = round_at(at, (int64_t)w->wide), x1 = round_at(at + 1, (int64_t)w->wide), y1 = j + 1 < w->high ? j + 1 : w->high - 1;
    const V3 *r0 = SPAN(w->px, j * w->wide, w->wide), *r1 = SPAN(w->px, y1 * w->wide, w->wide), a = r0[x0], b = r0[x1], c = r1[x0], e = r1[x1];
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = (a.c[k] * (1.f - fx) + b.c[k] * fx) * (1.f - fy) + (c.c[k] * (1.f - fx) + e.c[k] * fx) * fy;
    return o;
}
typedef struct { size_t i; float in, share; } Place;
static Place find(const float *sums, size_t n, float u) {
    size_t i = part_at(sums, n, u);
    if (i > n - 1) i = n - 1;
    float low = i ? sums[i - 1] : 0.f;
    return (Place){i, withinf((u - low) / mostf(sums[i] - low, 1e-12f), 0.f, .9999f), sums[i] - low};
}
static float by_angle(const World *w, float p, float v) { return p * (float)(w->wide * w->high) / (2.f * PI_F * PI_F * mostf(sinf(v * PI_F), 1e-5f)); }
Aim world_aim(const World *w, V2 u) {
    if (w->even) return (Aim){.way = sample_ball(u), .far = FLT_MAX, .glow = w->all, .pdf = 1.f / (4.f * PI_F)};
    Place y = find(w->cols.p, w->cols.n, u.c[1]), x = find(SPAN(w->rows, y.i * w->wide, w->wide), w->wide, u.c[0]);
    float v = ((float)y.i + y.in) / (float)w->high;
    V3 way = world_way(((float)x.i + x.in) / (float)w->wide - w->turn, v);
    return (Aim){.way = way, .far = FLT_MAX, .glow = world_see(w, way), .pdf = by_angle(w, x.share * y.share, v)};
}
float world_chance(const World *w, V3 d) {
    if (w->even) return 1.f / (4.f * PI_F);
    V2 q = world_place(w, d);
    size_t x = place((double)(q.c[0] * (float)w->wide)), y = place((double)(q.c[1] * (float)w->high));
    if (x > w->wide - 1) x = w->wide - 1;
    if (y > w->high - 1) y = w->high - 1;
    const float *r = SPAN(w->rows, y * w->wide, w->wide), *c = w->cols.p;
    return by_angle(w, (AT(w->cols, y) - (y ? c[y - 1] : 0.f)) * (r[x] - (x ? r[x - 1] : 0.f)), q.c[1]);
}

static bool bad(Wrong *w) { return file_wrong(w, "not a Radiance .hdr picture, or cut short"); }
/// A line's bytes, without its end; false where there is none.
static bool line(const uint8_t *p, size_t n, size_t *at, const uint8_t **out, size_t *long_) {
    const uint8_t *e = *at < n ? memchr(p + *at, '\n', n - *at) : NULL;
    if (!e) return false;
    *out = p + *at; *long_ = (size_t)(e - *out); *at += *long_ + 1;
    return true;
}
/// A whole number as the Rust's `usize` reads one: digits, a plus before them or none.
static bool number(const uint8_t *p, size_t n, size_t *out) {
    if (n > 1 && *p == '+') { p++; n--; }
    *out = 0;
    for (size_t i = 0; i < n; i++) {
        if (p[i] < '0' || p[i] > '9' || __builtin_mul_overflow(*out, (size_t)10, out) || __builtin_add_overflow(*out, (size_t)(p[i] - '0'), out)) return false;
    }
    return n > 0;
}
static bool read_hdr(Mem *m, const uint8_t *p, size_t n, World *out, Wrong *w) {
    const uint8_t *l, *word[5]; size_t many, at = 0, of[5], words = 0, wide, high;
    if (n < 2 || memcmp(p, "#?", 2)) return bad(w);
    do if (!line(p, n, &at, &l, &many)) return bad(w); while (many);
    if (!line(p, n, &at, &l, &many)) return bad(w);
    for (size_t i = 0; i < many && words < 5;) {
        while (i < many && (l[i] == ' ' || (l[i] >= 9 && l[i] <= 13))) i++;
        size_t from = i;
        while (i < many && !(l[i] == ' ' || (l[i] >= 9 && l[i] <= 13))) i++;
        if (i > from) { word[words] = l + from; of[words++] = i - from; }
    }
    if (words != 4 || of[0] != 2 || memcmp(word[0], "-Y", 2) || of[2] != 2 || memcmp(word[2], "+X", 2)) {
        char said[65]; size_t k = 0;
        for (; k < many && k < 64; k++) said[k] = l[k] >= 32 && l[k] < 127 ? (char)l[k] : '?';
        said[k] = 0;
        return file_wrong(w, "a .hdr laid out as \"%s\"; only -Y h +X w is read", said);
    }
    if (!number(word[1], of[1], &high) || !number(word[3], of[3], &wide)) return bad(w);
    if (!wide || !high || wide > (size_t)1 << 27 || high > ((size_t)1 << 27) / wide) return file_wrong(w, "a .hdr of %zu by %zu", wide, high);
    // Each row takes some bytes, however alike its pixels: no room is made for what cannot be there.
    size_t least_row = 4 + 8 * ((wide + 126) / 127), rows = 4 * wide < least_row ? 4 * wide : least_row;
    if ((n - at) / rows < high) return bad(w);
    // Kept at up to 4096 across: a larger one is averaged down as it is read.
    size_t less = (wide + 4095) / 4096, pw = wide / less, ph = high / less;
    if (!ph) return file_wrong(w, "a .hdr of %zu by %zu", wide, high);
    V3s px = {0}; Bytes row = {0};
    SIZED(m, px, pw * ph); FILL(px, v3(0.f, 0.f, 0.f));
    SIZED(m, row, wide * 4);
    float by[256];
    for (int e = 0; e < 256; e++) by[e] = e ? (e < 136 ? 1.f / ldexpf(1.f, 136 - e) : ldexpf(1.f, e - 136)) / (float)(less * less) : 0.f;
    for (size_t y = 0; y < high; y++) {
        if (n - at < 4) return bad(w);
        const uint8_t *h = p + at;
        at += 4;
        if (h[0] == 2 && h[1] == 2 && h[2] < 128 && ((size_t)h[2] << 8 | h[3]) == wide) {
            for (size_t k = 0; k < 4; k++) for (size_t x = 0; x < wide;) {
                if (at >= n) return bad(w);
                size_t run = p[at++]; bool same = run > 128;
                if (same) { run -= 128; if (at >= n) return bad(w); }
                if (!run || run > wide - x || (!same && run > n - at)) return bad(w);
                uint8_t *to = SPAN(row, x * 4, run * 4);
                for (size_t i = 0; i < run; i++) to[i * 4 + k] = p[same ? at : at + i];
                at += same ? 1 : run; x += run;
            }
        } else {
            size_t rest = (wide - 1) * 4;
            if (n - at < rest) return bad(w);
            memcpy(row.p, h, 4);
            copy(row.p + 4, p + at, rest);
            at += rest;
        }
        if (y / less >= ph) continue;
        V3 *to = SPAN(px, y / less * pw, pw);
        for (size_t x = 0; x < pw * less; x++) {
            const uint8_t *c = row.p + x * 4;
            for (int k = 0; k < 3; k++) to[x / less].c[k] += ((float)c[k] + .5f) * by[c[3]];
        }
    }
    // Its middle column is ahead; here the first column is -Y, straight at the camera's back.
    *out = world_of(m, pw, ph, px);
    return true;
}
bool world_read(Mem *m, const void *bytes, size_t n, World *out, Wrong *w) {
    if (!exr_is(bytes, n)) return read_hdr(m, bytes, n, out, w);
    size_t wide, high; V3s px;
    if (!exr_read(m, bytes, n, &wide, &high, &px, w)) return false;
    *out = world_of(m, wide, high, px);
    return true;
}

// ------------------------------------------------------------------ all of them
Group light_group(Mem *m, V3 glow, Lits tris) {
    Group g = {.glow = glow, .tris = tris, .size = 1.f};
    SIZED(m, g.sums, tris.n);
    for (size_t i = 0; i < tris.n; i++) {
        const Lit *t = &AT(tris, i); const V3 *c = t->corners.p;
        g.area += t->area;
        g.mid = add(g.mid, mul(add(add(c[0], c[1]), c[2]), t->area / 3.f));
        AT(g.sums, i) = g.area;
    }
    g.mid = mul(g.mid, 1.f / mostf(g.area, 1e-20f));
    for (size_t i = 0; i < tris.n; i++) for (int c = 0; c < 3; c++) g.reach = mostf(g.reach, len(sub(AT(tris, i).corners.p[c], g.mid)));
    return g;
}
Group light_put(const Group *g, const Put34 *at) {
    Group o = *g;
    V3 c[3];
    for (int k = 0; k < 3; k++) c[k] = v3(at->m[0][k], at->m[1][k], at->m[2][k]);
    float much = cbrtf(fabsf(dot(c[0], cross(c[1], c[2]))));
    o.area = g->area * much * much; o.mid = put_point(at, g->mid); o.reach = g->reach * much;
    o.size = 1.f / mostf(much * much, 1e-20f); o.placed = true; o.at = *at;
    return o;
}

Lights light_all(Mem *m, Lamps list, Groups groups, const World *world, Ids first, Ids of) {
    if (list.n >= LIGHT_MOST) give_up("more lights than a picture has room for");
    LampAts at = {0};
    for (size_t i = 0; i < groups.n; i++) { const Group *g = &AT(groups, i); PUSH(m, at, (LampAt){g->mid, g->reach, light_power(g)}); }
    return (Lights){list, groups, world, lamp_tree(m, at), first, of};
}
/// Which lamp a face is of: its own number, or on one of many that number among those of its thing.
uint32_t light_lamp(const Lights *l, uint32_t group, uint32_t copy) {
    if (copy == UINT32_MAX || group == UINT32_MAX) return group;
    if (copy >= l->first.n || l->first.p[copy] == UINT32_MAX) return UINT32_MAX;
    return AT(l->of, l->first.p[copy] + group);
}

void light_odds(const Lights *l, V3 p, const V3 *n, Odds *o) {
    size_t lamps = l->list.n, room = LIGHT_MOST - lamps - 1;
    *o = (Odds){.aims = 1, .faces = n != NULL};
    if (n) o->n = *n;
    for (size_t i = 0; i < lamps; i++) o->of[i] = light_worth(&l->list.p[i], p, n);
    if (l->groups.n <= room) {
        for (int i = 0; i < LIGHT_MOST; i++) o->cut[i] = LAMP_NONE;
        for (size_t i = 0; i < l->groups.n; i++) { o->of[lamps + i] = lamp_worth(&AT(l->tree.all, i), p, n); o->cut[i] = (uint32_t)i; }
        o->cuts = (uint32_t)l->groups.n;
    } else lamp_cut(&l->tree, p, n, o->of + lamps, room, o);
    size_t count = lamps + o->cuts + 1;
    // An even world is found as well by any way light goes on as by aiming for it.
    o->of[count - 1] = l->world->even ? 0.f : l->world->mean * PI_F;
    float sum = 0.f, all = 0.f;
    for (size_t i = 0; i < count; i++) sum += o->of[i];
    if (!(sum > 0.f)) return;
    // None that could give anything is left to chance alone.
    float floor = sum * .02f;
    for (size_t i = 0; i < count; i++) if (o->of[i] > 0.f) { o->of[i] = mostf(o->of[i], floor); all += o->of[i]; }
    for (size_t i = 0; i < count; i++) o->of[i] /= all;
}

bool light_find(const Lights *l, V3 p, const Odds *odds, float pick, V2 u, LitNow now, const void *of, LampFound *out) {
    size_t lamps = l->list.n, count = lamps + odds->cuts + 1, i = count;
    for (size_t k = 0; k < count; k++) {
        float o = odds->of[k];
        if (!(o > 0.f)) continue;
        i = k;
        if (pick < o) break;
        pick -= o;
    }
    if (i == count) return false;
    float by = odds->of[i], down;
    *out = (LampFound){.lamp = LAMP_NONE};
    if (i == count - 1) { out->aim = world_aim(l->world, u); out->aim.pdf *= by; return out->aim.pdf > 0.f; }
    if (i < lamps) { if (!light_aim(&l->list.p[i], p, u, &out->aim)) return false; out->aim.pdf *= by; return true; }
    uint32_t gi = lamp_down(&l->tree, odds->cut[i - lamps], p, odds->faces ? &odds->n : NULL, withinf(pick / by, 0.f, .999999f), &down);
    by = by * down;
    const Group *g = &AT(l->groups, gi);
    // The triangle and the place on it from the same pair, by what is left of the first number.
    float x = u.c[0] * g->area * g->size;
    size_t k = part_at(g->sums.p, g->sums.n, x);
    if (k > g->tris.n - 1) k = g->tris.n - 1;
    const Lit *t = &AT(g->tris, k);
    float r = sqrtf(withinf((x - (AT(g->sums, k) - t->area)) / mostf(t->area, 1e-20f), 0.f, .99999f)), b = r * (1.f - u.c[1]), c = r * u.c[1], less = 1.f;
    Tri3 q = t->corners, moved;
    if (g->placed) for (int j = 0; j < 3; j++) q.p[j] = put_point(&g->at, q.p[j]);
    else if (now && now(of, t, &moved, &less)) q = moved;
    else less = 1.f;
    V3 e = sub(q.p[1], q.p[0]), f = sub(q.p[2], q.p[0]), to = sub(add(q.p[0], add(mul(e, b), mul(f, c))), p);
    float d2 = dot(to, to), far = sqrtf(d2);
    V3 way = mul(to, 1.f / mostf(far, 1e-12f));
    float cos = fabsf(dot(way, unit(cross(e, f))));
    if (!(cos > 1e-5f)) return false;
    *out = (LampFound){{.way = way, .far = far, .glow = g->glow, .pdf = by * d2 / (cos * g->area) * less}, gi, t->tri, {{b, c}}};
    return true;
}

float light_group_chance(const Lights *l, const Odds *o, V3 p, uint32_t g, float far, float cos) {
    size_t k; float by;
    if (!lamp_up(&l->tree, g, o, p, o->faces ? &o->n : NULL, &k, &by)) return 0.f;
    return o->of[l->list.n + k] * by * far * far / mostf(fabsf(cos) * AT(l->groups, g).area, 1e-12f);
}
float light_world_chance(const Lights *l, const Odds *o, V3 way) { return o->of[l->list.n + o->cuts] * world_chance(l->world, way); }

bool light_met(const Lights *l, V3 p, V3 way, float far, bool camera, const Odds *o, size_t *i, V3 *glow, float *chance) {
    for (; *i < l->list.n; ++*i) {
        const Light *a = &l->list.p[*i];
        float t;
        if ((camera && !a->seen) || a->ghost) continue;
        // The sun is behind everything there is.
        if (!light_meet(a, p, way, &t) || !(t < far || far == FLT_MAX)) continue;
        bool flat = a->kind == LIGHT_RECT || a->kind == LIGHT_DISC;
        *glow = mul(a->glow, beam(a, way) * (flat ? face(a, sub(add(p, mul(way, t)), a->at)) : 1.f));
        *chance = o ? o->of[*i] * light_chance(a, p, way, t) : 0.f;
        ++*i;
        return true;
    }
    return false;
}
