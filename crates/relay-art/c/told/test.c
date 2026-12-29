// The texts an agent reads (check.sh).
//   test all     every topic by its name is there and has words, its name among them; the tools are JSON
// run: all
#include "told/told.h"
#include "tree/tree.h"
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc != 2 || strcmp(argv[1], "all")) return 2;
    Mem m;
    JsonWrong w;
    Text t, names = told_topics();
    size_t n = 0, letters = 0;
    mem_open(&m);
    for (size_t from = 0, i = 0; i <= names.n; i++) {
        if (i < names.n && names.p[i] != ',') continue;
        Text one = jot_trim((Text){names.p + from, i - from});
        from = i + 1;
        size_t or = jot_find(one, " or ");
        for (int k = 0; k < (or == SIZE_MAX ? 1 : 2); k++) {
            Text x = or == SIZE_MAX ? one : k ? (Text){one.p + or + 4, one.n - or - 4} : (Text){one.p, or};
            if (jot_starts(x, "or ")) x = (Text){x.p + 3, x.n - 3};
            if (!told_topic(x, &t) || t.n < 200) { printf("there is no topic %.*s\n", TREE_T(x)); return 1; }
            n++;
            letters += t.n;
        }
    }
    const Tree *tools = jot_read(&m, told_tools(), &w);
    if (n < 30 || told_topic(jot_t("nothing"), &t) || told_topic((Text){"spec\0", 5}, &t) || !tools || tools->kind != JSON_LIST || tools->n < 15 || !told_usage().n) { printf("%zu topics\n", n); return 1; }
    for (size_t i = 0; i < tools->n; i++) if (!jot_word(jot_get(jot_at(tools, i), "name"), &t) || !jot_starts(t, "art_")) return 1;
    // A word that is none gives the lines that have it, by their topic; twelve, and how many more there are.
    static const struct { const char *of, *has; } LINES[] = {{"strap", "sewing: f.strap("}, {"straps", "f.shoes("}, {"gear teeth", "modelling: "}, {"TEX.STAMP", "textures: tex.stamp("}, {"  ring  ", "\nMore lines: "}, {"(", ": "}};
    for (size_t i = 0; i < sizeof LINES / sizeof *LINES; i++) {
        t = told_lines(&m, jot_t(LINES[i].of));
        size_t lines = 0;
        for (size_t k = 0; k < t.n; k++) lines += t.p[k] == '\n';
        if (jot_find(t, LINES[i].has) == SIZE_MAX || lines > 13 || t.n > 4000) { printf("the lines with %s:\n%.*s\n", LINES[i].of, TREE_T(t)); return 1; }
    }
    static const char *const NONE[] = {"", "   ", "zzz", "s", "strap zzz", "\xc3", "a b c d e f g h i zzz"};
    for (size_t i = 0; i < sizeof NONE / sizeof *NONE; i++) if ((t = told_lines(&m, jot_t(NONE[i]))).n && i != 3 && i != 5 && i != 6) { printf("there are lines with `%s`\n%.*s\n", NONE[i], TREE_T(t)); return 1; }
    if (!jot_starts(names, "start,")) { puts("who has never written one is not told where to start"); return 1; }
    printf("%zu topics of %zu letters, %zu tools\n", n, letters, tools->n);
    mem_close(&m);
    return 0;
}
