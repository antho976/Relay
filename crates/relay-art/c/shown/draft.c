// A figure for a quick look: `drafted` of src/cloth/mod.rs, and what src/engine.rs and `build_small` of src/service.rs change of its recipe.
// Cloth in it falls as a sheet of half as many threads each way, an eighth of the work, and less of everything after it. The Rust takes what
// fell already as it is; here that goes by the whole body, which lies on the shelf or does not (`lies`).
#include "shown/draft.h"

#define NEW(m, T, ...) ({ size_t cap_ = 0; T *new_ = mem_grow(m, NULL, &cap_, 1, sizeof(T)); *new_ = (T)__VA_ARGS__; new_; })

static bool drafted(Mem *m, const RShape *s, RShape *out);
static bool figure(Mem *m, const RFigureRecipe *f, RFigureRecipe *out) {
    bool any = false;
    *out = *f;
    out->parts = (RWorns){0};
    for (size_t i = 0; i < f->parts.n; i++) {
        RWorn w = f->parts.p[i];
        any |= drafted(m, &f->parts.p[i].part.shape, &w.part.shape);
        PUSH(m, out->parts, w);
    }
    return any;
}
static bool coarser(Mem *m, const RClothFall *f, RClothFall *out) {
    bool any = false, loose = false;
    *out = *f;
    out->on = (RShapes){0};
    for (size_t i = 0; i < f->on.n; i++) { RShape s = f->on.p[i]; any |= drafted(m, &f->on.p[i], &s); PUSH(m, out->on, s); }
    if (f->cut.is == CUT_WEAR) {
        RWear w = *f->cut.wear;
        if (drafted(m, &f->cut.wear->on, &w.on)) { any = true; out->cut.wear = NEW(m, RWear, {0}); *out->cut.wear = w; }
        loose = true;
    } else if (f->cut.is == CUT_SEWN) {
        RShape edge;
        if (f->cut.sewn->edge && drafted(m, f->cut.sewn->edge, &edge)) {
            RSewing *s = NEW(m, RSewing, {0});
            RShape *e = NEW(m, RShape, {0});
            any = true;
            *s = *f->cut.sewn;
            *e = edge;
            s->edge = e;
            out->cut.sewn = s;
        }
    } else if (f->cut.is == CUT_STUFFED) {
        const RStuffed *was = f->cut.stuffed;
        RStuffed *r = NEW(m, RStuffed, {0});
        *r = *was;
        r->form = r->inside = (RShapes){0};
        for (size_t i = 0; i < was->form.n; i++) { RShape s = was->form.p[i]; any |= drafted(m, &was->form.p[i], &s); PUSH(m, r->form, s); }
        for (size_t i = 0; i < was->inside.n; i++) { RShape s = was->inside.p[i]; any |= drafted(m, &was->inside.p[i], &s); PUSH(m, r->inside, s); }
        if (any) out->cut.stuffed = r;
        loose = true;
    } else if (f->cut.is == CUT_HANG) loose = true;
    else if (f->cut.is == CUT_SCARF) loose = f->cut.scarf->h / (double)f->cut.scarf->folds > f->step * 12.;
    if (!loose) return any;
    out->step = f->step * 2.;
    out->quick = true;
    return any || !f->quick || out->step != f->step;
}
static bool drafted(Mem *m, const RShape *s, RShape *out) {
    if (s->is != SHAPE_SOLID) return false;
    RSolid now = *s->solid;
    switch (now.is) {
    case SOLID_CLOTH: {
        RCloth *c = NEW(m, RCloth, {0});
        *c = *s->solid->cloth;
        if (!coarser(m, &s->solid->cloth->fall, &c->fall)) return false;
        c->under = NULL;
        now.cloth = c;
        break;
    }
    case SOLID_BODY: {
        RFigureRecipe *f = NEW(m, RFigureRecipe, {0});
        if (!figure(m, s->solid->body, f)) return false;
        now.body = f;
        break;
    }
    case SOLID_MOVED: if (!drafted(m, &s->solid->moved.of, &now.moved.of)) return false; break;
    case SOLID_SMOOTH: if (!drafted(m, &s->solid->smooth.of, &now.smooth.of)) return false; break;
    case SOLID_FEWER: if (!drafted(m, &s->solid->fewer.of, &now.fewer.of)) return false; break;
    default: return false;
    }
    *out = *s;
    out->solid = NEW(m, RSolid, {0});
    *out->solid = now;
    return true;
}
const RFigureRecipe *shown_told(Mem *m, const RFigureRecipe *r, bool small, uint32_t shown, bool lies, bool *draft) {
    RFigureRecipe *o = NEW(m, RFigureRecipe, {0});
    RTexture *t = NULL;
    *o = *r;
    *draft = false;
    if (r->texture && (small || shown)) {
        t = NEW(m, RTexture, {0});
        *t = *r->texture;
        if (small) { t->quick.is = true; t->quick.v = 1024; }
        if (shown) { t->shown.is = true; t->shown.v = shown; }
        o->texture = t;
    }
    if (!small) return o;
    o->draft = DRAFT_MAY;
    RFigureRecipe less;
    if (lies || !figure(m, o, &less)) return o;
    *o = less;
    o->draft = DRAFT_IS;
    *draft = true;
    if (t) t->rough = true;
    // Nor is it thinned for a game.
    if (o->done) { RFinish *d = NEW(m, RFinish, {0}); *d = *o->done; d->lods = (Reals){0}; d->tris.is = false; o->done = d; }
    return o;
}
