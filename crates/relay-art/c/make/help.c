// What the calls of a recipe, and what settles it, ask of the parts whose C is made elsewhere (CallHelp), and what stuffs ask (StuffHelp).
#include "make/in.h"
#include "ask/good.h"
#include "call/line.h"
#include "drape/taut.h"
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
    if (!well(s, letter_tangled(m, l))) return false;
    Letters all = letter_regions(m, l, &flat);
    *out = regions_of(s, &all);
    return true;
}
static void not_now(Star *s, const RShape *of, const char *call, const char *instead, Why why) {
    RTexts files = {0};
    recipe_adopted(STORE(s)->m, of, &files);
    if (files.n) star_fail(s, "%s(): %t is read after the recipe has run; build it once and ask %s", call, files.p[0], instead);
    else star_fail(s, "%s", why);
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
    if (why) not_now(s, of, call, instead, why);
    const bool well_ = !why && with(s, &m, to);
    make_needs_done(&n);
    mem_close(&own);
    return well_;
}
void make_asked_done(MakeTool *t, uint64_t run) {
    pthread_mutex_lock(&t->asked_lock);
    for (size_t i = 0; i < MAKE_ASKED; i++) if (t->asked[i].run && (!run || t->asked[i].run == run)) { mem_close(&t->asked[i].mem); t->asked[i].run = 0; }
    pthread_mutex_unlock(&t->asked_lock);
}
static bool kept_of(Star *s, const Mesh *m, void *to) {
    MakeAsked *out = to;
    Mem own;
    mem_open(&own);
    const Mesh cut = mesh_triangulate(&own, m);
    out->any = mesh_box(m, &out->box);
    out->tree = bvh_new(&out->mem, mesh_tri3s(&own, cut.at, cut.corners), make_tool(s)->threads);
    mem_close(&own);
    return true;
}
/// The shape as it is asked about, for `with`: made the first time and kept. One is another when any of it lies elsewhere: what a run has said stays where it is.
static bool asked_of(Star *s, const RShape *of, const char *call, const char *instead, bool (*with)(Star *s, const MakeAsked *is, void *to), void *to) {
    MakeTool *t = make_tool(s);
    const uint64_t run = STORE(s)->id;
    pthread_mutex_lock(&t->asked_lock);
    for (size_t i = 0; i < MAKE_ASKED; i++) {
        MakeAsked *k = &t->asked[i];
        if (k->run != run || memcmp(&k->of, of, sizeof *of)) continue;
        k->used = ++t->asks;
        const bool good = with(s, k, to);
        pthread_mutex_unlock(&t->asked_lock);
        return good;
    }
    pthread_mutex_unlock(&t->asked_lock);
    MakeAsked new = {.run = run};
    memcpy(&new.of, of, sizeof *of);
    mem_open(&new.mem);
    if (!made_now(s, of, call, instead, kept_of, &new)) { mem_close(&new.mem); return false; }
    pthread_mutex_lock(&t->asked_lock);
    MakeAsked *at = &t->asked[0];
    for (size_t i = 1; i < MAKE_ASKED && at->run; i++) if (!t->asked[i].run || t->asked[i].used < at->used) at = &t->asked[i];
    if (at->run) mem_close(&at->mem);
    *at = new;
    at->used = ++t->asks;
    const bool good = with(s, at, to);
    pthread_mutex_unlock(&t->asked_lock);
    return good;
}
static bool box_of(Star *s, const MakeAsked *is, void *to) {
    (void)s;
    D3 *corners = to;
    for (int k = 0; k < 3; k++) { corners[0].c[k] = is->any ? (double)is->box.lo.c[k] : 0.; corners[1].c[k] = is->any ? (double)is->box.hi.c[k] : 0.; }
    return true;
}
static bool bounds(Star *s, const RShape *of, D3 corners[2]) { return asked_of(s, of, "bounds", "art_query {\"bbox\": \"SM_X\"}, or art_adopt, which says size_m", box_of, corners); }

typedef struct { D3s *lo, *hi; } Shells;
static bool shells_of(Star *s, const Mesh *m, void *to) {
    const Shells *o = to; V3s lo = {0}, hi = {0}; Mem own;
    mem_open(&own);
    make_shells(&own, m, &lo, &hi);
    for (size_t i = 0; i < lo.n; i++) { PUSH(STORE(s)->m, *o->lo, wide(lo.p[i])); PUSH(STORE(s)->m, *o->hi, wide(AT(hi, i))); }
    mem_close(&own);
    return true;
}
static bool shells(Star *s, const RShape *of, D3s *lo, D3s *hi) { return made_now(s, of, "take", "for its pieces: art_query {\"open\": \"SM_X\"}", shells_of, &(Shells){lo, hi}); }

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

/// What is chosen of a solid that is edited, made as far as it has come while its recipe still runs.
static bool chosen(Star *s, const RShape *of, const REditChoice *what, bool each, CallChosen *out) {
    MakeTool *t = make_tool(s);
    MakeNeeds n;
    Mem own;
    mem_open(&own);
    make_needs(&n, t, t->threads);
    make_cloths(&n, STORE(s));
    EditMesh e = {0};
    EditSeens seen = {0};
    EditXfs places = {0};
    Why why = make_edited(&n, &own, of, &n.by, &e);
    if (why) not_now(s, of, "list(), at", "art_query {\"bbox\": \"SM_X\"} for its places; words, near= and facing= choose without a list", why);
    else {
        const EditChoice c = make_choice(&own, what);
        why = edit_list(&own, &e, &c, &out->kind, &seen);
        if (!why) why = edit_places(&own, &e, &c, each, &places);
        if (why) star_fail(s, "%s", why);
    }
    for (size_t i = 0; !why && i < seen.n; i++) PUSH(STORE(s)->m, out->seen, (CallSeen){seen.p[i].id, seen.p[i].at, seen.p[i].way, seen.p[i].size, seen.p[i].n});
    for (size_t i = 0; !why && i < places.n; i++) PUSH(STORE(s)->m, out->places, places.p[i]);
    make_needs_done(&n);
    mem_close(&own);
    return !why;
}

typedef struct { D3 from, way; Xf *out; } Ray;
/// Whether that line may pass through the box, made a little larger: it is only asked so that few triangles are.
static bool past_box(const BvhNode *n, D3 from, D3 way) {
    double lo = 0., hi = INFINITY;
    for (int k = 0; k < 3; k++) {
        const double a = (double)n->lo.c[k], b = (double)n->hi.c[k], pad = 1e-6 * (1. + fabs(a) + fabs(b));
        if (fabs(way.c[k]) < 1e-300) { if (from.c[k] < a - pad || from.c[k] > b + pad) return false; continue; }
        const double x = (a - pad - from.c[k]) / way.c[k], y = (b + pad - from.c[k]) / way.c[k];
        lo = most(lo, least(x, y));
        hi = least(hi, most(x, y));
    }
    return lo <= hi;
}
static bool met_by(Star *s, const MakeAsked *is, void *to) {
    const Ray *r = to;
    const Box3 box = is->box;
    if (!is->any) { star_fail(s, "on(): there is nothing of the solid"); return false; }
    const D3 way = dmul(r->way, 1. / dlen(r->way));
    double best = INFINITY;
    uint32_t which = UINT32_MAX;
    D3 out = {0};
    Mem own;
    Ids todo = {0};
    mem_open(&own);
    if (is->tree.nodes.n) PUSH(&own, todo, 0);
    while (todo.n) {
        const BvhNode *n = &AT(is->tree.nodes, AT(todo, todo.n - 1));
        todo.n--;
        if (!past_box(n, r->from, way)) continue;
        if (!n->count) { PUSH(&own, todo, n->first); PUSH(&own, todo, n->right); continue; }
        for (uint32_t i = n->first; i < n->first + n->count; i++) {
            const uint32_t f_ = AT(is->tree.order, i);
            const Tri3 *t3 = &AT(is->tree.tris, f_);
            const D3 a = wide(t3->p[0]), e = dsub(wide(t3->p[1]), a), f = dsub(wide(t3->p[2]), a), p = dcross(way, f), q = dsub(r->from, a), k = dcross(q, e), z = dcross(e, f);
            const double det = ddot(e, p), u = ddot(q, p) / det, v = ddot(way, k) / det, t = ddot(f, k) / det;
            // On an edge between two one of them has it, whatever is lost in the last digit; as near, the first of them.
            if (fabs(det) > 1e-12 * dlen(z) && u >= -1e-9 && v >= -1e-9 && u + v <= 1. + 1e-9 && t >= 0. && (t < best || (t == best && f_ < which))) { best = t; out = z; which = f_; }
        }
    }
    mem_close(&own);
    if (!(best < INFINITY)) {
        const V3 lo = box.lo, hi = box.hi;
        char said[400];
        snprintf(said, sizeof said, "on(): nothing of it lies that way from (%g, %g, %g): it goes from (%.4g, %.4g, %.4g) to (%.4g, %.4g, %.4g)", r->from.c[0], r->from.c[1], r->from.c[2], (double)lo.c[0], (double)lo.c[1], (double)lo.c[2], (double)hi.c[0], (double)hi.c[1], (double)hi.c[2]);
        star_fail(s, "%s", said);
        return false;
    }
    const D3 at = dadd(r->from, dmul(way, best)), z = dmul(out, 1. / dlen(out)), up = fabs(z.c[2]) > .999 ? d3(0., 1., 0.) : d3(0., 0., 1.);
    D3 x = dcross(up, z);
    x = dmul(x, 1. / dlen(x));
    const D3 y = dcross(z, x);
    for (int k = 0; k < 3; k++) { r->out->m[k][0] = x.c[k]; r->out->m[k][1] = y.c[k]; r->out->m[k][2] = z.c[k]; r->out->m[k][3] = at.c[k]; }
    return true;
}
static bool on(Star *s, const RShape *of, D3 from, D3 way, Xf *out) { return asked_of(s, of, "on", "art_query {\"ray\": {\"from\": [..], \"dir\": [..]}}", met_by, &(Ray){from, way, out}); }

static bool kept_mesh(Star *s, const Mesh *m, void *to) { *(Mesh *)to = mesh_copy(STORE(s)->m, m); return true; }
static bool taut(Star *s, const CallTaut *of, D3s *out) {
    Mem *m = STORE(s)->m;
    Meshes on = {0};
    V3s through = {0};
    DrapeTaut t;
    if (of->on.n > DRAPE_BODIES) { star_fail(s, "path.taut() `on` has %i solids: %i at the most", (int64_t)of->on.n, (int64_t)DRAPE_BODIES); return false; }
    for (size_t i = 0; i < of->on.n; i++) { Mesh one; if (!made_now(s, &of->on.p[i], "path.taut", "relay-art taut, which reads files", kept_mesh, &one)) return false; PUSH(m, on, one); }
    for (size_t i = 0; i < of->through.n; i++) PUSH(m, through, line_small(of->through.p[i]));
    const V3 way = line_small(of->way);
    const Why why = drape_taut(m, on.p, on.n, through, of->sided ? &way : NULL, of->closed, (float)of->wide, (float)of->gap, (float)of->step, make_tool(s)->threads, &t);
    if (why) { star_fail(s, "path.taut(): %s", why); return false; }
    for (size_t i = 0; i < t.at.n; i++) PUSH(m, *out, wide(t.at.p[i]));
    return true;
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
static bool picture(Star *s, const char *path, Bytes *out, const char **why) { return make_read(STORE(s)->m, STORE(s)->help->root, path, out, why); }
const CallHelp make_help = {.picture = picture, .sounds = sounds, .render = render, .text = text, .svg = svg, .regions = regions, .bounds = bounds, .shells = shells, .tops = tops, .chosen = chosen, .on = on, .taut = taut, .paint = paint, .stuff = stuff, .years = years, .effect = make_effect, .burnt = burnt, .vehicle = vehicle, .ready = ready,
    .vehicles = make_vehicles, .water = make_water, .made = make_made, .tex_over = make_over, .tex_water = make_watery, .tex_cover = make_covering, .cover = make_laid, .covered = make_covered};

Ids make_kinds(Mem *m, const RAssetRecipe *a, const Mesh *of) {
    const Layer *l = mesh_layer(of, "part");
    Ids first = {0}, o = {0};
    if (!l || l->by != BY_FACE || l->data.kind != OF_U32 || l->data.u32.n != faces_of(of)) return o;
    for (size_t i = 0; i < a->parts.n; i++) {
        size_t k = 0;
        while (k < i && !(a->parts.p[k].mat.n == a->parts.p[i].mat.n && !memcmp(a->parts.p[k].mat.p, a->parts.p[i].mat.p, a->parts.p[i].mat.n))) k++;
        PUSH(m, first, (uint32_t)k);
    }
    SIZED(m, o, l->data.u32.n);
    for (size_t f = 0; f < o.n; f++) o.p[f] = l->data.u32.p[f] < first.n ? first.p[l->data.u32.p[f]] : 0;
    return o;
}
bool make_lost_much(Mem *m, const RAssetRecipe *a, const Mesh *whole, const Mesh *far, unsigned threads) {
    const SolidGones g = solid_gone(m, whole, far, make_kinds(m, a, whole), threads);
    for (size_t i = 0; i < g.n; i++) if (g.p[i].kind < a->parts.n && solid_broken(&g.p[i])) return true;
    return false;
}
