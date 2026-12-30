// Of the colour, the roughness and the metal: numbers that nothing real has, and a picture that lies in the wrong place.
#include "skin_of/in.h"

static int by_size(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
static void parts(Mem *m, Floats *l, double out[3]) {
    (void)m;
    if (!l->n) return;
    qsort(l->p, l->n, sizeof *l->p, by_size);
    static const double AT_[3] = {.05, .5, .95};
    for (int k = 0; k < 3; k++) out[k] = (double)AT(*l, place(AT_[k] * (double)(l->n - 1)));
}
typedef struct { size_t n; double light, light2[3]; ProbeSpots at; Tri3s faces; uint32_t last; } Pile;
static void piled(Dyed *d, Pile *h, const DyedSpot *s, double each) {
    h->n++;
    h->light += (double)s->seen;
    for (int k = 0; k < 3; k++) h->light2[k] += (double)s->light.c[k];
    PUSH(d->m, h->at, ((ProbeSpot){s->at, (float)each, 1, AT(d->f->part, s->tri), NULL}));
    if (d->f->marked && h->last != s->tri) { PUSH(d->m, h->faces, dyed_tri(d->f, s->tri)); h->last = s->tri; }
}
static V3 mean(const Pile *h) { const double n = most((double)h->n, 1.); return v3((float)(h->light2[0] / n), (float)(h->light2[1] / n), (float)(h->light2[2] / n)); }
static const char *where(Dyed *d, const Pile *h) { const ProbeSpots g = probe_grouped(d->m, &h->at, d->a->s->big * .08f); return probe_where(d->m, d->f, &g, 2, NULL); }

static void all_metal(Dyed *d) {
    Mem *m = d->m;
    const DyedStuff *a = d->a;
    const ProbeSpots none = {0};
    const Tri3s bare = {0};
    dyed_tell(d, "metal_unsaid", SAY("%sit is all metal: the file says neither metallicFactor nor roughnessFactor, and that means 1 and 1", a->of), "metallicFactor 0 and a roughnessFactor, unless it is bare metal", none, NULL, bare);
}
void dyed_unsaid(Mem *m, const DyedStuff *a, ProbeFinds *out) {
    const ProbeMat *mat = a->mat;
    Dyed d = {.m = m, .a = a, .f = a->f, .out = out};
    if (!mat->plain_said && !a->maps[PROBE_ROUGH] && mat->tex[PROBE_ROUGH].image == PROBE_NONE && mat->metal > .5f && !mat->clear && !mat->unlit && !mat->glows) all_metal(&d);
}
void dyed_colours(Dyed *d) {
    Mem *m = d->m;
    const DyedStuff *a = d->a;
    const ProbeMat *mat = a->mat;
    const size_t n = d->spots.n;
    if (!n || mat->clear || mat->unlit || (mat->glows && !a->maps[PROBE_GLOW])) return;
    const double each = a->area / (double)n, all = (double)n;
    Pile dark = {.last = PROBE_NONE}, bright = dark, dull = dark;
    Floats stone = {0}, iron = {0}, rough = {0};
    V3 sum = v3(0.f, 0.f, 0.f);
    double metal = 0., g[3] = {0., 0., 0.}, off = 0.;
    for (size_t i = 0; i < n; i++) {
        const DyedSpot *s = &d->spots.p[i];
        sum = add(sum, s->light);
        if (s->metal > .5f) { metal += 1.; PUSH(m, iron, s->seen); if (!mat->layered && s->metal > .8f && mostf(s->light.c[0], mostf(s->light.c[1], s->light.c[2])) < .06f) piled(d, &dull, s, each); }
        else { PUSH(m, stone, s->seen); if (s->seen < .0035f && !mat->layered) piled(d, &dark, s, each); else if (s->seen > .91f) piled(d, &bright, s, each); }
        PUSH(m, rough, s->rough);
        if (a->maps[PROBE_ROUGH]) { const double r = (double)(s->rough / mostf(mat->rough, 1e-6f)), k = (double)(s->metal / mostf(mat->metal, 1e-6f)); g[0] += r; g[1] += r * r; off += fabs(r - k); }
    }
    parts(m, &stone, d->n->part[0]);
    parts(m, &iron, d->n->part[1]);
    parts(m, &rough, d->n->part[2]);
    d->n->dark = (double)dark.n / all;
    d->n->bright = (double)bright.n / all;
    d->n->metal = metal / all;
    d->n->metal_dark = (double)dull.n / all;
    const double spread = sqrt(most(g[1] / all - g[0] * g[0] / all / all, 0.));
    d->n->copy = spread;
    d->n->copy_off = off / all;
    // Of the whole model, so that a pupil or a slot is no matter.
    const double whole_ = most(a->s->area, 1e-12) / most(a->area, 1e-12);
    // White because nobody said a colour is unpainted, and told as that.
    if (!a->maps[PROBE_COLOR] && mat->color[0] == 1.f && mat->color[1] == 1.f && mat->color[2] == 1.f) bright.n = 0;
    #define SHOWN(h, much) ((double)(h).n / all > (much) && (double)(h).n / all > .03 * whole_)
    if (SHOWN(dark, .5)) dyed_tell(d, "color_dark", SAY("%s%s of it gives back %.2g %% of the light, %s: less than soot; coal gives 2 %%, a black tyre 2.3 %%: no form will show there. %s", a->of, dyed_share(m, (double)dark.n / all), dark.light / (double)dark.n * 100., dyed_hex(m, mean(&dark)), where(d, &dark)),
        "#1f1f1f to #2e2e2e for what is black, and leave the dark of hollows to the occlusion picture", dark.at, "m2", dark.faces);
    if (SHOWN(bright, .5)) dyed_tell(d, "color_bright", SAY("%s%s of it gives back %.0f %% of the light, %s: more than fresh snow (85 %%) or paper (80 %%): it glares, and no form shows on it. %s", a->of, dyed_share(m, (double)bright.n / all), bright.light / (double)bright.n * 100., dyed_hex(m, mean(&bright)), where(d, &bright)),
        "#e8e8e8 at most for what is white", bright.at, "m2", bright.faces);
    const ProbeSpots none = {0};
    const Tri3s bare = {0};
    // Left out, a file means metal 1 and roughness 1: whoever wrote it meant neither.
    const bool unsaid = !mat->plain_said && !a->maps[PROBE_ROUGH] && metal > .5 * all;
    if (unsaid) all_metal(d);
    else if (a->maps[PROBE_ROUGH] && mat->metal > .5f && spread > .02 && off / all < .004) dyed_tell(d, "metal_copy", SAY("%sits metal is its roughness over again, %.2f on average: blue and green of that picture are alike, as when a grey one is saved", a->of, metal > 0. ? g[0] / all : 0.), "roughness in green alone; blue 0, or 1 where bare metal is", none, NULL, bare);
    else if (a->mat->name && !mat->layered && (metal > .9 * all || metal < .02 * all) && whole_ < 33.) {
        const DyedReal *r = dyed_named(a->mat->name);
        if (r && r->metal != (metal > .9 * all) && (!r->metal || dyed_as_bare(r, mul(sum, (float)(1. / all))))) dyed_tell(d, "metal_named", SAY("%.*s by its name \"%.40s\", but %s", (int)strcspn(r->names, " "), r->names, a->mat->name, r->metal ? "no metal: its metal is 0" : "all metal: its metal is 1"), r->metal ? "metal 1 where it is bare" : "metal 0", none, NULL, bare);
    }
    if (!unsaid && SHOWN(dull, .3)) dyed_tell(d, "metal_dark", SAY("%s%s of it is metal that gives back %.2g %% of the light, %s: bare metals give 40 %% and more, iron 52 %%, titanium 40 %%. %s", a->of, dyed_share(m, (double)dull.n / all), dull.light / (double)dull.n * 100., dyed_hex(m, mean(&dull)), where(d, &dull)),
        "paint, rust, oxide and dirt are no metal: 0 there; or the metal's own colour", dull.at, "m2", dull.faces);
}
