// What an export for Godot has beside its models, by itself, for the tools that find memory errors (check.sh).
//   test kit <recipe> <n>     n exports of what a recipe makes into a folder whose files are spoilt at random between them
//   test swims <recipe> 1     a shoal in it wears the shader that moves it, with its numbers, keeps the marks of its points, and nothing else brings that shader
//   test told <recipe> 1      what is told of a model that moves, of one whose pictures have to be called otherwise, and of one that stands for others
//   test live <recipe> 1      a light that changes has the shader that changes it and its numbers, one that does not has neither
//   test seen <recipe> 1      what one sees through, what is of two colours, a coat, hair and a head that nobody painted, as a real Godot showed they have to be
//   test outdoors <recipe> 1  a leaf keeps the picture that is only in its model, two of one name both; ground and water have their shaders, numbers and tiles; a
//                             place is a scene of what was made alone, with its copies turned Godot's way, its sky, sun, lamps and eye
// run: kit ../tests/whole/small.star 60
// run: told ../tests/whole/small.star 1
// run: live godot/live.star 1
// run: swims ../tests/whole/sea.star 1
// run: outdoors godot/live.star 1
// run: seen godot/live.star 1
#include "built/built.h"
#include "godot/godot.h"
#include "godot/outdoors.h"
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
/// A model of one leaf whose picture stands in it, as those have it that wear a shared one.
static Bytes leaf(Mem *m, const char *picture, const char *more) {
    const char *j = jot_fmt(m, "%-3400s", jot_fmt(m, "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":8}],\"bufferViews\":[{\"buffer\":0,\"byteLength\":8}],\"images\":[{\"name\":\"T_Leaves_BC\",\"mimeType\":\"image/png\",\"bufferView\":0}],"
        "\"textures\":[{\"source\":0}],\"accessors\":[{\"componentType\":5126,\"type\":\"VEC3\",\"count\":3,\"min\":[0,0,0],\"max\":[1,6,1]}],\"meshes\":[{\"primitives\":[{\"material\":0,\"attributes\":{\"POSITION\":0}}]}],"
        "\"materials\":[{\"name\":\"Leaves\",\"doubleSided\":true,\"alphaMode\":\"MASK\",\"alphaCutoff\":0.4,\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0},\"metallicFactor\":0},\"extras\":{\"relay\":{\"through\":0.55,\"leaf\":true,\"other\":[1.6,1.2,1.3]}}},%s]}", more));
    const uint32_t n = (uint32_t)strlen(j), head[5] = {0x46546c67u, 2, 36 + n, n, 0x4e4f534au}, bin[2] = {8, 0x004e4942u};
    Bytes b = {0};
    bytes_put(m, &b, head, sizeof head);
    bytes_put(m, &b, j, n);
    bytes_put(m, &b, bin, sizeof bin);
    bytes_put(m, &b, picture, 8);
    return b;
}
static void wants(const Bytes *b, const char *name, const char *const *has, size_t n) {
    for (size_t i = 0; i < n; i++) if (!says(b, has[i])) SAY("%s has no %s: %.*s\n", name, has[i], (int)b->n, (const char *)b->p);
}
#define WANTS(b, name, ...) do { static const char *const HAS_[] = {__VA_ARGS__}; wants(b, name, HAS_, sizeof HAS_ / sizeof *HAS_); } while (0)
#define GROUNDS "{\"name\":\"Ground\"},{\"name\":\"River\"},{\"name\":\"Falls\"}"
static void outdoors(Mem *m, const char *dir) {
    static const char COVER[] = "{\"name\": \"Ground\", \"coats\": [{\"tile\": \"T_Turf\", \"metres\": 2.5, \"dry\": 0.4, \"mean\": [0.1, 0.2, 0.3]}, {\"tile\": \"T_Rock\", \"metres\": 4, \"up\": [0.8, 0.5], \"height\": [3, 9]}], \"uneven\": 0.5, \"seed\": 7, \"wet\": 1.5}",
        WATER[] = "{\"name\": \"River\", \"color\": [0.5, 0.7, 0.6], \"clear\": 2, \"murk\": 0.3, \"ripple\": 0.6, \"foam\": 1, \"speed\": 2.5, \"metres\": [5, 3], \"ripples\": \"T_Ripples\", \"white\": \"T_White\"}",
        FALLS[] = "{\"name\": \"Falls\", \"falls\": true, \"speed\": 7, \"metres\": [5, 3], \"ripples\": \"T_Ripples\", \"white\": \"T_White\"}",
        SCENE[] = "{\"copies\": [{\"asset\": \"SM_Bush\", \"file\": \"copies.bin\"}, {\"asset\": \"SM_Gone\", \"file\": \"copies.bin\"}], \"sky\": {\"file\": \"T_Sky.exr\", \"sun\": {\"lux\": [6, 5, 4], \"way\": [0, 0, -1], \"angle\": 0.6}, \"shade\": [0.2, 0.2, 0.3], "
            "\"fog\": {\"light\": [0.5, 0.6, 0.7], \"density\": 0.02}}, \"lights\": [{\"location\": [100, 200, 300], \"color\": [1, 0.5, 0.2], \"candela\": 20, \"reach\": 900}, {\"location\": [0, 0, 300], \"way\": [0, 0, -1], \"color\": [1, 1, 1], \"candela\": 5}], "
            "\"mist\": [{\"location\": [100, 200, 300], \"radius\": 400, \"much\": 0.5}], \"eye\": {\"location\": [0, -500, 170], \"look\": [0, 0, 100], \"fov\": 60}}";
    JsonWrong wrong;
    GodotKit *k = godot_kit(m, dir, "place.star");
    GodotFiles out = {0}, write = {0};
    Words gone = {0}, made = {0};
    const Bytes one = leaf(m, "first ..", GROUNDS);
    const Bytes two = leaf(m, "second .", GROUNDS);
    godot_laid(k, "Ground", outdoors_cover(m, jot_read(m, jot_t(COVER), &wrong)));
    godot_laid(k, "River", outdoors_water(m, jot_read(m, jot_t(WATER), &wrong)));
    godot_laid(k, "Falls", outdoors_water(m, jot_read(m, jot_t(FALLS), &wrong)));
    godot_model(k, &(GodotModel){.name = "SM_Bush", .glb = &one}, &out);
    godot_model(k, &(GodotModel){.name = "SM_Oak", .glb = &two}, &out);
    // One copy: at (1, 2, 3) metres of Godot, turned a quarter about what is up there. Unreal's is that seen in a mirror.
    const float copy[10] = {100.f, 300.f, 200.f, 0.f, 0.f, -.70710678f, .70710678f, 1.5f, .9f, 1.1f};
    LevelFiles files = {0};
    LevelFile sky = {.name = "T_Sky.exr"};
    LevelFile strewn = {.name = "copies.bin"};
    bytes_put(m, &sky.b, "sky", 3);
    bytes_put(m, &strewn.b, copy, sizeof copy);
    PUSH(m, files, sky);
    PUSH(m, files, strewn);
    PUSH(m, made, "SM_Bush");
    PUSH(m, made, "SM_Oak");
    RPlaceds stands = {0};
    RPlaced p = {.mesh = jot_t("SM_Oak"), .at = d3(4., 5., 6.)};
    PUSH(m, stands, p);
    p.mesh = jot_t("SM_Nowhere");
    PUSH(m, stands, p);
    outdoors_scene(k, m, "Valley", &stands, &made, jot_read(m, jot_t(SCENE), &wrong), &files);
    outdoors_scene(k, m, "Nothing", &(RPlaceds){0}, &made, NULL, NULL);
    godot_done(k, true, &write, &gone);
    if (memcmp(file(&write, "T_Leaves_BC.png")->p, "first ..", 8) || memcmp(file(&write, "T_Oak_Leaves_BC.png")->p, "second .", 8)) SAY("a leaf has another's picture\n");
    size_t leaves = 0;
    for (size_t i = 0; i < write.n; i++) {
        if (!jot_ends(jot_t(write.p[i].name), ".tres") || !says(&write.p[i].b, "relay_art_leaf.gdshader")) continue;
        leaves += says(&write.p[i].b, says(&write.p[i].b, "T_Oak_Leaves_BC") ? "path=\"T_Oak_Leaves_BC.png\"" : "path=\"T_Leaves_BC.png\"");
        WANTS(&write.p[i].b, write.p[i].name, "through = 0.55\n", "cut = 0.4\n", "other = Vector3(1.6, 1.2, 1.3)", "sway = 0.12\n");
    }
    if (leaves != 2) SAY("%zu of two materials wear their leaf\n", leaves);
    WANTS(file(&write, "Ground.tres"), "Ground.tres", "relay_art_cover.gdshader", "path=\"T_Turf_BC.png\"", "path=\"T_Rock_ORM.png\"", "base_is = Vector4(2.5, 0.4, 0, 0)", "over1_lies = Vector4(0.8, 0.5, 1, 6)", "over1_high = Vector2(3, 9)", "wet_on = true", "wet = 1.5\n", "seed = 7\n");
    if (says(file(&write, "Ground.tres"), "over2")) SAY("ground has a layer nobody gave\n");
    WANTS(file(&write, "River.tres"), "River.tres", "relay_art_water.gdshader", "path=\"T_Ripples_N.png\"", "path=\"T_White_BC.png\"", "speed = 2.5\n", "ripple_metres = 5\n", "white_metres = 3\n", "absorb = Vector3(", "scatter = Vector3(");
    WANTS(file(&write, "Falls.tres"), "Falls.tres", "relay_art_falls.gdshader", "path=\"T_White_N.png\"", "speed = 7\n");
    for (int i = 0; i < 5; i++) (void)file(&write, (const char *const[]){"relay_art_leaf.gdshader", "relay_art_cover.gdshader", "relay_art_water.gdshader", "relay_art_falls.gdshader", "relay_art_copies.gd"}[i]);
    const Bytes *v = file(&write, "Valley.tscn");
    WANTS(v, "Valley.tscn", "[node name=\"SM_Oak_1\" parent=\"Things\"", "0, 0, 1, 4, 6, -5)", "path=\"relay_art_copies.gd\"", "of = ExtResource(", "path=\"T_Sky.exr\"", "type=\"DirectionalLight3D\"", "type=\"OmniLight3D\"", "type=\"SpotLight3D\"", "fog_enabled = true", "volumetric_fog_enabled = true", "type=\"FogVolume\"", "density = 0.15\n", "0, 0, 1, 1, 3, 2)\nsize = Vector3(8, 7.2, 8)", "type=\"Camera3D\"", "0, 1.7, -5)");
    // Forty bytes in sixteenths of a base of 64: where it is, its turn about y, how large, how light and warm.
    const float ours[10] = {1.f, 2.f, 3.f, 0.f, .70710678f, 0.f, .70710678f, 1.5f, .9f, 1.1f};
    const uint8_t *at = memmem(v->p, v->n, "PackedByteArray(\"", 17);
    float got[10] = {0};
    if (!at) SAY("no copies\n");
    at += 17;
    for (size_t i = 0; i < 40; i++) {
        static const char OF[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        const size_t bit = i * 8, c = bit / 6;
        const uint32_t two_ = (uint32_t)(strchr(OF, at[c]) - OF) << 6 | (uint32_t)(strchr(OF, at[c + 1]) - OF);
        ((uint8_t *)got)[i] = (uint8_t)(two_ >> (4 - bit % 6));
    }
    for (int i = 0; i < 10; i++) if (!(fabsf(got[i] - ours[i]) < 1e-6f)) SAY("number %d of a copy is %g and not %g\n", i, (double)got[i], (double)ours[i]);
    if (says(v, "SM_Gone") || says(v, "Nowhere")) SAY("what was not made stands there\n");
    for (size_t i = 0; i < write.n; i++) if (!strcmp(write.p[i].name, "Nothing.tscn")) SAY("a scene of nothing\n");
    // One made small, or not by a recipe, whose sparser version holds no picture: it is given a material of the first one's. By itself it keeps its own.
    static const char SMALL[] = "{\"name\":\"Sheet\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.5,1,1,1],\"baseColorTexture\":{\"index\":0},\"metallicRoughnessTexture\":{\"index\":0}}},"
        "{\"name\":\"Moved\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0,\"texCoord\":1}}}";
    for (int i = 0; i < 2; i++) {
        const Bytes b = leaf(m, "first ..", SMALL);
        GodotFiles far = {0}, o = {0}, l = {0};
        Words left = {0};
        if (i) PUSH(m, far, ((GodotFile){"SM_Box_LOD1.glb", b}));
        k = godot_kit(m, dir, "small.star");
        godot_model(k, &(GodotModel){.name = "SM_Box", .glb = &b, .far = far}, &o);
        godot_done(k, true, &l, &left);
        bool has = false, moved = false;
        for (size_t f = 0; f < l.n; f++) { has |= !strcmp(l.p[f].name, "Sheet.tres"); moved |= !strcmp(l.p[f].name, "Moved.tres"); }
        if (has != (i == 1) || moved) SAY("%s sparser version it has %s\n", i ? "with a" : "without a", has ? "a material" : "none");
        if (has) WANTS(file(&l, "Sheet.tres"), "Sheet.tres", "albedo_texture = ", "orm_texture = ", "albedo_color = Color(0.7354, 1, 1, 1)");
        if (has && says(file(&l, "Sheet.tres"), "ao_enabled")) SAY("a shade nobody gave\n");
    }
    // A model of somebody else's, with any byte of it another: its picture is taken out of it where it is whole, and nothing is read past its end.
    uint32_t dice = 5;
    size_t took = 0;
    for (int i = 0; i < 1500; i++) {
        Mem own;
        mem_open(&own);
        Bytes b = leaf(&own, "first ..", GROUNDS);
        // Mostly its numbers: a text that is none is thrown away whole.
        for (int n = 0; n < 4; n++) {
            uint8_t *at = &b.p[20 + next(&dice) % (b.n - 20)];
            if (*at >= '0' && *at <= '9') *at = (uint8_t)('0' + next(&dice) % 10); else if (next(&dice) % 40 == 0) *at = (uint8_t)next(&dice);
        }
        GodotKit *c = godot_kit(&own, dir, "place.star");
        GodotFiles o = {0}, l = {0};
        Words left = {0};
        godot_model(c, &(GodotModel){.name = "SM_Bush", .glb = &b}, &o);
        godot_done(c, true, &l, &left);
        for (size_t f = 0; f < l.n; f++) took += !strcmp(l.p[f].name, "T_Leaves_BC.png");
        mem_close(&own);
    }
    if (!took || took == 1500) SAY("%zu of 1500 spoilt models have a picture\n", took);
    printf("%zu files, %zu of 1500 spoilt models with their picture\n", write.n, took);
}
static void seen(Mem *m, const char *dir) {
    static const char MATS[] = "{\"name\":\"Pane\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[1,1,1,1],\"metallicFactor\":0,\"roughnessFactor\":0.1},\"extensions\":{\"KHR_materials_transmission\":{\"transmissionFactor\":1},"
        "\"KHR_materials_ior\":{\"ior\":1.5},\"KHR_materials_volume\":{\"thicknessFactor\":0.02,\"attenuationDistance\":0.01,\"attenuationColor\":[0.5,1,0.25]}},\"extras\":{\"relay\":{\"marks\":true}}},"
        "{\"name\":\"Veil\",\"doubleSided\":true,\"alphaMode\":\"BLEND\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[1,1,1,0.4],\"metallicFactor\":0,\"roughnessFactor\":0.9},\"extras\":{\"relay\":{\"marks\":true}}},"
        "{\"name\":\"Stone\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.4,0.2,0.2,1],\"metallicFactor\":0,\"roughnessFactor\":0.8},\"extras\":{\"relay\":{\"marks\":true,\"other\":[0.2,0.2,0.1]}}},"
        "{\"name\":\"Pelt\",\"alphaMode\":\"MASK\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"extensions\":{\"KHR_materials_specular\":{\"specularFactor\":0.25}},\"extras\":{\"relay\":{\"fur\":{\"layers\":12}}}},"
        "{\"name\":\"Mane\",\"doubleSided\":true,\"alphaMode\":\"MASK\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"extras\":{\"relay\":{\"hair\":{\"coat\":true}}}},{\"name\":\"Head\"}%s";
    static const char *const HAS[][5] = {{"Pane.tres", "relay_art_glass.gdshader", "tint = Color(0.5371, 1, 0.2773, 1)", "bends = 0.05\n", "shine = 0.5\n"}, {"Veil.tres", "relay_art_sheer.gdshader", "albedo = Color(1, 1, 1, 0.4)", "roughness = 0.9\n", ""},
        {"Stone.tres", "relay_art_shades.gdshader", "other = Vector3(0.5, 1, 0.5)", "", ""}, {"Pelt.tres", "vertex_color_use_as_albedo = true", "metallic_specular = 0.25\n", "transparency = 2\n", ""}, {"Mane.tres", "transparency = 4\n", "ao_light_affect = 0.6", "", ""}};
    struct { char c[40]; } skins[2];
    for (int i = 0; i < 2; i++) {
        // The second time there is a skin beside the head.
        const Bytes b = leaf(m, "first ..", jot_fmt(m, MATS, i ? ",{\"name\":\"Skin\"}" : ""));
        GodotKit *k = godot_kit(m, dir, "seen.star");
        GodotFiles o = {0}, l = {0};
        Words left = {0};
        godot_model(k, &(GodotModel){.name = "SM_Seen", .glb = &b}, &o);
        godot_done(k, true, &l, &left);
        for (size_t h = 0; h < sizeof HAS / sizeof *HAS; h++) wants(file(&l, HAS[h][0]), HAS[h][0], HAS[h] + 1, 4);
        const Bytes *head = file(&l, "Head.tres");
        const uint8_t *at = memmem(head->p, head->n, "albedo_color", 12);
        if (!at) SAY("a head has no colour\n");
        memcpy(skins[i].c, at, sizeof skins[i].c);
        if (i) { const Bytes *skin = file(&l, "Skin.tres"); at = memmem(skin->p, skin->n, "albedo_color", 12); if (!at || memcmp(at, skins[1].c, 30)) SAY("a head is not of its skin\n"); }
    }
    if (!memcmp(skins[0].c, skins[1].c, 30)) SAY("a head alone is of a skin\n");
    printf("what is seen through and what is of two colours\n");
}
int main(int argc, char **argv) {
    if (argc != 4 || (strcmp(argv[1], "kit") && strcmp(argv[1], "told") && strcmp(argv[1], "live") && strcmp(argv[1], "swims") && strcmp(argv[1], "outdoors") && strcmp(argv[1], "seen"))) return 2;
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
    if (!strcmp(argv[1], "outdoors") || !strcmp(argv[1], "seen")) {
        if (!strcmp(argv[1], "seen")) seen(&m, dir); else outdoors(&m, dir);
        make_close(t);
        mem_close(&m);
        if (rmdir(dir)) SAY("the folder is not empty\n");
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
