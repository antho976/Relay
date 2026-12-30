// What a joint does wrong when it is bent, held against what it should do: what lies on both sides of it goes as two stiff pieces would, and what is
// between keeps its size, its outside out and all that sat on it. So it is told where a piece comes off, skin is drawn out, what lay under cloth comes
// through it, the joint grows thin, or its skin goes into itself. What two stiff limbs would do as well, an arm laid into a flank, is the pose's.
#include <float.h>
#include <strings.h>
#include "bones/in.h"
#include "rig/spots.h"

enum { SHELLS = 600, LOOKED = 60000 };                          // pieces that are held against each other at most; points looked at for that
typedef struct { uint32_t v, tri, shell; float w[3], far; bool under; } Sits;   // a point, the face of another piece it lies at, how far off that is; under: that lies over it
LIST(Sits, SitsList);
LIST(Ids, IdsList);
/// More than that looks whole: skin inside out, and skin drawn out, in squares of how thick it is there; how many times as long that is; and the volume that is kept.
static const float FOLD = 0.9f, DRAWN = 0.3f, LONG = 3.f, THIN = 0.66f;
struct BonesLook {
    const Figure *f; float size; Ids spot, shell; size_t shells; Floats area; IdsList of; Floats large; SitsList sits; V3s way; Ids mat;
};

static V3 corner(V3s at, const Ids *c, size_t t, int k) { return AT(at, AT(*c, t * 3 + (size_t)k)); }
static V3 across(V3s at, const Ids *c, size_t t) { const V3 a = corner(at, c, t, 0); return cross(sub(corner(at, c, t, 1), a), sub(corner(at, c, t, 2), a)); }
/// Which way the skin looks at each point, those in one place together.
static V3s ways(Mem *m, const BonesLook *l, V3s at) {
    V3s sum = {0}, o = {0}; const Ids *c = &l->f->mesh.corners;
    SIZED(m, sum, at.n); FILL(sum, v3(0.f, 0.f, 0.f));
    for (size_t t = 0; t < c->n / 3; t++) { const V3 n = across(at, c, t); for (int k = 0; k < 3; k++) { const uint32_t s = AT(l->spot, c->p[t * 3 + (size_t)k]); sum.p[s] = add(AT(sum, s), n); } }
    for (size_t v = 0; v < l->spot.n; v++) PUSH(m, o, unit(AT(sum, l->spot.p[v])));
    return o;
}
/// The faces of some numbers as a tree of their own; what it finds is a place in `of`.
static Bvh tree_of(Mem *m, V3s at, const Ids *c, Ids of) {
    Tri3s t = {0};
    for (size_t i = 0; i < of.n; i++) PUSH(m, t, ((Tri3){{corner(at, c, of.p[i], 0), corner(at, c, of.p[i], 1), corner(at, c, of.p[i], 2)}}));
    return bvh_new(m, t, 1);
}
static void shares_at(const Tri3 *t, V3 p, float w[3]) {
    const V3 n = cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])); const float all = dot(n, n);
    w[1] = all > 1e-30f ? dot(cross(sub(p, t->p[0]), sub(t->p[2], t->p[0])), n) / all : 0.f; w[2] = all > 1e-30f ? dot(cross(sub(t->p[1], t->p[0]), sub(p, t->p[0])), n) / all : 0.f; w[0] = 1.f - w[1] - w[2];
}
static V3 anchored(const BonesLook *l, V3s at, const Sits *s) { V3 o = v3(0.f, 0.f, 0.f); for (int k = 0; k < 3; k++) o = add(o, mul(corner(at, &l->f->mesh.corners, s->tri, k), s->w[k])); return o; }
typedef struct { BonesLook *l; const Bvh *tree; const Box3 *box; Ids from; SitsList *out; } Sitting;
/// Of each point looked at the nearest other piece it touches or is in, and what lies over it.
static void sat(void *of, size_t from, size_t to) {
    Sitting *a = of; const BonesLook *l = a->l; const Ids *c = &l->f->mesh.corners; const V3s at = l->f->mesh.at; const float touch = 0.006f * l->size, over = 0.02f * l->size;
    for (size_t i = from; i < to; i++) {
        const uint32_t v = a->from.p[i], own = l->shell.p[v]; const V3 p = at.p[v]; Sits best = {.v = v, .shell = NOWHERE, .far = FLT_MAX}, lid = best;
        for (uint32_t s = 0; s < l->shells; s++) {
            const Box3 *b = &a->box[s]; Near q; float out = 0.f;
            for (int k = 0; k < 3; k++) out = mostf(out, mostf(b->lo.c[k] - p.c[k], p.c[k] - b->hi.c[k]));
            if (s == own || out > over || !l->of.p[s].n) continue;
            if (bvh_nearest(&a->tree[s], p, FLT_MAX, &q)) {
                const uint32_t t = l->of.p[s].p[q.tri]; const V3 n = across(at, c, t); const bool in = dot(sub(p, q.at), n) < 0.f; const float d = in ? 0.f : q.d;
                // In several at once it is on the smallest skin's side: what it is nearest to.
                if (d <= touch && q.d < best.far) { best = (Sits){.v = v, .tri = t, .shell = s, .far = q.d}; const Tri3 x = {{corner(at, c, t, 0), corner(at, c, t, 1), corner(at, c, t, 2)}}; shares_at(&x, q.at, best.w); }
            }
            Hit h;
            if (bvh_ray(&a->tree[s], p, l->way.p[v], over, &h) && h.t < lid.far) {
                const uint32_t t = l->of.p[s].p[h.tri];
                if (dot(across(at, c, t), l->way.p[v]) > 0.f) { lid = (Sits){.v = v, .tri = t, .shell = s, .far = h.t, .under = true}; const Tri3 x = {{corner(at, c, t, 0), corner(at, c, t, 1), corner(at, c, t, 2)}}; shares_at(&x, add(p, mul(l->way.p[v], h.t)), lid.w); }
            }
        }
        a->out->p[i * 2] = best; a->out->p[i * 2 + 1] = lid;
    }
}
static const char *of_mat(const BonesLook *l, uint32_t tri) { return tri < l->mat.n && l->mat.p[tri] < l->f->mats.n ? l->f->mats.p[l->mat.p[tri]] : ""; }
/// Hair lies in strips over and through one another as it stands; what it does when it is bent nobody tells from that.
static bool hairy(const char *name) {
    static const char *const ALL[] = {"hair", "beard", "mane", "fur", "brow", "lash", "moustache", "whisker", "feather"};
    for (const char *c = name; *c; c++) for (size_t k = 0; k < sizeof ALL / sizeof *ALL; k++) if (!strncasecmp(c, ALL[k], strlen(ALL[k]))) return true;
    return false;
}
static const char *shell_mat(const BonesLook *l, uint32_t s) { return s < l->of.n && l->of.p[s].n ? of_mat(l, l->of.p[s].p[0]) : ""; }

const BonesLook *bones_look(Mem *m, const Figure *f, unsigned threads) {
    size_t cap = 0; BonesLook *l = mem_grow(m, NULL, &cap, 1, sizeof *l); Box3 all; const Mesh *mesh = &f->mesh; const Ids *c = &mesh->corners; SpotTable t = spots_new(m, mesh->at.n + 1); const Layer *mat = mesh_layer(mesh, "mat");
    *l = (BonesLook){.f = f};
    if (mat && mat->data.kind == OF_U32) l->mat = mat->data.u32;
    if (mesh_box(mesh, &all)) l->size = len(sub(all.hi, all.lo));
    for (size_t v = 0; v < mesh->at.n; v++) PUSH(m, l->spot, spots_of(m, &t, mesh->at.p[v]));
    l->shell = bones_shells(m, mesh, &l->shells);
    SIZED(m, l->area, mesh->at.n); FILL(l->area, 0.f);
    for (size_t i = 0; i < c->n / 3; i++) { const float x = len(across(mesh->at, c, i)) / 6.f; for (int k = 0; k < 3; k++) l->area.p[AT(*c, i * 3 + (size_t)k)] += x; }
    l->way = ways(m, l, mesh->at);
    Box3s box = {0};
    SIZED(m, l->of, l->shells); FILL(l->of, ((Ids){0}));
    for (size_t s = 0; s < l->shells; s++) PUSH(m, box, ((Box3){v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)}));
    for (size_t v = 0; v < mesh->at.n; v++) { Box3 *b = &AT(box, l->shell.p[v]); b->lo = lower(b->lo, mesh->at.p[v]); b->hi = upper(b->hi, mesh->at.p[v]); }
    for (size_t i = 0; i < c->n / 3; i++) PUSH(m, AT(l->of, AT(l->shell, c->p[i * 3])), (uint32_t)i);
    for (size_t s = 0; s < l->shells; s++) PUSH(m, l->large, box.p[s].hi.c[0] < box.p[s].lo.c[0] ? 0.f : len(sub(box.p[s].hi, box.p[s].lo)));
    if (l->shells < 2 || l->shells > SHELLS) return l;
    LIST(Bvh, Bvhs); Bvhs tree = {0}; Ids from = {0}, many = {0}; SitsList both = {0};
    for (size_t s = 0; s < l->shells; s++) { PUSH(m, tree, tree_of(m, mesh->at, c, l->of.p[s])); PUSH(m, many, 0); }
    for (size_t v = 0; v < mesh->at.n; v++) many.p[l->shell.p[v]]++;
    // Of a large piece every so many-th point, of a small one all.
    Ids seen = {0};
    SIZED(m, seen, l->shells); FILL(seen, 0);
    for (size_t v = 0; v < mesh->at.n; v++) { const uint32_t s = l->shell.p[v], step = (uint32_t)(1 + (size_t)many.p[s] * l->shells / LOOKED); if (seen.p[s]++ % step == 0) PUSH(m, from, (uint32_t)v); }
    SIZED(m, both, from.n * 2);
    share(from.n, 64, threads, sat, &(Sitting){l, tree.p, box.p, from, &both});
    for (size_t i = 0; i < both.n; i++) if (both.p[i].shell != NOWHERE) {
        // So much of its piece's skin does each stand for.
        const uint32_t s = l->shell.p[both.p[i].v];
        if (both.p[i].under && hairy(shell_mat(l, s)) && hairy(shell_mat(l, both.p[i].shell))) continue;
        both.p[i].far = both.p[i].under ? both.p[i].far : leastf(both.p[i].far, l->large.p[s]);
        PUSH(m, l->sits, both.p[i]);
    }
    return l;
}
typedef struct { uint32_t a, b; float least_, slid, area, deep; V3 at, now, way; size_t n; bool any; } Pair;    // of two pieces: how near they still are, how far the least moved one slid
LIST(Pair, Pairs);
static void told(Mem *m, BonesBend *x, BonesFault f) { PUSH(m, x->faults, f); }

// ---- pieces: what sat on another and is off it now, and what lay under it and is out
static void pieces(Mem *m, const BonesLook *l, V3s a, Mem *keep, BonesBend *x) {
    const Ids *c = &l->f->mesh.corners; const V3s was = l->f->mesh.at; Flags moved = {0}; Pairs all = {0}; LIST(Bvh, Bvhs); Bvhs tree = {0}; Flags has = {0};
    if (!l->sits.n) return;
    SIZED(m, moved, l->sits.n);
    bool some = false;
    for (size_t i = 0; i < l->sits.n; i++) { const Sits *s = &l->sits.p[i]; moved.p[i] = fabsf(len(sub(a.p[s->v], anchored(l, a, s))) - len(sub(was.p[s->v], anchored(l, was, s)))) > 0.0015f * l->size; some |= moved.p[i]; }
    if (!some) return;
    SIZED(m, tree, l->shells); SIZED(m, has, l->shells); FILL(has, 0);
    V3s way = {0};
    for (size_t i = 0; i < l->sits.n; i++) {
        const Sits *s = &l->sits.p[i]; const uint32_t own = l->shell.p[s->v]; size_t k = 0;
        // (Those that stay as they are still say that a piece is not off.)
        while (k < all.n && !(all.p[k].a == own && all.p[k].b == s->shell)) k++;
        if (k == all.n) PUSH(m, all, ((Pair){.a = own, .b = s->shell, .least_ = FLT_MAX, .slid = FLT_MAX}));
        Pair *p = &all.p[k];
        const V3 q = a.p[s->v]; const float slid = fabsf(len(sub(q, anchored(l, a, s))) - len(sub(was.p[s->v], anchored(l, was, s))));
        if (!s->under) { p->n++; p->slid = leastf(p->slid, slid); }
        if (!moved.p[i]) { if (!s->under) p->least_ = 0.f; continue; }
        if (!s->under && p->least_ <= 0.f) continue;
        if (!has.p[s->shell]) { tree.p[s->shell] = tree_of(m, a, c, l->of.p[s->shell]); has.p[s->shell] = 1; }
        Near n;
        if (!bvh_nearest(&tree.p[s->shell], q, FLT_MAX, &n)) continue;
        const uint32_t t = l->of.p[s->shell].p[n.tri]; const float out = dot(sub(q, n.at), unit(across(a, c, t)));
        if (!s->under) { const float d = out < 0.f ? 0.f : n.d; if (d < p->least_) { p->least_ = d; p->at = was.p[s->v]; p->now = q; } continue; }
        // Right over the face, not past its rim: there it only looks out at the end of a sleeve.
        if (out < 0.0022f * l->size || out < 0.9f * n.d || n.d > 0.06f * l->size) continue;
        if (!way.n) way = ways(m, l, a);
        if (dot(way.p[s->v], across(a, c, t)) <= 0.f) continue;
        p->area += l->area.p[s->v];
        if (out > p->deep) { p->deep = out; p->at = was.p[s->v]; p->now = q; p->way = way.p[s->v]; p->any = true; }
    }
    for (size_t k = 0; k < all.n; k++) {
        const Pair *p = &all.p[k];
        if (p->n && p->least_ < FLT_MAX && p->least_ > 0.008f * l->size && l->large.p[p->a] <= l->large.p[p->b]) {
            // It may sit on a third that it goes with: an eye in its socket, both in a helmet.
            bool other = false;
            for (size_t i = 0; i < all.n; i++) other |= i != k && all.p[i].a == p->a && all.p[i].n && all.p[i].least_ <= 0.f;
            if (!other) told(keep, x, (BonesFault){.kind = BONES_OFF, .much = p->least_, .at = p->at, .now = p->now, .of = shell_mat(l, p->a), .by = shell_mat(l, p->b)});
        }
        // Two pieces of one stuff may only be stuck into each other, a neck into a trunk: a little of the one looks out of the other in any pose.
        const bool alike = !strcmp(shell_mat(l, p->a), shell_mat(l, p->b));
        if (p->any && p->area > 0.0003f * l->size * l->size && (!alike || p->deep > 0.02f * l->size)) told(keep, x, (BonesFault){.kind = BONES_THROUGH, .much = p->deep, .area = p->area, .at = p->at, .now = p->now, .way = p->way, .of = shell_mat(l, p->a), .by = shell_mat(l, p->b)});
    }
}
// ---- one skin: what it holds of its room, and where it stands inside out
static V3 middle_of(V3s at, const Ids *c, size_t t) { return mul(add(add(corner(at, c, t, 0), corner(at, c, t, 1)), corner(at, c, t, 2)), 1.f / 3.f); }
static float longer(const BonesLook *l, V3s was, V3s is, const Ids *c, uint32_t t) {
    float o = 0.f; const float least_ = 0.002f * l->size;
    for (int k = 0; k < 3; k++) o = mostf(o, (len(sub(corner(is, c, t, k), corner(is, c, t, (k + 1) % 3))) + least_) / (len(sub(corner(was, c, t, k), corner(was, c, t, (k + 1) % 3))) + least_));
    return o;
}
/// Whether anybody can see it: not in a crease or an armpit, where skin of the same body is before it whichever way one looks.
static bool seen(const BonesLook *l, const Bvh *now, V3 p, V3 way, float broad) {
    const V3 side = unit(cross(way, fabsf(way.c[2]) < 0.8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), up = cross(way, side); int open = 0;
    for (int k = 0; k < 5; k++) {
        const V3 d = k ? unit(add(way, mul(k % 2 ? side : up, k > 2 ? -1.f : 1.f))) : way; Hit h;
        open += !bvh_next(now, p, d, 2e-4f * l->size, 1.5f * broad, &h);
    }
    return open >= 3;
}
/// Whether what goes along and what stays are about as thick there: not a leg on a trunk or a head on a thin neck, that lose nothing where they lie on each other.
static bool even(const BonesLook *l, Floats on, V3 at, float broad, float reach) {
    float far[2] = {0.f, 0.f}, sum[2] = {0.f, 0.f};
    for (size_t v = 0; v < on.n; v++) {
        const float o = on.p[v], d = len(sub(l->f->mesh.at.p[v], at)); const int side = o > 0.5f;
        if ((o > 0.01f && o < 0.99f) || d > reach * 0.75f || hairy(shell_mat(l, l->shell.p[v]))) continue;
        far[side] += d; sum[side] += 1.f;
    }
    // Nearest, a tube's skin is as far from the joint as it is thick; what is much further all round is another body.
    return broad > 0.f && sum[0] > 0.f && sum[1] > 0.f && far[0] / sum[0] < 1.8f * far[1] / sum[1] && far[1] / sum[1] < 1.8f * far[0] / sum[0];
}
/// What the skin round the joint takes in, piece by piece, seen from the joint: both ends of it go as they are, so bent it is as much, if nothing is lost.
static void rooms(Mem *m, const BonesLook *l, V3s a, V3s b, Floats on, V3 at, float broad, Quat turn, Mem *keep, BonesBend *x) {
    const Ids *c = &l->f->mesh.corners; const V3s was = l->f->mesh.at; Reals room[3] = {{0}, {0}, {0}}; Floats skin = {0}; Ids over = {0}, near = {0}, drawn = {0}; Flags sheet = {0}; const float reach = 4.f * broad;
    for (int k = 0; k < 3; k++) { SIZED(m, room[k], l->shells); FILL(room[k], 0.); }
    SIZED(m, skin, l->shells); FILL(skin, 0.f);
    for (size_t t = 0; t < c->n / 3; t++) {
        bool goes = false, stays = false; const uint32_t s = AT(l->shell, c->p[t * 3]);
        if (len(sub(corner(was, c, t, 0), at)) < reach) PUSH(m, near, (uint32_t)t);
        for (int k = 0; k < 3; k++) { const float o = AT(on, c->p[t * 3 + (size_t)k]); goes |= o > 0.01f; stays |= o < 0.99f; }
        if (!goes || !stays) continue;
        for (int k = 0; k < 3; k++) { const V3s p = k ? k > 1 ? b : a : was; const D3 u = wide(sub(corner(p, c, t, 0), at)), v = wide(sub(corner(p, c, t, 1), at)), w = wide(sub(corner(p, c, t, 2), at)); room[k].p[s] += ddot(u, dcross(v, w)) / 6.; }
        const V3 n = across(was, c, t), to = across(a, c, t); const float o = (on.p[c->p[t * 3]] + on.p[c->p[t * 3 + 1]] + on.p[c->p[t * 3 + 2]]) / 3.f;
        skin.p[s] += len(n) * 0.5f;
        if (longer(l, was, a, c, (uint32_t)t) > LONG && !hairy(of_mat(l, (uint32_t)t))) PUSH(m, drawn, (uint32_t)t);
        // Turned over against the way it should look, so far between the two ends as it is.
        if (dot(to, lerp(n, quat_turn(turn, n), o)) < 0.f) PUSH(m, over, (uint32_t)t);
    }
    double sum[3] = {0., 0., 0.}, all = 0.;
    for (size_t s = 0; s < l->shells; s++) PUSH(m, sheet, hairy(shell_mat(l, (uint32_t)s)) || room[0].p[s] < 0.12 * (double)(skin.p[s] * broad));
    for (size_t s = 0; s < l->shells; s++) if (!sheet.p[s]) { for (int k = 0; k < 3; k++) sum[k] += room[k].p[s]; all += 0.4 * (double)(skin.p[s] * broad); }
    if (sum[0] > 0.) { all = most(all, sum[0]); x->room = (float)(1. + (sum[1] - sum[0]) / all); x->rolled = (float)(1. + (sum[2] - sum[0]) / all); }
    // A tube with the joint in the middle of it; where a limb leaves a trunk what is lost on one side is another's gain.
    x->tube = all > 0. && sum[0] > 0.9 * all && even(l, on, at, broad, reach);
    if (x->tube && x->room < THIN) PUSH(keep, x->faults, ((BonesFault){.kind = BONES_THIN, .much = mostf(x->room, 0.f), .at = at, .now = at}));
    if (x->tube && x->rolled < THIN) PUSH(keep, x->faults, ((BonesFault){.kind = BONES_ROLLED, .much = mostf(x->rolled, 0.f), .at = at, .now = at}));
    if ((!over.n && !drawn.n) || !(broad > 0.f)) return;
    const Bvh now = tree_of(m, a, c, near); BonesFault f = {.kind = BONES_FOLDED}, out = {.kind = BONES_DRAWN}; float far = 0.f;
    for (size_t i = 0; i < over.n; i++) {
        const uint32_t t = over.p[i]; const V3 n = across(was, c, t), p = middle_of(a, c, t); const float o = (on.p[c->p[t * 3]] + on.p[c->p[t * 3 + 1]] + on.p[c->p[t * 3 + 2]]) / 3.f; const V3 way = unit(lerp(n, quat_turn(turn, n), o));
        // A sheet that is shut lies in folds as it should.
        if (AT(sheet, AT(l->shell, c->p[t * 3])) || !seen(l, &now, p, way, broad)) continue;
        f.area += len(n) * 0.5f;
        if (len(n) * 0.5f > far) { far = len(n) * 0.5f; f.at = middle_of(was, c, t); f.now = p; f.way = way; }
    }
    for (size_t i = 0; i < drawn.n; i++) {
        const uint32_t t = drawn.p[i]; const V3 n = across(a, c, t), p = middle_of(a, c, t);
        if (!seen(l, &now, p, unit(n), broad)) continue;
        out.area += len(n) * 0.5f;
        const float s = longer(l, was, a, c, t);
        if (s > out.much) { out.much = s; out.at = middle_of(was, c, t); out.now = p; out.way = unit(n); }
    }
    x->drawn = out.area / (broad * broad);
    // Torn right through it counts though it be narrow: a forearm that hangs on the head.
    if (x->drawn > DRAWN || (out.much > 8.f && x->drawn > DRAWN / 8.f)) PUSH(keep, x->faults, out);
    x->folded = f.area / (broad * broad);
    if (x->folded > FOLD) PUSH(keep, x->faults, f);
}
void bones_judge(Mem *keep, const BonesLook *l, V3s a, V3s b, Floats on, V3 at, float broad, Quat turn, BonesBend *x) {
    Mem own;
    mem_open(&own);
    pieces(&own, l, a, keep, x);
    rooms(&own, l, a, b, on, at, broad, turn, keep, x);
    mem_close(&own);
}
