// The clips of anybody's figure judged as they are played (played/): of whatever a file says of bones and their movement, an answer, and a strip of the worst. The first
// byte says what is asked of it, the next two put a number that is none, or one far too large, somewhere in a pose.
#include "fuzz/fuzz_glb.h"
#include <math.h>
#include "fig/fig.h"
#include "played/played.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    static const char *const NAMES[8] = {"Walk", "Idle_Loop", "Jump", "Sit", "Death", "", "Attack", "Swim"};
    Mem m;
    mem_open(&m);
    const char *why = NULL;
    Figure f = {0};
    // What it makes of a long clip is as of a short one, and takes its time.
    if (n > 3 && fig_read(&m, p + 3, n - 3, "x", 1, &f, &why) && f.joints.n < 200 && f.mesh.at.n < 5000) {
        Clips some = {0};
        for (size_t i = 0; i < f.clips.n && i < 2; i++) {
            Clip c = f.clips.p[i];
            if (c.frames.n > 90) c.frames.n = 90;
            if (p[0] & 1) c.name = NAMES[(p[0] >> 1) % 8];
            if (p[0] & 16) c.looped = !c.looped;
            if (p[1] && c.frames.n && c.frames.p[p[2] % c.frames.n].n) {
                Pose *at = &c.frames.p[p[2] % c.frames.n];
                static const float ODD[4] = {NAN, INFINITY, 1e30f, -1e6f};
                Trs *x = &at->p[p[1] % at->n];
                if (p[1] & 128) x->r.c[p[2] % 4] = ODD[p[2] % 3]; else x->t.c[p[2] % 3] = ODD[p[1] % 4];
            }
            PUSH(&m, some, c);
        }
        f.clips = some;
        const PlayedTolds o = played_told(&m, &f, !(p[0] & 32), 1);
        if (o.n != f.clips.n) give_up("a clip is lost");
        for (size_t i = 0; i < o.n; i++) for (size_t k = 0; k < o.p[i].is.n; k++) {
            const PlayedFault *l = &o.p[i].is.p[k];
            if (!l->is.check || !l->is.message || !*l->is.message || !l->is.fix) give_up("told without words");
            if (!(l->far >= 1.f) || (k && o.p[i].is.p[k - 1].far < l->far)) give_up("not the worst first, or no fault at all");
            if (l->bone != NO_BONE && l->bone >= f.joints.n) give_up("of a bone that is not there");
            if (!k && p[0] & 64) { const ViewSheet s = played_strip(&m, o.on, o.p[i].clip, l); LOOK(s.rgba); if (s.rgba.n != (size_t)s.wide * s.high * 4) give_up("a picture that is not as large as it says"); }
        }
    }
    mem_close(&m);
    return 0;
}
