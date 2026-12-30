#include <float.h>
#include <stdlib.h>
#include "motion/move.h"

void gaze_say(Mem *m, RigFindings *out, const char *check, bool error, const char *said, const char *fix) { PUSH(m, *out, (RigFinding){.check = check, .error = error, .message = said, .fix = fix}); }

/// What of a body is looked at: the first bone of these there is, by its plain name.
typedef struct { Mem *m; const Seen *s; const Figure *f; const Clip *c; Words plain; float scale; RigFindings *out; Mem *to; } Eye;
static size_t first_of(const Eye *e, const char *const *names, size_t n) { for (size_t i = 0; i < n; i++) { size_t j = member_find(e->plain, names[i]); if (j != NO_BONE) return j; } return NO_BONE; }
#define FIRST(e, ...) first_of((e), (const char *const[]){__VA_ARGS__}, sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *))
static void tell(const Eye *e, const char *check, const char *said, const char *fix) { gaze_say(e->to, e->out, check, false, said, fix); }
/// Planned by an act of its own: it is meant to be as it is where a body does one thing with both arms or stands to attention.
static bool acted(const Clip *c) {
    static const char *const ACTS[3] = {"acts", "moves", "touch"};
    for (size_t i = 0; i < c->did.n; i++) for (int k = 0; k < 3; k++) for (size_t q = 0; c->did.p[i].kind == JSON_OBJECT && q < c->did.p[i].n; q++) { const JsonPair *p = &c->did.p[i].pairs[q]; if (p->len == strlen(ACTS[k]) && !memcmp(p->key, ACTS[k], p->len)) return true; }
    return false;
}

bool watch_tip(Mem *mem, const Figure *f, size_t j, size_t *bone, V3 *at) {
    Mem own, *m = &own;
    (void)mem;
    mem_open(m);
    Pose rest = rig_stands(m, f);
    float size = motion_scale(f, rest), far = 0.f;
    V3 from = AT(rest, j).t, best = from;
    Flags holds = {0};
    for (size_t k = 0; k < f->joints.n; k++) PUSH(m, holds, k == j || (rig_under(f, k, j) && f->joints.p[k].parent != NO_BONE && !strstr(moved_plain(m, f->joints.p[k].name), "_0")));
    size_t is = NO_BONE;
    for (size_t i = 0; i < f->skin.n && i < f->mesh.at.n; i++) {
        size_t k = f->skin.p[i].c[0].bone;
        if (!AT(holds, k)) continue;
        float l = len(sub(f->mesh.at.p[i], from));
        if (is == NO_BONE || rank(l) >= rank(far)) { is = k; far = l; best = f->mesh.at.p[i]; }
    }
    bool ok = is != NO_BONE && far > 0.16f * size;
    if (ok) { *bone = is; *at = quat_turn(quat_inv(AT(rest, is).r), sub(best, AT(rest, is).t)); }
    mem_close(m);
    return ok;
}
/// Whether what `held` says is of a finger that `grip()` closed on the thing itself.
bool watch_gripped(const Seen *s, const char *said) {
    const char *at = strstr(said, "near ");
    if (!at) return false;
    at += 5;
    const char *end = strstr(at, "near ");
    size_t n = strcspn(at, " ");
    if (end && (size_t)(end - at) < n) n = (size_t)(end - at);
    for (size_t j = 0; j < s->f->joints.n; j++) {
        const char *name = s->f->joints.p[j].name;
        if (strlen(name) != n || memcmp(name, at, n)) continue;
        for (size_t i = 0; i < s->f->holds.n; i++) { const Hold *h = s->f->holds.p[i]; if (h->has_on && h->hand->joint != j && rig_under(s->f, j, h->hand->joint)) return true; }
        return false;
    }
    return false;
}
/// The second hand is brought to what both hold whatever its arm goes through on the way.
void watch_arm(Mem *m, const Seen *s, RigFindings *out) {
    float d;
    size_t i, b;
    for (size_t k = 0; k < s->f->holds.n; k++) {
        const Hold *h = s->f->holds.p[k];
        if (!h->has_on || !h->follows || s->c->free.n || !clear_sunk(m, s->f, s->c->frames, h->hand->joint, true, s->threads, &d, &i, &b) || d < 0.035f * motion_scale(s->f, s->rest)) continue;
        gaze_say(m, out, "held", d > 0.05f * motion_scale(s->f, s->rest), rig_words(m, "the arm of %s goes %.1f cm into the body near %s at %s s, on its way to what both hands hold", AT(s->f->joints, h->hand->joint).name, (double)(d * 100.f), AT(s->f->joints, b).name, rig_num(m, seen_time(s, i))),
            "keep the thing before the middle of the body and off it at that time, or hold it in one hand: hold(.., both=False)");
        break;
    }
}
/// What a hand holds, in the body but for its hands and that arm.
void watch_through(Mem *m, const Seen *s, RigFindings *out) {
    float far = 0.f, d;
    size_t hand = NO_BONE, when = 0, into = 0, i, b;
    for (size_t k = 0; k < s->f->holds.n; k++) {
        const Hold *h = s->f->holds.p[k];
        if (!h->has_on || h->follows || !clear_sunk(m, s->f, s->c->frames, h->hand->joint, false, s->threads, &d, &i, &b)) continue;
        if (hand == NO_BONE || rank(d) >= rank(far)) { hand = h->hand->joint; far = d; when = i; into = b; }
    }
    if (hand == NO_BONE) return;
    gaze_say(m, out, "held", far > 0.03f * motion_scale(s->f, s->rest), rig_words(m, "what %s holds goes %.1f cm into the body near %s at %s s", AT(s->f->joints, hand).name, (double)(far * 100.f), AT(s->f->joints, into).name, rig_num(m, seen_time(s, when))),
        "move the hand that holds it, or turn it away from the body at that time");
}

/// How often a foot lands in it: arms that swing with steps strike no one.
static size_t steps_in(const Eye *e) { Events all = watch_events(e->m, e->f, e->c); size_t n = 0; for (size_t i = 0; i < all.n; i++) n += !strcmp(all.p[i].name, "footstep"); return n; }
/// A blow with nothing before it: no draw the other way, so no one sees it come.
static void from_nothing(const Eye *e) {
    const Clip *c = e->c;
    Poses g = e->s->frames;
    float fps = c->fps, scale = e->scale;
    size_t hits = 0;
    if (e->s->walks) return;
    for (size_t i = 0; i < c->events.n; i++) hits += !strcmp(c->events.p[i].name, "hit");
    if (!hits && (acted(c) || c->tossed.n || steps_in(e) > 1)) return;
    size_t hips = FIRST(e, "pelvis", "hips"), bone = NO_BONE, when = 0;
    float fast = 0.f, drawn = 0.f;
    // A kick is drawn up, not back.
    for (int side = 0; side < 2; side++) {
        size_t j = member_find(e->plain, side ? "hand_r" : "hand_l");
        if (j == NO_BONE) continue;
        for (size_t i = 1; i < g.n; i++) {
            float t = (float)i / fps;
            bool on = !hits;
            for (size_t k = 0; k < c->events.n && !on; k++) { const Event *h = &c->events.p[k]; on = !strcmp(h->name, "hit") && h->bone && !strcmp(h->bone, AT(e->f->joints, j).name) && fabsf(h->t - t) < 0.1f; }
            if (!on) continue;
            V3 d = sub(AT(g.p[i], j).t, AT(g.p[i - 1], j).t), way = unit(d);
            float v = len(d) * fps;
            bool out = hips == NO_BONE || dot(d, unit(sub(AT(g.p[i], j).t, AT(g.p[i], hips).t))) > 0.6f * len(d);
            if (v < 6.f * scale || !out || (bone != NO_BONE && v <= fast)) continue;
            // How far it was drawn back along the way it goes, any time in the second before.
            size_t back = place((double)(fps * sqrtf(mostf(scale, 0.3f)))), from = i > back ? i - back : 0;
            float top = -FLT_MAX, far = 0.f;
            for (size_t k = from; k < i; k++) { float x = dot(AT(g.p[k], j).t, way); top = mostf(top, x); far = mostf(far, top - x); }
            // Stepping in, the hand is drawn back against the body and not the ground.
            if (hips != NO_BONE) { top = -FLT_MAX; for (size_t k = from; k < i; k++) { float x = dot(sub(AT(g.p[k], j).t, AT(g.p[k], hips).t), way); top = mostf(top, x); far = mostf(far, (top - x) * 0.8f); } }
            bone = j;
            when = i;
            fast = v;
            drawn = far;
        }
    }
    if (bone != NO_BONE && drawn < 0.035f * scale && (float)when / fps > 0.12f)
        tell(e, "anticipation", rig_words(e->to, "%s strikes at %.1f m/s at %s s out of nothing: it is drawn back %.1f cm before", AT(e->f->joints, bone).name, (double)fast, rig_num(e->m, seen_time(e->s, when)), (double)(drawn * 100.f)),
            "key it back the other way 0.15 to 0.35 s before, hips first, or exaggerate(1.4)");
}

/// Parts of a body with what each does: how fast it goes each frame, how far in all.
typedef struct { const char *name; Floats v; float far; bool tip; } Paced;
LIST(Paced, Paceds);
static void pace(Mem *m, Paceds *out, const char *name, V3s at, float fps, bool tip) {
    Paced o = {.name = name, .tip = tip};
    float all = -0.f;
    for (size_t i = 1; i < at.n; i++) { PUSH(m, o.v, len(sub(at.p[i], at.p[i - 1])) * fps); all += o.v.p[i - 1]; }
    o.far = all / fps;
    PUSH(m, *out, o);
}
static Paceds paced(const Eye *e, Poses frames, float fps) {
    static const char *const PARTS[7][5] = {{"hips", "pelvis", "hips"}, {"chest", "spine_05", "spine_04", "spine_03", "spine_02"}, {"head", "head"}, {"hand_l", "hand_l", "forefoot_l"}, {"hand_r", "hand_r", "forefoot_r"}, {"foot_l", "foot_l"}, {"foot_r", "foot_r"}};
    Mem *m = e->m;
    const Figure *f = e->f;
    Paceds out = {0};
    for (int k = 0; k < 7; k++) {
        size_t many = 0, bone;
        while (many < 4 && PARTS[k][many + 1]) many++;
        size_t j = first_of(e, PARTS[k] + 1, many);
        if (j == NO_BONE) continue;
        V3s at = {0};
        V3 p;
        for (size_t i = 0; i < frames.n; i++) PUSH(m, at, AT(frames.p[i], j).t);
        pace(m, &out, PARTS[k][0], at, fps, false);
        bool holds = false;
        for (size_t i = 0; i < f->holds.n; i++) holds |= f->holds.p[i]->hand->joint == j && f->holds.p[i]->has_on;
        if ((k == 3 || k == 4) && holds && watch_tip(m, f, j, &bone, &p)) {
            V3s tip = {0};
            for (size_t i = 0; i < frames.n; i++) PUSH(m, tip, trs_point(&AT(frames.p[i], bone), p));
            pace(m, &out, rig_words(m, "%s tip", PARTS[k][0]), tip, fps, true);
        }
    }
    for (size_t j = f->joints.n; j-- > 0;) {
        if (!member_has(f->joints.p[j].name, "tail")) continue;
        V3s at = {0};
        for (size_t i = 0; i < frames.n; i++) PUSH(m, at, AT(frames.p[i], j).t);
        pace(m, &out, "tail", at, fps, false);
        break;
    }
    return out;
}
static float top_of(Floats v) { float t = 0.f; for (size_t i = 0; i < v.n; i++) t = mostf(t, v.p[i]); return t; }
/// Everything that moved stops in the same frame: nothing carries on, so it reads as a switch.
static void at_once(const Eye *e) {
    const Clip *c = e->c;
    if (c->looped || e->s->walks || c->tossed.n || (!acted(c) && steps_in(e) > 1)) return;
    Paceds all = paced(e, e->s->frames, c->fps);
    Ats when = {0};
    Words which = {0};
    for (size_t i = 0; i < all.n; i++) {
        const Paced *p = &all.p[i];
        if (!(p->far > 0.10f * e->scale) || p->tip) continue;
        float top = top_of(p->v);
        size_t last = p->v.n;
        while (last > 0 && !(p->v.p[last - 1] > 0.12f * top)) last--;
        // Cut off: at a good part of its speed the frame before, still the next.
        if (last && p->v.p[last - 1] > 0.30f * top) { PUSH(e->m, when, last - 1); PUSH(e->m, which, p->name); }
    }
    for (size_t i = 0; i < when.n; i++) {
        size_t many = 0;
        const char *names = "";
        for (size_t k = 0; k < when.n; k++) if (when.p[k] == when.p[i]) names = rig_words(e->m, "%s%s%s", names, many++ ? ", " : "", which.p[k]);
        if (many < 3) continue;
        if (when.p[i] + 4 < e->s->frames.n) tell(e, "settle", rig_words(e->to, "%s all stop dead at %s s", names, rig_num(e->m, seen_time(e->s, when.p[i] + 1))), "overlap(), or end the hips' keys first, the chest's 0.05 s on, the hands' 0.1 s on");
        return;
    }
}
static float turning(V3 a, V3 b) { return to_degrees(atan2f(len(cross(a, b)), dot(a, b))); }
/// A hand's way with a corner in it, where nothing is hit.
static void corners(const Eye *e) {
    const Clip *c = e->c;
    float fps = c->fps, most_ = 0.f;
    size_t chest = FIRST(e, "spine_03", "spine_02", "spine_01"), bone = NO_BONE, when = 0;
    for (int side = 0; side < 2; side++) {
        size_t j = member_find(e->plain, side ? "hand_r" : "hand_l");
        if (j == NO_BONE) continue;
        V3s at = {0}, v = {0};
        for (size_t i = 0; i < e->s->frames.n; i++) { Pose g = e->s->frames.p[i]; PUSH(e->m, at, chest == NO_BONE ? AT(g, j).t : trs_from(&AT(g, j), &AT(g, chest)).t); }
        for (size_t i = 1; i < at.n; i++) PUSH(e->m, v, mul(sub(at.p[i], at.p[i - 1]), fps));
        for (size_t i = 2; i + 1 < v.n; i++) {
            float t = (float)i / fps;
            bool busy = clip_tossed(c, i);
            for (size_t k = 0; k < c->events.n && !busy; k++) { const Event *h = &c->events.p[k]; busy = strcmp(h->name, "footstep") && t > h->t - 0.1f && t < h->t + (h->long_ < 0.f ? 0.f : h->long_) + 0.12f; }
            V3 a = v.p[i - 1], b = v.p[i];
            if (busy || leastf(len(a), len(b)) < 1.1f * e->scale) continue;
            // A turn in one frame that the frames beside it have nothing of.
            float here = turning(a, b), beside = mostf(turning(v.p[i - 2], a), turning(b, v.p[i + 1]));
            if (here > 62.f * 30.f / mostf(fps, 30.f) + 8.f && here > 2.2f * beside && (bone == NO_BONE || here > most_)) { bone = j; most_ = here; when = i; }
        }
    }
    if (bone != NO_BONE) tell(e, "arc", rig_words(e->to, "%s turns a corner of %.0f degrees at %s s", AT(e->f->joints, bone).name, (double)most_, rig_num(e->m, seen_time(e->s, when))), "arcs(), or a key between the two that lies on the curve");
}
/// Both arms doing the same in the same frames, mirrored: nobody does, but for a swimmer or one who jumps for a ledge.
static void twins(const Eye *e) {
    const Clip *cl = e->c;
    size_t hand[2] = {member_find(e->plain, "hand_l"), member_find(e->plain, "hand_r")}, c = FIRST(e, "spine_03", "spine_02", "pelvis"), n = e->s->frames.n;
    if (e->s->walks || acted(cl) || cl->tossed.n || cl->roam.borne.n || hand[0] == NO_BONE || hand[1] == NO_BONE || c == NO_BONE) return;
    V3s at[2] = {{0}, {0}};
    float far[2] = {-0.f, -0.f}, off = -0.f;
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 2; k++) {
        Pose g = e->s->frames.p[i];
        V3 v = quat_turn(quat_inv(quat_norm(quat_mul(AT(g, c).r, quat_inv(AT(e->s->rest, c).r)))), sub(AT(g, hand[k]).t, AT(g, c).t));
        if (k) v.c[0] = -v.c[0];
        PUSH(e->m, at[k], v);
        if (i) far[k] += len(sub(v, at[k].p[i - 1]));
    }
    for (size_t i = 0; i < n; i++) { V3 d = sub(at[0].p[i], at[1].p[i]); off += dot(d, d); }
    off = sqrtf(off / (float)n);
    if (leastf(far[0], far[1]) > 0.35f * e->scale && off < 0.012f * e->scale)
        tell(e, "twins", rig_words(e->to, "both hands do the same mirrored all through, %.1f cm apart at most", (double)(off * 100.f)), "let one lead by 0.05 to 0.1 s and go a little further: other keys for each side, or overlap(1.5, bones=[\"upperarm_l\"])");
}
static float turned_most(const Eye *e, size_t j) {
    float o = 0.f;
    for (size_t i = 0; i < e->s->frames.n; i++) { Quat q = quat_mul(AT(e->s->frames.p[i], j).r, quat_inv(AT(e->s->frames.p[0], j).r)); o = mostf(o, 2.f * to_degrees(acosf(leastf(fabsf(q.c[3]), 1.f)))); }
    return o;
}
/// An arm thrown about by a body that stands like a post: no line runs through the pose.
static void post(const Eye *e) {
    size_t h = FIRST(e, "pelvis", "hips"), c = FIRST(e, "spine_05", "spine_04", "spine_03", "spine_02"), bone = NO_BONE;
    if (e->s->walks || acted(e->c) || e->c->tossed.n || e->c->looped || h == NO_BONE || c == NO_BONE) return;
    Poses g = e->s->frames;
    float gone = 0.f, fast = 0.f;
    for (size_t i = 0; i < g.n; i++) gone = mostf(gone, len(sub(AT(g.p[i], h).t, AT(g.p[0], h).t)));
    if (gone > 0.015f * e->scale) return;
    float back = turned_most(e, c), hips = turned_most(e, h);
    if (back > 2.5f || hips > 2.5f) return;
    for (int side = 0; side < 2; side++) {
        size_t j = member_find(e->plain, side ? "hand_r" : "hand_l");
        if (j == NO_BONE) continue;
        float v = 0.f;
        for (size_t i = 1; i < g.n; i++) v = mostf(v, len(sub(AT(g.p[i], j).t, AT(g.p[i - 1], j).t)) * e->c->fps);
        if (bone == NO_BONE || rank(v) >= rank(fast)) { bone = j; fast = v; }
    }
    if (bone != NO_BONE && fast > 7.f * e->scale)
        tell(e, "line", rig_words(e->to, "%s goes at %.1f m/s on a body that stands like a post: back and hips turn %.1f degrees at most", AT(e->f->joints, bone).name, (double)fast, (double)mostf(back, hips)),
            "turn the pelvis 5 to 10 and the spine 10 to 20 degrees the way it goes, 0.05 s before the hand, or c.exaggerate() what is there");
}
void watch_all(Mem *mem, const Seen *s, RigFindings *out) {
    if (s->frames.n < 6) return;
    Mem own;
    mem_open(&own);
    Eye e = {&own, s, s->f, s->c, moved_plains(&own, s->f), motion_scale(s->f, s->rest), out, mem};
    from_nothing(&e);
    at_once(&e);
    corners(&e);
    twins(&e);
    post(&e);
    mem_close(&own);
}

// ---- what the game is told
static float rounded(float x) { return roundf(x * 1000.f) / 1000.f; }
static int by_time(const Event *a, const Event *b) {
    int32_t x = rank(a->t), y = rank(b->t);
    if (x != y) return x < y ? -1 : 1;
    int c = strcmp(a->name, b->name);
    if (c) return c;
    return !a->bone || !b->bone ? (a->bone != NULL) - (b->bone != NULL) : strcmp(a->bone, b->bone);
}
/// All of note in a clip in order: what its acts say, and every foot that lands.
Events watch_events(Mem *mem, const Figure *f, const Clip *c) {
    Events out = {0};
    size_t n = c->frames.n;
    float whole_ = clip_length(c);
    for (size_t i = 0; i < c->events.n; i++) PUSH(mem, out, c->events.p[i]);
    if (n > 4 && f->joints.n) {
        Mem own, *m = &own;
        mem_open(m);
        V3 way;
        Stands all = ground_stands(m, f, c, false, &way);
        for (size_t k = 0; k < all.n; k++) {
            FromTos r = all.p[k].runs;
            const char *name = AT(f->joints, all.p[k].foot).name;
            // A stand that goes on over a loop's end landed before it.
            bool round = r.n && r.p[0].from == 0 && r.p[r.n - 1].to + 1 >= n;
            for (size_t i = 0; i < r.n; i++) {
                size_t a = r.p[i].from;
                if (a == 0 && (!c->looped || round)) continue;
                // Down in its last pictures, it lands as the loop begins.
                float t = c->looped && round && a + 3 >= n ? 0.f : (float)a / c->fps;
                bool had = clip_tossed(c, a);
                for (size_t q = 0; q < out.n && !had; q++) had = !strcmp(out.p[q].name, "footstep") && out.p[q].bone && !strcmp(out.p[q].bone, name) && fabsf(out.p[q].t - t) < 0.2f;
                if (!had) PUSH(mem, out, (Event){"footstep", t, -1.f, name});
            }
        }
        mem_close(m);
    }
    for (size_t i = 0; i < out.n; i++) {
        Event *e = &out.p[i];
        e->t = rounded(withinf(e->t, 0.f, whole_));
        if (e->long_ >= 0.f) e->long_ = rounded(mostf(leastf(e->long_, whole_ - e->t), 0.f));
    }
    for (size_t i = 1; i < out.n; i++) for (size_t k = i; k > 0 && by_time(&out.p[k - 1], &out.p[k]) > 0; k--) { Event x = out.p[k]; out.p[k] = out.p[k - 1]; out.p[k - 1] = x; }
    return out;
}
static size_t apart_of(size_t a, size_t b) { return a > b ? a - b : b - a; }
static bool clear_of(Ats out, size_t k, size_t apart) { for (size_t i = 0; i < out.n; i++) if (apart_of(out.p[i], k) < apart) return false; return true; }
static float unlike(Pose a, Pose b) { float s = -0.f; for (size_t j = 0; j < a.n && j < b.n; j++) { V3 d = sub(a.p[j].t, b.p[j].t); s += dot(d, d); } return s; }
static int by_place(const void *a, const void *b) { size_t x = *(const size_t *)a, y = *(const size_t *)b; return (x > y) - (x < y); }
/// At most `many` moments of a clip that say what happens in it: its start and end, what its acts and feet say of note, then the poses least
/// like those already there.
Floats watch_moments(Mem *mem, const Figure *f, const Clip *c, size_t many) {
    Mem own, *m = &own;
    mem_open(m);
    size_t last = c->frames.n ? c->frames.n - 1 : 0, apart = last / (many ? many * 3 : 1);
    if (!apart) apart = 1;
    Ats out = {0};
    PUSH(m, out, 0);
    // The end of one that goes round is its start.
    if (!c->looped && last > 0) PUSH(m, out, last);
    Events told = watch_events(m, f, c);
    // What an act says of itself comes before a foot that lands.
    for (int feet = 0; feet < 2; feet++) for (size_t i = 0; i < told.n; i++) {
        const Event *e = &told.p[i];
        if ((strcmp(e->name, "footstep") == 0) != (feet == 1)) continue;
        for (int k = 0; k < (e->long_ >= 0.f ? 2 : 1); k++) { size_t at = place((double)roundf((k ? e->t + e->long_ : e->t) * c->fps)); if (at > last) at = last; if (clear_of(out, at, apart)) PUSH(m, out, at); }
    }
    if (out.n > (many ? many : 1)) out.n = many ? many : 1;
    size_t step = last / 120 ? last / 120 : 1;
    Poses frames = {0};
    Floats left = {0}, at = {0};
    for (size_t k = 0; k <= last; k += step) PUSH(m, frames, rig_where(m, f, AT(c->frames, k)));
    for (size_t k = 0; k < frames.n; k++) { float l = FLT_MAX; for (size_t i = 0; i < out.n; i++) { size_t q = out.p[i] / step; l = leastf(l, unlike(frames.p[k], frames.p[q < frames.n ? q : frames.n - 1])); } PUSH(m, left, l); }
    while (out.n < many) {
        size_t k = NO_BONE;
        for (size_t i = 0; i < frames.n; i++) if (clear_of(out, i * step, apart) && (k == NO_BONE || rank(left.p[i]) > rank(left.p[k]))) k = i;
        // Nothing else is unlike what is there.
        if (k == NO_BONE || left.p[k] < 1e-3f) break;
        PUSH(m, out, k * step);
        for (size_t i = 0; i < frames.n; i++) left.p[i] = leastf(left.p[i], unlike(frames.p[i], frames.p[k]));
    }
    qsort(out.p, out.n, sizeof *out.p, by_place);
    for (size_t i = 0; i < out.n; i++) PUSH(mem, at, (float)out.p[i] / c->fps);
    mem_close(m);
    return at;
}
/// When each part starts, is fastest and stops, a line each: a chart one reads instead of watching.
Words watch_timing(Mem *mem, const Figure *f, const Clip *c) {
    enum { WIDE = 40 };
    Words out = {0};
    if (c->frames.n < 3) return out;
    Mem own, *m = &own;
    mem_open(m);
    Poses frames = {0};
    for (size_t i = 0; i < c->frames.n; i++) PUSH(m, frames, rig_where(m, f, c->frames.p[i]));
    size_t n = frames.n - 1;
    PUSH(mem, out, rig_words(mem, "%-11s|0 s%*s| start  peak  stop", "", WIDE - 3, rig_words(m, "%.2f s", (double)clip_length(c))));
    Eye e = {.m = m, .f = f, .plain = moved_plains(m, f)};
    Paceds all = paced(&e, frames, c->fps);
    for (size_t i = 0; i < all.n; i++) {
        const Paced *p = &all.p[i];
        float top = top_of(p->v), low = 0.15f * top;
        size_t k = 0;
        while (k < p->v.n && p->v.p[k] != top) k++;
        if (k == p->v.n) k = 0;
        size_t a = k, z = k;
        if (AT(p->v, k) > low) { while (a > 0 && p->v.p[a - 1] > low) a--; while (z + 1 < p->v.n && p->v.p[z + 1] > low) z++; }
        char bar[WIDE + 1] = {0};
        for (size_t b = 0; b < WIDE; b++) {
            size_t from = b * n / WIDE, to = (b + 1) * n / WIDE;
            if (to < from + 1) to = from + 1;
            if (to > n) to = n;
            float x = 0.f;
            for (size_t q = from; q < to; q++) x = mostf(x, AT(p->v, q));
            x = x / mostf(top, 1e-6f);
            bar[b] = top < 0.02f ? ' ' : x > 0.85f ? '#' : x > 0.5f ? '+' : x > 0.15f ? '-' : '.';
        }
        PUSH(mem, out, top < 0.02f ? rig_words(mem, "%-11s|%s| still", p->name, bar)
            : rig_words(mem, "%-11s|%s| %-5.2f  %-4.2f  %-4.2f  %.1f m/s, %.2f m", p->name, bar, (double)((float)a / c->fps), (double)((float)(k + 1) / c->fps), (double)((float)(z + 1) / c->fps), (double)top, (double)p->far));
    }
    Events told = watch_events(m, f, c);
    const char *line = NULL;
    for (size_t i = 0; i < told.n; i++) { const Event *t = &told.p[i]; line = rig_words(m, "%s%s%s %.2f", line ? line : "events: ", line ? ", " : "", !strcmp(t->name, "footstep") && t->bone ? t->bone : t->name, (double)t->t); }
    if (line) PUSH(mem, out, rig_words(mem, "%s", line));
    mem_close(m);
    return out;
}
