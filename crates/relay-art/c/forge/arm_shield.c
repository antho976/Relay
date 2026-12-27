// src/forge/arms/shield.rs in C: boards or steel bowed to an outline, a rim round them, a boss where the hand is, and straps behind.
#include "forge/arm.h"

static const char *const FACES[] = {"wood", "steel", NULL}, *const RIMS[] = {"iron", "leather", "none", NULL};
static void make(const RArm *a, ArmMake *o);
const ArmTable arm_shield = {
    .weapon = "shield",
    .nums = {{"wide", 0.15, 1.2}, {"tall", 0.15, 1.8}, {"bow", 0., 0.4}, {"thick", 0.002, 0.03}, {"boss", 0., 0.2}},
    .words = {{"face", FACES}, {"rim", RIMS}},
    .sorts = (const ArmSort[]){
        {"round", {"viking"}, {0.84, 0.845, 0.030, 0.010, 0.085}, {"wood", "leather"}},
        {"heater", {"knight"}, {0.58, 0.72, 0.085, 0.011, 0.}, {"wood", "iron"}},
        {"kite", {"norman"}, {0.60, 1.16, 0.075, 0.011, 0.062}, {"wood", "leather"}},
        {"tower", {"scutum", "pavise"}, {0.66, 1.04, 0.150, 0.012, 0.082}, {"wood", "iron"}},
        {"buckler", {"small"}, {0.33, 0.33, 0.026, 0.0028, 0.066}, {"steel", "iron"}},
        {0}},
    .make = make,
};
typedef enum { ROUND, HEATER, KITE, TOWER, BUCKLER } Sort;
typedef struct { const RArm *a; ArmMake *o; Sort kind; int fine; bool steel, dish; float wide, tall, bow, thick, boss, mid, hole, deep; V2s edge; size_t n; const char *trim; } Shield;

/// The outline, once round from the top, evenly.
static V2s outline(Mem *m, Sort kind, float w, float t, size_t n) {
    V2s half = {0};
    switch (kind) {
    case HEATER: half = V2S(v2(0.f, t * 0.5f), v2(w * 0.25f, t * 0.495f), v2(w * 0.488f, t * 0.485f), v2(w * 0.5f, t * 0.470f), v2(w * 0.5f, t * 0.28f), v2(w * 0.488f, t * 0.08f), v2(w * 0.42f, -t * 0.14f), v2(w * 0.27f, -t * 0.34f), v2(w * 0.09f, -t * 0.47f), v2(0.f, -t * 0.5f)); break;
    case KITE: half = V2S(v2(0.f, t * 0.5f), v2(w * 0.22f, t * 0.482f), v2(w * 0.40f, t * 0.405f), v2(w * 0.49f, t * 0.29f), v2(w * 0.495f, t * 0.16f), v2(w * 0.43f, -t * 0.04f), v2(w * 0.29f, -t * 0.26f), v2(w * 0.13f, -t * 0.43f), v2(w * 0.035f, -t * 0.493f), v2(0.f, -t * 0.5f)); break;
    case TOWER: {
        float r = w * 0.10f; half = V2S(v2(0.f, t * 0.5f), v2(w * 0.25f, t * 0.5f), v2(w * 0.5f - r, t * 0.5f));
        for (int i = 1; i < 4; i++) { float g = FPI / 2.f * (float)i / 4.f; PUSH(m, half, v2(w * 0.5f - r + r * sinf(g), t * 0.5f - r + r * cosf(g))); }
        APPEND(half, V2S(v2(w * 0.5f, t * 0.5f - r), v2(w * 0.5f, t * 0.2f), v2(w * 0.5f, 0.f)));
        for (size_t i = half.n - 1; i-- > 0;) { V2 q = half.p[i]; PUSH(m, half, v2(X(q), -Y(q))); }
        break;
    }
    default: half = LINE2(25, i, ({ float g = FPI * (float)i / 24.f; v2(w * 0.5f * sinf(g), t * 0.5f * cosf(g)); }));
    }
    V2s all = AGAIN(half); ArmWay way;
    for (size_t i = half.n - 1; i-- > 0;) PUSH(m, all, v2(-X(half.p[i]), Y(half.p[i])));
    // A heater's upper corners stay corners.
    if (kind == HEATER) {
        size_t k = 3, h = half.n, from[3] = {0, k, 2 * h - 2 - k}, to[3] = {k + 1, 2 * h - 1 - k, all.n}; V2s l = {0};
        for (int j = 0; j < 3; j++) { ArmWay one = arm_way(m, PART(all, from[j], to[j])); for (int i = 0; i < 200; i++) PUSH(m, l, arm_on(&one, (float)i / 200.f)); }
        PUSH(m, l, LAST(all));
        way = arm_way_line(m, l);
    } else way = arm_way(m, all);
    // Closer together where it turns, so that a corner is round.
    V2s l = LINE2(1201, i, arm_on(&way, (float)i / 1200.f)); Floats sum = KEPT(Floats, 0.f);
    #define STEP(a, b) v2(X(l.p[b]) - X(l.p[a]), Y(l.p[b]) - Y(l.p[a]))
    for (size_t i = 1; i < l.n; i++) {
        V2 p = STEP(i - 1, i), q = i + 1 < l.n ? STEP(i, i + 1) : STEP(0, 1); float turn = fabsf(atan2f(X(p) * Y(q) - Y(p) * X(q), X(p) * X(q) + Y(p) * Y(q))), was = LAST(sum);
        PUSH(m, sum, was + hypotf(X(p), Y(p)) / (w + t) + leastf(turn, 0.6f) * 0.42f);
    }
    #undef STEP
    float whole = LAST(sum);
    return LINE2(n, i, ({ float x = whole * (float)i / (float)n; size_t k = 0; for (size_t lo = 0, hi = sum.n; lo < hi;) { size_t c = (lo + hi) / 2; if (sum.p[c] <= x) lo = c + 1; else hi = c; k = lo; } k = few(k, 1, 1200); mix2(l.p[k - 1], l.p[k], withinf((x - sum.p[k - 1]) / mostf(sum.p[k] - sum.p[k - 1], 1e-9f), 0.f, 1.f)); }));
}

/// How far behind its middle it lies there: a bowl, or a sheet bent round the body.
static float back(const Shield *w, float x, float z) {
    if (w->dish) { float q = hypotf(x / w->wide, z / w->tall) * 2.f; return w->bow * q * q; }
    float q = x / w->wide * 2.f;
    return w->bow * (q * q * (1.f + 0.12f * q * q)) / 1.12f + (w->kind == HEATER ? 0.02f * sq(z / w->tall * 2.f) * 0.5f : 0.f);
}
static float behind(const Shield *w, float x, float z) { return back(w, x, z) + w->thick; }
static V3 front(const Shield *w, float k, size_t i, float d) {
    float x = X(w->edge.p[i % w->n]), z = Y(w->edge.p[i % w->n]), mid = w->mid, hole = w->hole;
    if (hole > 0.f) { float l = mostf(hypotf(x, z - mid), 1e-6f), x0 = x / l * hole, z0 = mid + (z - mid) / l * hole; x = mix(x0, x, k); z = mix(z0, z, k); } else { x *= k; z *= k; }
    return v3(x, back(w, x, z) + d, z);
}
/// Out of the outline there, in its own plane.
static V3 around(const Shield *w, size_t i) {
    V2 p = w->edge.p[(i + w->n - 1) % w->n], q = w->edge.p[(i + 1) % w->n]; float x = X(q) - X(p), y = Y(q) - Y(p), l = mostf(hypotf(x, y), 1e-9f);
    return v3(y / l, 0.f, -x / l);
}
/// (in from the edge, out through the thickness): an open outline drawn all the way round.
static void ring(const Shield *w, ArmBody *b, V2s prof, ArmKind kind) {
    Mem *m = b->m;
    Rows rows = ROWS(prof.n, j, LINE(w->n, i, ({ V3 out = around(w, i); V2 e = w->edge.p[i]; float px = X(e) - X(out) * X(prof.p[j]), pz = Y(e) - Z(out) * X(prof.p[j]); v3(px, back(w, px, pz) + w->thick / 2.f + Y(prof.p[j]), pz); })));
    // The way out: from the middle of the channel.
    PATCH(b, rows, true, kind, STRIPED, p, ({
        float y = Y(p) - back(w, X(p), Z(p)) - w->thick / 2.f, d = 0.f; size_t is = 0;
        for (size_t i = 0; i < w->n; i++) { float q = hypotf(X(w->edge.p[i]) - X(p), Y(w->edge.p[i]) - Z(p)); if (!i || rank(q) < rank(d)) { d = q; is = i; } }
        V3 out = around(w, is);
        d > 0.003f ? v3(0.f, y, 0.f) : v3(X(out), y * 0.4f, Z(out)); }));
}

static void boards(const Shield *w) {
    // Boards seen from before, their backs behind.
    ArmMake *o = w->o; Mem *m = o->m; const char *face = w->steel ? "Steel" : "Face"; Floats ks = arm_steps(m, w->hole > 0.f ? 0.f : 0.02f, 1.f, arm_many(w->a, 9, 4));
    SIDES(way) {
        float d = way < 0.f ? 0.f : w->thick; Rows rows = EACH_OF(Rows, k, ks, LINE(w->n, i, front(w, k, i, d))); ArmBody *b = arm_of(o, way > 0.f && !w->steel ? "Back" : face); V3 side = mul(AXIS_X, -way), out = v3(0.f, way, 0.f);
        PATCH(b, rows, true, SOFT(1), way < 0.f ? PANELLED(side, AXIS_Z) : FLATLY(side, AXIS_Z), p, out);
        if (w->hole == 0.f) arm_cap(b, rows.p[0], out, SOFT(1));
    }
    #define SKIRT(k) ROWS(2, j, LINE(w->n, i, front(w, k, i, j ? w->thick : 0.f)))
    if (w->hole > 0.f) PATCH(arm_of(o, w->steel ? face : "Back"), SKIRT(0.f), true, SOFT(4), STRIPED, p, v3(-X(p), 0.f, w->mid - Z(p)));
    PATCH(arm_of(o, face), SKIRT(1.f), true, SOFT(4), STRIPED, p, v3(X(p), 0.f, Z(p)));
    #undef SKIRT
    PUSH(m, o->lies, ((ArmLies){"Face", v3(0.f, 0.f, 0.f), AXIS_Z}));
    PUSH(m, o->lies, ((ArmLies){"Back", v3(0.f, 0.f, 0.f), AXIS_Z}));
}

/// Its rim: a channel folded over the edge, nailed.
static void rimmed(Shield *w, Text rim) {
    ArmMake *o = w->o; Mem *m = o->m; const RArm *a = w->a; int fine = w->fine; size_t n = w->n; bool hide = IS(rim, "leather") && fine < 2; float h = w->thick / 2.f, deep = w->deep = hide ? 0.020f : w->kind == BUCKLER ? 0.007f : 0.016f, t = hide ? 0.0026f : 0.0022f;
    if (IS(rim, "none")) return;
    ArmBody *b = arm_of(o, hide ? "Strap" : w->trim);
    b->held = 0.5f;
    ring(w, b, V2S(v2(deep, -h + 0.0002f), v2(deep, -h - t * 0.7f), v2(deep - 0.0016f, -h - t), v2(0.004f, -h - t * 1.1f), v2(0.0005f, -h - t * 0.8f), v2(-t, -h * 0.5f), v2(-t, h * 0.5f), v2(0.0005f, h + t * 0.8f), v2(0.004f, h + t * 1.1f), v2(deep - 0.0016f, h + t), v2(deep, h + t * 0.7f), v2(deep, h - 0.0002f)), SOFT(6));
    if (fine > 0) ring(w, arm_of(o, "Brass"), V2S(v2(deep + 0.0016f, -h + 0.0002f), v2(deep + 0.0010f, -h - t * 0.9f), v2(deep - 0.0014f, -h - t * 1.7f), v2(deep - 0.0038f, -h - t * 1.0f)), SOFT(7));
    // Its nails.
    #define STEP(i) hypotf(X(w->edge.p[((i) + 1) % n]) - X(w->edge.p[i]), Y(w->edge.p[((i) + 1) % n]) - Y(w->edge.p[i]))
    float gap = hide ? 0.040f : 0.075f, length = -0.f, so = 0.f, r = fine == 2 ? 0.0046f : 0.0036f;
    for (size_t i = 0; i < n; i++) length += STEP(i);
    size_t many = most_of(spot(length / gap), 8); Floats far = FLOATS(n, i, ({ float was = so; so += STEP(i); was; }));
    if (w->kind != BUCKLER || fine > 0) for (size_t k = 0; k < many; k++) {
        float want = length * ((float)k + 0.5f) / (float)many; size_t i = 0;
        while (i < n && far.p[i] < want) i++;
        i = few(i, 1, n) - 1;
        V2 q = mix2(w->edge.p[i], w->edge.p[(i + 1) % n], withinf((want - far.p[i]) / mostf(STEP(i), 1e-9f), 0.f, 1.f)); V3 out = around(w, i); float x = X(q) - X(out) * deep * 0.52f, z = Y(q) - Z(out) * deep * 0.52f;
        arm_dome(arm_of(o, !hide && fine > 0 ? "Steel" : "Iron"), v3(x, back(w, x, z) - t, z), v3(0.f, -1.f, 0.f), r, r * 0.62f, arm_many(a, 10, 6));
    }
    #undef STEP
}

static void bossed(const Shield *w) {
    ArmMake *o = w->o; Mem *m = o->m; const RArm *a = w->a; int fine = w->fine; float mid = w->mid, y = back(w, 0.f, mid), r = w->boss, flange = r * (w->kind == BUCKLER ? 1.18f : 1.42f), high = r * (w->kind == TOWER ? 0.74f : 0.66f); size_t c = arm_many(a, 48, 16), s = arm_many(a, 16, 6), in = arm_many(a, 8, 4);
    V3 before = v3(0.f, -1.f, 0.f);
    // It lies on the boards however they bow.
    #define LIFT(x, z) (back(w, x, mid + (z)) - y)
    #define ON(q, i) float g = (float)(i) / (float)c * FTAU, x = (q) * cosf(g), z = (q) * sinf(g)
    V2s prof = V2S(v2(flange, 0.0004f), v2(flange, 0.0018f), v2(flange - 0.0012f, 0.0026f), v2(r * 1.06f, 0.0028f), v2(r * 1.0f, 0.0042f));
    for (size_t i = 1; i <= s; i++) { float t = FPI / 2.f * ((float)i / (float)s); PUSH(m, prof, v2(r * powf(cosf(t), 0.80f), 0.0042f + high * powf(sinf(t), 1.25f))); }
    Rows rows = ROWS(prof.n, j, LINE(c, i, ({ float q = j == prof.n - 1 ? 0.0004f : X(prof.p[j]); ON(q, i); float k = ease((q - r * 0.9f) / (r * 0.3f)); v3(x, y - Y(prof.p[j]) + LIFT(x, z) * k, mid + z); })));
    ArmBody *b = arm_of(o, fine == 2 ? "Brass" : w->steel ? "Steel" : fine == 0 ? "Iron" : "Steel");
    b->rub = 0.2f;
    PATCH(b, rows, true, BY_ANGLE, STRIPED, p, v3(X(p), -0.6f * r, Z(p) - mid));
    b->rub = 0.f;
    if (w->hole > 0.f) {
        // Its inside, where the fist is.
        rows = ROWS(in + 1, j, ({ float t = FPI / 2.f * (float)j / (float)in, q = j == in ? 0.0004f : r * 0.965f * powf(mostf(cosf(t), 0.f), 0.80f), d = (high - 0.0020f) * powf(sinf(t), 1.25f); LINE(c, i, ({ ON(q, i); v3(x, y - d + LIFT(x, z) * (j == 0 ? 1.f : 0.f), mid + z); })); }));
        PATCH(arm_of(o, "Iron"), rows, true, SOFT(0), STRIPED, p, v3(-X(p), 0.6f * r, mid - Z(p)));
    }
    int many = w->kind == BUCKLER ? 8 : 10;
    for (int i = 0; i < many; i++) { float g = ((float)i + 0.5f) / (float)many * FTAU, q = (r + flange) / 2.f, x = q * cosf(g), z = q * sinf(g); arm_dome(arm_of(o, fine == 2 ? "Steel" : w->trim), v3(x, y - 0.0026f + LIFT(x, z), mid + z), before, 0.0040f, 0.0027f, arm_many(a, 12, 6)); }
    float tip = y - 0.0042f - high;
    if (w->kind == BUCKLER || fine == 1) arm_turned(arm_of(o, fine == 0 ? "Steel" : "Brass"), v3(0.f, tip + 0.002f, mid), before, AXIS_Z, THE(V2s, v2(r * 0.24f, 0.f), v2(r * 0.25f, 0.002f), v2(r * 0.17f, 0.006f), v2(r * 0.10f, 0.013f), v2(r * 0.12f, 0.017f), v2(0.f, 0.026f)), arm_many(a, 20, 8), 1.f, BY_ANGLE);
    else if (fine == 2) {
        arm_turned(arm_of(o, "Steel"), v3(0.f, tip + 0.004f, mid), before, AXIS_Z, THE(V2s, v2(r * 0.36f, 0.f), v2(r * 0.36f, 0.003f), v2(r * 0.30f, 0.0050f), v2(r * 0.25f, 0.0048f)), arm_many(a, 28, 10), 1.f, SOFT(0));
        arm_gem(arm_of(o, "Gem"), v3(0.f, tip - 0.0004f, mid), before, v2(r * 0.25f, r * 0.25f), r * 0.17f, true);
    }
    // Rings beaten into its plate.
    if (w->steel && w->kind == BUCKLER) FOR(float, q, 0.60f, 0.80f) SWEEP(arm_of(o, fine == 0 ? "Steel" : "Brass"), LINE(c + 1, i, ({ float g = (float)i / (float)c * FTAU, x = w->wide / 2.f * q * cosf(g), z = w->tall / 2.f * q * sinf(g); v3(x, back(w, x, z) - 0.0002f, z); })), AXIS_Y, k, SOFT(0), false, arm_oval(m, 0.0016f, 0.0030f, 1.f, 8));
    #undef ON
    #undef LIFT
}

/// How far from its middle its edge is that way.
static float reach(const Shield *w, float dx, float dz) {
    float far = 0.f;
    for (size_t i = 0; i < w->n; i++) {
        V2 e = w->edge.p[i], f = w->edge.p[(i + 1) % w->n]; float px = X(e), pz = Y(e) - w->mid, x = X(f) - px, z = Y(f) - w->mid - pz, det = dx * z - dz * x;
        if (fabsf(det) < 1e-9f) continue;
        float s = (px * z - pz * x) / det, u = (px * dz - pz * dx) / det;
        if (s > 0.f && u >= -0.001f && u <= 1.001f) far = mostf(far, s);
    }
    return far;
}
/// Bars of metal across a rich or a great one.
static void barred(const Shield *w) {
    ArmMake *o = w->o; Mem *m = o->m; const RArm *a = w->a; int fine = w->fine; float mid = w->mid, t = 0.0022f, hole = w->boss > 0.005f ? w->boss * 1.30f : 0.f; size_t steps = arm_many(a, 20, 8); V3 before = v3(0.f, -1.f, 0.f); bool round = w->kind == ROUND;
    static const float ACROSS[7][2] = {{-1.f, 0.f}, {-1.f, 0.7f}, {-0.86f, 1.f}, {0.f, 1.15f}, {0.86f, 1.f}, {1.f, 0.7f}, {1.f, 0.f}};
    for (int i = 0; i < 4; i++) {
        static const float WAYS[4][2] = {{1.f, 0.f}, {-1.f, 0.f}, {0.f, 1.f}, {0.f, -1.f}}; float g = (float)i / 4.f * FTAU, dx = round ? roundf(cosf(g)) : WAYS[i][0], dz = round ? roundf(sinf(g)) : WAYS[i][1], ex = -dz, ez = dx;
        // On under the rim, pressed flat there; broader to its end, like a cross on a banner.
        float l = reach(w, dx, dz) - 0.004f;
        Rows rows = ROWS(steps + 1, j, ({ float s = mix(hole, l, (float)j / (float)steps), b = 0.030f / 2.f * mix(0.8f, 1.25f, ease(s / l)) * (round ? 0.7f : 1.f); LINE(7, f, ({ float q = ACROSS[f][0], h = ACROSS[f][1], x = dx * s + ex * b * q, z = mid + dz * s + ez * b * q; v3(x, back(w, x, z) - t * h * (s > l - w->deep - 0.004f ? 0.5f : 1.f) + (h == 0.f ? 0.0004f : 0.f), z); })); }));
        PATCH(arm_of(o, w->trim), rows, false, BY_ANGLE, FLATLY(AXIS_X, AXIS_Z), p, before);
        l -= w->deep;
        size_t many = most_of(spot((l - hole) / 0.07f), 1);
        for (size_t j = 0; j < many; j++) { float s = mix(hole, l, ((float)j + 0.5f) / (float)many), x = dx * s, z = mid + dz * s; arm_dome(arm_of(o, fine == 2 ? "Steel" : "Iron"), v3(x, back(w, x, z) - t * 1.1f, z), before, 0.0050f, 0.0036f, arm_many(a, 10, 6)); }
    }
    if (w->boss >= 0.005f) return;
    // Where they cross.
    float y = back(w, 0.f, mid) - t;
    arm_turned(arm_of(o, w->trim), v3(0.f, y + 0.002f, mid), before, AXIS_Z, THE(V2s, v2(0.040f, 0.f), v2(0.040f, 0.0024f), v2(0.036f, 0.0040f), v2(0.029f, 0.0042f), v2(0.026f, 0.0062f), v2(0.020f, 0.0064f)), arm_many(a, 36, 12), 1.f, BY_ANGLE);
    if (fine == 2) arm_gem(arm_of(o, "Gem"), v3(0.f, y - 0.0030f, mid), before, v2(0.0195f, 0.0195f), 0.0110f, true); else arm_dome(arm_of(o, "Steel"), v3(0.f, y - 0.0030f, mid), before, 0.020f, 0.010f, arm_many(a, 24, 10));
}

/// A bar for the fist.
static void gripped(const Shield *w) {
    ArmMake *o = w->o; Mem *m = o->m; const RArm *a = w->a; bool round = w->kind == ROUND; float mid = w->mid, l = round ? w->wide * 0.36f : leastf(w->boss * 1.9f, w->wide * 0.42f);
    // How far its middle is off the boards: a fist's room, then down on the battens of a round one, then on the boards.
    float batten = round ? 0.24f * w->tall / l : 2.f;
    #define OFF(k_) ({ float g_ = fabsf(k_), low_ = g_ < batten ? (batten < 1.5f ? 0.0175f : 0.0095f) : mix(0.0175f, 0.0080f, ease((g_ - batten - 0.03f) / (0.97f - batten))); mix(low_, 0.036f, 1.f - ease((g_ - 0.30f) / 0.30f)); })
    ArmBody *g = arm_of(o, "Wood");
    g->held = 0.6f;
    SWEEP(g, EACH_OF(V3s, k, arm_steps(m, -1.f, 1.f, 28), ({ float s = l * k; round ? v3(0.f, behind(w, 0.f, s) + OFF(k), s) : v3(s, behind(w, s, mid) + OFF(k), mid); })), round ? AXIS_X : AXIS_Z, k, SOFT(0), true, ({ float e = ease((fabsf(k * 2.f - 1.f) - 0.30f) / 0.3f); arm_oval(m, mix(0.0145f, 0.0200f, e), mix(0.0135f, 0.0085f, e), mix(1.f, 0.6f, e), arm_many(a, 18, 8)); }));
    FOR(float, s, round ? -0.93f : -0.90f, round ? -batten : -0.66f, round ? batten : 0.66f, round ? 0.93f : 0.90f) { float q = l * s, y = OFF(s) + 0.0082f; arm_dome(arm_of(o, "Iron"), round ? v3(0.f, behind(w, 0.f, q) + y, q) : v3(q, behind(w, q, mid) + y, mid), AXIS_Y, 0.0042f, 0.0028f, arm_many(a, 10, 6)); }
    #undef OFF
    // Two battens that keep the boards together.
    if (round) FOR(float, z, -0.24f, 0.24f) {
        float far = sqrtf(mostf(0.5f * 0.5f - z * z, 0.f)) * 0.86f * w->wide, up = z * w->tall;
        SWEEP(g, EACH_OF(V3s, k, arm_steps(m, -1.f, 1.f, 16), ({ float x = far * k; v3(x, behind(w, x, up) + 0.004f, up); })), AXIS_Z, k, BY_ANGLE, true, arm_boxed(m, 0.0170f, 0.0055f, 0.0018f));
        FOR(float, k, -0.85f, -0.42f, 0.f, 0.42f, 0.85f) { float x = far * k; arm_dome(arm_of(o, "Iron"), v3(x, behind(w, x, up) + 0.0095f, up), AXIS_Y, 0.0044f, 0.0026f, arm_many(a, 10, 6)); }
    }
    arm_point(o, "grip_l", ROOT, v3(0.f, behind(w, 0.f, mid) + 0.036f, mid), round ? NO_AXIS : v3(0.f, 90.f, 0.f));
}

static float drawn_to(float c, float p) { return signum(c) * powf(fabsf(c), p); }
/// Two straps for the arm. The forearm lies level: a broad strap near the elbow, and one for the fist, rolled round so that it can be held.
static void strapped(const Shield *w) {
    ArmMake *o = w->o; Mem *m = o->m; const RArm *a = w->a; float wide_ = w->wide, mid = w->mid, flat = 0.0024f; ArmBody *s = arm_of(o, "Strap");
    for (int i = 0; i < 2; i++) {
        bool held = i == 1; float x = held ? -wide_ * 0.17f : wide_ * 0.17f, broad = held ? 0.0095f : 0.021f, high = held ? 0.094f : 0.146f, r = held ? 0.056f : 0.068f;
        #define ON(z, y) v3(x, behind(w, x, mid + (z)) + (y), mid + (z))
        V3s l = V3S(ON(r + 0.034f, flat), ON(r + 0.022f, flat), ON(r + 0.010f, flat), ON(r + 0.003f, flat * 1.3f));
        APPEND(l, EACH_OF(V3s, k, arm_steps(m, 0.06f, 0.94f, arm_many(a, 22, 8)), ({ float g = FPI * k, z = r * signum(cosf(g)) * powf(fabsf(cosf(g)), 0.80f); ON(z, flat + (high - flat) * powf(sinf(g), 0.72f)); })));
        APPEND(l, V3S(ON(-r - 0.003f, flat * 1.3f), ON(-r - 0.010f, flat), ON(-r - 0.022f, flat), ON(-r - 0.034f, flat)));
        #undef ON
        float whole = -0.f;
        for (size_t j = 1; j < l.n; j++) whole += len(sub(l.p[j], l.p[j - 1]));
        s->held = 0.6f;
        // Flat where it is nailed; the fist's own is round between.
        SWEEP(s, l, AXIS_X, k, SOFT(0), true, ({ float end = (leastf(k, 1.f - k) * whole - 0.034f) / 0.022f, q = held ? ease(end) : 0.f; arm_oval(m, mix(held ? 0.0130f : broad, 0.0078f, q), mix(0.0019f, 0.0062f, q), mix(0.30f, 0.95f, q), arm_many(a, 20, 10)); }));
        SIDES(z) {
            float y = z * (r + 0.020f); V3 p = v3(x, behind(w, x, mid + y) + flat + 0.0018f, mid + y);
            FOR(float, d, held ? 0.f : -0.0115f, 0.0115f) if (!held || d == 0.f) arm_turned(arm_of(o, w->trim), v3(X(p) + d, Y(p) - 0.0006f, Z(p)), AXIS_Y, AXIS_Z, THE(V2s, v2(0.0066f, 0.f), v2(0.0066f, 0.0008f), v2(0.0040f, 0.0012f), v2(0.0038f, 0.0024f), v2(0.0024f, 0.0036f), v2(0.f, 0.0038f)), arm_many(a, 18, 8), 1.f, SOFT(0));
        }
        if (held) continue;
        // Its buckle, on the outer side.
        size_t j = l.n * 2 / 5; V3 t = unit(sub(AT(l, j + 1), AT(l, j - 1))), out = unit(cross(AXIS_X, t));
        if (Y(out) < 0.f) out = mul(out, -1.f);
        V3 at = add(l.p[j], mul(out, 0.0034f)); ArmBody *b = arm_of(o, w->trim);
        #define Q(x, y) add(at, add(v3(x, 0.f, 0.f), mul(t, y)))
        ROD(b, V3S(Q(-0.024f, -0.011f), Q(0.024f, -0.011f), Q(0.0252f, -0.0095f), Q(0.0252f, 0.0095f), Q(0.024f, 0.011f), Q(-0.024f, 0.011f), Q(-0.0252f, 0.0095f), Q(-0.0252f, -0.0095f), Q(-0.024f, -0.011f)), 8, k, 0.0019f);
        ROD(b, V3S(Q(0.f, 0.011f), add(Q(0.f, -0.013f), mul(out, 0.0010f))), 7, k, 0.0016f);
        #undef Q
    }
    // A pad for the arm.
    #define PAD(i, q, lift, less) ({ float g = (float)(i) / 24.f * FTAU, x = wide_ * 0.23f * drawn_to(cosf(g), 0.6f) * (q), z = mid + 0.055f * drawn_to(sinf(g), 0.6f) * (q); v3(x, behind(w, x, z) + (lift) - (less), z); })
    Rows pad = EACH_OF(Rows, k, arm_steps(m, 0.f, 1.f, 8), LINE(24, i, PAD(i, 1.f - k, 0.0110f * ease(k * 5.f), 0.0004f)));
    PATCH(s, pad, true, SOFT(0), FLATLY(v3(-1.f, 0.f, 0.f), AXIS_Z), p, AXIS_Y);
    SWEEP(s, LINE(25, i, PAD(i, 1.f, 0.0016f, 0.f)), AXIS_Y, k, SOFT(0), false, arm_oval(m, 0.0026f, 0.0026f, 1.f, 7));
    #undef PAD
    arm_point(o, "grip_l", ROOT, v3(-wide_ * 0.17f, behind(w, -wide_ * 0.17f, mid) + 0.094f, mid), NO_AXIS);
    arm_point(o, "forearm_l", ROOT, v3(wide_ * 0.17f, behind(w, wide_ * 0.17f, mid) + 0.100f, mid), v3(0.f, 90.f, 0.f));
}

static void make(const RArm *a, ArmMake *o) {
    Sort kind = (Sort)WHICH(a->kind, "round", "heater", "kite", "tower", "buckler"); int fine = arm_fine(a); float tall = arm_n(a, "tall");
    Shield w = {.a = a, .o = o, .kind = kind, .fine = fine, .steel = IS(arm_w(a, "face"), "steel"), .dish = kind == ROUND || kind == BUCKLER, .wide = arm_n(a, "wide"), .tall = tall, .bow = arm_n(a, "bow"), .thick = arm_n(a, "thick"), .boss = arm_n(a, "boss"),
        .mid = kind == KITE ? tall * 0.14f : kind == HEATER ? tall * 0.07f : 0.f, .trim = fine == 0 ? "Iron" : "Brass"};
    w.n = arm_many(a, w.dish ? 88 : 112, 24) / 4 * 4;
    w.edge = outline(o->m, kind, w.wide, w.tall, w.n);
    // Where a fist goes behind a boss the boards are cut away, or no hand could close on the bar.
    w.hole = w.boss > 0.045f && kind != KITE ? w.boss * 0.93f : 0.f;
    boards(&w);
    rimmed(&w, arm_w(a, "rim"));
    if (w.boss > 0.005f) bossed(&w);
    if ((!w.steel && (fine > 0 || kind == TOWER) && kind != ROUND) || (kind == ROUND && fine == 2)) barred(&w);
    if (w.boss > 0.005f && kind != KITE) gripped(&w); else strapped(&w);
}
