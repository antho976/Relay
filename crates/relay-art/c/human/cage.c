#include "human/cage.h"
#include <stdlib.h>
#include <string.h>

static inline uint32_t side_of(const CageNet *n, uint32_t a, uint32_t b) { return a < b ? map_get(&n->of, a, b, 0) : map_get(&n->of, b, a, 0); }
static CageNet net_of(Mem *m, Ids from, Ids v, Flags mid) {
    CageNet n = {.from = from, .v = v, .mid = mid};
    for (size_t i = 0; i + 1 < from.n; i++) {
        size_t many;
        const uint32_t *f = cage_face(&n, i, &many);
        for (size_t k = 0; k < many; k++) {
            uint32_t a = f[k], b = f[(k + 1) % many], s = side_of(&n, a, b);
            if (s != UINT32_MAX) { AT(n.sides, s).g = (uint32_t)i; continue; }
            if (a > b) { uint32_t x = a; a = b; b = x; }
            map_set(m, &n.of, a, b, 0, (uint32_t)n.sides.n);
            PUSH(m, n.sides, (CageSide){a, b, (uint32_t)i, UINT32_MAX, false});
        }
    }
    for (size_t i = 0; i < n.sides.n; i++) { CageSide *s = &AT(n.sides, i); s->in_mid = s->g == UINT32_MAX && AT(mid, s->a) && AT(mid, s->b); }
    return n;
}
/// The point an edge is cut at in the finer net, and that in a face's middle.
static uint32_t half(const CageNet *n, uint32_t a, uint32_t b) { uint32_t s = side_of(n, a, b); return (uint32_t)n->mid.n + (s == UINT32_MAX ? 0 : s); }
static uint32_t heart(const CageNet *n, size_t f) { return (uint32_t)(n->mid.n + n->sides.n + f); }
/// Each face cut in as many as it has corners, those of face 0 first. The points it had keep their numbers.
static CageNet finer(Mem *m, const CageNet *n) {
    Flags mid = {0};
    Ids from = {0}, v = {0};
    size_t faces = cage_faces(n);
    SIZED(m, mid, n->mid.n + n->sides.n + faces);
    for (size_t i = 0; i < mid.n; i++) AT(mid, i) = i < n->mid.n ? AT(n->mid, i) : i < n->mid.n + n->sides.n ? AT(n->sides, i - n->mid.n).in_mid : 0;
    PUSH(m, from, 0);
    for (size_t i = 0; i < faces; i++) {
        size_t many;
        const uint32_t *f = cage_face(n, i, &many);
        for (size_t k = 0; k < many; k++) {
            size_t was = (k + many - 1) % many;
            PUSH(m, v, f[k]);
            PUSH(m, v, half(n, f[k], f[(k + 1) % many]));
            PUSH(m, v, heart(n, i));
            PUSH(m, v, half(n, f[was], f[k]));
            PUSH(m, from, (uint32_t)v.n);
        }
    }
    return net_of(m, from, v, mid);
}
CageNets cage_nets(Mem *m, Ids from, Ids v, Flags mid, size_t levels) {
    CageNets all = {0};
    PUSH(m, all, net_of(m, from, v, mid));
    for (size_t i = 0; i < levels; i++) { CageNet n = finer(m, &AT(all, i)); PUSH(m, all, n); }
    return all;
}

static inline void more(float *a, const float *b, float by, size_t wide) { for (size_t k = 0; k < wide; k++) a[k] += b[k] * by; }
enum { MOST = 8 };                                                  // numbers a point
/// Where the finer net's points lie.
static Floats cut(Mem *m, const CageNet *n, const float *at, size_t w) {
    size_t points = n->mid.n, faces = cage_faces(n), sides = n->sides.n;
    Floats out = {0}, round = {0};
    SIZED(m, out, (points + sides + faces) * w);
    FILL(out, 0.f);
    float *hearts = out.p + (points + sides) * w, *edges = out.p + points * w;
    for (size_t i = 0; i < faces; i++) {
        size_t many;
        const uint32_t *f = cage_face(n, i, &many);
        for (size_t k = 0; k < many; k++) more(hearts + i * w, at + f[k] * w, 1.f / (float)many, w);
    }
    // Round each point: its faces' middles, its edges' middles, its open edges' other ends; and how many of each.
    size_t each = w * 3 + 3;
    SIZED(m, round, points * each);
    FILL(round, 0.f);
#define ROUND(v) (round.p + (size_t)(v) * each)
    for (size_t i = 0; i < faces; i++) {
        size_t many;
        const uint32_t *f = cage_face(n, i, &many);
        for (size_t k = 0; k < many; k++) { float *r = ROUND(f[k]); more(r, hearts + i * w, 1.f, w); r[w * 3] += 1.f; }
    }
    for (size_t i = 0; i < sides; i++) {
        const CageSide *s = &AT(n->sides, i);
        const float *a = at + s->a * w, *b = at + s->b * w;
        float mid[MOST] = {0}, *p = edges + i * w;
        more(mid, a, 0.5f, w);
        more(mid, b, 0.5f, w);
        for (int end = 0; end < 2; end++) {
            uint32_t v = end ? s->b : s->a;
            float *r = ROUND(v), k = AT(n->mid, v) && !s->in_mid ? 2.f : 1.f;        // beside the middle, what is off it is there twice
            more(r + w, mid, k, w);
            r[w * 3 + 1] += k;
            if (s->g == UINT32_MAX && !s->in_mid) { more(r + w * 2, end ? a : b, 1.f, w); r[w * 3 + 2] += 1.f; }
        }
        if (s->g != UINT32_MAX) { more(p, mid, 0.5f, w); more(p, hearts + s->f * w, 0.25f, w); more(p, hearts + s->g * w, 0.25f, w); }
        else if (s->in_mid) { more(p, mid, 0.5f, w); more(p, hearts + s->f * w, 0.5f, w); p[0] = 0.f; }
        else memcpy(p, mid, w * sizeof *p);
    }
    for (size_t v = 0; v < points; v++) {
        const float *own = at + v * w, *r = ROUND(v);
        float *p = out.p + v * w, faces_ = r[w * 3], e = r[w * 3 + 1], open = r[w * 3 + 2];
        if (open >= 1.f) {
            // On an open rim, the rim's own curve. One that ends in the middle goes on over there.
            more(p, own, 0.75f, w);
            more(p, r + w * 2, 0.25f / open, w);
        } else if (faces_ > 0.f) {
            more(p, r, 1.f / (faces_ * e), w);
            more(p, r + w, 2.f / (e * e), w);
            more(p, own, (e - 3.f) / e, w);
        } else memcpy(p, own, w * sizeof *p);
        if (AT(n->mid, v)) p[0] = 0.f;
    }
#undef ROUND
    return out;
}
/// Where each point comes to lie when the net is made finer without end. Faces have four sides here.
static Floats limit(Mem *m, const CageNet *n, const float *at, size_t w) {
    size_t points = n->mid.n, each = w * 3 + 2;
    Floats out = {0}, round = {0};
    // Neighbours along edges and across faces, and an open rim's; how many along edges, how many of the rim.
    SIZED(m, round, points * each);
    FILL(round, 0.f);
    for (size_t i = 0; i < n->sides.n; i++) {
        const CageSide *s = &AT(n->sides, i);
        for (int end = 0; end < 2; end++) {
            uint32_t v = end ? s->b : s->a, o = end ? s->a : s->b;
            float *r = round.p + v * each, k = AT(n->mid, v) && !s->in_mid ? 2.f : 1.f;
            more(r, at + o * w, k, w);
            r[w * 3] += k;
            if (s->g == UINT32_MAX && !s->in_mid) { more(r + w * 2, at + o * w, 1.f, w); r[w * 3 + 1] += 1.f; }
        }
    }
    for (size_t i = 0; i < cage_faces(n); i++) {
        size_t many;
        const uint32_t *f = cage_face(n, i, &many);
        for (size_t k = 0; k < many; k++) more(round.p + f[k] * each + w, at + f[(k + 2) % many] * w, AT(n->mid, f[k]) ? 2.f : 1.f, w);
    }
    SIZED(m, out, points * w);
    FILL(out, 0.f);
    for (size_t v = 0; v < points; v++) {
        const float *r = round.p + v * each, *own = at + v * w;
        float *p = out.p + v * w, k = r[w * 3], open = r[w * 3 + 1];
        if (open > 0.f) {
            more(p, own, 2.f / 3.f, w);
            more(p, r + w * 2, 1.f / 3.f / open, w);
        } else if (k > 0.f) {
            float all = 1.f / (k * (k + 5.f));
            more(p, own, k * k * all, w);
            more(p, r, 4.f * all, w);
            more(p, r + w, all, w);
        } else memcpy(p, own, w * sizeof *p);
        if (AT(n->mid, v)) p[0] = 0.f;
    }
    return out;
}
Floats cage_smooth(Mem *m, const CageNets *n, const float *at, size_t wide) {
    if (wide > MOST || n->n < 2) give_up("a cage asked for more than it has");
    Mem own;
    mem_open(&own);
    size_t last = n->n - 1;
    Floats p = cut(&own, &AT(*n, 0), at, wide);
    for (size_t i = 1; i < last; i++) p = cut(&own, &AT(*n, i), p.p, wide);
    Floats out = limit(m, &AT(*n, last), p.p, wide);
    mem_close(&own);
    return out;
}
static V3s as_places(Floats f) { return (V3s){(V3 *)(void *)f.p, f.n / 3, f.n / 3}; }
V3s cage_smooth3(Mem *m, const CageNets *n, V3s at) {
    if (at.n != AT(*n, 0).mid.n) give_up("a cage given as many places as it has not");
    return as_places(cage_smooth(m, n, at.p->c, 3));
}
V3s cage_through(Mem *m, const CageNets *n, V3s on, int rounds) {
    if (on.n != AT(*n, 0).mid.n) give_up("a cage given as many places as it has not");
    V3s c = {0};
    SIZED(m, c, on.n);
    copy(c.p, on.p, on.n * sizeof *on.p);
    for (int i = 0; i < rounds; i++) {
        Mem own;
        mem_open(&own);
        V3s got = as_places(limit(&own, &AT(*n, 1), cut(&own, &AT(*n, 0), c.p->c, 3).p, 3));
        for (size_t v = 0; v < c.n; v++) for (int k = 0; k < 3; k++) AT(c, v).c[k] += AT(on, v).c[k] - AT(got, v).c[k];
        mem_close(&own);
    }
    return c;
}
Ids cage_chain(Mem *m, const CageNets *n, Ids line) {
    for (size_t i = 0; i + 1 < n->n; i++) {
        Ids out = {0};
        for (size_t k = 0; k + 1 < line.n; k++) { PUSH(m, out, AT(line, k)); PUSH(m, out, half(&AT(*n, i), AT(line, k), AT(line, k + 1))); }
        if (line.n) PUSH(m, out, AT(line, line.n - 1));
        line = out;
    }
    return line;
}
Floats cage_misses(Mem *m, const CageNets *nets, V3s at) {
    size_t all = cage_faces(&AT(*nets, 0));
    Ids first = {0};
    Floats out = {0};
    SIZED(m, first, all);
    for (size_t i = 0; i < all; i++) AT(first, i) = (uint32_t)i;
    SIZED(m, out, all * (nets->n - 1));
    FILL(out, 0.f);
    for (size_t l = 0; l + 1 < nets->n; l++) {
        const CageNet *n = &AT(*nets, l);
        Ids next = {0};
        for (size_t i = 0; i < cage_faces(n); i++) {
            size_t many;
            const uint32_t *f = cage_face(n, i, &many), o = AT(first, i);
            V3 c = {{0}};
            for (size_t k = 0; k < many; k++) c = add(c, AT(at, f[k]));
            c = mul(c, 1.f / (float)many);
            float d = len(sub(AT(at, heart(n, i)), c));
            for (size_t k = 0; k < many; k++) {
                uint32_t a = f[k], b = f[(k + 1) % many];
                d = mostf(d, len(sub(AT(at, half(n, a, b)), mul(add(AT(at, a), AT(at, b)), 0.5f))));
                PUSH(m, next, o);
            }
            float *worst = &AT(out, l * all + o);
            *worst = mostf(*worst, d);
        }
        first = next;
    }
    return out;
}

typedef struct { uint32_t f, first; size_t net; } Leaf;
LIST(Leaf, Leaves);
typedef struct { const CageNets *n; Flags parted[8]; } Parted;       // by net: which of its edges are cut
static size_t along(const Parted *p, size_t k, uint32_t a, uint32_t b, uint32_t *out, size_t n) {
    uint32_t s = side_of(&AT(*p->n, k), a, b);
    if (s == UINT32_MAX || !AT(p->parted[k], s)) { if (n >= 64) give_up("a face of a cage with too many beside it"); out[n] = a; return n + 1; }
    uint32_t mid = (uint32_t)AT(*p->n, k).mid.n + s;
    n = along(p, k + 1, a, mid, out, n);
    return along(p, k + 1, mid, b, out, n);
}
static float apart2(V3s at, uint32_t a, uint32_t b) { V3 d = sub(AT(at, a), AT(at, b)); return d.c[0] * d.c[0] + d.c[1] * d.c[1] + d.c[2] * d.c[2]; }
CageTris cage_tris(Mem *m, const CageNets *nets, V3s at, CageLevel level) {
    size_t last = nets->n - 1;
    if (last >= 8) give_up("a cage cut finer than there is room for");
    Parted parted = {.n = nets};
    Edges now = {0};                                                // faces still to be cut or drawn, with the first net's face they are of
    Leaves leaves = {0};
    for (size_t f = 0; f < cage_faces(&AT(*nets, 0)); f++) PUSH(m, now, (Edge){{(uint32_t)f, (uint32_t)f}});
    for (size_t k = 0; k <= last; k++) {
        const CageNet *n = &AT(*nets, k);
        SIZED(m, parted.parted[k], n->sides.n);
        FILL(parted.parted[k], 0);
        Edges next = {0};
        for (size_t i = 0; i < now.n; i++) {
            uint32_t f = AT(now, i).v[0], first = AT(now, i).v[1];
            if (k < last && k < (level.at ? level.at(level.of, first) : level.all)) {
                size_t many;
                const uint32_t *v = cage_face(n, f, &many);
                for (size_t c = 0; c < many; c++) {
                    AT(parted.parted[k], side_of(n, v[c], v[(c + 1) % many])) = 1;
                    PUSH(m, next, (Edge){{AT(n->from, f) + (uint32_t)c, first}});
                }
            } else PUSH(m, leaves, (Leaf){f, first, k});
        }
        now = next;
    }
    CageTris out = {0};
#define TRI(a, b, c) PUSH(m, out, (CageTri){{{a, b, c}}, l.first})
    for (size_t i = 0; i < leaves.n; i++) {
        Leaf l = AT(leaves, i);
        const CageNet *n = &AT(*nets, l.net);
        size_t many, all = 0;
        const uint32_t *v = cage_face(n, l.f, &many);
        uint32_t p[64];
        for (size_t c = 0; c < many; c++) all = along(&parted, l.net, v[c], v[(c + 1) % many], p, all);
        if (all == 3) TRI(p[0], p[1], p[2]);
        else if (all == 4 && apart2(at, p[1], p[3]) < apart2(at, p[0], p[2]) * 0.98f) { TRI(p[0], p[1], p[3]); TRI(p[1], p[2], p[3]); }
        else if (all == 4) { TRI(p[0], p[1], p[2]); TRI(p[0], p[2], p[3]); }
        // Round its middle, which the finer net has.
        else if (l.net < last) { uint32_t h = heart(n, l.f); for (size_t c = 0; c < all; c++) TRI(h, p[c], p[(c + 1) % all]); }
        else for (size_t c = 2; c < all; c++) TRI(p[0], p[c - 1], p[c]);
    }
#undef TRI
    return out;
}
V3s cage_normals(Mem *m, V3s at, Tris tris) {
    V3s n = {0};
    SIZED(m, n, at.n);
    FILL(n, ((V3){{0}}));
    for (size_t i = 0; i < tris.n; i++) {
        const uint32_t *t = AT(tris, i).v;
        V3 a = AT(at, t[0]), up = cross(sub(AT(at, t[1]), a), sub(AT(at, t[2]), a));
        for (int k = 0; k < 3; k++) AT(n, t[k]) = add(AT(n, t[k]), up);
    }
    for (size_t i = 0; i < n.n; i++) { V3 *x = &AT(n, i); *x = unit(fabsf(AT(at, i).c[0]) < 1e-7f ? v3(0.f, x->c[1], x->c[2]) : *x); }
    return n;
}

// ---- as it is written: the file is the program's own, and one that is not whole ends it
static uint32_t named(const CageWritten *w, const char *n) {
    for (size_t i = 0; i < w->names.n; i++) if (!strcmp(AT(w->names, i), n)) return (uint32_t)i;
    give_up("the head's cage names a point there is not");
}
static void face(Mem *m, CageWritten *w, const uint32_t *v, size_t n) { for (size_t i = 0; i < n; i++) PUSH(m, w->v, v[i]); PUSH(m, w->from, (uint32_t)w->v.n); }
static Ids points(Mem *m, const CageWritten *w, Words of, size_t from, size_t to) { Ids o = {0}; for (size_t i = from; i < to; i++) PUSH(m, o, named(w, AT(of, i))); return o; }
static void turn_face(CageWritten *w, size_t f) { for (uint32_t a = AT(w->from, f), b = AT(w->from, f + 1); a + 1 < b; a++, b--) { uint32_t x = AT(w->v, a); AT(w->v, a) = AT(w->v, b - 1); AT(w->v, b - 1) = x; } }
/// All faces turned the way the first is, and that one so that the whole has its outside outside.
static void orient(Mem *m, CageWritten *w) {
    size_t faces = w->from.n - 1;
    Map3 of = {0};
    Edges two = {0};                                                // by edge: the faces it is of
    for (size_t i = 0; i < faces; i++) for (uint32_t a = AT(w->from, i), n = AT(w->from, i + 1) - a, k = 0; k < n; k++) {
        uint32_t p = AT(w->v, a + k), q = AT(w->v, a + (k + 1) % n), lo = p < q ? p : q, hi = p < q ? q : p, at = map_get(&of, lo, hi, 0);
        if (at == UINT32_MAX) { map_set(m, &of, lo, hi, 0, (uint32_t)two.n); PUSH(m, two, (Edge){{(uint32_t)i, UINT32_MAX}}); }
        else if (AT(two, at).v[1] == UINT32_MAX) AT(two, at).v[1] = (uint32_t)i;
        else give_up("the head's cage has an edge of more than two faces");
    }
    Flags done = {0};
    Ids todo = {0};
    SIZED(m, done, faces);
    FILL(done, 0);
    if (!faces) give_up("the head's cage has no faces");
    AT(done, 0) = 1;
    PUSH(m, todo, 0);
    while (todo.n) {
        uint32_t i = AT(todo, todo.n - 1);
        todo.n--;
        for (uint32_t a = AT(w->from, i), n = AT(w->from, i + 1) - a, k = 0; k < n; k++) {
            uint32_t p = AT(w->v, a + k), q = AT(w->v, a + (k + 1) % n);
            Edge e = AT(two, map_get(&of, p < q ? p : q, p < q ? q : p, 0));
            for (int s = 0; s < 2; s++) {
                uint32_t j = e.v[s];
                if (j == UINT32_MAX || AT(done, j)) continue;
                AT(done, j) = 1;
                bool same = false;
                for (uint32_t b = AT(w->from, j), many = AT(w->from, j + 1) - b, c = 0; c < many; c++) same |= AT(w->v, b + c) == p && AT(w->v, b + (c + 1) % many) == q;
                if (same) turn_face(w, j);
                PUSH(m, todo, j);
            }
        }
    }
    float vol = -0.f;
    for (size_t i = 0; i < faces; i++) {
        uint32_t a = AT(w->from, i), n = AT(w->from, i + 1) - a;
        if (!AT(done, i)) give_up("the head's cage has a face that is joined to nothing");
        V3 c = {{0}};
        for (uint32_t k = 0; k < n; k++) c = add(c, AT(w->at, AT(w->v, a + k)));
        c = mul(c, 1.f / (float)n);
        float s = -0.f;
        for (uint32_t k = 0; k < n; k++) s += dot(c, cross(AT(w->at, AT(w->v, a + k)), AT(w->at, AT(w->v, a + (k + 1) % n))));
        vol += s;
    }
    if (vol < 0.f) for (size_t i = 0; i < faces; i++) turn_face(w, i);
}
CageWritten cage_read(Mem *m, const char *text, size_t n) {
    CageWritten w = {0};
    PUSH(m, w.from, 0);
    char *all = 0;
    size_t room = 0;
    all = mem_grow(m, all, &room, n + 1, 1);
    memcpy(all, text, n);
    all[n] = 0;
    // Points first: a face may name one that is said after it.
    LIST(Words, Lines);
    Lines lines = {0};
    for (char *at = all, *end; at < all + n; at = end + 1) {
        end = at + strcspn(at, "\n");
        *end = 0;
        at[strcspn(at, "#")] = 0;
        Words l = {0};
        for (char *p = at; *(p += strspn(p, " \t\r"));) { char *stop = p + strcspn(p, " \t\r"); bool on = *stop; *stop = 0; PUSH(m, l, p); p = stop + on; }
        PUSH(m, lines, l);
        if (!l.n || strcmp(AT(l, 0), "v")) continue;
        if (l.n != 5) give_up("the head's cage has a point that lacks a number");
        V3 p;
        for (size_t k = 0; k < 3; k++) p.c[k] = strtof(AT(l, k + 2), 0);
        PUSH(m, w.names, AT(l, 1));
        PUSH(m, w.at, p);
    }
    // Rows joined to the next, then faces said by themselves, then two lines joined.
    CageWritten rest = w;
    bool grid = false;
    Words last = {0}, faces = {0};
    Ids many = {0};
    for (size_t i = 0; i < lines.n; i++) {
        Words l = AT(lines, i);
        if (!l.n) { grid = false; continue; }
        const char *first = AT(l, 0);
        if (!strcmp(first, "v")) continue;
        if (!strcmp(first, "g")) { grid = true; last.n = 0; continue; }
        if (!strcmp(first, "f")) { for (size_t k = 1; k < l.n; k++) PUSH(m, faces, AT(l, k)); PUSH(m, many, (uint32_t)l.n - 1); continue; }
        if (!strcmp(first, "z")) continue;
        if (!grid) give_up("the head's cage has a line that says nothing");
        for (size_t k = 1; k < l.n && k < last.n; k++) {
            const char *q[4] = {AT(last, k - 1), AT(last, k), AT(l, k), AT(l, k - 1)}, *f[4];
            size_t c = 0;
            bool none = false;
            for (int j = 0; j < 4; j++) {
                bool again = false;
                none |= !strcmp(q[j], ".");
                for (size_t s = 0; s < c; s++) again |= !strcmp(f[s], q[j]);
                if (!again) f[c++] = q[j];
            }
            if (none || c < 3) continue;
            for (size_t s = 0; s < c; s++) PUSH(m, faces, f[s]);
            PUSH(m, many, (uint32_t)c);
        }
        last = l;
    }
    for (size_t i = 0, at = 0; i < many.n; at += AT(many, i++)) { Ids f = points(m, &rest, faces, at, at + AT(many, i)); face(m, &w, f.p, f.n); }
    for (size_t i = 0; i < lines.n; i++) {
        Words l = AT(lines, i);
        if (!l.n || strcmp(AT(l, 0), "z")) continue;
        size_t k = 1;
        while (k < l.n && strcmp(AT(l, k), "/")) k++;
        if (k == l.n) give_up("the head's cage has two lines to join that are one");
        Ids a = points(m, &rest, l, 1, k), b = points(m, &rest, l, k + 1, l.n);
        for (size_t p = 0, q = 0; p + 1 < a.n || q + 1 < b.n;) {
            float s = ((float)p + 1.f) / (float)(a.n > 2 ? a.n - 1 : 1), t = ((float)q + 1.f) / (float)(b.n > 2 ? b.n - 1 : 1), near = 0.6f / (float)(a.n > b.n ? a.n : b.n);
            if (p + 1 < a.n && q + 1 < b.n && fabsf(s - t) < near) { face(m, &w, (uint32_t[]){AT(a, p), AT(a, p + 1), AT(b, q + 1), AT(b, q)}, 4); p++; q++; }
            else if (q + 1 == b.n || (p + 1 < a.n && s < t)) { face(m, &w, (uint32_t[]){AT(a, p), AT(a, p + 1), AT(b, q)}, 3); p++; }
            else { face(m, &w, (uint32_t[]){AT(a, p), AT(b, q + 1), AT(b, q)}, 3); q++; }
        }
    }
    orient(m, &w);
    return w;
}
