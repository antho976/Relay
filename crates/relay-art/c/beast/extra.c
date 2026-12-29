// What only the kinds of flock.c, wild.c and low.c have: a fleece, a trunk, feet that are neither paws nor hooves, horns that go on turning, a shell.
#include "beast/work.h"
#include "tex/noise.h"

#define UP v3(0.f, 0.f, 1.f)
#define AHEAD v3(0.f, -1.f, 0.f)
#define LEVEL ((D3){{0., 0., 0.}})
static PathNode node(V3 at, float r0, float r1, float r2, float r3, float square) { return (PathNode){at, {r0, r1, r2, r3}, square}; }
static void laid(BodyMake *b, PathNodes nodes, V3 over, float e0, float e1, float melt, bool both) { body_put(b, as_path(path_new(b->m, nodes, over, (float[2]){e0, e1})), flesh_join(melt), both); }

// ------------------------------------------------------------------ a fleece
/// Wool stands in clumps with clefts between them, and those in larger ones.
float extra_wool(V3 at) {
    const Wrap none = {{0, 0, 0}};
    V3 q = left_of(at);
    float a = noise_smooth(mul(q, 11.f), 71, none), b = noise_smooth(mul(q, 27.f), 72, none);
    return 0.66f + 0.36f * ease(2.6f * fabsf(a)) + 0.14f * ease(2.4f * fabsf(b));
}

// ------------------------------------------------------------------ a trunk
Snout extra_snout(Mem *m, const BeastHead *h) {
    Snout s = {0};
    for (size_t i = 0; i < h->of.snout.n; i++) {
        V3 x = AT(h->of.snout, i);
        PUSH(m, s.at, beast_head_p(h, 0.f, x.c[0], x.c[1]));
        PUSH(m, s.r, x.c[2] * h->long_);
        PUSH(m, s.far, i ? AT(s.far, i - 1) + len(sub(AT(s.at, i), AT(s.at, i - 1))) : 0.f);
    }
    return s;
}
/// Its first place lies inside the head, its last is where it ends.
void extra_snout_bones(Mem *m, const BeastHead *h, SkelBones *out) {
    Snout s = extra_snout(m, h);
    const char *up = "head";
    for (size_t i = 1; i + 1 < s.at.n; i++) {
        const char *n = rig_words(m, "trunk_%02zu", i);
        PUSH(m, *out, (SkelBone){n, up, AT(s.at, i)});
        up = n;
    }
}
void extra_snout_flesh(const BeastHead *h, BodyMake *b) {
    Mem *m = b->m;
    Snout s = extra_snout(m, h);
    size_t n = s.at.n;
    PathNodes nodes = {0};
    // Round before, flat behind, where its two long muscles leave a groove.
    for (size_t i = 0; i < n; i++) { float r = AT(s.r, i); PUSH(m, nodes, node(AT(s.at, i), r, r, r * 1.02f, r * 0.80f, 2.3f)); }
    float tip = AT(s.r, n - 1);
    laid(b, nodes, h->up, 0.05f * h->long_, 0.35f * tip, 0.10f * h->long_, false);
    // Two nostrils in its end, and over them the finger it takes hold with.
    V3 end = AT(s.at, n - 1), way = unit(sub(end, AT(s.at, n - 2))), over = unit(sub(h->up, mul(way, dot(h->up, way))));
    body_put(b, as_form((Form){.is = FORM_BAR, .a = add(end, add(v3(0.42f * tip, 0.f, 0.f), mul(way, 0.10f * tip))), .b = add(end, add(v3(0.44f * tip, 0.f, 0.f), mul(way, 1.5f * tip))), .ra = 0.16f * tip, .rb = 0.26f * tip}), flesh_take(0.14f * tip), true);
    body_put(b, as_form((Form){.is = FORM_BAR, .a = add(end, add(mul(over, 0.62f * tip), mul(way, -0.3f * tip))), .b = add(end, add(mul(over, 0.74f * tip), mul(way, 0.85f * tip))), .ra = 0.36f * tip, .rb = 0.16f * tip}), flesh_join(0.25f * tip), false);
}

// ------------------------------------------------------------------ a hump, a dewlap, an udder (BeastLump)
void extra_lumps(const BeastPlan *p, BodyMake *b) {
    for (size_t i = 0; i < p->lumps.n; i++) {
        const BeastLump *l = &AT(p->lumps, i);
        V3 at = joint(l->at), r = v3(l->r.c[2], l->r.c[0], l->r.c[1]);
        D3 turn = {{(double)l->tip, 0., 0.}};
        bool both = l->at.c[2] > 1e-4f;
        if (l->raise != 0.f) body_raise(b, at, r, turn, l->raise, both);
        else body_egg(b, at, r, turn, l->melt, both);
    }
}

// ------------------------------------------------------------------ feet
/// A round sole of thick skin, wider than the leg over it, its nails along the front.
static void pad(const BeastPlan *p, BodyMake *b, const V3 *joints, V3 knuckle, V3 tip, float wide, bool fore, Claws *claws) {
    float long_ = mostf(knuckle.c[1] - tip.c[1], 0.01f), kz = knuckle.c[2], y = knuckle.c[1] - 0.42f * long_;
    PathNodes n = {0};
    V3 top = plan_along(joints, 5, 2.94f);
    PUSH(b->m, n, node(top, wide * 0.72f, wide * 0.72f, wide * 0.70f, wide * 0.74f, 2.f));
    // Two toes lie flat and spread out only by the floor; a column goes over into its sole.
    const bool two = p->kind->foot.toe > 0.45f * p->kind->foot.wide && p->kind->cover == HIDE_COAT;
    float mid = two ? 0.70f : 0.86f, low = two ? 0.90f : 1.02f;
    PUSH(b->m, n, node(v3(knuckle.c[0], lerp(knuckle, v3(knuckle.c[0], y, 0.f), two ? 0.25f : 0.5f).c[1], kz * (two ? 0.62f : 0.80f)), wide * mid, wide * mid, wide * (mid + 0.06f), wide * mid, 2.1f));
    PUSH(b->m, n, node(v3(knuckle.c[0], y, kz * (two ? 0.22f : 0.34f)), wide * low, wide * low, wide * (low + 0.08f), wide * (low - 0.04f), 2.2f));
    PUSH(b->m, n, node(v3(knuckle.c[0], y, 0.f), wide * 1.04f, wide * 1.04f, wide * 1.13f, wide * 1.00f, 2.2f));
    laid(b, n, AHEAD, wide * 0.4f, 0.002f, wide * 0.35f, true);
    // As many as a kind has: two toes with a cleft between them, or five nails on one sole.
    int many = two ? 2 : fore ? 5 : 4;
    if (many == 2) {
        body_put(b, as_form((Form){.is = FORM_EGG, .a = v3(knuckle.c[0], y - wide * 1.05f, 0.f), .b = v3(wide * 0.09f, wide * 0.62f, kz * 0.62f), .turn = {v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), UP}}), flesh_take(wide * 0.10f), true);
        for (int i = -1; i < 2; i += 2) body_raise(b, v3(knuckle.c[0] + (float)i * wide * 0.52f, y - wide * 0.70f, kz * 0.40f), v3(wide * 0.50f, wide * 0.70f, kz * 0.55f), LEVEL, wide * 0.10f, true);
    }
    for (int i = 0; i < many; i++) {
        float a = many == 2 ? (i ? 0.42f : -0.42f) : (many == 5 ? 0.56f : 0.60f) * ((float)i - 0.5f * (float)(many - 1)), s = sinf(a), c = cosf(a);
        float side = many == 2 ? 1.f : 1.f - 0.10f * fabsf((float)i - 0.5f * (float)(many - 1));
        PUSH(b->m, *claws, (Claw){.at = v3(knuckle.c[0] + s * wide * 1.04f, y - c * wide * 1.125f, 0.f), .way = v3(s, -c, 0.f), .long_ = side, .thick = side, .fore = fore});
    }
}
/// Fingers bent under: it goes on the backs of their middle joints, the thumb hanging free.
static void fist(const BeastPlan *p, BodyMake *b, V3 wrist, V3 knuckle, V3 tip, Claws *claws) {
    float wide = p->foot.wide, toe = p->foot.toe, long_ = mostf(knuckle.c[1] - tip.c[1], 0.01f);
    PathNodes n = {0};
    PUSH(b->m, n, node(wrist, wide * 0.62f, wide * 0.62f, wide * 0.44f, wide * 0.50f, 2.2f));
    PUSH(b->m, n, node(lerp(wrist, knuckle, 0.55f), wide * 0.86f, wide * 0.80f, wide * 0.44f, wide * 0.52f, 2.4f));
    PUSH(b->m, n, node(knuckle, wide * 0.98f, wide * 0.94f, wide * 0.42f, wide * 0.44f, 2.4f));
    laid(b, n, AHEAD, wide * 0.3f, wide * 0.3f, wide * 0.30f, true);
    for (int k = 0; k < 4; k++) {
        float x = ((float)k - 1.5f) * wide * 0.50f, r = toe * (k == 0 || k == 3 ? 0.92f : 1.f);
        V3 from = add(knuckle, v3(x * 0.96f, -0.10f * long_, -0.10f * knuckle.c[2])), bend = v3(knuckle.c[0] + x * 1.06f, knuckle.c[1] - long_ * (k == 0 || k == 3 ? 0.86f : 1.f), r * 1.04f);
        V3 back = v3(bend.c[0], bend.c[1] + long_ * 1.05f, r * 1.02f), end = add(back, v3(0.f, long_ * 0.10f, r * 1.9f));
        body_raise(b, add(from, v3(0.f, -r * 0.5f, r * 0.6f)), v3(r * 1.1f, r * 1.3f, r * 1.2f), LEVEL, r * 0.22f, true);
        body_bar(b, from, bend, r * 1.02f, r * 1.04f, toe * 0.35f, true);
        body_bar(b, bend, back, r * 1.04f, r * 0.94f, toe * 0.20f, true);
        body_bar(b, back, end, r * 0.92f, r * 0.76f, toe * 0.20f, true);
    }
    V3 thumb = add(lerp(wrist, knuckle, 0.45f), v3(-wide * 0.72f, 0.f, 0.f)), end = add(thumb, v3(-wide * 0.20f, -long_ * 0.30f, -knuckle.c[2] * 0.62f));
    body_bar(b, thumb, end, toe * 0.92f, toe * 0.74f, toe * 0.7f, true);
    PUSH(b->m, *claws, (Claw){.at = add(end, v3(-toe * 0.55f, -toe * 0.10f, -toe * 0.30f)), .way = v3(-1.f, -0.2f, 0.1f), .long_ = 0.8f, .thick = 0.8f, .fore = true});
}
/// A flat foot, four toes ahead and the great one off to the inside, as a hand has its thumb.
static void grasping(const BeastPlan *p, BodyMake *b, V3 hock, V3 knuckle, V3 tip, Claws *claws) {
    float wide = p->foot.wide, toe = p->foot.toe, long_ = mostf(knuckle.c[1] - tip.c[1], 0.01f), kz = knuckle.c[2];
    PathNodes n = {0};
    V3 heel = v3(hock.c[0], hock.c[1] + wide * 0.45f, kz * 0.72f);
    PUSH(b->m, n, node(heel, wide * 0.50f, wide * 0.50f, kz * 0.80f, heel.c[2] + 0.001f, 2.3f));
    PUSH(b->m, n, node(v3(hock.c[0], hock.c[1], kz * 0.85f), wide * 0.60f, wide * 0.60f, kz * 1.2f, kz * 0.85f + 0.001f, 2.3f));
    PUSH(b->m, n, node(lerp(hock, knuckle, 0.6f), wide * 0.72f, wide * 0.78f, kz * 0.62f, lerp(hock, knuckle, 0.6f).c[2] + 0.001f, 2.4f));
    PUSH(b->m, n, node(knuckle, wide * 0.90f, wide * 0.84f, kz * 0.50f, kz + 0.001f, 2.4f));
    laid(b, n, UP, 0.02f, 0.03f, 0.035f, true);
    for (int k = 0; k < 4; k++) {
        float x = ((float)k - 1.30f) * wide * 0.47f, r = toe * (1.f - 0.07f * (float)k), far = long_ * (k == 0 ? 0.94f : k == 1 ? 1.f : k == 2 ? 0.92f : 0.78f);
        V3 from = add(knuckle, v3(x * 0.92f, 0.f, -0.10f * kz)), to = v3(knuckle.c[0] + (tip.c[0] - knuckle.c[0]) + x * 1.08f, knuckle.c[1] - far, r), bend = lerp(from, to, 0.55f);
        bend.c[2] = r * 1.55f;
        body_bar(b, from, bend, r * 1.04f, r, toe * 0.35f, true);
        body_bar(b, bend, to, r, r * 0.94f, toe * 0.18f, true);
        PUSH(b->m, *claws, (Claw){.at = add(to, v3(0.f, -r * 0.62f, r * 0.55f)), .way = unit(v3(0.f, -0.6f, 1.f)), .long_ = 0.8f, .thick = 0.85f, .fore = false});
    }
    V3 root = add(lerp(hock, knuckle, 0.62f), v3(-wide * 0.55f, 0.f, 0.f)), to = v3(root.c[0] - wide * 0.60f, root.c[1] - long_ * 0.85f, toe * 1.10f);
    root.c[2] = toe * 1.5f;
    body_bar(b, root, to, toe * 1.35f, toe * 1.12f, toe * 0.8f, true);
    PUSH(b->m, *claws, (Claw){.at = add(to, v3(-toe * 0.2f, -toe * 0.75f, toe * 0.55f)), .way = unit(v3(-0.2f, -0.6f, 1.f)), .long_ = 1.f, .thick = 1.1f, .fore = false});
}
/// Long thin toes in a fan. `web`: how far out toward their tips the skin between them reaches.
static void webbed(const BeastPlan *p, BodyMake *b, V3 knuckle, V3 tip, int many, float out, float web) {
    float toe = p->foot.toe, long_ = mostf(knuckle.c[1] - tip.c[1], 0.01f), wide = p->foot.wide;
    body_egg(b, add(knuckle, v3(0.f, 0.f, -0.25f * knuckle.c[2])), v3(wide * 0.62f, wide * 0.70f, knuckle.c[2] * 0.62f), LEVEL, toe * 1.2f, true);
    V3 ends[5], mids[5];
    // Which way the whole foot points.
    float to_side = atan2f(tip.c[0] - knuckle.c[0], long_), whole = len(sub(v3(tip.c[0], tip.c[1], 0.f), v3(knuckle.c[0], knuckle.c[1], 0.f)));
    for (int k = 0; k < many; k++) {
        float s = ((float)k - 0.5f * (float)(many - 1)) / (float)(many - 1), a = to_side + s * out, far = whole * (many == 5 ? (float[5]){0.42f, 0.62f, 0.84f, 1.05f, 0.80f}[k] : (float[4]){0.72f, 0.80f, 1.f, 0.78f}[k]);
        V3 from = add(knuckle, v3(sinf(a) * wide * 0.4f, -cosf(a) * wide * 0.4f, -0.30f * knuckle.c[2]));
        ends[k] = v3(knuckle.c[0] + sinf(a) * far, knuckle.c[1] - cosf(a) * far, toe * 0.92f), mids[k] = lerp(from, ends[k], 0.45f);
        mids[k].c[2] = toe * 1.5f;
        body_bar(b, from, mids[k], toe * 1.10f, toe * 0.92f, toe * 0.7f, true);
        body_bar(b, mids[k], ends[k], toe * 0.92f, toe * 0.72f, toe * 0.4f, true);
        // Round at the tip, and swollen under each joint.
        body_egg(b, ends[k], all3(toe * 0.92f), LEVEL, toe * 0.35f, true);
        body_egg(b, add(mids[k], v3(0.f, 0.f, -toe * 0.45f)), v3(toe * 1.05f, toe * 1.2f, toe * 0.8f), LEVEL, toe * 0.35f, true);
    }
    if (web > 0.f) for (int k = 0; k + 1 < many; k++) {
        // Two thin leaves to each gap: from the knuckle on, hanging in at their edge.
        V3 a = lerp(knuckle, ends[k], web), c = lerp(knuckle, ends[k + 1], web), mid = lerp(a, c, 0.5f), root = v3(knuckle.c[0], knuckle.c[1], toe * 0.9f);
        PathNodes n = {0};
        float half = 0.5f * len(sub(a, c));
        PUSH(b->m, n, node(root, toe * 0.8f, toe * 0.8f, toe * 0.30f, toe * 0.30f, 2.2f));
        PUSH(b->m, n, node(lerp(root, v3(mid.c[0], mid.c[1], toe * 0.9f), 0.55f), half * 0.60f, half * 0.60f, toe * 0.24f, toe * 0.24f, 2.2f));
        PUSH(b->m, n, node(lerp(root, v3(mid.c[0], mid.c[1], toe * 0.8f), 0.90f), half * 0.92f, half * 0.92f, toe * 0.20f, toe * 0.20f, 2.2f));
        laid(b, n, UP, 0.f, toe * 0.4f, toe * 0.35f, true);
    }
}
void extra_feet(const BeastPlan *p, BodyMake *b, V3 hock, Claws *claws) {
    V3 wrist = joint(p->fore[3]), knuckle = joint(p->fore[4]), tip = joint(p->fore[5]), knuckle2 = joint(p->hind[3]), tip2 = joint(p->hind[4]);
    b->part = part_of(PART_ARM);
    if (p->foot.is == FOOT_PAD) pad(p, b, p->fore + 1, knuckle, tip, p->foot.wide, true, claws);
    else if (p->foot.is == FOOT_FIST) fist(p, b, wrist, knuckle, tip, claws);
    else webbed(p, b, knuckle, tip, 4, 1.7f, 0.f);
    b->part = part_of(PART_LEG);
    if (p->foot.is == FOOT_PAD) pad(p, b, p->hind, knuckle2, tip2, p->foot.wide * 0.96f, false, claws);
    else if (p->foot.is == FOOT_FIST) grasping(p, b, hock, knuckle2, tip2, claws);
    else {
        // The long heel of one that leaps.
        body_bar(b, hock, knuckle2, p->foot.wide * 0.50f, p->foot.wide * 0.56f, p->foot.wide * 0.4f, true);
        webbed(p, b, knuckle2, tip2, 5, 1.25f, 0.80f);
    }
}
/// A nail that lies on a toe or on the edge of a sole: a flat half round, its lower edge on the floor where it stands on a sole.
Rind extra_nail(Mem *m, const Claw *c, float wide, float high, float thick, size_t sides) {
    V3 out = unit(c->way), up = fabsf(out.c[2]) > 0.5f ? unit(cross(v3(1.f, 0.f, 0.f), out)) : UP;
    if (up.c[2] < 0.f) up = mul(up, -1.f);
    V3 line[5];
    Row2 r[5];
    static const float WIDE[5] = {0.90f, 1.f, 0.96f, 0.74f, 0.16f}, FAT[5] = {0.90f, 1.f, 0.92f, 0.70f, 0.20f};
    for (int i = 0; i < 5; i++) {
        float t = (float)i / 4.f;
        line[i] = add(c->at, add(mul(up, high * t + 0.0005f), mul(out, -thick * (0.42f + 0.70f * t * t))));
        r[i] = (Row2){{0.5f * wide * WIDE[i], thick * FAT[i]}};
    }
    return bits_tube(m, line, r, 5, out, sides);
}

// ------------------------------------------------------------------ a horn that goes on turning
/// Ribbed across, more so near its root.
Rind extra_coil(Mem *m, const BeastHead *h, const BeastHorn *x, V3 at, float long_, float r, size_t rows, size_t sides) {
    V3 way = unit(beast_head_way(h, 0.f, x->way.c[1], x->way.c[2])), bend = beast_head_way(h, 0.f, x->bend.c[1], x->bend.c[2]);
    bend = unit(sub(bend, mul(way, dot(way, bend))));
    V3s line = {0};
    struct { Row2 *p; size_t n, cap; } wide = {0};
    V3 q = at;
    for (size_t i = 0; i <= rows; i++) {
        float t = (float)i / (float)rows, thin = mostf(1.f - powf(t, 1.35f), 0.05f), rib = 1.f + 0.055f * (1.f - t) * ((i & 1) ? 1.f : -1.f);
        PUSH(m, line, q);
        PUSH(m, wide, (Row2){{r * thin * rib * 0.86f, r * thin * rib}});
        // Tighter as it gets thinner.
        float a = x->coil * TAU_F * (0.62f * t + 0.38f * t * t);
        V3 on = unit(add(add(mul(way, cosf(a)), mul(bend, sinf(a))), v3(x->way.c[0] * (1.f - t) + x->bend.c[0] * t, 0.f, 0.f)));
        q = add(q, mul(on, long_ / (float)rows * (1.25f - 0.5f * t)));
    }
    return bits_tube(m, line.p, wide.p, line.n, v3(1.f, 0.f, 0.f), sides);
}

// ------------------------------------------------------------------ a shell
/// A dome over a plate, one closed body between them open before and behind where head, legs and tail come out: over it from the middle of the back
/// to its rim, round that and in under it, then the plate, which stands free of the rim but at the sides.
Rind extra_shell(Mem *m, const BeastPlan *p, float fine) {
    const BeastShell *s = &p->kind->shell;
    float size = p->fore[1].c[1] / p->kind->fore[1].c[1], fat = 1.f + 0.06f * p->fat;
    V3 mid = aside(s->ahead * size, s->up * size, 0.f);
    uint32_t round_ = (uint32_t)(fine * 64.f) / 2 * 2, rows = (uint32_t)(fine * 20.f) + 6, inner = rows / 2;
    Rind out = {0};
    // ---- the dome, outside and then inside
    for (uint32_t face = 0; face < 2; face++) {
        uint32_t n = face ? inner : rows;
        for (uint32_t i = 0; i <= n; i++) for (uint32_t k = 0; k < round_; k++) {
            float a = (float)k / (float)round_ * TAU_F, c = cosf(a), sn = sinf(a), t = (float)(face ? n - i : i) / (float)n;
            // Wider behind than before, its rim drawn out in a brim, notched over the neck.
            float lat = t * PI_F * 0.5f, flat = powf(sinf(lat), 0.86f), high = powf(mostf(cosf(lat), 0.f), 0.92f);
            float brim = 1.f + 0.060f * ease((t - 0.82f) / 0.18f), wide = s->wide * (1.f - 0.10f * c) * fat, notch = 1.f - 0.055f * expf(-sq(sn / 0.30f)) * (c > 0.f ? 1.f : 0.4f) * ease((t - 0.7f) / 0.3f);
            V3 q = v3(sn * flat * wide * brim * notch, -c * flat * s->long_ * brim * notch, high * s->high + 0.030f * ease((t - 0.86f) / 0.14f) * fabsf(c));
            if (face) q = v3(q.c[0] * (1.f - s->thick / s->wide), q.c[1] * (1.f - s->thick / s->long_), q.c[2] * (1.f - s->thick / s->high) - s->thick * 0.9f * (1.f - high));
            PUSH(m, out.at, add(mid, mul(q, size)));
        }
        uint32_t base = face ? (rows + 1) * round_ : 0;
        for (uint32_t i = 0; i < n; i++) for (uint32_t k = 0; k < round_; k++) {
            uint32_t a = base + i * round_ + k, b = base + i * round_ + (k + 1) % round_, c = a + round_, d = b + round_;
            // At the top of the dome a row is one place.
            if (face || i) PUSH(m, out.tris, (Tri){{a, d, b}});
            if (!face || i + 1 < n) PUSH(m, out.tris, (Tri){{a, c, d}});
        }
    }
    for (uint32_t k = 0; k < round_; k++) {
        uint32_t a = rows * round_ + k, b = rows * round_ + (k + 1) % round_, c = (rows + 1) * round_ + k, d = (rows + 1) * round_ + (k + 1) % round_;
        PUSH(m, out.tris, (Tri){{a, d, b}});
        PUSH(m, out.tris, (Tri){{a, c, d}});
    }
    // ---- the plate under it, and the bridge that joins the two at each side
    uint32_t base = (uint32_t)out.at.n, across = 14;
    for (uint32_t i = 0; i <= round_; i++) for (uint32_t k = 0; k < across * 2; k++) {
        float t = (float)i / (float)round_ * 2.f - 1.f, a = (float)k / (float)(across * 2) * TAU_F, side = cosf(a), over = sinf(a);
        float x = copysignf(powf(fabsf(side), 0.55f), side), bridge = ease((0.46f - fabsf(t)) / 0.16f), end = powf(mostf(1.f - powf(fabsf(t), 5.f), 0.f), 0.5f);
        float wide = s->wide * fat * (0.62f * end * (1.f - 0.12f * ease((fabsf(t) - 0.40f) / 0.3f)) + 0.300f * bridge), edge = ease((fabsf(x) - 0.62f) / 0.38f);
        // Where the bridge is its edge goes up to the rim.
        V3 q = v3(x * wide, -t * 0.88f * s->long_, -s->deep + over * s->thick * 0.85f * mostf(end, 0.05f) + bridge * edge * (s->deep - 0.2f * s->thick) + 0.10f * s->deep * sq(t) * sq(t));
        PUSH(m, out.at, add(mid, mul(q, size)));
    }
    uint32_t n = across * 2;
    for (uint32_t i = 0; i < round_; i++) for (uint32_t k = 0; k < n; k++) {
        uint32_t a = base + i * n + k, b = base + i * n + (k + 1) % n, c = a + n, d = b + n;
        PUSH(m, out.tris, (Tri){{a, b, d}});
        PUSH(m, out.tris, (Tri){{a, d, c}});
    }
    for (uint32_t e = 0; e < 2; e++) for (uint32_t k = 1; k + 1 < n; k++) {
        uint32_t a = base + (e ? round_ * n : 0);
        PUSH(m, out.tris, (e ? (Tri){{a, a + k, a + k + 1}} : (Tri){{a, a + k + 1, a + k}}));
    }
    return out;
}
