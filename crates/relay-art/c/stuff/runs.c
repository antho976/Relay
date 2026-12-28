// The painting half of src/tex/grain.rs: how the grain lies on each piece of a layout, and the small picture of a set.
#include "base/sort.h"
#include "stuff/grain.h"
#include "stuff/table.h"

#define PI 3.14159265358979323846

static double drest(double x, double n) { double r = fmod(x, n); return r < 0. ? r + fabs(n) : r; }
static uint8_t turn_byte(double a) { return (uint8_t)((uint8_t)(drest(a / PI, 1.) * 254. + 0.5) % 254); }
static float sawn(float x) { float t = fwithin((fabsf(x) - 0.62f) / 0.30f, 0.f, 1.f); return t * t * (3.f - 2.f * t); }

/// How a surface lies about its middle.
typedef struct { double w, at[3], by[6]; V3 lo, hi; } Spread;
static const int two_of[6][2] = {{0, 0}, {1, 1}, {2, 2}, {0, 1}, {0, 2}, {1, 2}};
static void spread_add(Spread *s, const V3 t[3], double area) {
    for (int k = 0; k < 3; k++) {
        double p[3], w = area / 3.;
        for (int i = 0; i < 3; i++) p[i] = ((double)t[k].c[i] + (double)t[(k + 1) % 3].c[i]) / 2.;
        s->w += w;
        for (int i = 0; i < 3; i++) s->at[i] += w * p[i];
        s->lo = lower(s->lo, t[k]);
        s->hi = upper(s->hi, t[k]);
        for (int i = 0; i < 6; i++) s->by[i] += w * p[two_of[i][0]] * p[two_of[i][1]];
    }
}
/// A solid's ways, the first one first; or, where it is small, its own turn.
typedef struct { bool own; double turn; V3 axes[3]; } Ways;
LIST(Ways, WaysList);
LIST(Spread, Spreads);

/// A solid smaller than this, in metres, was finished by itself: no two screws' heads have their lines the same way.
#define SMALL 0.013f
/// So near one of the model's own ways, a solid's long way is that one.
#define SQUARE 0.90f

static Ways spread_ways(const Spread *s, size_t number) {
    float most_ = 0.f;
    for (int i = 0; i < 3; i++) most_ = fmost(most_, s->hi.c[i] - s->lo.c[i]);
    if (most_ < SMALL) return (Ways){.own = true, .turn = (double)noise_unit(noise_hash((int32_t)number, 17, 3, 91)) * PI};
    double w = most(s->w, 1e-20), at[3], c[6];
    for (int i = 0; i < 3; i++) at[i] = s->at[i] / w;
    for (int i = 0; i < 6; i++) c[i] = s->by[i] / w - at[two_of[i][0]] * at[two_of[i][1]];
    double m[3][3] = {{c[0], c[3], c[4]}, {c[3], c[1], c[5]}, {c[4], c[5], c[2]}}, own[3][3], along[2] = {0., 0.};
    memcpy(own, m, sizeof m);
    Ways out = {.own = false};
    paint_ways(own, out.axes);
    for (int k = 0; k < 2; k++) for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) along[k] += m[i][j] * (double)out.axes[k].c[i] * (double)out.axes[k].c[j];
    double stretch = along[0] / most(along[1], 1e-20);
    // Twice as long as broad or less, or nearly along one of the model's ways: along that.
    int k = 0;
    for (int i = 1; i < 3; i++) if (rank(fabsf(out.axes[0].c[i])) >= rank(fabsf(out.axes[0].c[k]))) k = i;
    if (fabsf(out.axes[0].c[k]) > SQUARE || stretch < 4.) for (int i = 0; i < 3; i++) for (int x = 0; x < 3; x++) out.axes[i].c[x] = x == (k + i) % 3 ? 1.f : 0.f;
    return out;
}

static uint32_t root(Ids *up, uint32_t x) {
    while (AT(*up, x) != x) { AT(*up, x) = AT(*up, AT(*up, x)); x = AT(*up, x); }
    return x;
}
static void corners(const Mesh *m, size_t f, uint32_t v[3]) {
    size_t from = AT(m->from, f);
    if (AT(m->from, f + 1) < from + 3) give_up("the grain of a face of less than three corners");
    for (size_t k = 0; k < 3; k++) v[k] = AT(m->corners, from + k);
}
static void points(const Mesh *m, size_t f, V3 p[3]) {
    uint32_t v[3];
    corners(m, f, v);
    for (int k = 0; k < 3; k++) p[k] = AT(m->at, v[k]);
}
static float area_of(const Mesh *m, size_t f) { return len(face_way(m, f)); }

/// Which solid each face is of (what hangs together, however many of them one part is), and for each the ways a machine goes over it.
static WaysList solids(Mem *mem, Mem *own, const Mesh *m, Ids piece, Ids *of) {
    // By place, not by number: a hard edge may have its points twice.
    Table t = table_new(own, m->at.n + 1);
    Ids at = {0}, up = {0}, number = {0};
    SIZED(own, at, m->at.n);
    for (size_t i = 0; i < m->at.n; i++) {
        const float *p = m->at.p[i].c;
        uint32_t next = (uint32_t)up.n, is = *table_at(&t, table_bits(p[0]), table_bits(p[1]), table_bits(p[2]), next);
        if (is == next) PUSH(own, up, next);
        at.p[i] = is;
    }
    for (size_t f = 0; f < faces_of(m); f++) for (size_t c = (size_t)AT(m->from, f) + 1; c < AT(m->from, f + 1); c++) {
        uint32_t a = root(&up, AT(at, AT(m->corners, AT(m->from, f)))), b = root(&up, AT(at, AT(m->corners, c)));
        if (a < b) AT(up, b) = a; else AT(up, a) = b;
    }
    SIZED(own, number, up.n);
    FILL(number, NONE);
    SIZED(own, *of, faces_of(m));
    FILL(*of, NONE);
    Spreads sums = {0};
    for (size_t f = 0; f < faces_of(m); f++) if (AT(piece, f) != NONE) {
        V3 p[3];
        points(m, f, p);
        uint32_t r = root(&up, AT(at, AT(m->corners, AT(m->from, f))));
        if (AT(number, r) == NONE) {
            AT(number, r) = (uint32_t)sums.n;
            PUSH(own, sums, (Spread){.lo = v3(3.40282347e38f, 3.40282347e38f, 3.40282347e38f), .hi = v3(-3.40282347e38f, -3.40282347e38f, -3.40282347e38f)});
        }
        AT(*of, f) = AT(number, r);
        spread_add(&AT(sums, AT(number, r)), p, (double)area_of(m, f));
    }
    WaysList ways = {0};
    for (size_t i = 0; i < sums.n; i++) PUSH(mem, ways, spread_ways(&sums.p[i], i));
    return ways;
}

/// How one piece of a layout lies in the picture and on its solid.
typedef struct { double area, at[2], by[3]; bool has; uint32_t solid; double turn[3][3][2]; } Lying;
LIST(Lying, Lyings);
static void lying_add(Lying *l, const V3 v[3], const V2 uv[3], double area, uint32_t solid) {
    l->has = true;
    l->solid = solid;
    l->area += area;
    static const int two[3][2] = {{0, 0}, {1, 1}, {0, 1}};
    for (int k = 0; k < 3; k++) {
        // v goes down in the picture.
        double p[2], w = area / 3.;
        for (int i = 0; i < 2; i++) p[i] = ((double)uv[k].c[i] + (double)uv[(k + 1) % 3].c[i]) / 2. * (i == 1 ? -1. : 1.);
        for (int i = 0; i < 2; i++) l->at[i] += w * p[i];
        for (int i = 0; i < 3; i++) l->by[i] += w * p[two[i][0]] * p[two[i][1]];
    }
    // Where each of the model's own ways goes in the picture, as products of two: any other way is a sum of them.
    V3 e = sub(v[1], v[0]), g = sub(v[2], v[0]);
    float d[2] = {uv[1].c[0] - uv[0].c[0], uv[1].c[1] - uv[0].c[1]}, h[2] = {uv[2].c[0] - uv[0].c[0], uv[2].c[1] - uv[0].c[1]};
    double ee = (double)dot(e, e), eg = (double)dot(e, g), gg = (double)dot(g, g), det = ee * gg - eg * eg, to[3][2], all = 0.;
    if (det <= 1e-24) return;
    for (int i = 0; i < 3; i++) {
        double ea = (double)e.c[i], ga = (double)g.c[i], a = (ea * gg - ga * eg) / det, b = (ga * ee - ea * eg) / det;
        to[i][0] = a * (double)d[0] + b * (double)h[0];
        to[i][1] = -(a * (double)d[1] + b * (double)h[1]);
    }
    for (int i = 0; i < 3; i++) for (int k = 0; k < 2; k++) all += to[i][k] * to[i][k];
    all = most(all, 1e-30);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
        l->turn[i][j][0] += area * (to[i][0] * to[j][0] - to[i][1] * to[j][1]) / all;
        l->turn[i][j][1] += area * (to[i][0] * to[j][1] + to[i][1] * to[j][0]) / all;
    }
}
/// The way its lines go, an angle in the picture: down a strip, else along its solid; of one that is small, its own.
static bool lying_way(const Lying *l, const WaysList *solids_, double *out) {
    if (!l->has || l->solid >= solids_->n) return false;
    const Ways *s = &solids_->p[l->solid];
    if (s->own) { *out = s->turn; return true; }
    double w = most(l->area, 1e-20), at[2] = {l->at[0] / w, l->at[1] / w};
    double a = l->by[0] / w - at[0] * at[0], b = l->by[1] / w - at[1] * at[1], c = l->by[2] / w - at[0] * at[1], mid = (a + b) / 2., off = hypot((a - b) / 2., c);
    // Four times as long as broad: the band of a guard, a rim, a rib. A belt goes round it.
    if (mid + off > 16. * most(mid - off, 1e-20)) { *out = 0.5 * atan2(2. * c, a - b); return true; }
    for (int n = 0; n < 3; n++) {
        const float *x = s->axes[n].c;
        double t[2] = {0., 0.};
        for (int k = 0; k < 2; k++) for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) t[k] += l->turn[i][j][k] * (double)x[i] * (double)x[j];
        if (hypot(t[0], t[1]) / w > 0.12) { *out = 0.5 * atan2(t[1], t[0]); return true; }
    }
    return false;
}

static GrainCuts cuts_of(Mem *mem, Mem *own, const Mesh *m, const Layout *l) {
    const Layer *mat = mesh_layer(m, "mat");
    if (mat && (mat->data.kind != OF_U32 || mat->by != BY_FACE)) mat = NULL;
    Keyeds edges = {0}, spare = {0};
    for (size_t f = 0; f < faces_of(m); f++) if (AT(l->piece, f) != NONE) {
        uint32_t v[3];
        corners(m, f, v);
        for (size_t c = 0; c < 3; c++) {
            uint32_t a = v[c], b = v[(c + 1) % 3];
            PUSH(own, edges, (Keyed){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), (uint32_t)(f * 3 + c)});
        }
    }
    sort_keyed(own, &edges, &spare, 1);
    GrainCuts out = {0};
    for (size_t i = 0, to; i < edges.n; i = to) {
        for (to = i + 1; to < edges.n && edges.p[to].key == edges.p[i].key; to++) {}
        if (to != i + 2) continue;
        size_t f = edges.p[i].v / 3, g = edges.p[i + 1].v / 3;
        if (AT(l->piece, f) == AT(l->piece, g) || (mat && AT(mat->data.u32, f) != AT(mat->data.u32, g)) || dot(unit(face_way(m, f)), unit(face_way(m, g))) < 0.7f) continue;
        for (size_t k = i; k < to; k++) {
            size_t first = edges.p[k].v / 3 * 3, c = edges.p[k].v % 3;
            PUSH(mem, out, (GrainCut){AT(l->uv, first + c), AT(l->uv, first + (c + 1) % 3), AT(l->uv, first + (c + 2) % 3)});
        }
    }
    return out;
}

/// What is summed over a piece: how each of three ways lies in the picture (as twice its angle), the area, and its box.
typedef struct { double turn[3][2], area, close; float box[4]; } Sums;
LIST(Sums, SumsList);
static double long_of(const Sums *s, int k) { return hypot(s->turn[k][0], s->turn[k][1]) / most(s->area, 1e-20); }
static uint8_t of_way(const double t[2]) { return turn_byte(0.5 * atan2(t[1], t[0])); }
static bool more(double a, double b) {
    int64_t x, y;
    memcpy(&x, &a, 8);
    memcpy(&y, &b, 8);
    x ^= (int64_t)((uint64_t)(x >> 63) >> 1);
    y ^= (int64_t)((uint64_t)(y >> 63) >> 1);
    return x >= y;
}

GrainRuns grain_runs(Mem *mem, const Mesh *m, const Layout *l, Frames frames, GrainWood wood, float density, Floats metres) {
    Mem own;
    mem_open(&own);
    size_t count = 0, n = faces_of(m);
    for (size_t f = 0; f < l->piece.n; f++) if (l->piece.p[f] != NONE && l->piece.p[f] >= count) count = (size_t)l->piece.p[f] + 1;
    const Layer *part = mesh_layer(m, "part");
    if (part && (part->data.kind != OF_U32 || part->by != BY_FACE)) part = NULL;
    Ids solid = {0};
    WaysList ways_of = solids(&own, &own, m, l->piece, &solid);
    Lyings lies = {0};
    SumsList sums = {0};
    D2s ways = {0};
    Flags known = {0};
    SIZED(&own, lies, count);
    FILL(lies, (Lying){0});
    SIZED(&own, sums, count);
    FILL(sums, ((Sums){.box = {3.40282347e38f, 3.40282347e38f, -3.40282347e38f, -3.40282347e38f}}));
    SIZED(&own, ways, n);
    SIZED(&own, known, n);
    FILL(known, 0);
    GrainRuns out = {0};
    SIZED(mem, out.end, n);
    FILL(out.end, 0.f);
    for (size_t f = 0; f < n; f++) if (AT(l->piece, f) != NONE) {
        size_t k = AT(l->piece, f);
        Sums *s = &AT(sums, k);
        V2 uv[3];
        V3 v[3];
        points(m, f, v);
        for (size_t c = 0; c < 3; c++) {
            uv[c] = AT(l->uv, f * 3 + c);
            for (int i = 0; i < 2; i++) { s->box[i] = fleast(s->box[i], uv[c].c[i]); s->box[i + 2] = fmost(s->box[i + 2], uv[c].c[i]); }
        }
        double area = (double)area_of(m, f);
        s->area += area;
        s->close += area * (double)(1.f / fmost(AT(metres, f), 1e-9f) / fmost(density, 1e-9f));
        lying_add(&AT(lies, k), v, uv, area, AT(solid, f));
        size_t of = part ? AT(part->data.u32, f) : 0;
        if (of >= frames.n) continue;
        V3 e = sub(v[1], v[0]), g = sub(v[2], v[0]), way = unit(cross(e, g)), axes[3];
        memcpy(axes, frames.p[of].axes, sizeof axes);
        out.end.p[f] = sawn(dot(way, axes[0]));
        // Wood says itself which way it runs on each side, and where it was sawn across.
        Grain w;
        V3 mid;
        for (int i = 0; i < 3; i++) mid.c[i] = (v[0].c[i] + v[1].c[i] + v[2].c[i]) / 3.f;
        bool is = wood.grain && wood.grain(wood.found, (uint32_t)f, mid, way, &w);
        if (is) {
            memcpy(axes, w.axes, sizeof axes);
            out.end.p[f] = w.cut ? sawn(dot(way, axes[0])) : 0.f;
        }
        // Where the axis, laid flat on the face, goes in the picture: its shares of two sides there.
        float d[2] = {uv[1].c[0] - uv[0].c[0], uv[1].c[1] - uv[0].c[1]}, h[2] = {uv[2].c[0] - uv[0].c[0], uv[2].c[1] - uv[0].c[1]};
        for (int i = 0; i < 3; i++) {
            float ee = dot(e, e), eg = dot(e, g), gg = dot(g, g), ea = dot(e, axes[i]), ga = dot(g, axes[i]), det = ee * gg - eg * eg;
            if (det <= 1e-20f) continue;
            float a = (ea * gg - ga * eg) / det, b = (ga * ee - ea * eg) / det;
            // In the picture v goes down, in the layout up.
            double x = (double)(a * d[0] + b * h[0]), y = -(double)(a * d[1] + b * h[1]), q = x * x + y * y;
            if (q < 1e-18) continue;
            if (is && i == 0) { ways.p[f] = (D2){{(x * x - y * y) / q, 2. * x * y / q}}; known.p[f] = 1; }
            // Twice the angle: a way and its opposite are one grain.
            float up = dot(way, axes[i]);
            double weight = most(area * (1. - (double)(up * up)), 0.);
            s->turn[i][0] += weight * (x * x - y * y) / q;
            s->turn[i][1] += weight * 2. * x * y / q;
        }
    }
    // Twice the angle again: a quarter turn is the opposite way.
    SIZED(mem, out.across, n);
    for (size_t f = 0; f < n; f++) {
        out.across.p[f] = 0;
        if (!known.p[f]) continue;
        const double *t = AT(sums, AT(l->piece, f)).turn[0];
        double q = hypot(t[0], t[1]);
        out.across.p[f] = q > 1e-20 && (ways.p[f].c[0] * t[0] + ways.p[f].c[1] * t[1]) / q < -0.5;
    }
    for (size_t k = 0; k < count; k++) {
        const Sums *s = &sums.p[k];
        uint8_t along = long_of(s, 0) > 1e-9 ? of_way(s->turn[0]) : 0, piece = s->box[3] - s->box[1] > (s->box[2] - s->box[0]) * 1.02f ? 127 : 0;
        // Cloth, leather and brushed metal follow the part as well, so that a piece goes on as the one beside it; on a cap, which the
        // long way comes out of on every side, one of the others.
        int best = 0;
        if (!(long_of(s, 0) > 0.45)) {
            for (int i = 1; i < 3; i++) if (more(long_of(s, i), long_of(s, best))) best = i;
            if (!(long_of(s, best) > 0.1)) best = -1;
        }
        if (best >= 0) piece = of_way(s->turn[best]);
        double own_way;
        PUSH(mem, out.turn, (GrainTurn){{along, piece, lying_way(&lies.p[k], &ways_of, &own_way) ? turn_byte(own_way) : piece}});
        PUSH(mem, out.close, s->area > 0. ? (float)(s->close / s->area) : 1.f);
    }
    out.cuts = cuts_of(mem, &own, m, l);
    mem_close(&own);
    return out;
}

// ---- the small picture

static const GrainTile *tile_of(uint8_t t) { return t && t <= GRAIN_TILES ? &grain_tiles[t - 1] : NULL; }
/// Metal gone over by a machine: each solid the way that went over it, however many are one part.
static bool machined(const GrainTile *t) { return !strcmp(t->name, "brushed") || !strcmp(t->name, "machined"); }
/// Whether a tile is long lines, which a cut through them shows: pores, cells and threads hide one.
static bool streaks(uint8_t t) { const GrainTile *is = tile_of(t); return is && (is->run == GRAIN_PART || machined(is)); }
static bool is_wood(uint8_t t) { return t >= 1 && t <= 4; }

GrainMark grain_mark(const GrainOf *all, size_t n) {
    GrainOf two[2] = {{0, 0.f}, {0, 0.f}};
    for (size_t i = 0; i < n; i++) {
        if (all[i].much > two[0].much) { two[1] = two[0]; two[0] = all[i]; } else if (all[i].much > two[1].much) two[1] = all[i];
    }
    float sum = two[0].much + two[1].much;
    return (GrainMark){{two[0].tile, two[1].tile}, sum > 0.f ? (uint8_t)fwithin(two[0].much / sum * 255.f + 0.5f, 0.f, 255.f) : 255};
}

typedef struct {
    GrainMarks marks;
    Ids faces, piece, slot;
    size_t side, n;
    const GrainRuns *runs;
    Floats large;
    Flags first;
    Rgbas out;
    Ids on;
} Composing;
static uint32_t face_at(const Composing *c, size_t at) { return AT(c->faces, (at / (c->side / 2) * 2 + 1) * c->side + at % (c->side / 2) * 2 + 1); }
static size_t slot_of(const Composing *c, uint32_t face) { return c->slot.n ? AT(c->slot, face) : 0; }

static void compose_rows(void *of, size_t from, size_t to) {
    Composing *c = of;
    size_t n = c->n;
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < n; x++) {
        size_t four[4], best = 4, most_ = 0;
        uint32_t f[4], own;
        for (size_t i = 0; i < 4; i++) { four[i] = (y * 2 + i / 2) * (c->side / 2) + x * 2 + i % 2; f[i] = face_at(c, four[i]); }
        // One piece speaks for a pixel: the one that has most of it.
        for (size_t i = 0; i < 4; i++) if (f[i] != NONE) {
            size_t many = 0;
            for (size_t k = 0; k < 4; k++) many += f[k] != NONE && AT(c->piece, f[k]) == AT(c->piece, f[i]);
            if (many > most_) { most_ = many; best = i; }
        }
        if (best == 4) continue;
        uint32_t face = f[best];
        own = AT(c->piece, face);
        size_t k = slot_of(c, face);
        float large = k < c->large.n ? c->large.p[k] : 1.f;
        uint8_t base = AT(c->first, k);
        struct { uint8_t t; uint32_t w; } sums[8] = {{0, 0}};
        uint32_t all = 0, own_much = 0, over = 0;
        for (size_t i = 0; i < 4; i++) if (f[i] != NONE && AT(c->piece, f[i]) == own) {
            GrainMark m = AT(c->marks, four[i]);
            for (int j = 0; j < 2; j++) {
                uint32_t w = j ? 255u - m.much : m.much;
                if (!w) continue;
                all += w;
                for (size_t q = 0; q < 8; q++) if (!sums[q].w || sums[q].t == m.tile[j]) { sums[q].t = m.tile[j]; sums[q].w += w; break; }
            }
        }
        uint8_t other = base;
        for (size_t q = 0; q < 8 && sums[q].w; q++) {
            if (sums[q].t == base) own_much = sums[q].w;
            else if (sums[q].w > over || (sums[q].w == over && sums[q].t >= other)) { over = sums[q].w; other = sums[q].t; }
        }
        float ends = AT(c->runs->end, face);
        GrainTurn turns = own < c->runs->turn.n ? c->runs->turn.p[own] : (GrainTurn){{0, 0, 0}};
        const GrainTile *t = tile_of(base);
        uint8_t turn = turns.by[1];
        if (t && machined(t)) turn = turns.by[2];
        else if (t && t->run == GRAIN_PART) turn = AT(c->runs->across, face) ? (uint8_t)((turns.by[0] + 127) % 254) : turns.by[0];
        unsigned step = (unsigned)fwithin(roundf(8.f + 4.f * log2f(fmost((own < c->runs->close.n ? c->runs->close.p[own] : 1.f) * large, 1e-6f))), 0.f, 15.f);
        float much = all ? (float)own_much / (float)all : 1.f;
        // Round a turned shoulder threads go over into dots by degrees: a line there is where two pictures meet.
        if (is_wood(base) && ends > 0.02f && (much > 0.6f || is_wood(other))) { other = 5; much = 1.f - ends; }
        else if (ends > 0.5f) { if (is_wood(base)) base = 5; if (is_wood(other)) other = 5; }
        AT(c->out, y * n + x) = (Rgba){{(uint8_t)(base | step >> 2 << 6), (uint8_t)(other | (step & 3) << 6), turn, (uint8_t)fwithin(1.f + 254.f * much + 0.5f, 0.f, 255.f)}};
        AT(c->on, y * n + x) = (uint32_t)(y * n + x);
    }
}

/// Every piece begins its tiles anew, so long lines would be cut off where a smooth side was cut: there they fade to nothing within a
/// pixel, and what is painted, which goes on, carries the eye over.
static void fade(Mem *own, Composing *c) {
    size_t n = c->n;
    struct { uint64_t *p; size_t n, cap; } at = {0};
    for (size_t i = 0; i < c->runs->cuts.n; i++) {
        const GrainCut *g = &c->runs->cuts.p[i];
        float s = (float)n, a[2] = {g->a.c[0] * s, (1.f - g->a.c[1]) * s}, b[2] = {g->b.c[0] * s, (1.f - g->b.c[1]) * s}, d[2] = {g->c.c[0] * s, (1.f - g->c.c[1]) * s};
        float along = hypotf(b[0] - a[0], b[1] - a[1]), into[2] = {d[0] - (a[0] + b[0]) / 2.f, d[1] - (a[1] + b[1]) / 2.f}, l = fmost(hypotf(into[0], into[1]), 1e-6f);
        for (int k = 0; k < 2; k++) into[k] = into[k] * 0.45f / l;
        float steps = fmost(ceilf(along * 2.f), 1.f);
        // One that lies nowhere, or goes on for ever, is on no picture.
        if (!(steps < 1e7f)) continue;
        for (size_t k = 0, last = place((double)steps); k <= last; k++) {
            size_t p[2];
            for (int j = 0; j < 2; j++) p[j] = place((double)fmost(a[j] + (b[j] - a[j]) * (float)k / steps + into[j], 0.f));
            if (p[0] < n && p[1] < n && AT(c->on, p[1] * n + p[0]) != NONE) PUSH(own, at, p[1] * n + p[0]);
        }
    }
    sort_numbers(at.p, at.n);
    // Those that fade are picked before any is changed.
    size_t many = 0;
    for (size_t i = 0; i < at.n; i++) {
        size_t p = at.p[i];
        if (i && at.p[i - 1] == p) continue;
        Rgba is = AT(c->out, p);
        if (streaks(is.c[0] & 63) && is.c[3] > 127) at.p[many++] = p;
    }
    for (size_t i = 0; i < many; i++) {
        size_t x = at.p[i] % n, y = at.p[i] / n;
        Rgba own_ = AT(c->out, at.p[i]);
        // What little else lies beside it would show in the fading.
        for (size_t j = y ? y - 1 : 0; j < (y + 2 < n ? y + 2 : n); j++) for (size_t k = x ? x - 1 : 0; k < (x + 2 < n ? x + 2 : n); k++) {
            Rgba *o = &AT(c->out, j * n + k);
            if (o->c[3] > 200 && o->c[0] == own_.c[0] && o->c[2] == own_.c[2]) o->c[1] &= 0xc0;
        }
        Rgba *o = &AT(c->out, at.p[i]);
        o->c[1] &= 0xc0;
        o->c[3] = 1;
    }
}

bool grain_compose(Mem *mem, GrainMarks marks, Ids faces, size_t side, const GrainRuns *runs, Ids piece, Ids slot, Floats large, size_t margin, bool tile, unsigned threads, Bytes *out, Wrong *w) {
    static const int32_t round_[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    if (side < 4 || side % 4 || side > 65536 || faces.n != side * side || marks.n != side / 2 * (side / 2)) return file_wrong(w, "the fine tiles' picture is made of a square whose side goes by four");
    Mem own;
    mem_open(&own);
    Composing c = {marks, faces, piece, slot, side, side / 4, runs, large, {0}, {0}, {0}};
    // By material: the tile that lies on most of it is the first everywhere, so that what is said of the other blends without a break.
    typedef struct { uint64_t of[64]; } Most;
    LIST(Most, Mosts);
    Mosts most_ = {0};
    for (size_t at = 0; at < marks.n; at++) {
        uint32_t f = face_at(&c, at);
        if (f == NONE) continue;
        size_t k = slot_of(&c, f);
        while (most_.n <= k) PUSH(&own, most_, (Most){{0}});
        GrainMark m = marks.p[at];
        most_.p[k].of[m.tile[0] & 63] += m.much;
        most_.p[k].of[m.tile[1] & 63] += 255u - m.much;
    }
    for (size_t k = 0; k < most_.n; k++) {
        uint8_t best = 0;
        for (uint8_t i = 1; i < 64; i++) if (most_.p[k].of[i] > most_.p[k].of[best]) best = i;
        PUSH(&own, c.first, best);
    }
    size_t n = c.n, all = n * n;
    SIZED(&own, c.out, all);
    FILL(c.out, ((Rgba){{0, 0, 0, 255}}));
    SIZED(&own, c.on, all);
    FILL(c.on, NONE);
    share(n, 16, threads, compose_rows, &c);
    if (!tile) {
        fade(&own, &c);
        Ids from = paint_spread(&own, c.on, n, margin / 4 + 3, threads);
        Rgbas had = {0};
        SIZED(&own, had, all);
        copy(had.p, c.out.p, all * 4);
        for (size_t i = 0; i < all; i++) if (AT(from, i) != NONE) c.out.p[i] = AT(had, from.p[i]);
        // Where a pixel holds nothing over its first tile, it says what its neighbours have there: read alone, a pixel beside a stain
        // must know which stain it shades into.
        copy(had.p, c.out.p, all * 4);
        for (size_t i = 0; i < all; i++) {
            Rgba *o = &c.out.p[i];
            if ((o->c[0] & 63) != (o->c[1] & 63)) continue;
            int64_t x = (int64_t)(i % n), y = (int64_t)(i / n);
            int least_ = 256;
            uint8_t second = 0;
            for (int k = 0; k < 8; k++) {
                int64_t a = x + round_[k][0], b = y + round_[k][1];
                if (a < 0 || b < 0 || a >= (int64_t)n || b >= (int64_t)n) continue;
                Rgba p = had.p[(size_t)b * n + (size_t)a];
                if (p.c[0] == o->c[0] && p.c[2] == o->c[2] && (p.c[1] & 63) != (p.c[0] & 63) && p.c[3] < least_) { least_ = p.c[3]; second = p.c[1]; }
            }
            if (least_ < 256) o->c[1] = second;
        }
    }
    PngAsk ask = {.wide = (uint32_t)n, .high = (uint32_t)n, .kind = PNG_RGBA, .bits = 8, .how = PNG_QUICK};
    bool ok = png_write(mem, &ask, c.out.p, all * 4, out, w);
    mem_close(&own);
    return ok;
}
