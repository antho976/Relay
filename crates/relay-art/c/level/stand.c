// See level.h. The C of src/render/stand.rs.
#include "level/level.h"
#include "ask/look.h"
#include "place/in.h"
#include <float.h>

bool level_floor(const Mesh *land, D2 p, double *out) {
    const float q[2] = {(float)p.c[0], (float)p.c[1]};
    bool is = false; float best = 0.f;
    for (size_t f = 0; f + 1 < land->from.n; f++) {
        const uint32_t from = AT(land->from, f), to = AT(land->from, f + 1);
        for (uint32_t k = from + 1; k + 1 < to; k++) {
            const V3 a = AT(land->at, AT(land->corners, from)), b = AT(land->at, AT(land->corners, k)), c = AT(land->at, AT(land->corners, k + 1));
            bool off = false;
            for (int i = 0; i < 2; i++) off |= q[i] < leastf(leastf(a.c[i], b.c[i]), c.c[i]) || q[i] > mostf(mostf(a.c[i], b.c[i]), c.c[i]);
            if (off) continue;
            const float all = (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (c.c[0] - a.c[0]) * (b.c[1] - a.c[1]);
            if (fabsf(all) < 1e-12f) continue;
            const float u = ((q[0] - a.c[0]) * (c.c[1] - a.c[1]) - (c.c[0] - a.c[0]) * (q[1] - a.c[1])) / all;
            const float w = ((b.c[0] - a.c[0]) * (q[1] - a.c[1]) - (q[0] - a.c[0]) * (b.c[1] - a.c[1])) / all;
            if (u < -1e-4f || w < -1e-4f || u + w > 1.0002f) continue;
            const float z = a.c[2] + (b.c[2] - a.c[2]) * u + (c.c[2] - a.c[2]) * w;
            best = is ? mostf(best, z) : z;
            is = true;
        }
    }
    *out = (double)best;
    return is;
}

// ---- what is asked of a camera, before it is read
bool level_stands(const Doc *c) {
    static const char *const PLACED[] = {"from", "to", "on", "near", "turn", "tilt", "across", "flat"};
    for (size_t i = 0; i < sizeof PLACED / sizeof *PLACED; i++) if (stuff_doc_get(c, PLACED[i])) return true;
    return false;
}
static Doc *listed(Mem *m, D2 p, const double *z) {
    Doc *l = stuff_doc_list(m);
    for (int k = 0; k < 2; k++) stuff_doc_add(m, l, stuff_doc_real(m, p.c[k]));
    if (z) stuff_doc_add(m, l, stuff_doc_real(m, *z));
    return l;
}
void level_own_eye(Mem *m, Doc *said, const RPlaceEye *e) {
    Doc *all = stuff_doc_get(said, "camera");
    if (!stuff_doc_is(all, JSON_LIST)) return;
    for (size_t i = 0; i < all->of.n; i++) {
        Doc *c = all->of.p[i].is;
        if (c->kind != JSON_OBJECT || level_stands(c)) continue;
        stuff_doc_set(m, c, "from", listed(m, e->at, e->z.is ? &e->z.v : NULL));
        // As level as its own picture is, unless it says how high it looks.
        Doc *to = listed(m, e->look, e->look_z.is ? &e->look_z.v : NULL);
        if (!e->look_z.is) stuff_doc_add(m, to, stuff_doc_none(m));
        stuff_doc_set(m, c, "to", to);
        if (!e->z.is) stuff_doc_set(m, c, "up", stuff_doc_real(m, e->up));
        if (!stuff_doc_get(c, "lens")) stuff_doc_set(m, c, "lens", stuff_doc_real(m, e->lens));
    }
}
static void one(Mem *m, Doc *c, const Mesh *land, double up) {
    static const char *const WHERE[3] = {"from", "to", "focus"};
    if (c->kind != JSON_OBJECT) return;
    double own;
    if (stuff_doc_f64(stuff_doc_take(c, "up"), &own)) up = own;
    for (int i = 0; i < 3; i++) {
        const Doc *a = stuff_doc_get(c, WHERE[i]); D2 p; double z;
        if (!stuff_doc_is(a, JSON_LIST) || a->of.n != 2 || !stuff_doc_f64(a->of.p[0].is, &p.c[0]) || !stuff_doc_f64(a->of.p[1].is, &p.c[1])) continue;
        if (!level_floor(land, p, &z)) continue;
        z += i ? 0. : up;
        stuff_doc_set(m, c, WHERE[i], listed(m, p, &z));
    }
    // Straight on, as high as it stands.
    const Doc *level = stuff_doc_at(stuff_doc_get(c, "from"), 2);
    Doc *to = stuff_doc_get(c, "to");
    if (level && stuff_doc_is(to, JSON_LIST) && to->of.n == 3 && to->of.p[2].is->kind == JSON_NULL) to->of.p[2].is = stuff_doc_copy(m, level);
}
void level_on_ground(Mem *m, Doc *said, const Mesh *land, double up) {
    Doc *c = stuff_doc_get(said, "camera");
    if (stuff_doc_is(c, JSON_LIST)) for (size_t i = 0; i < c->of.n; i++) one(m, c->of.p[i].is, land, up);
    else if (c) one(m, c, land, up);
}

// ---- a camera that was read
/// Whether the ground stands between an eye and what is so far round a place.
static bool hidden(const Mesh *land, V3 eye, V3 to, float r) {
    const float far = len(sub(eye, to)), end = 1.f - withinf(r / mostf(far, 1e-6f), 0.05f, 0.9f);
    for (int i = 0; i < 14; i++) {
        const float t = end * (float)i / 13.f;
        const V3 p = add(eye, mul(sub(to, eye), t));
        double z;
        // At the eye it may be lifted a little.
        if (level_floor(land, (D2){{(double)p.c[0], (double)p.c[1]}}, &z) && z > (double)p.c[2] + (i ? 0. : 1.)) return true;
    }
    return false;
}
static V3 corner(const LevelOn *on, int i) { V3 q; for (int k = 0; k < 3; k++) q.c[k] = (i >> k & 1 ? on->hi : on->lo).c[k]; return q; }
/// The corners of what is looked at by its name, where it stands: 8, or 0 when it is nowhere.
static size_t corners(const LevelOn *on, const LevelAll *l, V3 out[8]) {
    if (!on->boxed) return 0;
    for (size_t i = 0; i < l->placed.n; i++) {
        const RPlaced *p = &l->placed.p[i];
        if (!recipe_alike(p->mesh, on->name)) continue;
        const Xf x = xf_at(p->at, p->rot);
        for (int k = 0; k < 8; k++) out[k] = xf_point(&x, corner(on, k));
        return 8;
    }
    // Of what is only strewn, the one nearest the place's own eye.
    V3 eye = v3(0.f, 0.f, 0.f);
    if (l->of.seen) for (int k = 0; k < 3; k++) eye.c[k] = (float)l->of.eye.c[k];
    for (size_t i = 0; i < l->of.strewn.n; i++) {
        const PlaceStrewn *s = &l->of.strewn.p[i]; const Twin *best = NULL; float near = 0.f;
        if (!recipe_alike(s->mesh, on->name)) continue;
        for (size_t k = 0; k < s->twins.n; k++) {
            const Twin *t = &s->twins.p[k];
            const float far = len(sub(v3(t->xf.m[0][3], t->xf.m[1][3], t->xf.m[2][3]), eye));
            if (!best || rank(far) < rank(near)) { best = t; near = far; }
        }
        for (int k = 0; k < 8 && best; k++) { const V3 q = corner(on, k); for (int r = 0; r < 3; r++) { const float *x = best->xf.m[r]; out[k].c[r] = x[0] * q.c[0] + x[1] * q.c[1] + x[2] * q.c[2] + x[3]; } }
        return best ? 8 : 0;
    }
    return 0;
}
bool level_settle(Mem *m, View *v, LevelOn *on, const LevelAll *l, const Mesh *land, const uint32_t size[2], RPlaceEye *eye, const char **note) {
    *note = NULL;
    if (on->is && !v->flat) {
        V3 some[8], round_[6], lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
        size_t n = 1;
        if (on->named) n = corners(on, l, some); else some[0] = on->at;
        if (!n) return false;
        for (size_t i = 0; i < n; i++) { lo = lower(lo, some[i]); hi = upper(hi, some[i]); }
        const V3 mid = mul(add(lo, hi), 0.5f), *at = some;
        if (on->near.is || !on->named) {
            const float r = on->near.is ? on->near.x : 3.f;
            for (int k = 0; k < 6; k++) { round_[k] = mid; round_[k].c[k / 2] += k % 2 ? -r : r; }
            at = round_; n = 6;
        }
        float r = 0.f;
        for (size_t i = 0; i < n; i++) r = mostf(r, len(sub(at[i], mid)));
        r = mostf(r, 1e-3f);
        V3 from = eye_fit(v, size, at, n, mid, r).at;
        // A hill between them: up, till it is seen over.
        if (!v->from.is) {
            const float asked = v->tilt;
            while (v->tilt < 66.f && hidden(land, from, mid, r)) { v->tilt += 6.f; from = eye_fit(v, size, at, n, mid, r).at; }
            if (v->tilt > asked) *note = ask_say(m, "the ground hid it from the camera at tilt %.0f: it looks from tilt %.0f", (double)asked, (double)v->tilt);
            v->from = (MaybeV3){true, from};
        }
        v->to = (MaybeV3){true, mid};
        *on = (LevelOn){0};
    }
    if (!v->from.is || !v->to.is || v->flat) return false;
    // Under the ground there is nothing to see.
    const V3 from = v->from.at, to = v->to.at;
    const float least_ = withinf(len(sub(from, to)) * 0.08f, 0.12f, 1.2f);
    const D2 p = {{(double)from.c[0], (double)from.c[1]}};
    double z;
    if (level_floor(land, p, &z) && (double)from.c[2] < z + (double)least_) {
        v->from.at.c[2] = (float)z + least_;
        if (!*note) *note = ask_say(m, "the camera would have been %s the ground at (%.1f, %.1f): it stands %.1f m over it", (double)from.c[2] < z ? "under" : "on", p.c[0], p.c[1], (double)least_);
    }
    *eye = (RPlaceEye){.at = p, .up = 0., .z = {true, (double)v->from.at.c[2]}, .look = {{(double)to.c[0], (double)to.c[1]}}, .look_z = {true, (double)to.c[2]}, .lens = (double)v->lens};
    return true;
}

double level_ahead(const RPlaceEye *e) { return degrees(atan2(e->look.c[0] - e->at.c[0], e->look.c[1] - e->at.c[1])); }
static bool same(const RPlaceEye *e, const RPlaceEye *own) {
    double turned = fmod(level_ahead(e) - level_ahead(own) + 540., 360.);
    if (turned < 0.) turned += 360.;
    return hypot(e->at.c[0] - own->at.c[0], e->at.c[1] - own->at.c[1]) < 0.5 && fabs(turned - 180.) < 1. && e->lens >= own->lens * 0.98;
}
bool level_seen_from(Mem *m, const RRecipe *r, const RPlaceEyes *eyes, RRecipe *out) {
    const RPlace *p = r->place;
    if (!p || !p->eye) return false;
    bool far = false, all = true;
    for (size_t i = 0; i < p->items.n; i++) far |= p->items.p[i].is == PLACE_ITEM_STREW && (p->items.p[i].strew.far.is || p->items.p[i].strew.thin.is);
    if (!far) return false;
    for (size_t i = 0; i < eyes->n; i++) all &= same(&eyes->p[i], p->eye);
    if (all) return false;
    size_t cap = 0;
    RPlace *now = mem_grow(m, NULL, &cap, 1, sizeof *now);
    *now = *p;
    now->seen = *eyes;
    *out = *r;
    out->place = now;
    return true;
}
