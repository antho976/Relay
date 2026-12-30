// Which camera a clay was written for: the pixels of a photograph seen from far off, wherever the clay was turned, moved and melted in since; or one of the pictures a body was made from. See photo.h.
#include "photo/in.h"

enum { DEEP = 12 };
typedef struct { const char *path; double wide, high; const V3 *toward; PhotoClay best; } Seeking;
static V3 rounded(D3 v) { return v3((float)v.c[0], (float)v.c[1], (float)v.c[2]); }
static V3 way_by(const Xf *x, D3 v) { V3 o; for (int k = 0; k < 3; k++) o.c[k] = (float)(x->m[k][0] * v.c[0] + x->m[k][1] * v.c[1] + x->m[k][2] * v.c[2]); return o; }
static D3 seen_at(const RClay *c, double px, double py) { return dadd(dmul(c->ways.p[0], (px - c->at.c[0]) * c->unit), dmul(c->ways.p[1], (c->at.c[1] - py) * c->unit)); }
static void clay_seen(Seeking *w, const RClay *c, const Xf *lies) {
    if (w->best.made || !c->seen || c->ways.n < 3 || c->ways.n == 5 || !(c->unit > 0.)) return;
    PhotoClay is = {.unit = c->unit};
    for (size_t i = 0; i < c->steps.n; i++) for (size_t k = 0; k < c->steps.p[i].at.n; k++) {
        const D3 p = c->steps.p[i].at.p[k];
        const double x = ddot(p, c->ways.p[0]) / c->unit + c->at.c[0], y = c->at.c[1] - ddot(p, c->ways.p[1]) / c->unit;
        is.all++;
        is.on += x >= 0. && y >= 0. && x <= w->wide && y <= w->high;
    }
    // A head drawn round its own middle has half of its places above and left of every picture.
    if (is.on * 10 < is.all * 8 || is.on <= w->best.on) return;
    const V3 right = way_by(lies, c->ways.p[0]), up = way_by(lies, c->ways.p[1]), back = way_by(lies, c->ways.p[2]);
    const float by = len(right);
    if (!(by > 1e-9f) || (w->toward && dot(unit(back), *w->toward) < 0.7f)) return;
    const double far = 4. * (w->wide + w->high) * c->unit * (double)by;
    is.unit *= (double)by;
    is.eye = (Eye){.right = unit(right), .up = unit(up), .back = unit(back), .flat = true, .half = {(float)(w->wide / 2. * is.unit), (float)(w->high / 2. * is.unit)}};
    is.eye.at = add(xf_point(lies, rounded(seen_at(c, w->wide / 2., w->high / 2.))), mul(is.eye.back, (float)far));
    w->best = is;
}
/// A picture that the body was made from has its camera in the recipe.
static void hewn_seen_by(Seeking *w, const RHewn *h, const Xf *lies) {
    for (size_t i = 0; i < h->views.n && !w->best.made; i++) {
        const RHewnView *v = &h->views.p[i];
        if (w->path && !recipe_is(v->path, w->path)) continue;
        const V3 right = way_by(lies, v->right), up = way_by(lies, v->up), back = way_by(lies, v->back);
        const float by = len(right);
        // Stretched or mirrored since, no picture shows it so.
        if (!(by > 1e-9f) || fabsf(len(up) / by - 1.f) > 1e-3f || fabsf(len(back) / by - 1.f) > 1e-3f || dot(cross(right, up), back) <= 0.f) continue;
        if (w->toward && dot(unit(back), *w->toward) < 0.7f) continue;
        PhotoClay is = {.unit = v->away * (double)by / v->f, .on = 1, .all = 1, .made = true};
        is.eye = (Eye){.at = xf_point(lies, rounded(v->from)), .right = unit(right), .up = unit(up), .back = unit(back), .half = {(float)(w->wide / 2. / v->f), (float)(w->high / 2. / v->f)}};
        is.eye.off[0] = (float)((w->wide / 2. - v->mid.c[0]) / v->f); is.eye.off[1] = (float)((v->mid.c[1] - w->high / 2.) / v->f);
        w->best = is;
    }
}
static void sought(Seeking *w, const RShape *s, const Xf *lies, int deep);
static void sought_all(Seeking *w, const RShapes *l, const Xf *lies, int deep) { for (size_t i = 0; i < l->n; i++) sought(w, &l->p[i], lies, deep); }
static void sought(Seeking *w, const RShape *s, const Xf *lies, int deep) {
    if (s->is != SHAPE_SOLID || deep > DEEP) return;
    const RSolid *o = s->solid;
    switch (o->is) {
        case SOLID_MOVED: { const Xf on = xf_after(lies, &o->moved.xf); sought(w, &o->moved.of, &on, deep + 1); return; }
        case SOLID_MIX: sought(w, &o->mix.of, lies, deep + 1); sought_all(w, &o->mix.with, lies, deep + 1); return;
        case SOLID_BEVEL: sought(w, &o->bevel.of, lies, deep + 1); return;
        case SOLID_THICKEN: sought(w, &o->thicken.of, lies, deep + 1); return;
        case SOLID_SMOOTH: sought(w, &o->smooth.of, lies, deep + 1); return;
        case SOLID_FEWER: sought(w, &o->fewer.of, lies, deep + 1); return;
        case SOLID_DENSE: sought(w, &o->dense.of, lies, deep + 1); return;
        case SOLID_ROUGH: sought(w, &o->rough.of, lies, deep + 1); return;
        case SOLID_SCULPT: sought(w, &o->sculpt->of, lies, deep + 1); return;
        case SOLID_MODEL: break;
        default: return;
    }
    const ROp *p = o->model;
    switch (p->is) {
        case OP_HALVES: sought(w, &p->halves.of, lies, deep + 1); return;
        case OP_REMESH: sought(w, &p->remesh.of, lies, deep + 1); return;
        case OP_MEND: sought(w, &p->mend.of, lies, deep + 1); return;
        case OP_EDIT: sought(w, &p->edit.of, lies, deep + 1); return;
        case OP_FUSE: sought_all(w, &p->fuse.of, lies, deep + 1); return;
        case OP_HEWN: hewn_seen_by(w, &p->hewn, lies); return;
        case OP_CLAY:
            clay_seen(w, &p->clay, lies);
            for (size_t i = 0; i < p->clay.steps.n; i++) sought_all(w, &p->clay.steps.p[i].of, lies, deep + 1);
            return;
        default: return;
    }
}
bool photo_by_clay(const RAssetRecipe *a, const char *path, double wide, double high, const V3 *toward, PhotoClay *out) {
    Seeking w = {.path = path, .wide = wide, .high = high, .toward = toward};
    if (!a) return false;
    for (size_t i = 0; i < a->parts.n; i++) sought(&w, &a->parts.p[i].shape, &a->parts.p[i].xf, 0);
    *out = w.best;
    return w.best.on > 0;
}
