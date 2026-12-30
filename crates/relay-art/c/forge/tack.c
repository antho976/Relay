// Saddles and packs. Everything is drawn on the animal's own back: a place is so far along it and so far round it from the ridge, by the skin, and
// so far off that. So the same saddle lies on a horse, on an ox and between the humps of a camel.
#include "forge/in.h"
#include "forge/tack.h"

const char *const TACK_KIND[TACK_KINDS] = {"riding", "war", "pack"};
// The last is what hangs stiff from the saddle: stirrup leathers, the straps of the bags.
const char *const TACK_MATS[TACK_PARTS] = {"Leather", "Blanket", "Trim", "Strap", "Metal", "Thread", "Wood", "Canvas", "Strap"};
enum { P_LEATHER, P_BLANKET, P_TRIM, P_GIRTH, P_METAL, P_THREAD, P_WOOD, P_BAG, P_HANGS };

static bool packed(const RSaddle *s) { return IS(s->kind, "pack"); }
bool tack_soft(uint8_t part) { return part == P_BLANKET || part == P_TRIM || part == P_GIRTH; }
bool tack_has(const RSaddle *s, uint8_t part) {
    switch (part) {
        case P_LEATHER: return !packed(s);
        case P_WOOD: return packed(s);
        case P_BAG: return packed(s) && s->bags;
        case P_HANGS: return packed(s) ? s->bags : s->stirrups;
        default: return part < TACK_PARTS;
    }
}

// ---- the back
/// `on`: the skin of the left half, evened, by rows along it and angles round it; `far`: how far round each is, by the skin, from the ridge.
typedef struct { const TackBack *b; V3 on[TACK_LONG][TACK_ROUND + 1]; float far[TACK_LONG][TACK_ROUND + 1]; } Back;
static void back_of(const TackBack *b, Back *o) {
    float r[TACK_LONG][TACK_ROUND + 1], was[TACK_LONG][TACK_ROUND + 1];
    o->b = b;
    copy(&r[0][0], &b->r[0][0], sizeof r);
    // Leather and wool lie over what is small, a clump of fleece or a rib.
    for (int again = 0; again < 3; again++) {
        copy(&was[0][0], &r[0][0], sizeof r);
        for (int i = 0; i < TACK_LONG; i++) for (int j = 0; j <= TACK_ROUND; j++) {
            const float *a = was[i ? i - 1 : 0], *c = was[i + 1 < TACK_LONG ? i + 1 : i], *own = was[i];
            const float even = (own[j] * 2.f + a[j] + c[j] + own[j ? j - 1 : 1] + own[j < TACK_ROUND ? j + 1 : j - 1]) / 6.f;
            r[i][j] = mostf(even, 0.55f * even + 0.45f * own[j]);
        }
    }
    for (int i = 0; i < TACK_LONG; i++) {
        float far = 0.f;
        for (int j = 0; j <= TACK_ROUND; j++) {
            const float a = FPI * (float)j / (float)TACK_ROUND;
            o->on[i][j] = v3(j == TACK_ROUND ? 0.f : sinf(a) * r[i][j], b->y0 + b->step * (float)i, b->mid[i] + cosf(a) * r[i][j]);
            if (j) far += len(sub(o->on[i][j], o->on[i][j - 1]));
            o->far[i][j] = far;
        }
    }
}
static V3 row_at(const Back *b, int i, float s) {
    int j = 1;
    while (j < TACK_ROUND && b->far[i][j] < s) j++;
    const float x = withinf((s - b->far[i][j - 1]) / mostf(b->far[i][j] - b->far[i][j - 1], 1e-6f), 0.f, 1.f);
    return lerp(b->on[i][j - 1], b->on[i][j], x);
}
static float rows_at(const Back *b, float y, int *i) { const float x = withinf((y - b->b->y0) / b->b->step, 0.f, (float)TACK_LONG - 1.001f); *i = (int)x; return x - (float)*i; }
static float half_round(const Back *b, float y) { int i; (void)rows_at(b, y, &i); return b->far[i][TACK_ROUND]; }
/// The skin so far along and so far round, to its left above nought and to its right below.
static V3 skin_at(const Back *b, float y, float s) {
    int i;
    const float x = rows_at(b, y, &i), half = half_round(b, y), side = s < 0.f ? -1.f : 1.f;
    float a = fabsf(s);
    // Past the middle of the belly it goes up the other side.
    const bool over = a > half;
    if (over) a = mostf(2.f * half - a, 0.f);
    V3 p = lerp(row_at(b, i, a), row_at(b, i + 1, a), x);
    X(p) *= over ? -side : side;
    Y(p) = y;
    return p;
}
/// That, `off` from the skin, and the way out there.
static Out at(const Back *b, float y, float s, float off) {
    const float e = 0.012f;
    const V3 along = sub(skin_at(b, y + e, s), skin_at(b, y - e, s)), round_ = sub(skin_at(b, y, s + e), skin_at(b, y, s - e)), n = unit(cross(round_, along)), p = skin_at(b, y, s);
    return (Out){add(p, mul(n, off)), n};
}
static float top_at(const Back *b, float y) { return Z(skin_at(b, y, 0.f)); }

/// Where along the back it lies: between two humps, on one, or where the back is most level near a hand behind the withers.
static float middle(const Back *b, float half, bool *hump) {
    const float from = b->b->y0 + half, to = b->b->y0 + b->b->step * (TACK_LONG - 1) - half, usual = from + (to - from) * 0.30f;
    enum { N = 48 };
    float z[N + 1], best = usual, most = 0.f;
    *hump = false;
    if (to <= from) return (from + to) / 2.f;
    for (int i = 0; i <= N; i++) z[i] = top_at(b, from + (to - from) * (float)i / (float)N);
    for (int i = 1; i < N; i++) {
        float l = z[i], r = z[i];
        for (int j = 0; j < i; j++) l = mostf(l, z[j]);
        for (int j = i + 1; j <= N; j++) r = mostf(r, z[j]);
        const float deep = leastf(l, r) - z[i];
        if (deep > most) { most = deep; best = from + (to - from) * (float)i / (float)N; }
    }
    if (most > 0.07f * b->b->high) return best;
    // One hump: it stands well over both ends of the line between them.
    most = 0.f;
    for (int i = 1; i < N; i++) { const float x = (float)i / (float)N, up = z[i] - (z[0] + (z[N] - z[0]) * x); if (up > most) { most = up; best = from + (to - from) * x; } }
    if (most > 0.11f * b->b->high) { *hump = true; return best; }
    most = 1e9f;
    // Not so far back that it would lie on the haunches, which go with every step.
    for (int i = 0; i <= N * 5 / 9; i++) {
        const float y = from + (to - from) * (float)i / (float)N;
        float lo = 1e9f, hi = -1e9f;
        for (int j = -4; j <= 4; j++) { const float t = top_at(b, y + 0.62f * half * (float)j / 4.f); lo = leastf(lo, t); hi = mostf(hi, t); }
        const float cost = hi - lo + 0.14f * fabsf(y - usual);
        if (cost < most) { most = cost; best = y; }
    }
    return best;
}
/// On a hump it lies on pads that fill the slopes before and behind: the back between two places as a line drawn tight over it goes.
static void padded(Back *b, float from, float to) {
    const float y0 = b->b->y0, step = b->b->step;
    const int a = (int)withinf(ceilf((from - y0) / step), 0.f, (float)TACK_LONG - 1.f), c = (int)withinf(floorf((to - y0) / step), 0.f, (float)TACK_LONG - 1.f);
    for (int j = 0; j <= TACK_ROUND; j++) {
        const float w = FPI * (float)j / (float)TACK_ROUND, share = 1.f - eased((w - 0.9f) / 0.7f);
        if (share <= 0.f) break;
        float far[TACK_LONG];
        for (int i = a; i <= c; i++) far[i] = len(v3(X(b->on[i][j]), 0.f, Z(b->on[i][j]) - b->b->mid[a]));
        for (int i = a; i <= c; i++) {
            float over = far[i];
            for (int l = a; l < i; l++) for (int r = i + 1; r <= c; r++) over = mostf(over, far[l] + (far[r] - far[l]) * (float)(i - l) / (float)(r - l));
            const float by = (over - far[i]) * share;
            b->on[i][j] = add(b->on[i][j], v3(j == TACK_ROUND ? 0.f : sinf(w) * by, 0.f, cosf(w) * by));
        }
    }
    for (int i = a; i <= c; i++) for (int j = 1; j <= TACK_ROUND; j++) b->far[i][j] = b->far[i][j - 1] + len(sub(b->on[i][j], b->on[i][j - 1]));
}

// ---- what everything is measured by
/// `k`: its size; `at`: its middle; `half`: half its length; `level`: how high the tree under the seat lies; `seat`: how high one sits.
typedef struct { const RSaddle *s; const Back *b; float k, at, half, level, seat; } Tack;
static float broad(const Back *b, float y) { float x = 0.f; int i; (void)rows_at(b, y, &i); for (int j = 0; j <= TACK_ROUND; j++) x = mostf(x, X(b->on[i][j])); return x; }
/// How much lower the ridge is there than under its middle: what hangs from it hangs that much less far, so that its edge is level.
static float hangs_less(const Tack *t, float y) { return 0.92f * withinf(top_at(t->b, t->at) - top_at(t->b, y), -0.12f * t->k, 0.30f * t->k); }
static float blanket_long(const Tack *t) { return leastf(t->half * (packed(t->s) ? 1.10f : 1.30f), 0.485f * t->b->b->step * (TACK_LONG - 1)); }
static float blanket_low(const Tack *t) { return leastf((packed(t->s) ? 0.44f : 0.52f) * t->k, 0.62f * half_round(t->b, t->at)); }
static const char *tack_of(Mem *m, const RSaddle *s, Back *b, Tack *o) {
    const TackBack *t = b->b;
    const float whole = t->step * (float)(TACK_LONG - 1);
    // A pack is as large as who carries it can bear, a saddle as large as who sits in it: on a back a little short for that, as a goat's, a smaller one, for one who is small.
    const float k = s->size.is ? (float)s->size.v : packed(s) ? leastf(withinf(broad(b, t->y0 + 0.45f * whole) / 0.27f, 0.12f, 1.60f), 0.96f * whole / 0.62f) : whole < 0.5156f && whole > 0.35f ? 0.96f * whole / 0.5f : 1.f;
    if (packed(s) && !s->size.is && k < 0.32f) return "it is too small to bear a pack: a larger beast, height= more, or size= for one no larger than a toy";
    *o = (Tack){.s = s, .b = b, .k = k, .half = (packed(s) ? 0.31f : 0.25f) * k};
    if (2.f * o->half > 0.97f * whole) return solid_why(m, "a %.*s saddle %.2f m long does not fit on a back of %.2f m: a smaller one, size=%.2f, or a larger beast", (int)s->kind.n, s->kind.p, (double)(2.f * o->half), (double)whole, floor(0.97 * (double)(whole * k / (2.f * o->half)) * 20.) / 20.);
    bool hump;
    o->at = middle(b, blanket_long(o), &hump);
    if (hump) padded(b, o->at - 1.04f * blanket_long(o), o->at + 1.04f * blanket_long(o));
    o->level = -1e9f;
    for (int i = -4; i <= 4; i++) o->level = mostf(o->level, top_at(b, o->at + 0.62f * o->half * (float)i / 4.f));
    o->seat = o->level + 0.050f * k;
    return NULL;
}
#define UNDER 0.016f                     /* how far off the skin leather lies: on its blanket */
static float foot_down(const Tack *t) { return mostf(t->seat - 0.76f * t->k, 0.10f); }
/// Beside the widest there is of it above the foot.
static float foot_out(const Tack *t) {
    float x = 0.f;
    int i;
    (void)rows_at(t->b, t->at - 0.06f * t->k, &i);
    for (int j = 0; j <= TACK_ROUND; j++) if (Z(t->b->on[i][j]) > foot_down(t) - 0.05f) x = mostf(x, X(t->b->on[i][j]));
    return x + 0.040f + 0.025f * t->k;
}
static TackSpots spots(const Tack *t) {
    TackSpots o = {.seat = v3(0.f, t->at + 0.02f * t->k, t->seat), .at = t->at, .size = t->k, .has_feet = !packed(t->s) && t->s->stirrups};
    SIDES(d) o.foot[d < 0.f] = v3(d * foot_out(t), t->at - 0.06f * t->k, foot_down(t));
    return o;
}

// ---- a sheet laid on it
/// Closed all round: its upper side as the expression `up` says at a row and a column of it, its under side as `low` does.
#define SHEET(k, rows_, cols_, i, j, up, low) do { Mem *m = (k)->m; Rows r_ = {0}, s_ = {0}; \
    for (int i = 0; i <= (rows_); i++) { V3s a_ = {0}, b_ = {0}; for (int j = 0; j <= (cols_); j++) { PUSH(m, a_, (up)); PUSH(m, b_, (low)); } PUSH(m, r_, a_); PUSH(m, s_, b_); } sheet_closed(k, r_, s_); } while (0)
static void sheet_closed(Loft *k, Rows up, Rows low) {
    Mem *m = k->m;
    Rows rings = {0};
    for (size_t i = 0; i < up.n; i++) {
        V3s r = {0};
        APPEND(r, up.p[i]);
        for (size_t j = low.p[i].n; j-- > 0;) PUSH(m, r, AT(low.p[i], j));
        PUSH(m, rings, r);
    }
    loft_rings(k, rings, true, false, PLAIN);
    for (int e = 0; e < 2; e++) { const V3s a = AT(up, e ? up.n - 1 : 0), b = AT(low, e ? low.n - 1 : 0); loft_rings(k, e ? THE(Rows, a, b) : THE(Rows, b, a), false, false, PLAIN); }
}
/// A square from -1 to 1 with its corners rounded off: the place in it of a place of the plain one.
static V2 rounded(float u, float v, float by) { const float a = fabsf(u), b = fabsf(v), x = powi(a * b, 6) * by; return v2(u * (1.f - x), v * (1.f - x)); }

static void blanket(const Tack *t, Loft o[TACK_PARTS]) {
    const Back *b = t->b;
    Mem *m = o[0].m;
    const float long_ = blanket_long(t), low = blanket_low(t), thick = 0.008f;
    enum { N = 34, W = 56 };
    #define PLACE(i, j, off) ({ const V2 q_ = rounded((float)(i) / (float)N * 2.f - 1.f, (float)(j) / (float)W * 2.f - 1.f, 0.10f); ({ const float y_ = t->at + 0.02f * t->k + q_.c[0] * long_; at(b, y_, q_.c[1] * mostf(low - hangs_less(t, y_), 0.3f * low), off).p; }); })
    // It lies a little loose: thick wool, that gives in waves toward its edge.
    #define WAVY(i, j) (0.0035f * sq((float)(j) / (float)W * 2.f - 1.f) * (1.f + sinf((float)(i) * 0.9f + 1.3f * sinf((float)(j) * 0.35f))))
    SHEET(&o[P_BLANKET], N, W, i, j, PLACE(i, j, 0.0075f + thick + WAVY(i, j)), PLACE(i, j, 0.0075f + WAVY(i, j)));
    // Bound all round, and a stripe across each end.
    V3s edge = {0};
    for (int j = 0; j < W; j++) PUSH(m, edge, PLACE(0, j, 0.0075f + thick / 2.f + WAVY(0, j)));
    for (int i = 0; i < N; i++) PUSH(m, edge, PLACE(i, W, 0.0075f + thick / 2.f + WAVY(i, W)));
    for (int j = W; j > 0; j--) PUSH(m, edge, PLACE(N, j, 0.0075f + thick / 2.f + WAVY(N, j)));
    for (int i = N; i > 0; i--) PUSH(m, edge, PLACE(i, 0, 0.0075f + thick / 2.f + WAVY(i, 0)));
    loft_hoop(&o[P_TRIM], edge, AXIS_Z, join_wire(m, thick * 0.72f, 8), SMOOTH);
    SIDES(d) {
        const float mid = d * 0.86f;
        const Outs l = MANY_OF(Outs, W * 2 + 1, j, ({ const V2 q = rounded(mid, ((float)j / (float)W - 1.f) * 0.965f, 0.10f); at(b, t->at + 0.02f * t->k + q.c[0] * long_, q.c[1] * mostf(low - hangs_less(t, t->at + 0.02f * t->k + q.c[0] * long_), 0.3f * low) * 0.985f, 0.0075f + thick + 0.0014f + WAVY((mid + 1.f) / 2.f * (float)N, (float)j / 2.f)); }));
        BAND(&o[P_TRIM], LINE(l.n, i, l.p[i].p), LINE(l.n, i, l.p[i].n), 0.0016f, true, u, (void)u, 0.030f * t->k);
    }
    #undef PLACE
    #undef WAVY
}
/// A strap from its left flap under the belly to its right one, with a buckle on the left.
static void girth(const Tack *t, float y, float from, float wide, Loft o[TACK_PARTS]) {
    Mem *m = o[0].m;
    const float whole = 2.f * half_round(t->b, y);
    enum { N = 90 };
    const Outs l = MANY_OF(Outs, N + 1, i, at(t->b, y, from + (whole - 2.f * from) * (float)i / (float)N, 0.007f));
    const Strap s = {.line = LINE(l.n, i, l.p[i].p), .up = LINE(l.n, i, l.p[i].n), .wide = wide, .thick = 0.0052f, .every = withinf(wide * 0.28f, 0.008f, 0.020f), .has_buckle = true, .sewn = true, .buckle = 0.14f};
    join_strap(&s, &o[P_GIRTH], &o[P_METAL], &o[P_THREAD]);
}
static float girth_at(const Tack *t, float y) { return withinf(y, t->b->b->behind, mostf(t->b->b->legs, t->b->b->behind)); }
/// The first strap round it and the second, that a pack alone has; `wide` 0: it has none.
typedef struct { float y, from, wide; } Girth;
static Girth girth_of(const Tack *t, int nth) {
    const float k = t->k;
    if (!packed(t->s)) {
        const float y = girth_at(t, t->at - 0.09f * k);
        return (Girth){y, leastf(0.40f * k, 0.42f * half_round(t->b, y)), nth ? 0.f : 0.075f * leastf(k, 1.2f)};
    }
    const float first = girth_at(t, t->at - 0.64f * t->half), last = girth_at(t, t->at + 0.64f * t->half), y = nth ? last : first;
    return (Girth){y, leastf(0.32f * k, 0.55f * half_round(t->b, y)), nth ? last - first > 0.12f * k ? 0.045f * k : 0.f : 0.055f * k};
}
static void girths(const Tack *t, Loft o[TACK_PARTS]) { for (int i = 0; i < 2; i++) { const Girth g = girth_of(t, i); if (g.wide > 0.f) girth(t, g.y, g.from, g.wide, o); } }

// ---- to ride
/// How high leather stands over the tree at a place of the seat: its dip, the pommel before it and the cantle behind.
static float seat_up(const Tack *t, float u, float v) {
    const bool war = IS(t->s->kind, "war");
    const float before = eased((-u - 0.42f) / 0.56f), behind = eased((u - 0.30f) / 0.66f), across = 1.f - 0.30f * sq(v);
    // It is broad behind and narrow before, and falls off to its sides.
    return t->k * ((0.050f + (war ? 0.150f : 0.075f) * before + (war ? 0.185f : 0.085f) * behind) * across - 0.030f * powi(fabsf(v), 3));
}
static float seat_wide(const Tack *t, float u) {
    const float x = withinf((u + 1.f) / 2.f, 0.f, 1.f);
    return t->k * (0.105f + 0.085f * eased((x - 0.30f) / 0.55f) + 0.030f * sq(mostf(1.f - x * 3.2f, 0.f))) * sqrtf(mostf(1.f - powi(u, 8) * 0.55f, 0.f));
}
/// Out from the skin as far as leather lies there, and up from the tree by the ridge.
static V3 seat_at(const Tack *t, float u, float v, float up) {
    const float y = t->at + u * t->half, w = seat_wide(t, u), rises = 1.f - powi(fabsf(v), 4);
    const Out o = at(t->b, y, v * w, UNDER + 0.007f);
    const float tree = mostf(t->level - top_at(t->b, y), 0.f);
    return add(o.p, add(v3(0.f, 0.f, (tree + up) * rises), mul(o.n, 0.004f * t->k * (1.f - rises))));
}
/// A flap that hangs down its side: how far along the back it reaches at each height, before and behind.
static Out flap_place(const Tack *t, float side, float u, float v, float low, float wide, float off) {
    const float k = t->k, x = (v + 1.f) / 2.f, cut = sqrtf(mostf(1.f - powi(mostf((x - 0.72f) / 0.28f, 0.f), 3) * 0.80f, 0.f));
    const float front = -wide * (0.92f + 0.30f * sinf(FPI * leastf(x * 1.05f, 1.f))) * cut, back = wide * (0.86f - 0.16f * x) * cut;
    const float y = t->at - 0.035f * k + (u < 0.f ? -u * front : u * back);
    return at(t->b, y, side * (0.05f * k + x * mostf(low - 0.05f * k - hangs_less(t, y), 0.3f * low)), off);
}
static void riding(const Tack *t, Loft o[TACK_PARTS]) {
    Mem *m = o[0].m;
    const float k = t->k;
    enum { N = 40, W = 30, F = 26, H = 34 };
    Loft *hide = &o[P_LEATHER];
    // ---- two flaps a side, the small one over the large one
    const float lows[2] = {leastf(0.50f * k, 0.60f * half_round(t->b, t->at)), leastf(0.30f * k, 0.44f * half_round(t->b, t->at))}, wides[2] = {0.205f * k, 0.175f * k};
    SIDES(d) for (int f = 0; f < 2; f++) {
        const float low = lows[f], wide = wides[f], off = UNDER + (f ? 0.0068f : 0.f), thick = 0.0052f;
        #define P(i, j, h) flap_place(t, d, ((float)(j) / (float)F * 2.f - 1.f) * d, (float)(i) / (float)H * 2.f - 1.f, low, wide, off + (h)).p
        SHEET(hide, H, F, i, j, P(i, j, thick), P(i, j, 0.f));
        #undef P
        // Sewn along its edge.
        const Outs e = MANY_OF(Outs, 121, i, ({
            const float a = (float)i / 120.f, in = 0.95f;
            const V2 q = a < 0.4f ? v2(-in, -0.6f + a / 0.4f * 1.55f) : a < 0.6f ? v2(-in + (a - 0.4f) / 0.2f * 2.f * in, 0.95f) : v2(in, 0.95f - (a - 0.6f) / 0.4f * 1.55f);
            flap_place(t, d, q.c[0], q.c[1], low, wide, off + thick); }));
        join_dashes(&o[P_THREAD], LINE(e.n, i, e.p[i].p), LINE(e.n, i, e.p[i].n), 0.0090f, 0.0009f, 130);
    }
    // ---- the seat, the pommel and the cantle in one
    SHEET(hide, N, W, i, j, seat_at(t, (float)i / (float)N * 2.f - 1.f, (float)j / (float)W * 2.f - 1.f, seat_up(t, (float)i / (float)N * 2.f - 1.f, (float)j / (float)W * 2.f - 1.f)),
        seat_at(t, (float)i / (float)N * 2.f - 1.f, (float)j / (float)W * 2.f - 1.f, -0.002f));
    // Piped along the ridges of pommel and cantle, with studs where it is nailed to the tree.
    SIDES(e) {
        const float u = e * 0.985f;
        const V3s l = LINE(41, j, ({ const float v = ((float)j / 20.f - 1.f) * 0.97f; seat_at(t, u, v, seat_up(t, u, v)); }));
        BAR(hide, l, 10, x, (void)x, 0.0065f * k);
        SIDES(d) {
            const float at_ = e * 0.80f, v = d * 0.80f, h = seat_up(t, at_, v);
            const V3 p = seat_at(t, at_, v, h), q = seat_at(t, at_, v * 0.96f, seat_up(t, at_, v * 0.96f)), r = seat_at(t, at_ + 0.03f, v, seat_up(t, at_ + 0.03f, v));
            const V3 n = unit(cross(sub(r, p), sub(p, q)));
            join_rivet(&o[P_METAL], p, dot(n, v3(d, 0.f, 0.5f)) < 0.f ? neg(n) : n, 0.0075f * k, true);
        }
    }
    girths(t, o);
    if (!t->s->stirrups) return;
    // ---- a stirrup a side: down over the flap as far as that goes out, and then straight
    const TackSpots at_ = spots(t);
    SIDES(d) {
        const V3 foot = at_.foot[d < 0.f];
        const float ys = Y(foot), eye = Z(foot) + 0.155f * k, wide = 0.030f * k;
        V3s line = {0}, up = {0};
        for (int i = 0; i <= 60; i++) {
            const Out p = at(t->b, ys, d * (0.13f * k + 0.012f * (float)i), UNDER + (i ? 0.0165f : 0.0105f));
            if (Z(p.p) < eye + 0.02f) break;
            PUSH(m, line, p.p);
            PUSH(m, up, p.n);
            if (fabsf(X(p.p)) > fabsf(X(foot)) - 0.022f || fabsf(Z(p.n)) < 0.05f || Z(p.n) < 0.f) break;
        }
        if (line.n < 2) continue;
        PUSH(m, line, v3(X(foot), ys, eye));
        PUSH(m, up, v3(d, 0.f, 0.f));
        const V3s smooth = loft_even(m, line, 60);
        const Strap s = {.line = smooth, .up = LINE(60, i, ({ const V3 w = unit(sub(smooth.p[least_of(i + 1, 59)], smooth.p[i ? i - 1 : 0])); unit(cross(v3(0.f, d, 0.f), w)); })), .wide = wide, .thick = 0.0042f, .every = withinf(wide * 0.28f, 0.008f, 0.020f), .has_buckle = true, .sewn = true, .buckle = 0.30f};
        join_strap(&s, &o[P_HANGS], &o[P_METAL], &o[P_THREAD]);
        // The iron: an arch with an eye over it and a tread a foot stands on.
        const float half = 0.062f * k, high = 0.128f * k, r = 0.0052f * k;
        const V3s arch = loft_curve(m, LINE(15, i, ({ const float a = FPI * (float)i / 14.f; v3(X(foot) + cosf(a) * half * (1.f + 0.10f * sinf(a)), ys, Z(foot) + powf(mostf(sinf(a), 0.f), 0.72f) * high); })), 4);
        BAR(&o[P_METAL], arch, 12, x, (void)x, r * (0.95f + 0.45f * sq(2.f * x - 1.f)));
        join_ring(&o[P_METAL], v3(X(foot), ys, Z(foot) + high + 0.012f * k), AXIS_X, 0.016f * k, r * 0.72f);
        SHEET(&o[P_METAL], 10, 14, i, j, ({ const V2 q = rounded((float)i / 5.f - 1.f, (float)j / 7.f - 1.f, 0.22f); v3(X(foot) + q.c[1] * half * 1.06f, ys + q.c[0] * 0.024f * k, Z(foot) + 0.0035f * k); }),
            ({ const V2 q = rounded((float)i / 5.f - 1.f, (float)j / 7.f - 1.f, 0.22f); v3(X(foot) + q.c[1] * half * 1.06f, ys + q.c[0] * 0.024f * k, Z(foot) - 0.0075f * k); }));
    }
}

// ---- to carry
/// A bag against its side: its back flat, its front full, lower and fuller below. u along, v up, from -1 to 1.
static V3 bag_at(V3 c, float side, V3 half, float u, float v, float out) {
    const float full = powf(mostf(1.f - powi(fabsf(u), 5), 0.f), 0.45f) * powf(mostf(1.f - powi(fabsf(v), 5), 0.f), 0.45f), sag = 1.f + 0.20f * (0.4f - v) * out;
    const V2 q = rounded(u, v, 0.16f);
    return v3(X(c) + side * (out > 0.f ? X(half) * full * sag * (1.f + 0.035f * sinf(5.f * u + 3.f * v)) : 0.f), Y(c) + q.c[0] * Y(half) * (1.f + 0.03f * (0.3f - v)), Z(c) + q.c[1] * Z(half));
}
static void roll(Loft *to, V3 c, float long_, float r, float steep) {
    Mem *m = to->m;
    // Blankets rolled up, ends and all: the turns show in each end.
    enum { N = 30, A = 40 };
    Rows rings = ROWS(N + 1, i, ({
        const float x = (float)i / (float)N * 2.f - 1.f, by = 1.f - 0.05f * powi(fabsf(x), 10) + 0.012f * sinf(x * 11.f);
        LINE(A, j, ({ const float a = (float)j / (float)A * FTAU, q = r * by * (1.f + 0.02f * sinf(3.f * a + x * 2.f)); add(c, v3(sinf(a) * q, x * long_ / 2.f, cosf(a) * q * 0.94f + steep * x * long_ / 2.f)); })); }));
    loft_rings(to, rings, true, false, PLAIN);
    SIDES(e) {
        const V3 mid = add(c, v3(0.f, e * long_ / 2.f, steep * e * long_ / 2.f));
        loft_cap(to, rings.p[e < 0.f ? 0 : N], v3(0.f, e, 0.f), PLAIN);
        const V3s turns = LINE(110, j, ({ const float a = (float)j / 109.f, w = a * FTAU * 4.2f, q = r * (0.10f + 0.84f * a); add(mid, v3(sinf(w) * q, e * 0.002f, cosf(w) * q * 0.94f)); }));
        BAR(to, turns, 7, x, (void)x, r * 0.062f);
    }
}
static void pack(const Tack *t, Loft o[TACK_PARTS]) {
    Mem *m = o[0].m;
    const Back *b = t->b;
    const float k = t->k, board = 0.150f * k, ends[2] = {t->at - 0.64f * t->half, t->at + 0.64f * t->half}, up[2] = {top_at(b, ends[0]) + 0.105f * k, top_at(b, ends[1]) + 0.105f * k}, slope = up[1] - up[0],
        over_[2] = {up[0] + 0.6f * mostf(slope, 0.f), up[1] + 0.6f * mostf(-slope, 0.f)};      // the lower end stands higher, so that the load lies near level
    Loft *wood = &o[P_WOOD];
    // ---- two boards a side along the ribs, and two pairs of staves that cross over the ridge
    SIDES(d) for (int two = 0; two < 2; two++) {
        const float s = d * (board + 0.115f * k * (float)two);
        enum { N = 24, W = 8 };
        #define P(i, j, h) ({ const V2 q_ = rounded((float)(i) / (float)N * 2.f - 1.f, (float)(j) / (float)W * 2.f - 1.f, 0.10f); at(b, t->at + q_.c[0] * t->half * 0.90f, s + d * q_.c[1] * 0.040f * k, UNDER + 0.004f + (h)).p; })
        SHEET(wood, N, W, i, j, P(i, d > 0.f ? j : W - j, 0.016f * k), P(i, d > 0.f ? j : W - j, 0.f));
        #undef P
    }
    for (int e = 0; e < 2; e++) SIDES(d) {
        const float y = ends[e] + d * 0.013f * k;
        const Out low = at(b, y, d * (board + 0.145f * k), UNDER + 0.030f * k), mid = at(b, y, d * board * 0.80f, UNDER + 0.034f * k);
        const V3 over = v3(0.f, y, mostf(over_[e], Z(mid.p) + 0.03f * k)), tip = v3(-d * 0.075f * k, y, Z(over) + 0.085f * k);
        const V3s l = loft_even(m, loft_curve(m, V3S(low.p, mid.p, over, tip), 8), 26);
        BAND(wood, l, LINE(l.n, i, ({ const V3 w = unit(sub(l.p[least_of(i + 1, l.n - 1)], l.p[i ? i - 1 : 0])); unit(cross(v3(0.f, d, 0.f), w)); })), 0.022f * k, true, x, (void)x, 0.046f * k * (1.f - 0.25f * x));
        join_rivet(&o[P_METAL], add(low.p, mul(low.n, 0.011f * k)), low.n, 0.0060f * k, true);
    }
    girths(t, o);
    if (!t->s->bags) return;
    // ---- a bag a side, hung from the staves
    float out = 0.f;
    for (int i = -6; i <= 6; i++) out = mostf(out, broad(b, t->at + (float)i / 6.f * 0.86f * t->half));
    const V3 half = v3(0.205f * k, 0.80f * t->half, 0.205f * k);
    const float top = Z(at(b, t->at, board, 0.f).p) - 0.015f * k;
    SIDES(d) {
        const V3 c = v3(d * (out + 0.022f), t->at, top - Z(half));
        enum { N = 30, W = 26 };
        #define P(i, j, h) bag_at(c, d, half, (float)(d > 0.f ? (i) : N - (i)) / (float)N * 2.f - 1.f, (float)(j) / (float)W * 2.f - 1.f, h)
        SHEET(&o[P_BAG], N, W, i, j, P(i, W - j, 1.f), P(i, W - j, 0.f));
        #undef P
        // Its lid: over the top from behind and a third of the way down, and two straps round all of it that hang on the staves.
        #define F(u, v, off) ({ const float u_ = (u), v_ = (v); const V3 p_ = bag_at(c, d, half, u_, v_, 1.f), a_ = bag_at(c, d, half, u_ + 0.02f, v_, 1.f), b_ = bag_at(c, d, half, u_, v_ + 0.02f, 1.f); \
            V3 n_ = unit(cross(sub(a_, p_), sub(b_, p_))); if (dot(n_, v3(d, 0.f, 0.f)) < 0.f) n_ = neg(n_); (Out){add(p_, mul(n_, off)), n_}; })
        enum { L = 14 };
        SHEET(&o[P_BAG], N, L, i, j, F(((float)(d > 0.f ? i : N - i) / (float)N * 2.f - 1.f) * 0.955f, 0.955f - 0.72f * (float)j / (float)L * (1.f - 0.10f * sq((float)i / (float)N * 2.f - 1.f)), 0.0075f).p,
            F(((float)(d > 0.f ? i : N - i) / (float)N * 2.f - 1.f) * 0.955f, 0.955f - 0.72f * (float)j / (float)L * (1.f - 0.10f * sq((float)i / (float)N * 2.f - 1.f)), 0.0015f).p);
        SIDES(e) {
            const float u = e * 0.50f, y = Y(c) + u * Y(half);
            const Out from = at(b, y, d * board, UNDER + 0.026f * k);
            V3s l = {0}, up = {0};
            PUSH(m, l, from.p);
            PUSH(m, up, from.n);
            for (int i = 0; i <= 36; i++) { const Out p = F(u, i <= 30 ? 0.94f - 1.86f * (float)i / 30.f : -0.92f - 0.074f * (float)(i - 30) / 6.f, 0.0085f - 0.0060f * eased((float)i - 35.f)); PUSH(m, l, p.p); PUSH(m, up, p.n); }
            const Strap s = {.line = l, .up = up, .wide = 0.034f * k, .thick = 0.0042f, .every = 0.010f * k, .has_buckle = true, .sewn = true, .buckle = 0.56f};
            join_strap(&s, &o[P_HANGS], &o[P_METAL], &o[P_THREAD]);
        }
        #undef F
    }
    // ---- a roll over the top, in the crook of the staves
    const float r = 0.088f * k;
    const float steep = (over_[1] - over_[0]) / (ends[1] - ends[0]);
    const V3 c = v3(0.f, t->at, mostf((over_[0] + over_[1]) / 2.f, top_at(b, t->at) + 0.10f * k) + 0.030f * k + r);
    roll(&o[P_BLANKET], c, 2.05f * t->half, r, steep);
    SIDES(e) {
        const float y = t->at + e * 0.36f * t->half;
        const V3s l = LINE(41, i, ({ const float a = (float)i / 40.f * FTAU; add(v3(0.f, y, Z(c) + steep * (y - t->at)), v3(sinf(a) * (r * 1.02f + 0.002f), 0.f, cosf(a) * (r * 0.965f + 0.002f))); }));
        const Strap s = {.line = l, .up = LINE(41, i, unit(sub(l.p[i], v3(0.f, y, Z(c) + steep * (y - t->at))))), .wide = 0.026f * k, .thick = 0.0036f, .every = 0.009f * k, .has_buckle = true, .sewn = false, .buckle = 0.18f};
        join_strap(&s, &o[P_HANGS], &o[P_METAL], &o[P_THREAD]);
    }
}

// ---- what hair lies flat under
typedef struct { Back b; Tack t; } Lies;
const RSaddle *tack_of_shape(const RShape *s) { return s->is == SHAPE_SOLID && s->solid->is == SOLID_MODEL && s->solid->model->is == OP_SADDLE ? s->solid->model->saddle : NULL; }
const char *tack_lies(Mem *m, const RSaddle *s, const TackBack *of, const void **out) {
    size_t cap = 0;
    Lies *l = mem_grow(m, NULL, &cap, 1, sizeof *l);
    back_of(of, &l->b);
    *out = l;
    return tack_of(m, s, &l->b, &l->t);
}
float tack_covers(const void *of, V3 p) {
    const Tack *t = &((const Lies *)of)->t;
    const Back *b = t->b;
    const float y = Y(p);
    if (y < b->b->y0 || y > b->b->y0 + b->b->step * (TACK_LONG - 1)) return 0.f;
    int i;
    (void)rows_at(b, y, &i);
    const float up = Z(p) - b->b->mid[i], a = withinf(atan2f(fabsf(X(p)), up) / FPI * (float)TACK_ROUND, 0.f, (float)TACK_ROUND - 0.001f);
    const int j = (int)a;
    // A leg or a tail is far under or beside it.
    if (len(v3(X(p), 0.f, up)) > b->b->r[i][j] + 0.06f) return 0.f;
    const float s = b->far[i][j] + (b->far[i][j + 1] - b->far[i][j]) * (a - (float)j), edge = 0.012f;
    #define IN(at_, half_) eased(((half_) - fabsf(at_)) / edge + 0.5f)
    // Along the ridge longer hair stands, and falls over it from before and behind.
    float o = IN(y - t->at - 0.02f * t->k, blanket_long(t) - edge + 0.05f * eased(1.6f - s / 0.05f)) * IN(s, mostf(blanket_low(t) - hangs_less(t, y), 0.3f * blanket_low(t)) - edge);
    for (int g = 0; g < 2; g++) { const Girth w = girth_of(t, g); if (w.wide > 0.f && s > w.from) o = mostf(o, IN(y - w.y, w.wide / 2.f)); }
    if (packed(t->s) && t->s->bags) o = mostf(o, IN(y - t->at, 0.74f * t->half) * eased((s - 0.12f * t->k) / edge) * IN(s, 0.55f * t->k));
    #undef IN
    return o;
}

const char *tack_fits(Mem *m, const RSaddle *s, const TackBack *of, TackSpots *out) {
    Back b;
    Tack t;
    back_of(of, &b);
    const char *why = tack_of(m, s, &b, &t);
    if (!why) *out = spots(&t);
    return why;
}
const char *tack_make(Mem *m, const RSaddle *s, const TackBack *of, unsigned threads, Mesh *out) {
    Back b;
    Tack t;
    Loft all[TACK_PARTS];
    if (s->part >= TACK_PARTS) return "a saddle has no such part";
    back_of(of, &b);
    const char *why = tack_of(m, s, &b, &t);
    if (why) return why;
    for (int i = 0; i < TACK_PARTS; i++) all[i] = loft_new(m);
    blanket(&t, all);
    if (packed(s)) pack(&t, all); else riding(&t, all);
    if (loft_none(&all[s->part])) return solid_why(m, "a %.*s saddle like this has no %s", (int)s->kind.n, s->kind.p, TACK_MATS[s->part]);
    *out = loft_mesh(&all[s->part], threads);
    return NULL;
}
