// src/forge/arms/bow.rs in C, its first half: bows whose limbs bend and whose string stays as long as it was, and arrows.
#include <float.h>
#include "forge/arm.h"

static const char *const ARROWS[] = {"none", "bodkin", "broadhead", "barbed", "blunt", "fire", NULL}, *const WRAPS[] = {"leather", "cord", "none", NULL};
static void bow(const RArm *a, ArmMake *o);
static void lone(const RArm *a, ArmMake *o);
const ArmTable arm_bow = {
    .weapon = "bow",
    .nums = {{"long", 0.7, 2.3}, {"brace", 0.08, 0.3}, {"wide", 0.012, 0.07}, {"draw", 0., 1.}},
    .words = {{"arrow", ARROWS}, {"wrap", WRAPS}},
    .sorts = (const ArmSort[]){
        {"longbow", {"english", "war"}, {1.82, 0.175, 0.032, 0.}, {"none", "leather"}},
        {"flatbow", {"hunting"}, {1.55, 0.175, 0.062, 0.}, {"none", "leather"}},
        {"recurve", {"elven"}, {1.45, 0.205, 0.036, 0.}, {"none", "leather"}},
        {"horse", {"composite", "mongol"}, {1.18, 0.205, 0.034, 0.}, {"none", "cord"}},
        {0}},
    .make = bow,
};
const ArmTable arm_arrow = {
    .weapon = "arrow",
    .nums = {{"long", 0.15, 1.2}, {"thick", 0.004, 0.016}, {"vane", 0., 0.03}},
    .sorts = (const ArmSort[]){
        {"bodkin", {"war"}, {0.76, 0.0086, 0.0135}, {0}},
        {"broadhead", {"hunting"}, {0.76, 0.0084, 0.0140}, {0}},
        {"barbed", {"swallowtail"}, {0.76, 0.0088, 0.0150}, {0}},
        {"blunt", {"bird"}, {0.74, 0.0086, 0.0135}, {0}},
        {"fire", {"flaming"}, {0.80, 0.0090, 0.0135}, {0}},
        {"bolt", {"quarrel"}, {0.36, 0.0110, 0.0165}, {0}},
        {0}},
    .make = lone,
};
#define ARROW_OF(text) ((ArmArrow)WHICH(text, "none", "bodkin", "broadhead", "barbed", "blunt", "fire", "bolt"))
static void lone(const RArm *a, ArmMake *o) {
    arm_shaft(a, o, ROOT, ARROW_OF(a->kind), arm_n(a, "long"), arm_n(a, "thick") / 2.f, arm_n(a, "vane"), AS_IS);
    arm_point(o, "nock", ROOT, NO_AXIS, NO_AXIS);
    arm_point(o, "tip", ROOT, v3(0.f, 0.f, arm_n(a, "long")), NO_AXIS);
}

// ---- an arrow
typedef struct { float w, at, from, l, t; } Point;                          // its head: a small blade
static V2 point_mid(const void *of, float u) { const Point *p = of; return v2(0.f, p->from + p->l * u); }
static float point_side(const void *of, float u) { const Point *p = of; return p->w * (u < p->at ? mix(0.30f, 1.f, ease(u / p->at)) : mostf(1.f - powf((u - p->at) / (1.f - p->at), 1.35f), 0.f)); }
static float point_thick(const void *of, float u) { const Point *p = of; return mix(p->t, 0.0008f, powf(u, 1.5f)); }
static void pointed(ArmBody *b, Point p, Floats us, float ground) { arm_leaf(&(ArmLeaf){.mid = point_mid, .left = point_side, .right = point_side, .thick = point_thick, .of = &p, .level = true, .ground = ground, .hollow = 0.9f, .us = us}, b, 3); }

typedef struct { const RArm *a; ArmMake *o; const char *on; float r, vane, lo, l; bool bolt; int fine; ArmTo to; size_t n; } Shaft;
#define PUT_ON(s, mat, b) PUT_IN(arm_of_joint((s)->o, (s)->on, mat), b, false, p, (s)->to.f((s)->to.of, p))
/// How far a vane stands out at a share of it. A few barbs have parted at the edge, not at the same place on each.
static float vane_edge(const Shaft *w, int v, float k) {
    static const float TORN[3][2] = {{0.31f, 0.34f}, {0.58f, 0.22f}, {0.80f, 0.42f}}; float torn = 0.f;
    for (int i = 0; i < 3; i++) { float at = TORN[i][0] + 0.05f * (float)((v * 3 + i * 2) % 5) / 5.f; torn = mostf(torn, TORN[i][1] * mostf(1.f - fabsf((k - at) / 0.024f), 0.f)); }
    return w->vane * (w->bolt ? mostf(ease(k / 0.10f) * (1.f - 0.55f * k) * (1.f - ease((k - 0.90f) / 0.10f)), 0.03f) : mostf(ease(k / 0.10f) * powf(mostf(1.f - k, 0.f), 0.62f) * 1.08f, 0.02f)) * (1.f - torn);
}
/// Its feathers, bound on before and behind.
static void feathered(const Shaft *w) {
    const RArm *a = w->a; Mem *m = w->o->m; float r = w->r, lo = w->lo, l = w->l; bool bolt = w->bolt; int fine = w->fine, vanes = bolt ? 2 : 3; size_t many = arm_many(a, 26, 8); ArmBody *f = arm_body(m), *quills = arm_body(m), *t = arm_body(m);
    static const float UP[4] = {0.f, 0.35f, 0.7f, 1.f};
    for (int v = 0; v < vanes; v++) {
        float turn = (float)v * FTAU / (float)vanes + (bolt ? 0.f : FPI / 2.f);
        // It goes a little round the shaft, which is what turns an arrow in its flight.
        #define ANGLE(k) (turn + (bolt ? 0.f : 0.16f * ((k) - 0.5f)))
        #define OUT(k) ({ float g_ = ANGLE(k); v3(cosf(g_), sinf(g_), 0.f); })
        #define FLAT(k) ({ float g_ = ANGLE(k); v3(-sinf(g_), cosf(g_), 0.f); })
        SIDES(side) {
            Rows rows = ROWS(many + 1, i, ({ float k = (float)i / (float)many; V3 out = OUT(k), flat = FLAT(k); LINE(4, j, ({
                // A vane bows a little, and its barbs lean to the tail.
                float h = UP[j], s = side * 0.00040f * (1.f - 0.75f * h) + 0.0016f * h * h * (bolt ? 0.f : 1.f), z = lo + l * k - 0.007f * h * (k > 0.05f ? 1.f : 0.4f);
                add(add(mul(out, r * 0.92f + vane_edge(w, v, k) * h), mul(flat, s)), v3(0.f, 0.f, mostf(z, lo - 0.004f))); })); }));
            V3 out = OUT(0.5f), flat = mul(FLAT(0.5f), side);
            PATCH(f, rows, false, SOFT(0), FLATLY(out, AXIS_Z), p, flat);
        }
        // The quill it grows from.
        ROD(quills, EACH_OF(V3s, k, arm_steps(m, -0.05f, 1.03f, 8), add(mul(OUT(k), r * 0.97f), v3(0.f, 0.f, lo + l * k))), 6, k, 0.0010f * (1.f - 0.45f * k));
        #undef ANGLE
        #undef OUT
        #undef FLAT
    }
    PUT_ON(w, "Horn", quills);
    PUT_ON(w, "Feather", f);
    V3 from = w->to.f(w->to.of, NO_AXIS);
    PUSH(m, w->o->lies, ((ArmLies){"Feather", from, unit(sub(w->to.f(w->to.of, AXIS_Z), from))}));
    FOR(float, z, lo - 0.007f, lo + l - 0.004f) for (int i = 0; i < (fine == 0 ? 3 : 5); i++) arm_turned(t, v3(0.f, 0.f, z + 0.00165f * (float)i), AXIS_Z, AXIS_X, THE(V2s, v2(r * 0.98f, 0.f), v2(r + 0.0008f, 0.0008f), v2(r * 0.98f, 0.0016f)), w->n, 1.f, SOFT(0));
    PUT_ON(w, fine == 2 ? "Wire" : "Thread", t);
    if (fine == 0) return;
    // Its owner's bands, painted before the feathers.
    ArmBody *c = arm_body(m);
    FOR(V2, z, v2(0.016f, 0.010f), v2(0.029f, 0.003f), v2(0.035f, 0.003f)) arm_turned(c, v3(0.f, 0.f, lo + l + X(z)), AXIS_Z, AXIS_X, THE(V2s, v2(r * 0.99f, 0.f), v2(r * 1.03f, 0.0003f), v2(r * 1.03f, Y(z) - 0.0003f), v2(r * 0.99f, Y(z))), w->n, 1.f, BY_ANGLE);
    PUT_ON(w, "Thread", c);
}

typedef struct { float lo, hi, r; } Rag;
static V2 rag_half(const void *of, float z) { const Rag *w = of; float k = withinf((z - w->lo) / (w->hi - w->lo), 0.f, 1.f), q = w->r * 0.78f + 0.0066f * powf(mostf(sinf(FPI * k), 0.f), 0.40f); return v2(q, q); }
/// Rags soaked in pitch behind a long point.
static void burning(const Shaft *w, ArmBody *b, float from, float length) {
    const RArm *a = w->a; Mem *m = w->o->m; float r = w->r; ArmBody *c = arm_body(m), *t = arm_body(m), *u = arm_body(m); Rag rag = {from - 0.022f, from + 0.028f, r}; float lo = rag.lo, hi = rag.hi;
    SWEEP(b, arm_line(m, v3(0.f, 0.f, from), v3(0.f, 0.f, length), 6), AXIS_X, k, ALL_HARD, true, ({ float q = r * 0.86f * mostf(1.f - powf(k, 1.4f), 0.01f); V2S(v2(q, 0.f), v2(0.f, q), v2(-q, 0.f), v2(0.f, -q)); }));
    Stem s = {{0}, {rag_half, &rag}, 1.f}; size_t per = arm_many(a, 18, 8);
    STEM(&s, c, arm_steps(m, lo, hi, 18), most_of(w->n, 16), z, g, 0.0010f);
    stem_wound(&s, c, v2(lo + 0.002f, hi - 0.004f), 0.0095f, per, V2S(v2(0.f, 0.0002f), v2(0.06f, 0.0018f), v2(0.5f, 0.0015f), v2(1.0f, 0.0012f), v2(1.08f, 0.0002f)), 0.4f, 1.f);
    stem_wound(&s, c, v2(lo + 0.001f, hi + 0.002f), 0.0145f, per, V2S(v2(0.f, 0.0010f), v2(0.06f, 0.0028f), v2(0.4f, 0.0026f), v2(0.62f, 0.0020f), v2(0.68f, 0.0004f)), 2.0f, -1.f);
    PUT_ON(w, "Cloth", c);
    // Tied on with cord, below and above.
    for (int i = 0; i < 4; i++) stem_bead(&s, t, lo + 0.006f + 0.0019f * (float)i, 0.0013f, most_of(w->n, 14));
    for (int i = 0; i < 3; i++) stem_bead(&s, t, hi - 0.010f + 0.0019f * (float)i, 0.0013f, most_of(w->n, 14));
    PUT_IN(u, t, false, p, ({ float l = mostf(hypotf(X(p), Y(p)), 1e-6f), q = 1.f + 0.0022f / l; v3(X(p) * q, Y(p) * q, Z(p)); }));
    PUT_ON(w, "Thread", u);
}

void arm_shaft(const RArm *a, ArmMake *o, const char *on, ArmArrow kind, float length, float r, float vane, ArmTo to) {
    Mem *m = o->m; bool bolt = kind == BOLT; int fine = arm_fine(a); size_t n = arm_many(a, 12, 6);
    static const float HEAD[] = {0.056f, 0.062f, 0.058f, 0.066f, 0.030f, 0.085f, 0.056f};
    float end = length - HEAD[kind]; Shaft w = {a, o, on, r, vane, bolt ? 0.030f : 0.032f, bolt ? 0.095f : fine == 0 ? 0.105f : 0.135f, bolt, fine, to, n};
    // ---- the shaft, a little fuller in its middle, that ends inside its head and its nock
    ArmBody *b = arm_body(m);
    b->held = 0.2f;
    arm_turned(b, NO_AXIS, AXIS_Z, AXIS_X, THE(V2s, v2(r * 0.9f, bolt ? 0.002f : 0.011f), v2(r, 0.014f), v2(r * 1.02f, end * 0.5f), v2(r * 0.96f, end - 0.002f)), n, 1.f, SOFT(0));
    PUT_ON(&w, "Wood", b);
    b = arm_body(m);
    if (bolt) arm_turned(b, NO_AXIS, AXIS_Z, AXIS_X, THE(V2s, v2(r * 0.94f, 0.f), v2(r * 1.06f, 0.0012f), v2(r * 1.06f, 0.006f), v2(r * 0.98f, 0.0075f)), n, 1.f, BY_ANGLE);   // flat behind, for a string that shoves it
    else {
        // One piece with a slot for the string: a sleeve, and what is left of it on both sides of that.
        arm_turned(b, NO_AXIS, AXIS_Z, AXIS_X, THE(V2s, v2(r * 1.05f, 0.0035f), v2(r * 1.08f, 0.009f), v2(r * 0.99f, 0.0165f)), n, 1.f, SOFT(0));
        SIDES(s) SWEEP(b, V3S(v3(0.f, 0.f, 0.0038f), v3(0.f, 0.f, 0.f), v3(0.f, 0.f, -0.0036f), v3(0.f, 0.f, -0.0048f)), AXIS_X, k, BY_ANGLE, true, ({
            float q = r * mix(1.05f, 0.96f, k > 0.95f ? 3.f : k), a0 = asinf(0.0016f / q); LINE2(9, i, ({ float g = a0 + (FPI - 2.f * a0) * (float)i / 8.f; v2(q * cosf(g), s * q * sinf(g)); })); }));
    }
    PUT_ON(&w, fine == 0 && !bolt ? "Wood" : "Horn", b);
    if (vane > 0.0005f) feathered(&w);
    // ---- its head on a socket
    b = arm_body(m);
    float sock = bolt ? 0.024f : 0.022f, z0 = end - 0.004f, from = z0 + sock, l = length - from; Floats us = arm_along(m, arm_many(a, 14, 6));
    arm_turned(b, v3(0.f, 0.f, z0), AXIS_Z, AXIS_X, THE(V2s, v2(r * 0.90f, 0.f), v2(r * 1.18f, 0.0004f), v2(r * 1.24f, 0.0014f), v2(r * 1.18f, 0.0030f), v2(r * 1.12f, 0.007f), v2(r * 0.80f, sock), v2(r * 0.62f, sock + 0.004f)), n, 1.f, BY_ANGLE);
    if (bolt || kind == BODKIN) {
        // Round where it meets its socket, square from there on.
        float t = r * (bolt ? 1.22f : 1.02f);
        SWEEP(b, arm_line(m, v3(0.f, 0.f, from - 0.004f), v3(0.f, 0.f, length), 14), AXIS_X, k, BY_ANGLE, true, ({
            float q = k < 0.26f ? mix(0.70f * r, t, ease(k / 0.26f)) : t * mostf(1.f - powf((k - 0.26f) / 0.74f, 1.35f), 0.01f), e = 1.f + ease((k - 0.04f) / 0.16f);
            LINE2(16, i, ({ float g = (float)i / 16.f * FTAU, s = sinf(g), c = cosf(g); v2(q * signum(c) * powf(fabsf(c), e), q * signum(s) * powf(fabsf(s), e)); })); }));
    } else if (kind == BROADHEAD) pointed(b, (Point){0.0150f, 0.16f, from, l, 0.0032f}, us, 0.0042f);
    else if (kind == BARBED) {
        arm_barbed(b, 0.f, from + 0.010f, length, 0.0150f, 0.017f, 0.0030f, arm_many(a, 14, 6));
        SWEEP(b, arm_line(m, v3(0.f, 0.f, from - 0.002f), v3(0.f, 0.f, from + l * 0.72f), 8), AXIS_X, k, SOFT(0), true, arm_oval(m, r * mix(0.74f, 0.30f, k), r * mix(0.76f, 0.34f, k), 1.f, 10));
    } else if (kind == BLUNT) arm_turned(b, v3(0.f, 0.f, from - 0.006f), AXIS_Z, AXIS_X, THE(V2s, v2(r * 0.86f, 0.f), v2(r * 0.98f, 0.003f), v2(r * 1.35f, 0.007f), v2(r * 1.80f, 0.011f), v2(r * 2.04f, 0.0145f), v2(r * 2.10f, l * 0.5f + 0.006f), v2(r * 2.08f, l + 0.0010f), v2(r * 1.98f, l + 0.0034f), v2(r * 1.78f, l + 0.0050f), v2(r * 1.50f, l + 0.0056f), v2(r * 1.20f, l + 0.0050f), v2(r * 0.70f, l + 0.0040f), v2(0.f, l + 0.0036f)), most_of(n, 20), 1.f, SOFT(0));
    else burning(&w, b, from, length);
    PUT_ON(&w, "Steel", b);
    if (fine < 2) return;
    b = arm_body(m);
    FOR(float, z, z0 - 0.012f, z0 - 0.004f) arm_turned(b, v3(0.f, 0.f, z), AXIS_Z, AXIS_X, THE(V2s, v2(r * 0.98f, 0.f), v2(r + 0.0012f, 0.0012f), v2(r + 0.0012f, 0.0024f), v2(r * 0.98f, 0.0036f)), n, 1.f, SOFT(0));
    PUT_ON(&w, "Brass", b);
}

// ---- a bow's limbs. None of this asks for room: a drawn bow is worked out thousands of times.
typedef enum { LONGBOW, FLATBOW, RECURVE, HORSE } Sort;
enum { STEPS = 64, TIP = STEPS - 1, BELLY = TIP - 3, PIECES = 6 };
/// The line of a limb from the hand up.
typedef struct { V3 pts[STEPS + 1]; } Limb;
/// A line in the bow's plane: a string's, or the belly it may lie on.
typedef struct { V2 p[BELLY + 1]; size_t n; } Line;

/// How far each step of a limb is turned when all of it is turned by one degree: most in its working part.
static float work(Sort kind, float k) {
    return kind == HORSE ? ease((k - 0.14f) / 0.12f) * (1.f - ease((k - 0.66f) / 0.08f)) : kind == RECURVE ? ease((k - 0.16f) / 0.14f) * (1.f - 0.75f * ease((k - 0.70f) / 0.2f)) : ease((k - 0.08f) / 0.16f) * (1.f - 0.45f * ease((k - 0.7f) / 0.3f));
}
/// The rest line at a share up the limb: its direction in degrees from up. The tips of a recurve turn away from the archer again.
static float lean(Sort kind, float k) {
    if (kind == LONGBOW || kind == FLATBOW) return -2.f - 19.f * powf(k, 1.1f);
    if (kind == RECURVE) return 10.f * (1.f - ease(k / 0.2f)) - 25.f * ease(k / 0.34f) + 66.f * ease((k - 0.66f) / 0.30f);
    return 14.f * (1.f - ease(k / 0.16f)) - 40.f * ease(k / 0.26f) + 14.f * ease((k - 0.45f) / 0.2f) + 46.f * ease((k - 0.68f) / 0.06f);
}
/// The line, bent on by `more` degrees in all.
static Limb limb(Sort kind, float half, float more) {
    float all = -0.f, turn = 0.f; V3 p = NO_AXIS; Limb l;
    #define SHARE(i) (((float)(i) + 0.5f) / (float)STEPS)
    for (int i = 0; i < STEPS; i++) all += work(kind, SHARE(i));
    l.pts[0] = p;
    for (int i = 0; i < STEPS; i++) {
        float k = SHARE(i);
        turn -= more * work(kind, k) / all;
        float t = rad(lean(kind, k) + turn);
        l.pts[i + 1] = p = add(p, mul(v3(sinf(t), 0.f, cosf(t)), half / (float)STEPS));
    }
    #undef SHARE
    return l;
}
/// Half a stave through (x) and half across (y) at a share up a limb.
static V2 stave(Sort kind, float broad, float k) {
    if (kind == LONGBOW) { float t = 1.f - 0.60f * powf(k, 1.3f); return v2(broad * 1.04f * t, broad * t); }
    float grip = 1.f - ease(k / (kind == HORSE ? 0.13f : 0.17f));
    if (kind == FLATBOW) return v2(mix(0.0072f * (1.f - 0.35f * k), 0.0175f, grip), mix(broad * (1.f - 0.74f * ease((k - 0.40f) / 0.60f)), 0.0135f, grip));
    if (kind == RECURVE) return v2(mix(0.0088f * (1.f - 0.35f * k), 0.0190f, grip), mix(broad * (1.f - 0.50f * ease((k - 0.35f) / 0.55f)), 0.0138f, grip));
    float ear = ease((k - 0.68f) / 0.07f);
    return v2(mix(mix(0.0070f, 0.0162f, grip), 0.0125f * (1.f - 0.45f * ease((k - 0.75f) / 0.25f)), ear), mix(mix(broad, 0.0138f, grip), 0.0072f, ear));
}
static const float STRING = 0.0013f;
/// The belly of a limb as a string finds it: its outline there, moved out by the string's own half, from the tip down.
static Line belly(Sort kind, float broad, const Limb *l) {
    Line out = {.n = 0};
    for (int i = TIP; i >= 4; i--) {
        V3 w = unit(sub(l->pts[i + 1], l->pts[i - 1])); float k = (float)i / (float)STEPS, d = X(stave(kind, broad, k)) + (k > (kind == HORSE ? 0.90f : 0.945f) ? 0.0012f : 0.0004f) + (STRING + 0.0006f);
        out.p[out.n++] = v2(X(l->pts[i]) - Z(w) * d, Z(l->pts[i]) + X(w) * d);
    }
    return out;
}
static float far(V2 a, V2 b) { return hypotf(X(a) - X(b), Y(a) - Y(b)); }
/// A string drawn tight from the first of these to `end`, over whatever of the belly stands in its way.
static Line taut(const Line *belly, V2 end) {
    Line l = {.n = 0};
    for (size_t i = 0; i <= belly->n; i++) {
        V2 c = i < belly->n ? belly->p[i] : end;
        for (; l.n > 1; l.n--) { V2 a = l.p[l.n - 2], b = l.p[l.n - 1]; if ((X(b) - X(a)) * (Y(c) - Y(b)) - (Y(b) - Y(a)) * (X(c) - X(b)) > 0.f) break; }
        l.p[l.n++] = c;
    }
    return l;
}
static V2 line_at(const Line *l, float s) { for (size_t i = 0; i + 1 < l->n; i++) { float d = far(l->p[i], l->p[i + 1]); if (s <= d) return mix2(l->p[i], l->p[i + 1], s / mostf(d, 1e-9f)); s -= d; } return l->p[l->n - 1]; }
/// Half a string: rigid pieces end to end from the tip to the nock, short ones where it lies on the limb; and where they meet.
typedef struct { float length[PIECES]; size_t n; } Rope;
typedef struct { V2 p[PIECES + 1]; size_t n; float over; } Hung;
/// Cut to a line it lies on at rest.
static Rope rope_of(const Line *l) {
    V2 end = l->p[l->n - 1]; Hung at = {.p = {l->p[0]}, .n = 1}; Rope r = {.n = 0};
    if (l->n > 2) {
        float a = far(l->p[0], l->p[1]), b = 0.f; bool two = a > 0.03f;
        for (size_t i = 0; i + 2 < l->n; i++) b += far(l->p[i], l->p[i + 1]);
        // From where it first lies on the limb to where it leaves it.
        for (int i = two ? 0 : 1; i <= (two ? 2 : 5); i++) {
            float s = two ? a + (mostf(b, a + 0.004f) - a) * (float)i / 2.f : 0.f + (b - 0.f) * (float)i / 5.f; V2 p = end;
            for (size_t j = 0; j + 1 < l->n; j++) { float d = far(l->p[j], l->p[j + 1]); if (s <= d) { p = mix2(l->p[j], l->p[j + 1], s / d); break; } s -= d; }
            at.p[at.n++] = p;
        }
    }
    at.p[at.n++] = end;
    for (size_t i = 0; i + 1 < at.n; i++) r.length[r.n++] = far(at.p[i], at.p[i + 1]);
    return r;
}
/// Where its pieces meet on such a line, and how much too long the way to the nock is for its last one.
static Hung hung(const Rope *r, Line l) {
    V2 end = l.p[l.n - 1]; Hung at = {.p = {l.p[0]}, .n = 1}; float done = 0.f;
    for (size_t i = 0; i + 1 < r->n; i++) {
        // The place on the line that is so far, as the crow flies, from the last.
        float chord = r->length[i], a = done, b = done + chord * 1.3f; V2 from = at.p[at.n - 1];
        for (int k = 0; k < 24; k++) { float c = (a + b) / 2.f; if (far(line_at(&l, c), from) < chord) a = c; else b = c; }
        done = (a + b) / 2.f;
        at.p[at.n++] = line_at(&l, done);
    }
    at.over = far(at.p[at.n - 1], end) - r->length[r->n - 1];
    at.p[at.n++] = end;
    return at;
}

/// The pieces of each half of a string, from its tip; and the bones its limbs bend on, with how far up each is.
static const char *const STRINGS[2][6] = {{"string_up_1", "string_up_2", "string_up_3", "string_up_4", "string_up_5", "string_up"}, {"string_low_1", "string_low_2", "string_low_3", "string_low_4", "string_low_5", "string_low"}};
static const char *const BONES[2][3] = {{"limb_up_1", "limb_up_2", "limb_up_3"}, {"limb_low_1", "limb_low_2", "limb_low_3"}};
static const float B[3] = {0.18f, 0.42f, 0.68f};

typedef struct { const RArm *a; ArmMake *o; Sort kind; int fine; float broad, half, brace, length, grip, drop, nz, nock; Limb l; Rope ropes[2]; Hung lies[2]; } Bow;
static V2 size(const Bow *w, float k) { return stave(w->kind, w->broad, k); }
static float reach(const Bow *w, float d) { return -w->brace - d * leastf(0.70f - w->brace, w->length * 0.36f); }
static float over(const Bow *w, const Limb *l, int h, V2 end) { Line b = belly(w->kind, w->broad, l); return hung(&w->ropes[h], taut(&b, end)).over; }

/// A stave's outline: flat at its back (+x), round in its belly.
static V2s section(Mem *m, Sort kind, float x, float y, size_t n, float k) {
    // Round where a hand goes round it.
    float hold = 1.f - ease((k - 0.15f) / 0.06f), back = kind == LONGBOW ? 0.62f : 0.92f, e = mix(kind == FLATBOW || kind == HORSE ? 0.72f : 1.f, 1.f, hold);
    return EACH_OF(V2s, p, arm_oval(m, x, y, 1.f, n), v2(X(p) * (X(p) > 0.f ? back : 1.f), signum(Y(p)) * powf(fabsf(Y(p)) / y, e) * y));
}
/// How a horn nock is rounded off, by the share up it.
static float thorn_end(float k) { return 1.f - 0.88f * powf(withinf((k - 0.55f) / 0.45f, 0.f, 1.f), 2.6f); }
static V3 on_limb(const Limb *l, float k) { size_t j = least_of(spot(k), STEPS - 1); return lerp(l->pts[j], l->pts[j + 1], k - (float)j); }
static V3s along_limb(Mem *m, const Bow *w, float s, Floats ks) { return EACH_OF(V3s, k, ks, ({ V3 p = on_limb(&w->l, k * 64.f); v3(X(p), Y(p), s * Z(p)); })); }
static V2 hand_mid(const void *of, float z) { const Bow *w = of; return v2(X(on_limb(&w->l, leastf(fabsf(z) / w->half * 64.f, 63.f))) + (w->kind == LONGBOW ? -0.0025f : 0.f), 0.f); }
static V2 hand_half(const void *of, float z) { const Bow *w = of; V2 s = size(w, fabsf(z) / w->half); return v2(X(s) + 0.0008f, Y(s) + 0.0008f); }

/// The stave, from tip to tip in one piece, its horn nocks, and what the hand holds.
static void staved(const Bow *w) {
    const RArm *a = w->a; ArmMake *o = w->o; Mem *m = o->m; Sort kind = w->kind; bool horse = kind == HORSE; int fine = w->fine; size_t n = least_of(arm_many(a, 48, 14), 64), sides = arm_many(a, kind == FLATBOW || horse ? 16 : 14, 8), few_ = arm_many(a, 16, 8); float horn = horse ? 0.90f : 0.945f, grip = w->grip, drop = w->drop;
    V3s pts = LINE(2 * n + 1, i, ({ size_t j = i < n ? n - i : i - n, at = spot(roundf((float)j / (float)n * 64.f)); V3 p = AT(((V3s){(V3 *)w->l.pts, STEPS + 1, STEPS + 1}), at); i < n && at ? v3(X(p), Y(p), -Z(p)) : p; }));
    // Under its horn the wood is cut to a cone.
    SWEEP(arm_of(o, "Wood"), pts, AXIS_X, t, SOFT(0), true, ({ float k = fabsf(t * 2.f - 1.f), c = 1.f - 0.86f * withinf((k - horn - 0.006f) / (0.988f - horn), 0.f, 1.f); V2 s = size(w, k); section(m, kind, X(s) * c, Y(s) * c, sides, k); }));
    SIDES(s) {
        Floats ks = arm_steps(m, horn, 1.0f, arm_many(a, 20, 6));
        SWEEP(arm_of(o, "Horn"), along_limb(m, w, s, ks), AXIS_X, k, SOFT(0), true, ({
            size_t i = spot(roundf(k * (float)(ks.n - 1))); V2 z = size(w, ks.p[least_of(i, ks.n - 1)]); float e = mix(0.0005f, 0.0013f, ease(k * 6.f)), end = thorn_end(k), q = mix(horn, 1.f, k);
            // The groove its string lies in.
            float g = 0.0016f * mostf(1.f - fabsf((q - 0.985f) / 0.006f), 0.f), round = ease(k * 2.4f), x = mostf((X(z) + e) * end - g, 0.0008f), y = mostf((Y(z) + e) * end - g, 0.0008f);
            V2s one = section(m, kind, x, y, few_, q), two = arm_oval(m, x, y, 1.f, few_);
            LINE2(least_of(one.n, two.n), j, mix2(one.p[j], two.p[j], round)); }));
    }
    // ---- what the hand holds
    Stem s = {{hand_mid, w}, {hand_half, w}, 0.95f}; Text wrap = arm_w(a, "wrap");
    if (!IS(wrap, "none")) {
        ArmBody *g = arm_of(o, "Grip");
        g->held = 0.8f;
        // What is seen between its turns goes with the stave, which bends in the hand: one straight from end to end came out through them.
        stem_lining(&s, g, -grip - drop, grip - drop, 0.0004f, arm_many(a, 24, 10));
        stem_grip(&s, g, v2(-grip - drop, grip - drop), wrap, arm_d(a));
    }
    // Of string: that is held by the hand, where thread goes with the limbs and would be drawn out between the two.
    if (fine == 0) { FOR(float, z, -grip - drop, grip - drop) for (int k = 0; k < 5; k++) stem_bead(&s, arm_of(o, "String"), z + ((float)k - 2.f) * 0.0021f, 0.0012f, arm_many(a, 18, 8)); }
    else FOR(float, z, -grip - drop - 0.003f, grip - drop + 0.003f) haft_band(arm_of(o, "Brass"), &s, z, a, fine);
    // Bindings of thread up the limbs: turns side by side, as square as the limb, with an end that stands off it.
    Floats places = horse ? KEPT(Floats, 0.24f, 0.66f, 0.74f) : fine == 0 ? (Floats){0} : KEPT(Floats, 0.22f, 0.52f, 0.80f);
    EACH(float, at, places) SIDES(up) {
        Floats ks = arm_steps(m, at - 0.012f, at + 0.012f, 8);
        SWEEP(arm_of(o, fine == 2 ? "Wire" : "Thread"), along_limb(m, w, up, ks), AXIS_X, t, BY_ANGLE, true, ({ size_t i = least_of(spot(roundf(t * 8.f)), 8); float e = i == 0 || i == 8 ? 0.0007f : i % 2 == 1 ? 0.0014f : 0.0010f; V2 z = size(w, ks.p[i]);
            EACH_OF(V2s, q, section(m, kind, X(z), Y(z), sides, ks.p[i]), ({ float l = mostf(hypotf(X(q), Y(q)), 1e-6f); v2(X(q) * (1.f + e / l), Y(q) * (1.f + e / l)); })); }));
    }
    // A rest for the arrow, and a stone over and under the hand.
    if (fine == 2) SIDES(q) FOR(float, z, -grip - drop - 0.032f, w->nz + 0.026f) {
        V3 p = stem_at(&s, z, q * FPI / 2.f, 0.f), out = v3(0.f, q, 0.f);
        arm_turned(arm_of(o, "Brass"), p, out, AXIS_Z, THE(V2s, v2(0.0068f, -0.002f), v2(0.0068f, 0.0008f), v2(0.0052f, 0.0018f)), arm_many(a, 20, 8), 1.f, SOFT(0));
        arm_gem(arm_of(o, "Gem"), add(p, v3(0.f, q * 0.0006f, 0.f)), out, v2(0.0050f, 0.0050f), 0.0034f, true);
    }
}

/// Its string, in halves that each hang from a tip and lie on the limb where that is in the way.
static void strung(const Bow *w) {
    const RArm *a = w->a; ArmMake *o = w->o; Mem *m = o->m; size_t n = arm_many(a, 6, 4); const char *wound = w->fine == 2 ? "Wire" : "Thread"; float r = STRING; V3 tip = w->l.pts[TIP];
    for (int h = 0; h < 2; h++) {
        float up = h ? -1.f : 1.f; const Hung *on = &w->lies[h]; size_t last = on->n - 1;
        #define KNOT(i) v3(X(on->p[i]), 0.f, up * Y(on->p[i]))
        for (size_t i = 0; i < last; i++) {
            const char *name = STRINGS[h][5 - (last - 1 - i)]; bool ends = i + 1 == last;
            // The halves end a hair apart, so that they are two; each begins a little inside the one before.
            V3 from = KNOT(i), to = ends ? add(KNOT(last), v3(0.f, 0.f, up * 0.0002f)) : KNOT(i + 1), way = unit(sub(to, from));
            ROD(arm_of_joint(o, name, "String"), arm_line(m, i ? add(from, mul(way, -0.0004f)) : from, to, ends ? 6 : 1), n, k, r);
            // Served where the arrow's nock and the fingers go.
            if (ends) ROD(arm_of_joint(o, name, wound), V3S(add(to, mul(way, -0.055f)), to), n, k, r * 1.5f);
            if (i == 0) {
                // Whipped where the loop is closed.
                float s = leastf(len(sub(to, from)) * 0.9f, 0.026f);
                ROD(arm_of_joint(o, name, wound), V3S(add(from, mul(way, 0.0025f)), add(from, mul(way, s))), n, k, r * 1.45f);
                // The loop round the horn, in its groove, from the belly where the string leaves it, up round the back.
                V2 q = size(w, 0.985f); float c = thorn_end(w->kind == HORSE ? 0.85f : 0.73f); V3 u = unit(sub(w->l.pts[TIP + 1], w->l.pts[TIP - 1]));
                V3s ring = LINE(21, j, ({
                    float g = (float)j / 20.f * FTAU, x = -(X(q) + 0.0013f) * c * cosf(g), y = (Y(q) + 0.0013f) * c * sinf(g), z = 0.0045f * (1.f - cosf(g)) / 2.f, near = powi((1.f + cosf(g)) / 2.f, 6);
                    V3 p = add(tip, add(mul(v3(Z(u), 0.f, -X(u)), x), mul(u, z)));
                    // It begins where the string does.
                    v3(mix(X(p), X(on->p[0]), near), y, up * mix(Z(p), Y(on->p[0]), near)); }));
                SWEEP(arm_of_joint(o, name, "String"), ring, AXIS_Z, k, SOFT(0), false, arm_oval(m, r, r, 1.f, n));
            }
            arm_joint(o, name, i == 0 ? BONES[h][2] : STRINGS[h][5 - (last - i)], from);
        }
        #undef KNOT
    }
}

// ---- drawn and let go
static V3 bone(const Bow *w, float up, float k) { V3 p = w->l.pts[spot(k * 64.f)]; return v3(X(p), 0.f, up * Z(p)); }
static const float *shares(Sort kind) { static const float S[2][3] = {{0.34f, 0.36f, 0.30f}, {0.42f, 0.36f, 0.22f}}; return S[kind == HORSE || kind == RECURVE]; }
/// The limb when its three bones are turned by `more` degrees in all.
static Limb turned_by(const Bow *w, float more) {
    Limb l = w->l; V3 on[3]; const float *share = shares(w->kind);
    for (int i = 0; i < 3; i++) on[i] = bone(w, 1.f, B[i]);
    for (int i = 0; i < 3; i++) {
        V3 c = on[i]; float g = rad(more * share[i]), s = sinf(g), k = cosf(g);
        #define GO(q) do { V3 d_ = sub(q, c); q = add(c, v3(X(d_) * k - Z(d_) * s, 0.f, X(d_) * s + Z(d_) * k)); } while (0)
        for (int j = i + 1; j < 3; j++) GO(on[j]);
        for (size_t j = spot(B[i] * 64.f) + 1; j <= STEPS; j++) GO(l.pts[j]);
        #undef GO
    }
    return l;
}
/// How far a piece of half a string leans from up.
static float leans(const Hung *h, size_t i) { return deg(atan2f(X(h->p[i + 1]) - X(h->p[i]), Y(h->p[i]) - Y(h->p[i + 1]))); }
/// The bow drawn so far, or its limbs shaken when it is not.
static void key(const Bow *w, ArmTurns *list, double t, float d, float shake) {
    Mem *m = w->o->m; const float *share = shares(w->kind);
    for (int h = 0; h < 2; h++) {
        float up = h ? -1.f : 1.f, more = shake, s[PIECES] = {-shake}; size_t n = w->ropes[h].n;
        if (d > 0.f) {
            V2 end = v2(reach(w, d), h ? -w->nz : w->nz);
            more = UNTIL(0.f, 130.f, x, ({ Limb l = turned_by(w, x); over(w, &l, h, end) > 0.f; }));
            Limb l = turned_by(w, more); Line b = belly(w->kind, w->broad, &l); Hung now = hung(&w->ropes[h], taut(&b, end));
            // Each turns from what it hangs on, which is turned already.
            float held = more;
            for (size_t i = 0; i < n; i++) { s[i] = leans(&now, i) - leans(&w->lies[h], i) - held; held += s[i]; }
        }
        for (int i = 0; i < 3; i++) PUSH(m, *list, ((ArmTurn){t, BONES[h][i], v3(0.f, -up * more * share[i], 0.f)}));
        for (size_t i = 0; i < n; i++) PUSH(m, *list, ((ArmTurn){t, STRINGS[h][6 - n + i], v3(0.f, -up * s[i], 0.f)}));
    }
}
static void moves(const Bow *w) {
    Mem *m = w->o->m; ArmTurns a1 = {0}, a2 = {0}, s1 = {0}, s2 = {0}; float nock = w->nock, side = (Y(size(w, 0.05f)) + 0.006f) * 0.9f;
    // Let go, at 120 frames a second: a string lies down on its curl within one of 30, which is a jump.
    static const float LET[] = {1.f, 0.97f, 0.89f, 0.78f, 0.67f, 0.56f, 0.45f, 0.34f, 0.23f, 0.11f, 0.f};
    // An arrow goes with the string, always over its rest, and flies from it.
    #define LIES(x) v3(0.f, 0.f, deg(atan2f(side, -(x))) - deg(atan2f(side, -nock)))
    #define ARROW(turns, slides, t, x) do { PUSH(m, slides, ((ArmTurn){t, "arrow", v3((x) - nock, 0.f, 0.f)})); PUSH(m, turns, ((ArmTurn){t, "arrow", LIES(x)})); } while (0)
    if (!IS(arm_w(w->a, "arrow"), "none")) {
        for (int i = 0; i <= 24; i++) { float k = (float)i / 24.f, x = reach(w, ease(k)); ARROW(a1, s1, 0.8 * (double)k, x); }
        for (size_t i = 0; i < COUNT(LET); i++) ARROW(a2, s2, (double)i / 120., reach(w, LET[i]));
        PUSH(m, s2, ((ArmTurn){0.30, "arrow", v3(9.f, 0.f, 0.f)}));
    }
    #undef ARROW
    #undef LIES
    // A key a frame: a string drawn off a curl is nowhere on a line between two others.
    for (int i = 0; i <= 24; i++) { float k = (float)i / 24.f; key(w, &a1, 0.8 * (double)k, mostf(ease(k), 1e-4f), 0.f); }
    static const struct { double t; float s; } SHAKEN[] = {{0.12, 1.4f}, {0.15, -0.8f}, {0.21, 0.4f}, {0.30, 0.f}};
    for (size_t i = 0; i < COUNT(LET); i++) key(w, &a2, (double)i / 120., LET[i], LET[i] > 0.f ? 0.f : -2.2f);
    for (size_t i = 0; i < COUNT(SHAKEN); i++) key(w, &a2, SHAKEN[i].t, 0.f, SHAKEN[i].s);
    PUSH(m, w->o->motions, ((ArmMotion){"Draw", 0.8, a1, s1, 0.}));
    PUSH(m, w->o->motions, ((ArmMotion){"Loose", 0.3, a2, s2, 120.}));
}

typedef struct { V3 at, side, fore, aim; } Aimed;
static V3 aimed(const void *of, V3 p) { const Aimed *w = of; return add(w->at, add(mul(w->side, X(p)), add(mul(w->fore, Y(p)), mul(w->aim, Z(p))))); }

static void bow(const RArm *a, ArmMake *o) {
    Mem *m = o->m; Sort kind = (Sort)WHICH(a->kind, "longbow", "flatbow", "recurve", "horse"); float length = arm_n(a, "long"), broad = arm_n(a, "wide") / 2.f, brace = arm_n(a, "brace"), draw = arm_n(a, "draw"), half = length / 2.f;
    // The arc is longer than the bow is tall.
    for (int i = 0; i < 4; i++) { Limb l = limb(kind, half, 0.f); half *= length / 2.f / Z(l.pts[TIP]); }
    // A hand's middle is a little under the bow's, so that the arrow passes close over it, level with where it is nocked.
    Bow w = {.a = a, .o = o, .kind = kind, .fine = arm_fine(a), .broad = broad, .half = half, .brace = brace, .length = length, .grip = kind == HORSE ? 0.052f : 0.060f, .drop = 0.022f};
    w.nz = w.grip - w.drop + 0.018f;
    // Braced so far that the string stands a hand from the grip: it hangs from what of the limb is furthest back.
    float set = UNTIL(-40.f, 60.f, x, ({ Limb l = limb(kind, half, x); Line b = belly(kind, broad, &l); float back = FLT_MAX; for (size_t i = 0; i < b.n; i++) back = leastf(back, X(b.p[i])); back > -brace; }));
    w.l = limb(kind, half, set);
    Line tight = belly(kind, broad, &w.l);
    for (int h = 0; h < 2; h++) { Line l = taut(&tight, v2(-brace, h ? -w.nz : w.nz)); w.ropes[h] = rope_of(&l); }
    float nock = w.nock = reach(&w, draw), nz = w.nz;
    if (draw > 0.f) w.l = limb(kind, half, UNTIL(0.f, 170.f, x, ({ Limb l = limb(kind, half, x); over(&w, &l, 0, v2(nock, nz)) > 0.f; })));
    tight = belly(kind, broad, &w.l);
    for (int h = 0; h < 2; h++) w.lies[h] = hung(&w.ropes[h], taut(&tight, v2(nock, h ? -nz : nz)));
    staved(&w);
    strung(&w);
    // ---- the bones its limbs bend on
    for (int h = 0; h < 2; h++) for (int i = 0; i < 3; i++) arm_joint(o, BONES[h][i], i ? BONES[h][i - 1] : ROOT, bone(&w, h ? -1.f : 1.f, B[i]));
    APPEND(o->bends, THE(ArmWords, "Wood", "Horn", "Thread", "Wire"));
    if (draw == 0.f) moves(&w);
    // ---- an arrow on it
    float y = Y(size(&w, 0.05f)) + 0.006f; ArmArrow which = ARROW_OF(arm_w(a, "arrow"));
    if (which != NO_ARROW) {
        V3 aim = unit(v3(0.f - nock, y * 0.9f, 0.f)), side = unit(cross(AXIS_Y, aim)); Aimed to = {v3(nock, 0.f, nz), side, cross(aim, side), aim};
        arm_shaft(a, o, "arrow", which, mostf(0.76f, fabsf(nock) + 0.10f), 0.0043f, 0.0135f, (ArmTo){aimed, &to});
        arm_joint(o, "arrow", ROOT, to.at);
    }
    arm_point(o, "grip_l", ROOT, v3(0.f, 0.f, -w.drop), NO_AXIS);
    arm_point(o, "nock", "string_up", v3(nock, 0.f, nz), v3(0.f, 90.f, 0.f));
    arm_point(o, "rest", ROOT, v3(X(size(&w, 0.05f)) * 0.4f, y, nz), v3(0.f, 90.f, 0.f));
}
