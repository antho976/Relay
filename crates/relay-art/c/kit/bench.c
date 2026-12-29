// What every style is put together with: blocks, plates and profiles, and the planes they are cut off at.
#include "kit/in.h"
#include "world/props.h"
#include <stdlib.h>

void snap_seed(Bench *b, uint64_t id, bool shared) {
    uint64_t of = shared ? b->set : b->own;
    b->w.cut = rolls_new(of, id * 2 + 1);
    b->w.d = rolls_new(of, id * 2);
}
Map snap_flat(void) { return FLAT_; }

/// One place along a block: where, how far in its section is there, and how uneven.
typedef struct { double at, in; bool mid; } Station;
void snap_block(Bench *b, size_t mat, D3 lo, D3 hi, Hew h, Map at) {
    Works *w = &b->w; Mem *m = w->m; Skin *k = mason_part(w, mat); D3 half, mid;
    for (int a = 0; a < 3; a++) { half.c[a] = (hi.c[a] - lo.c[a]) / 2.; mid.c[a] = (hi.c[a] + lo.c[a]) / 2.; }
    float shift[2]; shift[0] = (float)(NEXT(w->cut) * 7.); shift[1] = (float)(NEXT(w->cut) * 7.);
    if (half.c[0] <= 1e-5 || half.c[1] <= 1e-5 || half.c[2] <= 1e-5) return;
    int L = h.along;
    if (L < 0) { L = 0; for (int a = 1; a < 3; a++) if (half.c[a] > half.c[L] + 1e-9) L = a; }
    const int A = (L + 1) % 3, B = (L + 2) % 3;
    double small_ = least(least(half.c[0], half.c[1]), half.c[2]), bevel = least(h.bevel, small_ * 0.45), rough = least(h.rough, small_ * 0.3), l = half.c[L];
    const bool gone[6] = {h.bare >> (A * 2 + 1) & 1, h.bare >> (B * 2 + 1) & 1, h.bare >> (A * 2) & 1, h.bare >> (B * 2) & 1, h.bare >> (L * 2) & 1, h.bare >> (L * 2 + 1) & 1};   // +A +B -A -B -L +L
    size_t from = k->tris.n; int steps = w->level ? 1 : h.steps < 1 ? 1 : h.steps;
    if (w->level) { bevel = 0.; rough *= 0.5; h.pillow = 0.; }
    Station st[16]; size_t n = 0;
    if (steps > 12) steps = 12;
    if (bevel > 0. && !gone[4]) st[n++] = (Station){-l, bevel, false};
    st[n++] = (Station){gone[4] || bevel <= 0. ? -l : -l + bevel, 0., false};
    for (int i = 1; i < steps; i++) { double t = ((double)i + FROM(w->cut, -0.2, 0.2)) / steps; st[n++] = (Station){-l + 2. * l * t, 0., true}; }
    st[n++] = (Station){gone[5] || bevel <= 0. ? l : l - bevel, 0., false};
    if (bevel > 0. && !gone[5]) st[n++] = (Station){l, bevel, false};
    // Its section: two points a corner, one where nothing is off; and one amid the face that looks away from a bare side, when that stands out.
    int out = -1;
    if (h.pillow > 0.) for (int f = 0; f < 4; f++) if (!gone[f] && gone[(f + 2) % 4]) out = f;
    uint32_t id[16][9]; double v[10] = {0.}; D3 p[16][9]; size_t round = 8 + (out >= 0);
    int face_of[9];                                                                            // of the strip after each point: its face, or -1 for an edge
    for (size_t i = 0; i < n; i++) {
        double off[4], ja[4], jb[4];
        for (int c = 0; c < 4; c++) {                                                          // the corners +A+B, -A+B, -A-B, +A-B
            bool shut = gone[c] || gone[(c + 1) % 4];
            double e = h.rough > 0. ? bevel * FROM(w->cut, 0.7, 1.4) : bevel, chip = NEXT(w->cut), more = FROM(w->cut, 1.5, 3.5);
            if (h.rough > 0. && chip < 0.12 && steps > 1) e = least(e * more, least(bevel + 0.022, small_ * 0.6));
            off[c] = shut ? 0. : e;
            ja[c] = FROM(w->cut, -rough, rough); jb[c] = FROM(w->cut, -rough, rough);
            if (gone[c % 2 ? 2 : 0] && (c == 0 || c == 3)) ja[c] = 0.;
        }
        double in = st[i].in, pa = half.c[A] - in, pb = half.c[B] - in;
        const double sa[4] = {1., -1., -1., 1.}, sb[4] = {1., 1., -1., -1.};
        size_t at_ = 0;
        for (int f = 0; f < 4; f++) {
            // The face f lies between corner f - 1 and corner f.
            int c0 = (f + 3) % 4, c1 = f; bool on_a = f % 2 == 0;
            for (int e = 0; e < 2; e++) {
                int c = e ? c1 : c0; D3 q = {{0., 0., 0.}};
                q.c[L] = st[i].at; q.c[A] = sa[c] * pa + ja[c]; q.c[B] = sb[c] * pb + jb[c];
                if (on_a) q.c[B] -= sb[c] * off[c]; else q.c[A] -= sa[c] * off[c];
                if (e && f == out) {
                    D3 a = p[i][at_ - 1], o;
                    for (int x = 0; x < 3; x++) o.c[x] = (a.c[x] + q.c[x]) / 2.;
                    if (st[i].mid || steps == 1) o.c[on_a ? A : B] += (f < 2 ? 1. : -1.) * h.pillow * FROM(w->cut, 0.4, 1.2);
                    face_of[at_] = f; p[i][at_++] = o;
                }
                face_of[at_] = e ? -1 - f : f; p[i][at_++] = q;
            }
        }
        for (size_t j = 0; j < round; j++) id[i][j] = skin_point(m, k, small(map_at(at, dadd(p[i][j], mid))));
    }
    size_t like = n > 2 ? 1 : 0;
    for (size_t j = 0; j < round; j++) v[j + 1] = v[j] + dlen(dsub(p[like][(j + 1) % round], p[like][j]));
    for (size_t i = 0; i + 1 < n; i++) for (size_t j = 0; j < round; j++) {
        size_t j1 = (j + 1) % round; int f = face_of[j]; bool edge = f < 0;
        if (edge) { int e = -1 - f; if (gone[e] || gone[(e + 1) % 4] || bevel <= 0.) continue; }
        else if (gone[f]) continue;
        float u0 = (float)st[i].at + shift[0], u1 = (float)st[i + 1].at + shift[0], v0 = (float)v[j] + shift[1], v1 = (float)v[j + 1] + shift[1];
        skin_quad(m, k, (uint32_t[]){id[i][j], id[i][j1], id[i + 1][j1], id[i + 1][j]}, (V2[]){uv2(u0, v0), uv2(u0, v1), uv2(u1, v1), uv2(u1, v0)});
        if (edge || st[i].in > 0. || st[i + 1].in > 0.) for (size_t t = k->tris.n - 2; t < k->tris.n; t++) k->wear.p[t] = 1.f;
    }
    for (int e = 0; e < 2; e++) {
        if (gone[4 + e]) continue;
        size_t i = e ? n - 1 : 0;
        for (size_t j = 1; j + 1 < round; j++) {
            size_t a = j, c = j + 1;
            if (!e) { a = j + 1; c = j; }
#define UV_(x) uv2((float)p[i][x].c[A] + shift[1], (float)p[i][x].c[B] + shift[0])
            skin_tri(m, k, (uint32_t[]){id[i][0], id[i][a], id[i][c]}, (V2[]){UV_(0), UV_(a), UV_(c)});
        }
    }
    mason_settle(w, mat, from, mid, at);
}

D2s snap_oct(Mem *m, double x0, double x1, double z0, double z1, double cut) {
    cut = least(cut, least(x1 - x0, z1 - z0) * 0.45);
    if (cut < 1e-5) return D2S(d2(x0, z0), d2(x1, z0), d2(x1, z1), d2(x0, z1));
    return D2S(d2(x0 + cut, z0), d2(x1 - cut, z0), d2(x1, z0 + cut), d2(x1, z1 - cut), d2(x1 - cut, z1), d2(x0 + cut, z1), d2(x0, z1 - cut), d2(x0, z0 + cut));
}
/// A convex outline drawn in by `by`.
static D2s drawn_in(Mem *m, D2s o, double by) {
    D2s out = {0}; size_t n = o.n;
    for (size_t i = 0; i < n; i++) {
        D2 a = o.p[(i + n - 1) % n], p = o.p[i], c = o.p[(i + 1) % n]; double l0 = hypot(p.c[0] - a.c[0], p.c[1] - a.c[1]), l1 = hypot(c.c[0] - p.c[0], c.c[1] - p.c[1]);
        D2 n0 = d2(-(p.c[1] - a.c[1]) / l0, (p.c[0] - a.c[0]) / l0), n1 = d2(-(c.c[1] - p.c[1]) / l1, (c.c[0] - p.c[0]) / l1); double k = 1. + n0.c[0] * n1.c[0] + n0.c[1] * n1.c[1];
        PUSH(m, out, d2(p.c[0] + (n0.c[0] + n1.c[0]) / k * by, p.c[1] + (n0.c[1] + n1.c[1]) / k * by));
    }
    return out;
}
void snap_plate(Bench *b, size_t mat, D2s o, double y, double deep, double bevel, Map at) {
    Works *w = &b->w; Mem *m = w->m; Skin *k = mason_part(w, mat); size_t from = k->tris.n, n = o.n;
    if (n < 3) return;
    float su = (float)(NEXT(w->cut) * 7.), sv = (float)(NEXT(w->cut) * 7.);
    if (w->level > 0) bevel = 0.;
    D2s in = bevel > 0. ? drawn_in(m, o, bevel) : o; double run = 0.; D2 mid = d2(0., 0.);
    uint32_t back = (uint32_t)k->p.n;
    for (size_t i = 0; i < n; i++) { skin_point(m, k, small(map_at(at, d3(o.p[i].c[0], y + deep, o.p[i].c[1])))); mid.c[0] += o.p[i].c[0] / (double)n; mid.c[1] += o.p[i].c[1] / (double)n; }
    uint32_t rim = (uint32_t)k->p.n, face = rim;
    for (size_t i = 0; i < n; i++) skin_point(m, k, small(map_at(at, d3(o.p[i].c[0], y + bevel, o.p[i].c[1]))));
    if (bevel > 0.) { face = (uint32_t)k->p.n; for (size_t i = 0; i < n; i++) skin_point(m, k, small(map_at(at, d3(in.p[i].c[0], y, in.p[i].c[1])))); }
    for (size_t i = 0; i < n; i++) {
        uint32_t a = (uint32_t)i, c = (uint32_t)((i + 1) % n); double far = hypot(o.p[c].c[0] - o.p[a].c[0], o.p[c].c[1] - o.p[a].c[1]); float u0 = (float)run + su, u1 = (float)(run + far) + su;
        skin_quad(m, k, (uint32_t[]){back + a, back + c, rim + c, rim + a}, (V2[]){uv2(u0, sv), uv2(u1, sv), uv2(u1, sv + (float)deep), uv2(u0, sv + (float)deep)});
        if (bevel > 0.) {
            skin_quad(m, k, (uint32_t[]){rim + a, rim + c, face + c, face + a}, (V2[]){uv2((float)o.p[a].c[0] + su, (float)o.p[a].c[1] + sv), uv2((float)o.p[c].c[0] + su, (float)o.p[c].c[1] + sv), uv2((float)in.p[c].c[0] + su, (float)in.p[c].c[1] + sv), uv2((float)in.p[a].c[0] + su, (float)in.p[a].c[1] + sv)});
            for (size_t t = k->tris.n - 2; t < k->tris.n; t++) k->wear.p[t] = 1.f;
        }
        run += far;
    }
    for (size_t i = 1; i + 1 < n; i++) {
        const size_t v[3] = {0, i, i + 1}; uint32_t id[3]; V2 uv[3];
        for (int c = 0; c < 3; c++) { id[c] = face + (uint32_t)v[c]; uv[c] = uv2((float)in.p[v[c]].c[0] + su, (float)in.p[v[c]].c[1] + sv); }
        skin_tri(m, k, id, uv);
    }
    mason_settle(w, mat, from, d3(mid.c[0], y + deep / 2., mid.c[1]), at);
}
void snap_draw(Bench *b, size_t mat, D2s line, double x0, double x1, bool closed, Map at) {
    Works *w = &b->w; Mem *m = w->m; Skin *k = mason_part(w, mat); size_t from = k->tris.n, n = line.n; uint32_t first = (uint32_t)k->p.n; double run = 0.;
    if (n < 2) return;
    // What is closed is given either way round.
    if (closed) { double all = 0.; for (size_t i = 0; i < n; i++) { D2 p = line.p[i], q = line.p[(i + 1) % n]; all += p.c[0] * q.c[1] - q.c[0] * p.c[1]; } if (all < 0.) { D2s back = {0}; for (size_t i = n; i-- > 0;) PUSH(m, back, line.p[i]); line = back; } }
    float sv = (float)(NEXT(w->cut) * 7.);
    for (size_t i = 0; i < n; i++) for (int e = 0; e < 2; e++) skin_point(m, k, small(map_at(at, d3(e ? x1 : x0, line.p[i].c[0], line.p[i].c[1]))));
    for (size_t i = 0; i + !closed < n; i++) {
        size_t j = (i + 1) % n; double far = hypot(line.p[j].c[0] - line.p[i].c[0], line.p[j].c[1] - line.p[i].c[1]); float v0 = (float)run + sv, v1 = (float)(run + far) + sv; uint32_t a = first + (uint32_t)i * 2, c = first + (uint32_t)j * 2;
        skin_quad(m, k, (uint32_t[]){a, c, c + 1, a + 1}, (V2[]){uv2(0.f, v0), uv2(0.f, v1), uv2((float)(x1 - x0), v1), uv2((float)(x1 - x0), v0)});
        run += far;
    }
    D3 mid = d3((x0 + x1) / 2., line.p[0].c[0], line.p[0].c[1]);
    if (closed) {
        Tris flat = mason_whole(m, line, (Ids){0}); double all = 0.;
        for (size_t i = 0; i < flat.n; i++) { D2 p = AT(line, flat.p[i].v[0]), q = AT(line, flat.p[i].v[1]), r = AT(line, flat.p[i].v[2]); all += (q.c[0] - p.c[0]) * (r.c[1] - p.c[1]) - (r.c[0] - p.c[0]) * (q.c[1] - p.c[1]); }
        for (int e = 0; e < 2; e++) {
            uint32_t f = (uint32_t)k->p.n;
            for (size_t i = 0; i < n; i++) skin_point(m, k, small(map_at(at, d3(e ? x1 : x0, line.p[i].c[0], line.p[i].c[1]))));
            for (size_t i = 0; i < flat.n; i++) {
                const uint32_t *t = flat.p[i].v; bool as = (all > 0.) == (e == 1); const uint32_t v[3] = {t[0], as ? t[1] : t[2], as ? t[2] : t[1]}; uint32_t id[3]; V2 uv[3];
                for (int c = 0; c < 3; c++) { id[c] = f + v[c]; uv[c] = uv2((float)AT(line, v[c]).c[0], (float)AT(line, v[c]).c[1]); }
                skin_tri(m, k, id, uv);
            }
        }
    }
    mason_settle(w, mat, from, mid, at);
}
/// A plate laid flat, or a column of that outline over x and y: from z0 up to z1, its top bevelled.
typedef struct { double top; } Standing;
static D3 stood(const void *of, D3 p) { return d3(p.c[0], p.c[2], ((const Standing *)of)->top - p.c[1]); }
void snap_prism(Bench *b, size_t mat, D2s o, double z0, double z1, double bevel) { Standing at = {z1}; snap_plate(b, mat, o, 0., z1 - z0, bevel, MAP(stood, at)); }
static double same(const void *of, double t) { (void)t; return *(const double *)of; }
void snap_bar(Bench *b, size_t mat, D3s line, double r, size_t seg) { wares_cord(&b->w, mat, line, same, &r, upper_n(seg >> b->w.level, 3), true); }
void snap_face(Bench *b, size_t mat, const D3 p[4], V2 from, V2 to) {
    Skin *k = mason_part(&b->w, mat); uint32_t id[4];
    for (int i = 0; i < 4; i++) id[i] = skin_point(b->w.m, k, small(p[i]));
    skin_quad(b->w.m, k, id, (V2[]){from, uv2(to.c[0], from.c[1]), to, uv2(from.c[0], to.c[1])});
    mason_one(&b->w, mat);
}

// ---- cut off
Mark snap_mark(const Bench *b) { Mark o = {{0}, {0}}; for (size_t i = 0; i < b->w.n && i < 16; i++) { o.tris[i] = b->w.parts[i].tris.n; o.points[i] = b->w.parts[i].p.n; } return o; }
typedef struct { V3 p; V2 uv; float d; } Cor;
static Cor between_(Cor a, Cor b) {
    // From the point inside to the one outside, whichever way round the triangle has them: the same place from both of the triangles at a line.
    if (a.d > b.d) { Cor c = a; a = b; b = c; }
    float t = a.d / (a.d - b.d); Cor o = {.p = lerp(a.p, b.p, t), .d = 0.f};
    for (int i = 0; i < 2; i++) o.uv.c[i] = a.uv.c[i] + (b.uv.c[i] - a.uv.c[i]) * t;
    return o;
}
/// Cuts a part: `below` what lies on the near side stays, `above` what is beyond.
static void cut(Bench *b, size_t part, size_t from, D3 n, double far, bool below, bool above) {
    Mem *m = b->w.m; Skin *k = &b->w.parts[part]; Floats *own = &b->w.own[part]; Skin new = {0}; Floats new_own = {0}; size_t many = k->tris.n;
    int axis = -1;
    for (int a = 0; a < 3; a++) if (fabs(fabs(n.c[a]) - 1.) < 1e-12) axis = a;
    float at = axis >= 0 ? (float)(far * n.c[axis]) : 0.f;
    for (size_t t = from; t < many; t++) {
        Cor c[3]; int in = 0, out = 0; float wear = k->wear.p[t], soft = k->softs.p[t], one = AT(*own, t);
        for (int i = 0; i < 3; i++) {
            c[i] = (Cor){AT(k->p, k->tris.p[t].v[i]), k->uv.p[t * 3 + (size_t)i], 0.f};
            double d = axis >= 0 ? ((double)c[i].p.c[axis] - (double)at) * n.c[axis] : n.c[0] * (double)c[i].p.c[0] + n.c[1] * (double)c[i].p.c[1] + n.c[2] * (double)c[i].p.c[2] - far;
            if (fabs(d) < 2e-6) { d = 0.; if (axis >= 0) c[i].p.c[axis] = at; }
            c[i].d = (float)d; in += d < 0.; out += d > 0.;
        }
        // What lies in the plane is an end: nobody sees it once the next piece stands there.
        if (!in && !out) { if (below && above) in = 1; else continue; }
        for (int side = 0; side < 2; side++) {
            if (side ? !above : !below) continue;
            if (side ? !out : !in) continue;
            Cor poly[4]; int q = 0;
            for (int i = 0; i < 3; i++) {
                Cor a = c[i], e = c[(i + 1) % 3]; bool stays = side ? a.d >= 0.f : a.d <= 0.f;
                if (stays) poly[q++] = a;
                if ((a.d < 0.f && e.d > 0.f) || (a.d > 0.f && e.d < 0.f)) { poly[q] = between_(a, e); if (axis >= 0) poly[q].p.c[axis] = at; q++; }
            }
            if (q < 3) continue;
            uint32_t id[4];
            for (int i = 0; i < q; i++) id[i] = skin_point(m, &new, poly[i].p);
            for (int i = 1; i + 1 < q; i++) {
                skin_tri(m, &new, (uint32_t[]){id[0], id[i], id[i + 1]}, (V2[]){poly[0].uv, poly[i].uv, poly[i + 1].uv});
                LAST(new.wear) = wear; LAST(new.softs) = soft; PUSH(m, new_own, one);
            }
        }
    }
    k->tris.n = from; k->uv.n = from * 3; k->wear.n = from; k->softs.n = from; own->n = from;
    uint32_t first = (uint32_t)k->p.n;
    for (size_t i = 0; i < new.p.n; i++) PUSH(m, k->p, new.p.p[i]);
    for (size_t t = 0; t < new.tris.n; t++) {
        Tri v = new.tris.p[t];
        PUSH(m, k->tris, ((Tri){{v.v[0] + first, v.v[1] + first, v.v[2] + first}}));
        for (int i = 0; i < 3; i++) PUSH(m, k->uv, new.uv.p[t * 3 + (size_t)i]);
        PUSH(m, k->wear, new.wear.p[t]); PUSH(m, k->softs, new.softs.p[t]); PUSH(m, *own, new_own.p[t]);
    }
}
/// What stands out from a wall lies a hair lower the farther it does: where two walls meet in a corner their ledges cross on its diagonal, and lie in no one plane.
static D3 aslant(const void *of, D3 p) {
    const Bench *b = of; double t = b->t, out = most(p.c[1] - t, -p.c[1]);
    if (b->is == P_CORNER_OUT || b->is == P_BASE_OUT) out = most(out, p.c[0] - t);
    p.c[2] -= out > 0. ? out * (IS(b->s->style, "station") ? 0.045 : 0.11) : 0.;
    return p;
}
void snap_aslant(Bench *b) { snap_move(b, NULL, aslant, b); }
void snap_tidy(Bench *b) {
    // The points of what was cut off are of nothing any more: they would count for how large the piece is.
    for (size_t i = 0; i < b->w.n; i++) {
        // Nor has a sliver that a cut left with no width.
        Skin *k = &b->w.parts[i]; Ids to = {0}; V3s p = {0}; size_t left = 0;
        for (size_t t = 0; t < k->tris.n; t++) {
            const uint32_t *v = k->tris.p[t].v;
            if (len(cross(sub(k->p.p[v[1]], k->p.p[v[0]]), sub(k->p.p[v[2]], k->p.p[v[0]]))) < 1e-9f) continue;
            k->tris.p[left] = k->tris.p[t]; k->wear.p[left] = k->wear.p[t]; k->softs.p[left] = k->softs.p[t]; AT(b->w.own[i], left) = AT(b->w.own[i], t);
            for (size_t c = 0; c < 3; c++) k->uv.p[left * 3 + c] = k->uv.p[t * 3 + c];
            left++;
        }
        k->tris.n = left; k->wear.n = left; k->softs.n = left; b->w.own[i].n = left; k->uv.n = left * 3;
        for (size_t j = 0; j < k->p.n; j++) PUSH(b->w.m, to, UINT32_MAX);
        for (size_t t = 0; t < k->tris.n; t++) for (int c = 0; c < 3; c++) {
            uint32_t *v = &k->tris.p[t].v[c];
            if (AT(to, *v) == UINT32_MAX) { to.p[*v] = (uint32_t)p.n; PUSH(b->w.m, p, k->p.p[*v]); }
            *v = to.p[*v];
        }
        k->p = p;
    }
}
static void cut_all(Bench *b, const Mark *from, D3 n, double far, bool below, bool above) { for (size_t i = 0; i < b->w.n; i++) cut(b, i, from ? from->tris[i] : 0, n, far, below, above); }
void snap_cut(Bench *b, const Mark *from, D3 n, double far) { cut_all(b, from, n, far, true, false); }
void snap_between(Bench *b, const Mark *from, int axis, double lo, double hi) {
    D3 n = {{0., 0., 0.}};
    n.c[axis] = 1.; snap_cut(b, from, n, hi);
    n.c[axis] = -1.; snap_cut(b, from, n, -lo);
}
void snap_split(Bench *b, const Mark *from, int axis, double step) {
    double lo = 1e9, hi = -1e9; D3 n = {{0., 0., 0.}};
    for (size_t i = 0; i < b->w.n; i++) for (size_t t = from ? from->tris[i] : 0; t < b->w.parts[i].tris.n; t++) for (int c = 0; c < 3; c++) { double x = (double)AT(b->w.parts[i].p, b->w.parts[i].tris.p[t].v[c]).c[axis]; lo = least(lo, x); hi = most(hi, x); }
    n.c[axis] = 1.;
    for (double x = step * ceil(lo / step + 1e-6); x < hi - 1e-6; x += step) cut_all(b, from, n, x, true, true);
}
void snap_move(Bench *b, const Mark *from, Move f, const void *of) {
    for (size_t i = 0; i < b->w.n; i++) { Skin *k = &b->w.parts[i]; for (size_t j = from ? from->points[i] : 0; j < k->p.n; j++) { V3 p = k->p.p[j]; k->p.p[j] = small(f(of, d3((double)p.c[0], (double)p.c[1], (double)p.c[2]))); } }
}
static D3 shifted(const void *of, D3 p) { return dadd(p, *(const D3 *)of); }
void snap_shift(Bench *b, const Mark *from, D3 by) { snap_move(b, from, shifted, &by); }
typedef struct { double high, thick; bool both; } Top_;
static D3 topped(const void *of, D3 p) { const Top_ *t = of; if (p.c[2] > t->high - 0.05) p.c[2] = t->high - 0.004 - 0.03 * within(most(p.c[1], t->both ? p.c[0] : 0.) / t->thick, 0., 1.); return p; }
void snap_lean(Bench *b, const Mark *from, bool both) { Top_ t = {b->h, b->t, both}; snap_move(b, from, topped, &t); }
D3 snap_by_xf(const void *of, D3 p) { const Xf *x = of; D3 o; for (int k = 0; k < 3; k++) o.c[k] = x->m[k][0] * p.c[0] + x->m[k][1] * p.c[1] + x->m[k][2] * p.c[2] + x->m[k][3]; return o; }
D3 snap_lying(const void *of, D3 p) { (void)of; return d3(p.c[0], p.c[2], -p.c[1]); }
/// What was laid face up on z = 0 as it is seen in a mirror at the floor, and moved: a ceiling at `z`.
static D3 under(const void *of, D3 p) { return d3(p.c[0], p.c[1], *(const double *)of - p.c[2]); }
static void flipped(Bench *b, const Mark *from) { for (size_t i = 0; i < b->w.n; i++) { Skin *k = &b->w.parts[i]; for (size_t t = from ? from->tris[i] : 0; t < k->tris.n; t++) { uint32_t v = k->tris.p[t].v[1]; k->tris.p[t].v[1] = k->tris.p[t].v[2]; k->tris.p[t].v[2] = v; V2 u = k->uv.p[t * 3 + 1]; k->uv.p[t * 3 + 1] = k->uv.p[t * 3 + 2]; k->uv.p[t * 3 + 2] = u; } } }
void snap_under(Bench *b, const Mark *from, double z) { snap_move(b, from, under, &z); flipped(b, from); }
static D3 swapped(const void *of, D3 p) { (void)of; return d3(p.c[1], p.c[0], p.c[2]); }
void snap_swap(Bench *b, const Mark *from) { snap_move(b, from, swapped, NULL); flipped(b, from); }
void snap_hipped(Bench *b, size_t mat, D2 lo, D2 hi, double z, double rim, double high) {
    Mem *m = b->w.m; double dx = (hi.c[0] - lo.c[0]) / 2., dy = (hi.c[1] - lo.c[1]) / 2., tip = least(dx, dy) - 0.03; Skin *k = mason_part(&b->w, mat); size_t from = k->tris.n; uint32_t id[4][4];
    const double in[4] = {0.02, 0., 0., tip}, at[4] = {z, z + 0.02, z + rim, z + high};
    float s = (float)(NEXT(b->w.cut) * 7.);
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) id[r][c] = skin_point(m, k, small(d3(c == 1 || c == 2 ? hi.c[0] - in[r] : lo.c[0] + in[r], c >= 2 ? hi.c[1] - in[r] : lo.c[1] + in[r], at[r])));
    for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) { int e = (c + 1) % 4; float u = (float)(c % 2 ? dy : dx) * 2.f, v0 = (float)(at[r] + in[r]) + s, v1 = (float)(at[r + 1] + in[r + 1]) + s; skin_quad(m, k, (uint32_t[]){id[r][c], id[r][e], id[r + 1][e], id[r + 1][c]}, (V2[]){uv2(s, v0), uv2(s + u, v0), uv2(s + u, v1), uv2(s, v1)}); }
    skin_quad(m, k, id[3], (V2[]){uv2(s, s), uv2(s + 0.1f, s), uv2(s + 0.1f, s + 0.1f), uv2(s, s + 0.1f)});
    skin_quad(m, k, (uint32_t[]){id[0][0], id[0][3], id[0][2], id[0][1]}, (V2[]){uv2(s, s), uv2(s, s + (float)dy * 2.f), uv2(s + (float)dx * 2.f, s + (float)dy * 2.f), uv2(s + (float)dx * 2.f, s)});
    mason_settle(&b->w, mat, from, d3(lo.c[0] + dx, lo.c[1] + dy, z + rim), FLAT_);
}

double snap_arc(const Bench *b) { return b->c * HALF_PI; }
static D3 bent(const void *of, D3 p) { double c = *(const double *)of, a = p.c[0] / c, r = c + p.c[1]; if (fabs(p.c[0]) < 1e-7) return d3(0., r, p.c[2]); if (fabs(a - HALF_PI) < 1e-7) return d3(r, 0., p.c[2]); return d3(r * sin(a), r * cos(a), p.c[2]); }
typedef struct { V3 p; uint32_t corner; } Spot;
LIST(Spot, Spots);
LIST(Ids, Idss);
static int by_spot(const void *x, const void *y) { const Spot *a = x, *b = y; for (int i = 0; i < 3; i++) if (a->p.c[i] != b->p.c[i]) return a->p.c[i] < b->p.c[i] ? -1 : 1; return (a->corner > b->corner) - (a->corner < b->corner); }
/// Of what was split at every `step` the points that only its triangles' own diagonals made there: amid one flat face, so without them it is the same face.
static void thinned(Bench *b, const Mark *from, double step) {
    Mem *m = b->w.m;
    for (size_t i = 0; i < b->w.n; i++) {
        Skin *k = &b->w.parts[i]; Floats *own = &b->w.own[i]; size_t t0 = from ? from->tris[i] : 0; Spots all = {0}; Ids at = {0}; Idss of = {0}; V3s p = {0};
        for (size_t c = t0 * 3; c < k->tris.n * 3; c++) { PUSH(m, all, ((Spot){AT(k->p, k->tris.p[c / 3].v[c % 3]), (uint32_t)c})); PUSH(m, at, 0u); }
        if (all.n > 1) qsort(all.p, all.n, sizeof *all.p, by_spot);
        for (size_t j = 0; j < all.n; j++) {
            if (!j || memcmp(&all.p[j].p, &all.p[j - 1].p, sizeof(V3))) { PUSH(m, p, all.p[j].p); PUSH(m, of, (Ids){0}); }
            at.p[all.p[j].corner - t0 * 3] = (uint32_t)p.n - 1; PUSH(m, LAST(of), all.p[j].corner);
        }
#define SPOT_(c) at.p[(c) - t0 * 3]
#define AFTER_(c, n) ((c) / 3 * 3 + ((c) + (n)) % 3)
        Flags gone = {0};
        for (size_t t = 0; t < k->tris.n; t++) PUSH(m, gone, false);
        for (uint32_t v = 0; v < p.n; v++) {
            double x = (double)p.p[v].c[0] / step; const Ids here = of.p[v]; Ids ring = {0};
            if (fabs(x - round(x)) > 1e-5) continue;
            for (size_t j = 0; j < here.n; j++) if (!gone.p[here.p[j] / 3] && SPOT_(here.p[j]) == v) PUSH(m, ring, here.p[j]);
            if (ring.n < 3 || ring.n > 24) continue;
            uint32_t c0 = ring.p[0]; V3 a0 = p.p[SPOT_(AFTER_(c0, 1u))], b0 = p.p[SPOT_(AFTER_(c0, 2u))], e = sub(a0, p.p[v]), f = sub(b0, p.p[v]), n = cross(e, f); float big = len(n);
            if (big < 1e-9f) continue;
            n = mul(n, 1.f / big);
            V2 u0 = k->uv.p[c0], ue = k->uv.p[AFTER_(c0, 1u)], uf = k->uv.p[AFTER_(c0, 2u)]; bool good = true; float ee = dot(e, e), ff = dot(f, f), ef = dot(e, f), det = ee * ff - ef * ef;
            for (size_t j = 0; j < ring.n && good; j++) {
                uint32_t c = ring.p[j], next = SPOT_(AFTER_(c, 1u)), last = SPOT_(AFTER_(c, 2u)); size_t t = c / 3; V3 w = cross(sub(p.p[next], p.p[v]), sub(p.p[last], p.p[v])); float l = len(w); int met = 0;
                good = l > 1e-10f && dot(w, n) > l * 0.99999f && k->wear.p[t] == k->wear.p[c0 / 3] && k->softs.p[t] == k->softs.p[c0 / 3] && own->p[t] == own->p[c0 / 3];
                for (size_t q = 0; q < ring.n; q++) met += SPOT_(AFTER_(ring.p[q], 2u)) == next;
                good &= met == 1;                                                                // all round it
                for (uint32_t q = 0; q < 2 && good; q++) {                                         // and one picture goes on over all of them
                    uint32_t z = q ? AFTER_(c, 1u) : c; V3 d = sub(p.p[SPOT_(z)], p.p[v]); float de = dot(d, e), df = dot(d, f), s = (de * ff - df * ef) / det, r = (df * ee - de * ef) / det;
                    for (int y = 0; y < 2; y++) good &= fabsf(u0.c[y] + (ue.c[y] - u0.c[y]) * s + (uf.c[y] - u0.c[y]) * r - k->uv.p[z].c[y]) < 2e-3f;
                }
            }
            for (size_t j = 0; j < ring.n && good; j++) {
                uint32_t to = AFTER_(ring.p[j], 1u), u = SPOT_(to); bool fits = p.p[u].c[0] == p.p[v].c[0];
                for (size_t q = 0; q < ring.n && fits; q++) {
                    uint32_t x1 = SPOT_(AFTER_(ring.p[q], 1u)), x2 = SPOT_(AFTER_(ring.p[q], 2u));
                    if (x1 != u && x2 != u) fits = dot(cross(sub(p.p[x1], p.p[u]), sub(p.p[x2], p.p[u])), n) > 1e-7f;
                }
                if (!fits) continue;
                for (size_t q = 0; q < ring.n; q++) {
                    uint32_t c = ring.p[q];
                    if (SPOT_(AFTER_(c, 1u)) == u || SPOT_(AFTER_(c, 2u)) == u) { gone.p[c / 3] = true; continue; }
                    k->tris.p[c / 3].v[c % 3] = k->tris.p[to / 3].v[to % 3]; k->uv.p[c] = k->uv.p[to]; SPOT_(c) = u; PUSH(m, of.p[u], c);
                }
                break;
            }
        }
        size_t left = t0;
        for (size_t t = t0; t < k->tris.n; t++) {
            if (gone.p[t]) continue;
            k->tris.p[left] = k->tris.p[t]; k->wear.p[left] = k->wear.p[t]; k->softs.p[left] = k->softs.p[t]; own->p[left] = own->p[t];
            for (size_t c = 0; c < 3; c++) k->uv.p[left * 3 + c] = k->uv.p[t * 3 + c];
            left++;
        }
        k->tris.n = left; k->wear.n = left; k->softs.n = left; own->n = left; k->uv.n = left * 3;
#undef SPOT_
#undef AFTER_
    }
}
void snap_round(Bench *b, const Mark *from) {
    double step = snap_arc(b) / (double)(size_t[]){16, 10, 6, 4}[lower_n(b->w.level, 3)];
    snap_split(b, from, 0, step); thinned(b, from, step);
    snap_move(b, from, bent, &b->c);
}
