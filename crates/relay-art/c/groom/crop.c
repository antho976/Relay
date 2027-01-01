// See crop.h. Hairs are shared out among strips by where they start, go and end; a strip has the line, the width and the ends of its own hairs, and wears the picture of the
// strip most like it, of which some hundred are drawn hair by hair.
#include "groom/crop.h"
#include "groom/skein.h"
#include "groom/strip.h"
#include "groom/wool.h"
#include "base/sort.h"

enum { MOST_SEGS = 8, STEPS = 12, WHATS = 13, SHORT_TILES = 140, LONG_TILES = 32, LOCK_TILES = 14, BESIDE_TILES = 30, RIM = 6, HUES = 256, HUE_PX = 8, HUE_ROWS = 32, HUES_WIDE = HUES * HUE_PX, HUES_HIGH = HUE_ROWS, TURNS = 3 };
#define CORNER_ 0.22f                                           /* radians: more than this at one corner is seen as one */
#define OVER_ 2.6f                                             /* so many times over its strips hide the skin: with more strips each is more open */
#define FULL_ 0.5f                                            /* so many times as wide as it is are all hairs of a strip, side by side: shut it is a feather */
#define SHORT_FULL_ 0.85f                                       /* and a short one no more than so, if its own hairs would shut it */
#define LIT_ 1.8f                                              /* as weft.c: light goes from hair to hair, and less of it from strip to strip */
/// at, way, tip: the middle of its roots, and from there to the middle and to the end of its hairs; before: how far behind the middle of its roots the first one stands; spread: half as wide as its hairs lie, whatever is cut.
typedef struct { V3 at, up, way, tip, line[MOST_SEGS + 1], side[MOST_SEGS + 1]; float half[MOST_SEGS + 1], long_, before, spread, what[WHATS]; uint32_t first, n, tile, segs; bool loose, long_one; } Card;
LIST(Card, Cards);
typedef struct { const GroomHairs *h; uint32_t seed; Floats long_, bends; V3s way, tip; Cards cards; GroomNear near; Ids to, own; Ids tiles; float usual, mixed, full[2]; bool coat, last, locks, curly, fur; GroomSheets sheets; } Work;    // long_one: of one lock (skein.h); locks: there are such

/// Whether its picture has as many hairs as fill it. A short strip filled is a tuft and a coat of them is spotted: that has its own hairs alone, as far as they lie.
static bool filled(const Work *w, const Card *c) { (void)w; return c->long_one || c->long_ > 0.035f; }
/// How much so, 0 to 1: from short to long by and by, or a coat of both is spotted.
static float long_as(const Card *c) { return ease((c->long_ - 0.035f) / 0.035f); }
static bool of_lock(const GroomHairs *h, size_t i) { return h->lock.n && AT(h->lock, i) != UINT32_MAX; }
/// How much of a coat it is one of: 1 but where that runs out.
static float whole_at(const GroomHairs *h, size_t i) { return h->fade.n ? AT(h->fade, i) : 1.f; }
static uint32_t segs_for(float long_) { return long_ < 0.006f ? 1 : long_ < 0.016f ? 2 : long_ < 0.032f ? 3 : long_ < 0.055f ? 4 : (uint32_t)between(place((double)(5.f + (long_ - 0.055f) / 0.035f)), 5, MOST_SEGS); }
/// How much of a curl it is, 0 to 1: long, and its middle off the straight line. Curls go together by their locks alone, or they are one wide sheet.
static float curls(float long_, float bends) { return ease((long_ - 0.012f) / 0.012f) * ease((bends - 0.08f) / 0.10f); }
static float bends_of(const V3 *p, size_t k, float long_) { return len(sub(sub(p[k / 2], p[0]), mul(sub(p[k - 1], p[0]), (float)(k / 2) / (float)(k - 1)))) / long_; }
float groom_curls(const GroomHairs *h) {
    double all = 0., some = 0.;
    for (size_t i = 0; i < h->wide.n; i++) {
        const V3 *p = SPAN(h->at, i * h->n, h->n);
        const float x = mostf(groom_long(p, h->n), 1e-5f);
        all += (double)x;
        some += (double)(x * curls(x, bends_of(p, h->n, x)));
    }
    return all > 0. ? (float)(some / all) : 0.f;
}
/// The same for one that bends so much, its middle off the straight line from end to end beside its length: what is straight has more use for being many than for corners.
static uint32_t segs_as(float long_, float bends) { return segs_for(long_ / mix(1.7f, 1.f, ease((bends - 0.03f) / 0.07f))); }
/// A single hair is straight or bends softly: of one that is as short as stubble a triangle is enough.
static uint32_t segs_alone(float long_) { return long_ < 0.0035f ? 1 : long_ < 0.007f ? 2 : segs_for(long_) + 1; }

/// How many strips a hair asks for beside one of the usual length: a short one covers less, and as many of them to a strip would be tufts with bare skin between.
static double share_of(const Work *w, size_t i) { return w->h->lock.n && !w->curly ? (double)(groom_strips_for(w->usual, AT(w->long_, i)) * (w->h->ask.n ? AT(w->h->ask, i) : 1.f)) : (double)withinf(w->usual / AT(w->long_, i), mix(0.4f, 1.f, curls(AT(w->long_, i), AT(w->bends, i))), 5.f); }
static void look_some(void *of, size_t from, size_t to) {
    Work *w = of;
    const size_t k = w->h->n;
    for (size_t i = from; i < to; i++) {
        const V3 *p = SPAN(w->h->at, i * k, k);
        AT(w->long_, i) = mostf(groom_long(p, k), 1e-5f);
        AT(w->way, i) = sub(p[k / 2], p[0]);
        AT(w->tip, i) = sub(p[k - 1], p[0]);
        AT(w->bends, i) = bends_of(p, k, AT(w->long_, i));
    }
}
// ---- which hairs go together
typedef struct { const Work *w; V3 up; } Facing;
static bool faces(const void *of, uint32_t i, uint32_t with) { (void)with; const Facing *f = of; return dot(AT(f->w->cards, i).up, f->up) > 0.3f; }
static void join_some(void *of, size_t from, size_t to) {
    Work *w = of;
    enum { FEW = 8 };
    for (size_t i = from; i < to; i++) {
        if (of_lock(w->h, i)) continue;
        const V3 root = AT(w->h->at, i * w->h->n), up = AT(w->h->up, i);
        const Facing f = {w, up};
        GroomFound few[FEW];
        size_t n = groom_near_few(&w->near, root, FEW, faces, &f, 0, few);
        if (!n) n = groom_near_few(&w->near, root, 1, NULL, NULL, 0, few);
        float best = FLT_MAX;
        for (size_t c = 0; c < n; c++) {
            const Card *x = &AT(w->cards, few[c].i);
            const V3 a = sub(AT(w->way, i), x->way), b = sub(AT(w->tip, i), x->tip);
            float d = sq(few[c].d) + (0.5f * dot(a, a) + 0.25f * dot(b, b)) * (1.f + 2.f * curls(AT(w->long_, i), AT(w->bends, i)));
            // Where hair is thick each strip would be shut, and end as a tuft does: there a hair goes to any of those near it, so that they are thinner and lie over each other.
            if (w->last) d *= 1.f + 8.f * w->mixed * (1.f - curls(AT(w->long_, i), AT(w->bends, i))) * luck_of(w->seed, (uint32_t)i, 40 + (uint32_t)c);
            if (d < best) { best = d; AT(w->to, i) = few[c].i; }
        }
    }
}
/// The bits of a number with two free places after each.
static uint64_t apart3(uint32_t x) { uint64_t o = 0; for (int b = 0; b < 20; b++) o |= (uint64_t)(x >> b & 1) << (3 * b); return o; }
/// So many strips, as close as the hairs stand: one for every so many of them, as they follow each other over the skin.
static void share_out(Mem *own, Work *w, size_t all_many, unsigned threads) {
    const GroomHairs *h = w->h;
    const size_t n = h->wide.n;
    V3 lo = AT(h->at, 0), hi = lo;
    for (size_t i = 0; i < n; i++) { lo = lower(lo, AT(h->at, i * h->n)); hi = upper(hi, AT(h->at, i * h->n)); }
    const V3 size = sub(hi, lo);
    const float cell = mostf(mostf(mostf(size.c[0], size.c[1]), size.c[2]), 1e-6f) / 1048500.f;
    Keyeds order = {0}, spare = {0};
    double all = 0., now_ = 0., locks = 0.;
    for (uint32_t i = 0; i < n; i++) {
        *(of_lock(h, i) ? &locks : &all) += share_of(w, i);
        if (of_lock(h, i)) continue;
        const V3 p = mul(sub(AT(h->at, (size_t)i * h->n), lo), 1.f / cell);
        PUSH(own, order, ((Keyed){apart3((uint32_t)place((double)p.c[0])) | apart3((uint32_t)place((double)p.c[1])) << 1 | apart3((uint32_t)place((double)p.c[2])) << 2, i}));
    }
    sort_keyed(own, &order, &spare, 1);
    const size_t many = order.n ? most_of(place((double)all_many * all / (all + locks)), 1) : 0;
    for (size_t c = 0, at = 0; c < many; c++) {
        const double here = ((double)c + 0.5) * all / (double)many;
        while (at + 1 < order.n && now_ + share_of(w, AT(order, at).v) < here) now_ += share_of(w, AT(order, at++).v);
        const uint32_t i = AT(order, at).v;
        PUSH(own, w->cards, ((Card){.at = AT(h->at, (size_t)i * h->n), .up = AT(h->up, i), .way = AT(w->way, i), .tip = AT(w->tip, i)}));
    }
    SIZED(own, w->to, n);
    const float near = sqrtf((size.c[0] * size.c[1] + size.c[1] * size.c[2] + size.c[2] * size.c[0]) / (float)most_of(many, 1));
    for (int turn = 0; turn < TURNS && many; turn++) {
        w->near = near_new(mostf(near, 2e-4f));
        for (uint32_t c = 0; c < many; c++) groom_near_put(own, &w->near, AT(w->cards, c).at, c);
        w->last = turn + 1 == TURNS;
        share(n, 512, threads, join_some, w);
        LIST(Card, Sums);
        Sums sum = {0};
        SIZED(own, sum, many);
        for (size_t c = 0; c < many; c++) AT(sum, c) = (Card){0};
        for (size_t i = 0; i < n; i++) {
            if (of_lock(h, i)) continue;
            Card *s = &AT(sum, AT(w->to, i));
            s->at = add(s->at, AT(h->at, i * h->n)); s->up = add(s->up, AT(h->up, i)); s->way = add(s->way, AT(w->way, i)); s->tip = add(s->tip, AT(w->tip, i));
            s->n++;
        }
        for (size_t c = 0; c < many; c++) {
            const Card *s = &AT(sum, c);
            Card *x = &AT(w->cards, c);
            x->n = s->n;
            if (!s->n) continue;
            const float by = 1.f / (float)s->n;
            x->at = mul(s->at, by); x->way = mul(s->way, by); x->tip = mul(s->tip, by);
            if (len(s->up) > 0.3f * (float)s->n) x->up = unit(s->up);
        }
    }
    if (locks > 0.) {
        Floats asks = {0};
        for (size_t i = 0; i < n; i++) PUSH(own, asks, (float)share_of(w, i));
        Ids to = {0};
        const size_t first = w->cards.n, strips = groom_skeins(own, h, &asks, most_of(place((double)all_many * locks / (all + locks)), 1), w->seed, threads, &to);
        for (size_t c = 0; c < strips; c++) PUSH(own, w->cards, ((Card){.long_one = true}));
        for (size_t i = 0; i < n; i++) {
            if (AT(to, i) == UINT32_MAX) continue;
            Card *x = &AT(w->cards, AT(w->to, i) = (uint32_t)first + AT(to, i));
            x->at = add(x->at, AT(h->at, i * h->n)); x->up = add(x->up, AT(h->up, i)); x->way = add(x->way, AT(w->way, i)); x->tip = add(x->tip, AT(w->tip, i));
            x->n++;
        }
        for (size_t c = first; c < w->cards.n; c++) {
            Card *x = &AT(w->cards, c);
            const float by = 1.f / mostf((float)x->n, 1.f);
            x->at = mul(x->at, by); x->way = mul(x->way, by); x->tip = mul(x->tip, by);
            x->up = len(x->up) > 0.05f * (float)x->n ? unit(x->up) : v3(0.f, 0.f, 1.f);
        }
    }
    // Those with none go, and the hairs of each lie one after another.
    Ids now = {0};
    SIZED(own, now, w->cards.n);
    size_t kept = 0;
    uint32_t first = 0;
    for (size_t c = 0; c < w->cards.n; c++) if (AT(w->cards, c).n) { Card x = AT(w->cards, c); x.first = first; first += x.n; x.n = 0; AT(now, c) = (uint32_t)kept; AT(w->cards, kept++) = x; }
    w->cards.n = kept;
    SIZED(own, w->own, n);
    for (uint32_t i = 0; i < n; i++) { Card *x = &AT(w->cards, AT(now, AT(w->to, i))); AT(w->own, x->first + x->n++) = i; }
}

// ---- a strip by its hairs
/// Its line and its way across, so far from the middle of its roots, metres; behind it the line goes on over the skin.
static void on_card(const Card *c, float along, V3 *at, V3 *side, float *half) {
    const float x = withinf((along + c->before) / (c->long_ + c->before), 0.f, 1.f) * (float)c->segs;
    const size_t k = least_of(place((double)x), c->segs - 1);
    const float t = x - (float)k;
    // Round its corners: what is drawn beside a bent line has a corner wherever that has one, on every strip that wears it.
    const float all = (float)c->segs, on = x / all;
    *at = line_curve(c->line, c->segs + 1, 1.f, on);
    *side = lerp(c->side[k], c->side[k + 1], t);
    *half = mix(c->half[k], c->half[k + 1], t);
}
static int rising(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
static void shape_some(void *of, size_t from, size_t to) {
    Work *w = of;
    const GroomHairs *h = w->h;
    const size_t k = h->n;
    for (size_t i = from; i < to; i++) {
        Mem own;
        mem_open(&own);
        Card *c = &AT(w->cards, i);
        Floats longs = {0};
        float mean = 0.f, thick = 0.f, bends = 0.f;
        V3 root = v3(0.f, 0.f, 0.f), tip = root;
        for (uint32_t q = 0; q < c->n; q++) {
            const uint32_t x = AT(w->own, c->first + q);
            mean += AT(w->long_, x) / (float)c->n;
            thick += AT(h->wide, x) / (float)c->n;
            bends += AT(w->bends, x) / (float)c->n;
            root = add(root, mul(AT(h->root, x), 1.f / (float)c->n)); tip = add(tip, mul(AT(h->tip, x), 1.f / (float)c->n));
        }
        // Which way it goes on the skin, and how its face is turned about that: no two alike, or they lie on each other as scales do.
        const uint32_t id = AT(w->own, c->first);
        V3 flat = flat_on(c->tip, c->up);
        if (len(flat) < 0.12f * len(c->tip)) { const float a = TAU_ * luck_of(w->seed, id, 1); flat = flat_on(v3(cosf(a), sinf(a), 0.31f), c->up); }
        flat = len(flat) > 1e-9f ? unit(flat) : unit(cross(c->up, fabsf(c->up.c[2]) < 0.8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f)));
        // As far as nearly all of them get, each from where it grows: cut off at the end of a strip they would end in one row, as a brush does.
        float back = 0.f;
        for (uint32_t q = 0; q < c->n; q++) {
            const uint32_t x = AT(w->own, c->first + q);
            const float begins = dot(sub(AT(h->at, (size_t)x * k), c->at), flat);
            back = mostf(back, -begins);
            PUSH(&own, longs, mostf(begins, 0.f) + AT(w->long_, x));
        }
        qsort(longs.p, longs.n, sizeof(float), rising);
        c->long_ = AT(longs, longs.n - 1 - longs.n / 30);
        const float more = withinf(c->long_ / mean, 1.f, 2.2f);
        c->before = leastf(back, 0.35f * c->long_);
        c->segs = segs_as(c->long_, bends);
        if (c->long_one) c->segs = (uint32_t)between(segs_as(c->long_, bends) + place((double)(4.f * bends)), 3, MOST_SEGS);
        // A little and no more: one on its edge is seen as a dark slit from above, and throws its shade on all beside it.
        const float turn = 0.8f * (luck_of(w->seed, id, 2) - 0.5f);
        const V3 across = cross(flat, c->up);
        for (uint32_t s = 0; s <= c->segs; s++) {
            const float along = mix(-c->before, c->long_, (float)s / (float)c->segs);
            if (along <= 0.f) { c->line[s] = add(add(c->at, mul(flat, along)), mul(c->up, -0.0003f)); continue; }
            V3 mid = v3(0.f, 0.f, 0.f);
            for (uint32_t q = 0; q < c->n; q++) {
                const V3 *p = SPAN(h->at, (size_t)AT(w->own, c->first + q) * k, k);
                mid = add(mid, sub(line_at(p, k, 1.f, along / c->long_), p[0]));
            }
            c->line[s] = add(c->at, mul(mid, more / (float)c->n));
        }
        // What it may not bend, its hairs do on its picture.
        if (c->long_one) groom_rounder(c->line, c->segs + 1, CORNER_);
        for (uint32_t s = 0; s <= c->segs; s++) {
            const V3 way = way_of(c->line, s, c->segs + 1);
            V3 side = flat_on(across, way);
            side = len(side) > 0.05f ? unit(side) : unit(cross(way, c->up));
            c->side[s] = unit(add(mul(side, cosf(turn)), mul(cross(side, way), sinf(turn))));
            c->half[s] = 5e-5f;
        }
        // As wide everywhere as its hairs are spread there, and of a lock as nearly all of them are: one that goes off makes a sheet of it. Of fur as nine in ten: with the farthest on it four fifths
        // of its picture were empty, and a hair had two pixels across.
        Floats fars = {0};
        for (uint32_t q = 0; q < c->n; q++) {
            const uint32_t x = AT(w->own, c->first + q);
            const V3 *p = SPAN(h->at, (size_t)x * k, k);
            const float begins = dot(sub(p[0], c->at), flat);
            for (int j = 0; j <= STEPS; j++) {
                const float t = (float)j / (float)STEPS, along = begins + t * AT(w->long_, x), on = withinf((along + c->before) / (c->long_ + c->before), 0.f, 1.f) * (float)c->segs;
                V3 at, side;
                float half;
                on_card(c, along, &at, &side, &half);
                const float far = fabsf(dot(sub(line_at(p, k, 1.f, t), at), side)) + 0.6f * AT(h->wide, x);
                if (filled(w, c) || w->fur) PUSH(&own, fars, far);
                else for (uint32_t s = 0; s <= c->segs; s++) if (fabsf(on - (float)s) < 0.75f) c->half[s] = mostf(c->half[s], far);
            }
        }
        float widest = 0.f;
        if (fars.n) { qsort(fars.p, fars.n, sizeof(float), rising); for (uint32_t s = 0; s <= c->segs; s++) c->half[s] = leastf(w->fur ? 1.05f * AT(fars, (fars.n - 1) * 9 / 10) : 1.3f * AT(fars, fars.n * 96 / 100), c->long_one ? 0.14f * c->long_ + 0.002f : FLT_MAX); }
        const float most_ = mix(0.45f, 0.8f, w->mixed) * c->long_ + 3e-4f;
        c->spread = leastf(!w->fur || !fars.n ? c->half[0] : filled(w, c) ? leastf(1.3f * AT(fars, fars.n * 96 / 100), c->long_one ? 0.14f * c->long_ + 0.002f : FLT_MAX) : AT(fars, fars.n - 1), most_);
        for (uint32_t s = 0; s <= c->segs; s++) widest = mostf(widest, c->half[s] = leastf(c->half[s], most_));
        for (int q = 0; q < 3; q++) { c->what[q] = sqrtf(mostf(root.c[q], 0.f)); c->what[q + 3] = 1.6f * sqrtf(mostf(tip.c[q], 0.f)); }
        c->what[6] = 0.35f * logf(c->long_);
        c->what[7] = 0.30f * logf(widest);
        c->what[8] = 0.30f * logf((float)c->n);
        c->what[9] = 0.25f * c->half[c->segs] / widest;
        c->what[10] = 0.25f * c->half[0] / widest;
        c->what[11] = 0.35f * logf(mostf(thick, 1e-6f));
        // Hair that is fading in shares no picture with the hair behind it: it would be a tuft by itself on the skin.
        float fade = 0.f;
        for (uint32_t q = 0; w->coat && q < c->n; q++) fade += whole_at(h, AT(w->own, c->first + q)) / (float)c->n;
        c->what[12] = 1.5f * fade;
        // One width from end to end: across a strip that narrows its picture is bent at every fold.
        for (uint32_t s = 0; s <= c->segs; s++) c->half[s] = widest;
        mem_close(&own);
    }
}

// ---- which are alike
static float unlike(const float *a, const float *b) { float s = 0.f; for (int k = 0; k < WHATS; k++) s += sq(a[k] - b[k]); return s; }
typedef struct { float is[WHATS]; } What;
LIST(What, Whats);
typedef struct { const Whats *all, *mid; Ids *to; } Alike;
static void alike_some(void *of, size_t from, size_t to) {
    const Alike *a = of;
    for (size_t i = from; i < to; i++) {
        float d = FLT_MAX;
        for (uint32_t t = 0; t < a->mid->n; t++) { const float x = unlike(AT(*a->all, i).is, AT(*a->mid, t).is); if (x < d) { d = x; AT(*a->to, i) = t; } }
    }
}
/// So many kinds of all of them: which each is of, and the one in the midst of each kind, UINT32_MAX for a kind of none.
static void kinds(Mem *own, const Whats *all, size_t many, unsigned threads, Ids *to, Ids *midst) {
    Whats mid = {0};
    const size_t n = all->n;
    many = least_of(many, n);
    for (size_t t = 0; t < many; t++) PUSH(own, mid, AT(*all, (2 * t + 1) * n / (2 * many)));
    SIZED(own, *to, n);
    LIST(double, Doubles);
    Doubles sum = {0};
    SIZED(own, sum, many * (WHATS + 1));
    for (int turn = 0; turn < 10; turn++) {
        share(n, 256, threads, alike_some, &(Alike){all, &mid, to});
        FILL(sum, 0.);
        for (size_t i = 0; i < n; i++) { double *s = SPAN(sum, AT(*to, i) * (size_t)(WHATS + 1), WHATS + 1); for (int k = 0; k < WHATS; k++) s[k] += (double)AT(*all, i).is[k]; s[WHATS] += 1.; }
        for (size_t t = 0; t < many; t++) { const double *s = SPAN(sum, t * (WHATS + 1), WHATS + 1); if (s[WHATS] > 0.) for (int k = 0; k < WHATS; k++) AT(mid, t).is[k] = (float)(s[k] / s[WHATS]); }
    }
    Floats best = {0};
    SIZED(own, best, many);
    FILL(best, FLT_MAX);
    SIZED(own, *midst, many);
    FILL(*midst, UINT32_MAX);
    for (uint32_t i = 0; i < n; i++) { const uint32_t t = AT(*to, i); const float d = unlike(AT(*all, i).is, AT(mid, t).is); if (d < AT(best, t)) { AT(best, t) = d; AT(*midst, t) = i; } }
}

/// How far the colours of all are from those of the one whose picture they wear.
static float astray(const Whats *all, const Ids *to, const Ids *midst) {
    double sum = 0.;
    for (size_t i = 0; i < all->n; i++) { const float *a = AT(*all, i).is, *b = AT(*all, AT(*midst, AT(*to, i))).is; for (int k = 0; k < 6; k++) sum += (double)sq(a[k] - b[k]); }
    return (float)sqrt(sum / (double)most_of(all->n, 1));
}

// ---- the picture of one
/// `among`: how much it stands among others, 0 to 1: one alone on the skin lies in all the light there is.
static V3 lit(V3 c, float among) {
    V3 hue = lerp(c, groom_among(c), among);
    const float by = mix(1.f, LIT_, among);
    for (int q = 0; q < 3; q++) hue.c[q] = leastf(hue.c[q] * by / (1.f + (by - 1.f) * hue.c[q]), 0.92f);
    return hue;
}
/// How far from the colour of its root to that of its tip. What is seen of a short coat is the outer half of each hair: there its change is to be.
static float hued_at(const Work *w, float u) { return w->coat ? mix(u, ease((u - 0.2f) / 0.75f), 0.6f * (1.f - ease((w->usual - 0.02f) / 0.015f))) : u; }
/// with: another hair it lies so far towards, `part`; itself: it is one that grows there.
typedef struct { float by; uint32_t i, with; float part; } Turn;
LIST(Turn, Turns_);
static int in_turn(const void *a, const void *b) { const Turn *x = a, *y = b; return x->by < y->by ? -1 : x->by > y->by ? 1 : x->i < y->i ? -1 : x->i > y->i; }
/// On a strip of long hair there are as many as fill it, each as fine as its picture can have it: a thousand hairs to a strip are more than are ever made, so between two of them that end
/// near each other lie others.
/// How wide a hair is drawn on a filled strip: thick ones were asked for to hide the skin, which it does by their number, and are noodles from near.
static float drawn_wide(float wide_) { return wide_ <= 1.1e-4f ? wide_ : 1.1e-4f + 0.25f * (wide_ - 1.1e-4f); }
static void beside(Mem *own, const Work *w, const Card *c, float thin, Turns_ *order) {
    const size_t n = order->n;
    float fade = 0.f, hair = 0.f, far = 0.f;
    for (uint32_t q = 0; q < c->n; q++) { fade += whole_at(w->h, AT(w->own, c->first + q)) / (float)c->n; hair += thin * drawn_wide(AT(w->h->wide, AT(w->own, c->first + q))) / (float)c->n; }
    // By how far they are spread where they have come together, or there they would be shut.
    for (uint32_t q = 0; q < c->n; q++) {
        const uint32_t x = AT(w->own, c->first + q);
        V3 at, side;
        float half;
        on_card(c, 0.6f * AT(w->long_, x), &at, &side, &half);
        far += fabsf(dot(sub(line_at(SPAN(w->h->at, (size_t)x * w->h->n, w->h->n), w->h->n, 1.f, 0.6f), at), side)) / (float)c->n;
    }
    const float as = filled(w, c) ? long_as(c) : 0.f, room = leastf(4.f * far, 2.f * c->half[0]) / mostf(hair, 1e-5f) * sq(fade);
    const size_t shut = between(place((double)(mix(SHORT_FULL_, w->full[c->long_one], as) * room)), 14, 900), want = n > shut ? shut : place((double)mix((float)n, (float)shut, mostf(as, 0.5f)));
    if (n < 4) return;
    // More than that and it is a tuft, shut to its end: some of them, and no matter which.
    if (n > want) {
        size_t kept = 0;
        for (size_t k = 0; k < n; k++) if ((double)luck_of(w->seed, AT(*order, k).i, 78) * (double)(n - k) < (double)(want - kept)) AT(*order, kept++) = AT(*order, k);
        order->n = kept;
        return;
    }
    for (size_t k = n; k < want; k++) {
        const uint32_t id = AT(w->own, c->first) * 31 + (uint32_t)k;
        const Turn a = AT(*order, k % n);
        const V3 tip = AT(w->h->at, (size_t)a.i * w->h->n + w->h->n - 1);
        Turn b = a;
        float best = FLT_MAX;
        for (uint32_t q = 0; q < 6; q++) {
            const Turn x = AT(*order, least_of(place((double)(luck_of(w->seed, id, 70 + q) * (float)n)), n - 1));
            const V3 o = sub(AT(w->h->at, (size_t)x.i * w->h->n + w->h->n - 1), tip);
            const float d = dot(o, o);
            if (x.i != a.i && d < best) { best = d; b = x; }
        }
        const float part = mix(0.15f, 0.85f, luck_of(w->seed, id, 76));
        PUSH(own, *order, ((Turn){mix(a.by, b.by, part) - 0.15f * fabsf(a.by - b.by), a.i, b.i, part}));
    }
}
static void draw_some(void *of, size_t from, size_t to) {
    Work *w = of;
    const GroomHairs *h = w->h;
    const size_t k = h->n;
    for (size_t t = from; t < to; t++) {
        Mem own;
        mem_open(&own);
        const Card *c = &AT(w->cards, AT(w->tiles, t));
        GroomSheet *s = &AT(w->sheets, t);
        const float wide_ = (float)(s->wide - 2 * RIM), high = (float)(s->high - 2 * RIM), whole_ = c->long_ + c->before;
        V3 flat = flat_on(c->tip, c->up);
        flat = len(flat) > 1e-9f ? unit(flat) : cross(c->up, c->side[0]);
        // So many lie on it that each may be as fine as hair is, if nobody said how thick.
        const float thin = filled(w, c) && h->full > 0.f ? 0.6f : 1.f;
        Turns_ order = {0};
        for (uint32_t q = 0; q < c->n; q++) {
            const uint32_t x = AT(w->own, c->first + q);
            const V3 *p = SPAN(h->at, (size_t)x * k, k);
            V3 at, side;
            float half;
            // One that leaves it lies on the strip beside it as well: here it would be bent back along its side.
            float off = 0.f;
            for (size_t j = 1; j < k && w->fur && filled(w, c) && c->n > 8; j++) { on_card(c, dot(sub(p[0], c->at), flat) + (float)j / (float)(k - 1) * AT(w->long_, x), &at, &side, &half); off = mostf(off, fabsf(dot(sub(p[j], at), side)) / half); }
            if (off > 1.25f && order.n + c->n - q > c->n / 2) continue;
            on_card(c, 0.5f * AT(w->long_, x), &at, &side, &half);
            PUSH(&own, order, ((Turn){dot(sub(line_at(p, k, 1.f, 0.5f), at), c->up), x, x, 0.f}));
        }
        if (filled(w, c) || (w->h->lock.n && c->long_ > 0.02f)) beside(&own, w, c, thin, &order);
        qsort(order.p, order.n, sizeof *order.p, in_turn);
        for (size_t o = 0; o < order.n; o++) {
            const uint32_t x = AT(order, o).i;
            const Turn *is = &AT(order, o);
            const V3 *p = SPAN(h->at, (size_t)x * k, k), *p2 = SPAN(h->at, (size_t)is->with * k, k);
            // Which of two that lie as one is the longer is luck, so that they do not all end where the first ones do.
            const uint32_t like = is->with == x ? x : AT(w->own, c->first + least_of(place((double)(luck_of(w->seed, (uint32_t)o * 13 + x, 77) * (float)c->n)), c->n - 1));
            const float long_ = is->with == x ? AT(w->long_, x) : mix(AT(w->long_, x), AT(w->long_, is->with), is->part), id = luck_of(w->seed, x * 7 + (uint32_t)o, 9);
            const float begins = dot(sub(is->with == x ? p[0] : lerp(p[0], p2[0], is->part), c->at), flat), up = ((float)o + 0.5f) / (float)order.n;
            const size_t steps = (k - 1) * 3;
            // What is longer than its strip comes to a point where that ends, and is not cut off there.
            const float reach = w->fur ? withinf((c->long_ - begins) / mostf(long_, 1e-9f), 0.3f, 1.f) : 1.f;
            V2 was = {{0.f, 0.f}};
            for (size_t j = 0; j <= steps; j++) {
                const float to_ = (float)j / (float)steps, v = reach * to_, u = to_ - 0.5f / (float)steps, along = begins + v * long_;
                V3 at, side, mine = line_curve(p, k, 1.f, v);
                float half;
                if (is->with != x) mine = lerp(mine, line_curve(p2, k, 1.f, v), is->part);
                on_card(c, along, &at, &side, &half);
                const float across = dot(sub(mine, at), side) / half, in = filled(w, c) || w->fur ? across / powf(1.f + sq(sq(across)), 0.25f) : withinf(across, -1.1f, 1.1f);
                const V2 now = {{(float)RIM + wide_ * (0.5f + 0.5f * in), (float)RIM + high * (along + c->before) / whole_}};
                // Nor do those of a lock come out of the skin in one row, or its root is cut with scissors wherever it lies on top.
                if (j && now.c[1] < (float)s->high - 1.f && !((c->long_one || (w->fur && filled(w, c))) && u < 0.16f * sq(luck_of(w->seed, x * 5 + (uint32_t)o, 79)))) {
                    // Little light gets down to where they grow.
                    const float light = mix(0.55f, 1.f, ease(1.6f * u)) * mix(w->usual > 0.022f ? 0.6f : 0.85f, 1.f, up), deep = mix(1.f, mix(c->long_one ? 0.58f : 0.7f, c->long_one ? 1.25f : 1.2f, ease(1.5f * u)) * mix(0.8f, 1.22f, up) * (c->long_one ? mix(0.5f, 1.5f, id) * mix(0.55f, 1.f, ease(9.f * u)) : mix(0.65f, 1.35f, id) * mix(0.85f, 1.f, ease(9.f * u))), filled(w, c) ? long_as(c) : 0.f) * (w->fur && !c->long_one ? mix(1.f, mix(0.65f, 1.15f, ease(1.3f * u)) * mix(0.7f, 1.3f, id) * mix(0.85f, 1.15f, up), sq(whole_at(h, x)) * (1.f - (filled(w, c) ? long_as(c) : 0.f))) : 1.f), thick = 0.5f * (filled(w, c) || h->lock.n ? drawn_wide(AT(h->wide, x)) : AT(h->wide, x)) * thin * 0.5f * wide_ / half;
                    const float real = thick * mix(0.75f, 1.f, ease(8.f * u)) * (1.f - 0.7f * ease((u - 0.55f) / 0.45f));
                    // That is in its light and not in its colour too: what draws it reckons the shade of one strip on the next.
                    const GroomInk ink = {.color = lit(mul(lerp(AT(h->root, like), AT(h->tip, like), hued_at(w, u)), deep), whole_at(h, x)), .light = light, .id = filled(w, c) ? id : luck_of(w->seed, x, 9), .rough = w->fur ? 0.5f : 0.55f, .round = w->fur ? .5f * ease((real - .5f) / .6f) : 0.f};
                    // What is thinner than a pixel at its end is let through there, and is no blunt stick.
                    groom_sheet_line(s, was, now, mostf(real, w->fur ? 0.5f : 0.42f), filled(w, c) ? 1.f - (w->fur ? 0.25f : 0.75f) * ease((u - 0.72f) / 0.28f) : 1.f, &ink);
                }
                was = now;
            }
        }
        groom_sheet_fill(s);
        mem_close(&own);
    }
}

// ---- off the skin
typedef struct { Work *w; const Bvh *tree; const Tri3s *tris; } Raise;
/// A strip is flat and bends in few places, and what it lies on is round: its middle would lie on that and its sides in it, and there the skin is bare. So it is put out until none of it does.
static void raise_some(void *of, size_t from, size_t to) {
    const Raise *r = of;
    for (size_t i = from; i < to; i++) {
        Card *c = &AT(r->w->cards, i);
        for (uint32_t s = 0; s <= c->segs; s++) {
            const float clear = s ? leastf(0.0025f, 0.03f * c->long_) : 0.0002f;
            float most_ = 0.f;
            V3 way = c->up;
            for (int e = -1; e <= 1; e++) {
                const V3 p = add(SPOT(c->line, s), mul(SPOT(c->side, s), 0.75f * (float)e * SPOT(c->half, s)));
                Near n;
                if (!s && !e) continue;
                if (!bvh_nearest(r->tree, p, 0.02f, &n)) continue;
                const Tri3 *t = &AT(*r->tris, n.tri);
                const V3 out = cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]));
                if (!(len(out) > 0.f) || dot(out, c->up) < 0.f) continue;       // the other side of an ear
                const float high = dot(sub(p, n.at), unit(out)) < 0.f ? -n.d : n.d;
                if (high > -0.012f && clear - high > most_) { most_ = clear - high; way = unit(out); }
            }
            SPOT(c->line, s) = add(SPOT(c->line, s), mul(way, most_));
        }
    }
}

// ---- the mesh
static void corner(Mem *m, GroomWefts *out, V3 n, V2 uv) { PUSH(m, out->n, n); PUSH(m, out->uv, uv); }
static void lay(Mem *m, const Work *w, const GroomSpots *spots, size_t tris, GroomWefts *out) {
    for (size_t i = 0; i < w->cards.n; i++) {
        const Card *c = &AT(w->cards, i);
        if (out->tris.n + 2 * c->segs > tris) break;
        const GroomSpot *spot = &AT(*spots, c->tile);
        const uint32_t first = (uint32_t)out->at.n;
        const bool flip = luck_of(w->seed, AT(w->own, c->first), 3) < 0.5f;
        V3 looks[2 * (MOST_SEGS + 1)];
        V2 uv[2 * (MOST_SEGS + 1)];
        for (uint32_t s = 0; s <= c->segs; s++) for (int e = 0; e < 2; e++) {
            const float u = e ? 1.f : -1.f, x = flip ? (float)(1 - e) : (float)e;
            const V3 way = way_of(c->line, s, c->segs + 1);
            V3 out_ = cross(c->side[s], way);
            if (dot(out_, c->up) < 0.f) out_ = mul(out_, -1.f);
            PUSH(m, out->at, add(c->line[s], mul(c->side[s], u * c->half[s])));
            // Lit as the head it lies on, a little round, and the more by its own face the more it stands.
            const float stands = acosf(withinf(dot(out_, c->up), -1.f, 1.f)) * 57.29578f;
            SPOT(looks, 2 * s + (size_t)e) = unit(add(lerp(c->up, out_, 0.25f + 0.7f * ease((stands - 10.f) / 35.f)), mul(c->side[s], (c->long_one ? 0.2f : 0.35f) * u)));
            SPOT(uv, 2 * s + (size_t)e) = spot_uv(spot, ((float)RIM + x * (float)(spot->wide - 2 * RIM)) / (float)spot->wide, ((float)RIM + (float)s / (float)c->segs * (float)(spot->high - 2 * RIM)) / (float)spot->high);
        }
        for (uint32_t s = 0; s < c->segs; s++) for (int t = 0; t < 2; t++) {
            uint32_t k[3] = {2 * s + (t ? 1 : 0), 2 * s + (t ? 3 : 1), 2 * s + 2};
            const V3 p = AT(out->at, first + k[0]), n = cross(sub(AT(out->at, first + k[1]), p), sub(AT(out->at, first + k[2]), p));
            if (dot(n, add(SPOT(looks, k[0]), SPOT(looks, k[2]))) < 0.f) { const uint32_t was = k[1]; k[1] = k[2]; k[2] = was; }
            PUSH(m, out->tris, ((Tri){{first + k[0], first + k[1], first + k[2]}}));
            for (int q = 0; q < 3; q++) corner(m, out, SPOT(looks, k[q]), SPOT(uv, k[q]));
        }
    }
}
// ---- single hairs
/// The colours of some hairs, from root to tip, side by side on one small picture; `to`: which of them each has.
static GroomSheet hues_of(Mem *own, const Work *w, Ids of, unsigned threads, Ids *to) {
    const GroomHairs *h = w->h;
    Whats hue = {0};
    for (size_t i = 0; i < of.n; i++) { What x = {{0.f}}; for (int q = 0; q < 3; q++) { x.is[q] = sqrtf(mostf(AT(h->root, AT(of, i)).c[q], 0.f)); x.is[q + 3] = sqrtf(mostf(AT(h->tip, AT(of, i)).c[q], 0.f)); } PUSH(own, hue, x); }
    Ids midst = {0};
    kinds(own, &hue, HUES, threads, to, &midst);
    GroomSheet s = groom_sheet_new(own, HUES_WIDE, HUES_HIGH);
    for (size_t t = 0; t < midst.n; t++) {
        if (AT(midst, t) == UINT32_MAX) continue;
        const uint32_t x = AT(of, AT(midst, t));
        GroomSheet one = groom_sheet_new(own, HUE_PX, HUE_ROWS);
        groom_sheet_ground(&one, v3(0.f, 0.f, 0.f), 1.f);
        for (size_t p = 0; p < one.color.n; p++) AT(one.color, p) = lower(lerp(AT(h->root, x), AT(h->tip, x), withinf(((float)(p / HUE_PX) - 1.f) / (float)(HUE_ROWS - 3), 0.f, 1.f)), v3(0.92f, 0.92f, 0.92f));
        groom_sheet_put(&s, &one, &(GroomSpot){t % (HUES_WIDE / HUE_PX) * HUE_PX, t / (HUES_WIDE / HUE_PX) * HUE_ROWS, HUE_PX, HUE_ROWS, HUES_WIDE});
    }
    return s;
}
static size_t alone_takes(const Work *w, uint32_t i) { return 2 * segs_alone(AT(w->long_, i)) - 1; }
/// A sliver that ends in a point, of the colour `hue` of those at `on`.
static void sliver(Mem *m, const Work *w, uint32_t i, uint32_t hue, const GroomSpot *on, GroomWefts *out) {
    const GroomHairs *h = w->h;
    const V3 *p = SPAN(h->at, (size_t)i * h->n, h->n), up = AT(h->up, i);
    const uint32_t segs = segs_alone(AT(w->long_, i)), first = (uint32_t)out->at.n;
    // Seen from everywhere some: none has its edge where another beside it has.
    const float turn = 2.2f * (luck_of(w->seed, i, 2) - 0.5f);
    const GroomSpot spot = {on->x + hue % (HUES_WIDE / HUE_PX) * HUE_PX, on->y + hue / (HUES_WIDE / HUE_PX) * HUE_ROWS, HUE_PX, HUE_ROWS, on->side};
    V3 line[MOST_SEGS + 2], looks[MOST_SEGS + 2];
    for (uint32_t k = 0; k <= segs; k++) SPOT(line, k) = line_curve(p, h->n, 1.f, (float)k / (float)segs);
    for (uint32_t k = 0; k <= segs; k++) {
        const V3 way = way_of(line, k, segs + 1);
        V3 side = cross(way, up);
        side = len(side) > 0.05f ? unit(side) : unit(cross(way, fabsf(way.c[2]) < 0.8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f)));
        side = unit(add(mul(side, cosf(turn)), mul(cross(side, way), sinf(turn))));
        V3 out_ = cross(side, way);
        if (dot(out_, up) < 0.f) out_ = mul(out_, -1.f);
        SPOT(looks, k) = unit(add(out_, mul(up, 0.6f)));
        const float half = 0.5f * (h->lock.n ? drawn_wide(AT(h->wide, i)) : AT(h->wide, i)) * (1.f - 0.35f * (float)k / (float)segs);
        if (k == segs) PUSH(m, out->at, SPOT(line, k));
        else for (int e = 0; e < 2; e++) PUSH(m, out->at, add(SPOT(line, k), mul(side, e ? half : -half)));
    }
    for (uint32_t t = 0; t < 2 * segs - 1; t++) {
        const uint32_t k = t / 2;
        uint32_t c[3] = {2 * k + (t & 1), 2 * k + (t & 1 ? 3 : 1), 2 * k + 2};
        const V3 a = AT(out->at, first + c[0]), face = cross(sub(AT(out->at, first + c[1]), a), sub(AT(out->at, first + c[2]), a));
        if (dot(face, SPOT(looks, k)) < 0.f) { const uint32_t was = c[1]; c[1] = c[2]; c[2] = was; }
        PUSH(m, out->tris, ((Tri){{first + c[0], first + c[1], first + c[2]}}));
        for (int q = 0; q < 3; q++) corner(m, out, SPOT(looks, c[q] / 2), spot_uv(&spot, c[q] & 1 ? 0.7f : 0.3f, withinf((float)(c[q] / 2) / (float)segs, 0.02f, 0.98f)));
    }
}
/// The strips whose hairs stand so far from each other that each is seen by itself, sparsest first, as far as a part of the triangles goes: they are slivers. How many they take.
static size_t loose_of(Mem *own, Work *w, size_t most_) {
    Turns_ order = {0};
    for (uint32_t i = 0; i < w->cards.n; i++) {
        const Card *c = &AT(w->cards, i);
        float far = 0.f, fade = 0.f;
        for (uint32_t q = 0; q < c->n; q++) fade += whole_at(w->h, AT(w->own, c->first + q)) / (float)c->n;
        for (uint32_t q = 0; q < c->n; q++) { const V3 d = sub(AT(w->h->at, (size_t)AT(w->own, c->first + q) * w->h->n), c->at); far += dot(d, d) / (float)c->n; }
        // One or two hairs say nothing of how close they stand, and are few.
        PUSH(own, order, ((Turn){(c->n < 3 ? 0.f : (float)c->n / mostf(far, 1e-12f)) * mix(0.1f, 1.f, fade), i, i, 0.f}));
    }
    if (!order.n) return 0;
    qsort(order.p, order.n, sizeof *order.p, in_turn);
    const float usual = AT(order, order.n / 2).by;
    size_t takes = 0;
    for (size_t k = 0; k < order.n && AT(order, k).by < 0.35f * usual; k++) {
        Card *c = &AT(w->cards, AT(order, k).i);
        size_t mine = 0;
        for (uint32_t q = 0; q < c->n; q++) mine += alone_takes(w, AT(w->own, c->first + q));
        if (takes + mine > most_) break;
        takes += mine;
        c->loose = true;
    }
    return takes;
}
/// How much skin they grow on, m2: the cells they go through hold half as much again as it.
static double skin_of(Mem *own, const GroomHairs *h, float cell) {
    LIST(uint64_t, Keys);
    Keys key = {0};
    for (size_t i = 0; i < h->wide.n; i++) {
        uint64_t k = 0;
        for (int q = 0; q < 3; q++) k = k << 21 | (uint64_t)between(place((double)(AT(h->at, i * h->n).c[q] / cell) + 1048576.), 0, 2097151);
        PUSH(own, key, k);
    }
    sort_numbers(key.p, key.n);
    size_t cells = 0;
    for (size_t i = 0; i < key.n; i++) cells += !i || AT(key, i) != AT(key, i - 1);
    return (double)cells * (double)cell * (double)cell / 1.5;
}
/// So many of them that strips made of so many triangles stay open: one shut by its hairs ends as a tuft and throws a tuft's shade. The rest are a little wider for it.
/// But never so few that skin is seen through strips where the hairs themselves hide it: that is a dark coat of thick hairs, whatever their colour.
static GroomHairs open_of(Mem *own, const GroomHairs *h, const GroomWeftWith *with) {
    const size_t n = h->wide.n;
    double each = 0., mean = 0., thick = 0., alone = 0.;
    for (size_t i = 0; i < n; i++) {
        const V3 *p = SPAN(h->at, i * h->n, h->n);
        const float x = mostf(groom_long(p, h->n), 1e-5f), bends = bends_of(p, h->n, x);
        each += 2. * (double)segs_as(x, bends) / (double)n; mean += (double)x / (double)n; thick += (double)AT(h->wide, i); alone += 2. * (double)segs_alone(x) - 1.;
    }
    // How much of a strip as wide as it is long its hairs hide, by their widths alone; and how many times over they hide the skin.
    const double hides = thick / mostf(0.95f * (float)((double)with->tris / each), 1.f) / (double)mostf((float)mean, 1e-5f);
    if (hides <= 0.15 || alone <= (double)with->tris) return *h;
    const double over = thick * mean / most(skin_of(own, h, mostf(0.7f * (float)mean, 1e-4f)), 1e-12), open = 0.15 / hides, shut = 2.5 / most(over, 1e-9);
    // What is wider hides more: k of them k^3/4.
    const float keep = (float)most(open, pow(shut, 4. / 3.));
    if (keep >= 1.f) return *h;
    GroomHairs o = {.n = h->n, .full = h->full};
    for (size_t i = 0; i < n; i++) {
        if (luck_of(with->seed, (uint32_t)i, 50) >= mix(1.f, keep, whole_at(h, i))) continue;
        for (size_t k = 0; k < h->n; k++) PUSH(own, o.at, AT(h->at, i * h->n + k));
        PUSH(own, o.up, AT(h->up, i));
        PUSH(own, o.root, AT(h->root, i));
        PUSH(own, o.tip, AT(h->tip, i));
        PUSH(own, o.wide, AT(h->wide, i) * leastf(powf(keep, -0.25f), 1.3f));
        if (h->fade.n) PUSH(own, o.fade, AT(h->fade, i));
        if (h->lock.n) PUSH(own, o.lock, AT(h->lock, i));
        if (h->ask.n) PUSH(own, o.ask, AT(h->ask, i));
    }
    return o.wide.n ? o : *h;
}
/// A lock there is no strip for is none: its hairs go with those round it, whatever lock those are of.
static void let_go(Mem *own, GroomHairs *h, const Work *w, size_t tris) {
    size_t locks = 0;
    for (size_t i = 0; i < h->lock.n; i++) if (of_lock(h, i)) locks = most_of(locks, (size_t)AT(h->lock, i) + 1);
    if (!locks) return;
    Reals asks = {0};
    SIZED(own, asks, locks);
    FILL(asks, 0.);
    double all = 0.;
    for (size_t i = 0; i < h->wide.n; i++) { const double x = share_of(w, i) * 2. * (double)segs_as(AT(w->long_, i), AT(w->bends, i)); all += x; if (of_lock(h, i)) AT(asks, AT(h->lock, i)) += x / (2. * (double)segs_as(AT(w->long_, i), AT(w->bends, i))); }
    Ids now = {0};
    for (size_t i = 0; i < h->lock.n; i++) PUSH(own, now, of_lock(h, i) && AT(asks, AT(h->lock, i)) * (double)tris / all > 1.2 ? AT(h->lock, i) : UINT32_MAX);
    h->lock = now;
}
GroomWefts groom_crop(Mem *m, const GroomHairs *all_hairs, const GroomWeftWith *said) {
    GroomWefts out = {0};
    GroomWeftWith less = *said;
    const GroomWeftWith *with = &less;
    if (!all_hairs->wide.n || all_hairs->n < 2) return out;
    Mem own;
    mem_open(&own);
    // What its wool takes is not there for strips.
    GroomWool wool = {0};
    if (said->wool) wool = groom_wool(&own, all_hairs, said->wool, said->seed, said->threads);
    for (size_t t = 0; t < wool.wears.n; t++) less.tris -= AT(wool.wears, t) != UINT32_MAX;
    GroomHairs some = open_of(&own, all_hairs, with);
    const GroomHairs *h = &some;
    const size_t n = h->wide.n;
    Work w = {.h = h, .seed = with->seed, .coat = with->coat, .fur = with->fur};
    SIZED(&own, w.long_, n);
    SIZED(&own, w.bends, n);
    SIZED(&own, w.way, n);
    SIZED(&own, w.tip, n);
    share(n, 1024, with->threads, look_some, &w);
    w.curly = groom_curls(h) > 0.5f;
    let_go(&own, &some, &w, with->tris);
    for (size_t i = 0; i < some.lock.n; i++) w.locks |= of_lock(&some, i);
    size_t alone = 0;
    double each = 0., mean = 0., all_ = 0., thick = 0.;
    for (uint32_t i = 0; i < n; i++) { alone += alone_takes(&w, i); mean += (double)AT(w.long_, i) / (double)n; thick += (double)AT(h->wide, i); }
    w.usual = (float)mean;
    for (size_t i = 0; i < n; i++) { const double x = share_of(&w, i); each += 2. * (double)segs_as(AT(w.long_, i), AT(w.bends, i)) * x; all_ += x; }
    each /= all_;
    Ids single = {0}, hue = {0};
    const bool all_alone = alone <= with->tris;
    size_t many = between(place((double)with->tris * 0.95 / each), 1, n);
    for (int turn = 0; turn < 6 && !all_alone; turn++) {
        // The longest of its hairs say how often a strip bends, so all of them may take more than was thought.
        w.cards.n = 0;
        w.mixed = mix(0.4f, 1.f, ease(((float)(thick / (double)many) / w.usual - 0.5f) / 1.5f));
        share_out(&own, &w, many, with->threads);
        share(w.cards.n, 64, with->threads, shape_some, &w);
        size_t takes = loose_of(&own, &w, with->tris / (h->fade.n ? 5 : 6));
        for (size_t i = 0; i < w.cards.n; i++) if (!AT(w.cards, i).loose) takes += 2 * AT(w.cards, i).segs;
        if (takes <= with->tris || many == 1) break;
        many = most_of(place((double)many * 0.99 * (double)with->tris / (double)takes), 1);
    }
    if (all_alone) for (uint32_t i = 0; i < n; i++) PUSH(&own, single, i);
    size_t kept = 0;
    for (size_t i = 0; i < w.cards.n; i++) {
        const Card c = AT(w.cards, i);
        if (c.loose) for (uint32_t q = 0; q < c.n; q++) PUSH(&own, single, AT(w.own, c.first + q));
        else AT(w.cards, kept++) = c;
    }
    w.cards.n = kept;
    out.cards = kept + single.n;
    // Many strips one over the other are open each, and what lies under is seen through them, in its shade: that is hair. Few are to hide the skin alone.
    for (int of = 0; of < 2; of++) {
        GroomHairs on = {.n = 1};
        double area = 0.;
        for (size_t i = 0; i < kept; i++) {
            const Card *c = &AT(w.cards, i);
            if (c->long_one != (of == 1) || !filled(&w, c)) continue;
            area += 2. * (double)(c->half[0] * c->long_);
            for (uint32_t q = 0; q < c->n; q++) { PUSH(&own, on.at, AT(h->at, (size_t)AT(w.own, c->first + q) * h->n)); PUSH(&own, on.wide, 0.f); }
        }
        w.full[of] = on.wide.n ? withinf((float)((double)OVER_ * skin_of(&own, &on, 0.01f) / most(area, 1e-9)), 0.26f, 0.62f) : FULL_;
    }
    GroomSpots spots = {0};
    const bool tall = mean > 0.022;
    if (kept) {
        // Strips of locks have pictures of their own: of all in one the short ones, which are many, take nearly all.
        for (int of = 0; of < 2; of++) {
            Whats all = {0};
            Ids these = {0}, to = {0}, midst = {0}, now = {0};
            for (uint32_t i = 0; i < kept; i++) if (AT(w.cards, i).long_one == (of == 1)) { What x; memcpy(x.is, AT(w.cards, i).what, sizeof x.is); PUSH(&own, all, x); PUSH(&own, these, i); }
            if (!all.n) continue;
            const size_t most_ = of ? these.n * 2 > kept ? 2 * LOCK_TILES : LOCK_TILES : w.locks ? between(these.n * 2 * BESIDE_TILES / kept, 8, BESIDE_TILES) : tall ? LONG_TILES : SHORT_TILES;
            kinds(&own, &all, most_, with->threads, &to, &midst);
            // The fewer pictures there are the larger each is, and the more pixels a hair has across. As few as hold its colours hardly worse: a coat of many needs them all.
            const float worst = mostf(0.04f, 1.25f * astray(&all, &to, &midst));
            for (int part = 0; w.fur && part < 2; part++) {
                Ids to_ = {0}, midst_ = {0};
                kinds(&own, &all, most_of(most_ * (part ? 7 : of || w.locks || tall ? 5 : 4) / 10, 5), with->threads, &to_, &midst_);
                if (astray(&all, &to_, &midst_) > worst) continue;
                to = to_; midst = midst_;
                break;
            }
            SIZED(&own, now, midst.n);
            for (size_t t = 0; t < midst.n; t++) if (AT(midst, t) != UINT32_MAX) { AT(now, t) = (uint32_t)w.tiles.n; PUSH(&own, w.tiles, AT(these, AT(midst, t))); }
            for (size_t i = 0; i < these.n; i++) AT(w.cards, AT(these, i)).tile = AT(now, AT(to, i));
        }
    }
    // Each as large on it as it is, large ones a little less: on a wide one a hair would be thinner than a pixel, and drawn with thick blunt ends.
    const float along = w.fur ? 0.7f : 1.f;
    for (float fine = w.fur ? 6.f : 1.6f;; fine *= 0.96f) {
        spots.n = 0;
        size_t sum = 0;
        for (size_t t = 0; t < w.tiles.n; t++) {
            const Card *c = &AT(w.cards, AT(w.tiles, t));
            // Long hair runs down its strip: across it a hair is to be thin, along it there is less to see.
            const size_t wide_ = filled(&w, c) ? between(place((double)(fine * 1e4f * 2.f * c->half[0])), 48, 640) : h->lock.n ? between(place((double)(fine * 0.8e4f * 2.f * c->half[0])), 40, 400) : between(place((double)(fine * 90.f * powf(2.f * c->half[0] / 0.003f, 0.75f))), 40, 400), high = filled(&w, c) ? between(place((double)(along * fine * 2.8e3f * (c->long_ + c->before))), 100, 900) : h->lock.n ? between(place((double)(along * fine * 5e3f * (c->long_ + c->before))), 60, 900) : between(place((double)(along * fine * 280.f * powf((c->long_ + c->before) / 0.012f, 0.6f))), 100, 900);
            sum += (wide_ + 2 * RIM) * (high + 2 * RIM);
            PUSH(&own, spots, ((GroomSpot){0, 0, wide_ + 2 * RIM, high + 2 * RIM, 0}));
        }
        for (size_t t = 0; t < wool.sheets.n; t++) { const GroomSheet *s = &AT(wool.sheets, t); sum += s->wide * s->high; PUSH(&own, spots, ((GroomSpot){0, 0, s->wide, s->high, 0})); }
        if (single.n) PUSH(&own, spots, ((GroomSpot){0, 0, HUES_WIDE, HUES_HIGH, 0}));
        if (sum <= (size_t)2048 * 2048 && groom_room(&spots) <= 2048) break;
    }
    for (size_t t = 0; t < w.tiles.n; t++) PUSH(&own, w.sheets, groom_sheet_new(&own, AT(spots, t).wide, AT(spots, t).high));
    share(w.tiles.n, 1, with->threads, draw_some, &w);
    for (size_t t = 0; t < wool.sheets.n; t++) PUSH(&own, w.sheets, AT(wool.sheets, t));
    if (single.n) { PUSH(&own, w.sheets, hues_of(&own, &w, single, with->threads, &hue)); }
    out.side = groom_room(&spots);
    GroomSheet sheet = groom_sheet_new(&own, out.side, out.side);
    for (size_t t = 0; t < spots.n; t++) groom_sheet_put(&sheet, &AT(w.sheets, t), &AT(spots, t));
    out.files = groom_sheet_pictures(m, &sheet, with->threads);
    if (with->skin && w.cards.n) {
        const Tri3s tris = mesh_tri3s(&own, with->skin->at, with->skin->corners);
        const Bvh tree = bvh_on(&own, tris, with->threads);
        share(w.cards.n, 64, with->threads, raise_some, &(Raise){&w, &tree, &tris});
    }
    lay(m, &w, &spots, with->tris, &out);
    double strips = 0., hair = 0.;
    for (size_t i = 0; i < kept; i++) strips += 2. * (double)AT(w.cards, i).spread * (double)AT(w.cards, i).long_;
    for (size_t i = 0; i < all_hairs->wide.n; i++) hair += (double)AT(all_hairs->wide, i) * (double)groom_long(SPAN(all_hairs->at, i * all_hairs->n, all_hairs->n), all_hairs->n);
    const double skin = most(skin_of(&own, all_hairs, mostf(0.7f * (float)mean, 1e-4f)), 1e-12);
    if (hair * (double)mostf(all_hairs->full, 1.f) > skin) out.covers = (float)(strips / skin) * (w.locks ? 1.25f : 1.f);      // there one is as wide as most of its hairs lie, elsewhere as all do
    for (size_t i = 0; i < single.n; i++) if (out.tris.n + alone_takes(&w, AT(single, i)) <= with->tris) sliver(m, &w, AT(single, i), AT(hue, i), &AT(spots, spots.n - 1), &out);
    if (wool.sheets.n) groom_wool_lay(m, &wool, &spots, w.tiles.n, with->seed, &out);
    mem_close(&own);
    return out;
}
