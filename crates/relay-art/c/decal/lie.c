// See lie.h.
#include "decal/lie.h"
#include "decal/kinds.h"
#include "file/json.h"
#include "mesh/bvh.h"
#include "tex/noise.h"
#include <stdarg.h>
#include <stdio.h>

/// A thing of the level with its tree, made when a ray first comes near it. Copies of one mesh share theirs.
typedef struct { Bvh tree; bool is; const V3s *normal; uint32_t by; } Tree;
LIST(Tree, Trees);
typedef struct { const DecalOn *of; size_t tree; Box3 box; float far, back[3][3]; V3 shift; bool on; } Stood;
LIST(Stood, Stoods);
typedef struct { Mem *m; const RRecipe *r; Stoods all; Trees trees; unsigned threads; const RMark *mark; const RDecal *decal; DecalKind as; DecalGrid grid; DecalWrong *wrong; } Lying;
typedef struct { V3 at, out; float t; size_t thing; } Struck;

static bool bad(Lying *l, const char *fix, const char *how, ...) __attribute__((format(printf, 3, 4)));
static Text told(Mem *m, const char *how, va_list a) {
    va_list b;
    va_copy(b, a);
    const int n = vsnprintf(NULL, 0, how, a);
    size_t cap = 0;
    char *p = mem_grow(m, NULL, &cap, (size_t)(n < 0 ? 0 : n) + 1, 1);
    if (n > 0) vsnprintf(p, (size_t)n + 1, how, b);
    va_end(b);
    return (Text){p, (size_t)(n < 0 ? 0 : n)};
}
static bool bad(Lying *l, const char *fix, const char *how, ...) {
    va_list a;
    va_start(a, how);
    *l->wrong = (DecalWrong){l->mark->span, told(l->m, how, a), fix ? recipe_words(fix) : (Text){0}};
    va_end(a);
    return false;
}
#define SAID(t) (int)(t).n, (t).p

// ---- what is there
static V3 turn_by(const Xf *x, V3 v) { V3 o; for (int k = 0; k < 3; k++) o.c[k] = (float)(x->m[k][0] * (double)v.c[0] + x->m[k][1] * (double)v.c[1] + x->m[k][2] * (double)v.c[2]); return o; }
static V3 back_by(const Stood *s, V3 v) { V3 o; for (int k = 0; k < 3; k++) o.c[k] = s->back[0][k] * v.c[0] + s->back[1][k] * v.c[1] + s->back[2][k] * v.c[2]; return o; }
static V3 into(const Stood *s, V3 p) { return back_by(s, sub(p, s->shift)); }
static const Bvh *tree_of(Lying *l, const Stood *s) {
    Tree *t = &AT(l->trees, s->tree);
    if (!t->is) { t->tree = bvh_new(l->m, mesh_tri3s(l->m, s->of->mesh->at, s->of->mesh->corners), l->threads); t->is = true; }
    return &t->tree;
}
static void stand(Lying *l, const DecalOns *there) {
    for (size_t i = 0; i < there->n; i++) {
        const DecalOn *o = &there->p[i];
        Box3 b;
        // Only what is cut into triangles, stands upright in its size, and has any.
        if (!mesh_box(o->mesh, &b) || o->mesh->corners.n != faces_of(o->mesh) * 3 || !o->mesh->corners.n) continue;
        Stood s = {.of = o, .tree = l->trees.n, .box = {v3(INFINITY, INFINITY, INFINITY), v3(-INFINITY, -INFINITY, -INFINITY)}, .shift = v3((float)o->xf.m[0][3], (float)o->xf.m[1][3], (float)o->xf.m[2][3]), .on = true};
        for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) s.back[k][j] = (float)o->xf.m[k][j];
        for (int k = 0; k < 8; k++) { const V3 p = xf_point(&o->xf, v3(k & 1 ? b.hi.c[0] : b.lo.c[0], k & 2 ? b.hi.c[1] : b.lo.c[1], k & 4 ? b.hi.c[2] : b.lo.c[2])); s.box.lo = lower(s.box.lo, p); s.box.hi = upper(s.box.hi, p); }
        for (size_t k = 0; k < l->all.n; k++) if (l->all.p[k].of->mesh == o->mesh) s.tree = l->all.p[k].tree;
        if (s.tree == l->trees.n) {
            Tree t = {0};
            const Layer *n = mesh_layer(o->mesh, "normal");
            if (n && n->data.kind == OF_V3) { t.normal = &n->data.v3; t.by = n->by; }
            PUSH(l->m, l->trees, t);
        }
        PUSH(l->m, l->all, s);
    }
}
static bool box_met(const Box3 *b, V3 o, V3 d, float far) {
    float lo = 0.f, hi = far;
    for (int k = 0; k < 3; k++) {
        if (fabsf(d.c[k]) < 1e-12f) { if (o.c[k] < b->lo.c[k] || o.c[k] > b->hi.c[k]) return false; continue; }
        const float a = (b->lo.c[k] - o.c[k]) / d.c[k], c = (b->hi.c[k] - o.c[k]) / d.c[k];
        lo = mostf(lo, leastf(a, c)); hi = leastf(hi, mostf(a, c));
    }
    return lo <= hi + 1e-4f;
}
static V3 face_out(const Bvh *t, uint32_t tri) { const Tri3 *p = &AT(t->tris, tri); return unit(cross(sub(p->p[1], p->p[0]), sub(p->p[2], p->p[0]))); }
/// The first thing on the way; `d` one long. `on`: only what marks may lie on.
static bool strike(Lying *l, V3 o, V3 d, float far, bool on, Struck *out) {
    bool is = false;
    for (size_t i = 0; i < l->all.n; i++) {
        const Stood *s = &l->all.p[i];
        Hit h;
        if ((on && !s->on) || !box_met(&s->box, o, d, far)) continue;
        const Bvh *t = tree_of(l, s);
        if (!bvh_ray(t, into(s, o), back_by(s, d), far, &h)) continue;
        far = h.t; is = true;
        *out = (Struck){add(o, mul(d, h.t)), turn_by(&s->of->xf, face_out(t, h.tri)), h.t, i};
    }
    return is;
}
/// The floor somewhere, met from above: the lowest somebody could stand on there, inside a room and not on its roof, on a table and not under it.
/// Where nobody has room, what lies highest.
static bool floor_at(Lying *l, V3 from, Struck *out) {
    const float ROOM = 1.2f;
    bool is = false;
    for (int i = 0; i < 64; i++) {
        Struck h, over;
        if (!strike(l, from, v3(0.f, 0.f, -1.f), 1e5f, true, &h)) break;
        from.c[2] = h.at.c[2] - .002f;
        const bool room = h.out.c[2] > .3f && !strike(l, add(h.at, v3(0.f, 0.f, .02f)), v3(0.f, 0.f, 1.f), ROOM, false, &over);
        if (room || !is) *out = h;
        is = true;
    }
    return is;
}
static bool nearest(Lying *l, V3 p, float far, Struck *out) {
    bool is = false;
    for (size_t i = 0; i < l->all.n; i++) {
        const Stood *s = &l->all.p[i];
        Near n;
        if (!s->on) continue;
        float d2 = 0.f;
        for (int k = 0; k < 3; k++) { const float e = mostf(mostf(s->box.lo.c[k] - p.c[k], p.c[k] - s->box.hi.c[k]), 0.f); d2 += e * e; }
        if (d2 > far * far) continue;
        const Bvh *t = tree_of(l, s);
        if (!bvh_nearest(t, into(s, p), far, &n)) continue;
        far = n.d; is = true;
        *out = (Struck){xf_point(&s->of->xf, n.at), turn_by(&s->of->xf, face_out(t, n.tri)), n.d, i};
    }
    return is;
}
/// How far off the nearest of a name is.
static float off_from(Lying *l, Text name, V3 p, float far) {
    for (size_t i = 0; i < l->all.n; i++) {
        const Stood *s = &l->all.p[i];
        Near n;
        float d2 = 0.f;
        if (!recipe_alike(s->of->name, name)) continue;
        for (int k = 0; k < 3; k++) { const float e = mostf(mostf(s->box.lo.c[k] - p.c[k], p.c[k] - s->box.hi.c[k]), 0.f); d2 += e * e; }
        if (d2 < far * far && bvh_nearest(tree_of(l, s), into(s, p), far, &n)) far = n.d;
    }
    return far;
}

// ---- one mark
static float chance(const Lying *l, uint32_t i, int32_t k) { return noise_unit(noise_hash((int32_t)i, k, 5309, (uint32_t)l->mark->seed)); }
/// Its box where it met something: `up` as near as can be to what is asked, turned by so many degrees seen from in front.
static DecalLaid boxed(const Lying *l, V3 at, V3 out, V3 up, double turn, float wide, uint32_t pick) {
    double cell[4];
    DecalLaid o = {.at = at, .out = out, .wide = wide, .tall = wide * (float)l->decal->tall, .deep = .05f, .pick = pick};
    V3 u = sub(up, mul(out, dot(up, out)));
    if (len(u) < 1e-3f) { u = fabsf(out.c[1]) < .9f ? v3(0.f, 1.f, 0.f) : v3(1.f, 0.f, 0.f); u = sub(u, mul(out, dot(u, out))); }
    u = unit(u);
    const V3 side = cross(u, out);
    const float a = (float)(turn * 3.14159265358979323846 / 180.);
    o.up = unit(sub(mul(u, cosf(a)), mul(side, sinf(a))));
    o.right = cross(o.up, out);
    decal_cell(&l->grid, pick, cell);
    o.cell[0] = (float)cell[0]; o.cell[1] = (float)(1. - cell[3]); o.cell[2] = (float)cell[2]; o.cell[3] = (float)(1. - cell[1]);
    return o;
}
/// How much of it has something under it that looks its way; its box is drawn in to what it needs.
static float under(Lying *l, DecalLaid *o) {
    const int N = 5;
    const float reach = mostf(.35f * leastf(o->wide, o->tall), .06f);
    float lo = 0.f, hi = 0.f;
    int had = 0;
    for (int i = 0; i < N * N; i++) {
        const float x = ((float)(i % N) + .5f) / (float)N - .5f, y = ((float)(i / N) + .5f) / (float)N - .5f;
        const V3 p = add(add(o->at, mul(o->right, x * o->wide * .92f)), add(mul(o->up, y * o->tall * .92f), mul(o->out, reach)));
        Struck s;
        if (!strike(l, p, mul(o->out, -1.f), 2.f * reach, true, &s) || dot(s.out, o->out) < .35f) continue;
        const float d = reach - s.t;
        lo = leastf(lo, d); hi = mostf(hi, d);
        had++;
    }
    // The box is what an engine paints all of: no deeper than what was met, or it comes out at the back of a wall.
    o->deep = withinf(mostf(-lo, hi) + .02f + .02f * leastf(o->wide, o->tall), .02f, reach + .02f);
    return (float)had / (float)(N * N);
}
/// Whether there is air before a place, not the inside of something.
static bool open_at(Lying *l, V3 at, V3 out, float far) {
    Struck s;
    if (!strike(l, add(at, mul(out, .004f)), out, mostf(far, 6.f), false, &s)) return true;
    return s.t > far && dot(s.out, out) < 0.f;
}

// ---- strewn
typedef enum { ON_ANY, ON_FLOOR, ON_WALL, ON_CEILING } Faces;
static bool faces_so(V3 n, Faces w) { return w == ON_ANY || (w == ON_FLOOR ? n.c[2] > .7f : w == ON_WALL ? fabsf(n.c[2]) < .30f : n.c[2] < -.7f); }
typedef struct { uint32_t thing, tri; } Bit;
LIST(Bit, Bits);
/// A place on a wall moved to where that wall meets the ground, or what juts out over it.
static bool to_foot(Lying *l, Struck *s, float wide, float tall, bool on_floor, float r) {
    Struck low, past;
    const V3 flat = unit(v3(s->out.c[0], s->out.c[1], 0.f));
    if (!strike(l, add(s->at, mul(flat, .04f)), v3(0.f, 0.f, -1.f), 40.f, false, &low) || low.out.c[2] < .5f) return false;
    // A plinth or a sill is no ground: what meets the ground is what stands out below it.
    if (strike(l, add(low.at, add(mul(flat, .30f), v3(0.f, 0.f, .02f))), v3(0.f, 0.f, -1.f), 40.f, false, &past) && past.at.c[2] < low.at.c[2] - .06f) {
        if (past.out.c[2] < .5f || !strike(l, add(past.at, v3(0.f, 0.f, leastf(tall * .5f, (low.at.c[2] - past.at.c[2]) * .5f))), mul(flat, -1.f), .6f, false, s) || fabsf(s->out.c[2]) > .35f) return false;
        if (!strike(l, add(s->at, mul(flat, .04f)), v3(0.f, 0.f, -1.f), 40.f, false, &low) || low.out.c[2] < .5f) return false;
    }
    if (on_floor) {
        // On the floor beside it, more of them close to it.
        const V3 p = add(low.at, mul(flat, wide * (.30f + .55f * r * r)));
        Struck f;
        if (!strike(l, add(p, v3(0.f, 0.f, .25f)), v3(0.f, 0.f, -1.f), .5f, true, &f) || f.out.c[2] < .5f) return false;
        *s = f;
        return true;
    }
    Struck w;
    if (!strike(l, add(v3(low.at.c[0], low.at.c[1], low.at.c[2] + tall * .5f), mul(flat, .12f)), mul(flat, -1.f), .5f, true, &w) || fabsf(w.out.c[2]) > .35f || dot(w.out, flat) < .7f) return false;
    *s = w;
    return true;
}
static bool to_under(Lying *l, Struck *s, float tall) {
    static const float OFF[] = {.025f, .06f, .12f, .22f, .35f};
    const V3 flat = unit(v3(s->out.c[0], s->out.c[1], 0.f));
    for (size_t i = 0; i < sizeof OFF / sizeof *OFF; i++) {
        Struck top, low, w;
        if (!strike(l, add(s->at, mul(flat, SPOT(OFF, i))), v3(0.f, 0.f, 1.f), 40.f, false, &top) || top.out.c[2] > -.2f) continue;
        const float z = top.at.c[2];
        // A wall lower than half of it has no room for one.
        if (strike(l, add(s->at, mul(flat, SPOT(OFF, i))), v3(0.f, 0.f, -1.f), 40.f, false, &low) && z - low.at.c[2] < tall * .75f) continue;
        if (!strike(l, add(v3(s->at.c[0], s->at.c[1], z - tall * .5f), mul(flat, .12f)), mul(flat, -1.f), .4f, true, &w) || fabsf(w.out.c[2]) > .35f || dot(w.out, flat) < .7f) continue;
        *s = w;
        return true;
    }
    return false;
}
static bool kept_to(Lying *l, V3 p) {
    const RMark *k = l->mark;
    bool is = !k->near.n;
    for (size_t i = 0; i < k->near.n && !is; i++) { const float d = (float)k->near.p[i].b; is = off_from(l, k->near.p[i].a, p, d) < d; }
    for (size_t i = 0; i < k->off.n && is; i++) { const float d = (float)k->off.p[i].b; is = !(off_from(l, k->off.p[i].a, p, d) < d); }
    return is;
}
static uint32_t picked(const Lying *l, uint32_t i) {
    if (l->mark->pick.is) return l->mark->pick.v;
    // Each of the sheet once before any comes again, in an order of its own each time.
    const uint32_t n = l->decal->n, lap = i / n;
    uint32_t order[64];
    for (uint32_t k = 0; k < n && k < 64; k++) order[k] = k;
    for (uint32_t k = n < 64 ? n : 64; k-- > 1;) { const uint32_t j = noise_hash((int32_t)lap, (int32_t)k, 77, (uint32_t)l->mark->seed) % (k + 1), t = SPOT(order, k); SPOT(order, k) = SPOT(order, j); SPOT(order, j) = t; }
    return SPOT(order, i % n);
}
/// `lies`: whether its middle would come to lie upon one that is there.
static bool upon(const DecalLaids *had, size_t from, V3 at, float r) { for (size_t i = from; i < had->n; i++) if (len(sub(had->p[i].at, at)) < r) return true; return false; }
/// Said, and no fault: there was less room than was asked for.
static void short_of(Lying *l, uint32_t goal, size_t got, const char *wider, RTexts *said) {
    const RMark *k = l->mark;
    JsonOut j = json_out(l->m, false);
    char t[200];
    const int n = snprintf(t, sizeof t, "put(\"%.*s\", n=%u) found room for %zu: wide= smaller, more surface, or a %s", (int)(k->sheet.n < 60 ? k->sheet.n : 60), k->sheet.p, goal, got, wider);
    json_open(&j, '{');
    json_key(&j, "put"); json_say_n(&j, k->sheet.p, k->sheet.n);
    json_key(&j, "note"); json_say_n(&j, t, (size_t)(n < 0 ? 0 : n < 199 ? n : 199));
    json_close(&j, '}');
    PUSH(l->m, *said, ((Text){(const char *)j.to.p, j.to.n}));
}
static bool strewn(Lying *l, DecalLaids *out, RTexts *said) {
    const RMark *k = l->mark;
    const bool foot = recipe_is(k->where, "foot"), beneath = recipe_is(k->where, "under"), floors = foot && l->as.lies != DECAL_WALL && !(l->as.lies == DECAL_ANY && l->decal->tall < .8);
    const Faces want = foot || beneath || recipe_is(k->where, "wall") ? ON_WALL : recipe_is(k->where, "floor") ? ON_FLOOR : recipe_is(k->where, "ceiling") ? ON_CEILING : ON_ANY;
    for (size_t i = 0; i < k->near.n + k->off.n; i++) {
        const Text n = i < k->near.n ? k->near.p[i].a : k->off.p[i - k->near.n].a;
        bool there = false;
        for (size_t j = 0; j < l->all.n; j++) there |= recipe_alike(l->all.p[j].of->name, n);
        if (!there) return bad(l, "put() it too, or name what is put", "put() %s=%.*s: none of that stands in the level", i < k->near.n ? "near" : "off", SAID(n));
    }
    Bits bits = {0};
    Reals sums = {0};
    double sum = 0.;
    for (size_t i = 0; i < l->all.n; i++) {
        const Stood *s = &l->all.p[i];
        const Mesh *m = s->of->mesh;
        if (!s->on) continue;
        for (size_t f = 0; f < m->corners.n / 3; f++) {
            const V3 a = AT(m->at, m->corners.p[f * 3]), n = cross(sub(AT(m->at, m->corners.p[f * 3 + 1]), a), sub(AT(m->at, m->corners.p[f * 3 + 2]), a));
            const float area = len(n) * .5f;
            if (!(area > 0.f) || !faces_so(turn_by(&s->of->xf, mul(n, .5f / area)), want)) continue;
            sum += (double)area;
            PUSH(l->m, bits, ((Bit){(uint32_t)i, (uint32_t)f}));
            PUSH(l->m, sums, sum);
        }
    }
    const char *what = want == ON_WALL ? "wall" : want == ON_FLOOR ? "floor" : want == ON_CEILING ? "ceiling" : "surface";
    if (!bits.n) return bad(l, "where=\"any\", or name what it goes on with on=", "put() %.*s: there is no %s there for it to lie on", SAID(k->sheet), what);
    const bool many = k->n.is;
    const double asked = many ? k->n.v : k->per_m2.v * sum;
    const uint32_t goal = (uint32_t)within(ceil(asked), 1., 4096.), tries = many ? goal * 80 + 400 : (uint32_t)within(ceil(asked), 1., 200000.);
    const size_t from = out->n;
    const float apart = k->near.n ? .35f : .5f;
    for (uint32_t i = 0; i < tries && out->n - from < (many ? goal : 4096); i++) {
        const double at = (double)chance(l, i, 1) * sum;
        size_t lo = 0, hi = bits.n - 1;
        while (lo < hi) { const size_t mid = (lo + hi) / 2; if (sums.p[mid] > at) hi = mid; else lo = mid + 1; }
        const Stood *s = &AT(l->all, bits.p[lo].thing);
        const Mesh *m = s->of->mesh;
        float u = chance(l, i, 2), v = chance(l, i, 3);
        if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
        const size_t f = bits.p[lo].tri;
        const V3 a = AT(m->at, m->corners.p[f * 3]), b = sub(AT(m->at, m->corners.p[f * 3 + 1]), a), c = sub(AT(m->at, m->corners.p[f * 3 + 2]), a);
        Struck h = {.at = xf_point(&s->of->xf, add(a, add(mul(b, u), mul(c, v)))), .out = turn_by(&s->of->xf, unit(cross(b, c))), .thing = bits.p[lo].thing};
        const uint32_t nth = (uint32_t)(out->n - from);
        const float wide = k->wide.is ? (float)k->wide.v : (float)l->decal->wide * (l->as.says || l->as.runs ? 1.f : .75f + .5f * chance(l, i, 4)), tall = wide * (float)l->decal->tall;
        if (!open_at(l, h.at, h.out, .12f)) continue;
        // What the level itself stands on is seen by nobody from below: a ceiling has something under it, or was asked for by name.
        Struck low;
        if (h.out.c[2] < -.3f && !(want == ON_CEILING && k->on.n) && !strike(l, add(h.at, v3(0.f, 0.f, -.02f)), v3(0.f, 0.f, -1.f), 1e5f, false, &low)) continue;
        // A roof is no floor: nothing over it, and a floor under it.
        if (want == ON_FLOOR && !strike(l, add(h.at, v3(0.f, 0.f, .02f)), v3(0.f, 0.f, 1.f), 40.f, false, &low) && floor_at(l, add(h.at, v3(0.f, 0.f, .01f)), &low) && low.at.c[2] < h.at.c[2] - 1.f) continue;
        if (foot && !to_foot(l, &h, wide, tall, floors, chance(l, i, 6))) continue;
        if (beneath && !to_under(l, &h, tall)) continue;
        if ((k->near.n || k->off.n) && !kept_to(l, h.at)) continue;
        if (upon(out, from, h.at, apart * leastf(wide, tall)) || ((foot || beneath) && !open_at(l, h.at, h.out, .08f))) continue;
        const double turn = k->turn.is ? k->turn.v : l->as.turns && !(foot && !floors) ? 360. * (double)chance(l, i, 5) : l->as.lies == DECAL_FLOOR ? 90. * floor(4. * (double)chance(l, i, 5)) : 3. * (double)(chance(l, i, 5) - .5f);
        DecalLaid o = boxed(l, h.at, h.out, fabsf(h.out.c[2]) > .7f ? v3(0.f, 1.f, 0.f) : v3(0.f, 0.f, 1.f), turn, wide, picked(l, nth));
        if (under(l, &o) + 1e-4f < (float)l->as.whole) continue;
        PUSH(l->m, *out, o);
    }
    const size_t got = out->n - from;
    if (!got) return bad(l, "wide= smaller, or another where=, near= or on=", "put() %.*s found no place on any %s%s where one of %.3g by %.3g metres would lie", SAID(k->sheet), what, foot ? " at its foot" : beneath ? " under what juts out" : "",
        k->wide.is ? k->wide.v : l->decal->wide, (k->wide.is ? k->wide.v : l->decal->wide) * l->decal->tall);
    if (many && got < goal) short_of(l, goal, got, "wider near=", said);
    return true;
}

// ---- one, and a line of them
static V3 slim(D3 p) { return v3((float)p.c[0], (float)p.c[1], (float)p.c[2]); }
/// Whether what lies before a face is the inside of something: the back of a strap on a door, a board against a wall.
static bool shut_in(Lying *l, const Struck *h) { Struck s; return strike(l, add(h->at, mul(h->out, .002f)), h->out, 6.f, false, &s) && dot(s.out, h->out) > 0.f; }
/// The way out for a place that is in something: the nearest face about it that has air before it.
static bool out_of(Lying *l, V3 p, V3 way, Struck *h) {
    const V3 TO[] = {way, mul(way, -1.f), {{1.f, 0.f, 0.f}}, {{-1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, -1.f, 0.f}}, {{0.f, 0.f, 1.f}}, {{0.f, 0.f, -1.f}}};
    float far = .5f;
    bool is = false;
    for (size_t i = 0; i < sizeof TO / sizeof *TO; i++) {
        const V3 d = SPOT(TO, i);
        Struck s;
        for (float t = 0.f; t < far && strike(l, add(p, mul(d, t)), d, far - t, true, &s);) {
            t += s.t;
            if (dot(s.out, d) > .35f && !shut_in(l, &s)) { *h = s; far = t; is = true; break; }
            t += .001f;
        }
    }
    return is;
}
/// What one thrown at `at` meets.
static bool thrown_at(Lying *l, D3 at, Struck *h) {
    const RMark *k = l->mark;
    if (k->way.is) return strike(l, slim(at), unit(slim(k->way.v)), 1000.f, true, h);
    if (k->above) {
        float top = -INFINITY;
        for (size_t i = 0; i < l->all.n; i++) top = mostf(top, l->all.p[i].box.hi.c[2]);
        return floor_at(l, v3((float)at.c[0], (float)at.c[1], top + 1.f), h);
    }
    if (!nearest(l, slim(at), 1.f, h)) return false;
    if (shut_in(l, h)) out_of(l, slim(at), h->out, h);
    return true;
}
static V3 upward(V3 out) { return fabsf(out.c[2]) > .7f ? v3(0.f, 1.f, 0.f) : v3(0.f, 0.f, 1.f); }
/// Many about one place, on whatever faces nearly the same way, more of them close to it.
static bool about(Lying *l, const Struck *mid, DecalLaids *out, RTexts *said) {
    const RMark *k = l->mark;
    const float far = (float)k->round.v;
    const V3 side = unit(cross(upward(mid->out), mid->out)), up = cross(mid->out, side);
    const size_t from = out->n;
    for (uint32_t i = 0; i < k->n.v * 60 + 200 && out->n - from < k->n.v; i++) {
        const float a = 6.2831853f * chance(l, i, 1), r = far * powf(chance(l, i, 2), .7f), wide = k->wide.is ? (float)k->wide.v : (float)l->decal->wide * (l->as.says || l->as.runs ? 1.f : .8f + .4f * chance(l, i, 4)), tall = wide * (float)l->decal->tall;
        const V3 p = add(mid->at, add(mul(side, cosf(a) * r), mul(up, sinf(a) * r)));
        Struck h;
        if (!strike(l, add(p, mul(mid->out, .5f * far + .1f)), mul(mid->out, -1.f), far + .2f, true, &h) || dot(h.out, mid->out) < .3f || upon(out, from, h.at, .45f * leastf(wide, tall))) continue;
        DecalLaid o = boxed(l, h.at, h.out, upward(h.out), k->turn.is ? k->turn.v : l->as.turns ? 360. * (double)chance(l, i, 5) : 6. * (double)(chance(l, i, 5) - .5f), wide, picked(l, (uint32_t)(out->n - from)));
        if (under(l, &o) + 1e-4f < (float)l->as.whole) continue;
        PUSH(l->m, *out, o);
    }
    if (out->n - from < k->n.v) short_of(l, k->n.v, out->n - from, "wider round=", said);
    return out->n > from || bad(l, "round= farther, or wide= smaller", "put() %.*s: none of %u finds room within %.4g metres of there", SAID(k->sheet), k->n.v, k->round.v);
}
/// How well what is as large as the mark lies there, looking that way: 1 where all under it looks so too. `way`: the way most of that looks.
static float fits(Lying *l, V3 at, V3 out, float wide, V3 *way) {
    enum { N = 5 };
    const DecalLaid o = boxed(l, at, out, upward(out), 0., wide, 0);
    const float reach = mostf(.35f * leastf(o.wide, o.tall), .06f);
    V3 met[N * N];
    int had = 0;
    float own = 0.f, best = 0.f;
    for (int i = 0; i < N * N; i++) {
        const float x = ((float)(i % N) + .5f) / (float)N - .5f, y = ((float)(i / N) + .5f) / (float)N - .5f;
        Struck s;
        if (!strike(l, add(add(o.at, mul(o.right, x * o.wide * .92f)), add(mul(o.up, y * o.tall * .92f), mul(o.out, reach))), mul(o.out, -1.f), 2.f * reach, true, &s) || dot(s.out, o.out) < .35f) continue;
        SPOT(met, had++) = s.out;
        own += dot(s.out, o.out);
    }
    for (int i = 0; i < had; i++) {
        float sum = 0.f;
        for (int k = 0; k < had; k++) sum += dot(SPOT(met, i), SPOT(met, k));
        if (sum > best) { best = sum; *way = SPOT(met, i); }
    }
    return own / (float)(N * N);
}
/// The nearest face to where somebody pointed may be a strap's bevel or a moulding's edge: where it lies much better on what is round that, it lies there.
static void faced(Lying *l, Struck *h, float wide) {
    const V3 TO[] = {h->out, {{h->out.c[0], h->out.c[1], 0.f}}, {{0.f, 0.f, h->out.c[2]}}};
    V3 out = h->out, way = h->out;
    float own = 0.f, best = 0.f;
    for (size_t i = 0; i < sizeof TO / sizeof *TO; i++) {
        if (len(SPOT(TO, i)) < .2f) continue;
        const float is = fits(l, h->at, unit(SPOT(TO, i)), wide, &way), then = is > 0.f ? fits(l, h->at, way, wide, &way) : 0.f;
        if (!i) own = is;
        if (then > best) { best = then; out = way; }
    }
    Struck s;
    const float reach = mostf(.35f * wide * leastf(1.f, (float)l->decal->tall), .06f);
    if (best < own + .2f || !strike(l, add(h->at, mul(out, reach)), mul(out, -1.f), 2.f * reach, true, &s) || dot(s.out, out) < .35f) return;
    *h = (Struck){s.at, out, h->t, s.thing};
}
static bool one(Lying *l, DecalLaids *out, RTexts *said) {
    const RMark *k = l->mark;
    Struck h;
    if (!thrown_at(l, k->at.v, &h)) return bad(l, k->way.is ? "way= points from at= to what it is to hit" : k->above ? "at=(x, y) where there is a floor" : "at= on a surface, or way= which way it is thrown from there", k->way.is ? "put() %.*s hits nothing on its way" : "put() %.*s: nothing is within a metre of there for it to lie on", SAID(k->sheet));
    // Thrown at a back it lies on that side all the same; but from a surface off it is meant for its front.
    if (k->way.is && dot(h.out, slim(k->way.v)) > 0.f && h.t > .02f) h.out = mul(h.out, -1.f);
    const float wide = k->wide.is ? (float)k->wide.v : (float)l->decal->wide;
    if (!k->way.is && !k->above) faced(l, &h, wide);
    if (k->n.is) return about(l, &h, out, said);
    const uint32_t i = (uint32_t)out->n;
    const uint32_t pick = k->pick.is ? k->pick.v : noise_hash((int32_t)i, 9, 1, (uint32_t)k->seed) % l->decal->n;
    DecalLaid o = boxed(l, h.at, h.out, upward(h.out), k->turn.is ? k->turn.v : 0., wide, pick);
    under(l, &o);
    PUSH(l->m, *out, o);
    return true;
}
/// A line of few points as somebody walks or drives it: its corners cut, and cut again.
static D3s rounded(Mem *m, D3s p) {
    for (int turn = 0; turn < 3 && p.n > 2 && p.n < 2000; turn++) {
        D3s o = {0};
        PUSH(m, o, p.p[0]);
        for (size_t i = 0; i + 1 < p.n; i++) {
            if (i) PUSH(m, o, dadd(dmul(p.p[i], .75), dmul(p.p[i + 1], .25)));
            if (i + 2 < p.n) PUSH(m, o, dadd(dmul(p.p[i], .25), dmul(p.p[i + 1], .75)));
        }
        PUSH(m, o, p.p[p.n - 1]);
        p = o;
    }
    return p;
}
static bool lined(Lying *l, DecalLaids *out) {
    const RMark *k = l->mark;
    const D3s way_ = rounded(l->m, k->along);
    Reals sums = {0};
    double all = 0.;
    PUSH(l->m, sums, 0.);
    for (size_t i = 1; i < way_.n; i++) { all += dlen(dsub(way_.p[i], way_.p[i - 1])); PUSH(l->m, sums, all); }
    if (!(all > 1e-6)) return bad(l, NULL, "put() `along` goes nowhere: its points are all one");
    const float wide = k->wide.is ? (float)k->wide.v : (float)l->decal->wide, tall = wide * (float)l->decal->tall;
    const bool feet = recipe_is(l->decal->kind, "footprint") || recipe_is(l->decal->kind, "imprint"), paws = feet && l->decal->like.is && (recipe_is(l->decal->like.v, "paw") || recipe_is(l->decal->like.v, "hoof"));
    // What runs goes on from piece to piece, each short enough to follow a bend; feet step, the left and the right; the rest lie side by side.
    const float whole_ = l->as.runs ? (float)(l->grid.mark[1] / l->grid.mark[0]) * wide : tall;
    double step = k->every.is ? k->every.v : l->as.runs ? 1. : feet ? (double)tall * (paws ? 4. : 2.3) : (double)tall * 1.05;
    const float part = l->as.runs ? 1.f / ceilf(whole_ * (way_.n > 2 ? 2.5f : 1.f)) : 1.f;           // of the sheet's height, each piece of what runs has
    if (l->as.runs) step = all / most(round(all / (double)(whole_ * part)), 1.);
    // A lane's dashes are three metres and the gaps between them half as long again; narrower ones shorter, as a park's are.
    const bool dashed = recipe_is(l->decal->kind, "line") && l->decal->like.is && recipe_is(l->decal->like.v, "dashed");
    const double dash = most(round(3. * (double)wide / .15 / step), 1.), lap = dash + most(round(dash * 1.5), 1.);
    if (all / step > 4096.) return bad(l, "every= more metres", "put() `along` is %.4g metres long: %.0f marks, more than 4096", all, all / step);
    const uint32_t pick = k->pick.is ? k->pick.v : noise_hash(3, 9, 1, (uint32_t)k->seed) % l->decal->n;
    const size_t from = out->n;
    size_t at = 1;
    uint32_t i = 0;
    for (double d = l->as.runs ? step * .5 : 0.; d <= all + 1e-6; d += step, i++) {
        while (at + 1 < sums.n && sums.p[at] < d) at++;
        const D3 a = way_.p[at - 1], b = way_.p[at];
        const double t = within((d - sums.p[at - 1]) / most(sums.p[at] - sums.p[at - 1], 1e-9), 0., 1.);
        D3 p = dadd(a, dmul(dsub(b, a), t));
        V3 way = unit(slim(dsub(b, a)));
        Struck h;
        if (!thrown_at(l, p, &h)) continue;
        uint32_t which = k->pick.is || l->as.runs ? pick : picked(l, i);
        if (feet) {
            // Beside the line by half a hip, a little off each time.
            const bool right = i % 2;
            const V3 side = unit(cross(way, h.out));
            const float off = wide * (paws ? .75f : .95f) * (right ? 1.f : -1.f) + wide * .12f * (chance(l, i, 7) - .5f);
            for (int q = 0; q < 3; q++) p.c[q] += (double)(side.c[q] * off);
            if (!thrown_at(l, p, &h)) continue;
            if (!k->pick.is) which = (uint32_t)(which / 2 * 2 + (right ? 1 : 0)) % l->decal->n;
        }
        const double turn = (k->turn.is ? k->turn.v : 0.) + (feet ? (i % 2 ? -5. : 5.) + 6. * (double)(chance(l, i, 8) - .5f) : l->as.turns && !k->turn.is && !l->as.runs ? 360. * (double)chance(l, i, 5) : 0.);
        if (dashed && fmod((double)i, lap) >= dash) continue;
        DecalLaid o = boxed(l, h.at, h.out, way, turn, wide, which);
        if (l->as.runs) {
            // Its part of the sheet, which goes on where the last ended.
            const float v = 1.f - part * (float)(i % (uint32_t)lround(1. / (double)part));
            o.tall = (float)step * 1.004f;
            o.cell[1] = v - part; o.cell[3] = v;
        }
        if (under(l, &o) < .3f) continue;
        PUSH(l->m, *out, o);
    }
    return out->n > from || bad(l, "at the height of what it is to lie on, or as (x, y) for the top of what is there", "put() %.*s along a line: nothing is within a metre of it", SAID(k->sheet));
}

// ---- the skin
typedef struct { V3 p, n; } Corner;
/// The triangles of a thing that come into a box, in the box's own ways, cut to it.
static void cut_out(Lying *l, const DecalLaid *o, float lift, DecalLot *to, double metres) {
    const V3 half = v3(o->wide * .5f, o->tall * .5f, o->deep);
    Box3 whole = {v3(INFINITY, INFINITY, INFINITY), v3(-INFINITY, -INFINITY, -INFINITY)};
    V3 edge[8];
    for (int k = 0; k < 8; k++) { const V3 p = add(o->at, add(add(mul(o->right, k & 1 ? half.c[0] : -half.c[0]), mul(o->up, k & 2 ? half.c[1] : -half.c[1])), mul(o->out, k & 4 ? half.c[2] : -half.c[2]))); edge[k] = p; whole.lo = lower(whole.lo, p); whole.hi = upper(whole.hi, p); }
    for (size_t i = 0; i < l->all.n; i++) {
        const Stood *s = &l->all.p[i];
        bool apart = !s->on;
        for (int k = 0; k < 3; k++) apart |= s->box.lo.c[k] > whole.hi.c[k] || s->box.hi.c[k] < whole.lo.c[k];
        if (apart) continue;
        const Bvh *t = tree_of(l, s);
        const Tree *own = &AT(l->trees, s->tree);
        Box3 b = {v3(INFINITY, INFINITY, INFINITY), v3(-INFINITY, -INFINITY, -INFINITY)};
        for (int k = 0; k < 8; k++) { const V3 p = into(s, edge[k]); b.lo = lower(b.lo, p); b.hi = upper(b.hi, p); }
        Ids open = {0};
        if (t->nodes.n) PUSH(l->m, open, 0);
        while (open.n) {
            const BvhNode *n = &AT(t->nodes, open.p[--open.n]);
            bool off = false;
            for (int k = 0; k < 3; k++) off |= n->lo.c[k] > b.hi.c[k] || n->hi.c[k] < b.lo.c[k];
            if (off) continue;
            if (!n->count) { PUSH(l->m, open, n->first); PUSH(l->m, open, n->right); continue; }
            for (uint32_t q = 0; q < n->count; q++) {
                const uint32_t tri = AT(t->order, n->first + q);
                const V3 way = turn_by(&s->of->xf, face_out(t, tri));
                if (dot(way, o->out) < .2f) continue;
                Corner c[2][12];
                int many = 3, now = 0;
                for (uint32_t k = 0; k < 3; k++) {
                    const V3 p = sub(xf_point(&s->of->xf, AT(t->tris, tri).p[k]), o->at);
                    V3 nn = way;
                    if (own->normal) {
                        const size_t at = own->by == BY_CORNER ? (size_t)tri * 3 + k : own->by == BY_POINT ? AT(s->of->mesh->corners, (size_t)tri * 3 + k) : tri;
                        nn = turn_by(&s->of->xf, AT(*own->normal, at));
                        if (!(dot(nn, way) > .1f)) nn = way;
                    }
                    c[0][k] = (Corner){v3(dot(p, o->right), dot(p, o->up), dot(p, o->out)), nn};
                }
                for (int side = 0; side < 6 && many; side++) {
                    const int axis = side / 2;
                    const float sign = side % 2 ? 1.f : -1.f, h = half.c[axis];
                    int to_ = 0;
                    for (int k = 0; k < many; k++) {
                        const Corner a = c[now][k], z = c[now][(k + 1) % many];
                        const float da = h - sign * a.p.c[axis], dz = h - sign * z.p.c[axis];
                        if (da >= 0.f) c[1 - now][to_++] = a;
                        if ((da >= 0.f) != (dz >= 0.f)) { const float f = da / (da - dz); c[1 - now][to_++] = (Corner){lerp(a.p, z.p, f), lerp(a.n, z.n, f)}; }
                    }
                    many = to_;
                    now = 1 - now;
                }
                for (int k = 2; k < many; k++) {
                    const Corner *v[3] = {&c[now][0], &c[now][k - 1], &c[now][k]};
                    for (int j = 0; j < 3; j++) {
                        const V3 p = add(o->at, add(add(mul(o->right, v[j]->p.c[0]), mul(o->up, v[j]->p.c[1])), add(mul(o->out, v[j]->p.c[2]), mul(way, lift))));
                        const float u = v[j]->p.c[0] / o->wide + .5f, w = v[j]->p.c[1] / o->tall + .5f;
                        PUSH(l->m, to->at, p);
                        PUSH(l->m, to->normal, unit(v[j]->n));
                        PUSH(l->m, to->uv, ((V2){{(float)metres * (o->cell[0] + (o->cell[2] - o->cell[0]) * u), 1.f - (float)metres * (o->cell[3] + (o->cell[1] - o->cell[3]) * w)}}));
                    }
                }
            }
        }
    }
}

bool decal_lie(Mem *m, const RRecipe *r, const DecalOns *there, unsigned threads, DecalLots *out, RTexts *said, DecalWrong *wrong) {
    Mem own;
    mem_open(&own);
    Lying l = {.m = &own, .r = r, .threads = threads, .wrong = wrong};
    DecalLots lots = {0};
    RTexts words = {0};
    bool ok = true;
    stand(&l, there);
    for (size_t i = 0; ok && i < r->marks.n; i++) {
        const RMark *k = l.mark = &r->marks.p[i];
        const RTile *t = NULL;
        for (size_t j = 0; j < r->tiles.n; j++) if (r->tiles.p[j].decal && recipe_alike(r->tiles.p[j].name, k->sheet)) t = &r->tiles.p[j];
        if (!t) { ok = bad(&l, NULL, "put() %.*s: there is no such sheet", SAID(k->sheet)); break; }
        if (!l.all.n) { ok = bad(&l, "put() what it is to lie on first: put(\"SM_Wall\", (0, 0, 0))", "put() %.*s: nothing stands there for a mark to lie on", SAID(k->sheet)); break; }
        l.decal = t->decal;
        l.as = decal_as(decal_kind(t->decal->kind.p), t->decal->like.is ? t->decal->like.v.p : NULL);
        l.grid = decal_grid(t->decal->n, t->decal->wide, t->decal->tall, l.as.runs);
        for (size_t j = 0; j < l.all.n; j++) { Stood *s = &l.all.p[j]; s->on = !k->on.n; for (size_t q = 0; q < k->on.n; q++) s->on |= recipe_alike(k->on.p[q], s->of->name); }
        for (size_t q = 0; ok && q < k->on.n; q++) { bool is = false; for (size_t j = 0; j < l.all.n; j++) is |= recipe_alike(k->on.p[q], l.all.p[j].of->name); if (!is) ok = bad(&l, "put() it too, or name what is put", "put() on=%.*s: none of that stands in the level", SAID(k->on.p[q])); }
        if (!ok) break;
        size_t at = 0;
        while (at < lots.n && !recipe_alike(lots.p[at].sheet, t->name)) at++;
        if (at == lots.n) PUSH(&own, lots, (DecalLot){.sheet = t->name});
        DecalLot *lot = &AT(lots, at);
        const size_t from = lot->laid.n;
        ok = k->at.is ? one(&l, &lot->laid, &words) : k->along.n ? lined(&l, &lot->laid) : strewn(&l, &lot->laid, &words);
        // What is thrown later lies on what was thrown before it.
        for (size_t j = from; ok && j < lot->laid.n; j++) cut_out(&l, &lot->laid.p[j], .0010f + .0004f * (float)at + .00004f * (float)(j % 9), lot, t->metres);
    }
    if (ok) { *out = lots; for (size_t i = 0; i < words.n; i++) PUSH(&own, *said, words.p[i]); }
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*said), MEM_ROOT(*wrong));
    return ok;
}
