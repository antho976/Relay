// See beside.h. The model laid on its photographs: cameras and a few changes of its parts together, downhill by least squares over how far outlines are apart and, within them, the
// borders between its parts. One change after another, always the one after which most of what was off is gone.
#include "beside/in.h"
#include "review/aim.h"

enum { N = 7, SHOTS = 6, CHANGES = 6, D = N * SHOTS + CHANGES + 1, LONG_SIDE = 620, TRIED = 40 };
static float sq(float x) { return x * x; }

/// A photograph made ready: its outline, its colours, and what colour each piece mostly has there.
/// `sharp`: of each pixel of its outline whether the picture itself has an edge there, 0 to 1: a shadow's end that was taken for the subject's has none.
/// `fine`: how far out from the middle of that pixel the edge is; `near`: of each pixel of the picture which one of the outline is nearest;
/// `doubt`: where the cut may be wrong.
typedef struct { const BesideShot *is; size_t w, h; float side; PhotoEdge goal; V3s lab, tone; Flags toned; Ids part; Floats sharp, fine, dusk; Ids near; Flags doubt; } Ground;
typedef struct { size_t n; BesideChange what[CHANGES + 1]; const BesideRide *ride[CHANGES + 1]; float by[CHANGES + 1]; AimCam aim[SHOTS]; } State;
/// One thing that is off: by `r` pixels, with weight `w`; `jc`: how that goes with each number of its camera, `g`: with where the place is; `at`: that place before any change.
typedef struct { float r, w, jc[N]; V3 g, at, way; uint32_t piece; uint8_t shot; bool inner, dead; float metre; } Row;
LIST(Row, Rows);
/// `near`: how much of both outlines lies within a hundredth and a half of the subject's size of the other.
typedef struct { Rows rows; double cost; float off, near; bool is; } Off_;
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
        for (size_t c = 0; c < s->n; c++) to = add(to, differ_gone(o, &SPOT(s->what, c), s->ride[c], AT(o->piece, i), p, w, s->by[c]));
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
float differ_plain(const ApartGround *g, const PhotoEdge *e, V2 at, float r) {
    const Ground x = {.w = g->w, .h = g->h, .lab = g->want.lab};
    size_t all = 0, has = 0;
    for (size_t i = 0; i < e->line.n; i++) {
        const uint32_t p = e->line.p[i];
        const V2 n = AT(e->way, i), q = {{(float)(p % g->w) + 0.5f + 0.5f * n.c[0], (float)(p / g->w) + 0.5f + 0.5f * n.c[1]}};
        if (hypotf(q.c[0] - at.c[0], q.c[1] - at.c[1]) > r) continue;
        float by = 0.f;
        all++;
        has += edge_at(&x, q, n, &by) > PLAIN && fabsf(by) < 2.6f;
    }
    return all ? (float)has / (float)all : 0.f;
}
void differ_mend(ApartGround *g, const Flags *then) {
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
static bool soft_at(const BesideModel *o, const Mesh *k, uint32_t t) { return t != SEE_NONE && AT(o->soft, AT(o->piece, AT(k->corners, (size_t)t * 3))); }
/// One look at all photographs: what is off, and what it costs. `loose`: from how many hundredths of the subject on something is taken for another thing.
static Off_ look(Mem *own, const Case *c, const State *s, float loose, bool rows) {
    enum { OUTLINE = 900, WITHIN = 420 };
    Off_ o = {.is = true};
    const BesideModel *b = c->o;
    const Mesh k = changed(own, b, s);
    double sum = 0., close = 0., all_ = 0.;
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
                if (soft_at(b, &k, AT(seen.tri, AT(rim.line, to)))) continue;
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
                // Across the line it may be near though all of a part is missing there: how far it is says that.
                const float gap = side ? mostf(fabsf(r.r), hypotf(at.c[0] - (float)(g->goal.line.p[i] % w) - 0.5f, at.c[1] - (float)(g->goal.line.p[i] / w) - 0.5f) - 2.f) : fabsf(r.r);
                // By how much it is the picture's own edge that is gone by: more and more, never at once, or nothing goes downhill there.
                const bool dim = !side && AT(g->doubt, place((double)withinf(at.c[1], 0.f, (float)h - 1.f)) * w + place((double)withinf(at.c[0], 0.f, (float)w - 1.f)));
                float trust = dim ? 1.f : withinf(fabsf(r.r) - 1.f, 0.f, 1.f), its = 0.f;
                // Of what sticks out of the model there only what may be a shadow is let go for it: else the model lacks something.
                if (side && !AT(rim.on, g->goal.line.p[i])) trust *= AT(g->dusk, i);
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
                all_ += (double)r.w;
                close += trust > 0.5f && fabsf(its) < 2.f ? (double)r.w : gap < 0.015f * g->side ? (double)r.w : 0.;
                const uint32_t t = AT(seen.tri, AT(rim.line, to));
                for (int half = 0; half < 2; half++) {
                    // What goes from the cut to an edge of the picture's own is counted from that edge already.
                    Row x = r;
                    x.w = (half ? trust : dim ? 0.02f : 1.f - trust) * r.w;
                    if (!(x.w > 0.f) || (half && side)) continue;
                    if (half) { x.r = its; way = out; }
                    o.cost += (double)(x.w * x.r * x.r / (1.f + x.r * x.r / l2));
                    sum += (double)(x.w * leastf(half ? fabsf(x.r) : gap, 0.2f * g->side) / g->side);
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
            const uint32_t r_ = PIECE(i + 1), d_ = PIECE(i + w), lf_ = PIECE(i - 1), u_ = PIECE(i - w);
#define OTHER(to, j) ((to) != a && (to) != UINT32_MAX && !AT(b->soft, to) && seen.z.p[i] <= seen.z.p[j])
            if (AT(b->soft, a)) continue;
            if (OTHER(r_, i + 1) || OTHER(d_, i + w) || OTHER(lf_, i - 1) || OTHER(u_, i - w)) PUSH(own, line, (uint32_t)i);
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
    // What an outline hardly tells is not made up: straight, by a common lens, about as it was found. Several photographs were found to be by one lens, or by lenses of their own: that holds.
    for (size_t q = 0; q < c->n; q++) {
        const Ground *g = &c->shots[q];
        const AimCam *a = &SPOT(s->aim, q), *z = &g->is->cam.aim;
        const float hard = sq((g->is->held ? 1.f : 0.0012f) * (float)g->h) / (float)c->n;
        const float off[N] = {aim_wrap(a->turn - z->turn) / 20.f, (a->tilt - z->tilt) / 20.f, (a->roll - z->roll) / 20.f, (a->deep - z->deep) / 0.2f, logf(a->size / z->size), (a->at[0] - z->at[0]) / g->is->cam.reach, (a->at[1] - z->at[1]) / g->is->cam.reach};
        for (int i = 0; i < N; i++) {
            if (i > 3 && !g->is->held) break;
            Row r = {.shot = (uint8_t)q, .w = hard * (i == 3 ? c->n > 1 ? 40.f : 0.5f : 1.f), .r = off[i], .dead = true};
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
    o.near = (float)(close / most(all_, 1e-9));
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
        if (!r->dead) for (size_t k = 0; k < s->n; k++) { SPOT(j, many) = (double)dot(r->g, differ_goes(c->o, &s->what[k], s->ride[k], r->piece, r->at, r->way)); SPOT(at, many++) = N * (int)c->n + (int)k; }
        for (int x = 0; x < many; x++) { SPOT(o->b, at[x]) -= w * j[x] * (double)r->r; for (int y = 0; y < many; y++) SPOT(o->a[at[x]], at[y]) += w * j[x] * j[y]; }
    }
    for (int i = 0; i < n; i++) o->a[i][i] += 1e-9;
    // Things in a row turned away look as if they stood closer: of the two it is that.
    for (size_t k = 0; k < s->n; k++) if (s->what[k].kind == SIDE_APART) for (size_t q = 0; q < c->n; q++) o->a[N * (int)q][N * (int)q] *= 1e4;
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
            const double g = (double)dot(r->g, differ_goes(c->o, w, &rides[q], r->piece, r->at, r->way)), much = (double)weight(c, r, FAR_LOOSE) * g;
            if (g == 0.) continue;
            kk += much * g;
            b -= much * (double)r->r;
            for (int k = 0; k < N; k++) ab[N * r->shot + k] += much * (double)r->jc[k];
            for (size_t k = 0; k < s->n; k++) ab[N * (int)c->n + (int)k] += much * (double)dot(r->g, differ_goes(c->o, &s->what[k], s->ride[k], r->piece, r->at, r->way));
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
    for (size_t i = 0; i < l.rows.n; i++) { const Row *r = &l.rows.p[i]; g.p[i] = r->dead ? 0.f : fabsf(dot(r->g, differ_goes(c->o, w, ride, r->piece, r->at, r->way))); most_ = mostf(most_, g.p[i]); }
    for (size_t i = 0; i < l.rows.n; i++) if (g.p[i] > 0.4f * most_) { sum += leastf(sq(l.rows.p[i].r), 900.f); n += 1.f; }
    mem_close(&own);
    *many = n;
    *px = most_;
    return sqrtf(sum / mostf(n, 1.f));
}

/// Of two states of the model what each has drawn on a photograph that the other has not, its outline and the borders of its pieces: how much of that lies on an edge of the picture's own.
/// `many`: how many pixels of the first tell it. What is only the end of a cut, a glow, a shadow, a dark place before the dark, has no such edge.
static void borne(const Case *c, const State *a, const State *b, size_t shot, float has[2], float many[2]) {
    Mem own;
    mem_open(&own);
    const Ground *g = &c->shots[shot];
    const size_t w = g->w, h = g->h;
    const SeeCam cam = cam_of(g, &SPOT(a->aim, shot));
    Ids of[2] = {{0}, {0}};
    Flags line[2] = {{0}, {0}};
    Floats far[2];
    Ids at[2];
    for (int k = 0; k < 2; k++) {
        const Mesh mesh = changed(&own, c->o, k ? b : a);
        const SeeSeen seen = see_seen(&own, &mesh, &cam, (size_t[2]){w, h}, NULL, 1);
        SIZED(&own, of[k], w * h);
        SIZED(&own, line[k], w * h);
        FILL(line[k], 0);
        for (size_t i = 0; i < w * h; i++) of[k].p[i] = AT(seen.tri, i) == SEE_NONE ? UINT32_MAX : AT(c->o->piece, AT(mesh.corners, (size_t)seen.tri.p[i] * 3));
        for (size_t y = 6; y + 6 < h; y++) for (size_t x = 6; x + 6 < w; x++) {
            const size_t i = y * w + x;
            const uint32_t l = of[k].p[i];
            if (l == UINT32_MAX || AT(c->o->soft, l)) continue;
            line[k].p[i] = of[k].p[i + 1] != l || of[k].p[i - 1] != l || of[k].p[i + w] != l || of[k].p[i - w] != l;
        }
        subject_far(&own, line[k].p, w, h, 1, &far[k], &at[k]);
    }
    for (int k = 0; k < 2; k++) {
        size_t on = 0, all = 0;
        for (size_t y = 6; y + 6 < h; y++) for (size_t x = 6; x + 6 < w; x++) {
            const size_t i = y * w + x;
            if (!line[k].p[i] || far[1 - k].p[i] < 2.f) continue;
            float nx = 0.f, ny = 0.f, by = 0.f;
            for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) if (of[k].p[(size_t)((int64_t)i + dy * (int64_t)w + dx)] != of[k].p[i]) { nx += (float)dx; ny += (float)dy; }
            const float l = hypotf(nx, ny);
            if (!(l > 1.f)) continue;
            const V2 n = {{nx / l, ny / l}}, p = {{(float)x + 0.5f + 0.5f * n.c[0], (float)y + 0.5f + 0.5f * n.c[1]}};
            all++;
            on += edge_at(g, p, n, &by) > 1.5f * PLAIN && fabsf(by) < 2.3f;
        }
        has[k] = all ? (float)on / (float)all : 0.f;
        many[k] = (float)all;
    }
    mem_close(&own);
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
    SIZED(m, g.lab, px.n);
    subject_labs(px.p, px.n, threads, g.lab.p);
    SIZED(m, g.sharp, g.goal.line.n);
    SIZED(m, g.fine, g.goal.line.n);
    SIZED(m, g.dusk, g.goal.line.n);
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
        // Whether what lies inside there may be the ground out of the light: as it is outside, only darker, or bluer too, or with some of the colour of what stands in it.
        V3 at[2];
        for (int q = 0; q < 2; q++) {
            const float d = q ? 4.5f : -4.f, x = withinf((float)(p % g.w) + 0.5f + d * n.c[0], 0.f, (float)g.w - 1.f), y = withinf((float)(p / g.w) + 0.5f + d * n.c[1], 0.f, (float)g.h - 1.f);
            at[q] = AT(g.lab, place((double)y) * g.w + place((double)x));
        }
        const float dim = at[0].c[0] / mostf(at[1].c[0], 0.05f), red = at[0].c[1] - at[1].c[1] * dim, blue = at[0].c[2] - at[1].c[2] * dim;
        g.dusk.p[i] = dim < 1.02f && fabsf(red) < 0.05f && blue < 0.055f && blue > -0.08f ? 1.f : 0.f;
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
/// `apart`: it is one only if the model's things stand otherwise far from each other than there, by about this share; 0: as they are.
typedef struct { AimCam aim; double cost; bool first; float apart; } Stand;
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
    PUSH(own, all, ((Stand){is->cam.aim, 0., true, 0.f}));
    if (!is->held) {
        const AimShape shape = aim_shape(own, b, s);
        const AimFounds few = aim_ways(own, &shape, is->cut, &NONE, is->hint, threads);
        if (is->is) PUSH(own, all, ((Stand){is->other.aim, 0., false, 0.f}));
        for (size_t i = 0; i < few.n && i < 8; i++) PUSH(own, all, ((Stand){few.p[i].a, 0., false, 0.f}));
        // From behind the outline is the mirrored one; and an outline hardly tells how far from above it is.
        for (size_t i = 0, n = all.n < 6 ? all.n : 6; i < n; i++) {
            AimCam a = all.p[i].aim;
            a.turn = aim_wrap(180.f - a.turn);
            a.roll = -a.roll;
            if (!is->hint.turn.is) PUSH(own, all, ((Stand){a, 0., false, 0.f}));
        }
        if (!is->hint.tilt.is) for (int k = 0; k < 3; k++) { AimCam a = is->cam.aim; a.tilt = 5.f + 12.f * (float)k; a.roll = 0.f; a.deep = withinf(a.deep, 0.08f, 0.3f); PUSH(own, all, ((Stand){a, 0., false, 0.f})); }
        // Straight from the side it is about seen from: what somebody holds up to a camera.
        if (!is->hint.turn.is && !is->hint.tilt.is) for (int k = 0; k < 2; k++) { AimCam a = is->cam.aim; a.turn = aim_wrap(roundf(a.turn / 90.f) * 90.f + (k ? 180.f : 0.f)); a.tilt = 6.f; a.roll = 0.f; a.deep = 0.18f; PUSH(own, all, ((Stand){a, 0., false, 0.f})); }
        // By a lens that somebody has.
        for (size_t i = 1; i < all.n; i++) all.p[i].aim.deep = withinf(all.p[i].aim.deep, 0.05f, 0.45f);
    }
    share(all.n, 1, threads, stand_some, &(Standing){o, g, all.p});
    // Another has to be plainly better than the one that was found.
    all.p[0].cost *= 0.85;
    for (size_t i = 1; i < all.n; i++) { const Stand x = all.p[i]; size_t j = i; for (; j && x.cost < all.p[j - 1].cost; j--) all.p[j] = all.p[j - 1]; all.p[j] = x; }
    for (size_t i = 0; i < all.n && out.n < 4; i++) {
        bool new_ = isfinite(all.p[i].cost) && (!is->hint.turn.is || fabsf(aim_wrap(all.p[i].aim.turn - is->hint.turn.x)) < 40.f);
        for (size_t k = 0; k < out.n; k++) new_ &= apart_(&out.p[k].aim, &all.p[i].aim);
        if (new_) PUSH(own, out, all.p[i]);
    }
    // Barrels in a row that stand wider apart than there look as if they were seen aslant: straight from the front is asked too.
    if (!is->held && !is->hint.turn.is && differ_lots(own, o) > 2) {
        Stand x = {.aim = is->cam.aim};
        bool new_ = true;
        // Seen aslant they are as much closer together.
        x.apart = leastf(fabsf(cosf(x.aim.turn * 0.0174533f)) - 1.f, -0.03f);
        x.aim.turn = roundf(aim_wrap(x.aim.turn) / 180.f) * 180.f;
        for (size_t k = 0; k < out.n; k++) new_ &= apart_(&out.p[k].aim, &x.aim);
        for (int k = 0; k < 2 && new_; k++) {
            Stand y = x;
            y.aim.turn = k ? 180.f : 0.f;
            y.cost = out.p[0].cost;
            // The front has room always; the back only where there is some.
            if (out.n < 5) PUSH(own, out, y);
        }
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
typedef struct { State s; double cost, worth, without[CHANGES + 1]; AimCam then[CHANGES + 1]; float off, near; Flags seen; V3 right[SHOTS], back; } Solved;
/// How much of what a change moves has to lie on the picture's own edges, and how much more than without it; and how much of the outlines has to lie close for a camera to be one:
/// no model is all right, and one that is wrong in places still stands where it stands; a little less will do where its side was said.
#define BORNE 0.6f
#define BORNE_MORE 0.15f
#define STANDS 0.8f
static Solved solved(Mem *m, const BesideModel *o, Ground *g, size_t n, State s, float apart, unsigned threads) {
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
    const BesideChanges all = differ_ways(&own, o, back, n);
    BesideRide *rides = mem_grow(m, NULL, &(size_t){0}, all.n + 1, sizeof *rides);
    for (size_t i = 0; i < all.n; i++) rides[i] = differ_ride(m, o, &all.p[i]);
    float off = 0.f;
    for (size_t i = 0; apart < 0.f && i < all.n && !s.n; i++) if (all.p[i].kind == SIDE_APART) { s.what[0] = all.p[i]; s.ride[0] = &rides[i]; s.by[0] = apart; s.n = 1; }
    if (s.n) downhill(&own, &c, &s, 2.f * FAR_LOOSE, 12, &off);
    double cost = downhill(&own, &c, &s, CLOSE_LOOSE, 16, &off);
    // With so little of it near no camera stands here, whatever were changed: to look for that would take longest where it tells nothing.
    const bool lost = n == 1 && look(&own, &c, &s, CLOSE_LOOSE, false).near < STANDS - 0.18f;
    for (int round_ = 0; round_ < CHANGES && !lost; round_++) {
        Mem step;
        mem_open(&step);
        tones(&c, &s, g, &out.seen);
        const Off_ l = look(&step, &c, &s, CLOSE_LOOSE, true);
        cost = l.cost;
        const Guesses few = likely(&step, &c, &s, &all, rides, &l.rows);
        Tried *best = mem_grow(&step, NULL, &(size_t){0}, TRIED, sizeof *best);
        const size_t n_ = tried(&step, &c, &s, &all, rides, &few, threads, best);
        bool on = n_ > 0;
        if (on) {
            const BesideChange *w = &all.p[best->of];
            float k, px;
            const float was = off_there(&c, &s, w, &rides[best->of], &k, &px), is = off_there(&c, &best->to, w, &rides[best->of], &k, &px);
            on = enough(o, w, best->to.by[s.n], best->cost, cost, was, is) && k > 8.f && px * fabsf(best->to.by[s.n]) > 1.6f;
        }
        if (on) { s = best->to; cost = best->cost; off = best->off; }
        mem_close(&step);
        if (!on) break;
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
    // Only what lies on the picture's own edges when it is changed, and does not as it is.
    size_t gone = 0;
    for (size_t k = s.n; k-- > 0;) {
        bool is = false;
        float has[2] = {0.f};
        for (size_t q = 0; q < n && !is; q++) {
            State less = s;
            float many[2];
            SPOT(less.by, k) = 0.f;
            borne(&c, &s, &less, q, has, many);
            is = many[0] > 12.f && has[0] > BORNE && has[0] > has[1] + BORNE_MORE;
        }
        const float by = SPOT(s.by, k);
        // So little is known of a real photograph's camera that a few hundredths are nothing. Twice as long as there, or half: then it is not that part but the cut, or another thing.
        if (SPOT(s.what, k).kind != SIDE_MOVED && s.what[k].kind != SIDE_TURNED) is &= by > -0.47f && by < 0.8f && (fabsf(by) > 0.055f || cost < 1.);
        // Or it takes most of what is off there away, and the picture's edges at least do not speak against it; on a model that is as good as this otherwise. How things in a row stand shows by all of them.
        if (!is && s.what[k].kind != SIDE_MOVED && s.what[k].kind != SIDE_TURNED && s.what[k].kind != SIDE_BENT) {
            State less = s;
            float rows = 0.f, px = 0.f;
            less.n--;
            for (size_t i = k; i < less.n; i++) { less.what[i] = SPOT(less.what, i + 1); less.ride[i] = less.ride[i + 1]; less.by[i] = less.by[i + 1]; }
            less.aim[0] = SPOT(out.then, k);
            const float was = off_there(&c, &less, &s.what[k], s.ride[k], &rows, &px), now = off_there(&c, &s, &s.what[k], s.ride[k], &rows, &px);
            const double less_ = cost / SPOT(out.without, k);
            is = n == 1 && rows >= 100.f && now < 0.8f * was && fabsf(by) < 0.35f && (s.what[k].kind == SIDE_APART ? less_ < 0.5 && fabsf(by) > 0.055f : less_ < 0.87 && cost < 16. && fabsf(by) > 0.08f && has[0] >= 0.4f && has[0] > has[1] - 0.015f);
        }
        if (is) continue;
        s.n--;
        gone++;
        for (size_t i = k; i < s.n; i++) { s.what[i] = SPOT(s.what, i + 1); s.ride[i] = s.ride[i + 1]; s.by[i] = s.by[i + 1]; SPOT(out.without, i) = SPOT(out.without, i + 1); SPOT(out.then, i) = SPOT(out.then, i + 1); }
    }
    if (gone) cost = downhill(&own, &c, &s, CLOSE_LOOSE, 16, &off);
    out.near = look(&own, &c, &s, CLOSE_LOOSE, false).near;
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
/// What of one is said by the other too: which, and how many.
typedef struct { bool is[CHANGES + 1]; } Both;
static size_t both(const Solved *a, const Solved *b, Both *in) {
    size_t n = 0;
    for (size_t i = 0; i < a->s.n; i++) {
        SPOT(in->is, i) = false;
        for (size_t k = 0; k < b->s.n; k++) SPOT(in->is, i) |= alike_(&SPOT(a->s.what, i), SPOT(a->s.by, i), &SPOT(b->s.what, k), SPOT(b->s.by, k));
        n += SPOT(in->is, i);
    }
    return n;
}

/// Whether the model is the same again when it is turned that far about its own upright axis, each place of the same stuff: a table from behind. Then from which side it was taken makes no difference.
static bool turned_same(Mem *m, const BodyOf *b, const BesideModel *o, float turn) {
    enum { N = 34 };
    const Mesh *s = &o->mesh;
    const float step = 0.05f * o->reach, cell = 2.4f * o->reach / (float)(N - 4), c = cosf(turn * 0.0174533f), n = sinf(turn * 0.0174533f);
    V3s at = {0};
    Ids stuff = {0}, in = {0};
    V3 mid = v3(0.f, 0.f, 0.f);
    for (size_t f = 0; f < o->from.n; f++) {
        const V3 p = AT(s->at, AT(s->corners, 3 * f)), x = sub(AT(s->at, AT(s->corners, 3 * f + 1)), p), y = sub(AT(s->at, AT(s->corners, 3 * f + 2)), p);
        const size_t many = 1 + (size_t)leastf(0.5f * len(cross(x, y)) / (step * step), 4000.f);
        const char *mat = AT(b->parts, AT(b->part, AT(o->from, f))).mat;
        uint32_t of = 5381;
        for (; mat && *mat; mat++) of = of * 33 ^ (uint8_t)*mat;
        for (size_t k = 0; k < many; k++) {
            float u = fmodf(0.5f + 0.754877666f * (float)k, 1.f), v = fmodf(0.5f + 0.569840291f * (float)k, 1.f);
            if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
            const V3 q = add(p, add(mul(x, u), mul(y, v)));
            PUSH(m, at, q);
            PUSH(m, stuff, 1u << (of & 31u));
        }
    }
    if (!at.n) return true;
    // Its lowest and highest places say where the boxes lie, the middle of all its skin where the axis is.
    float low = FLT_MAX;
    for (size_t i = 0; i < at.n; i++) { mid = add(mid, mul(at.p[i], 1.f / (float)at.n)); low = leastf(low, at.p[i].c[2]); }
    SIZED(m, in, (size_t)N * N * N);
    FILL(in, 0);
    size_t same = 0;
    for (int turned = 0; turned < 2; turned++) for (size_t i = 0; i < at.n; i++) {
        const V3 d = sub(at.p[i], mid);
        const float x = turned ? c * d.c[0] - n * d.c[1] : d.c[0], y = turned ? n * d.c[0] + c * d.c[1] : d.c[1];
        const int g[3] = {(int)floorf(x / cell) + N / 2, (int)floorf(y / cell) + N / 2, (int)floorf((at.p[i].c[2] - low) / cell) + 1};
        bool out = false;
        for (int k = 0; k < 3; k++) out |= g[k] < 1 || g[k] > N - 2;
        if (out) continue;
        if (turned) { same += (AT(in, ((size_t)g[2] * N + (size_t)g[1]) * N + (size_t)g[0]) & stuff.p[i]) != 0; continue; }
        for (int z = -1; z < 2; z++) for (int v = -1; v < 2; v++) for (int u = -1; u < 2; u++) AT(in, ((size_t)(g[2] + z) * N + (size_t)(g[1] + v)) * N + (size_t)(g[0] + u)) |= stuff.p[i];
    }
    return (float)same > 0.98f * (float)at.n;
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
static Mesh kept(Mem *m, Mesh a) {
    Mesh out = {0};
    SIZED(m, out.at, a.at.n);
    copy(out.at.p, a.at.p, a.at.n * sizeof *out.at.p);
    SIZED(m, out.corners, a.corners.n);
    copy(out.corners.p, a.corners.p, a.corners.n * sizeof *out.corners.p);
    SIZED(m, out.from, a.from.n);
    copy(out.from.p, a.from.p, a.from.n * sizeof *out.from.p);
    return out;
}
BesideForm differ_form(Mem *m, const BodyOf *b, const Mesh *mesh, BesideShot *shots, size_t n, unsigned threads) {
    BesideForm out = {0};
    Mem own;
    mem_open(&own);
    const BesideModel o = differ_model(&own, b, mesh, threads);
    if (n > SHOTS) n = SHOTS;
    if (!o.things.n || !n) { mem_close(&own); return out; }
    Ground *g = mem_grow(&own, NULL, &(size_t){0}, n, sizeof *g);
    const float side = 2.f * o.reach;
    Stands from[1] = {0};
    State s = {0};
    // Several stand as c/photo found them together, by one lens where they have one.
    for (size_t i = 0; i < n; i++) {
        g[i] = ground_of(&own, &shots[i], &o, threads);
        s.aim[i] = shots[i].cam.aim;
        if (n > 1) continue;
        *from = stands(&own, &o, g, b, mesh, threads);
        shots->cam.aim = s.aim[0] = from->p[0].aim;
    }
    Solved best = {0};
    if (n == 1) {
        // From each place that is nearly as likely: what is wrong with the model may be all that speaks for another.
        Solved all[6];
        float laid[6] = {0.f}, most_ = 0.f;
        bool front[6] = {false};
        size_t many = 0, top = 0;
        AimShape shape = aim_shape(&own, b, mesh);
        shape.mid = shots->cam.mid;
        shape.reach = shots->cam.reach;
        AimPlate plate = {0};
        if (shots->px && from->n > 1) plate = aim_plate(&own, shots->cut, shots->px, threads);
        for (size_t i = 0; i < from->n && i < 6; i++) {
            // Far worse to begin with is not looked at; where the first already lies well, neither is what is worse by half.
            if (i && !(from->p[i].apart < 0.f) && from->p[i].cost > (all[0].off < 0.002f ? 1.6 * from->p[0].cost + 1. : 3. * from->p[0].cost + 2.)) continue;
            shots->cam.aim = s.aim[0] = from->p[i].aim;
            front[many] = from->p[i].apart < 0.f;
            all[many] = solved(&own, &o, g, 1, s, from->p[i].apart, threads);
            // From two sides the outline may be the same: what colour lies where is not.
            laid[many] = plate.size[0] ? aim_inner(b, mesh, &shape, &all[many].s.aim[0], &plate, threads) : 0.f;
            many++;
        }
        for (size_t i = 0; i < many; i++) most_ = mostf(most_, SPOT(laid, i));
        // Hardly anything is photographed from a hundred metres away: another reading that needs no such lens comes first.
        bool row = false;
        for (size_t i = 0; i < many; i++) row |= front[i] && all[i].s.n && all[i].near > 0.95f;
        for (size_t i = 0; i < many; i++) if (!front[i]) all[i].worth *= row ? 1. + 1.5 * (double)withinf((0.08f - all[i].s.aim[0].deep) / 0.06f, 0.f, 1.f) : 1. + 0.8 * (double)withinf((0.05f - all[i].s.aim[0].deep) / 0.04f, 0.f, 1.f);
        for (size_t i = 0; i < many; i++) all[i].worth *= exp(4. * (double)mostf(most_ - laid[i] - 0.05f, 0.f));
        for (size_t i = 1; i < many; i++) if (all[i].worth < 0.93 * all[top].worth) top = i;
        best = all[top];
        shots->is = shots->twin = false;
        bool open = false, sides = false;
        size_t second = SIZE_MAX;
        for (size_t i = 0; i < many; i++) {
            if (i == top || all[i].worth > 1.3 * best.worth) continue;
            // How far apart things stand and from where they are seen are one reading, not two that have to agree.
            if (front[i] || front[top]) continue;
            // A few degrees are no other side.
            if (fabsf(aim_wrap(all[i].s.aim[0].turn - best.s.aim[0].turn)) <= 25.f) continue;
            shots->is = true;
            shots->other = shots->cam;
            shots->other.aim = all[i].s.aim[0];
            second = i;
            // Said is what holds from either place.
            Both in;
            const size_t many_ = both(&best, &all[i], &in);
            shots->twin = many_ == best.s.n && many_ == all[i].s.n;
            if (!many_ && best.s.n + all[i].s.n) { open = true; continue; }
            size_t left = 0;
            for (size_t c = 0; c < best.s.n; c++) if (SPOT(in.is, c)) { best.s.what[left] = best.s.what[c]; best.s.ride[left] = best.s.ride[c]; best.without[left] = best.without[c]; best.then[left] = best.then[c]; best.s.by[left++] = best.s.by[c]; }
            best.s.n = left;
        }
        for (size_t i = 0; i < many; i++) if (i != top && !all[i].s.n && all[i].near > best.near - 0.05f && all[i].worth < 2. * best.worth && out.others < 4) SPOT(out.also, out.others++) = all[i].s.aim[0];
        // An outline that is met only by and large is met from the other side of it as well: where the colours do not tell the sides apart either, nobody knows which.
        for (size_t i = 0; i < many && best.off > 0.004f; i++) if (i != top && all[i].near >= STANDS - 0.05f && all[i].worth < 1.65 * best.worth && fabsf(aim_wrap(all[i].s.aim[0].turn - best.s.aim[0].turn)) > 60.f && !turned_same(&own, b, &o, all[i].s.aim[0].turn - best.s.aim[0].turn)) { open = sides = shots->is = true; shots->other = shots->cam; shots->other.aim = all[i].s.aim[0]; second = i; break; }
        const bool no = shots->none = best.near < (shots->hint.turn.is ? STANDS - 0.1f : STANDS);
        shots->open = no || sides || (shots->open && open);
        // Barrels in a row that fit when seen aslant from far off fit from the front as well, with less room between them; nobody can tell, but a picture is mostly taken from the front.
        size_t row_ = SIZE_MAX;
        for (size_t i = 0; i < many && !shots->open && !front[top] && best.s.aim[0].deep < 0.05f; i++) if (front[i] && all[i].s.n && all[i].near > 0.95f && row_ == SIZE_MAX) row_ = i;
        // What would be wrong from the one, and from the other.
        const bool two = shots->open && !no && second < many && best.s.n + all[second].s.n;
        const Solved *from_[2] = {two ? &best : row_ < many ? &all[row_] : NULL, two ? &all[second] : NULL};
        for (int k = 0; k < 2 && from_[k]; k++) {
            const Solved *x = from_[k];
            const char *line = ask_say(m, "if it is taken from turn %.0f, tilt %.0f:", (double)(roundf(aim_wrap(x->s.aim[0].turn)) + 0.f), (double)(roundf(x->s.aim[0].tilt) + 0.f));
            for (size_t i = 0; i < x->s.n; i++) { BesideFault f = {0}; differ_say(m, &o, &x->s.what[i], x->s.by[i], x->right, side, &f); line = ask_say(m, "%s%s %s", line, i ? ";" : "", f.text); }
            PUSH(m, out.either, x->s.n ? line : ask_say(m, "%s nothing of its form is wrong", line));
        }
    } else {
        for (size_t i = 0; i < n; i++) shots[i].open = shots[i].is = shots[i].twin = shots[i].none = false;
        best = solved(&own, &o, g, n, s, 0.f, threads);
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
            const float px = fabsf(s.by[k] * dot(r->g, differ_goes(&o, &s.what[k], s.ride[k], r->piece, r->at, r->way)));
            if (px > most_ && (s.what[k].kind == SIDE_APART || AT(s.ride[k]->rides, r->piece) == 0)) { most_ = px; f.at = r->at; f.off = px * r->metre; f.shot = r->shot; }
        }
        differ_say(m, &o, &s.what[k], s.by[k], &SPOT(best.right, f.shot), side, &f);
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
    out.off = best.off;
    out.lies = best.off < 0.0035f;
    if (n == 1 && best.off > 0.0008f && differ_lots(&own, &o) > 2) for (int k = 0; k < 2; k++) out.tipped[k] = kept(m, differ_tipped(&own, &o, changed(&own, &o, &s), best.right[0], best.back, k ? 0.16f : -0.16f));
    if (out.all.n) {
        out.then = kept(m, changed(&own, &o, &s));
        SIZED(m, out.from, o.from.n);
        copy(out.from.p, o.from.p, o.from.n * sizeof *out.from.p);
    }
    mem_close(&own);
    return out;
}
