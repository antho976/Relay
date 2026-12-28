// The last touches of a cloth that has fallen: creases too narrow for its grid faired out, its folds, and all of it clear of what it lies on
// and never through itself on the way. What of src/cloth/mod.rs is about points and triangles only.
#include "cloth/in.h"

static const double PI = 3.14159265358979323846264338327950288;

/// Takes a cloth that goes through itself apart, if it does: laid flat where it is folded over within a few threads, and drawn out of itself
/// where that is not enough. Whether it is clear of itself then.
bool cloth_freed(ClothSewn *b, const ClothOn *r) {
    if (r->apart <= 0.) return true;
    Mem own;
    mem_open(&own);
    Apart *a = apart_new(&own, b->at.n, b->tris, b->seams, r->apart, b->step, r->threads);
    size_t left = apart_flat(a, b->at, b->held);
    Flags none = {0};
    // Last of all what is held gives way too: it may be cut through itself where it is.
    bool clear = left == 0 || cloth_untangle(b, r, left) == 0 || apart_flat(a, b->at, none) == 0;
    mem_close(&own);
    return clear;
}
/// `at` as it was asked to be, gone to from where it `was` without a way through itself. `own` NULL: it is there.
void cloth_gone(D3s at, D3s was, Apart *own, size_t times) {
    if (!own) return;
    Mem m;
    mem_open(&m);
    D3s to = COPY_OF(&m, at);
    copy(at.p, was.p, at.n * sizeof *at.p);
    apart_go(own, at, to, times);
    mem_close(&m);
}

// ------------------------------------------------------------------ creases

typedef struct { uint32_t v; double w; } Pull;
LIST(Pull, Pulls);
static int by_point(const void *a, const void *b) { return by_id_(&((const Pull *)a)->v, &((const Pull *)b)->v); }
typedef struct { Pulls all; Ids from, many; D3s at, was; double by; } Fair;
static void faired(void *of, size_t from, size_t to) {
    const Fair *f = of;
    for (size_t i = from; i < to; i++) {
        size_t n = AT(f->many, i);
        if (!n) continue;
        const Pull *p = SPAN(f->all, AT(f->from, i), n);
        D3 mid = d3(0., 0., 0.), was = AT(f->was, i);
        for (size_t k = 0; k < n; k++) mid = dadd(mid, dmul(AT(f->was, p[k].v), p[k].w));
        AT(f->at, i) = dadd(was, dmul(dsub(mid, was), f->by));
    }
}
/// A fold narrower than about four points of its grid is not one: it is the grid that shows. Those go, and wider ones stay as deep as they
/// are (Taubin's two steps, one in and one a little further out). Points are weighed by the flat cloth, so one that lies flat does not move at
/// all, however uneven its grid, and none slides along it.
void cloth_fair(D3s at, const ClothPattern *p, Flags held, size_t times, Apart *own) {
    Mem scratch;
    mem_open(&scratch);
    Mem *m = &scratch;
    size_t n = at.n;
    // How much cloth there is round each point, in radians.
    Reals about = {0};
    ZEROED(m, about, n);
    // The border by itself, along its own line: there is nothing on its other side to weigh it against.
    Book edges = book_of(m, p->tris.n * 2);
    typedef struct { uint32_t a, b, n; double long_, cot; } Side;
    LIST(Side, Sides);
    Sides all = {0};
    for (size_t t = 0; t < p->tris.n; t++) {
        Tri v = AT(p->tris, t);
        Side3 own_ = cloth_sides(p, t);
        double *l = own_.l, h = (l[0] + l[1] + l[2]) / 2., area = sqrt(most(h * (h - l[0]) * (h - l[1]) * (h - l[2]), 1e-18));
        for (int k = 0; k < 3; k++) {
            uint32_t a = v.v[k], b = v.v[(k + 1) % 3], *e = book_at(&edges, side_key(a, b));
            // The cotangent of the corner across from it.
            double y = l[(k + 1) % 3], z = l[(k + 2) % 3], cot = (y * y + z * z - l[k] * l[k]) / (4. * area);
            AT(about, v.v[(k + 2) % 3]) += atan2(1., cot);
            if (*e == NOT_ONE) { *e = (uint32_t)all.n; PUSH(m, all, (Side){a, b, 0, l[k], 0.}); AT(all, *e).cot = cot; }
            else AT(all, *e).cot += cot;
            AT(all, *e).n++;
        }
    }
    Fair f = {.at = at};
    Flags rim = {0};
    ZEROED(m, rim, n);
    ZEROED(m, f.from, n + 1);
    ZEROED(m, f.many, n);
    for (size_t i = 0; i < all.n; i++) { Side s = AT(all, i); if (s.n == 1) AT(rim, s.a) = AT(rim, s.b) = 1; }
    for (size_t i = 0; i < all.n; i++) { Side s = AT(all, i); AT(f.from, s.a + 1)++; AT(f.from, s.b + 1)++; }
    for (size_t i = 0; i < n; i++) AT(f.from, i + 1) += AT(f.from, i);
    ZEROED(m, f.all, AT(f.from, n));
    for (size_t i = 0; i < all.n; i++) {
        Side s = AT(all, i);
        for (int k = 0; k < 2; k++) {
            uint32_t a = k ? s.b : s.a, b = k ? s.a : s.b;
            if (AT(rim, a) && s.n != 1) continue;
            AT(f.all, AT(f.from, a) + AT(f.many, a)) = (Pull){b, AT(rim, a) ? 1. / most(s.long_, 1e-9) : s.cot};
            AT(f.many, a)++;
        }
    }
    for (size_t i = 0; i < n; i++) {
        size_t many = AT(f.many, i);
        Pull *r = SPAN(f.all, AT(f.from, i), many);
        double sum = -0.;
        if (many > 1) qsort(r, many, sizeof *r, by_point);
        for (size_t k = 0; k < many; k++) { r[k].w = most(r[k].w, 0.); sum += r[k].w; }
        // A corner of the border, where the cloth is much less or more than half way round it, stays one.
        bool corner = AT(rim, i) && (many != 2 || fabs(AT(about, i) - PI) > 0.6);
        if (AT(held, i) || sum < 1e-9 || corner) { AT(f.many, i) = 0; continue; }
        for (size_t k = 0; k < many; k++) r[k].w /= sum;
    }
    f.was = COPY_OF(m, at);
    D3s to = {0};
    SIZED(m, to, n);
    for (size_t turn = 0; turn < times * 2; turn++) {
        f.by = turn % 2 ? -0.53 : 0.5;
        share(n, 512, 1, faired, &f);
        // Each layer is smoothed by itself: those that lie on each other go on doing so.
        if (own) { copy(to.p, at.p, n * sizeof *at.p); copy(at.p, f.was.p, n * sizeof *at.p); apart_go(own, at, to, 6); }
        copy(f.was.p, at.p, n * sizeof *at.p);
    }
    mem_close(&scratch);
}

/// The folds of what hangs from the shoulders, out along the cloth's own way out: see slack.c.
void cloth_folded(ClothSewn *b, const ClothSlack *s, Ids arms, double bend) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    size_t n = b->at.n;
    D3s out = {0};
    Reals much = {0}, was = {0};
    Flags arm = {0};
    ZEROED(m, out, n);
    ZEROED(m, arm, n);
    for (size_t t = 0; t < b->tris.n; t++) {
        Tri v = AT(b->tris, t);
        D3 p = AT(b->at, v.v[0]), way = dcross(dsub(AT(b->at, v.v[1]), p), dsub(AT(b->at, v.v[2]), p));
        for (int k = 0; k < 3; k++) AT(out, v.v[k]) = dadd(AT(out, v.v[k]), way);
    }
    for (size_t i = 0; i < n; i++) PUSH(m, much, AT(b->held, i) ? 0. : 1.);
    for (size_t i = 0; i < arms.n; i++) { AT(arm, AT(arms, i)) = 1; if (!cloth_slack_short(s)) AT(much, AT(arms, i)) = 0.; }
    // It comes in from nothing beside a sleeve and what is held.
    SIZED(m, was, n);
    for (int turn = 0; turn < 3; turn++) {
        copy(was.p, much.p, n * sizeof *much.p);
        for (size_t i = 0; i < b->ties.n; i++) {
            const uint32_t *v = AT(b->ties, i).v;
            AT(much, v[0]) = least(AT(much, v[0]), AT(was, v[1]) + 0.34);
            AT(much, v[1]) = least(AT(much, v[1]), AT(was, v[0]) + 0.34);
        }
    }
    double heavy = cloth_heavy(bend);
    for (size_t i = 0; i < n; i++) if (AT(much, i) > 0. && dlen(AT(out, i)) > 1e-12) {
        D3 *p = &AT(b->at, i);
        *p = dadd(*p, dmul(dunit(AT(out, i)), AT(much, i) * cloth_slack_stands(s, *p, heavy, AT(arm, i), false)));
    }
    mem_close(&own);
}

/// Each point that is `free_` moved toward the middle of those round it.
D3s cloth_even(Mem *mem, const ClothSewn *b, double by, Flags free_) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    size_t n = b->at.n;
    D3s sum = {0}, o = {0};
    Ids many = {0};
    Flags rim = {0}, ties = {0};
    ZEROED(m, sum, n);
    ZEROED(m, many, n);
    ZEROED(m, rim, n);
    ZEROED(m, ties, n);
    for (size_t i = 0; i < b->ties.n; i++) for (int k = 0; k < 2; k++) {
        uint32_t v = AT(b->ties, i).v[k], w = AT(b->ties, i).v[1 - k];
        AT(sum, v) = dadd(AT(sum, v), AT(b->at, w));
        AT(many, v)++;
        AT(ties, v) = (uint8_t)(AT(ties, v) + 1);
    }
    // The border has nothing on its other side to hold it: it stays.
    for (size_t i = 0; i < b->bends.n; i++) for (int k = 0; k < 2; k++) { uint8_t *v = &AT(rim, AT(b->bends, i).v[k]); *v = (uint8_t)(*v + 1); }
    for (size_t i = 0; i < n; i++) {
        D3 p = AT(b->at, i);
        PUSH(mem, o, AT(b->held, i) || AT(rim, i) != AT(ties, i) || !AT(many, i) || !AT(free_, i) ? p : dadd(dmul(p, 1. - by), dmul(AT(sum, i), by / (double)AT(many, i))));
    }
    mem_close(&own);
    return o;
}

// ------------------------------------------------------------------ clear of what it lies on

/// Where a triangle is looked at, as shares of its corners: along its sides and in its middle. A sharp edge under cloth comes through between
/// points, not at them.
static const double LOOKED[10][3] = {{0.75, 0.25, 0.}, {0.5, 0.5, 0.}, {0.25, 0.75, 0.}, {0., 0.75, 0.25}, {0., 0.5, 0.5}, {0., 0.25, 0.75}, {0.25, 0., 0.75}, {0.5, 0., 0.5}, {0.75, 0., 0.25}, {1. / 3., 1. / 3., 1. / 3.}};
/// How much further each triangle may move before any of it can be too near: until then it is not looked at.
static const double FAR = 0.06;
enum { GRAIN = 256 };
static D3 spot_of(D3s x, Tri t, const double g[3]) { D3 s = d3(0., 0., 0.); for (int k = 0; k < 3; k++) s = dadd(s, dmul(AT(x, t.v[k]), g[k])); return s; }

typedef struct { uint32_t t; double g[3]; D3 by; } Nudge;
LIST(Nudge, Nudges);
typedef struct { Mem mem; Nudges all; } Patch;
typedef struct { const ClothSewn *b; ClothWalls walls; Reals clear; double least_; Patch *blocks; } Off;
static double nearest_wall(ClothWalls walls, D3 p, float far, double none) {
    double best = none, d;
    D3 at, way;
    for (size_t w = 0; w < walls.n; w++) best = least(best, cloth_wall_look(walls.p[w], p, far, &d, &at, &way) ? d : none);
    return best;
}
static double goes(const ClothWall *w, D3s x, Tri t, const bool *deep, D3 way, double by[10]) {
    double far = 0.;
    D3 n;
    for (int g = 0; g < 10; g++) if (deep[g]) { if (!cloth_wall_ray(w, spot_of(x, t, LOOKED[g]), way, FAR, &by[g], &n)) by[g] = FAR; far = most(far, by[g]); }
    return far;
}
static void looked_at(void *of, size_t from, size_t to) {
    const Off *o = of;
    Patch *b = o->blocks + from / GRAIN;
    D3s x = o->b->at;
    for (size_t i = from; i < to; i++) {
        double *clear = &AT(o->clear, i), wide_ = 0.;
        if (*clear > 0.) continue;
        Tri t = AT(o->b->tris, i);
        D3 mid = spot_of(x, t, LOOKED[9]);
        for (int k = 0; k < 3; k++) wide_ = most(wide_, dlen(dsub(AT(x, t.v[k]), mid)));
        *clear = nearest_wall(o->walls, mid, (float)FAR, FAR) - wide_ - o->least_;
        if (*clear > 0.) continue;
        for (size_t w = 0; w < o->walls.n; w++) {
            const ClothWall *wall = o->walls.p[w];
            size_t first = b->all.n;
            bool deep[10] = {false}, any = false, two = false;
            for (int g = 0; g < 10; g++) {
                double d;
                D3 at, way;
                if (!cloth_wall_look(wall, spot_of(x, t, LOOKED[g]), (float)FAR, &d, &at, &way) || !(d < o->least_)) continue;
                if (d < 0.) deep[g] = any = true;
                PUSH(&b->mem, b->all, (Nudge){(uint32_t)i, {LOOKED[g][0], LOOKED[g][1], LOOKED[g][2]}, dmul(way, o->least_ - d)});
            }
            // Across the crest of a thin fold its two sides push it two ways and it stays in: it goes off over the crest.
            if (!any) continue;
            D3 one = AT(b->all, first).by;
            for (size_t k = first; k < b->all.n && !two; k++) { D3 a = AT(b->all, k).by; two = ddot(a, one) < -0.3 * dlen(a) * dlen(one); }
            if (!two) continue;
            D3 p = AT(x, t.v[0]), n = dcross(dsub(AT(x, t.v[1]), p), dsub(AT(x, t.v[2]), p));
            n = dmul(n, 1. / most(dlen(n), 1e-12));
            double up[10], down[10], a = goes(wall, x, t, deep, n, up), c = goes(wall, x, t, deep, dmul(n, -1.), down);
            bool over = a <= c;
            if ((over ? a : c) >= FAR) continue;
            b->all.n = first;
            for (int g = 0; g < 10; g++) if (deep[g]) PUSH(&b->mem, b->all, (Nudge){(uint32_t)i, {LOOKED[g][0], LOOKED[g][1], LOOKED[g][2]}, dmul(over ? n : dmul(n, -1.), (over ? up[g] : down[g]) + o->least_)});
        }
    }
}
typedef struct { ClothSewn *b; const ClothOn *r; double gap; } Lift;
static void lifted(void *of, size_t from, size_t to) {
    const Lift *l = of;
    for (size_t i = from; i < to; i++) if (!AT(l->b->held, i)) {
        D3 *p = &AT(l->b->at, i), at, way;
        double d;
        for (size_t w = 0; w < l->r->walls.n; w++) if (cloth_wall_look(l->r->walls.p[w], *p, 0.06f, &d, &at, &way) && d < l->gap) *p = dadd(*p, dmul(way, l->gap - d));
        if (l->r->floored) p->c[2] = most(p->c[2], l->r->floor + l->gap);
    }
}
/// Points and the triangles between them moved clear of what they lie on: `gap` at the points, `least_` between them. What moves takes those
/// round it along, so the cloth goes over a sharp edge without a dent at each triangle.
void cloth_out_of(ClothSewn *b, const ClothOn *r, double gap, double least_) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    size_t n = b->at.n, many = (b->tris.n + GRAIN - 1) / GRAIN;
    LIST(Patch, Patches);
    Patches blocks = {0};
    Off o = {.b = b, .walls = r->walls, .least_ = least_};
    ZEROED(m, o.clear, b->tris.n);
    ZEROED(m, blocks, many);
    for (size_t i = 0; i < many; i++) mem_open(&AT(blocks, i).mem);
    o.blocks = blocks.p;
    D3s by = {0}, was = {0};
    Reals all = {0};
    SIZED(m, by, n);
    SIZED(m, was, n);
    SIZED(m, all, n);
    for (int turn = 0; turn < 10; turn++) {
        for (size_t i = 0; i < many; i++) AT(blocks, i).all.n = 0;
        share(b->tris.n, GRAIN, r->threads, looked_at, &o);
        size_t near = 0;
        for (size_t i = 0; i < many; i++) near += AT(blocks, i).all.n;
        if (!near) break;
        // The furthest any of them asks each point to go, evened out over its neighbours.
        FILL(by, d3(0., 0., 0.));
        for (size_t i = 0; i < many; i++) for (size_t j = 0; j < AT(blocks, i).all.n; j++) {
            Nudge a = AT(AT(blocks, i).all, j);
            for (int k = 0; k < 3; k++) {
                D3 d = dmul(a.by, least(a.g[k] * 1.6, 1.)), *to = &AT(by, AT(b->tris, a.t).v[k]);
                if (a.g[k] > 0. && ddot(d, d) > ddot(*to, *to)) *to = d;
            }
        }
        for (int i = 0; i < 2; i++) {
            copy(was.p, by.p, n * sizeof *by.p);
            for (size_t v = 0; v < n; v++) { AT(by, v) = dmul(AT(by, v), 3.); AT(all, v) = 3.; }
            for (size_t e = 0; e < b->ties.n; e++) for (int k = 0; k < 2; k++) { uint32_t p = AT(b->ties, e).v[k], q = AT(b->ties, e).v[1 - k]; AT(by, p) = dadd(AT(by, p), AT(was, q)); AT(all, p) += 1.; }
            for (size_t v = 0; v < n; v++) AT(by, v) = dmul(AT(by, v), 1. / AT(all, v));
        }
        for (size_t v = 0; v < n; v++) if (!AT(b->held, v)) AT(b->at, v) = dadd(AT(b->at, v), dmul(AT(by, v), 1.5));
        for (size_t t = 0; t < b->tris.n; t++) { double far = 0.; for (int k = 0; k < 3; k++) far = most(far, dlen(AT(by, AT(b->tris, t).v[k]))); AT(o.clear, t) -= far * 1.5; }
    }
    for (size_t i = 0; i < many; i++) mem_close(&AT(blocks, i).mem);
    Lift l = {b, r, gap};
    share(n, GRAIN, r->threads, lifted, &l);
    mem_close(&own);
}

typedef struct { double deep; D3 at; } Deep;
LIST(Deep, Deeps);
typedef struct { const ClothSewn *b; D3s x; const ClothOn *r; Deeps of; } Inside;
static void deepest(void *of, size_t from, size_t to) {
    const Inside *o = of;
    for (size_t t = from; t < to; t++) {
        Tri v = AT(o->b->tris, t);
        Deep a = {0., {{0., 0., 0.}}};
        for (int k = 0; k < 13; k++) {
            D3 q = k < 10 ? spot_of(o->x, v, LOOKED[k]) : AT(o->x, v.v[k - 10]);
            double skin = nearest_wall(o->r->walls, q, 0.1f, MOST);
            if (o->r->floored) skin = least(skin, q.c[2] - o->r->floor);
            if (-skin > a.deep) a = (Deep){-skin, q};
        }
        AT(o->of, t) = a;
    }
}
/// How far any of it is inside what it lies on, and where. `more`: each point of what is further in than that, 0 to 1 (NULL: not asked).
double cloth_inside(const ClothSewn *b, D3s x, const ClothOn *r, D3 *where, double more, Reals *in) {
    Mem own;
    mem_open(&own);
    Inside o = {.b = b, .x = x, .r = r};
    SIZED(&own, o.of, b->tris.n);
    share(b->tris.n, GRAIN, r->threads, deepest, &o);
    Deep a = {0., {{0., 0., 0.}}};
    for (size_t t = 0; t < o.of.n; t++) {
        if (AT(o.of, t).deep > a.deep) a = AT(o.of, t);
        if (in && AT(o.of, t).deep > more) for (int k = 0; k < 3; k++) AT(*in, AT(b->tris, t).v[k]) = 1.;
    }
    mem_close(&own);
    *where = a.at;
    return a.deep;
}
/// Where two layers between two limbs have no room to be moved clear of both and of each other, the last touches end with one of them in the skin.
/// It lay there well enough as it `fell`: that much of it goes back, and what is round it comes along. Where that does not clear it, it stays as it
/// was. How far any is inside then.
double cloth_put_back(ClothSewn *b, D3s fell, const ClothOn *r, Apart *self, double inside, D3 *where) {
    if (!(inside > TOO_DEEP)) return inside;
    Mem own;
    mem_open(&own);
    Reals back = {0}, had = {0};
    D3s first = COPY_OF(&own, b->at), was = COPY_OF(&own, b->at);
    D3 at = *where;
    double now = inside;
    SIZED(&own, had, b->at.n);
    for (int turn = 0; turn < 3 && now > TOO_DEEP; turn++) {
        const int wide_ = 4 + 2 * turn;
        ZEROED(&own, back, b->at.n);
        (void)cloth_inside(b, b->at, r, &at, TOO_DEEP / 4., &back);
        for (int i = 0; i < wide_; i++) {
            copy(had.p, back.p, had.n * sizeof *had.p);
            for (size_t e = 0; e < b->ties.n; e++) for (int k = 0; k < 2; k++) { const uint32_t *v = AT(b->ties, e).v; AT(back, v[k]) = most(AT(back, v[k]), AT(had, v[1 - k]) - 1. / wide_); }
        }
        copy(was.p, b->at.p, was.n * sizeof *was.p);
        for (size_t i = 0; i < b->at.n; i++) if (!AT(b->held, i)) AT(b->at, i) = dadd(AT(b->at, i), dmul(dsub(AT(fell, i), AT(b->at, i)), AT(back, i)));
        cloth_gone(b->at, was, self, 40);
        now = cloth_inside(b, b->at, r, &at, 0., NULL);
    }
    if (now > TOO_DEEP) copy(b->at.p, first.p, first.n * sizeof *first.p); else { inside = now; *where = at; }
    mem_close(&own);
    return inside;
}
