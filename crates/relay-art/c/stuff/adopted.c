// A model's own look (c/adopt) laid on what a recipe made of it: where in its file each place painted was is told by the marks its points have.
#include "stuff/asks.h"
#include "stuff/adopted.h"
#include "paint/bake.h"

/// What is known of a place in the file, and how the way from there to the body turns what leans.
typedef struct { AdoptSpot at; float foot; V3 raw[2], now[2]; } Stood;
/// Fills `out` for this lot; NULL when nothing here is of that file.
static const Stood *stood(const Mesh *body, const AdoptFile *f, const char *path, Batch *b, const Scene *s) {
    bool fresh;
    Stood *o = batch_kept(b, f, sizeof *o, &fresh);
    if (!fresh) return o;
    const AdoptMarks names = adopt_marks(path);
    Floats marks[4] = {{0}};
    for (int k = 0; k < 4; k++) for (size_t i = 0; i < s->marks.n; i++) if (!strcmp(s->marks.p[i].name, names.is[k])) marks[k] = s->marks.p[i].v;
    const bool any = body && b->of.n >= b->p.n && marks[0].n && marks[1].n && marks[2].n && marks[3].n;
    const Box3 box = adopt_box(f);
    const V3 wide_ = sub(box.hi, box.lo);
    for (size_t i = 0; i < b->p.n; i++) {
        o[i] = (Stood){0};
        if (!any) continue;
        const Round *r = &AT(b->of, i);
        float own = 0.f, is[3];
        V3 at[3], now[3], mid = v3(0.f, 0.f, 0.f);
        bool whole_ = true;
        for (int k = 0; k < 3; k++) {
            const uint32_t v = r->v[k];
            is[k] = AT(marks[0], v);
            now[k] = AT(body->at, v);
            for (int c = 0; c < 3; c++) at[k].c[c] = is[k] > 1e-3f ? AT(marks[c + 1], v) / is[k] * wide_.c[c] : 0.f;
            whole_ &= is[k] > .5f;
            own += r->w[k] * is[k];
            mid = add(mid, mul(at[k], r->w[k] * is[k]));
        }
        if (!(own > .02f)) continue;
        mid = mul(mid, 1.f / own);
        // A face joined on begins at points of the file's own skin: only what has it all round is.
        own = withinf((own - .96f) / .04f, 0.f, 1.f);
        const V3 e = sub(at[1], at[0]), g = sub(at[2], at[0]), out = cross(e, g), p = sub(now[1], now[0]), q = sub(now[2], now[0]);
        const float was = len(out), is_ = len(cross(p, q));
        for (int c = 0; c < 3; c++) mid.c[c] /= mostf(wide_.c[c], 1e-12f);
        adopt_spot(f, mid, own, whole_ && was > 0.f ? unit(out) : v3(0.f, 0.f, 0.f), &o[i].at);
        // Slivers say nothing sound of how it was turned.
        const float long_ = mostf(dot(e, e), mostf(dot(g, g), dot(sub(g, e), sub(g, e)))), far = mostf(dot(p, p), mostf(dot(q, q), dot(sub(q, p), sub(q, p))));
        const bool sound = whole_ && was > long_ * .02f && is_ > far * .02f;
        const float by = sound ? sqrtf(is_ / was) : 1.f;
        o[i].foot = b->px / mostf(by, 1e-9f);
        if (!sound) continue;
        // A way along the face in the file is so much of its two edges: raw[k] finds how much, now[k] is the edge as it is now, over how much it grew.
        const V3 n = mul(out, 1.f / was);
        o[i].raw[0] = mul(cross(g, n), 1.f / was);
        o[i].raw[1] = mul(cross(n, e), 1.f / was);
        o[i].now[0] = mul(p, 1.f / by);
        o[i].now[1] = mul(q, 1.f / by);
    }
    return o;
}
bool adopted_same(const RAdoptLaid *a, const RAdoptLaid *b) {
    bool o = a->dir.is == b->dir.is && !memcmp(&a->size, &b->size, sizeof a->size) && !memcmp(&a->deep, &b->deep, sizeof a->deep);
    for (int k = 0; k < 3; k++) o &= !memcmp(&a->at.c[k], &b->at.c[k], sizeof(double)) && !memcmp(&a->up.c[k], &b->up.c[k], sizeof(double)) && (!a->dir.is || !memcmp(&a->dir.v.c[k], &b->dir.v.c[k], sizeof(double)));
    return o;
}
/// A picture of one's own: what of it lies over each place, by where it was put.
static const Stood *carded(const AdoptFile *f, const RAdoptLaid *laid, const AdoptCards *cards, Batch *b) {
    const AdoptCard *c = NULL;
    for (size_t i = 0; cards && i < cards->n && !c; i++) if (adopted_same(&cards->p[i].of, laid)) c = &cards->p[i];
    bool fresh;
    Stood *o = batch_kept(b, c ? (const void *)c : f, sizeof *o, &fresh);
    if (!fresh) return o;
    const V3 size = sub(adopt_box(f).hi, adopt_box(f).lo);
    const float w = (float)laid->size.c[0], h = laid->size.c[1] > 0. ? (float)laid->size.c[1] : w * size.c[2] / mostf(size.c[0], 1e-6f), deep = (float)laid->deep;
    // The picture's metres in one of ours, were it not drawn out.
    const float by = sqrtf(size.c[0] * size.c[2] / mostf(w * h, 1e-12f));
    for (size_t i = 0; i < b->p.n; i++) {
        o[i] = (Stood){0};
        if (!c) continue;
        const V3 d = sub(b->p.p[i], c->at);
        const float u = dot(d, c->ways[0]) / w + .5f, v = dot(d, c->ways[1]) / h + .5f;
        if (!(u >= 0.f && u <= 1.f && v >= 0.f && v <= 1.f) || fabsf(dot(d, c->ways[2])) > deep || dot(AT(b->n, i), c->ways[2]) < .1f) continue;
        adopt_spot(f, v3(withinf(u, 1e-3f, .999f), 0.f, withinf(v, 1e-3f, .999f)), 1.f, v3(0.f, 0.f, 0.f), &o[i].at);
        o[i].foot = b->px * by;
    }
    return o;
}
static const AdoptFile *of_kit(const AdoptedAsk *a) { Why why; return a->kit && a->kit->adopts ? adopt_find(a->kit->adopts, a->path, &why) : NULL; }
static float near_to(V3 c, const D3 *to, float by) {
    float far = 0.f;
    // As an eye has it: by what a screen is told.
    for (int k = 0; k < 3; k++) { const float d = paint_seen(c.c[k]) - paint_seen((float)to->c[k]); far += d * d; }
    const float t = withinf(1.f - sqrtf(far) / by, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
static const D3 NEW_ = {{0., 0., 0.}};
void adopted_run(const Mesh *body, const AdoptedAsk *a, Batch *b, const Scene *s, const AdoptCards *cards, Floats out) {
    const AdoptFile *f = of_kit(a);
    FILL(out, a->is == ADOPT_IS_ROUGH ? .6f : 0.f);
    if (!f) return;
    const Stood *at = a->laid.is ? carded(f, &a->laid.v, cards, b) : stood(body, f, a->path, b, s);
    const AdoptLook look = adopt_look(f);
    if (a->is >= ADOPT_IS_X && a->is <= ADOPT_IS_Z && !look.bumped) return;
    for (size_t i = 0; i < out.n; i++) {
        const Stood *t = &at[i];
        switch (a->is) {
            case ADOPT_IS_ROUGH: out.p[i] = adopt_orm(f, &t->at, t->foot).c[0]; break;
            case ADOPT_IS_METAL: out.p[i] = adopt_orm(f, &t->at, t->foot).c[1]; break;
            case ADOPT_IS_OWN: out.p[i] = a->laid.is ? adopt_there(f, &t->at, t->foot) : t->at.is; break;
            case ADOPT_IS_LIGHT: if (t->at.is > 0.f) { const V3 c = adopt_color(f, &t->at, t->foot, 0.f); out.p[i] = paint_seen(.2126f * c.c[0] + .7152f * c.c[1] + .0722f * c.c[2]) * (a->laid.is ? adopt_there(f, &t->at, t->foot) : t->at.is); } break;
            case ADOPT_IS_NEAR: out.p[i] = t->at.is > 0.f ? near_to(adopt_color(f, &t->at, t->foot, 1.f), a->to.is ? &a->to.v : &NEW_, a->by) * t->at.is : 0.f; break;
            default: {
                if (!(t->at.is > 0.f)) break;
                const V3 l = adopt_lean(f, &t->at, t->foot), w = add(mul(t->now[0], dot(l, t->raw[0])), mul(t->now[1], dot(l, t->raw[1])));
                const int k = (int)a->is - (int)ADOPT_IS_X;
                const uint32_t part = b->part.n ? b->part.p[i] : UINT32_MAX;
                out.p[i] = part < s->frames.n ? dot(w, s->frames.p[part].axes[k]) : w.c[k];
            }
        }
    }
}
void adopted_color(const Mesh *body, const AdoptedAsk *a, Batch *b, const Scene *s, const AdoptCards *cards, V3s out) {
    const AdoptFile *f = of_kit(a);
    FILL(out, a->glow ? v3(0.f, 0.f, 0.f) : v3(.5f, .5f, .5f));
    if (!f) return;
    if (a->flat > 0.f && !a->laid.is) adopt_lit(f, 1);
    const Stood *at = a->laid.is ? carded(f, &a->laid.v, cards, b) : stood(body, f, a->path, b, s);
    for (size_t i = 0; i < out.n; i++) {
        const Stood *t = &at[i];
        if (a->glow) { out.p[i] = adopt_glow(f, &t->at, t->foot); continue; }
        V3 c = adopt_color(f, &t->at, t->foot, a->flat);
        for (size_t k = 0; k < a->swap.n; k++) {
            const RAdoptSwap *w = &a->swap.p[k];
            const float much = near_to(c, &w->a, a->by);
            if (!(much > 0.f)) continue;
            // As much lighter or darker than the one as it was than the other.
            const V3 from = v3((float)w->a.c[0], (float)w->a.c[1], (float)w->a.c[2]), to = v3((float)w->b.c[0], (float)w->b.c[1], (float)w->b.c[2]);
            const V3 l = v3(.2126f, .7152f, .0722f);
            const float by = withinf((dot(c, l) + .02f) / (dot(from, l) + .02f), .25f, 4.f);
            for (int j = 0; j < 3; j++) c.c[j] += (withinf(to.c[j] * by, 0.f, 1.f) - c.c[j]) * much;
            break;
        }
        out.p[i] = c;
    }
}
void adopted_ready(const AdoptedAsk *a, unsigned threads) { const AdoptFile *f = of_kit(a); if (f && !a->laid.is && a->flat > 0.f && !a->glow) adopt_lit(f, threads); }
