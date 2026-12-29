// src/rig/beast/hang.rs in C: which bones hold each place of a beast's skin: how far along the back or a leg it is, by the shapes it is on,
// each joint letting go over a width that suits it.
#include <stdlib.h>
#include "beast/work.h"

/// `at` has one more place than there are bones: where the last ends. `wide` is still to be told.
static BoneChain chained(Mem *m, Ids ids, V3s at) {
    BoneChain c = {.ids = ids, .at = at};
    PUSH(m, c.far, 0.f);
    for (size_t i = 0; i + 1 < at.n; i++) PUSH(m, c.far, AT(c.far, i) + len(sub(AT(at, i + 1), AT(at, i))));
    return c;
}
/// How far along it a place is. Where two stretches are about as near, a place between: over a width that grows with how far off the bone it
/// is, or thick flesh folds like a flap behind a knee.
static float chain_along(const BoneChain *c, V3 p, float soft) {
    enum { MOST = 64 };
    float off[MOST], far[MOST], nearest = FLT_MAX, sum = 0.f, all = 0.f;
    size_t n = c->at.n - 1;
    if (n > MOST) give_up("a chain of more than 64 bones");
    for (size_t i = 0; i < n; i++) {
        V3 a = AT(c->at, i), d = sub(AT(c->at, i + 1), a), e = sub(p, a);
        float t = dot(e, d) / mostf(dot(d, d), 1e-9f);
        // Before the first and past the last it runs on.
        if (i > 0) t = mostf(t, 0.f);
        if (i + 1 < n) t = leastf(t, 1.f);
        off[i] = len(sub(e, mul(d, t)));
        far[i] = AT(c->far, i) + (AT(c->far, i + 1) - AT(c->far, i)) * t;
        nearest = leastf(nearest, off[i]);
    }
    soft = soft + 0.34f * mostf(nearest - 0.03f, 0.f);
    for (size_t i = 0; i < n; i++) {
        float w = expf(-(off[i] - nearest) / soft);
        sum += w * far[i];
        all += w;
    }
    return sum / all;
}
/// What each of its bones has of a place so far along it; the caller leaves out what is not over 1e-4.
static float chain_past(const BoneChain *c, float s, size_t i) { return i == 0 ? 1.f : i >= c->ids.n ? 0.f : ease(0.5f + (s - AT(c->far, i)) / (2.f * AT(c->wide, i))); }
static float chain_share(const BoneChain *c, float s, size_t i) { return mostf(chain_past(c, s, i) - chain_past(c, s, i + 1), 0.f); }

typedef struct { Mem *m; const SkelBones *all; Words names; } Finding;
static uint16_t id_of(const Finding *f, const char *n) {
    for (size_t i = 0; i < f->names.n; i++) if (!strcmp(AT(f->names, i), n)) return (uint16_t)i;
    return 0;
}
static V3 at_of(const Finding *f, const char *n) {
    for (size_t i = 0; i < f->all->n; i++) if (!strcmp(AT(*f->all, i).name, n)) return AT(*f->all, i).at;
    return v3(0.f, 0.f, 0.f);
}
static BoneChain chain_of(const Finding *f, Words of, V3 end) {
    Ids ids = {0};
    V3s at = {0};
    for (size_t i = 0; i < of.n; i++) { PUSH(f->m, ids, id_of(f, AT(of, i))); PUSH(f->m, at, at_of(f, AT(of, i))); }
    PUSH(f->m, at, end);
    return chained(f->m, ids, at);
}
static float bone_long(const BoneChain *c, size_t i) {
    float a = len(sub(AT(c->at, i + 1), AT(c->at, i)));
    return i ? leastf(a, len(sub(AT(c->at, i), AT(c->at, i - 1)))) : a;
}
/// A knee bends over its own thickness, not half the leg.
static float knee(Row5s rings, size_t i) {
    if (!rings.n) return 0.04f;
    size_t b = 0;
    for (size_t k = 1; k < rings.n; k++) if (rank(fabsf(AT(rings, k).c[0] - (float)i)) < rank(fabsf(AT(rings, b).c[0] - (float)i))) b = k;
    return (AT(rings, b).c[3] + AT(rings, b).c[4]) / 2.f;
}
static BoneChain leg_of(const Finding *f, const char *const names[4], const char *side, V3 end, Row5s rings) {
    Words of = {0};
    for (int i = 0; i < 4; i++) PUSH(f->m, of, rig_words(f->m, "%s_%s", names[i], side));
    BoneChain c = chain_of(f, of, end);
    for (size_t i = 0; i < 4; i++) PUSH(f->m, c.wide, knee(rings, i) * 1.05f);
    return c;
}
BeastBones holds_bones(Mem *m, const BeastPlan *p, Words names) {
    static const char *const FORE[4] = {"foreleg_upper", "foreleg_lower", "forefoot", "foretoe"}, *const ARM[4] = {"upperarm", "lowerarm", "hand", "middle_01"}, *const HIND[4] = {"thigh", "calf", "foot", "ball"};
    SkelBones all = beast_plan_bones(m, p);
    Finding f = {m, &all, names};
    BeastHead h = beast_head(p);
    BeastBones b = {.jaw = id_of(&f, "jaw"), .head = id_of(&f, "head"), .has_wing = p->has_wing, .snout = extra_snout(m, &h)};
    for (size_t i = 1; i + 1 < b.snout.at.n; i++) PUSH(m, b.trunk, id_of(&f, rig_words(m, "trunk_%02zu", i)));
    Words back = {0}, tails = {0};
    for (size_t i = 0; i < p->back.n; i++) PUSH(m, back, AT(p->back, i).name);
    for (size_t i = 0; i < all.n; i++) if (!strncmp(AT(all, i).name, "tail", 4)) PUSH(m, tails, AT(all, i).name);
    b.back = chain_of(&f, back, beast_head_p(&h, 0.f, 1.f, 0.f));
    for (size_t i = 0; i < back.n; i++) PUSH(m, b.back.wide, i + 1 == back.n ? (p->kind->cover == HIDE_WOOL ? 0.090f : 0.045f) : bone_long(&b.back, i) * 0.55f);
    V3 end = v3(0.f, 0.f, 0.f);
    if (p->brush.n) end = AT(p->brush, p->brush.n - 1);
    else if (p->tail.n) end = aside(AT(p->tail, p->tail.n - 1).c[0], AT(p->tail, p->tail.n - 1).c[1], 0.f);
    bool none = !tails.n;
    if (none) PUSH(m, tails, "pelvis");
    b.tail = chain_of(&f, tails, end);
    for (size_t i = 0; i < tails.n; i++) PUSH(m, b.tail.wide, none ? 0.1f : bone_long(&b.tail, i) * 0.5f);
    for (int s = 0; s < 2; s++) {
        const char *side = s ? "r" : "l";
        float k = s ? -1.f : 1.f;
        V3 toe = p->fore[5], ball = p->hind[4];
        b.fore[s] = leg_of(&f, plan_four(p) ? FORE : ARM, side, v3(toe.c[2] * k, -toe.c[0], toe.c[1]), p->fore_r);
        b.hind[s] = leg_of(&f, HIND, side, v3(ball.c[2] * k, -ball.c[0], ball.c[1]), p->hind_r);
        b.scapula[s] = id_of(&f, rig_words(m, "%s_%s", plan_four(p) ? "scapula" : "clavicle", side));
        b.ear[s] = id_of(&f, rig_words(m, "ear_%s", side));
        if (!p->has_wing) continue;
        V3 arm[3];
        wing_arm(&p->wing, arm);
        Ids ids = {0};
        V3s at = {0};
        for (int i = 0; i < 3; i++) PUSH(m, at, v3(arm[i].c[0] * k, arm[i].c[1], arm[i].c[2]));
        for (int i = 1; i <= 2; i++) PUSH(m, ids, id_of(&f, rig_words(m, "wing_0%d_%s", i, side)));
        b.wing[s] = chained(m, ids, at);
        for (int i = 0; i < 2; i++) PUSH(m, b.wing[s].wide, p->wing.thick[1] * 1.1f);
    }
    return b;
}
Shares holds_tail(Mem *m, const BeastBones *b, V3 p) {
    float s = chain_along(&b->tail, p, 0.02f);
    Shares out = {0};
    for (size_t i = 0; i < b->tail.ids.n; i++) {
        float w = chain_share(&b->tail, s, i);
        if (w > 1e-4f) PUSH(m, out, (Share){(uint16_t)AT(b->tail.ids, i), w});
    }
    return out;
}

static void give(Mem *m, Shares *out, uint32_t bone, float w) {
    if (!(w > 1e-4f)) return;
    for (size_t i = 0; i < out->n; i++) if (AT(*out, i).bone == bone) { AT(*out, i).by += w; return; }
    PUSH(m, *out, (Share){(uint16_t)bone, w});
}
static void give_chain(Mem *m, Shares *out, const BoneChain *c, float s, float by) {
    for (size_t i = 0; i < c->ids.n; i++) {
        float w = chain_share(c, s, i);
        if (w > 1e-4f) give(m, out, AT(c->ids, i), by * w);
    }
}
/// How far from what the recipe added on one bone, as `flesh_from_part` tells it.
static float from_own(const FleshField *f, V3 p, uint16_t bone) {
    size_t c[3];
    for (int k = 0; k < 3; k++) {
        float x = floorf((p.c[k] - f->lo.c[k]) / f->block);
        if (x < 0.f || x >= (float)f->n[k]) return 1.f;
        c[k] = place((double)x);
    }
    float d = 1.f;
    size_t i = (c[2] * f->n[1] + c[1]) * f->n[0] + c[0];
    for (size_t k = AT(f->start, i); k < AT(f->start, i + 1); k++) {
        const Flesh *q = &AT(f->pieces, AT(f->near, k));
        if (q->part.is == PART_OWN && q->part.n == bone && flesh_solid(q)) d = leastf(d, flesh_far(q, p));
    }
    return d;
}

typedef struct { Mem *m; const FleshField *f; const BeastPlan *p; const BeastHead *h; const BeastBones *b; V3s points; Ids own; V3 blade[2]; SharesList out; } Holding;
#define BIT(is) PART_BIT(PART_##is)
static Shares held(const Holding *o, V3 at) {
    Mem *m = o->m;
    const FleshField *f = o->f;
    const BeastPlan *p = o->p;
    const BeastBones *b = o->b;
    V3 shoulder = p->fore[1], hip = p->hind[0];
    Shares out = {0};
    float left = 1.f, rest = flesh_from_part(f, at, PART_ALL & ~BIT(OWN));
    for (size_t i = 0; i < o->own.n; i++) {
        float d = from_own(f, at, (uint16_t)AT(o->own, i)), w = ease((rest - d) / 0.02f + 0.2f) * left;
        give(m, &out, AT(o->own, i), w);
        left -= w;
    }
    int side = at.c[0] < 0.f;
    V3 q = left_of(at);
    float body = flesh_from_part(f, q, BIT(TRUNK) | BIT(HEAD));
    // ---- an ear, from its root on
    float ear = flesh_from_part(f, q, BIT(EAR));
    if (ear < 0.02f) {
        // One as wide as an elephant's hangs on all along its front edge, and gives there over a hand's breadth.
        float w = ease((body - ear) / (o->h->of.ear_thin > 0.f ? 0.070f : 0.018f) + (o->h->of.ear_thin > 0.f ? 0.f : 0.35f)) * ease((beast_up_ear(o->h, q) + 0.06f) / 0.16f);
        give(m, &out, b->ear[side], left * w);
        left *= 1.f - w;
    }
    // ---- a wing's arm, up from the back
    float arm = flesh_from_part(f, q, BIT(WING));
    if (b->has_wing && arm < 0.05f) {
        float s = chain_along(&b->wing[0], q, 0.02f), on = ease((leastf(body, flesh_from_part(f, q, BIT(ARM))) - arm) / 0.05f + 0.35f) * ease(s / 0.12f + 0.35f);
        give_chain(m, &out, &b->wing[side], s, left * on);
        left *= 1.f - on;
    }
    // ---- a trunk, down from the face
    if (b->trunk.n) {
        const Snout *s = &b->snout;
        float near = FLT_MAX, far = 0.f, r = 1.f;
        for (size_t i = 0; i + 1 < s->at.n; i++) {
            V3 a = AT(s->at, i), d = sub(AT(s->at, i + 1), a), e = sub(at, a);
            float t = withinf(dot(e, d) / mostf(dot(d, d), 1e-9f), 0.f, 1.f), off = len(sub(e, mul(d, t)));
            if (off < near) near = off, far = AT(s->far, i) + (AT(s->far, i + 1) - AT(s->far, i)) * t, r = AT(s->r, i) + (AT(s->r, i + 1) - AT(s->r, i)) * t;
        }
        // Each joint lets go over its own thickness, from half way through the piece before it.
        // The lip under its root is the jaw's, and nothing of the trunk itself is.
        float jaw = beast_of_jaw(o->h, at) * ease((near / r - 1.05f) / 0.35f) * ease(2.f - 2.f * far / mostf(AT(s->far, 2), 1e-6f)), whole = ease(3.f - 1.6f * near / r) * (1.f - jaw), was = 1.f, by = 0.f;
        for (size_t i = 0; i < b->trunk.n; i++) {
            float on = ease(0.5f + (far - AT(s->far, i + 1)) / (2.6f * AT(s->r, i + 1)));
            if (i) give(m, &out, AT(b->trunk, i - 1), left * whole * (was - on)), by += whole * (was - on);
            was = on;
        }
        give(m, &out, AT(b->trunk, b->trunk.n - 1), left * whole * was), by += whole * was;
        left *= 1.f - by;
    }
    // ---- the legs: their own shapes', and as they rise into the trunk, shared with it
    arm = flesh_from_part(f, q, BIT(ARM));
    float leg = flesh_from_part(f, q, BIT(LEG));
    if (arm < 0.10f && arm <= leg) {
        // Down from the shoulder all of it is the leg's; over it the blade has it.
        float s = chain_along(&b->fore[0], q, 0.02f), on = ease((body - arm) / 0.05f + 0.35f) * ease((shoulder.c[1] + 0.05f - q.c[2]) / 0.13f);
        give_chain(m, &out, &b->fore[side], s, left * on);
        left *= 1.f - on;
    } else if (leg < 0.12f) {
        float s = chain_along(&b->hind[0], q, 0.02f), on = ease((body - leg) / 0.09f + 0.45f) * ease((hip.c[1] + 0.080f - q.c[2] - 0.25f * mostf(q.c[1] + hip.c[0], 0.f)) / 0.23f);
        // A thigh that stands out to the side is as high as the hip all along: what is out from that is its own.
        if (p->hind[1].c[2] > hip.c[2] + 0.16f) on = ease((body - leg) / 0.05f + 0.45f) * ease((q.c[0] - hip.c[2]) / 0.20f + 0.35f);
        give_chain(m, &out, &b->hind[side], s, left * on);
        left *= 1.f - on;
    }
    // ---- the blade rides under the skin over the ribs
    V3 d = sub(o->blade[1], o->blade[0]), e = sub(v3(0.f, q.c[1], q.c[2]), o->blade[0]);
    float t = withinf(dot(e, d) / dot(d, d), 0.f, 1.f), off = len(sub(e, mul(d, t)));
    float w = plan_arms(p) ? 0.72f * ease(1.25f - off / 0.13f) * ease(q.c[0] / 0.05f) : 0.f;
    give(m, &out, b->scapula[side], left * w);
    left *= 1.f - w;
    // However long the hair on it.
    float tail = flesh_from_part(f, q, BIT(TAIL));
    if (tail < 0.03f + 1.2f * beast_coat_at(p, at, beast_of_place(o->h, at))) {
        float s = chain_along(&b->tail, at, 0.02f);
        w = ease((leastf(body, leg) - tail) / 0.03f + 0.3f) * ease(s / 0.05f + 0.4f);
        give_chain(m, &out, &b->tail, s, left * w);
        left *= 1.f - w;
    }
    // ---- the back, the neck and the head
    float s = chain_along(&b->back, v3(0.f, at.c[1], at.c[2]), 0.035f);
    for (size_t i = 0; i < b->back.ids.n; i++) {
        w = chain_share(&b->back, s, i);
        if (!(w > 1e-4f)) continue;
        uint32_t id = AT(b->back.ids, i);
        if (id == b->head) {
            float j = beast_of_jaw(o->h, at);
            give(m, &out, b->jaw, left * w * j);
            give(m, &out, id, left * w * (1.f - j));
        } else give(m, &out, id, left * w);
    }
    return out;
}
static void hold_some(void *of, size_t a, size_t to) { Holding *o = of; for (size_t i = a; i < to; i++) AT(o->out, i) = held(o, AT(o->points, i)); }
SharesList holds_hang(Mem *m, const FleshField *f, const BeastPlan *p, const BeastHead *h, const BeastBones *b, V3s points, unsigned threads) {
    Holding o = {.m = m, .f = f, .p = p, .h = h, .b = b, .points = points, .blade = {aside(p->fore[0].c[0], p->fore[0].c[1], 0.f), aside(p->fore[1].c[0], p->fore[1].c[1], 0.f)}};
    // The bones the recipe's own pieces are on, each once and in order.
    for (size_t i = 0; i < f->pieces.n; i++) {
        const Flesh *q = &AT(f->pieces, i);
        if (q->part.is != PART_OWN) continue;
        size_t k = 0;
        while (k < o.own.n && AT(o.own, k) < q->part.n) k++;
        if (k < o.own.n && AT(o.own, k) == q->part.n) continue;
        PUSH(m, o.own, q->part.n);
        for (size_t j = o.own.n - 1; j > k; j--) AT(o.own, j) = AT(o.own, j - 1);
        AT(o.own, k) = q->part.n;
    }
    SIZED(m, o.out, points.n);
    share(points.n, 128, threads, hold_some, &o);
    return o.out;
}

/// Thick flesh gives over all of itself, not along a line: round a haunch and a shoulder what holds a place goes over into what holds its
/// neighbours. `by`: how much of that each place takes part in.
typedef struct { Mem *m; Ats from; Ids of; const SharesList *was; SharesList *next; Floats by; } Evening;
static int by_number(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return (x > y) - (x < y); }
static void even_some(void *data, size_t a, size_t to) {
    Evening *e = data;
    for (size_t v = a; v < to; v++) {
        size_t from = AT(e->from, v), n = AT(e->from, v + 1) - from;
        Shares was = AT(*e->was, v);
        float by = AT(e->by, v);
        if (by <= 0.f || !n) { AT(*e->next, v) = was; continue; }
        float part = 0.5f * by / (float)n;
        Share all[512];
        size_t many = 0;
        for (size_t i = 0; i < was.n; i++) SPOT(all, many++) = (Share){AT(was, i).bone, AT(was, i).by * (1.f - 0.5f * by)};
        for (size_t k = 0; k < n; k++) {
            Shares o = AT(*e->was, AT(e->of, from + k));
            for (size_t i = 0; i < o.n; i++) {
                Share x = AT(o, i);
                size_t j = 0;
                while (j < many && all[j].bone != x.bone) j++;
                if (j < many) all[j].by += x.by * part;
                else SPOT(all, many++) = (Share){x.bone, x.by * part};
            }
        }
        Shares out = {0};
        for (size_t i = 0; i < many; i++) if (all[i].by > 5e-4f) PUSH(e->m, out, all[i]);
        AT(*e->next, v) = out;
    }
}
void holds_even(Mem *m, SharesList *hang, Tris tris, Floats by, unsigned threads) {
    Mem own;
    mem_open(&own);
    size_t n = hang->n;
    Ats start = {0}, end = {0}, from = {0};
    Ids of = {0}, once = {0};
    SIZED(&own, start, n + 1);
    FILL(start, 0);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) AT(start, AT(tris, t).v[k] + (size_t)1) += 2;
    for (size_t i = 0; i < n; i++) AT(start, i + 1) += AT(start, i);
    SIZED(&own, of, tris.n * 6);
    SIZED(&own, end, n);
    for (size_t i = 0; i < n; i++) AT(end, i) = AT(start, i);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t a = AT(tris, t).v[k], b = AT(tris, t).v[(k + 1) % 3];
        AT(of, AT(end, a)++) = b;
        AT(of, AT(end, b)++) = a;
    }
    // Ends come in any order and an edge is told by both its triangles: each neighbour once, in order.
    PUSH(&own, from, 0);
    for (size_t v = 0; v < n; v++) {
        size_t a = AT(start, v), many = AT(start, v + 1) - a;
        if (many) qsort(SPAN(of, a, many), many, sizeof(uint32_t), by_number);
        for (size_t i = 0; i < many; i++) if (!i || AT(of, a + i) != AT(of, a + i - 1)) PUSH(&own, once, AT(of, a + i));
        PUSH(&own, from, once.n);
    }
    // Two rounds' weights are kept at a time: the last one's and those being made of them. What takes no part stays where it was.
    SharesList other[2] = {{0}, {0}};
    Mem round_[2];
    for (int k = 0; k < 2; k++) { mem_open(&round_[k]); SIZED(&own, other[k], n); }
    for (int k = 0; k < 24; k++) {
        Mem *to = &round_[k % 2];
        mem_close(to), mem_open(to);
        Evening e = {.m = to, .from = from, .of = once, .was = k ? &other[(k + 1) % 2] : hang, .next = &other[k % 2], .by = by};
        share(n, 256, threads, even_some, &e);
    }
    for (size_t v = 0; v < n; v++) {
        Shares w = AT(other[1], v);
        if (w.p == AT(*hang, v).p) continue;
        Shares o = {0};
        SIZED(m, o, w.n);
        copy(o.p, w.p, w.n * sizeof *w.p);
        AT(*hang, v) = o;
    }
    mem_close(&round_[0]), mem_close(&round_[1]);
    mem_close(&own);
}
