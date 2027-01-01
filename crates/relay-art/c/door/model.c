// What a finished model has beside its shape: the ways its corners face, what an engine collides with.
#include "door/door.h"
#include "base/sort.h"
#include "bones/in.h"
#include "model/model.h"

typedef struct { const Mesh *of, *got; const V3s *n; const Ids *which; V3s out; } Waying;
static void by_themselves(void *of, size_t from, size_t to) {
    Waying *w = of;
    for (size_t f = from; f < to; f++) { const V3 x = unit(face_way(w->of, f)); for (size_t k = 0; k < 3; k++) AT(w->out, f * 3 + k) = x; }
}
static void as_welded(void *of, size_t from, size_t to) {
    Waying *w = of;
    // Its corners may begin elsewhere: each is told by where it is.
    for (size_t f = from; f < to; f++) {
        const size_t is = AT(*w->which, f);
        for (size_t k = 0; k < 3; k++) {
            const V3 p = AT(w->of->at, AT(w->of->corners, is * 3 + k));
            size_t at = k;
            for (size_t j = 0; j < 3; j++) { const V3 q = AT(w->got->at, AT(w->got->corners, f * 3 + (k + j) % 3)); if (len(sub(p, q)) <= 2e-6f) { at = (k + j) % 3; break; } }
            AT(w->out, is * 3 + k) = AT(*w->n, f * 3 + at);
        }
    }
}
static uint64_t place_key(V3 p) { uint64_t h = 1; for (int k = 0; k < 3; k++) { uint32_t u; const float x = p.c[k] + 0.f; memcpy(&u, &x, 4); h ^= u; h ^= h >> 31; h *= 0x9e3779b97f4a7c15u; h ^= h >> 29; } return h; }
/// A triangle without area looks nowhere, and a way of no length is no number as soon as somebody makes it one long: such a corner looks as the largest triangle that has one at that
/// place does; where none has, as another corner of its own; and where nothing has any, up.
static void none_nowhere(const Mesh *of, V3s *n) {
    #define WAYLESS(i) (!(dot(n->p[i], n->p[i]) > .25f))
    size_t i = 0;
    while (i < n->n && !WAYLESS(i)) i++;
    if (i == n->n) return;
    Mem own;
    mem_open(&own);
    Keyeds by = {0}, spare = {0};
    Ids bad = {0};
    for (i = 0; i < n->n; i++) if (WAYLESS(i)) PUSH(&own, bad, (uint32_t)i); else PUSH(&own, by, ((Keyed){place_key(AT(of->at, AT(of->corners, i))), (uint32_t)i}));
    sort_keyed(&own, &by, &spare, 1);
    V3s found = {0};
    for (size_t k = 0; k < bad.n; k++) {
        const uint64_t key = place_key(AT(of->at, AT(of->corners, bad.p[k])));
        size_t lo = 0, hi = by.n;
        while (lo < hi) { const size_t mid = lo + (hi - lo) / 2; if (by.p[mid].key < key) lo = mid + 1; else hi = mid; }
        V3 way = v3(0.f, 0.f, 0.f);
        float large = -1.f;
        for (; lo < by.n && by.p[lo].key == key; lo++) { const float a = len(face_way(of, by.p[lo].v / 3)); if (a > large) { large = a; way = AT(*n, by.p[lo].v); } }
        PUSH(&own, found, way);
    }
    for (size_t k = 0; k < bad.n; k++) n->p[bad.p[k]] = found.p[k];
    for (size_t k = 0; k < bad.n; k++) {
        const size_t c = bad.p[k], f = c / 3 * 3;
        for (size_t j = f; j < f + 3 && WAYLESS(c); j++) if (!WAYLESS(j)) n->p[c] = AT(*n, j);
        if (WAYLESS(c)) n->p[c] = v3(0.f, 0.f, 1.f);
    }
    #undef WAYLESS
    mem_close(&own);
}
V3s door_ways_of(Mem *m, const Mesh *of, double sharp, unsigned threads) {
    // Each triangle knows itself, for one without area is gone once its points are put together.
    Mem own;
    mem_open(&own);
    Mesh t = mesh_bare(&own, of, NULL);
    Ids self = {0};
    SIZED(&own, self, faces_of(of));
    for (size_t f = 0; f < self.n; f++) self.p[f] = (uint32_t)f;
    (void)mesh_give(&own, &t, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = self});
    const Mesh got = finish_ways(&own, &t, sharp, threads);
    const Layer *n = mesh_layer(&got, "normal"), *which = mesh_layer(&got, "part");
    Waying w = {.of = of, .got = &got};
    SIZED(m, w.out, faces_of(of) * 3);
    share(faces_of(of), 4096, threads, by_themselves, &w);
    if (n && which) { w.n = &n->data.v3; w.which = &which->data.u32; share(faces_of(&got), 4096, threads, as_welded, &w); }
    mem_close(&own);
    none_nowhere(of, &w.out);
    return w.out;
}
bool door_sparser(Mem *m, const Mesh *of, size_t tris, Mesh *out) {
    bool fair;
    return !solid_sparser(m, of, tris, solid_thin_far, NULL, (Ids){0}, &fair, out) && faces_of(out);
}
/// How many triangles are shaded as if they looked the other way, and their share of the skin.
static size_t from_behind(const Mesh *of, V3s n, double *share_) {
    size_t many = 0;
    double all = 0., off = 0.;
    for (uint32_t f = 0; f < faces_of(of); f++) {
        const V3 way = face_way(of, f);
        const double a = (double)len(way);
        all += a;
        if (dot(add(add(AT(n, (size_t)f * 3), AT(n, (size_t)f * 3 + 1)), AT(n, (size_t)f * 3 + 2)), way) < 0.f) { many++; off += a; }
    }
    *share_ = all > 0. ? off / all : 0.;
    return many;
}
/// Shaded round over a fold that turns by more than a right angle, the smaller side of it is lit from behind: specks, dark where it should be bright.
static void behind_told(Door *d, const Mesh *of, V3s n, double sharp) {
    double part, less;
    const size_t many = from_behind(of, n, &part);
    if (many < 100 || part < 5e-4) return;
    static const double TRY[] = {90., 75., 60., 50.};
    const char *mend = NULL;
    for (size_t i = 0; i < sizeof TRY / sizeof *TRY && !mend; i++) if (SPOT(TRY, i) < sharp) {
        const size_t left = from_behind(of, door_ways_of(d->m, of, SPOT(TRY, i), d->threads), &less);
        if (left * 50 <= many) mend = jot_fmt(d->m, "sharp=%g leaves %zu", SPOT(TRY, i), left);
    }
    door_note(d, "wrong", jot_fmt(d->m, "normals(%g): %zu of %zu triangles (%.2g %%) are lit from behind, so dark specks: %s", sharp, many, faces_of(of), part * 100.,
        mend ? jot_fmt(d->m, "it is round over folds sharper than a right angle. Fix: %s", mend) : "they lie the other way round than those beside them. Fix: m.outward() first"));
}
const char *door_ways(Door *d) {
    const Mesh *of = &d->in.p[0].mesh;
    const double sharp = door_real(d, "sharp", 50.);
    if (!(sharp >= 0. && sharp <= 180.)) return jot_fmt(d->m, "sharp is from how many degrees on an edge stays one, 0 to 180, not %g", sharp);
    const V3s n = door_ways_of(d->m, of, sharp, d->threads);
    door_give(d, "n", n.p, faces_of(of), 3, 3, 'f', 4);
    behind_told(d, of, n, sharp);
    const Layer *uv = mesh_layer(of, "uv");
    if (!uv) return NULL;
    Mesh t = mesh_bare(d->m, of, NULL);
    (void)mesh_give(d->m, &t, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = n});
    const Tangents way = finish_tangents(d->m, &t, uv->data.v2);
    door_give(d, "t", way.p, faces_of(of), 3, 4, 'f', 4);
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
