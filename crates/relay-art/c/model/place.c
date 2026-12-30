// Copies: put where a recipe says, strewn over a surface, set along the rims of flat faces. src/model/place.rs in C.
#include <float.h>
#include "model/form.h"

/// The most triangles copies may come to.
enum { MOST = 8000000 };

typedef struct { Mem *mem; const Mesh *of; const Put *at; Mesh *to; } Putting;
/// Moved, with only what moves its own: the rest is read from the one it is of.
static Mesh put_down(Mem *mem, const Mesh *of, const Xf *by) {
    Mesh o = *of;
    if (xf_size(by) < 0.) o = mesh_copy(mem, of);     // turned inside out, all of it changes
    else {
        o.at = (V3s){0};
        o.layers = (Layers){0};
        SIZED(mem, o.at, of->at.n);
        copy(o.at.p, of->at.p, of->at.n * sizeof *of->at.p);
        for (size_t l = 0; l < of->layers.n; l++) { Layer y = AT(of->layers, l); if (y.data.kind == OF_V3 && !strcmp(y.name, "normal")) { V3s n = {0}; SIZED(mem, n, y.data.v3.n); copy(n.p, y.data.v3.p, n.n * sizeof *n.p); y.data.v3 = n; } PUSH(mem, o.layers, y); }
    }
    mesh_move(mem, &o, by);
    return o;
}
static void put_some(void *of, size_t from, size_t to) { Putting *p = of; for (size_t i = from; i < to; i++) p->to[i] = put_down(p->mem, &p->of[p->at[i].which], &p->at[i].xf); }
Mesh form_joined(Mem *mem, const Mesh *of, size_t n) {
    // Room for all of it at once: lists that grow as they are filled are moved again and again.
    size_t points = 0, faces = 0, corners = 0;
    for (size_t i = 0; i < n; i++) { points += of[i].at.n; faces += of[i].from.n; corners += of[i].corners.n; }
    Mesh out = {0};
    SIZED(mem, out.at, points); SIZED(mem, out.from, faces + 1); SIZED(mem, out.corners, corners);
    out.at.n = out.from.n = out.corners.n = 0;
    for (size_t i = 0; i < n; i++) mesh_add(mem, &out, &of[i]);
    return out;
}
Why place_copies(Mem *mem, const Mesh *of, size_t n, Puts at, unsigned threads, Mesh *out) {
    size_t all = 0, cap = 0, cap2 = 0;
    for (size_t i = 0; i < at.n; i++) { if (AT(at, i).which >= n) return "a copy of a shape that is not there"; all += of[AT(at, i).which].corners.n / 3; }
    if (all > MOST) return solid_why(mem, "%zu copies come to %.1f million triangles; use fewer, or a simpler shape", at.n, (double)all / 1e6);
    Mesh *own = mem_grow(mem, NULL, &cap, n + 1, sizeof *own), *to = mem_grow(mem, NULL, &cap2, at.n + 1, sizeof *to);
    for (size_t i = 0; i < n; i++) {
        own[i] = of[i];
        if (v2s(&of[i], "uv")) continue;
        own[i] = mesh_copy(mem, &of[i]);
        V2s uv = {0};
        SIZED(mem, uv, own[i].corners.n);
        FILL(uv, uv2(0.f, 0.f));
        set_v2(mem, &own[i], "uv", BY_CORNER, uv);
    }
    Putting p = {mem, own, at.p, to};
    share(at.n, all / (at.n + 1) > 4096 ? 1 : 16, threads, put_some, &p);
    *out = form_joined(mem, to, at.n);
    if (!out->from.n) PUSH(mem, out->from, 0u);
    return NULL;
}
Xf place_standing(V3 at, V3 n, float turn, float scale) {
    V3 x = unit(fabsf(n.c[2]) < 0.95f ? cross(v3(0.f, 0.f, 1.f), n) : cross(v3(0.f, 1.f, 0.f), n)), y = cross(n, x);
    V2 w = way_f(turn);
    V3 x2 = add(mul(x, w.c[0]), mul(y, w.c[1])), y2 = sub(mul(y, w.c[0]), mul(x, w.c[1]));
    Xf out;
    for (int k = 0; k < 3; k++) { out.m[k][0] = (double)(x2.c[k] * scale); out.m[k][1] = (double)(y2.c[k] * scale); out.m[k][2] = (double)(n.c[k] * scale); out.m[k][3] = (double)at.c[k]; }
    return out;
}

// ---- strewn
/// Along the skin, as a feather or a scale lies: its z goes the way that is said of the nearest places, `lift` degrees off the skin, its y looks out.
static Xf lying(const Scatter *s, V3 at, V3 face, float k, Rolls *dice) {
    D3 to = {0};
    for (size_t i = 0; i < s->way_at.n; i++) {
        const D3 off = dsub(d3(at.c[0], at.c[1], at.c[2]), AT(s->way_at, i)), way = AT(s->way_by, i); const double r = s->way_at.n > 1 ? ddot(off, off) + 1e-9 : 1., one = dlen(way);
        to = dadd(to, dmul(way, 1. / (r * (one > 1e-30 ? one : 1.))));
    }
    const double most_ = dlen(to);
    V3 way = most_ > 0. ? v3((float)(to.c[0] / most_), (float)(to.c[1] / most_), (float)(to.c[2] / most_)) : v3(0.f, 0.f, 1.f), on = sub(way, mul(face, dot(way, face)));
    // Where the skin looks straight that way there is none along it: any will do.
    if (len(on) < 1e-3f) on = cross(face, fabsf(face.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f));
    on = unit(on);
    const double turn = rolls_from(dice, -0.5, 0.5) * turned_deg64(s->turn), lift = turned_deg64(s->lift + s->lean * rolls_next(dice));
    const V3 side = cross(face, on); on = add(mul(on, (float)cos(turn)), mul(side, (float)sin(turn)));
    const V3 z = unit(add(mul(on, (float)cos(lift)), mul(face, (float)sin(lift)))), y = unit(sub(mul(face, (float)cos(lift)), mul(on, (float)sin(lift)))), x = cross(y, z), foot = sub(at, mul(face, (float)s->sink * k));
    Xf out;
    for (int c = 0; c < 3; c++) { out.m[c][0] = (double)(x.c[c] * k); out.m[c][1] = (double)(y.c[c] * k); out.m[c][2] = (double)(z.c[c] * k); out.m[c][3] = (double)foot.c[c]; }
    return out;
}
/// Where they lie: which shape, and how it stands. Nothing where there is no room.
static Why strew(Mem *mem, const Scatter *s, const Mesh *of, size_t n_of, const Mesh *on, const Makers *by, Puts *out) {
    Floats wide_ = {0};                              // how wide each is, standing
    float mean = -0.f, widest = 0.f;
    for (size_t i = 0; i < n_of; i++) {
        float r = 0.f;
        for (size_t v = 0; v < of[i].at.n; v++) r = mostf(r, hypotf(AT(of[i].at, v).c[0], AT(of[i].at, v).c[1]));
        r = mostf(r, 1e-5f);
        PUSH(mem, wide_, r);
        mean += r;
        widest = mostf(widest, r);
    }
    mean = mean / (float)n_of * (float)((s->scale[0] + s->scale[1]) / 2.);
    float steep = way_f((float)turned_deg64(s->slope[1])).c[0], flat = way_f((float)turned_deg64(s->slope[0])).c[0];
    // A mask is worked out at points close enough to show its shape.
    Net net = net_bare(mem, on);
    Floats mask = {0};
    if (s->by) {
        Box3 b = net_box(&net);
        float cell = len(sub(b.hi, b.lo)) / 140.f;
        net_split(mem, &net, mostf(cell, 1e-4f), by->threads);
        Around round = net_round(mem, &net);
        V3s normals = net_normals(mem, &net, &round, by->threads);
        if (!by->sculpt || !by->sculpt->numbers) return "nothing here works out a field to strew by";
        Why why = by->sculpt->numbers(by->sculpt->of, mem, &net, normals, &s->by, 1, cell, by->threads, &mask);
        if (why) return why;
    }
    Reals sums = {0};
    double sum = 0.;
    for (size_t i = 0; i < net.tris.n; i++) {
        Tri t = AT(net.tris, i);
        V3 a = AT(net.p, t.v[0]), raw = cross(sub(AT(net.p, t.v[1]), a), sub(AT(net.p, t.v[2]), a)), up = unit(raw);
        float m = 1.f;
        if (s->by) { m = -0.f; for (int k = 0; k < 3; k++) m += withinf(AT(mask, t.v[k]), 0.f, 1.f); m /= 3.f; }
        sum += up.c[2] >= steep - 1e-4f && up.c[2] <= flat + 1e-4f ? (double)(len(raw) * 0.5f * m) : 0.;
        PUSH(mem, sums, sum);
    }
    if (sum <= 0. || !isfinite(sum)) return NULL;
    // Unless it is said: as many as leave about as much bare as is covered.
    size_t n = s->has_n ? s->n : s->density.has ? place(within(round(sum * s->density.x), 1., 400000.)) : place(within(round(sum / ((double)mean * (double)mean * 7.)), 1., 20000.));
    Around round_ = net_round(mem, &net);
    V3s normals = net_normals(mem, &net, &round_, by->threads);
    Rolls dice = rolls_new(s->seed, 0x5CA7);
    // Even in the large and uneven in the small: each keeps its distance, less of it as room runs out.
    float room = s->gap.has ? (float)s->gap.x : (float)sqrt(sum / (double)n * 0.72), floor_ = s->gap.has ? (float)s->gap.x : 0.f;
    float cell = mostf(mostf(room, widest * (float)s->scale[1] * 1.7f), 1e-5f);
    Words grid;
    words_open(&grid, mem, 3, n);
    typedef struct { V3 at; float r; uint32_t next; } There;
    LIST(There, Theres);
    Theres there = {0};
    Ids head = {0};
    size_t missed = 0;
    for (size_t tries = 0; out->n < n && tries < n * 60 + 2000; tries++) {
        Tri t = AT(net.tris, rolls_pick(&dice, sums));
        float u = (float)rolls_next(&dice), v = (float)rolls_next(&dice);
        if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
        const float part[3] = {1.f - u - v, u, v};
        V3 p = v3(0.f, 0.f, 0.f);
        for (int k = 0; k < 3; k++) p = add(p, mul(AT(net.p, t.v[k]), part[k]));
        size_t i = rolls_below(&dice, n_of);
        float k = (float)rolls_from(&dice, s->scale[0], s->scale[1]), r = s->overlap ? 0.f : AT(wide_, i) * k * 0.82f;
        uint32_t key[3];
        for (int c = 0; c < 3; c++) key[c] = (uint32_t)i32_of((double)floorf(p.c[c] / cell));
        bool near = false;
        for (uint32_t q = 0; q < 27 && !near; q++) {
            size_t was = grid.n;
            uint32_t at = words_place(&grid, (uint32_t[]){key[0] + q % 3 - 1, key[1] + q / 3 % 3 - 1, key[2] + q / 9 - 1});
            if (grid.n != was) { PUSH(mem, head, UINT32_MAX); continue; }
            for (uint32_t j = AT(head, at); j != UINT32_MAX && !near; j = AT(there, j).next) near = len(sub(AT(there, j).at, p)) < mostf(room, r + AT(there, j).r);
        }
        if (near) {
            missed++;
            if (missed > 40 && room > floor_) { room = mostf(room * 0.9f, floor_); missed = 0; if (room < 1e-6f) room = 0.f; }
            continue;
        }
        missed = 0;
        size_t was = grid.n;
        uint32_t own = words_place(&grid, key);
        if (grid.n != was) PUSH(mem, head, UINT32_MAX);
        PUSH(mem, there, (There){p, r, AT(head, own)});
        AT(head, own) = (uint32_t)there.n - 1;
        V3 a = AT(net.p, t.v[0]), raw = unit(cross(sub(AT(net.p, t.v[1]), a), sub(AT(net.p, t.v[2]), a))), face = v3(0.f, 0.f, 0.f);
        // Round where the skin is round; flat right up to an edge.
        for (int c = 0; c < 3; c++) { V3 w = AT(normals, t.v[c]); face = add(face, mul(dot(raw, w) > 0.8f ? w : raw, part[c])); }
        face = unit(face);
        if (s->way_at.n) { PUSH(mem, *out, (Put){(uint32_t)i, lying(s, p, face, k, &dice)}); continue; }
        V3 up = unit(lerp(v3(0.f, 0.f, 1.f), face, (float)s->align));
        if (len(up) < 0.5f) up = face;
        if (s->lean > 0.) {
            double turn = rolls_from(&dice, 0., TAU64), l = turned_deg64(s->lean * rolls_next(&dice));
            Xf x = place_standing(v3(0.f, 0.f, 0.f), up, (float)turn, 1.f);
            V3 side = v3((float)x.m[0][0], (float)x.m[1][0], (float)x.m[2][0]);
            up = unit(add(mul(up, (float)cos(l)), mul(side, (float)sin(l))));
        }
        double turn = rolls_from(&dice, -0.5, 0.5) * turned_deg64(s->turn);
        PUSH(mem, *out, (Put){(uint32_t)i, place_standing(sub(p, mul(up, (float)s->sink * k)), up, (float)turn, k)});
    }
    return NULL;
}
Why form_scatter(Mem *mem, const Scatter *s, const Mesh *of, size_t n, const Mesh *on, const Makers *by, Mesh *out) {
    Puts at = {0};
    if (!n) return "scatter() has nothing to put anywhere";
    Mesh t = mesh_triangulate(mem, on);
    Why why = strew(mem, s, of, n, &t, by, &at);
    if (why) return why;
    if (!at.n) return "scatter() found nowhere to put anything: no face of the surface is within `slope` and where `by` is above 0";
    return place_copies(mem, of, n, at, by->threads, out);
}

// ---- flat faces
const char *const PLACE_SIDES[12] = {"top", "bottom", "front", "back", "sides", "all", "x", "-x", "y", "-y", "z", "-z"};
bool place_side(const char *s, FaceSide *out) {
    static const struct { const char *name; FaceSide side; } SIDES[12] = {
        {"top", {SIDE_WAY, {{0.f, 0.f, 1.f}}}}, {"z", {SIDE_WAY, {{0.f, 0.f, 1.f}}}}, {"bottom", {SIDE_WAY, {{0.f, 0.f, -1.f}}}}, {"-z", {SIDE_WAY, {{0.f, 0.f, -1.f}}}},
        {"front", {SIDE_WAY, {{0.f, -1.f, 0.f}}}}, {"-y", {SIDE_WAY, {{0.f, -1.f, 0.f}}}}, {"back", {SIDE_WAY, {{0.f, 1.f, 0.f}}}}, {"y", {SIDE_WAY, {{0.f, 1.f, 0.f}}}},
        {"x", {SIDE_WAY, {{1.f, 0.f, 0.f}}}}, {"-x", {SIDE_WAY, {{-1.f, 0.f, 0.f}}}}, {"sides", {SIDE_SIDES, {{0.f, 0.f, 0.f}}}}, {"all", {SIDE_ALL, {{0.f, 0.f, 0.f}}}}};
    for (int i = 0; i < 12; i++) if (!strcmp(s, SIDES[i].name)) { *out = SIDES[i].side; return true; }
    return false;
}
static bool looks(const FaceSide *s, V3 n) { return s->is == SIDE_WAY ? dot(s->way, n) > 0.9f : s->is == SIDE_SIDES ? fabsf(n.c[2]) < 0.5f : true; }
static uint32_t root(Ids *p, uint32_t x) { while (AT(*p, x) != x) { uint32_t up = AT(*p, AT(*p, x)); AT(*p, x) = up; x = up; } return x; }
LIST(uint64_t, Pairs);
/// The rim of some faces: the edges only one of them has, strung together, each point as it lies in their plane.
static Flats rims(Mem *mem, const Mesh *t, const uint32_t *faces, size_t n, V3 at, V3 x, V3 y) {
    Seen inside, first;
    seen_open(&inside, mem, n * 3);
    for (size_t i = 0; i < n; i++) { Tri v = tri_at(t, faces[i]); for (int k = 0; k < 3; k++) *solid_seen(&inside, two(v.v[k], v.v[(k + 1) % 3])) = 0; }
    Pairs starts = {0};
    for (size_t i = 0; i < n; i++) {
        Tri v = tri_at(t, faces[i]);
        for (int k = 0; k < 3; k++) {
            uint32_t *once = solid_seen(&inside, two(v.v[k], v.v[(k + 1) % 3]));
            if (*once == 0 && solid_found(&inside, two(v.v[(k + 1) % 3], v.v[k])) == UINT32_MAX) PUSH(mem, starts, two(v.v[k], v.v[(k + 1) % 3]));
            *once = 1;
        }
    }
    sort_numbers(starts.p, starts.n);
    seen_open(&first, mem, starts.n);
    Ids left = zeroes_u32(mem, starts.n);
    for (size_t i = 0; i < starts.n; i++) { uint32_t *s = solid_seen(&first, AT(starts, i) >> 32); if (*s == UINT32_MAX) *s = (uint32_t)i; AT(left, *s)++; }
    Flats out = {0};
    for (size_t i = 0; i < starts.n; i++) {
        D2s loop = {0};
        uint32_t v = (uint32_t)(AT(starts, i) >> 32);
        for (;;) {
            uint32_t s = solid_found(&first, v);
            if (s == UINT32_MAX || !AT(left, s)) break;
            AT(left, s)--;
            V3 d = sub(AT(t->at, v), at);
            PUSH(mem, loop, d2((double)dot(d, x), (double)dot(d, y)));
            v = (uint32_t)AT(starts, s + AT(left, s));
        }
        if (loop.n > 2) PUSH(mem, out, loop);
    }
    return out;
}
Patches place_patches(Mem *mem, const Mesh *m, const FaceSide *side, const In *within_, const Flatwork *flat, unsigned threads) {
    Mesh w = mesh_weld(mem, m, 1e-6f, threads), t = mesh_triangulate(mem, &w);
    EdgeMap e = edges_of(mem, &t, threads);
    size_t faces = faces_of(&t);
    V3s n = {0};
    Ids own = {0}, start = {0}, face = {0}, next = {0};
    Box3 b = {0};
    mesh_box(&t, &b);
    float tight = len(sub(b.hi, b.lo)) * 1e-4f;
    // Faces in one plane that touch are one.
    for (size_t f = 0; f < faces; f++) { PUSH(mem, n, unit(face_way(&t, f))); PUSH(mem, own, (uint32_t)f); }
    for (size_t i = 0; i < e.ends.n; i++) {
        if (AT(e.start, i + 1) - AT(e.start, i) != 2) continue;
        uint32_t p = AT(e.corner_face, AT(e.corners, AT(e.start, i))), q = AT(e.corner_face, AT(e.corners, AT(e.start, i) + 1));
        if (dot(AT(n, p), AT(n, q)) > 0.99995f) { p = root(&own, p); q = root(&own, q); AT(own, p > q ? p : q) = p < q ? p : q; }
    }
    start = zeroes_u32(mem, faces + 1);
    next = zeroes_u32(mem, faces);
    SIZED(mem, face, faces);
    for (uint32_t f = 0; f < faces; f++) { uint32_t r = root(&own, f); AT(own, f) = r; AT(start, r + 1)++; }
    for (size_t f = 0; f < faces; f++) AT(start, f + 1) += AT(start, f);
    for (uint32_t f = 0; f < faces; f++) { uint32_t r = AT(own, f); AT(face, AT(start, r) + AT(next, r)) = f; AT(next, r)++; }
    Patches all = {0}, out = {0};
    for (size_t g = 0; g < faces; g++) {
        size_t many = AT(next, g);
        if (!many) continue;
        const uint32_t *in = SPAN(face, AT(start, g), many);
        V3 raw = v3(0.f, 0.f, 0.f), mid = raw, x, y;
        for (size_t i = 0; i < many; i++) raw = add(raw, face_way(&t, in[i]));
        V3 up = unit(raw), at = corner_at(&t, (size_t)in[0] * 3);
        if (!looks(side, up)) continue;
        // Every point in the plane: a slow bend is not flat.
        bool even = true;
        for (size_t i = 0; i < many * 3 && even; i++) even = !(fabsf(dot(sub(corner_at(&t, (size_t)in[i / 3] * 3 + i % 3), at), up)) > tight);
        if (!even) continue;
        if (within_ && within_->is) {
            for (size_t i = 0; i < many * 3; i++) mid = add(mid, corner_at(&t, (size_t)in[i / 3] * 3 + i % 3));
            mid = mul(mid, 1.f / (float)(many * 3));
            bool off = false;
            for (int k = 0; k < 3; k++) off |= (double)mid.c[k] < within_->lo.c[k] - 1e-6 || (double)mid.c[k] > within_->hi.c[k] + 1e-6;
            if (off) continue;
        }
        Patch p = {.xf = place_standing(at, up, 0.f, 1.f), .area = (double)len(raw) / 2.};
        for (int k = 0; k < 3; k++) { x.c[k] = (float)p.xf.m[k][0]; y.c[k] = (float)p.xf.m[k][1]; }
        Flats loops = rims(mem, &t, in, many, at, x, y);
        if (!loops.n) for (size_t i = 0; i < many; i++) {
            D2s one = {0};
            for (size_t k = 0; k < 3; k++) { V3 d = sub(corner_at(&t, (size_t)in[i] * 3 + k), at); PUSH(mem, one, d2((double)dot(d, x), (double)dot(d, y))); }
            PUSH(mem, loops, one);
        }
        p.region = flat->clean(flat->of, mem, loops);
        if (p.area > 0. && p.region.n) PUSH(mem, all, p);
    }
    // None smaller than a hundredth of the largest, the largest first.
    double large = 0.;
    for (size_t i = 0; i < all.n; i++) large = most(large, AT(all, i).area);
    Keyeds order = {0}, spare = {0};
    for (size_t i = 0; i < all.n; i++) if (AT(all, i).area > large * 0.01) PUSH(mem, order, (Keyed){~rising(AT(all, i).area), (uint32_t)i});
    sort_keyed(mem, &order, &spare, 1);
    for (size_t i = 0; i < order.n; i++) PUSH(mem, out, AT(all, AT(order, i).v));
    return out;
}
void form_box(Flats f, D2 *lo, D2 *hi) {
    *lo = d2(INFINITY, INFINITY); *hi = d2(-INFINITY, -INFINITY);
    for (size_t i = 0; i < f.n; i++) for (size_t j = 0; j < AT(f, i).n; j++) for (int k = 0; k < 2; k++) { double x = AT(AT(f, i), j).c[k]; lo->c[k] = least(lo->c[k], x); hi->c[k] = most(hi->c[k], x); }
}
static bool bends(D2 a, D2 b, D2 c) {
    double dx = b.c[0] - a.c[0], dy = b.c[1] - a.c[1], ex = c.c[0] - b.c[0], ey = c.c[1] - b.c[1];
    return fabs(atan2(dx * ey - dy * ex, dx * ex + dy * ey)) > 0.5;
}
static Put at_flat(const Patch *p, double x, double y) { Xf move = xf_move(d3(x, y, 0.)); return (Put){0, xf_after(&p->xf, &move)}; }
Why form_studs(Mem *mem, const Studs *s, const Mesh *of, const Mesh *on, const Flatwork *flat, unsigned threads, Mesh *out) {
    Puts at = {0};
    Patches all = place_patches(mem, on, &s->side, &s->in, flat, threads);
    for (size_t q = 0; q < all.n; q++) {
        const Patch *p = &AT(all, q);
        Flats inner = flat->plain(flat->of, mem, flat->grown(flat->of, mem, p->region, -s->inset, true, 2.), s->every * 1e-3);
        if (s->fill) {
            D2 lo, hi;
            form_box(inner, &lo, &hi);
            double w = hi.c[0] - lo.c[0], h = hi.c[1] - lo.c[1];
            if (w <= 0. || h <= 0.) continue;
            size_t nx = place(floor(w / s->every)), ny = place(floor(h / s->every));
            if ((double)nx * (double)ny > 100000.) return "rivets(fill=True) would set over 100,000; make `every` larger";
            for (size_t j = 0; j <= ny; j++) for (size_t i = 0; i <= nx; i++) {
                double x = (lo.c[0] + hi.c[0] - (double)nx * s->every) / 2. + (double)i * s->every, y = (lo.c[1] + hi.c[1] - (double)ny * s->every) / 2. + (double)j * s->every;
                if (place_inside(inner, x, y, s->every * 1e-6)) PUSH(mem, at, at_flat(p, x, y));
            }
            continue;
        }
        for (size_t l = 0; l < inner.n; l++) {
            // From corner to corner, evenly between.
            D2s lp = AT(inner, l);
            size_t n = lp.n;
            Ids corners = {0};
            for (size_t i = 0; i < n; i++) if (bends(AT(lp, (i + n - 1) % n), AT(lp, i), AT(lp, (i + 1) % n))) PUSH(mem, corners, (uint32_t)i);
            for (size_t r = 0; r < upper_n(corners.n, 1); r++) {
                size_t a = corners.n ? AT(corners, r) : 0, b = !corners.n ? n : r + 1 < corners.n ? AT(corners, r + 1) : AT(corners, 0) + n;
                if (s->corners && corners.n) { PUSH(mem, at, at_flat(p, AT(lp, a).c[0], AT(lp, a).c[1])); continue; }
                D3s line = {0};
                for (size_t i = a; i <= b; i++) { D2 c = AT(lp, i % n); PUSH(mem, line, d3(c.c[0], c.c[1], 0.)); }
                size_t k = upper_n(place(round(curve_long(line, false) / s->every)), 1);
                if (k > 20000) return "rivets() would set over 20,000 along one edge; make `every` larger";
                D3s even = curve_even(mem, line, k, false);
                for (size_t i = 0; i + 1 < even.n; i++) PUSH(mem, at, at_flat(p, AT(even, i).c[0], AT(even, i).c[1]));
            }
        }
    }
    if (!at.n) return "rivets() found no flat face on that side wide enough for `inset`";
    return place_copies(mem, of, 1, at, threads, out);
}
bool place_inside(Flats loops, double x, double y, double near) {
    bool odd = false;
    for (size_t q = 0; q < loops.n; q++) {
        D2s l = AT(loops, q);
        for (size_t i = 0; i < l.n; i++) {
            D2 a = AT(l, i), b = AT(l, (i + 1) % l.n);
            double dx = b.c[0] - a.c[0], dy = b.c[1] - a.c[1];
            double t = within(((x - a.c[0]) * dx + (y - a.c[1]) * dy) / most(dx * dx + dy * dy, 1e-300), 0., 1.);
            if (hypot(x - a.c[0] - t * dx, y - a.c[1] - t * dy) <= near) return true;
            if ((a.c[1] > y) != (b.c[1] > y) && x < a.c[0] + (y - a.c[1]) / dy * dx) odd = !odd;
        }
    }
    return odd;
}
