// A burning ball: skins of dark fire with bright threads wound round them, what is white hot in its middle, tongues that leave its skin, are
// whipped round as it turns and blown up, and flecks and threads of smoke that leave it. The C of src/fx/orb.rs.
#include "fx/in.h"

/// The skins of it: how large, how fine what is on them is, and how strong it is.
static const float skins[3][3] = {{0.97f, 1.f, 0.9f}, {0.8f, 1.25f, 0.7f}, {0.58f, 1.5f, 0.7f}};
/// Which of them a ray meets, and whether behind: the nearest first.
static const int met[4][2] = {{0, 0}, {1, 0}, {2, 0}, {0, 1}};
/// How far from its middle its tongues begin, and how high the highest gets, in its radius.
#define FROM 0.93f
#define TALL 0.66f
enum { LOOKS = 20 };             // how often a ray looks for them on its way through

Cell4 fx_boil(const FxNoise *slow, const FxNoise *fast, V3 w, float shift, float rise, float wild) {
    // The air winds round it: broad bands, bent into whorls, with threads drawn out along them.
    V3 bent = fx_noise_push(slow, v3(w.c[0] * 1.5f + shift, w.c[1] * 1.5f, w.c[2] * 1.5f - rise)), v = add(w, mul(bent, 0.42f * wild));
    V3 fold = fx_noise_push(fast, v3(v.c[0] * 3.2f, v.c[1] * 3.2f + shift, v.c[2] * 5.f)), q = add(v, mul(fold, 0.085f * wild));
    float cloud = fx_noise_cloudy(slow, v3(q.c[0] * 1.9f + shift, q.c[1] * 1.9f, q.c[2] * 3.6f), 3);
    float gap = step(0.05f, -0.55f, fx_noise_cloudy(fast, v3(q.c[0] * 2.3f + 4.4f, q.c[1] * 2.3f + shift, q.c[2] * 6.f), 2));
    // Where noise goes through nothing is a line that does not end.
    float one = fx_noise_at(fast, v3(q.c[0] * 2.f, q.c[1] * 2.f, q.c[2] * 4.6f + shift)), two = fx_noise_at(fast, v3(q.c[0] * 4.1f + shift, q.c[1] * 4.1f, q.c[2] * 9.5f + 1.f));
    float some = step(-0.5f, 0.6f, fx_noise_at(slow, v3(v.c[0] * 2.3f, v.c[1] * 2.3f + shift, v.c[2] * 2.3f + 2.f)));
    float net = expf(-p2(one / 0.07f)) * (0.25f + 0.75f * some) + 0.55f * expf(-p2(two / 0.1f)) * some;
    return (Cell4){{cloud, gap, net, 1.f - fabsf(fx_noise_at(fast, mul(w, 4.4f)) * 1.15f + 0.42f * fx_noise_at(fast, mul(w, 9.5f)))}};
}
typedef struct { const FxNoise *slow, *fast; Turn turn, tilt; float often, shift, rise, wild; } Boiling;
static Cell4 boiling(const void *of, V3 q) {
    const Boiling *b = of;
    q = v3(q.c[0] * b->tilt.c - q.c[2] * b->tilt.s, q.c[1], q.c[0] * b->tilt.s + q.c[2] * b->tilt.c);
    return fx_boil(b->slow, b->fast, mul(v3(q.c[0] * b->turn.c - q.c[1] * b->turn.s, q.c[0] * b->turn.s + q.c[1] * b->turn.c, q.c[2]), b->often), b->shift, b->rise, b->wild);
}

/// What an orb is painted by. `licks`: how often its tongues have gone up, and how high they get.
typedef struct { V3 ramp[3]; float px, wild, rise, licks[2]; uint32_t rims; const FxSkin *skins[3]; const FxNoise *slow, *fast; } Orb;

/// How much of its tongues there is at a place `q` from its middle, and how far up them that is: 0 at their foot, 1 where they end.
static bool tongues(const Orb *w, V3 q, float *much, float *up) {
    float r = len(q), h = r - FROM;
    if (h <= 0.f) return false;
    V3 d = mul(q, 1.f / r);
    // Whipped round as they leave it, for it turns, and blown up.
    Turn a = turn_of(-1.5f * h), b = turn_of(0.5f * h);
    V3 e = v3(d.c[0] * a.c - d.c[1] * a.s, d.c[0] * a.s + d.c[1] * a.c, d.c[2]);
    e = v3(e.c[0], e.c[1] * b.c - e.c[2] * b.s, e.c[1] * b.s + e.c[2] * b.c - 0.55f * h);
    float lump = fx_noise_at(w->slow, v3(e.c[0] * 1.7f + 2.f, e.c[1] * 1.7f + 5.f, e.c[2] * 1.7f - w->rise));
    float tall = (0.004f + TALL * powf(step(-0.18f, 0.85f, lump + 0.28f * d.c[2]), 1.4f)) * w->licks[1], x = h / mostf(tall, 1e-4f);
    if (x >= 1.45f) return false;
    e = add(e, mul(fx_noise_push(w->slow, v3(q.c[0] * 2.3f + 1.f, q.c[1] * 2.3f + 2.f, q.c[2] * 2.3f + 3.f - w->rise)), 0.42f * h));
    // Out along them all the time: before one has gone too far another has taken its place.
    float sum = 0.f, all = 0.f;
    for (int i = 0; i < 2; i++) {
        float o = i ? 0.5f : 0.f, c = part_of(w->licks[0] + o), k = step(0.f, 1.f, 1.f - fabsf(2.f * c - 1.f));
        V3 s = mul(e, 4.4f + h * 1.1f - c * 0.9f), t = mul(e, 9.5f + h * 2.f - c * 1.6f);
        sum += k * (1.f - fabsf(fx_noise_at(w->fast, v3(s.c[0] + 3.3f + 7.f * o, s.c[1], s.c[2])) * 1.15f + 0.42f * fx_noise_at(w->fast, v3(t.c[0], t.c[1] + 3.3f + 7.f * o, t.c[2]))));
        all += k;
    }
    float from = 0.4f + 0.52f * x;
    *much = step(from, from + 0.26f, sum / all) * (1.f - step(0.8f, 1.45f, x));
    *up = x;
    return true;
}

static void paint(const void *of, const FxPass *p, float to[4]) {
    const Orb *w = of;
    const V3 *ramp = w->ramp;
    const FxNoise *slow = w->slow, *fast = w->fast;
    float px = w->px, wild = w->wild, rise = w->rise;
    V3 out = NOUGHT;
    // How much of it is looked through here.
    float deep = sqrtf(mostf(1.f - p->off * p->off, 0.f)), hides = 0.f, ts[2];
    // From the nearest to the farthest: what burns in front covers what is behind, so that dark stays dark.
    for (int i = 0; i < 4; i++) {
        int k = met[i][0], back = met[i][1];
        float size = skins[k][0];
        if (!pass_through(p, size, ts)) continue;
        float shows = pass_shows(p, ts[back], 0.05f), on = shows * (back ? 0.35f : skins[k][2]) * (1.f - hides);
        if (on <= 0.f) continue;
        Cell4 s = skin_at(w->skins[k], mul(pass_at(p, ts[back]), 1.f / size));
        // Brighter where more of it is looked through.
        float base = step(-0.35f, 1.05f, s.c[0] * 1.25f + 0.35f * deep - 0.3f), h = (0.03f + 0.3f * base + s.c[2] * (0.2f + 0.62f * base)) * (1.f - 0.85f * s.c[1]);
        put_on(&out, heat(ramp, h), on);
        hides = 1.f - (1.f - hides) * (1.f - shows * (back ? 0.3f : 0.75f) * step(0.05f, 0.5f, h) * (1.f - 0.7f * p6(deep)));
    }
    V3 q = pass_at(p, p->near);
    // What is white hot in its middle, ragged, through what is before it.
    if (p->off < 0.95f && p->near > 0.f) {
        float rag = p->off * (1.f + 0.45f * fx_noise_at(fast, add(mul(q, 5.f), v3(0.f, 2.f, 0.f))) + 0.3f * fx_noise_at(slow, mul(q, 3.f)));
        float k = pass_shows(p, p->near, 0.3f) * (1.f - 0.6f * hides);
        put_on(&out, ramp[0], k * (5.f * expf(-p2(rag / 0.17f)) + 0.6f * expf(-p2(rag / 0.33f))));
        put_on(&out, ramp[1], k * 0.8f * expf(-p2(p->off / 0.45f)));
    }
    if (p->near > 0.f && p->far > p->near && fabsf(p->off - 1.f) < 0.3f) {
        V3 e = mul(q, 1.f / p->off);
        float shows = pass_shows(p, p->near, 0.1f);
        // Its skin seen along, here and there brighter.
        float lit = step(-0.45f, 0.6f, fx_noise_at(slow, add(mul(e, 2.1f), v3(2.f, rise, 0.f))) + 0.4f * fx_noise_at(fast, mul(e, 5.5f)));
        float at = 0.955f + 0.015f * fx_noise_at(slow, add(mul(e, 1.4f), v3(0.f, 0.f, -rise))), wide_ = mostf(0.018f, px * 0.8f);
        float k = p->off < at ? expf(-(at - p->off) / 0.06f) : expf(-p2((p->off - at) / wide_));
        put_on(&out, heat(ramp, 0.5f), k * (0.1f + 0.75f * lit) * shows);
        // Hoops that came off it, ragged and not whole.
        for (uint32_t i = 1; i < w->rims; i++) {
            float o = (float)i * 4.7f, j = (float)i, there = 0.985f + 0.032f * j;
            if (fabsf(p->off - there) > (0.03f + 0.09f * j) * mostf(wild, 1.f)) continue;
            float rough = fx_noise_at(slow, add(mul(e, 1.1f + 0.2f * j), v3(o, 0.f, -rise))) * (0.012f + 0.05f * j) + fx_noise_at(fast, add(mul(e, 5.f), v3(o, rise, 0.f))) * (0.006f + 0.012f * j) + fx_noise_at(fast, add(mul(e, 13.f), v3(0.f, o, 0.f))) * 0.005f * (1.f + j);
            there = there + rough * leastf(wild, 1.4f);
            float thin = mostf(0.005f, px * 0.6f), line = expf(-p2((p->off - there) / thin)) * 0.005f / thin;
            float some = step(-0.05f, 0.4f, fx_noise_at(slow, add(mul(e, 1.4f), v3(o + 2.f, 0.f, rise)))) * (0.6f + 0.4f * fx_noise_at(fast, mul(e, 9.f)));
            put_on(&out, heat(ramp, 0.6f), line * some * shows / (1.f + 0.5f * j));
        }
    }
    // Its tongues, all through the air it has them in.
    float far = FROM + TALL * 1.45f * w->licks[1];
    if (w->licks[1] > 0.01f && pass_through(p, leastf(far, 2.15f), ts)) {
        float in[2], from = mostf(ts[0], 0.f), end = leastf(pass_through(p, FROM, in) ? in[0] : ts[1], p->far), go = (end - from) / (float)LOOKS, lets = 1.f;
        V3 sum = NOUGHT;
        for (int i = 0; i < LOOKS && go > 0.f; i++) {
            float t = from + ((float)i + 0.5f) * go, much, x;
            if (!tongues(w, pass_at(p, t), &much, &x) || much <= 0.f) continue;
            // Looked at from above there is little of one.
            float k = much * go * (1.f - 0.8f * deep * deep) * pass_shows(p, t, 0.1f);
            put_on(&sum, heat(ramp, 0.3f + 0.42f * p2(1.f - x / 1.5f)), k * lets * 3.4f);
            lets *= expf(-3.2f * k);
        }
        out = add(mul(out, lets), sum);
        hides = 1.f - (1.f - hides) * lets;
    }
    // What the air round it catches, uneven as smoke is.
    if (p->off > 0.9f && p->near > 0.f && p->off < 2.2f) {
        float c = fx_noise_cloudy(slow, add(mul(q, 2.f), v3(0.f, 7.f, -rise * 2.f)), 3), k = expf(-mostf(p->off - 0.95f, 0.f) / 0.36f) * (1.f - step(1.6f, 2.2f, p->off)) * step(0.9f, 1.f, p->off);
        put_on(&out, ramp[2], k * (0.12f + 0.32f * step(-0.2f, 0.9f, c)) * pass_shows(p, p->near, 0.6f) * (1.f - hides));
    }
    memcpy(to, out.c, sizeof out);
    to[3] = leastf(hides, 0.95f);
}

/// Flecks that leave its skin, slow down, sway and go out.
static void sparks(Mem *mem, const FxNow *n, V3 mid, float r, float off, const FxNoise *noise, FxLines *out) {
    const FxAsk *a = n->ask;
    uint32_t seed = a->seed ^ 0x7370;
    for (uint32_t i = 0, some = to_u32(700.f * a->sparks); i < some; i++) {
#define U(k) luck(seed, i, k)
        // Each lives a whole number of times in a loop, another each time, and in swarms: few where the smoke is thin.
        float lives = times_of(n, 0.3f + 0.5f * U(0)), life = fx_phase(n) * lives + U(1), age = part_of(life) + off / a->round * lives;
        uint32_t own = seed ^ which_of(life, lives) * 0x31u;
        V3 from = way_of(own, i, 3);
        float swarm = step(-0.35f, 0.5f, fx_noise_at(noise, mul(from, 1.7f)));
        if (!in_one(age) || U(11) > 0.25f + swarm) { DOT(mid, mid, r * 0.01f, NOUGHT, NOUGHT); continue; }
        V3 s = beside(from), t = cross(from, s), at[2];
        float to = TAU_F * U(12), when[2] = {age, mostf(age - 0.02f, 0.f)};
        V3 aside = add(mul(s, cosf(to)), mul(t, sinf(to)));
        for (int e = 0; e < 2; e++) {
            float x = when[e], gone = 1.f - p2(1.f - x), far = 1.f + (0.1f + 1.15f * U(5) * U(5)) * gone * (0.6f + 0.4f * a->wild);
            Turn b = turn_of((0.35f + 0.9f * U(6)) * leastf(a->speed, 2.f) * x);
            at[e] = mul(add(mul(from, b.c), mul(aside, b.s)), far);
            at[e].c[2] = at[e].c[2] + 0.3f * x * x * (0.4f + U(7));
        }
        // Drawn out a little along its way, as the eye keeps it.
        V3 tail = mul(add(at[1], mul(at[0], -1.f)), 0.2f + 1.1f * p4(U(13)));
        float big = r * (0.0024f + 0.0062f * p4(U(8))), k = step(0.f, 0.08f, age) * powf(1.f - age, 1.2f) * (0.5f + 0.5f * sinf(TAU_F * (2.f * age * lives + U(9))));
        V3 c = mul(heat(a->ramp, 0.4f + 0.6f * p2(U(10))), 3.f * k), p = add(mid, mul(at[0], r));
        FxLine l = line_of(p, add(p, mul(tail, r)), big, big, c, mul(c, 0.4f));
        l.dot = len(tail) < 0.02f;
        PUSH(mem, *out, l);
#undef U
    }
}
void fx_wisp(Mem *mem, const FxAsk *a, uint32_t i, V3 from, V3 mid, float r, float along, const FxNoise *noise, FxLines *out) {
    enum { LONG = 30 };
    uint32_t seed = a->seed ^ 0x7769;
    float u4 = luck(seed, i, 4), u6 = luck(seed, i, 6), u7 = luck(seed, i, 7), long_ = 0.7f + 1.1f * u4;
    V3 s = beside(from), t = cross(from, s);
    for (uint32_t j = 0; j < 14; j++) {
#define V(k) luck(seed ^ 0x99, i * 64 + j, k)
        // Begun close together, they are parted by what they come through.
        Turn b = turn_of(TAU_F * V(0));
        float near = 0.1f * sqrtf(V(1)), v2_ = V(2), v3_ = V(3);
#undef V
        V3 p = mul(unit(add(from, add(mul(s, b.c * near), mul(t, b.s * near)))), 0.9f), o = NOUGHT, oc = NOUGHT;
        for (int m = 0; m <= LONG; m++) {
            float x = (float)m / (float)LONG, pulse = 0.4f + 0.6f * step(-0.5f, 0.8f, sinf(TAU_F * (x * 1.1f - along + u6 + 0.12f * v2_)));
            float k = step(0.02f, 0.3f, x) * powf(1.f - x, 1.2f) * pulse * (0.4f + 0.6f * v3_), w = r * (0.007f + 0.02f * x);
            V3 c = mul(heat(a->ramp, 0.4f * (1.f - x) + 0.14f), 0.62f * k), there = add(mid, mul(p, r));
            if (m) LINE(o, there, w, w, oc, c);
            o = there;
            oc = c;
            // Round, out and up, with the air's own turns.
            const float e = 0.06f;
            V3 q = add(mul(p, 1.5f), v3(u7 * 9.f, 0.f, 0.f));
            V3 dx = fx_noise_push(noise, add(q, v3(e, 0.f, 0.f))), dy = fx_noise_push(noise, add(q, v3(0.f, e, 0.f))), dz = fx_noise_push(noise, add(q, v3(0.f, 0.f, e))), c0 = fx_noise_push(noise, add(q, NOUGHT));
            V3 curl = mul(v3((dy.c[2] - c0.c[2]) - (dz.c[1] - c0.c[1]), (dz.c[0] - c0.c[0]) - (dx.c[2] - c0.c[2]), (dx.c[1] - c0.c[1]) - (dy.c[0] - c0.c[0])), 1.f / e), outward = unit(p);
            // First along the skin, which turns, and then away from it; it stays out of the ball.
            float round_ = 0.75f * (1.f - x);
            V3 push = add(add(mul(curl, 0.4f * sqrtf(a->wild)), mul(outward, 0.16f + 0.2f * x)), v3(-outward.c[1] * round_, outward.c[0] * round_, 0.34f * x));
            float into = leastf(dot(push, outward), 0.f) * step(1.25f, 1.f, len(p));
            p = add(p, mul(unit(add(push, mul(outward, -into))), long_ / (float)LONG));
        }
    }
}

FxGlow fx_orb(Mem *mem, const FxNow *n) {
    const FxAsk *a = n->ask;
    float r = a->size / 2.f, phase = fx_phase(n), wild = a->wild;
    uint32_t seed = a->seed * 7919u;
    V3 at = AT(mid_of(n)->at, 0);
    Orb *w = one_of(mem, sizeof *w);
    memcpy(w->ramp, a->ramp, sizeof w->ramp);
    // How wide a pixel is on it: nothing in it is thinner.
    w->px = pixel_at(n, at) / r;
    w->slow = fx_noise(mem, seed, phase, times_of(n, 0.3f));
    w->fast = fx_noise(mem, seed ^ 0x5a5a, phase, times_of(n, 0.6f));
    w->wild = wild;
    w->rims = a->rings;
    // It turns, each skin its own way and about an axis of its own, and boils up through itself.
    float turn = TAU_F * phase * times_of(n, 0.1f);
    w->rise = (float)FX_WRAP * phase * times_of(n, 0.05f);
    static const float ways[3] = {1.f, -1.f, 2.f}, starts[3] = {0.3f, 1.9f, 3.7f}, tilts[3] = {0.35f, -0.5f, 0.9f};
    for (int k = 0; k < 3; k++) {
        Boiling b = {w->slow, w->fast, turn_of(turn * ways[k] + starts[k]), turn_of(tilts[k]), skins[k][1], (float)k * 5.3f + 3.f, w->rise, wild};
        w->skins[k] = fx_skin_for(mem, 1.f / w->px, boiling, &b, n->threads);
    }
    w->licks[0] = phase * times_of(n, 0.9f);
    w->licks[1] = sqrtf(wild) * sqrtf(leastf(a->wisps, 1.6f));
    FxGlow g = {0};
    PUSH(mem, g.balls, (FxBall){.at = at, .speed = fx_speed(n, 0), .r = r, .reach = 2.2f, .paint = paint, .of = w, .by = 1.f});
    for (size_t k = 0; k < n->moments; k++) {
        V3 mid = AT(n->here[k].at, 0);
        float off = fx_off(n, k), along = (phase + off / a->round) * times_of(n, 0.35f);
        FxLines lines = {0};
        sparks(mem, n, mid, r, off, w->slow, &lines);
        // Threads of smoke that part from it, are folded by the air and thin out.
        for (uint32_t i = 0, some = to_u32(roundf(7.f * a->wisps)); i < some; i++) fx_wisp(mem, a, i, way_of(a->seed ^ 0x7769, i, 0), mid, r, along, w->slow, &lines);
        PUSH(mem, g.lines, lines);
    }
    return g;
}

bool fx_orb_told(const FxBall *b, GpuBall *out) {
    if (b->paint != paint) return false;
    const Orb *w = b->of;
    out->kind = GPU_ORB;
    memcpy(out->ramp, w->ramp, sizeof w->ramp);
    out->px = w->px; out->wild = w->wild; out->rise = w->rise; out->rims = w->rims;
    memcpy(out->licks, w->licks, sizeof w->licks);
    for (int k = 0; k < 3; k++) out->skins[k] = (GpuSkin){w->skins[k]->n, w->skins[k]->v.p, w->skins[k]->v.n};
    out->noises[0] = (GpuNoise){w->slow->seed, w->slow->slopes, FX_SLOPES};
    out->noises[1] = (GpuNoise){w->fast->seed, w->fast->slopes, FX_SLOPES};
    return true;
}
