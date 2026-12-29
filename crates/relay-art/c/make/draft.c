// An asset's form, for a look at it between two changes: what asset.c makes, without all that no form is seen by.
#include "make/in.h"

typedef struct { Why why; RSpan at; } Fault;
typedef struct { Mem *m; const RAssetRecipe *a; const Makers *by; const StuffKit *kit; const Words *mats; const char *name; const Mesh **out; Fault *wrong; const Ids *which; const SolidClose *close; } Drafting;
static uint32_t slot_of(const Words *mats, Text name) { for (size_t i = 0; i < mats->n; i++) if (recipe_is(name, mats->p[i])) return (uint32_t)i; return 0; }
static void slot_for(Mem *m, Words *mats, Text name) { for (size_t i = 0; i < mats->n; i++) if (recipe_is(name, mats->p[i])) return; PUSH(m, *mats, make_word(m, name)); }
/// Without what only counts triangles or gives the paint a mark, which would be a sculpted skin made over once more.
static const Shape *bared(Mem *m, const Shape *s, const Makers *by) {
    if (s->is == SHAPE_FEWER && sculpt_is_fine(s->of, by)) return bared(m, s->of, by);
    if (s->is == SHAPE_SCULPT) {
        for (size_t i = 0; i < s->sculpt->steps.n; i++) if (s->sculpt->steps.p[i].is != STEP_MARK) return s;
        return bared(m, s->of, by);
    }
    if (s->is != SHAPE_MOVED) return s;
    Shape *o = NEW(m, Shape, *s);
    o->of = bared(m, s->of, by);
    return o;
}
/// Round the places its clays are laid through, about as large as they are.
static void clay_box(const RShape *s, const Xf *lies, int deep, Box3 *out) {
    if (s->is != R_SHAPE_SOLID || deep > 12) return;
    const RSolid *o = s->solid;
    if (o->is == SOLID_MOVED) { const Xf on = xf_after(lies, &o->moved.xf); clay_box(&o->moved.of, &on, deep + 1, out); return; }
    if (o->is == SOLID_SCULPT) { clay_box(&o->sculpt->of, lies, deep + 1, out); return; }
    if (o->is == SOLID_FEWER) { clay_box(&o->fewer.of, lies, deep + 1, out); return; }
    if (o->is != SOLID_MODEL || o->model->is != R_OP_CLAY) return;
    const RClay *c = &o->model->clay;
    for (size_t i = 0; i < c->steps.n; i++) {
        const RClayStep *t = &c->steps.p[i];
        if (t->is > CLAY_IS_FLAP) { for (size_t k = 0; k < t->of.n; k++) clay_box(&t->of.p[k], lies, deep + 1, out); continue; }
        // And as far round each as it is thick there.
        float round_ = 0.f;
        for (size_t k = 0; k < t->by.n && t->is != CLAY_IS_FLAP; k++) round_ = mostf(round_, mostf(fabsf((float)t->by.p[k].c[0]), fabsf((float)t->by.p[k].c[1])));
        const float far = round_ * len(sub(xf_point(lies, v3(1.f, 0.f, 0.f)), xf_point(lies, v3(0.f, 0.f, 0.f))));
        for (size_t k = 0; k < t->at.n; k++) { const V3 p = xf_point(lies, v3((float)t->at.p[k].c[0], (float)t->at.p[k].c[1], (float)t->at.p[k].c[2])), r = v3(far, far, far); out->lo = lower(out->lo, sub(p, r)); out->hi = upper(out->hi, add(p, r)); }
    }
}
static void draft_some(void *of, size_t from, size_t to) {
    const Drafting *w = of;
    for (size_t k = from; k < to; k++) {
        const size_t i = AT(*w->which, k);
        const RPart *p = &w->a->parts.p[i];
        const Shape shape = make_shape(w->m, &p->shape, w->kit);
        const SolidClose aim = make_aimed(w->m, &p->shape, &p->xf, w->close);
        Makers by = *w->by;
        by.close = aim.of ? &aim : NULL;
        Mesh one;
        Why why = shape_mesh(w->m, bared(w->m, &shape, &by), &by, &one);
        if (why && aim.of) { by.close = NULL; why = shape_mesh(w->m, bared(w->m, &shape, &by), &by, &one); }
        if (why) { w->wrong[i] = (Fault){make_say(w->m, "%s", why), p->span}; continue; }
        const Placing at = {.xf = p->xf, .grain = p->grain, .uvscale = p->uvscale};
        solid_placed(w->m, &one, &at, w->name, (uint32_t)i, slot_of(w->mats, p->mat), slot_of(w->mats, p->inside.is ? p->inside.v : p->mat));
        w->out[i] = NEW(w->m, Mesh, one);
    }
}
Why make_draft(Mem *m, const RAssetRecipe *a, MakeNeeds *needs, uint32_t look, const SolidClose *close, Mesh *out, Words *mats, RSpan *at) {
    Mem own;
    mem_open(&own);
    // Over all of it, or a head put on a body would be as fine as if it were alone.
    Box3 all_ = {v3(1e30f, 1e30f, 1e30f), v3(-1e30f, -1e30f, -1e30f)};
    for (size_t i = 0; i < a->parts.n; i++) clay_box(&a->parts.p[i].shape, &a->parts.p[i].xf, 0, &all_);
    const V3 d = sub(all_.hi, all_.lo);
    needs->by.look = d.c[0] >= 0.f && mostf(d.c[0], mostf(d.c[1], d.c[2])) > 0.f ? mostf(d.c[0], mostf(d.c[1], d.c[2])) / (float)look : -1.f / (float)look;
    const size_t n = a->parts.n;
    Ids fine = {0}, plain = {0};
    size_t cap[2] = {0, 0};
    const Mesh **made = mem_grow(&own, NULL, &cap[0], n + 1, sizeof *made);
    Drafting w = {.m = &own, .a = a, .by = &needs->by, .kit = &needs->kit, .mats = mats, .name = make_word(&own, a->name), .out = made, .close = close, .wrong = mem_grow(&own, NULL, &cap[1], n + 1, sizeof *w.wrong)};
    *mats = (Words){0};
    for (size_t i = 0; i < n; i++) {
        const RPart *p = &a->parts.p[i];
        const Shape shape = make_shape(&own, &p->shape, &needs->kit);
        made[i] = NULL;
        w.wrong[i] = (Fault){0};
        slot_for(m, mats, p->mat);
        if (p->inside.is) slot_for(m, mats, p->inside.v);
        if (sculpt_is_fine(&shape, &needs->by)) PUSH(&own, fine, (uint32_t)i); else PUSH(&own, plain, (uint32_t)i);
    }
    // As when they are made whole: a sculpted one is worked on by all threads, the others side by side.
    w.which = &fine;
    if (fine.n < 2 * (size_t)needs->by.threads) draft_some(&w, 0, fine.n); else share(fine.n, 1, needs->by.threads, draft_some, &w);
    w.which = &plain;
    if (plain.n < 2) draft_some(&w, 0, plain.n); else share(plain.n, 1, needs->by.threads, draft_some, &w);
    needs->by.look = 0.f;
    Why why = NULL;
    for (size_t i = 0; i < n && !why; i++) if (w.wrong[i].why) { why = make_say(m, "%s", w.wrong[i].why); *at = w.wrong[i].at; }
    if (!why) {
        const Mesh all = solid_joined(&own, made, n);
        *out = finish_form(m, &all, a->done ? a->done->sharp : 50., needs->by.threads);
    }
    mem_close(&own);
    return why;
}
