// What an eye catches at once and no asset's own check can see: things that hang over the ground they were strewn on, stones that lie on the
// earth like eggs, and leaves whose facets go each their own way in the wind. Looked for where the eye is near. src/place/sound.rs.
#include "place/lie.h"
#include "base/sort.h"
#include "model/skin.h"
#include <stdio.h>

double stead_torn(Mem *m, const Mesh *of) {
    const Layer *own = mesh_layer(of, "phase");
    if (!own || own->data.kind != OF_F32 || !mesh_layer(of, WIND_LAYER) || own->data.f32.n * 3 != of->corners.n) return 0.;
    // Each edge with the triangle it is of; like edges beside each other, in the order they came.
    Keyeds all = {0}, spare = {0}; size_t pairs = 0, bad = 0;
    for (size_t c = 0; c < of->corners.n; c++) {
        uint32_t a = of->corners.p[c], b = of->corners.p[c - c % 3 + (c + 1) % 3];
        PUSH(m, all, (Keyed){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), (uint32_t)(c / 3)});
    }
    sort_keyed(m, &all, &spare, 1);
    for (size_t i = 1; i < all.n; i++) if (all.p[i].key == all.p[i - 1].key) { pairs++; bad += fabsf(own->data.f32.p[all.p[i - 1].v] - own->data.f32.p[all.p[i].v]) > 1e-4f; }
    return (double)bad / (double)(pairs ? pairs : 1);
}
/// How far under it the ground is at its foot: in the middle of what it stands on, and on the side that stands off most.
static bool gap(const Stood *land, const V3s *foot, const Xf *xf, Floats *some, float out[2]) {
    some->n = 0;
    for (size_t i = 0; i < foot->n; i++) {
        V3 q = xf_point(xf, foot->p[i]); float z; size_t at = some->n;
        if (!stead_top(land, (double)q.c[0], (double)q.c[1], &z, NULL)) continue;
        z = q.c[2] - z;
        for (some->n++; at && rank(some->p[at - 1]) > rank(z); at--) some->p[at] = some->p[at - 1];
        some->p[at] = z;
    }
    if (some->n < 6) return false;
    out[0] = some->p[some->n / 2]; out[1] = some->p[some->n * 4 / 5];
    return true;
}
static void tell(Laying *l, Text mesh, const char *note) {
    JsonOut o = json_out(l->m, false);
    json_open(&o, '{');
    json_key(&o, "strew"); json_say_n(&o, mesh.p, mesh.n);
    json_key(&o, "note"); json_say(&o, note);
    json_close(&o, '}');
    PUSH(l->m, l->out->said, (Text){(const char *)o.to.p, o.to.n});
}
void stead_told(Laying *l) {
    enum { SOME = 160 };                                    // copies of each asset that are looked at, within 30 metres of an eye
    const RPlaceEyes eyes = stead_eyes(l->place); Mem *m = l->m;
    for (size_t i = 0; i < l->out->strewn.n; i++) {
        const PlaceStrewn *s = &l->out->strewn.p[i]; PlaceBuilt b; bool lies = false; float g[2]; double stone;
        // What was strewn on a thing lies on that.
        for (size_t k = 0; k < l->place->items.n; k++) if (l->place->items.p[k].is == PLACE_ITEM_STREW && l->place->items.p[k].strew.on.n) for (size_t j = 0; j < l->place->items.p[k].strew.things.n; j++) lies |= recipe_alike(l->place->items.p[k].strew.things.p[j].a, s->mesh);
        if (lies || !l->needs->built(l->needs->of, s->mesh, &b)) continue;
        const Mesh *of = b.mesh; const double apart = stead_torn(m, of); const int n_ = (int)s->mesh.n; const char *p_ = s->mesh.p;
        if (apart > 0.02) tell(l, s->mesh, wild_why(m, "%.*s: %.0f%% of its leaves are of facets that wind moves apart: one `phase` for each leaf", n_, p_, apart * 100.));
        // Its rim where it meets the ground: the lowest of it, for what lies flat all round it.
        const float lo = b.lo.c[2], hi = b.hi.c[2], low = lo + (hi - lo) * 0.12f; V3s some = {0}, foot = {0}; Floats room = {0};
        for (size_t k = 0; k < of->at.n; k++) if (of->at.p[k].c[2] <= low) PUSH(m, some, of->at.p[k]);
        for (size_t k = 0; k < some.n; k += (some.n - 1) / 48 + 1) PUSH(m, foot, some.p[k]);
        // A plain slab has four corners there: its edges are looked at too, in their middles.
        if (foot.n < 16) for (size_t c = 0; c + 2 < of->corners.n; c += 3) for (size_t k = 0; k < 3; k++) {
            V3 a = AT(of->at, of->corners.p[c + k]), d = AT(of->at, of->corners.p[c + (k + 1) % 3]);
            if (a.c[2] <= low && d.c[2] <= low) PUSH(m, foot, v3((a.c[0] + d.c[0]) / 2.f, (a.c[1] + d.c[1]) / 2.f, (a.c[2] + d.c[2]) / 2.f));
        }
        SIZED(m, room, foot.n);
        const bool is = stead_stone(l->recipe, s->mesh, &stone); size_t n = 0, hang = 0, eggs = 0, seen = 0;
        for (size_t k = 0; k < s->twins.n && seen < SOME; k++) {
            const Put34 *t = &s->twins.p[k].xf; bool near = false;
            for (size_t e = 0; e < eyes.n && !near; e++) near = hypot((double)t->m[0][3] - eyes.p[e].at.c[0], (double)t->m[1][3] - eyes.p[e].at.c[1]) < 30.;
            if (!near) continue;
            seen++;
            Xf xf = xf_of(t); float size = (float)stead_scale(&xf);
            if (!gap(&l->there.p[0], &foot, &xf, &room, g)) continue;
            n++;
            hang += g[0] > 0.02f + 0.10f * (hi - lo) * size || g[1] > 0.04f + 0.5f * (hi - lo) * size;
            // Its foot is a part of its own height under the ground.
            eggs += is && g[0] > -0.10f * (hi - lo) * size;
        }
        if (n >= 5 && hang * 12 > n) tell(l, s->mesh, wild_why(m, "%.*s: %zu of %zu before the eye hang over the ground: more tilt=, a sink=, or a smaller slope=", n_, p_, hang, n));
        else if (n >= 5 && eggs * 5 > n) tell(l, s->mesh, wild_why(m, "%.*s: %zu of %zu stones before the eye lie on the ground and not in it: sink= a third of their height", n_, p_, eggs, n));
    }
}
