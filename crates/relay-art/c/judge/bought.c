// What is found of a character or a clip somebody else made. The rules of clip.c, sense.c and touch.c are for a clip that is being made here: they say what to
// do better while it can still be done. Of a bought one a player's eye decides: feet that slide in a dodge, a weight ahead of its feet in a lunge, an arm
// drawn a little longer are how animators work, and of 307 clips of good free characters nine in ten had one or more of them (c/cloud/78.md).
// So only what nobody means is told of here: a knee that pops, a loop that does not meet, a body sunk in the floor, a hole one sees. The rest is `quiet`.
#include "judge/judge.h"

bool name_has(const char *name, const char *const *all, size_t n);               // c/over/broken.c

bool judge_ours(const uint8_t *file, size_t n) {
    static const char SAID[] = "\"generator\":\"relay-art";
    // It stands at the beginning of the text, which is at the beginning of the file.
    const size_t upto = n < 4096 ? n : 4096, long_ = sizeof SAID - 1;
    for (size_t i = 0; i + long_ <= upto; i++) if (!memcmp(file + i, SAID, long_)) return true;
    return false;
}
/// The number that stands before a word of a finding: what it measured. The tests hold that each is there.
static float said(const char *message, const char *unit) {
    const char *at = strstr(message, unit);
    if (!at) return 0.f;
    const char *from = at;
    while (from > message && ((from[-1] >= '0' && from[-1] <= '9') || from[-1] == '.')) from--;
    float whole = 0.f, part = 0.f, by = 1.f;
    bool after = false;
    for (; from < at; from++) {
        if (*from == '.') { after = true; continue; }
        if (after) part += (by *= .1f) * (float)(*from - '0'); else whole = whole * 10.f + (float)(*from - '0');
    }
    return whole + part;
}
/// How far a joint turns between the last two frames, and how far from the last to the first: what turns on and on meets its start by one more step.
static bool goes_on(const Figure *f, const Clip *c, const char *message) {
    const size_t n = c->frames.n;
    if (n < 3) return false;
    for (size_t j = 0; j < f->joints.n; j++) {
        const char *name = f->joints.p[j].name, *at = strstr(message, name);
        if (!*name || !at || at[strlen(name)] != ' ') continue;
        const Quat a = AT(AT(c->frames, n - 2), j).r, b = AT(AT(c->frames, n - 1), j).r, first = AT(AT(c->frames, 0), j).r;
        const float step = quat_degrees(quat_mul(quat_inv(a), b)), seam = quat_degrees(quat_mul(quat_inv(b), first));
        if (step > 3.f && seam < 1.5f * step + 3.f) return true;
    }
    return false;
}
static bool is(const RigFinding *x, const char *check) { return !strcmp(x->check, check); }
void judge_bought(const Figure *f, const Clip *c, RigFindings *l) {
    static const char *const WALKS[] = {"walk", "run", "jog", "sprint", "strafe"}, *const SMALL[] = {"finger", "thumb", "index", "middle", "ring", "pinky", "toe", "ball", "foot", "hand", "wrist", "tail", "hair"};
    Box3 box;
    if (!mesh_box(&f->mesh, &box)) return;
    const V3 size = sub(box.hi, box.lo);
    const float high = mostf(size.c[2], 1e-6f), big = mostf(high, mostf(size.c[0], size.c[1]));
    const bool walks = c && name_has(c->name, WALKS, sizeof WALKS / sizeof *WALKS);
    for (size_t i = 0; i < l->n; i++) {
        RigFinding *x = &l->p[i];
        const float cm = said(x->message, " cm") / 100.f, share_ = cm / high;
        bool tell = false;
        // Against its own size: a fox may be 80 m tall and is made by the same hands.
        if (is(x, "torn") || is(x, "poke")) tell = said(x->message, " cm2") * 1e-4f > .003f * big * big;
        else if (is(x, "jump")) tell = said(x->message, " degrees") > 30.f && !name_has(x->message, SMALL, sizeof SMALL / sizeof *SMALL);
        else if (is(x, "loop")) tell = c && !goes_on(f, c, x->message);
        else if (is(x, "ground") || is(x, "touch")) tell = share_ > .1f && strstr(x->message, "under") != NULL;
        else if (is(x, "slide")) tell = walks && share_ > .08f;
        else if (is(x, "clip")) tell = share_ > .08f;
        else if (is(x, "hinge")) tell = said(x->message, " degrees") > 30.f;
        if (tell) continue;
        x->quiet = true;
        x->error = false;
    }
}
