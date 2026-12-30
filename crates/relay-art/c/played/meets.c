// What goes through what: parts of a body, and what it wears or holds, that lie in each other in a clip and did not as it stands; and a hand that comes off
// what it holds and goes back to it.
#include <float.h>
#include "mesh/winding.h"
#include "played/played.h"

/// A part in another: how deep at most, when, and in which of the frames looked at first and last.
typedef struct { size_t a, b; float deep, share; size_t at, from, to, many; } Pair;
LIST(Pair, Pairs);

static size_t part_of(const PlayedBody *b, size_t v) { const size_t j = AT(b->own, v); return j < b->main.n ? b->main.p[j] : 0; }
/// How many parts lie between two on the way from one to the other: 0 the same, 1 one hangs on the other.
static size_t steps(const PlayedBody *b, size_t x, size_t y) {
    const Joints *js = &b->f->joints;
    size_t n = 0;
    while (x != y && n < 64) {
        size_t *deeper = x > y ? &x : &y;           // a bone comes after the one it hangs on
        const size_t up = AT(*js, *deeper).parent;
        if (up == NO_BONE) return 64;
        *deeper = AT(b->main, up);
        // A bone that carries nothing is no part between.
        if (!(AT(b->weight, *deeper) > 0.) && x != y) continue;
        n++;
    }
    return n;
}
typedef struct { const Winding *w; const V3s *at; const Ids *which; const PlayedBody *b; Flags *in; } Buried;
static void buried(void *of, size_t from, size_t to) { const Buried *s = of; for (size_t i = from; i < to; i++) AT(*s->in, i) = fabsf(winding_at(s->w, AT(*s->at, AT(*s->which, i)))) > 0.5f; }

typedef struct { V3 lo, hi; bool is; } Nook;
LIST(Nook, Nooks);
/// Deep enough in it to be told of: `by` from each of its walls.
static bool in_room(const Nook *r, V3 l, float by) { return l.c[0] > r->lo.c[0] + by && l.c[0] < r->hi.c[0] - by && l.c[1] > r->lo.c[1] + by && l.c[1] < r->hi.c[1] - by && l.c[2] > r->lo.c[2] + by && l.c[2] < r->hi.c[2] - by; }
/// Whether a point lies on the far half of its part, from the joint that part hangs by.
static bool outer(const Nook *r, V3 p, float than) {
    const V3 far = v3(fabsf(r->lo.c[0]) > fabsf(r->hi.c[0]) ? r->lo.c[0] : r->hi.c[0], fabsf(r->lo.c[1]) > fabsf(r->hi.c[1]) ? r->lo.c[1] : r->hi.c[1], fabsf(r->lo.c[2]) > fabsf(r->hi.c[2]) ? r->lo.c[2] : r->hi.c[2]);
    const int k = fabsf(far.c[0]) > fabsf(far.c[1]) ? (fabsf(far.c[0]) > fabsf(far.c[2]) ? 0 : 2) : fabsf(far.c[1]) > fabsf(far.c[2]) ? 1 : 2;
    return p.c[k] / far.c[k] > than;
}
/// The room each part takes, seen from its own bone.
static Nooks rooms(Mem *m, const PlayedBody *b, Xfs *back) {
    Nooks o = {0};
    const size_t n = b->f->joints.n;
    SIZED(m, o, n);
    FILL(o, (Nook){0});
    for (size_t j = 0; j < n; j++) { const Xf x = trs_xf(&AT(b->rest, j)); PUSH(m, *back, trs_invert(&x)); }
    for (size_t v = 0; v < b->own.n; v++) {
        const size_t j = part_of(b, v);
        const V3 p = xf_point(&AT(*back, j), b->f->mesh.at.p[v]);
        Nook *r = &AT(o, j);
        r->lo = r->is ? lower(r->lo, p) : p;
        r->hi = r->is ? upper(r->hi, p) : p;
        r->is = true;
    }
    return o;
}
/// How near two parts come to each other as it stands.
static float apart(Mem *m, const PlayedBody *b, size_t x, size_t y) {
    Tri3s tris = {0};
    const Ids *c = &b->f->mesh.corners;
    for (size_t t = 0; t + 2 < c->n; t += 3) if (part_of(b, c->p[t]) == y) PUSH(m, tris, ((Tri3){{b->f->mesh.at.p[c->p[t]], b->f->mesh.at.p[c->p[t + 1]], b->f->mesh.at.p[c->p[t + 2]]}}));
    if (!tris.n) return FLT_MAX;
    const Bvh tree = bvh_on(m, tris, b->threads);
    float best = FLT_MAX;
    for (size_t q = 0; q < b->some.n; q++) { Near near; if (part_of(b, b->some.p[q]) == x && bvh_nearest(&tree, b->f->mesh.at.p[b->some.p[q]], leastf(best, b->high), &near)) best = near.d; }
    return best;
}
static bool trunk_word(const PlayedBody *b, size_t x) {
    static const char *const TRUNK[3] = {"pelvis", "spine", "neck"};
    bool is = false;
    for (int k = 0; k < 3; k++) is |= !strncmp(AT(b->plain, x), TRUNK[k], strlen(TRUNK[k]));
    return is;
}
/// Whether one of the two is the trunk the other's limb comes out of, whichever bone of the trunk that is.
static bool limb_of(const PlayedBody *b, size_t x, size_t y) { return trunk_word(b, x) != trunk_word(b, y); }
static bool hand_part(const PlayedBody *b, size_t j) { for (; j != NO_BONE; j = AT(b->f->joints, j).parent) if (!strncmp(AT(b->plain, j), "hand_", 5)) return true; return false; }
static void through(Play *p) {
    const PlayedBody *b = p->b;
    const Figure *f = b->f;
    Mem *m = p->m;
    const size_t faces = f->mesh.corners.n / 3;
    const float high = b->high;
    if (faces < 12 || !b->some.n || f->joints.n < 3) return;
    const size_t most_ = faces > 400000 ? 6 : faces > 100000 ? 12 : 18, step = p->n / most_ + 1;
    Xfs back = {0};
    const Nooks room = rooms(m, b, &back);
    Ats full = {0};
    for (size_t j = 0; j < room.n; j++) if (room.p[j].is) PUSH(m, full, j);
    if (full.n < 2) return;
    Pairs all = {0};
    Ats when = {0};
    for (size_t i = 0; i < p->n; i += step) PUSH(m, when, i);
    const size_t coarse = when.n;
    for (size_t w_ = 0; w_ <= when.n; w_++) {
        if (w_ == coarse && step > 1) {
            // Between those looked at, beside the deepest there: a blow is over in three frames.
            size_t best = SIZE_MAX;
            for (size_t e = 0; e < all.n; e++) if (all.p[e].deep > 0.02f * high && (best == SIZE_MAX || all.p[e].deep > all.p[best].deep)) best = e;
            if (best != SIZE_MAX) for (size_t k = 1; k < step && k < 5; k++) { if (all.p[best].at >= k) PUSH(m, when, all.p[best].at - k); if (all.p[best].at + k < p->n) PUSH(m, when, all.p[best].at + k); }
        }
        if (w_ >= when.n) break;
        const size_t i = when.p[w_];
        Mem one;
        mem_open(&one);
        Xfs in = {0};
        for (size_t j = 0; j < f->joints.n; j++) { const Xf x = trs_xf(&AT(p->g.p[i], j)); PUSH(&one, in, trs_invert(&x)); }
        // Only what comes into another part's room can be in that part.
        Ids which = {0};
        for (size_t q = 0; q < b->some.n; q++) {
            if (AT(b->sunk, q)) continue;
            const V3 x = AT(p->some, i * b->some.n + q);
            const size_t a = part_of(b, b->some.p[q]);
            bool near = false;
            for (size_t k = 0; k < full.n && !near; k++) {
                const size_t j = full.p[k];
                if (j == a) continue;
                near = in_room(&room.p[j], xf_point(&in.p[j], x), leastf(0.012f * high, 0.2f * b->thick.p[j])) && steps(b, a, j) > 1;
            }
            if (near) PUSH(&one, which, (uint32_t)q);
        }
        if (which.n > 2) {
            Tri3s tris = {0};
            V3s off = {0};
            Flags inside = {0};
            const V3s at = rig_posed(&one, f, p->c->frames.p[i], (Floats){0}, b->threads);
            played_skin(&one, b, at, &tris, &off);
            const Winding w = winding_new(&one, tris, b->threads);
            SIZED(&one, inside, which.n);
            FILL(inside, 0);
            Buried s = {&w, &off, &which, b, &inside};
            share(which.n, 64, b->threads, buried, &s);
            Ats parts = {0};
            for (size_t k = 0; k < which.n; k++) {
                const size_t a = part_of(b, b->some.p[which.p[k]]);
                bool had = !inside.p[k];
                for (size_t q = 0; q < parts.n && !had; q++) had = parts.p[q] == a;
                if (!had) PUSH(&one, parts, a);
            }
            for (size_t x = 0; x < parts.n; x++) {
                const size_t a = parts.p[x];
                Ids hits = {0};
                size_t own = 0;
                for (size_t q = 0; q < b->some.n; q++) own += part_of(b, b->some.p[q]) == a;
                Tri3s others = {0};
                Ids whose = {0};
                // Only skin near those points: what lies further off than that is told as so deep.
                V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
                for (size_t k = 0; k < which.n; k++) if (inside.p[k] && part_of(b, b->some.p[which.p[k]]) == a) { const V3 x_ = AT(at, b->some.p[which.p[k]]); lo = lower(lo, x_); hi = upper(hi, x_); }
                const V3 room_ = v3(0.15f * high, 0.15f * high, 0.15f * high);
                lo = sub(lo, room_);
                hi = add(hi, room_);
                for (size_t t = 0; t < tris.n; t++) {
                    const V3 *q = tris.p[t].p, u = lower(q[0], lower(q[1], q[2])), w_ = upper(q[0], upper(q[1], q[2]));
                    if (w_.c[0] < lo.c[0] || u.c[0] > hi.c[0] || w_.c[1] < lo.c[1] || u.c[1] > hi.c[1] || w_.c[2] < lo.c[2] || u.c[2] > hi.c[2]) continue;
                    const size_t j = part_of(b, f->mesh.corners.p[t * 3]);
                    if (j != a) { PUSH(&one, others, tris.p[t]); PUSH(&one, whose, (uint32_t)j); }
                }
                if (!others.n) continue;
                const Bvh tree = bvh_on(&one, others, b->threads);
                for (size_t k = 0; k < which.n; k++) {
                    const uint32_t v = b->some.p[which.p[k]];
                    Near near;
                    if (!inside.p[k] || part_of(b, v) != a || !bvh_nearest(&tree, AT(at, v), 0.5f * high, &near)) continue;
                    const size_t j = AT(whose, near.tri);
                    // A limb that folds comes against what it hangs on with its near half: flesh gives there.
                    const size_t between = steps(b, a, j);
                    if (between < 2 || (between < 5 && (rig_under(f, a, j) || rig_under(f, j, a) || limb_of(b, a, j)))) {
                        const size_t limb = trunk_word(b, a) || rig_under(f, j, a) ? j : a;
                        if (between < 2 || !outer(&room.p[limb], xf_point(&in.p[limb], AT(at, v)), b->feet.n > 2 ? 0.7f : 0.5f)) continue;         // (a beast's shoulders lie in its flanks)
                    }
                    size_t e = 0;
                    while (e < all.n && !(all.p[e].a == a && all.p[e].b == j)) e++;
                    while (hits.n <= e) PUSH(&one, hits, 0);
                    hits.p[e]++;
                    if (e == all.n) PUSH(m, all, ((Pair){.a = a, .b = j, .at = i, .from = i, .to = i}));
                    Pair *o = &all.p[e];
                    o->many++;
                    if (i > o->to) o->to = i;
                    if (i < o->from) o->from = i;
                    if (near.d > o->deep) { o->deep = near.d; o->at = i; }
                }
                for (size_t e = 0; e < hits.n; e++) if (own && all.p[e].a == a) all.p[e].share = mostf(all.p[e].share, (float)hits.p[e] / (float)own);
            }
        }
        mem_close(&one);
    }
    // The worst two; a part that is told of already is not told of again for the bone beside the one it is in.
    size_t told = 0;
    for (size_t i = 1; i < all.n; i++) for (size_t k = i; k && all.p[k - 1].deep < all.p[k].deep; k--) { const Pair x = all.p[k]; all.p[k] = all.p[k - 1]; all.p[k - 1] = x; }
    for (size_t i = 0; i < all.n && told < 2; i++) {
        const Pair one = all.p[i], *o = &one;
        bool had = false;
        for (size_t k = 0; k < i; k++) had |= all.p[k].at == SIZE_MAX && (all.p[k].a == o->a || all.p[k].a == o->b || all.p[k].b == o->a);
        if (had || o->deep < 0.018f * high || o->many < 3) continue;
        // What lies side by side as it stands presses a little into each other when it moves, as flesh does.
        // One sees it when half of the thinner one is in, or when much of a part is gone from sight; a fist against a chin is neither.
        const bool grip = (AT(b->thing, o->a) && hand_part(b, o->b)) || (AT(b->thing, o->b) && hand_part(b, o->a));
        if (grip) continue;
        const float thin = leastf(AT(b->thick, o->a), AT(b->thick, o->b)), seen = o->share > 0.4f ? 0.022f * high : mostf(0.04f * high, 0.5f * thin);
        const float limit = apart(m, b, o->a, o->b) < 0.015f * high ? mostf(seen, 0.045f * high) : seen;
        if (o->deep < limit) continue;
        const PlayedFault l = {.from = played_s(p, o->from), .to = played_s(p, o->to), .at = played_s(p, o->at), .far = o->deep / limit, .bone = o->a, .other = o->b};
        played_tell(p, &l, "through", l.far > 2.f, "move one of them clear at that time", "%s goes %s into %s at %.2f s (%.2f to %.2f s); as it stands it does not", played_name(p, o->a), played_far(p, o->deep), played_name(p, o->b), (double)l.at, (double)l.from, (double)l.to);
        told++;
        all.p[i].at = SIZE_MAX;
    }
}

// ---- what a hand holds
static bool hand_word(const char *s) { return !strcmp(s, "hand_l") || !strcmp(s, "hand_r"); }
static void holds(Play *p) {
    const PlayedBody *b = p->b;
    const Figure *f = b->f;
    Mem *m = p->m;
    const float high = b->high;
    const size_t n = f->joints.n;
    if (p->n < 8) return;
    Ats hands = {0};
    for (size_t j = 0; j < n; j++) if (hand_word(AT(b->plain, j))) PUSH(m, hands, j);
    if (!hands.n) return;
    Xfs back = {0};
    for (size_t j = 0; j < n; j++) { const Xf x = trs_xf(&AT(b->rest, j)); PUSH(m, back, trs_invert(&x)); }
    for (size_t j = 1; j < n; j++) {
        if (!AT(b->thing, j) || !(b->weight.p[j] > 0.)) continue;
        Tri3s tris = {0};
        for (size_t t = 0; t + 2 < f->mesh.corners.n; t += 3) {
            const uint32_t *v = &f->mesh.corners.p[t];
            if (AT(b->own, v[0]) == j) PUSH(m, tris, ((Tri3){{xf_point(&back.p[j], f->mesh.at.p[v[0]]), xf_point(&back.p[j], AT(f->mesh.at, v[1])), xf_point(&back.p[j], AT(f->mesh.at, v[2]))}}));
        }
        if (tris.n < 4) continue;
        const Bvh tree = bvh_on(m, tris, b->threads);
        for (size_t h = 0; h < hands.n; h++) {
            const size_t hand = hands.p[h];
            if (rig_under(f, j, hand) || rig_under(f, hand, j)) continue;
            Ids skin = {0};
            for (size_t v = 0; v < b->own.n; v++) if (AT(b->main, AT(b->own, v)) == AT(b->main, hand) && rig_under(f, b->own.p[v], hand)) PUSH(m, skin, (uint32_t)v);
            if (skin.n < 4) continue;
            Ids few = {0};
            for (size_t i = 0; i < skin.n; i += skin.n / 200 + 1) PUSH(m, few, skin.p[i]);
            // How far each of those points is from the thing in each frame. The hand holds it by those that touch it most of the time, and is off it when they are.
            Floats all = {0}, gap = {0};
            for (size_t i = 0; i < p->n; i++) {
                const V3s at = rig_points(m, f, p->c->frames.p[i], few);
                const Xf x = trs_xf(&AT(p->g.p[i], j)), in = trs_invert(&x);
                for (size_t q = 0; q < at.n; q++) { Near near; PUSH(m, all, bvh_nearest(&tree, xf_point(&in, at.p[q]), 0.12f * high, &near) ? near.d : 0.12f * high); }
            }
            Ids by = {0};
            for (size_t q = 0; q < few.n; q++) { size_t on = 0; for (size_t i = 0; i < p->n; i++) on += AT(all, i * few.n + q) < 0.006f * high; if (on * 2 > p->n) PUSH(m, by, (uint32_t)q); }
            if (by.n < 3) continue;
            size_t held = 0;
            for (size_t i = 0; i < p->n; i++) {
                float sum = 0.f;
                for (size_t q = 0; q < by.n; q++) sum += AT(all, i * few.n + by.p[q]);
                PUSH(m, gap, sum / (float)by.n);
                held += gap.p[i] < 0.009f * high;
            }
            if (held * 2 < p->n) continue;
            // Off it by a little, and it goes on as if it held it: taken off for good, or far, it is meant.
            for (size_t i = 0; i < p->n;) {
                if (gap.p[i] < 0.014f * high) { i++; continue; }
                const size_t from = i;
                float far = 0.f;
                size_t at = i;
                while (i < p->n && gap.p[i] >= 0.014f * high) { if (gap.p[i] > far) { far = gap.p[i]; at = i; } i++; }
                if (far > 0.09f * high || i - from < 2 || !from || i == p->n) continue;
                const PlayedFault l = {.from = played_s(p, from), .to = played_s(p, i - 1), .at = played_s(p, at), .far = far / (0.014f * high), .bone = hand, .other = j};
                played_tell(p, &l, "held", l.far > 2.5f, "bring the hand to a place on the thing in every frame, not only at the keys", "%s comes %s off %s at %.2f s (%.2f to %.2f s), which it holds the rest of the time", played_name(p, hand), played_far(p, far), played_name(p, j), (double)l.at, (double)l.from, (double)l.to);
                break;
            }
        }
    }
}

void played_meets(Play *p) {
    through(p);
    holds(p);
}
