// Clay as a recipe has it, for c/clay: bodies that go into it are made here, one more clay among them step by step.
#include "make/in.h"
#include "clay/clay.h"

static V3 of3(D3 p) { return v3((float)p.c[0], (float)p.c[1], (float)p.c[2]); }
static ClaySpan span(const RD2Opt *o) { return o->is ? (ClaySpan){(float)o->v.c[0], (float)o->v.c[1]} : (ClaySpan){0.f, 0.f}; }
static const RClay *plain_clay(const RShape *s) { return s->is == R_SHAPE_SOLID && s->solid->is == SOLID_MODEL && s->solid->model->is == R_OP_CLAY ? &s->solid->model->clay : NULL; }
static Why laid(MakeNeeds *n, Mem *m, const RClay *c, const Makers *by, int deep, ClaySteps *out) {
    static const ClayIs IS[] = {[CLAY_IS_BALL] = CLAY_BALL, [CLAY_IS_LIMB] = CLAY_LIMB, [CLAY_IS_FLAP] = CLAY_FLAP, [CLAY_IS_MELD] = CLAY_BODY, [CLAY_IS_DRAW] = CLAY_LINE, [CLAY_IS_STROKES] = CLAY_STROKES,
        [CLAY_IS_TUFTS] = CLAY_LOCKS, [CLAY_IS_SOFTEN] = CLAY_SOFTEN, [CLAY_IS_PULL] = CLAY_PULL};
    for (size_t i = 0; i < c->steps.n; i++) {
        const RClayStep *s = &c->steps.p[i];
        ClayStep o = {.is = IS[s->is], .how = s->how == 1 ? CLAY_CUT : s->how == 2 ? CLAY_KEEP : CLAY_JOIN, .join = s->join.is ? (float)s->join.v : -1.f, .cast = s->cast, .thick = (float)s->thick, .reach = (float)s->reach,
            .n = s->n, .seed = s->seed, .strands = s->strands, .deep = (float)s->deep, .patchy = (float)s->patchy, .spread = (float)s->spread, .lift = (float)s->lift, .curl = (float)s->curl, .taper = (float)s->taper};
        o.wide = span(&s->wide); o.high = span(&s->high); o.length = span(&s->long_);
        for (size_t k = 0; k < 3; k++) o.ways[k] = k < s->ways.n ? of3(s->ways.p[k]) : v3(k == 0 ? 1.f : 0.f, k == 1 ? 1.f : 0.f, k == 2 ? 1.f : 0.f);
        for (size_t k = 0; k < s->at.n; k++) PUSH(m, o.at, of3(s->at.p[k]));
        for (size_t k = 0; k < s->by.n; k++) PUSH(m, o.by, of3(s->by.p[k]));
        for (size_t k = 0; k < s->more.n; k++) PUSH(m, o.more, of3(s->more.p[k]));
        if (s->within.n == 2) { o.boxed = true; o.within = (Box3){of3(s->within.p[0]), of3(s->within.p[1])}; }
        if (s->mark.n) o.mark = make_word(m, s->mark);
        if (s->where.n) { Field f = stuff_field(m, &s->where.p[0], &n->tool->kit); o.where = NEW(m, Field, f); }
        if (s->is != CLAY_IS_MELD) { PUSH(m, *out, o); continue; }
        for (size_t k = 0; k < s->of.n; k++) {
            const RClay *in = plain_clay(&s->of.p[k]);
            if (in && deep < 4) {
                PUSH(m, *out, (ClayStep){.is = CLAY_OPEN});
                Why bad = laid(n, m, in, by, deep + 1, out);
                if (bad) return bad;
                ClayStep end = o;
                end.is = CLAY_CLOSE;
                PUSH(m, *out, end);
                continue;
            }
            Shape shape = make_shape(m, &s->of.p[k], &n->tool->kit);
            Mesh *body = NEW(m, Mesh, (Mesh){0});
            Why bad = shape_mesh(m, &shape, by, body);
            if (bad) return bad;
            o.body = body;
            PUSH(m, *out, o);
        }
    }
    return NULL;
}
Why make_clay(MakeNeeds *n, Mem *m, const RClay *c, const Makers *by, Mesh *out) {
    Clay clay = {.fine = (float)c->fine};
    Why bad = laid(n, m, c, by, 0, &clay.steps);
    return bad ? bad : clay_made(m, &clay, by, out);
}
