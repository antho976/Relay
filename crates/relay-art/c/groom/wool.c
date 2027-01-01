// See wool.h. What grows round the middle of each triangle says its colour and its way; the colours go together in a few kinds, and of each kind there is a picture for
// every closeness that is wanted.
#include "groom/wool.h"
#include "base/sort.h"

enum { KINDS = 16, LEVELS = 2, FEW = 24, MOST_ROOTS = 60000, RIM = 4 };
#define COARSEST 4e-4f                                         /* metres a point of its pictures may be */
#define LIT_ 1.8f                                              /* as crop.c: light goes from hair to hair */
typedef struct { V3 root, tip; float long_, many; } Hue;          // colours as a screen has them: what is alike there looks alike
LIST(Hue, Hues);
typedef struct { const GroomHairs *h; const GroomGround *on; GroomNear near; size_t each; Hues hue; Floats much; V3s way; } Look;

static V3 rooted(V3 c, bool back) { for (int k = 0; k < 3; k++) c.c[k] = back ? sq(c.c[k]) : sqrtf(mostf(c.c[k], 0.f)); return c; }
static void look_some(void *of, size_t from, size_t to) {
    Look *w = of;
    const GroomHairs *h = w->h;
    for (size_t t = from; t < to; t++) {
        const uint32_t *k = SPAN(w->on->on.corners, t * 3, 3);
        const V3 a = AT(w->on->on.at, k[0]), b = AT(w->on->on.at, k[1]), c = AT(w->on->on.at, k[2]), up = cross(sub(b, a), sub(c, a));
        GroomFound few[FEW];
        const size_t n = groom_near_few(&w->near, mul(add(a, add(b, c)), 1.f / 3.f), FEW, NULL, NULL, 0, few);
        Hue hue = {0};
        V3 way = v3(0.f, 0.f, 0.f);
        for (size_t q = 0; q < n; q++) {
            const size_t i = few[q].i;
            const V3 *p = SPAN(h->at, i * h->n, h->n);
            hue.root = add(hue.root, mul(rooted(AT(h->root, i), false), 1.f / (float)n)); hue.tip = add(hue.tip, mul(rooted(AT(h->tip, i), false), 1.f / (float)n));
            hue.long_ += groom_long(p, h->n) / (float)n;
            way = add(way, unit(sub(p[h->n - 1], p[0])));
        }
        way = flat_on(way, unit(up));
        AT(w->way, t) = len(way) > 1e-3f ? unit(way) : unit(sub(b, a));
        AT(w->hue, t) = hue;
        AT(w->much, t) = n && len(up) > 0.f ? AT(w->on->much, t) : 0.f;
    }
}
static float unlike(const Hue *a, const Hue *b) { const V3 r = sub(a->root, b->root), t = sub(a->tip, b->tip); return sqrtf(dot(r, r) + dot(t, t)) + 0.1f * fabsf(logf(mostf(a->long_, 1e-4f) / mostf(b->long_, 1e-4f))); }
/// How far it reaches across its triangle, along its hair and beside that.
static void reach_of(const GroomWool *w, size_t t, V2 at[3], V2 *lo, V2 *size) {
    const uint32_t *k = SPAN(w->on->on.corners, t * 3, 3);
    const V3 a = AT(w->on->on.at, k[0]), d = AT(w->way, t), side = unit(cross(d, cross(sub(AT(w->on->on.at, k[1]), a), sub(AT(w->on->on.at, k[2]), a))));
    *lo = (V2){{FLT_MAX, FLT_MAX}};
    V2 hi = {{-FLT_MAX, -FLT_MAX}};
    for (int q = 0; q < 3; q++) {
        const V3 p = sub(AT(w->on->on.at, k[q]), a);
        at[q] = (V2){{dot(p, side), dot(p, d)}};
        for (int c = 0; c < 2; c++) { lo->c[c] = leastf(lo->c[c], at[q].c[c]); hi.c[c] = mostf(hi.c[c], at[q].c[c]); }
    }
    for (int c = 0; c < 2; c++) size->c[c] = mostf(hi.c[c] - lo->c[c], 1e-6f);
}
static V3 lit(V3 c) { V3 hue = groom_among(c); for (int q = 0; q < 3; q++) hue.c[q] = leastf(hue.c[q] * LIT_ / (1.f + (LIT_ - 1.f) * hue.c[q]), 0.92f); return hue; }
static GroomSheet drawn(Mem *m, const Hue *of, int level, float across, size_t side, uint32_t seed) {
    GroomSheet s = groom_sheet_new(m, side, side);
    const V3 root = rooted(of->root, true), tip = rooted(of->tip, true);
    // Down a gap between long locks little light comes; short hair is open to it.
    const float deep = mix(1.f, 0.85f, ease((of->long_ - 0.02f) / 0.04f)), long_ = withinf(0.45f * of->long_, 0.002f, 0.016f), px = across / (float)side, half = mostf(0.5e-4f / px, 0.5f);
    if (level == LEVELS - 1) groom_sheet_ground(&s, lit(mul(root, 0.7f * deep)), 0.6f);
    static const float COVERS[LEVELS] = {1.1f, 3.f};
    const size_t many = between(place((double)(COVERS[level] * sq(across + long_) / (2.f * half * px * long_))), 1, 60000);
    for (uint32_t i = 0; i < many; i++) {
        const float x = luck_of(seed, i, 1) * (float)side, y = (luck_of(seed, i, 2) * (across + long_) - long_) / px, own = long_ * mix(0.5f, 1.2f, luck_of(seed, i, 3)) / px, lean = 0.7f * chance(seed, i, 4), bend = 0.9f * chance(seed, i, 5), id = luck_of(seed, i, 6), high = (float)i / (float)many;
        const float tone = deep * mix(0.75f, 1.1f, high) * expf(0.45f * chance(seed, i, 7));
        V2 was = {{x, y}};
        for (int j = 1; j <= 5; j++) {
            const float u = (float)j / 5.f;
            const V2 now = {{x + own * (lean * u + bend * sq(u) * 0.5f), y + own * u}};
            const GroomInk ink = {.color = lit(mul(lerp(root, tip, mix(0.1f, 0.85f, u)), tone)), .light = mix(0.55f, 0.9f, high * u), .id = id, .rough = 0.6f};
            groom_sheet_line(&s, was, now, half, mix(1.f, 0.6f, u), &ink);
            was = now;
        }
    }
    groom_sheet_fill(&s);
    return s;
}
static int rising(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
GroomWool groom_wool(Mem *m, const GroomHairs *h, const GroomGround *on, uint32_t seed, unsigned threads) {
    GroomWool out = {.on = on};
    const size_t n = on->on.corners.n / 3;
    if (!n || !h->wide.n) return out;
    Mem own;
    mem_open(&own);
    Look w = {.h = h, .on = on, .each = h->wide.n / MOST_ROOTS + 1};
    double area = 0.;
    for (size_t t = 0; t < n; t++) { const uint32_t *k = SPAN(on->on.corners, t * 3, 3); const V3 a = AT(on->on.at, k[0]); area += (double)len(cross(sub(AT(on->on.at, k[1]), a), sub(AT(on->on.at, k[2]), a))) / 2.; }
    w.near = near_new(mostf(2.f * (float)sqrt(area / (double)(h->wide.n / w.each + 1)), 2e-4f));
    for (size_t i = 0; i < h->wide.n; i += w.each) groom_near_put(&own, &w.near, AT(h->at, i * h->n), (uint32_t)i);
    SIZED(&own, w.hue, n);
    SIZED(&own, w.much, n);
    SIZED(m, out.way, n);
    w.way = out.way;
    share(n, 64, threads, look_some, &w);
    // A kind for each colour that is unlike those before it, and if that makes too many, for each that is more unlike.
    Hues kind = {0};
    Ids to = {0};
    SIZED(&own, to, n);
    for (float far = 0.09f;; far *= 1.4f) {
        kind.n = 0;
        for (size_t t = 0; t < n && kind.n <= KINDS; t++) {
            size_t best = SIZE_MAX;
            float d = far;
            for (size_t k = 0; k < kind.n; k++) { const float x = unlike(&AT(w.hue, t), &AT(kind, k)); if (x < d) { d = x; best = k; } }
            if (best == SIZE_MAX) { best = kind.n; PUSH(&own, kind, AT(w.hue, t)); }
            AT(to, t) = (uint32_t)best;
        }
        if (kind.n <= KINDS) break;
    }
    for (size_t k = 0; k < kind.n; k++) AT(kind, k) = (Hue){0};
    for (size_t t = 0; t < n; t++) { Hue *k = &AT(kind, AT(to, t)); const Hue *x = &AT(w.hue, t); k->root = add(k->root, x->root); k->tip = add(k->tip, x->tip); k->long_ += x->long_; k->many += 1.f; }
    for (size_t k = 0; k < kind.n; k++) { Hue *x = &AT(kind, k); const float by = 1.f / mostf(x->many, 1.f); x->root = mul(x->root, by); x->tip = mul(x->tip, by); x->long_ *= by; }
    Floats far = {0};
    for (size_t t = 0; t < n; t++) { V2 at[3], lo, size; reach_of(&out, t, at, &lo, &size); PUSH(&own, far, mostf(size.c[0], size.c[1])); }
    if (far.n) qsort(far.p, far.n, sizeof(float), rising);
    out.across = 1.25f * AT(far, far.n * 9 / 10);
    // On a large animal with few triangles a picture is stretched until its hairs are cords and its gaps holes in a cloth: then the skin is better.
    const size_t side = kind.n > 6 ? 112 : 176;
    if (out.across > COARSEST * (float)side) { mem_close(&own); return (GroomWool){.on = on}; }
    Ids sheet = {0};
    SIZED(&own, sheet, kind.n * LEVELS);
    FILL(sheet, UINT32_MAX);
    for (size_t t = 0; t < n; t++) {
        // Where the coat runs out it is none: a sheet that ends is seen to, and there skin is to be seen between the hairs.
        const float much = AT(w.much, t) + 0.1f * chance(seed, (uint32_t)t, 90);
        // Under long hair it is shut or none: its gaps are seen there as holes in a cloth.
        const int level = much < 0.7f ? -1 : much < 0.9f && AT(kind, AT(to, t)).long_ < 0.03f ? 0 : 1;
        uint32_t *is = level < 0 ? NULL : &AT(sheet, AT(to, t) * (size_t)LEVELS + (size_t)level);
        if (is && *is == UINT32_MAX) { *is = (uint32_t)out.sheets.n; PUSH(m, out.sheets, drawn(m, &AT(kind, AT(to, t)), level, out.across, side + 2 * RIM, seed + *is * 977 + 5)); }
        PUSH(m, out.wears, is ? *is : UINT32_MAX);
    }
    mem_close(&own);
    return out;
}
void groom_wool_lay(Mem *m, const GroomWool *w, const GroomSpots *spots, size_t sheet, uint32_t seed, GroomWefts *out) {
    for (size_t t = 0; t < w->wears.n; t++) {
        if (AT(w->wears, t) == UINT32_MAX) continue;
        V2 at[3], lo, size;
        reach_of(w, t, at, &lo, &size);
        const float by = 1.f / mostf(w->across, mostf(size.c[0], size.c[1]));
        const uint32_t first = (uint32_t)out->at.n, *k = SPAN(w->on->on.corners, t * 3, 3);
        // Each by itself, and from a place of its own on the picture: by that the ground of a coat is known (door/far.c).
        PUSH(m, out->tris, ((Tri){{first, first + 1, first + 2}}));
        for (int q = 0; q < 3; q++) {
            V2 x;
            for (int c = 0; c < 2; c++) x.c[c] = (at[q].c[c] - lo.c[c]) * by + luck_of(seed, (uint32_t)t, 91 + (uint32_t)c) * (1.f - size.c[c] * by);
            PUSH(m, out->at, AT(w->on->on.at, k[q]));
            PUSH(m, out->n, AT(w->on->up, k[q]));
            PUSH(m, out->uv, spot_uv(&AT(*spots, sheet + AT(w->wears, t)), x.c[0], x.c[1]));
        }
    }
}
