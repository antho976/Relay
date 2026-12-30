// The line between the lips, and skin cut open: there, and where a ball looks out of a closed face.
#include "mimic/in.h"
#include "bones/in.h"
#undef NOWHERE

#define MAY "mimic may"

float mimic_angle(const MimicMouth *k, V3 p, float *out) { const float x = p.c[0] - k->axis.c[0], y = k->axis.c[1] - p.c[1]; if (out) *out = sqrtf(x * x + y * y); return atan2f(x, y); }
float mimic_line(const MimicMouth *k, float angle, float *out) {
    const float x = mimic_01((angle - k->from) / mostf(k->to - k->from, 1e-6f)) * (float)(MIMIC_COLS - 1); size_t i = place((double)x); i = i < MIMIC_COLS - 1 ? i : MIMIC_COLS - 2;
    const float t = x - (float)i;
    if (out) *out = SPOT(k->out, i) + (SPOT(k->out, i + 1) - SPOT(k->out, i)) * t;
    return SPOT(k->z, i) + (SPOT(k->z, i + 1) - SPOT(k->z, i)) * t;
}
bool mimic_said(const MimicAsk *a, const char *name, size_t many, V3 *out) {
    for (size_t i = 0; i < a->said.n; i++) if (!strcmp(a->said.p[i].name, name) && a->said.p[i].at.n == many) { for (size_t k = 0; k < many; k++) out[k] = a->said.p[i].at.p[k]; return true; }
    return false;
}
Ids mimic_is(const MimicHead *h) { const Ids *l = open_ids(&h->f->mesh, LAYER, BY_POINT); if (!l) give_up("a face whose points say nothing"); return *l; }
void mimic_skin(Mem *m, MimicHead *h) {
    const Mesh *g = &h->f->mesh; const Ids is = mimic_is(h); Tri3s t = {0};
    for (size_t f = 0; f < faces_of(g); f++) if (AT(is, AT(g->corners, f * 3)) == IS_SKIN) PUSH(m, t, open_tri(g, f));
    h->skin = bvh_new(m, t, h->threads);
}

// ---- the valley between two corners
enum { ROWS = 113 };
/// How far out from the axis the skin lies at a height, from outside; 0 where one looks through.
float mimic_outer(const MimicHead *h, const MimicMouth *k, float angle, float z) {
    const V3 way = v3(sinf(angle), -cosf(angle), 0.f); const float far = 5.f * k->wide; Hit t;
    return bvh_ray(&h->skin, add(v3(k->axis.c[0], k->axis.c[1], z), mul(way, far)), mul(way, -1.f), far, &t) ? far - t.t : 0.f;
}
/// How deep a groove lies there. Against the way the skin leans on the whole: under a muzzle the lower lip lies far behind the upper one, and is a lip still.
static float valley(const float *o, int n, int i, int by) {
    float up = -FAR_OFF, low = -FAR_OFF; const int a = i + 2 * by < n ? i + 2 * by : n - 1, b = i > 2 * by ? i - 2 * by : 0; const float lean = o[a] > 0.f && o[b] > 0.f ? (o[a] - o[b]) / (float)(a - b) : 0.f;
    for (int k = 1; k <= by; k++) { if (i + k < n) up = mostf(up, o[i + k] - lean * (float)k); if (i - k >= 0) low = mostf(low, o[i - k] + lean * (float)k); }
    return mostf(leastf(up, low) - o[i], 0.f);
}
static void line_of(const MimicHead *h, MimicMouth *k, const V3 at[2]) {
    static _Thread_local float o[MIMIC_COLS][ROWS], v[MIMIC_COLS][ROWS], best[MIMIC_COLS][ROWS]; static _Thread_local int16_t was[MIMIC_COLS][ROWS];
    const float tall = 0.42f * k->wide, step = 2.f * tall / (float)(ROWS - 1), deep = 0.10f * k->wide; const int by = (int)(0.13f * k->wide / step); int at_ = 0; float sum = 0.f;
    #define CHORD(i) (at[0].c[2] + (at[1].c[2] - at[0].c[2]) * (float)(i) / (float)(MIMIC_COLS - 1))
    #define ANGLE(i) (k->from + (k->to - k->from) * (float)(i) / (float)(MIMIC_COLS - 1))
    for (int i = 0; i < MIMIC_COLS; i++) {
        for (int r = 0; r < ROWS; r++) o[i][r] = mimic_outer(h, k, ANGLE(i), CHORD(i) - tall + step * (float)r);
        for (int r = 0; r < ROWS; r++) {
            const float off = ((float)r / (float)(ROWS - 1) - 0.5f) * 2.f, edge = (float)(i < MIMIC_COLS - 1 - i ? i : MIMIC_COLS - 1 - i) / (float)(MIMIC_COLS / 2);
            // Near a corner the line is held to it.
            v[i][r] = withinf(valley(o[i], ROWS, r, by), 0.f, deep) / deep - off * off * (0.3f + 6.f * (1.f - mimic_soft(edge / 0.25f)));
        }
    }
    for (int i = 0; i < MIMIC_COLS; i++) for (int r = 0; r < ROWS; r++) {
        float top = i ? -FAR_OFF : 0.f;
        for (int d = -4; i && d <= 4; d++) if (r + d >= 0 && r + d < ROWS && best[i - 1][r + d] - 0.035f * (float)(d * d) > top) { top = best[i - 1][r + d] - 0.035f * (float)(d * d); was[i][r] = (int16_t)(r + d); }
        best[i][r] = top + v[i][r];
    }
    for (int r = 0; r < ROWS; r++) if (best[MIMIC_COLS - 1][r] > best[MIMIC_COLS - 1][at_]) at_ = r;
    for (int i = MIMIC_COLS; i-- > 0;) {
        const float d = valley(o[i], ROWS, at_, by);
        k->z[i] = CHORD(i) - tall + step * (float)at_;
        // Where one looks into it, as far out as the lips beside are.
        k->out[i] = d > deep ? o[i][at_] + d - 0.5f * deep : o[i][at_];
        sum += withinf(d, 0.f, deep);
        if (i) at_ = was[i][at_];
    }
    k->grooved = sum > 0.12f * deep * (float)MIMIC_COLS;
    // The corners are where they were said to be.
    k->z[0] = at[0].c[2]; k->z[MIMIC_COLS - 1] = at[1].c[2];
    for (int round = 0; round < 2; round++) for (int l = 0; l < 2; l++) { float *x = l ? k->out : k->z, last = x[0]; for (int i = 1; i + 1 < MIMIC_COLS; i++) { const float own = x[i]; x[i] = 0.25f * last + 0.5f * own + 0.25f * x[i + 1]; last = own; } }
    #undef CHORD
    #undef ANGLE
}
static void about(MimicMouth *k, const V3 at[2]) {
    k->wide = 0.5f * len(sub(at[1], at[0]));
    // Behind the corners by so much that both lie well round the front.
    k->axis = v3(0.5f * (at[0].c[0] + at[1].c[0]), mostf(at[0].c[1], at[1].c[1]) + 0.45f * k->wide, 0.5f * (at[0].c[2] + at[1].c[2]));
    k->from = mimic_angle(k, at[0], NULL); k->to = mimic_angle(k, at[1], NULL);
}
/// The corners, found: of all valleys across the middle of the face below its eyes the one that goes on farthest to both sides.
static bool corners(const MimicHead *h, V3 out[2], bool *plain) {
    enum { MANY = 260 }; float o[MANY]; const float e = 0.5f * fabsf(h->eye[0].mid.c[0] - h->eye[1].mid.c[0]), top = h->middle.c[2] - 0.45f * e, step = 2.9f * e / (float)MANY; float best = 0.f, next = 0.f, all[MANY][2]; int n = 0;
    MimicMouth k = {.wide = e};
    k.axis = v3(h->mid, h->middle.c[1] + 0.7f * e, 0.f);
    const int by = (int)(0.13f * e / step);
    for (int i = 0; i < MANY; i++) o[i] = mimic_outer(h, &k, 0.004f, top - step * (float)i);
    for (int i = by; i + by < MANY; i++) {
        const float d = valley(o, MANY, i, by); bool peak = d > 0.012f * e;
        for (int j = i - by / 2; peak && j <= i + by / 2; j++) peak = j == i || (j < i ? valley(o, MANY, j, by) < d : valley(o, MANY, j, by) <= d);
        if (!peak) continue;
        V3 end[2]; float wide = 1e9f;
        for (int s = 0; s < 2; s++) {
            float z = top - step * (float)i, angle = 0.f, lean = 0.f; int lost = 0; const float w = s ? 1.f : -1.f;
            end[s] = v3(h->mid, k.axis.c[1] - o[i], z);
            for (int a = 1; a < 90; a++) {
                float col[61], deep = 0.f; int at = -1; angle = w * 0.02f * (float)a;
                for (int r = 0; r < 61; r++) col[r] = mimic_outer(h, &k, angle, z + lean + step * (float)(r - 30));
                for (int r = by; r + by < 61; r++) { const float x = valley(col, 61, r, by) - 0.0006f * e * fabsf((float)(r - 30)); if (x > deep && abs(r - 30) < 9) { deep = x; at = r; } }
                if (at < 0 || deep < leastf(0.12f * d, 0.013f * e)) { if (++lost > 3) break; continue; }
                lost = 0; lean = 0.7f * lean + 0.3f * (lean + step * (float)(at - 30)); z += lean * 0.f + step * (float)(at - 30); lean = 0.f;
                // Of an open one one sees the throat: its lips are as far out as what is beside them.
                const float out_ = col[at] + (deep > 0.1f * e ? deep : 0.f);
                end[s] = v3(k.axis.c[0] + out_ * sinf(angle), k.axis.c[1] - out_ * cosf(angle), z);
            }
            wide = leastf(wide, fabsf(end[s].c[0] - h->mid));
        }
        // Under a nose there is a valley too: what is over it stands out far more than what is under it.
        const float over = o[i - by] - o[i + by], score = wide * (0.2f * e + leastf(d, 0.12f * e)) * (1.f - 0.75f * mimic_soft((over / e - 0.12f) / 0.15f));
        if (wide > 0.22f * e && score > best) { best = score; out[0] = end[0]; out[1] = end[1]; }
        all[n][0] = 0.5f * (end[0].c[2] + end[1].c[2]); all[n++][1] = score;
    }
    // Two that end at one height are one.
    for (int i = 0; i < n; i++) if (fabsf(all[i][0] - 0.5f * (out[0].c[2] + out[1].c[2])) > 0.12f * e) next = mostf(next, all[i][1]);
    *plain = next < 0.95f * best;
    return best > 0.f;
}

// ---- skin made two
/// The figure with these points and corners in place of its own; `points` begins with those it has.
static void remade(Mem *m, MimicHead *h, OpenMids points, Ids corner_at, OpenMids corners, Ids face) {
    Figure *f = h->f; const size_t old = f->mesh.at.n; Hangs skin = {0}; Ids first = {0}, next = {0};
    f->mesh = open_made(m, &f->mesh, points, corners, corner_at, face);
    for (size_t v = 0; v < points.n; v++) PUSH(m, skin, open_hang_mixed(&AT(f->skin, points.p[v].a), &AT(f->skin, points.p[v].b), points.p[v].t));
    f->skin = skin;
    if (!f->morphs.n || points.n == old) return;
    SIZED(m, first, old); SIZED(m, next, points.n); FILL(first, UINT32_MAX);
    for (size_t v = old; v < points.n; v++) { next.p[v] = AT(first, points.p[v].a); first.p[points.p[v].a] = (uint32_t)v; }
    for (size_t i = 0; i < f->morphs.n; i++) { MoveList l = {0}; const MoveList was = f->morphs.p[i].moves; for (size_t j = 0; j < was.n; j++) { PUSH(m, l, was.p[j]); for (uint32_t v = AT(first, was.p[j].v); v != UINT32_MAX; v = next.p[v]) PUSH(m, l, ((Move){v, was.p[j].by})); } f->morphs.p[i].moves = l; }
}
static void every(Mem *m, const Mesh *g, OpenMids *points, OpenMids *corners, Ids *at) {
    if (points) for (size_t v = 0; v < g->at.n; v++) PUSH(m, *points, ((OpenMid){(uint32_t)v, (uint32_t)v, 0.f}));
    if (corners) for (size_t c = 0; c < g->corners.n; c++) { PUSH(m, *corners, ((OpenMid){(uint32_t)c, (uint32_t)c, 0.f})); PUSH(m, *at, g->corners.p[c]); }
}
static void kept(Mem *m, MimicHead *h, Flags keep) {
    const Mesh *g = &h->f->mesh; OpenMids points = {0}, corners = {0}; Ids at = {0}, face = {0};
    every(m, g, &points, NULL, NULL);
    for (size_t t = 0; t < faces_of(g); t++) if (AT(keep, t)) { PUSH(m, face, (uint32_t)t); for (size_t c = t * 3; c < t * 3 + 3; c++) { PUSH(m, corners, ((OpenMid){(uint32_t)c, (uint32_t)c, 0.f})); PUSH(m, at, AT(g->corners, c)); } }
    remade(m, h, points, at, corners, face);
}
typedef struct { uint32_t point, face, corner; } Around;
LIST(Around, Arounds);
static int by_point(const void *a, const void *b) { const Around *x = a, *y = b; return x->point != y->point ? (x->point < y->point ? -1 : 1) : (x->corner > y->corner) - (x->corner < y->corner); }
/// By point the first of those it is one with: sewn along whole edges. Where four faces meet at one edge two lips lie on each other: a face there goes on in the
/// one that closes its own flesh, the first one comes to when turning away from where it looks.
static Ids sewn(Mem *m, const Mesh *g) {
    const Ids same = open_same(m, g->at); const OpenEdges e = open_edges(m, g, same, NULL); Ids up = {0};
    for (size_t v = 0; v < g->at.n; v++) PUSH(m, up, (uint32_t)v);
    #define TOP(x) ({ uint32_t r_ = (x); while (up.p[r_] != r_) { up.p[r_] = up.p[up.p[r_]]; r_ = up.p[r_]; } r_; })
    #define SEW(a, b) do { const uint32_t a_ = TOP(a), b_ = TOP(b); if (a_ != b_) up.p[a_ > b_ ? a_ : b_] = a_ > b_ ? b_ : a_; } while (0)
    for (size_t i = 0, to; i < e.n; i = to) {
        const uint32_t lo = e.p[i].lo, hi = e.p[i].hi;
        for (to = i; to < e.n && e.p[to].lo == lo && e.p[to].hi == hi; to++) {}
        if (to - i > 8) continue;
        const V3 a = g->at.p[lo], along = unit(sub(g->at.p[hi], a)); uint32_t at[8][2]; V3 way[8], n[8];
        for (size_t f = i; f < to; f++) {
            V3 far = a; at[f - i][0] = lo; at[f - i][1] = hi;
            for (size_t c = 0; c < 3; c++) { const uint32_t v = AT(g->corners, (size_t)e.p[f].face * 3 + c); if (same.p[v] == lo) at[f - i][0] = v; else if (same.p[v] == hi) at[f - i][1] = v; else far = g->at.p[v]; }
            const V3 d = sub(far, a); way[f - i] = unit(sub(d, mul(along, dot(d, along)))); n[f - i] = unit(open_face(g, e.p[f].face));
        }
        for (size_t f = 0; f < to - i; f++) {
            size_t best = f; float least_ = FAR_OFF;
            for (size_t o = 0; o < to - i; o++) if (o != f) { const float x = dot(way[o], way[f]), y = -dot(way[o], n[f]), turn = atan2f(y, x), by = turn < 0.f ? turn + 6.2831853f : turn; if (by < least_) { least_ = by; best = o; } }
            if (best != f) { SEW(at[f][0], at[best][0]); SEW(at[f][1], at[best][1]); }
        }
    }
    for (size_t v = 0; v < up.n; v++) up.p[v] = TOP((uint32_t)v);
    #undef SEW
    #undef TOP
    return up;
}
/// Lips that were apart already curl in past the line one sees: there each point is of the side the skin leads to, not of the one it lies on. From 1, all the
/// upper lip's, to -1, all the lower's, spread evenly over what lies between what one sees of both; 0 where it is not asked.
Floats mimic_sides(Mem *to_, const MimicHead *h) {
    Mem own, *m = &own; const Mesh *g = &h->f->mesh; const MimicMouth *k = &h->mouth; const Ids is = mimic_is(h); const float w = k->wide; Ids first = {0}, next = {0}, to = {0}, line = {0}; Floats far = {0}, side = {0}, out_ = {0}; Flags in = {0}, set = {0};
    mem_open(m);
    const V3s up = rig_smooth_normals(m, g); const Ids same = sewn(m, g);
    SIZED(m, first, g->at.n); FILL(first, UINT32_MAX); SIZED(m, far, g->at.n); FILL(far, FAR_OFF); SIZED(m, side, g->at.n); FILL(side, 0.f); SIZED(m, in, g->at.n); FILL(in, 0); SIZED(m, set, g->at.n); FILL(set, 0);
    for (size_t c = 0; c < g->corners.n; c++) {
        const uint32_t x = AT(same, g->corners.p[c]), y = AT(same, AT(g->corners, c - c % 3 + (c % 3 + 1) % 3)); const V3 p = g->at.p[x];
        if ((AT(is, x) != IS_SKIN && is.p[x] != IS_BAG) || x == y || fabsf(p.c[0] - k->axis.c[0]) > 1.3f * w || fabsf(p.c[2] - mimic_line(k, 0.f, NULL)) > 1.8f * w) continue;
        PUSH(m, to, y); PUSH(m, next, first.p[x]); first.p[x] = (uint32_t)to.n - 1; PUSH(m, to, x); PUSH(m, next, first.p[y]); first.p[y] = (uint32_t)to.n - 1;
    }
    for (size_t v = 0; v < g->at.n; v++) {
        float out, at; const V3 p = g->at.p[v]; const float d = p.c[2] - mimic_line(k, mimic_angle(k, p, &at), &out); const uint32_t s = same.p[v];
        if (is.p[v] != IS_SKIN || first.p[s] == UINT32_MAX || fabsf(d) < 0.2f * w || at < out - 0.4f * w || far.p[s] == 0.f || !(AT(up, v).c[1] < -0.3f)) continue;
        // Only what one sees from before: behind, one lip may stand higher than the line and the other hang lower.
        if (bvh_meets(&h->skin, add(p, v3(0.f, -0.004f * w, 0.f)), v3(0.f, -1.f, 0.f), 60.f * w)) continue;
        far.p[s] = 0.f; side.p[s] = d > 0.f ? 1.f : -1.f; set.p[s] = in.p[s] = 1; PUSH(m, line, s);
    }
    for (size_t i = 0; i < line.n && line.n < 60 * g->at.n; i++) {
        const uint32_t x = line.p[i]; in.p[x] = 0;
        for (uint32_t j = first.p[x]; j != UINT32_MAX; j = next.p[j]) { const uint32_t y = to.p[j]; const float d = far.p[x] + len(sub(g->at.p[y], g->at.p[x])); if (d < far.p[y] - 1e-7f) { far.p[y] = d; side.p[y] = side.p[x]; if (!in.p[y]) { in.p[y] = 1; PUSH(m, line, y); } } }
    }
    const Floats led = COPY_OF(m, side);
    line.n = 0;
    for (size_t v = 0; v < g->at.n; v++) if (same.p[v] == v && side.p[v] != 0.f && !set.p[v]) PUSH(m, line, (uint32_t)v);
    for (int times = 0; times < 240; times++) for (size_t i = 0; i < line.n; i++) {
        const uint32_t v = line.p[times % 2 ? line.n - 1 - i : i]; float sum = 0.f, all = 0.f;
        for (uint32_t j = first.p[v]; j != UINT32_MAX; j = next.p[j]) { const uint32_t y = to.p[j]; const float by = 1.f / mostf(len(sub(g->at.p[y], g->at.p[v])), 1e-3f * w); sum += by * side.p[y]; all += by; }
        if (all > 0.f) side.p[v] = withinf(side.p[v] + 1.6f * (sum / all - side.p[v]), -1.f, 1.f);
    }
    // Which lip it is of the shorter way tells; how much so, what lies all round.
    for (size_t v = 0; v < g->at.n; v++) { const float a = led.p[same.p[v]], b = side.p[same.p[v]]; PUSH(to_, out_, a * mostf(a * b, a == 0.f ? 0.f : 0.2f)); }
    mem_close(m);
    return out_;
}
/// Close by the cut a point is of the lip that it hangs together with, not of the side of the line it lies on.
static void by_cut(const MimicHead *h, Ids same, Flags up) {
    Mem own, *m = &own; const Mesh *g = &h->f->mesh; Floats far = {0}; bool more = true;
    const Ids is = mimic_is(h);
    mem_open(m);
    SIZED(m, far, g->at.n); FILL(far, FAR_OFF);
    for (size_t v = 0; v < h->cut.n; v++) if (h->cut.p[v]) far.p[AT(same, v)] = 0.f;
    for (int times = 0; more && times < 60; times++) {
        more = false;
        for (size_t c = 0; c < g->corners.n; c++) {
            const uint32_t x = AT(same, g->corners.p[c]);
            if (AT(is, g->corners.p[c]) != IS_SKIN || !(far.p[x] < 0.12f * h->mouth.wide)) continue;
            for (size_t k = 1; k < 3; k++) { const uint32_t y = AT(same, AT(g->corners, c - c % 3 + (c % 3 + k) % 3)); const float d = far.p[x] + len(sub(g->at.p[y], g->at.p[x])); if (d < far.p[y] - 1e-7f && far.p[y] > 0.f) { far.p[y] = d; up.p[y] = AT(up, x); more = true; } }
        }
    }
    for (size_t v = 0; v < g->at.n; v++) if (far.p[same.p[v]] < 0.12f * h->mouth.wide) up.p[v] = up.p[same.p[v]];
    mem_close(m);
}
Ids mimic_weld(Mem *m, const MimicHead *h, Flags *above) {
    const Mesh *g = &h->f->mesh; const MimicMouth *k = &h->mouth; const Ids same = open_same(m, g->at); Floats over = {0}; Ids other = {0}, o = {0}; Flags up = {0};
    SIZED(m, over, g->at.n); FILL(over, 0.f); SIZED(m, other, g->at.n); FILL(other, UINT32_MAX);
    for (size_t t = 0; t < faces_of(g); t++) { const Tri3 x = open_tri(g, t); const V3 c = mul(add(add(x.p[0], x.p[1]), x.p[2]), 1.f / 3.f); const float d = c.c[2] - mimic_line(k, mimic_angle(k, c, NULL), NULL); for (size_t i = 0; i < 3; i++) AT(over, AT(g->corners, t * 3 + i)) += d; }
    if (k->open) { const Floats side = mimic_sides(m, h); for (size_t v = 0; v < g->at.n; v++) if (side.p[v] != 0.f) over.p[v] = side.p[v]; }
    // Where it was cut one knows, however the line wavers in a fold.
    for (size_t v = 0; v < h->cut.n; v++) if (h->cut.p[v]) over.p[v] = h->cut.p[v] == 1 ? 1.f : -1.f;
    for (size_t v = 0; v < g->at.n; v++) {
        const V3 p = g->at.p[v]; const float a = mimic_angle(k, p, NULL); const uint32_t r = AT(same, v); const bool is = over.p[v] > 0.f;
        PUSH(m, up, is);
        if ((!(v < h->cut.n && h->cut.p[v]) && (a < k->from - 0.05f || a > k->to + 0.05f || fabsf(p.c[2] - mimic_line(k, a, NULL)) > 0.7f * k->wide)) || is == (AT(over, r) > 0.f)) { PUSH(m, o, r); continue; }
        if (other.p[r] == UINT32_MAX) other.p[r] = (uint32_t)v;
        PUSH(m, o, other.p[r]);
    }
    if (above) { if (h->cut.n) by_cut(h, o, up); *above = up; }
    return o;
}
/// Along edges where a face above (`in`) meets one below, both of those that might be cut, the points are made two, but where the cut ends.
static bool apart(Mem *m, MimicHead *h, Flags in) {
    Mem own; const Mesh *g = &h->f->mesh; const Ids may = *open_ids(g, MAY, BY_FACE); bool any = false; Arounds all = {0}; Flags on = {0};
    mem_open(&own);
    const Ids same = open_same(&own, g->at); const OpenEdges edges = open_edges(&own, g, same, NULL); Edges cuts = {0};
    SIZED(&own, on, g->at.n); FILL(on, 0);
    for (size_t i = 0, to; i < edges.n; i = to) {
        bool over = false, under = false;
        for (to = i; to < edges.n && edges.p[to].lo == edges.p[i].lo && edges.p[to].hi == edges.p[i].hi; to++) { const uint32_t t = edges.p[to].face; if (AT(may, t)) { if (AT(in, t)) over = true; else under = true; } }
        if (over && under) { PUSH(&own, cuts, ((Edge){{edges.p[i].lo, edges.p[i].hi}})); on.p[edges.p[i].lo] = on.p[edges.p[i].hi] = 1; any = true; }
    }
    if (!any) { mem_close(&own); return false; }
    for (size_t c = 0; c < g->corners.n; c++) { const uint32_t s = AT(same, g->corners.p[c]); if (on.p[s]) PUSH(&own, all, ((Around){s, (uint32_t)(c / 3), (uint32_t)c})); }
    qsort(all.p, all.n, sizeof *all.p, by_point);
    OpenMids points = {0}, corners = {0}; Ids at = {0}, face = {0};
    every(m, g, &points, &corners, &at);
    for (size_t t = 0; t < faces_of(g); t++) PUSH(m, face, (uint32_t)t);
    h->cut = (Flags){0};
    SIZED(m, h->cut, g->at.n); FILL(h->cut, 0);
    for (size_t i = 0, to; i < all.n; i = to) {
        const uint32_t s = all.p[i].point; Ids team = {0}; Ids made = {0};
        for (to = i; to < all.n && all.p[to].point == s; to++) PUSH(&own, team, (uint32_t)(to - i));
        #define TEAM(x) ({ uint32_t r_ = (x); while (AT(team, r_) != r_) r_ = team.p[r_]; r_; })
        for (size_t a = i; a < to; a++) for (size_t b = i; b < a; b++) for (int p = 1; p < 3; p++) for (int q = 1; q < 3; q++) {
            const uint32_t ca = all.p[a].corner, cb = all.p[b].corner, x = AT(same, AT(g->corners, ca - ca % 3 + (ca % 3 + (uint32_t)p) % 3)), y = AT(same, AT(g->corners, cb - cb % 3 + (cb % 3 + (uint32_t)q) % 3));
            if (x != y || x == s) continue;
            bool cut = false; const Edge e = {{s < x ? s : x, s < x ? x : s}};
            for (size_t lo = 0, hi = cuts.n; lo < hi && !cut;) { const size_t mid = (lo + hi) / 2; const Edge *z = &cuts.p[mid]; if (z->v[0] == e.v[0] && z->v[1] == e.v[1]) cut = true; else if (z->v[0] < e.v[0] || (z->v[0] == e.v[0] && z->v[1] < e.v[1])) lo = mid + 1; else hi = mid; }
            if (cut) continue;
            const uint32_t r = TEAM((uint32_t)(a - i)), l = TEAM((uint32_t)(b - i));
            if (r != l) team.p[r > l ? r : l] = r > l ? l : r;
        }
        // The one with a face above keeps the points; each other gets its own.
        uint32_t first = UINT32_MAX;
        for (size_t a = i; a < to && first == UINT32_MAX; a++) if (AT(in, all.p[a].face)) first = TEAM((uint32_t)(a - i));
        LIST(uint64_t, Pairs); Pairs had = {0};
        for (size_t a = i; a < to; a++) {
            const uint32_t r = TEAM((uint32_t)(a - i)), v = AT(g->corners, all.p[a].corner); const uint64_t key = (uint64_t)r << 32 | v; size_t k = 0;
            if (r == first) { h->cut.p[v] = 1; continue; }
            while (k < had.n && had.p[k] != key) k++;
            if (k == had.n) { PUSH(m, h->cut, AT(in, all.p[a].face) ? 1 : 2); PUSH(&own, had, key); PUSH(&own, made, (uint32_t)points.n); PUSH(m, points, ((OpenMid){v, v, 0.f})); }
            AT(at, all.p[a].corner) = made.p[k];
        }
        // Where the cut ends its two sides are one.
        if (!made.n) for (size_t a = i; a < to; a++) h->cut.p[AT(g->corners, all.p[a].corner)] = 0;
        #undef TEAM
    }
    remade(m, h, points, at, corners, face);
    mem_close(&own);
    return true;
}
static void layer_off(Mesh *g, const char *name) { size_t k = 0; for (size_t i = 0; i < g->layers.n; i++) if (strcmp(g->layers.p[i].name, name)) g->layers.p[k++] = g->layers.p[i]; g->layers.n = k; }
/// Cuts along where `g` is 0; `in`: what is above then.
static void cut(Mem *m, MimicHead *h, Floats g, Flags may, float snap, Flags *in) {
    Data d = {.kind = OF_U32}; Figure *f = h->f;
    d.u32 = (Ids){0};
    for (size_t t = 0; t < may.n; t++) PUSH(m, d.u32, may.p[t]);
    f->mesh.layers = COPY_OF(m, f->mesh.layers);
    open_layer(m, &f->mesh, MAY, BY_FACE, d);
    open_cut(m, f, g, may, snap, in);
}
/// Whether the lips are apart already, though they lie on each other: from the middle of one to the middle of the other the skin leads round by the corners, or through the mouth.
static bool is_apart(const MimicHead *h) {
    Mem own, *m = &own; const Mesh *g = &h->f->mesh; const MimicMouth *k = &h->mouth; const Ids is = mimic_is(h); Ids first = {0}, next = {0}, to = {0}, line = {0}; Floats far = {0}; Flags in = {0}, low = {0}; float best = FAR_OFF; bool any = false;
    mem_open(m);
    const Ids same = sewn(m, g); const V3s up = rig_smooth_normals(m, g);
    SIZED(m, first, g->at.n); FILL(first, UINT32_MAX); SIZED(m, far, g->at.n); FILL(far, FAR_OFF); SIZED(m, in, g->at.n); FILL(in, 0); SIZED(m, low, g->at.n); FILL(low, 0);
    for (size_t c = 0; c < g->corners.n; c++) {
        const uint32_t x = AT(same, g->corners.p[c]), y = AT(same, AT(g->corners, c - c % 3 + (c % 3 + 1) % 3));
        if (AT(is, x) != IS_SKIN || x == y) continue;
        PUSH(m, to, y); PUSH(m, next, first.p[x]); first.p[x] = (uint32_t)to.n - 1; PUSH(m, to, x); PUSH(m, next, first.p[y]); first.p[y] = (uint32_t)to.n - 1;
    }
    for (size_t v = 0; v < g->at.n; v++) {
        float out, at; const V3 p = g->at.p[v]; const float a = mimic_angle(k, p, &at), d = p.c[2] - mimic_line(k, a, &out);
        if (is.p[v] != IS_SKIN || fabsf(a - 0.5f * (k->from + k->to)) > 0.15f * (k->to - k->from) || fabsf(d) < 0.04f * k->wide || fabsf(d) > 0.3f * k->wide || at < out - 0.15f * k->wide || AT(up, v).c[1] > -0.1f) continue;
        const uint32_t w = same.p[v];
        if (d < 0.f) { low.p[w] = 1; any = true; } else if (far.p[w] > 0.f) { far.p[w] = 0.f; in.p[w] = 1; PUSH(m, line, w); }
    }
    any = any && line.n;
    for (size_t i = 0; any && i < line.n && line.n < 60 * g->at.n; i++) {
        const uint32_t x = line.p[i]; in.p[x] = 0;
        if (low.p[x]) best = leastf(best, far.p[x]);
        for (uint32_t j = first.p[x]; j != UINT32_MAX; j = next.p[j]) { const uint32_t y = to.p[j]; const float d = far.p[x] + len(sub(g->at.p[y], g->at.p[x])); if (d < far.p[y] - 1e-7f && d < k->wide) { far.p[y] = d; if (!in.p[y]) { in.p[y] = 1; PUSH(m, line, y); } } }
    }
    mem_close(m);
    return any && best > 0.4f * k->wide;
}
static bool leads(Mem *m, const MimicHead *h, V3 at[2]) {
    const Mesh *g = &h->f->mesh; const MimicMouth *k = &h->mouth; const Ids is = mimic_is(h); const Floats side = mimic_sides(m, h); const float mid = 0.5f * (k->from + k->to), half = 0.5f * (k->to - k->from); float best[2] = {FAR_OFF, FAR_OFF};
    for (size_t c = 0; c < g->corners.n; c++) {
        const uint32_t x = g->corners.p[c], y = AT(g->corners, c - c % 3 + (c % 3 + 1) % 3);
        if (!(AT(side, x) * AT(side, y) < 0.f) || AT(is, x) != IS_SKIN || is.p[y] != IS_SKIN) continue;
        const V3 p = mul(add(g->at.p[x], g->at.p[y]), 0.5f); float far, out; const float a = mimic_angle(k, p, &far), d = p.c[2] - mimic_line(k, a, &out), off = fabsf(a - mid); const int l = a > mid;
        if (off < 0.4f * half || off > 1.4f * half || fabsf(d) > 0.4f * k->wide || off >= best[l] || bvh_meets(&h->skin, add(p, v3(0.f, -0.01f * k->wide, 0.f)), v3(0.f, -1.f, 0.f), 60.f * k->wide)) continue;
        best[l] = off; at[l] = p;
    }
    return best[0] < FAR_OFF && best[1] < FAR_OFF;
}
bool mimic_mouth(Mem *m, MimicHead *h, const char **why) {
    MimicMouth *k = &h->mouth; V3 at[2]; bool plain = true;
    if (mimic_said(h->ask, "mouth", 2, at)) {
        if (!(len(sub(at[1], at[0])) > 0.05f * len(sub(h->eye[0].mid, h->eye[1].mid)))) { *why = "the two corners of its mouth are one place"; return false; }
        for (int i = 0; i < 2; i++) { Near n; if (!bvh_nearest(&h->skin, at[i], FAR_OFF, &n)) { *why = "there is no skin"; return false; } if (n.d > 0.25f * len(sub(at[1], at[0]))) { *why = rig_words(m, "at={\"mouth\": ..}: (%.3g, %.3g, %.3g) is %.3g m off its skin", (double)at[i].c[0], (double)at[i].c[1], (double)at[i].c[2], (double)n.d); return false; } at[i] = n.at; }
        if (at[0].c[0] > at[1].c[0]) { const V3 t = at[0]; at[0] = at[1]; at[1] = t; }
    } else {
        if (!corners(h, at, &plain)) { *why = "no mouth is found under its eyes: name its corners, at={\"mouth\": [(x, y, z), (x, y, z)]}"; return false; }
    }
    const float e = 0.5f * fabsf(h->eye[0].mid.c[0] - h->eye[1].mid.c[0]);
    about(k, at);
    if (!(k->wide > 0.05f * e) || !(k->to - k->from > 0.1f)) { *why = "the two corners of its mouth are one place"; return false; }
    line_of(h, k, at);
    // Lips that are apart already: their corners are where one leads into the other.
    if (is_apart(h)) { k->open = true; if (leads(m, h, at)) { about(k, at); line_of(h, k, at); } k->open = true; }
    k->is = true; k->grooved = k->grooved && plain;
    h->high = h->middle.c[2] - k->z[MIMIC_COLS / 2];
    if (!(h->high > 0.2f * e)) { *why = rig_words(m, "its mouth lies at height %.3g and its eyes at %.3g: it is to stand upright and look to -Y (base(turn=))", (double)k->z[MIMIC_COLS / 2], (double)h->middle.c[2]); return false; }
    return true;
}
/// Where the line wavers across a fold a crumb of one lip lies in the other: it is the other's, or it would hang between them with nothing to hold it.
static void crumbs(const MimicHead *h, Flags in) {
    Mem own; const Mesh *g = &h->f->mesh; const Ids may = *open_ids(g, MAY, BY_FACE); Ids up = {0}; Flags held = {0};
    mem_open(&own);
    const OpenEdges e = open_edges(&own, g, open_same(&own, g->at), NULL);
    SIZED(&own, held, in.n); FILL(held, 0);
    for (size_t t = 0; t < in.n; t++) PUSH(&own, up, (uint32_t)t);
    #define TOP(x) ({ uint32_t r_ = (x); while (AT(up, r_) != r_) r_ = up.p[r_] = up.p[up.p[r_]]; r_; })
    for (size_t i = 1; i < e.n; i++) {
        const uint32_t a = e.p[i - 1].face, b = e.p[i].face;
        if (e.p[i - 1].lo != e.p[i].lo || e.p[i - 1].hi != e.p[i].hi) continue;
        if (!AT(may, a) || !AT(may, b)) { held.p[a] = held.p[b] = 1; continue; }
        if (!AT(in, a) == !AT(in, b)) { const uint32_t x = TOP(a), y = TOP(b); up.p[x > y ? x : y] = x > y ? y : x; }
    }
    for (size_t t = 0; t < in.n; t++) if (held.p[t]) held.p[TOP((uint32_t)t)] = 1;
    for (size_t t = 0; t < in.n; t++) if (AT(may, t) && !held.p[TOP((uint32_t)t)]) in.p[t] = !in.p[t];
    #undef TOP
    mem_close(&own);
}
bool mimic_parted(Mem *m, MimicHead *h, const char **why) {
    (void)why;
    if (h->mouth.open) return true;
    const Mesh *g = &h->f->mesh; const MimicMouth *k = &h->mouth; const Ids is = mimic_is(h); Floats over = {0}; Flags may = {0}, in;
    for (size_t v = 0; v < g->at.n; v++) { const V3 p = g->at.p[v]; PUSH(m, over, p.c[2] - mimic_line(k, mimic_angle(k, p, NULL), NULL)); }
    for (size_t t = 0; t < faces_of(g); t++) {
        bool on = true; V3 sum = mimic_none();
        for (size_t c = 0; c < 3; c++) { const uint32_t v = AT(g->corners, t * 3 + c); float far, out; const float a = mimic_angle(k, g->at.p[v], &far); (void)mimic_line(k, a, &out); sum = add(sum, g->at.p[v]); on = on && is.p[v] == IS_SKIN && fabsf(over.p[v]) < 0.6f * k->wide && a > k->from - 0.6f && a < k->to + 0.6f && far > out - 0.4f * k->wide; }
        const float a = mimic_angle(k, mul(sum, 1.f / 3.f), NULL);
        PUSH(m, may, on && a > k->from && a < k->to);
    }
    cut(m, h, over, may, 0.02f * k->wide, &in);
    crumbs(h, in);
    (void)apart(m, h, in);
    layer_off(&h->f->mesh, MAY);
    return true;
}

// ---- a ball that looks out of closed skin
/// Skin that lay on the ball and in it by turns leaves shreds in the opening: what hangs on nothing goes.
static void shreds(Mem *m, MimicHead *h, const MimicEye *e) {
    const Mesh *g = &h->f->mesh; const Ids is = mimic_is(h); size_t many; const Ids shell = bones_shells(m, g, &many); Flags loose = {0}, keep = {0}; bool any = false;
    SIZED(m, loose, many); FILL(loose, 1);
    for (size_t c = 0; c < g->corners.n; c++) { const uint32_t v = g->corners.p[c], s = AT(shell, v); if (is.p[v] != IS_SKIN || len(sub(g->at.p[v], e->mid)) > 1.35f * e->r) loose.p[s] = 0; }
    for (size_t t = 0; t < faces_of(g); t++) { const bool gone = loose.p[AT(shell, AT(g->corners, t * 3))]; PUSH(m, keep, !gone); any |= gone; }
    if (any) kept(m, h, keep);
}
/// Whether the skin only comes out of the ball at the opening's edge, and does not lie over it.
static bool stuck(const MimicHead *h, const MimicEye *e) {
    int on = 0, all = 0;
    for (int i = 4; i < MIMIC_COLS - 4; i += 2) for (int s = 0; s < 2; s++) {
        const float across = e->from + (e->to - e->from) * (float)i / (float)(MIMIC_COLS - 1); const V3 way = mimic_way(e, across, s ? e->high[i] + 0.03f : e->low[i] - 0.03f); Hit t; const float round = mimic_round(e, way);
        if (!bvh_next(&h->skin, e->mid, way, round, 3.f * e->r, &t)) continue;
        all++; on += t.t < 1.045f * round;
    }
    return on * 2 > all;
}
void mimic_opened(Mem *m, MimicHead *h) {
    for (int s = 0; s < 2; s++) {
        MimicEye *e = &h->eye[s]; const Ids is = mimic_is(h); const Mesh *g = &h->f->mesh; Floats over = {0}; Flags may = {0}, in, keep = {0}; bool any = false;
        if (!e->is || !e->lids) continue;
        // ---- what of the skin is under the ball goes, and what lies on it by less than a lid's thickness
        for (size_t v = 0; v < g->at.n; v++) { const V3 p = g->at.p[v]; const float l = len(sub(p, e->mid)); PUSH(m, over, is.p[v] == IS_SKIN && l < 3.f * e->r ? l - 1.03f * mimic_round(e, unit(sub(p, e->mid))) : e->r); }
        for (size_t t = 0; t < faces_of(g); t++) {
            bool on = true, under = false;
            for (size_t c = 0; c < 3; c++) {
                const uint32_t v = AT(g->corners, t * 3 + c); const MimicView w = mimic_view(e, g->at.p[v]); float low, high;
                mimic_rims(e, w.across, &low, &high);
                on = on && is.p[v] == IS_SKIN && w.far < 2.f * e->r && dot(sub(g->at.p[v], e->mid), e->ahead) > 0.f && w.up > low - 0.6f && w.up < high + 0.6f && w.across > e->from - 0.7f && w.across < e->to + 0.7f;
                under |= over.p[v] < 0.f;
            }
            PUSH(m, may, on);
            any |= on && under;
        }
        // Lids with a thickness of their own have an edge already; what is under the ball there is the socket's.
        if (any && stuck(h, e)) {
            cut(m, h, over, may, 0.02f * e->r, &in);
            const Ids was = *open_ids(&h->f->mesh, MAY, BY_FACE);
            for (size_t t = 0; t < in.n; t++) PUSH(m, keep, AT(in, t) || !AT(was, t));
            layer_off(&h->f->mesh, MAY);
            kept(m, h, keep);
            shreds(m, h, e);
            mimic_skin(m, h);
            if (!mimic_lids(e, &h->skin) || !e->lids) continue;
        }
        // ---- an open edge near the ball gets a lid's thickness, turned in over it
        g = &h->f->mesh;
        const Ids now = mimic_is(h), same = open_same(m, g->at); Flags skin = {0}; OpenRings rings;
        for (size_t t = 0; t < faces_of(g); t++) PUSH(m, skin, AT(now, AT(g->corners, t * 3)) == IS_SKIN);
        { Flags all = {0}; SIZED(m, all, faces_of(g)); FILL(all, 1); rings = open_borders(m, g, same); }
        for (size_t i = 0; i < rings.n; i++) {
            const Ids *r = &rings.p[i]; bool mine = true; float x = 0.f, y = 0.f;
            for (size_t j = 0; j < r->n; j++) { const MimicView w = mimic_view(e, g->at.p[r->p[j]]); mine = mine && AT(now, r->p[j]) == IS_SKIN && w.far > 0.8f * e->r && w.far < 1.6f * e->r && dot(sub(g->at.p[r->p[j]], e->mid), e->ahead) > 0.f; x += w.across; y += w.up; }
            if (!mine) continue;
            x /= (float)r->n; y /= (float)r->n;
            // Skin that lies on the ball or a hair in it is lifted to a lid's outside.
            for (size_t v = 0; v < g->at.n; v++) if (now.p[v] == IS_SKIN) { const V3 d = sub(g->at.p[v], e->mid); const float l = len(d); if (l > 0.9f * e->r && l < 1.1f * e->r && dot(d, e->ahead) > 0.f) { const float to = 1.045f * mimic_round(e, unit(d)); if (l < to) g->at.p[v] = add(e->mid, mul(d, to / l)); } }
            V3s at = {0}, off = {0}; Tris tris = {0}; Ids what = {0}, like = {0}; const uint32_t n = (uint32_t)r->n; float turn = 0.f;
            // Away from the opening, square to its edge.
            for (uint32_t j = 0; j < n; j++) { const MimicView p = mimic_view(e, g->at.p[r->p[(j + n - 1) % n]]), w = mimic_view(e, g->at.p[r->p[j]]), q = mimic_view(e, g->at.p[r->p[(j + 1) % n]]); const V3 a = v3(q.up - p.up, p.across - q.across, 0.f); PUSH(m, off, a); turn += a.c[0] * (w.across - x) + a.c[1] * (w.up - y); }
            for (int times = 0; times < 4; times++) { const V3s was = COPY_OF(m, off); for (uint32_t j = 0; j < n; j++) off.p[j] = add(mul(was.p[j], 0.5f), mul(add(was.p[(j + n - 1) % n], was.p[(j + 1) % n]), 0.25f)); }
            for (int row = 0; row < 4; row++) for (uint32_t j = 0; j < n; j++) {
                static const float FAR[4] = {1.045f, 1.010f, 1.008f, 1.008f}, IN[4] = {0.f, 0.f, 0.16f, 0.5f}; const MimicView w = mimic_view(e, g->at.p[r->p[j]]); const V3 o = unit(add(unit(mul(off.p[j], turn < 0.f ? -1.f : 1.f)), mul(unit(v3(w.across - x, w.up - y, 0.f)), 0.7f))); const float a = o.c[0], b = o.c[1];
                V3 way = mimic_way(e, w.across + a * IN[row], w.up + b * IN[row]); float deep, by = 1.f;
                // In a narrow corner that would come out on the other side of it.
                for (; row > 1 && by > 0.1f && mimic_bare(e, &h->skin, way, &deep); by *= 0.5f) way = mimic_way(e, w.across + a * IN[row] * by, w.up + b * IN[row] * by);
                if (by <= 0.1f) way = mimic_way(e, w.across, w.up);
                PUSH(m, at, row ? add(e->mid, mul(way, FAR[row] * mimic_round(e, way))) : g->at.p[r->p[j]]); PUSH(m, what, IS_SKIN); PUSH(m, like, r->p[j]);
            }
            for (uint32_t row = 0; row < 3; row++) for (uint32_t j = 0; j < n; j++) { const uint32_t a = row * n + j, b = row * n + (j + 1) % n; PUSH(m, tris, ((Tri){{b, a, a + n}})); PUSH(m, tris, ((Tri){{b, a + n, b + n}})); }
            uint32_t face = 0;
            while (face < faces_of(g) && AT(same, AT(g->corners, face * 3)) != r->p[0] && AT(same, AT(g->corners, face * 3 + 1)) != r->p[0] && AT(same, AT(g->corners, face * 3 + 2)) != r->p[0]) face++;
            mimic_added(m, h, at, tris, what, like, face < faces_of(g) ? face : 0, NULL, mimic_none());
            break;
        }
        mimic_skin(m, h);
    }
}
