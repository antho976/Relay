#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include "orn/in.h"

/// A bead: a line of two points in one place.
static bool ball(const Stroke *s) { return s->at.n == 2 && s->at.p[0].p.c[0] == s->at.p[1].p.c[0] && s->at.p[0].p.c[1] == s->at.p[1].p.c[1] && s->at.p[0].r == s->at.p[1].r; }
static float length(const Dabs *l) { float s = 0.f; for (size_t i = 1; i < l->n; i++) s += len2(sub2(l->p[i].p, l->p[i - 1].p)); return s; }

/// The same line with no more points than it needs to stay within `by`, its width too.
static Dabs straightened(Mem *m, Dabs l, float by) {
    if (l.n < 3) return l;
    Flags keep = {0};
    Edges todo = {0};
    uint32_t last = (uint32_t)l.n - 1;
    SIZED(m, keep, l.n);
    FILL(keep, 0);
    AT(keep, 0) = AT(keep, last) = 1;
    // One that ends where it began is cut in its middle first.
    if (len2(sub2(l.p[0].p, l.p[last].p)) < by) {
        uint32_t half = (uint32_t)(l.n / 2);
        AT(keep, half) = 1;
        PUSH(m, todo, (Edge){{0, half}});
        PUSH(m, todo, (Edge){{half, last}});
    } else PUSH(m, todo, (Edge){{0, last}});
    while (todo.n) {
        uint32_t a = todo.p[--todo.n].v[0], b = todo.p[todo.n].v[1], at = a;
        if (b < a + 2) continue;
        Dab from = AT(l, a), to = AT(l, b);
        V2 e = sub2(to.p, from.p);
        float worst = 0.f;
        for (uint32_t i = a + 1; i < b; i++) {
            V2 d = sub2(l.p[i].p, from.p);
            float t = withinf(dot2(d, e) / mostf(dot2(e, e), 1e-14f), 0.f, 1.f);
            float off = mostf(len2(sub2(d, mul2(e, t))), fabsf(l.p[i].r - (from.r + (to.r - from.r) * t)));
            if (off > worst) { worst = off; at = i; }
        }
        if (worst > by) { AT(keep, at) = 1; PUSH(m, todo, (Edge){{a, at}}); PUSH(m, todo, (Edge){{at, b}}); }
    }
    Dabs out = {0};
    for (size_t i = 0; i < l.n; i++) if (keep.p[i]) PUSH(m, out, l.p[i]);
    return out;
}

/// The wires as they are made: points, and where each is on its own strip: along, round, and which strip.
typedef struct { Mem *m; V3s at, lay; Tris tris; size_t sides; float thick, half; } Wires;
static uint32_t point(Wires *w, V3 p, float u, float v, float strip) { PUSH(w->m, w->at, p); PUSH(w->m, w->lay, v3(u, v, strip)); return (uint32_t)w->at.n - 1; }
static float high(const Wires *w, float r) { return w->thick / 2.f * withinf(sqrtf(r / w->half), 0.35f, 1.6f); }
/// A ring round a wire, one more point than it has sides: its strip is cut along its underside.
static uint32_t ring(Wires *w, Dab d, V2 side, float over, float round, float u, float strip) {
    float h = high(w, d.r);
    uint32_t first = point(w, v3(d.p.c[0], d.p.c[1], over - h), u, 0.f, strip);
    for (size_t k = 1; k <= w->sides; k++) {
        float a = (float)k / (float)w->sides * ORN_TAU;
        V2 q = add2(d.p, mul2(side, sinf(a) * d.r));
        point(w, v3(q.c[0], q.c[1], over - cosf(a) * h), u, (float)k * round, strip);
    }
    return first;
}
static size_t cost(const Stroke *s, size_t sides) { return ball(s) ? sides * 8 : s->at.n * sides * 2; }

/// Every stroke as a wire of its own, oval, as wide as it is drawn. They go into each other where they meet.
static Mesh wires(Mem *mem, const Strokes *strokes, float t, float half, size_t most_, unsigned threads) {
    static const struct { float by; size_t sides; } fine[7] = {{0.05f, 8}, {0.09f, 6}, {0.16f, 6}, {0.24f, 5}, {0.4f, 4}, {0.7f, 4}, {1.f, 3}};
    Mem own;
    mem_open(&own);
    // As fine as so many triangles allow.
    Strokes kept = {0};
    Wires w = {.m = &own, .thick = t, .half = half};
    size_t all = 0;
    SIZED(&own, kept, strokes->n);
    for (int f = 0; f < 7; f++) {
        w.sides = fine[f].sides;
        all = 0;
        for (size_t i = 0; i < strokes->n; i++) {
            const Stroke *s = &strokes->p[i];
            // A long line shows its corners from afar, a bud does not.
            float by = fine[f].by * withinf(half * 30.f / mostf(length(&s->at), half), 0.12f, 1.f);
            kept.p[i] = (Stroke){straightened(&own, s->at, half * by), s->over};
            all += cost(&kept.p[i], w.sides);
        }
        if (all <= most_) break;
    }
    // Still too many: the smallest buds are left out.
    Flags gone = {0};
    SIZED(&own, gone, kept.n);
    FILL(gone, 0);
    if (all > most_) {
        Keyeds order = {0}, spare = {0};
        for (size_t i = 0; i < kept.n; i++) PUSH(&own, order, (Keyed){rising(mostf(length(&kept.p[i].at), kept.p[i].at.n ? kept.p[i].at.p[0].r : 0.f)), (uint32_t)i});
        sort_keyed(&own, &order, &spare, 1);
        for (size_t i = 0; i < order.n && all > most_; i++) { all -= cost(&AT(kept, order.p[i].v), w.sides); AT(gone, order.p[i].v) = 1; }
    }
    float strip = 0.f, long_ = half * 160.f;
    for (size_t i = 0; i < kept.n; i++) {
        if (gone.p[i]) continue;
        Dabs l = kept.p[i].at;
        // A bead is a wire of three rings, one point each at its ends.
        Dab bead[4];
        if (ball(&kept.p[i])) {
            static const float along[4] = {-0.94f, -0.5f, 0.5f, 0.94f};
            for (int k = 0; k < 4; k++) bead[k] = (Dab){add2(l.p[0].p, v2(along[k] * l.p[0].r, 0.f)), l.p[0].r * sqrtf(1.f - along[k] * along[k])};
            l = (Dabs){bead, 4, 4};
        }
        float lift = kept.p[i].over ? t * 0.35f : 0.f, past = 0.f;
        uint32_t was = 0;
        size_t n = l.n;
        strip += 1.f;
        for (size_t k = 0; k < n; k++) {
            Dab d = l.p[k];
            V2 way = unit2(sub2(AT(l, least_n(k + 1, n - 1)).p, AT(l, k ? k - 1 : 0).p)), side = left2(way);
            if (k) past += len2(sub2(d.p, l.p[k - 1].p));
            float over = lift * mostf(sinf(ORN_PI * (float)k / (float)most_n(n - 1, 1)), 0.f), round = ORN_PI * (d.r + high(&w, d.r)) / (float)w.sides;
            // Its ends run out to a point.
            if (!k) {
                V2 c = sub2(d.p, mul2(way, d.r * 0.6f));
                uint32_t tip = (uint32_t)w.at.n;
                for (size_t j = 0; j < w.sides; j++) point(&w, v3(c.c[0], c.c[1], 0.f), 0.f, ((float)j + 0.5f) * round, strip);
                past = d.r * 0.6f;
                was = ring(&w, d, side, over, round, past, strip);
                for (uint32_t j = 0; j < w.sides; j++) PUSH(&own, w.tris, (Tri){{tip + j, was + j + 1, was + j}});
                continue;
            }
            uint32_t next = ring(&w, d, side, over, round, past, strip);
            for (uint32_t j = 0; j < w.sides; j++) {
                PUSH(&own, w.tris, (Tri){{was + j, next + j + 1, next + j}});
                PUSH(&own, w.tris, (Tri){{was + j, was + j + 1, next + j + 1}});
            }
            was = next;
            if (k == n - 1) {
                V2 c = add2(d.p, mul2(way, d.r * 0.6f));
                for (uint32_t j = 0; j < w.sides; j++) {
                    uint32_t tip = point(&w, v3(c.c[0], c.c[1], 0.f), past + d.r * 0.6f, ((float)j + 0.5f) * round, strip);
                    PUSH(&own, w.tris, (Tri){{next + j, next + j + 1, tip}});
                }
            } else if (past > long_) {
                // A long one is laid out in several strips.
                strip += 1.f;
                past = 0.f;
                was = ring(&w, d, side, over, round, 0.f, strip);
            }
        }
    }
    Data laid = {.kind = OF_V3, .v3 = {0}};
    SIZED(&own, laid.v3, w.tris.n * 3);
    for (size_t i = 0; i < laid.v3.n; i++) laid.v3.p[i] = AT(w.lay, w.tris.p[i / 3].v[i % 3]);
    Mesh raw = mesh_of_tris(&own, w.at, w.tris);
    if (!mesh_set(&own, &raw, ORN_STRIP, BY_CORNER, &laid)) give_up("a wire's corner without its place on the strip");
    // Set before the weld, which takes it along: where a face goes in it, its corners' places go too.
    Mesh m = mesh_weld(mem, &raw, 1e-6f, threads);
    mem_close(&own);
    return m;
}

typedef struct { uint64_t pair; float l; uint32_t a, b; } Way;
LIST(Way, Ways);
static uint32_t top_of(Ids top, uint32_t i) { while (AT(top, i) != i) { top.p[i] = AT(top, top.p[i]); i = top.p[i]; } return i; }
static V2 cell_at(const Drawn *d, size_t i) { return add2(d->lo, v2((float)(i % d->n[0]) * d->cell, (float)(i / d->n[0]) * d->cell)); }

/// Bars between the pieces, the shortest that make one of them all: drawn, and put behind the lines.
static void join(Mem *mem, Drawn *d, float half, Strokes *lines, unsigned threads) {
    size_t w = d->n[0], h = d->n[1], n = w * h;
    Mem own;
    mem_open(&own);
    Ids of = {0}, from = {0}, todo = {0};
    SIZED(&own, of, n);
    FILL(of, UINT32_MAX);
    uint32_t pieces = 0;
    const size_t step[4] = {(size_t)0 - 1, 1, (size_t)0 - w, w};
#define THERE(i, k) ((k) == 0 ? (i) % w > 0 : (k) == 1 ? (i) % w + 1 < w : (k) == 2 ? (i) >= w : (i) + w < n)
    for (size_t i = 0; i < n; i++) {
        if (!(AT(d->off, i) < 0.f) || of.p[i] != UINT32_MAX) continue;
        PUSH(&own, todo, (uint32_t)i);
        of.p[i] = pieces;
        while (todo.n) {
            size_t c = todo.p[--todo.n];
            for (int k = 0; k < 4; k++) {
                if (!THERE(c, k)) continue;
                size_t e = c + step[k];
                if (AT(d->off, e) < 0.f && AT(of, e) == UINT32_MAX) { of.p[e] = pieces; PUSH(&own, todo, (uint32_t)e); }
            }
        }
        pieces++;
    }
    if (pieces < 2) { mem_close(&own); return; }
    // Every empty place's nearest ink, handed on outwards.
    SIZED(&own, from, n);
    for (size_t i = 0; i < n; i++) { from.p[i] = of.p[i] == UINT32_MAX ? UINT32_MAX : (uint32_t)i; if (from.p[i] != UINT32_MAX) PUSH(&own, todo, (uint32_t)i); }
    for (size_t at = 0; at < todo.n; at++) {
        size_t c = todo.p[at];
        for (int k = 0; k < 4; k++) {
            if (!THERE(c, k)) continue;
            size_t e = c + step[k];
            if (AT(from, e) == UINT32_MAX) { from.p[e] = from.p[c]; PUSH(&own, todo, (uint32_t)e); }
        }
    }
    // The shortest way between each two pieces that meet.
    Table known = {0};
    Ways ways = {0};
    for (size_t i = 0; i < n; i++) for (int k = 1; k < 4; k += 2) {
        if (!THERE(i, k)) continue;
        uint32_t a = from.p[i], b = AT(from, i + step[k]), p = AT(of, a), q = AT(of, b);
        if (p == q) continue;
        uint64_t both = p < q ? (uint64_t)p << 32 | q : (uint64_t)q << 32 | p;
        float l = hypotf((float)(a % w) - (float)(b % w), (float)(a / w) - (float)(b / w));
        bool made;
        uint32_t e = *table_at(&own, &known, both, 0, (uint32_t)ways.n, &made);
        if (made) PUSH(&own, ways, (Way){both, FLT_MAX, 0, 0});
        if (l < AT(ways, e).l) ways.p[e] = (Way){both, l, a, b};
    }
#undef THERE
    Keyeds order = {0}, spare = {0};
    for (size_t i = 0; i < ways.n; i++) PUSH(&own, order, (Keyed){ways.p[i].pair, (uint32_t)i});
    sort_keyed(&own, &order, &spare, 1);
    for (size_t i = 0; i < order.n; i++) order.p[i].key = rising(AT(ways, order.p[i].v).l);
    sort_keyed(&own, &order, &spare, 1);
    Ids top = {0};
    for (uint32_t i = 0; i < pieces; i++) PUSH(&own, top, i);
    Strokes bars = {0};
    for (size_t i = 0; i < order.n; i++) {
        Way y = AT(ways, order.p[i].v);
        uint32_t p = top_of(top, (uint32_t)(y.pair >> 32)), q = top_of(top, (uint32_t)y.pair);
        if (p == q) continue;
        AT(top, p) = q;
        V2 a = cell_at(d, y.a), b = cell_at(d, y.b), on = mul2(unit2(sub2(b, a)), half);
        ink_even(mem, &bars, (V2[2]){sub2(a, on), add2(b, on)}, 2, half * 0.8f);
    }
    ink_draw(d, &bars, half, 0.f, threads);
    for (size_t i = 0; i < bars.n; i++) ink_push(mem, lines, bars.p[i]);
    mem_close(&own);
}

/// The lines as a relief: its outline where the ink ends, at 0, its crests `t` / 2 over it.
static Mesh relief(Mem *mem, const Drawn *d, float t) {
    size_t w = d->n[0], h = d->n[1];
    Mem own;
    mem_open(&own);
    V3s at = {0};
    Tris tris = {0};
    // Points on the ink by their place, points of the outline by the side they cut: one to the right and one up of each place. Plus one.
    Ids on = {0}, cut = {0};
    SIZED(&own, on, w * h); SIZED(&own, cut, w * h * 2);
    FILL(on, 0); FILL(cut, 0);
    for (size_t y = 0; y + 1 < h; y++) for (size_t x = 0; x + 1 < w; x++) {
        size_t c[4] = {y * w + x, y * w + x + 1, (y + 1) * w + x + 1, (y + 1) * w + x};
        float off[4];
        bool in[4];
        for (int k = 0; k < 4; k++) { off[k] = AT(d->off, c[k]); in[k] = off[k] < 0.f; }
        if (!in[0] && !in[1] && !in[2] && !in[3]) continue;
        // Round the square: its inked corners and where the outline crosses its sides. Two corners across from each other with
        // nothing between them are two pieces.
        uint32_t loops[3][8];
        size_t many[3] = {0}, l = 0;
        bool apart = in[0] == in[2] && in[1] == in[3] && in[0] != in[1] && off[0] + off[1] + off[2] + off[3] >= 0.f;
        size_t first = apart && in[0] ? 1 : 0;
        for (size_t e = 0; e < 4; e++) {
            size_t k = (first + e) % 4, n = (first + e + 1) % 4, a = c[k], b = c[n];
            if (in[k]) {
                uint32_t *v = &AT(on, a);
                if (!*v) {
                    V2 p = cell_at(d, a);
                    PUSH(&own, at, v3(p.c[0], p.c[1], t / 2.f * (0.12f + 0.88f * leastf(AT(d->crest, a), 1.f))));
                    *v = (uint32_t)at.n;
                }
                SPOT(SPOT(loops, l), many[l]++) = *v - 1;
            }
            if (in[k] == in[n]) continue;
            size_t i = least_n(a, b), j = most_n(a, b);
            uint32_t *v = &AT(cut, i * 2 + (j - i == w));
            if (!*v) {
                float s = withinf(d->off.p[i] / (d->off.p[i] - d->off.p[j]), 0.02f, 0.98f);
                V2 p = lerp2(cell_at(d, i), cell_at(d, j), s);
                PUSH(&own, at, v3(p.c[0], p.c[1], 0.f));
                *v = (uint32_t)at.n;
            }
            SPOT(SPOT(loops, l), many[l]++) = *v - 1;
            if (apart && in[k]) l++;
        }
        for (size_t i = 0; i < 3; i++) for (size_t k = 1; k + 1 < many[i]; k++) PUSH(&own, tris, (Tri){{loops[i][0], loops[i][k], loops[i][k + 1]}});
    }
    Mesh m = mesh_of_tris(mem, at, tris);
    mem_close(&own);
    return m;
}

static bool at_rim(V3 p) { return p.c[2] <= 1e-7f; }
static uint64_t side(uint32_t a, uint32_t b) { return a < b ? (uint64_t)a << 32 | b : (uint64_t)b << 32 | a; }

/// A relief and the same turned over under it, one closed skin. Its points know where on the panel they are, so its pictures are
/// laid out as it lies. `top` is of triangles.
static Mesh closed(Mem *mem, const Mesh *top) {
    Mem own;
    mem_open(&own);
    V3s at = {0};
    SIZED(&own, at, top->at.n);
    copy(at.p, top->at.p, at.n * sizeof *at.p);
    float high_ = 0.f;
    for (size_t i = 0; i < at.n; i++) high_ = mostf(high_, at.p[i].c[2]);
    // An edge from one side of a line to the other would be the same edge over and under: it is raised in its middle.
    Table edges = {0}, raised = {0};
    size_t n = faces_of(top);
    bool made;
    for (size_t f = 0; f < n; f++) for (size_t k = 0; k < 3; k++) ++*table_at(&own, &edges, side(AT(top->corners, f * 3 + k), AT(top->corners, f * 3 + (k + 1) % 3)), 0, 0, &made);
    Tris whole_ = {0};
    for (size_t f = 0; f < n; f++) {
        // Round the triangle, new points in their places, cut from the first of them.
        uint32_t round[6];
        size_t many = 0, first = 6;
        for (size_t k = 0; k < 3; k++) {
            uint32_t a = AT(top->corners, f * 3 + k), b = AT(top->corners, f * 3 + (k + 1) % 3);
            round[many++] = a;
            const uint32_t *faces = table_find(&edges, side(a, b), 0);
            if (!faces || *faces < 2 || !at_rim(AT(at, a)) || !at_rim(AT(at, b))) continue;
            uint32_t v = *table_at(&own, &raised, side(a, b), 0, (uint32_t)at.n, &made);
            if (made) {
                V3 p = at.p[a < b ? a : b], q = at.p[a < b ? b : a];
                PUSH(&own, at, v3((p.c[0] + q.c[0]) / 2.f, (p.c[1] + q.c[1]) / 2.f, high_ * 0.6f));
            }
            if (first == 6) first = many;
            round[many++] = v;
        }
        if (first == 6) first = 0;
        for (size_t k = 1; k + 1 < many; k++) PUSH(&own, whole_, (Tri){{round[first], round[(first + k) % many], round[(first + k + 1) % many]}});
    }
    Ids under = {0};
    for (size_t i = 0, had = at.n; i < had; i++) {
        V3 p = at.p[i];
        PUSH(&own, under, at_rim(p) ? (uint32_t)i : (uint32_t)at.n);
        if (!at_rim(p)) PUSH(&own, at, v3(p.c[0], p.c[1], -p.c[2]));
    }
    for (size_t i = 0, had = whole_.n; i < had; i++) {
        Tri t = whole_.p[i];
        PUSH(&own, whole_, (Tri){{AT(under, t.v[0]), AT(under, t.v[2]), AT(under, t.v[1])}});
    }
    Mesh m = mesh_of_tris(mem, at, whole_);
    for (int k = 0; k < 3; k++) {
        Data x = {.kind = OF_F32, .f32 = {0}};
        SIZED(&own, x.f32, at.n);
        for (size_t i = 0; i < at.n; i++) x.f32.p[i] = k < 2 ? at.p[i].c[k] : 1.f;
        if (!mesh_set(mem, &m, ORN_LAID[k], BY_POINT, &x)) give_up("a layer that is not each point's");
    }
    mem_close(&own);
    return m;
}

/// A number in the shortest digits that read back as it, as the Rust's `{}` writes it.
static const char *plain(double x, char to[32]) {
    for (int digits = 0; digits < 18; digits++) { snprintf(to, 32, "%.*f", digits, x); if (strtod(to, NULL) == x) return to; }
    return to;
}

bool openwork_made(Mem *mem, const Design *d, const Panel *panel, float t, size_t tris, Thin thin, void *of, unsigned threads, Mesh *out, OrnWrong *w) {
    V2 size = sub2(panel->hi, panel->lo);
    float line = (float)d->line, longest = mostf(size.c[0], size.c[1]), cell = mostf(line / 3.2f, longest / 1800.f), half = line / 2.f;
    if (cell > line * 0.6f) {
        char x[32];
        snprintf(w->why, sizeof w->why, "line=%s is too fine for something %.2f m across: %.4f or more", plain(d->line, x), (double)longest, (double)(longest / 1080.f));
        return false;
    }
    Mem own;
    mem_open(&own);
    Strokes lines = {0};
    bool whole_;
    Drawn ink = orn_draw(&own, d, panel, cell, &lines, &whole_, threads);
    join(&own, &ink, half, &lines, threads);
    bool good = true;
    if (whole_) *out = wires(mem, &lines, t, half, tris, threads);
    else {
        Mesh m = relief(&own, &ink, t);
        if (faces_of(&m) > tris / 2) good = thin(of, &own, &m, tris / 2, &m, w);
        if (good) *out = closed(mem, &m);
    }
    mem_close(&own);
    if (good && !faces_of(out)) { snprintf(w->why, sizeof w->why, "this design draws nothing on so small a panel: a finer line= and size="); good = false; }
    return good;
}
