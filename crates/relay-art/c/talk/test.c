// Faces that act, by themselves for the checkers, on bodies of roam/trial.h with the shapes a face has and two eyes:
//   test acts <n>   n acts of all kinds, sound and spoilt        test shared   the same from many threads at once
// run: acts 300
// threads: shared
#include "roam/trial.h"
#include "talk/talk.h"

static const char *const SHAPES[11] = {"blink_l", "blink_r", "smile_l", "smile_r", "squint", "brow_up", "brow_down", "sneer", "frown", "jaw_open", "pucker"};
static const char *const SAID[8] = {"Hold the GATE! Nobody gets through.", "", "\xCE\xA3\xCE\x91\xCE\xA3 \xC4\xB0x ough tion 4027", "a, b; c \xE2\x80\xA6", "ee", "\xE2\x84\xAA", "  \n ", "SCHOOL thigh quick mama"};
static uint64_t acts(uint32_t seed, size_t *went) {
    Mem m;
    mem_open(&m);
    Trial own = {.s = mixed(seed, 5), .bad = seed % 3 == 2, .m = &m, .sum = 14695981039346656037u}, *t = &own;
    Figure f = trial_body(t, (int)(seed % 4));
    f.morphs = (Morphs){0};
    if (any(t, 6)) for (int k = 0; k < 11; k++) { turn(t); if (any(t, 12)) PUSH(&m, f.morphs, (Morph){.name = SHAPES[k]}); }
    turn(t);
    const char *why = "";
    NearAsk near = {NULL, near_any};
    size_t head = 0;
    while (head < f.joints.n && strcmp(f.joints.p[head].name, "head")) head++;
    if (any(t, 5) && head < f.joints.n && f.mesh.at.n) {
        // Two balls of points at the end of the mesh, of a material of their own, and eyes found in them.
        V3 at = rig_stands(&m, &f).p[head].t;
        V3s p = {0};
        for (size_t v = 0; v < f.mesh.at.n; v++) PUSH(&m, p, f.mesh.at.p[v]);
        Tris tris = {0};
        for (size_t c = 0; c + 2 < f.mesh.corners.n; c += 3) PUSH(&m, tris, (Tri){{f.mesh.corners.p[c], f.mesh.corners.p[c + 1], f.mesh.corners.p[c + 2]}});
        size_t skins = tris.n;
        for (int s = 0; s < 2; s++) for (uint32_t k = 0; k < 24; k++) {
            float u = (float)k * .7f, w = (float)(k % 5) * .5f;
            PUSH(&m, p, add(at, v3((s ? -.03f : .03f) + .012f * sinf(w) * cosf(u), -.08f - .012f * cosf(w), .012f * sinf(w) * sinf(u))));
            PUSH(&m, f.skin, rig_whole(head));
            if (k > 1) PUSH(&m, tris, (Tri){{(uint32_t)p.n - 3, (uint32_t)p.n - 2, (uint32_t)p.n - 1}});
        }
        f.mesh = mesh_of_tris(&m, p, tris);
        Ids mat = {0};
        for (size_t k = 0; k < tris.n; k++) PUSH(&m, mat, k >= skins);
        Data d = {.kind = OF_U32, .u32 = mat};
        if (!mesh_set(&m, &f.mesh, "mat", BY_FACE, &d)) give_up("no such layer");
        PUSH(&m, f.mats, "eyes");
        if (!talk_eyes(&m, &f, any(t, 9) ? "eyes" : "glass", &why)) words(t, why);
        else for (size_t j = 0; j < f.joints.n; j++) for (int k = 0; k < 3; k++) num(t, f.joints.p[j].rest.t.c[k]);
    }
    turn(t);
    Clip c = {.fps = 30.f, .looped = any(t, 3) == 0, .frames = member_still(&m, &f, any(t, 9) ? 40 + any(t, 60) : 1)};
    if (any(t, 4) == 0) PUSH(&m, c.tossed, (V2){{.3f, .6f}});
    PUSH(&m, c.events, (Event){.name = "hit", .t = .5f, .long_ = -1.f});
    for (int k = 0; k < 3; k++) {
        turn(t);
        RFaceAct a = {.how = (RFaceHow)any(t, 4), .start = odd(t, real(t)), .end = {any(t, 2) == 0, odd(t, 1. + real(t))}, .fade = odd(t, .2), .much = odd(t, 1.), .seed = any(t, 1000)};
        RSpot at = {.is = SPOT_ON, .on = said(any(t, 6) ? "head^0,-1,0" : "nobody+1")}, on = {.is = SPOT_AT, .at = d3(odd(t, both(t)), odd(t, -1.), 1.5)};
        a.at = any(t, 3) ? any(t, 2) ? &at : &on : NULL;
        a.text = a.how == FACE_HOW_EXPRESS ? said(any(t, 15) ? talk_FEELINGS[any(t, 12)] : "glee") : said(SAID[any(t, 8)]);
        RRealText s[4] = {{0., said("AA1")}, {.2, said("m")}, {odd(t, .4), said(any(t, 9) ? "ow" : "??")}, {.5, said("SIL")}};
        if (any(t, 3) == 0) a.sounds = (RRealTexts){s, 4, 4};
        // How long a blink's clip is goes by numbers a recipe's calls keep sound.
        if (!(a.much > -1e9)) a.much = 1.;
        if (talk_act(&near, &m, &f, &c, &a, &why)) ++*went; else words(t, why);
        num(t, (float)talk_seconds(&m, a.text));
    }
    RPlay plays[2] = {{.what = (RPlayWhat)any(t, 11), .kind = said("laugh"), .power = 1., .seed = 4, .count = 1}, {.what = PLAY_WHAT_STRIKE, .kind = said("slash"), .power = odd(t, 1.), .seed = 5, .count = 1}};
    Jsons did = {0};
    for (int k = 0; k < 2; k++) { JsonPairs o = {0}; member_tell(&m, &o, "from", member_real(&m, .4 * k)); if (k) member_tell(&m, &o, "to", member_real(&m, 1.)); PUSH(&m, did, limb_object(o)); }
    talk_lives(&near, &m, &f, &c, plays, any(t, 3), did, 0.);
    for (size_t i = 0; i < c.frames.n; i++) for (size_t j = 0; j < c.frames.p[i].n; j++) for (int k = 0; k < 4; k++) num(t, c.frames.p[i].p[j].r.c[k]);
    for (size_t i = 0; i < c.morphs.n; i++) for (size_t j = 0; j < c.morphs.p[i].n; j++) num(t, c.morphs.p[i].p[j]);
    for (size_t i = 0; i < c.notes.n; i++) words(t, c.notes.p[i]);
    uint64_t sum = own.sum;
    mem_close(&m);
    return sum;
}
typedef struct { uint64_t sum[24]; size_t went[24]; } Shared;
static void some(void *of, size_t from, size_t to) { Shared *s = of; for (size_t i = from; i < to; i++) s->sum[i] = acts((uint32_t)i, &s->went[i]); }
int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "shared")) {
        Shared a = {0};
        share(24, 1, 4, some, &a);
        for (uint32_t i = 0; i < 24; i++) { size_t w = 0; if (acts(i, &w) != a.sum[i]) { printf("%u is not the same from many threads\n", i); return 1; } }
        printf("24 the same\n");
        return 0;
    }
    uint64_t sum = 0;
    size_t went = 0, n = argc > 2 ? strtoul(argv[2], NULL, 10) : 100;
    for (uint32_t i = 0; i < n; i++) sum = sum * 31 + acts(i, &went);
    printf("%zu bodies, %zu acts went, %016lx\n", n, went, sum);
    return went ? 0 : 1;
}
