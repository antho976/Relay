// Forms by themselves, with no recipe round them: every kind in every stance and every part of it, then what nobody should say of one.
//   test say                          each kind's stances, parts, sliders and named places
//   test all <threads> <from> <to>    those kinds: shut bodies, on the floor, each named place at the skin
//   test one <threads> <kind> <pose>    one, by its number
//   test odd <threads> <n>            n of them with sliders anywhere they may be, bones turned any way, words that are none
//   test fit <threads> <from> <to>    forms bent in a way that is known, seen by made up photographs, one point of some read wrong: whether they are found again
//   test ground <threads> <from> <to> feet read a little wrong still stand on one floor, legs that nothing is said of as in the stance; one held up is told
//   test set <threads> <n>            parts at places of their own, large and small, turned any way: as large as asked, along its places, the same whichever way it is turned, shut
//   test blind <threads> <n>          points and cameras that make no sense: told or fitted, never spoilt
// Every kind: all 2 0 27, some four minutes for each six of them under the checkers. Here one of each maker.
// run: say
// run: all 2 0 1
// run: all 1 16 17
// run: all 2 18 24
// run: one 2 24 sit
// run: all 1 25 26
// run: one 1 26 stand
// run: odd 1 3
// run: fit 2 0 8
// run: ground 2 0 3
// run: set 2 60
// run: blind 2 6
// threads: all 4 0 1
// threads: fit 4 0 2
#include <stdio.h>
#include <stdlib.h>
#include "rough/in.h"

static uint64_t sum = 14695981039346656037u;
static void put(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static void nums(const float *x, size_t n) { for (size_t i = 0; i < n; i++) { uint32_t b; float v = x[i] != x[i] ? 0.f : x[i]; copy(&b, &v, 4); put(&b, 4); } }
static uint32_t dice = 11;
static uint32_t die(uint32_t n) { dice = dice * 1664525u + 1013904223u; return (dice >> 8) % n; }
static float part(void) { return (float)die(10000) / 10000.f; }
/// Up to so much either way; and three of them one after another, as C leaves the order inside one call to the compiler: gcc and clang would try different things.
static float any(float x) { return (part() * 2.f - 1.f) * x; }
static V3 any3(float x, float y, float z) { const float most_[3] = {x, y, z}; V3 o = v3(0.f, 0.f, 0.f); for (int k = 0; k < 3; k++) if (most_[k] != 0.f) o.c[k] = any(most_[k]); return o; }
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
/// A photograph from so far round, 8 degrees from above, of a thing `h` high.
static RoughEye eye_at(double turn, double h) {
    const double a = turn * 0.017453292519943295, e = 0.14;
    RoughEye y = {.name = "p", .right = d3(cos(a), sin(a), 0.), .back = d3(sin(a) * cos(e), -cos(a) * cos(e), sin(e)), .f = 3000., .c = {800., 600.}, .away = 4. * h};
    y.up = dcross(y.back, y.right);
    y.from = dadd(d3(0., 0., .5 * h), dmul(y.back, y.away));
    return y;
}
static void onto(const RoughEye *e, D3 p, double at[2]) { const D3 d = dsub(p, e->from); const double far = -ddot(d, e->back); at[0] = e->c[0] + e->f * ddot(d, e->right) / far, at[1] = e->c[1] - e->f * ddot(d, e->up) / far; }
static void doubt(bool is, const RoughAsk *a, const char *what, double x) { if (is) return; char t[120]; snprintf(t, sizeof t, "%s: %g", what, x); wrong(a, t); }
/// One bent form, two thirds of its places seen from one side.
/// `draw`: which of its places are seen, and how far off, is drawn anew. Gives how far off it is, of its height; one picture of a person tells little of its depth.
static double found(size_t i, unsigned draw, unsigned threads) {
    enum { PERSON = 4 };
    static const struct { const char *kind, *pose; float height, turn; int eyes; bool spoilt; } ALL[] = {{"hound", "sit", .6f, -90.f, 1, false}, {"hound", "sit", .12f, -80.f, 1, true}, {"horse", "stand", 1.6f, -90.f, 1, true}, {"hound", "walk", .6f, -70.f, 2, false},
        {"human", "stand", 1.7f, -40.f, 1, false}, {"human", "open", 1.7f, 10.f, 2, false}, {"cat", "lie", .25f, 60.f, 1, true}, {"eagle", "open", .7f, -50.f, 2, false}};
    if (i >= sizeof ALL / sizeof *ALL) return 0.;
    Mem own, *m = &own;
    mem_open(m);
    dice = (uint32_t)i * 7u + 3u + draw * 1009u;
    RoughAsk a = {.kind = ALL[i].kind, .part = "", .pose = ALL[i].pose, .like = "", .height = ALL[i].height};
    const char *why = "", *hidden = ALL[i].turn < 0.f ? "_l" : "_r";
    #define ANY(x) any(x)
    if (!strcmp(a.kind, "human")) {
        PUSH(m, a.turns, ((RoughTurn){"upperarm_r", add(v3(-40.f, 0.f, 0.f), any3(20.f, 20.f, 20.f))})); PUSH(m, a.turns, ((RoughTurn){"lowerarm_r", v3(-50.f, 0.f, 0.f)}));
        PUSH(m, a.turns, ((RoughTurn){"head", v3(10.f, 0.f, ANY(30.f))})); PUSH(m, a.sets, ((RoughSet){"legs", 1.f + ANY(.12f)}));
    } else if (strcmp(a.kind, "eagle") != 0) {
        PUSH(m, a.turns, ((RoughTurn){"neck_01", add(v3(15.f, 0.f, 0.f), any3(12.f, 0.f, 20.f))})); PUSH(m, a.turns, ((RoughTurn){"head", any3(15.f, 0.f, 25.f)})); PUSH(m, a.turns, ((RoughTurn){"calf_r", v3(ANY(12.f), 0.f, 0.f)}));
        PUSH(m, a.sets, ((RoughSet){"legs", .9f + ANY(.1f)})); PUSH(m, a.sets, ((RoughSet){"muzzle", 1.f + ANY(.2f)}));
    }
    RoughSpots is = {0}, got = {0};
    RoughEyes eyes = {0};
    RoughSeens seen = {0};
    RoughFit fit;
    if (!rough_spots(m, &a, &is, &why)) { wrong(&a, why); mem_close(m); return 1.; }
    for (int e = 0; e < ALL[i].eyes; e++) {
        PUSH(m, eyes, eye_at((double)ALL[i].turn + 60. * e, (double)a.height));
        for (size_t k = 0; k < is.n; k++) {
            const char *name = AT(is, k).name;
            const size_t l = strlen(name);
            double at[2];
            if ((l > 2 && !strcmp(name + l - 2, hidden) && !strstr(name, "paw") && !strstr(name, "wrist") && !strstr(name, "ankle")) || !die(3)) continue;
            onto(&AT(eyes, (size_t)e), wide(AT(is, k).at), at);
            at[0] += (double)ANY(2.f);
            at[1] += (double)ANY(2.f);
            PUSH(m, seen, ((RoughSeen){name, (size_t)e, {at[0], at[1]}}));
        }
    }
    const size_t spoilt = ALL[i].spoilt ? die((uint32_t)seen.n) : SIZE_MAX;
    if (spoilt < seen.n) AT(seen, spoilt).at[0] += 130., AT(seen, spoilt).at[1] -= 70.;
    const RoughAsk ask = {.kind = a.kind, .part = "", .pose = "stand", .like = ""};
    if (!rough_fit(m, &ask, true, &eyes, &seen, threads, &fit, &why)) { wrong(&a, why); mem_close(m); return 1.; }
    if (strcmp(a.kind, "human") != 0 && strcmp(fit.ask.pose, a.pose) != 0) wrong(&a, "found in another stance");
    doubt(fit.mean < 2.5, &a, "pixels off before the pull", fit.mean);
    doubt(fabs((double)(fit.ask.height / a.height) - 1.) < .12, &a, "as high", (double)fit.ask.height);
    for (size_t k = 0; k < fit.offs.n; k++) {
        const RoughOff *o = &AT(fit.offs, k);
        if (o->odd != (o->seen == spoilt)) wrong(&a, o->odd ? "a good point is taken for misread" : "a misread point is not found");
        if (!o->odd) doubt(o->left < (strstr(AT(seen, o->seen).name, "paw") ? 5. : 3.), &a, AT(seen, o->seen).name, o->left);
        nums((const float[]){(float)o->px, (float)o->left}, 2);
    }
    // All of it, what nobody saw too, against the truth; which place it stands at as a whole one photograph hardly tells.
    if (!rough_spots(m, &fit.ask, &got, &why)) { wrong(&fit.ask, why); mem_close(m); return 1.; }
    const Xf lies = xf_at(fit.at, fit.turn);
    D3 mean = {0};
    double off_ = 0.;
    for (size_t k = 0; k < is.n; k++) mean = dadd(mean, dmul(dsub(wide(xf_point(&lies, AT(got, k).at)), wide(AT(is, k).at)), 1. / (double)is.n));
    for (size_t k = 0; k < is.n; k++) off_ += dlen(dsub(dsub(wide(xf_point(&lies, AT(got, k).at)), mean), wide(AT(is, k).at))) / (double)is.n / (double)a.height;
    doubt(off_ < (i == PERSON ? .13 : .08), &a, "of its height off the truth", off_);
    // The pull folds nothing: a small step anywhere stays one the same way round.
    const KneadPull pull = knead_pull(m, &fit.ask);
    float least_ = 1.f;
    for (int k = 0; k < 4000; k++) {
        const V3 from = AT(fit.ask.pulls, die((uint32_t)fit.ask.pulls.n)).at;
        const V3 p = add(from, mul(any3(1.f, 1.f, 1.f), fit.ask.reach)), o = knead_drawn(&pull, p);
        const float e = fit.ask.reach * .01f;
        V3 by[3];
        for (int q = 0; q < 3; q++) { V3 x = p; x.c[q] += e; by[q] = mul(sub(knead_drawn(&pull, x), o), 1.f / e); }
        least_ = leastf(least_, dot(by[0], cross(by[1], by[2])));
    }
    doubt(least_ > .02f, &a, "the pull folds it", (double)least_);
    if (i % 3 == 0) made(&fit.ask, threads, false);
    if (getenv("SAY")) printf("%s %s: %.2f px, %.3f of its height off, least %.2f\n", a.kind, a.pose, fit.mean, off_, (double)least_);
    mem_close(m);
    return off_;
}
/// The person of one picture, nine times. Of sixty draws: 0.053 of its height off in the mean, the worst 0.115.
static void found_often(unsigned threads) {
    double sum = 0.;
    for (unsigned k = 0; k < 9; k++) sum += found(4, k, threads);
    if (sum > .075 * 9.) { printf("a person of one picture: %.3f of its height off, in the mean of nine\n", sum / 9.); exit(1); }
    if (getenv("SAY")) printf("in the mean of nine: %.3f\n", sum / 9.);
}
/// A dog whose feet are read a little wrong, each its own way, and nothing named of its forelegs but the paws: it stands on one floor all the same, its legs as in its stance; then with one paw held up.
static void grounded(size_t i, unsigned threads) {
    static const struct { const char *pose; bool lifted; float turn; } ALL[] = {{"sit", false, -90.f}, {"stand", false, -75.f}, {"stand", true, -90.f}};
    static const char *const NAMES[] = {"nose", "crown", "eye_r", "withers", "back", "croup", "tail", "belly", "paw_l", "paw_r", "hindpaw_l", "hindpaw_r", "knee_r", "hock_r"}, *const PAWS[] = {"paw_l", "paw_r", "hindpaw_l", "hindpaw_r"};
    static const double WRONG_[4] = {9., -8., -9., 7.};
    if (i >= sizeof ALL / sizeof *ALL) return;
    Mem own, *m = &own;
    mem_open(m);
    RoughAsk a = {.kind = "hound", .part = "", .pose = ALL[i].pose, .like = "", .height = .6f}, ask = {.kind = "hound", .part = "", .pose = "stand", .like = ""};
    if (ALL[i].lifted) { PUSH(m, a.turns, ((RoughTurn){"foreleg_upper_r", v3(-20.f, 0.f, 0.f)})); PUSH(m, a.turns, ((RoughTurn){"foreleg_lower_r", v3(-75.f, 0.f, 0.f)})); a.free = true; }
    RoughSpots is = {0}, got = {0};
    RoughEyes eyes = {0};
    RoughSeens seen = {0};
    RoughFit fit;
    const char *why = "";
    if (!rough_spots(m, &a, &is, &why)) { wrong(&a, why); mem_close(m); return; }
    PUSH(m, eyes, eye_at((double)ALL[i].turn, .6));
    for (size_t k = 0; k < is.n; k++) {
        const char *name = AT(is, k).name;
        double at[2];
        bool named_ = ALL[i].lifted && (!strcmp(name, "elbow_r") || !strcmp(name, "wrist_r"));
        for (size_t q = 0; q < sizeof NAMES / sizeof *NAMES; q++) named_ |= !strcmp(name, NAMES[q]);
        if (!named_) continue;
        onto(&AT(eyes, 0), wide(AT(is, k).at), at);
        for (int q = 0; q < 4; q++) if (!strcmp(name, PAWS[q])) at[1] += WRONG_[q];
        PUSH(m, seen, ((RoughSeen){name, 0, {at[0], at[1]}}));
    }
    if (!rough_fit(m, &ask, true, &eyes, &seen, threads, &fit, &why) || !rough_spots(m, &fit.ask, &got, &why)) { wrong(&a, why); mem_close(m); return; }
    // The feet as they are once it is pulled, in the photograph's metres.
    const Xf lies = xf_at(fit.at, fit.turn);
    float low = 1e9f, high = -1e9f;
    for (size_t k = 0; k < got.n; k++) for (int q = 0; q < 4; q++) if (!strcmp(AT(got, k).name, PAWS[q]) && !(ALL[i].lifted && q == 1)) { const float z = AT(got, k).at.c[2]; low = leastf(low, z), high = mostf(high, z); }
    doubt(high - low < .006f * fit.ask.height, &a, "of its height lie its feet apart", (double)((high - low) / fit.ask.height));
    doubt(fabs(xf_point(&lies, v3(0.f, 0.f, 1.f)).c[2] - xf_point(&lies, v3(0.f, 0.f, 0.f)).c[2] - 1.f) < .02f, &a, "it leans", fit.turn.c[0]);
    if (!ALL[i].lifted) for (size_t k = 0; k < fit.ask.turns.n; k++) { const RoughTurn *t = &AT(fit.ask.turns, k); if (strstr(t->bone, "foreleg") || strstr(t->bone, "forefoot") || strstr(t->bone, "foretoe")) doubt(len(t->by) < 16.f, &a, t->bone, (double)len(t->by)); }
    if (fit.lifted.n != ALL[i].lifted || (fit.lifted.n && strcmp(AT(fit.lifted, 0), "paw_r") != 0)) wrong(&a, "the paw that is held up is not told, or another is");
    nums(&low, 1); nums(&high, 1);
    // A wrist named where it cannot be is told by its name, as misread or by the joint that it bends far.
    if (!i) {
        for (size_t k = 0; k < got.n; k++) if (!strcmp(AT(is, k).name, "wrist_r") || !strcmp(AT(is, k).name, "elbow_r")) { double at[2]; onto(&AT(eyes, 0), wide(AT(is, k).at), at); if (AT(is, k).name[0] == 'w') at[0] -= 150., at[1] -= 90.; PUSH(m, seen, ((RoughSeen){AT(is, k).name, 0, {at[0], at[1]}})); }
        if (!rough_fit(m, &ask, true, &eyes, &seen, threads, &fit, &why)) wrong(&a, why);
        bool told_ = false;
        for (size_t k = 0; k < fit.offs.n; k++) told_ |= AT(fit.offs, k).odd && !strcmp(AT(seen, AT(fit.offs, k).seen).name, "wrist_r");
        for (size_t k = 0; k < fit.strained.n; k++) for (int q = 0; q < 2; q++) told_ |= AT(fit.strained, k).by[q] && !strcmp(AT(fit.strained, k).by[q], "wrist_r");
        if (!told_) wrong(&a, "a wrist that folds the leg is not told");
    }
    mem_close(m);
}
static void blind(unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    const char *k = rough_KINDS[die((uint32_t)rough_MANY)], *why = "";
    const RoughAsk a = {.kind = k, .part = "", .pose = "stand", .like = ""};
    RoughSpots is = {0};
    RoughEyes eyes = {0};
    RoughSeens seen = {0};
    RoughFit fit;
    if (!rough_spots(m, &a, &is, &why)) { wrong(&a, why); mem_close(m); return; }
    const double round_ = (double)ANY(180.f), high = (double)part() * 3. + 1e-4;
    PUSH(m, eyes, eye_at(round_, high));
    if (die(2)) PUSH(m, eyes, eye_at((double)ANY(180.f), 1.));
    for (size_t i = 0; i < is.n; i++) if (die(2)) {
        RoughSeen one = {.name = AT(is, i).name};
        one.eye = die((uint32_t)eyes.n);
        one.at[0] = die(9) ? (double)ANY(2000.f) : 0.;
        one.at[1] = die(9) ? (double)ANY(2000.f) : 1e5;
        PUSH(m, seen, one);
    }
    if (rough_fit(m, &a, die(2), &eyes, &seen, threads, &fit, &why)) {
        for (size_t i = 0; i < fit.ask.pulls.n; i++) { const RoughPull *p = &AT(fit.ask.pulls, i); if (!(len(p->at) < 1e4f && len(p->to) < 1e6f)) wrong(&fit.ask, "a pull that is none"); nums(p->to.c, 3); }
        RoughSteps s = {0};
        if (!rough_steps(m, &fit.ask, threads, &s, &why)) wrong(&fit.ask, why);
        for (size_t i = 0; i < s.n; i++) if (AT(s, i).body && mesh_wrong(AT(s, i).body)) wrong(&fit.ask, mesh_wrong(AT(s, i).body));
    } else if (!why[0]) wrong(&a, "refused without a word");
    RoughFit no;
    if (seen.n) { AT(seen, 0).name = "nostrum"; if (rough_fit(m, &a, true, &eyes, &seen, threads, &no, &why)) wrong(&a, "a place it has not is taken"); AT(seen, 0).name = AT(is, 0).name; AT(seen, 0).at[0] = 0. / (double)(eyes.n - eyes.n); if (rough_fit(m, &a, true, &eyes, &seen, threads, &no, &why)) wrong(&a, "no number is taken"); }
    mem_close(m);
}
/// A part between places anywhere, and the same one twice as large and turned: every step where the turn has it.
static void set_in(unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    const char *k = rough_KINDS[die((uint32_t)rough_MANY)];
    const RoughNames parts = rough_parts(m, k);
    RoughNames ours = {0};
    for (size_t i = 0; i < parts.n; i++) if (rough_set_in(k, AT(parts, i))) PUSH(m, ours, AT(parts, i));
    if (!ours.n) { mem_close(m); return; }
    const char *part_ = AT(ours, die((uint32_t)ours.n));
    size_t most_;
    const size_t least_ = rough_joints(part_, &most_), many = least_ + (most_ > least_ ? die(2) : 0);
    const bool skin = rough_on_skin(part_), leg = many > 2;
    const float unit_ = (float[]){0.01f, 0.3f, 40.f}[die(3)];
    RoughAsk a = {.kind = k, .part = part_, .pose = "stand", .like = "", .laid = skin, .size = skin ? unit_ : 0.f};
    const RoughSliders all = rough_sliders_of(m, k, part_);
    for (size_t j = 0; j < all.n; j++) { const RoughSlider *l = &AT(all, j); const float t = (float[]){0.f, 1.f, part()}[die(3)]; if (die(2)) PUSH(m, a.sets, ((RoughSet){l->name, l->least + (l->most - l->least) * t})); }
    V3 p = any3(1.f, 1.f, 1.f);
    if (!skin) for (size_t i = 0; i < many; i++) {
        PUSH(m, a.pts, mul(p, unit_));
        const V3 on = any3(.3f, .3f, .15f);
        p = add(p, i + 2 < many ? add(on, v3(0.f, 0.f, -1.f)) : add(on, v3(0.f, -.6f, leg ? -.3f : -.25f)));
    }
    RoughSteps s = {0}, t = {0};
    RoughSpots at = {0};
    const char *why = "";
    made(&a, threads, false);
    if (!rough_steps(m, &a, threads, &s, &why) || !rough_spots(m, &a, &at, &why)) { wrong(&a, why); mem_close(m); return; }
    // Nothing of it lies far off the places it goes by.
    const V3 mid = skin ? v3(0.f, 0.f, 0.f) : mul(add(AT(a.pts, 0), AT(a.pts, many - 1)), 0.5f);
    float far = unit_;
    for (size_t i = 0; i < a.pts.n; i++) far = mostf(far, len(sub(AT(a.pts, i), mid)));
    for (size_t i = 0; i < at.n; i++) doubt(len(sub(AT(at, i).at, mid)) < 3.f * far, &a, AT(at, i).name, (double)(len(sub(AT(at, i).at, mid)) / far));
    if (!skin) {
        // Turned about the upright and twice as large, it is the same part there.
        const float g = any(3.f), c = cosf(g), n = sinf(g);
        RoughAsk b = a;
        b.pts = (V3s){0};
        #define TURNED(q) mul(v3(c * (q).c[0] - n * (q).c[1], n * (q).c[0] + c * (q).c[1], (q).c[2]), 2.f)
        for (size_t i = 0; i < a.pts.n; i++) { const V3 q = AT(a.pts, i); PUSH(m, b.pts, TURNED(q)); }
        const bool side = (AT(a.pts, 0).c[0] < 0.f) == (AT(b.pts, 0).c[0] < 0.f);
        if (!rough_steps(m, &b, threads, &t, &why)) wrong(&a, why);
        else if (s.n != t.n) wrong(&a, "turned, it has other steps");
        // Which side of a leg is out goes by where it is: only one that stays on its side is the same.
        else if (side && !strcmp(part_, "muzzle")) for (size_t i = 0; i < s.n; i++) for (size_t j = 0; j < AT(s, i).at.n; j++) { const V3 q = AT(AT(s, i).at, j), w = TURNED(q); if (len(sub(w, AT(AT(t, i).at, j))) > 0.01f * far) { doubt(false, &a, "turned, a step lies elsewhere", (double)i); break; } }
    }
    RoughAsk no = a;
    if (!skin) { PUSH(m, no.pts, v3(9.f, 9.f, 9.f)); PUSH(m, no.pts, v3(8.f, 9.f, 9.f)); PUSH(m, no.pts, v3(7.f, 9.f, 9.f)); why = NULL; if (rough_steps(m, &no, threads, &t, &why) || !why) wrong(&no, "too many places are taken"); }
    no = a; no.size = -1.f; why = NULL;
    if (rough_steps(m, &no, threads, &t, &why) || !why) wrong(&no, "a size below nothing is taken");
    mem_close(m);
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
    else if (!strcmp(v[1], "fit") && n > 4) for (int i = atoi(v[3]); i < atoi(v[4]); i++, many++) { if (i == 4) found_often(threads); else (void)found((size_t)i, 0, threads); }
    else if (!strcmp(v[1], "ground") && n > 4) for (int i = atoi(v[3]); i < atoi(v[4]); i++, many++) grounded((size_t)i, threads);
    else if (!strcmp(v[1], "set") && n > 3) for (; many < atoi(v[3]); many++) set_in(threads);
    else if (!strcmp(v[1], "blind") && n > 3) for (; many < atoi(v[3]); many++) blind(threads);
    mem_close(m);
    printf("%d made, %d wrong, %016llx\n", many, bad, (unsigned long long)sum);
    return bad != 0;
}
