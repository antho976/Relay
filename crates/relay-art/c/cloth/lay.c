// A cloth cut and laid, let fall, and told of: src/cloth/mod.rs from `cut` to `land` in C. What fell is not kept here: that is the caller's.
#include "cloth/in.h"
#include "other/meshopt.h"

/// Half as wide a pocket behind the edge of a plate cloth lies across.
static const double POCKET = 0.018;
/// How often `fair` goes over a cloth: what is four of its points wide goes, what is eight wide stays.

static const char ROOM[] = "Lay it with more room (wider, higher, fewer folds), and leave step= to the tool";

const char *cloth_line_names(Mem *m, const ClothPattern *p) {
    const char *o = "";
    for (size_t i = 0; i < p->lines.n; i++) if (!i || !named(AT(p->lines, i).name, AT(p->lines, i - 1).name)) o = cloth_why(m, "%s%s%s", o, i ? ", " : "", AT(p->lines, i).name);
    return o;
}

// ------------------------------------------------------------------ cut and laid

static uint32_t nearest_of(Reals far) { uint32_t b = 0; for (size_t i = 1; i < far.n; i++) if (order64(AT(far, i), AT(far, b)) < 0) b = (uint32_t)i; return b; }
static double square(double x) { return x * x; }
Why cloth_pinned(Mem *m, const RClothFall *f, const RPin *pin, ClothPattern *p) {
    Reals far = {0};
    if (pin->is == PIN_LINE) {
        Text n = pin->line;
        size_t had = p->held.n;
        if (recipe_is(n, "corners")) {
            for (size_t i = 0; i < p->lines.n; i++) { ClothLine l = AT(p->lines, i); if (!l.closed) { PUSH(m, p->held, AT(l.v, 0)); PUSH(m, p->held, AT(l.v, l.v.n - 1)); } }
            return p->held.n > had ? NULL : "pin=\"corners\" is for cloth.rect; pin a place of the pattern: (x, y)";
        }
        for (size_t i = 0; i < p->lines.n; i++) if (recipe_is(n, AT(p->lines, i).name)) APPEND(m, p->held, AT(p->lines, i).v);
        int top = recipe_is(n, "top"), right = recipe_is(n, "right");
        if (p->held.n == had && (top || right || recipe_is(n, "bottom") || recipe_is(n, "left"))) {
            // A cloth cut to an outline has one line round it; its top is what of that is highest on the flat cloth.
            int k = top || recipe_is(n, "bottom");
            Ids hem = {0};
            double lo = MOST, hi = -MOST;
            ZEROED(m, far, p->at.n);
            for (size_t t = 0; t < p->tris.n; t++) for (int c = 0; c < 3; c++) { double x = AT(p->flat, t).p[c].c[k]; AT(far, AT(p->tris, t).v[c]) = top || right ? x : -x; }
            for (size_t i = 0; i < p->lines.n; i++) if (named(AT(p->lines, i).name, "hem")) APPEND(m, hem, AT(p->lines, i).v);
            for (size_t i = 0; i < hem.n; i++) { lo = least(lo, AT(far, AT(hem, i))); hi = most(hi, AT(far, AT(hem, i))); }
            for (size_t i = 0; i < hem.n; i++) if (hi - AT(far, AT(hem, i)) <= (hi - lo) * 0.02 + f->step * 0.25) PUSH(m, p->held, AT(hem, i));
        }
        return p->held.n > had ? NULL : cloth_why(m, "this cloth has no line named %s; it has %s", rig_quoted(m, cloth_why(m, "%.*s", (int)n.n, n.p)), cloth_line_names(m, p));
    }
    if (!p->at.n) return NULL;
    SIZED(m, far, p->at.n);
    if (pin->is == PIN_FLAT) {
        D2s at = {0};
        SIZED(m, at, p->at.n);
        FILL(at, d2(MOST, MOST));
        for (size_t t = 0; t < p->tris.n; t++) for (int c = 0; c < 3; c++) AT(at, AT(p->tris, t).v[c]) = AT(p->flat, t).p[c];
        for (size_t i = 0; i < at.n; i++) AT(far, i) = square(AT(at, i).c[0] - pin->flat.c[0]) + square(AT(at, i).c[1] - pin->flat.c[1]);
    } else for (size_t i = 0; i < p->at.n; i++) AT(far, i) = dlen(dsub(AT(p->at, i), pin->at));
    uint32_t v = nearest_of(far);
    PUSH(m, p->held, v);
    return NULL;
}
static Why lay_on(Mem *m, ClothPattern *p, D3s lay) {
    if (lay.n != p->at.n) return "the cloth's lay is not of its grid";
    p->at = COPY_OF(m, lay);
    return NULL;
}
static Why first_laid(Mem *m, const ClothFalls *o, const RClothFall *f, ClothWalls walls, ClothPattern *p) {
    size_t n[2], first;
    const RCut *c = &f->cut;
    ClothWall *last = walls.n ? walls.p[walls.n - 1] : NULL;
    double w = 0., h = 0.;
    if (c->is == CUT_RECT) { w = c->rect.w; h = c->rect.h; }
    if (c->is == CUT_PILLOW) { w = c->pillow.w; h = c->pillow.h; }
    if (c->is == CUT_CURTAIN) { w = c->curtain.w; h = c->curtain.h; }
    if (c->is == CUT_CUSHION) { w = most(c->cushion.w, c->cushion.h); h = most(c->cushion.d, c->cushion.h); }
    // Its holes too: threads are laid over all that is drawn, and one far larger than the sheet had no end.
    if (c->is == CUT_SHEET) for (size_t l = 0; l <= c->sheet.holes.n; l++) { const D2s line = l ? AT(c->sheet.holes, l - 1) : c->sheet.outer; for (size_t i = 0; i < line.n; i++) for (size_t k = 0; k < 2; k++) { const double x = fabs(AT(line, i).c[k] - AT(c->sheet.outer, 0).c[k]); if (!(x <= 1e4)) return "an outline of cloth is within a few metres"; if (k) h = most(h, x * 2.); else w = most(w, x * 2.); } }
    Why why = cloth_too_large(m, w, h, f->step);
    if (why) return why;
    switch (c->is) {
        case CUT_RECT:
            *p = cloth_rect(m, c->rect.w, c->rect.h, f->step, n);
            if (c->rect.lay.is) return lay_on(m, p, c->rect.lay.v);
            for (size_t i = 0; i < p->at.n; i++) { D3 q = AT(p->at, i); AT(p->at, i) = d3(q.c[0] - c->rect.w / 2., q.c[1] - c->rect.h / 2., 0.); }
            return NULL;
        case CUT_SHEET: {
            why = cloth_outline(m, c->sheet.outer, c->sheet.holes.p, c->sheet.holes.n, f->step, p, &first);
            return why || !c->sheet.lay.is ? why : lay_on(m, p, c->sheet.lay.v);
        }
        case CUT_PILLOW: *p = cloth_pillow(m, c->pillow.w, c->pillow.h, f->step, c->pillow.fill, c->pillow.pucker); return NULL;
        case CUT_CUSHION: return cloth_cushion(m, c->cushion.w, c->cushion.d, c->cushion.h, c->cushion.r, f->step, c->cushion.fill, c->cushion.pucker, p);
        case CUT_CURTAIN: *p = cloth_curtain(m, c->curtain.w, c->curtain.h, c->curtain.span, c->curtain.folds, f->step, f->seed); return NULL;
        case CUT_WEAR:
            if (!last) return "a garment is worn on nothing";
            return cloth_known(c->wear->kind) ? cloth_worn(m, c->wear, o->body, last, f->step, f->gap, (uint32_t)f->seed, o->ask.threads, p) : cloth_shell(m, c->wear, o->body, o->legs, last, f->step, f->gap, (uint32_t)f->seed, &o->ask, p);
        case CUT_HANG: return cloth_hung(m, c->hang, o->body, walls, f->step, f->gap + 0.002, &o->ask, p);
        case CUT_SCARF: return cloth_scarf(m, c->scarf, o->body, walls, f->step, f->gap + 0.002, f->seed, &o->ask, p);
        case CUT_SEWN: case CUT_STUFFED: break;
    }
    return "cloth sewn in folds does not fall";
}
static Why cut_as(Mem *m, const ClothFalls *o, const RClothFall *f, ClothWalls walls, ClothPattern *p) {
    *p = (ClothPattern){0};
    Why why = first_laid(m, o, f, walls, p);
    if (why) return why;
    bool worn = f->cut.is == CUT_WEAR;
    if (f->rumple > 0.) cloth_rumple(p, f->rumple, f->seed);
    if (f->slack != 0. && !worn) { double k = 1. / (1. + f->slack); for (size_t i = 0; i < p->at.n; i++) AT(p->at, i) = dmul(AT(p->at, i), k); }
    if (f->at.is || (walls.n && !worn)) {
        Xf x = f->at.v;
        if (!f->at.is) {
            // Over the middle of what it falls on, just clear of it.
            D3 lo = d3(MOST, MOST, MOST), hi = d3(-MOST, -MOST, -MOST);
            double under = MOST;
            for (size_t i = 0; i < walls.n; i++) { Box3 b = cloth_wall_box(walls.p[i]); lo = dleast(lo, wide(b.lo)); hi = dmost(hi, wide(b.hi)); }
            for (size_t i = 0; i < p->at.n; i++) under = least(under, AT(p->at, i).c[2]);
            x = (Xf){{{1., 0., 0., (lo.c[0] + hi.c[0]) / 2.}, {0., 1., 0., (lo.c[1] + hi.c[1]) / 2.}, {0., 0., 1., hi.c[2] - under + f->gap + 0.004}}};
        }
        for (size_t i = 0; i < p->at.n; i++) {
            D3 q = AT(p->at, i), to;
            for (int r = 0; r < 3; r++) to.c[r] = x.m[r][0] * q.c[0] + x.m[r][1] * q.c[1] + x.m[r][2] * q.c[2] + x.m[r][3];
            AT(p->at, i) = to;
        }
    }
    for (size_t i = 0; i < f->pin.n; i++) if ((why = cloth_pinned(m, f, &AT(f->pin, i), p))) return why;
    id_set(&p->held);
    cloth_uneven(m, p, f->step * 0.03);
    return NULL;
}
Why cloth_cut(Mem *m, const ClothFalls *o, ClothWalls walls, ClothPattern *out) { return cut_as(m, o, o->f, walls, out); }

// ------------------------------------------------------------------ the fall

ClothRule cloth_rules_of(const RClothFall *f, ClothWalls walls, unsigned threads) {
    return (ClothRule){.on = {.walls = walls, .floored = f->floor.is, .floor = f->floor.is ? f->floor.v : 0., .gap = f->gap, .least = f->least, .apart = f->layers ? least(f->gap * 1.3, f->step * 0.6) : 0., .threads = threads},
        .friction = f->friction, .gravity = 9.81 * f->gravity, .wind = f->wind, .air = f->fabric.air, .time = f->time, .rate = f->cut.is == CUT_WEAR ? 3000. : within(24. / f->step, 1000., 3000.), .easy = f->quick ? 5. : 1.};
}
/// Only its end, with a little longer to come to rest: for a cloth that has fallen as a coarser one.
static void settle(ClothRule *r) {
    r->from = most(r->time - 1., r->time * 0.5);
    r->time = r->from + (r->easy > 1. ? 0.8 : 2.);
}

typedef struct { const ClothFalls *o; ClothWalls walls; ClothRings *way; Mem *mem; } Asker;
static bool host_look(void *of, size_t wall, const D3 *p, float far, double *d, D3 *at, D3 *way) { const Asker *h = of; return cloth_wall_look(h->walls.p[wall], *p, far, d, at, way); }
static bool host_on(void *of) { const Asker *h = of; return !h->o->go_on || h->o->go_on(h->o->ask.of); }
static void host_mark(void *of, const D3 *at, size_t n) {
    Asker *h = of;
    D3s was = {0};
    SIZED(h->mem, was, n);
    copy(was.p, at, n * sizeof *at);
    PUSH(h->mem, *h->way, was);
}
Why cloth_falls(Mem *m, const ClothFalls *o, ClothSewn *b, const ClothRule *r, size_t every, ClothRings *way, ClothFell *fell) {
    Asker h = {o, r->on.walls, way, m};
    ClothBody c = {.n = b->at.n, .at = b->at.p, .n_tris = b->tris.n, .tris = b->tris.p, .n_ties = b->ties.n, .ties = b->ties.p, .n_bends = b->bends.n, .bends = b->bends.p, .mass = b->mass.p, .held = b->held.p,
        .n_seams = b->seams.n, .seams = b->seams.p, .n_tethers = b->tethers.n, .tethers = b->tethers.p, .n_pull = b->pull.n, .pull = b->pull.p, .step = b->step, .air = b->blown ? b->air : 0., .blown = b->blown, .press = b->press, .sink = b->sink, .filled = b->filled};
    ClothRules u = {.of = &h, .look = host_look, .go_on = host_on, .mark = host_mark, .walls = r->on.walls.n, .every = every, .floor = r->on.floor, .gap = r->on.gap, .least = r->on.least, .apart = r->on.apart, .friction = r->friction,
        .gravity = r->gravity, .wind = r->wind, .air = r->air, .time = r->time, .from = r->from, .rate = r->rate, .easy = r->easy, .threads = r->on.threads, .floored = r->on.floored};
    ClothFell f = *fell = cloth_fall(&c, &u);
    switch (f.what) {
        case FELL: return NULL;
        case BURST: return cloth_why(m, "the cloth came apart after %.2f s: %s", f.t, ROOM);
        case TORN: return cloth_why(m, "the cloth came apart after %.2f s: stretched %.1f times its length at (%.3f, %.3f, %.3f). %s", f.t, f.by, f.where.c[0], f.where.c[1], f.where.c[2], ROOM);
        case STOPPED: return "nobody waits for this cloth any longer";
        default: return "this is not a cloth: a place that is not there, or a number that is none";
    }
}

static double longest(const ClothSewn *b) {
    double l = 0.;
    for (size_t i = 0; i < b->ties.n; i++) { const Tie *t = &AT(b->ties, i); l = most(l, dlen(dsub(AT(b->at, t->v[0]), AT(b->at, t->v[1]))) / most(t->rest, b->step * 0.4)); }
    return l;
}
static void put_on(ClothSewn *b, D3s to) { for (size_t i = 0; i < b->at.n; i++) if (!AT(b->held, i)) AT(b->at, i) = AT(to, i); }
/// Lays a cloth out as a coarser one fell: every point goes there from where it was cut, the way that one went, and none through the cloth.
/// One that is caught on itself there is left as it was cut, and falls all the way. `way` (may be NULL): where it was in between.
static bool taken(Mem *mem, ClothSewn *b, ClothRings to, const ClothOn *r, ClothRings *way) {
    if (!to.n) return false;
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    D3s was = COPY_OF(m, b->at), from = {0};
    SIZED(m, from, b->at.n);
    size_t bytes = b->at.n * sizeof(D3);
    if (r->apart > 0.) {
        Apart *a = apart_new(m, b->at.n, b->tris, b->seams, r->apart, b->step, r->threads);
        for (size_t i = 0; i + 1 < to.n; i++) {
            copy(from.p, b->at.p, bytes);
            put_on(b, AT(to, i));
            cloth_gone(b->at, from, a, 30);
            if (way) { D3s now = COPY_OF(mem, b->at); PUSH(mem, *way, now); }
        }
    }
    copy(from.p, b->at.p, bytes);
    put_on(b, AT(to, to.n - 1));
    cloth_out_of(b, r, r->gap, r->least);
    if (!(r->apart > 0.)) { mem_close(&own); return true; }
    Apart *a = apart_new(m, b->at.n, b->tris, b->seams, r->apart, b->step, r->threads);
    cloth_gone(b->at, from, a, 400);
    // What was held up on the way is drawn after the rest by its threads, and the rest back to it.
    Reals w = {0};
    for (size_t i = 0; i < b->at.n; i++) PUSH(m, w, AT(b->held, i) ? 0. : 1. / AT(b->mass, i));
    bool whole = false;
    for (int turn = 0; turn < 200 && !whole; turn++) {
        if (longest(b) < 1.6) { whole = true; break; }
        copy(from.p, b->at.p, bytes);
        for (size_t i = 0; i < b->ties.n; i++) {
            const Tie *t = &AT(b->ties, i);
            uint32_t p = t->v[0], q = t->v[1];
            double s = AT(w, p) + AT(w, q);
            D3 d = dsub(AT(b->at, p), AT(b->at, q));
            double l = dlen(d);
            if (s == 0. || l < t->rest * 1.2) continue;
            D3 by = dmul(d, (t->rest * 1.2 - l) / (s * l));
            AT(b->at, p) = dadd(AT(b->at, p), dmul(by, AT(w, p)));
            AT(b->at, q) = dsub(AT(b->at, q), dmul(by, AT(w, q)));
        }
        (void)apart_start(a, from);
        apart_stop(a, from, b->at);
    }
    if (!whole) { whole = longest(b) < 3.; if (!whole) copy(b->at.p, was.p, bytes); }
    mem_close(&own);
    return whole;
}

/// Where a cloth passes through itself: the middles of the edges that do.
D3s cloth_crossings(Mem *mem, D3s x, Tris tris, double step, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    Tri3s at = {0};
    D3s o = {0};
    for (size_t t = 0; t < tris.n; t++) { Tri v = AT(tris, t); PUSH(m, at, (Tri3){{narrow(AT(x, v.v[0])), narrow(AT(x, v.v[1])), narrow(AT(x, v.v[2]))}}); }
    Bvh tree = bvh_new(m, at, threads);
    Book seen = book_of(m, tris.n * 3);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t a = AT(tris, t).v[k], b = AT(tris, t).v[(k + 1) % 3];
        if (a > b && book_has(&seen, way_key(b, a)) != NOT_ONE) continue;
        *book_at(&seen, way_key(a, b)) = 1;
        // From the middle both ways, so the triangles at the edge's ends are met last if at all.
        D3 p = AT(x, a), q = AT(x, b), d = dsub(q, p);
        if (dlen(d) > step * 4.) continue;
        for (int back = 0; back < 2; back++) {
            Hit h;
            if (!bvh_between(&tree, narrow(dadd(p, dmul(d, back ? 0.98 : 0.02))), narrow(dadd(p, dmul(d, back ? 0.02 : 0.98))), &h)) continue;
            Tri v = AT(tris, h.tri);
            if (h.tri == t || v.v[0] == a || v.v[1] == a || v.v[2] == a || v.v[0] == b || v.v[1] == b || v.v[2] == b) continue;
            PUSH(mem, o, dmul(dadd(p, q), 0.5));
            break;
        }
    }
    mem_close(&own);
    return o;
}

/// A cloth of a quarter of the points, all of them points of `p` where they start.
static ClothPattern thinner(Mem *mem, const ClothPattern *p, const RCut *cut) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    // A point once for each place it has on the flat cloth.
    typedef struct { uint32_t v, next; D2 flat; } Spot;
    LIST(Spot, Spots);
    Spots spots = {0};
    Ids first = {0}, index = {0}, kept = {0}, to = {0};
    V3s at = {0};
    SIZED(m, first, p->at.n);
    SIZED(m, to, p->at.n);
    FILL(first, NOT_ONE);
    FILL(to, NOT_ONE);
    for (size_t t = 0; t < p->tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t v = AT(p->tris, t).v[k], i = AT(first, v);
        D2 f = AT(p->flat, t).p[k];
        while (i != NOT_ONE && memcmp(&AT(spots, i).flat, &f, sizeof f)) i = AT(spots, i).next;
        if (i == NOT_ONE) { i = (uint32_t)spots.n; PUSH(m, spots, (Spot){v, AT(first, v), f}); AT(first, v) = i; PUSH(m, at, narrow(AT(p->at, v))); }
        PUSH(m, index, i);
    }
    ClothPattern o = {.woven = p->woven};
    if (index.n) {
        SIZED(m, kept, index.n);
        kept.n = meshopt_thin(kept.p, &(Thin){.index = index.p, .corners = index.n, .at = at.p->c, .points = at.n, .aim = index.n / 4 / 3 * 3, .error = 3.40282347e38f, .options = THIN_ABSOLUTE | 16});
    }
    for (size_t t = 0; t + 2 < kept.n; t += 3) {
        Tri v;
        Flat3 f;
        for (size_t k = 0; k < 3; k++) {
            Spot s = AT(spots, AT(kept, t + k));
            if (AT(to, s.v) == NOT_ONE) { AT(to, s.v) = (uint32_t)o.at.n; PUSH(mem, o.at, AT(p->at, s.v)); }
            v.v[k] = AT(to, s.v);
            f.p[k] = s.flat;
        }
        PUSH(mem, o.tris, v);
        PUSH(mem, o.flat, f);
    }
    for (size_t i = 0; i < p->held.n; i++) if (AT(to, AT(p->held, i)) != NOT_ONE) PUSH(mem, o.held, AT(to, AT(p->held, i)));
    if (o.held.n > 1) qsort(o.held.p, o.held.n, sizeof *o.held.p, by_id_);
    if (cut->is == CUT_WEAR) {
        o.slack = p->slack;
        for (size_t i = 0; i < p->arms.n; i++) if (AT(to, AT(p->arms, i)) != NOT_ONE) PUSH(mem, o.arms, AT(to, AT(p->arms, i)));
        o.sides = cloth_known(cut->wear->kind) ? cloth_worn_sides(mem, recipe_is(cut->wear->kind, "shawl"), &o) : cloth_cut_sides(mem, o.at, o.tris, o.flat, cut->wear, 0.002, p->slack, o.arms);
        o.sided = true;
    }
    mem_close(&own);
    return o;
}

/// By its place on the flat cloth; a garment's pieces lie elsewhere there, so by where it is worn.
static D3s flat_of(Mem *m, const ClothPattern *p, bool worn) {
    if (worn) return COPY_OF(m, p->at);
    D3s at = {0};
    ZEROED(m, at, p->at.n);
    for (size_t t = 0; t < p->tris.n; t++) for (int k = 0; k < 3; k++) { D2 f = AT(p->flat, t).p[k]; AT(at, AT(p->tris, t).v[k]) = d3(f.c[0], f.c[1], 0.); }
    return at;
}
typedef struct { Tri v; double w[3]; } Share3;
LIST(Share3, Share3s);
static D3 shared(D3s at, const Share3 *s) { D3 o = d3(0., 0., 0.); for (int k = 0; k < 3; k++) o = dadd(o, dmul(AT(at, s->v.v[k]), s->w[k])); return o; }
/// Where each of `own` is on the triangles of `was`. False: one of them is nowhere near.
static bool shares(Mem *m, D3s own, D3s was, Tris tris, unsigned threads, Share3s *out) {
    Tri3s at = {0};
    for (size_t t = 0; t < tris.n; t++) { Tri v = AT(tris, t); PUSH(m, at, (Tri3){{narrow(AT(was, v.v[0])), narrow(AT(was, v.v[1])), narrow(AT(was, v.v[2]))}}); }
    Bvh tree = bvh_new(m, at, threads);
    for (size_t i = 0; i < own.n; i++) {
        Near n;
        Share3 s;
        if (!bvh_nearest(&tree, narrow(AT(own, i)), 1.f, &n)) return false;
        s.v = AT(tris, n.tri);
        cloth_weights(AT(own, i), AT(was, s.v.v[0]), AT(was, s.v.v[1]), AT(was, s.v.v[2]), s.w);
        PUSH(m, *out, s);
    }
    return true;
}
/// The lay of a cloth cut to an outline or a rectangle, for one of half as many threads.
static bool lay_fewer(Mem *m, const RClothFall *f, RClothFall *g, const ClothPattern *fine, D3s own, unsigned threads) {
    if (g->cut.is == CUT_RECT && g->cut.rect.lay.is) {
        double w = g->cut.rect.w, h = g->cut.rect.h;
        size_t n[2], few_n[2];
        ClothPattern few = cloth_rect(m, w, h, g->step, few_n), from = cloth_rect(m, w, h, f->step, n);
        D3s l = g->cut.rect.lay.v, to = {0};
        if (from.at.n != l.n) return false;
        // The place on the fine grid's lay, between its points.
        for (size_t k = 0; k < few.at.n; k++) {
            D3 q = AT(few.at, k);
            double x = q.c[0] / w * (double)n[0], y = q.c[1] / h * (double)n[1];
            size_t i = place(x), j = place(y);
            if (i > n[0] - 1) i = n[0] - 1;
            if (j > n[1] - 1) j = n[1] - 1;
            double u = x - (double)i, v = y - (double)j;
            #define ON(i, j) AT(l, (j) * (n[0] + 1) + (i))
            D3 a = dadd(dmul(ON(i, j), 1. - u), dmul(ON(i + 1, j), u)), b = dadd(dmul(ON(i, j + 1), 1. - u), dmul(ON(i + 1, j + 1), u));
            #undef ON
            PUSH(m, to, dadd(dmul(a, 1. - v), dmul(b, v)));
        }
        g->cut.rect.lay.v = to;
    }
    if (g->cut.is == CUT_SHEET && g->cut.sheet.lay.is) {
        ClothPattern few;
        size_t first;
        Share3s s = {0};
        D3s to = {0};
        if (cloth_outline(m, g->cut.sheet.outer, g->cut.sheet.holes.p, g->cut.sheet.holes.n, g->step, &few, &first) || !shares(m, few.at, own, fine->tris, threads, &s)) return false;
        if (g->cut.sheet.lay.v.n != own.n) return false;
        for (size_t i = 0; i < s.n; i++) PUSH(m, to, shared(g->cut.sheet.lay.v, &AT(s, i)));
        g->cut.sheet.lay.v = to;
    }
    return true;
}

/// Where each point of a cloth comes to lie by a fall of the same cloth of half as many threads each way, an eighth of the work: it does the
/// falling, the fine one only what is too small for it. False where it is not worth it or does not come out.
static bool coarse(Mem *mem, const ClothFalls *o, const RClothFall *f, ClothWalls walls, const ClothPattern *fine, ClothRings *out) {
    *out = (ClothRings){0};
    if (fine->at.n < 2500 || fine->aired) return false;
    RClothFall g = *f;
    g.step = f->step * 2.;
    // A fold takes six threads to go round: in a scarf wound tighter than that they would go through each other, and all of it be for nothing.
    if (f->cut.is == CUT_SCARF && f->cut.scarf->h / (double)f->cut.scarf->folds <= g.step * 6.) return false;
    bool worn = f->cut.is == CUT_WEAR || f->cut.is == CUT_HANG || f->cut.is == CUT_SCARF, good = false;
    unsigned threads = o->ask.threads;
    Mem scratch;
    mem_open(&scratch);
    Mem *m = &scratch;
    D3s own = flat_of(m, fine, worn), was;
    ClothPattern p;
    if (!lay_fewer(m, f, &g, fine, own, threads)) goto done;
    if (worn) p = thinner(m, fine, &f->cut);
    else if (cut_as(m, o, &g, walls, &p)) goto done;
    if (p.at.n < 200) goto done;
    ClothSewn b = cloth_body(m, &p, &f->fabric, g.step, 1.);
    ClothRule r = cloth_rules_of(&g, walls, threads);
    // With room between its layers for what the fine one has there.
    r.on.apart = f->layers ? g.step * 0.3 : 0.;
    if (!cloth_freed(&b, &r.on)) goto done;
    // Where it was on the way, too: the finer one goes the same way down.
    ClothRings way = {0}, more;
    if (coarse(m, o, &g, walls, &p, &more)) { if (taken(m, &b, more, &r.on, &way)) settle(&r); else way.n = 0; }
    was = flat_of(m, &p, worn);
    ClothFell fell;
    if (cloth_falls(m, o, &b, &r, way.n ? 0 : 3, &way, &fell)) goto done;
    PUSH(m, way, b.at);
    if (r.on.apart == 0. && cloth_crossings(m, b.at, b.tris, g.step, threads).n > p.tris.n / 200) goto done;
    Share3s s = {0};
    if (!shares(m, own, was, p.tris, threads, &s)) goto done;
    for (size_t i = 0; i < way.n; i++) {
        D3s at = {0};
        for (size_t v = 0; v < s.n; v++) PUSH(mem, at, shared(AT(way, i), &AT(s, v)));
        PUSH(mem, *out, at);
    }
    good = true;
done:
    mem_close(&scratch);
    return good;
}

// ------------------------------------------------------------------ what it falls on

/// Where a cloth hung on a body can get to: no further from the line it hangs from, or the ring it lies in, than it is long. Nothing outside
/// of that is anything to it.
static Why reach(Mem *m, const ClothFalls *o, D3 out[2], bool *any) {
    const RClothFall *f = o->f;
    *any = false;
    if (f->at.is) for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) if (f->at.v.m[r][c] != (r == c ? 1. : 0.)) return NULL;
    Pose g = rig_stands(m, o->body);
    D3 lo = d3(MOST, MOST, MOST), hi = d3(-MOST, -MOST, -MOST);
    double side, down, up;
    size_t n = 1;
    if (f->cut.is == CUT_HANG) {
        const RHang *h = f->cut.hang;
        bool still = f->wind.c[0] == 0. && f->wind.c[1] == 0. && f->wind.c[2] == 0.;
        n = h->along.n;
        side = 0.45 + h->h * (still ? 0.5 : 1.1) + most(h->w, 1.) * h->flare / 2.;
        down = 0.35 + h->h * 1.1;
        up = 0.25 + (f->wind.c[2] > 0. ? h->h : 0.);
    } else {
        const RScarf *s = f->cut.scarf;
        side = 0.1 + most(s->w, 0.8) * 0.3 + s->h * 0.6;
        down = 0.15 + s->h;
        up = 0.3;
    }
    for (size_t i = 0; i < n; i++) {
        V3 p;
        Why why = o->ask.place(o->ask.of, m, o->body, g, f->cut.is == CUT_HANG ? AT(f->cut.hang->along, i) : f->cut.scarf->at, &p);
        if (why) return why;
        lo = dleast(lo, wide(p));
        hi = dmost(hi, wide(p));
    }
    out[0] = d3(lo.c[0] - side, lo.c[1] - side, lo.c[2] - down);
    out[1] = d3(hi.c[0] + side, hi.c[1] + side, hi.c[2] + up);
    *any = true;
    return NULL;
}
/// The triangles of `mesh` in a box and a little round it.
static Mesh part_in(Mem *m, const Mesh *mesh, const D3 box[2]) {
    static const double ROUND = 0.1;
    Mesh t = mesh_triangulate(m, mesh);
    Flags keep = {0};
    for (size_t f = 0; f < t.corners.n / 3; f++) {
        bool all = true;
        for (int k = 0; k < 3; k++) {
            bool a = false, b = false;
            for (size_t c = 0; c < 3; c++) { double x = (double)AT(t.at, AT(t.corners, f * 3 + c)).c[k]; a |= x > box[0].c[k] - ROUND; b |= x < box[1].c[k] + ROUND; }
            all &= a && b;
        }
        PUSH(m, keep, all);
    }
    return mesh_keep(m, &t, keep);
}
/// Without what is between two legs that are kept apart.
static Mesh cleared(Mem *m, const Mesh *mesh, const LegsBetween *legs) {
    Mesh o = mesh_copy(m, mesh);
    if (!legs) return o;
    const Layer *worn = mesh_layer(&o, "worn");
    bool any = false;
    if (worn && worn->data.kind == OF_U32) for (size_t i = 0; i < worn->data.u32.n && !any; i++) any = AT(worn->data.u32, i) > 0;
    if (any) o = cloth_slit(m, legs, &o, worn->data.u32);
    Flags keep = {0};
    bool gone = false;
    for (size_t t = 0; t < o.corners.n / 3; t++) {
        Tri3 p;
        for (size_t c = 0; c < 3; c++) p.p[c] = AT(o.at, AT(o.corners, t * 3 + c));
        bool is = cloth_across(legs, &p);
        gone |= is;
        PUSH(m, keep, !is);
    }
    if (gone) o = mesh_keep(m, &o, keep);
    cloth_clear(legs, o.at);
    return o;
}

typedef struct { const ClothPattern *p; ClothWalls walls; Reals deep; } Start;
static void starts(void *of, size_t from, size_t to) {
    const Start *s = of;
    for (size_t i = from; i < to; i++) {
        double best = MOST, d;
        D3 at, way;
        for (size_t w = 0; w < s->walls.n; w++) if (cloth_wall_look(s->walls.p[w], AT(s->p->at, i), 0.5f, &d, &at, &way) && order64(d, best) < 0) best = d;
        AT(s->deep, i) = best;
    }
}
static void find(Mem *m, ClothSaid *s, bool bad, const char *message, const char *fix) { PUSH(m, s->findings, (ClothFinding){message, fix, bad}); }
/// Cloth already fine enough is not mended by more points, which only take longer.
static const char *by_step(Mem *m, const RClothFall *f) {
    return f->step > 0.006 ? cloth_why(m, "step=%s (how far its threads are apart; now %s)", solid_real(m, round(f->step * 700.) / 1e3), solid_real(m, f->step)) : "lay it higher or with more room";
}
/// A garment goes into the body where it has no room, which more points do not give it: the next wider way to cut it.
static const char *by_room(Mem *m, const RClothFall *f) {
    const RWear *w = f->cut.is == CUT_WEAR ? f->cut.wear : NULL;
    if (!w) return cloth_why(m, "%s, or bevel the sharp edge under it", by_step(m, f));
    for (size_t i = 0; w->fit && i + 1 < 5; i++) if (order64(cloth_FITS[i].fit.spare, w->fit->spare) == 0)
        return cloth_why(m, "more room: fit=\"%s\" (now \"%s\")", cloth_FITS[i + 1].name, cloth_FITS[i].name);
    return cloth_why(m, "more room: ease=%s (now %s), or less under it", solid_real(m, round(w->ease * 1500. + 2.) / 1e3), solid_real(m, round(w->ease * 1e3) / 1e3));
}
static const char *its_name(Mem *m, const RClothFall *f) { return f->cut.is == CUT_WEAR && f->cut.wear->kind.n ? cloth_why(m, "the cloth of the %.*s", (int)f->cut.wear->kind.n, f->cut.wear->kind.p) : "the cloth"; }
static double told(double x, double k) { return round(x * k) / k; }
static int by_real(const void *a, const void *b) { return order64(*(const double *)a, *(const double *)b); }

static bool same_place(D3s a, D3s b) {
    bool same = true;
    for (size_t i = 0; i < a.n && same; i++) for (int k = 0; k < 3; k++) same &= AT(a, i).c[k] == AT(b, i).c[k];
    return same;
}

/// What holds a garment lies on the body, not in it.
static void held_out(const RClothFall *f, ClothWalls walls, ClothPattern *p) {
    for (size_t i = 0; i < p->held.n; i++) {
        D3 *q = &AT(p->at, AT(p->held, i)), at, way;
        double d;
        for (size_t k = 0; k < walls.n; k++) if (cloth_wall_look(walls.p[k], *q, 0.03f, &d, &at, &way) && d < f->least) *q = dadd(*q, dmul(way, f->least - d));
    }
}
/// A cloth that has fallen touched up, and what is told of it. `m` is for what is needed meanwhile, `mem` for what comes out.
void cloth_touched(Mem *m, Mem *mem, const ClothFalls *o, ClothWalls walls, const ClothPattern *cut, const ClothSewn *body, const ClothRule *rule, const ClothFell *how, ClothFallen *out) {
    const RClothFall *f = o->f;
    const RWear *w = f->cut.is == CUT_WEAR ? f->cut.wear : NULL;
    const unsigned threads = o->ask.threads;
    const ClothRule r = *rule;
    const ClothFell fell = *how;
    ClothPattern p = *cut;
    ClothSewn b = *body;
    // How far its threads are pulled, before the last touch: that slides the points of an uneven grid along the cloth.
    Reals long_ = {0};
    D3 tight = {{0., 0., 0.}}, cut_at = tight;
    double longest = -1.;
    for (size_t i = 0; i < b.ties.n; i++) {
        const Tie *t = &AT(b.ties, i);
        if (!(t->k >= f->fabric.stretch * (p.woven ? 0.8 : 0.4))) continue;
        const D3 a = AT(b.at, t->v[0]), z = AT(b.at, t->v[1]);
        const double by = dlen(dsub(a, z)) / t->rest - 1.;
        PUSH(m, long_, by);
        if (by > longest) { longest = by; tight = dmul(dadd(a, z), 0.5); }
    }
    if (long_.n > 1) qsort(long_.p, long_.n, sizeof *long_.p, by_real);
    double stretch = (long_.n ? AT(long_, long_.n * 19 / 20) : 0.) * 100.;
    // ---- a last touch: creases too narrow for its grid faired out, then clear of everything, and never through itself on the way
    size_t n = b.at.n;
    Apart *self = r.on.apart > 0. ? apart_new(m, n, b.tris, b.seams, r.on.apart, f->step, threads) : NULL;
    const D3s laid = COPY_OF(m, b.at);
    D3s was = {0}, to = {0};
    SIZED(m, was, n);
    SIZED(m, to, n);
    // A garment keeps the folds it fell in: they are its look.
    if (p.aired) {
        Flags free_ = {0};
        for (size_t i = 0; i < n; i++) {
            bool is = true;
            for (size_t k = 0; k < walls.n && is; k++) { double d; D3 at, out_; is = !cloth_wall_look(walls.p[k], AT(b.at, i), 0.03f, &d, &at, &out_) || d > f->gap * 2.; }
            PUSH(m, free_, is && (!f->floor.is || AT(b.at, i).c[2] - f->floor.v > f->gap * 2.));
        }
        copy(was.p, b.at.p, n * sizeof(D3));
        b.at = cloth_even(m, &b, 0.35, free_);
        cloth_gone(b.at, was, self, 40);
    } else if (!w) cloth_fair(b.at, &p, b.held, FAIR, self);
    // What lies on a body is moved off it and what lies on that off that, by turns.
    for (int turn = 0; turn < 4; turn++) {
        copy(was.p, b.at.p, n * sizeof(D3));
        cloth_out_of(&b, &r.on, f->gap - 0.0005, f->least - 0.0003);
        if (same_place(b.at, was)) break;
        copy(to.p, b.at.p, n * sizeof(D3));
        cloth_gone(b.at, was, self, 40);
        if (same_place(b.at, to)) break;
        // It is in the way of itself: that gives way too.
        if (self) {
            Reals light = {0};
            for (size_t i = 0; i < n; i++) PUSH(m, light, AT(b.held, i) ? 0. : 1.);
            for (int i = 0; i < 6; i++) { copy(was.p, b.at.p, n * sizeof(D3)); (void)apart_start(self, was); apart_push(self, was, b.at, light, 0.); apart_stop(self, was, b.at); }
        }
    }
    D3 deep;
    double inside = cloth_put_back(&b, laid, &r.on, self, cloth_inside(&b, b.at, &r.on, &deep, 0., NULL), &deep);
    const Pierceds cuts = apart_through(m, apart_new(m, n, b.tris, b.seams, 1e-3, f->step, threads), b.at);
    size_t crossings = cuts.n;
    if (crossings) { const Tri c = AT(b.tris, cuts.p[crossings / 2].tri); cut_at = dmul(dadd(dadd(AT(b.at, c.v[0]), AT(b.at, c.v[1])), AT(b.at, c.v[2])), 1. / 3.); }
    p.at = b.at;
    if (w && w->vee) cloth_vee(m, &p);
    ClothSaid said = {.points = p.at.n, .seconds = told(fell.seconds, 100.), .settled = fell.speed[1] < 0.03, .speed_mm = told(fell.speed[1] * 1e3, 10.), .stretch = told(stretch, 10.), .inside_mm = told(inside * 1e3, 10.), .crossings = crossings};
    // The wide folds of a cloak turn in the air for a long while yet, a few cm a second, and no fall is long enough: it is said with its speed, and
    // is a finding only when it still falls.
    const double slow = f->cut.is == CUT_HANG && f->cut.hang->flare >= 1. ? 0.1 : 0.03;
    if (fell.speed[1] >= slow && !f->quick && f->wind.c[0] == 0. && f->wind.c[1] == 0. && f->wind.c[2] == 0.)
        find(mem, &said, false, cloth_why(mem, "the cloth still moves at %.0f mm a second after %.1f s", fell.speed[1] * 1e3, fell.seconds), cloth_why(mem, "give it more time: time=%s", solid_real(m, f->time * 2.)));
    // What is blown up is meant to be tight.
    if (stretch > (p.aired ? 14. : 6.)) find(mem, &said, false, cloth_why(mem, "the cloth is stretched %.0f%%, the most at (%.2f, %.2f, %.2f)", stretch, tight.c[0], tight.c[1], tight.c[2]), "it is held too far apart, or pulled over something larger than it: cut it larger");
    if (inside > TOO_DEEP) find(mem, &said, true, cloth_why(mem, "%s goes %.1f mm inside what it lies on, at (%.2f, %.2f, %.2f)", its_name(m, f), inside * 1e3, deep.c[0], deep.c[1], deep.c[2]), by_room(mem, f));
    if (crossings > p.tris.n / 100) {
        const RScarf *s = f->cut.is == CUT_SCARF ? f->cut.scarf : NULL;
        uint32_t folds = s ? high_of(high_of(s->folds, 2) - 1, 1) : 0;
        find(mem, &said, false, cloth_why(mem, "the cloth passes through itself in %zu places, one at (%.2f, %.2f, %.2f)", crossings, cut_at.c[0], cut_at.c[1], cut_at.c[2]), s ? cloth_why(mem, "more room (w=%.2f) or fewer folds (folds=%u)", most(s->w, 0.6) * 1.15, folds) : cloth_why(mem, "lay it with more room, or %s", by_step(m, f)));
    }
    // As exact as the file it is kept in, so what is read again makes the same bytes.
    for (size_t t = 0; t < p.flat.n; t++) for (int c = 0; c < 3; c++) for (int k = 0; k < 2; k++) { double *x = &AT(p.flat, t).p[c].c[k]; *x = (double)(float)*x; }
    // Out of what is thrown away.
    ClothLines lines = {0};
    for (size_t i = 0; i < p.lines.n; i++) { ClothLine l = AT(p.lines, i); l.v = COPY_OF(mem, l.v); PUSH(mem, lines, l); }
    ClothSlack *slack = NULL;
    if (p.slack) { slack = ONE(mem, ClothSlack); *slack = *p.slack; slack->limbs = COPY_OF(mem, p.slack->limbs); }
    // What only the fall needed is not told on: how long its sides were cut, how much air it holds, which way its threads run.
    *out = (ClothFallen){.pattern = {.at = COPY_OF(mem, p.at), .tris = COPY_OF(mem, p.tris), .flat = COPY_OF(mem, p.flat), .held = COPY_OF(mem, p.held), .aired = p.aired,
        .lines = lines, .arms = COPY_OF(mem, p.arms), .slack = slack, .faces = COPY_OF(mem, p.faces)}, .said = said};
}
/// `on`: what of all it falls on is in its reach, `within_` (NULL: all of it).
static Why land(Mem *mem, const ClothFalls *o, const Mesh *on, const D3 *within_, ClothFallen *out) {
    const RClothFall *f = o->f;
    const RWear *w = f->cut.is == CUT_WEAR ? f->cut.wear : NULL;
    unsigned threads = o->ask.threads;
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    Why why = NULL;
    // A body is several skins, one in the other where the head comes out of the neck, and armour many thin plates over each other, which cloth
    // could get between: one skin round all of it.
    LIST(ClothWall *, Walls);
    Walls list = {0};
    for (size_t i = 0; i < o->n; i++) {
        Mesh part = cleared(m, &on[i], o->legs), round_;
        if (o->worn[i]) {
            if ((why = cloth_wrapped(m, &part, o->worn[i] == 2 ? POCKET : 0., within_, NULL, threads, &round_))) goto done;
            part = round_;
        }
        bool less = within_ && !o->worn[i] && part.corners.n / 3 < o->on[i].corners.n - 2 * faces_of(&o->on[i]);
        PUSH(m, list, less ? cloth_wall_part(m, &part, &o->on[i], threads) : cloth_wall(m, &part, threads));
    }
    if (w) {
        ClothRings rims;
        Mesh worn = cloth_worn_on(m, w, o->body, o->whole, threads), body = cloth_ended(m, &worn, &rims, threads), skin;
        if (!faces_of(&body)) { why = "what it is worn on has no skin"; goto done; }
        body = cleared(m, &body, o->legs);
        if ((why = cloth_wrapped(m, &body, 0., NULL, o->legs, threads, &skin))) goto done;
        ClothWall *wall = cloth_wall(m, &skin, threads);
        *cloth_wall_ends(wall) = rims;
        PUSH(m, list, wall);
    }
    ClothWalls walls = {list.p, list.n};
    ClothPattern p;
    if ((why = cut_as(m, o, f, walls, &p))) goto done;
    if (p.at.n > 60000) { why = cloth_why(m, "%zu points is more than cloth is worked with (60,000): use a larger step than %s m", p.at.n, solid_real(m, f->step)); goto done; }
    // Where it starts inside something it would be thrown out of it.
    if (f->at.is) {
        Start s = {.p = &p, .walls = walls};
        SIZED(m, s.deep, p.at.n);
        share(p.at.n, 256, threads, starts, &s);
        for (size_t i = 0; i < p.held.n; i++) AT(s.deep, AT(p.held, i)) = MOST;
        if (p.at.n) {
            uint32_t at = nearest_of(s.deep);
            double d = AT(s.deep, at);
            D3 q = AT(p.at, at);
            if (d < -0.03) { why = cloth_why(m, "the cloth starts %.1f cm inside what it falls on, at (%.3f, %.3f, %.3f): start it higher, or leave `at` out", -d * 100., q.c[0], q.c[1], q.c[2]); goto done; }
        }
    }
    if (w) held_out(f, walls, &p);
    ClothSewn b = cloth_body(m, &p, &f->fabric, f->step, 1.);
    ClothRule r = cloth_rules_of(f, walls, threads);
    (void)cloth_freed(&b, &r.on);
    ClothRings way, none = {0};
    bool fewer = coarse(m, o, f, walls, &p, &way);
    // Cloth cut across its threads draws out as it hangs: a hem that comes lower than it was asked for is levelled, as a dressmaker does once the
    // dress has hung.
    if (w && fewer && way.n) {
        Reals low = {0};
        RWear less = *w;
        double want, more;
        const D3s hung = AT(way, way.n - 1);
        for (size_t i = 0; i < p.lines.n; i++) if (!strcmp(AT(p.lines, i).name, "hem")) for (size_t k = 0; k < AT(p.lines, i).v.n; k++) PUSH(m, low, AT(hung, AT(AT(p.lines, i).v, k)).c[2]);
        if (low.n > 1) qsort(low.p, low.n, sizeof *low.p, by_real);
        less.leg = w->leg - 0.05;
        if (low.n && cloth_hem_of(m, w, o->body, &o->ask, &want) && cloth_hem_of(m, &less, o->body, &o->ask, &more)) {
            const double over = want - AT(low, low.n / 20);
            if (over > 0.015 && more > want) {
                RClothFall g = *f;
                less.leg = w->leg - least(over / (more - want) * 0.05, w->leg * 0.3);
                g.cut.wear = &less;
                if ((why = cut_as(m, o, &g, walls, &p))) goto done;
                held_out(f, walls, &p);
                b = cloth_body(m, &p, &f->fabric, f->step, 1.);
                (void)cloth_freed(&b, &r.on);
                fewer = coarse(m, o, &g, walls, &p, &way);
            }
        }
    }
    if (fewer && taken(m, &b, way, &r.on, NULL)) settle(&r);
    ClothFell fell;
    if ((why = cloth_falls(m, o, &b, &r, 0, &none, &fell))) goto done;
    cloth_touched(m, mem, o, walls, &p, &b, &r, &fell, out);
done:
    if (why) why = cloth_why(mem, "%s", why);
    mem_close(&own);
    return why;
}

Why cloth_fallen(Mem *mem, const ClothFalls *o, ClothFallen *out) {
    *out = (ClothFallen){0};
    if (o->f->cut.is == CUT_STUFFED) return cloth_stuffed(mem, o, out);
    bool hung = o->f->cut.is == CUT_HANG || o->f->cut.is == CUT_SCARF, any = false;
    D3 box[2];
    if (hung && o->body) { Why why = reach(mem, o, box, &any); if (why) return why; }
    if (!any) return land(mem, o, o->on, NULL, out);
    // What a change elsewhere on the body leaves as it was, it need not fall for again.
    Mem own;
    mem_open(&own);
    LIST(Mesh, Meshes);
    Meshes on = {0};
    for (size_t i = 0; i < o->n; i++) { Mesh part = part_in(&own, &o->on[i], box); PUSH(&own, on, part); }
    Why why = land(mem, o, on.p, box, out);
    mem_close(&own);
    if (why) return why;
    // One that slipped off and went on falling meets what is below.
    for (size_t i = 0; i < out->pattern.at.n; i++) for (int k = 0; k < 3; k++) { double x = AT(out->pattern.at, i).c[k]; if (x < box[0].c[k] || x > box[1].c[k]) return land(mem, o, o->on, NULL, out); }
    return NULL;
}
