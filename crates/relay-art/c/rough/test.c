// Forms by themselves, with no recipe round them: every kind in every stance and every part of it, then what nobody should say of one.
//   test say                          each kind's stances, parts, sliders and named places
//   test all <threads> <from> <to>    those kinds: shut bodies, on the floor, each named place at the skin
//   test one <threads> <kind> <pose>    one, by its number
//   test odd <threads> <n>            n of them with sliders anywhere they may be, bones turned any way, words that are none
// Every kind: all 2 0 26, some four minutes for each six of them under the checkers. Here one of each maker.
// run: say
// run: all 2 0 1
// run: all 1 16 17
// run: all 2 18 24
// run: one 2 24 sit
// run: all 1 25 26
// run: odd 1 3
// threads: all 4 0 1
#include <stdio.h>
#include <stdlib.h>
#include "rough/in.h"

static uint64_t sum = 14695981039346656037u;
static void put(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static void nums(const float *x, size_t n) { for (size_t i = 0; i < n; i++) { uint32_t b; float v = x[i] != x[i] ? 0.f : x[i]; copy(&b, &v, 4); put(&b, 4); } }
static uint32_t dice = 11;
static uint32_t die(uint32_t n) { dice = dice * 1664525u + 1013904223u; return (dice >> 8) % n; }
static float part(void) { return (float)die(10000) / 10000.f; }
static int bad = 0;
static void wrong(const RoughAsk *a, const char *what) { printf("%s %s %s: %s\n", a->kind, a->pose, a->part, what); bad++; }
/// About how far a place is from what the steps are: 0 inside a ball or a limb, by the nearest point of a body or a leaf's rim.
static float off(const RoughSteps *s, V3 p) {
    float best = 1e9f;
    for (size_t i = 0; i < s->n; i++) {
        const RoughStep *x = &AT(*s, i);
        if (x->cut || x->keep) continue;
        if (x->is == ROUGH_BODY) for (size_t k = 0; k < x->body->at.n; k++) best = leastf(best, len(sub(p, AT(x->body->at, k))));
        for (size_t k = 0; k < x->at.n; k++) {
            float r = x->is == ROUGH_LIMB || x->is == ROUGH_BALL ? mostf(AT(x->by, k).c[0], AT(x->by, k).c[1]) : x->thick;
            V3 a = AT(x->at, k), b = k + 1 < x->at.n && x->is != ROUGH_BALL ? AT(x->at, k + 1) : a, ab = sub(b, a);
            float t = dot(ab, ab) > 0.f ? withinf(dot(sub(p, a), ab) / dot(ab, ab), 0.f, 1.f) : 0.f;
            best = leastf(best, mostf(len(sub(p, add(a, mul(ab, t)))) - r, 0.f));
        }
    }
    return best;
}
static void made(const RoughAsk *a, unsigned threads, bool strict) {
    Mem own, *m = &own;
    mem_open(m);
    RoughSteps s = {0};
    RoughSpots at = {0};
    const char *why = "";
    if (!rough_spots(m, a, &at, &why) || !rough_steps(m, a, threads, &s, &why)) { put(why, strlen(why)); if (strict) wrong(a, why); if (!why[0]) wrong(a, "refused without a word"); mem_close(m); return; }
    float low = 1e9f, high = -1e9f, from = 1e9f, to = -1e9f;
    for (size_t i = 0; i < s.n; i++) {
        const RoughStep *x = &AT(s, i);
        const V3s *of = x->is == ROUGH_BODY ? &x->body->at : &x->at;
        for (size_t k = 0; k < of->n; k++) { V3 p = AT(*of, k); if (!(len(p) < 1e4f)) { wrong(a, "a place that is none"); break; } nums(p.c, 3);
            float r = x->is == ROUGH_BALL ? AT(x->by, k).c[2] : x->is == ROUGH_LIMB ? leastf(AT(x->by, k).c[0], AT(x->by, k).c[1]) : 0.f;
            if (!x->cut && !x->keep) low = leastf(low, p.c[2] - r), high = mostf(high, p.c[2] + r), from = leastf(from, p.c[1]), to = mostf(to, p.c[1]); }
        for (size_t k = 0; k < x->by.n; k++) nums(AT(x->by, k).c, 3);
        if (x->is != ROUGH_BODY) continue;
        const char *w = mesh_wrong(x->body);
        if (w) { wrong(a, w); continue; }
        const Report r = mesh_report(x->body, threads);
        // Two pieces that touch along an edge are still each shut.
        if (r.open || r.flipped) { char t[120]; snprintf(t, sizeof t, "step %zu has %zu open edges, %zu crowded and %zu flipped", i, r.open, r.crowded, r.flipped); wrong(a, t); }
        if (strict && !(r.volume > 0.)) { char t[80]; snprintf(t, sizeof t, "step %zu of %zu is turned inside out: %g of %zu", i, s.n, r.volume, r.faces); wrong(a, t); };
    }
    if (!s.n) wrong(a, "nothing was made");
    float size = mostf(high - low, to - from);
    if (strict && !a->part[0] && fabsf(low) > 0.06f * size) { char t[80]; snprintf(t, sizeof t, "its lowest is %g of its height off the floor", (double)(low / size)); wrong(a, t); }
    float far_ = 0.f; const char *most = "";
    for (size_t i = 0; i < at.n; i++) {
        nums(AT(at, i).at.c, 3);
        for (size_t k = 0; k < i; k++) if (!strcmp(AT(at, k).name, AT(at, i).name)) wrong(a, "two places of one name");
        float o = off(&s, AT(at, i).at);
        if (o > far_) far_ = o, most = AT(at, i).name;
    }
    if (!at.n) wrong(a, "no places");
    if (strict && far_ > (a->part[0] ? 0.11f : 0.06f) * size) { char t[120]; snprintf(t, sizeof t, "%s is %g m off what there is", most, (double)far_); wrong(a, t); }
    mem_close(m);
}
static void say(Mem *m) {
    for (size_t i = 0; i < rough_MANY; i++) {
        const char *k = rough_KINDS[i];
        const RoughNames poses = rough_poses(m, k), parts = rough_parts(m, k);
        const RoughSliders all = rough_sliders(m, k);
        printf("%s:", k);
        for (size_t j = 0; j < poses.n; j++) printf(" %s", AT(poses, j));
        printf(" |");
        for (size_t j = 0; j < parts.n; j++) printf(" %s", AT(parts, j));
        printf(" |");
        for (size_t j = 0; j < all.n; j++) { const RoughSlider *l = &AT(all, j); printf(" %s %g..%g %g", l->name, (double)l->least, (double)l->most, (double)l->usual); if (!(l->least <= l->usual && l->usual <= l->most)) { printf(" (its usual is past its ends)"); bad++; } }
        printf(" |");
        RoughSpots at = {0};
        const char *why = "";
        const RoughAsk a = {.kind = k, .part = "", .pose = "stand", .like = ""};
        if (!rough_spots(m, &a, &at, &why)) { puts(why); bad++; }
        for (size_t j = 0; j < at.n; j++) printf(" %s", AT(at, j).name);
        puts("");
    }
}
int main(int n, char **v) {
    if (n < 2) return 2;
    Mem own, *m = &own;
    mem_open(m);
    unsigned threads = n > 2 ? (unsigned)atoi(v[2]) : 1;
    int many = 0;
    if (!strcmp(v[1], "say")) say(m);
    else if (!strcmp(v[1], "all") && n > 4) for (int i = atoi(v[3]); i < atoi(v[4]); i++) {
        const char *k = rough_KINDS[i];
        const RoughNames poses = rough_poses(m, k), parts = rough_parts(m, k);
        for (size_t j = 0; j < poses.n; j++) { RoughAsk a = {.kind = k, .part = "", .pose = AT(poses, j), .like = "", .jaw = j % 2 ? 0.6f : 0.f}; made(&a, threads, true); many++; }
        for (size_t j = 0; j < parts.n; j++) { RoughAsk a = {.kind = k, .part = AT(parts, j), .pose = "stand", .like = "", .jaw = 0.4f, .height = 1.f}; made(&a, threads, true); many++; }
    } else if (!strcmp(v[1], "one") && n > 4) {
        const RoughAsk a = {.kind = rough_KINDS[atoi(v[3])], .part = "", .pose = v[4], .like = "", .jaw = 0.5f};
        made(&a, threads, true);
        many++;
    } else if (!strcmp(v[1], "odd") && n > 3) for (; many < atoi(v[3]); many++) {
        const char *k = rough_KINDS[die((uint32_t)rough_MANY)];
        const RoughNames poses = rough_poses(m, k), parts = rough_parts(m, k), bones = rough_bones(m, k);
        const RoughSliders all = rough_sliders(m, k);
        RoughAsk a = {.kind = k, .pose = AT(poses, die((uint32_t)poses.n)), .part = parts.n && !die(3) ? AT(parts, die((uint32_t)parts.n)) : "", .like = "", .height = part() * 3.f, .jaw = part(), .seed = die(9)};
        for (size_t j = 0; j < all.n; j++) { const RoughSlider *l = &AT(all, j); float t = (float[]){0.f, 1.f, part()}[die(3)]; if (die(2)) PUSH(m, a.sets, ((RoughSet){l->name, l->least + (l->most - l->least) * t})); }
        for (uint32_t j = die(5); j-- > 0 && bones.n;) { const uint32_t b = die((uint32_t)bones.n); const float x = part(), y = part(), z = part(); PUSH(m, a.turns, ((RoughTurn){AT(bones, b), v3(x * 720.f - 360.f, y * 90.f, z * 90.f)})); }
        made(&a, threads, false);
        // What is no ask is told, not made.
        RoughAsk no[7] = {a, a, a, a, a, a, a};
        no[0].kind = "hounds"; no[1].pose = "fly"; no[2].part = "elbow"; no[3].height = -1.f; no[4].jaw = 0.f / (float)(many - many); no[5].height = 1e9f;
        no[6].sets = (RoughSets){0}; PUSH(m, no[6].sets, ((RoughSet){"bulk", 1e9f}));
        for (int j = 0; j < 7; j++) { RoughSpots at = {0}; const char *why = NULL; if (rough_spots(m, &no[j], &at, &why) || !why) wrong(&no[j], "taken, though it is no form"); }
    }
    mem_close(m);
    printf("%d made, %d wrong, %016llx\n", many, bad, (unsigned long long)sum);
    return bad != 0;
}
