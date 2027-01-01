// The strips of a coat grown by a maker's own numbers (own.h), made from its own strands, and of lines that are hairs themselves. No layers lie under them:
// they are the coat. Three kinds lie over each other: wide ones of the wool close to the skin, slim ones of the long hairs over them, and few with some
// hairs each that go beyond. Each goes the way of one strand and wears the picture of strands that grow beside one like it; its points have the colour
// the coat has just there, and the picture only what one hair has more or less of it than the next.
#include "groom/strip.h"
#include "base/sort.h"

typedef enum { WOOL, GUARD, STRAY, SORTS } Sort_;
/// over: how many times over they lie on the skin; slim: how wide one of 2 cm is beside its length; part: of the triangles; fill: how much of its picture's
/// width its hairs would cover side by side; tiles: pictures at most; each: across how much of a metre a hair is drawn.
static const struct { float over, slim, part, fill; size_t tiles; size_t least_; float each, long_, turn; } OF[SORTS] = {
    [WOOL] = {1.1f, 0.28f, 0.13f, 1.15f, 14, 30, 1.3e-4f, 0.66f, 0.3f}, [GUARD] = {4.0f, 0.20f, 0.77f, 0.95f, 64, 22, 1.3e-4f, 1.f, 0.5f}, [STRAY] = {0.6f, 0.16f, 0.10f, 0.26f, 18, 6, 1.3e-4f, 1.f, 0.9f}};
static uint32_t pieces_for(float long_, float share_) { const uint32_t n = long_ < 0.008f ? 1 : long_ < 0.021f ? 2 : long_ < 0.034f ? 3 : long_ < 0.055f ? 4 : long_ < 0.09f ? 5 : PIECES; return share_ < 0.4f ? (n + 1) / 2 : n; }

/// The strands of one sort: whose they are, how long, how much skin each has for itself, how much that turns away there, and how many
/// times over they hide it.
typedef struct { Ids of; Floats long_, room, turns, hides; } Few;
typedef struct { const Groom *g; const GroomPosed *p; V3s at, up; Floats long_; GroomCells near; Few few[SORTS]; } Coat_;
static float wide_for(const Few *f, size_t i, float slim) { return mostf(slim * 0.02f * powf(AT(f->long_, i) / 0.02f, AT(f->long_, i) < 0.02f ? 0.9f : 0.5f), 4e-4f) / (1.f + 0.35f * AT(f->turns, i)); }
#define MORE 2.6f
/// Short hair has less to hide the skin with, and long hair falls apart into strips where few lie over each other.
/// more: so many times as many of those where there are triangles for it.
static float layers_for(float long_, float more) { const float by = long_ / 0.017f; return withinf(mostf(powf(by, -0.25f), powf(by, 0.4f)), 1.f, 1.5f) * mix(1.f, more, ease((long_ - 0.02f) / 0.03f)); }
/// How many strips each strand is to have at such a width: a share of one.
static float share_for(const Few *f, size_t i, float slim, float over_, float more) { return AT(f->room, i) * over_ * layers_for(AT(f->long_, i), more) * (1.f + 1.3f * AT(f->turns, i)) / (wide_for(f, i, slim) * mostf(AT(f->long_, i), 1e-4f)); }
static double tris_for(const Few *f, float slim, float over_, float more, float share_) {
    double all = 0.;
    for (size_t i = 0; i < f->of.n; i++) all += (double)(leastf(share_for(f, i, slim, over_, more), 1.f) * 2.f * (float)pieces_for(AT(f->long_, i), share_));
    return all;
}
static V3 place_on(const V3 *l, size_t n, float u) { const Along x = along_of(withinf(u, 0.f, 1.f), n); return lerp(l[x.k], l[x.k + 1], x.t); }

/// One for each line, as wide as it is, solid; and where there are triangles for it one across that, or a whisker is not there for whom sees it edge on.
GroomStrips groom_lone(Mem *m, const Groom *g, const GroomPosed *p, size_t tris) {
    GroomStrips out = {0};
    const size_t every = most_of((g->roots.n * 2 * PIECES + tris - 1) / most_of(tris, 1), 1);
    const int turns = g->roots.n * 4 * PIECES <= tris ? 2 : 1;
    for (uint32_t i = 0; i < g->roots.n; i += (uint32_t)every) for (int turn = 0; turn < turns; turn++) {
        GroomStrip s = {.rows = 0, .pieces = PIECES, .n_hairs = 1};
        const V3 *l = SPAN(p->at, (size_t)i * p->n, p->n);
        Ids own = {0};
        PUSH(m, own, i);
        s.hairs = own.p;
        for (size_t j = 0; j <= PIECES; j++) {
            const float v = (float)j / (float)PIECES;
            s.line[j] = place_on(l, p->n, v);
            // No slimmer than shows from half a metre.
            s.wide[j] = mostf(AT(g->roots, i).wide * g->style.wide * 1e-6f, 1.1e-4f) * (1.f - 0.6f * v);
            s.of[j] = (GroomFollows){i, v};
        }
        for (size_t j = 0; j <= PIECES; j++) {
            const V3 way = way_of(s.line, j, PIECES + 1), ground = v3(0.f, 0.f, 1.f), side = cross(way, ground), flat = len(side) > 1e-4f ? unit(side) : unit(cross(way, v3(1.f, 0.f, 0.f)));
            s.side[j] = turn ? unit(cross(flat, way)) : flat;
            const V3 up = cross(flat, way);
            s.up[j] = unit(add(mul(dot(up, ground) < 0.f ? mul(up, -1.f) : up, 0.12f), mul(ground, 0.88f)));
        }
        if (i < g->tones.n) s.tone = AT(g->tones, i);
        PUSH(m, out, s);
    }
    return out;
}

// ---- what there is of it
static Coat_ coat_of(Mem *m, const Groom *g, const GroomPosed *p) {
    Coat_ c = {.g = g, .p = p};
    const size_t all = g->roots.n;
    float mean = 0.f;
    SIZED(m, c.at, all);
    SIZED(m, c.up, all);
    SIZED(m, c.long_, all);
    for (size_t i = 0; i < all; i++) {
        const GroomRoot *r = &AT(g->roots, i);
        float l = 0.f;
        for (int k = 0; k < 3; k++) l += r->w[k] * AT(g->tie, r->by[k]).c[2];
        AT(c.at, i) = r->at;
        AT(c.up, i) = unit(v4_way(&AT(p->ground, (size_t)r->by[0] * p->n)));
        AT(c.long_, i) = l;
        mean += l / (float)all;
        if (!(l > 2e-4f)) continue;
        // Those that stray are long hairs too: a coat with none of them set apart has as much of an outline.
        PUSH(m, c.few[r->under ? WOOL : GUARD].of, (uint32_t)i);
        if (!r->under) PUSH(m, c.few[STRAY].of, (uint32_t)i);
    }
    c.near = groom_cells(m, c.at.p, all, withinf(0.12f * mean, 6e-4f, 0.02f));
    const float cell = withinf(0.35f * mean, 1e-3f, 0.05f);
    for (int s = 0; s < SORTS; s++) {
        Few *f = &c.few[s];
        const size_t n = f->of.n;
        SIZED(m, f->long_, n);
        SIZED(m, f->room, n);
        SIZED(m, f->turns, n);
        SIZED(m, f->hides, n);
        Mem own;
        mem_open(&own);
        V3s at = {0};
        for (size_t i = 0; i < n; i++) { PUSH(&own, at, AT(c.at, AT(f->of, i))); AT(f->long_, i) = AT(c.long_, AT(f->of, i)) * OF[s].long_; }
        // The skin is some two thirds of the cells it goes through; what is in one has its room among them.
        const GroomCells in = groom_cells(&own, at.p, n, cell);
        Ids order = {0};
        for (uint32_t k = 0; k + 1 < in.in.start.n; k++) {
            const uint32_t *of = heap_at(&in.in, k);
            const size_t some = heap_n(&in.in, k);
            V3 sum = {{0.f, 0.f, 0.f}};
            float hairs = 0.f;
            for (size_t i = 0; i < some; i++) { const uint32_t r = AT(f->of, of[i]); sum = add(sum, AT(c.up, r)); hairs += AT(c.long_, r) * 2e-6f * g->style.wide * AT(g->roots, r).wide; }
            for (size_t i = 0; i < some; i++) {
                AT(f->room, of[i]) = cell * cell / 1.5f / (float)some;
                AT(f->turns, of[i]) = ease(6.f * (1.f - len(sum) / (float)some));
                AT(f->hides, of[i]) = hairs / (cell * cell / 1.5f);
                PUSH(&own, order, of[i]);
            }
        }
        // In the order of the cells, so that one after another they are beside each other.
        Few sorted = {0};
        for (size_t i = 0; i < n; i++) { const uint32_t k = AT(order, i); PUSH(m, sorted.of, AT(f->of, k)); PUSH(m, sorted.long_, AT(f->long_, k)); PUSH(m, sorted.room, AT(f->room, k)); PUSH(m, sorted.turns, AT(f->turns, k)); PUSH(m, sorted.hides, AT(f->hides, k)); }
        *f = sorted;
        mem_close(&own);
    }
    return c;
}
/// Strands that grow within so far of a place, on the side of the skin that faces as it does.
static void beside(Mem *m, const Coat_ *c, V3 p, V3 up, float far, Ids *out) {
    const float cell = c->near.cell;
    int32_t lo[3], hi[3];
    cell_key(sub(p, v3(far, far, far)), cell, lo);
    cell_key(add(p, v3(far, far, far)), cell, hi);
    out->n = 0;
    for (int32_t z = lo[2]; z <= hi[2]; z++) for (int32_t y = lo[1]; y <= hi[1]; y++) for (int32_t x = lo[0]; x <= hi[0]; x++) {
        const uint32_t k = map_get(&c->near.at, (uint32_t)x, (uint32_t)y, (uint32_t)z);
        if (k == UINT32_MAX) continue;
        const uint32_t *in = heap_at(&c->near.in, k);
        for (size_t i = 0, n = heap_n(&c->near.in, k); i < n; i++) if (len(sub(AT(c->at, in[i]), p)) < far && dot(AT(c->up, in[i]), up) > 0.2f) PUSH(m, *out, in[i]);
    }
}

// ---- where each lies
/// One on its way: the strand it goes by, how wide it is, and its line, sides and ways out at each of that strand's points.
typedef struct { uint32_t of; Sort_ sort; float half, long_, turns, fill; } Lead;
LIST(Lead, Leads);
typedef struct { const V3 *line; V3s side, up; } Frame;
static Frame frame_of(Mem *m, const Coat_ *c, const Lead *l, const V3 *line) {
    const size_t n = c->p->n;
    const GroomRoot *r = &AT(c->g->roots, l->of);
    const float turn = OF[l->sort].turn * (luck_of(c->g->seed, l->of, 121) - 0.5f);
    Frame f = {.line = line};
    SIZED(m, f.side, n);
    SIZED(m, f.up, n);
    for (size_t j = 0; j < n; j++) {
        V3 ground = {{0.f, 0.f, 0.f}};
        for (int k = 0; k < 3; k++) ground = add(ground, mul(v4_way(&AT(c->p->ground, (size_t)r->by[k] * n + j)), r->w[k]));
        ground = unit(ground);
        const V3 way = way_of(line, j, n);
        V3 side = cross(way, ground);
        side = len(side) > 1e-4f ? unit(side) : unit(cross(way, fabsf(way.c[2]) < 0.8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f)));
        AT(f.side, j) = unit(add(mul(side, cosf(turn)), mul(cross(side, way), sinf(turn))));
        // Light runs over it as over the body it lies on.
        const V3 up = cross(AT(f.side, j), way);
        AT(f.up, j) = unit(add(mul(dot(up, ground) < 0.f ? mul(up, -1.f) : up, 0.10f), mul(ground, 0.90f)));
    }
    return f;
}
/// A groom of those strands alone that strips go by, each as long as the longest of its sort.
static Groom led_by(Mem *m, const Groom *g, const Leads *of) {
    Groom o = *g;
    o.roots = (GroomRoots){0};
    o.tones = o.tips = (V3s){0};
    for (size_t i = 0; i < of->n; i++) {
        GroomRoot r = AT(g->roots, AT(*of, i).of);
        r.under = AT(*of, i).sort == WOOL;
        r.loose = AT(*of, i).sort == STRAY && luck_of(g->seed, AT(*of, i).of, 124) < 0.5f;
        r.long_ = OF[AT(*of, i).sort].long_;
        PUSH(m, o.roots, r);
    }
    return o;
}
/// Which of the strands strips go by, for so many triangles; the widest a strip had to be beside what it should be goes to `wider`.
static Leads leads_of(Mem *m, const Coat_ *c, double tris, float share_, float wider[SORTS]) {
    Leads out = {0};
    double left = tris;
    // From afar fewer lie over each other, and what goes beyond is not seen.
    const float thin = withinf(sqrtf(share_), 0.5f, 1.f);
    for (int s = 0; s < SORTS; s++) {
        const Few *f = &c->few[s];
        wider[s] = 1.f;
        if (!f->of.n || (s == STRAY && share_ < 0.2f)) continue;
        const float over_ = OF[s].over * thin;
        // As slim as the triangles are enough for; where there are more than it takes, slimmer and closer.
        const double mine = tris * (double)OF[s].part;
        float lo = 0.6f * OF[s].slim, hi = 60.f, more = 1.f;
        if (tris_for(f, lo, over_, 1.f, share_) > mine) for (int t = 0; t < 26; t++) { const float mid = sqrtf(lo * hi); if (tris_for(f, mid, over_, 1.f, share_) > mine) lo = mid; else hi = mid; } else {
            hi = lo;
            float none = 1.f, all = MORE;
            if (tris_for(f, hi, over_, all, share_) <= mine) none = all; else for (int t = 0; t < 12; t++) { const float mid = 0.5f * (none + all); if (tris_for(f, hi, over_, mid, share_) > mine) all = mid; else none = mid; }
            more = none;
        }
        wider[s] = hi / OF[s].slim;
        // From cell to cell, one wherever their shares come to one: as even as can be, where luck would leave the skin bare here and heap them there.
        float owed = 0.5f;
        for (size_t i = 0; i < f->of.n; i++) {
            const float much = share_for(f, i, hi, over_, more);
            if ((owed += leastf(much, 1.f)) < 1.f) continue;
            owed -= 1.f;
            const uint32_t pieces = pieces_for(AT(f->long_, i), share_);
            if ((left -= 2. * (double)pieces) < -0.02 * tris) break;
            // Where there is less than one for each strand they are wider, and all of it is under them still.
            PUSH(m, out, ((Lead){AT(f->of, i), (Sort_)s, 0.5f * leastf(wide_for(f, i, hi) * mostf(much, 1.f), 0.9f * AT(f->long_, i)), AT(f->long_, i), AT(f->turns, i), OF[s].fill * withinf(AT(f->hides, i) / 1.6f, 0.45f, 1.f) * (0.5f + 0.5f * ease((AT(f->long_, i) - 0.003f) / 0.006f))}));
        }
    }
    return out;
}

// ---- what of it cannot look as it should
/// Where skin is seen between hairs that stand as close as anywhere: how much of what is longer than a few millimetres, how little is over it there, and the
/// middle of the largest such place. thin: over how much of the skin, m2, out of `all`; edge: how much of that lies where the skin turns away.
typedef struct { float thin, all, edge, hides; V3 at; } Bared;
static Bared bared(const Coat_ *c) {
    enum { BARE = 70 };                                         // hundredths of the skin its hairs cover side by side: fewer, and it is hairs on skin
    Bared o = {0};
    Mem own;
    mem_open(&own);
    float mean = 0.f;
    const size_t all = c->at.n;
    for (size_t i = 0; i < all; i++) mean += AT(c->long_, i) / (float)all;
    const float cell = withinf(0.5f * mean, 2e-3f, 0.05f), skin = cell * cell / 1.5f;
    const GroomCells in = groom_cells(&own, c->at.p, all, cell);
    typedef struct { float many, hides, long_, turns; V3 at; } Place;
    LIST(Place, Places);
    Places places = {0};
    Keyeds many = {0}, spare = {0};
    for (uint32_t k = 0; k + 1 < in.in.start.n; k++) {
        const uint32_t *of = heap_at(&in.in, k);
        const size_t some = heap_n(&in.in, k);
        if (!some) continue;
        Place p = {.many = (float)some};
        V3 up = {{0.f, 0.f, 0.f}};
        const float by = 1.f / (float)some;
        for (size_t i = 0; i < some; i++) {
            const float l = AT(c->long_, of[i]);
            p.hides += l * 2e-6f * c->g->style.wide * AT(c->g->roots, of[i]).wide / skin;
            p.long_ += l * by;
            p.at = add(p.at, mul(AT(c->at, of[i]), by));
            up = add(up, mul(AT(c->up, of[i]), by));
        }
        p.turns = ease(6.f * (1.f - len(up)));
        PUSH(&own, many, (Keyed){key_of(p.many), (uint32_t)places.n});
        PUSH(&own, places, p);
    }
    if (places.n > 8) {
        sort_keyed(&own, &many, &spare, 1);
        // As close as hair usually stands on it: where a maker asked for less there is less.
        const float usual = AT(places, AT(many, many.n / 2).v).many;
        V3s at = {0};
        for (size_t i = 0; i < places.n; i++) {
            const Place *p = &AT(places, i);
            o.all += skin;
            if (!(p->hides * 100.f < (float)BARE) || p->long_ < 5e-3f || p->many < 0.6f * usual) continue;
            o.thin += skin;
            o.edge += skin * p->turns;
            o.hides += p->hides;
            PUSH(&own, at, p->at);
        }
        if (at.n) {
            // The place with the most of them about it.
            size_t best = 0;
            o.hides /= (float)at.n;
            for (size_t i = 0; i < at.n; i += most_of(at.n / 200, 1)) { size_t near = 0; for (size_t j = 0; j < at.n; j++) near += len(sub(AT(at, j), AT(at, i))) < 6.f * cell; if (near > best) { best = near; o.at = AT(at, i); } }
        }
    }
    mem_close(&own);
    return o;
}
/// How far off a picture whose dots are so large is as sharp as what sees it: 1080 dots high through a lens of 50 mm.
static float sharp_from(float dot_) { return dot_ * 1080.f * 50.f / 36.f; }
static void noted(Mem *m, const Coat_ *c, const Leads *l, double said, float wider, bool *few, Words *notes) {
    enum { NEAR_ = 40 };                                        // centimetres from which it is to hold
    const char *what = c->g->mat;
    const double own = tris_for(&c->few[GUARD], OF[GUARD].slim, OF[GUARD].over, 1.f, 1.f) / (double)OF[GUARD].part;
    // The longest there is much of, and what one dot of its picture is of it.
    Keyeds order = {0}, spare = {0};
    for (uint32_t i = 0; i < l->n; i++) if (AT(*l, i).sort != STRAY) PUSH(m, order, (Keyed){key_of(AT(*l, i).long_), i});
    if (order.n) {
        sort_keyed(m, &order, &spare, 1);
        // Strips of hair some millimetres long lie flat on what is under them: however wide, they are not seen one by one. By how much of the coat each
        // covers, not by how many there are: a face of short hair has as many as a body of long.
        float all = 0.f, stood = 0.f;
        for (size_t i = 0; i < order.n; i++) { const Lead *a = &AT(*l, AT(order, i).v); const float covers = a->half * a->long_; all += covers; stood += covers * ease((a->long_ - 0.006f) / 0.009f); }
        const float stands = stood / mostf(all, 1e-12f), seen = wider * stands;
        *few = seen > 1.6f;
        if (*few)
            PUSH(m, *notes, rig_words(m, "%s: %.0f triangles are few for so much coat: each strip is %.1f times as wide as its hair asks and shows by itself from nearer than %.1f m; tris=%.0f mends it", what, said, (double)wider, (double)NEAR_ / 100. * (double)seen, ceil(own * (double)stands / 1.25 / 10000.) * 10000.));
        const Lead *a = &AT(*l, AT(order, order.n - 1 - order.n / 20).v);
        const float from = mostf(sharp_from(a->long_ / (a->long_ > 0.032f ? 512.f : 256.f)) / 2.f, sharp_from(2.f * a->half / 120.f));
        if (from > 2.f * (float)NEAR_ / 100.f) PUSH(m, *notes, rig_words(m, "%s: hair %.0f cm long is wider or longer than a strip's picture is fine: it is blurred from nearer than %.1f m; a higher tris= makes them slimmer, and by the strand (cards=False, or the groom beside it in Unreal) it holds", what, (double)a->long_ * 100., (double)from));
    }
    const Bared b = bared(c);
    if (b.thin > 0.04f * b.all)
        PUSH(m, *notes, rig_words(m, "%s: skin shows through %.0f%% of it%s, most about (%.2f, %.2f, %.2f), where its hairs cover %.0f%% of what is under them: %.1f times the `density` or as much longer hair there mends it, or strands=%.0f for all of it", what,
            (double)(100.f * b.thin / b.all), b.edge > 0.6f * b.thin ? ", at its edges" : "", (double)b.at.c[0], (double)b.at.c[1], (double)b.at.c[2], (double)(100.f * b.hides), (double)(1.2f / mostf(b.hides, 0.05f)), ceil((double)c->g->roots.n * (double)(1.2f / mostf(b.hides, 0.05f)) / 10000.) * 10000.));
}

// ---- pictures
enum { LIKE = 5 };
/// What a picture is of: how long its strip, how wide, how its hair hangs together, how much it curls and how close it stands.
typedef struct { uint32_t lead; float like[LIKE]; } Drawn;
LIST(Drawn, Drawns);
static void like_of(const Coat_ *c, const Lead *l, float out[LIKE]) {
    const GroomRoot *r = &AT(c->g->roots, l->of);
    V3 own = {{0.f, 0.f, 0.f}};
    for (int k = 0; k < 3; k++) own = add(own, mul(AT(c->g->own, r->by[k]), r->w[k]));
    out[0] = 1.6f * logf(l->long_ / 0.02f);
    out[1] = 0.8f * logf(l->half / 0.002f);
    out[2] = 1.4f * own.c[0];
    out[3] = 2.5f * own.c[1];
    out[4] = 1.5f * l->fill / OF[l->sort].fill;
}
static float far_of(const float a[LIKE], const float b[LIKE]) { float s = 0.f; for (int k = 0; k < LIKE; k++) s += sq(a[k] - b[k]); return s; }
/// So many of one sort that between them are like all: each next the one least like those before it, and the rest by luck, where all are alike.
static void picked(Mem *m, const Coat_ *c, const Leads *l, Sort_ sort, Drawns *out) {
    Mem own;
    mem_open(&own);
    LIST(uint32_t, Some);
    Some some = {0};
    for (uint32_t i = 0; i < l->n; i++) if (AT(*l, i).sort == sort) PUSH(&own, some, i);
    const size_t n = some.n, many = least_of(OF[sort].tiles, n);
    if (n) {
        // Of up to 4000, evenly.
        Drawns all = {0};
        Floats far = {0};
        for (size_t i = 0; i < n; i += most_of(n / 4000, 1)) { Drawn d = {.lead = AT(some, i)}; like_of(c, &AT(*l, d.lead), d.like); PUSH(&own, all, d); }
        SIZED(&own, far, all.n);
        FILL(far, FLT_MAX);
        size_t at = all.n / 2;
        for (size_t k = 0; k < many; k++) {
            const Drawn one = AT(all, at);
            PUSH(m, *out, one);
            float most_ = -1.f;
            for (size_t i = 0; i < all.n; i++) { AT(far, i) = leastf(AT(far, i), i == at ? -1.f : far_of(AT(all, i).like, one.like)); if (AT(far, i) > most_) { most_ = AT(far, i); at = i; } }
            // A third of them for what is rare, the others for what there is most of.
            if (k * 3 > many) at = least_of(of_many(luck_of(c->g->seed, (uint32_t)k, 125), all.n), all.n - 1);
        }
    }
    mem_close(&own);
}
/// Which picture suits one: by luck one of the few most like it.
static uint32_t suits(const Coat_ *c, const Lead *l, const Drawns *of, size_t first, size_t many) {
    enum { FEW = 6 };
    struct { float far; uint32_t i; } best[FEW];
    size_t n = 0, some = 0;
    float like[LIKE];
    like_of(c, l, like);
    for (size_t i = first; i < first + many; i++) {
        const float far = far_of(like, AT(*of, i).like);
        size_t j = n;
        while (j && best[j - 1].far > far) j--;
        if (j >= FEW) continue;
        if (n < FEW) n++;
        for (size_t k = n - 1; k > j; k--) best[k] = best[k - 1];
        best[j].far = far;
        best[j].i = (uint32_t)i;
    }
    if (!n) give_up("a strip with no picture");
    for (size_t j = 0; j < n; j++) some += best[j].far < best[0].far + 0.12f;
    return best[least_of(of_many(luck_of(c->g->seed, l->of, 91), some), some - 1)].i;
}


enum { STEPS = 24, BINS = 9 };
typedef struct { uint32_t i; float out, half, x[STEPS + 1], v[STEPS + 1]; V3 color[STEPS + 1], glow[STEPS + 1]; } Hair_;
LIST(Hair_, Hairs);
/// The strands a picture shows: as many of its sort as fill it, those that grow nearest, from one side of the strip to the other.
static void shown_by(Mem *m, const Coat_ *c, const Lead *l, const V3 *line, Ids *out) {
    Mem own;
    mem_open(&own);
    const V3 root = AT(c->at, l->of), up = AT(c->up, l->of), side = cross(unit(flat_on(sub(line[c->p->n / 3], line[0]), up)), up);
    const size_t want = between(place((double)(l->fill * 2.f * l->half / OF[l->sort].each)), OF[l->sort].least_, 60);
    Ids near = {0};
    Keyeds in = {0}, spare = {0};
    float far = l->half;
    for (int t = 0; t < 8 && in.n < want; t++, far *= 1.4f) {
        beside(&own, c, root, up, far, &near);
        in.n = 0;
        for (size_t i = 0; i < near.n; i++) if (AT(c->g->roots, AT(near, i)).under == (l->sort == WOOL)) PUSH(&own, in, (Keyed){key_of(len(sub(AT(c->at, AT(near, i)), root))), AT(near, i)});
    }
    sort_keyed(&own, &in, &spare, 1);
    in.n = least_of(want, in.n);
    for (size_t i = 0; i < in.n; i++) AT(in, i).key = key_of(dot(sub(AT(c->at, AT(in, i).v), root), side));
    sort_keyed(&own, &in, &spare, 1);
    if (!in.n) PUSH(m, *out, l->of);
    for (size_t i = 0; i < in.n; i++) PUSH(m, *out, AT(in, i).v);
    mem_close(&own);
}
/// Those strands over their strip, seen from out of it. Its colours are what each hair has more or less than all of them have there, times `light`: the
/// coat's own colour is in the strip's points.
static GroomSheet drawn_of(Mem *m, const Coat_ *c, const Lead *l, const V3 *line, Ids which, const V3 *lines, float light, size_t wide_, size_t high) {
    const Groom *g = c->g;
    const size_t n = c->p->n, many = which.n;
    const uint32_t seed = g->seed ^ (l->of * 2654435761u);
    const float w = (float)wide_, h = (float)high, rough = groom_rough(g), whole_ = mostf(groom_long(line, n), 1e-6f);
    GroomSheet out = groom_sheet_new(m, wide_, high);
    out.long_ = whole_ / h / (2.f * l->half / (0.94f * w));
    Mem own;
    mem_open(&own);
    const Frame f = frame_of(&own, c, l, line);
    Hairs hairs = {0};
    SIZED(&own, hairs, many);
    V3 all[STEPS + 1] = {0};
    for (size_t i = 0; i < many; i++) {
        Hair_ *a = &AT(hairs, i);
        const V3 *hair = lines + i * n;
        // Side by side as they grow, evenly: how each goes on from there is its own. They do not all end where it does, or each strip ends in a tuft.
        const float long_ = leastf(groom_long(hair, n) / whole_, 1.f) * mix(0.62f, 1.f, sqrtf(luck_of(seed, AT(which, i), 99))), begin = 0.34f * luck_of(seed, AT(which, i), 97), from = many > 1 ? 2.f * ((float)i + luck_of(seed, AT(which, i), 98)) / (float)many - 1.f : 0.f;
        const GroomTint tint = groom_tint(g, AT(which, i));
        a->i = AT(which, i);
        for (size_t j = 0; j <= STEPS; j++) {
            const float u = (float)j / (float)STEPS;
            const Along on = along_of(u * long_, n);
            const V3 q = sub(sub(place_on(hair, n, u), hair[0]), sub(lerp(line[on.k], line[on.k + 1], on.t), line[0]));
            a->x[j] = from + dot(q, lerp(AT(f.side, on.k), AT(f.side, on.k + 1), on.t)) / l->half;
            a->v[j] = begin + (1.f - begin) * u * long_;
            if (j == STEPS / 2) a->out = dot(q, AT(f.up, on.k));
            a->color[j] = groom_look_at(&g->look, &tint, u, &a->glow[j]);
            all[j] = add(all[j], mul(a->color[j], 1.f / (float)many));
        }
    }
    // Hairs go their own ways off a strip: each part of it is as wide as they are spread there, and none is cut off along its side.
    float lies[BINS + 1][2];
    for (size_t b = 0; b <= BINS; b++) {
        float sum = 0.f, far = 0.f, some = 0.f;
        for (int t = 0; t < 2; t++) {
            const float mid = some > 0.f ? sum / some : 0.f;
            for (size_t i = 0; i < many; i++) for (size_t j = 0; j <= STEPS; j++) {
                const Hair_ *a = &AT(hairs, i);
                if (fabsf(a->v[j] * (float)BINS - (float)b) > 0.6f) continue;
                if (!t) { sum += a->x[j]; some += 1.f; } else far += sq(a->x[j] - mid);
            }
        }
        if (some < 1.f && b) { memcpy(lies[b], lies[b - 1], sizeof lies[b]); continue; }
        lies[b][0] = some > 0.f ? sum / some : 0.f;
        lies[b][1] = mostf(some > 0.f ? 1.6f * sqrtf(far / some) : 1.f, 1.f);
    }
    Keyeds order = {0}, spare = {0};
    for (uint32_t i = 0; i < many; i++) PUSH(&own, order, (Keyed){key_of(AT(hairs, i).out), i});
    sort_keyed(&own, &order, &spare, 1);
    const float each = l->fill * 0.94f * w / (2.f * (float)many);
    for (size_t o = 0; o < many; o++) {
        const Hair_ *a = &AT(hairs, AT(order, o).v);
#define OWN(k) luck_of(seed, a->i, k)
        // The deepest are drawn first, and are darker; all are at their roots, among the others.
        const float deep = many > 1 ? (float)o / (float)(many - 1) : 1.f, shade = mix(0.72f, 1.f, powf(deep, 0.7f)) * mix(0.90f, 1.06f, OWN(95)), half = leastf(each, 0.03f * w) * mix(0.70f, 1.30f, OWN(96)), id = OWN(93);
        V2 was = {{0.f, 0.f}};
        for (size_t j = 0; j <= STEPS; j++) {
            const float u = (float)j / (float)STEPS, y = withinf(a->v[j], 0.f, 1.f) * (float)BINS;
            const size_t b = least_of(place((double)y), BINS - 1);
            const float mid = mix(lies[b][0], lies[b + 1][0], y - (float)b), spread_ = mix(lies[b][1], lies[b + 1][1], y - (float)b);
            float x = (a->x[j] - mid) / spread_;
            const float over_ = fabsf(x) - 0.75f;
            if (over_ > 0.f) x = copysignf(0.75f + 0.25f * tanhf(over_ / 0.25f), x);
            const V2 now = {{w * (0.5f + 0.47f * x), h * a->v[j]}};
            if (j) {
                const float lit = shade * mix(l->sort == WOOL ? 0.6f : 0.8f, 1.f, ease(a->v[j] / 0.35f));
                V3 color;
                for (int k = 0; k < 3; k++) color.c[k] = leastf(light * withinf((a->color[j].c[k] + 0.01f) / (all[j].c[k] + 0.01f), 0.3f, 2.f) * mix(1.f, lit, 0.12f), 0.98f);
                const GroomInk ink = {color, a->glow[j], leastf(lit, 1.f), id, rough, 0.f, 0.f};
                groom_sheet_line(&out, was, now, half * (1.f - 0.82f * u * u), 1.f, &ink);
            }
            was = now;
        }
#undef OWN
    }
    mem_close(&own);
    groom_sheet_fill(&out);
    return out;
}

// ---- strips with all they have
/// The coat's own colour beside a place, at its root and at its tip.
static void tones_at(Mem *m, const Coat_ *c, V3 p, V3 up, float far, uint32_t usual, Ids *near, GroomTint *out) {
    const Groom *g = c->g;
    *out = (GroomTint){.bright = 1.f};
    if (!g->tones.n && !g->tips.n) return;
    near->n = 0;
    for (int t = 0; t < 3 && near->n < 3; t++, far *= 1.8f) beside(m, c, p, up, far, near);
    if (!near->n) PUSH(m, *near, usual);
    V3 root = {{0.f, 0.f, 0.f}}, tip = root;
    const float by = 1.f / (float)near->n;
    for (size_t i = 0; i < near->n; i++) {
        if (g->tones.n) root = add(root, mul(AT(g->tones, AT(*near, i)), by));
        if (g->tips.n) tip = add(tip, mul(AT(g->tips, AT(*near, i)), by));
    }
    if (g->tones.n) out->own = (RV3Opt){true, root};
    if (g->tips.n) out->tip = (RV3Opt){true, tip};
}
typedef struct { const Coat_ *c; const Leads *of; const GroomStrands *lines; const Drawns *drawn; const size_t *first; float share_, light; GroomStrip *to; } Laying;
static void lay_some(void *of, size_t from, size_t to) {
    const Laying *a = of;
    const Coat_ *c = a->c;
    const size_t n = c->p->n;
    Mem own;
    mem_open(&own);
    Ids near = {0};
    for (size_t i = from; i < to; i++) {
        const Lead *l = &AT(*a->of, i);
        const V3 *line = SPAN(a->lines->at, i * n, n);
        Mem one;
        mem_open(&one);
        const Frame f = frame_of(&one, c, l, line);
        const uint32_t pieces = pieces_for(l->long_, a->share_), lock = AT(c->g->roots, l->of).lock[1];
        GroomStrip *s = &a->to[i];
        *s = (GroomStrip){.rows = 1, .pieces = pieces, .dyed = true, .picture = suits(c, l, a->drawn, a->first[l->sort], a->first[l->sort + 1] - a->first[l->sort])};
        GroomTint tint[2];
        const V3 up = AT(c->up, l->of);
        for (int k = 0; k < 2; k++) tones_at(&own, c, add(AT(c->at, l->of), mul(AT(f.side, 0), (k ? 0.5f : -0.5f) * l->half)), up, mostf(0.6f * l->half, 0.8e-3f), l->of, &near, &tint[k]);
        const float lit = strip_bright(l->long_), dips = l->half * mostf(1.f - dot(cross(AT(f.side, n / 2), way_of(line, n / 2, n)), up), 0.f);
        for (size_t j = 0; j <= pieces; j++) {
            const float v = (float)j / (float)pieces;
            const Along x = along_of(v, n);
            const V3 out = lerp(AT(f.up, x.k), AT(f.up, x.k + 1), x.t);
            // What lies under the rest is no higher than wool is; all of them come up out of what lies under them (nap.c), or each begins with a square edge.
            const float high = nap_high(l->long_) + (l->sort == WOOL ? 0.01f : 0.02f) * l->long_ + leastf(dips, 0.08f * l->long_);
            s->line[j] = add(lerp(line[x.k], line[x.k + 1], x.t), mul(out, high * ease(v / 0.6f) - (0.09f * l->long_ + 3e-4f) * (1.f - ease(v / 0.4f))));
            s->side[j] = unit(lerp(AT(f.side, x.k), AT(f.side, x.k + 1), x.t));
            s->up[j] = unit(out);
            s->wide[j] = l->half;
            s->of[j] = (GroomFollows){lock, v};
            for (int k = 0; k < 2; k++) {
                V3 glow, color = groom_look_at(&c->g->look, &tint[k], v, &glow);
                s->tones[j][k] = mul(color, lit / a->light);
            }
        }
        mem_close(&one);
    }
    mem_close(&own);
}
typedef struct { const Coat_ *c; const Leads *of; const GroomStrands *lines, *hairs; const Drawns *drawn; const Ids *from; float light; const size_t *high; Mem *pics; GroomSheet *to; } Picturing;
static void draw_some(void *of, size_t from, size_t to) {
    const Picturing *a = of;
    const size_t n = a->c->p->n;
    for (size_t i = from; i < to; i++) {
        const uint32_t lead = AT(*a->drawn, i).lead, first = AT(*a->from, i), many = AT(*a->from, i + 1) - first;
        const Ids which = {SPAN(a->hairs->which, first, many), many, many};
        a->to[i] = drawn_of(a->pics, a->c, &AT(*a->of, lead), SPAN(a->lines->at, lead * n, n), which, SPAN(a->hairs->at, first * n, many * n), a->light, 128, a->high[i]);
    }
}
/// Its colours into its pictures: of each sort as many as before, shared out among the hues as they have strips, each hue with those it wears most.
static void in_hues(Mem *m, Mem *pics, uint32_t seed, const Drawns *drawn, const size_t *first, GroomStripsList *lods, GroomSheets *sheets, GroomHues *hues) {
    *hues = groom_hues(m, &AT(*lods, 0));
    const size_t base = sheets->n - drawn->n, many = hues->n;
    if (!many) return;
    Mem own;
    mem_open(&own);
    GroomSheets is = {0};
    Ids worn = {0}, to = {0};
    SIZED(&own, worn, many * drawn->n);
    FILL(worn, 0);
    SIZED(&own, to, many * drawn->n);
    FILL(to, UINT32_MAX);
    const GroomStrips *near = &AT(*lods, 0);
    for (size_t i = 0; i < near->n; i++) { const GroomStrip *s = &AT(*near, i); AT(worn, groom_hue_of(hues, s, luck_of(seed, (uint32_t)i, 127)) * drawn->n + s->picture)++; }
    for (int s = 0; s < SORTS; s++) {
        const size_t some = first[s + 1] - first[s];
        size_t all = 0;
        for (size_t h = 0; h < many; h++) for (size_t k = first[s]; k < first[s + 1]; k++) all += AT(worn, h * drawn->n + k);
        for (size_t h = 0; h < many && all; h++) {
            size_t mine = 0;
            for (size_t k = first[s]; k < first[s + 1]; k++) mine += AT(worn, h * drawn->n + k);
            if (!mine) continue;
            const size_t may = 1 + (some > many ? (some - many) * mine / all : 0);
            for (size_t j = 0; j < may; j++) {
                size_t best = SIZE_MAX;
                for (size_t k = first[s]; k < first[s + 1]; k++) if (AT(to, h * drawn->n + k) == UINT32_MAX && AT(worn, h * drawn->n + k) && (best == SIZE_MAX || AT(worn, h * drawn->n + k) > AT(worn, h * drawn->n + best))) best = k;
                if (best == SIZE_MAX) break;
                AT(to, h * drawn->n + best) = (uint32_t)is.n;
                PUSH(pics, is, groom_sheet_hued(pics, &AT(*sheets, base + best), &AT(*hues, h), NULL));
            }
        }
    }
    for (size_t x = 0; x < lods->n; x++) for (size_t i = 0; i < AT(*lods, x).n; i++) {
        GroomStrip *s = &AT(AT(*lods, x), i);
        const size_t h = groom_hue_of(hues, s, luck_of(seed, (uint32_t)i, 127));
        // Of those its hue has the one most like its own; where that has none of its sort, of the hue most like it that has.
        size_t best = SIZE_MAX;
        float far = FLT_MAX;
        for (int sort = 0; sort < SORTS; sort++) if (s->picture >= first[sort] && s->picture < first[sort + 1]) for (size_t t = 0; t < many; t++) for (size_t k = first[sort]; k < first[sort + 1]; k++) {
            if (AT(to, t * drawn->n + k) == UINT32_MAX) continue;
            const float d = far_of(AT(*drawn, k).like, AT(*drawn, s->picture).like) + (t == h ? 0.f : 1e3f + 1e6f * groom_hues_apart(hues, t, h));
            if (d < far) { far = d; best = AT(to, t * drawn->n + k); }
        }
        if (best == SIZE_MAX) give_up("a strip of no hue");
        s->picture = (uint32_t)best;
        for (size_t j = 0; j <= PIECES; j++) for (int k = 0; k < 2; k++) s->tones[j][k] = v3(1.f, 1.f, 1.f);
    }
    sheets->n = base;
    for (size_t i = 0; i < is.n; i++) PUSH(pics, *sheets, AT(is, i));
    mem_close(&own);
}
void groom_bunches(Mem *m, Mem *pics, const Groom *g, const GroomPosed *p, double tris, double said, Reals shares, unsigned threads, GroomStripsList *out, GroomSheets *sheets, GroomHues *hues, float *light_, bool *few, Words *notes) {
    Mem own;
    mem_open(&own);
    const Coat_ c = coat_of(&own, g, p);
    Drawns drawn = {0};
    size_t first[SORTS + 1] = {0};
    // As light as its lightest hair and no more: what is lighter than the picture in the middle has room to be so.
    float light = 0.f;
    const V3s *const T[2] = {&g->tones, &g->tips};
    for (int k = 0; k < 2; k++) for (size_t i = 0; i < T[k]->n; i++) for (int q = 0; q < 3; q++) light = mostf(light, AT(*T[k], i).c[q]);
    if (!g->tones.n || !g->tips.n) for (int q = 0; q < 3; q++) light = mostf(light, g->look.color.c[q]);
    *light_ = light = withinf(light, 0.55f, 0.88f);
    for (size_t x = 0; x < shares.n; x++) {
        const float share_ = (float)(AT(shares, x) / AT(shares, 0));
        float wider[SORTS];
        const Leads leads = leads_of(&own, &c, tris * AT(shares, x), share_, wider);
        if (!x) { Words some = {0}; noted(&own, &c, &leads, said, wider[GUARD], few, &some); for (size_t i = 0; i < some.n; i++) PUSH(m, *notes, rig_words(m, "%s", AT(some, i))); }
        const Groom led = led_by(&own, g, &leads);
        const GroomStrands lines = groom_strands(&own, &led, p, 1, threads);
        if (!x) {
            for (int s = 0; s < SORTS; s++) { first[s] = drawn.n; picked(&own, &c, &leads, (Sort_)s, &drawn); }
            first[SORTS] = drawn.n;
            Ids which = {0}, from = {0};
            LIST(size_t, Highs);
            Highs high = {0};
            // What lies under it has a few too, more of them where each hue has its own.
            size_t room = (hues ? 32 : 4) * 128 * 256;
            for (size_t i = 0; i < drawn.n; i++) {
                const uint32_t lead = AT(drawn, i).lead;
                PUSH(&own, from, (uint32_t)which.n);
                shown_by(&own, &c, &AT(leads, lead), SPAN(lines.at, lead * p->n, p->n), &which);
                // Long hair has more of its picture along it, as far as one of 2048 a side has room.
                const size_t tall = AT(leads, lead).long_ > 0.032f && room + (drawn.n - i) * 128 * 256 + 128 * 256 <= 2048 * 2048 ? 512 : 256;
                room += 128 * tall;
                PUSH(&own, high, tall);
            }
            PUSH(&own, from, (uint32_t)which.n);
            const GroomStrands hairs = groom_some(&own, g, p, which, threads);
            const size_t had = sheets->n;
            SIZED(pics, *sheets, had + drawn.n);
            share(drawn.n, 1, threads, draw_some, &(Picturing){&c, &leads, &lines, &hairs, &drawn, &from, light, high.p, pics, sheets->p + had});
        }
        GroomStrips lod = {0};
        SIZED(m, lod, leads.n);
        share(leads.n, 64, threads, lay_some, &(Laying){&c, &leads, &lines, &drawn, first, share_, light, lod.p});
        PUSH(m, *out, lod);
    }
    if (hues) in_hues(m, pics, g->seed, &drawn, first, out, sheets, hues);
    mem_close(&own);
}
