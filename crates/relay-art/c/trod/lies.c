// What lies in soft ground: the ground takes the shape of its underside, and some of the ground stays on it.
#include "trod/in.h"

Floats lies_under(Mem *m, const Bed *b, Zone z, const Mesh *of, bool top) {
    Floats o = {0}; const float none = top ? -BIG : BIG;
    SIZED(m, o, z.nx * z.ny); FILL(o, none);
    for (size_t f = 0; f < faces_of(of); f++) for (size_t k = AT(of->from, f) + 1; k + 1 < AT(of->from, f + 1); k++) {
        const V3 a = AT(of->at, AT(of->corners, AT(of->from, f))), c = AT(of->at, AT(of->corners, k)), e = AT(of->at, AT(of->corners, k + 1));
        const float area = (c.c[0] - a.c[0]) * (e.c[1] - a.c[1]) - (c.c[1] - a.c[1]) * (e.c[0] - a.c[0]); const V3 lo = lower(lower(a, c), e), hi = upper(upper(a, c), e);
        if (!(fabsf(area) > 1e-12f)) continue;
        const Zone q = trod_bed_zone(b, uv2(lo.c[0], lo.c[1]), uv2(hi.c[0], hi.c[1]));
        if (!q.nx) continue;
        for (size_t y = upper_n(q.y0, z.y0); y < lower_n(q.y0 + q.ny, z.y0 + z.ny); y++) for (size_t x = upper_n(q.x0, z.x0); x < lower_n(q.x0 + q.nx, z.x0 + z.nx); x++) {
            const float px = trod_bed_x(b, x) - a.c[0], py = trod_bed_y(b, y) - a.c[1], u = (px * (e.c[1] - a.c[1]) - py * (e.c[0] - a.c[0])) / area, v = ((c.c[0] - a.c[0]) * py - (c.c[1] - a.c[1]) * px) / area;
            if (u < -1e-5f || v < -1e-5f || u + v > 1.00001f) continue;
            const float h = withinf(a.c[2] + (c.c[2] - a.c[2]) * u + (e.c[2] - a.c[2]) * v, lo.c[2], hi.c[2]); float *t = &AT(o, (y - z.y0) * z.nx + x - z.x0);
            *t = top ? mostf(*t, h) : leastf(*t, h);
        }
    }
    return o;
}
static Zone zone_of(const Bed *b, const Mesh *of, float more) {
    Box3 box;
    return mesh_box(of, &box) ? trod_bed_zone(b, uv2(box.lo.c[0] - more, box.lo.c[1] - more), uv2(box.hi.c[0] + more, box.hi.c[1] + more)) : (Zone){0};
}
void lies_in(Bed *b, const Mesh *of) {
    Mem own; const Zone z = zone_of(b, of, 0.35f);
    if (!z.nx) return;
    mem_open(&own);
    Floats low = lies_under(&own, b, z, of, false); const Floats high = lies_under(&own, b, z, of, true);
    // Where all of it is under the ground, that closes over it.
    for (size_t i = 0; i < low.n; i++) if (high.p[i] < AT(b->h, (z.y0 + i / z.nx) * b->nx + z.x0 + i % z.nx) - 0.004f) low.p[i] = BIG;
    trod_bed_press(b, z, low, &(Pressed){.stays = true});
    mem_close(&own);
}

typedef struct { V3 p, n; } Corner;
typedef struct { Mem *m; const Bed *b; Zone z; Floats beside; float high, edge; Dirt *out; } Skinned;
/// How far up its dirt a place is: 0 at the ground, 1 at its torn upper edge.
static float up_it(const Skinned *q, V3 p) {
    const size_t x = within_n(place((double)((p.c[0] - q->b->lo[0]) / q->b->dx + 0.5f)), q->z.x0, q->z.x0 + q->z.nx - 1) - q->z.x0, y = within_n(place((double)((p.c[1] - q->b->lo[1]) / q->b->dy + 0.5f)), q->z.y0, q->z.y0 + q->z.ny - 1) - q->z.y0;
    const float n = 0.75f * noise_smooth(mul(p, 11.f), q->b->seed + 61, (Wrap){0}) + 0.45f * noise_smooth(mul(p, 34.f), q->b->seed + 62, (Wrap){0}) + 0.25f * noise_smooth(mul(p, 90.f), q->b->seed + 63, (Wrap){0});
    return (p.c[2] - AT(q->beside, y * q->z.nx + x)) / (q->high * withinf(0.75f + n, 0.12f, 1.9f));
}
static void skinned(Skinned *q, const Corner *c, int deep) {
    float up[3]; int cut = -1; float most_ = q->edge; bool all_over = true, all_under = true;
    for (int k = 0; k < 3; k++) { up[k] = up_it(q, c[k].p); all_over &= up[k] > 1.35f; all_under &= up[k] * q->high < -0.03f; }
    // A long side may pass through what both its ends are off.
    float long_ = 0.f;
    for (int k = 0; k < 3; k++) { const float l = len(sub(c[(k + 1) % 3].p, c[k].p)); long_ = mostf(long_, l); if (l > most_) { most_ = l; cut = k; } }
    if ((all_over || all_under) && long_ < 0.06f) return;
    if (cut >= 0 && deep < 24) {
        const Corner a = c[cut], b = c[(cut + 1) % 3], e = c[(cut + 2) % 3], mid = {lerp(a.p, b.p, 0.5f), lerp(a.n, b.n, 0.5f)};
        skinned(q, (const Corner[3]){a, mid, e}, deep + 1);
        skinned(q, (const Corner[3]){mid, b, e}, deep + 1);
        return;
    }
    if (all_over || all_under) return;
    if (q->out->tris.n >= 60000) return;
    const uint32_t at = (uint32_t)q->out->p.n;
    for (int k = 0; k < 3; k++) {
        const V3 n = unit(c[k].n); const float rough = 0.55f + 0.9f * noise_smooth(mul(c[k].p, 60.f), q->b->seed + 64, (Wrap){0});
        PUSH(q->m, q->out->p, add(c[k].p, mul(n, up[k] < 1.f ? 0.0006f + 0.0035f * mostf(rough, 0.f) * (1.f - up[k] * up[k] * (up[k] > 0.f ? 1.f : 0.f)) : -0.0025f)));
        PUSH(q->m, q->out->way, n);
    }
    PUSH(q->m, q->out->tris, (Tri){{at, at + 1, at + 2}});
}
void lies_dirt(Mem *m, const Bed *b, const Mesh *of, float high, float edge, Dirt *out) {
    Mem own; Skinned q = {.m = m, .b = b, .z = zone_of(b, of, 0.05f), .high = high, .edge = edge, .out = out};
    if (!q.z.nx) return;
    mem_open(&own);
    q.beside = trod_bed_beside(&own, b, q.z);
    const Mesh one = mesh_weld(&own, of, 1e-5f, b->threads); V3s ways = v3s_of(&own, one.at.n);
    FILL(ways, v3(0.f, 0.f, 0.f));
    for (size_t f = 0; f < faces_of(&one); f++) { const V3 n = face_way(&one, f); for (size_t k = AT(one.from, f); k < AT(one.from, f + 1); k++) { V3 *w = &AT(ways, AT(one.corners, k)); *w = add(*w, n); } }
    for (size_t f = 0; f < faces_of(&one); f++) for (size_t k = AT(one.from, f) + 1; k + 1 < AT(one.from, f + 1); k++) {
        const uint32_t v[3] = {AT(one.corners, AT(one.from, f)), AT(one.corners, k), AT(one.corners, k + 1)}; Corner c[3]; const V3 flat = unit(face_way(&one, f));
        // Round what is round, flat on what is flat, and over an edge from one to the other.
        for (int e = 0; e < 3; e++) { const V3 n = unit(AT(ways, v[e])); c[e] = (Corner){AT(one.at, v[e]), dot(n, flat) > 0.2f ? n : flat}; }
        skinned(&q, c, 0);
    }
    mem_close(&own);
}
