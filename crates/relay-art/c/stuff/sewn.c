#include "stuff/sewn.h"
#include "stuff/table.h"

#define FAR 0.06f                  // nothing further off than this is beside a seam
#define CELL 0.02f

typedef struct { V2 a, b; float from, to, deep; uint8_t kind; bool lead; } Stitched;   // `from`, `to`: metres along the seam at its ends
LIST(Stitched, Stitcheds);
struct Seams { Ids piece; V2s flat; Stitcheds segs; Table cells; Ids start, items; };

/// How far off one, and how far along it (0 to 1).
static float off(const Stitched *s, V2 p, float *along) {
    float d[2] = {s->b.c[0] - s->a.c[0], s->b.c[1] - s->a.c[1]}, e[2] = {p.c[0] - s->a.c[0], p.c[1] - s->a.c[1]};
    float t = withinf((d[0] * e[0] + d[1] * e[1]) / mostf(d[0] * d[0] + d[1] * d[1], 1e-12f), 0.f, 1.f);
    *along = t;
    return hypotf(e[0] - d[0] * t, e[1] - d[1] * t);
}

/// Sides of faces that go together, in the order they came: the first and last of each lot, and the next after each.
typedef struct { Table t; Ids first, last, next; Mem *m; } Lots;
/// Room for `many` sides, and for `keys` lots of them to begin with: a table for every side of a figure of which only the clothes are sewn was 128 MB.
static Lots lots(Mem *m, size_t many, size_t keys) { Lots l = {.t = table_new(m, keys), .m = m}; SIZED(m, l.next, many); FILL(l.next, UINT32_MAX); return l; }
static void lots_put(Lots *l, uint64_t a, uint64_t b, uint64_t c, uint32_t what) {
    uint32_t is = *table_at(&l->t, a, b, c, (uint32_t)l->first.n);
    if (is == l->first.n) { PUSH(l->m, l->first, what); PUSH(l->m, l->last, what); return; }
    AT(l->next, AT(l->last, is)) = what;
    AT(l->last, is) = what;
}
static uint32_t lots_first(const Lots *l, uint64_t a, uint64_t b, uint64_t c) { uint32_t is = table_get(&l->t, a, b, c); return is == UINT32_MAX ? is : AT(l->first, is); }

/// What is known of each side (corner) of the cloth while it is looked over.
typedef struct { const Mesh *mesh; const float *is; V2s uv; Ids at; const uint32_t *part; Lots sides; } Cloth;
static size_t next_of(size_t c) { return c / 3 * 3 + (c + 1) % 3; }
static bool near_by(V2 p, V2 q) { return fabsf(p.c[0] - q.c[0]) < 2e-4f && fabsf(p.c[1] - q.c[1]) < 2e-4f; }
/// The two places a side is between, the lower first, and whether it runs that way.
static bool ends(const Cloth *w, size_t c, uint64_t out[3]) {
    uint64_t a = AT(w->at, c), b = AT(w->at, next_of(c));
    out[0] = a <= b ? a : b;
    out[1] = a <= b ? b : a;
    out[2] = w->part ? w->part[c / 3] : 0;
    return a <= b;
}
/// The side of another face that lies on it the other way round: `same`, in the flat too; or not there.
static uint32_t twin(const Cloth *w, size_t c, bool same) {
    uint64_t k[3], other[3];
    bool way = ends(w, c, k);
    for (uint32_t d = lots_first(&w->sides, k[0], k[1], k[2]); d != UINT32_MAX; d = AT(w->sides.next, d)) {
        if (d / 3 == c / 3 || ends(w, d, other) == way) continue;
        if ((near_by(AT(w->uv, c), AT(w->uv, next_of(d))) && near_by(AT(w->uv, next_of(c)), AT(w->uv, d))) == same) return d;
    }
    return UINT32_MAX;
}
static uint32_t root(Ids w, uint32_t i) {
    while (AT(w, i) != i) { AT(w, i) = AT(w, AT(w, i)); i = AT(w, i); }
    return i;
}

Seams *sewn_seams(Mem *m, const Mesh *mesh) {
    const Layer *is = mesh_layer(mesh, SEWN_LAYER), *uv = mesh_layer(mesh, "uv"), *part = mesh_layer(mesh, "part");
    size_t n = faces_of(mesh), cap = 0;
    if (!is || is->data.kind != OF_F32 || is->by != BY_FACE || !uv || uv->data.kind != OF_V2 || uv->by != BY_CORNER || mesh->corners.n != n * 3) return NULL;
    bool any = false;
    for (size_t f = 0; f < n; f++) any |= AT(is->data.f32, f) != 0.f;
    if (!any) return NULL;
    Mem own;
    mem_open(&own);
    Cloth w = {.mesh = mesh, .is = is->data.f32.p, .uv = uv->data.v2, .part = part && part->data.kind == OF_U32 && part->by == BY_FACE ? part->data.u32.p : NULL};
    Table same = table_new(&own, mesh->at.n);
    SIZED(&own, w.at, n * 3);
    for (size_t c = 0; c < n * 3; c++) w.at.p[c] = *table_place(&same, AT(mesh->at, AT(mesh->corners, c)), (uint32_t)c);
    size_t cloth = 0;
    for (size_t f = 0; f < n; f++) cloth += w.is[f] != 0.f;
    w.sides = lots(&own, n * 3, cloth * 3 / 2);
    for (size_t c = 0; c < n * 3; c++) if (w.is[c / 3] != 0.f) { uint64_t k[3]; ends(&w, c, k); lots_put(&w.sides, k[0], k[1], k[2], (uint32_t)c); }
    Ids whose = {0};
    SIZED(&own, whose, n);
    for (size_t f = 0; f < n; f++) whose.p[f] = (uint32_t)f;
    // The same faces in the same order make the same pieces.
    Floats code = {0};
    SIZED(&own, code, n * 3);
    for (size_t c = 0; c < n * 3; c++) {
        uint32_t d = twin(&w, c, true);
        float k = w.is[c / 3];
        if (d != UINT32_MAX) {
            uint32_t p = root(whose, (uint32_t)(c / 3)), q = root(whose, d / 3);
            AT(whose, p > q ? p : q) = p < q ? p : q;
        }
        AT(code, c) = k == 0.f || k == SEWN_WHOLE || d != UINT32_MAX ? 0.f : k - truncf(k) + (twin(&w, c, false) != UINT32_MAX ? 2.f : k >= SEWN_PATCH ? 3.f : 1.f);
    }
    Seams *s = mem_grow(m, NULL, &cap, 1, sizeof *s);
    Ids of = {0};
    Flags sewn = {0};
    SIZED(&own, of, n);
    SIZED(&own, sewn, n);
    FILL(sewn, 0);
    for (size_t f = 0; f < n; f++) of.p[f] = root(whose, (uint32_t)f);
    for (size_t c = 0; c < n * 3; c++) if (code.p[c] != 0.f) AT(sewn, of.p[c / 3]) = 1;
    SIZED(m, s->piece, n);
    for (size_t f = 0; f < n; f++) s->piece.p[f] = w.is[f] == SEWN_WHOLE || AT(sewn, of.p[f]) ? of.p[f] : UINT32_MAX;
    SIZED(m, s->flat, n * 3);
    copy(s->flat.p, w.uv.p, n * 3 * sizeof(V2));
    // Along each line, from one side to the next; both pieces at a seam count it the same way.
#define KIND(c) ((uint8_t)place((double)AT(code, c)))
    size_t lines = 0;
    for (size_t c = 0; c < n * 3; c++) lines += code.p[c] != 0.f;
    Lots starts = lots(&own, n * 3, lines);
    Table over = table_new(&own, lines);
    Ids marked = {0};
    for (size_t c = 0; c < n * 3; c++) if (code.p[c] != 0.f) {
        PUSH(&own, marked, (uint32_t)c);
        lots_put(&starts, w.at.p[c], of.p[c / 3], KIND(c), (uint32_t)c);
        table_at(&over, w.at.p[next_of(c)], of.p[c / 3], KIND(c), 0);
    }
    typedef struct { float from, to; bool is; } Along;
    cap = 0;
    Along *along = mem_grow(&own, NULL, &cap, n * 3, sizeof *along);
    for (int round_ = 0; round_ < 2; round_++) for (size_t i = 0; i < marked.n; i++) {
        size_t c = marked.p[i];
        if (!round_ && table_get(&over, w.at.p[c], of.p[c / 3], KIND(c)) != UINT32_MAX) continue;
        float at = 0.f;
        while (!along[c].is) {
            V2 a = AT(w.uv, c), b = AT(w.uv, next_of(c));
            float l = hypotf(a.c[0] - b.c[0], a.c[1] - b.c[1]);
            along[c] = (Along){at, at + l, true};
            at += l;
            uint32_t d = lots_first(&starts, w.at.p[next_of(c)], of.p[c / 3], KIND(c));
            while (d != UINT32_MAX && along[d].is) d = AT(starts.next, d);
            if (d == UINT32_MAX) break;
            c = d;
        }
    }
    for (size_t i = 0; i < marked.n; i++) {
        size_t c = marked.p[i];
        uint32_t d = KIND(c) == 2 ? twin(&w, c, false) : UINT32_MAX;
        uint32_t mine = of.p[c / 3], its = d == UINT32_MAX ? 0 : of.p[d / 3];
        bool lead = d == UINT32_MAX || mine < its || (mine == its && c < d);
        Along l = along[c];
        if (!lead && along[d].is) l = (Along){along[d].to, along[d].from, true};
        PUSH(m, s->segs, (Stitched){AT(w.uv, c), AT(w.uv, next_of(c)), l.from, l.to, code.p[c] - truncf(code.p[c]), KIND(c), lead});
    }
    // Which are near each cell of each piece.
    s->cells = table_new(m, marked.n);
    Edges in = {0};
    uint32_t cells = 0;
    for (size_t i = 0; i < marked.n; i++) {
        const Stitched *g = &s->segs.p[i];
        int32_t r[2][2];
        for (int k = 0; k < 2; k++) {
            r[k][0] = to_i32(floorf((leastf(g->a.c[k], g->b.c[k]) - FAR) / CELL));
            r[k][1] = to_i32(floorf((mostf(g->a.c[k], g->b.c[k]) + FAR) / CELL));
        }
        for (int64_t y = r[1][0]; y <= r[1][1]; y++) for (int64_t x = r[0][0]; x <= r[0][1]; x++) {
            // Only those it can be near.
            V2 mid = {{((float)x + 0.5f) * CELL, ((float)y + 0.5f) * CELL}};
            float t;
            if (!(off(g, mid, &t) < FAR + CELL * 0.71f)) continue;
            uint32_t k = *table_at(&s->cells, of.p[marked.p[i] / 3], (uint64_t)x, (uint64_t)y, cells);
            cells += k == cells;
            PUSH(&own, in, (Edge){{k, (uint32_t)i}});
        }
    }
    SIZED(m, s->start, (size_t)cells + 1);
    FILL(s->start, 0);
    for (size_t i = 0; i < in.n; i++) AT(s->start, in.p[i].v[0] + 1)++;
    for (size_t i = 0; i < cells; i++) s->start.p[i + 1] += s->start.p[i];
    SIZED(m, s->items, in.n);
    Ids put = {0};
    SIZED(&own, put, (size_t)cells + 1);
    copy(put.p, s->start.p, ((size_t)cells + 1) * sizeof(uint32_t));
    for (size_t i = 0; i < in.n; i++) AT(s->items, AT(put, in.p[i].v[0])++) = in.p[i].v[1];
    mem_close(&own);
    return s;
}

SewnPlace sewn_place(const Seams *s, uint32_t face, const float share_of[3]) {
    SewnPlace out = {AT(s->piece, face), {{-0.f, -0.f}}};
    for (int j = 0; j < 3; j++) { V2 p = AT(s->flat, (size_t)face * 3 + (size_t)j); out.at.c[0] += p.c[0] * share_of[j]; out.at.c[1] += p.c[1] * share_of[j]; }
    return out;
}
SewnNear sewn_near(const Seams *s, SewnPlace at) {
    SewnNear out;
    for (int k = 0; k < 3; k++) { out.of[k].off = 1.f; out.of[k].along = out.of[k].deep = 0.f; out.of[k].lead = false; }
    uint32_t cell = table_get(&s->cells, at.piece, (uint64_t)(int64_t)to_i32(floorf(at.at.c[0] / CELL)), (uint64_t)(int64_t)to_i32(floorf(at.at.c[1] / CELL)));
    if (cell == UINT32_MAX) return out;
    for (size_t i = AT(s->start, cell); i < AT(s->start, (size_t)cell + 1); i++) {
        const Stitched *g = &AT(s->segs, AT(s->items, i));
        float t, d = off(g, at.at, &t);
        int k = (g->kind < 1 ? 1 : g->kind > 3 ? 3 : g->kind) - 1;
        if (d < out.of[k].off && d < FAR) {
            out.of[k].off = d;
            out.of[k].along = g->from + (g->to - g->from) * t;
            out.of[k].deep = g->deep;
            out.of[k].lead = g->lead;
        }
    }
    return out;
}

void sewn_none(const SewnAsk *a, Floats out) { FILL(out, a->is == SEWN_OFF ? 1.f : a->is == SEWN_IN ? -1.f : a->is == SEWN_PUCKER ? 0.5f : 0.f); }

void sewn_run(const SewnAsk *a, float px, const SewnPlace *at, const SewnNear *near, Floats out) {
    int k = (int)a->kind;
    switch (a->is) {
        case SEWN_CLOTH: for (size_t i = 0; i < out.n; i++) out.p[i] = at[i].piece != UINT32_MAX; break;
        case SEWN_OFF: for (size_t i = 0; i < out.n; i++) out.p[i] = near[i].of[k].off; break;
        case SEWN_IN: for (size_t i = 0; i < out.n; i++) out.p[i] = near[i].of[k].off < 1.f ? near[i].of[k].deep - near[i].of[k].off : -1.f; break;
        case SEWN_THREAD: {
            float length = (float)a->length, gap = (float)a->gap, by = (float)a->by, thick = mostf((float)a->wide / 2.f, px * 0.7f);
            // Fainter where a pixel is wider than the thread: it is not there twice as wide.
            float much = powf((float)a->wide / 2.f / thick, 0.6f);
            for (size_t i = 0; i < out.n; i++) {
                float d = near[i].of[k].off, y = d - near[i].of[k].deep - by;
                if (fabsf(y) >= thick || d >= 1.f || !near[i].of[k].lead) { out.p[i] = 0.f; continue; }
                float u = frest(near[i].of[k].along, length + gap) - length / 2.f, x = mostf(fabsf(u) - (length / 2.f - thick), 0.f);
                out.p[i] = sqrtf(mostf(1.f - (x * x + y * y) / (thick * thick), 0.f)) * much;
            }
            break;
        }
        case SEWN_PUCKER: {
            float size = (float)a->size, by = (float)a->by;
            // Smaller than two pixels it is not to be seen.
            float shown = withinf((size / mostf(px, 1e-9f) - 2.f) / 2.f, 0.f, 1.f);
            for (size_t i = 0; i < out.n; i++) {
                float d = near[i].of[k].off, along = near[i].of[k].along;
                out.p[i] = 0.5f;
                if (!(d < by * 3.f && shown > 0.f)) continue;
                // Narrow at the thread and broader away from it, no two alike.
                float x = d / by, y = x / 1.6f, more = size * 1.9f;
                float one = noise_smooth(v3(along / size, d / size * 0.22f, 0.f), 31 + (uint32_t)k, (Wrap){{0, 0, 0}});
                float two = noise_smooth(v3(along / more, d / more * 0.22f, 0.f), 47 + (uint32_t)k, (Wrap){{0, 0, 0}});
                out.p[i] = withinf(0.5f + shown * (one * expf(-x * x) + two * expf(-(y * y)) * 0.7f) * 0.7f, 0.f, 1.f);
            }
            break;
        }
    }
}
