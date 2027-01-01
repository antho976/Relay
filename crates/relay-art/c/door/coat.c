// A coat on a maker's own mesh by numbers at its points, as strips with pictures: what groom(skin=) of a recipe grows for a figure (c/groom), by itself.
// Its colours are in its pictures, for a maker's mesh has no colours of points that every viewer draws.
#include "door/door.h"
#include "file/png.h"
#include "groom/abc.h"
#include "groom/cards.h"
#include "groom/crop.h"
#include "groom/edge.h"
#include "groom/fleece.h"
#include "groom/in.h"
#include "groom/locks.h"
#include "groom/own.h"
#include "groom/strip.h"
#include "groom/sunk.h"
#include "groom/swath.h"
#include "groom/weft.h"
#include "human/map.h"

#define FINE_ 1e-4f                                             /* metres across: a guard hair */
enum { FEW_LINES = 20000 };                                      // more drawn hairs than this are a coat, and not each a strip

static bool fewer(const void *of, Mem *m, const Figure *f, size_t tris, Figure *out) {
    (void)of;
    Mesh few;
    if (!door_sparser(m, &f->mesh, tris, &few)) return false;
    *out = *f;
    out->mesh = few;
    return true;
}
V3s door_above(Mem *m, Mesh *s, const Bvh *over, unsigned threads) {
    groom_above(s, over, threads);
    return groom_outward(m, s);
}
/// A picture as an array of the answer.
static const char *shown(Door *d, const char *name, const Bytes *png) {
    Png p;
    Wrong w = {{0}};
    if (!png_read(d->m, png->p, png->n, true, &p, &w)) return jot_fmt(d->m, "%s", w.why);
    door_give(d, name, p.px.p, p.high, p.wide, png_channels(p.kind), 'u', 1);
    return NULL;
}
/// Hairs one by one, as an engine has them: here metres and Z up; and what it is told of them.
static void hairs(Door *d, const Groom *g, GroomBunch b) {
    Mem *m = d->m;
    JsonOut o = json_out(m, false);
    Json said;
    JsonWrong w;
    groom_bunch_said(&o, g, &b);
    if (!json_read(m, o.to.p, o.to.n, &said, &w)) give_up(w.why);
    jot_set(m, d->say, "hair", jot_of(m, &said));
    for (size_t i = 0; i < b.at.n; i++) { V3 *p = &AT(b.at, i); *p = v3(p->c[0] / 100.f, -p->c[1] / 100.f, p->c[2] / 100.f); AT(b.wide, i) /= 100.f; }
    door_give(d, "hair_many", b.counts.p, b.counts.n, 1, 1, 'u', 4);
    door_give(d, "hair_at", b.at.p, b.at.n, 1, 3, 'f', 4);
    door_give(d, "hair_wide", b.wide.p, b.wide.n, 1, 1, 'f', 4);
    door_give(d, "hair_color", b.color.p, b.color.n, 1, 3, 'f', 4);
}
const char *door_groom(Door *d, Bytes *abc) {
    Mem *m = d->m;
    static const struct { const char *name; size_t each; } OF[] = {{"hair_many", 1}, {"hair_at", 3}, {"hair_wide", 1}, {"hair_color", 3}, {"hair_group", 1}};
    const ImportArray *a[5] = {0};
    const char *why;
    for (size_t k = 0; k < 5; k++) {
        const ImportArray *is = door_any(d, OF[k].name);
        if (!is) return jot_fmt(m, "groom wants the array `%s` as well", OF[k].name);
        SPOT(a, k) = door_array(m, &d->in.p[0], OF[k].name, k < 2 ? is->rows : k < 4 ? a[1]->rows : a[0]->rows, 1, OF[k].each, &why);       // one of each point, the last one of each hair
        if (!SPOT(a, k)) return why ? why : "groom takes one file of arrays";
    }
    Ids many = {0}, group = {0}, guide = {0};
    V3s at = {0}, color = {0};
    Floats wide_ = {0};
    size_t sum = 0;
    for (size_t i = 0; i < a[0]->rows; i++) {
        const double n = import_at(a[0], i, 0, 0), of = import_at(a[4], i, 0, 0);
        if (!(n >= 2. && n <= 1000.) || !(of >= 0. && of < 1000.)) return jot_fmt(m, "hair %zu has %g points and is of group %g: 2 to 1000 points", i, n, of);
        PUSH(m, many, (uint32_t)n); PUSH(m, group, (uint32_t)of); PUSH(m, guide, 0);
        sum += place(n);
    }
    if (!many.n || sum != a[1]->rows) return jot_fmt(m, "the hairs have %zu points by `hair_many`, and `hair_at` has %zu", sum, a[1]->rows);
    for (size_t i = 0; i < sum; i++) {
        V3 p, c;
        for (size_t k = 0; k < 3; k++) { p.c[k] = (float)import_at(a[1], i, 0, k); c.c[k] = (float)import_at(a[3], i, 0, k); }
        const float w = (float)import_at(a[2], i, 0, 0);
        for (size_t k = 0; k < 3; k++) if (!(fabsf(p.c[k]) < 1e4f) || !(fabsf(c.c[k]) < 1e4f) || !(w >= 0.f && w < 1.f)) return jot_fmt(m, "point %zu of the hairs is no number, or nowhere near", i);
        PUSH(m, at, v3(p.c[0] * 100.f, -p.c[1] * 100.f, p.c[2] * 100.f)); PUSH(m, color, c); PUSH(m, wide_, w * 100.f);
    }
    *abc = groom_curves(m, many, at, wide_, color, group, guide);
    return NULL;
}
/// Hairs made here handed on as an engine has them; why not, or NULL.
static const char *own_hairs(Door *d, GroomBunch b, size_t many, const char *mat) {
    Mem *m = d->m;
    for (size_t i = 0; i < b.at.n; i++) { V3 *p = &AT(b.at, i); *p = v3(p->c[0] * 100.f, -p->c[1] * 100.f, p->c[2] * 100.f); AT(b.wide, i) *= 100.f; }
    Groom g = {.kind = "fur", .mat = mat, .varied = true};
    if (!groom_style_of("fur", &g.style)) return "there is no fur";
    SIZED(m, g.roots, many);
    PUSH(m, g.own, v3(0.f, 0.f, 0.f));
    g.look.shine = 1.f;
    for (size_t i = 0; i < b.color.n; i++) g.look.color = add(g.look.color, mul(AT(b.color, i), 1.f / (float)b.color.n));
    hairs(d, &g, b);
    return NULL;
}
/// Hairs of as many points each as a list with a count for each, wide and coloured point by point.
/// cut: they end as scissors leave them, not in a point.
static void bunched(Mem *m, const GroomHairs *h, bool cut, GroomBunch *b) {
    *b = (GroomBunch){0};
    SIZED(m, b->counts, h->wide.n);
    FILL(b->counts, (uint32_t)h->n);
    SIZED(m, b->at, h->at.n);
    SIZED(m, b->color, h->at.n);
    SIZED(m, b->wide, h->at.n);
    copy(b->at.p, h->at.p, h->at.n * sizeof(V3));
    for (size_t i = 0; i < h->wide.n; i++) for (size_t k = 0; k < h->n; k++) {
        const float t = (float)k / (float)(h->n - 1), e = withinf((t - 0.55f) / 0.45f, 0.f, 1.f);
        AT(b->color, i * h->n + k) = lerp(AT(h->root, i), AT(h->tip, i), t);
        AT(b->wide, i * h->n + k) = AT(h->wide, i) * (1.f - (cut ? 0.3f : 0.75f) * e * e * (3.f - 2.f * e));
    }
}
/// Lines drawn far from what they grow on were written in other units or other axes: how many of `many`, each of `points`, begin so.
static size_t astray(const Mesh *skin, const V3 *line, size_t many, size_t points) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = mul(lo, -1.f);
    for (size_t i = 0; i < skin->at.n; i++) { lo = lower(lo, AT(skin->at, i)); hi = upper(hi, AT(skin->at, i)); }
    const float near = 0.1f * len(sub(hi, lo));
    size_t off = 0;
    for (size_t i = 0; i < many; i++) { const V3 p = line[i * points]; bool in = true; for (int k = 0; k < 3; k++) in &= p.c[k] >= lo.c[k] - near && p.c[k] <= hi.c[k] + near; off += !in; }
    return off;
}
/// How much grows at a place on the skin, and how high the wool there is.
static float grows_at(const Mesh *skin, const Tri3s *all, const Bvh *tree, V3 p, const Floats *much, const Floats *high, float *is) {
    Near n;
    *is = 0.f;
    if (!bvh_nearest(tree, p, FLT_MAX, &n)) return 0.f;
    const uint32_t *k = SPAN(skin->corners, (size_t)n.tri * 3, 3);
    const V3 s = door_shares(&AT(*all, n.tri), n.at);
    *is = s.c[0] * AT(*high, k[0]) + s.c[1] * AT(*high, k[1]) + s.c[2] * AT(*high, k[2]);
    return s.c[0] * AT(*much, k[0]) + s.c[1] * AT(*much, k[1]) + s.c[2] * AT(*much, k[2]);
}
/// What the wool under it lies on: the skin where `much` of it grows, by point, as few triangles as that, `high` off it, by point. False: there is none.
static bool ground_of(Door *d, const Mesh *skin, const Floats *much, const Floats *high, size_t tris, GroomGround *out) {
    Mem *m = d->m;
    V3s at = {0};
    Tris tris_ = {0};
    // One sheet, also where the skin is cut for its pictures: an end of it is let run out.
    Map3 places = {0};
    for (size_t i = 0; i + 2 < skin->corners.n; i += 3) {
        const uint32_t *k = SPAN(skin->corners, i, 3);
        if (!(AT(*much, k[0]) > 0.f || AT(*much, k[1]) > 0.f || AT(*much, k[2]) > 0.f)) continue;
        Tri t;
        for (int q = 0; q < 3; q++) { const V3 p = add(AT(skin->at, k[q]), v3(0.f, 0.f, 0.f)); t.v[q] = map_get3(&places, p); if (t.v[q] == UINT32_MAX) { t.v[q] = (uint32_t)at.n; (void)map_set3(m, &places, p, t.v[q]); PUSH(m, at, p); } }
        if (t.v[0] != t.v[1] && t.v[1] != t.v[2] && t.v[2] != t.v[0]) PUSH(m, tris_, t);
    }
    if (!tris_.n) return false;
    *out = (GroomGround){.on = mesh_of_tris(m, at, tris_)};
    if (tris_.n > tris) { Mesh few; if (!door_sparser(m, &out->on, tris, &few) || faces_of(&few) > tris + tris / 4) return false; out->on = mesh_bare(m, &few, NULL); }
    const Tri3s all = mesh_tri3s(m, skin->at, skin->corners);
    const Bvh tree = bvh_on(m, all, d->threads);
    out->up = door_above(m, &out->on, &tree, d->threads);
    for (size_t t = 0; t < faces_of(&out->on); t++) {
        const uint32_t *k = SPAN(out->on.corners, t * 3, 3);
        float least_ = 1.f, deep;
        for (int q = 0; q < 6; q++) { const V3 a = AT(out->on.at, k[q % 3]); least_ = leastf(least_, grows_at(skin, &all, &tree, q < 3 ? a : mul(add(a, AT(out->on.at, k[(q + 1) % 3])), 0.5f), much, high, &deep)); }
        PUSH(m, out->much, least_);
    }
    for (size_t i = 0; i < out->on.at.n; i++) { V3 *p = &AT(out->on.at, i); float off; (void)grows_at(skin, &all, &tree, *p, much, high, &off); *p = add(*p, mul(AT(out->up, i), mostf(off, 1.5e-4f))); }
    return true;
}
/// Strips and their pictures as the answer; why not, or NULL.
static const char *strips_given(Door *d, const GroomWefts *l) {
    const char *why;
    door_give(d, "v", l->at.p, l->at.n, 1, 3, 'f', 4);
    door_give(d, "f", l->tris.p, l->tris.n, 1, 3, 'u', 4);
    door_give(d, "uv", l->uv.p, l->tris.n, 3, 2, 'f', 4);
    door_give(d, "n", l->n.p, l->tris.n, 3, 3, 'f', 4);
    static const char *const OF[] = {"color", "normal", "orm"};
    for (size_t i = 0; i < l->files.n; i++) if (AT(l->files, i).is < 3 && (why = shown(d, SPOT(OF, AT(l->files, i).is), &AT(l->files, i).png))) return why;
    return NULL;
}
/// The wool between locks: where their roots lie all round, and not beside the outer ones, where its end would be seen. It fills the gaps to over half as high as the locks
/// about it stand: lower, it lies in their shadow, and the coat is barred with dark from a metre off; higher, it comes out over them. At its rim it comes down to the skin.
static bool between_locks(Door *d, const GroomOwn *o, const Mesh *skin, size_t many, size_t tris, GroomGround *out) {
    enum { ROUND = 7 };
    Mem *m = d->m;
    const Tri3s all = mesh_tri3s(m, skin->at, skin->corners);
    const Bvh tree = bvh_on(m, all, d->threads);
    GroomNear near = near_new(0.02f);
    Floats much = {0}, high = {0}, stands = {0};
    for (size_t i = 0; i < many; i++) groom_near_put(m, &near, AT(o->lines, i * o->points), (uint32_t)i);
    float apart = 0.f;
    for (size_t i = 0; i < many; i++) {
        GroomFound two[2];
        Near n;
        const size_t found = groom_near_few(&near, AT(o->lines, i * o->points), 2, NULL, NULL, 0, two);
        apart += two[found - 1].d / (float)many;
        const V3 mid = AT(o->lines, i * o->points + o->points / 2);
        PUSH(m, stands, bvh_nearest(&tree, mid, FLT_MAX, &n) ? len(sub(mid, n.at)) : 0.f);
    }
    for (size_t v = 0; v < skin->at.n; v++) {
        GroomFound few[ROUND];
        const V3 p = AT(skin->at, v);
        const size_t n = groom_near_few(&near, p, ROUND, NULL, NULL, 0, few);
        V3 off = v3(0.f, 0.f, 0.f);
        float far = 0.f, all_ = 0.f, least_ = FLT_MAX;
        for (size_t i = 0; i < n; i++) { const float h = AT(stands, few[i].i); off = add(off, sub(AT(o->lines, few[i].i * o->points), p)); far += few[i].d; all_ += h / (float)n; least_ = leastf(least_, h); }
        const float in = n == ROUND && few[0].d < 2.5f * apart ? 1.f - ease((len(off) / mostf(far, 1e-6f) - 0.3f) / 0.5f) : 0.f;
        PUSH(m, much, in);
        PUSH(m, high, in > 0.f ? ease((in - 0.7f) / 0.3f) * leastf(0.6f * all_, 0.8f * least_) : 0.f);
    }
    return ground_of(d, skin, &much, &high, tris, out);
}
/// Long hair by the locks its maker drew, over all of the mesh it is said to (groom/locks.h).
enum { STRIPS_TRIS = 36 };      // triangles a lock has to have before some go to the wool: with fewer it is a flat strip or two already
#define LONG_LOCKS 0.08f         /* metres: what stands between longer ones is looked into from near, and wool there is a brown board */
static const char *locked(Door *d, const GroomOwn *o, const Mesh *skin, const char *mat, size_t tris, size_t strands, uint32_t seed, float vary) {
    Mem *m = d->m;
    const char *why;
    const size_t many = o->lines.n / o->points, off = astray(skin, o->lines.p, many, o->points);
    if (off * 5 > many) return jot_fmt(m, "%zu of %zu locks begin nowhere near the mesh they are to grow on: their first points are their roots, in its metres, Z up", off, many);
    const bool real = jot_get(d->req, "real")->kind == JSON_TRUE;
    GroomLocked l;
    groom_locks(m, o, skin, &(GroomLocksWith){.strands = strands, .seed = seed, .vary = vary, .threads = d->threads}, &l);
    if (!l.many) return "every lock is a point: its first and its last one lie at the same place";
    float mean = 0.f;
    for (size_t i = 0; i < many; i++) mean += groom_long(SPAN(o->lines, i * o->points, o->points), o->points) / (float)many;
    GroomGround ground;
    const GroomGround *wool = mean < LONG_LOCKS && many >= 200 && tris >= STRIPS_TRIS * many && between_locks(d, o, skin, many, tris / 16, &ground) ? &ground : NULL;
    const GroomWefts s = groom_crop(m, &l.even, &(GroomWeftWith){.tris = tris, .seed = seed, .threads = d->threads, .skin = skin, .wool = wool, .fur = true});
    if ((why = strips_given(d, &s))) return why;
    // A lock that has not two strips is one flat one, or shares it with the next.
    const size_t strips = s.cards * tris / most_of(tris - (wool ? faces_of(&wool->on) : 0), 1);      // as many as there were without the wool: that is a lock's as well
    if (strips < 2 * many) door_note(d, "wrong", jot_fmt(m, "tris=%zu are few for %zu locks: %.1f strips each, and a lock is round from three on: tris=%.0f", tris, many, (double)strips / (double)many, ceil(3. * (double)many / (double)most_of(strips, 1) * (double)tris / 1000.) * 1000.));
    if (real && (why = own_hairs(d, l.hairs, l.many, mat))) return why;
    if (real && (double)l.many < 5. * (double)many) door_note(d, "wrong", jot_fmt(m, "%zu hairs are %.1f a lock, which shows as threads: more strands=, or fewer locks", l.many, (double)l.many / (double)many));
    jot_set(m, d->say, "strands", jot_whole(m, (int64_t)l.many));
    return NULL;
}
/// Hair by bodies of lines side by side (groom/swath.h). Its second file: `each` (bodies, 2), how many lines and points of each; `at` (all points, 3); by line `root`, `tip`; by
/// body `ends`, `lock`, `fly`, `wide`.
const char *door_swaths(Door *d) {
    Mem *m = d->m;
    const DoorIn *in = &d->in.p[1];
    const char *why;
    Text t;
    const double tris = door_real(d, "tris", 40000.), strands = door_real(d, "strands", 0.), seed = door_real(d, "seed", 0.), vary = door_real(d, "vary", 0.25);
    if (d->in.n != 2) return "swaths takes a mesh, and the lines";
    if (!(tris >= 200. && tris <= 2e6)) return jot_fmt(m, "tris is how many triangles its strips may have, 200 to 2000000, not %g", tris);
    if (!(strands >= 0. && strands <= 2e6)) return jot_fmt(m, "strands is how many hairs it is made of, 2000000 at most, not %g", strands);
    if (!(vary >= 0. && vary <= 2.)) return jot_fmt(m, "vary is how much one hair is lighter than the next, 0 to 2 and .25 as a rule, not %g", vary);
    const ImportArray *each = NULL, *at = NULL, *hue[2], *by[4];
    for (size_t i = 0; i < in->all.n; i++) { const ImportArray *a = &AT(in->all, i); if (!strcmp(a->name, "each")) each = a; else if (!strcmp(a->name, "at")) at = a; }
    if (!each || !at || each->deep * each->each != 2 || at->deep * at->each != 3) return "swaths takes `each` (sheets, 2), how many lines and points, and `at` (all points, 3)";
    GroomSwathed o = {0};
    size_t points = 0, lines = 0;
    static const struct { const char *name; double lo, hi; const char *is; } OF[4] = {{"ends", 0., 1., "1 runs out in fine tips, 0 is shut to its end"}, {"lock", -1., 0.5, "metres, how wide its broad waves are, 0 none"}, {"fly", 0., 20., "single hairs that stand off, 1 the usual, 0 none"}, {"wide", 1e-6, 0.02, "metres across: a hair of 0.08 mm is 0.00008"}};
    for (size_t k = 0; k < 4; k++) if (!(SPOT(by, k) = door_array(m, in, SPOT(OF, k).name, each->rows, 1, 1, &why))) return why ? why : jot_fmt(m, "swaths wants `%s` as well", SPOT(OF, k).name);
    for (size_t i = 0; i < each->rows; i++) {
        const double k = each->deep == 2 ? import_at(each, i, 0, 0) : import_at(each, i, 0, 0), n = each->deep == 2 ? import_at(each, i, 1, 0) : import_at(each, i, 0, 1);
        if (!(k >= 2. && k <= 20000. && n >= 2. && n <= 1000.)) return jot_fmt(m, "sheets[%zu] is of %g lines of %g points: 2 lines or more side by side, each of 2 to 1000 points", i, k, n);
        double x[4];
        for (size_t c = 0; c < 4; c++) if (!((SPOT(x, c) = import_at(SPOT(by, c), i, 0, 0)) >= SPOT(OF, c).lo && SPOT(x, c) <= SPOT(OF, c).hi)) return jot_fmt(m, "`%s` is %g for sheets[%zu]: %s", SPOT(OF, c).name, SPOT(x, c), i, SPOT(OF, c).is);
        PUSH(m, o.of, ((GroomSwath){points, lines, place(k), place(n), (float)x[0], (float)x[1], (float)x[2], (float)x[3]}));
        points += place(k) * place(n);
        lines += place(k);
        if (points > at->rows) break;
    }
    if (points != at->rows) return jot_fmt(m, "the sheets have %zu points or more by `each`, and `at` has %zu", points, at->rows);
    for (size_t k = 0; k < 2; k++) if (!(SPOT(hue, k) = door_array(m, in, k ? "tip" : "root", lines, 1, 3, &why))) return why ? why : "swaths wants `root` and `tip` as well";
    for (size_t i = 0; i < points; i++) {
        V3 p;
        for (size_t c = 0; c < 3; c++) if (!(fabsf(p.c[c] = (float)(at->deep == 3 ? import_at(at, i, c, 0) : import_at(at, i, 0, c))) < 1e4f)) return "a point of a sheet is no number, or nowhere near";
        PUSH(m, o.at, p);
    }
    for (size_t k = 0; k < 2; k++) for (size_t i = 0; i < lines; i++) {
        V3 p;
        for (size_t c = 0; c < 3; c++) if (!((p.c[c] = (float)import_at(SPOT(hue, k), i, 0, c)) >= 0.f && p.c[c] <= 1.f)) return jot_fmt(m, "%s is a colour, a line of a sheet each or one for all, 0..1", k ? "tip" : "root");
        PUSH(m, *(k ? &o.tip : &o.root), p);
    }
    size_t off = 0;
    for (size_t i = 0; i < o.of.n; i++) { const GroomSwath *s = &AT(o.of, i); off += astray(&d->in.p[0].mesh, SPAN(o.at, s->first, s->lines * s->points), s->lines, s->points); }
    if (off * 5 > lines) return jot_fmt(m, "%zu of %zu lines begin nowhere near the mesh they are to grow on: their first points are their roots, in its metres, Z up", off, lines);
    const bool real = jot_get(d->req, "real")->kind == JSON_TRUE;
    const char *mat = jot_word(jot_get(d->req, "mat"), &t) && t.n ? jot_word_of(m, t) : "Hair";
    GroomSwathes l;
    groom_swathes(m, &o, &d->in.p[0].mesh, &(GroomSwathWith){.tris = place(tris), .strands = place(strands), .seed = seed >= 0. && seed < 4e9 ? (uint32_t)seed : 0, .vary = (float)vary, .hairs = real, .threads = d->threads}, &l);
    if (!l.side) return "there is no room between the lines of any sheet: they lie on one another, or are points";
    if (l.crossed != SIZE_MAX) door_note(d, "wrong", jot_fmt(m, l.backward ? "sheets[%zu]: a line at (%.3f, %.3f, %.3f) runs against the one beside it: every line from its root to its tip" : "sheets[%zu] goes through itself at (%.3f, %.3f, %.3f): its lines are to lie side by side, in order", l.crossed, (double)l.where.c[0], (double)l.where.c[1], (double)l.where.c[2]));
    if (l.asks) door_note(d, "wrong", jot_fmt(m, "tris=%g are few for it: it bends in corners; tris=%.0f holds from an arm's length", tris, ceil((double)l.asks / 1000.) * 1000.));
    if (real && (why = own_hairs(d, l.hairs, l.many, mat))) return why;
    door_give(d, "v", l.at.p, l.at.n, 1, 3, 'f', 4);
    door_give(d, "f", l.tris.p, l.tris.n, 1, 3, 'u', 4);
    door_give(d, "uv", l.uv.p, l.tris.n, 3, 2, 'f', 4);
    door_give(d, "n", l.n.p, l.tris.n, 3, 3, 'f', 4);
    door_give(d, "color", l.color.p, l.high, l.side, 4, 'u', 1);
    door_give(d, "normal", l.normal.p, l.high, l.side, 3, 'u', 1);
    door_give(d, "orm", l.orm.p, l.high, l.side, 3, 'u', 1);
    jot_set(m, d->say, "strands", jot_whole(m, (int64_t)l.many));
    return NULL;
}
/// By groom/grow.c: lines so few that each is a strip of its own, whiskers, lashes, blades. each: its hairs one by one too.
static const char *grown(Door *d, const GroomOwn *numbers, Mesh skin, const char *mat, size_t tris, size_t strands, uint32_t seed, float vary, bool each) {
    Mem *m = d->m;
    const char *why;
    skin.layers.n = 0;
    Ids one = {0};
    SIZED(m, one, faces_of(&skin));
    FILL(one, 0);
    (void)mesh_give(m, &skin, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = one});
    Figure f = {.name = "SK_Door", .mesh = skin};
    PUSH(m, f.joints, ((Joint){"root", NO_BONE, TRS_HERE}));
    PUSH(m, f.mats, "Skin");
    for (size_t i = 0; i < skin.at.n; i++) PUSH(m, f.skin, rig_whole(0));
    f.bare = &f;
    RGroomRecipe r;
    if (!groom_usual(m, "fur", &r)) return "there is no fur";
    r.mat = (Text){mat, strlen(mat)};
    r.on = (RTextOpt){0};
    r.metres.c[0] = (RRealOpt){0};
    r.tris = (RU32Opt){true, (uint32_t)tris};
    if (strands) r.strands = (RU32Opt){true, (uint32_t)strands};
    r.look.vary = vary;
    r.seed = seed;
    const GroomWith with = {.own = numbers, .threads = d->threads};
    Groom *g = NULL;
    if (!groom_grow(m, &r, &f, &f, NULL, &with, &g, &why)) return why;
    Grooms all = {0};
    PUSH(m, all, g);
    const GroomCards c = groom_cards(m, all, &f, mat, 1., (Reals){0}, &(GroomCardsWith){NULL, fewer, d->threads, true});
    const GroomPiece *p = &AT(c.lods, 0);
    if (!p->tris.n) return "nothing grows on it: length is 0 at every point";
    if (each) hairs(d, g, groom_bunch(m, g, d->threads));
    V2s uv = {0};
    V3s up = {0};
    for (size_t i = 0; i < p->tris.n; i++) for (int k = 0; k < 3; k++) { const uint32_t v = AT(p->tris, i).v[k]; PUSH(m, uv, AT(p->uv, v)); PUSH(m, up, AT(p->up, v)); }
    door_give(d, "v", p->at.p, p->at.n, 1, 3, 'f', 4);
    door_give(d, "f", p->tris.p, p->tris.n, 1, 3, 'u', 4);
    door_give(d, "uv", uv.p, p->tris.n, 3, 2, 'f', 4);
    door_give(d, "n", up.p, p->tris.n, 3, 3, 'f', 4);
    static const char *const OF[] = {"color", "normal", "orm"};
    for (size_t i = 0; i < c.files.n; i++) if (AT(c.files, i).is < 3 && (why = shown(d, OF[AT(c.files, i).is], &AT(c.files, i).png))) return why;
    for (size_t i = 0; i < c.notes.n; i++) door_note(d, "wrong", AT(c.notes, i));
    jot_set(m, d->say, "strands", jot_whole(m, (int64_t)g->roots.n));
    return NULL;
}
/// The same lines as hairs of a coat.
static GroomHairs drawn_hairs(Mem *m, const GroomOwn *o, const Mesh *skin, unsigned threads) {
    GroomHairs h = {.n = o->points, .at = o->lines};
    const size_t many = o->lines.n / o->points;
    SIZED(m, h.wide, many);
    if (o->wide.n) copy(h.wide.p, o->wide.p, many * sizeof(float));
    else FILL(h.wide, 8e-5f);
    const V3 usual = v3(0.23f, 0.16f, 0.10f);
    for (size_t i = 0; i < many; i++) {
        PUSH(m, h.root, o->root.n ? AT(o->root, i) : o->tip.n ? AT(o->tip, i) : usual);
        PUSH(m, h.tip, o->tip.n ? AT(o->tip, i) : AT(h.root, i));
    }
    groom_ways_out(m, &h, skin, threads);
    return h;
}
static float widths(const Floats *l) { double s = 0.; for (size_t i = 0; i < l->n; i++) s += (double)AT(*l, i); return (float)s; }
/// Hairs that are there as strips; why not, or NULL. drawn: each as its maker drew it; said: as wide as their maker said.
static const char *wefted(Door *d, const GroomHairs *all, const Mesh *skin, const GroomGround *wool, size_t tris, uint32_t seed, bool head, bool coat, bool drawn, bool said) {
    Mem *m = d->m;
    // On a strip a hair is as fine as hair is: what hides the skin is that strips lie over each other, and thick ones are straw. Unsaid, so few are so thick that they hide it 4.5 times over: twice is left.
    GroomHairs fine_ = *all, *h = &fine_;
    if (!head && !said) { fine_.wide = (Floats){0}; for (size_t i = 0; i < all->wide.n; i++) PUSH(m, fine_.wide, leastf(AT(all->wide, i), mostf(FINE_, 0.45f * AT(all->wide, i)))); fine_.full = widths(&all->wide) / mostf(widths(&fine_.wide), 1e-12f); }
    const char *why;
    Mesh few = *skin;
    // A card is flat and wears the hairs of another: of locks that curl it would be a scrap of paper, seen flat or from behind. Those need strips that go their way.
    // And of a short coat they are small stiff brushes, each as full as the next where it should run out. Only where strips are too few to hide the skin do cards that all share their pictures.
    const bool plain = !head && groom_curls(h) <= 0.25f;
    const float seen = h->full > 0.f ? 2.9f : 2.2f;              // between finer hairs skin is seen for longer
    GroomWefts l = {0};
    if (!plain || !drawn) l = groom_crop(m, h, &(GroomWeftWith){.tris = tris, .seed = seed, .threads = d->threads, .skin = skin, .wool = wool, .coat = coat, .fur = !head || coat});
    const bool cards = plain && (drawn || (l.covers > 0.f && l.covers < 2.2f)), lined = cards && (faces_of(skin) <= tris / 7 || door_sparser(m, skin, tris / 7, &few));
    if (cards) l = groom_weft(m, all, skin, &(GroomWeftWith){.tris = tris, .threads = d->threads, .under = lined ? &few : NULL});
    // Cards so few for long hair show as flakes.
    if (l.asks > 6 * tris && l.apart > 0.019f) l = groom_crop(m, h, &(GroomWeftWith){.tris = tris, .seed = seed, .threads = d->threads, .skin = skin, .wool = wool, .fur = true});
    if ((why = strips_given(d, &l))) return why;
    // Once over and a half and less, they lie apart as flakes whatever is under them. From there to three times skin is seen between them in places, which undercoat() colours for no triangles at all, or
    // which a maker of a thin coat wants: of that nothing is said (looked at on a horse's back, with and without).
    const float apart = seen * 0.68f;
    if (l.covers > 0.f && l.covers < apart) door_note(d, "wrong", jot_fmt(m, "tris=%zu are few for so much coat: its strips lie apart, each seen by itself; tris=%.0f closes them, and undercoat() colours the skin under them", tris, ceil((double)tris * pow((double)(seen / l.covers), 1.8) / 1000.) * 1000.));
    return NULL;
}
/// Whether much of a coat is so long that it is seen as locks rather than as a pile: a card of such hair is a scale.
static bool is_long(const GroomOwn *o) {
    double all = 0., some = 0.;
    for (size_t i = 0; i < o->tris.n; i++) {
        const Tri t = AT(o->tris, i);
        const float l = (AT(o->length, t.v[0]) + AT(o->length, t.v[1]) + AT(o->length, t.v[2])) / 3.f;
        const V3 a = AT(o->at, t.v[0]);
        const double area = (double)len(cross(sub(AT(o->at, t.v[1]), a), sub(AT(o->at, t.v[2]), a)));
        if (l > 0.f) all += area;
        if (l > 0.055f) some += area;
    }
    return some > 0.12 * all;
}
static int rising(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
/// How the hairs stand off the skin, root to tip, in the middle of all and about where they lie flattest and stand most: a number, for nobody but their maker knows what it was to be.
static const char *stand(Mem *m, const GroomHairs *h) {
    enum { SIDE = 6, CELLS = SIDE * SIDE * SIDE };
    typedef struct { V3 at; Floats is; } Cell;
    const size_t many = h->wide.n;
    Mem own;
    mem_open(&own);
    LIST(Cell, Cells);
    Cells cells = {0};
    SIZED(&own, cells, CELLS);
    for (size_t i = 0; i < CELLS; i++) AT(cells, i) = (Cell){0};
    V3 lo = AT(h->at, 0), hi = lo;
    for (size_t i = 0; i < many; i++) { lo = lower(lo, AT(h->at, i * h->n)); hi = upper(hi, AT(h->at, i * h->n)); }
    const V3 size = sub(hi, lo);
    const float wide_ = mostf(mostf(size.c[0], size.c[1]), mostf(size.c[2], 1e-6f)) / (float)SIDE;
    Floats all = {0};
    for (size_t i = 0; i < many; i++) {
        const V3 root = AT(h->at, i * h->n), way = sub(AT(h->at, i * h->n + h->n - 1), root);
        if (!(len(way) > 1e-6f)) continue;
        const float is = asinf(withinf(dot(unit(way), AT(h->up, i)), -1.f, 1.f)) * 57.29578f;
        size_t c = 0;
        for (int k = 0; k < 3; k++) c = c * SIDE + (size_t)between(place((double)((root.c[k] - lo.c[k]) / wide_)), 0, SIDE - 1);
        PUSH(&own, all, is);
        PUSH(&own, AT(cells, c).is, is);
        AT(cells, c).at = add(AT(cells, c).at, root);
    }
    const char *o = NULL;
    if (all.n) {
        qsort(all.p, all.n, sizeof(float), rising);
        const Cell *ends[2] = {NULL, NULL};
        for (size_t i = 0; i < CELLS; i++) {
            Cell *c = &AT(cells, i);
            // A few hairs of some corner say nothing of the coat.
            if (c->is.n < 12 || c->is.n * 100 < all.n) continue;
            qsort(c->is.p, c->is.n, sizeof(float), rising);
            for (int k = 0; k < 2; k++) if (!ends[k] || (k ? AT(c->is, c->is.n / 2) > AT(ends[k]->is, ends[k]->is.n / 2) : AT(c->is, c->is.n / 2) < AT(ends[k]->is, ends[k]->is.n / 2))) ends[k] = c;
        }
        o = jot_fmt(m, "%.0f degrees off the skin, root to tip", (double)AT(all, all.n / 2));
        // Alike all over, one number is enough.
        const bool varies = ends[0] && AT(ends[1]->is, ends[1]->is.n / 2) - AT(ends[0]->is, ends[0]->is.n / 2) > 10.f;
        for (int k = 0; k < 2 && varies; k++) {
            const V3 p = mul(ends[k]->at, 1.f / (float)ends[k]->is.n);
            o = jot_fmt(m, "%s; %.0f about (%.3f, %.3f, %.3f)", o, (double)AT(ends[k]->is, ends[k]->is.n / 2), (double)p.c[0], (double)p.c[1], (double)p.c[2]);
        }
    }
    mem_close(&own);
    return o;
}
const char *door_coat(Door *d) {
    Mem *m = d->m;
    // Its numbers are at the points of the skin, or in a file of their own: lines that are the hairs themselves.
    const DoorIn *in = &d->in.p[0], *drawn = &d->in.p[d->in.n - 1];
    Mesh skin = in->mesh;
    skin.layers = (Layers){0};
    Text t;
    const char *mat = jot_word(jot_get(d->req, "mat"), &t) && t.n ? jot_word_of(m, t) : "Fur", *why = NULL;
    const double tris = door_real(d, "tris", 40000.), strands = door_real(d, "strands", 0.), seed = door_real(d, "seed", 0.), vary = door_real(d, "vary", 0.25);
    if (!(tris >= 200. && tris <= 2e6)) return jot_fmt(m, "tris is how many triangles its strips may have, 200 to 2000000, not %g", tris);
    if (!(strands >= 0. && strands <= 2e6)) return jot_fmt(m, "strands is how many hairs it is made of, 2000000 at most, not %g", strands);
    if (!(vary >= 0. && vary <= 2.)) return jot_fmt(m, "vary is how much one hair is lighter than the next, 0 to 2 and .25 as a rule, not %g", vary);
    const bool real = jot_get(d->req, "real")->kind == JSON_TRUE, head = jot_get(d->req, "head")->kind == JSON_TRUE;
    const uint32_t luck = seed >= 0. && seed < 4e9 ? (uint32_t)seed : 0;
    GroomOwn numbers;
    if (!groom_own_read(m, drawn->raw.p, drawn->raw.n, "the coat", &numbers, &why)) return why;
    // Where it ends on bare skin it thins out, and its maker is told how: what lies under it is painted by that (under.c).
    const double edge = door_real(d, "edge", head ? 0. : -1.);
    if (!(edge <= 0.3)) return jot_fmt(m, "edge is over how many metres it thins out to bare skin, 0 to 0.3, and not %g: 2 cm are .02", edge);
    GroomEdge ends = {0};
    if (!numbers.points) groom_edge(m, &numbers, (float)edge, luck, &ends);
    if (numbers.locks) return locked(d, &numbers, &skin, mat, (size_t)tris, (size_t)strands, luck, (float)vary);
    GroomHairs h;
    if (numbers.points) {
        const size_t many = numbers.lines.n / numbers.points, off = astray(&skin, numbers.lines.p, many, numbers.points);
        if (!head && many <= FEW_LINES && (size_t)tris >= 2 * many) return grown(d, &numbers, skin, mat, (size_t)tris, (size_t)strands, luck, (float)vary, real);
        if (off * 5 > many) return jot_fmt(m, "%zu of %zu lines begin nowhere near the mesh they are to grow on: their first points are their roots, in its metres, Z up", off, many);
        h = drawn_hairs(m, &numbers, &skin, d->threads);
    } else h = groom_fleece(m, &numbers, &(GroomFleeceWith){.strands = (size_t)strands, .seed = luck, .vary = (float)vary, .color = v3(0.23f, 0.16f, 0.10f), .threads = d->threads, .head = head, .tris = (size_t)tris, .real = real});
    if (!h.wide.n) return "nothing grows on it: length is 0 at every point";
    // Each strip takes the hairs it can and has them drawn on it one by one. Strips bent along the locks of long hair (grow.c) are paper, with the skin bare between.
    // Hair of a head, and hairs that somebody drew, have the skin between them that they have.
    GroomGround ground;
    const GroomGround *wool = NULL;
    if (!head && !numbers.points) {
        // It ends well inside the coat, or its rim is a row of dark dashes on the skin.
        Floats much = {0}, high = {0};
        for (size_t v = 0; v < numbers.at.n; v++) PUSH(m, high, withinf(0.02f * AT(numbers.length, v), 1.5e-4f, 1.2e-3f));
        for (size_t v = 0; v < numbers.at.n; v++) PUSH(m, much, AT(numbers.length, v) > 0.f ? (numbers.fade.n && AT(numbers.fade, v) < 0.5f ? 0.f : withinf(numbers.density.n ? AT(numbers.density, v) : 1.f, 0.f, 1.f)) : 0.f);
        if (ground_of(d, &skin, &much, &high, (size_t)tris / 16, &ground)) wool = &ground;
    }
    if ((why = wefted(d, &h, &skin, wool, (size_t)tris, luck, head || (!numbers.points && is_long(&numbers)), !head && !numbers.points, numbers.points, numbers.points || numbers.wide.n))) return why;
    if (h.got > 0.f) door_note(d, "wrong", jot_fmt(m, "lock=%.3f is narrower than tris=%.0f can follow in long hair, so its locks are %.3f wide: tris=%.0f for it, or lock=%.2f", (double)h.said, tris, (double)h.got, ceil(tris * pow((double)(h.got / h.said), 2.) / 1000.) * 1000., ceil((double)h.got * 100.) / 100.));
    if (h.bare > 0.12f) door_note(d, "wrong", jot_fmt(m, "skin shows between the hairs on %.0f %% of it, most about (%.3f, %.3f, %.3f): strands=%.0f hides it, or a larger wide=", (double)h.bare * 100., (double)h.where.c[0], (double)h.where.c[1], (double)h.where.c[2], ceil((double)h.wants / 10000.) * 10000.));
    GroomBunch b;
    bunched(m, &h, head, &b);
    door_sunken(d, &in->mesh, &(GroomOver){.at = b.at.p, .counts = b.counts.p, .wide = b.wide.p, .color = b.color.p, .many = b.counts.n});
    if (real) {
        if ((why = own_hairs(d, b, h.wide.n, mat))) return why;
    }
    jot_set(m, d->say, "strands", jot_whole(m, (int64_t)h.wide.n));
    if (ends.in.n) { door_give(d, "edge_in", ends.in.p, ends.in.n, 1, 1, 'f', 4); door_give(d, "edge_over", ends.over.p, ends.over.n, 1, 1, 'f', 4); door_give(d, "edge_like", ends.like.p, ends.like.n, 1, 1, 'u', 4); }
    const char *off = stand(m, &h);
    if (off) jot_set(m, d->say, "stand", jot_words(m, jot_t(off)));
    return NULL;
}
