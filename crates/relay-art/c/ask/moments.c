// The things of a picture while its lens is open, and the paper they stand on. The C of `Moments`, `backed` and `paper` of
// src/render/draw.rs.
#include "ask/draw.h"

/// The most straight pieces the way of a thing is made of while the lens is open.
enum { PIECES = 32, GRAIN = 4096 };

/// The middle one is what a picture without a shutter has, to the bit.
static DrawCell when(const DrawCell *c, float open, size_t k, size_t n) { return cell_at(c, k * 2 == n ? 0.f : open * ((float)k / (float)n - .5f)); }
typedef struct { const Mesh *meshes, *half; const Xf *places, *put; size_t meshes_n, half_n, n; const Eye *eye; uint32_t across; Floats most; } Way;
static V3 at(const Way *w, size_t k, size_t v) { return xf_point(&w->places[k], AT(w->meshes[k < w->meshes_n ? k : w->meshes_n - 1].at, v)); }
static void goes(void *of, size_t from, size_t to) {
    Way *w = of;
    float o = 0.f;
    for (size_t v = from; v < to; v++) { V3 a = at(w, 0, v), b = at(w, 1, v), c = at(w, 2, v); o = mostf(o, (len(sub(b, a)) + len(sub(c, b))) / eye_pixel(w->eye, b, w->across)); }
    AT(w->most, from / GRAIN) = o;
}
static void strays(void *of, size_t from, size_t to) {
    Way *w = of;
    float o = 0.f;
    for (size_t v = from; v < to; v++) for (size_t k = 0; k < w->n; k++) {
        V3 a = at(w, k, v), b = at(w, k + 1, v), p = xf_point(&w->put[k], AT((k < w->half_n ? &w->half[k] : &w->meshes[0])->at, v));
        o = mostf(o, len(sub(mul(add(a, b), .5f), p)) / eye_pixel(w->eye, p, w->across));
    }
    AT(w->most, from / GRAIN) = o;
}
static float most_of(Mem *m, Way *w, size_t verts, Job job, unsigned threads) {
    float o = 0.f;
    w->most = (Floats){0};
    SIZED(m, w->most, (verts + GRAIN - 1) / GRAIN);
    share(verts, GRAIN, threads, job, w);
    for (size_t i = 0; i < w->most.n; i++) o = mostf(o, w->most.p[i]);
    return o;
}
LIST(Mesh, Meshes);
LIST(Xf, Xfs);
static void one(Mem *m, const DrawSet *all, size_t i, const DrawCell *c, float open, const Eye *eye, uint32_t across, size_t room, unsigned threads, DrawMoved *out) {
    const Given *g = &all->given[i];
    int clip = all->clips[i];
    bool own;
    Meshes meshes = {0};
    Xfs places = {0};
    *out = (DrawMoved){0};
    if (!(open > 0.f && (clip >= 0 || draw_goes(g) || c->rate != 0.f))) {
        PUSH(m, meshes, draw_mesh(m, g, clip, c, &own));
        PUSH(m, places, draw_place(g, c));
        *out = (DrawMoved){meshes.p, 1, places.p, 1, 0.f};
        return;
    }
    size_t n = 2;
    for (size_t k = 0; k <= n; k++) {
        DrawCell x = when(c, open, k, n);
        if (clip >= 0) PUSH(m, meshes, draw_mesh(m, g, clip, &x, &own));
        PUSH(m, places, draw_place(g, &x));
    }
    if (clip < 0) PUSH(m, meshes, draw_mesh(m, g, -1, c, &own));
    size_t verts = meshes.p[0].at.n;
    Way w = {.meshes = meshes.p, .meshes_n = meshes.n, .places = places.p, .n = n, .eye = eye, .across = across};
    float blur = most_of(m, &w, verts, goes, threads);
    while (n < PIECES && blur > .3f && meshes.p[0].corners.n * (n * 2 + 1) <= room) {
        Meshes half = {0}, more = {0};
        Xfs put = {0}, finer = {0};
        for (size_t k = 0; k < n; k++) {
            DrawCell x = when(c, open, k * 2 + 1, n * 2);
            if (clip >= 0) PUSH(m, half, draw_mesh(m, g, clip, &x, &own));
            PUSH(m, put, draw_place(g, &x));
        }
        w = (Way){.meshes = meshes.p, .meshes_n = meshes.n, .half = half.p, .half_n = half.n, .places = places.p, .put = put.p, .n = n, .eye = eye, .across = across};
        if (most_of(m, &w, verts, strays, threads) < .3f) break;
        for (size_t k = 0; k <= n * 2; k++) {
            if (clip >= 0) PUSH(m, more, k % 2 ? AT(half, k / 2) : AT(meshes, k / 2));
            PUSH(m, finer, k % 2 ? AT(put, k / 2) : AT(places, k / 2));
        }
        if (clip >= 0) meshes = more;
        places = finer;
        n *= 2;
    }
    *out = (DrawMoved){meshes.p, meshes.n, places.p, places.n, blur};
}
DrawMoveds draw_moments(Mem *m, const DrawSet *all, const DrawCell *c, float open, const Eye *eye, uint32_t across, size_t room, unsigned threads, float *blur, size_t *many) {
    DrawMoveds out = {0};
    *blur = 0.f;
    *many = 1;
    for (size_t i = 0; i < all->n; i++) { DrawMoved x; one(m, all, i, c, open, eye, across, room, threads, &x); PUSH(m, out, x); if (x.many > *many) *many = x.many; }
    // All have as many as the one with the most: between its own, each goes straight.
    for (size_t i = 0; i < all->n; i++) {
        DrawMoved *x = &AT(out, i);
        const Given *g = &all->given[i];
        *blur = mostf(*blur, x->blur);
        // One that does not move has one moment: it is the same at all of them.
        if (x->many > 1 && x->many < *many) {
            Meshes meshes = {0};
            Xfs places = {0};
            for (size_t k = 0; k < *many; k++) {
                bool own;
                DrawCell w = when(c, open, k, *many - 1);
                if (x->n > 1) PUSH(m, meshes, draw_mesh(m, g, all->clips[i], &w, &own));
                PUSH(m, places, draw_place(g, &w));
            }
            if (x->n > 1) { x->meshes = meshes.p; x->n = meshes.n; }
            x->places = places.p;
            x->many = places.n;
        }
        // Strips of hair say which way that goes on them; of a thing there are many of they are lit as cloth is.
        for (size_t k = 0; k < x->n && !g->many.n; k++) { Mesh o; if (hair_combed(m, &x->meshes[k], g->mats.p, g->mats.n, &o)) x->meshes[k] = o; }
    }
    return out;
}

Mesh draw_paper(Mem *m, float z, V3 mid, float r, V3 back, bool curve) {
    typedef struct { V2 at, way; } Line;
    LIST(Line, LineList);
    LineList line = {0};
    V3 to = hypotf(back.c[0], back.c[1]) < 1e-3f ? v3(0.f, -1.f, 0.f) : unit(v3(back.c[0], back.c[1], 0.f)), side = v3(-to.c[1], to.c[0], 0.f);
    // Forward and up along the paper, from behind the camera to over the subject.
    PUSH(m, line, (Line){{{60.f, 0.f}}, {{0.f, 1.f}}});
    if (curve) {
        const float start = -4.5f, bend = 4.f;
        for (int i = 0; i <= 24; i++) { float a = (float)i / 24.f * (PI_F / 2.f), s = sinf(a), c = cosf(a); PUSH(m, line, (Line){{{start - bend * s, bend * (1.f - c)}}, {{s, c}}}); }
        PUSH(m, line, (Line){{{start - bend, 40.f}}, {{1.f, 0.f}}});
    } else PUSH(m, line, (Line){{{-400.f, 0.f}}, {{0.f, 1.f}}});
    float wide_ = curve ? 60.f : 400.f, along = -0.f;
    V3s points = {0}, normal = {0};
    V2s uv = {0}, uvs = {0};
    Tris tris = {0};
    Ids mat = {0};
    for (size_t i = 0; i < line.n; i++) {
        const Line *l = &line.p[i];
        if (i) along += hypotf(line.p[i - 1].at.c[0] - l->at.c[0], line.p[i - 1].at.c[1] - l->at.c[1]);
        for (int k = 0; k < 2; k++) {
            float x = k ? wide_ : -wide_;
            PUSH(m, points, add(v3(mid.c[0], mid.c[1], z), add(add(mul(to, l->at.c[0] * r), mul(side, x * r)), v3(0.f, 0.f, l->at.c[1] * r))));
            // One metre of paper is one of its picture.
            PUSH(m, uv, (V2){{x * r, along * r}});
        }
    }
    for (uint32_t i = 0; i + 1 < line.n; i++) {
        PUSH(m, tris, (Tri){{i * 2, i * 2 + 1, i * 2 + 2}});
        PUSH(m, tris, (Tri){{i * 2 + 1, i * 2 + 3, i * 2 + 2}});
    }
    for (size_t f = 0; f < tris.n; f++) {
        for (int k = 0; k < 3; k++) { uint32_t v = tris.p[f].v[k]; V2 w = AT(line, v / 2).way; PUSH(m, normal, unit(add(mul(to, w.c[0]), v3(0.f, 0.f, w.c[1])))); PUSH(m, uvs, AT(uv, v)); }
        PUSH(m, mat, curve && f >= 2);
    }
    Mesh o = mesh_of_tris(m, points, tris);
    Data n = {.kind = OF_V3}, u = {.kind = OF_V2}, a = {.kind = OF_U32};
    n.v3 = normal;
    u.v2 = uvs;
    a.u32 = mat;
    if (!mesh_set(m, &o, "normal", BY_CORNER, &n) || !mesh_set(m, &o, "uv", BY_CORNER, &u) || !mesh_set(m, &o, "mat", BY_FACE, &a)) give_up("a sheet of paper with layers of another length");
    return o;
}
