// What an export for Godot has beside its models, by itself, for the tools that find memory errors (check.sh).
//   test kit <recipe> <n>     n exports of what a recipe makes into a folder whose files are spoilt at random between them
//   test swims <recipe> 1     a shoal in it wears the shader that moves it, with its numbers, keeps the marks of its points, and nothing else brings that shader
//   test told <recipe> 1      what is told of a model that moves, and of one whose pictures have to be called otherwise
// run: kit ../tests/whole/small.star 60
// run: told ../tests/whole/small.star 1
// run: swims ../tests/whole/sea.star 1
#include "built/built.h"
#include "godot/godot.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static const char *in(Mem *m, const char *dir, const char *name) { return jot_fmt(m, "%s/%s", dir, name); }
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
static bool says(const Bytes *b, const char *what) { return memmem(b->p, b->n, what, strlen(what)) != NULL; }
static const Bytes *file(const GodotFiles *l, const char *name) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].name, name)) return &l->p[i].b; SAY("no %s\n", name); }
/// A model that moves is imported with every key of its clips, also where Godot had it before; one that stands still as ever. And pictures under another
/// name are named so by all that wears them.
static void told(Mem *m, const char *dir, const BuiltOnes *ones) {
    static const char HAD[] = "[remap]\n\nimporter=\"scene\"\n\n[params]\n\nanimation/fps=30\nmeshes/light_baking=1\nimport_script/path=\"\"\n_subresources={}\n", OFF[] = "\"optimizer/enabled\": false";
    const Built *x = NULL;
    for (size_t i = 0; i < ones->n && !x; i++) if (ones->p[i].built->painted) x = ones->p[i].built;
    if (!x) SAY("nothing is painted\n");
    put(in(m, dir, "SK_Had.glb.import"), HAD, sizeof HAD - 1);
    GodotKit *k = godot_kit(m, dir, "small.star");
    GodotFiles out = {0}, write = {0};
    Words gone = {0};
    const GodotBody moves = {.said = jot_object(m), .fps = 60.};
    GodotModel g = {.name = "SM_Still", .glb = &x->glb, .maps = &x->maps};
    godot_model(k, &g, &out);
    g.name = "SK_New"; g.body = &moves; g.front = "SK_";
    godot_model(k, &g, &out);
    g.name = "SK_Had";
    godot_model(k, &g, &out);
    godot_done(k, true, &write, &gone);
    if (says(file(&write, "SM_Still.glb.import"), OFF)) SAY("a thing that stands is told of clips\n");
    for (int i = 0; i < 2; i++) {
        const Bytes *b = file(&write, i ? "SK_Had.glb.import" : "SK_New.glb.import");
        if (!says(b, OFF) || says(b, "_subresources={}") || !says(b, "animation/fps=60") || !says(b, "relay_art_import.gd")) SAY("%.*s\n", (int)b->n, (const char *)b->p);
    }
    if (says(file(&out, "SM_Still.glb"), "T_SK_") || !says(file(&out, "SK_New.glb"), "\"uri\":\"T_SK_")) SAY("a picture has another's name\n");
    size_t worn = 0;
    for (size_t i = 0; i < write.n; i++) worn += jot_ends(jot_t(write.p[i].name), ".tres") && says(&write.p[i].b, "path=\"T_SK_");
    if (!worn) SAY("no material wears it\n");
    unlink(in(m, dir, "SK_Had.glb.import"));
}
static void swims(Mem *m, const char *dir, const BuiltOnes *ones) {
    for (int with = 1; with >= 0; with--) {
        GodotKit *k = godot_kit(m, dir, "sea.star"); GodotFiles out = {0}, write = {0}; Words gone = {0}; bool shader = false; size_t moved = 0;
        for (size_t i = 0; i < ones->n; i++) {
            const Built *x = AT(*ones, i).built;
            if (with || strcmp(x->name, "SM_Shoal")) godot_model(k, &(GodotModel){.name = x->name, .glb = &x->glb, .maps = &x->maps}, &out);
        }
        godot_done(k, true, &write, &gone);
        for (size_t i = 0; i < write.n; i++) {
            const bool is = !strcmp(write.p[i].name, "relay_art_shoal.gdshader");
            shader |= is;
            if (jot_ends(jot_t(write.p[i].name), ".tres") && says(&write.p[i].b, "relay_art_shoal.gdshader")) moved += says(&write.p[i].b, "shader_parameter/beat = ") && says(&write.p[i].b, "shader_parameter/swing = Vector3(");
        }
        if (shader != (with == 1) || moved != (with ? 1 : 0)) SAY("%s: %s shader, %zu materials that swim\n", with ? "a shoal" : "a fish", shader ? "its" : "no", moved);
        if (with && (!says(file(&out, "SM_Shoal.glb"), "TEXCOORD_2") || says(file(&out, "SM_Perch.glb"), "TEXCOORD_1"))) SAY("marks where none are read, or none where they are\n");
    }
}
int main(int argc, char **argv) {
    if (argc != 4 || (strcmp(argv[1], "kit") && strcmp(argv[1], "told") && strcmp(argv[1], "swims"))) return 2;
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
    if (!built_read(t, &m, "small.star", (const char *)b.p, b.n, &r, &wrong) || !built_make(t, &m, &r, "../tests/whole", NULL, 0, NULL, &ones, &wrong)) SAY("%u: %s\n", wrong.line, wrong.message);
    if (!strcmp(argv[1], "told")) {
        told(&m, dir, &ones);
        make_close(t);
        mem_close(&m);
        if (rmdir(dir)) SAY("the folder is not empty\n");
        printf("told as it is meant\n");
        return 0;
    }
    if (!strcmp(argv[1], "swims")) {
        swims(&m, dir, &ones);
        make_close(t);
        mem_close(&m);
        if (rmdir(dir)) SAY("the folder is not empty\n");
        printf("what swims does\n");
        return 0;
    }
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
        Tree *beside = godot_done(k, i % 2, &write, &gone), *all = jot_object(&own);
        jot_set(&own, all, "beside", beside);
        for (size_t f = 0; f < out.n; f++) put(in(&own, dir, AT(out, f).name), AT(out, f).b.p, AT(out, f).b.n);
        for (size_t f = 0; f < write.n; f++) put(in(&own, dir, AT(write, f).name), AT(write, f).b.p, AT(write, f).b.n);
        for (size_t f = 0; f < gone.n; f++) { if (strchr(AT(gone, f), '/')) SAY("%s is not in the folder\n", AT(gone, f)); unlink(in(&own, dir, AT(gone, f))); }
        files += out.n + write.n;
        kept += godot_kept(k).n;
        Text j = jot_text(&own, all, true);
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
