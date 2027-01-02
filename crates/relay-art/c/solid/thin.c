// Fewer triangles: meshoptimizer's simplifier, and what is to be true of what it leaves. The last part of src/solid.rs.
#include <float.h>
#include "other/meshopt.h"
#include "solid/in.h"

static const char NOTHING[] = "nothing is left after taking triangles away";

/// A corner's own point, by its place and all it wears: the corner each was first met at, and each corner's.
typedef struct { Ids from, index; } Points;
static size_t words_of(uint32_t kind) { return kind == OF_F32 || kind == OF_U32 ? 1 : kind == OF_V2 ? 2 : kind == OF_V3 ? 3 : 0; }     // a colour's dirt changes point by point: it makes no seam
static Points own_points(Mem *mem, const Mesh *t) {
    Points o = {0};
    size_t wide = 3, n = t->corners.n;
    for (size_t l = 0; l < t->layers.n; l++) wide += words_of(AT(t->layers, l).data.kind);
    Mem own;
    mem_open(&own);
    Words seen;
    words_open(&seen, &own, wide, n / 2);
    Ids key = {0};
    SIZED(&own, key, wide);
    SIZED(mem, o.index, n);
    for (size_t c = 0; c < n; c++) {
        size_t at = 3;
        V3 p = corner_at(t, c);
        memcpy(key.p, p.c, sizeof p.c);
        for (size_t l = 0; l < t->layers.n; l++) {
            const Layer *y = &AT(t->layers, l);
            size_t i = y->by == BY_CORNER ? c : y->by == BY_FACE ? c / 3 : AT(t->corners, c), many = words_of(y->data.kind);
            const void *v = NULL;
            if (many) (void)AT(key, at + many - 1);
            switch (y->data.kind) {
                case OF_F32: v = &AT(y->data.f32, i); break;
                case OF_U32: v = &AT(y->data.u32, i); break;
                case OF_V2: v = &AT(y->data.v2, i); break;
                case OF_V3: v = &AT(y->data.v3, i); break;
                default: continue;
            }
            memcpy(key.p + at, v, many * sizeof(uint32_t));
            at += many;
        }
        uint32_t k = words_place(&seen, key.p);
        if (k == o.from.n) PUSH(mem, o.from, (uint32_t)c);
        AT(o.index, c) = k;
    }
    mem_close(&own);
    return o;
}

static V3s places(Mem *mem, const Mesh *t, Ids from) {
    V3s at = {0};
    SIZED(mem, at, from.n);
    for (size_t i = 0; i < from.n; i++) at.p[i] = corner_at(t, from.p[i]);
    return at;
}
/// How large the whole is along the axis it is longest on.
static float large_of(V3s at) {
    float large = 1e-6f;
    for (int k = 0; k < 3; k++) {
        float hi = -FLT_MAX, lo = FLT_MAX;
        for (size_t i = 0; i < at.n; i++) { hi = mostf(hi, at.p[i].c[k]); lo = leastf(lo, at.p[i].c[k]); }
        large = mostf(large, hi - lo);
    }
    return large;
}

Ids thin_checked(Mem *mem, Ids index, V3s at, Floats wears, Floats weights, Flags held, size_t aim, float error, uint32_t options) {
    Ids out = {0};
    if ((held.n && held.n != at.n) || weights.n > 32 || wears.n != weights.n * at.n || index.n % 3) give_up("a mesh to be thinned whose lists do not fit");
    for (size_t c = 0; c < index.n; c++) if (index.p[c] >= at.n) give_up("a mesh to be thinned with a corner at a point that is not there");
    SIZED(mem, out, index.n);
    if (!index.n) return out;
    _Static_assert(sizeof(V3) == 3 * sizeof(float), "points lie close");
    Thin t = {.index = index.p, .corners = index.n, .at = at.p->c, .points = at.n, .wears = weights.n ? wears.p : NULL, .weights = weights.n ? weights.p : NULL, .each = weights.n,
        .held = held.n ? held.p : NULL, .aim = aim < index.n ? aim : index.n, .error = error, .options = options};
    out.n = meshopt_thin(out.p, &t);
    return out;
}

/// The triangles `kept` (three each) of points that were corners `from` of `t`, layers and all.
static Mesh picked(Mem *mem, const Mesh *t, Ids from, Ids kept) {
    Mem own;
    mem_open(&own);
    Ids corner = {0}, face = {0};
    Tris tris = {0};
    for (size_t i = 0; i < kept.n; i++) PUSH(&own, corner, AT(from, AT(kept, i)));
    for (size_t f = 0; f < kept.n / 3; f++) {
        Tri v;
        for (size_t k = 0; k < 3; k++) v.v[k] = AT(t->corners, AT(corner, f * 3 + k));
        PUSH(&own, tris, v);
        PUSH(&own, face, AT(corner, f * 3) / 3);
    }
    Mesh all = mesh_of_tris(&own, t->at, tris);
    for (size_t l = 0; l < t->layers.n; l++) {
        const Layer *y = &AT(t->layers, l);
        Data d = y->by == BY_POINT ? y->data : data_pick(&own, &y->data, y->by == BY_FACE ? face : corner);
        if (!mesh_set(&own, &all, y->name, y->by, &d)) give_up("a layer that does not fit its mesh");
    }
    Mesh o = mesh_compact(mem, &all);
    mem_close(&own);
    return o;
}

/// Three points nearly on one line lie flat as it stands, and as it folds the middle one goes off the line: a splinter two millimetres
/// wide is drawn out to thirty, its picture with it. Such a one and the triangle on its long side are parted the other way.
static V3 way_of(V3s at, Tri t) { V3 a = AT(at, t.v[0]); return cross(sub(AT(at, t.v[1]), a), sub(AT(at, t.v[2]), a)); }
static float side_of(V3s at, Tri t, int k) { return len(sub(AT(at, t.v[(k + 1) % 3]), AT(at, t.v[k]))); }
static float wide_of(V3s at, Tri t) {
    float longest = 1e-9f;
    for (int k = 0; k < 3; k++) longest = mostf(longest, side_of(at, t, k));
    return len(way_of(at, t)) / (longest * longest);
}
static Tri tri_in(Ids kept, size_t f) { return (Tri){{AT(kept, f * 3), AT(kept, f * 3 + 1), AT(kept, f * 3 + 2)}}; }
static void tri_to(Ids kept, size_t f, Tri t) { for (size_t k = 0; k < 3; k++) AT(kept, f * 3 + k) = t.v[k]; }
static void unsplintered(Mem *mem, Ids kept, V3s at) {
    static const float THIN = 0.14f;            // how wide for its longest side one is that is no splinter
    size_t n = kept.n / 3;
    for (int again = 0; again < 4; again++) {
        Seen on;                                // which triangle has each side, the way it goes round it: the last of several
        seen_open(&on, mem, kept.n);
        for (size_t i = 0; i < n; i++) { Tri t = tri_in(kept, i); for (int k = 0; k < 3; k++) *solid_seen(&on, two(t.v[k], t.v[(k + 1) % 3])) = (uint32_t)i; }
        Flags done = flags(mem, n);
        bool any = false;
        for (size_t i = 0; i < n; i++) {
            Tri t = tri_in(kept, i);
            if (AT(done, i) || wide_of(at, t) >= THIN) continue;
            int k = 0;
            for (int e = 1; e < 3; e++) if (rank(side_of(at, t, e)) >= rank(side_of(at, t, k))) k = e;
            uint32_t a = t.v[k], b = t.v[(k + 1) % 3], m = t.v[(k + 2) % 3], j = solid_found(&on, two(b, a));
            if (j == UINT32_MAX || j == i || AT(done, j)) continue;
            Tri u = tri_in(kept, j);
            int e = 0;
            while (e < 3 && (u.v[e] == a || u.v[e] == b)) e++;
            if (e == 3) continue;
            uint32_t o = u.v[e];
            if (o == m || solid_found(&on, two(m, o)) != UINT32_MAX || solid_found(&on, two(o, m)) != UINT32_MAX) continue;
            Tri fresh[2] = {{{a, o, m}}, {{o, b, m}}};
            V3 w = way_of(at, u);
            bool bad = false;
            for (int x = 0; x < 2 && !bad; x++) { V3 y = way_of(at, fresh[x]); bad = dot(y, w) <= 0.5f * len(y) * len(w); }
            if (bad || leastf(wide_of(at, fresh[0]), wide_of(at, fresh[1])) <= leastf(wide_of(at, t), wide_of(at, u)) * 1.2f) continue;
            tri_to(kept, i, fresh[0]);
            tri_to(kept, j, fresh[1]);
            AT(done, i) = 1;
            AT(done, j) = 1;
            any = true;
        }
        if (!any) break;
    }
}

static uint32_t root(Ids of, uint32_t i) {
    while (AT(of, i) != i) { AT(of, i) = AT(of, AT(of, i)); i = AT(of, i); }
    return i;
}
static void tie(Ids of, uint32_t to, uint32_t from) { uint32_t a = root(of, to), b = root(of, from); AT(of, b) = a; }

/// Where a seam went, a triangle may have a corner on each of two pieces of the picture, and all that lies between them there is drawn
/// on it: a bit of dress across a cheek. Such a one is laid on one of its pieces, each corner where that piece comes nearest to it.
typedef struct { const Mesh *t; V2s uv; Ids from, kept, of, torn, start, points; V2s laid; const Bvh *tree; Ids index; } Laying;
typedef struct { float d; uint32_t i; } NearOne;
static NearOne near_on(const Laying *w, uint32_t i, uint32_t piece) {
    NearOne best = {0.f, i};
    V3 p = corner_at(w->t, AT(w->from, i));
    bool any = false;
    for (size_t k = AT(w->start, piece); k < AT(w->start, piece + 1); k++) {
        uint32_t j = AT(w->points, k);
        V3 d = sub(corner_at(w->t, AT(w->from, j)), p);
        float far = dot(d, d);
        if (!any || rank(far) < rank(best.d)) best = (NearOne){far, j};
        any = true;
    }
    return best;
}
/// The piece of the picture that most of triangle `f` lies on, a little out of it: its corners are all at seams, and say nothing of a board but its edges.
static uint32_t lies_on(const Laying *w, size_t f) {
    static const float AT_[7][3] = {{1.f / 3.f, 1.f / 3.f, 1.f / 3.f}, {.7f, .15f, .15f}, {.15f, .7f, .15f}, {.15f, .15f, .7f}, {.45f, .45f, .1f}, {.1f, .45f, .45f}, {.45f, .1f, .45f}};
    const Tri c = tri_in(w->kept, f);
    V3 p[3];
    for (int k = 0; k < 3; k++) p[k] = corner_at(w->t, AT(w->from, c.v[k]));
    const V3 way = cross(sub(p[1], p[0]), sub(p[2], p[0])), out = mul(unit(way), sqrtf(len(way)) * .05f);
    uint32_t is[7] = {0};
    int best = -1, most_ = 0;
    for (int i = 0; i < 7; i++) {
        Near n;
        is[i] = UINT32_MAX;
        if (bvh_nearest(w->tree, add(add(add(mul(p[0], AT_[i][0]), mul(p[1], AT_[i][1])), mul(p[2], AT_[i][2])), out), FLT_MAX, &n)) is[i] = AT(w->of, AT(w->index, (size_t)n.tri * 3));
    }
    for (int i = 0; i < 7; i++) { int n = 0; for (int j = 0; j < 7; j++) n += is[i] == is[j] && is[i] != UINT32_MAX; if (n > most_) { most_ = n; best = i; } }
    return best < 0 ? AT(w->of, c.v[0]) : is[best];
}
static void lay(void *of, size_t from, size_t to) {
    Laying *w = of;
    for (size_t x = from; x < to; x++) {
        Tri c = tri_in(w->kept, AT(w->torn, x)), best = {{0, 0, 0}};
        float least_far = 0.f;
        if (w->tree) { const uint32_t on = lies_on(w, AT(w->torn, x)); for (int j = 0; j < 3; j++) best.v[j] = near_on(w, c.v[j], on).i; }
        else for (int i = 0; i < 3; i++) {
            NearOne n[3];
            for (int j = 0; j < 3; j++) n[j] = near_on(w, c.v[j], AT(w->of, c.v[i]));
            float sum = -0.f + n[0].d + n[1].d + n[2].d;
            if (!i || rank(sum) < rank(least_far)) { least_far = sum; best = (Tri){{n[0].i, n[1].i, n[2].i}}; }
        }
        for (size_t k = 0; k < 3; k++) AT(w->laid, x * 3 + k) = AT(w->uv, AT(w->from, best.v[k]));
    }
}
/// `by_place`: on the piece most of it lies on, where else on the one its corners are nearest to.
static void on_one_piece(Mem *mem, const Mesh *t, Points p, Ids kept, bool by_place, unsigned threads, Mesh *o) {
    const Layer *y = mesh_layer(t, "uv");
    if (!y || y->by != BY_CORNER || y->data.kind != OF_V2 || o->corners.n != kept.n) return;
    size_t n = p.from.n;
    // The pieces: points that share a triangle, by their place and what they wear.
    Ids of = {0};
    SIZED(mem, of, n);
    for (size_t i = 0; i < n; i++) of.p[i] = (uint32_t)i;
    // One place in the picture is one piece, whatever else tells its points apart there.
    Words there;
    Ids first = {0};
    words_open(&there, mem, 3, n);
    for (size_t i = 0; i < n; i++) {
        V2 u = AT(y->data.v2, p.from.p[i]);
        uint32_t k = words_place(&there, (uint32_t[3]){AT(t->corners, p.from.p[i]), bits(u.c[0]), bits(u.c[1])});
        if (k == first.n) PUSH(mem, first, (uint32_t)i);
        tie(of, AT(first, k), (uint32_t)i);
    }
    for (size_t f = 0; f < p.index.n / 3; f++) for (size_t k = 1; k < 3; k++) tie(of, AT(p.index, f * 3), AT(p.index, f * 3 + k));
    for (size_t i = 0; i < n; i++) { uint32_t r = root(of, (uint32_t)i); AT(of, i) = r; }
    Laying w = {.t = t, .uv = y->data.v2, .from = p.from, .kept = kept, .of = of};
    for (size_t f = 0; f < kept.n / 3; f++) {
        Tri v = tri_in(kept, f);
        if (AT(of, v.v[0]) != AT(of, v.v[1]) || AT(of, v.v[0]) != AT(of, v.v[2])) PUSH(mem, w.torn, (uint32_t)f);
    }
    if (!w.torn.n) return;
    // Each piece's points, in order.
    w.start = zeroes_u32(mem, n + 1);
    for (size_t i = 0; i < n; i++) AT(w.start, AT(of, i) + 1)++;
    for (size_t i = 0; i < n; i++) AT(w.start, i + 1) += AT(w.start, i);
    Ids next = {0};
    SIZED(mem, next, n + 1);
    copy(next.p, w.start.p, (n + 1) * sizeof *next.p);
    SIZED(mem, w.points, n);
    for (size_t i = 0; i < n; i++) AT(w.points, AT(next, AT(of, i))++) = (uint32_t)i;
    SIZED(mem, w.laid, w.torn.n * 3);
    Bvh tree;
    if (by_place) { tree = bvh_new(mem, mesh_tri3s(mem, t->at, t->corners), threads); w.tree = &tree; w.index = p.index; }
    share(w.torn.n, 8, threads, lay, &w);
    V2s *uv = v2s(o, "uv");
    if (uv) for (size_t x = 0; x < w.torn.n; x++) for (size_t k = 0; k < 3; k++) AT(*uv, AT(w.torn, x) * 3 + k) = AT(w.laid, x * 3 + k);
}

/// An edge at which its pictures are cut or one stuff meets another does not go: a triangle with a corner on another piece of the
/// picture shows a strip of everything that lies between the two. By where the points are: two sheets that meet have points of their
/// own there, and are one to what thins them.
static bool alike(const V2s *uv, const Ids *mat, uint32_t a, uint32_t b) {
    if (uv) { V2 x = AT(*uv, a), y = AT(*uv, b); if (!(x.c[0] == y.c[0] && x.c[1] == y.c[1])) return false; }
    return !mat || AT(*mat, a / 3) == AT(*mat, b / 3);
}
static void seams(Mem *mem, const Mesh *t, Ids from, bool pictures, Flags held) {
    const V2s *uv = pictures ? v2s(t, "uv") : NULL;
    const Ids *mat = u32s(t, "mat");
    Words spots;
    Ids first = {0}, spot = {0};
    Flags cut = {0};
    words_open(&spots, mem, 3, from.n);
    for (size_t i = 0; i < from.n; i++) {
        V3 p = corner_at(t, from.p[i]);
        uint32_t k = words_place(&spots, (uint32_t[3]){bits(p.c[0] + 0.f), bits(p.c[1] + 0.f), bits(p.c[2] + 0.f)});
        if (k == first.n) { PUSH(mem, first, from.p[i]); PUSH(mem, cut, 0); }
        if (!alike(uv, mat, AT(first, k), from.p[i])) AT(cut, k) = 1;
        PUSH(mem, spot, k);
    }
    for (size_t i = 0; i < from.n; i++) AT(held, i) = AT(cut, AT(spot, i)) ? THIN_PROTECT : 0;
}

static size_t corners_for(size_t tris) { return tris < SIZE_MAX / 3 ? tris * 3 : SIZE_MAX; }

/// Thinned to a number with more left where `finer` is higher: twice as many triangles for its size are half as far off, so the finest go first, as far as
/// they may go off, and stay from then on while those next to them go further. How far that is for the whole to come to its number is found by halving.
typedef struct { const Points *p; V3s at; Flags held, level; uint32_t top; } Stepped;
static Ids stepped(const Stepped *w, Mem *mem, float error) {
    Ids now = w->p->index;
    Flags held = {0};
    SIZED(mem, held, w->held.n);
    for (uint32_t l = w->top + 1; l-- > 0;) {
        for (size_t i = 0; i < held.n; i++) held.p[i] = (uint8_t)(AT(w->held, i) | (AT(w->level, i) > l ? THIN_LOCK : 0));
        now = thin_checked(mem, now, w->at, (Floats){0}, (Floats){0}, held, 0, error / (float)(1u << l), THIN_ABSOLUTE | THIN_PERMISSIVE);
    }
    return now;
}
/// Each step of the halving is a whole thinning, and which is asked next hangs on how many triangles the last one left. So several are worked out
/// at once, those the halving will come by if the number lies where it is guessed to: a guess gone wrong costs time and changes nothing.
enum { TOP = 10, TURNS = 16, AHEAD = 6 };       // 2 to the 10th is what `finer` may be
typedef struct { float at; Mem own; Ids is; } Tried;
typedef struct { const Stepped *w; Tried *now[AHEAD]; } Trying;
static void tried(void *of, size_t from, size_t to) {
    const Trying *t = of;
    for (size_t i = from; i < to; i++) { Tried *x = t->now[i]; x->is = stepped(t->w, &x->own, exp2f(x->at)); }
}
static Ids thin_finer(Mem *mem, const Points *p, const Mesh *t, V3s at, Flags held, const Floats *finer, size_t tris) {
    Stepped w = {.p = p, .at = at, .held = held};
    for (size_t i = 0; i < p->from.n; i++) {
        const float by = log2f(AT(*finer, AT(t->corners, p->from.p[i])));
        const uint8_t l = (uint8_t)(withinf(by, 0.f, (float)TOP) + .5f);
        PUSH(mem, w.level, l);
        if (l > w.top) w.top = l;
    }
    float lo = log2f(large_of(at)) - 24.f, hi = lo + 24.f;
    // Where it is guessed to lie: between the nearest known to be over the number and under it, as far as their numbers say; before that by how flat a ball of so many is.
    const float most = hi, want = log2f((float)tris);
    float over[2] = {lo, 0.f}, under[2] = {hi, 0.f};
    bool known[2] = {false, false};
    float guess = most + .5f - want;
    const size_t ahead = p->index.n ? (size_t)within(9e7 / (double)p->index.n, 1., AHEAD) : 1;       // each needs room for all of it
    Tried all[TURNS];
    size_t have = 0;
    Ids best = {0};
    for (int k = 0; k < TURNS; k++) {
        const float mid = k ? (lo + hi) / 2.f : hi;
        size_t x = 0;
        while (x < have && all[x].at != mid) x++;
        if (x == have) {
            for (size_t i = 0; i < have; i++) mem_close(&all[i].own);
            have = 0;
            Trying now = {.w = &w};
            float a = lo, b = hi, next = mid;
            // Of the last two steps there are three in all: no guess is needed.
            const bool last = k == TURNS - 2 && ahead > 2;
            const float ends[3] = {mid, (lo + mid) / 2.f, (mid + hi) / 2.f};
            for (int j = k; last ? have < 3 : j < TURNS && have < ahead; j++) {
                if (last) next = ends[have];
                all[have].at = next;
                mem_open(&all[have].own);
                now.now[have] = &all[have];
                have++;
                if (j && next < guess) a = next; else b = next;
                next = (a + b) / 2.f;
            }
            share(have, 1, (unsigned)have, tried, &now);
            for (size_t i = 0; i < have; i++) {
                const size_t n = all[i].is.n / 3;
                const float y = log2f((float)(n ? n : 1));
                if (n > tris) { if (!known[0] || all[i].at > over[0]) { over[0] = all[i].at; over[1] = y; known[0] = true; } }
                else if (n && (!known[1] || all[i].at < under[0])) { under[0] = all[i].at; under[1] = y; known[1] = true; }
            }
            if (known[0] && known[1] && over[1] > under[1]) guess = over[0] + (under[0] - over[0]) * (over[1] - want + .01f) / (over[1] - under[1]);
            else if (known[0]) guess = over[0] + (over[1] - want);
            x = 0;
        }
        const Ids is = all[x].is;
        if (is.n / 3 > tris || !is.n) { if (is.n) lo = mid; else hi = mid; }
        else {
            hi = mid;
            if (is.n >= best.n) { best.n = 0; for (size_t i = 0; i < is.n; i++) PUSH(mem, best, is.p[i]); }
        }
        // Seams alone keep it from its number: then as it is thinned without this.
        if (!k && !best.n && is.n) break;
        if (best.n / 3 >= tris - tris / 50) break;
    }
    for (size_t i = 0; i < have; i++) mem_close(&all[i].own);
    return best;
}

/// `loose`: 1 may move along its seams, 3 minds only where its stuffs meet, 2 may give them up too: where it was sculpted and they alone keep it from its number, and what moves at once.
static Why thinned_to(Mem *mem, const Mesh *m, size_t tris, float error, int loose, const V3s *poses, size_t n, const Floats *finer, size_t *more, Mesh *out) {
    Mem own;
    mem_open(&own);
    Why bad = NULL;
    Mesh t = mesh_triangulate(&own, m);
    const Layer *uv = mesh_layer(&t, "uv"), *mat = mesh_layer(&t, "mat");
    if (loose && ((uv && uv->data.kind == OF_V2 && uv->by != BY_CORNER) || (mat && mat->data.kind == OF_U32 && mat->by != BY_FACE))) bad = "a mesh to be thinned has its picture or its stuffs by something else than corners and faces";
    if (n > MOST_POSES) n = MOST_POSES;
    for (size_t k = 0; k < n; k++) if (poses[k].n < t.at.n) bad = "a pose has not all of a mesh's points";
    if (!bad) {
        Points p = own_points(&own, &t);
        V3s at = places(&own, &t, p.from);
        Flags held = flags(&own, at.n);
        if (loose == 1 || (loose && !n)) seams(&own, &t, p.from, loose != 3, held);
        Floats wears = {0}, weights = {0};
        if (n) {
            // All of them together count as much as how it stands. What is not a place counts in shares of how large the whole is.
            float much = sqrtf(1.f / (float)n) / large_of(at);
            SIZED(&own, weights, n * 3);
            FILL(weights, much);
            for (size_t i = 0; i < p.from.n; i++) for (size_t k = 0; k < n; k++) { V3 q = AT(poses[k], AT(t.corners, p.from.p[i])); for (int c = 0; c < 3; c++) PUSH(&own, wears, q.c[c]); }
        }
        Ids kept = {0};
        if (finer) kept = thin_finer(&own, &p, &t, at, held, finer, tris);
        if (!kept.n) kept = thin_checked(&own, p.index, at, wears, weights, held, corners_for(tris), error > 0.f ? error : FLT_MAX, loose ? THIN_ABSOLUTE | THIN_PERMISSIVE : THIN_ABSOLUTE);
        // Of what was sculpted, cut where it is sharp: where seams are most of what is left they keep it from its number: then they may go too, and `on_one_piece` lays what is torn.
        if (loose == 2 && !n && kept.n / 3 > tris + tris / 4 && net_marked(m)) {
            FILL(held, 0);
            const Ids less = thin_checked(&own, p.index, at, wears, weights, held, corners_for(tris), error > 0.f ? error : FLT_MAX, THIN_ABSOLUTE | THIN_PERMISSIVE);
            if (less.n && less.n < kept.n) kept = less;
        }
        if (!kept.n) bad = NOTHING;
        else {
            if (n) unsplintered(&own, kept, at);
            *out = picked(mem, &t, p.from, kept);
            if (loose) on_one_piece(&own, &t, p, kept, loose == 3, 8, out);
            const size_t had = faces_of(out);
            // Its collapses let two sheets of a skin come to share an edge. Not of what moves, or whose corners say which point each was: there every
            // point has to stay one it had.
            bool same = n > 0;
            for (size_t l = 0; l < t.layers.n; l++) same |= AT(t.layers, l).by == BY_CORNER && AT(t.layers, l).data.kind == OF_U32;
            if (!same && net_unpinched(mem, &t, out, 8) && faces_of(out) > had) *more = faces_of(out) - had;
        }
    }
    mem_close(&own);
    return bad;
}

static Why thinned(Mem *mem, const Mesh *m, size_t tris, float error, int loose, const V3s *poses, size_t n, const Floats *finer, Mesh *out) {
    size_t more = 0;
    Why bad = thinned_to(mem, m, tris, error, loose, poses, n, finer, &more, out);
    // What parting two sheets added is taken away elsewhere: as many as were asked for is the most.
    for (size_t aim = tris, turn = 0; !bad && more && faces_of(out) > tris && error <= 0.f && turn < 3; turn++) {
        const size_t over = faces_of(out) - tris;
        if (aim <= over * 4) break;
        aim -= over + over / 8;
        more = 0;
        bad = thinned_to(mem, m, aim, error, loose, poses, n, finer, &more, out);
    }
    return bad;
}

Why solid_fewer(Mem *mem, const Mesh *m, size_t tris, float error, Mesh *out) { return thinned(mem, m, tris, error, error <= 0.f, NULL, 0, NULL, out); }   // a count is what was asked: seams may go to reach it
Why solid_fewer_sewn(Mem *mem, const Mesh *m, size_t tris, Mesh *out) { return thinned(mem, m, tris, 0.f, false, NULL, 0, NULL, out); }
Why solid_fewer_far(Mem *mem, const Mesh *m, size_t tris, Mesh *out) { return thinned(mem, m, tris, 0.f, 2, NULL, 0, NULL, out); }
Why solid_fewer_over(Mem *mem, const Mesh *m, size_t tris, Mesh *out) { return thinned(mem, m, tris, 0.f, 3, NULL, 0, NULL, out); }
Why solid_fewer_posed(Mem *mem, const Mesh *m, size_t tris, const V3s *poses, size_t n, bool loose, Mesh *out) { return thinned(mem, m, tris, 0.f, loose, poses, n, NULL, out); }
Why solid_fewer_within(Mem *mem, const Mesh *m, size_t tris, float error, const V3s *poses, size_t n, int loose, Mesh *out) { return thinned(mem, m, tris, error, loose, poses, n, NULL, out); }

Why solid_fewer_finer(Mem *mem, const Mesh *m, size_t tris, const Floats *finer, Mesh *out) {
    float least_ = FLT_MAX;
    for (size_t i = 0; i < finer->n; i++) { const float x = finer->p[i]; if (!(x > 0.f && x <= 1000.f)) return "how much finer a point is to stay is above 0 and at most 1000"; least_ = leastf(least_, x); }
    if (finer->n != m->at.n) return "how much finer is not told of every point";
    Mem own;
    mem_open(&own);
    // Told as so many times what is left coarsest: that alone counts.
    Floats f = {0};
    SIZED(&own, f, finer->n);
    for (size_t i = 0; i < f.n; i++) f.p[i] = finer->p[i] / least_;
    const Why bad = thinned(mem, m, tris, 0.f, true, NULL, 0, &f, out);
    mem_close(&own);
    return bad;
}

Why solid_fewer_flat(Mem *mem, const Mesh *m, size_t tris, Mesh *out) {
    static const float TILT = 0.006f;       // how it is turned counts as well as where it is: along a fold a shine shows a tilt first
    Mem own;
    mem_open(&own);
    Why bad = NULL;
    Mesh t = mesh_triangulate(&own, m);
    const V2s *uv = v2s(&t, "uv");
    if (!uv) bad = "a sheet has no flat shape";
    else if (uv->n < t.corners.n) bad = "a sheet's flat shape is not told by its corners";
    else {
        Words seen;
        Ids from = {0}, index = {0};
        words_open(&seen, &own, 3, t.at.n);
        for (size_t c = 0; c < t.corners.n; c++) {
            V2 u = AT(*uv, c);
            uint32_t k = words_place(&seen, (uint32_t[3]){AT(t.corners, c), bits(u.c[0]), bits(u.c[1])});
            if (k == from.n) PUSH(&own, from, (uint32_t)c);
            PUSH(&own, index, k);
        }
        Ids on = zeroes_u32(&own, t.at.n);
        for (size_t i = 0; i < from.n; i++) AT(on, AT(t.corners, from.p[i]))++;
        Flags sewn = flags(&own, from.n);
        V3s flat = {0}, n = solid_normals(&own, &t);
        Floats wears = {0}, weights = {0};
        for (size_t i = 0; i < from.n; i++) {
            uint32_t v = AT(t.corners, from.p[i]);
            V2 u = AT(*uv, from.p[i]);
            sewn.p[i] = AT(on, v) > 1;
            PUSH(&own, flat, v3(u.c[0], u.c[1], 0.f));
            for (int k = 0; k < 3; k++) PUSH(&own, wears, AT(t.at, v).c[k]);
            for (int k = 0; k < 3; k++) PUSH(&own, wears, AT(n, v).c[k]);
        }
        for (int k = 0; k < 6; k++) PUSH(&own, weights, k < 3 ? 1.f : TILT);
        Ids kept = thin_checked(&own, index, flat, wears, weights, sewn, corners_for(tris), FLT_MAX, THIN_ABSOLUTE);
        if (kept.n) *out = picked(mem, &t, from, kept); else bad = NOTHING;
    }
    mem_close(&own);
    return bad;
}

Why solid_fewer_turned(Mem *mem, const Mesh *m, float error, Mesh *out) {
    static const float TILT = 4.f;          // what a turn by one radian is worth, in lengths of `error`
    Mem own;
    mem_open(&own);
    Why bad = NULL;
    Mesh t = mesh_triangulate(&own, m);
    const Layer *y = mesh_layer(&t, "normal");
    if (!y || y->data.kind != OF_V3) bad = solid_fewer(mem, m, 0, error, out);
    else {
        Points p = own_points(&own, &t);
        V3s at = places(&own, &t, p.from);
        Floats ways = {0}, weights = {0};
        for (size_t i = 0; i < p.from.n; i++) {
            uint32_t c = p.from.p[i];
            V3 n = AT(y->data.v3, y->by == BY_POINT ? AT(t.corners, c) : y->by == BY_FACE ? c / 3 : c);
            for (int k = 0; k < 3; k++) PUSH(&own, ways, n.c[k]);
        }
        float much = TILT * error / large_of(at);           // it counts what is not a place in shares of how large the whole is
        for (int k = 0; k < 3; k++) PUSH(&own, weights, much);
        Ids kept = thin_checked(&own, p.index, at, ways, weights, flags(&own, at.n), 0, error, THIN_ABSOLUTE);
        if (kept.n) *out = picked(mem, &t, p.from, kept); else bad = NOTHING;
    }
    mem_close(&own);
    return bad;
}

Why solid_fewer_of(Mem *mem, const Mesh *m, Flags which, float error, Mesh *out) {
    Mem own;
    mem_open(&own);
    Why bad = NULL;
    Mesh t = mesh_triangulate(&own, m);
    size_t n = faces_of(&t);
    if (which.n < n) bad = "not every triangle is said to be thinned or not";
    else {
        Points p = own_points(&own, &t);
        Flags held = flags(&own, t.at.n), locks = flags(&own, p.from.n);
        Ids kept = {0}, go = {0};
        for (size_t f = 0; f < n; f++) for (size_t k = 0; k < 3; k++) {
            if (AT(which, f)) PUSH(&own, go, AT(p.index, f * 3 + k));
            else { AT(held, AT(t.corners, f * 3 + k)) = 1; PUSH(&own, kept, AT(p.index, f * 3 + k)); }
        }
        for (size_t i = 0; i < p.from.n; i++) locks.p[i] = AT(held, AT(t.corners, p.from.p[i])) ? THIN_LOCK : 0;
        Ids left = thin_checked(&own, go, places(&own, &t, p.from), (Floats){0}, (Floats){0}, locks, 0, error, THIN_ABSOLUTE);
        for (size_t i = 0; i < left.n; i++) PUSH(&own, kept, left.p[i]);
        if (kept.n) *out = picked(mem, &t, p.from, kept); else bad = NOTHING;
    }
    mem_close(&own);
    return bad;
}
