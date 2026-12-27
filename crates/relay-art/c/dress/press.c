// One garment under another: src/rig/press.rs in C.
#include "dress/in.h"
#include "dress/press.h"

// Cloth pressed on a body still lies this far off it; what stands off further than the second is no part of what lies on it, and stays.
#define THIN 0.003f
static const float FAR[2] = {0.07f, 0.12f};
#define EDGE 0.03f                                           // how far past the edge of what is over it a garment goes from pressed to as it hangs
#define CINCH 0.02f                                          // and so far past it is still drawn in: a shirt goes into its trousers from above the waistband
// A sleeve is under what is no sleeve, a vest's shoulder, only where it faces nearly as that does and stands out little past it.
#define SAME 0.7f
#define PAST 0.025f
#define BARELY 0.014f                                        // as much of a pocket stands out of a coat's skirt that hangs on it
#define ZERO v3(0.f, 0.f, 0.f)

static V3s ups_of(Mem *m, V3s at, Tris tris) { Mesh s = mesh_of_tris(m, at, tris); return rig_smooth_normals(m, &s); }
static V3 middle(const Tri3 *c) { return mul(add(add(c->p[0], c->p[1]), c->p[2]), 1.f / 3.f); }

typedef struct { V3s at; Flags cloth; const Bvh *skin; } Flat;
static void flat_some(void *of, size_t from, size_t to) {
    Flat *f = of;
    for (size_t v = from; v < to; v++) {
        if (!AT(f->cloth, v)) continue;
        V3 *p = &AT(f->at, v);
        Near n;
        if (!bvh_nearest(f->skin, *p, FAR[1], &n) || !(n.d > THIN)) continue;
        if (dot(sub(*p, n.at), side_out(&AT(f->skin->tris, n.tri))) <= 0.f) continue;
        float x = withinf((n.d - FAR[0]) / (FAR[1] - FAR[0]), 0.f, 1.f), d1 = n.d - (n.d - THIN) * 0.85f * (1.f - x * x * (3.f - 2.f * x));
        *p = add(n.at, mul(sub(*p, n.at), d1 / n.d));
    }
}
V3s press_flat(Mem *m, const Figure *f, const Figure *bare, unsigned threads) {
    Flat o = {.at = SAME_OF(m, f->mesh.at)};
    Ids worn = dress_layer(&f->mesh, "worn");
    if (!worn.n) return o.at;
    Tris tris = dress_tris(m, &f->mesh);
    ZEROES(m, o.cloth, o.at.n);
    for (size_t t = 0; t < tris.n && t < worn.n; t++) if (worn.p[t] > 0) for (int k = 0; k < 3; k++) AT(o.cloth, tris.p[t].v[k]) = 1;
    Bvh skin = tree_of(m, bare->mesh.at, dress_tris(m, &bare->mesh), threads);
    o.skin = &skin;
    share(o.at.n, 256, threads, flat_some, &o);
    return o.at;
}

PressMoves press_still(Mem *m, const PressLayer *l, unsigned threads) {
    PressMoves w = {.up = ups_of(m, l->at, l->tris), .arm = l->arm, .from = l->from, .tree = tree_of(m, l->at, l->tris, threads), .tris = l->tris};
    ZEROES(m, w.by, l->at.n);
    return w;
}
void press_within(Mem *m, PressMoves *w, const PressOver *o) { PUSH(m, w->over, o); }
PressMoves press_along(Mem *m, V3s was, V3s now, Tris tris, unsigned threads) {
    PressMoves w = {.from = -FLT_MAX, .tree = tree_of(m, was, tris, threads), .tris = tris};
    ZEROES(m, w.up, was.n);
    SIZED(m, w.by, was.n);
    for (size_t i = 0; i < was.n; i++) w.by.p[i] = sub(AT(now, i), was.p[i]);
    return w;
}
/// The way out of it by a point, how far out that is, how far past its edge, and whether its sleeve is there.
typedef struct { V3 way; float out, past; bool arm; } Seen;
static bool look(const PressOver *o, V3 p, float far, Seen *l) {
    Near n;
    if (!bvh_nearest(&o->tree, p, far, &n)) return false;
    Tri t = AT(o->tris, n.tri);
    l->way = unit(way_at(o->up, t, corner_parts(&AT(o->tree.tris, n.tri), n.at)));
    V3 d = sub(p, n.at);
    l->out = dot(d, l->way);
    l->past = len(sub(d, mul(l->way, l->out)));
    l->arm = AT(o->arm, t.v[0]);
    return true;
}
V3 press_at(const PressMoves *w, V3 p) {
    Near n;
    if (!bvh_nearest(&w->tree, p, 0.05f, &n)) return p;
    V3 part = corner_parts(&AT(w->tree.tris, n.tri), n.at), up = ZERO;
    float all = mostf(sum3(part), 1e-12f);
    Tri t = AT(w->tris, n.tri);
    for (int k = 0; k < 3; k++) { p = add(p, mul(AT(w->by, t.v[k]), part.c[k] / all)); up = add(up, mul(AT(w->up, t.v[k]), part.c[k])); }
    // A collar is no part of the sheet, and is kept under all the same.
    for (size_t i = 0; i < w->over.n; i++) {
        const PressOver *o = w->over.p[i];
        Seen l;
        if (look(o, p, 0.03f, &l) && p.c[2] > mostf(o->from, w->from) - 0.1f && l.past < 0.006f && l.out > -o->room && ((AT(w->arm, t.v[0]) != 0) == l.arm || (dot(l.way, unit(up)) > SAME && l.out < PAST))) p = sub(p, mul(l.way, l.out + o->room));
    }
    return p;
}

typedef struct { V3s at, out; const Bvh *skin; float flat; } Drawing;
static void draw_some(void *of, size_t from, size_t to) {
    Drawing *d = of;
    for (size_t v = from; v < to; v++) {
        V3 p = AT(d->at, v);
        Near n;
        AT(d->out, v) = bvh_nearest(d->skin, p, 0.25f, &n) && n.d > d->flat ? add(n.at, mul(sub(p, n.at), (d->flat + (n.d - d->flat) * 0.1f) / n.d)) : p;
    }
}
V3s press_drawn(Mem *m, V3s at, const Bvh *skin, float flat, unsigned threads) {
    Drawing d = {.at = at, .skin = skin, .flat = flat};
    SIZED(m, d.out, at.n);
    share(at.n, 256, threads, draw_some, &d);
    return d.out;
}

// ---- under plates
static uint32_t root(Ids up, uint32_t x) { while (AT(up, x) != x) { up.p[x] = AT(up, up.p[x]); x = up.p[x]; } return x; }
LIST(int8_t, Sides);
/// Which leg each point of a garment goes round, 1 the one on the +X side and -1 the other: of what is a tube round each under the fork. 0 for all else.
static Sides legs(Mem *m, const PressLayer *l, float mid, float high) {
    Ids up = {0}, many = {0};
    Floats sum = {0};
    Sides o = {0};
    size_t n = l->at.n;
    SIZED(m, up, n);
    for (size_t v = 0; v < n; v++) up.p[v] = (uint32_t)v;
    ZEROES(m, many, n);
    ZEROES(m, sum, n);
    SIZED(m, o, n);
    for (size_t t = 0; t < l->tris.n; t++) {
        Tri c = l->tris.p[t];
        if (!(AT(l->at, c.v[0]).c[2] < high && AT(l->at, c.v[1]).c[2] < high && AT(l->at, c.v[2]).c[2] < high)) continue;
        for (int k = 1; k < 3; k++) { uint32_t a = root(up, c.v[0]), b = root(up, c.v[k]); AT(up, a > b ? a : b) = a < b ? a : b; }
    }
    for (size_t v = 0; v < n; v++) { uint32_t r = root(up, (uint32_t)v); sum.p[r] = sum.p[r] + l->at.p[v].c[0] - mid; many.p[r]++; }
    for (size_t v = 0; v < n; v++) { uint32_t r = root(up, (uint32_t)v); float x = sum.p[r]; o.p[v] = many.p[r] < 20 || fabsf(x / (float)many.p[r]) < 0.03f ? 0 : x > 0.f ? 1 : -1; }
    return o;
}
typedef struct { V3 c[4]; } Lacking;
LIST(Lacking, Lackings);
typedef struct { const PressLayer *l; const Bvh *plates, *skin; float thick, mid; Sides of; V3s now, more, by, was, least; Lackings in; const IdsList *beside; } Strapping;
/// How far in a place has to go.
static V3 lack(const Strapping *s, V3 p, int8_t leg) {
    Near n;
    // A wide leg is nearer the other's knee than its own: drawn in under the plate on that, the two were one web.
    if (!bvh_nearest(s->skin, p, 0.25f, &n) || !(n.d > 1e-4f && (leg == 0 || (n.at.c[0] - s->mid) * (float)leg > 0.f))) return ZERO;
    V3 way = mul(sub(p, n.at), 1.f / n.d);
    Hit h;
    // Through the sheet from the skin out, or a little short of it.
    return bvh_ray(s->plates, n.at, way, n.d + s->thick, &h) && h.t - s->thick < n.d ? mul(way, mostf(h.t - s->thick, leastf(n.d, 0.0015f)) - n.d) : ZERO;
}
static void lack_points(void *of, size_t from, size_t to) { Strapping *s = of; for (size_t v = from; v < to; v++) AT(s->more, v) = lack(s, AT(s->now, v), AT(s->of, v)); }
static void lack_faces(void *of, size_t from, size_t to) {
    Strapping *s = of;
    for (size_t t = from; t < to; t++) {
        Tri v = AT(s->l->tris, t);
        Tri3 c = tri_at(s->now, v);
        V3 p[4] = {mul(add(c.p[0], c.p[1]), 0.5f), mul(add(c.p[1], c.p[2]), 0.5f), mul(add(c.p[2], c.p[0]), 0.5f), middle(&c)};
        for (int k = 0; k < 4; k++) AT(s->in, t).c[k] = lack(s, p[k], AT(s->of, v.v[0]));
    }
}
static void even_some(void *of, size_t from, size_t to) {
    Strapping *s = of;
    for (size_t v = from; v < to; v++) {
        const Ids *n = &AT(*s->beside, v);
        if (!n->n) { AT(s->by, v) = AT(s->was, v); continue; }
        V3 mean = ZERO, own = AT(s->least, v);
        for (size_t k = 0; k < n->n; k++) mean = add(mean, AT(s->was, n->p[k]));
        mean = mul(mean, 0.97f / (float)n->n);
        // As far in as it must be at least.
        AT(s->by, v) = len(mean) > len(own) ? mean : own;
    }
}
bool press_strapped(Mem *m, const PressLayer *l, const Bvh *plates, const Bvh *skin, float thick, const float fork[2], unsigned threads, PressMoves *out) {
    size_t n = l->at.n;
    Strapping s = {.l = l, .plates = plates, .skin = skin, .thick = thick, .mid = fork ? fork[0] : 0.f};
    if (fork) s.of = legs(m, l, fork[0], fork[1]); else ZEROES(m, s.of, n);
    IdsList beside = {0};
    ZEROES(m, beside, n);
    for (size_t t = 0; t < l->tris.n; t++) for (int k = 0; k < 3; k++) { Tri c = l->tris.p[t]; Ids *b = &AT(beside, c.v[k]); PUSH(m, *b, c.v[(k + 1) % 3]); PUSH(m, *b, c.v[(k + 2) % 3]); }
    s.beside = &beside;
    ZEROES(m, s.by, n);
    SIZED(m, s.now, n);
    SIZED(m, s.more, n);
    SIZED(m, s.was, n);
    SIZED(m, s.least, n);
    SIZED(m, s.in, l->tris.n);
    // A few times over: where a point went in, what is nearest under it is another place. And between its points too: a face whose corners
    // all miss the plate's edge can still lie across it.
    for (int round = 0; round < 4; round++) {
        for (size_t v = 0; v < n; v++) s.now.p[v] = add(l->at.p[v], s.by.p[v]);
        share(n, 256, threads, lack_points, &s);
        share(l->tris.n, 128, threads, lack_faces, &s);
        for (size_t t = 0; t < l->tris.n; t++) for (int k = 0; k < 4; k++) for (int c = 0; c < 3; c++) {
            if (k < 3 && c == (k + 2) % 3) continue;
            V3 *own = &AT(s.more, l->tris.p[t].v[c]), w = s.in.p[t].c[k];
            if (len(w) > len(*own)) *own = w;
        }
        bool well = true;
        for (size_t v = 0; v < n && well; v++) well = len(s.more.p[v]) < 2e-4f;
        if (well) { if (!round) return false; break; }
        for (size_t v = 0; v < n; v++) s.least.p[v] = s.by.p[v] = add(s.by.p[v], s.more.p[v]);
        for (int k = 0; k < 16; k++) { V3s x = s.was; s.was = s.by; s.by = x; share(n, 512, threads, even_some, &s); }
    }
    for (size_t v = 0; v < n; v++) s.now.p[v] = add(l->at.p[v], s.by.p[v]);
    *out = press_along(m, l->at, s.now, l->tris, threads);
    return true;
}

// ---- parts moved along
typedef struct { const PressMoves *by; V3s at, was, now; float t; } Pressing;
static void go_some(void *of, size_t from, size_t to) { Pressing *p = of; for (size_t v = from; v < to; v++) { V3 n = AT(p->was, v); if (!is_zero(n)) AT(p->at, v) = press_at(p->by, sub(AT(p->at, v), mul(n, p->t / 2.f))); } }
static V3s ways_of(Mem *m, const Mesh *mesh, Ids own, V3s at) {
    V3s n = {0};
    ZEROES(m, n, at.n);
    for (size_t i = 0; i < own.n; i++) {
        uint32_t from = AT(mesh->from, own.p[i]), to = AT(mesh->from, own.p[i] + 1);
        Tri3 c = tri_at(at, (Tri){{AT(mesh->corners, from), AT(mesh->corners, from + 1), AT(mesh->corners, from + 2)}});
        V3 d = side_out(&c);
        for (uint32_t k = from; k < to; k++) { V3 *x = &AT(n, AT(mesh->corners, k)); *x = add(*x, d); }
    }
    for (size_t v = 0; v < n.n; v++) if (len(n.p[v]) > 0.f) n.p[v] = unit(n.p[v]);
    return n;
}
void press_pressed(Mem *m, Mesh *mesh, Ids part, uint32_t which, float t, const PressMoves *by, unsigned threads) {
    Ids own = {0};
    for (size_t f = 0; f < faces_of(mesh); f++) if (AT(part, f) == which) PUSH(m, own, (uint32_t)f);
    Pressing p = {.by = by, .at = SAME_OF(m, mesh->at), .was = ways_of(m, mesh, own, mesh->at), .t = t};
    share(p.at.n, 256, threads, go_some, &p);
    p.now = ways_of(m, mesh, own, p.at);
    for (size_t v = 0; v < p.at.n; v++) if (!is_zero(p.was.p[v])) p.at.p[v] = add(p.at.p[v], mul(is_zero(p.now.p[v]) ? p.was.p[v] : p.now.p[v], t / 2.f));
    Layer *l = mesh_layer(mesh, "normal");
    if (l && l->data.kind == OF_V3) for (size_t i = 0; i < own.n; i++) {
        uint32_t f = own.p[i], from = AT(mesh->from, f), many = AT(mesh->from, f + 1) - from;
        for (uint32_t c = 0; c < many; c++) {
            uint32_t v = AT(mesh->corners, from + c);
            V3 a = AT(p.was, v), b = AT(p.now, v);
            // Its place as if every face before it had three corners, as the garments' have.
            if (dot(a, b) < 0.99999f && len(a) > 0.5f && len(b) > 0.5f) { V3 *n = &AT(l->data.v3, (size_t)f * 3 + c); *n = unit(quat_turn(quat_between(a, b), *n)); }
        }
    }
    mesh->at = p.at;
}

// ---- under other garments
/// The triangles of the outer side of a part.
static Tris outer_of(Mem *m, const Mesh *mesh, Ids part, Ids side, uint32_t which) {
    Tris all = dress_tris(m, mesh), o = {0};
    for (size_t t = 0; t < all.n; t++) if (AT(part, t) == which && AT(side, t) == 0) PUSH(m, o, all.p[t]);
    return o;
}
/// Which of these places are on a sleeve of a sheet.
typedef struct { const PressLayer *l; const Bvh *sheet; V3s at; Tris tris; Flags arm; } Sleeves;
static void sleeve_some(void *of, size_t from, size_t to) {
    Sleeves *s = of;
    for (size_t i = from; i < to; i++) { Near n; AT(s->arm, i) = bvh_nearest(s->sheet, s->tris.p ? AT(s->at, AT(s->tris, i).v[0]) : AT(s->at, i), 0.1f, &n) && AT(s->l->arm, AT(s->l->tris, n.tri).v[0]); }
}
static Flags sleeves(Mem *m, const PressLayer *l, V3s at, Tris tris, unsigned threads) {
    Bvh sheet = tree_of(m, l->at, l->tris, threads);
    Sleeves s = {.l = l, .sheet = &sheet, .at = at, .tris = tris};
    size_t n = tris.p ? tris.n : at.n;
    SIZED(m, s.arm, n);
    share(n, 256, threads, sleeve_some, &s);
    return s.arm;
}
bool press_over(Mem *m, const Mesh *mesh, Ids part, Ids side, uint32_t which, const PressLayer *l, unsigned threads, PressOver *out) {
    Tris tris = outer_of(m, mesh, part, side, which);
    if (!tris.n) return false;
    Mesh some = mesh_of_tris(m, mesh->at, tris), few = mesh_compact(m, &some);
    Tris own = dress_tris(m, &few);
    *out = (PressOver){.tree = tree_of(m, few.at, own, threads), .tris = own, .up = rig_smooth_normals(m, &few), .arm = sleeves(m, l, few.at, (Tris){0}, threads), .room = l->thick + 0.0012f, .from = l->from};
    return true;
}
/// A point that is never pressed into the body, `least` off it.
static V3 out_of(const Bvh *skin, V3 p, float at_least) {
    Near h;
    if (!bvh_nearest(skin, p, 0.02f, &h)) return p;
    V3 n = unit(side_out(&AT(skin->tris, h.tri)));
    float d = dot(sub(p, h.at), n) < 0.f ? -h.d : h.d;
    return d < at_least ? add(p, mul(n, at_least - d)) : p;
}
typedef struct { Tris tris; Flags arm; V3s at, worst, by, half; PressOvers over; const Bvh *skin; const IdsList *near; } Facing;
static void face_some(void *of, size_t from, size_t to) {
    Facing *f = of;
    for (size_t t = from; t < to; t++) {
        Tri3 q = tri_at(f->at, AT(f->tris, t));
        V3 n = unit(side_out(&q)), worst = ZERO;
        float longest = 0.f;
        for (int k = 0; k < 3; k++) longest = mostf(longest, len(sub(q.p[k], q.p[(k + 1) % 3])));
        size_t cuts = place((double)ceilf(longest / 0.01f));
        cuts = cuts < 2 ? 2 : cuts > 8 ? 8 : cuts;
        for (size_t i = 0; i <= cuts; i++) for (size_t j = 0; j <= cuts - i; j++) {
            float x = (float)i / (float)cuts, y = (float)j / (float)cuts;
            V3 p = add(add(mul(q.p[0], 1.f - x - y), mul(q.p[1], x)), mul(q.p[2], y));
            for (size_t k = 0; k < f->over.n; k++) {
                const PressOver *o = f->over.p[k];
                // Where that swings it is another shape in every pose, and only what is barely out of it as it hangs goes in.
                bool swings = p.c[2] <= o->from;
                Seen l;
                if (!look(o, p, 0.03f, &l)) continue;
                bool same = l.arm == (AT(f->arm, t) != 0);
                float deep = l.out + o->room - 0.0007f;
                if ((!swings || deep < BARELY) && l.past < 0.004f && dot(l.way, n) > (same ? 0.f : SAME) && (same || l.out < PAST) && deep > len(worst)) worst = mul(l.way, -deep);
            }
        }
        AT(f->worst, t) = worst;
    }
}
static void out_some(void *of, size_t from, size_t to) { Facing *f = of; for (size_t v = from; v < to; v++) if (!is_zero(AT(f->half, v))) AT(f->at, v) = out_of(f->skin, add(AT(f->at, v), f->half.p[v]), 0.0008f); }
bool press_faces_in(Mem *m, const Mesh *mesh, Ids part, Ids side, uint32_t which, const PressLayer *l, PressOvers over, const Bvh *skin, unsigned threads, PressMoves *out) {
    size_t n = mesh->at.n;
    Facing f = {.tris = outer_of(m, mesh, part, side, which), .at = SAME_OF(m, mesh->at), .over = over, .skin = skin};
    if (!f.tris.n) return false;
    f.arm = sleeves(m, l, mesh->at, f.tris, threads);
    IdsList near = dress_round(m, f.tris, n);
    f.near = &near;
    SIZED(m, f.worst, f.tris.n);
    SIZED(m, f.half, n);
    for (int round = 0; round < 4; round++) {
        share(f.tris.n, 64, threads, face_some, &f);
        ZEROES(m, f.by, n);
        bool any = false;
        for (size_t t = 0; t < f.tris.n; t++) {
            V3 d = f.worst.p[t];
            if (is_zero(d)) continue;
            any = true;
            for (int k = 0; k < 3; k++) { V3 *b = &AT(f.by, f.tris.p[t].v[k]); if (len(d) > len(*b)) *b = d; }
        }
        if (!any) break;
        // Those beside them go half as far, so that no step is pressed into it.
        for (size_t v = 0; v < n; v++) {
            if (!is_zero(f.by.p[v])) { f.half.p[v] = f.by.p[v]; continue; }
            V3 a = ZERO;
            for (size_t k = 0; k < near.p[v].n; k++) { V3 b = AT(f.by, near.p[v].p[k]); if (len(b) > len(a)) a = b; }
            f.half.p[v] = mul(a, 0.5f);
        }
        share(n, 256, threads, out_some, &f);
    }
    bool moved = false;
    for (size_t v = 0; v < n && !moved; v++) for (int k = 0; k < 3; k++) moved |= f.at.p[v].c[k] != mesh->at.p[v].c[k];
    if (moved) *out = press_along(m, mesh->at, f.at, f.tris, threads);
    return moved;
}

typedef struct { V3s at, over, up, own; const PressLayer *l, *o; const Bvh *tree, *skin; Bvh kinds[2]; Tris some[2]; float gap; const IdsList *near; V3s was, by, even; Flags in; } Under;
typedef struct { V3 q, way; float to; bool arm; float out; } Found;
static bool find(const Under *u, const Bvh *tree, Tris tris, V3 p, V3 n, Found *f) {
    Near h;
    if (!bvh_nearest(tree, p, 0.11f, &h)) return false;
    Tri t = AT(tris, h.tri);
    f->q = h.at;
    f->way = unit(way_at(u->up, t, corner_parts(&AT(tree->tris, h.tri), h.at)));
    f->to = dot(f->way, n);
    f->arm = AT(u->o->arm, t.v[0]);
    f->out = dot(sub(p, h.at), f->way);
    return true;
}
/// How far one is to go, and which way.
static V3 need(const Under *u, V3 p, V3 n, bool arm) {
    Found f;
    if (p.c[2] < u->l->from || !find(u, u->tree, u->o->tris, p, n, &f)) return ZERO;
    if (f.arm != arm && (f.to < SAME || f.out > PAST) && (!u->some[arm].n || !find(u, &u->kinds[arm], u->some[arm], p, n, &f))) return ZERO;
    // What is folded under lies under what folds it.
    float deep = f.out + u->gap + (1.f - f.to) * 0.5f * (u->l->thick * 1.5f + 0.001f);
    if (deep <= 0.f || f.out > 0.1f) return ZERO;
    // Past its edge it comes out as it hangs, over the next few centimetres.
    float x = leastf(mostf(len(sub(sub(p, f.q), mul(f.way, f.out))) - CINCH, 0.f) / mostf(EDGE, deep * 1.6f), 1.f);
    return mul(f.way, -deep * (1.f - x * x * (3.f - 2.f * x)));
}
static void need_some(void *of, size_t from, size_t to) { Under *u = of; for (size_t v = from; v < to; v++) AT(u->by, v) = need(u, AT(u->was, v), AT(u->own, v), AT(u->l->arm, v)); }
static void smooth_some(void *of, size_t from, size_t to) {
    Under *u = of;
    for (size_t v = from; v < to; v++) {
        V3 d = AT(u->by, v), s = ZERO;
        const Ids *n = &AT(*u->near, v);
        for (size_t k = 0; k < n->n; k++) s = add(s, AT(u->by, n->p[k]));
        if (n->n) d = add(mul(d, 0.5f), mul(s, 0.5f / (float)n->n));
        AT(u->even, v) = add(d, need(u, add(AT(u->was, v), d), AT(u->own, v), AT(u->l->arm, v)));
    }
}
static void lay_some(void *of, size_t from, size_t to) { Under *u = of; for (size_t v = from; v < to; v++) AT(u->at, v) = out_of(u->skin, add(AT(u->at, v), AT(u->by, v)), u->l->thick / 2.f + 0.0008f); }
/// `at`, of the garment `l`, moved to lie within `over`, of `o`.
static void lay_under(Mem *m, V3s at, const PressLayer *l, V3s over, const PressLayer *o, const Bvh *skin, unsigned threads) {
    Under u = {.at = at, .over = over, .l = l, .o = o, .skin = skin, .gap = (l->thick + o->thick) / 2.f + 0.0012f};
    u.up = ups_of(m, over, o->tris);
    u.own = ups_of(m, at, l->tris);
    Bvh tree = tree_of(m, over, o->tris, threads);
    u.tree = &tree;
    // Its sleeves and its body by themselves: under an arm the shirt's sleeve is nearer to the coat's side than to the sleeve it is to lie in.
    for (int arm = 0; arm < 2; arm++) {
        for (size_t t = 0; t < o->tris.n; t++) if ((AT(o->arm, o->tris.p[t].v[0]) != 0) == arm) PUSH(m, u.some[arm], o->tris.p[t]);
        u.kinds[arm] = tree_of(m, over, u.some[arm], threads);
    }
    IdsList near = dress_round(m, l->tris, at.n);
    u.near = &near;
    u.was = SAME_OF(m, at);
    SIZED(m, u.by, at.n);
    SIZED(m, u.even, at.n);
    share(at.n, 256, threads, need_some, &u);
    bool any = false;
    for (size_t v = 0; v < at.n && !any; v++) any = !is_zero(u.by.p[v]);
    if (!any) return;
    // Evened out, so that nothing is pressed in a step, and then once more to where it is under.
    for (int k = 0; k < 6; k++) { share(at.n, 256, threads, smooth_some, &u); V3s x = u.by; u.by = u.even; u.even = x; }
    share(at.n, 256, threads, lay_some, &u);
}
static void beneath_some(void *of, size_t from, size_t to) {
    Under *u = of;
    for (size_t v = from; v < to; v++) {
        V3 p = AT(u->at, v), way = ZERO;
        Near h;
        if (AT(u->in, v) || !(p.c[2] > u->l->from) || !bvh_nearest(u->tree, p, 0.11f, &h)) continue;
        Tri t = AT(u->o->tris, h.tri);
        for (int k = 0; k < 3; k++) way = add(way, AT(u->up, t.v[k]));
        way = unit(way);
        V3 d = sub(p, h.at);
        bool same = (AT(u->o->arm, t.v[0]) != 0) == (AT(u->l->arm, v) != 0);
        float deep = dot(d, way);
        u->in.p[v] = deep < 0.f && (same || dot(way, AT(u->own, v)) > SAME) && len(sub(d, mul(way, deep))) < CINCH * 0.75f;
    }
}
void press_tucked(Mem *m, PressLayers *all, const Bvh *skin, PressLoosen loosen, unsigned threads) {
    LIST(V3s, Points);
    Points now = {0};
    for (size_t i = 0; i < all->n; i++) PUSH(m, now, SAME_OF(m, all->p[i].at));
    for (size_t i = all->n ? all->n - 1 : 0; i-- > 0;) {
        for (size_t j = all->n; j-- > i + 1;) lay_under(m, now.p[i], &all->p[i], now.p[j], &all->p[j], skin, threads);
        // Which of its points lie under one of those over it, or are drawn in by its edge.
        Under u = {.at = now.p[i], .l = &all->p[i], .own = ups_of(m, now.p[i], all->p[i].tris)};
        ZEROES(m, u.in, u.at.n);
        for (size_t j = i + 1; j < all->n; j++) {
            Bvh tree = tree_of(m, now.p[j], all->p[j].tris, threads);
            u.o = &all->p[j];
            u.tree = &tree;
            u.up = ups_of(m, now.p[j], u.o->tris);
            share(u.at.n, 256, threads, beneath_some, &u);
        }
        V3s at = {0};
        if (loosen.loosen && loosen.loosen(loosen.of, m, i, now.p[i], u.in, &at)) now.p[i] = at;
    }
    for (size_t i = 0; i < all->n; i++) all->p[i].at = now.p[i];
}
