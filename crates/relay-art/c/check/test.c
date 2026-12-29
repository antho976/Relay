// A project's rules and a .glb from elsewhere, by themselves and spoilt, for the tools that find memory errors (check.sh).
//   test rules <n>             n spoilt art.toml: read, or refused in words
//   test file <n> <glb ..>     each file, whole and n times spoilt: checked, or its findings say it is none
//   test told <recipe>         what is said of the faults of told.star: of the part that has most of them, with a place, and the line that called for it
// run: rules 25000
// run: told ../tests/whole/told.star
// run: file 250 ../tests/whole/crate.glb ../../relay-solid/tests/lid.glb
#include "check/check.h"
#include "check/toml.h"
#include <stdio.h>
#include <stdlib.h>

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static const char RULES[] =
    "# a project\n[defaults]\nbudget = 20_000\ncollision = \"required\"\nmax_materials = 0x10\ntexel = 2.5e1\nclosed = true\n[[class]]\nname = \"prop\"\nmatch = [\"SM_*\", 'SM_\\x',\n  \"\"\"SM\n_\"\"\"]\npivot = \"base\"\n"
    "size_max = [1, 1.5, +3]\n[[class]]\nname = \"far\"\nmatch = []\nclose = false\n[room]\nmin = [0, 0, 0]\nmax = [3, 3, 3]\n[layout]\ngap = 0.1\nembed = [\"SM_W\\u00e4nde\"]\n";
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
int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "rules")) rules(atoi(argv[2]));
    else if (argc > 3 && !strcmp(argv[1], "file")) for (int i = 3; i < argc; i++) file(atoi(argv[2]), argv[i]);
    else if (argc == 3 && !strcmp(argv[1], "told")) told(argv[2]);
    else return 2;
    return 0;
}
