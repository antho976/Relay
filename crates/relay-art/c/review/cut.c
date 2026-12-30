// See cut.h. Everything here is as the Rust has it, down to the order sums are taken in.
#include "review/cut.h"
#include "base/sort.h"

static const char NOT_FOUND[] = "no subject stands out from the picture's edges: say box=[left, top, right, bottom] round it, better polygon=[[x, y], ..] along it, or mask; "
    "of a person's body landmarks={\"head_top\": [x, y], \"chin\":.., \"shoulder_l\":.., \"shoulder_r\":.., \"pelvis\":.., \"wrist_l\":..} do too";

// ---- colours
typedef struct { float t[256]; const Rgba *px; V3 *out; } Labs;
static void table(float t[256]) { for (int i = 0; i < 256; i++) t[i] = material_to_linear((float)i / 255.f); }
static V3 lab_by(const float t[256], Rgba c) {
    float r = t[c.c[0]], g = t[c.c[1]], b = t[c.c[2]];
    float l = cbrtf(0.41222147f * r + 0.53633255f * g + 0.051445995f * b);
    float m = cbrtf(0.2119035f * r + 0.6806995f * g + 0.10739696f * b);
    float s = cbrtf(0.08830246f * r + 0.28171885f * g + 0.6299787f * b);
    return v3(0.21045426f * l + 0.7936178f * m - 0.004072047f * s, 1.9779985f * l - 2.4285922f * m + 0.4505937f * s, 0.025904037f * l + 0.78277177f * m - 0.80867577f * s);
}
/// Eight colours at once: the same to the last bit for each of the sixteen million there are. The cube roots begin at a thirtieth off, by the number's own exponent,
/// and three steps of Halley's, each of which leaves the cube of what was wrong, take them below what a double tells.
typedef double D8 __attribute__((vector_size(64)));
typedef float S8 __attribute__((vector_size(32)));
typedef int32_t W8 __attribute__((vector_size(32)));
static inline __attribute__((always_inline)) void roots(const S8 *of, S8 *to) {
    const D8 x = __builtin_convertvector(*of, D8);
    const W8 bits = __builtin_convertvector(__builtin_convertvector((W8)*of, D8) * (1. / 3.), W8) + 709921077;
    D8 y = __builtin_convertvector((S8)bits, D8);
    for (int i = 0; i < 3; i++) { const D8 c = y * y * y; y = y * (c + 2. * x) / (2. * c + x); }
    *to = (S8)((W8)__builtin_convertvector(y, S8) & (*of != 0.f));
}
static void lab_eight(const float t[256], const Rgba *px, V3 *out) {
    S8 c[3], l, m, s;
    for (int i = 0; i < 8; i++) for (int k = 0; k < 3; k++) c[k][i] = t[px[i].c[k]];
    const S8 r = c[0], g = c[1], b = c[2], a[3] = {0.41222147f * r + 0.53633255f * g + 0.051445995f * b, 0.2119035f * r + 0.6806995f * g + 0.10739696f * b, 0.08830246f * r + 0.28171885f * g + 0.6299787f * b};
    roots(&a[0], &l);
    roots(&a[1], &m);
    roots(&a[2], &s);
    const S8 o[3] = {0.21045426f * l + 0.7936178f * m - 0.004072047f * s, 1.9779985f * l - 2.4285922f * m + 0.4505937f * s, 0.025904037f * l + 0.78277177f * m - 0.80867577f * s};
    for (int i = 0; i < 8; i++) out[i] = v3(o[0][i], o[1][i], o[2][i]);
}
/// Of one colour: what the table has for its three, not all 256 of it made for one pixel.
V3 subject_lab(Rgba c) { float t[256]; for (int k = 0; k < 3; k++) t[c.c[k]] = material_to_linear((float)c.c[k] / 255.f); return lab_by(t, c); }
static void labs_some(void *of, size_t from, size_t to) { const Labs *l = of; size_t i = from; for (; i + 8 <= to; i += 8) lab_eight(l->t, l->px + i, l->out + i); for (; i < to; i++) l->out[i] = lab_by(l->t, l->px[i]); }
void subject_labs(const Rgba *px, size_t n, unsigned threads, V3 *out) {
    Labs l = {.px = px, .out = out};
    table(l.t);
    share(n, 4096, threads, labs_some, &l);
}
void subject_sort(Mem *m, Floats *f) {
    struct { uint64_t *p; size_t n, cap; } k = {0};
    SIZED(m, k, f->n);
    for (size_t i = 0; i < f->n; i++) k.p[i] = (uint64_t)((int64_t)rank(f->p[i]) + 2147483648);
    sort_numbers(k.p, k.n);
    for (size_t i = 0; i < f->n; i++) { int32_t r = (int32_t)((int64_t)k.p[i] - 2147483648), b = r ^ (int32_t)((uint32_t)(r >> 31) >> 1); memcpy(&f->p[i], &b, 4); }
}
static float sq(float x) { return x * x; }
/// The Rust's `as usize` of a float that is not below nothing.
static size_t to_place(float x) { return place((double)x); }
static size_t count(const Flags *f) { size_t n = 0; for (size_t i = 0; i < f->n; i++) n += f->p[i] != 0; return n; }
static float some(const Flags *f) { return (float)count(f) / (float)f->n; }

// ---- pieces, and how far it is to a mask
void subject_pieces(Mem *m, const uint8_t *on, size_t w, size_t h, bool corners, Ids *of, CutLumps *out) {
    static const int32_t BY[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
    Ids open = {0};
    *of = (Ids){0};
    *out = (CutLumps){0};
    SIZED(m, *of, w * h);
    FILL(*of, UINT32_MAX);
    // Each pixel is put in once, so this is all the room there will be need of.
    SIZED(m, open, w * h);
    for (size_t i = 0; i < w * h; i++) {
        if (!on[i] || of->p[i] != UINT32_MAX) continue;
        uint32_t id = (uint32_t)out->n;
        CutLump l = {.b = {w, h, 0, 0}};
        size_t n = 0;
        of->p[i] = id;
        AT(open, n) = (uint32_t)i;
        n++;
        while (n) {
            n--;
            size_t j = open.p[n], x = j % w, y = j / w;
            l.n++;
            if (x < l.b[0]) l.b[0] = x;
            if (y < l.b[1]) l.b[1] = y;
            if (x + 1 > l.b[2]) l.b[2] = x + 1;
            if (y + 1 > l.b[3]) l.b[3] = y + 1;
            l.mid[0] += (float)x;
            l.mid[1] += (float)y;
            for (int k = 0; k < (corners ? 8 : 4); k++) {
                int64_t nx = (int64_t)x + BY[k][0], ny = (int64_t)y + BY[k][1];
                if (nx < 0 || ny < 0 || nx >= (int64_t)w || ny >= (int64_t)h) continue;
                size_t q = (size_t)ny * w + (size_t)nx;
                if (!on[q] || of->p[q] != UINT32_MAX) continue;
                of->p[q] = id;
                AT(open, n) = (uint32_t)q;
                n++;
            }
        }
        l.mid[0] /= (float)l.n;
        l.mid[1] /= (float)l.n;
        PUSH(m, *out, l);
    }
}
#define NO 1e12f
typedef struct { size_t w; float *d; uint32_t *at; } Rows;
static void far_rows(void *of, size_t from, size_t to) {
    const Rows *r = of;
    size_t w = r->w;
    Mem own;
    mem_open(&own);
    Floats f = {0}, z = {0};
    Ids was = {0}, v = {0};
    SIZED(&own, f, w);
    SIZED(&own, was, w);
    SIZED(&own, v, w);
    SIZED(&own, z, w + 1);
    for (size_t y = from; y < to; y++) {
        float *d = r->d + y * w;
        uint32_t *at = r->at + y * w;
        size_t k = 0;
        copy(f.p, d, w * sizeof *d);
        copy(was.p, at, w * sizeof *at);
        FILL(v, 0);
        FILL(z, 0.f);
        AT(z, 0) = -FLT_MAX;
        AT(z, 1) = FLT_MAX;
        for (size_t q = 1; q < w; q++) for (;;) {
            size_t p = AT(v, k);
            float s = ((f.p[q] + (float)(q * q)) - (f.p[p] + (float)(p * p))) / (2.f * ((float)q - (float)p));
            if (s <= AT(z, k) && k > 0) { k--; continue; }
            if (s <= AT(z, k)) { AT(v, 0) = (uint32_t)q; AT(z, 0) = -FLT_MAX; AT(z, 1) = FLT_MAX; break; }
            k++;
            AT(v, k) = (uint32_t)q;
            AT(z, k) = s;
            AT(z, k + 1) = FLT_MAX;
            break;
        }
        k = 0;
        for (size_t q = 0; q < w; q++) {
            while (AT(z, k + 1) < (float)q) k++;
            size_t p = AT(v, k);
            d[q] = sq((float)q - (float)p) + f.p[p];
            at[q] = was.p[p];
        }
    }
    mem_close(&own);
}
void subject_far(Mem *m, const uint8_t *on, size_t w, size_t h, unsigned threads, Floats *far, Ids *at) {
    *far = (Floats){0};
    *at = (Ids){0};
    SIZED(m, *far, w * h);
    SIZED(m, *at, w * h);
    FILL(*far, NO);
    FILL(*at, UINT32_MAX);
    // Down the columns, then along the rows (Felzenszwalb and Huttenlocher).
    Ids last = {0};
    SIZED(m, last, w);
    FILL(last, UINT32_MAX);
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        size_t i = y * w + x;
        if (on[i]) last.p[x] = (uint32_t)y;
        if (last.p[x] != UINT32_MAX) { far->p[i] = sq((float)(y - last.p[x])); at->p[i] = (uint32_t)(last.p[x] * w + x); }
    }
    FILL(last, UINT32_MAX);
    for (size_t y = h; y-- > 0; ) for (size_t x = 0; x < w; x++) {
        size_t i = y * w + x;
        if (on[i]) last.p[x] = (uint32_t)y;
        if (last.p[x] == UINT32_MAX) continue;
        float e = sq((float)(last.p[x] - y));
        if (e < far->p[i]) { far->p[i] = e; at->p[i] = (uint32_t)(last.p[x] * w + x); }
    }
    share(h, 16, threads, far_rows, &(Rows){w, far->p, at->p});
    for (size_t i = 0; i < far->n; i++) far->p[i] = far->p[i] >= NO ? INFINITY : sqrtf(far->p[i]);
}

// ---- colours in a few heaps: a middle, a spread and a share each
typedef struct { V3 mid, wide; float part; } Lot;
typedef struct { size_t n; Lot h[9]; } Lots;
static float apart(V3 a, V3 b) { return sq(a.c[0] - b.c[0]) + sq(a.c[1] - b.c[1]) + sq(a.c[2] - b.c[2]); }
static Lots heaps_of(Mem *m, const V3s *px, const Floats *weight, size_t n) {
    float whole = -0.f;
    Lots out = {0};
    V3 mid[9] = {{{-0.f, -0.f, -0.f}}};
    size_t mids = 1;
    for (size_t i = 0; i < px->n; i++) whole += weight->p[i];
    whole = mostf(whole, 1e-6f);
    for (int k = 0; k < 3; k++) {
        for (size_t i = 0; i < px->n; i++) mid[0].c[k] += px->p[i].c[k] * weight->p[i];
        mid[0].c[k] /= whole;
    }
    // Spread out from the mean, each next the furthest from those there are; the same every time.
    Floats near = {0};
    SIZED(m, near, px->n);
    for (size_t i = 0; i < px->n; i++) near.p[i] = apart(px->p[i], mid[0]);
    while (mids < n && px->n) {
        size_t next = 0;
        for (size_t i = 1; i < px->n; i++) if (rank(near.p[i] * weight->p[i]) >= rank(near.p[next] * weight->p[next])) next = i;
        if (near.p[next] * weight->p[next] < 1e-6f) break;
        SPOT(mid, mids) = px->p[next];
        mids++;
        for (size_t i = 0; i < px->n; i++) near.p[i] = leastf(near.p[i], apart(px->p[i], px->p[next]));
    }
    for (int round = 0; round < 6; round++) {
        struct { V3 a, b; float n; } sum[9] = {0};
        for (size_t j = 0; j < px->n; j++) {
            float w = weight->p[j];
            if (!(w > 0.01f) || !mids) continue;
            size_t i = 0;
            float best = apart(px->p[j], mid[0]);
            for (size_t k = 1; k < mids; k++) { float d = apart(px->p[j], mid[k]); if (rank(d) < rank(best)) { best = d; i = k; } }
            for (int k = 0; k < 3; k++) { sum[i].a.c[k] += px->p[j].c[k] * w; sum[i].b.c[k] += px->p[j].c[k] * px->p[j].c[k] * w; }
            sum[i].n += w;
        }
        out.n = 0;
        for (size_t i = 0; i < mids; i++) {
            if (!(sum[i].n > 0.f)) continue;
            Lot h = {.part = sum[i].n / whole};
            for (int k = 0; k < 3; k++) h.mid.c[k] = sum[i].a.c[k] / sum[i].n;
            // Never so narrow that a heap knows only one colour.
            for (int k = 0; k < 3; k++) h.wide.c[k] = mostf(sum[i].b.c[k] / sum[i].n - h.mid.c[k] * h.mid.c[k], k ? 1.2e-4f : 4e-4f);
            out.h[out.n++] = h;
        }
        mids = out.n;
        for (size_t i = 0; i < mids; i++) mid[i] = out.h[i].mid;
    }
    return out;
}
/// The logs a heap is asked for at every pixel, taken once.
typedef struct { size_t n; Lot h[9]; V3 log[9]; float part[9]; } Knows;
static Knows knows(const Lots *h) {
    Knows k = {.n = h->n};
    for (size_t i = 0; i < h->n; i++) {
        k.h[i] = h->h[i];
        for (int c = 0; c < 3; c++) k.log[i].c[c] = logf(h->h[i].wide.c[c]);
        k.part[i] = logf(mostf(h->h[i].part, 1e-4f));
    }
    return k;
}
/// How well a colour is known, as a log.
static float known(const Knows *k, V3 p) {
    float best = -60.f;
    for (size_t i = 0; i < k->n; i++) {
        float d = -0.f;
        for (int c = 0; c < 3; c++) d += sq(p.c[c] - k->h[i].mid.c[c]) / k->h[i].wide.c[c] + k->log[i].c[c];
        best = mostf(best, k->part[i] - d / 2.f);
    }
    return best;
}

// ---- smoothed over what looks alike, never across an edge: forth and back along rows, then columns
/// How much goes over from the pixel to the left and from the one above, which stays as it is however often it is asked for.
typedef struct { size_t w, h; const V3 *px; float wide, keen; Floats left, up; float *v; } Soft;
static float step_of(V3 a, V3 b, float wide, float keen) {
    float s = -0.f;
    for (int k = 0; k < 3; k++) s += fabsf(a.c[k] - b.c[k]) * (k ? 2.f : 1.f);
    return expf(-(1.f + keen * s) / wide);
}
static void soft_steps(void *of, size_t from, size_t to) {
    const Soft *s = of;
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < s->w; x++) {
        size_t i = y * s->w + x;
        s->left.p[i] = x ? step_of(s->px[i], s->px[i - 1], s->wide, s->keen) : 0.f;
        s->up.p[i] = y ? step_of(s->px[i], s->px[i - s->w], s->wide, s->keen) : 0.f;
    }
}
static Soft soft_of(Mem *m, const V3 *px, size_t w, size_t h, float wide, float keen, unsigned threads) {
    Soft s = {.w = w, .h = h, .px = px, .wide = wide, .keen = keen};
    SIZED(m, s.left, w * h);
    SIZED(m, s.up, w * h);
    share(h, 8, threads, soft_steps, &s);
    return s;
}
static void soft_rows(void *of, size_t from, size_t to) {
    const Soft *s = of;
    for (size_t y = from; y < to; y++) {
        float *v = s->v + y * s->w;
        const float *a = s->left.p + y * s->w;
        for (size_t x = 1; x < s->w; x++) v[x] += a[x] * (v[x - 1] - v[x]);
        for (size_t x = s->w; x-- > 1; ) v[x - 1] += a[x] * (v[x] - v[x - 1]);
    }
}
static void soften(Soft *s, float *v, unsigned threads) {
    s->v = v;
    share(s->h, 16, threads, soft_rows, s);
    size_t w = s->w;
    for (size_t y = 1; y < s->h; y++) for (size_t x = 0; x < w; x++) { size_t i = y * w + x; v[i] += s->up.p[i] * (v[i - w] - v[i]); }
    for (size_t y = s->h; y-- > 1; ) for (size_t x = 0; x < w; x++) { size_t i = y * w + x; v[i - w] += s->up.p[i] * (v[i] - v[i - w]); }
}

// ---- the ground
static void terms(size_t i, size_t w, size_t h, float t[6]) {
    float x = (float)(i % w) / (float)w * 2.f - 1.f, y = (float)(i / w) / (float)h * 2.f - 1.f;
    t[0] = 1.f; t[1] = x; t[2] = y; t[3] = x * x; t[4] = y * y; t[5] = x * y;
}
static float off_ground(V3 p, const float t[6], double fit[3][6]) {
    float s = -0.f;
    for (int c = 0; c < 3; c++) {
        double e = -0.;
        for (int r = 0; r < 6; r++) e += fit[c][r] * (double)t[r];
        s += sq((p.c[c] - (float)e) * (c ? 1.8f : 1.f));
    }
    return sqrtf(s);
}
/// What the picture is behind the subject, by its edges: a colour that changes slowly over it, and how far each pixel is from it, in the
/// spreads the edges themselves have.
static Floats behind(Mem *m, const V3s *px, size_t w, size_t h, const Flags *edge) {
    Ids at = {0};
    Floats keep = {0}, off = {0}, s = {0}, out = {0};
    double fit[3][6] = {0};
    float spread = 0.05f, t[6];
    for (size_t i = 0; i < px->n; i++) if (edge->p[i]) PUSH(m, at, (uint32_t)i);
    SIZED(m, keep, at.n);
    SIZED(m, off, at.n);
    SIZED(m, s, at.n);
    FILL(keep, 1.f);
    for (int round = 0; round < 5; round++) {
        double a[6][9] = {0};
        for (size_t j = 0; j < at.n; j++) {
            float k = keep.p[j];
            terms(at.p[j], w, h, t);
            for (int r = 0; r < 6; r++) {
                for (int c = 0; c < 6; c++) a[r][c] += (double)(t[r] * t[c] * k);
                for (int c = 0; c < 3; c++) a[r][6 + c] += (double)(t[r] * px->p[at.p[j]].c[c] * k);
            }
        }
        for (int r = 0; r < 6; r++) a[r][r] += 1e-3 * (double)at.n * (r > 2 ? 5. : 0.1);
        for (int r = 0; r < 6; r++) {
            double d = a[r][r];
            for (int c = 0; c < 9; c++) a[r][c] /= d;
            for (int o = 0; o < 6; o++) {
                double f = a[o][r];
                if (o != r) for (int c = 0; c < 9; c++) a[o][c] -= f * a[r][c];
            }
        }
        for (int c = 0; c < 3; c++) for (int r = 0; r < 6; r++) fit[c][r] = a[r][6 + c];
        for (size_t j = 0; j < at.n; j++) { terms(at.p[j], w, h, t); off.p[j] = off_ground(px->p[at.p[j]], t, fit); }
        copy(s.p, off.p, off.n * sizeof *off.p);
        subject_sort(m, &s);
        spread = mostf(s.n ? AT(s, s.n * 6 / 10) : 0.05f, 0.012f);
        // What at the edges is not the ground (the subject's own feet) counts for little.
        for (size_t j = 0; j < at.n; j++) keep.p[j] = 1.f / (1.f + sq(sq(off.p[j] / spread / 2.f)));
    }
    SIZED(m, out, px->n);
    for (size_t i = 0; i < px->n; i++) { terms(i, w, h, t); out.p[i] = off_ground(px->p[i], t, fit) / spread; }
    return out;
}
static int nexts(size_t i, size_t w, size_t h, size_t out[4]) {
    size_t x = i % w, y = i / w;
    int n = 0;
    if (x > 0) out[n++] = i - 1;
    if (x + 1 < w) out[n++] = i + 1;
    if (y > 0) out[n++] = i - w;
    if (y + 1 < h) out[n++] = i + w;
    return n;
}
static float step_soft(V3 a, V3 b) { float s = -0.f; for (int c = 0; c < 3; c++) s += sq((a.c[c] - b.c[c]) * (c ? 1.8f : 1.f)); return sqrtf(s); }
/// A heap with the least on top.
typedef struct { uint64_t *p; size_t n, cap; } Open;
static void open_push(Mem *m, Open *o, uint64_t x) {
    PUSH(m, *o, x);
    size_t i = o->n - 1;
    while (i) { size_t up = (i - 1) / 2; if (o->p[up] <= x) break; o->p[i] = o->p[up]; i = up; }
    o->p[i] = x;
}
static uint64_t open_pop(Open *o) {
    uint64_t top = o->p[0], x = o->p[o->n - 1];
    size_t i = 0;
    o->n--;
    if (!o->n) return top;
    for (;;) {
        size_t k = 2 * i + 1;
        if (k >= o->n) break;
        if (k + 1 < o->n && o->p[k + 1] < o->p[k]) k++;
        if (o->p[k] >= x) break;
        o->p[i] = o->p[k];
        i = k;
    }
    o->p[i] = x;
    return top;
}
/// Steps as whole numbers, so that they can be put in order.
static uint32_t in_order(float x) { x *= 1e6f; return x >= 4294967296.f ? UINT32_MAX : x > 0.f ? (uint32_t)x : 0; }
/// The largest step in colour that has to be crossed on the way in from the edges, by the easiest way, in the steps the ground itself
/// has: a light spot behind the subject is ground, however unlike the edges it is, for nothing parts it from them.
static Floats walled(Mem *m, const V3s *px, size_t w, size_t h, const Flags *edge) {
    V3s soft = {0}, to = {0};
    Floats own = {0}, cost = {0};
    Open open = {0};
    size_t near[4];
    SIZED(m, soft, px->n);
    SIZED(m, to, px->n);
    copy(soft.p, px->p, px->n * sizeof *px->p);
    // Brush strokes smoothed over, edges left.
    for (int round = 0; round < 2; round++) {
        for (size_t i = 0; i < w * h; i++) {
            V3 s = soft.p[i];
            int n = nexts(i, w, h, near);
            for (int j = 0; j < n; j++) for (int k = 0; k < 3; k++) s.c[k] += soft.p[near[j]].c[k];
            for (int k = 0; k < 3; k++) to.p[i].c[k] = s.c[k] / (float)(n + 1);
        }
        V3s t = soft;
        soft = to;
        to = t;
    }
    for (size_t i = 0; i < w * h; i++) {
        if (!edge->p[i]) continue;
        int n = nexts(i, w, h, near);
        for (int j = 0; j < n; j++) if (edge->p[near[j]]) PUSH(m, own, step_soft(soft.p[i], soft.p[near[j]]));
    }
    subject_sort(m, &own);
    float usual = mostf(own.n ? AT(own, own.n * 9 / 10) : 0.f, 0.004f);
    SIZED(m, cost, w * h);
    FILL(cost, FLT_MAX);
    for (size_t i = 0; i < w * h; i++) if (edge->p[i]) { cost.p[i] = 0.f; open_push(m, &open, i); }
    while (open.n) {
        uint64_t top = open_pop(&open);
        size_t i = (uint32_t)top;
        if ((uint32_t)(top >> 32) > in_order(cost.p[i])) continue;
        int n = nexts(i, w, h, near);
        for (int j = 0; j < n; j++) {
            float x = mostf(cost.p[i], step_soft(soft.p[i], soft.p[near[j]]));
            if (x < cost.p[near[j]]) { cost.p[near[j]] = x; open_push(m, &open, (uint64_t)in_order(x) << 32 | near[j]); }
        }
    }
    for (size_t i = 0; i < cost.n; i++) cost.p[i] /= usual;
    return cost;
}

// ---- masks put right
static size_t less(size_t a, size_t b) { return a > b ? a - b : 0; }
static size_t more_of(size_t a, size_t b) { return a > b ? a : b; }
/// Leaves the largest piece and those of a size with it or close by, and shuts pinholes.
static void keep_main(Mem *m, Flags *on, size_t w, size_t h) {
    Ids of;
    CutLumps all;
    subject_pieces(m, on->p, w, h, true, &of, &all);
    if (!all.n) return;
    size_t main = 0;
    for (size_t i = 1; i < all.n; i++) if (all.p[i].n > all.p[main].n) main = i;
    CutLump big = all.p[main];
    size_t near = more_of(big.b[2] - big.b[0], big.b[3] - big.b[1]) / 12;
    Flags keep = {0}, gone = {0};
    SIZED(m, keep, all.n);
    for (size_t i = 0; i < all.n; i++) {
        const CutLump *s = &all.p[i];
        size_t gap = more_of(more_of(less(big.b[0], s->b[2]), less(s->b[0], big.b[2])), more_of(less(big.b[1], s->b[3]), less(s->b[1], big.b[3])));
        keep.p[i] = i == main || (s->n * 12 > big.n && gap < near * 3) || (s->n * 250 > big.n && gap <= near);
    }
    SIZED(m, gone, on->n);
    for (size_t i = 0; i < on->n; i++) { on->p[i] = of.p[i] != UINT32_MAX && AT(keep, of.p[i]); gone.p[i] = !on->p[i]; }
    subject_pieces(m, gone.p, w, h, false, &of, &all);
    for (size_t i = 0; i < on->n; i++) if (of.p[i] != UINT32_MAX && AT(all, of.p[i]).n * 1200 < big.n) on->p[i] = 1;
}
typedef struct { float c[4]; } V4;
LIST(V4, V4s);
typedef struct { const V4 *v; V4 *out; size_t n, r, high; } Line;
/// The mean along lines of `n`, each written down a column: twice is over a square, and the right way round again.
static void line_some(void *of, size_t from, size_t to) {
    const Line *l = of;
    size_t n = l->n, r = l->r;
    Mem own;
    mem_open(&own);
    struct { double (*p)[4]; size_t n, cap; } sum = {0};
    SIZED(&own, sum, n + 1);
    for (size_t y = from; y < to; y++) {
        const V4 *v = l->v + y * n;
        for (int c = 0; c < 4; c++) sum.p[0][c] = 0.;
        for (size_t x = 0; x < n; x++) for (int c = 0; c < 4; c++) sum.p[x + 1][c] = sum.p[x][c] + (double)v[x].c[c];
        for (size_t x = 0; x < n; x++) {
            size_t a = less(x, r), b = x + r + 1 < n ? x + r + 1 : n;
            for (int c = 0; c < 4; c++) l->out[x * l->high + y].c[c] = (float)((sum.p[b][c] - sum.p[a][c]) / (double)(2 * r + 1));
        }
    }
    mem_close(&own);
}
static V4s spread(Mem *m, const V4s *v, size_t w, size_t h, size_t r, unsigned threads) {
    V4s a = {0}, b = {0};
    SIZED(m, a, w * h);
    SIZED(m, b, w * h);
    share(h, 16, threads, line_some, &(Line){v->p, a.p, w, r, h});
    share(w, 16, threads, line_some, &(Line){a.p, b.p, h, r, w});
    return b;
}
static bool off_by(const V4s *v, const V3s *px, size_t i, float *out) {
    const float *g = v->p[i].c;
    float s = -0.f;
    if (!(g[3] > 0.02f)) return false;
    for (int c = 0; c < 3; c++) s += sq((px->p[i].c[c] - g[c] / g[3]) * (c ? 1.8f : 1.f));
    *out = sqrtf(s);
    return true;
}
/// Takes out of a subject what is seen through it, the inside of a halo or the crook of an arm: shut in as it is, nothing but its colour
/// says that it is the ground, and that of the ground right by it.
static void see_through(Mem *m, Flags *on, const V3s *px, size_t w, size_t h, unsigned threads) {
    Floats to, deep, own = {0};
    Ids at, of;
    CutLumps lumps;
    V4s v = {0};
    float d;
    subject_far(m, on->p, w, h, threads, &to, &at);
    // The ground's colour carried in over the subject, from no further than the way across a halo.
    SIZED(m, v, w * h);
    for (size_t i = 0; i < w * h; i++) v.p[i] = !on->p[i] && to.p[i] > 1.5f ? (V4){{px->p[i].c[0], px->p[i].c[1], px->p[i].c[2], 1.f}} : (V4){{0}};
    size_t r = more_of(w, h) / 14;
    for (int i = 0; i < 2; i++) v = spread(m, &v, w, h, r, threads);
    for (size_t i = 0; i < w * h; i++) if (!on->p[i] && to.p[i] > 1.5f && to.p[i] < (float)r && off_by(&v, px, i, &d)) PUSH(m, own, d);
    if (!own.n) return;
    subject_sort(m, &own);
    // One stroke of the brush may be further off than most of the ground is; a whole patch is not.
    float usual = withinf(AT(own, own.n * 9 / 10), 0.01f, 0.035f);
    Flags like = {0}, not = {0};
    SIZED(m, like, w * h);
    SIZED(m, not, w * h);
    for (size_t i = 0; i < w * h; i++) { like.p[i] = on->p[i] && off_by(&v, px, i, &d) && d < usual * 2.f; not.p[i] = !like.p[i]; }
    // Thin lines and specks are chance, a patch with a middle is not.
    subject_far(m, not.p, w, h, threads, &deep, &at);
    subject_pieces(m, like.p, w, h, false, &of, &lumps);
    size_t all = count(on);
    struct { struct { size_t n; float off; } *p; size_t n, cap; } core = {0};
    SIZED(m, core, lumps.n);
    for (size_t i = 0; i < core.n; i++) { core.p[i].n = 0; core.p[i].off = 0.f; }
    for (size_t i = 0; i < w * h; i++) if (like.p[i]) { AT(core, of.p[i]).n += deep.p[i] > 2.5f; core.p[of.p[i]].off += off_by(&v, px, i, &d) ? d : 0.f; }
    for (size_t i = 0; i < w * h; i++) {
        if (!like.p[i]) continue;
        size_t l = of.p[i], n = AT(lumps, l).n;
        if (core.p[l].n * 3 > n && n * 250 > all && core.p[l].off < usual * 1.1f * (float)n) on->p[i] = 0;
    }
}

// ---- found small, put right at the picture's own size
typedef struct { Flags mask; float sure; CutNotes notes; } Found;
typedef struct { const float *hard; float *q; size_t bw, w, h; float k; } Grow;
static void grow_some(void *of, size_t from, size_t to) {
    const Grow *g = of;
    size_t w = g->w, h = g->h;
    for (size_t i = from; i < to; i++) {
        float x = ((float)(i % g->bw) + 0.5f) / g->k - 0.5f, y = ((float)(i / g->bw) + 0.5f) / g->k - 0.5f;
        size_t x0 = to_place(mostf(floorf(x), 0.f)), y0 = to_place(mostf(floorf(y), 0.f)), x1 = x0 + 1 < w ? x0 + 1 : w - 1, y1 = y0 + 1 < h ? y0 + 1 : h - 1;
        if (x0 >= w) x0 = w - 1;
        if (y0 >= h) y0 = h - 1;
        float fx = withinf(x - (float)x0, 0.f, 1.f), fy = withinf(y - (float)y0, 0.f, 1.f);
        const float *a = g->hard + y0 * w, *b = g->hard + y1 * w;
        g->q[i] = (a[x0] * (1.f - fx) + a[x1] * fx) * (1.f - fy) + (b[x0] * (1.f - fx) + b[x1] * fx) * fy;
    }
}
/// The edge of a subject found small at the picture's own size: moved to where the colours change.
static Found refined(Mem *m, const PlateOf *p, const Flags *mask, size_t w, size_t h, float k, unsigned threads) {
    Found out = {0};
    float part = some(mask);
    size_t bw = p->w, bh = p->h;
    V3s big = {0};
    Floats hard = {0}, q = {0}, prior = {0}, steps = {0};
    SIZED(m, big, bw * bh);
    subject_labs(p->px.p, big.n, threads, big.p);
    SIZED(m, hard, mask->n);
    for (size_t i = 0; i < hard.n; i++) hard.p[i] = mask->p[i] ? 1.f : -1.f;
    SIZED(m, q, bw * bh);
    share(q.n, 4096, threads, grow_some, &(Grow){hard.p, q.p, bw, w, h, k});
    SIZED(m, prior, q.n);
    copy(prior.p, q.p, q.n * sizeof *q.p);
    Soft s = soft_of(m, big.p, bw, bh, 2.5f * k, 18.f, threads);
    for (int i = 0; i < 2; i++) {
        soften(&s, q.p, threads);
        for (size_t j = 0; j < q.n; j++) q.p[j] = withinf(q.p[j] * 1.5f + prior.p[j] * 0.8f, -1.f, 1.f);
    }
    SIZED(m, out.mask, q.n);
    for (size_t i = 0; i < q.n; i++) out.mask.p[i] = q.p[i] > 0.f;
    keep_main(m, &out.mask, bw, bh);
    // ---- how clear it was: the step in colour across its edge against how the ground varies.
    size_t off = more_of(more_of(bw, bh) / 160, 2);
    for (size_t y = off; y + off < bh; y += 2) for (size_t x = off; x + off < bw; x++) {
        size_t i = y * bw + x;
        if (out.mask.p[i] && !out.mask.p[i + 1]) PUSH(m, steps, step_soft(big.p[i + 1 - off], big.p[i + off]));
    }
    subject_sort(m, &steps);
    out.sure = withinf((steps.n ? AT(steps, steps.n / 4) : 0.f) / 0.09f, 0.15f, 1.f);
    if (part > 0.8f) {
        out.sure = leastf(out.sure, 0.3f);
        PUSH(m, out.notes, "the subject was taken to be most of the picture: a polygon or a mask would say");
    }
    if (out.sure < 0.5f) PUSH(m, out.notes, "the subject is much of the colour of what is behind it, so its outline is a guess: check it in the picture, and give polygon or mask if it is wrong");
    return out;
}
/// The picture small, for what is subject is a matter of heaps of pixels, not of each.
static V3s smaller(Mem *m, const PlateOf *p, float side, size_t *w, size_t *h, float *k, unsigned threads) {
    *k = mostf((float)more_of(p->w, p->h) / side, 1.f);
    *w = more_of(to_place((float)p->w / *k), 8);
    *h = more_of(to_place((float)p->h / *k), 8);
    Rgbas px = snap_shrink(m, p->w, p->h, p->px.p, (size_t[2]){*w, *h}, threads);
    V3s out = {0};
    SIZED(m, out, px.n);
    subject_labs(px.p, px.n, threads, out.p);
    return out;
}
static bool out_of(const float *b, size_t i, size_t w, float k) {
    if (!b) return false;
    float x = (float)(i % w) * k, y = (float)(i / w) * k;
    return x < b[0] - 1.f || y < b[1] - 1.f || x > b[2] || y > b[3];
}
typedef struct { const V3 *px; const Knows *fore, *back; const Floats *away, *shut; const Flags *edge; const float *within; size_t w; float k; float *one; } Judge;
static void judge_some(void *of, size_t from, size_t to) {
    const Judge *j = of;
    for (size_t i = from; i < to; i++) {
        float by = withinf(known(j->fore, j->px[i]) - known(j->back, j->px[i]), -7.f, 7.f) * 0.7f + withinf((j->away->p[i] - 3.f) * 0.6f, -1.5f, 1.5f) - 3.f * (1.f - j->shut->p[i]);
        j->one[i] = out_of(j->within, i, j->w, j->k) ? -9.f : j->edge->p[i] ? leastf(by, 0.f) - 2.5f : by;
    }
}
/// Of the rim of a picture the part that is of one even colour, the most of it: a subject that runs out of the picture on three sides leaves the ground only there. False: no part is.
static bool even_rim(Mem *m, const V3s *px, size_t w, size_t h, size_t ring, Flags *edge) {
    V3s rim = {0};
    Floats one = {0};
    float best = 0.f;
    size_t in = 0;
    Lot is = {0};
    for (size_t i = 0; i < px->n; i++) { const size_t x = i % w, y = i / w; edge->p[i] = y < ring || x < ring || x + ring >= w || y + ring >= h; if (edge->p[i]) PUSH(m, rim, px->p[i]); }
    SIZED(m, one, rim.n);
    FILL(one, 1.f);
    const Lots l = heaps_of(m, &rim, &one, 6);
    for (size_t i = 0; i < l.n; i++) { const Lot *o = &SPOT(l.h, i); const float worth = o->part / (1.f + (o->wide.c[0] + o->wide.c[1] + o->wide.c[2]) / 1.5e-3f); if (worth > best) { best = worth; is = *o; } }
    if (!(best > 0.1f)) return false;
    const float far = 9.f * (is.wide.c[0] + is.wide.c[1] + is.wide.c[2]);
    for (size_t i = 0; i < px->n; i++) { edge->p[i] = edge->p[i] && apart(px->p[i], is.mid) < far; in += edge->p[i]; }
    return in >= ring * 8;
}
/// `even`: the ground is not all of the rim but what of it is of one colour.
static bool by_colour(Mem *m, const PlateOf *p, const float *within, bool even, unsigned threads, Found *out) {
    size_t w, h;
    float k;
    V3s small = smaller(m, p, 288.f, &w, &h, &k, threads);
    size_t ring = more_of((w < h ? w : h) / 24, 2), n = w * h;
    // The ground is what is at the edges; under a standing figure the lowest edge is often its own.
    Flags edge = {0}, mask = {0};
    SIZED(m, edge, n);
    for (size_t i = 0; i < n; i++) { size_t x = i % w, y = i / w; edge.p[i] = out_of(within, i, w, k) || (!within && (y < ring || ((x < ring || x >= w - ring) && y < h * 9 / 10))); }
    if (count(&edge) < ring * 8) for (size_t i = 0; i < n; i++) { size_t x = i % w, y = i / w; edge.p[i] = y < ring || x < ring || x >= w - ring; }
    if (even && !even_rim(m, &small, w, h, ring, &edge)) return false;
    Floats away = behind(m, &small, w, h, &edge), shut = walled(m, &small, w, h, &edge), is = {0}, one = {0}, q = {0}, fw = {0}, bw = {0};
    // 0 where nothing parts it from the edges, 1 where something does.
    for (size_t i = 0; i < n; i++) shut.p[i] = withinf((shut.p[i] - 1.4f) / 1.6f, 0.f, 1.f);
    SIZED(m, is, n);
    SIZED(m, one, n);
    SIZED(m, q, n);
    SIZED(m, fw, n);
    SIZED(m, bw, n);
    for (size_t i = 0; i < n; i++) {
        float x = (float)(i % w) / (float)w - 0.5f, y = (float)(i / w) / (float)h - 0.5f;
        float mid = within ? 1.f : withinf(1.25f - 1.6f * powf(fabsf(x), 1.5f) - 0.5f * fabsf(y), 0.2f, 1.f);
        is.p[i] = edge.p[i] || out_of(within, i, w, k) ? 0.f : withinf((away.p[i] - 2.5f) / 2.5f, 0.f, 1.f) * mid * (0.35f + 0.65f * shut.p[i]);
    }
    Soft soft = soft_of(m, small.p, w, h, 9.f, 22.f, threads);
    for (int round = 0; round < 5; round++) {
        for (size_t i = 0; i < n; i++) {
            float x = is.p[i];
            fw.p[i] = x > 0.5f ? x : 0.f;
            // The edges are the ground for sure; what is held to be ground inside counts less at first.
            bw.p[i] = edge.p[i] ? 1.f : x < 0.5f ? (1.f - x) * (0.3f + 0.15f * (float)round) : 0.f;
        }
        Lots fore = heaps_of(m, &small, &fw, 6), back = heaps_of(m, &small, &bw, 8);
        if (!fore.n) return false;
        Knows kf = knows(&fore), kb = knows(&back);
        share(n, 1024, threads, judge_some, &(Judge){small.p, &kf, &kb, &away, &shut, &edge, within, w, k, one.p});
        for (size_t i = 0; i < n; i++) q.p[i] = tanhf(one.p[i] / 2.f);
        for (int r = 0; r < 5; r++) {
            soften(&soft, q.p, threads);
            for (size_t i = 0; i < n; i++) q.p[i] = tanhf((one.p[i] + q.p[i] * 7.f) / 2.f);
        }
        for (size_t i = 0; i < n; i++) is.p[i] = q.p[i] * 0.5f + 0.5f;
    }
    SIZED(m, mask, n);
    for (size_t i = 0; i < n; i++) mask.p[i] = is.p[i] > 0.5f;
    keep_main(m, &mask, w, h);
    see_through(m, &mask, &small, w, h, threads);
    if (some(&mask) < 0.004f) return false;
    *out = refined(m, p, &mask, w, h, k, threads);
    return true;
}

// ---- grown from the lines of a body
/// A line the subject lies about, in the picture's pixels: how far it reaches from it at least, and how much further it is likely to.
typedef struct { V2 a, b; float r, soft; } Bone;
LIST(Bone, Bones);
typedef struct { bool is; V2 at; } Spot;
static bool spot(const Json *p, V2 *out) {
    double x, y;
    if (p->kind != JSON_LIST || p->n < 2 || !json_f64(json_at(p, 0), &x) || !json_f64(json_at(p, 1), &y)) return false;
    *out = (V2){{(float)x, (float)y}};
    return true;
}
bool subject_shares(const V2s *all) {
    for (size_t i = 0; i < all->n; i++) for (int k = 0; k < 2; k++) if (!(all->p[i].c[k] >= 0.f && all->p[i].c[k] <= 1.f)) return false;
    return all->n > 0;
}
typedef struct { const PlateOf *p; const Json *of; bool shares; } Named;
static Spot named(const Named *n, const char *name) {
    V2 at;
    return spot(json_get(n->of, name), &at) ? (Spot){true, snap_place(n->p, at, n->shares)} : (Spot){0};
}
static Spot or_else(Spot a, Spot b) { return a.is ? a : b; }
static Spot between(Spot a, Spot b) { return a.is && b.is ? (Spot){true, {{(a.at.c[0] + b.at.c[0]) / 2.f, (a.at.c[1] + b.at.c[1]) / 2.f}}} : or_else(a, b); }
static float gap_of(V2 a, V2 b) { return hypotf(a.c[0] - b.c[0], a.c[1] - b.c[1]); }
static void bone(Mem *m, Bones *out, float head, Spot a, Spot b, float r, float soft) {
    if (!a.is || !b.is) return;
    // Drawn in from its ends, which are on the outline.
    float k = leastf(r * head / mostf(gap_of(a.at, b.at), 1e-3f), 0.45f);
    Bone x = {.r = r * head, .soft = soft * head};
    for (int c = 0; c < 2; c++) {
        x.a.c[c] = a.at.c[c] + (b.at.c[c] - a.at.c[c]) * k;
        x.b.c[c] = a.at.c[c] + (b.at.c[c] - a.at.c[c]) * (1.f - k);
    }
    PUSH(m, *out, x);
}
/// The lines of a body by the places the agent named on it: enough to know what is it and what is not.
static Bones skeleton(Mem *m, const PlateOf *p, const Json *says) {
    Named n = {p, json_get(says, "landmarks"), false};
    Bones out = {0};
    V2s all = {0};
    V2 at;
    if (n.of->kind != JSON_OBJECT) return out;
    for (size_t i = 0; i < n.of->n; i++) if (spot(json_get_n(n.of, n.of->pairs[i].key, n.of->pairs[i].len), &at)) PUSH(m, all, at);
    n.shares = subject_shares(&all);
    Spot top = named(&n, "head_top"), chin = named(&n, "chin"), left = named(&n, "shoulder_l"), right = named(&n, "shoulder_r");
    Spot chest = or_else(or_else(named(&n, "neck"), between(left, right)), chin), hips = or_else(named(&n, "pelvis"), between(named(&n, "hip_l"), named(&n, "hip_r")));
    // How long a head is, by itself or by what else there is.
    float head = top.is && chin.is ? gap_of(top.at, chin.at) : left.is && right.is ? gap_of(left.at, right.at) / 1.6f : chest.is && hips.is ? gap_of(chest.at, hips.at) / 2.3f : 0.f;
    if (!(head > 4.f)) return out;
    bone(m, &out, head, top, or_else(chin, chest), 0.3f, 0.1f);
    bone(m, &out, head, chest, hips, 0.34f, 0.13f);
    bone(m, &out, head, left, right, 0.1f, 0.12f);
    static const char *const SIDE[2][7] = {{"shoulder_l", "elbow_l", "wrist_l", "hip_l", "knee_l", "ankle_l", "sole_l"}, {"shoulder_r", "elbow_r", "wrist_r", "hip_r", "knee_r", "ankle_r", "sole_r"}};
    bool legs = false;
    for (int s = 0; s < 2; s++) {
        Spot q[7], last = {0};
        for (int i = 0; i < 7; i++) q[i] = named(&n, SIDE[s][i]);
        for (int i = 0; i < 3; i++) if (q[i].is) { bone(m, &out, head, last, q[i], 0.09f, 0.07f); last = q[i]; }
        q[3] = or_else(q[3], hips);
        legs |= q[4].is || q[5].is || q[6].is;
        q[5] = or_else(q[5], q[6]);
        last = (Spot){0};
        for (int i = 3; i < 6; i++) if (q[i].is) { bone(m, &out, head, last, q[i], 0.13f, 0.25f); last = q[i]; }
    }
    // Legs nobody named go down from the hips, as far as legs go or the picture does.
    if (hips.is && !legs) bone(m, &out, head, hips, (Spot){true, {{hips.at.c[0], leastf(hips.at.c[1] + head * 3.6f, (float)p->h + head * 0.3f)}}}, 0.24f, 0.35f);
    return out;
}
typedef struct { size_t w, h; const float *lean; const V2 *part; const float *on, *u; V2 *pull; float *next; } Cheap;
#define STEP 0.35f
static void cheap_pull(void *of, size_t from, size_t to) {
    const Cheap *c = of;
    size_t w = c->w;
    for (size_t i = from; i < to; i++) {
        V2 *p = &c->pull[i];
        if (i % w + 1 < w) p->c[0] = withinf(p->c[0] + STEP * (c->on[i + 1] - c->on[i]), -c->part[i].c[0], c->part[i].c[0]);
        if (i / w + 1 < c->h) p->c[1] = withinf(p->c[1] + STEP * (c->on[i + w] - c->on[i]), -c->part[i].c[1], c->part[i].c[1]);
    }
}
static void cheap_next(void *of, size_t from, size_t to) {
    const Cheap *c = of;
    size_t w = c->w;
    for (size_t i = from; i < to; i++) {
        float in = (i % w ? c->pull[i - 1].c[0] : 0.f) + (i >= w ? c->pull[i - w].c[1] : 0.f);
        c->next[i] = withinf(c->u[i] + STEP * (c->pull[i].c[0] + c->pull[i].c[1] - in + c->lean[i]), 0.f, 1.f);
    }
}
/// The outline that costs least: `lean` is how much each pixel wants to be subject (or, below 0, not), `part` what it costs to part it
/// from the next one across and the next one down. Found as a height between 0 and 1 over the picture, whose best answer is the same as
/// that of a cut (Chan and Esedoglu).
void subject_cheapest(Mem *m, const Floats *lean, const V2s *part, size_t w, size_t h, unsigned threads, Floats *out) {
    Floats u = {0}, on = {0}, next = {0};
    V2s pull = {0};
    SIZED(m, u, w * h);
    SIZED(m, on, w * h);
    SIZED(m, next, w * h);
    SIZED(m, pull, w * h);
    FILL(pull, (V2){{0}});
    for (size_t i = 0; i < u.n; i++) on.p[i] = u.p[i] = lean->p[i] > 0.f ? 1.f : 0.f;
    for (int round = 0; round < 500; round++) {
        Cheap c = {w, h, lean->p, part->p, on.p, u.p, pull.p, next.p};
        share(w * h, 4096, threads, cheap_pull, &c);
        share(w * h, 4096, threads, cheap_next, &c);
        for (size_t i = 0; i < u.n; i++) on.p[i] = 2.f * next.p[i] - u.p[i];
        Floats t = u;
        u = next;
        next = t;
    }
    copy(out->p, u.p, u.n * sizeof *u.p);
}
typedef struct { const Bones *bones; size_t w; float k; float *off; } Offs;
static void off_some(void *of, size_t from, size_t to) {
    const Offs *o = of;
    for (size_t i = from; i < to; i++) {
        float x = ((float)(i % o->w) + 0.5f) * o->k, y = ((float)(i / o->w) + 0.5f) * o->k, best = FLT_MAX;
        for (size_t j = 0; j < o->bones->n; j++) {
            const Bone *b = &o->bones->p[j];
            float dx = b->b.c[0] - b->a.c[0], dy = b->b.c[1] - b->a.c[1], ex = x - b->a.c[0], ey = y - b->a.c[1];
            float t = withinf((dx * ex + dy * ey) / mostf(dx * dx + dy * dy, 1e-6f), 0.f, 1.f);
            best = leastf(best, (hypotf(ex - dx * t, ey - dy * t) - b->r) / b->soft);
        }
        o->off[i] = best;
    }
}
static float step_two(V3 a, V3 b) { float s = -0.f; for (int c = 0; c < 3; c++) s += sq((a.c[c] - b.c[c]) * (c ? 2.f : 1.f)); return s; }
typedef struct { const V3 *px; const Knows *fore, *back; float *says; } Says;
static void says_some(void *of, size_t from, size_t to) { const Says *s = of; for (size_t i = from; i < to; i++) s->says[i] = withinf(known(s->fore, s->px[i]) - known(s->back, s->px[i]), -5.f, 5.f); }
/// A subject before a scene of its own, rocks or a hall, whose edges say nothing of what is right behind it: grown from the lines it lies
/// about, by which colours are on them and which are far from them, out to where the picture has an edge.
static Found by_bones(Mem *m, const PlateOf *p, const float *within, const Bones *bones, unsigned threads) {
    size_t w, h;
    float k;
    V3s small = smaller(m, p, 256.f, &w, &h, &k, threads);
    size_t n = w * h;
    Floats off = {0}, is = {0}, says = {0}, lean = {0}, fw = {0}, bw = {0};
    Flags out = {0}, mask = {0};
    V2s part = {0};
    // How far each pixel is outside of what the lines reach: 0 at the least, 1 where the outline is likely.
    SIZED(m, off, n);
    share(n, 1024, threads, off_some, &(Offs){bones, w, k, off.p});
    SIZED(m, out, n);
    // What runs out of a picture runs out below, or where a line of it does: else its rim would be a free outline.
    for (size_t i = 0; i < n; i++) { size_t x = i % w, y = i / w; out.p[i] = off.p[i] > 9.f || ((y < 2 || x < 2 || x + 2 >= w) && off.p[i] > 0.3f) || out_of(within, i, w, k); }
    // Parting two that look alike costs much, and little where the colour steps.
    SIZED(m, part, n);
    float sum = 0.f, many = 0.f;
    for (size_t i = 0; i < n; i++) {
        bool is_x = i % w + 1 < w, is_y = i / w + 1 < h;
        part.p[i] = (V2){{is_x ? step_two(small.p[i], small.p[i + 1]) : -1.f, is_y ? step_two(small.p[i], small.p[i + w]) : -1.f}};
        for (int c = 0; c < 2; c++) if (c ? is_y : is_x) { sum += part.p[i].c[c]; many += 1.f; }
    }
    float usual = mostf(sum / mostf(many, 1.f), 1e-6f);
    for (size_t i = 0; i < n; i++) for (int c = 0; c < 2; c++) part.p[i].c[c] = (c ? i / w + 1 < h : i % w + 1 < w) ? 0.12f + 3.5f * expf(-part.p[i].c[c] / usual) : 0.f;
    SIZED(m, is, n);
    SIZED(m, says, n);
    SIZED(m, lean, n);
    SIZED(m, fw, n);
    SIZED(m, bw, n);
    for (size_t i = 0; i < n; i++) is.p[i] = out.p[i] || off.p[i] > 1.f ? 0.f : 1.f;
    for (int round = 0; round < 5; round++) {
        for (size_t i = 0; i < n; i++) {
            float x = is.p[i], d = off.p[i];
            fw.p[i] = d < 0.f ? 1.f : x > 0.5f ? 0.5f : 0.f;
            // What is near and yet not it says most of what is behind it.
            bw.p[i] = x <= 0.5f ? (d < 6.f ? 1.f : 0.4f) : d > 1.8f ? 0.5f : 0.f;
        }
        Lots fore = heaps_of(m, &small, &fw, 7), back = heaps_of(m, &small, &bw, 9);
        Knows kf = knows(&fore), kb = knows(&back);
        share(n, 1024, threads, says_some, &(Says){small.p, &kf, &kb, says.p});
        // A white figure in white mist: its colour tells as much as it tells apart what is surely it from what is likely not.
        float in = 0.f, in_n = 0.f, by = 0.f, by_n = 0.f;
        for (size_t i = 0; i < n; i++) {
            if (off.p[i] < 0.f) { in += says.p[i]; in_n += 1.f; }
            if (off.p[i] >= 2.f && off.p[i] < 6.f) { by += says.p[i]; by_n += 1.f; }
        }
        float tells = withinf((in / mostf(in_n, 1.f) - by / mostf(by_n, 1.f)) / 6.f, 0.1f, 1.f);
        for (size_t i = 0; i < n; i++)
            lean.p[i] = out.p[i] ? -20.f : off.p[i] < -0.15f ? 20.f : says.p[i] * 0.6f * tells + withinf((1.f - off.p[i]) * (round < 2 ? 1.6f : 1.1f), -2.6f, 1.6f);
        subject_cheapest(m, &lean, &part, w, h, threads, &is);
    }
    SIZED(m, mask, n);
    for (size_t i = 0; i < n; i++) mask.p[i] = is.p[i] > 0.5f;
    keep_main(m, &mask, w, h);
    return refined(m, p, &mask, w, h, k, threads);
}

// ---- the subject
/// The pixels whose middles are in an outline.
static Flags inside(Mem *m, const V2s *p, size_t w, size_t h) {
    Flags out = {0};
    Floats x = {0};
    SIZED(m, out, w * h);
    FILL(out, 0);
    for (size_t y = 0; y < h; y++) {
        float at = (float)y + 0.5f;
        x.n = 0;
        for (size_t i = 0; i < p->n; i++) {
            V2 a = p->p[i], b = p->p[i + 1 < p->n ? i + 1 : 0];
            if ((a.c[1] > at) != (b.c[1] > at)) PUSH(m, x, a.c[0] + (at - a.c[1]) / (b.c[1] - a.c[1]) * (b.c[0] - a.c[0]));
        }
        for (size_t i = 1; i < x.n; i++) for (size_t j = i; j && rank(x.p[j]) < rank(x.p[j - 1]); j--) { float t = x.p[j]; x.p[j] = x.p[j - 1]; x.p[j - 1] = t; }
        for (size_t i = 0; i + 1 < x.n; i += 2) {
            size_t a = to_place(mostf(ceilf(x.p[i] - 0.5f), 0.f));
            float b = leastf(floorf(x.p[i + 1] - 0.5f), (float)w - 1.f);
            if (b >= 0.f) for (size_t j = a; j <= to_place(b); j++) AT(out, y * w + j) = 1;
        }
    }
    return out;
}
static float runs(const CutOf *c, size_t n, size_t first, size_t step) {
    size_t on = 0;
    for (size_t i = 0; i < n; i++) on += AT(c->mask, first + i * step) != 0;
    return (float)on / (float)n;
}
/// What was found, kept for the caller.
static bool done(Mem *m, CutOf *out, const PlateOf *p, const Flags *mask, const char *how, float sure, const CutNotes *notes) {
    const CutOf was = *out;
    *out = (CutOf){.w = p->w, .h = p->h, .how = how, .sure = sure};
    copy(out->box, was.box, sizeof was.box);
    SIZED(m, out->mask, mask->n);
    copy(out->mask.p, mask->p, mask->n);
    for (size_t i = 0; notes && i < notes->n; i++) PUSH(m, out->notes, notes->p[i]);
    size_t w = p->w, h = p->h;
    out->runs[0] = runs(out, h, 0, w) > 0.02f;
    out->runs[1] = runs(out, w, 0, 1) > 0.02f;
    out->runs[2] = runs(out, h, w - 1, w) > 0.02f;
    out->runs[3] = runs(out, w, (h - 1) * w, 1) > 0.02f;
    return true;
}
static bool found(Mem *m, Mem *own, const PlateOf *p, const Json *says, const void *file, size_t bytes, unsigned threads, CutOf *out, const char **why) {
    size_t w = p->w, h = p->h, n = w * h, clear = 0;
    const Json *v;
    Flags on = {0};
    if (file) {
        PlateOf q;
        if (!snap_read(own, file, bytes, w > h ? w : h, threads, &q, why)) { *why = ask_say(m, "mask: %s", *why); return false; }
        if (fabsf((float)q.w / (float)q.h - (float)w / (float)h) > 0.02f) {
            *why = ask_say(m, "the mask is %zu x %zu and the picture %zu x %zu: they should be of one shape", q.w, q.h, w, h);
            return false;
        }
        bool holes = false;
        for (size_t i = 0; i < q.px.n; i++) holes |= q.px.p[i].c[3] < 128;
        SIZED(own, on, n);
        for (size_t i = 0; i < n; i++) {
            size_t x = i % w * q.w / w, y = i / w * q.h / h;
            const uint8_t *c = AT(q.px, (y < q.h ? y : q.h - 1) * q.w + (x < q.w ? x : q.w - 1)).c;
            on.p[i] = holes ? c[3] >= 128 : c[0] + c[1] + c[2] >= 384;
        }
        float part = some(&on);
        if (!(part >= 0.002f && part < 0.995f)) { *why = "the mask holds nothing, or all: it should be white where the subject is, or clear where it is not"; return false; }
        return done(m, out, p, &on, "mask", 1.f, NULL);
    }
    if ((v = json_get(says, "polygon"))->kind != JSON_NULL) {
        V2s raw = {0};
        V2 at;
        bool good = v->kind == JSON_LIST && v->n >= 3;
        for (size_t i = 0; good && i < v->n; i++) { good = spot(json_at(v, i), &at); PUSH(own, raw, at); }
        if (!good) { *why = "polygon is [[x, y], [x, y], [x, y], ...] round the subject"; return false; }
        bool sh = subject_shares(&raw);
        for (size_t i = 0; i < raw.n; i++) raw.p[i] = snap_place(p, raw.p[i], sh);
        on = inside(own, &raw, w, h);
        if (some(&on) < 0.002f) { *why = "the polygon holds nothing of the picture: its places are pixels of the file, or shares of it from 0 to 1"; return false; }
        return done(m, out, p, &on, "polygon", 0.9f, NULL);
    }
    for (size_t i = 0; i < n; i++) clear += p->px.p[i].c[3] < 128;
    float gone = (float)clear / (float)n;
    if (gone >= 0.02f && gone < 0.998f) {
        SIZED(own, on, n);
        for (size_t i = 0; i < n; i++) on.p[i] = p->px.p[i].c[3] >= 128;
        return done(m, out, p, &on, "alpha", 1.f, NULL);
    }
    float box[4], *within = NULL;
    if ((v = json_get(says, "box"))->kind != JSON_NULL) {
        Floats a = {0};
        double x;
        for (size_t i = 0; v->kind == JSON_LIST && i < v->n; i++) if (json_f64(json_at(v, i), &x)) PUSH(own, a, (float)x);
        if (a.n != 4) { *why = "box is [left, top, right, bottom]"; return false; }
        V2 ends[2] = {{{a.p[0], a.p[1]}}, {{a.p[2], a.p[3]}}};
        bool sh = subject_shares(&(V2s){ends, 2, 2});
        V2 lo = snap_place(p, ends[0], sh), hi = snap_place(p, ends[1], sh);
        if (hi.c[0] - lo.c[0] < 4.f || hi.c[1] - lo.c[1] < 4.f || lo.c[0] > (float)w || lo.c[1] > (float)h) {
            *why = "box is [left, top, right, bottom] in the file's pixels, or in shares of it from 0 to 1";
            return false;
        }
        box[0] = lo.c[0]; box[1] = lo.c[1]; box[2] = hi.c[0]; box[3] = hi.c[1];
        within = box;
        copy(out->box, box, sizeof box);
    }
    Bones bones = skeleton(own, p, says);
    Found first;
    bool is = by_colour(own, p, within, false, threads, &first);
    // One that runs out of the picture was taken for its ground.
    if ((!is || first.sure < 0.5f) && !within && !bones.n) { Found by; if (by_colour(own, p, NULL, true, threads, &by) && some(&by.mask) < 0.85f && (!is || by.sure > first.sure)) { first = by; is = true; } }
    // A box close round a thing has little ground in it to go by. Where the rim of the whole picture is plain, that says more: then the box only says which of what lies before it.
    if (within) {
        Found all;
        if (by_colour(own, p, NULL, false, threads, &all) && all.sure >= 0.5f) {
            CutOf c = {.w = w, .h = h, .mask = all.mask};
            copy(c.box, box, sizeof box);
            subject_boxed(&c);
            size_t both = 0, one = 0, its = 0;
            for (size_t i = 0; i < n; i++) { both += c.mask.p[i] && is && first.mask.p[i]; one += is && first.mask.p[i]; its += c.mask.p[i] != 0; }
            if ((float)its > 0.1f * (box[2] - box[0]) * (box[3] - box[1]) && (!is || (float)both > 0.6f * (float)one)) { first = all; is = true; }
        }
    }
    const char *how = within ? "box and colour" : "colour";
    // A plain ground says all by itself; a painted scene does not, and then the body's lines do.
    if ((is && first.sure >= 0.5f) || (!bones.n && !within)) {
        if (!is) { *why = NOT_FOUND; return false; }
        return done(m, out, p, &first.mask, how, first.sure, &first.notes);
    }
    bool guessed = within && !bones.n;
    if (guessed) {
        // What a box is drawn round stands in the middle of it.
        float x = (box[0] + box[2]) / 2.f, y = box[3] - box[1], wide_ = box[2] - box[0];
        PUSH(own, bones, (Bone){{{x, box[1] + y * 0.12f}}, {{x, box[1] + y * 0.8f}}, wide_ * 0.13f, wide_ * 0.2f});
    } else how = "landmarks and colour";
    Found by = by_bones(own, p, within, &bones, threads);
    if (some(&by.mask) < 0.004f) {
        if (!is) { *why = NOT_FOUND; return false; }
        return done(m, out, p, &first.mask, how, first.sure, &first.notes);
    }
    if (guessed) PUSH(own, by.notes, "the subject was guessed from the middle of the box, before a ground as rich as it is: a polygon finds it better, or, of a person's body, landmarks (head_top, chin, shoulder_l, shoulder_r, pelvis, wrist_l, ..)");
    return done(m, out, p, &by.mask, how, leastf(by.sure, 0.7f), &by.notes);
}
void subject_boxed(CutOf *c) {
    if (!(c->box[2] > c->box[0]) || c->mask.n != c->w * c->h) return;
    for (size_t i = 0; i < c->mask.n; i++) { const float x = (float)(i % c->w), y = (float)(i / c->w); if (x < c->box[0] || y < c->box[1] || x >= c->box[2] || y >= c->box[3]) c->mask.p[i] = 0; }
}
bool subject_of(Mem *m, const PlateOf *p, const Json *says, const void *mask, size_t n, unsigned threads, CutOf *out, const char **why) {
    Mem own;
    mem_open(&own);
    *out = (CutOf){0};
    bool is = found(m, &own, p, says, mask, n, threads, out, why);
    mem_close(&own);
    return is;
}
void subject_bounds(const CutOf *c, size_t out[4]) {
    out[0] = c->w; out[1] = c->h; out[2] = out[3] = 0;
    for (size_t i = 0; i < c->mask.n; i++) {
        size_t x = i % c->w, y = i / c->w;
        if (!c->mask.p[i]) continue;
        if (x < out[0]) out[0] = x;
        if (y < out[1]) out[1] = y;
        if (x + 1 > out[2]) out[2] = x + 1;
        if (y + 1 > out[3]) out[3] = y + 1;
    }
}
