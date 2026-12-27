#include "roam/aloft.h"

// In water: treading it, the crawl, the breast stroke, the same under water, and a dive into it. What moves a swimmer is told as it is swum: an arm
// that catches, pulls with a high elbow and goes back over the water; the body that rolls with it from side to side; the legs that beat from the hip,
// or are drawn up and thrown round together. Between strokes it glides, and the stroke that follows sends it on.
static bool is(Text a, const char *b) { size_t n = strlen(b); return a.n == n && !memcmp(a.p, b, n); }
static float wave(float x) { return sinf(x * TAUf); }
static float wrap(float u) { return remf(u, 1.f); }
/// How far the surface is over the root of a body that swims: at its chin when it stands upright in it.
static float surface(const Doll *d) { return d->mid.c[2] + 0.585f * d->size; }
typedef struct { float u, v[5]; } At5;
/// Rows of keys of a stroke, `off` of it later.
#define STROKES(list, wide, off, ...) do { static const At5 row_[] = {__VA_ARGS__}; for (size_t i_ = 0; i_ < sizeof row_ / sizeof *row_; i_++) airborne_put(m, &(list), WHEN(row_[i_].u + (off)), row_[i_].v, wide, EASE_SMOOTH); } while (0)
/// The way an elbow goes, told for the left.
#define ELBOWS(k, off, ...) do { static const At5 row_[] = {__VA_ARGS__}; for (size_t i_ = 0; i_ < sizeof row_ / sizeof *row_; i_++) { const At5 *e_ = &row_[i_]; KEY(p->elbow[k], WHEN(e_->u + (off)), e_->v[0] * SIDE_OF(k), e_->v[1], e_->v[2], 1.f); } } while (0)
#define WHEN(u) ((double)wrap(u) * end)
#define HIPS(u, x, y, z) KEY(p->hips, WHEN(u), (x) * size, d->mid.c[1] + (y) * size - speed * (float)((double)wrap(u) * end), top + (z) * size)
#define SPLASH(u, k) do { if (d->has_arm[k]) made_event(m, &o->events, "splash", WHEN(u), d, d->arms[k][2]); } while (0)

/// Hands that scull, out and in, and legs that whip round from the knee, one after the other.
static void treads(const Perch *s, Made *o, double end, float speed, float top) {
    Mem *m = s->m;
    const Doll *d = s->d;
    const float size = d->size;
    Feat *p = &o->part;
    for (int i = 0; i < 12; i++) {
        const float u = (float)i / 12.f;
        HIPS(u, 0.010f * wave(u + 0.1f), 0.012f * wave(u), -0.575f + 0.014f * wave(2.f * u + 0.15f));
        KEY(p->pelvis, WHEN(u), 9.f + 1.5f * wave(2.f * u), 3.f * wave(u + 0.05f), 2.5f * wave(u + 0.3f));
        KEY(p->chest, WHEN(u), 5.f + 1.5f * wave(2.f * u + 0.2f), -4.f * wave(u), -2.f * wave(u + 0.25f));
        KEY(p->head, WHEN(u), -3.f + 1.5f * wave(2.f * u + 0.4f), 5.f * wave(u + 0.55f), 1.5f * wave(u));
        for (int k = 0; k < 2; k++) {
            const float u_ = u + 0.06f * (float)k, x = wave(u_), v = u + 0.5f * (float)k;
            KEY(p->arm[k], WHEN(u), 58.f + 6.f * wave(u_ + 0.25f), 42.f + 23.f * x, 0.80f + 0.05f * x, 26.f);
            // The palm leans the way it goes.
            KEY(p->wrist[k], WHEN(u), -6.f, 0.f, -58.f + 30.f * wave(u_ + 0.25f));
            KEY(p->leg[k], WHEN(u), 52.f + 13.f * wave(v), 24.f + 13.f * wave(v + 0.3f), 10.f + 22.f * wave(v + 0.55f), 78.f + 34.f * wave(v + 0.62f), 14.f + 26.f * wave(v + 0.85f));
        }
    }
}
static void crawls(const Perch *s, Made *o, double end, float speed, float top) {
    Mem *m = s->m;
    const Doll *d = s->d;
    const float size = d->size;
    Feat *p = &o->part;
    for (int k = 0; k < 2; k++) {
        const float off = 0.5f * (float)k;
        // It enters, reaches, catches, pulls under the body with the elbow high, pushes past the hip, and comes round over the water with the elbow
        // above the hand.
        STROKES(p->arm[k], 4, off, {0.00f, {170.f, 5.f, 0.95f, 0.f}}, {0.12f, {172.f, 3.f, 0.99f, 0.f}}, {0.27f, {158.f, 5.f, 0.95f, 0.f}}, {0.38f, {124.f, 9.f, 0.76f, 0.f}}, {0.47f, {84.f, 4.f, 0.70f, 0.f}},
            {0.56f, {40.f, 5.f, 0.80f, 0.f}}, {0.64f, {8.f, 9.f, 0.94f, 0.f}}, {0.71f, {-12.f, 40.f, 0.80f, 0.f}}, {0.79f, {34.f, 70.f, 0.62f, 0.f}}, {0.86f, {108.f, 64.f, 0.64f, 0.f}}, {0.93f, {154.f, 34.f, 0.80f, 0.f}});
        ELBOWS(k, off, {0.05f, {0.75f, 0.35f, 0.3f}}, {0.35f, {1.f, 0.35f, 0.35f}}, {0.52f, {0.9f, 0.6f, 0.f}}, {0.68f, {0.35f, 1.f, 0.1f}}, {0.80f, {0.05f, 1.f, 0.1f}}, {0.90f, {0.3f, 1.f, 0.1f}});
        STROKES(p->wrist[k], 3, off, {0.0f, {6.f, 0.f, -20.f}}, {0.3f, {26.f, 0.f, -30.f}}, {0.5f, {6.f, 0.f, -20.f}}, {0.62f, {-22.f, 0.f, -10.f}}, {0.8f, {16.f, 0.f, 10.f}});
        STROKES(p->shoulder[k], 2, off, {0.12f, {20.f, 10.f}}, {0.45f, {4.f, 2.f}}, {0.66f, {-4.f, -4.f}}, {0.86f, {14.f, -4.f}});
        SPLASH(off, k);
    }
    // The side whose arm reaches is down; the shoulders lead, the hips come after.
    for (int i = 0; i < 8; i++) {
        const float u = (float)i / 8.f, roll = wave(u + 0.06f);
        KEY(p->pelvis, WHEN(u), 84.5f, -3.f * wave(u + 0.1f), 27.f * wave(u + 0.02f));
        KEY(p->chest, WHEN(u), -3.f, -14.f * roll, 3.f * wave(u + 0.25f));
        HIPS(u, 0.012f * wave(u + 0.5f), 0.018f * wave(2.f * u + 0.4f), -0.115f + 0.010f * wave(2.f * u + 0.1f));
    }
    // Down it looks and a little on, and turns with the right shoulder for a breath as that arm goes over.
    STROKES(p->head, 3, 0.f, {0.0f, {66.f, 0.f, 4.f}}, {0.09f, {66.f, 0.f, 24.f}}, {0.19f, {70.f, -4.f, 74.f}}, {0.30f, {70.f, -4.f, 76.f}}, {0.42f, {66.f, 0.f, 20.f}}, {0.55f, {64.f, 0.f, -8.f}}, {0.8f, {64.f, 0.f, -8.f}});
    // Six beats of the legs to a stroke of both arms.
    for (int i = 0; i < 24; i++) {
        const float u = (float)i / 24.f;
        for (int k = 0; k < 2; k++) { const float b = 3.f * u + 0.5f * (float)k; KEY(p->leg[k], WHEN(u), 4.f + 11.f * wave(b), 3.f, -8.f, 14.f - 12.f * wave(b + 0.17f), 44.f + 10.f * wave(b + 0.1f)); }
    }
}
static void breasts(const Perch *s, Made *o, double end, float speed, float top, bool under) {
    Mem *m = s->m;
    const Doll *d = s->d;
    const float size = d->size, deep = under ? -1.05f : -0.13f;
    Feat *p = &o->part;
    for (int k = 0; k < 2; k++) {
        // Under water the arms go on past the hips and it glides on that too; then the hands come up close to the body.
        if (under) {
            STROKES(p->arm[k], 4, 0.f, {0.00f, {172.f, 3.f, 0.98f, 0.f}}, {0.10f, {170.f, 7.f, 0.98f, 0.f}}, {0.19f, {150.f, 40.f, 0.95f, 0.f}}, {0.28f, {104.f, 44.f, 0.78f, 0.f}}, {0.36f, {48.f, 26.f, 0.72f, 0.f}},
                {0.43f, {8.f, 7.f, 0.96f, 0.f}}, {0.60f, {4.f, 5.f, 0.97f, 0.f}}, {0.69f, {30.f, 9.f, 0.62f, 0.f}}, {0.77f, {100.f, 7.f, 0.42f, 0.f}}, {0.86f, {160.f, 4.f, 0.80f, 0.f}});
            ELBOWS(k, 0.f, {0.05f, {1.f, 0.2f, 0.f}}, {0.28f, {1.f, 0.35f, 0.3f}}, {0.45f, {0.6f, 0.8f, 0.f}}, {0.75f, {0.8f, 0.3f, -0.5f}}, {0.9f, {1.f, 0.1f, -0.2f}});
            STROKES(p->wrist[k], 3, 0.f, {0.05f, {0.f, 0.f, -30.f}}, {0.2f, {18.f, 0.f, -70.f}}, {0.34f, {10.f, 0.f, -20.f}}, {0.45f, {-10.f, 0.f, 0.f}}, {0.75f, {0.f, 0.f, 20.f}}, {0.9f, {0.f, 0.f, -20.f}});
        } else {
            STROKES(p->arm[k], 4, 0.f, {0.00f, {171.f, 4.f, 0.97f, 0.f}}, {0.14f, {170.f, 6.f, 0.98f, 0.f}}, {0.25f, {158.f, 34.f, 0.95f, 0.f}}, {0.35f, {122.f, 42.f, 0.76f, 0.f}}, {0.42f, {84.f, 20.f, 0.50f, 0.f}},
                {0.48f, {100.f, 5.f, 0.44f, 0.f}}, {0.56f, {142.f, 4.f, 0.66f, 0.f}}, {0.66f, {170.f, 3.f, 0.95f, 0.f}});
            ELBOWS(k, 0.f, {0.05f, {1.f, 0.2f, 0.f}}, {0.32f, {1.f, 0.35f, 0.35f}}, {0.46f, {0.75f, 0.1f, -0.7f}}, {0.6f, {0.9f, 0.f, -0.4f}});
            STROKES(p->wrist[k], 3, 0.f, {0.05f, {0.f, 0.f, -30.f}}, {0.22f, {22.f, 0.f, -70.f}}, {0.42f, {10.f, 0.f, 20.f}}, {0.6f, {0.f, 0.f, 0.f}});
        }
        KEY(p->shoulder[k], WHEN(0.05f), 20.f, 8.f);
        KEY(p->shoulder[k], WHEN(under ? 0.45f : 0.42f), 2.f, 6.f);
        KEY(p->shoulder[k], WHEN(0.72f), 12.f, 8.f);
        // Drawn up as the hands go forward again, the feet turned out; then round and together, and still.
        const float z = under ? 0.12f : 0.f;
        KEY(p->leg[k], WHEN(0.02f), 3.f, 2.f, 0.f, 5.f, 46.f);
        STROKES(p->leg[k], 5, z, {0.36f, {3.f, 3.f, 0.f, 10.f, 44.f}}, {0.47f, {22.f, 12.f, 6.f, 74.f, 20.f}}, {0.565f, {44.f, 25.f, -8.f, 122.f, -26.f}}, {0.64f, {36.f, 37.f, -24.f, 70.f, -24.f}}, {0.71f, {12.f, 24.f, -8.f, 20.f, 16.f}}, {0.78f, {0.f, 5.f, 0.f, 3.f, 44.f}});
    }
    if (under) {
        STROKES(p->pelvis, 3, 0.f, {0.0f, {88.f, 0.f, 0.f}}, {0.2f, {84.f, 0.f, 0.f}}, {0.4f, {93.f, 0.f, 0.f}}, {0.7f, {86.f, 0.f, 0.f}}, {0.85f, {90.f, 0.f, 0.f}});
        STROKES(p->chest, 3, 0.f, {0.05f, {-2.f, 0.f, 0.f}}, {0.24f, {-9.f, 0.f, 0.f}}, {0.42f, {3.f, 0.f, 0.f}}, {0.70f, {9.f, 0.f, 0.f}}, {0.86f, {2.f, 0.f, 0.f}});
        STROKES(p->head, 3, 0.f, {0.0f, {72.f, 0.f, 0.f}}, {0.25f, {52.f, 0.f, 0.f}}, {0.5f, {66.f, 0.f, 0.f}}, {0.75f, {60.f, 0.f, 0.f}});
    } else {
        // The hands' sweep in lifts the chest out for the breath, the arms thrown forward lay it down again.
        STROKES(p->pelvis, 3, 0.f, {0.0f, {87.f, 0.f, 0.f}}, {0.2f, {84.f, 0.f, 0.f}}, {0.36f, {73.f, 0.f, 0.f}}, {0.47f, {62.f, 0.f, 0.f}}, {0.58f, {71.f, 0.f, 0.f}}, {0.72f, {88.f, 0.f, 0.f}});
        STROKES(p->chest, 3, 0.f, {0.05f, {-2.f, 0.f, 0.f}}, {0.30f, {-12.f, 0.f, 0.f}}, {0.46f, {-20.f, 0.f, 0.f}}, {0.60f, {-4.f, 0.f, 0.f}}, {0.72f, {5.f, 0.f, 0.f}});
        STROKES(p->head, 3, 0.f, {0.05f, {74.f, 0.f, 0.f}}, {0.28f, {44.f, 0.f, 0.f}}, {0.44f, {8.f, 0.f, 0.f}}, {0.53f, {16.f, 0.f, 0.f}}, {0.68f, {70.f, 0.f, 0.f}});
        SPLASH(0.60f, 0);
    }
    // Sent on by each stroke and each kick, slowest as the legs are drawn up.
    static const float SURGE[2][7][3] = {{{0.0f, -0.06f, -0.01f}, {0.2f, -0.01f, 0.f}, {0.36f, 0.0f, 0.0f}, {0.47f, 0.02f, -0.03f}, {0.60f, 0.12f, -0.06f}, {0.74f, 0.01f, -0.035f}, {0.88f, -0.07f, -0.02f}},
        {{0.0f, -0.05f, 0.f}, {0.22f, 0.03f, 0.01f}, {0.42f, -0.06f, 0.03f}, {0.62f, -0.03f, 0.f}, {0.74f, 0.08f, -0.02f}, {0.9f, 0.03f, 0.f}}};
    for (int i = 0; i < (under ? 6 : 7); i++) { const float *v = SURGE[under][i]; HIPS(v[0], 0.f, v[1], deep + v[2]); }
}
/// From the edge of something, head first: a crouch, the arms thrown up and on, the body folded over the top of the leap, long and straight as the
/// hands open the water, and levelled out under it.
static bool dive(const Perch *s, const RRoam *r, Made *o, const char **why) {
    Mem *m = s->m;
    const Doll *d = s->d;
    const float size = d->size;
    const double w = d->slow;
    if (s->looped) { *why = "swim(\"dive\") is done once: clip(…) without loop=True"; return false; }
    const float high = (float)(r->high.is ? r->high.v : 0.5 * (double)size);
    if (high > 5.f * size) { *why = rig_words(m, "swim(\"dive\"): %.1f m over the water is a tower: up to %.1f m", (double)high, (double)(5.f * size)); return false; }
    const float stand = d->mid.c[2] * 0.985f, mid = d->mid.c[1];
    float edge = 3.40282347e+38f;
    for (int k = 0; k < 2; k++) {
        V3s at = sole_under(m, &d->soles[k], 9);
        float lo = 3.40282347e+38f;
        for (size_t i = 0; i < at.n; i++) lo = leastf(lo, at.p[i].c[1]);
        edge = leastf(edge, s->feet[0][k].at.c[1] + lo);
    }
    edge -= 0.015f * size;
    const double crouch = 0.50 * w, off = 0.80 * w;
    Feat *p = &o->part;
    *p = FEAT(0.);
    p->calm = 0.06 * w;
    // Hands first at the water: its hips are then so far over it and behind.
    const float steep = leastf(46.f + 5.f * high / size, 68.f), slope = to_radians(steep), into = -high + 1.02f * size * sinf(slope);
    const V3 from = v3(0.f, mid - 0.42f * size, stand * 0.90f);
    // How long until the hips are down there.
    const double up = most(1.9 * sqrt((double)size), 0.), air = (up + sqrt(up * up + 2. * FELL * (double)mostf(from.c[2] - into, 0.02f))) / FELL, hit = off + air;
    const float on = 2.6f * sqrtf(size) * (float)air, y = from.c[1] - on;
    KEY(p->hips, 0., 0.f, mid, stand);
    KEY(p->hips, 0.2 * w, 0.f, mid + 0.005f * size, stand * 0.99f);
    KEY(p->hips, crouch, 0.f, mid + 0.03f * size, stand - 0.27f * size);
    KEY(p->hips, 0.68 * w, 0.f, mid - 0.20f * size, stand - 0.13f * size);
    ledge_thrown(m, p, off, air, from, v3(0.f, y, 0.f), up);
    // In along its own line, slowed by the water, and level.
    const float deep = -high - leastf(0.55f * size + 0.10f * high, 1.6f * size);
    const double level = hit + 0.62 * w, end = level + 0.5 * w;
    KEY(p->hips, hit + 0.13 * w, 0.f, y - 0.50f * size, into - 0.62f * size);
    KEY(p->hips, hit + 0.32 * w, 0.f, y - 1.10f * size, deep - 0.18f * size);
    KEY(p->hips, level, 0.f, y - 1.90f * size, deep - 0.22f * size);
    KEY(p->hips, end, 0.f, y - 2.75f * size, deep - 0.10f * size);
    p->seconds = end;
    // ---- the feet stay on the edge until the legs are straight
    for (int k = 0; k < 2; k++) {
        Foothold f = foothold_new(-0.3 * w, off, s->feet[0][k].at);
        f.yaw = s->feet[0][k].yaw;
        f.strike = 0.f;
        f.push = 52.f;
        f.heel = 0.72;
        f.has_free = true;
        f.free = 0.13 * w;
        PUSH(m, p->steps[k], f);
        KEYS(p->leg[k], 5, {off, {-24.f, 2.f, 0.f, 8.f, 46.f}}, {off + 0.35 * air, {16.f, 2.f, 0.f, 14.f, 50.f}}, {off + 0.6 * air, {20.f, 1.f, 0.f, 8.f, 52.f}}, {hit, {0.f, 1.f, 0.f, 3.f, 54.f}}, {hit + 0.35 * w, {-10.f, 1.f, 0.f, 14.f, 52.f}}, {level, {6.f, 3.f, 0.f, 6.f, 48.f}}, {end, {3.f, 2.f, 0.f, 5.f, 46.f}});
        // Back behind it, then thrown up past the ears, and there they stay.
        KEYS(p->arm[k], 4, {0., {HANGS}}, {0.24 * w, {34.f, 8.f, 0.94f, 8.f}}, {crouch - 0.09 * w, {-50.f, 10.f, 0.97f, 6.f}}, {0.66 * w, {40.f, 8.f, 0.95f, 8.f}}, {off + 0.05 * w, {150.f, 5.f, 0.97f, 6.f}}, {off + 0.5 * air, {160.f, 3.f, 0.985f, 4.f}}, {hit, {174.f, 1.f, 0.99f, 2.f}}, {level, {172.f, 3.f, 0.98f, 2.f}}, {end, {172.f, 3.f, 0.98f, 2.f}});
        KEYS(p->shoulder[k], 2, {0., {0.f, 0.f}}, {crouch, {-2.f, -4.f}}, {off + 0.4 * air, {16.f, 8.f}}, {hit, {22.f, 8.f}}, {end, {20.f, 8.f}});
        KEYS(p->wrist[k], 3, {0., {8.f, 0.f, 14.f}}, {off, {0.f, 0.f, -20.f}}, {hit, {0.f, 0.f, -30.f}}, {end, {0.f, 0.f, -30.f}});
    }
    // ---- over it goes: folded in the hips on top of the leap, long as it goes in
    const float line = 90.f + steep;
    KEYS(p->pelvis, 3, {0., {0.f}}, {0.2 * w, {1.f}}, {crouch, {38.f}}, {0.68 * w, {42.f}}, {off, {56.f}}, {off + 0.35 * air, {86.f}}, {off + 0.62 * air, {112.f}}, {hit, {line}}, {hit + 0.13 * w, {line - 3.f}}, {hit + 0.34 * w, {103.f}}, {level, {84.f}}, {end, {88.f}});
    KEYS(p->chest, 3, {0., {2.f}}, {crouch, {20.f}}, {off, {-4.f}}, {off + 0.45 * air, {16.f}}, {hit, {2.f}}, {hit + 0.28 * w, {-16.f}}, {level, {-4.f}}, {end, {-2.f}});
    KEYS(p->head, 3, {0., {2.f}}, {0.2 * w, {20.f}}, {crouch, {26.f}}, {off, {44.f}}, {off + 0.5 * air, {104.f}}, {hit, {line + 2.f}}, {hit + 0.3 * w, {78.f}}, {level, {60.f}}, {end, {72.f}});
    KEY(p->root, 0., 0.f, 0.f, 0.f);
    KEY(p->root, crouch, 0.f, 0.f, 0.f);
    KEY(p->root, off, 0.f, from.c[1] - mid, 0.f);
    KEY(p->root, hit, 0.f, y - mid, into - stand);
    KEY(p->root, end, 0.f, y - 2.75f * size - mid, -high - surface(d));
    for (int k = 0; k < 2; k++) p->has_open[k] = fingers_ready("flat", &p->open[k]);
    member_tell(m, &o->did, "swim", limb_said("dive"));
    member_tell(m, &o->did, "high", member_real32(m, high));
    member_tell(m, &o->did, "leaves_at_s", member_real(m, made_cents(off)));
    member_tell(m, &o->did, "in_at_s", member_real(m, made_cents(hit)));
    made_event(m, &o->events, "jump", off, d, NO_BONE);
    made_event(m, &o->events, "splash", hit, d, made_hand(d, 0));
    made_thing(m, o, "pier", roamed_block(m, v3(-0.8f * size, edge, -high - 0.12f * size), v3(0.8f * size, edge + 1.5f * size, 0.f)));
    o->floor = FLOOR_NONE;
    o->roam.under = UNDER_SCENE;
    PUSH(m, o->roam.borne, (BorneTime){(float)off, (float)hit, BORNE_AIR});
    PUSH(m, o->roam.borne, (BorneTime){(float)hit, (float)end + 0.1f, BORNE_WATER});
    o->roam.has_water = o->roam.has_pit = true;
    o->roam.water = -high;
    o->roam.pit = -edge;
    return true;
}
bool swim_go(const Perch *s, const RRoam *r, Made *o, const char **why) {
    Mem *m = s->m;
    const Doll *d = s->d;
    const Text what = r->part;
    if (is(what, "dive")) return dive(s, r, o, why);
    const char *word = rig_quoted(m, member_text(m, what));
    if (!s->looped) { *why = rig_words(m, "swim(%s) goes round and round: clip(…, loop=True), and travel=True for the root to go with it; \"dive\" is done once", word); return false; }
    const float size = d->size, top = surface(d), k = sqrtf(size);
    const bool crawl = is(what, "crawl"), breast = is(what, "breast"), under = is(what, "under"), tread = is(what, "tread");
    // How fast, and how far one stroke carries it.
    const float usual = crawl ? 1.3f : breast ? 0.85f : under ? 0.8f : 0.f, far = crawl ? 2.05f : breast ? 1.55f : under ? 1.9f : 0.f, least_ = crawl ? 0.7f : breast ? 0.45f : under ? 0.4f : 0.f, most_ = crawl ? 2.3f : breast ? 1.6f : under ? 1.5f : 0.f;
    const float speed = r->speed.is ? (float)r->speed.v : usual * k;
    if (tread && r->speed.is) { *why = "swim(\"tread\") stays where it is: no `speed`; \"crawl\", \"breast\" or \"under\" go somewhere"; return false; }
    if (!tread && !(speed >= least_ * k && speed <= most_ * k)) { *why = rig_words(m, "swim(%s) `speed` is %.1f to %.1f m/s for this body, not %.2f", word, (double)(least_ * k), (double)(most_ * k), (double)speed); return false; }
    // Faster is mostly quicker strokes, and a little longer ones.
    const double end = tread ? (r->seconds.is ? r->seconds.v : 1.45 * d->slow) : (double)(far * size * powf(speed / (usual * k), 0.25f) / speed);
    Feat *p = &o->part;
    *p = FEAT(end);
    p->round = true;
    p->goes = v3(0.f, -speed * (float)end, 0.f);
    PUSH(m, p->root, (Key){.ease = EASE_SMOOTH});
    // Fingers together, a little cupped.
    Digits flat, cup;
    const bool has = fingers_ready("flat", &flat);
    if (has && fingers_ready("cup", &cup)) flat = fingers_mix(&flat, &cup, 0.35f);
    for (int i = 0; i < 2; i++) { p->has_open[i] = has; if (has) p->open[i] = flat; }
    if (tread) treads(s, o, end, speed, top); else if (crawl) crawls(s, o, end, speed, top); else breasts(s, o, end, speed, top, under);
    member_tell(m, &o->did, "swim", limb_said(member_text(m, what)));
    member_tell(m, &o->did, "speed", member_real32(m, speed));
    member_tell(m, &o->did, "a_stroke_every_s", member_real(m, made_cents(end)));
    member_tell(m, &o->did, "surface", member_real32(m, roundf(top * 100.f) / 100.f));
    o->floor = FLOOR_NONE;
    made_borne(m, o, 0., end, BORNE_WATER);
    o->roam.has_water = true;
    o->roam.water = top;
    return true;
}
