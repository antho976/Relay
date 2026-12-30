// What of a model's own pictures is too fine or too coarse for them, told only where it is so: threads many times thicker than any cloth has, a weave that lies
// crooked on its strap or is pulled askew by the layout, and a surface that is blurred right beside a sharp one. See tell.h.
#include "ask/look.h"
#include "base/sort.h"
#include "fine/fine.h"
#include "fine/tell.h"
#include <strings.h>

enum { WIN = 64, MOST_LOOKED = 160 };
#define NOWHERE UINT32_MAX
#define SAY(...) ask_say(m, __VA_ARGS__)

// ---- the pieces its UVs are in
typedef struct { FinePiece is; Ids tris; uint32_t mat, part; double area, on; float dense; V3 mid; uint32_t big; } Isle;       // on: its share of the picture; dense: pixels a metre; big: its largest triangle
LIST(Isle, Isles);
static uint32_t root(Ids *of, uint32_t i) { while (AT(*of, i) != i) { of->p[i] = AT(*of, of->p[i]); i = of->p[i]; } return i; }
static void as_one(Ids *of, uint32_t a, uint32_t b) { a = root(of, a); b = root(of, b); if (a < b) of->p[b] = a; else of->p[a] = b; }
static uint64_t hashed(const void *p, size_t n) { uint64_t h = 0; const uint8_t *b = p; for (size_t i = 0; i + 4 <= n; i += 4) { uint32_t x; memcpy(&x, b + i, 4); h = (h ^ x) * 0x9e3779b97f4a7c15ull; h ^= h >> 29; } return h; }
/// Of each corner the first that says the same `n` numbers.
static Ids alike(Mem *m, const Floats *v, size_t n) {
    Ids table = {0}, o = {0};
    size_t room = 16;
    const size_t count = v->n / n;
    while (room < count * 2) room *= 2;
    SIZED(m, table, room); SIZED(m, o, count);
    FILL(table, NOWHERE);
    for (size_t i = 0; i < count; i++) {
        size_t at = hashed(v->p + i * n, n * 4) & (room - 1);
        while (table.p[at] != NOWHERE && memcmp(v->p + (size_t)table.p[at] * n, v->p + i * n, n * 4)) at = (at + 1) & (room - 1);
        if (table.p[at] == NOWHERE) table.p[at] = (uint32_t)i;
        o.p[i] = table.p[at];
    }
    LET_GO(m, table);
    return o;
}
static uint32_t mat_of(const BodyOf *b, const Ids *slots, size_t t) { return slots ? AT(*slots, t) : b->mats.n ? 0 : NOWHERE; }
static const Material *looks_of(const BodyOf *b, uint32_t mat) { return mat < b->looks.n ? &b->looks.p[mat] : NULL; }
static float side_of(const Material *x) {
    float o = 0.f;
    const Picture *const l[2] = {x->color_map.of, x->normal_map.of};
    for (int i = 0; i < 2; i++) if (l[i]) o = mostf(o, sqrtf((float)l[i]->wide * (float)l[i]->high));
    return o;
}
/// `at`: of each corner the first that lies in the same place.
static Isles isles(Mem *m, const BodyOf *b, const V2s *uv, const Ids *slots, Ids *at, Ids *of) {
    const Mesh *s = b->mesh;
    Isles all = {0};
    Floats v = {0}, p = {0};
    for (size_t c = 0; c < s->corners.n; c++) {
        const V3 q = AT(s->at, s->corners.p[c]);
        for (int k = 0; k < 3; k++) { const float x = roundf(q.c[k] * 2e5f) + 0.f; PUSH(m, v, x); PUSH(m, p, x); }
        for (int k = 0; k < 2; k++) PUSH(m, v, roundf(AT(*uv, c).c[k] * 1e5f) + 0.f);
        PUSH(m, v, (float)mat_of(b, slots, c / 3));
    }
    *at = alike(m, &p, 3);
    Ids one = alike(m, &v, 6), which = {0}, here = {0};
    Ids first = {0};
    SIZED(m, first, one.n);
    copy(first.p, one.p, one.n * sizeof *one.p);
    for (size_t t = 0; t < one.n / 3; t++) for (uint32_t k = 1; k < 3; k++) as_one(&one, (uint32_t)t * 3, (uint32_t)t * 3 + k);
    SIZED(m, which, one.n); SIZED(m, here, one.n); SIZED(m, *of, one.n / 3);
    FILL(which, NOWHERE); FILL(here, NOWHERE);
    for (size_t t = 0; t < one.n / 3; t++) {
        const uint32_t r = root(&one, (uint32_t)t * 3);
        if (which.p[r] == NOWHERE) { which.p[r] = (uint32_t)all.n; PUSH(m, all, ((Isle){.mat = mat_of(b, slots, t), .part = b->part.n > t ? b->part.p[t] : 0, .big = (uint32_t)t})); }
        of->p[t] = which.p[r];
        Isle *l = &AT(all, which.p[r]);
        Tri q;
        for (size_t k = 0; k < 3; k++) {
            const uint32_t c = first.p[t * 3 + k];
            if (here.p[c] == NOWHERE) { here.p[c] = (uint32_t)l->is.at.n; PUSH(m, l->is.at, AT(s->at, s->corners.p[c])); PUSH(m, l->is.uv, AT(*uv, c)); }
            q.v[k] = here.p[c];
        }
        PUSH(m, l->is.tris, q); PUSH(m, l->tris, (uint32_t)t);
        const Tri3 a = review_tri(s, t);
        const V2 *u = &uv->p[t * 3];
        const double area = (double)len(cross(sub(a.p[1], a.p[0]), sub(a.p[2], a.p[0]))) / 2.;
        l->area += area;
        l->on += fabs((double)((u[1].c[0] - u[0].c[0]) * (u[2].c[1] - u[0].c[1]) - (u[2].c[0] - u[0].c[0]) * (u[1].c[1] - u[0].c[1]))) / 2.;
        const Tri3 g = review_tri(s, l->big);
        if (area * 2. > (double)len(cross(sub(g.p[1], g.p[0]), sub(g.p[2], g.p[0])))) l->big = (uint32_t)t;
    }
    for (size_t i = 0; i < all.n; i++) {
        Isle *l = &all.p[i];
        const Material *x = looks_of(b, l->mat);
        const Tri3 g = review_tri(s, l->big);
        l->mid = mul(add(add(g.p[0], g.p[1]), g.p[2]), 1.f / 3.f);
        if (x && l->area > 0. && fabsf(x->normal_map.of ? x->normal_map.by[0][0] : 1.f) < 1.001f) l->dense = (float)sqrt(l->on / l->area) * side_of(x);
    }
    return all;
}

// ---- a weave in a picture
/// Two ways it repeats in, at about a right angle to each other: how far apart its lines are, in metres, and which way they step.
/// `square`: the same angle in the picture itself, in degrees; `pulled`: how many times further the UVs pull it one way
/// than the other.
typedef struct { bool is; float step[2], way[2], share, square, pulled; } Weave2;
LIST(Weave2, Weave2s);
static Rgba seen_at(const MatLaid *l, float u, float v) {
    const float x = l->by[0][0] * u + l->by[0][1] * v + l->by[0][2], y = l->by[1][0] * u + l->by[1][1] * v + l->by[1][2];
    const size_t a = place((double)((x - floorf(x)) * (float)l->of->wide)), b = place((double)((y - floorf(y)) * (float)l->of->high));
    return picture_dot(l->of, a < l->of->wide ? a : l->of->wide - 1, b < l->of->high ? b : l->of->high - 1);
}
/// How strongly each count of waves goes across and up a window, over all of what is looked at.
static void waves(const float *v, float *power) {
    static _Thread_local float cs[WIN][2], win[WIN], re[WIN][WIN], im[WIN][WIN];
    double mid = 0.;
    for (int i = 0; i < WIN; i++) { const float a = 6.2831853f * (float)i / (float)WIN; cs[i][0] = cosf(a); cs[i][1] = sinf(a); win[i] = .5f - .5f * cosf(a); }
    for (int i = 0; i < WIN * WIN; i++) mid += (double)v[i];
    mid /= WIN * WIN;
    for (int y = 0; y < WIN; y++) for (int k = 0; k < WIN; k++) {
        float a = 0.f, b = 0.f;
        for (int x = 0; x < WIN; x++) { const float q = (v[y * WIN + x] - (float)mid) * win[x] * win[y]; a += q * cs[k * x % WIN][0]; b -= q * cs[k * x % WIN][1]; }
        re[y][k] = a; im[y][k] = b;
    }
    for (int k = 0; k < WIN; k++) for (int j = 0; j < WIN; j++) {
        float a = 0.f, b = 0.f;
        for (int y = 0; y < WIN; y++) { const float c = cs[j * y % WIN][0], s = cs[j * y % WIN][1]; a += re[y][k] * c + im[y][k] * s; b += im[y][k] * c - re[y][k] * s; }
        power[j * WIN + k] += a * a + b * b;
    }
}
static int nearest_(float x) { return (int)lrintf(x); }
static Weave2 weave_in(const float *power, float cell) {
    Weave2 o = {0};
    // The half of it that says all, each count with those beside it; what is slower than five waves is folds and dirt.
    double all = 0.;
    float best[2] = {0.f, 0.f};
    int at[2][2] = {{0}};
#define P(x, y) power[(((y) + WIN) % WIN) * WIN + ((x) + WIN) % WIN]
    for (int y = -WIN / 2 + 1; y < WIN / 2; y++) for (int x = 0; x < WIN / 2; x++) if ((x || y > 0) && x * x + y * y >= 25) all += (double)P(x, y);
    if (!(all > 0.)) return o;
    for (int pass = 0; pass < 2; pass++) for (int y = -WIN / 2 + 2; y < WIN / 2 - 1; y++) for (int x = 0; x < WIN / 2 - 1; x++) {
        const int r = x * x + y * y;
        if ((!x && y <= 0) || r < 25) continue;
        if (pass) {
            const float r0 = (float)(at[0][0] * at[0][0] + at[0][1] * at[0][1]), c = (float)(x * at[0][0] + y * at[0][1]) / sqrtf((float)r * r0);
            if (fabsf(c) > .5f || (float)r > r0 * 4.f || (float)r < r0 / 4.f) continue;
        }
        float s = 0.f;
        for (int j = -1; j < 2; j++) for (int i = -1; i < 2; i++) s += P(x + i, y + j);
        if (s > best[pass]) { best[pass] = s; at[pass][0] = x; at[pass][1] = y; }
    }
    const float a = best[0] / (float)all, b = best[1] / (float)all;
    if (!(a + b > .30f) || !(b > .08f)) return o;
    // Lines far apart, as of ripstop or of a check, have every finer count in them too: it is no thread that is so thick.
    for (int k = 0; k < 2; k++) for (int part = 2; part < 5; part++) {
        float s = 0.f;
        const int x = nearest_((float)at[k][0] / (float)part), y = nearest_((float)at[k][1] / (float)part);
        for (int j = -1; j < 2; j++) for (int i = -1; i < 2; i++) s += P(x + i, y + j);
        if (x * x + y * y >= 4 && s > best[k] * .3f) return o;
    }
    for (int k = 0; k < 2; k++) {
        double x = 0., y = 0., s = 0.;
        for (int j = -1; j < 2; j++) for (int i = -1; i < 2; i++) { const double p = (double)P(at[k][0] + i, at[k][1] + j); s += p; x += p * (at[k][0] + i); y += p * (at[k][1] + j); }
        x /= s; y /= s;
        o.step[k] = cell * (float)WIN / (float)hypot(x, y);
        o.way[k] = (float)atan2(y, x);
    }
#undef P
    o.is = true;
    o.share = a + b;
    return o;
}
/// `cell`: how wide a pixel of it is. What is laid flat is looked at in windows that lie whole within it, at most five of them; all of them have to say the same.
static Weave2 weave_of(Mem *m, const Isle *l, const FineFlat *f, const Material *x, float cell) {
    Weave2 none = {0};
    double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
    for (size_t v = 0; v < f->at.n; v++) for (int k = 0; k < 2; k++) { lo[k] = least(lo[k], (double)f->at.p[v].c[k]); hi[k] = most(hi[k], (double)f->at.p[v].c[k]); }
    const size_t wide = place((hi[0] - lo[0]) / (double)cell) + 1, high = place((hi[1] - lo[1]) / (double)cell) + 1;
    if (wide < WIN || high < WIN || wide > 8192 || high > 8192 || wide * high > (size_t)1 << 24) return none;
    V2s px = {0};
    Ids sum = {0};
    SIZED(m, px, wide * high); SIZED(m, sum, (wide + 1) * (high + 1));
    FILL(px, ((V2){{NAN, NAN}})); FILL(sum, 0);
    for (size_t t = 0; t < l->is.tris.n; t++) {
        double c[3][2], a[2] = {1e30, 1e30}, z[2] = {-1e30, -1e30};
        V2 u[3];
        for (int k = 0; k < 3; k++) { u[k] = AT(l->is.uv, l->is.tris.p[t].v[k]); for (int j = 0; j < 2; j++) { c[k][j] = ((double)AT(f->at, l->is.tris.p[t].v[k]).c[j] - lo[j]) / (double)cell; a[j] = least(a[j], c[k][j]); z[j] = most(z[j], c[k][j]); } }
        const double det = (c[1][0] - c[0][0]) * (c[2][1] - c[0][1]) - (c[2][0] - c[0][0]) * (c[1][1] - c[0][1]);
        if (!(fabs(det) > 1e-12)) continue;
        for (size_t y = place(a[1]); y <= place(z[1]) && y < high; y++) for (size_t i = place(a[0]); i <= place(z[0]) && i < wide; i++) {
            const double dx = (double)i - c[0][0], dy = (double)y - c[0][1], q = (dx * (c[2][1] - c[0][1]) - dy * (c[2][0] - c[0][0])) / det, r = (dy * (c[1][0] - c[0][0]) - dx * (c[1][1] - c[0][1])) / det;
            if (q < -1e-6 || r < -1e-6 || q + r > 1. + 1e-6) continue;
            for (int k = 0; k < 2; k++) px.p[y * wide + i].c[k] = (float)((double)u[0].c[k] + q * (double)(u[1].c[k] - u[0].c[k]) + r * (double)(u[2].c[k] - u[0].c[k]));
        }
    }
    for (size_t y = 0; y < high; y++) for (size_t i = 0; i < wide; i++) sum.p[(y + 1) * (wide + 1) + i + 1] = sum.p[y * (wide + 1) + i + 1] + sum.p[(y + 1) * (wide + 1) + i] - sum.p[y * (wide + 1) + i] + !isnan(px.p[y * wide + i].c[0]);
    Weave2s got = {0};
    size_t looked = 0;
    Floats v = {0}, power = {0};
    SIZED(m, v, WIN * WIN); SIZED(m, power, WIN * WIN);
    const size_t stepx = (wide - WIN) / 5 + 1 > WIN ? (wide - WIN) / 5 + 1 : WIN, stepy = (high - WIN) / 5 + 1 > WIN ? (high - WIN) / 5 + 1 : WIN;
    for (size_t y = 0; y + WIN <= high; y += stepy) for (size_t i = 0; i + WIN <= wide; i += stepx) {
        const uint32_t in = AT(sum, (y + WIN) * (wide + 1) + i + WIN) - AT(sum, y * (wide + 1) + i + WIN) - AT(sum, (y + WIN) * (wide + 1) + i) + AT(sum, y * (wide + 1) + i);
        if (in < WIN * WIN) continue;
        FILL(power, 0.f);
        // Its relief where it has one, else its colour: both ways a leaning goes, together.
        const MatLaid *of = x->normal_map.of ? &x->normal_map : &x->color_map;
        for (int k = 0; k < (x->normal_map.of ? 2 : 1); k++) {
            for (size_t j = 0; j < WIN * WIN; j++) {
                const V2 q = AT(px, (y + j / WIN) * wide + i + j % WIN);
                const Rgba c = seen_at(of, q.c[0], 1.f - q.c[1]);
                v.p[j] = x->normal_map.of ? (float)c.c[k] : .3f * (float)c.c[0] + .6f * (float)c.c[1] + .1f * (float)c.c[2];
            }
            waves(v.p, power.p);
        }
        Weave2 w = weave_in(power.p, cell);
        // How the picture goes over the window, from three of its corners: what steps by `k` on the thing steps by the inverse's turned one in the picture.
        const V2 o = AT(px, y * wide + i), e = AT(px, y * wide + i + WIN - 1), u = AT(px, (y + WIN - 1) * wide + i);
        const double ax = (double)(e.c[0] - o.c[0]) * (double)of->of->wide, ay = (double)(e.c[1] - o.c[1]) * (double)of->of->high, bx = (double)(u.c[0] - o.c[0]) * (double)of->of->wide, by = (double)(u.c[1] - o.c[1]) * (double)of->of->high;
        double t[2];
        for (int k = 0; k < 2; k++) { const double c = cos((double)w.way[k]), s = sin((double)w.way[k]); t[k] = atan2(ax * s - bx * c, by * c - ay * s); }
        const double sum = ax * ax + ay * ay + bx * bx + by * by, det = fabs(ax * by - ay * bx), dif = sqrt(most(sum * sum - 4. * det * det, 0.));
        w.pulled = (float)sqrt((sum + dif) / most(sum - dif, sum * 1e-6));
        w.square = (float)(fabs(remainder(t[1] - t[0], 3.141592653589793)) * 57.29577951308232);
        looked++;
        if (w.is) PUSH(m, got, w);
    }
    if (!got.n || got.n * 3 < looked * 2) return none;
    // The one in the middle of them, by its steps, and all others are like it.
    size_t best = 0, most_ = 0;
    for (size_t i = 0; i < got.n; i++) {
        size_t n = 0;
        for (size_t k = 0; k < got.n; k++) n += fabsf(got.p[k].step[0] * got.p[k].step[1] / (got.p[i].step[0] * got.p[i].step[1]) - 1.f) < .3f;
        if (n > most_) { most_ = n; best = i; }
    }
    return most_ * 4 >= got.n * 3 ? got.p[best] : none;
}
/// Whether its maker calls it cloth: a grating, a grip and a wall repeat both ways too, and knits and wool have thick threads.
static bool cloth(const char *name) {
    static const char *const IS[] = {"cloth", "fabric", "canvas", "cordura", "nylon", "cotton", "linen", "denim", "webbing", "strap", "harness", "vest", "shirt", "jacket", "trouser", "pants", "uniform", "coat", "backpack", "pouch", "textile", "sling"},
        *const NOT[] = {"knit", "wool", "sweater", "burlap", "sack", "rope", "mesh", "net", "chain", "carpet", "rug", "wicker", "straw", "blanket", "metal"};
    bool is = false;
    if (!name) return false;
    for (size_t i = 0; i < sizeof NOT / sizeof *NOT; i++) if (strcasestr(name, NOT[i])) return false;
    for (size_t i = 0; i < sizeof IS / sizeof *IS; i++) is |= strcasestr(name, IS[i]) != NULL;
    return is;
}
LIST(FineFlat, FineFlats);
typedef struct { const BodyOf *b; const Isles *all; const Ids *of; Weave2s got; FineFlats flat; } Weaving;
static void weaving(void *of, size_t from, size_t to) {
    Weaving *w = of;
    for (size_t i = from; i < to; i++) {
        const Isle *l = &AT(*w->all, AT(*w->of, i));
        const Material *x = looks_of(w->b, l->mat);
        Mem own;
        mem_open(&own);
        const FineFlat f = weft_flat(&own, &l->is, FINE_LONG, v3(0.f, 0.f, 1.f), 0.);
        if (!f.none && f.off < .3) AT(w->got, i) = weave_of(&own, l, &f, x, 1.f / l->dense);
        AT(w->flat, i) = f;
        w->flat.p[i].at = (V2s){0};
        mem_close(&own);
    }
}
static void fault(Mem *m, Faults *out, const BodyOf *b, const Isle *l, const char *check, float worth, const char *text, const char *fix) {
    PUSH(m, *out, ((Fault){.check = check, .worth = worth, .part = b->parts.n > l->part ? b->parts.p[l->part].name : b->name, .text = text, .fix = fix, .at = {true, l->mid}, .near = mostf((float)sqrt(l->area), .05f)}));
}
static const char *where(Mem *m, const BodyOf *b, const Isle *l) { return SAY("%s at (%.3f, %.3f, %.3f)", l->mat < b->mats.n ? b->mats.p[l->mat] : "it", (double)l->mid.c[0], (double)l->mid.c[1], (double)l->mid.c[2]); }
static void woven(Mem *m, const BodyOf *b, const Isles *all, unsigned threads, Faults *out) {
    Ids some = {0};
    Keyeds keys = {0}, spare = {0};
    for (size_t i = 0; i < all->n; i++) {
        const Isle *l = &all->p[i];
        const Material *x = looks_of(b, l->mat);
        // A window of it has to lie in the piece.
        if (!x || !(l->dense > 0.f) || (x->metal > .5f && !x->orm_map.of) || !(l->area > 4. * pow((double)WIN / (double)l->dense, 2.))) continue;
        if (!cloth(b->mats.p[l->mat]) && !(b->parts.n > l->part && cloth(b->parts.p[l->part].name))) continue;
        PUSH(m, keys, ((Keyed){(uint64_t)(1e15 / (1. + l->area * 1e6)), (uint32_t)i}));
    }
    sort_keyed(m, &keys, &spare, threads);
    for (size_t i = 0; i < keys.n && i < MOST_LOOKED; i++) PUSH(m, some, keys.p[i].v);
    if (!some.n) return;
    Weaving w = {.b = b, .all = all, .of = &some};
    SIZED(m, w.got, some.n); SIZED(m, w.flat, some.n);
    FILL(w.got, ((Weave2){0}));
    share(some.n, 1, threads, weaving, &w);
    // One line for each: the worst of a material stands for the rest of it.
    for (uint32_t mat = 0; mat < b->mats.n; mat++) {
        const Isle *thick = NULL, *askew = NULL;
        float mm = 0.f, off = 0.f;
        size_t n = 0, k = 0;
        bool pulled = false;
        for (size_t i = 0; i < some.n; i++) {
            const Isle *l = &all->p[some.p[i]];
            const Weave2 *g = &w.got.p[i];
            if (l->mat != mat || !g->is) continue;
            // A plain weave steps from corner to corner too: its threads are then closer than its steps, by so much.
            const float wide = sqrtf(g->step[0] * g->step[1]) / 1.4142f * 1e3f;
            const float between = fabsf(remainderf(g->way[1] - g->way[0], 3.1415927f)) * 57.29578f, a = fabsf(remainderf(g->way[0] * 57.29578f, 45.f));
            if (wide >= 2.5f && wide < 7.f && between > 75.f) { n++; if (!thick || l->area > thick->area) { thick = l; mm = wide; } }
            // Twill and herringbone have ways of their own that are not square: only what is square in the picture has been pulled askew, and only what is square on the
            // strap can lie crooked on it. Along it, or from corner to corner, at half a right angle: as a plain weave steps, and cloth cut on the bias.
            const bool pull = g->square > 80.f && g->pulled > 1.4f, crook = w.flat.p[i].strip && between > 80.f && a > 12.f;
            const float bad = pull ? g->pulled : crook ? a : 0.f;
            if (bad > 0.f) { k++; if (!askew || l->area > askew->area) { askew = l; off = bad; pulled = pull; } }
        }
        if (thick) fault(m, out, b, thick, "weave_large", 6.f + mm, SAY("%s: its weave has threads of about %.1f mm%s; cordura has .5, canvas .6, webbing .8", where(m, b, thick), (double)mm, n > 1 ? SAY(" (and in %zu more pieces)", n - 1) : ""), "lay a tile at its true size over it (fine) and leave the weave out of its own pictures");
        if (askew) fault(m, out, b, askew, "weave_askew", pulled ? 5.f + 3.f * off : 5.f + off / 5.f, pulled ? SAY("%s: its UVs pull its weave %.1f times as far one way as the other%s", where(m, b, askew), (double)off, k > 1 ? SAY(" (and in %zu more pieces)", k - 1) : "") : SAY("%s: its weave lies %.0f degrees off the way the strap runs%s", where(m, b, askew), (double)off, k > 1 ? SAY(" (and in %zu more pieces)", k - 1) : ""), "fine lays a tile straight along it, whatever its UVs do");
    }
}

// ---- a blurred piece beside a sharp one
typedef struct { uint32_t a, b; float long_; } Side;
LIST(Side, Sides);
/// Of one colour all over: there is nothing in it to be blurred.
static bool even(const BodyOf *b, const Isle *l) {
    const Material *x = looks_of(b, l->mat);
    float lo[3] = {255.f, 255.f, 255.f}, hi[3] = {0.f, 0.f, 0.f};
    if (!x || x->glass > 0.f || x->holes == HOLES_BLEND || !x->color_map.of) return true;
    for (size_t t = 0; t < l->is.tris.n; t += l->is.tris.n / 400 + 1) {
        const V2 p = AT(l->is.uv, l->is.tris.p[t].v[0]), q = AT(l->is.uv, l->is.tris.p[t].v[1]), r = AT(l->is.uv, l->is.tris.p[t].v[2]);
        const Rgba c = seen_at(&x->color_map, (p.c[0] + q.c[0] + r.c[0]) / 3.f, 1.f - (p.c[1] + q.c[1] + r.c[1]) / 3.f);
        for (int k = 0; k < 3; k++) { lo[k] = leastf(lo[k], (float)c.c[k]); hi[k] = mostf(hi[k], (float)c.c[k]); }
    }
    return hi[0] - lo[0] + hi[1] - lo[1] + hi[2] - lo[2] < 60.f;
}
static void blurred(Mem *m, const BodyOf *b, const Isles *all, const Ids *at, const Ids *of, unsigned threads, Faults *out) {
    Keyeds keys = {0}, spare = {0}, pairs = {0};
    Sides sides = {0};
    double whole_ = 0.;
    for (size_t i = 0; i < all->n; i++) whole_ += all->p[i].area;
    for (size_t t = 0; t < of->n; t++) for (size_t k = 0; k < 3; k++) {
        const uint32_t x = AT(*at, t * 3 + k), y = AT(*at, t * 3 + (k + 1) % 3);
        if (x != y) PUSH(m, keys, ((Keyed){(uint64_t)(x < y ? x : y) << 32 | (x < y ? y : x), (uint32_t)(t * 3 + k)}));
    }
    sort_keyed(m, &keys, &spare, threads);
    for (size_t i = 0; i + 1 < keys.n; i++) {
        const uint32_t s = keys.p[i].v, t = keys.p[i + 1].v, x = of->p[s / 3], y = of->p[t / 3];
        if (keys.p[i].key != keys.p[i + 1].key || x == y) continue;
        const Tri3 p = review_tri(b->mesh, s / 3), q = review_tri(b->mesh, t / 3);
        // A rim and an underside may have less: it is what goes on over the seam that is seen beside it.
        if (dot(unit(cross(sub(p.p[1], p.p[0]), sub(p.p[2], p.p[0]))), unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])))) < .8f) continue;
        PUSH(m, pairs, ((Keyed){(uint64_t)(x < y ? x : y) << 32 | (x < y ? y : x), (uint32_t)sides.n}));
        PUSH(m, sides, ((Side){x, y, len(sub(p.p[s % 3], p.p[(s + 1) % 3]))}));
    }
    spare = (Keyeds){0};
    sort_keyed(m, &pairs, &spare, threads);
    const Isle *worst = NULL, *by = NULL;
    size_t n = 0;
    for (size_t i = 0; i < pairs.n;) {
        const uint64_t key = pairs.p[i].key;
        float seam = 0.f;
        for (; i < pairs.n && pairs.p[i].key == key; i++) seam += AT(sides, pairs.p[i].v).long_;
        const Isle *x = &AT(*all, key >> 32), *y = &AT(*all, key & UINT32_MAX);
        if (x->dense > y->dense) { const Isle *z = x; x = y; y = z; }
        // Each large enough to be looked at, and the one so blurred that its pixels are seen: more than four across to one of the other's.
        if (!(x->dense > 0.f) || y->dense < 3.5f * x->dense || x->area < whole_ * .004 || y->area < whole_ * .002 || even(b, x) || (double)seam < sqrt(least(x->area, y->area)) * .4 || (double)x->dense * sqrt(whole_) > 1500.) continue;
        n++;
        if (!worst || (double)(y->dense / x->dense) * x->area > (double)(by->dense / worst->dense) * worst->area) { worst = x; by = y; }
    }
    if (worst) fault(m, out, b, worst, "texels_apart", 6.f + 4.f * log2f(by->dense / worst->dense), SAY("%s: %.0f pixels a metre, and %.0f right beside it over a seam%s: it is seen blurred", where(m, b, worst), (double)worst->dense, (double)by->dense, n > 1 ? SAY(" (and %zu more)", n - 1) : ""), "give both alike of the picture in its UVs");
}
static int by_worth(const void *a, const void *b) { const float x = ((const Fault *)a)->worth, y = ((const Fault *)b)->worth; return (x < y) - (x > y); }
Faults weft_faults(Mem *m, const BodyOf *b, unsigned threads) {
    Faults out = {0};
    Mem own;
    const Layer *l = mesh_layer(b->mesh, "uv"), *s = mesh_layer(b->mesh, "mat");
    if (!l || l->data.kind != OF_V2 || l->by != BY_CORNER || l->data.v2.n != b->mesh->corners.n || !b->mesh->corners.n || b->mesh->from.n != b->mesh->corners.n / 3 + 1) return out;
    const Ids *slots = s && s->data.kind == OF_U32 && s->by == BY_FACE && s->data.u32.n == b->mesh->corners.n / 3 ? &s->data.u32 : NULL;
    mem_open(&own);
    Ids at = {0}, of = {0};
    const Isles all = isles(&own, b, &l->data.v2, slots, &at, &of);
    Faults some = {0};
    woven(&own, b, &all, threads, &some);
    blurred(&own, b, &all, &at, &of, threads, &some);
    if (some.n > 1) qsort(some.p, some.n, sizeof *some.p, by_worth);
    for (size_t i = 0; i < some.n; i++) { Fault q = some.p[i]; q.text = ask_say(m, "%s", q.text); PUSH(m, out, q); }
    mem_close(&own);
    return out;
}
