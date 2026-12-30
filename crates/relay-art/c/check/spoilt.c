#include "check/spoilt.h"

ProbeFind *check_told(CheckSpoilt *w, const char *check, const char *message, const char *fix, ProbeSpots at, const char *unit) {
    PUSH(w->m, *w->out, ((ProbeFind){check, false, message, fix, at, unit, false, {{0}, {0}, w->s->big * 0.08f}}));
    return &AT(*w->out, w->out->n - 1);
}
void check_face(const CheckSpoilt *w, ProbeMarks *to, uint32_t tri) {
    if (!w->f->marked) return;
    Tri3 o;
    for (size_t k = 0; k < 3; k++) o.p[k] = AT(w->s->mesh.at, AT(w->s->mesh.corners, (size_t)tri * 3 + k));
    PUSH(w->m, to->faces, o);
}
static void let_go(CheckHolds *h) { for (size_t i = 0; i < h->n; i++) mem_close(&SPOT(h->of, i).mem); h->n = h->px = 0; }
const Picture *check_picture(const CheckSpoilt *w, uint32_t image) {
    enum { MOST = 12000000 };
    CheckHolds *h = w->holds;
    const char *why;
    if (image >= w->f->images.n || !w->f->images.p[image].p) return NULL;
    for (size_t i = 0; i < h->n; i++) if (SPOT(h->of, i).image == image) return SPOT(h->of, i).is ? &SPOT(h->of, i).p : NULL;
    if (h->n == CHECK_HOLDS || h->px > MOST) let_go(h);
    CheckHeld *o = &SPOT(h->of, h->n);
    h->n++;
    *o = (CheckHeld){.image = image};
    mem_open(&o->mem);
    o->is = look_picture(&o->mem, w->f->images.p[image].p, w->f->images.p[image].n, &o->p, &why) && o->p.px && o->p.wide && o->p.high;
    if (o->is) h->px += o->p.wide * o->p.high;
    return o->is ? &o->p : NULL;
}
void check_spoilt(Mem *m, const ProbeFile *f, const ProbeForm *s, unsigned threads, ProbeFinds *out) {
    CheckHolds holds = {.n = 0};
    CheckSpoilt w = {.m = m, .f = f, .s = s, .threads = threads, .out = out, .holds = &holds};
    const size_t n = faces_of(&s->mesh);
    if (!n) return;
    SIZED(m, w.way, n);
    SIZED(m, w.home, n);
    for (size_t t = 0; t < n; t++) { w.way.p[t] = unit(face_way(&s->mesh, t)); w.home.p[t] = AT(f->part, AT(s->tri, t)); }
    check_twins(&w);
    check_points(&w);
    check_planes(&w);
    check_stance(&w);
    check_doors(&w);
    check_words(&w);
    check_buried(&w);
    const size_t before = out->n;
    check_stuffs(&w);
    let_go(&holds);
    // Many stuffs with the same fault are one line: the first, and how many more.
    size_t kept = before;
    for (size_t i = before; i < out->n; i++) {
        const ProbeFind x = out->p[i];
        size_t more = 0;
        bool told = false;
        for (size_t k = before; k < kept; k++) told = told || !strcmp(out->p[k].check, x.check);
        if (told) continue;
        for (size_t k = i + 1; k < out->n; k++) more += !strcmp(out->p[k].check, x.check);
        out->p[kept] = x;
        if (more) out->p[kept].message = jot_fmt(m, "%s; and so with %zu more material%s", x.message, more, more == 1 ? "" : "s");
        kept++;
    }
    out->n = kept;
}
