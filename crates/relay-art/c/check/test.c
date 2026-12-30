// A project's rules and a .glb from elsewhere, by themselves and spoilt, for the tools that find memory errors (check.sh).
//   test rules <n>             n spoilt art.toml: read, or refused in words
//   test file <n> <glb ..>     each file, whole and n times spoilt: checked, or its findings say it is none
//   test places 1              where a finding says it is: read out of its words, and put into them
//   test pairs <recipe>        of its things in pairs, the first has a fault and the second, much like it, has not: the check is the name's first word
//   test auto <recipe>         farther versions that were chosen by lods="auto": there are some, and an export refuses none of them
//   test told <recipe>         what is said of the faults of told.star: of the part that has most of them, with a place, and the line that called for it
//   test spoilt <n>            what an agent spoils in a sound model by mistake (harm.h), each told and the sound one not, on n threads
// run: places 1
// run: spoilt 1
// threads: spoilt 4
// run: rules 25000
// run: told ../tests/whole/told.star
// run: pairs ../tests/whole/pairs.star
// run: far ../tests/whole/far_urchin.star
// run: auto ../tests/whole/auto.star
// run: auto ../tests/mixed/look_far_states.star
// run: file 250 ../tests/whole/crate.glb ../../relay-solid/tests/lid.glb
#include "check/check.h"
#include "check/harm.h"
#include "check/toml.h"
#include <stdio.h>
#include <stdlib.h>

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static const char RULES[] =
    "# a project\n[defaults]\nbudget = 20_000\ncollision = \"required\"\nmax_materials = 0x10\ntexel = 2.5e1\nclosed = true\n[[class]]\nname = \"prop\"\nmatch = [\"SM_*\", 'SM_\\x',\n  \"\"\"SM\n_\"\"\"]\npivot = \"base\"\n"
    "size_max = [1, 1.5, +3]\n[[class]]\nname = \"far\"\nmatch = []\nclose = false\n[room]\nmin = [0, 0, 0]\nmax = [3, 3, 3]\n[layout]\ngap = 0.1\nembed = [\"SM_W\\u00e4nde\"]\n[look]\nkind = \"toon\"\nink = 0.01\npalette = [\"#102030\", '#ffeedd']\nsteps = 4\n";
static void rules(int many) {
    uint32_t s = 11;
    size_t good = 0;
    for (int i = 0; i < many; i++) {
        Mem m;
        Bytes b = {0};
        mem_open(&m);
        size_t n = sizeof RULES - 1;
        SIZED(&m, b, n + 64);
        copy(b.p, RULES, n);
        for (uint32_t k = i ? 1 + next(&s) % 5 : 0; k; k--) {
            size_t at = next(&s) % n;
            uint32_t how = next(&s) % 5;
            if (how == 0 && n > 1) { memmove(b.p + at, b.p + at + 1, n - at - 1); n--; }
            else if (how == 1 && n < b.n) { memmove(b.p + at + 1, b.p + at, n - at); b.p[at] = (uint8_t)"[]{}=\"'\n#.,_-+0\\"[next(&s) % 16]; n++; }
            else if (how == 2) n = at + 1;
            else if (how == 3) b.p[at] = (uint8_t)next(&s);
            else { size_t to = next(&s) % n, k_ = next(&s) % 20; if (at + k_ < n && to + k_ < n) memmove(b.p + to, b.p + at, k_); }
        }
        // In a place of its own size, so that one step too far is seen.
        Bytes own = {0};
        SIZED(&m, own, n);
        copy(own.p, b.p, n);
        CheckConfig c;
        const char *why = check_config(&m, (Text){(const char *)own.p, n}, &c);
        if (why && !*why) SAY("refused without a reason\n");
        if (!i && why) SAY("%s\n", why);
        // The game's look is one call, whatever stands in it: nothing gets out of its quotes.
        static const char LOOK[] = "look(ink=0.01, kind=\"toon\", palette=[\"#102030\", \"#ffeedd\"], steps=4)";
        if (!i && (!c.look || strcmp(c.look, LOOK))) SAY("[look] is %s and not %s\n", c.look ? c.look : "none", LOOK);
        if (!why && c.look && (strncmp(c.look, "look(", 5) || c.look[strlen(c.look) - 1] != ')' || strchr(c.look, '\n'))) SAY("[look] is `%s`\n", c.look);
        good += !why;
        if (!why) jot_text(&m, check_rules_tree(&m, check_rules(&c, "SM_Crate")), false);
        mem_close(&m);
    }
    printf("%d rules, %zu of them good\n", many, good);
}
static void file(int many, const char *path) {
    Mem m;
    Bytes b = {0};
    Wrong w;
    uint32_t s = 5;
    size_t found = 0;
    mem_open(&m);
    if (!file_load(&m, path, 1 << 24, &b, &w)) SAY("%s\n", w.why);
    const CheckRules r = check_usual();
    for (int i = 0; i <= many; i++) {
        Mem own;
        Bytes x = {0};
        mem_open(&own);
        size_t n = i % 4 == 3 ? next(&s) % (b.n + 1) : b.n;
        SIZED(&own, x, n);
        copy(x.p, b.p, n);
        // Its JSON more often than what is behind it, which is longer.
        for (uint32_t k = i ? next(&s) % 6 : 0; n && k; k--) x.p[next(&s) % (next(&s) % 2 && n > 2000 ? 2000 : n)] = (uint8_t)(next(&s) % 3 ? '0' + next(&s) % 10 : next(&s));
        CheckFindings f = check_file(&own, x.p, n, &r);
        check_sort(&f);
        for (size_t k = 0; k < f.n; k++) if (!AT(f, k).message || !*AT(f, k).message) SAY("a finding without words\n");
        found += f.n;
        jot_text(&own, check_findings(&own, &f), false);
        mem_close(&own);
    }
    mem_close(&m);
    printf("%s: %d times, %zu findings\n", path, many + 1, found);
}
static void places(void) {
    static const struct { const char *said; bool is; float at[3]; } OF[] = {
        {"a hole at (-0.1, 0.02, 3)", true, {-.1f, .02f, 3.f}}, {"the most at [1, 2, -3e-2] of it", true, {1.f, 2.f, -.03f}}, {"walls (down to 5e-07 mm), thin: (0.065, -0.05, 0.203); (1, 1, 1)", true, {.065f, -.05f, .203f}},
        {"no place (of the whole)", false, {0}}, {"(1, 2)", false, {0}}, {"(1, 2, 3", false, {0}}, {"(1, 2, 3]", false, {0}}, {"(nan, 0, 0)", false, {0}}, {"(1e40, 0, 0)", false, {0}}, {"(1, 2, 3, 4)", false, {0}}, {"((0x1, 1, 1)", false, {0}}, {"(", false, {0}}, {"", false, {0}},
    };
    Mem m;
    mem_open(&m);
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) {
        V3 at = v3(0.f, 0.f, 0.f);
        const bool is = check_place(OF[i].said, &at);
        if (is != OF[i].is) SAY("`%s`: %s\n", OF[i].said, is ? "a place" : "no place");
        for (int k = 0; k < 3; k++) if (is && fabsf(at.c[k] - OF[i].at[k]) > 1e-6f) SAY("`%s`: %g\n", OF[i].said, (double)at.c[k]);
    }
    // Two squares, one at x 5, that share one place of their picture: the place is on one of them, and in the words.
    V3s at = {0};
    V2s uv = {0};
    Tris t = {0};
    static const float ON[4][2] = {{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}};
    for (uint32_t q = 0; q < 2; q++) {
        for (int k = 0; k < 4; k++) PUSH(&m, at, v3(5.f * (float)q + ON[k][0], ON[k][1], 2.f));
        for (uint32_t k = 0; k < 2; k++) {
            const uint32_t v[3] = {0, k + 1, k + 2};
            PUSH(&m, t, ((Tri){{q * 4 + v[0], q * 4 + v[1], q * 4 + v[2]}}));
            for (int c = 0; c < 3; c++) PUSH(&m, uv, ((V2){{ON[v[c]][0] * .8f + .1f, ON[v[c]][1] * .8f + .1f}}));
        }
    }
    Mesh a = mesh_of_tris(&m, at, t);
    mesh_set(&m, &a, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = uv});
    CheckFindings f = {0};
    PUSH(&m, f, ((CheckFinding){.check = "uv_overlap", .message = "two faces share a place"}));
    PUSH(&m, f, ((CheckFinding){.check = "budget", .message = "too many"}));
    Words mats = {0};
    Maps maps = {0};
    PUSH(&m, mats, "");
    check_drawn(&m, &f, &a, &mats, &maps);
    V3 said;
    if (!AT(f, 0).has_put || !check_place(f.p[0].message, &said) || fabsf(said.c[2] - 2.f) > 1e-3f) SAY("%s\n", f.p[0].message);
    if (AT(f, 1).has_put || strcmp(f.p[1].message, "too many")) SAY("%s\n", f.p[1].message);
    mem_close(&m);
    printf("%zu places\n", sizeof OF / sizeof *OF);
}
/// Whether one finding of this check has all of these words.
static bool says(const CheckFindings *all, const char *check, uint32_t line, const char *const *words) {
    for (size_t i = 0; i < all->n; i++) {
        const CheckFinding *f = &all->p[i];
        if (strcmp(f->check, check)) continue;
        bool every = f->has_at && f->at.line == line;
        for (; *words; words++) every &= strstr(f->message, *words) || strstr(f->fix, *words);
        if (!every) printf("%s, line %u: %s. %s\n", check, f->at.line, f->message, f->fix);
        return every;
    }
    printf("no %s\n", check);
    return false;
}
static void told(const char *path) {
    Mem m;
    Bytes b = {0};
    Wrong w;
    MakeWrong wrong = {0};
    BuiltRecipe r;
    BuiltOnes ones = {0};
    mem_open(&m);
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    if (!file_load(&m, path, 1 << 20, &b, &w)) SAY("%s\n", w.why);
    PUSH(&m, b, 0);
    b.n--;
    if (!built_read(t, &m, "told.star", (const char *)b.p, b.n, &r, &wrong) || !built_make(t, &m, &r, "../tests/whole", NULL, 0, NULL, &ones, &wrong) || ones.n != 1) SAY("%u: %s\n", wrong.line, wrong.message);
    const CheckRules rules_ = check_usual();
    CheckSaid c = check_asset(&m, ones.p[0].built, ones.p[0].recipe, &rules_, 2);
    // The bar of line 5 has some too, and comes first; the tube of line 8 has nearly all.
    if (!says(&c.findings, "degenerate", 3, (const char *const[]){"in one part", "called from line 8", ".remesh(", NULL})) exit(1);
    if (!says(&c.findings, "non_manifold", 3, (const char *const[]){"the first at [0.04, 0.04, 0.03]", "called from line 9", NULL})) exit(1);
    make_close(t);
    mem_close(&m);
    printf("%zu findings, each where its fault is\n", c.findings.n);
}
/// A sparser version that lost most of a stuff is told by its number and the line of the stuff; one that kept both is not.
static void far_gone(const char *path) {
    Mem m;
    Bytes b = {0};
    Wrong w;
    MakeWrong wrong = {0};
    BuiltRecipe r;
    BuiltOnes ones = {0};
    mem_open(&m);
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    if (!file_load(&m, path, 1 << 20, &b, &w)) SAY("%s\n", w.why);
    PUSH(&m, b, 0);
    b.n--;
    if (!built_read(t, &m, "far.star", (const char *)b.p, b.n, &r, &wrong) || !built_make(t, &m, &r, "../tests/whole", NULL, 0, NULL, &ones, &wrong) || ones.n != 1) SAY("%u: %s\n", wrong.line, wrong.message);
    const CheckRules rules_ = check_usual();
    CheckSaid c = check_asset(&m, ones.p[0].built, ones.p[0].recipe, &rules_, 2);
    size_t right = 0;
    for (size_t i = 0; i < c.findings.n; i++) {
        const CheckFinding *f = &c.findings.p[i];
        if (strcmp(f->check, "lod_lost")) continue;
        if (!strstr(f->message, "LOD2, ") || !strstr(f->message, "of Bone (line 14)")) SAY("one that kept its spines is told: %s\n", f->message);
        right++;
    }
    if (right != 1) SAY("%zu tell that the last lost its spines\n", right);
    make_close(t);
    mem_close(&m);
    printf("%zu findings, one of a version that is too sparse\n", c.findings.n);
}
/// Which farther versions there are was the tool's own choice: it chooses none that it refuses.
static void far_auto(const char *path) {
    Mem m;
    Bytes b = {0};
    Wrong w;
    MakeWrong wrong = {0};
    BuiltRecipe r;
    BuiltOnes ones = {0};
    mem_open(&m);
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    if (!file_load(&m, path, 1 << 20, &b, &w)) SAY("%s\n", w.why);
    PUSH(&m, b, 0);
    b.n--;
    if (!built_read(t, &m, "auto.star", (const char *)b.p, b.n, &r, &wrong) || !built_make(t, &m, &r, "../tests/whole", NULL, 0, NULL, &ones, &wrong) || ones.n < 3) SAY("%u: %s\n", wrong.line, wrong.message);
    const CheckRules rules_ = check_usual();
    for (size_t i = 0; i < ones.n; i++) {
        const Built *is = ones.p[i].built;
        CheckSaid c = check_asset(&m, is, ones.p[i].recipe, &rules_, 2);
        for (size_t k = 0; k < c.findings.n; k++) if (c.findings.p[k].error && !strcmp(c.findings.p[k].check, "lod_lost")) SAY("%s: %s\n", ones.p[i].name, c.findings.p[k].message);
        if (!is->far.n) SAY("%s has no farther version\n", ones.p[i].name);
        printf("%s: %zu farther versions, the last of %zu triangles\n", ones.p[i].name, is->far.n, is->far.p[is->far.n - 1].tris);
    }
    make_close(t);
    mem_close(&m);
}
static void pairs(const char *path) {
    Mem m;
    Bytes b = {0};
    Wrong w;
    MakeWrong wrong = {0};
    BuiltRecipe r;
    BuiltOnes ones = {0};
    mem_open(&m);
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    if (!file_load(&m, path, 1 << 20, &b, &w)) SAY("%s\n", w.why);
    PUSH(&m, b, 0);
    b.n--;
    if (!built_read(t, &m, "pairs.star", (const char *)b.p, b.n, &r, &wrong) || !built_make(t, &m, &r, "../tests/whole", NULL, 0, NULL, &ones, &wrong)) SAY("%u: %s\n", wrong.line, wrong.message);
    CheckRules rules_ = check_usual();
    rules_.has_close = rules_.close = true;
    bool good = ones.n > 0;
    for (size_t i = 0; i < ones.n; i++) {
        const CheckSaid c = check_asset(&m, ones.p[i].built, ones.p[i].recipe, &rules_, 2);
        const char *name = ones.p[i].name + 3, *end = strchr(name, '_');
        const CheckFinding *is = NULL;
        for (size_t k = 0; end && k < c.findings.n; k++) if (strlen(c.findings.p[k].check) == (size_t)(end - name) && !strncmp(c.findings.p[k].check, name, (size_t)(end - name))) is = &c.findings.p[k];
        bool right = end && (is != NULL) == !strncmp(end, "_Yes", 4);
        // A corner of the profile of what is round enough wants another cure than a round of nine sides.
        if (is && !strncmp(name, "coarse", 6)) right &= (strstr(is->message, "runs round the body") != NULL) == !strcmp(end, "_Yes_Rim");
        printf("%s: %s%s\n", ones.p[i].name, is ? is->message : "nothing", right ? "" : "  WRONG");
        good &= right;
    }
    make_close(t);
    mem_close(&m);
    if (!good) exit(1);
}
/// A table: a plate on four legs, one of them `off` by so much, turned, or another size; `less`: which is not there; all of it leaning so far.
typedef struct { V3 off; float turn, size; int less; float lean; bool round_, low; } Table;      // low: boards for legs
static void table(Harm *h, Table is) {
    const uint32_t mat = harm_mat(h, "Oak");
    const float s = sinf(is.lean), c = cosf(is.lean);
    #define LEANT(x, y, z) v3(x, c * (y) - s * (z), s * (y) + c * (z))
    harm_part(h, "table", mat);
    harm_box(h, LEANT(0.f, 0.f, .72f), v3(.5f, .4f, .02f), 0.f, is.lean, is.round_);
    for (int i = 0; i < 4; i++) {
        if (i == is.less) continue;
        const V3 off = i ? v3(0.f, 0.f, 0.f) : is.off;
        const float k = i ? 1.f : is.size;
        harm_box(h, LEANT((i & 1 ? .42f : -.42f) + off.c[0], (i & 2 ? .3f : -.3f) + off.c[1], (is.low ? .6f : .35f) + off.c[2]), is.low ? v3(.12f, .02f, .1f) : v3(.03f * k, .02f * k, .35f * k), i ? 0.f : is.turn, is.lean, is.round_);
    }
}
static unsigned wrong_;
/// What has to be told of it (NULL: nothing at all), with these words in it.
static void has(Harm *h, const char *name, const char *check, const char *words) {
    size_t all = 0;
    const ProbeFind *l = harm_told(h, check, &all);
    const bool right = check ? l && strstr(l->message, words) && all == 1 && *l->fix : !all;
    printf("%s: %s%s\n", name, l ? l->message : "nothing", right ? "" : "  WRONG");
    if (!right && all > 1) for (const ProbeFind *q = harm_told(h, NULL, &all), *e = q + all; q < e; q++) printf("    %s: %s\n", q->check, q->message);
    wrong_ += !right;
}
static void spoilt(unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    #define NEW_ Harm h = harm_new(m, threads)
    const Table sound = {{{0.f, 0.f, 0.f}}, 0.f, 1.f, -1, 0.f, false, false};
    { NEW_; table(&h, sound); has(&h, "a table", NULL, ""); }
    { NEW_; Table t = sound; t.turn = .4f; t.low = true; table(&h, t); has(&h, "one leg turned", "odd_one", "is turned another way; the other: "); }
    // Turned and gone along with it is lifted, as a paw is.
    { NEW_; Table t = sound; t.turn = .4f; t.low = true; t.off = v3(0.f, -.03f, .03f); table(&h, t); has(&h, "one leg lifted", NULL, ""); }
    { NEW_; Table t = sound; t.off = v3(0.f, .06f, 0.f); table(&h, t); has(&h, "one leg 6 cm off", "odd_one", "sits 60 mm back (+Y)"); }
    { NEW_; Table t = sound; t.size = 1.25f; t.off = v3(0.f, 0.f, .0875f); table(&h, t); has(&h, "one leg larger", "odd_one", "1.25 times as large"); }
    { NEW_; Table t = sound; t.less = 3; table(&h, t); has(&h, "one leg gone", "odd_one", "none at the fourth, (0.42, 0.3, 0.35)"); }
    { NEW_; Table t = sound; t.lean = .0524f; table(&h, t); has(&h, "it leans", "tilted", "leans 3.0 degrees"); }
    // A pot, and the tip of a leaf that hangs beside it lower than it stands.
    { NEW_; harm_part(&h, "pot", harm_mat(&h, "Clay")); harm_box(&h, v3(0.f, 0.f, .2f), v3(.1f, .1f, .1f), 0.f, 0.f, false); harm_box(&h, v3(0.f, .13f, .18f), v3(.01f, .003f, .09f), 0.f, .3f, false); has(&h, "a leaf that hangs below its pot", NULL, ""); }
    { NEW_; harm_part(&h, "flame", harm_mat(&h, "Flame")); harm_box(&h, v3(0.f, 0.f, .2f), v3(.1f, .08f, .2f), 0.f, 0.f, false); harm_box(&h, v3(0.f, 0.f, .2f), v3(.08f, .064f, .16f), .3f, 0.f, false); has(&h, "a flame in a flame", NULL, ""); }
    // An eye in the skin of its head, and under it; and what else is under it is nobody's fault.
    for (int k = 0; k < 4; k++) {
        NEW_;
        harm_part(&h, "head", harm_mat(&h, "Skin"));
        harm_box(&h, v3(0.f, 0.f, .1f), v3(.1f, .1f, .1f), 0.f, 0.f, false);
        harm_part(&h, "in it", harm_mat(&h, k == 2 ? "Bolt" : k == 3 ? "Eye_Socket" : "Eye"));
        harm_box(&h, v3(0.f, k ? -.07f : -.095f, .13f), v3(.012f, .012f, .012f), 0.f, 0.f, false);
        has(&h, k == 1 ? "an eye under the skin" : k ? "a bolt or a socket under it" : "an eye in the skin", k == 1 ? "buried" : NULL, "all of it lies inside the head");
    }
    { NEW_; Table t = sound; t.round_ = true; table(&h, t); has(&h, "all its edges shaded round", "smeared", "shaded as if they were round"); }
    // Five posts in a ring and one of them gone; and of a stone nothing, though it rests on three points and leans by that.
    for (int less = 0; less < 2; less++) {
        NEW_;
        harm_part(&h, "ring", harm_mat(&h, "Stone"));
        harm_box(&h, v3(0.f, 0.f, .05f), v3(.6f, .6f, .05f), 0.f, 0.f, false);
        for (int i = less; i < 5; i++) { const float a = 1.2566371f * (float)i + .3f; harm_box(&h, v3(.45f * cosf(a), .45f * sinf(a), .5f), v3(.04f, .04f, .4f), a, 0.f, false); }
        has(&h, less ? "four of five in a ring" : "five in a ring", less ? "odd_one" : NULL, "4 alike stand in a ring");
    }
    { NEW_; uint32_t seed = 5; harm_part(&h, "stone", harm_mat(&h, "Stone"));
      uint32_t v[9][13];
      for (int i = 0; i <= 8; i++) for (int k = 0; k <= 12; k++) { const float a = .3926991f * (float)i, b = .5235988f * (float)(k % 12); if (k == 12) { SPOT(SPOT(v, i), k) = SPOT(SPOT(v, i), 0); continue; }
          const float r = i % 8 ? .3f + .06f * (float)(next(&seed) % 1000) / 1000.f : .3f; const V3 p = v3(r * sinf(a) * cosf(b), r * sinf(a) * sinf(b), .3f - r * cosf(a)); SPOT(SPOT(v, i), k) = harm_point(&h, p, unit(sub(p, v3(0.f, 0.f, .3f))), .05f + .07f * (float)k, .1f * (float)i); }
      for (int i = 0; i < 8; i++) for (int k = 0; k < 12; k++) { const uint32_t a = v[i][k], b = v[i][k + 1], c_ = v[i + 1][k], d = v[i + 1][k + 1]; if (i) harm_face(&h, a, d, b); if (i < 7) harm_face(&h, a, c_, d); }
      has(&h, "a stone", NULL, ""); }
    { NEW_; table(&h, sound); for (size_t i = 0; i < h.f.at.n; i++) h.f.at.p[i] = add(h.f.at.p[i], v3(3.f, 0.f, 0.f)); has(&h, "a table far from its origin", "origin", "3"); }
    // A gate: hulls of its posts and its beam, and one round all of it.
    for (int one = 0; one < 2; one++) {
        NEW_;
        harm_part(&h, "gate", harm_mat(&h, "Stone"));
        for (int i = 0; i < 3; i++) { const V3 at = v3(i < 2 ? (i ? 1.1f : -1.1f) : 0.f, 0.f, i < 2 ? 1.1f : 2.35f), half = i < 2 ? v3(.2f, .2f, 1.1f) : v3(1.4f, .22f, .15f); harm_box(&h, at, half, 0.f, 0.f, false); if (!one) harm_hull(&h, sub(at, half), add(at, half)); }
        if (one) harm_hull(&h, v3(-1.4f, -.22f, 0.f), v3(1.4f, .22f, 2.5f));
        has(&h, one ? "a gate in one hull" : "a gate in three hulls", one ? "collision" : NULL, "100 % of that opening is solid");
    }
    // Seen from far off: a table with all its legs, and one with a leg less.
    for (int less = 0; less < 2; less++) {
        NEW_;
        table(&h, sound);
        Harm far = harm_new(m, threads);
        Table t = sound;
        t.less = less ? 1 : -1;
        table(&far, t);
        Mesh q = {0};
        for (size_t i = 0; i < far.f.at.n; i++) PUSH(m, q.at, far.f.at.p[i]);
        for (size_t i = 0; i < far.f.tris.n; i++) for (int k = 0; k < 3; k++) PUSH(m, q.corners, far.f.tris.p[i].v[k]);
        PUSH(m, h.f.fars, ((ProbeFar){"table_LOD1", 0, q}));
        has(&h, less ? "a far one with a leg less" : "a far one with all", less ? "lod_lost" : NULL, "has lost 1 piece that stands out: (0.42, -0.3, 0.35)");
    }
    // A sticker in the plane of what it is on, and one that stands off it.
    for (int in = 0; in < 2; in++) {
        NEW_;
        table(&h, sound);
        harm_part(&h, "sticker", harm_mat(&h, "Paper"));
        const float z = in ? .74f : .743f;
        const V3 c[4] = {v3(-.2f, -.1f, z), v3(.2f, -.1f, z), v3(.2f, .1f, z), v3(-.2f, .1f, z)};
        harm_sheet(&h, c, NULL, (V2){{0.f, 0.f}}, 1.f);
        has(&h, in ? "a sticker in the plane" : "a sticker over it", in ? "flicker" : NULL, "");
    }
    // Two halves of one lid: that meet, with 3 mm between, and with a batten under those.
    for (int open = 0; open < 3; open++) {
        NEW_;
        harm_part(&h, "lid", harm_mat(&h, "Oak"));
        enum { LONG = 12 };
        for (int s = 0; s < 2; s++) for (int i = 0; i < LONG; i++) for (int k = 0; k < 4; k++) {
            const float a = (float)i / (float)LONG - .5f, b = (float)(i + 1) / (float)LONG - .5f, gap = open && !s && k == 3 ? .003f : 0.f, y0 = (s ? 0.f : -.4f) + .1f * (float)k, y1 = y0 + .1f - gap;
            const V3 c[4] = {v3(a, y0, .2f + .1f * y0 * y0), v3(b, y0, .2f + .1f * y0 * y0), v3(b, y1, .2f + .1f * y1 * y1), v3(a, y1, .2f + .1f * y1 * y1)};
            harm_sheet(&h, c, NULL, (V2){{0.f, 0.f}}, 1.f);
        }
        if (open == 2) {
            const V3 c[4] = {v3(-.5f, -.05f, .195f), v3(.5f, -.05f, .195f), v3(.5f, .05f, .195f), v3(-.5f, .05f, .195f)};
            harm_sheet(&h, c, NULL, (V2){{0.f, 0.f}}, 1.f);
        }
        has(&h, open == 2 ? "a lid with a batten under its crack" : open ? "a lid with a crack" : "a lid", open == 1 ? "crack" : NULL, "3 mm wide");
    }
    // Words, laid as they are written and in a mirror; written in a mirror and laid so, which is well again; with a serif and turned a quarter.
    for (int k = 0; k < 8; k++) {
        NEW_;
        const bool back = k & 1, over = k & 2, serif = k & 4;
        const uint32_t mat = harm_mat(&h, "Label");
        harm_picture(&h, mat, PROBE_COLOR, harm_words(m, "FRAGILE 27", serif, back), 512);
        harm_part(&h, "label", mat);
        const V3 c[4] = {v3(-.4f, 0.f, 0.f), v3(.4f, 0.f, 0.f), v3(.4f, 0.f, .15f), v3(-.4f, 0.f, .15f)};
        harm_sheet(&h, c, NULL, (V2){{0.f, 0.f}}, 1.f);
        if (over) for (size_t i = 0; i < h.f.uv.n; i++) h.f.uv.p[i].c[0] = 1.f - h.f.uv.p[i].c[0];
        has(&h, jot_fmt(m, "words%s%s%s", serif ? " with a serif" : "", back ? ", written back to front" : "", over ? ", laid back to front" : ""), back != over ? "letters" : NULL, "2");
    }
    // What a material says and nobody means.
    { NEW_; table(&h, sound); h.f.mats.p[0].metal_said = false; h.f.mats.p[0].metal = 1.f; has(&h, "metal that nobody said", "metal_unsaid", "neither how metal"); }
    for (int k = 0; k < 7; k++) {
        NEW_;
        table(&h, sound);
        ProbeMat *x = &h.f.mats.p[0];
        // Half of the picture cut out; all of it solid.
        Bytes px = harm_plain(m, 64, 64, (Rgba){{120, 90, 60, 255}});
        if (k == 1 || k == 2) for (size_t i = 0; i < px.n / 4; i++) if (i / 4 % 2) px.p[i * 4 + 3] = 0;
        if (k < 5) harm_picture(&h, 0, PROBE_COLOR, px, 64);
        if (k == 2) x->cut = true;
        if (k == 3) x->blend = true;
        if (k == 4) for (int c = 0; c < 3; c++) x->glow[c] = 1.f;
        if (k > 4) harm_picture(&h, 0, PROBE_NORMAL, harm_plain(m, 64, 64, k == 5 ? (Rgba){{128, 128, 255, 255}} : (Rgba){{188, 188, 255, 255}}), 64);
        static const char *const WHAT[7] = {"a picture", "leaves that are solid", "leaves cut by their alpha", "a solid thing that is blended", "all of it aglow", "a flat normal picture", "one saved as a colour"};
        static const char *const TOLD[7] = {NULL, "cut_lost", NULL, "blend", "glow_all", NULL, "normal_broken"};
        static const char *const SAID[7] = {"", "is cut out (alpha 0)", "", "nothing of it can be seen through", "all of it glows", "", "saved as a colour"};
        has(&h, SPOT(WHAT, k), SPOT(TOLD, k), SPOT(SAID, k));
    }
    // A sheet of two pieces of picture side by side: painted alike, one darker; and on a sheet of one piece the same dark half, which is drawn there.
    for (int k = 0; k < 3; k++) {
        NEW_;
        const uint32_t mat = harm_mat(&h, "Paint");
        Bytes px = harm_plain(m, 128, 128, (Rgba){{150, 140, 120, 255}});
        for (size_t i = 0; k && i < px.n; i++) if (i / 4 % 128 >= 64 && i % 4 < 3) px.p[i] = (uint8_t)(px.p[i] * 3 / 5);
        harm_picture(&h, mat, PROBE_COLOR, px, 128);
        harm_part(&h, "panel", mat);
        for (int s = 0; s < 2; s++) {
            const V3 c[4] = {v3(-.4f + .4f * (float)s, 0.f, 0.f), v3(.4f * (float)s, 0.f, 0.f), v3(.4f * (float)s, 0.f, .4f), v3(-.4f + .4f * (float)s, 0.f, .4f)};
            harm_sheet(&h, c, NULL, (V2){{k == 2 ? .5f * (float)s : .02f + .5f * (float)s, .02f}}, k == 2 ? .5f : .44f);
        }
        has(&h, k == 2 ? "a dark half that is drawn" : k ? "a piece painted darker" : "two pieces alike", k == 1 ? "seam" : NULL, "of another colour than all it meets");
    }
    // A corner of a box drawn out, its picture with it.
    { NEW_; table(&h, sound); const V3 at = v3(.5f, .4f, .74f); for (size_t i = 0; i < h.f.at.n; i++) if (len(sub(h.f.at.p[i], at)) < 1e-4f) h.f.at.p[i] = v3(.72f, .6f, 1.f); has(&h, "a corner drawn out", "spike", "(0.72, 0.6, 1)"); }
    mem_close(m);
    if (wrong_) SAY("%u wrong\n", wrong_);
}
int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "rules")) rules(atoi(argv[2]));
    else if (argc == 3 && !strcmp(argv[1], "places")) places();
    else if (argc == 3 && !strcmp(argv[1], "spoilt")) spoilt((unsigned)atoi(argv[2]));
    else if (argc > 3 && !strcmp(argv[1], "file")) for (int i = 3; i < argc; i++) file(atoi(argv[2]), argv[i]);
    else if (argc == 3 && !strcmp(argv[1], "told")) told(argv[2]);
    else if (argc == 3 && !strcmp(argv[1], "far")) far_gone(argv[2]);
    else if (argc == 3 && !strcmp(argv[1], "auto")) far_auto(argv[2]);
    else if (argc == 3 && !strcmp(argv[1], "pairs")) pairs(argv[2]);
    else return 2;
    return 0;
}
