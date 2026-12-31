// The two files that lie beside a model with real hairs (hairs/): the list and the tree of numbers, spoilt by themselves and together, put on a skin that stands, is asked for at a moment, or is made for one.
// The text: how; how long the list is, two bytes; the list; the tree. Either refused with a reason, or hairs that are somewhere.
#define OWN_CHANGES
#include "fuzz/fuzz_file.h"
#include "hairs/hairs.h"
#include "view/folder.h"
#include <stdio.h>
#include <unistd.h>
static size_t least_of(size_t a, size_t b) { return a < b ? a : b; }
static char top[40];
static void end(void) { char t[80]; for (int i = 0; i < 2; i++) { snprintf(t, sizeof t, "%s/%s", top, i ? "x_Groom.abc" : "x_Groom.json"); (void)unlink(t); } (void)rmdir(top); }
/// In three of four a number of the tree is another one and all else stays: one byte more or less, and no place in it is right any more.
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    static uint8_t list[4000];
    uint32_t s = seed;
    const size_t k = n > 3 ? least_of(p[1] | (size_t)p[2] << 8, n - 3) : 0, tree = 3 + k;
    const unsigned how = file_dice(&s) % 8;
    if (n < 40 || !how) return file_mutated(p, n, most_);
    if (how == 1) { p[0] = (uint8_t)file_dice(&s); return n; }
    if (how == 2) {
        // The list, as long as it then is.
        const size_t rest = n - tree;
        if (k > sizeof list || most_ < 3 + rest) return file_mutated(p, n, most_);
        copy(list, p + 3, k);
        const size_t now = text_changed(list, k, least_of(sizeof list, most_ - 3 - rest), file_dice(&s));
        memmove(p + 3 + now, p + tree, rest);
        copy(p + 3, list, now);
        p[1] = (uint8_t)now; p[2] = (uint8_t)(now >> 8);
        return 3 + now + rest;
    }
    if (n < tree + 16) return n;
    for (unsigned i = file_dice(&s) % 3 + 1; i; i--) {
        static const float ODD[8] = {0.f, -1.f, 1e-30f, 99.f, 1e6f, 9e5f, INFINITY, NAN};
        const size_t at = tree + file_dice(&s) % (n - tree - 8);
        const uint32_t what = file_dice(&s) % 6;
        uint64_t x;
        copy(&x, p + at, 8);
        if (what == 0) p[at] = (uint8_t)file_dice(&s);
        else if (what == 1) copy(p + at, &ODD[file_dice(&s) % 8], 4);
        else if (what == 2) { const uint32_t y = (uint32_t)x + file_dice(&s) % 5 - 2; copy(p + at, &y, 4); }
        else if (what == 3) { x += file_dice(&s) % 65 - 32; copy(p + at, &x, 8); }
        else if (what == 4) { x = (n - tree - file_dice(&s) % 64) | (uint64_t)(file_dice(&s) & 1) << 63; copy(p + at, &x, 8); }
        else copy(p + at, p + tree + file_dice(&s) % (n - tree - 8), 8);
    }
    return n;
}
/// A bent strip of skin, and two triangles of the strips over it.
static V3s skin(Mem *m, float bent) {
    V3s o = {0};
    for (int i = 0; i < 12; i++) { const float x = .02f * (float)(i / 2) - .05f, y = i % 2 ? .05f : -.05f; PUSH(m, o, x > 0.f ? v3(x * cosf(bent), y, x * sinf(bent)) : v3(x, y, 0.f)); }
    for (int i = 0; i < 4; i++) PUSH(m, o, v3(i % 2 ? .05f : -.05f, i / 2 ? .05f : -.05f, .02f));
    return o;
}
/// All of it; `smooth`: its corners say which way is out, one of them nothing.
static Mesh skinned(Mem *m, float bent, bool smooth) {
    Tris t = {0};
    Ids mat = {0};
    V3s way = {0};
    for (uint32_t i = 0; i < 10; i += 2) { PUSH(m, t, ((Tri){{i, i + 2, i + 3}})); PUSH(m, t, ((Tri){{i, i + 3, i + 1}})); }
    PUSH(m, t, ((Tri){{12, 13, 15}})); PUSH(m, t, ((Tri){{12, 15, 14}}));
    for (size_t i = 0; i < t.n; i++) { PUSH(m, mat, i < 10 ? 0u : 1u); for (int k = 0; k < 3; k++) PUSH(m, way, i == 3 ? v3(0.f, 0.f, 0.f) : v3(-sinf(bent * (float)i / 10.f), 0.f, cosf(bent * (float)i / 10.f))); }
    Mesh o = mesh_of_tris(m, skin(m, bent), t);
    mesh_set(m, &o, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
    if (smooth) mesh_set(m, &o, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = way});
    return o;
}
static bool bent_mesh(const void *of, Mem *m, DrawPose at, Mesh *out) { *out = skinned(m, at.time, mesh_layer(of, "normal") != NULL); return true; }
static void see(const Tress *t) {
    LOOK(t->at); LOOK(t->wide); LOOK(t->tones); LOOK(t->tips);
    if (t->at.n != t->wide.n * t->points) give_up("a hair without its points");
    for (size_t i = 0; i < t->at.n; i++) if (!isfinite(dot(t->at.p[i], t->at.p[i]))) give_up("a hair that is nowhere");
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (n < 3) return 0;
    if (!*top) { memcpy(top, "/tmp/relay-fhairs-XXXXXX", 25); if (!mkdtemp(top)) give_up("no folder to be had"); atexit(end); }
    const uint8_t how = p[0];
    const size_t k = least_of(p[1] | (size_t)p[2] << 8, n - 3);
    Mem m;
    const char *why = NULL;
    mem_open(&m);
    HairsLines l;
    if (!hairs_read(&m, p + 3 + k, n - 3 - k, &l, &why) && (!why || !*why)) give_up("refused without a reason");
    if (!folder_write(&m, top, "x_Groom.json", p + 3, k, &why) || !folder_write(&m, top, "x_Groom.abc", p + 3 + k, n - 3 - k, &why)) give_up(why);
    HairsFile f;
    if (hairs_beside(&m, top, "x.glb", &f, &why)) {
        DrawModel bare = {.name = "it", .mesh = skinned(&m, 0.f, how & 64)};
        PUSH(&m, bare.mats, "Skin"); PUSH(&m, bare.mats, "Fur");
        const DrawBody body = {.mesh = bent_mesh};
        const float bent = (float)(how >> 2 & 15) / 5.f;
        const Mesh now = skinned(&m, bent, how & 64);
        const Mesh same = bare.mesh;
        bare.of = &same;
        bare.body = &body;
        const DrawModel *a = hairs_on(&m, top, &bare, &f, (HairsHow){.moves = how & 1, .now = how & 2 ? &now : NULL, .threads = 1}, &why);
        if (!a && (!why || !*why)) give_up("not put on, and no reason");
        const char *said = hairs_said(&m, a, why, false, true);
        fuzz_look(said, strlen(said));
        if (a) {
            const V3s ends = hairs_ends(&m, a);
            LOOK(ends);
            if (!hairs_many(a) || !ends.n) give_up("put on, and there are none");
            for (size_t i = 0; i < a->body->grooms; i++) for (size_t fewer = 1; fewer < 4; fewer += 2) {
                const DrawPose at = {how & 1 && !(how & 2) ? 0 : -1, bent, 0.f};
                Tress x;
                a->body->strands(a->of, &m, at, i, fewer, &x);
                see(&x);
                const V3s g = a->body->guides(a->of, &m, at, i);
                LOOK(g);
            }
        }
    } else if (why && !*why) give_up("refused without a reason");
    mem_close(&m);
    return 0;
}
