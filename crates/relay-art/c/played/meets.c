// What goes through what: parts of a body, and what it wears or holds, that lie in each other in a clip and did not as it stands; and a hand that comes off
// what it holds and goes back to it.
#include <float.h>
#include <stdlib.h>
#include "mesh/winding.h"
#include "played/played.h"

/// A part in another: how deep at most, when, and in which of the frames looked at first and last.
typedef struct { size_t a, b; float deep; size_t at, from, to, many; } Pair;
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
static void through(Play *p) {
    const PlayedBody *b = p->b;
    const Figure *f = b->f;
    Mem *m = p->m;
    const size_t faces = f->mesh.corners.n / 3;
    const float high = b->high;
    if (faces < 12 || !b->some.n || f->joints.n < 3) return;
    const size_t most_ = faces > 400000 ? 6 : faces > 100000 ? 12 : 24, step = p->n / most_ + 1;
    Xfs back = {0};
    const Nooks room = rooms(m, b, &back);
    Ats full = {0};
    for (size_t j = 0; j < room.n; j++) if (room.p[j].is) PUSH(m, full, j);
    if (full.n < 2) return;
    Pairs all = {0};
    for (size_t i = 0; i < p->n; i += step) {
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
                const V3 l = xf_point(&in.p[j], x);
                const Nook *r = &room.p[j];
                near = l.c[0] > r->lo.c[0] && l.c[0] < r->hi.c[0] && l.c[1] > r->lo.c[1] && l.c[1] < r->hi.c[1] && l.c[2] > r->lo.c[2] && l.c[2] < r->hi.c[2] && steps(b, a, j) > 1;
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
                Tri3s others = {0};
                Ids whose = {0};
                for (size_t t = 0; t < tris.n; t++) { const size_t j = part_of(b, f->mesh.corners.p[t * 3]); if (j != a) { PUSH(&one, others, tris.p[t]); PUSH(&one, whose, (uint32_t)j); } }
                if (!others.n) continue;
                const Bvh tree = bvh_on(&one, others, b->threads);
                for (size_t k = 0; k < which.n; k++) {
                    const uint32_t v = b->some.p[which.p[k]];
                    Near near;
                    if (!inside.p[k] || part_of(b, v) != a || !bvh_nearest(&tree, AT(at, v), 0.5f * high, &near)) continue;
                    const size_t j = AT(whose, near.tri);
                    if (steps(b, a, j) < 2) continue;
                    size_t e = 0;
                    while (e < all.n && !(all.p[e].a == a && all.p[e].b == j)) e++;
                    if (e == all.n) PUSH(m, all, ((Pair){.a = a, .b = j, .at = i, .from = i, .to = i}));
                    Pair *o = &all.p[e];
                    o->many++;
                    o->to = i;
                    if (near.d > o->deep) { o->deep = near.d; o->at = i; }
                }
            }
        }
        mem_close(&one);
    }
    // The worst two, a pair told once whichever is in which.
    size_t told = 0;
    for (size_t i = 1; i < all.n; i++) for (size_t k = i; k && all.p[k - 1].deep < all.p[k].deep; k--) { const Pair x = all.p[k]; all.p[k] = all.p[k - 1]; all.p[k - 1] = x; }
    for (size_t i = 0; i < all.n && told < 2; i++) {
        const Pair *o = &all.p[i];
        bool had = false;
        for (size_t k = 0; k < i; k++) had |= all.p[k].a == o->b && all.p[k].b == o->a;
        if (had || o->deep < 0.018f * high || o->many < 3) continue;
        // What lies side by side as it stands presses a little into each other when it moves, as flesh does.
        const float limit = apart(m, b, o->a, o->b) < 0.015f * high ? 0.045f * high : 0.018f * high;
        if (o->deep < limit) continue;
        const PlayedFault l = {.from = played_s(p, o->from), .to = played_s(p, o->to), .at = played_s(p, o->at), .far = o->deep / limit, .bone = o->a, .other = o->b};
        played_tell(p, &l, "through", l.far > 2.f, "move one of them clear at that time", "%s goes %s into %s at %.2f s (%.2f to %.2f s); as it stands it does not", played_name(p, o->a), played_far(p, o->deep), played_name(p, o->b), (double)l.at, (double)l.from, (double)l.to);
        told++;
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
    // A thing is a bone whose piece hangs on it alone, and that is no part of a body: it hangs on a hand, on nothing, or on the root.
    Flags whole_ = {0};
    SIZED(m, whole_, n);
    FILL(whole_, 2);
    for (size_t v = 0; v < b->own.n; v++) { const size_t j = AT(b->own, v); if (j < n) whole_.p[j] = whole_.p[j] && f->skin.p[v].c[0].by > 0.98f; }
    for (size_t j = 1; j < n; j++) {
        if (whole_.p[j] != 1 || !(b->weight.p[j] > 0.)) continue;
        size_t on = AT(f->joints, j).parent;
        const bool in_hand = on != NO_BONE && hand_word(b->plain.p[on]);
        if (!in_hand && on != NO_BONE && AT(f->joints, on).parent != NO_BONE) continue;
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
            for (size_t i = 0; i < skin.n; i += skin.n / 150 + 1) PUSH(m, few, skin.p[i]);
            Floats gap = {0};
            size_t held = 0;
            for (size_t i = 0; i < p->n; i++) {
                const V3s at = rig_points(m, f, p->c->frames.p[i], few);
                const Xf x = trs_xf(&AT(p->g.p[i], j)), in = trs_invert(&x);
                float best = 0.3f * high;
                for (size_t q = 0; q < at.n; q++) { Near near; if (bvh_nearest(&tree, xf_point(&in, at.p[q]), best, &near)) best = near.d; }
                PUSH(m, gap, best);
                held += best < 0.012f * high;
            }
            if (held * 2 < p->n) continue;
            // Off it by a little, and it goes on as if it held it: taken off for good, or far, it is meant.
            for (size_t i = 0; i < p->n;) {
                if (gap.p[i] < 0.014f * high) { i++; continue; }
                const size_t from = i;
                float far = 0.f;
                size_t at = i;
                while (i < p->n && gap.p[i] >= 0.014f * high) { if (gap.p[i] > far) { far = gap.p[i]; at = i; } i++; }
                if (far > 0.09f * high || i - from < 2 || (from && i == p->n && far > 0.05f * high)) continue;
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
