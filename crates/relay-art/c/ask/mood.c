// What an ask says of a mood and of a sky, read: the reading in src/render/mood.rs and sky.rs.
#include "ask/in.h"

const char *const ask_moods[] = {"saint", "hero", "forge", "moonlit", "crypt", "battle"};
const char *const ask_skies[] = {"fair", "cumulus", "towering", "dawn", "dusk", "torn", "overcast", "storm", "clear", "night"};
const char *const ask_airs[] = {"clear", "soft", "misty", "valley", "sea"};
static const char *const BEHINDS[] = {"glow", "clouds", "cavern", "hall"}, *const MOTES[] = {"embers", "sparks", "dust", "ash", "snow"},
    *const HALOS[] = {"ring", "double", "rays"}, *const GRADES[] = {"warm", "cold", "gold", "noir", "teal"};

bool ask_one_of(Star *s, const char *what, Text said, const char *const *there, size_t n) {
    if (star_failed(s)) return false;
    for (size_t i = 0; i < n; i++) if (strlen(there[i]) == said.n && !memcmp(there[i], said.p, said.n)) return true;
    const char *near = star_nearest(s, said, there, n);
    if (near) star_fail(s, "no %s named %q; did you mean %q?", what, said, (Text){near, strlen(near)});
    else star_fail(s, "no %s named %q; there are %t", what, said, opts_listed(s, there, n));
    return false;
}
#define ONE_OF(s, what, said, there) ask_one_of(s, what, said, there, COUNT(there))
static V3 under_one(V3 c) { return v3(leastf(c.c[0], 1.f), leastf(c.c[1], 1.f), leastf(c.c[2], 1.f)); }
static Text word(const Opts *o, const char *k, const char *or) { Text t = {or, strlen(or)}; opts_text(o, k, &t); return t; }

/// All that a mood is made of: options of `render()` like any other, and what is said of them goes over it.
const char *ask_bundle(Star *s, Text name) {
    static const char *const ALL[] = {
        // White and gold against a warm glow, a thin ring of light, embers, and dark at the sides.
        "{\"light\":\"hero\",\"haze\":{\"much\":0.16,\"color\":\"#ffdcb4\",\"uneven\":1},\"exposure\":-0.35,\"motes\":\"embers\",\"halo\":true,\"background\":\"cavern\",\"bloom\":0.55,\"vignette\":0.45,\"tone\":\"agx\",\"grade\":\"gold\",\"camera\":{\"turn\":0,\"tilt\":2,\"lens\":70,\"fill\":0.8}}",
        "{\"light\":\"hero\",\"haze\":{\"much\":0.12,\"uneven\":0.8},\"exposure\":-0.35,\"motes\":\"dust\",\"background\":\"clouds\",\"bloom\":0.35,\"vignette\":0.35,\"tone\":\"agx\",\"grade\":\"warm\",\"camera\":{\"turn\":24,\"tilt\":0,\"lens\":60,\"fill\":0.84}}",
        "{\"light\":\"forge\",\"haze\":{\"much\":0.14,\"color\":\"#ffc8a0\",\"uneven\":0.8},\"exposure\":-0.4,\"motes\":\"sparks\",\"background\":{\"mood\":\"cavern\",\"color\":\"#ff7a2c\",\"power\":0.7},\"bloom\":0.5,\"vignette\":0.45,\"tone\":\"agx\",\"grade\":\"warm\"}",
        "{\"light\":\"moon\",\"haze\":{\"much\":0.14,\"color\":\"#cfe0ff\",\"uneven\":0.8},\"fog\":{\"much\":0.35,\"color\":\"#cfe0ff\"},\"exposure\":-0.5,\"motes\":\"dust\",\"background\":{\"mood\":\"clouds\",\"color\":\"#6f8fce\",\"dark\":\"#05070d\",\"power\":0.35},\"bloom\":0.3,\"vignette\":0.4,\"tone\":\"agx\",\"grade\":\"cold\"}",
        "{\"light\":\"crypt\",\"haze\":{\"much\":0.16,\"color\":\"#dfe8d8\",\"uneven\":0.9},\"fog\":0.3,\"exposure\":-0.4,\"motes\":\"dust\",\"background\":{\"mood\":\"hall\",\"color\":\"#8fa694\",\"dark\":\"#050706\",\"power\":0.35},\"bloom\":0.25,\"vignette\":0.5,\"tone\":\"agx\",\"grade\":\"teal\"}",
        "{\"light\":\"hero\",\"haze\":{\"much\":0.22,\"color\":\"#e8d2bc\",\"uneven\":1.1},\"exposure\":-0.4,\"motes\":[\"embers\",\"ash\"],\"background\":{\"mood\":\"clouds\",\"color\":\"#e07a3c\",\"power\":0.8},\"bloom\":0.35,\"vignette\":0.45,\"tone\":\"agx\",\"grade\":\"teal\"}"};
    if (!ONE_OF(s, "mood", name, ask_moods)) return NULL;
    for (size_t i = 0; i < COUNT(ALL); i++) if (strlen(ask_moods[i]) == name.n && !memcmp(ask_moods[i], name.p, name.n)) return ALL[i];
    return NULL;
}

/// False: there is none, or what is wrong was told.
static bool haze_of(Star *s, const Json *v, const char *what, bool low, HazeAsk *out) {
    if (star_failed(s) || v->kind == JSON_NULL) return false;
    HazeAsk or = {.much = low ? .6f : .3f, .color = v3(.97f, .97f, .98f), .ahead = low ? .35f : .55f, .uneven = low ? .9f : .35f};
    if (v->kind == JSON_TRUE || v->kind == JSON_FALSE || v->kind == JSON_NUMBER) {
        double x;
        float much = json_f64(v, &x) ? (float)x : v->kind == JSON_TRUE ? or.much : 0.f;
        if (!(much >= 0.f && much <= 1.f)) { star_fail(s, "%s goes from 0 to 1, how much of what is behind it hides, is %g", what, opts_short(much)); return false; }
        or.much = much;
        *out = or;
        return much > 0.f;
    }
    static const char *const NAMES[] = {"much", "color", "far", "ahead", "low", "uneven", "billows", "reach"};
    Opts o = opts_of(s, v, (Text){what, strlen(what)}, NAMES, COUNT(NAMES));
    const Json *far = opts_get(&o, "far");
    HazeAsk h = or;
    if (far && (far->kind == JSON_TRUE || far->kind == JSON_FALSE)) h.far = (MaybeV3){far->kind == JSON_TRUE, {{.28f, .48f, .92f}}};      // the colour of air by day
    else if ((h.far.is = opts_color(&o, "far", &h.far.at))) h.far.at = under_one(h.far.at);
    h.much = opts_part(&o, "much", or.much, 0.f, 1.f);
    if (opts_color(&o, "color", &h.color)) h.color = under_one(h.color);
    h.ahead = opts_part(&o, "ahead", or.ahead, 0.f, .9f);
    h.low = ask_part(&o, "low", 1e-4f, 1e5f);
    h.uneven = opts_part(&o, "uneven", or.uneven, 0.f, 1.5f);
    h.billows = ask_part(&o, "billows", 1e-4f, 1e5f);
    h.reach = ask_part(&o, "reach", 1e-4f, 1e6f);
    *out = h;
    return !star_failed(s) && h.much > 0.f;
}

static SmokeAsk smoke_of(Star *s, const Json *v, size_t i) {
    Text what = opts_say(s, "smoke[%zu]", i);
    SmokeAsk k = {.kind = "incense", .much = 1.f, .glow = 1.f, .seed = 1 + (uint32_t)i, .solid = true, .pace = 1.f};
    if (star_failed(s)) return k;
    if (v->kind == JSON_TEXT || v->kind == JSON_LIST) { k.from = opts_a_spot(s, v, what); return k; }
    static const char *const NAMES[] = {"from", "off", "kind", "size", "much", "color", "fire", "glow", "wind", "time", "seed", "solid"};
    Opts o = opts_of(s, v, what, NAMES, COUNT(NAMES));
    const Json *from = opts_get(&o, "from"), *c;
    if (!from) { star_fail(s, "%t needs `from`: a place, or the name of a thing, a material or a bone", what); return k; }
    k.from = opts_a_spot(s, from, opts_say(s, "%.*s `from`", (int)what.n, what.p));
    V3 off;
    if (opts_v3(&o, "off", &off)) k.from.at = k.from.of ? off : add(k.from.at, off);
    Text kind = word(&o, "kind", "incense");
    ask_one_of(s, "smoke", kind, plume_kinds, PLUME_KINDS);
    k.kind = opts_zero(s, kind);
    if (!star_failed(s) && (c = opts_get(&o, "fire"))) {
        k.burns = true;
        if (c->kind == JSON_LIST && c->n == 2 && c->list[0].kind != JSON_NUMBER) for (int j = 0; j < 2; j++) k.fire[j] = opts_a_color(s, &c->list[j], T("smoke `fire`"));
        else { V3 a = k.fire[0] = opts_a_color(s, c, T("smoke `fire` (one colour, or [hot, cool])")); k.fire[1] = v3(a.c[0] * a.c[0] * .6f, a.c[1] * a.c[1] * .6f, a.c[2] * a.c[2] * .6f); }
    }
    if (!star_failed(s) && (c = opts_get(&o, "wind"))) {
        double x;
        bool is = json_f64(c, &x);
        if (is) k.wind[0] = (float)x, k.wind[1] = 0.f;
        else is = opts_nums(c, k.wind, 2);
        if (!is || !(fabsf(k.wind[0]) <= 1.f && fabsf(k.wind[1]) <= 1.f)) star_fail(s, "%t `wind` is how hard it blows along X, or [x, y], each from -1 to 1, not %t", what, opts_json(s, c));
    }
    k.size = ask_part(&o, "size", 1e-4f, 1e5f);
    k.much = opts_part(&o, "much", 1.f, .01f, 50.f);
    if ((k.color.is = opts_color(&o, "color", &k.color.at))) k.color.at = under_one(k.color.at);
    k.glow = opts_part(&o, "glow", 1.f, 0.f, 100.f);
    k.time = ask_part(&o, "time", 0.f, 60.f);
    k.seed = (uint32_t)opts_part(&o, "seed", 1.f + (float)i, 0.f, 1e6f);
    k.solid = opts_flag(&o, "solid", true);
    return k;
}

static MotesAsk motes_of(Star *s, const Json *v, size_t i) {
    MotesAsk k = {.kind = "embers"};
    static const char *const NAMES[] = {"kind", "many", "size", "color", "glow", "blur", "seed"};
    static const Json nothing = {.kind = JSON_NULL};
    Opts o = opts_of(s, v->kind == JSON_TEXT || v->kind == JSON_TRUE ? &nothing : v, T("motes"), NAMES, COUNT(NAMES));
    Text kind = v->kind == JSON_TEXT ? (Text){v->text, v->n} : word(&o, "kind", "embers");
    if (!ONE_OF(s, "motes", kind, MOTES)) return k;
    k.kind = opts_zero(s, kind);
    float many = !strcmp(k.kind, "embers") ? 110.f : !strcmp(k.kind, "sparks") ? 90.f : !strcmp(k.kind, "dust") ? 240.f : !strcmp(k.kind, "ash") ? 120.f : 420.f;
    k.many = (uint32_t)opts_part(&o, "many", many, 0.f, 20000.f);
    k.size = opts_part(&o, "size", 1.f, .01f, 100.f);
    k.color.is = opts_color(&o, "color", &k.color.at);
    k.glow = opts_part(&o, "glow", 1.f, 0.f, 100.f);
    k.blur = opts_part(&o, "blur", 1.f, 0.f, 20.f);
    k.seed = (uint32_t)opts_part(&o, "seed", 1.f + (float)i, 0.f, 1e6f);
    return k;
}

/// How many there are of what may be one or a list of them: a list of three numbers is a place and not three of them.
static const Json *all_of(const Json *v, size_t *n) {
    *n = 0;
    if (!v || v->kind == JSON_FALSE) return NULL;
    bool many = v->kind == JSON_LIST && !v->n;
    if (v->kind == JSON_LIST) for (size_t i = 0; i < v->n; i++) many |= v->list[i].kind != JSON_NUMBER;
    *n = many ? v->n : 1;
    return many ? v->list : v;
}

bool ask_behind(Star *s, const Json *v, Behind *out) {
    if (star_failed(s)) return false;
    static const char *const NAMES[] = {"mood", "color", "dark", "power", "at", "seed"};
    static const Json nothing = {.kind = JSON_NULL};
    Text named = {NULL, 0};
    if (v->kind == JSON_TEXT) for (size_t i = 0; i < COUNT(BEHINDS); i++) if (json_is(v, BEHINDS[i])) named = (Text){v->text, v->n};
    if (!named.p && v->kind != JSON_OBJECT) return false;
    Opts o = opts_of(s, named.p ? &nothing : v, T("background"), NAMES, COUNT(NAMES));
    Text mood = named.p ? named : word(&o, "mood", "glow");
    if (!ONE_OF(s, "background", mood, BEHINDS)) return false;
    Behind b = {.mood = opts_zero(s, mood), .color = v3(1.f, .62f, .33f), .dark = v3(.012f, .009f, .008f)};
    opts_color(&o, "color", &b.color);
    opts_color(&o, "dark", &b.dark);
    b.power = opts_part(&o, "power", 1.f, 0.f, 100.f);
    b.seed = (uint32_t)opts_part(&o, "seed", 1.f, 0.f, 1e6f);
    const Json *at = opts_get(&o, "at");
    if (at && !star_failed(s) && !(b.placed = opts_nums(at, b.at, 2))) star_fail(s, "background `at` is where it is brightest, [across, down] from 0 to 1, not %t", opts_json(s, at));
    *out = b;
    return !star_failed(s);
}

static Grade grade_of(Star *s, const Json *v) {
    Grade g = {0.f, 0.f, 1.f, {{1.f, 1.f, 1.f}}, {{1.f, 1.f, 1.f}}, 0.f};
    if (star_failed(s)) return g;
    if (v->kind == JSON_TEXT) {
        if (!ONE_OF(s, "grade", ((Text){v->text, v->n}), GRADES)) return g;
        if (json_is(v, "warm")) g.warm = .25f, g.contrast = .12f, g.colour = 1.05f;
        else if (json_is(v, "cold")) g.warm = -.3f, g.contrast = .12f, g.colour = .92f;
        // Lights go to gold, shadows to a brown black.
        else if (json_is(v, "gold")) { g.warm = .18f; g.contrast = .2f; g.colour = 1.06f; g.shadows = v3(1.06f, .98f, .9f); g.lights = v3(1.04f, 1.f, .9f); }
        else if (json_is(v, "noir")) g.contrast = .35f, g.colour = .08f;
        else { g.warm = .05f; g.contrast = .18f; g.colour = 1.f; g.shadows = v3(.88f, 1.03f, 1.12f); g.lights = v3(1.06f, 1.f, .92f); }
        return g;
    }
    static const char *const NAMES[] = {"warm", "contrast", "colour", "color", "shadows", "lights", "local"};
    Opts o = opts_of(s, v, T("grade"), NAMES, COUNT(NAMES));
    g.warm = opts_part(&o, "warm", 0.f, -1.f, 1.f);
    g.contrast = opts_part(&o, "contrast", 0.f, -1.f, 1.f);
    g.colour = opts_part(&o, "colour", opts_part(&o, "color", 1.f, 0.f, 3.f), 0.f, 3.f);
    opts_color(&o, "shadows", &g.shadows);
    opts_color(&o, "lights", &g.lights);
    g.local = opts_part(&o, "local", 0.f, 0.f, 1.f);
    return g;
}

/// One that is a word or true alone has it as its option `key`.
static Opts worded(Star *s, const Json *v, const char *what, const char *key, const char *const *names, size_t n, Text *said) {
    static const Json nothing = {.kind = JSON_NULL};
    Opts o = opts_of(s, v->kind == JSON_TEXT || v->kind == JSON_TRUE ? &nothing : v, (Text){what, strlen(what)}, names, n);
    if (v->kind == JSON_TEXT) *said = (Text){v->text, v->n};
    else opts_text(&o, key, said);
    return o;
}
Gobo ask_gobo(const Opts *o, Text said, Gobo or) {
    if (!said.p || star_failed(o->s)) return or;
    int g = light_gobo(opts_zero(o->s, said));
    if (g >= 0) return (Gobo)g;
    star_fail(o->s, "gobo is what the light shines through, none, window, slats, leaves, rays, not %q", said);
    return or;
}

void ask_mood(const Opts *o, Mood *m) {
    Star *s = o->s;
    const Json *v = opts_get(o, "halo");
    if (v && v->kind != JSON_FALSE) {
        static const char *const NAMES[] = {"at", "r", "width", "color", "power", "style"};
        Text style = T("ring");
        Opts h = worded(s, v, "halo", "style", NAMES, COUNT(NAMES), &style);
        ONE_OF(s, "halo", style, HALOS);
        HaloAsk a = {.style = opts_zero(s, style), .color = v3(1.f, .78f, .42f)};
        const Json *at = opts_get(&h, "at");
        if (at) a.placed = true, a.at = opts_a_spot(s, at, T("halo `at`"));
        a.r = ask_part(&h, "r", 1e-5f, 1e5f);
        if (!star_failed(s)) {
            a.width = opts_part(&h, "width", 1.f, .05f, 20.f);
            if (star_failed(s)) { Text why = star_wrong(s)->why; star_forgive(s); star_fail(s, "%t: it is times the usual, 1, not metres", why); }
        }
        opts_color(&h, "color", &a.color);
        a.power = opts_part(&h, "power", 1.f, 0.f, 1000.f);
        m->has_halo = true; m->halo = a;
    }
    v = opts_get(o, "rays");
    if (v && v->kind != JSON_FALSE) {
        static const char *const NAMES[] = {"from", "to", "angle", "gobo", "color", "power"};
        Text gobo = {NULL, 0};
        static const Json nothing = {.kind = JSON_NULL};
        Opts h = opts_of(s, v->kind == JSON_TEXT || v->kind == JSON_TRUE ? &nothing : v, T("rays"), NAMES, COUNT(NAMES));
        RaysAsk a = {.color = v3(1.f, .84f, .62f)};
        a.from.is = opts_v3(&h, "from", &a.from.at);
        a.to.is = opts_v3(&h, "to", &a.to.at);
        a.angle = opts_part(&h, "angle", 32.f, 1.f, 170.f);
        if (v->kind == JSON_TEXT) gobo = (Text){v->text, v->n}; else opts_text(&h, "gobo", &gobo);
        a.gobo = ask_gobo(&h, gobo, GOBO_RAYS);
        opts_color(&h, "color", &a.color);
        a.power = opts_part(&h, "power", 1.f, 0.f, 1000.f);
        m->has_rays = true; m->rays = a;
    }
    size_t n;
    const Json *p = all_of(opts_get(o, "smoke"), &n);
    for (size_t i = 0; i < n && !star_failed(s); i++) { SmokeAsk k = smoke_of(s, &p[i], i); PUSH(s->mem, m->smoke, k); }
    if (m->smoke.n > 8) star_fail(s, "smoke is a list of up to 8, not %i", (int64_t)m->smoke.n);
    // Beams are seen by what hangs in them.
    static const Json some = {.kind = JSON_NUMBER, .n = 4, .text = "0.18"};
    v = opts_get(o, "haze");
    if (!v && m->has_rays) v = &some;
    m->has_haze = v && haze_of(s, v, "haze", false, &m->haze);
    v = opts_get(o, "fog");
    m->has_fog = v && haze_of(s, v, "fog", true, &m->fog);
    p = all_of(opts_get(o, "motes"), &n);
    for (size_t i = 0; i < n && !star_failed(s); i++) { MotesAsk k = motes_of(s, &p[i], i); PUSH(s->mem, m->motes, k); }
    v = opts_get(o, "background");
    m->has_behind = v && ask_behind(s, v, &m->behind);
    m->vignette = opts_part(o, "vignette", 0.f, 0.f, 1.f);
    v = opts_get(o, "grade");
    if (v) m->has_grade = true, m->grade = grade_of(s, v);
}

// ------------------------------------------------------------------ a sky
static AirAsk air_named(Star *s, Text name) {
    AirAsk a = {0};
    if (ONE_OF(s, "air", name, ask_airs)) sky_air(opts_zero(s, name), &a);
    return a;
}
static bool air_of(Star *s, const Json *v, const char *own, AirAsk *out) {
    AirAsk k = {0};
    if (star_failed(s) || (v && v->kind == JSON_FALSE)) return false;
    if (!v || v->kind == JSON_TRUE) sky_air(own, &k);
    else if (v->kind == JSON_TEXT) k = air_named(s, (Text){v->text, v->n});
    else if (v->kind == JSON_NUMBER) {
        double x;
        if (!json_f64(v, &x) || !(x > 0.)) star_fail(s, "sky `air` is metres till two thirds of a thing are hidden, above 0");
        else { sky_air("clear", &k); k.far = (float)x; }
    } else {
        static const char *const NAMES[] = {"like", "far", "mist", "thick", "level", "flat", "uneven", "billows", "color", "rays"};
        Opts o = opts_of(s, v, T("sky `air`"), NAMES, COUNT(NAMES));
        Text like;
        if (opts_text(&o, "like", &like)) k = air_named(s, like); else sky_air(own, &k);
        k.far = opts_part(&o, "far", k.far, 1.f, 1e6f);
        k.mist = opts_part(&o, "mist", k.mist, 0.f, 1e4f);
        k.thick = opts_part(&o, "thick", k.thick, .1f, 1e6f);
        k.level = (MaybeF){opts_get(&o, "level") != NULL, opts_num(&o, "level", 0.f)};
        k.flat = opts_part(&o, "flat", k.flat, 0.f, 1.f);
        k.uneven = opts_part(&o, "uneven", k.uneven, 0.f, 1.f);
        k.billows = ask_part(&o, "billows", .01f, 1e5f);
        k.color.is = opts_color(&o, "color", &k.color.at);
        k.rays = opts_part(&o, "rays", k.rays, 0.f, 1.f);
    }
    *out = k;
    return true;
}
bool ask_sky(Star *s, const Json *v, SkyAsk *out) {
    static const char *const NAMES[] = {"kind", "sun", "clouds", "size", "high", "seed", "wind", "warm", "power", "stars", "hazy", "air", "ahead", "hold", "ranges"};
    static const Json nothing = {.kind = JSON_NULL};
    if (star_failed(s)) return false;
    Opts o = opts_of(s, v->kind == JSON_TEXT ? &nothing : v, T("sky"), NAMES, COUNT(NAMES));
    Text name = v->kind == JSON_TEXT ? (Text){v->text, v->n} : word(&o, "kind", "cumulus");
    if (!ONE_OF(s, "sky", name, ask_skies)) return false;
    SkyAsk a = {.kind = opts_zero(s, name)};
    SkyKind k;
    sky_kind(a.kind, &k);
    a.sun[0] = k.sun[0]; a.sun[1] = k.sun[1];
    const Json *sun = opts_get(&o, "sun");
    if (sun && !(opts_nums(sun, a.sun, 2) && a.sun[1] >= -90.f && a.sun[1] <= 90.f)) star_fail(s, "sky `sun` is (turn, height) in degrees: how far to the right of straight ahead, and how high over the horizon (90 overhead), not %t", opts_json(s, sun));
    a.clouds = opts_part(&o, "clouds", .5f, 0.f, 1.f);
    a.size = opts_part(&o, "size", 1.f, .05f, 20.f);
    a.high = ask_part(&o, "high", 50.f, 15000.f);
    a.seed = (uint32_t)opts_part(&o, "seed", 1.f, 0.f, 4e9f);
    a.wind = opts_num(&o, "wind", 65.f);
    a.warm = opts_part(&o, "warm", 0.f, -1.f, 1.f);
    a.power = opts_part(&o, "power", 1.f, 0.f, 1000.f);
    a.stars = opts_part(&o, "stars", !strcmp(a.kind, "night") ? 1.f : !strcmp(a.kind, "dawn") ? .4f : 0.f, 0.f, 1.f);
    a.hazy = opts_part(&o, "hazy", 1.f, 0.f, 4.f);
    a.aired = air_of(s, opts_get(&o, "air"), k.air, &a.air);
    a.ahead = opts_num(&o, "ahead", 0.f);
    a.hold = opts_flag(&o, "hold", false);
    a.ranges = opts_part(&o, "ranges", 0.f, 0.f, 3.f);
    *out = a;
    return !star_failed(s);
}
