// A model from anywhere made ready for a game, with no program round it (check.sh): files with one thing wrong each, in which that has to be found and nothing else; what is made of them,
// which has to lack nothing, have the form and the UVs it had, and leave its openings open; and files with some bytes wrong.
//   test planted        each fault, and the sound ones; what is made of each is looked at again
//   test kept           what is made has the same skin, the same first UVs, the same on one thread and on four; places, sizes and turns as they were asked for
//   test hulls          pieces lie within what they may, shut no door, and hold what they should
//   test spoilt <n>     n files with bytes wrong: refused with a reason, or made
//   test race <n>       the same on n threads
// run: planted
// run: kept
// run: hulls
// run: spoilt 400
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include "file/png.h"
#include "probe/pack.h"
#include "ready/ready.h"

static unsigned bad;
static void hold(bool is, const char *what, const char *more) { if (!is) { bad++; printf("BAD  %s: %s\n", what, more); } }
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }

// ---- a file as somebody else's program writes it
typedef enum { NONE, OVER, OWN, WIDE } Lie;                                 // of UVs: none, each side all of the picture, each side a place of its own, beyond the square
typedef struct { const char *name; float lo[3], hi[3]; int mat; Lie uv, uv1; const char *node; } Part;
typedef struct { const char *mats, *more; uint32_t side; int pics; bool flat_ways; const char *generator; } Rest;       // side: of its pictures; `more`: nodes beside the others
static size_t view(Mem *m, Bytes *bin, Bytes *views, const void *p, size_t n, size_t *many) {
    while (bin->n % 4) PUSH(m, *bin, 0);
    const char *t = jot_fmt(m, "%s{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu}", *many ? "," : "", bin->n, n);
    bytes_put(m, views, t, strlen(t));
    bytes_put(m, bin, p, n);
    return (*many)++;
}
static const char *numbers(Mem *m, Bytes *bin, Bytes *views, Bytes *says, size_t *n_views, size_t *n_says, Floats l, size_t each, size_t *is) {
    const size_t v = view(m, bin, views, l.p, l.n * 4, n_views);
    const char *t = jot_fmt(m, "%s{\"bufferView\":%zu,\"componentType\":5126,\"count\":%zu,\"type\":\"VEC%zu\"}", *n_says ? "," : "", v, l.n / each, each);
    bytes_put(m, says, t, strlen(t));
    *is = (*n_says)++;
    return t;
}
/// Boxes, each a mesh of its own node; `z_up`: their numbers are written as they are, as one who forgets to turn them does.
static Bytes file_of(Mem *m, const Part *of, size_t n, const Rest *rest) {
    Bytes bin = {0}, views = {0}, says = {0}, meshes = {0}, nodes = {0}, top = {0}, images = {0}, textures = {0}, json = {0}, out;
    size_t n_views = 0, n_says = 0;
    for (size_t i = 0; i < n; i++) {
        Floats at = {0}, way = {0}, uv[2] = {{0}};
        for (int s = 0; s < 6; s++) for (int k = 0; k < 6; k++) {
            static const int A[2][6] = {{0, 1, 1, 0, 1, 0}, {0, 0, 1, 0, 1, 1}};
            const int a = s / 2, b = (a + 1) % 3, c = (a + 2) % 3, q = s % 2 ? k : 5 - k;
            float p[3], w[3] = {0.f};
            p[a] = s % 2 ? of[i].hi[a] : of[i].lo[a];
            p[b] = A[0][q] ? of[i].hi[b] : of[i].lo[b];
            p[c] = A[1][q] ? of[i].hi[c] : of[i].lo[c];
            w[a] = s % 2 ? 1.f : -1.f;
            const float P[3] = {p[0], p[2], -p[1]}, W[3] = {w[0], w[2], -w[1]};
            for (int x = 0; x < 3; x++) { PUSH(m, at, P[x]); PUSH(m, way, W[x]); }
            for (int e = 0; e < 2; e++) {
                const Lie lie = e ? of[i].uv1 : of[i].uv;
                const size_t cell = i * 6 + (size_t)s, across = (size_t)ceil(sqrt((double)n * 6.));
                float u = (float)A[0][q], v = (float)A[1][q];
                if (lie == NONE) continue;
                if (lie == OWN) { u = ((float)(cell % across) + .06f + .88f * u) / (float)across; v = ((float)(cell / across) + .06f + .88f * v) / (float)across; }
                if (lie == WIDE) { u *= 3.f; v *= 3.f; }
                PUSH(m, uv[e], u); PUSH(m, uv[e], v);
            }
        }
        size_t a, b, c;
        (void)numbers(m, &bin, &views, &says, &n_views, &n_says, at, 3, &a);
        (void)numbers(m, &bin, &views, &says, &n_views, &n_says, way, 3, &b);
        const char *t = jot_fmt(m, "%s{\"name\":\"%s\",\"primitives\":[{\"attributes\":{\"POSITION\":%zu,\"NORMAL\":%zu", i ? "," : "", of[i].name, a, b);
        for (int e = 0; e < 2; e++) if (uv[e].n) { (void)numbers(m, &bin, &views, &says, &n_views, &n_says, uv[e], 2, &c); t = jot_fmt(m, "%s,\"TEXCOORD_%d\":%zu", t, e, c); }
        t = jot_fmt(m, of[i].mat >= 0 ? "%s},\"material\":%d}]}" : "%s}}]}", t, of[i].mat);
        bytes_put(m, &meshes, t, strlen(t));
        t = jot_fmt(m, "%s{\"name\":\"%s\",\"mesh\":%zu%s}", i ? "," : "", of[i].name, i, of[i].node ? of[i].node : "");
        bytes_put(m, &nodes, t, strlen(t));
        t = jot_fmt(m, "%s%zu", i ? "," : "", i);
        bytes_put(m, &top, t, strlen(t));
    }
    for (int i = 0; i < rest->pics; i++) {
        Bytes px = {0}, png = {0};
        Wrong no = {{0}};
        uint32_t seed = (uint32_t)i;
        const bool one = rest->flat_ways && i == 1;
        for (size_t k = 0; k < (size_t)rest->side * rest->side; k++) for (int c = 0; c < 3; c++) PUSH(m, px, one ? (uint8_t)(c == 2 ? 255 : 128) : (uint8_t)(90 + next(&seed) % 90));
        if (!png_write(m, &(PngAsk){.wide = rest->side, .high = rest->side, .kind = PNG_RGB, .bits = 8, .how = PNG_QUICK}, px.p, px.n, &png, &no)) give_up("a PNG of a test");
        const char *t = jot_fmt(m, "%s{\"name\":\"T_%c\",\"mimeType\":\"image/png\",\"bufferView\":%zu}", i ? "," : "", 'A' + i, view(m, &bin, &views, png.p, png.n, &n_views));
        bytes_put(m, &images, t, strlen(t));
        t = jot_fmt(m, "%s{\"source\":%d}", i ? "," : "", i);
        bytes_put(m, &textures, t, strlen(t));
    }
    PUSH(m, views, 0); PUSH(m, says, 0); PUSH(m, meshes, 0); PUSH(m, nodes, 0); PUSH(m, top, 0); PUSH(m, images, 0); PUSH(m, textures, 0);
    const char *j = jot_fmt(m, "{\"asset\":{\"version\":\"2.0\",\"generator\":\"%s\"},\"scene\":0,\"scenes\":[{\"nodes\":[%s%s]}],\"nodes\":[%s%s],\"meshes\":[%s],\"materials\":[%s],\"images\":[%s],\"textures\":[%s],\"accessors\":[%s],\"bufferViews\":[%s],\"buffers\":[{\"byteLength\":%zu}]}",
        rest->generator ? rest->generator : "somebody 1.0", (const char *)top.p, rest->more ? jot_fmt(m, ",%zu", n) : "", (const char *)nodes.p, rest->more ? rest->more : "", (const char *)meshes.p, rest->mats ? rest->mats : "", (const char *)images.p, (const char *)textures.p, (const char *)says.p, (const char *)views.p, bin.n);
    bytes_put(m, &json, j, strlen(j));
    JsonWrong w;
    Tree *doc = jot_read(m, (Text){(const char *)json.p, json.n}, &w);
    if (!doc) give_up("the JSON of a test");
    if (probe_bound(m, doc, &bin, &out)) give_up("a file of a test");
    return out;
}
static ReadyAsk asked(void) { return (ReadyAsk){.stem = "thing", .collision = -1, .light = -1, .names = -1, .pictures = -1, .one = -1, .only = SIZE_MAX, .threads = 4, .write = true}; }
static const char *made(Mem *m, Bytes b, const ReadyAsk *ask, Bytes *out, ReadyTold *t) { const char *why = probe_plain(m, &b, false); return why ? why : ready_made(m, b.p, b.n, ask, out, t); }
/// The checks that found something, each once, in the order of their letters.
static const char *found(Mem *m, const ReadyTold *t) {
    static const char *const ALL[] = {"axes", "collision", "light", "materials", "names", "parts", "pictures", "pivot", "size", "sockets", "triangles"};
    const char *o = "";
    for (size_t k = 0; k < sizeof ALL / sizeof *ALL; k++) for (size_t i = 0; i < t->finds.n; i++) if (!strcmp(t->finds.p[i].check, ALL[k])) { o = jot_fmt(m, "%s%s%s", o, *o ? " " : "", ALL[k]); break; }
    return o;
}

#define WOOD "{\"name\":\"Wood\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0},\"metallicFactor\":0}}"
#define CRATE(name) {name, {-.5f, -.5f, 0.f}, {.5f, .5f, 1.f}, 0, OVER, OWN, NULL}
#define HULL(name) {name, {-.5f, -.5f, 0.f}, {.5f, .5f, 1.f}, -1, NONE, NONE, NULL}
typedef struct { const char *what, *finds; Part of[8]; Rest rest; } Case;
static const Case CASES[] = {
    {"a sound one", "", {CRATE("SM_Crate"), HULL("UCX_SM_Crate_00")}, {.mats = WOOD, .pics = 1, .side = 64}},
    {"one whose first UVs do for light", "", {{"SM_Crate", {-.5f, -.5f, 0.f}, {.5f, .5f, 1.f}, 0, OWN, NONE, NULL}, HULL("UCX_SM_Crate_00")}, {.mats = WOOD, .pics = 1, .side = 64}},
    {"nothing to bump into", "collision", {CRATE("SM_Crate")}, {.mats = WOOD, .pics = 1, .side = 64}},
    {"a hull of another's name", "collision", {CRATE("SM_Crate"), HULL("UCX_Box_00")}, {.mats = WOOD, .pics = 1, .side = 64}},
    {"no UVs for light", "light", {{"SM_Crate", {-.5f, -.5f, 0.f}, {.5f, .5f, 1.f}, 0, OVER, NONE, NULL}, HULL("UCX_SM_Crate_00")}, {.mats = WOOD, .pics = 1, .side = 64}},
    {"a second set beyond the square", "light", {{"SM_Crate", {-.5f, -.5f, 0.f}, {.5f, .5f, 1.f}, 0, OVER, WIDE, NULL}, HULL("UCX_SM_Crate_00")}, {.mats = WOOD, .pics = 1, .side = 64}},
    {"a pivot far away", "collision pivot", {{"SM_Crate", {7.5f, -.5f, 0.f}, {8.5f, .5f, 1.f}, 0, OVER, OWN, NULL}}, {.mats = WOOD, .pics = 1, .side = 64}},
    {"half in the ground", "collision pivot", {{"SM_Crate", {-.5f, -.5f, -.41f}, {.5f, .5f, .41f}, 0, OVER, OWN, NULL}}, {.mats = WOOD, .pics = 1, .side = 64}},
    {"centimetres", "collision size", {{"SM_Crate", {-.5f, -.5f, 0.f}, {.5f, .5f, 1.f}, 0, OVER, OWN, ",\"scale\":[100,100,100]"}}, {.mats = WOOD, .pics = 1, .side = 64}},
    {"no names", "collision names", {CRATE("Cube.001")}, {.mats = "{\"name\":\"Material.002\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0},\"metallicFactor\":0}}", .pics = 1, .side = 64}},
    {"a picture that says nothing", "pictures", {CRATE("SM_Crate"), HULL("UCX_SM_Crate_00")}, {.mats = "{\"name\":\"Wood\",\"normalTexture\":{\"index\":1},\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0},\"metallicFactor\":0}}", .pics = 2, .side = 64, .flat_ways = true}},
    {"sides that do not halve", "pictures", {CRATE("SM_Crate"), HULL("UCX_SM_Crate_00")}, {.mats = WOOD, .pics = 1, .side = 100}},
    {"shade apart", "pictures", {CRATE("SM_Crate"), HULL("UCX_SM_Crate_00")}, {.mats = "{\"name\":\"Wood\",\"occlusionTexture\":{\"index\":1},\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0},\"metallicRoughnessTexture\":{\"index\":2}}}", .pics = 3, .side = 64}},
    {"one material twice", "materials", {{"SM_Crate", {-.5f, -.5f, 0.f}, {.5f, .5f, .5f}, 0, OVER, OWN, NULL}, {"Lid", {-.5f, -.5f, .5f}, {.5f, .5f, 1.f}, 1, OVER, OWN, NULL}, HULL("UCX_SM_Crate_00")}, {.mats = WOOD ",{\"name\":\"Wood.001\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0},\"metallicFactor\":0}}", .pics = 1, .side = 64}},
    {"an empty node that marks a place", "sockets", {CRATE("SM_Crate"), HULL("UCX_SM_Crate_00")}, {.mats = WOOD, .pics = 1, .side = 64, .more = ",{\"name\":\"Muzzle\",\"translation\":[0,1,0.2]}"}},
    {"a socket as it should be", "", {CRATE("SM_Crate"), HULL("UCX_SM_Crate_00")}, {.mats = WOOD, .pics = 1, .side = 64, .more = ",{\"name\":\"SOCKET_Muzzle\",\"translation\":[0,1,0.2]}"}},
    {"a kit", "collision parts", {CRATE("SM_Crate"), {"SM_Post", {3.f, 0.f, 0.f}, {3.2f, .2f, 2.f}, 0, OVER, OWN, NULL}}, {.mats = WOOD, .pics = 1, .side = 64}},
    {"a door that is shut", "collision light", {{"SM_Door", {-2.f, -.1f, 0.f}, {-.5f, .1f, 2.8f}, 0, OVER, NONE, NULL}, {"b", {.5f, -.1f, 0.f}, {2.f, .1f, 2.8f}, 0, OVER, NONE, NULL}, {"c", {-.5f, -.1f, 2.1f}, {.5f, .1f, 2.8f}, 0, OVER, NONE, NULL}, {"UCX_SM_Door_00", {-2.f, -.1f, 0.f}, {2.f, .1f, 2.8f}, -1, NONE, NONE, NULL}}, {.mats = WOOD, .pics = 1, .side = 64}},
};
enum { MANY = sizeof CASES / sizeof *CASES };
static Bytes file_case(Mem *m, const Case *c) { size_t n = 0; while (n < 8 && c->of[n].name) n++; return file_of(m, c->of, n, &c->rest); }
static void planted(void) {
    for (size_t i = 0; i < MANY; i++) {
        Mem own, *m = &own;
        mem_open(m);
        const Case *c = &CASES[i];
        ReadyAsk ask = asked();
        ReadyTold t, again;
        Bytes out, none;
        const char *why = made(m, file_case(m, c), &ask, &out, &t);
        if (why) hold(false, c->what, why);
        else {
            hold(!strcmp(found(m, &t), c->finds), c->what, jot_fmt(m, "found \"%s\", not \"%s\"", found(m, &t), c->finds));
            ask.write = false;
            why = made(m, out, &ask, &none, &again);
            if (why) hold(false, c->what, why);
            // What only its maker can say stays; all else is done.
            else for (size_t k = 0; k < again.finds.n; k++) hold(!again.finds.p[k].does, c->what, jot_fmt(m, "once more: %s: %s", again.finds.p[k].check, again.finds.p[k].says));
            hold(!none.n, c->what, "written when it was only looked at");
        }
        mem_close(m);
    }
    printf("%d files, each with what is wrong with it\n", MANY);
}

/// Its surface and what it holds, and the sum of its first UVs over all corners.
typedef struct { double skin, room, uv[2]; size_t tris; Box3 box; } Sum;
static Sum sum_of(const Mesh *b) {
    Sum s = {.tris = faces_of(b)};
    const Layer *uv = mesh_layer(b, "uv");
    for (size_t f = 0; f < s.tris; f++) {
        const V3 p = AT(b->at, AT(b->corners, f * 3)), q = AT(b->at, AT(b->corners, f * 3 + 1)), r = AT(b->at, AT(b->corners, f * 3 + 2));
        s.skin += (double)len(face_way(b, f)) / 2.;
        s.room += (double)dot(p, cross(q, r)) / 6.;
        for (size_t k = 0; uv && k < 3; k++) for (int c = 0; c < 2; c++) s.uv[c] += (double)AT(uv->data.v2, f * 3 + k).c[c];
    }
    (void)mesh_box(b, &s.box);
    return s;
}
static bool near(double a, double b) { return fabs(a - b) < 1e-4 * (1. + fabs(a)); }
static const char *body(Mem *m, Bytes b, ReadyModel *t) { const char *why = probe_plain(m, &b, false); return why ? why : ready_read(m, b.p, b.n, SIZE_MAX, 2, t); }
static void kept(void) {
    Mem own, *m = &own;
    mem_open(m);
    for (size_t i = 0; i < MANY; i++) {
        const Case *c = &CASES[i];
        ReadyAsk ask = asked();
        ReadyTold t;
        ReadyModel was, is;
        Bytes one, four;
        const char *why = made(m, file_case(m, c), &ask, &four, &t);
        ask.threads = 1;
        if (!why) why = made(m, file_case(m, c), &ask, &one, &t);
        if (!why) why = body(m, file_case(m, c), &was);
        if (!why) why = body(m, four, &is);
        if (why) { hold(false, c->what, why); continue; }
        hold(one.n == four.n && !memcmp(one.p, four.p, one.n), c->what, "another file on one thread than on four");
        const Sum a = sum_of(&was.body), b = sum_of(&is.body);
        hold(a.tris == b.tris && near(a.skin, b.skin) && fabs(a.room - b.room) < 1e-3 * (1. + fabs(a.room)), c->what, "its form is another");
        hold(near(a.uv[0], b.uv[0]) && near(a.uv[1], b.uv[1]), c->what, "its first UVs are others");
    }
    // What is asked for: laid on its side, 3 m high, its pivot in a corner, a socket at a place told of the file as it was.
    ReadyAsk ask = asked();
    ReadyTold t;
    ReadyModel is;
    Bytes out;
    ask.up = "x"; ask.front = "y"; ask.height = 2.; ask.pivot = "corner"; ask.name = "big box";
    ReadySpot s = {.name = "Tip", .at = xf_move(d3(.5, .5, 1.)), .named = true};
    PUSH(m, ask.sockets, s);
    const char *why = made(m, file_case(m, &CASES[0]), &ask, &out, &t);
    if (!why) why = body(m, out, &is);
    if (why) hold(false, "asked for", why);
    else {
        const Sum b = sum_of(&is.body);
        hold(len(b.box.lo) < 1e-4f && len(sub(b.box.hi, v3(2.f, 2.f, 2.f))) < 1e-4f, "asked for", "another size or pivot");
        hold(!strcmp(t.name, "SM_Big_box") || !strcmp(t.name, "SM_Big_Box"), "asked for", t.name);
        // Its +X is up now and its +Y in front (-Y), so that its +Z is at one side.
        const Xf *x = is.spots.n == 1 ? &is.spots.p[0].at : NULL;
        hold(x && fabs(x->m[2][3] - 2.) < 1e-4 && fabs(x->m[1][3]) < 1e-4 && (fabs(x->m[0][3]) < 1e-4 || fabs(x->m[0][3] - 2.) < 1e-4), "asked for", "the socket lies elsewhere");
        hold(near(b.room, 8.), "asked for", "it is turned inside out");
    }
    static const struct { const char *key; ReadyAsk ask; } NO[] = {{"up along front", {.up = "y", .front = "-y"}}, {"no such way", {.up = "w"}}, {"no such pivot", {.pivot = "middle"}}, {"two sizes", {.height = 1., .scale = 2.}}, {"no such thing", {.only = 7}}};
    for (size_t i = 0; i < sizeof NO / sizeof *NO; i++) {
        ask = NO[i].ask;
        ask.stem = "x"; ask.threads = 1; ask.collision = ask.light = ask.names = ask.pictures = ask.one = -1;
        if (!ask.only) ask.only = SIZE_MAX;
        why = made(m, file_case(m, &CASES[0]), &ask, &out, &t);
        hold(why && *why, NO[i].key, "taken");
    }
    // Each thing of a kit by itself.
    for (size_t i = 0; i < 2; i++) {
        ask = asked();
        ask.only = i;
        why = made(m, file_case(m, &CASES[16]), &ask, &out, &t);
        hold(!why && !strcmp(t.name, i ? "SM_Post" : "SM_Crate") && faces_of(&t.body) == 12, "one of a kit", why ? why : t.name);
    }
    // One this tool wrote is only looked at.
    Case ours = CASES[2];
    ours.rest.generator = "relay-art 1";
    ask = asked();
    why = made(m, file_case(m, &ours), &ask, &out, &t);
    hold(!why && t.ours && !out.n && t.finds.n && !t.finds.p[0].does, "its own", why ? why : "written over");
    mem_close(m);
    printf("form, UVs, places and sizes as they were or as they were asked for\n");
}
static bool within_one(const ReadyHulls *of, V3 p) {
    for (size_t i = 0; i < of->n; i++) {
        bool in = true;
        const ReadyHull *h = &of->p[i];
        for (size_t t = 0; t < h->tris.n && in; t++) { const V3 a = AT(h->at, h->tris.p[t].v[0]), n = cross(sub(AT(h->at, h->tris.p[t].v[1]), a), sub(AT(h->at, h->tris.p[t].v[2]), a)); in = len(n) < 1e-5f || dot(unit(n), sub(p, a)) < 1e-4f; }
        if (in) return true;
    }
    return false;
}
static void hulls(void) {
    Mem own, *m = &own;
    mem_open(m);
    for (int turn = 0; turn < 4; turn++) for (size_t most_ = 0; most_ < 4; most_ += 3) {
        ReadyModel t;
        ReadyHulls h;
        ReadyLies l;
        const char *why = body(m, file_case(m, &CASES[MANY - 1]), &t);
        if (why) { hold(false, "a door", why); break; }
        const Xf by = xf_turn(2, turn * 23.);
        ready_moved(m, &t, &by);
        Tris tris = {0};
        for (size_t i = 0; i + 2 < t.body.corners.n; i += 3) PUSH(m, tris, ((Tri){{t.body.corners.p[i], t.body.corners.p[i + 1], t.body.corners.p[i + 2]}}));
        why = ready_hulls(m, t.body.at, tris, &(ReadyBump){.most = most_, .threads = 4}, &h, &l);
        if (why) { hold(false, "a door", why); break; }
        const char *is = jot_fmt(m, "turned by %d, %zu pieces, %.3f m off, %.3f m bare, %.2f litres shut", turn * 23, h.n, l.out, l.bare, l.shut);
        hold(h.n == 3, "a door has three pieces", is);
        hold(l.out < .02 && l.bare < .02 && l.shut < 1., "a door", is);
        for (float x = -.43f; x < .45f; x += .1f) for (float z = .13f; z < 2.05f; z += .1f) hold(!within_one(&h, xf_point(&by, v3(x, 0.f, z))), "a door", "one bumps into what is open");
        for (float x = -1.93f; x < -.6f; x += .1f) for (float z = .13f; z < 2.7f; z += .1f) hold(within_one(&h, xf_point(&by, v3(x, 0.f, z))), "a door", jot_fmt(m, "one walks through its wall at %.2f, %.2f (%s)", (double)x, (double)z, is));
        // A box round all of it shuts it, and is told.
        ReadyHulls box = {0};
        ReadyHull q;
        hold(ready_hull_of(m, t.body.at, &q), "a hull of it", "none");
        PUSH(m, box, q);
        ReadyLies shut;
        hold(ready_hulls_lie(m, t.body.at, tris, &box, &(ReadyBump){.threads = 2}, &shut) && shut.shut > 100. && shut.out > .3, "a door", "its box shuts nothing");
    }
    // What has no thickness, one triangle, nothing at all.
    for (int k = 0; k < 3; k++) {
        V3s at = {0};
        Tris tris = {0};
        ReadyHulls h;
        ReadyLies l;
        for (int i = 0; i < 4; i++) PUSH(m, at, v3((float)(i & 1), 0.f, (float)(i >> 1)));
        if (k < 2) PUSH(m, tris, ((Tri){{0, 1, 2}}));
        if (!k) PUSH(m, tris, ((Tri){{1, 3, 2}}));
        const char *why = ready_hulls(m, at, tris, &(ReadyBump){.threads = 1}, &h, &l);
        hold(k < 2 ? !why && h.n == 1 : why && *why, "what is flat", why ? why : "made of nothing");
    }
    mem_close(m);
    printf("doors stay open, walls stay shut\n");
}
static void spoilt(uint32_t from, size_t n) {
    size_t refused = 0;
    for (size_t i = 0; i < n; i++) {
        Mem own, *m = &own;
        mem_open(m);
        uint32_t seed = from + (uint32_t)i * 7919u;
        ReadyAsk ask = asked();
        ReadyTold t;
        Bytes b = file_case(m, &CASES[i % MANY]), out;
        const size_t head = 20 + ((size_t)b.p[12] | (size_t)b.p[13] << 8);
        ask.threads = 1;
        for (uint32_t k = next(&seed) % 6; k < 7; k++) {
            // Of its words the numbers, so that it still is one; of the rest any byte.
            const size_t in = next(&seed) % 2 ? head : b.n;
            size_t at = next(&seed) % in;
            if (at < head) { while (at < head && !(b.p[at] >= '0' && b.p[at] <= '9')) at++; if (at < head) b.p[at] = (uint8_t)('0' + next(&seed) % 10); } else b.p[at] = (uint8_t)next(&seed);
        }
        if (i % 5 == 0) ask.kind = READY_BACKGROUND;
        if (i % 7 == 0) ask.one = 1;
        const char *why = made(m, b, &ask, &out, &t);
        if (why) { refused++; hold(*why, "spoilt", "refused without a reason"); }
        else { ReadyModel is; why = body(m, out, &is); if (why) hold(false, "spoilt", jot_fmt(m, "number %zu: what was made of it is not read: %s", i, why)); }
        mem_close(m);
    }
    printf("%zu spoilt ones, %s refused\n", n, refused ? "some" : "none");
}
static void raced(void *of, size_t from, size_t to) { (void)of; for (size_t i = from; i < to; i++) spoilt((uint32_t)i, 12); }
int main(int n, char **a) {
    const char *what = n > 1 ? a[1] : "";
    const size_t k = n > 2 ? strtoul(a[2], NULL, 10) : 1;
    if (!strcmp(what, "planted")) planted();
    else if (!strcmp(what, "kept")) kept();
    else if (!strcmp(what, "hulls")) hulls();
    else if (!strcmp(what, "spoilt")) spoilt(1, k);
    else if (!strcmp(what, "race")) { share(k, 1, (unsigned)k, raced, NULL); planted(); }
    else { puts("test planted|kept|hulls|spoilt <n>|race <n>"); return 2; }
    if (bad) printf("%u BAD\n", bad);
    return bad != 0;
}
