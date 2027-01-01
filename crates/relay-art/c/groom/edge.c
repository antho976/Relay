// See edge.h. How far a point is from where hair ends is handed on from point to point over the skin, each knowing which place of the end it is nearest to, so that an ear is not near
// the cheek beside it. How long hair is there, and how deep the coat, is gathered at those places.
#include "groom/edge.h"
#include "groom/in.h"
#include "tex/noise.h"

#define REACH_ 0.06f                                            /* metres: nothing is changed further in */
#define NEXT_ 0.012f                                            /* places of the end so near each other are one */
/// One place where it ends. long_, thick, deep: the longest and the closest hair that is nearest to it, and how far in the last of that is.
typedef struct { uint32_t at, like; float long_, thick, deep, over; } End;
LIST(End, Ends);

static float dense(const GroomOwn *o, size_t v) { return o->density.n ? AT(o->density, v) : 1.f; }
/// A number for each place, the same for points that lie on one another: a skin is cut along the seams of its pictures.
static Ids places(Mem *own, const GroomOwn *o, size_t *many) {
    Ids to = {0};
    Map3 at = {0};
    SIZED(own, to, o->at.n);
    *many = 0;
    for (size_t v = 0; v < o->at.n; v++) {
        uint32_t k[3];
        const V3 p = add(AT(o->at, v), v3(0.f, 0.f, 0.f));       // -0 is 0
        memcpy(k, p.c, sizeof k);
        uint32_t is = map_get(&at, k[0], k[1], k[2]);
        if (is == UINT32_MAX) { is = (uint32_t)(*many)++; map_set(own, &at, k[0], k[1], k[2], is); }
        AT(to, v) = is;
    }
    return to;
}
/// 1 where a coat is 1.5 cm long at most, 0 from 3 on: short hair is seen one by one where it ends, and of longer hair the locks are. Let go of its lock, that crosses the next as a net.
static float short_of(float long_) { return 1.f - ease((long_ - 0.015f) / 0.015f); }
/// How long its hair is in the mean, by the skin it stands on: before a long coat there are tufts of a few mm on the bare skin, and it is no short one for them.
static float long_in(const GroomOwn *o) {
    double skin = 0., sum = 0.;
    for (size_t t = 0; t < o->tris.n; t++) {
        const uint32_t *v = AT(o->tris, t).v;
        const float is = (AT(o->length, v[0]) + AT(o->length, v[1]) + AT(o->length, v[2])) / 3.f;
        if (!(AT(o->length, v[0]) > 2e-4f && AT(o->length, v[1]) > 2e-4f && AT(o->length, v[2]) > 2e-4f)) continue;
        const double size = (double)len(cross(sub(AT(o->at, v[1]), AT(o->at, v[0])), sub(AT(o->at, v[2]), AT(o->at, v[0]))));
        skin += size; sum += size * (double)is;
    }
    return skin > 0. ? (float)(sum / skin) : 0.f;
}
void groom_edge(Mem *m, GroomOwn *o, float over, uint32_t seed, GroomEdge *out) {
    const size_t n = o->at.n;
    *out = (GroomEdge){0};
    SIZED(m, out->in, n);
    SIZED(m, out->over, n);
    FILL(out->in, EDGE_FAR);
    FILL(out->over, 0.f);
    for (uint32_t v = 0; v < n; v++) PUSH(m, out->like, v);
    Mem own;
    mem_open(&own);
    size_t many;
    const Ids is = places(&own, o, &many);
    V3s at = {0}, up = {0};
    Floats long_ = {0}, thick = {0}, far = {0};
    Ids start = {0}, next = {0}, from = {0}, first = {0};
    SIZED(&own, at, many); SIZED(&own, up, many); SIZED(&own, long_, many); SIZED(&own, thick, many); SIZED(&own, far, many); SIZED(&own, from, many); SIZED(&own, start, many + 1); SIZED(&own, first, many);
    FILL(up, v3(0.f, 0.f, 0.f)); FILL(long_, 0.f); FILL(thick, 0.f); FILL(far, FLT_MAX); FILL(from, UINT32_MAX); FILL(start, 0);
    for (size_t v = 0; v < n; v++) {
        const uint32_t p = AT(is, v);
        AT(at, p) = AT(o->at, v);
        AT(first, p) = (uint32_t)v;
        if (AT(o->length, v) > 2e-4f && dense(o, v) > 1e-3f) { AT(long_, p) = mostf(AT(long_, p), AT(o->length, v)); AT(thick, p) = mostf(AT(thick, p), dense(o, v)); }
    }
    for (size_t t = 0; t < o->tris.n; t++) {
        uint32_t k[3];
        for (int c = 0; c < 3; c++) { k[c] = AT(is, AT(o->tris, t).v[c]); AT(start, k[c] + 1) += 2; }
        const V3 a = AT(at, k[0]), face = cross(sub(AT(at, k[1]), a), sub(AT(at, k[2]), a));
        for (int c = 0; c < 3; c++) AT(up, k[c]) = add(AT(up, k[c]), face);
    }
    for (size_t p = 0; p < many; p++) AT(start, p + 1) += AT(start, p);
    SIZED(&own, next, AT(start, many));
    Ids put = {0};
    SIZED(&own, put, many);
    for (size_t p = 0; p < many; p++) AT(put, p) = AT(start, p);
    for (size_t t = 0; t < o->tris.n; t++) for (int c = 0; c < 3; c++) for (int q = 1; q < 3; q++) AT(next, AT(put, AT(is, AT(o->tris, t).v[c]))++) = AT(is, AT(o->tris, t).v[(c + q) % 3]);
    // It ends at the bare points that have hair beside them.
    Ends ends = {0};
    Ids turn = {0};
    Flags waits = {0};
    SIZED(&own, waits, many);
    FILL(waits, 0);
    for (uint32_t p = 0; p < many; p++) {
        if (AT(long_, p) > 0.f) continue;
        uint32_t beside = UINT32_MAX;                            // the longest hair that is
        for (uint32_t q = AT(start, p); q < AT(start, p + 1); q++) { const uint32_t to = AT(next, q); if (AT(long_, to) > (beside == UINT32_MAX ? 0.f : AT(long_, beside))) beside = to; }
        if (beside == UINT32_MAX) continue;
        AT(far, p) = 0.f;
        AT(from, p) = (uint32_t)ends.n;
        PUSH(&own, ends, ((End){.at = p, .like = AT(first, beside)}));
        PUSH(&own, turn, p);
        AT(waits, p) = 1;
    }
    for (size_t i = 0; i < turn.n; i++) {
        const uint32_t p = AT(turn, i), of = AT(from, p);
        AT(waits, p) = 0;
        for (uint32_t q = AT(start, p); q < AT(start, p + 1); q++) {
            const uint32_t to = AT(next, q);
            const float d = len(sub(AT(at, to), AT(at, AT(ends, of).at)));
            if (!(d < REACH_) || !(d < AT(far, to) - 1e-7f)) continue;
            AT(far, to) = d;
            AT(from, to) = of;
            if (!AT(waits, to)) { AT(waits, to) = 1; PUSH(&own, turn, to); }
        }
    }
    GroomNear near = near_new(NEXT_);
    for (uint32_t p = 0; p < many; p++) if (AT(from, p) != UINT32_MAX && AT(long_, p) > 0.f) {
        End *e = &AT(ends, AT(from, p));
        e->long_ = mostf(e->long_, AT(long_, p)); e->thick = mostf(e->thick, AT(thick, p)); e->deep = mostf(e->deep, AT(far, p));
    }
    for (uint32_t e = 0; e < ends.n; e++) groom_near_put(&own, &near, AT(at, AT(ends, e).at), e);
    Ends all = {0};
    for (size_t e = 0; e < ends.n; e++) {
        enum { FEW = 24 };
        GroomFound few[FEW];
        End x = AT(ends, e);
        const size_t some = groom_near_few(&near, AT(at, x.at), FEW, NULL, NULL, 0, few);
        for (size_t k = 0; k < some && few[k].d < NEXT_; k++) { const End *b = &AT(ends, few[k].i); x.long_ = mostf(x.long_, b->long_); x.thick = mostf(x.thick, b->thick); x.deep = mostf(x.deep, b->deep); }
        // Of a small tuft or a narrow line of hair the midst stays as long as it was said.
        x.over = withinf(leastf(2.2f * x.long_, 0.8f * x.deep), 0.002f, 0.035f);
        PUSH(&own, all, x);
    }
    const float short_ = short_of(long_in(o));
    // What a maker says by point ends in the steps of the skin's triangles: hair that stands out of that is taken back to a smooth line, and none grows where there is to be none.
    Floats smooth_ = {0}, was = {0};
    for (size_t p = 0; p < many; p++) PUSH(&own, smooth_, AT(from, p) == UINT32_MAX ? REACH_ : AT(long_, p) > 0.f ? AT(far, p) : -AT(far, p));
    for (int turn = 0; turn < 12; turn++) {
        was.n = 0;
        for (size_t p = 0; p < many; p++) PUSH(&own, was, AT(smooth_, p));
        for (size_t p = 0; p < many; p++) {
            if (AT(from, p) == UINT32_MAX) continue;
            const uint32_t a = AT(start, p), b = AT(start, p + 1);
            float sum = 0.f;
            for (uint32_t q = a; q < b; q++) sum += AT(was, AT(next, q));
            if (b > a) AT(smooth_, p) = 0.5f * (AT(was, p) + sum / (float)(b - a));
        }
    }
    for (size_t v = 0; v < n; v++) {
        const uint32_t p = AT(is, v);
        if (AT(from, p) == UINT32_MAX) continue;
        const End *e = &AT(all, AT(from, p));
        AT(out->in, v) = AT(long_, p) > 0.f ? mix(AT(far, p), withinf(AT(smooth_, p), 0.f, AT(far, p)), short_) : -AT(far, p);
        AT(out->over, v) = over > 0.f ? over : e->over;
        if (!(AT(long_, p) > 0.f)) AT(out->like, v) = e->like;
    }
    if (over != 0.f && ends.n) {
        SIZED(m, o->fade, n);
        FILL(o->fade, 1.f);
        SIZED(m, o->fine, n);
        for (size_t v = 0; v < n; v++) AT(o->fine, v) = AT(from, AT(is, v)) == UINT32_MAX ? 0.f : short_;
        // What was said for the bare skin, a black or nothing, is not to run into the last of the hair.
        V3s *const ways[] = {&o->root, &o->tip, &o->lie, &o->other};
        for (size_t k = 0; k < sizeof ways / sizeof *ways; k++) if (SPOT(ways, k)->n == n) for (size_t v = 0; v < n; v++) AT(*SPOT(ways, k), v) = AT(*SPOT(ways, k), AT(out->like, v));
        if (!o->density.n) { SIZED(m, o->density, n); FILL(o->density, 1.f); }
        for (size_t v = 0; v < n; v++) {
            const float wide_ = AT(out->over, v), in = AT(out->in, v);
            if (!(in >= 0.f) || !(in < 1.6f * wide_)) continue;
            const End *e = &AT(all, AT(from, AT(is, v)));
            // No line of one width: it goes in here and out there.
            const float uneven = 1.f + mix(0.5f, 0.3f, short_) * noise_smooth(mul(AT(o->at, v), 1.f / mostf(0.8f * wide_, 0.004f)), seed + 71, (Wrap){{0, 0, 0}});
            const float bay = (1.f - short_) * 0.55f * wide_ * withinf(0.25f + noise_smooth(mul(AT(o->at, v), 1.f / mostf(0.45f * wide_, 0.005f)), seed + 72, (Wrap){{0, 0, 0}}), 0.f, 1.f);
            const float deep = ease((in - bay) / (wide_ * withinf(uneven, 0.6f, 1.5f)));
            AT(o->fade, v) = deep;
            AT(o->length, v) = leastf(AT(o->length, v), mostf(e->long_ * mix(mix(0.16f, 0.3f, short_), 1.f, deep), 0.0025f));
            // At the very rim fewer still: short hair asks for most strips, and what the rim takes the coat behind it lacks.
            AT(o->density, v) = leastf(AT(o->density, v), e->thick * (1.f - 0.8f * ease(0.5f + (bay - in) / mostf(0.15f * wide_, 0.002f))) * mix(mix(0.3f, 0.1f, short_), 1.f, deep));
            if (o->lie.n) {
                const V3 way = AT(o->lie, v), ground = unit(AT(up, AT(is, v)));
                const V3 flat = sub(way, mul(ground, 0.75f * (1.f - deep) * mostf(dot(way, ground), 0.f)));
                if (len(way) > 0.05f && len(flat) > 1e-3f) AT(o->lie, v) = unit(flat);
            }
        }
    }
    mem_close(&own);
}
