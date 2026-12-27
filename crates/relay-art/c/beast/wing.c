// src/rig/beast/wing.rs in C: wings of skin: an arm, long fingers from its wrist, and a membrane between them, before the arm and back to the
// flank. Each place of the membrane hangs on the fingers it is between, so that it folds as they do.
#include "beast/work.h"

const char *const wing_LEFT[WING_BONES] = {"wing_01_l", "wing_02_l", "wing_a1_l", "wing_a2_l", "wing_b1_l", "wing_b2_l", "wing_c1_l", "wing_c2_l", "wing_d1_l", "wing_d2_l"};
/// How far along a finger its second bone starts.
#define BEND 0.42f

BeastWing wing_times(const BeastWing *w, float size) {
    BeastWing o = *w;
    for (int k = 0; k < 3; k++) {
        float r = w->root.c[k];
        o.elbow.c[k] = r + (w->elbow.c[k] - r) * size;
        o.wrist.c[k] = r + (w->wrist.c[k] - r) * size;
        for (int i = 0; i < 4; i++) o.tips[i].c[k] = r + (w->tips[i].c[k] - r) * size;
    }
    for (int i = 0; i < 4; i++) o.thick[i] = w->thick[i] * sqrtf(size);
    return o;
}
static V3 finger(const BeastWing *g, int k, float s) {
    V3 w = joint(g->wrist), d = sub(joint(g->tips[k]), w);
    // Bowed a little toward the leading edge, and up.
    V3 bow = v3(0.f, -0.055f * len(d), 0.035f * len(d));
    return add(add(w, mul(d, s)), mul(bow, 4.f * s * (1.f - s)));
}
void wing_bones(const BeastWing *w, WingBone out[WING_BONES]) {
    static const char *const NAMES[8] = {"wing_a1_*", "wing_a2_*", "wing_b1_*", "wing_b2_*", "wing_c1_*", "wing_c2_*", "wing_d1_*", "wing_d2_*"};
    out[0] = (WingBone){"wing_01_*", "", joint(w->root)};
    out[1] = (WingBone){"wing_02_*", "wing_01_*", joint(w->elbow)};
    // The leading one goes on from the arm: the others are beside it.
    for (int k = 0; k < 4; k++) {
        out[2 + 2 * k] = (WingBone){NAMES[2 * k], "wing_02_*", joint(w->wrist)};
        out[3 + 2 * k] = (WingBone){NAMES[2 * k + 1], NAMES[2 * k], finger(w, k, BEND)};
    }
}
static void on_finger(Mem *m, const uint16_t *ids, int k, float s, float by, Shares *out) {
    float b = ease(0.5f + (s - BEND) / 0.16f);
    PUSH(m, *out, (Share){ids[2 + 2 * k], by * (1.f - b)});
    PUSH(m, *out, (Share){ids[3 + 2 * k], by * b});
}
/// Along the arm from the wrist (0) by the elbow to the root (1), and its bones there.
static V3 on_arm(const BeastWing *g, const uint16_t *ids, float v, Share held[2]) {
    V3 arm[3];
    wing_arm(g, arm);
    V3 r = arm[0], e = arm[1], w = arm[2];
    float a = len(sub(w, e)), b = len(sub(e, r)), x = v * (a + b), up = ease(0.5f + (x - a) / (0.30f * a));
    held[0] = (Share){ids[1], 1.f - up}, held[1] = (Share){ids[0], up};
    return x < a ? lerp(w, e, x / a) : lerp(e, r, (x - a) / b);
}

/// A place of a sheet and what it hangs on; and a grid of them, `n` rows on from the first and `m` across.
typedef struct { V3 at; Shares on; } Hung;
typedef struct { Hung *p; size_t n, cap; } HungList;
static V3 of_grid(const HungList *g, size_t m, size_t i, size_t j) { return AT(*g, i * (m + 1) + j).at; }
static void face(Mem *m, WingSheet *o, uint32_t a, uint32_t b, uint32_t c) { PUSH(m, o->skin.tris, (Tri){{a, b, c}}); }
static void rim(Mem *m, WingSheet *o, uint32_t back, uint32_t a, uint32_t b) { face(m, o, b, a, a + back), face(m, o, b, a + back, b + back); }
/// A grid of places made a thin body: both its faces and its rim.
static void shell(Mem *mem, WingSheet *out, const HungList *g, size_t n, size_t m, float thick) {
    uint32_t first = (uint32_t)out->skin.at.n, w = (uint32_t)m + 1, back = ((uint32_t)n + 1) * w, rows = (uint32_t)n, cols = (uint32_t)m;
    for (int s = 0; s < 2; s++) for (size_t i = 0; i <= n; i++) for (size_t j = 0; j <= m; j++) {
        V3 d = sub(of_grid(g, m, i < n ? i + 1 : n, j), of_grid(g, m, i ? i - 1 : 0, j)), e = sub(of_grid(g, m, i, j < m ? j + 1 : m), of_grid(g, m, i, j ? j - 1 : 0));
        PUSH(mem, out->skin.at, add(of_grid(g, m, i, j), mul(unit(cross(d, e)), (s ? -1.f : 1.f) * thick)));
        PUSH(mem, out->hang, AT(*g, i * (m + 1) + j).on);
    }
    for (uint32_t i = 0; i < rows; i++) for (uint32_t j = 0; j < cols; j++) {
        uint32_t a = first + i * w + j, b = a + w, c = b + 1, d = a + 1;
        face(mem, out, a, b, c), face(mem, out, a, c, d);
        face(mem, out, a + back, c + back, b + back), face(mem, out, a + back, d + back, c + back);
    }
    for (uint32_t i = 0; i < rows; i++) {
        uint32_t a = first + i * w;
        rim(mem, out, back, a, a + w), rim(mem, out, back, a + w + cols, a + cols);
    }
    for (uint32_t j = 0; j < cols; j++) {
        uint32_t a = first + rows * w + j, b = first + j;
        rim(mem, out, back, a, a + 1), rim(mem, out, back, b + 1, b);
    }
}
static size_t some(float n, float fine) { size_t k = place((double)roundf(n * fine)); return k > 3 ? k : 3; }
static Hung at_flank(Mem *m, V3s side, const SharesList *held, float u) {
    float x = u * (float)(side.n - 1);
    size_t i = place((double)x);
    if (i > side.n - 2) i = side.n - 2;
    float t = x - (float)i;
    Hung h = {.at = lerp(AT(side, i), AT(side, i + 1), t)};
    for (size_t e = 0; e < 2; e++) { Shares of = AT(*held, i + e); for (size_t k = 0; k < of.n; k++) PUSH(m, h.on, (Share){AT(of, k).bone, AT(of, k).by * (e ? t : 1.f - t)}); }
    return h;
}

/// The membrane. `side`: the places on the body's flank it is held at, from the root back, and their bones. `fine`: how many rows it is of,
/// beside the usual.
WingSheet wing_sheet(Mem *mem, const BeastWing *g, V3s side, SharesList held, const uint16_t ids[WING_BONES], float fine) {
    if (side.n < 2 || held.n != side.n) give_up("a wing held at fewer than two places");
    WingSheet out = {0};
    float thick = g->thick[3] * 0.16f;
    // ---- between the fingers
    for (int k = 0; k < 3; k++) {
        size_t n = some(14.f, fine), m = some(7.f, fine);
        HungList grid = {0};
        for (size_t i = 0; i <= n; i++) for (size_t j = 0; j <= m; j++) {
            float s = 0.02f + 0.98f * (float)i / (float)n, t = (float)j / (float)m, arch = 4.f * t * (1.f - t);
            float e = s * (1.f - 0.24f * powf(arch, 0.8f) * s * s);
            V3 a = finger(g, k, e), b = finger(g, k + 1, e);
            // It bellies up between them.
            V3 sag = mul(v3(0.f, 0.25f, 1.f), 0.055f * len(sub(a, b)) * arch * e);
            Hung h = {.at = add(lerp(a, b, t), sag)};
            on_finger(mem, ids, k, e, 1.f - t, &h.on);
            on_finger(mem, ids, k + 1, e, t, &h.on);
            PUSH(mem, grid, h);
        }
        shell(mem, &out, &grid, n, m, thick);
    }
    // ---- from the last finger and the arm to the flank
    size_t n = some(14.f, fine), m = some(12.f, fine);
    V3 tip = finger(g, 3, 1.f), end = at_flank(mem, side, &held, 1.f).at, wrist = finger(g, 3, 0.f), root = at_flank(mem, side, &held, 0.f).at;
    HungList grid = {0};
    for (size_t i = 0; i <= n; i++) for (size_t j = 0; j <= m; j++) {
        float u = (float)i / (float)n, v = (float)j / (float)m, arch = 4.f * v * (1.f - v), e = u * (1.f - 0.20f * arch * u * u);
        Share arm[2];
        V3 d = finger(g, 3, e), a = on_arm(g, ids, v, arm);
        Hung b = at_flank(mem, side, &held, e);
        // A patch with those four sides; the last one is the free edge.
        V3 loose = lerp(tip, end, v), sides = add(lerp(d, b.at, v), lerp(a, loose, e)), corners = lerp(lerp(wrist, tip, e), lerp(root, end, e), v);
        V3 sag = mul(v3(0.f, 0.2f, 1.f), 0.05f * len(sub(d, b.at)) * arch * e * (1.f - 0.5f * e));
        float near = powf(1.f - e, 2.2f) * (1.f - 0.6f * v * e);
        Hung h = {.at = add(sub(sides, corners), sag)};
        // At the flank itself it goes with the body alone.
        if (j == m) h.on = b.on;
        else {
            for (int k = 0; k < 2; k++) PUSH(mem, h.on, (Share){arm[k].bone, arm[k].by * near});
            on_finger(mem, ids, 3, e, (1.f - v) * (1.f - near), &h.on);
            for (size_t k = 0; k < b.on.n; k++) PUSH(mem, h.on, (Share){AT(b.on, k).bone, AT(b.on, k).by * v * (1.f - near)});
        }
        PUSH(mem, grid, h);
    }
    shell(mem, &out, &grid, n, m, thick);
    // ---- before the elbow
    n = some(4.f, fine);
    grid = (HungList){0};
    V3 r = joint(g->root), w = joint(g->wrist);
    for (size_t i = 0; i <= n; i++) for (size_t j = 0; j <= m; j++) {
        float u = (float)i / (float)n, v = (float)j / (float)m;
        Share arm[2];
        V3 a = on_arm(g, ids, v, arm), front = add(lerp(w, r, v), mul(v3(0.f, -0.10f, 0.02f), 4.f * v * (1.f - v) * len(sub(w, r)) * 0.4f));
        Hung h = {.at = lerp(front, a, u)};
        PUSH(mem, h.on, arm[0]);
        PUSH(mem, h.on, arm[1]);
        PUSH(mem, grid, h);
    }
    shell(mem, &out, &grid, n, m, thick);
    return out;
}

/// The fingers' bones under the skin, with a claw at the wrist.
WingSheet wing_fingers(Mem *m, const BeastWing *g, const uint16_t ids[WING_BONES], float fine) {
    WingSheet out = {0};
    size_t n = place((double)roundf(16.f * fine)), sides = place((double)roundf(8.f * fine));
    n = n > 7 ? n : 7, sides = sides < 5 ? 5 : sides > 10 ? 10 : sides;
    for (int k = 0; k < 4; k++) {
        V3s line = {0};
        struct { Row2 *p; size_t n, cap; } r = {0};
        for (size_t i = 0; i <= n; i++) {
            float s = (float)i / (float)n;
            PUSH(m, line, finger(g, k, s));
            // Thick at its root and a little at its joint.
            float t = g->thick[3] * (1.05f - 0.86f * powf(s, 0.7f) + 0.16f * expf(-sq((s - BEND) / 0.05f)));
            PUSH(m, r, (Row2){{t, t}});
        }
        Rind s = bits_tube(m, line.p, r.p, n + 1, v3(0.f, -1.f, 0.2f), sides);
        for (size_t v = 0; v < s.at.n; v++) {
            size_t i = v < (n + 1) * sides ? v / sides : v == (n + 1) * sides ? 0 : n;
            Shares on = {0};
            on_finger(m, ids, k, (float)i / (float)n, 1.f, &on);
            PUSH(m, out.hang, on);
        }
        bits_join(m, &out.skin, &s);
    }
    return out;
}

void wing_claw(const BeastWing *g, V3 *at, V3 *way, V3 *bend) {
    V3 arm[3];
    wing_arm(g, arm);
    *at = arm[2];
    *way = unit(add(unit(sub(arm[2], arm[1])), v3(0.f, -1.1f, 0.3f)));
    *bend = v3(0.f, 0.1f, -0.5f);
}
