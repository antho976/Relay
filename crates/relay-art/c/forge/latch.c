// What a strap runs through: side release buckle, ladder lock, slider, rings, a snap hook, a frame buckle with its tongue, a carabiner. All to the
// strap's breadth, with the bars it goes round where they are and nothing between them that it would have to go through.
#include "forge/belay.h"

const char *const LATCH_KINDS[9] = {"side", "frame", "ladder", "slider", "ring", "loop", "d-ring", "hook", "carabiner"};
enum { SIDE, FRAME, LADDER, SLIDER, RING, LOOP, D_RING, HOOK, CARABINER };
static int which(Text kind) { for (size_t i = 0; i < COUNT(LATCH_KINDS); i++) if (IS(kind, LATCH_KINDS[i])) return (int)i; return -1; }
/// A buckle for a strap twice as broad is not twice as thick.
static float by_of(float wide) { return withinf(powf(wide / 0.025f, 0.65f), 0.45f, 2.4f); }

bool latch_of(Text kind, float wide, float thick, Latch *out) {
    const float k = by_of(wide), h = wide / 2.f, r = mostf(0.0016f * k, thick * 0.7f); const int is = which(kind);
    switch (is) {
    case SIDE: *out = (Latch){-0.0330f * k, 0.0215f * k, 0.0046f * k, 0.0019f * k, 0.0016f * k, 0.0345f * k, wide + 0.010f * k, .plastic = true, .loose = true}; break;
    case LADDER: *out = (Latch){-0.0122f * k, 0.0032f * k, 0.0036f * k, 0.0015f * k, 0.0015f * k, 0.0150f * k, wide + 0.0075f * k, .plastic = true, .loose = true}; break;
    case SLIDER: *out = (Latch){0.f, 0.f, 0.0016f * k, 0.0015f * k, 0.0015f * k, 0.0112f * k, wide + 0.0075f * k, .plastic = true, .whole = true}; break;
    case FRAME: { const float f = h * 0.66f + 0.0035f * k; *out = (Latch){-f, -f, r + thick * 1.15f, r, r, f + r, wide + 5.f * r, .belt = true, .loose = true}; break; }
    case RING: *out = (Latch){-(h * 0.92f + r), h * 0.92f + r, r, r, r, h + 2.f * r, wide + 4.f * r, .plastic = false}; break;
    case LOOP: *out = (Latch){-(0.0062f * k + r), 0.0062f * k + r, r, r, r, 0.0062f * k + 2.f * r, wide + 4.f * r, .plastic = false}; break;
    case D_RING: *out = (Latch){0.f, 0.f, r, r, r, h * 0.72f + r * 2.f, wide + 4.f * r, .plastic = false}; break;
    case HOOK: *out = (Latch){0.f, 0.f, r, r, r, 0.0165f * k + r * 3.f, wide + 4.f * r, .plastic = false}; break;
    case CARABINER: *out = (Latch){0.f, 0.f, 0.0045f * k, 0.0045f * k, 0.0045f * k, 0.045f * k, 0.052f * k, .plastic = false}; break;
    default: return false;
    }
    return true;
}

/// An outline given for its half over the middle line, from its left to its right, and the same under it.
static V2s both(Mem *m, V2s top) { V2s l = AGAIN(top); for (size_t i = top.n; i-- > 0;) if (fabsf(Y(top.p[i])) > 1e-6f) PUSH(m, l, v2(X(top.p[i]), -Y(top.p[i]))); return l; }
/// The corners of an outline taken off round, each by as much as fits.
static V2s eased_off(Mem *m, V2s l, float r) {
    V2s o = {0}; const size_t n = l.n;
    for (size_t i = 0; i < n; i++) {
        const V2 a = l.p[(i + n - 1) % n], b = l.p[i], c = l.p[(i + 1) % n]; const float la = hypotf(X(a) - X(b), Y(a) - Y(b)), lc = hypotf(X(c) - X(b), Y(c) - Y(b)), q = leastf(r, leastf(la, lc) * 0.45f);
        const V2 p = v2(X(b) + (X(a) - X(b)) * q / mostf(la, 1e-9f), Y(b) + (Y(a) - Y(b)) * q / mostf(la, 1e-9f)), s = v2(X(b) + (X(c) - X(b)) * q / mostf(lc, 1e-9f), Y(b) + (Y(c) - Y(b)) * q / mostf(lc, 1e-9f));
        for (int j = 0; j <= 4; j++) { const float t = (float)j / 4.f, u = 1.f - t; PUSH(m, o, v2(u * u * X(p) + 2.f * u * t * X(b) + t * t * X(s), u * u * Y(p) + 2.f * u * t * Y(b) + t * t * Y(s))); }
    }
    return o;
}
static V2s slab_at(Mem *m, float x, float y, float w, float h, float r) { return EACH_OF(V2s, q, fit_slab(m, w, h, r), v2(X(q) + x, Y(q) + y)); }
static Lie over(const Lie *w, float h) { Lie o = *w; o.at = lie_put(w, v2(0.f, 0.f), h); return o; }
/// A plate from height `low` on, both its edges eased: what is seen of a moulded or a pressed part.
static void slab(Loft *k, const Lie *w, V2s outline, Faces2 holes, float low, float thick, float ease) {
    Mem *m = k->m; const float half = thick / 2.f; const Lie up = over(w, low + half); const Lie down = {up.at, w->x, neg(w->y)};
    fit_plate(k, &up, outline, holes, half, ease, LEVEL);
    #define UNDER(l) ({ V2s t_ = EACH_OF(V2s, q_, l, v2(X(q_), -Y(q_))); ROUND_AGAIN(t_); t_; })
    fit_plate(k, &down, UNDER(outline), EACH_OF(Faces2, h, holes, UNDER(h)), half, ease, LEVEL);
    #undef UNDER
}
/// A round bar across, its ends in what holds it.
static void bar(Loft *k, const Lie *w, float x, float high, float r, float half) { Mem *m = k->m; BAR(k, V3S(lie_put(w, v2(x, -half), high), lie_put(w, v2(x, 0.f), high), lie_put(w, v2(x, half), high)), hitch_sides(r), t, r); }
/// A wire bent through places, closed: ring, D, frame.
static void bent(Loft *k, const Lie *w, V2s line, float high, float r) { Mem *m = k->m; loft_hoop(k, MOVED(q, line, lie_put(w, q, high)), lie_out(w), join_wire(m, r, hitch_sides(r)), SMOOTH); }

static void side(Loft *k, const Lie *w, float b, float wide) {
    Mem *m = k->m; const float h = wide / 2.f + 0.005f * b, d = 0.0044f * b;
    #define P(x, y) v2((x) * b, y)
    // The half that takes the other in: open at its sides, where the prongs come out.
    slab(k, w, eased_off(m, both(m, V2S(P(-0.0196f, h - 0.0006f * b), P(-0.0120f, h), P(-0.0106f, h - d), P(0.0016f, h - d), P(0.0032f, h), P(0.0092f, h - 0.0004f * b), P(0.0104f, h * 0.55f), P(0.0084f, h * 0.36f))), 0.0016f * b), (Faces2){0}, 0.f, 0.0092f * b, 0.0011f * b);
    slab(k, w, slab_at(m, -0.0052f * b, 0.f, 0.0150f * b, wide * 0.56f, 0.0024f * b), (Faces2){0}, 0.0088f * b, 0.0012f * b, 0.0005f * b);
    // Its bar, and the cheeks that carry it.
    slab(k, w, slab_at(m, -0.0262f * b, 0.f, 0.0170f * b, 2.f * h - 0.0012f * b, 0.0028f * b), THE(Faces2, slab_at(m, -0.0246f * b, 0.f, 0.0078f * b, wide + 0.0010f * b, 0.0010f * b)), 0.0024f * b, 0.0046f * b, 0.0010f * b);
    // The half that is pushed in: its frame, the bar a strap is drawn over, the lip that holds it, two prongs with ribs for the thumbs.
    slab(k, w, slab_at(m, 0.0212f * b, 0.f, 0.0208f * b, 2.f * h - 0.0008f * b, 0.0030f * b), THE(Faces2, slab_at(m, 0.0216f * b, 0.f, 0.0134f * b, wide + 0.0012f * b, 0.0010f * b)), 0.0020f * b, 0.0052f * b, 0.0011f * b);
    bar(k, w, 0.0215f * b, 0.0046f * b, 0.0016f * b, h - 0.0010f * b);
    SIDES(s) {
        V2s lug = V2S(P(-0.0100f, h - d - 0.0010f * b), P(-0.0092f, h - 0.0012f * b), P(-0.0050f, h + 0.0012f * b), P(-0.0006f, h + 0.0002f * b), P(0.0010f, h - 0.0030f * b), P(0.0120f, h - 0.0034f * b), P(0.0120f, h - d - 0.0030f * b), P(-0.0060f, h - d - 0.0030f * b));
        if (s < 0.f) { for (size_t i = 0; i < lug.n; i++) lug.p[i].c[1] = -lug.p[i].c[1]; } else ROUND_AGAIN(lug);
        slab(k, w, eased_off(m, lug, 0.0014f * b), (Faces2){0}, 0.0020f * b, 0.0052f * b, 0.0009f * b);
        for (int i = -1; i <= 1; i++) { const float x = (-0.0050f + 0.0017f * (float)i) * b, y = s * (h + 0.0009f * b - 0.0004f * b * (float)(i * i)); BAR(k, V3S(lie_put(w, v2(x, y), 0.0032f * b), lie_put(w, v2(x, y), 0.0060f * b)), 7, t, 0.00055f * b); }
    }
    #undef P
}

static void ladder(Loft *k, const Lie *w, float b, float wide) {
    Mem *m = k->m; const float all = wide + 0.0072f * b;
    slab(k, w, slab_at(m, 0.f, 0.f, 0.0284f * b, all, 0.0032f * b), THE(Faces2, slab_at(m, -0.0001f * b, 0.f, 0.0212f * b, wide + 0.0012f * b, 0.0009f * b)), 0.0014f * b, 0.0040f * b, 0.0010f * b);
    slab(k, w, slab_at(m, -0.0046f * b, 0.f, 0.0021f * b, all - 0.0030f * b, 0.0008f * b), (Faces2){0}, 0.0016f * b, 0.0034f * b, 0.0004f * b);
    bar(k, w, 0.0032f * b, 0.0036f * b, 0.0015f * b, all / 2.f - 0.0012f * b);
    // The lip a thumb lifts to let it run.
    const Lie lip = {lie_put(w, v2(0.0122f * b, 0.f), 0.0044f * b), unit(add(mul(w->x, 0.90f), mul(lie_out(w), 0.43f))), w->y};
    slab(k, &lip, slab_at(m, 0.0030f * b, 0.f, 0.0076f * b, wide * 0.72f, 0.0022f * b), (Faces2){0}, -0.0012f * b, 0.0022f * b, 0.0007f * b);
}

static void slider(Loft *k, const Lie *w, float b, float wide) {
    Mem *m = k->m; const float all = wide + 0.0072f * b;
    slab(k, w, slab_at(m, 0.f, 0.f, 0.0216f * b, all, 0.0030f * b), THE(Faces2, slab_at(m, 0.f, 0.f, 0.0154f * b, wide + 0.0012f * b, 0.0010f * b)), 0.f, 0.0031f * b, 0.0009f * b);
    bar(k, w, 0.f, 0.0016f * b, 0.0015f * b, all / 2.f - 0.0012f * b);
}

/// A snap hook on its eye: the strap round the eye's bar, a barrel that turns, the hook with its thumb bolt.
static void hook(Loft *k, const Lie *w, float b, float wide, float r) {
    Mem *m = k->m; const float h = wide / 2.f + r * 1.3f, e = 0.0075f * b, big = 0.0062f * b, q = r * 1.1f, deep = big * 1.5f;
    #define A(x, y) lie_put(w, v2(x, y), r)
    bent(k, w, eased_off(m, V2S(v2(0.f, -h), v2(e * 0.55f, -h), v2(e, -h * 0.42f), v2(e, h * 0.42f), v2(e * 0.55f, h), v2(0.f, h)), 0.0035f * b), r, r);
    loft_turned(k, A(e - r * 0.4f, 0.f), w->x, w->y, THE(V2s, v2(r * 1.5f, 0.f), v2(r * 2.1f, r * 0.5f), v2(r * 2.1f, r * 2.6f), v2(r * 1.7f, r * 3.0f), v2(r * 1.7f, r * 3.4f), v2(r * 2.2f, r * 3.8f), v2(r * 2.0f, r * 5.2f), v2(r * 1.2f, r * 5.8f)), 24, 1.f, PLAIN);
    const float x = e + r * 5.f; V3s line = V3S(A(x, 0.f), A(x + big * 0.4f, big * 0.65f), A(x + big * 1.1f, big), A(x + big * 1.1f + deep * 0.5f, big));
    for (int i = 0; i <= 14; i++) { const float a = FPI / 2.f - (FPI * 1.12f) * (float)i / 14.f; PUSH(m, line, A(x + big * 1.1f + deep + cosf(a) * big, sinf(a) * big)); }
    line = loft_curve(m, line, 3);
    BAR(k, line, hitch_sides(q), t, q * (1.12f - 0.30f * t));
    // The gate closes it from the barrel to the tip.
    const V3 tip = LAST(line), root_ = A(x - r * 0.2f, -big * 0.42f);
    BAR(k, V3S(root_, lerp(root_, tip, 0.5f), lerp(root_, tip, 0.97f)), hitch_sides(q * 0.7f), t, q * 0.72f);
    BAR(k, V3S(lerp(root_, tip, 0.35f), add(lerp(root_, tip, 0.35f), mul(w->y, -q * 2.f))), 14, t, q * 0.8f);
    #undef A
}

static void carabiner(Loft *k, const Lie *w, float b) {
    Mem *m = k->m; const float r = 0.0045f * b, l = 0.040f * b, big = 0.0205f * b, small = 0.0125f * b;
    // A D: its long side straight, the gate opposite.
    V2s d = {0};
    FOR(V3, q, v3(l - small, -small * 1.05f, small), v3(l - big * 0.72f, big * 0.55f, big * 0.72f), v3(-l + big * 0.9f, big * 0.42f, big * 0.9f), v3(-l + small, -small * 1.05f, small)) {
        static const float FROM[4] = {-90.f, -10.f, 72.f, 188.f}, TO[4] = {-14.f, 72.f, 184.f, 270.f};
        for (int i = 0; i <= 8; i++) { const float a = rad(FROM[q_i] + (TO[q_i] - FROM[q_i]) * (float)i / 8.f); PUSH(m, d, v2(X(q) + cosf(a) * Z(q), Y(q) + sinf(a) * Z(q))); }
    }
    bent(k, w, d, r, r);
    // The gate's hinge, its nose, and the seam a finger feels.
    const V2 a = v2(l * 0.36f, big * 1.18f), c = v2(-l * 0.42f, big * 1.28f);
    FOR(V2, q, a, c) { const V3 at = lie_put(w, q, r), n = lie_out(w); loft_turned(k, mad(at, n, -r * 1.12f), n, w->x, THE(V2s, v2(r * 0.42f, 0.f), v2(r * 0.5f, r * 0.08f), v2(r * 0.5f, r * 2.16f), v2(r * 0.42f, r * 2.24f)), 18, 1.f, PLAIN); }
}

void latch_make(Loft *k, Text kind, const Lie *w, float wide, float thick) {
    Mem *m = k->m; Latch l; if (!latch_of(kind, wide, thick, &l)) return;
    const float b = by_of(wide), r = l.r, h = wide / 2.f + r * 1.25f;
    switch (which(kind)) {
    case SIDE: side(k, w, b, wide); break;
    case LADDER: ladder(k, w, b, wide); break;
    case SLIDER: slider(k, w, b, wide); break;
    case RING: { const size_t n = fit_steps(l.right); bent(k, w, fit_round(m, v2(0.f, 0.f), l.right, n), r, r); break; }
    case LOOP: bent(k, w, EACH_OF(V2s, q, fit_slab(m, 2.f * l.right, 2.f * h, 0.004f * b), q), r, r); break;
    case D_RING: {
        V2s d = V2S(v2(0.f, -h)); const float deep = wide / 2.f * 0.72f + r; PUSH(m, d, v2(0.f, h));
        for (int i = 0; i <= 24; i++) { const float a = FPI / 2.f - FPI * (float)i / 24.f; PUSH(m, d, v2(deep * powf(mostf(cosf(a), 0.f), 0.8f) + r * 0.9f, sinf(a) * h)); }
        bent(k, w, eased_off(m, d, 0.0022f * b), r, r);
        break;
    }
    case HOOK: hook(k, w, b, wide, r); break;
    case CARABINER: carabiner(k, w, b); break;
    case FRAME: {
        // The left half round the bar at x0, the right one under the far side at x1 and over that bar; the tongue on the same bar, up through its hole and
        // down on the far side.
        const float x0 = l.left, x1 = -l.left, z = l.high, q = r * 0.78f, top = z + r + thick * 2.1f, mid = top * 0.62f + thick + q;
        bent(k, w, eased_off(m, V2S(v2(x0, -h), v2(x1, -h), v2(x1, h), v2(x0, h)), 0.0042f * b), z, r);
        BAR(k, loft_curve(m, V3S(lie_put(w, v2(x0 + r * 0.3f, 0.f), z - r - q * 0.8f), lie_put(w, v2(x0 - r - q * 0.7f, 0.f), z), lie_put(w, v2(x0 + r * 0.4f, 0.f), z + r + q), lie_put(w, v2(x0 + (x1 - x0) * 0.36f, 0.f), mid), lie_put(w, v2(x0 + (x1 - x0) * 0.72f, 0.f), z + r * 0.9f + q * 1.6f + thick * 0.4f), lie_put(w, v2(x1 + r * 0.5f, 0.f), z + r + q * 0.75f)), 5), hitch_sides(q), t, q * (1.05f - 0.25f * t));
        break;
    }
    default: break;
    }
}
