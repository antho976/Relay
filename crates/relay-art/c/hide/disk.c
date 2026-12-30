// What was found of marks on a skin, as bytes, for the next time this program starts: another colour or another clip asks for the very same.
// Which of them lie in which box is not written: it is most of all there was, over 320 MB of an old man swollen to twice his weight, and soon found again.
#include "hide/hide.h"
#include "paint/walk.h"

static void walk_marks(Io *o, HideMarks *h) {
    ONE_IO(o, h->key); LIST_IO(o, h->bits); LIST_IO(o, h->dots); ONE_IO(o, h->side); LIST_IO(o, h->skin); ONE_IO(o, h->s);
    if (!o->to && !(h->side > 0.f)) o->ok = false;
}
/// A mark of no kind there is comes only out of a file that was spoilt.
static bool kinds_known(const HideMarks *h) {
    for (size_t i = 0; i < h->bits.n; i++) if ((unsigned)AT(h->bits, i).line > HIDE_LINE_INK) return false;
    for (size_t i = 0; i < h->dots.n; i++) if ((unsigned)AT(h->dots, i).spot > HIDE_SPOT_NAIL) return false;
    return true;
}
bool hide_marks_pack(Mem *m, Bytes *to, const void *of) {
    HideMarks is = *(const HideMarks *)of;
    Io o = {.m = m, .to = to, .ok = !is.charts.n};             // a drawing is as soon drawn
    if (o.ok) walk_marks(&o, &is);
    return o.ok;
}
bool hide_marks_unpack(Mem *m, const Bytes *from, size_t points, unsigned threads, HideMarks *out) {
    Io o = {.m = m, .from = {from->p, from->n}, .ok = true};
    HideMarks is = {0};
    walk_marks(&o, &is);
    if (!o.ok || o.from.n || (is.skin.n && is.skin.n != points) || !kinds_known(&is) || !hide_marks_few(&is)) return false;
    hide_boxed(m, &is, threads);
    *out = is;
    return true;
}
