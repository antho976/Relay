// Hair for a game: which strips, tubes and cap a groom has, their pictures on one, and the mesh of each version. The C of src/groom/cards.rs.
#include "groom/strip.h"
#include "base/sort.h"

enum { TILES = 21, TONED = 32, PLAITED = 14 };                   // different pictures of a lock; of fur not all of one colour; of a coat's strips for each number of rows
#define TALL_ 3.6f                                              /* fur shorter than this, in its centimetres, is layers of the skin: strips are only where it is longer */
#define ALL_OF(list) (list).p, (list).n

size_t groom_budget(const Groom *g) {
    if (g->lone) return least_of(g->roots.n * 24, 24000);
    if (g->own.n) return 120000;
    const struct { const char *kind; size_t n; } OF[] = {{"brows", 1400}, {"lashes", 600}, {"moustache", 1200}, {"goatee", 2000}, {"beard", 12000}, {"fur", 30000}, {"buzz", 3000}, {"stubble", 3200}};
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) if (!strcmp(g->kind, OF[i].kind)) return OF[i].n;
    const RStyle *s = &g->style;
    return (s->curl.c[0] > 0.f || s->wave.c[0] >= 0.4f) && s->long_ > 20.f ? 46000 : s->curl.c[0] > 0.f && s->long_ > 8.f ? 40000 : s->long_ > 20.f ? 36000 : 24000;
}
/// Hair too short for strips of it to be told from the skin: painted there, where it is stubble, or the cap alone.
static bool too_short(const Groom *g) { return g->style.long_ < 0.45f; }

/// Only what of it is longer than so many of its centimetres.
static Groom tall_of(Mem *m, const Groom *g, float least_) {
    Groom o = *g;
    Mem own;
    mem_open(&own);
    Ids to = {0};
    SIZED(&own, to, g->locks[1].n);
    o.locks[1] = o.roots = (GroomRoots){0};
    o.tones = o.tips = (V3s){0};
    for (size_t i = 0; i < g->locks[1].n; i++) {
        GroomRoot r = AT(g->locks[1], i);
        float long_ = -0.f;
        for (int k = 0; k < 3; k++) long_ += r.w[k] * AT(g->tie, r.by[k]).c[2];
        AT(to, i) = UINT32_MAX;
        if (!(long_ >= least_ * g->cm)) continue;
        AT(to, i) = (uint32_t)o.locks[1].n;
        r.lock[1] = AT(to, i);
        PUSH(m, o.locks[1], r);
    }
    for (size_t i = 0; i < g->roots.n; i++) {
        GroomRoot r = AT(g->roots, i);
        if (r.lock[1] >= to.n || AT(to, r.lock[1]) == UINT32_MAX) continue;
        r.lock[1] = AT(to, r.lock[1]);
        PUSH(m, o.roots, r);
        if (i < g->tones.n) PUSH(m, o.tones, AT(g->tones, i));
        if (i < g->tips.n) PUSH(m, o.tips, AT(g->tips, i));
    }
    mem_close(&own);
    return o;
}

// ---- some to stand for all
static float apart_of(V3 a, V3 b) { V3 d; for (int k = 0; k < 3; k++) d.c[k] = sqrtf(mostf(a.c[k], 1e-3f)) - sqrtf(mostf(b.c[k], 1e-3f)); return dot(d, d); }
/// Which of some colours is most like one; now and then, by luck, the one next to it, so that no two locks beside each other are the same.
static size_t like_of(V3 c, const V3 *of, size_t n, float luck) {
    float d[2] = {FLT_MAX, FLT_MAX};
    size_t at[2] = {0, 0};
    for (size_t i = 0; i < n; i++) {
        const float x = apart_of(c, of[i]);
        if (x < d[0]) { d[1] = d[0]; at[1] = at[0]; d[0] = x; at[0] = i; } else if (x < d[1]) { d[1] = x; at[1] = i; }
    }
    return at[luck < 0.3f && n > 1 && d[1] < 0.004f];
}
typedef struct { V3 at; float n; } Sum3;
LIST(Sum3, Sum3s);
static void middles(const Sum3s *sum, V3s *mids) { for (size_t k = 0; k < mids->n; k++) if (AT(*sum, k).n > 0.f) AT(*mids, k) = mul(AT(*sum, k).at, 1.f / AT(*sum, k).n); }
/// So many locks that between them are of every colour there is, each the one nearest the middle of its own. of: whose the tones are.
static void by_tone(Mem *m, const V3 *tone, const uint32_t *of, size_t n, size_t many, Ids *out) {
    Mem own;
    mem_open(&own);
    V3s mids = {0};
    Floats near = {0};
    Sum3s sum = {0};
    PUSH(&own, mids, tone[0]);
    SIZED(&own, near, n);
    for (size_t i = 0; i < n; i++) AT(near, i) = apart_of(tone[i], tone[0]);
    while (mids.n < many) {
        float far = -1.f;
        size_t k = 0;
        for (size_t i = 0; i < n; i++) if (AT(near, i) > far) { far = AT(near, i); k = i; }
        for (size_t i = 0; i < n; i++) AT(near, i) = leastf(AT(near, i), apart_of(tone[i], tone[k]));
        PUSH(&own, mids, tone[k]);
    }
    SIZED(&own, sum, many);
    for (int t = 0; t < 8; t++) {
        FILL(sum, ((Sum3){0}));
        for (size_t i = 0; i < n; i++) { Sum3 *s = &AT(sum, like_of(tone[i], ALL_OF(mids), 1.f)); s->at = add(s->at, tone[i]); s->n += 1.f; }
        middles(&sum, &mids);
    }
    for (size_t k = 0; k < mids.n; k++) {
        float best = FLT_MAX;
        uint32_t at = 0;
        for (size_t i = 0; i < n; i++) { float d = apart_of(tone[i], AT(mids, k)); if (d < best) { best = d; at = of[i]; } }
        PUSH(m, *out, at);
    }
    mem_close(&own);
}
static size_t nearest_of(V3 x, const V3 *of, size_t n) {
    float best = FLT_MAX;
    size_t at = 0;
    for (size_t i = 0; i < n; i++) { V3 d = sub(x, of[i]); float f = dot(d, d); if (f < best) { best = f; at = i; } }
    return at;
}
/// So many of some points that between them stand for all.
static void spread(Mem *m, const V3 *of, size_t n, size_t many, Ids *out) {
    Mem own;
    mem_open(&own);
    V3s mids = {0};
    Sum3s sum = {0};
    for (size_t k = 0; k < many; k++) PUSH(&own, mids, of[k * n / many]);
    SIZED(&own, sum, many);
    for (int t = 0; t < 12; t++) {
        FILL(sum, ((Sum3){0}));
        for (size_t i = 0; i < n; i++) { Sum3 *s = &AT(sum, nearest_of(of[i], ALL_OF(mids))); s->at = add(s->at, of[i]); s->n += 1.f; }
        middles(&sum, &mids);
    }
    for (size_t k = 0; k < many; k++) PUSH(m, *out, (uint32_t)nearest_of(AT(mids, k), of, n));
    mem_close(&own);
}
/// By what a picture suits a strip: hairs drawn for a strip twice as wide would be twice as thick on it.
static float before_of(const GroomLock *l) { return l->lead * lock_long(l); }
static V3 kin(const GroomLock *l) { return v3(logf(mostf(lock_mean(l), 1e-6f)), 0.7f * logf(mostf(l->dense, 1e-6f)), (l->streak ? 6.f : 0.f) + 0.5f * before_of(l) / 0.01f); }
/// Which picture suits a strip: by luck one of the few that do best, so that no two beside each other are the same.
static size_t suits(V3 l, V3s of, float luck) {
    struct { float far; size_t i; } best[4];
    size_t n = 0, some = 0;
    for (size_t i = 0; i < of.n; i++) {
        const float far = len(sub(l, AT(of, i)));
        size_t j = n;
        while (j && rank(best[j - 1].far) > rank(far)) j--;
        if (j >= 4) continue;
        if (n < 4) n++;
        for (size_t k = n - 1; k > j; k--) best[k] = best[k - 1];
        best[j].far = far;
        best[j].i = i;
    }
    if (!n) give_up("strips with no pictures");
    for (size_t j = 0; j < n; j++) some += best[j].far < best[0].far + 0.35f;
    some = most_of(some, 1);
    return best[place((double)(luck * (float)some)) % some].i;
}

// ---- what is made of one groom
/// Pictures of one kind of strip: the first of them, and what each was drawn for.
typedef struct { GroomOf of; size_t first; V3s like; V2s lead; } Set;
LIST(Set, Sets);
typedef struct { uint32_t rows; size_t first, many; } Row;
typedef struct {
    const Groom *g;
    GroomPosed p;
    GroomDrawns drawn; GroomLocksList lods; GroomStripsList coat;
    Row rows[ROWS + 1]; size_t n_rows;
    GroomRopes ropes; bool roped; size_t rope_first;
    GroomSheets sheets; Sets sets; V3s tones;
    size_t cap;                                                  // which picture is its cap's, SIZE_MAX for none
    GroomNaps naps; size_t nap;                                  // what lies under a coat of a maker's own, and which its two pictures are, SIZE_MAX for none
    Words notes; bool few; } Made;
LIST(Made, Mades);
/// m: where the strips are; pics: where the pictures are drawn, let go once they are on the one for all.
typedef struct { Mem *m, *pics; unsigned threads; Reals shares; const Figure *on; const GroomCardsWith *with; } How;
static void put_locks(Mem *m, GroomLocks *to, GroomLocks more) { for (size_t i = 0; i < more.n; i++) PUSH(m, *to, AT(more, i)); }
/// A second strip through each, across the first: a curl is round.
static void crossed(Mem *m, GroomLocks *to) {
    for (size_t i = 0, n = to->n; i < n; i++) {
        const GroomLock *l = &AT(*to, i);
        GroomLock o = groom_lock_new(m, l->n);
        V3 *side = o.side, *up = o.up, *line = o.line, *out = o.out;
        float *wide_ = o.wide;
        o = *l;
        for (size_t j = 0; j < l->n; j++) { side[j] = l->up[j]; up[j] = mul(l->side[j], -1.f); line[j] = l->line[j]; out[j] = l->out[j]; wide_[j] = l->wide[j]; }
        o.side = side; o.up = up; o.line = line; o.out = out; o.wide = wide_;
        PUSH(m, *to, o);
    }
}
static size_t strips_of(Ids of) { size_t n = 0; for (size_t i = 0; i < of.n; i++) if (AT(of, i) != UINT32_MAX) n = most_of(n, (size_t)AT(of, i) + 1); return n; }
static double tris_of(const Groom *g) { return g->tris.is ? (double)g->tris.v : (double)groom_budget(g); }

static void made_stubble(const How *h, Made *o) {
    const Groom *g = o->g;
    const double all = tris_of(g);
    for (size_t x = 0; x < h->shares.n; x++) PUSH(h->m, o->lods, groom_shaved(h->m, g, &o->p, place(all * AT(h->shares, x) / 4.), OF_SHORT, h->threads));
    groom_shaven(h->pics, g, place(all / 4.), OF_SHORT, &o->drawn, &o->sheets);
}
typedef struct { const How *h; const Made *o; Ids picked; GroomSheet *to; } Drawing;
static void draw_coat(void *of, size_t from, size_t to) {
    const Drawing *a = of;
    for (size_t i = from; i < to; i++) { uint32_t k = AT(a->picked, i); a->to[i] = groom_strip_sheet(a->h->pics, a->o->g, &AT(AT(a->o->coat, 0), k), a->o->g->seed + k, 128, 512, groom_rough(a->o->g)); }
}
static void made_coat(const How *h, Made *o) {
    const Groom *g = o->g;
    if (g->own.n) {
        const double tris = tris_of(g);
        float light;
        GroomHues hues = {0};
        groom_bunches(h->m, h->pics, g, &o->p, tris * (1. - nap_share(tris)), tris, h->shares, h->threads, &o->coat, &o->sheets, h->with->pictured ? &hues : NULL, &light, &o->few, &o->notes);
        bool any = false;
        for (size_t x = 0; x < h->shares.n; x++) { PUSH(h->m, o->naps, groom_nap(h->m, g, &o->p, h->on, place(tris * nap_share(tris) * AT(h->shares, x)), light, h->with)); any |= AT(o->naps, x).at.n > 0; }
        if (any) { o->nap = o->sheets.n; groom_nap_sheets(h->m, h->pics, g, light, h->with->pictured, &o->naps, &o->sheets); }
        return;
    }
    const double all = g->lone ? tris_of(g) : g->tris.is ? (double)g->tris.v * (1. - LAYERED) : (double)groom_budget(g);
    for (size_t x = 0; x < h->shares.n; x++) PUSH(h->m, o->coat, g->lone ? groom_lone(h->m, g, &o->p, place(all * AT(h->shares, x))) : groom_strips(h->m, g, &o->p, place(all * AT(h->shares, x)), h->threads));
    // ---- pictures of them: for each number of rows some of every tone
    Mem own;
    mem_open(&own);
    const GroomStrips *first = &AT(o->coat, 0);
    Drawing a = {.h = h, .o = o};
    for (uint32_t rows = 0; rows <= ROWS; rows++) {
        V3s tone = {0};
        Ids of = {0};
        for (size_t i = 0; i < first->n; i++) if (AT(*first, i).rows == rows) { PUSH(&own, tone, AT(*first, i).tone); PUSH(&own, of, (uint32_t)i); }
        if (!of.n) continue;
        const size_t had = a.picked.n;
        by_tone(&own, tone.p, of.p, of.n, least_of(PLAITED, of.n), &a.picked);
        SPOT(o->rows, o->n_rows) = (Row){rows, had, a.picked.n - had};
        o->n_rows++;
    }
    for (size_t i = 0; i < a.picked.n; i++) PUSH(h->m, o->tones, AT(*first, AT(a.picked, i)).tone);
    SIZED(h->pics, o->sheets, a.picked.n);
    a.to = o->sheets.p;
    share(a.picked.n, 1, h->threads, draw_coat, &a);
    mem_close(&own);
}
typedef struct { GroomOf of; double part, steps; } Sort;
typedef struct { GroomOf of; size_t many, wide, high; } Shown;
static float hairs_of(const Made *o, unsigned threads);
static void made_tufts(const How *h, Made *o, bool scalp) {
    const Groom *g = o->g;
    const RStyle *s = &g->style;
    Mem own;
    mem_open(&own);
    const bool baked = groom_baked(g), brow = s->comb.is == COMB_BROW;
    const float turns = groom_turns(g), waves = groom_waves(g);
    GroomLaying on = groom_laying(&own, g, baked);
    // What fills up under curls that strips go round with goes straight down.
    const bool filled = (turns > 0.f || waves > 0.f) && !baked && scalp;
    GroomLaying under = on;
    if (filled) under = groom_laying_under(&own, g);
    const double plain = (double)(2.f + s->long_ / 5.f), all = tris_of(g);
    // Steps a strip of each kind takes, about; how many there are of it follows from its share of the triangles.
    const double steps = (double)leastf(2.f + s->long_ / 5.f + 11.f * turns + 4.f * waves + (baked ? s->long_ / 6.f : 0.f), 60.f);
    const Sort BROW[1] = {{OF_SHORT, 1., 1.2}}, SCALP[4] = {{OF_MASS, 0.62, steps}, {OF_UNDER, 0.11, filled ? plain : steps}, {OF_LOOSE, 0.15, steps}, {OF_SHORT, 0.12, 2.5}}, CHIN[3] = {{OF_MASS, 0.66, steps}, {OF_LOOSE, 0.07, steps}, {OF_SHORT, 0.15, 2.5}};
    const Sort *kinds = brow ? BROW : scalp ? SCALP : CHIN;
    const size_t n_kinds = brow ? 1 : scalp ? 4 : 3, curls = g->locks[0].n;
    for (size_t x = 0; x < h->shares.n; x++) {
        GroomLocks lod = {0};
        for (size_t k = 0; k < n_kinds; k++) {
            const GroomOf kind = kinds[k].of;
            const size_t many = most_of(place(all * AT(h->shares, x) * kinds[k].part / (2. * kinds[k].steps)), 4), sides = baked ? 2 : 1;
            const GroomLaying *l = kind == OF_UNDER ? &under : &on;
            if (!scalp || kind == OF_LOOSE || kind == OF_SHORT) put_locks(h->m, &lod, groom_few(h->m, l, &o->p, many, kind, h->threads));
            else if (kind == OF_MASS && baked && curls * sides <= many) {
                // Each curl there is, on two strips across each other, for it is round, or on one that goes round itself; and more between them,
                // each by itself.
                Ids of = {0};
                for (size_t i = 0; i < g->locks[1].n; i++) PUSH(&own, of, AT(g->locks[1], i).lock[0]);
                GroomLocks some = groom_many(h->m, l, &o->p, of, curls, kind, h->threads);
                crossed(h->m, &some);
                put_locks(h->m, &lod, some);
                put_locks(h->m, &lod, groom_few(h->m, l, &o->p, many - curls * sides, kind, h->threads));
            } else {
                Ids of = groom_sorted(&own, g, &o->p, least_of(many, g->locks[1].n), kind, h->threads);
                put_locks(h->m, &lod, groom_many(h->m, l, &o->p, of, strips_of(of), kind, h->threads));
            }
        }
        PUSH(h->m, o->lods, lod);
    }
    if (brow && o->lods.n) {
        float face = 0.f;
        const GroomLocks *all_ = &AT(o->lods, 0);
        for (size_t i = 0; i < all_->n; i++) face += 2.f * lock_mean(&AT(*all_, i)) * lock_long(&AT(*all_, i));
        on.cover = hairs_of(o, h->threads) / mostf(face, 1e-12f);
    }
    const size_t high = scalp ? (s->long_ > 14.f || (baked && s->long_ > 7.f) ? 1024 : 512) : 256;
    const Shown BROW_[1] = {{OF_SHORT, 8, 128, 256}}, SCALP_[4] = {{OF_MASS, 14, 128, high}, {OF_UNDER, 3, 128, high / 2}, {OF_LOOSE, 6, 64, high}, {OF_SHORT, 10, 64, 256}}, CHIN_[3] = {{OF_MASS, 9, 128, high}, {OF_LOOSE, 3, 64, high}, {OF_SHORT, 10, 64, 128}};
    const Shown *some = brow ? BROW_ : scalp ? SCALP_ : CHIN_;
    for (size_t k = 0; k < n_kinds; k++) groom_pictures(h->pics, some[k].of == OF_UNDER ? &under : &on, AT(o->lods, 0), some[k].of, some[k].many, some[k].wide, some[k].high, h->threads, &o->drawn, &o->sheets);
    if (!scalp && !brow) {
        // Under a beard the skin is as one shaved: its tufts begin in short hair, and beside the last of them that thins out.
        for (size_t x = 0; x < h->shares.n; x++) put_locks(h->m, &AT(o->lods, x), groom_shaved(h->m, g, &o->p, place(all * AT(h->shares, x) * 0.12 / 4.), OF_UNDER, h->threads));
        groom_shaven(h->pics, g, place(all * 0.12 / 4.), OF_UNDER, &o->drawn, &o->sheets);
    }
    // Curls keep their size: a shorter strip shows less of them.
    if (baked) for (size_t x = 0; x < o->lods.n; x++) for (size_t i = 0; i < AT(o->lods, x).n; i++) {
        GroomLock *l = &AT(AT(o->lods, x), i);
        const size_t k = groom_suits(l, o->drawn, true, luck_of(g->seed, l->mid, 91));
        if (k != SIZE_MAX) l->skip = withinf(1.f - lock_long(l) / AT(o->drawn, k).long_, 0.f, 0.8f);
    }
    mem_close(&own);
}
typedef struct { const How *h; const Made *o; GroomLocks locks; Ids picked, of; GroomHeaps whole; size_t wide, high; GroomSheet *to; } Tiling;
static void draw_tiles(void *of, size_t from, size_t to) {
    const Tiling *a = of;
    for (size_t i = from; i < to; i++) {
        Mem own;
        mem_open(&own);
        const GroomLock *l = &AT(a->locks, AT(a->picked, i));
        const uint32_t k = AT(a->of, l->mid);
        Ids hairs = {0};
        SIZED(&own, hairs, heap_n(&a->whole, k));
        copy(hairs.p, heap_at(&a->whole, k), hairs.n * sizeof *hairs.p);
        const GroomStrands s = groom_some(&own, a->o->g, &a->o->p, hairs, 1);
        a->to[i] = groom_tile(a->h->pics, a->o->g, l, &s, a->wide, a->high);
        mem_close(&own);
    }
}
typedef struct { const Groom *g; double all, segs; bool halved; } Counting;
static size_t count_of(const Counting *c, double share_) {
    const size_t locks = c->g->locks[1].n, n = least_of(between(place(c->all * share_ / (2. * c->segs)), 8, most_of(locks, 8)), locks);
    return c->halved ? most_of(n / 2, 1) : n;
}
/// Lashes and manes: strips as wide as the hairs that lie on them, each picture of the hairs of one.
static void made_plain(const How *h, Made *o, bool scalp) {
    const Groom *g = o->g;
    const RStyle *s = &g->style;
    const bool baked = groom_baked(g);
    const float segs = withinf(s->long_ / 3.2f + 8.f * groom_turns(g) + 3.f * groom_waves(g), g->varied ? 3.f : 2.f, 60.f);
    const struct { GroomOf of; double part; size_t each; } KINDS[4] = {{OF_MASS, 1., 26}, {OF_UNDER, 0.2, 40}, {OF_LOOSE, 0.35, 10}, {OF_SHORT, 0.5, 14}};
    const size_t n_kinds = scalp ? 4 : 1;
    // They share what triangles there are; a short one takes few.
    double parts = -0.;
    for (size_t k = 0; k < n_kinds; k++) parts += KINDS[k].part * (KINDS[k].of == OF_SHORT ? least(4. / (double)segs, 1.) : 1.);
    const Counting c = {g, tris_of(g) / parts, (double)segs, baked};
    const size_t first = count_of(&c, 1.);
    SIZED(h->m, o->lods, h->shares.n);
    for (size_t t = 0; t < n_kinds; t++) {
        const GroomOf kind = KINDS[t].of;
        const double part = KINDS[t].part;
        Mem own;
        mem_open(&own);
        // Of the hairs that go beside the rest, and of the short ones it begins with, are some strips too: without them its outline and its edge on
        // the skin are those of a wig.
        Ids all = {0}, few = {0};
        for (uint32_t i = 0; i < g->roots.n; i++) if (groom_has(g, &AT(g->roots, i), kind)) PUSH(&own, all, i);
        const size_t step = most_of(all.n / most_of(place((double)first * part) * KINDS[t].each, 1), 1);
        for (size_t i = 0; i < all.n; i += step) PUSH(&own, few, AT(all, i));
#define MANY(x) (kind == OF_MASS ? count_of(&c, x) : least_of(all.n / 6, place((double)count_of(&c, x) * part)))
        if (!MANY(1.)) { mem_close(&own); continue; }
        const GroomStrands some = groom_some(&own, g, &o->p, few, h->threads);
        GroomLocks locks = {0};
        Tiling a = {.h = h, .o = o};
        for (size_t x = 0; x < h->shares.n; x++) {
            const Ids of = groom_sorted(&own, g, &o->p, most_of(MANY(AT(h->shares, x)), 1), kind, h->threads);
            GroomLocks made = groom_locks_laid(h->m, g, &o->p, &some, of, strips_of(of), kind, h->threads);
            if (kind == OF_MASS && baked) crossed(h->m, &made);
            if (!x) { locks = made; a.of = of; }
            put_locks(h->m, &AT(o->lods, x), made);
        }
        // ---- pictures of some of them
        if (locks.n) {
            const bool chin = !strcmp(g->kind, "beard") || !strcmp(g->kind, "moustache") || !strcmp(g->kind, "goatee"), toned = g->tones.n && kind == OF_MASS;
            a.wide = scalp || g->varied || chin || !(s->long_ > 1.2f) ? 128 : 64;
            a.high = scalp ? (s->long_ > 14.f ? 1024 : 512) : 256;
            const size_t tiles = least_of(kind == OF_SHORT ? 8 : kind != OF_MASS ? 3 : scalp ? TILES - (s->rope > 0.f ? 4 : 0) : g->tones.n ? TONED : 8, locks.n);
            V3s like = {0};
            Ids each = {0};
            for (size_t i = 0; i < locks.n; i++) { PUSH(&own, like, toned ? AT(locks, i).tone : kin(&AT(locks, i))); PUSH(&own, each, (uint32_t)i); }
            if (toned) by_tone(&own, like.p, each.p, like.n, tiles, &a.picked); else spread(&own, like.p, like.n, tiles, &a.picked);
            if (toned) { o->tones.n = 0; for (size_t i = 0; i < a.picked.n; i++) PUSH(h->m, o->tones, AT(locks, AT(a.picked, i)).tone); }
            Set set = {.of = kind, .first = o->sheets.n};
            for (size_t i = 0; i < a.picked.n; i++) { const GroomLock *l = &AT(locks, AT(a.picked, i)); PUSH(h->m, set.like, kin(l)); PUSH(h->m, set.lead, (V2){{l->lead, before_of(l)}}); }
            PUSH(h->m, o->sets, set);
            Ids to = {0};
            SIZED(&own, to, g->roots.n);
            for (size_t i = 0; i < g->roots.n; i++) AT(to, i) = groom_has(g, &AT(g->roots, i), kind) ? AT(a.of, AT(g->roots, i).lock[1]) : UINT32_MAX;
            a.whole = groom_heaps(&own, to, strips_of(a.of));
            a.locks = locks;
            SIZED(h->pics, o->sheets, set.first + a.picked.n);
            a.to = o->sheets.p + set.first;
            share(a.picked.n, 1, h->threads, draw_tiles, &a);
        }
        mem_close(&own);
    }
}
typedef struct { const How *h; const Made *o; const GroomStrands *few; size_t some; GroomSheet *to; } Unrolling;
static void unroll(void *of, size_t from, size_t to) {
    const Unrolling *a = of;
    const size_t n = a->o->ropes.n;
    for (size_t t = from; t < to; t++) a->to[t] = groom_unrolled(a->h->pics, a->o->g, &AT(a->o->ropes, (2 * t + 1) * n / (2 * a->some)), a->few, n > 6 ? 128 : 256, 1024);
}
static Made made_of(const How *h, const Groom *g) {
    const RStyle *s = &g->style;
    Made o = {.g = g, .p = groom_posed(h->m, g, (Xfs){0}, (Floats){0}, groom_points(g), h->threads), .cap = SIZE_MAX, .nap = SIZE_MAX, .roped = s->rope > 0.f};
    const bool scalp = groom_scalp(s) && g->cap;
    // ---- strips
    const bool strips = !too_short(g) && g->locks[1].n && (!o.roped || s->comb.is == COMB_KNOT);
    if (!strcmp(g->kind, "stubble") && g->locks[1].n) made_stubble(h, &o);
    else if (g->lone || g->own.n || (strips && g->varied && !strcmp(g->kind, "fur"))) made_coat(h, &o);
    else if (strips && groom_tufted(g)) made_tufts(h, &o, scalp);
    else if (strips) made_plain(h, &o, scalp);
    // ---- ropes
    if (o.roped) {
        Mem own;
        mem_open(&own);
        const GroomStrands few = groom_strands(&own, g, &o.p, most_of(g->roots.n / 60000, 1), h->threads);
        const GroomRopes ropes = groom_ropes(&own, g, &o.p, &few, groom_woven(g) ? 8 : 6, h->threads);
        o.rope_first = o.sheets.n;
        o.ropes = ropes;
        Unrolling a = {h, &o, &few, least_of(o.ropes.n, o.ropes.n > 6 ? 6 : 2), NULL};
        SIZED(h->pics, o.sheets, o.rope_first + a.some);
        a.to = o.sheets.p + o.rope_first;
        share(a.some, 1, h->threads, unroll, &a);
        // What its tubes are made of stays; where every hair lies on it, the most of it by far, was for the picture.
        o.ropes = (GroomRopes){0};
        for (size_t i = 0; i < ropes.n; i++) {
            const GroomRope *r = &AT(ropes, i);
            GroomRope to = {.sides = r->sides, .guide = r->guide, .span = {r->span[0], r->span[1]}, .is = r->is};
#define STAYS(l) do { SIZED(h->m, to.l, r->l.n); copy(to.l.p, r->l.p, r->l.n * sizeof *r->l.p); } while (0)
            STAYS(line); STAYS(side); STAYS(up); STAYS(round);
#undef STAYS
            PUSH(h->m, o.ropes, to);
        }
        mem_close(&own);
    }
    // ---- the cap
    if (scalp) { o.cap = o.sheets.n; PUSH(h->pics, o.sheets, groom_capped(h->pics, g, g->cap, &o.p, h->threads)); }
    // What was drawn for which strip outlives its picture.
    GroomDrawns drawn = {0};
    for (size_t i = 0; i < o.drawn.n; i++) PUSH(h->m, drawn, AT(o.drawn, i));
    o.drawn = drawn;
    return o;
}

// ---- how thick hair lies in the room round a head, in cells: what light from round about has to come through
typedef struct { V3 low; float cell; size_t n[3]; Floats thick; float least_; } Air;
LIST(Air, Airs);
static bool air_at(const Air *a, V3 p, size_t *at) {
    float c[3];
    for (int k = 0; k < 3; k++) { c[k] = (p.c[k] - a->low.c[k]) / a->cell; if (c[k] < 0.f || c[k] >= (float)a->n[k]) return false; }
    *at = (place((double)c[2]) * a->n[1] + place((double)c[1])) * a->n[0] + place((double)c[0]);
    return true;
}
static Air air_of(Mem *m, const Made *o, unsigned threads) {
    const Groom *g = o->g;
    Mem own;
    mem_open(&own);
    const size_t few = most_of(g->roots.n / 6000, 1);
    const GroomStrands s = groom_strands(&own, g, &o->p, few, threads);
    V3 lo = {{FLT_MAX, FLT_MAX, FLT_MAX}}, hi = {{-FLT_MAX, -FLT_MAX, -FLT_MAX}};
    for (size_t i = 0; i < s.at.n; i++) { lo = lower(lo, AT(s.at, i)); hi = upper(hi, AT(s.at, i)); }
    float most_ = 0.f;
    for (int k = 0; k < 3; k++) most_ = mostf(most_, hi.c[k] - lo.c[k]);
    Air a = {.low = lo, .cell = mostf(0.55f * g->cm, most_ / 160.f), .least_ = groom_baked(g) ? 0.45f : 0.f};
    for (int k = 0; k < 3; k++) a.n[k] = place((double)((hi.c[k] - lo.c[k]) / a.cell)) + 1;
    SIZED(m, a.thick, a.n[0] * a.n[1] * a.n[2]);
    const float cube = a.cell * a.cell * a.cell;
    for (size_t k = 0; k < s.which.n; k++) {
        const V3 *h = SPAN(s.at, k * s.n, s.n);
        const float w = AT(s.wide, k);
        for (size_t j = 0; j + 1 < s.n; j++) { size_t i; if (air_at(&a, lerp(h[j], h[j + 1], 0.5f), &i)) AT(a.thick, i) += 2.f * w * 0.8f * len(sub(h[j + 1], h[j])) * (float)few / cube; }
    }
    mem_close(&own);
    return a;
}
/// What share of the light on the side it is seen from gets to a place: straight in, and aslant from six ways round that.
static float air_open(const Air *a, V3 p, V3 up) {
    const V3 x = unit(cross(up, fabsf(up.c[2]) < 0.8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), y = cross(up, x);
    float sum = -0.f;
    for (int k = 0; k < 7; k++) {
        const float t = TAU_ * (float)k / 6.f;
        const V3 d = k == 6 ? up : add(mul(up, 0.64f), add(mul(x, 0.77f * cosf(t)), mul(y, 0.77f * sinf(t))));
        float much = -0.f;
        for (int j = 0; j < 12; j++) { size_t i; if (air_at(a, add(p, mul(d, ((float)j + 0.9f) * a->cell)), &i)) much += AT(a->thick, i); }
        much = much * a->cell;
        sum += expf(-0.10f * much);
    }
    // Tight curls stand off each other and send the light on every way: they are never as dark within as hair that lies.
    return mix(a->least_, 1.f, withinf(1.12f * sum / 7.f, 0.02f, 1.f));
}
typedef struct { const Airs *airs; GroomPiece *p; } Opening;
static void open_some(void *of, size_t from, size_t to) {
    const Opening *a = of;
    for (size_t i = from; i < to; i++) {
        float o = 1.f;
        for (size_t k = 0; k < a->airs->n; k++) o *= air_open(&AT(*a->airs, k), AT(a->p->at, i), AT(a->p->up, i));
        AT(a->p->open, i) = o;
    }
}

// ---- the mesh of one version
static void mesh_drawn(Mem *m, GroomPiece *to, const Made *o, const GroomSpot *spots, size_t lod, double share_, float off) {
    const Groom *g = o->g;
    const GroomLocks *locks = &AT(o->lods, lod);
    const size_t most_ = place(tris_of(g) * share_ * 1.04), had[3] = {to->at.n, to->tris.n, to->stir.n};
    const bool baked = groom_baked(g), turned = groom_turns(g) > 0.f;
    Mem own;
    mem_open(&own);
    LIST(size_t, Places);
    Places which = {0};
    for (size_t i = 0; i < locks->n; i++) PUSH(&own, which, groom_suits(&AT(*locks, i), o->drawn, baked, luck_of(g->seed, AT(*locks, i).mid, 91)));
    // As true to their lines as there are triangles for.
    for (int turn = 0; turn < 9; turn++) {
        for (uint32_t i = 0; i < locks->n; i++) {
            const GroomLock *l = &AT(*locks, i);
            if (AT(which, i) == SIZE_MAX) continue;
            const bool flip = luck_of(g->seed, i, 92) < 0.5f;
            const float span[2] = {flip ? 1.f : 0.f, flip ? 0.f : 1.f}, lead[2] = {0.f, 0.f};
            groom_piece_strip(m, to, g, l, &spots[AT(which, i)], span, lead, l->of == OF_UNDER ? 2.5f * off : l->of == OF_LOOSE ? 0.5f * off : off, l->of == OF_SHORT ? 4 : turned ? 100 : 60);
        }
        if (to->tris.n - had[1] <= most_ || turn == 8) break;
        // As it was when it had so many points, triangles and moves.
        to->at.n = to->up.n = to->side.n = to->uv.n = to->hang.n = had[0];
        to->tris.n = had[1];
        to->stir.n = had[2];
        off *= 1.25f;
    }
    mem_close(&own);
}
static void mesh_plain(Mem *m, GroomPiece *to, const Made *o, const GroomSpot *spots, size_t lod, float plain, float off) {
    const Groom *g = o->g;
    const GroomLocks *locks = &AT(o->lods, lod);
    const float turns = groom_turns(g), waves = groom_waves(g);
    for (uint32_t i = 0; i < locks->n; i++) {
        const GroomLock *l = &AT(*locks, i);
        const Set *set = NULL;
        for (size_t k = 0; k < o->sets.n && !set; k++) if (AT(o->sets, k).of == l->of) set = &AT(o->sets, k);
        if (!set) continue;
        const V3 own = kin(l);
        const size_t k = o->tones.n ? like_of(l->tone, ALL_OF(o->tones), luck_of(g->seed, i, 91)) : suits(own, set->like, luck_of(g->seed, i, 91));
        const V3 like = AT(set->like, k);
        // Of a picture drawn for a wider one it has a part, not all of it squeezed. On the edge of the scalp one with less hair than its picture
        // shows less of it, and leaves the skin beside it bare.
        const float thin = mix(1.f, withinf(expf((own.c[1] - like.c[1]) / 0.7f), 0.25f, 1.f), l->edge);
        const float part = (groom_scalp(&g->style) ? withinf(expf(own.c[0] - like.c[0]), 0.4f, 1.f) : 1.f) * thin;
        GroomLock slim = *l;
        Mem own_;
        mem_open(&own_);
        if (thin < 1.f) {
            Floats w = {0};
            SIZED(&own_, w, l->n);
            for (size_t j = 0; j < l->n; j++) AT(w, j) = l->wide[j] * thin;
            slim.wide = w.p;
        }
        const float from = (1.f - part) * luck_of(g->seed, i, 94);
        const bool flip = luck_of(g->seed, i, 92) < 0.5f;
        const float span[2] = {flip ? from + part : from, flip ? from : from + part};
        const size_t most_ = l->of == OF_SHORT || (g->varied && !strcmp(g->kind, "fur")) ? 4 : plain > 1.f ? most_of(place((double)(12.f / plain)), 3)
            : lod == 0 ? 12 + place((double)(14.f * turns + 5.f * waves)) : 8 + place((double)(8.f * turns));
        groom_piece_strip(m, to, g, &slim, &spots[set->first + k], span, AT(set->lead, k).c, off, most_);
        mem_close(&own_);
    }
}
static void mesh_of(Mem *m, GroomPiece *to, const Made *o, const GroomSpot *spots, size_t lod, double share_) {
    const Groom *g = o->g;
    const float coarse = (float)sqrt(1. / most(share_, 0.02));
    // Brows and lashes with fewer triangles than they usually have are of fewer strips, and each of those is plainer too.
    const bool small = !strcmp(g->kind, "brows") || !strcmp(g->kind, "lashes");
    const float plain = small && g->tris.is ? mostf((float)groom_budget(g) / (float)(g->tris.v ? g->tris.v : 1), 1.f) : 1.f;
    if (lod < o->lods.n && o->drawn.n) mesh_drawn(m, to, o, spots, lod, share_, 0.03f * g->cm * coarse);
    // Near by a lash is seen from nearer than any other hair, and by its bow: a bend in it is a hook.
    else if (lod < o->lods.n) mesh_plain(m, to, o, spots, lod, plain, 0.09f * g->cm * coarse * plain * (groom_scalp(&g->style) || g->varied ? 1.f : g->style.comb.is == COMB_LASH && !lod ? 0.1f : 0.35f));
    if (o->nap != SIZE_MAX) groom_piece_nap(m, to, g, &AT(o->naps, lod), &spots[o->nap]);
    if (lod < o->coat.n) for (uint32_t i = 0; i < AT(o->coat, lod).n; i++) {
        const GroomStrip *s = &AT(AT(o->coat, lod), i);
        if (s->dyed) { groom_piece_laid(m, to, g, s, &spots[s->picture], luck_of(g->seed, i, 92) < 0.5f); continue; }
        const Row *best = NULL;
        for (size_t r = 0; r < o->n_rows; r++) {
            const Row *one = &SPOT(o->rows, r);
            if (!best || abs((int)one->rows - (int)s->rows) < abs((int)best->rows - (int)s->rows)) best = one;
        }
        if (!best) give_up("a strip has no picture");
        const size_t k = best->first + like_of(s->tone, SPAN(o->tones, best->first, best->many), best->many, luck_of(g->seed, i, 91));
        groom_piece_laid(m, to, g, s, &spots[k], luck_of(g->seed, i, 92) < 0.5f);
    }
    if (o->roped) {
        const size_t some = o->sheets.n - o->rope_first - (o->cap != SIZE_MAX);
        for (size_t i = 0; i < o->ropes.n; i++) groom_piece_tube(m, to, g, &AT(o->ropes, i), &spots[o->rope_first + i % some], 0.12f * g->cm * coarse, g->style.plait > 0.f ? 90 : 14);
    }
    if (o->cap != SIZE_MAX) {
        groom_piece_cap(m, to, g->cap, &spots[o->cap], 0.09f * g->cm);
        // Short all over: a few of it over each other are its depth.
        if (g->style.long_ < 1.f) {
            groom_piece_cap(m, to, g->cap, &spots[o->cap], 0.3f * g->style.long_ * g->cm + 0.09f * g->cm);
            groom_piece_cap(m, to, g->cap, &spots[o->cap], 0.55f * g->style.long_ * g->cm + 0.09f * g->cm);
        }
    }
}

// ---- its material
static double thousandth(float x) { return round((double)x * 1e3) / 1e3; }
static void real_at(JsonOut *o, const char *key, double x) { json_key(o, key); json_real(o, x); }
static void word_at(JsonOut *o, const char *key, const char *word) { json_key(o, key); json_word(o, word); }
static void text_at(JsonOut *o, const char *key, const char *text) { json_key(o, key); json_say(o, text); }
static void open_at(JsonOut *o, const char *key) { json_key(o, key); json_open(o, '{'); }
static void strength(JsonOut *o, float power) { open_at(o, "KHR_materials_emissive_strength"); real_at(o, "emissiveStrength", thousandth(power)); json_close(o, '}'); }
static Json material_of(Mem *m, const char *mat, const Groom *first, float dense, bool airs, bool coat, bool dyed, float power) {
    JsonOut o = json_out(m, false);
    const RLook *look = &first->look;
    json_open(&o, '{');
    text_at(&o, "name", mat);
    text_at(&o, "alphaMode", "MASK");
    real_at(&o, "alphaCutoff", 0.36);
    word_at(&o, "doubleSided", "true");
    open_at(&o, "extras");
    open_at(&o, "relay");
    open_at(&o, "hair");
    real_at(&o, "wet", thousandth(look->wet));
    real_at(&o, "shine", thousandth(look->shine));
    real_at(&o, "dense", thousandth(dense));
    real_at(&o, "thin", thousandth(groom_thin(first)));
    real_at(&o, "rough", thousandth(groom_rough(first)));
    word_at(&o, "open", airs ? "true" : "false");
    word_at(&o, "coils", groom_baked(first) ? "true" : "false");
    real_at(&o, "fair", thousandth(mostf(mostf(mostf(0.f, look->color.c[0]), look->color.c[1]), look->color.c[2])));
    // A coat lies among short hair that is the skin's own picture: a game is to light both alike.
    if (coat) word_at(&o, "coat", "true");
    json_close(&o, '}');
    // The coat's colour is in its points, and the picture has what one hair has more or less than the next.
    if (dyed) word_at(&o, "tint", "true");
    json_close(&o, '}');
    json_close(&o, '}');
    if (coat) {
        open_at(&o, "extensions");
        open_at(&o, "KHR_materials_specular");
        real_at(&o, "specularFactor", 0.2);
        json_close(&o, '}');
        if (power > 0.f) strength(&o, power);
        json_close(&o, '}');
    }
    if (power > 0.f) {
        json_key(&o, "emissiveFactor");
        json_open(&o, '[');
        for (int k = 0; k < 3; k++) json_real(&o, 1.);
        json_close(&o, ']');
        if (!coat) { open_at(&o, "extensions"); strength(&o, power); json_close(&o, '}'); }
    }
    json_close(&o, '}');
    Json out;
    JsonWrong w;
    if (!json_read(m, o.to.p, o.to.n, &out, &w)) give_up(w.why);
    return out;
}

static float tapered(float u) { return 1.f - 0.75f * ease((u - 0.55f) / 0.45f); }        // render/comb.c's
/// How much hair there is, side by side: of every so many strands of it, square metres.
static float hairs_of(const Made *o, unsigned threads) {
    const Groom *g = o->g;
    Mem own;
    mem_open(&own);
    const size_t few = most_of(g->roots.n / 4000, 1);
    const GroomStrands s = groom_strands(&own, g, &o->p, few, threads);
    const float last = (float)most_of(s.n - 1, 1);
    float all = -0.f;
    for (size_t k = 0; k < s.which.n; k++) {
        const V3 *h = SPAN(s.at, k * s.n, s.n);
        const float w = AT(s.wide, k);
        float one = -0.f;
        for (size_t i = 0; i + 1 < s.n; i++) one += 2.f * w * tapered(((float)i + 0.5f) / last) * len(sub(h[i + 1], h[i]));
        all += one;
    }
    mem_close(&own);
    return all * (float)few;
}
/// And how much its strips show of it.
static float shown_of(const GroomPiece *p, const GroomSheet *whole_) {
    static const float AT_[4][3] = {{1.f / 3.f, 1.f / 3.f, 1.f / 3.f}, {0.6f, 0.2f, 0.2f}, {0.2f, 0.6f, 0.2f}, {0.2f, 0.2f, 0.6f}};
    float all = -0.f;
    for (size_t t = 0; t < p->tris.n; t++) {
        const uint32_t *v = AT(p->tris, t).v;
        const V3 a = AT(p->at, v[0]), b = AT(p->at, v[1]), c = AT(p->at, v[2]);
        float there = -0.f;
        for (int w = 0; w < 4; w++) {
            V2 uv;
            for (int k = 0; k < 2; k++) { float s = -0.f; for (int i = 0; i < 3; i++) s += AT(p->uv, v[i]).c[k] * AT_[w][i]; uv.c[k] = s; }
            there += groom_sheet_covers(whole_, uv);
        }
        there = there / 4.f;
        all += len(cross(sub(b, a), sub(c, a))) / 2.f * there;
    }
    return all;
}
GroomCards groom_cards(Mem *m, Grooms given, const Figure *on, const char *mat, double of, Reals lods, const GroomCardsWith *with) {
    if (!given.n) give_up("cards of no hair");
    GroomCards out = {.mat = mat};
    Mem own, pics;
    mem_open(&own);
    mem_open(&pics);
    const unsigned threads = with->threads;
    How h = {.m = &own, .pics = &pics, .threads = threads, .on = on, .with = with};
    PUSH(&own, h.shares, of);
    for (size_t i = 0; i < lods.n; i++) PUSH(&own, h.shares, AT(lods, i) * of);
    Mades made = {0};
    GroomSpots spots = {0};
    for (size_t i = 0; i < given.n; i++) {
        const Groom *g = AT(given, i);
        Groom *tall = NULL;
        if (g->varied && !g->own.n) { size_t cap = 0; tall = mem_grow(&own, NULL, &cap, 1, sizeof *tall); *tall = tall_of(&own, g, TALL_); }
        PUSH(&own, made, made_of(&h, tall ? tall : g));
        const GroomSheets *s = &AT(made, i).sheets;
        out.few |= AT(made, i).few;
        for (size_t k = 0; k < AT(made, i).notes.n; k++) PUSH(m, out.notes, rig_words(m, "%s", AT(AT(made, i).notes, k)));
        for (size_t k = 0; k < s->n; k++) PUSH(&own, spots, (GroomSpot){.wide = AT(*s, k).wide, .high = AT(*s, k).high});
    }
    // ---- one picture for all
    const size_t side = groom_room(&spots);
    Mem one;
    mem_open(&one);
    GroomSheet whole_ = groom_sheet_new(&one, side, side);
    for (size_t i = 0, at = 0; i < made.n; i++) for (size_t k = 0; k < AT(made, i).sheets.n; k++) groom_sheet_put(&whole_, &AT(AT(made, i).sheets, k), &AT(spots, at++));
    mem_close(&pics);
    out.files = groom_sheet_pictures(m, &whole_, threads);
    out.size = (uint32_t)side;
    out.drawings = spots.n;
    // ---- the mesh of each version
    for (size_t lod = 0; lod < h.shares.n; lod++) {
        GroomPiece p = {0};
        for (size_t i = 0, first = 0; i < made.n; i++) {
            const Made *o = &AT(made, i);
            if (o->sheets.n) mesh_of(m, &p, o, SPAN(spots, first, o->sheets.n), lod, AT(h.shares, lod));
            first += o->sheets.n;
        }
        PUSH(m, out.lods, p);
    }
    Airs airs = {0};
    for (size_t i = 0; i < made.n; i++) {
        const Groom *g = AT(made, i).g;
        if (!g->varied && g->style.comb.is != COMB_BROW && g->style.comb.is != COMB_LASH && !too_short(g)) PUSH(&own, airs, air_of(&own, &AT(made, i), threads));
    }
    if (airs.n) for (size_t k = 0; k < out.lods.n; k++) {
        GroomPiece *p = &AT(out.lods, k);
        SIZED(m, p->open, p->at.n);
        share(p->at.n, 256, threads, open_some, &(Opening){&airs, p});
    }
    // How much hair there is over what its strips show of it: what is before a hair on the way of the light is reckoned by that.
    float hairs = -0.f;
    const Groom *first = NULL;
    bool coat = true;
    for (size_t i = 0; i < made.n; i++) {
        const Groom *g = AT(made, i).g;
        hairs += hairs_of(&AT(made, i), threads);
        if (!first && groom_scalp(&g->style)) first = g;
        coat = coat && g->varied && !strcmp(g->kind, "fur");
    }
    first = first ? first : AT(made, 0).g;
    // Of a coat's own strips more is said, for they lie flatter on each other than its hairs do.
    bool dyed = false;
    for (size_t i = 0; i < made.n; i++) dyed |= AT(made, i).g->own.n > 0;
    // Where some hair of a material has colours in its points, the rest is as its picture is.
    for (size_t k = 0; dyed && k < out.lods.n; k++) { GroomPiece *p = &AT(out.lods, k); while (p->tone.n < p->at.n) PUSH(m, p->tone, ((V4){{1.f, 1.f, 1.f, 1.f}})); }
    out.said = material_of(m, mat, first, (dyed ? 1.3f : 1.f) * hairs / mostf(shown_of(&AT(out.lods, 0), &whole_), 1e-9f), airs.n > 0, coat, dyed, groom_sheet_power(&whole_));
    mem_close(&one);
    mem_close(&own);
    return out;
}

// ---- the hair of a figure
static const char *bare_name(const char *name) {
    const char *const BEFORE[4] = {"SM_", "SK_", "S_", "M_"};
    for (int i = 0; i < 4; i++) if (!strncmp(name, BEFORE[i], strlen(BEFORE[i]))) return name + strlen(BEFORE[i]);
    return name;
}
/// A piece for each material of it. A coat nobody gave a number takes no more than half of `most_`; other hair of which nobody said how many (brows
/// and lashes are always told) two fifths, so that some are left for what it is and wears.
GroomCardsList groom_cards_all(Mem *m, const char *figure, const Figure *on, Grooms grooms, Reals lods, RU32Opt most_, const GroomCardsWith *with) {
    GroomCardsList out = {0};
    Mem own;
    mem_open(&own);
    Grooms all = {0};
    Words mats = {0};
    for (size_t i = 0; i < grooms.n; i++) {
        const Groom *g = AT(grooms, i);
        if (most_.is && groom_is_coat(g) && !g->tris.is && most_.v / 2 < COAT_USUAL) {
            size_t cap = 0;
            Groom *less = mem_grow(&own, NULL, &cap, 1, sizeof *less);
            *less = *g;
            less->tris = (RU32Opt){true, most_.v / 2};
            g = less;
        }
        PUSH(&own, all, g);
        bool has = false;
        for (size_t k = 0; k < mats.n && !has; k++) has = !strcmp(AT(mats, k), g->mat);
        if (!has) PUSH(&own, mats, g->mat);
    }
    for (size_t k = 0; k < mats.n; k++) {
        Grooms some = {0};
        bool free_ = true;
        for (size_t i = 0; i < all.n; i++) {
            const Groom *g = AT(all, i);
            if (strcmp(g->mat, AT(mats, k))) continue;
            PUSH(&own, some, g);
            free_ = free_ && !groom_is_coat(g) && (!g->tris.is || !strcmp(g->kind, "brows") || !strcmp(g->kind, "lashes"));
        }
        const char *name = rig_words(m, "M_%s_%s", bare_name(figure), AT(mats, k));
        // Under the strips of a coat, and alone where it is short, the skin's own surface over itself.
        GroomCards under;
        bool has = false;
        for (size_t i = 0; i < some.n && !has; i++) has = groom_pelt(m, AT(some, i), on, rig_words(m, "%s_Pelt", name), lods, with, &under);
        GroomCards made = groom_cards(m, some, on, name, 1., lods, with);
        const size_t tris = AT(made.lods, 0).tris.n, n = most_.is ? (size_t)most_.v * 2 / 5 : SIZE_MAX;
        if (free_ && tris > n) made = groom_cards(m, some, on, name, (double)n / (double)tris, lods, with);
        if (has && AT(under.lods, 0).tris.n) PUSH(m, out, under);
        if (AT(made.lods, 0).tris.n) PUSH(m, out, made);
    }
    mem_close(&own);
    return out;
}
