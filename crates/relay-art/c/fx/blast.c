// An explosion: a cloud that burns from within, by the simulation smoke is made with (c/fluid), and what flies out of it: a flash, sparks,
// pieces that draw smoke behind them, and dust that runs out over the ground. The C of src/fx/blast.rs.
//
// All of it goes by one clock, a second of which is as long as one of `USUAL` metres takes for it: a larger one is slower.
#include "effect/effect.h"
#include "fx/in.h"

#define USUAL 3.f                // as wide as this, its clock is a clock
#define PRIME 0.62f              // when it is at its best: what a still shows
#define CELLS 50.f               // how many cells of the air its width is, and how high over its place it goes off
#define OVER 0.13f
#define FALLS (0.5f * 9.81f / USUAL)     // what falls has fallen so much of its size after a second
#define GOES 0.08f               // how far, in a picture's width and height, what is seen may have gone by the next picture
#define LATER 1.4f               // they go by quickly at first: how far along its time a picture is, to this power, is where in the film it is

/// How many times slower than one of the usual size.
static float slow(const FxAsk *a) { return sqrtf(a->size / USUAL) / mostf(a->speed, 0.05f); }
float fx_blast_lasts(float size) { return withinf(3.6f * sqrtf(size / USUAL), 0.5f, 30.f); }
/// Which smoke it is: by the ground, off which it blows dust, or in the air.
static const char *kind_of(const FxAsk *a) { return a->dust > 0.f ? "blast" : "explosion"; }
static Text said_as(const char *p) { return (Text){p, strlen(p)}; }
/// How high its cloud's room is, in its size.
static float high(const FxAsk *a) {
    Plume p;
    if (!plume_named(said_as(kind_of(a)), &p)) give_up("an explosion of no kind");
    return plume_high(&p) / CELLS;
}
static EffectAsk sheet(const FxAsk *a) {
    EffectAsk e = effect_plain(said_as(kind_of(a)));
    e.seed = a->seed;
    e.thick = e.thick * mostf(a->smoke, 0.05f);
    return e;
}

// ---- for a game
/// How much of it there still is in picture `i`: nothing in the last, and nearly all of it until the pall that follows it stands (the game's
/// own puffs).
static float left(void *of, size_t i) { size_t n = *(const size_t *)of; return step(0.f, 0.3f, 1.f - (float)i / (float)(n - 1)); }
void fx_blast_film(Mem *mem, const FxAsk *a, unsigned threads, Bytes out[3]) {
    EffectAsk e = sheet(a);
    size_t n = (size_t)FX_BLAST_SIDE * FX_BLAST_SIDE;
    // One of the usual size: the game plays that of a larger one slower.
    float all = fx_blast_lasts(USUAL) * 30.f * e.pace;
    PlumeSteps steps = {0};
    for (size_t i = 0; i < n; i++) {
        size_t s = whole_of(roundf(all * powf((float)i / (float)(n - 1), LATER))), next = i ? AT(steps, i - 1) + 1 : 1;
        PUSH(mem, steps, s > next ? s : next);
    }
    if (!effect_numbers(mem, &e, steps, FX_BLAST_SIDE, FX_BLAST_WIDE, GOES, left, &n, threads, out)) give_up("an explosion with no film");
}
void fx_put_rounded(JsonOut *o, const char *key, float x) { json_key(o, key); json_real(o, round((double)x * 1e4) / 1e4); }
void fx_put_all_rounded(JsonOut *o, const char *key, const float *x, size_t n) {
    json_key(o, key);
    json_open(o, '[');
    for (size_t i = 0; i < n; i++) json_real(o, round((double)x[i] * 1e4) / 1e4);
    json_close(o, ']');
}
/// What a game needs to know to have one go alike: seconds, and the rest in parts of its size.
void fx_put_blast(JsonOut *o, const FxAsk *a) {
    EffectAsk e = sheet(a);
    float all = fx_blast_lasts(a->size) / mostf(a->speed, 0.05f), card[3];
    effect_card(&e, card);
    for (int k = 0; k < 3; k++) card[k] = card[k] * high(a);
    fx_put_rounded(o, "lasts_s", all);
    fx_put_rounded(o, "second_s", slow(a));
    fx_put_rounded(o, "over", OVER);
    fx_put_rounded(o, "falls", FALLS);
    fx_put_all_rounded(o, "card", card, 3);
    json_key(o, "film");
    json_open(o, '[');
    json_whole(o, FX_BLAST_SIDE);
    json_real(o, round((double)all * 1e4) / 1e4);
    json_real(o, round((double)LATER * 1e4) / 1e4);
    json_close(o, ']');
    fx_put_rounded(o, "goes", GOES);
    fx_put_rounded(o, "many", a->many);
    fx_put_rounded(o, "smoke", a->smoke);
    fx_put_rounded(o, "dust", a->dust);
    fx_put_all_rounded(o, "wind", a->wind.c, 3);
    if (a->bursts) {
        FxNames of = fx_blast_shards(o->m, a->bursts);
        json_key(o, "bursts");
        json_open(o, '[');
        for (size_t i = 0; i < of.n; i++) json_say(o, AT(of, i));
        json_close(o, ']');
    }
}
void fx_blast_told(JsonOut *o, const FxAsk *a) { json_open(o, '{'); fx_put_blast(o, a); json_close(o, '}'); }
FxNames fx_blast_shards(Mem *mem, const char *of) {
    static const char *const ends[] = {"_Torn", "_Lid", "_Scrap1", "_Scrap2", "_Scrap3"};
    // `SM_Axe` is Axe.
    const char *cut = strchr(of, '_');
    size_t n = cut ? (size_t)(cut - of) : 0;
    if (n && ((n == 2 && of[0] == 'S' && (of[1] == 'M' || of[1] == 'K')) || (n == 1 && (of[0] == 'S' || of[0] == 'M')))) of = cut + 1;
    FxNames out = {0};
    for (size_t i = 0; i < sizeof ends / sizeof *ends; i++) {
        size_t long_ = strlen(of), end = strlen(ends[i]);
        char *p = one_of(mem, 3 + long_ + end + 1);
        memcpy(p, "SM_", 3);
        memcpy(p + 3, of, long_);
        memcpy(p + 3 + long_, ends[i], end);
        PUSH(mem, out, p);
    }
    return out;
}
FxAsk fx_blast_embers(const FxAsk *a) {
    FxAsk o = {.name = a->name, .kind = FX_FLAME, .size = 0.5f, .wild = 1.f, .off = 1.f, .glow = 1.f, .light = 1.f, .speed = 1.f, .round = 4.f, .seed = 5, .many = 1.f, .sparks = 1.f, .wisps = 1.f, .rings = 3, .twist = 1.f,
        .strike = true, .source = true, .rate = 2.f, .facing = v3(0.f, 0.f, 1.f), .runes = 1.f, .points = 6, .seconds = fx_climbs(0.5f) * 1.7f, .rise = 1.f, .cells = 1.f, .like = fx_likes[3], .wide = 0.8f, .coals = 1.f, .dust = 1.f, .fiery = a->fiery};
    memcpy(o.ramp, a->fiery ? fx_torn : a->ramp, sizeof o.ramp);
    return o;
}

// ---- its cloud
float fx_blast_when(const FxAsk *a, float t) { return frest((t - PRIME) * slow(a), a->round); }
/// What its cloud burns with, hot and less so. Of fire's own colours, no paler: a picture makes pink of a bright red.
static void fire(const FxAsk *a, V3 out[2]) {
    out[0] = a->fiery ? v3(1.f, 0.68f, 0.17f) : lerp(a->ramp[0], v3(1.f, 1.f, 1.f), 0.12f);
    out[1] = a->fiery ? v3(1.f, 0.18f, 0.007f) : lerp(a->ramp[1], a->ramp[2], 0.35f);
}
V3 fx_blast_smoke(size_t at) {
    static const float dark[3] = {0.060f, 0.052f, 0.046f}, pale[3] = {0.15f, 0.142f, 0.136f};
    float k = step(0.4f, 1.1f, (float)at / (30.f * effect_usual(T("explosion")).pace));
    V3 o;
    for (int i = 0; i < 3; i++) o.c[i] = dark[i] * (1.f - k) + pale[i] * k;
    return o;
}
SmokeAsk fx_blast_cloud(const FxAsk *a, V3 under) {
    MoodSpot from = a->has_at ? a->at : (MoodSpot){.at = under};
    from.at = add(from.at, v3(0.f, 0.f, a->size * OVER));
    SmokeAsk o = {.from = from, .kind = kind_of(a), .size = {true, a->size * high(a)}, .much = a->smoke, .burns = true, .glow = a->glow * 4.f,
        .time = {true, a->time + PRIME * slow(a)}, .seed = a->seed, .solid = true, .round = {true, a->round}, .pace = 1.f / slow(a)};
    fire(a, o.fire);
    // Its air is told in its own cells and steps.
    for (int k = 0; k < 2; k++) o.wind[k] = withinf(a->wind.c[k] * slow(a) * 3.17f / a->size, -1.f, 1.f);
    return o;
}

// ---- what flies out of it
/// Which way the `i`th of something flies: up more than down.
static V3 flung(uint32_t seed, uint32_t i, float low) {
    Turn t = turn_of(TAU_F * luck(seed, i, 1));
    float z = low + (1.f - low) * luck(seed, i, 2), r = sqrtf(mostf(1.f - z * z, 0.f));
    return v3(r * t.c, r * t.s, z);
}
/// Where something thrown at `v` that the air slows by `drag` is after `t`, in the size of all of it.
static V3 thrown(V3 d, float v, float drag, float t) {
    V3 p = mul(d, v / drag * (1.f - expf(-drag * t)));
    p.c[2] -= FALLS * t * t;
    return p;
}
typedef struct { Mem *mem; const FxAsk *a; float t, mid; V3 foot; FxLines *out; } Out;
static V3 put(const Out *w, V3 p) { return add(w->foot, add(mul(p, w->a->size), v3(0.f, 0.f, w->a->size * OVER))); }
/// As many at every moment: what is not there yet, or no more, is dark.
static void gone(const Out *w) { PUSH(w->mem, *w->out, dot_of(w->foot, w->foot, w->a->size * 1e-3f, NOUGHT, NOUGHT)); }

typedef struct { const FxAsk *a; V3 d; float v, u5, u6, u11; } Fleck;
static V3 fleck_at(const Fleck *f, float t) {
    V3 p = thrown(f->d, f->v, 2.6f, mostf(t, 0.f));
    // What comes down on the ground leaps up again, not as high.
    if (f->a->dust > 0.f && p.c[2] < -OVER) p.c[2] = -OVER + (-OVER - p.c[2]) * 0.35f * f->u11;
    // They flutter in the air they are thrown through.
    float s = 0.02f * f->a->wild * t;
    return add(p, v3(s * sinf(t * 21.f + f->u5 * TAU_F), s * sinf(t * 17.f + f->u6 * TAU_F), 0.f));
}
static void sparks(const Out *w) {
    const FxAsk *a = w->a;
    float t = w->t;
    uint32_t seed = a->seed ^ 0x73706b62;
    for (uint32_t i = 0, all = to_u32(roundf(340.f * a->sparks)); i < all; i++) {
#define U(k) luck(seed, i, k)
        float life = 0.35f + 1.5f * U(3) * U(3);
        if (w->mid > life) { gone(w); continue; }
        Fleck f = {a, flung(seed, i, 0.02f), 1.0f + 3.4f * U(4) * U(4) + 0.8f * a->wild, U(5), U(6), U(11)};
        float age = t / life;
        // Some are white, most are orange, and all go out red.
        V3 hot = heat(a->ramp, (0.42f + 0.7f * U(12) * U(12)) * (1.f - age) + 0.06f);
        V3 c = mul(hot, 13.f * powf(mostf(1.f - age, 0.f), 0.7f) * step(0.f, 0.02f, t) * (0.6f + 0.8f * U(7)));
        float r = a->size * (0.00045f + 0.0009f * p3(U(8)));
        // A streak, long or short, that ends in nothing.
        float long_ = 0.008f + 0.055f * U(13) * U(13);
        PUSH(w->mem, *w->out, line_of(put(w, fleck_at(&f, t)), put(w, fleck_at(&f, t - long_)), r, r * 0.25f, c, mul(c, 0.12f)));
#undef U
    }
}

typedef struct { V3 d, swerve; float v; } Piece;
static V3 piece_at(const Piece *p, float t) { return add(thrown(p->d, p->v, 1.5f, mostf(t, 0.f)), mul(p->swerve, t * t)); }
/// Pieces of what was there, dark, each at the end of an arm of smoke.
static void pieces(const Out *w) {
    enum { JOINTS = 14 };
    const FxAsk *a = w->a;
    float t = w->t, mid = w->mid;
    uint32_t seed = a->seed ^ 0x70696563, many = to_u32(roundf(13.f * a->many));
    for (uint32_t i = 0; i < many; i++) {
#define U(k) luck(seed, i, k)
        // Shared out round it, or they stand in tufts.
        Turn b = turn_of(TAU_F * ((float)i + 0.8f * U(1)) / (float)many * 5.f);
        float z = 0.12f + 0.85f * U(2), r = sqrtf(1.f - z * z);
        Piece p = {v3(r * b.c, r * b.s, z), v3((U(4) - 0.5f) * 0.25f, (U(5) - 0.5f) * 0.25f, 0.f), 1.5f + 1.5f * U(3)};
        float life = 0.75f + 0.6f * U(6);
        // Its smoke stays where it was let go, widens and thins out. It lets go less and less.
        const float long_ = 0.62f;
        for (uint32_t j = 0; j < JOINTS; j++) {
            float near = (float)j / (float)JOINTS, far = (float)(j + 1) / (float)JOINTS, e[2] = {t - long_ * near, t - long_ * far}, there[2], wide_[2];
            if (mid - long_ * near <= 0.02f) { gone(w); continue; }
            for (int k = 0; k < 2; k++) {
                float x = mostf(e[k], 0.f);
                there[k] = sqrtf(mostf(1.f - x / life, 0.f)) * mostf(1.f - (t - x) / long_, 0.f);
                wide_[k] = a->size * (0.009f + 0.062f * powf(mostf(t - x, 0.f), 0.7f)) * (0.7f + 0.6f * luck(seed ^ 0x55, i, j));
            }
            float hides = withinf(0.62f * leastf(a->smoke, 1.5f) * 0.5f * (there[0] + there[1]), 0.f, 0.95f);
            // What hides little gives little back.
            float grey = 0.6f * hides * (0.8f + 0.4f * luck(seed ^ 0x56, i, j));
            V3 c = v3(grey, grey * 0.96f, grey * 0.92f);
            FxLine l = line_of(put(w, piece_at(&p, e[0])), put(w, piece_at(&p, e[1])), wide_[0], wide_[1], c, c);
            l.hides = hides;
            PUSH(w->mem, *w->out, l);
        }
        V3 at = piece_at(&p, t);
        if (mid > life * 1.6f) { gone(w); gone(w); continue; }
        r = a->size * (0.006f + 0.009f * U(7));
        V3 turn = mul(unit(v3(sinf(t * 13.f + U(8) * TAU_F), cosf(t * 11.f + U(9) * TAU_F), 0.5f)), 0.006f), dark = v3(0.10f, 0.09f, 0.08f);
        FxLine l = line_of(put(w, add(at, turn)), put(w, add(at, mul(turn, -1.f))), r, r * 0.7f, dark, dark);
        l.hides = 1.f;
        PUSH(w->mem, *w->out, l);
        // It burns on its way.
        float burns = mostf(1.f - t / life, 0.f);
        PUSH(w->mem, *w->out, line_of(put(w, at), put(w, piece_at(&p, t - 0.05f)), r * 0.9f, r * 0.5f, mul(heat(a->ramp, 0.25f + 0.6f * burns), 3.5f * burns * burns), NOUGHT));
#undef U
    }
}

// ---- dust
typedef struct { const FxNoise *still; uint32_t seed; float t, there, go, tube, far3; FxBoxes *to; } Dust;
static void dust_some(void *of, size_t from, size_t to) {
    const Dust *w = of;
    const FxNoise *still = w->still;
    float t = w->t, tube = w->tube, go = w->go;
    size_t n0 = w->to->n[0], layer = n0 * w->to->n[1];
    for (size_t k = from; k < to; k++) {
        float z = ((float)k + 0.5f) * w->to->wide;
        V3 *out = SPAN(w->to->v, k * layer, layer);
        for (size_t i = 0; i < layer; i++) {
            float x = w->to->lo.c[0] + ((float)(i % n0) + 0.5f) * w->to->wide, y = w->to->lo.c[1] + ((float)(i / n0) + 0.5f) * w->to->wide, rho = hypotf(x, y);
            // It gets further some ways than others, and is round all the same: lobes even in size make a star of it.
            V3 way = v3(x / mostf(rho, 1e-4f), y / mostf(rho, 1e-4f), 0.f);
            float on = go * (1.f + 0.10f * fx_noise_cloudy(still, v3(way.c[0] * 1.3f + w->far3, way.c[1] * 1.3f, 2.2f), 3));
            // How deep it is counts at its very edge too, where a place that has none lies beside one that has: or that is a bright line all round.
            out[i] = v3(0.f, 1.5f, 0.f);
            if (rho > on + 1.7f * tube) continue;
            // Its billows go out with it and roll forward over themselves.
            float rx = way.c[0], ry = way.c[1];
            V3 q = v3(rx * 11.f + (rho - on) * 1.6f / tube * rx, ry * 11.f + (rho - on) * 1.6f / tube * ry, (z / tube) * 1.6f + 1.3f * t);
            q = add(q, mul(fx_noise_push(still, v3(q.c[0] * 0.7f, q.c[1] * 0.7f, q.c[2] * 0.7f)), 0.45f));
            float head = 0.6f * (1.f - leastf(plume_balls(q, w->seed), 1.f)) + 0.4f * (1.f - leastf(plume_balls(mul(q, 2.4f), w->seed ^ 9), 1.f));
            // Higher here, lower there, and nowhere gone.
            float tall = tube * (0.8f + 0.55f * withinf(fx_noise_cloudy(still, v3(rx * 2.3f, ry * 2.3f, 4.4f), 2), -1.f, 1.f));
            // Steep where it goes, and drawn out behind it.
            float ring = 1.f - hypotf((rho - on) / ((rho < on ? 3.4f : 1.5f) * tube), (z - 0.55f * tall) / (1.25f * tall));
            ring = p2(step(-0.1f, 0.75f, ring - 0.6f * (0.62f - head)));
            // What it stirred up hangs within the ring, highest in the middle: the cloud goes up out of it, or it would float over the bare ground.
            float mid = 1.f - step(0.15f, 0.75f, rho);
            float veil = step(on, on * 0.75f, rho) * expf(-z / (0.03f + 0.03f * t + 0.09f * mid)) * mostf(0.55f + 0.6f * fx_noise_cloudy(still, v3(x * 5.f, y * 5.f, 1.1f), 3), 0.f);
            // Its upper side is lit, and the side to the fire; what is under that and in its clefts is not.
            float lit = withinf(0.25f + 0.5f * z / (tall * 1.6f) + 0.22f * (on - rho) / tube + 1.1f * (head - 0.38f), 0.f, 1.f);
            out[i] = v3((ring + (0.20f + 0.45f * mid) * veil) * w->there, 0.7f + 1.5f * (1.f - lit), 0.f);
        }
    }
}
/// What it blows off the ground: a ring that runs out along it and rolls over itself, all of one piece, and the thin veil that leaves behind.
static bool dust(Mem *mem, const FxNow *n, float t, V3 foot, FxBall *ball) {
    const FxAsk *a = n->ask;
    Dust w = {.seed = a->seed ^ 0x64757374, .t = t, .there = step(0.02f, 0.12f, t) * expf(-t * 1.1f) * leastf(a->dust, 3.f)};
    if (w.there < 0.004f) return false;
    w.go = 0.16f + 0.92f * (1.f - expf(-2.7f * t));
    w.tube = 0.035f + 0.085f * (1.f - expf(-2.2f * t));
    w.far3 = luck(w.seed, 1, 90) * TAU_F;
    w.still = fx_noise(mem, w.seed, 0.f, 1.f);
    float out = w.go * 1.22f + w.tube * 1.7f;
    V3 lo = v3(-out, -out, 0.f), hi = v3(out, out, mostf(w.tube * 3.1f, 0.4f));
    w.to = fx_boxes(mem, lo, hi, mostf(cbrtf((hi.c[0] - lo.c[0]) * (hi.c[1] - lo.c[1]) * hi.c[2] / 1.8e6f), 0.004f));
    share(w.to->n[2], 1, n->threads, dust_some, &w);
    // The fire it is lit by goes out.
    static const float grey[3] = {0.55f, 0.47f, 0.38f}, red[3] = {1.7f, 0.74f, 0.24f}, dim[3] = {0.10f, 0.09f, 0.08f}, glow[3] = {0.05f, 0.028f, 0.018f};
    float burns = 1.f - step(0.35f, 1.05f, t);
    V3 warm, dark;
    for (int i = 0; i < 3; i++) {
        warm.c[i] = grey[i] * (1.f - burns) + red[i] * burns * leastf(a->glow, 1.5f);
        dark.c[i] = dim[i] * (1.f - burns) + glow[i] * burns;
    }
    *ball = fx_veiled(mem, foot, a->size, fx_speed(n, 0), dark, warm, 4.5f / mostf(w.tube, 0.05f), w.to);
    return true;
}

FxGlow fx_blast(Mem *mem, const FxNow *n) {
    const FxAsk *a = n->ask;
    float late = slow(a), mid = mostf(fmodf(fx_phase(n) * a->round / late + PRIME, a->round / late), 0.f);
    FxGlow g = {.white = -0.1f, .soft = a->size * 0.3f};
    for (size_t k = 0; k < n->moments; k++) {
        FxLines out = {0};
        float t = mostf(mid + fx_off(n, k) / late, 1e-3f), much = mostf(1.f - t / 0.16f, 0.f);
        V3 foot = AT(n->here[k].at, 0);
        Out w = {mem, a, t, mid, foot, &out};
        V3 flash = mul(a->ramp[0], 5.f * much * much), up_ = put(&w, NOUGHT);
        PUSH(mem, out, dot_of(up_, up_, a->size * 0.30f, flash, flash));
        sparks(&w);
        pieces(&w);
        if (k == n->moments / 2) {
            FxBall b;
            if (dust(mem, n, t, foot, &b)) PUSH(mem, g.balls, b);
            // What burns is in the cloud, which shows it; what is near is lit from the cloud's outside, just out of it, or its own smoke
            // would hide what they give.
            float burns = step(0.f, 0.05f, t) * (1.f - step(0.35f, 1.05f, t)), r = 0.32f + 0.23f * (1.f - expf(-12.f * t)), up = 0.24f * t;
            V3 f[2], c;
            fire(a, f);
            for (int i = 0; i < 3; i++) c.c[i] = (f[0].c[i] + f[1].c[i]) * 0.5f;
            c = mul(c, 1.1f * a->size * a->size * burns * leastf(a->smoke, 1.f) / 18.f);
            for (int i = 0; i < 18; i++) {
                float z = 1.f - 1.55f * ((float)i + 0.5f) / 18.f;
                Turn b2 = turn_of((float)i * 2.399963f);
                // Those that would be in the ground stand on it, as far out as the cloud goes there.
                z = mostf(r * z, 0.04f - OVER - up);
                float q = sqrtf(mostf(r * r - z * z, 0.f));
                PUSH(mem, g.fires, (FxGive){put(&w, v3(q * b2.c, q * b2.s, z + up)), c});
            }
        }
        PUSH(mem, g.lines, out);
    }
    // It scorches what is round it.
    float scorched = step(0.03f, 0.3f, mid) * leastf(a->smoke, 1.f);
    if (scorched > 0.f) {
        float round_ = a->size * 0.24f * mostf(scorched, 0.2f);
        PUSH(mem, g.chars, (FxChar){.foot = AT(mid_of(n)->at, 0), .round = round_, .high = a->size * 0.8f, .block = 0.024f * powf(round_ / 0.3f, 0.55f), .seed = a->seed ^ 0xc4a2, .ramp = {a->ramp[0], a->ramp[1], a->ramp[2]}});
    }
    return g;
}
