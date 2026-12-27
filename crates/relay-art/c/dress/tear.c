// Whether cloth holds together as a body moves in it: src/rig/tear.rs in C. What gives a sleeve away that parts from its armhole is that the
// cloth between them is drawn out to several times its size.
#include "dress/in.h"
#include "dress/moves.h"

enum { TIMES = 12 };                                         // poses of a clip that are looked at
#define TORN 3.f                                             // what is drawn out further than this has come apart
#define LONGER 0.012f                                        // a side is this much longer, metres

typedef struct { float area, longer; uint32_t v; } Worst;
LIST(Worst, Worsts);
LIST(Worsts, WorstsList);
typedef struct {
    Mem *m; const Figure *f; const Clip *c; const TearLook *look; const Ids *worn; Ids cloth; Tris tris;
    float k; uint32_t most; size_t step; WorstsList seen;
} Tearing;
static void torn_some(void *of, size_t from, size_t to) {
    Tearing *w = of;
    V3s rest = w->f->mesh.at;
    for (size_t p = from; p < to; p++) {
        size_t i = p * w->step;
        V3s at = rig_posed(w->m, w->f, AT(w->c->frames, i), i < w->c->morphs.n ? w->c->morphs.p[i] : (Floats){0}, 1);
        Worsts out = {0};
        ZEROES(w->m, out, (size_t)w->most + 1);
        Ids bad = {0};
        ZEROES(w->m, bad, w->worn->n);
        bool any = false;
        for (size_t n = 0; n < w->cloth.n; n++) {
            uint32_t t = w->cloth.p[n], g = AT(*w->worn, t) / 2;
            const uint32_t *v = AT(w->tris, t).v;
            float longer = 0.f;
            for (int k = 0; k < 3; k++) {
                uint32_t a = v[k], b = v[(k + 1) % 3];
                float l = len(sub(AT(at, a), AT(at, b))), r = len(sub(AT(rest, a), AT(rest, b)));
                longer = mostf(longer, l > r * TORN ? l - r : 0.f);
            }
            if (longer < LONGER * w->k) continue;
            bad.p[t] = g;
            any = true;
            Worst *o = &AT(out, g);
            if (longer > o->longer) { o->longer = longer; o->v = v[0]; }
        }
        // How much of it one sees, from where one sees the most: what is drawn out between two thighs is not looked at.
        for (size_t s = 0; any && s < w->look->sides; s++) {
            Floats here = {0};
            ZEROES(w->m, here, (size_t)w->most + 1);
            SeenFaces shown = w->look->shown(w->look->of, w->m, at, s);
            for (size_t k = 0; k < shown.n; k++) AT(here, AT(bad, shown.p[k].face)) += shown.p[k].area;
            for (uint32_t g = 1; g <= w->most; g++) out.p[g].area = mostf(out.p[g].area, here.p[g]);
        }
        AT(w->seen, p) = out;
    }
}
Tears tear_of(Mem *m, const Figure *f, const Clip *c, const TearLook *look, unsigned threads) {
    Tears o = {0};
    Ids worn = dress_layer(&f->mesh, "worn"), part = dress_layer(&f->mesh, "part"), mats = dress_layer(&f->mesh, "mat");
    if (!c->frames.n || !look->has) return o;
    Tearing w = {.m = m, .f = f, .c = c, .look = look, .worn = &worn, .tris = dress_tris(m, &f->mesh), .k = dress_size(m, f), .step = (c->frames.n + TIMES - 1) / TIMES};
    // The outer side of each garment.
    for (size_t t = 0; t < w.tris.n && t < worn.n; t++) if (worn.p[t] > 0 && worn.p[t] % 2 == 0) { PUSH(m, w.cloth, (uint32_t)t); if (worn.p[t] / 2 > w.most) w.most = worn.p[t] / 2; }
    ZEROES(m, w.seen, (c->frames.n + w.step - 1) / w.step);
    share(w.seen.n, 1, threads, torn_some, &w);
    for (uint32_t g = 1; g <= w.most; g++) {
        size_t i = 0, wide_ = 0;
        // The last of those alike.
        for (size_t p = 1; p < w.seen.n; p++) {
            if (rank(w.seen.p[p].p[g].area) >= rank(w.seen.p[i].p[g].area)) i = p;
            if (rank(w.seen.p[p].p[g].longer) >= rank(w.seen.p[wide_].p[g].longer)) wide_ = p;
        }
        float area = w.seen.p[i].p[g].area;
        Worst much = w.seen.p[wide_].p[g];
        if (area <= 0.f) continue;
        uint32_t t = 0;
        for (size_t n = 0; n < w.cloth.n; n++) if (worn.p[w.cloth.p[n]] / 2 == g) { t = w.cloth.p[n]; break; }
        const char *name = "";
        if (part.n && AT(part, t) < f->parts.n) name = f->parts.p[part.p[t]];
        if (!name[0] && mats.n && AT(mats, t) < f->mats.n) name = f->mats.p[mats.p[t]];
        V3 at = rig_there(m, f, c->frames.p[i * w.step], much.v);
        for (int k = 0; k < 3; k++) at.c[k] = roundf(at.c[k] * 100.f) / 100.f;
        PUSH(m, o, (Tear){name, roundf(much.longer * 1e4f) / 10.f, roundf(area * 1e5f) / 10.f, roundf((float)(i * w.step) / c->fps * 100.f) / 100.f, AT(f->joints, AT(f->skin, much.v).c[0].bone).name, at});
    }
    // Worst first; of two alike the one that was first.
    for (size_t a = 1; a < o.n; a++) for (size_t b = a; b && rank(o.p[b].cm2) > rank(o.p[b - 1].cm2); b--) { Tear x = o.p[b]; o.p[b] = o.p[b - 1]; o.p[b - 1] = x; }
    return o;
}

V3s tear_gaps(Mem *m, V3s at, Tris tris, V3s hems, float near) {
    Keyeds all = {0}, spare = {0};
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) PUSH(m, all, (Keyed){side_key(tris.p[t].v[k], tris.p[t].v[(k + 1) % 3]), 0});
    sort_keyed(m, &all, &spare, 1);
    V3s o = {0};
    for (size_t i = 0; i < all.n; i++) {
        uint64_t k = all.p[i].key;
        if ((i && all.p[i - 1].key == k) || (i + 1 < all.n && all.p[i + 1].key == k)) continue;
        V3 p = mul(add(AT(at, k >> 32), AT(at, (uint32_t)k)), 0.5f);
        bool far = true;
        for (size_t h = 0; far && h < hems.n; h++) far = len(sub(p, hems.p[h])) > near;
        if (far) PUSH(m, o, p);
    }
    return o;
}
