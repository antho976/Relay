#include "stuff/made.h"
#include "stuff/pelt.h"
#include "tex/noise.h"
#include <float.h>

PeltRow pelt_row(uint32_t is, uint32_t *which) {
    static const struct { uint8_t row, at; } OF[] = {
        [PELT_IS_OVER] = {0, 0}, [PELT_IS_DOWN] = {0, 1}, [PELT_IS_TAIL] = {0, 2}, [PELT_IS_ALONG] = {0, 3}, [PELT_IS_HEAD] = {0, 4}, [PELT_IS_AHEAD] = {0, 5}, [PELT_IS_HIGH] = {0, 6}, [PELT_IS_OUT] = {0, 7},
        [PELT_IS_LOCK] = {2, 0}, [PELT_IS_STRAND] = {2, 1}, [PELT_IS_OWN] = {2, 3}, [PELT_IS_SCALE] = {3, 0}, [PELT_IS_EACH] = {3, 1},
        [PELT_IS_NOSE] = {4, 0}, [PELT_IS_LIPS] = {4, 1}, [PELT_IS_EAR] = {4, 2}, [PELT_IS_PAD] = {4, 3}, [PELT_IS_LID] = {5, 0}, [PELT_IS_IRIS] = {5, 1}, [PELT_IS_PUPIL] = {5, 2},
        [PELT_IS_THICK] = {6, 0}, [PELT_IS_TOES] = {6, 1}, [PELT_IS_NAP] = {7, 0}, [PELT_IS_GROWN] = {7, 1}, [PELT_IS_HAIR] = {7, 2}};
    if (is >= sizeof OF / sizeof *OF) give_up("a number no hide has");
    *which = OF[is].at;
    return (PeltRow)OF[is].row;
}

static float eased(float x) { x = fwithin(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
static V3 on_head(const Pelt *h, V3 q) {
    V3 t = h->of_place(h->of, q);
    return t.c[1] > -0.25f && fabsf(t.c[0]) < 0.8f && fabsf(t.c[2]) < 1.f ? t : v3(0.f, -9.f, 0.f);
}

/// The black of the lids runs on past their two corners: far down toward the nose from the inner one, a little up and back from
/// the outer. How far a place seen from the eye is from that.
static float corners(const Pelt *h, V3 e) {
    float r = h->ball;
    if (h->fang < 0.05f || h->ear <= 0.f || h->eye < 0.045f) return FLT_MAX;
    float w = h->lids * r, best = FLT_MAX;
    const float from[2][2] = {{-0.92f * w, -0.02f * r}, {0.92f * w, 0.02f * r}}, to[2][2] = {{-1.55f * w, -0.34f * r}, {1.40f * w, 0.14f * r}};
    for (int i = 0; i < 2; i++) {
        float d[2] = {to[i][0] - from[i][0], to[i][1] - from[i][1]}, o[2] = {e.c[0] - from[i][0], e.c[1] - from[i][1]};
        float t = fwithin((o[0] * d[0] + o[1] * d[1]) / (d[0] * d[0] + d[1] * d[1]), 0.f, 1.f);
        best = fleast(best, hypotf(o[0] - d[0] * t, o[1] - d[1] * t) + 0.24f * r * t);
    }
    return best;
}

/// How wide a pupil is, in radians from the middle: round, a bar lying down, a slit standing.
typedef enum { ROUND, BAR, SLIT } PupilIs;
typedef struct { const char *kind; PupilIs is; float w, h; } Pupil;
static const Pupil PUPILS[] = {{"horse", BAR, 0.42f, 0.20f}, {"deer", BAR, 0.42f, 0.20f}, {"bear", ROUND, 0.36f, 0.f}, {"boar", ROUND, 0.36f, 0.f}, {"rat", ROUND, 0.36f, 0.f},
    {"cow", BAR, 0.42f, 0.20f}, {"ox", BAR, 0.42f, 0.20f}, {"sheep", BAR, 0.44f, 0.15f}, {"ram", BAR, 0.44f, 0.15f}, {"goat", BAR, 0.46f, 0.13f}, {"pig", ROUND, 0.32f, 0.f}, {"camel", BAR, 0.38f, 0.22f}, {"bactrian", BAR, 0.38f, 0.22f},
    {"rabbit", ROUND, 0.44f, 0.f}, {"fox", SLIT, 0.14f, 0.40f}, {"elephant", ROUND, 0.30f, 0.f}, {"crocodile", SLIT, 0.10f, 0.72f}, {"turtle", ROUND, 0.42f, 0.f}, {"frog", BAR, 0.46f, 0.22f}, {"ape", ROUND, 0.24f, 0.f},
    {"dragon", SLIT, 0.13f, 0.80f}, {"raptor", SLIT, 0.13f, 0.80f}, {"wyvern", SLIT, 0.13f, 0.80f}, {"cat", ROUND, 0.20f, 0.f}, {"lion", ROUND, 0.20f, 0.f}, {"dog", ROUND, 0.27f, 0.f}, {"wolf", ROUND, 0.19f, 0.f}, {NULL, ROUND, 0.25f, 0.f}};
static float outside(const Pupil *u, float x, float y, float far) {
    if (u->is == ROUND) return far - u->w;
    float b = y / u->h;
    if (u->is == BAR) { float a = x / u->w, a2 = a * a; return powf(a2 * a2 + b * b, 0.4f) * u->h - u->h; }
    float k = at_least(1.f - b * b, 0.f);
    return fabsf(x) - u->w * k + (fabsf(y) > u->h ? fabsf(y) - u->h : 0.f);
}
static void eyes(const Pelt *h, V3 q, const Pupil *u, float o[8]) {
    V3 e = h->at_eye(h->of, q);
    float r = h->ball, lid = 1.f;
    if (!(e.c[2] < 0.f || sqrtf(dot(e, e)) > 3.f * r)) lid = fleast(at_least(-h->in_eye(h->of, q), 0.f), corners(h, e) + 0.20f * r) * h->size;
    float x = atan2f(e.c[0], e.c[2]), y = atan2f(e.c[1], e.c[2]), far = hypotf(x, y);
    o[0] = lid;
    o[1] = e.c[2] < 0.f ? 3.f : far;
    o[2] = outside(u, x, y, far);
}

static void bare(const Pelt *h, V3 q, V3 p, V3 n, float o[8]) {
    V3 t = on_head(h, q);
    h->leather(h->of, q, o);
    if (t.c[1] > -8.f) {
        float side = p.c[0] != p.c[0] ? p.c[0] : copysignf(1.f, p.c[0]);
        float deep = 0.3f + 0.7f * h->ear_deep(h->of, q), in = h->in_ear(h->of, q);
        o[2] = deep * in * eased((dot(n, v3(side * h->ear_out.c[0], h->ear_out.c[1], h->ear_out.c[2])) + 0.1f) / 0.5f);
    }
    if (h->toed) o[3] = eased((-n.c[2] - 0.62f) / 0.25f) * eased((h->toe * 1.3f - q.c[2]) / (h->toe * 0.4f));
}

static float strands(const float of[5], float best, float many, float long_, uint32_t seed) {
    many = fleast(many, best / 2.2f);
    return noise_smooth(v3(of[1] * many * 0.5f, of[2] * long_, of[3] * 97.f), seed, (Wrap){{0, 0, 0}}) * eased(many - 0.6f);
}
static void locks(const Pelt *h, const void *laid, V3 p, V3 n, float px, float o[8]) {
    float of[5];
    h->lock(laid, p, n, PELT_LONG, of);
    // Strands run together to the lock's point, as many as the picture can show of them.
    float best = of[4] * 1.5f / at_least(px, 1e-9f);
    o[0] = of[0];
    o[1] = fwithin(0.46f + 0.50f * strands(of, best, 7.f, 1.4f, 11) + 0.45f * strands(of, best, 19.f, 2.2f, 12), 0.f, 1.f);
    o[2] = of[2];
    o[3] = of[3];
}

void pelt_rows(const Pelt *h, PeltRow row, const void *laid, V3s p, V3s n, float px, PeltSaid *out) {
    if (n.n != p.n) give_up("places on a hide without what is over them");
    const float s = 1.f / h->size;
    const Pupil *u = PUPILS;
    while (row == PELT_EYES && u->kind && strcmp(u->kind, h->kind)) u++;
    for (size_t i = 0; i < p.n; i++) {
        const V3 at = p.p[i], over = n.p[i], q = v3(at.c[0] * s, at.c[1] * s, at.c[2] * s);
        float *o = out[i].v;
        memset(o, 0, sizeof out[i].v);
        switch (row) {
            case PELT_LIES: {
                PeltLie w = h->lie(h->of, q, over);
                V3 t = on_head(h, q);
                memcpy(o, (float[8]){w.over, w.down, w.tail, w.along, w.head, t.c[1], t.c[2], fabsf(t.c[0])}, sizeof out[i].v);
                break;
            }
            case PELT_LOCKS: if (laid) locks(h, laid, at, over, px, o); else memcpy(o, (float[4]){1.f, 0.5f, 0.f, 0.5f}, 16); break;
            case PELT_SCALES: if (laid) h->scale(laid, at, over, o); else memcpy(o, (float[4]){1.f, 0.5f, 0.f, 0.f}, 16); break;
            // Where none is laid it is asked what colour a strand has: one that is neither dark nor pale.
            case PELT_NAP: if (laid) h->nap(laid, at, over, o); else memcpy(o, (float[4]){1.f, 0.7f, 0.5f, 0.f}, 16); break;
            case PELT_BARE: bare(h, q, at, over, o); break;
            case PELT_EYES: eyes(h, q, u, o); break;
            case PELT_THICK: o[0] = h->coat_at(h->of, q, h->of_place(h->of, q)); o[1] = h->between(h->of, q); break;
        }
    }
}
