// What grows out of a living thing has a seat there: a claw comes out from under a fold, a fang out of its gum, a horn out of a swelling. One that is only put into
// the skin crosses it in a bare line, and looks stuck in. Measured at that line: how far the skin close to it rises, or sinks, off the way it goes on. And one whose root
// itself stands out of the skin shows where it was cut. Asked only of what its maker calls horn, claw or tooth, in what is called skin or a body: a rivet in a coat has no seat, and needs none.
#include "eye/in.h"
#include <strings.h>

enum { SEAT_LEAST = 12, SEAT_MOST = 20000, SEAT_ASKED = 400, SEAT_WAYS = 15, SEAT_STEPS = 5, SEAT_CROSS = 6 };
/// In hundredths of how wide the part is there: a toe's own roundness gives two, a fold ten.
#define SEAT_FLAT 4.f
/// A whisker or a bristle, whatever stuff its maker gave it: so many times as long as half its width, and that small beside the whole; one that is next to nothing beside it may be shorter.
static const float HAIR_LONG = 20.f, HAIR_WIDE = .004f, STUB_LONG = 6.f, STUB_WIDE = 6e-4f;
typedef struct { V3 at, own, skin; } Cross;         // where an edge goes through the skin, and which way each looks there
LIST(Cross, Crosses);
typedef struct { V3 mid, at; float wide, turn, out; } Seat;
LIST(float, Heights);
LIST(Seat, Seats);

/// Whether one of the words begins a word of the name: `thorn` is no horn, `BigHorn` and `cow_horns` are.
static bool named(const char *name, const char *const *words, size_t n) {
    for (size_t i = 0; name && i < n; i++) for (const char *at = name; (at = strcasestr(at, words[i])); at++) {
        const char before = at == name ? ' ' : at[-1];
        const bool letter = (before >= 'a' && before <= 'z') || (before >= 'A' && before <= 'Z');
        if (!letter || (*at >= 'A' && *at <= 'Z' && before >= 'a')) return true;
    }
    return false;
}
static bool horny(const char *name) {
    static const char *const IS[] = {"horn", "claw", "talon", "tooth", "teeth", "fang", "tusk", "beak", "antler", "toenail", "fingernail", "hoof", "hooves"};
    static const char *const NOT[] = {"brush", "gear", "saw", "comb", "hammer", "pick", "zip", "wheel"};
    return named(name, IS, sizeof IS / sizeof *IS) && !named(name, NOT, sizeof NOT / sizeof *NOT);
}
static bool living(const char *name) {
    static const char *const IS[] = {"skin", "hide", "gum", "flesh", "body", "head", "face", "mouth", "jaw", "muzzle", "paw", "foot", "feet", "toe", "hand", "beast", "creature", "monster"};
    static const char *const NOT[] = {"leather", "steel", "iron", "wood", "cloth", "metal", "stone", "helm", "glove", "boot"};
    return named(name, IS, sizeof IS / sizeof *IS) && !named(name, NOT, sizeof NOT / sizeof *NOT);
}
static const char *mat_of(const Glance *e, const GlancePiece *p) { return p->mat < e->b->mats.n ? e->b->mats.p[p->mat] : ""; }
static bool softly(const Glance *e, uint32_t t) { const Material *a = glance_stuff(e, t); return glance_judged(a) && (!a || !(a->metal > .5f) || a->orm_map.of); }
static int by_size(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
static float middle_of(Heights *l) { qsort(l->p, l->n, sizeof *l->p, by_size); return l->p[l->n / 2]; }
static int by_turn(const void *a, const void *b) { const float x = ((const Seat *)a)->turn, y = ((const Seat *)b)->turn; return (x > y) - (x < y); }
/// The `i`-th of `n` ways, evenly all round.
static V3 way_at(int i, int n) { const float z = 1.f - 2.f * ((float)i + .5f) / (float)n, a = 2.3999632f * (float)i, r = sqrtf(1.f - z * z); return v3(r * cosf(a), r * sinf(a), z); }

typedef struct { const Glance *e; Mem *m; Wide skin; Ids of; } Sat;       // the skins alone, and which triangle of the whole each of theirs is
static V3 skin_way(const Sat *w, uint32_t tri) { return unit(glance_out(w->e->s, AT(w->of, tri))); }
/// Whether a place lies in the skin: most ways out of it come to a back side first.
static bool in_skin(const Sat *w, V3 p) {
    int back = 0;
    for (int i = 0; i < SEAT_WAYS; i++) { Hit h; const V3 d = way_at(i, SEAT_WAYS); back += wide_ray(&w->skin, p, d, FLT_MAX, &h) && dot(skin_way(w, h.tri), d) > 0.f; }
    return back * 2 > SEAT_WAYS;
}
/// How much of what is round a place is free for `far`: what lies under fur or behind a lip is not seen.
static float free_at(const Sat *w, V3 p, V3 out, float far) {
    int n = 0, all = 0;
    for (int i = 0; i < 16; i++) { const V3 d = way_at(i, 16); if (dot(d, out) < .2f) continue; all++; n += !bvh_meets(&w->e->tree, p, d, far); }
    return (float)n / (float)(all ? all : 1);
}
/// How far off flat the skin is that comes to a crossing, in hundredths of `r`; below 0: it could not be told.
static float turn_at(const Sat *w, const Cross *c, float r) {
    V3 o = sub(c->own, mul(c->skin, dot(c->own, c->skin)));
    float z[SEAT_STEPS], most_ = -1.f;
    if (!(len(o) > .05f)) return -1.f;
    o = unit(o);
    for (int i = SEAT_STEPS - 1; i >= 0; i--) {
        const float far = (float)(i + 1) / (float)SEAT_STEPS * .5f;
        Hit h;
        const bool met = wide_ray(&w->skin, add(c->at, add(mul(o, far * r), mul(c->skin, .6f * r))), mul(c->skin, -1.f), 1.4f * r, &h);
        if (!met && i == SEAT_STEPS - 1) return -1.f;
        if (!met) continue;
        z[i] = .6f - h.t / r;
        if (i < SEAT_STEPS - 1) most_ = mostf(most_, fabsf(z[i] - z[SEAT_STEPS - 1] * far * 2.f));
    }
    return most_ < 0.f ? most_ : most_ * 100.f;
}
/// Looks at one piece. False: it does not grow out of the skin, or its seat is not to be seen.
static bool seat_of(const Sat *w, const Ids *tris, Seat *s) {
    const Glance *e = w->e;
    Mem *m = w->m;
    Keyeds edges = {0}, spare = {0};
    Ids own = {0};
    Flags in = {0};
    Crosses l = {0};
    Heights turns = {0};
    // Its points, each once, and then its edges by them.
    for (size_t i = 0; i < tris->n; i++) for (size_t k = 0; k < 3; k++) PUSH(m, edges, ((Keyed){AT(e->whole.corners, (size_t)tris->p[i] * 3 + k), (uint32_t)(i * 3 + k)}));
    sort_keyed(m, &edges, &spare, 1);
    Ids local = {0};
    SIZED(m, local, tris->n * 3);
    for (size_t i = 0; i < edges.n; i++) { if (!i || edges.p[i].key != edges.p[i - 1].key) PUSH(m, own, (uint32_t)edges.p[i].key); AT(local, edges.p[i].v) = (uint32_t)own.n - 1; }
    SIZED(m, in, own.n);
    size_t inner = 0;
    for (size_t i = 0; i < own.n; i++) inner += in.p[i] = in_skin(w, AT(e->whole.at, own.p[i]));
    if (!inner || inner == own.n) return false;
    edges.n = 0;
    for (size_t i = 0; i < tris->n; i++) for (size_t k = 0; k < 3; k++) {
        const uint32_t a = local.p[i * 3 + k], b = local.p[i * 3 + (k + 1) % 3];
        PUSH(m, edges, ((Keyed){a < b ? (uint64_t)a << 32 | b : (uint64_t)b << 32 | a, tris->p[i]}));
    }
    sort_keyed(m, &edges, &spare, 1);
#define POINT(i) AT(e->whole.at, AT(own, i))
    for (size_t i = 0, to; i < edges.n; i = to) {
        for (to = i + 1; to < edges.n && edges.p[to].key == edges.p[i].key; to++) {}
        uint32_t a = (uint32_t)(edges.p[i].key >> 32), b = (uint32_t)edges.p[i].key;
        if (AT(in, a) == AT(in, b)) continue;
        if (AT(in, a)) { const uint32_t x = a; a = b; b = x; }
        const V3 d = sub(POINT(b), POINT(a));
        const float far = len(d);
        Hit h;
        if (!(far > 0.f) || !wide_ray(&w->skin, POINT(a), unit(d), far * 1.01f, &h)) continue;
        V3 n = glance_out(&e->whole, edges.p[i].v);
        if (to > i + 1) n = add(unit(n), unit(glance_out(&e->whole, edges.p[i + 1].v)));
        PUSH(m, l, ((Cross){add(POINT(a), mul(unit(d), h.t)), unit(n), skin_way(w, h.tri)}));
    }
    if (l.n < SEAT_CROSS) return false;
    V3 mid = v3(0.f, 0.f, 0.f), tip = mid;
    float r = 0.f, high = 0.f, wide_ = 0.f;
    for (size_t i = 0; i < l.n; i++) mid = add(mid, mul(l.p[i].at, 1.f / (float)l.n));
    for (size_t i = 0; i < l.n; i++) r += glance_far(l.p[i].at, mid) / (float)l.n;
    for (size_t i = 0; i < own.n; i++) if (!in.p[i]) high = mostf(high, glance_far(POINT(i), mid));
    // It stands well out, and grows no wider: a claw, and neither a scale nor what goes through a hand.
    size_t n = 0;
    for (size_t i = 0; i < own.n; i++) if (!in.p[i] && glance_far(POINT(i), mid) > high - .6f * r) { tip = add(tip, POINT(i)); n++; }
    if (!(r > 1e-6f) || high < 2.2f * r || !n) return false;
    if ((r < STUB_WIDE * e->size && high > STUB_LONG * r) || (r < HAIR_WIDE * e->size && high > HAIR_LONG * r)) return false;
    tip = mul(tip, 1.f / (float)n);
    for (size_t i = 0; i < own.n; i++) if (!in.p[i] && glance_far(POINT(i), mid) > high - .6f * r) wide_ = mostf(wide_, glance_far(POINT(i), tip));
    if (wide_ > .8f * r) return false;
    *s = (Seat){.mid = mid, .at = mid, .wide = r, .turn = FLT_MAX};
    size_t bare = 0, seen = 0;
    float flattest = FLT_MAX;
    for (size_t i = 0; i < l.n; i++) {
        const Cross *c = &l.p[i];
        const V3 out = unit(add(c->own, c->skin));
        const float free_ = free_at(w, add(c->at, mul(out, .12f * r)), out, 2.f * r), turn = turn_at(w, c, r);
        seen += free_ > .3f;
        if (turn < 0.f) continue;
        PUSH(m, turns, turn);
        if (free_ > .3f && turn < flattest) { flattest = turn; s->at = c->at; }
        bare++;
    }
    if (seen * 3 < l.n) return false;
    if (bare >= SEAT_CROSS && bare * 2 > l.n) s->turn = middle_of(&turns);
    // The rim it was cut off with, at its root and out in the open: an open edge, or one as sharp as a lid's.
    // Which way it grows is asked at its root: a claw's tip is round the bend, and the back of one that bends looks away from there as a cut end does.
    V3 by = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < own.n; i++) if (!in.p[i] && glance_far(POINT(i), mid) < 2.f * r) by = add(by, sub(POINT(i), mid));
    const V3 up = len(by) > 0.f ? unit(by) : unit(sub(tip, mid));
    for (size_t i = 0, to; i < edges.n; i = to) {
        for (to = i + 1; to < edges.n && edges.p[to].key == edges.p[i].key; to++) {}
        const uint32_t a = (uint32_t)(edges.p[i].key >> 32), b = (uint32_t)edges.p[i].key;
        if (AT(in, a) || AT(in, b) || to > i + 2) continue;
        const V3 p = mul(add(POINT(a), POINT(b)), .5f), n1 = unit(glance_out(&e->whole, edges.p[i].v)), n2 = to > i + 1 ? unit(glance_out(&e->whole, edges.p[i + 1].v)) : n1;
        // The rim goes round it, and a keel along it.
        if (dot(sub(p, mid), up) > .5f * r || fabsf(dot(unit(sub(POINT(b), POINT(a))), up)) > .7f || (to > i + 1 && (dot(n1, n2) > .6f || mostf(dot(n1, mul(up, -1.f)), dot(n2, mul(up, -1.f))) < .7f))) continue;
        // How far the skin is from it.
        float near = FLT_MAX;
        for (int k = 0; k < 64; k++) { Hit h; if (wide_ray(&w->skin, p, way_at(k, 64), 4.f * r, &h)) near = leastf(near, h.t); }
        if (near > 1e30f || near < mostf(4e-4f, .15f * r) || near <= s->out) continue;
        const V3 out = unit(add(n1, n2));
        if (free_at(w, add(p, mul(out, .02f * r)), out, FLT_MAX) < .2f) continue;
        s->out = near; s->at = p;
    }
#undef POINT
    return s->turn < FLT_MAX || s->out > 0.f;
}
void glance_seats(Glance *e) {
    Ids asked = {0}, which = {0}, wrong = {0};
    double large = 0.;
    float least_ = FLT_MAX;
    for (size_t i = 0; i < e->pieces.n; i++) {
        const GlancePiece *p = &e->pieces.p[i];
        const bool is = horny(mat_of(e, p)) || horny(glance_part(e, p->first));
        if (is && p->tris >= SEAT_LEAST && p->tris <= SEAT_MOST && p->px && softly(e, p->first) && asked.n < SEAT_ASKED) PUSH(e->m, asked, (uint32_t)i);
        if (!is && softly(e, p->first)) large = most(large, p->area);
    }
    glance_number(e, GLANCE_SEAT, 0.f, 1.f, "no claw, horn or tooth grows out of a skin");
    if (!asked.n) return;
    Sat w = {.e = e, .m = e->m};
    Tri3s skins = {0};
    Flags body = {0};
    SIZED(e->m, body, e->pieces.n);
    for (size_t i = 0; i < e->pieces.n; i++) {
        const GlancePiece *p = &e->pieces.p[i];
        const char *mat = mat_of(e, p), *part = glance_part(e, p->first);
        body.p[i] = p->area > .02 * large && softly(e, p->first) && !horny(mat) && !horny(part) && (living(mat) || living(part));
    }
    for (uint32_t t = 0; t < e->piece.n; t++) if (AT(body, e->piece.p[t])) { PUSH(e->m, skins, review_tri(e->s, t)); PUSH(e->m, w.of, t); }
    if (!skins.n) return;
    w.skin = bvh_wide_over(e->m, skins, e->threads);
    SIZED(e->m, which, e->pieces.n);
    FILL(which, UINT32_MAX);
    LIST(Ids, Lists);
    Lists faces = {0};
    for (size_t i = 0; i < asked.n; i++) { which.p[asked.p[i]] = (uint32_t)i; PUSH(e->m, faces, ((Ids){0})); }
    for (uint32_t t = 0; t < e->piece.n; t++) { const uint32_t i = which.p[e->piece.p[t]]; if (i != UINT32_MAX) PUSH(e->m, faces.p[i], t); }
    // All that are bare are one finding, and it is shown at the largest of them; one whose root is out goes before.
    size_t all = 0, bare = 0, out = 0, worst = SIZE_MAX, far = SIZE_MAX;
    Seat flat = {0}, off = {0};
    Seats bares = {0};
    for (size_t i = 0; i < asked.n; i++) {
        Seat s;
        Mem own;
        mem_open(&own);
        w.m = &own;
        const bool is = seat_of(&w, &faces.p[i], &s);
        mem_close(&own);
        if (!is) continue;
        all++;
        if (s.out > 0.f) { out++; if (s.out > off.out) { off = s; far = i; } }
        else if (s.turn < SEAT_FLAT) { bare++; PUSH(e->m, bares, s); if (s.wide > flat.wide) { flat = s; worst = i; } }
        if (s.out > 0.f || s.turn < SEAT_FLAT) PUSH(e->m, wrong, asked.p[i]);
        least_ = leastf(least_, s.turn);
    }
    if (!all) return;
    glance_number(e, GLANCE_SEAT, out ? 1.8f : bare ? 1.5f : SEAT_FLAT / mostf(least_, SEAT_FLAT) * .99f, 1.f, out ? "of a root that stands out of the skin" : "of a claw, horn or tooth the skin meets flat");
    if (!out && !bare) return;
    const Seat *s = out ? &off : &flat;
    const GlancePiece *p = &e->pieces.p[asked.p[out ? far : worst]];
    const char *name = *mat_of(e, p) ? mat_of(e, p) : glance_part(e, p->first), *names = name, *more = "";
    for (size_t i = 0; i < wrong.n; i++) {
        const char *q = mat_of(e, &e->pieces.p[wrong.p[i]]);
        if (*q && !strstr(names, q)) names = TELL("%s and %s", names, q);
    }
    if (out && bare) more = TELL("; and at %zu more the skin meets them flat", bare);
    // Which: where some are held and some are not, their number alone sends its maker round all of them.
    const char *where = "";
    if (bares.n) qsort(bares.p, bares.n, sizeof *bares.p, by_turn);
    for (size_t i = 0; bare > 1 && i < bares.n && i < 3; i++) { const V3 q = bares.p[i].at; where = TELL("%s%s(%.3g, %.3g, %.3g)", where, i ? ", " : "; flattest at ", (double)q.c[0], (double)q.c[1], (double)q.c[2]); }
    const char *text = out ? TELL("%zu of %zu pieces of %s that grow out of the skin stand%s out of it with the root itself, here by %s, so the edge it was cut off with is seen%s. Two steps, for the root set deeper alone is met flat: that, and then the skin raised round each where it comes out", out, all, names, out == 1 ? "s" : "", glance_long(e->m, s->out), more)
        : TELL("%zu of %zu pieces of %s are only put into the skin: it meets them flat, in a bare line (here one %s wide), as no claw, horn or tooth is held%s", bare, all, names, glance_long(e->m, s->wide * 2.f), where);
    glance_found(e, GLANCE_SEAT, out ? 1.8f : 1.5f, .4f, name, TELL(out ? "%s: g = part.grown(skin); ra.carve(skin, lo, hi).rim(g.lines, at=, high=)" : "%s. Raise the skin round each: g = part.grown(skin); ra.carve(skin, lo, hi).rim(g.lines, at=, high=)", text), s->at, s->wide * 3.f, glance_side(e, p->first));
}
