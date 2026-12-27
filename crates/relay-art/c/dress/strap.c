// src/rig/strap.rs in C.
#define Lie ForgeLie                                          // both forge/ and motion/ have one
#include "forge/in.h"
#undef Lie
#include "dress/strap.h"

#define FAR 0.45f                                             // how far from a strap's middle what it lies on is looked for
typedef struct { bool other; size_t plate, lame; } Goes;      // with a lame of its own plate, or of another
#define OWN(l) ((Goes){false, 0, l})
/// One strap: from where to where round what, and what it hangs on.
typedef struct {
    V3 mid, along, ends[2];                                   // it lies in the plane through `mid` across `along`, from the one place to the other
    bool has_not, has_buckle, shut, has_far;                  // shut: all the way round, from the first of its ends to that again
    V3 not;                                                   // it goes the way round that does not pass this place
    float wide, buckle;
    Goes hang[2];                                             // what its two halves go with
    float split[2];                                           // where along it the leather between the two gives; both the same: it does not
    float room;                                               // how much farther out than its ends it may go
    Goes far;                                                 // what it goes with where it is on the far side of the limb, both its ends being the plate's
} Round;
LIST(Round, Rounds);

// ---- a line drawn tight over what is there
typedef struct { const Round *w; V3 n, e1, e2; float whole; size_t steps; } Plane;
static V3 flat(const Round *w, V3 n, V3 p) { V3 d = sub(p, w->mid); return sub(d, mul(n, dot(d, n))); }
static float turn_of(const Plane *a, V3 p) { V3 d = flat(a->w, a->n, p); float x = atan2f(dot(d, a->e2), dot(d, a->e1)); return x < 0.f ? x + FTAU : x; }
static float angle_at(const Plane *a, size_t i) { return a->whole * (float)i / (float)a->steps; }
static V3 way_at(const Plane *a, size_t i) { float x = angle_at(a, i), s = sinf(x), o = cosf(x); return add(mul(a->e1, o), mul(a->e2, s)); }
static V3 put_at(const Plane *a, size_t i, float r, float off) { return add(add(a->w->mid, mul(a->n, off)), mul(way_at(a, i), r)); }
typedef struct { long i; float p[2]; } Corner;
LIST(Corner, Corners);
/// How far out it is all along, `off` to a side; false: nothing is there.
static bool row_of(Mem *m, const Plane *a, const Bvh *tree, float far, float off, Floats *out) {
    V3 c = add(a->w->mid, mul(a->n, off));
    Floats got = {0}; Flags has = {0};
    SIZED(m, got, a->steps + 1); SIZED(m, has, a->steps + 1);
    for (size_t i = 0; i <= a->steps; i++) {
        V3 d = way_at(a, i);
        Hit h;
        has.p[i] = bvh_ray(tree, add(c, mul(d, far)), mul(d, -1.f), far, &h);
        got.p[i] = has.p[i] ? far - h.t : 0.f;
    }
    // Tight: no place of it is inside a line between two others. One that is shut is tight where it meets itself too: half of it once more,
    // before and after.
    Corners hull = {0};
    long n = (long)a->steps, more = a->w->shut ? n / 2 : 0;
    for (long j = -more; j <= n + more; j++) {
        size_t i = (size_t)(a->w->shut ? ((j % n) + n) % n : j);
        if (!has.p[i]) continue;
        float x = angle_at(a, i), p[2] = {cosf(x) * got.p[i], sinf(x) * got.p[i]};
        while (hull.n > 1) {
            const float *q = hull.p[hull.n - 2].p, *b = hull.p[hull.n - 1].p;
            if ((b[0] - q[0]) * (p[1] - b[1]) - (b[1] - q[1]) * (p[0] - b[0]) > 0.f) break;
            hull.n--;
        }
        PUSH(m, hull, (Corner){j, {p[0], p[1]}});
    }
    if (hull.n < 2) return false;
    // Read again all along.
    SIZED(m, *out, a->steps + 1);
    size_t k = 0;
    for (size_t i = 0; i <= a->steps; i++) {
        while (k < hull.n && hull.p[k].i <= (long)i) k++;
        size_t at = few(k, 1, hull.n - 1);
        const float *p = AT(hull, at - 1).p, *q = AT(hull, at).p;
        float x = angle_at(a, i), d[2] = {cosf(x) * 1.f, sinf(x) * 1.f}, e[2] = {q[0] - p[0], q[1] - p[1]};
        float c0 = d[0] * e[1] - d[1] * e[0];
        out->p[i] = fabsf(c0) < 1e-6f ? hypotf(p[0], p[1]) : withinf((p[0] * e[1] - p[1] * e[0]) / c0, 0.f, FAR);
    }
    return true;
}
/// And the way out all along it.
static bool taut(Mem *m, Tri3s tris, const Round *w, unsigned threads, V3s *line, V3s *up) {
    Plane a = {.w = w, .n = unit(w->along)};
    // Of this limb alone: a chest beside an arm, the other thigh, are none of what it goes round.
    float far = mostf(mostf(0.f, len(flat(w, a.n, w->ends[0]))), len(flat(w, a.n, w->ends[1])));
    far = leastf(far * w->room + 0.02f, FAR);
    Tri3s near = {0};
    for (size_t i = 0; i < tris.n; i++) {
        bool is = true;
        for (int k = 0; k < 3 && is; k++) { V3 p = tris.p[i].p[k]; is = fabsf(dot(sub(p, w->mid), a.n)) < w->wide * 1.5f + 0.02f && len(flat(w, a.n, p)) < far; }
        if (is) PUSH(m, near, tris.p[i]);
    }
    if (!near.n) return false;
    Bvh tree = bvh_new(m, near, threads);
    a.e1 = unit(flat(w, a.n, w->ends[0]));
    a.e2 = cross(a.n, a.e1);
    a.whole = turn_of(&a, w->ends[1]);
    if (w->has_not ? turn_of(&a, w->not) < a.whole : a.whole > FPI) { a.e2 = mul(a.e2, -1.f); a.whole = FTAU - a.whole; }
    if (w->shut) a.whole = FTAU;
    a.steps = few(spot(ceilf(a.whole / 0.035f)), 10, 180);
    float h = w->wide * 0.46f;
    static const float K[5] = {-1.f, -0.5f, 0.f, 0.5f, 1.f};
    Floats rows[5] = {0};
    bool has[5];
    for (int k = 0; k < 5; k++) has[k] = row_of(m, &a, &tree, far, h * K[k], &rows[k]);
    if (!has[0] || !has[4]) return false;
    const float *l = rows[0].p, *r = rows[4].p;
    // It lies tilted as the ground under its two edges is, and over all there is between them.
    Floats mid = FLOATS(a.steps + 1, i, ({
        float tilt = (r[i] - l[i]) / (2.f * h), top = 0.f;
        for (int k = 0; k < 5; k++) if (has[k]) top = mostf(top, rows[k].p[i] - tilt * (h * K[k]));
        top; }));
    for (int n = 0; n < 3; n++) {
        float was = mid.p[0];
        for (size_t i = 1; i < a.steps; i++) { float own = mid.p[i]; mid.p[i] = mostf(own, (was + 2.f * own + mid.p[i + 1]) / 4.f); was = own; }
    }
    *line = LINE(a.steps + 1, i, put_at(&a, i, mid.p[i], 0.f));
    *up = LINE(a.steps + 1, i, ({
        V3 along = sub(line->p[i < a.steps ? i + 1 : a.steps], line->p[i ? i - 1 : 0]);
        V3 over = sub(put_at(&a, i, mid.p[i] + (r[i] - l[i]) / 2.f, h), put_at(&a, i, mid.p[i] - (r[i] - l[i]) / 2.f, -h));
        V3 u = unit(cross(along, over));
        dot(u, sub(line->p[i], w->mid)) < 0.f ? mul(u, -1.f) : u; }));
    return true;
}

/// What was made of one stuff (loft_mesh) as a plate has it: `on` says which lame each of its points goes with.
static void stuff(Mem *m, Mesh *o, uint32_t mat, Floats on) {
    size_t faces = faces_of(o);
    mesh_set(m, o, SHEET_HANG, BY_POINT, &(Data){.kind = OF_F32, .f32 = on});
    mesh_set(m, o, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = MANY_OF(Ids, faces, i, mat)});
    mesh_set(m, o, "worn", BY_FACE, &(Data){.kind = OF_U32, .u32 = MANY_OF(Ids, faces, i, (uint32_t)0)});
    mesh_set(m, o, "rand", BY_FACE, &(Data){.kind = OF_F32, .f32 = FLOATS(faces, i, 0.f)});
}
/// One of a frame's rows, as far down it as asked: its axis, its left edge, its middle and its right edge.
static LameRow row(const LameFrame *f, float v) {
    float x = withinf(v, 0.f, 1.f) * (float)(f->rows.n - 1);
    size_t i = spot(x);
    if (i > f->rows.n - 2) i = f->rows.n - 2;
    LameRow o;
    for (int k = 0; k < 4; k++) o.c[k] = lerp(AT(f->rows, i).c[k], AT(f->rows, i + 1).c[k], x - (float)i);
    return o;
}

// ---- where a plate has them
typedef struct { const StrapPlate *p; size_t n; } Plates;
static size_t of_name(Plates l, const char *name) { for (size_t i = 0; i < l.n; i++) if (!strcmp(l.p[i].name, name)) return i; return NO_BONE; }
static const LameFrame *frame_of(const PlateMade *p, size_t lame) { return &AT(p->frames, lame); }
/// Across its open side, `v` down it.
static Round round_it(const PlateMade *made, size_t lame, float v, float wide) {
    const LameFrame *f = frame_of(made, lame);
    LameRow r = row(f, v), a = row(f, v - 0.12f), b = row(f, v + 0.12f);
    return (Round){.mid = r.c[0], .along = sub(b.c[0], a.c[0]), .ends = {r.c[1], r.c[3]}, .has_not = true, .not = r.c[2], .wide = wide, .has_buckle = true, .buckle = 0.24f, .hang = {OWN(lame), OWN(lame)}, .split = {1.f, 1.f}, .room = 1.35f};
}
static Rounds ways_of(Mem *m, const RPlateRecipe *p, const char *name, const PlateMade *made, Plates plates, bool gorget, float k) {
    Rounds out = {0};
    size_t base = strlen(name), last = made->frames.n - 1, many = p->straps ? p->straps->many : 0;
    if (base >= 2 && (!strcmp(name + base - 2, "_l") || !strcmp(name + base - 2, "_r"))) base -= 2;
    #define NAMED(s) (base == sizeof(s) - 1 && !strncmp(name, s, base))
    #define ROUND_IT(lame, v, w) PUSH(m, out, round_it(made, lame, v, (w) * k))
    size_t front = of_name(plates, "breastplate");
    if (NAMED("backplate") && front != NO_BONE) {
        const LameFrame *f = frame_of(plates.p[front].made, 0), *g = frame_of(made, 0);
        for (int s = 1; s <= 3; s += 2) {
            // At its side, under the arm: the left edge of the one is at the right of the other.
            LameRow a = row(f, 0.70f), b = row(g, 0.70f);
            PUSH(m, out, (Round){.mid = mul(add(a.c[0], b.c[0]), 0.5f), .along = v3(0.f, 0.f, 1.f), .ends = {lerp(a.c[s], a.c[2], 0.16f), lerp(b.c[4 - s], b.c[2], 0.16f)}, .wide = 0.022f * k, .has_buckle = true, .buckle = 0.4f, .hang = {OWN(0), OWN(0)}, .split = {1.f, 1.f}, .room = 1.35f});
            // Over its shoulder; a gorget lies over them there.
            if (gorget) continue;
            a = row(f, 0.07f); b = row(g, 0.05f);
            V3 e = lerp(a.c[2], a.c[s], 0.86f), q = lerp(b.c[2], b.c[4 - s], 0.86f), mid = add(mul(add(e, q), 0.5f), v3(0.f, 0.f, -0.05f * k));
            PUSH(m, out, (Round){.mid = mid, .along = cross(sub(e, mid), sub(q, mid)), .ends = {e, q}, .wide = 0.026f * k, .has_buckle = true, .buckle = 0.3f, .hang = {OWN(0), OWN(0)}, .split = {1.f, 1.f}, .room = 2.2f});
        }
    } else if (NAMED("belt")) {
        // Its two ends meet at the back, where nobody buckles one.
        const LameFrame *f = frame_of(made, 0);
        LameRow r = row(f, 0.5f);
        V3 back = sub(mul(r.c[0], 2.f), r.c[2]);
        PUSH(m, out, (Round){.mid = r.c[0], .along = sub(row(f, 1.f).c[0], row(f, 0.f).c[0]), .ends = {back, back}, .wide = 0.043f * k, .has_buckle = true, .buckle = 0.5f, .hang = {OWN(0), OWN(0)}, .split = {1.f, 1.f}, .room = 2.f, .shut = true});
    } else if (NAMED("breastplate")) {
        if (p->straps && p->straps->alone) { ROUND_IT(0, 0.5f, 0.026f); ROUND_IT(0, 0.78f, 0.026f); }
    } else if (NAMED("cuisse")) { ROUND_IT(0, 0.24f, 0.022f); ROUND_IT(0, 0.72f, 0.022f); }
    else if (NAMED("greave")) { ROUND_IT(0, 0.2f, 0.015f); ROUND_IT(0, 0.68f, 0.015f); }
    else if (NAMED("vambrace")) { ROUND_IT(0, 0.24f, 0.012f); ROUND_IT(0, 0.72f, 0.012f); }
    else if (NAMED("rerebrace")) ROUND_IT(0, 0.5f, 0.013f);
    else if (NAMED("gorget")) {}                              // held by what is on its edges (`shut`)
    else if (NAMED("pauldron")) {
        // Its last lame slides on the arm as that goes up, and the leather round the arm stays where it is.
        Round w = round_it(made, last, 0.76f, 0.018f * k);
        size_t arm = of_name(plates, rig_words(m, "rerebrace%s", name + base));
        if (arm != NO_BONE) { w.has_far = true; w.far = (Goes){true, arm, 0}; }
        PUSH(m, out, w);
    } else if (NAMED("tasset")) {
        // Two, down from the last of the faulds over its own upper edge. It turns at that edge, and there the leather gives.
        size_t on = of_name(plates, "faulds");
        if (on == NO_BONE) on = of_name(plates, "belt");
        if (on == NO_BONE) return out;
        LameRow r = row(frame_of(made, 0), 0.06f);
        for (int s = 1; s <= 3; s += 2) {
            V3 at = lerp(r.c[2], r.c[s], 0.5f), d = sub(at, r.c[0]), away = unit(v3(X(d), Y(d), 0.f));
            PUSH(m, out, (Round){.mid = sub(at, mul(away, 0.22f)), .along = cross(away, v3(0.f, 0.f, 1.f)), .ends = {add(at, v3(0.f, 0.f, 0.036f * k)), add(at, v3(0.f, 0.f, -0.032f * k))}, .wide = 0.017f * k, .has_buckle = true, .buckle = 0.26f,
                .hang = {{true, on, plates.p[on].made->frames.n - 1}, OWN(0)}, .split = {0.40f, 0.66f}, .room = 1.35f});
        }
    } else if (p->lames <= 1) { for (size_t i = 0; i < many; i++) ROUND_IT(0, ((float)i + 0.6f) / ((float)many + 0.2f), 0.02f); }
    else { size_t n = least_of(many, made->frames.n); for (size_t i = 0; i < n; i++) ROUND_IT(i * last / (n < 2 ? 1 : n - 1), 0.55f, 0.018f); }
    #undef NAMED
    #undef ROUND_IT
    return out;
}

// ---- a gorget's two halves
/// Where they meet on one shoulder. `over`: over the edge, towards the other half.
typedef struct { V3 edge, over, along, out; float k; } Meets;
static bool onto(const Bvh *tree, V3 p, V3 out, float k, V3 *at) {
    Hit h;
    if (!bvh_ray(tree, add(p, mul(out, 0.06f * k)), mul(out, -1.f), 0.12f * k, &h)) return false;
    *at = add(p, mul(out, 0.06f * k - h.t));
    return true;
}
static bool place_on(const Meets *s, const Bvh *tree, float x, float y, float up, V3 *at) {
    if (!onto(tree, add(s->edge, add(mul(s->over, x * s->k), mul(s->along, y * s->k))), s->out, s->k, at)) return false;
    *at = add(*at, mul(s->out, up * s->k));
    return true;
}
/// Up over the roll of the edge from the one to the other: as wide at `t` of its way as wide + more * t + swell * sin(t * pi).
static void leaf(Loft *k, const Meets *s, const Bvh *tree, float from, float to, V3 first, float wide, float more, float swell) {
    Mem *m = k->m;
    V3s line = {0};
    PUSH(m, line, first);
    for (int i = 0; i <= 5; i++) { V3 p; if (place_on(s, tree, from + (to - from) * (float)i / 5.f, 0.f, 0.0012f, &p)) PUSH(m, line, p); }
    if (line.n < 4) return;
    BAND(k, line, LINE(line.n, i, s->out), 0.0018f * s->k, true, t, (swell != 0.f ? wide + swell * sinf(t * FPI) : more != 0.f ? wide + more * t : wide) * s->k);
}
static void rivet_on(Loft *k, const Meets *s, const Bvh *tree, float x, float y, float r, bool washer) { V3 p; if (place_on(s, tree, x, y, 0.0019f, &p)) join_rivet(k, p, s->out, r * s->k, washer); }
/// What holds the two halves together where they meet on the shoulders: a hinge on its left, and on its right a hasp that goes over a pin which
/// is turned across it.
static void shut(const PlateMade *front, const PlateMade *back, float k, Loft *o, unsigned threads) {
    Mem *m = o->m;
    Bvh fore = bvh_new(m, front->outer, threads), aft = bvh_new(m, back->outer, threads);
    for (int side = 1; side <= 3; side += 2) {
        const LameFrame *f = frame_of(front, 0);
        LameRow r = row(f, 0.5f);
        V3 c = r.c[0], e = r.c[side], edge = e, low, high, p;
        Meets s = {.k = k, .along = unit(sub(row(f, 0.62f).c[side], row(f, 0.38f).c[side]))};
        V3 d = sub(e, c);
        s.out = unit(sub(d, mul(s.along, dot(d, s.along))));
        s.over = cross(s.out, s.along);
        if (dot(s.over, sub(e, r.c[2])) < 0.f) s.over = mul(s.over, -1.f);
        bool any = false;
        for (int i = 0; i < 60; i++) { V3 q = add(e, mul(s.over, (float)i * 0.001f * k)); if (!onto(&fore, q, s.out, k, &p)) break; edge = q; any = true; }
        if (!any) continue;
        s.edge = edge;
        if (!place_on(&s, &aft, 0.0085f, 0.f, 0.0032f, &low)) continue;
        if (!place_on(&s, &fore, -0.0005f, 0.f, 0.0052f, &high)) high = low;
        if (side == 1) {
            leaf(o, &s, &aft, 0.013f, 0.028f, low, 0.024f, 0.f, 0.f);
            leaf(o, &s, &fore, -0.008f, -0.024f, high, 0.024f, 0.f, 0.f);
            // Its knuckles, on one pin.
            FOR(float, y, -0.0088f, 0.f, 0.0088f) {
                static const float D[5] = {-0.0041f, -0.0036f, 0.f, 0.0036f, 0.0041f};
                BAR(o, LINE(5, i, add(lerp(low, high, 0.45f), mul(s.along, (y + D[i]) * k))), 14, t, 0.0038f * k);
            }
            FOR(float, y, -0.0072f, 0.0072f) { rivet_on(o, &s, &aft, 0.0215f, y, 0.0021f, false); rivet_on(o, &s, &fore, -0.0175f, y, 0.0021f, false); }
        } else {
            leaf(o, &s, &fore, -0.008f, -0.026f, high, 0.012f, 0.008f, 0.f);
            leaf(o, &s, &aft, 0.013f, 0.026f, high, 0.012f, 0.f, 0.003f);
            FOR(float, y, -0.005f, 0.005f) rivet_on(o, &s, &fore, -0.020f, y, 0.0021f, false);
            rivet_on(o, &s, &aft, 0.0195f, 0.f, 0.0034f, true);
            if (place_on(&s, &aft, 0.0195f, 0.f, 0.0062f, &p)) {
                static const float Y5[5] = {-0.0085f, -0.004f, 0.f, 0.004f, 0.0085f};
                BAR(o, LINE(5, i, add(p, mul(s.along, Y5[i] * k))), 10, t, (0.0021f - 0.0008f * (1.f - fabsf(t * 2.f - 1.f))) * k);
            }
        }
    }
}

static float number_of(Mem *m, StrapOns *other, size_t own, Goes g) {
    if (!g.other) return (float)g.lame + 1.f;
    size_t i = 0;
    while (i < other->n && !(other->p[i].plate == g.plate && other->p[i].lame == g.lame)) i++;
    if (i == other->n) PUSH(m, *other, (StrapOn){g.plate, g.lame});
    return (float)(own + i) + 1.f;
}
static bool lies_on(const RPlateRecipe *p, const char *name, const char *other) {
    bool above = false;
    for (size_t i = 0; i < p->above.n; i++) above = above || recipe_is(p->above.p[i], other);
    #define STARTS(s, with) !strncmp(s, with, sizeof(with) - 1)
    return (above && !(STARTS(name, "pauldron") && !STARTS(other, "rerebrace"))) || (!strcmp(name, "backplate") && !strcmp(other, "breastplate")) || (STARTS(name, "tasset") && STARTS(other, "fauld"));
    #undef STARTS
}
static bool rows_are_there(const PlateMade *p) { for (size_t i = 0; i < p->frames.n; i++) if (p->frames.p[i].rows.n < 2) return false; return p->frames.n > 0; }

bool strap_make(Mem *m, const RPlateRecipe *p, const PlateMade *made, const StrapPlate *before, size_t many, bool gorget, Tri3s under, float k, const uint32_t mats[2], unsigned threads, StrapsMade *out) {
    *out = (StrapsMade){0};
    Plates plates = {before, many};
    const char *name = rig_words(m, "%.*s", (int)p->name.n, p->name.p ? p->name.p : "");
    size_t back = of_name(plates, "gorget_back");
    // A helmet's plate has no lines to go by.
    if (!rows_are_there(made)) return false;
    if (!strcmp(name, "gorget") && back != NO_BONE) {
        Loft metal = loft_new(m);
        shut(made, plates.p[back].made, k, &metal, threads);
        if (loft_none(&metal)) return false;
        out->mesh = loft_mesh(&metal, threads);
        stuff(m, &out->mesh, mats[1], FLOATS(out->mesh.at.n, i, 1.f));
        return true;
    }
    Rounds ways = ways_of(m, p, name, made, plates, gorget, k);
    if (!ways.n) return false;
    Tri3s tris = {0};
    APPEND(tris, under);
    APPEND(tris, made->outer);
    // What it is buckled to, and what it lies on.
    for (size_t i = 0; i < many; i++) if (lies_on(p, name, before[i].name)) APPEND(tris, before[i].made->outer);
    EACH(Round, w, ways) {
        V3s line, up;
        if (!taut(m, tris, &w, threads, &line, &up)) continue;
        Loft of[3] = {loft_new(m), loft_new(m), loft_new(m)};      // hide, metal, thread
        join_strap(&(Strap){.line = line, .up = up, .wide = w.wide, .thick = leastf((w.shut ? 0.0032f : 0.0024f) * k, w.wide * 0.14f), .has_buckle = w.has_buckle, .buckle = w.buckle, .rivets = !w.shut}, &of[0], &of[1], &of[2]);
        float hang[2], far_side = 0.f;
        for (int i = 0; i < 2; i++) hang[i] = number_of(m, &out->other, made->frames.n, w.hang[i]);
        if (w.has_far) far_side = number_of(m, &out->other, made->frames.n, w.far);
        // What a point goes with, by where along the strap it is nearest.
        Floats far = {0};
        float whole = 0.f;
        PUSH(m, far, 0.f);
        for (size_t i = 1; i < line.n; i++) { whole += len(sub(line.p[i], line.p[i - 1])); PUSH(m, far, whole); }
        whole = mostf(whole, 1e-6f);
        for (int s = 0; s < 2; s++) {
            if (loft_none(&of[s])) continue;
            Mesh one = loft_mesh(&of[s], threads);
            Floats on = FLOATS(one.at.n, v, ({
                float o = hang[0];
                if (hang[0] != hang[1] || w.has_far) {
                    size_t best = 0; float near = len(sub(line.p[0], one.at.p[v]));
                    for (size_t i = 1; i < line.n; i++) { float d = len(sub(line.p[i], one.at.p[v])); if (rank(d) < rank(near)) { best = i; near = d; } }
                    float x = far.p[best] / whole;
                    if (w.has_far) { x = withinf(leastf(x, 1.f - x) / 0.24f, 0.f, 1.f); o = plate_between(hang[0], far_side, x * x * (3.f - 2.f * x)); }
                    else o = plate_between(hang[0], hang[1], withinf((x - w.split[0]) / mostf(w.split[1] - w.split[0], 1e-6f), 0.f, 1.f));
                }
                o; }));
            stuff(m, &one, mats[s], on);
            if (!faces_of(&out->mesh)) out->mesh = one; else mesh_add(m, &out->mesh, &one);
        }
    }
    return faces_of(&out->mesh) > 0;
}
