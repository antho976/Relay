#include "cave/tread.h"
#include <float.h>

/// What is solid over one place of the map, from `lo` to `hi`.
typedef struct { float lo, hi; } Solid;
LIST(Solid, Solids);
typedef struct { Solids *cols; V3 at; float cell; int nx, ny; } Map_;
/// A floor one can stand on: which column, how high it is, how high the room over it is, how far one came.
typedef struct { uint32_t col; float z, high, run; uint32_t from; bool seen; } Floor;
LIST(Floor, Floors);
LIST(V3s, V3Lists);
LIST(Ids, IdRows);
static float squared(float x) { return x * x; }

static bool clipped(const V3 t[3], float x, float y, float *lo, float *hi) {
    // Where the upright line through x, y meets a triangle.
    const float ax = t[0].c[0] - x, ay = t[0].c[1] - y, bx = t[1].c[0] - x, by = t[1].c[1] - y, cx = t[2].c[0] - x, cy = t[2].c[1] - y, u = bx * cy - by * cx, v = cx * ay - cy * ax, w = ax * by - ay * bx, all = u + v + w;
    if (!((u >= 0.f && v >= 0.f && w >= 0.f) || (u <= 0.f && v <= 0.f && w <= 0.f)) || fabsf(all) < 1e-12f) return false;
    const float z = (u * t[0].c[2] + v * t[1].c[2] + w * t[2].c[2]) / all;
    *lo = leastf(*lo, z); *hi = mostf(*hi, z);
    return true;
}
static int spot_of(float v, float from, float cell) { return (int)floorf((v - from) / cell); }
/// The columns of all that is solid, each from below up.
static Map_ filled(Mem *m, const TreadBlock *of, size_t n, float cell) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = mul(lo, -1.f); Map_ map = {.cell = cell}; V3Lists all = {0};
    for (size_t i = 0; i < n; i++) { V3s at = {0}; for (size_t k = 0; k < of[i].hull->at.n; k++) { const V3 p = xf_point(&of[i].at, of[i].hull->at.p[k]); PUSH(m, at, p); lo = lower(lo, p); hi = upper(hi, p); } PUSH(m, all, at); }
    // One more place all round, where there is nothing.
    map.at = v3(lo.c[0] - cell * 2.f, lo.c[1] - cell * 2.f, lo.c[2]);
    map.nx = spot_of(hi.c[0], map.at.c[0], cell) + 3; map.ny = spot_of(hi.c[1], map.at.c[1], cell) + 3;
    size_t cap = 0;
    map.cols = mem_grow(m, NULL, &cap, (size_t)map.nx * (size_t)map.ny, sizeof *map.cols);
    for (size_t i = 0; i < (size_t)map.nx * (size_t)map.ny; i++) map.cols[i] = (Solids){0};
    for (size_t i = 0; i < n; i++) {
        V3 a = v3(FLT_MAX, FLT_MAX, FLT_MAX), b = mul(a, -1.f); const V3s at = all.p[i]; const Ids c = of[i].hull->corners;
        for (size_t k = 0; k < at.n; k++) { a = lower(a, at.p[k]); b = upper(b, at.p[k]); }
        for (int y = spot_of(a.c[1], map.at.c[1], cell); y <= spot_of(b.c[1], map.at.c[1], cell); y++) for (int x = spot_of(a.c[0], map.at.c[0], cell); x <= spot_of(b.c[0], map.at.c[0], cell); x++) {
            Solid s = {FLT_MAX, -FLT_MAX}; bool any = false; const float px = map.at.c[0] + ((float)x + 0.5f) * cell, py = map.at.c[1] + ((float)y + 0.5f) * cell;
            for (size_t k = 0; k + 2 < c.n; k += 3) { const V3 t[3] = {at.p[c.p[k]], at.p[c.p[k + 1]], at.p[c.p[k + 2]]}; any |= clipped(t, px, py, &s.lo, &s.hi); }
            if (any) PUSH(m, map.cols[(size_t)y * (size_t)map.nx + (size_t)x], s);
        }
    }
    for (size_t i = 0; i < (size_t)map.nx * (size_t)map.ny; i++) {
        Solids *l = &map.cols[i]; size_t o = 0;
        for (size_t a = 1; a < l->n; a++) { const Solid s = l->p[a]; size_t b = a; for (; b && l->p[b - 1].lo > s.lo; b--) l->p[b] = l->p[b - 1]; l->p[b] = s; }
        for (size_t a = 0; a < l->n; a++) if (o && l->p[a].lo <= l->p[o - 1].hi + 0.02f) l->p[o - 1].hi = mostf(l->p[o - 1].hi, l->p[a].hi); else l->p[o++] = l->p[a];
        l->n = o;
    }
    return map;
}
/// How much is free from `z` up in a column, where that is open; -1: it is solid there.
static float room_at(const Solids *l, float z) { float up = 1e3f; for (size_t i = 0; i < l->n; i++) { if (l->p[i].lo <= z && l->p[i].hi > z) return -1.f; if (l->p[i].lo > z) { up = l->p[i].lo - z; break; } } return up; }
/// Whether a body fits on a floor there: over its whole width it is free from a step up to its head.
static bool stands(const Map_ *map, int x, int y, float z, const TreadBody *b, float *high) {
    const int r = (int)ceilf(b->wide * 0.5f / map->cell - 0.25f); float least_ = FLT_MAX;
    for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) {
        if ((float)(i * i + j * j) * map->cell * map->cell > squared(b->wide * 0.5f)) continue;
        const int cx = x + i, cy = y + j;
        if (cx < 0 || cy < 0 || cx >= map->nx || cy >= map->ny) continue;
        const float up = room_at(&map->cols[(size_t)cy * (size_t)map->nx + (size_t)cx], z + b->step);
        if (up < 0.f || up + b->step < b->high) return false;
        least_ = leastf(least_, up + b->step);
    }
    *high = least_;
    return true;
}
/// The floor in a column one comes to from `z`: the highest that is no more than a step up. False: a wall, or one would fall; `deep` how far then, 0 for ever.
static bool floor_near(const Solids *l, float z, float step, float *out, float *deep) {
    float best = -FLT_MAX;
    for (size_t i = 0; i < l->n; i++) if (l->p[i].hi <= z + step + 1e-3f) best = l->p[i].hi;
    *out = best;
    if (best == -FLT_MAX) { *deep = 0.f; return false; }
    *deep = z - best;
    return *deep <= step + 1e-3f;
}
/// All one gets to from a floor, no narrower than `wide` (0: any), the nearest first.
static Floors walked(Mem *m, const Map_ *map, const TreadBody *b, uint32_t col, float z, TreadTold *told) {
    static const int DX[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DY[8] = {0, 0, 1, -1, 1, -1, 1, -1}; Floors l = {0}; float high = 0.f; const size_t many = (size_t)map->nx * (size_t)map->ny; const float rise = tanf(b->slope * 0.0174532925f);
    // The floors of a column that are found already, one after the other.
    Ids head = {0}, next = {0};
    SIZED(m, head, many); FILL(head, UINT32_MAX);
    if (!stands(map, (int)(col % (uint32_t)map->nx), (int)(col / (uint32_t)map->nx), z, b, &high)) return l;
    PUSH(m, l, ((Floor){.col = col, .z = z, .high = high, .from = UINT32_MAX, .seen = true})); PUSH(m, next, UINT32_MAX); head.p[col] = 0;
    // Nearest first by whole steps of the way: a list for each length of it, in half cells.
    IdRows rows = {0}; Ids first = {0};
    PUSH(m, first, 0); PUSH(m, rows, first);
    for (size_t row = 0; row < rows.n; row++) for (size_t q = 0; q < rows.p[row].n; q++) {
        const uint32_t i = rows.p[row].p[q]; const Floor at = l.p[i]; const int x = (int)(at.col % (uint32_t)map->nx), y = (int)(at.col / (uint32_t)map->nx);
        if (!at.seen || (size_t)(at.run * 2.f / map->cell + 0.5f) != row) continue;
        for (int k = 0; k < 8; k++) {
            const int cx = x + DX[k], cy = y + DY[k];
            if (cx < 0 || cy < 0 || cx >= map->nx || cy >= map->ny) continue;
            const uint32_t to = (uint32_t)cy * (uint32_t)map->nx + (uint32_t)cx; float f, deep, up; const float go = k < 4 ? map->cell : map->cell * 1.41421f;
            if (!floor_near(&map->cols[to], at.z, b->step, &f, &deep)) {
                // An edge one could step over: free at the height of one's body.
                const float open = room_at(&map->cols[to], at.z + b->step);
                if (told && k < 4 && open >= 0.f && open + b->step >= b->high) { bool near = false; for (size_t e = 0; e < told->falls.n && !near; e++) near = len(sub(told->falls.p[e], v3(map->at.c[0] + ((float)cx + 0.5f) * map->cell, map->at.c[1] + ((float)cy + 0.5f) * map->cell, at.z))) < 1.5f; if (!near && told->falls.n < 24) { PUSH(m, told->falls, v3(map->at.c[0] + ((float)cx + 0.5f) * map->cell, map->at.c[1] + ((float)cy + 0.5f) * map->cell, at.z)); PUSH(m, told->deep, deep); } }
                continue;
            }
            // Steeper than one goes, over more than a step of it.
            uint32_t back_ = i; float run = go;
            while (l.p[back_].from != UINT32_MAX && run < b->step * 1.6f / mostf(rise, 0.1f)) { run += l.p[back_].run - l.p[l.p[back_].from].run; back_ = l.p[back_].from; }
            if (f - l.p[back_].z > run * rise + b->step * 0.55f) continue;
            uint32_t had = head.p[to];
            while (had != UINT32_MAX && fabsf(l.p[had].z - f) > 0.05f) had = next.p[had];
            const float far = at.run + go;
            if (had != UINT32_MAX) { if (l.p[had].run <= far + 1e-4f) continue; l.p[had].run = far; l.p[had].from = i; }
            else {
                if (!stands(map, cx, cy, f, b, &up)) continue;
                had = (uint32_t)l.n;
                PUSH(m, l, ((Floor){.col = to, .z = f, .high = up, .run = far, .from = i, .seen = true})); PUSH(m, next, head.p[to]); head.p[to] = had;
                if (l.n > 40000000) return l;
            }
            const size_t r = (size_t)(far * 2.f / map->cell + 0.5f);
            while (rows.n <= r) { const Ids none = {0}; PUSH(m, rows, none); }
            PUSH(m, rows.p[r], had);
        }
    }
    return l;
}
TreadTold cavern_tread(Mem *m, const TreadBlock *of, size_t n, const TreadBody *body, V3 from, const V3 *to, size_t many) {
    TreadTold o = {.from = from, .cell = 0.10f}; Mem own; mem_open(&own);
    if (!n) { o.why = "nothing there stops a body: no asset has a collision"; mem_close(&own); return o; }
    // As fine as so many places allow.
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = mul(lo, -1.f);
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < of[i].hull->at.n; k++) { const V3 p = xf_point(&of[i].at, of[i].hull->at.p[k]); lo = lower(lo, p); hi = upper(hi, p); }
    o.cell = mostf(o.cell, sqrtf((hi.c[0] - lo.c[0]) * (hi.c[1] - lo.c[1]) / 9e6f));
    const Map_ map = filled(&own, of, n, o.cell); const int x = spot_of(from.c[0], map.at.c[0], o.cell), y = spot_of(from.c[1], map.at.c[1], o.cell); float f = 0.f, deep = 0.f;
    if (x < 0 || y < 0 || x >= map.nx || y >= map.ny || (!floor_near(&map.cols[(size_t)y * (size_t)map.nx + (size_t)x], from.c[2], 0.6f, &f, &deep) && deep <= 0.f)) { o.why = "there is no floor under that place"; mem_close(&own); return o; }
    if (deep > 2.5f) { o.why = "the floor under that place is more than 2.5 m down"; mem_close(&own); return o; }
    o.from = v3(from.c[0], from.c[1], f);
    const uint32_t col = (uint32_t)y * (uint32_t)map.nx + (uint32_t)x; const Floors all = walked(&own, &map, body, col, f, &o);
    // What it found on the way goes to who asked.
    V3s falls = {0}; Floats deeps = {0};
    for (size_t i = 0; i < o.falls.n; i++) { PUSH(m, falls, o.falls.p[i]); PUSH(m, deeps, o.deep.p[i]); }
    o.falls = falls; o.deep = deeps;
    if (!all.n) { o.why = "a body does not fit there: something is less than its height over the floor, or beside it"; mem_close(&own); return o; }
    o.high = FLT_MAX;
    #define AT_OF(i) v3(map.at.c[0] + ((float)(all.p[i].col % (uint32_t)map.nx) + 0.5f) * o.cell, map.at.c[1] + ((float)(all.p[i].col / (uint32_t)map.nx) + 0.5f) * o.cell, all.p[i].z)
    size_t far = 0;
    for (size_t i = 0; i < all.n; i++) {
        const Floor *a = &all.p[i];
        o.area += o.cell * o.cell;
        if (a->high < o.high) { o.high = a->high; o.low = AT_OF(i); }
        if (a->run > all.p[far].run) far = i;
        if (a->from != UINT32_MAX && fabsf(a->z - all.p[a->from].z) > o.step) { o.step = fabsf(a->z - all.p[a->from].z); o.stepped = AT_OF(i); }
    }
    o.far = AT_OF(far); o.far_long = all.p[far].run;
    for (size_t k = 0; k < many; k++) {
        TreadWay w = {.to = to[k], .high = FLT_MAX}; size_t best = 0; float near = FLT_MAX;
        for (size_t i = 0; i < all.n; i++) { const V3 d = sub(AT_OF(i), to[k]); const float l = d.c[0] * d.c[0] + d.c[1] * d.c[1] + d.c[2] * d.c[2] * 0.25f; if (l < near) { near = l; best = i; } }
        w.there = near < 0.8f * 0.8f;
        if (w.there) {
            w.long_ = all.p[best].run;
            // The widest a body can be and still come there; found by halves.
            float least_ = body->wide, most_ = 4.f;
            for (int t = 0; t < 6; t++) {
                TreadBody b = *body; Mem mine; mem_open(&mine); bool there = false;
                b.wide = (least_ + most_) / 2.f;
                const Floors g = walked(&mine, &map, &b, col, f, NULL);
                for (size_t i = 0; i < g.n && !there; i++) there = g.p[i].col == all.p[best].col && fabsf(g.p[i].z - all.p[best].z) < 0.3f;
                if (there) least_ = b.wide; else most_ = b.wide;
                mem_close(&mine);
            }
            w.wide = least_;
            TreadBody more = *body; float up;
            more.wide = least_ + 0.12f;
            for (uint32_t i = (uint32_t)best; i != UINT32_MAX; i = all.p[i].from) {
                if (all.p[i].high < w.high) { w.high = all.p[i].high; w.low = AT_OF(i); }
                if (!stands(&map, (int)(all.p[i].col % (uint32_t)map.nx), (int)(all.p[i].col / (uint32_t)map.nx), all.p[i].z, &more, &up)) w.narrow = AT_OF(i);
            }
        } else w.high = 0.f;
        PUSH(m, o.ways, w);
    }
    #undef AT_OF
    mem_close(&own);
    return o;
}
