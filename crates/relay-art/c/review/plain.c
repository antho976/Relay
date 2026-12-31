// What stands before a plain ground: the ground is one colour that at most changes slowly, so what it is behind the thing is known from the rim of the picture. No Rust before it.
#include "base/safe.h"
#include "review/cut.h"

enum { TERMS = 6 };
static void terms(const PlateOf *p, size_t i, double t[TERMS]) {
    const double x = (double)(i % p->w) / (double)p->w - .5, y = (double)(i / p->w) / (double)p->h - .5;
    t[0] = 1.; t[1] = x; t[2] = y; t[3] = x * x; t[4] = x * y; t[5] = y * y;
}
/// The least squares of three colours by those terms; false: nothing to go by.
static bool solved(double a[TERMS][TERMS + 3], double fit[3][TERMS]) {
    for (int i = 0; i < TERMS; i++) {
        int best = i;
        for (int k = i + 1; k < TERMS; k++) if (fabs(a[k][i]) > fabs(a[best][i])) best = k;
        if (!(fabs(a[best][i]) > 1e-9)) return false;
        for (int c = 0; c < TERMS + 3; c++) { const double x = a[i][c]; a[i][c] = a[best][c]; a[best][c] = x; }
        for (int k = 0; k < TERMS; k++) if (k != i) { const double by = a[k][i] / a[i][i]; for (int c = i; c < TERMS + 3; c++) a[k][c] -= by * a[i][c]; }
    }
    for (int c = 0; c < 3; c++) for (int i = 0; i < TERMS; i++) fit[c][i] = a[i][TERMS + c] / a[i][i];
    return true;
}
static V3 ground_at(const PlateOf *p, double fit[3][TERMS], size_t i) {
    double t[TERMS];
    V3 o = {{0.f, 0.f, 0.f}};
    terms(p, i, t);
    for (int c = 0; c < 3; c++) { double s = 0.; for (int k = 0; k < TERMS; k++) s += fit[c][k] * t[k]; o.c[c] = (float)s; }
    return o;
}
bool subject_plain(Mem *to, const PlateOf *p, unsigned threads, Flags *out, Flags *unsure) {
    const size_t w = p->w, h = p->h, n = w * h, ring = (w < h ? w : h) / 50 + 2;
    size_t clear = 0;
    *out = *unsure = (Flags){0};
    if (w < 32 || h < 32 || p->px.n != n) return false;
    SIZED(to, *out, n);
    SIZED(to, *unsure, n);
    FILL(*unsure, 0);
    for (size_t i = 0; i < n; i++) clear += p->px.p[i].c[3] < 128;
    if (clear * 50 >= n) { for (size_t i = 0; i < n; i++) out->p[i] = p->px.p[i].c[3] >= 128; return clear < n; }
    Mem own;
    mem_open(&own);
    V3s lab = {0};
    Ids rim = {0};
    SIZED(&own, lab, n);
    subject_labs(p->px.p, n, threads, lab.p);
    for (size_t i = 0; i < n; i++) { const size_t x = i % w, y = i / w; if (x < ring || y < ring || x + ring >= w || y + ring >= h) PUSH(&own, rim, (uint32_t)i); }
    // From the middle colour of the rim to what goes with it, a few times over: a thing that runs out of the picture falls out.
    double fit[3][TERMS] = {{0.}};
    for (int c = 0; c < 3; c++) { Floats f = {0}; for (size_t i = 0; i < rim.n; i++) PUSH(&own, f, lab.p[rim.p[i]].c[c]); subject_sort(&own, &f); fit[c][0] = (double)AT(f, f.n / 2); }
    float within_ = .12f, spread = 0.f;
    size_t in = 0;
    bool is = true;
    for (int round = 0; round < 6 && is; round++) {
        double a[TERMS][TERMS + 3] = {{0.}}, sum = 0.;
        in = 0;
        for (size_t i = 0; i < rim.n; i++) {
            const V3 v = lab.p[rim.p[i]], off = sub(v, ground_at(p, fit, rim.p[i]));
            if (!(len(off) < within_)) continue;
            double t[TERMS];
            terms(p, rim.p[i], t);
            in++;
            sum += (double)dot(off, off);
            for (int k = 0; k < TERMS; k++) { for (int c = 0; c < TERMS; c++) a[k][c] += t[k] * t[c]; for (int c = 0; c < 3; c++) a[k][TERMS + c] += t[k] * (double)v.c[c]; }
        }
        is = in * 2 > rim.n && solved(a, fit);
        spread = (float)sqrt(sum / (double)(in ? in : 1));
        within_ = withinf(4.f * spread, .02f, .12f);
    }
    // A blurred room is smooth too, but no even colour.
    in = 0;
    const float far = withinf(4.f * spread, .02f, .05f);
    for (size_t i = 0; i < rim.n; i++) in += len(sub(lab.p[rim.p[i]], ground_at(p, fit, rim.p[i]))) < far;
    is = is && spread < .016f && in * 10 > rim.n * 7;
    if (is) {
        Ids go = {0};
        Flags ground = {0};
        SIZED(&own, ground, n);
        // 1: the ground's own colour, from the rim inwards; 2: what darkens slowly from there on, as a shadow does.
        FILL(ground, 0);
        for (size_t i = 0; i < rim.n; i++) if (len(sub(lab.p[rim.p[i]], ground_at(p, fit, rim.p[i]))) < far) { ground.p[rim.p[i]] = 1; PUSH(&own, go, rim.p[i]); }
        const float step = 8.f / (float)(w > h ? w : h);
        for (int kind = 1; kind < 3; kind++) {
            for (size_t k = 0; k < go.n; k++) {
                const size_t i = go.p[k], x = i % w, y = i / w, by[4] = {x ? i - 1 : i, x + 1 < w ? i + 1 : i, y ? i - w : i, y + 1 < h ? i + w : i};
                for (int c = 0; c < 4; c++) {
                    const size_t o = by[c];
                    if (ground.p[o]) continue;
                    const V3 off = sub(lab.p[o], ground_at(p, fit, o));
                    if (kind == 1 ? !(len(off) < far) : !(len(sub(lab.p[o], lab.p[i])) < step && off.c[0] < 0.f && hypotf(off.c[1], off.c[2]) < .03f)) continue;
                    ground.p[o] = (uint8_t)kind;
                    PUSH(&own, go, (uint32_t)o);
                }
            }
        }
        for (size_t i = 0; i < n; i++) { out->p[i] = ground.p[i] != 1; unsure->p[i] = ground.p[i] == 2; }
        // Specks are none of it; and what is seen through it is ground again, where that is no mere glint.
        Ids of = {0};
        CutLumps l = {0};
        subject_pieces(&own, out->p, w, h, true, &of, &l);
        for (size_t i = 0; i < n; i++) if (of.p[i] != UINT32_MAX && AT(l, of.p[i]).n * 4000 < n) out->p[i] = 0;
        Flags same = {0};
        SIZED(&own, same, n);
        for (size_t i = 0; i < n; i++) same.p[i] = out->p[i] && !unsure->p[i] && len(sub(lab.p[i], ground_at(p, fit, i))) < far * .5f;
        l = (CutLumps){0};
        subject_pieces(&own, same.p, w, h, false, &of, &l);
        for (size_t i = 0; i < n; i++) if (of.p[i] != UINT32_MAX && AT(l, of.p[i]).n * 4000 > n) out->p[i] = 0;
        // What is hardly another colour than the ground may as well be the ground, where that is not even to begin with: then nobody can tell.
        size_t on = 0, faint = 0;
        for (size_t i = 0; i < n; i++) if (out->p[i]) { on++; faint += !unsure->p[i] && len(sub(lab.p[i], ground_at(p, fit, i))) < far * 2.f; }
        is = on * 300 > n && on * 10 < n * 9 && (spread < .004f || faint * 25 < on);
    }
    mem_close(&own);
    return is;
}
