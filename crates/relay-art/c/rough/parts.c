// Pieces of a body by themselves, to be set into a clay that has none yet, or in place of what it has: an eye in its lids, a nose, a muzzle, an ear, a paw, a hoof, a bird's foot,
// a leg by its joints. They are balls, limbs and small meshes that melt into what is there or are cut out of it, so whatever they are set into needs no form of its own there.
//
// Each is worked out in numbers of its own size, in its own ways: x ahead (an eye's toward the nose, an ear's toward its tip), y up (an ear's: ahead), z out, away from the thing's middle.
// What lies on the skin, an eye and an ear, comes out round (0, 0, 0), and clay lays it where it is to be; the rest lies at `pts`.
#include "rough/herd.h"

static const float PI32 = 3.14159265358979323846f, TAU32 = 6.28318530717958647692f;

typedef enum { DOG, CAT, HORSE, COW, PIG, BIRD, SCALED, MAN, BEAR, RAT } Clan;
/// r: the ball beside the opening's width; up, low: how far the lids stand open; tilt: how much higher the outer corner is; lid: how thick; out: how far the ball stands out; brow, over: how thick the fold above is, and how far it hangs over; hollow: how deep it lies between brow, nose and cheek, a person's 1.
typedef struct { float r, up, low, tilt, lid, out, brow, over, hollow; } Eyed;
/// tip: how pointed; wide: half as wide as it is long; cup: how far it is rolled, 0 to 1; hang: hangs of itself.
typedef struct { float tip, wide, cup; bool hang; } Eared;
typedef struct { const char *kind; Clan clan; Eyed eye; float eyed; Eared ear; float head, leg, paw; } Kin;      // eyed: how wide an eye is beside its way to the nose; head, leg, paw: a muzzle's, a lower leg's and a paw's length, heights of the whole
static const Kin KIN[] = {
    {"hound", DOG, {0.42f, 0.23f, 0.25f, -0.03f, 0.095f, 0.40f, 0.17f, 0.06f, 0.70f}, 0.225f, {0.00f, 0.30f, 0.0f, true}, 0.155f, 0.31f, 0.150f}, {"dog", DOG, {0.42f, 0.24f, 0.19f, 0.07f, 0.080f, 0.40f, 0.16f, 0.06f, 0.70f}, 0.215f, {0.75f, 0.32f, 0.7f, false}, 0.165f, 0.33f, 0.150f},
    {"wolf", DOG, {0.42f, 0.21f, 0.16f, 0.16f, 0.080f, 0.34f, 0.18f, 0.10f, 0.70f}, 0.20f, {0.80f, 0.34f, 0.7f, false}, 0.175f, 0.33f, 0.150f}, {"fox", DOG, {0.42f, 0.21f, 0.16f, 0.18f, 0.080f, 0.34f, 0.15f, 0.08f, 0.60f}, 0.225f, {0.90f, 0.36f, 0.8f, false}, 0.190f, 0.30f, 0.140f},
    {"cat", CAT, {0.47f, 0.35f, 0.29f, 0.13f, 0.060f, 0.40f, 0.03f, 0.f, 0.06f}, 0.70f, {0.80f, 0.56f, 0.8f, false}, 0.110f, 0.33f, 0.140f}, {"panther", CAT, {0.43f, 0.24f, 0.19f, 0.17f, 0.090f, 0.34f, 0.18f, 0.12f, 0.60f}, 0.36f, {0.10f, 0.50f, 0.7f, false}, 0.140f, 0.30f, 0.160f},
    {"lion", CAT, {0.42f, 0.22f, 0.17f, 0.18f, 0.095f, 0.32f, 0.20f, 0.13f, 0.65f}, 0.28f, {0.00f, 0.52f, 0.7f, false}, 0.170f, 0.30f, 0.160f}, {"bear", BEAR, {0.44f, 0.24f, 0.20f, 0.04f, 0.100f, 0.30f, 0.18f, 0.06f, 0.50f}, 0.15f, {0.00f, 0.52f, 0.7f, false}, 0.190f, 0.26f, 0.180f},
    {"boar", PIG, {0.43f, 0.22f, 0.16f, 0.05f, 0.110f, 0.26f, 0.20f, 0.12f, 0.40f}, 0.11f, {0.70f, 0.36f, 0.6f, false}, 0.260f, 0.24f, 0.140f}, {"pig", PIG, {0.43f, 0.20f, 0.15f, 0.04f, 0.120f, 0.24f, 0.20f, 0.14f, 0.40f}, 0.14f, {0.60f, 0.40f, 0.5f, false}, 0.200f, 0.22f, 0.130f},
    {"rat", RAT, {0.47f, 0.42f, 0.38f, 0.f, 0.060f, 0.62f, 0.f, 0.f, 0.00f}, 0.30f, {0.00f, 0.44f, 0.6f, false}, 0.250f, 0.30f, 0.160f}, {"horse", HORSE, {0.45f, 0.27f, 0.19f, -0.02f, 0.085f, 0.50f, 0.17f, 0.10f, 0.45f}, 0.15f, {0.95f, 0.24f, 1.0f, false}, 0.250f, 0.26f, 0.130f},
    {"cow", COW, {0.45f, 0.27f, 0.20f, 0.02f, 0.095f, 0.46f, 0.15f, 0.08f, 0.45f}, 0.15f, {0.55f, 0.30f, 0.6f, false}, 0.230f, 0.25f, 0.120f}, {"goat", COW, {0.45f, 0.26f, 0.20f, 0.02f, 0.085f, 0.46f, 0.15f, 0.07f, 0.40f}, 0.17f, {0.75f, 0.24f, 0.7f, false}, 0.190f, 0.27f, 0.110f},
    {"deer", COW, {0.45f, 0.28f, 0.20f, 0.03f, 0.080f, 0.50f, 0.15f, 0.08f, 0.45f}, 0.17f, {0.80f, 0.28f, 0.8f, false}, 0.180f, 0.28f, 0.090f}, {"dragon", SCALED, {0.45f, 0.24f, 0.22f, 0.10f, 0.110f, 0.40f, 0.22f, 0.16f, 0.60f}, 0.20f, {0.f, 0.f, 0.f, false}, 0.120f, 0.28f, 0.170f},
    {"wyvern", SCALED, {0.45f, 0.24f, 0.22f, 0.10f, 0.110f, 0.40f, 0.22f, 0.16f, 0.60f}, 0.20f, {0.f, 0.f, 0.f, false}, 0.120f, 0.28f, 0.170f}, {"raptor", SCALED, {0.46f, 0.32f, 0.28f, 0.06f, 0.090f, 0.44f, 0.18f, 0.12f, 0.50f}, 0.24f, {0.f, 0.f, 0.f, false}, 0.200f, 0.30f, 0.190f},
    {"bird", BIRD, {0.46f, 0.44f, 0.44f, 0.f, 0.070f, 0.42f, 0.f, 0.f, 0.00f}, 0.32f, {0.f, 0.f, 0.f, false}, 0.140f, 0.18f, 0.160f}, {"eagle", BIRD, {0.46f, 0.38f, 0.43f, 0.f, 0.070f, 0.36f, 0.24f, 0.24f, 0.30f}, 0.36f, {0.f, 0.f, 0.f, false}, 0.110f, 0.12f, 0.170f},
    {"gull", BIRD, {0.46f, 0.42f, 0.43f, 0.f, 0.070f, 0.40f, 0.10f, 0.06f, 0.00f}, 0.28f, {0.f, 0.f, 0.f, false}, 0.130f, 0.12f, 0.140f}, {"parrot", BIRD, {0.46f, 0.44f, 0.44f, 0.f, 0.100f, 0.40f, 0.f, 0.f, 0.00f}, 0.42f, {0.f, 0.f, 0.f, false}, 0.090f, 0.08f, 0.140f},
    {"human", MAN, {0.41f, 0.20f, 0.13f, 0.03f, 0.075f, 0.30f, 0.11f, 0.02f, 0.80f}, 0.62f, {0.00f, 0.29f, 0.0f, false}, 0.028f, 0.25f, 0.150f},
};
static const Kin *kin_of(const char *kind) { for (size_t i = 0; i < sizeof KIN / sizeof *KIN; i++) if (!strcmp(KIN[i].kind, kind)) return &KIN[i]; return NULL; }
typedef enum { NO_ORGAN, EYE, NOSE, MUZZLE, EAR, PAW, HOOF, FOOT, FORELEG, HINDLEG } Organ;
static const char *const NAMED[] = {[EYE] = "eye", [NOSE] = "nose", [MUZZLE] = "muzzle", [EAR] = "ear", [PAW] = "paw", [HOOF] = "hoof", [FOOT] = "foot", [FORELEG] = "foreleg", [HINDLEG] = "hindleg"};
static bool hoofed(const Kin *k) { return k->clan == HORSE || k->clan == COW || k->clan == PIG; }
static bool has_part(const Kin *k, Organ p) {
    const bool beast = k->clan != BIRD && k->clan != MAN && k->clan != SCALED;
    if (p == EYE) return true;
    if (p == NOSE) return beast || k->clan == MAN;
    if (p == EAR) return beast || k->clan == MAN;
    if (p == PAW) return !hoofed(k) && k->clan != BIRD && k->clan != MAN && strcmp(k->kind, "raptor") != 0;
    if (p == HOOF) return hoofed(k);
    if (p == FOOT) return k->clan == BIRD || !strcmp(k->kind, "raptor");
    return p != NO_ORGAN && beast;
}
static Organ part_named(const char *kind, const char *part) {
    const Kin *k = kin_of(kind);
    for (Organ p = EYE; k && p <= HINDLEG; p++) if (!strcmp(NAMED[p], part) && has_part(k, p)) return p;
    return NO_ORGAN;
}
bool rough_set_in(const char *kind, const char *part) { return part_named(kind, part) != NO_ORGAN; }
bool rough_on_skin(const char *part) { return !strcmp(part, "eye") || !strcmp(part, "ear"); }
size_t rough_joints(const char *part, size_t *most_) { const bool leg = !strcmp(part, "foreleg") || !strcmp(part, "hindleg"); *most_ = leg ? 4 : 2; return leg ? 3 : 2; }
float rough_melts(const char *part) { return !strcmp(part, "muzzle") ? 0.16f : !strcmp(part, "nose") ? 0.10f : !strcmp(part, "foot") ? 0.03f : !strcmp(part, "foreleg") || !strcmp(part, "hindleg") ? 0.12f : 0.07f; }
float rough_wide(const char *kind, const char *part) { const Kin *k = kin_of(kind); return k && !strcmp(part, "eye") ? k->eyed : 1.f; }
void parts_named(Mem *m, const char *kind, RoughNames *out) { const Kin *k = kin_of(kind); for (Organ p = EYE; k && p <= HINDLEG; p++) if (has_part(k, p)) PUSH(m, *out, NAMED[p]); }

// ---- laid down in its own ways
typedef struct { Mem *m; RoughSteps *s; RoughSpots *out; V3 o, x, y, z; float u; const Kin *k; const RoughAsk *a; } Laying;
static V3 at_(const Laying *l, float x, float y, float z) { return add(l->o, mul(add(add(mul(l->x, x), mul(l->y, y)), mul(l->z, z)), l->u)); }
static V3 of_(const Laying *l, V3 p) { return at_(l, p.c[0], p.c[1], p.c[2]); }
/// The same with its places in others' ways: ahead, up, out.
static Laying from_(const Laying *l, V3 o, V3 x, V3 y, V3 z, float u) { Laying n = *l; n.o = o, n.x = x, n.y = y, n.z = z, n.u = u; return n; }
static void name_(const Laying *l, const char *name, float x, float y, float z) {
    // A paw at the end of a leg calls its wrist as the leg does.
    if (l->out) for (size_t i = 0; i < l->out->n; i++) if (!strcmp(AT(*l->out, i).name, name)) return;
    if (l->out) rough_spot(l->m, l->out, name, at_(l, x, y, z), false);
}
static RoughStep *last_(const Laying *l) { return knead_last(l->s); }
static void ball_(const Laying *l, V3 at, V3 r, float join, const char *mark, bool cut) {
    if (!l->s) return;
    knead_ball(l->m, l->s, of_(l, at), mul(r, l->u), join * l->u, false);
    RoughStep *s = last_(l);
    s->ways[0] = l->x, s->ways[1] = l->y, s->ways[2] = l->z, s->mark = mark, s->cut = cut;
}
/// Rows of x, y, z, half as wide across, half as thick along `up`.
static void limb_(const Laying *l, const float (*r)[5], size_t n, V3 up, float join, const char *mark, bool cut) {
    V3s at = {0}, by = {0};
    if (!l->s) return;
    for (size_t i = 0; i < n; i++) { PUSH(l->m, at, at_(l, r[i][0], r[i][1], r[i][2])); PUSH(l->m, by, v3(r[i][3] * l->u, r[i][4] * l->u, 0.f)); }
    knead_limb(l->m, l->s, at.p, by.p, n, add(add(mul(l->x, up.c[0]), mul(l->y, up.c[1])), mul(l->z, up.c[2])), join * l->u, false);
    last_(l)->mark = mark, last_(l)->cut = cut;
    float thin = 1e30f;
    for (size_t i = 0; i < n; i++) thin = leastf(thin, leastf(r[i][3], r[i][4]));
    last_(l)->fine = mostf(thin, 0.012f) * l->u;
}
/// The same on both sides of the plane between left and right.
static void limbs_(const Laying *l, const float (*r)[5], size_t n, V3 up, float join, const char *mark, bool cut) {
    Laying o = *l;
    o.z = mul(l->z, -1.f);
    limb_(l, r, n, up, join, mark, cut); limb_(&o, r, n, up, join, mark, cut);
}
static void balls_(const Laying *l, V3 at, V3 r, float join, const char *mark, bool cut) { ball_(l, at, r, join, mark, cut); at.c[2] = -at.c[2]; ball_(l, at, r, join, mark, cut); }
static void body_(const Laying *l, V3s at, Tris t, float join, const char *mark, bool cut) {
    if (!l->s) return;
    for (size_t i = 0; i < at.n; i++) AT(at, i) = of_(l, AT(at, i));
    knead_shut(l->m, &at, &t);
    knead_mesh(l->m, l->s, at, t, mark);
    last_(l)->join = join * l->u, last_(l)->cut = cut;
}
/// Rings of `round` points one after another, a tube open at both ends.
static Tris tube_(Mem *m, size_t rings, size_t round_) {
    Tris t = {0};
    for (size_t i = 0; i + 1 < rings; i++) for (size_t k = 0; k < round_; k++) {
        const uint32_t a = (uint32_t)(i * round_ + k), b = (uint32_t)(i * round_ + (k + 1) % round_), c = a + (uint32_t)round_, d = b + (uint32_t)round_;
        PUSH(m, t, ((Tri){{a, b, c}})); PUSH(m, t, ((Tri){{b, d, c}}));
    }
    return t;
}
static float easing(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
static float curved(float a, float b, float c, float d, float t) { return b + 0.5f * t * (c - a + t * (2.f * a - 5.f * b + 4.f * c - d + t * (3.f * (b - c) + d - a))); }
/// Rounds along x: where, how high its top and its underside are, half as wide, how square, and how high its widest is (0 the underside, 1 the top).
typedef struct { float v[6]; } Hoop;
/// `front`: how far its foremost end is rounded, 0.6 half a ball's, 0 flat.
static void loft_to(const Laying *l, const Hoop *h, size_t n, float front, float join, const char *mark, bool cut) {
    enum { ROUND = 72, EACH = 7, DOME = 9 };
    V3s at = {0};
    if (!l->s) return;
    // Round at both ends, or an edge would stand out of what it melts into.
    for (int row = -DOME; row < EACH * (int)(n - 1) + 1 + DOME; row++) {
        const int all = EACH * (int)(n - 1), on = row < 0 ? 0 : row > all ? all : row, past = row < 0 ? -row : row > all ? row - all : 0;
        const size_t i = on == all ? n - 2 : (size_t)(on / EACH);
        const float t = (float)(on - (int)i * EACH) / (float)EACH, turn = (float)past / (float)(DOME + 1) * 0.5f * PI32;
        float q[6];
        for (int k = 0; k < 6; k++) q[k] = curved(h[i ? i - 1 : 0].v[k], h[i].v[k], h[i + 1].v[k], h[i + 2 < n ? i + 2 : n - 1].v[k], t);
        const float mid = q[2] + (q[1] - q[2]) * q[5], pow_ = 2.f / mostf(q[4], 1.2f), in = cosf(turn), out = (row < 0 ? -0.6f : front) * sinf(turn) * leastf(q[3], 0.5f * (q[1] - q[2]));
        for (int k = 0; k < ROUND; k++) {
            const float a = TAU32 * (float)k / (float)ROUND, c = cosf(a), s = sinf(a);
            const float y = (s < 0.f ? -1.f : 1.f) * powf(fabsf(s), pow_), z = (c < 0.f ? -1.f : 1.f) * powf(fabsf(c), pow_);
            PUSH(l->m, at, v3(q[0] + out, mid + in * y * (y > 0.f ? q[1] - mid : mid - q[2]), in * z * mostf(q[3], 1e-4f)));
        }
    }
    body_(l, at, tube_(l->m, at.n / ROUND, ROUND), join, mark, cut);
}
static void loft_(const Laying *l, const Hoop *h, size_t n, float join, const char *mark, bool cut) { loft_to(l, h, n, 0.6f, join, mark, cut); }
/// Hides what is to be seen by itself alone: skin for it to lie in, a pebble.
static void pebble_(const Laying *l, V3 at, V3 r) { if (!l->s) return; ball_(l, at, r, 0.f, NULL, false); last_(l)->alone = true; }
static float set_(const Laying *l, const char *name, float usual) { return rough_set(l->a, name, usual); }
static const V3 X = {{1.f, 0.f, 0.f}}, Y = {{0.f, 1.f, 0.f}}, Z = {{0.f, 0.f, 1.f}};

// ---- an eye: its opening is 1 wide, x toward the inner corner
/// The opening's edge from the outer corner (0) to the inner one (1): the upper lid's highest place is nearer the nose, the lower one's lowest farther from it.
static float edge_of(const Eyed *e, float t, bool upper, float open) {
    const float s = 2.f * t - 1.f, lean = upper ? 0.16f : -0.16f, q = (s - lean * (1.f - s * s)), a = powf(mostf(1.f - q * q, 0.f), 0.78f), low = -e->low * a, up = e->up * a;
    return (upper ? low * 0.72f + (up - low * 0.72f) * open : low + (low * 0.72f - low) * (1.f - open)) - e->tilt * (t - 0.5f);
}
static void eye(const Laying *l) {
    enum { MANY = 28 };
    Eyed e = l->k->eye;
    const float open = set_(l, "open", 1.f), drill = set_(l, "drill", 0.f), age = set_(l, "age", 0.3f), deep = set_(l, "deep", 0.5f), t = e.lid, cz = -e.r * (1.f - e.out) - 0.16f * (deep - 0.5f);
    const bool round_ = l->k->clan == BIRD || l->k->clan == RAT, scaled = l->k->clan == SCALED;
    const V3 c = v3(0.f, 0.f, cz), white = v3(mostf(0.66f, e.r), e.r, e.r);
    pebble_(l, v3(0.f, 0.f, -0.75f), v3(1.45f, 1.15f, 0.78f));
    // The hollow it lies in: deepest by the nose, under the brow.
    if (e.hollow > 0.f && !round_) {
        ball_(l, v3(0.40f, 0.16f, 0.52f + 0.10f * (1.f - e.hollow)), v3(0.60f, 0.52f, 0.42f), 0.42f * (0.4f + 1.2f * deep) * e.hollow, NULL, true);
        ball_(l, v3(-0.10f, -0.62f, 0.50f + 0.10f * (1.f - e.hollow)), v3(0.80f, 0.34f, 0.42f), 0.36f * (0.4f + 1.2f * deep) * e.hollow, NULL, true);
    }
    // The skin over the ball, whole: the lids are what is left of it when the opening is cut.
    ball_(l, c, v3(white.c[0] + t * 1.2f, e.r + t, e.r + t), round_ ? 0.16f : 0.26f, NULL, false);
    // The fold of the brow, that hangs over the outer part.
    if (e.brow > 0.f) {
        const float b = e.brow, y = e.up + t + 0.21f, z = e.over - 0.45f * b, back = -0.16f;
        const float FOLD[5][5] = {{0.66f, y - 0.10f, back - 0.10f, b * 0.9f, b * 0.6f}, {0.30f, y + 0.02f, z, b * 1.3f, b * 0.95f}, {-0.10f, y + 0.02f + 0.3f * e.tilt, z + 0.04f, b * 1.4f, b}, {-0.46f, y - 0.10f + 0.5f * e.tilt, z - 0.04f, b * 1.3f, b * 0.9f}, {-0.84f, y - 0.36f + 0.8f * e.tilt, back - 0.22f, b * 0.8f, b * 0.5f}};
        limb_(l, FOLD, 5, Z, 0.42f, NULL, false);
    }
    float up_[7][5], low_[7][5];
    const float ew = white.c[0] + t * 1.2f, es = e.r + t;
    #define ON(x_, y_) (cz + es * sqrtf(mostf(1.f - sq((x_) / ew) - sq((y_) / es), 0.03f)))
    for (int i = 0; i < 7; i++) {
        const float a = (float)i / 6.f, x = (a - 0.5f) * 1.0f, y = edge_of(&e, a, true, open) + (0.115f + 0.05f * (1.f - open)) * (0.55f + 0.45f * sinf(PI32 * a)), v = edge_of(&e, a, false, open) - 0.10f * (0.6f + 0.4f * sinf(PI32 * a));
        const float w = 0.010f + 0.020f * sinf(PI32 * a);
        copy(up_[i], ((const float[5]){x, y, ON(x, y) + 0.012f, w, w}), sizeof up_[i]);
        copy(low_[i], ((const float[5]){x, v, ON(x, v) + 0.016f, w * 0.7f, w * 0.7f}), sizeof low_[i]);
    }
    // The creases where the lids fold: the upper one's sharp, the lower one's soft.
    limb_(l, up_, 7, Z, 0.055f, NULL, true);
    if (!round_) limb_(l, low_, 7, Z, 0.050f, NULL, true);
    if (!round_ && !scaled && age > 0.35f) {
        // Slack skin under it, that keeps to the ball.
        float bag[5][5];
        for (int i = 0; i < 5; i++) { const float a = (float)i / 4.f, x = 0.40f - 0.70f * a, y = -e.low - 0.17f - 0.07f * sinf(PI32 * a); copy(bag[i], ((const float[5]){x, y, ON(x, y) + 0.030f, 0.012f + 0.010f * sinf(PI32 * a), 0.02f}), sizeof bag[i]); }
        limb_(l, bag, 5, Z, 0.05f + 0.08f * age, NULL, true);
    }
    // The opening, cut the way the ball lies: its walls are the lids' thickness.
    if (open > 0.06f) {
        V3s rim = {0};
        const V3 eye_ = v3(0.f, 0.f, cz - 0.9f);
        for (int r = 0; r < 2; r++) for (int i = 0; i < 2 * MANY; i++) {
            const bool upper = i < MANY;
            const float a = upper ? (float)i / (float)MANY : 1.f - (float)(i - MANY) / (float)MANY, x = a - 0.5f + (round_ ? 0.f : 0.05f * powf(a, 14.f)), y = edge_of(&e, a, upper, open);
            const V3 on = v3(x, y, cz + e.r * sqrtf(mostf(1.f - sq(x / white.c[0]) - sq(y / e.r), 0.f)));
            PUSH(l->m, rim, r ? add(eye_, mul(sub(on, eye_), 1.35f)) : add(eye_, mul(sub(on, eye_), 0.93f)));
        }
        if (l->s) body_(l, rim, tube_(l->m, 2, 2 * MANY), 0.030f, NULL, true);
        // The ball with its cornea; a statue's is one round.
        ball_(l, c, white, 0.006f, "eye", false);
        const float look = 0.02f;
        ball_(l, v3(look, 0.f, cz + e.r * 0.36f), all3(e.r * 0.69f), 0.05f, "eye", false);
        if (!round_) ball_(l, v3(0.455f, -0.46f * e.tilt - 0.005f, cz + e.r * 0.42f), v3(0.055f, 0.042f, 0.060f), 0.03f, NULL, false);
        if (drill > 0.f) {
            // As sculptors do it: a ring cut round the iris, the pupil drilled, a crumb left in it at the top that catches the light.
            enum { ROUND = 13 };
            float ring[ROUND][5];
            const float r = e.r * 0.50f, front = cz + e.r * 1.05f, w = 0.012f + 0.010f * drill;
            for (int i = 0; i < ROUND; i++) { const float a = TAU32 * (float)i / (float)(ROUND - 1); copy(ring[i], ((const float[5]){look + r * cosf(a), r * sinf(a), front - 0.115f * e.r - 0.01f, w, w}), sizeof ring[i]); }
            limb_(l, ring, ROUND, Z, 0.012f, "eye", true);
            ball_(l, v3(look, -0.01f, front), v3(r * 0.52f, r * 0.52f, 0.05f + 0.13f * drill), 0.012f, "eye", true);
            ball_(l, v3(look + 0.02f, r * 0.42f, front - 0.05f), all3(0.035f), 0.02f, "eye", false);
        }
    } else {
        // Shut: one line where the lids meet, with the lashes' edge over it.
        float shut[7][5];
        for (int i = 0; i < 7; i++) { const float a = (float)i / 6.f, x = (a - 0.5f) * 1.04f, y = edge_of(&e, a, false, 0.f); copy(shut[i], ((const float[5]){x, y, ON(x, y) + 0.004f, 0.017f, 0.017f}), sizeof shut[i]); }
        limb_(l, shut, 7, Z, 0.022f, NULL, true);
    }
    #undef ON
    name_(l, "eye", 0.f, 0.f, cz + e.r * 1.05f); name_(l, "inner", 0.5f, -0.5f * e.tilt, 0.02f); name_(l, "outer", -0.5f, 0.5f * e.tilt, 0.02f); name_(l, "brow", -0.05f, e.up + t + 0.22f, e.over + e.brow);
}

// ---- noses. x ahead, y up; the pad's foremost place at (0, 0), and it is 1 wide
static void pad(const Laying *l, float broad) {
    const float w = 0.5f * broad;
    switch (l->k->clan) {
        case CAT: {
            // A small triangle, wide above, that runs down into the split of the lip.
            const Hoop H[6] = {{{-0.62f, 0.16f, -0.34f, w * 0.62f, 2.f, 0.62f}}, {{-0.34f, 0.24f, -0.42f, w * 0.94f, 2.2f, 0.72f}}, {{-0.16f, 0.26f, -0.46f, w, 2.2f, 0.76f}}, {{-0.05f, 0.21f, -0.42f, w * 0.92f, 2.1f, 0.76f}}, {{-0.005f, 0.12f, -0.30f, w * 0.70f, 2.f, 0.74f}}, {{0.02f, 0.02f, -0.12f, w * 0.34f, 2.f, 0.6f}}};
            loft_(l, H, 6, 0.07f, "nose", false);
            const float HOLE[4][5] = {{0.06f, -0.13f, w * 0.40f, 0.060f, 0.075f}, {-0.05f, -0.10f, w * 0.62f, 0.070f, 0.080f}, {-0.16f, -0.04f, w * 0.90f, 0.050f, 0.050f}, {-0.30f, 0.04f, w * 1.08f, 0.018f, 0.020f}};
            limbs_(l, HOLE, 4, Y, 0.035f, "nose", true);
            const float SPLIT[3][5] = {{0.05f, -0.16f, 0.f, 0.022f, 0.022f}, {-0.02f, -0.42f, 0.f, 0.030f, 0.030f}, {-0.16f, -0.72f, 0.f, 0.030f, 0.030f}};
            limb_(l, SPLIT, 3, X, 0.05f, NULL, true);
            break;
        }
        case PIG: {
            const Hoop H[5] = {{{-0.60f, 0.36f, -0.42f, w * 0.80f, 2.2f, 0.5f}}, {{-0.22f, 0.40f, -0.44f, w * 0.90f, 2.2f, 0.5f}}, {{-0.10f, 0.47f, -0.48f, w * 1.03f, 2.2f, 0.5f}}, {{-0.03f, 0.46f, -0.47f, w * 1.01f, 2.2f, 0.5f}}, {{0.01f, 0.36f, -0.39f, w * 0.86f, 2.2f, 0.5f}}};
            loft_to(l, H, 5, 0.10f, 0.06f, "nose", false);
            balls_(l, v3(0.05f, 0.02f, w * 0.42f), v3(0.24f, 0.135f, 0.085f), 0.05f, "nose", true);
            const float WRINKLE[3][5] = {{-0.17f, 0.36f, w * 0.7f, 0.02f, 0.02f}, {-0.17f, 0.46f, 0.f, 0.02f, 0.02f}, {-0.17f, 0.36f, -w * 0.7f, 0.02f, 0.02f}};
            limb_(l, WRINKLE, 3, X, 0.06f, NULL, true);
            break;
        }
        default: {
            // A dog's: flat above, its front falls to the lip, each nostril a comma whose tail runs out round the side.
            const Hoop H[7] = {{{-0.80f, 0.02f, -0.46f, w * 0.72f, 2.4f, 0.5f}}, {{-0.50f, 0.10f, -0.50f, w * 0.90f, 2.4f, 0.55f}}, {{-0.30f, 0.15f, -0.52f, w * 0.99f, 2.5f, 0.58f}}, {{-0.13f, 0.15f, -0.53f, w, 2.4f, 0.60f}}, {{-0.04f, 0.10f, -0.50f, w * 0.90f, 2.3f, 0.60f}}, {{0.01f, 0.00f, -0.40f, w * 0.68f, 2.1f, 0.60f}}, {{0.03f, -0.10f, -0.28f, w * 0.34f, 2.f, 0.5f}}};
            loft_(l, H, 7, 0.10f, "nose", false);
            // The wing over each hole stands out a little.
            balls_(l, v3(-0.16f, -0.05f, w * 0.72f), v3(0.20f, 0.14f, 0.14f), 0.12f, "nose", false);
            const float HOLE[5][5] = {{0.10f, -0.17f, w * 0.40f, 0.095f, 0.105f}, {0.00f, -0.17f, w * 0.48f, 0.090f, 0.100f}, {-0.02f, -0.23f, w * 0.82f, 0.034f, 0.038f}, {-0.17f, -0.26f, w * 1.08f, 0.030f, 0.028f}, {-0.40f, -0.20f, w * 1.14f, 0.014f, 0.014f}};
            limbs_(l, HOLE, 5, Y, 0.030f, "nose", true);
            const float SPLIT[3][5] = {{0.08f, -0.14f, 0.f, 0.020f, 0.020f}, {0.02f, -0.42f, 0.f, 0.026f, 0.026f}, {-0.10f, -0.74f, 0.f, 0.028f, 0.028f}};
            limb_(l, SPLIT, 3, X, 0.045f, NULL, true);
        }
    }
    name_(l, "nose", 0.02f, -0.05f, 0.f); name_(l, "nostril_l", -0.03f, -0.16f, w * 0.5f); name_(l, "nostril_r", -0.03f, -0.16f, -w * 0.5f);
}
/// A person's: from the bridge between the eyes (0, 0) to its tip (1, 0), which lies ahead and below.
static void nose_of_man(const Laying *l) {
    // Its own ways lean: `d` is ahead of the face, `f` down it, in a frame that the bridge line lies aslant in.
    const float broad = set_(l, "broad", 1.f), c = 0.90f, s = 0.436f;                    // the bridge stands 26 degrees out of the face
    const Laying f = from_(l, l->o, add(mul(l->x, s), mul(l->y, c)), sub(mul(l->y, s), mul(l->x, c)), l->z, l->u);      // x out of the face, y up it
    pebble_(&f, v3(-0.62f, -0.55f, 0.f), v3(0.62f, 1.05f, 0.85f));
    // One wedge: a narrow back, its sides sloping out into the cheeks; and it runs out over the brow and into the lip.
    const Laying down = from_(&f, f.o, mul(f.y, -1.f), f.x, f.z, f.u);
    const Hoop H[7] = {{{-0.30f, -0.08f, -0.45f, 0.30f, 1.8f, 0.1f}}, {{0.00f, 0.015f, -0.45f, 0.22f, 1.6f, 0.1f}}, {{0.22f, 0.105f, -0.45f, 0.225f, 1.55f, 0.1f}}, {{0.50f, 0.235f, -0.45f, 0.29f * broad, 1.55f, 0.1f}}, {{0.74f, 0.350f, -0.45f, 0.40f * broad, 1.65f, 0.1f}}, {{0.90f, 0.390f, -0.45f, 0.41f * broad, 1.7f, 0.1f}}, {{1.00f, 0.320f, -0.45f, 0.34f * broad, 1.8f, 0.1f}}};
    loft_(&down, H, 7, 0.10f, NULL, false);
    ball_(&f, v3(0.300f, -0.880f, 0.f), v3(0.150f, 0.140f, 0.160f * broad), 0.16f, NULL, false);
    // The wings, with the furrow over and behind them.
    balls_(&f, v3(0.080f, -0.900f, 0.260f * broad), v3(0.200f, 0.125f, 0.090f), 0.110f, NULL, false);
    const float FURROW[4][5] = {{0.25f, -0.79f, 0.215f * broad, 0.010f, 0.010f}, {0.11f, -0.745f, 0.325f * broad, 0.016f, 0.016f}, {-0.05f, -0.80f, 0.385f * broad, 0.020f, 0.020f}, {-0.10f, -0.96f, 0.370f * broad, 0.016f, 0.016f}};
    limbs_(&f, FURROW, 4, X, 0.08f, NULL, true);
    const float COLUMN[3][5] = {{0.31f, -0.965f, 0.f, 0.055f, 0.060f}, {0.12f, -1.010f, 0.f, 0.048f, 0.060f}, {-0.08f, -1.045f, 0.f, 0.070f, 0.075f}};
    limb_(&f, COLUMN, 3, Y, 0.06f, NULL, false);
    const float HOLE[3][5] = {{0.225f, -1.055f, 0.105f * broad, 0.030f, 0.045f}, {0.12f, -1.050f, 0.150f * broad, 0.048f, 0.070f}, {0.02f, -1.045f, 0.180f * broad, 0.030f, 0.045f}};
    limbs_(&f, HOLE, 3, Y, 0.030f, NULL, true);
    name_(l, "bridge", 0.f, 0.f, 0.f);
    name_(&f, "nose", 0.47f, -0.88f, 0.f); name_(&f, "nostril_l", 0.10f, -1.00f, 0.14f * broad); name_(&f, "nostril_r", 0.10f, -1.00f, -0.14f * broad);
}

// ---- muzzles. x from where the bridge leaves the brow (0, 0) to the nose's foremost place (1, 0), y up, both on the skin
/// The lips' line from the corner to the front, and by how much the upper lip hangs over it.
typedef struct { Hoop up[6], low[6]; float lip[5][2], wide[5], nose, nose_y, chin, drop; } Muzzle;      // lip: x and y, wide: how far out there; nose: how wide its pad is, nose_y: how far under the bridge line it begins
static const Muzzle MUZZLES[] = {
    [DOG] = {{{{-0.34f, -0.06f, -0.62f, 0.40f, 2.2f, 0.45f}}, {{0.02f, -0.015f, -0.60f, 0.330f, 2.5f, 0.42f}}, {{0.32f, -0.025f, -0.57f, 0.270f, 2.7f, 0.42f}}, {{0.62f, -0.025f, -0.52f, 0.235f, 2.7f, 0.42f}}, {{0.84f, -0.02f, -0.455f, 0.205f, 2.5f, 0.45f}}, {{0.945f, -0.08f, -0.39f, 0.145f, 2.2f, 0.5f}}},
             {{{-0.40f, -0.50f, -0.86f, 0.32f, 2.2f, 0.5f}}, {{0.00f, -0.50f, -0.83f, 0.255f, 2.2f, 0.5f}}, {{0.35f, -0.48f, -0.765f, 0.195f, 2.2f, 0.5f}}, {{0.62f, -0.45f, -0.685f, 0.160f, 2.2f, 0.55f}}, {{0.79f, -0.42f, -0.615f, 0.135f, 2.2f, 0.55f}}, {{0.865f, -0.42f, -0.545f, 0.085f, 2.f, 0.55f}}},
             {{0.08f, -0.600f}, {0.30f, -0.605f}, {0.55f, -0.560f}, {0.77f, -0.490f}, {0.93f, -0.400f}}, {0.300f, 0.262f, 0.232f, 0.190f, 0.085f}, 0.300f, 0.02f, 0.10f, 1.f},
    [CAT] = {{{{-0.50f, -0.10f, -0.85f, 0.72f, 2.2f, 0.45f}}, {{0.00f, 0.000f, -0.84f, 0.600f, 2.0f, 0.36f}}, {{0.35f, 0.000f, -0.83f, 0.470f, 2.0f, 0.34f}}, {{0.64f, -0.010f, -0.80f, 0.380f, 2.1f, 0.34f}}, {{0.84f, -0.035f, -0.74f, 0.290f, 2.3f, 0.42f}}, {{0.955f, -0.12f, -0.62f, 0.190f, 2.1f, 0.5f}}},
             {{{-0.50f, -0.70f, -1.22f, 0.58f, 2.2f, 0.5f}}, {{0.00f, -0.70f, -1.18f, 0.420f, 2.2f, 0.5f}}, {{0.38f, -0.70f, -1.12f, 0.310f, 2.2f, 0.5f}}, {{0.64f, -0.68f, -1.08f, 0.250f, 2.2f, 0.5f}}, {{0.80f, -0.68f, -1.02f, 0.200f, 2.2f, 0.5f}}, {{0.885f, -0.72f, -0.92f, 0.115f, 2.f, 0.5f}}},
             {{0.12f, -0.900f}, {0.38f, -0.885f}, {0.62f, -0.850f}, {0.83f, -0.780f}, {0.97f, -0.660f}}, {0.430f, 0.385f, 0.345f, 0.245f, 0.070f}, 0.330f, 0.03f, 0.17f, 0.5f},
    [HORSE] = {{{{-0.25f, -0.03f, -0.52f, 0.250f, 2.2f, 0.55f}}, {{0.05f, 0.000f, -0.46f, 0.215f, 2.3f, 0.58f}}, {{0.38f, -0.005f, -0.355f, 0.160f, 2.3f, 0.58f}}, {{0.66f, 0.000f, -0.285f, 0.130f, 2.3f, 0.55f}}, {{0.86f, 0.000f, -0.285f, 0.142f, 2.2f, 0.50f}}, {{0.985f, -0.07f, -0.240f, 0.110f, 2.1f, 0.5f}}},
             {{{-0.25f, -0.40f, -0.78f, 0.170f, 2.2f, 0.5f}}, {{0.05f, -0.36f, -0.655f, 0.130f, 2.2f, 0.5f}}, {{0.38f, -0.29f, -0.485f, 0.100f, 2.2f, 0.5f}}, {{0.66f, -0.25f, -0.385f, 0.088f, 2.2f, 0.5f}}, {{0.84f, -0.25f, -0.385f, 0.095f, 2.2f, 0.5f}}, {{0.945f, -0.26f, -0.340f, 0.070f, 2.f, 0.5f}}},
             {{0.62f, -0.282f}, {0.72f, -0.290f}, {0.83f, -0.292f}, {0.93f, -0.280f}, {0.995f, -0.250f}}, {0.112f, 0.122f, 0.124f, 0.105f, 0.045f}, 0.f, 0.f, 0.085f, 0.25f},
    [COW] = {{{{-0.25f, -0.02f, -0.60f, 0.300f, 2.3f, 0.55f}}, {{0.05f, 0.000f, -0.54f, 0.255f, 2.4f, 0.58f}}, {{0.38f, 0.000f, -0.435f, 0.200f, 2.4f, 0.58f}}, {{0.68f, 0.000f, -0.370f, 0.180f, 2.4f, 0.52f}}, {{0.86f, 0.000f, -0.360f, 0.200f, 2.4f, 0.48f}}, {{0.985f, -0.07f, -0.290f, 0.155f, 2.2f, 0.5f}}},
             {{{-0.25f, -0.46f, -0.80f, 0.200f, 2.2f, 0.5f}}, {{0.05f, -0.42f, -0.70f, 0.160f, 2.2f, 0.5f}}, {{0.38f, -0.35f, -0.550f, 0.130f, 2.2f, 0.5f}}, {{0.68f, -0.31f, -0.465f, 0.120f, 2.2f, 0.5f}}, {{0.84f, -0.31f, -0.450f, 0.125f, 2.2f, 0.5f}}, {{0.935f, -0.32f, -0.405f, 0.090f, 2.f, 0.5f}}},
             {{0.50f, -0.392f}, {0.64f, -0.378f}, {0.79f, -0.372f}, {0.91f, -0.350f}, {0.985f, -0.305f}}, {0.182f, 0.176f, 0.184f, 0.155f, 0.070f}, 0.f, 0.f, 0.075f, 0.25f},
    [PIG] = {{{{-0.25f, -0.02f, -0.52f, 0.300f, 2.2f, 0.45f}}, {{0.05f, 0.000f, -0.45f, 0.235f, 2.2f, 0.48f}}, {{0.38f, 0.000f, -0.345f, 0.175f, 2.2f, 0.50f}}, {{0.68f, 0.000f, -0.275f, 0.140f, 2.2f, 0.50f}}, {{0.86f, 0.010f, -0.255f, 0.130f, 2.2f, 0.50f}}, {{0.955f, -0.01f, -0.225f, 0.115f, 2.2f, 0.5f}}},
             {{{-0.25f, -0.40f, -0.76f, 0.260f, 2.2f, 0.5f}}, {{0.05f, -0.36f, -0.66f, 0.200f, 2.2f, 0.5f}}, {{0.38f, -0.29f, -0.505f, 0.140f, 2.2f, 0.5f}}, {{0.62f, -0.24f, -0.400f, 0.105f, 2.2f, 0.5f}}, {{0.74f, -0.23f, -0.355f, 0.090f, 2.2f, 0.5f}}, {{0.82f, -0.24f, -0.310f, 0.060f, 2.f, 0.5f}}},
             {{0.05f, -0.480f}, {0.28f, -0.400f}, {0.52f, -0.325f}, {0.74f, -0.278f}, {0.90f, -0.250f}}, {0.225f, 0.185f, 0.150f, 0.122f, 0.070f}, 0.290f, 0.02f, 0.06f, 0.2f},
};
static const Muzzle *muzzle_of(const Kin *k) { return &MUZZLES[k->clan == RAT || k->clan == BEAR ? DOG : k->clan]; }
static float lip_at(const Muzzle *z, float x, int what) {
    size_t i = 0;
    while (i < 3 && x > z->lip[i + 1][0]) i++;
    const float t = withinf((x - z->lip[i][0]) / (z->lip[i + 1][0] - z->lip[i][0]), 0.f, 1.f);
    return what ? z->wide[i] + (z->wide[i + 1] - z->wide[i]) * t : z->lip[i][1] + (z->lip[i + 1][1] - z->lip[i][1]) * t;
}
static float usual_lips(const Kin *k) { return !strcmp(k->kind, "hound") ? 0.6f : k->clan == DOG ? 0.25f : k->clan == CAT ? 0.4f : 0.3f; }
static void muzzle(const Laying *l) {
    Muzzle its = *muzzle_of(l->k);
    const Muzzle *z = &its;
    const Clan c = l->k->clan;
    const float broad = set_(l, "broad", 1.f) * (!strcmp(l->k->kind, "cat") ? 1.30f : 1.f), lips = set_(l, "lips", usual_lips(l->k)), loose = c == DOG ? withinf((lips - 0.25f) / 0.75f, 0.f, 1.f) : 0.f;
    if (loose > 0.f) {
        // Loose lips hang down in front too: the muzzle ends square, as deep there as behind.
        static const float LIP[5] = {0.f, 0.01f, 0.05f, 0.115f, 0.150f}, WIDE_[5] = {0.f, 0.f, 0.015f, 0.045f, 0.050f}, DEEP[6] = {0.f, 0.f, 0.02f, 0.08f, 0.135f, 0.130f}, OVER[6] = {0.f, 0.f, 0.01f, 0.020f, 0.030f, 0.030f}, UNDER[6] = {0.f, 0.f, 0.02f, 0.05f, 0.085f, 0.100f};
        for (int i = 0; i < 5; i++) its.lip[i][1] -= LIP[i] * loose, its.wide[i] += WIDE_[i] * loose;
        its.up[5].v[0] -= 0.065f * loose, its.up[4].v[0] -= 0.030f * loose;      // under the nose, which stands out over it
        for (int i = 0; i < 6; i++) its.up[i].v[2] -= DEEP[i] * loose, its.up[i].v[3] += OVER[i] * loose, its.low[i].v[1] -= UNDER[i] * loose, its.low[i].v[2] -= UNDER[i] * loose;
    }
    const float tall = set_(l, "tall", 1.f), age = set_(l, "age", 0.3f), drop = z->drop * lips;
    const bool fine = c == HORSE || c == COW;
    Hoop up[6], low[6];
    for (int i = 0; i < 6; i++) { up[i] = z->up[i], low[i] = z->low[i]; up[i].v[3] *= broad, low[i].v[3] *= broad; for (int k = 1; k < 3; k++) up[i].v[k] *= tall, low[i].v[k] *= tall; }
    // Its hind end lies inside what it is set into, whatever that is.
    low[0].v[1] -= 0.06f, low[0].v[2] += 0.10f, low[0].v[3] *= 0.70f, up[0].v[1] -= 0.05f, up[0].v[3] *= 0.80f;
    pebble_(l, v3(-0.62f, -0.40f * tall, 0.f), v3(0.62f, 0.62f * tall, 0.52f * broad));
    loft_(l, low, 6, 0.10f, NULL, false);
    ball_(l, v3(low[4].v[0] - 0.01f, 0.5f * (low[4].v[1] + low[4].v[2]) - 0.02f, 0.f), v3(z->chin, z->chin * 0.85f, z->chin * 1.15f * broad), 0.06f, NULL, false);
    // The upper one lies on it, and does not run into it: the mouth's line is where they meet.
    loft_(l, up, 6, 0.022f, NULL, false);
    // Lips: a roll along the edge, that hangs the lower the looser it is, most behind the middle, and folds up at the corner.
    // A dog's meet in the middle, under the nose.
    float roll[8][5], under[7];
    const size_t rows = c == DOG || c == BEAR || c == RAT ? 8 : 7;
    const float front = z->lip[4][0] + 0.030f - 0.045f * loose;
    for (int i = 0; i < 7; i++) {
        const float t = (float)i / 6.f, x = z->lip[0][0] + (z->lip[4][0] - z->lip[0][0]) * t, full = c == CAT ? 0.55f + 0.9f * sinf(PI32 * withinf(t * 1.05f - 0.03f, 0.f, 1.f)) : 0.55f + 0.7f * sinf(PI32 * powf(t, 0.8f));
        const float thick = (fine ? 0.036f : c == CAT ? 0.085f : 0.052f + 0.022f * lips) * full, hang = drop * 0.20f * sinf(PI32 * powf(withinf(t, 0.f, 1.f), 0.75f));
        copy(roll[i], ((const float[5]){x, (lip_at(z, x, 0) + thick * 0.55f) * tall - hang * 0.5f, mostf(lip_at(z, x, 1) * broad - thick * 0.62f, 0.01f), thick, thick * (1.25f + (fine ? 0.f : 0.9f * lips)) + hang * 0.5f}), sizeof roll[i]);
        // Tight, the line is on the edge between them; hanging, it is under the upper one.
        under[i] = lerp(v3(lip_at(z, x, 0) * tall - drop * 0.14f * sinf(PI32 * powf(withinf(t, 0.f, 1.f), 0.75f)) - 0.018f, 0.f, 0.f), v3(roll[i][1] - roll[i][4] - 0.004f - 0.100f * loose, 0.f, 0.f), rows == 8 ? withinf(lips * 1.6f - 0.3f, 0.f, 1.f) : 0.f).c[0];
    }
    copy(roll[7], ((const float[5]){front, roll[6][1], 0.f, roll[6][3], roll[6][4]}), sizeof roll[7]);
    limbs_(l, roll, rows, Y, fine ? 0.05f : 0.075f, NULL, false);
    if (c == CAT) {
        // The pads the whiskers grow on: two cushions, that meet under the nose.
        balls_(l, v3(0.735f, -0.52f * tall, 0.205f * broad), v3(0.270f, 0.270f * tall, 0.225f * broad), 0.055f, NULL, false);
    } else if (!fine && c != PIG) {
        balls_(l, v3(0.70f, -0.32f * tall, 0.150f * broad), v3(0.215f, 0.150f * tall, 0.100f * broad), 0.09f, NULL, false);
        // The hollow under the eye, before the cheek; the bridge stands between two of them.
        const float SIDE[3][5] = {{0.10f, -0.17f * tall, 0.395f * broad, 0.045f, 0.05f}, {0.32f, -0.20f * tall, 0.325f * broad, 0.050f, 0.05f}, {0.54f, -0.20f * tall, 0.285f * broad, 0.030f, 0.03f}};
        limbs_(l, SIDE, 3, Z, 0.10f, NULL, true);
    }
    // The mouth's line, cut in where lip lies on lip.
    float mouth[8][5];
    for (int i = 0; i < 7; i++) {
        const float t = (float)i / 6.f, x = z->lip[0][0] - 0.05f + (z->lip[4][0] - z->lip[0][0] + 0.045f) * t, w = 0.012f + 0.004f * lips;
        copy(mouth[i], ((const float[5]){x, under[i] - (t < 0.1f ? 0.02f : 0.f), mostf(lip_at(z, x, 1) * broad + 0.004f, 0.f), w, w}), sizeof mouth[i]);
    }
    copy(mouth[7], ((const float[5]){front + 0.045f, mouth[6][1], 0.f, mouth[6][3], mouth[6][4]}), sizeof mouth[7]);
    limbs_(l, mouth, rows, Y, 0.028f, NULL, true);
    if (!fine) {
        // The corner's fold, and with loose lips a second one behind it.
        const float x = z->lip[0][0], y = z->lip[0][1] * tall, w = z->wide[0] * broad;
        const float FOLD[3][5] = {{x + 0.02f, y + 0.12f, w + 0.045f, 0.012f, 0.012f}, {x - 0.055f, y + 0.02f, w + 0.035f, 0.018f, 0.018f}, {x - 0.02f, y - 0.10f, w + 0.005f, 0.014f, 0.014f}};
        if (lips > 0.15f && c == DOG) limbs_(l, FOLD, 3, Z, 0.05f + 0.03f * age, NULL, true);
        // Rows of pits, a whisker's root in each.
        for (int r = 0; r < 3; r++) for (int i = 0; i < 4 && c != PIG; i++) {
            const float px = (c == CAT ? 0.86f : 0.84f) - 0.075f * (float)i - 0.02f * (float)r, py = ((c == CAT ? -0.42f : -0.27f) - 0.075f * (float)r - 0.02f * (float)i) * tall;
            const float out = c == CAT ? 0.185f * broad + 0.200f * broad * sqrtf(mostf(1.f - sq((px - 0.735f) / 0.25f) - sq((py / tall + 0.52f) / 0.265f), 0.f)) : 0.150f * broad + 0.100f * broad * sqrtf(mostf(1.f - sq((px - 0.70f) / 0.215f) - sq((py / tall + 0.32f) / 0.150f), 0.f));
            balls_(l, v3(px, py, out + 0.004f), all3(0.0105f), 0.012f, NULL, true);
        }
    }
    if (z->nose > 0.f) {
        const float w = z->nose * (0.5f + 0.5f * broad) * set_(l, "nose", 1.f);
        const Laying p = from_(l, at_(l, 1.f, -z->nose_y * tall - (c == PIG ? 0.10f : c == CAT ? 0.24f * w : 0.12f * w), 0.f), l->x, l->y, l->z, l->u * w);
        pad(&p, 1.f);
    } else {
        // Soft nostrils: a comma, wide ahead, its tail over the back, with a rim that stands out round it.
        const float w = (c == HORSE ? 1.f : 0.82f), nx = c == HORSE ? 0.875f : 0.905f, ny = -0.105f * tall, nz = (c == HORSE ? 0.098f : 0.142f) * broad;
        const float RIM[6][5] = {{nx - 0.115f * w, ny + 0.030f, nz + 0.020f, 0.012f, 0.012f}, {nx - 0.040f * w, ny + 0.075f * w, nz + 0.012f, 0.026f, 0.024f}, {nx + 0.055f * w, ny + 0.055f * w, nz - 0.012f, 0.028f, 0.026f}, {nx + 0.090f * w, ny - 0.015f * w, nz - 0.026f, 0.026f, 0.024f}, {nx + 0.050f * w, ny - 0.075f * w, nz + 0.000f, 0.024f, 0.022f}, {nx - 0.030f * w, ny - 0.070f * w, nz + 0.020f, 0.012f, 0.012f}};
        limbs_(l, RIM, 6, Z, 0.045f, NULL, false);
        const float HOLE[4][5] = {{nx + 0.045f * w, ny - 0.020f * w, nz + 0.000f, 0.038f * w, 0.050f}, {nx + 0.010f * w, ny + 0.005f, nz + 0.022f, 0.042f * w, 0.055f}, {nx - 0.040f * w, ny + 0.022f, nz + 0.032f, 0.020f, 0.026f}, {nx - 0.095f * w, ny + 0.012f, nz + 0.034f, 0.008f, 0.010f}};
        limbs_(l, HOLE, 4, Z, 0.020f, NULL, true);
        if (c == HORSE) {
            // The ridge of bone down the cheek and the hollow over it.
            const float CREST[3][5] = {{-0.12f, -0.25f, 0.205f * broad, 0.045f, 0.040f}, {0.10f, -0.215f, 0.180f * broad, 0.040f, 0.036f}, {0.36f, -0.170f, 0.138f * broad, 0.022f, 0.020f}}, OVER[3][5] = {{0.18f, -0.12f, 0.215f * broad, 0.030f, 0.030f}, {0.42f, -0.115f, 0.180f * broad, 0.034f, 0.034f}, {0.68f, -0.115f, 0.160f * broad, 0.026f, 0.026f}};
            limbs_(l, CREST, 3, Z, 0.07f, NULL, false); limbs_(l, OVER, 3, Z, 0.075f, NULL, true);
        } else {
            // The bare wet nose between them, and its groove down to the lip.
            const float SPLIT[3][5] = {{1.00f, -0.05f, 0.f, 0.007f, 0.007f}, {1.01f, -0.15f, 0.f, 0.008f, 0.008f}, {0.99f, -0.27f, 0.f, 0.009f, 0.009f}};
            limb_(l, SPLIT, 3, X, 0.03f, NULL, true);
        }
        name_(l, "nose", 0.985f, -0.12f * tall, 0.f); name_(l, "nostril_l", nx, ny, nz + 0.01f); name_(l, "nostril_r", nx, ny, -nz - 0.01f);
    }
    name_(l, "stop", 0.f, -0.01f, 0.f); name_(l, "muzzle", 0.5f, up[2].v[1], 0.f); name_(l, "lip_l", z->lip[0][0], z->lip[0][1] * tall, z->wide[0] * broad); name_(l, "lip_r", z->lip[0][0], z->lip[0][1] * tall, -z->wide[0] * broad);
    name_(l, "chin", low[4].v[0], low[4].v[2], 0.f); name_(l, "jaw", low[1].v[0], low[1].v[2], 0.f);
}

// ---- ears: x from its root to its tip, 1 long, y ahead, z out
/// A sheet given by places, rows from the root on, made `thick` thick, thinner at its rim: shut all round.
static void leaf_(const Laying *l, V3 (*place)(const void *of, float u, float v), const void *of, float thick, float join) {
    enum { ROWS = 40, WIDE = 32 };
    V3s at = {0};
    Tris t = {0};
    if (!l->s) return;
    // Both faces, each its own points; the rims are sewn together after.
    for (int side = 0; side < 2; side++) for (int i = 0; i <= ROWS; i++) for (int k = 0; k <= WIDE; k++) {
        const float u = (float)i / (float)ROWS, v = 2.f * (float)k / (float)WIDE - 1.f, e = 0.01f;
        const V3 p = place(of, u, v), n = unit(cross(sub(place(of, leastf(u + e, 1.f), v), place(of, mostf(u - e, 0.f), v)), sub(place(of, u, leastf(v + e, 1.f)), place(of, u, mostf(v - e, -1.f)))));
        const float rim = leastf((1.f - fabsf(v)) / 0.22f, (1.f - u) / 0.10f), h = 0.5f * thick * (0.42f + 0.58f * easing(rim)) * (1.f + 0.7f * (1.f - easing(u / 0.35f)));
        PUSH(l->m, at, add(p, mul(n, side ? -h : h)));
    }
    const uint32_t row = WIDE + 1, half = (ROWS + 1) * row;
    for (uint32_t i = 0; i < ROWS; i++) for (uint32_t k = 0; k < WIDE; k++) {
        const uint32_t a = i * row + k, b = a + 1, c = a + row, d = c + 1;
        PUSH(l->m, t, ((Tri){{a, c, b}})); PUSH(l->m, t, ((Tri){{b, c, d}}));
        PUSH(l->m, t, ((Tri){{half + a, half + b, half + c}})); PUSH(l->m, t, ((Tri){{half + b, half + d, half + c}}));
    }
    Ids rim = {0};
    for (uint32_t k = 0; k < WIDE; k++) PUSH(l->m, rim, k);
    for (uint32_t i = 0; i < ROWS; i++) PUSH(l->m, rim, i * row + WIDE);
    for (uint32_t k = WIDE; k > 0; k--) PUSH(l->m, rim, ROWS * row + k);
    for (uint32_t i = ROWS; i > 0; i--) PUSH(l->m, rim, i * row);
    for (size_t i = 0; i < rim.n; i++) { const uint32_t a = AT(rim, i), b = AT(rim, (i + 1) % rim.n); PUSH(l->m, t, ((Tri){{a, b, half + a}})); PUSH(l->m, t, ((Tri){{b, half + b, half + a}})); }
    body_(l, at, t, join, "ear", false);
}
typedef struct { float wide, tip, cup, fold, curl; } Leaf;
/// Half as wide as it is, up its length: a pointed one is widest low down, a round one at its middle.
static float leaf_wide(const Leaf *e, float u) {
    const float round_ = powf(mostf(1.f - powf(mostf(2.f * u - 0.72f, -1.f) / 1.28f, 2.f), 0.0004f), 0.5f), point = powf(mostf(1.f - u, 0.f), 0.80f) * (0.80f + 0.95f * u) + 0.02f;
    return e->wide * (round_ + (point - round_) * e->tip);
}
/// One that stands: a sheet rolled round the line it opens along, closed at its foot, open above. Its opening looks ahead and out.
static V3 standing(const void *of, float u0, float v) {
    const Leaf *e = of;
    // Its foot goes on under the skin, nearly a tube there and narrow.
    const float u = mostf(1.10f * u0 - 0.10f, 0.f), foot_ = easing(u0 / 0.30f);
    const float roll = (0.62f + 1.75f * (1.f - easing(u / 0.50f))) * (0.45f + 0.75f * e->cup), w = leaf_wide(e, u) * (0.30f + 0.70f * foot_), r = w / mostf(sinf(leastf(roll, 1.5f)), 0.2f), a = v * roll, back = -0.10f * u * u + 0.05f * sinf(PI32 * u);
    const float across = r * sinf(a), deep = r * (0.5f + 0.5f * cosf(leastf(roll, 1.7f)) - cosf(a)) + back * (0.4f + 0.6f * e->cup);      // the middle lies deepest, its rims ahead of it
    // It opens half ahead, half out. Bent over at `fold` of its length, where it is folded.
    float x = 1.10f * u0 - 0.10f, d = deep;
    if (e->fold > 0.02f && u > 0.5f) { const float q = (u - 0.5f) * 2.f, b = 2.6f * e->fold * easing(q * 1.6f); x = 0.5f + 0.5f * q * cosf(b * 0.85f); d = deep * (1.f - 0.6f * easing(q * 2.f)) + 0.5f * q * sinf(b * 0.85f); }
    return v3(x, 0.72f * d - 0.70f * across, 0.70f * d + 0.72f * across);
}
/// One that hangs: narrow where it leaves the skull, widest two thirds down, its front edge turned in and out in a long wave.
static V3 hanging(const void *of, float u, float v) {
    const Leaf *e = of;
    const float full = powf(mostf(1.f - powf(fabsf(u - 0.60f) / (u > 0.60f ? 0.401f : 0.65f), 2.3f), 0.0009f), 0.5f), w = e->wide * full, y = 0.03f - 0.07f * sinf(PI32 * u) + w * v;
    // Off the skull at its root, over a fold, then down beside the cheek; its front edge rolled out, its hind edge in.
    const float out = 0.080f * easing(u / 0.16f) * (1.f - 0.45f * easing((u - 0.2f) / 0.6f)) + 0.035f * sinf(5.2f * u + 0.5f), roll = e->curl * w * (0.55f * easing((v - 0.35f) / 0.65f) - 0.40f * easing((-v - 0.3f) / 0.7f)) * easing(u / 0.3f), belly = 0.05f * (1.f - v * v) * easing(u / 0.3f) - 0.030f * expf(-sq((v - 0.15f) / 0.28f)) * sinf(PI32 * leastf(u * 1.4f, 1.f));
    return v3(u - 0.02f, y, out + roll + belly);
}
static void ear_of_man(const Laying *l) {
    // x here runs up it, from the lobe (0) to the top (1), as its words have root and tip; y ahead.
    const Laying p = *l;
    const float w = 1.f;
    ball_(&p, v3(0.46f, -0.02f, 0.03f), v3(0.30f, 0.17f, 0.07f), 0.05f, "ear", false);
    const float HELIX[10][5] = {{0.40f, 0.075f, 0.075f, 0.030f, 0.035f}, {0.56f, 0.175f, 0.080f, 0.036f, 0.042f}, {0.78f, 0.195f, 0.090f, 0.040f, 0.046f}, {0.945f, 0.080f, 0.110f, 0.043f, 0.050f}, {0.965f, -0.080f, 0.130f, 0.045f, 0.052f}, {0.86f, -0.225f, 0.150f, 0.045f, 0.052f}, {0.68f, -0.275f, 0.155f, 0.042f, 0.050f}, {0.48f, -0.245f, 0.140f, 0.038f, 0.048f}, {0.30f, -0.165f, 0.115f, 0.038f, 0.046f}, {0.16f, -0.060f, 0.090f, 0.050f, 0.044f}};
    const float PLATE[4][5] = {{0.86f, -0.03f, 0.075f, 0.170f, 0.045f}, {0.64f, -0.06f, 0.075f, 0.225f, 0.050f}, {0.42f, -0.06f, 0.060f, 0.190f, 0.050f}, {0.24f, -0.02f, 0.045f, 0.090f, 0.050f}};
    limb_(&p, PLATE, 4, Z, 0.03f, "ear", false);
    limb_(&p, HELIX, 10, Z, 0.022f, "ear", false);
    const float ANTI[6][5] = {{0.83f, 0.015f, 0.090f, 0.040f, 0.040f}, {0.72f, -0.095f, 0.110f, 0.045f, 0.048f}, {0.58f, -0.150f, 0.120f, 0.040f, 0.048f}, {0.42f, -0.140f, 0.118f, 0.038f, 0.045f}, {0.30f, -0.075f, 0.110f, 0.040f, 0.044f}, {0.265f, -0.015f, 0.105f, 0.030f, 0.034f}};
    limb_(&p, ANTI, 6, Z, 0.045f, "ear", false);
    const float CRUS[3][5] = {{0.68f, 0.120f, 0.085f, 0.022f, 0.024f}, {0.695f, 0.020f, 0.098f, 0.028f, 0.030f}, {0.68f, -0.075f, 0.110f, 0.030f, 0.034f}};
    limb_(&p, CRUS, 3, Z, 0.035f, "ear", false);
    ball_(&p, v3(0.455f, -0.010f, 0.135f), v3(0.130f, 0.092f, 0.110f), 0.035f, "ear", true);
    ball_(&p, v3(0.39f, 0.055f, 0.045f), all3(0.045f), 0.03f, "ear", true);
    const float TRAGUS[3][5] = {{0.49f, 0.150f, 0.050f, 0.030f, 0.040f}, {0.415f, 0.105f, 0.092f, 0.040f, 0.030f}, {0.34f, 0.105f, 0.060f, 0.030f, 0.034f}};
    limb_(&p, TRAGUS, 3, Z, 0.030f, "ear", false);
    ball_(&p, v3(0.115f, 0.020f, 0.070f), v3(0.112f, 0.085f * w, 0.046f), 0.05f, "ear", false);
    name_(&p, "ear", 0.45f, 0.10f, 0.07f); name_(&p, "ear_tip", 0.99f, -0.02f, 0.13f); name_(&p, "lobe", 0.03f, 0.02f, 0.08f);
}
static void ear(const Laying *l) {
    const Eared *of = &l->k->ear;
    const float hang = set_(l, "hang", of->hang ? 1.f : 0.f), broad = set_(l, "broad", 1.f);
    pebble_(l, v3(0.10f, 0.f, -0.52f), v3(0.42f, 0.55f, 0.52f));
    if (l->k->clan == MAN) { ear_of_man(l); return; }
    if (hang >= 0.75f) {
        const Leaf e = {.wide = (of->hang ? of->wide : 0.27f) * broad, .curl = 0.75f};
        leaf_(l, hanging, &e, 0.048f, 0.035f);
        // The gristle under the fold it falls from.
        const float ROOT[4][5] = {{0.05f, 0.21f, 0.025f, 0.018f, 0.022f}, {0.005f, 0.10f, 0.055f, 0.050f, 0.050f}, {0.00f, -0.08f, 0.055f, 0.055f, 0.050f}, {0.04f, -0.20f, 0.015f, 0.020f, 0.024f}};
        limb_(l, ROOT, 4, Z, 0.09f, "ear", false);
        const V3 root = hanging(&e, 0.05f, 0.f), tip = hanging(&e, 0.995f, 0.f);
        name_(l, "ear", root.c[0], root.c[1], root.c[2]); name_(l, "ear_tip", tip.c[0], tip.c[1], tip.c[2]);
        return;
    }
    const Leaf e = {.wide = of->hang ? 0.33f * broad : of->wide * broad, .tip = of->hang ? 0.6f : of->tip, .cup = of->hang ? 0.7f : of->cup, .fold = hang / 0.75f};
    leaf_(l, standing, &e, 0.042f, 0.045f);
    // The gristle it stands on.
    const float FOOT_[3][5] = {{-0.16f, 0.f, 0.f, e.wide * 0.80f, e.wide * 0.80f}, {-0.03f, 0.f, 0.f, e.wide * 0.60f, e.wide * 0.60f}, {0.10f, -0.03f, -0.02f, e.wide * 0.34f, e.wide * 0.34f}};
    limb_(l, FOOT_, 3, Z, 0.13f, "ear", false);
    const V3 root = standing(&e, 0.05f, 0.f), tip = standing(&e, 0.995f, 0.f);
    name_(l, "ear", root.c[0], root.c[1], root.c[2]); name_(l, "ear_tip", tip.c[0], tip.c[1], tip.c[2]);
}

// ---- feet. x ahead from under the wrist to the longest toe's end, 1 long, y up from the ground; the wrist `high` over it
/// `back`: how far ahead of the paw's hind end the wrist stands over it; `thick`: half the leg's width there, 0: the paw's own.
static void paw(const Laying *l, float high, float back, float thick, bool hind) {
    const Clan c = l->k->clan;
    const bool cat = c == CAT, bear = c == BEAR, rat = c == RAT || c == SCALED;
    const float spread = set_(l, "spread", 0.2f), claws = set_(l, "claws", cat ? 0.f : 1.f), broad = set_(l, "broad", 1.f) * (cat ? 1.08f : bear ? 1.15f : hind ? 0.92f : 1.f), w = 0.190f * broad * (1.f + 0.45f * spread), fat = (rat ? 0.80f : cat ? 1.06f : 1.f) * sqrtf(broad);
    // Each toe: up from the hand to its knuckle, over it and down onto its pad.
    for (int i = 0; i < 4; i++) {
        const float s = (float)i - 1.5f, z = s * w, mid = fabsf(s) < 1.f ? 1.f : 0.f, fan = s * (0.030f + 0.085f * spread), e = 0.80f + 0.115f * mid - (bear ? 0.05f * mid : 0.f);
        const float r = 0.120f * fat * (0.94f + 0.06f * mid), k = (rat ? 0.80f : 1.f);
        const float TOE[5][5] = {{0.34f, 0.350f * k, z * 0.76f, r * 0.90f, r * 0.96f}, {0.53f, 0.375f * k, z * 0.95f, r * 1.02f, r * 1.12f}, {e - 0.15f, 0.325f * k, z + fan * 0.5f, r * 1.06f, r * 1.22f}, {e - 0.03f, 0.205f, z + fan * 0.85f, r * 1.05f, r * 1.16f}, {e, 0.120f, z + fan, r * 0.92f, r * 0.88f}};
        limb_(l, TOE, 5, Y, 0.028f, NULL, false);
        // Its pad, and the claw that comes out over it.
        ball_(l, v3(e - 0.07f, 0.062f, z + fan * 0.9f), v3(0.120f, 0.062f, 0.082f * fat), 0.022f, NULL, false);
        if (claws > 0.02f) {
            const float q = 0.125f * claws * (bear ? 1.7f : 1.f), CLAW[4][5] = {{e + 0.045f, 0.155f, z + fan, 0.034f, 0.044f}, {e + 0.045f + q * 0.45f, 0.140f, z + fan * 1.05f, 0.027f, 0.036f}, {e + 0.045f + q * 0.85f, 0.090f, z + fan * 1.1f, 0.017f, 0.024f}, {e + 0.045f + q, 0.040f, z + fan * 1.12f, 0.007f, 0.009f}};
            limb_(l, CLAW, 4, Y, 0.012f, "claw", false);
        }
    }
    // The hand behind them: wrist to knuckles, its great pad under it.
    const float lean = high > 0.55f ? 0.10f : 0.02f;
    // One that comes in low goes on level, or it would turn back on itself within its own width.
    const float top3 = 0.36f + 0.10f * leastf(high, 1.f), down = easing((high - 0.40f) / 0.20f), y2 = (high * 0.72f + 0.05f) * down + (high + (top3 - high) * 0.40f) * (1.f - down);
    const float HAND[4][5] = {{back, high, 0.f, mostf(0.205f * fat, thick), mostf(0.170f * fat, thick)}, {mostf(0.07f + lean * 0.3f + 0.05f * (1.f - down), back * 0.98f), y2, 0.f, mostf(0.215f * fat, thick), mostf(0.165f * fat, thick * 0.95f)}, {mostf(0.22f, 0.20f + 0.45f * back), top3, 0.f, 0.275f * broad, mostf(0.175f * fat, thick * 0.6f)}, {0.56f, 0.285f, 0.f, 0.330f * broad, 0.145f * fat}};
    limb_(l, HAND, 4, X, 0.085f, NULL, false);
    ball_(l, v3(0.46f, 0.110f, 0.f), v3(0.200f, 0.108f, 0.250f * broad), 0.08f, NULL, false);
    // Between two toes the skin is drawn in, far up the back of the hand.
    for (int i = 0; i < 3; i++) {
        const float z = ((float)i - 1.f) * w, kk = rat ? 0.84f : 1.f, CLEFT[4][5] = {{0.47f, 0.545f * kk, z * 0.88f, 0.004f, 0.005f}, {0.58f, 0.500f * kk, z * 0.98f, 0.011f, 0.022f}, {0.72f, 0.390f * kk, z * 1.03f, 0.018f, 0.070f}, {0.92f, 0.200f, z * 1.08f, 0.022f, 0.120f}};
        limb_(l, CLEFT, 4, X, 0.045f, NULL, true);
    }
    if (!hind && !rat) {
        // The fifth, on the inner side, off the ground; and the pad behind the wrist.
        const float inner = mostf(0.245f * fat, thick + 0.03f);
        const float FIFTH[3][5] = {{back + 0.03f, high * 0.70f, -inner + 0.060f, 0.060f, 0.060f}, {back + 0.11f, high * 0.56f, -inner + 0.010f, 0.062f, 0.062f}, {back + 0.18f, high * 0.46f, -inner, 0.045f, 0.045f}};
        limb_(l, FIFTH, 3, X, 0.035f, NULL, false);
        const float CLAW[3][5] = {{back + 0.20f, high * 0.45f, -inner, 0.024f, 0.028f}, {back + 0.255f, high * 0.40f, -inner, 0.016f, 0.020f}, {back + 0.28f, high * 0.33f, -inner, 0.006f, 0.008f}};
        if (claws > 0.02f) limb_(l, CLAW, 3, Y, 0.010f, "claw", false);
        ball_(l, v3(back - mostf(0.165f * fat, thick * 0.92f), high * 0.93f, 0.05f), v3(0.070f, 0.085f, 0.085f), 0.055f, NULL, false);
    }
    name_(l, "wrist", back, high, 0.f); name_(l, "paw", 0.90f, 0.05f, 0.f); name_(l, "knuckles", 0.52f, 0.50f, 0.f);
}
/// x from under the fetlock to the toe on the ground, 1 long; the fetlock `high` over it.
static void hoof(const Laying *l, float high) {
    const Clan c = l->k->clan;
    const float broad = set_(l, "broad", 1.f), top = leastf(0.50f, high * 0.62f);
    const bool two = c != HORSE;
    enum { ROUND = 144, UPS = 25 };
    // Above it: the pastern, thick at its joint, waisted, and wider again where the horn begins.
    const float PASTERN[4][5] = {{-0.02f, high + 0.12f, 0.f, 0.215f * broad, 0.225f}, {0.10f, high - (high - top) * 0.42f, 0.f, 0.200f * broad, 0.200f}, {0.25f, top + 0.12f, 0.f, 0.245f * broad, 0.225f}, {0.34f, top - 0.05f, 0.f, 0.292f * broad, 0.290f}};
    limb_(l, PASTERN, 4, X, 0.09f, NULL, false);
    ball_(l, v3(-0.10f, high - 0.03f, 0.f), v3(0.175f, 0.175f, 0.190f * broad), 0.10f, NULL, false);
    if (!two) limbs_(l, (const float[3][5]){{-0.11f, high + 0.12f, 0.080f, 0.04f, 0.04f}, {-0.11f, high - 0.10f, 0.115f, 0.045f, 0.05f}, {0.05f, top + 0.05f, 0.130f, 0.045f, 0.05f}}, 3, X, 0.06f, NULL, false);
    for (int side = 0; side < (two ? 2 : 1); side++) {
        // Half of a cloven one lies beside the middle, its inner wall flat.
        const float z0 = two ? (side ? -1.f : 1.f) * 0.155f * broad : 0.f, wide = two ? 0.165f * broad : 0.345f * broad;
        V3s at = {0};
        for (int i = 0; i < UPS; i++) {
            // Straight from its worn edge to the coronet, a little hollow half way.
            const float h = (float)i / (float)(UPS - 1), up = 1.04f * h, in = 1.f - 0.215f * h - 0.018f * sinf(PI32 * h) - 0.035f * powf(1.f - h, 24.f) - 0.06f * powf(h, 24.f);
            const float y = top * up, slope = 0.36f * up, heel = 0.10f * up;
            for (int k = 0; k < ROUND; k++) {
                const float a = TAU32 * (float)k / (float)ROUND, ca = cosf(a), sa = sinf(a), ahead = ca > 0.f ? powf(ca, two ? 1.25f : 0.88f) : -powf(-ca, 0.70f);
                // Its toe runs back as it goes up; behind it is cut short, between the two heels a hollow.
                const float x = 0.42f + (ca > 0.f ? 0.58f * ahead : 0.44f * ahead) * (in * 0.55f + 0.45f) - slope * easing(0.5f + 0.5f * ahead) * 0.92f + heel * (ca < 0.f ? ca : 0.f) * -0.6f + (two ? 0.f : 0.10f * easing((-ca - 0.86f) / 0.14f));
                PUSH(l->m, at, v3(x, y, z0 + wide * in * sa * (ca < 0.f ? 0.90f + 0.10f * (1.f + ca) : 1.f)));
            }
        }
        if (l->s) body_(l, at, tube_(l->m, UPS, ROUND), 0.014f, "claw", false);
        // The coronet, a soft cord over the horn's edge; the bulbs behind.
        const float q = wide * 0.77f, CORD[7][5] = {{0.10f, top - 0.05f, z0 - q * 0.86f, 0.020f, 0.036f}, {0.36f, top + 0.015f, z0 - q * 0.97f, 0.022f, 0.040f}, {0.57f, top + 0.03f, z0 - q * 0.52f, 0.022f, 0.040f}, {0.63f, top + 0.035f, z0, 0.022f, 0.040f}, {0.57f, top + 0.03f, z0 + q * 0.52f, 0.022f, 0.040f}, {0.36f, top + 0.015f, z0 + q * 0.97f, 0.022f, 0.040f}, {0.10f, top - 0.05f, z0 + q * 0.86f, 0.020f, 0.036f}};
        limb_(l, CORD, 7, Y, 0.060f, NULL, false);
        if (two) ball_(l, v3(0.10f, top * 0.62f, z0), v3(0.13f, 0.14f, 0.115f * broad), 0.05f, NULL, false);
        else balls_(l, v3(0.10f, top * 0.60f, 0.135f * broad), v3(0.125f, 0.150f, 0.130f * broad), 0.06f, NULL, false);
    }
    if (two) balls_(l, v3(-0.17f, high * 0.80f, 0.125f * broad), v3(0.075f, 0.125f, 0.065f), 0.03f, "claw", false);
    name_(l, "fetlock", 0.f, high, 0.f); name_(l, "hoof", 0.96f, 0.05f, two ? 0.12f : 0.f); name_(l, "coronet", 0.62f, top + 0.05f, two ? 0.12f : 0.f);
}
/// A bird's: x from its ankle to the middle toe's end, 1 long.
static void foot(const Laying *l, float high) {
    const float claws = set_(l, "claws", 1.f), spread = set_(l, "spread", 0.5f), b = set_(l, "broad", 1.f) * (!strcmp(l->k->kind, "eagle") ? 1.25f : 1.f), big = !strcmp(l->k->kind, "eagle") || !strcmp(l->k->kind, "raptor") ? 1.5f : 0.9f;
    const bool web = !strcmp(l->k->kind, "gull"), yoke = !strcmp(l->k->kind, "parrot"), raptor = !strcmp(l->k->kind, "raptor");
    const struct { float turn, long_; int joints; } TOES[4] = {{0.f, 0.80f, 4}, {0.38f + 0.42f * spread, 0.64f, 3}, {yoke ? 2.65f : -0.38f - 0.42f * spread, 0.62f, 4}, {yoke ? -2.65f : raptor ? 2.6f : 3.05f, raptor ? 0.32f : 0.46f, 2}};
    V3 ends[4];
    const float STEM[3][5] = {{0.f, mostf(high, 0.20f), 0.f, 0.068f * b, 0.076f * b}, {0.005f, 0.5f * mostf(high, 0.20f) + 0.06f, 0.f, 0.060f * b, 0.068f * b}, {0.02f, 0.10f, 0.f, 0.088f * b, 0.088f * b}};
    limb_(l, STEM, 3, X, 0.03f, NULL, false);
    for (int i = 0; i < 4; i++) {
        const float c = cosf(TOES[i].turn), s = sinf(TOES[i].turn), n = TOES[i].long_;
        // Knuckles over the ground, and a pad under each joint.
        float toe[9][5];
        const int m = 2 * TOES[i].joints;
        for (int k = 0; k <= m; k++) { const float t = (float)k / (float)m, r = (0.064f - 0.024f * t) * b * (k & 1 ? 1.05f : 0.90f), far = 0.02f + n * t; copy(toe[k], ((const float[5]){far * c, r * 1.02f + 0.045f * sinf(PI32 * withinf(t * 1.1f, 0.f, 1.f)) + 0.028f * (1.f - t), far * s, r, r * 1.02f}), sizeof toe[k]); }
        limb_(l, toe, (size_t)m + 1, Y, 0.028f, NULL, false);
        for (int k = 1; k <= m; k += 2) { const float *q = toe[k]; ball_(l, v3(q[0], 0.036f * b, q[2]), v3(0.058f * b, 0.036f * b, 0.050f * b), 0.022f, NULL, false); }
        // The plates across its top.
        for (int k = 0; k < 3 * TOES[i].joints; k++) {
            const float t = ((float)k + 0.8f) / (float)(3 * TOES[i].joints + 1) * (float)m; const int o = (int)t < m ? (int)t : m - 1; const float f = t - (float)o; float q[5];
            for (int j = 0; j < 5; j++) q[j] = toe[o][j] + (toe[o + 1][j] - toe[o][j]) * f;
            if (hypotf(q[0], q[2]) < 0.17f) continue;                                // inside the ankle it would be a hollow
            float cut[5][5];
            for (int j = 0; j < 5; j++) { const float a = ((float)j - 2.f) * 0.55f; copy(cut[j], ((const float[5]){q[0] - s * sinf(a) * q[3], q[1] + cosf(a) * q[4], q[2] + c * sinf(a) * q[3], 0.0065f, 0.0065f}), sizeof cut[j]); }
            limb_(l, cut, 5, Y, 0.012f, NULL, true);
        }
        if (claws > 0.02f) {
            const float q = 0.15f * claws * big * (raptor && i == 1 ? 1.6f : 1.f), f = n + 0.02f, h = toe[m][1], TALON[5][5] = {{f * c, h + 0.004f, f * s, 0.034f * b, 0.038f * b}, {(f + 0.35f * q) * c, h + 0.030f, (f + 0.35f * q) * s, 0.027f * b, 0.033f * b}, {(f + 0.70f * q) * c, h + 0.010f, (f + 0.70f * q) * s, 0.019f * b, 0.024f * b}, {(f + 0.92f * q) * c, h * 0.5f, (f + 0.92f * q) * s, 0.012f, 0.014f}, {(f + q) * c, 0.008f, (f + q) * s, 0.005f, 0.006f}};
            limb_(l, TALON, 5, Y, 0.010f, "claw", false);
        }
        ends[i] = v3((n + 0.02f) * c, 0.05f, (n + 0.02f) * s);
    }
    if (web && l->s) for (int i = 1; i < 3; i++) {
        const V3 rim[5] = {at_(l, 0.05f, 0.045f, 0.f), at_(l, 0.45f, 0.045f, 0.02f * (i == 1 ? 1.f : -1.f)), of_(l, mul(ends[0], 0.96f)), of_(l, lerp(mul(ends[0], 0.90f), mul(ends[i], 0.86f), 0.5f)), of_(l, mul(ends[i], 0.96f))};
        knead_flap(l->m, l->s, rim, 5, NULL, 0, l->y, 0.034f * l->u, 0.02f * l->u, false);
    }
    name_(l, "ankle", 0.f, mostf(high, 0.20f), 0.f); name_(l, "toe", 0.80f, 0.06f, 0.f); name_(l, "toe_back", ends[3].c[0], 0.05f, ends[3].c[2]);
}

// ---- legs by their joints, each part of one in its own ways
static float thick_of(const Laying *l) {
    const char *k = l->k->kind;
    const float usual = l->k->clan == HORSE ? 0.98f : !strcmp(k, "deer") || !strcmp(k, "goat") ? 0.72f : l->k->clan == COW ? 1.2f : l->k->clan == PIG ? 1.35f : l->k->clan == BEAR ? 1.7f : !strcmp(k, "lion") ? 1.35f : !strcmp(k, "fox") || !strcmp(k, "cat") ? 0.85f : 1.f;
    return usual * (0.55f + 0.9f * set_(l, "bulk", 0.5f));
}
/// The ways between two joints: x from one to the other, y ahead, z out.
static Laying between_(const Laying *l, V3 a, V3 b) {
    const V3 x = unit(sub(b, a));
    V3 y = sub(l->x, mul(x, dot(l->x, x)));
    if (len(y) < 0.05f) y = sub(l->y, mul(x, dot(l->y, x)));
    y = unit(y);
    V3 z = cross(x, y);
    if (dot(z, l->z) < 0.f) z = mul(z, -1.f);
    return from_(l, a, x, y, z, len(sub(b, a)));
}
/// Half as wide as a leg is over its wrist or its hock, beside the bone over that.
static const float WRIST = 0.080f;
static void leg(const Laying *l, const V3 *j, size_t n, bool hind) {
    const float m = set_(l, "muscle", 0.5f), f = 0.6f + 0.8f * m;
    const bool hooves = hoofed(l->k);
    const V3 *q = &j[n - 3];                                                // elbow or knee, wrist or hock, toes
    const Laying s = between_(l, q[0], q[1]);
    const float t = l->a->size > 0.f ? withinf(0.5f * l->a->size / (WRIST * s.u), 0.2f, 6.f) : thick_of(l), b = t > 1.3f ? 1.3f + (t - 1.3f) * 0.68f : t;          // what is over the wrist grows less with a thick one
    const V3 flat = l->x;
    const float low = dot(q[2], l->y), far = mostf(dot(sub(q[2], q[1]), flat), 0.f), drop = mostf(dot(q[1], l->y) - low, 0.02f * s.u);
    // The foot at the end of it: from the wrist a paw goes on at once; under a hock, and over a hoof, there is a long bone first.
    // One that is thick for its length has as large a paw.
    const float wide = WRIST * t * s.u, size = hooves ? withinf(far * 0.62f, mostf(0.20f * s.u, 2.0f * wide), mostf(0.52f * s.u, 3.2f * wide)) : hind ? withinf(far, mostf(0.30f * s.u, 3.2f * wide), mostf(0.46f * s.u, 4.2f * wide)) : mostf(far, mostf(0.30f * s.u, 2.7f * wide));
    const float over_ = hind || hooves ? withinf(drop * 0.9f, 0.28f * size, size * (hooves ? 0.95f : 0.50f)) : drop;
    const V3 root = add(q[2], add(mul(flat, -size), mul(l->y, over_)));
    const float high = over_ / size;
    const V3 ground = add(root, mul(l->y, -high * size));
    Laying p = from_(l, ground, flat, l->y, l->z, size);
    if (!hind) {
        // The forearm: its bellies high up, bone and cords below; flat from side to side at the wrist.
        const float joint = lerp(v3(0.085f, 0.f, 0.f), v3(0.068f, 0.f, 0.f), withinf((t - 1.2f) * 0.8f, 0.f, 1.f)).c[0];      // a slim leg is wider at its wrist, a thick one is not
        const float ARM[6][5] = {{-0.03f, 0.00f, 0.f, 0.115f * b, 0.150f * b}, {0.14f, 0.015f, 0.005f, 0.118f * b, 0.155f * b}, {0.36f, 0.015f, 0.f, 0.096f * b, 0.122f * b}, {0.62f, 0.010f, 0.f, 0.073f * t, 0.086f * t}, {0.85f, 0.005f, 0.f, 0.066f * t, 0.074f * t}, {1.00f, 0.005f, 0.f, joint * t, joint * t}};
        limb_(&s, ARM, 6, Y, 0.06f, NULL, false);
        const float STRETCH[4][5] = {{-0.06f, 0.050f * b, 0.050f * b, 0.040f * b, 0.045f * b}, {0.15f, 0.100f * b, 0.050f * b, 0.052f * b * f, 0.060f * b * f}, {0.38f, 0.080f * b, 0.030f * b, 0.036f * b * f, 0.042f * b * f}, {0.68f, 0.056f * t, 0.012f * t, 0.018f * t, 0.020f * t}};
        limb_(&s, STRETCH, 4, Y, 0.035f, NULL, false);
        const float BEND[4][5] = {{-0.02f, -0.085f * b, -0.010f * b, 0.060f * b, 0.050f * b}, {0.17f, -0.105f * b, -0.010f * b, 0.062f * b * f, 0.056f * b * f}, {0.42f, -0.082f * b, 0.f, 0.042f * b * f, 0.040f * b * f}, {0.70f, -0.060f * t, 0.f, 0.020f * t, 0.022f * t}};
        limb_(&s, BEND, 4, Y, 0.035f, NULL, false);
        // The cord behind, down to the small bone back of the wrist, with a furrow before it on either side.
        const float CORD[3][5] = {{0.55f, -0.078f * t, 0.f, 0.022f * t, 0.022f * t}, {0.80f, -0.084f * t, 0.f, 0.020f * t, 0.020f * t}, {0.99f, -0.105f * t, 0.f, 0.034f * t, 0.032f * t}}, FURROW[4][5] = {{0.34f, -0.050f * t, 0.112f * t, 0.012f * t, 0.012f * t}, {0.58f, -0.050f * t, 0.080f * t, 0.016f * t, 0.016f * t}, {0.80f, -0.050f * t, 0.070f * t, 0.016f * t, 0.016f * t}, {0.94f, -0.058f * t, 0.080f * t, 0.010f * t, 0.010f * t}};
        limb_(&s, CORD, 3, Y, 0.022f, NULL, false);
        limbs_(&s, FURROW, 4, Z, 0.040f * t, NULL, true);
        ball_(&s, v3(-0.085f, -0.145f * b, 0.f), v3(0.085f * mostf(1.f, 0.85f * b), 0.055f * b, 0.052f * b), 0.055f, NULL, false);         // the elbow's point
        ball_(&s, v3(1.00f, (joint - 0.045f) * t, 0.f), v3(0.090f * mostf(1.f, 0.85f * t), 0.055f * t, (joint - 0.005f) * t), 0.05f, NULL, false);            // the wrist's own bones
        if (n == 4) {
            const Laying u = between_(l, j[0], j[1]);
            const float UPPER[4][5] = {{-0.08f, 0.f, 0.f, 0.130f * b, 0.205f * b}, {0.25f, 0.f, 0.010f, 0.145f * b, 0.215f * b}, {0.65f, 0.f, 0.f, 0.125f * b, 0.180f * b}, {1.02f, 0.f, 0.f, 0.112f * b, 0.145f * b}};
            limb_(&u, UPPER, 4, Y, 0.09f, NULL, false);
            const float BACK[4][5] = {{0.02f, -0.250f * b, 0.f, 0.085f * b * f, 0.120f * b * f}, {0.38f, -0.235f * b, 0.020f * b, 0.100f * b * f, 0.130f * b * f}, {0.75f, -0.175f * b, 0.010f * b, 0.070f * b * f, 0.090f * b * f}, {1.05f, -0.145f * b, 0.f, 0.038f * b, 0.045f * b}}, FRONT[3][5] = {{-0.02f, 0.120f * b, 0.f, 0.050f * b, 0.060f * b}, {0.42f, 0.150f * b, 0.010f * b, 0.075f * b * f, 0.080f * b * f}, {0.92f, 0.085f * b, 0.010f * b, 0.045f * b, 0.050f * b}};
            limb_(&u, BACK, 4, Y, 0.09f, NULL, false); limb_(&u, FRONT, 3, Y, 0.09f, NULL, false);
            name_(&u, "shoulder", 0.f, 0.f, 0.130f * t);
        }
        name_(&s, "elbow", 0.f, 0.f, 0.115f * t); name_(&s, "wrist", 1.f, 0.f, 0.080f * t);
    } else {
        // The shin: its edge before, the calf's belly high behind, and the heel's cord that stands off by itself above the hock.
        const float SHIN[6][5] = {{-0.03f, 0.010f, 0.f, 0.120f * b, 0.150f * b}, {0.16f, 0.000f, 0.f, 0.110f * b, 0.145f * b}, {0.40f, 0.010f, 0.f, 0.082f * b, 0.105f * b}, {0.66f, 0.018f, 0.f, 0.060f * t, 0.070f * t}, {0.88f, 0.010f, 0.f, 0.060f * t, 0.070f * t}, {1.00f, 0.000f, 0.f, 0.072f * t, 0.088f * t}};
        limb_(&s, SHIN, 6, Y, 0.06f, NULL, false);
        const float CALF[4][5] = {{-0.04f, -0.115f * b, 0.012f * b, 0.075f * b, 0.075f * b}, {0.16f, -0.135f * b, 0.012f * b, 0.080f * b * f, 0.080f * b * f}, {0.36f, -0.122f * b, 0.f, 0.054f * b * f, 0.056f * b * f}, {0.52f, -0.118f * t, 0.f, 0.028f * t, 0.030f * t}}, FRONT[3][5] = {{0.02f, 0.090f * t, 0.045f * t, 0.045f * t, 0.045f * t}, {0.26f, 0.080f * t, 0.045f * t, 0.044f * t * f, 0.048f * t * f}, {0.62f, 0.055f * t, 0.015f * t, 0.020f * t, 0.022f * t}};
        limb_(&s, CALF, 4, Y, 0.045f, NULL, false); limb_(&s, FRONT, 3, Y, 0.04f, NULL, false);
        const V3 m0 = sub(root, q[1]), down = len(m0) > 1e-4f * s.u ? unit(m0) : l->x, back = v3(dot(down, s.x), dot(down, s.y), dot(down, s.z));
        // The heel bone goes on behind, the other way from the foot.
        const V3 heel = v3(1.f - 0.150f * back.c[0], -0.150f * back.c[1] - 0.045f * t, 0.f);
        const float CORD[4][5] = {{0.40f, -0.120f * t, 0.f, 0.028f * t, 0.030f * t}, {0.60f, lerp(v3(0.f, -0.120f * t, 0.f), heel, 0.45f).c[1], 0.f, 0.021f * t, 0.024f * t}, {heel.c[0] - 0.09f, heel.c[1], 0.f, 0.023f * t, 0.026f * t}, {heel.c[0], heel.c[1], 0.f, 0.040f * t, 0.044f * t}};
        limb_(&s, CORD, 4, Y, 0.020f, NULL, false);
        // Skin spans from it to the bone, sunk in on either side.
        const float WEB[3][5] = {{0.42f, -0.060f * t, 0.f, 0.040f * t, 0.075f * t}, {0.68f, 0.45f * heel.c[1], 0.f, 0.036f * t, fabsf(heel.c[1]) * 0.42f + 0.010f * t}, {0.92f, 0.45f * heel.c[1], 0.f, 0.040f * t, fabsf(heel.c[1]) * 0.45f + 0.010f * t}};
        limb_(&s, WEB, 3, Y, 0.030f, NULL, false);
        const float HEEL[3][5] = {{heel.c[0], heel.c[1], 0.f, 0.042f * t, 0.048f * t}, {0.5f * heel.c[0] + 0.5f, 0.5f * heel.c[1], 0.f, 0.052f * t, 0.060f * t}, {1.02f, 0.f, 0.f, 0.066f * t, 0.075f * t}};
        limb_(&s, HEEL, 3, Y, 0.030f, NULL, false);
        const float HOLLOW[3][5] = {{0.52f, -0.055f * t, 0.078f * t, 0.014f * t, 0.014f * t}, {0.72f, 0.5f * heel.c[1] - 0.02f * t, 0.060f * t, 0.016f * t, 0.020f * t}, {0.88f, 0.5f * heel.c[1] - 0.015f * t, 0.064f * t, 0.010f * t, 0.014f * t}};
        limbs_(&s, HOLLOW, 3, Z, 0.045f * t, NULL, true);
        balls_(&s, v3(1.00f, -0.010f * t, 0.058f * t), v3(0.050f, 0.038f * t, 0.028f * t), 0.030f, NULL, false);
        if (n == 4) {
            const Laying u = between_(l, j[0], j[1]);
            const float THIGH[4][5] = {{-0.10f, -0.05f * b, 0.f, 0.180f * b, 0.330f * b}, {0.25f, -0.04f * b, 0.012f, 0.190f * b, 0.330f * b}, {0.65f, 0.f, 0.005f, 0.165f * b, 0.250f * b}, {1.02f, 0.f, 0.f, 0.125f * b, 0.160f * b}}, BACK[4][5] = {{0.05f, -0.330f * b, 0.030f * b, 0.100f * b, 0.120f * b}, {0.42f, -0.300f * b, 0.055f * b, 0.110f * b * f, 0.130f * b * f}, {0.80f, -0.235f * b, 0.040f * b, 0.075f * b * f, 0.095f * b * f}, {1.12f, -0.160f * b, 0.020f * b, 0.040f * b, 0.050f * b}};
            limb_(&u, THIGH, 4, Y, 0.10f, NULL, false); limb_(&u, BACK, 4, Y, 0.06f, NULL, false);
            ball_(&u, v3(0.98f, 0.110f * t, 0.f), v3(0.090f, 0.060f * t, 0.075f * t), 0.06f, NULL, false);         // the kneecap
            name_(&u, "hip", 0.f, 0.f, 0.180f * t);
        }
        name_(&s, "knee", 0.f, 0.09f * t, 0.f); name_(&s, "hock", heel.c[0], heel.c[1], 0.f);
    }
    if ((hind || hooves) && len(sub(root, q[1])) > 0.05f * s.u) {
        const Laying c = between_(l, q[1], root);
        const float k = s.u / mostf(c.u, 1e-5f) * t * (hooves ? 1.10f : 1.f);
        const float LONG_[4][5] = {{-0.02f, 0.f, 0.f, 0.070f * k, 0.078f * k}, {0.22f, 0.f, 0.f, 0.055f * k, 0.066f * k}, {0.65f, 0.f, 0.f, 0.052f * k, 0.060f * k}, {1.f, 0.f, 0.f, 0.060f * k, 0.064f * k}};
        limb_(&c, LONG_, 4, Y, 0.05f, NULL, false);
        // Cords down its back, apart from the bone by a furrow.
        const float CORD[3][5] = {{0.04f, -0.072f * k, 0.f, 0.028f * k, 0.026f * k}, {0.45f, -0.066f * k, 0.f, 0.024f * k, 0.022f * k}, {0.95f, -0.068f * k, 0.f, 0.032f * k, 0.028f * k}}, FURROW[3][5] = {{0.14f, -0.040f * k, 0.060f * k, 0.011f * k, 0.011f * k}, {0.50f, -0.038f * k, 0.056f * k, 0.013f * k, 0.013f * k}, {0.82f, -0.040f * k, 0.070f * k, 0.005f * k, 0.005f * k}};
        limb_(&c, CORD, 3, Y, 0.020f * k, NULL, false); limbs_(&c, FURROW, 3, Z, 0.028f * k, NULL, true);
        p.z = l->z;
    }
    if (hooves) hoof(&p, high); else paw(&p, high, hind ? 0.f : mostf(1.f - far / size, 0.f), hind ? 0.060f * t * s.u / size : 0.066f * t * s.u / size, hind);
}

// ---- where it is asked for
static bool make(Mem *m, const RoughAsk *a, unsigned threads, RoughSteps *steps, RoughSpots *out, RoughPose *pose, const char **why) {
    const Kin *k = kin_of(a->kind);
    const Organ is = part_named(a->kind, a->part);
    (void)threads;
    if (!k || is == NO_ORGAN) { *why = "a form of that kind has no such part"; return false; }
    if (pose) *pose = (RoughPose){0};
    const HerdKind *herd = herd_of(a->kind);
    const float whole = a->height > 0.f ? a->height : herd ? herd->height : k->clan == MAN ? 1.75f : k->clan == BIRD ? (!strcmp(a->kind, "eagle") ? 0.85f : 0.4f) : 1.f;
    Laying l = {.m = m, .s = steps, .out = out, .k = k, .a = a, .o = v3(0.f, 0.f, 0.f), .x = X, .y = Y, .z = Z, .u = 1.f};
    const V3 AHEAD = v3(0.f, -1.f, 0.f), UPWARD = v3(0.f, 0.f, 1.f), OUT_ = v3(1.f, 0.f, 0.f);
    if (rough_on_skin(a->part)) {
        // Laid on by whoever has the skin: in its own ways, `size` large. By itself it stands as on the left side of a head.
        l.u = a->size > 0.f ? a->size : is == EYE ? whole * k->head * k->eyed : whole * (k->clan == MAN ? 0.036f : k->ear.hang ? 0.20f : k->clan == HORSE ? 0.10f : 0.13f);
        if (!a->laid) {
            const bool hangs = is == EAR && rough_set(a, "hang", k->ear.hang ? 1.f : 0.f) >= 0.75f;
            l.x = is == EYE ? AHEAD : hangs ? mul(UPWARD, -1.f) : UPWARD, l.y = is == EYE ? UPWARD : AHEAD, l.z = OUT_;
        }
        if (is == EYE) eye(&l); else ear(&l);
        return true;
    }
    size_t most_;
    const size_t least_ = rough_joints(a->part, &most_);
    V3 j[4];
    size_t n = a->pts.n;
    if (n) {
        if (n < least_ || n > most_) { *why = "a part goes by as many places as it has joints"; return false; }
        for (size_t i = 0; i < n; i++) j[i] = AT(a->pts, i);
        for (size_t i = 1; i < n; i++) if (!(len(sub(j[i], j[i - 1])) > 1e-6f)) { *why = "two places of a part are the same"; return false; }
    } else {
        // By itself: as it stands on the ground, its left one.
        const float s = whole * k->leg, p = whole * k->paw;
        n = 2;
        if (is == FORELEG) n = 4, j[0] = v3(0.f, -0.45f * s, 1.f), j[1] = v3(0.f, 0.f, 0.f), j[2] = v3(0.f, -0.02f * s, 0.f), j[3] = v3(0.f, -p, 0.f), j[3].c[2] = 0.f, j[2].c[2] = hoofed(k) ? p + 0.62f * s : 0.60f * p, j[1].c[2] = j[2].c[2] + s, j[0].c[2] = j[1].c[2] + 0.80f * s;
        else if (is == HINDLEG) n = 4, j[3] = v3(0.f, 0.02f * s - p * (hoofed(k) ? 1.f : 0.75f), 0.f), j[2] = v3(0.f, 0.f, 0.42f * p + 0.62f * s), j[1] = v3(0.f, -0.62f * s, j[2].c[2] + 0.80f * s), j[0] = v3(0.f, -0.15f * s, j[1].c[2] + 0.80f * s);
        else if (is == PAW) j[0] = v3(0.f, 0.f, 0.66f * p), j[1] = v3(0.f, -p, 0.f);
        else if (is == HOOF) j[0] = v3(0.f, 0.f, 0.90f * p), j[1] = v3(0.f, -p, 0.f);
        else if (is == FOOT) j[0] = v3(0.f, 0.f, 0.45f * p), j[1] = v3(0.f, -p, 0.f);
        else { const float h = whole * k->head * (is == NOSE && k->clan != MAN ? 0.22f : 1.f); j[0] = v3(0.f, 0.f, 0.f), j[1] = k->clan == MAN ? mul(v3(0.f, -0.50f, -0.866f), h) : v3(0.f, -h * 0.97f, -h * 0.24f); }
    }
    const V3 way = sub(j[n - 1], j[n - 2]);
    V3 up = a->pts.n && len(a->up) > 1e-6f ? unit(a->up) : UPWARD;
    if (is == MUZZLE || is == NOSE) {
        // Along the bridge, its top the way `up` is.
        l.x = unit(way);
        up = sub(up, mul(l.x, dot(up, l.x)));
        if (len(up) < 0.05f) up = sub(mul(AHEAD, -1.f), mul(l.x, -dot(AHEAD, l.x)));
        if (len(up) < 0.05f) up = OUT_;
        l.y = unit(up), l.z = cross(l.x, l.y), l.o = j[0], l.u = a->size > 0.f ? a->size : len(way);
        if (is == MUZZLE) { muzzle(&l); return true; }
        if (k->clan == MAN) { nose_of_man(&l); return true; }
        // The pad alone: from where it leaves the bridge to its foremost place it is two thirds as long as wide.
        l.u = a->size > 0.f ? a->size : len(way) * 1.45f, l.o = j[1];
        pebble_(&l, v3(-0.95f, -0.28f, 0.f), v3(0.80f, 0.48f, 0.62f));
        pad(&l, set_(&l, "broad", 1.f));
        return true;
    }
    // Feet stand level, whichever way the leg comes down.
    V3 flat = sub(way, mul(up, dot(way, up)));
    if (len(flat) < 0.10f * len(way)) { flat = sub(AHEAD, mul(up, dot(AHEAD, up))); if (len(flat) < 0.05f) flat = sub(OUT_, mul(up, dot(OUT_, up))); }
    l.x = unit(flat), l.y = up, l.z = cross(l.x, l.y);
    if (dot(l.z, OUT_) * (j[0].c[0] < 0.f ? -1.f : 1.f) < 0.f) l.z = mul(l.z, -1.f);
    if (is == FORELEG || is == HINDLEG) { leg(&l, j, n, is == HINDLEG); return true; }
    const float far = mostf(dot(way, l.x), 0.35f * len(way)), high = mostf(-dot(way, up), 0.f);
    l.u = a->size > 0.f ? a->size : far, l.o = add(j[1], mul(l.x, -l.u));
    if (is == PAW) paw(&l, mostf(high / l.u, 0.45f), 0.f, 0.f, set_(&l, "hind", 0.f) > 0.5f); else if (is == HOOF) hoof(&l, mostf(high / l.u, 0.55f)); else foot(&l, high / l.u);
    return true;
}
RoughSliders parts_sliders(Mem *m, const char *kind, const char *part) {
    const Kin *k = kin_of(kind);
    const Organ p = part_named(kind, part);
    RoughSliders o = {0};
    if (!k) return o;
    #define HAS(name, a, b, usual) PUSH(m, o, ((RoughSlider){name, a, b, usual}))
    if (p == EYE) { HAS("open", 0.f, 1.f, 1.f); HAS("drill", 0.f, 1.f, 0.f); HAS("deep", 0.f, 1.f, 0.5f); HAS("age", 0.f, 1.f, 0.3f); return o; }
    HAS("broad", 0.6f, 1.6f, 1.f);
    if (p == MUZZLE) { HAS("tall", 0.6f, 1.6f, 1.f); HAS("lips", 0.f, 1.f, usual_lips(k)); HAS("nose", 0.5f, 1.6f, 1.f); HAS("age", 0.f, 1.f, 0.3f); }
    if (p == EAR && k->clan != MAN) HAS("hang", 0.f, 1.f, k->ear.hang ? 1.f : 0.f);
    if (p == PAW || p == FOOT || ((p == FORELEG || p == HINDLEG) && !hoofed(k))) { HAS("spread", 0.f, 1.f, p == FOOT ? 0.5f : 0.3f); HAS("claws", 0.f, 2.f, k->clan == CAT ? 0.f : 1.f); }
    if (p == PAW) HAS("hind", 0.f, 1.f, 0.f);
    if (p == FORELEG || p == HINDLEG) { HAS("bulk", 0.f, 1.f, 0.5f); HAS("muscle", 0.f, 1.f, 0.5f); }
    #undef HAS
    return o;
}
const RoughWay rough_PART = {.make = make};
