// What of a bake is not as it should be, found by asking the detailed model again: where rays found nothing of it, where it is drawn beside its place, where an edge or a
// neighbour shows in the picture, and what is finer than its pixels. By part and place, with numbers; nothing where all is well. No Rust before it.
#include <float.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "base/sort.h"
#include "paint/bake.h"

static const char *say(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));
static const char *say(Mem *m, const char *how, ...) {
    va_list a, b;
    va_start(a, how);
    va_copy(b, a);
    const int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    struct { char *p; size_t n, cap; } t = {0};
    SIZED(m, t, (size_t)n + 1);
    vsnprintf(t.p, t.n, how, b);
    va_end(b);
    return t.p;
}
/// Two figures and what they are of.
static const char *metres(Mem *m, double x) {
    const char *of = "m";
    double y = fabs(x);
    if (y < .01) { y *= 1000.; of = "mm"; } else if (y < 1.) { y *= 100.; of = "cm"; }
    return y >= 10. ? say(m, "%.0f %s", y, of) : y >= 1. ? say(m, "%.1f %s", y, of) : say(m, "%.2g %s", y, of);
}
static const char *share_said(Mem *m, double x) { return x >= .1 ? say(m, "%.0f %%", x * 100.) : x >= .001 ? say(m, "%.1f %%", x * 100.) : "under .1 %"; }

LIST(size_t, Counts);

// ---- places
/// So much of something at a place.
typedef struct { V3 at; float much, far; } OneSpot;
LIST(OneSpot, Spotted);
typedef struct { V3 at; double much, far; } Place;
LIST(Place, Places);
static uint64_t cell_of(V3 p, float wide) { uint64_t h = 0; for (int k = 0; k < 3; k++) h = h << 21 | (uint64_t)((whole(floor((double)(p.c[k] / wide))) + 1048576) & 2097151); return h; }
/// Spotted that lie together as one place each, that with the most first; its middle is the mark nearest to it, so that it is on the thing.
static Places places_of(Mem *m, const Spotted *l, float wide) {
    Places out = {0};
    Mem own;
    mem_open(&own);
    Keyeds by = {0}, spare = {0}, order = {0};
    Places cells = {0};
    for (size_t i = 0; i < l->n; i++) PUSH(&own, by, ((Keyed){cell_of(l->p[i].at, wide), (uint32_t)i}));
    sort_keyed(&own, &by, &spare, 1);
    for (size_t i = 0, j; i < by.n; i = j) {
        V3 sum = v3(0.f, 0.f, 0.f);
        double all = 0., far = 0.;
        for (j = i; j < by.n && by.p[j].key == by.p[i].key; j++) { const OneSpot *k = &l->p[by.p[j].v]; sum = add(sum, mul(k->at, k->much)); all += (double)k->much; far = most(far, (double)k->far); }
        if (!(all > 0.)) continue;
        const V3 mid = mul(sum, 1.f / (float)all);
        Place one = {l->p[by.p[i].v].at, all, far};
        for (size_t k = i; k < j; k++) if (len(sub(l->p[by.p[k].v].at, mid)) < len(sub(one.at, mid))) one.at = l->p[by.p[k].v].at;
        PUSH(&own, cells, one);
    }
    for (size_t i = 0; i < cells.n; i++) PUSH(&own, order, ((Keyed){~(uint64_t)(uint32_t)rank((float)cells.p[i].much), (uint32_t)i}));
    sort_keyed(&own, &order, &spare, 1);
    for (size_t i = 0; i < order.n; i++) {
        const Place *c = &cells.p[order.p[i].v];
        size_t k = 0;
        while (k < out.n && len(sub(out.p[k].at, c->at)) > wide * 1.5f) k++;
        if (k < out.n) { out.p[k].much += c->much; out.p[k].far = most(out.p[k].far, c->far); } else PUSH(m, out, *c);
    }
    mem_close(&own);
    return out;
}
static const char *where(Mem *m, const Places *l, size_t most_) {
    const char *t = "";
    for (size_t i = 0; i < l->n && i < most_; i++) {
        float c[3];
        for (int k = 0; k < 3; k++) { c[k] = roundf(l->p[i].at.c[k] * 1e4f) / 1e4f; if (c[k] == 0.f) c[k] = 0.f; }
        t = say(m, "%s%s(%.4g, %.4g, %.4g)", t, i ? ", " : "", (double)c[0], (double)c[1], (double)c[2]);
    }
    return l->n > most_ ? say(m, "%s and %zu more place%s", t, l->n - most_, l->n - most_ > 1 ? "s" : "") : t;
}

// ---- each pixel asked
/// A pixel that was asked: its place, how much surface it is of, metres across; `aside`: how far beside its place it draws the detailed model, along the surface; `bent`: how the light
/// mesh is shaded there against how it lies, its cosine; `off`: how far the picture's way is from the detailed model's, degrees;
/// `far`: where nothing was found though the detailed model is there, how far off, for the maker's own cage= ended before it;
/// `over`: how far that faces from how the light mesh is shaded, its cosine: near 0 no normal map can turn it so far.
typedef struct { V3 at; float area, wide, up, aside, bent, over, off, far; uint32_t part, mat, pixel; bool there, asked, hard, slit; } Asked;
LIST(Asked, Askeds);
/// `ground`: how low the light mesh goes.
typedef struct { const BakeProof *p; float size, ground; Askeds out; size_t step, wide; const Floats *wides; bool turned; } Asking;
static float turn_between(V3 a, V3 b) { return acosf(withinf(dot(a, b), -1.f, 1.f)) * 57.29578f; }
static void ask_rows(void *of, size_t from, size_t to) {
    Asking *w = of;
    const BakeProof *p = w->p;
    for (size_t j = from; j < to; j++) for (size_t i = 0; i < w->wide; i++) {
        const size_t x = i * w->step + (j * 7 + 3) % w->step, y = j * w->step + (i * 5 + 1) % w->step;
        Asked *o = &AT(w->out, j * w->wide + i);
        *o = (Asked){0};
        if (x >= p->side || y >= p->side) continue;
        const uint32_t f = AT(p->faces, y * p->side + x);
        if (f == NONE) continue;
        V3 out;
        const Spot s = bake_spot(p->model, f, p->side, (float)x + .5f, (float)y + .5f, true, &out);
        if (!bake_high_laid(p->high, s.part)) continue;
        const float wide = AT(*w->wides, f);
        const V3 flat = unit(face_way(p->model->mesh, f));
        if (bake_buried(p->high, s.p, flat)) continue;
        Spot there;
        float free_;
        o->asked = true; o->pixel = (uint32_t)(y * p->side + x); o->at = s.p; o->part = s.part; o->mat = s.mat; o->wide = wide; o->area = wide * wide * (float)(w->step * w->step); o->bent = dot(s.n, flat);
        Near n;
        const Bvh *keen = bake_high_keen(p->high);
        o->hard = keen->tris.n && bvh_nearest(keen, s.p, wide * 6.f, &n);
        o->there = bake_reached(p->high, &s, out, &there, &o->up, &free_);
        o->slit = (!o->there || fabsf(o->up) > w->size * .02f) && bake_slit(p->high, s.p, flat, w->size * .03f);
        // The rim of a thin sheet that reaches out past the heavy one's by next to nothing is no lack of it, nor is a stone that ends within its setting.
        if (!o->there && !o->slit && !bake_high_by_place(p->high)) {
            const float off = bake_off(p->high, s.p, out, w->size * .03f);
            if (off > bake_cage(p->high) && !bake_beside(p->high, s.p, off * .7f)) o->far = off;
        }
        if (!o->there) { o->slit = o->slit || (!(o->far > 0.f) && bake_beside(p->high, s.p, mostf(wide * 2.f, w->size * .004f))) || bake_hidden(p->high, s.p, flat)
            || (flat.c[2] < -.95f && s.p.c[2] < w->ground + w->size * .01f); continue; }                  // what it stands on, nobody sees
        const V3 d = sub(there.p, s.p);
        o->over = dot(there.n, flat) > .7f ? dot(there.n, s.n) : 1.f;
        if (!o->slit && (fabsf(o->up) > w->size * .01f || o->over < .25f)) o->slit = bake_hidden(p->high, s.p, flat);
        // Beside a hard edge a ray has to lean: only what leans because of how the mesh is shaded is told.
        o->aside = free_ >= 1.f ? len(sub(d, mul(flat, dot(d, flat)))) : 0.f;
        if (p->picture) {
            V3 fr[3];
            const Rgba c = p->picture[y * p->side + x];
            const V3 t = v3(((float)c.c[0] / 127.5f - 1.f) * p->bump, ((float)c.c[1] / 127.5f - 1.f) * p->bump, (float)c.c[2] / 127.5f - 1.f);
            bake_frame(p->model, f, p->side, (float)x + .5f, (float)y + .5f, fr);
const V3 is = unit(add(add(mul(fr[0], t.c[0]), mul(fr[1], w->turned ? -t.c[1] : t.c[1])), mul(fr[2], t.c[2])));
            o->off = turn_between(is, unit(there.n));
            // A pixel holds the mean of what is under it: where one ray says otherwise more are asked. Where they face all ways it is finer than the pixel, which is told as that.
            if (o->off > 20.f) {
                V3 sum = v3(0.f, 0.f, 0.f);
                float many = 0.f;
                for (int k = 0; k < 16; k++) {
                    Spot one;
                    float up;
                    const Spot by = bake_spot(p->model, f, p->side, (float)x + ((float)(k % 4) + .5f) / 4.f, (float)y + ((float)(k / 4) + .5f) / 4.f, true, &out);
                    if (!bake_reached(p->high, &by, out, &one, &up, NULL)) continue;
                    sum = add(sum, unit(one.n));
                    many += 1.f;
                }
                o->off = len(sum) > many * .9f ? turn_between(is, unit(sum)) : 0.f;
            }
        }
    }
}

// ---- how fine the detail is
/// What a row of rays across a place says. `ridge`: metres from one ridge of the detail to the next, 0 where there are none; `left`: how much of the way it faces is left of it over
/// a pixel: 1 all, 0 none.
typedef struct { size_t which; float ridge, left; } Grain;
LIST(Grain, Grains);
typedef struct { const BakeProof *p; const Askeds *all; Grains of; } Graining;
enum { ROW = 64, A_PIXEL = 8 };
/// So many rays across a place, `step` pixels apart; how many there were before the piece of picture ended. `at`: where on the light mesh.
static size_t row_of(const BakeProof *p, uint32_t pixel, bool down, float step, V3 at[ROW], V3 way[ROW]) {
    const float cx = (float)(pixel % p->side) + .5f, cy = (float)(pixel / p->side) + .5f;
    const uint32_t piece = AT(p->model->layout->piece, AT(p->faces, pixel));
    size_t n = 0;
    for (int k = 0; k < ROW; k++) {
        const float off = ((float)k - (float)(ROW - 1) / 2.f) * step, x = cx + (down ? 0.f : off), y = cy + (down ? off : 0.f);
        if (x < 0.f || y < 0.f || x >= (float)p->side || y >= (float)p->side) { if (n) break; continue; }
        const uint32_t f = AT(p->faces, place((double)y) * p->side + place((double)x));
        V3 out;
        float up;
        Spot s, there;
        if (f != NONE && AT(p->model->layout->piece, f) == piece) s = bake_spot(p->model, f, p->side, x, y, true, &out);
        if (f == NONE || AT(p->model->layout->piece, f) != piece || !bake_reached(p->high, &s, out, &there, &up, NULL)) { if (n) break; continue; }
        at[n] = s.p;
        way[n++] = unit(there.n);
    }
    return n;
}
/// The ridges of a row: how often it goes from leaning one way to leaning the other and back.
static size_t ridges(const V3 *at, const V3 *way, size_t n) {
    const V3 on = unit(sub(at[n - 1], at[0]));
    float mean = 0.f;
    for (size_t k = 0; k < n; k++) mean += dot(way[k], on) / (float)n;
    size_t turns = 0;
    int last = 0;
    for (size_t k = 0; k < n; k++) {
        const float a = dot(way[k], on) - mean;
        const int is = a > .08f ? 1 : a < -.08f ? -1 : 0;
        if (is && is != last) { turns += last != 0; last = is; }
    }
    return turns / 2;
}
static void grain_some(void *of, size_t from, size_t to) {
    Graining *w = of;
    for (size_t i = from; i < to; i++) {
        Grain *g = &w->of.p[i];
        const uint32_t pixel = AT(*w->all, g->which).pixel;
        g->left = 1.f;
        for (int down = 0; down < 2; down++) {
            V3 at[ROW], way[ROW];
            float step = 1.f / (float)A_PIXEL, ridge = 0.f;
            size_t n = row_of(w->p, pixel, down, step, at, way);
            float left = 0.f, many = 0.f;
            for (size_t k = 0; k + A_PIXEL <= n; k += A_PIXEL) {
                V3 sum = v3(0.f, 0.f, 0.f);
                for (size_t j = k; j < k + A_PIXEL; j++) sum = add(sum, way[j]);
                left += len(sum) / (float)A_PIXEL;
                many += 1.f;
            }
            if (many > 0.f) g->left = leastf(g->left, left / many);
            // From the finest on: a row whose rays lie farther apart than the ridges tells of ridges that are not there.
            if (left < many * .985f) for (step /= 625.f; step < .13f; step *= 5.f) {
                n = row_of(w->p, pixel, down, step, at, way);
                const size_t r = n >= ROW / 2 ? ridges(at, way, n) : 0;
                if (!r) continue;
                ridge = len(sub(at[n - 1], at[0])) / (float)r;
                break;
            }
            if (ridge > 0.f && (g->ridge == 0.f || ridge < g->ridge)) g->ridge = ridge;
        }
    }
}

// ---- all of it, part by part
/// What makes a hard edge of a mesh of one's own.
#define SHARPER "a hard edge where it turns so, before it is unwrapped: low = low.normals(sharp=<less than that turn>).unwrap(..)"
typedef struct { Mem *m; const BakeProof *p; BakeFlaws out; const char *name; } Telling;
static void tell(Telling *t, const char *check, const char *message, const char *fix) { PUSH(t->m, t->out, ((BakeFlaw){check, message, fix})); }
static float share_of(Mem *own, const Floats *l, float of) {
    Keyeds k = {0}, spare = {0};
    for (size_t i = 0; i < l->n; i++) PUSH(own, k, ((Keyed){(uint64_t)(uint32_t)rank(l->p[i]), (uint32_t)i}));
    sort_keyed(own, &k, &spare, 1);
    return k.n ? l->p[k.p[place((double)k.n * (double)of)].v] : 0.f;       // `of` is below 1
}
static float middle(Mem *own, const Floats *l) { return share_of(own, l, .5f); }
/// Metres a pixel is across on each face, its picture as it lies.
static Floats widths(Mem *m, const Model *model, size_t side) {
    Floats o = {0};
    const size_t faces = faces_of(model->mesh);
    SIZED(m, o, faces);
    for (uint32_t f = 0; f < faces; f++) {
        const V2 *u = SPAN(model->layout->uv, (size_t)f * 3, 3);
        const double a = (double)(u[1].c[0] - u[0].c[0]) * (double)(u[2].c[1] - u[0].c[1]) - (double)(u[1].c[1] - u[0].c[1]) * (double)(u[2].c[0] - u[0].c[0]), px = fabs(a) * .5 * (double)side * (double)side;
        o.p[f] = px > 1e-9 ? (float)sqrt((double)len(face_way(model->mesh, f)) * 1. / px) : 0.f;
    }
    return o;
}
/// One edge with a face on either side: its two points, how long it is, the cosine it is shaded to turn by at the end where that is more, and whether the UVs part there.
typedef struct { uint32_t f[2]; V3 at[2]; float turn; bool cut, is; } Fold;
static Fold fold_of(const BakeProof *p, const EdgeMap *e, size_t i) {
    Fold o = {.turn = 1.f};
    const Mesh *m = p->model->mesh;
    const V2 *uv = p->model->layout->uv.p;
    const float side = (float)p->side;
    if (!edge_twins(e, i, o.f) || AT(p->model->layout->piece, o.f[0]) == NONE || AT(p->model->layout->piece, o.f[1]) == NONE) return o;
    const size_t a = (size_t)o.f[0] * 3, b = (size_t)o.f[1] * 3;
    size_t both = 0;
    for (size_t k = 0; k < 3; k++) for (size_t j = 0; j < 3; j++) if (AT(m->corners, a + k) == AT(m->corners, b + j) && both < 2) {
        SPOT(o.at, both) = AT(m->at, AT(m->corners, a + k));
        both++;
        o.turn = leastf(o.turn, dot(p->model->normal[a + k], p->model->normal[b + j]));
        o.cut |= fabsf(uv[a + k].c[0] - uv[b + j].c[0]) * side > .5f || fabsf(uv[a + k].c[1] - uv[b + j].c[1]) * side > .5f;
    }
    o.is = both == 2;
    return o;
}
static uint32_t root_of(Ids up, uint32_t i) { while (AT(up, i) != i) i = up.p[i] = AT(up, up.p[i]); return i; }
/// Hard edges that the picture goes on over: either side is written in its own way, and what is read between the two is of neither. What such edges cut out that is no larger than a few
/// pixels, or no wider than two, has no picture of its own that could show beside the other's (`crumbs` of uv.c leaves it uncut),
/// and round the end of one that just ends the surface goes on: a cut there would be a slit.
static void edges_told(Telling *t, Mem *own, const Floats *wides, float size) {
    const BakeProof *p = t->p;
    const Mesh *m = p->model->mesh;
    if (!p->model->normal) return;
    const EdgeMap e = edges_of(own, m, 1);
    Ids up = {0};
    Reals area = {0}, rim = {0};
    const size_t faces = faces_of(m);
    SIZED(own, up, faces); SIZED(own, area, faces); SIZED(own, rim, faces);
    for (size_t f = 0; f < faces; f++) { up.p[f] = (uint32_t)f; area.p[f] = 0.; rim.p[f] = 0.; }
    for (size_t i = 0; i < e.ends.n; i++) { const Fold o = fold_of(p, &e, i); if (o.is && o.turn > .999f) AT(up, root_of(up, o.f[0])) = root_of(up, o.f[1]); }
    // In pixels, for they may lie finer here than there.
    for (uint32_t f = 0; f < faces; f++) if (AT(*wides, f) > 0.f) AT(area, root_of(up, f)) += (double)len(face_way(m, f)) * .5 / (double)(AT(*wides, f) * AT(*wides, f));
    for (size_t i = 0; i < e.ends.n; i++) {
        const Fold o = fold_of(p, &e, i);
        if (!o.is || o.turn > .999f) continue;
        for (int k = 0; k < 2; k++) if (AT(*wides, o.f[k]) > 0.f) AT(rim, root_of(up, o.f[k])) += (double)(len(sub(o.at[1], o.at[0])) / AT(*wides, o.f[k]));
    }
    // Over a crumb the two sides hang together.
    Ids over = {0};
    SIZED(own, over, faces);
    for (uint32_t f = 0; f < faces; f++) over.p[f] = root_of(up, f);
    for (size_t i = 0; i < e.ends.n; i++) {
        const Fold o = fold_of(p, &e, i);
        bool crumb = false;
        for (int k = 0; k < 2 && o.is; k++) { const uint32_t r = root_of(up, o.f[k]); crumb |= AT(area, r) < 80. || AT(area, r) < AT(rim, r) * 1.25; }
        if (crumb) AT(over, root_of(over, o.f[0])) = root_of(over, o.f[1]);
    }
    Spotted marks = {0};
    double all = 0., worst = 0.;
    for (size_t i = 0; i < e.ends.n; i++) {
        const Fold o = fold_of(p, &e, i);
        const float long_ = len(sub(o.at[1], o.at[0]));
        if (!o.is || o.cut || o.turn > .9f || long_ < AT(*wides, o.f[0]) * 6.f || !bake_high_laid(p->high, p->model->part ? p->model->part[o.f[0]] : 0)) continue;
        if (root_of(over, o.f[0]) == root_of(over, o.f[1])) continue;
        all += (double)long_;
        worst = most(worst, (double)turn_between(v3(o.turn, sqrtf(mostf(1.f - o.turn * o.turn, 0.f)), 0.f), v3(1.f, 0.f, 0.f)));
        PUSH(own, marks, ((OneSpot){mul(add(o.at[0], o.at[1]), .5f), long_, 0.f}));
    }
    if (all < (double)size * .1) return;                     // the rim of a stump
    const Places l = places_of(own, &marks, size * .15f);
    tell(t, "bake_edge", say(t->m, "%s of hard edges (turned by up to %.0f degrees) lie inside a piece of the UVs, so a bright or dark line runs along them, wider from afar: %s", metres(t->m, all), worst, where(t->m, &l, 3)),
        p->door ? "bake on the mesh unwrap(size) gave itself: one made anew of its v, f and uv no longer knows which edges were left uncut; a uv of your own: cut it there, or shade the edge round, normals(sharp=180)" : "cut the UVs at each hard edge and leave room there, or shade the edge round");
}
/// Whether one piece of the UVs lies on another as only who means it lays them: one within the other, or both along one strip of the picture. In pixels, `lo` and `hi` of each.
static bool shared_strip(const float a[4], const float b[4]) {
    int in = 0, alike = 0;
    for (int k = 0; k < 2; k++) {
        const float least_ = leastf(a[k + 2] - a[k], b[k + 2] - b[k]), slack = withinf(.05f * least_, .3f, mostf(1.5f, .02f * least_));
        in += (a[k] >= b[k] - slack && a[k + 2] <= b[k + 2] + slack) ? 1 : (b[k] >= a[k] - slack && b[k + 2] <= a[k + 2] + slack) ? 16 : 0;
        // As wide, and lying the same across: a strip that both take a length of.
        alike += fabsf(a[k] - b[k]) <= slack && fabsf(a[k + 2] - b[k + 2]) <= slack && 2.f * (a[k + 2] - a[k]) < leastf(a[3 - k] - a[1 - k], b[3 - k] - b[1 - k]);
    }
    return alike || (in & 15) == 2 || in >= 32;
}
/// Where each piece of the UVs lies: left, low, right and top, in pixels.
typedef struct { float of[4]; } Laid;
LIST(Laid, Laids);
static Laids laids_of(Mem *m, const Model *model, size_t side) {
    Laids out = {0};
    size_t pieces = 0;
    for (uint32_t f = 0; f < faces_of(model->mesh); f++) { const uint32_t p = AT(model->layout->piece, f); if (p != NONE && p >= pieces) pieces = (size_t)p + 1; }
    SIZED(m, out, pieces);
    FILL(out, ((Laid){{FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX}}));
    for (uint32_t f = 0; f < faces_of(model->mesh); f++) if (model->layout->piece.p[f] != NONE) for (size_t k = 0; k < 3; k++) for (int c = 0; c < 2; c++) {
        float *b = AT(out, model->layout->piece.p[f]).of;
        const float x = AT(model->layout->uv, (size_t)f * 3 + k).c[c] * (float)side;
        b[c] = leastf(b[c], x); b[c + 2] = mostf(b[c + 2], x);
    }
    return out;
}
/// How far the picture is another at a pixel than at one of another piece, 0 to 255.
static int apart(const BakeProof *p, const BakePictures *these, uint32_t fa, size_t a, uint32_t fb, size_t b, const char **is) {
    int far = 0;
    for (size_t k = 0; k < these->n; k++) for (size_t c = 0; c < these->p[k].deep; c++) {
        const int d = abs((int)these->p[k].p[a * these->p[k].deep + c] - (int)these->p[k].p[b * these->p[k].deep + c]);
        if (d > far) { far = d; *is = these->p[k].is; }
    }
    if (these->n) return far;
    *is = "normal";
    if (p->picture) { for (int c = 0; c < 3; c++) { const int d = abs((int)p->picture[a].c[c] - (int)p->picture[b].c[c]); if (d > far) far = d; } return far; }
    V3 way[2];
    for (int k = 0; k < 2; k++) {
        const size_t at = k ? b : a;
        const uint32_t f = k ? fb : fa;
        const float x = (float)(at % p->side) + .5f, y = (float)(at / p->side) + .5f;
        V3 out, frame[3];
        Spot there;
        float up;
        const Spot s = bake_spot(p->model, f, p->side, x, y, true, &out);
        bake_frame(p->model, f, p->side, x, y, frame);
        SPOT(way, k) = bake_reached(p->high, &s, out, &there, &up, NULL) ? bake_way_in(frame, there.n) : v3(0.f, 0.f, 1.f);
    }
    for (int c = 0; c < 3; c++) { const int d = (int)(fabsf(way[0].c[c] - way[1].c[c]) * 127.5f); if (d > far) far = d; }
    return far;
}
/// What a few rows of the picture have of it, and all of them together.
typedef struct { Spotted marks; double all, rim; int most_, least_; const char *of; } Roomed;
LIST(Roomed, Roomeds);
typedef struct { const BakeProof *p; const BakePictures *these; const Floats *wides; const Ids *f; const Laids *lie; Mem *own; int want; Roomeds out; } Rooming;
enum { ROOM_SHOWS = 40, ROOM_ROWS = 32 };
/// Pixels with only their own piece as far as is looked have nothing to tell, and nearly all are such: how many rows down from each are its piece's alone,
/// `want` to both sides, is known from the row below, and only the others look at each pixel round them.
static void room_rows(void *of, size_t from, size_t to) {
    Rooming *w = of;
    const BakeProof *p = w->p;
    const size_t side = p->side, want = (size_t)w->want, rows = (to + want < side ? to + want : side) - from;
    const Ids *f = w->f;
    Roomed *o = &AT(w->out, from / ROOM_ROWS);
    *o = (Roomed){.least_ = w->want, .of = ""};
    Mem here;
    mem_open(&here);
    Ids piece = {0}, down = {0};
    SIZED(&here, piece, rows * side);
    SIZED(&here, down, rows * side);
    FILL(down, 0);
    for (size_t i = 0; i < piece.n; i++) { const uint32_t a = AT(*f, from * side + i); piece.p[i] = a == NONE ? NONE : AT(p->model->layout->piece, a); }
    for (size_t r = rows; r-- > 0;) {
        const uint32_t *q = SPAN(piece, r * side, side), *under = r + 1 < rows ? SPAN(piece, (r + 1) * side, side) : NULL, *deep = under ? SPAN(down, (r + 1) * side, side) : NULL;
        uint32_t *d = SPAN(down, r * side, side);
        for (size_t x = 0, end; x < side; x = end) {
            for (end = x + 1; end < side && q[end] == q[x]; end++) { }
            const size_t last = end == side ? side : end > want ? end - want : 0;
            for (size_t i = x ? x + want : 0; i < last; i++) d[i] = under ? (under[i] != q[i] ? 0 : deep[i] < want ? deep[i] : (uint32_t)want) + 1 : from + rows == side ? (uint32_t)want + 1 : 1;
        }
    }
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < side; x++) {
        const uint32_t a = f->p[y * side + x];
        if (a == NONE || AT(down, (y - from) * side + x) > want || !bake_high_laid(p->high, p->model->part ? p->model->part[a] : 0)) continue;
        const uint32_t pa = AT(p->model->layout->piece, a);
        bool edge = false;
        int near = w->want + 1;
        uint32_t other = NONE;
        for (int dy = 0; dy <= w->want; dy++) for (int dx = -w->want; dx <= w->want; dx++) {
            if ((!dy && dx <= 0) || (dx < 0 && x < (size_t)-dx) || y + (size_t)dy >= side || (dx > 0 && x + (size_t)dx >= side)) continue;
            const uint32_t b = f->p[(y + (size_t)dy) * side + (size_t)((int64_t)x + dx)];
            if (b == NONE) { edge |= dy + abs(dx) == 1; continue; }
            if (AT(p->model->layout->piece, b) == pa) continue;
            edge = true;
            const int far = (dy > abs(dx) ? dy : abs(dx)) - 1;
            if (far < near) { near = far; other = (uint32_t)((y + (size_t)dy) * side + (size_t)((int64_t)x + dx)); }
        }
        if (edge) o->rim += 1.;
        if (other == NONE || near >= w->want || shared_strip(AT(*w->lie, pa).of, AT(*w->lie, AT(p->model->layout->piece, f->p[other])).of)) continue;
        const Spot s = bake_spot(p->model, a, side, (float)x + .5f, (float)y + .5f, true, NULL), other_ = bake_spot(p->model, f->p[other], side, (float)(other % side) + .5f, (float)(other / side) + .5f, true, NULL);
        // Two that lie side by side on the thing too have the same to show, or a hard edge between them, which is told as that.
        if (len(sub(s.p, other_.p)) < AT(*w->wides, a) * (float)(near + 2) * 2.f) continue;
        const char *is = "";
        const int differs = apart(p, w->these, a, y * side + x, f->p[other], other, &is);
        if (differs < ROOM_SHOWS) continue;
        if (differs > o->most_) { o->most_ = differs; o->of = is; }
        if (near < o->least_) o->least_ = near;
        o->all += 1.;
        PUSH(w->own, o->marks, ((OneSpot){s.p, AT(*w->wides, a), 0.f}));
    }
    mem_close(&here);
}
/// Pieces of the maker's own layout too near each other: a colour of one gets into the other as soon as the picture is made smaller, a hand's breadth from the eye. Pieces may touch on
/// purpose: where the picture goes on over the line as it was, or as good as, there is nothing to see.
static void room_told(Telling *t, Mem *own, const Floats *wides, float size, const BakePictures *these, unsigned threads) {
    const BakeProof *p = t->p;
    // What unwrap() advises where its pieces are many is this (crowded() of door/lay.c).
    const int want = p->side / 512 > 2 ? (int)(p->side / 512) : 2;
    size_t twice;
    const Ids f = bake_raster(own, p->model->layout, p->side, 0, threads, &twice);
    const Laids lie = laids_of(own, p->model, p->side);
    size_t used = 0;
    for (size_t i = 0; i < f.n; i++) used += f.p[i] != NONE;
    if (twice > used + used / 2) return;                    // many things over one picture
    Rooming w = {p, these, wides, &f, &lie, own, want, {0}};
    SIZED(own, w.out, (p->side + ROOM_ROWS - 1) / ROOM_ROWS);
    share(p->side, ROOM_ROWS, threads, room_rows, &w);
    Spotted marks = {0};
    int least_ = want, most_ = 0;
    double all = 0., rim = 0.;
    const char *of = "";
    for (size_t i = 0; i < w.out.n; i++) {
        const Roomed *o = &AT(w.out, i);
        for (size_t k = 0; k < o->marks.n; k++) PUSH(own, marks, AT(o->marks, k));
        if (o->most_ > most_) { most_ = o->most_; of = o->of; }
        if (o->least_ < least_) least_ = o->least_;
        all += o->all;
        rim += o->rim;
    }
    // A few where a side runs steeply off are no more to be seen than its own last pixels.
    if (all < 12. || all < rim * .15) return;
    const Places l = places_of(own, &marks, size * .15f);
    tell(t, "bake_room", say(t->m, "pieces of its UVs with other pictures on them (%s, by up to %d of 255) lie %s, along %.0f pixels: what is on one shows on the other as soon as the picture is seen smaller, at %s", of, most_, least_ ? say(t->m, "%d pixel%s apart", least_, least_ > 1 ? "s" : "") : "side by side with nothing between", all, where(t->m, &l, 3)),
        say(t->m, p->door ? "%zu pixels between pieces, as unwrap(%zu) leaves them" : "%zu pixels between pieces at %zu", p->side / 256 > 2 ? p->side / 256 : 2, p->side));
}
static void part_told(Telling *t, Mem *own, const Askeds *all, uint32_t part, float usual, const Grains *grains) {
    const BakeProof *p = t->p;
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = mul(lo, -1.f);
    double area = 0., held = 0., lost = 0., past = 0., aside = 0., off = 0., over = 0.;
    Floats wide = {0}, ups = {0}, fars = {0};
    uint32_t mat = 0;
    size_t n = 0;
    for (size_t i = 0; i < all->n; i++) {
        const Asked *a = &all->p[i];
        if (!a->asked || a->part != part) continue;
        n++; mat = a->mat; area += (double)a->area;
        lo = lower(lo, a->at); hi = upper(hi, a->at);
        PUSH(own, wide, a->wide);
        if (a->there) PUSH(own, ups, fabsf(a->up));
    }
    if (!n || !(area > 0.)) return;
    const float size = len(sub(hi, lo)), px = middle(own, &wide), high = middle(own, &ups);
    const char *name = p->parts ? p->parts[part] : mat < p->n ? p->names[mat] : "it";
    Spotted gone = {0}, short_ = {0}, beside = {0}, wrong = {0}, odd = {0};
    float bent = 1.f;
    for (size_t i = 0; i < all->n; i++) {
        const Asked *a = &all->p[i];
        if (!a->asked || a->part != part) continue;
        if (a->slit) continue;                               // nobody sees in
        if (a->far > 0.f) { past += (double)a->area; PUSH(own, short_, ((OneSpot){a->at, a->area, a->far})); PUSH(own, fars, a->far); continue; }
        if (!a->there) { lost += (double)a->area; PUSH(own, gone, ((OneSpot){a->at, a->area, 0.f})); continue; }
        if (a->over < .25f) { held += (double)a->area; bent = leastf(bent, a->bent); PUSH(own, beside, ((OneSpot){a->at, a->area, a->aside})); }
        else if (a->aside > mostf(px * 4.f, size * .004f)) { aside += (double)a->area; bent = leastf(bent, a->bent); PUSH(own, beside, ((OneSpot){a->at, a->area, a->aside})); }
        if (fabsf(a->up) > mostf(high * 12.f, size * .03f)) { over += (double)a->area; PUSH(own, odd, ((OneSpot){a->at, a->area, fabsf(a->up)})); }
        if (p->picture && a->off > 25.f && !a->hard && a->bent > .7f) { off += (double)a->area; PUSH(own, wrong, ((OneSpot){a->at, a->area, a->off})); }
    }
    const char *and_ = p->filled ? " and has its neighbours' colour and numbers" : "";
    // Their own cage= ends before the heavy mesh does: that is another matter than a heavy mesh which is not there, and is mended otherwise.
    if (past > area * .002) {
        const Places l = places_of(own, &short_, size * .15f);
        const float cage = bake_cage(p->high), most_ = share_of(own, &fars, .95f);
        tell(t, "bake_miss", say(t->m, "%s: high= lies %s off on %s of it and cage= is %s, so nothing was found and it stays flat there%s: %s", name, metres(t->m, (double)share_of(own, &fars, .5f)), share_said(t->m, past / area), metres(t->m, (double)cage), and_, where(t->m, &l, 3)),
            say(t->m, "cage=%.2g, or none: each place then finds its own", ceil((double)most_ * 1.1e4) / 1e4));
    }
    if (lost > area * .005) {
        const Places l = places_of(own, &gone, size * .15f);
        tell(t, "bake_miss", say(t->m, "%s: on %s of it (%.2g cm2) there is nothing of high= %s, so it stays flat there%s: %s", name, share_said(t->m, lost / area), lost * 1e4, bake_high_by_place(p->high) ? "over or under it" : say(t->m, "within %s", metres(t->m, (double)bake_cage(p->high))), and_, where(t->m, &l, 3)),
            bake_high_by_place(p->high) ? "draw the light mesh in to where the heavy one ends, or give it what is missing" : "draw the light mesh in to where the heavy one ends, or give it what is missing; cage= only where it lies farther out than that");
    }
    if (over > area * .003 && bake_high_by_place(p->high)) {
        const Places l = places_of(own, &odd, size * .15f);
        tell(t, "bake_far", say(t->m, "%s: %s of it is of detail that lies up to %s off the light mesh, which a picture shows as flat: %s", name, share_said(t->m, over / area), metres(t->m, l.n ? l.p[0].far : 0.), where(t->m, &l, 3)),
            "draw the light mesh out to it there");
    } else if (over > area * .003) {
        const Places l = places_of(own, &odd, size * .15f);
        tell(t, "bake_far", say(t->m, "%s: %s of it takes its detail from %s away, where %s is usual, so it is likely another place's: %s", name, share_said(t->m, over / area), metres(t->m, l.n ? l.p[0].far : 0.), metres(t->m, (double)high), where(t->m, &l, 3)),
            "bring the light mesh nearer to the heavy one there, or a smaller cage=");
    }
    if (held > area * .01) {
        const Places l = places_of(own, &beside, size * .15f);
        tell(t, "bake_shade", say(t->m, "%s is shaded up to %.0f degrees off how it lies: no normal picture turns that far back, and %s of it stays lit from the wrong side: %s", name,
            (double)turn_between(v3(bent, sqrtf(mostf(1.f - bent * bent, 0.f)), 0.f), v3(1.f, 0.f, 0.f)), share_said(t->m, held / area), where(t->m, &l, 3)),
            p->door ? SHARPER ", or a narrow bevel" : "a hard edge where it turns so (done(sharp=) less than that turn, or the file's own normals cut there), or a narrow bevel");
    } else if (aside > area * .02) {
        const Places l = places_of(own, &beside, size * .15f);
        double far = 0.;
        for (size_t i = 0; i < beside.n; i++) far = most(far, (double)beside.p[i].far);
        tell(t, "bake_skew", say(t->m, "%s is shaded up to %.0f degrees off how it lies, so on %s of it the detail is drawn beside where it stands, by up to %s (%.0f pixels), and its flat sides wave: %s", name,
            (double)turn_between(v3(bent, sqrtf(mostf(1.f - bent * bent, 0.f)), 0.f), v3(1.f, 0.f, 0.f)), share_said(t->m, aside / area), metres(t->m, far), far / (double)px, where(t->m, &l, 3)),
            p->door ? SHARPER ", a narrow bevel there, or the light mesh nearer to the heavy one" : "a hard edge where it turns so (done(sharp=) less than that turn), a narrow bevel there, or the light mesh nearer to the heavy one");
    }
    if (p->picture && off > area * .03) {
        const Places l = places_of(own, &wrong, size * .15f);
        tell(t, "bake_off", say(t->m, "%s: its normal picture faces over 25 degrees otherwise than the heavy mesh on %s of it: %s", name, share_said(t->m, off / area), where(t->m, &l, 3)), off > area * .5 ? "it was saved as a screen's colour (sRGB) and not as data, or it is another model's" : "bake it again: texture(high=[..], uv=\"keep\")");
    }
    // ---- finer than its pixels
    Floats ridge = {0};
    size_t many = 0;
    for (size_t i = 0; i < grains->n; i++) {
        const Grain *g = &grains->p[i];
        const Asked *a = &AT(*all, g->which);
        if (a->part != part) continue;
        many++;
        if (g->ridge > 0.f && g->ridge < a->wide * 2.2f && g->left < .97f) PUSH(own, ridge, g->ridge);
    }
    if (many && ridge.n * 12 > many) {
        const float is = middle(own, &ridge), times = px / (is / 3.f);
        const char *room = p->kept ? times <= 8.f ? say(t->m, p->door ? "unwrap(size, dense=) %.2g on its triangles, or a larger size," : "%.2g times the room for it in the UVs", (double)times) : NULL : (float)p->side * times <= 4096.f ? say(t->m, "size=%d, or dense={\"%s\": %.2g}", (float)p->side * times <= 2048.f ? 2048 : 4096, name, (double)times) : times <= 8.f ? say(t->m, "dense={\"%s\": %.2g}", name, (double)times) : NULL;
        tell(t, "bake_fine", say(t->m, "%s has detail %s apart and pixels of %s: it will be blur, on %s of it", name, metres(t->m, (double)is), metres(t->m, (double)px), share_said(t->m, (double)ridge.n / (double)many)),
            room ? say(t->m, "%s holds it; else a tile laid over it (grain=), or leave it out of high=", room) : "no picture of this kind holds it: a tile laid over it (grain=, tex.tile), or leave it out of high=");
    } else if (p->kept && px > usual * 2.5f) tell(t, "bake_small", say(t->m, "%s has %.0f pixels a metre where the rest has %.0f: seen near it is a blur beside them", name, 1. / (double)px, 1. / (double)usual), say(t->m, p->door ? "unwrap(size, dense=) %.2g on its triangles" : "%.2g times the room for it in the UVs", (double)(px / usual)));
}
/// Two places of the thing under one pixel: the picture has only one of them. Triangles that lie corner on corner are copies meant to look alike, and so is what is laid within or along
/// the same strip, or many times over one picture. `faces`: which one each pixel shows.
BakeFlaws bake_overlaid(Mem *m, const Model *model, Ids faces, size_t side, const char *const *parts) {
    BakeFlaws out = {0};
    Mem own;
    mem_open(&own);
    const V2 *uv = model->layout->uv.p;
    const float wide_ = (float)side;
    Spotted marks = {0};
    size_t used = 0, twice = 0, over = 0;
    const char *names[2] = {NULL, NULL};
    const Laids boxes = laids_of(&own, model, side);
    for (size_t i = 0; i < faces.n; i++) used += faces.p[i] != NONE;
    for (uint32_t f = 0; f < faces_of(model->mesh); f++) {
        if (AT(model->layout->piece, f) == NONE) continue;
        float x[3], y[3];
        for (size_t k = 0; k < 3; k++) { x[k] = uv[(size_t)f * 3 + k].c[0] * wide_; y[k] = (1.f - uv[(size_t)f * 3 + k].c[1]) * wide_; }
        const float turn = (x[1] - x[0]) * (y[2] - y[0]) - (y[1] - y[0]) * (x[2] - x[0]);
        const float lo[2] = {mostf(leastf(x[0], leastf(x[1], x[2])), 0.f), mostf(leastf(y[0], leastf(y[1], y[2])), 0.f)}, hi[2] = {leastf(mostf(x[0], mostf(x[1], x[2])), wide_), leastf(mostf(y[0], mostf(y[1], y[2])), wide_)};
        if (!(fabsf(turn) > 1.f)) continue;
        for (size_t j = place((double)lo[1]); j < side && (float)j < hi[1]; j++) for (size_t i = place((double)lo[0]); i < side && (float)i < hi[0]; i++) {
            const uint32_t g = faces.p[j * side + i];
            if (g == f || g == NONE) continue;
            // Well inside it: at an edge a pixel is of either.
            const float px = (float)i + .5f, py = (float)j + .5f;
            bool in = true;
            for (int k = 0; k < 3 && in; k++) {
                const int n = (k + 1) % 3;
                const float ex = x[n] - x[k], ey = y[n] - y[k], l = sqrtf(ex * ex + ey * ey);
                in = l > 0.f && (ex * (py - y[k]) - ey * (px - x[k])) * (turn > 0.f ? 1.f : -1.f) > .75f * l;
            }
            if (!in) continue;
            int same = 0;
            for (size_t k = 0; k < 3; k++) for (size_t n = 0; n < 3; n++) {
                const V2 a = uv[(size_t)f * 3 + k], b = uv[(size_t)g * 3 + n];
                if (fabsf(a.c[0] - b.c[0]) * wide_ < .5f && fabsf(a.c[1] - b.c[1]) * wide_ < .5f) { same++; break; }
            }
            if (same == 3) continue;
            over++;
            const uint32_t pf = model->layout->piece.p[f], pg = AT(model->layout->piece, g);
            if (pf != pg && pg != NONE && shared_strip(AT(boxes, pf).of, AT(boxes, pg).of)) continue;
            const Spot s = bake_spot(model, f, side, px, py, true, NULL);
            if (!names[0] && parts) { names[0] = parts[model->part ? model->part[f] : 0]; names[1] = parts[model->part ? model->part[g] : 0]; }
            twice++;
            PUSH(&own, marks, ((OneSpot){s.p, 1.f, 0.f}));
        }
    }
    if (twice >= 64 && twice * 200 > used && over < used + used / 2) {
        Box3 box = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
        mesh_box(model->mesh, &box);
        const Places l = places_of(&own, &marks, len(sub(box.hi, box.lo)) * .15f);
        const char *whose = !names[0] ? "" : strcmp(names[0], names[1]) ? say(m, "%s and %s: ", names[0], names[1]) : say(m, "%s: ", names[0]);
        PUSH(m, out, ((BakeFlaw){"bake_twice", say(m, "%s%s of its picture is of two places at once, and shows only one of them: what is at %s has another's", whose, share_said(m, (double)twice / (double)used), where(m, &l, 3)),
            "a place for each: unwrap(size). Copies meant to look alike: their triangles corner on corner"}));
    }
    mem_close(&own);
    return out;
}
BakeFlaws bake_crowded(Mem *m, const BakeProof *p, BakePictures these, unsigned threads) {
    Mem own;
    mem_open(&own);
    Telling t = {.m = m, .p = p};
    Box3 box = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
    mesh_box(p->model->mesh, &box);
    const Floats wides = widths(&own, p->model, p->side);
    if (these.n) room_told(&t, &own, &wides, len(sub(box.hi, box.lo)), &these, threads);
    mem_close(&own);
    return t.out;
}
BakeFlaws bake_proved(Mem *m, const BakeProof *p, unsigned threads) {
    enum { ASKED = 160000, A_PART = 240 };
    Mem own;
    mem_open(&own);
    Telling t = {.m = m, .p = p};
    if (p->faces.n != p->side * p->side || (p->model->layout->piece.n != faces_of(p->model->mesh))) give_up("a bake to look at that is not this model's");
    bake_high_grown(p->high, threads);
    size_t on = 0, parts = bake_high_own(p->high), laid = 0;
    for (uint32_t k = 0; k < parts; k++) laid += bake_high_laid(p->high, k);
    for (size_t i = 0; i < p->faces.n; i++) on += p->faces.p[i] != NONE;
    if (!laid || !on) { mem_close(&own); return t.out; }
    const Floats wides = widths(&own, p->model, p->side);
    Box3 box = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
    mesh_box(p->model->mesh, &box);
    const float size = len(sub(box.hi, box.lo));
    Asking w = {.p = p, .size = size, .ground = box.lo.c[2], .step = 1, .wides = &wides};
    while (on / (w.step * w.step) > ASKED) w.step++;
    w.wide = (p->side + w.step - 1) / w.step;
    SIZED(&own, w.out, w.wide * w.wide);
    share(w.wide, 2, threads, ask_rows, &w);
    if (p->picture) {
        // Whether green goes the other way: the same again with it turned.
        double is = 0., turned = 0.;
        Asking o = w;
        o.out = (Askeds){0};
        o.turned = true;
        SIZED(&own, o.out, w.out.n);
        share(w.wide, 2, threads, ask_rows, &o);
        for (size_t i = 0; i < w.out.n; i++) if (w.out.p[i].there) { is += (double)(w.out.p[i].area * w.out.p[i].off); turned += (double)(w.out.p[i].area * o.out.p[i].off); }
        if (turned < is * .7) {
            tell(&t, "bake_green", "its normal picture has green the other way round: hollows look raised where light comes from above or below", "turn green over (1 - g): a .glb has it up, Unreal's own files down");
            w.out = o.out;
        }
    }
    // Some of each part, evenly over it, for how fine it is.
    Grains grains = {0};
    Counts many = {0}, had = {0};
    SIZED(&own, many, parts); SIZED(&own, had, parts);
    FILL(many, 0); FILL(had, 0);
    Floats all = {0};
    for (size_t i = 0; i < w.out.n; i++) if (w.out.p[i].asked) { AT(many, w.out.p[i].part)++; PUSH(&own, all, w.out.p[i].wide); }
    for (size_t i = 0; i < w.out.n; i++) {
        const Asked *a = &w.out.p[i];
        if (!a->asked || !a->there) continue;
        const size_t every = AT(many, a->part) / A_PART + 1;
        if (AT(had, a->part)++ % every == every / 2) PUSH(&own, grains, ((Grain){i, 0.f, 1.f}));
    }
    Graining g = {p, &w.out, grains};
    share(grains.n, 4, threads, grain_some, &g);
    const float usual = middle(&own, &all);
    for (uint32_t k = 0; k < parts; k++) if (bake_high_laid(p->high, k)) part_told(&t, &own, &w.out, k, usual, &g.of);
    if (p->kept) { edges_told(&t, &own, &wides, size); if (!p->door) room_told(&t, &own, &wides, size, &(BakePictures){0}, threads); }
    mem_close(&own);
    return t.out;
}
