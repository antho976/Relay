// See weft.h. Some hairs are chosen as the middles of cards, far apart where hair is long; every other goes with one beside it. A card is as large as
// its hairs reach. Of all cards some dozens are drawn, each from the hairs of the one most like the rest of its kind, and every card wears one of those.
#include "groom/weft.h"
#include "groom/strip.h"
#include "mesh/bvh.h"

enum { TILES = 72, WHATS = 9, MOST_SIDE = 2048, ROWS_ = 3, ACROSS_ = 2, FROM = 2, MIDST = 14, BETWEEN = 3, RIM = 6, PLAIN = 12 };           // RIM: pixels round each card's part of the picture in its own colour, for the smaller copies of it
#define LIT_ 1.8f                                              /* light goes from hair to hair, and less of it from card to card */
#define LAYERS_ 0.36f                                           /* cards of short hair stand so far apart, of how far it reaches: some ten lie over each place then */
/// How far a card stands from the next: long hair is seen as locks, and a card as wide as it is long as a scale.
static float asks(float reach) { return LAYERS_ * (leastf(reach, 0.025f) + 0.16f * mostf(reach - 0.025f, 0.f)); }
/// What a card is of. at, up, way: the middle of its roots, out of the skin there, and where its hairs go; reach: how far they get.
typedef struct { V3 at, up, way, side; float reach, what[WHATS]; uint32_t first, n, tile; } Card;
LIST(Card, Cards);
/// A picture: the few cards it is drawn from, one over the other, and the colours it is to have in the mean; the box its hairs fill in the frame of its card, and how high they lie over the skin from its root end to the other.
typedef struct { uint32_t card[FROM]; size_t from; V3 root, tip; float lo[2], hi[2], high[ROWS_ + 1], reach, px; } Tile;
LIST(Tile, Tiles);
typedef struct { const GroomHairs *h; const Bvh *skin; const V3s *face; uint32_t seed; V3s way; Floats reach; GroomNear near; Cards cards; Ids to, own; Tiles tiles; GroomSheets sheets; } Work;

static void look_some(void *of, size_t from, size_t to) {
    Work *w = of;
    const size_t k = w->h->n;
    for (size_t i = from; i < to; i++) {
        const V3 *p = SPAN(w->h->at, i * k, k);
        V3 sum = v3(0.f, 0.f, 0.f);
        float far = 0.f;
        for (size_t j = 1; j < k; j++) { const V3 d = sub(p[j], p[0]); sum = add(sum, d); far = mostf(far, len(d)); }
        AT(w->way, i) = mul(sum, 1.f / (float)(k - 1));
        AT(w->reach, i) = mostf(far, 1e-5f);
    }
}
static float hues_far(V3 a, V3 b) { float s = 0.f; for (int c = 0; c < 3; c++) s += sq(sqrtf(mostf(a.c[c], 0.f)) - sqrtf(mostf(b.c[c], 0.f))); return sqrtf(s); }
typedef struct { const Work *w; V3 up; } Facing;
static bool faces(const void *of, uint32_t i, uint32_t with) { (void)with; const Facing *f = of; return dot(AT(f->w->cards, i).up, f->up) > 0.35f; }
static void join_some(void *of, size_t from, size_t to) {
    Work *w = of;
    const GroomHairs *h = w->h;
    for (size_t i = from; i < to; i++) {
        const V3 root = AT(h->at, i * h->n), up = AT(h->up, i);
        GroomFound few[4];
        const Facing f = {w, up};
        size_t n = groom_near_few(&w->near, root, 4, faces, &f, 0, few);
        if (!n) n = groom_near_few(&w->near, root, 1, NULL, NULL, 0, few);
        if (!n) { AT(w->to, i) = UINT32_MAX; continue; }
        float best = FLT_MAX;
        for (size_t c = 0; c < n; c++) {
            // One beside it of its own colour rather than the nearest: what is spotted stays so.
            const uint32_t mid = AT(w->own, few[c].i);
            const float d = (few[c].d + 0.1f * AT(w->reach, mid)) * (1.f + 3.f * hues_far(AT(h->tip, i), AT(h->tip, mid)));
            if (d < best) { best = d; AT(w->to, i) = few[c].i; }
        }
    }
}
/// Cards at hairs none of which are nearer to each other than `wider` times what they ask.
static void middles(Mem *own, Work *w, float wider, float cell) {
    const size_t n = w->h->wide.n;
    w->near = near_new(cell);
    w->cards.n = w->own.n = 0;
    size_t stride = (size_t)((double)n * 0.6180339887) | 1;
    for (;; stride += 2) { size_t a = n, b = stride; while (b) { const size_t c = a % b; a = b; b = c; } if (a == 1) break; }
    for (size_t t = 0, i = 0; t < n; t++, i = (i + stride) % n) {
        const V3 root = AT(w->h->at, i * w->h->n), up = AT(w->h->up, i);
        const float apart = wider * asks(AT(w->reach, i));
        const Facing f = {w, up};
        GroomFound one[1];
        if (groom_near_any(&w->near, root, apart) && groom_near_few(&w->near, root, 1, faces, &f, 0, one) && one[0].d < apart) continue;
        groom_near_put(own, &w->near, root, (uint32_t)w->cards.n);
        PUSH(own, w->cards, ((Card){.at = root, .up = up}));
        PUSH(own, w->own, (uint32_t)i);
    }
}
static bool large(float reach) { return reach > 0.007f; }
static size_t takes(float reach) { return large(reach) ? 2 * ROWS_ * ACROSS_ : 4; }

/// Its triangles, and which way each looks. One without a size looks nowhere, and nothing grows on it.
static Tri3s grows_on(Mem *own, const Mesh *skin, V3s *face) {
    const Tri3s all = mesh_tri3s(own, skin->at, skin->corners);
    Tri3s o = {0};
    for (size_t i = 0; i < all.n; i++) {
        const Tri3 t = AT(all, i);
        const V3 a = sub(t.p[1], t.p[0]), b = sub(t.p[2], t.p[0]), way = cross(a, b);
        if (len(way) > 1e-5f * (dot(a, a) + dot(b, b))) { PUSH(own, o, t); PUSH(own, *face, unit(way)); }
    }
    return o;
}

// ---- which cards are alike
typedef struct { const Work *w; Floats *to; } Beside;
static void beside_some(void *of, size_t from, size_t to) {
    const Beside *b = of;
    for (size_t i = from; i < to; i++) {
        GroomFound few[6];
        const Card *c = &AT(b->w->cards, i);
        const Facing f = {b->w, c->up};
        const size_t n = groom_near_few(&b->w->near, c->at, 6, faces, &f, 0, few);
        for (size_t q = 0; q < 6; q++) {
            float sum = 2.f * c->what[q], all = 2.f;
            for (size_t k = 0; k < n; k++) {
                // Not over the edge of a spot.
                const Card *x = &AT(b->w->cards, few[k].i);
                const float far = sq(x->what[3] - c->what[3]) + sq(x->what[4] - c->what[4]) + sq(x->what[5] - c->what[5]), by = far < 0.05f ? 1.f : 0.f;
                sum += by * x->what[q];
                all += by;
            }
            AT(*b->to, i * 6 + q) = sum / all;
        }
    }
}
static float unlike(const float *a, const float *b) { float s = 0.f; for (int k = 0; k < WHATS; k++) s += sq(a[k] - b[k]); return s; }
typedef struct { const Cards *all; const float (*mid)[WHATS]; size_t tiles; Ids *to; } Alike;
static void alike_some(void *of, size_t from, size_t to) {
    const Alike *a = of;
    for (size_t i = from; i < to; i++) {
        size_t best = 0;
        float d = FLT_MAX;
        for (size_t t = 0; t < a->tiles; t++) { const float x = unlike(AT(*a->all, i).what, a->mid[t]); if (x < d) { d = x; best = t; } }
        AT(*a->to, i) = (uint32_t)best;
    }
}
static void kinds(Mem *own, Work *w, unsigned threads) {
    float mid[TILES][WHATS];
    size_t tiles = least_of(TILES, w->cards.n);
    Ids to = {0};
    SIZED(own, to, w->cards.n);
    for (size_t t = 0; t < tiles; t++) memcpy(mid[t], AT(w->cards, t * w->cards.n / tiles).what, sizeof mid[t]);
    for (int turn = 0; turn < 12; turn++) {
        share(w->cards.n, 256, threads, alike_some, &(Alike){&w->cards, mid, tiles, &to});
        double sum[TILES][WHATS + 1] = {{0.}};
        for (size_t i = 0; i < w->cards.n; i++) { double *s = SPOT(sum, AT(to, i)); for (int k = 0; k < WHATS; k++) s[k] += (double)AT(w->cards, i).what[k]; s[WHATS] += 1.; }
        for (size_t t = 0; t < tiles; t++) if (sum[t][WHATS] > 0.) for (int k = 0; k < WHATS; k++) mid[t][k] = (float)(sum[t][k] / sum[t][WHATS]);
    }
    // Each is drawn from the few cards in its midst.
    for (size_t t = 0; t < tiles; t++) {
        uint32_t few[MIDST];
        float d[MIDST];
        size_t n = 0;
        for (uint32_t i = 0; i < w->cards.n; i++) if (AT(to, i) == t) {
            const float x = unlike(AT(w->cards, i).what, mid[t]);
            size_t at = n;
            while (at && x < d[at - 1]) at--;
            if (at >= MIDST) continue;
            if (n < MIDST) n++;
            for (size_t q = n - 1; q > at; q--) { d[q] = d[q - 1]; few[q] = few[q - 1]; }
            SPOT(d, at) = x;
            SPOT(few, at) = i;
        }
        if (!n) continue;
        // Of those the ones with most hairs. Rings one over the other are none any more: those are of one card each.
        Tile b = {.from = least_of(n, mid[t][7] > 0.30f * 1.7f ? 1 : FROM)};
        for (size_t f = 0; f < b.from; f++) {
            size_t best = f;
            for (size_t q = f + 1; q < n; q++) if (AT(w->cards, few[q]).n > AT(w->cards, few[best]).n) best = q;
            b.card[f] = few[best];
            few[best] = few[f];
        }
        for (size_t i = 0; i < w->cards.n; i++) if (AT(to, i) == t) AT(w->cards, i).tile = (uint32_t)w->tiles.n;
        for (int c = 0; c < 3; c++) { b.root.c[c] = sq(mid[t][c]); b.tip.c[c] = sq(mid[t][c + 3] / 1.6f); }
        b.reach = AT(w->cards, b.card[0]).reach;
        PUSH(own, w->tiles, b);
    }
}

// ---- the picture of one
/// A place in the frame of a card: across, along, and out of it.
static V3 in_card(const Card *c, V3 p) { const V3 d = sub(p, c->at); return v3(dot(d, c->side), dot(d, c->way), dot(d, cross(c->side, c->way))); }
typedef struct { float by; uint32_t i; } Turn;
LIST(Turn, Turns);
static int in_turn(const void *a, const void *b) { const Turn *x = a, *y = b; return x->by < y->by ? -1 : x->by > y->by ? 1 : x->i < y->i ? -1 : x->i > y->i; }
static float at_share(Floats *x, double share_) { return x->n ? AT(*x, least_of(place((double)x->n * share_), x->n - 1)) : 0.f; }
static int rising(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
/// The hairs of a picture, each point in the frame of it; `which` they are.
static V3s framed(Mem *m, const Work *w, const Tile *b, Ids *which) {
    V3s all = {0};
    const size_t k = w->h->n;
    for (size_t f = 0; f < b->from; f++) {
        const Card *c = &AT(w->cards, SPOT(b->card, f));
        const float by = b->reach / c->reach;
        for (uint32_t i = 0; i < c->n; i++) {
            const uint32_t hair = AT(w->own, c->first + i);
            PUSH(m, *which, hair);
            for (size_t j = 0; j < k; j++) PUSH(m, all, mul(in_card(c, AT(w->h->at, (size_t)hair * k + j)), by));
        }
    }
    return all;
}
static void box_some(void *of, size_t from, size_t to) {
    Work *w = of;
    for (size_t t = from; t < to; t++) {
        Mem own;
        mem_open(&own);
        Tile *b = &AT(w->tiles, t);
        Ids which = {0};
        const V3s at = framed(&own, w, b, &which);
        Floats all[2] = {{0}}, high[ROWS_ + 1] = {{0}};
        for (size_t i = 0; i < at.n; i++) for (int q = 0; q < 2; q++) PUSH(&own, all[q], AT(at, i).c[q]);
        for (int q = 0; q < 2; q++) {
            qsort(all[q].p, all[q].n, sizeof(float), rising);
            b->lo[q] = at_share(&all[q], 0.02) - 0.03f * b->reach;
            b->hi[q] = at_share(&all[q], 0.98) + 0.03f * b->reach;
        }
        for (size_t i = 0; i < at.n; i++) {
            const float y = (AT(at, i).c[1] - b->lo[1]) / (b->hi[1] - b->lo[1]) * (float)ROWS_;
            PUSH(&own, SPOT(high, between(place((double)(y + 0.5f)), 0, ROWS_)), AT(at, i).c[2]);
        }
        for (size_t r = 0; r <= ROWS_; r++) { qsort(high[r].p, high[r].n, sizeof(float), rising); b->high[r] = mostf(at_share(&high[r], 0.62), 0.f); }
        b->high[0] *= 0.4f;
        mem_close(&own);
    }
}
static void draw_some(void *of, size_t from, size_t to) {
    Work *w = of;
    const GroomHairs *h = w->h;
    const size_t k = h->n;
    for (size_t t = from; t < to; t++) {
        Mem own;
        mem_open(&own);
        const Tile *b = &AT(w->tiles, t);
        GroomSheet *s = &AT(w->sheets, t);
        Ids which = {0};
        const V3s at = framed(&own, w, b, &which);
        Turns order = {0};
        V3 root = v3(0.f, 0.f, 0.f), tip = root;
        for (uint32_t i = 0; i < which.n; i++) {
            const uint32_t hair = AT(which, i);
            root = add(root, mul(AT(h->root, hair), 1.f / (float)which.n));
            tip = add(tip, mul(AT(h->tip, hair), 1.f / (float)which.n));
            // One that leaves the picture would be cut off straight.
            bool in = true;
            for (size_t j = 0; j < k; j++) for (int q = 0; q < 2; q++) { const float x = AT(at, i * k + j).c[q]; in &= x >= b->lo[q] && x <= b->hi[q]; }
            if (in) PUSH(&own, order, ((Turn){AT(at, i * k + k / 2).c[2], i}));
        }
        if (order.n) qsort(order.p, order.n, sizeof *order.p, in_turn);
        // As its kind is in the mean: of one lock alone it would stand out wherever it is worn.
        V3 more[2];
        for (int c = 0; c < 3; c++) { more[0].c[c] = b->root.c[c] / mostf(root.c[c], 1e-4f); more[1].c[c] = b->tip.c[c] / mostf(tip.c[c], 1e-4f); }
        // Drawn so wide that they hide some three quarters of it: more is a flake of paper, less is wire.
        float hides = 0.f;
        for (size_t o = 0; o < order.n; o++) { const uint32_t i = AT(order, o).i; hides += groom_long(SPAN(at, i * k, k), k) * 0.8f * AT(h->wide, AT(which, i)); }
        const float fat = 0.5f * withinf(0.75f * (b->hi[0] - b->lo[0]) * (b->hi[1] - b->lo[1]) / mostf(hides, 1e-12f), 0.6f, 1.35f);
        for (size_t o = 0; o < order.n; o++) {
            const uint32_t i = AT(order, o).i, hair = AT(which, i);
            const V3 *line = SPAN(at, i * k, k);
            const float up = ((float)o + 0.5f) / (float)order.n, half = fat * AT(h->wide, hair) * b->px;
            V3 ends[2] = {AT(h->root, hair), AT(h->tip, hair)};
            for (int c = 0; c < 3; c++) for (int e = 0; e < 2; e++) ends[e].c[c] *= more[e].c[c];
            // Long hair begins one here, one there: a row of roots is an edge.
            const float begins = 0.35f * ease((b->reach - 0.02f) / 0.05f) * luck_of(w->seed, hair, 11);
            const size_t steps = (k - 1) * BETWEEN;
            V2 was = {{0.f, 0.f}};
            for (size_t j = 0; j <= steps; j++) {
                const float v = (float)j / (float)steps, u = v - 0.5f / (float)steps;
                const V3 p = line_curve(line, k, 1.f, v);
                const V2 now = {{(p.c[0] - b->lo[0]) * b->px + (float)RIM, (p.c[1] - b->lo[1]) * b->px + (float)RIM}};
                if (j && u >= begins) {
                    // What lies under others gets less light.
                    const float light = mix(0.88f, 1.f, sqrtf(up));
                    V3 hue = mul(groom_among(lerp(ends[0], ends[1], u)), mix(0.90f, 1.08f, up));
                    for (int c = 0; c < 3; c++) hue.c[c] = hue.c[c] * LIT_ / (1.f + (LIT_ - 1.f) * hue.c[c]);
                    const GroomInk ink = {.color = lower(hue, v3(0.92f, 0.92f, 0.92f)), .light = light, .id = luck_of(w->seed, hair, 9), .rough = 0.45f, .tilt = tilt_of(luck_of(w->seed, hair, 9), u, 1.f, 0.8f)};
                    // Thinner than a pixel it would be gone from a little farther.
                    groom_sheet_line(s, was, now, mostf(half * (1.f - 0.75f * ease((u - 0.55f) / 0.45f)), 0.40f), 1.f, &ink);
                }
                was = now;
            }
        }
        mem_close(&own);
    }
}

// ---- the cards on the skin
static float inset(float x, size_t n) { return ((float)RIM + x * (float)(n - 2 * RIM)) / (float)n; }
static void lay(Mem *m, const Work *w, const GroomSpots *spots, size_t tris, GroomWefts *out) {
    // A card has the form of its kind and not that of its own hairs: where those lie on the ground it would go through it.
    float lowest = FLT_MAX;
    for (size_t i = 0; i < w->h->at.n; i++) lowest = leastf(lowest, AT(w->h->at, i).c[2]);
    for (size_t i = 0; i < w->cards.n && out->tris.n + 4 <= tris; i++) {
        const Card *c = &AT(w->cards, i);
        const Tile *b = &AT(w->tiles, c->tile);
        const GroomSpot *spot = &AT(*spots, c->tile);
        const uint32_t id = AT(w->to, i), first = (uint32_t)out->at.n;
        const float size = withinf(c->reach / b->reach, 0.7f, 1.4f), lifts = mix(0.72f, 1.05f, luck_of(w->seed, id, 1)), tilt = 0.06f * luck_of(w->seed, id, 2), flip = luck_of(w->seed, id, 3) < 0.5f ? -1.f : 1.f;
        const bool bends = large(c->reach) && out->tris.n + takes(c->reach) + 4 * (w->cards.n - i - 1) <= tris;
        const size_t nx = bends ? ACROSS_ : 1, ny = bends ? ROWS_ : 2;
        const V3 flat = unit(flat_on(c->way, c->up)), out_ = cross(c->side, c->way);
        const float rises = dot(c->way, c->up);
        V3 ways[(ROWS_ + 1) * (ACROSS_ + 1)];
        V2 uv[(ROWS_ + 1) * (ACROSS_ + 1)];
        for (size_t y = 0; y <= ny; y++) for (size_t x = 0; x <= nx; x++) {
            const float u = (float)x / (float)nx, v = (float)y / (float)ny, across = size * flip * mix(b->lo[0], b->hi[0], u), along = size * mix(b->lo[1], b->hi[1], v);
            const Along r = along_of(v, ROWS_ + 1);
            float high = size * lifts * mix(b->high[r.k], b->high[r.k + 1], r.t) + tilt * mostf(along, 0.f);
            // Bent over the skin as that is under it.
            const V3 foot = add(c->at, add(mul(c->side, across), mul(flat, along * dot(c->way, flat))));
            Near n;
            V3 ground = c->up, on = foot;
            if (bvh_nearest(w->skin, foot, c->reach * 2.f, &n)) {
                const V3 face = AT(*w->face, n.tri);
                if (dot(face, c->up) > 0.1f) { on = n.at; ground = unit(add(face, mul(c->up, 0.35f))); }
            }
            V3 q = add(on, add(mul(c->up, mostf(along, 0.f) * rises), mul(rises > 0.05f ? out_ : ground, high)));
            const float in = dot(sub(q, on), ground), least_ = y ? 0.0003f : -0.0004f;
            if (in < least_) q = add(q, mul(ground, least_ - in));
            q.c[2] = mostf(q.c[2], lowest);
            PUSH(m, out->at, q);
            SPOT(ways, y * (nx + 1) + x) = unit(add(ground, mul(c->side, 0.30f * flip * (2.f * u - 1.f))));
            SPOT(uv, y * (nx + 1) + x) = spot_uv(spot, inset(u, spot->wide), inset(v, spot->high));
        }
        const size_t begins = out->tris.n;
        V3 looks[(ROWS_ + 1) * (ACROSS_ + 1)];
        for (size_t k = 0; k < (nx + 1) * (ny + 1); k++) SPOT(looks, k) = v3(0.f, 0.f, 0.f);
        for (size_t y = 0; y < ny; y++) for (size_t x = 0; x < nx; x++) for (int t = 0; t < 2; t++) {
            const uint32_t a = (uint32_t)(y * (nx + 1) + x), right = a + 1, over_ = a + (uint32_t)nx + 1;
            uint32_t k[3] = {t ? right : a, t ? over_ + 1 : right, over_};
            const V3 p = AT(out->at, first + k[0]);
            V3 n = cross(sub(AT(out->at, first + k[1]), p), sub(AT(out->at, first + k[2]), p));
            // By the way out of the card and not of the skin: across one that stands that has no side, and its triangles would look one here, one there.
            if (dot(n, out_) < 0.f) { const uint32_t was = k[1]; k[1] = k[2]; k[2] = was; n = mul(n, -1.f); }
            PUSH(m, out->tris, ((Tri){{first + k[0], first + k[1], first + k[2]}}));
            for (int q = 0; q < 3; q++) SPOT(looks, k[q]) = add(SPOT(looks, k[q]), n);
        }
        // One that lies is lit as the skin under it. One that stands is seen from behind as well, where every viewer turns its way round, and the skin's would look into
        // the body then, a black card among light ones: it is lit by its own face, as far as it stands.
        for (size_t k = 0; k < (nx + 1) * (ny + 1); k++) {
            if (!(len(SPOT(looks, k)) > 0.f)) continue;
            const V3 own = unit(SPOT(looks, k));
            const float stands = acosf(withinf(dot(own, SPOT(ways, k)), -1.f, 1.f)) * 57.29578f;
            SPOT(ways, k) = unit(lerp(SPOT(ways, k), own, 0.85f * ease((stands - 15.f) / 45.f)));
        }
        for (size_t t = begins; t < out->tris.n; t++) for (int q = 0; q < 3; q++) { const uint32_t k = AT(out->tris, t).v[q] - first; PUSH(m, out->n, SPOT(ways, k)); PUSH(m, out->uv, SPOT(uv, k)); }
    }
}

/// Where hair ends: the cards near by are all to one side. Bare skin is beside it, and a piece of plain colour lies there open to the eye, like a scrap of paper.
static bool at_edge(const Work *w, V3 p, const Facing *f) {
    enum { FEW = 10 };
    GroomFound few[FEW];
    const size_t n = groom_near_few(&w->near, p, FEW, faces, f, 0, few);
    V3 to = v3(0.f, 0.f, 0.f);
    float far = 0.f;
    for (size_t i = 0; i < n; i++) { to = add(to, sub(AT(w->cards, few[i].i).at, p)); far += few[i].d; }
    return n < FEW || len(to) > 0.55f * far;
}
/// Whether cards lie thick over a piece of it: how many one meets on the way out from six places on it, four at the most from each. Where few do it would be seen
/// itself, as a sheet: of what lies under a dense coat nine tenths have 14 and more, under the open hair of an ear a sixth.
static bool is_covered(const Bvh *cards, const V3 *x, V3 way, float far) {
    int over_ = 0;
    for (int q = 0; q < 6; q++) {
        const V3 a = x[q % 3], b = x[(q + 1) % 3], c = x[(q + 2) % 3], p = q < 3 ? add(mul(a, 0.8f), mul(add(b, c), 0.1f)) : add(mul(a, 0.1f), mul(add(b, c), 0.45f));
        Hit h;
        bool is = bvh_ray(cards, p, way, far, &h);
        for (int k = 0; k < 4 && is; k++) {
            over_++;
            const float past = h.t;
            is = bvh_next(cards, p, way, past, far, &h);
        }
    }
    return over_ >= 14;
}
/// Short hair over all of the skin that has some, under the cards: `under` a little off it, in the plain colour of the hair there. What is seen between the
/// cards is hair then. plain: where on the picture each tile's colour lies.
static void line_under(Mem *m, Mem *own, const Work *w, const Mesh *under, const GroomSpots *plain, float apart, unsigned threads, GroomWefts *out) {
    const size_t n = under->at.n, t = under->corners.n / 3;
    Tri3s lie = {0};
    for (size_t i = 0; i < out->tris.n; i++) { const uint32_t *k = AT(out->tris, i).v; PUSH(own, lie, ((Tri3){{AT(out->at, k[0]), AT(out->at, k[1]), AT(out->at, k[2])}})); }
    const Bvh cards = bvh_on(own, lie, threads);
    V3s up = {0};
    Ids of = {0};
    SIZED(own, up, n);
    FILL(up, v3(0.f, 0.f, 0.f));
    for (size_t i = 0; i < t * 3; i += 3) {
        const uint32_t *k = SPAN(under->corners, i, 3);
        const V3 x = cross(sub(AT(under->at, k[1]), AT(under->at, k[0])), sub(AT(under->at, k[2]), AT(under->at, k[0])));
        for (int q = 0; q < 3; q++) AT(up, k[q]) = add(AT(up, k[q]), x);
    }
    // How far the skin stands out over the few triangles, at their middles: by that much they are to be higher.
    Floats sinks = {0};
    SIZED(own, sinks, n);
    FILL(sinks, 0.f);
    for (size_t i = 0; i < t * 3; i += 3) {
        const uint32_t *k = SPAN(under->corners, i, 3);
        const V3 p = mul(add(AT(under->at, k[0]), add(AT(under->at, k[1]), AT(under->at, k[2]))), 1.f / 3.f);
        Near on;
        const float in = bvh_nearest(w->skin, p, FLT_MAX, &on) ? dot(sub(on.at, p), AT(*w->face, on.tri)) : 0.f;
        for (int q = 0; q < 3; q++) AT(sinks, k[q]) = mostf(AT(sinks, k[q]), in);
    }
    V3s lies = {0};
    for (size_t i = 0; i < n; i++) {
        const V3 p = AT(under->at, i), way = AT(up, i) = unit(AT(up, i));
        const Facing f = {w, way};
        GroomFound one[1];
        const bool is = groom_near_few(&w->near, p, 1, faces, &f, 0, one) && one[0].d < 1.2f * apart * asks(AT(w->cards, one[0].i).reach);
        PUSH(own, of, is && !at_edge(w, p, &f) ? one[0].i : UINT32_MAX);
        PUSH(own, lies, is ? add(p, mul(way, leastf(0.08f * AT(w->cards, one[0].i).reach, 0.002f) + leastf(AT(sinks, i), 0.12f * AT(w->cards, one[0].i).reach))) : p);
    }
    for (size_t i = 0; i < t * 3; i += 3) {
        const uint32_t *k = SPAN(under->corners, i, 3);
        if (AT(of, k[0]) == UINT32_MAX || AT(of, k[1]) == UINT32_MAX || AT(of, k[2]) == UINT32_MAX) continue;
        const Card *c[3] = {&AT(w->cards, AT(of, k[0])), &AT(w->cards, AT(of, k[1])), &AT(w->cards, AT(of, k[2]))};
        // Of few triangles the skin is not where it was, and hair of another colour is near: what would lie over the hair, under the skin or as a spot in it is left out.
        bool is = true;
        for (int q = 0; q < 3; q++) is &= hues_far(AT(w->tiles, c[q]->tile).tip, AT(w->tiles, c[(q + 1) % 3]->tile).tip) < 0.12f;
        const V3 x[3] = {AT(lies, k[0]), AT(lies, k[1]), AT(lies, k[2])};
        for (int q = 0; q < 4 && is; q++) {
            const V3 p = q == 3 ? mul(add(x[0], add(x[1], x[2])), 1.f / 3.f) : mul(add(x[q], x[(q + 1) % 3]), 0.5f);
            Near on;
            is = bvh_nearest(w->skin, p, FLT_MAX, &on);
            const float high = is ? dot(sub(p, on.at), AT(*w->face, on.tri)) : 0.f;
            is &= high > 0.f && high < leastf(0.2f * c[q % 3]->reach, 0.004f);
        }
        if (!is || !is_covered(&cards, x, unit(add(AT(up, k[0]), add(AT(up, k[1]), AT(up, k[2])))), 2.f * c[0]->reach)) continue;
        const GroomSpot *spot = &AT(*plain, c[0]->tile);
        // Each by itself, as a card is: what makes a coat sparser for afar takes whole ones away.
        const uint32_t first = (uint32_t)out->at.n;
        PUSH(m, out->tris, ((Tri){{first, first + 1, first + 2}}));
        // Each has a place of its own there: by that the ground of a coat is known (door/far.c).
        const float x0 = 0.25f + 0.3f * luck_of(w->seed, (uint32_t)i, 41), y0 = 0.25f + 0.3f * luck_of(w->seed, (uint32_t)i, 42);
        for (int q = 0; q < 3; q++) { PUSH(m, out->at, x[q]); PUSH(m, out->n, AT(up, k[q])); PUSH(m, out->uv, spot_uv(spot, x0 + (q == 1 ? 0.2f : 0.f), y0 + (q == 2 ? 0.2f : 0.f))); }
    }
}
GroomWefts groom_weft(Mem *m, const GroomHairs *h, const Mesh *skin, const GroomWeftWith *with) {
    GroomWefts out = {0};
    const size_t n = h->wide.n, k = h->n;
    if (!n || k < 2) return out;
    Mem own;
    mem_open(&own);
    V3s face = {0};
    const Bvh tree = bvh_on(&own, grows_on(&own, skin, &face), with->threads);
    Work w = {.h = h, .skin = &tree, .face = &face, .seed = with->seed};
    SIZED(&own, w.way, n);
    SIZED(&own, w.reach, n);
    share(n, 1024, with->threads, look_some, &w);
    double far = 0.;
    for (size_t i = 0; i < n; i++) far += (double)AT(w.reach, i) / (double)n;
    // As close as its hair asks, or as its triangles let it.
    float wider = 1.f;
    const Mesh *under = with->under && with->under->corners.n <= with->tris ? with->under : NULL;
    const size_t most_ = with->tris - (under ? under->corners.n / 3 : 0), room = most_ * 9 / 10;
    for (int turn = 0; turn < 12; turn++) {
        middles(&own, &w, wider, mostf(wider * asks((float)far), 1e-4f));
        size_t all = 0;
        for (size_t i = 0; i < w.cards.n; i++) all += takes(AT(w.reach, AT(w.own, i)));
        if (!turn && all > with->tris) out.asks = all;
        if (all <= room) break;
        wider *= 1.05f * sqrtf((float)all / (float)room);
    }
    SIZED(&own, w.to, n);
    share(n, 512, with->threads, join_some, &w);
    // The hairs of each card one after another, and what they are like together.
    const Ids mids = w.own;
    w.own = (Ids){0};
    SIZED(&own, w.own, n);
    for (size_t i = 0; i < n; i++) if (AT(w.to, i) != UINT32_MAX) AT(w.cards, AT(w.to, i)).n++;
    uint32_t at = 0;
    for (size_t i = 0; i < w.cards.n; i++) { Card *c = &AT(w.cards, i); c->first = at; at += c->n; c->n = 0; }
    for (uint32_t i = 0; i < n; i++) if (AT(w.to, i) != UINT32_MAX) { Card *c = &AT(w.cards, AT(w.to, i)); AT(w.own, c->first + c->n++) = i; }
    for (size_t i = 0; i < w.cards.n; i++) {
        Card *c = &AT(w.cards, i);
        if (!c->n) continue;
        V3 mid = v3(0.f, 0.f, 0.f), up = mid, way = mid, root = mid, tip = mid;
        float reach = 0.f, along = 0.f;
        for (uint32_t j = 0; j < c->n; j++) {
            const uint32_t x = AT(w.own, c->first + j);
            mid = add(mid, AT(h->at, (size_t)x * k)); up = add(up, AT(h->up, x)); way = add(way, AT(w.way, x));
            root = add(root, AT(h->root, x)); tip = add(tip, AT(h->tip, x));
            reach += AT(w.reach, x);
            along += groom_long(SPAN(h->at, (size_t)x * k, k), k);
        }
        const float by = 1.f / (float)c->n;
        c->at = mul(mid, by); c->up = unit(up); c->reach = reach * by;
        if (len(c->up) < 0.5f) c->up = AT(h->up, AT(mids, i));
        // It stands only where its hairs do: what half lies is seen from above.
        const float rises = asinf(withinf(dot(unit(way), c->up), 0.f, 1.f)), stands = mostf(rises - 0.75f, 0.f) * 1.7f;
        V3 flat = flat_on(way, c->up);
        if (len(flat) < 1e-3f * len(way)) flat = flat_on(fabsf(c->up.c[2]) < 0.8f ? v3(0.f, 0.f, -1.f) : v3(0.f, -1.f, 0.f), c->up);
        flat = unit(flat);
        c->way = add(mul(flat, cosf(stands)), mul(c->up, sinf(stands)));
        c->side = cross(flat, c->up);
        for (int q = 0; q < 3; q++) { c->what[q] = sqrtf(mostf(root.c[q] * by, 0.f)); c->what[q + 3] = 1.6f * sqrtf(mostf(tip.c[q] * by, 0.f)); }
        c->what[6] = 0.35f * logf(mostf(c->reach, 1e-5f));
        c->what[7] = 0.30f * leastf(along * by / c->reach, 3.f);
        c->what[8] = 0.12f * logf((float)c->n);
    }
    size_t kept = 0;
    SIZED(&own, w.to, w.cards.n);
    for (size_t i = 0; i < w.cards.n; i++) if (AT(w.cards, i).n) { AT(w.cards, kept) = AT(w.cards, i); AT(w.to, kept) = AT(mids, i); kept++; }
    w.cards.n = kept;
    out.cards = kept;
    out.apart = wider * asks((float)far);
    // Hairs of neighbours lie among each other, and cards do not: each has something of the colour of those round it.
    GroomNear near = near_new(mostf(wider * asks((float)far), 1e-4f));
    for (uint32_t i = 0; i < kept; i++) groom_near_put(&own, &near, AT(w.cards, i).at, i);
    w.near = near;
    Floats beside = {0};
    SIZED(&own, beside, kept * 6);
    share(kept, 256, with->threads, beside_some, &(Beside){&w, &beside});
    for (size_t i = 0; i < kept; i++) for (size_t q = 0; q < 6; q++) AT(w.cards, i).what[q] = AT(beside, i * 6 + q);
    kinds(&own, &w, with->threads);
    share(w.tiles.n, 1, with->threads, box_some, &w);
    // All on one picture, short hair larger on it than long.
    GroomSpots spots = {0};
    for (float fine = 24000.f;; fine *= 0.95f) {
        spots.n = 0;
        size_t sum = 0;
        for (size_t t = 0; t < w.tiles.n; t++) {
            Tile *b = &AT(w.tiles, t);
            b->px = fine * sqrtf(0.01f / b->reach);
            const size_t wide_ = between(place((double)((b->hi[0] - b->lo[0]) * b->px)), 8, 2000), high = between(place((double)((b->hi[1] - b->lo[1]) * b->px)), 8, 2000);
            sum += (wide_ + 2 * RIM) * (high + 2 * RIM);
            PUSH(&own, spots, ((GroomSpot){0, 0, wide_ + 2 * RIM, high + 2 * RIM, 0}));
        }
        for (size_t t = 0; t < w.tiles.n && under; t++) { sum += PLAIN * PLAIN; PUSH(&own, spots, ((GroomSpot){0, 0, PLAIN, PLAIN, 0})); }
        if (sum <= (size_t)MOST_SIDE * MOST_SIDE && groom_room(&spots) <= MOST_SIDE) break;
    }
    for (size_t t = 0; t < w.tiles.n; t++) PUSH(&own, w.sheets, groom_sheet_new(&own, AT(spots, t).wide, AT(spots, t).high));
    share(w.tiles.n, 1, with->threads, draw_some, &w);
    out.side = AT(spots, 0).side;
    GroomSheet all = groom_sheet_new(&own, out.side, out.side);
    for (size_t t = 0; t < w.tiles.n; t++) { groom_sheet_fill(&AT(w.sheets, t)); groom_sheet_put(&all, &AT(w.sheets, t), &AT(spots, t)); }
    GroomSpots plain = {0};
    for (size_t t = w.tiles.n; t < spots.n; t++) {
        const Tile *b = &AT(w.tiles, t - w.tiles.n);
        GroomSheet one = groom_sheet_new(&own, PLAIN, PLAIN);
        V3 hue = lerp(b->root, b->tip, 0.5f);
        for (int c = 0; c < 3; c++) hue.c[c] = withinf(0.8f * hue.c[c] * LIT_ / (1.f + (LIT_ - 1.f) * hue.c[c]), 0.f, 0.92f);
        groom_sheet_ground(&one, hue, 0.85f);
        groom_sheet_put(&all, &one, &AT(spots, t));
        PUSH(&own, plain, AT(spots, t));
    }
    out.files = groom_sheet_pictures(m, &all, with->threads);
    lay(m, &w, &spots, most_, &out);
    if (plain.n) line_under(m, &own, &w, under, &plain, wider, with->threads, &out);
    mem_close(&own);
    return out;
}

typedef struct { const Bvh *skin; const V3s *face; GroomHairs *h; } Out;
static void out_some(void *of, size_t from, size_t to) {
    const Out *o = of;
    for (size_t i = from; i < to; i++) {
        Near n;
        AT(o->h->up, i) = bvh_nearest(o->skin, AT(o->h->at, i * o->h->n), FLT_MAX, &n) ? AT(*o->face, n.tri) : v3(0.f, 0.f, 1.f);
    }
}
void groom_ways_out(Mem *m, GroomHairs *h, const Mesh *skin, unsigned threads) {
    SIZED(m, h->up, h->wide.n);
    Mem own;
    mem_open(&own);
    V3s face = {0};
    const Bvh tree = bvh_on(&own, grows_on(&own, skin, &face), threads);
    share(h->wide.n, 1024, threads, out_some, &(Out){&tree, &face, h});
    mem_close(&own);
}
