// What set= takes. See deck.h.
#include "render/material.h"
#include "sheet2d/deck.h"
#include "star/in.h"

const char *const deck_kinds[DECK_KINDS] = {"icons", "portraits", "cards", "sprites", "tiles", "doll", "map"};
const char *const deck_shapes[DECK_SHAPES] = {"none", "square", "circle", "hex", "shield", "diamond", "card"};
const char *const deck_grids[DECK_GRIDS] = {"iso", "square", "hex"};
const char *const deck_styles[DECK_STYLES] = {"drawn", "real", "plan"};

#define COUNT(list) (sizeof(list) / sizeof *(list))
enum { ICONS = 1 << DECK_ICONS, FACES = 1 << DECK_PORTRAITS, CARDS = 1 << DECK_CARDS, MOVES = 1 << DECK_SPRITES | 1 << DECK_DOLL, TILES = 1 << DECK_TILES, MAPS = 1 << DECK_MAP, ALL = (1 << DECK_KINDS) - 1 };
/// Which kinds a word goes with.
static const struct { const char *name; int of; } WORDS_OF[] = {
    {"kind", ALL}, {"gap", ALL & ~MAPS}, {"apart", ALL & ~MAPS}, {"engine", ALL}, {"frame", ICONS | FACES | CARDS}, {"outline", ALL & ~CARDS & ~MAPS}, {"pixel", ALL & ~CARDS}, {"scale", ICONS},
    {"clips", MOVES}, {"layers", 1 << DECK_DOLL}, {"fps", MOVES}, {"mirror", MOVES}, {"ways", MOVES | TILES}, {"metre", MOVES | MAPS}, {"grid", TILES}, {"cell", TILES}, {"blend", TILES}, {"style", MAPS}, {"area", MAPS}};

static bool one_of(Star *s, const char *what, Text said, const char *const *there, size_t n, uint8_t *out) {
    for (size_t i = 0; i < n; i++) if (strlen(there[i]) == said.n && !memcmp(there[i], said.p, said.n)) { *out = (uint8_t)i; return true; }
    if (star_failed(s)) return false;
    const char *near = star_nearest(s, said, there, n);
    if (near) star_fail(s, "%s is not %q; did you mean `%s`?", what, said, near);
    else star_fail(s, "%s is one of %t, not %q", what, opts_listed(s, there, n), said);
    return false;
}
static MaybeV3 color(const Opts *o, const char *k) { MaybeV3 c = {0}; c.is = opts_color(o, k, &c.at); return c; }
static const char *word(const Opts *o, const char *k) { Text t; return opts_text(o, k, &t) ? opts_zero(o->s, t) : NULL; }
static bool yes_no(const Json *v) { return v->kind == JSON_TRUE || v->kind == JSON_FALSE; }

static void framed(Star *s, const Json *v, DeckAsk *a) {
    static const char *const NAMES[] = {"shape", "back", "rim", "width"};
    if (!v || star_failed(s)) return;
    a->frame.shape = a->kind == DECK_CARDS ? DECK_CARD : DECK_SQUARE;
    if (v->kind == JSON_FALSE) { a->frame.shape = DECK_BARE; return; }
    if (v->kind == JSON_TRUE) return;
    Text shape = {v->text, v->n};
    Opts o = {s, T("frame"), NULL};
    if (v->kind != JSON_TEXT) {
        o = opts_of(s, v, T("set `frame`"), NAMES, COUNT(NAMES));
        if (!opts_text(&o, "shape", &shape)) shape.n = 0;
    }
    if (shape.n && !one_of(s, "frame `shape`", shape, deck_shapes, DECK_SHAPES, &a->frame.shape)) return;
    if ((a->frame.shape == DECK_CARD) != (a->kind == DECK_CARDS)) star_fail(s, a->kind == DECK_CARDS ? "a card has the frame of a card: leave out shape" : "frame `card` is of set=\"cards\"");
    a->frame.back = color(&o, "back");
    a->frame.rim = color(&o, "rim");
    a->frame.width = opts_part(&o, "width", a->frame.width, 0.f, .25f);
}
static void lined(Star *s, const Json *v, DeckLine *l) {
    static const char *const NAMES[] = {"color", "width", "ink"};
    if (!v || star_failed(s) || v->kind == JSON_FALSE) return;
    l->is = true;
    if (v->kind == JSON_TRUE) return;
    if (v->kind == JSON_TEXT) { l->color = opts_a_color(s, v, T("set `outline`")); return; }
    Opts o = opts_of(s, v, T("set `outline`"), NAMES, COUNT(NAMES));
    opts_color(&o, "color", &l->color);
    l->width = opts_part(&o, "width", l->width, .25f, 32.f);
    l->ink = opts_flag(&o, "ink", false);
}
/// Palettes everybody knows by name.
static const struct { const char *name; uint8_t n; uint32_t of[16]; } PALETTES[] = {
    {"gameboy", 4, {0x0f380f, 0x306230, 0x8bac0f, 0x9bbc0f}},
    {"grey", 4, {0x101010, 0x5a5a5a, 0xa5a5a5, 0xf0f0f0}},
    {"pico8", 16, {0x000000, 0x1d2b53, 0x7e2553, 0x008751, 0xab5236, 0x5f574f, 0xc2c3c7, 0xfff1e8, 0xff004d, 0xffa300, 0xffec27, 0x00e436, 0x29adff, 0x83769c, 0xff77a8, 0xffccaa}},
    {"c64", 16, {0x000000, 0xffffff, 0x813338, 0x75cec8, 0x8e3c97, 0x56ac4d, 0x2e2c9b, 0xedf171, 0x8e5029, 0x553800, 0xc46c71, 0x4a4a4a, 0x7b7b7b, 0xa9ff9f, 0x706deb, 0xb2b2b2}}};
static void colored(Star *s, const Json *v, DeckPixel *p) {
    const char *names[COUNT(PALETTES)];
    uint64_t n;
    uint8_t which;
    for (size_t i = 0; i < COUNT(PALETTES); i++) SPOT(names, i) = PALETTES[i].name;
    if (!v || star_failed(s)) return;
    if (json_u64(v, &n)) { if (n < 2 || n > 256) star_fail(s, "pixel `colors` goes from 2 to 256, is %i", (int64_t)n); else p->colors = (uint32_t)n; return; }
    if (v->kind == JSON_TEXT) {
        if (!one_of(s, "pixel `colors`", (Text){v->text, v->n}, names, COUNT(names), &which)) return;
        for (size_t i = 0; i < PALETTES[which].n; i++) {
            const uint32_t c = PALETTES[which].of[i];
            PUSH(s->mem, p->these, v3(material_to_linear((float)(c >> 16) / 255.f), material_to_linear((float)(c >> 8 & 255) / 255.f), material_to_linear((float)(c & 255) / 255.f)));
        }
        return;
    }
    if (v->kind != JSON_LIST || v->n < 2 || v->n > 256) { star_fail(s, "pixel `colors` is how many (2 to 256), a list of colours, or one of %t, not %t", opts_listed(s, names, COUNT(names)), opts_json(s, v)); return; }
    for (size_t i = 0; i < v->n && !star_failed(s); i++) { const V3 c = opts_a_color(s, &v->list[i], T("pixel `colors`")); PUSH(s->mem, p->these, c); }
}
static void pixeled(Star *s, const Json *v, DeckPixel *p) {
    static const char *const NAMES[] = {"colors", "dither", "steady"};
    if (!v || star_failed(s) || v->kind == JSON_FALSE) return;
    p->is = true;
    if (v->kind == JSON_TRUE) return;
    if (v->kind != JSON_OBJECT) { colored(s, v, p); return; }
    Opts o = opts_of(s, v, T("set `pixel`"), NAMES, COUNT(NAMES));
    colored(s, opts_get(&o, "colors"), p);
    p->dither = opts_part(&o, "dither", p->dither, 0.f, 1.f);
    p->steady = opts_part(&o, "steady", p->steady, 0.f, 1.f);
}
static void round_ways(Star *s, const Json *v, Floats *ways) {
    uint64_t n;
    double x;
    if (!v || star_failed(s)) return;
    if (json_u64(v, &n) && n >= 1 && n <= 64) { for (uint64_t i = 0; i < n; i++) PUSH(s->mem, *ways, (float)i * 360.f / (float)n); return; }
    bool good = v->kind == JSON_LIST && v->n && v->n <= 64;
    for (size_t i = 0; good && i < v->n; i++) if ((good = json_f64(&v->list[i], &x) && fabs(x) <= 3600.)) PUSH(s->mem, *ways, (float)x);
    if (!good) star_fail(s, "set `ways` is from how many sides (1 to 64), or a list of degrees, not %t", opts_json(s, v));
}
static void clips(Star *s, const Json *v, DeckNames *out) {
    if (!v || star_failed(s)) return;
    const bool many = v->kind == JSON_LIST;
    for (size_t i = 0; i < (many ? v->n : 1); i++) {
        const Json *c = many ? &v->list[i] : v;
        if (c->kind != JSON_TEXT) { star_fail(s, "set `clips` is a list of a figure's clips, not %t", opts_json(s, v)); return; }
        PUSH(s->mem, *out, opts_zero(s, (Text){c->text, c->n}));
    }
}
/// Read here so that it is told before anything is made; which there are only the figure knows.
static const Json *layers(Star *s, const Json *v) {
    if (!v || star_failed(s) || v->kind == JSON_NULL) return NULL;
    bool good = (v->kind == JSON_LIST || v->kind == JSON_OBJECT) && v->n;
    for (size_t i = 0; good && i < v->n; i++) {
        const Json *c = v->kind == JSON_LIST ? &v->list[i] : &v->pairs[i].is;
        good = c->kind == JSON_TEXT || (v->kind == JSON_OBJECT && c->kind == JSON_LIST && c->n);
        for (size_t k = 0; good && c->kind == JSON_LIST && k < c->n; k++) good = c->list[k].kind == JSON_TEXT;
    }
    if (!good) star_fail(s, "set `layers` is what the figure has on, by its material: [\"Boots\", \"Coat\"], or {\"Outfit\": [\"Shirt\", \"Trousers\"]}, not %t", opts_json(s, v));
    return v;
}
static void blended(Star *s, const Json *v, DeckAsk *a) {
    if (!v || star_failed(s) || v->kind == JSON_FALSE) return;
    a->blend = true;
    if (v->kind == JSON_TRUE) return;
    bool good = v->kind == JSON_LIST && v->n;
    for (size_t i = 0; good && i < v->n; i++) {
        const Json *l = json_at(&v->list[i], 0), *r = json_at(&v->list[i], 1);
        good = l->kind == JSON_TEXT && r->kind == JSON_TEXT && v->list[i].n == 2;
        if (good) PUSH(s->mem, a->blends, ((DeckBlend){{opts_zero(s, (Text){l->text, l->n}), opts_zero(s, (Text){r->text, r->n})}}));
    }
    if (!good) star_fail(s, "set `blend` is True (each ground with the next), or pairs of them: [[\"T_Grass\", \"T_Sand\"]], not %t", opts_json(s, v));
}
/// A thing's own words taken out of it.
static Json parted(Star *s, const Json *v, size_t i, const DeckAsk *a, DeckOne *one) {
    static const char *const OWN[] = {"name", "title", "text", "pose", "back", "rim"};
    static const char *const POSES[] = {"upright", "diagonal", "level"};
    Json out = *v;
    if (v->kind != JSON_OBJECT || star_failed(s)) return out;
    JsonPair *rest = star_room(s, v->n * sizeof *rest), *own = star_room(s, v->n * sizeof *own);
    size_t n = 0, k = 0;
    for (size_t j = 0; j < v->n; j++) {
        bool is = false;
        for (size_t q = 0; q < COUNT(OWN); q++) is |= v->pairs[j].len == strlen(OWN[q]) && !memcmp(v->pairs[j].key, OWN[q], v->pairs[j].len);
        if (is) own[k++] = v->pairs[j]; else rest[n++] = v->pairs[j];
    }
    const Json mine = {.kind = JSON_OBJECT, .n = k, .pairs = own};
    Opts o = opts_of(s, &mine, opts_say(s, "of[%zu]", i), OWN, COUNT(OWN));
    *one = (DeckOne){word(&o, "name"), word(&o, "title"), word(&o, "text"), word(&o, "pose"), color(&o, "back"), color(&o, "rim")};
    uint8_t is;
    if (one->pose) one_of(s, "`pose`", (Text){one->pose, strlen(one->pose)}, POSES, COUNT(POSES), &is);
    if (one->name && !star_plain_name((Text){one->name, strlen(one->name)}, "_- ")) star_fail(s, "of[%i] `name` is what its picture is called: letters, numbers, _ and -, not %q", (int64_t)i, (Text){one->name, strlen(one->name)});
    if ((one->title || one->text) && a->kind != DECK_CARDS) star_fail(s, "of[%i] `title` and `text` are written on set=\"cards\"", (int64_t)i);
    out.n = n; out.log = 0; out.pairs = rest;
    return out;
}
bool deck_read(Star *s, const Json *v, DeckAsk *out, Json *rest) {
    static const Json NOTHING = {.kind = JSON_NULL};
    static const char *const OTHERS[] = {"video", "sheet", "crop", "zoom", "beside", "sizes", "bits", "glow"}, *const ENGINES[] = {"godot", "unreal", "none"}, *const SCALES[] = {"each", "same"};
    const char *names[COUNT(WORDS_OF)];
    const Json *is = json_get(v, "set"), *x;
    DeckAsk a = {.frame.width = .045f, .line = {.width = 2.f, .color = v3(.004f, .004f, .006f)}, .pixel = {.colors = 24, .steady = .5f}, .gap = 2, .fps = 10.f, .cell = 1.f, .godot = true, .unreal = true};
    Text t;
    uint8_t which = 0;
    *out = a;
    *rest = *v;
    if (star_failed(s)) return false;
    for (size_t i = 0; i < COUNT(WORDS_OF); i++) SPOT(names, i) = WORDS_OF[i].name;
    Opts o = {s, T("set"), NULL};
    if (is->kind == JSON_TEXT) t = (Text){is->text, is->n};
    else {
        o = opts_of(s, is, T("set"), names, COUNT(names));
        if (!star_failed(s) && !opts_text(&o, "kind", &t)) star_fail(s, "set needs `kind`: %t", opts_listed(s, deck_kinds, DECK_KINDS));
    }
    if (star_failed(s) || !one_of(s, "set", t, deck_kinds, DECK_KINDS, &a.kind)) return false;
    for (size_t i = 0; i < COUNT(WORDS_OF); i++) if (opts_get(&o, WORDS_OF[i].name) && !(WORDS_OF[i].of >> a.kind & 1)) {
        const char *with[DECK_KINDS];
        size_t n = 0;
        for (int k = 0; k < DECK_KINDS; k++) if (WORDS_OF[i].of >> k & 1) SPOT(with, n++) = deck_kinds[k];
        star_fail(s, "set `%s` goes with %t, not with %s", WORDS_OF[i].name, opts_listed(s, with, n), deck_kinds[a.kind]);
        return false;
    }
    for (size_t i = 0; i < COUNT(OTHERS); i++) if (json_get(v, OTHERS[i])->kind != JSON_NULL) { star_fail(s, "a set is many pictures of its own: leave out %s", OTHERS[i]); return false; }
    if (a.kind == DECK_CARDS) a.frame.shape = DECK_CARD;
    framed(s, opts_get(&o, "frame"), &a);
    lined(s, opts_get(&o, "outline"), &a.line);
    pixeled(s, opts_get(&o, "pixel"), &a.pixel);
    if (a.pixel.is && a.frame.shape) star_fail(s, "pixel and frame do not go together: a rim would be ground down to a few colours");
    a.gap = (uint32_t)opts_part(&o, "gap", 2.f, 0.f, 64.f);
    a.apart = opts_flag(&o, "apart", false);
    if (opts_text(&o, "engine", &t) && one_of(s, "set `engine`", t, ENGINES, COUNT(ENGINES), &which)) a.godot = which == 0, a.unreal = which == 1;
    which = 0;
    if (opts_text(&o, "scale", &t)) one_of(s, "set `scale`", t, SCALES, COUNT(SCALES), &which);
    a.same = which == 1;
    clips(s, opts_get(&o, "clips"), &a.clips);
    a.layers = layers(s, opts_get(&o, "layers"));
    round_ways(s, opts_get(&o, "ways"), &a.ways);
    a.fps = opts_part(&o, "fps", a.fps, 1.f, 60.f);
    a.mirror = opts_flag(&o, "mirror", false);
    a.metre = (MaybeF){opts_get(&o, "metre") != NULL, opts_part(&o, "metre", 0.f, .01f, 4096.f)};
    if (opts_text(&o, "grid", &t)) one_of(s, "set `grid`", t, deck_grids, DECK_GRIDS, &a.grid);
    blended(s, opts_get(&o, "blend"), &a);
    if (a.blend && a.grid == DECK_HEXES) star_fail(s, "set `blend` is for iso and square: a hexagon has six corners, 62 pictures for each pair");
    a.cell = opts_part(&o, "cell", a.cell, .01f, 1000.f);
    const Json *area = opts_get(&o, "area");
    if (area && area->kind != JSON_NULL && !star_failed(s)) {
        a.has_area = opts_nums(area, a.area, 4) && a.area[0] < a.area[2] && a.area[1] < a.area[3];
        if (!a.has_area) star_fail(s, "set `area` is what of a level is on its map, in metres: [left, lower, right, upper] as [-40, -30, 40, 30], not %t", opts_json(s, area));
    }
    if (opts_text(&o, "style", &t)) one_of(s, "set `style`", t, deck_styles, DECK_STYLES, &a.style);
    if ((x = opts_get(&o, "mirror")) && !yes_no(x)) star_fail(s, "set `mirror` is true or false");
    if (star_failed(s)) return false;

    JsonPair *p = star_room(s, v->n * sizeof *p);
    size_t n = 0;
    for (size_t i = 0; i < v->n; i++) if (!(v->pairs[i].len == 3 && !memcmp(v->pairs[i].key, "set", 3))) p[n++] = v->pairs[i];
    for (size_t i = 0; i < n; i++) {
        if (p[i].len != 2 || memcmp(p[i].key, "of", 2)) continue;
        const bool many = p[i].is.kind == JSON_LIST;
        const Json one = p[i].is, *of = many ? one.list : &one;
        const size_t all = many ? one.n : one.kind == JSON_NULL ? 0 : 1;
        Json *own = star_room(s, (all ? all : 1) * sizeof *own);
        *own = NOTHING;
        for (size_t k = 0; k < all; k++) { DeckOne d = {0}; own[k] = parted(s, &of[k], k, &a, &d); PUSH(s->mem, a.ones, d); }
        if (many) p[i].is = (Json){.kind = JSON_LIST, .n = all, .list = own}; else p[i].is = *own;
    }
    *rest = (Json){.kind = JSON_OBJECT, .n = n, .pairs = p};
    *out = a;
    return !star_failed(s);
}
