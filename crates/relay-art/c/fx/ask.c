// What an effect is asked for with, in a recipe (`effect("Orb", "orb", ..)`) and in a render's `effects`. The C of src/fx/ask.rs, and of what
// src/fx/flying.rs says of colours and sizes.
#include "fx/in.h"
#include "render/opts.h"
#include "star/in.h"

const char *const fx_kinds[FX_KINDS] = {"orb", "beam", "lightning", "stream", "ring", "trail", "aura", "shield", "flame", "leaves", "petals", "feathers", "ash", "snow", "rain", "dust", "splash", "water", "explosion", "muzzle"};
bool fx_flies(FxKind k) { return k >= FX_LEAVES && k <= FX_DUST; }
bool fx_small(FxKind k) { return k == FX_SNOW || k == FX_RAIN || k == FX_DUST; }
bool fx_faced(FxKind k) { return k == FX_SPLASH || k == FX_WATER || (fx_flies(k) && !fx_small(k)); }

typedef struct { const char *name; V3 c[3]; } Ramp;
/// Colours by what they are of: of the core, of most of it, and of its edge and what is faint.
enum { COLORS = 12, SHADES = 7 };
static const Ramp colors[COLORS] = {
    {"fire", {{{1.f, 0.82f, 0.46f}}, {{1.f, 0.33f, 0.05f}}, {{0.85f, 0.05f, 0.008f}}}},
    {"blood", {{{1.f, 0.8f, 0.76f}}, {{1.f, 0.05f, 0.045f}}, {{0.5f, 0.004f, 0.014f}}}},
    {"holy", {{{1.f, 0.95f, 0.8f}}, {{1.f, 0.66f, 0.2f}}, {{0.85f, 0.26f, 0.03f}}}},
    {"frost", {{{0.88f, 0.97f, 1.f}}, {{0.3f, 0.7f, 1.f}}, {{0.05f, 0.2f, 0.85f}}}},
    {"water", {{{0.82f, 1.f, 1.f}}, {{0.08f, 0.5f, 0.95f}}, {{0.008f, 0.13f, 0.55f}}}},
    {"storm", {{{0.9f, 0.94f, 1.f}}, {{0.38f, 0.5f, 1.f}}, {{0.11f, 0.1f, 0.9f}}}},
    {"arcane", {{{1.f, 0.84f, 1.f}}, {{0.58f, 0.16f, 1.f}}, {{0.18f, 0.02f, 0.8f}}}},
    {"poison", {{{0.93f, 1.f, 0.68f}}, {{0.4f, 1.f, 0.08f}}, {{0.05f, 0.45f, 0.02f}}}},
    {"nature", {{{1.f, 1.f, 0.75f}}, {{0.48f, 0.93f, 0.22f}}, {{0.05f, 0.45f, 0.1f}}}},
    {"spirit", {{{0.86f, 1.f, 0.97f}}, {{0.12f, 0.92f, 0.78f}}, {{0.015f, 0.32f, 0.46f}}}},
    {"void", {{{1.f, 0.56f, 0.84f}}, {{0.5f, 0.03f, 0.46f}}, {{0.09f, 0.004f, 0.24f}}}},
    {"moon", {{{1.f, 1.f, 1.f}}, {{0.72f, 0.84f, 1.f}}, {{0.28f, 0.4f, 0.78f}}}},
};
/// Those of what the wind carries, each thing somewhere between the three.
static const Ramp shades[SHADES] = {
    {"autumn", {{{0.72f, 0.27f, 0.02f}}, {{0.45f, 0.075f, 0.012f}}, {{0.30f, 0.15f, 0.03f}}}},
    {"green", {{{0.10f, 0.22f, 0.03f}}, {{0.045f, 0.13f, 0.018f}}, {{0.20f, 0.26f, 0.04f}}}},
    {"blossom", {{{0.93f, 0.58f, 0.64f}}, {{0.86f, 0.38f, 0.48f}}, {{0.96f, 0.82f, 0.83f}}}},
    {"rose", {{{0.55f, 0.012f, 0.03f}}, {{0.34f, 0.006f, 0.016f}}, {{0.68f, 0.05f, 0.07f}}}},
    {"white", {{{0.86f, 0.84f, 0.80f}}, {{0.72f, 0.70f, 0.66f}}, {{0.92f, 0.91f, 0.89f}}}},
    {"crow", {{{0.018f, 0.018f, 0.022f}}, {{0.010f, 0.010f, 0.013f}}, {{0.035f, 0.034f, 0.040f}}}},
    {"grey", {{{0.20f, 0.19f, 0.18f}}, {{0.055f, 0.052f, 0.05f}}, {{0.36f, 0.35f, 0.33f}}}},
};
/// Which of them a kind has when no colour is told.
static const char *shade(uint32_t k) { return k == FX_PETALS ? "blossom" : k == FX_FEATHERS || fx_small(k) ? "white" : k == FX_ASH ? "grey" : "autumn"; }
/// How long one is by itself, in metres, when it is not said.
static float usual(uint32_t k) { return k == FX_PETALS ? 0.019f : k == FX_FEATHERS ? 0.10f : k == FX_ASH ? 0.007f : k == FX_SNOW ? 0.006f : k == FX_RAIN ? 0.0016f : k == FX_DUST ? 0.0014f : 0.055f; }

static const char *const every[] = {"kind", "size", "color", "core", "edge", "mood", "glow", "light", "speed", "loop", "seed", "time", "sparks"};
/// What else each kind takes.
static const char *const *own(uint32_t kind) {
#define TAKES(...) { static const char *const o[] = {__VA_ARGS__, NULL}; return o; }
    switch (kind) {
        case FX_ORB: TAKES("at", "off", "wisps", "rings", "draws")
        case FX_BEAM: TAKES("at", "off", "to", "path", "many", "twist", "bend", "strike", "source")
        case FX_LIGHTNING: TAKES("at", "off", "to", "path", "many", "bend", "strike", "source", "rate")
        case FX_STREAM: TAKES("at", "off", "to", "path", "many", "twist", "bend", "strike", "source")
        case FX_RING: TAKES("at", "off", "facing", "rings", "runes", "points")
        case FX_TRAIL: TAKES("on", "at", "off", "to", "many", "seconds")
        case FX_AURA: TAKES("on", "wisps", "rise")
        case FX_SHIELD: TAKES("at", "off", "cells", "rings")
        case FX_FLAME: TAKES("at", "off", "like", "wide", "wind", "smoke", "coals")
        case FX_LEAVES: case FX_PETALS: case FX_FEATHERS: case FX_ASH: case FX_SNOW: case FX_RAIN: case FX_DUST: TAKES("at", "off", "many", "wide", "wind")
        case FX_SPLASH: TAKES("at", "off", "rings")
        case FX_WATER: TAKES("at", "off", "to", "path", "twist", "bend")
        case FX_EXPLOSION: TAKES("at", "off", "many", "wind", "smoke", "dust", "bursts")
        case FX_MUZZLE: TAKES("at", "off", "facing", "many", "rate")
        default: give_up("an effect of no kind");
    }
#undef TAKES
}
/// Which of `n` names it is; what is wrong is told between `before` and `after`.
static size_t picked(Star *s, Text before, const char *what, Text said, const char *const *names, size_t n, const char *after) {
    if (star_failed(s)) return 0;
    for (size_t i = 0; i < n; i++) if (strlen(names[i]) == said.n && !memcmp(names[i], said.p, said.n)) return i;
    const char *near = star_nearest(s, said, names, n);
    if (near) star_fail(s, "%tno %s named %q; did you mean %q?%s", before, what, said, (Text){near, strlen(near)}, after);
    else star_fail(s, "%tno %s named %q; there are %t%s", before, what, said, opts_listed(s, names, n), after);
    return 0;
}
static size_t ramp_of(Star *s, Text before, Text said, const Ramp *of, size_t n, const char *after) {
    const char *names[COLORS];
    for (size_t i = 0; i < n; i++) SPOT(names, i) = of[i].name;
    return picked(s, before, "colour", said, names, n, after);
}
#define SAY(...) opts_say(s, __VA_ARGS__)
#define WHAT (int)what.n, what.p
/// Its three colours, before `core` and `edge` have their say.
static void ramp_read(const Opts *o, Text what, const FxAsk *a, V3 out[3]) {
    Star *s = o->s;
    const Json *c = opts_get(o, "color");
    bool flies = fx_flies(a->kind), word = c && c->kind == JSON_TEXT && !(c->n && c->text[0] == '#');
    const V3 *of;
    static const V3 wet[3] = {{{1.f, 1.f, 1.f}}, {{0.72f, 0.92f, 0.95f}}, {{1.f, 1.f, 1.f}}};
    // What is a thing and no light has the colours of things.
    if (flies && c && !word) {
        V3 x = opts_a_color(s, c, SAY("%.*s `color`", WHAT));
        for (int k = 0; k < 3; k++) { out[0].c[k] = x.c[k]; out[1].c[k] = x.c[k] * 0.6f; out[2].c[k] = x.c[k] + (1.f - x.c[k]) * 0.25f; }
        return;
    }
    if (flies) of = shades[c ? ramp_of(s, SAY("%.*s `color`: ", WHAT), (Text){c->text, c->n}, shades, SHADES, "; or \"#rrggbb\"") : ramp_of(s, (Text){"", 0}, (Text){shade(a->kind), strlen(shade(a->kind))}, shades, SHADES, "")].c;
    else if (!c && fx_faced(a->kind)) of = wet;
    else if (a->fiery && a->kind == FX_FLAME && a->like.churn > 0.f) of = fx_torn;
    else if (!c) of = colors[a->kind == FX_ORB ? 1 : a->kind == FX_BEAM || a->kind == FX_RING ? 6 : a->kind == FX_LIGHTNING ? 5 : a->kind == FX_STREAM || a->kind == FX_SHIELD ? 3 : a->kind == FX_TRAIL ? 11 : a->kind == FX_AURA ? 2 : 0].c;
    else if (word) of = colors[ramp_of(s, SAY("%.*s `color`: ", WHAT), (Text){c->text, c->n}, colors, COLORS, "; or \"#rrggbb\"")].c;
    else {
        // One that is said by a number: whiter in the core, deeper at the edge.
        V3 x = opts_a_color(s, c, SAY("%.*s `color`", WHAT));
        float top = mostf(mostf(mostf(x.c[0], x.c[1]), x.c[2]), 1e-6f);
        for (int k = 0; k < 3; k++) { float m = x.c[k] / top; out[0].c[k] = m + (1.f - m) * 0.78f; out[1].c[k] = m; out[2].c[k] = m * m * 0.8f; }
        return;
    }
    memcpy(out, of, 3 * sizeof *out);
}
static MoodSpot moved(MoodSpot p, V3 by) { p.at = add(p.at, by); return p; }
static const char *text_or_none(const Opts *o, const char *k) { Text t; return opts_text(o, k, &t) ? opts_zero(o->s, t) : NULL; }

bool fx_read(Star *s, const Json *v, Text name, FxAsk *a) {
    if (star_failed(s)) return false;
    Text what = name.n ? opts_say(s, "effect %.*s", (int)opts_quoted(s, name).n, opts_quoted(s, name).p) : T("effect"), t;
    const Json *k = json_get(v, "kind");
    if (!k || k->kind != JSON_TEXT) { star_fail(s, "%t needs its `kind`: %t", what, opts_listed(s, fx_kinds, FX_KINDS)); return false; }
    Text said = {k->text, k->n};
    *a = (FxAsk){.name = name, .kind = (uint32_t)picked(s, (Text){"", 0}, "effect", said, fx_kinds, FX_KINDS, "")};
    if (star_failed(s)) return false;
    enum { EVERY = sizeof every / sizeof *every };
    const char *all[32];
    size_t n = 0;
    for (; n < EVERY; n++) SPOT(all, n) = every[n];
    for (const char *const *p = own(a->kind); *p; p++) SPOT(all, n++) = *p;
    Opts o = opts_of(s, v, SAY("%.*s (%.*s)", WHAT, (int)said.n, said.p), all, n);
    bool flies = fx_flies(a->kind);

    const char *likes[FX_LIKES];
    for (size_t i = 0; i < FX_LIKES; i++) likes[i] = fx_likes[i].name;
    t = T("candle");
    opts_text(&o, "like", &t);
    a->like = fx_likes[picked(s, SAY("%.*s `like`: ", WHAT), "flame", t, likes, FX_LIKES, "")];
    const Json *c = opts_get(&o, "color");
    a->fiery = (a->kind == FX_FLAME || a->kind == FX_EXPLOSION || a->kind == FX_MUZZLE) && (!c || json_is(c, "fire"));
    ramp_read(&o, what, a, a->ramp);
    opts_color(&o, "core", &a->ramp[0]);
    opts_color(&o, "edge", &a->ramp[2]);
    // How it carries itself: how wild, how fast, and how much comes off it, each times the usual.
    static const char *const moods[] = {"calm", "alive", "wild"};
    static const float mood[3][3] = {{0.5f, 0.6f, 0.4f}, {1.f, 1.f, 1.f}, {1.7f, 1.5f, 1.8f}};
    t = T("alive");
    opts_text(&o, "mood", &t);
    const float *m = mood[picked(s, SAY("%.*s: ", WHAT), "mood", t, moods, 3, "")];
    a->wild = m[0];
    a->off = m[2];

    V3 away = NOUGHT;
    opts_v3(&o, "off", &away);
    const Json *path = opts_get(&o, "path"), *at = opts_get(&o, "at"), *to = opts_get(&o, "to");
    if (star_failed(s)) return false;
    if (path) {
        if (path->kind != JSON_LIST || path->n < 2 || path->n > 64) { star_fail(s, "%t `path` is a list of 2 to 64 places, each [x, y, z] or a name, not %t", what, opts_json(s, path)); return false; }
        for (size_t i = 0; i < path->n; i++) PUSH(s->mem, a->path, moved(opts_a_spot(s, &path->list[i], SAY("%.*s `path`[%zu]", WHAT, i)), away));
        if (!star_failed(s) && (at || to)) star_fail(s, "%t has a `path`, which says where it begins and ends: leave out `at` and `to`", what);
    }
    if (at) { a->has_at = true; a->at = moved(opts_a_spot(s, at, SAY("%.*s `at`", WHAT)), away); }
    if (to) { a->has_to = true; a->to = opts_a_spot(s, to, SAY("%.*s `to`", WHAT)); }
    if (star_failed(s)) return false;
    if (at && !to && (a->kind == FX_BEAM || a->kind == FX_LIGHTNING || a->kind == FX_STREAM || a->kind == FX_TRAIL || a->kind == FX_WATER)) { star_fail(s, "%t goes from `at` to `to`: say `to` too, a place or a name", what); return false; }
    if (opts_get(&o, "on") && at) { star_fail(s, "%t is told `on` and `at`: one of them says where it is", what); return false; }

    // A gun looks to the front, as all that is made here does.
    a->facing = a->kind == FX_MUZZLE ? v3(0.f, -1.f, 0.f) : v3(0.f, 0.f, 1.f);
    const Json *facing = opts_get(&o, "facing");
    if (facing && facing->kind == JSON_TEXT) {
        static const char *const ways[] = {"up", "front", "side", "eye"};
        static const V3 way[4] = {{{0.f, 0.f, 1.f}}, {{0.f, -1.f, 0.f}}, {{1.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
        size_t i = picked(s, SAY("%.*s `facing`: ", WHAT), "way", (Text){facing->text, facing->n}, ways, 4, "; or [x, y, z]");
        a->facing = way[i];
        a->to_eye = i == 3;
    } else if (facing) {
        V3 w = NOUGHT;
        opts_v3(&o, "facing", &w);
        if (w.c[0] != 0.f || w.c[1] != 0.f || w.c[2] != 0.f) a->facing = unit(w);
        else if (!star_failed(s)) star_fail(s, "%t `facing` is a way, [x, y, z], up, front, side or eye, not Some([%s0.0, %s0.0, %s0.0])", what, signbit(w.c[0]) ? "-" : "", signbit(w.c[1]) ? "-" : "", signbit(w.c[2]) ? "-" : "");
    }
    opts_v3(&o, "wind", &a->wind);
    if (!star_failed(s) && len(a->wind) > 60.f) star_fail(s, "%t `wind` is metres a second, [x, y, z]: 1 is a breeze, 10 a storm, 60 the most, not %g", what, opts_short(roundf(len(a->wind))));
    static const float sizes[FX_KINDS] = {[FX_ORB] = 0.24f, [FX_BEAM] = 0.16f, [FX_LIGHTNING] = 0.04f, [FX_STREAM] = 0.3f, [FX_RING] = 1.6f, [FX_TRAIL] = 1.f, [FX_AURA] = 0.12f, [FX_SHIELD] = 2.4f, [FX_SPLASH] = 0.5f, [FX_EXPLOSION] = 3.f, [FX_WATER] = 0.07f, [FX_MUZZLE] = 0.4f};
    a->size = opts_part(&o, "size", flies ? usual(a->kind) : a->kind == FX_FLAME ? a->like.size : sizes[a->kind], fx_small(a->kind) ? 1e-4f : 1e-3f, 1e3f);
    a->on = text_or_none(&o, "on");
    a->glow = opts_part(&o, "glow", 1.f, 0.f, 50.f);
    a->light = opts_part(&o, "light", 1.f, 0.f, 50.f);
    a->speed = opts_part(&o, "speed", 1.f, 0.f, 10.f) * m[1];
    a->round = opts_part(&o, "loop", flies ? 8.f : a->kind == FX_SPLASH ? fx_water_lasts(a->size) : a->kind == FX_EXPLOSION ? fx_blast_lasts(a->size) : a->kind == FX_MUZZLE ? 1.f : 4.f, 0.5f, 30.f);
    a->seed = to_u32(opts_part(&o, "seed", 1.f, 0.f, 1e6f));
    a->time = opts_part(&o, "time", 0.f, 0.f, 600.f);
    a->many = opts_part(&o, "many", 1.f, 0.f, 10.f);
    a->sparks = opts_part(&o, "sparks", 1.f, 0.f, 10.f) * a->off;
    a->wisps = opts_part(&o, "wisps", 1.f, 0.f, 10.f) * a->off;
    a->rings = to_u32(opts_part(&o, "rings", 3.f, 0.f, 12.f));
    a->twist = opts_part(&o, "twist", 1.f, -20.f, 20.f);
    a->bend = opts_part(&o, "bend", 0.f, -10.f, 10.f);
    a->strike = opts_flag(&o, "strike", true);
    a->source = opts_flag(&o, "source", true);
    a->rate = opts_part(&o, "rate", 2.f, 0.1f, 20.f);
    a->runes = opts_part(&o, "runes", 1.f, 0.f, 4.f);
    a->points = to_u32(opts_part(&o, "points", 6.f, 0.f, 12.f));
    a->seconds = a->kind == FX_FLAME ? fx_climbs(a->size) * 1.7f : opts_part(&o, "seconds", 0.25f, 0.02f, 3.f);
    a->rise = opts_part(&o, "rise", 1.f, 0.f, 5.f);
    a->cells = opts_part(&o, "cells", 1.f, 0.f, 5.f);
    a->wide = flies ? opts_part(&o, "wide", 2.5f, 0.05f, 200.f) : opts_part(&o, "wide", 1.f, 0.2f, 4.f);
    a->coals = opts_part(&o, "coals", 1.f, 0.f, 1.f);
    a->smoke = opts_part(&o, "smoke", a->kind == FX_EXPLOSION ? 1.f : 0.f, 0.f, 4.f);
    a->dust = opts_part(&o, "dust", 1.f, 0.f, 4.f);
    const Json *draws = opts_get(&o, "draws");
    if (draws) { a->has_draws = true; a->draws = opts_a_spot(s, draws, SAY("%.*s `draws`", WHAT)); }
    a->bursts = text_or_none(&o, "bursts");
    a->told = opts_get(&o, "wind") != NULL;
    return !star_failed(s);
}

/// What `effects` of a render holds: each by its name in the recipe, or said on the spot.
bool fx_read_all(Star *s, const Json *v, FxSaids *out) {
    *out = (FxSaids){0};
    if (star_failed(s)) return false;
    if (!v || v->kind == JSON_FALSE) return true;
    bool many = v->kind == JSON_LIST;
    for (size_t i = 0, n = many ? v->n : 1; i < n; i++) {
        const Json *x = many ? &v->list[i] : v;
        FxSaid one = {0};
        if (x->kind == JSON_TEXT) { one.named = true; one.name = (Text){x->text, x->n}; }
        else if (x->kind == JSON_OBJECT) fx_read(s, x, (Text){"", 0}, &one.ask);
        else star_fail(s, "effects are names of what effect(..) made, or dicts such as {\"kind\": \"orb\", \"at\": \"hand_r\"}, not %t", opts_json(s, x));
        if (star_failed(s)) return false;
        PUSH(s->mem, *out, one);
    }
    if (out->n > FX_MOST) star_fail(s, "a picture has %i effects at most, not %i", (int64_t)FX_MOST, (int64_t)out->n);
    return !star_failed(s);
}
FxNames fx_names(Mem *mem, const FxAsk *a) {
    FxNames out = {0};
    if (a->has_at && a->at.of) PUSH(mem, out, a->at.of);
    if (a->has_to && a->to.of) PUSH(mem, out, a->to.of);
    for (size_t i = 0; i < a->path.n; i++) if (AT(a->path, i).of) PUSH(mem, out, AT(a->path, i).of);
    if (a->on) PUSH(mem, out, a->on);
    return out;
}
