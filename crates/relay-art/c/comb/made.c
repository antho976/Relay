// See made.h.
#include "make/in.h"
#include "comb/made.h"
#include "human/map.h"

static const char *const PICTURE[COMB_PICTURES] = {"hair", "blades", "feathers", "slices"};
static CombSort sort_of(Text t) { for (int i = 0; i < COMB_SORTS; i++) if (recipe_is(t, comb_sorts[i])) return (CombSort)i; return COMB_HAIR; }
static float or_(RRealOpt o, float usual) { return o.is ? (float)o.v : usual; }
static CombLines lines_of(Mem *m, const RD3sList *l) {
    CombLines o = {0};
    for (size_t i = 0; i < l->n; i++) {
        V3s one = {0};
        const D3s *p = &l->p[i];
        for (size_t k = 0; k < p->n; k++) PUSH(m, one, v3((float)p->p[k].c[0], (float)p->p[k].c[1], (float)p->p[k].c[2]));
        PUSH(m, o, one);
    }
    return o;
}
CombAsk comb_asked(Mem *m, const RCombed *c, uint8_t level) {
    CombAsk a = comb_usual(sort_of(c->kind));
    if (c->length.is) {
        // Twice as long is not twice as thick, nor half as many: a mammoth's lock is wider than a mouse's, by less than it is longer.
        float by = (float)c->length.v / a.length;
        a.length = (float)c->length.v;
        a.lock *= powf(by, 0.8f);
        a.wide *= powf(by, a.sort == COMB_FEATHER ? 1.f : 0.4f);
        a.density /= by;
        a.turns /= powf(by, 0.8f);
        a.curl *= powf(by, 0.8f);
    }
    if (c->how.is) for (int i = 0; i < COMB_HOWS; i++) if (recipe_is(c->how.v, comb_hows[i])) a.how = (CombHow)i;
    a.density = or_(c->density, a.density);
    a.n = c->n.is ? c->n.v : 0;
    if (c->lock.is) a.wide *= a.sort == COMB_FEATHER ? (float)c->lock.v / a.lock : 1.f;
    a.wide = or_(c->wide, a.wide);
    a.lock = or_(c->lock, a.lock);
    a.lift = or_(c->lift, a.lift);
    a.fall = or_(c->fall, a.fall);
    a.stiff = or_(c->stiff, a.stiff);
    a.uneven = or_(c->uneven, a.uneven);
    a.wave = or_(c->wave, a.wave);
    a.curl = or_(c->curl, a.curl);
    a.turns = or_(c->turns, a.turns);
    a.frizz = or_(c->frizz, a.frizz);
    a.clump = or_(c->clump, a.clump);
    a.wet = or_(c->wet, a.wet);
    a.cover = or_(c->cover, a.cover);
    a.reach = or_(c->reach, 0.f);
    a.thick = or_(c->thick, 0.f);
    a.on = c->side.is == R_SIDE_WAY ? COMB_FACING : c->side.is == R_SIDE_SIDES ? COMB_SIDES : COMB_ALL;
    if (a.on == COMB_FACING) a.side = c->side.way;
    if (c->way.is) { a.has_way = true; a.way = v3((float)c->way.v.c[0], (float)c->way.v.c[1], (float)c->way.v.c[2]); }
    a.lines = lines_of(m, &c->lines);
    a.parts = lines_of(m, &c->parts);
    a.into = lines_of(m, &c->into);
    for (size_t i = 0; i < c->swirls.n; i++) {
        const RCombSwirl *w = &c->swirls.p[i];
        PUSH(m, a.swirls, (CombSwirl){v3((float)w->at.c[0], (float)w->at.c[1], (float)w->at.c[2]), (float)w->turn, w->reach.is ? (float)w->reach.v : a.length * 3.f});
    }
    a.plait = c->plait;
    for (size_t i = 0; i < c->tied.n; i++) PUSH(m, a.tied, (float)c->tied.p[i]);
    a.tris = c->tris.is ? c->tris.v : a.how == COMB_STRANDS ? 40000 : 24000;
    a.seed = c->seed;
    a.level = level;
    return a;
}
RCombLook comb_look(const RCombed *c, D3 color, const D3 *root, const D3 *tip) {
    Mem own;
    mem_open(&own);
    CombAsk a = comb_asked(&own, c, 0);
    CombPicture of = comb_picture(a.sort, a.how);
    if (a.into.n) of = COMB_OF_HAIR;
    // A curl too close for a strip to follow is on its picture; a wave is on both.
    const float close = comb_tight(&a) ? withinf(0.35f + a.curl / mostf(a.lock, 1e-6f), 0.f, 1.f) : 0.f;
    RCombLook l = {.of = recipe_words(PICTURE[of]), .color = color, .root = root ? *root : dmul(color, of == COMB_OF_SLICES ? 0.35 : 0.5), .tip = tip ? *tip : dmul(color, 1.25),
        .curl = (double)mostf(close, a.wave * 0.4f), .clump = (double)a.clump, .wet = (double)a.wet, .blunt = a.sort == COMB_BRISTLE ? 1. : 0., .seed = c->seed,
        .hair = of == COMB_OF_HAIR && (a.sort == COMB_HAIR || a.sort == COMB_FUR) && a.how == COMB_STRIPS};
    mem_close(&own);
    return l;
}
static V3 thin3(D3 c) { return v3((float)c.c[0], (float)c.c[1], (float)c.c[2]); }
CombDraw comb_drawn(const RCombLook *l) {
    CombDraw d = {.color = thin3(l->color), .root = thin3(l->root), .tip = thin3(l->tip), .seed = l->seed, .curl = (float)l->curl, .clump = (float)l->clump, .wet = (float)l->wet, .blunt = (float)l->blunt};
    for (int i = 0; i < COMB_PICTURES; i++) if (recipe_is(l->of, PICTURE[i])) d.of = (CombPicture)i;
    return d;
}

// ---- made
static Why mesh_of_shape(MakeNeeds *n, Mem *m, const RShape *s, const Makers *by, size_t most_, Mesh *out) {
    Shape shape = make_shape(m, s, &n->kit);
    return model_thinned(m, &shape, by, most_, out);
}
/// What is said by place, at the ground's points: one after another, in the order of the ground's own lists.
static Why by_place(MakeNeeds *n, Mem *m, const RCombed *c, const Makers *by, CombAsk *a, CombGround *g) {
    const RFieldMay say[5] = {c->by, c->length_by, c->lift_by, c->curl_by, c->mix_by};
    Floats *const to[5] = {&g->grows, &g->length, &g->lift, &g->curl, &g->mix};
    float *const whole_[5] = {NULL, &a->length, &a->lift, &a->curl, NULL};
    FILL(g->mix, (float)c->mix);
    LIST(const struct Field *, Asked);
    Asked asked = {0};
    for (int k = 0; k < 5; k++) if (say[k]) PUSH(m, asked, NEW(m, Field, stuff_field(m, say[k], &n->kit)));
    if (!asked.n) return NULL;
    if (!by->sculpt || !by->sculpt->numbers) return "nothing here works out a field to comb by";
    Net net = {.p = g->at, .tris = g->tris};
    size_t cap = 0;
    Floats *got = mem_grow(m, NULL, &cap, asked.n, sizeof *got);
    Why why = by->sculpt->numbers(by->sculpt->of, m, &net, g->up, asked.p, asked.n, g->cell, by->threads, got);
    if (why) return why;
    for (int k = 0, i = 0; k < 5; k++) {
        if (!say[k]) continue;
        // One field after another, or each its own list: as long as there are points.
        const Floats *v = &got[i++];
        float most_ = 0.f;
        for (size_t p = 0; p < g->at.n; p++) {
            float x = AT(*v, p);
            x = isfinite(x) ? mostf(x, 0.f) : 0.f;
            AT(*to[k], p) = x;
            most_ = mostf(most_, x);
        }
        if (!whole_[k]) { for (size_t p = 0; p < g->at.n; p++) AT(*to[k], p) = leastf(AT(*to[k], p), 1.f); continue; }
        // The most of it is the whole, the rest are shares of that.
        *whole_[k] = most_;
        if (k == 1 && !(most_ > 0.f)) return "comb() `length` is 0 all over the surface";
        for (size_t p = 0; p < g->at.n; p++) AT(*to[k], p) = most_ > 0.f ? AT(*to[k], p) / most_ : 0.f;
    }
    if (c->mix_by && a->how == COMB_SHELLS) {
        // A pattern on a pile is as sharp as it is told, however far apart the points are: where it ends is looked for on every edge it crosses.
        CombEdges edges = comb_borders(m, g);
        const Field field = stuff_field(m, c->mix_by, &n->kit);
        const Field *const one = &field;
        const size_t had = g->at.n;
        for (float step = 0.25f; edges.n && step > 0.01f; step *= 0.5f) {
            Net more = {.p = {0}, .tris = g->tris};
            V3s up = {0};
            for (size_t p = 0; p < had; p++) { PUSH(m, more.p, AT(g->at, p)); PUSH(m, up, AT(g->up, p)); }
            for (size_t e = 0; e < edges.n; e++) { const CombEdge *x = &AT(edges, e); PUSH(m, more.p, lerp(AT(g->at, x->a), AT(g->at, x->b), x->t)); PUSH(m, up, unit(lerp(AT(g->up, x->a), AT(g->up, x->b), x->t))); }
            Floats v = {0};
            why = by->sculpt->numbers(by->sculpt->of, m, &more, up, &one, 1, g->cell, by->threads, &v);
            if (why) return why;
            for (size_t e = 0; e < edges.n; e++) { CombEdge *x = &AT(edges, e); x->t += (AT(v, had + e) >= 0.5f) == (AT(g->mix, x->a) >= 0.5f) ? step : -step; }
        }
        comb_bordered(m, g, edges, by->threads);
    }
    if (c->length_by) {
        // All that goes by its length goes by the most there is of it.
        RCombed sized = *c;
        sized.length = (RRealOpt){true, (double)a->length};
        CombAsk now = comb_asked(m, &sized, a->level);
        a->lock = now.lock; a->wide = now.wide; a->density = now.density; a->turns = now.turns;
        if (!c->curl_by) a->curl = now.curl;
        // Where it is no hair at all none grows.
        for (size_t p = 0; p < g->at.n; p++) if (AT(g->length, p) < 0.02f) AT(g->grows, p) = 0.f;
    }
    return NULL;
}
Why comb_made(struct MakeNeeds *n, Mem *m, const RCombed *c, uint8_t level, const struct Makers *by, Mesh *out, CombCost *cost) {
    CombAsk a = comb_asked(m, c, level);
    a = comb_counted(m, &a);
    CombCost own;
    Mesh on;
    Why why = mesh_of_shape(n, m, &c->on, by, 60000, &on);
    if (why) return why;
    for (int k = 0; k < 2; k++) {
        const RShapes *of = k ? &c->within : &c->cut;
        for (size_t i = 0; i < of->n; i++) {
            Mesh one;
            why = mesh_of_shape(n, m, &of->p[i], by, 20000, &one);
            if (why) return why;
            Mesh flat = mesh_triangulate(m, &one);
            if (k) PUSH(m, a.within, flat); else PUSH(m, a.cut, flat);
        }
    }
    bool close = c->by || c->length_by || c->lift_by || c->curl_by || c->mix_by || a.how != COMB_SHELLS || a.lines.n || a.parts.n || a.swirls.n;
    CombGround g;
    why = comb_ground(m, &on, &a, close, by->threads, &g);
    if (!why) why = by_place(n, m, c, by, &a, &g);
    if (why) return why;
    // What a field said is in it now too.
    a = comb_counted(m, &a);
    comb_combed(m, &a, &g, by->threads);
    return comb_grown(m, &a, &g, by->threads, out, cost ? cost : &own);
}
