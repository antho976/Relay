// Faces that act, by themselves for the checkers, on bodies of roam/trial.h with the shapes a face has and two eyes:
//   test acts <n>   n acts of all kinds, sound and spoilt        test shared   the same from many threads at once
//   test close        a face with the 52 shapes: lips that must meet do, eyes look where they are told and keep still, thirty feelings differ, a take plays
// run: acts 300
// run: close
// threads: shared
#include "roam/trial.h"
#include "talk/take.h"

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
    // Some have the shapes of face capture, some of them or all.
    if (any(t, 3) == 0) { f.morphs = (Morphs){0}; for (int k = 0; k < SPEAK_SHAPES; k++) if (any(t, 20)) PUSH(&m, f.morphs, (Morph){.name = speak_NAMES[k]}); }
    for (int k = 0; k < 3; k++) {
        turn(t);
        RFaceAct a = {.how = (RFaceHow)any(t, 5), .start = odd(t, real(t)), .end = {any(t, 2) == 0, odd(t, 1. + real(t))}, .fade = odd(t, .2), .much = odd(t, 1.), .seed = any(t, 1000)};
        RSpot at = {.is = SPOT_ON, .on = said(any(t, 6) ? "head^0,-1,0" : "nobody+1")}, on = {.is = SPOT_AT, .at = d3(odd(t, both(t)), odd(t, -1.), 1.5)};
        a.at = any(t, 3) ? any(t, 2) ? &at : &on : NULL;
        a.text = a.how == FACE_HOW_EXPRESS ? said(any(t, 15) ? talk_FEELINGS[any(t, 30)] : "glee") : said(SAID[any(t, 8)]);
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
#define WANT(is, ...) do { if (!(is)) { printf(__VA_ARGS__); puts(""); return 1; } } while (0)
static size_t at_of(const char *name) { return (size_t)speak_shape(name); }
/// A body with a head, a neck and two eyes, and all 53 shapes.
static Figure talker(Mem *m) {
    Figure f = {.name = "SK_Talker"};
    PUSH(m, f.joints, ((Joint){"neck_01", NO_BONE, {.t = {{0.f, 0.f, 1.5f}}, .r = STILL, .s = {{1.f, 1.f, 1.f}}}}));
    PUSH(m, f.joints, ((Joint){"head", 0, {.t = {{0.f, 0.f, 0.1f}}, .r = STILL, .s = {{1.f, 1.f, 1.f}}}}));
    for (int s = 0; s < 2; s++) PUSH(m, f.joints, ((Joint){s ? "eye_r" : "eye_l", 1, {.t = {{s ? -0.032f : 0.032f, -0.08f, 0.05f}}, .r = STILL, .s = {{1.f, 1.f, 1.f}}}}));
    for (int k = 0; k < SPEAK_SHAPES; k++) PUSH(m, f.morphs, (Morph){.name = speak_NAMES[k]});
    return f;
}
/// Where an eye looks: its ball turned by the shapes, then by its bone, then by the head.
static V3 gaze(Mem *m, const Figure *f, const Clip *c, size_t i, bool left) {
    V3 ahead = v3(0.f, -1.f, 0.f), by = ahead;
    float yaw, up;
    for (int k = 0; k < SPEAK_SHAPES; k++) if (speak_look(k, left, &yaw, &up)) by = add(by, mul(sub(quat_turn(quat_mul(quat_axis(ZWAY, to_radians(yaw)), quat_axis(XWAY, to_radians(-up))), ahead), ahead), c->morphs.p[i].p[k]));
    return unit(quat_turn(rig_where(m, f, c->frames.p[i]).p[left ? 2 : 3].r, by));
}
static int close_by(void) {
    Mem own, *m = &own;
    mem_open(m);
    Figure f = talker(m);
    NearAsk near = {NULL, near_any};
    const char *why = "";
    // ---- lips
    for (int quick_ = 0; quick_ < 3; quick_++) for (int mood = 0; mood < 30; mood += 7) {
        Clip c = {.fps = quick_ == 2 ? 24.f : 30.f, .frames = member_still(m, &f, 160)};
        const RRealText S[7] = {{.1, said("AA")}, {.3, said("M")}, {.42, said("OW")}, {.6, said("B")}, {.68, said("AA")}, {.9, said("P")}, {.98, said("IY")}};
        RFaceAct feels = {.how = FACE_HOW_EXPRESS, .text = said(talk_FEELINGS[mood]), .fade = .2, .much = 1., .seed = 3}, says = {.how = FACE_HOW_SAY, .text = said("Mama bought Bob a map of my village"), .much = quick_ ? 1. : 2.};
        if (quick_ == 1) says.sounds = (RRealTexts){(RRealText *)S, 7, 7}; else says.end = (RRealOpt){true, 2.4};
        // Which was asked for first is the same.
        if (!talk_act(&near, m, &f, &c, mood % 2 ? &feels : &says, &why) || !talk_act(&near, m, &f, &c, mood % 2 ? &says : &feels, &why)) { puts(why); return 1; }
        size_t met = 0, wide = 0;
        bool on = false;
        for (size_t i = 0; i < c.frames.n; i++) {
            const float *v = c.morphs.p[i].p, jaw = v[at_of("jawOpen")], shut = v[at_of("mouthClose")];
            WANT(shut <= jaw + 1e-5f, "lips are pushed through each other: %g of %g", shut, jaw);
            bool now = shut > 0.f && shut >= jaw - 1e-3f && v[at_of("mouthUpperUpLeft")] < 0.02f && v[at_of("mouthLowerDownLeft")] < 0.02f && v[at_of("mouthFunnel")] < 0.02f;
            met += now && !on;
            on = now;
            wide += jaw > 0.25f && shut < 0.1f;
        }
        const size_t least_ = quick_ == 1 ? 3 : 6;               // m, b and p in what is said, two of them beside each other
        // A feeling that draws the lips apart and comes after goes on drawing at them; then only one that was there before gives way.
        if (mood % 2) WANT(met >= least_, "lips met %zu times of %zu in %s", met, least_, talk_FEELINGS[mood]);
        WANT(wide > 5, "the mouth never opened in %s", talk_FEELINGS[mood]);
    }
    // ---- eyes on a point keep still, and look at it, both of them
    Clip c = {.fps = 30.f, .frames = member_still(m, &f, 90)};
    RSpot at = {.is = SPOT_AT, .at = d3(.35, -1.2, 1.45)};
    RFaceAct eyes = {.how = FACE_HOW_EYES, .at = &at, .fade = .1, .much = 1., .seed = 5};
    if (!talk_act(&near, m, &f, &c, &eyes, &why)) { puts(why); return 1; }
    float worst = 0.f, moves = 0.f;
    for (int s = 0; s < 2; s++) {
        V3 eye = rig_stands(m, &f).p[s ? 3 : 2].t, to = unit(sub(v3(.35f, -1.2f, 1.45f), eye)), was = to;
        for (size_t i = 0; i < c.frames.n; i++) { V3 g = gaze(m, &f, &c, i, !s); worst = mostf(worst, to_degrees(acosf(withinf(dot(g, to), -1.f, 1.f)))); if (i) moves = mostf(moves, to_degrees(acosf(withinf(dot(g, was), -1.f, 1.f)))); was = g; }
    }
    WANT(worst < 0.4f, "an eye looks %g degrees past its point", worst);
    WANT(moves < 0.45f, "eyes on a point jump %g degrees", moves);
    // ---- thirty feelings: no two alike, on this face and on one of the nine old shapes
    float least_ = 9.f;
    size_t a_ = 0, b_ = 0;
    FloatsList all = {0};
    for (int k = 0; k < 30; k++) {
        Clip e = {.fps = 30.f, .frames = member_still(m, &f, 30)};
        RFaceAct x = {.how = FACE_HOW_EXPRESS, .text = said(talk_FEELINGS[k]), .fade = .1, .much = 1., .seed = 1};
        if (!talk_act(&near, m, &f, &e, &x, &why)) { puts(why); return 1; }
        PUSH(m, all, e.morphs.p[20]);
        for (int j = 0; j < k; j++) { float d = 0.f; for (int i = 0; i < SPEAK_SHAPES; i++) { float q = all.p[k].p[i] - all.p[j].p[i]; d += q * q; } if (sqrtf(d) < least_) { least_ = sqrtf(d); a_ = (size_t)j; b_ = (size_t)k; } }
    }
    WANT(least_ > 0.3f, "%s and %s are one face: %g apart", talk_FEELINGS[a_], talk_FEELINGS[b_], least_);
    // ---- a take, as it was recorded, and on a clip of another rate
    char csv[4096];
    int n = snprintf(csv, sizeof csv, "Timecode,BlendShapeCount,JawOpen,MouthSmileLeft,eyeBlink_R,HeadYaw\r\n");
    for (int i = 0; i < 61; i++) n += snprintf(csv + n, sizeof csv - (size_t)n, "11:59:%02d:%02d.%03d,61,%.4f,0.25,%d,0.2\r\n", 30 + i / 60, i % 60, 0, i / 60., i == 30);
    Take take;
    WANT(take_read(m, (const uint8_t *)csv, (size_t)n, 0., &take, &why), "%s", why);
    WANT(take.lines.n == 61 && take.fps == 60. && fabs(take.lines.p[60].t - 1.) < 1e-9, "a take of 61 pictures in a second is %zu in %g", take.lines.n, take.lines.p[take.lines.n - 1].t);
    Clip t = {.fps = 30.f, .frames = member_still(m, &f, 31)};
    RFaceAct plays = {.how = FACE_HOW_TAKE, .much = 1., .fade = 0.};
    WANT(talk_took(m, &f, &t, &plays, &take, &why), "%s", why);
    for (size_t i = 0; i < 31; i++) WANT(fabsf(t.morphs.p[i].p[at_of("jawOpen")] - (float)i / 30.f) < 1e-3f && fabsf(t.morphs.p[i].p[at_of("mouthSmileLeft")] - 0.25f) < 1e-3f, "picture %zu is not as it was recorded", i);
    WANT(t.morphs.p[15].p[at_of("eyeBlinkRight")] > 0.99f, "a blink was lost");
    float yaw = to_degrees(atan2f(quat_turn(rig_where(m, &f, t.frames.p[10]).p[1].r, v3(0.f, -1.f, 0.f)).c[0], -quat_turn(rig_where(m, &f, t.frames.p[10]).p[1].r, v3(0.f, -1.f, 0.f)).c[1]));
    WANT(fabsf(yaw - to_degrees(0.2f)) < 0.1f, "the head turned %g degrees of %g", yaw, to_degrees(0.2f));
    static const char *const BAD[4] = {"", "a,b,c\n1,2,3", "jawOpen,time\n", "jawOpen\nhello\n"};
    for (int i = 0; i < 4; i++) WANT(!take_read(m, (const uint8_t *)BAD[i], strlen(BAD[i]), 0., &take, &why) && *why, "%d is no take", i);
    printf("lips meet, eyes %.2f off and %.2f a frame, feelings %.2f apart, a take plays\n", worst, moves, least_);
    mem_close(m);
    return 0;
}
typedef struct { uint64_t sum[24]; size_t went[24]; } Shared;
static void some(void *of, size_t from, size_t to) { Shared *s = of; for (size_t i = from; i < to; i++) s->sum[i] = acts((uint32_t)i, &s->went[i]); }
int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "close")) return close_by();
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
