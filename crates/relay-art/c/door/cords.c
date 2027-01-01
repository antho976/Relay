// Ropes, cords and straps of a maker's own, drawn tight round their meshes (cord/): the first file has the lines one behind another, those after it what they go round.
#include "cord/cord.h"
#include "door/door.h"

static const char *array_of(Door *d, const char *name, size_t rows, size_t each, const ImportArray **to) {
    const char *why;
    *to = door_array(d->m, &d->in.p[0], name, rows, 1, each, &why);
    return why ? why : *to ? NULL : jot_fmt(d->m, "cords takes at (n, 3), first (k + 1), pin (n), r, wide and slack (k): there is no %s", name);
}
const char *door_cords(Door *d) {
    Mem *m = d->m;
    const ImportArray *at = door_any(d, "at"), *first = door_any(d, "first"), *pin, *by[3];
    static const char *const BY[3] = {"r", "wide", "slack"};
    const char *why;
    if (!at || !first || at->deep * at->each != 3 || first->deep * first->each != 1 || first->rows < 2) return "cords takes at (n, 3), first (k + 1), pin (n), r, wide and slack (k)";
    const size_t many = first->rows - 1;
    if (many > CORD_LINES) return jot_fmt(m, "cords lays up to %d lines at once, not %zu", (int)CORD_LINES, many);
    if ((why = array_of(d, "pin", at->rows, 1, &pin))) return why;
    for (int k = 0; k < 3; k++) if ((why = array_of(d, BY[k], many, 1, &by[k]))) return why;
    CordLines lines = {0};
    double long_ = 0.;
    for (size_t i = 0; i < many; i++) {
        const double a = import_at(first, i, 0, 0), b = import_at(first, i + 1, 0, 0);
        if (!(a >= 0. && b >= a + 2. && b <= (double)at->rows)) return jot_fmt(m, "line %zu has no two places", i);
        CordLine l = {.r = import_at(by[0], i, 0, 0), .wide = import_at(by[1], i, 0, 0), .slack = import_at(by[2], i, 0, 0)};
        if (!(l.r >= 1e-5 && l.r <= 1.)) return jot_fmt(m, "r of line %zu is %s: half its thickness in metres, .00001 to 1", i, jot_r64(m, l.r));
        if (!(l.wide >= 0. && l.wide <= 60. * l.r)) return jot_fmt(m, "wide of line %zu is %s: how broad the strap is in metres, 0 for a round cord, up to 30 times as broad as it is thick", i, jot_r64(m, l.wide));
        if (!(l.slack >= 0. && l.slack <= 2.)) return jot_fmt(m, "slack of line %zu is %s: how much longer than tight it is, 0 to 2, .05 a twentieth", i, jot_r64(m, l.slack));
        for (size_t k = place(a); k < place(b); k++) {
            const D3 p = d3(import_at(at, k, 0, 0), import_at(at, k, 0, 1), import_at(at, k, 0, 2));
            if (!(fabs(p.c[0]) < 1e4 && fabs(p.c[1]) < 1e4 && fabs(p.c[2]) < 1e4)) return jot_fmt(m, "line %zu: its place %zu is none: metres, and no farther than 10 km", i, k - place(a));
            const bool held = import_at(pin, k, 0, 0) > 0.;
            if (l.at.n) { const double far = dlen(dsub(p, AT(l.at, l.at.n - 1))); if (far < 1e-9) { AT(l.pin, l.pin.n - 1) |= held; continue; } long_ += far / l.r; }
            PUSH(m, l.at, p); PUSH(m, l.pin, held);
        }
        if (l.at.n > 3 && dlen(dsub(AT(l.at, 0), AT(l.at, l.at.n - 1))) < 1e-9) { l.closed = true; l.at.n--; l.pin.n--; }
        if (l.at.n < 2) return jot_fmt(m, "line %zu is all at one place", i);
        PUSH(m, lines, l);
    }
    if (long_ > .5 * (double)CORD_NODES) return jot_fmt(m, "cords: these lines are %.0f times as long as they are thick, and it lays 100,000 at once. Fix: fewer lines at a time, thicker ones, or metres: 3 mm are .003", long_ / 2.);
    const CordHow how = {.stiff = door_real(d, "stiff", 1.), .grip = door_real(d, "grip", .5), .press = door_real(d, "press", .05), .threads = d->threads, .go_on = d->go_on, .of = d->of};
    if (!(how.stiff >= 0. && how.stiff <= 20.)) return "stiff is how stiff it is, 1 as a cord so thick is, 0 to 20";
    if (!(how.grip >= 0. && how.grip <= 10.)) return "grip is how well it holds sideways where it lies on, 0 to 10, .5 as rope on wood";
    if (!(how.press >= 0. && how.press <= .5)) return "press is how far it gives where it is pressed on, a share of r, 0 to .5";
    CordThings on = {0};
    for (size_t i = 1; i < d->in.n; i++) PUSH(m, on, ((CordThing){&d->in.p[i].mesh, door_loose(m, &d->in.p[i].mesh)}));
    CordRun o;
    CordWrongs wrong;
    if ((why = cord_lay(m, &lines, &on, &how, &o, &wrong))) return why;
    for (size_t i = 0; i < wrong.n; i++) {
        const CordWrong *w = &wrong.p[i];
        const char *where = jot_fmt(m, "[%.4g, %.4g, %.4g]", w->at.c[0], w->at.c[1], w->at.c[2]), *other = on.n > 1 ? jot_fmt(m, "mesh %u of on=", w->other) : "the mesh";
        const unsigned l = w->line;
        switch (w->kind) {
        case CORD_THROUGH: door_note(d, "wrong", jot_fmt(m, "cords: line %u was laid right through the middle of %s at %s, as near to one side as to the other. Fix: one more point there, on the side it is to go round", l, other, where)); break;
        case CORD_IN: door_note(d, "wrong", jot_fmt(m, "cords: line %u lies %.2g mm deep in %s at %s: pulled tight there is no room for it there. Fix: its way or its pins further out, or less of it at that place", l, w->much * 1e3, other, where)); break;
        case CORD_TANGLED: door_note(d, "wrong", w->other == l ? jot_fmt(m, "cords: line %u lies %.2g mm deep in another turn of itself at %s. Fix: its turns further apart there, or laid clearly over one another", l, w->much * 1e3, where)
            : jot_fmt(m, "cords: lines %u and %u lie %.2g mm in each other at %s. Fix: one laid clearly over the other there, or further beside it", w->other, l, w->much * 1e3, where)); break;
        case CORD_NOTHING: door_note(d, "wrong", jot_fmt(m, "cords: line %u, a closed loop, holds nothing: pulled tight it slid off or went round nothing, and drew together at %s. Fix: points that go round the thing, more grip=, or a pin", l, where)); break;
        case CORD_LOST: door_note(d, "wrong", jot_fmt(m, "cords: line %u is held by nothing: no pin, and it lies on nothing when it is pulled. Fix: a pinned end, or points that go round the thing", l)); break;
        }
    }
    const size_t n = o.at.n;
    door_give(d, "first", o.first.p, o.first.n, 1, 1, 'u', 4);
    door_give(d, "p", o.at.p, n, 1, 3, 'f', 8);
    door_give(d, "out", o.out.p, n, 1, 3, 'f', 4);
    door_give(d, "side", o.side.p, n, 1, 3, 'f', 4);
    door_give(d, "along", o.along.p, n, 1, 1, 'f', 8);
    door_give(d, "press", o.press.p, n, 1, 1, 'f', 8);
    door_give(d, "off", o.off.p, n, 1, 1, 'f', 8);
    door_give(d, "on", o.on.p, n, 1, 1, 'u', 4);
    return NULL;
}
