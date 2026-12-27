// src/forge/fit.rs in C: hinges, hasps, handles and plates round a keyhole, each on a wall that looks along -Y.
#include "forge/in.h"

float fit_area(V2s l) { float s = -0.f; for (size_t i = 0; i < l.n; i++) { V2 a = l.p[i], b = l.p[(i + 1) % l.n]; s += X(a) * Y(b) - X(b) * Y(a); } return s / 2.f; }

static V2 side_of(V2 p, V2 q) { V2 d = v2(X(q) - X(p), Y(q) - Y(p)); float k = mostf(hypotf(X(d), Y(d)), 1e-9f); return v2(-Y(d) / k, X(d) / k); }

/// An outline drawn in (counter-clockwise) or out by so much, corner for corner.
V2s fit_within(Mem *m, V2s l, float by) {
    size_t n = l.n;
    return LINE2(n, i, ({
        V2 b = l.p[i], u = side_of(l.p[(i + n - 1) % n], b), v = side_of(b, l.p[(i + 1) % n]), s = v2(X(u) + X(v), Y(u) + Y(v));
        float k = mostf(X(s) * X(s) + Y(s) * Y(s), 0.5f);
        v2(X(b) + X(s) * by * 2.f / k, Y(b) + Y(s) * by * 2.f / k); }));
}

void fit_plate(Loft *k, const Lie *w, V2s outline, Faces2 holes, float thick, float ease, High high) {
    Mem *m = k->m;
    float e = leastf(ease, thick * 0.6f);
    #define RISE(q) (high.f ? high.f(high.of, q) : 0.f)
    // Its sides and the eased edge, round each outline; what is left is its face.
    V2s pts = {0}; Ids starts = {0};
    for (size_t h = 0; h <= holes.n; h++) {
        V2s l = AGAIN(h ? holes.p[h - 1] : outline);
        if (h ? fit_area(l) > 0.f : fit_area(l) < 0.f) ROUND_AGAIN(l);
        V2s rows = THE(V2s, v2(0.f, 0.f), v2(0.f, thick - e), v2(e * 0.293f, thick - e * 0.293f), v2(e, thick));
        loft_rings(k, ROWS(rows.n, j, ({ float up = Y(rows.p[j]); V2s in = fit_within(m, l, X(rows.p[j])); MOVED(p, in, lie_put(w, p, up + (up > 0.f ? RISE(p) : 0.f))); })), true, false, PLAIN);
        if (h) PUSH(m, starts, (uint32_t)pts.n);
        APPEND(pts, fit_within(m, l, e));
    }
    Tris tris = mesh_polygon(m, MANY_OF(D2s, pts.n, i, (D2){{(double)X(pts.p[i]), (double)Y(pts.p[i])}}), starts);
    loft_flat(k, MOVED(p, pts, lie_put(w, p, thick + RISE(p))), pts, tris, lie_out(w), true);
    #undef RISE
}

V2s fit_round(Mem *m, V2 at, float r, size_t n) { return LINE2(n, i, ({ float a = (float)i / (float)n * FTAU, s = sinf(a), c = cosf(a); v2(X(at) + c * r, Y(at) + s * r); })); }

size_t fit_steps(float r) { return spot(withinf(sqrtf(r / 0.00003f) * 2.2f, 24.f, 220.f)); }

V2s fit_slab(Mem *m, float w, float h, float r) {
    r = leastf(leastf(r, w * 0.499f), h * 0.499f);
    size_t n = spot(withinf(sqrtf(r / 0.0008f) * 4.f, 3.f, 14.f));
    V2s o = {0};
    FOR(V3, q, v3(1.f, 1.f, 0.f), v3(-1.f, 1.f, 1.f), v3(-1.f, -1.f, 2.f), v3(1.f, -1.f, 3.f)) for (size_t i = 0; i <= n; i++) {
        float a = (Z(q) + (float)i / (float)n) * FPI / 2.f, s = sinf(a), c = cosf(a);
        PUSH(m, o, v2(X(q) * (w / 2.f - r) + c * r, Y(q) * (h / 2.f - r) + s * r));
    }
    return o;
}

V2s fit_both(Mem *m, V2s right) {
    V2s l = AGAIN(right);
    for (size_t i = right.n; i-- > 0;) if (fabsf(X(right.p[i])) > 1e-6f) PUSH(m, l, v2(-X(right.p[i]), Y(right.p[i])));
    return l;
}

/// Chance of the nail at a place, -0.5 to 0.5, by what is asked.
static float beat(V3 at, int k) { float h = sinf(X(at) * 911.3f + Y(at) * 577.7f + Z(at) * 733.1f + (float)k * 12.9898f) * 43758.547f; return h - floorf(h) - 0.5f; }

void fit_head(Loft *k, V3 at, V3 up, V3 x, float r, Text kind) {
    Mem *m = k->m;
    x = unit(sub(x, mul(up, dot(x, up))));
    Lie w = {at, x, cross(up, x)}, low = w; low.at = add(at, mul(up, -r * 0.2f));
    #define U(n) beat(at, n)
    switch (WHICH(kind, "square", "beaten", "slot", "hex", "flat", "rose")) {
    case 0: {
        // Four blows of a hammer, no two alike; the ridges between them rolled over by the last.
        float tall = r * (0.60f + 0.12f * U(40)), z = 0.19f * r;
        V2s of = THE(V2s, v2(1.0f, -0.2f * r), v2(1.0f, 0.10f * r), v2(0.95f, z), v2(0.84f, z + (tall - z) * 0.30f), v2(0.58f, z + (tall - z) * 0.72f), v2(0.30f, z + (tall - z) * 0.95f), v2(0.12f, tall));
        Rows rings = ROWS(of.n, j, ({ float out = X(of.p[j]), h = Y(of.p[j]), off = 1.f - out;
            LINE(28, i, ({
                float a = (float)i / 28.f * FTAU, s = sinf(a), c = cosf(a), p = 2.2f + 2.2f * out;      // between a round and a square
                float q = r * out * powf(powf(fabsf(c), p) + powf(fabsf(s), p), -1.f / p) * (1.f + 0.07f * U(3) * cosf(a * 2.f + U(4) * 6.f) + 0.07f * U(5) * cosf(a * 3.f + U(6) * 6.f));
                lie_put(&w, v2(c * q + r * 0.16f * U(20) * off, s * q + r * 0.16f * U(21) * off), h); })); }));
        loft_rings(k, rings, true, false, SMOOTH);
        loft_cap(k, AT(rings, 6), up, SMOOTH);
        return;
    }
    case 1: {
        // Set by hand with a ball hammer: round, but no two quite, a little flat on the side the blow came from.
        float tall = r * (0.68f + 0.18f * U(40)), way = U(41) * FTAU, lean = 0.16f + 0.18f * fabsf(U(42));
        V2s of = THE(V2s, v2(1.04f, -0.2f * r), v2(1.04f, 0.06f * r), v2(0.99f, 0.16f * r), v2(0.90f, 0.40f * tall + 0.10f * r), v2(0.74f, 0.76f * tall), v2(0.50f, 0.94f * tall), v2(0.24f, 0.995f * tall), v2(0.08f, tall));
        Rows rings = ROWS(of.n, j, ({ float o = X(of.p[j]), h = Y(of.p[j]);
            LINE(28, i, ({
                float a = (float)i / 28.f * FTAU, s = sinf(a), c = cosf(a);
                float q = r * o * (1.f + 0.09f * U(3) * cosf(a * 2.f + U(4) * 6.f) + 0.06f * U(5) * cosf(a * 3.f + U(6) * 6.f));
                lie_put(&w, v2(c * q, s * q), h > 0.14f * r ? h * (1.f - lean * o * mostf(cosf(a - way), 0.f) * (1.f - o)) : h); })); }));
        loft_rings(k, rings, true, false, SMOOTH);
        loft_cap(k, AT(rings, 7), up, SMOOTH);
        return;
    }
    case 2: case 3: case 4: {
        bool hex = IS(kind, "hex");
        if (hex) loft_turned(k, at, up, x, THE(V2s, v2(r * 1.5f, -r * 0.2f), v2(r * 1.5f, r * 0.14f), v2(r * 1.4f, r * 0.22f), v2(r * 0.9f, r * 0.22f)), 28, 1.f, PLAIN);
        float z = hex ? r * 0.2f : 0.f, h = hex ? r * 0.75f : r * 0.34f;
        if (IS(kind, "slot")) {
            // Its slot is a real one: two halves of a round head with a floor between.
            float half = r * 0.13f;
            FOR(float, s, 1.f, -1.f) {
                float a0 = asinf(half / r);
                fit_plate(k, &low, LINE2(15, i, ({ float a = a0 + (FPI - 2.f * a0) * (float)i / 14.f; v2(cosf(a) * r, s * sinf(a) * r); })), (Faces2){0}, h + r * 0.2f, r * 0.12f, LEVEL);
            }
            fit_plate(k, &low, fit_slab(m, 2.f * r * 0.985f, half * 2.1f, 1e-4f), (Faces2){0}, r * 0.24f, r * 0.01f, LEVEL);
        } else fit_plate(k, &low, fit_round(m, v2(0.f, 0.f), r, hex ? 6 : 28), (Faces2){0}, z + h + r * 0.2f, r * 0.14f, LEVEL);
        if (hex) loft_turned(k, at, up, x, THE(V2s, v2(r * 0.52f, z + h - r * 0.05f), v2(r * 0.52f, z + h + r * 0.24f), v2(r * 0.44f, z + h + r * 0.32f)), 20, 1.f, PLAIN);
        return;
    }
    case 5: {
        V3s of = THE(V3s, v3(r * 1.9f, -r * 0.2f, 0.2f), v3(r * 1.9f, r * 0.10f, 0.2f), v3(r * 1.72f, r * 0.22f, 0.2f), v3(r * 1.1f, r * 0.12f, 0.06f), v3(r * 0.8f, r * 0.12f, 0.f));
        loft_rings(k, ROWS(of.n, j, ({ V3 q = of.p[j]; LINE(36, i, ({ float a = (float)i / 36.f * FTAU, b = X(q) * (1.f - Z(q) * (0.5f - 0.5f * cosf(a * 6.f))); lie_put(&w, v2(cosf(a) * b, sinf(a) * b), Y(q)); })); })), true, false, PLAIN);
        join_rivet(k, add(at, mul(up, r * 0.1f)), up, r * 0.9f, false);
        return;
    }
    default: join_rivet(k, at, up, r, false);
    }
    #undef U
}

/// The end of a strap hinge: a shaft that narrows, a waist, and three leaves.
static V2s spade(Mem *m, float root, float all) {
    float a = root, b = root * 0.56f, e = leastf(root * 1.7f, all * 0.4f), n = all - e;
    V2s r = V2S(v2(a, 0.f), v2(a, n * 0.04f), v2(b, n * 0.93f));
    // A bead, then a leaf drawn to a point with a lobe at each side.
    V2s c = loft_flat_of(m, loft_curve(m, V3S(v3(b, n * 0.93f, 0.f), v3(b * 1.7f, n * 0.97f, 0.f), v3(b * 0.9f, n + e * 0.05f, 0.f), v3(b * 1.5f, n + e * 0.13f, 0.f), v3(a * 1.45f, n + e * 0.22f, 0.f), v3(a * 1.25f, n + e * 0.42f, 0.f), v3(a * 0.72f, n + e * 0.52f, 0.f), v3(a * 0.40f, n + e * 0.76f, 0.f), v3(0.f, all, 0.f)), 6));
    APPEND(r, PART(c, 1, c.n));
    return fit_both(m, r);
}

/// The two leaves and the pin of a hinge whose pin runs along X at z = 0: one goes down from it on the wall, the other up, turned by `open`.
static void hinge(Loft *k, Loft *pin, Text kind, float all, float wide, float thick, float open, uint32_t knuckles, Text nail) {
    Mem *m = k->m;
    bool strap = IS(kind, "strap"), leaf = IS(kind, "leaf");
    float r = thick * 1.7f; size_t n = few(knuckles, 3, 9) | 1;
    float gap = wide * 0.008f, each = (wide - gap * (float)(n - 1)) / (float)n;
    V3 c = v3(0.f, -r, 0.f);
    for (size_t side = 0; side < 2; side++) {
        // The wall's own up for the upper leaf, down for the lower; turned out about the pin.
        float s = sinf(open), q0 = cosf(open);
        V3 y = side ? v3(0.f, -s, q0) : v3(0.f, 0.f, -1.f), x = v3(side ? 1.f : -1.f, 0.f, 0.f), out = cross(x, y);
        Lie w = {add(c, mul(out, -r)), x, y};
        float l = side ? all : leastf(all, strap ? wide * 1.35f : all);
        V2s o;
        if (strap && side) { o = spade(m, wide / 2.f, l - r); for (size_t i = 0; i < o.n; i++) Y(o.p[i]) += r; }
        else if (leaf) { float e = l - r; o = fit_both(m, THE(V2s, v2(wide / 2.f, r), v2(wide / 2.f, r + e * 0.5f), v2(wide * 0.44f, r + e * 0.72f), v2(wide * 0.30f, r + e * 0.88f), v2(wide * 0.14f, r + e * 0.97f), v2(0.f, l))); }
        else {
            V2s of = fit_slab(m, wide, l, leastf(wide * 0.08f, 0.004f)); o = (V2s){0};
            for (size_t i = 0; i < of.n; i++) { V2 p = v2(X(of.p[i]), mostf(Y(of.p[i]) + l / 2.f, r)); if (!o.n || X(LAST(o)) != X(p) || Y(LAST(o)) != Y(p)) PUSH(m, o, p); }
        }
        fit_plate(k, &w, o, (Faces2){0}, thick, thick * 0.35f, LEVEL);
        // Its knuckles, rolled round the pin from the plate.
        for (size_t i = side; i < n; i += 2) {
            float from = -wide / 2.f + (each + gap) * (float)i;
            V2s ends = THE(V2s, v2(from, r - r * 0.12f), v2(from + r * 0.12f, r), v2(from + each - r * 0.12f, r), v2(from + each, r - r * 0.12f));
            Rows rings = ROWS(4, e, ({ V2 q = ends.p[e]; V3s ring = LINE(22, j, ({ float a = (float)j / 22.f * FTAU, s1 = sinf(a), c0 = cosf(a); add(c, add(v3(X(q), 0.f, 0.f), add(mul(out, c0 * Y(q)), mul(y, -s1 * Y(q))))); })); if (!side) ROUND_AGAIN(ring); ring; }));
            loft_rings(k, rings, true, false, PLAIN);
            loft_cap(k, AT(rings, 0), v3(-1.f, 0.f, 0.f), PLAIN);
            loft_cap(k, AT(rings, 3), v3(1.f, 0.f, 0.f), PLAIN);
            // The tangent from the barrel to the leaf.
            #define WEB(at) ({ V3 q_ = v3(at, 0.f, 0.f); V3S(add(c, add(q_, mul(out, -r))), add(c, add(q_, add(mul(out, -r), mul(y, r * 1.02f)))), add(c, add(q_, add(mul(out, -r + thick), mul(y, r * 1.02f)))), add(c, add(q_, add(mul(out, -r + thick), mul(y, r * 0.35f))))); })
            V3s p = WEB(from + r * 0.1f), q = WEB(from + each - r * 0.1f);
            #undef WEB
            loft_rings(k, side ? THE(Rows, p, q) : THE(Rows, q, p), true, false, PLAIN);
        }
        // What holds it: two rows on a broad leaf, one down a strap.
        float rr = withinf(wide * 0.075f, 0.0016f, 0.0065f);
        V2s spots = {0};
        if (strap && side) {
            float e = leastf(wide * 0.85f, l * 0.4f);
            size_t many = spot(withinf(roundf((l - e - wide * 0.7f) / (wide * 1.6f)), 1.f, 9.f));
            for (size_t i = 0; i <= many; i++) PUSH(m, spots, v2(0.f, r + wide * 0.45f + (l - e - r - wide * 0.8f) * (float)i / (float)many));
            PUSH(m, spots, v2(0.f, l - e * 0.72f));
        } else if (leaf) spots = V2S(v2(-wide * 0.3f, r + (l - r) * 0.28f), v2(wide * 0.3f, r + (l - r) * 0.28f), v2(0.f, r + (l - r) * 0.70f));
        else {
            size_t rows = spot(withinf(roundf((l - r) / (wide * 0.6f)), 1.f, 6.f));
            for (size_t i = 0; i < rows; i++) { float h = rows == 1 ? r + (l - r) * 0.55f : r + wide * 0.18f + (l - r - wide * 0.36f) * (float)i / (float)(rows - 1); PUSH(m, spots, v2(-wide * 0.32f, h)); PUSH(m, spots, v2(wide * 0.32f, h)); }
        }
        for (size_t i = 0; i < spots.n; i++) { float a = (float)i * 2.4f + 0.3f; fit_head(k, lie_put(&w, spots.p[i], thick), out, add(mul(x, cosf(a)), mul(y, sinf(a))), rr, nail); }
    }
    // The pin, peened over at both ends.
    float p = r * 0.52f, e = wide / 2.f;
    loft_turned(pin, v3(-e - p * 0.5f, Y(c), Z(c)), v3(1.f, 0.f, 0.f), v3(0.f, 0.f, 1.f), THE(V2s, v2(0.f, -p * 0.75f), v2(p * 0.9f, -p * 0.6f), v2(p * 1.45f, -p * 0.1f), v2(p * 1.45f, p * 0.35f), v2(p, p * 0.5f), v2(p, 2.f * e + p * 0.5f), v2(p * 1.45f, 2.f * e + p * 0.65f), v2(p * 1.45f, 2.f * e + p * 1.1f), v2(p * 0.9f, 2.f * e + p * 1.6f), v2(0.f, 2.f * e + p * 1.75f)), 18, 1.f, PLAIN);
}

/// A padlock hung by its shackle from a point, its face to -Y.
static void padlock(Loft *k, Loft *brass, V3 at, float wide, float bar) {
    Mem *m = k->m;
    float r = bar, w = wide / 2.f - r * 1.6f, leg = wide * 0.42f;
    V3 top = add(at, v3(0.f, 0.f, -r * 1.1f));
    V3s line = V3S(v3(-w, 0.f, -leg - w));
    for (int i = 0; i <= 16; i++) { float a = FPI - FPI * (float)i / 16.f; PUSH(m, line, v3(w * cosf(a), 0.f, -w + w * sinf(a))); }
    PUSH(m, line, v3(w, 0.f, -leg - w));
    BAR(k, loft_curve(m, MOVED(p, line, add(top, p)), 3), 20, t, r);
    // Its body: two plates and a band round them.
    float h = wide * 0.92f, deep = wide * 0.34f, e = wide * 0.03f;
    V3 c = add(top, v3(0.f, 0.f, -w - leg - h / 2.f + r * 0.6f));
    V2s o = fit_slab(m, wide, h, wide * 0.10f);
    for (size_t i = 0; i < o.n; i++) if (Y(o.p[i]) < 0.f) { float q = fabsf(X(o.p[i]) / (wide / 2.f)); Y(o.p[i]) -= wide * 0.10f * mostf(1.f - q * q, 0.f); }      // round below
    Lie back = WALL; back.at = add(c, v3(0.f, deep / 2.f, 0.f));
    fit_plate(k, &back, fit_within(m, o, e), (Faces2){0}, deep, e * 0.7f, LEVEL);
    V2s l = AGAIN(o);
    if (fit_area(l) < 0.f) ROUND_AGAIN(l);
    FOR(float, y, -deep / 2.f + e, deep / 2.f - e * 1.0f) loft_hoop(k, MOVED(p, l, add(c, v3(X(p), y, Y(p)))), v3(0.f, -1.f, 0.f), THE(V2s, v2(-e * 1.3f, -e), v2(0.f, -e), v2(0.f, e), v2(-e * 1.3f, e)), PLAIN);
    // A plate that swings over its keyhole.
    float q = wide * 0.17f;
    Lie face = WALL; face.at = add(c, v3(0.f, -deep / 2.f, -h * 0.04f));
    V2s key = {0}, full = fit_round(m, v2(0.f, q * 0.2f), q * 0.34f, 28);
    size_t cut = SIZE_MAX;
    // Into its slot: from the left of the round hole's foot down and up again at the right.
    for (size_t i = 0; i < full.n; i++) {
        V2 p = full.p[i];
        if (Y(p) < q * 0.2f && fabsf(X(p)) < q * 0.14f) continue;
        if (cut == SIZE_MAX && Y(p) < q * 0.2f && X(p) > 0.f) { cut = key.n; PUSH(m, key, v2(-q * 0.2f, -q * 0.75f)); PUSH(m, key, v2(q * 0.2f, -q * 0.75f)); }
        PUSH(m, key, p);
    }
    if (cut == SIZE_MAX) { PUSH(m, key, v2(-q * 0.2f, -q * 0.75f)); PUSH(m, key, v2(q * 0.2f, -q * 0.75f)); }
    fit_plate(brass, &face, fit_round(m, v2(0.f, 0.f), q * 1.25f, 40), THE(Faces2, key), wide * 0.02f, wide * 0.008f, LEVEL);
    FOR(float, a, 0.8f, 2.4f, 3.9f, 5.5f) fit_head(k, lie_put(&face, v2(cosf(a) * wide * 0.40f, sinf(a) * h * 0.38f), 0.f), v3(0.f, -1.f, 0.f), v3(1.f, 0.f, 0.f), wide * 0.028f, W("dome"));
}

/// An outline with a round hole over a slot that widens to its foot, as a key needs.
static V2s keyhole(Mem *m, float k) {
    float a0 = -FPI / 2.f + 0.42f;
    V2s l = LINE2(37, i, ({ float a = a0 + (FTAU - 0.84f) * (float)i / 36.f; v2(cosf(a) * k * 0.36f, k * 0.30f + sinf(a) * k * 0.36f); }));
    PUSH(m, l, v2(-k * 0.24f, -k * 0.72f)); PUSH(m, l, v2(k * 0.24f, -k * 0.72f));
    return l;
}

void fit_staple(Loft *k, V3 at, V3 x, V3 out, float wide, float high, float r) {
    Mem *m = k->m;
    float w = wide / 2.f;
    V3s l = V3S(add(mul(x, -w), mul(out, -r * 2.f)));
    for (int i = 0; i <= 14; i++) { float a = FPI - FPI * (float)i / 14.f; PUSH(m, l, add(mul(x, w * cosf(a)), mul(out, high - w - r + w * sinf(a)))); }
    PUSH(m, l, add(mul(x, w), mul(out, -r * 2.f)));
    BAR(k, loft_curve(m, MOVED(p, l, add(p, at)), 3), 12, t, r);
}

static const V3 BACK = {{0.f, -1.f, 0.f}}, RIGHT = {{1.f, 0.f, 0.f}}, UP = {{0.f, 0.f, 1.f}};

static void hasp(Loft *k, Loft *pin, float all, float wide, float thick, float open, Text lock, Text nail) {
    Mem *m = k->m;
    // Its hinge lies above, over a leaf of its own; its tongue comes down over the staple at the origin.
    Lie up = WALL, wall = WALL; up.at = v3(0.f, 0.f, all);
    float r = thick * 1.7f, bar = withinf(wide * 0.075f, 0.0018f, 0.005f), leaf = wide * 1.15f;
    // ---- the leaf above, and the staple's plate on the wall below
    V2s o = fit_slab(m, wide, leaf, wide * 0.10f);
    for (size_t i = 0; i < o.n; i++) Y(o.p[i]) += leaf / 2.f + r * 0.9f;
    fit_plate(k, &up, o, (Faces2){0}, thick, thick * 0.35f, LEVEL);
    float rr = withinf(wide * 0.075f, 0.0016f, 0.006f);
    FOR(V2, q, v2(-0.3f, 0.35f), v2(0.3f, 0.35f), v2(-0.3f, 0.85f), v2(0.3f, 0.85f)) fit_head(k, lie_put(&up, v2(wide * X(q), r + leaf * Y(q)), thick), BACK, v3(0.8f, 0.f, 0.6f), rr, nail);
    float foot = wide * 1.15f;
    fit_plate(k, &wall, fit_slab(m, wide * 0.98f, foot, wide * 0.14f), (Faces2){0}, thick, thick * 0.35f, LEVEL);
    // Let in flush where the shut tongue lies over them: standing up they came out through it.
    if (open > 0.3f) FOR(V2, q, v2(-0.34f, 0.38f), v2(0.34f, 0.38f), v2(-0.34f, -0.38f), v2(0.34f, -0.38f)) fit_head(k, lie_put(&wall, v2(wide * X(q), foot * Y(q)), thick), BACK, v3(0.6f, 0.f, 0.8f), rr * 0.8f, nail);
    float high = thick * 2.f + bar * 4.6f;
    fit_staple(k, v3(0.f, -thick, 0.f), UP, BACK, wide * 0.34f, high, bar);
    // ---- the tongue, hung from the hinge, with a slot for the staple
    V3 c = v3(0.f, -r, all);
    float s = sinf(open), g = cosf(open);
    V3 y = v3(0.f, -s, -g), x = v3(-1.f, 0.f, 0.f), out = cross(x, y);
    float l = all + wide * 0.62f, half = wide * 0.5f;
    // It lies on the staple's plate below, on the wall's face at its hinge.
    Lie w = {add(c, mul(out, -r + thick * 1.02f)), x, y};
    V2s right = loft_flat_of(m, loft_curve(m, V3S(v3(half * 0.98f, r, 0.f), v3(half * 0.72f, all * 0.35f, 0.f), v3(half * 0.72f, all * 0.55f, 0.f), v3(half * 0.98f, all - wide * 0.42f, 0.f), v3(half * 0.98f, all + wide * 0.12f, 0.f), v3(half * 0.62f, l - wide * 0.12f, 0.f), v3(half * 0.22f, l, 0.f), v3(0.f, l + wide * 0.03f, 0.f)), 6));
    V2s slot = fit_slab(m, bar * 3.4f, wide * 0.34f + bar * 3.6f, bar * 1.7f);
    for (size_t i = 0; i < slot.n; i++) Y(slot.p[i]) += all;
    fit_plate(k, &w, fit_both(m, right), THE(Faces2, slot), thick, thick * 0.35f, LEVEL);
    // A lip to lift it by.
    loft_touched(k, 0.9f);
    BAR(k, loft_curve(m, V3S(lie_put(&w, v2(-half * 0.26f, l - wide * 0.05f), thick * 0.7f), lie_put(&w, v2(0.f, l + wide * 0.015f), thick * 1.5f), lie_put(&w, v2(half * 0.26f, l - wide * 0.05f), thick * 0.7f)), 8), 10, t, bar * 0.8f);
    loft_touched(k, 0.f);
    float gap = wide * 0.01f, each = (wide - gap * 4.f) / 5.f;
    for (int i = 0; i < 5; i++) {
        float from = -wide / 2.f + (each + gap) * (float)i;
        loft_turned(k, v3(from, Y(c), Z(c)), RIGHT, UP, THE(V2s, v2(r * 0.86f, 0.f), v2(r, r * 0.12f), v2(r, each - r * 0.12f), v2(r * 0.86f, each)), 22, 1.f, PLAIN);
        V3 y0 = i % 2 ? y : UP, o0 = i % 2 ? out : BACK;
        float lift = i % 2 ? thick * 1.02f : 0.f;
        #define P(a, b) add(q_, add(mul(o0, a), mul(y0, b)))
        #define WEB(at) ({ V3 q_ = v3(at, Y(c), Z(c)); V3S(P(-r + lift, 0.f), P(-r + lift, r * 1.05f), P(-r + lift + thick, r * 1.05f), P(-r + lift + thick, 0.f)); })
        V3s a = WEB(from + r * 0.1f), b = WEB(from + each - r * 0.1f);
        #undef WEB
        #undef P
        bool turn = dot(cross(sub(a.p[1], a.p[0]), sub(b.p[0], a.p[0])), neg(o0)) < 0.f;
        loft_rings(k, turn ? THE(Rows, b, a) : THE(Rows, a, b), true, false, PLAIN);
    }
    float p = r * 0.5f;
    loft_turned(pin, v3(-wide / 2.f - p * 0.4f, Y(c), Z(c)), RIGHT, UP, THE(V2s, v2(0.f, -p * 0.7f), v2(p * 1.35f, -p * 0.2f), v2(p * 1.35f, p * 0.3f), v2(p, p * 0.4f), v2(p, wide + p * 0.4f), v2(p * 1.35f, wide + p * 0.5f), v2(p * 1.35f, wide + p), v2(0.f, wide + p * 1.5f)), 16, 1.f, PLAIN);
    // ---- what is through the staple
    V3 eye = v3(0.f, -thick - high + bar * 2.1f + wide * 0.05f, 0.f);
    if (IS(lock, "padlock")) padlock(k, pin, add(eye, v3(0.f, 0.f, 0.f)), wide * 1.25f, bar * 0.95f);
    else if (IS(lock, "pin")) {
        BAR(pin, loft_curve(m, V3S(add(eye, v3(-wide * 0.42f, 0.f, 0.f)), add(eye, v3(0.f, 0.f, 0.f)), add(eye, v3(wide * 0.34f, 0.f, 0.f)), add(eye, v3(wide * 0.44f, 0.f, -wide * 0.10f))), 6), 12, t, bar * (1.05f - 0.35f * t));
        join_ring(pin, add(eye, v3(-wide * 0.42f - bar * 2.1f, 0.f, -bar)), v3(0.f, 1.f, 0.f), bar * 2.4f, bar * 0.5f);
    }
}

static void pin_of(Loft *k, float x, float bar, float stand) {
    float p = bar * 0.62f, l = bar * 4.3f;
    loft_turned(k, v3(x - l / 2.f, -stand, 0.f), RIGHT, UP, THE(V2s, v2(0.f, -p * 0.5f), v2(p * 1.3f, -p * 0.2f), v2(p * 1.3f, p * 0.4f), v2(p, p * 0.5f), v2(p, l - p * 0.5f), v2(p * 1.3f, l - p * 0.4f), v2(p * 1.3f, l + p * 0.2f), v2(0.f, l + p * 0.5f)), 16, 1.f, PLAIN);
}

/// The roses a handle's eyes are on, and the eyes: a cheek each side of the bar, with a pin.
static void hung(Loft *k, float x, float bar, Text nail) {
    Mem *m = k->m;
    float eye = bar * 1.9f, stand = eye + bar * 0.35f, rr = bar * 0.42f;
    Lie wall = WALL;
    V2s o = fit_slab(m, bar * 6.0f, bar * 7.8f, bar * 2.6f);
    for (size_t i = 0; i < o.n; i++) X(o.p[i]) += x;
    fit_plate(k, &wall, o, (Faces2){0}, bar * 0.34f, bar * 0.14f, LEVEL);
    SIDES(y) fit_head(k, lie_put(&wall, v2(x, y * bar * 2.75f), bar * 0.34f), BACK, v3(0.7f, 0.f, 0.7f), rr, nail);
    SIDES(s) {
        // Round over the pin, square to the plate.
        V2s cheek = LINE2(21, i, ({ float a = FPI * (float)i / 20.f; v2(cosf(a) * eye * 0.80f, stand + sinf(a) * eye * 0.80f); }));
        APPEND(cheek, THE(V2s, v2(-eye * 0.86f, stand * 0.45f), v2(-eye * 1.30f, 0.f), v2(eye * 1.30f, 0.f), v2(eye * 0.86f, stand * 0.45f)));
        float t = bar * 0.95f, at = x + s * bar * 1.62f;
        // Its face looks along the bar's own axis.
        Lie way = {v3(at - t / 2.f, 0.f, 0.f), UP, BACK};
        fit_plate(k, &way, cheek, (Faces2){0}, t, t * 0.25f, LEVEL);
    }
    // The end of the bow, forged into an eye round the pin: it fills the room between the cheeks.
    loft_turned(k, v3(x - bar * 1.1f, -stand, 0.f), RIGHT, UP, THE(V2s, v2(bar * 0.5f, 0.f), v2(bar * 1.30f, 0.f), v2(bar * 1.42f, bar * 0.14f), v2(bar * 1.42f, bar * 2.06f), v2(bar * 1.30f, bar * 2.2f), v2(bar * 0.5f, bar * 2.2f)), 28, 1.f, PLAIN);
}

static void handle(Loft *k, Loft *trim, Text kind, float wide, float bar, float open, Text nail) {
    Mem *m = k->m;
    float w = wide / 2.f, eye = bar * 1.9f, stand = eye + bar * 0.35f, rr = bar * 0.42f, s = sinf(open), c = cosf(open);
    Lie wall = WALL; V3 at = v3(0.f, -stand, 0.f);
    if (IS(kind, "bar")) {
        // A bow fixed at both ends.
        V3s l = loft_fair(m, THE(V3s, v3(-w, 0.f, 0.f), v3(-w, -bar * 3.4f, 0.f), v3(-w * 0.72f, -bar * 5.0f, 0.f), v3(0.f, -bar * 5.4f, 0.f), v3(w * 0.72f, -bar * 5.0f, 0.f), v3(w, -bar * 3.4f, 0.f), v3(w, 0.f, 0.f)), 14);
        loft_touched(k, 0.85f);
        BAR(k, l, 22, t, bar * (0.86f + 0.24f * sinf(FPI * t)));
        loft_touched(k, 0.f);
        FOR(float, x, -w, w) {
            fit_plate(k, &wall, fit_round(m, v2(x, 0.f), bar * 2.6f, 40), (Faces2){0}, bar * 0.34f, bar * 0.14f, LEVEL);
            loft_turned(trim, v3(x, 0.f, 0.f), BACK, RIGHT, THE(V2s, v2(bar * 1.5f, bar * 0.3f), v2(bar * 1.5f, bar * 0.7f), v2(bar * 1.25f, bar * 1.0f), v2(bar * 0.9f, bar * 1.1f)), 24, 1.f, PLAIN);
            FOR(float, a, 0.8f, 2.35f, 3.93f, 5.5f) fit_head(k, lie_put(&wall, v2(x + cosf(a) * bar * 2.02f, sinf(a) * bar * 2.02f), bar * 0.34f), BACK, v3(0.7f, 0.f, 0.7f), rr * 0.8f, nail);
        }
        return;
    }
    if (IS(kind, "ring")) {
        hung(k, 0.f, bar, nail);
        V3 y = v3(0.f, -s, -c);
        float r = w - bar; size_t n = fit_steps(r);
        V3s line = LINE(n, i, ({ float a = (float)i / (float)n * FTAU; add(at, add(v3(sinf(a) * r, 0.f, 0.f), mul(y, r - cosf(a) * r))); }));
        loft_touched(k, 0.85f);
        loft_hoop(k, line, cross(RIGHT, y), join_wire(m, bar * 0.92f, 22), SMOOTH);
        loft_touched(k, 0.f);
        pin_of(trim, 0.f, bar, stand);
        return;
    }
    // Two eyes, and a bow that hangs down from them (a drop) or a deep one that stands over (a bail).
    bool bail = IS(kind, "bail");
    FOR(float, x, -w, w) { hung(k, x, bar, nail); pin_of(trim, x, bar, stand); }
    V3 y = v3(0.f, -s, bail ? c : -c);
    float deep = bail ? wide * 0.62f : wide * 0.36f;
    #define P(x, d) add(at, add(v3(x, 0.f, 0.f), mul(y, d)))
    V3s l;
    if (bail) {
        float leg = deep - w * 0.98f;
        l = V3S(P(-w, 0.f));
        for (int i = 0; i <= 72; i++) { float a = FPI * (float)i / 72.f, s1 = sinf(a), c1 = cosf(a); PUSH(m, l, P(-w * c1, leg + (deep - leg) * s1)); }
        PUSH(m, l, P(w, 0.f));
    } else l = loft_fair(m, THE(V3s, P(-w, 0.f), P(-w * 1.03f, deep * 0.38f), P(-w * 0.84f, deep * 0.78f), P(-w * 0.42f, deep * 0.97f), P(0.f, deep), P(w * 0.42f, deep * 0.97f), P(w * 0.84f, deep * 0.78f), P(w * 1.03f, deep * 0.38f), P(w, 0.f)), 12);
    #undef P
    loft_touched(k, 0.85f);
    BAR(k, l, 22, t, bar * (0.80f + 0.32f * sq(sinf(FPI * t))));
    loft_touched(k, 0.f);
    // Where the hand takes it: thicker there, between two beads, all on the bow as it bends.
    Floats far = {0}; float run = 0.f; PUSH(m, far, 0.f);
    for (size_t i = 1; i < l.n; i++) { run += len(sub(l.p[i], l.p[i - 1])); PUSH(m, far, run); }
    #define ON(d) ({ float d_ = (d); size_t i_ = 0; while (i_ < far.n && far.p[i_] < d_) i_++; i_ = few(i_, 1, far.n - 1); V3 a_ = l.p[i_ - 1], b_ = l.p[i_]; \
        (Out){add(a_, mul(sub(b_, a_), withinf((d_ - far.p[i_ - 1]) / mostf(far.p[i_] - far.p[i_ - 1], 1e-9f), 0.f, 1.f))), unit(sub(b_, a_))}; })
    float half = leastf(w * 0.30f, 0.05f);
    V3s hold = LINE(25, i, ON(run / 2.f + half * ((float)i / 12.f - 1.f)).p);
    loft_touched(k, 0.85f);
    BAR(k, hold, 22, t, bar * (1.36f + 0.5f * sqrtf(mostf(sinf(FPI * t), 0.f))));
    loft_touched(k, 0.f);
    SIDES(x) { Out o = ON(run / 2.f + half * x); loft_turned(trim, o.p, o.n, cross(RIGHT, y), THE(V2s, v2(bar * 0.9f, -bar * 0.9f), v2(bar * 1.62f, -bar * 0.62f), v2(bar * 1.9f, 0.f), v2(bar * 1.62f, bar * 0.62f), v2(bar * 0.9f, bar * 0.9f)), 32, 1.f, PLAIN); }
    #undef ON
}

static void shield(Loft *k, Loft *trim, const RFittingKeyhole *f) {
    Mem *m = k->m;
    float w = (float)f->wide, h = (float)f->tall, t = (float)f->thick, q = w * 0.26f;
    Lie wall = WALL;
    // A shield whose sides are drawn in, a raised rim along it, and a boss round the hole.
    V2s right = loft_flat_of(m, loft_curve(m, V3S(v3(0.f, -h / 2.f, 0.f), v3(w * 0.20f, -h * 0.40f, 0.f), v3(w * 0.40f, -h * 0.22f, 0.f), v3(w * 0.42f, 0.f, 0.f), v3(w * 0.38f, h * 0.18f, 0.f), v3(w * 0.50f, h * 0.40f, 0.f), v3(w * 0.34f, h * 0.47f, 0.f), v3(w * 0.14f, h * 0.43f, 0.f), v3(0.f, h * 0.50f, 0.f)), 7));
    fit_plate(k, &wall, fit_both(m, right), THE(Faces2, keyhole(m, q)), t, t * 0.4f, LEVEL);
    V2s o = fit_both(m, right);
    if (fit_area(o) < 0.f) ROUND_AGAIN(o);
    o = fit_within(m, o, w * 0.055f); ROUND_AGAIN(o);
    loft_hoop(k, MOVED(p, o, lie_put(&wall, p, t)), BACK, join_wire(m, w * 0.014f, 8), SMOOTH);
    o = fit_within(m, keyhole(m, q), -w * 0.035f); ROUND_AGAIN(o);
    loft_hoop(trim, MOVED(p, o, lie_put(&wall, p, t)), BACK, join_wire(m, w * 0.020f, 8), SMOOTH);
    FOR(V2, p, v2(0.f, h * 0.385f), v2(0.f, -h * 0.385f), v2(-w * 0.37f, h * 0.335f), v2(w * 0.37f, h * 0.335f)) fit_head(k, lie_put(&wall, p, t), BACK, v3(0.8f, 0.f, 0.6f), withinf(w * 0.035f, 0.0012f, 0.005f), f->head);
}

void fit_parts(const RFitting *f, Loft o[2]) {
    Loft *k = &o[0], *p = &o[1];
    switch (f->is) {
    case FITTING_HINGE: { const RFittingHinge *h = &f->hinge; hinge(k, p, h->kind, (float)h->long_, (float)h->wide, (float)h->thick, rad((float)h->open), h->knuckles, h->head); return; }
    case FITTING_HASP: { const RFittingHasp *h = &f->hasp; hasp(k, p, (float)h->long_, (float)h->wide, (float)h->thick, rad((float)h->open), h->lock, h->head); return; }
    case FITTING_HANDLE: { const RFittingHandle *h = &f->handle; handle(k, p, h->kind, (float)h->wide, (float)h->bar, rad((float)h->open), h->head); return; }
    default: shield(k, p, &f->keyhole);
    }
}
