// c/others by itself (check.sh): one box said in every form that is read, each held to its size, its ways round, its colours and its parts; what is wrong in such a
// file refused with a reason that names it; a game's .glb made whole for any program; and all of it with bytes wrong.
//   test forms          the box as .obj, .ply and .stl of every kind
//   test refused        files that cannot be, and what is said of them
//   test beside         what lies beside an .obj is read once, however often it is named; a `Tr` with no number says nothing
//   test abroad         names, hulls, wear, pictures that lie beside, eight bones a point, ink, coats, cards: what is left of them and what is not
//   test colors         colours at the points of a file from elsewhere are its colours, and of one of ours are not
//   test fbx            a picture inside an .fbx is worn, one that lies elsewhere is asked for
//   test odd            whatever a .glb may say, its shape is the same after it
//   test spoilt <n>     n of them with bytes wrong: read, or refused with a reason
//   test race <n>       n threads at once
// run: forms
// run: refused
// run: beside
// run: abroad
// run: colors
// run: fbx
// run: odd
// run: spoilt 1500
// threads: race 4
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "fig/fig.h"
#include "others/abroad.h"
#include "others/brought.h"
#include "probe/odd.h"
#include "probe/probe.h"

static _Atomic unsigned bad;
static void hold(bool is, const char *of, const char *what) { if (!is) { bad++; printf("BAD  %s: %s\n", of, what); } }
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }

// ---- the box: 1 wide, 2 high and 3 deep as .obj has it (y up), 1 wide, 3 deep and 2 high as we do
static const char MTL[] = "newmtl Red\nKd 0.8 0.05 0.04\nNs 250\nd 1\n\nnewmtl See through\nKd 0 0 1\nd 0.25\nPr 0.3\nPm 1\nmap_Kd -s 2 2 2 C:\\art\\a b.png\n";
static const char OBJ[] =
    "# somebody\r\nmtllib its.mtl\r\no Lid\r\nv 0 0 0\r\nv 1 0 0\r\nv 0 2 0\r\nv 1 2 0\r\nv 0 0 3\r\nv 1 0 3\r\nv 0 2 3\r\nv 1 2 3\r\nvt 0 0\r\nvt 1 0\r\nvt 1 1\r\nvt 0 1\r\n"
    "usemtl Red\r\nf 1 3 4 2\r\nf 5 6 8 7\r\nf 1 2 6 5\r\nf 3 7 8 4\r\no Sides\r\nusemtl See through\r\nf -8/1 -4/2 -2/3 -6/4\r\nf 2/1 4/2 8/3 \\\r\n 6/4\r\n";
static const uint8_t DOT[] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 0, 1, 0, 0, 0, 1, 8, 2, 0, 0, 0, 0x90, 0x77, 0x53, 0xDE, 0, 0, 0, 12, 'I', 'D', 'A', 'T', 8, 0xD7, 99, 0xF8, 0xCF, 0xC0, 0, 0, 3, 1, 1, 0, 0x18, 0xDD, 0x8D, 0xB0, 0, 0, 0, 0, 'I', 'E', 'N', 'D', 0xAE, 0x42, 0x60, 0x82};
static const char *beside(void *of, Mem *m, const char *name, Bytes *out) {
    (void)of;
    if (!strcmp(name, "its.mtl")) { bytes_put(m, out, MTL, sizeof MTL - 1); return NULL; }
    if (!strcmp(name, "a b.png")) { bytes_put(m, out, DOT, sizeof DOT); return NULL; }
    return "there is no such file";
}
/// Its corners z up, 1 wide, 3 deep and 2 high, and its triangles, outward.
static const float AT[8][3] = {{0, 0, 0}, {1, 0, 0}, {0, 3, 0}, {1, 3, 0}, {0, 0, 2}, {1, 0, 2}, {0, 3, 2}, {1, 3, 2}};
static const uint8_t TRI[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
static void backward(uint8_t *p, size_t n) { for (size_t i = 0; i < n / 2; i++) { const uint8_t x = p[i]; p[i] = p[n - 1 - i]; p[n - 1 - i] = x; } }
static void number_put(Mem *m, Bytes *b, const void *p, size_t n, bool big) { uint8_t x[8]; memcpy(x, p, n); if (big) backward(x, n); bytes_put(m, b, x, n); }
/// `how`: 0 as text, 1 as numbers, 2 the other way round. One corner is red, all else is green.
static Bytes ply(Mem *m, int how) {
    static const char *const HOW[] = {"ascii", "binary_little_endian", "binary_big_endian"};
    Bytes b = {0};
    const char *head = jot_fmt(m, "ply\nformat %s 1.0\ncomment by hand\nelement vertex 8\nproperty double x\nproperty float y\nproperty float z\nproperty short odd\nproperty uchar red\nproperty uchar green\nproperty uchar blue\n"
                                  "element face 12\nproperty list uchar int vertex_index\nproperty uchar flag\nelement edge 0\nproperty int a\nend_header\n", HOW[how]);
    bytes_put(m, &b, head, strlen(head));
    for (size_t i = 0; i < 8; i++) {
        const uint8_t c[3] = {i == 7 ? 255 : 0, i == 7 ? 0 : 255, 0};
        const double x = (double)AT[i][0];
        const int16_t odd = -3;
        if (!how) { const char *t = jot_fmt(m, "%g %g %g -3 %d %d %d\n", x, (double)AT[i][1], (double)AT[i][2], c[0], c[1], c[2]); bytes_put(m, &b, t, strlen(t)); continue; }
        number_put(m, &b, &x, 8, how == 2);
        for (size_t k = 1; k < 3; k++) number_put(m, &b, &AT[i][k], 4, how == 2);
        number_put(m, &b, &odd, 2, how == 2);
        bytes_put(m, &b, c, 3);
    }
    for (size_t i = 0; i < 12; i++) {
        if (!how) { const char *t = jot_fmt(m, "3 %d %d %d 7\n", TRI[i][0], TRI[i][1], TRI[i][2]); bytes_put(m, &b, t, strlen(t)); continue; }
        PUSH(m, b, 3);
        for (size_t k = 0; k < 3; k++) { const int32_t x = TRI[i][k]; number_put(m, &b, &x, 4, how == 2); }
        PUSH(m, b, 7);
    }
    return b;
}
static Bytes stl(Mem *m, bool text) {
    Bytes b = {0};
    // One whose first word is that of the other kind, as many write it.
    if (text) bytes_put(m, &b, "solid box\n", 10);
    else { char head[80] = "solid, but numbers"; const uint32_t n = 12; bytes_put(m, &b, head, 80); bytes_put(m, &b, &n, 4); }
    for (size_t i = 0; i < 12; i++) {
        static const float NO_WAY[3];
        if (text) { static const char T[] = "facet normal 0 0 0\nouter loop\n"; bytes_put(m, &b, T, sizeof T - 1); } else bytes_put(m, &b, NO_WAY, 12);
        for (size_t k = 0; k < 3; k++) {
            const float *p = AT[TRI[i][k]];
            if (text) { const char *t = jot_fmt(m, "vertex %e %e %e\n", (double)p[0], (double)p[1], (double)p[2]); bytes_put(m, &b, t, strlen(t)); } else bytes_put(m, &b, p, 12);
        }
        if (text) { static const char T[] = "endloop\nendfacet\n"; bytes_put(m, &b, T, sizeof T - 1); } else { PUSH(m, b, 0); PUSH(m, b, 0); }
    }
    if (text) bytes_put(m, &b, "endsolid box\n", 13);
    return b;
}
enum { FORMS = 6 };
static const char *const FORM[FORMS] = {"a.obj", "ascii.ply", "little.PLY", "big.ply", "text.stl", "binary.stl"};
static Bytes form(Mem *m, int i) {
    if (i) return i < 4 ? ply(m, i - 1) : stl(m, i == 4);
    Bytes b = {0};
    bytes_put(m, &b, OBJ, sizeof OBJ - 1);
    return b;
}
static const char *read_as(Mem *m, const char *name, const Bytes *b, Bytes *out, ProbeFile *f) {
    const char *why = brought_glb(m, name, b->p, b->n, (ProbeFrom){NULL, beside}, out);
    if (!why) why = probe_plain(m, out, false);
    return why ? why : probe_read(m, out->p, out->n, f);
}

static void forms(void) {
    for (int i = 0; i < FORMS; i++) {
        Mem m;
        mem_open(&m);
        const Bytes b = form(&m, i);
        Bytes glb;
        ProbeFile f;
        const char *of = FORM[i], *why = brought_is(of) ? read_as(&m, of, &b, &glb, &f) : "it is not known by its name";
        if (why) { hold(false, of, why); mem_close(&m); continue; }
        // An .obj stands as it is said to, y up; its front, +z there, comes to -y here.
        const OddWant want = {.tris = 12, .lo = {0.f, i ? 0.f : -3.f, 0.f}, .hi = {1.f, i ? 3.f : 0.f, 2.f}, .volume = 6.f}, is = odd_seen(f.at.p, f.tris.p, f.tris.n);
        hold(odd_same(&is, &want), of, odd_said(&m, &is));
        // None says a normal, and a box has edges: each corner looks along one of the three ways.
        size_t bent = 0;
        for (size_t k = 0; k < f.way.n; k++) { const V3 w = f.way.p[k]; bent += fabsf(fabsf(w.c[0]) + fabsf(w.c[1]) + fabsf(w.c[2]) - 1.f) > 1e-4f; }
        hold(f.way.n && !bent, of, jot_fmt(&m, "%zu of %zu normals go round its edges", bent, f.way.n));
        if (!i) {
            hold(f.parts.n == 2 && !strcmp(AT(f.parts, 0).name, "Lid") && !strcmp(AT(f.parts, 1).name, "Sides"), of, "its objects are not its parts");
            const ProbeMat *a = f.mats.n == 2 ? &f.mats.p[0] : NULL, *c = a ? a + 1 : NULL;
            hold(a && !strcmp(a->name, "Red") && fabsf(a->color[0] - .8f) < 1e-6f && fabsf(a->rough - .5f) < 1e-3f, of, "its red is lost");
            hold(c && !strcmp(c->name, "See through") && c->clear && fabsf(c->color[3] - .25f) < 1e-6f && c->metal == 1.f && fabsf(c->rough - .3f) < 1e-6f, of, "what one sees through is lost");
            // By its last word alone, for the folder is another machine's.
            hold(c && f.images.n == 1 && c->tex[PROBE_COLOR].image == 0 && AT(f.images, 0).n == sizeof DOT, of, "its picture is lost");
        } else if (i < 4) {
            size_t red = 0, green = 0;
            for (size_t k = 0; k < f.color.n; k++) { const uint8_t *c = f.color.p[k].c; red += c[0] == 255 && !c[1]; green += !c[0] && c[1] == 255; }
            hold(red && green && red + green == f.color.n, of, "its colours are not the two it has");
        }
        mem_close(&m);
    }
    hold(!brought_is("a.glb") && !brought_is("obj") && brought_is("x/y.OBJ"), "names", "one is taken for another");
}
static const char *counting(void *of, Mem *m, const char *name, Bytes *out) {
    ++*(size_t *)of;
    if (!strcmp(name, "many.mtl")) { static const char M[] = "newmtl A\nTr\nmap_Kd wall.tga\nnewmtl B\nmap_Kd wall.tga\nmap_Ke wall.tga\nnewmtl C\nTr 0.25\nmap_Kd a b.png\nmap_Ke a b.png\n"; bytes_put(m, out, M, sizeof M - 1); return NULL; }
    if (!strcmp(name, "wall.tga")) { static const uint8_t T[64] = {0, 0, 2}; bytes_put(m, out, T, sizeof T); return NULL; }
    return beside(NULL, m, name, out);
}
static void beside_it(void) {
    Mem m;
    mem_open(&m);
    Bytes b = {0}, glb;
    ProbeFile f;
    static const char HEAD[] = "v 0 0 0\nv 1 0 0\nv 0 1 0\n";
    bytes_put(&m, &b, HEAD, sizeof HEAD - 1);
    for (int i = 0; i < 30; i++) { const char *t = jot_fmt(&m, "mtllib many.mtl\no Part%d\nusemtl %c\nf 1 2 3\n", i, "ABC"[i % 3]); bytes_put(&m, &b, t, strlen(t)); }
    size_t read = 0;
    const char *why = brought_glb(&m, "a.obj", b.p, b.n, (ProbeFrom){&read, counting}, &glb);
    if (!why) why = probe_read(&m, glb.p, glb.n, &f);
    if (why) hold(false, "a .obj of many parts", why);
    else {
        hold(read == 3, "a .obj of many parts", jot_fmt(&m, "three files beside it are read %zu times", read));
        hold(f.mats.n == 3 && f.mats.p[0].color[3] == 1.f, "a Tr with no number", "what is whole is seen through");
        hold(f.mats.n == 3 && fabsf(f.mats.p[2].color[3] - .75f) < 1e-6f, "a Tr of a quarter", "it is another");
    }
    mem_close(&m);
}
static void refused(void) {
    static const struct { const char *name, *text, *says; } L[] = {
        {"a.obj", "", "empty"},
        {"a.obj", "v 0 0 0\nv 1 0 0\n", "2 points and no face"},
        {"a.obj", "a = Asset(\"SM_A\")\n", "no face"},
        {"a.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 4\n", "line 4"},
        {"a.obj", "v 0 0 0\nv 1 x 0\n", "line 2"},
        {"a.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 -9\n", "line 4"},
        {"a.ply", "solid", "ply"},
        {"a.ply", "ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\nend_header\n0 0 0\n1 0 0\n", NULL},
        {"a.ply", "ply\nformat binary_little_endian 1.0\nelement vertex 4000000000\nproperty float x\nproperty float y\nproperty float z\nelement face 1\nproperty list uchar int vertex_indices\nend_header\n0000", NULL},
        {"a.ply", "ply\nformat ascii 1.0\nelement vertex 1\nproperty float x\nproperty float y\nproperty float z\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\nproperty float s\nproperty float t\nproperty float nx\nproperty float ny\nproperty float nz\nelement face 1\n"
                  "property list uchar int vertex_indices\nend_header\n0 0 0\n0 0 0 0 0 0 0 1\n1 0 0 1 0 0 0 1\n0 1 0 0 1 0 0 1\n3 1 2 3\n", "2 lists of points"},
        {"a.stl", "nothing of the kind", NULL},
        {"a.stl", "solid a\nendsolid a\n", NULL}};
    for (size_t i = 0; i < sizeof L / sizeof *L; i++) {
        Mem m;
        mem_open(&m);
        Bytes out;
        const char *why = brought_glb(&m, L[i].name, (const uint8_t *)L[i].text, strlen(L[i].text), (ProbeFrom){NULL, beside}, &out), *of = jot_fmt(&m, "%s, %zu", L[i].name, i);
        if (!why) hold(false, of, "what cannot be is read"); else hold(*why && (!L[i].says || strstr(why, L[i].says)), of, why);
        mem_close(&m);
    }
    // A point a scanner did not see takes its own faces along, and no more.
    static const char HOLE[] = "v 0 0 0\nv 1 0 0\nv 0 1 0\nv nan 0 0\nf 1 2 3\nf 1 2 4\n", NONE[] = "v 0 0 0\nv 1 0 0\nv inf 1 0\nf 1 2 3\n";
    Mem m;
    mem_open(&m);
    Bytes b = {0}, glb;
    ProbeFile f;
    bytes_put(&m, &b, HOLE, sizeof HOLE - 1);
    const char *why = read_as(&m, "a.obj", &b, &glb, &f);
    hold(!why && f.tris.n == 1, "a point that is no number", why ? why : "not one face of two");
    static const char SCAN[] = "ply\nformat ascii 1.0\nelement vertex 4\nproperty float x\nproperty float y\nproperty float z\nelement face 2\nproperty list uchar int vertex_indices\nend_header\n0 0 0\n1 0 0\n0 1 0\nnan nan nan\n3 0 1 2\n3 1 3 2\n";
    b.n = 0;
    bytes_put(&m, &b, SCAN, sizeof SCAN - 1);
    why = read_as(&m, "a.ply", &b, &glb, &f);
    hold(!why && f.tris.n == 1, "a scan's hole", why ? why : "not one face of two");
    // Letters of one byte each, as older programs write them.
    static const char OLD[] = "o St\xFChle\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    b.n = 0;
    bytes_put(&m, &b, OLD, sizeof OLD - 1);
    why = read_as(&m, "a.obj", &b, &glb, &f);
    hold(!why && !strcmp(AT(f.parts, 0).name, "St\xC3\xBChle"), "a name of old", why ? why : AT(f.parts, 0).name);
    b.n = 0;
    bytes_put(&m, &b, NONE, sizeof NONE - 1);
    why = read_as(&m, "a.obj", &b, &glb, &f);
    hold(why && strstr(why, "NaN"), "no point that is a number", why ? why : "it is read");
    const char *no = brought_no(&m, "x/hut.Blend");
    hold(no && strstr(no, ".glb") && !brought_no(&m, "hut.star") && !brought_no(&m, "hut.obj"), "a .blend", "nothing says what to do with it");
    mem_close(&m);
}

// ---- ours for any program
static void guess(Text name, float color[3], float *metal, float *rough, float *glass) { const bool gold = jot_starts(name, "Gold"); color[0] = 1.f; color[1] = gold ? .77f : 1.f; color[2] = gold ? .3f : 1.f; *metal = gold ? 1.f : 0.f; *rough = .4f; *glass = 0.f; }
static Bytes game(Mem *m) {
    Odd o = {.m = m, .views = "", .acc = "", .by = "relay-art"};
    odd_box(&o);
    const uint8_t wear[8][4] = {{0, 0, 255, 255}};
    const float uv[8][2] = {{0}};
    const size_t color = odd_view(&o, wear, sizeof wear, "");
    odd_acc(&o, jot_fmt(m, "\"bufferView\":%zu,\"componentType\":5121,\"normalized\":true,\"type\":\"VEC4\",\"count\":8", color));
    odd_put(&o, uv, sizeof uv, 5126, "VEC2", 8);
    odd_put(&o, uv, sizeof uv, 5126, "VEC2", 8);
#define BOX(mat) "\"primitives\":[{\"attributes\":{\"POSITION\":0,\"COLOR_0\":2,\"TEXCOORD_0\":3,\"TEXCOORD_1\":4},\"indices\":1,\"material\":" #mat "}]"
    return odd_done(&o, "\"scene\":0,\"scenes\":[{\"nodes\":[0,1,2,3]}],\"nodes\":[{\"mesh\":0,\"name\":\"SM_A\"},{\"mesh\":3,\"name\":\"UCX_SM_A_00\"},{\"mesh\":1,\"name\":\"B\"},{\"mesh\":2,\"name\":\"C\"}],"
                        "\"meshes\":[{" BOX(0) "},{" BOX(1) "},{" BOX(2) "},{\"name\":\"UCX_SM_A_00\",\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}],"
                        "\"materials\":[{\"name\":\"Gold\"},{\"name\":\"Wall\",\"normalTexture\":null,\"extras\":{\"relay_grain\":{\"library\":1}}},{\"name\":\"Coat\",\"extras\":{\"relay\":{\"tint\":true}},\"pbrMetallicRoughness\":{\"baseColorFactor\":[1,1,1,1]}}]");
#undef BOX
}
static Tree *said(Mem *m, const Bytes *b) {
    JsonWrong w;
    const size_t n = (size_t)b->p[12] | (size_t)b->p[13] << 8 | (size_t)b->p[14] << 16;
    return jot_read(m, (Text){(const char *)b->p + 20, n}, &w);
}
static void abroad(void) {
    Mem m;
    mem_open(&m);
    const Bytes b = game(&m);
    const AbroadSheet sheet = {.material = "T_Wall", .metres = 2., .pic = {[ABROAD_COLOR] = {DOT, sizeof DOT}, [ABROAD_NORMAL] = {DOT, sizeof DOT}}};
    Bytes out;
    const char *why = abroad_glb(&m, b.p, b.n, &sheet, 1, guess, &out);
    if (why) { hold(false, "abroad", why); mem_close(&m); return; }
    const Tree *t = said(&m, &out), *mats = jot_get(t, "materials"), *meshes = jot_get(t, "meshes");
    const Text all = {(const char *)out.p + 20, out.n - 20};
    hold(jot_get(t, "nodes")->n == 3 && meshes->n == 3 && jot_find(all, "UCX_") == SIZE_MAX, "abroad", "its hull still stands in it");
    hold(jot_find((Text){all.p, all.n < 4000 ? all.n : 4000}, "null") == SIZE_MAX, "abroad", "it says null, which is no glTF");
    const Tree *gold = jot_at(mats, 0), *wall = jot_at(mats, 1), *pbr = jot_get(gold, "pbrMetallicRoughness");
    double x = 0.;
    hold(jot_f64(jot_at(jot_get(pbr, "baseColorFactor"), 1), &x) && fabs(x - .77) < .01 && jot_f64(jot_get(pbr, "metallicFactor"), &x) && x == 1., "abroad", "gold is a name and no more");
    const Tree *color = jot_get(jot_get(wall, "pbrMetallicRoughness"), "baseColorTexture"), *moved = jot_get(jot_get(color, "extensions"), "KHR_texture_transform");
    hold(jot_get(t, "images")->n >= 1 && color->kind == JSON_OBJECT && jot_get(wall, "normalTexture")->kind == JSON_OBJECT, "abroad", "the pictures beside it are not in it");
    hold(jot_f64(jot_at(jot_get(moved, "scale"), 0), &x) && fabs(x - .5) < 1e-6 && jot_f64(jot_at(jot_get(moved, "offset"), 1), &x) && fabs(x - .5) < 1e-6, "abroad", "a tile of two metres does not go over two");
    hold(jot_is(jot_at(jot_get(t, "extensionsUsed"), 0), "KHR_texture_transform"), "abroad", "it does not say what it uses");
    hold(jot_none(jot_get(wall, "extras")), "abroad", "grain of a library nobody has is asked for");
    for (size_t i = 0; i < 3; i++) {
        const Tree *a = jot_get(jot_at(jot_get(jot_at(meshes, i), "primitives"), 0), "attributes");
        hold(jot_none(jot_get(a, "COLOR_0")) == (i != 2), "abroad", i == 2 ? "a dye is lost" : "wear shows as a colour");
        hold(!jot_none(jot_get(a, "TEXCOORD_0")) && jot_none(jot_get(a, "TEXCOORD_1")), "abroad", "UVs that nothing uses are in it");
    }
    ProbeFile f;
    why = probe_read(&m, out.p, out.n, &f);
    hold(!why && f.tris.n == 36 && fabsf(odd_seen(f.at.p, f.tris.p, f.tris.n).volume - 18.f) < 1e-3f && !f.hulls.n, "abroad", why ? why : "its three boxes are not what they were");
    // Asked again, nothing is left to be done.
    Bytes twice;
    hold(!abroad_glb(&m, out.p, out.n, &sheet, 1, guess, &twice), "abroad", "it is refused the second time");
    // Its pictures lie elsewhere among its numbers, and that is all.
    hold(twice.n == out.n && jot_same(jot_get(said(&m, &twice), "materials"), mats) && jot_same(jot_get(said(&m, &twice), "meshes"), meshes), "abroad", "it is another the second time");
    mem_close(&m);
}

/// A point on eight bones hangs on the first four, and as firmly.
static void bones(void) {
    Mem m;
    mem_open(&m);
    Odd o = {.m = &m, .views = "", .acc = "", .by = "relay-art"};
    odd_box(&o);
    uint16_t on[8][4] = {{0}};
    float held[8][4], rest[8][4];
    for (int i = 0; i < 8; i++) for (int k = 0; k < 4; k++) { on[i][k] = (uint16_t)(k % 2); held[i][k] = i ? .2f : .25f; rest[i][k] = i ? .05f : 0.f; }
    const float still[2][16] = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    odd_put(&o, on, sizeof on, 5123, "VEC4", 8);
    odd_put(&o, held, sizeof held, 5126, "VEC4", 8);
    odd_put(&o, rest, sizeof rest, 5126, "VEC4", 8);
    odd_put(&o, still, sizeof still, 5126, "MAT4", 2);
    const Bytes b = odd_done(&o, "\"scene\":0,\"scenes\":[{\"nodes\":[0,1]}],\"nodes\":[{\"mesh\":0,\"skin\":0},{\"name\":\"root\",\"children\":[2]},{\"name\":\"tip\"}],\"skins\":[{\"joints\":[1,2],\"inverseBindMatrices\":5}],"
                                 "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"JOINTS_0\":2,\"WEIGHTS_0\":3,\"JOINTS_1\":2,\"WEIGHTS_1\":4},\"indices\":1}]}]");
    Bytes out;
    const char *why = abroad_glb(&m, b.p, b.n, NULL, 0, guess, &out);
    if (why) { hold(false, "bones", why); mem_close(&m); return; }
    const Tree *t = said(&m, &out), *a = jot_get(jot_at(jot_get(jot_at(jot_get(t, "meshes"), 0), "primitives"), 0), "attributes");
    uint64_t at = 0, view = 0, from = 0;
    hold(jot_none(jot_get(a, "JOINTS_1")) && jot_none(jot_get(a, "WEIGHTS_1")) && jot_u64(jot_get(a, "WEIGHTS_0"), &at), "bones", "more than four");
    hold(jot_get(t, "accessors")->n == 5 && jot_u64(jot_get(jot_at(jot_get(t, "accessors"), at), "bufferView"), &view), "bones", "what nothing names is still in it");
    jot_u64(jot_get(jot_at(jot_get(t, "bufferViews"), view), "byteOffset"), &from);
    const size_t text = (size_t)out.p[12] | (size_t)out.p[13] << 8;
    float w[8][4];
    hold(28 + text + from + sizeof w <= out.n, "bones", "it is cut short");
    memcpy(w, SPAN(out, 28 + text + from, sizeof w), sizeof w);
    for (int i = 0; i < 8; i++) hold(fabsf(w[i][0] + w[i][1] + w[i][2] + w[i][3] - 1.f) < 1e-5f, "bones", "a point is not held whole");
    ProbeFile f;
    why = probe_read(&m, out.p, out.n, &f);
    hold(!why && f.bones == 2, "bones", why ? why : "its bones are gone");
    // Of one face alone: its holds are made anew twice over, and what was made on the way is not carried about.
    static const uint16_t FACE[3] = {0, 1, 2};
    odd_put(&o, FACE, sizeof FACE, 5123, "SCALAR", 3);
    const Bytes two = odd_done(&o, "\"scene\":0,\"scenes\":[{\"nodes\":[0,1]}],\"nodes\":[{\"mesh\":0,\"skin\":0},{\"name\":\"root\",\"children\":[2]},{\"name\":\"tip\"}],\"skins\":[{\"joints\":[1,2],\"inverseBindMatrices\":5}],"
                                   "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"JOINTS_0\":2,\"WEIGHTS_0\":3,\"JOINTS_1\":2,\"WEIGHTS_1\":4},\"indices\":6}]}]");
    why = abroad_glb(&m, two.p, two.n, NULL, 0, guess, &out);
    const Tree *less = why ? jot_null(&m) : said(&m, &out);
    hold(!why && jot_get(less, "bufferViews")->n == jot_get(less, "accessors")->n, "bones", why ? why : "what was made on the way is still in it");
    mem_close(&m);
}
/// The numbers of a list of a .glb, as they lie in it.
static const float *floats_of(const Bytes *b, const Tree *t, uint64_t at, size_t numbers, uint64_t *count) {
    uint64_t view = 0, from = 0;
    const Tree *a = jot_at(jot_get(t, "accessors"), at);
    const size_t text = (size_t)b->p[12] | (size_t)b->p[13] << 8;
    if (!jot_u64(jot_get(a, "count"), count) || !jot_u64(jot_get(a, "bufferView"), &view)) return NULL;
    jot_u64(jot_get(jot_at(jot_get(t, "bufferViews"), view), "byteOffset"), &from);
    return (const float *)(const void *)(28 + text + from + *count * numbers * 4 <= b->n ? b->p + 28 + text + from : NULL);
}
/// A box, a coat of twelve skins, a card with a face each way and an ink line, all of one list of points: each with its own, four skins, faces apart, no ink.
static void parts(void) {
    enum { COATS = 12, POINTS = 8 + COATS * 3 + 8 };
    Mem m;
    mem_open(&m);
    Odd o = {.m = &m, .views = "", .acc = "", .by = "relay-art"};
    float at[POINTS][3];
    uint8_t tone[POINTS][4];
    uint16_t coat[COATS * 3], ink[3] = {0, 1, 2};
    static const uint16_t CARD[12] = {44, 45, 46, 44, 46, 47, 48, 50, 49, 48, 51, 50};
    memset(tone, 200, sizeof tone);
    odd_places(at);
    for (size_t i = 0; i < COATS * 3; i++) { coat[i] = (uint16_t)(8 + i); at[8 + i][0] = i % 3 == 1 ? 1.f : 0.f; at[8 + i][1] = i % 3 == 2 ? 1.f : 0.f; at[8 + i][2] = 5.f + (float)(i / 3); }
    for (size_t i = 0; i < 8; i++) { at[44 + i][0] = i % 4 == 1 || i % 4 == 2 ? 4.f : 0.f; at[44 + i][1] = i % 4 >= 2 ? 4.f : 0.f; at[44 + i][2] = -9.f; }
    odd_put(&o, at, sizeof at, 5126, "VEC3", POINTS);                                                                         // 0
    odd_put(&o, ODD_CORNERS, sizeof ODD_CORNERS, 5123, "SCALAR", 36);                                                         // 1
    odd_put(&o, coat, sizeof coat, 5123, "SCALAR", COATS * 3);                                                                // 2
    odd_put(&o, CARD, sizeof CARD, 5123, "SCALAR", 12);                                                                       // 3
    odd_put(&o, ink, sizeof ink, 5123, "SCALAR", 3);                                                                          // 4
    odd_acc(&o, jot_fmt(&m, "\"bufferView\":%zu,\"componentType\":5121,\"normalized\":true,\"type\":\"VEC4\",\"count\":%d", odd_view(&o, tone, sizeof tone, ""), POINTS));      // 5
    const uint16_t which[2] = {3, 43};
    const float by[2][3] = {{0, .5f, 0}, {0, 0, .25f}};
    const size_t w = odd_view(&o, which, sizeof which, ""), v = odd_view(&o, by, sizeof by, "");
    odd_acc(&o, jot_fmt(&m, "\"componentType\":5126,\"type\":\"VEC3\",\"count\":%d,\"min\":[0,0,0],\"max\":[0,0.5,0.25],\"sparse\":{\"count\":2,\"indices\":{\"bufferView\":%zu,\"componentType\":5123},\"values\":{\"bufferView\":%zu}}", POINTS, w, v));   // 6
    const Bytes b = odd_done(&o, "\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":["
                                 "{\"attributes\":{\"POSITION\":0},\"indices\":4,\"material\":0,\"targets\":[{\"POSITION\":6}]},{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":1,\"targets\":[{\"POSITION\":6}]},"
                                 "{\"attributes\":{\"POSITION\":0,\"COLOR_0\":5},\"indices\":2,\"material\":2,\"targets\":[{\"POSITION\":6}]},{\"attributes\":{\"POSITION\":0},\"indices\":3,\"material\":3,\"targets\":[{\"POSITION\":6}]}]}],"
                                 "\"materials\":[{\"name\":\"M_Ink\",\"extras\":{\"relay\":{\"ink\":true}}},{\"name\":\"Gold\"},{\"name\":\"Pelt\",\"extras\":{\"relay\":{\"fur\":{\"layers\":12}}}},{\"name\":\"Card\"}]");
    Bytes out, twice;
    const char *why = abroad_glb(&m, b.p, b.n, NULL, 0, guess, &out);
    if (why) { hold(false, "parts", why); mem_close(&m); return; }
    const Tree *t = said(&m, &out), *l = jot_get(jot_at(jot_get(t, "meshes"), 0), "primitives"), *mats = jot_get(t, "materials");
    hold(l->n == 3 && mats->n == 3 && jot_is(jot_get(jot_at(mats, 0), "name"), "Gold"), "parts", "a line of ink is black all over where both sides are drawn");
    static const uint64_t MANY[] = {8, 12, 8}, MOVED[] = {1, 1, 1};     // where none does, one that stays: a list without numbers is legal, and assimp stops at it
    for (size_t i = 0; i < 3 && l->n == 3; i++) {
        const Tree *p = jot_at(l, i), *few;
        uint64_t k = 0, n = 0, mat = 9;
        jot_u64(jot_get(jot_get(p, "attributes"), "POSITION"), &k);
        const float *x = floats_of(&out, t, k, 3, &n);
        hold(x && n == MANY[i] && jot_u64(jot_get(p, "material"), &mat) && mat == i, "parts", jot_fmt(&m, "part %zu has %d points", i, (int)n));
        if (!x || n != MANY[i]) continue;
        float z[12][3];
        memcpy(z, x, n * 12);
        if (i == 1) for (size_t q = 0; q < 4; q++) hold(z[q * 3][2] == 5.f + (float)(1 + 3 * q), "parts", "of twelve skins not the second, fifth, eighth and eleventh");
        if (i == 2) hold(z[0][2] > -9.f && z[4][2] < -9.f && z[0][2] - z[4][2] < .01f, "parts", "the two faces of a card are in one place");
        jot_u64(jot_get(jot_at(jot_get(p, "targets"), 0), "POSITION"), &k);
        const Tree *move = jot_at(jot_get(t, "accessors"), k);
        few = jot_get(move, "sparse");
        n = 0;
        jot_u64(jot_get(few, "count"), &n);
        uint64_t all = 0;
        hold(n == MOVED[i] && jot_u64(jot_get(move, "count"), &all) && all == MANY[i], "parts", jot_fmt(&m, "a shape of part %zu moves %d of %d", i, (int)n, (int)all));
        double most = 9.;
        hold(jot_f64(jot_at(jot_get(move, "max"), 1), &most) && most == (i ? 0. : .5), "parts", "a shape tells a wrong most");
    }
    ProbeFile f;
    why = probe_read(&m, out.p, out.n, &f);
    hold(!why && f.tris.n == 12 + 4 + 4, "parts", why ? why : "some of its faces are gone");
    why = abroad_glb(&m, out.p, out.n, NULL, 0, guess, &twice);
    hold(!why && twice.n == out.n && !memcmp(twice.p, out.p, out.n), "parts", why ? why : "it is another the second time");
    mem_close(&m);
}
// ---- an .fbx as Blender writes one, in words
static void fbx(void) {
    static const char HEAD[] = "; FBX 7.4.0 project file\nFBXHeaderExtension: {\n FBXVersion: 7400\n}\nObjects: {\n"
        " Geometry: 1, \"Geometry::a\", \"Mesh\" {\n  Vertices: *9 {\n   a: 0,0,0,100,0,0,0,0,100\n  }\n  PolygonVertexIndex: *3 {\n   a: 0,1,-3\n  }\n"
        "  LayerElementUV: 0 {\n   Name: \"UV\"\n   MappingInformationType: \"ByPolygonVertex\"\n   ReferenceInformationType: \"Direct\"\n   UV: *6 {\n    a: 0,0,1,0,0,1\n   }\n  }\n"
        "  LayerElementMaterial: 0 {\n   MappingInformationType: \"AllSame\"\n   ReferenceInformationType: \"IndexToDirect\"\n   Materials: *1 {\n    a: 0\n   }\n  }\n"
        "  Layer: 0 {\n   LayerElement: {\n    Type: \"LayerElementUV\"\n    TypedIndex: 0\n   }\n   LayerElement: {\n    Type: \"LayerElementMaterial\"\n    TypedIndex: 0\n   }\n  }\n }\n"
        " Model: 2, \"Model::a\", \"Mesh\" {\n }\n Material: 3, \"Material::Sign\", \"\" {\n  ShadingModel: \"phong\"\n  Properties70: {\n   P: \"DiffuseColor\", \"Color\", \"\", \"A\",0.8,0.1,0.1\n  }\n }\n"
        " Texture: 4, \"Texture::sign\", \"\" {\n  FileName: \"/art/sign.png\"\n  RelativeFilename: \"sign.png\"\n }\n Video: 5, \"Video::sign\", \"Clip\" {\n  Type: \"Clip\"\n  FileName: \"/art/sign.png\"\n  RelativeFilename: \"sign.png\"\n",
        TAIL[] = " }\n}\nConnections: {\n C: \"OO\",2,0\n C: \"OO\",1,2\n C: \"OO\",3,2\n C: \"OP\",4,3, \"DiffuseColor\"\n C: \"OO\",5,4\n}\n",
        LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (int in = 0; in < 2; in++) {
        Mem m;
        mem_open(&m);
        Bytes b = {0};
        bytes_put(&m, &b, HEAD, sizeof HEAD - 1);
        if (in) {
            bytes_put(&m, &b, "  Content: , \"", 14);
            for (size_t i = 0; i < sizeof DOT / 3 * 3; i += 3) { const uint32_t x = (uint32_t)DOT[i] << 16 | (uint32_t)DOT[i + 1] << 8 | DOT[i + 2]; for (int k = 18; k >= 0; k -= 6) PUSH(&m, b, (uint8_t)LETTERS[x >> k & 63]); }
            bytes_put(&m, &b, "\"\n", 2);
        }
        bytes_put(&m, &b, TAIL, sizeof TAIL - 1);
        Figure f = {0};
        const char *why = NULL, *of = in ? "a picture in an .fbx" : "a picture beside an .fbx";
        if (!fig_fbx(&m, b.p, b.n, "a", 1, &f, &why)) { hold(false, of, why); mem_close(&m); continue; }
        Text all = {"", 0};
        for (size_t i = 0; i < f.notes.n; i++) all = jot_t(jot_fmt(&m, "%.*s%s", TREE_T(all), AT(f.notes, i)));
        if (in) hold(f.look.images.n == 1 && AT(f.look.images, 0).bytes.n == sizeof DOT / 3 * 3 && !memcmp(AT(f.look.images, 0).bytes.p, DOT, 60) && f.look.textures.n == 1 && f.look.materials.n && json_get(json_get(&AT(f.look.materials, 0), "pbrMetallicRoughness"), "baseColorTexture")->kind == JSON_OBJECT && !all.n, of, "is not worn");
        else hold(!f.look.images.n && jot_find(all, "Path Mode Copy") != SIZE_MAX, of, "nothing says how it comes along");
        mem_close(&m);
    }
}
/// What others wrote, and all the ways a .glb may say one thing: its shape is what it was. Where that is refused it was so before.
static void odd(void) {
    for (size_t i = 0; i < ODD_MANY; i++) {
        Mem m;
        mem_open(&m);
        OddWant want;
        ProbeFile f;
        Bytes b = odd_file(&m, i, &want), out;
        // Packed numbers and copies are in no file that comes to it: what is packed is packed after it.
        const char *why = probe_plain(&m, &b, false);
        if (!why) why = abroad_glb(&m, b.p, b.n, NULL, 0, guess, &out);
        if (!why) why = probe_read(&m, out.p, out.n, &f);
        if (why) hold(want.why != NULL, want.name, why);
        else { const OddWant is = odd_seen(f.at.p, f.tris.p, f.tris.n); hold(!want.why && odd_same(&is, &want), want.name, odd_said(&m, &is)); }
        mem_close(&m);
    }
}

static void colors(void) {
    static const char *const BY[] = {"assimp", "relay-art"};
    for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) {
        Mem m;
        mem_open(&m);
        Odd o = {.m = &m, .views = "", .acc = "", .by = BY[i]};
        odd_box(&o);
        const float red[8][4] = {{1.f, 0.f, 0.f, 1.f}, {1.f, 0.f, 0.f, 1.f}};
        odd_put(&o, red, sizeof red, 5126, "VEC4", 8);
        Bytes b = odd_done(&o, jot_fmt(&m, "\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"COLOR_0\":2},\"indices\":1%s}]}]%s", k ? ",\"material\":0" : "", k ? ",\"materials\":[{\"name\":\"Wood\"}]" : ""));
        const char *why = probe_plain(&m, &b, false), *of = jot_fmt(&m, "%s's, %s", BY[i], k ? "a name" : "no material");
        const Tree *mat = why ? jot_null(&m) : jot_at(jot_get(said(&m, &b), "materials"), 0);
        hold(!why && jot_none(jot_get(mat, "pbrMetallicRoughness")) == (bool)i, of, why ? why : i ? "one of ours was changed" : "its material still says nothing, and is guessed by its name");
        mem_close(&m);
    }
}

// ---- bytes wrong
static void spoilt(size_t n, uint32_t seed) {
    static const char *const WORDS[] = {"-1", "4294967295", "1e300", "nan", "\n", " ", "/", "9", "0", "list uchar int ", "vertex", "property ", "f ", "v ", "null", "[]", "{}", "\\\n"};
    size_t read = 0;
    for (size_t i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const int which = (int)(next(&seed) % (FORMS + 1));
        const Bytes was = which < FORMS ? form(&m, which) : game(&m);
        Bytes b = {0};
        bytes_put(&m, &b, was.p, was.n);
        for (size_t k = next(&seed) % 4 + 1; k--;) {
            const size_t at = next(&seed) % b.n;
            if (next(&seed) % 3) b.p[at] = (uint8_t)next(&seed);
            else { const char *w = WORDS[next(&seed) % (sizeof WORDS / sizeof *WORDS)]; for (size_t c = 0; w[c] && at + c < b.n; c++) b.p[at + c] = (uint8_t)w[c]; }
        }
        if (!(next(&seed) % 5)) b.n = next(&seed) % b.n + 1;
        Bytes out;
        ProbeFile f;
        const AbroadSheet sheet = {.material = "Wall", .metres = 1., .pic = {[ABROAD_COLOR] = {DOT, sizeof DOT}}};
        const char *why = which < FORMS ? read_as(&m, FORM[which], &b, &out, &f) : abroad_glb(&m, b.p, b.n, &sheet, 1, guess, &out);
        hold(!why || *why, which < FORMS ? FORM[which] : "a game's", "refused without a reason");
        if (!why && which < FORMS) for (size_t t = 0; t < f.tris.n; t++) for (int k = 0; k < 3; k++) hold(f.tris.p[t].v[k] < f.at.n, FORM[which], "a corner at no point");
        read += !why;
        mem_close(&m);
    }
    printf("%zu of %zu read\n", read, n);
}
static void *racer(void *of) { (void)of; forms(); abroad(); bones(); parts(); fbx(); refused(); return NULL; }
int main(int argc, char **argv) {
    const char *w = argc > 1 ? argv[1] : "";
    const size_t n = argc > 2 ? strtoul(argv[2], NULL, 10) : 100;
    if (!strcmp(w, "forms")) forms();
    else if (!strcmp(w, "refused")) refused();
    else if (!strcmp(w, "beside")) beside_it();
    else if (!strcmp(w, "fbx")) fbx();
    else if (!strcmp(w, "abroad")) { abroad(); bones(); parts(); }
    else if (!strcmp(w, "colors")) colors();
    else if (!strcmp(w, "odd")) odd();
    else if (!strcmp(w, "spoilt")) spoilt(n, 7);
    else if (!strcmp(w, "race")) {
        pthread_t t[16];
        for (size_t i = 0; i < n && i < 16; i++) pthread_create(&t[i], NULL, racer, NULL);
        for (size_t i = 0; i < n && i < 16; i++) pthread_join(t[i], NULL);
    } else { printf("test forms|refused|beside|abroad|colors|fbx|odd|spoilt <n>|race <n>\n"); return 2; }
    if (!bad) printf("others %s: ok\n", w);
    return bad != 0;
}
