// src/rig/pieces.rs in C: what a figure is put together from, looked at part by part. Which of them hold its triangles, and which touch nothing.
#include <float.h>
#include "rig/rig.h"

/// The name a part goes by, of what the recipe called it; NULL for the body's own.
static const char *named(const Figure *f, size_t p) { return p < f->parts.n && *f->parts.p[p] ? f->parts.p[p] : NULL; }
static const Ids *u32s(const Mesh *m, const char *name) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }

typedef struct { const char *name; size_t n; } Count;
LIST(Count, Counts);
static void count(Mem *m, Counts *to, const char *name, size_t n) {
    for (size_t i = 0; i < to->n; i++) if (!strcmp(to->p[i].name, name)) { to->p[i].n += n; return; }
    PUSH(m, *to, (Count){name, n});
}
bool pieces_budget(Mem *m, const Figure *f, const char *class_, size_t budget, RigFinding *out) {
    size_t n = faces_of(&f->mesh), skin = 0;
    if (n <= budget) return false;
    const Ids *part = u32s(&f->mesh, "part"), *mat = u32s(&f->mesh, "mat");
    Ats parts = {0}, mats = {0};
    SIZED(m, parts, f->parts.n);
    SIZED(m, mats, f->mats.n);
    FILL(parts, 0);
    FILL(mats, 0);
    for (size_t t = 0; t < n; t++) {
        if (part && t < part->n && named(f, part->p[t])) parts.p[part->p[t]]++;
        else if (mat && t < mat->n && mat->p[t] < mats.n) mats.p[mat->p[t]]++;
        else skin++;
    }
    Counts sum = {0};
    for (size_t i = 0; i < parts.n; i++) if (parts.p[i]) count(m, &sum, f->parts.p[i], parts.p[i]);
    for (size_t i = 0; i < mats.n; i++) if (mats.p[i]) count(m, &sum, f->mats.p[i], mats.p[i]);
    if (skin) count(m, &sum, "its skin", skin);
    const char *all = "";
    for (int k = 0; k < 3; k++) {
        size_t b = NO_BONE;
        for (size_t i = 0; i < sum.n; i++) if (sum.p[i].n && (b == NO_BONE || sum.p[i].n > sum.p[b].n || (sum.p[i].n == sum.p[b].n && strcmp(sum.p[i].name, sum.p[b].name) < 0))) b = i;
        if (b == NO_BONE) break;
        all = rig_words(m, "%s%s%s %zu", all, k ? ", " : "", sum.p[b].name, sum.p[b].n);
        sum.p[b].n = 0;
    }
    *out = (RigFinding){.check = "budget", .message = rig_words(m, "%zu triangles, over the %zu budget of class %s; most are in %s", n, budget, class_, all),
        .fix = rig_words(m, "f.done(tris=%zu) thins all of it, where that is missed least; drawn by Nanite it is well as it is: a larger budget for its class in art.toml", budget)};
    return true;
}

static Piece empty(const char *name) { return (Piece){.name = name, .lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), .hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)}; }
static void put(Mem *m, Piece *o, Tri3 t) { for (int k = 0; k < 3; k++) { o->lo = lower(o->lo, t.p[k]); o->hi = upper(o->hi, t.p[k]); } PUSH(m, o->tris, t); }
static float clear(const Piece *a, const Piece *b) {
    float far = 0.f;
    for (int k = 0; k < 3; k++) far = mostf(far, mostf(mostf(b->lo.c[k] - a->hi.c[k], a->lo.c[k] - b->hi.c[k]), 0.f));
    return far;
}
static void grown(Mem *m, Piece *p, unsigned threads) { if (!p->grown) { p->tree = bvh_new(m, p->tris, threads); p->grown = true; } }
static size_t step_of(const Piece *p) { size_t s = p->tris.n / 4000 + (p->tris.n % 4000 != 0); return s ? s : 1; }

/// How far two things are apart, as well as their points tell it; 0 where one runs through the other or lies in it.
static float apart(const Piece *a, const Piece *b, float enough) {
    const Piece *two[2] = {a, b};
    float near = FLT_MAX;
    for (int i = 0; i < 2; i++) {
        const Piece *p = two[i], *o = two[1 - i];
        size_t step = step_of(p);
        for (size_t t = 0; t < p->tris.n; t += step) for (int k = 0; k < 3; k++) {
            Near n;
            if (bvh_nearest(&o->tree, p->tris.p[t].p[k], near, &n)) near = leastf(near, n.d);
            if (near <= enough) return near;
        }
    }
    // A long bar through a ball, or a ball in a box: no point of the one is near the other's skin.
    for (int i = 0; i < 2; i++) {
        const Piece *p = two[i], *o = two[1 - i];
        size_t step = step_of(p);
        Hit h;
        for (size_t t = 0; t < p->tris.n; t += step) for (int k = 0; k < 3; k++) if (bvh_between(&o->tree, p->tris.p[t].p[k], p->tris.p[t].p[(k + 1) % 3], &h)) return 0.f;
        V3 from = AT(p->tris, 0).p[0];
        bool in_it = false;
        while (bvh_ray(&o->tree, from, v3(0.0131f, 0.0071f, 1.f), 1e4f, &h)) {
            in_it = !in_it;
            float on = h.t + 1e-4f;
            V3 next = v3(from.c[0] + 0.0131f * on, from.c[1] + 0.0071f * on, from.c[2] + on);
            // Kilometres out so little more is no more: to the next number there is, or it meets the same face for ever.
            if (!memcmp(&next, &from, sizeof from)) next.c[2] = nextafterf(from.c[2], FLT_MAX);
            from = next;
        }
        if (in_it) return 0.f;
    }
    return near;
}

Pieces pieces_new(Mem *m, const Mesh *mesh, Ids part, size_t n) {
    Pieces all = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, all, empty(NULL));
    for (size_t f = 0; f < faces_of(mesh); f++) {
        Piece *o = &AT(all, AT(part, f));
        for (uint32_t a = mesh->from.p[f], k = a + 1; k + 1 < mesh->from.p[f + 1]; k++) put(m, o, (Tri3){{AT(mesh->at, AT(mesh->corners, a)), AT(mesh->at, AT(mesh->corners, k)), AT(mesh->at, AT(mesh->corners, k + 1))}});
    }
    return all;
}
float pieces_gap(Mem *m, Pieces *p, size_t a, size_t b, float enough, unsigned threads) {
    Piece *x = &AT(*p, a), *y = &AT(*p, b);
    float far = clear(x, y);
    if ((far > enough && enough > 0.f) || !x->tris.n || !y->tris.n) return far;
    grown(m, x, threads);
    grown(m, y, threads);
    return apart(x, y, enough);
}

static float bulk(const Piece *p) { float s = 1.f; for (int k = 0; k < 3; k++) s *= mostf(p->hi.c[k] - p->lo.c[k], 1e-3f); return s; }
RigFindings pieces_floating(Mem *m, const Figure *f, unsigned threads) {
    RigFindings out = {0};
    const Ids *part = u32s(&f->mesh, "part");
    if (!part) return out;
    // The body, with all that nobody named: skin, eyes, claws, strips of hair. Then a piece for each thing put on.
    Pieces all = {0};
    Ats of = {0};
    PUSH(m, all, empty(NULL));
    SIZED(m, of, f->parts.n);
    FILL(of, 0);
    for (size_t t = 0; t < f->mesh.corners.n / 3; t++) {
        size_t p = AT(*part, t), k = 0;
        const char *name = named(f, p);
        if (name) { if (!of.p[p]) { of.p[p] = all.n; PUSH(m, all, empty(name)); } k = of.p[p]; }
        const uint32_t *v = f->mesh.corners.p + 3 * t;
        put(m, &all.p[k], (Tri3){{AT(f->mesh.at, v[0]), AT(f->mesh.at, v[1]), AT(f->mesh.at, v[2])}});
    }
    if (all.n < 2) return out;
    // With no body of its own (a machine of parts), the largest of them is what the rest is held by.
    if (!all.p[0].tris.n) {
        all.p++; all.n--; all.cap = 0;
        size_t large = 0;
        for (size_t i = 1; i < all.n; i++) if (rank(bulk(&all.p[i])) >= rank(bulk(&all.p[large]))) large = i;
        Piece x = all.p[0];
        all.p[0] = all.p[large];
        all.p[large] = x;
    }
    Box3 box;
    float tall = 1.f;
    if (mesh_box(&f->mesh, &box)) { tall = 0.f; for (int k = 0; k < 3; k++) tall = mostf(tall, box.hi.c[k] - box.lo.c[k]); }
    // Plate stands off the skin and a strap off the plate: less than this is how things are worn.
    float near = mostf(tall * 0.015f, 0.004f);
    Flags held = {0};
    Ats next = {0};
    SIZED(m, held, all.n);
    FILL(held, 0);
    held.p[0] = 1;
    PUSH(m, next, 0);
    // From the body outward: what touches it, then what touches that.
    while (next.n) {
        size_t k = next.p[--next.n];
        for (size_t i = 0; i < all.n; i++) {
            if (i == k || held.p[i] || clear(&all.p[i], &all.p[k]) > near) continue;
            grown(m, &all.p[i], threads);
            grown(m, &all.p[k], threads);
            if (apart(&all.p[i], &all.p[k], near) <= near) { held.p[i] = 1; PUSH(m, next, i); }
        }
    }
    for (size_t i = 0; i < all.n; i++) {
        if (held.p[i]) continue;
        // What hangs together floats as one thing, the steel and the wood of an axe: told once.
        Ats one = {0};
        PUSH(m, one, i);
        held.p[i] = 2;
        for (size_t at = 0; at < one.n; at++) for (size_t q = 0; q < all.n; q++) {
            if (held.p[q] || pieces_gap(m, &all, one.p[at], q, near, threads) > near) continue;
            held.p[q] = 2;
            PUSH(m, one, q);
        }
        float gap = FLT_MAX;
        for (size_t at = 0; at < one.n; at++) {
            // The others from the nearest box on, those as near as each other as they stand.
            const Piece *own = &all.p[one.p[at]];
            Flags seen = {0};
            SIZED(m, seen, all.n);
            size_t left = 0;
            for (size_t q = 0; q < all.n; q++) { bool of_it = false; for (size_t k = 0; k < one.n; k++) of_it |= one.p[k] == q; seen.p[q] = of_it; left += !of_it; }
            for (; left > 0; left--) {
                size_t k = NO_BONE;
                for (size_t q = 0; q < all.n; q++) if (!seen.p[q] && (k == NO_BONE || rank(clear(own, &all.p[q])) < rank(clear(own, &all.p[k])))) k = q;
                AT(seen, k) = 1;
                if (clear(own, &all.p[k]) >= gap) break;
                gap = leastf(gap, pieces_gap(m, &all, one.p[at], k, 0.f, threads));
            }
        }
        const char *name = all.p[i].name ? all.p[i].name : "";
        if (one.n > 1) name = rig_words(m, "%s (with %s%s)", name, all.p[one.p[1]].name ? all.p[one.p[1]].name : "", one.n > 2 ? rig_words(m, " and %zu more", one.n - 2) : "");
        RigFinding o = {.check = "floats", .message = rig_words(m, "%s floats %s cm from the rest of %s", name, rig_num(m, roundf(gap * 1000.f) / 10.f), f->name),
            .fix = "move it onto what holds it (at=\"spine_03+0,-.1,.05\" is a place off a bone), or leave it if it hovers there on purpose"};
        for (size_t k = 0; k < one.n; k++) PUSH(m, o.of, all.p[one.p[k]].name ? all.p[one.p[k]].name : "");
        PUSH(m, out, o);
    }
    return out;
}
