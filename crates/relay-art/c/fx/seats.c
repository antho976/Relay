// Where on its fuel a fire sits: places on the wood or the cloth of the thing it is put on, so that a game's small licks come off that and go
// along it, and do not all stand in one disc. The C of src/fx/seats.rs, and of `top` of src/render/draw.rs.
#include "fx/in.h"

enum { MOST = 18, TRIES = 6000, N = 24 };

/// How many of the `N` places a side lie between a triangle's least and most, from which on.
static size_t from_of(float a, float b, float c) { return whole_of(mostf(ceilf(leastf(leastf(a, b), c)), 0.f)); }
static size_t to_of(float a, float b, float c) { return whole_of(leastf(mostf(floorf(mostf(mostf(a, b), c)), -1.f) + 1.f, (float)N)); }
/// The top of something, given its triangles' corners. Seen from above: what is too thin to stand anything on, as the chain a censer hangs by,
/// is not its top. `reach`: how far it reaches.
bool fx_top(const V3 *points, size_t n, V3 *top, float *reach) {
    V3 lo = FAR_UP, hi = FAR_DOWN;
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) { lo.c[k] = leastf(lo.c[k], points[i].c[k]); hi.c[k] = mostf(hi.c[k], points[i].c[k]); }
    if (!n) return false;
    for (int k = 0; k < 3; k++) if (!isfinite(lo.c[k]) || !isfinite(hi.c[k])) return false;
    V3 size = sub(hi, lo);
    float by[2] = {mostf(size.c[0], 1e-9f) / (float)N, mostf(size.c[1], 1e-9f) / (float)N}, high[N * N];
    for (int i = 0; i < N * N; i++) high[i] = -FLT_MAX;
    for (size_t t = 0; t + 3 <= n; t += 3) {
        float a[3], b[3], c[3], *of[3] = {a, b, c};
        for (int k = 0; k < 3; k++) { V3 p = points[t + (size_t)k]; for (int j = 0; j < 2; j++) of[k][j] = (p.c[j] - lo.c[j]) / by[j] - 0.5f; of[k][2] = p.c[2]; }
        float turn = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
        if (fabsf(turn) < 1e-9f) continue;
        for (size_t y = from_of(a[1], b[1], c[1]), y1 = to_of(a[1], b[1], c[1]); y < y1; y++) for (size_t x = from_of(a[0], b[0], c[0]), x1 = to_of(a[0], b[0], c[0]); x < x1; x++) {
            float px = (float)x, py = (float)y, v = ((b[0] - a[0]) * (py - a[1]) - (b[1] - a[1]) * (px - a[0])) / turn, u = ((px - a[0]) * (c[1] - a[1]) - (py - a[1]) * (c[0] - a[0])) / turn;
            if (u >= -1e-4f && v >= -1e-4f && u + v <= 1.0002f) SPOT(high, y * N + x) = mostf(SPOT(high, y * N + x), a[2] + (b[2] - a[2]) * u + (c[2] - a[2]) * v);
        }
    }
    // Where it is three places wide both ways, and how high it is all over that.
    float flat[(N - 2) * (N - 2)], best = -FLT_MAX;
    for (int i = 0; i < (N - 2) * (N - 2); i++) {
        float f = FLT_MAX;
        for (int k = 0; k < 9; k++) f = leastf(f, SPOT(high, (i / (N - 2) + k / 3) * N + i % (N - 2) + k % 3));
        flat[i] = f;
        if (f > -FLT_MAX) best = mostf(best, f);
    }
    *reach = len(size) / 2.f;
    float x = -0.f, y = -0.f;
    size_t near = 0;
    if (best == -FLT_MAX) {
        for (size_t i = 0; i < n; i++) if (points[i].c[2] >= hi.c[2] - size.c[2] * 0.12f) { x += points[i].c[0]; y += points[i].c[1]; near++; }
        float k = 1.f / (float)(near ? near : 1);
        *top = v3(x * k, y * k, hi.c[2]);
        return true;
    }
    // The middle of what is highest.
    for (int i = 0; i < (N - 2) * (N - 2); i++) if (flat[i] > -FLT_MAX && flat[i] >= best - (best - lo.c[2]) * 0.12f) { x += (float)(i % (N - 2)); y += (float)(i / (N - 2)); near++; }
    float k = 1.f / (float)near;
    *top = v3(lo.c[0] + (x * k + 1.5f) * by[0], lo.c[1] + (y * k + 1.5f) * by[1], best);
    return true;
}

/// By the order the Rust's `total_cmp` has: of -0 and 0 the last is more.
static int32_t ordered(float x) { int32_t i; memcpy(&i, &x, 4); return i ^ (int32_t)((uint32_t)(i >> 31) >> 1); }
static bool same(Text a, const char *b) { return b && a.n == strlen(b) && !memcmp(a.p, b, a.n); }

typedef struct { V3 p[3]; } Burns;
LIST(Burns, BurnsList);
static bool seats_on(Mem *mem, Mem *own, const FxAsk *a, const FxThing *t, FxSeats *out) {
    const char *name = a->at.of;
    bool whole = same(t->name, name), of_it = whole;
    for (size_t i = 0; i < t->mats_n; i++) of_it |= same(t->mats[i], name);
    if (!of_it) return false;
    V3s points = {0};
    BurnsList burns = {0};
    const Mesh *m = t->mesh;
    for (size_t f = 0; f + 1 < m->from.n; f++) {
        Text of = {"", 0};
        if (f < t->slot_n && t->slot[f] < t->mats_n) of = t->mats[t->slot[f]];
        if (!whole && !same(of, name)) continue;
        FxStuff stuff = fx_of_name(of);
        size_t from = AT(m->from, f), to = AT(m->from, f + 1);
        for (size_t i = from + 2; i < to; i++) {
            Burns b = {{AT(m->at, AT(m->corners, from)), AT(m->at, AT(m->corners, i - 1)), AT(m->at, AT(m->corners, i))}};
            for (int k = 0; k < 3; k++) PUSH(own, points, b.p[k]);
            if (!whole || stuff == FX_WOOD || stuff == FX_CLOTH) PUSH(own, burns, b);
        }
    }
    V3 place, lo = FAR_UP, hi = FAR_DOWN;
    float none;
    if (!fx_top(points.p, points.n, &place, &none)) return false;
    for (size_t i = 0; i < points.n; i++) for (int k = 0; k < 3; k++) { lo.c[k] = leastf(lo.c[k], points.p[i].c[k]); hi.c[k] = mostf(hi.c[k], points.p[i].c[k]); }
    // As a render puts it (`render::shaped`): a fire of wood among that, any other on top.
    if (!strcmp(a->like.name, "campfire") && hi.c[2] - lo.c[2] < a->size * 1.2f) place = v3((lo.c[0] + hi.c[0]) / 2.f, (lo.c[1] + hi.c[1]) / 2.f, lo.c[2] + a->size * a->like.sunk + 0.01f);
    place = add(place, a->at.at);
    float far = (a->like.base + a->like.slim) * a->wide * a->size * (a->like.sunk > 0.2f ? 1.5f : 1.05f);
    float low = place.c[2] - (a->like.sunk + 0.12f) * a->size, high = place.c[2] + 0.42f * a->size, all = -0.f, sum = 0.f;
    // Many by chance, by how large each face is, then those that lie farthest from each other.
    Floats areas = {0};
    for (size_t i = 0; i < burns.n; i++) { const V3 *p = burns.p[i].p; PUSH(own, areas, len(cross(sub(p[1], p[0]), sub(p[2], p[0])))); }
    for (size_t i = 0; i < areas.n; i++) all += areas.p[i];
    if (all <= 0.f || !burns.n) return false;
    // Its corners three by three, whatever its faces are: so the Rust has it.
    Bvh tree = bvh_new(own, mesh_tri3s(own, m->at, m->corners), 1);
    FxSeats some = {0};
    for (uint32_t k = 0, i = 0; k < TRIES; k++) {
        float want = ((float)k + luck(a->seed, k, 1)) / (float)TRIES * all;
        while ((size_t)i + 1 < areas.n && sum + AT(areas, i) < want) { sum += AT(areas, i); i++; }
        const V3 *p = AT(burns, i).p;
        float x = sqrtf(luck(a->seed, k, 2)), y = luck(a->seed, k, 3);
        V3 at = add(add(mul(p[0], 1.f - x), mul(p[1], x * (1.f - y))), mul(p[2], x * y)), n = unit(cross(sub(p[1], p[0]), sub(p[2], p[0])));
        if (n.c[2] < -0.45f || at.c[2] < low || at.c[2] > high || hypotf(at.c[0] - place.c[0], at.c[1] - place.c[1]) > far) continue;
        // Not where two things touch: there is no air there.
        if (bvh_meets(&tree, add(at, mul(n, 0.002f)), n, 0.02f * a->size)) continue;
        PUSH(own, some, (FxSeat){{sub(at, place), n}});
    }
    // The highest first; of several alike the last, as the Rust's `max_by` has it.
    size_t top = 0;
    for (size_t i = 1; i < some.n; i++) if (ordered(some.p[i].at[0].c[2]) >= ordered(some.p[top].at[0].c[2])) top = i;
    if (some.n) PUSH(mem, *out, AT(some, top));
    // How far each is from those that were taken, kept from one to the next.
    Floats off = {0};
    SIZED(own, off, some.n);
    FILL(off, FLT_MAX);
    while (some.n && out->n < MOST) {
        const FxSeat *o = &AT(*out, out->n - 1);
        size_t next = 0;
        for (size_t i = 0; i < some.n; i++) {
            const FxSeat *s = &AT(some, i);
            AT(off, i) = leastf(AT(off, i), len(sub(o->at[0], s->at[0])) + 0.05f * a->size * (1.f - dot(o->at[1], s->at[1])));
            if (ordered(AT(off, i)) >= ordered(AT(off, next))) next = i;
        }
        if (AT(off, next) < 0.01f * a->size) break;
        PUSH(mem, *out, AT(some, next));
    }
    return true;
}
FxSeats fx_seats(Mem *mem, const FxAsk *a, const FxThing *things, size_t n) {
    FxSeats out = {0};
    if (a->kind != FX_FLAME || !(a->like.churn > 0.f) || !a->has_at || !a->at.of) return out;
    for (size_t i = 0; i < n; i++) {
        Mem own;
        mem_open(&own);
        bool done = seats_on(mem, &own, a, &things[i], &out);
        mem_close(&own);
        if (done) break;
    }
    return out;
}
