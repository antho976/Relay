// What lies on a shape: where its UVs are stretched, doubled or outside, and whether its pictures are what they are taken for.
#include <float.h>
#include "ask/look.h"
#include "base/sort.h"
#include "probe/great.h"
#include "skin_of/skin_of.h"

#define F(...) jot_fmt(m, __VA_ARGS__)
enum { BAND = 64, MOST_SIDE = 2048 };
// From how much of what one sees of a model a fault of its UVs is one. The worst of 150 good models (c/cloud/78.md)
// have 2.1, 7.8, 0.7 and 2.8 % of these: each limit is twice that and more.
static const double LOST = .04, COARSE = .15, COARSER = .02, PULLED = .05;
typedef struct { V2 p[3]; } Flat3;
LIST(Flat3, Flat3s);
LIST(Picture, Pictures);
LIST(const char *, Whys);

/// A material as it is looked at: its triangles in the picture, the UV pieces they are in, and the pictures themselves.
typedef struct {
    Mem *m;
    const ProbeFile *f;
    const ProbeForm *s;
    const ProbeMat *mat;
    uint32_t is;
    Ids tris, chart;             // the file's triangles of this stuff; the UV piece of each
    Flat3s uv;                   // of each, in shares of the picture
    size_t charts, joined;       // how many pieces; how many times two triangles hang together in one
    Flags mirrored;              // of each chart
    Reals turned;                // of each chart: below 0 where the file's own tangents lie the other way round than its UVs
    bool plain;                  // its pictures are colours to pick from more than something painted
    size_t w, h;                 // of the grid it is all looked at on
    bool tiles;
    const Picture *maps[PROBE_KINDS];
    Ids looks;                   // of each, how many rays of those who go round it saw it (probe_seen); `shown`: of all of the model
    size_t shown;
    Flags painted;               // of each, whether its pictures show how they lie there (`painted`)
    bool known, copied;          // what is wrong with its normal picture is told; its metal is told to be its roughness
} Laid;
static double cross2(V2 a, V2 b, V2 c) { return ((double)b.c[0] - (double)a.c[0]) * ((double)c.c[1] - (double)a.c[1]) - ((double)b.c[1] - (double)a.c[1]) * ((double)c.c[0] - (double)a.c[0]); }
static Tri3 tri_at(const ProbeFile *f, uint32_t t) { Tri3 o; for (size_t k = 0; k < 3; k++) o.p[k] = AT(f->at, AT(f->tris, t).v[k]); return o; }
static V3 middle(const Tri3 *t) { return mul(add(add(t->p[0], t->p[1]), t->p[2]), 1.f / 3.f); }
static uint32_t top(Ids up, uint32_t v) { while (AT(up, v) != v) { AT(up, v) = AT(up, AT(up, v)); v = AT(up, v); } return v; }

// ---- the grid: whose each pixel is, and all sums over it, band by band
typedef struct { uint32_t tri; uint32_t many; } Twice;
LIST(Twice, Twices);
typedef struct { double aa, bb, ab; } Bent;
LIST(Bent, Bents);
typedef struct {
    Mem mem;
    size_t used, twice, seen, tilted, odd;
    uint32_t counts[4][256];     // of the light of the colour, of roughness, metal and what lies in the dark
    double flat, dark[6];
    Bents bent;                  // of each chart
    Twices twos;
} Band;
LIST(Band, Bands);
typedef struct { const Laid *l; Bands bands; } Grid;
static Rgba pixel(const Picture *p, const Laid *l, size_t x, size_t y) { return p->px[(y * p->high / l->h) * p->wide + x * p->wide / l->w]; }
static float light(Rgba c) { return (0.2126f * (float)c.c[0] + 0.7152f * (float)c.c[1] + 0.0722f * (float)c.c[2]) / 255.f; }
/// How a normal picture leans at a pixel of its own; false where it looks along the surface or behind it.
static bool lean(const Picture *p, size_t x, size_t y, float out[2]) {
    const Rgba c = p->px[y * p->wide + x];
    const float z = (float)c.c[2] / 127.5f - 1.f;
    if (z < 0.15f) return false;
    out[0] = ((float)c.c[0] / 127.5f - 1.f) / z;
    out[1] = ((float)c.c[1] / 127.5f - 1.f) / z;
    return true;
}
static void band(void *of, size_t from, size_t to) {
    const Grid *g = of;
    const Laid *l = g->l;
    Band *o = &AT(g->bands, from / BAND);
    const size_t w = l->w, rows = to - from;
    Ids owner = {0};
    mem_open(&o->mem);
    SIZED(&o->mem, owner, w * rows);
    FILL(owner, l->tiles ? 0 : PROBE_NONE);
    SIZED(&o->mem, o->bent, l->charts ? l->charts : 1);
    for (size_t t = 0; t < l->uv.n && !l->tiles; t++) {
        const Flat3 *u = &l->uv.p[t];
        double x[3], y[3];
        for (int k = 0; k < 3; k++) { x[k] = (double)u->p[k].c[0] * (double)w; y[k] = (double)u->p[k].c[1] * (double)l->h; }
        const double ylo = least(y[0], least(y[1], y[2])), yhi = most(y[0], most(y[1], y[2]));
        if (!(yhi > (double)from - 1.) || !(ylo < (double)to + 1.)) continue;
        double all = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
        if (!(fabs(all) > 1e-12)) continue;
        if (all < 0.) { double a = x[1]; x[1] = x[2]; x[2] = a; a = y[1]; y[1] = y[2]; y[2] = a; all = -all; }
        const size_t x0 = place(floor(least(x[0], least(x[1], x[2])))), x1 = place(least(ceil(most(x[0], most(x[1], x[2]))), (double)w));
        const size_t y0 = place(most(floor(ylo), (double)from)), y1 = place(least(ceil(yhi), (double)to));
        const double none = 1e-7 * all;
        for (size_t j = y0; j < y1; j++) {
            const double Y = (double)j + .5000071;
            uint32_t *row = SPAN(owner, (j - from) * w, w), two = 0;
            for (size_t i = x0; i < x1; i++) {
                const double X = (double)i + .5000131;
                if (!((x[1] - x[0]) * (Y - y[0]) - (X - x[0]) * (y[1] - y[0]) > none) || !((x[2] - x[1]) * (Y - y[1]) - (X - x[1]) * (y[2] - y[1]) > none) || !((x[0] - x[2]) * (Y - y[2]) - (X - x[2]) * (y[0] - y[2]) > none)) continue;
                if (row[i] == PROBE_NONE) row[i] = (uint32_t)t; else two++;
            }
            if (!two) continue;
            o->twice += two;
            if (o->twos.n && o->twos.p[o->twos.n - 1].tri == t) o->twos.p[o->twos.n - 1].many += two;
            else if (o->twos.n < 20000) PUSH(&o->mem, o->twos, ((Twice){(uint32_t)t, two}));
        }
    }
    const Picture *color = l->maps[PROBE_COLOR], *rough = l->maps[PROBE_ROUGH], *dark = l->maps[PROBE_DARK], *bump = l->maps[PROBE_NORMAL];
    for (size_t j = 0; j < rows; j++) for (size_t i = 0; i < w; i++) {
        const uint32_t t = owner.p[j * w + i];
        if (t == PROBE_NONE) continue;
        o->used++;
        const size_t y = from + j;
        if (color && !((i ^ y) & 1)) {
            const Rgba c = pixel(color, l, i, y);
            const float a = light(c);
            o->counts[0][(size_t)(a * 255.f)]++;
            if (dark) {
                const double d = (double)pixel(dark, l, i, y).c[0] / 255., b = (double)a;
                o->dark[0] += 1.; o->dark[1] += d; o->dark[2] += b; o->dark[3] += d * d; o->dark[4] += b * b; o->dark[5] += b * d;
            }
        }
        if (rough) { const Rgba c = pixel(rough, l, i, y); o->counts[1][c.c[1]]++; o->counts[2][c.c[2]]++; }
        if (dark) o->counts[3][pixel(dark, l, i, y).c[0]]++;
        if (!bump) continue;
        const Rgba c = pixel(bump, l, i, y);
        const float nx = (float)c.c[0] / 127.5f - 1.f, ny = (float)c.c[1] / 127.5f - 1.f, nz = (float)c.c[2] / 127.5f - 1.f, long_ = sqrtf(nx * nx + ny * ny + nz * nz);
        o->seen++;
        o->tilted += nz < 0.1f * long_;
        o->odd += fabsf(long_ - 1.f) > 0.25f;
        o->flat += (double)(nx * nx + ny * ny);
        // A true normal picture is the slope of some height. How its slope across changes downward is then how its slope down changes across, but for the
        // sign that says which way green points; and that in every piece of the UVs by itself, however it is turned or mirrored.
        const uint32_t own = l->chart.n ? l->chart.p[t] : 0;
        if (!j || j + 1 >= rows || !i || i + 1 >= w) continue;
        bool same = true;
        for (int k = 0; k < 4 && same && !l->tiles; k++) {
            const uint32_t n = owner.p[k == 0 ? (j - 1) * w + i : k == 1 ? (j + 1) * w + i : k == 2 ? j * w + i - 1 : j * w + i + 1];
            same = n != PROBE_NONE && l->chart.p[n] == own;
        }
        const size_t px = i * bump->wide / w, py = y * bump->high / l->h;
        float up[2], down[2], left[2], right[2];
        if (!same || !px || !py || px + 1 >= bump->wide || py + 1 >= bump->high) continue;
        if (!lean(bump, px, py - 1, up) || !lean(bump, px, py + 1, down) || !lean(bump, px - 1, py, left) || !lean(bump, px + 1, py, right)) continue;
        const double a = (double)(down[0] - up[0]), b = (double)(right[1] - left[1]);
        Bent *x = &AT(o->bent, own);
        x->aa += a * a; x->bb += b * b; x->ab += a * b;
    }
}

// ---- its triangles in the picture, and which hang together there
static V2 laid(const ProbeTex *t, V2 u) {
    const double c = cos(t->turn), s = sin(t->turn), x = (double)u.c[0] * t->size[0], y = (double)u.c[1] * t->size[1];
    return (V2){{(float)(c * x + s * y + t->by[0]), (float)(c * y - s * x + t->by[1])}};
}
static const ProbeTex *first_of(const ProbeMat *mat) { for (int k = 0; mat && k < PROBE_KINDS; k++) if (mat->tex[k].image != PROBE_NONE) return &mat->tex[k]; return NULL; }
static bool alike(V2 a, V2 b) { return fabsf(a.c[0] - b.c[0]) < 2e-5f && fabsf(a.c[1] - b.c[1]) < 2e-5f; }
static double pieces(Laid *l, const Ids *mine) {
    Mem *m = l->m;
    const EdgeMap *e = &l->s->edges;
    const Mesh *s = &l->s->mesh;
    Ids up = {0}, of = {0};
    double seams = 0.;
    SIZED(m, up, l->tris.n);
    for (size_t i = 0; i < up.n; i++) up.p[i] = (uint32_t)i;
    for (size_t i = 0; i < e->ends.n; i++) {
        const uint32_t from = AT(e->start, i), n = AT(e->start, i + 1) - from;
        uint32_t was = PROBE_NONE;
        V2 a[2] = {0};
        bool torn = false;
        for (uint32_t k = 0; n > 1 && k < n; k++) {
            const uint32_t c = AT(e->corners, from + k), face = c / 3, own = AT(*mine, AT(l->s->tri, face));
            if (own == PROBE_NONE) continue;
            const uint32_t x = c % 3, y = (x + 1) % 3;
            const bool ahead = AT(s->corners, c) == e->ends.p[i].v[0];
            const V2 p = AT(l->uv, own).p[ahead ? x : y], q = AT(l->uv, own).p[ahead ? y : x];
            if (was != PROBE_NONE) {
                if (alike(a[0], p) && alike(a[1], q)) { l->joined++; const uint32_t r = top(up, was), t = top(up, own); if (r != t) AT(up, r < t ? t : r) = r < t ? r : t; }
                else torn = true;
            }
            was = own;
            a[0] = p; a[1] = q;
        }
        if (torn) seams += (double)len(sub(AT(s->at, e->ends.p[i].v[0]), AT(s->at, e->ends.p[i].v[1])));
    }
    SIZED(m, of, l->tris.n);
    SIZED(m, l->chart, l->tris.n);
    FILL(of, PROBE_NONE);
    Reals way = {0};
    for (size_t i = 0; i < l->tris.n; i++) {
        const uint32_t r = top(up, (uint32_t)i);
        if (AT(of, r) == PROBE_NONE) { of.p[r] = (uint32_t)l->charts++; PUSH(m, way, 0.); PUSH(m, l->turned, 0.); }
        const uint32_t c = l->chart.p[i] = of.p[r];
        const Flat3 *u = &l->uv.p[i];
        way.p[c] += cross2(u->p[0], u->p[1], u->p[2]);
        // The file's own tangents, where it has any, are what a game goes by.
        const uint32_t t = l->tris.p[i];
        if (!AT(l->f->parts, AT(l->f->part, t)).has_tan) continue;
        const Tri3 p = tri_at(l->f, t);
        const V3 b = sub(p.p[1], p.p[0]), d = sub(p.p[2], p.p[0]);
        const float du1 = u->p[1].c[0] - u->p[0].c[0], dv1 = u->p[1].c[1] - u->p[0].c[1], du2 = u->p[2].c[0] - u->p[0].c[0], dv2 = u->p[2].c[1] - u->p[0].c[1], det = du1 * dv2 - du2 * dv1;
        if (det == 0.f) continue;
        const V3 along = mul(sub(mul(b, dv2), mul(d, dv1)), 1.f / det), down = mul(sub(mul(d, du1), mul(b, du2)), 1.f / det);
        for (int k = 0; k < 3; k++) {
            const uint32_t v = AT(l->f->tris, t).v[k];
            const V3 g = AT(l->f->tan, v), third = mul(cross(AT(l->f->way, v), g), len(g) > 1.5f ? -1.f : 1.f);
            const float much = dot(g, along) * -dot(third, down);
            l->turned.p[c] += much > 0.f ? fabs((double)det) : much < 0.f ? -fabs((double)det) : 0.;
        }
    }
    for (size_t c = 0; c < way.n; c++) PUSH(m, l->mirrored, AT(way, c) > 0.);
    return seams;
}

static void tell(Mem *m, ProbeFinds *out, const char *check, bool error, const char *message, const char *fix, ProbeSpots at, const char *unit) { PUSH(m, *out, ((ProbeFind){check, error, message, fix, at, unit, false, {{0}, {0}, 0.f}})); }
/// What was told last is told to who asks for it alone, unless it is `loud`.
/// Strips of hair, fur, leaves and grass: cut out of cards, hundreds of them, each of a few triangles, or long and narrow. A narrow one has nearly as many points as triangles, a broad piece
/// half as many: its points are 2 a triangle and one, less one wherever two triangles hang together.
static bool strips(const Laid *l) { return l->mat && l->mat->cut && l->charts > 100 && (l->tris.n <= 12 * l->charts || (l->tris.n <= 200 * l->charts && 3 * (l->charts + 2 * l->tris.n) >= 2 * l->tris.n + 3 * l->joined)); }
static void hush(ProbeFinds *out, bool loud) { AT(*out, out->n - 1).quiet = !loud; }
/// For pictures: the faces of what was told last.
static void faced(const ProbeFile *f, float reach, ProbeFinds *out, Tri3s faces) { if (f->marked) AT(*out, out->n - 1).marks = (ProbeMarks){faces, {0}, reach}; }
#define FACE(l_, t) do { if (f->marked) PUSH(m, l_, t); } while (0)
static const char *per_cent(Mem *m, double x) { x *= 100.; return x >= 10. ? F("%.0f %%", x) : F("%.2g %%", x); }

static float shade_at(const Picture *p, double x, double y) {
    x -= floor(x / (double)p->wide) * (double)p->wide; y -= floor(y / (double)p->high) * (double)p->high;
    const size_t X = place(x), Y = place(y);
    const Rgba c = p->px[(Y < p->high ? Y : p->high - 1) * p->wide + (X < p->wide ? X : p->wide - 1)];
    return .3f * (float)c.c[0] + .6f * (float)c.c[1] + .1f * (float)c.c[2];
}
/// Whether something is painted on a triangle that shows how its picture lies there: more than one colour, and more than one running evenly into another, as in
/// the palettes of soft swatches much of what is sold in packs is coloured from. Looked at in some places of it, more where it covers more pixels.
static bool painted(const Laid *l, const Flat3 *u) {
    enum { MOST = 12, ALL = (MOST + 1) * (MOST + 2) / 2, SMALL = 64 };
    static const float BY[3] = {12.f, 26.f, 16.f};       // of 255: what one tells apart in a colour, in roughness, in how a bump leans
    static const ProbeKind OF[3] = {PROBE_COLOR, PROBE_ROUGH, PROBE_NORMAL};
    for (int k = 0; k < 3; k++) {
        const Picture *p = l->maps[SPOT(OF, k)];
        if (!p || (p->wide <= SMALL && p->high <= SMALL)) continue;
        float far = 0.f, v[3][ALL], x[2][ALL];
        for (int i = 0; i < 3; i++) far = mostf(far, hypotf((u->p[i].c[0] - u->p[(i + 1) % 3].c[0]) * (float)p->wide, (u->p[i].c[1] - u->p[(i + 1) % 3].c[1]) * (float)p->high));
        const int n = 2 + (int)leastf(far / 3.f, (float)(MOST - 2));
        int many = 0;
        for (int i = 0; i <= n; i++) for (int j = 0; i + j <= n; j++, many++) {
            // A little inside its corners: what lies past them is another's.
            const float a = ((float)i + .1f) / ((float)n + .3f), b = ((float)j + .1f) / ((float)n + .3f), c = 1.f - a - b;
            float at[2];
            for (int q = 0; q < 2; q++) { at[q] = a * u->p[0].c[q] + b * u->p[1].c[q] + c * u->p[2].c[q]; at[q] -= floorf(at[q]); }
            const size_t X = place((double)(at[0] * (float)p->wide)), Y = place((double)(at[1] * (float)p->high));
            const Rgba is = p->px[(Y < p->high ? Y : p->high - 1) * p->wide + (X < p->wide ? X : p->wide - 1)];
            for (int q = 0; q < 3; q++) v[q][many] = (float)is.c[q];
            x[0][many] = a;
            x[1][many] = b;
        }
        for (int q = k == 1 ? 1 : 0; q < 3; q++) {
            // What is left of it when what runs evenly over the triangle is taken away.
            float mean = 0.f, mid[2] = {0.f, 0.f}, aa = 0.f, ab = 0.f, bb = 0.f, va = 0.f, vb = 0.f, lo = FLT_MAX, hi = -FLT_MAX;
            for (int i = 0; i < many; i++) { mean += v[q][i] / (float)many; mid[0] += x[0][i] / (float)many; mid[1] += x[1][i] / (float)many; }
            for (int i = 0; i < many; i++) {
                const float a = x[0][i] - mid[0], b = x[1][i] - mid[1], d = v[q][i] - mean;
                aa += a * a; ab += a * b; bb += b * b; va += a * d; vb += b * d;
            }
            const float det = aa * bb - ab * ab, by = det > 0.f ? (va * bb - vb * ab) / det : 0.f, on = det > 0.f ? (vb * aa - va * ab) / det : 0.f;
            for (int i = 0; i < many; i++) { const float d = v[q][i] - by * x[0][i] - on * x[1][i]; lo = leastf(lo, d); hi = mostf(hi, d); }
            if (hi - lo > SPOT(BY, k)) return true;
        }
    }
    return false;
}
/// How much fine detail there is on a triangle along a way in its picture and across it: how the light and dark there bends from one pixel to those two beside it.
/// What was painted for how a face is stretched has the more of it along the way it is stretched, what was laid on it without a thought has as much both ways.
static void detail(const Laid *l, const Flat3 *u, double turn, double much, double sum[2]) {
    enum { N = 5 };
    static const ProbeKind OF[2] = {PROBE_COLOR, PROBE_NORMAL};
    const double c = cos(turn), s = sin(turn);
    for (int k = 0; k < 2; k++) {
        const Picture *p = l->maps[SPOT(OF, k)];
        if (!p) continue;
        for (int i = 0; i < N; i++) for (int j = 0; i + j < N; j++) {
            const float a = ((float)i + .33f) / (float)N, b = ((float)j + .33f) / (float)N;
            double at[2], bent[2];
            for (int q = 0; q < 2; q++) at[q] = (double)(a * u->p[0].c[q] + b * u->p[1].c[q] + (1.f - a - b) * u->p[2].c[q]) * (double)(q ? p->high : p->wide);
            const float mid = shade_at(p, at[0], at[1]);
            for (int q = 0; q < 2; q++) {
                const double x = 2. * (q ? -s : c), y = 2. * (q ? c : s);
                bent[q] = (double)fabsf(shade_at(p, at[0] + x, at[1] + y) + shade_at(p, at[0] - x, at[1] - y) - 2.f * mid);
                if (bent[q] > 3.) sum[q] += much * bent[q] * bent[q];
            }
        }
    }
}
/// How finely and how evenly the picture lies on the surface.
static void spread(Laid *l, const char *of, ProbeSkin *o, ProbeFinds *out) {
    Mem *m = l->m;
    const ProbeFile *f = l->f;
    LIST(double, Much);
    Much area = {0};
    Floats ratio = {0};
    Ids across = {0};
    Keyeds keyed = {0}, spare = {0};
    ProbeSpots lost = {0}, coarse = {0}, pulled = {0}, outside = {0};
    Tri3s lost_ = {0}, coarse_ = {0}, pulled_ = {0}, outside_ = {0};
    double all = 0., beyond = 0., low = 0., far = 0., by[3] = {0., 0., 0.};
    const double px = (double)o->wide * (double)o->high;
    // As many looks as fell on it, of those who go round the model: on all of it, on what is painted, on what has no place in the picture, on what is coarse.
    size_t looks = 0, shown = 0, gone = 0, few[2] = {0, 0};
    double fine[2] = {0., 0.};
    for (size_t i = 0; i < l->tris.n; i++) {
        const uint32_t t = l->tris.p[i];
        const Tri3 p = tri_at(f, t);
        const Flat3 *u = &l->uv.p[i];
        const V3 b = sub(p.p[1], p.p[0]), d = sub(p.p[2], p.p[0]);
        PUSH(m, l->painted, painted(l, u));
        looks += l->looks.p[t];
        shown += l->painted.p[i] ? l->looks.p[t] : 0;
        const double a = dlen(dcross(wide(b), wide(d))) / 2., det = cross2(u->p[0], u->p[1], u->p[2]);
        ProbeSpot at = {middle(&p), (float)a, 1, f->part.p[t], NULL};
        PUSH(m, area, a);
        PUSH(m, ratio, 1.f);
        PUSH(m, across, 3);
        if (!(a > 1e-12)) continue;
        all += a;
        if (!l->tiles) {
            bool past = false;
            for (int k = 0; k < 3; k++) for (int c = 0; c < 2; c++) past |= u->p[k].c[c] < -1e-4f || u->p[k].c[c] > 1.f + 1e-4f;
            if (past) { beyond += a; PUSH(m, outside, at); FACE(outside_, p); }
        }
        if (fabs(det) / 2. < 1e-14) { gone += l->looks.p[t]; PUSH(m, lost, at); FACE(lost_, p); continue; }
        PUSH(m, keyed, ((Keyed){(uint64_t)(uint32_t)rank((float)sqrt(fabs(det) / 2. * px / a)), (uint32_t)i}));
        // How far a pixel goes on the surface to its right and down, and so the longest and shortest way across it.
        const double du1 = (double)(u->p[1].c[0] - u->p[0].c[0]), dv1 = (double)(u->p[1].c[1] - u->p[0].c[1]), du2 = (double)(u->p[2].c[0] - u->p[0].c[0]), dv2 = (double)(u->p[2].c[1] - u->p[0].c[1]);
        const D3 right = dmul(dsub(dmul(wide(b), dv2), dmul(wide(d), dv1)), 1. / det / (double)o->wide), down = dmul(dsub(dmul(wide(d), du1), dmul(wide(b), du2)), 1. / det / (double)o->high);
        const double E = ddot(right, right), M = ddot(right, down), G = ddot(down, down), h = sqrt((E - G) * (E - G) + 4. * M * M);
        ratio.p[i] = (float)sqrt((E + G + h) / most(E + G - h, 1e-30));
        if (!(ratio.p[i] > 1.35f)) continue;
        const double turn = .5 * atan2(2. * M, E - G);
        const D3 way = dadd(dmul(right, cos(turn)), dmul(down, sin(turn)));
        if (l->painted.p[i]) detail(l, u, turn, (double)l->looks.p[t], fine);
        across.p[i] = 0;
        for (uint32_t k = 1; k < 3; k++) if (fabs(way.c[k]) > fabs(way.c[across.p[i]])) across.p[i] = k;
        by[across.p[i]] += a;
        far += a;
        at.much = (float)a * ratio.p[i];
        PUSH(m, pulled, at);
        FACE(pulled_, p);
    }
    if (keyed.n) sort_keyed(m, &keyed, &spare, 1);
    double sum = 0., whole_ = 0.;
    for (size_t i = 0; i < keyed.n; i++) whole_ += area.p[keyed.p[i].v];
    static const double AT_[3] = {.05, .5, .95};
    for (size_t i = 0, k = 0; i < keyed.n; i++) {
        sum += area.p[keyed.p[i].v];
        float x;
        const uint32_t bits = (uint32_t)keyed.p[i].key;
        memcpy(&x, &bits, 4);
        while (k < 3 && sum >= AT_[k] * whole_) o->texel[k++] = (double)x;
    }
    // Ratios by the share of the surface, so that one sliver says nothing.
    Keyeds r = {0};
    for (size_t i = 0; i < ratio.n; i++) if (ratio.p[i] > 1.35f) PUSH(m, r, ((Keyed){(uint64_t)(uint32_t)rank(ratio.p[i]), (uint32_t)i}));
    if (r.n) sort_keyed(m, &r, &spare, 1);
    sum = 0.;
    o->worst = 1.f;
    for (size_t i = r.n; i-- > 0;) { sum += area.p[r.p[i].v]; o->worst = ratio.p[r.p[i].v]; if (sum > .002 * all) break; }
    if (sum <= .002 * all) o->worst = 1.f;
    o->area = all;
    o->stretched = all > 0. ? far / all : 0.;
    for (size_t i = 0; i < keyed.n; i++) {
        float x;
        const uint32_t bits = (uint32_t)keyed.p[i].key;
        memcpy(&x, &bits, 4);
        if ((double)x >= o->texel[1] * .5) break;
        const uint32_t t = keyed.p[i].v;
        const Tri3 p = tri_at(f, l->tris.p[t]);
        low += area.p[t];
        // Where nothing fine is painted, as on a swatch that is darker below, fewer pixels show nothing.
        double here[2] = {0., 0.};
        if (l->painted.p[t]) detail(l, &l->uv.p[t], 0., 1., here);
        const size_t seen = here[0] + here[1] > 0. ? l->looks.p[l->tris.p[t]] : 0;
        few[0] += seen;
        few[1] += (double)x < o->texel[1] / 3. ? seen : 0;
        PUSH(m, coarse, ((ProbeSpot){middle(&p), (float)area.p[t], 1, f->part.p[l->tris.p[t]], NULL}));
        FACE(coarse_, p);
    }
    const float reach = l->s->big * 0.08f;
    const double all_ = most((double)l->shown, 1.);
    l->plain = shown * 2 <= looks;
    // One pixel's colour is all a face needs where the picture is one of colours to pick from: only among painted ones it stands out.
    if (lost.n) {
        const ProbeSpots g = probe_grouped(m, &lost, reach);
        tell(m, out, "uv_lost", false, F("%s%zu triangles have no place in the picture: %s", of, lost.n, probe_where(m, f, &g, 3, NULL)), "give them UVs with an area: they show one pixel's colour", g, "m2");
        faced(f, reach, out, lost_);
        hush(out, !l->plain && (double)gone > LOST * all_);
    }
    if (beyond > 0. && all > 0.) {
        const ProbeSpots g = probe_grouped(m, &outside, reach);
        tell(m, out, "uv_outside", false, F("%sthe UVs of %s of the surface lie outside 0..1: %s", of, per_cent(m, beyond / all), probe_where(m, f, &g, 3, NULL)), "move them inside: past the edge the picture begins again, on what was painted for something else", g, "m2");
        faced(f, reach, out, outside_);
        hush(out, false);
    }
    if (all > 0. && low > .02 * all) {
        const ProbeSpots g = probe_grouped(m, &coarse, reach);
        tell(m, out, "texels_uneven", false, F("%s%s of the surface has less than half the usual %.0f pixels a metre: %s", of, per_cent(m, low / all), o->texel[1], probe_where(m, f, &g, 3, NULL)), "larger UV pieces there", g, "m2");
        faced(f, reach, out, coarse_);
        hush(out, !strips(l) && ((double)few[0] > COARSE * all_ || (double)few[1] > COARSER * all_));
    }
    if (o->stretched > .05 || (o->worst > 3.f && o->stretched > .005)) {
        // By how much less it is stretched than its UVs say, for what was painted on it in time for that.
        const double by_ = fine[0] > 0. ? least(sqrt(fine[1] / fine[0]), 1.) : 0.;
        size_t seen = 0;
        for (size_t i = 0; i < ratio.n; i++) if (l->painted.p[i] && (double)ratio.p[i] * by_ > 3.) seen += l->looks.p[l->tris.p[i]];
        const ProbeSpots g = probe_grouped(m, &pulled, reach);
        const int k = by[0] >= by[1] && by[0] >= by[2] ? 0 : by[1] >= by[2] ? 1 : 2;
        tell(m, out, "uv_stretch", false, F("%sstretched more than 1.35 to 1 on %s of the surface, up to %.2g to 1, mostly along %c: %s", of, per_cent(m, o->stretched), (double)o->worst, "xyz"[k], probe_where(m, f, &g, 3, NULL)), F("cut its UVs so that %c has as many pixels a metre as the rest", "xyz"[k]), g, "m2 x stretch");
        faced(f, reach, out, pulled_);
        // Strands painted along strips bear it, and it saves pixels. So does every grain that runs the long way of its pixels, wood above all: what hardly changes
        // along it loses nothing there, and is the finer across (skin_of/streaks.c asks for just that).
        hush(out, !strips(l) && fine[0] * 3. >= fine[1] && (double)seen > PULLED * all_);
    }
}

// ---- what the sums say
static double between(const uint32_t *l, int from, int to) { double all = 0., in = 0.; for (int i = 0; i < 256; i++) { all += (double)l[i]; if (i >= from && i <= to) in += (double)l[i]; } return all > 0. ? in / all : 0.; }
/// Of a picture's metal how much is one broad number about a half, where most of what is metal at all is that; 0: it is not so. The rims of what is painted, dust, rust and
/// wear lie between too, but beside true metal, or strewn over all numbers.
static double half_metal(const uint32_t *l, double by, double *is) {
    double all = 0., any = 0., half = 0., best = 0., v[256] = {0.};
    for (int i = 0; i < 256; i++) { const double at = (double)i * least(by, 1.); all += (double)l[i]; if (at >= 38.) any += (double)l[i]; if (at >= 64. && at < 192.) { half += (double)l[i]; v[(int)at] += (double)l[i]; } }
    if (!(any > .05 * all) || half < .7 * any) return 0.;
    for (int i = 77; i <= 168; i++) { double in = 0.; for (int k = 0; k < 24; k++) in += v[i + k]; if (in > best) { best = in; *is = ((double)i + 11.5) / 255.; } }
    if (best < .6 * half) return 0.;
    // Its own middle, not the window's.
    double sum = 0.;
    const int from = (int)lround(*is * 255. - 11.5);
    for (int k = 0; k < 24; k++) sum += v[from + k] * (double)(from + k);
    *is = sum / best / 255.;
    return best / all;
}
/// How light, 0 to 255 as a screen has it, its colour picture is where its metal is about `at`; 0 where it has none.
static double light_of(const Laid *l, double at) {
    const Picture *c = l->maps[PROBE_COLOR], *p = l->maps[PROBE_ROUGH];
    if (!c || !p || !c->wide || !c->high) return 0.;
    double sum = 0., n = 0.;
    const double is = at * 255. / most(least((double)l->mat->metal, 1.), 1e-3);
    for (size_t i = 0; i < p->wide * p->high; i++) {
        if (fabs((double)p->px[i].c[2] - is) > 12.) continue;
        const Rgba q = c->px[(i / p->wide) * c->high / p->high * c->wide + (i % p->wide) * c->wide / p->wide];
        sum += .2126 * (double)q.c[0] + .7152 * (double)q.c[1] + .0722 * (double)q.c[2];
        n += 1.;
    }
    return n > 0. ? sum / n : 0.;
}
static const Picture *dark_of(const Laid *l) { return l->maps[PROBE_DARK]; }
/// Whether a picture is the same all over, but for `by` of 255, in the channels `from` to `to`.
static bool evenly(const Picture *p, int from, int to, int by) {
    int lo[4] = {255, 255, 255, 255}, hi[4] = {0, 0, 0, 0};
    for (size_t i = 0; i < p->wide * p->high; i++) for (int c = from; c <= to; c++) {
        const int v = p->px[i].c[c];
        lo[c] = v < lo[c] ? v : lo[c];
        hi[c] = v > hi[c] ? v : hi[c];
        if (hi[c] - lo[c] > by) return false;
    }
    return true;
}
static void pictures(Laid *l, const char *of, Grid *g, ProbeSkin *o, ProbeFinds *out) {
    Mem *m = l->m;
    Band *all = &AT(g->bands, 0);
    const ProbeFile *f = l->f;
    const float reach = l->s->big * 0.08f;
    ProbeSpots twos = {0};
    Tri3s twos_ = {0};
    for (size_t i = 0; i < g->bands.n; i++) {
        Band *b = &g->bands.p[i];
        for (size_t k = 0; k < b->twos.n; k++) { const Tri3 p = tri_at(l->f, AT(l->tris, b->twos.p[k].tri)); PUSH(m, twos, ((ProbeSpot){middle(&p), (float)b->twos.p[k].many, 1, AT(l->f->part, l->tris.p[b->twos.p[k].tri]), NULL})); FACE(twos_, p); }
        if (!i) continue;
        all->used += b->used; all->twice += b->twice; all->seen += b->seen; all->tilted += b->tilted; all->odd += b->odd; all->flat += b->flat;
        for (int k = 0; k < 4; k++) for (int v = 0; v < 256; v++) all->counts[k][v] += b->counts[k][v];
        for (int k = 0; k < 6; k++) all->dark[k] += b->dark[k];
        for (size_t c = 0; c < all->bent.n; c++) { Bent *x = &all->bent.p[c]; const Bent *y = &AT(b->bent, c); x->aa += y->aa; x->bb += y->bb; x->ab += y->ab; }
    }
    if (!l->tiles) {
        o->used = (double)all->used / (double)(l->w * l->h);
        o->twice = all->used ? (double)all->twice / (double)all->used : 0.;
        if ((double)all->twice > most((double)all->used * 1e-3, 16.)) {
            const ProbeSpots at = probe_grouped(m, &twos, l->s->big * 0.08f);
            tell(m, out, "uv_overlap", false, F("%s%s of the pixels in use lie under two faces: %s", of, per_cent(m, least(o->twice, 1.)), probe_where(m, l->f, &at, 3, NULL)), "fine for copies meant to look alike; else paint on one shows on both: lay each face by itself", at, "pixels");
            faced(f, reach, out, twos_);
            // Nearly every good model has copies, halves and turned faces share a place on purpose, and what was a mistake looks the same.
            hush(out, false);
        }
    }
    const ProbeSpots none = {0};
    // Of a picture of colours to pick from one model needs little, and others share it.
    if (!l->tiles && !l->plain && !strips(l) && o->wide * o->high >= 512 * 512 && o->used < .25) tell(m, out, "uv_waste", false, F("%sonly %.0f %% of its %zux%zu picture is used, for %.0f pixels a metre", of, o->used * 100., o->wide, o->high, o->texel[1]), F("lay its UVs larger and closer: well laid they fill 60 %% or more, here %.0f pixels a metre, or as many from a picture half as wide", o->texel[1] * sqrt(.65 / most(o->used, 1e-3))), none, NULL);
    if (l->maps[PROBE_NORMAL] && all->seen) {
        const double seen = (double)all->seen;
        if (evenly(l->maps[PROBE_NORMAL], 0, 2, 3)) tell(m, out, "normal_flat", false, F("%sits normal picture is flat: it does nothing", of), "bake the detail into it, or leave it out", none, NULL);
        else if (!l->known && ((double)all->tilted > .1 * seen || (double)all->odd > .15 * seen)) tell(m, out, "normal_broken", false, F("%s%s of its normal picture leans along the surface or behind it, %s is no direction (not one long)", of, per_cent(m, (double)all->tilted / seen), per_cent(m, (double)all->odd / seen)), "bake it as data and not as sRGB, with the rays' cage around the shape", none, NULL);
        // Which way it bends, of the pieces that lie as they are and of those that lie mirrored: -1 as glTF has it, 1 the other way. What is wrong with that skin_of/relief.c tells.
        Bent sum[2] = {{0., 0., 0.}, {0., 0., 0.}};
        for (size_t c = 0; c < all->bent.n; c++) {
            const Bent *x = &all->bent.p[c];
            const bool mirrored = c < l->mirrored.n && l->mirrored.p[c], back = c < l->turned.n && l->turned.p[c] < 0.;
            sum[mirrored].aa += x->aa; sum[mirrored].bb += x->bb; sum[mirrored].ab += back ? -x->ab : x->ab;
        }
        double way[2];
        for (int k = 0; k < 2; k++) way[k] = sum[k].aa > 0. && sum[k].bb > 0. ? sum[k].ab / sqrt(sum[k].aa * sum[k].bb) : 0.;
        o->bends[0] = way[0];
        o->bends[1] = way[1];
    }
    // One number says as much as a picture that is the same all over; not of one that others need, as that of the hollows may be the same.
    if (l->maps[PROBE_ROUGH] && all->used) {
        const double half = between(all->counts[2], 50, 205);
        const Picture *p = l->maps[PROBE_ROUGH];
        if (p != dark_of(l) && p->wide > 32 && evenly(p, 1, 2, 3)) tell(m, out, "rough_flat", false, F("%sits roughness is %.2g all over, and its metal %.2g: the picture does nothing", of, (double)p->px[0].c[1] / 255. * (double)l->mat->rough, (double)p->px[0].c[2] / 255. * (double)l->mat->metal), "say both by roughnessFactor and metallicFactor and leave it out; or rubbed edges and touched places smoother, dust and hollows rougher", none, NULL);
        double at = 0.;
        const double even = l->copied ? 0. : half_metal(all->counts[2], (double)l->mat->metal, &at);
        if (even > 0.) {
            // Metal has nothing but its colour to shine with: one painted as dark as paint is goes black at 1, and its maker takes the metal back.
            const double light = light_of(l, at);
            tell(m, out, "metal_half", false, F("%s%s of it has a metal of about %.2g: neither metal nor not, which looks like plastic", of, per_cent(m, even), at),
                F("metal 1 where bare metal shows and 0 elsewhere; wear, dirt and age by roughness and colour%s", light > 1. && light < 135. ? F(". Too dark so? Its colour there is %.0f of 255, and clean iron has about 195, dull worn steel 150: lighten that, and leave the metal at 1", light) : ""), none, NULL);
        } else if (half > .15 && l->mat->metal > .5f && !l->copied) { tell(m, out, "metal_half", false, F("%s%s of its metal picture lies between 0.2 and 0.8: neither metal nor not", of, per_cent(m, half)), "0 or 1 for each stuff; only a thin border or dust lies between", none, NULL); hush(out, false); }
    }
    if (l->maps[PROBE_COLOR] && all->used) {
        // (One of a few pixels costs nothing: a number that some writer puts down so.)
        if (l->maps[PROBE_COLOR]->wide > 32 && evenly(l->maps[PROBE_COLOR], 0, 3, 3)) tell(m, out, "color_flat", false, F("%sits colour picture is one colour", of), "paint it, or say it with baseColorFactor and leave the picture out", none, NULL);
        const double *d = all->dark, n = most(d[0], 1.), va = d[3] / n - d[1] / n * d[1] / n, vb = d[4] / n - d[2] / n * d[2] / n, c = va > 1e-4 && vb > 1e-4 ? (d[5] / n - d[1] / n * d[2] / n) / sqrt(va * vb) : 0.;
        o->shade = c;
        // Hair is dark at its root in its colour too: that is the hair, and not its shade.
        if (strips(l)) return;
        if (c > .97) tell(m, out, "dark_painted", false, F("%sits occlusion picture is its colour in grey: what is dark by itself is darkened twice", of), "bake which hollows the light does not reach, or leave it out", none, NULL);
        else if (c > .85) tell(m, out, "dark_painted", false, F("%sits colour is dark where its occlusion picture is (they go together to %.2g of 1): the hollows are darkened twice", of, c), "leave the shade to the occlusion picture; only dirt belongs in the colour", none, NULL);
    }
}

// ---- what a stuff is laid out as
static const char *const CALLED[PROBE_KINDS] = {"colour", "roughness and metal", "normal", "occlusion", "glow"};
static void no_picture(Mem *m, const char *of, int kind, const char *why, ProbeFinds *out) {
    const ProbeSpots none = {0};
    tell(m, out, "picture", true, F("%sits %s picture cannot be read: %s", of, SPOT(CALLED, kind), why ? why : "it is not in the file"), "write it into the .glb as PNG, JPEG or WebP", none, NULL);
}
static void no_uv(Mem *m, const ProbeFile *f, const char *of, const ProbeSpots *without, ProbeFinds *out) {
    tell(m, out, "uv", true, F("%s%zu part%s no UVs, so no picture lies on %s: %s", of, without->n, without->n == 1 ? " has" : "s have", without->n == 1 ? "it" : "them", probe_where(m, f, without, 3, NULL)), "unwrap it", *without, NULL);
}
/// Which of the file's triangles are a stuff's (l->is), and where they lie in its picture; how many there are. `mine`: of each of the file's, which of these it is.
static size_t laid_out(Laid *l, const ProbeTex *first, Ids *mine, ProbeSpots *without, bool *colored) {
    Mem *m = l->m;
    const ProbeFile *f = l->f;
    size_t n = 0;
    float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
    for (size_t i = 0; i < f->parts.n; i++) {
        const ProbePart *p = &f->parts.p[i];
        if ((p->mat == PROBE_NONE ? f->mats.n : p->mat) != l->is) continue;
        n += p->to - p->from;
        *colored |= p->has_color;
        if (!p->has_uv) { const Tri3 x = tri_at(f, (uint32_t)p->from); PUSH(m, *without, ((ProbeSpot){middle(&x), 1.f, 1, (uint32_t)i, NULL})); continue; }
        for (size_t t = p->from; t < p->to; t++) {
            Flat3 x;
            bool sound = true;
            for (size_t k = 0; k < 3; k++) {
                x.p[k] = AT(f->uv, AT(f->tris, t).v[k]);
                if (first) x.p[k] = laid(first, x.p[k]);
                for (int c = 0; c < 2; c++) { sound = sound && fabsf(x.p[k].c[c]) < 1e6f; if (sound) { lo[c] = leastf(lo[c], x.p[k].c[c]); hi[c] = mostf(hi[c], x.p[k].c[c]); } }
            }
            if (!sound) x = (Flat3){0};
            AT(*mine, t) = (uint32_t)l->tris.n;
            PUSH(m, l->tris, (uint32_t)t);
            PUSH(m, l->uv, x);
        }
    }
    if (!l->tris.n) return n;
    // Far past one picture on purpose: a stuff that is laid again and again.
    l->tiles = hi[0] - lo[0] > 1.5f || hi[1] - lo[1] > 1.5f;
    // A picture begins again past its edge: UVs that all lie one or more of them further on are the same as in the first (some write v from -1 to 0).
    for (int c = 0; c < 2 && !l->tiles; c++) {
        const float by = floorf((lo[c] + hi[c]) / 2.f);
        if (!isfinite(by) || by == 0.f || lo[c] < by - 1e-4f || hi[c] > by + 1.f + 1e-4f) continue;
        for (size_t i = 0; i < l->uv.n; i++) for (int k = 0; k < 3; k++) l->uv.p[i].p[k].c[c] -= by;
    }
    return n;
}

// ---- pictures are unpacked side by side, those of one stuff at a time, and go once no other shows them
typedef struct { const ProbeFile *f; Pictures out; Whys why; Ids last; struct { Mem *p; size_t n, cap; } own; Flags is; const ProbeMat *mat; } Unpack;
static void unpack(void *of, size_t from, size_t to) {
    Unpack *u = of;
    for (size_t k = from; k < to; k++) {
        const uint32_t i = SPOT(u->mat->tex, k).image;
        // Two of its kinds may be one picture, as occlusion and roughness often are: the first of them has it unpacked.
        for (size_t j = 0; j < k && i != PROBE_NONE; j++) if (u->mat->tex[j].image == i) goto next;
        if (i == PROBE_NONE || AT(u->is, i)) continue;
        const ProbeImage *x = &AT(u->f->images, i);
        const char *why = x->why;
        if (x->p && !look_picture(&AT(u->own, i), x->p, x->n, &AT(u->out, i), &why)) AT(u->out, i) = (Picture){0};
        AT(u->why, i) = why;
        next:;
    }
}
/// Whether two pictures of the file are one, by their bytes: many a writer puts one in again for each stuff.
static bool one_picture(const ProbeFile *f, uint32_t a, uint32_t b) {
    if (a == PROBE_NONE || b == PROBE_NONE) return false;
    const ProbeImage *x = &AT(f->images, a), *y = &AT(f->images, b);
    return a == b || (x->p && y->p && x->n == y->n && !memcmp(x->p, y->p, x->n));
}
/// How much of a picture is used is a matter of all the stuffs that wear it: one line for them, and none where they fill it together.
static void shared(Mem *m, const ProbeFile *f, ProbeFinds *l, size_t from, Ids *by, const Ids *wears, const ProbeSkins *all) {
    size_t n = from;
    for (size_t i = from; i < l->n; i++) {
        const uint32_t own = AT(*by, i - from);
        size_t with = 0;
        double used = 0.;
        bool first = true;
        if (!strcmp(l->p[i].check, "uv_waste")) for (size_t k = 0; k < all->n; k++) if (k == own || one_picture(f, AT(*wears, own), AT(*wears, k))) { with++; used += all->p[k].used; }
        // (Only one of them may have been told: the others may each fill a quarter.)
        for (size_t k = from; with > 1 && k < n; k++) first = first && !(!strcmp(l->p[k].check, "uv_waste") && one_picture(f, AT(*wears, own), AT(*wears, AT(*by, k - from))));
        if (with > 1 && (used >= .25 || !first)) continue;
        if (with > 1) {
            const ProbeSkin *o = &AT(*all, own);
            l->p[i].message = F("%s and %zu more share a %zux%zu picture, and use %.0f %% of it together", o->name, with - 1, o->wide, o->high, used * 100.);
            l->p[i].fix = "lay their UVs larger and closer: well laid they fill 60 % or more, or a picture half as wide does";
        }
        l->p[n] = l->p[i]; by->p[n - from] = own;
        n++;
    }
    l->n = n; by->n = n - from;
}
/// One fault of its pictures in many stuffs is one line: told of the largest, the others by name, and each by itself to who asks.
static void once(Mem *m, ProbeFinds *l, size_t from, const Ids *by, const ProbeSkins *all) {
    #define SAME(i, j) (!l->p[i].quiet && !l->p[i].error && strncmp(l->p[i].check, "uv", 2) && !strcmp(l->p[i].check, l->p[j].check))
    for (size_t i = from; i < l->n; i++) {
        if (!SAME(i, i)) continue;
        size_t best = i, many = 0, named = 0;
        for (size_t j = i; j < l->n; j++) if (SAME(j, i)) { many++; if (AT(*all, AT(*by, j - from)).area > AT(*all, AT(*by, best - from)).area) best = j; }
        if (many < 2) continue;
        const char *check = l->p[i].check, *names = "", *last = AT(*all, AT(*by, best - from)).name;
        for (size_t j = i; j < l->n; j++) {
            if (j == best || strcmp(l->p[j].check, check) || l->p[j].quiet || l->p[j].error) continue;
            l->p[j].quiet = true;
            // A file may have many of one name.
            const char *name = AT(*all, AT(*by, j - from)).name;
            if (named < 3 && strcmp(name, last)) { names = F("%s%s%s", names, *names ? ", " : "", name); named++; last = name; }
        }
        l->p[best].message = many - 1 > named ? F("%s. So too %s%s%zu more", l->p[best].message, names, *names ? " and " : "on ", many - 1 - named) : F("%s. So too %s", l->p[best].message, names);
    }
    #undef SAME
}
ProbeSkins probe_skin(Mem *to, const ProbeFile *f, const ProbeForm *s, unsigned threads, ProbeFinds *all_out) {
    Mem *m = to;
    ProbeSkins all = {0};
    Unpack u = {.f = f};
    const ProbeSpots none = {0};
    SIZED(m, u.out, f->images.n);
    SIZED(m, u.why, f->images.n);
    SIZED(m, u.last, f->images.n);
    SIZED(m, u.is, f->images.n);
    SIZED(m, u.own, f->images.n);
    FILL(u.last, 0);
    FILL(u.is, 0);
    Ids looks = {0};
    SIZED(m, looks, f->tris.n);
    FILL(looks, 0);
    for (size_t t = 0; t < s->seen.looks.n; t++) AT(looks, AT(s->tri, t)) = s->seen.looks.p[t];
    Flags worn = {0};
    SIZED(m, worn, f->mats.n + 1);
    FILL(worn, 0);
    for (size_t i = 0; i < f->parts.n; i++) AT(worn, f->parts.p[i].mat == PROBE_NONE ? f->mats.n : f->parts.p[i].mat) = 1;
    for (size_t i = 0; i < f->images.n; i++) { mem_open(&u.own.p[i]); u.out.p[i] = (Picture){0}; u.why.p[i] = NULL; }
    for (size_t i = 0; i < f->mats.n; i++) for (int k = 0; worn.p[i] && k < PROBE_KINDS; k++) if (f->mats.p[i].tex[k].image != PROBE_NONE) AT(u.last, f->mats.p[i].tex[k].image) = (uint32_t)i;
    // Which of a stuff's own triangles each of the file's is: made once, for a file may have thousands of stuffs.
    Mem lasting;
    Ids mine = {0};
    mem_open(&lasting);
    SIZED(&lasting, mine, f->tris.n);
    FILL(mine, PROBE_NONE);
    size_t used = 0, bare = 0;
    DyedWhole whole_ = {.m = &lasting};
    Ids by = {0}, wears = {0};
    const size_t begun = all_out->n;
    for (size_t i = 0; i < worn.n; i++) used += worn.p[i];
    for (size_t is = 0; is < worn.n; is++) {
        if (!worn.p[is]) continue;
        // What one stuff was looked at with goes before the next: only what was found stays.
        Mem step;
        ProbeFinds found = {0}, *out = &found;
        mem_open(&step);
        m = &step;
        const ProbeMat *mat = is < f->mats.n ? &f->mats.p[is] : NULL;
        ProbeSkin o = {.name = mat ? mat->name : "no material", .maps = ""};
        Laid l = {.m = m, .f = f, .s = s, .mat = mat, .is = (uint32_t)is, .looks = looks, .shown = s->seen.shown};
        const char *of = used > 1 ? F("%s: ", o.name) : "";
        const ProbeTex *first = first_of(mat);
        if (mat) {
            u.mat = mat;
            share(PROBE_KINDS, 1, threads, unpack, &u);
            for (int k = 0; k < PROBE_KINDS; k++) if (mat->tex[k].image != PROBE_NONE) AT(u.is, mat->tex[k].image) = 1;
        }
        for (int k = 0; mat && k < PROBE_KINDS; k++) {
            const uint32_t at = mat->tex[k].image;
            if (at == PROBE_NONE) continue;
            const Picture *p = &AT(u.out, at);
            if (!p->px) { no_picture(m, of, k, AT(u.why, at), out); continue; }
            l.maps[k] = p;
            // One size for all that follow each other: said once, behind the last of them.
            const char *size = F(" %zux%zu", p->wide, p->high);
            if (jot_ends(jot_t(o.maps), size)) o.maps = F("%.*s", (int)(strlen(o.maps) - strlen(size)), o.maps);
            o.maps = F("%s%s%s%s", o.maps, *o.maps ? ", " : "", CALLED[k], size);
            if (!o.wide) { o.wide = p->wide; o.high = p->high; }
        }
        ProbeSpots without = {0};
        bool colored = false;
        o.tris = laid_out(&l, first, &mine, &without, &colored);
        if (without.n && first) no_uv(m, f, of, &without, out);
        // A colour of its own is one: what is made of plain colours, as much of a game's own style is, is as its maker wants it.
        if (!first && !colored && !(mat && (mat->clear || mat->color[0] != mat->color[1] || mat->color[1] != mat->color[2]))) bare++;
        if (l.tris.n) {
            o.uv = true;
            o.tiles = l.tiles;
            const Picture *grid = l.maps[PROBE_NORMAL] ? l.maps[PROBE_NORMAL] : l.maps[PROBE_COLOR] ? l.maps[PROBE_COLOR] : l.maps[PROBE_ROUGH];
            l.w = l.h = 1024;
            if (grid) { l.w = grid->wide; l.h = grid->high; while (l.w > MOST_SIDE || l.h > MOST_SIDE) { l.w = l.w > 1 ? l.w / 2 : 1; l.h = l.h > 1 ? l.h / 2 : 1; } }
            if (!o.wide) o.wide = o.high = 1024;
            // Thousands of faces that each show most of one picture are looked at more coarsely, or it would take minutes.
            double boxes = 0.;
            for (size_t i = 0; i < l.uv.n && !l.tiles; i++) {
                double side[2];
                for (int c = 0; c < 2; c++) { const V2 *p = l.uv.p[i].p; side[c] = within((double)mostf(p[0].c[c], mostf(p[1].c[c], p[2].c[c])), 0., 1.) - within((double)leastf(p[0].c[c], leastf(p[1].c[c], p[2].c[c])), 0., 1.); }
                boxes += side[0] * side[1];
            }
            while (boxes * (double)l.w * (double)l.h > 5e8 && l.w > 64 && l.h > 64) { l.w /= 2; l.h /= 2; }
            o.seams = pieces(&l, &mine);
            o.charts = l.charts;
            spread(&l, of, &o, out);
            const DyedStuff stuff = {.f = f, .s = s, .mat = mat, .maps = l.maps, .tris = l.tris.p, .chart = l.chart.p, .uv = (const V2 (*)[3])(const void *)l.uv.p, .n = l.tris.n, .charts = l.charts, .mirrored = l.mirrored.p, .turned = l.turned.p, .tiles = l.tiles, .area = o.area, .of = of};
            const size_t before = out->n;
            DyedNumbers numbers = {0};
            dyed_look(m, &stuff, threads, &whole_, &numbers, out);
            if (f->hears) f->hears(o.name, &numbers);
            for (size_t i = before; i < out->n; i++) { l.known = l.known || !strcmp(out->p[i].check, "normal_not"); l.copied = l.copied || !strcmp(out->p[i].check, "metal_copy"); }
            // What is laid again and again is judged as the picture it is: no piece of it is a mirrored one, unless the file's tangents turn all of it over.
            if (l.tiles) {
                bool back = l.turned.n > 0;
                for (size_t i = 0; i < l.turned.n; i++) back = back && l.turned.p[i] < 0.;
                l.charts = l.joined = 0; l.chart.n = 0; l.mirrored.n = 0;
                if (!back) l.turned.n = 0;
            }
            Grid g = {.l = &l};
            SIZED(m, g.bands, (l.h + BAND - 1) / BAND);
            for (size_t i = 0; i < g.bands.n; i++) g.bands.p[i] = (Band){0};
            share(l.h, BAND, threads, band, &g);
            pictures(&l, of, &g, &o, out);
            for (size_t i = 0; i < g.bands.n; i++) mem_close(&g.bands.p[i].mem);
        }
        // What is wrong with a stuff that is hardly there is told to who asks; and that of UVs no picture lies on.
        if (o.area < .02 * s->area || !first) for (size_t i = 0; i < out->n; i++) if (!out->p[i].error) out->p[i].quiet = true;
        for (size_t i = 0; i < l.tris.n; i++) mine.p[l.tris.p[i]] = PROBE_NONE;
        MEM_KEEP(to, &step, MEM_ROOT(found), MEM_ROOT(o));
        m = to;
        for (size_t i = 0; i < found.n; i++) { PUSH(m, *all_out, found.p[i]); PUSH(&lasting, by, (uint32_t)all.n); }
        PUSH(m, all, o);
        PUSH(&lasting, wears, first ? first->image : PROBE_NONE);
        for (int k = 0; mat && k < PROBE_KINDS; k++) {
            const uint32_t at = mat->tex[k].image;
            if (at == PROBE_NONE || u.last.p[at] != is || !u.is.p[at]) continue;
            mem_close(&u.own.p[at]);
            mem_open(&u.own.p[at]);
            u.out.p[at] = (Picture){0};
            u.is.p[at] = 0;
        }
    }
    shared(m, f, all_out, begun, &by, &wears, &all);
    once(m, all_out, begun, &by, &all);
    DyedNumbers lit = {0};
    dyed_light(to, s, &whole_, &lit, all_out);
    if (f->hears) f->hears(NULL, &lit);
    mem_close(&lasting);
    if (f->left.n) {
        const char *t = "";
        for (size_t i = 0; i < f->left.n && i < 3; i++) t = F("%s%s%s", t, i ? "; " : "", f->left.p[i]);
        tell(m, all_out, "left_out", false, f->left.n > 3 ? F("%s; %zu more", t, f->left.n - 3) : t, "lay all pictures of a material on one set of UVs", none, NULL);
        hush(all_out, false);
    }
    // The line that says what lies on it says so too.
    if (bare && bare == used) { tell(m, all_out, "bare", false, "nothing is painted on it: no pictures and no colour anywhere", "unwrap it and paint it, if it is to be more than a raw shape", none, NULL); hush(all_out, false); }
    for (size_t i = 0; i < f->images.n; i++) mem_close(&u.own.p[i]);
    return all;
}
void probe_worn(Mem *to, const ProbeFile *f, const ProbeForm *s, const Picture *const *pictures, double least_, unsigned threads, ProbeFinds *all_out) {
    typedef struct { double area; size_t parts; bool worn; } Worn;
    LIST(Worn, Worns);
    Mem lasting;
    Worns by = {0};
    Ids mine = {0};
    size_t used = 0;
    double all = 0.;
    mem_open(&lasting);
    SIZED(&lasting, by, f->mats.n + 1);
    FILL(by, ((Worn){0}));
    for (size_t i = 0; i < f->parts.n; i++) {
        const ProbePart *p = &f->parts.p[i];
        Worn *x = &AT(by, p->mat == PROBE_NONE ? f->mats.n : p->mat);
        x->worn = true;
        for (size_t t = p->from; t < p->to; t++) { const Tri3 q = tri_at(f, (uint32_t)t); const double a = dlen(dcross(wide(sub(q.p[1], q.p[0])), wide(sub(q.p[2], q.p[0])))) / 2.; x->area += a; all += a; }
    }
    for (size_t i = 0; i < by.n; i++) used += by.p[i].worn;
    SIZED(&lasting, mine, f->tris.n);
    FILL(mine, PROBE_NONE);
    for (size_t is = 0; is < f->mats.n; is++) {
        const ProbeMat *mat = &f->mats.p[is];
        const ProbeTex *first = first_of(mat);
        if (!by.p[is].worn || by.p[is].area < least_ * all) continue;
        Mem step, *m = &step;
        ProbeFinds found = {0}, *out = &found;
        mem_open(&step);
        const char *of = used > 1 ? F("%s: ", mat->name) : "";
        Laid l = {.m = m, .f = f, .s = s, .mat = mat, .is = (uint32_t)is};
        for (int k = 0; k < PROBE_KINDS; k++) {
            const uint32_t at = mat->tex[k].image;
            if (at == PROBE_NONE) continue;
            const Picture *p = pictures ? pictures[at] : NULL;
            if (!pictures && AT(f->images, at).p) continue;
            if (p && p->px) { l.maps[k] = p; continue; }
            Picture got;
            const char *why = AT(f->images, at).why;
            // (Asked again only for its reason.)
            if (f->images.p[at].p && look_picture(m, f->images.p[at].p, f->images.p[at].n, &got, &why)) continue;
            no_picture(m, of, k, why, out);
        }
        ProbeSpots without = {0};
        bool colored = false;
        if (first) laid_out(&l, first, &mine, &without, &colored);
        if (without.n) no_uv(m, f, of, &without, out);
        const DyedStuff stuff = {.f = f, .s = s, .mat = mat, .maps = l.maps, .area = by.p[is].area, .of = of};
        dyed_unsaid(m, &stuff, out);
        if (l.tris.n && l.maps[PROBE_NORMAL]) {
            pieces(&l, &mine);
            DyedStuff x = stuff;
            x.tris = l.tris.p; x.chart = l.chart.p; x.uv = (const V2 (*)[3])(const void *)l.uv.p; x.n = l.tris.n; x.charts = l.charts; x.mirrored = l.mirrored.p; x.turned = l.turned.p; x.tiles = l.tiles;
            dyed_normals(m, &x, threads, out);
        }
        for (size_t i = 0; i < l.tris.n; i++) mine.p[l.tris.p[i]] = PROBE_NONE;
        // Which stuff each is of: `part` of a place that is said, or of one that is made here.
        for (size_t i = 0; i < found.n; i++) if (!found.p[i].at.n) for (size_t k = 0; k < f->parts.n; k++) if (f->parts.p[k].mat == is && f->parts.p[k].to > f->parts.p[k].from) { const Tri3 q = tri_at(f, (uint32_t)f->parts.p[k].from); PUSH(m, found.p[i].at, ((ProbeSpot){middle(&q), 0.f, 0, (uint32_t)k, NULL})); break; }
        MEM_KEEP(to, &step, MEM_ROOT(found));
        for (size_t i = 0; i < found.n; i++) PUSH(to, *all_out, found.p[i]);
    }
    mem_close(&lasting);
}
