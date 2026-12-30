// Clay as a recipe has it, for c/clay: bodies that go into it are made here, one more clay among them step by step.
#include "make/in.h"
#include "clay/clay.h"
#include "rough/rough.h"

static V3 of3(D3 p) { return v3((float)p.c[0], (float)p.c[1], (float)p.c[2]); }
static ClaySpan span(const RD2Opt *o) { return o->is ? (ClaySpan){(float)o->v.c[0], (float)o->v.c[1]} : (ClaySpan){0.f, 0.f}; }
/// The clay a shape is, and how it lies; none where it was turned and has what goes by the world's own ways.
static const RClay *plain_clay(const RShape *s, Xf *lies) {
    *lies = xf_none();
    bool moved = false;
    while (s->is == R_SHAPE_SOLID && s->solid->is == SOLID_MOVED) { *lies = xf_after(lies, &s->solid->moved.xf); s = &s->solid->moved.of; moved = true; }
    if (s->is != R_SHAPE_SOLID || s->solid->is != SOLID_MODEL || s->solid->model->is != R_OP_CLAY) return NULL;
    const RClay *c = &s->solid->model->clay;
    if (!moved) return c;
    // Turned, mirrored or moved it is the same clay; made larger it is another.
    for (int a = 0; a < 3; a++) for (int b = a; b < 3; b++) { double d = 0.; for (int k = 0; k < 3; k++) d += lies->m[k][a] * lies->m[k][b]; if (fabs(d - (a == b ? 1. : 0.)) > 1e-6) return NULL; }
    for (size_t i = 0; i < c->steps.n; i++) if (c->steps.p[i].where.n || c->steps.p[i].within.n) return NULL;
    return c;
}
/// The form a shape is, and how it lies; none where it was made larger or smaller, whose joins would not grow with it.
static const RForm *plain_form(const RShape *s, Xf *lies) {
    *lies = xf_none();
    while (s->is == R_SHAPE_SOLID && s->solid->is == SOLID_MOVED) { *lies = xf_after(lies, &s->solid->moved.xf); s = &s->solid->moved.of; }
    if (s->is != R_SHAPE_SOLID || s->solid->is != SOLID_MODEL || s->solid->model->is != OP_FORM) return NULL;
    for (int a = 0; a < 3; a++) for (int b = a; b < 3; b++) { double d = 0.; for (int k = 0; k < 3; k++) d += lies->m[k][a] * lies->m[k][b]; if (fabs(d - (a == b ? 1. : 0.)) > 1e-6) return NULL; }
    return &s->solid->model->form;
}
static V3 turned3(const Xf *x, V3 v) { return sub(xf_point(x, v), xf_point(x, v3(0.f, 0.f, 0.f))); }
/// A step as it is once its clay lies so.
static void lain(const Xf *x, ClayStep *s) {
    bool ways = s->is == CLAY_STROKES || s->is == CLAY_LOCKS;
    for (size_t i = 0; i < s->at.n; i++) s->at.p[i] = xf_point(x, s->at.p[i]);
    if (s->is != CLAY_PULL && s->is != CLAY_SOFTEN) for (size_t i = 0; i < s->more.n; i++) s->more.p[i] = xf_point(x, s->more.p[i]);
    if (ways || s->is == CLAY_PULL) for (size_t i = 0; i < s->by.n; i++) s->by.p[i] = ways ? turned3(x, s->by.p[i]) : xf_point(x, s->by.p[i]);
    if (s->is == CLAY_LIMB && xf_size(x) < 0.) for (size_t i = 0; i < s->by.n; i++) s->by.p[i].c[2] = -s->by.p[i].c[2];
    for (int k = 0; k < 3; k++) s->ways[k] = turned3(x, s->ways[k]);
    if (s->near) s->eye = xf_point(x, s->eye);
}
/// A form's steps, as it lies; `in`: set into what is there, 2 onto its skin.
static Why formed(Mem *m, const RForm *f, unsigned threads, const Xf *lies, int in, ClaySteps *out) {
    static const ClayIs IS[] = {[ROUGH_BALL] = CLAY_BALL, [ROUGH_LIMB] = CLAY_LIMB, [ROUGH_FLAP] = CLAY_FLAP, [ROUGH_LINE] = CLAY_LINE, [ROUGH_BODY] = CLAY_BODY};
    RoughAsk ask = {.kind = make_word(m, f->kind), .part = make_word(m, f->part), .pose = make_word(m, f->pose), .like = make_word(m, f->like), .height = (float)f->height, .jaw = (float)f->jaw, .seed = f->seed, .reach = (float)f->reach, .free = f->free_,
        .up = of3(f->up), .size = in == 2 ? 1.f : (float)f->size, .laid = in == 2};
    for (size_t i = 0; i < f->pts.n; i++) PUSH(m, ask.pts, of3(f->pts.p[i]));
    for (size_t i = 0; i < f->sets.n; i++) PUSH(m, ask.sets, ((RoughSet){make_word(m, f->sets.p[i].a), (float)f->sets.p[i].b}));
    for (size_t i = 0; i < f->turns.n; i++) PUSH(m, ask.turns, ((RoughTurn){make_word(m, f->turns.p[i].a), of3(f->turns.p[i].b)}));
    for (size_t i = 0; i < f->from.n && i < f->to.n; i++) PUSH(m, ask.pulls, ((RoughPull){of3(f->from.p[i]), of3(f->to.p[i])}));
    RoughSteps steps = {0};
    const char *why = NULL;
    if (!rough_steps(m, &ask, threads, &steps, &why)) return why;
    for (size_t i = 0; i < steps.n; i++) {
        const RoughStep *s = &steps.p[i];
        if (in && s->alone) continue;
        ClayStep o = {.is = IS[s->is], .how = s->keep ? CLAY_KEEP : s->cut ? CLAY_CUT : CLAY_JOIN, .join = s->join, .at = s->at, .by = s->by, .more = s->more, .thick = s->thick, .taper = 0.5f, .body = s->body, .mark = s->mark, .fine = s->fine};
        o.wide = (ClaySpan){s->wide, s->wide}, o.high = (ClaySpan){s->high, s->high};
        for (int k = 0; k < 3; k++) o.ways[k] = s->ways[k];
        if (lies) {
            lain(lies, &o);
            if (o.body) { Mesh *body = NEW(m, Mesh, mesh_copy(m, o.body)); mesh_move(m, body, lies); o.body = body; }
        }
        PUSH(m, *out, o);
    }
    return NULL;
}
static Why laid(MakeNeeds *n, Mem *m, const RClay *c, const Makers *by, const Xf *lies, int deep, ClaySteps *out) {
    static const ClayIs IS[] = {[CLAY_IS_BALL] = CLAY_BALL, [CLAY_IS_LIMB] = CLAY_LIMB, [CLAY_IS_FLAP] = CLAY_FLAP, [CLAY_IS_MELD] = CLAY_BODY, [CLAY_IS_DRAW] = CLAY_LINE, [CLAY_IS_STROKES] = CLAY_STROKES,
        [CLAY_IS_TUFTS] = CLAY_LOCKS, [CLAY_IS_SOFTEN] = CLAY_SOFTEN, [CLAY_IS_PULL] = CLAY_PULL, [CLAY_IS_SWELL] = CLAY_SWELL, [CLAY_IS_SET] = CLAY_LAY};
    for (size_t i = 0; i < c->steps.n; i++) {
        const RClayStep *s = &c->steps.p[i];
        ClayStep o = {.is = IS[s->is], .how = s->how == 1 ? CLAY_CUT : s->how == 2 ? CLAY_KEEP : CLAY_JOIN, .join = s->join.is ? (float)s->join.v : -1.f, .cast = s->cast, .thick = (float)s->thick, .reach = (float)s->reach,
            .n = s->n, .seed = s->seed, .strands = s->strands, .deep = (float)s->deep, .patchy = (float)s->patchy, .spread = (float)s->spread, .lift = (float)s->lift, .curl = (float)s->curl, .taper = (float)s->taper};
        o.wide = span(&s->wide); o.high = span(&s->high); o.length = span(&s->long_);
        for (size_t k = 0; k < 3; k++) o.ways[k] = k < s->ways.n ? of3(s->ways.p[k]) : v3(k == 0 ? 1.f : 0.f, k == 1 ? 1.f : 0.f, k == 2 ? 1.f : 0.f);
        if (s->ways.n == 4) { o.near = true; o.eye = of3(s->ways.p[3]); }
        for (size_t k = 0; k < s->at.n; k++) PUSH(m, o.at, of3(s->at.p[k]));
        for (size_t k = 0; k < s->by.n; k++) PUSH(m, o.by, of3(s->by.p[k]));
        for (size_t k = 0; k < s->more.n; k++) PUSH(m, o.more, of3(s->more.p[k]));
        if (s->within.n == 2) { o.boxed = true; o.within = (Box3){of3(s->within.p[0]), of3(s->within.p[1])}; }
        if (s->mark.n) o.mark = make_word(m, s->mark);
        const char **spare = NULL;
        size_t room = 0;
        for (size_t k = 0; k < s->spare.n; k++) { spare = mem_grow(m, spare, &room, k + 1, sizeof *spare); spare[k] = make_word(m, s->spare.p[k]); }
        o.spare = spare; o.spares = (uint32_t)s->spare.n;
        if (s->where.n) { Field f = stuff_field(m, &s->where.p[0], &n->tool->kit); o.where = NEW(m, Field, f); }
        if (lies) lain(lies, &o);
        if (s->is == CLAY_IS_SET) {
            Xf on;
            const RForm *form = s->of.n ? plain_form(&s->of.p[0], &on) : NULL;
            if (!form || !s->at.n) return "set() takes a part of a form";
            if (lies) on = xf_after(lies, &on);
            const char *kind = make_word(m, form->kind), *part = make_word(m, form->part);
            const bool skin = rough_on_skin(part);
            const size_t was = out->n;
            if (!skin) PUSH(m, *out, (ClayStep){.is = CLAY_OPEN});
            if (skin) {
                const V3 up = strcmp(part, "ear") ? v3(0.f, 0.f, 1.f) : v3(0.f, -1.f, 0.f);
                o.n = 0, o.strands = s->n, o.seed = !strcmp(part, "ear"), o.reach = rough_wide(kind, part), o.spread = o.seed ? 0.12f : 0.40f, o.join = 0.f;
                PUSH(m, o.by, up);
                PUSH(m, *out, o);
            }
            Why bad = formed(m, form, by->threads, skin ? NULL : &on, skin ? 2 : 1, out);
            if (bad) return bad;
            if (skin) out->p[was].n = (uint32_t)(out->n - was - 1);
            else if (s->at.n > 1) PUSH(m, *out, ((ClayStep){.is = CLAY_CLOSE, .spread = 1.f, .join = rough_melts(part) * len(sub(of3(s->at.p[s->at.n - 1]), of3(s->at.p[0])))}));
            else PUSH(m, *out, (ClayStep){.is = CLAY_CLOSE});
            continue;
        }
        if (s->is != CLAY_IS_MELD) { PUSH(m, *out, o); continue; }
        for (size_t k = 0; k < s->of.n; k++) {
            Xf on;
            const RClay *in = plain_clay(&s->of.p[k], &on);
            if (lies) on = xf_after(lies, &on);
            if (in && deep < 4) {
                PUSH(m, *out, (ClayStep){.is = CLAY_OPEN});
                Why bad = laid(n, m, in, by, &on, deep + 1, out);
                if (bad) return bad;
                ClayStep end = o;
                end.is = CLAY_CLOSE;
                PUSH(m, *out, end);
                continue;
            }
            const RForm *form = plain_form(&s->of.p[k], &on);
            if (form) {
                if (lies) on = xf_after(lies, &on);
                PUSH(m, *out, (ClayStep){.is = CLAY_OPEN});
                Why bad = formed(m, form, by->threads, &on, 0, out);
                if (bad) return bad;
                ClayStep end = o;
                end.is = CLAY_CLOSE;
                PUSH(m, *out, end);
                continue;
            }
            Shape shape = make_shape(m, &s->of.p[k], &n->tool->kit);
            Mesh *body = NEW(m, Mesh, (Mesh){0});
            Makers mine = *by;
            mine.close = NULL;
            Why bad = shape_mesh(m, &shape, &mine, body);
            if (bad) return bad;
            if (lies) { *body = mesh_copy(m, body); mesh_move(m, body, lies); }
            o.body = body;
            // What a close look sees of it, finer; nothing where that is nothing.
            const SolidClose aim = make_aimed(m, &s->of.p[k], lies, by->close);
            Mesh *part = NEW(m, Mesh, (Mesh){0});
            mine.close = &aim;
            o.part = NULL;
            if (aim.of && !shape_mesh(m, &shape, &mine, part)) {
                if (lies) { *part = mesh_copy(m, part); mesh_move(m, part, lies); }
                o.part = part;
            }
            PUSH(m, *out, o);
        }
    }
    return NULL;
}
SolidClose make_aimed(Mem *m, const RShape *s, const Xf *lies, const SolidClose *by) {
    Xf on = lies ? *lies : xf_none();
    if (!by) return (SolidClose){0};
    for (; s->is == R_SHAPE_SOLID; ) {
        const RSolid *o = s->solid;
        if (o->is == SOLID_MOVED) { on = xf_after(&on, &o->moved.xf); s = &o->moved.of; }
        else if (o->is == SOLID_FEWER) s = &o->fewer.of;
        else if (o->is == SOLID_SCULPT) {
            // Marks alone leave the form as it is (draft.c, bared).
            for (size_t i = 0; i < o->sculpt->steps.n; i++) if (o->sculpt->steps.p[i].is != R_STEP_MARK) return (SolidClose){0};
            s = &o->sculpt->of;
        } else break;
    }
    if (s->is != R_SHAPE_SOLID || s->solid->is != SOLID_MODEL || s->solid->model->is != R_OP_CLAY) return (SolidClose){0};
    SolidClose out = {.of = &s->solid->model->clay, .n = by->n, .fine = by->fine};
    struct { SolidFrame *p; size_t n, cap; } all = {0};
    SIZED(m, all, by->n);
    for (size_t i = 0; i < by->n; i++) for (int k = 0; k < 4; k++) {
        const V3 n = by->p[i].n[k];
        V3 to = v3(0.f, 0.f, 0.f);
        float d = by->p[i].d[k];
        for (int r = 0; r < 3; r++) { for (int c = 0; c < 3; c++) to.c[c] += n.c[r] * (float)on.m[r][c]; d -= n.c[r] * (float)on.m[r][3]; }
        const float size = len(to);
        if (!(size > 1e-6f)) return (SolidClose){0};
        // A little wider than what it goes into, whose joins feel it there.
        all.p[i].n[k] = mul(to, 1.f / size);
        all.p[i].d[k] = (d - 24.f * by->fine) / size;
        out.fine = by->fine / size;
    }
    out.p = all.p;
    return out;
}
Why make_clay(MakeNeeds *n, Mem *m, const RClay *c, const Makers *by, Mesh *out) {
    Clay clay = {.fine = (float)c->fine};
    Makers mine = *by;
    if (by->close && by->close->of != c) mine.close = NULL;
    Why bad = laid(n, m, c, &mine, NULL, 0, &clay.steps);
    return bad ? bad : clay_made(m, &clay, &mine, out);
}
Why make_form(MakeNeeds *n, Mem *m, const RForm *f, const Makers *by, Mesh *out) {
    (void)n;
    // The bones of a figure (call/bones.c) are many and small and thinned at once: a million triangles for each would show nowhere.
    Clay clay = {.fine = recipe_is(f->like, "bare") ? recipe_is(f->kind, "skull") ? 0.0020f : 0.0014f : 0.f};
    Why bad = formed(m, f, by->threads, NULL, 0, &clay.steps);
    Makers mine = *by;
    mine.close = NULL;
    return bad ? bad : clay_made(m, &clay, &mine, out);
}
