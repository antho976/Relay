// How a layer on a mesh cracks as it shrinks (craze/). The first file is the mesh, welded; the second the places the layer is told at: `at` (n, 3), `tri` (n), by place `pull`, `bear` and
// `deep` (craze.h), and `grain` (n, 3) where there is one. `across`, `far`, `rough`, `sharp`, `seed` are of the ask.
// `bits` (k, 11): each piece of a crack, its two ends, the way out of the skin there, when it came and how hard it was drawn; `of` (k, 3): its crack, the plates left and right of it;
// `meets` (j, 5): where one ended on an older one, when it came and when the older did; `plate` (n): by place. 4294967295: none.
#include "craze/craze.h"
#include "door/door.h"

static const char *numbers_of(Door *d, const char *name, size_t n, size_t each, float least_, float most_, float *to) {
    const char *why;
    const ImportArray *a = door_array(d->m, &d->in.p[1], name, n, 1, each, &why);
    if (!a) return why ? why : jot_fmt(d->m, "cracks wants the array `%s` in its second file", name);
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < each; k++) {
        const double x = import_at(a, i, 0, k);
        if (!(x >= (double)least_ && x <= (double)most_)) return jot_fmt(d->m, "`%s`[%zu] is %s, and it is %g to %g", name, i, jot_r64(d->m, x), (double)least_, (double)most_);
        to[i * each + k] = (float)x;
    }
    return NULL;
}
const char *door_cracks(Door *d) {
    Mem *m = d->m;
    const Mesh *of = &d->in.p[0].mesh;
    const ImportArray *at = NULL;
    for (size_t i = 0; i < d->in.p[1].all.n; i++) if (!strcmp(d->in.p[1].all.p[i].name, "at")) at = &d->in.p[1].all.p[i];
    if (!at) return "cracks wants the array `at` in its second file";
    const size_t n = at->rows, tris = faces_of(of);
    if (!n || n > CRAZE_SITES) return jot_fmt(m, "cracks takes 1 to %d places, not %zu", CRAZE_SITES, n);
    CrazeSites on = {0};
    const char *why;
    SIZED(m, on.at, n); SIZED(m, on.tri, n); SIZED(m, on.pull, n); SIZED(m, on.bear, n); SIZED(m, on.deep, n);
    if ((why = numbers_of(d, "at", n, 3, -1e6f, 1e6f, on.at.p->c)) || (why = numbers_of(d, "pull", n, 1, 0.f, 1e3f, on.pull.p)) || (why = numbers_of(d, "bear", n, 1, 1e-3f, 1e3f, on.bear.p)) || (why = numbers_of(d, "deep", n, 1, 1e-7f, 1e4f, on.deep.p))) return why;
    const ImportArray *t = door_array(m, &d->in.p[1], "tri", n, 1, 1, &why);
    if (!t) return why ? why : "cracks wants the array `tri` in its second file";
    for (size_t i = 0; i < n; i++) { const double x = import_at(t, i, 0, 0); if (!(x >= 0. && x < (double)tris)) return jot_fmt(m, "`tri`[%zu] is %s, and there are %zu triangles", i, jot_r64(m, x), tris); AT(on.tri, i) = (uint32_t)x; }
    for (size_t i = 0; i < d->in.p[1].all.n; i++) if (!strcmp(d->in.p[1].all.p[i].name, "grain")) { SIZED(m, on.grain, n); if ((why = numbers_of(d, "grain", n, 3, -1e6f, 1e6f, on.grain.p->c))) return why; }
    const Craze how = {.across = door_real(d, "across", 1.), .far = door_real(d, "far", 2.), .rough = door_real(d, "rough", .3), .sharp = door_real(d, "sharp", .7), .seed = (uint64_t)place(door_real(d, "seed", 1.))};
    if (!(how.across >= .05 && how.across <= 20.) || !(how.far > 0. && how.far <= 20.) || !(how.rough >= 0. && how.rough <= 4.) || !(how.sharp >= -1. && how.sharp <= 1.)) return "cracks: across is .05 to 20, far over 0 to 20, rough 0 to 4, sharp -1 to 1";
    // How much skin there is for how thin a layer, before hours go by: a thickness in the wrong measure.
    double area = 0., thin = 1e300;
    for (size_t i = 0; i < n; i++) thin = least(thin, (double)AT(on.deep, i));
    for (size_t f = 0; f < tris; f++) area += .5 * (double)len(face_way(of, f));
    if (!(area / (thin * thin) < 4. * (double)CRAZE_SITES)) return jot_fmt(m, "cracks: a layer whose cracks reach %g m, on %g square metres of skin: that is too many", thin, area);
    Tris all = {0};
    SIZED(m, all, tris);
    for (size_t f = 0; f < tris; f++) for (size_t k = 0; k < 3; k++) AT(all, f).v[k] = AT(of->corners, f * 3 + k);
    const Crazed o = craze_all(m, &of->at, &all, &on, &how, d->threads);
    Floats bits = {0}, meets = {0};
    Ids of_ = {0};
    SIZED(m, bits, o.bits.n * 11); SIZED(m, of_, o.bits.n * 3); SIZED(m, meets, o.meets.n * 5);
    for (size_t i = 0; i < o.bits.n; i++) {
        const CrazeBit *b = &AT(o.bits, i);
        for (size_t k = 0; k < 3; k++) { AT(bits, i * 11 + k) = b->a.c[k]; AT(bits, i * 11 + 3 + k) = b->b.c[k]; AT(bits, i * 11 + 6 + k) = b->n.c[k]; }
        AT(bits, i * 11 + 9) = b->born; AT(bits, i * 11 + 10) = b->open;
        AT(of_, i * 3) = b->crack; AT(of_, i * 3 + 1) = b->side[0]; AT(of_, i * 3 + 2) = b->side[1];
    }
    for (size_t i = 0; i < o.meets.n; i++) { const CrazeMeet *b = &AT(o.meets, i); for (size_t k = 0; k < 3; k++) AT(meets, i * 5 + k) = b->at.c[k]; AT(meets, i * 5 + 3) = b->born; AT(meets, i * 5 + 4) = b->old; }
    door_give(d, "bits", bits.p, o.bits.n, 1, 11, 'f', 4);
    door_give(d, "of", of_.p, o.bits.n, 1, 3, 'u', 4);
    door_give(d, "meets", meets.p, o.meets.n, 1, 5, 'f', 4);
    door_give(d, "plate", o.plate.p, n, 1, 1, 'u', 4);
    jot_set(m, d->say, "plates", jot_whole(m, (int64_t)o.plates));
    jot_set(m, d->say, "cracks", jot_whole(m, (int64_t)o.cracks));
    return NULL;
}
