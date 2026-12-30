// What an export for Godot has beside its models, by itself, for the tools that find memory errors (check.sh).
//   test kit <recipe> <n>     n exports of what a recipe makes into a folder whose files are spoilt at random between them
//   test swims <recipe> 1     a shoal in it wears the shader that moves it, with its numbers, keeps the marks of its points, and nothing else brings that shader
//   test told <recipe> 1      what is told of a model that moves, of one whose pictures have to be called otherwise, and of one that stands for others
//   test clear <recipe> 1     glass with a picture of where it is clear wears the shader that reads it
//   test live <recipe> 1      a light that changes has the shader that changes it and its numbers, one that does not has neither
// run: kit ../tests/whole/small.star 60
// run: told ../tests/whole/small.star 1
// run: live godot/live.star 1
// run: clear godot/clear.star 1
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
/// What stands for others far away: a picture has the shader that turns it to the eye and all its numbers, a mesh a material like any other; and each a scene
/// with those it stands for, where they stand.
static void stands(Mem *m, const char *dir, const Built *x) {
    static const char *const SAID[3] = {
        "{\"is\": \"impostor\", \"of\": [\"SM_Near\"], \"metres\": 76.5, \"through\": 0.25, \"views\": 12, \"cell\": [0.082, 0.082], \"mid\": [1, 2, 3], \"reach\": 6.5, \"all\": true}",
        "{\"is\": \"turning\", \"of\": [\"SK_Near\"], \"metres\": 30, \"views\": 16, \"wide\": 18, \"cell\": [0.05, 0.09], \"mid\": [0, 0, 1], \"reach\": 0.5, \"high\": 1, \"tilt\": 90, \"frames\": 12, \"seconds\": 1.5}",
        "{\"is\": \"whole\", \"of\": [{\"asset\": \"SM_Near\", \"at\": [1, 2, 3], \"rot\": [0, 0, 90], \"scale\": 2}, {\"asset\": \"SM_Near\", \"at\": [0, 0, 0]}], \"metres\": 77}"};
    static const char *const HAS[3][6] = {
        {"path=\"relay_art_far.gdshader\"", "shader_parameter/mid = Vector3(1, 2, 3)", "shader_parameter/views = 12", "shader_parameter/all_round = true", "shader_parameter/through = 0.25", "metres = 76.5"},
        {"path=\"relay_art_turn.gdshader\"", "shader_parameter/sides = 16", "shader_parameter/cell = Vector2(0.05, 0.09)", "shader_parameter/tilt = 1.570796", "shader_parameter/seconds = 1.5", "\"SK_Near.glb\""},
        {"type=\"ORMMaterial3D\"", "SM_Near_1", "SM_Near_2", "Transform3D(0, 0, 2, 0, 2, 0, -2, 0, 0, 1, 3, -2)", "metres = 77", "relay_art_far.gd"}};
    // Under a name that Godot has as a thing by itself.
    static const char WAS[] = "[remap]\n\nimporter=\"scene\"\n\n[params]\n\nimport_script/path=\"relay_art_import.gd\"\n";
    put(in(m, dir, "SM_Far.glb.import"), WAS, sizeof WAS - 1);
    for (int i = 0; i < 3; i++) {
        JsonWrong wrong;
        const Tree *far = jot_read(m, jot_t(SAID[i]), &wrong);
        if (!far) SAY("no JSON\n");
        GodotKit *k = godot_kit(m, dir, "small.star");
        GodotFiles out = {0}, write = {0};
        Words gone = {0};
        godot_model(k, &(GodotModel){.name = "SM_Far", .glb = &x->glb, .maps = &x->maps, .stands = far}, &out);
        godot_done(k, true, &write, &gone);
        (void)file(&write, "relay_art_far.gdshader");
        (void)file(&write, "relay_art_turn.gdshader");
        (void)file(&write, "relay_art_import_far.gd");
        if (!says(file(&write, "SM_Far.glb.import"), "import_script/path=\"relay_art_import_far.gd\"")) SAY("it is imported as any other\n");
        for (int h = 0; h < 6; h++) {
            bool is = false;
            for (size_t f = 0; f < write.n; f++) is |= (jot_ends(jot_t(write.p[f].name), ".tres") || jot_ends(jot_t(write.p[f].name), ".tscn")) && says(&write.p[f].b, HAS[i][h]);
            if (!is) { for (size_t f = 0; f < write.n; f++) if (jot_ends(jot_t(write.p[f].name), ".tres") || jot_ends(jot_t(write.p[f].name), ".tscn")) printf("%.*s\n", (int)write.p[f].b.n, (const char *)write.p[f].b.p); SAY("nowhere: %s\n", HAS[i][h]); }
        }
    }
    unlink(in(m, dir, "SM_Far.glb.import"));
}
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
    // Of a crowd (c/folk) the picture is light, and the points have the colours: Godot is told to take them, and of nothing else.
    for (int i = 0; i < 2; i++) {
        const char *j = jot_fmt(m, "%-96s", i ? "{\"asset\":{\"version\":\"2.0\"},\"materials\":[{\"name\":\"M_Folk\",\"extras\":{\"relay\":{\"tint\":true}}}]}" : "{\"asset\":{\"version\":\"2.0\"},\"materials\":[{\"name\":\"M_Folk\"}]}");
        const uint32_t n = (uint32_t)strlen(j), head[5] = {0x46546c67u, 2, 20 + n, n, 0x4e4f534au}; Bytes glb = {0}; GodotFiles far = {0}, kit = {0}; Words left = {0}; GodotKit *c = godot_kit(m, dir, "folk.star"); size_t dyed = 0;
        bytes_put(m, &glb, head, sizeof head);
        bytes_put(m, &glb, j, n);
        godot_model(c, &(GodotModel){.name = "SK_Folk_01", .glb = &glb, .whole = "SK_Folk_01"}, &far);
        godot_done(c, true, &kit, &left);
        for (size_t f = 0; f < kit.n; f++) dyed += says(&kit.p[f].b, "vertex_color_use_as_albedo = true");
        if (dyed != (size_t)i) SAY("%zu materials take the colours of the points\n", dyed);
    }
    // And in a drawn one its shader is.
    { const char *j = jot_fmt(m, "%-124s", "{\"asset\":{\"version\":\"2.0\"},\"materials\":[{\"name\":\"M_Folk_Toon\",\"extras\":{\"relay\":{\"tint\":true,\"bands\":3}}}]}");
        const uint32_t n = (uint32_t)strlen(j), head[5] = {0x46546c67u, 2, 20 + n, n, 0x4e4f534au}; Bytes glb = {0}; GodotFiles far = {0}, kit = {0}; Words left = {0}; GodotKit *c = godot_kit(m, dir, "folk.star"); bool dyed = false;
        bytes_put(m, &glb, head, sizeof head);
        bytes_put(m, &glb, j, n);
        godot_model(c, &(GodotModel){.name = "SK_Folk_01", .glb = &glb, .whole = "SK_Folk_01"}, &far);
        godot_done(c, true, &kit, &left);
        for (size_t f = 0; f < kit.n; f++) dyed |= says(&kit.p[f].b, "shader_parameter/dyed = true");
        if (!dyed) SAY("a drawn crowd is not told that its points have the colours\n"); }
    unlink(in(m, dir, "SK_Had.glb.import"));
}
static void live(Mem *m, const char *dir, const BuiltOnes *ones) {
    GodotKit *k = godot_kit(m, dir, "live.star");
    GodotFiles out = {0}, write = {0};
    Words gone = {0};
    for (size_t i = 0; i < ones->n; i++) { const GodotModel g = {.name = "SM_Sign", .glb = &ones->p[i].built->glb, .maps = ones->p[i].built->painted ? &ones->p[i].built->maps : NULL}; godot_model(k, &g, &out); }
    godot_done(k, true, &write, &gone);
    for (size_t i = 0; i < write.n; i++) PUSH(m, out, write.p[i]);
    static const char *const HAS[][2] = {{"Tube.tres", "relay_art_live.gdshader"}, {"Tube.tres", "live = 4\n"}, {"Tube.tres", "every = 2\n"}, {"Tube.tres", "late = 0.5\n"}, {"Lamp.tres", "live = 5\n"}, {"Lamp.tres", "every = 3\n"},
        {"relay_art_live.gdshader", "uniform"}};
    for (size_t i = 0; i < sizeof HAS / sizeof *HAS; i++) { const Bytes *b = file(&out, HAS[i][0]); if (!says(b, HAS[i][1])) SAY("%s has no %s: %.*s\n", HAS[i][0], HAS[i][1], (int)b->n, (const char *)b->p); }
    if (says(file(&out, "Still.tres"), "live")) SAY("a light that stands is told to change\n");
}
static void clear(Mem *m, const char *dir, const BuiltOnes *ones) {
    GodotKit *k = godot_kit(m, dir, "clear.star");
    GodotFiles out = {0}, write = {0};
    Words gone = {0};
    const Built *x = AT(*ones, 0).built;
    godot_model(k, &(GodotModel){.name = x->name, .glb = &x->glb, .maps = &x->maps}, &out);
    godot_done(k, true, &write, &gone);
    for (size_t i = 0; i < write.n; i++) PUSH(m, out, write.p[i]);
    static const char *const HAS[][2] = {{"M_Jar.tres", "relay_art_glass.gdshader"}, {"M_Jar.tres", "shader_parameter/clear_texture"}, {"M_Jar.tres", "shader_parameter/glass = 1\n"}, {"relay_art_glass.gdshader", "clear_texture"}};
    for (size_t i = 0; i < sizeof HAS / sizeof *HAS; i++) { const Bytes *b = file(&out, HAS[i][0]); if (!says(b, HAS[i][1])) SAY("%s has no %s: %.*s\n", HAS[i][0], HAS[i][1], (int)b->n, (const char *)b->p); }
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
    if (argc != 4 || (strcmp(argv[1], "kit") && strcmp(argv[1], "told") && strcmp(argv[1], "live") && strcmp(argv[1], "clear") && strcmp(argv[1], "swims"))) return 2;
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
    if (!strcmp(argv[1], "told") || !strcmp(argv[1], "live")) {
        if (!strcmp(argv[1], "told")) told(&m, dir, &ones); else live(&m, dir, &ones);
        for (size_t i = 0; i < ones.n; i++) if (ones.p[i].built->painted) { stands(&m, dir, ones.p[i].built); break; }
        make_close(t);
        mem_close(&m);
        if (rmdir(dir)) SAY("the folder is not empty\n");
        printf("told as it is meant\n");
        return 0;
    }
    if (!strcmp(argv[1], "swims") || !strcmp(argv[1], "clear")) {
        if (!strcmp(argv[1], "swims")) swims(&m, dir, &ones); else clear(&m, dir, &ones);
        make_close(t);
        mem_close(&m);
        if (rmdir(dir)) SAY("the folder is not empty\n");
        printf("%s\n", !strcmp(argv[1], "swims") ? "what swims does" : "as clear as it is painted");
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
            if (x->painted && i % 3 == 0) godot_tile(k, "Stone", &x->maps, 1.5, 0);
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
