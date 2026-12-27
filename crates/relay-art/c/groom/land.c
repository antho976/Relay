// What hair lies on and what presses on it: the skin, what is worn over it, and a hat. The C of src/groom/land.rs.
#include <ctype.h>
#include "groom/in.h"

bool groom_hairy(const char *mat) {
    static const char *const NAMES[11] = {"hair", "lash", "brow", "beard", "fur", "mane", "eye", "teeth", "tongue", "mouth", "cornea"};
    for (; *mat; mat++) for (int k = 0; k < 11; k++) {
        size_t i = 0;
        while (NAMES[k][i] && tolower((unsigned char)mat[i]) == NAMES[k][i]) i++;
        if (!NAMES[k][i]) return true;
    }
    return false;
}

/// What is worn, by its part and material.
typedef struct { uint32_t part, slot; Tri3s tris; } Worn;
LIST(Worn, Worns);
typedef struct { const Bvh *tree; const V3 *on, *out; float far; uint8_t *is; } Covered;
static void covered_some(void *of, size_t from, size_t to) {
    const Covered *a = of;
    Hit h;
    for (size_t i = from; i < to; i++) a->is[i] = bvh_ray(a->tree, a->on[i], a->out[i], a->far, &h);
}
static uint32_t face_of(const Layer *l, size_t t) { return l && l->data.kind == OF_U32 && t < l->data.u32.n ? AT(l->data.u32, t) : 0; }
/// A layer of whole numbers, or NULL.
static const Layer *numbers(const Mesh *x, const char *name) { const Layer *l = mesh_layer(x, name); return l && l->data.kind == OF_U32 ? l : NULL; }
GroomLand groom_land_new(Mem *m, const Figure *f, const Figure *bare, V3s on, V3s out, float size, GroomRoom *room, unsigned threads) {
    GroomLand land = {.size = size};
    Mem own;
    mem_open(&own);
    const Layer *mat = numbers(&bare->mesh, "mat");
    Tris tris = {0};
    Tri3s own_tris = {0};
    for (size_t t = 0; t < bare->mesh.corners.n / 3; t++) {
        const uint32_t *v = SPAN(bare->mesh.corners, t * 3, 3);
        uint32_t slot = face_of(mat, t);
        if (mat && t < mat->data.u32.n && slot < bare->mats.n && groom_hairy(AT(bare->mats, slot))) continue;
        PUSH(&own, tris, ((Tri){{v[0], v[1], v[2]}}));
        PUSH(&own, own_tris, ((Tri3){{AT(bare->mesh.at, v[0]), AT(bare->mesh.at, v[1]), AT(bare->mesh.at, v[2])}}));
    }
    Mesh skin = mesh_of_tris(&own, bare->mesh.at, tris);
    V3s normal = rig_smooth_normals(&own, &skin);
    land.skin = bvh_new(m, own_tris, threads);
    SIZED(m, land.up, tris.n);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) AT(land.up, t).p[k] = AT(normal, AT(tris, t).v[k]);
    // What is worn, by its part and material.
    Map3 there = {0};
    for (size_t i = 0; i < bare->mesh.at.n; i++) map_set3(&own, &there, AT(bare->mesh.at, i), 1);
    const Layer *slots = numbers(&f->mesh, "named"), *part = numbers(&f->mesh, "part");
    if (!slots) slots = numbers(&f->mesh, "mat");
    const Words *names = f->named.n ? &f->named : &f->mats;
    Worns worn = {0};
    for (size_t t = 0; t < f->mesh.corners.n / 3; t++) {
        const uint32_t *v = SPAN(f->mesh.corners, t * 3, 3);
        Tri3 p;
        bool all = true;
        for (int k = 0; k < 3; k++) { p.p[k] = AT(f->mesh.at, v[k]); all = all && map_get3(&there, p.p[k]) != UINT32_MAX; }
        uint32_t a = face_of(part, t), b = face_of(slots, t);
        if (all || (b < names->n && groom_hairy(AT(*names, b)))) continue;
        size_t w = 0;
        while (w < worn.n && (AT(worn, w).part != a || AT(worn, w).slot != b)) w++;
        if (w == worn.n) PUSH(&own, worn, ((Worn){a, b, {0}}));
        PUSH(&own, AT(worn, w).tris, p);
    }
    Tri3s over = {0}, hat = {0};
    Flags is = {0};
    SIZED(&own, is, on.n);
    for (size_t w = 0; w < worn.n; w++) {
        const Tri3s *of = &AT(worn, w).tris;
        size_t covered = 0;
        if (on.n) {
            Mem tree_own;
            mem_open(&tree_own);
            Bvh tree = bvh_new(&tree_own, *of, threads);
            share(on.n, 16, threads, covered_some, &(Covered){&tree, on.p, out.p, GROOM_FAR * size, is.p});
            mem_close(&tree_own);
            for (size_t i = 0; i < on.n; i++) covered += AT(is, i);
        }
        Tri3s *to = covered * 12 > on.n ? &hat : &over;
        for (size_t i = 0; i < of->n; i++) PUSH(&own, *to, AT(*of, i));
    }
    if ((land.has_over = over.n > 0)) land.over = bvh_new(m, over, threads);
    if ((land.has_hat = hat.n > 0)) land.hat = bvh_new(m, hat, threads);
    for (size_t i = 0; i < on.n; i++) room_add(room, AT(on, i));
    mem_close(&own);
    return land;
}
/// Whether a hat is between two places.
bool groom_land_through(const GroomLand *l, V3 a, V3 b) { Hit h; return l->has_hat && bvh_between(&l->hat, a, b, &h); }
/// The nearest place of the skin: how far, where, and its way out.
bool groom_land_skin(const GroomLand *l, V3 p, float most_, GroomOnSkin *out) {
    Near h;
    if (!bvh_nearest(&l->skin, p, most_, &h)) return false;
    const Tri3 *t = &AT(l->skin.tris, h.tri), *k = &AT(l->up, h.tri);
    V3 a = t->p[0], ab = sub(t->p[1], a), ac = sub(t->p[2], a), q = sub(h.at, a);
    // Its share of each corner's.
    V3 n = cross(ab, ac);
    float all = mostf(dot(n, n), 1e-20f), v = dot(cross(q, ac), n) / all, w = dot(cross(ab, q), n) / all;
    V3 up = unit(add(mul(k->p[0], 1.f - v - w), add(mul(k->p[1], v), mul(k->p[2], w))));
    if (len(up) < 0.5f) up = unit(n);
    *out = (GroomOnSkin){h.d, h.at, up};
    return true;
}
GroomUnder groom_land_under(const GroomLand *l, V3 p, GroomRoom *room) {
    const float size = l->size, far = GROOM_FAR * size;
    GroomUnder u = {far, {{0.f, 0.f, 1.f}}, far};
    GroomOnSkin s;
    Near o;
    Hit h;
    room_add(room, p);
    if (!groom_land_skin(l, p, far, &s)) {
        // A cloak further off the body than that is still lain on.
        if (l->has_over && bvh_nearest(&l->over, p, 2.f * size, &o)) { u.d = o.d; u.up = unit(sub(p, o.at)); room->lies = true; }
        return u;
    }
    room_add(room, s.at);
    bool inside = dot(sub(p, s.at), s.up) < 0.f;
    u.d = inside ? -s.d : s.d;
    // Straight off the skin, but where it is near it and that is not to be told.
    u.up = !inside && s.d > 0.2f * size ? unit(sub(p, s.at)) : s.up;
    V3 from = add(s.at, mul(u.up, -0.02f * size));
    if (l->has_over) {
        // The outermost of what is worn over the skin there is the ground.
        float at = 0.f;
        for (int i = 0; i < 6; i++) {
            if (!bvh_ray(&l->over, add(from, mul(u.up, at)), u.up, 6.f * size, &h)) break;
            at += h.t + 0.02f * size;
        }
        if (at > 0.f) { float high = at - 0.04f * size; if (u.d - high < u.d) u.d -= high; }
        // Beside a fold it is nearer than straight down.
        if (bvh_nearest(&l->over, p, leastf(mostf(u.d, 0.f), 3.f * size), &o) && u.d > 0.f && o.d < u.d) {
            u.d = o.d;
            u.up = unit(add(unit(sub(p, o.at)), mul(u.up, 0.2f)));
            room->lies = true;
        }
    }
    if (l->has_hat && bvh_ray(&l->hat, from, s.up, 9.f * size, &h)) u.roof = h.t - 0.02f * size - (inside ? -s.d : s.d);
    return u;
}
