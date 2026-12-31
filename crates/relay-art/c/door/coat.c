// A coat on a maker's own mesh by numbers at its points, as strips with pictures: what groom(skin=) of a recipe grows for a figure (c/groom), by itself.
// Its colours are in its pictures, for a maker's mesh has no colours of points that every viewer draws.
#include "door/door.h"
#include "file/png.h"
#include "groom/abc.h"
#include "groom/cards.h"
#include "groom/locks.h"
#include "groom/own.h"
#include "groom/strip.h"
#include "groom/swath.h"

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
/// Lines drawn far from what they grow on were written in other units or other axes: how many of `many`, each of `points`, begin so.
static size_t astray(const Mesh *skin, const V3 *line, size_t many, size_t points) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = mul(lo, -1.f);
    for (size_t i = 0; i < skin->at.n; i++) { lo = lower(lo, AT(skin->at, i)); hi = upper(hi, AT(skin->at, i)); }
    const float near = 0.1f * len(sub(hi, lo));
    size_t off = 0;
    for (size_t i = 0; i < many; i++) { const V3 p = line[i * points]; bool in = true; for (int k = 0; k < 3; k++) in &= p.c[k] >= lo.c[k] - near && p.c[k] <= hi.c[k] + near; off += !in; }
    return off;
}
/// Long hair by the locks its maker drew, over all of the mesh it is said to (groom/locks.h).
static const char *locked(Door *d, const GroomOwn *o, const Mesh *skin, const char *mat, size_t tris, size_t strands, uint32_t seed, float vary) {
    Mem *m = d->m;
    const char *why;
    const size_t many = o->lines.n / o->points, off = astray(skin, o->lines.p, many, o->points);
    if (off * 5 > many) return jot_fmt(m, "%zu of %zu locks begin nowhere near the mesh they are to grow on: their first points are their roots, in its metres, Z up", off, many);
    const bool real = jot_get(d->req, "real")->kind == JSON_TRUE;
    GroomLocked l;
    groom_locks(m, o, skin, &(GroomLocksWith){.strands = strands, .tris = tris, .seed = seed, .vary = vary, .hairs = real, .threads = d->threads}, &l);
    if (!l.many) return "every lock is a point: its first and its last one lie at the same place";
    if (real && (why = own_hairs(d, l.hairs, l.many, mat))) return why;
    door_give(d, "v", l.at.p, l.at.n, 1, 3, 'f', 4);
    door_give(d, "f", l.tris.p, l.tris.n, 1, 3, 'u', 4);
    door_give(d, "uv", l.uv.p, l.tris.n, 3, 2, 'f', 4);
    door_give(d, "n", l.n.p, l.tris.n, 3, 3, 'f', 4);
    door_give(d, "color", l.color.p, l.side, l.side, 4, 'u', 1);
    door_give(d, "normal", l.normal.p, l.side, l.side, 3, 'u', 1);
    door_give(d, "orm", l.orm.p, l.side, l.side, 3, 'u', 1);
    if (l.bare > 0.4f) door_note(d, "wrong", jot_fmt(m, "%.0f %% of the locks have no strip: tris=%zu is few for %zu of them", (double)l.bare * 100., tris, many));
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
    if (l.asks) door_note(d, "wrong", jot_fmt(m, "tris=%g are few for it: it bends in corners, or its strips do not cover it; tris=%.0f mends it", tris, ceil((double)l.asks / 1000.) * 1000.));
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
const char *door_coat(Door *d) {
    Mem *m = d->m;
    // Its numbers are at the points of the skin, or in a file of their own: lines that are the hairs themselves.
    const DoorIn *in = &d->in.p[0], *drawn = &d->in.p[d->in.n - 1];
    Mesh skin = in->mesh;
    Text t;
    const char *mat = jot_word(jot_get(d->req, "mat"), &t) && t.n ? jot_word_of(m, t) : "Fur", *why = NULL;
    const double tris = door_real(d, "tris", 40000.), strands = door_real(d, "strands", 0.), seed = door_real(d, "seed", 0.), vary = door_real(d, "vary", 0.25);
    if (!(tris >= 200. && tris <= 2e6)) return jot_fmt(m, "tris is how many triangles its strips may have, 200 to 2000000, not %g", tris);
    if (!(strands >= 0. && strands <= 2e6)) return jot_fmt(m, "strands is how many hairs it is made of, 2000000 at most, not %g", strands);
    if (!(vary >= 0. && vary <= 2.)) return jot_fmt(m, "vary is how much one hair is lighter than the next, 0 to 2 and .25 as a rule, not %g", vary);
    GroomOwn numbers;
    if (!groom_own_read(m, drawn->raw.p, drawn->raw.n, "the coat", &numbers, &why)) return why;
    if (numbers.locks) return locked(d, &numbers, &skin, mat, (size_t)tris, (size_t)strands, seed >= 0. && seed < 4e9 ? (uint32_t)seed : 0, (float)vary);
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
    if (strands > 0.) r.strands = (RU32Opt){true, (uint32_t)strands};
    r.look.vary = (float)vary;
    r.seed = seed >= 0. && seed < 4e9 ? (uint32_t)seed : 0;
    const GroomWith with = {.own = &numbers, .threads = d->threads};
    Groom *g = NULL;
    if (!groom_grow(m, &r, &f, &f, NULL, &with, &g, &why)) return why;
    Grooms all = {0};
    PUSH(m, all, g);
    const GroomCards c = groom_cards(m, all, &f, mat, 1., (Reals){0}, &(GroomCardsWith){NULL, fewer, d->threads, true});
    const GroomPiece *p = &AT(c.lods, 0);
    if (!p->tris.n) return "nothing grows on it: length is 0 at every point";
    if (jot_get(d->req, "real")->kind == JSON_TRUE) hairs(d, g, groom_bunch(m, g, d->threads));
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
