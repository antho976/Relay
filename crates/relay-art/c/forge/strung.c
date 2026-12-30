// Straps, ropes and cords that a maker has drawn: one that ends in the air, one that stops short of its buckle, one that goes through what it should lie
// on. A picture shows each at once, and whoever made it had not seen it. And a badge, a ring or a button of so few sides that they show.
#include "forge/in.h"
#include "mesh/bvh.h"
#include "recipe/recipe.h"

/// One of them: its line, which ends are to be asked of, half its thickness and half its breadth;
/// `drawn`: from how far off its ends are brought to what it lies on.
typedef struct { size_t of; V3s pts; bool asked[2], loops; float half, broad, drawn; } Strung;
LIST(Strung, Strungs);
enum { MOST_SAID = 6 };
#define MAT(x) (int)(x)->mat.n, (x)->mat.p

static V3s line_at(Mem *m, const D3s *l, const Xf *xf) { return EACH_OF(V3s, p, *l, xf_point(xf, v3((float)p.c[0], (float)p.c[1], (float)p.c[2]))); }
static float long_of(V3s l) { float s = 0.f; for (size_t i = 1; i < l.n; i++) s += len(sub(l.p[i], l.p[i - 1])); return s; }
/// Whether the word is in a name, large or small.
static bool named(Text name, const char *word) {
    const size_t n = strlen(word);
    for (size_t i = 0; i + n <= name.n; i++) { size_t k = 0; while (k < n) { const char c = name.p[i + k]; if ((c >= 'A' && c <= 'Z' ? c + 32 : c) != word[k]) break; k++; } if (k == n) return true; }
    return false;
}
static bool any_named(Text name, const char *const *all, size_t n) { for (size_t i = 0; i < n; i++) if (named(name, all[i])) return true; return false; }
static const char *const SOFT[] = {"strap", "web", "leather", "rope", "cord", "belt", "string", "twine", "ribbon", "lash", "harness", "rein", "lace"}, *const CATCH[] = {"buckle", "ring", "hook", "clasp", "clip", "slider", "loop", "eyelet"},
    *const WOUND[] = {"thread", "stitch", "fur", "hair", "water", "glass"};

static void strung(Mem *m, size_t of, const RPart *part, const RShape *s, const Xf *xf, Strungs *out) {
    if (s->is != SHAPE_SOLID || out->n > 200) return;
    const RSolid *b = s->solid; const float k = len(sub(xf_point(xf, AXIS_X), xf_point(xf, NO_AXIS)));
    if (b->is == SOLID_MOVED) { const Xf to = xf_after(xf, &b->moved.xf); strung(m, of, part, &b->moved.of, &to, out); return; }
    if (b->is != SOLID_MODEL) return;
    const ROp *op = b->model;
    if (op->is == OP_COPIES && op->copies.at.n <= 16) {
        EACH(RU32Xf, c, op->copies.at) if (c.a < op->copies.of.n) { const Xf to = xf_after(xf, &c.b); strung(m, of, part, &op->copies.of.p[c.a], &to, out); }
    } else if (op->is == OP_ROPE) {
        const RRope *r = &op->rope; if (r->path.n < 2) return;
        PUSH(m, *out, ((Strung){of, line_at(m, &r->path, xf), {!r->closed, !r->closed}, false, (float)r->r * k, (float)r->r * k, 0.f}));
    } else if (op->is == OP_SWEEP && any_named(part->mat, SOFT, COUNT(SOFT))) {
        const RSweep *w = &op->sweep; if (w->path.n < 2 || !w->sections.n || !w->sections.p[0].n) return;
        V2 lo = v2(1e9f, 1e9f), hi = v2(-1e9f, -1e9f);
        EACH(D2, p, w->sections.p[0]) for (int a = 0; a < 2; a++) { lo.c[a] = leastf(lo.c[a], (float)p.c[a]); hi.c[a] = mostf(hi.c[a], (float)p.c[a]); }
        const float x = (X(hi) - X(lo)) / 2.f * k, y = (Y(hi) - Y(lo)) / 2.f * k;
        if (leastf(x, y) < 0.004f) PUSH(m, *out, ((Strung){of, line_at(m, &w->path, xf), {!w->closed, !w->closed}, false, leastf(x, y), mostf(x, y), 0.f}));
    } else if (op->is == OP_FORGED && op->forged.part == 0 && op->forged.what.is == FORGED_THING_STRAP) {
        const RLash *l = op->forged.what.strap; const bool loops = IS(l->ends, "loops");
        PUSH(m, *out, ((Strung){of, line_at(m, &l->pts, xf), {true, true}, loops, (float)l->thick / 2.f * k, (float)l->wide / 2.f * k, 0.f}));
    } else if ((op->is == OP_FORGED && op->forged.part == 0 && op->forged.what.is == FORGED_THING_BELAY) || (op->is == OP_TIED && op->tied.part == 0 && op->tied.what.is == LINE_BELAY)) {
        const RBelay *l = op->is == OP_TIED ? op->tied.what.belay : op->forged.what.belay; bool ask[2] = {false, false}; const RBelayEnd *end[2] = {&l->first, &l->last};
        for (int e = 0; e < 2 && !l->closed; e++) ask[e] = l->cord ? end[e]->tail <= 0. : !IS(end[e]->how, "tail") && !IS(end[e]->how, "ring") && !IS(end[e]->how, "hook");
        PUSH(m, *out, ((Strung){of, line_at(m, &l->pts, xf), {ask[0], ask[1]}, false, (float)l->thick / 2.f * k, (float)l->wide / 2.f * k, op->is == OP_TIED ? mostf(0.03f, (float)l->wide * 1.5f) * k : 0.f}));
    }
}

// ---- round things
/// How many sides it was given, and how large it is round.
static uint32_t sides_of(const RShape *s, float *r) {
    while (s->is == SHAPE_SOLID) {
        const RSolid *b = s->solid;
        if (b->is == SOLID_MOVED) s = &b->moved.of; else if (b->is == SOLID_BEVEL) s = &b->bevel.of; else if (b->is == SOLID_SMOOTH) s = &b->smooth.of; else return 0;
    }
    if (s->is != SHAPE_LATHE) return 0;
    double most_ = 0.; EACH(D2, p, s->lathe.prof) most_ = most(most_, fabs(p.c[0]));
    *r = (float)most_;
    return s->lathe.seg;
}
static void round_ones(Mem *m, const RParts *parts, const Whichs *faces, ForgeLooks *out) {
    static const char *const ROUND_[] = {"badge", "ring", "button", "rim", "coin", "medal", "disc", "dial", "roundel", "boss", "eyelet", "grommet", "washer", "bezel", "knob"};
    for (size_t i = 0, said = 0; i < parts->n && said < MOST_SAID; i++) {
        const RPart *p = &parts->p[i]; float r = 0.f; const uint32_t n = sides_of(&p->shape, &r);
        if (n < 5 || !faces[i].n || !any_named(p->mat, ROUND_, COUNT(ROUND_))) continue;
        // From 0.3 m a fifth of a millimetre between the arc and its chord is seen on an outline.
        const float off = r * (1.f - cosf(FPI / (float)n)); if (off < 0.0002f) continue;
        const float want = ceilf(FPI / acosf(1.f - 0.0001f / r) / 4.f) * 4.f;
        PUSH(m, *out, ((ForgeLook){"coarse", solid_why(m, "the round %.*s has %u sides and shows its corners, %.1f mm each, from an arm's length", MAT(p), n, (double)(off * 1000.f)), solid_why(m, "seg=%.0f", (double)withinf(want, 24.f, 160.f)), faces[i].p[0]}));
        said++;
    }
}

// ---- where they end, and what they go through
static V3 side_of(const Tri3 *t) { return cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])); }
static bool in_it(const Bvh *t, V3 p) {
    FOR(V3, w, v3(0.31f, 0.27f, 0.91f), v3(-0.83f, 0.41f, -0.37f), v3(0.21f, -0.93f, 0.30f)) { Hit h; if (!bvh_ray(t, p, unit(w), 20.f, &h) || !(dot(side_of(&AT(t->tris, h.tri)), w) > 0.f)) return false; }
    return true;
}
void strung_looks(Mem *m, const Mesh *mesh, const RParts *parts, const Whichs *faces, unsigned threads, ForgeLooks *out) {
    Strungs all = {0}; size_t said = 0;
    round_ones(m, parts, faces, out);
    for (size_t i = 0; i < parts->n; i++) if (faces[i].n) strung(m, i, &parts->p[i], &parts->p[i].shape, &parts->p[i].xf, &all);
    // A ship has hundreds, held by a loop of the recipe's: they are not said one by one.
    if (!all.n || all.n > 60 || parts->n > 1500) return;
    Bvh *trees = NULL; size_t room = 0; trees = mem_grow(m, trees, &room, parts->n, sizeof *trees);
    for (size_t i = 0; i < parts->n; i++) {
        Tri3s t = {0};
        #define V(c) AT(mesh->at, AT(mesh->corners, c))
        EACH(size_t, f, faces[i]) { const uint32_t a = AT(mesh->from, f), b = AT(mesh->from, f + 1); for (uint32_t k = a + 1; k + 1 < b; k++) PUSH(m, t, ((Tri3){{V(a), V(k), V(k + 1)}})); }
        #undef V
        trees[i] = t.n ? bvh_new(m, t, threads) : (Bvh){0};
    }
    EACH(Strung, d, all) {
        const RPart *me = &parts->p[d.of]; const float all_ = long_of(d.pts);
        for (int e = 0; e < 2 && said < MOST_SAID; e++) {
            if (!d.asked[e] || all_ < d.half * 12.f) continue;
            const V3 p = e ? LAST(d.pts) : d.pts.p[0], q = e ? d.pts.p[d.pts.n - 2] : AT(d.pts, 1), way = unit(sub(p, q)); float best = 1e9f; size_t on = SIZE_MAX, catch = SIZE_MAX; float caught = 0.06f;
            for (size_t j = 0; j < parts->n; j++) {
                // What came with it from the same call is no hold.
                if (j == d.of || !trees[j].tris.n || (parts->p[j].span.line == me->span.line && parts->p[j].span.col == me->span.col) || any_named(parts->p[j].mat, WOUND, COUNT(WOUND))) continue;
                Near n; if (!bvh_nearest(&trees[j], p, 1.f, &n)) continue;
                const float off = in_it(&trees[j], p) ? 0.f : n.d;
                if (off < best) { best = off; on = j; }
                if (off < caught && any_named(parts->p[j].mat, CATCH, COUNT(CATCH))) { caught = off; catch = j; }
            }
            const float gap = d.loops ? 0.004f + d.half * 6.f : mostf(d.drawn, d.half * 2.f + 0.003f + d.broad * 0.35f);
            if (best <= gap || on == SIZE_MAX) continue;
            // A free end hangs down.
            if (best > 0.03f && !d.loops && Z(way) < -0.6f) continue;
            const char *what = catch != SIZE_MAX ? solid_why(m, "stops %.0f mm short of the %.*s", (double)(caught * 1000.f), MAT(&parts->p[catch])) : best > 0.03f ? "ends in the air" : solid_why(m, "stops %.0f mm short of the %.*s", (double)(best * 1000.f), MAT(&parts->p[on]));
            PUSH(m, *out, ((ForgeLook){"loose_end", solid_why(m, "the %.*s at (%.3f, %.3f, %.3f), its %s end, %s", MAT(me), (double)X(p), (double)Y(p), (double)Z(p), e ? "last" : "first", what),
                d.loops ? "a ring there (forge.buckle(\"d-ring\", wide)), or forge.strap(pts, over=what_it_lies_on, ends=\"sewn\")" : "draw it on to what holds it; forge.strap(.., over=[..], ends=\"sewn\" | \"ring\" | \"tail\") ends one that way", faces[d.of].p[0]}));
            said++;
        }
        if (said >= MOST_SAID) return;
        // What it goes through: how much of its own skin is deep in another, away from its ends.
        const Whichs mine = faces[d.of]; const size_t step = most_of(mine.n / 400, 1);
        for (size_t j = 0; j < parts->n && said < MOST_SAID; j++) {
            if (j == d.of || !trees[j].tris.n || (parts->p[j].span.line == me->span.line && parts->p[j].span.col == me->span.col)) continue;
            size_t in = 0; V3 sum = NO_AXIS; float deep = 0.f; const float under = d.half * 2.f + 0.002f; const Box3 box = bvh_box(&trees[j]); V3s where = {0};
            for (size_t k = 0; k < mine.n; k += step) {
                const uint32_t a = AT(mesh->from, mine.p[k]); const V3 p = mul(add(add(AT(mesh->at, AT(mesh->corners, a)), AT(mesh->at, AT(mesh->corners, a + 1))), AT(mesh->at, AT(mesh->corners, a + 2))), 1.f / 3.f); bool may = true;
                for (int c = 0; c < 3; c++) may = may && p.c[c] > box.lo.c[c] && p.c[c] < box.hi.c[c];
                if (!may || len(sub(p, d.pts.p[0])) < d.broad * 2.f + 0.012f || len(sub(p, LAST(d.pts))) < d.broad * 2.f + 0.012f) continue;
                Near n; if (!in_it(&trees[j], p) || !bvh_nearest(&trees[j], p, 1.f, &n) || n.d < under) continue;
                in++; sum = add(sum, p); PUSH(m, where, p); if (n.d > deep) deep = n.d;
            }
            if (in < 3) continue;
            // The one of them nearest to their middle, so that the place named is one where it is so.
            const V3 mid = mul(sum, 1.f / (float)in); V3 at = where.p[0]; EACH(V3, p, where) if (len(sub(p, mid)) < len(sub(at, mid))) at = p;
            PUSH(m, *out, ((ForgeLook){"through", solid_why(m, "the %.*s goes through the %.*s at (%.3f, %.3f, %.3f), %.0f mm deep", MAT(me), MAT(&parts->p[j]), (double)X(at), (double)Y(at), (double)Z(at), (double)(deep * 1000.f)),
                "forge.strap or forge.cord(pts, over=[all it lies on]) goes over it, taut", mine.p[0]}));
            said++;
        }
    }
}
