// src/rig/graft/soup.rs in C: a body's skin taken apart to be cut and sewn: points that know what they hang on, made finer where something
// is to be put, cut along a line, and put back into the figure they came from.
#include "graft/work.h"
#include "base/sort.h"

const char *const graft_MARKS[4] = {"mark:grown", "mark:round", "mark:crust", "mark:plate"};
const char *const graft_FACE[6] = {"mark:face.x", "mark:face.y", "mark:face.z", "mark:face.lip", "mark:face.lid", "mark:face.ear"};
const float graft_OFF[6] = {0.f, 0.f, -20.f, 3.f, 3.f, 0.f};

// ---- a table from a few numbers to one
typedef struct { uint32_t c[4]; } Key;
typedef struct { Key key; uint32_t is; } Held;      // is: UINT32_MAX in an empty place
LIST(Held, Helds);
typedef struct { Helds at; size_t n; } Table;

static Table table_new(Mem *m, size_t many) {
    Table t = {0};
    size_t size = 64;
    while (size < many * 2) size *= 2;
    SIZED(m, t.at, size);
    for (size_t i = 0; i < size; i++) t.at.p[i].is = UINT32_MAX;
    return t;
}
static Held *table_spot(Table *t, Key k) {
    uint64_t h = 0x9e3779b97f4a7c15u;
    for (int i = 0; i < 4; i++) { h = (h ^ k.c[i]) * 0xff51afd7ed558ccdu; h ^= h >> 32; }
    for (size_t i = h & (t->at.n - 1);; i = (i + 1) & (t->at.n - 1)) {
        Held *at = &AT(t->at, i);
        if (at->is == UINT32_MAX || !memcmp(&at->key, &k, sizeof k)) return at;
    }
}
static uint32_t table_get(Table *t, Key k) { return table_spot(t, k)->is; }
static void table_put(Mem *m, Table *t, Key k, uint32_t is) {
    if ((t->n + 1) * 2 > t->at.n) {
        Table more = table_new(m, t->at.n);
        for (size_t i = 0; i < t->at.n; i++) if (t->at.p[i].is != UINT32_MAX) *table_spot(&more, t->at.p[i].key) = t->at.p[i];
        more.n = t->n;
        *t = more;
    }
    Held *at = table_spot(t, k);
    if (at->is == UINT32_MAX) t->n++;
    *at = (Held){k, is};
}
static Key edge(uint32_t a, uint32_t b) { return (Key){{a < b ? a : b, a < b ? b : a, 0, 0}}; }
static uint64_t edge_key(uint32_t a, uint32_t b) { return (uint64_t)a << 32 | b; }

// ---- points
/// Room for what points share, taken from large pieces.
static void *room(Soup *s, size_t bytes) {
    enum { PIECE = 1 << 16 };
    bytes = (bytes + 7) & ~(size_t)7;
    if (bytes > s->left) {
        size_t cap = 0, want = bytes > PIECE ? bytes : PIECE;
        s->room = mem_grow(s->m, NULL, &cap, want, 1);
        s->left = want;
    }
    void *p = s->room;
    s->room += bytes;
    s->left -= bytes;
    return p;
}

HangsOn soup_hang(Soup *s, HangsOn a, HangsOn b, float t) {
    if (!(a.n + b.n)) return (HangsOn){0};
    Share *to = room(s, (a.n + b.n) * sizeof *to);
    size_t n = 0;
    for (size_t i = 0; i < a.n; i++) to[n++] = (Share){a.p[i].bone, a.p[i].by * (1.f - t)};
    for (size_t i = 0; i < b.n; i++) {
        size_t k = 0;
        while (k < n && to[k].bone != b.p[i].bone) k++;
        float by = b.p[i].by * t;
        if (k < n) to[k].by += by; else to[n++] = (Share){b.p[i].bone, by};
    }
    return (HangsOn){to, n};
}
static Moved moved(Soup *s, Moved a, Moved b, float t) {
    if (!(a.n + b.n)) return (Moved){0};
    Shift *to = room(s, (a.n + b.n) * sizeof *to);
    size_t n = 0;
    for (size_t i = 0; i < a.n; i++) to[n++] = (Shift){a.p[i].shape, mul(a.p[i].by, 1.f - t)};
    for (size_t i = 0; i < b.n; i++) {
        size_t k = 0;
        while (k < n && to[k].shape != b.p[i].shape) k++;
        V3 by = mul(b.p[i].by, t);
        if (k < n) to[k].by = add(to[k].by, by); else to[n++] = (Shift){b.p[i].shape, by};
    }
    return (Moved){to, n};
}

Point soup_between(Soup *s, const Point *a, const Point *b, float t) {
    // On the curve that both their ways out stand on, not on the straight between them.
    V3 d = sub(b->at, a->at);
    float bend = (1.f - t) * t * 0.5f;
    Point o = {.at = add(lerp(a->at, b->at, t), add(mul(a->up, -bend * dot(d, a->up)), mul(b->up, bend * dot(d, b->up)))), .up = unit(lerp(a->up, b->up, t))};
    o.moves = moved(s, a->moves, b->moves, t);
    o.hang = soup_hang(s, a->hang, b->hang, t);
    for (int k = 0; k < 2; k++) {
        o.mark[k] = mixed(a->mark[k], b->mark[k], t);
        o.crust[k] = mixed(a->crust[k], b->crust[k], t);
    }
    o.on_face = a->on_face || b->on_face;
    if (o.on_face) for (int k = 0; k < 6; k++) o.face[k] = !b->on_face ? a->face[k] : !a->on_face ? b->face[k] : mixed(a->face[k], b->face[k], t);
    return o;
}

/// Between corners `a` and `b` of a triangle, at point `v`.
static Corner corner(const Bit *t, int a, int b, float by, uint32_t v) {
    const Corner *p = &t->c[a], *q = &t->c[b];
    Corner o = {.v = v, .uv = {{mixed(p->uv.c[0], q->uv.c[0], by), mixed(p->uv.c[1], q->uv.c[1], by)}}};
    for (int k = 0; k < 4; k++) o.color.c[k] = (uint8_t)withinf(roundf(mixed((float)p->color.c[k], (float)q->color.c[k], by)), 0.f, 255.f);
    return o;
}

// ---- out of a figure
/// The figure with only the faces `keep` says and the points they use (Figure::with_faces).
static void keep_faces(Mem *m, Figure *f, Flags keep) {
    const Mesh *old = &f->mesh;
    Mesh less = mesh_keep(m, old, keep);
    Ids to = {0};
    SIZED(m, to, old->at.n);
    FILL(to, UINT32_MAX);
    Hangs skin = {0};
    SIZED(m, skin, less.at.n);
    FILL(skin, rig_whole(0));
    size_t at = 0;
    for (size_t t = 0; t < keep.n; t++) {
        if (!AT(keep, t)) continue;
        for (uint32_t c = AT(old->from, t); c < AT(old->from, t + 1); c++, at++) {
            uint32_t was = AT(old->corners, c), now = AT(less.corners, at);
            AT(to, was) = now;
            AT(skin, now) = AT(f->skin, was);
        }
    }
    Morphs morphs = {0};
    for (size_t k = 0; k < f->morphs.n; k++) {
        Morph s = AT(f->morphs, k);
        MoveList left = {0};
        for (size_t i = 0; i < s.moves.n; i++) {
            Move v = AT(s.moves, i);
            if (AT(to, v.v) != UINT32_MAX) PUSH(m, left, (Move){AT(to, v.v), v.by});
        }
        s.moves = left;
        PUSH(m, morphs, s);
    }
    f->mesh = less;
    f->skin = skin;
    f->morphs = morphs;
    f->loose = 0;
}

static const Data *layer(const Mesh *m, const char *name, uint32_t kind) {
    const Layer *l = mesh_layer(m, name);
    return l && l->data.kind == kind ? &l->data : NULL;
}

static uint32_t top_of(Ids up, uint32_t i) {
    while (AT(up, i) != i) i = AT(up, i) = AT(up, AT(up, i));
    return i;
}
void soup_shorn(Soup *s, Figure *f, InsideAsk inside) {
    Mem *m = s->m;
    const Mesh *g = &f->mesh;
    const Data *mat = layer(g, "mat", OF_U32);
    const size_t many = faces_of(g);
    if (!mat || mat->u32.n != many) return;
    // Points in one place are one: a lock's sides need not share theirs.
    Table there = table_new(m, 256);
    Ids up = {0}, all = {0}, in = {0};
    SIZED(m, up, g->at.n); SIZED(m, all, g->at.n); SIZED(m, in, g->at.n);
    FILL(all, 0); FILL(in, 0);
    for (size_t i = 0; i < up.n; i++) AT(up, i) = (uint32_t)i;
    Flags keep = {0};
    SIZED(m, keep, many);
    FILL(keep, 1);
    bool any = false;
    for (size_t t = 0; t < many; t++) {
        const uint32_t is = AT(mat->u32, t);
        if (is >= f->mats.n || strcmp(AT(f->mats, is), "Fur")) continue;
        AT(keep, t) = 0;
        any = true;
        for (uint32_t c = AT(g->from, t); c < AT(g->from, t + 1); c++) {
            const uint32_t v = AT(g->corners, c), first = AT(g->corners, AT(g->from, t));
            Key key = {0};
            memcpy(key.c, &AT(g->at, v), sizeof(V3));
            uint32_t one = table_get(&there, key);
            if (one == UINT32_MAX) table_put(m, &there, key, one = v);
            AT(up, top_of(up, v)) = top_of(up, one);
            AT(up, top_of(up, v)) = top_of(up, first);
        }
    }
    if (!any) return;
    for (size_t t = 0; t < many; t++) if (!AT(keep, t)) for (uint32_t c = AT(g->from, t); c < AT(g->from, t + 1); c++) {
        const uint32_t v = AT(g->corners, c), top = top_of(up, v);
        const Point p = {.at = AT(g->at, v)};
        AT(all, top)++;
        AT(in, top) += inside.in(inside.of, &p) > 0.f;
    }
    any = false;
    for (size_t t = 0; t < many; t++) if (!AT(keep, t)) {
        const uint32_t top = top_of(up, AT(g->corners, AT(g->from, t)));
        AT(keep, t) = AT(in, top) * 4 <= AT(all, top);
        any |= !AT(keep, t);
    }
    if (any) keep_faces(m, f, keep);
}

Soup soup_of(Mem *m, Figure *f, Flags is, unsigned threads) {
    const Mesh *g = &f->mesh;
    if (g->corners.n != faces_of(g) * 3 || is.n != faces_of(g)) give_up("a graft on a figure that is not of triangles");
    const Data *mat = layer(g, "mat", OF_U32), *part = layer(g, "part", OF_U32), *uv = layer(g, "uv", OF_V2), *color = layer(g, "color", OF_RGBA8), *normal = layer(g, "normal", OF_V3);
    const Data *marks[4], *face[6];
    for (size_t k = 0; k < 4; k++) {
        const Layer *l = mesh_layer(g, graft_MARKS[k]);
        marks[k] = l && l->data.kind == OF_F32 && l->by == BY_POINT ? &l->data : NULL;
    }
    bool faced = true;
    for (size_t k = 0; k < 6; k++) {
        face[k] = layer(g, graft_FACE[k], OF_F32);
        faced = faced && face[k];
    }
    Soup s = {.m = m, .threads = threads};
    // The shapes' moves by point: how many each has, then each in its place.
    Ids from = {0};
    SIZED(m, from, g->at.n + 1);
    FILL(from, 0);
    for (size_t k = 0; k < f->morphs.n; k++) for (size_t i = 0; i < AT(f->morphs, k).moves.n; i++) AT(from, AT(AT(f->morphs, k).moves, i).v + 1)++;
    for (size_t i = 0; i < g->at.n; i++) AT(from, i + 1) += AT(from, i);
    LIST(Shift, Shifts);
    Shifts all = {0};
    SIZED(m, all, AT(from, g->at.n));
    Ids next = {0};
    SIZED(m, next, g->at.n);
    copy(next.p, from.p, g->at.n * sizeof *next.p);
    for (size_t k = 0; k < f->morphs.n; k++) for (size_t i = 0; i < AT(f->morphs, k).moves.n; i++) {
        Move v = AT(AT(f->morphs, k).moves, i);
        AT(all, AT(next, v.v)++) = (Shift){(uint16_t)k, v.by};
    }
    // Points in one place that hang alike are one, as a file may have them apart along a seam.
    Table there = table_new(m, g->at.n);
    Ids to = {0};
    SIZED(m, to, g->at.n);
    FILL(to, UINT32_MAX);
    for (size_t i = 0; i < is.n; i++) {
        if (!AT(is, i)) continue;
        uint32_t v[3];
        for (size_t k = 0; k < 3; k++) {
            uint32_t w = AT(g->corners, i * 3 + k);
            if (AT(to, w) == UINT32_MAX) {
                const Hang *h = &AT(f->skin, w);
                Key key;
                memcpy(key.c, &AT(g->at, w), sizeof(V3));
                key.c[3] = h->c[0].bone;
                uint32_t one = table_get(&there, key);
                if (one == UINT32_MAX) {
                    Point p = {.at = AT(g->at, w), .on_face = faced};
                    size_t n = 0;
                    Share *on = room(&s, sizeof *h);
                    for (size_t j = 0; j < HANGS; j++) if (h->c[j].by > 0.f) on[n++] = h->c[j];
                    p.hang = (HangsOn){on, n};
                    p.moves = (Moved){all.p + AT(from, w), AT(from, w + 1) - AT(from, w)};
                    for (size_t j = 0; j < 2; j++) {
                        p.mark[j] = marks[j] ? AT(marks[j]->f32, w) : 0.f;
                        p.crust[j] = marks[j + 2] ? AT(marks[j + 2]->f32, w) : 0.f;
                    }
                    if (faced) for (size_t j = 0; j < 6; j++) p.face[j] = AT(face[j]->f32, w);
                    one = (uint32_t)s.p.n;
                    PUSH(m, s.p, p);
                    table_put(m, &there, key, one);
                }
                AT(to, w) = one;
            }
            v[k] = AT(to, w);
        }
        if (v[0] == v[1] || v[1] == v[2] || v[0] == v[2]) continue;
        Bit t = {.mat = mat && i < mat->u32.n ? AT(mat->u32, i) : 0, .part = part && i < part->u32.n ? AT(part->u32, i) : 0};
        for (size_t k = 0; k < 3; k++) {
            if (normal) { Point *p = &AT(s.p, v[k]); p->up = add(p->up, AT(normal->v3, i * 3 + k)); }
            t.c[k] = (Corner){v[k], uv ? AT(uv->v2, i * 3 + k) : (V2){{0.f, 0.f}}, color ? AT(color->rgba, i * 3 + k) : (Rgba){{255, 255, 255, 255}}};
        }
        PUSH(m, s.t, t);
    }
    for (size_t i = 0; i < s.p.n; i++) s.p.p[i].up = unit(s.p.p[i].up);
    SIZED(m, s.touched, s.p.n);
    FILL(s.touched, 0);
    Flags left = {0};
    SIZED(m, left, is.n);
    for (size_t i = 0; i < is.n; i++) AT(left, i) = !AT(is, i);
    keep_faces(m, f, left);
    return s;
}

uint32_t soup_push(Soup *s, Point p) {
    PUSH(s->m, s->p, p);
    PUSH(s->m, s->touched, 1);
    return (uint32_t)(s->p.n - 1);
}

// ---- finer, rounder, cut
void soup_finer(Soup *s, SizeAsk size) {
    Mem *m = s->m;
    for (int round = 0; round < 7; round++) {
        Table cut = table_new(m, 1024);
        for (size_t i = 0; i < s->t.n; i++) {
            Bit t = AT(s->t, i);
            for (size_t k = 0; k < 3; k++) {
                Key e = edge(t.c[k].v, t.c[(k + 1) % 3].v);
                const Point *a = &AT(s->p, e.c[0]), *b = &AT(s->p, e.c[1]);
                if (!(len(sub(a->at, b->at)) > 1.35f * size.at(size.of, mul(add(a->at, b->at), 0.5f)))) continue;
                if (table_get(&cut, e) != UINT32_MAX) continue;
                Point p = soup_between(s, a, b, 0.5f);
                table_put(m, &cut, e, soup_push(s, p));
            }
        }
        if (!cut.n) break;
        Bits out = {0};
        SIZED(m, out, s->t.n + cut.n * 2);
        out.n = 0;
        for (size_t i = 0; i < s->t.n; i++) {
            const Bit *t = &AT(s->t, i);
            uint32_t mid[3];
            int many = 0;
            for (int k = 0; k < 3; k++) {
                mid[k] = table_get(&cut, edge(t->c[k].v, t->c[(k + 1) % 3].v));
                many += mid[k] != UINT32_MAX;
            }
            if (!many) { PUSH(m, out, *t); continue; }
#define OWN(k) t->c[k]
#define HALF(k) corner(t, k, ((k) + 1) % 3, 0.5f, mid[k] == UINT32_MAX ? 0 : mid[k])
#define BIT(a, b, c_) PUSH(m, out, (Bit){{a, b, c_}, t->mat, t->part})
            if (many == 1) {
                int k = mid[0] != UINT32_MAX ? 0 : mid[1] != UINT32_MAX ? 1 : 2;
                BIT(OWN(k), HALF(k), OWN((k + 2) % 3));
                BIT(HALF(k), OWN((k + 1) % 3), OWN((k + 2) % 3));
            } else if (many == 2) {
                // The corner between the two cut edges, then what is left by its shorter way across.
                int a = mid[0] == UINT32_MAX ? 0 : mid[1] == UINT32_MAX ? 1 : 2, b = (a + 1) % 3, c = (a + 2) % 3;
                BIT(HALF(b), OWN(c), HALF(c));
                float ab = len(sub(AT(s->p, t->c[a].v).at, AT(s->p, mid[b]).at)), bc = len(sub(AT(s->p, t->c[b].v).at, AT(s->p, mid[c]).at));
                if (ab < bc) { BIT(OWN(a), OWN(b), HALF(b)); BIT(OWN(a), HALF(b), HALF(c)); }
                else { BIT(OWN(a), OWN(b), HALF(c)); BIT(OWN(b), HALF(b), HALF(c)); }
            } else {
                BIT(HALF(0), HALF(1), HALF(2));
                for (int k = 0; k < 3; k++) BIT(OWN(k), HALF(k), HALF((k + 2) % 3));
            }
#undef OWN
#undef HALF
#undef BIT
        }
        s->t = out;
    }
}

static V3 facing(V3 p, V3 q, V3 r) { return cross(sub(q, p), sub(r, p)); }
static int beside(const Bit *t, uint32_t a, uint32_t b) {
    for (int k = 0; k < 3; k++) if (t->c[k].v != a && t->c[k].v != b) return k;
    return -1;
}

void soup_flip(Soup *s, NearAt near) {
    Mem *m = s->m;
    Keyeds edges = {0}, spare = {0};
    Flags done = {0};
#define PLACE(v) AT(s->p, v).at
    for (int round = 0; round < 3; round++) {
        edges.n = 0;
        for (size_t i = 0; i < s->t.n; i++) {
            const Bit *t = &AT(s->t, i);
            if (!near.is(near.of, PLACE(t->c[0].v))) continue;
            for (size_t k = 0; k < 3; k++) {
                Key e = edge(t->c[k].v, t->c[(k + 1) % 3].v);
                PUSH(m, edges, (Keyed){edge_key(e.c[0], e.c[1]), (uint32_t)i});
            }
        }
        sort_keyed(m, &edges, &spare, s->threads);
        SIZED(m, done, s->t.n);
        FILL(done, 0);
        bool any = false;
        for (size_t from = 0, to; from < edges.n; from = to) {
            uint64_t key = AT(edges, from).key;
            for (to = from + 1; to < edges.n && AT(edges, to).key == key;) to++;
            if (to - from != 2) continue;
            uint32_t a = (uint32_t)(key >> 32), b = (uint32_t)key, i = AT(edges, from).v, j = AT(edges, from + 1).v;
            Bit ti = AT(s->t, i), tj = AT(s->t, j);
            if (AT(done, i) || AT(done, j) || ti.mat != tj.mat || ti.part != tj.part) continue;
            int ci = beside(&ti, a, b), cj = beside(&tj, a, b);
            if (ci < 0 || cj < 0) continue;
            Corner c = ti.c[ci], d = tj.c[cj];
            if (c.v == d.v || len(sub(PLACE(c.v), PLACE(d.v))) > 0.92f * len(sub(PLACE(a), PLACE(b)))) continue;
            // Corners in turn: c, then the edge's own two as this one has them, and d opposite.
            Corner x = ti.c[(ci + 1) % 3], y = ti.c[(ci + 2) % 3];
            V3 n1 = facing(PLACE(c.v), PLACE(x.v), PLACE(d.v)), n2 = facing(PLACE(c.v), PLACE(d.v), PLACE(y.v));
            V3 was = add(facing(PLACE(ti.c[0].v), PLACE(ti.c[1].v), PLACE(ti.c[2].v)), facing(PLACE(tj.c[0].v), PLACE(tj.c[1].v), PLACE(tj.c[2].v)));
            if (dot(n1, was) <= 0.f || dot(n2, was) <= 0.f || dot(unit(n1), unit(n2)) < 0.7f) continue;
            AT(s->t, i) = (Bit){{c, x, d}, ti.mat, ti.part};
            AT(s->t, j) = (Bit){{c, d, y}, ti.mat, ti.part};
            AT(done, i) = 1;
            AT(done, j) = 1;
            any = true;
        }
        if (!any) break;
    }
}

IdsList soup_carve(Soup *s, InsideAsk inside) {
    Mem *m = s->m;
    Floats g = {0}, shorts = {0};
    SIZED(m, g, s->p.n);
    SIZED(m, shorts, s->p.n);
    FILL(shorts, FLT_MAX);
    for (size_t i = 0; i < g.n; i++) AT(g, i) = inside.in(inside.of, &AT(s->p, i));
    // A point as good as on the line is put on it, or there would be slivers.
    for (size_t i = 0; i < s->t.n; i++) for (size_t k = 0; k < 3; k++) {
        uint32_t a = AT(s->t, i).c[k].v, b = AT(s->t, i).c[(k + 1) % 3].v;
        float l = fabsf(AT(g, a) - AT(g, b));
        if (AT(g, a) * AT(g, b) < 0.f) {
            AT(shorts, a) = leastf(AT(shorts, a), l);
            AT(shorts, b) = leastf(AT(shorts, b), l);
        }
    }
    for (size_t i = 0; i < g.n; i++) if (AT(shorts, i) < FLT_MAX && fabsf(AT(g, i)) < 0.22f * AT(shorts, i)) AT(g, i) = 0.f;
    Table cut = table_new(m, 256);
    Bits out = {0};
    for (size_t i = 0; i < s->t.n; i++) {
        const Bit *t = &AT(s->t, i);
        float at[3];
        for (size_t k = 0; k < 3; k++) at[k] = AT(g, t->c[k].v);
        if (at[0] <= 0.f && at[1] <= 0.f && at[2] <= 0.f) { PUSH(m, out, *t); continue; }
        if (at[0] >= 0.f && at[1] >= 0.f && at[2] >= 0.f) continue;
        // Its corners outside and the crossings, in turn: three or four, or more where a corner is no number.
        Corner left[6];
        size_t n = 0;
        for (int a = 0; a < 3; a++) {
            int b = (a + 1) % 3;
            if (at[a] <= 0.f) left[n++] = t->c[a];
            if (!(at[a] * at[b] < 0.f)) continue;
            Key e = edge(t->c[a].v, t->c[b].v);
            uint32_t v = table_get(&cut, e);
            if (v == UINT32_MAX) {
                float ga = AT(g, e.c[0]), gb = AT(g, e.c[1]);
                Point p = soup_between(s, &AT(s->p, e.c[0]), &AT(s->p, e.c[1]), ga / (ga - gb));
                v = soup_push(s, p);
                PUSH(m, g, 0.f);
                table_put(m, &cut, e, v);
            }
            left[n++] = corner(t, a, b, at[a] / (at[a] - at[b]), v);
        }
        for (size_t k = 1; k + 1 < n; k++) PUSH(m, out, (Bit){{left[0], left[k], left[k + 1]}, t->mat, t->part});
    }
    s->t = out;
    // The edges only one face has, between points on the line: each way it is gone along counts one, the other way takes one off.
    Keyeds once = {0}, spare = {0};
    for (size_t i = 0; i < s->t.n; i++) for (size_t k = 0; k < 3; k++) {
        uint32_t a = AT(s->t, i).c[k].v, b = AT(s->t, i).c[(k + 1) % 3].v;
        if (AT(g, a) != 0.f || AT(g, b) != 0.f) continue;
        PUSH(m, once, (Keyed){edge_key(a, b), 1});
        PUSH(m, once, (Keyed){edge_key(b, a), 0});
    }
    sort_keyed(m, &once, &spare, s->threads);
    Edges next = {0};                   // from, to; in order, each `from` once with the last `to` it has
    for (size_t from = 0, to; from < once.n; from = to) {
        uint64_t key = AT(once, from).key;
        int64_t n = 0;
        for (to = from; to < once.n && AT(once, to).key == key; to++) n += AT(once, to).v ? 1 : -1;
        if (n <= 0) continue;
        Edge e = {{(uint32_t)(key >> 32), (uint32_t)key}};
        if (next.n && AT(next, next.n - 1).v[0] == e.v[0]) AT(next, next.n - 1) = e; else PUSH(m, next, e);
    }
    Flags gone = {0};
    SIZED(m, gone, next.n);
    FILL(gone, 0);
    IdsList loops = {0};
    for (size_t first = 0; first < next.n; first++) {
        if (AT(gone, first)) continue;
        uint32_t from = AT(next, first).v[0], at = from;
        Ids l = {0};
        PUSH(m, l, from);
        for (;;) {
            size_t lo = 0, hi = next.n;
            while (lo < hi) { size_t mid = (lo + hi) / 2; if (AT(next, mid).v[0] < at) lo = mid + 1; else hi = mid; }
            if (lo >= next.n || AT(next, lo).v[0] != at || AT(gone, lo)) break;
            AT(gone, lo) = 1;
            uint32_t n = AT(next, lo).v[1];
            if (n == from) break;
            PUSH(m, l, n);
            at = n;
        }
        if (l.n < 3) continue;
        // The longest first; those as long stay in the order they were found in.
        PUSH(m, loops, l);
        for (size_t i = loops.n - 1; i && AT(loops, i - 1).n < l.n; i--) {
            AT(loops, i) = AT(loops, i - 1);
            AT(loops, i - 1) = l;
        }
    }
    return loops;
}

void soup_face(Soup *s, uint32_t a, uint32_t b, uint32_t c, uint32_t mat, uint32_t part) {
    Bit t = {.mat = mat, .part = part};
    uint32_t v[3] = {a, b, c};
    for (size_t k = 0; k < 3; k++) {
        V3 p = PLACE(v[k]);
        t.c[k] = (Corner){v[k], {{p.c[0], p.c[2]}}, {{255, 255, 255, 255}}};
    }
    PUSH(s->m, s->t, t);
}

void soup_band(Soup *s, Ids a, Ids b, uint32_t mat, uint32_t part) {
    for (size_t i = 0; i < a.n; i++) {
        size_t j = (i + 1) % a.n;
        uint32_t q[4] = {AT(a, j), AT(a, i), AT(b, i), AT(b, j)};
        // The shorter way across.
        if (len(sub(PLACE(q[0]), PLACE(q[2]))) <= len(sub(PLACE(q[1]), PLACE(q[3])))) {
            soup_face(s, q[0], q[1], q[2], mat, part);
            soup_face(s, q[0], q[2], q[3], mat, part);
        } else {
            soup_face(s, q[0], q[1], q[3], mat, part);
            soup_face(s, q[1], q[2], q[3], mat, part);
        }
    }
    for (size_t i = 0; i < a.n; i++) AT(s->touched, AT(a, i)) = 1;
    for (size_t i = 0; i < b.n; i++) AT(s->touched, AT(b, i)) = 1;
}

// ---- back into the figure
/// Which way the points that changed face, by their faces round them.
static void face_anew(Soup *s) {
    V3s n = {0};
    SIZED(s->m, n, s->p.n);
    FILL(n, v3(0.f, 0.f, 0.f));
    for (size_t i = 0; i < s->t.n; i++) {
        const Bit *t = &AT(s->t, i);
        V3 at[3];
        for (size_t k = 0; k < 3; k++) at[k] = PLACE(t->c[k].v);
        for (size_t k = 0; k < 3; k++) {
            V3 a = sub(at[(k + 1) % 3], at[k]), b = sub(at[(k + 2) % 3], at[k]);
            float turn = acosf(withinf(dot(a, b) / mostf(len(a) * len(b), 1e-20f), -1.f, 1.f));
            V3 *to = &AT(n, t->c[k].v);
            *to = add(*to, mul(unit(cross(a, b)), turn));
        }
    }
    for (size_t i = 0; i < s->p.n; i++) {
        Point *p = &AT(s->p, i);
        if (AT(s->touched, i) || (p->up.c[0] == 0.f && p->up.c[1] == 0.f && p->up.c[2] == 0.f)) p->up = unit(AT(n, i));
    }
}

static void lay(Mem *m, Mesh *to, const char *name, uint32_t by, Data d) {
    if (!mesh_set(m, to, name, by, &d)) give_up("a graft's layer of another length than its mesh");
}

void soup_onto(Soup *s, Figure *f, bool box) {
    Mem *m = s->m;
    face_anew(s);
    V3s at = {0}, ways = {0};
    Tris tris = {0};
    V2s uv = {0};
    Rgbas color = {0};
    Ids mats = {0}, parts = {0};
    bool crusted = false, faced = false;
    Hangs skin = {0};
    for (size_t i = 0; i < s->p.n; i++) {
        const Point *p = &AT(s->p, i);
        PUSH(m, at, p->at);
        crusted = crusted || p->crust[0] != 0.f || p->crust[1] != 0.f;
        faced = faced || p->on_face;
        Shares w = {0};
        SIZED(m, w, p->hang.n);
        copy(w.p, p->hang.p, p->hang.n * sizeof *w.p);
        PUSH(m, skin, rig_hang_on(w, 4));
    }
    for (size_t i = 0; i < s->t.n; i++) {
        const Bit *t = &AT(s->t, i);
        PUSH(m, tris, (Tri){{t->c[0].v, t->c[1].v, t->c[2].v}});
        PUSH(m, mats, t->mat);
        PUSH(m, parts, t->part);
        for (size_t k = 0; k < 3; k++) {
            PUSH(m, uv, t->c[k].uv);
            PUSH(m, color, t->c[k].color);
            PUSH(m, ways, AT(s->p, t->c[k].v).up);
        }
    }
    Mesh g = mesh_of_tris(m, at, tris);
    if (box) soup_box(m, &g); else lay(m, &g, "uv", BY_CORNER, (Data){.kind = OF_V2, .v2 = uv});
    lay(m, &g, "normal", BY_CORNER, (Data){.kind = OF_V3, .v3 = ways});
    lay(m, &g, "color", BY_CORNER, (Data){.kind = OF_RGBA8, .rgba = color});
    lay(m, &g, "mat", BY_FACE, (Data){.kind = OF_U32, .u32 = mats});
    lay(m, &g, "part", BY_FACE, (Data){.kind = OF_U32, .u32 = parts});
    Floats one = {0};
    SIZED(m, one, s->p.n);
    for (size_t k = 0; k < (crusted ? 4 : 2); k++) {
        for (size_t i = 0; i < one.n; i++) AT(one, i) = k < 2 ? AT(s->p, i).mark[k] : AT(s->p, i).crust[k - 2];
        lay(m, &g, graft_MARKS[k], BY_POINT, (Data){.kind = OF_F32, .f32 = one});
    }
    for (size_t k = 0; faced && k < 6; k++) {
        for (size_t i = 0; i < one.n; i++) AT(one, i) = AT(s->p, i).on_face ? AT(s->p, i).face[k] : graft_OFF[k];
        lay(m, &g, graft_FACE[k], BY_POINT, (Data){.kind = OF_F32, .f32 = one});
    }
    // The skin first, as it was: what is worn counts on from it.
    uint32_t first = (uint32_t)g.at.n;
    mesh_add(m, &g, &f->mesh);
    for (size_t i = 0; i < f->skin.n; i++) PUSH(m, skin, AT(f->skin, i));
    f->skin = skin;
    Morphs morphs = {0};
    for (size_t k = 0; k < f->morphs.n; k++) {
        MoveList moves = {0}, was = AT(f->morphs, k).moves;
        for (size_t i = 0; i < s->p.n; i++) {
            Moved of = AT(s->p, i).moves;
            for (size_t j = 0; j < of.n; j++) {
                if (of.p[j].shape != k) continue;
                if (len(of.p[j].by) > 1e-6f) PUSH(m, moves, (Move){(uint32_t)i, of.p[j].by});
                break;
            }
        }
        for (size_t i = 0; i < was.n; i++) PUSH(m, moves, (Move){AT(was, i).v + first, AT(was, i).by});
        PUSH(m, morphs, (Morph){AT(f->morphs, k).name, moves});
    }
    f->morphs = morphs;
    f->mesh = g;
}
