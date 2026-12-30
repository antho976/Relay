// src/forge/loose.rs in C: what is laid on another thing with nothing to hold it: a band with no nail in it, a plate with no rivet. A
// picture shows that at once and nobody can say what is wrong with it.
#include <float.h>
#include "forge/in.h"
#include "forge/spots.h"
#include "mesh/bvh.h"

typedef struct { bool is; V3 lo, hi; float long_, thick; } One;
/// The mesh by its parts: the faces of each.
typedef struct { Mem *m; const Mesh *mesh; const RParts *parts; Whichs *faces; const Ids *part; One *all; unsigned threads; } Lies;
#define MAT(l, i) (int)(l)->parts->p[i].mat.n, (l)->parts->p[i].mat.p

static Tri3 tri_of(const Mesh *m, size_t f) { uint32_t at = AT(m->from, f); Tri3 t; for (uint32_t k = 0; k < 3; k++) t.p[k] = AT(m->at, AT(m->corners, at + k)); return t; }
static V3 across(const Tri3 *t) { return cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])); }
static V3 middle(const Tri3 *t) { return mul(add(add(t->p[0], t->p[1]), t->p[2]), 1.f / 3.f); }
static size_t first_of(const Lies *l, size_t i) { return l->faces[i].n ? l->faces[i].p[0] : SIZE_MAX; }

/// Whether it is there to hold others, or comes with what holds it.
static bool holds(const RShape *s) {
    const RForged *f = forge_of(s);
    if (f && (f->what.is == FORGED_THING_FITTING || f->what.is == FORGED_THING_GAUGE)) return true;
    if (s->is != SHAPE_SOLID) return false;
    const RSolid *b = s->solid;
    if (b->is == SOLID_MOVED) return holds(&b->moved.of);
    if (b->is != SOLID_MODEL) return false;
    const ROp *o = b->model;
    if (o->is == OP_FASTEN || o->is == OP_STUDS || o->is == OP_TIED) return true;
    if (o->is == OP_COPIES) for (size_t i = 0; i < o->copies.of.n; i++) if (holds(&o->copies.of.p[i])) return true;
    return false;
}
static bool fastens(const RShape *s) {
    for (; s->is == SHAPE_SOLID; s = &s->solid->moved.of) {
        const RSolid *b = s->solid;
        if (b->is == SOLID_MODEL) return b->model->is == OP_FASTEN && !IS(b->model->fasten.kind, "stitches") && !IS(b->model->fasten.kind, "weld");
        if (b->is != SOLID_MOVED) return false;
    }
    return false;
}
/// Metal goes by its name: what is glued, painted or grown needs no nail.
static bool metal(Text name) {
    static const char *const ALL[] = {"iron", "steel", "brass", "bronze", "copper", "metal", "gilt"};
    for (size_t w = 0; w < COUNT(ALL); w++) {
        size_t n = strlen(ALL[w]);
        for (size_t i = 0; i + n <= name.n; i++) { size_t k = 0; while (k < n) { char c = name.p[i + k]; if ((c >= 'A' && c <= 'Z' ? c + 32 : c) != ALL[w][k]) break; k++; } if (k == n) return true; }
    }
    return false;
}

// ---- a screw or a rivet that another part was put half over: nobody could have driven it there
typedef struct { uint32_t part; float area; } Inside;
LIST(Inside, Insides);
typedef struct { bool is; float area; V3 at; size_t face; Insides in; } Head;
LIST(Head, Heads);
/// What nearly all of them stand in is what they hold.
static bool held(const Heads *heads, uint32_t part) { size_t n = 0; EACH(Head, h, *heads) for (size_t i = 0; i < h.in.n; i++) if (h.in.p[i].part == part && h.in.p[i].area > h.area * 0.04f) n++; return n * 5 > heads->n * 3; }

static void buried(const Lies *l, ForgeLooks *out) {
    Mem *m = l->m; const RParts *parts = l->parts; Whichs mine = {0}, rest = {0};
    for (size_t i = 0; i < parts->n; i++) if (l->faces[i].n && fastens(&parts->p[i].shape)) PUSH(m, mine, i);
    if (!mine.n) return;
    for (size_t j = 0, k = 0; j < parts->n; j++) if (k < mine.n && mine.p[k] == j) k++; else APPEND(rest, l->faces[j]);
    Bvh tree = bvh_new(m, EACH_OF(Tri3s, f, rest, tri_of(l->mesh, f)), l->threads);
    EACH(size_t, i, mine) {
        // Its heads, each a piece by the places it has.
        Whichs faces = l->faces[i]; SpotsOf at = spots_new(m, faces.n * 3); Ids up = {0};
        EACH(size_t, f, faces) {
            Tri3 t = tri_of(l->mesh, f); uint32_t id[3];
            for (int k = 0; k < 3; k++) { id[k] = spots_put(m, &at, t.p[k]); if (id[k] == up.n) PUSH(m, up, id[k]); }
            spots_join(up, id[0], id[1]);
            spots_join(up, id[0], id[2]);
        }
        // Of each: how large, where, and how much of it is inside of which part.
        Heads by = {0}, heads = {0}; SIZED(m, by, up.n);
        EACH(size_t, f, faces) {
            Tri3 t = tri_of(l->mesh, f); V3 n = across(&t), mid = middle(&t); float area = len(n);
            if (area < 1e-12f) continue;
            Head *h = &AT(by, spots_root(up, spots_seek(&at, t.p[0])));
            if (!h->is) { h->is = true; h->face = f; }
            h->area += area;
            h->at = add(h->at, mul(mid, area));
            // Out from there the first thing met is met from within.
            V3 way = mul(n, 1.f / area); Hit hit;
            if (!bvh_ray(&tree, add(mid, mul(way, 1e-5f)), way, 0.02f, &hit) || !(dot(across(&AT(tree.tris, hit.tri)), way) > 0.f)) continue;
            uint32_t part = AT(*l->part, AT(rest, hit.tri)); size_t k = 0;
            while (k < h->in.n && h->in.p[k].part != part) k++;
            if (k == h->in.n) PUSH(m, h->in, (Inside){part, 0.f});
            h->in.p[k].area += area;
        }
        EACH(Head, h, by) if (h.is) PUSH(m, heads, h);
        if (heads.n < 3) continue;
        EACH(Head, h, heads) {
            // The most, the last part among equals.
            const Inside *best = NULL;
            for (size_t k = 0; k < h.in.n; k++) {
                const Inside *x = &h.in.p[k];
                if (!(x->area > h.area * 0.08f) || held(&heads, x->part)) continue;
                if (!best || rank(x->area) > rank(best->area) || (rank(x->area) == rank(best->area) && x->part > best->part)) best = x;
            }
            if (!best) continue;
            V3 p = mul(h.at, 1.f / h.area); const char *of = best->part < parts->n ? parts->p[best->part].mat.p : "part"; int n = best->part < parts->n ? (int)parts->p[best->part].mat.n : 4;
            const char *said = solid_why(m, "a fastening of %.*s at (%.3f, %.3f, %.3f) is under the %.*s put over it: nobody could drive it there", MAT(l, i), (double)X(p), (double)Y(p), (double)Z(p), n, of);
            PUSH(m, *out, ((ForgeLook){"buried", said, "move that part clear of it, or say where they go: forge.fasten(.., at=[(x, y, z), ..])", h.face}));
            return;
        }
    }
}

// ---- what is so thin and lies on a small flat face is a mark on it, and a mark sits in the middle. One alone may be meant where it is;
// three of them off by as much are a row of keys whose letters slid
typedef struct { V2 c[3]; } Span;
typedef struct { size_t part, under; float by; } Slid;
LIST(Slid, Slids);
static float breadth(V2 s) { return Y(s) - X(s); }
static Span spread(const Lies *l, size_t part, const V3 ways[3]) {
    Span o; for (int k = 0; k < 3; k++) o.c[k] = v2(FLT_MAX, -FLT_MAX);
    EACH(size_t, f, l->faces[part]) { Tri3 t = tri_of(l->mesh, f); for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) { float d = dot(t.p[c], ways[k]); o.c[k] = v2(leastf(X(o.c[k]), d), mostf(Y(o.c[k]), d)); } }
    return o;
}
static bool same_text(Text a, Text b) { return a.n == b.n && !memcmp(a.p, b.p, a.n); }
static void astray(const Lies *l, ForgeLooks *out) {
    Mem *m = l->m; const RParts *parts = l->parts; Slids all = {0};
    if (parts->n > 4000) return;
    for (size_t i = 0; i < parts->n; i++) {
        const One *o = &l->all[i];
        if (!o->is || len(sub(o->hi, o->lo)) > 0.08f || l->faces[i].n < 8 || forge_of(&parts->p[i].shape)) continue;
        // Its own flat side: the way most of it looks.
        V3 n = v3(0.f, 0.f, 0.f); float most = 0.f;
        EACH(size_t, f, l->faces[i]) { Tri3 t = tri_of(l->mesh, f); V3 c = across(&t); if (len(c) > most) { n = unit(c); most = len(c); } }
        V3 x = unit(cross(n, fabsf(Z(n)) < 0.9f ? AXIS_Z : AXIS_X)), ways[3] = {x, cross(n, x), n};
        Span a = spread(l, i, ways), b = a; bool has = false;
        if (breadth(a.c[2]) > mostf(breadth(a.c[0]), breadth(a.c[1])) * 0.16f) continue;
        // The smallest thing it lies on.
        size_t j = 0;
        for (size_t k = 0; k < parts->n; k++) {
            const One *q = &l->all[k]; bool meets = q->is && k != i && !same_text(parts->p[k].mat, parts->p[i].mat);
            for (int c = 0; meets && c < 3; c++) meets = o->lo.c[c] - 5e-4f <= q->hi.c[c] && q->lo.c[c] - 5e-4f <= o->hi.c[c];
            if (!meets) continue;
            Span s = spread(l, k, ways); V2 u = a.c[2], v = s.c[2];
            if (!(leastf(fabsf(X(u) - Y(v)), fabsf(Y(u) - X(v))) < 6e-4f || (X(u) < Y(v) && Y(u) > Y(v)))) continue;
            if (!has || rank(breadth(s.c[0]) * breadth(s.c[1])) < rank(breadth(b.c[0]) * breadth(b.c[1]))) { b = s; j = k; has = true; }
        }
        if (!has) continue;
        float size = leastf(breadth(b.c[0]), breadth(b.c[1])), tall = mostf(breadth(a.c[0]), breadth(a.c[1])), as = tall / size;
        // As large as a mark of it would be, on something about as broad as long.
        if (!(as >= 0.3f && as < 1.2f) || mostf(breadth(b.c[0]), breadth(b.c[1])) > size * 1.6f) continue;
        #define OFF(k) ((X(a.c[k]) + Y(a.c[k]) - X(b.c[k]) - Y(b.c[k])) / 2.f)
        float off = hypotf(OFF(0), OFF(1));
        #undef OFF
        if (off < size * 0.15f) continue;
        PUSH(m, all, ((Slid){i, j, off}));
    }
    // A row is off by as much, each of it: what hangs here and there along straps is no row.
    size_t many = 0, k = 0;
    for (; k < all.n; k++) {
        many = 0;
        for (size_t i = k; i < all.n; i++) many += fabsf(all.p[i].by - all.p[k].by) < all.p[k].by * 0.25f;
        if (many >= 3) break;
    }
    if (many < 3) return;
    const size_t at = all.p[k].part, under = all.p[k].under; const float by = all.p[k].by;
    const char *said = solid_why(m, "the %.*s sits %.1f mm off the middle of the %.*s it lies on (%zu such)", MAT(l, at), (double)(by * 1000.f), MAT(l, under), many);
    PUSH(m, *out, ((ForgeLook){"off_centre", said, "put both at the same place: solid.text(.., mid=True) has its middle at `at`, not its foot", first_of(l, at)}));
}

// ---- ends that miss what they were drawn to: a bail that stops beside its hole, a strap laid against a lug. One that ends far from all
// is an aerial, a hook or a tassel, and right
/// A line something was drawn along: its points, half its thickness at each end, and whether it is a flat band.
typedef struct { size_t of; V3s pts; float half[2]; bool flat; } Drawn;
LIST(Drawn, Drawns);
/// A place in the order of all numbers, as the Rust's `total_cmp`.
static int64_t drank(double x) { int64_t b; memcpy(&b, &x, 8); return b ^ (int64_t)((uint64_t)(b >> 63) >> 1); }
static V3 put(const Xf *xf, D3 p) { return xf_point(xf, v3((float)p.c[0], (float)p.c[1], (float)p.c[2])); }
static void drawn(Mem *m, size_t of, const RShape *s, const Xf *xf, Drawns *out) {
    float k = len(sub(xf_point(xf, AXIS_X), xf_point(xf, v3(0.f, 0.f, 0.f))));
    if (s->is == SHAPE_TUBE) {
        const RShapeTube *t = &s->tube;
        if (t->closed || t->pts.n < 2 || !t->radii.n) return;
        PUSH(m, *out, ((Drawn){of, EACH_OF(V3s, p, t->pts, put(xf, p)), {(float)t->radii.p[0] * k, (float)LAST(t->radii) * k}, false}));
    } else if (s->is == SHAPE_BOX) {
        // A strip as thin as paper and long is a ribbon or a tape, though a box was asked for.
        const D3 size = s->box.size; int o[3] = {0, 1, 2};
        for (int i = 1; i < 3; i++) for (int j = i; j > 0 && drank(size.c[o[j]]) > drank(size.c[o[j - 1]]); j--) { int was = o[j]; o[j] = o[j - 1]; o[j - 1] = was; }
        double l = size.c[o[0]], w = size.c[o[1]], t = size.c[o[2]];
        if (!(t < 0.0012 && l > w * 6. && w > t * 5.)) return;
        static const double ENDS[5] = {-1., -0.5, 0., 0.5, 1.}; float half = (float)(t / 2.) * k;
        PUSH(m, *out, ((Drawn){of, LINE(5, i, ({ D3 p = {{0., 0., 0.}}; p.c[o[0]] = ENDS[i] * l / 2.; put(xf, p); })), {half, half}, true}));
    } else if (s->is == SHAPE_SOLID) {
        const RSolid *b = s->solid;
        if (b->is == SOLID_MOVED) { Xf to = xf_after(xf, &b->moved.xf); drawn(m, of, &b->moved.of, &to, out); return; }
        if (b->is != SOLID_MODEL) return;
        const ROp *op = b->model;
        if (op->is == OP_COPIES) {
            const ROpCopies *c = &op->copies;
            if (c->at.n > 64) return;
            for (size_t i = 0; i < c->at.n; i++) if (c->at.p[i].a < c->of.n) { Xf to = xf_after(xf, &c->at.p[i].b); drawn(m, of, &c->of.p[c->at.p[i].a], &to, out); }
        } else if (op->is == OP_SWEEP) {
            const RSweep *w = &op->sweep; float size[2][2];
            if (w->closed || w->path.n < 2 || !w->sections.n) return;
            for (int e = 0; e < 2; e++) for (int a = 0; a < 2; a++) {
                D2s sec = e ? LAST(w->sections) : w->sections.p[0]; double lo = DBL_MAX, hi = -DBL_MAX;
                for (size_t i = 0; i < sec.n; i++) { lo = least(lo, sec.p[i].c[a]); hi = most(hi, sec.p[i].c[a]); }
                size[e][a] = (float)((hi - lo) / 2. * (w->scale.n ? (e ? LAST(w->scale) : w->scale.p[0]).c[a] : 1.)) * k;
            }
            PUSH(m, *out, ((Drawn){of, EACH_OF(V3s, p, w->path, put(xf, p)), {leastf(size[0][0], size[0][1]), leastf(size[1][0], size[1][1])}, mostf(size[0][0], size[0][1]) > 4.f * leastf(size[0][0], size[0][1])}));
        }
    }
}

static void ends(const Lies *l, ForgeLooks *out) {
    Mem *m = l->m; const RParts *parts = l->parts; Drawns all = {0};
    for (size_t i = 0; i < parts->n; i++) drawn(m, i, &parts->p[i].shape, &parts->p[i].xf, &all);
    // Hair, straw and leaves are not held one by one.
    if (!all.n || all.n > 200) return;
    Bvh *trees = NULL; size_t room = 0; trees = mem_grow(m, trees, &room, parts->n, sizeof *trees);
    for (size_t i = 0; i < parts->n; i++) if (l->faces[i].n) {
        Tri3s t = {0};
        EACH(size_t, f, l->faces[i]) { uint32_t a = AT(l->mesh->from, f), b = AT(l->mesh->from, f + 1); for (uint32_t k = a + 1; k + 1 < b; k++) PUSH(m, t, ((Tri3){{AT(l->mesh->at, AT(l->mesh->corners, a)), AT(l->mesh->at, AT(l->mesh->corners, k)), AT(l->mesh->at, AT(l->mesh->corners, k + 1))}})); }
        trees[i] = bvh_new(m, t, l->threads);
    }
    size_t many = 0, first = 0; const char *said = NULL; V3 where = v3(0.f, 0.f, 0.f);
    const V3 aside = v3(0.31f, 0.27f, 0.91f), way = unit(aside);
    EACH(Drawn, d, all) {
        float long_ = -0.f;
        for (size_t i = 1; i < d.pts.n; i++) long_ += len(sub(d.pts.p[i], d.pts.p[i - 1]));
        for (int e = 0; e < 2; e++) {
            float half = d.half[e];
            if (long_ < half * 16.f || half < 2e-4f) continue;
            V3s line = AGAIN(d.pts); if (e) ROUND_AGAIN(line);
            // Its last stretch, as long as it is thick four times over: what that goes into or lies against.
            float near = withinf(half * 8.f, 0.006f, 0.03f), gone = 0.f, best = 0.f; V3s some = {0}; size_t on = SIZE_MAX; bool is_held = false;
            PUSH(m, some, line.p[0]);
            for (size_t i = 1; i < line.n; i++) {
                V3 a = line.p[i - 1], by = sub(line.p[i], a); float n = len(by);
                if (gone > half * 5.f || n < 1e-7f) break;
                for (int k = 1; k <= 4; k++) { float t = n * (float)k / 4.f; if (gone + t < half * 5.f) PUSH(m, some, add(a, mul(by, t / n))); }
                gone += n;
            }
            for (size_t j = 0; j < parts->n && !is_held; j++) {
                if (j == d.of || !l->faces[j].n) continue;
                const Bvh *t = &trees[j];
                EACH(V3, p, some) {
                    Near q; Hit h;
                    if (!bvh_nearest(t, p, near + half, &q)) continue;
                    bool inside = bvh_ray(t, p, way, 10.f, &h) && dot(across(&AT(t->tris, h.tri)), aside) > 0.f;
                    // A bar holds where it goes in or lies on; a band only where it goes in, or where there is something to hold it.
                    if ((inside && (!d.flat || q.d > half * 2.f)) || (!d.flat && q.d < half * 1.25f) || (q.d < half * 2.5f && holds(&parts->p[j].shape))) is_held = true;
                    if (on == SIZE_MAX || q.d < best) { best = q.d; on = j; }
                }
            }
            // A ribbon that ends in the air, and does not hang there, leads nowhere.
            if (on == SIZE_MAX && d.flat && half < 6e-4f) {
                V3 w = sub(line.p[0], LAST(line));
                if (fabsf(Z(w)) < len(w) * 0.5f) { if (!many++) { first = d.of; said = "ends in mid-air, at nothing"; where = line.p[0]; } continue; }
            }
            if (is_held || on == SIZE_MAX) continue;
            if (many++) continue;
            float gap = mostf(best - half, 0.f) * 1000.f; first = d.of; where = line.p[0];
            said = gap < 0.8f ? solid_why(m, "lies against the %.*s with nothing that holds it", MAT(l, on)) : solid_why(m, "stops %.0f mm from the %.*s", (double)gap, MAT(l, on));
        }
    }
    // A row of a machine: bars, spokes, levers, drawn by a loop and held where they turn. Said of thirty it is said of none.
    if (many > 24 || !many) return;
    const char *more = many > 1 ? solid_why(m, " (%zu such)", many) : "";
    PUSH(m, *out, ((ForgeLook){"loose_end", solid_why(m, "an end of the %.*s at (%.3f, %.3f, %.3f) %s%s", MAT(l, first), (double)X(where), (double)Y(where), (double)Z(where), said, more),
        "forge.wire(pts, on=a) makes the eye and the hook at each end, forge.strap(pts, on=a) a staple and the sewn loop; or draw the line on into what holds it", first_of(l, first)}));
}

static bool meets(const One *a, const One *b, float by) { for (int k = 0; k < 3; k++) if (!(a->lo.c[k] - by <= b->hi.c[k] && b->lo.c[k] - by <= a->hi.c[k])) return false; return true; }
/// How much of some faces lies flat on a part.
static float flat_on(const Lies *l, Whichs some, const Bvh *t) {
    float on = -0.f;
    EACH(size_t, f, some) {
        Tri3 a = tri_of(l->mesh, f); V3 n = across(&a); Near q;
        if (bvh_nearest(t, middle(&a), 0.0025f, &q) && fabsf(dot(unit(across(&AT(t->tris, q.tri))), unit(n))) > 0.8f) on += len(n) / 2.f;
    }
    return on;
}

/// Whether a small piece of part `j` sits on part `i`: rivets that are all one part are as long as the row of them, and may be the plate's own.
static uint32_t top_of(Ids *up, uint32_t x) { while (AT(*up, x) != x) { AT(*up, x) = AT(*up, AT(*up, x)); x = AT(*up, x); } return x; }
static bool nailed(const Lies *l, size_t i, size_t j, float small) {
    Mem own; mem_open(&own);
    Ids up = {0}, of = {0}; const Whichs faces = l->faces[j]; const float larger = l->all[i].long_ * 0.5f;
    for (size_t v = 0; v < l->mesh->at.n; v++) PUSH(&own, up, (uint32_t)v);
    EACH(size_t, f, faces) for (uint32_t k = 0; k < 3; k++) PUSH(&own, of, AT(l->mesh->corners, AT(l->mesh->from, f) + k));
    for (size_t c = 0; c < of.n; c += 3) for (size_t k = 1; k < 3; k++) { const uint32_t a = top_of(&up, of.p[c]), b = top_of(&up, of.p[c + k]); if (a != b) AT(up, a > b ? a : b) = a < b ? a : b; }
    V3s lo = {0}, hi = {0}; Tri3s plate = {0};
    for (size_t k = 0; k < up.n; k++) { PUSH(&own, lo, v3(FLT_MAX, FLT_MAX, FLT_MAX)); PUSH(&own, hi, v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)); }
    for (size_t c = 0; c < of.n; c++) { const uint32_t r = top_of(&up, of.p[c]); const V3 p = tri_of(l->mesh, faces.p[c / 3]).p[c % 3]; lo.p[r] = lower(lo.p[r], p); hi.p[r] = upper(hi.p[r], p); }
    // The plate itself: all of `i` but its small pieces.
    if (i != j) EACH(size_t, f, l->faces[i]) PUSH(&own, plate, tri_of(l->mesh, f));
    else for (size_t c = 0; c < of.n; c += 3) { const uint32_t r = top_of(&up, of.p[c]); if (len(sub(hi.p[r], lo.p[r])) > larger) PUSH(&own, plate, tri_of(l->mesh, faces.p[c / 3])); }
    bool is = false;
    if (plate.n) {
        const Bvh t = bvh_new(&own, plate, l->threads);
        for (size_t k = 0; k < up.n && !is; k++) {
            const float far = lo.p[k].c[0] <= hi.p[k].c[0] ? len(sub(hi.p[k], lo.p[k])) : small; Near q;
            is = far < small && far > 0.f && bvh_nearest(&t, mul(add(lo.p[k], hi.p[k]), 0.5f), far, &q);
        }
    }
    mem_close(&own);
    return is;
}

/// Out of a vehicle or of rails, whose maker says what is bolted to what.
static bool of_vehicle(const RShape *s) {
    while (s->is == SHAPE_SOLID && s->solid->is == SOLID_MOVED) s = &s->solid->moved.of;
    return s->is == SHAPE_SOLID && s->solid->is == SOLID_MODEL && s->solid->model->is == OP_VEHICLE;
}
static void unfastened(const Lies *l, ForgeLooks *out) {
    Mem *m = l->m; const RParts *parts = l->parts; size_t many = 0, first = 0, under = 0;
    for (size_t i = 0; i < parts->n; i++) {
        const One *a = &l->all[i]; const RShape *s = &parts->p[i].shape;
        // A sheet or a band of metal, large enough for one to look for its nails.
        if (!a->is || !metal(parts->p[i].mat) || forge_of(s) || holds(s) || of_vehicle(s) || a->long_ < 0.05f || !(a->thick >= 0.0004f && a->thick < 0.012f) || a->thick > a->long_ * 0.12f) continue;
        // Anything small on it, or anything that is there to hold.
        Whichs near = {0}; bool is_held = false; float small = leastf(a->long_ * 0.3f, 0.06f);
        for (size_t j = 0; j < parts->n && !is_held; j++) {
            const One *b = &l->all[j];
            if (j == i || !b->is || !meets(a, b, 0.002f)) continue;
            is_held = b->long_ < small || holds(&parts->p[j].shape);
            if (b->long_ > a->long_ * 0.6f && b->thick > a->thick) PUSH(m, near, j);
        }
        if (is_held || !near.n) continue;
        // How much of it lies flat on something larger than itself.
        Whichs some = {0}; size_t step = most_of(l->faces[i].n / 160, 1), on = 0; float whole = 0.f, best = 0.f;
        for (size_t k = 0; k < l->faces[i].n; k += step) PUSH(m, some, l->faces[i].p[k]);
        EACH(size_t, f, some) { Tri3 t = tri_of(l->mesh, f); whole += len(across(&t)) / 2.f; }
        EACH(size_t, j, near) {
            Bvh t = bvh_new(m, EACH_OF(Tri3s, f, l->faces[j], tri_of(l->mesh, f)), l->threads); float much = flat_on(l, some, &t);
            if (much > best) { best = much; on = j; }
        }
        // Its back is a little less than half of it.
        if (best < whole * 0.25f) continue;
        for (size_t j = 0; j < parts->n && !is_held; j++) is_held = l->all[j].is && meets(a, &l->all[j], 0.002f) && nailed(l, i, j, small);
        if (is_held) continue;
        if (!many++) { first = i; under = on; }
    }
    if (!many) return;
    const char *more = many > 1 ? solid_why(m, " (%zu such)", many) : "";
    PUSH(m, *out, ((ForgeLook){"unfastened", solid_why(m, "a piece of %.*s lies on the %.*s with nothing that holds it%s", MAT(l, first), MAT(l, under), more),
        "a.add(forge.fasten(it, what_it_is_on, \"rivets\"), mat): nails, screws, bolts, stitches or a weld, art_spec(\"forge\")", first_of(l, first)}));
}

ForgeLooks unheld_looks(Mem *m, const Mesh *mesh, const RParts *parts, unsigned threads) {
    ForgeLooks out = {0}; const Layer *layer = mesh_layer(mesh, "part"); size_t n = parts->n, room = 0;
    if (!layer || layer->data.kind != OF_U32 || !n) return out;
    Lies l = {.m = m, .mesh = mesh, .parts = parts, .part = &layer->data.u32, .threads = threads};
    l.faces = mem_grow(m, NULL, &room, n, sizeof *l.faces);
    room = 0; l.all = mem_grow(m, NULL, &room, n, sizeof *l.all);
    for (size_t f = 0; f < least_of(l.part->n, faces_of(mesh)); f++) if (l.part->p[f] < n) PUSH(m, l.faces[l.part->p[f]], f);
    for (size_t i = 0; i < n; i++) {
        Whichs faces = l.faces[i];
        if (!faces.n || AT(mesh->from, faces.p[0] + 1) - AT(mesh->from, faces.p[0]) != 3) continue;
        V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = neg(lo); float area = 0.f, vol = 0.f;
        EACH(size_t, f, faces) { Tri3 t = tri_of(mesh, f); for (int c = 0; c < 3; c++) { lo = lower(lo, t.p[c]); hi = upper(hi, t.p[c]); } area += len(across(&t)) / 2.f; }
        V3 mid = mul(add(lo, hi), 0.5f);
        EACH(size_t, f, faces) { Tri3 t = tri_of(mesh, f); vol += dot(sub(t.p[0], mid), cross(sub(t.p[1], mid), sub(t.p[2], mid))) / 6.f; }
        l.all[i] = (One){true, lo, hi, len(sub(hi, lo)), 2.f * fabsf(vol) / mostf(area, 1e-9f)};
    }
    ends(&l, &out);
    astray(&l, &out);
    buried(&l, &out);
    unfastened(&l, &out);
    return out;
}
