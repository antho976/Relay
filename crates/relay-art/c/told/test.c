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
        Text one = tree_trim((Text){names.p + from, i - from});
        from = i + 1;
        size_t or = tree_find(one, " or ");
        for (int k = 0; k < (or == SIZE_MAX ? 1 : 2); k++) {
            Text x = or == SIZE_MAX ? one : k ? (Text){one.p + or + 4, one.n - or - 4} : (Text){one.p, or};
            if (tree_starts(x, "or ")) x = (Text){x.p + 3, x.n - 3};
            if (!told_topic(x, &t) || t.n < 200) { printf("there is no topic %.*s\n", TREE_T(x)); return 1; }
            n++;
            letters += t.n;
        }
    }
    const Tree *tools = tree_read(&m, told_tools(), &w);
    if (n < 30 || told_topic(tree_t("nothing"), &t) || told_topic((Text){"spec\0", 5}, &t) || !tools || tools->kind != JSON_LIST || tools->n < 15 || !told_usage().n) { printf("%zu topics\n", n); return 1; }
    for (size_t i = 0; i < tools->n; i++) if (!tree_word(tree_get(tree_at(tools, i), "name"), &t) || !tree_starts(t, "art_")) return 1;
    printf("%zu topics of %zu letters, %zu tools\n", n, letters, tools->n);
    mem_close(&m);
    return 0;
}
