// See wool.h. What grows round the middle of each triangle says its colour and its way; the colours go together in a few kinds, and of each kind there is a shut
// picture, and three that run out: along the hair, across it and against it.
#include "groom/wool.h"
#include "base/sort.h"

enum { KINDS = 16, PICTURES = 4, FEW = 24, MOST_ROOTS = 60000, RIM = 4 };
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
/// The way on its triangle from where it is nothing to where it is shut.
static V3 out_of(const GroomWool *w, size_t t) {
    const uint32_t *k = SPAN(w->on->on.corners, t * 3, 3);
    const V3 a = AT(w->on->on.at, k[0]), b = AT(w->on->on.at, k[1]), c = AT(w->on->on.at, k[2]), up = cross(sub(b, a), sub(c, a));
    V3 way = v3(0.f, 0.f, 0.f);
    const V3 sides[3] = {sub(c, b), sub(a, c), sub(b, a)};
    for (int q = 0; q < 3; q++) way = add(way, mul(cross(up, sides[q]), AT(w->full, t * 3 + (size_t)q)));
    return way;
}
static V3 lit(V3 c) { V3 hue = groom_among(c); for (int q = 0; q < 3; q++) hue.c[q] = leastf(hue.c[q] * LIT_ / (1.f + (LIT_ - 1.f) * hue.c[q]), 0.92f); return hue; }
/// which: 0 shut, hair going down it; 1 to 3 from nothing at its top to shut at its bottom, hair going down it, across it, up it.
static GroomSheet drawn(Mem *m, const Hue *of, int which, float across, size_t side, uint32_t seed) {
    GroomSheet s = groom_sheet_new(m, side, side);
    const V3 root = rooted(of->root, true), tip = rooted(of->tip, true);
    const float long_ = withinf(0.45f * of->long_, 0.003f, 0.016f), px = across / (float)side, half = mostf(0.5e-4f / px, 0.5f);
    const V2 down = {{which == 2 ? 1.f : 0.f, which == 2 ? 0.f : which == 3 ? -1.f : 1.f}}, beside = {{down.c[1], -down.c[0]}};
    // It is the depth of the coat: darker than any hair over it, or it is seen as a cloth with hairs on it.
    const V3 deep = mul(root, 0.55f);
    if (!which) groom_sheet_ground(&s, deep, 0.5f);
    // First broad ones, which are the shut ground where it runs out, then hairs. By themselves they are hairs as well: dark, they would draw a line round the coat.
    for (int turn = which ? 0 : 1; turn < 2; turn++) {
        const float wide = turn ? half : 2.2f * half;
        const size_t many = between(place((double)((turn ? 2.2f : 5.f) * sq(across + 2.f * long_) / (2.f * wide * px * long_))), 1, 60000);
        for (uint32_t q = 0; q < many; q++) {
            const uint32_t i = q * 2 + (uint32_t)turn;
            const float own = long_ * mix(0.5f, 1.2f, luck_of(seed, i, 3)) / px, lean = 0.22f * chance(seed, i, 4), bend = 0.3f * chance(seed, i, 5), id = luck_of(seed, i, 6), high = (float)q / (float)many;
            const float room = (float)side + 2.f * long_ / px;
            V2 was = {{luck_of(seed, i, 1) * room - long_ / px, luck_of(seed, i, 2) * room - long_ / px}};
            const V2 from = was;
            // By where it ends: none reaches into what is to be bare.
            const float f = leastf(was.c[1], was.c[1] + own * down.c[1]) / (float)side;
            // So many lie over one another that few are left out until near the end: by how much is covered, and not by how many there are.
            const float shut = which ? withinf((f - 0.06f) / 0.86f, 0.f, 1.f) : 1.f;
            if (which && luck_of(seed, i, 8) > -logf(1.f - 0.999f * shut) / 7.f) continue;
            const float tone = mix(0.4f, 0.75f, high) * expf(0.3f * chance(seed, i, 7));
            for (int j = 1; j <= 4; j++) {
                const float u = (float)j / 4.f, off = own * (lean * u + bend * sq(u) * 0.5f);
                const V2 now = {{from.c[0] + own * u * down.c[0] + off * beside.c[0], from.c[1] + own * u * down.c[1] + off * beside.c[1]}};
                const GroomInk ink = {.color = turn ? lit(mul(lerp(root, tip, mix(0.1f, 0.7f, u)), tone)) : lerp(lit(mul(lerp(root, tip, 0.3f), 0.6f)), deep, sq(shut)), .light = turn ? mix(0.5f, 0.8f, high * u) : 0.5f, .id = id, .rough = 0.75f};
                groom_sheet_line(&s, was, now, wide, 1.f, &ink);
                was = now;
            }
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
    out.across = 1.6f * AT(far, far.n * 9 / 10);      // the far levels' triangles are larger
    // On a large animal with few triangles a picture is stretched until its hairs are cords and its gaps holes in a cloth: then the skin is better.
    const size_t side = kind.n > 6 ? 128 : 256;
    if (out.across > COARSEST * (float)side) { mem_close(&own); return (GroomWool){.on = on}; }
    // Where it ends, and not by how dense the coat is, it is let run out: what ends shut is an edge.
    Tris worn = {0};
    for (size_t t = 0; t < n; t++) if (AT(w.much, t) >= 0.7f) { const uint32_t *k = SPAN(on->on.corners, t * 3, 3); PUSH(&own, worn, ((Tri){{k[0], k[1], k[2]}})); }
    const Mesh all = mesh_of_tris(&own, on->on.at, worn);
    const EdgeMap e = edges_of(&own, &all, threads);
    Floats in = {0};
    SIZED(&own, in, on->on.at.n);
    FILL(in, 1.f);
    for (size_t i = 0; i < e.ends.n; i++) if (edge_kind(&e, &all, i) == EDGE_OPEN) for (int q = 0; q < 2; q++) AT(in, AT(e.ends, i).v[q]) = 0.f;
    // How far from its end, along its edges, until it is shut.
    for (bool more = true; more;) {
        more = false;
        for (size_t i = 0; i < e.ends.n; i++) {
            const uint32_t *v = AT(e.ends, i).v;
            const float d = len(sub(AT(on->on.at, v[0]), AT(on->on.at, v[1]))) / out.across;
            for (int q = 0; q < 2; q++) if (AT(in, v[1 - q]) + d < AT(in, v[q])) { AT(in, v[q]) = AT(in, v[1 - q]) + d; more = true; }
        }
    }
    Ids sheet = {0};
    SIZED(&own, sheet, kind.n * PICTURES);
    FILL(sheet, UINT32_MAX);
    for (size_t t = 0; t < n; t++) {
        const uint32_t *k = SPAN(on->on.corners, t * 3, 3);
        int which = 0;
        float least_ = 1.f, most = 0.f;
        for (int q = 0; q < 3; q++) { const float x = AT(w.much, t) >= 0.7f ? AT(in, k[q]) : 0.f; least_ = leastf(least_, x); most = mostf(most, x); PUSH(m, out.full, x); }
        if (most > 0.f && least_ < 1.f) { const float c = dot(AT(out.way, t), unit(out_of(&out, t))); which = c > 0.6f ? 1 : c > -0.6f ? 2 : 3; }
        uint32_t *is = !(most > 0.f) ? NULL : &AT(sheet, AT(to, t) * (size_t)PICTURES + (size_t)which);
        if (is && *is == UINT32_MAX) { *is = (uint32_t)out.sheets.n; PUSH(m, out.sheets, drawn(m, &AT(kind, AT(to, t)), which, out.across, side + 2 * RIM, seed + *is * 977 + 5)); }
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
        const bool ends = AT(w->full, t * 3) < 1.f || AT(w->full, t * 3 + 1) < 1.f || AT(w->full, t * 3 + 2) < 1.f;
        V3 side = v3(0.f, 0.f, 0.f);
        float low = FLT_MAX, high = -FLT_MAX;
        if (ends) {
            const V3 out_ = out_of(w, t), a = AT(w->on->on.at, k[0]);
            side = unit(cross(out_, cross(sub(AT(w->on->on.at, k[1]), a), sub(AT(w->on->on.at, k[2]), a))));
            if (dot(side, AT(w->way, t)) < 0.f) side = mul(side, -1.f);
            for (int q = 0; q < 3; q++) { const float s = dot(AT(w->on->on.at, k[q]), side); low = leastf(low, s); high = mostf(high, s); }
        }
        const float wide = mostf(high - low, w->across);
        for (int q = 0; q < 3; q++) {
            V2 x;
            if (ends) x = (V2){{(dot(AT(w->on->on.at, k[q]), side) - low) / wide + luck_of(seed, (uint32_t)t, 91) * (1.f - (high - low) / wide), AT(w->full, t * 3 + (size_t)q)}};
            else for (int c = 0; c < 2; c++) x.c[c] = (at[q].c[c] - lo.c[c]) * by + luck_of(seed, (uint32_t)t, 91 + (uint32_t)c) * (1.f - size.c[c] * by);
            PUSH(m, out->at, AT(w->on->on.at, k[q]));
            PUSH(m, out->n, AT(w->on->up, k[q]));
            PUSH(m, out->uv, spot_uv(&AT(*spots, sheet + AT(w->wears, t)), x.c[0], x.c[1]));
        }
    }
}
