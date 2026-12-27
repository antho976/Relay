// What an export for Godot has beside its models, by itself, for the tools that find memory errors (check.sh).
//   test kit <recipe> <n>     n exports of what a recipe makes into a folder whose files are spoilt at random between them
// run: kit ../tests/whole/small.star 60
#include "built/built.h"
#include "godot/godot.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static const char *in(Mem *m, const char *dir, const char *name) { return tree_fmt(m, "%s/%s", dir, name); }
static void put(const char *path, const void *p, size_t n) { Wrong w; if (!file_save(path, p, n, &w)) SAY("%s\n", w.why); }
/// Every file of the folder this made: a byte of it another, its end cut off, or it is gone. All of them at the end.
static void spoil(const char *dir, uint32_t *s, bool all) {
    DIR *d = opendir(dir);
    if (!d) SAY("no folder\n");
    Mem m;
    mem_open(&m);
    for (struct dirent *e; (e = readdir(d));) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        const char *p = in(&m, dir, e->d_name);
        Bytes b = {0};
        Wrong w;
        if (all) { unlink(p); continue; }
        if (next(s) % 3) continue;
        if (!file_load(&m, p, 1 << 26, &b, &w)) SAY("%s\n", w.why);
        if (b.n && next(s) % 3) b.p[next(s) % b.n] = (uint8_t)next(s); else b.n = b.n ? next(s) % b.n : 0;
        put(p, b.p, b.n);
    }
    closedir(d);
    mem_close(&m);
}
int main(int argc, char **argv) {
    if (argc != 4 || strcmp(argv[1], "kit")) return 2;
    char dir[] = "/tmp/art-godot-XXXXXX";
    if (!mkdtemp(dir)) return 1;
    Mem m;
    Bytes b = {0};
    Wrong w;
    MakeWrong wrong = {0};
    BuiltRecipe r;
    BuiltOnes ones = {0};
    uint32_t s = 17;
    size_t files = 0, kept = 0;
    mem_open(&m);
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    if (!file_load(&m, argv[2], 1 << 20, &b, &w)) SAY("%s\n", w.why);
    PUSH(&m, b, 0);
    b.n--;
    if (!built_read(t, &m, "small.star", (const char *)b.p, b.n, &r, &wrong) || !built_make(t, &m, &r, "../tests/whole", NULL, 0, &(BuiltHow){.worker = NULL}, &ones, &wrong)) SAY("%u: %s\n", wrong.line, wrong.message);
    const int many = atoi(argv[3]);
    for (int i = 0; i < many; i++) {
        Mem own;
        mem_open(&own);
        GodotKit *k = godot_kit(&own, dir, i % 7 ? "small.star" : "another.star");
        GodotFiles out = {0}, write = {0};
        Words gone = {0};
        for (size_t o = i % 5 == 4; o < ones.n; o++) {
            const Built *x = AT(ones, o).built;
            const GodotModel g = {.name = x->name, .glb = &x->glb, .maps = x->painted ? &x->maps : NULL, .whole = x->name};
            godot_model(k, &g, &out);
            if (x->painted && i % 3 == 0) godot_tile(k, "Stone", &x->maps, 1.5);
        }
        godot_picture(k, "T_Stone_BC.png");
        Tree *beside = godot_done(k, i % 2, &write, &gone), *all = tree_object(&own);
        tree_set(&own, all, "beside", beside);
        for (size_t f = 0; f < out.n; f++) put(in(&own, dir, AT(out, f).name), AT(out, f).b.p, AT(out, f).b.n);
        for (size_t f = 0; f < write.n; f++) put(in(&own, dir, AT(write, f).name), AT(write, f).b.p, AT(write, f).b.n);
        for (size_t f = 0; f < gone.n; f++) { if (strchr(AT(gone, f), '/')) SAY("%s is not in the folder\n", AT(gone, f)); unlink(in(&own, dir, AT(gone, f))); }
        files += out.n + write.n;
        kept += godot_kept(k).n;
        Text j = tree_text(&own, all, true);
        put(in(&own, dir, "manifest.json"), j.p, j.n);
        mem_close(&own);
        spoil(dir, &s, false);
    }
    spoil(dir, &s, true);
    if (rmdir(dir) || !files) SAY("the folder is not empty\n");
    make_close(t);
    mem_close(&m);
    printf("%d exports, %zu files, %zu times one was left as it was found\n", many, files, kept);
    return 0;
}
