// A body as a crust of small cubes, and how far each is from another along it: what a scan is made of may be many shells, open and through one another.
#include <float.h>
#include <stdlib.h>
#include "retarget/in.h"

enum { WAYS = 18, SAMPLES = 40000000 };       // more than the longest step from cube to cube; places looked at in all
#define FAR_OFF UINT32_MAX
static size_t cube(const Crust *c, const int32_t p[3]) { return ((size_t)p[2] * (size_t)c->n[1] + (size_t)p[1]) * (size_t)c->n[0] + (size_t)p[0]; }
size_t retarget_cube(const Crust *c, V3 p) {
    int32_t q[3];
    for (int k = 0; k < 3; k++) q[k] = (int32_t)withinf((p.c[k] - c->lo.c[k]) / c->cell, 0.f, (float)(c->n[k] - 1));
    return cube(c, q);
}
static void put(Mem *m, Crust *c, V3 p) {
    const size_t i = retarget_cube(c, p), x = (size_t)c->n[0], y = (size_t)c->n[1]; const V3 q = v3((float)(i % x), (float)(i / x % y), (float)(i / x / y));
    if (AT(c->of, i) != FAR_OFF) return;
    AT(c->of, i) = (uint32_t)c->where.n;
    PUSH(m, c->where, (uint32_t)i);
    PUSH(m, c->at, add(c->lo, mul(v3(q.c[0] + 0.5f, q.c[1] + 0.5f, q.c[2] + 0.5f), c->cell)));
}
bool retarget_crust(Mem *m, const Mesh *mesh, Box3 b, float cell, Crust *c) {
    *c = (Crust){.lo = b.lo, .cell = cell};
    size_t all = 1, looks = 0;
    for (int k = 0; k < 3; k++) { c->n[k] = (int32_t)((b.hi.c[k] - b.lo.c[k]) / c->cell) + 1; all *= (size_t)c->n[k]; }
    SIZED(m, c->of, all); FILL(c->of, FAR_OFF);
    const Mesh t = mesh_triangulate(m, mesh);
    for (size_t i = 0; i + 2 < t.corners.n; i += 3) {
        V3 p[3]; int first = 0; float least = FLT_MAX;
        for (int k = 0; k < 3; k++) p[k] = AT(t.at, t.corners.p[i + (size_t)k]);
        for (int k = 0; k < 3; k++) { const float l = len(sub(p[(k + 1) % 3], p[k])); if (l < least) { least = l; first = k; } }
        // From its shortest side to the corner across, in rows.
        const V3 a = p[first], d = p[(first + 1) % 3], e = p[(first + 2) % 3]; const float step = c->cell * 0.5f; const size_t rows = (size_t)ceilf(least / step);
        for (size_t r = 0; r <= rows; r++) {
            const V3 from = rows ? lerp(a, d, (float)r / (float)rows) : a; const size_t n = (size_t)ceilf(len(sub(e, from)) / step);
            if ((looks += n + 1) > SAMPLES) return false;
            for (size_t k = 0; k <= n; k++) put(m, c, n ? lerp(from, e, (float)k / (float)n) : from);
        }
    }
    return true;
}
Ids retarget_along(Mem *m, const Crust *c, Ids from) {
    static const uint32_t STEP[4] = {0, 10, 14, 17};
    Ids o = {0}, due[WAYS] = {{0}};
    SIZED(m, o, c->at.n); FILL(o, FAR_OFF);
    for (size_t i = 0; i < from.n; i++) { AT(o, from.p[i]) = 0; PUSH(m, due[0], from.p[i]); }
    for (uint32_t d = 0, idle = 0; idle < WAYS; d++) {
        Ids *now = &due[d % WAYS];
        idle = now->n ? 0 : idle + 1;
        for (size_t i = 0; i < now->n; i++) {
            const uint32_t v = now->p[i]; const size_t w = AT(c->where, v); const int32_t x = (int32_t)(w % (size_t)c->n[0]), y = (int32_t)(w / (size_t)c->n[0] % (size_t)c->n[1]), z = (int32_t)(w / (size_t)c->n[0] / (size_t)c->n[1]);
            if (AT(o, v) != d) continue;
            for (int32_t k = 0; k < 27; k++) {
                const int32_t s[3] = {k % 3 - 1, k / 3 % 3 - 1, k / 9 - 1}, q[3] = {x + s[0], y + s[1], z + s[2]}; bool in = true;
                for (int a = 0; a < 3; a++) in &= q[a] >= 0 && q[a] < c->n[a];
                if (!in || k == 13) continue;
                const uint32_t to = AT(c->of, cube(c, q)), at = d + STEP[abs(s[0]) + abs(s[1]) + abs(s[2])];
                if (to == FAR_OFF || at >= AT(o, to)) continue;
                AT(o, to) = at;
                PUSH(m, due[at % WAYS], to);
            }
        }
        now->n = 0;
    }
    return o;
}

