// What is wrong with rigs and clips, by itself for the checkers, on bodies of over/dressed.h:
//   test bodies <n>   n bodies and a clip of each, sound and spoilt        test shared   the same from many threads at once
//   test boots        a trouser leg in a boot, as wide as it holds and wider
//   test wheel        what turns by as much as its shape repeats has met its beginning; what has no spine need not breathe
//   test belt         the links of a track, a few on with every loop: no loop that does not meet; one of them lost is
//   test bought       of what somebody else made only what nobody means is told, and the rest is kept for who asks
//   test round     a stride out of a walk that nobody said goes round, and poses that are each held for two frames, do not jump; the same cut off, or not held, do
//   test stands       a body that stands, lies, is on its head or a giant; one pose out of line; a leg with no keys while the other walks
//   test film <n>     n clips whose every pose stands still for two frames: what is said of them is what is said of the film
//   test small        figures' files of a few hundred bytes that ask for gigabytes, minutes, or a place that is not there (fig/read.c)
//   test kept <n>     what was found of a body and its clips is written down and read again: the same as looked at anew, and so with anything of
//                     the body or of one clip changed after it was written;
//                     n: which third of the changes
// run: bodies 10
// run: boots
// run: small
// run: kept 0
// run: kept 1
// run: kept 2
// run: wheel
// run: belt
// run: round
// run: bought
// run: stands
// run: film 20
// run: film 40 20
// threads: shared
#include "over/dressed.h"
#include "judge/judge.h"
#include "fig/fig.h"
#include "fig/fallen.h"
#include "service/figure.h"
#include <unistd.h>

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
/// A pipe round the way up, its faces in a layer's numbers.
static void trouser(Mem *m, V3s *at, Tris *tris, Hangs *skin, Ids of[3], float r, float low, float high, uint16_t bone, const uint32_t is[3]) {
    enum { ROUND = 24, UP = 12 };
    const uint32_t from = (uint32_t)at->n;
    for (int i = 0; i <= UP; i++) for (int k = 0; k < ROUND; k++) { const float a = (float)k * 6.2831853f / (float)ROUND; PUSH(m, *at, v3(cosf(a) * r, sinf(a) * r, low + (high - low) * (float)i / (float)UP)); PUSH(m, *skin, ((Hang){{{bone, 1.f}}})); }
    for (uint32_t i = 0; i < UP; i++) for (uint32_t k = 0; k < ROUND; k++) {
        const uint32_t a = from + i * ROUND + k, b = from + i * ROUND + (k + 1) % ROUND;
        PUSH(m, *tris, ((Tri){{a, b, b + ROUND}}));
        PUSH(m, *tris, ((Tri){{a, b + ROUND, a + ROUND}}));
        for (int t = 0; t < 2; t++) for (int l = 0; l < 3; l++) PUSH(m, of[l], is[l]);
    }
}
/// How many findings say that a leg of cloth so wide is out of a boot of 6 cm that ends 45 cm up; `over`: it was put on over the boot.
static size_t burst(float wide, bool over) {
    static const char *const LAYERS[3] = {"worn", "part", "mat"}, *const BONES[4] = {"root", "calf_l", "foot_l", "ball_l"};
    static const V3 AT_[4] = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, .5f}}, {{0.f, 0.f, -.4f}}, {{0.f, -.12f, -.08f}}};
    Mem m;
    mem_open(&m);
    Figure f = {.name = "SK_Leg", .dress = 1, .sewn = 2};
    for (size_t j = 0; j < 4; j++) PUSH(&m, f.joints, ((Joint){BONES[j], j ? j - 1 : NO_BONE, {.t = AT_[j], .r = {{0.f, 0.f, 0.f, 1.f}}, .s = {{1.f, 1.f, 1.f}}}}));
    static const char *const PARTS[3] = {"", "boot_l", "Oilskin"};
    for (int i = 0; i < 3; i++) { PUSH(&m, f.parts, PARTS[i]); PUSH(&m, f.mats, PARTS[i]); }
    V3s at = {0};
    Tris tris = {0};
    Ids of[3] = {{0}, {0}, {0}};
    trouser(&m, &at, &tris, &f.skin, of, .06f, .1f, .45f, 1, (const uint32_t[]){over ? 2 : 4, 1, 1});
    trouser(&m, &at, &tris, &f.skin, of, .055f, .02f, .12f, 2, (const uint32_t[]){over ? 2 : 4, 1, 1});
    // Its lining shuts under its top, over the cloth in it: nobody's outside.
    trouser(&m, &at, &tris, &f.skin, of, .02f, .3f, .39f, 1, (const uint32_t[]){over ? 3 : 5, 1, 1});
    trouser(&m, &at, &tris, &f.skin, of, wide, .2f, 1.f, 1, (const uint32_t[]){over ? 4 : 2, 2, 2});
    f.mesh = mesh_of_tris(&m, at, tris);
    for (int l = 0; l < 3; l++) if (!mesh_set(&m, &f.mesh, LAYERS[l], BY_FACE, &(Data){.kind = OF_U32, .u32 = of[l]})) give_up("no such layer");
    const RigFindings l = judge_figure(&m, &f, (RigFindings){0}, 2);
    size_t n = 0;
    for (size_t i = 0; i < l.n; i++) n += l.p[i].error && !strcmp(l.p[i].check, "loose") && strstr(l.p[i].message, "Oilskin comes out through boot_l");
    mem_close(&m);
    return n;
}
static bool sunk(float low);
static int boots(void) {
    static const struct { float wide; bool over; size_t is; } TRIED[] = {{.05f, false, 0}, {.065f, false, 0}, {.10f, false, 1}, {.10f, true, 0}, {.25f, false, 1}};
    for (size_t i = 0; i < sizeof TRIED / sizeof *TRIED; i++) {
        const size_t n = burst(TRIED[i].wide, TRIED[i].over);
        if (n != TRIED[i].is) { printf("a leg of %.3f m, put on %s the boot: %zu findings, not %zu\n", (double)TRIED[i].wide, TRIED[i].over ? "over" : "before", n, TRIED[i].is); return 1; }
    }
    if (!sunk(.57f) || sunk(0.f)) { printf("a pole through the floor is not told by its name\n"); return 1; }
    printf("5 legs told apart\n");
    return 0;
}
/// A pole beside a body, `low` under the floor: whether it is told by its name.
static bool sunk(float low) {
    static const char *const LAYERS[3] = {"worn", "part", "mat"}, *const PARTS[2] = {"", "Pole"};
    Mem m;
    mem_open(&m);
    Figure f = {.name = "SK_Post"};
    PUSH(&m, f.joints, ((Joint){"root", NO_BONE, TRS_HERE}));
    PUSH(&m, f.joints, ((Joint){"spine_01", 0, TRS_HERE}));
    for (int i = 0; i < 2; i++) { PUSH(&m, f.parts, PARTS[i]); PUSH(&m, f.mats, PARTS[i]); }
    V3s at = {0};
    Tris tris = {0};
    Ids of[3] = {{0}, {0}, {0}};
    trouser(&m, &at, &tris, &f.skin, of, .2f, 0.f, 1.8f, 0, (const uint32_t[]){0, 0, 0});
    trouser(&m, &at, &tris, &f.skin, of, .02f, -low, 2.f - low, 0, (const uint32_t[]){0, 1, 1});
    f.mesh = mesh_of_tris(&m, at, tris);
    for (int l = 0; l < 3; l++) if (!mesh_set(&m, &f.mesh, LAYERS[l], BY_FACE, &(Data){.kind = OF_U32, .u32 = of[l]})) give_up("no such layer");
    const RigFindings l = judge_figure(&m, &f, (RigFindings){0}, 2);
    bool told = false;
    for (size_t i = 0; i < l.n; i++) told |= !strcmp(l.p[i].check, "ground") && strstr(l.p[i].message, "Pole goes 0.57 m through the floor");
    mem_close(&m);
    return told;
}
typedef struct { uint64_t sum[8]; size_t found[8]; } Shared;
static void some(void *of, size_t from, size_t to) { Shared *s = of; for (size_t i = from; i < to; i++) s->sum[i] = body((uint32_t)i, &s->found[i], 1); }
#define SAY_(...) do { printf(__VA_ARGS__); return 1; } while (0)
/// A .glb of this text and these numbers, read: the reason, or NULL.
static const char *asked(Mem *m, const char *head, const char *each, size_t times, const char *tail, const float *f, size_t n, Figure *out) {
    Bytes t = {0}, b = {0};
    bytes_put(m, &t, head, strlen(head));
    for (size_t i = 0; i < times; i++) { if (i) PUSH(m, t, ','); bytes_put(m, &t, each, strlen(each)); }
    bytes_put(m, &t, tail, strlen(tail));
    while (t.n % 4) PUSH(m, t, ' ');
    bytes_put(m, &b, "glTF", 4); bytes_u32(m, &b, 2); bytes_u32(m, &b, (uint32_t)(28 + t.n + n * 4)); bytes_u32(m, &b, (uint32_t)t.n); bytes_put(m, &b, "JSON", 4);
    bytes_put(m, &b, t.p, t.n);
    bytes_u32(m, &b, (uint32_t)n * 4); bytes_put(m, &b, "BIN", 4); bytes_put(m, &b, f, n * 4);
    const char *why = NULL;
    *out = (Figure){0};
    return fig_read(m, b.p, b.n, "SK_X", 1, out, &why) ? NULL : why;
}
/// Small files that ask for much: a few thousand bytes once took gigabytes, or minutes.
static int small_ones(void) {
    static const float LONG[8] = {0.f, 1e6f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f}, SHORT[8] = {0.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f}, BLINK[8] = {0.f, .01f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f};
#define NUMBERS "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":2,\"type\":\"SCALAR\"},{\"bufferView\":1,\"componentType\":5126,\"count\":2,\"type\":\"VEC3\"},{\"componentType\":5126,\"count\":16000000,\"type\":\"VEC3\"}]," \
    "\"bufferViews\":[{\"buffer\":0,\"byteLength\":8},{\"buffer\":0,\"byteOffset\":8,\"byteLength\":24}],\"buffers\":[{\"byteLength\":32}]"
#define MOVES "\"animations\":[{\"name\":\"W\",\"samplers\":[{\"input\":0,\"output\":1}],\"channels\":[{\"sampler\":0,\"target\":{\"node\":0,\"path\":\"translation\"}}]}]"
    Mem m; mem_open(&m);
    Figure f;
    // Its one node hangs on itself, and a clip moves it: a place in a list of none.
    const char *why = asked(&m, "{" MOVES "," NUMBERS ",\"nodes\":[", "{\"children\":[0]}", 1, "]}", SHORT, 8, &f);
    if (!why || !strstr(why, "in a ring")) SAY_("a node that hangs on itself: %s\n", why ? why : "read");
    why = asked(&m, "{" MOVES "," NUMBERS ",\"nodes\":[", "{}", 3000, "]}", LONG, 8, &f);
    if (!why || !strstr(why, "longer than is read")) SAY_("a clip of days for 3000 nodes: %s\n", why ? why : "read");
    why = asked(&m, "{" NUMBERS ",\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[", "{\"attributes\":{\"POSITION\":2}}", 9, "]}]}", SHORT, 8, &f);
    if (!why || !strstr(why, "more numbers than a file")) SAY_("millions of points in a few bytes: %s\n", why ? why : "read");
    // Each bone of the same name gets one of its own, and that is told once: not each number that was tried.
    why = asked(&m, "{" MOVES "," NUMBERS ",\"skins\":[{\"joints\":[0,1,2,3,4,5]}],\"nodes\":[", "{\"name\":\"a\"}", 6, "]}", SHORT, 8, &f);
    if (why || f.joints.n != 6 || strcmp(AT(f.joints, 5).name, "a_6")) SAY_("six bones of one name: %s\n", why ? why : "not a_6");
    size_t told_ = 0;
    for (size_t i = 0; i < f.notes.n; i++) told_ += !strncmp(AT(f.notes, i), "two bones", 9);
    if (told_ != 5) SAY_("five bones have new names, and it is told %zu times\n", told_);
    // More bones than their numbers go to: what hung on the 65537th hung on the first.
    Bytes head = {0};
    const char *skin = "{" MOVES "," NUMBERS ",\"skins\":[{\"joints\":[0";
    bytes_put(&m, &head, skin, strlen(skin));
    for (int i = 1; i < 65536; i++) { char t[8]; bytes_put(&m, &head, t, (size_t)snprintf(t, sizeof t, ",%d", i)); }
    skin = "]}],\"nodes\":[";
    bytes_put(&m, &head, skin, strlen(skin) + 1);
    why = asked(&m, (const char *)head.p, "{}", 65536, "]}", BLINK, 8, &f);
    if (!why || !strstr(why, "more than a figure can")) SAY_("65536 bones: %s\n", why ? why : "read");
    // An .fbx of Blender's kind whose list of points says it has four thousand million numbers.
    Wrong w;
    Bytes b = {0};
    if (!file_load(&m, "../tests/fuzz/figure/long-list.fbx", 1 << 20, &b, &w)) SAY_("%s\n", w.why);
    if (fig_read(&m, b.p, b.n, "SK_X", 1, &f, &why) || !strstr(why, "Memory limit")) SAY_("a list of four thousand million numbers in ten thousand bytes: %s\n", why);
    mem_close(&m);
    printf("six small files that ask for much\n");
    return 0;
}
/// What is said of it with what lies in `shelf`, and with nothing kept.
static Text said_of(Mem *m, const Figure *f, Shelf *shelf) {
    Mem own;
    mem_open(&own);
    FigureCall k = {.m = m, .own = &own, .threads = 2, .shelf = shelf};
    const Text o = jot_text(m, service_figure_said(&k, f, false), false);
    mem_close(&own);
    return o;
}
static int kept(uint32_t which) {
    char dir[] = "/tmp/art-judge-XXXXXX";
    if (!mkdtemp(dir)) give_up("no folder");
    size_t tried = 0, other = 0, read = 0, nth = 0;
    for (uint32_t i = 0; i < 1; i++) {
        Mem m;
        mem_open(&m);
        Trial own = {.s = mixed(i, 17), .bad = i % 3 == 2, .m = &m, .sum = 14695981039346656037u}, *t = &own;
        Figure f = trial_dressed(t);
        Shelf shelf = {.dir = dir, .worth = 0., .cap = SHELF_CAP};
        for (int c = 0; c < 3; c++) { turn(t); Clip d = trial_moved(t, &f, 4); d.name = c == 2 ? "Third" : c ? "Run" : "Walk"; PUSH(&m, f.clips, d); }
        PUSH(&m, f.cloth, ((struct FallSaid){.said = {.settled = true}}));
        PUSH(&m, f.cloth.p[0].said.findings, ((ClothFinding){.message = "it tore", .fix = "do not", .bad = true}));
        const Text first = said_of(&m, &f, NULL);
        #define SAME(what, a, b) do { const Text a_ = (a), b_ = (b); if (a_.n != b_.n || memcmp(a_.p, b_.p, a_.n)) { printf("body %u, %s: other than looked at anew\n%.*s\n%.*s\n", i, what, (int)a_.n, a_.p, (int)b_.n, b_.p); return 1; } } while (0)
        SAME("written", said_of(&m, &f, &shelf), first);
        SAME("read again", said_of(&m, &f, &shelf), first);
        // Each change is there for one look and is taken back, and what lies there is of the body as it was and of the changed ones before.
        #define CHANGED(what, place_, is_) do { \
            if (nth++ % 3 != which) break; \
            __typeof__(place_) *at_ = &(place_), was_ = *at_; \
            *at_ = is_; \
            const Text anew_ = said_of(&m, &f, NULL); \
            SAME(what, said_of(&m, &f, &shelf), anew_); \
            *at_ = was_; \
            tried++; \
            other += anew_.n != first.n || memcmp(anew_.p, first.p, first.n); \
        } while (0)
        Clip *c = &f.clips.p[1];
        // (A spoilt one may have next to nothing.)
        if (c->frames.n < 4 || f.joints.n < 2 || !f.mesh.at.n || !f.skin.n || !f.mats.n) { mem_close(&m); continue; }
        struct Baked fell = {.has_from = true, .from = {0.f, 3.40282347e+38f}}, hit = {.has_from = true, .from = {0.1f, 0.2f}};
        CHANGED("the root in a frame", c->frames.p[2].p[0].t.c[2], 0.7f);
        CHANGED("an arm in a frame", c->frames.p[2].p[f.joints.n - 1].r, quat_norm(((Quat){{0.7f, 0.1f, 0.f, 0.7f}})));
        CHANGED("how fast", c->fps, 12.f);
        CHANGED("round", c->looped, !c->looped);
        CHANGED("its name", c->name, "Idle_Loop");
        CHANGED("fewer frames", c->frames.n, c->frames.n - 1);
        CHANGED("its fall", c->physics, &hit);
        CHANGED("let go", c->physics, &fell);
        CHANGED("the clips the other way", f.clips.p[0], f.clips.p[2]);
        CHANGED("a clip less", f.clips.n, 2);
        CHANGED("a point", f.mesh.at.p[f.mesh.at.n / 2], v3(0.4f, 0.4f, 0.4f));
        CHANGED("a bone", f.joints.p[1].rest.t, v3(0.1f, 0.f, 0.9f));
        CHANGED("a bone's name", f.joints.p[1].name, "a bone");
        CHANGED("what a point hangs on", f.skin.p[0].c[0].bone, (uint16_t)(f.joints.n - 1));
        CHANGED("a material", f.mats.p[0], "Lead");
        if (f.parts.n) CHANGED("a part", f.parts.p[f.parts.n - 1], "the last of all");
        CHANGED("its name", f.name, "SK_Other");
        CHANGED("how a cloth fell", f.cloth.p[0].said.findings.p[0].message, "it fell off");
        CHANGED("the cloth is right", f.cloth.p[0].said.findings.p[0].bad, false);
        CHANGED("a shape", f.morphs, ((Morphs){0}));
        // What is of its first material is taken off as hair, and all points after it are other ones.
        Words hairy = {0};
        PUSH(&m, hairy, f.mats.p[0]);
        CHANGED("hair", f.hairy, hairy);
        CHANGED("what is loose", f.loose, f.loose + 1);
        for (size_t l = 0; l < f.mesh.layers.n; l++) if (f.mesh.layers.p[l].data.kind == OF_U32 && f.mesh.layers.p[l].data.u32.n) CHANGED(f.mesh.layers.p[l].name, f.mesh.layers.p[l].data.u32.p[0], 1u);
        // Of what no look at it asks: the same, and found again.
        SAME("read at the end", said_of(&m, &f, &shelf), first);
        read++;
        mem_close(&m);
    }
    uint64_t freed;
    char sub[64];
    shelf_trim(dir, 0, &freed);
    snprintf(sub, sizeof sub, "%s/judged", dir);
    rmdir(sub);
    snprintf(sub, sizeof sub, "%s/short", dir);   // the note a store leaves of what it let go while new (paint/shelf.c, shelf_went)
    unlink(sub);
    if (rmdir(dir)) { printf("something is left in %s\n", dir); return 1; }
    printf("%zu bodies kept, %zu changes, %zu of them seen\n", read, tried, other);
    return !read || other * 4 < tried;
}
/// What is said of a box on a wheel's bone that has turned so far when its loop begins again, or stands for two seconds.
static bool wheel(float turned, bool body, const char *check) {
    static const uint32_t OF[36] = {0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};
    Mem m;
    mem_open(&m);
    Figure f = {.name = "SK_Wheel"};
    const char *names[2] = {"root", body ? "spine_01" : "wheel"};
    for (size_t j = 0; j < 2; j++) PUSH(&m, f.joints, ((Joint){names[j], j ? 0 : NO_BONE, {.t = v3(0.f, 0.f, j ? 1.f : 0.f), .r = {{0.f, 0.f, 0.f, 1.f}}, .s = {{1.f, 1.f, 1.f}}}}));
    V3s at = {0}; Tris tris = {0}; Ids of = {0};
    PUSH(&m, f.parts, "Wood"); PUSH(&m, f.mats, "Wood");
    for (int i = 0; i < 8; i++) { PUSH(&m, at, v3(i & 1 ? .3f : -.3f, i & 2 ? .05f : -.05f, i & 4 ? 1.3f : .7f)); PUSH(&m, f.skin, ((Hang){.c = {{1, 1.f}}})); }
    for (int i = 0; i < 12; i++) { PUSH(&m, tris, ((Tri){{OF[i * 3], OF[i * 3 + 1], OF[i * 3 + 2]}})); PUSH(&m, of, 0); }
    f.mesh = mesh_of_tris(&m, at, tris);
    if (!mesh_set(&m, &f.mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = of}) || !mesh_set(&m, &f.mesh, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = of})) give_up("no such layer");
    Clip c = {.name = "Run", .fps = 30.f, .looped = true};
    for (int i = 0; i <= 60; i++) {
        Pose p = {0}; const float a = turned * (float)i / 60.f * 0.5f * 0.017453293f;
        PUSH(&m, p, f.joints.p[0].rest); PUSH(&m, p, f.joints.p[1].rest);
        p.p[1].r = (Quat){{0.f, sinf(a), 0.f, cosf(a)}};
        PUSH(&m, c.frames, p);
    }
    PUSH(&m, f.clips, c);
    const NearAsk near = {NULL, near_any};
    const JudgeMotion o = judge_clip(&m, &f, &c, near, 1);
    bool is = false;
    for (size_t i = 0; i < o.findings.n; i++) is |= !strcmp(o.findings.p[i].check, check);
    mem_close(&m);
    return is;
}
static int wheels(void) {
    const struct { float turned; bool body; const char *check; bool want; } ALL[] = {{360.f, false, "loop", false}, {90.f, false, "loop", false}, {180.f, false, "loop", false}, {45.f, false, "loop", true}, {120.f, false, "loop", true}, {0.f, false, "lifeless", false}, {0.f, true, "lifeless", true}};
    int bad = 0;
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) if (wheel(ALL[i].turned, ALL[i].body, ALL[i].check) != ALL[i].want) { printf("turned %g%s: %s is %ssaid\n", (double)ALL[i].turned, ALL[i].body ? ", a body" : "", ALL[i].check, ALL[i].want ? "not " : ""); bad = 1; }
    if (!bad) printf("a square wheel comes round every 90 degrees, a door need not breathe\n");
    return bad;
}
/// Twelve links on a wheel of one metre go three places on in a loop, or, `lost`, one of them somewhere else.
static bool belt_wrong(bool lost) {
    Mem m; mem_open(&m);
    Figure f = {.name = "SK_Belt"};
    PUSH(&m, f.joints, ((Joint){"root", NO_BONE, trs_at(v3(0.f, 0.f, 0.f))}));
    Clip c = {.name = "drive", .fps = 8.f, .looped = true};
    #define LINK(i, by) v3(0.f, cosf(((float)(i) + (by)) * 0.5235988f), 1.f + sinf(((float)(i) + (by)) * 0.5235988f))
    for (int i = 0; i < 12; i++) PUSH(&m, f.joints, ((Joint){rig_words(&m, "track_%02d_l", i + 1), 0, trs_at(LINK(i, 0.f))}));
    for (int k = 0; k <= 6; k++) {
        Pose p = {0};
        PUSH(&m, p, trs_at(v3(0.f, 0.f, 0.f)));
        for (int i = 0; i < 12; i++) {
            float by = (float)k * 0.5f;
            Trs t = trs_at(LINK(i, by));
            t.r = quat_euler(d3((double)by * 30., 0., 0.));
            if (lost && i == 4 && k == 6) t.t = v3(0.f, 3.f, 0.f);
            PUSH(&m, p, t);
        }
        PUSH(&m, c.frames, p);
    }
    PUSH(&m, f.clips, c);
    const NearAsk near = {NULL, near_any};
    JudgeMotion o = judge_clip(&m, &f, &c, near, 1);
    bool is = false;
    for (size_t i = 0; i < o.findings.n; i++) is |= !strcmp(o.findings.p[i].check, "loop");
    mem_close(&m);
    return is;
}
static int belt(void) {
    if (belt_wrong(false)) SAY_("a belt's loop does not meet, it says\n");
    if (!belt_wrong(true)) SAY_("a belt with a link lost meets, it says\n");
    printf("a belt meets, a torn one does not\n");
    return 0;
}
/// Whether a leg is said to jump that turns by so many degrees from each of 31 poses to the next.
static bool bought_too;                                              // `leaps` asks as of a file somebody else made
static bool leaps(const float step[30], float held) {
    static const uint32_t OF[36] = {0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};
    static const char *const NAMES[5] = {"root", "pelvis", "thigh_l", "calf_l", "foot_l"};
    static const float HIGH[5] = {0.f, 1.f, -.05f, -.4f, -.4f};
    Mem m;
    mem_open(&m);
    Figure f = {.name = "SK_Leg"};
    for (size_t j = 0; j < 5; j++) PUSH(&m, f.joints, ((Joint){NAMES[j], j ? j - 1 : NO_BONE, {v3(0.f, 0.f, HIGH[j]), {{0.f, 0.f, 0.f, 1.f}}, v3(1.f, 1.f, 1.f)}}));
    PUSH(&m, f.mesh.from, 0);
    for (uint32_t i = 0; i < 8; i++) { PUSH(&m, f.mesh.at, v3(i & 1 ? .2f : -.2f, i & 2 ? .2f : -.2f, i & 4 ? 1.f : 0.f)); PUSH(&m, f.skin, ((Hang){{{2, 1.f}}})); }
    for (size_t i = 0; i < 36; i++) { PUSH(&m, f.mesh.corners, OF[i]); if (i % 3 == 2) PUSH(&m, f.mesh.from, (uint32_t)f.mesh.corners.n); }
    PUSH(&m, f.mats, "Skin");
    Clip c = {.name = "Stride", .fps = 30.f, .held = held};
    float at = 0.f;
    for (size_t i = 0; i < 31; i++) {
        Pose p = rig_rest(&m, &f);
        const float half = at * 0.0087266463f;
        p.p[2].r = (Quat){{sinf(half), 0.f, 0.f, cosf(half)}};
        PUSH(&m, c.frames, p);
        if (i < 30) at += step[i];
    }
    const NearAsk near = {NULL, near_any};
    JudgeMotion o = judge_clip(&m, &f, &c, near, 1);
    if (bought_too) judge_bought(&f, &c, &o.findings);
    bool is = false;
    for (size_t i = 0; i < o.findings.n; i++) is |= !strcmp(o.findings.p[i].check, "jump") && !o.findings.p[i].quiet;
    mem_close(&m);
    return is;
}
static int strides(void) {
    // Fast through its seam and slow between, 0 in all; then short of where it began; and one that stops within a step.
    float whole[30], cut[30], stops[30];
    for (int i = 0; i < 30; i++) { whole[i] = i == 0 || i > 27 ? 13.f : -39.f / 27.f; cut[i] = i == 0 || i > 27 ? 13.f : -1.f; stops[i] = i == 14 ? 14.f : i == 13 ? 3.f : 0.f; }
    if (leaps(whole, 0.f) || !leaps(cut, 0.f)) { printf("a stride that ends as it began %s, one cut off %s\n", leaps(whole, 0.f) ? "jumps" : "is well", leaps(cut, 0.f) ? "jumps" : "is well"); return 1; }
    if (leaps(stops, 0.5f) || !leaps(stops, 0.f)) { printf("a leg that stops between two poses held %s, one not held %s\n", leaps(stops, 0.5f) ? "jumps" : "is well", leaps(stops, 0.f) ? "jumps" : "is well"); return 1; }
    printf("strides that meet and that do not\n");
    return 0;
}
/// A body of legs and arms, turned about X by so many degrees and as large; `legs` 0: its legs have names that say nothing.
static Figure upright(Mem *m, float turned, float large, bool named, bool squats) {
    static const struct { const char *name; size_t on; V3 at; } OF[12] = {{"root", NO_BONE, {{0.f, 0.f, 0.f}}}, {"pelvis", 0, {{0.f, 0.f, .95f}}}, {"spine_01", 1, {{0.f, 0.f, .2f}}}, {"head", 2, {{0.f, 0.f, .5f}}},
        {"thigh_l", 1, {{.1f, 0.f, 0.f}}}, {"calf_l", 4, {{0.f, 0.f, -.45f}}}, {"foot_l", 5, {{0.f, 0.f, -.42f}}}, {"thigh_r", 1, {{-.1f, 0.f, 0.f}}}, {"calf_r", 7, {{0.f, 0.f, -.45f}}}, {"foot_r", 8, {{0.f, 0.f, -.42f}}},
        {"hand_l", 2, {{.6f, 0.f, .3f}}}, {"hand_r", 2, {{-.6f, 0.f, .3f}}}};
    Figure f = {.name = "SK_Upright"};
    const float half = turned * .0087266463f;
    for (size_t j = 0; j < 12; j++) {
        const bool leg = j > 3 && j < 10;
        PUSH(m, f.joints, ((Joint){named || !leg ? SPOT(OF, j).name : rig_words(m, "bone_%zu", j), SPOT(OF, j).on, {mul(SPOT(OF, j).at, large), {{j ? 0.f : sinf(half), 0.f, 0.f, j ? 1.f : cosf(half)}}, v3(1.f, 1.f, 1.f)}}));
    }
    // A toad: each leg out to its own side.
    if (squats) for (size_t j = 5; j < 10; j++) if (j != 7) f.joints.p[j].rest.t = v3(j < 7 ? .4f : -.4f, .1f, 0.f);
    return f;
}
static int uprights(void) {
    static const struct { float turned, large, tall; bool named; const char *check, *words; bool squats; } ALL[] = {
        {0.f, 1.f, 1.8f, true, NULL, "", false}, {90.f, 1.f, .4f, true, "up", "lies down: its legs run along Y", false}, {180.f, 1.f, 1.8f, true, "up", "stands on its head", false}, {0.f, 10.f, 18.f, true, "size", "18 m tall", false},
        {90.f, 1.f, .4f, false, NULL, "", false}, {20.f, 1.f, 1.8f, true, NULL, "", false}, {0.f, 1.f, .08f, true, NULL, "", true}};
    int wrong = 0;
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        Mem m;
        mem_open(&m);
        const Figure f = upright(&m, ALL[i].turned, ALL[i].large, ALL[i].named, ALL[i].squats);
        RigFindings l = {0};
        judge_stands(&m, &f, rig_stands(&m, &f), ALL[i].tall, &l);
        const bool right = ALL[i].check ? l.n == 1 && !strcmp(l.p[0].check, ALL[i].check) && strstr(l.p[0].message, ALL[i].words) : !l.n;
        printf("turned %g, %g times as large: %s%s\n", (double)ALL[i].turned, (double)ALL[i].large, l.n ? l.p[0].message : "nothing", right ? "" : "  WRONG");
        wrong += !right;
        mem_close(&m);
    }
    // One pose of 31 out of line by 50 degrees; and a leg that turns as far in five.
    float pop[30] = {0.f}, swing[30] = {0.f};
    pop[13] = 50.f;
    pop[14] = -50.f;
    for (int i = 0; i < 5; i++) { swing[10 + i] = 10.f; swing[15 + i] = -10.f; }
    if (!leaps(pop, 0.f) || leaps(swing, 0.f)) { printf("one pose out of line %s, a swing %s\n", leaps(pop, 0.f) ? "jumps" : "is well", leaps(swing, 0.f) ? "jumps" : "is well"); wrong++; }
    // The right leg walks: the left with it, with no key at all, and as little as one that is stood on.
    for (int k = 0; k < 3; k++) {
        Mem m;
        mem_open(&m);
        Figure f = upright(&m, 0.f, 1.f, true, false);
        PUSH(&m, f.mesh.from, 0);
        Clip c = {.name = "Walk", .fps = 30.f, .looped = true};
        for (size_t i = 0; i < 31; i++) {
            Pose p = rig_rest(&m, &f);
            const float a = .25f * sinf((float)i * .20943951f), b = k == 1 ? 0.f : k ? .04f * a : -a;
            p.p[7].r = (Quat){{sinf(a), 0.f, 0.f, cosf(a)}};
            p.p[4].r = (Quat){{sinf(b), 0.f, 0.f, cosf(b)}};
            PUSH(&m, c.frames, p);
        }
        const NearAsk near = {NULL, near_any};
        const JudgeMotion o = judge_clip(&m, &f, &c, near, 1);
        const char *said = NULL;
        for (size_t i = 0; i < o.findings.n; i++) if (!strcmp(o.findings.p[i].check, "still")) said = o.findings.p[i].message;
        const bool right = k == 1 ? said && strstr(said, "thigh_l never turns while thigh_r") : !said;
        printf("%s: %s%s\n", k == 1 ? "a leg with no keys" : k ? "a leg that is stood on" : "two legs", said ? said : "nothing", right ? "" : "  WRONG");
        wrong += !right;
        mem_close(&m);
    }
    return wrong != 0;
}
/// A clip and the same with each pose twice, at twice the frames a second: `Clip.held`. Of a foot alone less is asked.
static int film(uint32_t from, uint32_t n) {
    size_t said = 0;
    for (uint32_t seed = from; seed < n; seed++) {
        Mem m;
        mem_open(&m);
        Trial own = {.s = mixed(seed, 23), .m = &m, .sum = 1u}, *t = &own;
        const NearAsk near = {NULL, near_any};
        const Figure f = trial_dressed(t);
        const Clip c = trial_moved(t, &f, 4 + any(t, 20));
        Clip h = c;
        h.frames = (Poses){0};
        h.morphs = (FloatsList){0};
        for (size_t i = 0; i < c.frames.n; i++) for (int k = 0; k < (i + 1 < c.frames.n ? 2 : 1); k++) { PUSH(&m, h.frames, c.frames.p[i]); if (i < c.morphs.n) PUSH(&m, h.morphs, c.morphs.p[i]); }
        h.fps = c.fps * 2.f;
        h.held = 2.f;
        const JudgeMotion a = judge_clip(&m, &f, &c, near, 2), b = judge_clip(&m, &f, &h, near, 2);
        size_t j = 0;
        for (size_t i = 0; i < a.findings.n; i++) {
            const RigFinding *x = &a.findings.p[i];
            const bool same = j < b.findings.n && !strcmp(x->check, b.findings.p[j].check) && !strcmp(x->message, b.findings.p[j].message);
            if (same) { j++; said++; }
            else if (strcmp(x->check, "slide")) { printf("clip %u: of its film nothing is said of: %s, %s\n", seed, x->check, x->message); return 1; }
        }
        if (j != b.findings.n) { printf("clip %u: of its film alone it is said: %s\n", seed, b.findings.p[j].message); return 1; }
        mem_close(&m);
    }
    printf("%zu findings, the same of a film\n", said);
    return said ? 0 : 1;
}
/// Of what somebody else made only that is told what nobody means: each kind just under and over what it is told from, and that all that is measured is
/// said with its unit, for judge_bought reads it there.
static int bought(void) {
    static const struct { const char *check, *said; bool tell; } OF[] = {
        {"torn", "one sees into skin, its wrong side out or a hole in it, 60 cm2, near head at (0, 0, 1), at 0.20 s", true},
        {"torn", "one sees into skin, its wrong side out or a hole in it, 19 cm2, near head at (0, 0, 1), at 0.20 s", false},
        {"ground", "foot.l is 11.5 cm under the floor at 0.7 s", true}, {"ground", "foot.l is 4.9 cm under the floor at 0.7 s", false}, {"ground", "no foot ever stands on the floor", false},
        {"slide", "foot.l slides 9.2 cm while it stands, from 0 s", true}, {"slide", "foot.l slides 7.2 cm while it stands, from 0 s", false},
        {"clip", "wrist.l is 19.4 cm inside the body at 0.27 s", true}, {"clip", "wrist.l is 4.5 cm inside the body at 0.27 s", false},
        {"jump", "lowerleg.r jumps 67 degrees in one frame at 0.67 s (2 jumps in all)", true}, {"jump", "lowerleg.r jumps 13 degrees in one frame at 0.67 s", false},
        {"jump", "LeftHandMiddle2 jumps 67 degrees in one frame at 0.67 s", false},
        {"balance", "its weight is 62 cm in front of its feet from 0.57 to 0.97 s: it would fall", false}, {"length", "the clip has one frame", false},
        {"stretch", "upperarm.r moves 11.0 cm off its length", false}, {"root", "the root Hips stands 11.65 m from the origin", false}, {"weight", "hand.r strikes at 9.4 m/s at 0.27 s", false}};
    Mem m;
    mem_open(&m);
    Figure f = {.name = "SK_One"};
    PUSH(&m, f.mesh.at, v3(0.f, 0.f, 0.f)); PUSH(&m, f.mesh.at, v3(.3f, .3f, 1.f));
    Clip walk = {.name = "Walking_B", .fps = 30.f}, dodge = {.name = "Dodge", .fps = 30.f};
    unsigned bad = 0;
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) for (int k = 0; k < 2; k++) {
        RigFindings l = {0};
        PUSH(&m, l, ((RigFinding){.check = OF[i].check, .error = true, .message = OF[i].said, .fix = ""}));
        judge_bought(&f, k ? &dodge : &walk, &l);
        const bool want = OF[i].tell && !(k && !strcmp(OF[i].check, "slide"));                  // in a dodge feet slide
        if (l.p[0].quiet == want || l.p[0].error != want) { bad++; printf("%s: %s: %s\n", k ? "Dodge" : "Walking_B", OF[i].said, want ? "not told" : "told"); }
    }
    // A knee that pops, and one that is quick.
    float pops[30] = {0}, quick[30] = {0};
    pops[14] = 50.f; quick[14] = 20.f;
    if (!leaps(quick, 0.f)) { bad++; puts("20 degrees in one frame are no jump of a clip made here"); }
    bought_too = true;
    if (leaps(quick, 0.f) || !leaps(pops, 0.f)) { bad++; puts("of a bought clip 20 degrees are told, or 50 are not"); }
    // What is measured of real bodies is said with its unit.
    static const char *const UNIT[][2] = {{"torn", " cm2"}, {"poke", " cm2"}, {"slide", " cm"}, {"clip", " cm"}, {"jump", " degrees"}, {"hinge", " degrees"}};
    size_t seen[6] = {0};
    for (uint32_t seed = 0; seed < 24; seed++) {
        Mem one;
        mem_open(&one);
        Trial own = {.s = mixed(seed, 23), .m = &one, .sum = 1u}, *t = &own;
        const NearAsk near = {NULL, near_any};
        const Figure b = trial_dressed(t);
        const Clip c = trial_moved(t, &b, 4 + any(t, 20));
        const JudgeMotion a = judge_clip(&one, &b, &c, near, 2);
        for (size_t i = 0; i < a.findings.n; i++) for (size_t k = 0; k < 6; k++) if (!strcmp(a.findings.p[i].check, UNIT[k][0])) {
            const char *at = strstr(a.findings.p[i].message, UNIT[k][1]);
            if (at && at > a.findings.p[i].message && at[-1] >= '0' && at[-1] <= '9') seen[k]++; else { bad++; printf("%s says no%s: %s\n", UNIT[k][0], UNIT[k][1], a.findings.p[i].message); }
        }
        mem_close(&one);
    }
    static const char OURS[] = "glTF....{\"asset\":{\"version\":\"2.0\",\"generator\":\"relay-art\"}", THEIRS[] = "glTF....{\"asset\":{\"generator\":\"Blender\"}";
    if (!judge_ours((const uint8_t *)OURS, sizeof OURS) || judge_ours((const uint8_t *)THEIRS, sizeof THEIRS) || judge_ours((const uint8_t *)OURS, 20)) { bad++; puts("whose a file is is not known"); }
    mem_close(&m);
    printf("what is bought: %u wrong; %zu tears, %zu pokes, %zu slides, %zu hands, %zu jumps, %zu hinges said with their units\n", bad, seen[0], seen[1], seen[2], seen[3], seen[4], seen[5]);
    return bad != 0;
}
int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "wheel")) return wheels();
    if (argc > 1 && !strcmp(argv[1], "belt")) return belt();
    if (argc > 1 && !strcmp(argv[1], "bought")) return bought();
    if (argc > 1 && !strcmp(argv[1], "round")) return strides();
    if (argc > 1 && !strcmp(argv[1], "stands")) return uprights();
    if (argc > 2 && !strcmp(argv[1], "film")) return film(argc > 3 ? (uint32_t)atoi(argv[3]) : 0, (uint32_t)atoi(argv[2]));
    if (argc > 1 && !strcmp(argv[1], "boots")) return boots();
    if (argc > 1 && !strcmp(argv[1], "small")) return small_ones();
    if (argc > 1 && !strcmp(argv[1], "kept")) return kept(argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 0);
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
