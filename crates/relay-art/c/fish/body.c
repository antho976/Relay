// A fish, a shark, an eel, a whale: a skin round a line, with a mouth cut into it along the lips, gills, eyes, teeth, and fins ray by ray.
#include "fish/work.h"

// ---- the line and its sections
/// Between the numbers of a table on a curve that never goes past them.
static float between(const Fish *f, float t, int c) {
    const FishNode *p = f->k->node; size_t n = 0;
#define N_(i, c) (((const float *)&p[i])[c])
    while (n < COUNT(f->k->node) && (!n || p[n].t > p[n - 1].t)) n++;
    if (t <= p[0].t) return N_(0, c);
    if (t >= p[n - 1].t) return N_(n - 1, c);
    size_t i = 0;
    while (i + 2 < n && p[i + 1].t < t) i++;
    float slope[2];
    for (size_t e = 0; e < 2; e++) {
        const size_t k = i + e;
        if (!k || k + 1 == n) { const size_t a = k ? k - 1 : 0; slope[e] = (N_(a + 1, c) - N_(a, c)) / (p[a + 1].t - p[a].t); continue; }
        const float a = (N_(k, c) - N_(k - 1, c)) / (p[k].t - p[k - 1].t), b = (N_(k + 1, c) - N_(k, c)) / (p[k + 1].t - p[k].t);
        slope[e] = a * b <= 0.f ? 0.f : 2.f * a * b / (a + b);
    }
    const float w = p[i + 1].t - p[i].t, s = (t - p[i].t) / w, s2 = s * s, s3 = s2 * s;
    return N_(i, c) * (2.f * s3 - 3.f * s2 + 1.f) + slope[0] * w * (s3 - 2.f * s2 + s) + N_(i + 1, c) * (3.f * s2 - 2.f * s3) + slope[1] * w * (s3 - s2);
#undef N_
}
FishNode sea_section(const Fish *f, float t) {
    const float bulk = 1.f + ((float)f->r->bulk - 1.f) * ease_(0.f, 0.12f, t) * ease_(1.02f, 0.80f, t), head = 1.f + ((float)f->r->head - 1.f) * ease_(f->k->neck + 0.12f, f->k->neck - 0.02f, t), k = bulk * head;
    return (FishNode){t, between(f, t, 1), between(f, t, 2) * k, between(f, t, 3) * k, between(f, t, 4) * k, between(f, t, 5)};
}
static float power(float x, float e) { return x > 0.f ? powf(x, 2.f / e) : x < 0.f ? -powf(-x, 2.f / e) : 0.f; }
/// `a`: round from the belly, radians; the left side is at a quarter.
static V3 on_section(const FishNode *s, float a) {
    const float c = power(-cosf(a), s->e);
    return v3(s->w * power(sinf(a), s->e), s->t, s->z + c * (c > 0.f ? s->up : s->low));
}
/// Before the snout's first section it is shut round: t under 0 is that far on, of a round end as deep as its first section is wide.
static V3 surface(const Fish *f, float t, float a) {
    if (t >= 0.f) { const FishNode s = sea_section(f, t); return on_section(&s, a); }
    const FishNode s = sea_section(f, 0.f);
    const float deep = 0.75f * (s.up + s.low) * 0.5f, x = leastf(-t, 1.f) * FPI * 0.5f;
    V3 p = on_section(&s, a);
    return v3(X(p) * cosf(x), -deep * sinf(x), s.z + (Z(p) - s.z) * cosf(x));
}
static V3 way_out(const Fish *f, float t, float a) {
    const float dt = 0.0015f, da = 0.02f;
    V3 along = sub(surface(f, t + dt, a), surface(f, t < 0.f ? t : t - leastf(dt, t), a)), round_ = sub(surface(f, t, a + da), surface(f, t, a - da)), n = unit(cross(along, round_));
    return len(n) > 0.5f ? n : v3(0.f, -1.f, 0.f);
}
V3 sea_skin(const Fish *f, float t, float degrees, V3 *out) { const float a = to_radians(90.f + degrees); if (out) *out = way_out(f, t, a); return surface(f, t, a); }
/// Round from the belly to where a section is so high, on its left.
static float angle_at(const FishNode *s, float z) {
    const float d = z - s->z, c = d < 0.f ? powf(leastf(-d / mostf(s->low, 1e-6f), 1.f), s->e * 0.5f) : -powf(leastf(d / mostf(s->up, 1e-6f), 1.f), s->e * 0.5f);
    return acosf(withinf(c, -1.f, 1.f));
}

/// The same for a place off to its side: where the way to it from the middle comes through the skin.
static float angle_to(const FishNode *s, float x, float z) {
    const float d = z - s->z, u = powf(fabsf(d) / mostf(d > 0.f ? s->up : s->low, 1e-6f), s->e * 0.5f), w = powf(mostf(x, 0.f) / mostf(s->w, 1e-6f), s->e * 0.5f);
    return atan2f(w, d > 0.f ? -u : u);
}

// ---- its bones
static size_t back_of(const Fish *f, size_t bones[20], float starts[20]) {
    size_t n = 0;
    bones[n] = part_named(f, "head"), starts[n++] = -1.f;
    for (size_t i = 0; i < f->b->bones.n && n < 19; i++) {
        const MechBone *b = &f->b->bones.p[i];
        if (!strncmp(b->name, "spine_", 6)) bones[n] = i, starts[n] = n == 1 ? f->k->neck : Y(b->at) + f->at, n++;
        if (!strcmp(b->name, "tail_01")) bones[n] = i, starts[n] = Y(b->at) + f->at, n++;
    }
    return n;
}
Hang sea_held(const Fish *f, float t) {
    size_t bones[20]; float starts[20]; const size_t n = back_of(f, bones, starts);
    return part_chain(bones, starts, n, t);
}
static void boned(Fish *f) {
    const FishKind *k = f->k; Mem *m = f->m;
    part_bone(f, "root", NULL, v3(0.f, f->at, 0.f));
    part_bone(f, "spine_01", "root", v3(0.f, f->at, sea_section(f, f->at).z));
    part_bone(f, "head", "spine_01", v3(0.f, k->neck, sea_section(f, k->neck).z));
    if (k->mouth[0] > 0.f) part_bone(f, "jaw", "head", v3(0.f, k->mouth[0] * 1.02f, k->mouth[1]));
    if (k->gill > 0.f && !(k->slits > 0.f)) for (int s = 0; s < 2; s++) {
        V3 p = sea_skin(f, k->gill - 0.075f, 0.f, NULL);
        part_bone(f, s ? "gill_r" : "gill_l", "head", v3(s ? -X(p) : X(p), Y(p), Z(p)));
    }
    for (int i = 1; i < k->spine; i++) { const float t = f->at + (0.985f - f->at) * (float)i / (float)k->spine; part_bone(f, rig_words(m, "spine_%02d", i + 1), rig_words(m, "spine_%02d", i), v3(0.f, t, sea_section(f, t).z)); }
    part_bone(f, "tail_01", rig_words(m, "spine_%02d", k->spine), v3(0.f, 0.985f, sea_section(f, 0.985f).z));
}

// ---- the skin
/// What its rows and columns are laid by. lips: how far round from the belly the lips are at a row; jm: the column they are; half: columns a side.
typedef struct { Fish *f; size_t half, jm; bool mouth, front; size_t head, jaw, gill[2]; bool lids; } Laying;
static float lip_high(const Laying *l, float t) {
    const float *u = l->f->k->mouth, from = mostf(u[4], 0.f), x = withinf((t - from) / (u[0] - from), 0.f, 1.f), z = x < 0.5f ? to(u[3], u[2], ease_(0.f, 0.5f, x)) : to(u[2], u[1], ease_(0.5f, 1.f, x));
    return z * (float)l->f->r->head;
}
static float lips_at(const Laying *l, float t) {
    const float *u = l->f->k->mouth;
    if (!l->mouth) return FPI * (float)l->jm / (float)l->half;
    const FishNode s = sea_section(l->f, withinf(t, 0.f, u[0]));
    const float a = withinf(angle_at(&s, lip_high(l, t)), 0.45f, 2.6f);
    if (l->front) return a;
    // Under a snout the mouth is a bow: it shuts where the lower jaw begins.
    const float q = withinf((t - u[4]) / (0.62f * (u[0] - u[4])), 0.f, 1.f);
    return a * sqrtf(mostf(1.f - (1.f - q) * (1.f - q), 0.f));
}
static float angle_of(const Laying *l, float t, size_t j, bool behind) {
    const float even = FPI * (float)j / (float)l->half, a = lips_at(l, t), h = (float)l->half, m = (float)l->jm;
    const float own = j <= l->jm ? a * (float)j / m : a + (FPI - a) * ((float)j - m) / (h - m);
    return behind ? to(own, even, ease_(0.f, 0.16f, t - l->f->k->mouth[0])) : own;
}
/// Where a row is at this place round it: those by the lid over its gills follow its edge.
static float lid_edge(float v) { const float x = (v - 0.43f) / 0.42f; return 0.030f * mostf(1.f - x * x, -0.9f); }
static float row_at(const Laying *l, float t, float v) {
    const FishKind *k = l->f->k; float w = (t - k->gill) / 0.055f;
    return l->lids ? t + expf(-w * w) * lid_edge(v) : t;
}
/// How far the skin stands out there beyond its section: a lid, slits, lips, a whale's lumps.
static float stands(const Laying *l, float t, float v) {
    const Fish *f = l->f; const FishKind *k = f->k; float o = 0.f;
    if (l->lids) {
        const float g = k->gill, there = ease_(0.02f, 0.12f, v) * ease_(0.86f, 0.70f, v);
        if (t <= g) o += 0.0085f * ease_(g - 0.080f, g - 0.004f, t) * there; else o -= 0.0030f * ease_(g + 0.035f, g + 0.002f, t) * there;
        // The bone before it that the lid hangs on.
        const float x = (t - (g - 0.078f)) / 0.006f;
        o -= 0.0022f * expf(-x * x) * ease_(0.12f, 0.22f, v) * ease_(0.80f, 0.60f, v);
    }
    if (k->slits > 0.f) for (int i = 0; i < 5; i++) {
        const float x = (t - (k->gill + k->slits * (float)i)) / 0.0021f, there = ease_(0.27f, 0.33f, v) * ease_(0.62f, 0.57f, v);
        o += there * (x < 0.f ? 0.0026f * expf(-x * x * 0.10f) : 0.f) - there * 0.0078f * expf(-x * x);
    }
    if (l->mouth && t < k->mouth[0] + 0.01f) {
        const float x = (v * FPI - lips_at(l, t)) * sea_section(f, mostf(t, 0.f)).w / (0.055f * k->mouth[0] + 0.0012f);
        o += (0.012f * k->mouth[0] + 0.0004f) * expf(-x * x);
    }
    if (!strcmp(k->name, "whale") && t < 0.21f && t > 0.f) {
        // A humpback's head has knobs in rows, along the middle and beside the lips.
        for (int i = 0; i < 6; i++) for (int s = 0; s < 2; s++) {
            const float a = (t - (0.018f + 0.030f * (float)i + 0.012f * (float)s)) / 0.0065f, b = (v - (s ? 0.985f : lips_at(l, t) / FPI + 0.075f)) / 0.024f;
            o += 0.0040f * expf(-a * a - b * b);
        }
    }
    return o;
}
static Hang holds(const Laying *l, float t, float v, bool lower) {
    const Fish *f = l->f; const FishKind *k = f->k; Hang h = sea_held(f, t);
    if (l->mouth) {
        const float c = k->mouth[0], jaw = c - mostf(k->mouth[4], 0.f), at = lips_at(l, leastf(t, c)) / FPI, far = l->front ? 0.40f : 1.10f;
        // It opens about its corner; the throat behind and under that gives.
        float by = lower || t >= c ? ease_(c + far * jaw, c - 0.45f * jaw, t + (t >= c ? (l->front ? 0.30f : 0.35f) * jaw * ease_(0.f, at, v) : 0.f)) : 0.f;
        by *= ease_(at, at * 0.55f, v); if (lower) by = to(by, 1.f, ease_(c, c - 0.45f * jaw, t));
        if (by > 0.f) { const Hang on = rig_whole(l->jaw); h = part_mixed(&h, &on, by); }
    }
    if (l->lids) {
        const float g = k->gill, by = ease_(g - 0.078f, g - 0.028f, t) * (t <= g + 0.0005f ? 1.f : 0.f) * ease_(0.06f, 0.18f, v) * ease_(0.80f, 0.62f, v);
        if (by > 0.f) { const Hang on = rig_whole(l->gill[0]); h = part_mixed(&h, &on, by * 0.85f); }
    }
    return h;
}
size_t sea_other(const Fish *f, size_t j) {
    const char *n = AT(f->b->bones, j).name;
    const size_t l = strlen(n);
    if (l < 2 || strcmp(n + l - 2, "_l") != 0) return j;
    for (size_t i = 0; i < f->b->bones.n; i++) if (strlen(f->b->bones.p[i].name) == l && !strncmp(f->b->bones.p[i].name, n, l - 1) && f->b->bones.p[i].name[l - 1] == 'r') return i;
    return j;
}
Hang sea_mirrored(const Fish *f, Hang h) { for (int c = 0; c < 4; c++) if (h.c[c].by > 0.f) h.c[c].bone = (uint16_t)sea_other(f, h.c[c].bone); return h; }
/// One point of the skin: a row, a column (0 the belly, `half` the back, on past that down its right side).
static uint32_t skin_point(const Laying *l, float t, size_t column, bool lower, bool behind) {
    Fish *f = l->f; const size_t h = l->half; const bool right = column > h; const size_t j = right ? 2 * h - column : column;
    float a = angle_of(l, t, j, behind); const float v = a / FPI, row = t < 0.f ? t : row_at(l, t, v);
    // The lips meet without going through each other.
    if (l->mouth && !behind && j == l->jm) a += (lower ? -1.f : 1.f) * 0.010f * ease_(f->k->mouth[0], f->k->mouth[0] * 0.7f, t);
    V3 p = add(surface(f, row, a), mul(way_out(f, row, a), stands(l, t, v)));
    Hang on = holds(l, t, v, lower);
    const float lip = l->mouth && t < f->k->mouth[0] ? 1.f - leastf(fabsf((float)j - (float)l->jm) / 2.f, 1.f) : 0.f;
    if (right) { X(p) = -X(p); on = sea_mirrored(f, on); }
    if (j == 0 || j == h) X(p) = 0.f;
    return part_point(f, FISH_SKIN, p, (Told){{[SEA_ALONG] = mostf(row, 0.f), [SEA_ROUND] = v, [SEA_LIP] = lip}}, &on);
}
/// Its rows from the lips' corner to the tail, close where something is to be seen.
static Floats rows_behind(const Laying *l) {
    const Fish *f = l->f; const FishKind *k = f->k; Mem *m = f->m; Floats o = {0}; const float from = l->mouth ? k->mouth[0] : 0.f;
    const size_t many = f->plain ? place((double)(7.f * f->fine)) + (f->fine < 0.18f ? 3 : f->fine < 0.3f ? 4 : 5) : part_many(f, 44.f, 12);
    for (size_t i = 0; i <= many; i++) { const float s = (float)i / (float)many; PUSH(m, o, from + (1.f - from) * (0.62f * s + 0.38f * powf(s, 1.7f))); }
    float keep[24]; size_t n = 0;
    if (l->lids) { keep[n++] = k->gill - 0.078f; keep[n++] = k->gill - 0.012f; keep[n++] = k->gill; keep[n++] = k->gill + 0.0022f; keep[n++] = k->gill + 0.018f; }
    if (k->slits > 0.f && !f->plain) for (int i = 0; i < 5; i++) for (int e = -1; e < 2; e++) keep[n++] = k->gill + k->slits * (float)i + (float)e * 0.0026f;
    if (!n) return o;
    // Those near a row that must be there give way to it.
    Floats all = {0}; size_t at = 0;
    for (size_t i = 0; i < o.n; i++) {
        while (at < n && SPOT(keep, at) < o.p[i]) PUSH(m, all, SPOT(keep, at++));
        bool near = false;
        for (size_t e = 0; e < n; e++) near |= fabsf(SPOT(keep, e) - o.p[i]) < 0.0062f && i && i + 1 < o.n;
        if (!near) PUSH(m, all, o.p[i]);
    }
    return all;
}
typedef struct { Ids id; size_t wide; } Grid;
static void lay_row(const Laying *l, FishStuff s, const uint32_t *a, const uint32_t *b, size_t n) { for (size_t j = 0; j + 1 < n; j++) part_four(l->f, s, a[j], b[j], b[j + 1], a[j + 1]); }

// ---- the mouth
/// Inside it, a row from the left lip over the palate or the floor to the right one. `deep`: 1 between the lips, less down the throat.
static void lining(const Laying *l, Ids *out, V3 lip, float roof, float t, float back, float shrink, bool lower, Hang mid, Hang edge) {
    Fish *f = l->f; const size_t n = 8;
    for (size_t i = 0; i <= n; i++) {
        const float q = 1.f - 2.f * (float)i / (float)n, w = fabsf(q), arch = 1.f - w * w * w * w;
        const Hang on = part_mixed(&mid, &edge, w * w);
        V3 p = v3(X(lip) * q * shrink, to(t, back, arch), Z(lip) + roof * arch * shrink);
        PUSH(f->m, *out, part_point(f, FISH_MOUTH, p, (Told){{[SEA_ALONG] = mostf(t, 0.f), [SEA_ROUND] = lower ? 0.f : 1.f, [SEA_OUT] = 1.f - shrink, [SEA_RAY] = 1.f - w}}, &on));
    }
}
static void tooth(Fish *f, V3 at, V3 down, V3 along, float long_, float rise, float wide_, float thick, const Hang *on) {
    const V3 in = unit(cross(down, along)); uint32_t base[4];
    const Told is = {{[SEA_OUT] = 0.f}};
    const V3 root = sub(at, mul(down, long_ * 0.35f + rise));
    base[0] = part_point(f, FISH_TEETH, add(root, mul(along, wide_)), is, on); base[1] = part_point(f, FISH_TEETH, add(root, mul(in, thick)), is, on);
    base[2] = part_point(f, FISH_TEETH, sub(root, mul(along, wide_)), is, on); base[3] = part_point(f, FISH_TEETH, sub(root, mul(in, thick)), is, on);
    const uint32_t tip = part_point(f, FISH_TEETH, add(at, mul(down, long_)), (Told){{[SEA_OUT] = 1.f}}, on);
    for (int i = 0; i < 4; i++) part_face(f, FISH_TEETH, base[i], base[(i + 1) % 4], tip);
    part_face(f, FISH_TEETH, base[0], base[2], base[1]); part_face(f, FISH_TEETH, base[0], base[3], base[2]);
}
/// Along a lip from its corner to the front, `side` of it.
static void toothed(const Laying *l, const V3s *lip, const Floats *high, bool lower) {
    Fish *f = l->f; const FishKind *k = f->k; float long_ = 0.f, way = 0.f; const bool blade = k->slits > 0.f; const size_t n = place((double)k->teeth), rows = blade && f->fine > 0.6f ? 2 : 1;
    if (!n || f->plain || lip->n < 2) return;
    for (size_t i = 1; i < lip->n; i++) long_ += len(sub(lip->p[i], lip->p[i - 1]));
    size_t at = 1;
    const Hang on = rig_whole(lower ? l->jaw : l->head);
    for (size_t i = 0; i < n; i++) {
        const float want = long_ * ((float)i + 0.75f + (lower ? 0.f : 0.5f)) / ((float)n + 0.75f);
        while (at + 1 < lip->n && way + len(sub(lip->p[at], lip->p[at - 1])) < want) { way += len(sub(lip->p[at], lip->p[at - 1])); at++; }
        const V3 a = lip->p[at - 1], b = lip->p[at], d = unit(sub(b, a)), p = add(a, mul(d, withinf(want - way, 0.f, len(sub(b, a)))));
        const float s = (float)i / (float)n, size = k->tooth * (blade ? 0.62f + 0.45f * ease_(0.f, 0.6f, s) : 0.75f + 0.35f * sinf(s * 9.f + (lower ? 1.f : 0.f)));
        const V3 in = unit(v3(-Y(d), X(d), 0.f)), mid = v3(0.f, k->mouth[0], Z(p)), inward = dot(in, sub(mid, p)) < 0.f ? mul(in, -1.f) : in, down = unit(v3(X(inward) * 0.25f, Y(inward) * 0.25f + 0.12f, lower ? 1.f : -1.f));
        for (size_t row = 0; row < rows; row++) for (int side = 0; side < 2; side++) {
            // Right at the front the snout is too low for a root, and under a snout the chin runs off flat below the lip:
            // it stands as far in as it takes to hide it when they are shut.
            const float set = k->mouth[0] * (blade ? (lower ? 0.105f : 0.090f) : 0.050f) + (float)row * k->tooth * 0.55f + (l->front ? ease_(0.80f, 1.f, s) * 1.1f * k->tooth : 0.f); float tall = size * (row ? 0.8f : 1.f), rise = 0.f;
            V3 q = add(p, mul(inward, set)), w = down, e = d;
            const float sunk = k->tooth * (blade && lower ? 0.55f : lower ? 0.40f : 0.20f); const V3 back = unit(v3(X(inward) * 0.35f, mostf(Y(inward), 0.1f), 0.f)); bool room_ = true;
            for (int go = 0; go < 26; go++) {
                const FishNode o = sea_section(f, Y(q)); const float room = Z(p) - o.z + o.low * powf(mostf(1.f - powf(leastf(fabsf(X(q)) / o.w, 1.f), o.e), 0.f), 1.f / o.e);
                const float need = (lower ? sunk + tall * 0.35f : tall * 0.80f) + size * (blade ? 0.35f : 0.30f);
                if (room > need) break;
                if (go == 25) { room_ = false; break; }
                q = add(q, mul(back, 0.12f * k->tooth)); X(q) = mostf(X(q), 0.001f);
            }
            // The first pair always is, as small as it must be: a stuff that a kind has is never without a mesh.
            if (!room_) { if (i || row) break; tall *= 0.3f; }
            const float over = X(q) / mostf(X(p), 1e-4f); rise = lower ? 0.f : AT(*high, at) * (1.f - over * over * over * over);
            Z(q) += lower ? -sunk : sunk;
            if (side) X(q) = -X(q), X(w) = -X(w), X(e) = -X(e);
            tooth(f, q, w, unit(sub(e, mul(w, dot(e, w)))), tall, rise, size * (blade ? 0.52f : 0.20f), size * (blade ? 0.15f : 0.17f), &on);
        }
    }
}
/// A whale's plates of horn, hung from its upper lip inside.
static void combed(const Laying *l, const V3s *lip, const Floats *chin) {
    Fish *f = l->f;
    if (strcmp(f->k->name, "whale") != 0 || f->plain || lip->n < 3) return;
    const Hang on = rig_whole(l->head); const size_t n = 2;
    for (int side = 0; side < 2; side++) {
        Leaves g = {0};
        for (size_t i = 0; i <= n; i++) for (size_t j = 1; j < lip->n; j++) {
            const V3 p = lip->p[j]; const float s = (float)i / (float)n, deep = leastf(0.034f, 0.55f * AT(*chin, j)) * ease_(0.f, 0.25f, (float)j / (float)lip->n) * ease_(1.05f, 0.75f, (float)j / (float)lip->n) + 0.002f;
            const float nose = ease_(0.72f, 1.f, (float)j / (float)lip->n);
            V3 q = v3(X(p) * (0.90f - 0.10f * s), Y(p) + 0.004f + 0.022f * nose, Z(p) + 0.006f - 0.004f * nose - deep * s);
            if (side) X(q) = -X(q);
            PUSH(f->m, g, ((Leaf){q, 0.0016f * (1.f - 0.6f * s), {{[SEA_OUT] = s, [SEA_RAY] = (float)j / (float)lip->n}}, on}));
        }
        part_shell(f, FISH_TEETH, &g, n, lip->n - 2);
    }
}
/// All before the lips' corner: `ring` is the row there, whole.
static void mouthed(const Laying *l, const Ids *ring) {
    Fish *f = l->f; const FishKind *k = f->k; Mem *m = f->m; const float corner = k->mouth[0], from = k->mouth[4]; const size_t up = 2 * (l->half - l->jm) + 1, low = 2 * l->jm + 1, around = 2 * l->half;
    // Under 0: round the snout's end.
    Floats rows = {0}; const size_t cap = part_many(f, 4.f, 3), many = part_many(f, l->front ? 13.f : 18.f, 6);
    for (size_t i = 1; i <= cap; i++) PUSH(m, rows, -1.f + (float)i / (float)(cap + 1));
    for (size_t i = 0; i < many; i++) {
        const float s = (float)i / (float)many, t = corner * (0.45f * s + 0.55f * powf(s, 1.5f));
        // Where a bow begins it has rows close by.
        PUSH(m, rows, l->front ? t : i * 3 < many ? from * (float)i / ((float)many / 3.f) : from + (corner - from) * powf((s - 1.f / 3.f) * 1.5f, 1.6f) + 1e-4f);
    }
    const uint32_t pole = part_point(f, FISH_SKIN, surface(f, -1.f, 0.f), (Told){{[SEA_ROUND] = 0.5f, [SEA_LIP] = l->front ? 1.f : 0.f}}, &(Hang){{{(uint16_t)l->head, 1.f}}});
    // Two points on one spot would be made one: half a millimetre between them, and what is inside starts further in.
    const float apart = leastf(0.0006f, 0.0004f / (float)f->r->long_);
    uint32_t under = pole;
    if (l->front) under = part_point(f, FISH_SKIN, add(surface(f, -1.f, 0.f), v3(0.f, apart, -apart)), (Told){{[SEA_ROUND] = 0.4f, [SEA_LIP] = 1.f}}, &(Hang){{{(uint16_t)l->jaw, 1.f}}});
    Ids last_up = {0}, last_low = {0}, roof = {0}, floor_ = {0}; V3s lips[2] = {{0}, {0}}; Floats chin = {0}, highs = {0}; bool open = false; uint32_t tip_low = under;
    for (size_t i = 0; i <= rows.n; i++) {
        const bool end = i == rows.n; const float t = end ? corner : rows.p[i]; const bool cut = l->front || t > from;
        Ids a = {0}, b = {0};
        for (size_t j = 0; j < up; j++) PUSH(m, a, end ? AT(*ring, (l->jm + j) % around) : !cut && j + 1 == up ? a.p[0] : skin_point(l, t, l->jm + j, false, false));
        if (cut) for (size_t j = 0; j < low; j++) PUSH(m, b, end ? AT(*ring, (around - l->jm + j) % around) : skin_point(l, t, (around - l->jm + j) % around, true, false));
        if (!i) for (size_t j = 0; j + 1 < up; j++) part_face(f, FISH_SKIN, pole, a.p[j], a.p[j + 1]); else lay_row(l, FISH_SKIN, last_up.p, a.p, up);
        if (cut) {
            if (last_low.n) lay_row(l, FISH_SKIN, last_low.p, b.p, low);
            else {
                // Under a snout the lower jaw has a tip of its own there, or it would be drawn out as it opens; not on the very spot, where two points are made one.
                const V3 at_ = l->front ? v3(0.f, 0.f, 0.f) : AT(f->b->part[FISH_SKIN].at, last_up.p[0]);
                const uint32_t p = tip_low = l->front ? under : part_point(f, FISH_SKIN, v3(X(at_), Y(at_) + f->at, Z(at_) + apart), (Told){{[SEA_ALONG] = t, [SEA_LIP] = 1.f}}, &(Hang){{{(uint16_t)l->jaw, 1.f}}}); for (size_t j = 0; j + 1 < low; j++) part_face(f, FISH_SKIN, p, b.p[j], b.p[j + 1]); }
            // What is behind the lips.
            const V3s *at = &f->b->part[FISH_SKIN].at; V3 u = AT(*at, a.p[0]), w = AT(*at, b.p[low - 1]); Y(u) += f->at; Y(w) += f->at;
            const float top = Z(AT(*at, a.p[up / 2])), under_ = Z(AT(*at, b.p[low / 2])), back = mostf(Y(u), Y(AT(*at, b.p[low / 2])) + f->at) + 0.0014f, begins = l->front ? 0.f : from, shut = ease_(begins, begins + (corner - begins) * 0.35f, t), deep = mostf(-leastf(0.55f * (Z(w) - under_), 0.62f * X(w)) * shut, under_ + 0.0008f - Z(w)), high = mostf(leastf(0.45f * (top - Z(u)), 0.55f * X(u)) * shut, deep + Z(w) - Z(u) + 0.0003f);
            Ids r = {0}, o = {0};
            lining(l, &r, u, high, Y(u), back, 1.f, false, rig_whole(l->head), rig_whole(l->head));
            const Hang jaw = holds(l, t, 0.f, true), side = holds(l, t, lips_at(l, t) / FPI, true);
            lining(l, &o, w, deep, Y(w), back, 1.f, true, jaw, side);
            if (open) { for (size_t j = 0; j + 1 < r.n; j++) { part_four(f, FISH_MOUTH, roof.p[j], roof.p[j + 1], r.p[j + 1], r.p[j]); part_four(f, FISH_MOUTH, floor_.p[j], o.p[j], o.p[j + 1], floor_.p[j + 1]); } }
            else {
                // It is shut before the first of them, or one looks past the lip and behind the palate.
                const uint32_t tip[2] = {l->front ? pole : last_up.p[0], tip_low}; uint32_t in[2];
                for (int e = 0; e < 2; e++) { V3 p = AT(f->b->part[FISH_SKIN].at, SPOT(tip, e)); Y(p) += f->at + 3.f * apart; SPOT(in, e) = part_point(f, FISH_MOUTH, p, (Told){{[SEA_ROUND] = e ? 0.f : 1.f}}, &(Hang){{{(uint16_t)(e ? l->jaw : l->head), 1.f}}}); }
                for (size_t j = 0; j + 1 < r.n; j++) { part_face(f, FISH_MOUTH, in[0], r.p[j + 1], r.p[j]); part_face(f, FISH_MOUTH, in[1], o.p[j], o.p[j + 1]); }
            }
            roof = r; floor_ = o; open = true;
            if (!end) { PUSH(m, lips[0], u); PUSH(m, lips[1], w); PUSH(m, chin, mostf(Z(w) - under_, 0.f)); PUSH(m, highs, high); }
        }
        last_up = a; last_low = b;
    }
    // The throat.
    const V3s *at = &f->b->part[FISH_SKIN].at; V3 u = AT(*at, AT(*ring, l->jm)); Y(u) += f->at;
    const size_t deep = 4; const FishNode s = sea_section(f, corner); const Hang jaw = holds(l, corner, 0.f, true), corner_ = holds(l, corner, lips_at(l, corner) / FPI, true);
    for (size_t i = 1; i <= deep; i++) {
        const float x = (float)i / (float)deep, t = corner + 0.42f * corner * x, k_ = cosf(x * 1.35f); const Hang head = sea_held(f, t); Ids r = {0}, o = {0};
        lining(l, &r, v3(X(u) * 0.97f, 0.f, Z(u)), leastf(0.45f * (s.z + s.up - Z(u)), 0.55f * X(u)), t, t, k_, false, head, head);
        lining(l, &o, v3(X(u) * 0.97f, 0.f, Z(u)), -leastf(0.55f * (Z(u) - s.z + s.low), 0.62f * X(u)), t, t, k_, true, part_mixed(&jaw, &head, x), part_mixed(&corner_, &head, x));
        for (size_t j = 0; j + 1 < r.n; j++) { part_four(f, FISH_MOUTH, roof.p[j], roof.p[j + 1], r.p[j + 1], r.p[j]); part_four(f, FISH_MOUTH, floor_.p[j], o.p[j], o.p[j + 1], floor_.p[j + 1]); }
        roof = r; floor_ = o;
    }
    for (size_t j = 0; j + 1 < roof.n; j++) part_four(f, FISH_MOUTH, roof.p[j], roof.p[j + 1], floor_.p[j + 1], floor_.p[j]);
    // From a corner to the front.
    for (int k_ = 0; k_ < 2; k_++) for (size_t i = 0; i < lips[k_].n / 2; i++) { const V3 x = lips[k_].p[i]; lips[k_].p[i] = lips[k_].p[lips[k_].n - 1 - i]; lips[k_].p[lips[k_].n - 1 - i] = x; }
    for (size_t i = 0; i < chin.n / 2; i++) { const float x = chin.p[i]; chin.p[i] = chin.p[chin.n - 1 - i]; chin.p[chin.n - 1 - i] = x; }
    for (size_t i = 0; i < highs.n / 2; i++) { const float x = highs.p[i]; highs.p[i] = highs.p[highs.n - 1 - i]; highs.p[highs.n - 1 - i] = x; }
    toothed(l, &lips[0], &highs, false); toothed(l, &lips[1], &highs, true); combed(l, &lips[0], &chin);
}
static void skinned(Fish *f) {
    const FishKind *k = f->k; Laying l = {.f = f, .half = f->plain ? place((double)(1.f * f->fine)) + (f->fine < 0.18f ? 2 : f->fine < 0.3f ? 3 : 4) : part_many(f, 28.f, 7), .mouth = !f->plain && k->mouth[0] > 0.f, .head = part_named(f, "head")};
    l.front = !(k->mouth[4] > 0.012f); l.lids = !f->plain && k->gill > 0.f && !(k->slits > 0.f);
    l.jm = l.mouth ? (size_t)roundf(0.36f * (float)l.half) : l.half / 2;
    if (l.mouth) l.jaw = part_named(f, "jaw");
    if (l.lids) l.gill[0] = part_named(f, "gill_l"), l.gill[1] = part_named(f, "gill_r");
    const Floats rows = rows_behind(&l); const size_t around = 2 * l.half; Ids last = {0}, first = {0};
    for (size_t i = 0; i < rows.n; i++) {
        Ids row = {0};
        for (size_t j = 0; j < around; j++) PUSH(f->m, row, skin_point(&l, rows.p[i], j, false, true));
        PUSH(f->m, row, row.p[0]);
        if (i) lay_row(&l, FISH_SKIN, last.p, row.p, around + 1); else first = row;
        last = row;
    }
    const FishNode e = sea_section(f, 1.f); const Hang on = sea_held(f, 1.f);
    const uint32_t end = part_point(f, FISH_SKIN, v3(0.f, 1.f + e.w, e.z), (Told){{[SEA_ALONG] = 1.f, [SEA_ROUND] = 0.5f}}, &on);
    for (size_t j = 0; j < around; j++) part_face(f, FISH_SKIN, last.p[j], end, last.p[j + 1]);
    if (l.mouth) { mouthed(&l, &first); return; }
    Ids row = first;
    for (int i = f->plain ? 1 : 3; i > 0; i--) {
        Ids next = {0};
        for (size_t j = 0; j < around; j++) PUSH(f->m, next, skin_point(&l, -1.f + (float)i / (f->plain ? 2.f : 4.f), j, false, true));
        PUSH(f->m, next, next.p[0]);
        lay_row(&l, FISH_SKIN, next.p, row.p, around + 1);
        row = next;
    }
    const uint32_t pole = part_point(f, FISH_SKIN, surface(f, -1.f, 0.f), (Told){{[SEA_ROUND] = 0.5f}}, &on);
    f->b->part[FISH_SKIN].hang.p[pole] = rig_whole(l.head);
    for (size_t j = 0; j < around; j++) part_face(f, FISH_SKIN, pole, row.p[j], row.p[j + 1]);
}

// ---- its eyes, and a rim of skin round each
static void eyed(Fish *f) {
    const float *e = f->k->eye, r = e[2] * sqrtf((float)f->r->head), out = e[3] * r, ball = (r * r + out * out) / (2.f * out);
    const Hang on = rig_whole(part_named(f, "head"));
    for (int side = 0; side < 2; side++) {
        V3 n, p = sea_skin(f, e[0], e[1], &n);
        const V3 mid = add(p, mul(n, out - ball));
#define SIDE(v) (side ? v3(-X(v), Y(v), Z(v)) : (v))
        part_eye(f, SIDE(mid), SIDE(n), ball, asinf(leastf(r / ball, 1.f)), &on);
        if (f->plain) continue;
        // The rim: from under the ball over a soft edge down into the skin.
        static const float OFF[5] = {0.90f, 0.985f, 1.10f, 1.32f, 1.62f}, HIGH[5] = {-0.06f, 0.055f, 0.075f, 0.022f, -0.05f};
        const size_t many = part_many(f, 26.f, 12); Ids last = {0}; const V3 fore = unit(sub(v3(0.f, 1.f, 0.f), mul(n, Y(n)))), top = cross(fore, n);
        for (int i = 0; i < 5; i++) {
            Ids row = {0};
            for (size_t j = 0; j < many; j++) {
                const float a = FTAU * (float)j / (float)many; V3 q = add(p, add(mul(fore, r * OFF[i] * cosf(a)), mul(top, r * OFF[i] * sinf(a)))); const float t = mostf(Y(q), 0.002f); const FishNode s = sea_section(f, t); const float d = angle_to(&s, X(q), Z(q));
                q = add(surface(f, t, d), mul(way_out(f, t, d), r * HIGH[i] * (f->k->slits > 0.f && i && i < 4 ? 0.45f : 1.f)));
                PUSH(f->m, row, part_point(f, FISH_SKIN, SIDE(q), (Told){{[SEA_ALONG] = t, [SEA_ROUND] = d / FPI, [SEA_EYE] = 1.f - 0.25f * (float)i}}, &on));
            }
            for (size_t j = 0; i && j < many; j++) {
                const size_t k = (j + 1) % many;
                if (side) part_four(f, FISH_SKIN, last.p[j], row.p[j], row.p[k], last.p[k]); else part_four(f, FISH_SKIN, last.p[j], last.p[k], row.p[k], row.p[j]);
            }
            last = row;
        }
#undef SIDE
    }
}

// ---- its fins
/// Between the rays that are told, on a curve.
static FinRay ray_at(const FishFin *fin, float s) {
    size_t n = 0;
    while (n < COUNT(fin->ray) && (!n || fin->ray[n].s > fin->ray[n - 1].s)) n++;
    size_t i = 0;
    while (i + 2 < n && fin->ray[i + 1].s < s) i++;
    const FinRay *a = &fin->ray[i], *b = &fin->ray[i + 1 < n ? i + 1 : i], *z = &fin->ray[i ? i - 1 : i], *y = &fin->ray[i + 2 < n ? i + 2 : n - 1];
    const float w = mostf(b->s - a->s, 1e-6f), x = withinf((s - a->s) / w, 0.f, 1.f), x2 = x * x, x3 = x2 * x;
    FinRay o = {.s = s};
#define ON(c) ({ const float da = i ? (b->c - z->c) / (b->s - z->s) * w : b->c - a->c, db = i + 2 < n ? (y->c - a->c) / (y->s - a->s) * w : b->c - a->c; a->c * (2.f * x3 - 3.f * x2 + 1.f) + 0.7f * da * (x3 - 2.f * x2 + x) + b->c * (3.f * x2 - 2.f * x3) + 0.7f * db * (x3 - x2); })
    o.lean = ON(lean); o.long_ = mostf(ON(long_), 0.f);
#undef ON
    return o;
}
/// Its root's middle, which way that runs, which way its rays go and which way they lean to, for one on the left.
typedef struct { V3 root, along, out, back; float wide; bool paired; } Stands;
static Stands stands_at(const Fish *f, const FishFin *fin) {
    Stands s = {.wide = fin->to - fin->from, .paired = fin->is == FIN_BREAST || fin->is == FIN_BELLY};
    if (!s.paired) return s;
    V3 n; s.root = sea_skin(f, (fin->from + fin->to) * 0.5f, fin->at, &n);
    const float b = to_radians(fin->back), d = to_radians(fin->down), t = to_radians(fin->turn);
    s.out = v3(cosf(b) * cosf(d), sinf(b) * cosf(d), -sinf(d));
    // Its root lies on the skin, its flat runs with the root.
    const V3 e = v3(0.f, cosf(t), -sinf(t));
    s.along = unit(sub(e, mul(n, dot(e, n)))); s.back = unit(sub(e, mul(s.out, dot(e, s.out))));
    return s;
}
static const char *fin_bone(const Fish *f, const FishFin *fin, int part) {
    return rig_words(f->m, "fin_%s%s_l", fin->is == FIN_BREAST ? "breast" : "belly", part ? "_02" : "");
}
static bool jointed(const FishFin *fin) { return fin->is == FIN_BREAST && fin->flesh; }
static void finned(Fish *f, const FishFin *fin) {
    const FishKind *k = f->k; const bool tail = fin->is == FIN_TAIL || fin->is == FIN_FLUKE; const float size = tail ? (float)f->r->tail : (float)f->r->fins; const Stands st = stands_at(f, fin);
    const FishStuff stuff = fin->flesh ? FISH_SKIN : FISH_FIN; float longest = 0.f;
    for (size_t i = 0; i < COUNT(fin->ray); i++) longest = mostf(longest, fin->ray[i].long_);
    const float wide_ = st.paired || !tail ? st.wide : 0.1f; const size_t rays = fin->many > 1 ? place((double)fin->many) : 0;
    // Two columns a ray where they show, so that its rim can be scalloped; a wing is as fine as its shape wants.
    const bool shows = !fin->flesh && !f->plain && f->fine > 0.7f; const size_t across = f->plain ? (tail ? 4 : 2) / (f->fine < 0.3f ? 2 : 1) : shows ? (rays * 2 < 120 ? rays * 2 : 120) : part_many(f, tail ? 16.f : wide_ > 0.4f ? 30.f : 11.f, 4), out = f->plain ? 1 : part_many(f, longest > 0.12f ? 11.f : 7.f, 2);
    const float thick = fin->thick * (fin->flesh ? 1.f : 0.75f) * (f->plain ? 0.7f : 1.f); size_t low = 0, high = 0, first = 0, second = 0; const size_t wing = !st.paired ? 0 : part_named(f, fin_bone(f, fin, 0)), wrist = jointed(fin) ? part_named(f, fin_bone(f, fin, 1)) : wing; (void)low; (void)high;
    if (tail) first = part_named(f, "tail_01"), second = part_named(f, "tail_02");
    Leaves g = {0};
    for (size_t i = 0; i <= out; i++) for (size_t j = 0; j <= across; j++) {
        const float s = (float)j / (float)across, u = powf((float)i / (float)out, 0.85f); FinRay r = ray_at(fin, s);
        // Between two rays the skin does not come as far.
        const float dip = shows ? 1.f - (fin->is == FIN_BACK && !strcmp(k->name, "perch") && fin->from < 0.4f ? 0.20f : 0.035f) * (j % 2 ? 1.f : 0.f) * u * u : 1.f;
        const float knobs = fin->flesh && rays && !tail && s < 0.2f ? 1.f : 0.f;
        V3 at, base, d; const float bent = fin->bow * u, l = r.long_ * size * dip * u; Hang on;
        if (st.paired) {
            const float a = to_radians(r.lean + bent * 0.5f);
            base = add(st.root, mul(st.along, (s - 0.5f) * st.wide)); d = add(mul(st.out, cosf(a)), mul(st.back, sinf(a)));
            base = sub(base, mul(st.out, fin->thick * 1.6f + 0.004f));
            at = add(base, mul(d, l + (fin->thick * 1.6f + 0.004f) * (u > 0.f ? 1.f : 0.f)));
            const Hang body = sea_held(f, Y(base)); const Hang own = rig_whole(wing), tip = rig_whole(wrist);
            on = part_mixed(&body, &own, ease_(-0.02f, 0.18f, u)); if (wrist != wing) on = part_mixed(&on, &tip, ease_(0.32f, 0.62f, u));
        } else if (tail) {
            const FishNode n = sea_section(f, 0.985f); const bool flat = fin->is == FIN_FLUKE; const float half = flat ? n.w * 0.98f : (n.up + n.low) * 0.485f, a = to_radians(r.lean + (r.lean < 0.f ? -bent : bent) * 0.5f);
            // It begins inside the body, narrower there.
            const float in = 0.030f, narrow = u > 0.f ? 1.f : 0.80f, c = (s * 2.f - 1.f) * half * narrow, along = fin->from + (i ? 0.f : -in);
            base = flat ? v3(c, along, n.z) : v3(0.f, along, n.z + (n.up - n.low) * 0.5f + c); d = flat ? v3(sinf(a), cosf(a), 0.f) : v3(0.f, cosf(a), sinf(a));
            at = add(base, mul(d, l));
            const Hang body = sea_held(f, along), a_ = rig_whole(first), b_ = rig_whole(second); const float past = Y(at) - 0.985f;
            on = part_mixed(&body, &a_, ease_(-0.03f, 0.02f, past)); on = part_mixed(&on, &b_, ease_(0.02f, 0.10f, past));
        } else {
            const float t = to(fin->from, fin->to, s), sign = fin->is == FIN_BACK ? 1.f : -1.f, a = to_radians(r.lean + bent * 0.5f); const FishNode n = sea_section(f, t);
            const float in = fin->thick * 0.8f + 0.0045f * mostf(n.up, 0.02f) / 0.1f; base = v3(0.f, t, n.z + (sign > 0.f ? n.up : -n.low) - sign * in); d = v3(0.f, sinf(a), sign * cosf(a));
            at = add(base, mul(d, l + (i ? in : 0.f)));
            on = sea_held(f, t);
        }
        // As thick as a wing is, most a third of the way over; a skin between rays is thin and even.
        const float prof = fin->flesh ? 2.6f * sqrtf(s + 0.0008f) * (1.f - s) * (1.f + 0.25f * s) + 0.05f : (shows && !(j % 2) ? 1.f : 0.62f) * (s > 0.f ? 1.f : 1.5f), taper = fin->flesh ? 1.f - 0.80f * powf(u, 1.25f) : 1.f - 0.82f * powf(u, 0.8f);
        const float foot = fin->flesh ? 1.f + 0.55f * powf(1.f - u, 6.f) : 1.f + 1.2f * powf(1.f - u, 8.f);
        if (knobs > 0.f) at = sub(at, mul(st.paired ? st.back : v3(0.f, 1.f, 0.f), 0.006f * mostf(sinf(u * (float)rays * FPI), 0.f) * (1.f - s * 5.f)));
        const float t = st.paired ? Y(base) : tail ? 1.f : to(fin->from, fin->to, s);
        PUSH(f->m, g, ((Leaf){at, mostf(thick * prof * taper * foot, thick * 0.05f), {{[SEA_ALONG] = t, [SEA_ROUND] = fin->is == FIN_BACK ? 1.f : fin->is == FIN_UNDER || fin->is == FIN_BELLY ? 0.f : fin->is == FIN_BREAST ? 0.45f : fin->is == FIN_FLUKE ? 0.75f : fin->flesh ? 0.62f + 0.2f * (s - 0.5f) : 0.55f + 0.4f * (s - 0.5f), [SEA_OUT] = u, [SEA_RAY] = s}}, on}));
    }
    part_shell(f, stuff, &g, out, across);
    if (!st.paired) return;
    for (size_t i = 0; i < g.n; i++) { X(g.p[i].at) = -X(g.p[i].at); g.p[i].on = sea_mirrored(f, g.p[i].on); }
    part_shell(f, stuff, &g, out, across);
}
void sea_finned(Fish *f) {
    const FishKind *k = f->k;
    // An eel is led by its head; all else turns about its middle.
    f->at = k->spine > 10 ? k->neck + 0.05f : 0.38f;
    boned(f);
    for (size_t i = 0; i < COUNT(k->fin); i++) {
        const FishFin *n = &k->fin[i]; const Stands s = stands_at(f, n);
        if (!(n->from > 0.f)) continue;
        if (n->is == FIN_TAIL || n->is == FIN_FLUKE) part_bone(f, "tail_02", "tail_01", v3(0.f, 0.985f + 0.055f * (float)f->r->tail, sea_section(f, 0.985f).z));
        if (!s.paired) continue;
        const FinRay tip = ray_at(n, 0.3f); const float a = to_radians(tip.lean); size_t n_ = 0; float starts[20]; size_t bones[20]; (void)n_;
        // It hangs on the bone of the back that holds the body there.
        const size_t many = back_of(f, bones, starts); size_t on = 0;
        while (on + 1 < many && starts[on + 1] <= n->from) on++;
        for (int part = 0; part < (jointed(n) ? 2 : 1); part++) for (int side = 0; side < 2; side++) {
            V3 p = add(s.root, mul(add(mul(s.out, cosf(a)), mul(s.back, sinf(a))), part ? tip.long_ * 0.45f * (float)f->r->fins : 0.f));
            const char *left = fin_bone(f, n, part), *up = part ? fin_bone(f, n, 0) : f->b->bones.p[bones[on]].name;
            if (side) { X(p) = -X(p); left = rig_words(f->m, "%.*sr", (int)strlen(left) - 1, left); if (part) up = rig_words(f->m, "%.*sr", (int)strlen(up) - 1, up); }
            part_bone(f, left, up, p);
        }
    }
    skinned(f);
    eyed(f);
    for (size_t i = 0; i < COUNT(k->fin); i++) if (k->fin[i].from > 0.f) finned(f, &k->fin[i]);
    // Behind a tuna's fins stand small ones, one after another to its tail.
    if (!strcmp(k->name, "tuna") && !f->plain) for (int i = 0; i < 7; i++) for (int e = 0; e < 2; e++) {
        const float t = 0.655f + 0.040f * (float)i;
        finned(f, &(FishFin){.is = e ? FIN_UNDER : FIN_BACK, .from = t, .to = t + 0.016f, .thick = 0.0024f, .bow = 20.f, .many = 1, .flesh = true, .ray = {{0.f, 56.f, 0.026f}, {0.5f, 62.f, 0.024f}, {1.f, 72.f, 0.020f}}});
    }
}
