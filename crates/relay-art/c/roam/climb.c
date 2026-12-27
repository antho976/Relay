#include "roam/aloft.h"

// Up a ladder and off it at the top, up a rope hand over hand, up a cliff by what sticks out of it, over a low wall at a run. Down is the same the
// other way round. The C of roam/ladder.rs, rope.rs, cliff.rs and vault.rs.
#define SAID2(x) ((double)(x))
static bool is(Text a, const char *b) { size_t n = strlen(b); return a.n == n && !memcmp(a.p, b, n); }
static const char *up_or_down(const RRoam *r) { return is(r->way, "down") ? "down" : "up"; }
static int64_t whole64(double x) { return x != x ? 0 : x >= 9.2233720368547758e18 ? INT64_MAX : x <= -9.2233720368547758e18 ? INT64_MIN : (int64_t)x; }
static inline bool in(double x, double a, double b) { return x >= a && x <= b; }
static Trs still_at(V3 at) { return (Trs){at, STILL, {{1.f, 1.f, 1.f}}}; }
/// How high its shoulders are over the middle of its hips.
static float shoulders(const Doll *d) { float o = 0.f; for (int k = 0; k < 2; k++) if (d->has_arm[k]) o = mostf(o, AT(d->rest, d->arms[k][0]).t.c[2]); return o - d->mid.c[2]; }

// ---- a ladder
/// Which way an elbow goes that pulls or pushes on something ahead.
V3 climb_elbow(int k) { return v3(0.55f * SIDE_OF(k), 0.75f, -0.38f); }
typedef struct { const Perch *s; float gap, plane, thick; int64_t rungs, over; Clasp grips[2], palms[2]; } Ladder;
static float level(const Ladder *l, int64_t n) { return (float)n * l->gap; }
static Cling rung_hand(const Ladder *l, int k, int64_t n, double from, double to) {
    const Doll *d = l->s->d;
    const float size = d->size, x = SIDE_OF(k) * 0.125f * size;
    const bool looped = l->s->looped;
    // On the top itself, over the edge.
    const Clasp *flat = l->palms[k].is && !looped && n >= l->rungs ? &l->palms[k] : NULL;
    Trs at = flat ? clasp_at(flat, v3(x * 1.35f, l->plane - 0.105f * size, level(l, l->rungs))) : l->grips[k].is ? clasp_at(&l->grips[k], v3(x, l->plane, level(l, n))) : still_at(v3(x, l->plane + 0.05f * size, level(l, n)));
    Cling h = cling_new(from, to, at, climb_elbow(k));
    h.bent = 1.f;
    if (flat) clasp_fingers(flat, &h);
    // Out of its swing it comes round the rail with room for its fingers.
    h.over = looped || n > l->over + 2 ? v3(0.f, 0.07f * size, 0.f) : v3(0.f, 0.12f * size, 0.05f * size);
    h.past = (!looped && n + 2 >= l->rungs ? 0.09f : 0.012f) * size;
    h.near = 0.42 * d->slow;
    h.has_come = true;
    h.come = v3(-0.04f * SIDE_OF(k) * size, 0.28f * size, 0.10f * size);
    return h;
}
static Cling rung_sole(const Ladder *l, int k, int64_t n, double from, double to) {
    const float size = l->s->d->size, g = SIDE_OF(k);
    const bool top = !l->s->looped && n + 2 >= l->rungs;
    // Which way a knee goes on a ladder: out past the rail.
    Cling h = cling_new(from, to, clasp_ball(l->s, k, v3(g * 0.115f * size, l->plane, level(l, n) + l->thick), -4.f, 9.f), top ? v3(1.2f * g, -0.55f, 0.1f) : v3(0.70f * g, -0.70f, 0.1f));
    h.over = v3(0.03f * g * size, 0.15f * size, 0.f);
    h.past = (top ? 0.12f : 0.06f) * size;
    return h;
}
/// The right foot and the left hand first.
static int foot_of(int64_t j) { return remi(j, 2) == 0; }
static void rung(Mem *m, Mesh *to, float y, float z, float wide, float r) { Mesh b = roamed_bar(m, v3(-wide, y, z), v3(wide, y, z), r); mesh_add(m, to, &b); }
static void rails(Mem *m, Mesh *to, float y, float wide, float r, float from, float end) {
    for (int i = 0; i < 2; i++) { V3 at = v3((i ? 1.f : -1.f) * (wide + r), y, 0.f); Mesh b = roamed_bar(m, add(at, v3(0.f, 0.f, from)), add(at, v3(0.f, 0.f, end)), r * 1.25f); mesh_add(m, to, &b); }
}
typedef struct { double t; float z, y, x; } Hips1;
LIST(Hips1, Hips1s);
static void trunk(Mem *m, Feat *p, double beat, double t, int64_t j, float f) {
    // Its weight on the foot that pushes, the shoulder of the hand that goes up lifted and turned to go with it.
    const float g = SIDE_OF(foot_of(j));
    KEY(p->pelvis, t, 5.f * f, g * 6.f * f, g * 5.f * f);
    KEY(p->chest, t + 0.08 * beat, 3.f + 2.f * f, -g * 11.f * f, -g * 5.f * f);
    KEY(p->head, t + 0.1 * beat, -20.f * f, -g * 5.f * f, 0.f);
    for (int k = 0; k < 2; k++) if (k != foot_of(j)) KEY(p->shoulder[k], t + 0.05 * beat, 13.f * f, 6.f * f); else KEY(p->shoulder[k], t + 0.05 * beat, 3.f * f, 3.f * f);
}
bool climb_ladder(const Perch *s, const RRoam *r, Made *o, const char **why) {
    static const struct { double u; float z; } PUSHED[3] = {{0.05, -0.80f}, {0.42, -0.50f}, {0.85, 0.00f}};
    Mem *m = s->m;
    const Doll *d = s->d;
    const float size = d->size, space = (float)(r->high.is ? r->high.v : 0.30 * (double)size);
    // As many rungs a step as suit its legs.
    int64_t by = whole64((double)roundf(0.30f * size / space)), legs = whole64((double)(0.387f * d->leg / space));
    if (legs < by) by = legs;
    if (by < 1) by = 1;
    const float gap = space * (float)by;
    if (gap < 0.225f * size) { *why = rig_words(m, "climb(\"ladder\"): rungs %.2f m apart are too close for its feet: `rung` from %.2f to %.2f, or half that, two at a time", SAID2(space), SAID2(0.225f * size), SAID2(0.387f * d->leg)); return false; }
    if (gap > 0.387f * d->leg) { *why = rig_words(m, "climb(\"ladder\"): rungs %.2f m apart are too far for legs of %.2f m: `rung` up to %.2f", SAID2(space), SAID2(d->leg), SAID2(0.387f * d->leg)); return false; }
    const int64_t rungs = (int64_t)(r->count > 1 ? r->count : 1) / by;
    const double beat = r->speed.is ? (double)gap / r->speed.v : 0.72 * d->slow;
    if (!in(beat, 0.28 * d->slow, 2.5 * d->slow)) { *why = rig_words(m, "climb(\"ladder\") `speed` is %.2f to %.2f m/s for this body", (double)gap / (2.5 * d->slow), (double)gap / (0.28 * d->slow)); return false; }
    // The rungs are so far ahead of its hips.
    const float thick = 0.016f * leastf(size, 1.3f), far = 0.43f * size, plane = d->mid.c[1] - far, wide = 0.21f * size;
    // How much further up a hand goes than the foot across from it, in steps of the feet.
    const int64_t over = whole64((double)roundf(1.30f * size / gap)), top = rungs * by;
    // Lower, and its hands would be over the top of it from the floor.
    if (!s->looped && space * (float)top <= 1.98f * size) {
        *why = rig_words(m, "climb(\"ladder\"): %u rungs %.2f m apart are %.2f m, which this body reaches over: %lld rungs or more, or climb(\"mantle\", high=%.2f)", r->count, SAID2(space), SAID2(space * (float)top), (long long)(whole64((double)ceilf(1.98f * size / gap)) * by), SAID2(space * (float)top));
        return false;
    }
    Ladder l = {.s = s, .gap = gap, .plane = plane, .thick = thick, .rungs = rungs, .over = over};
    for (int k = 0; k < 2; k++) { l.grips[k] = clasp_round(s, k, XWAY, thick, LAY_AWAY); l.palms[k] = clasp_flat(s, k, 20.f); }
#define LEVEL(n) level(&l, n)
    const double hold = 0.62 * beat, lift = 0.66 * beat;
    // Hips over the rung a foot has just come to, along the hips' own way up.
    const float stretched = d->leg * 0.965f + sole_clear(&d->soles[0], 0., 0.) - 0.012f * size, low = stretched - 1.30f * gap;
    Feat *p = &o->part;
    *p = FEAT(0.);
    p->calm = 0.07 * d->slow;
#define SAY(name, t, j) made_event(m, &o->events, name, t, d, j)
#define HANDS(k) (d->has_arm[k] ? d->arms[k][2] : 0)
    Hips1s hips = {0};
    Mesh stage = {0};
    double end;
    if (s->looped) {
        end = 2. * beat;
        p->round = true;
        p->goes = v3(0.f, 0.f, 2.f * gap);
        for (int64_t j = 0; j < 2; j++) {
            const int a = foot_of(j), h = 1 - a;
            const double t = (double)j * beat;
            // Beside where a beat begins it leaves, and it has hold again by its end.
            PUSH(m, p->holds[h], rung_hand(&l, h, j + 1 + over, t + hold, t + 2. * beat));
            PUSH(m, p->holds[2 + a], rung_sole(&l, a, j + 1, t + 0.12 * beat + lift, t + 2.12 * beat));
            SAY("grab", t + hold, HANDS(h));
            SAY("footstep", t + 0.12 * beat + lift, d->legs[a][2]);
            trunk(m, p, beat, t + 0.42 * beat, j, 1.f);
            // Pushed up as the new foot takes the weight, and slower as the limbs change.
            for (int i = 0; i < 3; i++) PUSH(m, hips, (Hips1){t + PUSHED[i].u * beat, LEVEL(j + 1) + low + PUSHED[i].z * gap + 0.02f * gap, 0.f, -SIDE_OF(a) * (PUSHED[i].u < 0.5 ? 0.03f : 0.012f) * size});
        }
        made_borne(m, o, 0., end, BORNE_HANDS);
        PUSH(m, p->root, (Key){.ease = EASE_SMOOTH});
        for (int64_t n = -2 * by; n <= (over + 4) * by; n++) rung(m, &stage, plane, (float)n * space, wide, thick);
        rails(m, &stage, plane, wide, thick, -2.5f * space, (float)((over + 4) * by) * space + 0.5f * space);
    } else {
        // Hands first, one after the other, on rungs over its head; then the feet.
        const double begin = 0.95 * d->slow;
#define T0(j) (begin + (double)(j) * beat)
        for (int k = 0; k < 2; k++) {
            double from = (k == 0 ? 0.50 : 0.80) * d->slow;
            for (int64_t n = k == 0 ? over + 1 : over + 2, j = (k == 1) + 2;; n += 2, j += 2) {
                const bool is_top = n >= rungs;
                // On the top it stays until the foot beside it has the weight.
                PUSH(m, p->holds[k], rung_hand(&l, k, n, from, is_top ? T0(rungs - 1) + 0.98 * beat : T0(j)));
                SAY("grab", from, HANDS(k));
                if (is_top) break;
                from = T0(j) + hold;
            }
        }
        const float after = d->mid.c[1] - plane + 0.20f * size;
        const double last = T0(rungs) + 0.55 * beat + lift;
        end = last + 0.75 * d->slow;
        for (int a = 0; a < 2; a++) {
            // Off the floor with the heel first, up rung by rung, and onto the top. The last one stays behind until the leg on top has pushed the
            // body up.
#define LEAVE(j) (T0(j) + ((j) == rungs ? 0.55 : 0.12) * beat)
            const int64_t j0 = a == 0;
            Foothold first = foothold_new(0., 1., s->feet[0][a].at);
            first.yaw = s->feet[0][a].yaw;
            Cling h = cling_new(-1., LEAVE(j0), foothold_flat(&first, d, a), v3(0.25f * SIDE_OF(a), -1.f, 0.f));
            h.over = v3(0.f, 0.10f * size, 0.f);
            h.past = 0.06f * size;
            PUSH(m, p->holds[2 + a], h);
            for (int64_t j = j0;; j += 2) {
                const int64_t n = j + 1;
                if (n >= rungs) {
                    V3 x = s->feet[1][a].at;
                    Foothold there = foothold_new(0., 1., v3(x.c[0], x.c[1] - after, LEVEL(rungs)));
                    there.yaw = s->feet[1][a].yaw;
                    PUSH(m, p->holds[2 + a], cling_new(LEAVE(j) + lift, end + 1., foothold_flat(&there, d, a), v3(0.2f * SIDE_OF(a), -1.f, 0.f)));
                    SAY("footstep", LEAVE(j) + lift, d->legs[a][2]);
                    break;
                }
                PUSH(m, p->holds[2 + a], rung_sole(&l, a, n, LEAVE(j) + lift, LEAVE(j + 2)));
                SAY("footstep", LEAVE(j) + lift, d->legs[a][2]);
            }
        }
        // ---- the way of the hips
        const float stand = d->mid.c[2] * 0.985f, z = LEVEL(rungs);
        PUSH(m, hips, (Hips1){0., stand, 0.f, 0.f});
        PUSH(m, hips, (Hips1){0.55 * d->slow, stand, 0.02f * size, 0.f});
        PUSH(m, hips, (Hips1){begin, stand * 0.995f, 0.01f * size, 0.035f * size});
        for (int64_t j = 0; j < rungs; j++)
            for (int i = 0; i < 3; i++) {
                const float h = mostf(LEVEL(j + 1) + low + (PUSHED[i].z + 0.02f) * gap, stand);
                // Past the edge it comes in over it.
                const float in_ = clamp01f((h - z + 0.10f * size) / (0.42f * size));
                if (j + 1 == rungs && PUSHED[i].u > 0.8) break;
                PUSH(m, hips, (Hips1){T0(j) + PUSHED[i].u * beat, h, -in_ * 0.16f * size, -SIDE_OF(foot_of(j)) * (PUSHED[i].u < 0.5 ? 0.03f : 0.012f) * size});
            }
        const float g = SIDE_OF(foot_of(rungs - 1));
        PUSH(m, hips, (Hips1){T0(rungs - 1) + 0.95 * beat, z + 0.52f * d->leg, -0.34f * after, g * 0.05f * size});
        PUSH(m, hips, (Hips1){T0(rungs) + 0.50 * beat, z + 0.70f * d->leg, -0.60f * after, g * 0.065f * size});
        PUSH(m, hips, (Hips1){T0(rungs) + 1.00 * beat, z + 0.955f * stand, -0.90f * after, g * 0.05f * size});
        PUSH(m, hips, (Hips1){last + 0.15 * d->slow, z + 0.985f * stand, -after - 0.012f * size, 0.01f * size});
        PUSH(m, hips, (Hips1){end - 0.1 * d->slow, z + stand, -after, 0.f});
        // ---- the trunk
        ledge_quiet(m, p, 0.);
        KEY(p->head, 0.25 * d->slow, -22.f, 0.f, 0.f);
        KEY(p->chest, 0.45 * d->slow, -2.f, -8.f, 3.f);
        KEY(p->shoulder[0], 0.45 * d->slow, 12.f, 8.f);
        for (int64_t j = 0; j < rungs - 1; j++) {
            const float bent = clamp01f((LEVEL(j + 1) + low - z + 0.35f * size) / (0.5f * size));
            const double t = T0(j) + 0.42 * beat;
            if (bent <= 0.f) { trunk(m, p, beat, t, j, j == 0 ? 0.7f : 1.f); continue; }
            // It bends in over the edge, and looks where it will go.
            const float n = SIDE_OF(foot_of(j));
            KEY(p->pelvis, t, 5.f + 24.f * bent, n * 5.f, n * 4.f);
            KEY(p->chest, t + 0.08 * beat, 5.f + 20.f * bent, -n * 5.f, -n * 3.f);
            KEY(p->head, t, -20.f + 32.f * bent, 0.f, 0.f);
            for (int k = 0; k < 2; k++) KEY(p->shoulder[k], t, 6.f * bent, 8.f * bent);
        }
        const double t = T0(rungs - 1);
        KEY(p->pelvis, t + 0.45 * beat, 40.f, -g * 6.f, g * 8.f);
        KEY(p->chest, t + 0.45 * beat, 26.f, 0.f, -g * 5.f);
        KEY(p->head, t + 0.45 * beat, 18.f, 0.f, 0.f);
        KEY(p->pelvis, t + 1.30 * beat, 36.f, 0.f, g * 3.f);
        KEY(p->chest, t + 1.35 * beat, 20.f, 0.f, 0.f);
        KEY(p->pelvis, t + 1.95 * beat, 10.f, g * 4.f, 0.f);
        KEY(p->chest, t + 2.05 * beat, 9.f, 0.f, 0.f);
        KEY(p->head, t + 1.7 * beat, 6.f, 0.f, 0.f);
        for (int k = 0; k < 2; k++) { KEY(p->shoulder[k], t + 0.8 * beat, 8.f, 6.f); KEY(p->arm[k], t + 1.3 * beat, 40.f, 12.f, 0.86f, 14.f); KEY(p->arm[k], t + 1.95 * beat, 26.f, 12.f, 0.9f, 12.f); }
        ledge_quiet(m, p, end - 0.15 * d->slow);
        made_borne(m, o, T0(0) + 0.1 * beat, T0(rungs) + 0.6 * beat, BORNE_HANDS);
        // The game's root: up with it, then onto the top.
        KEY(p->root, begin, 0.f, 0.f, 0.f);
        KEY(p->root, T0(rungs - 1), 0.f, 0.f, LEVEL(rungs - 1) - 0.2f * size);
        KEY(p->root, T0(rungs) + 0.3 * beat, 0.f, -after * 0.9f, z);
        KEY(p->root, end, 0.f, -after, z);
        KEY(p->root, 0., 0.f, 0.f, 0.f);
        for (int64_t n = 1; n < top; n++) rung(m, &stage, plane, (float)n * space, wide, thick);
        rails(m, &stage, plane, wide, thick, 0.f, z);
    }
    p->seconds = end;
    for (size_t i = 0; i < hips.n; i++) KEY(p->hips, hips.p[i].t, hips.p[i].x, d->mid.c[1] + hips.p[i].y, hips.p[i].z);
    for (int k = 0; k < 2; k++) clasp_by(&l.grips[k], p, k);
    member_tell(m, &o->did, "ladder", limb_said(up_or_down(r)));
    member_tell(m, &o->did, "rung", member_real32(m, space));
    member_tell(m, &o->did, "rungs", member_whole(m, (uint64_t)(s->looped ? 2 * by : top)));
    member_tell(m, &o->did, "a_step_every_s", member_real(m, made_cents(beat)));
    made_thing(m, o, "ladder", stage);
    if (s->looped) o->floor = FLOOR_NONE;
    else {
        const float z = LEVEL(rungs);
        made_thing(m, o, "top", roamed_block(m, v3(-0.8f * size, plane - 1.6f * size, z - 0.16f * size), v3(0.8f * size, plane - thick * 1.3f, z)));
        o->roam.has_stands = true;
        o->roam.stands = z;
    }
    o->roam.under = UNDER_SCENE;
    return true;
}

// ---- a rope
bool climb_rope(const Perch *s, const RRoam *r, Made *o, const char **why) {
    Mem *m = s->m;
    const Doll *d = s->d;
    const float size = d->size;
    if (!s->looped) { *why = "climb(\"rope\") goes round and round: clip(…, loop=True), and travel=True for the root to go with it"; return false; }
    const float gap = 0.36f * d->leg;
    const double beat = r->speed.is ? (double)gap / r->speed.v : 1.55 * d->slow;
    if (!in(beat, 0.8 * d->slow, 5. * d->slow)) { *why = rig_words(m, "climb(\"rope\") `speed` is %.2f to %.2f m/s for this body", (double)gap / (5. * d->slow), (double)gap / (0.8 * d->slow)); return false; }
    // The rope hangs so far ahead of its hips, close to the chest.
    const float thick = 0.017f * leastf(size, 1.4f), plane = d->mid.c[1] - 0.215f * size;
    Clasp grips[2];
    for (int k = 0; k < 2; k++) grips[k] = clasp_round(s, k, ZWAY, 1.2f * thick, LAY_UP);
    // Where the hips are over the floor of the clip as it hangs with its knees drawn up; and its upper hand as it hangs: the arm all but straight.
    const float low = d->leg * 1.35f, over = shoulders(d) + 0.89f * d->arm;
    Feat *p = &o->part;
    *p = FEAT(beat);
    p->round = true;
    p->goes = v3(0.f, 0.f, gap);
    p->calm = 0.05 * d->slow;
    // One hand goes as the legs begin to push, the other as they end; the upper one of a loop is the lower of the next.
    const float hung = low + over, between = 0.12f * size, drawn = low - 0.60f * d->leg;
    static const double HAND[2][2] = {{0.27, 1.05}, {0.47, 1.26}};
    for (int k = 0; k < 2; k++) {
        const float g = SIDE_OF(k), z = k ? hung + gap - between : hung + gap;
        Trs at = grips[k].is ? clasp_at(&grips[k], v3(0.f, plane, z)) : still_at(v3(0.03f * g * size, plane + 0.03f * size, z));
        Cling h = cling_new(HAND[k][0] * beat, HAND[k][1] * beat, at, v3(0.80f * g, 0.45f, -0.55f));
        h.bent = 1.f;
        h.over = v3(0.05f * g * size, 0.10f * size, 0.f);
        h.near = 0.3 * beat;
        PUSH(m, p->holds[k], h);
        SAY("grab", HAND[k][0] * beat, made_hand(d, k));
    }
    // The feet let go as it hangs again, and shut on it higher up: a foot on either side of it, the soles shut on it, toes ahead and down.
    for (int k = 0; k < 2; k++) {
        const float g = SIDE_OF(k);
        Quat q = quat_norm(quat_mul(turn_by(ZWAY, 16.f * g), quat_mul(turn_by(YWAY, 26.f * g), turn_by(XWAY, 34.f))));
        V3 sole = v3(0.f, -0.07f * size, -sole_clear(&d->soles[k], 0., 0.) * 0.8f);
        V3 at = sub(v3(0.035f * g * size, plane + (k == 0 ? 0.025f : -0.025f) * size, drawn + gap), quat_turn(q, sole));
        Cling h = cling_new((0.93 + 0.02 * (double)k) * beat, (1.55 + 0.02 * (double)k) * beat, (Trs){at, q, {{1.f, 1.f, 1.f}}}, v3(0.75f * g, -0.72f, 0.12f));
        h.over = v3(0.05f * g * size, 0.09f * size, 0.f);
        PUSH(m, p->holds[2 + k], h);
    }
    SAY("footstep", 0.93 * beat, d->legs[0][2]);
    // Quick off the feet, slower as the arms take over, and a little down as it hangs.
    static const struct { double x; float up, back, side; } HIPS[6] = {{0.02, 0.f, 0.035f, 0.f}, {0.16, 0.36f, 0.01f, 0.012f}, {0.34, 0.80f, -0.005f, 0.014f}, {0.50, 1.03f, 0.f, -0.010f}, {0.64, 1.0f, 0.03f, -0.008f}, {0.84, 0.975f, 0.05f, 0.f}};
    for (int i = 0; i < 6; i++) KEY(p->hips, HIPS[i].x * beat, HIPS[i].side * size, d->mid.c[1] + HIPS[i].back * size, low + HIPS[i].up * gap);
    KEYS(p->pelvis, 3, {0.04 * beat, {16.f, 0.f, 0.f}}, {0.40 * beat, {0.f, 5.f, -4.f}}, {0.62 * beat, {3.f, -4.f, 3.f}}, {0.86 * beat, {20.f, 0.f, 0.f}});
    KEYS(p->chest, 3, {0.04 * beat, {8.f, 0.f, 0.f}}, {0.24 * beat, {2.f, -12.f, 8.f}}, {0.46 * beat, {2.f, 12.f, -8.f}}, {0.66 * beat, {-3.f, 2.f, 0.f}}, {0.88 * beat, {10.f, 0.f, 0.f}});
    KEYS(p->head, 3, {0.06 * beat, {-26.f, 0.f, 0.f}}, {0.40 * beat, {-34.f, 0.f, 0.f}}, {0.74 * beat, {6.f, 0.f, 0.f}}, {0.90 * beat, {-6.f, 0.f, 0.f}});
    for (int k = 0; k < 2; k++) KEYS(p->shoulder[k], 2, {0.10 * beat, {7.f, 2.f}}, {(k == 0 ? 0.26 : 0.46) * beat, {15.f, 6.f}}, {0.80 * beat, {13.f, 0.f}});
    for (int k = 0; k < 2; k++) clasp_by(&grips[k], p, k);
    PUSH(m, p->root, (Key){.ease = EASE_SMOOTH});
    member_tell(m, &o->did, "rope", limb_said(up_or_down(r)));
    member_tell(m, &o->did, "m_a_pull", member_real32(m, roundf(gap * 100.f) / 100.f));
    member_tell(m, &o->did, "a_pull_s", member_real(m, made_cents(beat)));
    made_thing(m, o, "rope", roamed_bar(m, v3(0.f, plane, low - 1.9f * d->leg), v3(0.f, plane, hung + 3.f * gap + 0.8f * size), thick));
    o->floor = FLOOR_NONE;
    o->roam.under = UNDER_SCENE;
    made_borne(m, o, 0., beat, BORNE_HANDS);
    return true;
}

// ---- a cliff: three limbs hold while the fourth goes to the next, no two of them alike
bool climb_cliff(const Perch *s, const RRoam *r, Made *o, const char **why) {
    Mem *m = s->m;
    const Doll *d = s->d;
    const float size = d->size;
    if (!s->looped) { *why = "climb(\"cliff\") goes round and round: clip(…, loop=True), and travel=True for the root to go with it. Onto the top of it: climb(\"pull_up\")"; return false; }
    const float gap = 0.30f * d->leg;
    // Eight moves a loop: a foot, the hand across from it, the other foot, the other hand, and again.
    const double beat = r->speed.is ? (double)gap / 4. / r->speed.v : 0.62 * d->slow;
    if (!in(beat, 0.3 * d->slow, 2.5 * d->slow)) { *why = rig_words(m, "climb(\"cliff\") `speed` is %.2f to %.2f m/s for this body", (double)gap / (10. * d->slow), (double)gap / (1.2 * d->slow)); return false; }
    // The face, and how far what it holds sticks out of it.
    const float plane = d->mid.c[1] - 0.36f * size, deep = 0.072f * size, front = plane + deep;
    Clasp hooks[2];
    for (int k = 0; k < 2; k++) hooks[k] = clasp_hooked(s, k);
    const float over = shoulders(d) + 0.70f * d->arm, under = 0.62f * d->leg, low = d->leg * 1.2f;
#define UP(j) (low + (float)(j) * gap * 0.5f)
    Chance dice = chance_new(0xC11F + (uint64_t)r->count);
    Feat *p = &o->part;
    *p = FEAT(8. * beat);
    p->round = true;
    p->goes = v3(0.f, 0.f, 2.f * gap);
    p->calm = 0.06 * d->slow;
    Mesh stage = {0};
    for (int j = 0; j < 4; j++) {
        // Pushed by this foot, taken by the hand across from it.
        const int foot = j % 2 == 0, hand = 1 - foot;
        const double t = 2. * (double)j * beat;
        const float far0 = chance_within(&dice, 0.02f, 0.10f), far1 = chance_within(&dice, -0.03f, 0.09f), high0 = chance_within(&dice, -0.018f, 0.022f), high1 = chance_within(&dice, -0.03f, 0.03f);
        const float g = SIDE_OF(foot), h_ = SIDE_OF(hand), x[2] = {g * (0.11f + far0) * size, h_ * (0.17f + far1) * size};
        const float z[2] = {UP(j) - under + high0 * size, UP(j + 1) + over + high1 * size}, w[2] = {0.055f, 0.065f}, tall[2] = {0.05f, 0.045f};
        for (int i = 0; i < 2; i++)
            for (int n = -2; n <= 3; n++) {
                const float at = z[i] + (float)n * 2.f * gap;
                Mesh lump = roamed_block(m, v3(x[i] - w[i] * size, plane - 0.01f, at - tall[i] * size), v3(x[i] + w[i] * size, front, at));
                mesh_add(m, &stage, &lump);
            }
        Cling h = cling_new(t + 0.78 * beat, t + 4.08 * beat, clasp_ball(s, foot, v3(x[0], front + 0.006f * size, z[0]), -5.f, 16.f), v3(0.85f * g, -0.52f, 0.1f));
        h.over = v3(0.02f * g * size, 0.13f * size, 0.f);
        h.past = 0.055f * size;
        PUSH(m, p->holds[2 + foot], h);
        Trs at = hooks[hand].is ? clasp_at(&hooks[hand], v3(x[1], front, z[1])) : still_at(v3(x[1], front + 0.03f * size, z[1] - 0.06f * size));
        h = cling_new(t + 1.74 * beat, t + 5.18 * beat, at, climb_elbow(hand));
        h.bent = 1.f;
        h.over = v3(0.02f * h_ * size, 0.09f * size, 0.f);
        h.past = 0.05f * size;
        h.near = 0.4 * beat;
        clasp_fingers(&hooks[hand], &h);
        PUSH(m, p->holds[hand], h);
        SAY("footstep", t + 0.78 * beat, d->legs[foot][2]);
        SAY("grab", t + 1.74 * beat, made_hand(d, hand));
        // The weight goes off the foot that is to be moved, then over it, and up.
        static const struct { double u; float z, back, to; } HIPS[4] = {{0.10, 0.f, 0.030f, -0.40f}, {0.62, 0.05f, 0.040f, -0.36f}, {1.10, 0.16f, 0.012f, 0.30f}, {1.62, 0.96f, -0.012f, 0.42f}};
        for (int i = 0; i < 4; i++) KEY(p->hips, t + HIPS[i].u * beat, x[0] * HIPS[i].to, d->mid.c[1] + HIPS[i].back * size, UP(j) + HIPS[i].z * gap * 0.5f);
        KEY(p->pelvis, t + 0.50 * beat, 6.f, g * 5.f, g * 7.f);
        KEY(p->pelvis, t + 1.55 * beat, -2.f, g * 11.f, -g * 6.f);
        KEY(p->chest, t + 0.45 * beat, 9.f, g * 9.f, g * 3.f);
        KEY(p->chest, t + 1.60 * beat, -3.f, g * 7.f, g * 9.f);
        KEY(p->head, t + 0.18 * beat, 34.f, -g * 20.f, 0.f);
        KEY(p->head, t + 0.62 * beat, 28.f, -g * 17.f, 0.f);
        KEY(p->head, t + 1.16 * beat, -30.f, g * 15.f, -g * 4.f);
        KEY(p->head, t + 1.66 * beat, -24.f, g * 15.f, -g * 3.f);
        KEY(p->shoulder[hand], t + 0.55 * beat, 4.f, 4.f);
        KEY(p->shoulder[hand], t + 1.62 * beat, 17.f, 5.f);
        KEY(p->shoulder[foot], t + 1.30 * beat, 3.f, 6.f);
    }
    for (int k = 0; k < 2; k++) clasp_by(&hooks[k], p, k);
    PUSH(m, p->root, (Key){.ease = EASE_SMOOTH});
    Mesh face = roamed_block(m, v3(-0.9f * size, plane - 0.25f * size, low - 2.2f * d->leg), v3(0.9f * size, plane, low + over + 5.f * gap));
    mesh_add(m, &stage, &face);
    member_tell(m, &o->did, "cliff", limb_said(up_or_down(r)));
    member_tell(m, &o->did, "m_a_loop", member_real32(m, roundf(200.f * gap) / 100.f));
    member_tell(m, &o->did, "a_move_s", member_real(m, made_cents(beat)));
    made_thing(m, o, "cliff", stage);
    o->floor = FLOOR_NONE;
    o->roam.under = UNDER_SCENE;
    made_borne(m, o, 0., 8. * beat, BORNE_HANDS);
    return true;
}

// ---- over a low wall at a run, from the moment the left foot lands to the next time it does: a short step, a long one off the right foot, the right
// hand on top as the hips go by beside it, both legs thrown past on the other side
bool climb_vault(const Perch *s, const RRoam *r, Made *o, const char **why) {
    Mem *m = s->m;
    const Doll *d = s->d;
    const float size = d->size, k = sqrtf(size);
    const double w = d->slow;
    if (s->looped) { *why = "climb(\"vault\") is done once: clip(…) without loop=True"; return false; }
    const float high = (float)(r->high.is ? r->high.v : 0.95 * (double)size), deep = (float)(r->deep.is ? r->deep.v : 0.24 * (double)size), speed = (float)(r->speed.is ? r->speed.v : 3.6 * sqrt((double)size));
    if (!(high >= 0.55f * size && high <= 1.25f * size)) { *why = rig_words(m, "climb(\"vault\") goes over %.2f to %.2f m, not %.2f: higher is climb(\"mantle\"), lower a jump", SAID2(0.55f * size), SAID2(1.25f * size), SAID2(high)); return false; }
    if (deep > 0.7f * size) { *why = rig_words(m, "climb(\"vault\"): %.2f m is too deep to go over at once, up to %.2f: climb(\"mantle\")", SAID2(deep), SAID2(0.7f * size)); return false; }
    if (!(speed >= 2.85f * k && speed <= 6.f * k)) { *why = rig_words(m, "climb(\"vault\") `speed` is %.1f to %.1f m/s: it is run at", SAID2(2.85f * k), SAID2(6.f * k)); return false; }
    const float stand = d->mid.c[2] * 0.985f, G = (float)FELL;
    // ---- when
    const double second = 0.25 * w, off = 0.46 * w;
    const float z0 = stand + 0.03f * size, z1 = stand * 0.955f, apex = mostf(high + 0.40f * size, z0 + 0.05f * size);
    const double up = sqrt((double)(2.f * G * (apex - z0))), rise = up / FELL, fall = sqrt((double)(2.f * (apex - z1) / G)), end = off + rise + fall, mid = off + rise;
#define Y(t) (d->mid.c[1] - speed * (float)(t))
    const float wall = Y(mid) - 0.19f * size, ahead = 0.27f * size;
    Feat *p = &o->part;
    *p = FEAT(end);
    p->calm = 0.05 * w;
    p->over = true;
    // ---- the feet. The right one comes from its last push far behind.
    const struct { int k; double from, to; } RUNS[4] = {{0, 0., 0.17 * w}, {0, end, end + 0.2 * w}, {1, second - 0.56 * w, second - 0.37 * w}, {1, second, off}};
    for (int i = 0; i < 4; i++) {
        const int a = RUNS[i].k;
        Foothold f = foothold_new(RUNS[i].from, RUNS[i].to, v3(SIDE_OF(a) * d->half * 0.55f, Y(RUNS[i].from) - ahead - d->mid.c[1] + doll_home(d, a).c[1] + 0.02f * size, 0.f));
        f.strike = 8.f;
        f.push = 48.f;
        f.hang = 10.f;
        f.heel = 0.4;
        f.lift = 0.10f * size;
        if (i == 0) { f.has_free = true; f.free = 0.2 * w; }
        if (i == 3) { f.push = 54.f; f.heel = 0.5; f.has_free = true; f.free = 0.15 * w; f.strike = -6.f; }
        PUSH(m, p->steps[a], f);
    }
    // ---- the hips: lower into the long step, then thrown
    const struct { double t; float z; } LOW[4] = {{0., 0.955f}, {0.09 * w, 0.925f}, {0.205 * w, 0.955f}, {0.33 * w, 0.905f}};
    for (int i = 0; i < 4; i++) KEY(p->hips, LOW[i].t, 0.f, Y(LOW[i].t), stand * LOW[i].z);
    ledge_thrown(m, p, off, end - off, v3(0.f, Y(off), z0), v3(0.f, Y(end), z1), up);
    for (size_t i = p->hips.n - 9; i < p->hips.n; i++) {
        // To the side of the hand and back.
        float x = (float)((AT(p->hips, i).t - off) / (end - off));
        AT(p->hips, i).c[0] = 0.10f * size * sinf(PIf * x);
    }
    // ---- the hand
    const V3 at = v3(-0.17f * size, wall, high);
    const double on = mid - 0.13 * w, gone = mid + 0.10 * w;
    Clasp f = clasp_flat(s, 1, 25.f);
    Cling h = cling_new(on, gone, f.is ? clasp_at(&f, at) : still_at(at), v3(-0.8f, 0.6f, 0.1f));
    h.near = (f.is ? 0.22 : 0.16) * w;
    if (f.is) { h.bent = 1.f; h.over = v3(0.f, 0.03f * size, 0.10f * size); clasp_fingers(&f, &h); }
    PUSH(m, p->holds[1], h);
    // ---- the legs, thrown to the left over it, the left one first
#define U(x) (off + (x) * (end - off))
    KEYS(p->leg[0], 5, {0.20 * w, {-22.f, 4.f, 4.f, 60.f, 30.f}}, {0.36 * w, {48.f, 18.f, 8.f, 108.f, 10.f}}, {U(0.01), {102.f, 38.f, 12.f, 80.f, 8.f}}, {U(0.13), {114.f, 48.f, 12.f, 20.f, 12.f}}, {U(0.38), {102.f, 48.f, 10.f, 24.f, 14.f}}, {U(0.68), {66.f, 26.f, 4.f, 40.f, 6.f}}, {end, {30.f, 5.f, 4.f, 22.f, 0.f}});
    KEYS(p->leg[1], 5, {off, {-24.f, 4.f, 4.f, 20.f, 36.f}}, {U(0.20), {14.f, -14.f, 4.f, 124.f, 24.f}}, {U(0.42), {93.f, -26.f, 6.f, 118.f, 14.f}}, {U(0.80), {76.f, -18.f, 6.f, 116.f, 20.f}}, {U(0.92), {30.f, 0.f, 4.f, 98.f, 24.f}}, {end, {-2.f, 3.f, 4.f, 78.f, 24.f}});
    // ---- the trunk goes over the hand
    KEYS(p->pelvis, 3, {0., {7.f, -6.f, 2.f}}, {0.12 * w, {8.f, 2.f, -3.f}}, {0.27 * w, {2.f, 8.f, 2.f}}, {off, {6.f, -4.f, -12.f}}, {U(0.45), {20.f, -14.f, -42.f}}, {U(0.80), {16.f, -8.f, -16.f}}, {end, {8.f, -6.f, 0.f}});
    KEYS(p->chest, 3, {0., {7.f, 12.f, 0.f}}, {0.27 * w, {5.f, -13.f, 0.f}}, {off, {10.f, -8.f, -6.f}}, {U(0.42), {18.f, -10.f, -12.f}}, {U(0.8), {10.f, 12.f, 0.f}}, {end, {7.f, 12.f, 0.f}});
    KEYS(p->head, 3, {0., {8.f, 0.f, 0.f}}, {0.28 * w, {22.f, 0.f, 0.f}}, {U(0.4), {16.f, 0.f, -14.f}}, {U(0.8), {12.f, 0.f, 0.f}}, {end, {6.f, 0.f, 0.f}});
    // The right arm reaches for the top, pushes past the hip and swings through; the left keeps the balance.
    KEYS(p->arm[1], 4, {0., {46.f, 8.f, 0.62f, 22.f}}, {0.23 * w, {-22.f, 14.f, 0.74f, 24.f}}, {on - 0.03 * w, {56.f, 14.f, 0.76f, 26.f}}, {gone + 0.12 * w, {-26.f, 20.f, 0.90f, 20.f}}, {end, {40.f, 8.f, 0.66f, 22.f}});
    KEYS(p->arm[0], 4, {0., {-46.f, 14.f, 0.76f, 24.f}}, {0.25 * w, {50.f, 8.f, 0.62f, 22.f}}, {off, {70.f, 26.f, 0.70f, 26.f}}, {U(0.45), {58.f, 58.f, 0.80f, 24.f}}, {U(0.78), {4.f, 40.f, 0.80f, 24.f}}, {end, {-42.f, 16.f, 0.76f, 24.f}});
    // Its palm is turned down on the way.
    KEYS(p->wrist[1], 3, {0.25 * w, {6.f, 0.f, 14.f}}, {on - 0.12 * w, {-34.f, 0.f, -50.f}}, {gone + 0.12 * w, {10.f, 0.f, -10.f}}, {end, {6.f, 0.f, 14.f}});
    KEYS(p->shoulder[1], 2, {off, {0.f, 0.f}}, {mid - 0.05 * w, {10.f, 6.f}}, {end, {0.f, 0.f}});
    PUSH(m, p->root, (Key){.ease = EASE_LINEAR});
    PUSH(m, p->root, (Key){.t = end, .ease = EASE_LINEAR, .c = {0.f, Y(end) - d->mid.c[1], 0.f}});
    SAY("footstep", 0., d->legs[0][2]);
    SAY("footstep", second, d->legs[1][2]);
    SAY("jump", off, NO_BONE);
    SAY("footstep", end, d->legs[0][2]);
    if (d->has_arm[1]) SAY("grab", on, d->arms[1][2]);
    const float wide = r->wide.is ? (float)r->wide.v : 2.2f * size;
    member_tell(m, &o->did, "climb", limb_said("vault"));
    member_tell(m, &o->did, "high", member_real32(m, high));
    member_tell(m, &o->did, "speed", member_real32(m, speed));
    member_tell(m, &o->did, "hand_at_s", member_real(m, made_cents(on)));
    member_tell(m, &o->did, "lands_at_s", member_real(m, made_cents(end)));
    made_thing(m, o, "wall", roamed_block(m, v3(-wide / 2.f, wall - deep / 2.f, 0.f), v3(wide / 2.f, wall + deep / 2.f, high)));
    o->roam.under = UNDER_SCENE;
    made_borne(m, o, off, end, BORNE_AIR);
    return true;
}
