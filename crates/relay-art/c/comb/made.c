// See made.h.
#include <float.h>
#include "make/in.h"
#include "comb/made.h"
#include "human/map.h"
#include "groom/own.h"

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
/// Two colours a coat lies between, for each point the middle of its hair: from the one there is less light in to the other, along the way they differ most.
typedef struct { V3 low, high, root, tip; bool one; } TwoTone;
static V3 hue_at(const GroomOwn *o, size_t i) { const V3 a = o->root.n ? AT(o->root, i) : AT(o->tip, i), b = o->tip.n ? AT(o->tip, i) : a; return lerp(a, b, 0.5f); }
static float toned(const TwoTone *t, V3 c) { const V3 way = sub(t->high, t->low); const float far = dot(way, way); return t->one ? 0.f : withinf(dot(sub(c, t->low), way) / mostf(far, 1e-12f), 0.f, 1.f); }
static bool two_tones(const GroomOwn *o, TwoTone *t) {
    *t = (TwoTone){.one = true};
    if (!o->root.n && !o->tip.n) return false;
    double sum[3] = {0}, all = 0.;
    const size_t n = o->at.n;
    // Only of skin that has hair, more of the longer.
    for (size_t i = 0; i < n; i++) { const V3 c = hue_at(o, i); const double by = (double)AT(o->length, i); all += by; for (int k = 0; k < 3; k++) sum[k] += by * (double)c.c[k]; }
    if (!(all > 0.)) return false;
    double mid[3], v[3][3] = {{0}}, way[3] = {1., 1.1, 0.9};
    for (int k = 0; k < 3; k++) mid[k] = sum[k] / all;
    for (size_t i = 0; i < n; i++) { const V3 c = hue_at(o, i); const double by = (double)AT(o->length, i) / all; for (int k = 0; k < 3; k++) for (int q = 0; q < 3; q++) v[k][q] += by * ((double)c.c[k] - mid[k]) * ((double)c.c[q] - mid[q]); }
    double far = 0.;
    for (int turn = 0; turn < 40; turn++) {
        double to[3] = {0};
        for (int k = 0; k < 3; k++) for (int q = 0; q < 3; q++) to[k] += v[k][q] * way[q];
        far = sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
        if (!(far > 1e-12)) break;
        for (int k = 0; k < 3; k++) way[k] = to[k] / far;
    }
    if (way[0] + way[1] + way[2] < 0.) for (int k = 0; k < 3; k++) way[k] = -way[k];
    // The middle of what lies to either side: of an orange coat with a white chest the orange and the white, and no mean of both.
    double side[2][3] = {{0}}, much[2] = {0};
    for (size_t i = 0; i < n; i++) {
        const V3 c = hue_at(o, i);
        const double by = (double)AT(o->length, i);
        double on = 0.;
        for (int k = 0; k < 3; k++) on += ((double)c.c[k] - mid[k]) * way[k];
        much[on > 0.] += by;
        for (int k = 0; k < 3; k++) side[on > 0.][k] += by * (double)c.c[k];
    }
    for (int k = 0; k < 3; k++) {
        t->low.c[k] = (float)(much[0] > 0. ? side[0][k] / much[0] : mid[k]);
        t->high.c[k] = (float)(much[1] > 0. ? side[1][k] / much[1] : mid[k]);
    }
    t->one = !(far > 1e-12) || len(sub(t->high, t->low)) < 0.02f;
    if (t->one) t->low = t->high = v3((float)mid[0], (float)mid[1], (float)mid[2]);
    // What a hair's root and tip are to its middle.
    double ends[2][3] = {{0}};
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) {
        const double by = (double)AT(o->length, i) / all;
        const V3 c = hue_at(o, i);
        ends[0][k] += by * (double)(o->root.n ? AT(o->root, i) : c).c[k];
        ends[1][k] += by * (double)(o->tip.n ? AT(o->tip, i) : c).c[k];
    }
    for (int k = 0; k < 3; k++) { t->root.c[k] = (float)(ends[0][k] / most(mid[k], 1e-3)); t->tip.c[k] = (float)(ends[1][k] / most(mid[k], 1e-3)); }
    return true;
}
static void colored(const MakeReads *read, RStuffs *of) {
    for (size_t i = 0; i < of->n; i++) {
        RStuff *s = &of->p[i];
        const MakeRead *r = NULL;
        if (!s->combed || !s->combed->skin.n) continue;
        for (size_t k = 0; k < read->n; k++) if (recipe_alike(read->p[k].path, s->combed->skin)) r = &read->p[k];
        if (!r) continue;
        Mem own;
        mem_open(&own);
        GroomOwn o;
        Why why = NULL;
        TwoTone t;
        // What is wrong with the file is said where hair is made of it.
        if (groom_own_read(&own, r->bytes.p, r->bytes.n, "", &o, &why) && !o.points && two_tones(&o, &t)) {
            RCombLook *l = s->combed;
            for (int k = 0; k < 3; k++) {
                l->color.c[k] = (double)t.low.c[k];
                l->root.c[k] = least((double)(t.low.c[k] * t.root.c[k]), 1.);
                l->tip.c[k] = least((double)(t.low.c[k] * t.tip.c[k]), 1.);
            }
            s->color = (RD3Opt){true, l->color};
            s->other = (RD3Opt){!t.one, d3((double)t.high.c[0], (double)t.high.c[1], (double)t.high.c[2])};
        }
        mem_close(&own);
    }
}
void comb_colored(const RRecipe *r, const struct MakeNeeds *n) {
    // A recipe is its caller's until it is made, as make_own has it.
    for (size_t i = 0; i < r->assets.n; i++) colored(&n->files, (RStuffs *)(uintptr_t)&r->assets.p[i].stuffs);
    for (size_t i = 0; i < r->figures.n; i++) colored(&n->files, (RStuffs *)(uintptr_t)&r->figures.p[i].stuffs);
}
/// The same out of a file of a maker's own: each point has what the nearest place of the file's skin has. flow: which way it lies, for after the
/// combing's own; empty where the file does not say.
static Why by_file(MakeNeeds *n, Mem *m, const RCombed *c, unsigned threads, CombAsk *a, CombGround *g, V3s *flow) {
    const MakeRead *r = NULL;
    GroomOwn o;
    Why why = NULL;
    float long_ = 0.f, curl = 0.f, far = 0.f;
    for (size_t i = 0; i < n->files.n; i++) if (recipe_alike(n->files.p[i].path, c->skin.v)) r = &n->files.p[i];
    if (!r) return make_say(m, "comb(): %.*s was not read", (int)c->skin.v.n, c->skin.v.p);
    if (!groom_own_read(m, r->bytes.p, r->bytes.n, make_word(m, c->skin.v), &o, &why)) return make_say(m, "comb(): %s", why);
    if (o.points) return "comb() takes a skin with numbers at its points; `lines`, hairs each by itself, are groom()'s";
    Tri3s tris = {0};
    SIZED(m, tris, o.tris.n);
    for (size_t i = 0; i < tris.n; i++) for (int k = 0; k < 3; k++) AT(tris, i).p[k] = AT(o.at, AT(o.tris, i).v[k]);
    const Bvh near = bvh_new(m, tris, threads);
    if (o.lie.n) SIZED(m, *flow, g->at.n);
    TwoTone two = {.one = true};
    if (c->look.skin.n) two_tones(&o, &two);
    size_t off = 0;
    for (size_t i = 0; i < g->at.n; i++) {
        Near x;
        const V3 p = AT(g->at, i);
        if (!bvh_nearest(&near, p, FLT_MAX, &x)) { AT(g->grows, i) = 0.f; continue; }
        far = len(sub(x.at, p));
        off += far > 0.06f * g->size;
        // How near it is to each corner, by the areas across from them.
        const Tri t = AT(o.tris, x.tri);
        float w[3], sum = 0.f, length = 0.f, dense = 0.f, lift = 0.f, winds = 0.f;
        V3 lie = v3(0.f, 0.f, 0.f), hue = lie;
        for (int k = 0; k < 3; k++) { w[k] = len(cross(sub(AT(o.at, t.v[(k + 1) % 3]), x.at), sub(AT(o.at, t.v[(k + 2) % 3]), x.at))); sum += w[k]; }
        for (int k = 0; k < 3; k++) {
            const float by = sum > 0.f ? w[k] / sum : 1.f / 3.f;
            length += by * AT(o.length, t.v[k]);
            dense += by * (o.density.n ? AT(o.density, t.v[k]) : 1.f);
            if (o.curl.n) winds += by * AT(o.curl, t.v[k]);
            if (!two.one) hue = add(hue, mul(hue_at(&o, t.v[k]), by));
            if (o.lie.n) lie = add(lie, mul(AT(o.lie, t.v[k]), by));
        }
        AT(g->length, i) = length;
        AT(g->grows, i) = leastf(dense, 1.f);
        AT(g->curl, i) = winds;
        if (!two.one) AT(g->mix, i) = toned(&two, hue);
        long_ = mostf(long_, length);
        curl = mostf(curl, winds);
        if (!o.lie.n) continue;
        const V3 up = AT(g->up, i), way = unit(lie), flat = sub(way, mul(up, dot(way, up)));
        AT(*flow, i) = flat;
        lift = asinf(withinf(dot(way, up), 0.f, 1.f)) * 57.29578f;
        AT(g->lift, i) = lift / 90.f;
    }
    if (off * 5 > g->at.n) return make_say(m, "comb(): %.*s does not lie on what it is combed on: metres, Z up, where the solid stands", (int)c->skin.v.n, c->skin.v.p);
    if (!(long_ > 0.f)) return "comb() `length` in its file is 0 all over the surface";
    RCombed sized = *c;
    sized.length = (RRealOpt){true, (double)long_};
    const CombAsk now = comb_asked(m, &sized, a->level);
    a->length = long_; a->lock = now.lock; a->wide = now.wide; a->density = now.density; a->turns = now.turns;
    if (o.lie.n) a->lift = 90.f;
    // From 0 to 1 there; here how wide a curl goes.
    if (o.curl.n) a->curl = curl > 0.f ? 0.12f * long_ : 0.f; else FILL(g->curl, 1.f);
    for (size_t i = 0; i < g->at.n; i++) {
        AT(g->length, i) /= long_;
        if (AT(g->length, i) < 0.02f) AT(g->grows, i) = 0.f;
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
    bool close = c->by || c->length_by || c->lift_by || c->curl_by || c->mix_by || c->skin.is || a.how != COMB_SHELLS || a.lines.n || a.parts.n || a.swirls.n;
    CombGround g;
    why = comb_ground(m, &on, &a, close, by->threads, &g);
    if (!why) why = by_place(n, m, c, by, &a, &g);
    V3s flow = {0};
    if (!why && c->skin.is) why = by_file(n, m, c, by->threads, &a, &g, &flow);
    if (why) return why;
    // What a field said is in it now too.
    a = comb_counted(m, &a);
    comb_combed(m, &a, &g, by->threads);
    if (flow.n) g.flow = flow;
    return comb_grown(m, &a, &g, by->threads, out, cost ? cost : &own);
}
