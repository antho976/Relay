// The air of a mood, its halo, what is far behind, and the last touch: src/render/mood.rs from where it is no longer read. The motes are
// in motes.c.
#include "render/in.h"
#include "render/mood.h"
#include "fluid/four.h"

static bool is(const char *a, const char *b) { return !strcmp(a, b); }
static Text said(const char *s) { return (Text){s, strlen(s)}; }

// ------------------------------------------------------------------ the air
static HazeLayer layer(const HazeAsk *h, bool lies, float low, float reach, float r, float ground, uint32_t seed) {
    // As much as is said of what is behind is hidden, right through the middle of it.
    float thick = -logf(1.f - withinf(h->much, 0.f, .995f)) / (reach * 16.f / 15.f);
    return (HazeLayer){.thick = thick, .color = h->color, .far = h->far, .lies = lies, .low = {lies ? ground : 0.f, lies ? low : 0.f}, .uneven = h->uneven,
        .billows = h->billows.is ? h->billows.x : r * (lies ? 1.1f : 1.7f), .seed = seed};
}
bool mood_thin(Mem *m, const HazeAsk *haze, const HazeAsk *fog, V3 mid, float r, float ground, const Eye *eye, Haze *out) {
    const HazeAsk *first = haze ? haze : fog;
    if (!first) return false;
    V3 back = eye->back;
    // An eye that stands in what it looks at sees a part of it: in a wood the haze goes from the eye as far again past what it looks at, and hides so much of that;
    // spread over all of the wood there would be next to none before the eye.
    // It is so by degrees: one before cliffs hardly larger than the way to him is looked at himself, and is not to be dulled.
    float stands = eye->flat ? 0.f : withinf((r / mostf(eye->focus, 1e-6f) - 1.f) / 3.f, 0.f, 1.f);
    stands *= stands * (3.f - 2.f * stands);
    const V3 seen = sub(eye->at, mul(back, eye->focus));
    float reach = NAN;
    if (haze && haze->reach.is) reach = mostf(reach, haze->reach.x);
    if (fog && fog->reach.is) reach = mostf(reach, fog->reach.x);
    const bool told = isfinite(reach);
    if (!told) reach = r * 4.5f;
    // Most of it is behind the subject, which stands out from it: haze before it only makes it dull.
    mid = sub(mid, mul(back, reach * .36f));
    if (stands > 0.f) {
        mid = add(mid, mul(sub(seen, mid), stands));
        if (!told) reach *= powf(eye->focus / reach, stands);
        r *= powf(eye->focus / 4.5f / r, stands);
    }
    // What is sharp has the haze's own colour; from there on it turns, and has done well before the haze ends.
    V3 sharp = sub(eye->at, mul(back, eye->focus));
    *out = (Haze){.mid = mid, .reach = reach, .ahead = first->ahead, .sharp = sharp, .turns = mul(back, -1.f), .turned = mostf((dot(sub(sharp, mid), back) + reach) * .6f, reach * .2f)};
    if (haze) PUSH(m, out->layers, layer(haze, haze->low.is, haze->low.x, reach, r, ground, 3));
    if (fog) PUSH(m, out->layers, layer(fog, true, fog->low.is ? fog->low.x : r * .22f, reach, r, ground, 5));
    for (size_t i = 0; stands > 0.f && i < out->layers.n; i++) out->layers.p[i].thick *= 1.f + stands;
    return true;
}

bool mood_plume(const SmokeAsk *s, float fine, Plume *out) {
    if (!plume_named(said(s->kind), out)) return false;
    size_t most_ = out->fine, grid = place((double)roundf((float)most_ * fine));
    grid = grid < 1 ? 1 : grid > most_ ? most_ : grid;
    // Fewer places want fewer points.
    float k = 1.f;
    if (grid < most_) { float q = (float)grid / (float)most_; k = mostf(q * q, .2f); }
    out->points = place((double)((float)out->points * k));
    out->wind = v3(s->wind[0] * .35f, s->wind[1] * .35f, 0.f);
    out->seed = s->seed; out->fine = grid;
    return true;
}
static size_t steps(float x) { return place((double)withinf(roundf(x), 1.f, 2400.f)); }
bool mood_step(const SmokeAsk *s, float on, size_t *out) {
    Plume p;
    if (!plume_named(said(s->kind), &p)) return false;
    EffectUsual u = effect_usual(said(s->kind));
    float time = s->time.is ? s->time.x : 0.f;
    // What goes off once is seen a little after; what goes on is seen when it has settled.
    if (s->round.is) {
        float x = fmodf(on + time, s->round.x);
        if (x < 0.f) x += fabsf(s->round.x);
        *out = steps(x * 30.f * u.pace * s->pace);
        return true;
    }
    float start = u.looped ? (float)p.full + time * 30.f * u.pace : (s->time.is ? s->time.x : .7f) * 30.f * u.pace;
    *out = steps(start + on * 30.f * u.pace);
    return true;
}
static int32_t low_whole(float x) { return x >= 2147483648.f ? INT32_MAX : x >= -2147483648.f ? (int32_t)x : x < 0.f ? INT32_MIN : 0; }
int32_t mood_lap(const SmokeAsk *s, float on) { return s->round.is ? low_whole(floorf((on + (s->time.is ? s->time.x : 0.f)) / s->round.x)) : 0; }
/// How high a kind goes when the subject reaches 1.
float mood_high(const SmokeAsk *s, float r) {
    if (s->size.is) return s->size.x;
    static const struct { const char *kind; float high; } all[] = {{"incense", 1.15f}, {"smoke", 1.5f}, {"steam", .6f}, {"chimney", 2.2f}, {"dust", 1.2f}, {"fire", .9f}, {"torch", .55f}, {"explosion", 2.2f}, {"blast", 2.2f}};
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) if (is(all[i].kind, s->kind)) return all[i].high * r;
    return 1.3f * r;
}
Puff mood_puff(const SmokeAsk *s, const Cloud *cloud, V3 at, float r) {
    EffectUsual u = effect_usual(said(s->kind));
    float size = mood_high(s, r);
    V3 c = s->color.at;
    if (!s->color.is) for (int k = 0; k < 3; k++) c.c[k] = powf(u.color.c[k], .25f);
    const V3 *fire = s->burns ? s->fire : u.fire;
    return (Puff){.cloud = cloud, .at = at, .size = size, .thick = 26.f * u.thick * s->much / size, .color = c, .ahead = is(s->kind, "incense") || is(s->kind, "steam") ? .5f : .35f,
        .fire = {fire[0], fire[1]}, .glow = u.glow * .8f * s->glow};
}

Light mood_rays(const RaysAsk *a, V3 mid, float r, V3 back) {
    float flat = hypotf(back.c[0], back.c[1]), x = 0.f, y = -1.f;
    if (!(flat < 1e-3f)) { x = back.c[0] / flat; y = back.c[1] / flat; }
    V3 p = v3(-1.9f, 2.3f, 3.1f);
    V3 at = a->from.is ? a->from.at : add(mid, mul(v3(-y * p.c[0] - x * p.c[1], x * p.c[0] - y * p.c[1], p.c[2]), r)), to = a->to.is ? a->to.at : add(mid, v3(0.f, 0.f, -.15f * r));
    float far = len(sub(to, at)) / mostf(r, 1e-6f);
    // As bright on the subject from any distance.
    Light l = light_spot(at, to, .05f * r, a->angle, .35f, mul(a->color, 900.f * a->power * far * far * r * r));
    l.gobo = a->gobo;
    return l;
}

// ------------------------------------------------------------------ a halo
static void ring(Mem *m, V3s *points, Tris *tris, V3 at, float r, float tube) {
    enum { N = 128, M = 8 };
    uint32_t first = (uint32_t)points->n;
    for (int i = 0; i < N; i++) {
        float a = (float)i / (float)N * TAU_F, s = sinf(a), c = cosf(a);
        for (int j = 0; j < M; j++) {
            float b = (float)j / (float)M * TAU_F, t = sinf(b), u = cosf(b);
            PUSH(m, *points, add(at, v3(c * (r + u * tube), t * tube * .7f, s * (r + u * tube))));
        }
    }
    #define Q(i, j) (first + (i) % N * M + (j) % M)
    for (uint32_t i = 0; i < N; i++) for (uint32_t j = 0; j < M; j++) {
        uint32_t a = Q(i, j), b = Q(i + 1, j), c = Q(i + 1, j + 1), d = Q(i, j + 1);
        PUSH(m, *tris, ((Tri){{a, c, b}})); PUSH(m, *tris, ((Tri){{a, d, c}}));
    }
}
Mesh mood_halo(Mem *m, const HaloAsk *h, V3 at, float r, Material *mat) {
    V3s points = {0};
    Tris tris = {0};
    float tube = r * .011f * h->width;
    ring(m, &points, &tris, at, r, tube);
    if (!is(h->style, "ring")) ring(m, &points, &tris, at, r * (is(h->style, "double") ? 1.12f : .9f), tube * .45f);
    if (is(h->style, "rays")) for (int i = 0; i < 36; i++) {
        static const float longs[3] = {1.5f, 1.22f, 1.32f}, round[4][2] = {{1.f, 0.f}, {0.f, 1.f}, {-1.f, 0.f}, {0.f, -1.f}};
        float a = ((float)i + .5f) / 36.f * TAU_F, s = sinf(a), c = cosf(a), way[2][2] = {{1.05f * r, .8f}, {r * longs[i % 3], .05f}};
        V3 o = v3(c, 0.f, s), x = v3(-s, 0.f, c);
        uint32_t first = (uint32_t)points.n;
        for (int e = 0; e < 2; e++) for (int k = 0; k < 4; k++)
            PUSH(m, points, add(at, add(mul(o, way[e][0]), add(mul(x, round[k][0] * tube * way[e][1]), v3(0.f, round[k][1] * tube * way[e][1], 0.f)))));
        for (uint32_t j = 0; j < 4; j++) {
            uint32_t p = first + j, q = first + (j + 1) % 4, u = first + 4 + (j + 1) % 4, d = first + 4 + j;
            PUSH(m, tris, ((Tri){{p, q, u}})); PUSH(m, tris, ((Tri){{p, u, d}}));
        }
    }
    *mat = material_plain();
    mat->name = "Halo"; mat->color = v3(0.f, 0.f, 0.f); mat->emit = mul(h->color, 9.f * h->power);
    return mesh_of_tris(m, points, tris);
}

// ------------------------------------------------------------------ what is far behind
/// Noise in the plane that is smooth, from -1 to 1 or so: broad shapes and finer ones on them.
static float rough(const Stir *s, float x, float y, float z) {
    V3 a = stir_at(s, v3(x, y, z)), b = stir_at(s, v3(x * 2.1f + a.c[1] * .4f, y * 2.1f + a.c[2] * .4f, z + 3.7f)), c = stir_at(s, v3(x * 4.6f + b.c[1] * .3f, y * 4.6f + b.c[2] * .3f, z + 9.1f));
    return a.c[0] * .55f + b.c[0] * .3f + c.c[0] * .15f;
}
static V3 mix(const Behind *b, float t) { V3 o; for (int k = 0; k < 3; k++) o.c[k] = b->dark.c[k] + b->color.c[k] * b->power * t; return o; }
static V3 over(V3 c, float much, V3 wall) { V3 o; for (int k = 0; k < 3; k++) o.c[k] = c.c[k] * much + wall.c[k] * (1.f - much); return o; }
/// Its light at a place of the picture; `x` goes from -1 to 1 by the longer side, `y` up.
static V3 behind_at(const Behind *b, const Stir *s, float x, float y, const float mid[2]) {
    float dx = x - mid[0], dy = y - mid[1], far = hypotf(dx, dy * .85f), side = fabsf(dx);
    float glow = expf(-far * far * 3.2f) * .75f + expf(-far * 2.2f) * .35f, k = (float)b->seed * 1.7f;
    if (is(b->mood, "glow")) return mix(b, glow);
    if (is(b->mood, "clouds")) {
        float n = rough(s, x * 2.2f + k, y * 2.8f, .5f) + .35f * rough(s, x * 6.f + k, y * 7.f, 4.5f);
        return mix(b, glow * withinf(.55f + .75f * n, .05f, 2.2f) + .03f * mostf(.5f + n, 0.f));
    }
    if (is(b->mood, "hall")) {
        // Arches one behind another, each paler with what hangs in the air between.
        static const float wides[3] = {.34f, .55f, .9f}, ts[3] = {.34f, .16f, .05f}, rims[3] = {.8f, .6f, .4f};
        V3 c = mix(b, glow * 1.1f);
        for (int i = 0; i < 3; i++) {
            float y0 = mid[1] - .1f + wides[i] * .55f, w = wides[i] * .5f;
            float open = y < y0 ? ease(w * 1.03f, w, side) : ease(w * 1.03f, w, hypotf(side, (y - y0) * .72f)), t = ts[i] * (.35f + .65f * expf(-far * 1.4f));
            // The edge of each pillar catches a little.
            float rim = ease(w * 1.12f, w * 1.03f, side) * .35f * rims[i], stone = 1.f + .35f * rough(s, x * 9.f + k, y * 9.f, 2.f + (float)i);
            c = over(c, open, mix(b, glow * t * stone + rim * glow * stone));
        }
        return c;
    }
    // Rock on both sides, layer before layer, and light in the gap between.
    static const float edges[3] = {.42f, .62f, .86f}, roofs[3] = {.62f, .8f, 1.02f}, softs[3] = {.10f, .06f, .04f}, ts[3] = {.15f, .055f, .014f};
    V3 c = mix(b, glow * mostf(.8f + .5f * rough(s, x * 2.f + k, y * 2.4f, .5f), .1f));
    for (int i = 0; i < 3; i++) {
        float z = 5.f + (float)i * 3.1f, sign = x == x ? copysignf(1.f, x) : x, soft = softs[i];
        float edge = edges[i] + .30f * rough(s, k + z, y * 1.3f + z, z) + .07f * rough(s, sign * 3.f + k, y * 6.f, z + 1.f), roof = roofs[i] + .22f * rough(s, x * 1.6f + k, z, z + 2.f);
        float in = (1.f - ease(edge - soft, edge + soft, side)) * (1.f - ease(roof - soft, roof + soft, y - mid[1] + .12f * side));
        float face = withinf(.6f + .9f * rough(s, x * 5.f + k, y * 3.2f, z), .1f, 1.6f);
        c = over(c, in, mix(b, ts[i] * face * (.25f + expf(-far * 1.1f))));
    }
    return c;
}
typedef struct { const Behind *b; Film *f; const Stir *s; float whole[2], from[2], mid[2], longer; } Under;
static void unders(void *of, size_t from, size_t to) {
    const Under *a = of;
    size_t w = a->f->size[0];
    for (size_t i = from; i < to; i++) {
        float *c = &AT(a->f->clear, i), much = withinf(*c, 0.f, 1.f);
        if (much > 0.f) {
            float x = (float)(i % w) + .5f + a->from[0], y = (float)(i / w) + .5f + a->from[1];
            V3 b = behind_at(a->b, a->s, (x - a->whole[0] / 2.f) / a->longer, (a->whole[1] / 2.f - y) / a->longer, a->mid), *l = &AT(a->f->light, i);
            for (int k = 0; k < 3; k++) l->c[k] += mostf(b.c[k], 0.f) * much;
        }
        *c = 0.f;
    }
}
void mood_under(const Behind *b, Film *f, const float on[2], const float whole[2], const float part[4], unsigned threads) {
    Mem own;
    mem_open(&own);
    const float *at = b->placed ? b->at : on;
    Under a = {b, f, stir_new(&own, b->seed ^ 0x62656869u), {whole[0], whole[1]}, {part[0] * whole[0], part[1] * whole[1]}, {0.f}, mostf(whole[0], whole[1]) / 2.f};
    a.mid[0] = (at[0] * whole[0] - whole[0] / 2.f) / a.longer; a.mid[1] = (whole[1] / 2.f - at[1] * whole[1]) / a.longer;
    share(f->light.n, 512, threads, unders, &a);
    mem_close(&own);
}

// ------------------------------------------------------------------ the last touch
typedef struct { Print *p; const Grade *g; float vignette, half, mid[2]; } Finish;
static void finishes(void *of, size_t from, size_t to) {
    const Finish *f = of;
    const Grade *g = f->g;
    size_t w = f->p->size[0];
    for (size_t i = from; i < to; i++) {
        float *q = AT(f->p->px, i).c, a = q[3];
        if (a <= 0.f) continue;
        V3 c;
        for (int k = 0; k < 3; k++) c.c[k] = mostf(q[k] / a, 0.f);
        if (g) {
            float warm[3] = {1.f + .22f * g->warm, 1.f + .02f * g->warm, 1.f - .28f * g->warm}, l = lum(c), t = ease(.02f, .5f, l);
            for (int k = 0; k < 3; k++) c.c[k] = mostf(l + (c.c[k] - l) * g->colour, 0.f) * warm[k] * (g->shadows.c[k] + (g->lights.c[k] - g->shadows.c[k]) * t);
            // More of it about the grey in the middle: a curve that keeps black and white where they are.
            if (g->contrast != 0.f) {
                float s = material_to_srgb(leastf(mostf(lum(c), 1e-6f), 1.f)), new = s + g->contrast * (s * s * (3.f - 2.f * s) - s);
                c = mul(c, material_to_linear(withinf(new, 0.f, 1.f)) / mostf(material_to_linear(s), 1e-6f));
            }
        }
        if (f->vignette > 0.f) c = mul(c, 1.f - f->vignette * ease(.35f, 1.05f, hypotf((float)(i % w) + .5f - f->mid[0], (float)(i / w) + .5f - f->mid[1]) / f->half) * .92f);
        for (int k = 0; k < 3; k++) q[k] = leastf(c.c[k], 1.f) * a;
    }
}
void mood_finish(Print *p, const Grade *g, float vignette, const float whole[2], const float part[4], unsigned threads) {
    Finish f = {p, g, vignette, hypotf(whole[0], whole[1]) / 2.f, {(.5f - part[0]) * whole[0], (.5f - part[1]) * whole[1]}};
    share(p->px.n, 1024, threads, finishes, &f);
}
