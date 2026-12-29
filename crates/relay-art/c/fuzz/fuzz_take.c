// The table a recorded face is in, read, and played on a head with the 52 shapes and on one with a few old ones.
#include "fuzz/fuzz.h"
#include "talk/take.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    static const double FPS[4] = {0., 1., 30., 240.};
    const uint8_t how = p[0];
    Mem m;
    mem_open(&m);
    Take take;
    const char *why = NULL;
    if (!take_read(&m, p + 1, n - 1, FPS[how & 3], &take, &why)) { if (!why || !*why) give_up("refused without a reason"); mem_close(&m); return 0; }
    double last = -1.;
    if (!take.lines.n || !take.is) give_up("nothing was read");
    for (size_t i = 0; i < take.lines.n; i++) {
        const TakeLine *l = &take.lines.p[i];
        if (!(l->t > last) || !isfinite(l->t)) give_up("its times do not go on");
        last = l->t;
        for (int k = 0; k < SPEAK_SHAPES; k++) if (!(l->by[k] >= 0.f && l->by[k] <= 1.f)) give_up("a shape of more than all of it");
        for (int k = 0; k < 3; k++) if (!isfinite(l->head[k])) give_up("a turn that is no number");
    }
    Figure f = {.name = "SK_Take"};
    PUSH(&m, f.joints, ((Joint){"neck_01", NO_BONE, TRS_HERE}));
    PUSH(&m, f.joints, ((Joint){"head", 0, TRS_HERE}));
    PUSH(&m, f.joints, ((Joint){"eye_l", 1, TRS_HERE}));
    static const char *const OLD[4] = {"blink_l", "jaw_open", "smile_r", "sneer"};
    for (int k = 0; k < (how & 4 ? 4 : SPEAK_SHAPES); k++) PUSH(&m, f.morphs, ((Morph){.name = how & 4 ? OLD[k] : speak_NAMES[k]}));
    Clip c = {.fps = how & 8 ? 60.f : 7.f, .looped = how & 16};
    for (int i = 0; i < 40; i++) PUSH(&m, c.frames, rig_rest(&m, &f));
    const RFaceAct a = {.how = FACE_HOW_TAKE, .start = how & 32 ? .7 : 0., .end = {how & 64, 2.}, .fade = .15, .much = how & 128 ? 5. : 1., .head = {how & 64, -2.}};
    if (!talk_took(&m, &f, &c, &a, &take, &why)) { if (!why || !*why) give_up("refused without a reason"); mem_close(&m); return 0; }
    for (size_t i = 0; i < c.morphs.n; i++) for (size_t k = 0; k < c.morphs.p[i].n; k++) if (!(c.morphs.p[i].p[k] >= 0.f && c.morphs.p[i].p[k] <= 1.f)) give_up("a face past its shapes");
    for (size_t i = 0; i < c.frames.n; i++) for (size_t j = 0; j < c.frames.p[i].n; j++) if (!isfinite(quat_degrees(c.frames.p[i].p[j].r))) give_up("a bone that is nowhere");
    mem_close(&m);
    return 0;
}
