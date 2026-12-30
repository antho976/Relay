// See beside.h. The model laid on its photographs: cameras and a few changes of its parts together, downhill by least squares over how far outlines are apart and, within them, the
// borders between its parts. One change after another, always the one after which most of what was off is gone.
#include "beside/in.h"
#include "review/aim.h"
#include <stdio.h>
#include <stdlib.h>

enum { N = 7, SHOTS = 6, CHANGES = 6, D = N * SHOTS + CHANGES + 1, LONG_SIDE = 620, TRIED = 40 };
static float sq(float x) { return x * x; }

/// A photograph made ready: its outline, its colours, and what colour each piece mostly has there.
/// `sharp`: of each pixel of its outline whether the picture itself has an edge there, 0 to 1: a shadow's end that was taken for the subject's has none.
/// `fine`: how far out from the middle of that pixel the edge is; `near`: of each pixel of the picture which one of the outline is nearest;
/// `doubt`: where the cut may be wrong.
typedef struct { const BesideShot *is; size_t w, h; float side; PhotoEdge goal; V3s lab, tone; Flags toned; Ids part; Floats sharp, fine; Ids near; Flags doubt; } Ground;
typedef struct { size_t n; BesideChange what[CHANGES + 1]; const BesideRide *ride[CHANGES + 1]; float by[CHANGES + 1]; AimCam aim[SHOTS]; } State;
/// One thing that is off: by `r` pixels, with weight `w`; `jc`: how that goes with each number of its camera, `g`: with where the place is; `at`: that place before any change.
typedef struct { float r, w, jc[N]; V3 g, at, way; uint32_t piece; uint8_t shot; bool inner, dead; float metre; } Row;
LIST(Row, Rows);
typedef struct { Rows rows; double cost; float off; bool is; } Off_;
typedef struct { const BesideModel *o; const Ground *shots; size_t n; } Case;

static AimCam moved(const AimCam *a, float reach, const float x[N]) {
    return (AimCam){a->turn + x[0] * 20.f, withinf(a->tilt + x[1] * 20.f, -89.f, 89.f), withinf(a->roll + x[2] * 20.f, -40.f, 40.f), withinf(a->deep + x[3] * 0.2f, 0.01f, 0.8f), a->size * expf(withinf(x[4], -1.f, 1.f)), {a->at[0] + x[5] * reach, a->at[1] + x[6] * reach}};
}
static SeeCam cam_of(const Ground *g, const AimCam *a) {
    const AimShape s = photo_shape(&g->is->cam);
    const SeeCam all = {aim_eye(a, &s, g->is->wide), {0.f, 0.f}};
    return see_crop(&all, g->is->box);
}
static V2 px_of(const SeeCam *c, V3 p, const Ground *g) { const V2 q = see_at(c, p); return (V2){{q.c[0] * (float)g->w, q.c[1] * (float)g->h}}; }
static V3 lab_at(const Ground *g, float x, float y) {
    x = withinf(x - 0.5f, 0.f, (float)g->w - 1.001f); y = withinf(y - 0.5f, 0.f, (float)g->h - 1.001f);
    const size_t x0 = place((double)x), y0 = place((double)y), x1 = x0 + 1 < g->w ? x0 + 1 : x0, y1 = y0 + 1 < g->h ? y0 + 1 : y0;
    const float fx = x - (float)x0, fy = y - (float)y0;
    return lerp(lerp(AT(g->lab, y0 * g->w + x0), AT(g->lab, y0 * g->w + x1), fx), lerp(AT(g->lab, y1 * g->w + x0), AT(g->lab, y1 * g->w + x1), fx), fy);
}
/// A colour's light counts for less than its hue: that comes and goes over one paint.
static float unlike(V3 a, V3 b) { return sqrtf(0.35f * sq(a.c[0] - b.c[0]) + sq(a.c[1] - b.c[1]) + sq(a.c[2] - b.c[2])); }

/// The model with its changes.
static Mesh changed(Mem *own, const BesideModel *o, const State *s) {
    Mesh k = o->mesh;
    if (!s->n) return k;
    k.at = (V3s){0};
    SIZED(own, k.at, o->mesh.at.n);
    for (size_t i = 0; i < k.at.n; i++) {
        const V3 p = o->mesh.at.p[i], w = AT(o->way, i);
        V3 to = p;
        for (size_t c = 0; c < s->n; c++) to = add(to, beside_gone(o, &SPOT(s->what, c), s->ride[c], AT(o->piece, i), p, w, s->by[c]));
        k.at.p[i] = to;
    }
    return k;
}
/// The place before any change that is seen at a pixel, and its way out.
static bool rest_of(const BesideModel *o, const Mesh *k, uint32_t t, V3 at, Row *r) {
    const uint32_t *c = SPAN(o->mesh.corners, (size_t)t * 3, 3);
    const V3 u = see_weights(at, AT(k->at, c[0]), AT(k->at, c[1]), AT(k->at, c[2]));
    r->at = v3(0.f, 0.f, 0.f);
    r->way = v3(0.f, 0.f, 0.f);
    for (int i = 0; i < 3; i++) { r->at = add(r->at, mul(o->mesh.at.p[c[i]], u.c[i])); r->way = add(r->way, mul(AT(o->way, c[i]), u.c[i])); }
    r->piece = AT(o->piece, c[0]);
    return true;
}
/// The cameras round this one: each number a little more; and a step along each way of the world.
typedef struct { SeeCam at, by[N]; float step; } Near_;
#define NUDGE 1e-3f
static Near_ near_of(const Ground *g, const AimCam *a, float reach) {
    Near_ e = {.at = cam_of(g, a), .step = 1e-3f * reach};
    for (int k = 0; k < N; k++) { float x[N] = {0.f}; x[k] = NUDGE; const AimCam b = moved(a, g->is->cam.reach, x); e.by[k] = cam_of(g, &b); }
    return e;
}
static void slopes(const Near_ *e, const Ground *g, V3 p, V2 at, V2 n, Row *r) {
    for (int k = 0; k < N; k++) { const V2 q = px_of(&e->by[k], p, g); r->jc[k] = ((q.c[0] - at.c[0]) * n.c[0] + (q.c[1] - at.c[1]) * n.c[1]) / NUDGE; }
    for (int k = 0; k < 3; k++) { V3 d = p; d.c[k] += e->step; const V2 q = px_of(&e->at, d, g); r->g.c[k] = ((q.c[0] - at.c[0]) * n.c[0] + (q.c[1] - at.c[1]) * n.c[1]) / e->step; }
}
/// Whether the picture has an edge right at a place of an outline, a pixel or two about, and where: how plain it is.
static float edge_at(const Ground *g, V2 at, V2 n, float *by) {
    enum { R = 5 };
    V3 line[2 * R + 1];
    float worth[2 * R + 1] = {0.f}, best = 0.f;
    int is = 0;
    for (int i = -R; i <= R; i++) line[i + R] = lab_at(g, at.c[0] + n.c[0] * (float)i, at.c[1] + n.c[1] * (float)i);
    for (int i = -3; i < 3; i++) {
        // Two pixels beside two, the one in the middle of what is blurred left out.
        const V3 a = mul(add(SPOT(line, i + R), SPOT(line, i + R - 1)), 0.5f), b = mul(add(SPOT(line, i + R + 1), SPOT(line, i + R + 2)), 0.5f);
        SPOT(worth, i + R) = unlike(a, b);
        if (worth[i + R] > best) { best = worth[i + R]; is = i; }
    }
    if (is == -3 || is == 2) return 0.f;
    const float l = SPOT(worth, is + R - 1), r = SPOT(worth, is + R + 1), bend = l + r - 2.f * best;
    *by = (float)is + 0.5f + (bend < -1e-6f ? withinf(0.5f * (l - r) / bend, -0.5f, 0.5f) : 0.f);
    return best;
}
#define PLAIN 0.02f
#define NONE_THERE 4.f
/// Whether two pieces are of another paint there, not only in another light: two of one part never are.
static bool told_apart(const Ground *g, uint32_t a, uint32_t b) { return AT(g->part, a) != AT(g->part, b) && AT(g->toned, a) && AT(g->toned, b) && unlike(AT(g->tone, a), AT(g->tone, b)) > 0.045f; }
/// How much of an outline has an edge of the picture's own right where it is: of each piece `of` names beside it, at `sum` how many places it has, and how many of those do.
static void told_by(const Ground *g, const PhotoEdge *e, const Ids *of, uint32_t *sum) {
    for (size_t i = 0; i < e->line.n; i++) {
        const uint32_t p = e->line.p[i];
        const size_t x = p % g->w, y = p / g->w;
        if (x < 6 || y < 6 || x + 6 >= g->w || y + 6 >= g->h) continue;
        uint32_t it = UINT32_MAX;
        for (size_t k = 0; k < 9 && it == UINT32_MAX; k++) it = AT(*of, (y + k / 3 - 1) * g->w + x + k % 3 - 1);
        if (it == UINT32_MAX) continue;
        float by = 0.f;
        const V2 n = AT(e->way, i), at = {{(float)x + 0.5f + 0.5f * n.c[0], (float)y + 0.5f + 0.5f * n.c[1]}};
        sum[it * 2]++;
        sum[it * 2 + 1] += edge_at(g, at, n, &by) > PLAIN && fabsf(by) < 2.f;
    }
}
void beside_mend(ApartGround *g, const Flags *then) {
    const size_t w = g->w, h = g->h, n = w * h;
    if (w < 16 || h < 16 || then->n != n) return;
    Mem own;
    mem_open(&own);
    const Ground x = {.w = w, .h = h, .lab = g->want.lab};
    Flags odd = {0};
    Ids of = {0};
    CutLumps lumps = {0};
    SIZED(&own, odd, n);
    for (size_t i = 0; i < n; i++) odd.p[i] = !AT(g->want.on, i) != !then->p[i];
    subject_pieces(&own, odd.p, w, h, false, &of, &lumps);
    const PhotoEdge mine = photo_edge(&own, then, w, h, g->threads), want = photo_edge(&own, &g->want.on, w, h, g->threads);
    Ids sum[2] = {{0}, {0}};
    for (int k = 0; k < 2; k++) { SIZED(&own, sum[k], lumps.n * 2 + 2); FILL(sum[k], 0); told_by(&x, k ? &want : &mine, &of, sum[k].p); }
    for (size_t i = 0; i < n; i++) {
        if (!odd.p[i]) continue;
        const uint32_t *a = SPAN(sum[0], of.p[i] * 2, 2), *b = SPAN(sum[1], of.p[i] * 2, 2);
        if (lumps.p[of.p[i]].n < 10 || (a[0] > 5 && (float)a[1] > 0.6f * (float)a[0] && (float)b[1] < 0.5f * (float)b[0])
            // Neither ends where one can see it: nothing is made of that.
            || (b[0] > 3 && (float)b[1] < 0.3f * (float)b[0])) g->want.on.p[i] = then->p[i];
    }
    // And place by place where the model's outline lies on an edge of the picture's: the cut is a little beside it there, not the model.
    for (size_t i = 0; i < mine.line.n; i++) {
        const uint32_t p = mine.line.p[i];
        const float px = (float)(p % w) + 0.5f, py = (float)(p / w) + 0.5f;
        const V2 out = mine.way.p[i];
        float by = 0.f;
        if (!(edge_at(&x, (V2){{px + 0.5f * out.c[0], py + 0.5f * out.c[1]}}, out, &by) > PLAIN) || fabsf(by) > 1.6f) continue;
        for (int s = -6; s <= 6; s++) for (int d = 0; d < 2; d++) {
            const float qx = px + out.c[0] * (float)s + (d ? 0.5f * out.c[1] : 0.f), qy = py + out.c[1] * (float)s - (d ? 0.5f * out.c[0] : 0.f);
            if (!(qx >= 0.f && qy >= 0.f && qx < (float)w && qy < (float)h)) continue;
            const size_t q = place((double)qy) * w + place((double)qx);
            // Only what lies on the one side of it: another part's outline may be near.
            if (then->p[q] == (s <= 0)) g->want.on.p[q] = then->p[q];
        }
    }
    mem_close(&own);
}
/// Where on a line across a border of two pieces the photograph has it: the place between two colours most like theirs. False: there is none that one could go by.
static bool border(const Ground *g, V2 at, V2 n, uint32_t in, uint32_t out, float *by) {
    enum { REACH = 18, WIN = 3 };
    V3 line[2 * REACH + 1];
    const bool known = told_apart(g, in, out);
    for (int i = -REACH; i <= REACH; i++) line[i + REACH] = lab_at(g, at.c[0] + n.c[0] * (float)i, at.c[1] + n.c[1] * (float)i);
    float best = 0.f, worth[2 * REACH + 1] = {0.f};
    int is = 0;
    for (int i = -REACH + WIN; i < REACH - WIN; i++) {
        V3 a = v3(0.f, 0.f, 0.f), b = a;
        for (int k = 0; k < WIN; k++) { a = add(a, mul(SPOT(line, i + REACH - k), 1.f / (float)WIN)); b = add(b, mul(SPOT(line, i + REACH + 1 + k), 1.f / (float)WIN)); }
        const float strong = unlike(a, b), far = fabsf((float)i + 0.5f);
        // Of one colour on both sides only a plain line near by is it.
        float w = known ? leastf(strong, 0.25f) * expf(-(sq(unlike(a, g->tone.p[in])) + sq(unlike(b, g->tone.p[out]))) / (2.f * sq(0.11f))) * (1.f - 0.4f * far / (float)REACH) : far < 7.f ? strong * expf(-sq(far) / (2.f * sq(4.f))) : 0.f;
        SPOT(worth, i + REACH) = w;
        if (w > best) { best = w; is = i; }
    }
    if (best < (known ? 0.02f : 0.035f)) return false;
    const float l = SPOT(worth, is + REACH - 1), r = SPOT(worth, is + REACH + 1), bend = l + r - 2.f * best;
    *by = (float)is + 0.5f + (bend < -1e-6f ? withinf(0.5f * (l - r) / bend, -0.5f, 0.5f) : 0.f);
    return true;
}
/// How far out from a pixel of the subject's outline a place lies, across it.
static float past(const Ground *g, size_t i, V2 at) {
    const uint32_t p = AT(g->goal.line, i);
    const V2 n = AT(g->goal.way, i);
    return n.c[0] * (at.c[0] - (float)(p % g->w) - 0.5f) + n.c[1] * (at.c[1] - (float)(p / g->w) - 0.5f) - AT(g->fine, i);
}
/// Which way is out of the model at a pixel of its outline, and how `wide` open it is there: a crack a pixel wide is there from one place and not from the next, and says nothing.
static V2 out_of(const PhotoRim *r, uint32_t at, float *wide) {
    const size_t w = r->seen.w, h = r->seen.h, x = at % w, y = at / w;
    float n[2] = {0.f, 0.f}, many = 0.f;
    for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) {
        const int64_t i = (int64_t)x + dx, j = (int64_t)y + dy;
        if (i >= 0 && j >= 0 && i < (int64_t)w && j < (int64_t)h && AT(r->on, (size_t)j * w + (size_t)i)) continue;
        n[0] += (float)dx; n[1] += (float)dy; many += 1.f;
    }
    *wide = withinf((many - 6.f) / 8.f, 0.f, 1.f);
    const float l = hypotf(n[0], n[1]);
    return l > 1e-6f ? (V2){{n[0] / l, n[1] / l}} : (V2){{0.f, 0.f}};
}
/// How far out from the middle of each pixel of its outline the model really ends, by its own edges: by whole pixels nothing would go downhill, for a straight one steps over all at once.
static Floats ends_of(Mem *own, const BesideModel *b, const Mesh *k, const SeeCam *cam, const Ground *g, const PhotoRim *rim, const V2s *out) {
    Floats far = {0};
    V2s at = {0};
    Flags face = {0};
    Ids of = {0};
    SIZED(own, far, rim->line.n);
    SIZED(own, at, k->at.n);
    SIZED(own, face, k->corners.n / 3);
    SIZED(own, of, g->w * g->h);
    FILL(of, UINT32_MAX);
    FILL(far, -1.f);
    for (size_t i = 0; i < rim->line.n; i++) AT(of, rim->line.p[i]) = (uint32_t)i;
    for (size_t i = 0; i < at.n; i++) at.p[i] = px_of(cam, k->at.p[i], g);
    for (size_t t = 0; t < face.n; t++) {
        const uint32_t *c = SPAN(k->corners, t * 3, 3);
        const V2 p = AT(at, c[0]), q = AT(at, c[1]), r = AT(at, c[2]);
        face.p[t] = (q.c[0] - p.c[0]) * (r.c[1] - p.c[1]) - (q.c[1] - p.c[1]) * (r.c[0] - p.c[0]) > 0.f;
    }
    for (size_t i = 0; i + 3 < b->edges.n; i += 4) {
        const uint32_t *e = SPAN(b->edges, i, 4);
        if (e[3] != UINT32_MAX && AT(face, e[2]) == AT(face, e[3])) continue;
        const V2 p = AT(at, e[0]), q = AT(at, e[1]);
        const float dx = q.c[0] - p.c[0], dy = q.c[1] - p.c[1], l = mostf(fabsf(dx), fabsf(dy));
        if (!(l < 4000.f)) continue;
        const size_t steps = place((double)l) + 1;
        size_t was = SIZE_MAX;
        for (size_t s = 0; s <= steps; s++) {
            const float u = (float)s / (float)steps, x = p.c[0] + dx * u, y = p.c[1] + dy * u;
            if (!(x >= 0.f && y >= 0.f && x < (float)g->w && y < (float)g->h)) continue;
            const size_t cx = place((double)x), cy = place((double)y), here = cy * g->w + cx;
            if (here == was) continue;
            was = here;
            for (size_t n = 0; n < 9; n++) {
                const size_t px = cx + n % 3, py = cy + n / 3;
                if (!px || !py || px > g->w || py > g->h) continue;
                const uint32_t to = of.p[(py - 1) * g->w + px - 1];
                if (to == UINT32_MAX) continue;
                // Where the way out of that pixel crosses the edge.
                const V2 way = AT(*out, to);
                const float ox = (float)px - 0.5f - p.c[0], oy = (float)py - 0.5f - p.c[1], det = way.c[0] * dy - way.c[1] * dx;
                if (fabsf(det) < 0.2f * l) continue;
                const float on = (way.c[0] * oy - way.c[1] * ox) / det, by = (dx * oy - dy * ox) / det;
                if (on > -0.02f && on < 1.02f && by > -0.3f && by < 1.6f && by > far.p[to]) far.p[to] = by;
            }
        }
    }
    for (size_t i = 0; i < far.n; i++) if (far.p[i] < -0.5f) far.p[i] = 0.5f;
    return far;
}
/// One look at all photographs: what is off, and what it costs. `loose`: from how many hundredths of the subject on something is taken for another thing.
static Off_ look(Mem *own, const Case *c, const State *s, float loose, bool rows) {
    enum { OUTLINE = 900, WITHIN = 420 };
    Off_ o = {.is = true};
    const BesideModel *b = c->o;
    const Mesh k = changed(own, b, s);
    double sum = 0.;
    for (size_t q = 0; q < c->n; q++) {
        const Ground *g = &c->shots[q];
        const size_t w = g->w, h = g->h;
        const float l2 = sq(loose * g->side), share_ = 1.f / (float)c->n;
        const Near_ e = near_of(g, &SPOT(s->aim, q), b->reach);
        const SeeSeen seen = see_seen(own, &k, &e.at, (size_t[2]){w, h}, NULL, 1);
        const PhotoRim rim = photo_rim_of(own, seen, &e.at, 1);
        if (!rim.line.n || !g->goal.line.n) { o.is = false; o.cost = 1e12; return o; }
        const PhotoNearest near = photo_nearest(own, &rim);
        // Where the picture has an edge just where the model's outline is, that is the subject's, whatever the cut made of it.
        Floats own_ = {0}, sure = {0};
        SIZED(own, own_, rim.line.n);
        SIZED(own, sure, rim.line.n);
        FILL(own_, NAN);
        V2s outs = {0};
        Floats opens = {0};
        SIZED(own, outs, rim.line.n);
        SIZED(own, opens, rim.line.n);
        for (size_t i = 0; i < outs.n; i++) outs.p[i] = out_of(&rim, rim.line.p[i], &opens.p[i]);
        const Floats ends = ends_of(own, b, &k, &e.at, g, &rim, &outs);
        for (int side = 0; side < 2; side++) {
            const size_t n = side ? g->goal.line.n : rim.line.n, by = 1 + (n - 1) / OUTLINE, many = (n + by - 1) / by;
            const float much = 0.5f * share_ / (float)many;
            for (size_t i = 0; i < n; i += by) {
                Row r = {.shot = (uint8_t)q, .w = much * (side ? AT(g->sharp, i) : 1.f)};
                uint32_t to = (uint32_t)i;
                if (side) { to = photo_nearest_to(&near, g->goal.line.p[i]); if (to == UINT32_MAX) continue; }
                const V3 p = AT(rim.at, to);
                const V2 out = AT(outs, to), on = px_of(&e.at, p, g), at = {{on.c[0] + out.c[0] * AT(ends, to), on.c[1] + out.c[1] * ends.p[to]}};
                V2 way;
                if (side) { way = g->goal.way.p[i]; r.r = past(g, i, at); }
                else {
                    r.r = photo_off(&g->goal, at);
                    way = photo_way(&g->goal, at);
                    // Close by, from the line itself; from further off how far that is, whichever way.
                    const size_t x = place((double)withinf(at.c[0], 0.f, (float)w - 1.f)), y = place((double)withinf(at.c[1], 0.f, (float)h - 1.f));
                    const uint32_t goal = AT(g->near, y * w + x);
                    const float fine = withinf(2.5f - fabsf(r.r), 0.f, 1.f);
                    if (goal != UINT32_MAX && fine > 0.f) { r.r = r.r * (1.f - fine) + past(g, goal, at) * fine; if (fine > 0.5f) way = AT(g->goal.way, goal); }
                }
                if (!isfinite(r.r)) continue;
                // By how much it is the picture's own edge that is gone by: more and more, never at once, or nothing goes downhill there.
                const bool dim = !side && AT(g->doubt, place((double)withinf(at.c[1], 0.f, (float)h - 1.f)) * w + place((double)withinf(at.c[0], 0.f, (float)w - 1.f)));
                float trust = dim ? 1.f : withinf(fabsf(r.r) - 1.f, 0.f, 1.f), its = 0.f;
                if (trust > 0.f) r.w *= 1.f - trust * (1.f - AT(opens, to));
                if (trust > 0.f) {
                    float *e = &AT(own_, to);
                    if (isnan(*e)) {
                        float by_ = 0.f;
                        const float plain = edge_at(g, at, out, &by_);
                        *e = by_;
                        AT(sure, to) = withinf(plain / PLAIN - 0.5f, 0.f, 1.f) * withinf(2.6f - fabsf(by_), 0.f, 1.f);
                    }
                    trust *= AT(sure, to);
                    its = -*e;
                }
                const uint32_t t = AT(seen.tri, AT(rim.line, to));
                for (int half = 0; half < 2; half++) {
                    // What goes from the cut to an edge of the picture's own is counted from that edge already.
                    Row x = r;
                    x.w = (half ? trust : dim ? 0.02f : 1.f - trust) * r.w;
                    if (!(x.w > 0.f) || (half && side)) continue;
                    if (half) { x.r = its; way = out; }
                    o.cost += (double)(x.w * x.r * x.r / (1.f + x.r * x.r / l2));
                    sum += (double)(x.w * leastf(fabsf(x.r), 0.2f * g->side) / g->side);
                    if (!rows) continue;
                    rest_of(b, &k, t, p, &x);
                    x.metre = see_pixel(&e.at, w, see_far(&e.at, p));
                    slopes(&e, g, p, on, way, &x);
                    PUSH(own, o.rows, x);
                }
            }
        }
        // ---- the borders within: where one piece ends before another
        Ids line = {0};
#define PIECE(i) (seen.tri.p[i] == SEE_NONE ? UINT32_MAX : AT(b->piece, AT(b->mesh.corners, (size_t)seen.tri.p[i] * 3)))
        for (size_t y = 3; y + 3 < h; y++) for (size_t x = 3; x + 3 < w; x++) {
            const size_t i = y * w + x;
            const uint32_t a = PIECE(i);
            if (a == UINT32_MAX) continue;
            const uint32_t r_ = PIECE(i + 1), d_ = PIECE(i + w), l_ = PIECE(i - 1), u_ = PIECE(i - w);
#define OTHER(to, j) ((to) != a && (to) != UINT32_MAX && seen.z.p[i] <= seen.z.p[j])
            if (OTHER(r_, i + 1) || OTHER(d_, i + w) || OTHER(l_, i - 1) || OTHER(u_, i - w)) PUSH(own, line, (uint32_t)i);
#undef OTHER
        }
        const size_t by = 1 + line.n / WITHIN, many = (line.n + by - 1) / by;
        if (many < 12) continue;
        // As much as the outline at the most, and what none can be found for costs as if it were a few pixels off.
        const float much = 0.4f * share_ * leastf((float)many / 150.f, 1.f) / (float)many;
        for (size_t i = 0; i < line.n; i += by) {
            const uint32_t at_ = line.p[i], a = PIECE(at_);
            uint32_t other = UINT32_MAX;
            float nx = 0.f, ny = 0.f, n_ = 0.f;
            for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) {
                const size_t j = (size_t)((int64_t)at_ + dy * (int64_t)w + dx);
                const uint32_t z = PIECE(j);
                if (z == a) continue;
                nx += (float)dx; ny += (float)dy; n_ += 1.f;
                if (z != UINT32_MAX && (other == UINT32_MAX || abs(dx) + abs(dy) < 2)) other = z;
            }
            const float l = hypotf(nx, ny);
            Row r = {.shot = (uint8_t)q, .w = much, .inner = true, .dead = true};
            if (other == UINT32_MAX || !(l > 0.2f * n_)) continue;
            // Between two of one colour there may be nothing to see, and what is seen may be anything.
            if (!told_apart(g, a, other)) r.w *= 0.25f;
            o.cost += (double)(r.w * NONE_THERE);
            const V2 way = {{nx / l, ny / l}};
            const V2 mid = {{(float)(at_ % w) + 0.5f + 0.5f * way.c[0], (float)(at_ / w) + 0.5f + 0.5f * way.c[1]}};
            float off;
            const bool found_ = border(g, mid, way, a, other, &off);
            if (rows && getenv("INNER_DUMP")) { FILE *f = fopen(getenv("INNER_DUMP"), "a"); fprintf(f, "%.1f %.1f %.2f %.2f %d %d %.1f %d\n", (double)mid.c[0], (double)mid.c[1], (double)way.c[0], (double)way.c[1], (int)a, (int)other, found_ ? (double)off : 99., told_apart(g, a, other)); fclose(f); }
            if (!found_) continue;
            r.r = -off;
            r.dead = false;
            o.cost += (double)(r.w * (leastf(r.r * r.r / (1.f + r.r * r.r / l2), 9.f) - NONE_THERE));
            if (!rows) continue;
            V3 from, d;
            see_ray(&e.at, mid.c[0] / (float)w, mid.c[1] / (float)h, &from, &d);
            const V3 p = add(from, mul(d, AT(seen.z, at_) / mostf(-dot(d, e.at.eye.back), 1e-6f)));
            rest_of(b, &k, seen.tri.p[at_], p, &r);
            r.metre = see_pixel(&e.at, w, seen.z.p[at_]);
            slopes(&e, g, p, px_of(&e.at, p, g), way, &r);
            PUSH(own, o.rows, r);
        }
#undef PIECE
    }
    // What an outline hardly tells is not made up: straight, by a common lens, about as it was found.
    for (size_t q = 0; q < c->n; q++) {
        const Ground *g = &c->shots[q];
        const AimCam *a = &SPOT(s->aim, q), *z = &g->is->cam.aim;
        const float hard = sq((g->is->held ? 1.f : 0.0012f) * (float)g->h) / (float)c->n;
        const float off[N] = {aim_wrap(a->turn - z->turn) / 20.f, (a->tilt - z->tilt) / 20.f, (a->roll - z->roll) / 20.f, (a->deep - z->deep) / 0.2f, logf(a->size / z->size), (a->at[0] - z->at[0]) / g->is->cam.reach, (a->at[1] - z->at[1]) / g->is->cam.reach};
        for (int i = 0; i < N; i++) {
            if (i > 3 && !g->is->held) break;
            Row r = {.shot = (uint8_t)q, .w = hard * (i == 3 ? 0.5f : 1.f), .r = off[i], .dead = true};
            o.cost += (double)(r.w * r.r * r.r);
            r.jc[i] = 1.f;
            if (rows) PUSH(own, o.rows, r);
        }
    }
    // Nor is it where nobody stands with a camera: below what stands on the ground, on his side, or closer than a lens sees sharp.
    for (size_t q = 0; q < c->n && !c->shots[q].is->held; q++) {
        const AimCam *a = &SPOT(s->aim, q);
        const float off[3] = {(a->tilt - withinf(a->tilt, 0.f, 35.f)) / 20.f, a->roll / 20.f, (a->deep - withinf(a->deep, 0.06f, 0.35f)) / 0.2f};
        for (int i = 0; i < 3; i++) {
            Row r = {.shot = (uint8_t)q, .w = (i == 1 ? 0.6f : 0.12f) / (float)c->n, .r = off[i], .dead = true};
            o.cost += (double)(r.w * r.r * r.r);
            r.jc[i + 1] = 1.f;
            if (rows && r.r != 0.f) PUSH(own, o.rows, r);
        }
    }
    o.off = (float)sum;
    return o;
}

// ---- downhill
typedef struct { double a[D][D], b[D]; } Sums;
/// `n` of `a x = b`, by Cholesky, in place. False: nothing holds one of them.
static bool factor(double a[D][D], int n) {
    for (int i = 0; i < n; i++) for (int j = 0; j <= i; j++) {
        double s = a[i][j];
        for (int k = 0; k < j; k++) s -= a[i][k] * a[j][k];
        if (i == j) { if (!(s > 1e-18)) return false; a[i][i] = sqrt(s); } else a[i][j] = s / a[j][j];
    }
    return true;
}
static void solve(const double l[D][D], int n, double *x) {
    for (int i = 0; i < n; i++) { for (int k = 0; k < i; k++) x[i] -= l[i][k] * x[k]; x[i] /= l[i][i]; }
    for (int i = n; i-- > 0;) { for (int k = i + 1; k < n; k++) x[i] -= l[k][i] * x[k]; x[i] /= l[i][i]; }
}
static float weight(const Case *c, const Row *r, float loose) { if (r->dead) return r->w; const float k = 1.f / (1.f + sq(r->r / (loose * c->shots[r->shot].side))); return r->w * k * k; }
static void summed(const Case *c, const State *s, const Rows *rows, float loose, Sums *o) {
    const int n = N * (int)c->n + (int)s->n;
    memset(o, 0, sizeof *o);
    for (size_t i = 0; i < rows->n; i++) {
        const Row *r = &rows->p[i];
        const double w = (double)weight(c, r, loose);
        double j[N + CHANGES + 1];
        int at[N + CHANGES + 1], many = N;
        for (int k = 0; k < N; k++) { j[k] = (double)r->jc[k]; at[k] = N * r->shot + k; }
        if (!r->dead) for (size_t k = 0; k < s->n; k++) { SPOT(j, many) = (double)dot(r->g, beside_goes(c->o, &s->what[k], s->ride[k], r->piece, r->at, r->way)); SPOT(at, many++) = N * (int)c->n + (int)k; }
        for (int x = 0; x < many; x++) { SPOT(o->b, at[x]) -= w * j[x] * (double)r->r; for (int y = 0; y < many; y++) SPOT(o->a[at[x]], at[y]) += w * j[x] * j[y]; }
    }
    for (int i = 0; i < n; i++) o->a[i][i] += 1e-9;
    // No change is larger than it has to be.
    for (size_t k = 0; k < s->n; k++) { const int i = N * (int)c->n + (int)k; o->a[i][i] *= 1.0005; }
}
static double downhill(Mem *own, const Case *c, State *s, float loose, int steps, float *off) {
    const int n = N * (int)c->n + (int)s->n;
    Sums *l = mem_grow(own, NULL, &(size_t){0}, 1, sizeof *l);
    double (*a)[D] = mem_grow(own, NULL, &(size_t){0}, D, sizeof *a), damp = 0.02;
    Off_ is = look(own, c, s, loose, true);
    summed(c, s, &is.rows, loose, l);
    for (int i = 0, bad = 0; i < steps && bad < 3; i++) {
        double x[D] = {0.};
        for (int r = 0; r < n; r++) { for (int k = 0; k < n; k++) a[r][k] = l->a[r][k]; a[r][r] *= 1. + damp; x[r] = l->b[r]; }
        if (!factor(a, n)) break;
        solve((const double (*)[D])a, n, x);
        State to = *s;
        bool sound = true;
        for (size_t q = 0; q < c->n; q++) { float by[N]; for (int k = 0; k < N; k++) { by[k] = withinf((float)x[N * q + (size_t)k], -0.4f, 0.4f); sound &= isfinite(by[k]); } to.aim[q] = moved(&s->aim[q], c->shots[q].is->cam.reach, by); }
        for (size_t k = 0; k < s->n; k++) { const float by = withinf((float)x[N * c->n + k], -0.25f, 0.25f), lone = s->what[k].kind == SIDE_MOVED ? c->o->reach : 1.f; sound &= isfinite(by); to.by[k] = withinf(s->by[k] + by * (lone < 1.f ? 1.f : lone), -0.6f * lone, 1.2f * lone); }
        if (!sound) break;
        Off_ now = look(own, c, &to, loose, true);
        if (getenv("JUMP_DUMP") && now.cost > 1.6 * is.cost && steps > 20 && s->n == 1) {
            FILE *f = fopen(getenv("JUMP_DUMP"), "a");
            for (int q = 0; q < 2; q++) { const Off_ *l = q ? &now : &is; fprintf(f, "Q %d %d %.4f\n", (int)s->what[0].kind, q, l->cost); for (size_t i = 0; i < l->rows.n; i++) { const Row *r = &l->rows.p[i]; const double v = (double)(r->w * r->r * r->r); if (v > 0.001) fprintf(f, "%c %.4f r %.1f w %.5f at %.3f %.3f %.3f\n", r->dead ? 'd' : r->inner ? 'i' : 'o', v, (double)r->r, (double)r->w, (double)r->at.c[0], (double)r->at.c[1], (double)r->at.c[2]); } }
            fclose(f);
        }
        if (getenv("LM_DUMP") && steps > 20 && s->n) { FILE *f = fopen(getenv("LM_DUMP"), "a"); fprintf(f, "%d/%d kind %d thing %u damp %.5f cost %.4f -> %.4f by %.4f -> %.4f cam %.1f %.1f %.2f\n", i, steps, s->what[0].kind, s->what[0].thing, damp, is.cost, now.cost, (double)s->by[0], (double)to.by[0], (double)to.aim[0].turn, (double)to.aim[0].tilt, (double)to.aim[0].deep); fclose(f); }
        if (now.cost < is.cost) {
            const bool done = now.cost > is.cost * (steps > 9 ? 0.9996 : 0.997);
            *s = to;
            is = now;
            summed(c, s, &is.rows, loose, l);
            damp = most(damp * 0.3, 1e-4);
            bad = 0;
            if (done) break;
        } else { damp *= 10.; bad++; }
    }
    if (off) *off = is.off;
    return is.cost;
}

// ---- which change
typedef struct { size_t of; float by, gain; } Guess_;
LIST(Guess_, Guesses);
#define FAR_LOOSE 0.12f
#define CLOSE_LOOSE 0.04f
/// Every change by itself on top of what there is, as far as straight lines tell: how much of what is off it would take away once the cameras have given way.
static Guesses likely(Mem *own, const Case *c, const State *s, const BesideChanges *all, const BesideRide *rides, const Rows *rows) {
    Guesses out = {0};
    const int n = N * (int)c->n + (int)s->n;
    Sums *l = mem_grow(own, NULL, &(size_t){0}, 1, sizeof *l);
    summed(c, s, rows, FAR_LOOSE, l);
    if (!factor(l->a, n)) return out;
    double base[D] = {0.};
    for (int i = 0; i < n; i++) base[i] = l->b[i];
    solve((const double (*)[D])l->a, n, base);
    for (size_t q = 0; q < all->n; q++) {
        const BesideChange *w = &all->p[q];
        double ab[D] = {0.}, x[D], kk = 0., b = 0.;
        for (size_t i = 0; i < rows->n; i++) {
            const Row *r = &rows->p[i];
            if (r->dead) continue;
            const double g = (double)dot(r->g, beside_goes(c->o, w, &rides[q], r->piece, r->at, r->way)), much = (double)weight(c, r, FAR_LOOSE) * g;
            if (g == 0.) continue;
            kk += much * g;
            b -= much * (double)r->r;
            for (int k = 0; k < N; k++) ab[N * r->shot + k] += much * (double)r->jc[k];
            for (size_t k = 0; k < s->n; k++) ab[N * (int)c->n + (int)k] += much * (double)dot(r->g, beside_goes(c->o, &s->what[k], s->ride[k], r->piece, r->at, r->way));
        }
        if (!(kk > 0.)) continue;
        copy(x, ab, sizeof x);
        solve((const double (*)[D])l->a, n, x);
        double left = kk;
        for (int i = 0; i < n; i++) { left -= ab[i] * x[i]; b -= ab[i] * base[i]; }
        // One that only looks like another way to stand, or like what is changed already, is none.
        if (!(left > 0.0004 * kk)) continue;
        const double most__ = w->kind == SIDE_MOVED ? 0.8 * (double)c->o->reach : 0.5, by = within(b / left, -0.8 * most__, most__);
        const double gain = 2. * by * b - by * by * left;
        PUSH(own, out, ((Guess_){q, (float)by, (float)gain / w->price}));
    }
    for (size_t i = 1; i < out.n; i++) { const Guess_ x = out.p[i]; size_t j = i; for (; j && x.gain > out.p[j - 1].gain; j--) out.p[j] = out.p[j - 1]; out.p[j] = x; }
    return out;
}
typedef struct { const Case *c; State *of; double *cost; float *off; float loose; int steps; } Tries;
static void try_some(void *of, size_t from, size_t to) {
    const Tries *t = of;
    for (size_t i = from; i < to; i++) {
        Mem own;
        mem_open(&own);
        t->cost[i] = downhill(&own, t->c, &t->of[i], t->loose, t->steps, &t->off[i]);
        mem_close(&own);
    }
}
typedef struct { State to; size_t of; double cost; float off; } Tried;
/// The likely ones made and let run downhill, all a little way, the better ones further, the best to the end. How many are left at `out`, the best first.
static size_t tried(Mem *own, const Case *c, const State *s, const BesideChanges *all, const BesideRide *rides, const Guesses *few, unsigned threads, Tried *out) {
    static const struct { size_t left; float loose; int steps; } STEPS[4] = {{TRIED, FAR_LOOSE, 3}, {20, CLOSE_LOOSE, 3}, {8, CLOSE_LOOSE, 5}, {4, CLOSE_LOOSE, 24}};
    size_t n = few->n < TRIED ? few->n : TRIED;
    State *to = mem_grow(own, NULL, &(size_t){0}, TRIED, sizeof *to);
    double cost[TRIED];
    float off[TRIED];
    for (size_t i = 0; i < n; i++) {
        const Guess_ *g = &few->p[i];
        Tried *t = &out[i];
        *t = (Tried){*s, g->of, 0., 0.f};
        SPOT(t->to.what, s->n) = AT(*all, g->of);
        t->to.ride[s->n] = &rides[g->of];
        t->to.by[t->to.n++] = g->by;
    }
    for (int k = 0; k < 4; k++) {
        n = n < STEPS[k].left ? n : STEPS[k].left;
        for (size_t i = 0; i < n; i++) to[i] = out[i].to;
        share(n, 1, threads, try_some, &(Tries){c, to, cost, off, STEPS[k].loose, STEPS[k].steps});
        for (size_t i = 0; i < n; i++) { out[i].to = to[i]; out[i].cost = SPOT(cost, i); out[i].off = off[i]; }
        // Nobody makes a part twice as long as it is on the picture beside him: what comes to that is most likely something else.
#define WORTH(t) ((t)->cost * (double)AT(*all, (t)->of).price * (1. + 1.5 * most(fabs((double)(t)->to.by[s->n]) / (AT(*all, (t)->of).kind == SIDE_MOVED ? 2. * (double)c->o->reach : 1.) - 0.33, 0.)))
        for (size_t i = 1; i < n; i++) { const Tried x = out[i]; size_t j = i; for (; j && WORTH(&x) < WORTH(&out[j - 1]); j--) out[j] = out[j - 1]; out[j] = x; }
#undef WORTH
        if (getenv("TRIED_DUMP")) { FILE *f = fopen(getenv("TRIED_DUMP"), "a"); for (size_t i = 0; i < n; i++) { const BesideChange *w = &AT(*all, out[i].of); BesideFault x = {0}; const V3 ri = v3(1.f, 0.f, 0.f); beside_say(own, c->o, w, out[i].to.by[s->n], &ri, 2.f * c->o->reach, &x); float g0 = 0.f; for (size_t q = 0; q < few->n; q++) if (few->p[q].of == out[i].of) g0 = few->p[q].by; fprintf(f, "round %zu stage %d cost %.3f by0 %.3f cam %.0f %.0f | %s\n", s->n, k, out[i].cost, (double)g0, (double)out[i].to.aim[0].turn, (double)out[i].to.aim[0].tilt, x.text); } fclose(f); }
    }
    return n;
}
/// How far what a change moves is off, on the whole and in pixels: of the rows it moves most.
static float off_there(const Case *c, const State *s, const BesideChange *w, const BesideRide *ride, float *many, float *px) {
    Mem own;
    mem_open(&own);
    const Off_ l = look(&own, c, s, CLOSE_LOOSE, true);
    float most_ = 0.f, sum = 0.f, n = 0.f;
    Floats g = {0};
    SIZED(&own, g, l.rows.n);
    for (size_t i = 0; i < l.rows.n; i++) { const Row *r = &l.rows.p[i]; g.p[i] = r->dead ? 0.f : fabsf(dot(r->g, beside_goes(c->o, w, ride, r->piece, r->at, r->way))); most_ = mostf(most_, g.p[i]); }
    for (size_t i = 0; i < l.rows.n; i++) if (g.p[i] > 0.4f * most_) { sum += leastf(sq(l.rows.p[i].r), 900.f); n += 1.f; }
    mem_close(&own);
    *many = n;
    *px = most_;
    return sqrtf(sum / mostf(n, 1.f));
}

static Ground ground_of(Mem *m, const BesideShot *s, const BesideModel *o, unsigned threads) {
    Ground g = {.is = s};
    const ApartGround *a = s->g;
    const float k = leastf((float)LONG_SIDE / (float)(a->w > a->h ? a->w : a->h), 1.f);
    size_t to[2] = {place((double)roundf((float)a->w * k)), place((double)roundf((float)a->h * k))};
    for (int i = 0; i < 2; i++) if (to[i] < 8) to[i] = 8;
    g.w = to[0]; g.h = to[1];
    Mem own;
    mem_open(&own);
    Rgbas mask = {0};
    Flags on = {0};
    SIZED(&own, mask, a->w * a->h);
    for (size_t i = 0; i < mask.n; i++) { const uint8_t x = AT(a->want.on, i) ? 255 : 0; mask.p[i] = (Rgba){{x, x, x, 255}}; }
    mask = snap_shrink(&own, a->w, a->h, &AT(mask, 0), to, threads);
    const Rgbas px = snap_shrink(&own, a->w, a->h, &AT(a->want.px, 0), to, threads);
    SIZED(&own, on, mask.n);
    for (size_t i = 0; i < on.n; i++) on.p[i] = mask.p[i].c[0] >= 128;
    g.goal = photo_edge(m, &on, g.w, g.h, threads);
    if (getenv("BESIDE_DUMP")) { FILE *f = fopen(getenv("BESIDE_DUMP"), "w"); fprintf(f, "P3\n%zu %zu\n255\n", g.w, g.h); for (size_t i = 0; i < on.n; i++) { const Rgba c = px.p[i]; const bool e = AT(on, i) && (i % g.w == 0 || !on.p[i - 1] || (i + 1 < on.n && !on.p[i + 1]) || i < g.w || !on.p[i - g.w] || (i + g.w < on.n && !on.p[i + g.w])); if (e) fprintf(f, "255 0 0\n"); else fprintf(f, "%d %d %d\n", c.c[0], c.c[1], c.c[2]); } fclose(f); }
    SIZED(m, g.lab, px.n);
    subject_labs(px.p, px.n, threads, g.lab.p);
    SIZED(m, g.sharp, g.goal.line.n);
    SIZED(m, g.fine, g.goal.line.n);
    Flags line = {0};
    Floats far = {0};
    Ids of = {0};
    SIZED(&own, line, on.n);
    SIZED(&own, of, on.n);
    FILL(line, 0);
    for (size_t i = 0; i < g.sharp.n; i++) {
        float by = 0.f;
        const uint32_t p = g.goal.line.p[i];
        const V2 n = g.goal.way.p[i];
        const float plain = edge_at(&g, (V2){{(float)(p % g.w) + 0.5f + 0.5f * n.c[0], (float)(p / g.w) + 0.5f + 0.5f * n.c[1]}}, n, &by);
        g.sharp.p[i] = withinf(plain / PLAIN - 0.3f, 0.02f, 1.f);
        g.fine.p[i] = 0.5f + (plain > PLAIN && fabsf(by) < 1.6f ? by : 0.f);
        AT(line, p) = 1;
        AT(of, p) = (uint32_t)i;
    }
    SIZED(m, g.doubt, on.n);
    FILL(g.doubt, 0);
    if (s->doubt && s->doubt->n && s->cut->w && s->doubt->n == s->cut->w * s->cut->h) {
        const float *box = s->box, pw = (float)s->cut->w, ph = (float)s->cut->h;
        for (size_t y = 0; y < g.h; y++) for (size_t x = 0; x < g.w; x++) for (size_t k = 0; k < 9 && !g.doubt.p[y * g.w + x]; k++) {
            const float u = ((float)x + 0.5f + 2.5f * ((float)(k % 3) - 1.f)) / (float)g.w, v = ((float)y + 0.5f + 2.5f * ((float)(k / 3) - 1.f)) / (float)g.h;
            const size_t px = place((double)withinf((box[0] + u * (box[2] - box[0])) * pw, 0.f, pw - 1.f)), py = place((double)withinf((box[1] + v * (box[3] - box[1])) * ph, 0.f, ph - 1.f));
            g.doubt.p[y * g.w + x] = AT(*s->doubt, py * s->cut->w + px);
        }
        for (size_t i = 0; i < g.sharp.n; i++) if (AT(g.doubt, g.goal.line.p[i])) g.sharp.p[i] = 0.02f;
    }
    subject_far(m, line.p, g.w, g.h, threads, &far, &g.near);
    for (size_t i = 0; i < g.near.n; i++) if (g.near.p[i] != UINT32_MAX) g.near.p[i] = AT(of, g.near.p[i]);
    size_t b[4] = {g.w, g.h, 0, 0};
    for (size_t i = 0; i < on.n; i++) if (on.p[i]) { const size_t x = i % g.w, y = i / g.w; if (x < b[0]) b[0] = x; if (y < b[1]) b[1] = y; if (x + 1 > b[2]) b[2] = x + 1; if (y + 1 > b[3]) b[3] = y + 1; }
    g.side = b[2] > b[0] ? (float)(b[2] - b[0] > b[3] - b[1] ? b[2] - b[0] : b[3] - b[1]) : 1.f;
    SIZED(m, g.tone, o->pieces.n);
    SIZED(m, g.toned, o->pieces.n);
    SIZED(m, g.part, o->pieces.n);
    for (size_t i = 0; i < g.part.n; i++) g.part.p[i] = o->pieces.p[i].part;
    FILL(g.toned, 0);
    FILL(g.tone, ((V3){{0.f, 0.f, 0.f}}));
    mem_close(&own);
    return g;
}
/// What colour each piece mostly has on each photograph: away from its edges, the middle of what is there.
static void tones(const Case *c, const State *s, Ground *shots, Flags *seen_) {
    Mem own;
    mem_open(&own);
    const Mesh k = changed(&own, c->o, s);
    for (size_t q = 0; q < c->n; q++) {
        Ground *g = &shots[q];
        const SeeCam cam = cam_of(g, &s->aim[q]);
        const SeeSeen seen = see_seen(&own, &k, &cam, (size_t[2]){g->w, g->h}, NULL, 1);
        V3s *px = mem_grow(&own, NULL, &(size_t){0}, c->o->pieces.n + 1, sizeof *px);
#define PIECE(i) (AT(seen.tri, i) == SEE_NONE ? UINT32_MAX : AT(c->o->piece, AT(c->o->mesh.corners, (size_t)seen.tri.p[i] * 3)))
        for (int off = 3; off > 0; off -= 2) for (size_t y = 3; y + 3 < g->h; y += off > 1 ? 2 : 1) for (size_t x = 3; x + 3 < g->w; x += off > 1 ? 2 : 1) {
            const size_t i = y * g->w + x, d = (size_t)off;
            const uint32_t a = PIECE(i);
            if (a == UINT32_MAX || !AT(g->goal.on, i)) continue;
            AT(*seen_, a) = 1;
            if (off == 1 && px[a].n > 40) continue;
            if (PIECE(i + d) == a && PIECE(i - d) == a && PIECE(i + d * g->w) == a && PIECE(i - d * g->w) == a) PUSH(&own, px[a], g->lab.p[i]);
        }
#undef PIECE
        for (size_t p = 0; p < c->o->pieces.n; p++) {
            g->toned.p[p] = px[p].n >= 12;
            if (!g->toned.p[p]) continue;
            for (int d = 0; d < 3; d++) {
                Floats f = {0};
                SIZED(&own, f, px[p].n);
                for (size_t i = 0; i < f.n; i++) f.p[i] = px[p].p[i].c[d];
                subject_sort(&own, &f);
                g->tone.p[p].c[d] = f.p[f.n / 2];
            }
        }
    }
    mem_close(&own);
}


// ---- where it was taken from
typedef struct { AimCam aim; double cost; bool first; } Stand;
LIST(Stand, Stands);
typedef struct { const BesideModel *o; const Ground *g; Stand *of; } Standing;
static void stand_some(void *of, size_t from, size_t to) {
    const Standing *t = of;
    for (size_t i = from; i < to; i++) {
        Mem own;
        mem_open(&own);
        Ground g = *t->g;
        State s = {0};
        Flags seen = {0};
        s.aim[0] = t->of[i].aim;
        SIZED(&own, seen, t->o->pieces.n);
        g.tone = (V3s){0};
        g.toned = (Flags){0};
        SIZED(&own, g.tone, seen.n);
        SIZED(&own, g.toned, seen.n);
        FILL(g.toned, 0);
        // As it stands it is looked at without a leaning to where it was first thought to be.
        BesideShot shot = *g.is;
        shot.cam.aim = s.aim[0];
        g.is = &shot;
        const Case c = {t->o, &g, 1};
        downhill(&own, &c, &s, FAR_LOOSE, 5, NULL);
        tones(&c, &s, &g, &seen);
        t->of[i].cost = downhill(&own, &c, &s, CLOSE_LOOSE, 7, NULL);
        t->of[i].aim = s.aim[0];
        mem_close(&own);
    }
}
static bool apart_(const AimCam *a, const AimCam *b) { return fabsf(aim_wrap(a->turn - b->turn)) > 7.f || fabsf(a->tilt - b->tilt) > 7.f; }
/// The places a photograph may have been taken from, the likeliest first: where c/photo had it, and wherever else its outline gives, held now against the picture's own edges and
/// the borders within, not only against the cut.
static Stands stands(Mem *own, const BesideModel *o, const Ground *g, const BodyOf *b, const Mesh *s, unsigned threads) {
    static const AimPins NONE = {0};
    const BesideShot *is = g->is;
    Stands all = {0}, out = {0};
    PUSH(own, all, ((Stand){is->cam.aim, 0., true}));
    if (!is->held) {
        const AimShape shape = aim_shape(own, b, s);
        const AimFounds few = aim_ways(own, &shape, is->cut, &NONE, is->hint, threads);
        if (is->is) PUSH(own, all, ((Stand){is->other.aim, 0., false}));
        for (size_t i = 0; i < few.n && i < 8; i++) PUSH(own, all, ((Stand){few.p[i].a, 0., false}));
        // From behind the outline is the mirrored one; and an outline hardly tells how far from above it is.
        for (size_t i = 0, n = all.n < 6 ? all.n : 6; i < n; i++) {
            AimCam a = all.p[i].aim;
            a.turn = aim_wrap(180.f - a.turn);
            a.roll = -a.roll;
            if (!is->hint.turn.is) PUSH(own, all, ((Stand){a, 0., false}));
        }
        if (!is->hint.tilt.is) for (int k = 0; k < 3; k++) { AimCam a = is->cam.aim; a.tilt = 5.f + 12.f * (float)k; a.roll = 0.f; a.deep = withinf(a.deep, 0.08f, 0.3f); PUSH(own, all, ((Stand){a, 0., false})); }
        // Straight from the side it is about seen from: what somebody holds up to a camera.
        if (!is->hint.turn.is && !is->hint.tilt.is) for (int k = 0; k < 2; k++) { AimCam a = is->cam.aim; a.turn = aim_wrap(roundf(a.turn / 90.f) * 90.f + (k ? 180.f : 0.f)); a.tilt = 6.f; a.roll = 0.f; a.deep = 0.18f; PUSH(own, all, ((Stand){a, 0., false})); }
        // By a lens that somebody has.
        for (size_t i = 1; i < all.n; i++) all.p[i].aim.deep = withinf(all.p[i].aim.deep, 0.05f, 0.45f);
    }
    if (getenv("BESIDE_CAM")) { AimCam a = is->cam.aim; float x[3] = {0.f}; char *e = getenv("BESIDE_CAM"); for (int i = 0; i < 3; i++) x[i] = strtof(e, &e); a.turn = x[0]; a.tilt = x[1]; a.deep = x[2]; a.roll = 0.f; all.n = 0; PUSH(own, all, ((Stand){a, 0., true})); }
    share(all.n, 1, threads, stand_some, &(Standing){o, g, all.p});
    // Another has to be plainly better than the one that was found.
    all.p[0].cost *= 0.85;
    for (size_t i = 1; i < all.n; i++) { const Stand x = all.p[i]; size_t j = i; for (; j && x.cost < all.p[j - 1].cost; j--) all.p[j] = all.p[j - 1]; all.p[j] = x; }
    for (size_t i = 0; i < all.n && out.n < 4; i++) {
        bool new_ = isfinite(all.p[i].cost) && (!is->hint.turn.is || fabsf(aim_wrap(all.p[i].aim.turn - is->hint.turn.x)) < 40.f);
        for (size_t k = 0; k < out.n; k++) new_ &= apart_(&out.p[k].aim, &all.p[i].aim);
        if (new_) PUSH(own, out, all.p[i]);
    }
    if (!out.n) PUSH(own, out, all.p[0]);
    return out;
}

// ---- the whole of it from one stand
/// Whether a change is one to speak of: it is large enough to be seen, what it moves was off by more than a cut is and is not any more, or, where the camera made up for most of it,
/// all of it lies plainly better.
static bool enough(const BesideModel *o, const BesideChange *w, float by, double cost, double before, float was, float is) {
    const float size = fabsf(by), least_ = w->kind == SIDE_MOVED ? 0.008f * o->reach : w->kind == SIDE_TURNED ? 0.025f : w->kind == SIDE_BENT ? 0.012f : w->kind == SIDE_SLID ? 0.015f : 0.025f;
    const double now = cost * (double)w->price * (size > 0.5f && w->kind != SIDE_MOVED ? 1.5 : 1.);
    if (size < least_ || now > 0.88 * before) return false;
    return (was > 1.4f && is < 0.75f * was) || (before - now > 0.07 && now < 0.72 * before && is < 0.9f * was);
}
/// `without`: of each change what it costs when the cameras have to make up for it, and where the first of them stands then.
typedef struct { State s; double cost, worth, without[CHANGES + 1]; AimCam then[CHANGES + 1]; float off; Flags seen; V3 right[SHOTS], back; } Solved;
static Solved solved(Mem *m, const BesideModel *o, Ground *g, size_t n, State s, unsigned threads) {
    Solved out = {0};
    Mem own;
    mem_open(&own);
    V3 back[SHOTS];
    for (size_t i = 0; i < n; i++) { const SeeCam c = cam_of(&g[i], &s.aim[i]); SPOT(back, i) = c.eye.back; SPOT(out.right, i) = c.eye.right; }
    out.back = back[0];
    const Case c = {o, g, n};
    SIZED(m, out.seen, o->pieces.n);
    FILL(out.seen, 0);
    tones(&c, &s, g, &out.seen);
    const BesideChanges all = beside_ways(&own, o, back, n);
    BesideRide *rides = mem_grow(m, NULL, &(size_t){0}, all.n + 1, sizeof *rides);
    for (size_t i = 0; i < all.n; i++) rides[i] = beside_ride(m, o, &all.p[i]);
    float off = 0.f;
    double cost = downhill(&own, &c, &s, CLOSE_LOOSE, 16, &off);
    for (int round_ = 0; round_ < CHANGES; round_++) {
        Mem step;
        mem_open(&step);
        tones(&c, &s, g, &out.seen);
        const Off_ l = look(&step, &c, &s, CLOSE_LOOSE, true);
        cost = l.cost;
        if (getenv("BESIDE_LOUD")) {
            double in = 0., out_ = 0., dead = 0.; int ni = 0, nb = 0;
            for (size_t i = 0; i < l.rows.n; i++) { const Row *r = &l.rows.p[i]; if (r->dead) continue; const double x = (double)(r->w * r->r * r->r); if (r->inner) { in += x; ni++; nb += fabsf(r->r) > 3.f; } else out_ += x; }
            dead = l.cost - in - out_;
            FILE *f = fopen(getenv("BESIDE_LOUD"), "a"); fprintf(f, "%d . cost %.3f outline %.3f inner %.3f (%d, far %d) none %.3f cam %.1f %.1f %.1f %.2f\n", round_, cost, out_, in, ni, nb, dead, (double)s.aim[0].turn, (double)s.aim[0].tilt, (double)s.aim[0].roll, (double)s.aim[0].deep); fclose(f);
        }
        const Guesses few = likely(&step, &c, &s, &all, rides, &l.rows);
        Tried *best = mem_grow(&step, NULL, &(size_t){0}, TRIED, sizeof *best);
        const size_t n_ = tried(&step, &c, &s, &all, rides, &few, threads, best);
        bool on = n_ > 0;
        FILE *loud = getenv("BESIDE_LOUD") ? fopen(getenv("BESIDE_LOUD"), "a") : NULL;
        for (size_t i = 0; i < n_ && (!i || loud); i++) {
            const BesideChange *w = &all.p[best[i].of];
            float k, px;
            const float was = off_there(&c, &s, w, &rides[best[i].of], &k, &px), is = off_there(&c, &best[i].to, w, &rides[best[i].of], &k, &px);
            if (!i) on = enough(o, w, best->to.by[s.n], best->cost, cost, was, is) && k > 8.f && px * fabsf(best->to.by[s.n]) > 1.6f;
            if (loud) { BesideFault f = {0}; beside_say(&step, o, w, best[i].to.by[s.n], out.right, 2.f * o->reach, &f); fprintf(loud, "%d%s [%.0f %.0f %.2f] cost %.3f -> %.3f there %.2f -> %.2f (%.0f) off %.4f | %s\n", round_, on && !i ? "*" : " ", (double)s.aim[0].turn, (double)s.aim[0].tilt, (double)s.aim[0].deep, cost, best[i].cost, (double)was, (double)is, (double)k, (double)best[i].off, f.text); }
        }
        if (loud) fclose(loud);
        if (on) { s = best->to; cost = best->cost; off = best->off; }
        mem_close(&step);
        if (!on) break;
    }
    if (getenv("NOISE_DUMP")) for (int q = 0; q < 10; q++) {
        State t = s; t.aim[0].turn += 0.02f * (float)q;
        Mem x; mem_open(&x);
        const Off_ l = look(&x, &c, &t, CLOSE_LOOSE, true);
        FILE *f = fopen(getenv("NOISE_DUMP"), "a"); fprintf(f, "Q %zu %d %.4f\n", s.n, q, l.cost);
        for (size_t i = 0; i < l.rows.n; i++) { const Row *r = &l.rows.p[i]; const double v = (double)(r->w * r->r * r->r); if (v > 0.002) fprintf(f, "%c %.4f r %.1f w %.5f at %.3f %.3f %.3f\n", r->dead ? 'd' : r->inner ? 'i' : 'o', v, (double)r->r, (double)r->w, (double)r->at.c[0], (double)r->at.c[1], (double)r->at.c[2]); }
        fclose(f); mem_close(&x);
    }
    // Each asked once more whether it is needed, now that all are there.
    if (s.n) cost = downhill(&own, &c, &s, CLOSE_LOOSE, 24, &off);
    for (size_t k = s.n; k-- > 0;) {
        State less = s;
        less.n--;
        for (size_t i = k; i < less.n; i++) { less.what[i] = less.what[i + 1]; less.ride[i] = less.ride[i + 1]; less.by[i] = less.by[i + 1]; }
        float o_;
        const double without = downhill(&own, &c, &less, CLOSE_LOOSE, 16, &o_);
        SPOT(out.without, k) = without;
        SPOT(out.then, k) = less.aim[0];
        if (s.n < 2 || cost <= 0.88 * without) continue;
        s = less; cost = without; off = o_;
        for (size_t i = k; i < s.n; i++) { out.without[i] = out.without[i + 1]; out.then[i] = out.then[i + 1]; }
    }
    out.s = s; out.cost = cost; out.off = off;
    // The fewer changes, the likelier.
    out.worth = (cost + 0.1) * pow(1.15, (double)s.n);
    for (size_t k = 0; k < s.n; k++) out.worth *= (double)s.what[k].price * (1. + 1.5 * most(fabs((double)SPOT(s.by, k)) / (s.what[k].kind == SIDE_MOVED ? 2. * (double)o->reach : 1.) - 0.33, 0.));
    mem_close(&own);
    return out;
}
/// Whether two changes say the same of a part: which of several words for larger it is does not matter.
static bool alike_(const BesideChange *x, float a, const BesideChange *y, float b) {
    const bool sizes = x->kind <= SIDE_KNOT && y->kind <= SIDE_KNOT;
    if (x->thing != y->thing || !(a * b > 0.f) || (!sizes && x->kind != y->kind)) return false;
    if (!sizes && x->kind != SIDE_SLID && fabsf(dot(x->way, y->way)) < 0.7f) return false;
    return fabsf(a - b) < 0.45f * mostf(fabsf(a), fabsf(b));
}
/// What of one is said by the other too.
static size_t both(const Solved *a, const Solved *b, bool *in) {
    size_t n = 0;
    for (size_t i = 0; i < a->s.n; i++) {
        SPOT(in, i) = false;
        for (size_t k = 0; k < b->s.n; k++) in[i] |= alike_(&SPOT(a->s.what, i), SPOT(a->s.by, i), &SPOT(b->s.what, k), SPOT(b->s.by, k));
        n += in[i];
    }
    return n;
}

/// What else would look the same on one photograph, or NULL.
static const char *guessed(Mem *m, const BesideModel *o, const BesideChange *w, float by, const Solved *of, size_t k) {
    const AimCam *a = &SPOT(of->then, k), *is = &of->s.aim[0];
    const V3 back = of->back;
    if (of->without[k] < 2.2 * of->cost + 0.1 && (fabsf(aim_wrap(a->turn - is->turn)) > 2.5f || fabsf(a->tilt - is->tilt) > 2.5f)) return ask_say(m, "a camera at turn %.0f, tilt %.0f instead of turn %.0f, tilt %.0f would show nearly the same without that: a second photograph from the side tells", (double)aim_wrap(a->turn), (double)a->tilt, (double)aim_wrap(is->turn), (double)is->tilt);
    if (w->kind == SIDE_WHOLE) return NULL;
    const BesideThing *t = &AT(o->things, w->thing);
    const BesidePiece *p = &AT(o->pieces, AT(t->of, 0));
    // As long as it is, a rod that leans to the camera or away from it looks shorter.
    if (w->kind == SIDE_SIZED && w->axes == 1 && by < 0.f && p->half[0] > 2.5f * mostf(p->half[1], p->half[2]) && o->things.n > 1 && !(p->low && p->high))
        return ask_say(m, "it may as well be right and lean %.0f\u00b0 towards the camera or away from it there", (double)(acosf(withinf(1.f + by, 0.f, 1.f)) * 57.29578f));
    if ((w->kind == SIDE_MOVED || w->kind == SIDE_BENT) && fabsf(dot(w->way, back)) > 0.6f) return "it goes mostly towards the camera: how far is a guess";
    if (w->kind == SIDE_SIZED) for (int i = 0; i < 3; i++) if (w->axes == 1 << i && fabsf(dot(p->ax[i], back)) > 0.7f) return "it is seen nearly end on: how far it goes is a guess";
    return NULL;
}
BesideForm beside_form(Mem *m, const BodyOf *b, const Mesh *mesh, BesideShot *shots, size_t n, unsigned threads) {
    BesideForm out = {0};
    Mem own;
    mem_open(&own);
    const BesideModel o = beside_model(&own, b, mesh, threads);
    if (n > SHOTS) n = SHOTS;
    if (!o.things.n || !n) { mem_close(&own); return out; }
    Ground *g = mem_grow(&own, NULL, &(size_t){0}, n, sizeof *g);
    const float side = 2.f * o.reach;
    Stands from[SHOTS];
    State s = {0};
    for (size_t i = 0; i < n; i++) { g[i] = ground_of(&own, &shots[i], &o, threads); SPOT(from, i) = stands(&own, &o, &g[i], b, mesh, threads); shots[i].cam.aim = s.aim[i] = from[i].p[0].aim; }
    Solved best = {0};
    if (n == 1) {
        // From each place that is nearly as likely: what is wrong with the model may be all that speaks for another.
        Solved all[4];
        size_t many = 0, top = 0;
        for (size_t i = 0; i < from->n && i < 4; i++) {
            if (i && from->p[i].cost > 3. * from->p[0].cost + 2.) break;
            shots->cam.aim = s.aim[0] = from->p[i].aim;
            all[many] = solved(&own, &o, g, 1, s, threads);
            if (all[many].worth < 0.93 * all[top].worth) top = many;
            many++;
        }
        best = all[top];
        shots->is = shots->twin = false;
        bool open = false;
        size_t second = SIZE_MAX;
        for (size_t i = 0; i < many; i++) {
            if (i == top || all[i].worth > 1.3 * best.worth) continue;
            // A few degrees are no other side.
            if (fabsf(aim_wrap(all[i].s.aim[0].turn - best.s.aim[0].turn)) <= 25.f) continue;
            shots->is = true;
            shots->other = shots->cam;
            shots->other.aim = all[i].s.aim[0];
            second = i;
            // Said is what holds from either place.
            bool in[CHANGES + 1];
            const size_t many_ = both(&best, &all[i], in);
            shots->twin = many_ == best.s.n && many_ == all[i].s.n;
            if (!many_ && best.s.n + all[i].s.n) { open = true; continue; }
            size_t left = 0;
            for (size_t c = 0; c < best.s.n; c++) if (SPOT(in, c)) { best.s.what[left] = best.s.what[c]; best.s.ride[left] = best.s.ride[c]; best.without[left] = best.without[c]; best.then[left] = best.then[c]; best.s.by[left++] = best.s.by[c]; }
            best.s.n = left;
        }
        shots->open = best.off > 0.007f || (shots->open && open);
        // Nor is anything made of what still lies badly with it.
        shots->open |= best.s.n && best.cost > 2.2;
        // Twice as long as there, or half: then it is not that part but the cut, or another thing.
        for (size_t i = 0; i < best.s.n; i++) shots->open |= best.s.what[i].kind != SIDE_MOVED && best.s.what[i].kind != SIDE_TURNED && (best.s.by[i] < -0.47f || best.s.by[i] > 0.8f);
        // What would be wrong from the one, and from the other.
        if (shots->open && best.off <= 0.007f && second < many) for (int k = 0; k < 2; k++) {
            const Solved *x = k ? &all[second] : &best;
            const char *line = ask_say(m, "if it is taken from turn %.0f, tilt %.0f:", (double)aim_wrap(x->s.aim[0].turn), (double)x->s.aim[0].tilt);
            for (size_t i = 0; i < x->s.n; i++) { BesideFault f = {0}; beside_say(m, &o, &x->s.what[i], x->s.by[i], x->right, side, &f); line = ask_say(m, "%s%s %s", line, i ? ";" : "", f.text); }
            PUSH(m, out.either, x->s.n ? line : ask_say(m, "%s nothing of its form is wrong", line));
        }
    } else {
        for (size_t i = 0; i < n; i++) shots[i].open = shots[i].is = shots[i].twin = false;
        best = solved(&own, &o, g, n, s, threads);
    }
    for (size_t i = 0; i < n; i++) { shots[i].cam.aim = best.s.aim[i]; shots[i].cam.aim.turn = aim_wrap(best.s.aim[i].turn); }
    s = best.s;
    // ---- what was found, the largest first
    const Case c = {&o, g, n};
    const Off_ end = look(&own, &c, &s, CLOSE_LOOSE, true);
    for (size_t k = 0; k < s.n && !(n == 1 && shots->open); k++) {
        BesideFault f = {0};
        float most_ = -1.f;
        for (size_t i = 0; i < end.rows.n; i++) {
            const Row *r = &end.rows.p[i];
            if (r->dead) continue;
            const float px = fabsf(s.by[k] * dot(r->g, beside_goes(&o, &s.what[k], s.ride[k], r->piece, r->at, r->way)));
            if (px > most_ && AT(s.ride[k]->rides, r->piece) == 0) { most_ = px; f.at = r->at; f.off = px * r->metre; f.shot = r->shot; }
        }
        beside_say(m, &o, &s.what[k], s.by[k], &SPOT(best.right, f.shot), side, &f);
        if (n == 1 && !shots->held) f.guess = guessed(m, &o, &s.what[k], s.by[k], &best, k);
        PUSH(m, out.all, f);
        for (size_t j = out.all.n - 1; j && f.off > out.all.p[j - 1].off; j--) { out.all.p[j] = out.all.p[j - 1]; out.all.p[j - 1] = f; }
    }
    for (size_t i = 0; i < o.pieces.n; i++) {
        if (best.seen.p[i] || o.pieces.p[i].thing == UINT32_MAX) continue;
        const char *name = AT(b->parts, o.pieces.p[i].part).name;
        bool is = false;
        for (size_t j = 0; j < out.unseen.n; j++) is |= !strcmp(out.unseen.p[j], name);
        for (size_t j = 0; j < o.pieces.n; j++) is |= best.seen.p[j] && o.pieces.p[j].part == o.pieces.p[i].part;
        if (!is) PUSH(m, out.unseen, name);
    }
    out.is = best.off * side;
    out.lies = best.off < 0.0035f;
    if (out.all.n) {
        const Mesh then = changed(&own, &o, &s);
        SIZED(m, out.then.at, then.at.n);
        copy(out.then.at.p, then.at.p, then.at.n * sizeof *out.then.at.p);
        SIZED(m, out.then.corners, then.corners.n);
        copy(out.then.corners.p, then.corners.p, then.corners.n * sizeof *out.then.corners.p);
        SIZED(m, out.then.from, then.from.n);
        copy(out.then.from.p, then.from.p, then.from.n * sizeof *out.then.from.p);
        SIZED(m, out.from, o.from.n);
        copy(out.from.p, o.from.p, o.from.n * sizeof *out.from.p);
    }
    mem_close(&own);
    return out;
}
