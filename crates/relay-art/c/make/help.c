// What the calls of a recipe, and what settles it, ask of the parts whose C is made elsewhere (CallHelp), and what stuffs ask (StuffHelp).
#include "make/in.h"
#include "ask/good.h"
#include "level/fall.h"
#include "paint/shelf.h"
#include "mesh/bvh.h"
#include "call/line.h"
#include <float.h>
#include <stdarg.h>
#include <stdio.h>

#define STORE(s) ((CallStore *)star_of(s))
MakeTool *make_tool(void *star) { return (MakeTool *)(void *)((char *)(uintptr_t)STORE(star)->help - offsetof(MakeTool, help)); }
const char *make_word(Mem *m, Text t) { size_t cap = 0; char *p = mem_grow(m, NULL, &cap, t.n + 1, 1); copy(p, t.p, t.n); return p; }
const char *make_say(Mem *m, const char *how, ...) {
    va_list a, b;
    va_start(a, how);
    va_copy(b, a);
    int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    size_t cap = 0;
    char *p = mem_grow(m, NULL, &cap, (size_t)(n < 0 ? 0 : n) + 1, 1);
    if (n > 0) vsnprintf(p, (size_t)n + 1, how, b);
    va_end(b);
    return p;
}

// ---- what a name alone says of a material: src/render/material.rs, `by_name`
static const struct { const char *of; uint32_t color; float metal, rough; } WORDS[] = {
    {"rosegold", 0xe8b09a, 1.0f, 0.22f}, {"gold", 0xffc65a, 1.0f, 0.22f}, {"brass", 0xe6c26e, 1.0f, 0.28f}, {"copper", 0xf2a582, 1.0f, 0.28f},
    {"bronze", 0xb98a5a, 1.0f, 0.35f}, {"chrome", 0xe2e4e6, 1.0f, 0.05f}, {"mirror", 0xf4f4f4, 1.0f, 0.02f}, {"silver", 0xf7f4ec, 1.0f, 0.2f},
    {"titan", 0xa8a29a, 1.0f, 0.35f}, {"alumin", 0xe6e8e9, 1.0f, 0.3f}, {"blacksteel", 0x2a2c30, 1.0f, 0.38f}, {"gunmetal", 0x3a3d42, 1.0f, 0.35f},
    {"darksteel", 0x3a3d42, 1.0f, 0.38f}, {"steel", 0xc4c6c8, 1.0f, 0.3f}, {"iron", 0x8f8e8c, 1.0f, 0.45f}, {"metal", 0xb4b6b8, 1.0f, 0.35f},
    {"rust", 0x7a4026, 0.2f, 0.85f}, {"rubber", 0x1b1b1d, 0.0f, 0.75f}, {"tire", 0x1b1b1d, 0.0f, 0.8f}, {"leather", 0x5b3a26, 0.0f, 0.5f},
    {"fabric", 0x8a8478, 0.0f, 0.9f}, {"cloth", 0x8a8478, 0.0f, 0.9f}, {"shingle", 0x6b5644, 0.0f, 0.85f}, {"room", 0x4a3a2c, 0.0f, 0.9f},
    {"soil", 0x5a4431, 0.0f, 0.95f}, {"carved", 0x969084, 0.0f, 0.8f}, {"inlay", 0x3a3c40, 0.0f, 0.5f}, {"thatch", 0xa08a55, 0.0f, 0.95f},
    {"straw", 0xb99a55, 0.0f, 0.9f}, {"plank", 0x7d5836, 0.0f, 0.6f}, {"curtain", 0x8a6644, 0.0f, 0.9f}, {"linen", 0xb9ab8c, 0.0f, 0.9f},
    {"cotton", 0xcdc5b4, 0.0f, 0.9f}, {"wool", 0x6b6255, 0.0f, 0.95f}, {"felt", 0x5d594f, 0.0f, 0.95f}, {"canvas", 0xa3967a, 0.0f, 0.9f},
    {"thread", 0xcbb98f, 0.0f, 0.85f}, {"walnut", 0x5a3b24, 0.0f, 0.45f}, {"oak", 0xa87c4e, 0.0f, 0.5f}, {"wood", 0x8d6238, 0.0f, 0.5f},
    {"bark", 0x5a4632, 0.0f, 0.9f}, {"leaf", 0x4f7a35, 0.0f, 0.55f}, {"leaves", 0x4f7a35, 0.0f, 0.55f}, {"grass", 0x5a8a3a, 0.0f, 0.8f},
    {"marble", 0xeae6e0, 0.0f, 0.15f}, {"concrete", 0x9a978f, 0.0f, 0.85f}, {"brick", 0x9a4f38, 0.0f, 0.85f}, {"stone", 0x8c877e, 0.0f, 0.8f},
    {"rock", 0x77736c, 0.0f, 0.85f}, {"sand", 0xd6c08e, 0.0f, 0.95f}, {"dirt", 0x6b4f36, 0.0f, 0.95f}, {"snow", 0xf2f5fa, 0.0f, 0.8f},
    {"mortar", 0xa59d90, 0.0f, 0.95f}, {"slate", 0x4a5058, 0.0f, 0.6f}, {"shingle", 0x6a4c35, 0.0f, 0.8f}, {"clay", 0xb0603c, 0.0f, 0.75f},
    {"terracotta", 0xb0603c, 0.0f, 0.75f}, {"beam", 0x5d4128, 0.0f, 0.7f}, {"mushroomcap", 0x9c4a2c, 0.0f, 0.45f}, {"mushroom", 0xdccfb4, 0.0f, 0.8f},
    {"cork", 0xb98d5f, 0.0f, 0.9f}, {"rope", 0xa98a5a, 0.0f, 0.9f}, {"moss", 0x5c6f33, 0.0f, 0.95f}, {"ceramic", 0xf0ede6, 0.0f, 0.12f},
    {"porcelain", 0xf4f2ee, 0.0f, 0.1f}, {"tile", 0xe6e4de, 0.0f, 0.2f}, {"plaster", 0xe8e4dc, 0.0f, 0.9f}, {"paper", 0xefebe2, 0.0f, 0.9f},
    {"skin", 0xd9a184, 0.0f, 0.45f}, {"bone", 0xe6dcc4, 0.0f, 0.5f}, {"plastic", 0xd8d8d8, 0.0f, 0.35f}, {"paint", 0xdcdcda, 0.0f, 0.35f},
    {"lacquer", 0x1a1a1e, 0.0f, 0.12f},
};
static bool holds(const char *in, const char *word) { return strstr(in, word) != NULL; }
static float light_of(uint32_t byte) { float c = (float)byte / 255.f; return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f); }
static void light(uint32_t hex, float to[3]) { for (int k = 0; k < 3; k++) to[k] = light_of(hex >> (16 - 8 * k) & 255); }
static void low_name(Text name, char low[256]) {
    size_t n = 0;
    // The two letters that are none of ASCII and are, made small, begin with one that is.
    for (size_t i = 0; i < name.n && n + 1 < 256; i++) {
        char c = name.p[i];
        if (c == '_' || c == '-' || c == ' ') continue;
        if (i + 2 < name.n && !memcmp(name.p + i, "\xE2\x84\xAA", 3)) { low[n++] = 'k'; i += 2; continue; }
        if (i + 1 < name.n && !memcmp(name.p + i, "\xC4\xB0", 2)) { low[n++] = 'i'; c = '\xCC'; }
        low[n++] = c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
    }
    low[n] = 0;
}
static bool says_glass(const char *low) { return holds(low, "glass") || holds(low, "crystal") || holds(low, "water") || holds(low, "lens"); }
float make_guess_soft(Text name) {
    char low[256];
    low_name(name, low);
    for (size_t i = 0; i < sizeof WORDS / sizeof *WORDS && !says_glass(low); i++) if (holds(low, WORDS[i].of)) return strcmp(WORDS[i].of, "skin") ? 0.f : 0.0026f;
    return 0.f;
}
bool make_guess_water(Text name) {
    char low[256];
    low_name(name, low);
    return holds(low, "water");
}
StuffGuess make_guess(void *of, Text name) {
    (void)of;
    StuffGuess g = {{0.6f, 0.6f, 0.6f}, 0.f, 0.5f, 0.f};
    char low[256];
    low_name(name, low);
    float shade[3] = {1.f, 1.f, 1.f};
    bool shaded = false;
    for (size_t i = 0; i < call_N_COLORS && !shaded; i++) if (holds(low, call_COLORS[i][0])) { shaded = true; light((uint32_t)strtoul(call_COLORS[i][1] + 1, NULL, 16), shade); }
    if (says_glass(low)) {
        g.glass = 1.f;
        g.rough = holds(low, "frost") ? 0.3f : 0.f;
        memcpy(g.color, shade, sizeof shade);
        return g;
    }
    for (size_t i = 0; i < sizeof WORDS / sizeof *WORDS; i++) {
        if (!holds(low, WORDS[i].of)) continue;
        light(WORDS[i].color, g.color);
        g.metal = WORDS[i].metal;
        g.rough = WORDS[i].rough;
        // Painted, cast, dyed: the colour in the name over the stuff's own.
        if (shaded && strcmp(WORDS[i].of, "blacksteel") && strcmp(WORDS[i].of, "rosegold")) memcpy(g.color, shade, sizeof shade);
        return g;
    }
    if (shaded) memcpy(g.color, shade, sizeof shade);
    return g;
}

static const char *near_name(void *of, Text name, const Text *names, size_t n, size_t *long_) {
    Star *s = of;
    const char **p = star_room(s, (n + 1) * sizeof *p);
    for (size_t i = 0; i < n; i++) p[i] = make_word(STORE(s)->m, names[i]);
    const char *found = star_nearest(s, name, p, n);
    *long_ = found ? strlen(found) : 0;
    return found;
}
bool beast_winged(const RBeastRecipe *r);                       // beast/beast.h, whose names and all.h's do not go together
static bool winged(void *of, const RBeastRecipe *b) { (void)of; return beast_winged(b); }
const StuffHelp make_stuffs = {.guess = make_guess, .winged = winged};

// ---- calls
static bool render(Star *s, Text ask) { return ask_good(s, STORE(s)->m, ask); }
static Flatwork flatwork(void) { return flat_work(1); }
static CallRegions regions_of(Star *s, const Letters *l) {
    CallRegions out = {0};
    for (size_t i = 0; i < l->n; i++) {
        CallRegion r = {.outer = l->p[i].outer};
        for (size_t k = 0; k < l->p[i].holes.n; k++) PUSH(STORE(s)->m, r.holes, l->p[i].holes.p[k]);
        PUSH(STORE(s)->m, out, r);
    }
    return out;
}
static bool well(Star *s, Why why) { if (why) star_fail(s, "%s", why); return !why; }
static bool text(Star *s, Text t, double size, Text font, double spacing, double align, double wide, CallRegions *out) {
    Mem *m = STORE(s)->m;
    Letters l = {0};
    Flatwork flat = flatwork();
    if (!well(s, letter_written_n(m, t.p, t.n, size, make_word(m, font), spacing, align, wide, &make_fonts, &flat, &l))) return false;
    *out = regions_of(s, &l);
    return true;
}
static bool svg(Star *s, Text d, RRealOpt size, RD2sList *out) {
    Mem *m = STORE(s)->m;
    Flats l = {0};
    Maybe large = {size.is, size.v};
    if (!well(s, letter_svg_n(m, d.p, d.n, size.is ? &large : NULL, &l))) return false;
    *out = (RD2sList){0};
    for (size_t i = 0; i < l.n; i++) PUSH(m, *out, l.p[i]);
    return true;
}
static bool regions(Star *s, RD2sList loops, CallRegions *out) {
    Mem *m = STORE(s)->m;
    Flats l = {0};
    Flatwork flat = flatwork();
    for (size_t i = 0; i < loops.n; i++) PUSH(m, l, loops.p[i]);
    Letters all = letter_regions(m, l, &flat);
    *out = regions_of(s, &all);
    return true;
}
/// A shape made while its recipe still runs, for `with`; what is told of it begins with the call's name, and `instead` says what to ask later.
static bool made_now(Star *s, const RShape *of, const char *call, const char *instead, bool (*with)(Star *s, const Mesh *m, void *to), void *to) {
    MakeTool *t = make_tool(s);
    MakeNeeds n;
    Mem own;
    mem_open(&own);
    make_needs(&n, t, t->threads);
    make_cloths(&n, STORE(s));
    Shape shape = make_shape(&own, of, &n.kit);
    Mesh m;
    Why why = shape_mesh(&own, &shape, &n.by, &m);
    RTexts files = {0};
    recipe_adopted(&own, of, &files);
    if (why && files.n) star_fail(s, "%s(): %t is read after the recipe has run; build it once and ask %s", call, files.p[0], instead);
    else if (why) star_fail(s, "%s", why);
    const bool well_ = !why && with(s, &m, to);
    make_needs_done(&n);
    mem_close(&own);
    return well_;
}
static bool box_of(Star *s, const Mesh *m, void *to) {
    (void)s;
    D3 *corners = to;
    Box3 box = {0};
    if (mesh_box(m, &box)) for (int k = 0; k < 3; k++) { corners[0].c[k] = (double)box.lo.c[k]; corners[1].c[k] = (double)box.hi.c[k]; }
    else corners[0] = corners[1] = (D3){{0., 0., 0.}};
    return true;
}
static bool bounds(Star *s, const RShape *of, D3 corners[2]) { return made_now(s, of, "bounds", "art_query {\"bbox\": \"SM_X\"}, or art_adopt, which says size_m", box_of, corners); }

static bool tris_of(Star *s, const Mesh *m, void *to) {
    Tri3s *out = to; Mem own; mem_open(&own);
    const Mesh cut = mesh_triangulate(&own, m);
    for (size_t i = 0; i + 2 < cut.corners.n; i += 3) PUSH(STORE(s)->m, *out, (Tri3){{AT(cut.at, AT(cut.corners, i)), AT(cut.at, AT(cut.corners, i + 1)), AT(cut.at, AT(cut.corners, i + 2))}});
    mem_close(&own);
    return true;
}
static bool tops(Star *s, const RShapes *of, GoodsTops *out) {
    Tri3s all = {0};
    for (size_t i = 0; i < of->n; i++) if (!made_now(s, &of->p[i], "room.stock", "art_query {\"bbox\": \"SM_X\"}", tris_of, &all)) return false;
    goods_tops(STORE(s)->m, &all, out);
    return true;
}

/// A solid that on() was asked of. Asked again, its triangles are kept with a tree over them: a recipe that puts things on a big solid asks
/// hundreds of times. `of`: where the recipe's solid lies, which nothing changes; `wide`: how far from the middle of the world it reaches.
typedef struct MakeRays { const RShape *of; bool kept; Tri3s tris; Boxes boxes; Box3 box; double wide; struct MakeRays *next; } MakeRays;
enum { RAYS_KEPT = 6000000 };          // triangles of one recipe, some 400 MB with their trees: past it each ray goes through all of them
typedef struct { const RShape *of; D3 from, way; bool *missed; Xf *out; } Ray;
typedef struct { const Tri3 *tris; D3 from, way, out; double best, slack; uint32_t which; } Meeting;
static void meet(Meeting *r, uint32_t i) {
    const D3 a = wide(r->tris[i].p[0]), e = dsub(wide(r->tris[i].p[1]), a), f = dsub(wide(r->tris[i].p[2]), a), p = dcross(r->way, f), q = dsub(r->from, a), k = dcross(q, e), n = dcross(e, f);
    const double det = ddot(e, p), u = ddot(q, p) / det, v = ddot(r->way, k) / det, t = ddot(f, k) / det;
    // On an edge between two one of them has it, whatever is lost in the last digit; of two as near, the one that comes first.
    if (fabs(det) > 1e-12 * dlen(n) && u >= -1e-9 && v >= -1e-9 && u + v <= 1. + 1e-9 && t >= 0. && (t < r->best || (t == r->best && i < r->which))) { r->best = t; r->out = n; r->which = i; }
}
static float met_box(void *to, uint32_t i, float far) { Meeting *r = to; meet(r, i); return r->best < INFINITY ? leastf(far, (float)(r->best + r->slack)) : far; }
static bool met_by(Star *s, const MakeRays *k, const Ray *r) {
    Meeting m = {.tris = k->tris.p, .from = r->from, .way = dmul(r->way, 1. / dlen(r->way)), .best = INFINITY, .which = UINT32_MAX, .slack = k->wide * 1e-4};
    // The tree is asked in small numbers: from far off they are too coarse for the room its boxes were given.
    if (k->kept && dlen(r->from) < k->wide * 64.) boxes_walk(&k->boxes, line_small(m.from), line_small(m.way), FLT_MAX, met_box, &m);
    else for (size_t i = 0; i < k->tris.n; i++) meet(&m, (uint32_t)i);
    if (!(m.best < INFINITY)) {
        if (r->missed) { *r->missed = true; return true; }
        const V3 lo = k->box.lo, hi = k->box.hi;
        char said[400];
        snprintf(said, sizeof said, "on(): nothing of it lies that way from (%g, %g, %g): it goes from (%.4g, %.4g, %.4g) to (%.4g, %.4g, %.4g); with miss=None it answers None there", r->from.c[0], r->from.c[1], r->from.c[2], (double)lo.c[0], (double)lo.c[1], (double)lo.c[2], (double)hi.c[0], (double)hi.c[1], (double)hi.c[2]);
        star_fail(s, "%s", said);
        return false;
    }
    const D3 at = dadd(r->from, dmul(m.way, m.best)), z = dmul(m.out, 1. / dlen(m.out)), up = fabs(z.c[2]) > .999 ? d3(0., 1., 0.) : d3(0., 0., 1.);
    D3 x = dcross(up, z);
    x = dmul(x, 1. / dlen(x));
    const D3 y = dcross(z, x);
    for (int i = 0; i < 3; i++) { r->out->m[i][0] = x.c[i]; r->out->m[i][1] = y.c[i]; r->out->m[i][2] = z.c[i]; r->out->m[i][3] = at.c[i]; }
    return true;
}
static bool asked_of(Star *s, const Mesh *of, void *to) {
    const Ray *r = to;
    CallStore *in = STORE(s);
    MakeRays *known = in->rays, one = {.of = r->of};
    size_t kept = 0;
    for (const MakeRays *k = known; k; k = k->next) kept += k->tris.n;
    while (known && known->of != r->of) known = known->next;
    if (!mesh_box(of, &one.box)) { star_fail(s, "on(): there is nothing of the solid"); return false; }
    for (int k = 0; k < 3; k++) one.wide = most(one.wide, (double)mostf(fabsf(one.box.lo.c[k]), fabsf(one.box.hi.c[k])));
    Mem own;
    mem_open(&own);
    const Mesh cut = mesh_triangulate(&own, of);
    // The first time none is made: for one ray no tree is worth it.
    const bool keep = known && kept + cut.corners.n / 3 <= RAYS_KEPT;
    Mem *m = keep ? in->m : &own;
    one.tris = mesh_tri3s(m, cut.at, cut.corners);
    if (keep) {
        Box3s boxes = {0};
        const float room = (float)(one.wide * 4e-5);
        for (size_t i = 0; i < one.tris.n; i++) {
            const Tri3 t = AT(one.tris, i);
            const V3 by = v3(room, room, room);
            PUSH(&own, boxes, ((Box3){sub(lower(t.p[0], lower(t.p[1], t.p[2])), by), add(upper(t.p[0], upper(t.p[1], t.p[2])), by)}));
        }
        one.boxes = boxes_new(m, boxes, in->help->threads);
        one.kept = true;
        one.next = known->next;
        *known = one;
    } else if (!known) {
        size_t cap = 0;
        MakeRays *put = mem_grow(in->m, NULL, &cap, 1, sizeof *put);
        *put = (MakeRays){.of = r->of, .next = in->rays};
        in->rays = put;
    }
    const bool well_ = met_by(s, &one, r);
    mem_close(&own);
    return well_;
}
static bool on(Star *s, const RShape *of, D3 from, D3 way, bool *missed, Xf *out) {
    Ray r = {of, from, way, missed, out};
    for (const MakeRays *k = STORE(s)->rays; k; k = k->next) if (k->of == of && k->kept) return met_by(s, k, &r);
    return made_now(s, of, "on", "art_query {\"ray\": {\"from\": [..], \"dir\": [..]}}", asked_of, &r);
}

/// Solids let go of while the recipe runs. Kept on the shelf by all they are made of: a recipe runs again at each change of it.
static bool copied(Star *s, const Mesh *m, void *to) { *(Mesh *)to = mesh_triangulate(STORE(s)->m, m); return true; }
static bool fall(Star *s, const RShapes *things, const RShape *on_, const RFall *f, RPlaceds *out, Text *note) {
    static const char CALL_[] = "physics", LATER[] = "art_query {\"bbox\": \"SM_X\"}";
    MakeTool *t = make_tool(s);
    Mem *m = STORE(s)->m, own;
    typedef struct { uint32_t which, pad; D3 at, rot; } Lies;
    LIST(Lies, LiesList);
    LiesList lies = {0};
    mem_open(&own);
    RFall one = *f;
    one.span = (RSpan){0};
    ShelfKey key = shelf_key(CALL_, sizeof CALL_);
    const Text says = recipe_debug(&own, recipe_way_RFall(), &one), of = recipe_debug(&own, recipe_way_RShapes(), things), onto = on_ ? recipe_debug(&own, recipe_way_RShape(), on_) : (Text){0};
    key = shelf_key_with(&key, says.p, says.n); key = shelf_key_with(&key, of.p, of.n); key = shelf_key_with(&key, onto.p, onto.n);
    Bytes there = {0};
    ShelfRead r = {0};
    bool well_ = shelf_get(&own, &t->shelf, "fall", &key, &there);
    if (well_) { r = (ShelfRead){there.p, there.n}; well_ = SHELF_NEXT(&own, &r, lies); }
    if (!well_) {
        // Weights know things as large as a hand and up, held half a millimetre apart: what is smaller falls as if it were, and is then made small again.
        double size = 0.;
        Mesh *made_ = NULL;
        size_t cap = 0;
        const size_t n = things->n + (on_ != NULL);
        made_ = mem_grow(&own, NULL, &cap, n, sizeof *made_);
        FallThing *shop = NULL;
        cap = 0;
        shop = mem_grow(&own, NULL, &cap, n, sizeof *shop);
        const RTexts none = {0};
        well_ = true;
        for (size_t i = 0; i < n && well_; i++) {
            well_ = made_now(s, i < things->n ? &things->p[i] : on_, CALL_, LATER, copied, &made_[i]);
            Box3 box;
            if (well_ && i < things->n && mesh_box(&made_[i], &box)) size = most(size, (double)len(sub(box.hi, box.lo)));
        }
        const double by = within(0.25 / most(size, 1e-6), 1., 1e4);
        for (size_t i = 0; i < n && well_; i++) {
            const Xf large = xf_scale(d3(by, by, by));
            mesh_move(&own, &made_[i], &large);
            shop[i] = (FallThing){.name = i < things->n ? f->things.p[i] : f->on.v, .mesh = &made_[i], .mats = &none, .level = i == things->n};
        }
        for (int k = 0; k < 3; k++) { one.at.c[k] *= by; for (size_t i = 0; i < one.push.n && !k; i++) one.push.p[i].b = dmul(one.push.p[i].b, sqrt(by)); }
        for (int k = 0; k < 2; k++) one.wide.v.c[k] *= by;
        one.floor.v *= by;
        RPlaceds stood = {0}, rest = {0};
        RFalls falls = {0};
        RTexts said = {0};
        RSpan at = {0};
        const char *why = "", *fix = "";
        PUSH(&own, falls, one);
        if (on_) PUSH(&own, stood, ((RPlaced){.mesh = f->on.v}));
        if (well_ && !level_let_fall(&own, stood, falls, shop, n, t->threads, &rest, &said, &at, &why, &fix)) { star_fail(s, "%s", why); well_ = false; }
        for (size_t i = stood.n; i < rest.n && well_; i++) {
            Lies l = {.at = dmul(rest.p[i].at, 1. / by), .rot = rest.p[i].rot};
            for (size_t k = 0; k < rest.p[i].mesh.n; k++) l.which = l.which * 10 + (uint32_t)(rest.p[i].mesh.p[k] - '0');
            PUSH(&own, lies, l);
        }
        if (well_) { Bytes b = {0}; SHELF_LIST(&own, &b, lies); shelf_put(&t->shelf, "fall", &key, &b); }
    }
    for (size_t i = 0; i < lies.n && well_; i++) PUSH(m, *out, ((RPlaced){.mesh = AT(f->things, lies.p[i].which), .at = lies.p[i].at, .rot = lies.p[i].rot}));
    if (well_ && lies.n < f->n) *note = recipe_words(make_say(m, "%zu of %u fell past it and are left out: say a smaller wide=, or floor=", (size_t)f->n - lies.n, f->n));
    mem_close(&own);
    return well_;
}

static MatsLook look_of(const CallLook *l) {
    return (MatsLook){.kind = l->kind, .color = l->color, .wear = l->wear, .dirt = l->dirt, .age = l->age, .moss = l->moss, .damp = l->damp, .rough = l->rough, .scale = l->scale, .seed = l->seed, .rust = l->rust, .heat = l->heat,
        .boards = l->boards, .weave = l->weave, .under = l->under};
}
static bool paint(Star *s, Text name, const CallLook *l, RLayers *out) { MatsLook k = look_of(l); *out = (RLayers){0}; return mats_paint(STORE(s)->m, name, &k, out); }
static bool stuff(Star *s, Text name, RStuff *out) { return mats_stuff(STORE(s)->m, name, out); }
static void years(Star *s, const CallLook *l, RLayers *out) { MatsLook k = look_of(l); *out = (RLayers){0}; mats_years(STORE(s)->m, &k, out); }
static void burnt(Star *s, uint32_t seed, RLayers *out) { *out = (RLayers){0}; mats_burnt(STORE(s)->m, seed, out); }
static bool ready(Star *s, Text kind, RStuff *out) { (void)s; return stuff_like(kind, out); }

static void vehicle(Star *s, const RVehicleSpec *of, CallRoomParts *out) {
    Mem *m = STORE(s)->m;
    const Craft *c = vehicle_built(m, of);
    *out = (CallRoomParts){0};
    for (size_t i = 0; i < vehicle_parts(c); i++) {
        VehiclePart p = vehicle_part(c, i, of->kind, of->look.state);
        if (p.tris) PUSH(m, *out, (CallRoomPart){(uint16_t)i, recipe_words(p.mat), -1});
    }
}
static RLayers made(void *of, Mem *m, const char *name, const VehicleLook *l) {
    (void)of;
    MatsLook k = mats_usual();
    k.wear = l->wear; k.dirt = l->dirt; k.age = l->age; k.scale = l->scale; k.seed = l->seed;
    k.color = l->color; k.rough = l->rough; k.rust = l->rust;
    if (l->kind) k.kind = (RTextOpt){true, recipe_words(l->kind)};
    RLayers out = {0};
    mats_made(m, recipe_words(name), &k, &out);
    return out;
}

// ---- what is settled once a recipe has run
void make_vehicles(Star *s) {
    static const VehicleMats MATS = {.made = made, .grain = grain_number};
    CallStore *of = STORE(s);
    vehicle_settle(of->m, &of->recipe, &of->stuffs, &MATS);
}
void make_water(Star *s, const RWater *told, Text name, bool falls, RSpan span) {
    CallStore *of = STORE(s);
    RWater w = told ? *told : water_plain(name, falls, span);
    water_settle(of->m, &of->recipe, &w, &of->stuffs);
}
bool make_made(Star *s, RSpan *at, Text *why) {
    CallStore *of = STORE(s);
    StuffHelp h = make_stuffs;
    h.of = s;
    h.near = near_name;
    return stuff_settle(of->m, &of->recipe, &of->stuffs, &h, at, why);
}
Val make_over(Star *, Val, const Val *, const Native *), make_watery(Star *, Val, const Val *, const Native *), make_covering(Star *, Val, const Val *, const Native *);     // cover.c
void make_laid(Star *s, Text name, Text like, RSpan span), make_covered(Star *s);
static bool sounds(Text name, D3 *out) {
    const StuffGuess g = make_guess(NULL, name);
    *out = d3((double)g.color[0], (double)g.color[1], (double)g.color[2]);
    return !(g.color[0] == 0.6f && g.color[1] == 0.6f && g.color[2] == 0.6f) && !(g.glass > 0.f);
}
const CallHelp make_help = {.sounds = sounds, .render = render, .text = text, .svg = svg, .regions = regions, .bounds = bounds, .tops = tops, .on = on, .fall = fall, .paint = paint, .stuff = stuff, .years = years, .effect = make_effect, .burnt = burnt, .vehicle = vehicle, .ready = ready,
    .vehicles = make_vehicles, .water = make_water, .made = make_made, .tex_over = make_over, .tex_water = make_watery, .tex_cover = make_covering, .cover = make_laid, .covered = make_covered};
