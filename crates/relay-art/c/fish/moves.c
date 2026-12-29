// How each moves. A fish and a whale: a wave that runs along the back, its size and its length the kind's own, and every bone lies along that line; wings of a
// ray the same outward; arms and bells by their links. A clip is worked out frame by frame, and what is meant to loop has whole beats in it.
#include "fish/work.h"
#include <stdio.h>

const MechAct fish_ACTS[] = {{"idle", {"hover", "rest", "drift"}}, {"cruise", {"swim", "pulse", "jet"}}, {"fast", {"sprint", "chase", NULL}}, {"turn", {NULL, NULL, NULL}}, {"dart", {"startle", "flee", NULL}},
    {"strike", {"bite", "attack", "grab"}}, {"breach", {"leap", "jump", NULL}}, {"crawl", {"walk", NULL, NULL}}, {"dead", {"die", "death", NULL}}};
const size_t fish_ACTED = COUNT(fish_ACTS);

static bool does(const FishKind *k, const char *act) {
    const bool soft = k->build == FISH_ARMED || k->build == FISH_BELL;
    if (!strcmp(act, "idle") || !strcmp(act, "cruise") || !strcmp(act, "fast")) return true;
    if (!strcmp(act, "crawl")) return k->build == FISH_ARMED;
    if (!strcmp(act, "strike")) return k->build == FISH_ARMED || (k->build == FISH_FINNED && k->mouth[0] > 0.f);
    if (!strcmp(act, "breach")) return k->build == FISH_FINNED && (k->wave == WAVE_UP || k->slits > 0.f);
    return !soft && (k->build == FISH_FINNED || strcmp(act, "dart") != 0);
}
const char *fish_does(const FishKind *k, size_t i) { return i < fish_ACTED && does(k, fish_ACTS[i].name) ? fish_ACTS[i].name : NULL; }
const char *fish_act(Text word) {
    for (size_t i = 0; i < fish_ACTED; i++) {
        if (recipe_is(word, fish_ACTS[i].name)) return fish_ACTS[i].name;
        for (int k = 0; k < 3; k++) if (fish_ACTS[i].also[k] && recipe_is(word, fish_ACTS[i].also[k])) return fish_ACTS[i].name;
    }
    return NULL;
}

/// What a clip is worked out with. beat: how many there are in all of it; reach: how far the wave goes against the kind's own; yaw: radians a second.
typedef struct {
    const FishKind *k; const FishBuilt *b; const RFish *r; const char *what; size_t n; double fps; bool looped, travel; float seconds, beats, reach, much, speed, yaw, size;
} Clip_;
/// One frame. at: seconds; u: of the clip; q: beats so far.
typedef struct { const Clip_ *c; Quat *r; V3 *t; float at, u, q; } Frame;

static bool is(const Frame *f, const char *what) { return !strcmp(f->c->what, what); }
static size_t named(const Clip_ *c, const char *name) {
    for (size_t i = 0; i < c->b->bones.n; i++) if (!strcmp(c->b->bones.p[i].name, name)) return i;
    return NO_BONE;
}
static Quat round_x(float a) { return quat_axis(v3(1.f, 0.f, 0.f), a); }
static Quat round_y(float a) { return quat_axis(v3(0.f, 1.f, 0.f), a); }
static Quat round_z(float a) { return quat_axis(v3(0.f, 0.f, 1.f), a); }
/// `q` after what the bone has already.
static void swung(const Frame *f, size_t j, Quat q) { if (j != NO_BONE) f->r[j] = quat_norm(quat_mul(q, f->r[j])); }
static float wave(float x) { return sinf(x * FTAU); }
/// There and back between four times.
static float hump(float a, float b, float c, float d, float x) { return ease_(a, b, x) * ease_(d, c, x); }
/// Slow, uneven and yet whole in a loop: two waves of it.
static float slow(const Frame *f, float a, float b, float shift) { return f->c->looped ? 0.6f * wave(f->u * a + shift) + 0.4f * wave(f->u * b + shift * 2.3f) : 0.6f * wave(f->at * 0.21f * a + shift) + 0.4f * wave(f->at * 0.21f * b + shift * 2.3f); }

// ---- a body with a back
/// How far its line swings at a place along it, in lengths.
static float swing(const FishKind *k, float t) {
    const float *w = k->wave_;
    if (t < 0.3f) { const float x = (0.3f - t) / 0.3f; return w[1] + (w[0] - w[1]) * x * x; }
    return w[1] + (w[2] - w[1]) * powf((t - 0.3f) / 0.7f, 1.6f);
}
typedef struct { float reach, bend, phase, curl; } Line;    // bend: a bow of all of it, radians along a length; curl: the same, but behind alone
static float line_at(const Clip_ *c, const Line *l, float t) {
    const float from = c->b->front, x = t - from, back = mostf(x, 0.f);
    return swing(c->k, t) * l->reach * wave(c->k->waves * t - l->phase) + 0.5f * l->bend * x * x + 0.5f * l->curl * back * back;
}
/// All the bones of its back laid along the line.
static void laid(const Frame *f, const Line *l) {
    const Clip_ *c = f->c; const bool up = c->k->wave == WAVE_UP; const float size = c->size, front = c->b->front; float held[24]; size_t back[24], n = 0; const size_t head = named(c, "head"), root = named(c, "root");
    for (size_t i = 0; i < c->b->bones.n && n < 24; i++) if (!strncmp(c->b->bones.p[i].name, "spine_", 6) || !strncmp(c->b->bones.p[i].name, "tail_", 5)) SPOT(back, n++) = i;
#define PLACE(i) (Y(AT(c->b->bones, SPOT(back, i)).at) / size + front)
#define ALONG(a, b) ({ const float a_ = a, b_ = b, d = (line_at(c, l, b_) - line_at(c, l, a_)) / (b_ - a_); up ? atanf(d) : -atanf(d); })
    for (size_t i = 0; i < n; i++) { const float a = PLACE(i), b = i + 1 < n ? PLACE(i + 1) : a + 0.10f; SPOT(held, i) = ALONG(a, b); }
    for (size_t i = 0; i < n; i++) { const float own = SPOT(held, i) - (i ? SPOT(held, i - 1) : 0.f); swung(f, SPOT(back, i), up ? round_x(own) : round_z(own)); }
    const float neck = Y(AT(c->b->bones, head).at) / size + front, nose = ALONG(mostf(neck - 0.16f, 0.f), neck) - held[0];
    swung(f, head, up ? round_x(nose) : round_z(nose));
#undef PLACE
#undef ALONG
    const float off = line_at(c, l, front) * size;
    f->t[root] = add(f->t[root], up ? v3(0.f, 0.f, off) : v3(off, 0.f, 0.f));
}
/// A pair of fins or lids: up, back and about their own length, radians, the same on both sides.
static void paired(const Frame *f, const char *name, float up, float back, float twist) {
    for (int side = 0; side < 2; side++) {
        const float e = side ? -1.f : 1.f; char n[32]; snprintf(n, sizeof n, "%s_%c", name, side ? 'r' : 'l');
        const size_t j = named(f->c, n);
        if (j != NO_BONE) swung(f, j, quat_mul(round_z(e * back), quat_mul(round_y(-e * up), round_x(twist))));
    }
}
static void jaw(const Frame *f, float open) { const size_t j = named(f->c, "jaw"); if (j != NO_BONE) swung(f, j, round_x(open)); }
/// Its way through the water: where it is by then and where it looks. Down the road only when it is to travel.
static void goes(const Frame *f, float along, float yaw, float roll, float pitch, V3 off) {
    const size_t root = named(f->c, "root"); const float w = f->c->yaw; V3 at = off;
    if (f->c->travel) at = add(at, fabsf(w) > 1e-4f && f->c->speed > 0.f ? v3(along / (w * f->at + 1e-9f) * (1.f - cosf(w * f->at)), -along / (w * f->at + 1e-9f) * sinf(w * f->at), 0.f) : v3(0.f, -along, 0.f));
    f->t[root] = add(f->t[root], at);
    f->r[root] = quat_mul(round_z(yaw), quat_mul(round_y(roll), quat_mul(round_x(pitch), f->r[root])));
}
static void finned(const Frame *f) {
    const Clip_ *c = f->c; const FishKind *k = c->k; const bool whale = k->wave == WAVE_UP, shark = k->slits > 0.f, wing = shark || whale; const float much = c->much, size = c->size;
    Line l = {.reach = c->reach, .phase = f->q}; float up = 0.f, back = 0.f, twist = 0.f, belly = 0.f, open = 0.f, gills = 0.f; const float breath = c->looped ? wave(f->u * roundf(mostf(c->seconds * 1.1f / sqrtf(mostf(size, 0.3f)), 1.f))) : wave(f->at * 1.1f / sqrtf(mostf(size, 0.3f)));
    gills = 0.03f + 0.05f * breath; open = wing ? 0.f : 0.05f + 0.05f * wave(f->c->looped ? f->u * roundf(mostf(c->seconds * 1.1f / sqrtf(mostf(size, 0.3f)), 1.f)) - 0.2f : f->at * 1.1f / sqrtf(mostf(size, 0.3f)) - 0.2f);
    const float strong = is(f, "fast") ? 1.f : 0.f;
    if (is(f, "idle")) {
        // Held in its place by its fins, one stroke and then the other.
        const float stroke = c->looped ? f->u * roundf(mostf(c->seconds * 0.9f / sqrtf(mostf(size, 0.3f)), 1.f)) : f->at;
        if (wing) { up = 0.10f * slow(f, 1.f, 2.f, 0.1f); twist = 0.06f * slow(f, 1.f, 3.f, 0.5f); }
        else { up = 0.30f * wave(stroke); back = 0.30f + 0.32f * wave(stroke - 0.25f); twist = 0.35f * wave(stroke + 0.25f); belly = 0.12f * wave(stroke * 1.f + 0.4f); }
        goes(f, 0.f, 0.05f * much * slow(f, 1.f, 2.f, 0.3f), 0.035f * much * slow(f, 1.f, 3.f, 0.7f), 0.045f * much * slow(f, 1.f, 2.f, 0.f), v3(0.f, 0.012f * size * slow(f, 1.f, 2.f, 0.55f), 0.020f * size * slow(f, 1.f, 2.f, 0.f)));
    } else if (is(f, "cruise") || is(f, "fast")) {
        const float gone = c->speed * f->at, turn = c->yaw, bow = c->speed > 0.f ? withinf(turn / (c->speed / size), -1.1f, 1.1f) : 0.f;
        up = (wing ? 0.05f : 0.10f) * wave(f->q - 0.1f) * (1.f - strong) - 0.10f * strong; back = (wing ? 0.05f : 0.34f) + 0.30f * strong; belly = 0.22f + 0.2f * strong; twist = 0.03f * wave(f->q);
        l.bend = whale ? 0.f : bow * 0.9f;
        // It leans into its way round, as far as such a body does.
        goes(f, gone, turn * f->at * (c->travel ? 1.f : 0.f), withinf(turn * c->speed / 6.f, -0.7f, 0.7f) * (shark || whale ? 1.f : 0.6f), whale ? 0.05f * c->reach * wave(f->q - k->waves * c->b->front + 0.25f) : 0.f, v3(0.f, 0.f, 0.f));
        if (whale && fabsf(bow) > 0.f) { const size_t j = named(c, "spine_02"), h = named(c, "head"); swung(f, j, round_z(-0.25f * bow)); swung(f, h, round_z(0.20f * bow)); }
    } else if (is(f, "turn")) {
        // A bow first, then it opens on the new way.
        const float way = c->yaw, bow = hump(0.f, 0.34f, 0.46f, 0.92f, f->u) * withinf(way, -2.4f, 2.4f), by = ease_(0.10f, 0.80f, f->u);
        l.reach = c->reach * (0.45f + 0.85f * hump(0.35f, 0.62f, 0.80f, 1.f, f->u)); l.bend = whale ? 0.f : bow * 0.85f; up = 0.25f * hump(0.f, 0.3f, 0.5f, 0.9f, f->u); back = 0.10f;
        const float gone = c->speed * f->at * 0.75f, a = way * by; const size_t root = named(c, "root");
        if (c->travel) f->t[root] = add(f->t[root], v3(gone * sinf(a * 0.5f), -gone * cosf(a * 0.5f), 0.f));
        f->r[root] = quat_mul(round_z(a), quat_mul(round_y(0.45f * withinf(way, -1.f, 1.f) * hump(0.05f, 0.4f, 0.55f, 0.95f, f->u)), f->r[root]));
        if (whale) { swung(f, named(c, "spine_02"), round_z(-0.22f * bow)); swung(f, named(c, "spine_03"), round_z(-0.18f * bow)); swung(f, named(c, "head"), round_z(0.22f * bow)); }
    } else if (is(f, "dart")) {
        // Bent to a C in a moment, then thrown open; and away with it.
        const float bow = hump(0.02f, 0.16f, 0.18f, 0.34f, f->u), away = ease_(0.16f, 0.95f, f->u), s = withinf(c->yaw, -1.6f, 1.6f);
        l.reach = c->reach * (0.15f + 1.25f * hump(0.18f, 0.32f, 0.5f, 1.05f, f->u)); l.bend = 2.5f * bow * (s < 0.f ? -1.f : 1.f) * much; l.curl = -1.7f * hump(0.16f, 0.26f, 0.28f, 0.42f, f->u) * (s < 0.f ? -1.f : 1.f);
        if (whale) l.bend = l.curl = 0.f;
        if (k->spine > 10) l.bend *= 0.8f, l.curl *= 0.8f;
        back = 0.55f * ease_(0.14f, 0.3f, f->u); belly = 0.4f; const float a = s * ease_(0.04f, 0.34f, f->u); const size_t root = named(c, "root");
        if (c->travel) { const float gone = c->speed * c->seconds * 0.8f * away; f->t[root] = add(f->t[root], v3(gone * sinf(s), -gone * cosf(s), 0.f)); }
        f->r[root] = quat_mul(round_z(a), f->r[root]);
    } else if (is(f, "strike")) {
        // Drawn up, a lunge with its mouth wide, shut on it, and, one that tears, its head from side to side.
        const float ready = hump(0.f, 0.20f, 0.26f, 0.42f, f->u), out = hump(0.24f, 0.42f, 0.60f, 1.f, f->u), wide = hump(0.22f, 0.36f, 0.40f, 0.40f + mostf(0.055f, 0.075f / c->seconds), f->u), shake = shark || !strcmp(k->name, "eel") || !strcmp(k->name, "orca") ? hump(0.46f, 0.52f, 0.70f, 0.84f, f->u) : 0.f;
        l.reach = c->reach * (0.35f + 1.1f * hump(0.22f, 0.34f, 0.44f, 0.62f, f->u)); open = (shark ? 0.62f : whale ? 0.55f : !strcmp(k->name, "eel") ? 0.55f : 0.70f) * wide * much / mostf((float)(c->r->head * c->r->bulk), 1.f); gills = 0.55f * hump(0.34f, 0.40f, 0.46f, 0.62f, f->u); back = 0.35f * out - 0.3f * ready;
        const float side = shake * 0.30f * wave(f->u * 9.f) * much; const size_t root = named(c, "root");
        // A shark lifts its snout out of the way of its jaws.
        swung(f, named(c, "head"), quat_mul(round_z(side), round_x((shark ? -0.30f : -0.10f) * wide)));
        f->t[root] = add(f->t[root], v3(0.f, size * (0.05f * ready - 0.32f * out * much), 0.f));
        f->r[root] = quat_mul(round_z(-side * 0.35f), quat_mul(round_y(shake * 0.15f * wave(f->u * 9.f + 0.2f)), f->r[root]));
    } else if (is(f, "breach")) {
        // Up out of the deep, over in the air, and down on its head or its side.
        const float a = f->u, air = withinf((a - 0.24f) / 0.52f, 0.f, 1.f), deep = 0.9f * size, high = (strcmp(k->name, "whale") ? 0.75f : 0.45f) * size * much, far = (k->long_ > 10. ? 0.8f : 1.5f) * size;
        const float z = a < 0.24f ? -deep * (1.f - a / 0.24f) * (1.f - a / 0.24f) : a < 0.76f ? high * 4.f * air * (1.f - air) : -deep * ((a - 0.76f) / 0.24f) * (2.f - (a - 0.76f) / 0.24f), pitch = a < 0.24f ? to(-0.95f, -0.85f, a / 0.24f) : a < 0.76f ? to(-0.85f, 0.95f, ease_(0.f, 1.f, air)) : to(0.95f, 0.35f, ease_(0.76f, 1.f, a));
        l.reach = c->reach * (1.f - 0.75f * hump(0.24f, 0.34f, 0.70f, 0.80f, a)); l.bend = whale ? -0.9f * hump(0.30f, 0.50f, 0.62f, 0.85f, a) : 0.f; up = whale ? 0.35f * hump(0.26f, 0.42f, 0.6f, 0.8f, a) : 0.f;
        const float roll = (k->long_ > 10. || shark ? 1.9f : 0.f) * ease_(0.34f, 0.80f, a); const size_t root = named(c, "root");
        f->t[root] = add(f->t[root], v3(0.f, c->travel ? -far * a * 1.4f : 0.f, z));
        f->r[root] = quat_mul(round_x(pitch), quat_mul(round_y(roll), f->r[root]));
    } else {
        // Over onto its back, limp, and slowly round.
        const float over = ease_(0.05f, 0.62f, f->u), limp = ease_(0.f, 0.35f, f->u); const size_t root = named(c, "root");
        l.reach = c->reach * 0.6f * (1.f - ease_(0.f, 0.45f, f->u)); l.bend = whale ? 0.35f * limp : 0.45f * limp; open = 0.18f * limp; gills = 0.20f * limp; up = 0.5f * limp; back = 0.1f * limp;
        f->t[root] = add(f->t[root], v3(0.f, 0.f, size * (0.10f * over + 0.012f * wave(f->at * 0.25f) * over)));
        f->r[root] = quat_mul(round_z(0.25f * over), quat_mul(round_y((2.85f + 0.05f * wave(f->at * 0.2f)) * over), quat_mul(round_x(-0.16f * over), f->r[root])));
    }
    laid(f, &l);
    paired(f, "fin_breast", up * much, back * much, twist * much);
    paired(f, "fin_breast_02", up * 0.6f * much, 0.f, twist * 0.4f * much);
    paired(f, "fin_belly", belly * 0.4f * much, belly * much, 0.f);
    paired(f, "gill", 0.f, -gills * much, 0.f);
    jaw(f, open);
    // An eel breathes with its jaws.
    if (!strcmp(k->name, "eel") && !is(f, "strike")) jaw(f, 0.10f + 0.10f * breath);
}

// ---- a disc
static void disced(const Frame *f) {
    static const char *const ROW[3] = {"front", "mid", "back"}; static const float CHORD[3] = {0.14f, 0.5f, 0.86f}, OUT_[4] = {0.17f, 0.42f, 0.69f, 1.f};
    const Clip_ *c = f->c; const FishKind *k = c->k; const bool devil = !strcmp(k->name, "manta"); const size_t root = named(c, "root"); const float idle = is(f, "idle") ? (devil ? 0.45f : 0.5f) : 1.f, much = c->much; float lift = 0.f, limp = 0.f, lean = 0.f, a = 0.f, gone = c->speed * f->at;
    if (is(f, "turn")) { lean = 0.75f * withinf(c->yaw, -1.f, 1.f) * hump(0.05f, 0.35f, 0.60f, 1.f, f->u); a = c->yaw * ease_(0.12f, 0.88f, f->u); gone *= 0.8f; }
    else if (is(f, "dead")) { limp = ease_(0.f, 0.5f, f->u); lift = -0.10f * limp; }
    else if (!is(f, "idle")) { lean = withinf(c->yaw * c->speed / 4.f, -0.6f, 0.6f); a = c->yaw * f->at * (c->travel ? 1.f : 0.f); }
    for (int side = 0; side < 2; side++) for (int row = 0; row < 3; row++) {
        float z[4], x[4], before = 0.f; const float e = side ? -1.f : 1.f;
        for (int i = 0; i < 4; i++) {
            const float s = OUT_[i], reach = k->wave_[2] * c->reach * idle * (1.f - limp) * powf((s - 0.10f) / 0.90f, devil ? 1.35f : 1.1f);
            // A manta flies: its tips come after. On a stingray the wave runs along its edge from front to back.
            z[i] = reach * wave(devil ? f->q - 0.17f * s - 0.16f * CHORD[row] * (1.f - s) : f->q - k->waves * CHORD[row] * (1.f - 0.6f * s) - 0.10f * s) * much + (devil ? 0.05f * s * s : 0.f) * (1.f - limp) - limp * 0.22f * s * s;
            z[i] += lean * e * -0.04f * s; x[i] = s * 0.5f;
        }
        for (int i = 0; i < 3; i++) {
            const float way = atanf((z[i + 1] - z[i]) / (x[i + 1] - x[i])), own = way - before; char n[32]; snprintf(n, sizeof n, "wing_%s_%02d_%c", SPOT(ROW, row), i + 1, side ? 'r' : 'l'); before = way;
            swung(f, named(c, n), round_y(-e * own));
        }
    }
    const float bob = devil ? -0.045f * c->reach * idle * wave(f->q - 0.10f) : 0.006f * wave(f->q);
    goes(f, 0.f, 0.f, 0.f, 0.f, v3(0.f, 0.f, 0.f));
    f->t[root] = add(f->t[root], v3(0.f, 0.f, (bob * (1.f - limp) * much + lift) * c->size));
    if (c->travel) f->t[root] = add(f->t[root], is(f, "turn") || is(f, "dead") ? v3(gone * sinf(a * 0.5f) * (1.f - limp), -gone * cosf(a * 0.5f) * (1.f - limp), 0.f) : fabsf(c->yaw) > 1e-4f ? v3(c->speed / c->yaw * (1.f - cosf(a)), -c->speed / c->yaw * sinf(a), 0.f) : v3(0.f, -gone, 0.f));
    f->r[root] = quat_mul(round_z(a), quat_mul(round_y(lean + 2.6f * ease_(0.15f, 0.8f, f->u) * (limp > 0.f ? 1.f : 0.f)), quat_mul(round_x((devil ? 0.10f : 0.03f) * wave(f->q + 0.2f) * idle * much * (1.f - limp)), f->r[root])));
    swung(f, named(c, "head"), round_x((devil ? -0.10f : -0.05f) * wave(f->q + 0.05f) * idle * much));
    for (int i = 0; i < k->spine; i++) { char n[32]; snprintf(n, sizeof n, "tail_%02d", i + 1); swung(f, named(c, n), quat_mul(round_z(0.05f * much * (slow(f, 1.f, 2.f, 0.11f * (float)i) - lean)), round_x((devil ? 0.06f : 0.045f) * much * wave(f->q - 0.12f * (float)i + 0.3f) - 0.03f * limp))); }
    // The lobes roll in to swim and open to feed.
    if (devil) paired(f, "lobe", 0.10f * slow(f, 1.f, 2.f, 0.2f), is(f, "fast") ? -0.25f : -0.08f + 0.08f * slow(f, 1.f, 3.f, 0.f), 0.12f * slow(f, 1.f, 2.f, 0.6f));
}

// ---- eight arms
static void armed(const Frame *f) {
    const Clip_ *c = f->c; const float much = c->much; const size_t root = named(c, "root"), body = named(c, "body"); const bool jet = is(f, "cruise") || is(f, "fast"), crawl = is(f, "crawl"), grab = is(f, "strike"); const float breath = wave(c->looped ? f->u * roundf(mostf(c->seconds * 0.5f, 1.f)) : f->at * 0.5f);
    // Its pipe blows and the arms close behind it; then they open slowly while the sack fills.
    const float q = f->q - floorf(f->q), shut = jet ? hump(0.f, 0.22f, 0.42f, 1.f, q) : 0.f;
    for (size_t i = 0; i < 8; i++) {
        const float way = to_radians(i < 4 ? -90.f + 22.5f + 45.f * (float)i : -90.f - 22.5f - 45.f * (float)(i - 4)), e = i < 4 ? 1.f : -1.f, seed = (float)i * 0.37f; const V3 out = v3(cosf(way), sinf(way), 0.f), lift = unit(cross(out, v3(0.f, 0.f, 1.f)));
        // By turns, as those who watched them say: none after another in a row.
        static const float TURN[8] = {0.f, 0.55f, 0.25f, 0.8f, 0.5f, 0.05f, 0.75f, 0.3f}; const float s = f->q + TURN[i], step = s - floorf(s);
        for (int j = 0; j < 7; j++) {
            char n[32]; snprintf(n, sizeof n, "arm_%zu_%02d_%c", i % 4 + 1, j + 1, i < 4 ? 'l' : 'r'); const size_t b = named(c, n); const float t = (float)j / 6.f; float up = 0.f, side = 0.f;
            if (jet) {
                // All of them trail to its front, for it goes back first.
                if (j < 2) {
                    const V3 to_ = unit(v3(X(out) * (0.42f - 0.30f * shut), -1.f, 0.10f + 0.12f * Y(out) * (1.f - shut) - (Y(out) > 0.f ? 0.22f : 0.f)));
                    // Those behind go down and under the rest, not through them.
                    if (Y(out) > 0.f) { const V3 down = unit(v3(X(out) * 0.7f, 0.f, -1.f)); const Quat first = quat_between(out, down), then = quat_between(down, to_); swung(f, b, j ? quat_mul(quat_inv(first), quat_mul(then, first)) : first); }
                    else swung(f, b, quat_slerp(STILL, quat_between(out, to_), 0.5f));
                }
                up = 0.05f * wave(q - 0.10f * (float)j) * (1.f - shut) * (Y(out) < 0.f ? 1.f : -1.f); side = -e * 0.05f * (1.f - shut) * (j < 3 ? 1.f : -1.4f) + 0.03f * wave(f->q - 0.13f * (float)j + seed);
            } else if (crawl) {
                // Lifted, reached out with, laid down from the root on, and pulled past.
                const float lag = 0.05f * (float)j; up = 0.24f * hump(0.f + lag, 0.12f + lag, 0.20f + lag, 0.40f + lag, step) * (j < 5 ? 1.f : 1.8f) - 0.26f * hump(0.10f + lag, 0.22f + lag, 0.30f + lag, 0.52f + lag, step) * (j ? 1.f : 0.f);
                const float reach = to(0.5f, -0.5f, step < 0.42f ? 1.f - ease_(0.05f, 0.42f, step) : ease_(0.42f, 1.f, step)); side = reach * 0.42f * X(out) * (j < 2 ? 1.f : -0.35f);
                if (j == 1 || j == 2) up += 0.28f * Y(out) * reach * 0.5f;
            } else if (grab) {
                const bool fore = i % 4 < 2; const float o = fore ? hump(0.08f, 0.36f, 0.46f, 0.92f, f->u) : 0.35f * hump(0.05f, 0.3f, 0.6f, 1.f, f->u), draw = hump(0.44f, 0.62f, 0.70f, 1.f, f->u), wind = hump(0.f, 0.14f, 0.18f, 0.34f, f->u);
                up = fore ? 0.30f * wind * (j < 3 ? 1.f : 1.4f) + (j ? 0.05f : 0.22f) * o - (j > 1 ? 0.52f : 0.f) * draw * t : 0.06f * o; side = fore ? e * (j ? -0.02f : (i % 4 ? -0.72f : -0.26f)) * o : 0.f;
            } else {
                // At rest: tips that feel about, one now and then.
                up = 0.12f * mostf(slow(f, 1.f, 2.f, seed), 0.f) * t * t * 3.f; side = 0.16f * t * slow(f, 1.f, 3.f, seed * 1.7f + 0.09f * (float)j);
            }
            // Out on the floor its tips lie in curls.
            if (!jet) side += e * 0.10f * t * t * (i % 2 ? 1.f : -1.f) * 2.f;
            swung(f, b, quat_mul(round_z(side * much), quat_axis(lift, up * much)));
        }
    }
    const float size = c->size;
    if (jet) {
        f->t[root] = add(f->t[root], v3(0.f, (c->travel ? c->speed * f->at : 0.f) + 0.05f * size * (shut - 0.4f) * much, size * 0.35f + 0.010f * size * wave(f->q)));
        swung(f, body, round_x(-0.10f)); swung(f, named(c, "head"), round_x(-0.42f)); swung(f, named(c, "sack_01"), round_x(-0.14f + 0.05f * shut));
        f->t[named(c, "sack_02")] = v3(0.f, -0.012f * size * (float)c->r->head * shut, 0.f);
    } else {
        const float low = crawl ? 0.004f * wave(f->q * 2.f) : grab ? -0.012f * hump(0.f, 0.14f, 0.2f, 0.4f, f->u) + 0.03f * hump(0.2f, 0.4f, 0.6f, 1.f, f->u) : 0.004f * breath;
        f->t[body] = v3(0.f, grab ? -0.05f * size * hump(0.16f, 0.4f, 0.6f, 1.f, f->u) : 0.f, low * size * much);
        if (crawl && c->travel) f->t[root] = add(f->t[root], v3(0.f, -c->speed * f->at, 0.f));
        swung(f, named(c, "head"), quat_mul(round_z(0.06f * slow(f, 1.f, 2.f, 0.4f)), round_x(0.04f * breath + (crawl ? 0.05f * wave(f->q * 2.f + 0.2f) : 0.f) - (grab ? 0.25f * hump(0.2f, 0.4f, 0.6f, 1.f, f->u) : 0.f))));
        swung(f, named(c, "sack_01"), quat_mul(round_z(0.05f * slow(f, 1.f, 2.f, 0.1f) + (crawl ? 0.06f * wave(f->q - 0.2f) : 0.f)), round_x(0.10f * breath + (crawl ? 0.06f * wave(f->q * 2.f) : 0.f))));
        swung(f, named(c, "sack_02"), round_x(0.10f * wave(c->looped ? f->u * roundf(mostf(c->seconds * 0.5f, 1.f)) - 0.15f : f->at * 0.5f - 0.15f)));
        f->t[named(c, "sack_02")] = v3(0.f, 0.007f * size * (float)c->r->head * breath, 0.f);
    }
}

// ---- a bell
static void belled(const Frame *f) {
    const Clip_ *c = f->c; const float much = c->much, q = f->q - floorf(f->q), pull = hump(0.f, 0.26f, 0.30f, 0.92f, q); const size_t root = named(c, "root");
    // It shuts fast and opens slowly, and is thrown up as it shuts.
    const float gain = ease_(0.05f, 0.75f, q); const float each = c->beats > 0.f ? c->speed * c->seconds / c->beats : 0.f;
    f->t[root] = add(f->t[root], v3(0.f, 0.f, c->travel ? each * (floorf(f->q) + gain) : each * 0.35f * (gain - q)));
    f->r[root] = quat_mul(round_y(0.09f * much * slow(f, 1.f, 2.f, 0.2f)), quat_mul(round_x(0.11f * much * slow(f, 1.f, 2.f, 0.75f)), f->r[root]));
    for (size_t i = 0; i < 8; i++) {
        const float a = FTAU * (float)i / 8.f; const V3 over = v3(-sinf(a), cosf(a), 0.f); char n[32];
        snprintf(n, sizeof n, "rim_%02zu", i + 1);
        // Round `over` the rim goes down and in.
        swung(f, named(c, n), quat_axis(over, (0.62f * pull - 0.10f) * c->reach * much));
        for (int j = 0; j < 4; j++) {
            const float late = q - 0.14f - 0.16f * (float)j, w = wave(late); snprintf(n, sizeof n, "strand_%02zu_%02d", i + 1, j + 1);
            // The first hangs straight, whatever the rim does; the rest come after it.
            const float own = j ? 0.11f * w * (1.f + 0.4f * (float)j) : -(0.50f * pull - 0.10f) * c->reach + 0.08f * w;
            swung(f, named(c, n), quat_mul(quat_axis(over, own * much), quat_axis(v3(cosf(a), sinf(a), 0.f), 0.10f * much * slow(f, 1.f, 2.f, 0.13f * (float)i + 0.11f * (float)j))));
        }
    }
    for (size_t i = 0; i < 4; i++) for (int j = 0; j < 4; j++) {
        const float a = FTAU * ((float)i + 0.5f) / 4.f; char n[32]; snprintf(n, sizeof n, "frill_%02zu_%02d", i + 1, j + 1);
        swung(f, named(c, n), quat_mul(quat_axis(v3(-sinf(a), cosf(a), 0.f), (0.06f + 0.05f * (float)j) * much * wave(q - 0.10f - 0.17f * (float)j) - (j ? 0.f : 0.06f)), quat_axis(v3(cosf(a), sinf(a), 0.f), 0.09f * much * slow(f, 1.f, 2.f, 0.21f * (float)i + 0.13f * (float)j))));
    }
}

static void framed(void *of, Mem *work, size_t i, Quat *r, V3 *t) {
    const Clip_ *c = of; Frame f = {.c = c, .r = r, .t = t, .at = (float)((double)i / c->fps), .u = (float)i / (float)c->n}; (void)work;
    // A loop's last frame is its first; what it has gone by then is not.
    if (c->looped && !c->travel && i == c->n) f.u = 0.f;
    f.q = f.u * c->beats;
    switch (c->k->build) { case FISH_FINNED: finned(&f); break; case FISH_DISC: disced(&f); break; case FISH_ARMED: armed(&f); break; case FISH_BELL: belled(&f); break; }
}
/// What is small beats fast: about as those who counted them have it, over all sizes.
float moves_beats(const FishKind *k, float size, bool crawl) {
    if (k->build == FISH_DISC) return !strcmp(k->name, "manta") ? 0.75f * powf(size, -0.45f) : 1.35f * powf(size, -0.45f);
    if (k->build == FISH_BELL) return 0.42f * powf(size, -0.5f);
    if (k->build == FISH_ARMED) return crawl ? 0.45f : 0.7f * powf(size, -0.4f);
    return 1.45f * powf(size, -0.62f);
}
MechMoved fish_moved(Mem *m, const RFish *r, const FishBuilt *b, const char *what, const MechAsk *ask, double turn, double fps) {
    const FishKind *k = fish_kind(r->kind); MechMoved out = {0};
    if (!k || !does(k, what)) give_up("a fish: it does no such thing");
    const float size = b->size; const bool idle = !strcmp(what, "idle"), fast = !strcmp(what, "fast"), cruise = !strcmp(what, "cruise"), crawl = !strcmp(what, "crawl"), once = !(idle || fast || cruise || crawl);
    const float often = moves_beats(k, size, crawl);
    const float usual = often * k->stride * size * (crawl ? 0.55f : 1.f), speed = ask->has_speed ? (float)ask->speed : usual * (fast ? 2.4f : idle ? 0.f : once ? 1.6f : 1.f);
    // Faster is above all more beats, and a little wider ones.
    const float rate = idle ? often * 0.45f : often * powf(mostf(speed / mostf(usual, 1e-6f), 0.05f), 0.85f), slow_ = sqrtf(size / (float)k->long_), own = powf((float)k->long_, 0.30f);
    float seconds = ask->has_seconds ? (float)ask->seconds : idle ? withinf(5.f * own, 4.f, 9.f) : !once ? mostf(roundf(2.f * rate), 2.f) / rate : slow_ * own * (!strcmp(what, "turn") ? 1.9f : !strcmp(what, "dart") ? 0.75f : !strcmp(what, "strike") ? 1.35f : !strcmp(what, "breach") ? 1.9f : 5.f);
    if (seconds > 60.f) seconds = 60.f;
    const size_t n = place(round((double)seconds * fps)) > 2 ? place(round((double)seconds * fps)) : 2; seconds = (float)((double)n / fps);
    const float beats = once ? seconds * rate : mostf(roundf(seconds * rate), 1.f);
    Clip_ c = {.k = k, .b = b, .r = r, .what = what, .n = n, .fps = fps, .looped = !once, .travel = ask->travel, .seconds = seconds, .beats = beats, .much = (float)ask->much, .size = size, .speed = speed};
    c.reach = (idle ? 0.38f : withinf(powf(mostf(speed / mostf(usual, 1e-6f), 0.05f), 0.25f), 0.6f, 1.35f)) * (float)ask->much;
    c.yaw = to_radians((float)turn);
    out.seconds = (double)n / fps; out.looped = !once; out.keys = mech_tracked(m, &b->bones, n, fps, framed, &c);
#define CUE_(...) PUSH(m, out.cues, ((MechCue){__VA_ARGS__}))
    if (!strcmp(what, "strike")) CUE_(k->build == FISH_ARMED ? "grab" : "bite", out.seconds * (k->build == FISH_ARMED ? 0.46 : 0.455), false, 0., k->build == FISH_ARMED ? "arm_1_05_l" : "head");
    if (!strcmp(what, "breach")) { CUE_("break_water", out.seconds * 0.24, false, 0., "head"); CUE_("splash", out.seconds * 0.76, false, 0., "root"); }
#undef CUE_
    return out;
}
