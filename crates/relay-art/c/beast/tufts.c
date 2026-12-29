// src/rig/beast/tufts.rs in C: hair long enough to have a shape: the locks of a ruff and a brush, a mane, a forelock, a horse's tail. Meshes, as
// a person's locks are, each going with the skin under it. They are materials of their own, `Fur` and `Hair`, so that strands can take their
// place.
#include "beast/work.h"

static float die(size_t i, uint32_t k, uint32_t seed) { return (float)(stirred((uint32_t)i * 0x9e3779b9u ^ k * 0x85ebca6bu ^ seed * 0xc2b2ae35u) >> 8) / 16777216.f; }
/// The skin's distance and its outward way on both sides of the middle.
static float off(const FleshField *f, V3 p) { return flesh_at(f, left_of(p)); }
static V3 out_of(const FleshField *f, V3 p) {
    V3 g = unit(flesh_slope(f, left_of(p), 0.004f));
    return p.c[0] < 0.f ? mirrored(g) : g;
}
/// What the locks grow on.
typedef struct { const FleshField *f; const BeastHead *h; const BeastPlan *p; const BeastBones *bones; } Under;
/// Hair goes with the skin under it, however far its end stands off.
static SharesList held(Mem *m, const Under *u, V3s at) {
    V3s on = {0};
    for (size_t i = 0; i < at.n; i++) {
        V3 q = AT(at, i);
        for (int k = 0; k < 3; k++) q = sub(q, mul(out_of(u->f, q), mostf(off(u->f, q), 0.f)));
        PUSH(m, on, q);
    }
    return holds_hang(m, u->f, u->p, u->h, u->bones, on, 1);
}
static void join(Mem *m, BeastLocks *to, const BeastLocks *l) {
    bits_join(m, &to->skin, &l->skin);
    for (size_t i = 0; i < l->up.n; i++) PUSH(m, to->up, AT(l->up, i));
    for (size_t i = 0; i < l->hang.n; i++) PUSH(m, to->hang, AT(l->hang, i));
}

// ---- fur
enum { LINE = 4 };
typedef struct { V3 p, o, side; } OnBlade;
static OnBlade on_blade(const V3 *line, const V3 *over, float t) {
    float x = withinf(t, 0.f, 1.f) * (float)(LINE - 1);
    size_t i = place((double)x);
    if (i > LINE - 2) i = LINE - 2;
    float k = x - (float)i;
    V3 o = unit(lerp(over[i], over[i + 1], k));
    return (OnBlade){lerp(line[i], line[i + 1], k), o, unit(cross(o, unit(sub(line[i + 1], line[i]))))};
}
/// A lock's upper side alone, which lies on what is under it: three across at its root, four in its middle, and from there three points, none as
/// long as the next. `ends`: how far each goes, of the whole.
static BeastLocks blade(Mem *m, const V3 *line, const V3 *over, float wide, float high, const float ends[3]) {
    static const float ACROSS[7] = {-1.f, 0.f, 1.f, -1.f, -0.36f, 0.36f, 1.f};
    static const Tri FACES[5] = {{{0, 4, 1}}, {{0, 3, 4}}, {{1, 4, 5}}, {{1, 5, 2}}, {{2, 5, 6}}};
    BeastLocks s = {0};
    for (int i = 0; i < 7; i++) {
        bool root = i < 3;
        float k = ACROSS[i];
        OnBlade b = on_blade(line, over, root ? 0.f : 0.42f);
        PUSH(m, s.skin.at, add(b.p, add(mul(b.side, wide * (root ? 0.72f : 1.f) * k), mul(b.o, high * (1.f - k * k) * (root ? 0.3f : 1.f)))));
        PUSH(m, s.up, unit(add(b.o, mul(b.side, 0.22f * k))));
    }
    for (int i = 0; i < 5; i++) PUSH(m, s.skin.tris, FACES[i]);
    for (uint32_t i = 0; i < 3; i++) {
        float e = ends[i], k = (float)i - 1.f;
        OnBlade b = on_blade(line, over, e);
        PUSH(m, s.skin.at, add(b.p, mul(b.side, wide * (0.80f - 0.25f * e) * k)));
        PUSH(m, s.up, unit(add(b.o, mul(b.side, 0.22f * k))));
        PUSH(m, s.skin.tris, (Tri){{4 + i, 3 + i, 7 + i}});
    }
    return s;
}

/// Triangles in a lock of fur.
#define EACH 8.f
LIST(BeastLocks, LocksList);
typedef struct { Mem *m; Under u; const BeastHide *hide; const Rind *skin; float big; uint32_t seed; Flags on; Strewn roots; LocksList locks; } Furring;
static float thick_of(const Furring *w, V3 q) { return beast_coat_at(w->u.p, q, beast_of_place(w->u.h, q)); }
static float size_of(const Furring *w, V3 q) { return withinf(thick_of(w, q) * 0.70f, 0.013f, 0.046f); }
static StrewnLike like_of(const void *of, V3 q, V3 n) { const Furring *w = of; return (StrewnLike){size_of(w, q) * w->big, beast_lie(w->hide, q, n).way}; }
static V3 middle(const Rind *s, size_t t) {
    V3 c = v3(0.f, 0.f, 0.f);
    for (int k = 0; k < 3; k++) c = add(c, AT(s->at, AT(s->tris, t).v[k]));
    return mul(c, 1.f / 3.f);
}
/// On the head only what is behind the eyes: the face is short.
static void on_some(void *of, size_t a, size_t to) {
    Furring *w = of;
    for (size_t t = a; t < to; t++) {
        V3 c = middle(w->skin, t), q = beast_of_place(w->u.h, c);
        AT(w->on, t) = thick_of(w, c) > 0.011f && !(q.c[1] > 0.46f && fabsf(q.c[0]) < 0.8f) && beast_in_ear(w->u.h, c) < 0.5f && flesh_from_part(w->u.f, left_of(c), PART_BIT(PART_EAR)) > 0.004f;
    }
}
static void fur_some(void *of, size_t a, size_t to) {
    Furring *w = of;
    const FleshField *f = w->u.f;
    for (size_t i = a; i < to; i++) {
        const Spot *s = &AT(w->roots.spots, i);
        float r[7], k = thick_of(w, s->at);
        for (uint32_t j = 0; j < 7; j++) r[j] = die(i, j, w->seed);
        float long_ = s->size * (2.7f + 1.3f * r[0]), bend = (r[1] - 0.5f) * 0.5f;
        V3 q = s->at, line[LINE], over[LINE];
        for (int j = 0; j < LINE; j++) {
            float t = (float)j / 3.f;
            V3 n = out_of(f, q);
            // Out of the coat at its root, standing off it at its end.
            float gap = k * (-0.10f + (0.30f + 0.34f * r[2]) * t * t);
            q = add(q, mul(n, gap - off(f, q)));
            line[j] = q, over[j] = n;
            V3 way = beast_lie(w->hide, q, n).way;
            way = unit(add(way, mul(cross(n, way), bend * t)));
            q = add(q, mul(way, long_ / 3.f));
        }
        BeastLocks l = blade(w->m, line, over, s->size * (0.52f + 0.2f * r[3]), k * 0.12f, (float[3]){0.70f + 0.22f * r[4], 0.88f + 0.12f * r[5], 0.70f + 0.22f * r[6]});
        l.hang = held(w->m, &w->u, l.skin.at);
        AT(w->locks, i) = l;
    }
}
/// Locks where the coat is long: on the ruff, the chest, the breeches, the tail. Of about so many triangles. None: no points.
BeastLocks tufts_fur(Mem *m, const FleshField *f, const BeastHead *h, const BeastHide *hide, const BeastPlan *p, const BeastBones *bones, const Rind *skin, float tris, uint32_t seed, unsigned threads) {
    Mem own;
    mem_open(&own);
    Furring w = {.m = m, .u = {f, h, p, bones}, .hide = hide, .skin = skin, .seed = seed, .big = 1.f};
    SIZED(&own, w.on, skin->tris.n);
    share(skin->tris.n, 256, threads, on_some, &w);
    // As large as so many need to be to cover it all.
    float many = -0.f;
    for (size_t t = 0; t < skin->tris.n; t++) {
        if (!AT(w.on, t)) continue;
        V3 a = AT(skin->at, AT(skin->tris, t).v[0]), b = AT(skin->at, AT(skin->tris, t).v[1]), c = AT(skin->at, AT(skin->tris, t).v[2]);
        many += len(cross(sub(b, a), sub(c, a))) / 2.f / sq(size_of(&w, mul(add(add(a, b), c), 1.f / 3.f)) * 1.f);
    }
    many = many * 0.95f;
    w.big = mostf(sqrtf(many * EACH / mostf(tris, EACH)), 1.f);
    BeastLocks all = {0};
    w.roots = strewn_over(&own, skin->at, skin->tris, w.on, (StrewnAsk){like_of, &w}, 1.f, seed, threads);
    SIZED(&own, w.locks, w.roots.spots.n);
    share(w.roots.spots.n, 8, threads, fur_some, &w);
    for (size_t i = 0; i < w.locks.n; i++) join(m, &all, &AT(w.locks, i));
    // None goes into the floor.
    for (size_t i = 0; i < all.skin.at.n; i++) { V3 *q = &AT(all.skin.at, i); q->c[2] = mostf(q->c[2], 0.003f); }
    mem_close(&own);
    return all;
}

// ---- hair that hangs
/// A lock that is seen from both sides, lit as the whole it is part of.
static BeastLocks whole_lock(Mem *m, const V3 *line, const V3 *over, size_t n, float wide, float thick) {
    BeastLocks l = {.skin = bits_lock(m, line, over, n, wide, thick, false)};
    for (size_t v = 0; v < l.skin.at.n; v++) {
        size_t i = v / 3 < n - 1 ? v / 3 : n - 1;
        PUSH(m, l.up, unit(add(over[i], mul(unit(sub(AT(l.skin.at, v), line[i])), 0.35f))));
    }
    return l;
}
/// The line inside a neck that a mane grows along, over the poll and on to between the ears, with what is over it.
OverLines tufts_crest(Mem *m, const BeastPlan *p, const BeastHead *h) {
    V3s neck = trunk_neck(m, p);
    OverLines line = {0};
    for (size_t i = 0; i < neck.n; i++) {
        V3 a = AT(neck, i ? i - 1 : 0), b = AT(neck, i + 1 < neck.n ? i + 1 : i), over = unit(v3(0.f, b.c[2] - a.c[2], a.c[1] - b.c[1]));
        if (i + 1 == neck.n) over = unit(add(over, h->up));
        PUSH(m, line, (OverLine){AT(neck, i), over});
    }
    PUSH(m, line, (OverLine){beast_head_p(h, 0.f, 0.11f, 0.f), h->up});
    return line;
}

/// Locks of a mane, a forelock and a tail, and the triangles of one.
static const size_t MANE[4] = {120, 26, 96, 30};
#define LOCK 50.f
void tufts_of_mane(const BeastPlan *p, float tris, float out[2]) {
    float all = LOCK * (float)((p->mane > 0.f ? MANE[0] + MANE[1] : 0) + (p->brush.n ? MANE[2] : 0) + (plan_beard(p) > 0.f ? MANE[3] : 0));
    out[0] = all <= 0.f ? 1.f : withinf(tris / all, 0.3f, 1.f);
    out[1] = all <= 0.f ? 0.f : out[0] * all;
}
typedef struct { Mem *m; Under u; uint32_t seed; float share, wider; BeastLocks out; } Maning;
static size_t locks_of(const Maning *w, int k) { return place((double)roundf((float)MANE[k] * w->share)); }
static void put_whole(Maning *w, const V3 *line, const V3 *over, size_t n, float wide, float thick) {
    BeastLocks l = whole_lock(w->m, line, over, n, wide, thick);
    l.hang = held(w->m, &w->u, l.skin.at);
    join(w->m, &w->out, &l);
}
static void neck_locks(Maning *w) {
    const FleshField *f = w->u.f;
    const BeastPlan *p = w->u.p;
    // Up the crest, over the poll and on to between the ears, with what is over it at each place.
    OverLines line = tufts_crest(w->m, p, w->u.h);
    Floats far = {0};
    float sum = 0.f;
    for (size_t i = 0; i < line.n; i++) { if (i) sum += len(sub(AT(line, i).at, AT(line, i - 1).at)); PUSH(w->m, far, sum); }
    size_t many = locks_of(w, 0);
    for (size_t i = 0; i < many; i++) {
        enum { ROWS = 6 };
        float r[7];
        for (uint32_t j = 0; j < 7; j++) r[j] = die(i, j, w->seed + 5);
        float t = 0.07f + 0.92f * ((float)i + 1.5f * r[0]) / ((float)many + 1.f), x = withinf(t, 0.f, 1.f) * sum;
        size_t e = 0;
        while (e < far.n - 2 && !(x <= AT(far, e + 1))) e++;
        float k = (x - AT(far, e)) / mostf(AT(far, e + 1) - AT(far, e), 1e-6f), z = 0.f;
        V3 c = lerp(AT(line, e).at, AT(line, e + 1).at, k), over = unit(lerp(AT(line, e).over, AT(line, e + 1).over, k));
        // Out to the crest.
        while (z < 0.4f && off(f, add(c, mul(over, z))) < 0.f) z += 0.004f;
        V3 q = add(add(c, mul(over, z - 0.017f)), v3((r[1] - 0.5f) * 0.016f, 0.f, 0.f));
        // A few fall to the other side; the hair is shorter at the withers and at the poll.
        float side = r[2] < 0.06f ? -1.f : 1.f, long_ = p->mane * (0.62f + 0.55f * r[3]) * (0.45f + 0.55f * ease(t * 3.2f)) * (0.72f + 0.28f * ease((1.f - t) * 6.f));
        V3 way = unit(add(mul(over, 0.55f), v3(0.75f * side, 0.f, 0.f))), path[ROWS + 1], up[ROWS + 1];
        for (int j = 0; j <= ROWS; j++) {
            V3 n = out_of(f, q);
            float gap = 0.003f + 0.013f * r[4] + 0.004f * (float)j / (float)ROWS, d = off(f, q);
            if (j > 0 && d < gap) q = add(q, mul(n, gap - d));
            path[j] = q, up[j] = n;
            V3 fall = unit(v3(0.10f * side, 0.10f + 0.45f * (r[5] - 0.5f), -1.f));
            way = unit(add(mul(way, 0.42f), mul(fall, 0.62f)));
            q = add(q, mul(way, long_ / (float)ROWS));
        }
        put_whole(w, path, up, ROWS + 1, 0.021f * w->wider * (0.8f + 0.6f * r[6]), 0.0055f);
    }
}
static void forelock(Maning *w) {
    const FleshField *f = w->u.f;
    const BeastHead *h = w->u.h;
    size_t many = locks_of(w, 1);
    for (size_t i = 0; i < many; i++) {
        float r[5];
        for (uint32_t j = 0; j < 5; j++) r[j] = die(i, j, w->seed + 9);
        float x = ((float)i / (float)(many - 1) - 0.5f) * 0.11f, long_ = w->u.p->mane * (0.60f + 0.55f * r[1]) * (1.f - 5.f * fabsf(x));
        V3 q = beast_head_p(h, x, 0.03f + 0.03f * r[0], beast_outline(h, 0.04f).top * 0.98f), way = unit(add(mul(h->ahead, 0.7f), mul(h->up, 0.6f))), path[7], up[7];
        for (int j = 0; j <= 6; j++) {
            V3 n = out_of(f, q);
            float d = off(f, q), gap = 0.002f + 0.010f * r[2];
            if (j > 0 && d < gap) q = add(q, mul(n, gap - d));
            path[j] = q, up[j] = n;
            way = unit(add(mul(way, 0.4f), v3(x * 0.9f + 0.22f * (r[4] - 0.5f), -0.10f, -0.6f)));
            q = add(q, mul(way, long_ / 6.f));
        }
        put_whole(w, path, up, 7, 0.015f * w->wider * (0.8f + 0.6f * r[3]), 0.0045f);
    }
}
/// A tuft that hangs from the chin, its longest hairs in the middle.
static void beard(Maning *w) {
    const FleshField *f = w->u.f;
    const BeastHead *h = w->u.h;
    size_t many = locks_of(w, 3);
    for (size_t i = 0; i < many; i++) {
        float r[6];
        for (uint32_t j = 0; j < 6; j++) r[j] = die(i, j, w->seed + 13);
        float x = (r[0] - 0.5f) * 0.11f, t = beast_front(h) - 0.30f + 0.22f * r[1], long_ = plan_beard(w->u.p) * (0.70f + 0.45f * r[2]) * (1.f - 5.f * fabsf(x)) * (1.f - 0.45f * fabsf(r[1] - 0.6f));
        V3 q = beast_head_p(h, x, t, beast_outline(h, t).bottom + 0.012f), way = unit(add(mul(h->up, -0.8f), v3(0.6f * x, 0.f, -0.5f))), path[7], up[7];
        for (int j = 0; j <= 6; j++) {
            path[j] = q, up[j] = unit(v3(x * 14.f, -0.5f + 1.6f * (r[1] - 0.5f), 0.1f));
            way = unit(add(mul(way, 0.5f), v3(x * 0.5f + 0.16f * (r[4] - 0.5f), 0.06f + 0.20f * (r[5] - 0.5f), -0.6f)));
            q = add(q, mul(way, long_ / 6.f));
        }
        put_whole(w, path, up, 7, 0.013f * w->wider * (0.8f + 0.6f * r[3]), 0.0045f);
    }
}
/// Round a line down the dock and on past its end: `n` steps of it, `bone` of them the tail's.
typedef struct { const BeastPlan *p; V3s mid; size_t n, bone; } Dock;
static V3 dock_at(const Dock *d, float s) {
    float x = withinf(s, 0.f, 1.f) * (float)d->n;
    size_t i = place((double)x);
    if (i > d->n - 1) i = d->n - 1;
    return lerp(AT(d->mid, i), AT(d->mid, i + 1), x - (float)i);
}
static float dock_wide(const Dock *d, float s) {
    float x = s * (float)d->n, skin = 0.f;
    size_t i = place((double)x);
    if (i < d->bone) { float a = AT(d->p->tail, i).c[2]; skin = a + (AT(d->p->tail, i + 1).c[2] - a) * (x - (float)i); }
    return mostf(skin, 0.012f) + d->p->bushy * (ease(s * 2.2f) * (1.f - 0.72f * ease((s - 0.55f) / 0.45f)));
}
static void hang_on_tail(Maning *w, BeastLocks *l) {
    for (size_t i = 0; i < l->skin.at.n; i++) PUSH(w->m, l->hang, holds_tail(w->m, w->u.bones, AT(l->skin.at, i)));
    join(w->m, &w->out, l);
}
static void tail_locks(Maning *w) {
    enum { CORE = 14, ROWS = 7 };
    const BeastPlan *p = w->u.p;
    Dock d = {.p = p, .bone = p->tail.n - 1, .n = p->tail.n + p->brush.n - 1};
    for (size_t i = 0; i < p->tail.n; i++) PUSH(w->m, d.mid, aside(AT(p->tail, i).c[0], AT(p->tail, i).c[1], 0.f));
    for (size_t i = 0; i < p->brush.n; i++) PUSH(w->m, d.mid, AT(p->brush, i));
    // What is behind the locks.
    V3 core[CORE + 1];
    Row2 thick[CORE + 1];
    for (int i = 0; i <= CORE; i++) {
        float s = 0.10f + 0.82f * (float)i / (float)CORE, r = dock_wide(&d, s) * (i == CORE ? 0.25f : 0.72f);
        core[i] = dock_at(&d, s), thick[i] = (Row2){{r * 0.8f, r}};
    }
    BeastLocks behind = {.skin = bits_tube(w->m, core, thick, CORE + 1, v3(0.f, 1.f, 0.3f), 9)};
    for (size_t i = 0; i < behind.skin.at.n; i++) PUSH(w->m, behind.up, v3(0.f, 0.f, 0.f));
    hang_on_tail(w, &behind);
    size_t many = locks_of(w, 2);
    for (size_t i = 0; i < many; i++) {
        float r[5], turn = (float)i * 2.399963f;
        for (uint32_t j = 0; j < 5; j++) r[j] = die(i, j, w->seed + 13);
        float from = 0.03f + 0.45f * r[0] * r[0], to = 0.72f + 0.30f * r[1], ring = 0.70f + 0.42f * r[2];
        V3 path[ROWS + 1], up[ROWS + 1], x = v3(1.f, 0.f, 0.f);
        for (int j = 0; j <= ROWS; j++) {
            float t = (float)j / (float)ROWS, s = from + (to - from) * t, a = turn + 0.5f * (r[3] - 0.5f) * t;
            V3 along = unit(sub(dock_at(&d, leastf(s + 0.02f, 1.f)), dock_at(&d, s - 0.02f))), y = unit(cross(along, x)), o = add(mul(x, cosf(a) * 0.82f), mul(y, sinf(a)));
            path[j] = add(dock_at(&d, s), mul(o, dock_wide(&d, s) * ring * ease(t * 3.f + 0.30f)));
            up[j] = unit(o);
        }
        BeastLocks l = whole_lock(w->m, path, up, ROWS + 1, p->bushy * sqrtf(w->wider) * (0.42f + 0.3f * r[4]), 0.007f);
        hang_on_tail(w, &l);
    }
}
/// A mane down one side of the neck, a forelock between the ears, and the hair of the tail; `share` of their locks. None: no points.
BeastLocks tufts_mane(Mem *m, const FleshField *f, const BeastHead *h, const BeastPlan *p, const BeastBones *bones, float share_, uint32_t seed) {
    Maning w = {.m = m, .u = {f, h, p, bones}, .seed = seed, .share = share_, .wider = 1.f / share_};
    if (p->mane > 0.f) neck_locks(&w), forelock(&w);
    if (p->brush.n) tail_locks(&w);
    if (plan_beard(p) > 0.f) beard(&w);
    return w.out;
}
