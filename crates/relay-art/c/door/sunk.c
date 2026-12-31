// What a coat hides of the form it grows on: said while the maker still has the numbers of the coat in hand (groom/sunk.h).
#include "door/door.h"
#include "groom/sunk.h"

/// Of a mesh only the loose pieces that hairs are rooted on: not the ground under it, nor its eyes.
static Mesh grown_on(Mem *m, const Mesh *skin, const GroomOver *h, unsigned threads) {
    const Ids piece = door_loose(m, skin);
    const Tri3s tris = mesh_tri3s(m, skin->at, skin->corners);
    const Bvh tree = bvh_on(m, tris, threads);
    Ids roots = {0};
    Flags keep = {0};
    SIZED(m, roots, piece.n); SIZED(m, keep, piece.n);
    FILL(roots, 0);
    const size_t step = h->many / 4000 + 1;
    size_t all = 0, at = 0;
    for (size_t i = 0; i < h->many; i++) {
        Near n;
        if (i % step == 0 && bvh_nearest(&tree, h->at[at], INFINITY, &n)) { AT(roots, AT(piece, n.tri))++; all++; }
        at += h->counts[i];
    }
    for (size_t f = 0; f < piece.n; f++) AT(keep, f) = AT(roots, AT(piece, f)) * 50 > all;
    return mesh_keep(m, skin, keep);
}
void door_sunken(Door *d, const Mesh *skin, const GroomOver *h) {
    Mem *m = d->m;
    if (!h->many || !faces_of(skin)) return;
    const Mesh on = grown_on(m, skin, h, d->threads);
    const GroomSunks l = groom_sunk(m, &on, h, d->threads);
    if (!l.n) return;
    const GroomSunk *s = &AT(l, 0);
    float reach = 0.f;
    for (size_t i = 0; i < l.n && i < 4; i++) reach = mostf(reach, AT(l, i).reach);
    const char *more = "";
    for (size_t i = 1; i < l.n && i < 4; i++) more = jot_fmt(m, "%s%s(%.3f, %.3f, %.3f)", more, i > 1 ? ", " : l.n > 2 ? "; so are those over " : "; so is the one over ", (double)AT(l, i).over.c[0], (double)AT(l, i).over.c[1], (double)AT(l, i).over.c[2]);
    door_note(d, "wrong", jot_fmt(m, "a line cut into the skin is hidden by the hair along it: from (%.3f, %.3f, %.3f) over (%.3f, %.3f, %.3f) to (%.3f, %.3f, %.3f), %.1f mm deep under %.1f mm of hair, %.0f %% of it seen%s. Fix: none rooted within %.0f mm of it, or length= short and lie= away from it there: art_spec(\"hair\")",
        (double)s->from.c[0], (double)s->from.c[1], (double)s->from.c[2], (double)s->over.c[0], (double)s->over.c[1], (double)s->over.c[2], (double)s->to.c[0], (double)s->to.c[1], (double)s->to.c[2],
        (double)s->deep * 1e3, (double)s->thick * 1e3, (double)s->seen * 100., more, (double)ceilf(reach * 1e3f)));
}
/// The same of a mesh whose hairs were made in several calls: a skin, and `hair_many`, `hair_at`, `hair_wide`, `hair_color` as door_coat answers them.
const char *door_sunk(Door *d) {
    Mem *m = d->m;
    const ImportArray *a[4];
    static const char *const OF[] = {"hair_many", "hair_at", "hair_wide", "hair_color"};
    for (size_t k = 0; k < 4; k++) if (!(SPOT(a, k) = door_any(d, SPOT(OF, k)))) return jot_fmt(m, "sunk wants the array `%s` as well", SPOT(OF, k));
    if (a[0]->deep * a[0]->each != 1 || a[1]->deep != 1 || a[1]->each != 3 || a[2]->deep * a[2]->each != 1 || a[2]->rows != a[1]->rows || a[3]->deep != 1 || a[3]->each != 3 || a[3]->rows != a[1]->rows) return "sunk takes hair_many (hairs), hair_at and hair_color (points, 3) and hair_wide (points)";
    Ids many = {0};
    V3s at = {0}, color = {0};
    Floats wide_ = {0};
    size_t sum = 0;
    for (size_t i = 0; i < a[0]->rows; i++) {
        const double n = import_at(a[0], i, 0, 0);
        if (!(n >= 2. && n <= 1000.)) return jot_fmt(m, "hair %zu has %g points: 2 to 1000", i, n);
        PUSH(m, many, (uint32_t)n);
        sum += place(n);
    }
    if (sum != a[1]->rows) return jot_fmt(m, "the hairs have %zu points by `hair_many`, and `hair_at` has %zu", sum, a[1]->rows);
    for (size_t i = 0; i < sum; i++) {
        V3 p, c;
        for (size_t k = 0; k < 3; k++) { p.c[k] = (float)import_at(a[1], i, 0, k); c.c[k] = (float)import_at(a[3], i, 0, k); }
        for (size_t k = 0; k < 3; k++) if (!(fabsf(p.c[k]) < 1e4f) || !(fabsf(c.c[k]) < 1e4f)) return jot_fmt(m, "point %zu of the hairs is no number, or nowhere near", i);
        const float w = (float)import_at(a[2], i, 0, 0);
        if (!(w >= 0.f && w < 1.f)) return jot_fmt(m, "point %zu of the hairs is %g m wide", i, (double)w);
        PUSH(m, at, p); PUSH(m, color, c); PUSH(m, wide_, w);
    }
    door_sunken(d, &d->in.p[0].mesh, &(GroomOver){.at = at.p, .counts = many.p, .wide = wide_.p, .color = color.p, .many = many.n});
    return NULL;
}
