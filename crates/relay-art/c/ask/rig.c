// The lamps and the world that a light named in an ask stands for. See ask.h.
#include "ask/in.h"

World ask_world(Mem *m, const EnvAsk *e) {
    if (e->kind == ENV_FILE) give_up("a photograph is read by whoever has the files");
    if (e->kind == ENV_EVEN) return world_even(m, e->even);
    Sky sky = {e->sky.top, e->sky.horizon, e->sky.ground, e->sky.fall, {0}};
    for (size_t i = 0; i < e->sky.windows.n; i++) { Window w = AT(e->sky.windows, i); w.way = unit(w.way); PUSH(m, sky.windows, w); }
    World w = world_sky(m, &sky);
    world_turn(&w, e->turn, e->power);
    return w;
}
Light ask_light(const LightAsk *l, V3 mid) {
    V3 to = l->to.is ? l->to.at : mid;
    Light o = l->kind == ASK_AREA ? light_area(l->at, to, l->size, l->round, l->watts) : l->kind == ASK_BALL ? light_ball(l->at, l->r, l->watts)
        : l->kind == ASK_SPOT ? light_spot(l->at, to, l->r, l->angle, l->soft, l->watts) : light_sun(l->at, l->angle, l->watts);
    if (l->kind == ASK_SPOT) o.gobo = l->gobo;
    o.seen = l->seen;
    return o;
}

/// A set being put up: `s`, `c` turn it with the camera; `k` is how bright all of it is.
typedef struct { Mem *m; V3 mid; float r, s, c, k; Windows windows; Lamps *lamps; World *world; } Set;
static const V3 WHITE = {{1.f, 1.f, 1.f}};
/// Across the picture, away from the camera, up.
static V3 way(const Set *s, V3 p) { return v3(s->c * p.c[0] - s->s * p.c[1], s->s * p.c[0] + s->c * p.c[1], p.c[2]); }
/// Watts go up with the square of the size, so a ring and a house look the same.
static void lamp(Set *s, V3 at, float wide, float high, bool round, float watts, V3 tint) {
    float size[2] = {wide * s->r, high * s->r};
    PUSH(s->m, *s->lamps, light_area(add(s->mid, mul(way(s, at), s->r)), s->mid, size, round, mul(tint, watts * s->r * s->r * s->k)));
}
static void sun(Set *s, V3 at, float angle, float watts, V3 tint) { PUSH(s->m, *s->lamps, light_sun(way(s, at), angle, mul(tint, watts * s->k))); }
static void spot(Set *s, V3 at, V3 to, float r, float angle, float soft, V3 tint, float watts) {
    PUSH(s->m, *s->lamps, light_spot(add(s->mid, mul(way(s, at), s->r)), add(s->mid, mul(way(s, to), s->r)), r * s->r, angle, soft, mul(tint, watts * s->r * s->r * s->k)));
}
static void even(Set *s, V3 c) { *s->world = world_even(s->m, mul(c, s->k)); }
static void window(Set *s, V3 at, float full, float end, V3 glow) { Window w = {way(s, at), full, end, glow}; PUSH(s->m, s->windows, w); }
static void sky(Set *s, V3 top, V3 horizon, V3 ground, float fall) {
    EnvAsk e = {.kind = ENV_SKY, .sky = {top, horizon, ground, fall, s->windows}, .power = s->k};
    *s->world = ask_world(s->m, &e);
}

void ask_lights(Mem *m, const RigAsk *rig, V3 mid, float r, V3 back, Lamps *lamps, World *world) {
    float own = to_radians(rig->turn), turn = hypotf(back.c[0], back.c[1]) < 1e-3f ? own : atan2f(back.c[0], -back.c[1]) + own;
    Set s = {.m = m, .mid = mid, .r = r, .s = sinf(turn), .c = cosf(turn), .k = rig->power, .lamps = lamps, .world = world};
    const char *p = rig->preset;
    if (!strcmp(p, "none")) even(&s, v3(0.f, 0.f, 0.f));
    else if (!strcmp(p, "studio")) {
        // Dark round it, one big soft box from the left, two behind for the edges, a strip on top for
        // a long clean shine: what chrome, lacquer and glass look best in.
        lamp(&s, v3(-2.9f, -3.2f, 3.0f), 2.3f, 2.3f, true, 300.f, v3(1.f, 0.98f, 0.95f));
        lamp(&s, v3(3.4f, -2.6f, 1.1f), 2.1f, 2.1f, true, 68.f, v3(0.82f, 0.88f, 1.f));
        lamp(&s, v3(0.4f, 0.4f, 3.9f), 2.8f, 2.8f, true, 92.f, WHITE);
        lamp(&s, v3(-2.6f, 2.7f, 3.2f), 1.1f, 2.9f, false, 192.f, v3(0.9f, 0.9f, 1.f));
        lamp(&s, v3(3.f, 2.4f, 2.9f), 1.1f, 2.9f, false, 224.f, v3(1.f, 0.93f, 0.95f));
        lamp(&s, v3(-0.7f, -3.6f, 2.6f), 4.2f, 0.45f, false, 52.f, WHITE);
        window(&s, v3(-0.55f, -0.75f, 0.45f), 14.f, 42.f, v3(0.5f, 0.48f, 0.46f));
        window(&s, v3(0.75f, -0.55f, 0.25f), 8.f, 30.f, v3(0.25f, 0.27f, 0.3f));
        window(&s, v3(0.1f, 0.8f, 0.75f), 6.f, 22.f, v3(0.2f, 0.19f, 0.2f));
        sky(&s, v3(0.085f, 0.085f, 0.1f), v3(0.045f, 0.045f, 0.055f), v3(0.02f, 0.02f, 0.024f), 1.f);
    }
    else if (!strcmp(p, "product")) {
        // Light all round and a big box overhead: soft shadows on white, as a shop shows its goods.
        lamp(&s, v3(-0.6f, -0.9f, 4.2f), 5.f, 5.f, false, 378.f, WHITE);
        lamp(&s, v3(-4.2f, -1.6f, 1.2f), 2.6f, 3.4f, false, 176.f, WHITE);
        lamp(&s, v3(4.2f, -1.2f, 1.2f), 2.6f, 3.4f, false, 109.f, WHITE);
        even(&s, v3(0.3f, 0.3f, 0.3f));
    }
    else if (!strcmp(p, "icon")) {
        // A key, a strip and two edges of colour over an even blue: reads small, on light and dark.
        lamp(&s, v3(-2.3f, -4.2f, 3.2f), 3.5f, 3.5f, false, 330.f, v3(1.f, 0.94f, 0.85f));
        lamp(&s, v3(0.7f, -3.2f, 4.2f), 4.9f, 0.65f, false, 190.f, WHITE);
        lamp(&s, v3(1.8f, -5.6f, -1.7f), 4.9f, 4.9f, false, 80.f, v3(0.8f, 0.85f, 1.f));
        lamp(&s, v3(0.f, -7.8f, 1.f), 8.4f, 8.4f, false, 80.f, v3(1.f, 0.95f, 0.88f));
        lamp(&s, v3(-3.2f, 1.2f, -0.4f), 2.1f, 2.1f, false, 225.f, v3(0.62f, 0.86f, 1.f));
        lamp(&s, v3(3.2f, 1.2f, 1.3f), 2.1f, 2.1f, false, 225.f, v3(1.f, 0.72f, 0.6f));
        // A coin or a blade seen from above mirrors what is behind and over it: with nothing there gold is brown.
        window(&s, v3(0.10f, 0.72f, 0.70f), 14.f, 50.f, v3(1.0f, 0.96f, 0.9f));
        sky(&s, v3(0.15f, 0.15f, 0.22f), v3(0.15f, 0.15f, 0.22f), v3(0.15f, 0.15f, 0.22f), 1.f);
    }
    else if (!strcmp(p, "day")) {
        sun(&s, v3(-0.55f, -0.6f, 0.85f), 1.5f, 3.4f, v3(1.f, 0.95f, 0.86f));
        window(&s, v3(-0.55f, -0.6f, 0.85f), 4.f, 28.f, v3(0.6f, 0.55f, 0.45f));
        sky(&s, v3(0.16f, 0.32f, 0.72f), v3(0.62f, 0.74f, 0.9f), v3(0.22f, 0.2f, 0.17f), 0.45f);
    }
    else if (!strcmp(p, "sunset")) {
        sun(&s, v3(-0.85f, 0.35f, 0.26f), 3.f, 4.2f, v3(1.f, 0.52f, 0.2f));
        lamp(&s, v3(2.6f, -3.4f, 1.8f), 3.f, 3.f, true, 120.f, v3(0.62f, 0.6f, 1.f));
        window(&s, v3(-0.85f, 0.35f, 0.2f), 6.f, 40.f, v3(1.3f, 0.55f, 0.16f));
        sky(&s, v3(0.1f, 0.12f, 0.36f), v3(0.95f, 0.4f, 0.2f), v3(0.1f, 0.07f, 0.09f), 0.4f);
    }
    else if (!strcmp(p, "night")) {
        sun(&s, v3(-0.5f, -0.35f, 0.8f), 4.f, 0.9f, v3(0.62f, 0.76f, 1.f));
        lamp(&s, v3(2.8f, 2.6f, 2.2f), 1.2f, 2.6f, false, 170.f, v3(0.42f, 0.62f, 1.f));
        sky(&s, v3(0.008f, 0.012f, 0.035f), v3(0.028f, 0.04f, 0.085f), v3(0.006f, 0.007f, 0.012f), 0.6f);
    }
    else if (!strcmp(p, "hero")) {
        // Warm light from behind that cuts the shape out, an edge on each side, and just enough in front
        // to see a face by: a hero as a poster has one.
        spot(&s, v3(0.5f, 4.2f, 2.1f), v3(0.f, 0.f, 0.25f), 0.35f, 46.f, 0.9f, v3(1.f, 0.66f, 0.35f), 1500.f);
        lamp(&s, v3(-2.7f, 2.0f, 1.7f), 0.7f, 3.2f, false, 210.f, v3(1.f, 0.78f, 0.52f));
        lamp(&s, v3(2.8f, 1.7f, 1.3f), 0.7f, 3.2f, false, 170.f, v3(1.f, 0.70f, 0.42f));
        lamp(&s, v3(-2.2f, -3.3f, 2.4f), 2.2f, 2.2f, true, 135.f, v3(1.f, 0.90f, 0.78f));
        lamp(&s, v3(3.2f, -2.8f, 0.4f), 3.2f, 3.2f, true, 16.f, v3(0.62f, 0.72f, 1.f));
        window(&s, v3(-0.5f, -0.8f, 0.4f), 12.f, 40.f, v3(0.22f, 0.19f, 0.16f));
        sky(&s, v3(0.035f, 0.028f, 0.024f), v3(0.05f, 0.036f, 0.026f), v3(0.012f, 0.009f, 0.008f), 0.8f);
    }
    else if (!strcmp(p, "forge")) {
        // Fire from below on one side, a cold edge on the other.
        lamp(&s, v3(1.9f, -2.0f, -0.5f), 1.7f, 1.2f, false, 240.f, v3(1.f, 0.42f, 0.13f));
        lamp(&s, v3(0.6f, 3.2f, 0.2f), 2.6f, 1.4f, false, 420.f, v3(1.f, 0.46f, 0.16f));
        lamp(&s, v3(-2.8f, 1.5f, 2.3f), 0.8f, 2.8f, false, 190.f, v3(0.50f, 0.68f, 1.f));
        lamp(&s, v3(-2.4f, -3.0f, 1.8f), 2.6f, 2.6f, true, 36.f, v3(0.78f, 0.82f, 1.f));
        window(&s, v3(0.6f, -0.5f, -0.2f), 10.f, 40.f, v3(0.4f, 0.14f, 0.04f));
        sky(&s, v3(0.012f, 0.014f, 0.022f), v3(0.05f, 0.022f, 0.012f), v3(0.05f, 0.018f, 0.006f), 0.7f);
    }
    else if (!strcmp(p, "moon")) {
        // The moon behind one shoulder, and a sky's worth of blue.
        lamp(&s, v3(-1.9f, 3.3f, 2.9f), 1.3f, 1.3f, true, 460.f, v3(0.66f, 0.80f, 1.f));
        lamp(&s, v3(2.9f, 1.5f, 0.9f), 0.7f, 2.8f, false, 120.f, v3(0.48f, 0.64f, 1.f));
        lamp(&s, v3(-2.6f, -2.9f, 2.2f), 2.8f, 2.8f, true, 64.f, v3(0.72f, 0.82f, 1.f));
        window(&s, v3(0.4f, -0.8f, 0.5f), 14.f, 44.f, v3(0.12f, 0.15f, 0.24f));
        sky(&s, v3(0.022f, 0.034f, 0.075f), v3(0.045f, 0.06f, 0.11f), v3(0.008f, 0.010f, 0.018f), 0.6f);
    }
    else if (!strcmp(p, "crypt")) {
        // One beam from high up, and little else.
        spot(&s, v3(-1.7f, 2.1f, 4.2f), v3(0.1f, 0.f, -0.1f), 0.14f, 34.f, 0.35f, v3(0.94f, 1.f, 0.92f), 2600.f);
        lamp(&s, v3(2.7f, 2.1f, 0.6f), 0.8f, 2.6f, false, 90.f, v3(0.70f, 0.88f, 0.86f));
        lamp(&s, v3(-2.6f, -2.9f, 1.0f), 2.6f, 2.6f, true, 34.f, v3(0.86f, 0.95f, 0.92f));
        window(&s, v3(-0.5f, -0.8f, 0.3f), 14.f, 40.f, v3(0.10f, 0.12f, 0.11f));
        sky(&s, v3(0.012f, 0.016f, 0.015f), v3(0.022f, 0.028f, 0.026f), v3(0.006f, 0.008f, 0.007f), 0.7f);
    }
    else if (!strcmp(p, "even")) {
        // From above and a little from below, from no side: shape and nothing else, for what another light will be laid on.
        sky(&s, v3(1.05f, 1.05f, 1.05f), v3(0.85f, 0.85f, 0.85f), v3(0.35f, 0.35f, 0.35f), 1.f);
    }
    else {
        // An overcast sky by a tall window: soft shadows, one side of a thing fuller lit than the other, and a glint in an eye.
        window(&s, v3(-0.62f, -0.66f, 0.52f), 14.f, 34.f, v3(1.95f, 1.91f, 1.85f));
        window(&s, v3(-0.56f, -0.74f, 0.40f), 7.f, 10.f, v3(15.f, 14.8f, 14.4f));
        window(&s, v3(0.80f, 0.45f, 0.45f), 8.f, 30.f, v3(0.55f, 0.57f, 0.60f));
        sky(&s, v3(0.66f, 0.66f, 0.66f), v3(0.50f, 0.50f, 0.50f), v3(0.24f, 0.24f, 0.24f), 1.f);
    }
}
