// What a finished model has beside its shape: the ways its corners face, sparser versions for far away, what an engine collides with.
#include "door/door.h"
#include "bones/in.h"
#include "model/model.h"

V3s door_ways_of(Mem *m, const Mesh *of, double sharp, unsigned threads) {
    // Each triangle knows itself, for one without area is gone once its points are put together.
    Mem own;
    mem_open(&own);
    Mesh t = mesh_bare(&own, of, NULL);
    Ids self = {0};
    SIZED(&own, self, faces_of(of));
    for (size_t f = 0; f < self.n; f++) self.p[f] = (uint32_t)f;
    (void)mesh_give(&own, &t, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = self});
    const Finished got = finish_asset(&own, "door", &t, &(Done){.collide = COLLIDE_NO, .sharp = sharp}, NULL, 0, NULL, threads);
    const Layer *n = mesh_layer(&got.mesh, "normal"), *which = mesh_layer(&got.mesh, "part");
    V3s out = {0};
    SIZED(m, out, faces_of(of) * 3);
    for (size_t f = 0; f < self.n; f++) { const V3 w = unit(face_way(of, f)); for (size_t k = 0; k < 3; k++) out.p[f * 3 + k] = w; }
    // Its corners may begin elsewhere: each is told by where it is.
    for (size_t f = 0; n && which && f < faces_of(&got.mesh); f++) {
        const size_t is = AT(which->data.u32, f);
        for (size_t k = 0; k < 3; k++) {
            const V3 p = AT(of->at, AT(of->corners, is * 3 + k));
            size_t at = k;
            for (size_t j = 0; j < 3; j++) { const V3 q = AT(got.mesh.at, AT(got.mesh.corners, f * 3 + (k + j) % 3)); if (len(sub(p, q)) <= 2e-6f) { at = (k + j) % 3; break; } }
            AT(out, is * 3 + k) = AT(n->data.v3, f * 3 + at);
        }
    }
    mem_close(&own);
    return out;
}
bool door_sparser(Mem *m, const Mesh *of, size_t tris, Mesh *out) {
    bool fair;
    return !solid_sparser(m, of, tris, solid_thin_far, NULL, (Ids){0}, &fair, out) && faces_of(out);
}
const char *door_ways(Door *d) {
    const Mesh *of = &d->in.p[0].mesh;
    const double sharp = door_real(d, "sharp", 50.);
    if (!(sharp >= 0. && sharp <= 180.)) return jot_fmt(d->m, "sharp is from how many degrees on an edge stays one, 0 to 180, not %g", sharp);
    const V3s n = door_ways_of(d->m, of, sharp, d->threads);
    door_give(d, "n", n.p, faces_of(of), 3, 3, 'f', 4);
    const Layer *uv = mesh_layer(of, "uv");
    if (!uv) return NULL;
    Mesh t = mesh_bare(d->m, of, NULL);
    (void)mesh_give(d->m, &t, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = n});
    const Tangents way = finish_tangents(d->m, &t, uv->data.v2);
    door_give(d, "t", way.p, faces_of(of), 3, 4, 'f', 4);
    return NULL;
}

const char *door_far(Door *d) {
    Mem *m = d->m;
    Mesh of = d->in.p[0].mesh;
    const Tree *l = jot_get(d->req, "tris");
    const size_t faces = faces_of(&of);
    if (l->kind != JSON_LIST || !l->n || l->n > 8) return "far() takes how many triangles each sparser version has, or its share of them: [.5, .2, .05], eight at most";
    if (!mesh_layer(&of, "normal")) (void)mesh_give(m, &of, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = door_ways_of(m, &of, door_real(d, "sharp", 50.), d->threads)});
    const Layer *mat = mesh_layer(&of, "mat");
    Mesh all = {0};
    Ids each = {0};
    for (size_t i = 0; i < l->n; i++) {
        double x = 0.;
        if (!jot_f64(l->p[i].is, &x) || !(x > 0.)) return jot_fmt(m, "far(): the %zu. is a share of the triangles, or how many: .5 or 2000", i + 1);
        const size_t n = x < 1. ? place((double)faces * x) : place(x);
        bool fair;
        Mesh one;
        const Why why = n >= faces ? NULL : solid_sparser(m, &of, n > 4 ? n : 4, solid_thin_far, NULL, mat ? mat->data.u32 : (Ids){0}, &fair, &one);
        if (why) return why;
        if (n >= faces) one = of;
        // Which came of which is told by how many each has: v and f of all are one list.
        PUSH(m, each, (uint32_t)one.at.n); PUSH(m, each, (uint32_t)faces_of(&one));
        mesh_add(m, &all, &one);
    }
    door_give_mesh(d, &all);
    door_give(d, "each", each.p, l->n, 1, 2, 'u', 4);
    return NULL;
}

/// Which shell each face is of, as the parts a recipe has: a knob on a door is then a piece of its own, not cut up along the door's lines.
/// Only where every shell is closed and right side out, and none is a wire that by itself would be too thin to count.
static void shells_told(Mem *m, Mesh *of) {
    enum { SHELLS = 32 };
    size_t n;
    const Ids point = bones_shells(m, of, &n);
    if (n < 2 || n > SHELLS) return;
    typedef struct { Box3 box; D3 way; double all, room; } Shell;
    Shell s[SHELLS];
    for (size_t i = 0; i < n; i++) s[i] = (Shell){.box = {v3(INFINITY, INFINITY, INFINITY), v3(-INFINITY, -INFINITY, -INFINITY)}};
    Ids part = {0};
    const V3 from = AT(of->at, 0);
    for (size_t f = 0; f < faces_of(of); f++) {
        const uint32_t a = AT(of->from, f), b = AT(of->from, f + 1);
        Shell *x = &SPOT(s, AT(point, AT(of->corners, a)));
        PUSH(m, part, (uint32_t)(x - s));
        const D3 p = wide(sub(AT(of->at, AT(of->corners, a)), from));
        for (uint32_t c = a; c < b; c++) { const V3 q = AT(of->at, AT(of->corners, c)); x->box.lo = lower(x->box.lo, q); x->box.hi = upper(x->box.hi, q); }
        for (uint32_t c = a + 1; c + 1 < b; c++) {
            const D3 q = wide(sub(AT(of->at, AT(of->corners, c)), from)), r = wide(sub(AT(of->at, AT(of->corners, c + 1)), from)), w = dcross(dsub(q, p), dsub(r, p));
            x->way = dadd(x->way, w); x->all += sqrt(ddot(w, w)); x->room += ddot(p, w);
        }
    }
    Box3 whole = {v3(INFINITY, INFINITY, INFINITY), v3(-INFINITY, -INFINITY, -INFINITY)};
    for (size_t i = 0; i < n; i++) { whole.lo = lower(whole.lo, s[i].box.lo); whole.hi = upper(whole.hi, s[i].box.hi); }
    const V3 e = sub(whole.hi, whole.lo);
    const float size = mostf(mostf(e.c[0], e.c[1]), e.c[2]);
    for (size_t i = 0; i < n; i++) {
        const V3 w = sub(s[i].box.hi, s[i].box.lo);
        if (!(s[i].room > 0.) || sqrt(ddot(s[i].way, s[i].way)) > s[i].all * 1e-3) return;
        if ((w.c[0] < .01f) + (w.c[1] < .01f) + (w.c[2] < .01f) >= 2 && mostf(mostf(w.c[0], w.c[1]), w.c[2]) > size * .1f) return;
    }
    (void)mesh_give(m, of, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = part});
}
const char *door_collide(Door *d) {
    Mem *m = d->m;
    static const struct { const char *is; Collide as; } HOWS[] = {{"hull", COLLIDE_HULL}, {"mesh", COLLIDE_MESH}, {"convex", COLLIDE_CONVEX}, {"box", COLLIDE_BOX}, {"ball", COLLIDE_BALL}, {"capsule", COLLIDE_CAPSULE}};
    Text t = {"mesh", 4};
    (void)jot_word(jot_get(d->req, "how"), &t);
    size_t k = 0;
    while (k < sizeof HOWS / sizeof *HOWS && !jot_alike(t, jot_t(HOWS[k].is))) k++;
    if (k == sizeof HOWS / sizeof *HOWS) return jot_fmt(m, "collide() is \"mesh\" (convex pieces, openings stay open), \"hull\", \"convex\" (pieces= at most), \"box\", \"ball\" or \"capsule\", not %s", jot_quoted(m, t));
    const double pieces = door_real(d, "pieces", 8.);
    if (!(pieces >= 1. && pieces <= 256.)) return jot_fmt(m, "pieces is how many convex pieces at most, 1 to 256, not %g", pieces);
    Mesh of = mesh_bare(m, &d->in.p[0].mesh, NULL);
    if (HOWS[k].as == COLLIDE_MESH) shells_told(m, &of);
    const Finished f = finish_asset(m, "it", &of, &(Done){.collide = HOWS[k].as, .pieces = (uint32_t)pieces, .sharp = 180.}, NULL, 0, NULL, d->threads);
    if (f.note) return f.note;
    if (!f.collision.n) return "nothing of it can be collided with: it is flat";
    Mesh all = {0};
    Ids each = {0};
    for (size_t i = 0; i < f.collision.n; i++) {
        const Mesh one = mesh_triangulate(m, &f.collision.p[i]);
        PUSH(m, each, (uint32_t)one.at.n); PUSH(m, each, (uint32_t)faces_of(&one));
        mesh_add(m, &all, &one);
    }
    door_give_mesh(d, &all);
    door_give(d, "each", each.p, f.collision.n, 1, 2, 'u', 4);
    return NULL;
}
