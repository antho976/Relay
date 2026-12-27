#include "stuff/said.h"
#include "orn/in.h"
#include "stuff/gild.h"
#include "tex/vec.h"
#include <float.h>
#define NONE UINT32_MAX

struct GildPic { Drawn d; };

// ------------------------------------------------------------------ the design, as c/orn has it

static const char *word_of(Mem *m, Text t) { size_t cap = 0; char *p = mem_grow(m, NULL, &cap, t.n + 1, 1); copy(p, t.p, t.n); return p; }
Design gild_design(Mem *m, const RDesign *d) {
    Design o = {.line = d->line, .size = d->size, .wide = d->wide, .gap = d->gap, .round = d->round, .high = d->high, .seed = d->seed, .every = d->every};
    if (d->fill.is) o.fill = word_of(m, d->fill.v);
    if (d->centre.is) o.centre = word_of(m, d->centre.v);
    if (d->family.is) o.family = word_of(m, d->family.v);
    for (size_t i = 0; i < d->border.n; i++) PUSH(m, o.border, word_of(m, d->border.p[i]));
    if (d->field.is) { o.field = word_of(m, d->field.v.a); o.field_w = d->field.v.b; o.field_h = d->field.v.c; }
    if (d->spine.is) { o.spine = word_of(m, d->spine.v.a); o.spine_wide = d->spine.v.b; }
    return o;
}
/// As fine as a line needs and no finer than a pixel shows.
static float cell_of(const RDesign *d, float px) { return fleast(fmost((float)d->line / 4.f, px * 0.6f), (float)d->line); }
static const GildPic *kept(Mem *m, Drawn d) {
    size_t cap = 0;
    GildPic *p = mem_grow(m, NULL, &cap, 1, sizeof *p);
    p->d = d;
    return p;
}

float gild_at(const GildPic *g, GildIs is_, V2 p, float px) {
    const Drawn *d = &g->d;
    float t;
    switch (is_) {
        case GILD_CREST: return ink_crest(d, p);
        case GILD_OFF: return ink_off(d, p);
        case GILD_GROUND: t = fwithin(0.5f + ink_ground(d, p) / fmost(px, d->cell), 0.f, 1.f); return t * t * (3.f - 2.f * t);
        case GILD_MASK: break;
    }
    t = fwithin(0.5f - ink_off(d, p) / fmost(px, d->cell), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

const GildPic *gild_one(Mem *m, const GildDesign *of, float w, float h, bool round, float px, unsigned threads) {
    Mem own;
    mem_open(&own);
    Design d = gild_design(&own, of);
    Panel p = round ? panel_round(&own, w, h) : panel_rect(&own, w, h);
    const GildPic *out = kept(m, orn_draw(m, &d, &p, cell_of(of, px), NULL, NULL, threads));
    mem_close(&own);
    return out;
}

const GildPic *gild_strip(Mem *m, const GildDesign *of, float long_, float px, unsigned threads) {
    const float wide_ = (float)of->wide, half = (float)of->line / 2.f;
    if (!(long_ > wide_)) return NULL;
    Mem own;
    mem_open(&own);
    Design d = gild_design(&own, of);
    // The first of its borders that is no line, between two rails if there is a line too.
    bool rails = false;
    const char *kind = NULL;
    for (size_t i = 0; i < d.border.n; i++) if (is(d.border.p[i], "line")) rails = true; else if (!kind) kind = d.border.p[i];
    Strokes s = {0};
#define LINE(y) V2s line = {0}; PUSH(&own, line, v2(0.f, y)); PUSH(&own, line, v2(long_, y))
    if (rails || !kind) for (int k = 0; k < 2; k++) {
        LINE(k ? half - wide_ / 2.f : wide_ / 2.f - half);
        motif_band(&own, "line", line, false, half * 2.f, half, d.seed, &s);
    }
    if (kind) { LINE(0.f); motif_band(&own, kind, line, false, wide_ - (rails ? half * 7.f : 0.f), half, d.seed, &s); }
    float cell = fmost(cell_of(of, px), long_ / 12000.f);
    Drawn out = ink_new(m, v2(0.f, -wide_ / 2.f - half * 6.f), v2(long_, wide_ / 2.f + half * 6.f), cell, half * 8.f);
    ink_draw(&out, &s, half, half * 1.3f, threads);
    for (size_t i = 0; i < out.ground.n; i++) out.ground.p[i] = fwithin(wide_ / 2.f - fabsf(out.lo.c[1] + (float)(i / out.n[0]) * out.cell), -half * 8.f, half * 8.f);
    mem_close(&own);
    return kept(m, out);
}

// ------------------------------------------------------------------ the flat pieces of a model

typedef struct { V2 at; float area, seen; } Shown;
LIST(Shown, Showns);
/// A piece: whether it goes all the way round something; the part it belongs to and which of that's lames it is, where it `has`; edges at which
/// it goes on in another it is sewn to; of one in lames each face's middle, its area, and how much of it is seen.
typedef struct { bool ring, has; uint32_t part, leaf; Sides seams; Showns shown; } Sheet1;
LIST(Sheet1, Sheet1s);
struct GildMore { Sheet1s of; };

static const void *data_of(const Mesh *m, const char *name, uint32_t kind, size_t most) {
    const Layer *l = mesh_layer(m, name);
    if (!l || l->data.kind != kind) return NULL;
    if (data_len(&l->data) < most) give_up("a mesh with a layer shorter than itself");
    return l->data.u32.p;
}
static float area_of(const Mesh *m, size_t f) { return len(face_way(m, f)); }
static V3 point_of(const Mesh *m, size_t c) { return AT(m->at, AT(m->corners, c)); }
static float fract(float x) { return x - truncf(x); }

typedef struct { const Mesh *m; GildSheets *out; Ids twin; V3s way; uint32_t next; Mem *mem; } Flats;
/// All faces that lie in one plane with `f`, as a sheet of their own; or not one, and they go by their piece.
static void plane_of(Flats *w, size_t f, Ids *faces, Ids *todo, Ids *round) {
    const Mesh *m = w->m;
    GildSheets *out = w->out;
    const uint32_t own = w->next;
    faces->n = todo->n = round->n = 0;
    PUSH(w->mem, *faces, (uint32_t)f);
    PUSH(w->mem, *todo, (uint32_t)f);
    AT(out->id, f) = own;
    while (todo->n) {
        uint32_t g = todo->p[--todo->n];
        for (size_t k = 0; k < 3; k++) {
            uint32_t t = AT(w->twin, (size_t)g * 3 + k);
            if (t == NONE) continue;
            uint32_t o = t / 3;
            if (AT(out->id, o) == NONE && dot(AT(w->way, o), AT(w->way, f)) > 0.9999f) { AT(out->id, o) = own; PUSH(w->mem, *faces, o); PUSH(w->mem, *todo, o); }
        }
    }
    float area = -0.f;
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < faces->n; i++) {
        area += area_of(m, faces->p[i]);
        for (size_t k = 0; k < 3; k++) { V3 p = point_of(m, (size_t)faces->p[i] * 3 + k); for (int x = 0; x < 3; x++) { lo.c[x] = fleast(lo.c[x], p.c[x]); hi.c[x] = fmost(hi.c[x], p.c[x]); } }
    }
    const float long_ = len(sub(hi, lo));
    // One face of something round is no plane of its own; one with a thin bevel round it is.
    bool bends = false;
    for (size_t i = 0; i < faces->n && faces->n < 3 && !bends; i++) for (size_t k = 0; k < 3 && !bends; k++) {
        uint32_t t = AT(w->twin, (size_t)faces->p[i] * 3 + k), o = t / 3;
        if (t == NONE) continue;
        bool in = false;
        for (size_t j = 0; j < faces->n; j++) in |= faces->p[j] == o;
        bends = !in && dot(AT(w->way, o), AT(w->way, f)) > 0.8f && area_of(m, o) > area * 0.2f;
    }
    // Nor are a few faces of a light helmet that happen to lie level, with others as large bending away all round them.
    if (!bends) {
        float soft = 0.f, all = 0.f;
        for (size_t i = 0; i < faces->n; i++) for (size_t k = 0; k < 3; k++) {
            size_t g = faces->p[i];
            uint32_t t = AT(w->twin, g * 3 + k), o = t / 3;
            if (t != NONE && AT(out->id, o) == own) continue;
            float l = len(sub(point_of(m, g * 3 + (k + 1) % 3), point_of(m, g * 3 + k)));
            all += l;
            if (t != NONE && dot(AT(w->way, o), AT(w->way, g)) > 0.8f) { soft += l; PUSH(w->mem, *round, o); }
        }
        if (soft > all * 0.6f) {
            LIST(uint64_t, Longs);
            Longs in = {0};
            for (size_t i = 0; i < round->n; i++) PUSH(w->mem, in, round->p[i]);
            sort_numbers(in.p, in.n);
            float beside = -0.f;
            for (size_t i = 0; i < in.n; i++) if (!i || in.p[i] != in.p[i - 1]) beside += area_of(m, (size_t)in.p[i]);
            bends = beside > area * 0.4f;
        }
    }
    if (area < long_ * long_ * 0.02f || bends) { for (size_t i = 0; i < faces->n; i++) AT(out->id, faces->p[i]) = NONE - 1; return; }
    // Up the model is up; on what lies level, +Y is.
    V3 z = AT(w->way, f), up = fabsf(z.c[2]) > 0.999f ? v3(0.f, 1.f, 0.f) : v3(0.f, 0.f, 1.f), x = unit(cross(up, z)), y = cross(z, x);
    for (size_t i = 0; i < faces->n; i++) for (size_t k = 0; k < 3; k++) { size_t c = (size_t)faces->p[i] * 3 + k; V3 p = point_of(m, c); AT(out->at, c) = v2(dot(p, x), dot(p, y)); }
    w->next++;
}

/// By what its points know of it (a plate, a cloth); else by the plane it lies in; else as it was unrolled.
GildSheets gild_sheets(Mem *m, const Mesh *mesh, Ids piece, V2s flat, GildTwins twins, unsigned threads) {
    const size_t n = faces_of(mesh);
    if (mesh->corners.n != n * 3 || piece.n != n || flat.n != n * 3) give_up("a surface to be decorated that is not of triangles, or not laid out");
    Mem own;
    mem_open(&own);
    GildSheets out = {0};
    size_t cap = 0;
    out.more = mem_grow(m, NULL, &cap, 1, sizeof *out.more);
    Sheet1s *of = &out.more->of;
    SIZED(m, out.id, n);
    FILL(out.id, NONE);
    SIZED(m, out.at, n * 3);
    copy(out.at.p, flat.p, n * 3 * sizeof *flat.p);
    const V3 *s = data_of(mesh, ORN_STRIP, OF_V3, n * 3);
    const uint32_t *part = data_of(mesh, "part", OF_U32, n), *leaf = data_of(mesh, "leaf", OF_U32, n);
    const float *seen = data_of(mesh, "seen", OF_F32, n);
    Flags on = {0};
    SIZED(&own, on, n);
    for (size_t f = 0; f < n; f++) on.p[f] = piece.p[f] != NONE && !(s && !(s[f * 3].c[2] < 0.5f));
    uint32_t next = 0;
    if (s) {
        Table names = {0};
        for (size_t f = 0; f < n; f++) {
            if (!on.p[f] || !(s[f * 3].c[2] < -0.5f)) continue;
            bool made = false;
            uint32_t id = *table_at(&own, &names, part ? part[f] : 0, (uint32_t)to_i32(roundf(s[f * 3].c[2])), next, &made);
            if (made) { next++; PUSH(m, *of, (Sheet1){0}); }
            Sheet1 *it = &AT(*of, id);
            out.id.p[f] = id;
            if (leaf && !it->has) { it->has = true; it->part = part ? part[f] : 0; it->leaf = leaf[f]; }
            float mid[2];
            for (int k = 0; k < 2; k++) { float sum = -0.f; for (size_t c = 0; c < 3; c++) { out.at.p[f * 3 + c].c[k] = s[f * 3 + c].c[k]; sum += s[f * 3 + c].c[k]; } mid[k] = sum / 3.f; }
            if (seen) PUSH(m, it->shown, (Shown){v2(mid[0], mid[1]), area_of(mesh, f), seen[f]});
        }
    }
    const float *u = data_of(mesh, ORN_LAID[0], OF_F32, mesh->at.n), *w = data_of(mesh, ORN_LAID[1], OF_F32, mesh->at.n), *k_ = data_of(mesh, ORN_LAID[2], OF_F32, mesh->at.n);
    if (u && w && k_) {
        Table names = {0};
        for (size_t f = 0; f < n; f++) {
            if (!on.p[f] || out.id.p[f] != NONE) continue;
            uint32_t v[3];
            for (size_t c = 0; c < 3; c++) { v[c] = mesh->corners.p[f * 3 + c]; if (v[c] >= mesh->at.n) give_up("a mesh with a corner at no point"); }
            float num = roundf(k_[v[0]]);
            if (num < 1.f || roundf(k_[v[0]]) != num || roundf(k_[v[1]]) != num || roundf(k_[v[2]]) != num) continue;
            bool made = false;
            uint32_t id = *table_at(&own, &names, part ? part[f] : 0, to_u32(num), next, &made);
            if (made) { next++; PUSH(m, *of, (Sheet1){0}); }
            out.id.p[f] = id;
            for (size_t c = 0; c < 3; c++) out.at.p[f * 3 + c] = v2(u[v[c]], w[v[c]]);
            if (k_[v[0]] - num > 0.1f) AT(*of, id).ring = true;
        }
    }
    Ids twin = twins(&own, mesh, on, threads);
    if (twin.n != n * 3) give_up("the edges of a surface that are not one for each corner");
    if (s) for (size_t f = 0; f < n; f++) {
        if (!on.p[f] || !(s[f * 3].c[2] < -0.5f) || !(fabsf(fract(fabsf(s[f * 3].c[2])) - ORN_SEWN) < 0.1f)) continue;
        for (size_t k = 0; k < 3; k++) {
            uint32_t t = twin.p[f * 3 + k];
            if (t == NONE || AT(out.id, t / 3) == out.id.p[f] || out.id.p[t / 3] == NONE) continue;
            PUSH(m, AT(*of, out.id.p[f]).seams, (Side){out.at.p[f * 3 + k], out.at.p[f * 3 + (k + 1) % 3]});
        }
    }
    // The upper edge of a lame is under the one above it: a border along it would be seen as crumbs in the joint.
    if (s && leaf) for (size_t f = 0; f < n; f++) {
        if (!on.p[f] || !(s[f * 3].c[2] < -0.5f) || leaf[f] <= 1 || fract(s[f * 3].c[2]) != 0.f) continue;
        for (size_t k = 0; k < 3; k++) {
            uint32_t t = twin.p[f * 3 + k];
            if (t != NONE && AT(out.id, t / 3) == out.id.p[f]) continue;
            V2 a = out.at.p[f * 3 + k], b = out.at.p[f * 3 + (k + 1) % 3], c = out.at.p[f * 3 + (k + 2) % 3], e = sub2(b, a);
            float off = e.c[0] * (c.c[1] - a.c[1]) - e.c[1] * (c.c[0] - a.c[0]), long_ = fmost(hypotf(e.c[0], e.c[1]), 1e-9f);
            // Which way is out over that edge, upward.
            if (-e.c[0] * (off != off ? off : copysignf(1.f, off)) / long_ > 0.7f) PUSH(m, AT(*of, out.id.p[f]).seams, (Side){a, b});
        }
    }
    // Faces that lie in one plane.
    Flats p = {.m = mesh, .out = &out, .twin = twin, .next = next, .mem = &own};
    SIZED(&own, p.way, n);
    for (size_t f = 0; f < n; f++) p.way.p[f] = unit(face_way(mesh, f));
    Ids faces = {0}, todo = {0}, round = {0};
    for (size_t f = 0; f < n; f++) if (on.p[f] && out.id.p[f] == NONE) plane_of(&p, f, &faces, &todo, &round);
    // And the rest by its piece.
    for (size_t f = 0; f < n; f++) if (out.id.p[f] == NONE - 1) out.id.p[f] = p.next + piece.p[f];
    mem_close(&own);
    return out;
}

// ------------------------------------------------------------------ what is drawn on them

typedef struct { uint32_t id; Flat3s tris; float area, room, share; Rank is; } Asked;
LIST(Asked, Askeds);
typedef struct { Mem *m; const RDesign *of; const Design *d; const GildSheets *sheets; Askeds all; float cell, least; GildPics *out; } Drawing;
static const Sheet1 NOTHING;
static const Sheet1 *sheet_of(const GildSheets *s, uint32_t id) { return id < s->more->of.n ? &s->more->of.p[id] : &NOTHING; }

static void sized(void *of, size_t from, size_t to) {
    const Drawing *w = of;
    for (size_t i = from; i < to; i++) {
        Asked *a = &AT(w->all, i);
        float sum = -0.f;
        for (size_t k = 0; k < a->tris.n; k++) {
            const V2 *t = a->tris.p[k].p;
            sum += fabsf((t[1].c[0] - t[0].c[0]) * (t[2].c[1] - t[0].c[1]) - (t[2].c[0] - t[0].c[0]) * (t[1].c[1] - t[0].c[1])) / 2.f;
        }
        a->area = sum;
        if (!w->of->family.is) continue;
        Mem own;
        mem_open(&own);
        const Sheet1 *s = sheet_of(w->sheets, a->id);
        Panel p;
        if (panel_sewn(&own, a->tris, s->ring, s->seams, &p)) panel_heart(&p, &a->room);
        mem_close(&own);
    }
}
/// What would stand in its middle, where that is mostly under another plate, is left out: half a rose at the edge of a knee is none.
static bool under_another(const Showns *of, V2 at) {
    float a = 0.f, b = 0.f, best = 1e-6f;
    for (size_t i = 0; i < of->n; i++) best = fmost(best, of->p[i].seen);
    for (size_t i = 0; i < of->n; i++) {
        const Shown *x = &of->p[i];
        if (!(hypotf(x->at.c[0] - at.c[0], x->at.c[1] - at.c[1]) < 0.02f)) continue;
        a += x->area * x->seen / best;
        b += x->area;
    }
    return b > 0.f && a / b < 0.75f;
}
static void draw_some(void *of, size_t from, size_t to) {
    const Drawing *w = of;
    for (size_t i = from; i < to; i++) {
        const Asked *a = &AT(w->all, i);
        const Sheet1 *s = sheet_of(w->sheets, a->id);
        // A strip no wider than a few lines (a cloth's thickness, a bevel) has nothing on it.
        V2 lo = v2(FLT_MAX, FLT_MAX), hi = v2(-FLT_MAX, -FLT_MAX);
        for (size_t k = 0; k < a->tris.n; k++) for (int c = 0; c < 3; c++) for (int x = 0; x < 2; x++) { float v = a->tris.p[k].p[c].c[x]; lo.c[x] = fleast(lo.c[x], v); hi.c[x] = fmost(hi.c[x], v); }
        if (fleast(hi.c[0] - lo.c[0], hi.c[1] - lo.c[1]) < w->least) continue;
        Mem own;
        mem_open(&own);
        Panel p;
        Design d;
        if (panel_sewn(&own, a->tris, s->ring, s->seams, &p) && rank_of(&own, w->d, &p, a->share, a->room, a->is, &d)) {
            float deep;
            V2 at = panel_heart(&p, &deep);
            if (s->shown.n && d.centre && !d.fill && under_another(&s->shown, at)) d.centre = NULL;
            if (deep > w->least / 2.f) AT(*w->out, a->id) = kept(w->m, orn_draw(w->m, &d, &p, w->cell, NULL, NULL, 1));
        }
        mem_close(&own);
    }
}

GildPics gild_panels(Mem *m, const GildDesign *of, const Mesh *mesh, const GildSheets *sheets, Flags uses, float px, bool *any, unsigned threads) {
    const size_t n = faces_of(mesh);
    const uint32_t *mat = data_of(mesh, "mat", OF_U32, n);
    if (sheets->id.n != n || sheets->at.n != n * 3) give_up("the panels of another model");
    GildPics out = {0};
    Mem own;
    mem_open(&own);
    Design d = gild_design(&own, of);
    Drawing w = {.m = m, .of = of, .d = &d, .sheets = sheets, .cell = cell_of(of, px), .least = (float)of->line * 5.f, .out = &out};
    size_t many = 0;
    Flags in = {0};
    SIZED(&own, in, n);
    for (size_t f = 0; f < n; f++) {
        uint32_t slot = mat ? mat[f] : 0;
        in.p[f] = sheets->id.p[f] != NONE && slot < uses.n && uses.p[slot];
        if (in.p[f]) many = most_n(many, (size_t)sheets->id.p[f] + 1);
    }
    // In the order of their numbers.
    Ids where = {0};
    SIZED(&own, where, many);
    for (size_t f = 0; f < n; f++) if (in.p[f]) where.p[sheets->id.p[f]] = 1;
    for (size_t i = 0; i < many; i++) { if (!where.p[i]) continue; PUSH(&own, w.all, (Asked){.id = (uint32_t)i}); where.p[i] = (uint32_t)w.all.n; }
    for (size_t f = 0; f < n; f++) if (in.p[f]) PUSH(&own, AT(w.all, where.p[sheets->id.p[f]] - 1).tris, (Flat3){{sheets->at.p[f * 3], sheets->at.p[f * 3 + 1], sheets->at.p[f * 3 + 2]}});
    // In ranks: by how much of its stuff's greatest panel each is, and how roomy.
    share(w.all.n, 1, threads, sized, &w);
    float most_area = 1e-9f, most_room = 1e-9f;
    for (size_t i = 0; i < w.all.n; i++) { most_area = fmost(most_area, w.all.p[i].area); most_room = fmost(most_room, w.all.p[i].room); }
    // Which of its piece's lames each is.
    LIST(Ids, Groups);
    Groups pieces = {0};
    Table parts = {0};
    for (size_t i = 0; i < w.all.n; i++) {
        const Sheet1 *s = sheet_of(sheets, w.all.p[i].id);
        if (!s->has) continue;
        bool made = false;
        uint32_t k = *table_at(&own, &parts, s->part, 0, (uint32_t)pieces.n, &made);
        if (made) PUSH(&own, pieces, (Ids){0});
        PUSH(&own, AT(pieces, k), (uint32_t)i);
    }
    for (size_t k = 0; k < pieces.n; k++) {
        const Ids *l = &pieces.p[k];
        Lames lames = {0};
        for (size_t i = 0; i < l->n; i++) { const Asked *a = &AT(w.all, l->p[i]); PUSH(&own, lames, (Lame){sheet_of(sheets, a->id)->leaf, a->area}); }
        LIST(Rank, Ranks);
        Ranks which = {0};
        SIZED(&own, which, lames.n);
        rank_which(lames, which.p);
        for (size_t i = 0; i < l->n; i++) AT(w.all, l->p[i]).is = AT(which, i);
    }
    for (size_t i = 0; i < w.all.n; i++) { Asked *a = &w.all.p[i]; a->share = a->area / most_area; a->room = a->room / most_room; }
    SIZED(m, out, many);
    FILL(out, NULL);
    share(w.all.n, 1, threads, draw_some, &w);
    *any = false;
    for (size_t i = 0; i < out.n; i++) *any |= out.p[i] != NULL;
    mem_close(&own);
    return out;
}
