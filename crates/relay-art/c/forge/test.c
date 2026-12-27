// All that is forged, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh). What the bits should
// be is tests/c_forge.rs's to say; here gcc and clang have only to agree on them.
//   test all <file>        what each call of tests/c_recipe/forged.txt or worn.txt is made of, every part of it
//   test kinds             every kind of weapon, and every kind of gun with the words it may have
//   test worn <n>          n hats, n helmets and n sheets, each on a head of its own or bent its own way, and their light makes
//   test spoil <file> <n>  n things of that file whose words were changed: each is made, or refused with a reason
//   test race <file> <n>   n threads, each with every fifth line of the file and 3 threads of its own
//   test speed <words>     one call, ten times: `test speed 'forge.sword("arming")' 1`
// run: all ../tests/c_recipe/forged.txt
// run: all ../tests/c_recipe/worn.txt
// run: kinds
// run: worn 6
// run: spoil ../tests/c_recipe/forged.txt 250
// threads: race ../tests/c_recipe/forged.txt 2
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "forge/in.h"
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
    const char *kind = HELM_KINDS[i % 5]; size_t n = helm_plates(kind, plates);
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

/// A thing's words with some of them changed: a number for another, a word for another, a piece gone.
static void spoil(Tally *t, const Lines *l) {
    // Larger by a half at most: the calls hold sizes within limits, and past those both languages fill the memory.
    static const double TIMES[] = {0., -0., -1., .5, .9, 1.1, 1.5, .01};
    Mem m; mem_open(&m); CallStore said; size_t i = roll(l->n); ForgeNeeds by = {1 + roll(3), NULL, letters}; char *to = malloc(1 << 16);
    if (!to) exit(1);
    if (run(&m, l->at[i], l->len[i], &said)) for (size_t a = 0; a < said.recipe.assets.n; a++) {
        const RParts *parts = &said.recipe.assets.p[a].parts;
        if (parts->n < 2) continue;
        const RForged *f = forge_of(&parts->p[1 + roll(parts->n - 1)].shape); RForged g;
        if (!f || f->what.is == FORGED_THING_GUN) continue;
        Text x = recipe_debug(&m, recipe_way_RForged(), f); size_t n = 0; uint32_t often = 2 + roll(30);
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
        if (recipe_read(&m, recipe_way_RForged(), (Text){to, n}, &g)) thing(t, &m, &g.what, &by); else t->refused++;
    }
    free(to);
    mem_close(&m);
}

int main(int n, char **a) {
    Tally t = {.bits = 14695981039346656037u};
    if (n < 2) return 1;
    if (!strcmp(a[1], "kinds")) kinds(&t);
    else if (!strcmp(a[1], "worn") && n > 2) for (uint32_t i = 0; i < (uint32_t)atoi(a[2]); i++) worn(&t, i);
    else if (!strcmp(a[1], "speed") && n > 3) {
        ForgeNeeds by = {(unsigned)atoi(a[3]), NULL, letters}; struct timespec from, to; double best = 1e9;
        for (int i = 0; i < 10; i++) { clock_gettime(CLOCK_MONOTONIC, &from); line(&t, a[2], strlen(a[2]), &by); clock_gettime(CLOCK_MONOTONIC, &to); best = least(best, (double)(to.tv_sec - from.tv_sec) + (double)(to.tv_nsec - from.tv_nsec) * 1e-9); }
        printf("%.2f ms\n", best * 1e3);
        return 0;
    } else if (n > 2) {
        Lines l = load(a[2]); int many = n > 3 ? atoi(a[3]) : 0;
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
