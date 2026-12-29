// Without a bone in life: an octopus, eight arms with suckers round a head and the sack behind it, and a jellyfish, a bell with what hangs from it.
#include "fish/work.h"

/// Between numbers of a table by where they are, on straight lines smoothed where they meet.
static float curve(const float (*p)[2], size_t n, float t) {
    size_t i = 0;
    while (i + 2 < n && p[i + 1][0] < t) i++;
    const float w = p[i + 1][0] - p[i][0], x = withinf((t - p[i][0]) / w, 0.f, 1.f), a = i ? (p[i + 1][1] - p[i - 1][1]) / (p[i + 1][0] - p[i - 1][0]) * w : p[i + 1][1] - p[i][1], b = i + 2 < n ? (p[i + 2][1] - p[i][1]) / (p[i + 2][0] - p[i][0]) * w : p[i + 1][1] - p[i][1], x2 = x * x, x3 = x2 * x;
    return p[i][1] * (2.f * x3 - 3.f * x2 + 1.f) + a * (x3 - 2.f * x2 + x) + p[i + 1][1] * (3.f * x2 - 2.f * x3) + b * (x3 - x2);
}

// ---- an octopus
enum { ARMS = 8, LINKS = 7 };
static const float ARM = 0.62f, CROWN = 0.034f;             // how long an arm is, and how far from the middle it begins
/// Its arms go round from the front: the left four, then the right four.
static float arm_way(size_t i) { return i < 4 ? to_radians(-90.f + 22.5f + 45.f * (float)i) : to_radians(-90.f - 22.5f - 45.f * (float)(i - 4)); }
static float arm_thick(const Fish *f, float t) { return 0.0270f * (float)f->r->bulk * (0.95f * powf(1.f - t, 1.05f) + 0.05f); }
/// Along an arm as it lies: out and down from the crown onto the floor, with a bend of its own.
static V3 arm_place(const Fish *f, size_t i, float t) {
    const float a = arm_way(i), out = CROWN + ARM * (float)f->r->tail * t, bend = 0.055f * sinf(t * 5.2f + (float)(i % 4 * 7 % 5) * 1.3f) * t * (i % 2 ? 1.f : -1.f) * (i < 4 ? 1.f : -1.f), r = arm_thick(f, t);
    const float high = r * 0.92f + (0.044f - r * 0.92f) * powf(1.f - ease_(0.f, 0.20f, t), 1.5f);
    return v3(cosf(a) * out - sinf(a) * bend, sinf(a) * out + cosf(a) * bend, high);
}
typedef struct { Fish *f; size_t bones[ARMS][LINKS + 1]; float starts[LINKS + 1]; } Arms;
static Hang arm_hang(const Arms *a, size_t i, float t) { return part_chain(a->bones[i], a->starts, LINKS + 1, t); }
static Told arm_is(const void *of, float along, float round_) { (void)of; return (Told){{[SEA_ALONG] = 0.55f + 0.45f * along, [SEA_ROUND] = round_, [SEA_OUT] = along}}; }
/// A cup: up its wall, over its rim and down into it.
static void sucker(Fish *f, V3 at, V3 down, V3 along, float r, float t, const Hang *on) {
    static const float OFF[4] = {0.86f, 1.f, 0.74f, 0.46f}, HIGH[4] = {-0.55f, 0.42f, 0.50f, 0.10f}; const V3 x = unit(sub(along, mul(down, dot(along, down)))), y = cross(down, x); const size_t n = part_many(f, 8.f, 5); Ids last = {0};
    for (int i = 0; i < 4; i++) {
        Ids row = {0};
        for (size_t j = 0; j < n; j++) { const float a = FTAU * (float)j / (float)n; PUSH(f->m, row, part_point(f, FISH_SKIN, add(at, add(mul(down, r * HIGH[i]), add(mul(x, r * OFF[i] * cosf(a)), mul(y, r * OFF[i] * sinf(a))))), (Told){{[SEA_ALONG] = 0.55f + 0.45f * t, [SEA_ROUND] = 0.f, [SEA_OUT] = t, [SEA_LIP] = i == 3 ? 0.4f : i ? 1.f : 0.5f}}, on)); }
        for (size_t j = 0; i && j < n; j++) { const size_t k = (j + 1) % n; part_four(f, FISH_SKIN, last.p[j], last.p[k], row.p[k], row.p[j]); }
        last = row;
    }
    const uint32_t mid = part_point(f, FISH_SKIN, sub(at, mul(down, r * 0.05f)), (Told){{[SEA_ALONG] = 0.55f + 0.45f * t, [SEA_OUT] = t, [SEA_LIP] = 0.2f}}, on);
    for (size_t j = 0; j < n; j++) part_face(f, FISH_SKIN, last.p[j], last.p[(j + 1) % n], mid);
}
static void armed(const Arms *a, size_t i) {
    Fish *f = a->f; Knots l = {0}; const size_t n = part_many(f, 34.f, 12);
    for (size_t k = 0; k <= n; k++) { const float t = powf((float)k / (float)n, 0.92f); PUSH(f->m, l, ((Knot){arm_place(f, i, t), arm_thick(f, t), arm_hang(a, i, t)})); }
    part_tube(f, FISH_SKIN, &l, part_many(f, 12.f, 6), v3(0.f, 0.f, 1.f), 0.94f, arm_is, NULL);
    // Two rows of suckers in step with one another, smaller to its tip.
    float t = 0.045f; int side = 0;
    const float upto = f->fine < 0.5f ? 0.60f : 0.93f, apart = f->fine < 0.4f ? 3.f : f->fine < 0.5f ? 2.f : f->fine < 0.8f ? 1.5f : 1.f;
    if (!f->plain && f->fine > 0.3f) while (t < upto) {
        const float r = arm_thick(f, t), big = r * 0.36f; const V3 p = arm_place(f, i, t), d = unit(sub(arm_place(f, i, t + 0.01f), arm_place(f, i, t - 0.01f))), x = unit(cross(d, v3(0.f, 0.f, 1.f))), out = mul(x, side ? 0.44f : -0.44f), down = unit(add(v3(0.f, 0.f, -1.f), out)); const Hang on = arm_hang(a, i, t);
        sucker(f, add(p, mul(down, r * 0.965f)), down, d, big, t, &on);
        t += big * 1.32f / (ARM * (float)f->r->tail) * apart; side = !side;
    }
}
/// The skin between two arms, as far out as a fifth of them.
static void webbed(const Arms *a, size_t i, size_t next) {
    Fish *f = a->f; Leaves g = {0}; const size_t n = part_many(f, 7.f, 3), m = part_many(f, 8.f, 4);
    for (size_t u = 0; u <= n; u++) for (size_t v = 0; v <= m; v++) {
        // Its rim hangs in between them.
        const float s = (float)v / (float)m, x = (float)u / (float)n, dip = 1.f - 0.52f * sinf(s * FPI), t = 0.27f * x * dip * leastf(0.30f + 0.70f * (float)f->r->tail, 1.f); const V3 p = arm_place(f, i, t), q = arm_place(f, next, t); const Hang h = arm_hang(a, i, t), k = arm_hang(a, next, t);
        V3 at = add(mul(p, 1.f - s), mul(q, s));
        const float far = len(v3(X(p), Y(p), 0.f)), now = len(v3(X(at), Y(at), 0.f));
        if (now > 1e-6f) { X(at) *= far / now; Y(at) *= far / now; }
        Z(at) += 0.004f - 0.006f * x * sinf(s * FPI);
        PUSH(f->m, g, ((Leaf){at, 0.0052f * (1.f - 0.70f * x), {{[SEA_ALONG] = 0.5f, [SEA_ROUND] = 0.75f, [SEA_OUT] = 0.2f * x, [SEA_RAY] = s}}, part_mixed(&h, &k, s)}));
    }
    part_shell(f, FISH_SKIN, &g, n, m);
}
/// How large its head is made: a small one shrinks by half as much, or the roots of its arms show under it.
static float head_of(const Fish *f) { const float h = (float)f->r->head; return h < 1.f ? 0.5f + 0.5f * h : h; }
/// How stout it is where its eyes and its pipe stand: half as much so as its sack.
static float stout_of(const Fish *f) { return 0.5f + 0.5f * (float)f->r->bulk; }
/// Head and sack: rings round a line that rises from between the arms and leans back.
static void sacked(Fish *f, const size_t bones[4], const float starts[4]) {
    static const float Y_[][2] = {{0.f, 0.f}, {0.18f, 0.f}, {0.36f, 0.010f}, {0.52f, 0.052f}, {0.68f, 0.125f}, {0.86f, 0.205f}, {1.f, 0.262f}}, Z_[][2] = {{0.f, 0.020f}, {0.18f, 0.054f}, {0.36f, 0.098f}, {0.52f, 0.122f}, {0.68f, 0.134f}, {0.86f, 0.130f}, {1.f, 0.118f}},
        W_[][2] = {{0.f, 0.052f}, {0.14f, 0.053f}, {0.30f, 0.047f}, {0.44f, 0.042f}, {0.56f, 0.058f}, {0.72f, 0.0735f}, {0.86f, 0.062f}, {0.96f, 0.032f}, {1.f, 0.f}}, H_[][2] = {{0.f, 0.052f}, {0.14f, 0.050f}, {0.30f, 0.045f}, {0.44f, 0.038f}, {0.56f, 0.048f}, {0.72f, 0.0580f}, {0.86f, 0.050f}, {0.96f, 0.026f}, {1.f, 0.f}};
    const size_t n = part_many(f, 34.f, 12), m = part_many(f, 32.f, 10); Ids last = {0}; const float big = head_of(f); uint32_t pole = 0;
    for (size_t i = 0; i <= n; i++) {
        const float t = (float)i / (float)n, u = to(t, 1.f - (1.f - t) * (1.f - t), 0.35f), y = curve(Y_, COUNT(Y_), u) * big, z = 0.020f + (curve(Z_, COUNT(Z_), u) - 0.020f) * big, dy = curve(Y_, COUNT(Y_), leastf(u + 0.02f, 1.f)) - curve(Y_, COUNT(Y_), mostf(u - 0.02f, 0.f)), dz = curve(Z_, COUNT(Z_), leastf(u + 0.02f, 1.f)) - curve(Z_, COUNT(Z_), mostf(u - 0.02f, 0.f));
        const V3 d = unit(v3(0.f, dy, dz)), up = v3(0.f, -Z(d), Y(d)); const float wide = big * to(stout_of(f), (float)f->r->bulk, ease_(0.42f, 0.70f, u)), w = curve(W_, COUNT(W_), u) * wide, h = curve(H_, COUNT(H_), u) * wide; const Hang on = part_chain(bones, starts, 4, u); Ids row = {0};
        if (i == n) { pole = part_point(f, FISH_SKIN, v3(0.f, y, z), (Told){{[SEA_ALONG] = 0.f, [SEA_ROUND] = 0.7f}}, &on); break; }
        for (size_t j = 0; j < m; j++) {
            const float a = FTAU * (float)j / (float)m, c = -cosf(a); float bump = 1.f;
            // The rim of the sack stands off the neck below.
            bump += 0.10f * expf(-(u - 0.535f) * (u - 0.535f) / 0.0009f) * ease_(0.4f, -0.4f, c);
            const V3 p = add(v3(0.f, y, z), add(v3(w * sinf(a) * bump, 0.f, 0.f), mul(up, h * c * bump)));
            PUSH(f->m, row, part_point(f, FISH_SKIN, p, (Told){{[SEA_ALONG] = 0.5f * (1.f - u), [SEA_ROUND] = 0.35f + 0.65f * (0.5f + 0.5f * c)}}, &on));
        }
        for (size_t j = 0; i && j < m; j++) { const size_t k = (j + 1) % m; part_four(f, FISH_SKIN, last.p[j], row.p[j], row.p[k], last.p[k]); }
        if (!i) {
            // Shut below, where its beak comes through.
            const uint32_t mid = part_point(f, FISH_SKIN, v3(0.f, y, z + 0.006f), (Told){{[SEA_ALONG] = 0.5f, [SEA_LIP] = 0.2f}}, &on);
            for (size_t j = 0; j < m; j++) part_face(f, FISH_SKIN, row.p[j], row.p[(j + 1) % m], mid);
        }
        last = row;
    }
    for (size_t j = 0; j < m; j++) part_face(f, FISH_SKIN, last.p[(j + 1) % m], last.p[j], pole);
}
static Told pipe_is(const void *of, float along, float round_) { (void)of; return (Told){{[SEA_ALONG] = 0.4f, [SEA_ROUND] = 0.4f + 0.2f * round_, [SEA_OUT] = 0.f, [SEA_LIP] = along > 0.86f ? 0.5f : 0.f}}; }
static Told beak_is(const void *of, float along, float round_) { (void)of; (void)round_; return (Told){{[SEA_OUT] = along}}; }
void sea_armed(Fish *f) {
    Mem *m = f->m; Arms a = {.f = f}; const float big = head_of(f), wide = big * stout_of(f);
    f->at = 0.f;
    part_bone(f, "root", NULL, v3(0.f, 0.f, 0.f));
    const size_t body = part_bone(f, "body", "root", v3(0.f, 0.f, 0.040f)), head = part_bone(f, "head", "body", v3(0.f, 0.f, 0.020f + 0.050f * big)), sack = part_bone(f, "sack_01", "head", v3(0.f, 0.042f * big, 0.020f + 0.098f * big)), tip = part_bone(f, "sack_02", "sack_01", v3(0.f, 0.145f * big, 0.020f + 0.114f * big));
    a.starts[0] = -1.f;
    for (size_t k = 0; k < LINKS; k++) a.starts[k + 1] = 0.02f + 0.93f * powf((float)k / (float)LINKS, 1.08f);
    for (size_t i = 0; i < ARMS; i++) {
        a.bones[i][0] = body;
        for (size_t k = 0; k < LINKS; k++) { const char e = i < 4 ? 'l' : 'r'; const size_t n = i % 4 + 1; a.bones[i][k + 1] = part_bone(f, rig_words(m, "arm_%zu_%02zu_%c", n, k + 1, e), k ? rig_words(m, "arm_%zu_%02zu_%c", n, k, e) : "body", arm_place(f, i, SPOT(a.starts, k + 1))); }
    }
    sacked(f, (const size_t[4]){body, head, sack, tip}, (const float[4]){-1.f, 0.16f, 0.48f, 0.72f});
    for (size_t i = 0; i < ARMS; i++) armed(&a, i);
    // Round from the front: left arms on, then the right ones back.
    static const size_t ROUND[ARMS] = {0, 1, 2, 3, 7, 6, 5, 4};
    for (size_t i = 0; i < ARMS; i++) webbed(&a, ROUND[i], ROUND[(i + 1) % ARMS]);
    // ---- eyes on two mounds, the pipe it blows through, and a beak between its arms
    const Hang on = rig_whole(head), under = rig_whole(body);
    for (int side = 0; side < 2; side++) {
        const float e = side ? -1.f : 1.f, r = 0.0105f * big, ball = r * 1.12f; const V3 at = v3(e * 0.049f * wide, -0.006f * wide, 0.020f + 0.098f * big), way = unit(v3(e, -0.38f, 0.42f));
        part_eye(f, sub(at, mul(way, ball * 0.55f)), way, ball, 1.05f, &on);
        part_dome(f, at, way, r, v3(e * -2.0f, 0.67f, -0.82f), &on, (Told){{[SEA_ALONG] = 0.33f, [SEA_ROUND] = 0.85f}});
    }
    Knots l = {0};
    for (int i = 0; i <= 6; i++) { const float t = (float)i / 6.f; PUSH(m, l, ((Knot){v3((0.030f + 0.022f * t) * wide, (0.030f - 0.052f * t) * wide, 0.020f + (0.066f - 0.016f * t) * big), 0.0135f * (1.f - 0.45f * t), on})); }
    part_tube(f, FISH_SKIN, &l, part_many(f, 10.f, 6), v3(0.f, 0.f, 1.f), 1.f, pipe_is, NULL);
    Knots b = {0};
    for (int i = 0; i <= 4; i++) { const float t = (float)i / 4.f; PUSH(m, b, ((Knot){v3(0.f, 0.004f * t * t, 0.030f - 0.022f * t), 0.0085f * (1.f - 0.85f * t * t), under})); }
    part_tube(f, FISH_TEETH, &b, 8, v3(0.f, 1.f, 0.f), 1.3f, beak_is, NULL);
}

// ---- a jellyfish
enum { RIMS = 8, STRANDS = 8, STEPS = 4, FRILLS = 4 };
typedef struct { Fish *f; size_t bell, rim[RIMS], strand[STRANDS][STEPS], frill[FRILLS][STEPS]; } Bell;
static const float WIDE = 0.235f, TALL = 0.150f, HANG_ = 0.35f;     // its bell: how far to its rim, how high; and from where on that moves
static Hang bell_hang(const Bell *b, float u, float a) {
    size_t bones[3] = {b->bell, 0, 0}; const float q = a / FTAU * (float)RIMS, w = q - floorf(q), by = ease_(HANG_, 0.92f, u);
    bones[1] = b->rim[place((double)floorf(q)) % RIMS]; bones[2] = b->rim[(place((double)floorf(q)) + 1) % RIMS];
    const float s = w * w * (3.f - 2.f * w);
    return part_hung(bones, (const float[3]){1.f - by, by * (1.f - s), by * s}, 3);
}
/// From the top (0) to the rim (1), outside; inside it is less deep, and as thick in the middle as a lens.
static V3 bell_place(const Fish *f, float u, float a, bool inner) {
    const float x = u * 1.62f, r = WIDE * sinf(x) / sinf(1.62f) * (inner ? 0.965f : 1.f) * (float)f->r->bulk, lobes = 1.f + 0.030f * ease_(0.70f, 1.f, u) * cosf(a * 16.f), thick = 0.058f * powf(1.f - u * u, 1.2f);
    const float z = TALL * cosf(x) * (float)f->r->head - (inner ? thick : 0.f) - 0.0075f * ease_(0.86f, 1.f, u) * (0.5f + 0.5f * cosf(a * 16.f));
    return v3(cosf(a) * r * lobes, sinf(a) * r * lobes, z);
}
static Told thread_is(const void *of, float along, float round_) { (void)of; (void)round_; return (Told){{[SEA_ALONG] = 1.f, [SEA_ROUND] = 0.2f, [SEA_OUT] = along, [SEA_RAY] = 0.5f}}; }
static Told organ_is(const void *of, float along, float round_) { (void)of; return (Told){{[SEA_ALONG] = along, [SEA_ROUND] = round_, [SEA_OUT] = 0.3f}}; }
void sea_bell(Fish *f) {
    Mem *m = f->m; Bell b = {.f = f}; const float fall = 0.56f * (float)f->r->tail, frill = 0.42f * (float)f->r->fins;
    f->at = 0.f;
    part_bone(f, "root", NULL, v3(0.f, 0.f, 0.f));
    b.bell = part_bone(f, "bell", "root", v3(0.f, 0.f, TALL * 0.55f));
    for (size_t i = 0; i < RIMS; i++) { const float a = FTAU * (float)i / (float)RIMS; b.rim[i] = part_bone(f, rig_words(m, "rim_%02zu", i + 1), "bell", bell_place(f, 0.52f, a, true)); }
    for (size_t i = 0; i < STRANDS; i++) for (size_t k = 0; k < STEPS; k++) {
        const float a = FTAU * (float)i / (float)STRANDS; const V3 p = bell_place(f, 0.99f, a, false);
        b.strand[i][k] = part_bone(f, rig_words(m, "strand_%02zu_%02zu", i + 1, k + 1), k ? rig_words(m, "strand_%02zu_%02zu", i + 1, k) : rig_words(m, "rim_%02zu", i + 1), v3(X(p) * 0.97f, Y(p) * 0.97f, Z(p) - fall * (float)k / (float)STEPS));
    }
    for (size_t i = 0; i < FRILLS; i++) for (size_t k = 0; k < STEPS; k++) {
        const float a = FTAU * ((float)i + 0.5f) / (float)FRILLS;
        b.frill[i][k] = part_bone(f, rig_words(m, "frill_%02zu_%02zu", i + 1, k + 1), k ? rig_words(m, "frill_%02zu_%02zu", i + 1, k) : "bell", v3(0.030f * cosf(a), 0.030f * sinf(a), 0.050f - frill * (float)k / (float)STEPS));
    }
    // ---- the bell: over its outside to the rim and back up its inside
    const size_t around = f->plain ? 12 : part_many(f, 64.f, 16) / 16 * 16, rows = part_many(f, 20.f, 7), in = part_many(f, 12.f, 5); Ids last = {0}; const Hang top = rig_whole(b.bell);
    const uint32_t crown = part_point(f, FISH_FIN, bell_place(f, 0.f, 0.f, false), (Told){{[SEA_ROUND] = 1.f}}, &top);
    for (size_t i = 1; i <= rows + in; i++) {
        const bool inner = i > rows; const float u = inner ? 1.f - (float)(i - rows) / (float)(in + 1) * 1.f + (i == rows + 1 ? 0.03f : 0.f) : powf((float)i / (float)rows, 0.92f); Ids row = {0};
        for (size_t j = 0; j < around; j++) { const float a = FTAU * (float)j / (float)around; const Hang on = bell_hang(&b, u, a); PUSH(m, row, part_point(f, FISH_FIN, bell_place(f, u, a, inner), (Told){{[SEA_ALONG] = 0.8f * u, [SEA_ROUND] = inner ? 0.25f : 0.8f, [SEA_OUT] = u, [SEA_RAY] = (float)j / (float)around, [SEA_LIP] = ease_(0.93f, 1.f, u)}}, &on)); }
        for (size_t j = 0; j < around; j++) { const size_t k = (j + 1) % around; if (i == 1) part_face(f, FISH_FIN, crown, row.p[j], row.p[k]); else part_four(f, FISH_FIN, last.p[j], row.p[j], row.p[k], last.p[k]); }
        last = row;
    }
    const uint32_t roof = part_point(f, FISH_FIN, bell_place(f, 0.f, 0.f, true), (Told){{[SEA_ROUND] = 0.2f}}, &top);
    for (size_t j = 0; j < around; j++) part_face(f, FISH_FIN, last.p[j], roof, last.p[(j + 1) % around]);
    // ---- threads from its rim, no two as long
    const size_t threads = f->plain ? 8 : part_many(f, 56.f, 16), bits = part_many(f, 12.f, 5);
    for (size_t i = 0; i < threads; i++) {
        const float a = FTAU * ((float)i + 0.35f * sinf((float)i * 2.4f)) / (float)threads, own = 0.45f + 0.55f * fabsf(sinf((float)i * 1.7f + 0.4f)), q = a / FTAU * (float)STRANDS + (float)STRANDS; const size_t is = place((double)roundf(q)) % STRANDS; const V3 p = bell_place(f, 0.985f, a, false); Knots l = {0};
        size_t bones[STEPS + 1]; float starts[STEPS + 1] = {-1.f}; bones[0] = b.rim[is];
        for (size_t k = 0; k < STEPS; k++) { bones[k + 1] = b.strand[is][k]; starts[k + 1] = fall * (float)k / (float)STEPS; }
        for (size_t k = 0; k <= bits; k++) {
            const float t = (float)k / (float)bits, down = fall * own * t; const Hang low = part_chain(bones, starts, STEPS + 1, down), rim = bell_hang(&b, 1.f, a < 0.f ? a + FTAU : a);
            PUSH(m, l, ((Knot){v3(X(p) * 0.985f + 0.006f * sinf(t * 9.f + (float)i) * t, Y(p) * 0.985f + 0.006f * cosf(t * 8.f + (float)i * 1.9f) * t, Z(p) + 0.003f - down), 0.0021f * (1.f - 0.65f * t), part_mixed(&rim, &low, ease_(0.f, 0.05f, down))}));
        }
        part_tube(f, FISH_FIN, &l, f->fine > 1.1f ? 5 : 4, v3(1.f, 0.f, 0.f), 1.f, thread_is, NULL);
    }
    // ---- four arms round its mouth: bands that are longer at their edge than in their middle, and so lie in folds
    for (size_t i = 0; i < FRILLS; i++) {
        const float a = FTAU * ((float)i + 0.5f) / (float)FRILLS; const V3 out = v3(cosf(a), sinf(a), 0.f), side = v3(-sinf(a), cosf(a), 0.f); Leaves g = {0}; const size_t n = part_many(f, 30.f, 10), w = f->plain ? 2 : part_many(f, 6.f, 4) / 2 * 2;
        size_t bones[STEPS + 1]; float starts[STEPS + 1] = {-1.f}; bones[0] = b.bell;
        for (size_t k = 0; k < STEPS; k++) { bones[k + 1] = b.frill[i][k]; starts[k + 1] = frill * (float)k / (float)STEPS; }
        for (size_t k = 0; k <= n; k++) for (size_t j = 0; j <= w; j++) {
            const float t = (float)k / (float)n, s = (float)j / (float)w * 2.f - 1.f, wide = 0.030f * (0.45f + 0.75f * sinf(powf(t, 0.6f) * FPI)) * (1.f - 0.6f * t), fold = 0.016f * s * s * ease_(0.f, 0.2f, t) * sinf(t * 34.f + (s > 0.f ? 0.f : 1.7f) + (float)i) * (1.f - 0.5f * t);
            const V3 mid = add(mul(out, 0.026f + 0.022f * sinf(t * 2.2f)), v3(0.f, 0.f, 0.062f - frill * t));
            PUSH(m, g, ((Leaf){add(mid, add(mul(side, wide * s), mul(out, fold + 0.006f * s * s))), 0.0022f * (1.4f - fabsf(s)), {{[SEA_ALONG] = 0.9f, [SEA_ROUND] = 0.45f, [SEA_OUT] = t, [SEA_RAY] = 0.5f + 0.5f * s, [SEA_LIP] = fabsf(s) * 0.6f}}, part_chain(bones, starts, STEPS + 1, frill * t)}));
        }
        part_shell(f, FISH_FIN, &g, n, w);
        // And over each a horseshoe that shows through the bell.
        Knots l = {0}; const size_t c = part_many(f, 16.f, 8);
        for (size_t k = 0; k <= c; k++) { const float t = (float)k / (float)c, e = (t - 0.5f) * 4.6f; PUSH(m, l, ((Knot){add(add(mul(out, (0.082f + 0.030f * cosf(e)) * (float)f->r->bulk), mul(side, 0.030f * sinf(e) * (float)f->r->bulk)), v3(0.f, 0.f, TALL * 0.932f * (float)f->r->head - 0.0618f)), 0.0068f * (0.55f + 0.45f * sinf(t * FPI)), top})); }
        part_tube(f, FISH_MOUTH, &l, part_many(f, 7.f, 4), v3(0.f, 0.f, 1.f), 0.8f, organ_is, NULL);
    }
}
