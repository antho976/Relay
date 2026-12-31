// Recipes that call everything there is, whole and spoilt, for the tools that find memory errors and threads that clash (check.sh).
//   test all <file>        each call of tests/c_recipe/calls.txt, and what comes of it printed, read back and made keys of
//   test spoil <file> <n>  n of them cut and mixed: each runs, or is refused with a reason
//   test race <file> <n>   n threads, each with all of them
//   test speed <file> <n>  a recipe's text, n times
//   test refused <file>    each call says what stands behind its " # ", and nothing else ends it; and where " || " follows, that is in its fix; " ;; " begins a new line
//   test shown <file>      every call that something must be said to has an example (call_EXAMPLES), and every example runs; the file: those with none
// run: all ../tests/c_recipe/calls.txt
// run: all ../tests/c_recipe/written.txt
// run: all ../tests/c_recipe/forged.txt
// run: all ../tests/c_recipe/worn.txt
// run: all ../tests/c_recipe/figure.txt
// run: all ../tests/c_recipe/clip.txt
// run: all ../tests/c_recipe/robots.txt
// run: all ../tests/c_recipe/serpents.txt
// run: all ../tests/c_recipe/posed.txt
// run: all ../tests/c_recipe/fish.txt
// run: all ../tests/c_recipe/insects.txt
// run: all ../tests/c_recipe/caves.txt
// run: all ../tests/c_recipe/cloth.txt
// run: all ../tests/c_recipe/clay.txt
// run: all ../tests/c_recipe/brushes.txt
// run: all ../tests/c_recipe/form.txt
// run: all ../tests/c_recipe/form_seen.txt
// run: all ../tests/c_recipe/far.txt
// run: all ../tests/c_recipe/goods.txt
// run: all ../tests/c_recipe/stages_written.txt
// run: all ../tests/c_recipe/opened_written.txt
// run: all ../tests/c_recipe/rigged.txt
// run: asked
// run: refused ../tests/c_recipe/refused.txt
// run: refused ../tests/c_recipe/mistakes.txt
// run: refused ../tests/c_recipe/far_refused.txt
// run: refused ../tests/c_recipe/goods_refused.txt
// run: refused ../tests/c_recipe/opened_refused.txt
// run: refused ../tests/c_recipe/rigged_refused.txt
// run: refused ../tests/c_recipe/posed_refused.txt
// run: refused ../tests/c_recipe/brushes_refused.txt
// run: shown ../tests/c_recipe/refused.txt
// run: spoil ../tests/c_recipe/opened_written.txt 300
// run: all ../tests/c_recipe/rolling.txt
// run: refused ../tests/c_recipe/refused_rolling.txt
// run: all ../tests/c_recipe/edit.txt
// run: refused ../tests/c_recipe/edit_refused.txt
// run: spoil ../tests/c_recipe/edit.txt 1500
// run: all ../tests/c_recipe/painting.txt
// run: refused ../tests/c_recipe/refused_painting.txt
// run: spoil ../tests/c_recipe/painting.txt 3000
// run: all ../tests/c_recipe/comb.txt
// run: refused ../tests/c_recipe/comb_refused.txt
// run: spoil ../tests/c_recipe/comb.txt 3000
// run: spoil ../tests/c_recipe/rolling.txt 2000
// run: spoil ../tests/c_recipe/calls.txt 6000
// run: spoil ../tests/c_recipe/figure.txt 3000
// run: spoil ../tests/c_recipe/clip.txt 3000
// run: spoil ../tests/c_recipe/robots.txt 300
// run: spoil ../tests/c_recipe/serpents.txt 1000
// run: spoil ../tests/c_recipe/posed.txt 1500
// run: spoil ../tests/c_recipe/fish.txt 300
// run: spoil ../tests/c_recipe/insects.txt 300
// run: spoil ../tests/c_recipe/caves.txt 1500
// run: spoil ../tests/c_recipe/cloth.txt 3000
// run: spoil ../tests/c_recipe/clay.txt 3000
// run: all ../tests/c_recipe/pictures.txt
// run: refused ../tests/c_recipe/pictures_refused.txt
// run: spoil ../tests/c_recipe/pictures.txt 400
// run: spoil ../tests/c_recipe/brushes.txt 3000
// run: spoil ../tests/c_recipe/form.txt 600
// run: spoil ../tests/c_recipe/form_seen.txt 300
// run: spoil ../tests/c_recipe/far.txt 600
// run: spoil ../tests/c_recipe/goods.txt 300
// run: spoil ../tests/c_recipe/rigged.txt 2000
// run: spoil ../tests/c_recipe/stages_written.txt 1500
// run: spoil ../tests/c_recipe/written.txt 500
// run: spoil ../tests/c_recipe/forged.txt 3000
// run: spoil ../tests/c_recipe/worn.txt 3000
// run: all ../tests/c_recipe/struck.txt
// run: refused ../tests/c_recipe/struck_refused.txt
// run: spoil ../tests/c_recipe/struck.txt 2000
// threads: race ../tests/c_recipe/calls.txt 4
// threads: race ../tests/c_recipe/worn.txt 4
// threads: race ../tests/c_recipe/cloth.txt 4
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "call/in.h"
#include "file/png.h"

void cavern_help(Star *s, const RCave *c, CallCavern *out);      // cave/help.h, whose own names are not for here
uint32_t crypt_parts(Text what);

// ---- what is worked out elsewhere, made up here
static bool any_ask(Star *s, Text ask) { if (ask.n > 4000) star_fail(s, "too much to draw"); return ask.n <= 4000; }
static bool any_effect(Star *s, Text ask, Text name) { (void)name; return any_ask(s, ask); }
static D2s square(Star *s, double at) { D2s o = {0}; for (int i = 0; i < 4; i++) ADD(o, (D2){{at + (i == 1 || i == 2), at + (i > 1)}}); return o; }
static bool any_text(Star *s, Text text, double size, Text font, double spacing, double align, double wide, CallRegions *out) {
    (void)font; (void)spacing; (void)align; (void)wide;
    for (size_t i = 0; i < text.n && i < 50; i++) { CallRegion r = {.outer = square(s, (double)i * size)}; ADD(*out, r); }
    return true;
}
static bool any_svg(Star *s, Text d, RRealOpt size, RD2sList *out) { (void)size; if (!d.n) { star_fail(s, "no path"); return false; } ADD(*out, square(s, 0.)); return true; }
static bool any_regions(Star *s, RD2sList loops, CallRegions *out) { for (size_t i = 0; i < loops.n; i++) { CallRegion r = {.outer = loops.p[i]}; ADD(*out, r); } return true; }
static RLayers coat(Star *s) { RLayers o = {0}; call_read(s, recipe_way_RLayers(), recipe_words("[]"), &o); return o; }
static bool any_paint(Star *s, Text name, const CallLook *look, RLayers *out) { (void)look; *out = coat(s); return !recipe_is(name, "oak") && !recipe_is(name, "zz"); }
static bool any_stuff(Star *s, Text name, RStuff *out) { (void)s; *out = (RStuff){.name = name, .sheen = .5}; return recipe_is(name, "veil") || recipe_is(name, "leaf") || recipe_is(name, "foliage"); }
static void any_years(Star *s, const CallLook *look, RLayers *out) { (void)look; *out = coat(s); }
static void any_burnt(Star *s, uint32_t seed, RLayers *out) { (void)seed; *out = coat(s); }
static void any_room(Star *s, const RRoomPiece *of, CallRoom *out) {
    static const char *const OF[] = {"Wood", "Glass", "Wood", "Drape"};
    for (uint8_t i = 0; i < 4; i++) { CallRoomPart p = {i, recipe_words(OF[i]), i == 2 ? 0 : i == 3 ? 1 : -1}; ADD(out->parts, p); ADD(out->mats, p); }
    ADD(out->movers, ((CallMover){recipe_words("Door"), d3(0., 0., 1.), d3(0., 0., 1.), false, 90., d3(0., 0., 0.), d3(1., .1, 2.)}));
    ADD(out->movers, ((CallMover){recipe_words("Drawer"), d3(0., 0., 1.), d3(0., 1., 0.), true, .4, d3(0., 0., 0.), d3(.4, .1, .2)}));
    if (recipe_is(of->what, "bed")) ADD(out->covers, ((CallPart){recipe_words("Linen"), {.is = SHAPE_BOX}}));
    out->hi = of->size;
}
static bool any_room_stuff(Star *s, Text name, const CallLooks *l, RStuff *out) { (void)s; *out = (RStuff){.name = name, .rough = {true, l->age}}; return recipe_is(name, "Glass"); }
static bool any_room_coats(Star *s, Text name, const CallLooks *l, RLayers *out) { (void)l; *out = coat(s); return !recipe_is(name, "Glass"); }
static bool any_room_sheen(Star *s, Text name, RStuff *out) { (void)s; *out = (RStuff){.name = name}; return recipe_is(name, "Drape"); }
static void any_whole(Star *s, Text kind, D2 size, uint64_t seed, CallWhole *out) {
    CallItem i = {.name = recipe_words("Bed"), .piece = {.what = recipe_words("bed"), .kind = kind, .style = recipe_words("worn"), .size = d3(size.c[0], 1., 1.), .seed = seed}, .size = 1024};
    ADD(i.at, ((RReal4){{1., 2., 0., 90.}}));
    ADD(out->items, i);
    ADD(out->renders, ((CallAsk){recipe_words("OfficeDay"), recipe_words("{\"of\": \"level\"}")}));
}
static void any_vehicle(Star *s, const RVehicleSpec *of, CallRoomParts *out) { ADD(*out, ((CallRoomPart){0, of->kind, -1})); ADD(*out, ((CallRoomPart){3, recipe_words("Rubber"), -1})); }
static bool any_ready(Star *s, Text kind, RStuff *out) { (void)s; (void)kind; *out = (RStuff){.color = {true, d3(.1, .3, .05)}, .other = {true, d3(.2, .4, .1)}, .sheen = 1.}; return true; }
static void any_cover(Star *s, Text name, Text like, RSpan span) {
    RCover c = {.name = name, .span = span}; CallStore *of = star_of(s);
    (void)like;
    for (int i = 0; i < 2; i++) { RCoat one = {.tile = recipe_words(i ? "T_Rock2" : "T_Rock"), .mean = {{.3, .2, .1, .9}}}; ADD(c.coats, one); PUSH(of->m, of->recipe.tiles, ((RTile){.name = one.tile, .size = 1024, .metres = 2. + i, .layers = coat(s)})); }
    PUSH(of->m, of->recipe.covers, c);
}
static void any_covered(Star *s) { (void)s; }
static Val any_tex(CALL_ARGS) {
    (void)self;
    CallStore *all = star_of(s); const Val *p; size_t n = 0; Text name = recipe_words("Rock");
    if (star_items(s, a[0], &p, &n) && n && is_text(p[0])) name = said(p[0]);
    if (!strcmp(of->name, "water")) PUSH(all->m, all->recipe.waters, ((RWater){.name = name, .clear = 1.})); else any_cover(s, name, name, here(s));
    return star_none();
}
static void any_vehicles(Star *s) { (void)s; }
static void any_water(Star *s, const RWater *told, Text name, bool falls, RSpan span) { RStuff o = {.name = told ? told->name : name, .sheer = falls ? .3 : 0., .span = span}; CallStore *of = star_of(s); PUSH(of->m, of->stuffs, o); }
static bool any_made(Star *s, RSpan *at, Text *why) { CallStore *of = star_of(s); for (size_t i = 0; i < of->recipe.assets.n; i++) of->recipe.assets.p[i].stuffs = of->stuffs; (void)at; (void)why; return true; }
static const char PHOTOS[] = "{\"1\": {\"from\": [0.1, -1, 0.2], \"right\": [1, 0, 0], \"up\": [0, 0, 1], \"back\": [0, -1, 0], \"f\": 3000, \"c\": [640, 800], \"away\": 1, \"mid\": \"x\", \"points\": {\"ear_l\": [0.03, 0.02, 0.26], \"beak\": [0, -0.08, 0.17]}, \"seen\": {\"eye_l\": [700, 640], \"ear_l\": [720, 560], \"ear_r\": [560, 565], \"nose\": [640, 700], \"paw_l\": [690, 1300], \"paw_r\": [600, 1300], \"beak\": [630, 900]}},"
    "\"2\": {\"from\": [-1, 0, 0.2], \"right\": [0, -1, 0], \"up\": [0, 0, 1], \"back\": [-1, 0, 0], \"f\": 3000, \"c\": [640, 800], \"away\": 1, \"mid\": \"x\", \"points\": {\"beak\": [0, -0.08, 0.17]}}, \"bad\": {\"from\": [0, 1]}}";
static bool any_on(Star *s, const RShape *of, D3 from, D3 way, Xf *out) { (void)of; if (way.c[2] > 0.) star_fail(s, "nothing that way"); *out = (Xf){{{1., 0., 0., from.c[0]}, {0., 1., 0., from.c[1]}, {0., 0., 1., 0.}}}; return way.c[2] <= 0.; }
static bool any_tops(Star *s, const RShapes *of, GoodsTops *out) { for (int i = 0; i < 3; i++) ADD(*out, ((GoodsTop){{{-.4, -.15}}, {{.4, .15}}, .1 + i * .4 + (double)of->n * 0., i < 2 ? .38 : 9.})); return true; }
/// Two pictures: something high with a head, and the same from its side; any other file is not there.
static bool any_picture(Star *s, const char *path, Bytes *out, const char **why) {
    enum { SIDE = 48 };
    const bool side = strstr(path, "side") != NULL;
    Mem *m = store(s)->m; Bytes px = {0}; Wrong w;
    if (!side && !strstr(path, "front")) { *why = "no such picture"; return false; }
    SIZED(m, px, (size_t)SIDE * SIDE * 4);
    for (int i = 0; i < SIDE * SIDE; i++) {
        const int x = i % SIDE - SIDE / 2, y = i / SIDE;
        const uint8_t in = (y >= 14 && y < 44 && abs(x) < (side ? 6 : 11)) || (y >= 4 && y < 14 && (side ? x > -4 && x < 9 : abs(x) < 5)) ? 255 : 0, c[4] = {in, in, in, in};
        memcpy(&px.p[(size_t)i * 4], c, 4);
    }
    if (!png_write(m, &(PngAsk){.wide = SIDE, .high = SIDE, .kind = PNG_RGBA, .bits = 8}, px.p, px.n, out, &w)) give_up("a picture");
    return true;
}
/// The line as it was given: what it lies on is made by none of these.
static bool any_taut(Star *s, const CallTaut *of, D3s *out) { (void)s; *out = of->through; return true; }
static const CallHelp HELP = {.picture = any_picture, .taut = any_taut, .tops = any_tops, .on = any_on, .photos = {PHOTOS, sizeof PHOTOS - 1}, .ready = any_ready, .cover = any_cover, .covered = any_covered, .tex_over = any_tex, .tex_cover = any_tex, .tex_water = any_tex, .vehicles = any_vehicles, .water = any_water, .made = any_made, .render = any_ask, .text = any_text, .svg = any_svg, .regions = any_regions, .paint = any_paint, .stuff = any_stuff, .years = any_years, .effect = any_effect, .burnt = any_burnt, .cavern = cavern_help, .crypt = crypt_parts, .room = any_room, .room_stuff = any_room_stuff, .room_coats = any_room_coats, .room_sheen = any_room_sheen, .room_whole = any_whole, .vehicle = any_vehicle};

// ---- the recipes
static const char BEFORE[] = "def keep(v):\n    k = type(v)\n    if k == \"solid\": a.add(v, \"Kept\")\n    elif k == \"field\": a.add(s.push(v * .001), \"Kept\")\n    elif k in (\"kit\", \"piece\"): a.add(v)\n    print(v)\na = Asset(\"SM_A\")\ns = solid.box((1, 1, 1))\na.add(s, \"First\")\nrng = Rng(\"x\")\nm = physics.sim(\"AN_M\")\n"
    "f = Figure(\"SK_F\")\ng = Figure(\"SK_G\").bone(\"pelvis\", at=(0, 0, 1)).bone(\"head\", \"pelvis\", at=(0, 0, 1.2)).bone(\"hand_l\", \"pelvis\").bone(\"foot_l\", \"pelvis\").plate(\"backplate\", \"Bronze\")\nw = Figure(\"SK_W\").gun(\"revolver\").armor([\"vambrace\", \"gauntlet\"], \"Steel\")\n";
typedef struct { const char *p; size_t n; } Line;
typedef struct { char *text; Line *line; size_t n; bool calls; } All;
static All load(const char *path) {
    FILE *f = fopen(path, "rb"); All a = {.calls = !strstr(path, "written")}; const char *cut = a.calls ? "\n" : "\n=====\n"; size_t k = strlen(cut);
    if (!f) { printf("no file %s\n", path); exit(1); }
    a.text = calloc(1, 1 << 20); a.line = calloc(4096, sizeof *a.line);
    if (!a.text || !a.line) exit(1);
    size_t n = fread(a.text, 1, (1 << 20) - 1, f); fclose(f);
    for (const char *p = a.text, *end = p + n; p < end && a.n < 4096;) { const char *to = strstr(p, cut); if (!to) to = end; if (to > p && (!a.calls || *p != '#')) a.line[a.n++] = (Line){p, (size_t)(to - p)}; p = to + k > end ? end : to + k; }
    return a;
}
/// A description as text and back, and its keys: how many bytes of text it was. 0: refused.
static size_t run(const char *text, size_t n, bool look, const CallHelp *help) {
    Mem m; mem_open(&m);
    StarRules rules = star_rules(); rules.steps = 200000; rules.seconds = 2.; rules.bytes = (size_t)64 << 20;
    CallStore said; CallWrong wrong = {0}; size_t size = 0;
    if (!look) size = call_eval(&m, &rules, text, n, help, &said, &wrong);
    else if (call_run(&m, &rules, text, n, help, &said, &wrong)) {
        Text t = recipe_debug(&m, recipe_way_RRecipe(), &said.recipe); size = t.n + 1;
        if (look) {
            RRecipe again;
            if (recipe_read(&m, recipe_way_RRecipe(), t, &again) && !recipe_alike(recipe_debug(&m, recipe_way_RRecipe(), &again), t)) give_up("read back as another recipe");
            (void)call_json_text(&m, recipe_way_RStuffs(), &said.stuffs);
            for (size_t i = 0; i < said.recipe.assets.n; i++) {
                const RAssetRecipe *a = &said.recipe.assets.p[i]; RecipeKey k = {{0}};
                for (size_t p = 0; p < a->parts.n; p++) k = recipe_part_key(&m, a->name, (uint32_t)p, 0, 0, &a->parts.p[p], NULL, 0);
                (void)recipe_asset_key(&m, a, &k, 1);
            }
            if (call_settle(&said, &wrong)) size += recipe_debug(&m, recipe_way_RRecipe(), &said.recipe).n;
            else if (!wrong.message.n) give_up("not settled, without a reason");
        }
    }
    if (size) {}
    else if (!wrong.message.n) give_up("refused without a reason");
    else if (getenv("CALL_TOLD") && look) printf("%.*s\n", (int)wrong.message.n, wrong.message.p);
    mem_close(&m);
    return size;
}
/// How many shapes a face is described with, whatever was asked for twice.
static size_t faces(const char *text) {
    Mem m; mem_open(&m); StarRules rules = star_rules(); CallStore said; CallWrong wrong = {0};
    if (!call_run(&m, &rules, text, strlen(text), &HELP, &said, &wrong)) give_up("a face was refused");
    const RFigureRecipe *f = &said.recipe.figures.p[0]; const size_t n = f->beast ? f->beast->shapes.n : f->human->shapes.n;
    mem_close(&m); return n;
}
/// `1 - field` is the field turned round, and not the field less one.
static void turned(void) {
    static const char *const SAID[] = {"1 - tex.axis(\"z\")", "tex.axis(\"z\").invert()", "tex.axis(\"z\") - 1"};
    Mem m; mem_open(&m); Text is[3];
    for (int i = 0; i < 3; i++) {
        char text[256]; StarRules rules = star_rules(); CallStore said; CallWrong wrong = {0};
        const int n = snprintf(text, sizeof text, "f = %s\na = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)).push(f), \"Steel\")\na.done()\n", SAID[i]);
        if (!call_run(&m, &rules, text, (size_t)n, &HELP, &said, &wrong)) { printf("%s: %.*s\n", SAID[i], (int)wrong.message.n, wrong.message.p); exit(1); }
        is[i] = recipe_debug(&m, recipe_way_RRecipe(), &said.recipe);
    }
    if (!recipe_alike(is[0], is[1]) || recipe_alike(is[0], is[2])) { puts("1 - field is not the field turned round"); exit(1); }
    mem_close(&m);
}
/// The bodies a line speaks of, by its first letter.
/// What is put round a beast's back goes round it as it lies, not along it.
static void level(void) {
    static const char SAID[] = "b = Figure(\"SK_B\").beast(\"wolf\")\nb.cord(\"M\", [b.ring(\"spine_02:.5\")])\n";
    Mem m; mem_open(&m); StarRules rules = star_rules(); CallStore said; CallWrong wrong = {0};
    if (!call_run(&m, &rules, SAID, sizeof SAID - 1, &HELP, &said, &wrong)) { printf("a ring round a beast: %.*s\n", (int)wrong.message.n, wrong.message.p); exit(1); }
    const RReal6Bools *l = &said.recipe.figures.p[0].panels.p[0].outline.p[0]; double lo = 1e9, hi = -1e9;
    for (size_t i = 0; i < l->n; i++) { lo = least(lo, l->p[i].a.c[5]); hi = most(hi, l->p[i].a.c[5]); }
    if (!(lo < -0.9 && hi > 0.9)) { printf("a ring round a beast lies along it: out of it from %g to %g in z\n", lo, hi); exit(1); }
    mem_close(&m);
}
static const char *before(Line l) {
    char c = l.n > 1 && l.p[1] == '.' ? l.p[0] : 0; bool on = l.n > 11 && (!strncmp(l.p, "tex.body(h", 10) || !strncmp(l.p, "tex.body(on=h", 13)), beast = l.n > 11 && !strncmp(l.p, "tex.body(b", 10);
    // Clothes name who wears them anywhere: `h` as a word, and not as the option `h=`.
    for (size_t i = 1; i + 1 < l.n && !on && !c && (l.p[0] == 'c' || l.p[0] == 't'); i++) on = l.p[i] == 'h' && strchr("=( [", l.p[i - 1]) && strchr(",)].", l.p[i + 1]);
    return c == 'c' ? "h = Figure(\"SK_H\").human()\nc = h.clip(\"Own\")\n" : c == 'h' || on ? "h = Figure(\"SK_H\").human()\n" : c == 'b' || beast ? "b = Figure(\"SK_B\").beast(\"wolf\")\n"
        : c == 'n' ? "n = Figure(\"SK_N\")\n" : c == 'k' ? "k = Figure(\"SK_K\").serpent(\"viper\").clip(\"Own\", fps=10)\n"
        : c == 'r' ? "r = Figure(\"SK_R\")\n" : c == 'w' && l.n > 7 && !strncmp(l.p, "w.swim(", 7) ? "w = Figure(\"SK_W\").fish(\"trout\", tris=9000).clip(\"Own\", fps=10)\n" : c == 'i' ? "i = Figure(\"SK_I\").insect(\"mantis\", tris=4000).clip(\"Own\", fps=10)\n" : c == 'm' && l.n > 8 && !strncmp(l.p, "m.robot(", 8) ? "m = Figure(\"SK_M\").robot(\"drone\", tris=13000, number=\"\").clip(\"Own\", fps=10)\n" : "";
}
static size_t one(const All *all, Line l, bool look, char *room, size_t cap) {
    int n = all->calls ? snprintf(room, cap, "%s%skeep(%.*s)\n", BEFORE, before(l), (int)l.n, l.p) : snprintf(room, cap, "%.*s\n", (int)l.n, l.p);
    return run(room, (size_t)n < cap ? (size_t)n : cap - 1, look, &HELP);
}
enum { ROOM = 1 << 16 };
static void every(const All *all, size_t *good, size_t *bytes) {
    char *room = malloc(ROOM);
    if (!room) exit(1);
    for (size_t i = 0; i < all->n; i++) { size_t n = one(all, all->line[i], true, room, ROOM); *good += n > 0; *bytes += n; }
    free(room);
}
static void *runs(void *of) { size_t good = 0, bytes = 0; every(of, &good, &bytes); return NULL; }
// ---- an example for every call
/// What the letters of the examples stand for, before one is run.
static const char LETTERS[] = "mat = tex.like(\"clay\")\na = Asset(\"SM_A\")\ns = solid.box((1, 1, 1))\na.add(s, \"Steel\")\none = s\nother = s\nbody = s\nground = s\nband = solid.box((.1, .1, .01), at=(0, 0, .5))\nkit = world.kit({\"Oak\": s})\nwood = s\nx = 1.\ny = 1.\nland = \"SM_A\"\nfield = tex.edge(.004)\nrng = Rng(\"x\")\n";
static const char *letter(const char *e) {
    static const struct { const char *of, *is; } FIRST[] = {
        {"f.mimic(", "f = Figure(\"SK_F\")\nf.add(s, \"Steel\")\n"},
        {"x.", "x = xf()\n"}, {"e.", "e = s.edit()\n"}, {"far.", "a.done()\n"}, {"k.", "k = world.pieces(\"Keep\", \"castle\", pieces=\"used\")\n"}, {"world.water", "land = world.terrain(200, 40, \"valley\", streams=[[(-90, 0), (90, 0)]])\n"}, {"c.robot", "f = Figure(\"SK_F\").robot(\"mech\")\nc = f.clip(\"C\")\n"}, {"c.serpent", "f = Figure(\"SK_F\").serpent(\"viper\")\nc = f.clip(\"C\")\n"}, {"c.bird", "f = Figure(\"SK_F\").bird(\"crow\")\nc = f.clip(\"C\")\n"}, {"c.insect", "f = Figure(\"SK_F\").insect(\"ant\", tris=4000)\nc = f.clip(\"C\")\n"},
        {"c.", "f = Figure(\"SK_F\").human()\nc = f.clip(\"C\", 2)\nc.scene({\"cup\": s})\n"}, {"m.", "m = physics.sim(\"AN_M\")\nm.add(a, at=(0, 0, 2), name=\"SM_A\")\n"}, {"p.", "p = world.place(a, eye=(0, -90), look=(0, 0))\n"},
        {"a.stages", "a.done()\n"}, {"s.over", "s = solid.pictures({\"front\": \"front.png\"}, height=1)\n"},
        // What a body is made by comes first on a figure.
        {"f.bones", "f = Figure(\"SK_F\").human()\n"}, {"f.skeleton", NULL}, {"f.human", NULL}, {"f.beast", NULL}, {"f.bird", NULL}, {"f.robot", NULL}, {"f.serpent", NULL}, {"f.fish", NULL}, {"f.insect", NULL}, {"f.vehicle", NULL}, {"f.gun", NULL}, {"f.bone", NULL}, {"f.base", NULL}, {"f.rig", NULL}, {"forge.rig", NULL}};
    for (size_t i = 0; i < COUNT(FIRST); i++) if (!strncmp(e, FIRST[i].of, strlen(FIRST[i].of))) return FIRST[i].is ? FIRST[i].is : "f = Figure(\"SK_F\")\n";
    return !strncmp(e, "f.saddle", 8) ? "f = Figure(\"SK_F\").beast(\"horse\")\n" : "f = Figure(\"SK_F\").human()\n";
}
static bool told_of(const char *text, Text *why, Mem *m, CallWrong *wrong) {
    StarRules rules = star_rules(); CallStore said;
    const bool ran = call_eval(m, &rules, text, strlen(text), &HELP, &said, wrong);
    *why = wrong->message;
    return !ran;
}
static int shown(void) {
    static char room[ROOM]; size_t asked = 0; int bad = 0;
    for (size_t i = 0; i < call_N_EXAMPLES; i++) {
        const char *e = call_EXAMPLES[i]; Mem m; CallWrong wrong = {0}; Text why;
        if (strstr(e, "art/in/") || strstr(e, "\"photo:")) continue;                             // a file that is not there
        mem_open(&m);
        const bool first = !strncmp(e, "look(", 5);                       // before everything
        snprintf(room, ROOM, "%s%s%s\n", first ? "" : LETTERS, first ? "" : letter(e), e);
        // What only the whole program has is not said to be wrong.
        if (told_of(room, &why, &m, &wrong) && !(why.n > sizeof CALL_LATER && !memcmp(why.p, CALL_LATER, sizeof CALL_LATER - 1))) { printf("the example %s\n  says: %.*s\n", e, (int)why.n, why.p); bad = 1; }
        mem_close(&m);
    }
    // And each call with nothing said to it is answered with one.
    static const char *const NONE[] = {"cloth", "json", "math"};
    for (size_t i = 0; i < call_N_SPACES + call_N_KINDS; i++) {
        const bool kind = i >= call_N_SPACES; const CallNames *of = kind ? &call_KINDS[i - call_N_SPACES] : &call_SPACES[i]; bool skip = false;
        for (size_t k = 0; k < COUNT(NONE); k++) skip |= !strcmp(NONE[k], of->name);
        for (size_t k = 0; k < of->n && !skip; k++) {
            const char *who = !kind ? of->name : !strcmp(of->name, "Asset") ? "a" : !strcmp(of->name, "Figure") ? "f" : !strcmp(of->name, "Sim") ? "m" : !strcmp(of->name, "clip") ? "c" : !strcmp(of->name, "edit") ? "e" : "s"; char call[96]; Mem m; CallWrong wrong = {0}; Text why;
            snprintf(call, sizeof call, "%s.%s", who, of->of[k]);
            if (!strcmp(call, "s.frill") || !strcmp(call, "s.row")) continue;                      // of cloth
            mem_open(&m);
            snprintf(room, ROOM, "%s%s%s()\n", LETTERS, letter(call), call); asked++;
            if (told_of(room, &why, &m, &wrong) && !wrong.fix.is && (memmem(why.p, why.n, "() needs `", 10) || (why.n > 18 && !memcmp(why.p, "Missing parameter `", 19)))) { printf("%s() has no example\n  says: %.*s\n", call, (int)why.n, why.p); bad = 1; }
            mem_close(&m);
        }
    }
    // The names as relay_art.py has them: two lines of Python, every quote in them shut.
    Mem m;
    mem_open(&m);
    const Text py = call_for_python(&m);
    size_t quotes = 0;
    for (size_t i = 0; i < py.n; i++) { if (py.p[i] == '\\') i++; else quotes += py.p[i] == '"'; }
    static const char *const WANTS[] = {"_CALLS = {\"m\": \"add ", "\n_MEANT = {\"m\": {", "\"decimate\": \"s.fewer(tris=2000)\"", " comb "};
    for (size_t i = 0; i < COUNT(WANTS); i++) if (!memmem(py.p, py.n, WANTS[i], strlen(WANTS[i]))) { printf("the names for Python lack %s\n", WANTS[i]); bad = 1; }
    if (quotes % 2 || py.p[py.n - 1] != '}') { puts("the names for Python end in the midst"); bad = 1; }
    mem_close(&m);
    if (!bad) printf("%zu examples run, %zu calls asked with nothing said\n", call_N_EXAMPLES, asked);
    return bad;
}
// ---- a game's own look
static void looks(void) {
    static const struct { const char *game, *text, *is, *says; } ONES[] = {
        {"look(kind=\"toon\", ink=0.01)", "a = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)), \"Steel\")\na.done()\n", "toon", NULL},
        {"look(kind=\"toon\")", "look(\"voxel\", cell=.1)\na = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)), \"Steel\")\na.done()\n", "voxel", NULL},
        {"look(kind=\"toon\")", "look(\"real\")\na = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)), \"Steel\")\na.done()\n", NULL, NULL},
        {"look(kind=\"toon\", leave=[\"SM_A\"])", "a = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)), \"Steel\")\na.done()\n", NULL, NULL},
        {"look(kind=\"toons\")", "a = Asset(\"SM_A\")\n", NULL, "[look] of art.toml: there is no look \"toons\"; did you mean \"toon\"?"},
        {"look(kind=\"toon\", width=2)", "a = Asset(\"SM_A\")\n", NULL, "[look] of art.toml: "},
        {"", "a = Asset(\"SM_A\")\nlook(\"toon\")\n", NULL, "before the first Asset()"},
        {"", "look(\"toon\")\nfolk.crowd(\"Few\", 2)\n", NULL, NULL},
        {"", "look(\"toon\", leave=[\"Few\"])\nfolk.crowd(\"Few\", 2)\n", NULL, NULL},
        {"", "look(\"toon\")\nlook(\"clay\")\n", NULL, "look() was said already"},
        {"", "look(\"paper\", cell=.1)\n", NULL, "`cell` is of"},
        {"", "look(\"lowpoly\", palette=\"autum\")\n", NULL, "did you mean \"autumn\"?"},
        {"", "look(\"lowpoly\", palette=[\"#fff\"])\n", NULL, "2 to 64 colours"},
        {"", "look(\"retro\", size=100)\n", NULL, "16, 32, 64"},
        {"", "look(\"toon\", steps=9)\n", NULL, "1 to 8"},
        {"", "look(\"toon\", ink=float(\"nan\"))\n", NULL, "`ink` is"},
        {"", "look(\"toon\", leave=[\"SM_B\"])\na = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)), \"Steel\")\na.done()\n", NULL, "SM_B"},
    };
    for (size_t i = 0; i < COUNT(ONES); i++) {
        Mem m; mem_open(&m); StarRules rules = star_rules(); CallStore said; CallWrong wrong = {0};
        CallHelp help = HELP; help.look = (Text){ONES[i].game, strlen(ONES[i].game)};
        const bool ran = call_run(&m, &rules, ONES[i].text, strlen(ONES[i].text), &help, &said, &wrong) && call_settle(&said, &wrong);
        bool warned = false;
        for (size_t k = 0; ran && ONES[i].says && k < said.recipe.warnings.n; k++) { const Text *w = &said.recipe.warnings.p[k].message; warned |= memmem(w->p, w->n, ONES[i].says, strlen(ONES[i].says)) != NULL; }
        if (warned) { mem_close(&m); continue; }
        if (ran != !ONES[i].says || (ONES[i].says && !memmem(wrong.message.p, wrong.message.n, ONES[i].says, strlen(ONES[i].says)))) { printf("%s, and %s  should say: %s\n  says: %.*s\n", ONES[i].game, ONES[i].text, ONES[i].says ? ONES[i].says : "nothing", ran ? 6 : (int)wrong.message.n, ran ? "it ran" : wrong.message.p); exit(1); }
        if (ran) {
            const RGuise *l = said.recipe.assets.n ? said.recipe.assets.p[0].look : NULL;
            if (!l != !ONES[i].is || (l && !recipe_is(l->kind, ONES[i].is))) { printf("%s, and %s  the look is %.*s\n", ONES[i].game, ONES[i].text, l ? (int)l->kind.n : 4, l ? l->kind.p : "none"); exit(1); }
        }
        mem_close(&m);
    }
}
/// A seam with no thread, and what is said of words that belong to one with it.
static void seams(void) {
    static const struct { const char *with, *says; } ONES[] = {
        {"", NULL}, {", how=\"glued\"", NULL}, {", how=\"taped\", lap=.02, color=\"#101010\", thick=.0003", NULL},
        {", how=\"glue\"", "did you mean \"glued\"?"}, {", how=\"glued\", rows=[0]", "`rows` is for a sewn seam"}, {", lap=.01", "`lap` and `color` are for how="}, {", how=\"glued\", lap=0", "`lap`"},
    };
    for (size_t i = 0; i < COUNT(ONES); i++) {
        char text[512];
        snprintf(text, sizeof text, "a = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)), \"Suit\")\na.texture({\"Suit\": tex.mat(tex.like(\"latex\"), tex.seam([(0, -.5, 0), (0, -.5, .1), (0, -.5, .2)]%s))}, size=256)\na.done()\n", ONES[i].with);
        Mem m; mem_open(&m); StarRules rules = star_rules(); CallStore said; CallWrong wrong = {0};
        const bool ran = call_run(&m, &rules, text, strlen(text), &HELP, &said, &wrong) && call_settle(&said, &wrong);
        if (ran != !ONES[i].says || (ONES[i].says && !memmem(wrong.message.p, wrong.message.n, ONES[i].says, strlen(ONES[i].says)))) { printf("seam(%s)\n  should say: %s\n  says: %.*s\n", ONES[i].with, ONES[i].says ? ONES[i].says : "nothing", (int)wrong.message.n, wrong.message.n ? wrong.message.p : ""); exit(1); }
        mem_close(&m);
    }
}
// ---- what does nothing is told, and what does something is not
static void nothing(void) {
    #define BOX_ "a = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)), \"Steel\")\na.done()\n"
    #define MAN_ "f = Figure(\"SK_F\").human()\n"
    #define CUT_(what) "a = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1))" what ", \"Steel\")\na.done()\n"
    #define FLAP_(fine, t) "a = Asset(\"SM_A\")\na.add(solid.clay(" fine ").ball((0, 0, 0), .05).flap([(-.1, 0, 0), (.1, 0, 0), (.1, 0, .1)], " t "), \"Skin\")\na.done()\n"
    static const struct { const char *text, *says; } ONES[] = {
        {CUT_(".cut(solid.ball(.1, at=(2, 0, 0)))"), "cut() cuts nothing: what it takes away lies 1.4 m off"}, {CUT_(".cut(solid.ball(.1, at=(.5, 0, 0)))"), NULL}, {CUT_(".cut(solid.box((.1, .1, .1)).move((0, 3, 0)))"), "cut() cuts nothing"},
        {CUT_(".join(solid.box((1, 1, 1), at=(2, 0, 0))).cut(solid.ball(.1, at=(2, 0, .5)))"), NULL}, {CUT_(".bevel(.01).cut(solid.tube([(0, 0, 2), (0, 0, 3)], .1))"), "cut() cuts nothing"}, {CUT_(".bend(40).cut(solid.ball(.1, at=(2, 0, 0)))"), NULL},
        {BOX_ "put(a, (0, 0, 0))\nput(a, (0, 0, 0))\n", "where it stands already"}, {BOX_ "put(a, (0, 0, 0))\nput(a, (0, 0, 0), rot=(0, 0, 90))\n", NULL},
        {BOX_ "put(\"SM_Table\", at=(3, 0, 0))\nphysics.pile(a, 3)\n", "physics.pile() says no `on` or `at`"}, {BOX_ "put(\"SM_Table\", at=(3, 0, 0))\nphysics.pile(a, 3, at=(0, 0, 0))\n", NULL}, {BOX_ "put(\"SM_Table\", (0, 0, 0))\nphysics.pile(a, 3)\n", NULL},
        {MAN_ "f.clip(\"Run\")\nf.done()\n", "clip \"Run\" has nothing in it"}, {MAN_ "f.clip(\"Run\", loop=True).run()\nf.clip(\"Hit\").attack(\"slash\")\nf.done()\n", NULL},
        {"s = solid.box((1, 1, 1))\ns.bevel(.01)\n", "bevel() gives a new solid and leaves the old one as it is"}, {"s = solid.box((1, 1, 1))\ns = s.bevel(.01)\n", NULL}, {"s = solid.box((1, 1, 1))\nfor i in range(3):\n    s.cut(solid.ball(.1, at=(i, 0, .5)))\n", "cut() gives a new solid"},
        {"solid.box((1, 1, 1))\n", "what box() makes is kept by nothing"}, {"l = []\nl.append(solid.box((1, 1, 1)))\n", NULL}, {"tex.edge(.004) * .5\nmat = tex.like(\"clay\")\nmat.add(tex.layer(color=\"#ff0000\"))\n", "add() gives a new material"},
        {"def f(s):\n    s.bevel(.01)\n    return s\nf(solid.box((1, 1, 1)))\n", "bevel() gives a new solid"}, {BOX_ "a.clear_hulls()\n", NULL}, {"rng = Rng(\"x\")\nrng.random()\n" BOX_, NULL},
        {"a = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)), \"Steel\")\na.hull((1, 1, 1))\na.done()\n", "has hull() boxes, and done() makes one hull round all of it"}, {"a = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)), \"Steel\")\na.hull((1, 1, 1))\na.done(collide=\"boxes\")\n", NULL},
        {BOX_ "render(\"r\", of=\"SM_B\")\n", "render(\"r\") is of \"SM_B\", which this recipe does not make"}, {BOX_ "render(\"r\", of=\"SM_A\")\nrender(\"q\")\n", NULL},
        {FLAP_("fine=.004", ".002"), "it comes out as a comb"}, {FLAP_("fine=.004", ".006"), NULL}, {FLAP_("", ".002"), NULL}};
    for (size_t i = 0; i < COUNT(ONES); i++) {
        Mem m; mem_open(&m); StarRules rules = star_rules(); CallStore said; CallWrong wrong = {0}; bool is = false; const char *t = ONES[i].text;
        if (!call_run(&m, &rules, t, strlen(t), &HELP, &said, &wrong) || !call_settle(&said, &wrong)) { printf("%s  is refused: %.*s\n", t, (int)wrong.message.n, wrong.message.p); exit(1); }
        for (size_t k = 0; k < said.recipe.warnings.n; k++) {
            const Text w = said.recipe.warnings.p[k].message;
            if (ONES[i].says) is |= memmem(w.p, w.n, ONES[i].says, strlen(ONES[i].says)) != NULL;
            else { printf("%s  is warned of: %.*s\n", t, (int)w.n, w.p); exit(1); }
        }
        if (ONES[i].says && !is) { printf("%s  should be told: %s\n  is told %zu: %.*s\n", t, ONES[i].says, said.recipe.warnings.n, said.recipe.warnings.n ? (int)said.recipe.warnings.p[0].message.n : 0, said.recipe.warnings.n ? said.recipe.warnings.p[0].message.p : ""); exit(1); }
        mem_close(&m);
    }
    // Clips by their names: those, and what they come from and lead to.
    static const struct { const char *only, *are; } SETS[] = {{"[\"Attack_1\"]", "Guard Attack_1 "}, {"[\"Dodge_L\"]", "Idle Dodge_L "}, {"[\"Attack_1\", \"swim\"]", NULL}, {"[\"Attack_9\"]", "this set has no clip \"Attack_9\"; did you mean \"Attack_1\"?"}, {"[\"xyzzy\"]", "`only` is groups"}};
    for (size_t i = 0; i < COUNT(SETS); i++) {
        Mem m; mem_open(&m); StarRules rules = star_rules(); CallStore said; CallWrong wrong = {0}; char text[256], names[1024] = ""; size_t n = 0;
        snprintf(text, sizeof text, MAN_ "f.moves(only=%s)\nf.done()\n", SETS[i].only);
        const bool ran = call_run(&m, &rules, text, strlen(text), &HELP, &said, &wrong);
        if (ran) { const RClipRecipes *l = &said.recipe.figures.p[0].clips; for (size_t k = 0; k < l->n; k++) n += (size_t)snprintf(names + n, sizeof names - n, "%.*s ", (int)l->p[k].name.n, l->p[k].name.p); }
        else snprintf(names, sizeof names, "%.*s", (int)wrong.message.n, wrong.message.p);
        const bool well = !SETS[i].are ? ran && strstr(names, "Attack_1 ") && strstr(names, "Swim ") && !strstr(names, "Attack_2 ") && !strstr(names, "Walk ") : ran ? !strcmp(names, SETS[i].are) : strstr(names, SETS[i].are) != NULL;
        if (!well) { printf("moves(only=%s) comes to: %s\n", SETS[i].only, names); exit(1); }
        mem_close(&m);
    }
}
// ---- what reads as cheap is told, and what has a cause is not
static void cheap(void) {
    static const struct { const char *layers, *says; } ONES[] = {
        {"tex.like(\"steel\"), tex.layer(color=\"#888888\", mask=tex.edge(.003))", "every edge alike"},
        {"tex.like(\"steel\"), tex.layer(color=\"#888888\", mask=tex.edge(.003).step(.4, .6) * .5)", "every edge alike"},
        {"tex.like(\"steel\"), tex.layer(color=\"#888888\", mask=tex.edge(.003) * tex.proud(.02))", NULL},
        {"tex.like(\"steel\"), tex.layer(color=\"#888888\", mask=tex.edge(.003) * tex.noise(\"fbm\", .1).step(.4, .6))", NULL},
        {"tex.like(\"steel\"), tex.layer(color=\"#888888\", mask=tex.cause(\"edges\"))", NULL},
        {"tex.layer(color=\"#444444\"), tex.layer(color=\"#888888\", mask=tex.noise(\"fbm\", .1).step(.4, .6))", "one blotch pattern everywhere"},
        {"tex.layer(color=\"#444444\"), tex.layer(color=\"#888888\", mask=tex.noise(\"fbm\", .1).step(.4, .6)), tex.layer(color=\"#222222\", mask=tex.noise(\"fbm\", .01).step(.4, .6))", NULL},
        {"tex.layer(color=\"#444444\"), tex.layer(color=\"#888888\", mask=tex.noise(\"fbm\", .1).step(.4, .6) * tex.cause(\"dust\"))", NULL},
        {"tex.layer(color=\"#444444\")", NULL},
    };
    for (size_t i = 0; i < COUNT(ONES); i++) {
        Mem m; mem_open(&m); StarRules rules = star_rules(); CallStore said; CallWrong wrong = {0};
        static char text[2000];
        snprintf(text, sizeof text, "a = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)), \"M\")\na.texture({\"M\": tex.mat(%s)})\na.done()\n", ONES[i].layers);
        const bool ran = call_run(&m, &rules, text, strlen(text), &HELP, &said, &wrong) && call_settle(&said, &wrong);
        bool told = false, other = false;
        for (size_t k = 0; ran && k < said.recipe.warnings.n; k++) { const Text *w = &said.recipe.warnings.p[k].message; const bool is = ONES[i].says && memmem(w->p, w->n, ONES[i].says, strlen(ONES[i].says)); told |= is; other |= !is && (memmem(w->p, w->n, "every edge alike", 16) || memmem(w->p, w->n, "blotch", 6)); }
        if (!ran || told != (ONES[i].says != NULL) || other) { printf("%s\n  should tell of: %s\n  %.*s\n", ONES[i].layers, ONES[i].says ? ONES[i].says : "nothing", ran ? 6 : (int)wrong.message.n, ran ? "it ran" : wrong.message.p); exit(1); }
        mem_close(&m);
    }
}
static uint64_t dice = 5;
static uint32_t roll(size_t n) { dice = dice * 6364136223846793005u + 1442695040888963407u; return (uint32_t)((dice >> 33) % n); }

/// Recipes that must run, and what must stand in what was read of them.
/// Every call of a figure on one that is none any more, as each example has it: refused, each of them.
static int gone_figure(void) {
    static const char GONE[] = "kept = []\ndef dress(f):\n    kept.append(f)\n    f.add(cloth.wear(\"shirt\", on=f), \"Linen\").texture({\"Linen\": tex.like(\"linen\")})\nfolk.piece(\"shirt\", dress)\nf = kept[0]\n";
    static char room[ROOM]; int bad = 0; size_t n = 0;
    for (size_t i = 0; i < call_N_EXAMPLES; i++) {
        const char *e = call_EXAMPLES[i]; Mem m; CallWrong wrong = {0}; Text why;
        if (strncmp(e, "f.", 2) && !strstr(e, "(f") && !strstr(e, "=f")) continue;
        mem_open(&m);
        snprintf(room, ROOM, "%s%s%s\n", LETTERS, GONE, e); n++;
        if (!told_of(room, &why, &m, &wrong) && !strncmp(e, "f.", 2)) { printf("a figure that is gone takes %s\n", e); bad = 1; }
        mem_close(&m);
    }
    if (n < 50) { printf("only %zu examples are of a figure\n", n); bad = 1; }
    return bad;
}
/// An edit of very many steps holds each step once, and two that go on from the same place know nothing of each other.
static int long_edit(void) {
    static const char LONG_ONE[] = "e = solid.box((1, 1, 1)).edit()\nfor i in range(1500):\n    e = e.move(\"top\", at=(0, 0, .001))\n", TWO[] = "e = solid.box((1, 1, 1)).edit().inset(\"top\", .1)\nb = e.extrude(\"top\", .2)\nc = e.bevel(\"top\", .01)\nb = b.flatten(\"x\")\na = Asset(\"SM_A\")\na.add(b, \"Steel\")\na.done()";
    int bad = 0; Mem m; Text why; CallWrong wrong = {0}; StarRules rules = star_rules(); CallStore said;
    mem_open(&m);
    if (told_of(LONG_ONE, &why, &m, &wrong)) { printf("an edit of many steps: %.*s\n", (int)why.n, why.p); bad = 1; }
    if (mem_held(&m) > (size_t)64 << 20) { printf("an edit of 1500 steps holds %zu MB\n", mem_held(&m) >> 20); bad = 1; }
    mem_close(&m);
    mem_open(&m);
    if (!call_eval(&m, &rules, TWO, sizeof TWO - 1, &HELP, &said, &wrong)) { printf("two edits: %.*s\n", (int)wrong.message.n, wrong.message.p); bad = 1; }
    else { const Text t = recipe_debug(&m, recipe_way_RRecipe(), &said.recipe); if (!memmem(t.p, t.n, "\"extrude\"", 9) || !memmem(t.p, t.n, "\"flatten\"", 9) || memmem(t.p, t.n, "\"bevel\"", 7)) { printf("two edits from one: a step of the other is in it\n"); bad = 1; } }
    mem_close(&m);
    return bad;
}
static int asked(void) {
    #define BODY "f = Figure(\"SK_F\").human()\n"
    static const char *const OF[][2] = {
        {BODY "s = forge.sword(\"arming\")\nforge.hold(f, s)\nf.texture(tex.body(f) | forge.paint(s, trim=\"gold\"))\nf.done()", "grip_r"}, {BODY "forge.hold(f, forge.sword(\"longsword\"))\nf.done()", "hand_l"}, {BODY "forge.hold(f, forge.sword(\"longsword\"), both=False, hand=\"left\")\nf.done()", "grip_l"},
        {BODY "forge.hold(f, solid.cyl(.016, .9, at=(0, 0, .4)), mats=\"Ash\", at=(0, 0, .12), both=(0, 0, .02))\nf.done()", "hand_l"}, {BODY "forge.hold(f, solid.cyl(.016, .9), mats=\"Ash\", hand=\"left\")\nf.done()", "Ash"},
        {BODY "forge.hold(f, {\"Frame\": solid.cyl(.016, .9), \"String\": solid.ball(.1, at=(0, 0, .5))}, at=(0, 0, .1))\nf.done()", "\"String\""},
        {"f = Figure(\"SK_Flag\")\nf.flag(\"Silk\", at=(0, 0, 3))\nf.flag(\"Red\", at=(2, 0, 3), shape=\"pennant\", name=\"other\", wind=2, way=30)\nf.flag(\"Gold\", hang=\"top\", shape=\"swallowtail\", name=\"hung\", clip=\"\")\nf.done()", "other_09"},
        {BODY "f.flag(\"Silk\", at=(0, .2, 1.6), on=\"spine_04\")\nf.done()", "flag_01"}, {BODY "f.done()\nput(f, at=(1, 0, 0), yaw=30)", "SK_F"},
        // What grows out of a skin grows out of a beast's too; what goes round and round does so though nothing was said of a loop, and what ends does not.
        {"f = Figure(\"SK_F\").beast(\"wolf\")\nf.maw(\"spine_02:.5@180\")\nf.crust(\"back\", \"scutes\")\nf.horn(\"spine_01:.5@180\", \"spike\")\nf.eye(\"spine_03:.5@90\")\nf.done()", "scutes"},
        {BODY "f.clip(\"S\", 2).swim(\"tread\")\nf.done()", "looped: true"}, {BODY "f.clip(\"S\", 2).climb(\"rope\")\nf.done()", "looped: true"}, {BODY "f.clip(\"S\", 2).swim(\"dive\")\nf.done()", "looped: false"},
        {"a = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)), \"Wood\")\na.done()\nrender(\"r\", of=[a, {\"of\": a, \"at\": (1, 0, 0)}])", "Object {\"of\": String(\"SM_A\")"}, {BODY "f.done()\nrender(\"r\", of={\"of\": f})", "render"}},
        *const NOT[][2] = {{"f = Figure(\"SK_F\")\nf.maw(\"spine_02\")", "beast(), cap() and egg()"}, {"f = Figure(\"SK_F\").human(without=\"head\")\nf.horn(\"head:.5@0\")", "no head"},
        {BODY "f.clip(\"W\", 2, loop=True).walk(1.4, slope=(0, 10), turn=90)", "in a loop goes straight on"}, {BODY "f.clip(\"W\", 2, loop=True).walk(1.4, over=[\"a\"])", "goes over what stands there once"}, {BODY "f.hair(\"wavy\", solid=True)", "of solid locks"},
        {BODY "forge.hold(f, forge.spear(\"leaf\"), hand=\"left\")\nf.done()\nf.moves()", "in the right hand"},
        {"solid.box((1, 1, 1)).edit().loop(near=(.5, .5, 0), at=[(i + 1) / 1001 for i in range(1000)])", "up to 400 places"},
        // What a function of folk.piece() keeps of the figure it was given is no other figure's.
        {"kept = []\ndef dress(f):\n    kept.append(f)\n    f.add(cloth.wear(\"shirt\", on=f), \"Linen\").texture({\"Linen\": tex.like(\"linen\")})\nfolk.piece(\"shirt\", dress)\nkept[0].hair(\"short\")", "dressed in there"}, {"kept = []\ndef dress(f):\n    kept.append(f)\n    f.add(cloth.wear(\"shirt\", on=f), \"Linen\").texture({\"Linen\": tex.like(\"linen\")})\nfolk.piece(\"shirt\", dress)\ng = Figure(\"SK_G\").human()\nkept[0].hair(\"short\")", "dressed in there"},
        {"f = Figure(\"SK_F\")\nf.flag(\"Silk\", wind=0)", "0.1 (it stirs)"}, {"f = Figure(\"SK_F\")\nf.flag(\"Silk\")\nf.flag(\"Silk\")", "say name="}, {"f = Figure(\"SK_F\")\nf.flag(\"Silk\", bones=99)", "3 to 24"}, {"f = Figure(\"SK_F\")\nf.flag(\"Silk\", size=(0, 1))", "0.05 to 40"},
        {BODY "forge.hold(f, solid.cyl(.016, .9))", "mats="}, {BODY "forge.hold(f, {})", "nothing in it"}, {BODY "forge.hold(f, {\"A\": solid.ball(1)}, mats=\"B\")", "leave out mats="}, {BODY "forge.hold(f, {\"A\": 3})", "`weapon`"}, {BODY "forge.hold(f, solid.cyl(.016, .9), mats=\"Ash\", both=(0, 0, .01))", "no room"}, {BODY "forge.hold(f, forge.axe(\"bearded\"), at=(0, 0, 1))", "knows where"}, {BODY "forge.hold(f, forge.handle(\"drop\"))", "forge.sword"}};
    int bad = 0;
    for (size_t i = 0; i < COUNT(OF) + COUNT(NOT); i++) {
        const bool good = i < COUNT(OF); const char *const *is = good ? OF[i] : NOT[i - COUNT(OF)];
        Mem m; mem_open(&m); StarRules rules = star_rules(); CallStore said_; CallWrong wrong = {0};
        const bool ran = call_run(&m, &rules, is[0], strlen(is[0]), &HELP, &said_, &wrong); Text t = ran ? recipe_debug(&m, recipe_way_RRecipe(), &said_.recipe) : wrong.message;
        if (ran != good || !memmem(t.p, t.n, is[1], strlen(is[1]))) { bad = 1; printf("%s\n  should %s with %s, %s%.*s\n", is[0], good ? "run" : "be refused", is[1], ran ? "it says " : "is told ", (int)least((double)t.n, 6000.), t.p); }
        mem_close(&m);
    }
    bad |= long_edit() | gone_figure();
    if (!bad) printf("%zu asked and made, %zu refused\n", COUNT(OF), COUNT(NOT));
    return bad;
}

int main(int n, char **a) {
    if (n > 1 && !strcmp(a[1], "asked")) return asked();
    static const char *const ODD[] = {"None", "-1", "1e300", "\"x\"", "()", "[]", "{}", "a", "s", "lambda x: x", "\xc3\xa9", "\"", ")", "(", "=", ",", "*", "9999999999999", "\n", "\\", "[a] * 3", "m", "solid", "float(\"nan\")"};
    if (n < 3) return 1;
    All all = load(a[2]); size_t many = n > 3 ? (size_t)atoi(a[3]) : 0, good = 0, bytes = 0;
    if (!strcmp(a[1], "race")) {
        pthread_t on[16];
        for (size_t i = 0; i < many && i < 16; i++) if (pthread_create(&on[i], NULL, runs, &all)) return 1;
        for (size_t i = 0; i < many && i < 16; i++) pthread_join(on[i], NULL);
        printf("%zu threads, %zu recipes each\n", many, all.n);
    } else if (!strcmp(a[1], "speed")) {
        struct timespec from, to; double best = 1e9; size_t len = strlen(all.text);
        for (size_t i = 0; i < many; i++) { clock_gettime(CLOCK_MONOTONIC, &from); good = run(all.text, len, false, &HELP); clock_gettime(CLOCK_MONOTONIC, &to); best = least(best, (double)(to.tv_sec - from.tv_sec) + (double)(to.tv_nsec - from.tv_nsec) * 1e-9); }
        printf("%.3f ms%s\n", best * 1e3, good ? "" : ", refused");
    } else if (!strcmp(a[1], "refused")) {
        char *room = malloc(ROOM); if (!room) return 1;
        for (size_t i = 0; i < all.n; i++) {
            Line l = all.line[i]; const char *want = memmem(l.p, l.n, " # ", 3); if (!want) { printf("nothing is said to be answered to: %.*s\n", (int)l.n, l.p); return 1; }
            int k = snprintf(room, ROOM, "%s%skeep(%.*s)\n", BEFORE, before(l), (int)(want - l.p), l.p); if (k < 0 || k >= ROOM) return 1;
            for (char *p = room; (p = strstr(p, " ;; ")); k -= 3) { *p = '\n'; memmove(p + 1, p + 4, strlen(p + 4) + 1); }
            Mem m; mem_open(&m); StarRules rules = star_rules(); CallStore said; CallWrong wrong = {0}; want += 3;
            const bool ran = call_eval(&m, &rules, room, (size_t)k, &HELP, &said, &wrong); Text w = {want, (size_t)(l.p + l.n - want)}, how = {0};
            const char *or = memmem(w.p, w.n, " || ", 4);
            if (or) { how = (Text){or + 4, (size_t)(w.p + w.n - or) - 4}; w.n = (size_t)(or - w.p); }
            if (!ran && how.n && (!wrong.fix.is || !memmem(wrong.fix.v.p, wrong.fix.v.n, how.p, how.n))) { printf("%.*s\n  should give the fix: %.*s\n  gives: %.*s\n", (int)l.n, l.p, (int)how.n, how.p, wrong.fix.is ? (int)wrong.fix.v.n : 4, wrong.fix.is ? wrong.fix.v.p : "none"); return 1; }
            if (ran || !wrong.message.n || !memmem(wrong.message.p, wrong.message.n, w.p, w.n)) { printf("%.*s\n  should say: %.*s\n  says: %.*s\n", (int)l.n, l.p, (int)w.n, w.p, ran ? 6 : (int)wrong.message.n, ran ? "it ran" : wrong.message.p); return 1; }
            mem_close(&m);
        }
        level(); turned(); free(room); printf("%zu refused, each in its words\n", all.n);
    } else if (!strcmp(a[1], "shown")) {
        looks(); seams();
        nothing(); cheap();
        if (shown()) return 1;
    } else if (!strcmp(a[1], "all")) {
        if (call_unnamed()) { printf("%s: a call in no list of names\n", call_unnamed()); return 1; }
        every(&all, &good, &bytes);
        // With nobody to ask, what asks says that it cannot.
        for (size_t i = 0; i < all.n; i++) { static const CallHelp NONE; char *room = malloc(ROOM); if (!room) return 1; int k = snprintf(room, ROOM, "%s%skeep(%.*s)\n", BEFORE, before(all.line[i]), (int)all.line[i].n, all.line[i].p); run(room, (size_t)k < ROOM ? (size_t)k : ROOM - 1, false, &NONE); free(room); }
        if (faces("f = Figure(\"SK_F\").human()\nf.eyes()\nf.face(\"smile\")\n") != 13 || faces("f = Figure(\"SK_F\").human()\nf.face(\"smile\").face(\"smile\").face(\"blink\")\n") != 2 || faces("f = Figure(\"SK_F\").beast(\"wolf\")\nf.eyes()\nf.face(\"snarl\")\n") != 7) { printf("a face has a shape twice\n"); return 1; }
        printf("%zu recipes, %zu ran, %zu bytes said\n", all.n, good, bytes);
    } else {
        char *room = malloc(ROOM), *text = malloc(ROOM);
        if (!room || !text) return 1;
        for (size_t i = 0; i < many; i++) {
            Line x = all.line[roll(all.n)], y = all.line[roll(all.n)]; size_t from = roll(x.n + 1), gone = roll(12), rest = from + gone < x.n ? from + gone : x.n; const char *odd = ODD[roll(sizeof ODD / sizeof *ODD)];
            for (int t = 0; t < 9 && from < x.n && x.p[from] != '='; t++) from = roll(x.n);           // where a value begins, more often than not
            if (from < x.n && x.p[from] == '=') { from++; rest = from; while (rest < x.n && !strchr(",)]", x.p[rest])) rest++; }
            int k = roll(4) ? snprintf(text, ROOM, "%.*s%s%.*s", (int)from, x.p, odd, (int)(x.n - rest), x.p + rest) : snprintf(text, ROOM, "%.*s%.*s", (int)from, x.p, (int)(y.n - y.n / 2), y.p + y.n / 2);
            if (roll(20) == 0 && k > 2 && k < ROOM) text[roll((size_t)k)] = (char)roll(256);
            good += one(&all, (Line){text, (size_t)k < ROOM ? (size_t)k : ROOM - 1}, roll(4) == 0, room, ROOM) > 0;
        }
        free(room); free(text);
        printf("%zu spoilt, %zu ran all the same\n", many, good);
    }
    free(all.text); free(all.line);
    return 0;
}
