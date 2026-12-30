// src/rig/motion.rs's measuring in C (judge.h): a clip measured, since nobody may be there to watch it: feet that slide or sink, joints that
// jump, knees that turn inside out, hands that go into the body, a loop that does not meet, and how fast the ground goes by.
#include <float.h>
#include <stdlib.h>
#include "dress/harness.h"
#include "dress/moves.h"
#include "judge/judge.h"
#include "judge/pierce.h"
#include "over/over.h"
#include "rig/motion.h"

bool name_has(const char *name, const char *const *all, size_t n);               // c/over/broken.c
const struct PhSaid *judge_physics(const Clip *c, const Words **notes);          // physics.c
#define HAS(name, ...) ({ static const char *const W[] = {__VA_ARGS__}; name_has(name, W, sizeof W / sizeof *W); })
#define ZEROES(m, l, n_) do { SIZED(m, l, n_); if ((l).n) memset((l).p, 0, (l).n * sizeof *(l).p); } while (0)
static float rounded(float x, float by) { return roundf(x * by) / by; }
static float turn_between(Quat a, Quat b) { return quat_degrees(quat_mul(quat_inv(a), b)); }

typedef struct { Mem *m; RigFindings *out; float fps; } Say;
static void say(const Say *s, const char *check, bool error, const char *message, const char *fix) { PUSH(s->m, *s->out, (RigFinding){.check = check, .error = error, .message = message, .fix = fix}); }
static float time_of(const Say *s, size_t i) { return rounded((float)i / s->fps, 100.f); }
#define SAY(check, error, fix, ...) say(&s, check, error, rig_words(m, __VA_ARGS__), fix)

/// Points of the hands and forearms against the trunk, at up to 16 times, less what is inside at rest.
typedef struct { const Figure *f; Tris faces; IdsList points; float scale; unsigned threads; } Trunk;
typedef struct { float d; uint32_t v; } Deep;
LIST(Deep, Deeps);
/// How deep inside the trunk each hand goes, at one pose: the farthest of its points from the trunk's skin that the trunk is all round, of
/// those further in than `base` and `past` say. The costly all-round test is asked of the farthest first.
static void depth(const Trunk *t, V3s at, const float *base, const float *past, float *out) {
    Mem own, *m = &own;
    mem_open(m);
    Tri3s tris = {0};
    SIZED(m, tris, t->faces.n);
    for (size_t i = 0; i < tris.n; i++) for (int k = 0; k < 3; k++) tris.p[i].p[k] = AT(at, t->faces.p[i].v[k]);
    Bvh tree = bvh_new(m, tris, t->threads);
    for (size_t h = 0; h < t->points.n; h++) {
        Deeps near = {0};
        Ids own_ = t->points.p[h];
        for (size_t i = 0; i < own_.n; i++) {
            Near n;
            if (!bvh_nearest(&tree, AT(at, own_.p[i]), 0.25f * t->scale, &n) || !(n.d > 0.f) || (base && !(n.d - base[h] > past[h]))) continue;
            PUSH(m, near, (Deep){n.d, own_.p[i]});
            for (size_t k = near.n - 1; k && rank(near.p[k - 1].d) < rank(near.p[k].d); k--) { Deep x = near.p[k]; near.p[k] = near.p[k - 1]; near.p[k - 1] = x; }
        }
        // The trunk is open where arms and shins leave it, so the way its nearest face looks says nothing there: a point is inside when the
        // trunk is all round it.
        out[h] = 0.f;
        for (size_t i = 0; i < near.n; i++) if (clear_inside(tree.tris, at.p[near.p[i].v])) { out[h] = near.p[i].d; break; }
    }
    mem_close(m);
}
static bool is_hand(const Figure *f, size_t j) { return HAS(f->joints.p[j].name, "hand", "wrist"); }
static void inside(Say s, const Figure *f, const Clip *c, float scale, unsigned threads) {
    Mem *m = s.m;
    Ats hands = {0};
    Flags trunk = {0};
    bool any = false;
    for (size_t j = 0; j < f->joints.n; j++) {
        const char *name = f->joints.p[j].name;
        size_t up = f->joints.p[j].parent;
        if (is_hand(f, j) && !HAS(name, "ik", "attach", "socket", "half") && up != NO_BONE && !is_hand(f, up)) PUSH(m, hands, j);
        PUSH(m, trunk, HAS(name, "pelvis", "hips", "spine", "chest", "neck", "head", "thigh", "upleg", "torso"));
        any |= trunk.p[j];
    }
    if (!hands.n || !any) return;
    Trunk t = {.f = f, .scale = scale, .threads = threads};
    // Armour by its outer side alone: the skin under it is left out.
    const Ids *plate = member_layer(&f->mesh, "plate");
    for (size_t i = 0; i + 2 < f->mesh.corners.n; i += 3) {
        if (plate && AT(*plate, i / 3) == UINT32_MAX) continue;
        Tri q;
        bool all = true;
        for (size_t k = 0; k < 3; k++) { q.v[k] = f->mesh.corners.p[i + k]; all &= AT(trunk, AT(f->skin, q.v[k]).c[0].bone); }
        if (all) PUSH(m, t.faces, q);
    }
    if (t.faces.n < 50) return;
    // Each hand's points looked at, the same at every time.
    for (size_t h = 0; h < hands.n; h++) {
        Ids all = {0}, few = {0};
        for (uint32_t v = 0; v < f->mesh.at.n; v++) if (AT(f->skin, v).c[0].bone == hands.p[h]) PUSH(m, all, v);
        size_t step = (all.n + 59) / 60;
        for (size_t i = 0; i < all.n; i += step ? step : 1) PUSH(m, few, all.p[i]);
        PUSH(m, t.points, few);
    }
    Floats base = {0}, worst = {0}, past = {0}, now = {0};
    Ats when = {0};
    ZEROES(m, base, hands.n);
    ZEROES(m, worst, hands.n);
    ZEROES(m, past, hands.n);
    ZEROES(m, now, hands.n);
    ZEROES(m, when, hands.n);
    depth(&t, f->mesh.at, NULL, NULL, base.p);
    size_t step = (c->frames.n + 15) / 16;
    for (size_t i = 0; i < c->frames.n; i += step ? step : 1) {
        Mem own;
        mem_open(&own);
        // Only what is past both the deepest yet and what is said counts: below that it changes nothing.
        for (size_t k = 0; k < hands.n; k++) past.p[k] = mostf(worst.p[k], 0.02f * scale);
        depth(&t, rig_posed(&own, f, c->frames.p[i], (Floats){0}, threads), base.p, past.p, now.p);
        for (size_t k = 0; k < hands.n; k++) { float d = now.p[k] - base.p[k]; if (d > worst.p[k]) { worst.p[k] = d; when.p[k] = i; } }
        mem_close(&own);
    }
    for (size_t k = 0; k < hands.n; k++) if (worst.p[k] > 0.02f * scale)
        SAY("clip", worst.p[k] > 0.05f * scale, "reach() it further out, or turn the upper arm away", "%s is %.1f cm inside the body at %s s", f->joints.p[hands.p[k]].name, (double)(worst.p[k] * 100.f), rig_num(m, time_of(&s, when.p[k])));
}

static Poses wheres(Mem *m, const Figure *f, const Clip *c) { Poses o = {0}; SIZED(m, o, c->frames.n); for (size_t i = 0; i < o.n; i++) o.p[i] = rig_where(m, f, c->frames.p[i]); return o; }
static bool higher(Floats high, size_t from, size_t to, float than) { for (size_t i = from; i <= to; i++) if (!(AT(high, i) > than)) return false; return true; }
/// Each foot: when it stands, and how far it slides then.
static void feet(Say s, const Figure *f, const Clip *c, const Treading *g, float scale, JudgeMotion *o) {
    Mem *m = s.m;
    size_t n = c->frames.n;
    Flags down = {0};
    ZEROES(m, down, n);
    float half = mostf(scale, 0.5f), less = mostf(scale, 0.4f);
    for (size_t k = 0; k < g->feet.n; k++) {
        const Tread *t = &g->feet.p[k];
        if (t->low < -0.02f * half && clip_borne(c, t->low_at) == BORNE_NONE)
            SAY("ground", true, "plant() with no bones keeps every sole on the floor, or lift its path", "%s is %.1f cm under the %s at %s s", f->joints.p[t->foot].name, (double)(-t->low * 100.f), c->roam.under != UNDER_NONE ? "ground" : "floor", rig_num(m, time_of(&s, t->low_at)));
    }
    for (size_t k = 0; k < g->feet.n; k++) {
        const Tread *t = &g->feet.p[k];
        Steps step = t->step;
        JudgeFoot foot = {.bone = f->joints.p[t->foot].name};
        float worst = 0.f;
        size_t worst_at = 0;
        for (size_t i = 0; i < step.n;) {
            if (!step.p[i].is) { i++; continue; }
            size_t from = i;
            float slid[2] = {0.f, 0.f};
            for (; i < step.n && step.p[i].is; i++) {
                // The frame in which it comes down or goes up is a step, not a slide. A slow one is as low for three.
                bool edge = from > 0 && i < from + 3 && higher(t->high, from, i, 0.004f * scale);
                for (size_t q = i + 1; q < step.n && q < i + 4 && !edge; q++) edge = !step.p[q].is && higher(t->high, i, q - 1, 0.004f * scale);
                for (int a = 0; a < 2; a++) slid[a] = slid[a] + ((edge ? g->way.c[a] : step.p[i].c[a]) - g->way.c[a]) / c->fps;
                AT(down, i) = AT(down, i + 1) = 1;
            }
            // Two frames at the edge of a stand are the foot landing and leaving.
            if (i - from < 3) continue;
            PUSH(m, foot.planted, (V2){{time_of(&s, from), time_of(&s, i)}});
            float l = hypotf(slid[0], slid[1]);
            if (l > worst) { worst = l; worst_at = from; }
        }
        // Of poses that stand still one may have the foot half down: so far the floor goes in it.
        const float give = c->held > 0.f ? hypotf(g->way.c[0], g->way.c[1]) / c->fps : 0.f;
        if (worst > 0.03f * less + give) SAY("slide", worst > 0.08f * less + give, "plant() that foot over that time", "%s slides %.1f cm while it stands, from %s s", foot.bone, (double)(worst * 100.f), rig_num(m, time_of(&s, worst_at)));
        foot.slide_cm = rounded(worst * 100.f, 10.f);
        PUSH(m, o->feet, foot);
    }
    bool any = false, off = true;
    for (size_t i = 0; i < n; i++) { any |= down.p[i]; off &= clip_tossed(c, i) || clip_borne(c, i) != BORNE_NONE; }
    if (o->feet.n && n > 2 && !any && !off) SAY("ground", false, "right for a jump or a swim; otherwise the body is too high", "no foot ever stands on the floor");
}
typedef struct { float d; size_t joint, at; } Jump;
LIST(Jump, Jumps);
/// Joints that jump, or are drawn off their length. `moves`: how much each turns, degrees a second.
static void joints(Say s, const Figure *f, const Clip *c, float scale, Floats *moves) {
    Mem *m = s.m;
    Flags swings = rig_added(m, f), lames = harness_lames(m, f);
    size_t n = c->frames.n, many = n ? n - 1 : 0;
    Jumps jumps = {0};
    Floats steps = {0};
    const bool again = c->looped || motion_comes_round(f, c);
    // Of a film shot by hand each pose is so many frames from the next: what sets out or stops between two of them does it in one step.
    const float loose = c->held > 0.f && c->held < 1.f ? 1.f / c->held : 1.f;
    SIZED(m, steps, many);
    ZEROES(m, *moves, f->joints.n);
    for (size_t j = 0; j < f->joints.n; j++) {
        const Joint *b = &f->joints.p[j];
        bool arm = starts_with(b->name, "hand_") || starts_with(b->name, "lowerarm_");
        float sum = -0.f;
        for (size_t i = 0; i < many; i++) sum += steps.p[i] = turn_between(AT(c->frames.p[i], j).r, AT(c->frames.p[i + 1], j).r);
        moves->p[j] = sum / mostf(clip_length(c), 1e-3f);
        for (size_t i = 0; i < many; i++) {
            // A loop's last frame leads to its first: what moves fast through the seam does not jump there.
            float round = 0.f;
            for (int64_t k = -2; k <= 2; k++) {
                int64_t at = (int64_t)i + k, l = (int64_t)many;
                if (!k) continue;
                if (again) at = ((at % l) + l) % l;
                if (at >= 0 && at < l) round = mostf(round, steps.p[at]);
            }
            // A blow's own whip is over in a frame or two.
            bool blow = false;
            if (arm && steps.p[i] < 115.f) for (size_t e = 0; e < c->events.n; e++) blow |= !strcmp(c->events.p[e].name, "hit") && fabsf(((float)i + 0.5f) / c->fps - c->events.p[e].t) < 0.11f;
            if (blow) continue;
            // One cut out of a loop may begin as a heel comes down: a calf at 13 degrees a frame stops in the next, and was at 10 before it.
            if (j < c->before.n && i < 2 && !c->looped) round = mostf(round, turn_between(c->before.p[j].r, AT(c->frames.p[0], j).r));
            // A whole blow lies between two of them; a limb that turns right round does not.
            if (loose > 1.f && steps.p[i] < 120.f) continue;
            if (!AT(swings, j) && steps.p[i] * c->fps / 30.f > 12.f && steps.p[i] > round * 3.5f * loose + 2.f) PUSH(m, jumps, (Jump){steps.p[i], j, i + 1});
        }
        // One pose that is out of line and back in the next: each of its two steps hides the other above.
        for (size_t i = 1; i + 1 < n && loose <= 1.f && !AT(swings, j); i++) {
            const float to = steps.p[i - 1], from = steps.p[i], less = leastf(to, from);
            const float round = mostf(i > 1 ? steps.p[i - 2] : 0.f, i + 1 < many ? steps.p[i + 1] : 0.f);
            if (less * c->fps / 30.f > 12.f && less > round * 3.5f + 2.f && turn_between(AT(c->frames.p[i - 1], j).r, AT(c->frames.p[i + 1], j).r) < less * .5f && !(arm && c->events.n)) PUSH(m, jumps, (Jump){less, j, i});
        }
        if (AT(swings, j) || AT(lames, j) || b->parent == NO_BONE || AT(f->joints, b->parent).parent == NO_BONE) continue;
        float own = len(b->rest.t), off = 0.f;
        for (size_t i = 0; i < n; i++) off = mostf(off, fabsf(len(AT(c->frames.p[i], j).t) - own));
        if (!(off > mostf(own, 0.02f) * 0.12f && off > 0.015f * scale)) continue;
        // What is put away on the back goes there with its bone, and a lame gives as it slides or on its straps.
        bool may = false;
        for (size_t i = 0; i < c->roam.away.n; i++) may |= c->roam.away.p[i] == j;
        for (size_t i = 0; i < f->slides.n; i++) may |= f->slides.p[i].joint == j;
        for (size_t i = 0; i < f->hung.n; i++) may |= harness_gives(&f->hung.p[i], j);
        if (!may) SAY("stretch", false, "turn bones, do not move them, unless the stretch is meant", "%s moves %.1f cm off its length", b->name, (double)(off * 100.f));
    }
    // The worst, the first of those alike.
    const Jump *top = jumps.p;
    for (size_t i = 1; i < jumps.n; i++) if (rank(jumps.p[i].d) > rank(top->d)) top = &jumps.p[i];
    if (jumps.n) SAY("jump", true, "add a key between, or blend the two parts", "%s jumps %.0f degrees in one frame at %s s%s", f->joints.p[top->joint].name, (double)top->d, rig_num(m, time_of(&s, top->at)), jumps.n > 1 ? rig_words(m, " (%zu jumps in all)", jumps.n) : "");
}
/// How a hinge is bent, and about which way seen from the bone above it.
static float bend(Pose g, size_t up, size_t j, size_t end, V3 *way) {
    V3 a = unit(sub(AT(g, j).t, AT(g, up).t)), b = unit(sub(AT(g, end).t, g.p[j].t));
    *way = quat_turn(quat_inv(g.p[up].r), cross(a, b));
    return to_degrees(acosf(withinf(dot(a, b), -1.f, 1.f)));
}
static void hinges(Say s, const Figure *f, Poses frames, Pose rest) {
    Mem *m = s.m;
    for (size_t j = 0; j < f->joints.n; j++) {
        const Joint *b = &f->joints.p[j];
        if (b->parent == NO_BONE || !HAS(b->name, "calf", "shin", "lowerarm", "forearm", "lower_") || HAS(b->name, "twist", "correct")) continue;
        size_t end = NO_BONE;
        for (size_t k = 0; k < f->joints.n; k++) if (f->joints.p[k].parent == j && (end == NO_BONE || rank(len(f->joints.p[k].rest.t)) >= rank(len(f->joints.p[end].rest.t)))) end = k;
        if (end == NO_BONE) continue;
        V3 axis = {0}, way;
        float most_ = 0.f;
        for (size_t i = 0; i <= frames.n; i++) { float d = bend(i < frames.n ? frames.p[i] : rest, b->parent, j, end, &way); if (!i || d > most_) { most_ = d; axis = unit(way); } }
        if (!(most_ > 12.f)) continue;
        for (size_t i = 0; i < frames.n; i++) {
            float d = bend(frames.p[i], b->parent, j, end, &way);
            if (!(d > 12.f && dot(unit(way), axis) < -0.3f)) continue;
            SAY("hinge", true, "give reach() a pole on the side the joint points to", "%s bends the wrong way, %.0f degrees at %s s", b->name, (double)d, rig_num(m, time_of(&s, i)));
            break;
        }
    }
}

/// Whether what hangs on a bone is the same to see once it is turned so: a gear by a whole number of teeth, a wheel by one of its spokes.
static bool looks_same(const Figure *f, Pose rest, size_t j, Quat turn) {
    enum { LOOKS = 3000 };
    for (size_t k = 0; k < f->joints.n; k++) if (f->joints.p[k].parent == j) return false;
    Mem own, *m = &own;
    mem_open(m);
    V3s at = {0}; Tri3s tris = {0}; Flags on = {0}; float wide = 0.f; Quat back = quat_inv(AT(rest, j).r);
    SIZED(m, on, f->mesh.at.n);
    for (size_t v = 0; v < on.n; v++) {
        float by = 0.f;
        for (int i = 0; i < HANGS && v < f->skin.n; i++) if (f->skin.p[v].c[i].bone == j) by += f->skin.p[v].c[i].by;
        on.p[v] = by > 0.99f;
        V3 p = quat_turn(back, sub(f->mesh.at.p[v], AT(rest, j).t));
        PUSH(m, at, p);
        if (on.p[v]) wide = mostf(wide, len(p));
    }
    for (size_t t = 0; t + 2 < f->mesh.corners.n; t += 3) {
        const uint32_t *v = &f->mesh.corners.p[t];
        if (AT(on, v[0]) && AT(on, v[1]) && AT(on, v[2])) PUSH(m, tris, ((Tri3){{at.p[v[0]], at.p[v[1]], at.p[v[2]]}}));
    }
    bool same = tris.n > 0;
    if (same) {
        Bvh tree = bvh_new(m, tris, 1);
        const size_t every = tris.n / LOOKS + 1; Near near;
        for (size_t i = 0; i < tris.n && same; i++) {
            const V3 *p = tris.p[i].p; float long_ = 0.f;
            for (int k = 0; k < 3; k++) long_ = mostf(long_, len(sub(p[k], p[(k + 1) % 3])));
            if (i % every && long_ < 0.3f * wide) continue;
            // Its corners alone would do for a spoke that ends in the rim: the middles of its sides too.
            for (int k = 0; k < 3 && same; k++) same = bvh_nearest(&tree, quat_turn(turn, p[k]), 0.01f * wide, &near) && bvh_nearest(&tree, quat_turn(turn, mul(add(p[k], p[(k + 1) % 3]), 0.5f)), 0.01f * wide, &near);
        }
    }
    mem_close(m);
    return same;
}

/// A link of a belt: there are eight and more of its name but for the number, and at the end of the clip each of them stands where one of them stood
/// at its beginning. A tank's track goes round so, a few links on with every loop, and nobody sees which is which.
static bool alike(const char *a, const char *b) {
    for (;; a++, b++) {
        while (*a >= '0' && *a <= '9') a++;
        while (*b >= '0' && *b <= '9') b++;
        if (*a != *b) return false;
        if (!*a) return true;
    }
}
static Flags belts(Mem *m, const Figure *f, const Clip *c) {
    size_t n = f->joints.n, last = c->frames.n - 1;
    Flags is = {0};
    ZEROES(m, is, n);
    for (size_t j = 0; j < n; j++) {
        if (AT(is, j)) continue;
        Ids all = {0};
        for (size_t k = 0; k < n; k++) if (AT(f->joints, k).parent == AT(f->joints, j).parent && alike(AT(f->joints, k).name, AT(f->joints, j).name)) PUSH(m, all, (uint32_t)k);
        // The first of them has looked at them all.
        if (all.n < 8 || AT(all, 0) != j) continue;
        size_t met = 0;
        for (size_t k = 0; k < all.n; k++) for (size_t to = 0; to < all.n; to++) if (len(sub(AT(c->frames.p[last], AT(all, k)).t, AT(c->frames.p[0], AT(all, to)).t)) < 0.005f) { met++; break; }
        if (met == all.n) for (size_t k = 0; k < all.n; k++) AT(is, AT(all, k)) = true;
    }
    return is;
}

/// What a part is made of.
static const char *piece_of(Mem *m, const Figure *f, uint32_t part) {
    const Ids *of = member_layer(&f->mesh, "part"), *mat = member_layer(&f->mesh, "mat");
    for (size_t i = 0; of && mat && i < of->n; i++) if (of->p[i] == part) return AT(*mat, i) < f->mats.n ? rig_words(m, "%s", f->mats.p[AT(*mat, i)]) : "stiff";
    return "stiff";
}
static JudgeMotion measured(Mem *m, const Figure *f, const Clip *c, NearAsk near, unsigned threads) {
    JudgeMotion o = {.clip = c->name, .fps = c->fps, .looped = c->looped, .did = c->did};
    Say s = {m, &o.findings, c->fps};
    Pose rest = rig_stands(m, f);
    Poses frames = wheres(m, f, c);
    size_t n = frames.n, faces = f->mesh.corners.n / 3;
    float scale = motion_scale(f, rest);
    if (n < 2) SAY("length", true, "give it a length", "the clip has one frame");
    for (size_t i = 0; i < c->notes.n; i++) {
        const char *q = c->notes.p[i];
        if (starts_with(q, CLEAN_POOR_LOOP)) say(&s, "loop", false, q, "look at its end in art_film");
        else if (starts_with(q, OUT_OF_STEP)) say(&s, "step", false, q, "blend two loops whose feet land in the same order, once each: a walk with a run, both cycles=1");
        else say(&s, "reach", false, q, "lean or move the body toward it, or bring the place nearer");
    }
    const Words *notes;
    if (judge_physics(c, &notes)) for (size_t i = 0; i < notes->n; i++) say(&s, "physics", false, notes->p[i], "a hand that carries keeps stiller: key the arm, or say swing=0.3");

    // ---- the feet
    // One that stays on its spot among things is judged as the game moves it past them.
    Clip world = *c;
    bool gone = clip_travelled(m, c, &world) && n;
    Height high = ground_height(m, &world.roam, stage_of(&world));
    LevelAsk level = {&high, ground_flatten};
    Treading g = motion_ground(m, f, &world, rest, gone ? wheres(m, f, &world) : frames, false, ground_level(&high) ? NULL : &level);
    g.walks |= gone;
    // A body that rolls or falls stands on nothing.
    for (size_t k = 0; k < g.feet.n; k++) for (size_t i = 0; i < g.feet.p[k].step.n; i++) if (clip_tossed(c, i) || clip_tossed(c, i + 1) || clip_borne(c, i) != BORNE_NONE || clip_borne(c, i + 1) != BORNE_NONE) g.feet.p[k].step.p[i].is = false;
    feet(s, f, c, &g, scale, &o);
    Floats moves = {0};
    joints(s, f, c, scale, &moves);
    hinges(s, f, frames, rest);
    // Pieces of a machine, a chest or a creature of stiff parts; a body with hands has its own words for what goes into it, above and in what it wears.
    bool body = false;
    for (size_t j = 0; j < f->joints.n; j++) body |= is_hand(f, j);
    ThroughOne hit;
    if (!body && judge_pierced(f, c, threads, &hit)) {
        const char *a = f->joints.p[hit.bone[0]].name, *b = f->joints.p[hit.bone[1]].name, *more = hit.pairs > 1 ? rig_words(m, ", the worst of %zu such pairs", hit.pairs) : "";
        SAY("clip", false, "turn or move it less there, or make room for it", "the %s piece on bone %s goes %.0f mm through the %s one on %s at %s s, near [%s, %s, %s]%s", piece_of(m, f, hit.a), a, (double)hit.deep * 1e3, piece_of(m, f, hit.b), b,
            rig_num(m, time_of(&s, hit.frame)), rig_num(m, rounded(hit.at.c[0], 100.f)), rig_num(m, rounded(hit.at.c[1], 100.f)), rig_num(m, rounded(hit.at.c[2], 100.f)), more);
    }

    // ---- a loop that meets
    float seam = 0.f;
    size_t seam_at = 0;
    const Flags links = n > 2 ? belts(m, f, c) : (Flags){0};
    if (n > 2) for (size_t j = 0; j < f->joints.n; j++) if (!AT(links, j)) {
        float d = turn_between(AT(c->frames.p[0], j).r, AT(c->frames.p[n - 1], j).r);
        if (d > 6.f && looks_same(f, rest, j, quat_mul(quat_inv(AT(c->frames.p[0], j).r), AT(c->frames.p[n - 1], j).r))) d = 0.f;
        if (rank(d) >= rank(seam)) { seam = d; seam_at = j; }
    }
    bool named = HAS(c->name, "walk", "run", "idle", "loop", "cycle") && !HAS(c->name, "start", "stop", "turn");
    bool bodied = false;
    for (size_t j = 0; j < f->joints.n; j++) bodied |= HAS(f->joints.p[j].name, "spine", "pelvis", "hips");
    if ((c->looped || named) && seam > 6.f) SAY("loop", c->looped, bodied ? "end it with loop()" : "a whole number of turns, or as much of one as its shape repeats by (a tooth, a spoke); what swings: end it with loop()", "its end does not meet its start: %s is %.0f degrees off", f->joints.p[seam_at].name, (double)seam);

    // ---- hands and feet inside the body, and cloth that comes apart
    Pokes pokes = {0};
    Tears tears = {0};
    if (faces && n) {
        inside(s, f, c, scale, threads);
        Pokes all = poke_all(m, f, c, threads);
        for (size_t i = 0; i < all.n; i++) {
            const Poke *p = &all.p[i];
            if (!(p->mm >= 2.f * leastf(scale, 1.f))) continue;
            PUSH(m, pokes, *p);
            SAY("poke", p->cm2 - p->edge > 3.f * scale * scale && p->mm >= 3.f, advice_room(m, advice_how(m, f, p->garment), p->garment), "%s comes through %s by %s mm at %s s, one sees %s cm2 of it, near %s at (%.2f, %.2f, %.2f)",
                p->through, p->garment, rig_num(m, p->mm), rig_num(m, p->time), rig_num(m, p->cm2), p->bone, (double)p->at.c[0], (double)p->at.c[1], (double)p->at.c[2]);
        }
        LookWorn worn;
        const TearLook look = seem_asked(seem_worn(m, f, &worn, threads) ? &worn : NULL);
        const Tears torn = tear_of(m, f, c, &look, threads);
        for (size_t i = 0; i < torn.n; i++) {
            const Tear *t = &torn.p[i];
            if (!(t->cm2 >= 1.5f * scale * scale)) continue;
            PUSH(m, tears, *t);
            // In a fist a glove folds in on itself, and what it shows between the fingers is no hole.
            static const char *const SMALL[7] = {"thumb", "index", "middle", "ring", "pinky", "hand", "ball"};
            const char *plain = moved_plain(m, t->bone);
            bool small = false;
            for (int k = 0; k < 7; k++) small |= starts_with(plain, SMALL[k]);
            SAY("torn", t->cm2 > (small ? 25.f : 6.f) * scale * scale, advice_torn(m, advice_how(m, f, t->garment), f->driven.n > 0), "%s is torn by %s mm at %s s, one sees %s cm2 of it, near %s at (%.2f, %.2f, %.2f)",
                t->garment, rig_num(m, t->mm), rig_num(m, t->time), rig_num(m, t->cm2), t->bone, (double)t->at.c[0], (double)t->at.c[1], (double)t->at.c[2]);
        }
    }
    // ---- hands, knees and the rest against the floor and what is in the clip
    RigFindings touch = touch_wrong(m, f, &world, threads);
    for (size_t i = 0; i < touch.n; i++) PUSH(m, o.findings, touch.p[i]);
    // ---- what one would see watching it: weight, life, what is held, what was asked
    Seen seen = {.f = f, .c = c, .rest = rest, .frames = frames, .walks = g.walks, .near = near, .threads = threads};
    sense_all(m, &seen, &o.findings);

    for (size_t j = 0; j < f->joints.n; j++) {
        PUSH(m, o.busiest, (JudgeBusy){f->joints.p[j].name, rounded(moves.p[j], 1.f)});
        for (size_t k = o.busiest.n - 1; k && rank(o.busiest.p[k - 1].much) < rank(o.busiest.p[k].much); k--) { JudgeBusy x = o.busiest.p[k]; o.busiest.p[k] = o.busiest.p[k - 1]; o.busiest.p[k - 1] = x; }
        if (o.busiest.n > 6) o.busiest.n = 6;
    }
    // Bones that carry much of the body and hardly turn: where a clip looks stiff.
    Ats kids = {0};
    ZEROES(m, kids, f->joints.n);
    for (size_t j = f->joints.n; j-- > 0;) if (f->joints.p[j].parent != NO_BONE) AT(kids, f->joints.p[j].parent) += kids.p[j] + 1;
    for (size_t j = 1; j < f->joints.n && o.still.n < 12; j++) if (moves.p[j] < 1.5f && kids.p[j] >= 2 && !strstr(f->joints.p[j].name, "ik")) PUSH(m, o.still, f->joints.p[j].name);
    // A leg with not a key to it while the other one walks: one that stands on it gives a little at least.
    for (size_t j = 1; j < f->joints.n; j++) {
        const char *t = judge_is_leg(f->joints.p[j].name) ? rig_twin(m, f->joints.p[j].name) : NULL;
        const size_t k = t ? rig_joint(f, t) : NO_BONE;
        if (k == NO_BONE || moves.p[j] > .05f || moves.p[k] < 25.f) continue;
        SAY("still", false, "give it keys of its own, half a round after the other's", "%s never turns while %s turns %.0f degrees a second", f->joints.p[j].name, t, (double)moves.p[k]);
        break;
    }
    for (size_t i = 0, p = 0, t = 0; i < o.findings.n; i++) {
        RigFinding *l = &o.findings.p[i];
        Words of = {0};
        if (!strcmp(l->check, "poke") && p < pokes.n) { PUSH(m, of, pokes.p[p].garment); PUSH(m, of, pokes.p[p].through); PUSH(m, of, pokes.p[p].bone); l->of = of; p++; }
        else if (!strcmp(l->check, "torn") && t < tears.n) { PUSH(m, of, tears.p[t].garment); PUSH(m, of, tears.p[t].bone); l->of = of; t++; }
    }
    RigFindings stray = harness_strays(m, f, c, frames, rest, threads);
    for (size_t i = 0; i < stray.n; i++) PUSH(m, o.findings, stray.p[i]);
    broken_sort(m, &o.findings);
    o.seconds = rounded(clip_length(c), 100.f);
    for (int k = 0; k < 3; k++) { o.travel.c[k] = rounded(g.travel.c[k], 100.f); o.goes.c[k] = rounded(c->roam.goes.c[k], 1000.f); o.has_goes |= c->roam.goes.c[k] != 0.f; }
    o.has_speed = g.walks && !gone;
    o.ground_speed = rounded(hypotf(g.way.c[0], g.way.c[1]), 100.f);
    o.has_rate = g.way.c[2] != 0.f;
    o.turn_rate = rounded(to_degrees(-g.way.c[2]), 10.f);
    float turned = motion_turned(c), went = -0.f;
    for (size_t i = 1; i < n; i++) { V3 d = sub(AT(frames.p[i], 0).t, AT(frames.p[i - 1], 0).t); went += hypotf(d.c[0], d.c[1]); }
    o.has_turns = fabsf(turned) > 1.f;
    o.root_turns = rounded(turned, 10.f);
    o.has_went = o.has_turns && len(g.travel) > 0.01f;
    o.root_went = rounded(went, 100.f);
    return o;
}
static void judged(JudgeMotion *o) { o->ok = true; for (size_t i = 0; i < o->findings.n; i++) o->ok &= !o->findings.p[i].error; }

static bool of_ends(const char *check) { return !strcmp(check, "loop") || !strcmp(check, "reach") || !strcmp(check, "expect"); }
/// What of a clip was made by hand, measured by itself: less than a few frames are nothing.
static bool part(Mem *m, const Figure *f, const Clip *c, size_t a, size_t b, NearAsk near, unsigned threads, JudgeMotion *out) {
    if (b < a + 4) return false;
    size_t n = c->frames.n, from = a < n ? a : n, to = b < n ? b : n;
    Clip own = *c;
    own.frames = (Poses){c->frames.p + from, to - from, to - from};
    own.morphs = b <= c->morphs.n ? (FloatsList){c->morphs.p + a, b - a, b - a} : (FloatsList){0};
    own.looped = false;
    own.physics = NULL;
    own.expects = (Expects){0};
    *out = measured(m, f, &own, near, threads);
    // Of less than a stride no one can tell a walk on the spot from a foot that slides.
    if (clip_length(&own) < 1.2f) { size_t k = 0; for (size_t i = 0; i < out->findings.n; i++) if (strcmp(out->findings.p[i].check, "slide")) out->findings.p[k++] = out->findings.p[i]; out->findings.n = k; }
    return true;
}
/// A clip whose poses stand still, `Clip.held`, as the film it is meant for: each pose once, so many fewer a second. `held` is then how much of one
/// of them a frame of the clip is.
static Clip film(Mem *m, const Clip *c) {
    Clip o = *c;
    const size_t each = (size_t)withinf(roundf(c->held), 2.f, 64.f), n = c->frames.n;
    o.frames = (Poses){0};
    o.morphs = (FloatsList){0};
    for (size_t i = 0; i < n; i += each) { PUSH(m, o.frames, c->frames.p[i]); if (i < c->morphs.n) PUSH(m, o.morphs, c->morphs.p[i]); }
    if ((n - 1) % each) { PUSH(m, o.frames, c->frames.p[n - 1]); if (c->morphs.n == n) PUSH(m, o.morphs, c->morphs.p[n - 1]); }
    o.fps = c->fps / (float)each;
    o.held = 1.f / (float)each;
    return o;
}
JudgeMotion judge_clip(Mem *m, const Figure *f, const Clip *c, NearAsk near, unsigned threads) {
    if (c->held > 1.f && c->frames.n) { const Clip o = film(m, c); return judge_clip(m, f, &o, near, threads); }
    JudgeMotion o, p;
    size_t n = c->frames.n;
    if (!c->physics || !c->physics->has_from || !n) { o = measured(m, f, c, near, threads); judged(&o); return o; }
    // Where bodies fall by their own weight no foot is asked to stand nor a chest to breathe: only what is before and after that is.
    float from = c->physics->from[0], to = c->physics->from[1];
    #define AT_(t) ({ size_t i_ = place((double)mostf(roundf((t) * c->fps), 0.f)); i_ < n ? i_ : n; })
    // The numbers of all of it, and the faults of what was made by hand.
    Clip still = *c;
    Pose two[2] = {c->frames.p[0], c->frames.p[0]};
    still.frames = (Poses){two, 2, 2};
    still.morphs = (FloatsList){0};
    still.physics = NULL;
    o = measured(m, f, &still, near, threads);
    size_t k = 0;
    for (size_t i = 0; i < o.findings.n; i++) if (!strcmp(o.findings.p[i].check, "reach") || !strcmp(o.findings.p[i].check, "expect")) o.findings.p[k++] = o.findings.p[i];
    o.findings.n = k;
    o.seconds = rounded(clip_length(c), 100.f);
    for (int a = 0; a < 3; a++) o.travel.c[a] = rounded(AT(c->frames.p[n - 1], 0).t.c[a] - AT(c->frames.p[0], 0).t.c[a], 100.f);
    o.busiest = (JudgeBusys){0};
    o.still = (Words){0};
    o.has_turns = o.has_went = false;
    const Words *notes;
    if (judge_physics(c, &notes)) for (size_t i = 0; i < notes->n; i++) PUSH(m, o.findings, (RigFinding){.check = "physics", .message = notes->p[i], .fix = "art_spec(\"physics\")"});
    if (part(m, f, c, 0, AT_(from) + 1, near, threads, &p)) {
        o.feet = p.feet;
        for (size_t i = 0; i < p.findings.n; i++) if (!of_ends(p.findings.p[i].check)) PUSH(m, o.findings, p.findings.p[i]);
    }
    if (to < clip_length(c) && part(m, f, c, AT_(to), n, near, threads, &p)) {
        // What was so before the blow is said once.
        size_t had = o.findings.n;
        for (size_t i = 0; i < p.findings.n; i++) {
            RigFinding l = p.findings.p[i];
            bool said = false;
            for (size_t q = 0; q < had && !said; q++) { const char *t = o.findings.p[q].message, *cut = strstr(t, " at "); said = !strncmp(l.message, t, cut ? (size_t)(cut - t) : strlen(t)); }
            if (of_ends(l.check) || said) continue;
            l.message = rig_words(m, "counted from %s s, where it gets up: %s", rig_num(m, rounded(to, 100.f)), l.message);
            PUSH(m, o.findings, l);
        }
    }
    broken_sort(m, &o.findings);
    judged(&o);
    return o;
}

// ---- where bones are
size_t judge_other_side(Mem *m, const Figure *f, size_t j) {
    const char *t = rig_twin(m, AT(f->joints, j).name);
    size_t k = t ? rig_joint(f, t) : NO_BONE;
    return k == NO_BONE ? j : k;
}
static Json number(Mem *m, float x) { return x - x == 0.f ? member_real32(m, x) : (Json){.kind = JSON_NULL}; }
static Json listed(Mem *m, Jsons l) { (void)m; return (Json){.kind = JSON_LIST, .n = l.n, .list = l.p}; }
bool judge_track(Mem *m, const Figure *f, const Clip *c, Words bones, Floats times, const Json *gaps, NearAsk near, Json *out, const char **why) {
    Pose rest = rig_stands(m, f);
    Jsons rows = {0}, said = {0};
    for (size_t i = 0; i < times.n; i++) {
        Pose p = {0};                                       // (clip_at sizes the list it is given)
        clip_at(m, c, times.p[i], &p);
        Pose g = rig_where(m, f, p);
        JsonPairs row = {0};
        member_tell(m, &row, "t", number(m, rounded(times.p[i], 1000.f)));
        for (size_t b = 0; b < bones.n; b++) {
            V3 at;
            Jsons three = {0};
            if (!member_place(m, f, g, rest, bones.p[b], near, &at, why)) return false;
            for (int k = 0; k < 3; k++) PUSH(m, three, number(m, rounded(at.c[k], 1000.f)));
            // A bone asked for twice, or one called "t", is there once, with what was last said of it.
            size_t k = 0;
            while (k < row.n && strcmp(row.p[k].key, bones.p[b])) k++;
            if (k < row.n) row.p[k].is = listed(m, three); else member_tell(m, &row, bones.p[b], listed(m, three));
        }
        PUSH(m, rows, limb_object(row));
    }
    JsonPairs o = {0};
    member_tell(m, &o, "at", listed(m, rows));
    for (uint64_t i = 0; gaps && gaps->kind == JSON_LIST && i < gaps->n; i++) {
        const Json *w = json_at(gaps, i), *name[2] = {json_get(w, "a"), json_get(w, "b")};
        const char *of[2];
        for (int k = 0; k < 2; k++) {
            if (name[k]->kind != JSON_TEXT) { *why = rig_words(m, "a contact needs %s, a bone", k ? "b" : "a"); return false; }
            of[k] = member_text(m, (Text){name[k]->text, name[k]->n});
        }
        double x;
        float from = json_f64(json_get(w, "from"), &x) ? (float)x : 0.f, to = json_f64(json_get(w, "to"), &x) ? (float)x : clip_length(c);
        float most_ = 0.f, most_at = 0.f, least_ = FLT_MAX, least_at = 0.f;
        size_t last = c->frames.n ? c->frames.n - 1 : 0, end = place((double)roundf(to * c->fps));
        for (size_t k = place((double)roundf(from * c->fps)); k <= (end < last ? end : last); k++) {
            Pose g = rig_where(m, f, AT(c->frames, k));
            V3 a, b;
            if (!member_place(m, f, g, rest, of[0], near, &a, why) || !member_place(m, f, g, rest, of[1], near, &b, why)) return false;
            float d = len(sub(a, b)), t = (float)k / c->fps;
            if (d > most_) { most_ = d; most_at = t; }
            if (d < least_) { least_ = d; least_at = t; }
        }
        JsonPairs l = {0};
        member_tell(m, &l, "a", limb_said(of[0]));
        member_tell(m, &l, "b", limb_said(of[1]));
        member_tell(m, &l, "nearest_cm", number(m, rounded(least_ * 100.f, 10.f)));
        member_tell(m, &l, "nearest_at", number(m, rounded(least_at, 100.f)));
        member_tell(m, &l, "furthest_cm", number(m, rounded(most_ * 100.f, 10.f)));
        member_tell(m, &l, "furthest_at", number(m, rounded(most_at, 100.f)));
        member_tell(m, &l, "ok", limb_flag(!json_f64(json_get(w, "within"), &x) || most_ <= (float)x));
        PUSH(m, said, limb_object(l));
    }
    if (said.n) member_tell(m, &o, "contacts", listed(m, said));
    *out = limb_object(o);
    return true;
}
