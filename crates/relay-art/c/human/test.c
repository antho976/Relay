// People by themselves, with no Rust round them, under the tools check.sh has: some made whole of each way there is to make one, put into a
// figure, and then what nobody should say of a body: words that are none, sliders past their ends, bones that are not there.
//
// run: words
// run: toon 6
// run: troll 6
// run: goblin 6
// run: odd 6 0
// run: odd 6 1
// run: odd 6 2
// threads: toon 6
// threads: troll 6
#include <stdio.h>
#include <stdlib.h>
#include "human/beside.h"

static uint64_t sum = 14695981039346656037u;
static void told(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static uint32_t dice = 7;
static uint32_t die(uint32_t n) { dice = dice * 1664525u + 1013904223u; return (dice >> 8) % n; }
static float part(void) { return (float)die(10000) / 10000.f; }
#define TOLD(list) told((list).p, (list).n * sizeof *(list).p)

static uint32_t slot_of(void *of, const char *mat) { (void)of; return !strcmp(mat, "Skin") ? 0 : !strcmp(mat, "Head") ? 1 : !strcmp(mat, "Eye") ? 2 : 3; }
/// A body made and all that is asked of one afterward; `may_fail`: it is one that nobody could make.
static void made(const HumanRecipe *h, HumanMores more, unsigned threads, bool may_fail) {
    Mem own, *m = &own;
    mem_open(m);
    const HeadLore *l = skull_lore(m, threads);
    Human o;
    const char *why = NULL;
    if (!whole_make(m, l, h, more, threads, &o, &why)) {
        if (!may_fail) { printf("%s: %s\n", h->kind, why); exit(1); }
        told(why, strlen(why));
        mem_close(m);
        return;
    }
    size_t tris = 0;
    for (size_t i = 0; i < o.parts.n; i++) {
        const HumanGroup *g = &AT(o.parts, i);
        tris += g->tris.n;
        TOLD(g->at); TOLD(g->tris); TOLD(g->up); TOLD(g->still);
        if (g->hang.n != g->at.n || g->mats.n != g->tris.n || g->moves.n != h->shapes.n) { puts("a group that lacks some"); exit(1); }
        for (size_t v = 0; v < g->hang.n; v++) for (size_t k = 0; k < AT(g->hang, v).n; k++) { Share s = AT(AT(g->hang, v), k); told(&s.bone, sizeof s.bone); told(&s.by, sizeof s.by); if (s.bone >= o.names.n) { puts("a bone that is not there"); exit(1); } }
        for (size_t k = 0; k < g->moves.n; k++) TOLD(AT(g->moves, k).by);
    }
    // ---- in its figure
    Figure f = {.name = h->kind};
    SkelBones b;
    if (!human_bones(m, h, &b, &why) || !skel_hang(m, b, (NearAsk){0}, &f.joints, &why)) { puts(why); exit(1); }
    for (size_t i = 0; i < more.n; i++) if (rig_joint(&f, AT(more, i).bone) == NO_BONE) PUSH(m, f.joints, ((Joint){AT(more, i).bone, 0, TRS_HERE}));
    static const char *const MATS[4] = {"Skin", "Head", "Eye", "Hair"};
    for (int i = 0; i < 4; i++) PUSH(m, f.mats, MATS[i]);
    WholeBody w;
    if (!whole_body(m, &o, &f, (SlotAsk){NULL, slot_of}, &w, &why)) { puts(why); exit(1); }
    Ids by_face = {0}, by_point = {0};
    for (size_t i = 0; i < w.meshes.n; i++) {
        const Mesh *x = &AT(w.meshes, i);
        mesh_add(m, &f.mesh, x);
        for (size_t t = 0; t < faces_of(x); t++) PUSH(m, by_face, (uint32_t)i);
        for (size_t v = 0; v < x->at.n; v++) PUSH(m, by_point, (uint32_t)i);
    }
    Data n = {.kind = OF_V3};
    n.v3 = (V3s){0};
    for (size_t c = 0; c < f.mesh.corners.n; c++) PUSH(m, n.v3, v3(0.f, 0.f, 1.f));
    mesh_set(m, &f.mesh, "normal", BY_CORNER, &n);
    whole_finish(m, &w, &f.mesh, by_face);
    f.morphs = whole_morphs(m, &w, &f.mesh, by_point);
    for (size_t i = 0; i < f.morphs.n; i++) TOLD(AT(f.morphs, i).moves);
    for (size_t v = 0; v < f.mesh.at.n; v++) { Hang g = whole_held(m, &w, AT(f.mesh.at, v)); PUSH(m, f.skin, g); }
    const char *fix = NULL, *bad = seam_wrong(m, &f, &fix);
    if (bad && !may_fail) puts(bad);
    if (human_has(h, "head") && !whole_eyes(m, &f, "Eye", &why)) { puts(why); exit(1); }
    printf("%s: %zu triangles in %zu groups, %zu bones, %016llx\n", h->kind, tris, o.parts.n, f.joints.n, (unsigned long long)sum);
    mem_close(m);
}
static HumanRecipe of_kind(const char *kind, uint32_t tris) {
    HumanRecipe h;
    if (!human_of(kind, &h)) give_up("a kind there is");
    h.tris = tris;
    return h;
}
static void words(void) {
    static const char *const ODD[12] = {"slightly", "very", "", " ", ",", "\xc3\xa9\xc3\xa0", "\xff\xfe", "and", "aged", "old", "nobody", "a man with a very long nose"};
    Mem own, *m = &own;
    mem_open(m);
    RigWords all = human_words(m);
    size_t fine = 0, n = 3000;
    for (size_t i = 0; i < n; i++) {
        HumanRecipe h = of_kind(human_KINDS[die(HUMAN_KINDS)], 8000);
        char text[256] = "";
        size_t at = 0;
        for (uint32_t k = 1 + die(6); k; k--) {
            const char *w = die(3) ? AT(all, die((uint32_t)all.n)) : ODD[die(12)];
            size_t l = strlen(w);
            if (at + l + 2 > sizeof text) break;
            copy(text + at, w, l);
            at += l;
            text[at++] = ' ';
        }
        if (at && !die(8)) text[die((uint32_t)at)] = (char)(1 + die(254));
        text[at] = 0;
        bool aged;
        const char *why = "";
        if (human_say(m, &h, text, (NearAsk){0}, &aged, &why)) fine++; else told(why, strlen(why));
        told(h.face, sizeof h.face);
        SkelBones b;
        if (human_bones(m, &h, &b, &why)) for (size_t j = 0; j < b.n; j++) told(&AT(b, j).at, sizeof(V3)); else told(why, strlen(why));
    }
    // Any blank there is parts two words, not only those of a keyboard.
    static const char *const GAP[8] = {"\xc2\xa0", "\xc2\x85", "\xe1\x9a\x80", "\xe2\x80\x83", "\xe2\x80\xa8", "\xe2\x80\xaf", "\xe2\x81\x9f", "\xe3\x80\x80"};
    for (size_t i = 0; i < 8; i++) {
        HumanRecipe one = of_kind("human", 8000), two = one;
        bool aged;
        const char *why = "";
        if (!human_say(m, &one, rig_words(m, "%svery%sold%sman%s,%s gaunt", GAP[i], GAP[i], GAP[i], GAP[i], GAP[i]), (NearAsk){0}, &aged, &why) || !aged
            || !human_say(m, &two, "very old man, gaunt", (NearAsk){0}, &aged, &why) || one.age != two.age || memcmp(one.face, two.face, sizeof one.face)) { printf("blank %zu parts no words: %s\n", i, why); exit(1); }
    }
    HumanRecipe h;
    if (human_of("nobody", &h)) { puts("there is no such kind"); exit(1); }
    mem_close(m);
    printf("%zu of %zu said a body, %016llx\n", fine, n, (unsigned long long)sum);
}
/// Bodies nobody would ask for: some come out, some say why not; none reads or writes where it should not.
static void odd(unsigned threads, int third) {
    Mem own, *m = &own;
    mem_open(m);
    static const char *const KIND[4] = {"toon", "orc", "troll", "ogre"}, *const PLACES[8] = {"all", "belly", "chins", "jowls", "neck", "thighs", "hump", "knees"}, *const LESS[3] = {"head", "arms", "trunk"};
    for (int i = 0; i < 9; i++) {
        dice = 7 + (uint32_t)i;
        if (i % 3 != third) continue;
        HumanRecipe h = of_kind(KIND[i % 4], (uint32_t[]){600, 3000, 9000}[i % 3]);
        for (int k = 0; k < FACE_SLIDERS; k++) h.face[k] = (double)(part() * 4.f - 2.f);
        h.weight = (double)part() * 2.;
        h.height *= 0.5 + (double)part();
        h.neck = 0.6 + (double)part();
        h.seed = die(1000);
        for (size_t k = 0; k < 13; k++) if (!die(3)) PUSH(m, h.shapes, mien_SHAPES[k]);
        if (i % 3 == 0) PUSH(m, h.shapes, "no_such_shape");
        for (uint32_t k = die(4); k; k--) PUSH(m, h.fat, ((HumanFat){.at = PLACES[die(8)], .much = (double)part() * 2., .sag = (double)part(), .has_folds = die(2), .folds = die(9), .line = k}));
        if (i > 5) PUSH(m, h.without, LESS[i - 6]);
        h.has_hair = i < 6;
        h.hair = (HumanHair){.style = i == 5 ? "no_such_style" : tress_STYLES[die(10)], .mat = "Hair", .long_ = (double)part() * 2., .thick = (double)part() * 1.5, .seed = die(99), .beard = (double)part(), .tris = die(9000)};
        HumanMores more = {0};
        float z = (float)h.height;
        if (i % 2) for (int k = 0; k < 2; k++) {
            float x = k ? -0.05f : 0.05f;
            PUSH(m, more, ((HumanMore){.is_bar = true, .bar = {{{x, -0.04f, z - 0.03f}}, {{2.f * x, -0.05f, z + 0.08f}}}, .at = {{x, -0.04f, z - 0.03f}}, .r = {{0.03f, 0.f, 0.f}}, .bone = "horns", .melt = 0.01f, .mat = "Hair"}));
        }
        if (i == 7) more.n--;
        made(&h, more, threads, true);
    }
    mem_close(m);
}
int main(int n, char **a) {
    unsigned threads = n > 2 ? (unsigned)atoi(a[2]) : 1;
    if (n < 2) return 1;
    if (!strcmp(a[1], "words")) { words(); return 0; }
    if (!strcmp(a[1], "odd")) { odd(threads, n > 3 ? atoi(a[3]) : 0); return 0; }
    Mem own, *m = &own;
    mem_open(m);
    HumanRecipe h = of_kind(a[1], n > 3 ? (uint32_t)atoi(a[3]) : 6000);
    for (size_t k = 0; k < 13; k++) PUSH(m, h.shapes, mien_SHAPES[k]);
    h.has_hair = true;
    h.hair = (HumanHair){.style = "bob", .mat = "Hair", .long_ = 1., .thick = 1., .beard = 0.5, .tris = 3000};
    made(&h, (HumanMores){0}, threads, false);
    mem_close(m);
    return 0;
}
