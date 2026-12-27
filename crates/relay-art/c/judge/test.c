// What is wrong with rigs and clips, by itself for the checkers, on bodies of over/dressed.h:
//   test bodies <n>   n bodies and a clip of each, sound and spoilt        test shared   the same from many threads at once
// run: bodies 30
// threads: shared
#include "over/dressed.h"
#include "judge/judge.h"

static void told(Trial *t, RigFindings l) { for (size_t i = 0; i < l.n; i++) { words(t, l.p[i].check); words(t, l.p[i].message); words(t, l.p[i].fix); for (size_t k = 0; k < l.p[i].of.n; k++) words(t, l.p[i].of.p[k]); } }
static const Figure *theirs(void *of, Text path) { return path.n == 1 ? of : NULL; }
static void posed(Trial *t, const Clip *c) { for (size_t i = 0; i < c->frames.n; i++) for (size_t j = 0; j < c->frames.p[i].n; j++) for (int k = 0; k < 3; k++) { num(t, c->frames.p[i].p[j].r.c[k]); num(t, c->frames.p[i].p[j].t.c[k]); } }
static uint64_t body(uint32_t seed, size_t *found, unsigned threads) {
    static const char *const MATS[6] = {"Skin", "Head", "Steel", "Gold", "\x01" "0\x01", "a \x01" "1\x01 and \x01" "0\x01"};
    Mem m;
    mem_open(&m);
    Trial own = {.s = mixed(seed, 11), .bad = seed % 3 == 2, .m = &m, .sum = 14695981039346656037u}, *t = &own;
    const NearAsk near = {NULL, near_any};
    Figure f = trial_dressed(t);
    for (size_t i = 0; i < f.mats.n; i++) { turn(t); if (any(t, 2)) f.mats.p[i] = MATS[any(t, 6)]; }
    turn(t);
    Clip c = trial_moved(t, &f, 1 + any(t, 20));
    struct Baked fell = {.has_from = true, .from = {(float)odd(t, .2), (float)odd(t, .3)}};
    if (any(t, 4) == 0) c.physics = &fell;
    PUSH(&m, f.clips, c);
    if (any(t, 4) == 0) { Clip d = c; d.name = "Run"; PUSH(&m, f.clips, d); }
    RigFindings cloth = {0};
    PUSH(&m, cloth, ((RigFinding){.error = true, .message = "it tore", .fix = "do not"}));
    PUSH(&m, f.notes, "of \x01" "0\x01");
    f.loose = any(t, 2);
    RigFindings l = judge_figure(&m, &f, cloth, threads);
    told(t, l);
    *found += l.n;
    JudgeMotion o = judge_clip(&m, &f, &c, near, threads);
    told(t, o.findings);
    *found += o.findings.n;
    for (int k = 0; k < 3; k++) num(t, o.travel.c[k]);
    for (size_t i = 0; i < o.busiest.n; i++) words(t, o.busiest.p[i].name);
    for (size_t i = 0; i < f.joints.n; i++) num(t, (float)judge_other_side(&m, &f, i));

    // Where bones are, and gaps asked for.
    turn(t);
    static const char *const GAPS[4] = {"[{\"a\": \"head\", \"b\": \"pelvis\", \"within\": 0.5}]", "[{\"a\": \"head\"}, 3]", "[{\"a\": \"head\", \"b\": \"nobody\", \"from\": -1, \"to\": 1e30}]", "{}"};
    Json gaps, said_;
    JsonWrong wrong;
    const char *text = GAPS[any(t, 4)], *why = "";
    if (!json_read(&m, text, strlen(text), &gaps, &wrong)) give_up("no JSON");
    Words bones = {0};
    Floats times = {0};
    for (int k = 0; k < 2; k++) { turn(t); PUSH(&m, bones, bone_of(t, &f)); PUSH(&m, times, (float)odd(t, real(t))); }
    if (judge_track(&m, &f, &c, bones, times, &gaps, near, &said_, &why)) { JsonOut to = json_out(&m, false); json_put(&to, &said_); put(t, to.to.p, to.to.n); } else words(t, why);

    // A clip of a file.
    turn(t);
    Trial other = {.s = mixed(seed, 13), .bad = seed % 5 == 4, .m = &m};
    Figure from = trial_dressed(&other);
    PUSH(&m, from.clips, trial_moved(&other, &from, 2 + any(t, 9)));
    if (any(t, 3) == 0) from = judge_turned(&m, &from, 180.f, 1.f);
    JudgeFiles files = {near, &from, theirs};
    RActUse use = {.path = {true, said(any(t, 9) ? "x" : "none")}, .clip = {any(t, 2), said(any(t, 5) ? "Walk" : "Fly")}, .feet = any(t, 3) > 0};
    RClipRecipe r = {.name = said("It"), .fps = 24., .looped = any(t, 2)};
    Clip taken;
    if (judge_take(&files, &m, &f, &use, &r, &taken, &why)) { posed(t, &taken); ++*found; } else words(t, why);

    // A recipe by its shape alone, and the names put in again.
    turn(t);
    RFigureRecipe *whole = one_of(t, sizeof *whole);
    whole->name = said("A");
    static const char *const WORN[5] = {"Steel", "Gold", "Chainmail", "Hair \"q\"", "Skin"};
    for (int k = 0; k < 4; k++) {
        turn(t);
        PUSH(&m, whole->clothes, ((RGarment){.mat = said(WORN[any(t, 5)])}));
        PUSH(&m, whole->shoes, ((RShoesRecipe){.mat = said(WORN[any(t, 5)]), .trim = {any(t, 2), said(WORN[any(t, 5)])}}));
        PUSH(&m, whole->panels, ((RPanelRecipe){.mat = said(WORN[any(t, 5)]), .on = {any(t, 2), said("Steel")}}));
        RClipRecipe sit = {.name = said("Sit"), .seconds = {any(t, 2), 1.}, .fps = 30.};
        PUSH(&m, sit.acts, ((RActNoSpan){.a = {.is = ACT_SCENE}}));
        PUSH(&m, sit.acts, ((RActNoSpan){.a = {.is = ACT_GO, .go = {.to = GO_TO_SIT}}}));
        PUSH(&m, whole->clips, sit);
    }
    Words beside = {0};
    PUSH(&m, beside, "Gold");
    JudgeNames names;
    RFigureRecipe shape = judge_without(&m, whole, &f.mats, 1, beside, &names);
    for (size_t i = 0; i < shape.shoes.n; i++) put(t, shape.shoes.p[i].mat.p, shape.shoes.p[i].mat.n);
    RecipeKey key = judge_names_key(&m, &names);
    put(t, key.c, sizeof key.c);
    Ats first = judge_names_one(&m, &names, &f);
    Figure painted = judge_names_told(&m, &names, &f, first);
    judge_names_onto(&m, &names, &painted);
    for (size_t i = 0; i < painted.mats.n; i++) words(t, painted.mats.p[i]);
    for (size_t i = 0; i < painted.notes.n; i++) words(t, painted.notes.p[i]);
    *found += names.n;
    RFigureRecipe alone;
    Ats which;
    if (judge_bare(&m, whole, &alone, &which)) *found += which.n + alone.shoes.n;
    if (judge_soon("its acts take") != true) give_up("not soon");
    uint64_t sum = own.sum;
    mem_close(&m);
    return sum;
}
typedef struct { uint64_t sum[8]; size_t found[8]; } Shared;
static void some(void *of, size_t from, size_t to) { Shared *s = of; for (size_t i = from; i < to; i++) s->sum[i] = body((uint32_t)i, &s->found[i], 1); }
int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "shared")) {
        Shared a = {0};
        share(8, 1, 3, some, &a);
        for (uint32_t i = 0; i < 8; i++) { size_t w = 0; if (body(i, &w, 3) != a.sum[i]) { printf("%u is not the same from many threads\n", i); return 1; } }
        printf("8 the same\n");
        return 0;
    }
    uint64_t sum = 0;
    size_t found = 0, n = argc > 2 ? strtoul(argv[2], NULL, 10) : 10;
    for (uint32_t i = 0; i < n; i++) sum = sum * 31 + body(i, &found, 1);
    printf("%zu bodies, %zu things found, %016lx\n", n, found, sum);
    return found ? 0 : 1;
}
