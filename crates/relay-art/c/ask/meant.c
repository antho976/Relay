// What an ask of a picture says in other words than this tool's, put in the tool's own before it is read: the names that other programs give the same
// things, and a thing's clip or the camera's way said of the whole picture. Only what can mean nothing else; the rest is refused as before.
#include "ask/in.h"

static const Json NOTHING_ = {.kind = JSON_NULL};
static bool is(const JsonPair *p, const char *name) { return strlen(name) == p->len && !memcmp(p->key, name, p->len); }
static const JsonPair *find(const Json *v, const char *name) { for (size_t i = 0; v->kind == JSON_OBJECT && i < v->n; i++) if (is(&v->pairs[i], name)) return &v->pairs[i]; return NULL; }
/// A dict of `v`'s own pairs, with room for `more`.
static Json opened(Star *s, const Json *v, size_t more, JsonPair **p) {
    const size_t n = v->kind == JSON_OBJECT ? v->n : 0;
    *p = star_room(s, (n + more) * sizeof **p);
    if (n) copy(*p, v->pairs, n * sizeof **p);
    return (Json){.kind = JSON_OBJECT, .n = n, .pairs = *p};
}
static Json text_(const char *t) { return (Json){.kind = JSON_TEXT, .n = strlen(t), .text = t}; }
static JsonPair pair(const char *key, Json v) { return (JsonPair){key, strlen(key), v}; }

typedef struct { const char *said, *is; } Said;
/// Its keys by their names here. One whose own name is said too stays, and is refused.
static Json named(Star *s, const Json *v, const Said *l, size_t n) {
    JsonPair *p;
    if (v->kind != JSON_OBJECT) return *v;
    const Json o = opened(s, v, 0, &p);
    for (size_t i = 0; i < o.n; i++) for (size_t k = 0; k < n; k++) if (is(&p[i], l[k].said) && !find(&o, l[k].is)) { p[i].key = l[k].is; p[i].len = strlen(l[k].is); break; }
    return o;
}
static Json camera(Star *s, const Json *v) {
    static const Said WAYS[] = {{"yaw", "turn"}, {"azimuth", "turn"}, {"pitch", "tilt"}, {"elevation", "tilt"}, {"position", "from"}, {"eye", "from"}, {"look_at", "to"}, {"target", "to"}};
    if (v->kind != JSON_LIST || !v->n) return named(s, v, WAYS, COUNT(WAYS));
    Json *l = star_room(s, v->n * sizeof *l);
    for (size_t i = 0; i < v->n; i++) l[i] = named(s, &v->list[i], WAYS, COUNT(WAYS));
    return (Json){.kind = JSON_LIST, .n = v->n, .list = l};
}
static Json thing(Star *s, const Json *v) {
    static const Said WHEN[] = {{"t", "time"}, {"at", "time"}};
    double x;
    const JsonPair *at = find(v, "at");
    // `at` is a place, unless it is one number.
    return named(s, v, WHEN, at && json_f64(&at->is, &x) ? 2 : 1);
}
/// {"like": "wood", ..} is the material itself, and what it lies on is the floor's.
static Json ground(Star *s, const Json *v) {
    static const char *const OWN[] = {"shadow", "curve", "z"};
    JsonPair *p, *q;
    if (!find(v, "like") || find(v, "mat")) return *v;
    Json o = opened(s, &NOTHING_, 4, &p), mat = opened(s, v, 0, &q);
    mat.n = 0;
    for (size_t i = 0; i < v->n; i++) {
        bool own = false;
        for (size_t k = 0; k < COUNT(OWN); k++) own |= is(&v->pairs[i], OWN[k]) && !find(&o, OWN[k]);
        if (own) p[o.n++] = v->pairs[i]; else q[mat.n++] = v->pairs[i];
    }
    p[o.n++] = pair("mat", mat);
    return o;
}
static Json sky(Star *s, const Json *v) {
    static const Said SKIES[] = {{"mist", "overcast"}, {"misty", "overcast"}, {"fog", "overcast"}, {"foggy", "overcast"}, {"haze", "fair"}, {"hazy", "fair"}, {"sunset", "dusk"}, {"evening", "dusk"}, {"sunrise", "dawn"}, {"morning", "dawn"},
        {"day", "fair"}, {"sunny", "fair"}, {"noon", "fair"}, {"blue", "clear"}, {"cloudy", "cumulus"}, {"grey", "overcast"}, {"gray", "overcast"}, {"rain", "storm"}, {"stormy", "storm"}, {"starry", "night"}, {"stars", "night"}};
    const JsonPair *kind = find(v, "kind");
    const Json *word = kind ? &kind->is : v;
    JsonPair *p;
    for (size_t i = 0; i < COUNT(SKIES); i++) {
        if (!json_is(word, SKIES[i].said)) continue;
        Json o = opened(s, v, 2, &p);
        size_t k = 0;
        while (k < o.n && !is(&p[k], "kind")) k++;
        p[k] = pair("kind", text_(SKIES[i].is));
        if (k == o.n) o.n++;
        // The first six are what is in the air, and not a sky.
        if (i < 6 && !find(&o, "air")) p[o.n++] = pair("air", text_("misty"));
        return o;
    }
    return *v;
}
/// Pixels as they are written elsewhere: "640x480", and width= with height=.
static void pixels(Star *s, Json *o, JsonPair *p) {
    const JsonPair *w = find(o, "width"), *h = find(o, "height"), *size = find(o, "size");
    if (!size && w && h && w->is.kind == JSON_NUMBER && h->is.kind == JSON_NUMBER) {
        Json *l = star_room(s, 2 * sizeof *l);
        l[0] = w->is; l[1] = h->is;
        size_t left = 0;
        for (size_t i = 0; i < o->n; i++) if (!is(&o->pairs[i], "width") && !is(&o->pairs[i], "height")) p[left++] = p[i];
        p[left++] = pair("size", (Json){.kind = JSON_LIST, .n = 2, .list = l});
        o->n = left;
        return;
    }
    if (!size || size->is.kind != JSON_TEXT) return;
    const char *t = size->is.text;
    size_t x = 0, digits = 0;
    for (size_t i = 0; i < size->is.n; i++) if (t[i] >= '0' && t[i] <= '9') digits++; else x = i;
    if (digits + 1 != size->is.n || !x || t[x] != 'x' || x + 1 == size->is.n || t[0] == '0' || t[x + 1] == '0' || size->is.n > 12) return;
    Json *l = star_room(s, 2 * sizeof *l);
    l[0] = (Json){.kind = JSON_NUMBER, .n = x, .text = t}; l[1] = (Json){.kind = JSON_NUMBER, .n = size->is.n - x - 1, .text = t + x + 1};
    for (size_t i = 0; i < o->n; i++) if (is(&p[i], "size")) p[i].is = (Json){.kind = JSON_LIST, .n = 2, .list = l};
}
Json ask_meant(Star *s, const Json *v) {
    static const Said SPP[] = {{"spp", "samples"}}, PLAIN[] = {{"white", "#ffffff"}, {"black", "#000000"}, {"grey", "#808080"}, {"gray", "#808080"}};
    static const Said WAYS[] = {{"yaw", "turn"}, {"azimuth", "turn"}, {"turn", "turn"}, {"pitch", "tilt"}, {"elevation", "tilt"}, {"tilt", "tilt"}, {"lens", "lens"}}, WHEN[] = {{"clip", "clip"}, {"time", "time"}, {"t", "time"}, {"at", "time"}};
    static const struct { const char *of; Json (*to)(Star *s, const Json *v); } PARTS[] = {{"camera", camera}, {"floor", ground}, {"sky", sky}};
    JsonPair *p;
    double x;
    if (v->kind != JSON_OBJECT) return *v;
    const Json own_ = named(s, v, SPP, COUNT(SPP));
    Json o = opened(s, &own_, 1, &p);
    pixels(s, &o, p);
    static const char *const NONE[] = {"none", "None", "no", "off", "false", "False"};
    size_t kept = 0;
    // No floor is none said.
    for (size_t i = 0; i < o.n; i++) {
        for (size_t k = 0; k < COUNT(PLAIN); k++) if (is(&p[i], "background") && json_is(&p[i].is, PLAIN[k].said)) p[i].is = text_(PLAIN[k].is);
        bool none = p[i].is.kind == JSON_FALSE;
        for (size_t k = 0; k < COUNT(NONE); k++) none |= json_is(&p[i].is, NONE[k]);
        if (!is(&p[i], "floor") || !none) p[kept++] = p[i];
    }
    o.n = kept;
    // The way of the camera, said of the picture.
    const JsonPair *at = find(&o, "camera"), *of = find(&o, "of");
    if (!at || at->is.kind == JSON_OBJECT) {
        JsonPair *q;
        Json cam = opened(s, at ? &at->is : &NOTHING_, COUNT(WAYS), &q);
        const size_t was = cam.n;
        const Json own = camera(s, &cam);
        if (was) copy(q, own.pairs, was * sizeof *q);
        size_t left = 0;
        for (size_t i = 0; i < o.n; i++) {
            size_t k = 0;
            while (k < COUNT(WAYS) && !(is(&p[i], WAYS[k].said) && p[i].is.kind == JSON_NUMBER && !find(&cam, WAYS[k].is))) k++;
            if (k < COUNT(WAYS)) q[cam.n++] = pair(WAYS[k].is, p[i].is); else p[left++] = p[i];
        }
        o.n = left;
        if (cam.n > was) {
            size_t i = 0;
            while (i < o.n && !is(&p[i], "camera")) i++;
            p[i] = pair("camera", cam);
            if (i == o.n) o.n++;
        }
    }
    // Which moment of which clip, where only one thing can be meant.
    of = find(&o, "of");
    if (of && (of->is.kind == JSON_TEXT || of->is.kind == JSON_OBJECT)) {
        JsonPair *q;
        Json one = opened(s, &of->is, COUNT(WHEN) + 1, &q);
        size_t left = 0;
        if (of->is.kind == JSON_TEXT) q[one.n++] = pair("of", of->is);
        const size_t was = one.n;
        for (size_t i = 0; i < o.n; i++) {
            size_t k = 0;
            while (k < COUNT(WHEN) && !(is(&p[i], WHEN[k].said) && (k ? json_f64(&p[i].is, &x) : p[i].is.kind == JSON_TEXT) && !find(&one, WHEN[k].is))) k++;
            if (k < COUNT(WHEN)) q[one.n++] = pair(WHEN[k].is, p[i].is); else p[left++] = p[i];
        }
        o.n = left;
        if (one.n > was) for (size_t i = 0; i < o.n; i++) if (is(&p[i], "of")) p[i].is = one;
    }
    for (size_t i = 0; i < o.n; i++) {
        for (size_t k = 0; k < COUNT(PARTS); k++) if (is(&p[i], PARTS[k].of)) p[i].is = PARTS[k].to(s, &p[i].is);
        if (!is(&p[i], "of")) continue;
        const Json *w = &p[i].is;
        if (w->kind == JSON_OBJECT) p[i].is = thing(s, w);
        if (w->kind != JSON_LIST || !w->n) continue;
        Json *l = star_room(s, w->n * sizeof *l);
        for (size_t k = 0; k < w->n; k++) l[k] = thing(s, &w->list[k]);
        p[i].is = (Json){.kind = JSON_LIST, .n = w->n, .list = l};
    }
    return o;
}
