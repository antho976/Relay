// Hard things for a game: few triangles that keep to within a hair of the whole make of a thing, which is baked into their pictures. A
// sheet of metal is drawn again by the rows and columns its shape needs, with a plain bead for its rolled edge; all else has the
// triangles taken away that nobody would miss.
#include <float.h>
#include "forge/lists.h"
#include "forge/sheet.h"

Why solid_fewer_turned(Mem *mem, const Mesh *m, float error, Mesh *out);
Why solid_fewer_of(Mem *mem, const Mesh *m, Flags which, float error, Mesh *out);

float light_off(float across, float down) { return withinf(sqrtf(mostf(across * down, 0.f)) * 0.007f, 0.0002f, 0.0009f); }

/// The points of a face, and a mesh's triangles, those of the faces that are asked for (`which` empty: all).
#define FACE(m_, f, v, n) size_t n = (m_)->from.p[(f) + 1] - (m_)->from.p[f]; const uint32_t *v = &AT((m_)->corners, (m_)->from.p[f])
static Tri3s tris_of(Mem *m, const Mesh *of, Flags which, bool is) {
    Tri3s out = {0};
    for (size_t f = 0; f < faces_of(of); f++) {
        if (which.n && (bool)AT(which, f) != is) continue;
        FACE(of, f, v, n);
        for (size_t k = 1; k + 1 < n; k++) PUSH(m, out, (Tri3){{AT(of->at, v[0]), AT(of->at, v[k]), AT(of->at, v[k + 1])}});
    }
    return out;
}
static const Ids *numbers(const Mesh *m, const char *name) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }
static Flags inner_of(Mem *m, const Mesh *of) { const Ids *w = numbers(of, "worn"); Flags none = {0}; return w ? MANY_OF(Flags, w->n, i, (uint8_t)(w->p[i] == 1)) : none; }

typedef struct { size_t corner; V3 way; } Dark;
LIST(Dark, Darks);
typedef struct { uint32_t v, id, next; int32_t w[3]; } Known;
LIST(Known, Knowns);
/// Each corner lit from the side its face looks to. Where an edge came down to a line, a face of the one side ends in a point that looked as
/// the other does: it takes the way of the faces round it that look as it does, in a point of its own if the ways are kept by points.
static Mesh lit(Mem *mem, Mesh m) {
    Layer *had = mesh_layer(&m, "normal");
    if (!had || had->data.kind != OF_V3 || had->by == BY_FACE) return m;
    uint32_t by = had->by; V3s way;
    { Mem *m = mem; way = AGAIN(had->data.v3); }
    size_t faces = faces_of(&m), points = m.at.n;
    V3s flat = {0}; Ids start = {0}, round = {0};
    SIZED(mem, flat, faces);
    SIZED(mem, start, points + 2); FILL(start, 0);
    SIZED(mem, round, m.corners.n);
    for (size_t f = 0; f < faces; f++) {
        FACE(&m, f, v, n); V3 s = {{0.f, 0.f, 0.f}};
        for (size_t k = 1; k + 1 < n; k++) s = add(s, cross(sub(m.at.p[v[k]], m.at.p[v[0]]), sub(m.at.p[v[k + 1]], m.at.p[v[0]])));
        flat.p[f] = s;
        for (size_t k = 0; k < n; k++) start.p[v[k] + 2]++;
    }
    for (size_t i = 2; i < start.n; i++) start.p[i] += start.p[i - 1];
    for (size_t f = 0; f < faces; f++) { FACE(&m, f, v, n); for (size_t k = 0; k < n; k++) round.p[start.p[v[k] + 1]++] = (uint32_t)f; }
    // Which corners look wrong, and where each should.
    Darks wrong = {0}; size_t c = 0;
    for (size_t f = 0; f < faces; f++) {
        FACE(&m, f, v, many); V3 n = flat.p[f];
        for (size_t k = 0; k < many; k++, c++) {
            V3 w = AT(way, by == BY_POINT ? v[k] : c);
            if (!(dot(w, n) < 0.1f * len(n) && len(n) > 1e-12f)) continue;
            V3 sum = {{0.f, 0.f, 0.f}};
            for (size_t i = start.p[v[k]]; i < start.p[v[k] + 1]; i++) { V3 o = flat.p[round.p[i]]; if (dot(o, n) > 0.6f * len(o) * len(n)) sum = add(sum, o); }
            PUSH(mem, wrong, (Dark){c, mul(sum, 1.f / mostf(len(sum), 1e-20f))});
        }
    }
    if (!wrong.n) return m;
    if (by == BY_CORNER) {
        for (size_t i = 0; i < wrong.n; i++) way.p[wrong.p[i].corner] = wrong.p[i].way;
        mesh_set(mem, &m, "normal", by, &(Data){.kind = OF_V3, .v3 = way});
        return m;
    }
    Ids from = {0}, first = {0}; Knowns known = {0};
    SIZED(mem, from, points);
    for (size_t i = 0; i < points; i++) from.p[i] = (uint32_t)i;
    // What was made already of each point, one after another from `first` on.
    SIZED(mem, first, points); FILL(first, UINT32_MAX);
    for (size_t i = 0; i < wrong.n; i++) {
        Dark w = wrong.p[i]; uint32_t v = m.corners.p[w.corner], at = first.p[v]; int32_t as[3];
        for (int k = 0; k < 3; k++) as[k] = intf(roundf(w.way.c[k] * 64.f));
        while (at != UINT32_MAX && memcmp(known.p[at].w, as, sizeof as)) at = known.p[at].next;
        if (at == UINT32_MAX) {
            at = (uint32_t)known.n;
            PUSH(mem, known, (Known){v, (uint32_t)from.n, first.p[v], {as[0], as[1], as[2]}});
            first.p[v] = at;
            PUSH(mem, from, v);
            PUSH(mem, way, w.way);
        }
        m.corners.p[w.corner] = known.p[at].id;
    }
    V3s at = {0};
    SIZED(mem, at, from.n);
    for (size_t i = 0; i < from.n; i++) at.p[i] = m.at.p[from.p[i]];
    m.at = at;
    for (size_t i = 0; i < m.layers.n; i++) if (m.layers.p[i].by == BY_POINT) m.layers.p[i].data = data_pick(mem, &m.layers.p[i].data, from);
    mesh_set(mem, &m, "normal", by, &(Data){.kind = OF_V3, .v3 = way});
    return m;
}

Mesh light_fewer(Mem *m, const Mesh *of, float off) {
    Mesh l;
    if (solid_fewer_turned(m, of, off, &l) || !faces_of(&l)) return mesh_copy(m, of);
    return lit(m, mesh_compact(m, &l));
}

/// The places of some faces, every few millimetres, from where `way` along each face's own an outer side is met within `far` that looks the
/// other way than the face does. An inner side looks inward: an outer side met that way, seen from behind, is under it.
static void past(Mem *m, Tri3s inner, const Bvh *outer, float way, float far, V3s *out) {
    for (size_t f = 0; f < inner.n; f++) {
        V3 a = inner.p[f].p[0], b = inner.p[f].p[1], c = inner.p[f].p[2], e = sub(b, a), g = sub(c, a), n = cross(e, g);
        if (len(n) < 1e-10f) continue;
        n = mul(n, 1.f / len(n));
        size_t k = few(spot(ceilf(mostf(mostf(len(e), len(g)), len(sub(c, b))) / 0.004f)), 2, 24);
        for (size_t i = 0; i <= k; i++) for (size_t j = 0; j <= k - i; j++) {
            if (i == k || j == k || k - i - j == k) continue;               // its corners are places it had
            V3 p = add(a, add(mul(e, (float)i / (float)k), mul(g, (float)j / (float)k))); Hit h;
            if (!bvh_ray(outer, p, mul(n, way), far, &h)) continue;
            Tri3 t = AT(outer->tris, h.tri); V3 o = cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0]));
            if (dot(o, n) < -0.5f * len(o)) PUSH(m, *out, p);
        }
    }
}

Mesh light_sheet(Mem *m, const Mesh *of, float off, float thick, const Mesh *next, unsigned threads) {
    Mesh o = light_fewer(m, of, off * 0.5f);
    if (!numbers(&o, "worn")) return o;
    Flags inner = inner_of(m, &o), held = {0};
    Bvh outer = bvh_new(m, tris_of(m, &o, inner, false), threads), below;
    if (next) below = bvh_new(m, tris_of(m, next, inner_of(m, next), false), threads);
    size_t faces = faces_of(&o), had = 0;
    SIZED(m, held, faces); FILL(held, 0);
    for (int round = 1; round <= 5; round++) {
        Mesh l; Flags which = MANY_OF(Flags, faces, f, (uint8_t)(inner.p[f] && !held.p[f]));
        if (solid_fewer_of(m, &o, which, off + thick * 0.6f, &l) || !numbers(&l, "worn")) return o;
        Tri3s inside = tris_of(m, &l, inner_of(m, &l), true); V3s out = {0};
        past(m, inside, &outer, 1.f, thick * 2.5f, &out);
        bool sound = !out.n;
        if (next) past(m, inside, &below, -1.f, thick, &out);
        if (!out.n) return lit(m, l);
        // Where it would come out it stays as fine as it was.
        float near = sq(thick * 6.f * (float)round); size_t now = 0;
        for (size_t f = 0; f < faces; f++) {
            if (!inner.p[f]) continue;
            FACE(&o, f, v, n); V3 s = {{0.f, 0.f, 0.f}};
            for (size_t k = 0; k < n; k++) s = add(s, o.at.p[v[k]]);
            V3 c = mul(s, 1.f / (float)n);
            for (size_t i = 0; i < out.n && !held.p[f]; i++) { V3 d = sub(out.p[i], c); held.p[f] = dot(d, d) < near; }
        }
        for (size_t f = 0; f < faces; f++) now += held.p[f];
        // The two were made so close there: no finer make of it helps.
        if (sound && (round == 5 || now == had)) return lit(m, l);
        had = now;
    }
    return o;
}

void light_lain(Mem *m, Mesh *lies, const LightOn *on, size_t n, unsigned threads) {
    if (!n) return;
    struct { Bvh *p; size_t n, cap; } all = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, all, bvh_new(m, tris_of(m, on[i].mesh, (Flags){0}, true), threads));
    Tri3s own = tris_of(m, lies, (Flags){0}, true);
    Ids part = MANY_OF(Ids, own.n, i, ({
        Tri3 t = own.p[i]; V3 c = mul(add(add(t.p[0], t.p[1]), t.p[2]), 1.f / 3.f); float best = 0.f; uint32_t is = 0;
        for (size_t k = 0; k < n; k++) { Near q; float d = bvh_nearest(&all.p[k], c, 1.f, &q) ? q.d : FLT_MAX; if (!k || d < best) { best = d; is = on[k].part; } }
        is;
    }));
    mesh_set(m, lies, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = part});
}

// ---- what is in the pictures of what it lies on
#define HIGH 0.0022f                                                        // how high such a thing may stand
#define WORTH 1e-5f                                                         // and how much each of its light make's triangles would cover
/// Each part's pieces, told by the places they have: a light make has no place the whole one has not.
typedef struct { bool may; float area; size_t light; V3s pts; } Bit;
LIST(Bit, Bits);
typedef struct { uint32_t c[3]; } Key;
static Key key_of(V3 p) { Key k; for (int i = 0; i < 3; i++) { float x = p.c[i] + 0.f; memcpy(&k.c[i], &x, 4); } return k; }
/// Places by their bits, each with the number it was given.
typedef struct { Ids slot; struct { Key *p; size_t n, cap; } keys; } Places;
static uint32_t *seek(Places *o, Key k) {
    size_t mask = o->slot.n - 1; uint64_t h = 0xcbf29ce484222325u;
    for (int i = 0; i < 3; i++) h = (h ^ k.c[i]) * 0x9e3779b97f4a7c15u;
    size_t at = (size_t)(h >> 20) & mask;
    while (o->slot.p[at] != UINT32_MAX && memcmp(&o->keys.p[o->slot.p[at]], &k, sizeof k)) at = (at + 1) & mask;
    return &o->slot.p[at];
}
static uint32_t root(Ids up, uint32_t a) { while (AT(up, a) != a) { up.p[a] = up.p[up.p[a]]; a = up.p[a]; } return a; }
typedef struct { Bits *all; Ids up, named; bool may; Mem *m; } Naming;
static uint32_t bit_of(Naming *o, uint32_t a) {
    uint32_t r = root(o->up, a);
    if (o->named.p[r] == UINT32_MAX) { o->named.p[r] = (uint32_t)o->all->n; PUSH(o->m, *o->all, (Bit){.may = o->may}); }
    return o->named.p[r];
}
typedef struct { const Bits *all; const Bvh *rest; Flags small, gone; } Lying;
static void lying(void *of, size_t from, size_t to) {
    Lying *o = of;
    for (size_t i = from; i < to; i++) {
        const Bit *b = &AT(*o->all, i); bool yes = AT(o->small, i); Near n;
        for (size_t k = 0; k < b->pts.n && yes; k++) yes = bvh_nearest(o->rest, b->pts.p[k], HIGH, &n);
        AT(o->gone, i) = yes;
    }
}
LightGones light_laid(Mem *m, const Mesh *const *whole, const Mesh *const *light, const bool *may, const bool *shown, size_t n, unsigned threads) {
    Bits all = {0}; struct { Ids (*p)[2]; size_t n, cap; } of = {0};
    SIZED(m, of, n);
    for (size_t part = 0; part < n; part++) {
        const Mesh *w = whole[part], *l = light[part]; Places at = {0}; Ids mine = {0}, theirs = {0}, own = {0}; size_t room = 16;
        while (room < w->at.n * 2) room *= 2;
        SIZED(m, at.slot, room); FILL(at.slot, UINT32_MAX);
        for (size_t i = 0; i < w->at.n; i++) { Key k = key_of(w->at.p[i]); uint32_t *s = seek(&at, k); if (*s == UINT32_MAX) { *s = (uint32_t)at.keys.n; PUSH(m, at.keys, k); } PUSH(m, own, *s); }
        Naming o = {.all = &all, .may = may[part], .m = m};
        SIZED(m, o.up, at.keys.n);
        for (size_t i = 0; i < o.up.n; i++) o.up.p[i] = (uint32_t)i;
        SIZED(m, o.named, at.keys.n); FILL(o.named, UINT32_MAX);
        for (size_t f = 0; f < faces_of(w); f++) {
            FACE(w, f, v, c);
            for (size_t k = 1; k < c; k++) { uint32_t a = root(o.up, own.p[v[0]]), b = root(o.up, own.p[v[k]]); if (a < b) o.up.p[b] = a; else if (b < a) o.up.p[a] = b; }
        }
        size_t first = all.n;
        for (size_t f = 0; f < faces_of(w); f++) {
            FACE(w, f, v, c); uint32_t i = bit_of(&o, own.p[v[0]]);
            for (size_t k = 1; k + 1 < c; k++) { V3 a = w->at.p[v[0]]; all.p[i].area += len(cross(sub(w->at.p[v[k]], a), sub(w->at.p[v[k + 1]], a))) / 2.f; }
            PUSH(m, mine, i);
        }
        for (size_t f = 0; f < faces_of(l); f++) { uint32_t s = *seek(&at, key_of(AT(l->at, l->corners.p[l->from.p[f]]))), i = s == UINT32_MAX ? (uint32_t)first : bit_of(&o, s); AT(all, i).light++; PUSH(m, theirs, i); }
        for (size_t i = 0; i < w->at.n; i++) { uint32_t b = bit_of(&o, own.p[i]); PUSH(m, all.p[b].pts, w->at.p[i]); }
        of.p[part][0] = mine;
        of.p[part][1] = theirs;
    }
    Lying o = {.all = &all};
    o.small = MANY_OF(Flags, all.n, i, (uint8_t)(all.p[i].may && all.p[i].light > 0 && all.p[i].area < WORTH * (float)all.p[i].light));
    // What the rest is, and whether all of a small thing lies close on that.
    Tri3s tris = {0};
    for (size_t part = 0; part < n; part++) if (!shown || shown[part]) { Ids mine = of.p[part][0]; Flags small = MANY_OF(Flags, mine.n, f, o.small.p[mine.p[f]]); APPEND(tris, tris_of(m, whole[part], small, false)); }
    Bvh rest = bvh_new(m, tris, threads);
    o.rest = &rest;
    SIZED(m, o.gone, all.n);
    share(all.n, 1, threads, lying, &o);
    return MANY_OF(LightGones, n, part, ((LightGone){MANY_OF(Flags, of.p[part][0].n, f, o.gone.p[of.p[part][0].p[f]]), MANY_OF(Flags, of.p[part][1].n, f, o.gone.p[of.p[part][1].p[f]])}));
}

// ---- a sheet by the rows and columns it needs
/// How far a point is from a line between two.
static float from_line(V3 p, V3 a, V3 b) {
    V3 d = sub(b, a), e = sub(p, a); float t = withinf(dot(d, e) / mostf(dot(d, d), 1e-20f), 0.f, 1.f);
    return len(sub(p, add(a, mul(d, t))));
}
/// The grid as lines of points: point `k` along of line `i`.
typedef struct { const V3 *at; size_t w; bool rows; Whichs columns; size_t mid; } Lines;
static V3 line_at(const Lines *l, size_t i, size_t k) { return l->rows ? l->at[i * l->w + l->columns.p[k]] : l->at[k * l->w + i]; }
static bool stays(const Lines *l, size_t i) { return !l->rows && i == l->mid; }
/// Which of `n` lines of points are needed: between two that stay, every other lies within `off` of straight.
static Whichs needed(Mem *m, size_t n, size_t many, float off, const Lines *l) {
    Whichs out = {0}; size_t a = 0;
    PUSH(m, out, 0);
    while (a + 1 < n) {
        size_t b = a + 1;
        while (b + 1 < n && !stays(l, b)) {
            bool all = true;
            for (size_t k = 0; k < many && all; k++) for (size_t i = a + 1; i <= b && all; i++) all = from_line(line_at(l, i, k), line_at(l, a, k), line_at(l, b + 1, k)) <= off;
            if (!all) break;
            b++;
        }
        PUSH(m, out, b);
        a = b;
    }
    return out;
}
static bool near_lines(const Lines *l, size_t many, float off, size_t a, size_t b) { for (size_t k = 0; k < many; k++) if (!(len(sub(line_at(l, a, k), line_at(l, b, k))) < off)) return false; return true; }
/// Two that lie nearer than what was given away between them could change places: a strip that looks the other way.
static Whichs apart(Mem *m, Whichs of, size_t many, float off, const Lines *l) {
    Whichs out = {0}; size_t end = of.n - 1;
    PUSH(m, out, of.p[0]);
    for (size_t i = 1; i < of.n; i++) {
        size_t b = of.p[i];
        while (i == end && out.n > 1 && near_lines(l, many, off, b, LAST(out)) && !stays(l, LAST(out))) out.n--;
        if (i == end || stays(l, b) || !near_lines(l, many, off, b, LAST(out))) PUSH(m, out, b);
    }
    return out;
}
typedef struct { const Sheet *s; SheetForm form; V3s at; } Grid;
static void grid_some(void *of, size_t from, size_t to) {
    Grid *g = of; size_t w = g->s->across.n;
    for (size_t k = from; k < to; k++) { V3 p = g->form.at(g->form.of, g->s->across.p[k % w], g->s->down.p[k / w]).at; AT(g->at, k) = p; }
}
Sheet light_of(Mem *m, const Sheet *s, SheetForm surface, float off, unsigned threads) {
    size_t w = s->across.n, h = s->down.n, mid = 0;
    Grid g = {.s = s, .form = surface};
    SIZED(m, g.at, w * h);
    share(w * h, 256, threads, grid_some, &g);
    // Its middle stays: what is laid out goes from there to both sides.
    for (size_t i = 1; i < w; i++) if (rank(fabsf(s->across.p[i])) < rank(fabsf(s->across.p[mid]))) mid = i;
    Lines l = {.at = g.at.p, .w = w, .mid = mid};
    Whichs columns = needed(m, w, h, off * 0.5f, &l);
    l.rows = true; l.columns = columns;
    Whichs rows = needed(m, h, columns.n, off * 0.5f, &l);
    l.rows = false;
    columns = apart(m, columns, h, off, &l);
    l.rows = true; l.columns = columns;
    rows = apart(m, rows, columns.n, off, &l);
    Sheet o = *s;
    // How the whole one looks at each point that is left.
    o.ways = LINE(rows.n * columns.n, q, ({
        size_t j = rows.p[q / columns.n], i = columns.p[q % columns.n];
        V3 a = g.at.p[j * w + least_of(i + 1, w - 1)], b = g.at.p[j * w + most_of(i, 1) - 1], c = g.at.p[least_of(j + 1, h - 1) * w + i], d = g.at.p[(most_of(j, 1) - 1) * w + i], n = cross(sub(c, d), sub(a, b));
        len(n) < 1e-12f ? v3(0.f, 0.f, 0.f) : mul(n, (s->turn ? -1.f : 1.f) / len(n));
    }));
    o.surface = surface;
    o.across = EACH_OF(Floats, i, columns, s->across.p[i]);
    o.down = EACH_OF(Floats, j, rows, s->down.p[j]);
    o.holes = EACH_OF(SheetHoles, l_, s->holes, l_.n > 9 ? LINE2((l_.n + 1) / 2, i, l_.p[i * 2]) : l_);
    o.rivets = (SheetRivets){0};
    for (size_t i = 0; i < s->rivets.n; i++) if (s->rivets.p[i].r >= LIGHT_STUD) PUSH(m, o.rivets, s->rivets.p[i]);
    o.plain = o.shown = true;
    return o;
}
