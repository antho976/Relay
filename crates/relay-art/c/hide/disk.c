// What was found of marks on a skin, as bytes, for the next time this program starts: another colour or another clip asks for the very same.
#include "hide/hide.h"
#include "paint/walk.h"

static void walk_marks(Io *o, HideMarks *h) {
    uint32_t bits = (uint32_t)h->bits.n, dots = (uint32_t)h->dots.n;
    ONE_IO(o, h->key); LIST_IO(o, h->bits); LIST_IO(o, h->dots); ONE_IO(o, h->side); LIST_IO(o, h->boxes); LIST_IO(o, h->held); LIST_IO(o, h->skin); ONE_IO(o, h->s);
    if (o->to || !o->ok) return;
    bits = (uint32_t)h->bits.n, dots = (uint32_t)h->dots.n;
    if (!(h->side > 0.f)) o->ok = false;
    for (size_t i = 0; o->ok && i < h->boxes.n; i++) if (h->boxes.p[i].from > h->boxes.p[i].to || h->boxes.p[i].to > h->held.n || (i && h->boxes.p[i].box <= h->boxes.p[i - 1].box)) o->ok = false;
    for (size_t i = 0; o->ok && i < h->held.n; i++) if (h->held.p[i] >= bits + dots) o->ok = false;
}
bool hide_marks_pack(Mem *m, Bytes *to, const void *of) {
    HideMarks is = *(const HideMarks *)of;
    Io o = {.m = m, .to = to, .ok = !is.charts.n};             // a drawing is as soon drawn
    if (o.ok) walk_marks(&o, &is);
    return o.ok;
}
bool hide_marks_unpack(Mem *m, const Bytes *from, size_t points, HideMarks *out) {
    Io o = {.m = m, .from = {from->p, from->n}, .ok = true};
    HideMarks is = {0};
    walk_marks(&o, &is);
    if (!o.ok || o.from.n || (is.skin.n && is.skin.n != points)) return false;
    *out = is;
    return true;
}
