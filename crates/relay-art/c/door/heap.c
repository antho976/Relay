// A maker's own pieces let fall onto his own ground and walls (physics/heap.h). Two files: the pieces one after another, `each` (points, triangles) of every
// one of them; and all they fall on, joined.
#include "door/door.h"
#include "physics/heap.h"

/// The meshes that lie one behind another in a file, as `each` cuts them.
const char *door_each(Door *d, const DoorIn *of, DoorMeshes *out) {
    Mem *m = d->m; const Mesh *all = &of->mesh; const char *why; size_t rows = 0, v = 0, f = 0;
    for (size_t i = 0; i < of->all.n; i++) if (!strcmp(of->all.p[i].name, "each")) rows = of->all.p[i].rows;
    const ImportArray *each = rows ? door_array(m, of, "each", rows, 1, 2, &why) : NULL;
    if (!each) return "the pieces come with `each`, how many points and triangles every one has";
    for (size_t i = 0; i < rows; i++) {
        const double nv = import_at(each, i, 0, 0), nf = import_at(each, i, 0, 1);
        if (!(nv >= 1. && nv <= (double)(all->at.n - v) && nf >= 1. && nf <= (double)(faces_of(all) - f))) return jot_fmt(m, "`each`[%zu] is %g points and %g triangles, and there are not so many left", i, nv, nf);
        V3s at = {0}; Tris tris = {0}; Mesh one;
        for (size_t k = 0; k < (size_t)nv; k++) PUSH(m, at, all->at.p[v + k]);
        for (size_t k = 0; k < (size_t)nf; k++) {
            Tri t;
            for (size_t c = 0; c < 3; c++) { t.v[c] = AT(all->corners, (f + k) * 3 + c); if (t.v[c] < v || t.v[c] >= v + (size_t)nv) return jot_fmt(m, "piece %zu has a triangle on another's points", i); t.v[c] -= (uint32_t)v; }
            PUSH(m, tris, t);
        }
        one = mesh_of_tris(m, at, tris);
        const Layer *mat = mesh_layer(all, "mat"), *uv = mesh_layer(all, "uv");
        if (mat) { Ids l = {0}; for (size_t k = 0; k < (size_t)nf; k++) PUSH(m, l, AT(mat->data.u32, f + k)); (void)mesh_give(m, &one, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = l}); }
        if (uv) { V2s l = {0}; for (size_t k = 0; k < (size_t)nf * 3; k++) PUSH(m, l, AT(uv->data.v2, f * 3 + k)); (void)mesh_give(m, &one, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = l}); }
        PUSH(m, *out, one);
        v += (size_t)nv; f += (size_t)nf;
    }
    return NULL;
}
static bool reals_at(const Tree *l, size_t n, double *out) {
    if (l->kind != JSON_LIST || l->n != n) return false;
    for (size_t i = 0; i < n; i++) if (!jot_f64(jot_at(l, i), &out[i]) || !(fabs(out[i]) < 1e6)) return false;
    return true;
}
static void told_at(Door *d, const char *key, size_t n, D3 at) {
    Mem *m = d->m;
    if (!n) return;
    Tree *l = jot_list(m);
    jot_push(m, l, jot_whole(m, (int64_t)n));
    for (int k = 0; k < 3; k++) jot_push(m, l, jot_real(m, round(at.c[k] * 1e3) / 1e3));
    jot_set(m, d->say, key, l);
}
static PhTris tris_under(Mem *m, const Mesh *on) {
    PhTris o = {0};
    for (size_t f = 0; f < faces_of(on); f++) { PhTri t; for (size_t k = 0; k < 3; k++) t.p[k] = wide(AT(on->at, AT(on->corners, f * 3 + k))); PUSH(m, o, t); }
    return o;
}
const char *door_heap(Door *d) {
    Mem *m = d->m; DoorMeshes each = {0}; const char *why = door_each(d, &d->in.p[0], &each); const Tree *n = jot_get(d->req, "n"), *size = jot_get(d->req, "sizes"), *at = jot_get(d->req, "at"), *cost = jot_get(d->req, "cost");
    HeapAsk ask = {.steep = door_real(d, "steep", 35.), .core = jot_yes(jot_get(d->req, "core")), .cover = door_real(d, "cover", 0.), .seed = (uint64_t)within(door_real(d, "seed", 1.), 0., 4e9), .threads = d->threads, .go_on = d->go_on, .tris = within(door_real(d, "tris", 0.), 0., 1e12), .of_ = d->of};
    double total = 0.; Text stuff;
    if (why) return why;
    if (!(ask.steep >= 5. && ask.steep <= 60.)) return "steep is how steep it lies, 5 to 60 degrees";
    if (!(ask.cover >= 0. && ask.cover < 1e3)) return "cover is how deep the pieces lie over the core, in metres";
    if (jot_word(jot_get(d->req, "stuff"), &stuff)) { ask.stuff = jot_word_of(m, stuff); if (!phys_stuff_named(ask.stuff)) return jot_fmt(m, "nothing is known of %s: stone, brick, wood, glass, steel ..", ask.stuff); }
    if (size->kind != JSON_LIST || size->n != each.n || (!jot_none(n) && (n->kind != JSON_LIST || n->n != each.n)) || (!jot_none(cost) && (cost->kind != JSON_LIST || cost->n != each.n))) return "heap() wants a size from and to, and a number, for each piece";
    for (size_t i = 0; i < each.n; i++) {
        double s[2], many = 1.;
        if (!reals_at(jot_at(size, i), 2, s) || !(s[0] > 1e-3 && s[1] >= s[0] && s[1] <= 1e3)) return jot_fmt(m, "size of piece %zu is from and to, over 0, the smaller first", i);
        if (!jot_none(n) && (!jot_f64(jot_at(n, i), &many) || !(many >= 0. && many <= 1e7))) return jot_fmt(m, "n of piece %zu is how many of it, 0 to 10 million", i);
        total += many;
        PUSH(m, ask.of, ((HeapKind){.mesh = &each.p[i], .n = (size_t)many, .lo = s[0], .hi = s[1], .as_it_is = jot_none(at), .tris = jot_none(cost) ? 1. : (jot_f64(jot_at(cost, i), &many) ? within(many, 1., 1e9) : 1.)}));
    }
    if (total > 1e7) return "that is more than 10 million pieces";
    for (size_t i = 0; at->kind == JSON_LIST && i < at->n; i++) {
        const Tree *is = jot_at(at, i); double x[5]; const bool high = is->kind == JSON_LIST && is->n == 5 && !jot_none(jot_at(is, 2));
        for (size_t k = 0; k < 5; k++) { x[k] = 0.; if (is->kind != JSON_LIST || is->n != 5 || (!(k == 2 && !high) && (!jot_f64(jot_at(is, k), &x[k]) || !(fabs(x[k]) < 1e5)))) return jot_fmt(m, "at[%zu] is a place: (x, y), (x, y, z), or (x, y, z, how wide, how much)", i); }
        if (!(x[3] >= 0. && x[4] >= 0.)) return jot_fmt(m, "at[%zu]: how wide and how much are 0 or more", i);
        PUSH(m, ask.at, ((HeapSpot){.at = d3(x[0], x[1], x[2]), .high = high, .wide = x[3], .much = x[4]}));
    }
    const DoorNames mats = door_names(d, "mats");
    for (size_t i = 0; i < mats.n; i++) PUSH(m, ask.mats, mats.p[i]);
    if (d->in.n > 1) ask.on = tris_under(m, &d->in.p[1].mesh);
    Heap h;
    if ((why = heap_pour(m, &ask, &h))) return why;
    if (!h.lie.n) return h.lost ? "all of it fell off what is in on=, or down beside it" : "none of it came to lie anywhere: what is under at= in on=?";
    Ids of = {0}; Floats x = {0}, q = {0}, s = {0}, seen = {0};
    for (size_t i = 0; i < h.lie.n; i++) {
        const HeapPiece *p = &h.lie.p[i];
        PUSH(m, of, p->of); PUSH(m, s, (float)p->size); PUSH(m, seen, p->seen);
        for (int k = 0; k < 3; k++) PUSH(m, x, (float)p->at.x.c[k]);
        for (int k = 0; k < 4; k++) PUSH(m, q, (float)p->at.q.c[k]);
    }
    door_give(d, "of", of.p, of.n, 1, 1, 'u', 4); door_give(d, "at", x.p, of.n, 1, 3, 'f', 4); door_give(d, "turn", q.p, of.n, 1, 4, 'f', 4); door_give(d, "size", s.p, of.n, 1, 1, 'f', 4); door_give(d, "seen", seen.p, of.n, 1, 1, 'f', 4);
    if (h.core_tris.n) { door_give(d, "cv", h.core.p, h.core.n, 1, 3, 'f', 4); door_give(d, "cf", h.core_tris.p, h.core_tris.n, 1, 3, 'u', 4); }
    jot_set(m, d->say, "in_core", jot_whole(m, (int64_t)h.under));
    told_at(d, "lost", h.lost, h.lost_at); told_at(d, "rocking", h.rock, h.rock_at);
    return NULL;
}
/// Which triangles of the first anybody sees, the second standing about it.
const char *door_shown(Door *d) {
    Mem *m = d->m; const Mesh *of = &d->in.p[0].mesh; Tri3s tris = {0}; PhTris on = {0};
    for (size_t f = 0; f < faces_of(of); f++) { Tri3 t; for (size_t k = 0; k < 3; k++) t.p[k] = AT(of->at, AT(of->corners, f * 3 + k)); PUSH(m, tris, t); }
    if (d->in.n > 1) on = tris_under(m, &d->in.p[1].mesh);
    // mat: 1 where it is of an open sheet.
    const Layer *open = mesh_layer(of, "mat");
    const Flags is = heap_shown(m, tris, open ? &open->data.u32 : NULL, on, d->threads); Ids o = {0};
    for (size_t i = 0; i < is.n; i++) PUSH(m, o, is.p[i]);
    door_give(d, "shown", o.p, o.n, 1, 1, 'u', 4);
    return NULL;
}
