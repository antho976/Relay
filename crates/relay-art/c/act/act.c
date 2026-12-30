#include <float.h>
#include "act/act.h"
#include "keys/keys.h"

static double eased(double x) { return soft01(clamp01(x)); }
/// None before `start`, all of it `fade` later. An act that starts with the clip is whole from its first frame, and so at its end.
float act_there(double t, double start, double end, double fade, double whole_) {
    double a = start <= 1e-6 ? 1. : fade <= 0. ? (double)(t >= start - 1e-6) : eased((t - start) / fade);
    double b = end >= whole_ - 1e-6 ? 1. : fade <= 0. ? (double)(t <= end + 1e-6) : eased((end - t) / fade);
    return (float)least(a, b);
}
bool act_bone(Mem *m, const Figure *f, const char *name, NearAsk near, size_t *out, const char **why) {
    if ((*out = rig_joint(f, name)) != NO_BONE) return true;
    Words names = {0};
    for (size_t j = 0; j < f->joints.n; j++) PUSH(m, names, f->joints.p[j].name);
    const char *is = near.near ? near.near(near.of, name, names.p, names.n) : NULL;
    // Bones that were found by rig() nobody has seen before this fails.
    const char *has = "";
    for (size_t j = 0, n = 0; !is && j < names.n && n < 25; j++) if (!strstr(names.p[j], "_tip") && !strstr(names.p[j], "_half")) { has = n++ < 24 ? rig_words(m, "%s%s%s", has, *has ? ", " : "", names.p[j]) : rig_words(m, "%s ..", has); }
    *why = is ? rig_words(m, "no bone named %s; did you mean %s?", name, is) : rig_words(m, "no bone named %s; there are %s", name, has);
    return false;
}
bool act_earlier(Mem *m, const Figure *f, Clips done, const char *name, NearAsk near, const Clip **out, const char **why) {
    Words names = {0};
    for (size_t i = 0; i < done.n + f->clips.n; i++) {
        const Clip *c = i < done.n ? &done.p[i] : &f->clips.p[i - done.n];
        if (!strcmp(c->name, name)) { *out = c; return true; }
        PUSH(m, names, c->name);
    }
    const char *is = near.near ? near.near(near.of, name, names.p, names.n) : NULL;
    *why = rig_words(m, "no clip named %s before this one%s%s%s", name, is ? "; did you mean " : "", is ? is : "", is ? "?" : "");
    return false;
}
/// A foot turns at most a quarter and a little at a time.
RWalk act_on_the_spot(double by) {
    double n = most(ceil(fabs(by) / 100.), 1.);
    return (RWalk){.cycles = n >= 4294967295. ? UINT32_MAX : (uint32_t)n, .narrow = 1., .crouch = 0.015, .travel = true, .turn = by, .start = {.is = true}, .stop = {.is = true}};
}
/// In as many cycles as suit its length and the body, and how long it takes.
bool act_path(Mem *m, const Figure *f, const RWalk *w, NearAsk near, RWalk *out, double *seconds, const char **why) {
    double long_, far;
    if (!turning_length(w->path, &long_, why)) return false;
    double slow = (double)(w->start.is + w->stop.is), lost = 0.45 * slow;   // half of each start and stop is lost: it goes as far in half as many cycles more
    if (!tread_stride(m, f, w, near, &far, why)) return false;
    double cycles = most(round(long_ / far + lost), 1. + slow), cycle = long_ / w->speed / (cycles - lost);
    // As many as `cycles` may be told to be: steps of next to nothing are without number.
    if (!(cycles <= 4096.)) { *why = "walk() `path` takes over 4096 cycles at that speed: walk faster, or less far"; return false; }
    *out = *w;
    out->cycles = (uint32_t)cycles;
    *seconds = turning_beats(out) * cycle;
    return true;
}
/// The pose a walk starts from, or none in particular.
bool act_stood(Mem *m, const Figure *f, const RWalk *w, const char *name, Clips done, const ActHelp *help, Pose *out, const char **why) {
    if (!*name) { WalkHelp h = {help->near, help->stand, help->threads}; return turning_standing(m, f, w, &h, out, why); }
    const Clip *c;
    if (!act_earlier(m, f, done, name, help->near, &c, why)) return false;
    if (!c->frames.n) { *why = rig_words(m, "%s is empty", name); return false; }
    *out = member_copy(m, c->frames.p[0]);
    return true;
}

// ---- keys
static bool keyed(Mem *m, const Figure *f, Clip *c, const RActKey *a, NearAsk near, const char **why) {
    size_t j;
    const char *name = member_text(m, a->bone);
    if (!act_bone(m, f, name, near, &j, why)) return false;
    Pose rest = rig_stands(m, f);
    Trs own = f->joints.p[j].rest;
    Quat g = rest.p[j].r, up = f->joints.p[j].parent == NO_BONE ? STILL : AT(rest, f->joints.p[j].parent).r;
    double whole_ = (double)clip_length(c), fps = (double)c->fps, round = c->looped ? whole_ : -1.;
    RKeyAts k = {0};
    bool out = false;
    for (size_t i = 0; i < a->keys.n; i++) {
        double t = a->keys.p[i].t;
        if (!(t < whole_ - 1e-6)) round = -1.;
        out |= t < -1e-6 || t > whole_ + 1e-3;
        PUSH(m, k, a->keys.p[i]);
        for (size_t q = i; q && rank64(k.p[q - 1].t) > rank64(k.p[q].t); q--) { RKeyAt x = k.p[q]; k.p[q] = k.p[q - 1]; k.p[q - 1] = x; }
    }
    if (out) { *why = rig_words(m, "a key of %s is outside the clip's %.2f seconds", name, whole_); return false; }
    Keys turns = {0}, places = {0};
    for (size_t i = 0; i < k.n; i++) {
        const RKeyAt *x = &k.p[i];
        if (x->rot.is) {
            Quat q = quat_euler(x->rot.v);
            if (turns.n) { const float *was = turns.p[turns.n - 1].c; if (quat_dot((Quat){{was[0], was[1], was[2], was[3]}}, q) < 0.f) q = (Quat){{-q.c[0], -q.c[1], -q.c[2], -q.c[3]}}; }
            PUSH(m, turns, (Key){x->t, x->ease, {q.c[0], q.c[1], q.c[2], q.c[3]}});
        }
        if (x->at.is) PUSH(m, places, (Key){x->t, x->ease, {(float)x->at.v.c[0], (float)x->at.v.c[1], (float)x->at.v.c[2]}});
    }
    for (size_t i = 0; i < c->frames.n; i++) {
        double t = (double)i / fps;
        Trs *p = &AT(c->frames.p[i], j);
        if (turns.n) {
            // About the model's axes, as it stands at rest.
            Quat q;
            member_along(turns, 4, t, round, q.c);
            p->r = quat_norm(quat_mul(a->add ? p->r : own.r, quat_mul(quat_inv(g), quat_mul(quat_norm(q), g))));
        }
        if (places.n) p->t = add(a->add ? p->t : own.t, quat_turn(quat_inv(up), limb_along3(places, t, round)));
    }
    return true;
}
static RRealSpots spots_sorted(Mem *m, RRealSpots a) {
    RRealSpots o = {0};
    for (size_t i = 0; i < a.n; i++) {
        PUSH(m, o, a.p[i]);
        for (size_t k = i; k && rank64(o.p[k - 1].a) > rank64(o.p[k].a); k--) { RRealSpot x = o.p[k]; o.p[k] = o.p[k - 1]; o.p[k - 1] = x; }
    }
    return o;
}

// ---- reaching
/// A limb that reaches goes over what stands in the clip and not through it: raised by as much as its hand must be, early enough and for long
/// enough that it does not leap.
typedef struct { const Stage *stage; V3s at; } Into;
static bool into(const Into *q, float z) {
    for (size_t i = 0; i < q->at.n; i++) for (size_t k = 1; k <= q->stage->things.n; k++) { Off o; if (stage_from(q->stage, k, add(q->at.p[i], v3(0.f, 0.f, z)), 0.f, &o) && o.far < -5e-4f) return true; }
    return false;
}
static void over(Mem *m, const Figure *f, Clip *c, const size_t limb[3], Floats by) {
    RestParts parts = rest_parts(m, f);
    const RestPart *part = NULL;
    for (size_t i = 0; i < parts.n && !part; i++) if (parts.p[i].bone == limb[2]) part = &parts.p[i];
    if (!part) return;
    float size = motion_scale(f, rig_stands(m, f)), step = 0.02f * size;
    size_t n = c->frames.n;
    Floats need = {0}, high = {0};
    Into q = {.stage = stage_of(c)};
    Xfs moves = {0};
    bool any = false;
    for (size_t i = 0; i < n; i++) {
        float o = 0.f;
        if (AT(by, i) > 0.f) {
            rig_moves(m, f, c->frames.p[i], &moves);
            q.at = rest_at(m, part->skin, moves);
            int k = 0;
            if (into(&q, 0.f)) { for (k = 1; k < 60 && into(&q, (float)k * step);) k++; }
            if (k && k < 60) {
                float lo = (float)(k - 1) * step, hi = (float)k * step;
                for (int z = 0; z < 6; z++) { float mid = (lo + hi) / 2.f; if (into(&q, mid)) lo = mid; else hi = mid; }
                o = hi;
            }
        }
        any |= o > 0.f;
        PUSH(m, need, o);
    }
    if (!any) return;
    size_t w = place((double)roundf(c->fps * 0.13f * sqrtf(size)));
    if (w < 1) w = 1;
    for (size_t i = 0; i < n; i++) { float o = 0.f; for (size_t k = i > w ? i - w : 0; k < n && k < i + w + 1; k++) o = mostf(o, need.p[k]); PUSH(m, high, o); }
    for (size_t i = 0; i < n; i++) {
        float up = -0.f;
        size_t from = i > w ? i - w : 0, to = i + w + 1 < n ? i + w + 1 : n;
        for (size_t k = from; k < to; k++) up += high.p[k];
        up /= (float)(to - from);
        if (up <= 0.f) continue;
        Trs g = member_at(f, c->frames.p[i], limb[2]);
        member_bend(f, c->frames.p[i], limb, add(g.t, v3(0.f, 0.f, up)), NULL, 1.f, 0.f);
        member_turned(f, c->frames.p[i], limb[2], g.r, 1.f);
    }
}
/// A bone and the `chain` above it.
static bool above(Mem *m, const Figure *f, size_t j, uint32_t chain, Ats *out, const char **why) {
    Ats line = {0};
    PUSH(m, line, j);
    while (line.n <= chain) {
        size_t up = f->joints.p[line.p[line.n - 1]].parent;
        if (up == NO_BONE) { *why = rig_words(m, "%s has fewer than %u bones above it", f->joints.p[j].name, chain); return false; }
        PUSH(m, line, up);
    }
    *out = line;
    return true;
}
/// Whether a limb is somewhere asked past its length while it should be all there.
static bool reaches_past(Mem *m, const Figure *f, const Clip *c, const Want *w) {
    Pose g = {0};
    for (size_t i = 0; i < c->frames.n && i < w->to.n; i++) {
        if (!(w->to.p[i].by > 0.999f)) continue;
        rig_globals(m, &f->joints, c->frames.p[i], &g);
        float long_ = -0.f;
        for (size_t k = 0; k + 1 < w->line.n; k++) long_ += len(sub(AT(g, w->line.p[k]).t, AT(g, w->line.p[k + 1]).t));
        if (len(sub(w->to.p[i].at, AT(g, w->line.p[w->line.n - 1]).t)) > long_ * 0.999f) return true;
    }
    return false;
}
static const RActReach *with_body(RActNoSpans acts, size_t i) { const RAct *a = &acts.p[i].a; return a->is == ACT_REACH && a->reach.body ? &a->reach : NULL; }
/// Whether a reach of the whole body goes with the one just before it: two hands that take one thing are one move of the body.
static bool paired(RActNoSpans acts, size_t nth) {
    // Every second one of a run of them, each of another bone than the one before.
    bool is = false;
    for (size_t i = 1; i <= nth; i++) {
        const RActReach *a = with_body(acts, i - 1), *b = with_body(acts, i);
        is = a && b && !(a->bone.n == b->bone.n && !memcmp(a->bone.p, b->bone.p, a->bone.n)) && !is;
    }
    return is;
}
/// The hands and other ends that steps before this one put somewhere, but for those that now reach: a body that moves for one more must leave
/// them there.
static KeptOnes held_by(Mem *m, const Figure *f, const Clip *c, RActNoSpans acts, size_t before, Wants wants) {
    double fps = (double)c->fps, whole_ = (double)clip_length(c);
    Ats feet = motion_feet(m, f);
    KeptOnes out = {0};
    for (size_t k = 0; k < before; k++) {
        const RAct *a = &acts.p[k].a;
        RTexts names = {0};
        size_t chain = 2;
        double start, end, fade;
        if (a->is == ACT_REACH) { PUSH(m, names, a->reach.bone); chain = a->reach.chain; start = a->reach.start; end = a->reach.end.is ? a->reach.end.v : whole_; fade = a->reach.fade; }
        else if (a->is == ACT_PLANT) { names = a->plant.bones; start = a->plant.start; end = a->plant.end.is ? a->plant.end.v : whole_; fade = a->plant.fade; }
        else continue;
        for (size_t q = 0; q < names.n; q++) {
            size_t j = rig_joint(f, member_text(m, names.p[q]));
            bool other = j != NO_BONE;
            for (size_t i = 0; i < feet.n; i++) other &= feet.p[i] != j;
            for (size_t i = 0; i < wants.n; i++) for (size_t z = 0; z < wants.p[i].line.n; z++) other &= wants.p[i].line.p[z] != j;
            if (!other) continue;
            size_t at = 0;
            while (at < out.n && out.p[at].line.p[0] != j) at++;
            if (at == out.n) {
                KeptOne h = {0};
                PUSH(m, h.line, j);
                while (h.line.n <= chain && f->joints.p[h.line.p[h.line.n - 1]].parent != NO_BONE) PUSH(m, h.line, f->joints.p[h.line.p[h.line.n - 1]].parent);
                for (size_t i = 0; i < c->frames.n; i++) PUSH(m, h.by, act_there((double)i / fps, start, end, fade, whole_));
                PUSH(m, out, h);
            } else for (size_t i = 0; i < c->frames.n; i++) out.p[at].by.p[i] = mostf(out.p[at].by.p[i], act_there((double)i / fps, start, end, fade, whole_));
        }
    }
    return out;
}
static bool wanted(Mem *m, const Figure *f, Pose rest, const Clip *c, const RActReach *a, NearAsk near, bool all, Wanteds *out, const char **why) {
    double fps = (double)c->fps, whole_ = (double)clip_length(c), end = a->end.is ? a->end.v : whole_;
    RRealSpots to = spots_sorted(m, a->to);
    for (size_t i = 0; i < c->frames.n; i++) {
        double t = (double)i / fps;
        V3 at;
        if (!member_target(m, f, rest, c->frames.p[i], to, t, near, &at, why)) return false;
        float by = act_there(t, a->start, end, a->fade, whole_);
        PUSH(m, *out, (Wanted){at, all ? by > 0.f ? 1.f : 0.f : by});
    }
    return true;
}
/// The place an elbow points at, when one is told: `has` says so.
static bool poled(Mem *m, const Figure *f, Pose rest, Pose p, const RActReach *a, NearAsk near, bool *has, V3 *out, const char **why) {
    *has = a->pole != NULL;
    if (!a->pole) return true;
    RRealSpots one = {0};
    PUSH(m, one, (RRealSpot){0., *a->pole});
    return member_target(m, f, rest, p, one, 0., near, out, why);
}
static bool reached_with_body(Mem *mem, Mem *m, const Figure *f, Clip *c, size_t nth, RActNoSpans acts, Pose rest, const ActHelp *help, const char **why) {
    double fps = (double)c->fps;
    size_t of[2] = {nth, nth + 1}, many = nth + 1 < acts.n && paired(acts, nth + 1) ? 2 : 1;
    Wants wants = {0};
    for (size_t k = 0; k < many; k++) {
        const RActReach *a = &acts.p[of[k]].a.reach;
        Want w = {0};
        size_t j;
        if (!wanted(m, f, rest, c, a, help->near, false, &w.to, why) || !act_bone(m, f, member_text(m, a->bone), help->near, &j, why) || !above(m, f, j, a->chain, &w.line, why)) return false;
        PUSH(m, wants, w);
    }
    KeptOnes held = held_by(m, f, c, acts, nth, wants);
    HelpedBy did;
    if (!entire_help(mem, f, c, wants, held, &did, why)) return false;
    for (size_t k = 0; k < many; k++) {
        const RActReach *a = &acts.p[of[k]].a.reach;
        const Want *w = &wants.p[k];
        RRealSpots to = spots_sorted(m, a->to);
        bool past = reaches_past(m, f, c, w), has;
        for (size_t i = 0; i < c->frames.n; i++) {
            if (!(w->to.p[i].by > 0.f)) continue;
            V3 at, pole;
            if (!member_target(m, f, rest, c->frames.p[i], to, (double)i / fps, help->near, &at, why) || !poled(m, f, rest, c->frames.p[i], a, help->near, &has, &pole, why)) return false;
            entire_lead(f, rest, c->frames.p[i], w->line, at, has ? &pole : NULL, w->to.p[i].by, past ? 0.03f : 0.f, did.far.p[k].p[i]);
        }
    }
    float cm, t;
    if (entire_balance(m, f, c, did.stood, &cm, &t) && c->did.n && c->did.p[c->did.n - 1].kind == JSON_OBJECT) {
        Json *last = &c->did.p[c->did.n - 1];
        JsonPairs o = {0};
        for (size_t i = 0; i < last->n; i++) PUSH(mem, o, last->pairs[i]);
        member_tell(mem, &o, "balance_cm", member_real32(mem, roundf(cm * 10.f) / 10.f));
        member_tell(mem, &o, "balance_at", member_real32(mem, roundf(t * 100.f) / 100.f));
        *last = limb_object(o);
    }
    return true;
}
static bool reached(Mem *mem, Mem *m, const Figure *f, Clip *c, size_t nth, RActNoSpans acts, Pose rest, const ActHelp *help, const char **why) {
    const RActReach *a = &acts.p[nth].a.reach;
    double fps = (double)c->fps, whole_ = (double)clip_length(c), end = a->end.is ? a->end.v : whole_;
    const char *name = member_text(m, a->bone);
    size_t j;
    Want past_ = {0};
    if (!act_bone(m, f, name, help->near, &j, why) || !above(m, f, j, a->chain, &past_.line, why)) return false;
    Ats line = past_.line;
    RRealSpots to = spots_sorted(m, a->to);
    if (a->body && !paired(acts, nth) && !reached_with_body(mem, m, f, c, nth, acts, rest, help, why)) return false;
    // A limb is led to its full length only where its place is past it: one that can be reached is reached, however near full stretch.
    bool past = false, has;
    if (a->chain == 2 && !a->body) { if (!wanted(m, f, rest, c, a, help->near, true, &past_.to, why)) return false; past = reaches_past(m, f, c, &past_); }
    size_t limb[3] = {0, 0, j};
    if (a->chain == 2) { limb[0] = line.p[2]; limb[1] = line.p[1]; }
    float short_ = 0.f;
    double short_at = 0.;
    Floats there = {0};
    for (size_t i = 0; i < c->frames.n; i++) {
        double t = (double)i / fps;
        float by = act_there(t, a->start, end, a->fade, whole_);
        PUSH(m, there, by);
        if (by <= 0.f) continue;
        Pose p = c->frames.p[i];
        V3 at, pole;
        if (!member_target(m, f, rest, p, to, t, help->near, &at, why)) return false;
        if (a->body) {}                                                     // done already, with the body
        else if (a->chain == 2) {
            if (!poled(m, f, rest, p, a, help->near, &has, &pole, why)) return false;
            member_bend(f, p, limb, at, has ? &pole : NULL, by, past ? 0.03f * by : 0.f);
        } else member_curl(f, p, line, at, by);
        if (a->rot.is) member_turned(f, p, j, quat_mul(quat_euler(a->rot.v), AT(rest, j).r), by);
        if (a->held) {
            Trs g = member_at(f, p, j);
            RHeld h = palm_eased(a->held, sub(g.t, member_at(f, p, AT(line, 1)).t));
            Quat q;
            if (!palm_held(m, f, rest, &g, j, &h, &q, why)) return false;
            member_turned(f, p, j, q, by);
        }
        float off = len(sub(member_at(f, p, j).t, at));
        if (by > 0.999f && off > short_) { short_ = off; short_at = t; }
    }
    if (a->chain == 2 && stage_of(c)->things.n) over(m, f, c, limb, there);
    float small = 0.015f * (float)most((double)len(AT(rest, j).t), 0.3);
    if (short_ > mostf(small, 0.01f)) ADDED(mem, c->notes, rig_words(mem, "%s stops %.1f cm short of its place at %.2f s", name, (double)(short_ * 100.f), short_at));
    return true;
}
static bool aimed(Mem *m, const Figure *f, Clip *c, const RActAim *a, Pose rest, NearAsk near, const char **why) {
    double fps = (double)c->fps, whole_ = (double)clip_length(c);
    size_t j;
    if (!act_bone(m, f, member_text(m, a->bone), near, &j, why)) return false;
    RRealSpots to = spots_sorted(m, a->to);
    for (size_t i = 0; i < c->frames.n; i++) {
        double t = (double)i / fps;
        float by = act_there(t, a->start, a->end.is ? a->end.v : whole_, a->fade, whole_);
        if (by <= 0.f) continue;
        Pose p = c->frames.p[i];
        V3 at;
        if (!member_target(m, f, rest, p, to, t, near, &at, why)) return false;
        Trs g = member_at(f, p, j);
        V3 ahead = quat_turn(quat_mul(g.r, quat_inv(AT(rest, j).r)), v3(0.f, -1.f, 0.f));
        Quat q = quat_between(ahead, sub(at, g.t));
        q = quat_slerp(STILL, q, leastf((float)a->most / mostf(quat_degrees(q), 1e-3f), 1.f) * by);
        member_turned(f, p, j, quat_mul(q, g.r), 1.f);
    }
    return true;
}
static bool planted(Mem *mem, Mem *m, const Figure *f, Clip *c, const RActPlant *a, NearAsk near, const char **why) {
    double fps = (double)c->fps, whole_ = (double)clip_length(c), from = a->start, to = a->end.is ? a->end.v : whole_;
    // Feet without a name are found by their skin.
    if (!a->bones.n && !motion_feet(m, f).n) return keys_plant(mem, f, c, a, why);
    if (!a->bones.n) {
        V3 way;
        Stands stands = ground_stands(m, f, c, false, &way);
        bool any = false;
        for (size_t i = 0; i < stands.n; i++) any |= stands.p[i].runs.n > 0;
        if (!any) { *why = "plant() found no foot that stands on the floor; name the bones to hold"; return false; }
        sole_hold(m, f, c, stands, way);
    }
    for (size_t k = 0; k < a->bones.n; k++) {
        const char *name = member_text(m, a->bones.p[k]);
        size_t j, limb[3], at = place(round(from * fps));
        if (!act_bone(m, f, name, near, &j, why)) return false;
        if (!member_of(f, j, limb)) { *why = rig_words(m, "%s needs two bones above it to be planted", name); return false; }
        Trs there = member_at(f, AT(c->frames, at < c->frames.n - 1 ? at : c->frames.n - 1), j);
        for (size_t i = 0; i < c->frames.n; i++) {
            // Whole while it stands, the fade outside.
            float by = act_there((double)i / fps, most(from - a->fade, 0.), least(to + a->fade, whole_), a->fade, whole_);
            if (!(by > 0.f)) continue;
            member_bend(f, c->frames.p[i], limb, there.t, NULL, by, 0.f);
            member_turned(f, c->frames.p[i], j, there.r, by);
        }
    }
    return !(a->weight > 0.) || keys_plant(mem, f, c, a, why);
}

// ---- the rest of the steps
static bool faced(Mem *m, const Figure *f, Clip *c, const RActFace *a, const char **why) {
    const char *name = member_text(m, a->name), *all = "";
    size_t i = 0;
    while (i < f->morphs.n && strcmp(f->morphs.p[i].name, name)) i++;
    if (i == f->morphs.n) {
        for (size_t k = 0; k < f->morphs.n; k++) all = rig_words(m, "%s%s%s", all, k ? ", " : "", f->morphs.p[k].name);
        *why = rig_words(m, "no face shape named %s; it has %s", name, all);
        return false;
    }
    double whole_ = (double)clip_length(c), round = c->looped ? whole_ : -1.;
    Keys keys = {0};
    for (size_t k = 0; k < a->keys.n; k++) {
        PUSH(m, keys, (Key){a->keys.p[k].a, EASE_SMOOTH, {(float)a->keys.p[k].b}});
        if (!(a->keys.p[k].a < whole_ - 1e-6)) round = -1.;
        for (size_t q = k; q && rank64(keys.p[q - 1].t) > rank64(keys.p[q].t); q--) { Key x = keys.p[q]; keys.p[q] = keys.p[q - 1]; keys.p[q - 1] = x; }
    }
    for (size_t k = 0; k < c->morphs.n; k++) AT(c->morphs.p[k], i) = limb_along1(keys, (double)k / (double)c->fps, round);
    return true;
}
static bool turned_about(Mem *m, const Figure *f, Clip *c, const TurnPlan *plan, const ActHelp *help, const char **why) {
    WalkHelp h = {help->near, help->stand, help->threads};
    return turning_go(m, f, c, plan, &h, why);
}
static bool walked(Mem *mem, Mem *m, const Figure *f, Clip *c, const RWalk *a, Clips done, const ActHelp *help, const char **why) {
    if (!keys_known(m, f, a)) return keys_walk(mem, f, c, a, help->near, why);
    if (!turning_needed(a)) { WalkHelp h = {help->near, help->stand, help->threads}; return tread_lay(mem, f, c, a, &h, why); }
    RWalk w = *a;
    double seconds;
    if (a->path.n && !act_path(m, f, a, help->near, &w, &seconds, why)) return false;
    if (w.over.is && c->looped) { *why = "walk(over=…) goes over what stands there once: clip(…) without loop=True, and `cycles` as far as it goes"; return false; }
    if (c->looped && (w.slope.c[0] != 0. || w.slope.c[1] != 0.) && (w.turn != 0. || w.path.n)) { *why = "walk(slope=…) in a loop goes straight on: the ground does not turn with the body, so each round would begin on another slope. clip(…) without loop=True, or leave out `turn` and `path`; slope=(0, 15) goes along it"; return false; }
    Land land = ground_slope(w.slope);
    if (w.over.is && !ground_scene(m, stage_of(c), w.over.v, help->near, &land, why)) return false;
    TurnPlan plan = {.walk = &w, .turn = w.turn, .ground = &land};
    if (w.start.is && !act_stood(m, f, &w, member_text(m, w.start.v), done, help, &plan.start, why)) return false;
    if (w.stop.is && !act_stood(m, f, &w, member_text(m, w.stop.v), done, help, &plan.stop, why)) return false;
    return turned_about(mem, f, c, &plan, help, why);
}
/// The bone a word names, or the first ones of the parts it means: "tail", "legs_l".
static bool tops_of(Mem *m, const Figure *f, const char *word, NearAsk near, Ats *tops, const char **why) {
    size_t j;
    if (act_bone(m, f, word, near, &j, why)) { PUSH(m, *tops, j); return true; }
    const KeysBody b = keys_body(m, f);
    KeysRows rows;
    const char *none;
    if (!keys_find(m, &b, word, &rows, &none)) return false;
    for (size_t i = 0; i < rows.n; i++) PUSH(m, *tops, rows.p[i].bones.p[0]);
    return true;
}
static bool layered(Mem *m, const Figure *f, Clip *c, const RActLayer *a, Clips done, NearAsk near, const char **why) {
    const Clip *l;
    if (!act_earlier(m, f, done, member_text(m, a->clip), near, &l, why)) return false;
    Ats tops = {0};
    for (size_t i = 0; i < a->bones.n; i++) if (!tops_of(m, f, member_text(m, a->bones.p[i]), near, &tops, why)) return false;
    Flags on = {0};
    for (size_t j = 0; j < f->joints.n; j++) { bool is = !tops.n; for (size_t i = 0; i < tops.n; i++) is |= rig_under(f, j, tops.p[i]); PUSH(m, on, is); }
    double whole_ = (double)clip_length(c), fps = (double)c->fps, end = c->looped && l->looped ? whole_ : a->start + (double)clip_length(l);
    Pose first = {0}, q = {0};
    clip_at(m, l, 0.f, &first);
    // As many whole rounds of a loop as come nearest, a little faster or slower, so that both end as they began.
    double rate = 1.;
    if (a->fit) {
        const double once = (double)clip_length(l);
        if (!c->looped || !l->looped || a->start != 0. || !(once > 1e-6)) { *why = "layer(fit=True) fits the rounds of a loop into a loop: both with loop=True, and no start="; return false; }
        rate = once * most(round(whole_ / once), 1.) / whole_;
    }
    for (size_t i = 0; i < c->frames.n; i++) {
        double t = (double)i / fps;
        float by = act_there(t, a->start, end, a->fade, whole_) * (float)a->weight;
        if (by <= 0.f || t < a->start - 1e-6) continue;
        float at = (float)((t - a->start) * rate), long_ = clip_length(l);
        clip_at(m, l, l->looped && long_ > 0.f ? fmodf(at, long_) : at, &q);
        Pose p = c->frames.p[i];
        for (size_t j = 0; j < p.n; j++) if (AT(on, j)) {
            Trs *x = &p.p[j];
            const Trs *y = &AT(q, j), *z = &AT(first, j);
            if (a->add) { x->t = add(x->t, mul(sub(y->t, z->t), by)); x->r = quat_norm(quat_mul(x->r, quat_slerp(STILL, quat_mul(quat_inv(z->r), y->r), by))); }
            else *x = trs_mix(x, y, by);
        }
    }
    return true;
}
/// Bones that follow late and swing past: a tail, an ear, a strap. Each tip is a weight on a spring to where the clip has it.
static void sprung(Mem *m, const Figure *f, Clip *c, size_t top, float stiff, float damp, float heavy) {
    Ats line = {0};
    V3s tips = {0}, at = {0}, speed = {0};
    size_t n = c->frames.n;
    enum { STEPS = 4 };
    float dt = 1.f / c->fps / (float)STEPS;
    Pose start = rig_where(m, f, c->frames.p[0]);
    for (size_t j = 0; j < f->joints.n; j++) {
        if (!rig_under(f, j, top)) continue;
        // Where the bone ends, from itself, at rest.
        V3 tip = v3(0.f, 0.f, 0.05f), own = quat_turn(quat_inv(f->joints.p[j].rest.r), f->joints.p[j].rest.t);
        size_t kid = 0;
        while (kid < f->joints.n && f->joints.p[kid].parent != j) kid++;
        if (kid < f->joints.n && len(f->joints.p[kid].rest.t) > 1e-4f) tip = f->joints.p[kid].rest.t;
        else if (len(own) > 1e-4f) tip = own;
        PUSH(m, line, j);
        PUSH(m, tips, tip);
        PUSH(m, at, trs_point(&AT(start, j), tip));
        PUSH(m, speed, v3(0.f, 0.f, 0.f));
    }
    Poses given = member_copies(m, c->frames);
    // A loop runs twice: the second time it has settled into itself.
    for (int turn = 0; turn < (c->looped ? 3 : 1); turn++) {
        for (size_t i = turn > 0; i < n; i++) {
            Pose pose = c->frames.p[i];
            copy(pose.p, given.p[i].p, pose.n * sizeof(Trs));
            for (size_t k = 0; k < line.n; k++) {
                size_t j = line.p[k];
                Trs g = member_at(f, pose, j);
                V3 want = trs_point(&g, tips.p[k]);
                float l = mostf(len(sub(want, g.t)), 1e-5f);
                for (int s = 0; s < STEPS; s++) {
                    V3 pull = add(mul(sub(want, at.p[k]), stiff), v3(0.f, 0.f, -9.81f * heavy));
                    speed.p[k] = mul(add(speed.p[k], mul(pull, dt)), mostf(1.f - damp * dt, 0.f));
                    at.p[k] = add(at.p[k], mul(speed.p[k], dt));
                    V3 kept = add(g.t, mul(unit(sub(at.p[k], g.t)), l));
                    speed.p[k] = add(speed.p[k], mul(sub(kept, at.p[k]), 1.f / dt * 0.5f));
                    at.p[k] = kept;
                }
                // Never folded over: less and less further the more it is bent.
                Quat q = quat_between(sub(want, g.t), sub(at.p[k], g.t));
                float far = quat_degrees(q);
                q = quat_slerp(STILL, q, far > 1e-3f ? 40.f * tanhf(far / 40.f) / far : 1.f);
                pose.p[j].r = quat_norm(quat_mul(quat_inv(member_above(f, pose, j)), quat_mul(q, g.r)));
            }
        }
        if (turn > 0) copy(c->frames.p[0].p, c->frames.p[n - 1].p, c->frames.p[0].n * sizeof(Trs));
    }
}
static double faster(const void *of, double t) { return t * *(const double *)of; }
static double later(const void *of, double t) { return t + *(const double *)of; }
/// A stretch of a clip played slower or faster than the rest, led into and out of so that nothing jerks.
typedef struct { double by, from, to, lead; } Stretch;
/// When of the new an old time is: each moment of the stretch takes 1 / by of its time, less at its two ends.
static double stretched(const Stretch *s, double t) {
    const double more = 1. / s->by - 1., l = s->lead, all = s->to - s->from, x = within(t - s->from, 0., all);
    // The moments counted, each by how much it is in the stretch.
    double much = x;
    if (l > 0.) {
        const double a = least(x / l, 1.), b = least((all - x) / l, 1.);
        much = l * (a * a * a - 0.5 * a * a * a * a) + within(x - l, 0., all - 2. * l) + l * (0.5 - (b * b * b - 0.5 * b * b * b * b));
    }
    return t + more * much;
}
static double unstretched(const void *of, double t) {
    const Stretch *s = of;
    double a = 0., b = t * most(s->by, 1.) + s->to;
    for (int i = 0; i < 50; i++) { const double mid = (a + b) / 2.; if (stretched(s, mid) < t) a = mid; else b = mid; }
    return (a + b) / 2.;
}
static V3 back_by(const void *of, V3 p) { return sub(p, *(const V3 *)of); }
static V3 over_x(const void *of, V3 p) { (void)of; return v3(-p.c[0], p.c[1], p.c[2]); }
static void reversed(Mem *m, Clip *c) {
    size_t n = c->frames.n;
    float long_ = clip_length(c);
    Poses frames = {0};
    for (size_t i = n; i-- > 0;) PUSH(m, frames, c->frames.p[i]);
    c->frames = frames;
    FloatsList morphs = {0};
    for (size_t i = c->morphs.n; i-- > 0;) PUSH(m, morphs, c->morphs.p[i]);
    c->morphs = morphs;
    Frees free = {0};
    for (size_t k = 0; k < c->free.n; k++) { Floats by = {0}; for (size_t i = c->free.p[k].by.n; i-- > 0;) PUSH(m, by, c->free.p[k].by.p[i]); PUSH(m, free, (Free){c->free.p[k].side, by}); }
    c->free = free;
    Props props = {0};
    for (size_t k = 0; k < c->props.n; k++) { Prop p = c->props.p[k]; Pose at = {0}; for (size_t i = p.at.n; i-- > 0;) PUSH(m, at, p.at.p[i]); p.at = at; PUSH(m, props, p); }
    c->props = props;
    V3 goes = c->roam.goes;
    c->roam = roamed_back(m, &c->roam, long_);
    // It comes back to where it was, which now is where it begins.
    if (goes.c[0] != 0.f || goes.c[1] != 0.f || goes.c[2] != 0.f) {
        Stage s = stage_copy(m, stage_of(c));
        stage_moved(m, &s, (Elsewhere){&goes, back_by}, false);
        s.floor -= goes.c[2];
        stage_give(m, c, &s);
    }
    // A foot that lands leaves, backwards; what else happens does so from its end.
    Events events = {0};
    for (size_t i = 0; i < c->events.n; i++) { Event e = c->events.p[i]; if (!strcmp(e.name, "footstep")) continue; e.t = mostf(long_ - e.t - (e.long_ < 0.f ? 0.f : e.long_), 0.f); PUSH(m, events, e); }
    c->events = events;
    V2s tossed = {0};
    for (size_t i = 0; i < c->tossed.n; i++) { V2 w = c->tossed.p[i]; PUSH(m, tossed, (V2){{mostf(long_ - w.c[1], 0.f), long_ - w.c[0]}}); }
    c->tossed = tossed;
}
static bool mirrored(Mem *mem, Mem *m, const Figure *f, Clip *c, Pose rest, const char **why) {
    if (c->props.n) { *why = "mirror() comes before grip(): what stands in the scene is not mirrored"; return false; }
    Ats twin = {0};
    for (size_t j = 0; j < f->joints.n; j++) { const char *t = rig_twin(m, f->joints.p[j].name); size_t k = t ? rig_joint(f, t) : NO_BONE; PUSH(m, twin, k == NO_BONE ? j : k); }
    // Where no bone says its side they are told by where they stand.
    bool any = false;
    for (size_t j = 0; j < twin.n; j++) any |= twin.p[j] != j;
    if (!any) twin = keys_twins(m, f);
    Pose g = {0}, to = {0};
    SIZED(m, to, f->joints.n);
    for (size_t i = 0; i < c->frames.n; i++) {
        rig_globals(m, &f->joints, c->frames.p[i], &g);
        for (size_t j = 0; j < f->joints.n; j++) {
            size_t k = twin.p[j];
            Quat q = quat_mul(g.p[k].r, quat_inv(rest.p[k].r));
            V3 d = sub(g.p[k].t, rest.p[k].t);
            to.p[j] = (Trs){add(rest.p[j].t, v3(-d.c[0], d.c[1], d.c[2])), quat_norm(quat_mul((Quat){{q.c[0], -q.c[1], -q.c[2], q.c[3]}}, rest.p[j].r)), g.p[k].s};
        }
        Pose made = {0};
        rig_locals(m, &f->joints, to, &made);
        copy(c->frames.p[i].p, made.p, made.n * sizeof(Trs));
    }
    Frees free = {0};
    for (size_t i = 0; i < c->free.n; i++) PUSH(mem, free, (Free){1 - c->free.p[i].side, c->free.p[i].by});
    c->free = free;
    // What it goes over and holds is where its other side has it.
    if (c->roam.under == UNDER_SCENE || c->roam.grips.n) { Stage s = stage_copy(mem, stage_of(c)); stage_moved(mem, &s, (Elsewhere){NULL, over_x}, true); stage_give(mem, c, &s); }
    Ats away = {0};
    for (size_t i = 0; i < c->roam.away.n; i++) PUSH(mem, away, AT(twin, c->roam.away.p[i]));
    c->roam = roamed_mirrored(mem, &c->roam);
    c->roam.away = away;
    Events events = {0};
    for (size_t i = 0; i < c->events.n; i++) { Event e = c->events.p[i]; size_t j = e.bone ? rig_joint(f, e.bone) : NO_BONE; if (j != NO_BONE) e.bone = f->joints.p[twin.p[j]].name; PUSH(mem, events, e); }
    c->events = events;
    return true;
}
/// The bones that were brought to a place of their own before a step: what follows late by itself is not taken off it.
static Flags led_by(Mem *m, const Figure *f, RActNoSpans acts, size_t before) {
    Flags o = {0};
    SIZED(m, o, f->joints.n);
    FILL(o, 0);
    for (size_t k = 0; k < before; k++) {
        const RAct *a = &acts.p[k].a;
        const size_t j = a->is == ACT_REACH ? rig_joint(f, member_text(m, a->reach.bone)) : a->is == ACT_GRAB ? rig_joint(f, member_text(m, a->grab->hand)) : NO_BONE;
        if (j != NO_BONE) AT(o, j) = 1;
        if (a->is != ACT_POSED) continue;
        const KeysBody b = keys_body(m, f);
        for (size_t i = 0; i < a->posed->at.n; i++) for (size_t q = 0; q < a->posed->at.p[i].parts.n; q++) {
            const RPosedPart *p = &a->posed->at.p[i].parts.p[q];
            KeysRows rows;
            const char *none;
            if (p->to && keys_find(m, &b, member_text(m, p->part), &rows, &none)) for (size_t r = 0; r < rows.n; r++) for (size_t e = 0; e < rows.p[r].bones.n; e++) AT(o, rows.p[r].bones.p[e]) = 1;
        }
    }
    return o;
}
typedef struct { const Figure *f; Clips done; NearAsk near; } Before;
static const Clip *before_get(const void *of, Mem *m, const char *name, const char **why) { const Before *b = of; const Clip *c = NULL; return act_earlier(m, b->f, b->done, name, b->near, &c, why) ? c : NULL; }

/// Whether a clip made longer by an act is still as short as clip() may be told to be.
static bool lasts(double seconds, const char **why) { if (!(seconds <= 601.)) { *why = "it would last over 600 seconds, the most a clip does"; return false; } return true; }
static bool worked(Mem *mem, Mem *m, const Figure *f, Clip *c, size_t nth, RActNoSpans acts, Clips done, const ActHelp *help, const char **why) {
    const RAct *a = &AT(acts, nth).a;
    double whole_ = (double)clip_length(c);
    Pose rest = rig_stands(m, f);
    switch (a->is) {
    case ACT_KEY: return keyed(m, f, c, &a->key, help->near, why);
    case ACT_FACE: return faced(m, f, c, &a->face, why);
    case ACT_REACH: return reached(mem, m, f, c, nth, acts, rest, help, why);
    case ACT_AIM: return aimed(m, f, c, &a->aim, rest, help->near, why);
    case ACT_PLANT: return planted(mem, m, f, c, &a->plant, help->near, why);
    case ACT_TOUCH: {
        const RActTouch *t = &a->touch;
        KeptOnes held = held_by(m, f, c, acts, nth, (Wants){0});
        Words plain = moved_plains(m, f);
        TouchAsk ask = {.start = (float)t->start, .end = (float)(t->end.is ? t->end.v : whole_), .fade = t->fade.is ? (float)t->fade.v : 0.25f * sqrtf(motion_scale(f, rest))};
        for (size_t i = 0; i < t->parts.n; i++) PUSH(m, ask.parts, member_text(m, t->parts.p[i]));
        for (size_t i = 0; i < held.n; i++) {
            size_t j = held.p[i].line.p[0];
            bool own = false;
            for (size_t k = 0; k < ask.parts.n; k++) own |= !strcmp(f->joints.p[j].name, ask.parts.p[k]) || (!strcmp(ask.parts.p[k], "hands") && starts_with(plain.p[j], "hand_"));
            if (!own) PUSH(m, ask.held, (TouchHeld){j, held.p[i].by});
        }
        return touch_lay(mem, f, c, &ask, help->threads, why);
    }
    case ACT_WALK: return walked(mem, m, f, c, a->walk, done, help, why);
    case ACT_TURN: {
        RWalk w = act_on_the_spot(a->turn.by);
        Pose p;
        if (!act_stood(m, f, &w, member_text(m, a->turn.stand), done, help, &p, why)) return false;
        Land land = ground_slope((D2){{0., 0.}});
        return turned_about(mem, f, c, &(TurnPlan){.walk = &w, .turn = a->turn.by, .start = p, .stop = p, .ground = &land}, help, why);
    }
    case ACT_LAYER: return layered(m, f, c, &a->layer, done, help->near, why);
    case ACT_CLEAN: return clean_apply(mem, f, c, &a->clean, help->threads, why);
    case ACT_SPRING: {
        const RActSpring *q = &a->spring;
        Ats tops = {0};
        // No bone: all that hangs loose follows, each row as stiff as its length has it.
        const bool all = !q->bone.n;
        KeysBody b = {0};
        if (all) { b = keys_body(m, f); const Flags told = led_by(m, f, acts, nth); tops = keys_loose(m, &b, &told); }
        else if (!tops_of(m, f, member_text(m, q->bone), help->near, &tops, why)) return false;
        if (!tops.n) { *why = "spring() found nothing that hangs loose, no tail, arm or ear: name the bone it begins at"; return false; }
        for (size_t i = 0; i < tops.n; i++) {
            float stiff = (float)q->stiff, damp = (float)q->damp;
            if (all) keys_springy(&b, tops.p[i], &stiff, &damp);
            sprung(m, f, c, tops.p[i], stiff, damp, (float)q->heavy);
        }
        return true;
    }
    case ACT_LOOP: meet_ends(mem, c, a->loop.blend); return true;
    case ACT_POSED: return keys_pose(mem, f, c, a->posed, help->near, why);
    case ACT_SPEED: {
        const RActSpeed *q = &a->speed;
        if (!q->start.is && !q->end.is) {
            if (!lasts(whole_ / q->by, why)) return false;
            polish_again(mem, c, whole_ / q->by, (AgainAsk){&q->by, faster});
            return true;
        }
        Stretch s = {.by = q->by, .from = q->start.is ? q->start.v : 0., .to = q->end.is ? q->end.v : whole_};
        if (!(s.to > s.from) || s.from < 0. || s.to > whole_ + 1e-3) { *why = rig_words(m, "speed() from %.2f to %.2f s, the clip %.2f s long", s.from, s.to, whole_); return false; }
        s.lead = least(0.25 * (s.to - s.from), 0.15);
        if (!lasts(stretched(&s, whole_), why)) return false;
        polish_again(mem, c, stretched(&s, whole_), (AgainAsk){&s, unstretched});
        return true;
    }
    case ACT_TRIM: {
        const double unit_ = a->trim.share ? whole_ : 1., from = a->trim.start * unit_, to = a->trim.end * unit_;
        if (to <= from || to > whole_ + 1e-3) { *why = rig_words(m, "trim() is from %s to %s, the clip %.2f s long", member_num(m, from), member_num(m, to), whole_); return false; }
        if (!lasts(to - from, why)) return false;
        polish_again(mem, c, to - from, (AgainAsk){&from, later});
        return true;
    }
    case ACT_EXPECT: ADDED(mem, c->expects, a->expect); return true;
    case ACT_RAGDOLL: if (!help->fall) { *why = "ragdoll(): nothing here knows weight"; return false; } return help->fall(help->of, mem, f, c, &a->ragdoll, why);
    case ACT_FACE2: if (!help->face) { *why = "nothing here moves a face"; return false; } return help->face(help->of, mem, f, c, a->face2, why);
    case ACT_GRAB: return grab_take(mem, f, c, a->grab, help->near, help->threads, why);
    case ACT_POLISH: { Before b = {f, done, help->near}; return polish_apply(mem, f, c, a->polish, &(PolishHelp){help->near, {&b, before_get}, help->threads}, why); }
    case ACT_REVERSE: reversed(mem, c); return true;
    case ACT_MIRROR: return mirrored(mem, m, f, c, rest, why);
    case ACT_ROOT_MOTION: return meet_root(mem, f, c, why) && (!a->root_motion.turn || turning_heading(mem, f, c, false, why));
    case ACT_IN_PLACE: return (!a->in_place.turn || (meet_root(mem, f, c, why) && turning_heading(mem, f, c, true, why))) && meet_in_place(mem, f, c, why);
    default: return true;                                                   // use, scene, play, go and roam are done before any step is
    }
}
bool act_work(Mem *mem, const Figure *f, Clip *c, size_t nth, RActNoSpans acts, Clips done, const ActHelp *help, const char **why) {
    Mem own;
    mem_open(&own);
    const char *said = "";
    bool ok = worked(mem, &own, f, c, nth, acts, done, help, &said);
    if (!ok) *why = rig_words(mem, "%s", said);
    mem_close(&own);
    return ok;
}
