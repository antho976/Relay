// A sheet of a maker's own cut to outlines they drew, with edges along their lines (delaunay/sheet.c): relay_art.py lays it on their form.
#include "delaunay/sheet.h"
#include "door/door.h"

const char *door_sheet(Door *d) {
    Mem *m = d->m;
    const DoorIn *of = &d->in.p[0];
    const ImportArray *a[4] = {NULL};
    static const char *const NAMES[4] = {"at", "first", "is", "metric"};
    for (size_t i = 0; i < of->all.n; i++) for (int k = 0; k < 4; k++) if (!strcmp(of->all.p[i].name, NAMES[k])) a[k] = &of->all.p[i];
    const Tree *box = jot_get(d->req, "box");
    double lie[4], to[4] = {1., 1., 0., 0.};
    bool sound = a[0] && a[1] && a[2] && a[3] && a[0]->deep * a[0]->each == 2 && a[1]->deep * a[1]->each == 1 && a[2]->deep * a[2]->each == 1 && a[2]->rows + 1 == a[1]->rows && a[3]->each == 3 && box->kind == JSON_LIST && box->n == 4;
    for (size_t i = 0; i < 4 && sound; i++) sound = jot_f64(box->p[i].is, &lie[i]);
    const Tree *uv = jot_get(d->req, "uv");           // how the maker's own u and v become what goes in here: times, and from
    for (size_t i = 0; i < 4 && uv->kind == JSON_LIST && i < uv->n; i++) if (!jot_f64(uv->p[i].is, &to[i])) return "uv is four numbers";
    if (!sound) return "sheet takes at (n, 2), first (k + 1), is (k), metric (up, across, 3) and box";
    SheetAsk k = {.cell = door_real(d, "cell", 0.), .turn = door_real(d, "turn", .27), .most = 1000000, .lo = {{lie[0], lie[1]}}, .hi = {{lie[2], lie[3]}}, .across = a[3]->deep, .up = a[3]->rows};
    for (size_t i = 0; i < a[0]->rows; i++) PUSH(m, k.at, (D2){{import_at(a[0], i, 0, 0), import_at(a[0], i, 0, 1)}});
    for (size_t i = 0; i < a[1]->rows; i++) { const double x = import_at(a[1], i, 0, 0); if (!(x >= 0. && x <= (double)k.at.n)) return "first has a number past its points"; PUSH(m, k.first, (uint32_t)x); }
    for (size_t i = 0; i < a[2]->rows; i++) { const double x = import_at(a[2], i, 0, 0); if (!(x >= 0. && x < 4.)) return "is has a number that is none of its words"; PUSH(m, k.is, (uint8_t)x); }
    Reals metric = {0};
    for (size_t i = 0; i < k.up; i++) for (size_t j = 0; j < k.across; j++) for (size_t c = 0; c < 3; c++) PUSH(m, metric, import_at(a[3], i, j, c));
    k.metric = metric.p;
    SheetCut o;
    const char *why = delaunay_sheet(m, &k, &o);
    if (why && strstr(why, "over each other")) return jot_fmt(m, "%s at u, v [%.5g, %.5g]", why, o.where.c[0] / to[0] + to[2], o.where.c[1] / to[1] + to[3]);
    if (why) return why;
    door_give(d, "at", o.at.p, o.at.n, 1, 2, 'f', 8);
    door_give(d, "f", o.tris.p, o.tris.n, 1, 3, 'u', 4);
    door_give(d, "e", o.edges.p, o.edges.n, 1, 2, 'u', 4);
    door_give(d, "of", o.of.p, o.of.n, 1, 1, 'u', 4);
    return NULL;
}
