// The texts an agent reads (check.sh).
//   test all     every topic (and its second page) by its name is there and has words, its name among them; the tools are JSON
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
    static const struct { const char *of, *has; } LINES[] = {{"strap", "sewing: f.strap("}, {"straps", "f.shoes("}, {"gear teeth", "modelling: "}, {"TEX.STAMP", "textures: tex.stamp("}, {"  ring  ", "More lines: "}, {"(", ": "}};
    for (size_t i = 0; i < sizeof LINES / sizeof *LINES; i++) {
        t = told_lines(&m, jot_t(LINES[i].of));
        size_t lines = 0;
        for (size_t k = 0; k < t.n; k++) lines += t.p[k] == '\n';
        if (jot_find(t, LINES[i].has) == SIZE_MAX || lines > 13 || t.n > 4000) { printf("the lines with %s:\n%.*s\n", LINES[i].of, TREE_T(t)); return 1; }
    }
    static const char *const NONE[] = {"", "   ", "zzz", "s", "zzz qqq", "\xc3", "a b c d e f g h i zzz"};
    for (size_t i = 0; i < sizeof NONE / sizeof *NONE; i++) if ((t = told_lines(&m, jot_t(NONE[i]))).n && i != 3 && i != 5 && i != 6) { printf("there are lines with `%s`\n%.*s\n", NONE[i], TREE_T(t)); return 1; }
    // An odd subject, said as one says it, leads on in one step: to a way of its own, and to the page for it.
    static const struct { const char *of, *has; } ASKED[] = {
        {"a glass bottle with liquid", "art_spec(\"materials\")"}, {"a torn sail", "art_spec(\"cloth\")"}, {"how do I use my own mesh", "art_spec(\"python\")"}, {"a goblin with eyelids", "art_spec(\"python\")"}, {"a wet cat", "art_spec(\"beasts\")"}, {"a rusty barrel", "art_spec(\"coats\")"}, {"barrel", "art_spec(\"coats\")"}, {"rust", "tex.coat("}, {"rust more", "tex.margin("}, {"peeling paint", "tex.coat("}, {"streaks", "tex.runs("}, {"paint", "tex.coat("}, {"shared uv layout", "tex.tile"},
        {"a face", "art_spec(\"forms clay photo\")"}, {"a broken clock", "art_spec(\"forge more\")"}, {"wicker basket", "art_spec(\"modelling\")"}, {"burnt teddy bear", "art_spec(\"clay\")"},
        {"an old man's hands", "art_spec(\"forms\")"}, {"umbrella", "art_spec(\"cloth modelling\")"}, {"melting snowman", "art_spec(\"sculpt\")"}, {"a paper lantern", "forge"},
        {"fish skeleton", "art_spec(\"forms\")"}, {"microscope", "solids and modelling"}, {"tattooed arm", "art_spec(\"figures more\")"}, {"a pile of coins", "art_spec(\"physics\")"},
        {"Velvet curtains", "art_spec(\"cloth\")"}, {"chainsaw", "solids"}, {"barbed wire", "art_spec(\"modelling\")"}, {"a ghost ship", "art_spec(\"solids modelling\")"}, {"kettle?", "solids"},
        {"a mossy gravestone", "art_spec(\"sculpt modelling\")"}, {"a purple flying saucer", "art_spec(\"solids modelling\")"}, {"tex.stamp", "\n  "}, {"f.beast", "\n  bulk muscle"}, {"clay more", "one page"},
    };
    for (size_t i = 0; i < sizeof ASKED / sizeof *ASKED; i++) if (jot_find(t = told_answer(&m, jot_t(ASKED[i].of)), ASKED[i].has) == SIZE_MAX || t.n > 3000) { printf("%s:\n%.*s\n", ASKED[i].of, TREE_T(t)); return 1; }
    // Who writes their own code is led first: the page without a name, and the first line of these.
    static const char *const OWN[] = {"", "my own mesh", "own mesh", "eyelids", "eyes", "bones", "weights", "fur", "clip", "bake", "python", "mesh"};
    for (size_t i = 0; i < sizeof OWN / sizeof *OWN; i++) {
        if (!told_topic(jot_t(OWN[i]), &t)) { printf("no page %s\n", OWN[i]); return 1; }
        const size_t end = jot_find(t, "\n"), your = jot_find(t, "our own");
        if (your == SIZE_MAX || your > end) { printf("%s does not begin with what is for a mesh of one's own\n", OWN[i]); return 1; }
    }
    // Whose mesh it is already is led to the calls for it, not to a recipe's page; what is ready-made has one page for several, by any of their names.
    static const char *const SAME[][2] = {{"my own mesh", "python"}, {"eyelids", "python"}, {"guns", "weapons"}, {"robots", "vehicles"}, {"crowds", "rooms"}, {"snake", "birds"}};
    for (size_t i = 0; i < sizeof SAME / sizeof *SAME; i++) {
        Text other;
        if (!told_topic(jot_t(SAME[i][0]), &t) || !told_topic(jot_t(SAME[i][1]), &other) || t.p != other.p) { printf("%s does not lead to %s\n", SAME[i][0], SAME[i][1]); return 1; }
    }
    // Several topics at once, each one time; a second page alone; every page named by `More:` is there, and the first ends with that line.
    Text clay, photo, both = told_answer(&m, jot_t(" clay, photo statue"));
    if (!told_topic(jot_t("clay"), &clay) || !told_topic(jot_t("Photo"), &photo) || both.n > clay.n + photo.n + 40 || both.n < clay.n + photo.n) { puts("two topics are not two topics"); return 1; }
    const Text mixed = told_answer(&m, jot_t("clay photo zzz real"));
    if (mixed.n < clay.n + photo.n + 100 || jot_find(mixed, "No topic: zzz") == SIZE_MAX || jot_find(mixed, "== real") == SIZE_MAX) { puts("a word that is no topic costs the pages beside it"); return 1; }
    size_t deep = 0;
    for (size_t from = 0, i = 0; i <= names.n; i++) {
        if (i < names.n && names.p[i] != ',') continue;
        Text one = jot_trim((Text){names.p + from, i - from}), first, more;
        from = i + 1;
        const size_t or = jot_find(one, " or ");
        if (or != SIZE_MAX) one.n = or;
        told_topic(one, &first);
        const bool is = told_topic(jot_t(jot_fmt(&m, "%.*s more", TREE_T(one))), &more), says = jot_find(first, jot_fmt(&m, "\nMore: art_spec(\"%.*s more\")", TREE_T(one))) != SIZE_MAX;
        if (is != says || (is && (more.p != first.p + first.n || !jot_find(told_answer(&m, jot_t(jot_fmt(&m, "%.*s more", TREE_T(one)))), "== ")))) { printf("the second page of %.*s\n", TREE_T(one)); return 1; }
        deep += is;
    }
    if (deep < 15 || !jot_starts(jot_t(told_none(&m)), "Not told")) { printf("%zu second pages\n", deep); return 1; }
    if (!jot_starts(names, "start,")) { puts("who has never written one is not told where to start"); return 1; }
    // Stuffs by their names alone are told in numbers; one among other words is not taken for that.
    const Text stuffs = told_answer(&m, jot_t("iron copper brass glass soot flame")), one = told_answer(&m, jot_t("iron gate"));
    if (!jot_starts(stuffs, "iron: metal 1") || jot_starts(one, "iron: metal 1")) { puts("what stuffs are is not told, or where nobody asked"); return 1; }
    printf("%zu topics of %zu letters, %zu tools\n", n, letters, tools->n);
    mem_close(&m);
    return 0;
}
