// Lapels: the cloth by each edge of an open front, from the collar down to where it would button, turned back over itself. It goes round in a
// roll that is full at the neck and flat at the button, and lies on the chest from there; its upper edge runs out from under the collar, so
// that the two make a notch. src/cloth/trim/lapel.rs in C.
#include "cloth/make.h"

enum { ROWS = 24, ROLL = 4, FLAP = 8, WIDE = ROLL + 2 + FLAP };
static const float MOSTF = 3.40282347e38f;

/// The way out of the cloth nearest a place, how far its own side is, and how far off the place is.
static bool out_at(const TrimSheet *s, V3 p, V3 *n, float *half, float *d) {
    Near c;
    if (!bvh_nearest(&s->tree, p, 0.05f, &c)) return false;
    Spot at = trim_place(s, c.tri, c.at);
    *n = trim_out(s, &at, half);
    *d = dot(sub(p, c.at), *n);
    return true;
}
static size_t before(size_t i, size_t by) { return i > by ? i - by : 0; }
static size_t after(size_t i, size_t by) { return i + by < ROWS ? i + by : ROWS; }
static V3 down_at(const V3 *edge, size_t i) { return unit(sub(edge[after(i, 2)], edge[before(i, 2)])); }
static float nears(const TrimSheet *s, const V3 *edge, const V3 *n, float k) {
    float sum = -0.f;
    for (size_t i = 0; i <= ROWS; i++) { Near c; if (bvh_nearest(&s->tree, add(edge[i], mul(unit(cross(n[i], down_at(edge, i))), 0.02f * k)), 0.1f, &c)) sum += c.d; }
    return sum;
}
/// One lapel, `w` wide at the notch, `t` thick, and where the buttons are that hold it back.
static void one(const TrimSheet *s, V3s line, float w, float t, float off, Mesh *out, TrimStuds *studs) {
    Mem *m = s->m;
    float lo = MOSTF, hi = -MOSTF;
    for (size_t i = 0; i < line.n; i++) { lo = leastf(lo, AT(line, i).c[2]); hi = mostf(hi, AT(line, i).c[2]); }
    float top = hi - 0.024f, low = lapel_ends(lo, hi);
    // Evenly down it, without the small waves of its edge.
    V3 edge[ROWS + 1], n[ROWS + 1], was3[ROWS + 1];
    for (size_t i = 0; i <= ROWS; i++) {
        float z = top + (low - top) * (float)i / (float)ROWS;
        // As a search by halves finds it, though the line need not go straight down.
        size_t k = 0, size = line.n;
        while (size > 1) { size_t half = size / 2; if (AT(line, k + half).c[2] > z) k += half; size -= half; }
        k += AT(line, k).c[2] > z;
        k = k < 1 ? 1 : k > line.n - 1 ? line.n - 1 : k;
        V3 a = AT(line, k - 1), b = AT(line, k);
        edge[i] = lerp(a, b, withinf((a.c[2] - z) / mostf(a.c[2] - b.c[2], 1e-6f), 0.f, 1.f));
    }
    for (int turn = 0; turn < 3; turn++) {
        memcpy(was3, edge, sizeof edge);
        for (size_t i = 1; i < ROWS; i++) edge[i] = mul(add(add(was3[i - 1], mul(was3[i], 2.f)), was3[i + 1]), 0.25f);
    }
    float half, d;
    for (size_t i = 0; i <= ROWS; i++) if (!out_at(s, edge[i], &n[i], &half, &d)) n[i] = v3(0.f, -1.f, 0.f);
    for (int turn = 0; turn < 6; turn++) {
        memcpy(was3, n, sizeof n);
        for (size_t i = 0; i <= ROWS; i++) n[i] = unit(add(add(was3[before(i, 1)], mul(was3[i], 2.f)), was3[after(i, 1)]));
    }
    // Which way the cloth is from its edge.
    float sign = nears(s, edge, n, 1.f) < nears(s, edge, n, -1.f) ? 1.f : -1.f;
    V3 grid[ROWS + 1][WIDE], was[ROWS + 1][WIDE], o;
    for (size_t i = 0; i <= ROWS; i++) {
        float x = (float)i / (float)ROWS;
        V3 inward = mul(unit(cross(n[i], down_at(edge, i))), sign);
        // The notch slants down from the neck, and the rows under it even out.
        float slant = mostf(1.f - x / 0.4f, 0.f);
        slant = 0.62f * (slant * slant);
        V3 way = unit(add(inward, mul(down_at(edge, i), slant)));
        float wide_ = w * mostf(1.f - powf(x, 1.6f), 0.012f);
        if (!out_at(s, edge[i], &o, &half, &d)) half = t / 2.f;
        // Full where it turns at the neck, flat at the button.
        float r = (half + t / 2.f + 0.0006f) / 2.f + 0.0028f * (1.f - x);
        V3 *l = grid[i];
        *l++ = add(edge[i], mul(inward, 0.004f));
        for (int k = 0; k <= ROLL; k++) { float a = PIF * (float)k / (float)ROLL; *l++ = add(edge[i], add(mul(n[i], r * (1.f - cosf(a))), mul(inward, -r * sinf(a)))); }
        V3 q = grid[i][ROLL + 1];
        for (int k = 1; k <= FLAP; k++) {
            q = add(q, mul(way, wide_ / (float)FLAP));
            float y = (float)k / (float)FLAP;
            if (out_at(s, q, &o, &half, &d)) {
                // Down from the roll until it lies; a hair of belly between.
                float lies = half + t / 2.f + 0.0006f, to = lies + mostf(2.f * r - lies, 0.f) * ((1.f - y) * (1.f - y)) + 0.0018f * (1.f - x) * sinf(PIF * y);
                q = add(q, mul(o, to - d));
                way = unit(sub(way, mul(o, dot(way, o))));
            }
            *l++ = q;
        }
    }
    // Over the cloth's small folds, not into each.
    for (int turn = 0; turn < 8; turn++) {
        memcpy(was, grid, sizeof grid);
        for (size_t i = 0; i <= ROWS; i++) for (size_t k = ROLL + 2; k < WIDE; k++) {
            V3 along = i == 0 || i == ROWS ? was[i][k] : mul(add(was[i - 1][k], was[i + 1][k]), 0.5f), across = k == WIDE - 1 ? along : mul(add(was[i][k - 1], was[i][k + 1]), 0.5f);
            V3 q = lerp(was[i][k], mul(add(along, across), 0.5f), 0.5f);
            if (out_at(s, q, &o, &half, &d)) { float deep = half + t / 2.f + 0.0006f - d; if (deep > 0.f) q = add(q, mul(o, deep)); }
            grid[i][k] = q;
        }
    }
    // To its end it goes in from the edge and down into the cloth, or the front would have a step there.
    for (size_t i = 0; i <= ROWS; i++) {
        float x = withinf(((float)i / (float)ROWS - 0.72f) / 0.28f, 0.f, 1.f), by = x * x * (3.f - 2.f * x);
        if (by <= 0.f) continue;
        V3 inward = mul(unit(cross(n[i], down_at(edge, i))), sign);
        for (size_t k = 0; k < WIDE; k++) grid[i][k] = add(grid[i][k], add(mul(inward, 0.0065f * by), mul(n[i], -(t * 1.6f + 0.003f) * by * by)));
    }
    static const size_t AT_ROW[5] = {3, 7, 11, 15, 18};
    if (studs) for (int i = 0; i < 5; i++) {
        const V3 *l = grid[AT_ROW[i]];
        V3 q = lerp(l[WIDE - 1], l[WIDE - 4], leastf(0.013f / mostf(len(sub(l[WIDE - 1], l[WIDE - 4])), 1e-4f), 1.f));
        if (out_at(s, q, &o, &half, &d)) PUSH(m, *studs, ((TrimStud){add(q, mul(o, t / 2.f - 0.0004f)), o}));
    }
    if (!out) return;
    float long_[ROWS + 1] = {0.f}, far[ROWS + 1][WIDE];
    for (size_t i = 1; i <= ROWS; i++) long_[i] = long_[i - 1] + len(sub(edge[i], edge[i - 1]));
    V3s at = {0};
    for (size_t i = 0; i <= ROWS; i++) {
        far[i][0] = 0.f;
        for (size_t k = 1; k < WIDE; k++) far[i][k] = far[i][k - 1] + len(sub(grid[i][k], grid[i][k - 1]));
        for (size_t k = 0; k < WIDE; k++) PUSH(m, at, grid[i][k]);
    }
    Tris tris = {0};
    V2s uv = {0};
    // Its good side is out, on the left as on the right.
    static const int CUT[2][2][3] = {{{0, 1, 2}, {0, 2, 3}}, {{0, 2, 1}, {0, 3, 2}}};
    for (size_t i = 0; i < ROWS; i++) for (size_t k = 0; k < WIDE - 1; k++) {
        const size_t q[4][2] = {{i, k}, {i, k + 1}, {i + 1, k + 1}, {i + 1, k}};
        for (int c = 0; c < 2; c++) {
            Tri v;
            for (int e = 0; e < 3; e++) { const size_t *x = q[CUT[sign > 0.f][c][e]]; v.v[e] = (uint32_t)(x[0] * WIDE + x[1]); PUSH(m, uv, ((V2){{off + (sign > 0.f ? -1.f : 1.f) * far[x[0]][x[1]], -long_[x[0]]}})); }
            PUSH(m, tris, v);
        }
    }
    Mesh sheet = mesh_of_tris(m, at, tris);
    cloth_uv(m, &sheet, uv);
    Mesh made = cloth_thick(m, &sheet, t, (Floats){0}, false, 0.f, s->l->threads);
    cloth_on_it(m, &made, 1);
    cloth_joined(m, out, &made);
}
Why trim_lapels(const TrimSheet *s, float w, float t, Mesh *out) {
    TrimLines all = trim_edges(s);
    if (!all.n) return "lapels fold back from the edges of an open front, and this garment has none";
    float off = s->off + 1.f;
    for (size_t i = 0; i < all.n; i++) one(s, AT(all, i), w, t, off + 0.4f * (float)i, out, NULL);
    return NULL;
}
/// Where the buttons are that hold them back: down the outer edge of each, and the way out there.
Why trim_studs(const TrimSheet *s, float w, float t, TrimStuds *out) {
    TrimLines all = trim_edges(s);
    for (size_t i = 0; i < all.n; i++) one(s, AT(all, i), w, t, 0.f, NULL, out);
    return NULL;
}
