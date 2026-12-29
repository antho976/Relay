#include <float.h>
#include "forge/lists.h"
#include "forge/helm.h"

const char *solid_why(Mem *mem, const char *how, ...) __attribute__((format(printf, 2, 3)));
const char *const HELM_KINDS[6] = {"armet", "sallet", "bascinet", "barbute", "great", "combat"};

Why helm_skull(Mem *m, V3s pts, V3 neck, Skull *out) {
    float top = -FLT_MAX;
    EACH(V3, p, pts) top = mostf(top, Z(p));
    V3s on = {0};
    EACH(V3, p, pts) if (Z(p) > Z(neck) + (top - Z(neck)) * 0.25f) PUSH(m, on, p);
    if (on.n < 40) return "a helmet needs a head: skin that hangs on the bone `head`";
    // The brow, not the nose, is how far forward it is.
    float fore = FLT_MAX, back = -FLT_MAX, side = 0.f;
    EACH(V3, p, on) if (Z(p) > Z(neck) + (top - Z(neck)) * 0.66f) { fore = leastf(fore, Y(p)); back = mostf(back, Y(p)); }
    EACH(V3, p, on) side = mostf(side, fabsf(X(p) - X(neck)));
    float mid = (fore + back) / 2.f, chin = top;
    // The chin: the lowest of what is well forward.
    EACH(V3, p, pts) if (Y(p) < fore + (back - fore) * 0.22f && fabsf(X(p) - X(neck)) < side * 0.35f) chin = leastf(chin, Z(p));
    float tall = withinf(top - chin, (back - fore) * 0.8f, (back - fore) * 1.6f);
    *out = (Skull){.at = v3(X(neck), mid, top - tall * 0.5f), .up = tall * 0.5f, .down = tall * 0.5f, .fore = mid - fore, .back = back - mid, .side = side, .skin = pts};
    return NULL;
}

/// Some numbers of a table below; `n` 0: none.
typedef struct { float p[6]; size_t n; } Some;
typedef struct { float p[6][2]; size_t n; } Pairs;
#define N_(...) {{__VA_ARGS__}, sizeof((float[]){__VA_ARGS__}) / sizeof(float)}
/// The form of a kind: how far it stands off the head, how pointed its crown is, and how it narrows downward, each a share of what it is at
/// the eyes: at the sides, in front and behind, evenly from the eyes to the throat.
typedef struct { float pad[4], crown, lean; Some wide, fore, back; } Form;
/// One plate of it: where its middle line runs and where its left side does, from its upper edge down, in degrees round from the front and
/// up from level; over the crown goes on past 90.
typedef struct {
    const char *name;
    Some mid;
    Pairs side, via;                                                        // `via`: the line half way between the two, when that is not the shortest way
    float over, comb;                                                       // over the form by so much, metres
    Some snout;                                                             // how far its middle comes forward, by how far down it is
    float ridge;                                                            // and how sharp the ridge there is; 0: 1
    float flare[2];                                                         // its ends turned out
    float sight;                                                            // where its sights are, down it; breaths below them
    bool breaths, pivot;
} Patch;
typedef struct { const char *name; Form form; Patch plates[3]; size_t n; } HelmKind;
static const HelmKind KINDS[] = {
    {"armet", {{0.017f, 0.019f, 0.019f, 0.014f}, 2.2f, 0.006f, N_(1.f, 1.f, 0.96f, 0.88f, 0.8f, 0.77f), N_(1.f, 1.02f, 1.02f, 0.97f, 0.86f, 0.8f), N_(1.f, 0.99f, 0.93f, 0.82f, 0.72f, 0.7f)}, {
        {.name = "", .mid = N_(26.f, 90.f, 150.f, 198.f, 227.f), .side = {{{70.f, 14.f}, {84.f, -6.f}, {96.f, -26.f}, {112.f, -44.f}, {124.f, -50.f}}, 5}, .comb = 0.017f, .flare = {0.f, 0.007f}},
        {.name = "bevor", .mid = N_(-14.f, -34.f, -51.f), .side = {{{112.f, -4.f}, {114.f, -28.f}, {118.f, -50.f}}, 3}, .over = 0.0045f, .snout = N_(0.012f, 0.016f, 0.006f), .ridge = 1.3f, .flare = {0.f, 0.012f}},
        {.name = "visor", .mid = N_(34.f, 13.f, -8.f, -26.f), .side = {{{97.f, 13.f}, {100.f, 8.f}, {100.f, 2.f}, {97.f, -4.f}}, 4}, .over = 0.010f, .snout = N_(0.003f, 0.012f, 0.056f, 0.026f), .ridge = 1.35f, .sight = 0.44f, .breaths = true, .pivot = true},
    }, 3},
    {"bascinet", {{0.046f, 0.018f, 0.020f, 0.013f}, 1.62f, 0.022f, N_(1.f, 1.f, 0.97f, 0.9f, 0.84f, 0.82f), N_(1.f, 1.f, 1.f, 0.95f, 0.88f, 0.84f), N_(1.f, 1.f, 0.96f, 0.88f, 0.8f, 0.78f)}, {
        {.name = "", .mid = N_(24.f, 90.f, 150.f, 198.f, 228.f), .side = {{{50.f, 13.f}, {55.f, -8.f}, {58.f, -30.f}, {70.f, -48.f}, {116.f, -53.f}}, 5}, .comb = 0.005f, .flare = {0.f, 0.004f}},
        {.name = "visor", .mid = N_(33.f, 8.f, -14.f, -34.f, -50.f), .side = {{{88.f, 15.f}, {90.f, 7.f}, {88.f, -6.f}, {80.f, -22.f}, {66.f, -42.f}}, 5}, .over = 0.0055f, .snout = N_(0.004f, 0.022f, 0.066f, 0.036f, 0.008f), .ridge = 1.25f, .sight = 0.32f, .breaths = true, .pivot = true},
    }, 2},
    {"sallet", {{0.018f, 0.021f, 0.020f, 0.016f}, 2.15f, 0.004f, N_(1.f, 1.02f, 1.03f, 1.02f, 1.f, 1.f), N_(1.f, 1.02f, 1.02f, 1.f, 0.98f, 0.95f), N_(1.f, 1.03f, 1.12f, 1.28f, 1.5f, 1.7f)}, {
        {.name = "", .mid = N_(25.f, 90.f, 150.f, 188.f, 212.f), .side = {{{62.f, 16.f}, {72.f, -8.f}, {92.f, -22.f}, {118.f, -29.f}, {146.f, -33.f}}, 5}, .comb = 0.011f, .flare = {0.f, 0.012f}},
        {.name = "visor", .mid = N_(36.f, 9.f, -13.f), .side = {{{98.f, 16.f}, {102.f, 4.f}, {98.f, -10.f}}, 3}, .over = 0.0055f, .snout = N_(0.003f, 0.010f, 0.014f), .ridge = 1.3f, .sight = 0.56f, .pivot = true, .flare = {0.f, 0.004f}},
    }, 2},
    {"barbute", {{0.018f, 0.017f, 0.019f, 0.013f}, 2.1f, 0.004f, N_(1.f, 1.f, 0.98f, 0.94f, 0.92f, 0.95f), N_(1.f, 1.02f, 1.04f, 1.02f, 0.98f, 0.96f), N_(1.f, 0.99f, 0.94f, 0.86f, 0.82f, 0.86f)}, {
        // Its upper edge goes over the brow, round the eye and in to the cheek; its sides are the edges beside the mouth.
        {.name = "", .mid = N_(9.f, 45.f, 90.f, 145.f, 195.f, 230.f), .via = {{{33.f, 6.f}, {58.f, 22.f}, {84.f, 18.f}, {92.f, -4.f}, {97.f, -30.f}, {104.f, -54.f}}, 6},
         .side = {{{14.f, -14.f}, {10.5f, -22.f}, {10.f, -30.f}, {10.f, -38.f}, {11.5f, -47.f}, {17.f, -55.f}}, 6}, .comb = 0.009f, .flare = {0.f, 0.008f}},
    }, 1},
    {"great", {{0.024f, 0.024f, 0.022f, 0.017f}, 5.f, 0.f, N_(1.f, 1.02f, 1.03f, 1.02f, 1.f, 0.99f), N_(1.f, 1.03f, 1.05f, 1.05f, 1.03f, 1.f), N_(1.f, 1.01f, 1.01f, 1.f, 0.98f, 0.96f)}, {
        {.name = "", .mid = N_(50.f, 90.f, 130.f), .via = {{{34.f, 50.f}, {90.f, 72.f}, {146.f, 50.f}}, 3}, .side = {{{68.f, 50.f}, {90.f, 50.f}, {112.f, 50.f}}, 3}, .over = 0.003f},
        {.name = "back", .mid = N_(127.f, 155.f, 180.f, 205.f, 227.f), .via = {{{134.f, 53.f}, {134.f, 26.f}, {134.f, 0.f}, {134.f, -28.f}, {134.f, -53.f}}, 5}, .side = {{{88.f, 53.f}, {88.f, 26.f}, {88.f, 0.f}, {88.f, -28.f}, {88.f, -53.f}}, 5}},
        {.name = "front", .mid = N_(53.f, 27.f, 2.f, -26.f, -55.f), .side = {{{95.f, 53.f}, {95.f, 26.f}, {95.f, 0.f}, {95.f, -28.f}, {95.f, -53.f}}, 5}, .over = 0.0035f, .snout = N_(0.f, 0.004f, 0.010f, 0.012f, 0.006f), .ridge = 1.1f, .sight = 0.5f, .breaths = true},
    }, 3},
    // A soldier's today: a shell with room for its pads, level over the brow, up over the ears where a headset sits, and down behind; and the plate
    // on its brow that night glasses hang on.
    {"combat", {{0.030f, 0.027f, 0.030f, 0.027f}, 2.35f, 0.002f, N_(1.f, 1.f, 1.f, 0.99f, 0.98f, 0.98f), N_(1.f, 1.f, 1.f, 1.f, 1.f, 1.f), N_(1.f, 1.f, 0.99f, 0.97f, 0.95f, 0.95f)}, {
        {.name = "", .mid = N_(26.f, 90.f, 150.f, 186.f, 204.f), .side = {{{64.f, 22.f}, {76.f, 14.f}, {92.f, 11.f}, {112.f, -2.f}, {132.f, -18.f}}, 5}, .flare = {0.f, 0.003f}},
        {.name = "shroud", .mid = N_(55.f, 44.f, 32.f), .side = {{{10.f, 53.f}, {12.f, 44.f}, {9.f, 33.f}}, 3}, .over = 0.004f},
    }, 2},
};
static const HelmKind *kind_of(const char *name) { for (size_t i = 0; i < COUNT(KINDS); i++) if (!strcmp(KINDS[i].name, name)) return &KINDS[i]; return NULL; }
size_t helm_plates(const char *kind, const char *out[4]) { const HelmKind *k = kind_of(kind); for (size_t i = 0; k && i < k->n; i++) out[i] = k->plates[i].name; return k ? k->n : 0; }
bool helm_turns(const char *kind, const char *plate) { const HelmKind *k = kind_of(kind); for (size_t i = 0; k && i < k->n; i++) if (!strcmp(k->plates[i].name, plate) && k->plates[i].pivot) return true; return false; }

/// The way a place round from the front (to the left) and up from level looks, degrees.
static V3 way(float a, float e) { float sa = sinf(rad(a)), ca = cosf(rad(a)), se = sinf(rad(e)), ce = cosf(rad(e)); return v3(sa * ce, -ca * ce, se); }
/// Which four of `n` even places are round `v`, and how far on it is from the second to the third.
static float spots(size_t n, float v, size_t at[4]) {
    float x = withinf(v, 0.f, 1.f) * (float)(n - 1); size_t i = least_of(spot(x), n - 2);
    at[0] = i ? i - 1 : 0; at[1] = i; at[2] = i + 1; at[3] = least_of(i + 2, n - 1);
    return x - (float)i;
}
/// A place along a line of ways, evenly from its first to its last, with no corners.
typedef struct { V3 p[6]; size_t n; } Ways;
static V3 along(const Ways *l, float v) {
    size_t at[4]; float t = spots(l->n, v, at); V3 a = SPOT(l->p, at[0]), b = SPOT(l->p, at[1]), c = SPOT(l->p, at[2]), d = SPOT(l->p, at[3]), o;
    for (int k = 0; k < 3; k++) o.c[k] = b.c[k] + 0.5f * t * (c.c[k] - a.c[k] + t * (2.f * a.c[k] - 5.f * b.c[k] + 4.f * c.c[k] - d.c[k] + t * (3.f * (b.c[k] - c.c[k]) + d.c[k] - a.c[k])));
    return unit(o);
}
/// The same for numbers.
static float read(const Some *l, float v) {
    if (l->n < 2) return l->n ? l->p[0] : 0.f;
    size_t at[4]; float t = spots(l->n, v, at), a = SPOT(l->p, at[0]), b = SPOT(l->p, at[1]), c = SPOT(l->p, at[2]), d = SPOT(l->p, at[3]);
    return withinf(b + 0.5f * t * (c - a + t * (2.f * a - 5.f * b + 4.f * c - d + t * (3.f * (b - c) + d - a))), leastf(b, c), mostf(b, c));
}
static V3 slerp(V3 a, V3 b, float t) {
    float w = acosf(withinf(dot(a, b), -1.f, 1.f));
    if (w < 1e-3f) return unit(lerp(a, b, t));
    float s = sinf(w);
    return unit(add(mul(a, sinf((1.f - t) * w) / s), mul(b, sinf(t * w) / s)));
}
static float ease(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }

/// How far from the middle of the head the form is that way, metres.
static float far_of(const Form *o, const Skull *h, V3 d) {
    float top = h->up + o->pad[0], fore = h->fore + o->pad[1], back = h->back + o->pad[2], side = h->side + o->pad[3], lo = 0.01f, hi = 0.6f;
    for (int i = 0; i < 26; i++) {
        float mid = (lo + hi) / 2.f, w, f, b; V3 p = mul(d, mid);
        if (Z(p) >= 0.f) w = f = b = powf(mostf(1.f - powf(leastf(Z(p) / top, 1.f), o->crown), 0.f), 1.f / mostf(o->crown, 2.f));
        else { float v = leastf(-Z(p) / (h->down * 1.45f), 1.f); w = read(&o->wide, v); f = read(&o->fore, v); b = read(&o->back, v); }
        // Its crown may stand farther back than its middle.
        float y = Y(p) - o->lean * withinf(Z(p) / top, 0.f, 1.f), q = y < 0.f ? y / mostf(fore * f, 1e-5f) : y / mostf(back * b, 1e-5f);
        if (Z(p) < top && sq(X(p) / mostf(side * w, 1e-5f)) + q * q < 1.f) lo = mid; else hi = mid;
    }
    return lo;
}

/// The form as this head may wear it: a crown that leans back or narrows to a point lets a high brow through, and then leans and narrows
/// less, until all the skin above the eyes is `off` inside it.
static Form cleared(const Form *of, const Skull *h, float off) {
    Form o = *of; size_t step = h->skin.n / 4000 + 1;
    for (int again = 0; again < 14; again++) {
        float low = FLT_MAX;
        for (size_t i = 0; i < h->skin.n; i += step) {
            V3 p = sub(h->skin.p[i], h->at); float r = len(p);
            if (Z(p) > r * 0.3f) low = leastf(low, far_of(&o, h, mul(p, 1.f / r)) - r);
        }
        if (low >= off) break;
        o.lean *= 0.8f; o.crown += 0.05f;
    }
    return o;
}

/// All a place of a plate is worked out from.
typedef struct {
    const HelmAsk *a; const Skull *h; const Form *form; const Patch *p;
    float k, over, lift, half, sight; bool over_top, great;
    Ways mid, side, via; Some side_a, side_z;
} Plate;
static V3 place_of(const Plate *o, float s, float v, float over) {
    const Patch *p = o->p; V3 d; float k = o->k;
    // Round it at a level, unless it goes over the crown.
    if (o->via.n) { Ways l = {{along(&o->mid, v), along(&o->via, v), along(&o->side, v)}, 3}; d = along(&l, fabsf(s)); }
    else if (o->over_top) d = slerp(along(&o->mid, v), along(&o->side, v), fabsf(s));
    else { float e = read(&p->mid, v), a = read(&o->side_a, v), z = read(&o->side_z, v); d = way(a * fabsf(s), e + (z - e) * powf(fabsf(s), 1.6f)); }
    d = v3(X(d) * signum(s), Y(d), Z(d));
    float r = far_of(o->form, o->h, d) + over;
    // Forward in the middle, to a ridge.
    float round = fabsf(atan2f(X(d), -Y(d))) / (FPI / 2.f);
    r += read(&p->snout, v) * k * powf(mostf(1.f - round, 0.f), p->ridge > 0.f ? p->ridge : 1.f);
    if (p->comb > 0.f) {
        float x = fabsf(X(d) * r), on = ease((v - 0.07f) / 0.28f) * ease((1.f - v) / 0.3f);
        r += p->comb * k * on * (0.62f * powf(mostf(1.f - sq(x / (0.0062f * k)), 0.f), 0.8f) + 0.38f * sq(mostf(1.f - x / (0.024f * k), 0.f)));
    }
    return mul(d, r);
}
/// Up at the brow and not at the pivots, where it lies on.
static V3 base_of(const Plate *o, float s, float v) { return place_of(o, s, v, o->over + o->lift * (1.f - ease(v * 1.6f)) * (1.f - ease(fabsf(s) * 1.15f))); }
static float far_along(const V3 *l, size_t n) { float o = -0.f; for (size_t i = 1; i < n; i++) o += len(sub(l[i], l[i - 1])); return o; }
#define SLOPE 0.0016f
static SheetPlace shape(const Plate *o, float s, float v, bool plain) {
    const Patch *p = o->p; const HelmAsk *a = o->a; float k = o->k, band = a->border;
    // A border keeps its breadth as the plate narrows.
    V3 q = base_of(o, s, v), d = unit(q), l[5]; float r = len(q) + a->thick;
    for (int i = 0; i <= 4; i++) l[i] = base_of(o, s, (float)i / 4.f);
    float here = far_along(l, 5), edge = leastf(leastf(v * here, (1.f - v) * here), (1.f - fabsf(s)) * o->half);
    if (band > 0.f && !p->pivot && !plain) r -= a->step * (1.f - ease((edge - band) / SLOPE));
    r += p->flare[0] * k * sq(mostf(1.f - v / 0.12f, 0.f)) + p->flare[1] * k * sq(mostf((v - 0.86f) / 0.14f, 0.f));
    if (p->sight > 0.f && !o->great) {
        // What is below the sight stands out over what is above it, with a lip along each.
        float y = (v - p->sight) * here, on = ease((1.f - fabsf(s)) * 2.4f);
        r += on * (0.0045f * k * ease(y / 0.004f + 0.5f) + 0.0022f * k * (expf(-sq((y - 0.0085f) / 0.0032f)) + expf(-sq((y + 0.0085f) / 0.0032f))));
    }
    return (SheetPlace){add(o->h->at, mul(d, r)), v};
}
static SheetPlace worked(const void *of, float s, float v) { return shape(of, s, v, false); }
static SheetPlace bare(const void *of, float s, float v) { return shape(of, s, v, true); }
/// Turned about the line through its pivots.
static V3 opened(V3 p, V3 on, float s, float c) { float y = Y(p) - Y(on), z = Z(p) - Z(on); return v3(X(p), Y(on) + y * c + z * s, Z(on) - y * s + z * c); }

Why helm_make(Mem *m, const HelmAsk *a, const Skull *h, unsigned threads, HelmMade *out) {
    const HelmKind *kind = kind_of(a->kind); const Patch *p = NULL, *under = NULL;
    if (!kind) return solid_why(m, "no kind of helmet named \"%s\": armet, sallet, bascinet, barbute, great, combat", a->kind);
    for (size_t i = 0; i < kind->n; i++) { if (!p && !strcmp(kind->plates[i].name, a->plate)) p = &kind->plates[i]; if (!under && !*kind->plates[i].name) under = &kind->plates[i]; }
    if (!p) return solid_why(m, "a %s has no %s", a->kind, a->plate);
    float k = h->side / 0.078f; const Form fits = cleared(&kind->form, h, 0.003f), *form = &fits;
    Plate o = {.a = a, .h = h, .form = form, .p = p, .k = k, .over = p->over * k, .great = !strcmp(a->kind, "great")};
    for (size_t i = 0; i < p->mid.n; i++) { o.mid.p[i] = way(0.f, p->mid.p[i]); o.over_top |= p->mid.p[i] > 80.f; }
    for (size_t i = 0; i < p->side.n; i++) { o.side.p[i] = way(p->side.p[i][0], p->side.p[i][1]); o.side_a.p[i] = p->side.p[i][0]; o.side_z.p[i] = p->side.p[i][1]; }
    for (size_t i = 0; i < p->via.n; i++) o.via.p[i] = way(p->via.p[i][0], p->via.p[i][1]);
    o.mid.n = p->mid.n; o.via.n = p->via.n; o.side.n = o.side_a.n = o.side_z.n = p->side.n;
    // A visor that opens goes up over the brow: as much farther out as it needs to pass.
    V3 q = {{0.f, 0.f, 0.f}};
    if (p->pivot) {
        V3 d = along(&o.side, 0.5f);
        q = mul(d, far_of(form, h, d));
        // Turned all the way up it has to pass over what it lies on.
        for (int again = 0; again < 6; again++) {
            float low = FLT_MAX;
            for (int i = 0; i <= 8; i++) for (int j = 0; j <= 3; j++) {
                V3 e = place_of(&o, (float)i / 8.f * 0.8f, (float)j / 12.f, p->over * k + o.lift);
                FOR(float, turn, 12.f, 25.f, 38.f, 50.f) {
                    // Up and back: the front (-y) goes up.
                    V3 g = opened(e, q, sinf(rad(turn)), cosf(rad(turn)));
                    float comb = !under ? 0.f : fabsf(X(g)) < 0.008f * k ? under->comb * k : under->comb * k * 0.38f * sq(mostf(1.f - fabsf(X(g)) / (0.024f * k), 0.f));
                    low = leastf(low, len(g) - far_of(form, h, unit(g)) - comb * ease((Z(g) / len(g) - 0.45f) * 4.f));
                }
            }
            if (low >= a->thick + 0.0015f || o.lift > 0.02f * k) break;
            o.lift += withinf(a->thick + 0.002f - low, 0.001f, 0.008f);
        }
    }
    V3 l[25];
    for (int i = 0; i <= 24; i++) l[i] = base_of(&o, (float)i / 24.f, 0.4f);
    float half = far_along(l, 25), band = a->border, sight = p->sight;
    for (int i = 0; i <= 24; i++) l[i] = base_of(&o, 0.15f, (float)i / 24.f);
    float tall = far_along(l, 25);
    o.half = half;
    Floats marks_v = {0}, marks_s = {0};
    if (band > 0.f && !p->pivot) FOR(float, x, band, band + SLOPE * 0.5f, band + SLOPE) { PUSH(m, marks_v, x); PUSH(m, marks_v, tall - x); PUSH(m, marks_s, half - x); }
    if (p->comb > 0.f) FOR(float, x, 0.0012f, 0.0028f, 0.0045f, 0.0062f, 0.0085f, 0.013f, 0.019f) PUSH(m, marks_s, x * k);
    if (p->snout.n) FOR(float, x, 0.003f, 0.008f) PUSH(m, marks_s, x * k);
    if (sight > 0.f && !o.great) FOR(float, x, -0.014f, -0.0105f, -0.0085f, -0.0065f, -0.004f, 0.004f, 0.0065f, 0.0085f, 0.0105f, 0.014f) PUSH(m, marks_v, sight * tall + x);
    // ---- what it sees and breathes through
    SheetHoles holes = {0};
    if (sight > 0.f) {
        float a0 = 0.012f * k / half, a1 = leastf(0.070f * k / half, 0.72f), high = 0.0044f * k / tall;
        SIDES(side) PUSH(m, holes, smith_slot(m, v2(a0 * side + 0.004f * k / half * side, sight), v2(a1 * side, sight), high * tall / half, high, 8));
        // Cells of its own where no lip has given it any, as the breaths have: long thin faces from its ends shine every which way.
        if (o.great) {
            PUSH(m, marks_s, a0 * half + 0.004f * k - high * tall - 0.0014f);
            PUSH(m, marks_s, a1 * half + high * tall + 0.0014f);
            SIDES(side) PUSH(m, marks_v, (sight + high * side) * tall + 0.0014f * side);
        }
    }
    if (p->breaths) {
        float r = 0.0030f * k, from = o.great ? 0.62f : sight + (1.f - sight) * 0.3f; int rows = o.great ? 5 : 4, per = o.great ? 5 : 6;
        SIDES(side) for (int j = 0; j < rows; j++) for (int i = 0; i < per - j % 2; i++) {
            float x = (0.016f + 0.0104f * ((float)i + 0.5f * (float)(j % 2))) * k / half, y = from + (float)j * 0.0096f * k / tall;
            if (y > 1.f - 0.014f * k / tall) continue;
            PUSH(m, holes, smith_round(m, v2(x * side, y), r / half, r / tall, 16));
            // Each has cells of its own, and what is between two stays whole.
            PUSH(m, marks_s, x * half - r - 0.0014f);
            PUSH(m, marks_s, x * half + r + 0.0014f);
            PUSH(m, marks_v, y * tall - r - 0.0014f);
            PUSH(m, marks_v, y * tall + r + 0.0014f);
        }
    }
    Floats v = smith_steps(m, tall, a->fine, marks_v), to = smith_steps(m, half, a->fine, marks_s), s = {0};
    for (size_t i = to.n; i-- > 0;) PUSH(m, s, -to.p[i]);
    for (size_t i = 1; i < to.n; i++) PUSH(m, s, to.p[i]);
    SheetRivets rivets = {0};
    if (p->pivot) SIDES(x) PUSH(m, rivets, (SheetRivet){v2(x * (1.f - 0.011f * k / half), 0.5f), 0.0062f * k, HEAD_ROSE});
    if (a->rivets > 0 && !p->pivot) {
        float inset = band > 0.f ? band * 0.5f : a->roll + 0.004f;
        for (uint32_t i = 0; i < a->rivets; i++) { float x = a->rivets > 1 ? (float)i / (float)(a->rivets - 1) * 2.f - 1.f : 0.f; PUSH(m, rivets, (SheetRivet){v2(x * (1.f - inset * 1.5f / half), 1.f - inset / tall), 0.0028f * k, a->head}); }
    }
    // A skull is worked from behind, its right hand at our left: which way is out is by where the head is.
    V3 e = worked(&o, 0.3f, 0.5f).at, x = worked(&o, 0.32f, 0.5f).at, y = worked(&o, 0.3f, 0.52f).at;
    Sheet sheet = {.surface = {worked, &o}, .across = s, .down = v, .holes = holes, .turn = dot(cross(sub(y, e), sub(x, e)), sub(e, h->at)) < 0.f, .ends = {true, true}, .thick = a->thick, .roll = a->roll, .inner = a->roll,
        .roped = a->roped, .number = 1.f, .mat = a->mat, .trim = a->trim, .edge = a->trim, .rivets = rivets, .shown = !a->few};
    float strip = 0.f; SheetMade made; *out = (HelmMade){0};
    Why why = smith_work(m, &sheet, &strip, &out->rim, threads, &made);
    if (why) return why;
    out->mesh = made.mesh;
    out->outer = made.outer;
    if (a->few) {
        // What is a hair to a plate is a corner to a hole of three millimetres.
        float off = spare_off(half * 2.f, tall) * (p->breaths ? 0.16f : 0.7f), none = 0.f; V3s no_rim = {0}; SheetMade few_;
        Sheet light = spare_of(m, &sheet, (SheetForm){bare, &o}, off, threads);
        why = smith_work(m, &light, &none, &no_rim, threads, &few_);
        if (why) return why;
        out->light = spare_sheet(m, &few_.mesh, off, a->thick, NULL, threads);
        out->has_light = true;
    }
    if (p->pivot) {
        out->ends[0] = add(h->at, q);
        out->ends[1] = add(h->at, v3(-X(q), Y(q), Z(q)));
        if (a->open != 0.f) {
            V3 on = out->ends[0]; float sn = sinf(rad(a->open)), c = cosf(rad(a->open));
            #define OPENED(p_) p_ = opened(p_, on, sn, c)
            for (size_t i = 0; i < out->mesh.at.n; i++) OPENED(out->mesh.at.p[i]);
            if (a->few) {
                for (size_t i = 0; i < out->light.at.n; i++) OPENED(out->light.at.p[i]);
                Layer *w = mesh_layer(&out->light, "normal");
                if (w && w->data.kind == OF_V3) {
                    V3s turned_ = MOVED(n, w->data.v3, v3(X(n), Y(n) * c + Z(n) * sn, Z(n) * c - Y(n) * sn));
                    mesh_set(m, &out->light, "normal", BY_POINT, &(Data){.kind = OF_V3, .v3 = turned_});
                }
            }
            for (size_t i = 0; i < out->outer.n; i++) for (int n = 0; n < 3; n++) OPENED(out->outer.p[i].p[n]);
            for (size_t i = 0; i < out->rim.n; i++) OPENED(out->rim.p[i]);
            #undef OPENED
        }
    } else { out->ends[0] = worked(&o, -1.f, 0.5f).at; out->ends[1] = worked(&o, 1.f, 0.5f).at; }
    out->low = worked(&o, 0.f, 1.f).at;
    return NULL;
}
