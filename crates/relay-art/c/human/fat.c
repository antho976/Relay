// Weight past what a build's sliders give: flesh laid on a body by place, how much of it and how loose. Each place is a swelling under the
// skin and rolls that hang from it (roll.c), laid from the lowest up, each found by going out from the bones to the skin there is so far.
// Numbers are metres on a body of 1.8 m, `d` metres below the neck's root. The C of src/rig/human/fat.rs.
#include "human/head.h"
#include "human/make.h"

/// What `all` lays, and weight past 1.
static const struct { const char *at; double k; } ALL[16] = {{"arms", 1.}, {"forearms", 0.8}, {"seat", 0.8}, {"hips", 1.}, {"thighs", 1.}, {"knees", 0.8}, {"ankles", 0.7}, {"belly", 1.}, {"waist", 1.},
    {"back", 1.}, {"chest", 1.}, {"shoulders", 0.8}, {"neck", 1.}, {"cheeks", 0.7}, {"jowls", 0.9}, {"chins", 1.}};
static size_t place_of(const char *at) { size_t i = 0; while (i < 16 && strcmp(ALL[i].at, at)) i++; return i; }
static bool is(const char *a, const char *b) { return !strcmp(a, b); }

/// Numbers in a row and how many: read smoothly from a roll's one end to its other.
typedef struct { const float *p; size_t n; } Line;
#define LINE(...) (Line){(const float[]){__VA_ARGS__}, sizeof((const float[]){__VA_ARGS__}) / sizeof(float)}
static float along(Line l, float t) { return roll_along(l.p, l.n, t); }
/// One roll as it is laid. round: degrees round the body from, to. d: metres below the neck's root that it hangs from, and drop how far its
/// tip is under that; r: how thick its tip is; clear: how much of the tip stands clear of the skin, 0 sunk in, 1 off it.
typedef struct { float round[2]; Line d, drop, r; float clear; bool both; } Lay;
/// A roll part way round a limb: how far along it, how far down it hangs, how thick, how clear of the skin, which side it is on and how many
/// degrees to either side of that, and how much its ends rise.
typedef struct { float t, drop, r, clear; V3 to; float wide, slant; } Cuff;
/// A chin under the chin: the heights it hangs from and to in front, how thick, how much farther out than the chin, how far round to each
/// side and how much higher there.
typedef struct { float from, tip, r, out, wide, rise; } Bib;
typedef struct {
    Mem *m, room;               // room: the field's own, given back when flesh is laid on
    unsigned threads;
    Fleshes pieces;
    bool has_field;
    FleshField field;
    SkelBones b;
    const RHumanFace *face;
    const HumanRecipe *h;
    const Brute *brute;
    float s;
    V3 neck;
    float y;                    // the trunk's middle, front to back; `bent`: the same of a bent back, height by height
    Spine bent;
    float fork;                 // how low the trunk goes before it is two legs
    uint32_t seed;
    float mids[71];
} Body;

static V3 face_at(const RHumanFace *f, float x, float y, float z) { return add(f->at, v3(x * f->cm, y * f->cm, z * f->cm)); }
/// A place of a person's face on this one, whose jaw and brow may be pressed into an ogre's.
static V3 on(const Body *w, float x, float y, float z) { V3 p = v3(x, y, z); if (w->brute) p = brute_press(w->brute, p); return face_at(w->face, p.c[0], p.c[1], p.c[2]); }
static void put(Body *w, FleshShape shape, FleshWhat what, PartIs part, bool both) {
    Flesh p = flesh_new(shape, what, part_of(part));
    if (both) PUSH(w->m, w->pieces, flesh_across(w->m, &p));
    PUSH(w->m, w->pieces, p);
    w->has_field = false;
}
static Form egg_of(V3 at, V3 r, D3 rot) { Form f = {.is = FORM_EGG, .a = at, .b = r}; grow_rows(rot, f.turn); return f; }
static void egg(Body *w, V3 at, V3 r, D3 rot, float melt, PartIs part, bool both) { put(w, as_form(egg_of(at, r, rot)), flesh_join(melt * w->s), part, both); }
static void bar(Body *w, V3 a, V3 b, float ra, float rb, float melt, PartIs part) { put(w, as_form((Form){.is = FORM_BAR, .a = a, .b = b, .ra = ra, .rb = rb}), flesh_join(melt * w->s), part, true); }
static const FleshField *field_of(Body *w) {
    if (!w->has_field) {
        mem_close(&w->room);
        mem_open(&w->room);
        w->field = flesh_field(&w->room, w->pieces, w->threads);
        w->has_field = true;
    }
    return &w->field;
}
#define BUT_ARM (PART_ALL & ~PART_BIT(PART_ARM))
/// Where the skin is, going out from a place inside; the first there is. trunk: the trunk's skin, not that of an arm it goes on into.
static V3 out_of(Body *w, V3 from, V3 dir, bool trunk) {
    const FleshField *f = field_of(w);
    V3 p = from;
    float far = 0.f;
    while (far < 1.2f * w->s) {
        float d = flesh_at(f, p);
        if (d >= 0.f) break;
        if (trunk && flesh_from_part(f, p, BUT_ARM) > mostf(flesh_from_part(f, p, PART_BIT(PART_ARM)) + 0.004f * w->s, 0.f)) break;
        far += mostf(-d * 0.8f, 0.0015f * w->s);
        p = add(from, mul(dir, far));
    }
    return p;
}
static V3 out(Body *w, V3 from, V3 dir) { return out_of(w, from, dir, false); }
/// How much nearer an arm than it should be a ball at a place is.
static float beside(Body *w, V3 p, float r) {
    const FleshField *f = field_of(w);
    V3 q = v3(fabsf(p.c[0]), p.c[1], p.c[2]);
    // At the armpit they are one.
    float near = withinf((q.c[0] - body_bone(w->b, "upperarm_l").c[0]) / (0.05f * w->s), -1.f, 0.f) + 1.f;
    return mostf(r + 0.030f * w->s - flesh_from_part(f, q, PART_BIT(PART_ARM)), 0.f) * near;
}
static float mid_at(const Body *w, float z) { return w->brute ? spine_height(&w->bent, z).c[1] : w->y; }
/// The trunk's skin at so many metres below the neck's root, so many degrees round.
static V3 trunk(Body *w, float d, float degrees) {
    float z = w->neck.c[2] - leastf(d, w->fork) * w->s;
    V3 p = out_of(w, v3(0.f, mid_at(w, z), z), roll_way(degrees), true);
    return v3(p.c[0], p.c[1], w->neck.c[2] - d * w->s);
}
static void hang(Body *w, RollCuts cuts, float above, float under, PartIs part, bool both) {
    // No crease is finer than the grid a body is made in.
    if (part != PART_HEAD) { under = mostf(under, 0.008f * w->s); above = mostf(above, under); }
    put(w, as_roll(roll_new(w->m, cuts, false, above, under)), flesh_does(FLESH_HANG, 0.f), part, both);
}
static float ending(float x) { return leastf(x / 0.16f, 1.f); }
static void roll(Body *w, Lay l, float above, float under, PartIs part) {
    enum { N = 22 };
    float s = w->s;
    uint32_t seed = ++w->seed;
    RollCuts cuts = {0};
    for (int i = 0; i <= N; i++) {
        float t = (float)i / (float)N, g = l.round[0] + (l.round[1] - l.round[0]) * t;
        // No two hand widths of it hang alike; both sides do.
#define ODD(k, by) (1.f + (by) * roll_lumps(v3(fabsf(to_radians(g)) * 2.2f, (float)(k) * 7.f, 0.5f), seed))
        // An end that is not at the middle line runs out under the skin.
        float k = powf((fabsf(l.round[0]) < 12.f ? 1.f : ending(t)) * (fabsf(l.round[1]) > 168.f ? 1.f : ending(1.f - t)), 0.7f);
        float r = mostf(along(l.r, t), 0.002f) * s * ODD(1, 0.13f), d = along(l.d, t), drop = along(l.drop, t) * ODD(2, 0.22f), ra = r * 0.45f;
        V3 dir = roll_way(g);
        V3 top = sub(trunk(w, d, g), mul(dir, ra * 1.3f + r * (1.f - k)));
        V3 tip = add(trunk(w, d + drop, g), mul(dir, r * (l.clear * ODD(3, 0.2f) * 2.f - 1.f) - r * 1.1f * (1.f - k)));
#undef ODD
        // An arm beside it keeps its room: rolls may not grow into it.
        float room = mostf(beside(w, tip, r), beside(w, lerp(top, tip, 0.5f), r * 0.8f));
        PUSH(w->m, cuts, ((RollCut){sub(top, mul(dir, room * 0.7f)), sub(tip, mul(dir, room)), ra, r}));
    }
    roll_smooth(w->m, cuts, false, 2);
    hang(w, cuts, above * s, under * s, part, l.both);
}
/// A roll part way round a limb, over a joint: it hangs down the limb, most on the side `to` and not at all across from it.
static void cuff(Body *w, V3 a, V3 b, Cuff c, PartIs part) {
    enum { N = 14 };
    uint32_t seed = ++w->seed;
    float s = w->s;
    V3 long_ = unit(sub(b, a)), to = unit(sub(c.to, mul(long_, dot(c.to, long_)))), v = cross(long_, to);
    RollCuts cuts = {0};
    for (int i = 0; i <= N; i++) {
        float x = (float)i / (float)N * 2.f - 1.f, turn = x * to_radians(c.wide), sn = sinf(turn), cs = cosf(turn);
        V3 dir = add(mul(to, cs), mul(v, sn));
        float k = along(LINE(0.35f, 0.75f, 0.95f, 1.f, 0.95f, 0.75f, 0.35f), (x + 1.f) / 2.f) * (1.f + 0.15f * roll_lumps(v3(x * 2.f, 3.f, 0.5f), seed)), r = c.r * s * k;
        // Lowest on that side: the fold runs slantwise.
        V3 at = add(lerp(a, b, c.t), mul(long_, -c.slant * s * (1.f - cs))), low = add(at, mul(long_, c.drop * s * k));
        float sink = r * 1.1f * (1.f - leastf((1.f - fabsf(x)) / 0.3f, 1.f));
        PUSH(w->m, cuts, ((RollCut){sub(out(w, at, dir), mul(dir, r * 0.6f + sink)), add(out(w, low, dir), mul(dir, r * (c.clear * 2.f - 1.f) - sink)), r * 0.45f, r}));
    }
    roll_smooth(w->m, cuts, false, 2);
    hang(w, cuts, 0.05f * s, 0.004f * s, part, true);
}
/// A roll at the back of the neck, from ear to ear, its tip at a height.
static void nape(Body *w, float z, float r, float drop) {
    float y = w->neck.c[1] + 0.02f * w->s;
    RollCuts cuts = {0};
    for (int i = 0; i <= 16; i++) {
        float t = (float)i / 16.f, g = 96.f + 168.f * t, k = along(LINE(0.35f, 0.9f, 1.f, 0.9f, 0.35f), t);
        V3 dir = roll_way(g), up = out(w, v3(0.f, y, z + drop), dir), low = out(w, v3(0.f, y, z), dir);
        float sink = r * 0.9f * (1.f - leastf(leastf(t, 1.f - t) / 0.2f, 1.f));
        PUSH(w->m, cuts, ((RollCut){sub(up, mul(dir, r * 0.5f + sink)), sub(low, mul(dir, r * k * 0.35f + sink)), r * 0.35f, r * k}));
    }
    roll_smooth(w->m, cuts, false, 4);
    hang(w, cuts, 0.04f * w->s, 0.004f * w->s, PART_HEAD, false);
}
/// A roll under the chin, from under one ear to the other, lying on the one before it.
static void bib(Body *w, Bib l) {
    uint32_t seed = ++w->seed;
    float c = w->face->cm, y = w->face->chin.c[1] + 5.6f * c;
    float front = y - out(w, v3(0.f, y, w->face->chin.c[2]), v3(0.f, -1.f, 0.f)).c[1];
    RollCuts cuts = {0};
    for (int i = 0; i <= 18; i++) {
        float x = (float)i / 9.f - 1.f;
        V3 dir = roll_way(x * l.wide);
        float k = along(LINE(0.40f, 0.80f, 0.98f, 1.f, 0.98f, 0.80f, 0.40f), (x + 1.f) / 2.f) * (1.f + 0.1f * roll_lumps(v3(fabsf(x) * 3.f, 1.f, 0.5f), seed));
        float from = l.from + l.rise * x * x, tip = l.tip + l.rise * x * x, r = l.r * k;
        V3 up = out(w, v3(0.f, y, from), dir), low = out(w, v3(0.f, y, tip), dir);
        // It hangs from the jaw: no farther in than what is above it, unless the chest under it is farther out.
        float far_up = dot(sub(up, v3(0.f, y, up.c[2])), dir), far_low = dot(sub(low, v3(0.f, y, low.c[2])), dir);
        float reach = mostf(mostf(far_low, front * (1.f - 0.12f * x * x) + l.out), far_up - r), sink = r * 1.1f * (1.f - leastf((1.f - fabsf(x)) / 0.25f, 1.f));
        // Out from under what is over it, or the two are one smooth slope with no crease.
        float deep = leastf(far_up - r * 1.35f, reach - r * 1.1f);
        PUSH(w->m, cuts, ((RollCut){add(v3(0.f, y, from), mul(dir, deep - sink)), add(v3(0.f, y, tip), mul(dir, reach - r * 0.35f - sink)), r * 0.45f, r}));
    }
    roll_smooth(w->m, cuts, false, 3);
    hang(w, cuts, 0.45f * c, 0.30f * c, PART_HEAD, false);
}
/// One hanging lobe anywhere: as wide as it is told, hanging toward the floor.
static void lobe(Body *w, V3 from, V3 dir, float wide_, float drop, float much, float sag, bool both) {
    V3 side = cross(dir, v3(0.f, 0.f, 1.f)), at = out(w, from, dir);
    side = len(side) < 0.1f ? v3(1.f, 0.f, 0.f) : unit(side);
    float r = wide_ * 0.28f * (0.5f + 0.5f * much);
    RollCuts cuts = {0};
    for (int i = 0; i <= 10; i++) {
        float t = (float)i / 10.f, k = along(LINE(0.4f, 0.9f, 1.f, 0.9f, 0.4f), t);
        V3 p = add(at, mul(side, (t - 0.5f) * mostf(wide_ - 2.f * r * 0.4f, 0.f)));
        // Back onto the skin beside it.
        p = out(w, sub(p, mul(dir, len(sub(at, from)))), dir);
        PUSH(w->m, cuts, ((RollCut){sub(p, mul(dir, r * 0.5f)), add(p, add(v3(0.f, 0.f, -drop * k), mul(dir, r * k * (0.1f + 0.4f * sag)))), r * 0.45f, r * k}));
    }
    hang(w, cuts, r * 1.6f, r * 0.12f, PART_TRUNK, both);
}
static uint32_t folds_of(const HumanFat *f, uint32_t most_) { uint32_t n = f->has_folds ? f->folds : 2; return n < 1 ? 1 : n > most_ ? most_ : n; }

#define V(x, y, z) mul3((x), (y), (z), s)
static V3 mul3(float x, float y, float z, float s) { return v3(x * s, y * s, z * s); }
static V3 at_d(const Body *w, float x, float dy, float d) { size_t i = place((double)(d * 100.f)); return v3(x * w->s, w->mids[i < 70 ? i : 70] + dy * w->s, w->neck.c[2] - d * w->s); }
#define AT_D(x, dy, d) at_d(w, x, dy, d)
#define NO_TURN d3(0., 0., 0.)
static void lay_trunk(Body *w, const HumanFat *f, float g, float sag, float fold) {
    float s = w->s;
    if (is(f->at, "belly")) {
        egg(w, AT_D(0.f, -0.055f - 0.050f * g, 0.40f + 0.03f * sag), V(0.150f + 0.065f * g, 0.080f + 0.090f * g, 0.150f + 0.045f * g), NO_TURN, 0.10f, PART_FLESH, false);
        egg(w, AT_D(0.07f, -0.035f - 0.055f * g, 0.44f + 0.03f * sag), V(0.090f + 0.055f * g, 0.070f + 0.085f * g, 0.110f + 0.040f * g), NO_TURN, 0.08f, PART_FLESH, true);
        if (fold <= 0.f) return;
        // The apron: from one hip to the other, over the lap, a shelf under it.
        float low = 0.06f + 0.075f * (0.6f + 0.8f * sag) * fold;
        roll(w, (Lay){{-122.f, 122.f}, LINE(0.40f, 0.445f, 0.475f, 0.49f, 0.475f, 0.445f, 0.40f), LINE(low * 0.55f, low * 0.85f, low, low * 1.05f, low, low * 0.85f, low * 0.55f),
            LINE(0.028f, 0.050f + 0.022f * g, 0.056f + 0.030f * g, 0.056f + 0.032f * g, 0.056f + 0.030f * g, 0.050f + 0.022f * g, 0.028f), 0.42f + 0.12f * sag, false}, 0.12f, 0.005f, PART_FLESH);
        // Those above it, each hanging over the one below.
        V3 navel = trunk(w, 0.425f, 0.f);
        put(w, as_form(egg_of(navel, V(0.030f, 0.05f, 0.016f), NO_TURN)), flesh_does(FLESH_RAISE, -0.026f * s), PART_FLESH, false);
        uint32_t n = folds_of(f, 5) - 1;
        for (uint32_t i = 0; i < n; i++) {
            float k = ((float)i + 0.6f) / (float)n, d = 0.395f - 0.115f * k, r = (0.030f + 0.020f * g) * (1.f - 0.25f * k), drop = (0.045f + 0.030f * sag) * fold;
            roll(w, (Lay){{-108.f, 108.f}, LINE(d - 0.055f, d - 0.02f, d + 0.008f, d + 0.022f, d + 0.008f, d - 0.02f, d - 0.055f), LINE(drop * 0.6f, drop, drop * 1.1f, drop, drop * 1.1f, drop, drop * 0.6f),
                LINE(r * 0.5f, r * 0.95f, r * 1.05f, r, r * 1.05f, r * 0.95f, r * 0.5f), 0.32f + 0.1f * sag, false}, 0.09f, 0.005f, PART_FLESH);
        }
    } else if (is(f->at, "waist")) {
        egg(w, AT_D(0.105f, 0.005f, 0.40f), V(0.070f + 0.050f * g, 0.080f + 0.045f * g, 0.120f + 0.03f * g), NO_TURN, 0.09f, PART_FLESH, true);
        if (fold <= 0.f) return;
        uint32_t n = folds_of(f, 4);
        for (uint32_t i = 0; i < n; i++) {
            float k = (float)i / (float)n, d = 0.43f - 0.17f * k, r = (0.030f + 0.020f * g) * (1.f - 0.25f * k), drop = (0.045f + 0.035f * sag) * fold;
            roll(w, (Lay){{70.f, 180.f}, LINE(d - 0.030f, d - 0.005f, d - 0.005f, d - 0.030f, d - 0.062f), LINE(drop * 0.5f, drop, drop * 1.1f, drop * 0.9f, drop * 0.5f),
                LINE(r * 0.45f, r, r * 1.1f, r * 0.85f, r * 0.55f), 0.34f + 0.1f * sag, true}, 0.08f, 0.005f, PART_FLESH);
        }
    } else if (is(f->at, "back")) {
        egg(w, AT_D(0.075f, 0.045f, 0.20f), V(0.095f + 0.03f * g, 0.050f + 0.040f * g, 0.150f), NO_TURN, 0.08f, PART_TRUNK, true);
        if (fold <= 0.f) return;
        uint32_t n = folds_of(f, 4);
        for (uint32_t i = 0; i < n; i++) {
            float k = (float)i / (float)n, d = 0.225f - 0.10f * k, r = (0.028f + 0.016f * g) * (1.f - 0.2f * k), drop = (0.040f + 0.030f * sag) * fold;
            roll(w, (Lay){{84.f, 180.f}, LINE(d + 0.03f, d + 0.01f, d - 0.02f, d - 0.045f), LINE(drop * 0.8f, drop, drop * 0.9f, drop * 0.5f), LINE(r * 0.6f, r, r * 0.9f, r * 0.5f), 0.30f + 0.1f * sag, true}, 0.08f, 0.005f, PART_TRUNK);
        }
    } else if (is(f->at, "chest")) {
        egg(w, AT_D(0.075f, -0.075f, 0.155f), V(0.080f + 0.025f * g, 0.045f + 0.035f * g, 0.080f + 0.015f * g), NO_TURN, 0.07f, PART_TRUNK, true);
        if (fold <= 0.f) return;
        float drop = (0.050f + 0.075f * sag) * fold, r = 0.032f + 0.026f * g;
        roll(w, (Lay){{7.f, 98.f}, LINE(0.185f, 0.165f, 0.150f, 0.140f, 0.130f), LINE(drop * 0.55f, drop, drop * 1.15f, drop * 0.95f, drop * 0.5f), LINE(r * 0.62f, r, r * 1.12f, r * 0.9f, r * 0.5f), 0.36f + 0.14f * sag, true}, 0.10f, 0.004f, PART_TRUNK);
    } else if (is(f->at, "seat")) {
        V3 t = body_bone(w->b, "thigh_l"), p = body_bone(w->b, "pelvis");
        egg(w, v3(t.c[0] * 0.95f, p.c[1] + (0.055f + 0.02f * g) * s, t.c[2] - (0.03f + 0.02f * sag) * s), V(0.095f + 0.035f * g, 0.080f + 0.045f * g, 0.100f + 0.02f * g), d3(14., 0., 0.), 0.06f, PART_FLESH, true);
        if (fold > 0.f) roll(w, (Lay){{98.f, 170.f}, LINE(0.52f, 0.53f, 0.54f, 0.54f), LINE(0.05f, 0.085f, 0.095f, 0.08f), LINE(0.02f, 0.045f + 0.012f * g, 0.050f + 0.014f * g, 0.03f), 0.3f + 0.1f * sag, true}, 0.10f, 0.005f, PART_FLESH);
    } else if (is(f->at, "hips")) {
        V3 t = body_bone(w->b, "thigh_l");
        float hip = (float)w->h->hips;
        egg(w, v3(t.c[0] + (0.03f + 0.03f * g) * s * hip, t.c[1] + 0.005f * s, t.c[2] + 0.0f * s), V(0.075f + 0.045f * g, 0.090f + 0.035f * g, 0.130f), d3(0., -6., 0.), 0.09f, PART_TRUNK, true);
    }
}
static bool lay_limbs(Body *w, const HumanFat *f, float g, float sag, float fold) {
    float s = w->s;
    if (is(f->at, "thighs")) {
        V3 a = body_bone(w->b, "thigh_l"), b = body_bone(w->b, "calf_l");
        // Outward of the bone: the two may not grow into each other.
        V3 shift = V(0.018f * g + 0.008f, 0.004f, 0.f);
        bar(w, add(lerp(a, b, 0.06f), shift), add(lerp(a, b, 0.70f), mul(shift, 0.7f)), (0.092f + 0.038f * g) * s, (0.064f + 0.030f * g) * s, 0.06f, PART_LEG);
        egg(w, add(lerp(a, b, 0.30f), V(0.002f, 0.012f, 0.f)), V(0.085f + 0.020f * g, 0.092f + 0.034f * g, 0.150f), NO_TURN, 0.07f, PART_LEG, true);
        if (fold > 0.f) {
            // Over the knee's inside, and slantwise over its front.
            cuff(w, a, b, (Cuff){0.70f, 0.060f + 0.030f * sag, 0.030f + 0.014f * g, 0.24f + 0.1f * sag, v3(-0.8f, 0.35f, 0.f), 105.f, 0.045f}, PART_LEG);
            cuff(w, a, b, (Cuff){0.80f, 0.045f + 0.020f * sag, 0.022f + 0.010f * g, 0.20f + 0.1f * sag, v3(0.7f, -0.6f, 0.f), 85.f, 0.030f}, PART_LEG);
            if ((f->has_folds ? f->folds : 2) > 1) cuff(w, a, b, (Cuff){0.30f, 0.060f, 0.030f + 0.012f * g, 0.20f + 0.1f * sag, v3(-0.9f, 0.2f, 0.f), 80.f, 0.03f}, PART_LEG);
        }
    } else if (is(f->at, "knees")) {
        V3 k = body_bone(w->b, "calf_l");
        egg(w, add(k, V(-0.016f, -0.006f, 0.012f)), V(0.046f + 0.018f * g, 0.050f + 0.016f * g, 0.070f), NO_TURN, 0.06f, PART_LEG, true);
        egg(w, add(k, V(0.006f, -0.026f, -0.036f)), V(0.042f + 0.008f * g, 0.030f + 0.012f * g, 0.036f), NO_TURN, 0.035f, PART_LEG, true);
    } else if (is(f->at, "ankles")) {
        V3 a = body_bone(w->b, "calf_l"), b = body_bone(w->b, "foot_l");
        bar(w, add(lerp(a, b, 0.14f), V(0.002f, 0.006f, 0.f)), add(lerp(a, b, 0.42f), V(0.002f, 0.012f, 0.f)), (0.050f + 0.018f * g) * s, (0.052f + 0.022f * g) * s, 0.05f, PART_LEG);
        bar(w, add(lerp(a, b, 0.42f), V(0.f, 0.010f, 0.f)), lerp(a, b, 0.84f), (0.050f + 0.020f * g) * s, (0.032f + 0.014f * g) * s, 0.05f, PART_LEG);
        if (fold > 0.f) {
            cuff(w, a, b, (Cuff){0.80f, 0.045f + 0.02f * sag, 0.019f + 0.010f * g, 0.16f + 0.1f * sag, v3(0.35f, 0.8f, 0.f), 110.f, 0.030f}, PART_LEG);
            cuff(w, a, b, (Cuff){0.86f, 0.035f + 0.02f * sag, 0.016f + 0.008f * g, 0.22f + 0.1f * sag, v3(-0.5f, -0.8f, 0.f), 75.f, 0.015f}, PART_LEG);
        }
    } else if (is(f->at, "arms")) {
        V3 a = body_bone(w->b, "upperarm_l"), b = body_bone(w->b, "lowerarm_l"), d = unit(sub(b, a));
        // Under the arm: toward the floor, square to it, and a little back.
        V3 floor_ = v3(0.f, 0.25f, -1.f), down = unit(add(floor_, mul(d, -dot(floor_, d))));
        bar(w, add(lerp(a, b, 0.10f), mul(down, 0.004f * s)), add(lerp(a, b, 0.78f), mul(down, 0.008f * s)), (0.054f + 0.026f * g) * s, (0.044f + 0.022f * g) * s, 0.06f, PART_ARM);
        if (fold > 0.f) {
            RollCuts cuts = {0};
            for (int i = 0; i <= 12; i++) {
                float t = (float)i / 12.f, k = along(LINE(0.25f, 0.80f, 1.f, 1.05f, 0.65f), t), r = (0.026f + 0.016f * g) * k * s;
                V3 p = lerp(a, b, 0.10f + 0.82f * t);
                PUSH(w->m, cuts, ((RollCut){p, add(out(w, p, down), mul(down, (0.014f + 0.036f * sag * fold) * k * s - r)), 0.035f * s, r}));
            }
            roll_smooth(w->m, cuts, false, 2);
            hang(w, cuts, 0.05f * s, 0.03f * s, PART_ARM, true);
            cuff(w, a, b, (Cuff){0.80f, 0.045f + 0.02f * sag, 0.020f + 0.012f * g, 0.22f + 0.1f * sag, down, 110.f, 0.035f}, PART_ARM);
        }
    } else if (is(f->at, "forearms")) {
        V3 a = body_bone(w->b, "lowerarm_l"), b = body_bone(w->b, "hand_l");
        bar(w, lerp(a, b, 0.02f), lerp(a, b, 0.55f), (0.044f + 0.018f * g) * s, (0.036f + 0.016f * g) * s, 0.04f, PART_ARM);
        bar(w, lerp(a, b, 0.40f), lerp(a, b, 0.80f), (0.036f + 0.014f * g) * s, (0.027f + 0.012f * g) * s, 0.04f, PART_ARM);
        if (fold > 0.f) cuff(w, a, b, (Cuff){0.82f, 0.032f + 0.012f * sag, 0.013f + 0.008f * g, 0.2f + 0.1f * sag, v3(0.6f, 0.5f, -0.6f), 115.f, 0.018f}, PART_ARM);
    } else if (is(f->at, "shoulders")) {
        egg(w, add(lerp(w->neck, body_bone(w->b, "upperarm_l"), 0.62f), V(0.f, 0.022f, 0.018f)), V(0.080f + 0.02f * g, 0.060f + 0.02f * g, 0.034f + 0.024f * g), d3(0., 16., 0.), 0.06f, PART_TRUNK, true);
    } else if (is(f->at, "hump")) {
        egg(w, add(w->neck, V(0.f, 0.055f + 0.012f * g, -0.035f)), V(0.095f + 0.03f * g, 0.050f + 0.030f * g, 0.080f + 0.025f * g), d3(-20., 0., 0.), 0.07f, PART_TRUNK, false);
    } else return false;
    return true;
}
/// `false`: it is no place of the head's.
static bool lay_head(Body *w, const HumanFat *f, float g, float sag, float fold) {
    float s = w->s, c = w->face->cm;
    bool caged = cast_caged(w->h);
    // A head from the cage has its cheeks full by itself, and the rest in its net.
    if (caged && (is(f->at, "cheeks") || is(f->at, "chins") || is(f->at, "jowls") || is(f->at, "brow"))) return true;
    if (is(f->at, "neck")) {
        V3 up = sub(body_bone(w->b, "head"), w->neck);
        // A brute's jaw lies on its neck already: there it is laid behind, or its throat would stand out past the jaw as a collar.
        float back = w->brute ? 0.040f : 0.f;
        if (w->brute) g = 0.45f * g;
        bar(w, add(w->neck, V(0.022f, 0.018f + back, -0.01f)), add(w->neck, add(mul(up, 0.75f), V(0.024f, 0.020f + back, 0.f))), (0.056f + 0.022f * g) * s, (0.048f + 0.018f * g) * s, 0.05f, caged ? PART_TRUNK : PART_HEAD);
        if (fold <= 0.f || caged) return true;
        // Rolls at the nape, up under the skull.
        uint32_t n = folds_of(f, 4);
        for (uint32_t i = 0; i < n; i++) nape(w, w->face->at.c[2] - (7.5f + 9.5f * (float)(n - 1 - i) / (float)n + 2.5f * sag) * c, (1.9f + 1.2f * g) * c, (2.2f + 1.2f * sag) * c);
    } else if (is(f->at, "chins")) {
        uint32_t n = folds_of(f, 4);
        V3 chin = w->face->chin;
        // What fills the throat, back from the chin itself: that stays to be seen.
        egg(w, add(chin, v3(0.f, 5.0f * c, -2.6f * c)), v3((4.2f + 1.6f * g) * c, (3.4f + 0.6f * g) * c, (2.2f + 1.8f * g) * c), NO_TURN, 0.03f, PART_HEAD, false);
        egg(w, add(chin, v3(0.f, 0.55f * c, 0.25f * c)), v3((2.1f + 0.3f * g) * c, 1.75f * c, 1.45f * c), NO_TURN, 0.009f, PART_HEAD, false);
        if (fold <= 0.f) return true;
        // The lowest first, the widest: a bib from ear to ear.
        float step = (2.2f + (1.3f + 1.3f * sag) * g) * c;
        for (uint32_t i = n; i-- > 0;) {
            float k = (float)(i + 1);
            bib(w, (Bib){chin.c[2] - 0.9f * c - step * (k - 1.f) * 0.95f, chin.c[2] - 1.0f * c - step * k, (1.30f + 0.45f * g + 0.30f * k) * c, (-2.9f + 1.7f * k * (0.5f + 0.5f * g)) * c, 74.f + 13.f * k, (4.2f + 1.3f * k) * c});
        }
    } else if (is(f->at, "jowls")) {
        float low = 1.5f * sag * fold + 0.7f * g, r = (1.05f + 0.60f * g) * c;
        egg(w, on(w, 5.0f + 0.45f * g, -4.2f, -5.8f), v3((1.4f + 0.7f * g) * c, (2.6f + 0.5f * g) * c, (2.8f + 0.4f * g) * c), NO_TURN, 0.022f, PART_HEAD, true);
        // From beside the chin back under the ear: its tip hangs over the jaw's edge.
        RollCut all[5] = {
            {on(w, 3.3f, -7.6f, -6.2f), on(w, 3.35f + 0.2f * g, -7.7f, -8.6f - 0.7f * low), 0.9f * c, r * 0.62f},
            {on(w, 4.1f, -6.6f, -6.2f), on(w, 4.2f + 0.5f * g, -6.6f, -9.0f - low), 0.9f * c, r * 0.92f},
            {on(w, 5.0f, -4.8f, -5.8f), on(w, 5.1f + 0.7f * g, -4.6f, -8.8f - low), 0.9f * c, r * 1.1f},
            {on(w, 5.7f, -2.8f, -5.2f), on(w, 5.9f + 0.9f * g, -2.4f, -8.2f - low), 0.9f * c, r * 1.15f},
            {on(w, 5.9f, -0.8f, -4.6f), on(w, 6.1f + 0.9f * g, -0.2f, -7.2f - low), 0.9f * c, r * 0.8f},
        };
        RollCuts cuts = {0};
        for (int i = 0; i < 5; i++) PUSH(w->m, cuts, all[i]);
        roll_smooth(w->m, cuts, false, 1);
        hang(w, cuts, 2.4f * c, 0.28f * c, PART_HEAD, true);
    } else if (is(f->at, "cheeks")) {
        egg(w, on(w, 4.3f + 0.35f * g, -6.4f - 0.25f * g, -4.6f), v3((1.9f + 0.6f * g) * c, (1.9f + 0.5f * g) * c, (2.2f + 0.5f * g) * c), NO_TURN, 0.016f, PART_HEAD, true);
    } else if (is(f->at, "brow")) {
        RollCuts cuts = {0};
        for (int i = 0; i <= 8; i++) {
            float t = (float)i / 8.f, x = -5.6f + 11.2f * t, y = -9.4f + 0.085f * x * x, k = along(LINE(0.4f, 1.f, 0.9f, 1.f, 0.4f), t);
            PUSH(w->m, cuts, ((RollCut){on(w, x, y + 0.5f, 3.4f), on(w, x, y + 0.25f - 0.35f * g * k, 2.35f - 0.35f * sag * k), 0.4f * c, (0.45f + 0.42f * g) * k * c}));
        }
        hang(w, cuts, 1.6f * c, 0.25f * c, PART_HEAD, false);
    } else return false;
    return true;
}
static void lay(Body *w, const HumanFat *f) {
    static const char *const TRUNK[6] = {"belly", "waist", "back", "chest", "seat", "hips"};
    float g = (float)f->much, sag = (float)f->sag;
    // A little fat swells; only more of it folds.
    float fold = withinf((g - 0.15f) / 0.5f, 0.f, 1.f);
    for (int i = 0; i < 6; i++) if (is(f->at, TRUNK[i])) { lay_trunk(w, f, g, sag, fold); return; }
    if (lay_limbs(w, f, g, sag, fold) || lay_head(w, f, g, sag, fold) || !f->has_lobe) return;
    const HumanLobe *l = &f->lobe;
    V3 from, way;
    for (int k = 0; k < 3; k++) { from.c[k] = (float)l->from.c[k]; way.c[k] = (float)l->way.c[k]; }
    lobe(w, from, unit(way), (float)l->wide, (float)l->drop, g, sag, l->both);
}

/// What goes with its weight first, each place once: said again, the later one is meant.
HumanFats fat_said(Mem *m, const HumanRecipe *h) {
    static const char *const OF_MUSCLE[11] = {"arms", "forearms", "shoulders", "back", "thighs", "knees", "ankles", "hips", "seat", "hump", "chest"};
    HumanFats all = {0}, said = {0}, out = {0};
    double over = most(h->weight - 1., 0.);
    if (over > 1e-6) PUSH(m, all, ((HumanFat){.at = "all", .much = over, .sag = 0.35 + 0.3 * (double)human_old(h)}));
    for (size_t i = 0; i < h->fat.n; i++) PUSH(m, all, AT(h->fat, i));
    for (size_t i = 0; i < all.n; i++) {
        HumanFat f = AT(all, i);
        bool every = is(f.at, "all");
        double much = f.much;
        for (int k = 0; k < (every ? 16 : 1); k++) {
            if (every) { f.at = ALL[k].at; f.much = much * ALL[k].k; }
            if (!f.has_lobe) { size_t n = 0; for (size_t j = 0; j < said.n; j++) if (!is(AT(said, j).at, f.at)) AT(said, n++) = AT(said, j); said.n = n; }
            PUSH(m, said, f);
        }
    }
    // A brute's limbs and back are of muscle, however heavy it is: there only what the recipe says is laid.
    if (brute_of(h->kind)) {
        size_t n = 0;
        for (size_t j = 0; j < said.n; j++) {
            bool keep = true;
            for (int k = 0; k < 11; k++) keep &= !is(OF_MUSCLE[k], AT(said, j).at);
            for (size_t i = 0; i < h->fat.n; i++) keep |= is(AT(h->fat, i).at, AT(said, j).at) || is(AT(h->fat, i).at, "all");
            if (keep) AT(said, n++) = AT(said, j);
        }
        said.n = n;
    }
    for (size_t k = 0; k <= 16; k++) for (size_t j = 0; j < said.n; j++) if (place_of(AT(said, j).at) == k) PUSH(m, out, AT(said, j));
    return out;
}
static ChinFat of_place(HumanFats all, const char *at) {
    for (size_t i = 0; i < all.n; i++) { const HumanFat *f = &AT(all, i); if (is(f->at, at)) return (ChinFat){true, (float)f->much, (float)f->sag, f->has_folds ? f->folds : 2}; }
    return (ChinFat){0};
}
ChinHeavy cast_heavy(const HumanRecipe *h) {
    Mem own;
    mem_open(&own);
    HumanFats all = fat_said(&own, h);
    ChinHeavy out = {of_place(all, "chins"), of_place(all, "neck"), of_place(all, "jowls"), of_place(all, "brow"), brute_of(h->kind) != NULL};
    mem_close(&own);
    return out;
}
/// Fat is not even under the skin.
typedef struct { float high, top, hand, s; } Waves;
static float waves(const void *of, V3 p) {
    const Waves *w = of;
    float s = w->s, k = withinf((p.c[2] / s - 0.16f) / 0.2f, 0.f, 1.f) * withinf((w->top - p.c[2]) / (0.06f * s), 0.f, 1.f) * withinf((w->hand - fabsf(p.c[0])) / (0.05f * s), 0.f, 1.f);
    if (k <= 0.f) return 0.f;
    V3 q = v3(fabsf(p.c[0]) / s, p.c[1] / s, p.c[2] / s);
    return w->high * k * (roll_lumps(mul(q, 19.f), 1) + 0.45f * roll_lumps(mul(q, 46.f), 2));
}
/// The pieces of a body with its flesh laid on.
Fleshes fat_lay(Mem *m, const HumanRecipe *h, SkelBones b, const RHumanFace *face, Fleshes pieces, unsigned threads) {
    HumanFats said = fat_said(m, h);
    if (!said.n) return pieces;
    float s = body_scale(b);
    V3 neck = body_bone(b, "neck_01");
    Body w = {.m = m, .threads = threads, .b = b, .face = face, .h = h, .brute = brute_of(h->kind), .s = s, .neck = neck, .y = body_bone(b, "spine_03").c[1], .fork = (neck.c[2] - body_bone(b, "thigh_l").c[2]) / s + 0.005f};
    if (w.brute) w.bent = spine_new(b);
    mem_open(&w.room);
    for (size_t i = 0; i < pieces.n; i++) PUSH(m, w.pieces, AT(pieces, i));
    for (int i = 0; i <= 70; i++) w.mids[i] = mid_at(&w, neck.c[2] - (float)i * 0.01f * s);
    double much = 0.;
    for (size_t i = 0; i < said.n; i++) { lay(&w, &AT(said, i)); much = most(much, AT(said, i).much); }
    size_t cap = 0;
    Waves *v = mem_grow(m, NULL, &cap, 1, sizeof *v);
    *v = (Waves){0.0030f * (float)least(much, 1.2) * s, neck.c[2], body_bone(b, "hand_l").c[0] * 0.92f, s};
    put(&w, as_form(egg_of(v3(0.f, w.y, v->top * 0.5f), v3(0.55f * s, 0.6f * s, v->top * 0.52f), NO_TURN)), (FleshWhat){FLESH_PRESS, 0.f, waves, v, false}, PART_TRUNK, false);
    mem_close(&w.room);
    return w.pieces;
}
