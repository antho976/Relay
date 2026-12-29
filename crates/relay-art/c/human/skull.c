#include "human/skull.h"
#include "human/files.h"
#include "human/speak.h"
#include "tex/noise.h"
#include <float.h>
#include <stdlib.h>

/// meshoptimizer's simplifier (solid/thin.c). Said here again: solid/in.h has other things by the names of ours.
Ids thin_checked(Mem *mem, Ids index, V3s at, Floats wears, Floats weights, Flags held, size_t aim, float error, uint32_t options);
enum { ABSOLUTE = 4 };

static inline float square(float x) { return x * x; }
static inline V3 none3(void) { return v3(0.f, 0.f, 0.f); }
static inline size_t beside_n(const Scan *s, size_t i) { return AT(s->beside_from, i + 1) - AT(s->beside_from, i); }
static inline const uint32_t *beside(const Scan *s, size_t i) { return SPAN(s->beside, AT(s->beside_from, i), beside_n(s, i)); }

// ---- lines, and places on triangles
Carried skull_shares(V3 p, Tri t, V3s at) {
    V3 a = sub(AT(at, t.v[1]), AT(at, t.v[0])), b = sub(AT(at, t.v[2]), AT(at, t.v[0])), q = sub(p, AT(at, t.v[0]));
    float aa = dot(a, a), ab = dot(a, b), bb = dot(b, b), qa = dot(q, a), qb = dot(q, b), d = aa * bb - ab * ab;
    if (fabsf(d) < 1e-20f) return (Carried){t, v3(1.f, 0.f, 0.f)};
    float v = withinf((bb * qa - ab * qb) / d, 0.f, 1.f), w = withinf((aa * qb - ab * qa) / d, 0.f, 1.f), u = mostf(1.f - v - w, 0.f), s = u + v + w;
    return (Carried){t, v3(u / s, v / s, w / s)};
}
float skull_read(const V2 *l, size_t n, float x) {
    if (!n) return 0.f;
    if (x <= l[0].c[0]) return l[0].c[1];
    size_t k = 0, many = n;
    while (many) { size_t h = many / 2; if (l[k + h].c[0] < x) { k += h + 1; many -= h + 1; } else many = h; }
    if (k >= n) return l[n - 1].c[1];
    if (!k) return l[0].c[1];
    V2 a = l[k - 1], b = l[k];
    return a.c[1] + (b.c[1] - a.c[1]) * (x - a.c[0]) / mostf(b.c[0] - a.c[0], 1e-9f);
}
static void in_order(V2s l) {
    for (size_t i = 1; i < l.n; i++) { V2 x = AT(l, i); size_t k = i; while (k && rank(AT(l, k - 1).c[0]) > rank(x.c[0])) { AT(l, k) = AT(l, k - 1); k--; } AT(l, k) = x; }
}
V2s skull_level(Mem *m, V2s given) {
    V2s l = {0};
    SIZED(m, l, given.n);
    copy(l.p, given.p, l.n * sizeof *l.p);
    in_order(l);
    size_t n = 0;
    for (size_t i = 0; i < l.n; i++) if (!n || !(AT(l, i).c[0] - AT(l, n - 1).c[0] < 1e-6f)) { V2 x = AT(l, i); AT(l, n) = x; n++; }
    l.n = n;
    return l;
}
bool skull_scanned(const HumanRecipe *h) { return strcmp(h->kind, "toon") && strcmp(h->kind, "ogre") && strcmp(h->kind, "orc") && strcmp(h->kind, "troll"); }

// ---- the file, as assets/scan/make.py packs it; it is the program's own
typedef struct { const unsigned char *p; size_t n; } Reads;
static const unsigned char *took(Reads *r, size_t n) { if (n > r->n) give_up("the scans' file ends too soon"); const unsigned char *p = r->p; r->p += n; r->n -= n; return p; }
static uint32_t number(Reads *r) { const unsigned char *b = took(r, 4); return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
static void name_of(Reads *r, char out[17]) { memcpy(out, took(r, 16), 16); out[16] = 0; }
static Flags small(Mem *m, Reads *r) { Flags f = {0}; uint32_t n = number(r); SIZED(m, f, n); copy(f.p, took(r, n), n); took(r, (4 - n % 4) % 4); return f; }
static Floats block(Mem *m, Reads *r) {
    Floats f = {0};
    uint32_t n = number(r), step = number(r);
    float by;
    memcpy(&by, &step, 4);
    const unsigned char *b = took(r, 2 * (size_t)n);
    SIZED(m, f, n);
    for (size_t i = 0; i < n; i++) AT(f, i) = (float)(int16_t)(uint16_t)(b[i * 2] | b[i * 2 + 1] << 8) * by;
    return f;
}
static V3s places(Mem *m, Reads *r) { Floats f = block(m, r); return (V3s){(V3 *)(void *)f.p, f.n / 3, f.n / 3}; }
static void faces(Mem *m, Reads *r, Ids *from, Ids *v) {
    uint32_t n = number(r), all = number(r);
    const unsigned char *b = took(r, 2 * (size_t)all);
    took(r, (4 - 2 * (size_t)all % 4) % 4);
    PUSH(m, *from, 0);
    for (size_t i = 0, f = 0; f < n; f++) {
        if (i >= all) give_up("the scans' file has a face that is not there");
        size_t k = (size_t)(b[i * 2] | b[i * 2 + 1] << 8);
        if (k >= all - i) give_up("the scans' file has a face that is not whole");
        for (size_t j = i + 1; j <= i + k; j++) PUSH(m, *v, (uint32_t)(b[j * 2] | b[j * 2 + 1] << 8));
        PUSH(m, *from, (uint32_t)v->n);
        i += k + 1;
    }
}

// ---- what years do to the shape of a face, on the usual scan, so that it lies on the same points of everybody's: what sinks in or hangs,
// and the folds. Nobody scanned was old. Nothing within the lids and lips moves, which the rest of the head's making says.
typedef struct { V3 at, r, by; float up; } Sunk;                    // a place, its reach, how far its middle goes: across, back and up, and out of the skin
typedef struct { V3 at; float deep, out; } FoldAt;                  // how deep it is there, and how far the skin stands out beside it, away from the nose
typedef struct { FoldAt line[5]; int n; float wide; } Fold;
static const Sunk SUNK[11] = {
    // The temples, the hollow under the cheekbone, the pad on it that has slid down.
    {{{6.6f, -5.4f, 3.4f}}, {{2.6f, 4.0f, 3.8f}}, {{0.f, 0.f, 0.f}}, -0.36f}, {{{5.4f, -6.4f, -5.0f}}, {{2.3f, 3.6f, 2.8f}}, {{0.f, 0.f, 0.f}}, -0.38f},
    {{{3.9f, -8.8f, -2.9f}}, {{2.4f, 2.2f, 1.9f}}, {{0.f, 0.16f, -0.08f}}, 0.f},
    // The jaw's edge beside the chin.
    {{{4.3f, -7.4f, -9.8f}}, {{2.2f, 2.8f, 2.1f}}, {{0.24f, -0.12f, -0.42f}}, 0.f},
    // The brow, its outer end on the lid.
    {{{4.7f, -8.3f, 1.45f}}, {{2.2f, 2.2f, 1.4f}}, {{0.f, -0.03f, -0.30f}}, 0.f}, {{{3.0f, -9.2f, 1.7f}}, {{2.4f, 2.0f, 1.1f}}, {{0.f, 0.14f, -0.06f}}, 0.f},
    // The nose's tip, the lip under it, the skin under the chin.
    {{{0.f, -12.2f, -4.0f}}, {{2.0f, 2.4f, 1.8f}}, {{0.f, 0.03f, -0.20f}}, 0.f}, {{{0.f, -10.9f, -6.0f}}, {{3.4f, 2.2f, 1.6f}}, {{0.f, 0.10f, -0.12f}}, 0.f},
    {{{0.f, -7.2f, -12.2f}}, {{3.2f, 4.0f, 1.9f}}, {{0.f, 0.f, -0.35f}}, 0.f},
    // Ears grow all one's life.
    {{{8.0f, 1.0f, -4.9f}}, {{2.2f, 2.4f, 2.4f}}, {{0.f, 0.f, -0.40f}}, 0.f}, {{{8.6f, 1.5f, -0.4f}}, {{2.0f, 3.2f, 2.2f}}, {{0.05f, 0.04f, 0.14f}}, 0.f},
};
static const Fold FOLDS[3] = {
    {{{{{1.95f, -9.8f, -3.7f}}, 0.10f, 0.05f}, {{{2.35f, -9.7f, -4.7f}}, 0.20f, 0.15f}, {{{2.85f, -9.4f, -5.7f}}, 0.20f, 0.20f}, {{{3.25f, -9.1f, -6.7f}}, 0.15f, 0.16f}, {{{3.45f, -8.8f, -7.5f}}, 0.03f, 0.03f}}, 5, 0.42f},
    {{{{{2.95f, -9.1f, -7.5f}}, 0.04f, 0.02f}, {{{3.2f, -8.9f, -8.4f}}, 0.13f, 0.10f}, {{{3.25f, -8.6f, -9.4f}}, 0.13f, 0.12f}, {{{3.1f, -8.5f, -10.3f}}, 0.04f, 0.08f}}, 4, 0.40f},
    // The trough round the bag under the eye; its bag lies over it.
    {{{{{1.55f, -9.2f, -0.95f}}, 0.08f, 0.f}, {{{1.95f, -9.4f, -1.65f}}, 0.15f, 0.06f}, {{{2.75f, -9.4f, -2.05f}}, 0.13f, 0.12f}, {{{3.7f, -8.9f, -1.95f}}, 0.08f, 0.10f}, {{{4.5f, -8.1f, -1.45f}}, 0.02f, 0.02f}}, 5, 0.34f},
};
static V3 aged(V3 p, uint8_t lid, uint8_t lip, uint8_t is) {
    float much = is & 1 ? 0.f : withinf(((float)lid - 3.f) / 4.f, 0.f, 1.f) * withinf(((float)lip - 8.f) / 8.f, 0.f, 1.f);
    if (much == 0.f) return none3();
    V3 out = unit(v3(p.c[0], p.c[1] + 1.f, 0.f)), d = none3();
    for (int i = 0; i < 11; i++) {
        const Sunk *s = &SUNK[i];
        float q = sqrtf(square((p.c[0] - s->at.c[0]) / s->r.c[0]) + square((p.c[1] - s->at.c[1]) / s->r.c[1]) + square((p.c[2] - s->at.c[2]) / s->r.c[2]));
        d = add(d, mul(add(s->by, mul(out, s->up)), easef(1.f - q)));
    }
    for (int i = 0; i < 3; i++) {
        const Fold *f = &FOLDS[i];
        float near = FLT_MAX, deep = 0.f, high = 0.f, side = 0.f;
        for (int k = 0; k + 1 < f->n; k++) {
            const FoldAt *a = &f->line[k], *b = a + 1;
            V3 v = sub(b->at, a->at), q = sub(p, a->at);
            float t = withinf(dot(q, v) / dot(v, v), 0.f, 1.f);
            V3 off = sub(q, mul(v, t));
            float l = len(off);
            if (l < near) { near = l; deep = a->deep + (b->deep - a->deep) * t; high = a->out + (b->out - a->out) * t; side = dot(off, cross(out, v)); }
        }
        // Away from the nose is to the left of a line that goes down, and up from the one under the eye.
        float s = copysignf(near, side), by = high * expf(-square((s - 2.1f * f->wide) / (1.15f * f->wide))) - deep * expf(-square(s / f->wide));
        d = add(d, mul(out, by * easef((-3.f - p.c[1]) / 2.f)));
    }
    if (p.c[0] == 0.f) d.c[0] = 0.f;
    return mul(d, much);
}

// ---- made once
/// The cage's skin without what is behind the lips, each of its faces cut in sixteen.
static Tris cage_skin(Mem *m, const BustBase *b) {
    CageTris all = cage_tris(m, &b->nets, b->still, (CageLevel){.all = 2});
    Tris out = {0};
    for (size_t i = 0; i < all.n; i++) {
        size_t many;
        const uint32_t *f = cage_face(&AT(b->nets, 0), AT(all, i).of, &many);
        bool bag = false;
        for (size_t k = 0; k < many; k++) bag |= AT(b->of, f[k]).is == OF_BAG;
        if (!bag) PUSH(m, out, AT(all, i).t);
    }
    return out;
}
static Tri3s corners(Mem *m, Tris t, V3s at) {
    Tri3s o = {0};
    SIZED(m, o, t.n);
    for (size_t i = 0; i < t.n; i++) for (int k = 0; k < 3; k++) AT(o, i).p[k] = AT(at, AT(t, i).v[k]);
    return o;
}
static GrowthGround *grounded(Mem *m, const BustBase *b, Tris skin, unsigned threads) {
    GrowthHead h = {.tris = corners(m, skin, b->still), .over = corners(m, skin, b->over)};
    BrowLies l = lash_brow_lies(0.f);
    for (int i = 0; i < 5; i++) {
        char name[4] = {'E', 'f', (char)('0' + l.c[i].k), 0};
        h.low[i] = AT(b->on, bust_point(b, name));
        name[1] = 'g';
        h.high[i] = AT(b->on, bust_point(b, name));
    }
    return growth_ground(m, &h, threads);
}
typedef struct { const Bvh *tree; const Tris *skin; const BustBase *b; const V3s *still; Carrieds out; } Carry;
static void carry_some(void *of, size_t a, size_t to) {
    Carry *c = of;
    for (size_t i = a; i < to; i++) {
        Near n;
        if (!bvh_nearest(c->tree, AT(*c->still, i), 50.f, &n)) { AT(c->out, i) = (Carried){{{0, 0, 0}}, v3(1.f, 0.f, 0.f)}; continue; }
        AT(c->out, i) = skull_shares(n.at, AT(*c->skin, n.tri), c->b->still);
    }
}
typedef struct { uint32_t cost, v; } Step;
LIST(Step, Steps);
static bool sooner(Step a, Step b) { return a.cost < b.cost || (a.cost == b.cost && a.v > b.v); }       // of like ones the point with the higher number
static void put_step(Mem *m, Steps *h, Step s) {
    PUSH(m, *h, s);
    for (size_t i = h->n - 1; i && sooner(AT(*h, i), AT(*h, (i - 1) / 2)); i = (i - 1) / 2) { Step x = AT(*h, i); AT(*h, i) = AT(*h, (i - 1) / 2); AT(*h, (i - 1) / 2) = x; }
}
static Step next_step(Steps *h) {
    Step first = AT(*h, 0), last = AT(*h, h->n - 1);
    h->n--;
    if (h->n) AT(*h, 0) = last;
    for (size_t i = 0;;) {
        size_t l = 2 * i + 1, best = i;
        if (l < h->n && sooner(AT(*h, l), AT(*h, best))) best = l;
        if (l + 1 < h->n && sooner(AT(*h, l + 1), AT(*h, best))) best = l + 1;
        if (best == i) break;
        Step x = AT(*h, i); AT(*h, i) = AT(*h, best); AT(*h, best) = x;
        i = best;
    }
    return first;
}
/// Lines along loops: the cheapest way from one of its points to another. A loop is not whole everywhere, and then the way goes over the
/// ones beside it. `side`: 1 and 0 for the two halves of it a point may be on, by point.
typedef struct { const Scan *s; const Flags *loops, *side; uint8_t k; bool half; } Way;
static uint32_t cost_of(const Way *w, size_t i) {
    int off = abs((int)AT(*w->loops, i) - (int)w->k);
    return (off == 0 ? 1u : off == 1 ? 6u : 60u) + (AT(*w->side, i) != w->half ? 30u : 0u) + (AT(w->s->is, i) ? 60u : 0u);
}
static Ids way_along(Mem *m, const Way *w, uint32_t from, uint32_t to) {
    size_t n = w->s->is.n;
    Steps far = {0}, now = {0};
    SIZED(m, far, n);
    FILL(far, ((Step){UINT32_MAX, from}));
    AT(far, from).cost = 0;
    put_step(m, &now, (Step){0, from});
    while (now.n) {
        Step at = next_step(&now);
        if (at.v == to) break;
        if (at.cost > AT(far, at.v).cost) continue;
        const uint32_t *near = beside(w->s, at.v);
        for (size_t i = 0; i < beside_n(w->s, at.v); i++) {
            uint32_t c = at.cost + (near[i] == to ? 1 : cost_of(w, near[i]));
            if (c < AT(far, near[i]).cost) { AT(far, near[i]) = (Step){c, at.v}; put_step(m, &now, (Step){c, near[i]}); }
        }
    }
    Ids back = {0}, out = {0};
    for (uint32_t v = to; v != from; v = AT(far, v).v) { if (back.n > n) give_up("no way along a loop of the scans"); PUSH(m, back, v); }
    PUSH(m, out, from);
    for (size_t i = back.n; i; i--) PUSH(m, out, AT(back, i - 1));
    return out;
}
static void rounds(Mem *m, const Scan *s, uint8_t k, Ids out[2]) {
    V3s at = s->base.on;
    uint32_t a = 0, b = 0;
    bool any = false;
    for (uint32_t i = 0; i < at.n; i++) {
        if (AT(s->lid, i) != k || AT(s->is, i)) continue;
        if (!any || rank(-AT(at, i).c[0]) >= rank(-AT(at, a).c[0])) a = i;
        if (!any || rank(AT(at, i).c[0]) >= rank(AT(at, b).c[0])) b = i;
        any = true;
    }
    // Which side of the line between the corners a point is on.
    Flags high = {0};
    SIZED(m, high, at.n);
    V3 p = AT(at, a), q = AT(at, b);
    for (size_t i = 0; i < at.n; i++) { V3 x = AT(at, i); AT(high, i) = x.c[2] > p.c[2] + (q.c[2] - p.c[2]) * (x.c[0] - p.c[0]) / (q.c[0] - p.c[0]); }
    for (int h = 0; h < 2; h++) out[h] = way_along(m, &(Way){s, &s->lid, &high, k, h == 0}, a, b);
}
static Ids across(Mem *m, const Scan *s, uint8_t k, bool up) {
    V3s at = s->base.on;
    uint32_t corner = 0, mid = 0;
    bool any = false, met = false;
    for (uint32_t i = 0; i < at.n; i++) {
        if (AT(s->lip, i) != k || AT(s->is, i)) continue;
        if (!any || rank(AT(at, i).c[0]) >= rank(AT(at, corner).c[0])) corner = i;
        any = true;
        if (AT(at, i).c[0] != 0.f || AT(s->upper, i) != up) continue;
        if (!met || rank(AT(at, i).c[2]) >= rank(AT(at, mid).c[2])) mid = i;
        met = true;
    }
    return way_along(m, &(Way){s, &s->lip, &s->upper, k, up}, mid, corner);
}
static float carried2(const Carried *c, Floats two) { float s = -0.f; for (int k = 0; k < 3; k++) s += AT(two, c->v.v[k] * 2 + 1) * c->by.c[k]; return s; }

static void read_scan(Mem *m, Scan *s, const BustBase *b, const GrowthGround *g, Tris skin, unsigned threads) {
    Reads r = {human_scan_file.p, human_scan_file.n};
    took(&r, 8);
    uint32_t n = number(&r), modes = number(&r), many = number(&r), sliders = number(&r);
    Ids from = {0}, v = {0};
    faces(m, &r, &from, &v);
    V3s at = places(m, &r), still = places(m, &r), over = places(m, &r);
    s->lid = small(m, &r), s->lip = small(m, &r), s->upper = small(m, &r), s->is = small(m, &r);
    if (at.n != n || still.n != n || over.n != n || s->lid.n != n || s->lip.n != n || s->upper.n != n || s->is.n != n) give_up("the scans' file has a list too short");
    for (size_t i = 0; i < n; i++) AT(s->upper, i) = AT(s->upper, i) > 0;
    for (uint32_t i = 0; i < modes; i++) { V3s x = places(m, &r); PUSH(m, s->ids, x); }
    for (uint32_t i = 0; i < many; i++) { ScanShape x; name_of(&r, x.name); x.by = places(m, &r); PUSH(m, s->shapes, x); }
    for (uint32_t i = 0; i < sliders; i++) { ScanWay x; name_of(&r, x.name); x.by = block(m, &r); PUSH(m, s->ways, x); }
    Floats eye = block(m, &r), jaw = block(m, &r);
    SIZED(m, s->eye, eye.n / 4);
    for (size_t i = 0; i < s->eye.n; i++) for (size_t k = 0; k < 4; k++) AT(s->eye, i).c[k] = AT(eye, i * 4 + k);
    for (size_t k = 0; k < 3; k++) s->jaw[k] = AT(jaw, k);
    for (uint32_t i = 0, extras = number(&r); i < extras; i++) {
        ScanExtra x = {0};
        name_of(&r, x.name);
        faces(m, &r, &x.from, &x.v);
        x.at = places(m, &r);
        for (int k = 0; k < 30; k++) { V3s d = places(m, &r); PUSH(m, x.ids, d); }
        PUSH(m, s->extra, x);
    }
    // ---- where each point is on the cage
    Bvh tree = bvh_new(m, corners(m, skin, b->still), threads);
    Carry c = {.tree = &tree, .skin = &skin, .b = b, .still = &still};
    SIZED(m, c.out, n);
    share(n, 64, threads, carry_some, &c);
    s->carry = c.out;
    Floats necks = {0};
    SIZED(m, necks, b->of.n * 2);
    for (size_t i = 0; i < b->of.n; i++) { AT(necks, i * 2) = 0.f; AT(necks, i * 2 + 1) = AT(b->of, i).is == OF_NECK ? AT(b->of, i).down : 0.f; }
    Floats neck = cage_smooth(m, &b->nets, necks.p, 2), down = cage_smooth(m, &b->nets, b->down.p->c, 2);
    BustOfs of = {0};
    SIZED(m, of, n);
    for (size_t i = 0; i < n; i++) {
        uint8_t e = AT(s->lid, i), l = AT(s->lip, i), is = AT(s->is, i), side = AT(s->upper, i) ? 2 : 8;
        float t = carried2(&AT(s->carry, i), neck);
        BustOf o = {.is = OF_SKIN};
        if (is & 4) { o.is = OF_NECK; o.down = 1.f; }
        else if (is & 1) { o.is = OF_BAG; o.r = 1; o.k = side; }
        else if (is & 2 || e < 2) { o.is = OF_LID; o.k = 4; }
        else if (e < 10) { o.is = OF_LID; o.r = (uint8_t)((e + 1) / 2 < 5 ? (e + 1) / 2 : 5); o.k = 4; }
        else if (l < 15) { o.is = OF_LIP; o.r = l / 4 < 3 ? l / 4 : 3; o.k = side; }
        else if (AT(over, i).c[2] > 0.5f) { o.is = OF_EAR; o.r = 2; }
        else if (t > 0.02f) { o.is = OF_NECK; o.down = leastf(t, 0.98f); }
        AT(of, i) = o;
    }
    // The points beside each, by number.
    PUSH(m, s->beside_from, 0);
    {
        Ids count = {0}, all = {0};
        SIZED(m, count, (size_t)n + 1);
        FILL(count, 0);
        for (size_t f = 0; f + 1 < from.n; f++) for (uint32_t a = AT(from, f), k = AT(from, f + 1) - a, j = 0; j < k; j++) { AT(count, AT(v, a + j) + 1)++; AT(count, AT(v, a + (j + 1) % k) + 1)++; }
        for (size_t i = 0; i < n; i++) AT(count, i + 1) += AT(count, i);
        SIZED(m, all, AT(count, n));
        Ids at_ = {0};
        SIZED(m, at_, n);
        copy(at_.p, count.p, n * sizeof *at_.p);
        for (size_t f = 0; f + 1 < from.n; f++) for (uint32_t a = AT(from, f), k = AT(from, f + 1) - a, j = 0; j < k; j++) {
            uint32_t p = AT(v, a + j), q = AT(v, a + (j + 1) % k);
            AT(all, AT(at_, p)++) = q;
            AT(all, AT(at_, q)++) = p;
        }
        for (size_t i = 0; i < n; i++) {
            uint32_t a = AT(count, i), b_ = AT(count, i + 1);
            for (uint32_t j = a + 1; j < b_; j++) { uint32_t x = AT(all, j), k = j; while (k > a && AT(all, k - 1) > x) { AT(all, k) = AT(all, k - 1); k--; } AT(all, k) = x; }
            for (uint32_t j = a; j < b_; j++) if (j == a || AT(all, j) != AT(all, j - 1)) PUSH(m, s->beside, AT(all, j));
            PUSH(m, s->beside_from, (uint32_t)s->beside.n);
        }
    }
    // Down the neck a scan already spreads into its shoulders, which are the body's to say: there it is the usual neck of the cage.
    for (size_t i = 0; i < n; i++) if (AT(of, i).is == OF_NECK) { float w = easef(AT(of, i).down / 0.75f); V3 *p = &AT(at, i); for (int k = 0; k < 2; k++) p->c[k] += (AT(still, i).c[k] - p->c[k]) * w; }
    // The mouth's lining keeps clear of the lips it lies behind, or it comes through them when they are drawn in.
    Ids deep = {0}, now = {0};
    SIZED(m, deep, n);
    for (uint32_t i = 0; i < n; i++) { bool in = AT(s->is, i) & 1; AT(deep, i) = in ? UINT32_MAX : 0; if (!in) PUSH(m, now, i); }
    for (size_t i = 0; i < now.n; i++) { uint32_t p = AT(now, i); const uint32_t *near = beside(s, p); for (size_t k = 0; k < beside_n(s, p); k++) if (AT(deep, near[k]) == UINT32_MAX) { AT(deep, near[k]) = AT(deep, p) + 1; PUSH(m, now, near[k]); } }
    for (size_t i = 0; i < n; i++) if (AT(s->is, i) & 1) AT(at, i).c[1] += 0.35f * easef((float)AT(deep, i) / 4.f);
    SIZED(m, s->own, n);
    SIZED(m, s->hung, n);
    SIZED(m, s->aged, n);
#define NECK(i) (AT(of, i).is == OF_NECK ? AT(of, i).down : 0.f)
    for (size_t i = 0; i < n; i++) { AT(s->own, i) = AT(of, i).is == OF_NECK ? 1.f - easef(AT(of, i).down / 0.5f) : 1.f; if (fabsf(AT(at, i).c[0]) < 1e-3f) AT(at, i).c[0] = 0.f; }
    for (uint32_t i = 0; i < n; i++) {
        uint32_t p = i;
        // Straight up, from row to row.
        while (NECK(p) > 0.03f) {
            const uint32_t *near = beside(s, p);
            uint32_t best = UINT32_MAX;
            float least = 0.f;
            for (size_t k = 0; k < beside_n(s, p); k++) {
                uint32_t x = near[k];
                if (AT(s->is, x) & 3 || !(NECK(x) < NECK(p))) continue;
                float off = (NECK(x) - NECK(p)) / mostf(len(sub(AT(at, x), AT(at, p))), 1e-3f);
                if (best == UINT32_MAX || rank(off) < rank(least)) { best = x; least = off; }
            }
            if (best == UINT32_MAX) break;
            p = best;
        }
        AT(s->hung, i) = p;
    }
#undef NECK
    float lo = FLT_MAX, hi = -FLT_MAX, sum = -0.f;
    size_t tops = 0;
    for (size_t i = 0; i < n; i++) if (AT(over, i).c[2] > 0.7f) { lo = leastf(lo, AT(at, i).c[2]); hi = mostf(hi, AT(at, i).c[2]); }
    for (size_t i = 0; i < n; i++) if (AT(over, i).c[2] > 0.7f && AT(at, i).c[2] > hi - 0.4f) { sum += AT(at, i).c[1]; tops++; }
    s->ear = v3((lo + hi) / 2.f + 0.2f, hi, sum / (float)(tops ? tops : 1));
    Flags mid = {0};
    SIZED(m, mid, n);
    for (size_t i = 0; i < n; i++) { AT(s->aged, i) = aged(AT(at, i), AT(s->lid, i), AT(s->lip, i), AT(s->is, i)); AT(mid, i) = AT(at, i).c[0] == 0.f; }
    BustBase *o = &s->base;
    o->on = at;
    o->of = of;
    o->nets = cage_nets(m, from, v, mid, 1);
    o->has_chains = true;
    rounds(m, s, 4, o->lid);
    rounds(m, s, 2, o->edge);
    o->line[0] = across(m, s, 7, true);
    o->line[1] = across(m, s, 6, false);
    o->red[0] = across(m, s, 14, true);
    o->red[1] = across(m, s, 12, false);
    SIZED(m, o->down, n);
    Floats four = {0};
    SIZED(m, four, (size_t)n * 4);
    for (size_t i = 0; i < n; i++) {
        AT(o->down, i) = (V2){{0.f, AT(s->is, i) & 4 ? 1.f : AT(s->is, i) & 3 ? -0.6f : carried2(&AT(s->carry, i), down)}};
        // A scan's brows grow nearer to its eyes than the cage's, their inner ends most of all.
        V3 q = AT(still, i);
        float x = fabsf(q.c[0]);
        float w = easef((x - 0.2f) / 0.8f) * (1.f - easef((x - 5.8f) / 1.4f)) * easef((q.c[2] - 0.75f) / 0.9f) * (1.f - easef((q.c[2] - 2.4f) / 3.f)) * easef((-3.f - q.c[1]) / 2.f);
        q.c[2] = q.c[2] + w * (0.55f - 0.70f * easef((x - 1.f) / 4.2f) + 0.16f * expf(-square((x - 3.5f) / 1.1f)));
        AT(still, i) = w > 0.f ? growth_onto(g, q) : q;
        AT(four, i * 4) = 1.f;
        for (size_t k = 0; k < 3; k++) AT(four, i * 4 + 1 + k) = AT(over, i).c[k];
    }
    // At the finest net's points too.
    o->still = cage_smooth3(m, &o->nets, cage_through(m, &o->nets, still, 6));
    Floats all = cage_smooth(m, &o->nets, four.p, 4);
    SIZED(m, o->over, all.n / 4);
    for (size_t i = 0; i < o->over.n; i++) for (size_t k = 0; k < 3; k++) AT(o->over, i).c[k] = AT(all, i * 4 + 1 + k);
}
static float nothing(const void *of, const char *slider) { (void)of; (void)slider; return 0.f; }
static V3s caged(Mem *m, const BustBase *b, const BustLike *l, BustEye *eye) { BustHead x = bust_head(m, b, l); *eye = x.eye; return cage_smooth3(m, &b->nets, cage_through(m, &b->nets, x.on, 4)); }
const HeadLore *skull_lore(Mem *m, unsigned threads) {
    size_t cap = 0;
    HeadLore *l = mem_grow(m, NULL, &cap, 1, sizeof *l);
    memset(l, 0, sizeof *l);
    l->base = bust_base(m);
    Tris skin = cage_skin(m, &l->base);
    l->ground = grounded(m, &l->base, skin, threads);
    read_scan(m, &l->scan, &l->base, l->ground, skin, threads);
    l->usual = caged(m, &l->base, &(BustLike){.face = nothing, .masc = 0.5f}, &l->usual_eye);
    const BustBase *b = &l->scan.base;
    CageTris all = cage_tris(m, &b->nets, b->still, (CageLevel){.all = 1});
    for (size_t i = 0; i < all.n; i++) {
        size_t many;
        const uint32_t *f = cage_face(&AT(b->nets, 0), AT(all, i).of, &many);
        bool bag = false;
        for (size_t k = 0; k < many; k++) { const BustOf *o = &AT(b->of, f[k]); bag |= o->is == OF_BAG || (o->is == OF_LID && o->r == 0); }
        if (!bag) PUSH(m, l->find, AT(all, i).t);
    }
    l->find_tree = bvh_new(m, corners(m, l->find, b->still), threads);
    return l;
}

// ---- somebody
float skull_years(double age) { return powf(withinf(((float)age - 27.f) / 48.f, 0.f, 1.25f), 0.75f); }
/// How far a slider was moved by what somebody said, without what their number did: the scans have their own people for that.
static float asked(const HumanRecipe *h, const char *n) {
    float v = human_face(h, n);
    return h->seed > 0 && !strcmp(h->kind, "human") ? withinf(v - (float)human_off(n, 3, h->seed), -1.5f, 1.5f) : v;
}
static const Floats *way(const Scan *s, const char *n) { for (size_t i = 0; i < s->ways.n; i++) if (!strcmp(AT(s->ways, i).name, n)) return &AT(s->ways, i).by; return NULL; }
static void go(const Scan *s, Floats w, const char *n, float by) {
    const Floats *v = way(s, n);
    if (v && by != 0.f) for (size_t i = 0; i < w.n && i < v->n; i++) AT(w, i) += AT(*v, i) * by;
}
/// How far somebody goes along each way. How many standard deviations of people a slider's 1 is: three.
static Floats weights(Mem *m, const Scan *s, const HumanRecipe *h, const BustLike *like) {
    Floats w = {0};
    SIZED(m, w, s->ids.n);
    FILL(w, 0.f);
    uint32_t own = human_own(h);
    if (own > 0) {
        // Three throws make a middling number likelier than an extreme one. None goes far along any way.
        for (size_t i = 0; i < w.n; i++) { float d = -0.f; for (int k = 0; k < 3; k++) d += noise_unit(noise_hash((int32_t)i, k, 71, own)) * 2.f - 1.f; AT(w, i) = 0.80f * d; }
        // How manly it is, is said by itself.
        const Floats *v = way(s, "masc");
        if (v) {
            float l = -0.f, along = -0.f;
            for (size_t i = 0; i < v->n; i++) l += AT(*v, i) * AT(*v, i);
            l = sqrtf(l);
            for (size_t i = 0; i < w.n && i < v->n; i++) along += AT(w, i) * (AT(*v, i) / l);
            for (size_t i = 0; i < w.n && i < v->n; i++) AT(w, i) -= 0.85f * along * (AT(*v, i) / l);
        }
    }
    for (int i = 0; i < FACE_SLIDERS; i++) go(s, w, human_FACE[i], 3.f * asked(h, human_FACE[i]));
    float y = like->young, man = (like->masc * 2.f - 1.f) * (1.f - 0.7f * y);
    // Nobody under eighteen was scanned: a child is who has the most of what a child's face has, and the cage's child on top.
    static const struct { const char *n; float by; } CHILD[12] = {{"eye_size", 2.2f}, {"nose_long", -2.6f}, {"nose_wide", -1.2f}, {"nose_bridge", -1.8f}, {"nose_tip", 1.2f}, {"brow", -1.8f},
        {"cheeks", 1.8f}, {"cheekbones", -0.8f}, {"jaw_wide", -1.4f}, {"chin", -1.2f}, {"eye_deep", -1.6f}, {"mouth_wide", -1.f}};
    for (int i = 0; i < 12; i++) go(s, w, CHILD[i].n, CHILD[i].by * y);
    go(s, w, "masc", (man > 0.f ? 4.9f : 4.2f) * man);
    go(s, w, "lips", -0.8f * man);
    go(s, w, "nose_wide", 0.8f * man);
    go(s, w, "heavy", 1.6f * like->heavy);
    go(s, w, "lean", 1.6f * like->lean);
    // However much is asked for at once, it is still somebody.
    for (size_t i = 0; i < w.n; i++) AT(w, i) = 2.6f * tanhf(AT(w, i) / 2.6f);
    return w;
}
/// How much of what the cage does for a slider is laid on besides: all of what no scan has, some of what is told more plainly so.
static float besides(const char *n) {
    static const struct { const char *n; float by; } BY[20] = {{"ears_point", 1.f}, {"eye_fold", 1.f}, {"eye_size", 0.65f}, {"lids", 0.65f}, {"eye_open", 0.65f}, {"ears_out", 0.65f}, {"ears", 0.65f},
        {"mouth_curve", 0.65f}, {"eye_tilt", 0.65f}, {"eye_wide", 0.65f}, {"nose_long", 0.8f}, {"nose_wide", 0.8f}, {"chin", 0.8f}, {"mouth_wide", 0.5f}, {"lips", 0.5f}, {"nostrils", 0.5f}, {"nose_ball", 0.5f},
        {"nose_tip", 0.5f}, {"uneven", 0.f}, {"nose_bend", 0.f}};
    for (int i = 0; i < 20; i++) if (!strcmp(BY[i].n, n)) return BY[i].by;
    return 0.3f;
}
typedef struct { const HumanRecipe *h; bool odd; } Besides;
static float face_besides(const void *of, const char *n) { const Besides *b = of; float by = besides(n); return (!strcmp(n, "ears_point") ? 0.f : asked(b->h, n)) * (b->odd ? mostf(by, 0.85f) : by); }

typedef struct { const HeadLore *l; const HumanRecipe *h; Floats w; V3s more, on; float past; } Heads;
static void head_some(void *of, size_t a, size_t to) {
    Heads *c = of;
    const Scan *s = &c->l->scan;
    bool human = !strcmp(c->h->kind, "human");
    for (size_t i = a; i < to; i++) AT(c->on, i) = none3();
    for (size_t k = 0; k < c->w.n && k < s->ids.n; k++) { float w = AT(c->w, k); const V3 *by = SPAN(AT(s->ids, k), a, to - a); V3 *d = SPAN(c->on, a, to - a); for (size_t i = 0; i < to - a; i++) d[i] = add(d[i], mul(by[i], w)); }
    for (size_t i = a; i < to; i++) {
        V3 q = AT(s->base.on, i), p = q, d = AT(c->on, i);
        const BustOf *o = &AT(s->base.of, i);
        // A head far from people's in shape gives way to its neck more slowly.
        float k = o->is == OF_NECK && !human ? 1.f - easef(o->down / 0.85f) : AT(s->own, i);
        if (k > 0.f) {
            const Carried *x = &AT(s->carry, i);
            for (int j = 0; j < 3; j++) d = add(d, mul(sub(AT(c->more, x->v.v[j]), AT(c->l->usual, x->v.v[j])), x->by.c[j]));
            p = add(p, mul(add(d, mul(AT(s->aged, i), c->past)), k));
        }
        p.c[0] = q.c[0] == 0.f ? 0.f : mostf(p.c[0], 1e-3f);
        AT(c->on, i) = p;
    }
}
static float ball(float y, float l) { return acosf(withinf(-y / l, -1.f, 1.f)); }
float skull_round(float a) { return 1.f + 0.050f * powf(mostf(1.f - square(a / 0.50f), 0.f), 1.35f); }
float skull_over_lips(const HeadLore *l, size_t i, bool *upper) { *upper = AT(l->scan.upper, i); return AT(l->scan.is, i) & 1 ? 0.f : mostf(AT(l->scan.base.over, i).c[0], 0.f); }
void skull_soften(const HeadLore *l, V3s was, V3s on, int times) {
    const Scan *s = &l->scan;
    if (was.n != on.n || on.n != s->is.n) give_up("a scanned head of other points than the scans'");
    Mem own;
    mem_open(&own);
    Flags near = {0};
    Ids all = {0};
    V3s by = {0}, next = {0};
    SIZED(&own, near, on.n);
    SIZED(&own, by, on.n);
    for (size_t i = 0; i < on.n; i++) { AT(near, i) = AT(s->base.over, i).c[2] > 0.01f ? 3 : 0; AT(by, i) = sub(AT(on, i), AT(was, i)); }
    for (uint8_t k = 3; k > 1; k--) for (size_t i = 0; i < on.n; i++) if (AT(near, i) == k) for (size_t j = 0; j < beside_n(s, i); j++) { uint8_t *x = &AT(near, beside(s, i)[j]); if (*x < k - 1) *x = (uint8_t)(k - 1); }
    for (uint32_t i = 0; i < on.n; i++) if (AT(near, i) && AT(s->base.of, i).is != OF_NECK) PUSH(&own, all, i);
    SIZED(&own, next, all.n);
    for (int t = 0; t < times; t++) {
        for (size_t i = 0; i < all.n; i++) {
            uint32_t v = AT(all, i);
            size_t n = beside_n(s, v);
            const uint32_t *x = beside(s, v);
            V3 a = none3();
            for (size_t j = 0; j < n; j++) a = add(a, AT(by, x[j]));
            AT(next, i) = lerp(AT(by, v), mul(a, 1.f / (float)n), 0.7f);
        }
        for (size_t i = 0; i < all.n; i++) AT(by, AT(all, i)) = AT(next, i);
    }
    for (size_t i = 0; i < all.n; i++) { uint32_t v = AT(all, i); AT(on, v) = add(AT(was, v), AT(by, v)); }
    mem_close(&own);
}
/// The lips of one at rest just touch.
static void seal(const Scan *s, V3s on) {
    enum { ACROSS = 24 };
    // How low the upper lip comes, and how high the lower one, over places across.
    float up[ACROSS], low[ACROSS], gap[ACROSS], even[ACROSS];
    for (int i = 0; i < ACROSS; i++) { up[i] = FLT_MAX; low[i] = -FLT_MAX; }
    for (size_t i = 0; i < on.n; i++) {
        uint8_t l = AT(s->lip, i);
        bool u = AT(s->upper, i);
        if (AT(s->is, i) || !(u ? l >= 5 && l <= 9 : l >= 4 && l <= 8)) continue;
        size_t c = place((double)(AT(on, i).c[0] / 0.15f));
        for (size_t k = c ? c - 1 : 0; k <= c + 1 && k < ACROSS; k++) { if (u) up[k] = leastf(up[k], AT(on, i).c[2]); else low[k] = mostf(low[k], AT(on, i).c[2]); }
    }
    for (int i = 0; i < ACROSS; i++) gap[i] = fabsf(up[i]) < 1e3f && fabsf(low[i]) < 1e3f ? withinf(up[i] - low[i], -0.5f, 0.5f) : 0.f;
    for (int i = 0; i < ACROSS; i++) even[i] = 0.25f * gap[i ? i - 1 : 0] + 0.5f * gap[i] + 0.25f * gap[i + 1 < ACROSS ? i + 1 : i];
    for (size_t i = 0; i < on.n; i++) {
        float k = (float)AT(s->lip, i);
        if (AT(s->lip, i) > 20 || AT(s->is, i) & 2) continue;
        float x = AT(on, i).c[0] / 0.15f - 0.5f;
        size_t c = place((double)mostf(x, 0.f));
        c = c < ACROSS - 2 ? c : ACROSS - 2;
        float g = even[c] + (even[c + 1] - even[c]) * withinf(x - (float)c, 0.f, 1.f), w = easef(k / 3.f) * (1.f - easef((k - 9.f) / 8.f));
        AT(on, i).c[2] -= 0.5f * (g + 0.02f) * w * (AT(s->upper, i) ? 1.f : -1.f);
    }
}
/// The ball moved forward or back until the lids' edges lie on it as near as they can: they are what is seen of where it is.
static V3 up_to(const Scan *s, V3s on, V3 c, float r) {
    for (int t = 0; t < 12; t++) {
        float by = 0.f, all = 1e-6f;
        for (size_t i = 0; i < on.n; i++) {
            if (AT(s->lid, i) != 2 || AT(s->is, i)) continue;
            V3 d = sub(AT(on, i), c);
            float l = len(d), u = d.c[1] / l;
            by += (l - r * 1.012f * skull_round(acosf(withinf(-u, -1.f, 1.f)))) * u;
            all += u * u;
        }
        c.c[1] += withinf(by / all, -0.2f, 0.2f);
    }
    return c;
}
BustHead skull_head(Mem *m, const HeadLore *l, const HumanRecipe *h, const BustLike *like, unsigned threads) {
    const Scan *s = &l->scan;
    Mem own;
    mem_open(&own);
    // What is no person goes farther than people do: the cage's share of it is whole.
    Besides b = {h, !strcmp(h->kind, "goblin") || !skull_scanned(h)};
    b.odd = b.odd && strcmp(h->kind, "toon");
    float tip = mostf(asked(h, "ears_point"), 0.f);
    Heads c = {.l = l, .h = h, .w = weights(&own, s, h, like), .past = skull_years(h->age)};
    // What the cage would add, carried over.
    BustEye e, u = l->usual_eye;
    c.more = caged(&own, &l->base, &(BustLike){face_besides, &b, 0.5f, 0.8f * c.past, like->young, 0.55f * like->heavy, 0.45f * like->lean}, &e);
    SIZED(m, c.on, s->base.on.n);
    share(c.on.n, 256, threads, head_some, &c);
    V3s on = c.on;
    if (tip > 0.f || b.odd) skull_soften(l, s->base.on, on, 10);
    // An ear drawn out to a point, back and up, by its own height: the cage's two sides of it lie too close to be told apart.
    if (tip > 0.f) {
        V3s was = {0};
        SIZED(&own, was, on.n);
        copy(was.p, on.p, on.n * sizeof *on.p);
        for (size_t i = 0; i < on.n; i++) {
            float over = AT(s->base.over, i).c[2];
            if (!(over > 0.f)) continue;
            V3 q = AT(s->base.on, i);
            float t = withinf((q.c[2] - s->ear.c[0]) / (s->ear.c[1] - s->ear.c[0]), 0.f, 1.f) * easef((over - 0.25f) / 0.6f);
            AT(on, i) = add(AT(on, i), mul(v3(0.6f * t, 2.2f * t * t - 0.55f * (q.c[1] - s->ear.c[2]) * t, 4.6f * powf(t, 1.6f) * expf(-square((q.c[1] - s->ear.c[2] - 0.3f) / 1.5f))), tip));
        }
        skull_soften(l, was, on, 3);
    }
    ScanEye at = AT(s->eye, 0);
    for (size_t i = 0; i < c.w.n && i + 1 < s->eye.n; i++) for (int k = 0; k < 4; k++) at.c[k] = at.c[k] + AT(c.w, i) * AT(s->eye, i + 1).c[k];
    for (int k = 0; k < 3; k++) at.c[k] += e.at.c[k] - u.at.c[k];
    // As large as people's: they differ in the lids round it, hardly in the ball.
    float first = AT(s->eye, 0).c[3], r = (first + 0.6f * (at.c[3] - first)) * (e.size / u.size);
    seal(s, on);
    BustHead out = {on, {up_to(s, on, v3(at.c[0], at.c[1], at.c[2]), r), r / BUST_BALL, e.tilt, e.open}};
    skull_lie(l, &out);
    mem_close(&own);
    return out;
}

/// How near the ball and how far from it skin of a loop may be there: as thick as a lid is.
static V2 room_for(const BustHead *h, V3 p, uint8_t k, bool sock) {
    static const V2 LID[8] = {{{1.000f, 1.012f}}, {{1.004f, 1.016f}}, {{1.010f, 1.022f}}, {{1.030f, 1.09f}}, {{1.062f, 1.20f}}, {{1.078f, 9.f}}, {{1.085f, 9.f}}, {{1.09f, 9.f}}};
    V3 d = sub(p, h->eye.at);
    float on = h->eye.size * BUST_BALL * skull_round(ball(d.c[1], mostf(len(d), 1e-6f)));
    V2 a = sock ? (V2){{0.995f, 1.012f}} : LID[k < 7 ? k : 7];
    return (V2){{on * a.c[0], on * a.c[1]}};
}
void skull_lie(const HeadLore *lore, BustHead *h) {
    const Scan *s = &lore->scan;
    if (h->on.n != s->is.n) give_up("a scanned head of other points than the scans'");
    Mem own;
    mem_open(&own);
    V3 mid = h->eye.at;
    Floats by = {0};
    SIZED(&own, by, h->on.n);
    FILL(by, 0.f);
    for (uint8_t k = 0; k <= 9; k++) for (size_t i = 0; i < h->on.n; i++) {
        if (AT(s->lid, i) != k || AT(s->is, i) & 1) continue;
        float l = len(sub(AT(h->on, i), mid)), sum = -0.f;
        V2 room = room_for(h, AT(h->on, i), k, AT(s->is, i) & 2);
        // As far as the loop inside it went, and then as thick as it has to be.
        size_t n = 0;
        if (k > 2) for (size_t j = 0; j < beside_n(s, i); j++) { uint32_t v = beside(s, i)[j]; if (AT(s->lid, v) == k - 1) { sum += AT(by, v); n++; } }
        float went = (n ? sum / (float)n : 0.f) * (1.f - easef(((float)k - 4.f) / 6.f));
        AT(by, i) = withinf(l + went, room.c[0], room.c[1]) - l;
    }
    for (size_t i = 0; i < h->on.n; i++) {
        V3 *p = &AT(h->on, i), d = sub(*p, mid);
        float l = len(d);
        if (AT(s->is, i) & 2) { V2 room = room_for(h, *p, 0, true); *p = add(mid, mul(d, withinf(l, room.c[0] * 0.985f, room.c[1]) / l)); }
        else if (AT(by, i) != 0.f) *p = add(mid, mul(d, (l + AT(by, i)) / l));
    }
    mem_close(&own);
}

static V2s lid_line(Mem *m, const BustHead *h, Ids l, const V3 *by, bool turns) {
    V2s v = {0};
    SIZED(m, v, l.n);
    V3 mid = h->eye.at;
    for (size_t i = 0; i < l.n; i++) {
        V3 p = AT(h->on, AT(l, i));
        if (by) p = add(p, by[AT(l, i)]);
        V3 d = sub(p, mid);
        AT(v, i) = (V2){{p.c[0], turns ? atan2f(d.c[2], -d.c[1]) : p.c[2]}};
    }
    in_order(v);
    return v;
}
#define READ(line, x) skull_read((line).p, (line).n, x)
/// The lids of one awake and at ease: the upper one lies over the top of the iris, the lower one at its foot, whoever it is. A scan has
/// them as they were for the lamps, wide on one and nearly shut on the next: a quarter of that is left. What was asked for of them
/// (`eye_open`, `lids`), and age, moves them from there.
void skull_at_ease(const HeadLore *l, BustHead *h, const HumanRecipe *who) {
    const Scan *s = &l->scan;
    const BustBase *c = &s->base;
    Mem own;
    mem_open(&own);
    V3 mid = h->eye.at;
    float r = h->eye.size * BUST_BALL, iris = r * sinf(SKULL_IRIS), x = mid.c[0];
    float one = noise_unit(noise_hash(1, 5, 37, human_own(who))) * 2.f - 1.f, two = noise_unit(noise_hash(2, 5, 37, human_own(who))) * 2.f - 1.f;
    V3s shut = skull_feel(&own, l, h, "blink");
    float up = READ(lid_line(&own, h, c->lid[0], NULL, false), x) - mid.c[2], low = READ(lid_line(&own, h, c->lid[1], NULL, false), x) - mid.c[2], down = READ(lid_line(&own, h, c->lid[0], shut.p, false), x) - mid.c[2];
    float open = asked(who, "eye_open"), heavy = asked(who, "lids"), y = human_young(who), o = skull_years(who->age);
    // Over the iris by a sixth of it, less on a child; a heavy lid down to the pupil.
    float want = iris * (1.f - 0.31f + 0.05f * one + 0.20f * y + 0.34f * open - 0.34f * heavy - 0.10f * o - 0.05f * (float)who->masc);
    want = want + withinf(0.25f * (up - want), -0.05f, 0.05f);
    float by = withinf((up - want) / mostf(up - down, 0.2f), -0.45f, 0.6f);
    float foot = -iris * (1.f - 0.08f + 0.04f * two + 0.14f * mostf(open, 0.f) + 0.05f * o);
    foot = foot + withinf(0.25f * (low - foot), -0.04f, 0.04f);
    float lift = withinf(foot - low, -0.2f, 0.3f);
    // The line between the corners parts what goes with either.
    V3 a = AT(h->on, AT(c->lid[0], 0)), b = AT(h->on, AT(c->lid[0], c->lid[0].n - 1));
    for (size_t i = 0; i < h->on.n; i++) {
        if (AT(s->is, i) & 1) continue;
        V3 p = AT(h->on, i);
        float over = p.c[2] - (a.c[2] + (b.c[2] - a.c[2]) * withinf((p.c[0] - a.c[0]) / (b.c[0] - a.c[0]), 0.f, 1.f)), high = easef(0.5f + over / 0.24f);
        float k = AT(s->is, i) & 2 ? 0.f : (float)AT(s->lid, i);
        // The lower lid slides up over the ball, and draws a little of the cheek along.
        float under = (1.f - high) * (1.f - easef((k - 4.f) / 12.f)) * easef(1.5f * (1.f - fabsf(p.c[0] - mid.c[0]) / 1.75f));
        AT(h->on, i) = add(add(p, mul(AT(shut, i), by * high)), v3(0.f, 0.f, lift * under));
    }
    mem_close(&own);
}
/// Closing lids slide over this one's ball, and meet: an upper one goes as far as it has to for whom it is.
static void close_lids(const Scan *s, const BustHead *h, V3s by, bool whole) {
    const BustBase *c = &s->base;
    Mem own;
    mem_open(&own);
    V3 mid = h->eye.at;
    float r = h->eye.size * BUST_BALL;
    V2s up0 = lid_line(&own, h, c->lid[0], NULL, true), low0 = lid_line(&own, h, c->lid[1], NULL, true), up1 = lid_line(&own, h, c->lid[0], by.p, true), low1 = lid_line(&own, h, c->lid[1], by.p, true);
    static const float THICK[6] = {1.004f, 1.010f, 1.018f, 1.036f, 1.066f, 1.086f};
    for (size_t i = 0; i < by.n; i++) {
        uint8_t is = AT(s->is, i);
        if (!(AT(s->lid, i) < 22 || is & 2) || is & 1) continue;
        V3 p = AT(h->on, i), d = AT(by, i), v = sub(p, mid);
        float x = p.c[0];
        // The socket goes with the lid's innermost loop.
        float far = is & 2 ? 0.f : (float)AT(s->lid, i);
        if (whole && atan2f(v.c[2], -v.c[1]) > (READ(up0, x) + READ(low0, x)) / 2.f) {
            float went = READ(up0, x) - READ(up1, x), has = READ(up0, x) - READ(low1, x) + 0.012f;
            if (went > 0.05f) { float k = withinf(has / went, 0.4f, 1.8f); d = mul(d, 1.f + (k - 1.f) * (1.f - easef((far - 8.f) / 12.f))); }
        }
        // At the end of its way, and half way too, it is over the ball: its lining close on it, its outer skin a lid's thickness farther out.
        float thick = THICK[far < 5.f ? (int)far : 5];
#define LEVEL(q) (r * skull_round(ball((q).c[1], mostf(len(q), 1e-6f))) * thick)
        V3 to = sub(add(p, d), mid), half = sub(add(p, mul(d, 0.5f)), mid);
        float off = mostf(len(to), 1e-6f), near = 1.f - easef((far - 5.f) / 8.f), past = mostf(LEVEL(half) - len(half), 0.f);
        float more = far <= 2.f ? LEVEL(to) - off + 1.25f * past * 0.3f : mostf(mostf(past * 1.25f, LEVEL(to) - off), 0.f) * near;
#undef LEVEL
        if (len(d) > 1e-4f) d = add(d, mul(to, more / off));
        AT(by, i) = d;
    }
    mem_close(&own);
}
/// How each point goes in one of the ready shapes, whole on the left side.
V3s skull_feel(Mem *m, const HeadLore *l, const BustHead *h, const char *name) {
    const Scan *s = &l->scan;
    if (h->on.n != s->is.n) give_up("a scanned head of other points than the scans'");
    V3s d = {0};
    SIZED(m, d, h->on.n);
    FILL(d, none3());
    size_t at = 0;
    int said = speak_shape(name);
    if (said >= 0) {
        d = speak_scanned(m, s, said);
        for (size_t i = 0; i < d.n; i++) { V3 x = mul(AT(d, i), AT(s->own, i)); if (AT(h->on, i).c[0] == 0.f && speak_twin(said) == said) x.c[0] = 0.f; AT(d, i) = x; }
        if (!strcmp(name, "mouthClose")) speak_meet(s, h->on, skull_feel(m, l, h, "jawOpen"), d);
        if (!strncmp(name, "eye", 3) || !strncmp(name, "cheekSquint", 11)) close_lids(s, h, d, !strncmp(name, "eyeBlink", 8));
        return d;
    }
    while (at < s->shapes.n && strcmp(AT(s->shapes, at).name, name)) at++;
    if (at == s->shapes.n) return d;
    // Two of them are faint in the model.
    float by = !strcmp(name, "brow_down") ? 1.6f : !strcmp(name, "squint") ? 1.4f : 1.f;
    for (size_t i = 0; i < d.n; i++) { V3 x = mul(AT(AT(s->shapes, at).by, i), AT(s->own, i) * by); if (AT(h->on, i).c[0] == 0.f) x.c[0] = 0.f; AT(d, i) = x; }
    // An open mouth shows the edges of its upper teeth: the lip over them is drawn up a little.
    if (!strcmp(name, "jaw_open")) {
        float front = FLT_MAX;
        for (size_t i = 0; i < d.n; i++) if (!AT(s->is, i) && AT(s->lip, i) < 9) front = leastf(front, AT(h->on, i).c[1]);
        for (size_t i = 0; i < d.n; i++) {
            if (!AT(s->upper, i)) continue;
            V3 p = AT(h->on, i);
            float near = AT(s->is, i) & 1 ? 1.f - easef((p.c[1] - front - 0.5f) / 1.2f) : 1.f - easef(((float)AT(s->lip, i) - 5.f) / 12.f);
            AT(d, i) = add(AT(d, i), mul(v3(0.f, -0.03f, 0.26f), near * mostf(1.f - square(p.c[0] / 2.4f), 0.f)));
        }
    }
    if (!strcmp(name, "blink") || !strcmp(name, "squint")) close_lids(s, h, d, name[0] == 'b');
    return d;
}

SkullMouth skull_mouth(Mem *m, const HeadLore *l, const HumanRecipe *h, const BustLike *like, V3 to, float cm, const size_t many[4]) {
    static const char *const NAMES[4] = {"upper", "lower", "gum", "tongue"};
    const Scan *s = &l->scan;
    Mem own;
    mem_open(&own);
    Floats w = weights(&own, s, h, like);
    SkullMouth out = {0};
    for (int i = 0; i < 4; i++) for (size_t k = 0; k < s->extra.n; k++) {
        const ScanExtra *x = &AT(s->extra, k);
        if (strcmp(x->name, NAMES[i])) continue;
        V3s at = {0};
        SIZED(&own, at, x->at.n);
        // As the lips before them go, so do the teeth.
        for (size_t v = 0; v < at.n; v++) { V3 p = AT(x->at, v); for (size_t j = 0; j < w.n && j < x->ids.n; j++) p = add(p, mul(AT(AT(x->ids, j), v), AT(w, j))); AT(at, v) = p; }
        // Of one seen close the two in the middle touch.
        const float beside_ = speak_close(h) ? 0.998f : 0.98f;
        if (i == 3 && speak_close(h)) {
            // A tongue that comes out is one by itself, put where this one lies; what is grown to the gum becomes the floor under it.
            V3 off = none3();
            float all = 0.f;
            for (size_t v = 0; v < at.n; v++) { float t = speak_tongue(AT(x->at, v)); t = t > 0.5f ? t : 0.f; off = add(off, mul(sub(AT(at, v), AT(x->at, v)), t)); all += t; }
            off = mul(off, 1.f / mostf(all, 1.f));
            off.c[0] = 0.f;
            out.tongue = speak_own_tongue(m, many[0] > 1500 ? 18 : 12, many[0] > 1500 ? 12 : 8);
            for (size_t v = 0; v < out.tongue.at.n; v++) { V3 p = AT(out.tongue.at, v); PUSH(m, out.usual, p); p = add(p, off); AT(out.tongue.at, v) = add(to, mul(v3(p.c[0], p.c[1] + 0.30f, p.c[2]), cm)); }
            for (size_t v = 0; v < at.n; v++) { float t = speak_tongue(AT(x->at, v)); V3 p = AT(at, v); AT(at, v) = v3(p.c[0], p.c[1] + 0.5f * t, p.c[2] + t * leastf(-8.35f - AT(x->at, v).c[2], 0.f)); }
        }
        // Lips and chin press on nothing when they are drawn in.
        float back = i > 1 ? 0.30f : 0.08f;
        Tris tris = {0};
        for (size_t f = 0; f + 1 < x->from.n; f++) for (uint32_t a = AT(x->from, f), n = AT(x->from, f + 1) - a, j = 2; j < n; j++) PUSH(&own, tris, ((Tri){{AT(x->v, a), AT(x->v, a + j - 1), AT(x->v, a + j)}}));
        V3s up = cage_normals(&own, at, tris);
        Floats weigh = {0};
        Flags held = {0};
        SIZED(&own, weigh, 3);
        FILL(weigh, 0.12f);
        SIZED(&own, held, at.n);
        FILL(held, 0);
        size_t n = tris.n * 3, aim = many[i] * 3 < n ? many[i] * 3 : n;
        Ids kept = thin_checked(&own, (Ids){(uint32_t *)(void *)tris.p, n, n}, at, (Floats){(float *)(void *)up.p, up.n * 3, up.n * 3}, weigh, held, aim, FLT_MAX, ABSOLUTE);
        Rind *skin = &out.c[i];
        SIZED(m, skin->at, at.n);
        SIZED(m, skin->tris, kept.n / 3);
        copy(skin->tris.p, kept.p, skin->tris.n * sizeof(Tri));
        for (size_t v = 0; v < at.n; v++) { V3 p = AT(at, v); AT(skin->at, v) = add(to, mul(v3(mostf(p.c[0], 0.f) * beside_, p.c[1] + back, p.c[2]), cm)); }
        rind_compact(m, skin);
        break;
    }
    mem_close(&own);
    return out;
}
Carried skull_find(const HeadLore *l, V3 q) {
    Near n;
    if (!bvh_nearest(&l->find_tree, q, 50.f, &n)) return (Carried){{{0, 0, 0}}, v3(1.f, 0.f, 0.f)};
    return skull_shares(n.at, AT(l->find, n.tri), l->scan.base.still);
}
V3 skull_there(const HeadLore *l, V3s on, V3 q) { Carried c = skull_find(l, q); return skull_carried(&c, on); }
