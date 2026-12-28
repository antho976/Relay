// src/rig/mend.rs in C.
#include "dress/in.h"
#include "dress/mend.h"

bool mend_takes(const Mended *d) { for (size_t i = 0; i < d->gone.n; i++) if (d->gone.p[i].n) return true; return false; }

static Figure without(Mem *m, const Figure *f, Ids gone) {
    Flags keep = {0};
    SIZED(m, keep, faces_of(&f->mesh));
    FILL(keep, true);
    for (size_t i = 0; i < gone.n; i++) if (gone.p[i] < keep.n) keep.p[gone.p[i]] = false;
    Figure o = dress_part(m, f, keep);
    // Which point each is now.
    Ids to = {0};
    SIZED(m, to, f->mesh.at.n);
    FILL(to, NO_POINT);
    size_t at = 0;
    for (size_t t = 0; t < keep.n; t++) if (keep.p[t]) for (uint32_t c = AT(f->mesh.from, t); c < AT(f->mesh.from, t + 1); c++, at++) AT(to, AT(f->mesh.corners, c)) = AT(o.mesh.corners, at);
    for (size_t i = 0; i < f->morphs.n; i++) {
        Morph one = {.name = f->morphs.p[i].name};
        for (size_t k = 0; k < f->morphs.p[i].moves.n; k++) { __auto_type v = f->morphs.p[i].moves.p[k]; if (AT(to, v.v) != NO_POINT) { v.v = to.p[v.v]; PUSH(m, one.moves, v); } }
        PUSH(m, o.morphs, one);
    }
    return o;
}
static Morphs both(Mem *m, Morphs a, Morphs b) { Morphs o = SAME_OF(m, a); for (size_t i = 0; i < b.n; i++) PUSH(m, o, b.p[i]); return o; }

void mend_onto(Mem *m, const Mended *d, Figure *f, Figure *lods, size_t n) {
    if (d->shapes.n) {
        Clips clips = SAME_OF(m, f->clips);
        for (size_t i = 0; i < clips.n && i < d->amounts.n; i++) {
            Clip *c = &clips.p[i];
            const FloatsList *by = &d->amounts.p[i];
            FloatsList now = {0};
            SIZED(m, now, c->morphs.n ? c->morphs.n : c->frames.n);
            for (size_t t = 0; t < now.n; t++) {
                Floats one = {0};
                if (c->morphs.n) one = SAME_OF(m, c->morphs.p[t]); else ZEROES(m, one, f->morphs.n);
                if (t < by->n) for (size_t k = 0; k < by->p[t].n; k++) PUSH(m, one, by->p[t].p[k]);
                now.p[t] = one;
            }
            c->morphs = now;
        }
        f->clips = clips;
        f->morphs = both(m, f->morphs, d->shapes);
        for (size_t i = 0; i < n && i < d->lods.n; i++) lods[i].morphs = both(m, lods[i].morphs, d->lods.p[i]);
    }
    for (size_t i = 0; i < d->gone.n && i <= n; i++) if (d->gone.p[i].n) { Figure *of = i ? &lods[i - 1] : f; *of = without(m, of, d->gone.p[i]); }
}

static uint32_t bits_of(float x) { uint32_t b; memcpy(&b, &x, 4); return b; }

Mended mend_for(Mem *m, const Mended *d, const Figure *f, const Figure *lods, size_t n, const MendAsk *ask) {
    if (!d->gone.n) return *d;
    // A sparser version keeps points of the whole one where they were.
    V3s at = f->mesh.at;
    Threes places = threes_of(m, at.n);
    Ids last = {0};
    bool is;
    for (size_t i = 0; i < at.n; i++) {
        uint32_t k = threes_at(&places, bits_of(at.p[i].c[0]), bits_of(at.p[i].c[1]), bits_of(at.p[i].c[2]), &is);
        if (is) PUSH(m, last, (uint32_t)i); else AT(last, k) = (uint32_t)i;
    }
    Mended o = {.shapes = d->shapes, .amounts = d->amounts};
    Ids moved = {0};
    SIZED(m, moved, at.n);
    for (size_t l = 0; l < n; l++) {
        Ids of = {0};
        V3s own = lods[l].mesh.at;
        SIZED(m, of, own.n);
        for (size_t i = 0; i < own.n; i++) { uint32_t k = threes_at(&places, bits_of(own.p[i].c[0]), bits_of(own.p[i].c[1]), bits_of(own.p[i].c[2]), &is); of.p[i] = k < last.n ? last.p[k] : NO_POINT; }
        Morphs less = {0};
        for (size_t s = 0; s < d->shapes.n; s++) {
            const Morph *whole = &d->shapes.p[s];
            FILL(moved, NO_POINT);
            for (size_t k = 0; k < whole->moves.n; k++) if (whole->moves.p[k].v < moved.n) moved.p[whole->moves.p[k].v] = (uint32_t)k;
            Morph one = {.name = whole->name};
            for (size_t i = 0; i < of.n; i++) {
                if (of.p[i] == NO_POINT || moved.p[of.p[i]] == NO_POINT) continue;
                __auto_type v = whole->moves.p[moved.p[of.p[i]]];
                v.v = (uint32_t)i;
                PUSH(m, one.moves, v);
            }
            PUSH(m, less, one);
        }
        PUSH(m, o.lods, less);
    }
    // As they lie with their shapes on.
    Figure whole = *f;
    LIST(Figure, Figures);
    Figures less = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, less, lods[i]);
    mend_onto(m, &o, &whole, less.p, n);
    PUSH(m, o.gone, d->gone.p[0]);
    for (size_t i = 0; i < n; i++) PUSH(m, o.gone, ask->never(ask->of, m, &less.p[i], whole.clips));
    return o;
}
Mended mend_of(Mem *m, const Figure *f, const Figure *lods, size_t n, const MendAsk *ask) {
    Ids worn = dress_layer(&f->mesh, "worn");
    bool any = false;
    for (size_t i = 0; i < worn.n; i++) any = any || worn.p[i];
    if (!f->clips.n || !any) return (Mended){0};
    Mended o = {0};
    ask->flexed(ask->of, m, f, &o.shapes, &o.amounts);
    Figure whole = *f;
    mend_onto(m, &o, &whole, NULL, 0);
    PUSH(m, o.gone, ask->never(ask->of, m, &whole, whole.clips));
    return mend_for(m, &o, f, lods, n, ask);
}
