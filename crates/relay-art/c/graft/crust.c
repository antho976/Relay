// src/rig/graft/crust.rs in C: bone that grows out of a skin: plates with cracks between them, thick where there is most of it and thin
// islands toward its edge, where the skin rises to them. Each plate is one stiff piece as the body bends, and from some a spike grows. Where
// the plates are is worked out from places in space brought down onto the skin, so that a body of few triangles and the fine one its pictures
// are made of have the same.
#include "graft/work.h"
#include "hide/work.h"
#include "base/sort.h"

const GraftCrust graft_CRUSTS[GRAFT_CRUSTS] = {
    {"plates", 0.046, 0.011, 0.10f, 0.20f, 0.25f, 1.f},
    {"scutes", 0.021, 0.005, 0.05f, 0.16f, 0.75f, 0.2f},
    {"knobs", 0.024, 0.009, 0.22f, 0.42f, 0.f, 0.35f},
};
const GraftCrust *graft_crust(Text name) {
    for (size_t i = 0; i < GRAFT_CRUSTS; i++) if (hide_says(name, graft_CRUSTS[i].name)) return &graft_CRUSTS[i];
    return NULL;
}

/// The most triangles it adds to the body itself and to the fine one: at one place, and at all of them together.
static const float LIGHT[2] = {14000.f, 30000.f}, FINE[2] = {420000.f, 1100000.f};

/// The middle of a plate, on the skin. off: how far from the skin it was, squared and weighed: one from far off has less of it, or none;
/// much: how much of a plate it is, 0 for bare skin; rand: its own numbers.
typedef struct { V3 at, up; float off, much; HangsOn hang; float rand[4]; } Seed;
LIST(Seed, Seeds);
/// What it does at a place: how far out, how much of a plate it is (0 skin, to 0.4 beside one, from 0.5 on one), which one, and how far that
/// is one stiff piece there.
typedef struct { float out, mark; size_t of; float stiff; } Says;
LIST(Says, SaysList);

// ---- seeds by the box they are in and those beside it, so that one look finds all that are near
typedef struct { BoxAt at; uint32_t from, to; } Cell;         // of `held`; none where `to` is 0
LIST(Cell, Cells);
typedef struct { Cells at; Ids held; } Grid;
static uint64_t mixed_up(BoxAt b) {
    uint64_t h = (uint64_t)(uint32_t)b.c[0] * 0x9e3779b97f4a7c15u ^ (uint64_t)(uint32_t)b.c[1] * 0xc2b2ae3d27d4eb4fu ^ (uint64_t)(uint32_t)b.c[2] * 0x165667b19e3779f9u;
    return h ^ h >> 29;
}
static Cell *cell_of(Grid *g, BoxAt b) {
    for (size_t i = mixed_up(b) & (g->at.n - 1);; i = (i + 1) & (g->at.n - 1)) {
        Cell *c = &AT(g->at, i);
        if (!c->to || !memcmp(&c->at, &b, sizeof b)) return c;
    }
}
static BoxAt next_to(BoxAt b, int x, int y, int z) { return (BoxAt){{plus(b.c[0], x), plus(b.c[1], y), plus(b.c[2], z)}}; }
#define ALL_NEAR(x, y, z) for (int x = -1; x <= 1; x++) for (int y = -1; y <= 1; y++) for (int z = -1; z <= 1; z++)
/// Those with some of a plate only when `live`.
static Grid grid_of(Mem *m, const Seeds *seeds, bool live, float w) {
    Grid g = {0};
    size_t many = 0, size = 64;
    for (size_t i = 0; i < seeds->n; i++) many += !live || AT(*seeds, i).much > 0.f;
    while (size < many * 54) size *= 2;
    SIZED(m, g.at, size);
    FILL(g.at, (Cell){0});
    // How many a box has, then where its own begin, then each in its place.
    for (int turn = 0; turn < 2; turn++) {
        for (size_t i = 0; i < seeds->n; i++) {
            if (live && !(AT(*seeds, i).much > 0.f)) continue;
            BoxAt b = boxed(AT(*seeds, i).at, w);
            ALL_NEAR(x, y, z) {
                BoxAt k = next_to(b, x, y, z);
                Cell *c = cell_of(&g, k);
                if (turn) AT(g.held, c->to++) = (uint32_t)i; else { c->at = k; c->to++; }
            }
        }
        if (turn) break;
        uint32_t sum = 0;
        // A box in use is told by its end being over 0: the places begin at 1.
        for (size_t i = 0; i < size; i++) { Cell *c = &g.at.p[i]; if (c->to) { uint32_t n = c->to; c->from = c->to = sum + 1; sum += n; } }
        SIZED(m, g.held, (size_t)sum + 1);
        AT(g.held, 0) = 0;
    }
    return g;
}
static size_t look(const Grid *g, BoxAt b, const uint32_t **out) {
    const Cell *c = cell_of((Grid *)g, b);
    size_t n = c->to - c->from;
    *out = n ? SPAN(g->held, c->from, n) : NULL;
    return n;
}

// ---- noise in space
/// A number for a box of space.
static uint32_t number(BoxAt b, uint32_t seed) {
    uint32_t h = seed ^ 0x9e3779b9u;
    for (int k = 0; k < 3; k++) h = rotl((h ^ (uint32_t)b.c[k]) * 0x01000193u, 13) * 0x85ebca6bu;
    return h;
}
/// How far apart the nearest and the next of places strewn in space are from `p`, in boxes: 0 on the line between two.
static float cracks(V3 p, float w, uint32_t seed) {
    BoxAt b = boxed(p, w);
    float a = FLT_MAX, c = FLT_MAX;
    ALL_NEAR(x, y, z) {
        BoxAt o = next_to(b, x, y, z);
        uint32_t n = number(o, seed);
        V3 q;
        for (uint32_t k = 0; k < 3; k++) q.c[k] = ((float)o.c[k] + chance(n, k)) * w;
        float d = len(sub(p, q));
        if (d < a) { c = a; a = d; } else if (d < c) c = d;
    }
    return (c - a) / w;
}
/// Smooth noise in space, -1 to 1.
static float noise(V3 p, float w, uint32_t seed) {
    BoxAt b = boxed(p, w);
    float t[3], s = 0.f;
    for (int k = 0; k < 3; k++) t[k] = ease(p.c[k] / w - (float)b.c[k]);
    for (int i = 0; i < 8; i++) {
        BoxAt o = next_to(b, i & 1, i >> 1 & 1, i >> 2);
        float k = 1.f;
        for (int j = 0; j < 3; j++) k *= i >> j & 1 ? t[j] : 1.f - t[j];
        s += k * (chance(number(o, seed), 3) * 2.f - 1.f);
    }
    return s;
}

typedef struct { Seeds seeds; Grid grid; float wide, thick; uint32_t seed; const GraftCrust *kind; bool fine; } Bed;
typedef struct { size_t i; float d; } Close;
LIST(Close, Closes);
/// `near` is room kept between calls.
static Says bed_at(Mem *m, const Bed *b, V3 p, V3 up, Closes *near) {
    const uint32_t *ids;
    size_t n = look(&b->grid, boxed(p, b->wide * 1.5f), &ids);
    near->n = 0;
    for (size_t i = 0; i < n; i++) {
        const Seed *s = &AT(b->seeds, ids[i]);
        if (!(dot(s->up, up) > -0.3f)) continue;
        V3 d = sub(p, s->at);
        PUSH(m, *near, (Close){ids[i], dot(d, d) + s->off});
    }
    const GraftCrust *k = b->kind;
    const float wide_ = b->wide;
    Says s = {0};
    float swell = 0.f, plate = 0.f, bed = 0.f, rough = 0.f;
    bool told = false;
    for (size_t i = 0; i < near->n; i++) {
        Close c = AT(*near, i);
        const Seed *a = &AT(b->seeds, c.i);
        if (a->much <= 0.f) continue;
        // How far over its border: less than 0 on it. And how far over that to where no plate is beside it: there it has no edge, but runs
        // out into the skin.
        float over = -FLT_MAX, bare = -FLT_MAX;
        for (size_t j = 0; j < near->n; j++) {
            Close e = AT(*near, j);
            if (e.i == c.i) continue;
            const Seed *o = &AT(b->seeds, e.i);
            float far = (c.d - e.d) / (2.f * mostf(len(sub(o->at, a->at)), 0.35f * wide_));
            over = mostf(over, far);
            bare = mostf(bare, far - 1.1f * wide_ * (o->much > 0.f ? 1.f : 0.f));
        }
        if (over > wide_) continue;
        swell = mostf(swell, a->much * (1.f - ease(mostf(over, 0.f) / (0.62f * wide_))));
        float x = (-over / wide_ - k->gap / 2.f) / k->edge;
        if (bare >= 0.f) continue;
        if (!told) rough = 0.30f * noise(p, wide_ * 0.33f, 81) + 0.16f * noise(p, wide_ * 0.12f, 82);
        told = true;
        float thin = withinf(-bare / wide_ / 0.52f + rough, 0.f, 1.f);
        // The bed of a crack between two is of the same bone.
        float there = 0.30f + 0.70f * ease(thin * 1.7f);
        if (x <= 0.f) { bed = mostf(bed, 0.58f * there * (1.f - ease((over / wide_ / k->gap - 0.5f) / 0.7f))); continue; }
        float full = sqrtf(mostf(1.f - sq(1.f - leastf(x, 1.f)), 0.f)) * (0.12f + 0.88f * ease(thin));
        float high = withinf(sub(p, a->at).c[2] / (0.5f * wide_), -1.f, 1.f);
        float own = a->much * (0.55f + 0.45f * a->rand[0]) * full * (1.f - k->tilt * 0.5f * (1.f - high));
        if (!(own >= plate)) continue;
        plate = own;
        s.of = c.i;
        s.stiff = there * ease(x * 1.4f);
        s.mark = there * (0.58f + 0.42f * leastf(x, 1.f));
    }
    s.mark = mostf(mostf(s.mark, 0.4f * swell), bed);
    if (s.stiff > 0.f && b->fine) {
        // Its own cracks, on some more than on others, and worn pits.
        float w = wide_ * 0.3f;
        V3 q = add(p, mul(v3(noise(p, w, 71), noise(p, w, 72), noise(p, w, 73)), wide_ * 0.09f));
        float some = ease((noise(p, wide_ * 1.3f, b->seed ^ 74) + 0.45f) / 0.7f) * k->cracks;
        float cut = 0.50f * (1.f - ease(cracks(q, wide_ * 0.52f, b->seed ^ 75) / 0.075f)) + 0.26f * (1.f - ease(cracks(q, wide_ * 0.24f, b->seed ^ 76) / 0.10f));
        plate *= 1.f - cut * some;
        plate += 0.055f * noise(p, wide_ * 0.16f, 77) + 0.03f * noise(p, wide_ * 0.055f, 78);
        s.mark -= 0.12f * cut * some;
    }
    s.out = b->thick * (0.36f * swell + 0.78f * mostf(plate, 0.f));
    return s;
}

/// What a plate hangs on: nearly all on the bone that has most of it, since one that is half on each of two bent bones shrinks between them.
static HangsOn stiff(Shares h) {
    float most_ = 0.f, sum = -0.f;
    size_t n = 0;
    for (size_t i = 0; i < h.n; i++) most_ = mostf(most_, AT(h, i).by);
    for (size_t i = 0; i < h.n; i++) {
        Share s = AT(h, i);
        s.by = pow4(s.by / most_);
        if (s.by > 0.02f) AT(h, n++) = s;
    }
    for (size_t i = 0; i < n; i++) sum += AT(h, i).by;
    for (size_t i = 0; i < n; i++) AT(h, i).by /= sum;
    return (HangsOn){h.p, n};
}

LIST(BoxAt, BoxAts);
/// What the threads work on. Seeds come in pieces of GRAIN boxes, so that they are in order.
typedef struct {
    Mem *m; const RCrust *c; const HideGround *g; HideWheres of; float wide, level; uint32_t seed; BoxAts there; Seeds *pieces;
    const Bed *bed; const Points *p; Flags skin; SaysList says;
} Work;
enum { GRAIN = 512 };
static void find_seeds(void *of, size_t from, size_t to) {
    const Work *w = of;
    Seeds out = {0};
    for (size_t i = from; i < to; i++) {
        BoxAt b = AT(w->there, i);
        uint32_t n = number(b, w->seed);
        V3 p;
        for (uint32_t k = 0; k < 3; k++) p.c[k] = ((float)b.c[k] + 0.12f + 0.76f * chance(n, k)) * w->wide;
        HideFoot f;
        if (!hide_near(w->g, p, 0.8f * w->wide, &f)) continue;
        Seed s = {.at = f.at, .up = f.up};
        float off = len(sub(f.at, p));
        for (uint32_t k = 0; k < 4; k++) s.rand[k] = chance(n, 10 + k);
        HideHung hung;
        hide_hang(w->g, &f, &hung);
        float on_ = 0.f;
        for (size_t k = 0; k < w->of.n; k++) on_ = mostf(on_, hide_on(&AT(w->of, k), w->g, &f, &hung));
        // A plate or none: half of one is a stain.
        s.much = ease((on_ + 0.5f * (s.rand[1] - 0.5f) - w->level) / 0.34f);
        if (s.much < 0.24f) s.much = 0.f;
        s.off = 5.f * off * off + 0.42f * w->wide * w->wide * s.rand[2] * s.rand[2];
        Shares held = {0};
        hide_held(w->m, w->g, &f, &held);
        s.hang = stiff(held);
        PUSH(w->m, out, s);
    }
    w->pieces[from / GRAIN] = out;
}
static void find_says(void *of, size_t from, size_t to) {
    const Work *w = of;
    Closes near = {0};
    for (size_t i = from; i < to; i++) {
        const Point *p = &AT(*w->p, i);
        bool none = p->up.c[0] == 0.f && p->up.c[1] == 0.f && p->up.c[2] == 0.f;
        w->says.p[i] = AT(w->skin, i) && !none ? bed_at(w->m, w->bed, p->at, p->up, &near) : (Says){0};
    }
}

typedef struct { const Grid *live; const Seeds *seeds; float wide, cell; } Fine;
static float far_at(const Fine *f, V3 p) {
    const uint32_t *ids;
    size_t n = look(f->live, boxed(p, f->wide * 1.5f), &ids);
    float far = FLT_MAX;
    for (size_t i = 0; i < n; i++) far = leastf(far, len(sub(p, AT(*f->seeds, ids[i]).at)));
    return far;
}
static float size_at(void *of, V3 p) {
    const Fine *f = of;
    float far = far_at(f, p);
    return far == FLT_MAX ? far : f->cell + 0.45f * mostf(far - 0.95f * f->wide, 0.f);
}

static uint64_t box_key(int32_t a, int32_t b) { return (uint64_t)((uint32_t)a ^ 0x80000000u) << 32 | ((uint32_t)b ^ 0x80000000u); }
/// Each once, in order.
static BoxAts in_order(Mem *m, BoxAts all) {
    Keyeds k = {0}, spare = {0};
    BoxAts by = {0}, out = {0};
    for (size_t i = 0; i < all.n; i++) PUSH(m, k, (Keyed){box_key(AT(all, i).c[1], AT(all, i).c[2]), (uint32_t)i});
    sort_keyed(m, &k, &spare, 1);
    for (size_t i = 0; i < k.n; i++) PUSH(m, by, AT(all, AT(k, i).v));
    for (size_t i = 0; i < by.n; i++) AT(k, i) = (Keyed){box_key(0, AT(by, i).c[0]), (uint32_t)i};
    sort_keyed(m, &k, &spare, 1);
    for (size_t i = 0; i < k.n; i++) {
        BoxAt b = AT(by, AT(k, i).v);
        if (!out.n || memcmp(&AT(out, out.n - 1), &b, sizeof b)) PUSH(m, out, b);
    }
    return out;
}
/// The boxes with skin in them or near.
static bool boxes_there(Mem *m, const HideGround *g, float wide_, BoxAts *out, const char **why) {
    enum { MOST = 400000 };
    // A table of those there are, to keep each once.
    BoxAts at = {0};
    Flags used = {0};
    size_t size = 1 << 16;
    SIZED(m, at, size);
    SIZED(m, used, size);
    FILL(used, 0);
    for (size_t t = 0; t < faces_of(g->mesh); t++) {
        V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
        for (size_t k = 0; k < 3; k++) {
            V3 p = AT(g->mesh->at, AT(g->mesh->corners, t * 3 + k));
            lo = lower(lo, p);
            hi = upper(hi, p);
        }
        float half = 0.5f * wide_;
        BoxAt a = boxed(sub(lo, v3(half, half, half)), wide_), b = boxed(add(hi, v3(half, half, half)), wide_);
        uint64_t many = 1;
        // By 64 bits, and no further than it matters: a face from near to 2^31 boxes away was counted as none and put in whole.
        for (int k = 0; k < 3; k++) many = many > 512 ? many : many * (uint64_t)((int64_t)b.c[k] - a.c[k] + 1);
        if (many > 512) continue;
        // Counted in 64 bits: the last box may be the last there is a number for.
        for (int64_t x = a.c[0]; x <= b.c[0]; x++) for (int64_t y = a.c[1]; y <= b.c[1]; y++) for (int64_t z = a.c[2]; z <= b.c[2]; z++) {
            BoxAt k = {{(int32_t)x, (int32_t)y, (int32_t)z}};
            size_t i = mixed_up(k) & (size - 1);
            while (AT(used, i) && memcmp(&AT(at, i), &k, sizeof k)) i = (i + 1) & (size - 1);
            if (AT(used, i)) continue;
            AT(used, i) = 1;
            AT(at, i) = k;
            PUSH(m, *out, k);
            if (out->n * 2 <= size) continue;
            size *= 2;
            SIZED(m, at, size);
            SIZED(m, used, size);
            FILL(used, 0);
            for (size_t j = 0; j < out->n; j++) {
                size_t to = mixed_up(AT(*out, j)) & (size - 1);
                while (AT(used, to)) to = (to + 1) & (size - 1);
                AT(used, to) = 1;
                AT(at, to) = AT(*out, j);
            }
        }
        if (out->n > MOST) {
            *why = rig_words(m, "crust() `size` is %s, too small for a body this large: over 400000 plates", rig_num(m, wide_));
            return false;
        }
    }
    *out = in_order(m, *out);
    return true;
}

bool crust_lay(Site *w, const RCrust *c, const HideGround *g, HideWheres of, size_t places, RTexts *made, const char **why) {
    Soup *s = w->s;
    Mem *m = s->m;
    const GraftCrust *kind = graft_crust(c->kind);
    if (!kind) { *why = "no such crust"; return false; }
    float wide_ = (float)c->size;
    // ---- where plates may be: places strewn in boxes by the skin there, each brought down onto it
    Work work = {.m = m, .c = c, .g = g, .of = of, .wide = wide_, .level = 0.86f - 0.66f * (float)c->much, .seed = w->seed};
    if (!boxes_there(m, g, wide_, &work.there, why)) return false;
    size_t n = work.there.n;
    work.pieces = HIDE_PIECES(m, Seeds, n, GRAIN);
    share(n, GRAIN, s->threads, find_seeds, &work);
    Bed bed = {.wide = wide_, .thick = (float)c->thick, .seed = w->seed, .kind = kind, .fine = w->fine};
    HIDE_JOINED(m, work.pieces, n, GRAIN, bed.seeds);
    size_t live = 0;
    for (size_t i = 0; i < bed.seeds.n; i++) live += AT(bed.seeds, i).much > 0.f;
    if (!live) { *why = "crust() found no skin there to grow out of: a place that is there, or a larger `much` or `reach`"; return false; }
    bed.grid = grid_of(m, &bed.seeds, false, wide_ * 1.5f);
    Grid living = grid_of(m, &bed.seeds, true, wide_ * 1.5f);
    // ---- the skin as fine there as its plates are seen, and out by what they are thick
    Fine fine = {&living, &bed.seeds, wide_, 0.f};
    float area = -0.f;
    for (size_t t = 0; t < faces_of(g->mesh); t++) {
        V3 p[3];
        for (size_t k = 0; k < 3; k++) p[k] = AT(g->mesh->at, AT(g->mesh->corners, t * 3 + k));
        area += far_at(&fine, mul(add(add(p[0], p[1]), p[2]), 1.f / 3.f)) < 0.8f * wide_ ? len(cross(sub(p[1], p[0]), sub(p[2], p[0]))) / 2.f : 0.f;
    }
    const float *most_ = w->fine ? FINE : LIGHT;
    fine.cell = mostf(wide_ * (w->fine ? 0.026f : 0.15f), sqrtf(3.4f * area / leastf(most_[0], most_[1] / (float)places)));
    soup_finer(s, (SizeAsk){&fine, size_at});
    SIZED(m, work.skin, s->p.n);
    FILL(work.skin, 0);
    for (size_t i = 0; i < s->t.n; i++) for (size_t k = 0; k < 3; k++) if (!AT(s->t, i).part) AT(work.skin, AT(s->t, i).c[k].v) = 1;
    SIZED(m, work.says, s->p.n);
    work.bed = &bed;
    work.p = &s->p;
    share(s->p.n, 1024, s->threads, find_says, &work);
    for (size_t v = 0; v < s->p.n; v++) {
        Says say = AT(work.says, v);
        Point *p = &AT(s->p, v);
        if (say.out <= 0.f && say.mark <= 0.f) continue;
        p->at = add(p->at, mul(p->up, say.out));
        const Seed *a = &AT(bed.seeds, say.of);
        if (say.mark > p->crust[0]) { p->crust[0] = say.mark; p->crust[1] = a->rand[2]; }
        if (say.stiff > 0.f) p->hang = soup_hang(s, p->hang, a->hang, say.stiff);
        AT(s->touched, v) = 1;
    }
    // ---- spikes, up and out from the middle of thick plates
    Site was = *w;
    bool any = false;
    Closes near = {0};
    for (size_t i = 0; i < bed.seeds.n; i++) {
        const Seed *a = &AT(bed.seeds, i);
        if (a->rand[3] >= (float)c->spikes || a->off > 0.5f * wide_ * wide_) continue;
        float long_ = (float)c->long_ * (0.22f + 0.78f * a->rand[0] * a->rand[0]) * ease((a->much - 0.35f) / 0.5f);
        if (long_ < 0.12f * (float)c->long_) continue;
        RGraftHorn h = {.kind = recipe_words("spur"), .long_ = (double)long_, .thick = (double)(0.36f * long_ + 0.34f * wide_), .bend = 18. + 22. * (double)a->rand[2], .lean = 24.,
            .many = 1, .uneven = 0.35, .mat = c->mat};
        w->frame = site_new(add(a->at, mul(a->up, bed_at(m, &bed, a->at, a->up, &near).out * 0.8f)), unit(a->up), 0.f);
        w->seed = was.seed + 1 + (uint32_t)i * 131;
        RTexts none = {0};
        if (!horn_grow(w, &h, a->up.c[0] < 0.f, &none, why)) return false;
        any = true;
    }
    *w = was;
    if (any) PUSH(m, *made, c->mat);
    return true;
}
