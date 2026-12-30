// Beasts by themselves, with no Rust round them, for the tools check.sh has: some made whole, their hides asked and strewn on, and then what
// nobody should say of a beast.
//   test made <threads> <from> <to>   those kinds      test odd <threads> <n>   n of them with sliders past their ends
//   test saddle <from> <to>   a saddle of each sort on those kinds, on usual ones and on fat, thin, small and large ones: it lies there or is refused with a reason
//   test fly <threads> <n>   flights of a wyvern and a dragon, right and wrong
// run: made 1 0 2
// run: made 2 2 4
// run: made 1 4 6
// run: made 2 6 8
// run: made 1 8 10
// run: made 2 10 12
// run: made 1 12 14
// run: made 2 14 16
// run: made 1 16 18
// run: made 2 18 20
// run: made 1 20 22
// run: made 2 22 24
// run: made 1 24 26
// run: made 2 26 27
// run: odd 1 5
// run: saddle 0 14
// run: saddle 14 27
// run: fly 1 60
// run: gape 6 0 3
// run: gape 6 3 6
// run: gape 6 6 9
// run: gape 6 9 12
// run: gape 6 12 15
// run: gape 6 15 18
// run: gape 6 18 21
// run: gape 6 21 24
// run: gape 6 24 27
// threads: made 4 4 6
#include <stdio.h>
#include <stdlib.h>
#include "beast/pelt.h"
#include "beast/flight.h"
#include "beast/back.h"

static uint64_t sum = 14695981039346656037u;
static void put(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static void num(float x) { uint32_t b; if (x != x) x = 0.f; copy(&b, &x, 4); put(&b, 4); }          // a NaN has a sign that two compilers may not agree on
static void nums(const float *x, size_t n) { for (size_t i = 0; i < n; i++) num(x[i]); }
static uint32_t dice = 7;
static uint32_t die(uint32_t n) { dice = dice * 1664525u + 1013904223u; return (dice >> 8) % n; }
static double part(void) { return (double)die(10000) / 10000.; }

static void coat(Mem *m, const RBeastRecipe *r, V3s at, Tris tris, unsigned threads) {
    RBeast b;
    LooksBeast k;
    const char *why = "";
    if (!beast_painted(m, r, &b, &why)) { put(why, strlen(why)); return; }
    const Pelt *h = beast_pelt(NULL, &b);
    bool ok = beast_looks(&b, &k);
    put(&ok, sizeof ok);
    V3s p = {0}, n = {0};
    for (size_t i = 0; i < at.n; i += 1 + at.n / 300) { PUSH(m, p, AT(at, i)); PUSH(m, n, unit(v3(AT(at, i).c[0], .1f, (float)(i % 3) - .8f))); }
    Floats px = {0};
    for (size_t i = 0; i < at.n; i++) PUSH(m, px, .004f);
    struct { PeltSaid *p; size_t n, cap; } out = {0};
    SIZED(m, out, p.n);
    for (int row = PELT_LIES; row <= PELT_NAP; row++) {
        if (row == 1) continue;                     // no row has that number
        const void *laid = beast_strew(NULL, m, &b, (PeltRow)row, at, tris, px, threads);
        pelt_rows(h, (PeltRow)row, laid, p, n, .002f, out.p);
        for (size_t i = 0; i < p.n; i++) nums(AT(out, i).v, 8);
    }
}
// A face wholly in the middle has its mirror's in its own place: together they are a ribbon with no inside, as the ends of tails were.
static void no_ribbon(const RBeastRecipe *r, const HumanGroup *g) {
    double flat = 0.;
    for (size_t t = 0; t < g->tris.n; t++) {
        const uint32_t *v = AT(g->tris, t).v;
        V3 a = AT(g->at, v[0]), b = AT(g->at, v[1]), c = AT(g->at, v[2]);
        if (fabsf(a.c[0]) + fabsf(b.c[0]) + fabsf(c.c[0]) < 1e-6f) flat += .5 * len(cross(sub(b, a), sub(c, a)));
    }
    // Nor is a tail pinched toward its end: an edge from the middle over it to the middle under it, where all of it meets in a line.
    Mem own;
    mem_open(&own);
    Map3 met = {0};
    int pinched = 0;
    float back = 0.f;
    for (size_t v = 0; v < g->at.n; v++) back = mostf(back, AT(g->at, v).c[1]);
    for (size_t t = 0; t < g->tris.n; t++) for (int e = 0; e < 3; e++) {
        const uint32_t *v = AT(g->tris, t).v, a = v[e], b = v[(e + 1) % 3];
        if (!strcmp(AT(g->mats, t), "Mouth") || AT(g->at, a).c[1] < .8f * back || AT(g->at, AT(g->tris, t).v[(e + 2) % 3]).c[0] > .04f * (float)r->height || len(sub(AT(g->at, a), AT(g->at, b))) < .004f * (float)r->height || fabsf(AT(g->at, a).c[1] - AT(g->at, b).c[1]) > fabsf(AT(g->at, a).c[2] - AT(g->at, b).c[2])) continue;
        if (fabsf(AT(g->at, a).c[0]) + fabsf(AT(g->at, b).c[0]) < 1e-6f && AT(g->at, v[(e + 2) % 3]).c[0] > 1e-6f) pinched += map_set(&own, &met, a < b ? a : b, a < b ? b : a, 0, 1) != UINT32_MAX;
    }
    mem_close(&own);
    if (pinched && !strcmp(AT(g->mats, 0), "Skin")) { printf("%.*s: its skin is pinched to the middle in %d places\n", (int)r->kind.n, r->kind.p, pinched); exit(1); }
    if (flat > 1e-6 * r->height * r->height) { printf("%.*s: %.2f cm2 of %s is a ribbon\n", (int)r->kind.n, r->kind.p, flat * 1e4, AT(g->mats, 0)); exit(1); }
}
// A claw goes with the skin it comes out of, whatever the toe does: what part of its root hangs as the nearest place of the skin does.
static void rooted(const RBeastRecipe *r, const HumanGroup *skin, const HumanGroup *claws) {
    float least_ = 1.f;
    for (size_t v = 0; v < claws->at.n; v++) {
        size_t at = 0;
        float near = 1e9f, same = 0.f;
        for (size_t k = 0; k < skin->at.n; k++) { float d = len(sub(AT(skin->at, k), AT(claws->at, v))); if (d < near) near = d, at = k; }
        if (near > .06f * (float)r->height) continue;
        Shares a = AT(claws->hang, v), b = AT(skin->hang, at);
        for (size_t i = 0; i < a.n; i++) for (size_t j = 0; j < b.n; j++) if (AT(a, i).bone == AT(b, j).bone) same += leastf(AT(a, i).by, AT(b, j).by);
        least_ = leastf(least_, same);
    }
    if (least_ < .6f) { printf("%.*s: a claw hangs as its skin does by %.2f only\n", (int)r->kind.n, r->kind.p, (double)least_); exit(1); }
}
static void made(const RBeastRecipe *r, HumanMores more, unsigned threads, bool may_fail) {
    Mem own, *m = &own;
    mem_open(m);
    Human o;
    const char *why = "";
    if (!beast_make(m, r, more, threads, &o, &why)) {
        if (!may_fail) { printf("%.*s: %s\n", (int)r->kind.n, r->kind.p, why); exit(1); }
        put(why, strlen(why));
        mem_close(m);
        return;
    }
    size_t tris = 0;
    for (size_t i = 0; i < o.parts.n; i++) {
        const HumanGroup *g = &AT(o.parts, i);
        tris += g->tris.n;
        if (!may_fail && g->tris.n) no_ribbon(r, g);
        if (!may_fail && g->mats.n && !strcmp(AT(g->mats, 0), "Claw")) rooted(r, &AT(o.parts, 0), g);
        for (size_t v = 0; v < g->at.n; v++) nums(AT(g->at, v).c, 3);
        put(g->tris.p, g->tris.n * sizeof *g->tris.p);
        if (g->hang.n != g->at.n || g->mats.n != g->tris.n || g->moves.n != r->shapes.n) { puts("a group that lacks some"); exit(1); }
        for (size_t v = 0; v < g->hang.n; v++) for (size_t k = 0; k < AT(g->hang, v).n; k++) if (AT(AT(g->hang, v), k).bone >= o.names.n) { puts("a bone that is not there"); exit(1); }
    }
    // What it has of horn, its back's spines too, is painted as horn.
    RBeast b;
    LooksBeast looks;
    if (!may_fail && beast_painted(m, r, &b, &why) && beast_looks(&b, &looks)) for (size_t i = 0; i < o.parts.n; i++) {
        const HumanGroup *g = &AT(o.parts, i);
        if (g->mats.n && !strcmp(AT(g->mats, 0), "Horn") && !looks.horned) { printf("%.*s: horn that nothing paints\n", (int)r->kind.n, r->kind.p); exit(1); }
    }
    if (o.parts.n) coat(m, r, AT(o.parts, 0).at, AT(o.parts, 0).tris, threads);
    printf("%.*s: %zu triangles in %zu groups, %016llx\n", (int)r->kind.n, r->kind.p, tris, o.parts.n, (unsigned long long)sum);
    mem_close(m);
}
static void bend(const Figure *f, Pose p, const size_t limb[3], V3 to, const V3 *pole, float by, float soft) {
    (void)f; (void)pole; (void)soft;
    AT(p, limb[1]).r = quat_norm(quat_mul(AT(p, limb[1]).r, quat_axis(v3(1.f, 0.f, 0.f), to.c[2] * by)));
}
static void fly(int many) {
    Mem own, *m = &own;
    mem_open(m);
    static const char *const PARTS[8] = {"hover", "flap", "glide", "take_off", "land", "forward", "backward", ""};
    size_t good = 0;
    for (int i = 0; i < many; i++) {
        RBeastRecipe r;
        SkelBones b;
        Figure f = {.name = "body"};
        const char *why = "";
        if (!beast_of(die(9) ? die(2) ? "dragon" : "wyvern" : "dog", &r) || !beast_bones(m, &r, &b, &why) || !skel_hang(m, b, (NearAsk){0}, &f.joints, &why)) { puts(why); exit(1); }
        FlightGear g = {.rest = rig_stands(m, &f), .head = rig_joint(&f, "head"), .bend = bend};
        for (size_t j = 0; j < f.joints.n; j++) {
            const char *name = AT(f.joints, j).name;
            if (!strncmp(name, "spine", 5)) PUSH(m, g.spine, j);
            if (!strncmp(name, "neck", 4)) PUSH(m, g.neck, j);
            if (!strncmp(name, "tail", 4)) PUSH(m, g.tail, j);
            if (!strncmp(name, "wing_", 5)) PUSH(m, g.wings, ((FlightWing){j, strstr(name, "_r") ? -1.f : 1.f, (FlightPart)(g.wings.n % 4), quat_axis(v3(0.f, 1.f, 0.f), .7f)}));
        }
        Clip c = {.name = "fly", .fps = 24.f, .looped = die(2)};
        for (uint32_t k = die(4); k; k--) { Floats w = {0}; PUSH(m, w, .5f); PUSH(m, c.morphs, w); PUSH(m, c.frames, rig_rest(m, &f)); }
        const char *word = PARTS[die(8)];
        RRoam how = {.how = ROAM_HOW_FLY, .part = {word, strlen(word)}, .travel = die(2)};
        if (!die(3)) { how.seconds.is = true; how.seconds.v = 9. * part(); }
        if (!die(3)) { how.high.is = true; how.high.v = 20. * part(); }
        if (!die(9)) { how.bank.is = true; how.bank.v = (double)NAN; }
        if (flight_fly(m, &f, &g, &c, &how, die(2), &why)) {
            good++;
            for (size_t k = 0; k < c.frames.n; k++) for (size_t j = 0; j < f.joints.n; j++) { nums(AT(AT(c.frames, k), j).t.c, 3); nums(AT(AT(c.frames, k), j).r.c, 4); }
            if (c.morphs.n && c.morphs.n != c.frames.n) { puts("a frame without its morphs"); exit(1); }
        } else put(why, strlen(why));
    }
    mem_close(m);
    printf("%zu of %d flown, %016llx\n", good, many, (unsigned long long)sum);
}
/// A jaw that opens opens a mouth: no face of the skin goes half with it, or the lips were not parted there and it is a rag from one to the other.
static void gape(unsigned threads, int from, int to) {
    static const double OF[6][3] = {{1., 1., 36000.}, {0., 1., 36000.}, {1., 1., 6000.}, {0., .6, 14000.}, {0., 1.5, 60000.}, {.5, 1.2, 24000.}};     // fur, muzzle, tris
    int bad = 0;
    for (int k = from; k < to; k++) for (int i = 0; i < 6; i++) {
        Mem own, *m = &own;
        mem_open(m);
        RBeastRecipe r;
        Human o;
        const char *why = "";
        if (!beast_of(beast_EVERY[k]->name, &r)) exit(1);
        r.fur = OF[i][0], r.muzzle = OF[i][1], r.tris = (uint32_t)OF[i][2];
        PUSH(m, r.shapes, ((Text){"jaw_open", 8}));
        if (!beast_make(m, &r, (HumanMores){0}, threads, &o, &why)) { printf("%s fur %g muzzle %g tris %u: %s\n", beast_EVERY[k]->name, r.fur, r.muzzle, r.tris, why); bad++; mem_close(m); continue; }
        const HumanGroup *g = &AT(o.parts, 0);
        const V3s by = AT(g->moves, 0).by;
        float wide = 0.f, drawn = 0.f;
        for (size_t v = 0; v < by.n; v++) wide = mostf(wide, len(AT(by, v)));
        for (size_t t = 0; t < g->tris.n; t++) if (strcmp(AT(g->mats, t), "Mouth")) for (int e = 0; e < 3; e++) { const uint32_t *v = AT(g->tris, t).v; drawn = mostf(drawn, len(sub(AT(by, v[e]), AT(by, v[(e + 1) % 3])))); }
        if (drawn > .45f * wide) { printf("%s fur %g muzzle %g tris %u: a face is drawn out over %.2f of the gape\n", beast_EVERY[k]->name, r.fur, r.muzzle, r.tris, (double)(drawn / wide)); bad++; }
        // Nor does the floor of a mouth go down through the skin under it: right over that it goes as far as that does.
        Flags skin = {0};
        SIZED(m, skin, g->at.n);
        FILL(skin, 0);
        for (size_t t = 0; t < g->tris.n; t++) for (int e = 0; e < 3; e++) AT(skin, AT(g->tris, t).v[e]) |= strcmp(AT(g->mats, t), "Mouth") ? 1 : 2;
        int through = 0;
        for (size_t v = 0; v < g->at.n; v++) if (AT(skin, v) == 2 && len(AT(by, v)) > .5f * wide) {
            float near = .006f * (float)r.height;
            size_t on = SIZE_MAX;
            for (size_t w = 0; w < g->at.n; w++) if (AT(skin, w) & 1) { float d = len(sub(AT(g->at, w), AT(g->at, v))); if (d < near) near = d, on = w; }
            through += on != SIZE_MAX && len(AT(by, v)) > 1.1f * len(AT(by, on));
        }
        if (through > 12) { printf("%s fur %g muzzle %g tris %u: %d places of its mouth go through its chin\n", beast_EVERY[k]->name, r.fur, r.muzzle, r.tris, through); bad++; }
        mem_close(m);
    }
    printf("%d mouths of %d are not whole\n", bad, 6 * (to - from));
    if (bad) exit(1);
}
/// Whoever carries wears its saddle on its skin, all three sorts; who cannot is refused with a reason, whatever its size.
static void saddle(int from, int to) {
    static const double OF[4][5] = {{1., .5, .5, 1., 1.}, {1., 1., 1., .8, 1.}, {1., 0., 0., 1.25, .7}, {.2, .5, .5, 1., 3.}};
    int bad = 0, lies = 0, no = 0;
    for (int k = from; k < to; k++) for (int i = 0; i < 4; i++) {
        Mem own, *m = &own;
        mem_open(m);
        RSaddle s = {.kind = {"riding", 6}, .size = {.is = i == 1 || i == 2, .v = OF[i][4]}, .stirrups = true, .bags = true};
        if (!beast_of(beast_EVERY[k]->name, &s.on)) exit(1);
        s.on.height *= OF[i][0], s.on.bulk = OF[i][1], s.on.muscle = OF[i][2], s.on.legs = OF[i][3];
        TackBack b;
        const char *why = NULL;
        if (!beast_back_of(m, &s.on, 2, &b, &why)) { if (!why || !*why) { printf("%s: refused without a word\n", beast_EVERY[k]->name); bad++; } no++; mem_close(m); continue; }
        for (int j = 0; j < TACK_KINDS; j++) {
            s.kind = (Text){TACK_KIND[j], strlen(TACK_KIND[j])};
            TackSpots at;
            if ((why = tack_fits(m, &s, &b, &at))) {
                if (!*why) { printf("%s, a %s saddle: refused without a word\n", beast_EVERY[k]->name, TACK_KIND[j]); bad++; }
                // One of the size it names lies there.
                const char *said_ = strstr(why, "size=0"), *second = NULL;
                RSaddle o = s;
                if (said_) o.size = (RRealOpt){true, atof(said_ + 5)};
                if (said_ && (second = tack_fits(m, &o, &b, &at))) { printf("%s, a %s saddle: %s; and then: %s\n", beast_EVERY[k]->name, TACK_KIND[j], why, second); bad++; }
                no++;
                continue;
            }
            for (uint8_t q = 0; q < TACK_PARTS; q++) {
                s.part = q;
                if (!tack_has(&s, q)) continue;
                Mesh out = {0};
                if ((why = tack_make(m, &s, &b, 2, &out)) || (why = mesh_wrong(&out))) { printf("%s, a %s saddle's %s: %s\n", beast_EVERY[k]->name, TACK_KIND[j], TACK_MATS[q], why); bad++; continue; }
                num((float)out.corners.n);
            }
            lies++;
        }
        mem_close(m);
    }
    printf("%d saddles lie, %d are refused, %d are not right\n", lies, no, bad);
    if (bad) exit(1);
}
int main(int n, char **a) {
    if (n < 4) return 1;
    unsigned threads = (unsigned)atoi(a[2]);
    if (!strcmp(a[1], "gape")) { gape(threads, atoi(a[3]), n > 4 ? atoi(a[4]) : 12); return 0; }
    if (!strcmp(a[1], "saddle")) { saddle(atoi(a[2]), atoi(a[3])); return 0; }
    if (!strcmp(a[1], "fly")) { fly(atoi(a[3])); return 0; }
    Mem own, *m = &own;
    mem_open(m);
    RBeastRecipe r;
    if (beast_of("nobody", &r)) return 1;
    if (!strcmp(a[1], "made")) for (int k = atoi(a[3]); k < atoi(a[4]); k++) {
        if (!beast_of(beast_EVERY[k]->name, &r)) return 1;
        r.tris = 6000;
        r.strands = k % 2;
        for (int s = 0; s < BEAST_SHAPES; s++) PUSH(m, r.shapes, ((Text){beast_SHAPES[s], strlen(beast_SHAPES[s])}));
        made(&r, (HumanMores){0}, threads, false);
    } else for (int i = 0; i < atoi(a[3]); i++) {
        if (!beast_of(beast_EVERY[die(BEAST_ALL)]->name, &r)) return 1;
        double *const all[13] = {&r.bulk, &r.muscle, &r.age, &r.legs, &r.neck, &r.head, &r.muzzle, &r.ears, &r.tail, &r.claws, &r.fur, &r.horns, &r.wings};
        for (int k = 0; k < 13; k++) if (die(2)) *all[k] = .3 + part() * 2.2;
        if (!die(3)) *all[die(13)] = (double[]){0., -1., 4., 1e-9}[die(4)];
        r.height *= .1 + part() * 3.;
        r.tris = (uint32_t[]){0, 700, 6000}[die(3)];
        r.seed = die(1000);
        r.strands = die(2);
        r.solid = die(2);
        PUSH(m, r.shapes, ((Text){"no such", 7}));
        if (!die(5)) r.kind = (Text){"wulf", 4};
        HumanMores more = {0};
        if (i % 2) PUSH(m, more, ((HumanMore){.at = {{0.f, 0.f, (float)r.height}}, .r = {{.05f, .05f, .05f}}, .turn = {{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}}, .bone = i % 4 == 1 ? "spine_02" : "nobone", .melt = .01f, .mat = "Skin"}));
        made(&r, more, threads, true);
    }
    // One that is to melt in over ten kilometres asks for a grid nobody has room for: that ended the program.
    HumanMores more = {0};
    Human o;
    const char *why = "";
    if (!beast_of("wolf", &r)) return 1;
    PUSH(m, more, ((HumanMore){.at = {{0.f, 0.f, .6f}}, .r = {{.05f, .05f, .05f}}, .turn = {{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}}, .bone = "spine_02", .melt = 1e4f, .mat = "Skin"}));
    if (beast_make(m, &r, more, threads, &o, &why) || !strstr(why, "melt= are in metres")) { printf("an egg melted in over 10 km: %s\n", why); exit(1); }
    mem_close(m);
    return 0;
}
