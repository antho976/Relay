// Robots by themselves, with no Rust round them, for the checkers:
//   test all <threads>   every kind built coarse, its meshes, every clip, its rams and hoses laid, its boxes, its paint, in one number
//   test bad <n>         n of them spoilt: numbers that are none, sizes of nothing, names nobody has, letters that cannot be written
// run: all 1
// run: bad 14
// run: shut 4
//   test shut <threads>  each as large as it is meant: no back of anything seen from round it, for with one an export is refused; and its frame painted
// threads: all 8
#include <stdio.h>
#include <stdlib.h>
#include "mech/kit.h"
#include "stuff/made.h"
#include "over/over.h"
#include "rig/motion.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t sum = 14695981039346656037u;
static size_t robots, meshes, refused, frames;
static void put(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static void num(double x) { uint64_t b; if (x != x) x = 0.; memcpy(&b, &x, 8); put(&b, 8); }          // a NaN has a sign that two compilers may not agree on
static void three(V3 v) { for (int k = 0; k < 3; k++) num((double)v.c[k]); }
static void hear(const char *w) { if (w) put(w, strlen(w)); }
static bool spoil;
static double sp(uint32_t *s, double x) { static const double BAD[8] = {0., -1., 1e30, -1e30, NAN, INFINITY, -INFINITY, 1e-30}; return spoil && next(s) % 12 == 0 ? BAD[next(s) % 8] : x; }

/// Every letter a box with a hole.
static const char *written(void *of, Mem *m, const char *text, double size, const char *font, double spacing, double align, double wide, void *out) {
    ForgeLetters l = {0}; (void)font; (void)spacing; (void)align; (void)wide;
    if (*(const bool *)of) return "no such letters";
    for (size_t i = 0; text[i]; i++) {
        ForgeLetter a = {0}; D2s hole = {0}; double x = ((double)i - 1.) * size * .7, w = size * .3, h = size * .5;
        PUSH(m, a.outer, ((D2){{x - w, 0.}})); PUSH(m, a.outer, ((D2){{x + w, 0.}})); PUSH(m, a.outer, ((D2){{x + w, h * 2.}})); PUSH(m, a.outer, ((D2){{x - w, h * 2.}}));
        PUSH(m, hole, ((D2){{x - w * .5, h * .5}})); PUSH(m, hole, ((D2){{x - w * .5, h * 1.5}})); PUSH(m, hole, ((D2){{x + w * .5, h * 1.5}})); PUSH(m, hole, ((D2){{x + w * .5, h * .5}}));
        PUSH(m, a.holes, hole); PUSH(m, l, a);
    }
    memcpy(out, &l, sizeof l);
    return NULL;
}
static size_t place_of(const MechBones *b, const char *n) { for (size_t i = 0; n && i < b->n; i++) if (!strcmp(b->p[i].name, n)) return i; return NO_BONE; }

static void one(uint32_t *s, const char *kind, double height, uint32_t tris, const char *number, uint32_t legs, unsigned threads) {
    Mem mem, *m = &mem; mem_open(m); const char *why = NULL; bool mute = spoil && next(s) % 3 == 0; ForgeNeeds needs = {threads, &mute, written};
    RRobot r = {.kind = recipe_words(kind), .height = height, .tris = tris, .number = recipe_words(number), .legs = legs}; const MechBuilt *b = mech_built(m, &r, &needs); Figure f = {.name = kind};
    robots++;
    for (size_t i = 0; i < b->bones.n; i++) {
        const MechBone *x = &b->bones.p[i]; size_t up = place_of(&b->bones, x->parent); Trs at = {.t = up == NO_BONE ? x->at : sub(x->at, b->bones.p[up].at), .r = STILL, .s = {{1.f, 1.f, 1.f}}};
        PUSH(m, f.joints, ((Joint){.name = x->name, .parent = up, .rest = at})); hear(x->name); three(x->at); three(x->sink);
    }
    for (uint32_t i = 0; i < 11; i++) {
        Mesh one_; RRobotPiece p = {r, MECH_WHOLE + i}; hear(mech_made_of(&p, b));
        if (!mech_make(m, p.piece, b, threads, &one_, &why)) { hear(why); refused++; continue; }
        meshes++; for (size_t k = 0; k < one_.at.n; k += 7) three(one_.at.p[k]);
        if (i == 0) f.mesh = one_;
    }
    for (uint32_t i = 0; i <= b->parts.n; i += 9) { Mesh one_; if (mech_make(m, i, b, threads, &one_, &why)) { meshes++; num((double)one_.at.n); } else { hear(why); refused++; } }
    if (mech_make(m, (uint32_t)b->parts.n, b, threads, &f.mesh, &why)) give_up("a part there is not");
    for (size_t i = 0; i < f.mesh.at.n; i++) { Hang h = {0}; h.c[0] = (Share){(uint16_t)(i / 40 % f.joints.n), i % 11 ? 1.f : .5f}; PUSH(m, f.skin, h); }
    MechBoxes boxes = mech_boxes(m, &f); for (size_t i = 0; i < boxes.n; i++) { hear(boxes.p[i].bone); three(boxes.p[i].at); three(boxes.p[i].half); }
    JsonOut o = json_out(m, false); mech_collision(m, &f, &o); put(o.to.p, o.to.n);
    for (size_t a = 0; a < 4; a++) {
        double speed = sp(s, 1.5), much = sp(s, 1.); MechAsk ask = {.has_speed = a == 1, .speed = speed, .has_seconds = spoil || a % 2, .seconds = spoil ? .5 : 1.4, .much = much, .travel = a == 1};
        MechMoved c = mech_moved(m, &r, b, mech_ACTS[a].name, &ask, 12.); size_t n = c.keys.n ? c.keys.p[0].keys.n : 0; Clip clip = {.name = "c", .fps = 12.f};
        num(c.seconds); for (size_t i = 0; i < c.cues.n; i++) { hear(c.cues.p[i].name); num(c.cues.p[i].at); }
        for (size_t i = 0; i < n; i++) {
            Pose p = {0}; for (size_t j = 0; j < f.joints.n; j++) PUSH(m, p, f.joints.p[j].rest);
            for (size_t j = 0; j < c.keys.n; j++) {
                const MechKey *k = &AT(c.keys.p[j].keys, i); Trs *t = &AT(p, place_of(&b->bones, c.keys.p[j].bone)); num(k->t);
                for (int q = 0; q < 3; q++) { num(k->rot.c[q]); num(k->at.c[q]); }
                if (k->turns) t->r = quat_euler(k->rot);
                if (k->goes) t->t = add(t->t, v3((float)k->at.c[0], (float)k->at.c[1], (float)k->at.c[2]));
            }
            PUSH(m, clip.frames, p); frames++;
        }
        mech_rams(m, &f, &clip);
        for (size_t i = 0; i < clip.frames.n; i++) for (size_t j = 0; j < f.joints.n; j++) { Trs *t = &clip.frames.p[i].p[j]; three(t->t); for (int q = 0; q < 4; q++) num((double)t->r.c[q]); }
    }
    double x[6]; for (int i = 0; i < 6; i++) x[i] = sp(s, .15 * (i + 1));
    MechCoat coat = {.paint = d3(x[0], .4, .2), .trim = d3(.5, .1, .1), .mark = d3(1., 1., 1.), .glow = d3(x[1], x[5], .4), .wear = x[2], .dirt = x[3], .seed = next(s)};
    RTexture t = mech_texture(m, &r, b, &coat, (RSpan){0}); num((double)t.mats.n); num((double)t.over.n); num((double)t.size); hear(mech_glow(m, &coat)); num((double)mech_stuffs(m, &coat, (RSpan){0}).n);
    mem_close(m);
}

static size_t is_shut(const char *kind, double height, unsigned threads) {
    Mem mem, *m = &mem; mem_open(m); const char *why = NULL; bool mute = false; ForgeNeeds needs = {threads, &mute, written}; size_t bad = 0;
    RRobot r = {.kind = recipe_words(kind), .height = height, .tris = 120000, .number = recipe_words("07"), .legs = 8}; const MechBuilt *b = mech_built(m, &r, &needs);
    Figure f = {.name = kind}; PUSH(m, f.joints, ((Joint){.name = "root", .parent = NO_BONE, .rest = trs_at(v3(0.f, 0.f, 0.f))})); V3s at = {0}; Ids from = {0}, corners = {0}, mat = {0}; Data d = {.kind = OF_U32};
    for (uint32_t i = 0; i < b->parts.n; i++) {
        Mesh one_; if (!mech_make(m, i, b, threads, &one_, &why)) give_up(why);
        uint32_t first = (uint32_t)at.n; RRobotPiece p = {r, i}; PUSH(m, f.mats, mech_made_of(&p, b));
        for (size_t k = 0; k < one_.at.n; k++) { Hang h = {0}; h.c[0] = (Share){0, 1.f}; PUSH(m, f.skin, h); PUSH(m, at, one_.at.p[k]); }
        for (size_t k = 0; k < faces_of(&one_); k++) { PUSH(m, from, (uint32_t)(corners.n + one_.from.p[k])); PUSH(m, mat, i); }
        for (size_t k = 0; k < one_.corners.n; k++) PUSH(m, corners, one_.corners.p[k] + first);
    }
    PUSH(m, from, (uint32_t)corners.n); f.mesh = mesh_of_faces(m, at, from, corners); d.u32 = mat; mesh_set(m, &f.mesh, "mat", BY_FACE, &d);
    BrokenWhole w = broken_whole(m, &f, threads); BrokenSpots spots = broken_check(m, &w, NULL, threads);
    for (size_t i = 0; i < spots.n; i++) if (spots.p[i].kind == BROKEN_BACK && spots.p[i].cm2 >= 5.f) { bad++; printf("%s: %s\n", kind, broken_finding(m, &w, &spots.p[i], NULL, 1).message); }
    mem_close(m);
    return bad;
}

/// The frame of a robot is painted as its plates are: as a bare stuff it was all blots of grime.
static size_t frame_is_bare(const char *kind, double height) {
    Mem mem, *m = &mem; mem_open(m); bool mute = false; ForgeNeeds needs = {1, &mute, written}; size_t bad = 1;
    RRobot r = {.kind = recipe_words(kind), .height = height, .tris = 20000, .number = recipe_words("07"), .legs = 8}; const MechBuilt *b = mech_built(m, &r, &needs);
    MechCoat coat = {.paint = d3(.4, .4, .2), .trim = d3(.5, .1, .1), .mark = d3(1., 1., 1.), .glow = d3(.1, .8, .4), .wear = .3, .dirt = .3, .seed = 3};
    RTexture t = mech_texture(m, &r, b, &coat, (RSpan){0}); RU8RealOpt grain = made_grain("paint", 1.);
    EACH(RTextMat, x, t.mats) if (recipe_is(x.a, "Frame")) EACH(RLayer, l, x.b.layers) if (l.grain.is && l.grain.v.a == grain.v.a) bad = 0;
    if (bad) printf("%s: its frame is bare\n", kind);
    mem_close(m);
    return bad;
}

int main(int n, char **a) {
    if (n < 3) return 1;
    unsigned many = (unsigned)atoi(a[2]); uint32_t s = 7;
    if (!strcmp(a[1], "all")) {
        for (int i = 0; i < 4; i++) one(&s, mech_KINDS[i].name, mech_KINDS[i].height, mech_least(mech_KINDS[i].name), "07", 8, many);
        one(&s, "spider", 2., 1, "A", 4, many); one(&s, "spider", 2., 1, "A", 6, many); one(&s, "drone", 1., 60000, "", 8, many);
    } else if (!strcmp(a[1], "bad")) {
        static const char *const KINDS[] = {"drone", "spider", "humanoid", "mech", "", "Mech", "teapot"}, *const NUMBERS[] = {"", " ", "0123456789", "\xc3\xa9", "\x01"}; static const uint32_t LEGS_[] = {8, 4, 6, 0, 7, 1u << 31};
        spoil = true;
        for (unsigned i = 0; i < many; i++) { s = 1000u + i; double h = sp(&s, 1.); const char *said = NUMBERS[next(&s) % 5]; uint32_t legs = LEGS_[next(&s) % 6]; one(&s, KINDS[i % 7], h, 1, said, legs, 1); }
    } else if (!strcmp(a[1], "shut")) {
        size_t open = 0;
        for (int i = 0; i < 4; i++) open += is_shut(mech_KINDS[i].name, mech_KINDS[i].height, many) + frame_is_bare(mech_KINDS[i].name, mech_KINDS[i].height);
        printf("%zu open\n", open);
        return open != 0;
    } else return 1;
    printf("%zu robots, %zu meshes, %zu frames, %zu refused, %016llx\n", robots, meshes, frames, refused, (unsigned long long)sum);
    return 0;
}
