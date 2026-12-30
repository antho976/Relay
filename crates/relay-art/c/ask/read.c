// The options of a picture, read. See ask.h.
#include "ask/in.h"
#include "sheet2d/deck.h"

const char *const ask_presets[] = {"studio", "product", "icon", "day", "sunset", "night", "soft", "hero", "forge", "moon", "crypt", "even", "none"};
static const char *const TOP[] = {
    "of", "mats", "light", "lights", "sky", "env", "camera", "size", "sizes", "crop", "zoom", "beside", "floor", "background", "exposure", "meter", "tone", "bloom", "samples", "noise", "seconds", "seed", "denoise", "caustics", "depth", "exact", "gpu", "glow", "relief", "bits", "sheet", "video", "out",
    "mood", "haze", "fog", "smoke", "motes", "halo", "rays", "vignette", "grade", "draft", "cut", "shutter", "effects"};
static const Json NOTHING = {.kind = JSON_NULL};

static const char *word(const Opts *o, const char *k) { Text t; return opts_text(o, k, &t) ? opts_zero(o->s, t) : NULL; }
static bool said(const Opts *o, const char *k) { return opts_get(o, k) != NULL; }
static MaybeV3 color(const Opts *o, const char *k) { MaybeV3 c = {0}; c.is = opts_color(o, k, &c.at); return c; }
static MaybeOn flag(const Opts *o, const char *k) { bool is = said(o, k); return (MaybeOn){is, is && opts_flag(o, k, false)}; }
static bool boolean(const Json *v) { return v->kind == JSON_TRUE || v->kind == JSON_FALSE; }
static Text shown(Star *s, const Json *v) { return opts_json(s, v); }
static bool ends(const char *t, const char *end) { size_t n = strlen(t), k = strlen(end); return n >= k && !strcmp(t + n - k, end); }
bool ask_film(const char *out) { return ends(out, ".mp4") || ends(out, ".webm"); }

// ------------------------------------------------------------------ the parts of an ask
static MaybeF part(const Opts *o, const char *k) { return ask_part(o, k, 0.f, 1.f); }
static MaybeF any(const Opts *o, const char *k) { return ask_part(o, k, 0.f, 3.40282347e38f); }
MatAsk ask_mat(Star *s, const Json *v, Text what) {
    static const char *const NAMES[] = {"like", "color", "rough", "metal", "coat", "coat_rough", "glass", "ior", "depth", "thin", "emit", "power", "glow", "soft", "sheer", "sheen", "shine", "alpha", "wear", "dirt", "color_map", "normal_map", "orm_map", "emit_map", "tile", "uvscale"};
    MatAsk m = {0};
    if (star_failed(s)) return m;
    // A colour alone, or the name of a stuff there is.
    if (v->kind == JSON_TEXT) {
        Text t = {v->text, v->n};
        if (!(m.color.is = opts_hex(t, &m.color.at))) m.like = opts_zero(s, t);
        return m;
    }
    Opts o = opts_of(s, v, what, NAMES, COUNT(NAMES));
    m.like = word(&o, "like");
    m.color = color(&o, "color");
    m.rough = part(&o, "rough");
    m.metal = part(&o, "metal");
    m.coat = part(&o, "coat");
    m.coat_rough = part(&o, "coat_rough");
    const Json *g = opts_get(&o, "glass");
    m.glass = g && boolean(g) ? (MaybeF){true, g->kind == JSON_TRUE ? 1.f : 0.f} : part(&o, "glass");
    m.ior = ask_part(&o, "ior", 1.f, 4.f);
    m.depth = any(&o, "depth");
    m.thin = flag(&o, "thin");
    MaybeV3 emit = color(&o, "emit"), glow = color(&o, "glow");
    m.emit = emit.is ? emit : glow;
    m.sheer = part(&o, "sheer");
    m.sheen = part(&o, "sheen");
    m.power = any(&o, "power");
    m.soft = any(&o, "soft");
    m.shine = any(&o, "shine");
    m.alpha = part(&o, "alpha");
    m.wear = color(&o, "wear");
    m.dirt = color(&o, "dirt");
    static const char *const MAPS[] = {"color_map", "normal_map", "orm_map", "emit_map"};
    for (int i = 0; i < 4; i++) m.maps[i] = word(&o, MAPS[i]);
    m.tile = word(&o, "tile");
    m.uvscale = any(&o, "uvscale");
    return m;
}
static NamedMats mats(Star *s, const Json *v, Text what) {
    NamedMats out = {0};
    if (!v || star_failed(s)) return out;
    if (v->kind != JSON_OBJECT) { star_fail(s, "%t is a dict of material names (or \"*\" for all) and what they are, not %t", what, shown(s, v)); return out; }
    for (size_t i = 0; i < v->n && !star_failed(s); i++) {
        Text k = {v->pairs[i].key, v->pairs[i].len}, q = opts_quoted(s, k);
        NamedMat m = {opts_zero(s, k), ask_mat(s, &v->pairs[i].is, opts_say(s, "%.*s[%.*s]", (int)what.n, what.p, (int)q.n, q.p))};
        PUSH(s->mem, out, m);
    }
    return out;
}

static void cut(Star *s, const Json *v, Ask *a) {
    double z;
    a->cut_color = v3(.035f, .037f, .042f);
    if (!v || v->kind == JSON_NULL || star_failed(s)) return;
    if (json_f64(v, &z)) { a->cut = (MaybeF){true, (float)z}; return; }
    static const char *const NAMES[] = {"at", "color"};
    Opts o = opts_of(s, v, T("cut"), NAMES, COUNT(NAMES));
    const Json *at = opts_get(&o, "at");
    if (star_failed(s)) return;
    if (!at || !json_f64(at, &z)) { star_fail(s, "`cut` is a height in metres above which all is taken off, cut=1.2, or {at, color}, not %t", shown(s, v)); return; }
    a->cut = (MaybeF){true, (float)z};
    opts_color(&o, "color", &a->cut_color);
}
static Without without(Star *s, const Json *v, Text what) {
    Without out = {.is = v && v->kind != JSON_NULL};
    for (size_t i = 0; out.is && i < (v->kind == JSON_LIST ? v->n : 1); i++) {
        const Json *c = v->kind == JSON_LIST ? &v->list[i] : v;
        if (c->kind != JSON_TEXT) { star_fail(s, "%t `without` is a list of what a figure has on, as [\"Coat\", \"Boots\"], not %t", what, shown(s, v)); break; }
        PUSH(s->mem, out.names, opts_zero(s, (Text){c->text, c->n}));
    }
    return out;
}
ThingAsk ask_plain(const char *of) { return (ThingAsk){.of = of, .scale = 1.f, .seen = true, .scene = true}; }
static ThingAsk thing(Star *s, const Json *v, size_t i) {
    static const char *const NAMES[] = {"of", "at", "rot", "yaw", "scale", "clip", "time", "mats", "seen", "cards", "figure", "speed", "spin", "rest", "scene", "without"};
    if (v->kind == JSON_TEXT) return ask_plain(opts_zero(s, (Text){v->text, v->n}));
    ThingAsk t = ask_plain(NULL);
    Text what = opts_say(s, "of[%zu]", i);
    Opts o = opts_of(s, v, what, NAMES, COUNT(NAMES));
    if (said(&o, "yaw") && said(&o, "rot")) star_fail(s, "%t has both `yaw` and `rot`: yaw=30 is rot=[0, 0, 30]", what);
    t.of = word(&o, "of");
    if (!t.of) { star_fail(s, "%t needs `of`: the name of an asset or a figure of the recipe, or a file's path%s", what, said(&o, "figure") ? " (`figure` only says which one of a file that holds several)" : ""); return t; }
    opts_v3(&o, "at", &t.at);
    if (!opts_v3(&o, "rot", &t.rot)) t.rot = v3(0.f, 0.f, opts_num(&o, "yaw", 0.f));
    t.scale = opts_part(&o, "scale", 1.f, 1e-6f, 1e6f);
    t.clip = word(&o, "clip");
    t.time = opts_num(&o, "time", 0.f);
    t.mats = mats(s, opts_get(&o, "mats"), opts_say(s, "of[%zu] `mats`", i));
    t.seen = opts_flag(&o, "seen", true);
    t.rest = opts_flag(&o, "rest", false);
    t.scene = opts_flag(&o, "scene", true);
    t.cards = flag(&o, "cards");
    t.figure = word(&o, "figure");
    t.without = without(s, opts_get(&o, "without"), what);
    opts_v3(&o, "speed", &t.speed);
    opts_v3(&o, "spin", &t.spin);
    return t;
}

/// Whether an object has such a key at all, one that is null too.
static bool has(const Json *v, const char *k) {
    if (v->kind == JSON_OBJECT) for (size_t i = 0; i < v->n; i++) if (v->pairs[i].len == strlen(k) && !memcmp(v->pairs[i].key, k, v->pairs[i].len)) return true;
    return false;
}
static LightAsk light(Star *s, const Json *v, size_t i) {
    static const char *const KINDS[] = {"area", "ball", "spot", "sun"};
    static const char *const AREA[] = {"area", "to", "size", "round", "power", "color", "seen"}, *const BALL[] = {"ball", "r", "power", "color", "seen"},
        *const SPOT_[] = {"spot", "to", "r", "angle", "soft", "gobo", "power", "color", "seen"}, *const SUN[] = {"sun", "angle", "power", "color", "seen"};
    static const struct { const char *const *p; size_t n; } NAMES[] = {{AREA, COUNT(AREA)}, {BALL, COUNT(BALL)}, {SPOT_, COUNT(SPOT_)}, {SUN, COUNT(SUN)}};
    LightAsk l = {0};
    Text what = opts_say(s, "lights[%zu]", i);
    size_t k = 0;
    while (k < 4 && !has(v, KINDS[k])) k++;
    if (k == 4) { star_fail(s, "%t is one of {\"area\": at}, {\"ball\": at}, {\"spot\": at}, {\"sun\": way}, with its options, not %t", what, shown(s, v)); return l; }
    Opts o = opts_of(s, v, what, NAMES[k].p, NAMES[k].n);
    l.kind = (LightAskKind)k;
    if (!opts_v3(&o, KINDS[k], &l.at)) star_fail(s, "%t `%s` should be three numbers", what, KINDS[k]);
    V3 tint = v3(1.f, 1.f, 1.f);
    opts_color(&o, "color", &tint);
    l.seen = opts_flag(&o, "seen", false);
    if (k == ASK_AREA) {
        const Json *size = opts_get(&o, "size");
        double x;
        l.size[0] = l.size[1] = 1.f;
        if (size && !star_failed(s)) {
            bool is = json_f64(size, &x);
            if (is) l.size[0] = l.size[1] = (float)x; else is = opts_nums(size, l.size, 2);
            if (!is || !(l.size[0] > 0.f && l.size[1] > 0.f)) star_fail(s, "%t `size` is a width, or [width, height], not %t", what, shown(s, size));
        }
        l.to.is = opts_v3(&o, "to", &l.to.at);
        l.round = opts_flag(&o, "round", false);
    } else if (k == ASK_BALL) l.r = opts_part(&o, "r", .1f, 1e-5f, 3.40282347e38f);
    else if (k == ASK_SPOT) {
        l.to.is = opts_v3(&o, "to", &l.to.at);
        l.r = opts_part(&o, "r", .05f, 1e-5f, 3.40282347e38f);
        l.angle = opts_part(&o, "angle", 45.f, 1.f, 179.f);
        l.soft = opts_part(&o, "soft", .3f, 0.f, 1.f);
        Text g = {NULL, 0};
        opts_text(&o, "gobo", &g);
        l.gobo = ask_gobo(&o, g, GOBO_NONE);
    } else l.angle = opts_part(&o, "angle", .53f, .1f, 90.f);
    l.watts = mul(tint, opts_part(&o, "power", k == ASK_SUN ? 3.f : 100.f, 0.f, 3.40282347e38f));
    return l;
}

// ------------------------------------------------------------------ the camera
/// A place, or a name that is looked up once the picture's things stand.
static void place_of(const Opts *o, const char *k, Text what, MaybeV3 *at, bool *named, MoodSpot *name) {
    const Json *v = opts_get(o, k);
    if (!v || star_failed(o->s)) return;
    MoodSpot p = opts_a_spot(o->s, v, opts_say(o->s, "%.*s `%s`", (int)what.n, what.p, k));
    if (p.of) *named = true, *name = p; else *at = (MaybeV3){true, p.at};
}
bool ask_view(Star *s, const Json *v, Text what, EyeAsk *out) {
    EyeAsk e = {.view = eye_view()};
    View *w = &e.view;
    *out = e;
    if (star_failed(s)) return false;
    if (v->kind == JSON_TEXT) {
        bool front = json_is(v, "front"), side = json_is(v, "side"), back = json_is(v, "back"), top = json_is(v, "top");
        if (!front && !side && !back && !top) { star_fail(s, "%t is front, side, back, top, \"photo:<name>\" (one that match keeps), or a dict, not %q", what, (Text){v->text, v->n}); return false; }
        w->turn = side ? 90.f : back ? 180.f : 0.f; w->tilt = top ? 90.f : 0.f; w->flat = true;
        *out = e;
        return true;
    }
    static const char *const NAMES[] = {"turn", "tilt", "roll", "from", "to", "on", "near", "lens", "flat", "across", "fill", "fstop", "focus", "spin", "pan", "speed"};
    Opts o = opts_of(s, v, what, NAMES, COUNT(NAMES));
    for (int i = 0; i < 2; i++) {
        const char *k = i ? "to" : "from";
        const Json *p = opts_get(&o, k);
        if (p && p->kind == JSON_LIST && p->n == 2) star_fail(s, "%t `%s` is (x, y), which stands on the ground of a place(); this picture has none under it: say (x, y, z)", what, k);
    }
    w->from.is = opts_v3(&o, "from", &w->from.at);
    place_of(&o, "to", what, &w->to, &e.named[0], &e.to[0]);
    place_of(&o, "focus", what, &w->focus, &e.named[1], &e.to[1]);
    const Json *on = opts_get(&o, "on"), *pan = opts_get(&o, "pan");
    if (on) e.on_said = true, e.on = opts_a_spot(s, on, opts_say(s, "%.*s `on`", (int)what.n, what.p));
    if (!on && said(&o, "near")) star_fail(s, "%t `near` is how many metres round `on` are shown: say camera={\"on\": \"head\", \"near\": .25}", what);
    if (on && (said(&o, "to") || said(&o, "across"))) star_fail(s, "%t has `on` and `to` or `across`: `on` says what is looked at and fits it already", what);
    if (w->from.is && (said(&o, "turn") || said(&o, "tilt"))) star_fail(s, "%t has `from` and `turn` or `tilt`: a place says where it looks from already", what);
    w->across = ask_part(&o, "across", 1e-6f, 1e6f);
    w->tilt = opts_part(&o, "tilt", w->tilt, -90.f, 90.f);
    // Straight down is a map: its top is away from the front, unless it is said to be turned.
    w->turn = opts_num(&o, "turn", fabsf(w->tilt) == 90.f ? 0.f : w->turn);
    w->roll = opts_num(&o, "roll", 0.f);
    w->lens = opts_part(&o, "lens", w->lens, 8.f, 2000.f);
    w->flat = opts_flag(&o, "flat", w->across.is);
    w->fill = opts_part(&o, "fill", w->fill, .05f, 1.f);
    w->fstop = ask_part(&o, "fstop", .1f, 100.f);
    e.near = ask_part(&o, "near", 1e-5f, 1e5f);
    w->spin = opts_num(&o, "spin", 0.f);
    if (pan && !star_failed(s) && !opts_nums(pan, w->pan, 2)) star_fail(s, "%t `pan` is [right, up] in degrees a second, not %t", what, shown(s, pan));
    opts_v3(&o, "speed", &w->speed);
    *out = e;
    return !star_failed(s);
}
/// Several cameras: each a word or a dict as one alone is, with a `name` its picture bears.
static void cameras(Star *s, const Json *v, EyeAsks *out) {
    if (star_failed(s) || !v || v->kind != JSON_LIST) return;
    if (!v->n || v->n > 12) { star_fail(s, "camera is a list of %i; 1 to 12 pictures are taken of one scene", (int64_t)v->n); return; }
    for (size_t i = 0; i < v->n && !star_failed(s); i++) {
        Json one = v->list[i];
        Text name = one.kind == JSON_TEXT ? (Text){one.text, one.n} : opts_say(s, "%zu", i + 1);
        for (size_t k = 0; one.kind == JSON_OBJECT && k < one.n; k++) {
            if (one.pairs[k].len != 4 || memcmp(one.pairs[k].key, "name", 4)) continue;
            const Json *n = &one.pairs[k].is;
            name = n->kind == JSON_TEXT ? (Text){n->text, n->n} : (Text){"", 0};
            if (!star_plain_name(name, "_-")) { star_fail(s, "camera[%i] `name` is a word its picture bears, such as \"face\", not %t", (int64_t)i, shown(s, n)); return; }
            // The last takes the place of the one that is taken out, as the Rust's map has it.
            JsonPair *p = star_room(s, one.n * sizeof *p);
            copy(p, one.pairs, one.n * sizeof *p);
            p[k] = p[one.n - 1];
            one.n--; one.log = 0; one.pairs = p;
            break;
        }
        EyeAsk e;
        const char *is = opts_zero(s, name);
        for (size_t k = 0; k < out->n; k++) if (!strcmp(out->p[k].name, is)) star_fail(s, "two cameras are named %q", name);
        ask_view(s, &one, opts_say(s, "camera[%zu]", i), &e);
        e.name = is;
        PUSH(s->mem, *out, e);
    }
}

// ------------------------------------------------------------------ all the rest
static EnvAsk world(Star *s, const Json *v) {
    EnvAsk e = {.power = 1.f};
    if (star_failed(s)) return e;
    if (v->kind == JSON_TEXT) {
        Text t = {v->text, v->n};
        if (opts_hex(t, &e.even)) return e;
        const char *low = opts_zero(s, star_lower(s, t));
        if (ends(low, ".hdr") || ends(low, ".exr")) { e.kind = ENV_FILE; e.path = opts_zero(s, t); return e; }
        star_fail(s, "env is a colour, a .hdr or .exr file, or a dict of top, horizon, ground, not %q", t);
        return e;
    }
    if (v->kind == JSON_LIST) { e.even = opts_a_color(s, v, T("env")); return e; }
    static const char *const NAMES[] = {"file", "top", "horizon", "ground", "fall", "windows", "turn", "power"}, *const WINDOW[] = {"way", "full", "end", "color", "power"};
    Opts o = opts_of(s, v, T("env"), NAMES, COUNT(NAMES));
    e.turn = opts_num(&o, "turn", 0.f);
    e.power = opts_part(&o, "power", 1.f, 0.f, 3.40282347e38f);
    Text file;
    if (opts_text(&o, "file", &file)) {
        Json name = {.kind = JSON_TEXT, .n = file.n, .text = file.p};
        EnvAsk f = world(s, &name);
        if (f.kind != ENV_FILE) star_fail(s, "env `file` is a .hdr or an .exr");
        f.turn = e.turn; f.power = e.power;
        return f;
    }
    e.kind = ENV_SKY;
    MaybeV3 top = color(&o, "top"), first = color(&o, "horizon"), ground;
    e.sky.top = top.is ? top.at : first.is ? first.at : v3(0.f, 0.f, 0.f);
    e.sky.horizon = first.is ? first.at : e.sky.top;
    const Json *all = opts_get(&o, "windows");
    for (size_t i = 0; all && all->kind == JSON_LIST && i < all->n && !star_failed(s); i++) {
        Text what = opts_say(s, "env `windows`[%zu]", i);
        Opts w = opts_of(s, &all->list[i], what, WINDOW, COUNT(WINDOW));
        Window x = {0};
        if (!opts_v3(&w, "way", &x.way)) star_fail(s, "%t needs `way`: the way it is from the subject", what);
        x.full = opts_part(&w, "full", 10.f, 0.f, 180.f);
        x.end = opts_part(&w, "end", x.full + 15.f, .1f, 180.f);
        V3 c = v3(1.f, 1.f, 1.f);
        opts_color(&w, "color", &c);
        x.glow = mul(c, opts_part(&w, "power", 1.f, 0.f, 3.40282347e38f));
        PUSH(s->mem, e.sky.windows, x);
    }
    ground = color(&o, "ground");
    e.sky.ground = ground.is ? ground.at : mul(e.sky.horizon, .5f);
    e.sky.fall = opts_part(&o, "fall", .5f, .05f, 4.f);
    return e;
}
/// `n`: pixels across and down, as they were said.
static void pixels(Star *s, const float n[2], uint32_t out[2]) {
    if (star_failed(s)) return;
    if (!(n[0] >= 8.f && n[0] <= 8192.f && n[1] >= 8.f && n[1] <= 8192.f) || n[0] * n[1] > 40e6f) { star_fail(s, "size goes from 8 to 8192 a side and 40 million pixels in all, is %g by %g", opts_short(n[0]), opts_short(n[1])); return; }
    out[0] = (uint32_t)n[0]; out[1] = (uint32_t)n[1];
}
/// The part that `crop` says, `zoom` times as fine: the whole picture's pixels, the part in shares of it, and the part's pixels.
static void cropped(const Opts *o, Ask *a) {
    Star *s = o->s;
    const Json *v = opts_get(o, "crop");
    if (star_failed(s)) return;
    for (int k = 0; k < 2; k++) a->whole[k] = (float)a->size[k], a->part[k] = 0.f, a->part[k + 2] = 1.f;
    if (!v) { if (said(o, "zoom")) star_fail(s, "zoom is how many times finer `crop` is drawn: say crop=[left, top, wide, high] too"); return; }
    float c[4], k[2] = {1.f, 1.f};
    if (!opts_nums(v, c, 4)) { star_fail(s, "crop is [left, top, wide, high] in pixels of size, or in shares of it, not %t", shown(s, v)); return; }
    if (!(fabsf(c[0]) <= 1.f && fabsf(c[1]) <= 1.f && fabsf(c[2]) <= 1.f && fabsf(c[3]) <= 1.f)) k[0] = a->whole[0], k[1] = a->whole[1];
    float p[4] = {c[0] / k[0], c[1] / k[1], (c[0] + c[2]) / k[0], (c[1] + c[3]) / k[1]};
    bool in = !(c[2] <= 0.f || c[3] <= 0.f);
    for (int i = 0; i < 4; i++) { p[i] = roundf(p[i] * 1e5f) / 1e5f; in &= p[i] >= 0.f && p[i] <= 1.f; a->part[i] = p[i]; }
    if (!in) { star_fail(s, "crop %t is not inside the picture, which is %i by %i: [left, top, wide, high]", shown(s, v), (int64_t)a->size[0], (int64_t)a->size[1]); return; }
    float zoom = opts_part(o, "zoom", 1.f, .1f, 32.f);
    if (star_failed(s)) return;
    a->whole[0] *= zoom; a->whole[1] *= zoom;
    float to[2] = {mostf(roundf(a->whole[0] * (p[2] - p[0])), 1.f), mostf(roundf(a->whole[1] * (p[3] - p[1])), 1.f)};
    pixels(s, to, a->size);
    if (star_failed(s)) star_fail_in(s, "crop at this zoom: ");
}
static void sheet(Star *s, const Json *v, Ask *a) {
    static const char *const NAMES[] = {"turns", "frames", "times", "clip", "cols", "gap"};
    SheetAsk h = {0};
    Opts o = opts_of(s, v, T("sheet"), NAMES, COUNT(NAMES));
    const Json *t = opts_get(&o, "turns");
    uint64_t n;
    double x;
    if (star_failed(s)) return;
    if (!t) PUSH(s->mem, h.turns, 0.f);
    else if (t->kind == JSON_LIST) {
        for (size_t i = 0; i < t->n; i++) { if (!json_f64(&t->list[i], &x)) { star_fail(s, "sheet `turns` is how many ways round, or a list of degrees"); return; } PUSH(s->mem, h.turns, (float)x); }
    } else {
        if (!json_u64(t, &n) || n < 1 || n > 360) { star_fail(s, "sheet `turns` is how many ways round (1 to 360), or a list of degrees, not %t", shown(s, t)); return; }
        for (uint64_t i = 0; i < n; i++) PUSH(s->mem, h.turns, (float)i * 360.f / (float)n);
    }
    h.clip = word(&o, "clip");
    t = opts_get(&o, "times");
    if (star_failed(s)) return;
    if (t) {
        bool good = t->kind == JSON_LIST && t->n;
        for (size_t i = 0; good && i < t->n; i++) { good = json_f64(&t->list[i], &x) && x >= 0.; if (good) PUSH(s->mem, h.these, (float)x); }
        if (json_is(t, "moments")) h.times = TIMES_MOMENTS;
        else if (good) h.times = TIMES_THESE;
        else { star_fail(s, "sheet `times` is seconds, [0, .4, .75], or \"moments\": where the clip starts, strikes, lands, turns and ends, not %t", shown(s, t)); return; }
    }
    if (h.times == TIMES_THESE) {
        if (said(&o, "frames")) star_fail(s, "sheet has `frames` and `times`: times says which already");
        h.frames = (uint32_t)h.these.n;
    } else h.frames = (uint32_t)opts_part(&o, "frames", h.clip || h.times == TIMES_MOMENTS ? 8.f : 1.f, 1.f, 256.f);
    if (star_failed(s)) return;
    size_t many = h.turns.n * h.frames;
    if (!h.turns.n || many > 1024) { star_fail(s, "sheet is %i pictures; 1 to 1024 are drawn", (int64_t)many); return; }
    h.cols = (uint32_t)ask_part(&o, "cols", 1.f, 1024.f).x;
    h.gap = (uint32_t)opts_part(&o, "gap", 0.f, 0.f, 256.f);
    a->has_sheet = true; a->sheet = h;
}
/// A colour alone is a name, #rrggbb or three numbers, as it is anywhere else.
static MatAsk floor_mat(Star *s, const Json *mat, const Json *color) {
    if (mat || color->kind != JSON_LIST) return ask_mat(s, mat ? mat : color, T(mat ? "floor `mat`" : "floor `color`"));
    const JsonPair one = {.key = "color", .len = 5, .is = *color};
    const Json as = {.kind = JSON_OBJECT, .n = 1, .pairs = (JsonPair *)&one};
    return ask_mat(s, &as, T("floor"));
}
static void floor_of(Star *s, const Json *v, FloorAsk *f) {
    if (!v || star_failed(s)) return;
    static const char *const NAMES[] = {"shadow", "mat", "color", "curve", "z"};
    f->dark = 1.f;
    if (json_is(v, "shadow")) { f->kind = FLOOR_SHADOW; return; }
    if (v->kind == JSON_TEXT) { f->kind = FLOOR_SOLID; f->curve = true; f->mat = ask_mat(s, v, T("floor `mat`")); return; }
    Opts o = opts_of(s, v, T("floor"), NAMES, COUNT(NAMES));
    const Json *m = opts_get(&o, "mat"), *c = opts_get(&o, "color");
    if (m && c) star_fail(s, "floor has `mat` and `color`: a colour alone is color, one with more to it mat={\"color\": .., \"rough\": ..}");
    if (m || c) { f->kind = FLOOR_SOLID; f->curve = opts_flag(&o, "curve", true); f->mat = floor_mat(s, m, c); }
    else { f->kind = FLOOR_SHADOW; f->dark = opts_part(&o, "shadow", 1.f, 0.f, 1.f); }
}
/// All that a mood is made of, and over it what is said besides.
static Json over_mood(Star *s, const Json *v, const Json *mood) {
    Json all = {.kind = JSON_NULL};
    JsonWrong w;
    if (mood->kind != JSON_TEXT) { star_fail(s, "mood is one of %t, not %t", opts_listed(s, ask_moods, ASK_MOODS), shown(s, mood)); return all; }
    const char *text = ask_bundle(s, (Text){mood->text, mood->n});
    if (!text || !json_read(s->mem, text, strlen(text), &all, &w)) return all;
    JsonPair *p = star_room(s, (all.n + v->n) * sizeof *p);
    size_t n = all.n;
    copy(p, all.pairs, n * sizeof *p);
    for (size_t i = 0; i < v->n; i++) {
        size_t k = 0;
        while (k < all.n && !(p[k].len == v->pairs[i].len && !memcmp(p[k].key, v->pairs[i].key, p[k].len))) k++;
        if (k < all.n) p[k].is = v->pairs[i].is; else p[n++] = v->pairs[i];
    }
    return (Json){.kind = JSON_OBJECT, .n = n, .pairs = p};
}

bool ask_read(Star *s, const Json *v, Ask *out) {
    Ask a = {0};
    *out = a;
    if (star_failed(s)) return false;
    Json merged, alone, meant;
    // A set's own words are read by whoever makes it; what is left is asked of each of its pictures.
    if (json_get(v, "set")->kind != JSON_NULL) { DeckAsk set; if (!deck_read(s, v, &set, &alone)) return false; v = &alone; }
    meant = ask_meant(s, v);
    v = &meant;
    const Json *m = json_get(v, "mood"), *x;
    if (m->kind != JSON_NULL) { merged = over_mood(s, v, m); v = &merged; }
    Opts o = opts_of(s, v, T("render()"), TOP, COUNT(TOP));
    if (star_failed(s)) return false;
    a.draft = opts_flag(&o, "draft", false);
    cut(s, opts_get(&o, "cut"), &a);
    ask_mood(&o, &a.mood);
    x = opts_get(&o, "of");
    if (x && !star_failed(s)) {
        bool many = x->kind == JSON_LIST;
        for (size_t i = 0; i < (many ? x->n : 1) && !star_failed(s); i++) { ThingAsk t = thing(s, many ? &x->list[i] : x, i); PUSH(s->mem, a.of, t); }
    }
    x = opts_get(&o, "sky");
    if (x && x->kind != JSON_FALSE) a.has_sky = ask_sky(s, x, &a.sky);
    if (a.has_sky && (said(&o, "env") || said(&o, "light"))) star_fail(s, "sky is all the light there is outside: leave out light and env (lights= may stand in it)");
    if (star_failed(s)) return false;
    // Out of doors most of the light comes straight from the sky; at night from lamps, and a few paths find few of them.
    bool wide = a.has_sky, lamps = wide && !strcmp(a.sky.kind, "night");
    a.light = (RigAsk){said(&o, "lights") || said(&o, "env") || wide ? "none" : "studio", 1.f, 0.f};
    x = opts_get(&o, "light");
    if (x && x->kind == JSON_TEXT) a.light.preset = opts_zero(s, (Text){x->text, x->n});
    else if (x) {
        static const char *const NAMES[] = {"preset", "power", "turn"};
        Opts l = opts_of(s, x, T("light"), NAMES, COUNT(NAMES));
        const char *name = word(&l, "preset");
        a.light.preset = name ? name : "studio";
        a.light.power = opts_part(&l, "power", 1.f, 0.f, 1000.f);
        a.light.turn = opts_num(&l, "turn", 0.f);
    }
    size_t set = 0;
    while (set < ASK_PRESETS && strcmp(ask_presets[set], a.light.preset)) set++;
    if (set == ASK_PRESETS) {
        Text name = {a.light.preset, strlen(a.light.preset)};
        const char *near = star_failed(s) ? NULL : star_nearest(s, name, ask_presets, ASK_PRESETS);
        if (near) star_fail(s, "no light named %q; did you mean `%s`?", name, near);
        else star_fail(s, "no light named %q; there are %t", name, opts_listed(s, ask_presets, ASK_PRESETS));
    }
    x = opts_get(&o, "lights");
    if (x && !star_failed(s)) {
        if (x->kind != JSON_LIST || x->n > 16) star_fail(s, "lights is a list of up to 16, not %t", shown(s, x));
        else for (size_t i = 0; i < x->n && !star_failed(s); i++) { LightAsk l = light(s, &x->list[i], i); PUSH(s->mem, a.lights, l); }
    }
    x = opts_get(&o, "floor");
    double z;
    if (x && json_f64(json_get(x, "z"), &z)) a.floor_z = (MaybeF){true, (float)z};
    floor_of(s, x, &a.floor);
    if (star_failed(s)) return false;
    x = opts_get(&o, "background");
    if (!x) a.back = wide ? BACK_WORLD : BACK_CLEAR;
    else if (json_is(x, "clear")) a.back = BACK_CLEAR;
    else if (json_is(x, "env")) a.back = BACK_WORLD;
    else if (!a.mood.has_behind) { a.back = BACK_COLOR; a.back_color = opts_a_color(s, x, T("background (or \"clear\", \"env\", \"glow\", \"clouds\", \"cavern\", \"hall\")")); }
    Text t = {NULL, 0};
    // A sky holds more than a screen does.
    a.tone = wide ? TONE_ACES : TONE_NEUTRAL;
    if (opts_text(&o, "tone", &t)) {
        static const char *const TONES[] = {"neutral", "agx", "aces", "plain"};
        size_t k = 0;
        while (k < 4 && !(strlen(TONES[k]) == t.n && !memcmp(TONES[k], t.p, t.n))) k++;
        if (k == 4) star_fail(s, "tone is neutral (colours as given), agx (film), aces (more contrast) or plain, not %q", t);
        else a.tone = (Tone)k;
    }
    if (star_failed(s)) return false;
    // Out of doors shade is light too: a film's hard shadows are opened a little, unless a look was asked for.
    if (wide && !said(&o, "tone") && !a.mood.has_grade) a.mood.has_grade = true, a.mood.grade = GRADE_OPEN;
    // Whatever the colours: ground against a sky is seen as an eye that gets used to it sees it.
    x = opts_get(&o, "grade");
    if (wide && a.mood.has_grade && !(x && has(x, "local"))) a.mood.grade.local = GRADE_OPEN.local;
    x = opts_get(&o, "sizes");
    uint32_t most_ = 0;
    if (x) {
        bool good = x->kind == JSON_LIST;
        uint64_t n;
        for (size_t i = 0; good && i < x->n; i++) if ((good = json_u64(&x->list[i], &n) && n >= 8 && n <= 8192)) { PUSH(s->mem, a.sizes, (uint32_t)n); if (n > most_) most_ = (uint32_t)n; }
        if (!good) { star_fail(s, "sizes is a list of pixels across, not %t", shown(s, x)); return false; }
    }
    a.out = word(&o, "out");
    if (star_failed(s)) return false;
    bool film = a.out && ask_film(a.out);
    x = opts_get(&o, "video");
    if ((x && x->kind != JSON_FALSE) || (!x && film)) {
        static const char *const NAMES[] = {"seconds", "fps", "turn", "clip"};
        Opts f = opts_of(s, x && !boolean(x) ? x : &NOTHING, T("video"), NAMES, COUNT(NAMES));
        a.has_video = true;
        a.video.seconds = ask_part(&f, "seconds", .1f, 60.f);
        a.video.fps = opts_part(&f, "fps", 24.f, 1.f, 60.f);
        a.video.turn = ask_part(&f, "turn", -3600.f, 3600.f);
        a.video.clip = word(&f, "clip");
        a.video.webm = a.out && ends(a.out, ".webm");
    }
    if (star_failed(s)) return false;
    // So many pictures are each quicker; what is left of the noise is hidden by their moving.
    bool quick = a.draft || a.has_video;
    a.size[0] = a.size[1] = most_ ? most_ : a.has_video ? 640 : a.draft ? 512 : 1024;
    x = opts_get(&o, "size");
    if (x) {
        float n[2];
        if (json_f64(x, &z)) n[0] = n[1] = (float)z;
        else if (!opts_nums(x, n, 2)) { star_fail(s, "size is pixels, or [wide, high], not %t", shown(s, x)); return false; }
        pixels(s, n, a.size);
    }
    x = opts_get(&o, "sheet");
    if (x) sheet(s, x, &a);
    x = opts_get(&o, "camera");
    cameras(s, x, &a.cameras);
    if (a.cameras.n && (a.has_sheet || a.has_video || said(&o, "beside"))) star_fail(s, "several cameras each take one picture: leave out sheet, video and beside, or ask with one camera");
    cropped(&o, &a);
    if (star_failed(s)) return false;
    if (!ask_whole(&a) && (a.has_sheet || said(&o, "relief"))) star_fail(s, "crop is a part of one picture or film: leave out sheet and relief");
    a.denoise = opts_flag(&o, "denoise", true);
    if (a.out && !ends(a.out, ".png") && !film) star_fail(s, "out is a .png inside the worktree, or a .mp4 or .webm for a film");
    if (a.has_video && (a.has_sheet || said(&o, "relief") || said(&o, "glow"))) star_fail(s, "video is a film alone: leave out sheet, relief and glow");
    if (a.has_video && a.out && !film) star_fail(s, "a film's out ends in .mp4 or .webm");
    if (star_failed(s)) return false;
    // By day an eye opens nearly all the way under trees; at a low sun and by night it leaves some of the dark.
    // By a fire it is the fire one sees by, and the dark round it stays dark.
    bool fires = false;
    if (said(&o, "effects")) {
        const char *e = opts_zero(s, shown(s, opts_get(&o, "effects")));
        fires = strstr(e, "flame") || strstr(e, "torch") || strstr(e, "campfire") || strstr(e, "brazier");
    }
    float eye = !wide ? 0.f : lamps ? (fires ? .12f : .30f) : .42f + .36f * withinf((sky_way(&a.sky).c[2] - .08f) / .30f, 0.f, 1.f);
    a.mats = mats(s, opts_get(&o, "mats"), T("mats"));
    x = opts_get(&o, "env");
    if (x) a.has_env = true, a.env = world(s, x);
    x = opts_get(&o, "camera");
    if (a.cameras.n) a.camera = a.cameras.p[0]; else ask_view(s, x ? x : &NOTHING, T("camera"), &a.camera);
    a.beside = word(&o, "beside");
    a.exposure = opts_part(&o, "exposure", 0.f, -20.f, 20.f);
    a.meter = opts_part(&o, "meter", eye, 0.f, 1.f);
    a.own_tone = !said(&o, "tone");
    a.bloom = opts_part(&o, "bloom", 0.f, 0.f, 4.f);
    a.samples = (uint32_t)opts_part(&o, "samples", a.draft && wide ? 8.f : a.draft ? 24.f : wide && !lamps ? 96.f : a.has_video ? 64.f : 256.f, 1.f, (float)SAMPLE_MOST);
    a.noise = opts_part(&o, "noise", a.draft ? .12f : lamps ? .033f : wide ? .05f : quick ? .07f : a.denoise ? .04f : .01f, 0.f, 1.f);
    a.seconds = ask_part(&o, "seconds", .05f, 3600.f);
    a.seed = (uint32_t)opts_part(&o, "seed", 0.f, 0.f, 1e6f);
    a.caustics = opts_flag(&o, "caustics", false);
    a.depth = (uint32_t)opts_part(&o, "depth", a.draft && wide ? 3.f : wide ? 6.f : 32.f, 1.f, 64.f);
    a.exact = opts_flag(&o, "exact", false);
    a.gpu = opts_flag(&o, "gpu", true);
    a.glow = opts_flag(&o, "glow", false);
    x = opts_get(&o, "relief");
    if (x && x->kind != JSON_FALSE) {
        if (x->kind == JSON_TRUE || json_is(x, "godot")) a.relief = RELIEF_GODOT;
        else if (json_is(x, "unreal")) a.relief = RELIEF_UNREAL;
        else star_fail(s, "relief is True (green up, as Godot and Unity have it) or \"unreal\" (green down), not %t", star_failed(s) ? T("") : shown(s, x));
    }
    float bits = opts_num(&o, "bits", 8.f);
    a.deep = bits == 16.f;
    if (bits != 8.f && bits != 16.f) star_fail(s, "bits is 8 or 16, not %g", opts_short(bits));
    if (star_failed(s)) return false;
    fx_read_all(s, opts_get(&o, "effects"), &a.effects);
    x = opts_get(&o, "shutter");
    a.shutter = x && boolean(x) ? (x->kind == JSON_TRUE ? .5f : 0.f) : opts_part(&o, "shutter", 0.f, 0.f, 4.f);
    *out = a;
    return !star_failed(s);
}
