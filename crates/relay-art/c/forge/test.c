// All that is forged, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh). What the bits should
// be is tests/c_forge.rs's to say; here gcc and clang have only to agree on them.
//   test all <file>        what each call of tests/c_recipe/forged.txt or worn.txt is made of, every part of it
//   test kinds             every kind of weapon, and every kind of gun with the words it may have
//   test worn <n>          n hats, n helmets and n sheets, each on a head of its own or bent its own way, and their light makes
//   test spoil <file> <n>  n things of that file whose words were changed: each is made, or refused with a reason
//   test laid <file>       each strap, cord and wrap on a block a metre across: never through it, every part closed, each stuff that is told is there
//   test race <file> <n>   n threads, each with every fifth line of the file and 3 threads of its own
//   test close             what was wrong when each was looked at from arm's length (cloud/19.md): how far from it each is now
//   test speed <words>     one call, ten times: `test speed 'forge.sword("arming")' 1`
// run: all ../tests/c_recipe/forged.txt
// run: all ../tests/c_recipe/worn.txt
// run: all ../tests/c_recipe/strapped.txt
// run: laid ../tests/c_recipe/strapped.txt
// run: spoil ../tests/c_recipe/strapped.txt 150
// run: kinds
// run: worn 6
// run: close
// run: spoil ../tests/c_recipe/forged.txt 250
// threads: race ../tests/c_recipe/forged.txt 2
#include <float.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "forge/arm.h"
#include "call/call.h"

/// What was made: how many points, and a sum of all their bits.
typedef struct { size_t things, points, refused; uint64_t bits; } Tally;
static void sum(Tally *t, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) t->bits = (t->bits ^ b[i]) * 1099511628211u; }
static void count_mesh(Tally *t, const Mesh *m) {
    const char *why = mesh_wrong(m);
    if (why) give_up(why);
    t->things++; t->points += m->at.n;
    // A thickness spoilt to 0 gives places that are no number, whose sign is as the compiler likes.
    for (size_t i = 0; i < m->at.n; i++) for (int k = 0; k < 3; k++) { float x = m->at.p[i].c[k]; if (x != x) x = 7.f; sum(t, &x, sizeof x); }
    for (size_t i = 0; i < m->corners.n; i++) sum(t, &m->corners.p[i], sizeof *m->corners.p);
}
static void count_text(Tally *t, Text x) { if (x.n) sum(t, x.p, x.n); }

// ---- what is handed in, made up here
/// Each letter a square with a square hole in it.
static const char *letters(void *of, Mem *m, const char *text, double size, const char *font, double spacing, double align, double wide, void *out) {
    ForgeLetters all = {0}; size_t n = strlen(text); double x = -(double)n * size * .4; (void)of; (void)font; (void)spacing; (void)align; (void)wide;
    if (n > 200) return "too long";
    for (size_t i = 0; i < n; i++, x += size * .8) {
        ForgeLetter l = {0}; D2s hole = {0}; static const double BY[4][2] = {{0., 0.}, {1., 0.}, {1., 1.}, {0., 1.}};
        if (text[i] == ' ') continue;
        for (int k = 0; k < 4; k++) { PUSH(m, l.outer, ((D2){{x + BY[k][0] * size * .6, BY[k][1] * size}})); }
        for (int k = 3; k >= 0; k--) { PUSH(m, hole, ((D2){{x + size * (.2 + BY[k][0] * .2), size * (.3 + BY[k][1] * .3)}})); }
        PUSH(m, l.holes, hole);
        PUSH(m, all, l);
    }
    *(ForgeLetters *)out = all;
    return NULL;
}
static const char *robot(const RRobotPiece *p) { (void)p; return "steel"; }
/// A block with its middle at the origin, each side in 8 by 8.
static Mesh block(Mem *m, double x, double y, double z) {
    V3s at = {0}; Tris tris = {0}; const float half[3] = {(float)x / 2.f, (float)y / 2.f, (float)z / 2.f};
    for (int side = 0; side < 6; side++) {
        int a = side / 2, b = (a + 1) % 3, c = (a + 2) % 3; float s = side % 2 ? 1.f : -1.f; uint32_t from = (uint32_t)at.n;
        for (int i = 0; i < 81; i++) { V3 p = {{0.f, 0.f, 0.f}}; p.c[a] = s * half[a]; p.c[b] = s * half[b] * ((float)(i % 9) / 4.f - 1.f); p.c[c] = half[c] * ((float)(i / 9) / 4.f - 1.f); PUSH(m, at, p); }
        for (uint32_t i = 0; i < 64; i++) { uint32_t k = from + i / 8 * 9 + i % 8; PUSH(m, tris, ((Tri){{k, k + 1, k + 10}})); PUSH(m, tris, ((Tri){{k, k + 10, k + 9}})); }
    }
    return mesh_of_tris(m, at, tris);
}

// ---- one thing, every part of it
static void refused(Tally *t, const char *why) { if (!*why) give_up("refused without a reason"); t->refused++; sum(t, why, strlen(why)); }
static void thing(Tally *t, Mem *m, const RForgedThing *of, const ForgeNeeds *by) {
    ForgeMats mats = forge_mats(m, of); const char *hangs = forge_hangs(of);
    if (hangs) sum(t, hangs, strlen(hangs));
    for (size_t i = 0; i <= mats.n; i++) {
        RForged f = {*of, i < mats.n ? mats.p[i].part : 200}; Mesh out = {0}; const char *why = forge_make(m, &f, by, &out);
        if (why) refused(t, why); else count_mesh(t, &out);
    }
    if (of->is == FORGED_THING_ARM) {
        for (int light = 0; light < 2; light++) { ForgeWeapon w = {0}; const char *why = forge_weapon(m, of->arm, light, &w); if (why) refused(t, why); else for (size_t i = 0; i < w.points.n; i++) sum(t, &w.points.p[i].at, sizeof(V3)); }
        for (size_t i = 0; i < mats.n; i++) for (size_t trim = 0; trim < FORGE_N_TRIMS; trim++) {
            ForgePaints p = {.wear = .5, .dirt = .4, .age = .3, .seed = 4, .trim = trim, .field = T("quarterly")}; RLayers l = {0};
            if (forge_arm_paint(m, of->arm, mats.p[i].name, &p, &l)) count_text(t, recipe_debug(m, recipe_way_RLayers(), &l));
        }
    }
    if (of->is == FORGED_THING_GUN) for (int which = 0; which < 5; which++) count_text(t, forge_gun_told(m, of, which));
}
/// A head: an egg with a chin and a nose, `k` a number of its own.
static V3s head(Mem *m, uint32_t k) {
    V3s o = {0}; float broad = .072f + .002f * (float)(k % 5), deep = .09f + .003f * (float)(k % 4), high = .11f + .004f * (float)(k % 3);
    for (int i = 0; i < 30; i++) for (int j = 0; j < 30; j++) {
        float e = 3.1415927f * ((float)i + .5f) / 30.f, a = 6.2831855f * (float)j / 30.f, r = sinf(e) * (i > 20 ? .8f : 1.f);
        PUSH(m, o, v3(sinf(a) * r * broad, -cosf(a) * r * deep - (j == 0 && i > 13 && i < 18 ? .02f : 0.f), 1.62f + cosf(e) * high));
    }
    return o;
}
static void hat(Tally *t, Mem *m, const RHat *h, const Mesh *with, uint32_t k, unsigned threads) {
    V3s pts = head(m, k); Skull s; Mesh out = {0}; const char *why = helm_skull(m, pts, v3(0.f, .02f, 1.5f), &s);
    if (!why) why = hat_make(m, h, &s, pts, with, threads, &out);
    if (why) refused(t, why); else count_mesh(t, &out);
}
static void shape(Tally *t, Mem *m, const RShape *s, const ForgeNeeds *by) {
    const RForged *f = forge_of(s); const RTie *tie = forge_tie(s); const char *like = forge_like(m, s, robot);
    if (like) sum(t, like, strlen(like));
    bool is[4] = {forge_strapped(s), spare_is(s), spare_thins(m, s, robot), spare_lies(m, s, robot)}; float hair = spare_hair(m, s, robot);
    sum(t, is, sizeof is); sum(t, &hair, sizeof hair);
    if (f) { if (!f->part || f->what.is == FORGED_THING_GUN) thing(t, m, &f->what, by); return; }
    while (s->is == SHAPE_SOLID && s->solid->is == SOLID_MOVED) s = &s->solid->moved.of;
    if (s->is != SHAPE_SOLID || s->solid->is != SOLID_MODEL) return;
    const ROp *op = s->solid->model; Mesh on = block(m, 1., 1., 1.), next = block(m, .3, .3, 1.4), out = {0}; const char *why = NULL;
    if (tie) why = forge_tied(m, tie, &on, by, &out);
    else if (op->is == OP_FASTEN) why = forge_fastened(m, &op->fasten, &next, &on, by, &out);
    else if (op->is == OP_HAT) { hat(t, m, op->hat, &next, 3, by->threads); return; }
    else return;
    if (why) refused(t, why); else count_mesh(t, &out);
}

// ---- recipes
static const char BEFORE[] = "a = Asset(\"SM_A\")\ns = solid.box((1, 1, 1))\nf = Figure(\"SK_F\")\ng = Figure(\"SK_G\").bone(\"pelvis\").bone(\"head\", \"pelvis\", at=(0, 0, 1.2)).bone(\"hand_l\", \"pelvis\", at=(.5, 0, 1))\nw = Figure(\"SK_W\").gun(\"revolver\")\n"
    "def keep(v):\n    if type(v) == \"kit\" or type(v) == \"piece\": a.add(v)\n    elif type(v) == \"solid\": a.add(v, \"Kept\")\n";
static bool run(Mem *m, const char *text, size_t n, CallStore *said) {
    static const CallHelp NONE; StarRules rules = star_rules(); CallWrong wrong = {0}; char *room = malloc(1 << 16);
    if (!room) exit(1);
    int k = snprintf(room, 1 << 16, "%skeep(%.*s)\n", BEFORE, (int)n, text); bool good = call_run(m, &rules, room, (size_t)k, &NONE, said, &wrong);
    if (!good && !wrong.message.n) give_up("refused without a reason");
    if (!good && getenv("TOLD")) printf("%.*s: %.*s\n", (int)n, text, (int)wrong.message.n, wrong.message.p);
    free(room);
    return good;
}
static void line(Tally *t, const char *text, size_t n, const ForgeNeeds *by) {
    Mem m; mem_open(&m); CallStore said;
    if (!run(&m, text, n, &said)) t->refused++;
    for (size_t i = 0; i < said.recipe.assets.n; i++) {
        const RAssetRecipe *a = &said.recipe.assets.p[i]; Mesh whole = {0}; Ids part = {0};
        for (size_t p = 0; p < a->parts.n; p++) {
            shape(t, &m, &a->parts.p[p].shape, by);
            // The whole of a light thing, looked over for what lies loose.
            const RForged *f = forge_of(&a->parts.p[p].shape); Mesh one = {0};
            if (!f || f->what.is == FORGED_THING_GUN || part.n > 20000 || forge_make(&m, f, by, &one)) continue;
            if (whole.at.n) mesh_add(&m, &whole, &one); else whole = mesh_copy(&m, &one);
            while (part.n < faces_of(&whole)) PUSH(&m, part, (uint32_t)p);
        }
        if (!part.n) continue;
        mesh_set(&m, &whole, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = part});
        ForgeLooks looks = unheld_looks(&m, &whole, &a->parts, by->threads);
        for (size_t l = 0; l < looks.n; l++) sum(t, looks.p[l].message, strlen(looks.p[l].message));
    }
    for (size_t i = 0; i < said.recipe.figures.n; i++) {
        const RFigureRecipe *f = &said.recipe.figures.p[i]; bool light = spare_wanted(f);
        sum(t, &light, sizeof light);
        if (f->name.p[3] != 'W' || (n && *text == 'w')) for (size_t p = 0; p < f->parts.n; p++) shape(t, &m, &f->parts.p[p].part.shape, by);
    }
    mem_close(&m);
}
typedef struct { char *text; const char *at[512]; size_t len[512], n; } Lines;
static Lines load(const char *path) {
    FILE *f = fopen(path, "rb"); Lines l = {.text = calloc(1, 1 << 18)};
    if (!f || !l.text) { printf("no file %s\n", path); exit(1); }
    size_t n = fread(l.text, 1, (1 << 18) - 1, f); fclose(f);
    for (char *p = l.text, *end = p + n; p < end && l.n < 512;) { char *to = strchr(p, '\n'); if (!to) to = end; if (to > p && *p != '#') { l.at[l.n] = p; l.len[l.n++] = (size_t)(to - p); } p = to + 1; }
    return l;
}
static void every(Tally *t, const Lines *l, unsigned threads, size_t step) { ForgeNeeds by = {threads, NULL, letters}; for (size_t i = 0; i < l->n; i += step) line(t, l->at[i], l->len[i], &by); }
typedef struct { const Lines *l; Tally t; } Racer;
static void *runs(void *of) { Racer *r = of; every(&r->t, r->l, 3, 5); return NULL; }

static uint64_t dice = 5;
static uint32_t roll(size_t n) { dice = dice * 6364136223846793005u + 1442695040888963407u; return (uint32_t)((dice >> 33) % n); }
static float some(float a, float b) { return a + (b - a) * (float)roll(1 << 20) / 1048576.f; }

// ---- every kind
static void kinds(Tally *t) {
    static const char *const WEAPONS[] = {"axe", "mace", "hammer", "spear", "halberd", "dagger", "bow", "arrow", "crossbow", "staff", "shield"}, *const GUNS[] = {"pistol", "revolver", "smg", "rifle", "marksman", "sniper", "shotgun", "lever", "sawed", "sixgun", "carbine", "pump"},
        *const MORE[] = {"", ", detail=\"low\"", ", fit=[\"scope\", \"silencer\"], length=\"long\"", ", barrel=\"octagon\", stock=\"folding\", grip=\"wood\""};
    ForgeNeeds by = {2, NULL, letters}; char text[300];
    for (size_t w = 0; w < COUNT(WEAPONS); w++) {
        Mem m; mem_open(&m); ArmWords all = forge_arm_kinds(&m, WEAPONS[w], true);
        for (size_t k = 0; k < all.n; k += 1 + (w % 2)) { int n = snprintf(text, sizeof text, "forge.%s(\"%s\", dress=\"%s\")", WEAPONS[w], all.p[k], k % 2 ? "ornate" : "plain"); line(t, text, (size_t)n, &by); }
        mem_close(&m);
    }
    for (size_t g = 0; g < COUNT(GUNS); g += 2) { int n = snprintf(text, sizeof text, "forge.gun(\"%s\"%s)", GUNS[g], MORE[g / 2 % COUNT(MORE)]); line(t, text, (size_t)n, &by); }
    static const char *const FIT[] = {"scope", "reddot", "silencer", "foregrip", "bipod", "torch"}, *const ON[] = {"rifle", "pistol"};
    for (size_t k = 0; k < COUNT(FIT); k++) { int n = snprintf(text, sizeof text, "forge.fitting(\"%s\", on=\"%s\")", FIT[k], ON[k == 2 || k == 5]); line(t, text, (size_t)n, &by); }
}

// ---- what is worn, and sheets
typedef struct { float big, wide, high, wave; bool ball; V3 at; } Bent;
static SheetPlace bent(const void *of, float s, float v) {
    const Bent *b = of; float a = s * b->wide / 2.f, k = b->big * (1.f + b->wave * sinf(a * 3.f) * v), e = .2f + v * b->high;
    if (b->ball) return (SheetPlace){add(b->at, v3(sinf(a) * sinf(e) * k, -cosf(a) * sinf(e) * k, cosf(e) * k)), e * b->big};
    return (SheetPlace){add(b->at, v3(sinf(a) * k, -cosf(a) * k, -v * b->high * b->big)), v * b->high * b->big};
}
static void worn(Tally *t, uint32_t i) {
    Mem m; mem_open(&m); unsigned threads = i % 2 ? 1 : 4; const char *why;
    for (size_t k = 0; k < COUNT(HAT_KINDS); k++) for (uint8_t part = 0; part < 5; part++) {
        RHat h = {.kind = recipe_words(HAT_KINDS[k]), .gems = true, .fine = i % 3 ? 1. : 3., .part = part};
        #define MAY(x, lo, hi) if (i && roll(2)) h.x = (RRealOpt){true, (double)some(lo, hi)}
        MAY(tall, .02f, .6f); MAY(brim, .01f, .4f); MAY(band, 0.f, .2f); MAY(tilt, -30.f, 45.f);
        if (hat_open(h.kind)) h.points = roll(2) ? 3 + roll(38) : 0; else h.swags = roll(25);
        if (k % 6 == i % 6) hat(t, &m, &h, NULL, i, threads);
    }
    V3s pts = head(&m, i); Skull s; const char *plates[4];
    if ((why = helm_skull(&m, pts, v3(0.f, .02f, 1.5f), &s))) { refused(t, why); mem_close(&m); return; }
    const char *kind = HELM_KINDS[(size_t)i % COUNT(HELM_KINDS)]; size_t n = helm_plates(kind, plates);
    for (size_t p = 0; p < n; p++) {
        HelmAsk a = {.kind = kind, .plate = plates[p], .open = helm_turns(kind, plates[p]) ? some(0.f, 60.f) : 0.f, .thick = some(.001f, .004f), .roll = some(0.f, .004f), .roped = roll(2) ? .3f : 0.f, .border = some(0.f, .012f), .step = .001f, .rivets = roll(12), .head = (SheetHead)roll(3), .fine = some(.006f, .012f), .trim = 1, .few = i % 2};
        HelmMade o = {0};
        why = helm_make(&m, &a, &s, threads, &o);
        if (why) { refused(t, why); continue; }
        count_mesh(t, &o.mesh);
        if (o.has_light) count_mesh(t, &o.light);
    }
    Bent b = {some(.03f, .2f), some(.5f, 5.5f), some(.4f, 2.f), some(0.f, .12f), i % 2, v3(some(-1.f, 1.f), 0.f, 1.f)}; float fine = some(.006f, .02f), strip = 0.f, off;
    float across = b.big * (b.wide < 3.f ? b.wide : 3.f) / 2.f, down = b.big * b.high; Floats side = smith_steps(&m, across, fine, (Floats){0}); V3s rim = {0};
    Sheet x = {.surface = {bent, &b}, .on_ball = b.ball, .ball = b.at, .ball_pole = v3(0.f, 0.f, 1.f), .ends = {true, true}, .thick = some(.0008f, .004f), .roll = some(0.f, .004f), .roped = roll(2) ? .3f : 0.f, .number = 1.f, .trim = 1, .edge = 1, .shown = true};
    for (size_t k = side.n; k-- > 1;) PUSH(&m, x.across, -side.p[k] / across);
    for (size_t k = 0; k < side.n; k++) PUSH(&m, x.across, side.p[k] / across);
    x.down = smith_steps(&m, down, fine, (Floats){0});
    for (size_t k = 0; k < x.down.n; k++) x.down.p[k] /= down;
    if (roll(2)) PUSH(&m, x.holes, smith_round(&m, (V2){{.2f, .5f}}, .15f, .1f, 12));
    if (roll(2)) PUSH(&m, x.holes, smith_slot(&m, (V2){{-.5f, .4f}}, (V2){{-.4f, .7f}}, .05f, .05f, 8));
    for (uint32_t k = roll(6); k; k--) PUSH(&m, x.rivets, ((SheetRivet){{{some(-.9f, .9f), some(.1f, .9f)}}, .003f, (SheetHead)roll(3)}));
    SheetMade whole = {0}, few = {0};
    if ((why = smith_work(&m, &x, &strip, &rim, threads, &whole))) { refused(t, why); mem_close(&m); return; }
    count_mesh(t, &whole.mesh);
    off = spare_off(across * 2.f, down);
    Sheet y = spare_of(&m, &x, x.surface, off, threads);
    if ((why = smith_work(&m, &y, &strip, &rim, threads, &few))) refused(t, why); else count_mesh(t, &few.mesh);
    Mesh by_few = spare_sheet(&m, &whole.mesh, off, x.thick, i % 3 ? &few.mesh : NULL, threads), hair = spare_fewer(&m, &whole.mesh, LIGHT_OFF), cube = block(&m, .3, .3, .3);
    count_mesh(t, &by_few); count_mesh(t, &hair);
    const Mesh *const all[] = {&whole.mesh, &cube}, *const light[] = {&hair, &cube}; const bool may[] = {true, false}, shown[] = {true, i % 2};
    LightGones gone = spare_laid(&m, all, light, may, i % 3 ? shown : NULL, 2, threads);
    for (size_t k = 0; k < gone.n; k++) if (gone.p[k].whole.n) sum(t, gone.p[k].whole.p, gone.p[k].whole.n * sizeof *gone.p[k].whole.p);
    const LightOn on[] = {{0, &hair}, {1, &cube}}; spare_lain(&m, &by_few, on, 2, threads); count_mesh(t, &by_few);
    mem_close(&m);
}

// ---- looked at close
static size_t faults;
static void wants(bool good, const char *what, const char *of, double is) { if (getenv("TOLD") || !good) printf("%s %s, %s: %.4g\n", good ? "ok  " : "BAD ", of, what, is); faults += !good; }
/// The thing a call makes, and one stuff of it.
static RForgedThing made(Mem *m, CallStore *said, const char *text) {
    if (!run(m, text, strlen(text), said) || !said->recipe.assets.n) give_up(text);
    const RAssetRecipe *a = &LAST(said->recipe.assets);
    for (size_t p = 0; p < a->parts.n; p++) { const RForged *f = forge_of(&a->parts.p[p].shape); if (f) return f->what; }
    give_up(text);
}
static Mesh stuff(Mem *m, const RForgedThing *of, const char *name) {
    ForgeMats mats = forge_mats(m, of); ForgeNeeds by = {2, NULL, letters}; Mesh out = {0};
    for (size_t i = 0; i < mats.n; i++) if (!strcmp(mats.p[i].name, name)) { RForged f = {*of, mats.p[i].part}; const char *why = forge_make(m, &f, &by, &out); if (why) give_up(why); }
    return out;
}
/// Which solid each point is of, by a point of it: those whose faces hang together. Points at one place are one.
static Ids solids(Mem *m, const Mesh *a) {
    Mesh w = *a; Ids o = MANY_OF(Ids, w.at.n, i, (uint32_t)i);
    #define TOP(i) ({ uint32_t t_ = (i); while (o.p[t_] != t_) t_ = o.p[t_] = o.p[o.p[t_]]; t_; })
    for (size_t f = 0; f < faces_of(&w); f++) for (uint32_t c = w.from.p[f] + 1; c < w.from.p[f + 1]; c++) o.p[TOP(w.corners.p[c])] = TOP(w.corners.p[w.from.p[f]]);
    for (size_t i = 0; i < o.n; i++) o.p[i] = TOP((uint32_t)i);
    #undef TOP
    return o;
}
static Box3 box_of(const Mesh *a, const Ids *of, uint32_t top) {
    Box3 b = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
    for (size_t i = 0; i < a->at.n; i++) if (of->p[i] == top) for (int k = 0; k < 3; k++) { b.lo.c[k] = leastf(b.lo.c[k], a->at.p[i].c[k]); b.hi.c[k] = mostf(b.hi.c[k], a->at.p[i].c[k]); }
    return b;
}
/// A string let go: no joint turns far in one frame that hardly turned in those beside it (judge/clip.c, "jump").
static void loosed(const char *kind) {
    Mem m; mem_open(&m); CallStore said; char text[80]; snprintf(text, sizeof text, "forge.bow(\"%s\")", kind);
    RForgedThing t = made(&m, &said, text); ForgeWeapon w = {0}; const char *why = forge_weapon(&m, t.arm, true, &w); double worst = 0.;
    if (why) give_up(why);
    for (size_t c = 0; c < w.motions.n; c++) for (size_t j = 0; j < w.joints.n; j++) {
        const ArmMotion *a = &w.motions.p[c]; double fps = a->fps > 0. ? a->fps : 30.; size_t n = (size_t)(a->seconds * fps + 0.5); Floats step = {0}; ArmTurns keys = {0};
        for (size_t i = 0; i < a->turns.n; i++) if (!strcmp(a->turns.p[i].part, w.joints.p[j].name)) PUSH(&m, keys, a->turns.p[i]);
        if (!keys.n) continue;
        V3 was = keys.p[0].by;
        for (size_t f = 1; f <= n; f++) {
            double at = (double)f / fps; size_t k = 0; while (k + 1 < keys.n && keys.p[k + 1].t < at - 1e-6) k++;
            ArmTurn x = keys.p[k], y = keys.p[k + 1 < keys.n ? k + 1 : k]; float s = y.t > x.t ? (float)within((at - x.t) / (y.t - x.t), 0., 1.) : 0.f;
            V3 now = lerp(x.by, y.by, s); PUSH(&m, step, len(sub(now, was))); was = now;
        }
        for (size_t f = 0; f < step.n; f++) {
            float round = 0.f;
            for (int d = -2; d <= 2; d++) if (d && f + (size_t)(d + 2) >= 2 && f + (size_t)(d + 2) - 2 < step.n) round = mostf(round, step.p[f + (size_t)(d + 2) - 2]);
            if ((double)step.p[f] * fps / 30. > 12. && step.p[f] > round * 3.5f + 2.f) worst = most(worst, (double)step.p[f]);
        }
    }
    wants(worst == 0., "degrees jumped in one frame", text, worst);
    // Thread goes with the limbs: at the hand it would be drawn out between the two.
    snprintf(text, sizeof text, "forge.bow(\"%s\", dress=\"plain\", arrow=\"none\")", kind);
    t = made(&m, &said, text); Mesh thread = stuff(&m, &t, "Thread"); double near = 1.;
    for (size_t i = 0; i < thread.at.n; i++) if (X(thread.at.p[i]) > -0.06f) near = least(near, fabs((double)Z(thread.at.p[i])));
    wants(near > 0.11, "metres from the hand to the nearest thread", text, near);
    mem_close(&m);
}
/// Metres of edges between triangles that turn hardly at all from each other and are edges all the same: a zigzag in its shine.
static void edges(const char *call, const char *mat) {
    Mem m; mem_open(&m); CallStore said; RForgedThing t = made(&m, &said, call); Mesh a = stuff(&m, &t, mat); Layer *l = mesh_layer(&a, "soft"); double long_ = 0.;
    EdgeMap e = edges_of(&m, &a, 2);
    for (size_t i = 0; l && i < e.ends.n; i++) {
        uint32_t f[2];
        if (!edge_twins(&e, i, f)) continue;
        float x = l->data.f32.p[f[0]], y = l->data.f32.p[f[1]], turn = deg(acosf(withinf(dot(unit(face_way(&a, f[0])), unit(face_way(&a, f[1]))), -1.f, 1.f)));
        if (x < 0.f && y < 0.f && turn > 0.5f && turn < 25.f) long_ += (double)len(sub(a.at.p[e.ends.p[i].v[0]], a.at.p[e.ends.p[i].v[1]]));
    }
    char what[80]; snprintf(what, sizeof what, "metres of zigzag in its %s", mat);
    wants(long_ < 0.1, what, call, long_);
    mem_close(&m);
}
/// The solids of a gun's stuff, each by its box.
typedef struct { Box3 box; uint32_t top; } Solid1;
LIST(Solid1, Solids1);
static Solids1 pieces(Mem *m, const Mesh *a, Ids *of) {
    Solids1 o = {0}; *of = solids(m, a);
    for (uint32_t i = 0; i < of->n; i++) if (of->p[i] == i) PUSH(m, o, ((Solid1){box_of(a, of, i), i}));
    return o;
}
/// How long all edges along `way` are that turn by `least_` to `most_` degrees.
static double turning(Mem *m, const Mesh *a, int way, float least_, float most_) {
    EdgeMap e = edges_of(m, a, 2); double long_ = 0.;
    for (size_t i = 0; i < e.ends.n; i++) {
        uint32_t f[2]; V3 d = sub(a->at.p[e.ends.p[i].v[1]], a->at.p[e.ends.p[i].v[0]]);
        if (!(fabsf(d.c[way]) > len(d) * 0.98f) || !edge_twins(&e, i, f)) continue;
        float turn = deg(acosf(withinf(dot(unit(face_way(a, f[0])), unit(face_way(a, f[1]))), -1.f, 1.f)));
        if (turn >= least_ && turn < most_) long_ += (double)len(d);
    }
    return long_;
}
/// How high over a mesh a place is, straight down; FLT_MAX: over nothing.
static float over(const Mesh *a, V3 p) {
    float o = FLT_MAX;
    for (size_t f = 0; f < faces_of(a); f++) for (uint32_t c = a->from.p[f] + 2; c < a->from.p[f + 1]; c++) {
        V3 q[3] = {a->at.p[a->corners.p[a->from.p[f]]], a->at.p[a->corners.p[c - 1]], a->at.p[a->corners.p[c]]}; float w[3], all = 0.f;
        for (int k = 0; k < 3; k++) { V3 x = sub(q[(k + 1) % 3], p), y = sub(q[(k + 2) % 3], p); w[k] = X(x) * Y(y) - Y(x) * X(y); all += w[k]; }
        if (fabsf(all) < 1e-12f || w[0] / all < 0.f || w[1] / all < 0.f || w[2] / all < 0.f) continue;
        float z = (w[0] * Z(q[0]) + w[1] * Z(q[1]) + w[2] * Z(q[2])) / all;
        if (z <= Z(p) + 1e-3f) o = leastf(o, Z(p) - z);
    }
    return o;
}
static void guns(void) {
    Mem m; mem_open(&m); CallStore said; Ids of; double long_;
    // Its rings hold a scope by the bare tube: no drum, bell or eyepiece in them.
    const char *call = "forge.gun(\"rifle\", fit=[\"scope\"])"; RForgedThing t = made(&m, &said, call); Mesh a = stuff(&m, &t, "Gear"); Solids1 all = pieces(&m, &a, &of);
    size_t tube = 0; double wide = 0.; int rings = 0;
    for (size_t i = 0; i < all.n; i++) if (Y(all.p[i].box.hi) - Y(all.p[i].box.lo) > Y(all.p[tube].box.hi) - Y(all.p[tube].box.lo)) tube = i;
    V3 mid = mul(add(all.p[tube].box.lo, all.p[tube].box.hi), 0.5f); float bare_ = FLT_MAX;
    #define FAR(p) hypotf(X(p) - X(mid), Z(p) - Z(mid))
    #define INSIDE(q, box) (Y(q) > Y((box).lo) - 1e-3f && Y(q) < Y((box).hi) + 1e-3f)
    // Along its length: what stands on the tube between two rings of points counts by its faces.
    for (size_t f = 0; f < faces_of(&a); f++) if (of.p[a.corners.p[a.from.p[f]]] == all.p[tube].top) for (uint32_t c = a.from.p[f]; c < a.from.p[f + 1]; c++) { V3 p = a.at.p[a.corners.p[c]]; if (fabsf(Y(p) - Y(mid)) < 0.07f) bare_ = leastf(bare_, FAR(p)); }
    for (size_t i = 0; i < all.n; i++) {
        Box3 k = all.p[i].box;
        if (i == tube || !(X(k.lo) < X(mid) - bare_ && X(k.hi) > X(mid) + bare_ && Z(k.lo) < Z(all.p[tube].box.lo))) continue;
        rings++;
        for (size_t p = 0; p < a.at.n; p++) if (of.p[p] == all.p[tube].top && INSIDE(a.at.p[p], k)) wide = most(wide, (double)(FAR(a.at.p[p]) / bare_));
    }
    wants(rings == 2 && wide < 1.05, "times the bare tube, the thickest a ring of the scope is round", call, wide);
    #undef FAR
    #undef INSIDE
    // What is looked through, or at against the light, a hand from the eye.
    call = "forge.gun(\"rifle\", fit=[\"reddot\"], detail=\"game\")"; t = made(&m, &said, call); a = stuff(&m, &t, "Glass"); long_ = turning(&m, &a, 1, 11.f, 89.f);
    wants(long_ < 0.015, "metres of edge at corners of the lens", call, long_);
    // Guards, whose edges lie across the gun: in steps of twelve degrees they are corners.
    static const struct { const char *call, *mat; double most_; } G[] = {{"forge.gun(\"pistol\")", "Polymer", 0.15}, {"forge.gun(\"revolver\")", "Steel", 0.10}, {"forge.gun(\"shotgun\")", "Bright", 0.30}};
    for (size_t i = 0; i < COUNT(G); i++) { t = made(&m, &said, G[i].call); a = stuff(&m, &t, G[i].mat); long_ = turning(&m, &a, 0, 10.5f, 13.f); wants(long_ < G[i].most_, "metres of corners of twelve degrees across it", G[i].call, long_); }
    // The lever lies on what it locks.
    call = "forge.gun(\"shotgun\")"; t = made(&m, &said, call); Mesh body = stuff(&m, &t, "Bright"); RGun lever = *t.gun; lever.only = (RTextOpt){true, T("lever")}; t.gun = &lever; a = stuff(&m, &t, "Steel");
    float gap = 0.f, low = FLT_MAX;
    for (size_t i = 0; i < a.at.n; i++) if (Z(a.at.p[i]) < low) { low = Z(a.at.p[i]); gap = over(&body, a.at.p[i]); }
    wants(gap < 0.0015f, "metres between the lowest of its lever and the body", call, (double)gap);
    mem_close(&m);
}
/// Something round drawn by five places is round: no corner of more than so many degrees along it.
static void knob(void) {
    Mem own; mem_open(&own); Mem *m = &own; V2s prof = LINE2(7, i, v2(0.02f * sinf(FPI * (float)i / 6.f), -0.02f * cosf(FPI * (float)i / 6.f))); ArmBody *b = arm_body(m); float worst = 0.f;
    arm_turned(b, v3(0.f, 0.f, 0.f), AXIS_Z, AXIS_X, prof, 24, 0.f, SOFT(1));
    Mesh a = arm_skin(b, 1); V2s l = {0};
    for (size_t i = 0; i < a.at.n; i++) { V3 p = a.at.p[i]; V2 q = v2(hypotf(X(p), Y(p)), Z(p)); size_t at = 0; while (at < l.n && Y(l.p[at]) < Y(q) - 1e-6f) at++; if (at < l.n && fabsf(Y(l.p[at]) - Y(q)) < 1e-5f) continue; PUSH(m, l, q); for (size_t k = l.n - 1; k > at; k--) l.p[k] = l.p[k - 1]; l.p[at] = q; }
    for (size_t i = 1; i + 1 < l.n; i++) { V2 x = v2(X(l.p[i]) - X(l.p[i - 1]), Y(l.p[i]) - Y(l.p[i - 1])), y = v2(X(l.p[i + 1]) - X(l.p[i]), Y(l.p[i + 1]) - Y(l.p[i])); worst = mostf(worst, deg(fabsf(atan2f(X(x) * Y(y) - Y(x) * X(y), X(x) * X(y) + Y(x) * Y(y))))); }
    wants(worst < 18.f, "degrees at the worst corner of a knob drawn by seven places", "arm_turned", (double)worst);
    mem_close(m);
}
/// What a stuff of it is painted with.
static RLayers coats(Mem *m, CallStore *said, const char *call, const char *mat) {
    RForgedThing t = made(m, said, call); RLayers l = {0}; ForgePaints p = {.wear = .5, .dirt = .4, .age = .3, .seed = 4, .color = {true, d3(.35, .02, .02)}, .second = {true, d3(.6, .5, .3)}, .field = T("quarterly")};
    if (t.is == FORGED_THING_GUN) { RTextMats all = forge_gun_paint(m, t.gun); for (size_t i = 0; i < all.n; i++) if (recipe_is(all.p[i].a, mat)) l = all.p[i].b.layers; }
    else if (!forge_arm_paint(m, t.arm, mat, &p, &l)) l.n = 0;
    if (!l.n) give_up(call);
    return l;
}
/// The numbers in the words of a coat after `word`, three by three; how many threes.
static size_t threes(Text x, const char *word, D3 *out, size_t most_) {
    size_t n = 0, w = strlen(word);
    for (size_t i = 0; i + w < x.n; i++) if (!memcmp(x.p + i, word, w)) {
        // As far as this value goes: to where its brackets close.
        int deep = 0;
        for (size_t k = i + w; k < x.n; k++) {
            if (x.p[k] == '(' || x.p[k] == '{') deep++;
            if ((x.p[k] == ')' || x.p[k] == '}') && --deep <= 0) break;
            D3 v; if (x.p[k] == '[' && n < most_ && sscanf(x.p + k, "[%lf, %lf, %lf]", &v.c[0], &v.c[1], &v.c[2]) == 3 && v.c[0] != 1.) out[n++] = v;
        }
        break;
    }
    return n;
}
/// How much of a coat there is where it is whole, the last number of its mask; and how far from the middle of a wave it begins.
static double part_of(Text x) { double o = 1.; bool in = false; for (size_t i = 0; i + 8 < x.n; i++) { in |= !memcmp(x.p + i, "mask: ", 6); if (!memcmp(x.p + i, "fill: ", 6)) in = false; if (in && !memcmp(x.p + i, "Num(", 4)) o = strtod(x.p + i + 4, NULL); } return o; }
static double from_of(Text x) { double o = 0.; bool in = false; for (size_t i = 0; i + 8 < x.n; i++) { in |= !memcmp(x.p + i, "period: ", 8); if (in && o <= 0. && !memcmp(x.p + i, ", a: ", 5)) o = strtod(x.p + i + 5, NULL); } return o; }
#define EACH_COAT(call, mat, l, seen, n, ...) do { Mem m; mem_open(&m); CallStore said; RLayers all_ = coats(&m, &said, call, mat); \
    for (size_t i_ = 0; i_ < all_.n; i_++) { RLayers one_ = {0}; const RLayer *l = &all_.p[i_]; (void)l; PUSH(&m, one_, all_.p[i_]); D3 seen[12]; Text text = recipe_debug(&m, recipe_way_RLayers(), &one_); size_t n = threes(text, "color: Some", seen, 12); (void)n; (void)text; __VA_ARGS__; } mem_close(&m); } while (0)
static bool no_metal(const RLayer *l) { return l->metal && l->metal->is == FIELD_NUM && l->metal->num <= 0.; }
static void painted(void) {
    double green = 0., dust = 0., pale = 0., first = -1., hide = 0., stripe = 0.;
    // A round lies in its chamber, in shelter, and does not go green there.
    EACH_COAT("forge.gun(\"revolver\")", "Brass", l, c, n, for (size_t i = 0; i < n; i++) green = most(green, c[i].c[1] / c[i].c[0]));
    wants(green < 1., "times as green as red, its greenest coat", "forge.gun(\"revolver\"), Brass", green);
    // Grime on dark steel takes light away: a coat of its own that is no metal shines brighter than the steel.
    EACH_COAT("forge.gun(\"pistol\")", "Steel", l, c, n, if (!l->multiply && no_metal(l)) dust += 1.);
    wants(dust == 0., "coats of dust on dark steel", "forge.gun(\"pistol\"), Steel", dust);
    EACH_COAT("forge.gun(\"rifle\")", "Polymer", l, c, n, if (no_metal(l)) for (size_t i = 0; i < n; i++) pale = most(pale, c[i].c[0]));
    wants(pale < 0.08, "how bright the dust in its grooves is", "forge.gun(\"rifle\"), Polymer", pale);
    // Dark steel is a skin on bright steel: a stain on steel that is dark itself is paler than it.
    EACH_COAT("forge.axe(\"bearded\", dress=\"plain\")", "Blade", l, c, n, if (first < 0. && n) first = c[0].c[0]);
    // A round grip is an edge all over to what finds edges: worn as a bag is, half of it was bare hide.
    EACH_COAT("forge.sword(\"arming\")", "Grip", l, c, n, if (!l->multiply) for (size_t i = 0; i < n; i++) if (c[i].c[0] > 0.35) hide = most(hide, part_of(text)));
    wants(hide < 0.3, "how much of bare hide shows where it does", "forge.sword(\"arming\"), Grip", hide);
    // A joint under paint is a hair wide, not a stripe of three centimetres laid over chips and all.
    EACH_COAT("forge.shield(\"heater\")", "Face", l, c, n, if (l->multiply && l->height) stripe = most(stripe, from_of(text)));
    wants(stripe < 0.004, "metres from a joint its dark begins", "forge.shield(\"heater\"), Face", stripe);
    wants(first > 0.3, "how bright the steel under its skin is", "forge.axe(\"bearded\"), Blade", first);
}
/// Helmets: no skin of the head comes through the steel; no plate is folded over itself; and few faces round a hole look the way the metal does.
static void helmets(void) {
    Mem m; mem_open(&m); V3s pts = {0}; Skull s;
    // A head with a high square brow, as many have.
    for (int i = 0; i < 60; i++) for (int j = 0; j < 60; j++) {
        float e = FPI * ((float)i + .5f) / 60.f, a = FTAU * (float)j / 60.f, r = powf(sinf(e), .62f);
        PUSH(&m, pts, v3(sinf(a) * r * .076f, -cosf(a) * r * .098f, 1.62f + signum(cosf(e)) * powf(fabsf(cosf(e)), .8f) * .118f));
    }
    const char *why = helm_skull(&m, pts, v3(0.f, .02f, 1.5f), &s);
    if (why) give_up(why);
    for (size_t k = 0; k < COUNT(HELM_KINDS); k++) {
        const char *plates[4]; size_t n = helm_plates(HELM_KINDS[k], plates); float low = FLT_MAX, off = 0.f; size_t folds = 0;
        for (size_t p = 0; p < n; p++) {
            HelmAsk a = {.kind = HELM_KINDS[k], .plate = plates[p], .thick = .0016f, .roll = .002f, .border = .008f, .step = .001f, .fine = .008f, .trim = 1, .few = true}; HelmMade o = {0};
            if ((why = helm_make(&m, &a, &s, 2, &o))) give_up(why);
            size_t ways[2] = {0};
            for (size_t f = 0; f < o.outer.n; f++) { const V3 *q = o.outer.p[f].p; V3 w = cross(sub(q[1], q[0]), sub(q[2], q[0])); if (len(w) > 1e-9f) ways[dot(w, sub(q[0], s.at)) < 0.f]++; }
            folds += least_of(ways[0], ways[1]);
            // From the middle of the head out through each place of the skin above the brow: how far on the steel is.
            if (!*plates[p]) for (size_t i = 0; i < pts.n; i++) {
                V3 d = sub(pts.p[i], s.at); float r = len(d); if (Z(d) < r * .3f) continue;
                d = mul(d, 1.f / r);
                for (size_t f = 0; f < o.outer.n; f++) {
                    const V3 *q = o.outer.p[f].p; V3 e1 = sub(q[1], q[0]), e2 = sub(q[2], q[0]), h = cross(d, e2), at = sub(s.at, q[0]); float det = dot(e1, h);
                    if (fabsf(det) < 1e-12f) continue;
                    float u = dot(at, h) / det; V3 x = cross(at, e1); float v = dot(d, x) / det, t = dot(e2, x) / det;
                    if (u >= 0.f && v >= 0.f && u + v <= 1.f && t > 0.f) low = leastf(low, t - r);
                }
            }
            // Of the light make: a point by a hole, against the nearest face of the whole one.
            Layer *way = mesh_layer(&o.light, "normal"); Layer *worn = mesh_layer(&o.light, "worn"); double far_ = 0.; size_t many = 0;
            if (strcmp(plates[p], "front") && strcmp(plates[p], "visor")) continue;
            for (size_t f = 0; way && way->by == BY_POINT && worn && f < faces_of(&o.light); f++) if (!worn->data.u32.p[f]) for (uint32_t c = o.light.from.p[f]; c < o.light.from.p[f + 1]; c++) {
                V3 at = o.light.at.p[o.light.corners.p[c]], on = {{0.f, 0.f, 0.f}}; float round = fabsf(X(at) - X(s.at));
                if (round < .012f || round > .06f || Z(at) > Z(s.at) - .01f || Z(at) < Z(s.at) - .06f) continue;
                for (size_t g = 0; g < o.outer.n; g++) { const V3 *q = o.outer.p[g].p; V3 mid = mul(add(add(q[0], q[1]), q[2]), 1.f / 3.f); float d = len(sub(mid, at)); if (d < .006f) on = add(on, cross(sub(q[1], q[0]), sub(q[2], q[0]))); }
                if (len(on) < 1e-12f) continue;
                float is = deg(acosf(withinf(dot(unit(on), way->data.v3.p[o.light.corners.p[c]]), -1.f, 1.f)));
                if (is < 45.f) { far_ += (double)is; many++; }                  // past that it is a wall of the hole
            }
            if (many) off = mostf(off, (float)(far_ / (double)many));
        }
        wants(low > .0025f, "metres from its steel to the skin of the brow", HELM_KINDS[k], (double)low);
        // The others curve in under the jaw by themselves.
        if (!strcmp(HELM_KINDS[k], "barbute")) wants(!folds, "faces folded under", HELM_KINDS[k], (double)folds);
        wants(off < 5.f, "degrees a point round its holes looks away from the metal, on the whole", HELM_KINDS[k], (double)off);
    }
    mem_close(&m);
}
static void close_(void) {
    static const char *const BOWS[] = {"longbow", "flatbow", "recurve", "horse"};
    for (size_t i = 0; i < COUNT(BOWS); i++) loosed(BOWS[i]);
    painted(); guns(); knob(); helmets();
    edges("forge.halberd(\"halberd\")", "Blade"); edges("forge.hammer(\"war\")", "Steel"); edges("forge.axe(\"battle\")", "Blade");
}

/// What lies on the block lies on it: no point of it further in than a hair, no edge of it open.
static void laid_(const Lines *l) {
    ForgeNeeds by = {2, NULL, letters};
    for (size_t i = 0; i < l->n; i++) {
        Mem m; mem_open(&m); CallStore said; char name[90], room[400]; snprintf(room, sizeof room, "%.*s", (int)(l->len[i] < 399 ? l->len[i] : 399), l->at[i]); snprintf(name, sizeof name, "%.*s", (int)(l->len[i] < 80 ? l->len[i] : 80), l->at[i]);
        if (!run(&m, l->at[i], l->len[i], &said)) { wants(false, "is made", name, 0.); mem_close(&m); continue; }
        const Mesh on = block(&m, 1., 1., 1.); const RParts *parts = &LAST(said.recipe.assets).parts; size_t many = 0;
        for (size_t p = 0; p < parts->n; p++) {
            const RShape *s = &parts->p[p].shape; const RTie *tie = forge_tie(s); const RForged *f = forge_of(s); Mesh one = {0}; float deep = 0.f;
            if (!tie && !f) continue;
            const char *why = tie ? forge_tied(&m, tie, &on, &by, &one) : forge_make(&m, f, &by, &one); many++;
            if (why) { printf("%s\n", why); wants(false, "is made", name, (double)p); continue; }
            for (size_t q = 0; tie && q < one.at.n; q++) { const V3 a = one.at.p[q]; deep = mostf(deep, 0.5f - mostf(mostf(fabsf(X(a)), fabsf(Y(a))), fabsf(Z(a)))); }
            // What goes into a seam, a rivet, a tucked end and a frayed one go in on purpose.
            const bool in = strstr(room, "seam") || strstr(room, "rivets") || strstr(room, "frayed") || strstr(room, "\"cord\"");
            wants(in || deep < 0.0028f, "into the block by", name, (double)deep);
            // Each edge as often one way as the other.
            one = mesh_weld(&m, &one, 1e-6f, 1); uint64_t way = 0; double all = 0.;
            for (size_t c = 0; c < faces_of(&one); c++) for (uint32_t k = one.from.p[c], n = one.from.p[c + 1] - k, e = 0; e < n; e++) {
                const uint64_t a = one.corners.p[k + e] + 1u, b = one.corners.p[k + (e + 1) % n] + 1u, h = (a * 0x9E3779B97F4A7C15u) ^ (b * 0xC2B2AE3D27D4EB4Fu), g = (b * 0x9E3779B97F4A7C15u) ^ (a * 0xC2B2AE3D27D4EB4Fu);
                way += h * h; way -= g * g; all++;
            }
            // A stitch is open at both its ends, down in the strap.
            wants((tie && tie->part == 2) || (!way && all > 0.), "every edge has two faces", name, all);
        }
        wants(many > 0, "has parts", name, (double)many);
        mem_close(&m);
    }
}

/// A thing's words with some of them changed: a number for another, a word for another, a piece gone.
static void spoil(Tally *t, const Lines *l) {
    // Larger by a half at most: the calls hold sizes within limits, and past those both languages fill the memory.
    static const double TIMES[] = {0., -0., -1., .5, .9, 1.1, 1.5, .01};
    Mem m; mem_open(&m); CallStore said; size_t i = roll(l->n); ForgeNeeds by = {1 + roll(3), NULL, letters}; char *to = malloc(1 << 16);
    if (!to) exit(1);
    if (run(&m, l->at[i], l->len[i], &said)) for (size_t a = 0; a < said.recipe.assets.n; a++) {
        const RParts *parts = &said.recipe.assets.p[a].parts;
        if (parts->n < 2) continue;
        const RShape *shape_ = &parts->p[1 + roll(parts->n - 1)].shape; const RForged *f = forge_of(shape_); RForged g; const RTie *tie = f ? NULL : forge_tie(shape_); RLine laid;
        if (tie ? tie->what.is != LINE_BELAY && tie->what.is != LINE_SWATHE : !f || f->what.is == FORGED_THING_GUN) continue;
        Text x = tie ? recipe_debug(&m, recipe_way_RLine(), &tie->what) : recipe_debug(&m, recipe_way_RForged(), f); size_t n = 0; uint32_t often = 2 + roll(30);
        for (size_t k = 0; k < x.n && n < (1 << 16) - 64;) {
            char c = x.p[k], was = k ? x.p[k - 1] : ' ';
            if (((c >= '0' && c <= '9') || c == '-') && strchr(" ([", was)) {
                size_t e = k; bool dot = false;
                while (e < x.n && strchr("0123456789.e-", x.p[e])) dot |= x.p[e++] == '.';
                if (!roll(often)) {
                    double was_ = strtod(x.p + k, NULL); char odd[40];
                    if (dot) snprintf(odd, sizeof odd, "%.17g", was_ * TIMES[roll(COUNT(TIMES))]); else snprintf(odd, sizeof odd, "%d", (int)least(fabs(was_) + roll(3), 255.) / (int)(1 + roll(2)));
                    size_t many = strlen(odd); copy(to + n, odd, many); n += many;
                    if (dot && !strpbrk(odd, ".e")) { copy(to + n, ".0", 2); n += 2; }
                    k = e; continue;
                }
                while (k < e) to[n++] = x.p[k++];
                continue;
            }
            to[n++] = c; k++;
            if (c == '"' && !roll(400)) to[n++] = 'x';
        }
        if (getenv("SPOILT")) fprintf(stderr, "%.*s\n", (int)n, to);
        if (tie) {
            RTie odd = *tie; const Mesh on = block(&m, 1., 1., 1.); Mesh out = {0};
            if (!recipe_read(&m, recipe_way_RLine(), (Text){to, n}, &laid)) { t->refused++; continue; }
            odd.what = laid; const char *why = forge_tied(&m, &odd, &on, &by, &out); if (why) refused(t, why); else count_mesh(t, &out);
        } else if (recipe_read(&m, recipe_way_RForged(), (Text){to, n}, &g)) thing(t, &m, &g.what, &by); else t->refused++;
    }
    free(to);
    mem_close(&m);
}

int main(int n, char **a) {
    Tally t = {.bits = 14695981039346656037u};
    if (n < 2) return 1;
    if (!strcmp(a[1], "kinds")) kinds(&t);
    else if (!strcmp(a[1], "close")) { close_(); printf("%zu faults\n", faults); return faults > 0; }
    else if (!strcmp(a[1], "worn") && n > 2) for (uint32_t i = 0; i < (uint32_t)atoi(a[2]); i++) worn(&t, i);
    else if (!strcmp(a[1], "speed") && n > 3) {
        ForgeNeeds by = {(unsigned)atoi(a[3]), NULL, letters}; struct timespec from, to; double best = 1e9;
        for (int i = 0; i < 10; i++) { clock_gettime(CLOCK_MONOTONIC, &from); line(&t, a[2], strlen(a[2]), &by); clock_gettime(CLOCK_MONOTONIC, &to); best = least(best, (double)(to.tv_sec - from.tv_sec) + (double)(to.tv_nsec - from.tv_nsec) * 1e-9); }
        printf("%.2f ms\n", best * 1e3);
        return 0;
    } else if (n > 2) {
        Lines l = load(a[2]); int many = n > 3 ? atoi(a[3]) : 0;
        if (!strcmp(a[1], "laid")) { laid_(&l); free(l.text); printf("%zu faults\n", faults); return faults > 0; }
        if (!strcmp(a[1], "all")) every(&t, &l, 2, 1);
        else if (!strcmp(a[1], "race")) {
            pthread_t on[8]; Racer r[8] = {0};
            if (many > 8) many = 8;
            for (int i = 0; i < many; i++) { r[i] = (Racer){&l, t}; if (pthread_create(&on[i], NULL, runs, &r[i])) return 1; }
            for (int i = 0; i < many; i++) pthread_join(on[i], NULL);
            for (int i = 1; i < many; i++) if (r[i].t.bits != r[0].t.bits) give_up("not the same on every thread");
            t = r[0].t;
        } else for (int i = 0; i < many; i++) spoil(&t, &l);
        free(l.text);
    }
    printf("%zu parts, %zu points, %zu refused, %016llx\n", t.things, t.points, t.refused, (unsigned long long)t.bits);
    return 0;
}
