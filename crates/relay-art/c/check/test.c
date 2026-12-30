// A project's rules and a .glb from elsewhere, by themselves and spoilt, for the tools that find memory errors (check.sh).
//   test rules <n>             n spoilt art.toml: read, or refused in words
//   test file <n> <glb ..>     each file, whole and n times spoilt: checked, or its findings say it is none
//   test places 1              where a finding says it is: read out of its words, and put into them
//   test pairs <recipe>        of its things in pairs, the first has a fault and the second, much like it, has not: the check is the name's first word
//   test auto <recipe>         farther versions that were chosen by lods="auto": there are some, and an export refuses none of them
//   test told <recipe>         what is said of the faults of told.star: of the part that has most of them, with a place, and the line that called for it
// run: places 1
// run: rules 25000
// run: told ../tests/whole/told.star
// run: pairs ../tests/whole/pairs.star
// run: far ../tests/whole/far.star
// run: auto ../tests/whole/auto.star
// run: auto ../tests/mixed/look_far_states.star
// run: file 250 ../tests/whole/crate.glb ../../relay-solid/tests/lid.glb
#include "check/check.h"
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
int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "rules")) rules(atoi(argv[2]));
    else if (argc == 3 && !strcmp(argv[1], "places")) places();
    else if (argc > 3 && !strcmp(argv[1], "file")) for (int i = 3; i < argc; i++) file(atoi(argv[2]), argv[i]);
    else if (argc == 3 && !strcmp(argv[1], "told")) told(argv[2]);
    else if (argc == 3 && !strcmp(argv[1], "far")) far_gone(argv[2]);
    else if (argc == 3 && !strcmp(argv[1], "auto")) far_auto(argv[2]);
    else if (argc == 3 && !strcmp(argv[1], "pairs")) pairs(argv[2]);
    else return 2;
    return 0;
}
