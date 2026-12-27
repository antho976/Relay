// What a fire of wood lies on: a bed of coals that glow in the cracks between them and are grey with ash on top. What it does to what stands
// in it and round it is in char.c. The C of src/fx/bed.rs.
#include "fx/in.h"

#define COALS 0.5f               // all of it is in a ball round the fire's foot; the coals are in the inner half of that
#define HEAP 0.105f              // how high they are heaped, in the ball's radius, and how large one is
#define COAL 0.088f
enum { LOOKS = 36, HALVES = 5 }; // how often a ray looks for them on its way over, and how often it halves the last step

/// Where a place of the floor, 1 at the ball's edge, is in the table: its upper half laid flat.
static inline V3 flat(float x, float y) {
    x = withinf(x, -1.f, 1.f) * 0.5f;
    y = withinf(y, -1.f, 1.f) * 0.5f;
    return v3(x, y, 1.f - fabsf(x) - fabsf(y));
}
static inline float dome(float near) { return sqrtf(mostf(1.f - p2(near / 0.8f), 0.f)); }
typedef struct { const FxNoise *now, *still; } Coals;
/// How high the coals are at a place of the floor, how it glows there, how much ash lies there, and how uneven all is.
static Cell4 laid(const void *of, V3 d) {
    const Coals *w = of;
    const FxNoise *now = w->now, *still = w->still;
    float k = 2.f / mostf(fabsf(d.c[0]) + fabsf(d.c[1]) + fabsf(d.c[2]), 1e-9f), x = d.c[0] * k, y = d.c[1] * k, a[2], b[2];
    // Two sizes of them, large ones with small ones between, pushed about so that nothing is in rows.
    V3 bent = fx_noise_push(still, v3(x * 6.f, y * 6.f, 0.3f));
    float bx = x + bent.c[0] * 0.05f, by = y + bent.c[1] * 0.05f, small = COAL * 0.52f;
    fx_noise_cells(still, v3(bx / COAL, by / COAL, 0.5f), a);
    fx_noise_cells(still, v3(bx / small, by / small, 5.2f), b);
    float fine = fx_noise_cloudy(still, v3(x * 24.f, y * 24.f, 1.7f), 3), broad = fx_noise_cloudy(still, v3(x * 3.1f, y * 3.1f, 4.1f), 2), patch = fx_noise_cloudy(still, v3(x * 5.7f + 2.f, y * 5.7f, 8.3f), 2);
    float rho = hypotf(x, y) / (COALS * (1.f + 0.2f * broad)), large = step(-0.25f, 0.15f, patch + 0.3f * broad);
    float coal = 0.62f * dome(b[0]) * (1.f - large) + dome(a[0]) * large + 0.32f * fx_noise_at(still, v3(x * 11.f, y * 11.f, 7.7f)) + 0.22f * fine;
    float high = rho < 1.15f ? HEAP * powf(mostf(1.f - rho * rho, 0.f), 0.8f) + COAL * 0.6f * coal * step(1.15f, 0.8f, rho) - 0.05f * step(0.85f, 1.15f, rho) - 0.012f : -0.062f;
    // Deep between them it is white hot, here and there; some glow all over, under a crust that has cracked; others are out. It comes and
    // goes.
    float breath = 0.5f + 0.5f * fx_noise_cloudy(now, v3(x * 4.3f, y * 4.3f, 2.2f), 2), lit = step(-0.35f, 0.45f, fx_noise_cloudy(now, v3(x * 5.1f, y * 5.1f, 6.1f), 2) + 0.35f * broad);
    float crack = step(0.34f, 0.02f, a[1]) * large + step(0.4f, 0.03f, b[1]) * (1.f - 0.55f * large);
    float crust = step(-0.1f, 0.35f, fine + 0.3f * fx_noise_at(still, v3(x * 38.f, y * 38.f, 3.1f)));
    float own = step(0.f, 0.5f, fx_noise_at(still, v3(x * 7.3f + 3.f, y * 7.3f, 9.4f))) * (1.f - 0.8f * crust);
    float glow = withinf((crack * (0.3f + 0.7f * breath) + own * 0.8f) * (0.25f + 0.85f * lit), 0.f, 1.f);
    float ash = step(-0.1f, 0.55f, 0.8f * fine - 0.6f * lit + 0.55f) * (1.f - leastf(crack, 1.f));
    return (Cell4){{high, glow, ash, 0.5f + 0.5f * fx_noise_cloudy(still, v3(x * 7.3f, y * 7.3f, 6.5f), 3)}};
}

typedef struct { const FxSkin *on; V3 ramp[3]; float px; } Bed;
/// What a ray meets of it.
static void paint(const void *of, const FxPass *p, float to[4]) {
    const Bed *w = of;
    const V3 *ramp = w->ramp;
#define HERE(x, y) skin_at(w->on, flat(x, y))
    memset(to, 0, 4 * sizeof *to);
    float per = 1.f / (fabsf(p->d.c[2]) < 1e-6f ? copysignf(1e-6f, p->d.c[2]) : p->d.c[2]), a = (-0.06f - p->o.c[2]) * per, b = (0.2f - p->o.c[2]) * per;
    float t0 = mostf(leastf(a, b), 0.f), t1 = leastf(mostf(a, b), p->far);
    // Within a ring round it.
    float c = p->d.c[0] * p->d.c[0] + p->d.c[1] * p->d.c[1], h = p->o.c[0] * p->d.c[0] + p->o.c[1] * p->d.c[1], r2 = (COALS * 1.3f) * (COALS * 1.3f), wide_ = mostf(c, 1e-9f);
    float e = h * h - wide_ * (p->o.c[0] * p->o.c[0] + p->o.c[1] * p->o.c[1] - r2);
    if (!(e > 0.f)) return;
    e = sqrtf(e);
    t0 = mostf(t0, (-h - e) / wide_);
    t1 = leastf(t1, (-h + e) / wide_);
    if (!(t1 > t0)) return;
    float go = (t1 - t0) / (float)LOOKS;
    for (int i = 1; i <= LOOKS; i++) {
        float t = t0 + (float)i * go, x = t - go, y = t;
        V3 q = pass_at(p, t);
        if (q.c[2] > HERE(q.c[0], q.c[1]).c[0]) continue;
        for (int j = 0; j < HALVES; j++) {
            float m = (x + y) / 2.f;
            q = pass_at(p, m);
            if (q.c[2] > HERE(q.c[0], q.c[1]).c[0]) x = m; else y = m;
        }
        q = pass_at(p, y);
        Cell4 at = HERE(q.c[0], q.c[1]);
        const float E = 0.007f;
        float high = at.c[0], glow = at.c[1], ash = at.c[2];
        V3 n = unit(v3((high - HERE(q.c[0] + E, q.c[1]).c[0]) / E, (high - HERE(q.c[0], q.c[1] + E).c[0]) / E, 1.f));
        float rho = hypotf(q.c[0], q.c[1]) / COALS, here = step(1.08f, 0.86f, rho);
        // Lit by the fire over its middle.
        V3 up = unit(sub(v3(0.f, 0.f, 0.75f), q));
        float lit = mostf(dot(n, up), 0.f) * 0.85f + 0.12f, grey = 0.03f + 0.42f * ash * step(0.35f, 0.9f, n.c[2]), hot = glow * step(1.15f, 0.35f, rho) * (1.f - 0.55f * ash * mostf(n.c[2], 0.f));
        V3 k = heat(ramp, 0.3f + 0.62f * hot);
        for (int j = 0; j < 3; j++) to[j] = here * (grey * lit * (0.35f * ramp[1].c[j] + 0.3f * ramp[0].c[j]) + k.c[j] * 2.6f * hot * hot);
        to[3] = 1.f - (1.f - here);
        return;
    }
#undef HERE
}

/// Whether it burns wood: under a wick there is nothing of this. Coals are heaped under one that is not sunk; what a torch burns on is only
/// charred.
static bool wood(const FxNow *n) { return n->ask->like.churn > 0.f && !mid_of(n)->bare && n->ask->coals > 0.f; }
bool fx_bed_heaped(const FxLike *l) { return l->churn > 0.f && l->sunk < 0.2f; }
float fx_bed_round(const FxLike *l, float wide_) { return (l->base + l->slim * 0.3f) * wide_ / COALS; }
bool fx_bed_chars(const FxNow *n, V3 foot, const V3 ramp[3], FxChar *out) {
    const FxAsk *a = n->ask;
    if (!wood(n)) return false;
    float round_ = (a->like.base + a->like.slim * 0.3f) * a->wide * a->size;
    // A large log splits in larger blocks than a stick, but not by as much as it is larger.
    float block = 0.024f * powf(round_ / 0.3f, 0.55f);
    // What a torch burns on hangs down below where it is hot.
    foot = add(foot, v3(0.f, 0.f, mostf(a->like.sunk - 0.05f, 0.f) * 0.6f * a->size));
    *out = (FxChar){.foot = foot, .round = round_, .high = a->size, .block = block, .seed = a->seed ^ 0xc4a2, .breath = fx_phase(n) * times_of(n, 0.6f), .ramp = {ramp[0], ramp[1], ramp[2]}, .by = 1.f};
    return true;
}
bool fx_bed(Mem *mem, const FxNow *n, V3 foot, const V3 ramp[3], FxBall *out) {
    const FxAsk *a = n->ask;
    if (!wood(n) || !fx_bed_heaped(&a->like)) return false;
    float r = fx_bed_round(&a->like, a->wide) * a->size, px = pixel_at(n, foot) / r;
    Coals w = {fx_noise(mem, a->seed ^ 0xbed, fx_phase(n), times_of(n, 0.6f)), fx_noise(mem, a->seed ^ 0xc0a1, 0.f, 1.f)};
    Bed *b = one_of(mem, sizeof *b);
    memcpy(b->ramp, ramp, sizeof b->ramp);
    b->px = px;
    // Half of the table is on this side of the floor, both ways: twice as fine as a ball would have it.
    b->on = fx_skin_for(mem, 1.f / px, laid, &w, n->threads);
    V3s glows = {0};
    for (int i = 0; i < 24; i++) {
        Turn t = turn_of((float)i * 2.4f);
        float k = COALS * 0.8f * r * sqrtf((float)i / 24.f);
        PUSH(mem, glows, add(foot, v3(t.c * k, t.s * k, HEAP * r)));
    }
    *out = (FxBall){.at = foot, .speed = fx_speed(n, 0), .r = r, .reach = 1.f, .glows = glows, .paint = paint, .of = b, .by = 1.f};
    return true;
}

bool fx_bed_told(const FxBall *b, GpuBall *out) {
    if (b->paint != paint) return false;
    const Bed *w = b->of;
    out->kind = GPU_BED;
    memcpy(out->ramp, w->ramp, sizeof w->ramp);
    out->px = w->px; out->rims = 1;
    out->skins[0] = (GpuSkin){w->on->n, w->on->v.p, w->on->v.n};
    return true;
}
