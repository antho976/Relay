// The ground of src/rig/motion.rs in C.
#include <float.h>
#include <stdlib.h>
#include "rig/motion.h"

static bool foot_word(const char *name) {
    char low[256];
    size_t n = 0;
    for (; name[n] && n < sizeof low - 1; n++) low[n] = (char)(name[n] >= 'A' && name[n] <= 'Z' ? name[n] + 32 : name[n]);
    low[n] = 0;
    return (strstr(low, "foot") || strstr(low, "paw") || strstr(low, "hoof") || strstr(low, "ankle")) && !strstr(low, "ik") && !strstr(low, "twist") && !strstr(low, "socket");
}
Ats motion_feet(Mem *m, const Figure *f) {
    size_t n = f->joints.n;
    Ats out = {0};
    Flags is = {0}, holds = {0};
    SIZED(m, is, n);
    SIZED(m, holds, n);
    for (size_t j = 0; j < n; j++) { is.p[j] = foot_word(f->joints.p[j].name); holds.p[j] = 0; }
    for (size_t v = 0; v < f->skin.n; v++) if (f->skin.p[v].c[0].by > 0.5f) AT(holds, f->skin.p[v].c[0].bone) = 1;
    for (size_t j = 0; j < n; j++) {
        bool ok = is.p[j];
        for (size_t up = f->joints.p[j].parent; ok && up != NO_BONE; up = AT(f->joints, up).parent) ok = !AT(is, up);
        if (!ok) continue;
        ok = !faces_of(&f->mesh);
        for (size_t k = 0; !ok && k < n; k++) ok = holds.p[k] && rig_under(f, k, j);
        if (ok) PUSH(m, out, j);
    }
    return out;
}

static Flags below(Mem *m, const Figure *f, size_t top) {
    Flags o = {0};
    SIZED(m, o, f->joints.n);
    for (size_t j = 0; j < o.n; j++) o.p[j] = rig_under(f, j, top);
    return o;
}
OnBones motion_soles(Mem *m, const Figure *f, size_t foot, Pose g, float high, size_t many) {
    OnBones at = {0}, out = {0};
    Flags of = below(m, f, foot);
    for (size_t v = 0; v < f->skin.n && v < f->mesh.at.n; v++) { Share h = f->skin.p[v].c[0]; if (h.by > 0.5f && AT(of, h.bone)) PUSH(m, at, (OnBone){h.bone, f->mesh.at.p[v]}); }
    if (!at.n) for (size_t j = 0; j < of.n; j++) if (of.p[j]) PUSH(m, at, (OnBone){j, v3(AT(g, j).t.c[0], AT(g, j).t.c[1], 0.f)});
    float low = FLT_MAX;
    for (size_t i = 0; i < at.n; i++) low = leastf(low, at.p[i].at.c[2]);
    size_t n = 0;
    for (size_t i = 0; i < at.n; i++) if (at.p[i].at.c[2] < low + high) at.p[n++] = at.p[i];
    at.n = n;
    // What stands on its toes, as a dog does, has nothing on the ground but them.
    size_t toe = 0;
    while (toe < f->joints.n && f->joints.p[toe].parent != foot) toe++;
    if (toe < f->joints.n) {
        V3 d = sub(AT(g, toe).t, AT(g, foot).t);
        if (-d.c[2] > fabsf(d.c[1])) {
            Flags on = below(m, f, toe);
            bool any = false;
            for (size_t i = 0; i < at.n; i++) any |= AT(on, at.p[i].bone);
            if (any) { n = 0; for (size_t i = 0; i < at.n; i++) if (AT(on, at.p[i].bone)) at.p[n++] = at.p[i]; at.n = n; }
        }
    }
    size_t step = at.n / many + (at.n % many != 0);
    if (step < 1) step = 1;
    Xfs back = {0};
    Flags has = {0};
    SIZED(m, back, f->joints.n);
    SIZED(m, has, f->joints.n);
    FILL(has, 0);
    for (size_t i = 0; i < at.n; i += step) {
        size_t j = at.p[i].bone;
        if (!AT(has, j)) { Xf x = trs_xf(&AT(g, j)); back.p[j] = trs_invert(&x); has.p[j] = 1; }
        PUSH(m, out, (OnBone){j, xf_point(&back.p[j], at.p[i].at)});
    }
    return out;
}

FootSkin motion_skin(Mem *m, const Figure *f, size_t foot, Pose rest, size_t many) {
    FootSkin o = {0};
    Flags of = below(m, f, foot);
    SkinAts all = {0};
    float lo = FLT_MAX, hi = -FLT_MAX;
    for (size_t v = 0; v < f->skin.n && v < f->mesh.at.n; v++) {
        const Hang *h = &f->skin.p[v];
        if (!(h->c[0].by > 0.5f) || !AT(of, h->c[0].bone)) continue;
        V3 p = f->mesh.at.p[v];
        PUSH(m, all, (SkinAt){p, *h});
        lo = leastf(lo, p.c[2]);
        hi = mostf(hi, p.c[2]);
    }
    if (!all.n) { o.bare = motion_soles(m, f, foot, rest, FLT_MAX, many); return o; }
    // Of many, those that can be lowest: the lower half of the foot.
    if (all.n > many) { size_t n = 0; for (size_t i = 0; i < all.n; i++) if (all.p[i].at.c[2] <= (lo + hi) * 0.5f) all.p[n++] = all.p[i]; all.n = n; }
    size_t step = all.n / many + (all.n % many != 0);
    for (size_t i = 0; i < all.n; i += step ? step : 1) PUSH(m, o.points, all.p[i]);
    return o;
}
V3s motion_skin_at(Mem *m, const FootSkin *s, const Figure *f, Pose pose) {
    if (s->points.n) { Xfs by = {0}; rig_moves(m, f, pose, &by); return rest_at(m, s->points, by); }
    V3s o = {0};
    Pose g = rig_where(m, f, pose);
    for (size_t i = 0; i < s->bare.n; i++) PUSH(m, o, trs_point(&AT(g, s->bare.p[i].bone), s->bare.p[i].at));
    return o;
}

static bool swings(const Figure *f, const char *name) {
    for (size_t c = 0; c < f->chains.n; c++) for (size_t b = 0; b < f->chains.p[c].bones.n; b++) if (!strcmp(f->chains.p[c].bones.p[b], name)) return true;
    return false;
}
/// It begins in the midst of a stride, and how fast a leg came there is seen at its end. Its legs say it and what bears them: an arm was moved
/// off what hangs at the hip, and that swings.
bool motion_comes_round(const Figure *f, const Clip *c) {
    const size_t n = c->frames.n;
    if (n < 8) return false;
    const Pose a = c->frames.p[0], b = c->frames.p[n - 1];
    bool legs = false;
    for (size_t foot = 0; foot < f->joints.n; foot++) {
        const char *name = AT(f->joints, foot).name;
        if (strncmp(name, "foot_", 5) && strncmp(name, "forefoot_", 9)) continue;
        legs = true;
        for (size_t j = foot; j != NO_BONE && AT(f->joints, j).parent != NO_BONE; j = AT(f->joints, j).parent)
            if (j < a.n && j < b.n && quat_degrees(quat_mul(quat_inv(AT(a, j).r), AT(b, j).r)) > 1.5f) return false;
    }
    return legs;
}
size_t rig_row_named(const char *name) {
    size_t n = strlen(name), k = n;
    while (k && name[k - 1] >= '0' && name[k - 1] <= '9') k--;
    if (k == n || k < 2 || name[k - 1] != '_') return 0;
    static const char *const OWN[4] = {"spine_", "neck_", "tail_", "lumbar_"};
    for (int i = 0; i < 4; i++) if (!strncmp(name, OWN[i], strlen(OWN[i]))) return 0;
    return k - 1;
}
float motion_scale(const Figure *f, Pose rest) {
    float hi = -FLT_MAX, lo = FLT_MAX;
    // A flag over its head or an arm grown out of its back does not make a body taller: where it has a head and a leg, what stands beside those is not asked.
    const bool body = rig_joint(f, "head") != NO_BONE && rig_joint(f, "thigh_l") != NO_BONE;
    for (size_t i = 0; i < rest.n; i++) {
        const float z = rest.p[i].t.c[2];
        // What swings, hair or a coat, is near it and stays in.
        if (body && i < f->joints.n && (z > hi || z < lo) && rig_row_named(f->joints.p[i].name) && !swings(f, f->joints.p[i].name)) continue;
        hi = mostf(hi, rest.p[i].t.c[2]); lo = leastf(lo, rest.p[i].t.c[2]);
    }
    return withinf(mostf(hi - lo, 0.1f) / 1.6f, 0.05f, 4.f);
}
float motion_size(const Figure *f, Pose rest) {
    float own = motion_scale(f, rest);
    return f->pitch == 0.f ? own : mostf(own - f->high / 1.6f, 0.05f);
}

static int by_rank(const void *a, const void *b) { float x, y; memcpy(&x, a, 4); memcpy(&y, b, 4); int32_t p = rank(x), q = rank(y); return (p > q) - (p < q); }
static float middle(Floats v) {
    if (v.n) qsort(v.p, v.n, sizeof *v.p, by_rank);
    return v.n ? AT(v, v.n / 2) : 0.f;
}
float motion_turned(const Clip *c) {
    float sum = -0.f;
    for (size_t i = 1; i < c->frames.n; i++) {
        V3 v = quat_turn(quat_mul(AT(c->frames.p[i], 0).r, quat_inv(AT(c->frames.p[i - 1], 0).r)), v3(0.f, -1.f, 0.f));
        sum += atan2f(v.c[0], -v.c[1]);
    }
    return to_degrees(sum);
}

/// What touches the floor: where, and how fast it goes.
typedef struct { V3 at; float v[2]; } Touch;
LIST(Touch, Touches);
typedef struct { double u, v, turns; } RoundFit;
static double off_fit(const RoundFit *f, const Touch *t) { return hypot((double)t->v[0] - f->u + f->turns * (double)t->at.c[1], (double)t->v[1] - f->v - f->turns * (double)t->at.c[0]); }
static float off_middle(Touches t, const RoundFit *f, Floats *room) {
    for (size_t i = 0; i < t.n; i++) room->p[i] = (float)off_fit(f, &t.p[i]);
    return middle(*room);
}
static float round_way(Mem *m, Touches t, size_t frames, float scale) {
    // A run stands on nothing for half of it.
    if (t.n * 3 < frames) return 0.f;
    RoundFit fit = {0};
    double loose = DBL_MAX;
    Reals w = {0};
    Floats room = {0};
    SIZED(m, w, t.n);
    SIZED(m, room, t.n);
    for (int k = 0; k < 12; k++) {
        // What does not fit counts little: a foot that lands or slides.
        double all = -0., x = -0., y = -0., u = -0., v = -0., a = 0., b = 1e-9;
        for (size_t i = 0; i < t.n; i++) {
            const Touch *q = &t.p[i];
            double d = off_fit(&fit, q) / loose, o = loose == DBL_MAX ? 1. : 1. / (1. + d * d);
            w.p[i] = o;
            all += o;
            x += (double)q->at.c[0] * o; y += (double)q->at.c[1] * o; u += (double)q->v[0] * o; v += (double)q->v[1] * o;
        }
        x /= all; y /= all; u /= all; v /= all;
        for (size_t i = 0; i < t.n; i++) {
            const Touch *q = &t.p[i];
            double dx = (double)q->at.c[0] - x, dy = (double)q->at.c[1] - y;
            a += w.p[i] * (dx * ((double)q->v[1] - v) - dy * ((double)q->v[0] - u));
            b += w.p[i] * (dx * dx + dy * dy);
        }
        double turns = a / b;
        fit = (RoundFit){u + turns * y, v - turns * x, turns};
        loose = most((double)off_middle(t, &fit, &room), 0.01 * (double)scale);
    }
    RoundFit flat = {0};
    for (size_t i = 0; i < t.n; i++) room.p[i] = t.p[i].v[0];
    flat.u = (double)middle(room);
    for (size_t i = 0; i < t.n; i++) room.p[i] = t.p[i].v[1];
    flat.v = (double)middle(room);
    double without = (double)off_middle(t, &flat, &room), with = (double)off_middle(t, &fit, &room);
    return dto_degrees(fabs(fit.turns)) > 4. && with * 3. < without && without > 0.02 * (double)scale ? (float)fit.turns : 0.f;
}

/// Where points of bones are in each frame, a row a frame.
static V3s through(Mem *m, Poses frames, OnBones on, const LevelAsk *level) {
    V3s o = {0};
    SIZED(m, o, frames.n * on.n);
    for (size_t i = 0; i < frames.n; i++) for (size_t k = 0; k < on.n; k++) {
        V3 p = trs_point(&AT(frames.p[i], on.p[k].bone), on.p[k].at);
        o.p[i * on.n + k] = level && level->flat ? level->flat(level->of, p) : p;
    }
    return o;
}
static Step straight(float turns, V3 p, const float v[2]) { return (Step){{v[0] + turns * p.c[1], v[1] - turns * p.c[0]}, true}; }

Treading motion_ground(Mem *m, const Figure *f, const Clip *c, Pose rest, Poses frames, bool own, const LevelAsk *level) {
    size_t n = frames.n;
    float scale = motion_scale(f, rest), gone = 0.f;
    if (own) level = NULL;
    Treading out = {0};
    Touches touch = {0};
    LIST(V3s, Rows);
    Rows places = {0};
    Ats feet = motion_feet(m, f);
    for (size_t t = 0; t < feet.n; t++) {
        OnBones sole = motion_soles(m, f, feet.p[t], rest, 0.012f, 40), whole_ = motion_soles(m, f, feet.p[t], rest, FLT_MAX, 400);
        size_t k = sole.n, many = whole_.n;
        float floor_ = 0.f;
        if (own) { floor_ = FLT_MAX; for (size_t i = 0; i < k; i++) floor_ = leastf(floor_, trs_point(&AT(rest, sole.p[i].bone), sole.p[i].at).c[2]); }
        V3s at = through(m, frames, sole, level), all = through(m, frames, whole_, level), spots = {0};
        // Down: some of the sole within 2 cm of the floor in both frames, and hardly rising. Another's clip is allowed a little more.
        float near = (own ? 0.03f : 0.02f) * mostf(scale, 0.5f);
        Tread o = {.foot = feet.p[t]};
        for (size_t i = 1; i < n; i++) {
            Step s = {0};
            V3 spot = v3(0.f, 0.f, 0.f);
            float slow = 0.f;
            for (size_t q = 0; q < k; q++) {
                V3 a = AT(at, (i - 1) * k + q), b = AT(at, i * k + q);
                if (!(a.c[2] < floor_ + near && b.c[2] < floor_ + near && fabsf(a.c[2] - b.c[2]) * c->fps < 0.35f * scale)) continue;
                float dx = (b.c[0] - a.c[0]) * c->fps, dy = (b.c[1] - a.c[1]) * c->fps, l = hypotf(dx, dy);
                if (!s.is || l < slow) { s = (Step){{dx, dy}, true}; slow = l; spot = lerp(a, b, 0.5f); }
            }
            // Every point counts here: one beside what touches goes round it as the foot rolls.
            size_t low = 0;
            for (size_t q = 1; q < many; q++) if (rank(AT(all, (i - 1) * many + q).c[2] + AT(all, i * many + q).c[2]) < rank(AT(all, (i - 1) * many + low).c[2] + AT(all, i * many + low).c[2])) low = q;
            if (s.is && many) {
                V3 a = AT(all, (i - 1) * many + low), b = AT(all, i * many + low);
                s = (Step){{(b.c[0] - a.c[0]) * c->fps, (b.c[1] - a.c[1]) * c->fps}, true};
                spot = lerp(a, b, 0.5f);
                PUSH(m, touch, (Touch){spot, {s.c[0], s.c[1]}});
            }
            PUSH(m, o.step, s);
            PUSH(m, spots, spot);
        }
        Floats least_ = {0};
        SIZED(m, least_, n);
        for (size_t i = 0; i < n; i++) {
            float z = FLT_MAX, over = FLT_MAX;
            for (size_t q = 0; q < k; q++) { float h = AT(at, i * k + q).c[2]; z = leastf(z, h); over = leastf(over, h - floor_); }
            least_.p[i] = over;
            z -= floor_;
            if (!i || rank(z) < rank(o.low)) { o.low = z; o.low_at = i; }
        }
        for (size_t i = 1; i < n; i++) PUSH(m, o.high, mostf(least_.p[i - 1], least_.p[i]));
        // How far it ends from where it began: hardly, when it walks on the spot.
        gone = mostf(gone, n && k ? len(sub(AT(at, (n - 1) * k), AT(at, 0))) : 0.f);
        PUSH(m, out.feet, o);
        PUSH(m, places, spots);
    }
    // On the spot, planted feet all go back at one speed: the middle of what they do.
    out.travel = n ? sub(AT(frames.p[n - 1], 0).t, AT(frames.p[0], 0).t) : v3(0.f, 0.f, 0.f);
    bool on_spot = len(out.travel) < 0.05f * scale && touch.n > (c->looped ? 2u : 4u);
    float turns = on_spot && fabsf(motion_turned(c)) < 1.f ? round_way(m, touch, n, scale) : 0.f, base[2] = {0.f, 0.f};
    if (turns != 0.f) for (size_t t = 0; t < out.feet.n; t++) for (size_t i = 0; i < out.feet.p[t].step.n; i++) { Step *s = &out.feet.p[t].step.p[i]; if (s->is) *s = straight(turns, AT(places.p[t], i), s->c); }
    if (on_spot) for (int k = 0; k < 2; k++) {
        Floats v = {0};
        for (size_t i = 0; i < touch.n; i++) PUSH(m, v, straight(turns, touch.p[i].at, touch.p[i].v).c[k]);
        base[k] = middle(v);
    }
    // A game moves a body the way it faces: what little is to the side is not a way, but a foot's roll.
    float x = fabsf(base[0]) < fabsf(base[1]) * 0.05f ? 0.f : base[0], y = fabsf(base[1]) < fabsf(base[0]) * 0.05f ? 0.f : base[1], speed = hypotf(x, y);
    out.walks = turns != 0.f || (speed > 0.25f * scale && gone < speed * clip_length(c) * 0.5f);
    if (!out.walks) return out;
    // Off the floor and not going back with it: a foot on its way forward, however low, does not stand.
    for (size_t t = 0; t < out.feet.n; t++) for (size_t i = 0; i < out.feet.p[t].step.n; i++) {
        Step *s = &out.feet.p[t].step.p[i];
        if (AT(out.feet.p[t].high, i) > 0.004f * scale && s->is && s->c[0] * x + s->c[1] * y <= 0.f) *s = (Step){0};
    }
    out.way = v3(x, y, turns);
    return out;
}
static Poses where_all(Mem *m, const Figure *f, const Clip *c) {
    Poses o = {0};
    SIZED(m, o, c->frames.n);
    for (size_t i = 0; i < o.n; i++) o.p[i] = rig_where(m, f, c->frames.p[i]);
    return o;
}
V3 motion_going(Mem *m, const Figure *f, const Clip *c, const LevelAsk *level) {
    V3 w = motion_ground(m, f, c, rig_stands(m, f), where_all(m, f, c), false, level).way;
    return v3(-w.c[0], -w.c[1], 0.f);
}
Stands motion_stands(Mem *m, const Figure *f, const Clip *c, bool own, const LevelAsk *level, V3 *way) {
    Clip gone;
    if (clip_travelled(m, c, &gone)) c = &gone;
    Treading g = motion_ground(m, f, c, rig_stands(m, f), where_all(m, f, c), own, level);
    Stands out = {0};
    for (size_t t = 0; t < g.feet.n; t++) {
        Steps s = g.feet.p[t].step;
        Stand o = {.foot = g.feet.p[t].foot};
        for (size_t i = 0; i < s.n; i++) {
            size_t from = i;
            while (i < s.n && s.p[i].is) i++;
            // Two frames at the edge of a stand are the foot landing and leaving; not so when it goes on over a loop's end.
            if (i - from >= 3 || (i > from && c->looped && (from == 0 || i == s.n))) PUSH(m, o.runs, (FromTo){from, i});
        }
        PUSH(m, out, o);
    }
    *way = g.way;
    return out;
}
