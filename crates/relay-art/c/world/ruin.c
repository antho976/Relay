// What time does to a building, whatever it is: its top breaks off along a line that goes down in steps of whole stones, bites come out of
// its sides, what fell lies about its foot in pieces and in heaps, and it leans and sinks. The same break goes through all it is made of.
// The C of src/world/ruin.rs.
#include "base/sort.h"
#include "world/built.h"
#include "world/cutter.h"

#define HUGE_ 1.7976931348623157e308
#define HUGEF 3.40282347e+38f
/// The top of what still stands, a height for each stone's place on the plan.
typedef struct { double lo[2], step[2]; size_t n[2]; Reals z; double lid; } Break;
typedef struct { const RRuin *r; D3 lo, hi, size; Break b; Reals wild, rough, floor_; } Line;
static double own_of(const Line *l, size_t k, int32_t what) { return (double)noise_unit(noise_hash((int32_t)(k % l->b.n[0]), (int32_t)(k / l->b.n[0]), what, (uint32_t)l->r->seed ^ 0x51)) - 0.5; }
static Reals line_made(Mem *m, const Line *l, double shift, Reals z) {
    const Break *b = &l->b; size_t w = b->n[0]; double far[2] = {b->step[0] * 1.15, b->step[1] * 1.15}, stone = l->r->stone, low = l->lo.c[2];
    SIZED(m, z, l->wild.n);
    for (size_t k = 0; k < z.n; k++) z.p[k] = low + l->size.c[2] * (shift + l->wild.p[k]);
    // A wall breaks off in steps: a stone back for every two or three it is higher.
    for (int again = 0; again < 2; again++) {
        for (size_t k = 0; k < z.n; k++) {
            if (k % w > 0) z.p[k] = least(z.p[k], z.p[k - 1] + far[0]);
            if (k >= w) z.p[k] = least(z.p[k], z.p[k - w] + far[1]);
        }
        for (size_t k = z.n; k-- > 0;) {
            if (k % w + 1 < w) z.p[k] = least(z.p[k], z.p[k + 1] + far[0]);
            if (k + w < z.n) z.p[k] = least(z.p[k], z.p[k + w] + far[1]);
        }
    }
    for (size_t k = 0; k < z.n; k++) { double v = z.p[k] + l->rough.p[k]; z.p[k] = low + most(round((v - low) / stone), l->floor_.p[k]) * stone; }
    return z;
}
static double line_gone(const Line *l, Reals z) {
    double sum = 0., num = 0.; const Break *b = &l->b;
    for (size_t k = 0; k < z.n; k++) {
        size_t at[2] = {k % b->n[0], k / b->n[0]}; bool in = true;
        for (int a = 0; a < 2; a++) { double p = b->lo[a] + ((double)at[a] + 0.5) * b->step[a]; in = in && p > l->lo.c[a] - b->step[a] * 0.6 && p < l->hi.c[a] + b->step[a] * 0.6; }
        if (in) { sum += within((l->hi.c[2] - z.p[k]) / l->size.c[2], 0., 1.); num += 1.; }
    }
    return sum / most(num, 1.);
}
static Break break_new(Mem *m, const RRuin *r, D3 lo, D3 hi) {
    Line l = {.r = r, .lo = lo, .hi = hi, .size = dsub(hi, lo)}; Break *b = &l.b; Rolls d = rolls_new(r->seed, 0x2B1); uint32_t seed = (uint32_t)r->seed ^ 0x51;
    for (int k = 0; k < 2; k++) { b->step[k] = most(r->stone * 1.6, l.size.c[k] / 90.); b->n[k] = many_of(ceil(l.size.c[k] / b->step[k])) + 3; b->lo[k] = (lo.c[k] + hi.c[k]) / 2. - (double)b->n[k] * b->step[k] / 2.; }
    // One side of it has stood longer.
    double a = FROM(d, 0., TAU64), s = sin(a), c = cos(a), far = most(hypot(l.size.c[0], l.size.c[1]), 1e-6), big = most(most(l.size.c[0], l.size.c[1]), r->stone * 6.) * 0.36; size_t all = b->n[0] * b->n[1];
    // Nowhere in a straight line, as shares of its height.
    for (size_t k = 0; k < all; k++) {
        double x = b->lo[0] + ((double)(k % b->n[0]) + 0.5) * b->step[0], y = b->lo[1] + ((double)(k / b->n[0]) + 0.5) * b->step[1], small_ = big * 0.36;
        double lean = ((x - (lo.c[0] + hi.c[0]) / 2.) * c + (y - (lo.c[1] + hi.c[1]) / 2.) * s) / far, n1 = noise3(x / big, y / big, 0.5, seed ^ 1) * 0.8, n2 = noise3(x / small_, y / small_, 0.5, seed ^ 2) * 0.8, n9 = noise3(x / b->step[0] / 4.3, y / b->step[1] / 4.3, 0.2, seed ^ 9) * 0.7;
        PUSH(m, l.wild, lean * 0.7 + n1 * 1.3 + n2 * 0.55);
        PUSH(m, l.rough, (own_of(&l, k, 7) * 0.7 + n9 * 3.) * r->stone);
        PUSH(m, l.floor_, round(own_of(&l, k, 8) * 3.));
    }
    if (r->gone <= 0.) for (size_t k = 0; k < all; k++) PUSH(m, b->z, hi.c[2] + l.size.c[2]);
    else {
        double p = -1.5, q = 4.;
        for (int i = 0; i < 22; i++) { double x = (p + q) / 2.; b->z = line_made(m, &l, x, b->z); if (line_gone(&l, b->z) > r->gone) p = x; else q = x; }
        b->z = line_made(m, &l, q, b->z);
    }
    b->lid = hi.c[2] + most(l.size.c[2], 1.);
    return *b;
}
static size_t place_on(const Break *b, double p, int k) { return lower_n(many_of(most((p - b->lo[k]) / b->step[k], 0.)), b->n[k] - 1); }
static double top_at(const Break *b, double x, double y) { return AT(b->z, place_on(b, x, 0) + place_on(b, y, 1) * b->n[0]); }
/// The places on the plan under a stretch of it, and one more all round.
static void about(const Break *b, V3 lo, V3 hi, size_t from[2], size_t to[2]) { for (int k = 0; k < 2; k++) { size_t p = place_on(b, (double)lo.c[k], k); from[k] = p ? p - 1 : 0; to[k] = lower_n(place_on(b, (double)hi.c[k], k) + 1, b->n[k] - 1); } }
/// The lowest and the highest it is over a stretch of the plan.
static void over(const Break *b, V3 lo, V3 hi, double *low, double *high) {
    size_t p[2], q[2];
    about(b, lo, hi, p, q);
    *low = HUGE_; *high = -HUGE_;
    for (size_t j = p[1]; j <= q[1]; j++) for (size_t i = p[0]; i <= q[0]; i++) { double z = b->z.p[i + j * b->n[0]]; *low = least(*low, z); *high = most(*high, z); }
}
/// What is gone over a stretch of the plan, as a body: a floor in steps, rough as a break is, under a flat lid. `flat`: something slender,
/// which snaps at one height (NULL: it is not).
static double roughly(size_t i, size_t j, int32_t k, uint32_t seed, double rough) { return ((double)noise_unit(noise_hash((int32_t)i, (int32_t)j, k, seed)) - 0.5) * 2. * rough; }
static Mesh gone_over(Mem *m, const Break *b, V3 lo, V3 hi, uint32_t seed, const double *flat) {
    static const double IN[3] = {0.035, 0.5, 0.965}; size_t a[2], e[2], nx, ny; double rough = least(b->step[0], b->step[1]) * 0.11; V3s p = {0}; Tris t = {0};
    about(b, lo, hi, a, e);
    nx = (e[0] - a[0] + 1) * 3;
    ny = (e[1] - a[1] + 1) * 3;
    SIZED(m, p, nx * ny * 2);
    for (size_t j = 0; j < ny; j++) for (size_t i = 0; i < nx; i++) {
        size_t ci = a[0] + i / 3, cj = a[1] + j / 3, hx = ci * 3 + i % 3, hy = cj * 3 + j % 3; double x = b->lo[0] + ((double)ci + IN[i % 3]) * b->step[0], y = b->lo[1] + ((double)cj + IN[j % 3]) * b->step[1], z = flat ? *flat : b->z.p[ci + cj * b->n[0]];
        V3 q = v3((float)(x + roughly(hx, hy, 1, seed, rough) * (i % 3 == 1 ? 1. : 0.28)), (float)(y + roughly(hx, hy, 2, seed, rough) * (j % 3 == 1 ? 1. : 0.28)), (float)(least(z, b->lid - 0.1) + roughly(hx, hy, 3, seed, rough) * (flat ? 2.4 : 1.2)));
        p.p[i + j * nx] = q;
        p.p[nx * ny + i + j * nx] = v3(q.c[0], q.c[1], (float)b->lid);
    }
    uint32_t up = (uint32_t)(nx * ny), w = (uint32_t)nx, h = (uint32_t)ny;
    for (uint32_t j = 0; j + 1 < h; j++) for (uint32_t i = 0; i + 1 < w; i++) {
        uint32_t q0 = i + j * w, q1 = q0 + 1, q2 = q1 + w, q3 = q0 + w;
        PUSH(m, t, (Tri){{q0, q2, q1}});
        PUSH(m, t, (Tri){{q0, q3, q2}});
        PUSH(m, t, (Tri){{q0 + up, q1 + up, q2 + up}});
        PUSH(m, t, (Tri){{q0 + up, q2 + up, q3 + up}});
    }
#define SIDE(from, to) do { uint32_t x_ = (from), y_ = (to); PUSH(m, t, (Tri){{x_, y_, y_ + up}}); PUSH(m, t, (Tri){{x_, y_ + up, x_ + up}}); } while (0)
    for (uint32_t i = 0; i + 1 < w; i++) { SIDE(i, i + 1); SIDE(i + 1 + (h - 1) * w, i + (h - 1) * w); }
    for (uint32_t j = 0; j + 1 < h; j++) { SIDE(w - 1 + j * w, w - 1 + (j + 1) * w); SIDE((j + 1) * w, j * w); }
#undef SIDE
    return mesh_of_tris(m, p, t);
}

enum { RINGS = 7, SEG = 11, LUMP = 2 + (RINGS - 1) * SEG };
static uint32_t lump_id(int i, int j) { return i == 0 ? 0 : i == RINGS ? LUMP - 1 : (uint32_t)(1 + (i - 1) * SEG + j % SEG); }
/// A rough lump: a ball of flat faces, its places in and out; `square` 2 is round, more of it a block.
static Mesh lump(Mem *m, D3 at, D3 r, uint32_t seed, float wild, double square_) {
    V3s p = {0}; Tris t = {0};
    for (int i = 0; i <= RINGS; i++) for (int j = 0; j < (i == 0 || i == RINGS ? 1 : SEG); j++) {
        double a = PI64 * (double)i / (double)RINGS, b = TAU64 * ((double)j + 0.5 * (double)(i % 2)) / (double)SEG, k = 1. + (double)(noise_unit(noise_hash(i, j, 3, seed)) - 0.5f) * 2. * (double)wild, sum = -0.; D3 n = d3(sin(a) * cos(b), sin(a) * sin(b), cos(a)), q;
        for (int c = 0; c < 3; c++) sum += pow(fabs(n.c[c]), square_);
        k = k / pow(sum, 1. / square_);
        for (int c = 0; c < 3; c++) q.c[c] = at.c[c] + r.c[c] * k * n.c[c];
        PUSH(m, p, small(q));
    }
    for (int i = 0; i < RINGS; i++) for (int j = 0; j < SEG; j++) {
        // Rows are turned by half a place, one after the other.
        uint32_t a = lump_id(i, j), b = lump_id(i, j + 1), c = lump_id(i + 1, j), d = lump_id(i + 1, j + 1);
        if (i == 0) PUSH(m, t, (Tri){{a, c, d}});
        else if (i == RINGS - 1) PUSH(m, t, (Tri){{a, c, b}});
        else if (i % 2 == 0) { PUSH(m, t, (Tri){{a, c, b}}); PUSH(m, t, (Tri){{b, c, d}}); }
        else { PUSH(m, t, (Tri){{a, c, d}}); PUSH(m, t, (Tri){{a, d, b}}); }
    }
    return mesh_of_tris(m, p, t);
}

/// One body of a mesh, with where it is; `of`: which material's it is, and which of that one's.
typedef struct { Mesh m; V3 lo, hi; uint32_t part, nth; } Shell;
LIST(Shell, Shells);
static Shell shell_of(Mesh m, uint32_t part, uint32_t nth) { Shell s = {.m = m, .part = part, .nth = nth}; Box3 b; if (mesh_box(&m, &b)) { s.lo = b.lo; s.hi = b.hi; } return s; }
static uint32_t root(uint32_t *up, uint32_t i) { while (up[i] != i) { up[i] = up[up[i]]; i = up[i]; } return i; }
/// Its bodies one by one, in the order of their lowest points.
static void shells(Mem *m, const Mesh *of, uint32_t part, Shells *out) {
    size_t n = faces_of(of), many = 0; Ids up = {0}, first = {0}, faces = {0}, used = {0}; uint32_t nth = 0;
    SIZED(m, up, of->at.n);
    for (size_t i = 0; i < up.n; i++) up.p[i] = (uint32_t)i;
    for (size_t f = 0; f < n; f++) for (size_t k = 1; k < 3; k++) { uint32_t a = root(up.p, AT(of->corners, 3 * f)), b = root(up.p, AT(of->corners, 3 * f + k)); up.p[a > b ? a : b] = a < b ? a : b; }
    // How many faces each has, then where its own begin, then they themselves.
    SIZED(m, first, of->at.n + 1);
    FILL(first, 0);
    for (size_t f = 0; f < n; f++) first.p[root(up.p, of->corners.p[3 * f])]++;
    for (size_t i = 0; i < first.n; i++) { uint32_t x = first.p[i]; first.p[i] = (uint32_t)many; many += x; }
    SIZED(m, faces, n);
    for (size_t f = 0; f < n; f++) faces.p[first.p[root(up.p, of->corners.p[3 * f])]++] = (uint32_t)f;
    SIZED(m, used, of->at.n);
    FILL(used, UINT32_MAX);
    for (size_t i = 0, from = 0; i < of->at.n; i++) {
        size_t to = first.p[i]; Ids points = {0}, corners = {0}, own = {0}, starts = {0}, mine = {faces.p + from, to - from, 0}; V3s at = {0};
        if (to == from) continue;
        PUSH(m, starts, 0);
        for (size_t f = from; f < to; f++) {
            for (uint32_t k = 0; k < 3; k++) { uint32_t c = 3 * faces.p[f] + k, v = of->corners.p[c]; if (used.p[v] == UINT32_MAX) { used.p[v] = (uint32_t)points.n; PUSH(m, points, v); PUSH(m, at, of->at.p[v]); } PUSH(m, own, used.p[v]); PUSH(m, corners, c); }
            PUSH(m, starts, (uint32_t)own.n);
        }
        Mesh s = {.at = at, .from = starts, .corners = own, .layers = layers_pick(m, of, points, mine, corners)};
        PUSH(m, *out, shell_of(s, part, nth++));
        from = to;
    }
}

static bool near_by(const Shell *a, const Shell *b, float near) { bool o = true; for (int k = 1; k < 3; k++) o = o && a->lo.c[k] <= b->hi.c[k] + near && b->lo.c[k] <= a->hi.c[k] + near; return o; }
/// Which of these bodies stand: on the ground, or on or against one that does.
static Flags reached(Mem *m, const Shells *of, float ground, float near) {
    Flags got = {0}; Ids open = {0}, go = {0}; Edges met = {0}; Keyeds by = {0}, spare = {0}; Ids first = {0}, next = {0}; size_t many = 0;
    for (size_t i = 0; i < of->n; i++) PUSH(m, by, (Keyed){(uint64_t)((int64_t)rank(of->p[i].lo.c[0]) + 2147483648), (uint32_t)i});
    sort_keyed(m, &by, &spare, 1);
    for (size_t q = 0; q < by.n; q++) {
        uint32_t i = by.p[q].v; size_t left = 0; const Shell *a = &of->p[i];
        for (size_t j = 0; j < open.n; j++) if (of->p[open.p[j]].hi.c[0] >= a->lo.c[0] - near) open.p[left++] = open.p[j];
        open.n = left;
        for (size_t j = 0; j < open.n; j++) if (near_by(a, &of->p[open.p[j]], near)) PUSH(m, met, (Edge){{i, open.p[j]}});
        PUSH(m, open, i);
    }
    SIZED(m, first, of->n + 1);
    FILL(first, 0);
    for (size_t i = 0; i < met.n; i++) for (int k = 0; k < 2; k++) first.p[met.p[i].v[k]]++;
    for (size_t i = 0; i < first.n; i++) { many += first.p[i]; first.p[i] = (uint32_t)many; }
    SIZED(m, next, many);
    for (size_t i = 0; i < met.n; i++) for (int k = 0; k < 2; k++) next.p[--first.p[met.p[i].v[k]]] = met.p[i].v[!k];
    for (size_t i = 0; i < of->n; i++) { bool on = of->p[i].lo.c[2] <= ground + near; PUSH(m, got, on); if (on) PUSH(m, go, (uint32_t)i); }
    while (go.n) {
        uint32_t i = go.p[--go.n];
        for (uint32_t k = first.p[i]; k < first.p[i + 1]; k++) if (!got.p[next.p[k]]) { got.p[next.p[k]] = true; PUSH(m, go, next.p[k]); }
    }
    return got;
}

/// Whether it is a line of carving and holds nothing up.
static bool slender(V3 a, V3 b) {
    float e[3];
    for (int k = 0; k < 3; k++) e[k] = b.c[k] - a.c[k];
    for (int i = 1; i < 3; i++) for (int j = i; j && rank(e[j]) < rank(e[j - 1]); j--) { float t = e[j]; e[j] = e[j - 1]; e[j - 1] = t; }
    return e[0] < e[2] * 0.12f;
}
static void layer_f32(Mem *m, Mesh *of, const char *name, float x) { Floats v = {0}; floats_to(m, &v, faces_of(of), x); mesh_set(m, of, name, BY_FACE, &(Data){.kind = OF_F32, .f32 = v}); }
static const Floats *floats_of(const Mesh *m, const char *name) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_F32 ? &l->data.f32 : NULL; }
/// What a cut leaves carries on the number of the piece it was.
static bool cut(Mem *m, const Mesh *of, const Mesh *with, bool keep, Mesh *out) {
    const Floats *p = floats_of(of, "phase");
    if (!cutter_cut(m, of, with, keep, out)) return false;
    if (out->at.n) layer_f32(m, out, "phase", p && p->n ? p->p[0] : 0.5f);
    return true;
}
static double longest(V3 a, V3 b) { double far = 0.; for (int k = 0; k < 3; k++) far = most(far, (double)(b.c[k] - a.c[k])); return far; }
static float longestf(V3 a, V3 b) { float far = 0.f; for (int k = 0; k < 3; k++) far = mostf(far, b.c[k] - a.c[k]); return far; }

typedef struct { Mem *m; const RRuin *r; const Break *line; const Shells *parts; Shells bites, wider; double small; Shells out; } Broken;
/// What of one body stands; an empty mesh for none.
static Mesh stands_of(const Broken *q, Mem *m, const Shell *s) {
    const Break *line = q->line; const RRuin *r = q->r; V3 a = s->lo, b = s->hi; double mx = (double)((a.c[0] + b.c[0]) / 2.f), my = (double)((a.c[1] + b.c[1]) / 2.f), far = longest(a, b), top = top_at(line, mx, my), low, high; Mesh now = s->m, none = {0}, next; bool slim = true, thin = true;
    // A pane is gone, but for a splinter or two that a cut leaves in its frame.
    if (AT(r->brittle, s->part) && r->gone > 0.02 && top < (double)b.c[2]) return none;
    if (far < q->small) {
        V3 c;
        for (int k = 0; k < 3; k++) c.c[k] = (a.c[k] + b.c[k]) / 2.f;
        if (top < (double)c.c[2]) return none;
        for (size_t i = 0; i < q->wider.n; i++) { const Shell *w = &q->wider.p[i]; float sum = -0.f; for (int k = 0; k < 3; k++) sum += squaref((c.c[k] - (w->lo.c[k] + w->hi.c[k]) / 2.f) / ((w->hi.c[k] - w->lo.c[k]) / 2.f)); if (sum < 0.95f) return none; }
        return now;
    }
    // A pillar snaps across; a wall comes down in steps. A shaft thinner than a stone goes with the lowest of the wall it stands on: alone
    // it would stand out of the break as a hook.
    for (int k = 0; k < 2; k++) { double w = (double)(b.c[k] - a.c[k]); slim = slim && w < line->step[k] * 2.4; thin = thin && w < r->stone; }
    if (slim && !thin) low = high = top;
    else { over(line, a, b, &low, &high); if (slim) high = low; }
    if ((double)a.c[2] > high) return none;
    if ((double)b.c[2] > low - q->small * 0.2) {
        Mesh gone = gone_over(m, line, a, b, (uint32_t)r->seed ^ s->nth ^ s->part << 20, slim ? &low : NULL);
        if (cut(m, &now, &gone, false, &next)) { if (!faces_of(&next)) return none; now = next; }
        else {
            // What is no body is broken triangle by triangle.
            Flags keep = {0};
            for (size_t t = 0; t < faces_of(&now); t++) { double c[3]; for (int x = 0; x < 3; x++) { c[x] = -0.; for (size_t k = 0; k < 3; k++) c[x] += (double)now.at.p[now.corners.p[3 * t + k]].c[x]; c[x] /= 3.; } PUSH(m, keep, c[2] < top_at(line, c[0], c[1])); }
            now = mesh_keep(m, &now, keep);
        }
    }
    for (size_t i = 0; i < q->bites.n; i++) {
        const Shell *w = &q->wider.p[i]; bool met = true;
        for (int k = 0; k < 3; k++) met = met && w->lo.c[k] < b.c[k] && w->hi.c[k] > a.c[k];
        if (!met) continue;
        // What was only carved on a stone that is out goes with it.
        if (s->part && far < longest(w->lo, w->hi) * 2. && slender(a, b)) return none;
        if (cut(m, &now, s->part ? &w->m : &q->bites.p[i].m, false, &next)) { if (!faces_of(&next)) return none; now = next; }
    }
    // What a cut left with nothing under it fell too.
    Shells left = {0}; float large = 0.f; size_t kept = 0; Mesh all = {0};
    shells(m, &now, 0, &left);
    for (size_t i = 0; i < left.n; i++) large = mostf(large, longestf(left.p[i].lo, left.p[i].hi));
    for (size_t i = 0; i < left.n; i++) { float l = longestf(left.p[i].lo, left.p[i].hi); if (l >= large * 0.999f || l > (float)r->stone * 3.f) { kept++; mesh_add(m, &all, &left.p[i].m); } }
    return left.n > 1 && kept < left.n ? all : now;
}
static void stands_job(void *of, size_t from, size_t to) {
    Broken *q = of;
    for (size_t i = from; i < to; i++) {
        Mem own; const Shell *s = &q->parts->p[i];
        mem_open(&own);
        Mesh o = stands_of(q, &own, s);
        q->out.p[i] = (Shell){.m = mesh_copy(q->m, &o), .part = s->part};
        mem_close(&own);
    }
}
typedef struct { Mem *m; const Shells *of; Shells *out; } Apart;
static void apart_job(void *of, size_t from, size_t to) { Apart *q = of; for (size_t i = from; i < to; i++) shells(q->m, &q->of->p[i].m, q->of->p[i].part, &q->out[i]); }
LIST(Shells, ShellsOf);
/// The bodies of all of these, in their order.
static Shells apart(Mem *m, const Shells *of, unsigned threads) {
    ShellsOf each = {0}; Shells out = {0};
    SIZED(m, each, of->n);
    share(of->n, 4, threads, apart_job, &(Apart){m, of, each.p});
    for (size_t i = 0; i < each.n; i++) for (size_t j = 0; j < each.p[i].n; j++) PUSH(m, out, each.p[i].p[j]);
    return out;
}
/// What nothing holds up any more falls too. A thing that hung there whole hangs there still.
static Shells held(Mem *m, const Shells *stands, const Shells *whole_, double high, unsigned threads) {
    float near = (float)within(high * 0.002, 0.004, 0.05), ground = HUGEF; Shells bodies = apart(m, stands, threads), hung = {0}, out = {0}; Flags was, got;
    for (size_t i = 0; i < whole_->n; i++) ground = leastf(ground, whole_->p[i].lo.c[2]);
    was = reached(m, whole_, ground, near);
    for (size_t i = 0; i < whole_->n; i++) if (!was.p[i]) PUSH(m, hung, whole_->p[i]);
    got = reached(m, &bodies, ground, near);
    for (size_t i = 0; i < bodies.n; i++) {
        const Shell *x = &bodies.p[i]; bool stays = got.p[i];
        for (size_t j = 0; !stays && j < hung.n; j++) { stays = true; for (int k = 0; k < 3; k++) stays = stays && hung.p[j].lo.c[k] <= x->lo.c[k] + near && hung.p[j].hi.c[k] >= x->hi.c[k] - near; }
        if (stays) PUSH(m, out, *x);
    }
    return out;
}

typedef struct { Mem *m; const Shell *chunk; const Shells *of; const Ids *which; double small; Shells out; } Falling;
static void fallen_job(void *of, size_t from, size_t to) {
    Falling *q = of; V3 a = q->chunk->lo, b = q->chunk->hi;
    for (size_t i = from; i < to; i++) {
        const Shell *s = &q->of->p[q->which->p[i]]; bool little = true, in = true; Mesh o = {0};
        for (int k = 0; k < 3; k++) { little = little && s->hi.c[k] - s->lo.c[k] < (float)q->small; in = in && s->lo.c[k] > a.c[k] && s->hi.c[k] < b.c[k]; }
        if (little) { if (in) o = mesh_copy(q->m, &s->m); }
        else if (!cut(q->m, &s->m, &q->chunk->m, true, &o)) o = (Mesh){0};
        q->out.p[i] = (Shell){.m = o, .part = s->part};
    }
}
typedef struct { double x, y, far; } Lies;
LIST(Lies, LiesAll);
/// What fell in one piece: cut out of what is gone, and laid down.
static Shells fall(Mem *m, const RRuin *r, const Break *line, const Shells *parts, D3 lo, D3 hi, double small_, uint8_t level, Rolls *d, double ground, unsigned threads) {
    D3 size = dsub(hi, lo); size_t many = r->gone <= 0. || level > 2 ? 0 : many_of(least(r->rubble * (2. + 9. * r->gone), 24.)), had = 0; LiesAll laid = {0}; Shells fell = {0};
    for (size_t t = 0; t < many * 14 && had < many; t++) {
        double k = 1. - 0.8 * ((double)had / (double)many), far = most(least(size.c[2], most(size.c[0], size.c[1])) * FROM(*d, 0.08, 0.20) * k, r->stone * 1.6), c[3], turn[6];
        c[0] = FROM(*d, lo.c[0], hi.c[0]);
        c[1] = FROM(*d, lo.c[1], hi.c[1]);
        c[2] = FROM(*d, lo.c[2] + size.c[2] * 0.15, hi.c[2]);
        for (int i = 0; i < 6; i++) turn[i] = i < 2 ? FROM(*d, -1., 1.) : i == 2 ? FROM(*d, 0., 1.) : NEXT(*d);
        if (c[2] < top_at(line, c[0], c[1]) + far * 0.4) continue;
        Shell chunk = shell_of(lump(m, d3(c[0], c[1], c[2]), d3(far * (0.5 + 0.5 * turn[3]), far * (0.5 + 0.4 * turn[4]), far), 0xFA11 ^ (uint32_t)t, 0.12f, 5.), 0, 0); Ids which = {0}; Falling q = {.m = m, .chunk = &chunk, .of = parts, .which = &which, .small = small_}; size_t points = 0;
        for (size_t i = 0; i < parts->n; i++) { const Shell *s = &parts->p[i]; bool in = !r->brittle.p[s->part]; for (int x = 0; x < 3; x++) in = in && s->lo.c[x] < chunk.hi.c[x] && s->hi.c[x] > chunk.lo.c[x]; if (in) PUSH(m, which, (uint32_t)i); }
        SIZED(m, q.out, which.n);
        share(which.n, 4, threads, fallen_job, &q);
        for (size_t i = 0; i < q.out.n; i++) points += faces_of(&q.out.p[i].m) ? q.out.p[i].m.at.n : 0;
        if (points < 8) continue;
        // It went over, and lies on its side beside where it was.
        double side = c[1] < (lo.c[1] + hi.c[1]) / 2. || turn[2] < 0.6 ? -1. : 1., away = size.c[2] * (0.05 + 0.32 * turn[5] * turn[5]) + far * 0.8, x = c[0] + turn[0] * far * 1.5, y = (side < 0. ? lo.c[1] : hi.c[1]) + side * away; bool taken = false; float low = HUGEF, up = -HUGEF;
        for (size_t i = 0; i < laid.n; i++) taken = taken || hypot(laid.p[i].x - x, laid.p[i].y - y) < (laid.p[i].far + far) * 0.85;
        if (taken) continue;
        Xf put = xf_at(d3(x, y, 0.), d3(side * -(55. + 60. * turn[3]), turn[0] * 40., turn[1] * 180.)), back = xf_move(d3(-c[0], -c[1], -c[2])), down; size_t first = fell.n;
        put = xf_after(&put, &back);
        for (size_t i = 0; i < q.out.n; i++) {
            Shell s = q.out.p[i]; Box3 b;
            if (!faces_of(&s.m)) continue;
            mesh_move(m, &s.m, &put);
            if (mesh_box(&s.m, &b)) { low = leastf(low, b.lo.c[2]); up = mostf(up, b.hi.c[2]); }
            PUSH(m, fell, s);
        }
        down = xf_move(d3(0., 0., (double)((float)ground - low - (up - low) * 0.22f)));
        for (size_t i = first; i < fell.n; i++) mesh_move(m, &fell.p[i].m, &down);
        PUSH(m, laid, (Lies){x, y, far});
        had++;
    }
    return fell;
}

static D3 turned_by(const void *of, D3 p) { const Xf *x = of; D3 o; for (int r = 0; r < 3; r++) o.c[r] = x->m[r][0] * p.c[0] + x->m[r][1] * p.c[1] + x->m[r][2] * p.c[2] + x->m[r][3]; return o; }
/// Single stones, each lying on what fell before it.
static Mesh rubble(Mem *m, const RRuin *r, const Break *line, D3 lo, D3 hi, uint8_t level, Rolls *d, double ground) {
    Works w = mason_new(m, r->seed, 0x2B3, level, 1); D3 size = dsub(hi, lo); double round_ = 2. * (size.c[0] + size.c[1]), cell = r->stone * 0.45, reach = least(size.c[2], round_ * 0.3) * 0.34 + r->stone * 2., heap[2] = {lo.c[0] - reach * 1.6, lo.c[1] - reach * 1.6}; Floats high = {0};
    size_t n = many_of(least(r->rubble * most(r->gone, r->bites ? 0.1 : 0.) * (round_ / r->stone) * 11., 2400.)) / (size_t[]){1, 1, 3, 8}[level < 3 ? level : 3], gx = lower_n(many_of((size.c[0] + reach * 3.2) / cell) + 2, 2000), gy = lower_n(many_of((size.c[1] + reach * 3.2) / cell) + 2, 2000);
    SIZED(m, high, gx * gy);
    FILL(high, 0.f);
    for (size_t t = 0; t < n; t++) {
        // Round its outline, some of it inside.
        double q = NEXT(*d) * round_, off = reach * pow(NEXT(*d), 2.3), out = NEXT(*d), px, py, ax = 0., ay = 0., sx = size.c[0], sy = size.c[1], k = out < 0.2 ? -0.5 : 1.;
        if (q < sx) { px = lo.c[0] + q; py = lo.c[1]; ay = -1.; } else if (q < 2. * sx) { px = lo.c[0] + q - sx; py = hi.c[1]; ay = 1.; }
        else if (q < 2. * sx + sy) { px = lo.c[0]; py = lo.c[1] + q - 2. * sx; ax = -1.; } else { px = hi.c[0]; py = lo.c[1] + q - 2. * sx - sy; ax = 1.; }
        double cx = px + ax * off * k + FROM(*d, -1., 1.) * r->stone, cy = py + ay * off * k + FROM(*d, -1., 1.) * r->stone, s = r->stone * (0.22 + 1.05 * pow(NEXT(*d), 1.8)), e0 = s * FROM(*d, 0.8, 1.7), e1 = s * FROM(*d, 0.6, 1.1), e2 = s * FROM(*d, 0.45, 0.9), rz = FROM(*d, 0., 360.), rx = FROM(*d, -1., 1.), ry = FROM(*d, -1., 1.);
        // More fell where more is gone.
        double lost = within((hi.c[2] - top_at(line, px, py)) / most(size.c[2], 1e-6), 0., 1.);
        if (NEXT(*d) > 0.08 + 1.5 * pow(lost, 1.4)) continue;
        double rad = most(most(e0, e1) * 0.45, cell * 0.5); float top = 0.f, sum = 0.f, num = 0.f;
        size_t i0 = lower_n(many_of(most((cx - rad - heap[0]) / cell, 0.)), gx - 1), i1 = lower_n(many_of(most((cx + rad - heap[0]) / cell, 0.)), gx - 1), j0 = lower_n(many_of(most((cy - rad - heap[1]) / cell, 0.)), gy - 1), j1 = lower_n(many_of(most((cy + rad - heap[1]) / cell, 0.)), gy - 1);
        for (size_t j = j0; j <= j1; j++) for (size_t i = i0; i <= i1; i++) { float h = high.p[i + j * gx]; top = mostf(top, h); sum += h; num += 1.f; }
        double rest = (double)top * 0.62 + (double)(sum / num) * 0.38, steep = rest > 0.02 ? 24. : 9.;
        if (rest > r->stone * 4.) continue;
        Xf xf = xf_at(d3(cx, cy, ground + rest + e2 * 0.30), d3(rx * steep, ry * steep, rz)); D3 h = d3(e0 / 2., e1 / 2., e2 / 2.);
        mason_block(&w, 0, d3(-h.c[0], -h.c[1], -h.c[2]), h, &CUT(s * 0.05, s * 0.07, s * 0.02, 0, 0.5), (Map){turned_by, &xf});
        for (size_t j = j0; j <= j1; j++) for (size_t i = i0; i <= i1; i++) { float *z = &high.p[i + j * gx]; *z = mostf(*z, (float)(rest + e2 * 0.62)); }
    }
    return mason_lent(&w, 0);
}

/// Every layer as long as it has to be, whatever was joined.
static void layered(Mem *m, Mesh *of) {
    size_t kept = 0; const char *const NAMES[2] = {"wear", "phase"};
    for (int i = 0; i < 2; i++) { const Floats *l = floats_of(of, NAMES[i]); if (!l || l->n != faces_of(of)) layer_f32(m, of, NAMES[i], i ? 0.5f : 0.f); }
    for (size_t i = 0; i < of->layers.n; i++) if (strcmp(of->layers.p[i].name, "inner")) of->layers.p[kept++] = of->layers.p[i];
    of->layers.n = kept;
}
static Why broken(Mem *out_mem, Mem *m, const RRuin *r, uint8_t level, const WorldNeeds *needs, Meshes *out) {
    D3 lo = d3(HUGE_, HUGE_, HUGE_), hi = d3(-HUGE_, -HUGE_, -HUGE_), size; Shells parts = {0}, stands = {0}, fell, bites = {0}, wider = {0}; Break line; Rolls d = rolls_new(r->seed, 0x2B2); unsigned threads = needs->threads; Why why; bool any = false;
    if (r->brittle.n < r->of.n) return "a ruin is told of each of its materials whether it is brittle";
    for (size_t i = 0; i < r->of.n; i++) {
        RShape s; Mesh of, at; Box3 b;
        if (!level || !last_at_level(m, &r->of.p[i], level, &s)) s = r->of.p[i];
        if ((why = needs->thinned(needs->of, m, &s, 200000, &of))) return why;
        at = mesh_weld(m, &of, 1e-6f, threads);
        of = mesh_triangulate(m, &at);
        if (mesh_box(&of, &b)) for (int k = 0; k < 3; k++) { lo.c[k] = least(lo.c[k], (double)b.lo.c[k]); hi.c[k] = most(hi.c[k], (double)b.hi.c[k]); }
        shells(m, &of, (uint32_t)i, &parts);
    }
    if (lo.c[0] > hi.c[0]) return "there is nothing to break";
    size = dsub(hi, lo);
    line = break_new(m, r, lo, hi);
    // Bites out of its sides, most of them near an edge or a corner. What was carved on a wall went with it, though it stood out a little.
    for (uint32_t k = 0; k < r->bites; k++) {
        double side = NEXT(d), up = FROM(d, 0.12, 0.85), q = FROM(d, 0.05, 0.95), x, y, far, r0, r1, r2; D3 c, back;
        if (side < 0.7) { x = lo.c[0] + size.c[0] * (side < 0.35 ? 0.02 : 0.98); y = lo.c[1] + size.c[1] * q; } else { x = lo.c[0] + size.c[0] * q; y = lo.c[1] + size.c[1] * (side < 0.85 ? 0. : 1.); }
        far = most(least(size.c[2], most(size.c[0], size.c[1])) * FROM(d, 0.06, 0.13), 0.05);
        r0 = far * FROM(d, 0.7, 1.2);
        r1 = far * FROM(d, 0.7, 1.2);
        r2 = far * FROM(d, 0.8, 1.6);
        Shell bite = shell_of(lump(m, d3(x, y, lo.c[2] + size.c[2] * up), d3(r0, r1, r2), 0xB17E ^ (k * 77 + (uint32_t)rolls_below(&d, 1 << 20)), 0.22f, 2.), 0, 0);
        for (int i = 0; i < 3; i++) { c.c[i] = (double)(bite.lo.c[i] + bite.hi.c[i]) / 2.; back.c[i] = -c.c[i]; }
        Xf to = xf_move(c), large = xf_scale(d3(1.16, 1.16, 1.16)), from = xf_move(back); Mesh w = mesh_copy(m, &bite.m);
        to = xf_after(&to, &large);
        to = xf_after(&to, &from);
        mesh_move(m, &w, &to);
        PUSH(m, bites, bite);
        PUSH(m, wider, shell_of(w, 0, 0));
    }
    Broken q = {.m = m, .r = r, .line = &line, .parts = &parts, .bites = bites, .wider = wider, .small = r->stone * 0.9};
    SIZED(m, q.out, parts.n);
    share(parts.n, 4, threads, stands_job, &q);
    for (size_t i = 0; i < q.out.n; i++) if (faces_of(&q.out.p[i].m)) PUSH(m, stands, q.out.p[i]);
    stands = held(m, &stands, &parts, size.c[2], threads);
    double ground = lo.c[2] <= 0. && hi.c[2] > 0. ? 0. : lo.c[2];
    fell = fall(m, r, &line, &parts, lo, hi, q.small, level, &d, ground, threads);
    Mesh stones = rubble(m, r, &line, lo, hi, level, &d, ground);
    // It leans about the middle of its foot.
    D3 foot = d3((lo.c[0] + hi.c[0]) / 2., (lo.c[1] + hi.c[1]) / 2., lo.c[2]); Xf lean = xf_at(d3(foot.c[0], foot.c[1], foot.c[2] - r->sunk), d3(r->tilt.c[0], r->tilt.c[1], 0.)), back = xf_move(d3(-foot.c[0], -foot.c[1], -foot.c[2]));
    lean = xf_after(&lean, &back);
    for (size_t i = 0; i < r->of.n; i++) {
        Mesh o = {0}; bool some = false;
        PUSH(out_mem, o.from, 0);
        for (size_t j = 0; j < stands.n; j++) if (stands.p[j].part == i) { mesh_move(m, &stands.p[j].m, &lean); mesh_add(out_mem, &o, &stands.p[j].m); some = true; }
        for (size_t j = 0; j < fell.n; j++) if (fell.p[j].part == i) { mesh_add(out_mem, &o, &fell.p[j].m); some = true; }
        if (i == r->heap && faces_of(&stones)) { mesh_add(out_mem, &o, &stones); some = true; }
        if (some) layered(out_mem, &o);
        any = any || faces_of(&o);
        PUSH(out_mem, *out, o);
    }
    return any ? NULL : "nothing is left of it; let less be gone";
}
static Why whole_ruin(Mem *m, const void *of, uint8_t level, const WorldNeeds *needs, Meshes *out) {
    Mem own; Why why;
    mem_open(&own);
    why = broken(m, &own, of, level, needs, out);
    if (why) why = world_why(m, "%s", why);
    mem_close(&own);
    return why;
}
/// What was broken last, all its parts at once: each of them is asked for on its own.
Why ruin_mesh(Mem *m, const RRuin *r, uint8_t part, uint8_t level, const WorldNeeds *needs, Mesh *out) {
    Text said = needs->kept ? recipe_debug(m, recipe_way_RRuin(), r) : (Text){0};
    if (said.n) { const char *name = world_why(m, "%d %.*s", level, WHY_TEXT(said)); said = (Text){name, strlen(name)}; }
    return last_part(m, needs, said, part, level, whole_ruin, r, out);
}
