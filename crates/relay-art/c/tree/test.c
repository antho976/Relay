// JSON that is changed, by itself, for the tools that find memory errors (check.sh).
//   test spoilt <n>     n texts of JSON, spoilt at random: read, written, read again and the same; changed key by key
//   test numbers <n>    n numbers of all sizes, written in every way there is
// run: spoilt 60000
// run: numbers 60000
#include "tree/tree.h"
#include <stdio.h>
#include <stdlib.h>

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static size_t spoil(uint32_t *s, const char *from, char *to, size_t room) {
    size_t n = strlen(from);
    memcpy(to, from, n);
    for (uint32_t k = next(s) % 6; k; k--) {
        size_t at = next(s) % (n + 1);
        switch (next(s) % 5) {
        case 0: if (at < n) { memmove(to + at, to + at + 1, n - at - 1); n--; } break;
        case 1: if (n + 1 < room) { memmove(to + at + 1, to + at, n - at); to[at] = "{}[],:\"\\0-.eEu\t"[next(s) % 15]; n++; } break;
        case 2: n = at; break;
        case 3: if (at < n) to[at] = (char)next(s); break;
        default: if (at + 8 < n && 2 * n < room) { memmove(to + at + 8, to + at, n - at); n += 8; }
        }
    }
    return n;
}
static void spoilt(int many) {
    static const char *const FROM[] = {"{\"op\":\"build\",\"recipe\":\"a.star\",\"assets\":[\"SM_A\",\"SM_B\"],\"id\":1.50}", "[1,-2,3e5,1e999,0.1,[],{},[[[]]],null,true,false]", "{\"a\":{\"b\":{\"c\":[1,{\"d\":\"\\u00fc\\ud83d\\ude00\\n\"}]}},\"a\":2}", "\"Gr\xC3\xB6\xC3\xA9ne \\\\ \\\" \\/\""};
    uint32_t s = 7;
    size_t good = 0;
    for (int i = 0; i < many; i++) {
        char t[1024];
        size_t n = spoil(&s, FROM[next(&s) % 4], t, sizeof t);
        Mem m;
        mem_open(&m);
        JsonWrong w;
        // In a place of its own size, so that one step too far is seen.
        Bytes b = {0};
        SIZED(&m, b, n);
        copy(b.p, t, n);
        Tree *v = tree_read(&m, (Text){(const char *)b.p, n}, &w);
        if (!v) { if (!w.why[0]) SAY("refused without a reason\n"); mem_close(&m); continue; }
        good++;
        for (int pretty = 0; pretty < 2; pretty++) {
            Text o = tree_text(&m, v, pretty);
            const Tree *back = tree_read(&m, o, &w);
            if (!back || !tree_same(v, back)) SAY("not the same again: %.*s\n", TREE_T(o));
        }
        if (v->kind == JSON_OBJECT) {
            tree_set(&m, v, "id", tree_copy(&m, v));
            tree_set(&m, v, "new", tree_say(&m, "%d", i));
            if (!tree_there(v, "new") || !tree_is(tree_get(v, "new"), tree_fmt(&m, "%d", i))) SAY("a key that was set is not there\n");
            tree_drop(v, "op");
            if (!tree_none(tree_get(v, "op"))) SAY("a key that was dropped is there\n");
        } else if (v->kind == JSON_LIST) { tree_push(&m, v, tree_null(&m)); if (!tree_none(tree_at(v, v->n - 1)) || !tree_none(tree_at(v, v->n))) SAY("what was put last is not last\n"); }
        Text x;
        if (tree_word(v, &x)) { tree_quoted(&m, x); tree_trim(x); tree_find(x, "\n"); for (size_t at = 0, l; at < x.n; at += l) tree_letter(x, at, &l); }
        mem_close(&m);
    }
    printf("%d texts, %zu of them JSON\n", many, good);
}
static void numbers(int many) {
    uint32_t s = 3;
    size_t bytes = 0;
    for (int i = 0; i < many; i++) {
        uint64_t b = (uint64_t)next(&s) << 40 ^ (uint64_t)next(&s) << 20 ^ next(&s);
        double x;
        float f;
        uint32_t half = (uint32_t)(b >> 17);
        memcpy(&x, &b, 8);
        memcpy(&f, &half, 4);
        if (i % 3 == 0) x = (double)next(&s) / 1000.;
        Mem m;
        mem_open(&m);
        const char *all[] = {tree_r64(&m, x), tree_d64(&m, x), tree_f32(&m, f), tree_d32(&m, f), tree_fix(&m, x, i % 9), tree_d32s(&m, &f, 1)};
        for (size_t k = 0; k < sizeof all / sizeof *all; k++) bytes += strlen(all[k]);
        if (isfinite(x) && (strtod(all[0], NULL) != x || strtod(all[1], NULL) != x)) SAY("%s is another number\n", all[0]);
        if (isfinite(f) && strtof(all[2], NULL) != f) SAY("%s is another number\n", all[2]);
        double back;
        if (isfinite(x) && (!tree_f64(tree_real(&m, x), &back) || back != x)) SAY("%s is not what a tree has of it\n", all[0]);
        if (!isfinite(x) && !tree_none(tree_real(&m, x))) SAY("a number that is none\n");
        mem_close(&m);
    }
    printf("%d numbers, %zu letters\n", many, bytes);
}
int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "spoilt")) spoilt(atoi(argv[2]));
    else if (argc == 3 && !strcmp(argv[1], "numbers")) numbers(atoi(argv[2]));
    else return 2;
    return 0;
}
