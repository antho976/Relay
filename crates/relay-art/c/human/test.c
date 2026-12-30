// People by themselves, with no Rust round them, under the tools check.sh has: some made whole of each way there is to make one, put into a
// figure, and then what nobody should say of a body: words that are none, sliders past their ends, bones that are not there.
//
// run: words
// run: row
// run: stand 1
// run: throat 6
// run: nape 6 0 3
// run: nape 6 3 6
// run: collar 6
// run: fork 6
// run: toon 6
// run: troll 6
// run: goblin 6
// run: speak 6 0
// run: speak 6 1
// run: speak 6 2
// run: tail 6
// run: odd 6 0
// run: odd 6 1
// run: odd 6 2
// threads: stand 6
// threads: toon 6
// threads: troll 6
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include "human/beside.h"
#include "human/speak.h"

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
    static const char *const KIND[4] = {"toon", "orc", "troll", "ogre"}, *const PLACES[8] = {"all", "belly", "chins", "jowls", "neck", "thighs", "hump", "knees"}, *const LESS[4] = {"head", "arms", "trunk", "legs"};
    for (int i = 0; i < 10; i++) {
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
/// A tail in place of legs, down to the floor: to its very end, on its own bones alone, and each hands over to the next.
static void tails(unsigned threads) {
    static const char *const BONE[8] = {"tail_1", "tail_2", "tail_3", "tail_4", "tail_5", "tail_6", "tail_7", "tail_8"};
    Mem own, *m = &own;
    mem_open(m);
    HumanRecipe h = of_kind("human", 12000);
    PUSH(m, h.without, "legs");
    HumanMores more = {0};
    for (int k = 0; k < 8; k++) {
        const float a = 0.84f - 0.1f * (float)k, b = a - 0.1f, wide = 0.12f - 0.012f * (float)k;
        PUSH(m, more, ((HumanMore){.is_bar = true, .bar = {{{0.f, 0.03f, a}}, {{0.f, 0.03f, b}}}, .at = {{0.f, 0.03f, a}}, .r = {{wide, wide - 0.012f, 0.f}}, .bone = BONE[k], .melt = 0.03f, .mat = "Skin"}));
    }
    Human o;
    const char *why = NULL;
    if (!whole_make(m, skull_lore(m, threads), &h, more, threads, &o, &why)) { printf("tail: %s\n", why); exit(1); }
    const HumanGroup *g = &AT(o.parts, 0);
    float low = 9.f;
    size_t under = 0, two = 0;
    for (size_t v = 0; v < g->at.n; v++) {
        const V3 p = AT(g->at, v);
        low = leastf(low, p.c[2]);
        if (p.c[2] > 0.6f || fabsf(p.c[0]) > 0.2f) continue;
        under++;
        size_t held = 0;
        for (size_t k = 0; k < AT(g->hang, v).n; k++) {
            const Share s = AT(AT(g->hang, v), k);
            if (s.by < 0.05f) continue;
            held++;
            if (strncmp(AT(o.names, s.bone), "tail_", 5)) { printf("%.2f %.2f %.2f of a tail hangs on %s\n", (double)p.c[0], (double)p.c[1], (double)p.c[2], AT(o.names, s.bone)); exit(1); }
        }
        two += held > 1;
    }
    if (low > 0.03f) { printf("the tail ends at %.3f\n", (double)low); exit(1); }
    if (two * 4 < under * 3) { printf("%zu of %zu places of a tail go with more than one bone\n", two, under); exit(1); }
    printf("a tail of %zu places down to %.3f, %zu of them between two bones\n", under, (double)low, two);
    // One that is to melt in over ten kilometres asks for a grid nobody has room for: that ended the program.
    AT(more, 7).melt = 1e4f;
    if (whole_make(m, skull_lore(m, threads), &h, more, threads, &o, &why)) { printf("a tail melted in over 10 km\n"); exit(1); }
    if (!strstr(why, "melt= are in metres")) { printf("a tail melted in over 10 km: %s\n", why); exit(1); }
    mem_close(m);
}
/// How far a place is from a triangle the plain way: from its plane where it is over it, else from the nearest of its sides.
static float off_tri(V3 p, const V3 c[3]) {
    const V3 n = unit(cross(sub(c[1], c[0]), sub(c[2], c[0])));
    bool over = true;
    float best = 1e9f;
    for (int k = 0; k < 3; k++) {
        const V3 a = c[k], e = sub(c[(k + 1) % 3], a), d = sub(p, a);
        over = over && dot(cross(e, d), n) >= 0.f;
        best = leastf(best, len(sub(d, mul(e, withinf(dot(d, e) / dot(e, e), 0.f, 1.f)))));
    }
    return over ? fabsf(dot(sub(p, c[0]), n)) : best;
}
/// A ball as a skin that a body stands in: every place of it is as far as the nearest triangle is, and on the right side; what is kept of one
/// skin is given for that one alone.
static void stand(unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    enum { ROUND_ = 20, UP = 10 };
    V3s at = {0}, other = {0};
    Tris tris = {0};
    Flags fine = {0};
    Sixes shares = {0};
    for (int j = 0; j <= UP; j++) for (int i = 0; i < ROUND_; i++) {
        const float a = (float)i / (float)ROUND_ * 6.2831853f, b = ((float)j / (float)UP - 0.5f) * 3.1415927f;
        PUSH(m, at, v3(0.1f * cosf(b) * cosf(a), 0.1f * cosf(b) * sinf(a), 0.1f * sinf(b)));
    }
    for (uint32_t j = 0; j < UP; j++) for (uint32_t i = 0; i < ROUND_; i++) {
        const uint32_t k = (i + 1) % ROUND_, v[4] = {j * ROUND_ + i, j * ROUND_ + k, (j + 1) * ROUND_ + k, (j + 1) * ROUND_ + i};
        PUSH(m, tris, ((Tri){{v[0], v[1], v[2]}}));
        PUSH(m, tris, ((Tri){{v[0], v[2], v[3]}}));
    }
    for (size_t i = 0; i < tris.n; i++) PUSH(m, fine, i < tris.n / 2);
    const SkinStand *s = flesh_stand_new(m, at, tris, fine, 0.03f, threads);
    size_t asked = 0;
    for (size_t z = 0; z + 1 < s->n[2]; z++) for (size_t y = 0; y + 1 < s->n[1]; y++) for (size_t x = 0; x + 1 < s->n[0]; x++) {
        const StandBlock b = AT(s->fine, (z * s->n[1] + y) * s->n[0] + x);
        if (!b.steps) continue;
        const size_t side = b.steps + 3;
        for (size_t i = 0; i < side * side * side; i++) {
            const float is = AT(s->far, b.at + i);
            told(&is, sizeof is);
            if (die(20)) continue;
            const float step = s->block / (float)b.steps;
            const V3 p = {{s->lo.c[0] + (float)x * s->block + ((float)(i % side) - 1.f) * step, s->lo.c[1] + (float)y * s->block + ((float)(i / side % side) - 1.f) * step, s->lo.c[2] + (float)z * s->block + ((float)(i / side / side) - 1.f) * step}};
            float want = 1e9f;
            for (size_t t = 0; t < tris.n; t++) { const V3 c[3] = {AT(at, AT(tris, t).v[0]), AT(at, AT(tris, t).v[1]), AT(at, AT(tris, t).v[2])}; if (len(sub(c[0], c[1])) > 1e-6f && len(sub(c[1], c[2])) > 1e-6f && len(sub(c[2], c[0])) > 1e-6f) want = leastf(want, off_tri(p, c)); }
            if (fabsf(fabsf(is) - want) > 1e-5f || (want > 0.004f && (is < 0.f) != (len(p) < 0.1f))) { printf("%g from the skin where %g is right, at (%g, %g, %g)\n", (double)is, (double)want, (double)p.c[0], (double)p.c[1], (double)p.c[2]); exit(1); }
            asked++;
        }
    }
    StandKept kept;
    flesh_stand_open(&kept);
    for (size_t i = 0; i < at.n; i++) { PUSH(m, other, AT(at, i)); PUSH(m, shares, ((Six){{0}})); }
    AT(other, 30).c[0] += 0.001f;
    const SkinStand *one = flesh_stand_once(m, &kept, at, tris, fine, 0.03f, shares, threads), *two = flesh_stand_once(m, &kept, at, tris, fine, 0.03f, shares, threads), *off = flesh_stand_once(m, &kept, other, tris, fine, 0.03f, shares, threads);
    if (one != two || off == one || one->far.n != s->far.n || memcmp(one->far.p, s->far.p, s->far.n * sizeof *s->far.p)) { puts("what is kept of a skin is not that skin's, or another's too"); exit(1); }
    flesh_stand_drop(&kept);
    if (kept.is) { puts("a skin let go of is still there"); exit(1); }
    mem_close(&kept.mem);
    mem_close(m);
    if (!asked) { puts("nowhere was asked"); exit(1); }
    printf("%zu places, %016llx\n", asked, (unsigned long long)sum);
}
/// Under the chin a throat goes in once and comes down: no fold there, and no step where head and body meet.
static void throats(unsigned threads) {
    static const struct { double masc, age, weight, seed; } OF[4] = {{.9, 38., .5, 4.}, {0., 28., .5, 5.}, {1., 62., .65, 21.}, {1., 40., 1., 9.}};
    for (int k = 0; k < 4; k++) {
        Mem own, *m = &own;
        mem_open(m);
        HumanRecipe h = of_kind("human", 20000);
        h.masc = OF[k].masc; h.age = OF[k].age; h.weight = OF[k].weight; h.seed = (uint32_t)OF[k].seed;
        Human o;
        SkelBones b;
        const char *why = NULL;
        if (!whole_make(m, skull_lore(m, threads), &h, (HumanMores){0}, threads, &o, &why) || !human_bones(m, &h, &b, &why)) { puts(why); exit(1); }
        float top = body_bone(b, "head").c[2] + 0.01f, front[64];
        size_t deep = 0;
        for (size_t i = 0; i < 64; i++) SPOT(front, i) = FLT_MAX;
        // Where the middle's cut stands foremost, every 2 mm down.
        for (size_t i = 0; i < o.parts.n; i++) for (size_t t = 0; t < AT(o.parts, i).tris.n; t++) for (int e = 0; e < 3; e++) for (int s = 0; s < 64; s++) {
            const HumanGroup *g = &AT(o.parts, i);
            V3 p = AT(g->at, AT(g->tris, t).v[e]), q = AT(g->at, AT(g->tris, t).v[(e + 1) % 3]);
            float z = top - 0.002f * (float)s;
            if (fabsf(p.c[0]) > 0.006f || fabsf(q.c[0]) > 0.006f || (p.c[2] > z) == (q.c[2] > z)) continue;
            SPOT(front, s) = leastf(SPOT(front, s), p.c[1] + (q.c[1] - p.c[1]) * (z - p.c[2]) / (q.c[2] - p.c[2]));
        }
        for (size_t i = 0; i < 40; i++) if (SPOT(front, i) < 1.f && (SPOT(front, deep) > 1.f || SPOT(front, i) > SPOT(front, deep))) deep = i;
        float most_ = 0.f;
        for (size_t i = deep; i + 4 < 64; i++) if (SPOT(front, i + 4) < 1.f && SPOT(front, i) < 1.f) most_ = mostf(most_, SPOT(front, i) - SPOT(front, i + 4));
        printf("a throat comes forward %.2f mm at most in 8 mm down\n", (double)most_ * 1e3);
        if (most_ > 0.0065f) { puts("that is a fold"); exit(1); }
        mem_close(m);
    }
}
/// Behind, a neck goes from skull to shoulders without lying over itself, however low the head sits; and a head as wide as its shoulders moves
/// with the neck and the head alone: a goblin's ears hung on its arms, and were drawn out into spikes by each step.
static void napes(unsigned threads, int from, int to) {
    static const struct { const char *kind; double head, neck; } OF[6] = {{"goblin", 0., 0.}, {"giant", 0., 0.}, {"child", 0., 0.}, {"dwarf", 0., 0.}, {"human", 1.4, 0.}, {"goblin", 1.4, 0.6}};
    bool bad = false;
    for (int k = from; k < to; k++) {
        Mem own, *m = &own;
        mem_open(m);
        HumanRecipe h = of_kind(OF[k].kind, 20000);
        if (OF[k].head > 0.) h.head = OF[k].head;
        if (OF[k].neck > 0.) h.neck = OF[k].neck;
        Human o;
        SkelBones b;
        const char *why = NULL;
        if (!whole_make(m, skull_lore(m, threads), &h, (HumanMores){0}, threads, &o, &why) || !human_bones(m, &h, &b, &why)) { puts(why); exit(1); }
        const HumanGroup *g = &AT(o.parts, 0);
        const V3 head = body_bone(b, "head");
        const float s = (float)h.height / 1.8f;
        // The seam: points that faces of both have.
        Flags of = {0};
        V3s rim = {0};
        V3 mid = v3(0.f, 0.f, 0.f);
        SIZED(m, of, g->at.n);
        FILL(of, 0);
        for (size_t t = 0; t < g->tris.n; t++) for (int e = 0; e < 3; e++) AT(of, AT(g->tris, t).v[e]) |= !strcmp(AT(g->mats, t), "Head") ? 1 : !strcmp(AT(g->mats, t), "Skin") ? 2 : 0;
        for (size_t v = 0; v < g->at.n; v++) if (AT(of, v) == 3) { PUSH(m, rim, AT(g->at, v)); mid = add(mid, AT(g->at, v)); }
        if (rim.n < 8) { puts("head and body do not meet"); exit(1); }
        mid = mul(mid, 1.f / (float)rim.n);
        // Two faces beside each other behind it, neither a splinter: how far one turns from the other.
        Map3 sides = {0};
        float worst = 1.f;
        for (uint32_t t = 0; t < g->tris.n; t++) {
            const uint32_t *v = AT(g->tris, t).v;
            const V3 p = AT(g->at, v[0]), n = cross(sub(AT(g->at, v[1]), p), sub(AT(g->at, v[2]), p));
            float near = FLT_MAX;
            for (size_t i = 0; i < rim.n; i++) near = leastf(near, len(sub(AT(rim, i), p)));
            if (!AT(of, v[0]) || !AT(of, v[1]) || !AT(of, v[2]) || p.c[1] < mid.c[1] || near > 0.03f * s || len(n) < 2.f * 9e-6f * s * s) continue;
            for (int e = 0; e < 3; e++) {
                const uint32_t a = v[e], c = v[(e + 1) % 3], other = map_get(&sides, c, a, 0);
                if (len(sub(AT(g->at, a), AT(g->at, c))) < 0.004f * s) continue;
                if (other == UINT32_MAX) { map_set(m, &sides, a, c, 0, t); continue; }
                const uint32_t *w = AT(g->tris, other).v;
                worst = leastf(worst, dot(unit(n), unit(cross(sub(AT(g->at, w[1]), AT(g->at, w[0])), sub(AT(g->at, w[2]), AT(g->at, w[0]))))));
            }
        }
        float astray = 0.f;
        for (size_t v = 0; v < g->at.n; v++) if (AT(of, v) == 1 && AT(g->at, v).c[2] > head.c[2] + 0.045f * s) for (size_t i = 0; i < AT(g->hang, v).n; i++) {
            const Share x = AT(AT(g->hang, v), i);
            const char *bone = AT(o.names, x.bone);
            if (strcmp(bone, "head") && strncmp(bone, "neck_", 5)) astray = mostf(astray, x.by);
        }
        printf("%s: faces at the nape turn %.0f degrees at most, %.2f of a head hangs elsewhere\n", h.kind, (double)(acosf(withinf(worst, -1.f, 1.f)) * 57.29578f), (double)astray);
        bad |= worst < -0.3f || astray > 0.15f;
        mem_close(m);
    }
    if (bad) { puts("a nape lies over itself at 107 degrees and more, a head hangs on neck and head"); exit(1); }
}
/// Between a giant's thighs, which touch, a step goes one way with one and back with the other: no edge under the fork takes much of that alone.
static void forks(unsigned threads) {
    static const uint32_t MANY[4] = {36000, 36500, 38000, 42000};
    bool bad = false;
    for (int k = 0; k < 4; k++) {
        Mem own, *m = &own;
        mem_open(m);
        HumanRecipe h = of_kind("giant", MANY[k]);
        Human o;
        SkelBones b;
        const char *why = NULL;
        if (!whole_make(m, skull_lore(m, threads), &h, (HumanMores){0}, threads, &o, &why) || !human_bones(m, &h, &b, &why)) { puts(why); exit(1); }
        const HumanGroup *g = &AT(o.parts, 0);
        const float s = body_scale(b), hip = body_bone(b, "thigh_l").c[2];
        Floats left = {0};
        SIZED(m, left, g->at.n);
        FILL(left, 0.f);
        for (size_t v = 0; v < g->at.n; v++) for (size_t i = 0; i < AT(g->hang, v).n; i++) { const Share x = AT(AT(g->hang, v), i); if (!strcmp(AT(o.names, x.bone), "thigh_l")) AT(left, v) = x.by; }
        float worst = 0.f;
        for (size_t t = 0; t < g->tris.n; t++) for (int e = 0; e < 3; e++) {
            const uint32_t a = AT(g->tris, t).v[e], c = AT(g->tris, t).v[(e + 1) % 3];
            const V3 p = AT(g->at, a);
            if (fabsf(p.c[0]) < 0.03f * s && p.c[2] < hip - 0.03f * s && p.c[2] > hip - 0.12f * s) worst = mostf(worst, fabsf(AT(left, a) - AT(left, c)));
        }
        printf("giant of %u: an edge under the fork takes %.2f of a step at most\n", MANY[k], (double)worst);
        bad |= worst > 0.26f;
        mem_close(m);
    }
    if (bad) { puts("a giant's thighs share the skin between them too narrowly, so that it folds"); exit(1); }
}
/// Along a collar bone the skin's faces are small enough for it: a point's own way is about that of the faces round it. On faces wider than the
/// bone each point beside it stood in a dent of its own.
static void collars(unsigned threads) {
    static const char *const OF[3] = {"elf", "human", "dwarf"};
    bool bad = false;
    for (int k = 0; k < 3; k++) {
        Mem own, *m = &own;
        mem_open(m);
        HumanRecipe h = of_kind(OF[k], 36000);
        Human o;
        SkelBones b;
        const char *why = NULL;
        if (!whole_make(m, skull_lore(m, threads), &h, (HumanMores){0}, threads, &o, &why) || !human_bones(m, &h, &b, &why)) { puts(why); exit(1); }
        const HumanGroup *g = &AT(o.parts, 0);
        const float s = body_scale(b);
        V3s lie = {0};
        SIZED(m, lie, g->at.n);
        FILL(lie, v3(0.f, 0.f, 0.f));
        for (size_t t = 0; t < g->tris.n; t++) {
            const uint32_t *v = AT(g->tris, t).v;
            const V3 n = cross(sub(AT(g->at, v[1]), AT(g->at, v[0])), sub(AT(g->at, v[2]), AT(g->at, v[0])));
            for (int e = 0; e < 3; e++) AT(lie, v[e]) = add(AT(lie, v[e]), n);
        }
        float worst = 1.f;
        for (size_t v = 0; v < g->at.n; v++) {
            const V3 p = AT(g->at, v);
            if (p.c[1] > body_collar(b, 0.9f).c[1] || len(AT(g->up, v)) < 0.5f) continue;
            for (int i = 1; i < 10; i++) {
                const V3 q = body_collar(b, 0.1f * (float)i);
                if (hypotf(p.c[0] - q.c[0], p.c[2] - q.c[2]) < 0.025f * s) { worst = leastf(worst, dot(unit(AT(lie, v)), unit(AT(g->up, v)))); break; }
            }
        }
        const float turned = acosf(withinf(worst, -1.f, 1.f)) * 57.29578f;
        printf("%s: a point at the collar bone faces %.0f degrees off its faces at most\n", h.kind, (double)turned);
        bad |= turned > 15.f;
        mem_close(m);
    }
    if (bad) { puts("the skin at a collar bone is a row of dents at 20 degrees and more"); exit(1); }
}
/// How much one sees into a mouth from before it, in millimetres one over the other, the most of nine places across; `v`: how much of each shape.
static float mouth_open(Mem *m, const Human *o, const RHumanFace *face, const float v[SPEAK_SHAPES]) {
    const HumanGroup *g = &AT(o->parts, 0);
    Tri3s tris = {0};
    V3s at = {0};
    SIZED(m, at, g->at.n);
    for (size_t i = 0; i < at.n; i++) { V3 p = AT(g->at, i); for (size_t k = 0; k < SPEAK_SHAPES; k++) if (v[k] > 0.f) p = add(p, mul(AT(AT(g->moves, k).by, i), v[k])); AT(at, i) = p; }
    const float cm = face->cm;
    const V3 mid = face->mouth.c[1];
    for (size_t t = 0; t < g->tris.n; t++) { const uint32_t *c = AT(g->tris, t).v; Tri3 x = {{AT(at, c[0]), AT(at, c[1]), AT(at, c[2])}}; if (len(sub(x.p[0], mid)) < 9.f * cm) PUSH(m, tris, x); }
    Bvh b = bvh_new(m, tris, 1);
    float most_ = 0.f;
    for (int i = -4; i <= 4; i++) {
        // What lies in front there, and what is far behind it: between the lips, not under a nose.
        const float x = mid.c[0] + 0.45f * cm * (float)i, step = 0.01f * cm;
        // From the upper lip down to the lower one: what is under the chin has none under it.
        float open = 0.f;
        bool lip = false;
        for (float z = mid.c[2] + 1.6f * cm; z > mid.c[2] - 6.5f * cm; z -= step) {
            Hit h;
            const bool hit = bvh_ray(&b, v3(x, mid.c[1] - 8.f * cm, z), v3(0.f, 1.f, 0.f), 30.f * cm, &h), skin = hit && h.t < 9.6f * cm + 0.12f * cm * (float)(i * i);
            if (skin && lip) { most_ = mostf(most_, open / cm * 10.f); open = 0.f; }
            lip |= skin;
            if (lip && !skin) open += step;
        }
    }
    return most_;
}
/// Faces with the 52 shapes: each moves something and what is one side's moves that side; lips lie on each other at rest and, with
/// mouthClose, however far the jaw is down.
static void speaks(unsigned threads, int third) {
    static const struct { const char *kind; double masc, age; uint32_t seed; } WHO[6] = {{"human", .85, 30., 3}, {"human", .1, 28., 9}, {"toon", .5, 30., 1}, {"human", .6, 80., 5}, {"child", .4, 8., 2}, {"ogre", .9, 40., 4}};
    for (int w = third; w < 6; w += 3) {
        Mem own, *m = &own;
        mem_open(m);
        HumanRecipe h = of_kind(WHO[w].kind, 40000);
        h.masc = WHO[w].masc; h.age = WHO[w].age; h.seed = WHO[w].seed;
        for (int k = 0; k < SPEAK_SHAPES; k++) PUSH(m, h.shapes, speak_NAMES[k]);
        const HeadLore *l = skull_lore(m, threads);
        Human o;
        const char *why = NULL;
        SkelBones b;
        if (!whole_make(m, l, &h, (HumanMores){0}, threads, &o, &why) || !human_bones(m, &h, &b, &why)) { puts(why); exit(1); }
        const RHumanFace face = whole_face(m, l, &h, b, threads);
        for (int k = 0; k < SPEAK_SHAPES; k++) {
            float far[2] = {0.f, 0.f}, near_ = 0.f;
            for (size_t i = 0; i < o.parts.n; i++) { const HumanGroup *g = &AT(o.parts, i); for (size_t v = 0; v < g->at.n; v++) { float d = len(AT(AT(g->moves, k).by, v)) / face.cm, x = AT(g->at, v).c[0] / face.cm; if (!isfinite(d)) { puts("a move that is no number"); exit(1); } if (fabsf(x) > 2.2f) SPOT(far, x < 0.f) = mostf(SPOT(far, x < 0.f), d); else if (speak_twin(k) == k || !strncmp(speak_NAMES[k], "mouth", 5) || !strncmp(speak_NAMES[k], "eye", 3)) near_ = mostf(near_, d); } }
            const char *name = speak_NAMES[k];
            size_t n = strlen(name);
            bool moves_mouth = !strcmp(name, "mouthLeft") || !strcmp(name, "mouthRight") || !strncmp(name, "jaw", 3), left = !moves_mouth && !strcmp(name + n - 4, "Left"), right = !moves_mouth && !strcmp(name + n - 5, "Right");
            if (mostf(near_, mostf(far[0], far[1])) < 0.04f) { printf("%s: %s moves nothing: %g cm\n", h.kind, name, mostf(near_, mostf(far[0], far[1]))); exit(1); }
            if ((left && far[1] > 0.12f + 0.12f * far[0]) || (right && far[0] > 0.12f + 0.12f * far[1])) { printf("%s: %s moves %g cm on the left and %g on the right\n", h.kind, name, far[0], far[1]); exit(1); }
            told(far, sizeof far);
        }
        float v[SPEAK_SHAPES] = {0.f}, rest = mouth_open(m, &o, &face, v), wide, shut = 0.f;
        const int jaw = speak_shape("jawOpen"), close = speak_shape("mouthClose");
        v[jaw] = 0.6f;
        wide = mouth_open(m, &o, &face, v);
        for (int k = 1; k < 5; k++) { v[jaw] = v[close] = 0.2f * (float)k; shut = mostf(shut, mouth_open(m, &o, &face, v)); }
        printf("%s, masc %g, %g years: the mouth is open %.1f mm at rest, %.1f with its jaw down, %.1f with its lips shut then\n", h.kind, h.masc, h.age, rest, wide, shut);
        if (((rest > 0.3f || shut > 0.7f) && !brute_of(h.kind)) || wide < 8.f) { puts("lips that do not do as they should"); exit(1); }
        mem_close(m);
    }
}
/// A flag of 40 by 10 squares, two faces, turned by 30 degrees, with four bones along it and one of a pole beside it: both its faces, and its edges as
/// its middle, hang on the same bones by the same shares, and only on those two that are nearest along it.
static int row(void) {
    Mem own, *m = &own; mem_open(m);
    V3s at = {0}; Tris t = {0}; GrowBones bones = {0}; int bad = 0; const float c = cosf(.5f), s = sinf(.5f);
    #define AT_(x, y, z) v3((x) * c - (y) * s, (x) * s + (y) * c, (z))
    for (int side = 0; side < 2; side++) for (int k = 0; k <= 10; k++) for (int i = 0; i <= 40; i++) PUSH(m, at, AT_((float)i * .05f, side ? .002f : -.002f, 2.f + (float)k * .1f));
    for (uint32_t k = 0; k < 10; k++) for (uint32_t i = 0; i < 40; i++) { const uint32_t a = k * 41 + i, b = a + 451; PUSH(m, t, ((Tri){{a, a + 1, a + 42}})); PUSH(m, t, ((Tri){{a, a + 42, a + 41}})); PUSH(m, t, ((Tri){{b, b + 42, b + 1}})); PUSH(m, t, ((Tri){{b, b + 41, b + 42}})); }
    for (uint16_t b = 0; b < 5; b++) { GrowBone one = {.bone = b}; if (b) PUSH(m, one.lines, ((GrowLine){AT_((float)(b - 1) * .5f, 0.f, 2.5f), AT_((float)b * .5f, 0.f, 2.5f)})); else PUSH(m, one.lines, ((GrowLine){AT_(-.05f, 0.f, 0.f), AT_(-.05f, 0.f, 3.f)})); PUSH(m, bones, one); }
    const Mesh mesh = mesh_of_tris(m, at, t); const SharesList w = grow_auto(m, &mesh, bones, 1);
    for (size_t v = 0; v < w.n && !bad; v++) {
        float sum_ = 0.f, mid = 0.f;
        for (size_t k = 0; k < w.p[v].n; k++) { sum_ += w.p[v].p[k].by; mid += w.p[v].p[k].by * ((float)w.p[v].p[k].bone * .5f - .25f); }
        const float x = withinf((float)(v % 41) * .05f, .25f, 1.75f);
        if (w.p[v].n > 2 || fabsf(sum_ - 1.f) > 1e-4f || fabsf(mid - x) > 1e-3f) { printf("point %zu: on %zu bones, %.4f of it, as of %.3f m along where it is at %.3f\n", v, w.p[v].n, (double)sum_, (double)mid, (double)x); bad = 1; }
    }
    if (!bad) printf("%zu points of a flag hang by how far along it they are\n", w.n);
    #undef AT_
    mem_close(m);
    return bad;
}
int main(int n, char **a) {
    if (n > 1 && !strcmp(a[1], "row")) return row();
    unsigned threads = n > 2 ? (unsigned)atoi(a[2]) : 1;
    if (n < 2) return 1;
    if (!strcmp(a[1], "words")) { words(); return 0; }
    if (!strcmp(a[1], "throat")) { throats(threads); return 0; }
    if (!strcmp(a[1], "nape")) { napes(threads, n > 4 ? atoi(a[3]) : 0, n > 4 ? atoi(a[4]) : 6); return 0; }
    if (!strcmp(a[1], "fork")) { forks(threads); return 0; }
    if (!strcmp(a[1], "collar")) { collars(threads); return 0; }
    if (!strcmp(a[1], "stand")) { stand(threads); return 0; }
    if (!strcmp(a[1], "speak")) { speaks(threads, n > 3 ? atoi(a[3]) : 0); return 0; }
    if (!strcmp(a[1], "tail")) { tails(threads); return 0; }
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
