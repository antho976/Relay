// src/forge/blade.rs in C: swords and knives, and the scabbards they stand in.
#include "forge/in.h"

bool blade_sword(Text name, RSword *out) {
    static const struct { const char *names[3]; double wide[3]; const char *section; double t[4]; const char *guard; double g[3]; const char *wrap, *pommel; double knob; } OF[] = {
        {{"arming", "sword", "knight"}, {0.78, 0.052, 0.0056}, "fuller", {0.62, 0.085, 0.62, 0.}, "cross", {0.185, 0.008, 0.098}, "leather", "wheel", 0.0265},
        {{"longsword", "bastard", ""}, {0.92, 0.05, 0.0062}, "diamond", {0.52, 0.10, 0., 0.}, "flared", {0.225, 0.012, 0.205}, "wire", "pear", 0.022},
        {{"greatsword", "zweihander", "claymore"}, {1.18, 0.056, 0.0068}, "fuller", {0.62, 0.11, 0.34, 0.}, "ring", {0.33, 0.02, 0.33}, "leather", "pear", 0.026},
        {{"falchion", "cleaver", ""}, {0.70, 0.058, 0.0054}, "single", {1.22, 0.13, 0.7, 0.03}, "cross", {0.165, 0.01, 0.10}, "leather", "wheel", 0.025},
        {{"sabre", "saber", "cutlass"}, {0.82, 0.034, 0.0064}, "single", {0.8, 0.13, 0.78, 0.085}, "flared", {0.14, 0.004, 0.11}, "wire", "cap", 0.02},
        {{"rapier", "smallsword", ""}, {1.02, 0.023, 0.0056}, "diamond", {0.42, 0.07, 0., 0.}, "ring", {0.21, 0.004, 0.088}, "wire", "ball", 0.0205},
        {{"dagger", "knife", "dirk"}, {0.30, 0.034, 0.0062}, "hollow", {0.5, 0.06, 0., 0.}, "cross", {0.105, 0.006, 0.092}, "wire", "disc", 0.021},
        {{"seax", "machete", ""}, {0.42, 0.040, 0.0052}, "single", {0.98, 0.10, 0.5, 0.}, "none", {0.05, 0., 0.11}, "wood", "cap", 0.017}};
    for (size_t i = 0; i < COUNT(OF); i++) for (int k = 0; k < 3; k++) if (OF[i].names[k][0] && IS(name, OF[i].names[k])) {
        *out = (RSword){.long_ = OF[i].wide[0], .wide = OF[i].wide[1], .thick = OF[i].wide[2], .section = recipe_words(OF[i].section), .taper = OF[i].t[0], .point = OF[i].t[1], .fuller = OF[i].t[2], .curve = OF[i].t[3], .ground = 0.0042,
            .guard = recipe_words(OF[i].guard), .across = OF[i].g[0], .lean = OF[i].g[1], .grip = OF[i].g[2], .wrap = recipe_words(OF[i].wrap), .pommel = recipe_words(OF[i].pommel), .knob = OF[i].knob};
        return true;
    }
    return false;
}

static bool single(const RSword *s) { return IS(s->section, "single"); }

/// Half its breadth to each side at a place along it: to the back and to the edge.
static V2 half_at(const RSword *s, float z) {
    float all = (float)s->long_, w = (float)s->wide / 2.f, point = (float)s->point, taper = (float)s->taper;
    float k = withinf(z / (all - point), 0.f, 1.f);
    float body = w * (1.f + (taper - 1.f) * (taper > 1.f ? k * k * k : powf(k, 1.25f)));
    float u = withinf((z - (all - point)) / point, 0.f, 1.f);
    // Its back runs on and is clipped; its edge sweeps up to it.
    if (single(s)) return v2(body * (1.f - 0.42f * powf(u, 1.3f)), body * (1.58f * (1.f - powf(u, 2.2f)) - 0.58f));
    float bow = mostf(1.f - powf(u, 1.85f), 0.f);          // two bows that meet in the point, not a round end
    return v2(body * bow, body * bow);
}

static float thick_at(const RSword *s, float z) {
    float k = withinf(z / (float)s->long_, 0.f, 1.f), u = withinf((z - (float)(s->long_ - s->point)) / (float)s->point, 0.f, 1.f);
    return (float)s->thick * (1.f - 0.42f * k) * (1.f - 0.72f * cube(u));
}

float blade_bow(const RSword *s, float z) { return -(float)s->curve * sq(mostf(z / (float)s->long_, 0.f)); }

/// Its section at a place as places across (-1 its back, 1 its edge) and half thicknesses there.
static V2s section_at(Mem *m, const RSword *s, float z) {
    V2 h = half_at(s, z); float a = X(h), b = Y(h), t = thick_at(s, z) / 2.f;
    const float land = 0.00009f; const int steps = 9;
    float g = leastf((float)s->ground, single(s) ? (a + b) * 0.3f : b * 0.55f), full = (float)s->fuller * (float)s->long_;
    // The groove runs out in a round end, and begins under the guard.
    #define DEEP(half) (s->fuller <= 0. ? 0.f : eased((full - z) / ((half) * 2.6f)))
    V2s p = {0};
    if (single(s)) {
        // A flat back, a groove under it, then the long flat that is ground to the edge.
        float all = a + b, k = DEEP(all * 0.16f);
        #define AT_X(x) (-a + all * (x))
        PUSH(m, p, v2(AT_X(0.f), t * 0.93f)); PUSH(m, p, v2(AT_X(0.012f), t)); PUSH(m, p, v2(AT_X(0.07f), t * 1.0f));
        for (int i = 0; i <= steps; i++) { float x = (float)i / (float)steps; PUSH(m, p, v2(AT_X(0.09f + 0.33f * x), t * (0.985f - 0.02f * x) - k * t * 0.62f * sqrtf(mostf(1.f - sq(x * 2.f - 1.f), 0.f)))); }
        PUSH(m, p, v2(AT_X(0.45f), t * 0.95f));
        float e = 1.f - g / mostf(all, 1e-6f);
        for (int i = 1; i <= 4; i++) { float x = (float)i / 4.f; PUSH(m, p, v2(AT_X(0.45f + (e - 0.45f) * x), t * (0.95f - 0.55f * x))); }
        PUSH(m, p, v2(AT_X(1.f), land));
        #undef AT_X
        return p;
    }
    int is = WHICH(s->section, "hollow", "lens", "diamond", "fuller");
    float e = b - g, edge = (is == 0 ? 0.30f : is == 1 ? 0.42f : is == 2 ? 0.36f : 0.44f) * t;
    V2s q = {0};
    if (is == 3) {
        float f = leastf(b * 0.36f, 0.0095f), k = DEEP(f);
        for (int i = 0; i <= steps; i++) { float x = (float)i / (float)steps; PUSH(m, q, v2(f * x, t - k * t * 0.58f * sqrtf(mostf(1.f - x * x, 0.f)))); }
        for (int i = 1; i <= 5; i++) { float x = (float)i / 5.f; PUSH(m, q, v2(f + (e - f) * x, t + (edge - t) * powf(x, 1.35f))); }
    } else if (is == 0) {
        PUSH(m, q, v2(0.f, t));
        float r = leastf(0.0009f, b * 0.1f);
        for (int i = 0; i <= 7; i++) { float x = (float)i / 7.f, l = t * 0.9f + (edge - t * 0.9f) * x; PUSH(m, q, v2(r + (e - r) * x, l - t * 0.30f * sinf(FPI * powf(x, 0.8f)))); }
    } else if (is == 1) for (int i = 0; i <= 8; i++) { float x = (float)i / 8.f; PUSH(m, q, v2(e * x, t + (edge - t) * x * x)); }
    else for (int i = 0; i <= 4; i++) { float x = (float)i / 4.f; PUSH(m, q, v2(e * x, t + (edge - t) * x)); }
    PUSH(m, q, v2(b, land));
    for (size_t i = q.n; i-- > 1;) PUSH(m, p, v2(-X(q.p[i]) * a / mostf(b, 1e-9f), Y(q.p[i])));
    APPEND(p, q);
    return p;
    #undef DEEP
}

/// Some of the rings, of each its places from one to another.
static Rows part_of(Mem *m, Rows r, size_t from, size_t to, size_t a, size_t b) { return ROWS(to + 1 - from, i, PART(AT(r, from + i), a, b + 1)); }

/// Its blade alone, from `from` metres below the guard.
static void blade_alone(const RSword *s, Loft *out, float from) {
    Mem *m = out->m;
    float all = (float)s->long_, point = (float)s->point, body = all - point, full = (float)s->fuller * all;
    Floats z = {0}; PUSH(m, z, -from); PUSH(m, z, 0.f);
    size_t n = spot(ceilf(body / (s->curve != 0. ? 0.012f : 0.03f)));
    for (size_t i = 1; i <= n; i++) PUSH(m, z, body * (float)i / (float)n);
    // Closer where its groove ends and where it comes to its point.
    if (s->fuller > 0.) for (int i = 0; i <= 16; i++) { float x = full - 0.045f * (1.f - (float)i / 16.f); if (x > 0.01f && x < body) PUSH(m, z, x); }
    for (int i = 1; i <= 22; i++) { float x = (float)i / 22.f; PUSH(m, z, body + point * (1.f - powf(1.f - x, 1.6f)) * 0.9992f); }
    loft_sort(z);
    size_t kept = 1;
    for (size_t i = 1; i < z.n; i++) if (!(fabsf(z.p[i] - z.p[kept - 1]) < 0.0006f)) z.p[kept++] = z.p[i];
    z.n = kept;
    Faces2 sections = MANY_OF(Faces2, z.n, i, section_at(m, s, mostf(z.p[i], 0.f)));
    // All of it runs to one point.
    V2s end = LAST(sections); size_t wide = AT(sections, 0).n; float last = 0.f;
    for (size_t i = 0; i < end.n; i++) last = last + X(end.p[i]);
    last = last / (float)wide;
    PUSH(m, z, all);
    PUSH(m, sections, LINE2(wide, i, v2(last, 0.f)));
    #define PLACE(z, x, y) v3((x) + blade_bow(s, mostf(z, 0.f)), y, z)
    // Two flats an ornament may fit, each turned the way it looks.
    SIDES(side) {
        Rows rings = ROWS(z.n, i, ({ V2s q = sections.p[i]; LINE(q.n, j, ({ V2 o = q.p[side < 0.f ? j : q.n - 1 - j]; PLACE(z.p[i], X(o), Y(o) * side); })); }));
        size_t many = wide, deep = (many - 1) / 2;
        // What is put on a blade with a groove goes down the groove, and ends where that ends: the flats beside it are ground.
        if (IS(s->section, "fuller") && s->fuller > 0.) {
            size_t a = deep - 9, b = deep + 9, to = 0;
            for (size_t i = z.n; i-- > 0;) if (z.p[i] <= full + 1e-6f) { to = i; break; }
            loft_rings(out, part_of(m, rings, 0, to, 0, a), false, false, HARD);
            loft_rings(out, part_of(m, rings, 0, to, a, b), false, true, SMOOTH);
            loft_rings(out, part_of(m, rings, 0, to, b, many - 1), false, false, HARD);
            loft_rings(out, part_of(m, rings, to, z.n - 1, 0, many - 1), false, false, HARD);
        } else loft_rings(out, rings, false, true, HARD);
    }
    // Its edge, and its back.
    for (int e = 1; e >= 0; e--) {
        Rows rings = ROWS(z.n, i, ({ V2s o = sections.p[i]; V2 q = o.p[e ? o.n - 1 : 0]; V3 a = PLACE(z.p[i], X(q), -Y(q)), b = PLACE(z.p[i], X(q), Y(q)); e ? V3S(a, b) : V3S(b, a); }));
        out->rub = 0.6f;
        loft_rings(out, rings, false, false, HARD);
        out->rub = 0.f;
    }
    #undef PLACE
}

V3 blade_oval(const RSword *s, float z) { V2 h = half_at(s, z); return v3((X(h) + Y(h)) / 2.f, thick_at(s, z) / 2.f, blade_bow(s, z) + (Y(h) - X(h)) / 2.f); }

/// What a guard's bar is at one place: how far along, how far past the body, and how much of its section is left.
typedef struct { float w, t, q, lean, deep; bool flared; Floats beads; } Bar;

static V3s bar_ring(Mem *m, const Bar *o, float s, V3 at) {
    float d = X(at), past = Y(at), left = Z(at), q = o->q, lean = o->lean, k = leastf(d / q, 1.f);
    // Both run into the bar with no kink the light would show.
    float mid = cube(1.f - sq(leastf(d / (o->w * 1.9f + 0.006f), 1.f))), end = o->flared ? powi(k, 5) : 0.f, bead = -0.f;
    for (size_t i = 0; i < o->beads.n; i++) { float u = fabsf(d - o->beads.p[i]); bead += expf(-sq(u / 0.0011f)) - 0.55f * expf(-sq((u - 0.0023f) / 0.0009f)); }
    bead = bead * 0.0008f;
    float up = (0.0044f + 0.0034f * mid + 0.0056f * end + 0.0010f * (1.f - k) + bead) * left;
    float out = ((0.0050f + 0.0011f * (1.f - k)) * (1.f - 0.22f * end) + (o->t + 0.0006f) * mid + bead) * left;
    float turn = atanf(3.f * lean * k * k / q), a = turn * s;
    V3 c = v3(s * (d + past * cosf(turn)), 0.f, -o->deep / 2.f + lean * k * k * k + past * sinf(turn));
    // From its edge to its ridge; at the block, where the blade goes in, and at its very end it is nearly square.
    static const float OF[6][3] = {{0.36f, 0.76f, 1.f}, {0.70f, 0.93f, 0.82f}, {0.725f, 0.965f, 0.62f}, {0.775f, 0.985f, 0.40f}, {0.865f, 0.997f, 0.19f}, {0.985f, 1.f, 0.035f}};
    V2 side[6];
    for (int i = 0; i < 6; i++) side[i] = v2((OF[i][0] + (OF[i][1] - OF[i][0]) * leastf(mostf(mid, (1.f - left) * 1.3f), 1.f)) * out, OF[i][2] * up);
    V3s ring = {0};
    static const float QUARTER[4][2] = {{1.f, -1.f}, {1.f, 1.f}, {-1.f, 1.f}, {-1.f, -1.f}};
    for (int r = 0; r < 4; r++) for (int i = 0; i < 6; i++) {
        V2 p = side[r % 2 ? 5 - i : i]; float y = X(p) * QUARTER[r][0], z = Y(p) * QUARTER[r][1];
        PUSH(m, ring, v3(X(c) - z * sinf(a), y + Y(c), Z(c) + z * cosf(a)));
    }
    return ring;
}

/// A forged bar: a block at the blade, from there a ridge along each face between two hollows, a filed bead where it leaves the block,
/// and ends that are rounded over. No face of it is flat, so none of it lights up all at once.
static void cross_guard(const RSword *s, Loft *steel, Loft *trim, float w, float t, float deep) {
    Mem *m = steel->m;
    bool flared = IS(s->guard, "flared");
    float q = (float)s->across / 2.f, lean = (float)s->lean, round = flared ? 0.0042f : 0.0012f, body = q - round;
    Bar o = {w, t, q, lean, deep, flared, {0}};
    PUSH(m, o.beads, leastf(w + 0.0075f, body * 0.6f));
    if (flared) PUSH(m, o.beads, body - leastf(body * 0.2f, 0.017f));
    Floats from = {0}, all = {0};
    for (size_t i = 0; i <= spot(ceilf(body / 0.0032f)); i++) PUSH(m, all, (float)i / ceilf(body / 0.0032f) * body);
    EACH(float, b, o.beads) for (int i = -9; i <= 9; i++) PUSH(m, all, b + (float)i * 0.0005f);
    for (size_t i = 0; i < all.n; i++) if (all.p[i] >= 0.f && all.p[i] <= body) PUSH(m, from, all.p[i]);
    loft_sort(from);
    V3s half = {0};
    for (size_t i = 0; i < from.n; i++) if (!half.n || !(fabsf(from.p[i] - X(LAST(half))) < 0.00022f)) PUSH(m, half, v3(from.p[i], 0.f, 1.f));
    for (int i = 1; i <= 7; i++) { float a = FPI / 2.f * (float)i / 7.4f; PUSH(m, half, v3(body, round * sinf(a), powf(cosf(a), flared ? 0.62f : 0.4f))); }
    Rows rings = {0};
    for (size_t i = half.n; i-- > 1;) PUSH(m, rings, bar_ring(m, &o, -1.f, half.p[i]));
    for (size_t i = 0; i < half.n; i++) PUSH(m, rings, bar_ring(m, &o, 1.f, half.p[i]));
    // Its two faces are each a panel by itself, for one who engraves it; what lies between them is not looked at.
    size_t h = AT(rings, 0).n / 2;
    for (int e = 0; e < 4; e++) {
        size_t a = (size_t[]){0, h - 1, h, 2 * h - 1}[e], b = (size_t[]){h - 1, h, 2 * h - 1, 2 * h}[e];
        loft_rings(steel, ROWS(rings.n, j, ({ V3s r = rings.p[j]; LINE(b + 1 - a, i, AT(r, (a + i) % r.n)); })), false, e % 2 == 0, PLAIN);
    }
    loft_cap(steel, rings.p[0], v3(-1.f, 0.f, 0.f), PLAIN);
    loft_cap(steel, LAST(rings), AXIS_X, PLAIN);
    // Its ends: a ball on a collar, or no more than that.
    if (!flared) SIDES(e) {
        float a = atanf(3.f * lean / q) * e, r = 0.0071f;
        V3 up = v3(e * cosf(a), 0.f, e * sinf(a)), at = v3(e * q, 0.f, -deep / 2.f + lean);
        V2s prof = V2S(v2(0.0046f, -0.0022f), v2(0.0060f, -0.0016f), v2(0.0064f, -0.0004f), v2(0.0060f, 0.0008f), v2(0.0044f, 0.0014f));
        for (int i = 0; i <= 9; i++) { float b = 0.62f + (FPI - 0.62f) * (float)i / 9.f; PUSH(m, prof, v2(i == 9 ? 0.f : r * sinf(b), 0.0014f + r * 0.81f - r * cosf(b))); }
        loft_turned(trim, at, up, AXIS_Y, prof, 28, 1.f, PLAIN);
    }
    // A side ring that keeps the fingers.
    if (IS(s->guard, "ring")) SIDES(e) {
        float r = mostf(w + 0.009f, 0.021f);
        BAR(steel, LINE(29, i, ({ float a = FPI * (float)i / 28.f; v3(r * cosf(a), e * (0.004f + r * 0.92f * sinf(a)), -deep / 2.f); })), 14, k, 0.0026f + 0.0016f * sinf(FPI * k));
    }
    // Where the blade goes in: a lip round it.
    V3s lip = LINE(40, i, ({ float a = (float)i / 40.f * FTAU, s1 = sinf(a), c = cosf(a); v3((w + 0.0012f) * signum(c) * powf(fabsf(c), 0.7f), (t + 0.0022f) * signum(s1) * powf(fabsf(s1), 0.8f), -0.0002f); }));
    loft_hoop(steel, lip, AXIS_Z, THE(V2s, v2(-0.0014f, -0.0010f), v2(0.0012f, -0.0010f), v2(0.0010f, 0.0004f), v2(0.0002f, 0.0011f), v2(-0.0008f, 0.0010f)), SMOOTH);
}

/// A grip: an oval, fuller toward its middle, thinner to the pommel.
typedef struct { float g, top, ax, ay, much; bool two; } Grip;
static float slim(const Grip *o, float k) { return (1.0f + 0.10f * sinf(FPI * leastf(k * (o->two ? 1.7f : 1.05f), 1.f)) - 0.22f * powf(k, 1.4f)) * o->much; }
static V3s grip_ring(Mem *m, const Grip *o, float k, float r, size_t n) {
    float w = slim(o, k);
    return LINE(n, i, ({ float a = (float)i / (float)n * FTAU, s = sinf(a), c = cosf(a); v3(c * (o->ax * w + r), s * (o->ay * w + r), o->top - o->g * k); }));
}
static void core(Loft *out, const Grip *o, float r) { Mem *m = out->m; loft_rings(out, ROWS(41, i, grip_ring(m, o, (float)(40 - i) / 40.f, r, 48)), true, false, SMOOTH); }

static void wound(Loft *wire, const Grip *o, float a, float r, float off, float pitch, size_t n, Floats round) {
    Mem *m = wire->m;
    loft_rings(wire, ROWS(n + 1, i, ({
        float u = (float)i / 20.f * FTAU, z = o->top - o->g * a - 0.00062f - off - pitch * (float)i / 20.f, w = slim(o, (o->top - z) / o->g), s = sinf(u), c = cosf(u);
        V3 way = unit(v3(c * o->ay, s * o->ax, 0.f)), p = v3(c * (o->ax * w + r * 0.6f), s * (o->ay * w + r * 0.6f), z);
        LINE(round.n, j, ({ float q = round.p[j]; add(p, add(mul(way, sinf(q) * r), v3(0.f, 0.f, cosf(q) * r))); })); })), false, false, SMOOTH);      // only its outer half is ever seen
}

void blade_parts(const RSword *s, Loft o[5]) {
    Loft *steel = &o[1], *grip = &o[2], *wire = &o[3], *trim = &o[4];
    Mem *m = o->m;
    blade_alone(s, &o[0], 0.004f);
    float w = (float)s->wide / 2.f, t = (float)s->thick / 2.f, q = (float)s->across / 2.f;
    loft_touched(steel, 0.35f); loft_touched(trim, 0.35f);
    // ---- its guard
    bool none = IS(s->guard, "none"), disc = IS(s->guard, "disc");
    float deep = none ? 0.010f : disc ? 0.007f : 0.0155f;
    if (disc) loft_turned(steel, v3(0.f, 0.f, -deep), AXIS_Z, AXIS_X, THE(V2s, v2(0.f, 0.f), v2(q * 0.55f, 0.f), v2(q - 0.003f, deep * 0.24f), v2(q, deep * 0.44f), v2(q, deep * 0.62f), v2(q - 0.0012f, deep * 0.8f), v2(q - 0.005f, deep * 0.72f), v2(w + 0.006f, deep * 0.9f), v2(0.f, deep)), 72, 0.86f, PLAIN);
    else if (none) loft_turned(steel, v3(0.f, 0.f, -deep), AXIS_Z, AXIS_X, THE(V2s, v2(0.f, 0.f), v2(w * 0.86f, 0.f), v2(w * 0.94f, 0.0012f), v2(w * 0.95f, deep - 0.0014f), v2(w * 0.88f, deep), v2(0.f, deep)), 48, 0.62f, PLAIN);
    else cross_guard(s, steel, trim, w, t, deep);
    loft_touched(steel, 0.8f); loft_touched(trim, 0.8f); loft_touched(grip, 0.8f); loft_touched(wire, 0.8f);
    // ---- its grip
    float g = (float)s->grip, top = -deep; bool two = g > 0.15f;
    loft_hold(grip, v3(0.f, 0.f, top), v3(0.f, 0.f, top - g)); loft_hold(wire, v3(0.f, 0.f, top), v3(0.f, 0.f, top - g));
    Grip of = {g, top, withinf(w * 0.62f, 0.0118f, 0.0165f), 0.0108f, none ? 1.05f : 1.f, two};
    // Ferrules and, on a long one, a riser where the hands part.
    V2s bands = V2S(v2(0.0065f / g / 2.f, 0.0065f), v2(1.f - 0.006f / g / 2.f, 0.006f));
    if (two) PUSH(m, bands, v2(0.56f, 0.007f));
    EACH(V2, b, bands) {
        V2s shape = THE(V2s, v2(0.0004f, -0.5f), v2(0.0012f, -0.5f), v2(0.0016f, -0.44f), v2(0.0016f, -0.34f), v2(0.0009f, -0.29f), v2(0.0009f, -0.2f), v2(0.0021f, -0.12f), v2(0.0024f, 0.f), v2(0.0021f, 0.12f), v2(0.0009f, 0.2f), v2(0.0009f, 0.29f), v2(0.0016f, 0.34f), v2(0.0016f, 0.44f), v2(0.0012f, 0.5f), v2(0.0004f, 0.5f));
        loft_rings(trim, loft_dedup(ROWS(shape.n, i, grip_ring(m, &of, X(b) - Y(shape.p[i]) * Y(b) / g, X(shape.p[i]), 56))), true, false, PLAIN);
    }
    V2s spans = two ? V2S(v2(0.0065f / g, 0.56f - 0.0035f / g), v2(0.56f + 0.0035f / g, 1.f - 0.006f / g)) : V2S(v2(0.0065f / g, 1.f - 0.006f / g));
    if (IS(s->wrap, "wire")) {
        core(grip, &of, -0.0002f);
        // A thick wire and a thin one beside it, wound so tight that nothing is seen between them, and tucked in under the ferrules.
        EACH(V2, p, spans) {
            float a = X(p), b = Y(p), r0 = 0.00062f, r1 = 0.00036f, pitch = (r0 + r1) * 1.86f;
            size_t n = spot(floorf((b - a) * g / pitch) * 20.f);
            // A corner of each lies where it touches the next, or there would be a gap between them.
            wound(wire, &of, a, r0, 0.f, pitch, n, THE(Floats, -0.5f, 0.f, 0.9f, FPI - 0.9f, FPI, FPI + 0.5f));
            wound(wire, &of, a, r1, pitch / 2.f, pitch, n, THE(Floats, -0.5f, 0.f, FPI / 2.f, FPI, FPI + 0.5f));
        }
    } else if (IS(s->wrap, "wood")) {
        core(grip, &of, 0.0014f);
        // Two pins through it, peened.
        FOR(float, k, 0.28f, 0.72f) SIDES(e) {
            float y = of.ay * slim(&of, k) + 0.0014f;
            loft_turned(trim, v3(0.f, e * (y - 0.0006f), top - g * k), v3(0.f, e, 0.f), AXIS_X, THE(V2s, v2(0.0030f, -0.001f), v2(0.0030f, 0.0005f), v2(0.0025f, 0.0011f), v2(0.0012f, 0.0014f), v2(0.f, 0.0015f)), 20, 1.f, PLAIN);
        }
    } else {
        // A strip wound round it on cord, each turn's edge over the last; or the cord alone.
        bool cord = IS(s->wrap, "cord");
        EACH(V2, p, spans) {
            float a = X(p), b = Y(p), pitch = cord ? 0.0026f : 0.0125f, high = cord ? 0.0009f : 0.0007f;
            size_t rows = spot(ceilf((b - a) * g / (cord ? 0.00052f : 0.0011f)));
            loft_rings(grip, ROWS(rows + 1, j, ({
                float k = a + (b - a) * (float)(rows - j) / (float)rows, ends = leastf(eased((k - a) * g / 0.004f), eased((b - k) * g / 0.004f)), w2 = slim(&of, k);
                LINE(48, i, ({
                    float u = (float)i / 48.f, x = euclid((k * g / pitch) - u, 1.f), r;
                    if (cord) r = high * sqrtf(mostf(sinf(FPI * x), 0.f));
                    // Under the leather its cord shows as low ridges between the strip's edges.
                    else { float c = euclid((k * g / pitch * 3.f) - u * 3.f, 1.f); r = high * (0.35f + 0.65f * eased(x / 0.12f) * (1.f - 0.6f * x)) + 0.0003f * sinf(FPI * c); }
                    r = r * ends;
                    float e = u * FTAU, s1 = sinf(e), c1 = cosf(e);
                    v3(c1 * (of.ax * w2 + r), s1 * (of.ay * w2 + r), top - g * k); })); })), true, false, SMOOTH);
        }
    }
    loft_touched(steel, 0.6f); loft_touched(trim, 0.6f);
    // ---- its pommel, with the blade's end peened over it
    float r = (float)s->knob, low = top - g, end, ax = of.ax;
    V3 up = v3(0.f, 0.f, -1.f), x = AXIS_X, at = v3(0.f, 0.f, low);
    switch (WHICH(s->pommel, "wheel", "disc", "ball", "cap", "lobed")) {
    case 0: {
        // It stands in line with the blade: a neck, then a wheel with a sunk face on each side.
        float h = 0.0118f;
        loft_turned(steel, v3(0.f, 0.f, low - r * 0.94f), AXIS_Y, x, THE(V2s, v2(0.f, -h * 0.80f), v2(r * 0.40f, -h * 0.80f), v2(r * 0.47f, -h * 0.96f), v2(r * 0.56f, -h), v2(r * 0.64f, -h * 0.93f), v2(r * 0.90f, -h * 0.62f), v2(r * 0.985f, -h * 0.5f), v2(r, -h * 0.4f), v2(r, h * 0.4f), v2(r * 0.985f, h * 0.5f), v2(r * 0.90f, h * 0.62f), v2(r * 0.64f, h * 0.93f), v2(r * 0.56f, h), v2(r * 0.47f, h * 0.96f), v2(r * 0.40f, h * 0.80f), v2(0.f, h * 0.80f)), 72, 1.f, PLAIN);
        loft_turned(steel, v3(0.f, 0.f, low + 0.0005f), up, x, THE(V2s, v2(0.0088f, 0.f), v2(0.0094f, 0.0010f), v2(0.0088f, r * 0.3f)), 36, 0.86f, PLAIN);
        end = r * 1.94f; break;
    }
    case 1:
        loft_turned(steel, at, up, x, THE(V2s, v2(0.0085f, 0.f), v2(0.0096f, 0.001f), v2(r * 0.62f, 0.0032f), v2(r * 0.96f, 0.0040f), v2(r, 0.0050f), v2(r, 0.0066f), v2(r * 0.95f, 0.0078f), v2(r * 0.55f, 0.0098f), v2(0.005f, 0.0108f), v2(0.f, 0.0108f)), 56, 0.9f, PLAIN);
        end = 0.0108f; break;
    case 2: {
        V2s p = V2S(v2(0.0072f, 0.f), v2(0.0086f, 0.0008f), v2(0.0086f, 0.0024f), v2(0.0066f, 0.0034f));
        for (int i = 0; i <= 16; i++) { float a = 0.33f + (FPI - 0.33f) * (float)i / 16.f; PUSH(m, p, v2(i == 16 ? 0.f : r * sinf(a), 0.0034f + r * 0.945f - r * cosf(a))); }
        loft_turned(steel, at, up, x, p, 56, 0.94f, PLAIN);
        end = 0.0034f + r * 1.945f; break;
    }
    case 3:
        loft_turned(steel, v3(0.f, 0.f, low + 0.003f), up, x, THE(V2s, v2(ax * 0.86f, 0.f), v2(ax * 0.92f, 0.001f), v2(r * 0.92f, 0.010f), v2(r * 0.96f, 0.013f), v2(r * 0.90f, 0.0155f), v2(r * 0.55f, 0.0182f), v2(0.f, 0.0192f)), 52, 0.76f, PLAIN);
        end = 0.0162f; break;
    case 4:
        loft_turned(steel, at, up, x, THE(V2s, v2(0.0084f, 0.f), v2(r * 1.05f, 0.0008f), v2(r * 1.12f, 0.0022f), v2(r * 1.12f, 0.0052f), v2(r * 1.04f, 0.0066f), v2(0.f, 0.0066f)), 60, 0.55f, PLAIN);
        FOR(V2, l, v2(-1.f, 0.78f), v2(0.f, 1.f), v2(1.f, 0.78f)) {
            float rr = r * 0.52f * Y(l);
            loft_turned(steel, v3(X(l) * r * 0.68f, 0.f, low - 0.0064f), up, x, LINE2(13, k, ({ float a = 0.5f + (FPI - 0.5f) * (float)k / 12.f; v2(k == 12 ? 0.f : rr * sinf(a), rr * 0.878f - rr * cosf(a)); })), 36, 0.74f, SMOOTH);
        }
        end = 0.0064f + r * 0.976f; break;
    default: {
        // A stopper: narrow at the grip, broad below, eight flats filed on it.
        float h = r * 2.35f;
        static const float OF[13][2] = {{0.36f, 0.f}, {0.42f, 0.02f}, {0.43f, 0.07f}, {0.37f, 0.11f}, {0.42f, 0.16f}, {0.62f, 0.34f}, {0.86f, 0.56f}, {0.99f, 0.74f}, {1.0f, 0.82f}, {0.92f, 0.91f}, {0.72f, 0.965f}, {0.42f, 0.995f}, {0.f, 1.f}};
        loft_rings(steel, ROWS(13, j, ({ float a = OF[12 - j][0], b = OF[12 - j][1];
            LINE(48, i, ({
                float u = (float)i / 48.f * FTAU, flat = cosf(FPI / 8.f) / cosf(euclid(u, FPI / 4.f) - FPI / 8.f), k = eased((b - 0.14f) / 0.12f) * eased((0.985f - b) / 0.05f);
                float rr = mostf(r * a, b < 0.15f ? 0.0068f * a / 0.4f : 0.f) * (1.f + (flat - 1.f) * k);
                v3(cosf(u) * rr, sinf(u) * rr * 0.86f, low - h * b); })); })), true, false, PLAIN);
        end = h;
    }
    }
    loft_turned(trim, v3(0.f, 0.f, low - end + 0.0004f), up, x, THE(V2s, v2(0.0046f, 0.f), v2(0.0050f, 0.0008f), v2(0.0050f, 0.0020f), v2(0.0044f, 0.0027f), v2(0.0031f, 0.0029f), v2(0.0029f, 0.0036f), v2(0.0020f, 0.0046f), v2(0.f, 0.0050f)), 28, 1.f, PLAIN);
}

// ---------------------------------------------------------------- what it stands in

/// Its outline there: halves across and through, and how far to the side its middle stands.
static V3 case_oval(const RScabbard *c, float z, float more) {
    const RSword *s = &c->sword;
    float all = (float)s->long_, tip = (float)s->point * 0.55f;
    V3 o = blade_oval(s, withinf(z, 0.f, all - tip));
    float end = eased((z - (all - tip)) / (tip + 0.014f));
    return v3((X(o) + 0.0042f) * (1.f - 0.72f * end) + more, (Y(o) + 0.0040f) * (1.f - 0.35f * end) + more, Z(o) + (blade_bow(s, z) - blade_bow(s, leastf(z, all - tip))));
}

static V3s case_ring(Mem *m, const RScabbard *c, float z, float more) {
    V3 o = case_oval(c, z, more);
    // Flat sided, its two edges round.
    return LINE(40, i, ({ float a = (float)i / 40.f * FTAU, s = sinf(a), k = cosf(a); v3(Z(o) + X(o) * signum(k) * powf(fabsf(k), 0.86f), Y(o) * signum(s) * powf(fabsf(s), 0.62f), z); }));
}

/// From where it lies in the hand to how it is worn.
typedef struct { bool is; float st, ct, sy, cy, drop, off; } Worn;
static V3 worn(const Worn *w, V3 p) {
    if (!w->is) return p;
    float x = -X(p), z = -Z(p), a = x * w->ct - z * w->st, y = Y(p), b = x * w->st + z * w->ct - w->drop;
    return v3(a * w->cy + y * w->sy, y * w->cy - a * w->sy - w->off, b);
}

static Floats zs(Mem *m, float a, float b, float fine) { size_t n = spot(mostf(ceilf((b - a) / fine), 1.f)); return FLOATS(n + 1, i, a + (b - a) * (float)i / (float)n); }

/// A band of metal round it: its edges rolled, a line cut beside each.
static void sleeve(Loft *k, const RScabbard *c, float a, float b, float lip0, float lip1, float more, const Worn *to) {
    Mem *m = k->m;
    float l = b - a;
    V2s p = V2S(v2(0.f, 0.0002f), v2(0.f, more));
    if (lip0 > 0.f) APPEND(p, THE(V2s, v2(0.0002f, more + lip0 * 0.7f), v2(0.0011f, more + lip0), v2(0.0021f, more + lip0 * 0.7f), v2(0.0025f, more)));
    APPEND(p, THE(V2s, v2(0.0044f, more), v2(0.0048f, more - 0.0004f), v2(0.0054f, more - 0.0004f), v2(0.0058f, more)));
    EACH(float, z, zs(m, 0.009f, l - 0.009f, 0.008f)) PUSH(m, p, v2(z, more));
    APPEND(p, THE(V2s, v2(l - 0.0058f, more), v2(l - 0.0054f, more - 0.0004f), v2(l - 0.0048f, more - 0.0004f), v2(l - 0.0044f, more)));
    if (lip1 > 0.f) APPEND(p, THE(V2s, v2(l - 0.0025f, more), v2(l - 0.0021f, more + lip1 * 0.7f), v2(l - 0.0011f, more + lip1), v2(l - 0.0002f, more + lip1 * 0.7f)));
    APPEND(p, THE(V2s, v2(l, more), v2(l, 0.0002f)));
    loft_rings(k, ROWS(p.n, i, MOVED(q, case_ring(m, c, a + X(p.p[i]), Y(p.p[i])), worn(to, q))), true, false, PLAIN);
}

static void hanger(const RScabbard *c, Loft *strap, Loft *metal, Loft *thread, const Worn *to) {
    Mem *m = strap->m;
    float belt = (float)c->belt, t = 0.0026f, all = (float)c->sword.long_;
    if (IS(c->hang, "frog")) {
        // A broad loop sewn to a sleeve the scabbard is pushed into, a strap drawn round that.
        float a = 0.062f, b = 0.150f, more = 0.0024f;
        V2s of = THE(V2s, v2(a, 0.0002f), v2(a, more), v2(a + 0.0012f, more + 0.0006f), v2(b - 0.0012f, more + 0.0006f), v2(b, more), v2(b, 0.0002f));
        loft_rings(strap, ROWS(of.n, i, MOVED(q, case_ring(m, c, X(of.p[i]), Y(of.p[i])), worn(to, q))), true, false, PLAIN);
        FOR(float, x, -0.016f, 0.016f) join_belt(strap, x, belt, 0.006f, 0.024f, t);
        // Down behind the guard to the back of the sleeve, where they are riveted.
        SIDES(x) {
            V3 o = case_oval(c, 0.09f, 0.0024f), end = worn(to, v3(Z(o) - x * 0.012f, Y(o) + t * 0.4f, 0.120f));
            V3s l = loft_curve(m, V3S(v3(x * 0.016f, -t, -belt / 2.f - 0.002f), v3(x * 0.016f, -t * 1.1f, -belt / 2.f - 0.012f), lerp(v3(x * 0.016f, -t, -belt / 2.f), end, 0.6f), end), 8);
            BAND(strap, l, LINE(l.n, i, TO_US), t, true, k, 0.024f);
            join_rivet(metal, worn(to, v3(Z(case_oval(c, 0.075f, 0.0030f)) + x * 0.013f, -Y(o), 0.075f)), TO_US, 0.0024f, true);
        }
        V3s ring = MOVED(q, case_ring(m, c, 0.118f, 0.0034f), worn(to, q));
        V3 mid = NO_AXIS;
        for (size_t i = 0; i < ring.n; i++) mid = add(mid, ring.p[i]);
        mid = mul(mid, 1.f / (float)ring.n);
        V3s l = LINE(ring.n + 1, i, ring.p[(i + 12) % ring.n]);
        join_strap(&(Strap){.line = l, .up = MOVED(p, l, unit(sub(p, mid))), .wide = 0.014f, .thick = 0.002f, .has_buckle = true, .buckle = 0.5f}, strap, metal, thread);
        return;
    }
    // Two lockets on the scabbard, each with a ring on its upper edge; a strap goes from each to a loop on the belt.
    FOR(float, z, 0.034f, leastf(all * 0.30f, 0.26f)) {
        V3 e = case_oval(c, z, 0.0011f); float a = X(e), x = Z(e);
        if (z_i == 1) sleeve(metal, c, z - 0.011f, z + 0.011f, 0.0008f, 0.0008f, 0.0011f, to);
        // A lug, its eye, the ring in that.
        V3 foot = worn(to, v3(x - a + 0.001f, 0.f, z)), head = worn(to, v3(x - a - 0.0075f, 0.f, z)), out = unit(sub(head, foot));
        BAR(metal, V3S(foot, lerp(foot, head, 0.5f), sub(head, mul(out, 0.0035f))), 12, k, 0.0030f - 0.0012f * k);
        V3 o = add(head, mul(out, 0.0002f)), s = unit(cross(out, AXIS_Y));
        loft_hoop(metal, LINE(20, i, ({ float q = (float)i / 20.f * FTAU, a1 = sinf(q), b1 = cosf(q); add(o, add(mul(out, b1 * 0.0038f), mul(s, a1 * 0.0038f))); })), AXIS_Y, join_wire(m, 0.0013f, 8), SMOOTH);
        // The strap hangs straight from the belt to it. Both near each other: a loop farther back would hang in the air.
        float r = 0.0088f, belt_x = z_i == 0 ? withinf(X(o) - (Z(o) + belt / 2.f) * 0.10f, -0.05f, 0.02f) : leastf(X(o) + (Z(o) + belt / 2.f) * 0.06f, 0.055f);
        V3 from = v3(belt_x, -t * 0.5f, -belt / 2.f - 0.004f), pull = unit(sub(from, o)), low = add(o, mul(pull, r - 0.0012f));
        join_ring(metal, low, unit(cross(pull, AXIS_Y)), r, 0.0014f);
        V3 end = add(low, mul(pull, r));
        join_belt(strap, belt_x, belt, 0.006f, 0.017f, t);
        // Down to the ring, through it and back up behind.
        V3 n = unit(cross(pull, AXIS_X));
        if (Y(n) > 0.f) n = neg(n);
        float whole = len(sub(end, from));
        V3s l = loft_even(m, MOVED(p, THE(V3s, from, lerp(from, end, 0.33f), lerp(from, end, 0.66f), end), add(p, mul(n, t * 0.8f))), 12);
        join_strap(&(Strap){.line = l, .up = LINE(12, i, n), .wide = 0.016f, .thick = t, .has_buckle = whole > 0.07f, .buckle = 0.45f, .sewn = true}, strap, metal, thread);
        // The fold round the ring, riveted to itself.
        V3s f = LINE(9, k, ({ float q = FPI * (float)k / 8.f; add(end, add(mul(n, 0.0030f * cosf(q) * 0.9f + 0.0004f), mul(pull, -0.0034f * sinf(q)))); }));
        V3s fu = LINE(9, k, ({ float q = FPI * (float)k / 8.f; unit(add(mul(n, cosf(q)), mul(pull, -sinf(q)))); }));
        BAND(strap, f, fu, t, true, k, 0.016f);
        V3s back = {0};
        FOR(float, k, 0.f, 0.3f, 0.6f, 1.f) PUSH(m, back, add(add(end, mul(pull, 0.018f * k)), mul(n, -0.0024f * (1.f - k) - 0.0010f)));
        BAND(strap, back, LINE(4, i, n), t, true, k, 0.016f);
        join_rivet(metal, add(add(end, mul(pull, 0.011f)), mul(n, t * 1.8f)), n, 0.0021f, true);
    }
}

void blade_scabbard(const RScabbard *c, Loft o[9]) {
    Mem *m = o->m;
    Loft leather = loft_new(m), metal = loft_new(m);
    static const Worn AS_IT_IS = {0};
    float all = (float)c->sword.long_, end = all + 0.012f;
    // Its own axis runs as the sword's does: the mouth at the guard, the chape at the point.
    loft_rings(&leather, EACH_OF(Rows, z, zs(m, 0.004f, end - 0.02f, 0.02f), case_ring(m, c, z, 0.f)), true, false, SMOOTH);
    // Its seam runs down the back, a raised line with stitches.
    BAR(&leather, EACH_OF(V3s, z, zs(m, 0.05f, all * 0.86f, 0.02f), ({ V3 q = case_oval(c, z, 0.f); v3(Z(q), Y(q) + 0.0001f, z); })), 8, k, 0.0011f);
    loft_touched(&metal, 0.45f);
    // The throat, whose lip the guard rests on.
    sleeve(&metal, c, 0.0006f, 0.058f, 0.0009f, 0.0008f, 0.0011f, &AS_IT_IS);
    V3s lip = case_ring(m, c, 0.0006f, 0.0002f);
    V3 q0 = case_oval(c, 0.f, 0.f);
    V3s inner = MOVED(p, lip, v3(Z(q0) + (X(p) - Z(q0)) * (1.f - 0.0026f / X(q0)), Y(p) * (1.f - 0.0026f / Y(q0)), 0.0006f)), deep = MOVED(p, inner, v3(X(p), Y(p), 0.02f));
    loft_rings(&metal, THE(Rows, deep, inner, lip), true, false, PLAIN);
    loft_touched(&metal, 0.85f);
    // The chape, closed at its foot in a knob.
    float foot = withinf(all * 0.16f, 0.06f, 0.15f);
    sleeve(&metal, c, end - foot, end - 0.016f, 0.0009f, 0.f, 0.0011f, &AS_IT_IS);
    loft_rings(&metal, loft_dedup(ROWS(11, i, ({
        float u = (float)i / 10.f, z = end - 0.016f + 0.022f * u - (i == 0 ? 0.0008f : 0.f), k = powf(mostf(1.f - powf(u, 2.4f), 0.02f), 0.6f), x = Z(case_oval(c, z, 0.f));
        MOVED(p, case_ring(m, c, end - 0.016f + 0.012f * u, i == 0 ? 0.0007f : 0.0011f), v3(x + (X(p) - x) * k, Y(p) * (0.35f + 0.65f * k), z)); }))), true, false, SMOOTH);
    V2s knob = V2S(v2(0.0030f, -0.003f));
    for (int i = 0; i <= 9; i++) { float a = 0.5f + (FPI - 0.5f) * (float)i / 9.f; PUSH(m, knob, v2(i == 9 ? 0.f : 0.0062f * sinf(a), 0.0052f - 0.0062f * cosf(a))); }
    loft_turned(&metal, v3(Z(case_oval(c, end, 0.f)), 0.f, end + 0.0045f), AXIS_Z, AXIS_X, knob, 28, 1.f, PLAIN);
    // ---- what it hangs by. Hung as it is worn: its mouth below the belt, its point down and behind, its edge below. On a hanger
    // the hilt also comes in before the body, clear of the arm that hangs beside it.
    float tilt = rad((float)c->tilt), in = rad(12.f); bool by = IS(c->hang, "hanger");
    Worn to = {!IS(c->hang, "none"), sinf(tilt), cosf(tilt), by ? sinf(in) : 0.f, by ? cosf(in) : 1.f, (float)c->drop, Y(case_oval(c, 0.03f, 0.f)) + 0.009f};
    ADD(&o[0], &leather, p, worn(&to, p));
    ADD(&o[1], &metal, p, worn(&to, p));
    // What the hanger makes is where it is worn already.
    if (to.is) hanger(c, &o[2], &o[1], &o[3], &to);
    if (c->holds) {
        Loft s[5]; for (int i = 0; i < 5; i++) s[i] = loft_new(m);
        blade_parts(&c->sword, s);
        for (int i = 0; i < 5; i++) ADD(&o[4 + i], &s[i], p, worn(&to, p));
    }
}
