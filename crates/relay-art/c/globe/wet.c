// The rim of tears between lid and eye (globe/wet.h): along the line where the lid has risen `HIGH` from the clear skin, a hollow strip down to it.
#include "globe/wet.h"
#include <math.h>

/// How high it stands, in radii: .2 mm of a man's, as it is measured (.2 to .3 mm); higher where the lids of a model hang further off its eye, for it has to reach them.
static const float HIGH[4] = {.018f, .030f, .046f, .066f};
#define FAR_ 1.7f            /* how far it reaches out over the eye, for how high it stands */
enum { STEPS = 3, MOST = 20000 };

typedef struct { uint32_t a, b; V3 at, way; } Rise;                  // where an edge of the lid's mesh rises through it, in the eye's axes and radii
LIST(Rise, Rises);
typedef struct { uint32_t v[2]; } Piece;
LIST(Piece, Pieces);

static float over(const GlobeEye *e, V3 p) {
    const float w = hypotf(p.c[0], p.c[1]);
    return len(p) - globe_out(e, atan2f(w, p.c[2]), atan2f(p.c[1], p.c[0]));
}
static uint32_t rise_at(Mem *m, Rises *all, uint32_t a, uint32_t b, V3 p, V3 q, float up, float vp, float high) {
    if (a > b) { const uint32_t t = a; a = b; b = t; const V3 s = p; p = q; q = s; const float x = up; up = vp; vp = x; }
    for (size_t i = all->n; i-- > 0;) if (all->p[i].a == a && all->p[i].b == b) return (uint32_t)i;
    const float t = withinf((high - up) / (vp - up), 0.f, 1.f);
    PUSH(m, *all, ((Rise){a, b, add(p, mul(sub(q, p), t)), v3(0.f, 0.f, 0.f)}));
    return (uint32_t)(all->n - 1);
}
typedef struct { Rises rises; Pieces pieces; int round; size_t broken; } Rim;
/// The line on all of one mesh; `round`: over how many of 48 parts of the way round the eye it goes; `broken`: how many ends it has.
static Rim rim_at(Mem *m, const GlobeEye *e, const GlobeStand *g, const Mesh *o, float high_) {
    Rim r = {0};
    const bool mirrored = dot(cross(g->axes[0], g->axes[1]), g->axes[2]) < 0.f;
    uint64_t seen = 0;
    for (size_t f = 0; f < faces_of(o) && r.pieces.n < MOST; f++) {
        const uint32_t from = AT(o->from, f), size = AT(o->from, f + 1) - from;
        for (uint32_t c = 1; c + 1 < size; c++) {
            const uint32_t id[3] = {AT(o->corners, from), AT(o->corners, from + c), AT(o->corners, from + c + 1)};
            V3 p[3];
            float up[3];
            int high = 0, had = 0;
            bool near = true;
            for (int i = 0; i < 3; i++) {
                const V3 d = mul(sub(AT(o->at, id[i]), g->at), 1.f / e->r);
                near = near && dot(d, d) < 4.f;
                p[i] = v3(dot(d, g->axes[0]), dot(d, g->axes[1]), dot(d, g->axes[2]));
            }
            if (!near) continue;
            for (int i = 0; i < 3; i++) { up[i] = over(e, p[i]); high += up[i] > high_; }
            if (high == 0 || high == 3) continue;
            V3 out = cross(sub(p[1], p[0]), sub(p[2], p[0]));
            if (!(len(out) > 1e-12f)) continue;
            out = mul(unit(out), mirrored ? -1.f : 1.f);
            const V3 mid = mul(add(add(p[0], p[1]), p[2]), 1.f / 3.f), off = unit(mid);
            // The lid's edge, which looks out over the eye: not its back, which lies on the ball, nor what goes round behind it.
            if (dot(out, off) < -.6f || dot(out, off) > .97f || off.c[2] < -.1f) continue;
            // The two edges it goes through.
            uint32_t two[2];
            for (int i = 0; i < 3 && had < 2; i++) { const int j = (i + 1) % 3; if ((up[i] > high_) != (up[j] > high_)) two[had++] = rise_at(m, &r.rises, id[i], id[j], p[i], p[j], up[i], up[j], high_); }
            if (had < 2 || two[0] == two[1]) continue;
            // Away from the lid, along the eye.
            const V3 a = r.rises.p[two[0]].at, b = r.rises.p[two[1]].at, way = mul(unit(sub(out, mul(off, dot(out, off)))), len(sub(b, a)));
            for (int i = 0; i < 2; i++) r.rises.p[two[i]].way = add(r.rises.p[two[i]].way, way);
            for (int i = 0; i <= 8; i++) { const V3 q = add(a, mul(sub(b, a), (float)i / 8.f)); seen |= 1ull << ((int)((atan2f(q.c[1], q.c[0]) / 6.2831853f + .5f) * 48.f) % 48); }
            PUSH(m, r.pieces, ((Piece){{two[0], two[1]}}));
        }
    }
    Ids ends = {0};
    SIZED(m, ends, r.rises.n);
    FILL(ends, 0);
    for (size_t i = 0; i < r.pieces.n; i++) for (int k = 0; k < 2; k++) ends.p[r.pieces.p[i].v[k]]++;
    for (size_t i = 0; i < ends.n; i++) r.broken += ends.p[i] == 1;
    r.round = __builtin_popcountll(seen);
    return r;
}
size_t globe_wet(Mem *m, const GlobeEye *e, const GlobeStand *stands, size_t n, const Mesh *const *round, size_t many, Mesh *clear) {
    Mem own;
    mem_open(&own);
    V3s at = {0};
    Tris tris = {0};
    for (size_t s = 0; s < n; s++) for (size_t k = 0; k < many; k++) {
        const GlobeStand *g = &stands[s];
        Rim rim[4];
        int most_ = 0, is = 0;
        for (int i = 0; i < 4; i++) { rim[i] = rim_at(&own, e, g, round[k], HIGH[i]); if (rim[i].round > most_) most_ = rim[i].round; }
        // Whole: a line that is there only where the lid's sides dip is a row of dashes.
        while (is < 3 && (rim[is].round < most_ || rim[is].broken > rim[is + 1].broken)) is++;
        const Rises rises = rim[is].rises;
        const Pieces pieces = rim[is].pieces;
        const uint32_t first = (uint32_t)at.n;
        for (size_t i = 0; i < rises.n; i++) {
            const V3 p = rises.p[i].at, way = unit(rises.p[i].way);
            for (int j = 0; j <= STEPS; j++) {
                // Hollow, as water stands in a corner: steep at the lid and flat on the eye.
                const float t = (float)j / (float)STEPS, up = HIGH[is] * (1.f - t) * (1.f - t) + .0012f;
                const V3 q = unit(add(p, mul(way, HIGH[is] * FAR_ * t)));
                const V3 to = j ? mul(q, globe_out(e, atan2f(hypotf(q.c[0], q.c[1]), q.c[2]), atan2f(q.c[1], q.c[0])) + up) : p;
                PUSH(&own, at, add(g->at, mul(add(add(mul(g->axes[0], to.c[0]), mul(g->axes[1], to.c[1])), mul(g->axes[2], to.c[2])), e->r)));
            }
        }
        for (size_t i = 0; i < pieces.n; i++) {
            const uint32_t x = first + pieces.p[i].v[0] * (STEPS + 1), y = first + pieces.p[i].v[1] * (STEPS + 1);
            // Turned to look out of the head.
            const V3 a = AT(at, x), way = cross(sub(AT(at, y), a), sub(AT(at, x + STEPS), a));
            const bool turned = dot(way, sub(a, g->at)) < 0.f;
            for (uint32_t j = 0; j < STEPS; j++) {
                const uint32_t q[4] = {x + j, y + j, y + j + 1, x + j + 1};
                PUSH(&own, tris, turned ? ((Tri){{q[0], q[2], q[1]}}) : ((Tri){{q[0], q[1], q[2]}}));
                PUSH(&own, tris, turned ? ((Tri){{q[0], q[3], q[2]}}) : ((Tri){{q[0], q[2], q[3]}}));
            }
        }
    }
    const size_t had = faces_of(clear), more = tris.n;
    if (more) {
        const Mesh rim = mesh_of_tris(&own, at, tris);
        mesh_add(m, clear, &rim);
        // It is of the same part and material as the skin it joins.
        for (size_t i = 0; i < clear->layers.n && had; i++) { Layer *l = &clear->layers.p[i]; if (l->by == BY_FACE && l->data.kind == OF_U32) for (size_t f = had; f < had + more; f++) AT(l->data.u32, f) = AT(l->data.u32, 0); }
    }
    mem_close(&own);
    return more;
}
