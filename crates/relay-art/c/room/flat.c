// Plaster, plates and mouldings: the workbench's part of src/world/room/shell.rs.
#include "room/shop.h"

/// Which point stands at a place, to a hundredth of a millimetre.
typedef struct { int64_t x, z; uint32_t id; bool is; } Known;
LIST(Known, Knowns);
typedef struct { Mem *m; const Sheet *h; Field y; Knowns at; size_t n; } Net;
static void known(Net *n, Known k) {
    size_t i = noise_hash((int32_t)k.x, (int32_t)k.z, 0, 0) & (n->at.n - 1);
    while (n->at.p[i].is) i = (i + 1) & (n->at.n - 1);
    n->at.p[i] = k;
}
static uint32_t point(Net *n, double x, double z) { return skin_point(n->m, n->h->k, sheet_at(n->h, d3(x, n->y.f(n->y.of, x, z), z))); }
static uint32_t shared(Net *n, D2 q) {
    Known k = {whole(round(q.c[0] * 1e5)), whole(round(q.c[1] * 1e5)), 0, true};
    if (n->n * 2 >= n->at.n) {
        Knowns was = n->at;
        n->at = (Knowns){0};
        SIZED(n->m, n->at, was.n ? was.n * 2 : 64);
        for (size_t i = 0; i < was.n; i++) if (was.p[i].is) known(n, was.p[i]);
    }
    for (size_t i = noise_hash((int32_t)k.x, (int32_t)k.z, 0, 0) & (n->at.n - 1); n->at.p[i].is; i = (i + 1) & (n->at.n - 1)) if (n->at.p[i].x == k.x && n->at.p[i].z == k.z) return n->at.p[i].id;
    k.id = point(n, q.c[0], q.c[1]);
    known(n, k);
    n->n++;
    return k.id;
}
static V2 flat(D2 q) { return uv2((float)q.c[0], (float)q.c[1]); }
void joiner_sheet(Shop *s, const char *mat, Rect r, double step, double t, Field y, Field on) {
    static const size_t ROUND[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    Mem *m = s->w.m; const double *c0 = r.c;
    step = step * (double)(1u << lower_n(s->w.level, 3));
    size_t nx = upper_n(many_of(round((c0[1] - c0[0]) / step)), 1), nz = upper_n(many_of(round((c0[3] - c0[2]) / step)), 1);
    Sheet h = cloths_new(s, mat); Net net = {.m = m, .h = &h, .y = y};
    for (size_t i = 0; i < nx; i++) for (size_t j = 0; j < nz; j++) {
        D2 c[4], poly[8]; double v[4]; bool any = false, broken[8]; int n = 0;
        for (int k = 0; k < 4; k++) {
            c[k] = d2(c0[0] + (c0[1] - c0[0]) * (double)(i + ROUND[k][0]) / (double)nx, c0[2] + (c0[3] - c0[2]) * (double)(j + ROUND[k][1]) / (double)nz);
            v[k] = on.f ? on.f(on.of, c[k].c[0], c[k].c[1]) : 1.;
            any |= !(v[k] < 0.);
        }
        if (!any) continue;
        // The cell cut where it ends.
        for (int a = 0; a < 4; a++) {
            int b = (a + 1) % 4;
            if (v[a] >= 0.) { poly[n] = c[a]; broken[n++] = false; }
            if ((v[a] >= 0.) != (v[b] >= 0.)) { double q = within(v[a] / (v[a] - v[b]), 0.02, 0.98); poly[n] = d2(c[a].c[0] + (c[b].c[0] - c[a].c[0]) * q, c[a].c[1] + (c[b].c[1] - c[a].c[1]) * q); broken[n++] = v[a] >= 0.; }
        }
        if (n < 3) continue;
        uint32_t id[8];
        for (int a = 0; a < n; a++) id[a] = shared(&net, poly[a]);
        for (int a = 1; a + 1 < n; a++) skin_tri(m, h.k, (uint32_t[]){id[0], id[a], id[a + 1]}, (V2[]){flat(poly[0]), flat(poly[a]), flat(poly[a + 1])});
        // Its broken edge, back to what it was laid on.
        for (int a = 0; a < n; a++) {
            if (!broken[a]) continue;
            D2 p = poly[a], q = poly[(a + 1) % n]; float l = (float)hypot(q.c[0] - p.c[0], q.c[1] - p.c[1]); uint32_t e[4];
            e[0] = point(&net, p.c[0], p.c[1]);
            e[1] = point(&net, q.c[0], q.c[1]);
            e[2] = skin_point(m, h.k, sheet_at(&h, d3(p.c[0], y.f(y.of, p.c[0], p.c[1]) + t, p.c[1])));
            e[3] = skin_point(m, h.k, sheet_at(&h, d3(q.c[0], y.f(y.of, q.c[0], q.c[1]) + t, q.c[1])));
            skin_quad(m, h.k, (uint32_t[]){e[1], e[0], e[2], e[3]}, (V2[]){uv2(l, 0.f), uv2(0.f, 0.f), uv2(0.f, (float)t), uv2(l, (float)t)});
        }
    }
    cloths_end(s, &h, false);
}
static float apart(D3 a, D3 b) { double sum = -0.; for (int k = 0; k < 3; k++) sum += square(b.c[k] - a.c[k]); return (float)sqrt(sum); }
void joiner_sheet_of(Shop *s, const char *mat, D3Rows lines) {
    Mem *m = s->w.m; Sheet h = cloths_new(s, mat);
    for (size_t w = 0; w + 1 < lines.n; w++) {
        D3s a = lines.p[w], b = lines.p[w + 1]; float run = 0.f;
        for (size_t i = 0; i + 1 < a.n; i++) {
            float l = apart(a.p[i], a.p[i + 1]), up = apart(a.p[i], AT(b, i)); const D3 at[4] = {a.p[i], a.p[i + 1], AT(b, i + 1), b.p[i]}; uint32_t id[4];
            for (int k = 0; k < 4; k++) id[k] = skin_point(m, h.k, sheet_at(&h, at[k]));
            skin_quad(m, h.k, id, (V2[]){uv2(run, 0.f), uv2(run + l, 0.f), uv2(run + l, up), uv2(run, up)});
            run += l;
        }
    }
    cloths_end(s, &h, false);
}
void joiner_cut_front(Shop *s, const char *mat, D2 lo, D2 hi, double y, double t, double c, double r) {
    D2s o = joiner_cut8(s->w.m, hi.c[0] - lo.c[0], hi.c[1] - lo.c[1], c);
    ON(s, xf_at(d3((lo.c[0] + hi.c[0]) / 2., y, (lo.c[1] + hi.c[1]) / 2.), d3(90., 0., 0.))) joiner_plate(s, mat, o, -t, 0., r, 0.);
}
void joiner_mould(Shop *s, const char *mat, double x0, double x1, double z, D2s prof) {
    Mem *m = s->w.m; Sheet h = cloths_new(s, mat); float v = 0.f, u = (float)(x1 - x0);
    for (size_t i = 0; i + 1 < prof.n; i++) {
        D2 a = prof.p[i], b = prof.p[i + 1]; float l = (float)hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]); uint32_t id[4];
        const D3 at[4] = {d3(x0, -a.c[0], z + a.c[1]), d3(x1, -a.c[0], z + a.c[1]), d3(x1, -b.c[0], z + b.c[1]), d3(x0, -b.c[0], z + b.c[1])};
        for (int k = 0; k < 4; k++) id[k] = skin_point(m, h.k, sheet_at(&h, at[k]));
        skin_quad(m, h.k, id, (V2[]){uv2(0.f, v), uv2(u, v), uv2(u, v + l), uv2(0.f, v + l)});
        v += l;
    }
    for (int far = 0; far < 2; far++) {
        uint32_t first = (uint32_t)h.k->p.n;
        for (size_t i = 0; i < prof.n; i++) skin_point(m, h.k, sheet_at(&h, d3(far ? x1 : x0, -prof.p[i].c[0], z + prof.p[i].c[1])));
        for (uint32_t i = 1; i + 1 < prof.n; i++) {
            uint32_t q = far ? i + 1 : i, r = far ? i : i + 1;
            skin_tri(m, h.k, (uint32_t[]){first, first + q, first + r}, (V2[]){flat(prof.p[0]), flat(prof.p[q]), flat(prof.p[r])});
        }
    }
    cloths_end(s, &h, false);
}
static double turned_over(const void *of, double x, double z) { const Field *f = of; return -f->f(f->of, x, z); }
void joiner_sheet_flat(Shop *s, const char *mat, double w, double d, double step, Field z) { ON(s, xf_at(d3(0., 0., 0.), d3(-90., 0., 0.))) joiner_sheet(s, mat, rect(0., w, 0., d), step, 0., (Field){turned_over, &z}, (Field){0}); }
void joiner_sheet_under(Shop *s, const char *mat, double w, double d, double step, Field z, double t, Field on) { ON(s, xf_at(d3(0., d, 0.), d3(90., 0., 0.))) joiner_sheet(s, mat, rect(0., w, 0., d), step, t, z, on); }
double lay_none(const void *of, double x, double z) { (void)of; (void)x; (void)z; return 0.; }

static D3s line(Mem *m, D2s a, D2s b, double by, double z) {
    D3s o = {0};
    for (size_t i = 0; i < a.n; i++) {
        D2 p = a.p[i];
        if (by > 0. || by < 0.) { D2 q = AT(b, i), d = d2(q.c[0] - p.c[0], q.c[1] - p.c[1]); double l = most(hypot(d.c[0], d.c[1]), 1e-9); p = d2(p.c[0] + d.c[0] / l * by, p.c[1] + d.c[1] / l * by); }
        PUSH(m, o, d3(p.c[0], p.c[1], z));
    }
    return o;
}
void joiner_tube_flat(Shop *s, const char *mat, D2s o, D2s i, double z0, double z1) {
    Mem *m = s->w.m; double e = least(0.0035, (z1 - z0) / 3.);
    joiner_tube_of(s, mat, ROWS3(line(m, o, i, 0., z0), line(m, o, i, 0., z1 - e), line(m, o, i, e, z1), line(m, i, o, e, z1), line(m, i, o, 0., z1 - e), line(m, i, o, 0., z0)));
}
void lay_back(Shop *s, Rects of, double t) {
    for (size_t i = 0; i < of.n; i++) {
        const double *r = of.p[i].c; const D2 at[4] = {d2(r[0], r[2]), d2(r[1], r[2]), d2(r[1], r[3]), d2(r[0], r[3])}; uint32_t id[4]; Sheet h = cloths_new(s, "Plaster");
        for (int k = 0; k < 4; k++) id[k] = skin_point(s->w.m, h.k, sheet_at(&h, d3(at[k].c[0], t, at[k].c[1])));
        skin_quad(s->w.m, h.k, (uint32_t[]){id[1], id[0], id[3], id[2]}, (V2[]){flat(at[1]), flat(at[0]), flat(at[3]), flat(at[2])});
        cloths_end(s, &h, false);
    }
}
D2s lay_once(D2s o) { size_t n = 0; for (size_t i = 0; i < o.n; i++) if (!i || o.p[i].c[0] != o.p[n - 1].c[0] || o.p[i].c[1] != o.p[n - 1].c[1]) o.p[n++] = o.p[i]; o.n = n; return o; }
