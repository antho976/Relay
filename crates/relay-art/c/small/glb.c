// Whole models made small: all of one drawn at once, wearing one sheet, with no more triangles than its class may have, packed as glTF allows. What it comes to is told.
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include "file/png.h"
#include "other/meshopt.h"
#include "probe/pack.h"
#include "small/model.h"
#include "solid/in.h"

const SlimBudget slim_BUDGETS[SLIM_CLASSES] = {{"auto", 0, 0, 0}, {"far", 500, 256, 60}, {"prop", 2500, 1024, 250}, {"hero", 8000, 2048, 700}, {"figure", 12000, 2048, 1200}};
enum { UBYTE = 5121, BYTE = 5120, USHORT = 5123, SSHORT = 5122, UINT = 5125, FLOAT = 5126, POINTS = 34962, CORNERS = 34963 };

typedef struct {
    Mem *m;
    const SlimWant *want;
    SlimClass class;
    SlimBudget may;
    SlimModels all;
    SlimSheets sheets;
    SlimReport *told;
} Work;
/// What one model is drawn of: its points, those of each sheet behind those of the one before, and the corners of it and its sparser versions, sheet by sheet.
typedef struct { size_t first, many; Ids corners[3]; } Drawn;
LIST(Drawn, Drawns);
typedef struct { SlimPoints points; SlimMorphs morphs; Drawns drawn; V3 lo, hi; size_t tris_before; Why lost; } Made;
LIST(Made, Mades);

// ---- fewer triangles
static float wide_of(const SlimPoints *p, V3 *lo, V3 *hi) {
    *lo = v3(FLT_MAX, FLT_MAX, FLT_MAX); *hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < p->n; i++) { *lo = lower(*lo, p->p[i].at); *hi = upper(*hi, p->p[i].at); }
    if (!p->n) *lo = *hi = v3(0.f, 0.f, 0.f);
    const V3 d = sub(*hi, *lo);
    return mostf(mostf(d.c[0], d.c[1]), mostf(d.c[2], 1e-6f));
}
/// What a mesh is thinned with: the points and what they wear, and which of them stand in one spot.
typedef struct { V3s at; Floats wears, weights; Flags held; Ids spot; size_t spots; float large, near; } Thinning;       // near: how far off a piece may be at first, of the whole
static uint32_t root_of(Ids up, uint32_t i) { while (AT(up, i) != i) { AT(up, i) = AT(up, AT(up, i)); i = AT(up, i); } return i; }
/// The corners sorted by how thick the piece is that they are of, a list for each thickness, and how far a list may be off before its
/// pieces are no more what they were. By how far off alone a rope goes before the plank it holds, as it is thin everywhere.
enum { THICKS = 24 };
typedef struct { Ids of[THICKS]; float may[THICKS]; int n; } Thicks;
static void by_thickness(Mem *m, const Thinning *t, const Ids *corners, Thicks *out) {
    Mem own;
    mem_open(&own);
    Ids up = {0};
    Reals room = {0}, skin = {0};
    V3s lean = {0};
    SIZED(&own, up, t->spots); SIZED(&own, room, t->spots); SIZED(&own, skin, t->spots); SIZED(&own, lean, t->spots);
    for (size_t i = 0; i < up.n; i++) up.p[i] = (uint32_t)i;
    for (size_t c = 0; c + 2 < corners->n; c += 3) {
        const uint32_t a = root_of(up, AT(t->spot, corners->p[c]));
        for (int k = 1; k < 3; k++) AT(up, root_of(up, AT(t->spot, corners->p[c + (size_t)k]))) = a;
    }
    const V3 middle = t->at.p[corners->p[0]];
    for (size_t c = 0; c + 2 < corners->n; c += 3) {
        const uint32_t a = root_of(up, AT(t->spot, corners->p[c]));
        const V3 x = sub(AT(t->at, corners->p[c]), middle), y = sub(AT(t->at, corners->p[c + 1]), middle), z = sub(AT(t->at, corners->p[c + 2]), middle), n = cross(sub(y, x), sub(z, x));
        room.p[a] += (double)dot(x, cross(y, z)) / 6.;
        skin.p[a] += (double)sqrtf(dot(n, n)) * .5;
        lean.p[a] = add(lean.p[a], n);
    }
    *out = (Thicks){.n = THICKS};
    for (int i = 0; i < THICKS; i++) out->may[i] = t->large * exp2f(-(float)i * .5f - 1.f);
    for (size_t c = 0; c + 2 < corners->n; c += 3) {
        const uint32_t a = root_of(up, AT(t->spot, corners->p[c]));
        // A round bar is twice its room to its skin thick from the middle. What is open has no room: there it is how wide it is.
        const V3 q = lean.p[a];
        const bool open = (double)sqrtf(dot(q, q)) * .5 > skin.p[a] * .02 || room.p[a] <= 0.;
        const float may = open ? .15f * sqrtf((float)skin.p[a]) : (float)(.9 * room.p[a] / most(skin.p[a], 1e-30));
        const int i = (int)withinf(ceilf(-2.f * (log2f(mostf(may, 1e-12f) / t->large) + 1.f)), 0.f, (float)(THICKS - 1));
        for (int k = 0; k < 3; k++) PUSH(m, out->of[i], corners->p[c + (size_t)k]);
    }
    mem_close(&own);
}
/// As few triangles as `tris` or fewer with every piece still there, as evenly off as it goes; false where that cannot be had.
/// `most`: as many it may be before a piece is let go further off than it should.
static bool pieces_kept(Mem *m, const Thinning *t, const Thicks *by, size_t least, size_t most, Ids *out) {
    static const float LOOSER[] = {1.f, 1.f, 1.4f, 2.f, 2.8f, 4.f, 6.f};
    Mem own;
    mem_open(&own);
    Floats weights = {0};
    SIZED(&own, weights, t->weights.n);
    bool good = false;
    for (int l = 0; l < 7 && !good; l++) {
        const size_t tris = l ? most : least;
        Ids got[THICKS] = {0};
        float was[THICKS];
        for (int i = 0; i < THICKS; i++) was[i] = -1.f;
        float lo = log2f(t->large) - 20.f, hi = log2f(t->large);
        for (int step = 0; step < 10; step++) {
            const float off = step ? exp2f((lo + hi) * .5f) : FLT_MAX;
            size_t all = 0;
            for (int i = 0; i < THICKS; i++) if (by->of[i].n) {
                const float own_ = leastf(by->may[i], t->near * t->large), may = leastf(off, own_ * LOOSER[l]);
                // How a face leans counts by how thick its piece is, or no thin round thing would lose a side.
                const float less = 120.f * own_ / t->large;
                if (may == was[i]) { all += got[i].n / 3; continue; }
                for (size_t k = 0; k < weights.n; k++) weights.p[k] = t->weights.p[k] * less;
                got[i] = thin_checked(&own, by->of[i], t->at, t->wears, weights, t->held, 0, may, THIN_PERMISSIVE | THIN_ABSOLUTE);
                was[i] = may;
                all += got[i].n / 3;
            }
            if (all <= tris) { good = true; out->n = 0; for (int i = 0; i < THICKS; i++) for (size_t c = 0; c < got[i].n; c++) PUSH(m, *out, got[i].p[c]); if (step) hi = (lo + hi) * .5f; if (all * 20 >= tris * 19) break; }
            else { if (!step) break; lo = (lo + hi) * .5f; }
        }
    }
    mem_close(&own);
    return good;
}
static Ids thinned(Mem *m, const SlimModel *t, const SlimPoints *points, const Ids *corners, size_t tris, size_t most) {
    Ids out = {0};
    if (corners->n <= tris * 3) { SIZED(m, out, corners->n); copy(out.p, corners->p, corners->n * sizeof *out.p); return out; }
    Mem own;
    mem_open(&own);
    V3s at = {0}, posed[4];
    Floats wears = {0}, weights = {0};
    Flags held = {0};
    V3 lo, hi;
    const float large = wide_of(points, &lo, &hi);
    SIZED(&own, at, points->n);
    for (size_t i = 0; i < at.n; i++) at.p[i] = points->p[i].at;
    // What bends is thinned by how it stands at some moments as well, so that a knee keeps what it needs.
    int poses = 0;
    SlimModel as = *t;
    as.points = *points;
    for (size_t i = 0; t->joints.n && i < t->clips.n && poses < 4; i += t->clips.n / 4 + 1) { const SlimClip *c = &t->clips.p[i]; posed[poses] = slim_posed(&own, &as, c, c->from + (c->to - c->from) * (.3f + .15f * (float)poses)); poses++; }
    static const float WAY = .35f, UV = .6f, SHADE = .1f;
    for (int k = 0; k < 3; k++) PUSH(&own, weights, WAY);
    for (int k = 0; k < 2; k++) PUSH(&own, weights, UV);
    PUSH(&own, weights, SHADE);
    for (int k = 0; k < poses * 3; k++) PUSH(&own, weights, .7f / sqrtf((float)poses));
    SIZED(&own, wears, at.n * weights.n);
    for (size_t i = 0; i < at.n; i++) {
        float *w = SPAN(wears, i * weights.n, weights.n);
        const SlimPoint *p = &points->p[i];
        for (int k = 0; k < 3; k++) w[k] = p->way.c[k];
        w[3] = p->uv.c[0]; w[4] = p->uv.c[1]; w[5] = t->ours ? 0.f : (float)p->color[1] / 255.f;
        for (int q = 0; q < poses; q++) for (int k = 0; k < 3; k++) w[6 + q * 3 + k] = posed[q].p[i].c[k] / large;
    }
    // Where pictures are cut or two sheets meet, the seam stays.
    Words spots;
    Ids first = {0}, spot = {0};
    Flags cut = {0};
    words_open(&spots, &own, 3, at.n);
    SIZED(&own, held, at.n);
    for (size_t i = 0; i < at.n; i++) {
        uint32_t w[3];
        const V3 q = add(at.p[i], v3(0.f, 0.f, 0.f));
        memcpy(w, &q, sizeof w);
        const uint32_t k = words_place(&spots, w);
        if (k == first.n) { PUSH(&own, first, (uint32_t)i); PUSH(&own, cut, 0); }
        const SlimPoint *a = &points->p[first.p[k]], *b = &points->p[i];
        if (a->uv.c[0] != b->uv.c[0] || a->uv.c[1] != b->uv.c[1] || a->mat != b->mat) cut.p[k] = 1;
        PUSH(&own, spot, k);
    }
    for (size_t i = 0; i < at.n; i++) held.p[i] = cut.p[spot.p[i]] ? THIN_PROTECT : 0;
    // On a figure all look at the face: what is well on a crate is a broken nose there.
    const Thinning all = {at, wears, weights, held, spot, first.n, large, t->joints.n ? .0012f : .004f};
    Thicks by;
    by_thickness(&own, &all, corners, &by);
    size_t kinds = 0;
    for (int i = 0; i < THICKS; i++) kinds += by.of[i].n > 0;
    const bool kept = kinds > 1 && pieces_kept(m, &all, &by, tris, most, &out);
    if (!kept) out = thin_checked(m, *corners, at, wears, weights, held, tris * 3, FLT_MAX, THIN_PERMISSIVE);
    // Where the seams alone are more than that, they go too.
    if (!kept && out.n > tris * 3 + tris) { FILL(held, 0); out = thin_checked(m, *corners, at, wears, weights, held, tris * 3, FLT_MAX, THIN_PERMISSIVE); }
    // No triangle of two sheets.
    size_t to = 0;
    for (size_t f = 0; f + 2 < out.n; f += 3) {
        const uint32_t *c = out.p + f;
        if (points->p[c[0]].mat != points->p[c[1]].mat || points->p[c[0]].mat != points->p[c[2]].mat) continue;
        const uint32_t v[3] = {c[0], c[1], c[2]};
        memcpy(out.p + to, v, sizeof v);
        to += 3;
    }
    out.n = to;
    mem_close(&own);
    return out;
}

/// Places as whole numbers from one corner of its box: what brings them back stands in its node, or with its bones.
typedef struct { V3 from; float by; } Even;
static Even evened(V3 lo, V3 hi, int bits) { const V3 d = sub(hi, lo); const float large = mostf(mostf(d.c[0], d.c[1]), mostf(d.c[2], 1e-6f)); return (Even){lo, large / (float)((1 << bits) - 1)}; }
static int fine_of(const Work *w) { return w->class == SLIM_FAR ? 12 : 14; }

// ---- each model as it is drawn
static size_t sheet_at(const Work *w, const SlimWheres *l, size_t model, uint32_t mat) { size_t at = mat; for (size_t i = 0; i < model; i++) at += w->all.p[i].mats.n; return AT(*l, at); }
static void dressed(Work *w, size_t i, const SlimWheres *sheet, const SlimWheres *cell) {
    SlimModel *t = &AT(w->all, i);
    for (size_t v = 0; v < t->points.n; v++) {
        SlimPoint *p = &t->points.p[v];
        const size_t s = sheet_at(w, sheet, i, p->mat);
        if (s == SIZE_MAX) continue;
        p->uv = slim_put_on(&AT(w->sheets, s), &AT(AT(w->sheets, s).cells, sheet_at(w, cell, i, p->mat)), p->uv);
        // Our own files say in a point's colour how worn and how dirty it is there, for a game's material to use. A plain reader would take it for a colour.
        if (t->ours) memset(p->color, 255, sizeof p->color);
        if (!w->sheets.p[s].has[SLIM_WAYS]) { p->tan = v3(0.f, 0.f, 0.f); p->hand = 1.f; }
        p->mat = (uint32_t)s;
        w->sheets.p[s].tinted |= p->color[0] != 255 || p->color[1] != 255 || p->color[2] != 255 || p->color[3] != 255;
    }
}
/// How much of a model is not there any more, and where most of it was.
static double lost_of(const SlimPoints *points, const Ids *was, const Ids *is, V3 *at) {
    Mem own;
    mem_open(&own);
    V3s all = {0};
    Tris t[2] = {{0}, {0}};
    SIZED(&own, all, points->n);
    for (size_t i = 0; i < all.n; i++) all.p[i] = points->p[i].at;
    for (int k = 0; k < 2; k++) { const Ids *of = k ? is : was; for (size_t c = 0; c + 2 < of->n; c += 3) PUSH(&own, t[k], ((Tri){{of->p[c], of->p[c + 1], of->p[c + 2]}})); }
    const Mesh x = mesh_of_tris(&own, all, t[0]), y = mesh_of_tris(&own, all, t[1]);
    const double lost = solid_bare(&x, &y, at);
    mem_close(&own);
    return lost;
}
/// One that lost its shape says so, and with how many triangles it would not have.
static Why lost_told(const Work *w, const SlimModel *t, const SlimPoints *points, const Ids *corners, const Ids *is) {
    enum { TIMES = 5 };
    V3 at = {{0.f, 0.f, 0.f}}, there = at;
    const size_t many = is->n / 3;
    const double lost = corners->n > is->n ? lost_of(points, corners, is, &at) : 0.;
    if (lost < .06) return NULL;
    size_t good = 0, tris = many;
    for (int k = 0; k < TIMES && !good; k++) {
        Mem own;
        mem_open(&own);
        tris *= 2;
        if (tris * 3 >= corners->n) good = corners->n / 3;
        else { const Ids more = thinned(&own, t, points, corners, tris, tris); if (lost_of(points, corners, &more, &there) < .04) good = tris; }
        mem_close(&own);
    }
    return solid_why(w->m, "%s has lost its shape at %zu triangles: %.0f%% of it is hardly there, most at (%.3g, %.3g, %.3g). %s%zu%s", t->name, many, lost * 100., (double)at.c[0], (double)at.c[1], (double)at.c[2],
        good ? "Fix: tris=" : "Fix: more than tris=", good ? good : tris, good ? " keeps it, with more kb" : ", or leave out by hand what is not seen");
}
static Made made_of(Work *w, size_t i) {
    Mem *m = w->m;
    const SlimModel *t = &AT(w->all, i);
    Made o = {.points = {0}, .tris_before = t->corners.n / 3};
    SlimPoints points = {0};
    Ids corners = {0};
    SlimMorphs morphs = {0};
    SIZED(m, points, t->points.n);
    copy(points.p, t->points.p, points.n * sizeof *points.p);
    SIZED(m, corners, t->corners.n);
    copy(corners.p, t->corners.p, corners.n * sizeof *corners.p);
    SIZED(m, morphs, t->morphs.n);
    copy(morphs.p, t->morphs.p, morphs.n * sizeof *morphs.p);
    // Onto the places there are in the file, so that what falls together there is gone before anything is counted.
    if (!w->want->plain) {
        wide_of(&points, &o.lo, &o.hi);
        const Even e = evened(o.lo, o.hi, fine_of(w));
        for (size_t v = 0; v < points.n; v++) for (int k = 0; k < 3; k++) points.p[v].at.c[k] = e.from.c[k] + e.by * roundf((points.p[v].at.c[k] - e.from.c[k]) / e.by);
    }
    size_t kept = 0;
    for (size_t f = 0; f + 2 < corners.n; f += 3) {
        const uint32_t c[3] = {corners.p[f], corners.p[f + 1], corners.p[f + 2]};
        const V3 *a = &points.p[c[0]].at, *b = &points.p[c[1]].at, *d = &points.p[c[2]].at;
        if (!memcmp(a, b, sizeof *a) || !memcmp(b, d, sizeof *a) || !memcmp(a, d, sizeof *a)) continue;
        memcpy(corners.p + kept, c, sizeof c);
        kept += 3;
    }
    corners.n = kept;
    slim_met(m, &points, &corners, &morphs);
    if (corners.n > w->may.tris * 3 && slim_corded(m, &points, &corners)) slim_met(m, &points, &corners, &morphs);
    const size_t most_ = w->want->tris ? w->may.tris : w->may.tris * 8 / 5;
    // A figure that is within that already was thinned by who knew what of it is a face.
    Ids lod[3] = {thinned(m, t, &points, &corners, t->joints.n && corners.n <= most_ * 3 ? most_ : w->may.tris, most_)};
    o.lost = lost_told(w, t, &points, &corners, &lod[0]);
    const size_t left = lod[0].n / 3;
    lod[1] = left > 300 ? thinned(m, t, &points, &lod[0], left * 2 / 5, left * 2 / 5) : (Ids){0};
    lod[2] = lod[1].n / 3 > 300 ? thinned(m, t, &points, &lod[1], left * 3 / 25, left * 3 / 25) : (Ids){0};
    // One that is hardly any sparser is none.
    if (lod[1].n * 4 > lod[0].n * 3) lod[1].n = lod[2].n = 0;
    if (lod[2].n * 4 > lod[1].n * 3) lod[2].n = 0;
    Ids to = {0};
    SIZED(m, to, points.n);
    FILL(to, UINT32_MAX);
    for (size_t s = 0; s < w->sheets.n; s++) {
        Drawn d = {.first = o.points.n};
        for (int l = 0; l < 3; l++) {
            for (size_t f = 0; f + 2 < lod[l].n; f += 3) if (AT(points, lod[l].p[f]).mat == s) for (size_t k = 0; k < 3; k++) PUSH(m, d.corners[l], lod[l].p[f + k]);
            slim_order(&d.corners[l], points.n);
            for (size_t k = 0; k < d.corners[l].n; k++) {
                uint32_t *q = &AT(to, d.corners[l].p[k]);
                if (*q == UINT32_MAX) { *q = (uint32_t)o.points.n; PUSH(m, o.points, points.p[d.corners[l].p[k]]); }
                d.corners[l].p[k] = *q - (uint32_t)d.first;
            }
        }
        d.many = o.points.n - d.first;
        PUSH(m, o.drawn, d);
    }
    for (size_t k = 0; k < morphs.n; k++) {
        SlimMorph s = {.name = morphs.p[k].name, .is = morphs.p[k].is};
        for (size_t v = 0; v < morphs.p[k].at.n; v++) { const uint32_t q = AT(to, morphs.p[k].at.p[v]); if (q != UINT32_MAX) { PUSH(m, s.at, q); PUSH(m, s.by, morphs.p[k].by.p[v]); } }
        PUSH(m, o.morphs, s);
    }
    wide_of(&o.points, &o.lo, &o.hi);
    return o;
}

// ---- pictures, as good as what is left for them allows
/// How each is told: the sheet's colour in ETC1S at its full size, for an eye sees that first; directions, which that spoils, near to what they were but half as large or
/// less; how rough and metal, half as large.
typedef struct { int all, ways, orm; int color_fine, ways_fine, orm_fine; bool ways_small; } Rung;        // all, ways, orm: how often halved
static const Rung LADDER[] = {
    {0, 0, 0, 95, 80, 95, false}, {0, 0, 1, 90, 30, 90, false}, {0, 1, 1, 90, 85, 90, false}, {0, 1, 1, 80, 60, 80, false}, {0, 1, 1, 70, 35, 70, false}, {0, 1, 1, 55, 15, 60, false},
    {0, 1, 1, 40, 5, 45, false}, {0, 2, 1, 55, 75, 60, false}, {0, 2, 1, 40, 45, 45, false}, {0, 2, 2, 25, 20, 60, false}, {1, 2, 2, 70, 60, 70, false}, {1, 2, 2, 50, 30, 50, false},
    {1, 2, 2, 30, 10, 35, false}, {1, 1, 2, 30, 50, 40, true}, {2, 2, 2, 60, 60, 60, true}, {2, 2, 2, 35, 35, 35, true}, {3, 3, 3, 50, 50, 50, true}};
enum { STEPS = sizeof LADDER / sizeof *LADDER };
typedef struct { size_t sheet; SlimMap map; SlimPic full[6]; int levels; } Wears;
LIST(Wears, Wearss);
typedef struct { Bytes b; SlimPicture told; const char *mime; } Packed_;
LIST(Packed_, Packeds);
static const SlimPic *halved(Mem *m, Wears *x, int times, bool clear) {
    const SlimIs is = x->map == SLIM_BASE || x->map == SLIM_GLOW ? SLIM_COLOR : x->map == SLIM_WAYS ? SLIM_NORMAL : SLIM_DATA;
    if (times > 5) times = 5;
    while (x->levels <= times) {
        const SlimPic *last = &x->full[x->levels - 1];
        if (last->wide <= 32 || last->high <= 32) return last;
        x->full[x->levels] = slim_half(m, last, is, clear);
        x->levels++;
    }
    return &x->full[times];
}
static bool even(const SlimPic *p) { for (size_t i = 4; i < p->px.n; i++) if (p->px.p[i] != p->px.p[i - 4]) return false; return true; }
/// `more`: how often halved beyond what the rung says, to weigh it soon.
static Packed_ one_packed(Work *w, Wears *x, const Rung *s, int more) {
    static const char *const IS[SLIM_MAPS] = {"color", "normal", "orm", "ao", "glow"};
    Mem *m = w->m;
    const SlimSheet *sheet = &AT(w->sheets, x->sheet);
    const bool clear = x->map == SLIM_BASE && (sheet->clear || sheet->holes);
    const int times = s ? x->map == SLIM_WAYS ? s->ways : x->map == SLIM_BASE ? s->all : s->orm : 0;
    const SlimPic *p = halved(m, x, times + more, clear);
    Packed_ o = {.told = {.is = IS[x->map], .wide = p->wide, .high = p->high}};
    // A few pixels of plain colours need no packing, and would be other colours after it.
    if (w->want->plain || (p->wide <= 64 && p->high <= 64)) {
        const PngKind kind = clear ? PNG_RGBA : PNG_RGB;
        Bytes px = {0};
        Wrong no = {{0}};
        SIZED(m, px, (size_t)p->wide * p->high * png_channels(kind));
        for (size_t i = 0; i < (size_t)p->wide * p->high; i++) copy(px.p + i * png_channels(kind), p->px.p + i * 4, png_channels(kind));
        if (!png_write(m, &(PngAsk){.wide = p->wide, .high = p->high, .kind = (uint8_t)kind, .bits = 8, .how = PNG_SMALL}, px.p, px.n, &o.b, &no)) give_up("a sheet that is no PNG");
        o.mime = "image/png"; o.told.how = "png";
        o.told.card = (size_t)p->wide * p->high * 4 * 4 / 3;
    } else {
        const bool ways = x->map == SLIM_WAYS;
        SlimAsk ask = {.how = ways && !(s && s->ways_small) ? SLIM_UASTC : SLIM_ETC1S, .is = ways ? SLIM_NORMAL : x->map == SLIM_ORM ? SLIM_DATA : SLIM_COLOR, .clear = clear, .threads = w->want->threads,
            .fine = !s ? 90 : ways ? s->ways_fine : x->map == SLIM_ORM ? s->orm_fine : s->color_fine};
        const char *why = slim_ktx(m, p, &ask, &o.b);
        if (why) give_up(why);
        o.mime = "image/ktx2"; o.told.how = ask.how == SLIM_UASTC ? "uastc" : "etc1s";
        // What a phone makes of it: a byte a pixel, or half of one.
        o.told.card = (size_t)p->wide * p->high * (ask.how == SLIM_UASTC || clear ? 2 : 1) / 2 * 4 / 3;
    }
    o.told.bytes = o.b.n;
    return o;
}
static Packeds packed_in(Work *w, Wearss *all, size_t room) {
    Mem *m = w->m;
    Packeds best = {0};
    if (w->want->plain) { for (size_t i = 0; i < all->n; i++) PUSH(m, best, one_packed(w, &all->p[i], &LADDER[2], 0)); return best; }
    // Each rung is smaller than the one before it: the first that fits, by halves. Which that is, is weighed on pictures half as large, whose files are four times as small but
    // for what does not shrink; what two rungs have alike is packed once.
    LIST(Packed_, Kept);
    Kept had = {0};
    LIST(int, Keys);
    Keys key = {0};
    int lo = 0, hi = STEPS - 1, low = -1;
    bool soon = false;
    for (size_t i = 0; i < all->n; i++) soon |= all->p[i].full[0].wide >= 256 && all->p[i].full[0].high >= 256;
    for (int at = (lo + hi) / 2;;) {
        const Rung *s = &LADDER[at];
        const int more = soon ? 1 : 0;
        Packeds now = {0};
        double sum = 0.;
        for (size_t i = 0; i < all->n; i++) {
            Wears *x = &all->p[i];
            const int k = ((int)i * 1000000 + (x->map == SLIM_WAYS ? s->ways * 1000 + s->ways_fine + (s->ways_small ? 500 : 0) : x->map == SLIM_BASE ? s->all * 1000 + s->color_fine : s->orm * 1000 + s->orm_fine)) * 2 + more;
            size_t f = 0;
            while (f < key.n && key.p[f] != k) f++;
            if (f == key.n) { PUSH(m, had, one_packed(w, x, s, more)); PUSH(m, key, k); }
            const Packed_ *q = &had.p[f];
            PUSH(m, now, *q);
            sum += (double)q->b.n * (more && !strcmp(q->told.how, "uastc") ? 3.85 : more && !strcmp(q->told.how, "etc1s") ? 3.4 : 1.) + 160.;
        }
        const bool fits = sum <= (double)room;
        if (soon) {
            if (fits) hi = at; else lo = at + 1;
            if (lo < hi) { at = (lo + hi) / 2; continue; }
            // Now as they are, from there one way or the other.
            soon = false;
            at = hi;
            continue;
        }
        if (fits) { best = now; if (!at || at - 1 <= low) break; low = at - 1; at--; if (sum < (double)room * .8) continue; break; }
        // `low`: the last that was seen not to fit.
        low = at;
        if (best.n) break;
        if (++at == STEPS) { best = now; PUSH(m, w->told->notes, jot_fmt(m, "it does not fit: %zu KB is too little for its mesh and any pictures of use", w->told->kb)); break; }
    }
    return best;
}

// ---- the file
typedef struct { Work *w; Mem *m; Tree *doc, *views, *says; Bytes bin; size_t bare; bool packs; } File;       // bare: how long the numbers are unpacked
#define SET(f, d, key, is) jot_set((f)->m, d, key, is)
#define WHOLE(f, x) jot_whole((f)->m, (int64_t)(x))
/// As few digits as say the same to seven places.
static Tree *real(Mem *m, double x) { char t[40]; snprintf(t, sizeof t, "%.7g", x); return jot_real(m, strtod(t, NULL)); }
static Tree *reals(Mem *m, const float *p, size_t n) { Tree *l = jot_list(m); for (size_t i = 0; i < n; i++) jot_push(m, l, real(m, (double)p[i])); return l; }
static Tree *list_in(File *f, const char *key) { Tree *l = jot_there(f->doc, key); if (!l) { jot_set(f->m, f->doc, key, jot_list(f->m)); l = jot_there(f->doc, key); } return l; }
/// `count` rows of `wide` bytes. `how`: the filter they were put through.
static size_t view(File *f, const uint8_t *p, size_t count, size_t wide_, const char *mode, const char *how, unsigned target) {
    Mem *m = f->m;
    Tree *v = jot_object(m);
    while (f->bin.n % 4) PUSH(m, f->bin, 0);
    const size_t long_ = count * wide_;
    if (f->packs && mode) {
        Tree *x = jot_object(m), *all = jot_object(m);
        const size_t from = f->bin.n;
        if (!strcmp(mode, "TRIANGLES")) { Ids c = {0}; SIZED(m, c, count); for (size_t i = 0; i < count; i++) c.p[i] = wide_ == 2 ? (uint32_t)(p[i * 2] | p[i * 2 + 1] << 8) : slim_u32(p + i * 4); slim_corners(m, c.p, count, &f->bin); }
        else slim_rows(m, p, count, wide_, &f->bin);
        f->bare = (f->bare + 3) & ~(size_t)3;
        SET(f, x, "buffer", WHOLE(f, 0)); SET(f, x, "byteOffset", WHOLE(f, from)); SET(f, x, "byteLength", WHOLE(f, f->bin.n - from)); SET(f, x, "byteStride", WHOLE(f, wide_));
        SET(f, x, "mode", jot_words(m, jot_t(mode))); SET(f, x, "count", WHOLE(f, count));
        if (strcmp(how, "NONE")) SET(f, x, "filter", jot_words(m, jot_t(how)));
        SET(f, all, "EXT_meshopt_compression", x);
        SET(f, v, "buffer", WHOLE(f, 1)); SET(f, v, "byteOffset", WHOLE(f, f->bare)); SET(f, v, "byteLength", WHOLE(f, long_));
        if (target == POINTS) SET(f, v, "byteStride", WHOLE(f, wide_));
        if (target) SET(f, v, "target", WHOLE(f, target));
        SET(f, v, "extensions", all);
        f->bare += long_;
    } else {
        SET(f, v, "buffer", WHOLE(f, 0)); SET(f, v, "byteOffset", WHOLE(f, f->bin.n)); SET(f, v, "byteLength", WHOLE(f, long_));
        if (target == POINTS) SET(f, v, "byteStride", WHOLE(f, wide_));
        if (target) SET(f, v, "target", WHOLE(f, target));
        bytes_put(m, &f->bin, p, long_);
    }
    jot_push(m, f->views, v);
    return f->views->n - 1;
}
static size_t says(File *f, size_t view_, size_t from, unsigned kind, bool shares, size_t count, const char *type) {
    Mem *m = f->m;
    Tree *a = jot_object(m);
    if (view_ != SIZE_MAX) SET(f, a, "bufferView", WHOLE(f, view_));
    if (from) SET(f, a, "byteOffset", WHOLE(f, from));
    SET(f, a, "componentType", WHOLE(f, kind));
    if (shares) SET(f, a, "normalized", jot_bool(m, true));
    SET(f, a, "count", WHOLE(f, count));
    SET(f, a, "type", jot_words(m, jot_t(type)));
    jot_push(m, f->says, a);
    return f->says->n - 1;
}
static void ends(File *f, size_t at, const double *lo, const double *hi, size_t n) {
    Tree *a = f->says->p[at].is, *l = jot_list(f->m), *h = jot_list(f->m);
    for (size_t k = 0; k < n; k++) { jot_push(f->m, l, lo[k] == floor(lo[k]) && fabs(lo[k]) < 1e9 ? jot_whole(f->m, (int64_t)lo[k]) : jot_real32(f->m, (float)lo[k])); jot_push(f->m, h, hi[k] == floor(hi[k]) && fabs(hi[k]) < 1e9 ? jot_whole(f->m, (int64_t)hi[k]) : jot_real32(f->m, (float)hi[k])); }
    SET(f, a, "min", l);
    SET(f, a, "max", h);
}
static size_t places_of(File *f, const V3s *at, const Even *e) {
    Mem *m = f->m;
    Bytes b = {0};
    double lo[3] = {DBL_MAX, DBL_MAX, DBL_MAX}, hi[3] = {-DBL_MAX, -DBL_MAX, -DBL_MAX};
    const size_t wide_ = f->packs ? 8 : 12;
    SIZED(m, b, at->n * wide_);
    FILL(b, 0);
    for (size_t i = 0; i < at->n; i++) for (int k = 0; k < 3; k++) {
        const float x = at->p[i].c[k];
        double is = (double)x;
        if (f->packs) { const uint16_t q = (uint16_t)lrintf(withinf((x - e->from.c[k]) / e->by, 0.f, 65535.f)); memcpy(b.p + i * wide_ + (size_t)k * 2, &q, 2); is = q; }
        else memcpy(b.p + i * wide_ + (size_t)k * 4, &x, 4);
        lo[k] = least(lo[k], is); hi[k] = most(hi[k], is);
    }
    const size_t a = says(f, view(f, b.p, at->n, wide_, "ATTRIBUTES", "NONE", POINTS), 0, f->packs ? USHORT : FLOAT, false, at->n, "VEC3");
    if (at->n) ends(f, a, lo, hi, 3);
    return a;
}
static size_t corners_in(File *f, const Ids *c, size_t points) {
    Bytes b = {0};
    const size_t wide_ = points > 65535 ? 4 : 2;
    SIZED(f->m, b, c->n * wide_);
    for (size_t i = 0; i < c->n; i++) for (size_t k = 0; k < wide_; k++) b.p[i * wide_ + k] = (uint8_t)(c->p[i] >> 8 * k);
    return says(f, view(f, b.p, c->n, wide_, "TRIANGLES", "NONE", CORNERS), 0, wide_ == 2 ? USHORT : UINT, false, c->n, "SCALAR");
}
/// The numbers each point of a surface has; `packs`: in as few bytes as show the same.
static Tree *attributes(File *f, const SlimModel *t, const Made *o, const Drawn *d, const SlimSheet *s, const Even *e) {
    Mem *m = f->m;
    Tree *a = jot_object(m);
    const SlimPoint *p = d->many ? SPAN(o->points, d->first, d->many) : NULL;
    const size_t n = d->many;
    V3s at = {0};
    Bytes b = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, at, p[i].at);
    SET(f, a, "POSITION", WHOLE(f, places_of(f, &at, e)));
#define ROWS(size) do { SIZED(m, b, n * (size)); FILL(b, 0); } while (0)
#define FLOATS(each, ...) do { ROWS((each) * 4u); for (size_t i = 0; i < n; i++) { const float x[each] = {__VA_ARGS__}; memcpy(b.p + i * sizeof x, x, sizeof x); } } while (0)
    if (t->ways) {
        if (f->packs) { ROWS(4u); for (size_t i = 0; i < n; i++) slim_way(p[i].way, 0.f, b.p + i * 4); SET(f, a, "NORMAL", WHOLE(f, says(f, view(f, b.p, n, 4, "ATTRIBUTES", "OCTAHEDRAL", POINTS), 0, BYTE, true, n, "VEC3"))); }
        else { FLOATS(3, p[i].way.c[0], p[i].way.c[1], p[i].way.c[2]); SET(f, a, "NORMAL", WHOLE(f, says(f, view(f, b.p, n, 12, NULL, NULL, POINTS), 0, FLOAT, false, n, "VEC3"))); }
    }
    if (t->tans && t->ways && s->has[SLIM_WAYS]) {
        if (f->packs) { ROWS(4u); for (size_t i = 0; i < n; i++) slim_way(p[i].tan, p[i].hand, b.p + i * 4); SET(f, a, "TANGENT", WHOLE(f, says(f, view(f, b.p, n, 4, "ATTRIBUTES", "OCTAHEDRAL", POINTS), 0, BYTE, true, n, "VEC4"))); }
        else { FLOATS(4, p[i].tan.c[0], p[i].tan.c[1], p[i].tan.c[2], p[i].hand); SET(f, a, "TANGENT", WHOLE(f, says(f, view(f, b.p, n, 16, NULL, NULL, POINTS), 0, FLOAT, false, n, "VEC4"))); }
    }
    bool pictures = false;
    for (int k = 0; k < SLIM_MAPS; k++) pictures |= s->has[k] && k != SLIM_SHADE;
    if (pictures) {
        // Of what is laid many times beside itself a UV may be any number, so it stays one.
        if (f->packs && !s->tiles) {
            ROWS(4u);
            // To a sixteenth of what there is room for: that is a quarter of a pixel of the largest sheet, and packs far better.
            for (size_t i = 0; i < n; i++) for (size_t k = 0; k < 2; k++) { long q = lrintf(withinf(p[i].uv.c[k], 0.f, 1.f) * 4095.9375f) * 16; if (q > 65535) q = 65535; b.p[i * 4 + k * 2] = (uint8_t)q; b.p[i * 4 + k * 2 + 1] = (uint8_t)(q >> 8); }
            SET(f, a, "TEXCOORD_0", WHOLE(f, says(f, view(f, b.p, n, 4, "ATTRIBUTES", "NONE", POINTS), 0, USHORT, true, n, "VEC2")));
        } else { FLOATS(2, p[i].uv.c[0], p[i].uv.c[1]); SET(f, a, "TEXCOORD_0", WHOLE(f, says(f, view(f, b.p, n, 8, "ATTRIBUTES", "NONE", POINTS), 0, FLOAT, false, n, "VEC2"))); }
    }
    if (s->tinted) { ROWS(4u); for (size_t i = 0; i < n; i++) memcpy(b.p + i * 4, p[i].color, 4); SET(f, a, "COLOR_0", WHOLE(f, says(f, view(f, b.p, n, 4, "ATTRIBUTES", "NONE", POINTS), 0, UBYTE, true, n, "VEC4"))); }
    if (t->joints.n) {
        const size_t wide_ = t->joints.n > 256 ? 2 : 1;
        ROWS(4u * wide_);
        for (size_t i = 0; i < n; i++) for (size_t k = 0; k < 4; k++) if (p[i].weight[k] * 255.f + .5f >= 1.f) { b.p[(i * 4 + k) * wide_] = (uint8_t)p[i].joint[k]; if (wide_ == 2) b.p[(i * 4 + k) * 2 + 1] = (uint8_t)(p[i].joint[k] >> 8); }
        SET(f, a, "JOINTS_0", WHOLE(f, says(f, view(f, b.p, n, 4 * wide_, "ATTRIBUTES", "NONE", POINTS), 0, wide_ == 2 ? USHORT : UBYTE, false, n, "VEC4")));
        ROWS(4u);
        for (size_t i = 0; i < n; i++) {
            // Shares of 255 that come to 255.
            int left = 255, q[4], most_ = 0;
            for (int k = 0; k < 4; k++) { q[k] = (int)(p[i].weight[k] * 255.f + .5f); left -= q[k]; if (p[i].weight[k] > p[i].weight[most_]) most_ = k; }
            q[most_] += left;
            for (int k = 0; k < 4; k++) b.p[i * 4 + (size_t)k] = (uint8_t)slim_in(q[k], 0, 255);
        }
        SET(f, a, "WEIGHTS_0", WHOLE(f, says(f, view(f, b.p, n, 4, "ATTRIBUTES", "NONE", POINTS), 0, UBYTE, true, n, "VEC4")));
    }
    return a;
}
static Tree *targets(File *f, const Made *o, const Drawn *d, const Even *e) {
    Mem *m = f->m;
    Tree *l = jot_list(m);
    size_t none = SIZE_MAX;
    for (size_t k = 0; k < o->morphs.n; k++) {
        const SlimMorph *s = &o->morphs.p[k];
        Tree *t = jot_object(m);
        size_t at = SIZE_MAX;
        bool any = false;
        for (size_t v = 0; v < s->at.n; v++) any |= s->at.p[v] >= d->first && s->at.p[v] - d->first < d->many;
        if (!any) { if (none == SIZE_MAX) { none = says(f, SIZE_MAX, 0, f->packs ? SSHORT : FLOAT, false, d->many, "VEC3"); const double zero[3] = {0}; ends(f, none, zero, zero, 3); } at = none; }
        else {
            const size_t wide_ = f->packs ? 8 : 12;
            Bytes b = {0};
            double lo[3] = {0}, hi[3] = {0};
            SIZED(m, b, d->many * wide_);
            FILL(b, 0);
            for (size_t v = 0; v < s->at.n; v++) {
                if (s->at.p[v] < d->first || s->at.p[v] - d->first >= d->many) continue;
                uint8_t *to = SPAN(b, (s->at.p[v] - d->first) * wide_, wide_);
                for (int q = 0; q < 3; q++) {
                    const float x = s->by.p[v].c[q];
                    double is = (double)x;
                    if (f->packs) { const int16_t i = (int16_t)lrintf(withinf(x / e->by, -32767.f, 32767.f)); memcpy(to + q * 2, &i, 2); is = i; } else memcpy(to + q * 4, &x, 4);
                    lo[q] = least(lo[q], is); hi[q] = most(hi[q], is);
                }
            }
            at = says(f, view(f, b.p, d->many, wide_, "ATTRIBUTES", "NONE", POINTS), 0, f->packs ? SSHORT : FLOAT, false, d->many, "VEC3");
            ends(f, at, lo, hi, 3);
        }
        SET(f, t, "POSITION", WHOLE(f, at));
        jot_push(m, l, t);
    }
    return l;
}
static const char *bare_name(const char *n) { return !strncmp(n, "SM_", 3) || !strncmp(n, "SK_", 3) ? n + 3 : n; }
static size_t node_in(File *f, Tree *n) { Tree *l = list_in(f, "nodes"); jot_push(f->m, l, n); return l->n - 1; }
static Tree *named(File *f, const char *name) { Tree *n = jot_object(f->m); if (*name) SET(f, n, "name", jot_words(f->m, jot_t(name))); return n; }
static void brought(File *f, Tree *n, const Even *e) { if (!f->packs) return; const float by[3] = {e->by, e->by, e->by}; SET(f, n, "translation", reals(f->m, e->from.c, 3)); SET(f, n, "scale", reals(f->m, by, 3)); }

/// The clips of one model; `first`: the node of its first bone, `drawn`: of its mesh.
static void clips(File *f, const SlimModel *t, size_t first, size_t drawn) {
    static const char *const PATH[4] = {"translation", "rotation", "scale", "weights"};
    Mem *m = f->m;
    for (size_t i = 0; i < t->clips.n; i++) {
        const SlimClip *c = &t->clips.p[i];
        Tree *a = named(f, c->name), *channels = jot_list(m), *samplers = jot_list(m);
        // Its moments, once for all that have the same; all turns of it in one row of bytes, and all moves.
        struct { const float *p; size_t n, at; } had[8] = {0};
        int had_n = 0;
        for (int what = 0; what < 4; what++) {
            Bytes b = {0};
            Floats plain = {0};
            size_t rows = 0;
            const size_t wide_ = what == 1 ? f->packs ? 8 : 16 : what == 3 ? 4 : 12;
            for (size_t k = 0; k < c->tracks.n; k++) if (c->tracks.p[k].what == what) {
                const SlimTrack *q = &c->tracks.p[k];
                rows += q->values.n * 4 / (what == 1 ? 16 : wide_);
                if (what == 1 && f->packs) for (size_t r = 0; r < q->values.n; r += 4) { int16_t v[4]; slim_turn(q->values.p + r, 12, v); bytes_put(m, &b, v, sizeof v); }
                else for (size_t r = 0; r < q->values.n; r++) PUSH(m, plain, q->values.p[r]);
            }
            if (!rows) continue;
            if (plain.n) {
                if (f->packs) { Ids x = {0}; SIZED(m, x, plain.n); slim_even(plain.p, plain.n, what == 0 ? 16 : 12, x.p); bytes_put(m, &b, x.p, x.n * 4); } else bytes_put(m, &b, plain.p, plain.n * 4);
            }
            const size_t v = view(f, b.p, rows, wide_, "ATTRIBUTES", what == 1 ? "QUATERNION" : "EXPONENTIAL", 0);
            size_t from = 0;
            for (size_t k = 0; k < c->tracks.n; k++) if (c->tracks.p[k].what == what) {
                const SlimTrack *q = &c->tracks.p[k];
                const size_t count = q->values.n * 4 / (what == 1 ? 16 : wide_);
                int time = 0;
                while (time < had_n && (had[time].p != q->times.p || had[time].n != q->times.n)) time++;
                size_t input;
                if (time < had_n) input = had[time].at;
                else {
                    input = says(f, view(f, (const uint8_t *)q->times.p, q->times.n, 4, NULL, NULL, 0), 0, FLOAT, false, q->times.n, "SCALAR");
                    const double lo = (double)q->times.p[0], hi = (double)q->times.p[q->times.n - 1];
                    ends(f, input, &lo, &hi, 1);
                    if (had_n < 8) { had[had_n].p = q->times.p; had[had_n].n = q->times.n; had[had_n++].at = input; }
                }
                const size_t output = says(f, v, from, what == 1 && f->packs ? SSHORT : FLOAT, what == 1 && f->packs, count, what == 1 ? "VEC4" : what == 3 ? "SCALAR" : "VEC3");
                Tree *s = jot_object(m), *h = jot_object(m), *to = jot_object(m);
                SET(f, s, "input", WHOLE(f, input)); SET(f, s, "output", WHOLE(f, output));
                SET(f, h, "sampler", WHOLE(f, samplers->n));
                SET(f, to, "node", WHOLE(f, what == 3 ? drawn : first + q->of)); SET(f, to, "path", jot_words(m, jot_t(PATH[what])));
                SET(f, h, "target", to);
                jot_push(m, samplers, s); jot_push(m, channels, h);
                from += count * wide_;
            }
        }
        if (!channels->n) continue;
        SET(f, a, "channels", channels); SET(f, a, "samplers", samplers);
        jot_push(m, list_in(f, "animations"), a);
    }
}

/// One model: a node with its name, and under it what is drawn. `version`: 0 the whole, or the one sparser version a plain file has.
static size_t model_in(File *f, size_t which, const Made *o, int version, const float at[3], Tree *scene) {
    Mem *m = f->m;
    const SlimModel *t = &AT(f->w->all, which);
    const Even e = evened(o->lo, o->hi, fine_of(f->w));
    const bool boned = t->joints.n > 0;
    Tree *meshes = list_in(f, "meshes"), *prims[3] = {jot_list(m), jot_list(m), jot_list(m)};
    for (size_t s = 0; s < f->w->sheets.n; s++) {
        const Drawn *d = &AT(o->drawn, s);
        if (!d->many) continue;
        Tree *a = attributes(f, t, o, d, &f->w->sheets.p[s], &e), *moves = o->morphs.n ? targets(f, o, d, &e) : NULL;
        for (int l = 0; l < 3; l++) {
            const Ids *c = &d->corners[l];
            Tree *p = jot_object(m);
            if (!c->n || (!f->packs && l != version)) continue;
            SET(f, p, "attributes", jot_copy(m, a));
            SET(f, p, "indices", WHOLE(f, corners_in(f, c, d->many)));
            SET(f, p, "material", WHOLE(f, s));
            if (moves) SET(f, p, "targets", jot_copy(m, moves));
            jot_push(m, prims[l], p);
        }
    }
    size_t mesh[3] = {SIZE_MAX, SIZE_MAX, SIZE_MAX}, skin = SIZE_MAX;
    for (int l = 0; l < 3; l++) if (prims[l]->n) {
        Tree *q = named(f, l && f->packs ? jot_fmt(m, "%s_LOD%d", t->name, l) : t->name);
        SET(f, q, "primitives", prims[l]);
        if (o->morphs.n) {
            Tree *names = jot_object(m), *n = jot_list(m), *is = jot_list(m);
            for (size_t k = 0; k < o->morphs.n; k++) { jot_push(m, n, jot_words(m, jot_t(o->morphs.p[k].name))); jot_push(m, is, real(m, (double)o->morphs.p[k].is)); }
            SET(f, names, "targetNames", n); SET(f, q, "extras", names); SET(f, q, "weights", is);
        }
        mesh[l] = meshes->n;
        jot_push(m, meshes, q);
    }
    // A plain file is as this tool's others: the mesh stands in its scene by its name. A packed one has a node to put somewhere, and what brings its numbers back is below it.
    Tree *top = named(f, t->name);
    size_t top_at = SIZE_MAX, drawn = SIZE_MAX, first_bone = SIZE_MAX;
    if (!boned && !f->packs) { SET(f, top, "mesh", WHOLE(f, mesh[version])); if (at) SET(f, top, "translation", reals(m, at, 3)); jot_push(m, scene, WHOLE(f, node_in(f, top))); }
    else {
        if (at) SET(f, top, "translation", reals(m, at, 3));
        top_at = node_in(f, top);
        jot_push(m, scene, WHOLE(f, top_at));
        Tree *under = jot_list(m), *n = jot_object(m);
        if (boned) {
            first_bone = jot_get(f->doc, "nodes")->n;
            for (size_t i = 0; i < t->bones.n; i++) {
                const SlimBone *b = &t->bones.p[i];
                Tree *x = named(f, b->name), *kids = jot_list(m);
                if (fabsf(b->by[0]) + fabsf(b->by[1]) + fabsf(b->by[2]) > 0.f) SET(f, x, "translation", reals(m, b->by, 3));
                if (fabsf(b->turn[0]) + fabsf(b->turn[1]) + fabsf(b->turn[2]) > 0.f) SET(f, x, "rotation", reals(m, b->turn, 4));
                if (b->size[0] != 1.f || b->size[1] != 1.f || b->size[2] != 1.f) SET(f, x, "scale", reals(m, b->size, 3));
                for (size_t k = i + 1; k < t->bones.n; k++) if (t->bones.p[k].parent == i) jot_push(m, kids, WHOLE(f, first_bone + k));
                if (kids->n) SET(f, x, "children", kids);
                if (b->parent == UINT32_MAX) jot_push(m, f->packs ? under : scene, WHOLE(f, first_bone + i));
                (void)node_in(f, x);
            }
            Tree *s = jot_object(m), *joints = jot_list(m);
            Floats inverse = {0};
            const Xf back = {{{f->packs ? (double)e.by : 1., 0., 0., f->packs ? (double)e.from.c[0] : 0.}, {0., f->packs ? (double)e.by : 1., 0., f->packs ? (double)e.from.c[1] : 0.}, {0., 0., f->packs ? (double)e.by : 1., f->packs ? (double)e.from.c[2] : 0.}}};
            for (size_t i = 0; i < t->joints.n; i++) {
                const Xf x = xf_after(&t->joints.p[i].inverse, &back);
                jot_push(m, joints, WHOLE(f, first_bone + t->joints.p[i].bone));
                for (int k = 0; k < 4; k++) for (int r = 0; r < 4; r++) PUSH(m, inverse, r < 3 ? (float)x.m[r][k] : k == 3 ? 1.f : 0.f);
            }
            SET(f, s, "inverseBindMatrices", WHOLE(f, says(f, view(f, (const uint8_t *)inverse.p, t->joints.n, 64, "ATTRIBUTES", "NONE", 0), 0, FLOAT, false, t->joints.n, "MAT4")));
            SET(f, s, "joints", joints);
            skin = list_in(f, "skins")->n;
            jot_push(m, list_in(f, "skins"), s);
            SET(f, n, "skin", WHOLE(f, skin));
            SET(f, n, "name", jot_say(m, "%s_mesh", bare_name(t->name)));
        } else brought(f, n, &e);
        Tree *stands = jot_there(f->doc, "nodes")->p[top_at].is;
        if (f->packs) {
            SET(f, n, "mesh", WHOLE(f, mesh[version]));
            drawn = node_in(f, n);
            jot_push(m, under, WHOLE(f, drawn));
            SET(f, stands, "children", under);
        } else { SET(f, stands, "mesh", WHOLE(f, mesh[version])); SET(f, stands, "skin", WHOLE(f, skin)); drawn = top_at; }
    }
    // Sparser versions and what a game bumps into: nodes outside the scene, so that nobody draws them who does not ask for them.
    if (f->packs) {
        Tree *ids = jot_list(m), *much = jot_list(m);
        jot_push(m, much, real(m, .25));
        for (int l = 1; l < 3; l++) if (mesh[l] != SIZE_MAX) {
            Tree *n = named(f, jot_fmt(m, "%s_LOD%d", t->name, l));
            SET(f, n, "mesh", WHOLE(f, mesh[l]));
            if (boned) SET(f, n, "skin", WHOLE(f, skin)); else brought(f, n, &e);
            jot_push(m, ids, WHOLE(f, node_in(f, n)));
            jot_push(m, much, real(m, l == 1 ? .06 : .005));
        }
        if (ids->n) {
            Tree *node = jot_there(f->doc, "nodes")->p[drawn].is, *x = jot_object(m), *all = jot_object(m), *extras = jot_object(m);
            SET(f, x, "ids", ids); SET(f, all, "MSFT_lod", x); SET(f, node, "extensions", all);
            SET(f, extras, "MSFT_screencoverage", much); SET(f, node, "extras", extras);
        }
    }
    for (size_t i = 0; i < t->hulls.n && !(version && !f->packs); i++) {
        const SlimHull *h = &t->hulls.p[i];
        V3 lo = h->at.p[0], hi = lo;
        for (size_t k = 0; k < h->at.n; k++) { lo = lower(lo, h->at.p[k]); hi = upper(hi, h->at.p[k]); }
        const Even own = evened(lo, hi, 12);
        Tree *p = jot_object(m), *a = jot_object(m), *q = named(f, h->name), *l = jot_list(m), *n = named(f, h->name);
        SET(f, a, "POSITION", WHOLE(f, places_of(f, &h->at, &own)));
        SET(f, p, "attributes", a);
        SET(f, p, "indices", WHOLE(f, corners_in(f, &h->corners, h->at.n)));
        if (!f->packs) {
            // With a material and a UV, as this tool's other hulls have them: Unreal wants the one, and that one the other.
            Floats none = {0};
            for (size_t k = 0; k < h->at.n * 2; k++) PUSH(m, none, 0.f);
            SET(f, a, "TEXCOORD_0", WHOLE(f, says(f, view(f, (const uint8_t *)none.p, h->at.n, 8, "ATTRIBUTES", "NONE", POINTS), 0, FLOAT, false, h->at.n, "VEC2")));
            SET(f, p, "material", WHOLE(f, 0));
        }
        jot_push(m, l, p);
        SET(f, q, "primitives", l);
        SET(f, n, "mesh", WHOLE(f, meshes->n));
        jot_push(m, meshes, q);
        brought(f, n, &own);
        if (at && !f->packs) SET(f, n, "translation", reals(m, at, 3));
        const size_t is = node_in(f, n);
        if (!f->packs) jot_push(m, scene, WHOLE(f, is));
    }
    if (!version || f->packs) { const size_t before = f->bin.n; if (boned) clips(f, t, first_bone, drawn); f->w->told->clips += f->bin.n - before; }
    return top_at;
}

static Tree *points_at(File *f, size_t texture) { Tree *t = jot_object(f->m); SET(f, t, "index", WHOLE(f, texture)); return t; }
static void materials(File *f, const Wearss *wears, const Packeds *pics) {
    Mem *m = f->m;
    static const char *const END[SLIM_MAPS] = {"BC", "N", "ORM", "AO", "E"};
    for (size_t s = 0; s < f->w->sheets.n; s++) {
        const SlimSheet *x = &f->w->sheets.p[s];
        const char *own = f->w->sheets.n > 1 && x->tiles ? x->name : jot_fmt(m, "M_%s%s", bare_name(f->w->all.n > 1 && f->w->want->name ? f->w->want->name : f->w->all.p[0].name), x->clear ? "_Clear" : "");
        Tree *a = named(f, own), *p = jot_object(m);
        for (size_t i = 0; pics && i < wears->n; i++) {
            const Wears *q = &wears->p[i];
            const Packed_ *b = &AT(*pics, i);
            if (q->sheet != s) continue;
            Tree *v = jot_object(m), *im = jot_object(m), *t = jot_object(m);
            while (f->bin.n % 8) PUSH(m, f->bin, 0);
            SET(f, v, "buffer", WHOLE(f, 0)); SET(f, v, "byteOffset", WHOLE(f, f->bin.n)); SET(f, v, "byteLength", WHOLE(f, b->b.n));
            bytes_put(m, &f->bin, b->b.p, b->b.n);
            jot_push(m, f->views, v);
            SET(f, im, "name", jot_say(m, "T_%s_%s", !strncmp(own, "M_", 2) ? own + 2 : own, END[q->map]));
            SET(f, im, "mimeType", jot_words(m, jot_t(b->mime)));
            SET(f, im, "bufferView", WHOLE(f, f->views->n - 1));
            Tree *images = list_in(f, "images"), *textures = list_in(f, "textures");
            if (!strcmp(b->mime, "image/ktx2")) { Tree *e = jot_object(m), *k = jot_object(m); SET(f, k, "source", WHOLE(f, images->n)); SET(f, e, "KHR_texture_basisu", k); SET(f, t, "extensions", e); }
            else SET(f, t, "source", WHOLE(f, images->n));
            // Nothing of a sheet is beside itself: its edge is its end.
            if (!x->tiles) {
                if (!jot_there(f->doc, "samplers")) { Tree *l = list_in(f, "samplers"), *w = jot_object(m); SET(f, w, "magFilter", WHOLE(f, 9729)); SET(f, w, "minFilter", WHOLE(f, 9987)); SET(f, w, "wrapS", WHOLE(f, 33071)); SET(f, w, "wrapT", WHOLE(f, 33071)); jot_push(m, l, w); }
                SET(f, t, "sampler", WHOLE(f, 0));
            }
            jot_push(m, images, im);
            jot_push(m, textures, t);
            const size_t at = textures->n - 1;
            switch (q->map) {
                case SLIM_BASE: SET(f, p, "baseColorTexture", points_at(f, at)); break;
                case SLIM_WAYS: SET(f, a, "normalTexture", points_at(f, at)); break;
                case SLIM_GLOW: SET(f, a, "emissiveTexture", points_at(f, at)); break;
                default: SET(f, p, "metallicRoughnessTexture", points_at(f, at)); if (x->has[SLIM_SHADE]) SET(f, a, "occlusionTexture", points_at(f, at)); break;
            }
        }
        if (x->factor[0] != 1.f || x->factor[1] != 1.f || x->factor[2] != 1.f || x->factor[3] != 1.f) SET(f, p, "baseColorFactor", reals(m, x->factor, 4));
        if (x->factor[4] != 1.f) SET(f, p, "roughnessFactor", real(m, (double)x->factor[4]));
        if (x->factor[5] != 1.f) SET(f, p, "metallicFactor", real(m, (double)x->factor[5]));
        SET(f, a, "pbrMetallicRoughness", p);
        if (x->glow > 0.f) {
            const SlimMat *one = &AT(AT(f->w->all, x->cells.p[0].model).mats, x->cells.p[0].mat);
            const float by = mostf(x->glow, 1.f);
            float g[3];
            for (int k = 0; k < 3; k++) g[k] = (x->has[SLIM_GLOW] ? x->glow : one->glow[k]) / by;
            SET(f, a, "emissiveFactor", reals(m, g, 3));
            if (by > 1.f) { Tree *e = jot_object(m), *k = jot_object(m); SET(f, k, "emissiveStrength", real(m, (double)by)); SET(f, e, "KHR_materials_emissive_strength", k); SET(f, a, "extensions", e); }
        }
        if (x->clear) SET(f, a, "alphaMode", jot_words(m, jot_t("BLEND")));
        else if (x->holes) { SET(f, a, "alphaMode", jot_words(m, jot_t("MASK"))); if (x->cut != .5f) SET(f, a, "alphaCutoff", real(m, (double)x->cut)); }
        if (x->both) SET(f, a, "doubleSided", jot_bool(m, true));
        jot_push(m, list_in(f, "materials"), a);
    }
}
static bool named_in(const Tree *t, const char *key) {
    if (t->kind == JSON_OBJECT) for (size_t i = 0; i < t->n; i++) if (jot_alike(t->p[i].key, jot_t(key)) || named_in(t->p[i].is, key)) return true;
    if (t->kind == JSON_LIST) for (size_t i = 0; i < t->n; i++) if (named_in(t->p[i].is, key)) return true;
    return false;
}
/// `version` as model_in has it. Without `pics` it is only weighed.
static const char *file_of(Work *w, const Mades *made, const Wearss *wears, const Packeds *pics, int version, Bytes *out) {
    Mem *m = w->m;
    File f = {.w = w, .m = m, .doc = jot_object(m), .packs = !w->want->plain};
    Tree *asset = jot_object(m), *scene = jot_object(m), *nodes = jot_list(m), *scenes = jot_list(m), *buffers = jot_list(m), *b = jot_object(m);
    jot_set(m, asset, "version", jot_words(m, jot_t("2.0")));
    jot_set(m, asset, "generator", jot_words(m, jot_t("small, by relay-art")));
    SET(&f, f.doc, "asset", asset);
    SET(&f, f.doc, "scene", WHOLE(&f, 0));
    SET(&f, scene, "nodes", nodes);
    jot_push(m, scenes, scene);
    SET(&f, f.doc, "scenes", scenes);
    f.views = list_in(&f, "bufferViews");
    f.says = list_in(&f, "accessors");
    float at = 0.f;
    w->told->clips = 0;
    for (size_t i = 0; i < made->n; i++) {
        const Made *o = &made->p[i];
        const float to[3] = {at - o->lo.c[0], 0.f, 0.f};
        (void)model_in(&f, i, o, version, made->n > 1 ? to : NULL, nodes);
        at += (o->hi.c[0] - o->lo.c[0]) * 1.15f + .05f;
    }
    w->told->mesh = f.bin.n - w->told->clips;
    materials(&f, wears, pics);
    static const char *const MAY[] = {"EXT_meshopt_compression", "KHR_texture_basisu", "KHR_materials_emissive_strength", "MSFT_lod"};
    Tree *used = jot_list(m), *must = jot_list(m);
    for (int i = 0; i < 4; i++) if (named_in(f.doc, MAY[i])) { jot_push(m, used, jot_words(m, jot_t(MAY[i]))); if (i < 2) jot_push(m, must, jot_words(m, jot_t(MAY[i]))); }
    if (f.packs) { jot_push(m, used, jot_words(m, jot_t("KHR_mesh_quantization"))); jot_push(m, must, jot_words(m, jot_t("KHR_mesh_quantization"))); }
    if (used->n) SET(&f, f.doc, "extensionsUsed", used);
    if (must->n) SET(&f, f.doc, "extensionsRequired", must);
    while (f.bin.n % 4) PUSH(m, f.bin, 0);
    SET(&f, b, "byteLength", WHOLE(&f, f.bin.n));
    jot_push(m, buffers, b);
    if (f.packs) {
        // What a reader that unpacks has room for; it is in no file.
        Tree *q = jot_object(m), *e = jot_object(m), *k = jot_object(m);
        SET(&f, q, "byteLength", WHOLE(&f, (f.bare + 3) & ~(size_t)3));
        SET(&f, k, "fallback", jot_bool(m, true)); SET(&f, e, "EXT_meshopt_compression", k); SET(&f, q, "extensions", e);
        jot_push(m, buffers, q);
        w->told->card = f.bare;
    } else w->told->card = w->told->mesh + w->told->clips;
    SET(&f, f.doc, "buffers", buffers);
    out->n = 0;
    return probe_bound(m, f.doc, &f.bin, out);
}

const char *slim_glb(Mem *to, const SlimFile *of, size_t n, const SlimWant *want, Bytes *out, Bytes far[2], SlimReport *told) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    const char *why = NULL;
    SlimReport report = {0};
    Work w = {.m = m, .want = want, .told = &report};
    Bytes files[3] = {0};
    if (!n) why = "there is no model to be made small";
    for (size_t i = 0; i < n && !why; i++) {
        SlimModel t = {0};
        why = slim_model(m, of[i].name, of[i].p, of[i].n, &t);
        if (why) why = jot_fmt(m, "%s: %s", of[i].name, why);
        PUSH(m, w.all, t);
        report.before += of[i].n;
    }
    if (why) goto end;
    bool boned = false;
    for (size_t i = 0; i < n; i++) boned |= w.all.p[i].joints.n > 0;
    w.class = want->class == SLIM_AUTO ? boned ? SLIM_FIGURE : SLIM_PROP : want->class;
    w.may = slim_BUDGETS[w.class];
    if (want->tris) w.may.tris = want->tris;
    // Each more that shares a sheet needs less of its own.
    if (want->side) w.may.side = want->side;
    else for (size_t k = 1; k < n && w.may.side < 4096; k *= 4) w.may.side *= 2;
    w.may.kb = want->kb ? want->kb : (size_t)((double)w.may.kb * pow((double)n, .75));
    report.kb = w.may.kb;
    report.class = w.class;
    for (size_t i = 0; i < n; i++) if (w.all.p[i].clips.n) { V3 lo, hi; const float large = wide_of(&w.all.p[i].points, &lo, &hi); slim_fewer_keys(m, &w.all.p[i], large, w.class == SLIM_FAR ? 15.f : 30.f); }
    SlimWheres sheet = {0}, cell = {0};
    slim_sheets(m, &w.all, &(SlimLay){.side = w.may.side, .ways = w.class != SLIM_FAR, .one = w.class == SLIM_FAR}, &w.sheets, &sheet, &cell);
    for (size_t i = 0; i < n; i++) dressed(&w, i, &sheet, &cell);
    Mades made = {0};
    for (size_t i = 0; i < n; i++) {
        PUSH(m, made, made_of(&w, i));
        if (!made.p[i].points.n) { why = jot_fmt(m, "%s has no triangle that is more than a line", w.all.p[i].name); goto end; }
    }
    Wearss wears = {0};
    SlimNotes notes = {0};
    void *mine = want->tiles ? NULL : slim_tiles(m), *tiles = mine ? mine : want->tiles;
    for (size_t s = 0; s < w.sheets.n; s++) for (int k = 0; k < SLIM_MAPS; k++) {
        SlimSheet *x = &w.sheets.p[s];
        if (!x->has[k] || k == SLIM_SHADE) continue;
        Wears q = {.sheet = s, .map = (SlimMap)k, .levels = 1};
        q.full[0] = slim_baked(m, &w.all, x, (SlimMap)k, tiles, want->threads, &notes);
        // One and the same all over is a number.
        if (even(&q.full[0]) && (k == SLIM_WAYS || (k == SLIM_ORM && q.full[0].px.p[0] == 255))) {
            x->has[k] = false;
            if (k == SLIM_ORM) { x->has[SLIM_SHADE] = false; x->factor[4] = (float)q.full[0].px.p[1] / 255.f; x->factor[5] = (float)q.full[0].px.p[2] / 255.f; }
            continue;
        }
        PUSH(m, wears, q);
    }
    if (mine) slim_tiles_gone(mine);
    if ((why = file_of(&w, &made, &wears, NULL, 0, &files[0]))) goto end;
    const size_t all = w.may.kb * 1024;
    // Where the mesh leaves the pictures too little, there are fewer triangles, not more bytes than were given. Clips stay what they are.
    for (int k = 0; k < 4 && !want->plain && !want->tris && files[0].n > all * 6 / 10 && w.may.tris > 200; k++) {
        const double room = most((double)all * .55 - (double)report.clips, (double)all * .2);
        const size_t fewer = (size_t)((double)w.may.tris * room / (double)(files[0].n - report.clips));
        if (fewer >= w.may.tris) break;
        w.may.tris = fewer > 200 ? fewer : 200;
        for (size_t i = 0; i < n; i++) made.p[i] = made_of(&w, i);
        if ((why = file_of(&w, &made, &wears, NULL, 0, &files[0]))) goto end;
    }
    if (w.may.tris < slim_BUDGETS[w.class].tris && !want->tris) PUSH(m, report.notes, jot_fmt(m, "its mesh was more than %zu KB leave it, so each has %zu triangles at most: kb= gives it more", w.may.kb, w.may.tris * 8 / 5));
    const size_t mesh = files[0].n;
    const Packeds pics = packed_in(&w, &wears, all > mesh ? all - mesh : 0);
    if ((why = file_of(&w, &made, &wears, &pics, 0, &files[0]))) goto end;
    const size_t card = report.card;
    for (int l = 1; l < 3 && want->plain && far && n == 1; l++) {
        bool any = false;
        for (size_t s = 0; s < made.p[0].drawn.n; s++) any |= made.p[0].drawn.p[s].corners[l].n > 0;
        if (any && (why = file_of(&w, &made, &wears, NULL, l, &files[l]))) goto end;
    }
    report.card = card;
    for (size_t i = 0; i < pics.n; i++) { report.card += pics.p[i].told.card; PUSH(m, report.pictures, pics.p[i].told); }
    for (size_t i = 0; i < n; i++) {
        const Made *o = &made.p[i];
        SlimThing t = {.name = w.all.p[i].name, .points = o->points.n, .tris_before = o->tris_before};
        size_t corners = 0;
        for (size_t s = 0; s < o->drawn.n; s++) {
            const Drawn *d = &o->drawn.p[s];
            t.tris += d->corners[0].n / 3; t.far[0] += d->corners[1].n / 3; t.far[1] += d->corners[2].n / 3;
            t.draws += d->corners[0].n > 0;
            t.worked += slim_worked(&d->corners[0]) * (double)d->corners[0].n;
            corners += d->corners[0].n;
        }
        if (corners) t.worked /= (double)corners;
        report.draws += t.draws;
        PUSH(m, report.things, t);
        if (o->lost) PUSH(m, report.notes, o->lost);
        if (t.tris > (want->tris ? w.may.tris : w.may.tris * 8 / 5) + w.may.tris / 20) PUSH(m, report.notes, jot_fmt(m, "%s keeps %zu triangles, not %zu: its seams and holes hold them", t.name, t.tris, w.may.tris));
    }
    for (size_t i = 0; i < w.sheets.n; i++) {
        const SlimSheet *s = &w.sheets.p[i];
        if (s->tiles) PUSH(m, report.notes, jot_fmt(m, "%s is a picture laid many times over, so it is a draw of its own: a.texture() paints it once and all is one", s->name));
        else if (s->clear && w.sheets.n > 1) PUSH(m, report.notes, "what one sees through is a draw of its own, after all else");
    }
    for (size_t i = 0; i < notes.n; i++) PUSH(m, report.notes, notes.p[i]);
    report.bytes = files[0].n;
end:
    *out = files[0];
    if (far) { far[0] = files[1]; far[1] = files[2]; }
    *told = report;
    if (far) MEM_KEEP(to, &own, MEM_ROOT(*out), MEM_ROOT(far[0]), MEM_ROOT(far[1]), MEM_ROOT(*told), MEM_ROOT(why)); else MEM_KEEP(to, &own, MEM_ROOT(*out), MEM_ROOT(*told), MEM_ROOT(why));
    return why;
}
