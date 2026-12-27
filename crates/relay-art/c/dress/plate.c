// src/rig/plate.rs and plates.rs in C.
#include <float.h>
#include "base/sort.h"
#include "dress/dress.h"
#include "dress/plate.h"
#include "dress/wear.h"
#include "forge/helm.h"
#include "forge/lists.h"

void solid_box_uv(Mem *mem, Mesh *m, size_t grain, double uvscale, D2 off);          // c/solid/solid.h, which does not go with recipe.h
enum { ROUND = 72, LONG = 48, GRID = ROUND * LONG };          // points of the field a plate's shape is read from: round it, and along it
#define REACH 0.6f                                            // farther than this from its line nothing is looked for
#define SLOPE 0.0016f                                         // how broad the step of a border is
#define EDGE (UINT32_MAX - 1u)                                // what a rolled edge is said to be of until all of a piece's lames are made
static const char NO_SHAPE[] = "its shape cannot be worked out: check along=, face= and reach=";

static float ease(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
static float sqr(float x) { return x * x; }
static float step_of(size_t i, size_t n) { return (float)i / (float)(n - 1); }
static Tri3s tris_at(Mem *m, const Mesh *mesh) {
    Tris t = dress_tris(m, mesh);
    Tri3s o = {0};
    SIZED(m, o, t.n);
    for (size_t i = 0; i < t.n; i++) for (int k = 0; k < 3; k++) o.p[i].p[k] = AT(mesh->at, t.p[i].v[k]);
    return o;
}
/// The bone that a point hangs on most: the last of those that are alike.
static const Share *heaviest(const Hang *h) { const Share *b = &h->c[0]; for (int k = 1; k < HANGS; k++) if (rank(h->c[k].by) >= rank(b->by)) b = &h->c[k]; return b; }
static bool is_on(const Hang *h, const Flags *on) { const Share *b = heaviest(h); return b->by > 0.f && AT(*on, b->bone); }

static void *room(Mem *m, size_t bytes) { size_t cap = 0; return mem_grow(m, NULL, &cap, 1, bytes); }
/// A text of the recipe as C has it.
static const char *said(Mem *m, Text t) { return rig_words(m, "%.*s", (int)t.n, t.p ? t.p : ""); }
static Words all_said(Mem *m, RTexts l) { Words o = {0}; for (size_t i = 0; i < l.n; i++) PUSH(m, o, said(m, l.p[i])); return o; }

// ---- places
static bool bone_of(Mem *m, const Figure *f, const char *name, const PlateAsk *ask, size_t *out, const char **why) {
    if ((*out = rig_joint(f, name)) != NO_BONE) return true;
    Words names = {0};
    for (size_t j = 0; j < f->joints.n; j++) PUSH(m, names, f->joints.p[j].name);
    const char *is = ask->near.near ? ask->near.near(ask->near.of, name, names.p, names.n) : NULL;
    *why = is ? rig_words(m, "no bone named %s; did you mean %s?", name, is) : rig_words(m, "no bone named %s", name);
    return false;
}
static bool middle_bone(Pose g, size_t k) { return fabsf(AT(g, k).t.c[0]) < 1e-4f; }
/// Told as `parse` has it: with no room round it.
static bool number(const char *s, size_t n, float *out) { return n && (uint8_t)s[0] > ' ' && (uint8_t)s[0] < 0x80 && (uint8_t)s[n - 1] > ' ' && (uint8_t)s[n - 1] < 0x80 && rig_number(s, n, out); }

bool plate_place(Mem *m, const Figure *f, Pose g, const char *s, const PlateAsk *ask, unsigned threads, V3 *out, const char **why) {
    if (strchr(s, '@')) {
        if (!ask->place) { *why = rig_words(m, "%s: a place round a bone is not known here", rig_quoted(m, s)); return false; }
        Bvh on = bvh_new(m, tris_at(m, &f->mesh), threads);
        OnSkin at;
        if (!mount_point(m, ask->place, &on, s, NULL, &at, why)) return false;
        *out = at.at;
        return true;
    }
    const char *off = strchr(s, '+');
    size_t long_ = off ? (size_t)(off - s) : strlen(s);
    const char *colon = memchr(s, ':', long_);
    float share_ = 0.f;
    if (colon && !number(colon + 1, long_ - (size_t)(colon + 1 - s), &share_)) { *why = rig_words(m, "%s: after the : goes how far along the bone, such as 0.5", rig_quoted(m, s)); return false; }
    size_t j;
    if (!bone_of(m, f, rig_words(m, "%.*s", (int)(colon ? (size_t)(colon - s) : long_), s), ask, &j, why)) return false;
    V3 p = AT(g, j).t;
    if (share_ != 0.f) {
        // In the middle of the body it goes on to the next in the middle.
        bool mid = false, is = false;
        if (middle_bone(g, j)) for (size_t k = 0; k < f->joints.n; k++) mid = mid || (f->joints.p[k].parent == j && middle_bone(g, k));
        V3 end = p;
        for (size_t k = 0; k < f->joints.n; k++) {
            if (f->joints.p[k].parent != j || (mid && !middle_bone(g, k))) continue;
            if (!is || rank(len(sub(AT(g, k).t, p))) >= rank(len(sub(end, p)))) { is = true; end = g.p[k].t; }
        }
        // The last bone of a line goes on as the one before it did.
        if (!is) { size_t k = f->joints.p[j].parent; end = k == NO_BONE ? add(p, v3(0.f, 0.f, 0.1f)) : add(p, sub(p, AT(g, k).t)); }
        p = lerp(p, end, share_);
    }
    if (off) {
        float v[3]; size_t n = 0;
        for (const char *at = off + 1;;) {
            size_t w = strcspn(at, ",");
            float x;
            if (rig_number(at, w, &x)) { if (n < 3) v[n] = x; n++; }
            if (!at[w]) break;
            at += w + 1;
        }
        if (n != 3) { *why = rig_words(m, "%s: after the + go three numbers, in metres", rig_quoted(m, s)); return false; }
        p = add(p, v3(v[0], v[1], v[2]));
    }
    *out = p;
    return true;
}

// ---- what a plate stands round
typedef struct {
    bool ball;
    V3s at; Floats far; V3s ways;                             // a line, evened out, with its length up to each of its points, and which way what is round it there looks along it
    V3 mid, up;                                               // or the middle of a ball and its pole
} Axis;
/// The line through some places, rounded where it bends.
static Axis line_through(Mem *m, V3s p) {
    Axis o = {0};
    size_t n = p.n;
    for (size_t i = 0; i + 1 < n; i++) {
        V3 a = p.p[i ? i - 1 : 0], b = p.p[i], c = p.p[i + 1], d = p.p[i + 2 < n ? i + 2 : n - 1];
        for (int k = 0; k < 16; k++) {
            float t = (float)k / 16.f;
            V3 q;
            for (int x = 0; x < 3; x++) { float a0 = a.c[x], b0 = b.c[x], c0 = c.c[x], d0 = d.c[x]; q.c[x] = b0 + 0.5f * t * (c0 - a0 + t * (2.f * a0 - 5.f * b0 + 4.f * c0 - d0 + t * (3.f * (b0 - c0) + d0 - a0))); }
            PUSH(m, o.at, q);
        }
    }
    PUSH(m, o.at, p.p[n - 1]);
    // Its bends eased, or the plate would fold on the inner side of them.
    if (n > 2) for (int r = 0; r < 24; r++) {
        V3 was = o.at.p[0];
        for (size_t i = 1; i + 1 < o.at.n; i++) { V3 own = o.at.p[i]; o.at.p[i] = mul(add(add(was, o.at.p[i + 1]), mul(own, 2.f)), 0.25f); was = own; }
    }
    PUSH(m, o.far, 0.f);
    for (size_t i = 1; i < o.at.n; i++) PUSH(m, o.far, o.far.p[i - 1] + len(sub(o.at.p[i], o.at.p[i - 1])));
    size_t last = o.at.n - 1;
    for (size_t i = 0; i <= last; i++) PUSH(m, o.ways, unit(sub(o.at.p[i + 2 < last ? i + 2 : last], o.at.p[i < 2 ? 0 : i - 2])));
    return o;
}
/// A slower turn from each of its ways to the next.
static void slower(Axis *a) {
    if (a->ball) return;
    size_t last = a->ways.n - 1;
    for (int r = 0; r < 12; r++) {
        V3 was = a->ways.p[0];
        for (size_t i = 0; i <= last; i++) { V3 own = a->ways.p[i]; a->ways.p[i] = unit(add(add(was, a->ways.p[i < last ? i + 1 : last]), mul(own, 2.f))); was = own; }
    }
}
typedef struct { V3 o, d; } Ray;
/// Where a ray that looks for the skin starts from the inside, and its way: `a` round it in radians, `t` a share of the line, which goes on
/// past its ends, or radians from the pole.
static Ray ray_of(const Axis *x, V3 face, float a, float t) {
    if (!x->ball) {
        const Floats *far = &x->far;
        float want = t * far->p[far->n - 1];
        size_t lo = 0, hi = far->n;
        while (lo < hi) { size_t mid = (lo + hi) / 2; if (far->p[mid] < want) lo = mid + 1; else hi = mid; }
        size_t i = lo < 1 ? 1 : lo > far->n - 1 ? far->n - 1 : lo;
        float k = (want - AT(*far, i - 1)) / mostf(AT(*far, i) - far->p[i - 1], 1e-9f);
        V3 p = lerp(AT(x->at, i - 1), AT(x->at, i), k), w = unit(lerp(AT(x->ways, i - 1), AT(x->ways, i), withinf(k, 0.f, 1.f)));
        V3 e1 = unit(sub(face, mul(w, dot(face, w)))), e2 = cross(w, e1);
        return (Ray){p, add(mul(e1, cosf(a)), mul(e2, sinf(a)))};
    }
    V3 e1 = unit(sub(face, mul(x->up, dot(face, x->up)))), e2 = cross(x->up, e1);
    V3 side = add(mul(e1, cosf(a)), mul(e2, sinf(a)));
    return (Ray){x->mid, add(mul(x->up, cosf(t)), mul(side, sinf(t)))};
}

/// How far out from the line the skin is, all round and all along, spanned and evened: a grid of it. `half`: the middle's angle to each side.
typedef struct { float r[GRID], half, span[2]; } Field;
/// Where a plate has to end sooner than it is told, for what stands beside it: how far round to each side by how far along, and from where
/// to where along by how far round.
typedef struct { float sides[2][LONG], ends[2][ROUND], half, span[2]; } Ends;

static bool folds(const Axis *x, V3 face, const Field *on, const Ends *e, float from, float to, float off) {
    if (x->ball) return false;
    #define DOWN(j) (on->span[0] + (on->span[1] - on->span[0]) * (float)(j) / (float)(LONG - 1))
    for (size_t j = 0; j + 1 < LONG; j++) {
        if (!(DOWN(j) >= from && DOWN(j + 1) <= to)) continue;
        for (size_t i = 0; i < ROUND; i += 2) {
            float a = ((float)i / (float)(ROUND - 1) * 2.f - 1.f) * on->half;
            const float *side = e->sides[a > 0.f];
            if (fabsf(a) > mostf(side[j], side[j + 1]) || DOWN(j + 1) < e->ends[0][i] || DOWN(j) > e->ends[1][i]) continue;
            float r = mostf(on->r[j * ROUND + i], on->r[(j + 1) * ROUND + i]) + off;
            Ray p = ray_of(x, face, a, DOWN(j)), q = ray_of(x, face, a, DOWN(j + 1));
            V3 line = sub(q.o, p.o), out = sub(add(q.o, mul(q.d, r)), add(p.o, mul(p.d, r)));
            if (dot(line, out) < 0.3f * dot(line, line)) return true;
        }
    }
    #undef DOWN
    return false;
}

static float near_by(const float *v, size_t n, long i) { return v[i < 0 ? 0 : i > (long)n - 1 ? (long)n - 1 : i]; }
/// Two steps clear of what stands there, then without corners; never less than `least`.
static void even_one(float *v, size_t n, float by, float least) {
    float far[ROUND], most = by * -FLT_MAX;
    for (size_t i = 0; i < n; i++) {
        float a = by * FLT_MAX;
        for (long k = -6; k <= 6; k++) { float b = near_by(v, n, (long)i + k); a = by > 0.f ? leastf(a, b) : mostf(a, b); }
        SPOT(far, i) = a;
        most = by > 0.f ? mostf(most, a) : leastf(most, a);
    }
    for (size_t i = 0; i < n; i++) {
        float s = -0.f;
        for (long k = -4; k <= 4; k++) s += near_by(far, n, (long)i + k);
        s /= 9.f;
        v[i] = s == most ? s : by > 0.f ? mostf(s, least) : leastf(s, least);
    }
}
static void even_ends(Ends *e, float from, float to) {
    for (int k = 0; k < 2; k++) even_one(e->sides[k], LONG, 1.f, e->half * 0.15f);
    // How far an end may go hangs on how far the other has gone at the same place: a chin cuts a gorget in front and shoulders cut it at its
    // sides, and each of them may have most of its length there.
    float long_ = to - from, gone[2][ROUND];
    for (int k = 0; k < 2; k++) {
        float by = k ? 1.f : -1.f, end = k ? to : from;
        copy(gone[k], e->ends[k], sizeof gone[k]);
        even_one(gone[k], ROUND, by, by * -FLT_MAX);
        for (size_t i = 0; i < ROUND; i++) gone[k][i] = fabsf((gone[k][i] - end) / long_);
    }
    for (int k = 0; k < 2; k++) {
        float by = k ? 1.f : -1.f, end = k ? to : from;
        even_one(e->ends[k], ROUND, by, by * -FLT_MAX);
        for (size_t i = 0; i < ROUND; i++) {
            float most = mostf(0.9f - gone[1 - k][i], 0.45f), *x = &e->ends[k][i];
            *x = by > 0.f ? mostf(*x, end - long_ * most) : leastf(*x, end + long_ * most);
        }
    }
}
/// A list of numbers read at a share of its length.
static float line_at(const float *l, size_t n, float x) {
    x = withinf(x, 0.f, 1.f) * (float)(n - 1);
    size_t i = spot(x);
    if (i > n - 2) i = n - 2;
    return l[i] + (l[i + 1] - l[i]) * (x - (float)i);
}
static float round_of(const Ends *e, float a, float t) { return line_at(e->sides[a > 0.f], LONG, (t - e->span[0]) / (e->span[1] - e->span[0])) / e->half; }

static void weights(float f, float w[4]) {
    float g = 1.f - f;
    w[0] = g * g * g / 6.f; w[1] = (3.f * f * f * f - 6.f * f * f + 4.f) / 6.f; w[2] = (3.f * g * g * g - 6.f * g * g + 4.f) / 6.f; w[3] = f * f * f / 6.f;
}
/// Between the points of the grid, without corners (a cubic B-spline).
static float field_at(const Field *f, float a, float t) {
    float x = withinf((a / f->half + 1.f) / 2.f * (float)(ROUND - 1), 0.f, (float)(ROUND - 1));
    float y = withinf((t - f->span[0]) / (f->span[1] - f->span[0]) * (float)(LONG - 1), 0.f, (float)(LONG - 1));
    float i = floorf(x), j = floorf(y), u[4], v[4], s = 0.f;
    weights(x - i, u);
    weights(y - j, v);
    int i0 = i == i ? (int)i : 0, j0 = j == j ? (int)j : 0;
    for (int k = 0; k < 4; k++) for (int n = 0; n < 4; n++) {
        int q = i0 + n - 1, p = j0 + k - 1;
        q = q < 0 ? 0 : q > ROUND - 1 ? ROUND - 1 : q;
        p = p < 0 ? 0 : p > LONG - 1 ? LONG - 1 : p;
        s += f->r[p * ROUND + q] * u[n] * v[k];
    }
    return s;
}
/// Each value with those round it, `times`; `low`: never under these, or NULL.
static void eased(float r[GRID], size_t times, const float *low) {
    float other[GRID], *a = r, *b = other;
    for (size_t n = 0; n < times; n++) {
        for (size_t j = 0; j < LONG; j++) {
            size_t d = (j ? j - 1 : 0) * ROUND, u = (j + 1 < LONG ? j + 1 : LONG - 1) * ROUND, o = j * ROUND;
            for (size_t i = 0; i < ROUND; i++) {
                float v = (a[o + (i ? i - 1 : 0)] + a[o + (i + 1 < ROUND ? i + 1 : ROUND - 1)] + a[d + i] + a[u + i]) * 0.2f + a[o + i] * 0.2f;
                b[o + i] = low ? mostf(v, low[o + i]) : v;
            }
        }
        float *c = a; a = b; b = c;
    }
    if (a != r) copy(r, a, sizeof other);
}
/// How far out a skin drawn tight round these places is at each of them: no place of it lies inside a line between two others. `a`: the angles
/// they are at, rising.
static void tight(const float *a, const float *r, size_t n, float *out) {
    struct { size_t i; float p[2]; } hull[ROUND * 2];
    size_t h = 0;
    for (size_t i = 0; i < n; i++) {
        float p[2] = {cosf(a[i]) * r[i], sinf(a[i]) * r[i]};
        while (h >= 2) {
            const float *x = SPOT(hull, h - 2).p, *y = SPOT(hull, h - 1).p;
            if ((y[0] - x[0]) * (p[1] - y[1]) - (y[1] - x[1]) * (p[0] - y[0]) > 0.f) break;
            h--;
        }
        SPOT(hull, h).i = i; SPOT(hull, h).p[0] = p[0]; hull[h++].p[1] = p[1];
    }
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        while (k < h && hull[k].i <= i) k++;
        size_t at = k < 1 ? 1 : k > h - 1 ? h - 1 : k;
        const float *p = SPOT(hull, at - 1).p, *q = SPOT(hull, at).p;
        float d[2] = {cosf(a[i]) * 1.f, sinf(a[i]) * 1.f}, e[2] = {q[0] - p[0], q[1] - p[1]};
        float x = d[0] * e[1] - d[1] * e[0];
        out[i] = fabsf(x) < 1e-6f ? r[i] : withinf((p[0] * e[1] - p[1] * e[0]) / x, r[i], r[i] * 1.6f);
    }
}
/// A line of evenly spaced values read at `x`, 0 to 1, with no corners between them.
static float read_at(const Reals *l, float x) {
    if (!l->n) return 0.f;
    if (l->n == 1) return (float)l->p[0];
    x = withinf(x, 0.f, 1.f) * (float)(l->n - 1);
    size_t i = spot(x), top = l->n - 1;
    if (i > l->n - 2) i = l->n - 2;
    float t = x - (float)i;
    float a = (float)l->p[i ? i - 1 : 0], b = (float)l->p[i], c = (float)l->p[i + 1], d = (float)l->p[i + 2 < top ? i + 2 : top];
    // Never past the two values it lies between: what is said to be 1 is not 1.05.
    return withinf(b + 0.5f * t * (c - a + t * (2.f * a - 5.f * b + 4.f * c - d + t * (3.f * (b - c) + d - a))), leastf(b, c), mostf(b, c));
}

// ---- the other limb of the two
/// `thigh_l` for `thigh_r`, or NULL.
static const char *twin_name(Mem *m, const char *n, size_t long_) {
    if (long_ < 2 || n[long_ - 2] != '_' || (n[long_ - 1] != 'l' && n[long_ - 1] != 'r')) return NULL;
    return rig_words(m, "%.*s%c", (int)(long_ - 1), n, n[long_ - 1] == 'l' ? 'r' : 'l');
}
static Flags bones_on(Mem *m, Floats on) { Flags o = {0}; SIZED(m, o, on.n); for (size_t i = 0; i < on.n; i++) o.p[i] = on.p[i] != WEAR_NOT; return o; }
/// What hangs on the other limb, where this plate goes over one: the right thigh for the left one's.
static bool twin(Mem *m, Words over, const Figure *f, PlateSkins under, unsigned threads, Bvh *out) {
    Words names = {0};
    for (size_t i = 0; i < over.n; i++) {
        const char *n = over.p[i], *part = strchr(n, ':'), *name = twin_name(m, n, part ? (size_t)(part - n) : strlen(n));
        if (!name) continue;
        if (part) name = rig_words(m, "%s%s", name, part);
        PUSH(m, names, name);
    }
    Floats which; const char *none;
    if (!names.n || !wear_bones(m, f, names, (NearAsk){0}, &which, &none)) return false;
    Flags on = bones_on(m, which);
    Tri3s tris = {0};
    for (size_t u = 0; u < under.n; u++) {
        Tris all = dress_tris(m, &under.p[u]->mesh);
        for (size_t i = 0; i < all.n; i++) {
            const uint32_t *v = all.p[i].v; const Hangs *h = &under.p[u]->skin; V3s at = under.p[u]->mesh.at;
            if (is_on(&AT(*h, v[0]), &on) && is_on(&AT(*h, v[1]), &on) && is_on(&AT(*h, v[2]), &on)) PUSH(m, tris, (Tri3){{AT(at, v[0]), AT(at, v[1]), AT(at, v[2])}});
        }
    }
    if (tris.n) *out = bvh_new(m, tris, threads);
    return tris.n > 0;
}
/// Halfway between the bone it goes over and that one's twin, and the way from there to its own.
static bool middle(Mem *m, Words over, Words plains, Pose g, V3 *mid, V3 *side) {
    for (size_t i = 0; i < over.n; i++) {
        const char *n = over.p[i], *other = twin_name(m, n, strcspn(n, ":"));
        if (!other) continue;
        size_t a = moved_find(plains, rig_words(m, "%.*s", (int)strcspn(n, ":"), n)), b = moved_find(plains, other);
        if (a == NO_BONE || b == NO_BONE) continue;
        V3 x = AT(g, a).t, y = AT(g, b).t;
        if (!(len(sub(x, y)) > 1e-4f)) continue;
        *mid = mul(add(x, y), 0.5f);
        *side = unit(sub(x, y));
        return true;
    }
    return false;
}
static bool starts_any(const char *s, const char *const *of, size_t n) { for (size_t i = 0; i < n; i++) if (!strncmp(s, of[i], strlen(of[i]))) return true; return false; }
#define STARTS(s, ...) starts_any(s, (const char *const[]){__VA_ARGS__}, sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *))

// ---- the skin it goes over
typedef struct { const Axis *axis; const Bvh *tree; V3 face; float half; const float *span; float *raw; } Feel;
static void look_some(void *of, size_t from, size_t to) {
    const Feel *l = of;
    static const float ASIDE[4][2] = {{-0.35f, -0.35f}, {0.35f, -0.35f}, {0.35f, 0.35f}, {-0.35f, 0.35f}};
    for (size_t k = from; k < to; k++) {
        float r = NAN;
        // From outside in: the outermost of what is there, about each point too, so that no ledge is between two.
        for (int n = 0; n < 4; n++) {
            float x = ((float)(k % ROUND) + ASIDE[n][0]) / (float)(ROUND - 1), y = ((float)(k / ROUND) + ASIDE[n][1]) / (float)(LONG - 1);
            Ray o = ray_of(l->axis, l->face, (x * 2.f - 1.f) * l->half, l->span[0] + (l->span[1] - l->span[0]) * y);
            Hit h;
            if (bvh_ray(l->tree, add(o.o, mul(o.d, REACH)), mul(o.d, -1.f), REACH, &h)) r = mostf(r, REACH - h.t);
        }
        l->raw[k] = r;
    }
}
/// All that a plate of one line or point is measured with.
typedef struct {
    const RPlateRecipe *p; Words over, along; Axis axis; V3 face; bool closed; float half, from, to, long_, span[2], pits;
    Bvh tree, shared, others, limb; bool has_shared, has_others, has_limb; V3s arms;
    Field field; Ends edges;
} Ground2;
static V3 out_at(const Ray *o, float r) { return add(o->o, mul(o->d, r)); }
static bool from_outside(const Bvh *t, const Ray *o, float *r) { Hit h; if (!bvh_ray(t, out_at(o, REACH), mul(o->d, -1.f), REACH, &h)) return false; *r = REACH - h.t; return true; }
static const char *joined(Mem *m, Words l, const char *by) { const char *o = ""; for (size_t i = 0; i < l.n; i++) o = rig_words(m, "%s%s%s", o, i ? by : "", l.p[i]); return o; }

/// The shape of the skin, spanned as far as the plate is stiff, and where its edges draw back. The mean of how far out it is.
static bool measured(Mem *m, Ground2 *g, unsigned threads, float *mean_out, const char **why) {
    const RPlateRecipe *p = g->p;
    const float from = g->from, to = g->to, half = g->half, *span = g->span;
    const bool ball = g->axis.ball, closed = g->closed;
    float *raw = room(m, GRID * sizeof(float)), *was = room(m, GRID * sizeof(float)), *skin = room(m, GRID * sizeof(float)), *low = room(m, GRID * sizeof(float)), *r = g->field.r;
    uint64_t *sorted = room(m, GRID * sizeof(uint64_t));
    #define DOWN(j) (span[0] + (span[1] - span[0]) * step_of(j, LONG))
    #define OVER_AT(i) (step_of(i, ROUND) * 2.f - 1.f)
    // No faster round a bend than it can be without a fold, by the sheet as it is in the end: it spans hollows, so it stands further out there
    // than what is under it. The slowest turn of all is none.
    for (int turns = 0;; turns++) {
        Feel l = {&g->axis, &g->tree, g->face, half, span, raw};
        share(GRID, 64, threads, look_some, &l);
        // What is far farther out than most is no skin of this place: the shin over a foot, a chin over a neck.
        size_t many = 0;
        for (size_t k = 0; k < GRID; k++) if (isfinite(raw[k])) sorted[many++] = (uint32_t)rank(raw[k]) ^ 0x80000000u;
        sort_numbers(sorted, many);
        // Its edges draw back from that: a hand's plate from the thumb, a gorget from a broad shoulder.
        Ends *e = &g->edges;
        *e = (Ends){.half = half, .span = {span[0], span[1]}};
        for (size_t j = 0; j < LONG; j++) e->sides[0][j] = e->sides[1][j] = half;
        for (size_t i = 0; i < ROUND; i++) { e->ends[0][i] = from; e->ends[1][i] = to; }
        if (many) {
            float usual = NAN;
            for (size_t k = 0; k < GRID; k++) if (isfinite(raw[k]) && ((uint32_t)rank(raw[k]) ^ 0x80000000u) == sorted[many / 2]) { usual = raw[k]; break; }
            for (size_t k = 0; k < GRID; k++) {
                if (!(raw[k] > usual * 2.4f)) continue;
                raw[k] = NAN;
                size_t i = k % ROUND, j = k / ROUND;
                float s = OVER_AT(i), t = DOWN(j);
                if (t < from || t > to) continue;
                float whole = (t - from) / (to - from), clear = 1.5f * (span[1] - span[0]) / (float)LONG;
                if (!closed && fabsf(s) > 0.3f && fabsf(s) > fabsf(whole * 2.f - 1.f) * 0.8f) { float *x = &e->sides[s > 0.f][j]; *x = leastf(*x, (fabsf(s) - 5.f / (float)ROUND) * half); }
                else if (whole < 0.5f) e->ends[0][i] = mostf(e->ends[0][i], t + clear);
                else e->ends[1][i] = leastf(e->ends[1][i], t - clear);
            }
        }
        if (g->has_limb) for (size_t k = 0; k < GRID; k++) {
            size_t i = k % ROUND;
            float t = DOWN(k / ROUND), out;
            if (t <= from || t > to || (t - from) / (to - from) < 0.35f) continue;
            Ray o = ray_of(&g->axis, g->face, OVER_AT(i) * half, t);
            // Outermost there.
            if (!from_outside(&g->limb, &o, &out)) continue;
            if (!isfinite(raw[k]) || out > raw[k]) e->ends[1][i] = leastf(e->ends[1][i], t - (span[1] - span[0]) / (float)LONG);
        }
        size_t found = 0;
        float sum = -0.f;
        for (size_t k = 0; k < GRID; k++) if (isfinite(raw[k])) { found++; sum += raw[k]; }
        if (found * 12 < GRID) {
            *why = rig_words(m, "it finds hardly any of %s round %s: its line should run inside the limb, and face= should be the way it looks out", joined(m, g->over, ", "), joined(m, g->along, " > "));
            return false;
        }
        // Places with no skin take after those round them.
        float mean = sum / (float)found;
        for (size_t k = 0; k < GRID; k++) r[k] = isfinite(raw[k]) ? raw[k] : mean;
        for (int n = 0; n < 60; n++) {
            copy(was, r, GRID * sizeof(float));
            for (size_t j = 0; j < LONG; j++) for (size_t i = 0; i < ROUND; i++) {
                if (isfinite(raw[j * ROUND + i])) continue;
                size_t a = i ? i - 1 : 0, b = i + 1 < ROUND ? i + 1 : ROUND - 1, d = j ? j - 1 : 0, u = j + 1 < LONG ? j + 1 : LONG - 1;
                r[j * ROUND + i] = (was[j * ROUND + a] + was[j * ROUND + b] + was[d * ROUND + i] + was[u * ROUND + i]) / 4.f;
            }
        }
        // Over what is shared it stands as far off as over the rest, in front of the armpits: higher up that is the shoulder's, and has a plate
        // of its own.
        if (g->has_shared) for (size_t k = 0; k < GRID; k++) {
            if (isfinite(raw[k])) continue;
            Ray o = ray_of(&g->axis, g->face, OVER_AT(k % ROUND) * half, DOWN(k / ROUND));
            float out;
            if (from_outside(&g->shared, &o, &out) && Z(out_at(&o, out)) < g->pits) r[k] = mostf(r[k], out);
        }
        // Its sides end before they come to an arm's skin, which goes away from under them or into them.
        if (g->has_others) for (size_t k = 0; k < GRID; k++) {
            float s = OVER_AT(k % ROUND), t = DOWN(k / ROUND);
            if (t < from || t > to || fabsf(s) < 0.75f) continue;
            Ray o = ray_of(&g->axis, g->face, s * half, t);
            Near is;
            if (bvh_nearest(&g->others, out_at(&o, r[k] + 0.006f), 0.005f, &is)) { float *x = &e->sides[s > 0.f][k / ROUND]; *x = leastf(*x, (fabsf(s) - 2.5f / (float)ROUND) * half); }
        }
        copy(skin, r, GRID * sizeof(float));
        // A sheet is beaten hollow, never dented: round the limb no part of it lies in. What hangs is straight down its length too.
        float k = withinf(((float)p->stiff - 0.35f) / 0.35f, 0.f, 1.f);
        if (k > 0.f) {
            for (size_t j = 0; j < LONG; j++) {
                float *row = r + j * ROUND, a[ROUND * 2], v[ROUND * 2], new[ROUND], o[ROUND * 2];
                #define A(i) (((float)(i) / (float)(ROUND - 1) * 2.f - 1.f) * half)
                if (closed) {
                    // Round and round, so that it has no beginning.
                    const int n = ROUND - 1;
                    for (int i = -(n / 2); i < n + n / 2; i++) { a[i + n / 2] = A(i); v[i + n / 2] = row[remi(i, n)]; }
                    tight(a, v, (size_t)(n + n / 2 * 2), o);
                    for (int i = 0; i <= n; i++) new[i] = o[i % n + n / 2];
                } else {
                    for (int i = 0; i < ROUND; i++) a[i] = A(i);
                    tight(a, row, ROUND, new);
                }
                #undef A
                for (int i = 0; i < ROUND; i++) row[i] += (new[i] - row[i]) * k;
            }
            if (p->hang) for (size_t i = 0; i < ROUND; i++) {
                float hull[LONG][2];
                size_t h = 0;
                for (size_t j = 0; j < LONG; j++) {
                    float t = DOWN(j);
                    if (!(t >= from - 0.03f && t <= to + 0.03f)) continue;
                    float q[2] = {(float)j, r[j * ROUND + i]};
                    while (h >= 2) { const float *a = hull[h - 2], *b = hull[h - 1]; if ((b[1] - a[1]) * (q[0] - b[0]) > (q[1] - b[1]) * (b[0] - a[0])) break; h--; }
                    hull[h][0] = q[0]; hull[h++][1] = q[1];
                }
                for (size_t w = 1; w < h; w++) for (size_t j = spot(hull[w - 1][0]); j <= spot(hull[w][0]); j++) {
                    float x = ((float)j - hull[w - 1][0]) / (hull[w][0] - hull[w - 1][0]), *y = &r[j * ROUND + i];
                    *y = mostf(*y, hull[w - 1][1] + (hull[w][1] - hull[w - 1][1]) * x);
                }
            }
        }
        // Taut over what is there: as stiff as asked.
        eased(r, 2, NULL);
        copy(low, r, GRID * sizeof(float));
        double stiff = within(p->stiff, 0., 1.);
        size_t taut = place(stiff * stiff * 500.);
        if (ball && !closed) {
            // About a point what is flat gets farther off the more aslant it is looked at, and evened out by how far it is it would stand off
            // its middle as a bowl does. One by that is even all over it.
            for (size_t n = 0; n < GRID; n++) { r[n] = -1.f / mostf(r[n], 1e-3f); low[n] = -1.f / mostf(low[n], 1e-3f); }
            eased(r, taut, low);
            for (size_t n = 0; n < GRID; n++) r[n] = -1.f / leastf(r[n], -1e-3f);
        } else eased(r, taut, low);
        eased(r, 6, NULL);
        // What was evened away under the skin comes back as a broad swell, then what that leaves of it as smaller ones.
        static const size_t WIDE[5] = {4, 2, 1, 1, 1};
        for (int n = 0; n < 5; n++) {
            // As it will be read: a spline cuts peaks a little.
            float *lack = low;
            copy(lack, r, GRID * sizeof(float));
            eased(lack, 1, NULL);
            bool any = false;
            for (size_t i = 0; i < GRID; i++) { lack[i] = isfinite(raw[i]) ? mostf(skin[i] - lack[i], 0.f) : 0.f; any = any || !(lack[i] < 5e-4f); }
            if (!any) break;
            for (size_t w = 0; w < WIDE[n]; w++) {
                copy(was, lack, GRID * sizeof(float));
                for (size_t j = 0; j < LONG; j++) for (size_t i = 0; i < ROUND; i++) {
                    size_t a = i ? i - 1 : 0, b = i + 1 < ROUND ? i + 1 : ROUND - 1, d = j ? j - 1 : 0, u = j + 1 < LONG ? j + 1 : LONG - 1;
                    lack[j * ROUND + i] = mostf(mostf(mostf(mostf(was[j * ROUND + i], was[j * ROUND + a]), was[j * ROUND + b]), was[d * ROUND + i]), was[u * ROUND + i]);
                }
            }
            eased(lack, WIDE[n], NULL);
            for (size_t i = 0; i < GRID; i++) r[i] += lack[i];
        }
        g->field.half = half; g->field.span[0] = span[0]; g->field.span[1] = span[1];
        *mean_out = mean;
        if (turns == 24 || !folds(&g->axis, g->face, &g->field, e, from, to, (float)(p->out + p->thick + p->rim + p->bulge))) return true;
        slower(&g->axis);
    }
}
/// Where what stands beside it leaves it no room.
static void beside(Mem *m, Ground2 *g, const Figure *f, Words plains, Pose pose, PlateSkins under, unsigned threads) {
    const RPlateRecipe *p = g->p;
    const float half = g->half, from = g->from, to = g->to, *span = g->span;
    Ends *e = &g->edges;
    float far = (float)(p->out + p->thick + p->rim);
    // A limb's plate ends where the other limb leaves it no room: a thigh's is open inside, high up, as it is worn. The other may have one too,
    // so each keeps to its half. And two that hang side by side, one on each leg, meet in the middle and go no further.
    Bvh other = {0}; V3 mid = {0}, side = {0};
    bool is[2] = {!g->closed && twin(m, g->over, f, under, threads, &other), p->hang && middle(m, g->over, plains, pose, &mid, &side)};
    for (int w = 0; w < 2; w++) if (is[w]) for (size_t k = 0; k < GRID; k++) {
        float s = OVER_AT(k % ROUND), t = DOWN(k / ROUND);
        if (fabsf(s) <= 0.3f) continue;
        Ray o = ray_of(&g->axis, g->face, s * half, t);
        V3 q = out_at(&o, field_at(&g->field, s * half, t) + far);
        Near n;
        if (w ? dot(sub(q, mid), side) > 0.002f : !bvh_nearest(&other, q, far + 0.003f, &n)) continue;
        float *x = &e->sides[s > 0.f][k / ROUND];
        *x = leastf(*x, (fabsf(s) - 1.f / (float)ROUND) * half);
    }
    // A collar comes down from a neck onto shoulders, and ends short of where the arms begin, by the sheet as it is in the end.
    float off = (float)(p->out + p->thick), wing = (span[1] - span[0]) / (float)LONG;
    far = (float)(p->rim + most(p->flare.c[1], 0.));
    // The broad plate of one lies nearly flat there: what its lower edge is let down goes out to the side.
    float little = p->yoke > 0. ? 0.020f : 0.015f;
    for (size_t i = 0; i < ROUND; i++) for (size_t n = 0; n < g->arms.n; n++) {
        float a = OVER_AT(i) * half, neck = 0.f;
        bool has = false;
        for (size_t j = 0; j < LONG; j++) {
            float t = DOWN(j);
            if (t < from || t > to) continue;
            float r = field_at(&g->field, a, t);
            if (!has) { has = true; neck = r; }
            Ray o = ray_of(&g->axis, g->face, a, t);
            // On a slope it stands off it by as much more, as its lames will.
            float steep = (field_at(&g->field, a, t + 0.01f) - field_at(&g->field, a, t - 0.01f)) / 0.02f / g->long_;
            float more = off * leastf(sqrtf(1.f + steep * steep), 2.2f) + far;
            V3 way = unit(sub(ray_of(&g->axis, g->face, 0.f, leastf(t + wing, span[1])).o, ray_of(&g->axis, g->face, 0.f, mostf(t - wing, span[0])).o));
            V3 u = sub(g->arms.p[n], o.o);
            float past = dot(u, way);
            u = sub(u, mul(way, past));
            // A belt goes round far below them, and something as wide as the shoulders from its start is no collar.
            if (fabsf(past) > len(u) * 0.8f || neck > len(u) * 0.95f || dot(o.d, unit(u)) * (r + more) < len(u) - little) continue;
            e->ends[1][i] = leastf(e->ends[1][i], t - wing);
            break;
        }
    }
    even_ends(e, from, to);
}
#undef DOWN
#undef OVER_AT

// ---- one lame
typedef struct {
    const Ground2 *g; const RPlateRecipe *p;
    float v0, v1, lap, mean, size, half0, meet, flute, away, at_leaf, leaf[3], full, band, sunk, tall, reach, stand, yoke, cap, thick, out, bead;
    size_t l; bool last, lapped, many;
} LameOf;
/// What keeps to its edge keeps its breadth, whatever the width there: a border, corners.
static float keep(const LameOf *x, float d0, float w0, float w) { float k = leastf(leastf(x->band + SLOPE * 2.f, w0 * 0.45f), w * 0.45f); return d0 <= k ? d0 : k + (d0 - k) * (w - k) / mostf(w0 - k, 1e-6f); }
/// One with a wing is waisted between its cop and that, and each half of it keeps its border.
static float fan_at(const LameOf *x, float s) { return x->away != 0.f ? ease((s * x->away - 0.34f) / 0.58f) : 0.f; }
/// `on`: where on its outline that is. The waist is told by it: by `s` alone, whose lines draw in at the rounded corners, the sheet would lie
/// over its own edge wherever that runs aslant, and the roll there turn inside out. The wing begins by it too, and is all there by `s`.
static float tall_at(const LameOf *x, float s, float on) {
    if (x->away == 0.f) return x->size;
    return x->size * (1.f - 0.22f * ease(on / 0.62f)) + 2.f * x->tall * fan_at(x, copysignf(1.f, s) * (on + (fabsf(s) - on) * ease((fabsf(s) - 0.34f) / 0.4f)));
}
static float corner_cut(float d, float c) { if (!(d < c)) return 0.f; float x = 1.f - d / c; return c * (1.f - sqrtf(mostf(1.f - x * x, 0.f))); }
typedef struct { float v, whole, a, on, side; } LaidAt;
static LaidAt laid(const LameOf *x, float s, float v, float wing, float high) {
    const Ground2 *g = x->g;
    const float half = g->half, from = g->from, to = g->to, size = x->size;
    if (x->away != 0.f) { float d = v * size; v = (v < 0.5f ? keep(x, d, size / 2.f, high / 2.f) : high - keep(x, size - d, size / 2.f, high / 2.f)) / high; }
    float whole = x->v0 + (x->v1 - x->v0) * v, wide = x->p->wide.n ? read_at(&x->p->wide, whole) : 1.f, t0 = from + (to - from) * whole;
    // Its corners rounded off.
    wide = wide + mostf(1.f - wide, 0.f) * wing;
    bool out = s * x->away > 0.f;
    float c = mostf(out ? mostf(high * 0.46f, (float)x->p->round) : leastf((float)x->p->round, high * 0.5f), 1e-6f);
    float cut = g->axis.ball && from <= 1e-3f && x->l == 0 ? corner_cut((1.f - v) * size, c)
        : corner_cut(v * high, c) + corner_cut((1.f - v) * high, c) + (out ? x->tall * 0.30f * expf(-sqr((v - 0.5f) / 0.16f)) : 0.f);
    float shut = g->closed ? x->bead * 1.9f / mostf(x->meet, 0.01f) / (g->axis.ball ? mostf(sinf(t0), 0.3f) : 1.f) : 0.f;
    shut = !x->lapped ? shut : s > 0.f ? -0.011f / mostf(x->mean, 0.02f) : shut * 0.4f;
    float all = mostf((half - shut) * wide, half * 0.05f), most = mostf(all - cut / mostf(x->mean, 0.02f), half * 0.05f);
    // How far in from its side, metres, and round it.
    float side = keep(x, (1.f - fabsf(s)) * x->half0, x->half0, most * x->mean), a = copysignf(1.f, s) * mostf(most - side / x->mean, 0.f);
    // Where on its outline that is, told by the angle: by `s`, whose lines draw in at a rounded corner, a sheet whose edge runs aslant would
    // turn over there.
    return (LaidAt){v, whole, a, leastf(fabsf(a) / all, 1.f), side};
}
/// Over a length that lets it: a cuff opens as a bell does, not as a dish.
static float opens(double by, float x, float long_) { float e = withinf((float)fabs(by) * 3.4f / long_, 0.3f, 1.f); return (float)by * sqr(mostf(1.f - x / e, 0.f)); }
/// `plain`: without the step of its border, which is a game's pictures'.
static SheetPlace shape(const LameOf *x, float s, float v, bool plain) {
    const Ground2 *g = x->g; const RPlateRecipe *p = x->p;
    const float half = g->half, long_ = g->long_, away = x->away, mean = x->mean, size = x->size, yoke = x->yoke, cap = x->cap;
    const bool ball = g->axis.ball;
    float wing = fan_at(x, s), high = tall_at(x, s, fabsf(s));
    if (away != 0.f) for (int i = 0; i < 2; i++) high = tall_at(x, s, laid(x, s, v, wing, high).on);
    LaidAt o = laid(x, s, v, wing, high);
    v = o.v;
    float whole = o.whole, a = o.a, side = o.side, on = wing > 0.f ? fabsf(s) : o.on;
    a = a + away * wing * x->reach / mostf(mean, 0.02f);
    float whole_way = g->to - g->from, along = (withinf(a, -half, half) / half + 1.f) / 2.f;
    float from = line_at(g->edges.ends[0], ROUND, along), to = line_at(g->edges.ends[1], ROUND, along);
    // A collar cut short at a shoulder hangs down there by as much less.
    float left = g->closed ? withinf((to - from) / whole_way, 0.f, 1.f) : 1.f;
    // The broad plate of one lies flat there: a little further down is far out over the arm.
    if (yoke > 0.f) left = mostf(1.f - (1.f - left) / (yoke * 0.6f), 0.f);
    // The ends of the whole follow their outline; the joints between lames the mean of the two.
    float by = ball ? mean : long_, top = read_at(&p->top, on) / by, low = read_at(&p->low, on) / by;
    // A small point in the middle of each lame's lower edge, as a file leaves it.
    float cusp = p->cusp > 0. ? (float)p->cusp * powf(mostf(1.f - fabsf(s) * x->half0 / 0.035f, 0.f), 1.5f) / by * v * (x->last ? 0.f : 1.f) : 0.f;
    float fan = (v - 0.5f) * (high - size) / long_, give = 0.f;
    // What a shoulder takes of a collar it takes of the broad plate that rests on it, and of the narrow ones above only what that lacks.
    if (yoke > 0.f) {
        float c = mostf(whole_way - (to - from), 0.f);
        // As much of it as leaves it still going down all the way: more, and it would turn back up under itself.
        float own = leastf(c, (whole_way - c) * yoke / (1.5f - yoke)), y = withinf((whole - (1.f - yoke)) / yoke, 0.f, 1.f);
        to = from + whole_way - (c - own);
        give = own * y * y * (2.f - y);
    }
    float t = from + (to - from) * whole - give - top * (1.f - whole) + low * left * whole + cusp + fan;
    if (!(wing > 0.f)) a = a * round_of(&g->edges, a, t);
    // Its upper end is of a ball about the joint there: how far round that this is.
    float about = cap > 0.f && t < 0.f ? cap * leastf(t / from, 1.f) : 0.f;
    if (cap > 0.f) t = mostf(t, 0.f);
    // And narrower the further round, or its corners would stand out beside a finger that is bent.
    a = a * (1.f - 0.38f * ease(about / mostf(cap, 1e-6f)));
    Ray ray = ray_of(&g->axis, g->face, a, t);
    const Field *f = &g->field;
    float inner = withinf(a, -half, half), r = field_at(f, inner, t), e = 0.01f;
    // Where the skin slopes, straight out is not as far off it.
    float da = (field_at(f, inner + e, t) - field_at(f, inner - e, t)) / (2.f * e) / mostf(r, 0.01f), dt = (field_at(f, inner, t + e) - field_at(f, inner, t - e)) / (2.f * e) / (ball ? mostf(r, 0.01f) : long_);
    r += (x->out + x->thick) * leastf(sqrtf(1.f + da * da + dt * dt), 2.2f) + (p->flutes > 0 ? x->flute : 0.f);
    // Out at its lower edge, over the next one.
    if (x->many) r += v * x->thick * 1.8f;
    if (x->lapped && s > 0.f) r += (x->thick + x->bead * 1.4f) * ease(((a - half) * mean + 0.022f) / 0.013f);
    // Its ends turned out.
    r += opens(p->flare.c[0], whole, long_) + opens(p->flare.c[1], 1.f - whole, long_) * sqrtf(left);
    // Round as a ball about a joint, towards that end.
    for (int k = 0; k < 2; k++) r += (float)p->dome.c[k] * mostf(1.f - sqr((k ? 1.f - whole : whole) / 0.55f), 0.f) * (1.f - 0.7f * ease(fabsf(s)));
    // A swell, fullest where it is said to be.
    r += (float)p->bulge * powf(mostf(sinf(FPI * powf(withinf(whole, 0.f, 1.f), x->full)), 0.f), 1.4f) * (1.f - 0.7f * ease(fabsf(s)));
    // A ridge down its middle, and flutes that spread from its lower end.
    r += (float)p->keel * powf(mostf(1.f - fabsf(s) / 0.5f, 0.f), 1.35f) * leastf(ease(whole * 5.f), 1.f);
    if (p->flutes > 0) r += x->flute * (powf(fabsf(cosf(s * (float)p->flutes * FPI)), 0.6f) - 1.f) * ease(whole * 4.f) * ease((1.f - fabsf(s)) * 6.f) * ease((1.f - v) * high / (x->band + 0.016f));
    // What is under the lame above lies as low as its flutes do, or they would come through that one's edge.
    if (p->flutes > 0 && x->l > 0) r -= x->flute * 1.2f * (1.f - ease((v - x->lap) * high / 0.014f));
    if (wing > 0.f) {
        // It leaves the limb as a flat leaf of its own, whatever the limb does under it, stands off it, and has a crease that runs out to where
        // its two lobes meet.
        float swell = (float)p->bulge * 0.5f * mostf(sinf(FPI * v), 0.f);
        float flat = (x->leaf[0] + x->leaf[1] * (t - x->leaf[2]) + x->out + x->thick + swell) / cosf(leastf(fabsf(a - x->at_leaf), 0.95f));
        r += (flat - r) * ease((s * away - 0.36f) / 0.44f) + x->stand * wing - x->tall * 0.20f * wing * powf(mostf(1.f - fabsf(v - 0.5f) / 0.5f, 0.f), 1.6f);
    }
    if (x->band > 0.f && !plain) {
        float d = side;
        if (x->l == 0 && !(ball && from <= 1e-3f)) d = leastf(d, v * high);
        if (x->last || x->many) d = leastf(d, (1.f - v) * high);
        r -= x->sunk * (1.f - ease((d - x->band) / SLOPE));
    }
    if (about > 0.f) {
        t = -r * sinf(about) / long_;
        return (SheetPlace){add(ray_of(&g->axis, g->face, a, t).o, mul(ray.d, r * cosf(about))), t};
    }
    return (SheetPlace){add(ray.o, mul(ray.d, r)), t};
}
static SheetPlace whole_shape(const void *of, float s, float v) { return shape(of, s, v, false); }
static SheetPlace plain_shape(const void *of, float s, float v) { return shape(of, s, v, true); }
/// `by` further in from a place on it, towards the line it stands round.
static V3 further_in(const LameOf *x, SheetPlace q, float by) { return sub(q.at, mul(unit(sub(q.at, ray_of(&x->g->axis, x->g->face, 0.f, q.t).o)), by)); }
static V3 further_out(const LameOf *x, SheetPlace q, float by) { return add(q.at, mul(unit(sub(q.at, ray_of(&x->g->axis, x->g->face, 0.f, q.t).o)), by)); }

static SheetHead head_of(Text name) { return recipe_is(name, "rose") ? HEAD_ROSE : recipe_is(name, "flat") ? HEAD_FLAT : HEAD_DOME; }
static bool finite3(V3 p) { return isfinite(X(p)) && isfinite(Y(p)) && isfinite(Z(p)); }

/// What each point of a foot and its shoe hangs on, where a plate goes over the toes: they say how each lame turns there.
typedef struct { const Figure *of; size_t v; } ToePoint;
LIST(ToePoint, ToePoints);

/// What a lame turns about when it hangs.
static LameFrame frame_of(Mem *m, const LameOf *x, const SheetRivets *rivets, const ToePoints *foot) {
    #define ON(s, v) shape(x, s, v, false)
    LameFrame o = {.off = x->out, .top = {ON(-0.8f, 0.02f).at, ON(0.8f, 0.02f).at}, .sides = {ON(-0.96f, 0.35f).at, ON(0.96f, 0.35f).at}, .low = ON(0.f, 1.f).at};
    for (int i = 0; i < 45; i++) {
        float s = (float)(i % 9) / 4.f - 1.f, v = (float)(i / 9) / 4.f;
        PUSH(m, o.inner, further_in(x, ON(s * 0.97f, v * 0.97f + 0.015f), x->thick));
    }
    if (foot->n) for (size_t i = 0; i < o.inner.n; i++) {
        size_t best = 0; float far = 0.f;
        for (size_t k = 0; k < foot->n; k++) { float d = len(sub(AT(foot->p[k].of->mesh.at, foot->p[k].v), o.inner.p[i])); if (!k || rank(d) < rank(far)) { best = k; far = d; } }
        const Hang *h = &foot->p[best].of->skin.p[foot->p[best].v];
        Shares w = {0};
        for (int k = 0; k < HANGS; k++) if (h->c[k].by > 0.f) PUSH(m, w, h->c[k]);
        PUSH(m, o.skin, w);
    }
    for (int i = 0; i < 9; i++) {
        float v = (float)i / 8.f;
        SheetPlace q = ON(0.f, v);
        PUSH(m, o.rows, (LameRow){{ray_of(&x->g->axis, x->g->face, 0.f, q.t).o, ON(-0.93f, v).at, q.at, ON(0.93f, v).at}});
    }
    for (int k = 0; k < OVER_W * OVER_H; k++) PUSH(m, o.over, further_in(x, ON((float)(k % OVER_W) / (float)(OVER_W - 1) * 2.f - 1.f, (float)(k / OVER_W) / (float)(OVER_H - 1)), x->thick));
    for (int k = 0; k < UNDER_W * UNDER_H; k++) {
        SheetPlace q = ON((float)(k % UNDER_W) / (float)(UNDER_W - 1) * 2.f - 1.f, (float)(k / UNDER_W) / (float)(UNDER_H - 1));
        // Between two places a flute may stand higher than at either.
        PUSH(m, o.under, x->p->flutes > 0 && x->l > 0 ? further_out(x, q, x->flute * 0.8f) : q.at);
    }
    // Its rivets too go under the one above as it swings.
    for (size_t i = 0; i < rivets->n; i++) PUSH(m, o.under, further_out(x, ON(X(rivets->p[i].at), Y(rivets->p[i].at)), rivets->p[i].r * 0.8f));
    #undef ON
    return o;
}
/// Its points across and down, no farther apart than its size asks for.
static void steps_of(Mem *m, const LameOf *x, Floats *s, Floats *v, float *across, float *down) {
    const RPlateRecipe *p = x->p;
    float a = -0.f, d = -0.f;
    V3 was = v3(0.f, 0.f, 0.f);
    for (int i = 0; i <= 24; i++) { V3 q = shape(x, (float)i / 12.f - 1.f, 0.5f, false).at; if (i) a += len(sub(q, was)); was = q; }
    for (int i = 0; i <= 12; i++) { V3 q = shape(x, 0.f, (float)i / 12.f, false).at; if (i) d += len(sub(q, was)); was = q; }
    const float fine = (float)p->fine, size = x->size, half0 = x->half0;
    const bool pole = x->g->axis.ball && x->g->from <= 1e-3f && x->l == 0;
    // Closer together at the ends, where its corners are, and with a line at each side of a border's step.
    static const float CORNER[7] = {0.04f, 0.11f, 0.21f, 0.34f, 0.5f, 0.72f, 1.f};
    float c = leastf((float)p->round, size * 0.5f), steps[3] = {x->band, x->band + SLOPE * 0.5f, x->band + SLOPE};
    Floats marks = {0}, sides = {0};
    for (int i = x->band > 0.f ? 0 : 3; i < 10; i++) {
        float y = i < 3 ? steps[i] : CORNER[i - 3] * c;
        if (!pole) PUSH(m, marks, y);
        PUSH(m, marks, size - y);
    }
    if (x->away != 0.f) PUSH(m, marks, size / 2.f);
    *v = smith_steps(m, size, mostf(fine, d / 120.f), marks);
    if (x->band > 0.f) for (int i = 0; i < 3; i++) PUSH(m, sides, half0 - steps[i]);
    Floats halfway = smith_steps(m, half0, leastf(mostf(fine, a / 160.f), half0 / ((float)(p->flutes > 1 ? p->flutes : 1) * 3.f)) * leastf(half0 / mostf(a / 2.f, 1e-4f), 1.2f), sides);
    for (size_t i = halfway.n; i-- > 0;) PUSH(m, *s, -halfway.p[i]);
    for (size_t i = 1; i < halfway.n; i++) PUSH(m, *s, halfway.p[i]);
    *across = a; *down = d;
}

static bool helmet(Mem *m, const RPlateRecipe *p, const Figure *f, Pose g, PlateSkins under, PlateSlots slots, bool few, const PlateAsk *ask, unsigned threads, PlateMade *out, const char **why) {
    size_t head;
    if (!bone_of(m, f, "head", ask, &head, why)) return false;
    if (!under.n) { *why = "a helmet needs a head"; return false; }
    Flags on = {0};
    SIZED(m, on, f->joints.n);
    for (size_t j = 0; j < on.n; j++) on.p[j] = rig_under(f, j, head);
    const Figure *u = under.p[0];
    V3s pts = {0};
    for (size_t v = 0; v < u->skin.n && v < u->mesh.at.n; v++) if (AT(on, u->skin.p[v].c[0].bone) && u->skin.p[v].c[0].by > 0.5f) PUSH(m, pts, u->mesh.at.p[v]);
    Skull skull;
    if ((*why = helm_skull(m, pts, AT(g, head).t, &skull))) return false;
    HelmMade made = {0};
    HelmAsk a = {
        .kind = said(m, p->helm.v.a), .plate = said(m, p->helm.v.b), .open = (float)p->helm.v.c, .thick = (float)p->thick, .roll = (float)p->rim, .roped = (float)p->roped, .border = (float)p->border, .step = (float)p->step,
        .rivets = p->rivets, .head = head_of(p->head), .fine = (float)p->fine, .mat = slots.mat, .trim = slots.trim, .few = few,
    };
    if ((*why = helm_make(m, &a, &skull, threads, &made))) return false;
    // What comes through it, a brow or a chin that is far from the usual.
    Bvh tree = bvh_new(m, made.outer, threads);
    *out = (PlateMade){.mesh = made.mesh, .light = made.light, .has_light = made.has_light, .rim = made.rim, .outer = made.outer};
    for (size_t i = 0; i < pts.n; i++) {
        V3 d = sub(pts.p[i], skull.at);
        Hit h;
        if (bvh_ray(&tree, skull.at, unit(d), len(d), &h) && len(d) - h.t > out->through) { out->through = len(d) - h.t; out->through_at = pts.p[i]; }
    }
    Shares w = {0};
    PUSH(m, w, (Share){(uint16_t)head, 1.f});
    PUSH(m, out->lames, w);
    PUSH(m, out->frames, (LameFrame){.top = {made.ends[0], made.ends[1]}, .sides = {made.ends[0], made.ends[1]}, .low = made.low});
    return true;
}

static bool holds(Mem *m, const Figure *f, const RTextReals *of, const PlateAsk *ask, Shares *out, const char **why) {
    for (size_t i = 0; i < of->n; i++) { size_t j; if (!bone_of(m, f, said(m, of->p[i].a), ask, &j, why)) return false; PUSH(m, *out, (Share){(uint16_t)j, (float)of->p[i].b}); }
    return true;
}
static void share_put(Mem *m, Shares *w, uint16_t bone, float by) { for (size_t i = 0; i < w->n; i++) if (w->p[i].bone == bone) { w->p[i].by += by; return; } PUSH(m, *w, (Share){bone, by}); }

bool plate_make(Mem *m, const RPlateRecipe *p, const Figure *f, Pose pose, PlateSkins under, Tri3s over, PlateSlots slots, bool few, const PlateAsk *ask, unsigned threads, PlateMade *out, const char **why) {
    *out = (PlateMade){0};
    if (p->helm.is) return helmet(m, p, f, pose, under, slots, few, ask, threads, out, why);
    if (!p->along.n) { *why = "a plate needs a line to stand round: along="; return false; }
    Ground2 *g = room(m, sizeof *g);
    *g = (Ground2){.p = p, .over = all_said(m, p->over), .along = all_said(m, p->along)};
    V3s through = {0};
    for (size_t i = 0; i < p->along.n; i++) { V3 at; if (!plate_place(m, f, pose, g->along.p[i], ask, threads, &at, why)) return false; PUSH(m, through, at); }
    if (p->along.n == 1) { g->axis.ball = true; g->axis.mid = through.p[0]; g->axis.up = unit(v3((float)p->up.c[0], (float)p->up.c[1], (float)p->up.c[2])); }
    else g->axis = line_through(m, through);
    const bool ball = g->axis.ball;
    // One that goes all the way round meets itself, rim to rim.
    const bool closed = g->closed = p->arc >= 355.;
    const float half = g->half = closed ? FPI : rad((float)p->arc / 2.f);
    const float from = g->from = ball ? rad((float)p->reach.c[0]) : (float)p->reach.c[0], to = g->to = ball ? rad((float)p->reach.c[1]) : (float)p->reach.c[1];
    const V3 face = g->face = unit(v3((float)p->face.c[0], (float)p->face.c[1], (float)p->face.c[2]));
    const float long_ = g->long_ = ball ? 0.1f : g->axis.far.p[g->axis.far.n - 1];
    // Its ends go past its span where its edge does.
    double top = 0., low = 0.;
    for (size_t i = 0; i < p->top.n; i++) top = most(top, fabs(p->top.p[i]));
    for (size_t i = 0; i < p->low.n; i++) low = most(low, fabs(p->low.p[i]));
    g->span[0] = from - (float)(top + p->wing.c[0]) / long_ - 0.02f;
    g->span[1] = to + (float)(low + p->wing.c[0]) / long_ + 0.02f;
    if (ball) { g->span[0] = mostf(g->span[0], 0.f); g->span[1] = leastf(g->span[1], FPI); }

    // ---- the skin it goes over
    Floats which;
    if (!wear_bones(m, f, g->over, ask->near, &which, why)) return false;
    Flags on = bones_on(m, which);
    Words plains = moved_plains(m, f);
    // And skin whose greatest share is another's while its own together are the most: in an armpit three bones of the back and the collar bone
    // share the half that is the trunk's. A plate takes its shape from the first, and only does not cut into the second.
    Tri3s tris = {0}, shared = {0}, others = {0}, limb = {0};
    for (size_t i = 0; i < over.n; i++) PUSH(m, tris, over.p[i]);
    // What goes all the way round a trunk or a neck ends before an arm: skin that goes with a limb its line does not run through would leave it
    // as that moves.
    Flags away = {0};
    SIZED(m, away, f->joints.n);
    bool trunk = true;
    float pits = FLT_MAX, tall = 1.6f;
    bool has_head = false;
    for (size_t j = 0; j < f->joints.n; j++) {
        const char *n = plains.p[j];
        away.p[j] = closed && !on.p[j] && STARTS(n, "upperarm", "thigh");
        for (size_t i = 0; i < p->along.n && away.p[j]; i++) { size_t w = strcspn(g->along.p[i], ":+"); if (strlen(n) == w && !strncmp(n, g->along.p[i], w)) away.p[j] = false; }
        if (on.p[j] && STARTS(n, "upperarm", "lowerarm", "hand", "thigh", "calf", "foot")) trunk = false;
        if (j < pose.n && (!strcmp(n, "upperarm_l") || !strcmp(n, "upperarm_r"))) pits = leastf(pits, Z(pose.p[j].t));
        if (j < pose.n && !has_head && !strcmp(n, "head")) { has_head = true; tall = Z(pose.p[j].t); }
        if (closed && !on.p[j] && !strncmp(n, "upperarm", 8) && strlen(n) < 11) PUSH(m, g->arms, AT(pose, j).t);
    }
    g->pits = pits - 0.045f * tall;
    for (size_t u = 0; u < under.n; u++) {
        const Figure *x = under.p[u];
        Flags own = {0}, mostly = {0}, gone = {0};
        SIZED(m, own, x->skin.n); SIZED(m, mostly, x->skin.n); SIZED(m, gone, x->skin.n);
        for (size_t v = 0; v < x->skin.n; v++) {
            const Hang *h = &x->skin.p[v];
            float s = -0.f;
            for (int k = 0; k < HANGS; k++) if (AT(on, h->c[k].bone)) s += h->c[k].by;
            own.p[v] = is_on(h, &on);
            mostly.p[v] = own.p[v] || s > 0.5f;
            gone.p[v] = is_on(h, &away);
        }
        Tris all = dress_tris(m, &x->mesh);
        for (size_t i = 0; i < all.n; i++) {
            const uint32_t *v = all.p[i].v;
            Tri3 at = {{AT(x->mesh.at, v[0]), AT(x->mesh.at, v[1]), AT(x->mesh.at, v[2])}};
            #define ALL(l) (AT(l, v[0]) && AT(l, v[1]) && AT(l, v[2]))
            if (ALL(gone)) PUSH(m, limb, at);
            if (ALL(own)) { PUSH(m, tris, at); continue; }
            PUSH(m, others, at);
            if (ALL(mostly)) PUSH(m, shared, at);
            #undef ALL
        }
    }
    if (!tris.n) { *why = rig_words(m, "no skin hangs on %s", joined(m, g->over, ", ")); return false; }
    // Of what lies round a trunk only: a limb's plate ends where the limb does.
    g->tree = bvh_new(m, tris, threads);
    if ((g->has_others = trunk && !closed && others.n)) g->others = bvh_new(m, others, threads);
    if ((g->has_shared = trunk && shared.n)) g->shared = bvh_new(m, shared, threads);
    if ((g->has_limb = closed && limb.n)) g->limb = bvh_new(m, limb, threads);
    float mean_all;
    if (!measured(m, g, threads, &mean_all, why)) return false;
    beside(m, g, f, plains, pose, under, threads);

    // ---- its lames
    const size_t lames = p->lames > 1 ? p->lames : 1;
    ToePoints foot = {0};
    bool toes = false;
    for (size_t i = 0; i < g->over.n; i++) toes = toes || !strncmp(g->over.p[i], "ball_", 5);
    if (toes) for (size_t u = 0; u < under.n; u++) for (size_t v = 0; v < under.p[u]->skin.n; v++) {
        const Hang *h = &under.p[u]->skin.p[v];
        float s = -0.f;
        for (int k = 0; k < HANGS; k++) s += STARTS(AT(plains, h->c[k].bone), "foot_", "ball_", "toe") ? h->c[k].by : 0.f;
        if (s > 0.6f) PUSH(m, foot, (ToePoint){under.p[u], v});
    }
    LameOf x = {.g = g, .p = p, .thick = (float)p->thick, .out = (float)p->out, .bead = (float)p->rim, .band = (float)p->border, .sunk = (float)p->step, .tall = (float)p->wing.c[0], .reach = (float)p->wing.c[1], .stand = (float)p->wing.c[2], .many = lames > 1};
    // The side of it that looks away from the body has the wing.
    if (!ball && x.tall > 0.f) {
        float o[2];
        for (int k = 0; k < 2; k++) { Ray r = ray_of(&g->axis, face, k ? -1.2f : 1.2f, (from + to) / 2.f); o[k] = fabsf(X(add(r.o, r.d))); }
        x.away = o[0] >= o[1] ? 1.f : -1.f;
    }
    // Lames that go all the way round, a gorget's, lap at the back and are pinned there: one end lies over the other.
    x.lapped = closed && !ball && lames > 1;
    x.yoke = lames > 1 ? (float)p->yoke : 0.f;
    x.cap = ball || from >= 0.f ? 0.f : rad((float)p->cap);
    typedef struct { Mesh mesh; float off; } Few;
    LIST(Few, Fews);
    Fews few_of = {0};
    Floats large = {0};
    float strip = 0.f, none = 0.f;
    for (size_t l = 0; l < lames; l++) {
        // Each reaches in under the one above it.
        float per = x.yoke > 0.f ? (float)(lames - 1) / (1.f - x.yoke) : (float)lames;
        #define ENDS(l) ((l) == lames ? 1.f : (float)(l) / per)
        float here = ENDS(l);
        x.l = l;
        x.last = l + 1 == lames;
        x.v0 = here - (l > 0 ? (float)p->lap * (here - ENDS(l - 1)) : 0.f);
        x.v1 = ENDS(l + 1);
        #undef ENDS
        // The share of it that is under there.
        x.lap = (here - x.v0) / (x.v1 - x.v0);
        // As far round as it is itself: a collar's broad plate goes round twice what its narrow ones do, and what is drawn on it by the mean of
        // them all would be twice as wide there as it is high.
        x.mean = mean_all;
        if (!ball && lames > 1) {
            float s = -0.f;
            for (int i = 0; i < 32; i++) s += field_at(&g->field, ((float)i / 31.f * 2.f - 1.f) * half, from + (to - from) * (x.v0 + x.v1) / 2.f);
            x.mean = s / 32.f + x.out;
        }
        x.size = (to - from) * (x.v1 - x.v0) * (ball ? x.mean : long_);
        x.half0 = half * x.mean;
        // Where its two sides meet it is as near to its axis as it gets anywhere: a cuff's at its waist, where they would run into each other if
        // they were kept apart by how wide it is as a whole.
        x.meet = x.mean;
        if (closed && !ball) {
            for (int i = 0; i < 16; i++) for (int k = 0; k < 2; k++) { float r = field_at(&g->field, k ? half : -half, from + (to - from) * (x.v0 + (x.v1 - x.v0) * (float)i / 15.f)) + x.out; if (isfinite(r)) x.meet = leastf(x.meet, r); }
            x.meet = mostf(x.meet, x.mean * 0.4f);
        }
        // No deeper than a fifth of how far apart they are: on a finger's scale they would be crumpled foil.
        x.flute = leastf((float)p->flute, x.half0 * 2.f / (float)(p->flutes > 1 ? p->flutes : 1) * 0.2f);
        // The plane that leaf lies in: how far out its middle is, how that changes down it, and where that is.
        x.at_leaf = x.away * leastf(0.80f * half, 1.5f);
        if (x.away != 0.f) {
            static const float K[5] = {-1.f, -0.5f, 0.f, 0.5f, 1.f};
            float mid = from + (to - from) * (x.v0 + x.v1) / 2.f, d = (to - from) * (x.v1 - x.v0) * 0.42f, r[5], sum = -0.f, clear = 0.f;
            for (int k = 0; k < 5; k++) sum += r[k] = field_at(&g->field, x.at_leaf, mid + d * K[k]);
            float slope = (2.f * (r[4] - r[0]) + r[3] - r[1]) / (5.f * d), c = sum / 5.f;
            // Clear of all of them.
            for (int k = 0; k < 5; k++) clear = mostf(clear, r[k] - c - slope * d * K[k]);
            x.leaf[0] = c + clear; x.leaf[1] = slope; x.leaf[2] = mid;
        }
        x.full = logf(0.5f) / logf(withinf((float)p->full, 0.05f, 0.95f));
        Floats s = {0}, v = {0};
        float across, down;
        steps_of(m, &x, &s, &v, &across, &down);
        // What is through it: on out from there one comes out of the skin, by a face that looks the same way.
        for (size_t j = 0; j < v.n; j++) for (size_t i = 0; i < s.n; i += 2) {
            SheetPlace q = shape(&x, s.p[i], v.p[j], false);
            if (!finite3(q.at)) { *why = NO_SHAPE; return false; }
            // The ball of a joint is inside the limb on its other side.
            if (x.cap > 0.f && q.t < 0.f) continue;
            V3 d = unit(sub(q.at, ray_of(&g->axis, face, 0.f, q.t).o));
            Hit h;
            if (!bvh_ray(&g->tree, q.at, d, 0.05f, &h)) continue;
            const V3 *t = AT(g->tree.tris, h.tri).p;
            if (h.t > out->through && dot(cross(sub(t[1], t[0]), sub(t[2], t[0])), d) > 0.f) { out->through = h.t; out->through_at = q.at; }
        }
        // ---- holes, and rivets along its upper edge, or down the sides of lames that slide
        SheetHoles holes = {0};
        if (l == 0 && lames == 1) for (size_t i = 0; i < p->holes.n; i++) {
            const double *h = p->holes.p[i].c;
            float a = (float)h[2], b = (float)h[3];
            PUSH(m, holes, smith_round(m, v2((float)h[0], (float)h[1]), a, b, spot(withinf(mostf(a * x.half0, b * x.size) / 0.0016f, 12.f, 48.f))));
        }
        SheetRivets rivets = {0};
        if (p->rivets > 0) {
            float r = leastf(withinf(x.bead * 1.15f, 0.0018f, 0.0045f), x.size * 0.12f), inset = x.band > 0.f ? x.band * 0.5f : leastf(x.bead * 2.f + r * 2.f, x.size * 0.3f);
            float y = l == 0 ? inset / x.size : leastf(x.lap + inset / x.size, 0.6f);
            for (size_t i = x.lapped; i < p->rivets; i++) {
                float at = p->rivets > 1 ? (float)i / (float)(p->rivets - 1) * 2.f - 1.f : 0.f;
                PUSH(m, rivets, (SheetRivet){v2(at * (1.f - (inset + r * 0.5f) * 1.6f / x.half0), y), r, head_of(p->head)});
            }
        }
        PUSH(m, out->frames, frame_of(m, &x, &rivets, &foot));
        Sheet sheet = {
            .surface = {whole_shape, &x}, .across = s, .down = v, .holes = holes, .on_ball = ball, .ball = g->axis.mid, .ball_pole = g->axis.up, .two = p->arc > 200., .turn = !ball,
            .pole = ball && from <= 1e-3f && l == 0, .ends = {l == 0, x.last}, .lap = x.lap, .thick = x.thick, .roll = x.bead, .inner = x.bead * 0.5f, .roped = (float)p->roped, .number = (float)l + 1.f,
            .mat = slots.mat, .trim = slots.trim, .edge = EDGE, .rivets = rivets, .shown = !few,
        };
        SheetMade one;
        if ((*why = smith_work(m, &sheet, &strip, &out->rim, threads, &one))) return false;
        float area = -0.f;
        for (size_t i = 0; i < faces_of(&one.mesh); i++) area += len(face_way(&one.mesh, i));
        PUSH(m, large, area);
        for (size_t i = 0; i < one.outer.n; i++) PUSH(m, out->outer, one.outer.p[i]);
        mesh_add(m, &out->mesh, &one.mesh);
        if (few) {
            float off = leastf(spare_off(across, down), x.thick * 0.6f);
            Sheet light = spare_of(m, &sheet, (SheetForm){plain_shape, &x}, off, threads);
            V3s no_rim = {0};
            if ((*why = smith_work(m, &light, &none, &no_rim, threads, &one))) return false;
            PUSH(m, few_of, (Few){one.mesh, off});
        }
    }
    // From the last up: each keeps clear of the one that lies under it.
    for (size_t i = few_of.n; i-- > 0;) few_of.p[i].mesh = spare_sheet(m, &few_of.p[i].mesh, few_of.p[i].off, x.thick, i + 1 < few_of.n ? &few_of.p[i + 1].mesh : NULL, threads);
    for (size_t i = 0; i < few_of.n; i++) mesh_add(m, &out->light, &few_of.p[i].mesh);
    out->has_light = few;
    // Where blows land: on what stands out of a body and looks up or ahead. A shoulder, a knee and a fist take them, a hollow and the back few.
    V3s up = rig_smooth_normals(m, &out->mesh);
    const char *name_ = said(m, p->name);
    size_t name = strlen(name_);
    if (name >= 2 && (!strcmp(name_ + name - 2, "_l") || !strcmp(name_ + name - 2, "_r"))) name -= 2;
    #define NAMED(s) (name == strlen(s) && !strncmp(name_, s, name))
    float takes = NAMED("pauldron") || NAMED("poleyn") || NAMED("couter") || NAMED("gauntlet") || NAMED("besagew") ? 1.f : NAMED("backplate") || NAMED("gorget_back") || NAMED("gorget_neck") ? 0.3f : 0.6f;
    #undef NAMED
    Floats struck = {0};
    SIZED(m, struck, up.n);
    for (size_t i = 0; i < up.n; i++) struck.p[i] = takes * ease(withinf(0.35f - Y(up.p[i]) * 0.5f + Z(up.p[i]) * 0.7f, 0.f, 1.f));
    mesh_set(m, &out->mesh, "mark:struck", BY_POINT, &(Data){.kind = OF_F32, .f32 = struck});
    // Of a piece in lames only the great one and the outermost have their edge of the other metal: where all have, none stands out.
    size_t great = 0;
    for (size_t l = 1; l < lames; l++) if (rank(large.p[l]) > rank(large.p[great])) great = l;
    size_t seen = x.lapped && x.yoke == 0.f ? 1 : lames;       // of a collar that is its upper edge
    Mesh *both[2] = {&out->mesh, &out->light};
    for (int k = 0; k < 2; k++) {
        Ids of = dress_layer(both[k], "mat"), leaf = dress_layer(both[k], "leaf"), now = {0};
        if (!mesh_layer(both[k], "mat") || !mesh_layer(both[k], "leaf")) continue;
        SIZED(m, now, of.n);
        for (size_t i = 0; i < of.n; i++) now.p[i] = of.p[i] != EDGE ? of.p[i] : p->every || AT(leaf, i) == great + 1 || leaf.p[i] == seen ? slots.trim : slots.mat;
        mesh_set(m, both[k], "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = now});
    }
    // ---- what it hangs on
    Shares hold[2] = {0};
    if (!holds(m, f, &p->hold.c[0], ask, &hold[0], why) || !holds(m, f, &p->hold.c[1], ask, &hold[1], why)) return false;
    for (size_t l = 0; l < lames; l++) {
        float k = lames > 1 ? (float)l / (float)(lames - 1) : 0.f;
        Shares w = {0};
        for (int e = 0; e < 2; e++) { float by = e ? k : 1.f - k; if (by > 0.f) for (size_t i = 0; i < hold[e].n; i++) share_put(m, &w, hold[e].p[i].bone, hold[e].p[i].by * by); }
        PUSH(m, out->lames, w);
    }
    return true;
}

bool plate_all(Mem *m, RPlateRecipes plates, const Figure *f, Pose g, PlateSkins skins, const PlateSkins worn[2], const PlateSlots *slots, bool few, const PlateAsk *ask, unsigned threads, PlatesMade *out, size_t *which, const char **why) {
    *out = (PlatesMade){0};
    for (size_t i = 0; i < plates.n; i++) {
        const RPlateRecipe *p = &plates.p[i];
        // Those made before it that it lies on.
        Tri3s on = {0};
        for (size_t o = 0; o < i; o++) {
            bool above = false;
            for (size_t k = 0; k < p->above.n; k++) above = above || recipe_alike(p->above.p[k], plates.p[o].name);
            if (above) for (size_t k = 0; k < out->p[o].outer.n; k++) PUSH(m, on, out->p[o].outer.p[k]);
        }
        LIST(const Figure *, Under);
        Under under = {0};
        const PlateSkins *over = &worn[!p->hang];
        for (size_t k = 0; k < skins.n; k++) PUSH(m, under, skins.p[k]);
        for (size_t k = 0; k < over->n && k < p->after; k++) if (over->p[k]) PUSH(m, under, over->p[k]);
        PlateMade one;
        if (!plate_make(m, p, f, g, (PlateSkins){under.p, under.n}, on, slots[i], few, ask, threads, &one, why)) { *which = i; return false; }
        solid_box_uv(m, &one.mesh, 0, 1., (D2){{0., 0.}});
        PUSH(m, *out, one);
    }
    return true;
}

enum { SHARES = 512, LAMES = 128 };                           // how many steps there are from one lame to the next one a strap goes to, and how many lames there may be
float plate_between(float a, float b, float share) {
    size_t s = spot(roundf(share * (float)SHARES));
    return s == 0 ? a : s == SHARES ? b : a + b * (float)LAMES + (float)(s * LAMES * LAMES);
}
SharesList plate_held(Mem *m, Floats of, SharesList lames) {
    SharesList o = {0};
    SIZED(m, o, of.n);
    #define ONE(k) ({ size_t k_ = (k); &AT(lames, (k_ < 1 ? 1 : k_ > lames.n ? lames.n : k_) - 1); })
    for (size_t i = 0; i < of.n; i++) {
        size_t n = spot(roundf(of.p[i]));
        Shares w = {0};
        const Shares *a = ONE(n < LAMES ? n : n % LAMES);
        float share = n < LAMES ? 0.f : (float)(n / (LAMES * LAMES)) / (float)SHARES;
        for (size_t k = 0; k < a->n; k++) PUSH(m, w, (Share){a->p[k].bone, n < LAMES ? a->p[k].by : a->p[k].by * (1.f - share)});
        if (n >= LAMES) { const Shares *b = ONE(n / LAMES % LAMES); for (size_t k = 0; k < b->n; k++) share_put(m, &w, b->p[k].bone, b->p[k].by * share); }
        o.p[i] = w;
    }
    #undef ONE
    return o;
}
