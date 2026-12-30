// See beside.h. Whether a place where the outlines are apart is the model's fault: only where the photograph itself shows it. An outline that was cut through a glow, a shadow or dark cloth before a
// dark wall is no edge of the thing, and a place that a camera nearly as good would explain says nothing of the model.
#include "beside/in.h"

static float sq(float x) { return x * x; }
/// As in fit.c: a colour's light counts for less than its hue.
static float unlike(V3 a, V3 b) { return sqrtf(0.35f * sq(a.c[0] - b.c[0]) + sq(a.c[1] - b.c[1]) + sq(a.c[2] - b.c[2])); }

/// Places of one kind round a pixel, their colours, evenly: of what lies near and of what lies further off.
enum { ACROSS = 19, FEW_ = 2 * ACROSS * ACROSS };
typedef struct { V3 p[FEW_]; size_t n; } Few_;
/// `way` 1: outside of both by some pixels, -1: within both.
static void few_of(const ApartGround *g, const PhotoEdge *want, const PhotoEdge *mine, V2 at, float r, int way, Few_ *out) {
    for (int v = 0; v < ACROSS; v++) for (int u = 0; u < ACROSS; u++) {
        const float x = at.c[0] + r * (2.f * (float)u / (float)(ACROSS - 1) - 1.f), y = at.c[1] + r * (2.f * (float)v / (float)(ACROSS - 1) - 1.f);
        if (!(x >= 0.f && y >= 0.f && x < (float)g->w && y < (float)g->h) ) continue;
        const size_t q = place((double)y) * g->w + place((double)x);
        const float a = AT(want->off, q) * (float)way, b = AT(mine->off, q) * (float)way;
        if (a > 2.5f && b > 2.5f) SPOT(out->p, out->n++) = AT(g->want.lab, q);
    }
}
/// How unlike the third most like of them is.
static float like(const Few_ *f, V3 x) {
    float l[3] = {9.f, 9.f, 9.f};
    for (size_t i = 0; i < f->n; i++) {
        const float far = unlike(SPOT(f->p, i), x);
        for (int k = 0; k < 3; k++) if (far < l[k]) { for (int z = 2; z > k; z--) l[z] = l[z - 1]; l[k] = far; break; }
    }
    return l[2];
}
/// Of the piece that only one of them has at a place: how much has the colours it would have if the photograph's outline is right: the ground's where the thing is not, others where it is. `wide_`: so far about its own colours are looked for: a hole may be a dark place of it.
static float shows(const ApartGround *g, const PhotoEdge *want, const PhotoEdge *mine, V2 at, float r, float wide_, bool missing) {
    Few_ out, in;
    out.n = in.n = 0;
    few_of(g, want, mine, at, r, 1, &out);
    few_of(g, want, mine, at, r, -1, &in);
    if (wide_ > r) { few_of(g, want, mine, at, wide_, -1, &in); few_of(g, want, mine, at, wide_, 1, &out); }
    if (out.n < 6 || in.n < 6) return 1.f;
    // Where the thing itself is here and there as dark as the wall behind it, what was left out by its colour may be such a place: a hole above all.
    size_t alike = 0;
    for (size_t i = 0; i < in.n && !missing; i++) alike += like(&out, SPOT(in.p, i)) < 0.03f;
    if ((float)alike > (wide_ > r ? 0.03f : 0.3f) * (float)in.n) return 0.f;
    size_t all = 0, right = 0;
    const int reach = (int)(0.5f * r), step = reach > 24 ? reach / 24 : 1;
    for (int v = -reach; v <= reach; v += step) for (int u = -reach; u <= reach; u += step) {
        const float x = at.c[0] + (float)u, y = at.c[1] + (float)v;
        if (!(x >= 0.f && y >= 0.f && x < (float)g->w && y < (float)g->h)) continue;
        const size_t q = place((double)y) * g->w + place((double)x);
        // Not the last pixel or two beside an outline: they are of both.
        if (missing ? !(AT(want->off, q) < -1.5f && AT(mine->off, q) > 0.5f) : !(AT(mine->off, q) < -0.5f && AT(want->off, q) > 1.5f)) continue;
        const float o = like(&out, AT(g->want.lab, q)), i = like(&in, AT(g->want.lab, q));
        all++;
        // Cloth as dark as the wall behind it: like both, which speaks for neither.
        // Where the thing is not, the ground itself is seen, not something about as dark.
        right += missing ? o > 0.02f && o > i : o < 0.02f && (o < 0.7f * i || (i > 0.03f && !(wide_ > r)));
    }
    return all < 6 ? 1.f : (float)right / (float)all;
}
void differ_sure(Mem *m, const ApartGround *g, const Flags *then, const BodyOf *b, const Flags *other, size_t others, bool grown, PhotoPlaces *places) {
    if (!places->n || then->n != g->w * g->h) return;
    Mem own;
    mem_open(&own);
    const PhotoEdge want = photo_edge(&own, &g->want.on, g->w, g->h, g->threads), mine = photo_edge(&own, then, g->w, g->h, g->threads);
    PhotoEdge *also = mem_grow(&own, NULL, &(size_t){0}, others + 1, sizeof *also);
    for (size_t i = 0; i < others; i++) also[i] = photo_edge(&own, &other[i], g->w, g->h, g->threads);
    size_t box[4] = {g->w, g->h, 0, 0};
    for (size_t i = 0; i < want.line.n; i++) { const size_t x = want.line.p[i] % g->w, y = want.line.p[i] / g->w; if (x < box[0]) box[0] = x; if (x + 1 > box[2]) box[2] = x + 1; if (y < box[1]) box[1] = y; if (y + 1 > box[3]) box[3] = y + 1; }
    const float side = box[2] > box[0] ? mostf((float)(box[2] - box[0]), (float)(box[3] - box[1])) : 1.f;
    PhotoPlaces left = {0};
    for (size_t i = 0; i < places->n; i++) {
        const PhotoPlace *p = &places->p[i];
        // A flame has no edge of its own.
        if (p->tri < b->part.n && differ_airy(b, b->part.p[p->tri])) continue;
        // Clear glass before a dark wall looks as if it were not there, and before a busy one its edge is as likely another thing's.
        if ((grown || p->kind == PHOTO_EXTRA) && p->tri < b->part.n && differ_clear(b, b->part.p[p->tri])) continue;
        // A sliver between two things is not further out than it is wide that way.
        if (p->kind != PHOTO_MOVED && !p->gap && p->far * p->far > 1.6f * (fabsf(p->right) * p->size[0] + fabsf(p->up) * p->size[1])) continue;
        // Where the photograph's outline is there.
        const float d = photo_off(&want, p->seen);
        const V2 n = photo_way(&want, p->seen), at = {{p->seen.c[0] - n.c[0] * d, p->seen.c[1] - n.c[1] * d}};
        // (A hole is as far from the model's outline as it lies deep in it.)
        const float off = mostf(fabsf(d), fabsf(photo_off(&mine, at))), px = p->gap ? leastf(off, 0.04f * side) : off;
        const float plain = differ_plain(g, &want, at, mostf(0.02f * side, 1.2f * px + 4.f)), its = p->kind == PHOTO_MOVED ? 1.f : shows(g, &want, &mine, (V2){{0.5f * (at.c[0] + p->seen.c[0]), 0.5f * (at.c[1] + p->seen.c[1])}}, mostf(0.08f * side, 3.f * px), p->gap ? 0.3f * side : 0.f, p->kind == PHOTO_MISSING);
        bool is = plain > 0.5f && its > 0.5f;
        for (size_t k = 0; k < others; k++) is &= fabsf(photo_off(&also[k], at)) > 0.5f * px;
        if (is) PUSH(m, left, *p);
    }
    *places = left;
    mem_close(&own);
}
