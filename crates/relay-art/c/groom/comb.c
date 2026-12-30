// The guides: from a root, step by step, the way a hair of its kind goes. It leaves the skin as it grew, is combed along the head while it lies
// on it, and then falls, or goes with the wind; on its way it rests on whatever is under it and stays below what presses on it. The C of
// src/groom/comb.rs.
#include "groom/in.h"
#include "stuff/face.h"

#define AXIS -1.5f                                              /* the height of the line rows of braids go round */
static bool knotted(const RStyle *s) { return s->comb.is == COMB_KNOT; }
static bool two_tails(const RStyle *s) { return knotted(s) && (s->comb.knot == KNOT_TAILS || s->comb.knot == KNOT_BRAIDS); }
static bool plaited(const RStyle *s) { return s->comb.knot == KNOT_BRAID || s->comb.knot == KNOT_BRAIDS; }
static V3 to_f(D3 v) { return v3((float)v.c[0], (float)v.c[1], (float)v.c[2]); }
static bool nought(V3 v) { return v.c[0] == 0.f && v.c[1] == 0.f && v.c[2] == 0.f; }

void groom_smooth(V3 *p, size_t n, int times) {
    for (int t = 0; t < times && n; t++) {
        V3 was = p[0];
        for (size_t i = 1; i + 1 < n; i++) {
            V3 now = p[i];
            p[i] = add(mul(now, 0.5f), mul(add(was, p[i + 1]), 0.25f));
            was = now;
        }
    }
}
void groom_even(Mem *m, Floats *sum, const V3 *p, size_t many, V3 *out, size_t n) {
    if (many < 2) { for (size_t k = 0; k < n; k++) out[k] = p[0]; return; }
    SIZED(m, *sum, many);
    AT(*sum, 0) = 0.f;
    for (size_t i = 1; i < many; i++) AT(*sum, i) = AT(*sum, i - 1) + len(sub(p[i], p[i - 1]));
    float all = AT(*sum, many - 1);
    size_t i = 0;
    for (size_t k = 0; k < n; k++) {
        float x = all * (float)k / (float)(n - 1);
        // What is asked for only grows, so where it is does too.
        while (i < many && AT(*sum, i) < x) i++;
        size_t j = between(i, 1, many - 1);
        out[k] = lerp(p[j - 1], p[j], withinf((x - AT(*sum, j - 1)) / mostf(AT(*sum, j) - AT(*sum, j - 1), 1e-9f), 0.f, 1.f));
    }
}
float groom_parted(const RStyle *s, V3 l) {
    // It wanders a little, and ends at the crown.
    return s->part * (1.f - 0.25f * ease((l.c[1] + 6.f) / 10.f)) + 0.10f * sinf(l.c[1] * 1.9f);
}

/// How thick a tail of all its strands is, half across.
static float thick_of(const GroomCombing *c) {
    float many = (float)c->s.strands / (float)most_of(c->n_ties, two_tails(&c->s) ? 2 : 1);
    return 1.75f * withinf(sqrtf(many / 60000.f), 0.4f, 1.5f) * c->cm;
}
/// The way hair goes that lies on nothing.
static V3 freely(const GroomCombing *c, V3 p, float gone) {
    float cm = c->cm, turns = c->r->float_ ? 0.75f : leastf(c->gust * 0.55f, 0.6f);
    if (turns < 0.02f) return c->fall;
    // The air's own turns: large ones that all go with, small ones within.
    V3 q = mul(p, 1.f / (11.f * cm)), a = groom_drift(add(q, v3(0.f, 0.f, gone / (60.f * cm))), c->r->seed + 21), b = groom_drift(mul(q, 2.3f), c->r->seed + 22);
    return unit(add(c->fall, mul(add(a, mul(b, 0.45f)), 1.5f * turns * ease(gone / (9.f * cm)))));
}
/// The place on the head nearest to one given, brought out by its hair, and the line that leaves it.
static GroomTie tie_at(Mem *m, const GroomCombing *c, V3 l, const GroomWas *w, GroomRoom *room) {
    const RStyle *s = &c->s;
    const float cm = c->cm;
    V3 p = now_at(w, head_p(c->head, l));
    GroomOnSkin on;
    if (!groom_land_skin(c->land, p, 20.f * cm, &on)) on = (GroomOnSkin){0.f, p, {{0.f, 1.f, 0.f}}};
    V3 n = on.up;
    GroomTie t = {.at = add(on.at, mul(n, (s->high + 0.75f) * cm)), .out = n};
    float thick = thick_of(c), h = 0.4f * cm, long_ = s->long_ * cm, gone = 0.f;
    V3 d = plaited(s) ? unit(add(mul(n, 0.35f), v3(0.f, 0.f, -1.f))) : unit(add(n, v3(0.f, 0.f, 0.35f)));
    p = t.at;
    PUSH(m, t.line, p);
    while (gone < long_) {
        V3 want = freely(c, p, gone);
        d = unit(add(d, mul(sub(want, d), 1.f - expf(-h / (2.6f * cm)))));
        V3 q = add(p, mul(d, h));
        GroomUnder u = groom_land_under(c->land, q, room);
        float gap = thick * ease(gone / (3.f * cm) + 0.3f);
        if (u.d < gap) {
            q = add(q, mul(u.up, gap - u.d));
            d = unit(sub(d, mul(u.up, leastf(dot(d, u.up), 0.f))));
        }
        PUSH(m, t.line, q);
        p = q;
        gone += h;
    }
    size_t many = t.line.n;
    groom_smooth(t.line.p, many, 6);
    V3 across = unit(cross(sub(AT(t.line, 1), AT(t.line, 0)), v3(1.f, 0.02f, 0.f)));
    SIZED(m, t.up, many);
    for (size_t i = 0; i < many; i++) {
        V3 along = unit(sub(AT(t.line, least_of(i + 1, many - 1)), AT(t.line, most_of(i, 1) - 1)));
        across = unit(flat_on(across, along));
        AT(t.up, i) = across;
    }
    return t;
}
GroomCombing groom_combing_new(Mem *m, const RGroomRecipe *r, const RStyle *s, const GroomHead *head, const GroomLand *land, GroomRoom *room) {
    GroomCombing c = {.r = r, .s = *s, .head = head, .land = land, .cm = head->size, .beard = recipe_is(r->kind, "beard")};
    // Ten metres a second hold hair out level.
    V3 w = to_f(r->wind), fall;
    c.gust = len(w) / 7.f;
    if (r->float_) fall = c.gust > 0.f ? unit(add(w, v3(0.f, 0.f, -0.08f * len(w)))) : v3(0.f, 0.45f, -1.f);
    else fall = unit(add(v3(0.f, 0.f, -1.f), mul(w, leastf(c.gust / 7.f / 1.4f, 3.f))));
    c.fall = unit(fall);
    if (head->has_face) for (size_t i = 0; i < head->face.brow.n; i++) PUSH(m, c.brow, facial_cm(&head->face, AT(head->face.brow, i)));
    if (knotted(s)) {
        float h = s->knot;
        V3 at[2];
        size_t many = 1;
        switch (s->comb.knot) {
            case KNOT_TAILS: case KNOT_BRAIDS: at[0] = v3(7.4f, 3.6f, -2.f + h); at[1] = v3(-7.4f, 3.6f, -2.f + h); many = 2; break;
            case KNOT_BRAID: at[0] = v3(0.f, 9.6f, -3.f + h); break;
            case KNOT_BUN: at[0] = v3(0.f, 9.6f, 4.2f + h); break;
            default: at[0] = v3(0.f, 9.8f, 4.6f + h); break;
        }
        GroomTie ties[2 * GROOM_HEADS] = {0};
        for (size_t k = 0; k < many * head->many; k++) { const GroomWas w = groom_went(head, (uint32_t)(k / many)); ties[k] = tie_at(m, &c, at[k % many], &w, room); }
        for (size_t k = 0; k < many * head->many; k++) c.ties[k] = ties[k];
        c.n_ties = many;
    }
    return c;
}

/// The group a root is of, by where its hair goes.
uint32_t groom_group(const GroomCombing *c, V3 l) {
    const RStyle *s = &c->s;
    // Hairs of one side grow in among those of the other: a parting is no drawn line.
    if (s->comb.is == COMB_PART && l.c[1] < 3.8f)
        return 1 + (l.c[0] > groom_parted(s, l) + 0.16f * groom_drift(mul(l, 4.f), 77).c[0] + 0.24f * groom_drift(mul(l, 11.f), 78).c[0]);
    if (two_tails(s)) return 1 + (l.c[0] > groom_parted(s, l) + 0.1f * groom_drift(mul(l, 4.f), 77).c[0]);
    if (s->comb.is == COMB_ROWS) return (uint32_t)(1000 + to_i32(roundf(row_round(l) / ROW_)));
    if (s->comb.is == COMB_BROW || s->comb.is == COMB_LASH || s->comb.is == COMB_DOWN) return 1 + (l.c[0] > 0.f && c->head->has_face && !c->r->on.is && s->comb.is != COMB_DOWN);
    return 0;
}
/// How far under the jaw a place of a beard is.
static float throat(V3 l) { return ease((-10.8f - l.c[2]) / 1.6f) * ease((l.c[1] + 7.5f) / 3.f); }
/// How far above the middle of the brow a place is, in its half width; 0 where there is no face.
static float brow_at(const GroomCombing *c, V3 l) {
    size_t n = c->brow.n, k = 0;
    if (n < 2) return 0.f;
    float x = fabsf(l.c[0]);
    while (k + 2 < n && !(x < AT(c->brow, k + 1).c[0])) k++;
    V3 a = AT(c->brow, k), b = AT(c->brow, k + 1);
    float t = withinf((x - a.c[0]) / mostf(b.c[0] - a.c[0], 1e-4f), 0.f, 1.f);
    return (l.c[2] - mix(a.c[2], b.c[2], t)) / 0.45f;
}
/// Which of the ties what grows at a place is drawn to.
static size_t tie_of(const GroomCombing *c, V3 root, uint32_t group) { return groom_which(c->head, root) * c->n_ties + (c->n_ties > 1 && group == 1); }
/// The way hair is combed at a place on the head, along its skin.
static V3 combed_as(const GroomCombing *c, V3 l, V3 n, const GroomSeed *root, V3 r, uint32_t group, uint32_t i) {
    const RStyle *s = &c->s;
    const uint32_t seed = c->r->seed;
    V3 way;
    float front = ease((3.5f - l.c[1]) / 4.f), side = group == 2 ? 1.f : -1.f;
#define TO(...) unit(flat_on(__VA_ARGS__, n))
    switch (s->comb.is) {
        case COMB_PART: {
            float top = ease((l.c[2] - 5.f) / 5.f), gone = l.c[1] < 3.8f ? side * (0.25f + 0.95f * top) * front : l.c[0] * 0.08f;
            // What grows over the face is led back past it, more the nearer it grows to it.
            float face = ease((-3.f - r.c[1]) / 4.f) * ease((l.c[2] + 7.f) / 6.f);
            return TO(v3(gone, s->back * (0.35f + 0.65f * face) + 0.25f * (1.f - front), -0.25f - 0.9f * (1.f - top)));
        }
        case COMB_CROWN: {
            V3 d = sub(l, v3(1.1f, 5.2f, 11.3f));
            // In front it goes forward and a little to a side; round the ears and behind, down.
            float ahead = ease((2.5f - l.c[1]) / 5.f) * ease((l.c[2] - 5.f) / 3.f), up = s->stand * ease((-3.5f - l.c[1]) / 4.f) * ahead;
            V3 swirl = v3(-d.c[1] * 0.25f, d.c[0] * 0.25f, 0.f);
            return TO(add(mul(add(unit(d), mul(swirl, 0.1f)), 1.f), v3(0.60f * ahead, -0.2f * ahead + 1.2f * up, -0.35f * (1.f - ahead) + 0.7f * up)));
        }
        case COMB_BACK: {
            float low = ease((4.f - l.c[2]) / 6.f);
            return TO(v3(l.c[0] * 0.02f, 1.f, 0.15f - 0.55f * low - 1.2f * ease((l.c[1] - 4.f) / 6.f)));
        }
        case COMB_UP: return TO(v3(0.f, 0.6f, 0.3f));
        case COMB_KNOT: {
            // Round the head to it, not through: off the face and up over the ears first.
            V3 d = sub(head_l(c->head, SPOT(c->ties, tie_of(c, root->at, group)).at), l);
            float far = ease((len(d) - 5.f) / 8.f);
            return TO(add(unit(d), v3(0.f, 0.35f * far * front, 0.f)));
        }
        case COMB_ROWS: {
            float own = ((float)group - 1000.f) * ROW_, si = sinf(own), co = cosf(own), out = mostf(hypotf(l.c[0], l.c[2] - AXIS), 0.5f);
            // Straight back along its row, drawn onto its middle.
            float off = (row_round(l) - own) * out;
            return TO(add(v3(0.f, 1.f, -0.15f), mul(v3(co, 0.f, -si), withinf(-1.6f * off, -1.f, 1.f))));
        }
        case COMB_DOWN: {
            V3 own = to_f(c->r->way);
            bool free = nought(own) && !c->r->on.is;
            float up;
            if (free && groom_head_over_lip(c->head, root->at, &up)) {
                // A moustache parts under the nose, and goes out and down round the mouth.
                float t = ease(fabsf(l.c[0]) / 1.6f);
                // Under the nose itself it goes down: parted there at once it is two pads.
                float aside = 0.18f + 0.92f * ease(fabsf(l.c[0]) / 1.3f) - 0.35f * t;
                V3 stray = mul(groom_drift(mul(root->at, 1.4f / c->cm), seed + 13), 0.38f);
                return TO(add(v3(signf(l.c[0]) * aside, 0.f, -0.80f - 0.10f * t - 0.2f * ease(up / 1.2f)), stray));
            }
            V3 w = !nought(own) ? own : c->r->on.is ? v3(l.c[0] * 0.02f, 0.25f, -1.f) : v3(l.c[0] * 0.03f, -0.35f, -1.f);
            w = add(w, mul(groom_drift(mul(root->at, 0.3f / c->cm), seed + 3), 0.35f));
            // Under the jaw it is gathered forward to the chin, and hangs down the throat in no fringe.
            w = lerp(w, v3(-0.04f * l.c[0], -0.9f, -0.55f), free ? throat(r) : 0.f);
            // A beard's hairs go every way a little, forward under the jaw.
            if (c->beard) w = add(w, add(mul(groom_drift(mul(root->at, 1.1f / c->cm), seed + 13), 0.45f), v3(0.22f * chance(seed, i, 26), -0.25f, 0.f)));
            return TO(w);
        }
        case COMB_BROW: {
            float out = signf(l.c[0]);
            // Up only where it begins by the nose, soon along it, and down at its end; those over its middle bend down to it and those under it up.
            float t = withinf((fabsf(l.c[0]) - 1.f) / 4.2f, 0.f, 1.f), mid = withinf(brow_at(c, l), -1.f, 1.f), first = 1.f - ease(t / 0.30f);
            // Those under it rise the more the nearer the nose; none stands over its upper edge there, which would lift the brow's inner end.
            return TO(v3(out * (0.70f + 0.30f * ease(t / 0.3f)), 0.f, 0.16f * first + 0.16f * (1.f - t) - 0.27f * t - (0.34f + 0.14f * first) * mid + 0.34f * chance(seed, i, 5)));
        }
        default: way = v3(0.f, -1.f, 0.f); return TO(way);
    }
}
static V3 combed(const GroomCombing *c, V3 l, V3 n, const GroomSeed *root, V3 r, const GroomWas *w, uint32_t group, uint32_t i) { return now_way(w, combed_as(c, l, was_way(w, n), root, r, group, i)); }
/// How much what is drawn back has to go up here, 0 to 1, to go over an ear and not through it.
static float under_ear(const GroomCombing *c, V3 l) {
    if (!c->head->has_ears || !(knotted(&c->s) || c->s.comb.is == COMB_BACK) || c->r->float_) return 0.f;
    V3 lo = c->head->ears.lo, hi = c->head->ears.hi;
    if (l.c[2] < lo.c[2] - 1.f || fabsf(l.c[0]) < lo.c[0] - 1.5f) return 0.f;
    // Well over it: a hair goes beside its guides, and as much as they stand apart below one.
    return ease((hi.c[2] + 1.4f - l.c[2]) / 0.7f) * ease((l.c[1] - lo.c[1] + 1.8f) / 0.8f) * ease((hi.c[1] + 0.5f - l.c[1]) / 0.7f);
}
/// How long a hair is that grows here, metres.
static float long_of(const GroomCombing *c, V3 l, const GroomSeed *seed) {
    const RStyle *s = &c->s;
    float long_ = s->long_, up;
    if (groom_scalp(s)) {
        long_ *= mix(s->fade, 1.f, ease((l.c[2] - 3.2f) / 6.5f));
        if (s->comb.is == COMB_UP) long_ *= 0.55f + 0.45f * ease((l.c[2] - 4.f) / 6.f);
        // The down along its edge.
        float above = groom_head_above(c->head, seed->at);
        // What is cut short is cut shorter toward its edge: on the brow it ends in no shelf, and beside the ears and at the nape it runs out in
        // the skin.
        long_ *= s->long_ > 12.f ? 0.35f + 0.65f * ease(above / 1.3f + 0.25f)
            : s->fade < 0.7f ? mix(0.20f, 1.f, ease(above / 5.f)) * mix(0.62f, 1.f, ease((l.c[2] + 3.f) / 6.f))
            : mix(0.32f, 1.f, ease(above / 2.4f));
    } else if (c->beard) {
        // Fuller at the chin, short up the cheeks.
        long_ *= 0.4f + 0.6f * ease((-2.5f - l.c[2]) / 5.f) * (0.7f + 0.3f * ease((4.5f - fabsf(l.c[0])) / 3.f));
        // Shorter to its edge, or that is one of a thing that was put on.
        long_ *= (0.10f + 0.90f * ease(seed->much * 1.45f - 0.05f)) * (1.f - 0.72f * mostf(throat(l), 0.75f * ease((-seed->up.c[2] - 0.25f) / 0.45f)));
        // Under the lip it is a short tuft.
        long_ = mix(long_, leastf(long_, 1.5f), ease((-l.c[2] - 6.6f) / 0.6f) * ease((10.4f + l.c[2]) / 0.8f) * ease((2.2f - fabsf(l.c[0])) / 0.9f));
        // Over the mouth no longer than leaves it to be seen.
        if (groom_head_over_lip(c->head, seed->at, &up)) long_ = leastf(long_, (0.90f + 1.45f * mostf(up, 0.f)) * mix(1.f, 2.2f, ease((fabsf(l.c[0]) - 1.2f) / 1.6f)));
    } else if (s->comb.is == COMB_BROW) long_ *= 0.48f + 0.42f * ease((fabsf(l.c[0]) - 1.2f) / 1.8f) - 0.35f * ease((fabsf(l.c[0]) - 4.2f) / 1.5f);
    return long_ * c->cm;
}

void groom_stand(const GroomCombing *c, GroomGuide *g, GroomRoom *room) {
    const float cm = c->cm;
    for (size_t k = 0; k < g->n; k++) {
        GroomUnder u = groom_land_under(c->land, g->at[k], room);
        float least_ = k == 0 ? -1.f : 0.02f * cm;
        if (u.d < least_) {
            g->at[k] = add(g->at[k], mul(u.up, leastf(least_ - u.d, 1.5f * cm)));
            u.d = least_;
        }
        g->ground[k] = (V4){{u.up.c[0], u.up.c[1], u.up.c[2], u.d}};
        g->roof[k] = mostf(u.roof, 0.f);
    }
}
/// From where it is drawn together on: in a tail, a braid or a coil.
static void gathered(const GroomCombing *c, GroomPaper *on, size_t which, uint32_t i, uint32_t group, GroomGuide *g) {
    const RStyle *s = &c->s;
    const uint32_t seed = c->r->seed;
    const float cm = c->cm;
    const GroomTie *t = &SPOT(c->ties, which);
    V3s *path = &on->path, *ups = &on->ups;
    groom_smooth(path->p, path->n, 4);
    float head = groom_long(path->p, path->n);
    V3 axis = unit(sub(AT(t->line, 1), AT(t->line, 0))), u = AT(t->up, 0), v = unit(cross(axis, u));
    // It keeps in the tail the side it came from.
    V3 from = sub(AT(*path, path->n - 1), t->at);
    float angle = atan2f(dot(from, v), dot(from, u)) + 0.9f * chance(seed, i, 9), deep = sqrtf(luck_of(seed, i, 10)), thick = thick_of(c);
    size_t start = path->n;
    ups->n = 0;
    if (s->comb.knot == KNOT_BUN) {
        // Wound round and round where it is tied, over itself.
        float big = 1.55f * thick, small = 0.95f * thick, turns = withinf(s->long_ * cm / (TAU_ * big), 1.2f, 2.6f);
        V3 mid = add(t->at, mul(t->out, small * 0.55f)), high = flat_on(v3(0.f, 0.f, 1.f), t->out), a = unit(high), b = unit(cross(t->out, high));
        for (int j = 0; j <= 60; j++) {
            float x = (float)j / 60.f, w = angle + x * turns * TAU_;
            V3 ring = add(mul(a, cosf(w)), mul(b, sinf(w)));
            float swing = angle * 2.f + deep * 5.f + x * 3.4f, tube = small * (0.45f + 0.55f * deep) * ease(x * 7.f + 0.15f);
            PUSH(on->m, *path, add(mid, add(mul(ring, big * ease(x * 5.f + 0.25f) + tube * cosf(swing) * 0.9f), mul(t->out, tube * sinf(swing)))));
            PUSH(on->m, *ups, ring);
        }
    } else {
        size_t all = t->line.n;
        float share_ = 1.f - s->layers * 0.5f * luck_of(seed, i, 12);
        for (size_t j = 1; j < most_of(place((double)((float)all * share_)), 3); j++) {
            float x = (float)j / (float)(all - 1);
            V3 along = unit(sub(AT(t->line, least_of(j + 1, all - 1)), AT(t->line, j - 1))), up = AT(t->up, j), side = unit(cross(along, up));
            float wide_ = plaited(s) ? 0.f : thick * mix(0.42f, 1.f, ease(x * 4.f)) * mix(1.f, 0.45f, ease((x - 0.35f) / 0.65f)) * deep;
            PUSH(on->m, *path, add(AT(t->line, j), add(mul(up, wide_ * cosf(angle)), mul(side, wide_ * sinf(angle)))));
            PUSH(on->m, *ups, up);
        }
    }
    // The bend into the band is round.
    size_t first = start > 6 ? start - 6 : 0;
    groom_smooth(path->p + first, least_of(start + 6, path->n) - first, 4);
    float whole_ = groom_long(path->p, path->n);
    groom_even(on->m, &on->sum, path->p, path->n, g->at, g->n);
    g->group = group + 10 * (uint32_t)which;
    g->tie = head / whole_;
    g->row = 0.f;
    groom_stand(c, g, &on->room);
    // Past the band what is told of each point is the line's own way across, for its strands to be woven by.
    float far = GROOM_FAR * cm;
    for (size_t k = 0; k < g->n; k++) {
        float x = (float)k / (float)(g->n - 1);
        if (!(x > g->tie)) continue;
        V3 up = AT(*ups, least_of(place((double)roundf((x - g->tie) / (1.f - g->tie) * (float)(ups->n - 1))), ups->n - 1));
        g->ground[k] = (V4){{up.c[0], up.c[1], up.c[2], far}};
        g->roof[k] = far;
    }
}
/// Out of the lid, down a little and up.
static void lash_of(const GroomCombing *c, const GroomSeed *seed, uint32_t i, float long_, GroomGuide *g) {
    const GroomWas w = groom_was(c->head, seed->at);
    V3 l = head_as(c->head, was_at(&w, seed->at));
    // Its weight says which lid it is of: those of the lower one are short and go down.
    bool low = seed->much < 0.75f;
    float t = seed->on[0], masc = c->head->brows;
    V3 out = unit(v3(signf(l.c[0]) * (0.15f + 0.75f * t), -1.f, 0.f));
    long_ = long_ * (0.90f - 0.30f * masc) * (low ? 0.40f : 0.55f + 0.45f * ease(t * 1.3f)) * (0.85f + 0.3f * luck_of(c->r->seed, i, 3));
    const V3 up = now_way(&w, v3(0.f, 0.f, 1.f));
    float dip = low ? -0.55f : 0.05f, curl = low ? -0.15f : 0.56f - 0.20f * masc;
    for (size_t k = 0; k < g->n; k++) {
        float u = (float)k / (float)(g->n - 1);
        g->at[k] = add(seed->at, now_way(&w, add(mul(out, long_ * u * (1.f - 0.18f * u)), v3(0.f, 0.f, long_ * (dip * u + curl * u * u)))));
        g->ground[k] = (V4){{up.c[0], up.c[1], up.c[2], GROOM_FAR * c->cm}};
        g->roof[k] = GROOM_FAR * c->cm;
    }
    g->group = 1 + (l.c[0] > 0.f) + 2 * (uint32_t)low;
    g->tie = g->row = 0.f;
}
static V3 hangs(float aside, V3 up) { return unit(flat_on(v3(aside, -0.55f, -1.f), up)); }
void groom_guide(const GroomCombing *c, const GroomSeed *seed, uint32_t i, GroomPaper *on, GroomGuide *g) {
    const RStyle *s = &c->s;
    const GroomHead *head = c->head;
    const float cm = c->cm;
    const uint32_t luck = c->r->seed;
    const bool scalp = groom_scalp(s), body = c->r->on.is, knot = knotted(s), part = s->comb.is == COMB_PART, rows = s->comb.is == COMB_ROWS, high = s->comb.is == COMB_UP;
    // A hair goes by the head it stands on, wherever that is now; what falls falls.
    const GroomWas w = groom_was(head, seed->at);
    const V3 r = head_as(head, was_at(&w, seed->at));
    uint32_t group = groom_group(c, r);
    float long_ = long_of(c, r, seed);
    // One of the few at the front that hang in the face.
    const bool wisp = s->wisps > 0.f && scalp && !rows && !high && r.c[1] < -3.5f && fabsf(r.c[0]) > 3.f && groom_head_above(head, seed->at) < 2.4f && luck_of(luck, i, 20) < s->wisps;
    const bool fringe = s->fringe > 0.f && fabsf(r.c[0]) < 5.2f && groom_head_above(head, seed->at) < 4.2f && r.c[1] < -4.f;
    if (s->comb.is == COMB_LASH) { lash_of(c, seed, i, long_, g); return; }
    const float h = withinf(long_ / ((float)s->points * 2.f), 0.02f * cm, 0.4f * cm), layer = 0.75f + 0.5f * luck_of(luck, i, 7);
    V3 p = seed->at;
    const float own_side = signf(r.c[0]), aside = own_side * (0.5f + 0.4f * luck_of(luck, i, 21));
    const V3 first = wisp ? now_way(&w, hangs(aside, was_way(&w, seed->up))) : combed(c, r, seed->up, seed, r, &w, group, i);
    // Cut short at the sides it lies there, or it is thatch.
    float low = scalp && s->fade < 0.8f && s->lift < 0.65f ? mix(0.45f, 1.f, ease((r.c[2] - 3.f) / 5.5f)) : 1.f;
    // At the brow what is long goes back along the head at once: lifted, a lock comes down across the face.
    if (part && s->long_ > 12.f) low = low * (1.f - 0.6f * ease((-5.5f - r.c[1]) / 2.5f));
    const float lift = withinf(s->lift * low + 0.12f * chance(luck, i, 8), 0.02f, 1.f);
    V3 d = unit(add(mul(first, 1.f - lift), mul(seed->up, lift)));
    if (high || lift > 0.9f) d = unit(add(seed->up, add(mul(first, 0.15f), mul(groom_drift(mul(seed->at, 0.5f / cm), luck + 9), 0.25f))));
    V3s *path = &on->path;
    path->n = 0;
    PUSH(on->m, *path, p);
    float gone = 0.f;
    const size_t which = tie_of(c, seed->at, group);
    // Which way the hair of a groom that is part drawn up, part let hang, goes.
    const bool tied = knot && !wisp && groom_head_place(head, recipe_words("top"), seed->at) + s->tied > 0.5f + 0.5f * (1.f - s->tied);
    // Off a parting it stands up at once, and falls from there.
    const float rises = part ? 3.4f : 4.5f;
    // Of a parting at the side the lesser part lies lower, and the greater goes up beside it: both up is a notch in the head.
    low = part && (group == 2) == (s->part > 0.f) ? mix(1.f, 0.5f, ease((fabsf(s->part) - 1.f) / 2.2f)) : 1.f;
    if (knot) long_ = 60.f * cm;
    if (wisp) {
        group += GROOM_WISP * (i + 1);
        long_ = leastf(s->long_, 34.f) * cm * (0.45f + 0.4f * luck_of(luck, i, 22));
    }
    bool at_tie = false;
    // Long hair falls down the back, but for what grows before the temples: that comes down in front of the shoulders.
    const bool falls = scalp && !body && s->long_ > 18.f && !tied && !rows && !high;
    const bool fore = wisp || r.c[1] < -1.3f + 1.6f * groom_drift(mul(r, 0.3f), luck + 8).c[0];
    for (int most_ = 0; gone < long_ && most_ < 900; most_++) {
        V3 l = head_as(head, was_at(&w, p)), way;
        GroomUnder u = groom_land_under(c->land, p, &on->room);
        float near = ease(1.35f - u.d / ((s->high + 1.2f) * cm));
        if (knot && !tied && !wisp) way = unit(flat_on(now_way(&w, v3(0.04f * l.c[0], 0.25f, -1.f)), u.up));
        else if (wisp) way = now_way(&w, hangs(aside, was_way(&w, u.up)));
        else if (fringe) way = unit(flat_on(now_way(&w, v3(0.12f * own_side, -1.f, -0.25f)), u.up));
        else way = combed(c, l, u.up, seed, r, &w, group, i);
        V3 free = freely(c, p, gone);
        // On the skull it goes as it is combed; below, and off it, as it falls.
        float lies_on = body || !scalp ? near : knot && tied ? 1.f : rows ? near * ease((l.c[2] + 9.f) / 3.f) : near * ease((l.c[2] + 4.5f) / 5.f);
        float blown = c->gust > 0.f ? leastf(c->gust * 0.35f, 0.7f) * ease(gone / (3.f * cm)) : 0.f;
        V3 want = unit(lerp(free, way, lies_on * (1.f - blown)));
        if (scalp && !body && !fringe) {
            // What comes down over the brow goes past the face, not across it.
            float face = (wisp ? ease((6.9f - fabsf(l.c[0])) / 1.2f) * ease((-2.f - l.c[1]) / 2.f) * ease((7.f - l.c[2]) / 2.f)
                : ease((-5.f - l.c[1]) / 2.5f) * ease((7.f - fabsf(l.c[0])) / 2.f) * ease((8.5f - l.c[2]) / 2.5f)) * (1.f - blown);
            if (face > 0.f) {
                float side = part && group == 2 ? 1.f : part && group == 1 ? -1.f : own_side, much = 2.4f * face;
                want = unit(add(want, now_way(&w, v3(side * much, 0.2f * much, 0.f))));
            }
        }
        if (falls && !fore) {
            float back = ease((-1.5f - l.c[2]) / 5.f) * ease((7.5f - l.c[1]) / 4.f) * (1.f - blown);
            want = unit(add(want, now_way(&w, v3(0.f, 1.1f * back, 0.f))));
        } else if (falls && l.c[2] < -13.f) {
            // In front it spreads over the chest, the foremost of it innermost.
            float out = withinf((r.c[1] + 5.5f) / 2.5f, -1.f, 1.f) + 1.1f * chance(luck, i, 24);
            want = unit(add(want, v3(0.42f * own_side * out * ease((-13.f - l.c[2]) / 4.f) * (1.f - blown), 0.f, 0.f)));
        }
        if (scalp && !body && l.c[2] < -10.f) {
            // On a shoulder it does not stay: it slides off before it or behind it, by which side of it it came down on.
            float lies = ease(1.5f - u.d / (1.2f * cm)) * ease((u.up.c[2] - 0.12f) / 0.4f) * ease((-10.f - l.c[2]) / 3.f) * (1.f - blown);
            if (lies > 0.f) {
                float to = fabsf(u.up.c[1]) > 0.25f ? signf(u.up.c[1]) : fore ? -1.f : 1.f;
                want = unit(add(want, mul(unit(flat_on(v3(-0.2f * signf(l.c[0]), 1.3f * to, -0.3f), u.up)), 1.6f * lies)));
            }
        }
        if (s->under > 0.f && s->cut < 50.f) {
            float t = s->under * ease(1.f - (l.c[2] - s->cut) / 4.5f);
            V3 round_ = v3(-l.c[0], 1.f - l.c[1], 0.f);
            if (len(round_) > 1.f) want = unit(add(want, mul(now_way(&w, unit(round_)), t * 0.75f)));
        }
        float stiff = s->stiff * cm * (1.f + 3.f * s->stand * ease((-2.f - r.c[1]) / 5.f) * ease((r.c[2] - 6.f) / 2.f));
        d = unit(add(d, mul(sub(want, d), 1.f - expf(-h / stiff))));
        float over = wisp || s->cut < 50.f ? 0.f : under_ear(c, l) * (1.f - blown);
        if (over > 0.f) d = unit(lerp(d, now_way(&w, v3(0.12f * signf(l.c[0]), -0.1f, 1.f)), over));
        V3 q = add(p, mul(d, h));
        GroomUnder v = groom_land_under(c->land, q, &on->room);
        float done = gone + h, gap = s->high * cm * layer * low * (1.f - expf(-done / (rises * cm))) * (fringe || wisp ? 0.5f : 1.f);
        // What is cut short at the sides lies close there.
        if (scalp && s->fade < 0.8f) gap *= mix(mostf(s->fade, 0.35f), 1.f, ease((r.c[2] - 2.5f) / 6.f));
        if (part) {
            // From a parting it rises little by little: at once it would stand along it as a crest.
            float off = hypotf(l.c[0] - groom_parted(s, l), mostf(l.c[1] - 3.8f, 0.f));
            gap *= mix(1.f, mix(0.60f, 1.f, ease(off / 4.5f)), ease((l.c[2] - 6.f) / 3.f));
        }
        if (high || lift > 0.9f) gap = 0.05f * cm;
        // Lower on the body it only lies on it.
        gap = leastf(gap, mix(0.35f * cm * layer, gap, ease((l.c[2] + 9.f) / 5.f)));
        gap = leastf(gap, mostf((v.d + v.roof) * (0.25f + 0.3f * luck_of(luck, i, 6)), 0.01f * cm));
        if (v.d < gap) {
            q = add(q, mul(v.up, leastf(gap - v.d, 1.2f * cm) * (v.d < 0.f ? 1.f : 0.7f)));
            d = unit(sub(d, mul(v.up, leastf(dot(d, v.up), 0.f))));
        } else if (v.roof < GROOM_FAR * 0.9f * cm && v.d > gap) {
            // Pressed by what is on it.
            q = sub(q, mul(v.up, v.d - gap));
            d = unit(sub(d, mul(v.up, mostf(dot(d, v.up), 0.f))));
        } else if (s->cling > 0.f && near > 0.f && c->gust < 0.3f && l.c[2] > -8.f) q = sub(q, mul(v.up, (v.d - gap) * leastf(s->cling * 0.35f, 1.f) * near));
        if (part && l.c[1] < 4.f && l.c[2] > 4.f) {
            // It never goes back over the parting.
            V3 there = head_as(head, was_at(&w, q));
            float x = groom_parted(s, there);
            if ((there.c[0] - x) * (group == 2 ? 1.f : -1.f) < 0.f) q = now_at(&w, head_p(head, v3(x, there.c[1], there.c[2])));
        }
        gone += len(sub(q, p));
        p = q;
        PUSH(on->m, *path, p);
        if (s->cut < 50.f && head_as(head, was_at(&w, p)).c[2] < s->cut - 0.8f) break;
        if (fringe && head_as(head, was_at(&w, p)).c[2] < 9.f - s->fringe) break;
        if (knot && !tied && gone > (wisp ? long_ : s->long_ * cm * 0.8f)) break;
        if (knot && tied && len(sub(SPOT(c->ties, which).at, p)) < 1.2f * cm) { at_tie = true; break; }
    }
    if (at_tie) { gathered(c, on, which, i, group, g); return; }
    groom_smooth(path->p, path->n, 3);
    groom_even(on->m, &on->sum, path->p, path->n, g->at, g->n);
    // What falls before a shoulder and what falls behind it part there: no strand goes between them.
    g->group = group + (falls && fore && !wisp ? 20 : 0);
    g->tie = knot ? 2.f : 0.f;
    g->row = rows ? (r.c[1] + 12.f) * cm : 0.f;
    groom_stand(c, g, &on->room);
}
