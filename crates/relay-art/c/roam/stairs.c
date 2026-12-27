#include "roam/aloft.h"

// Up and down stairs. Going up, a foot is put whole on its step and the leg straightens over it, the body bent a little into the climb; the other
// pushes off its toes and comes up and over the edge. Going down, a foot reaches for its step with the ball, the knee behind it giving slowly, and
// the body stays upright.
typedef struct {
    const Perch *s; const Doll *d;
    bool down, run, looped;
    float rise, tread, sign, edge, long_, ends[2][2], heel[2], tips_on[2], size;
    int64_t by, total, flights;
    int lead; double beat, stand, begin;
    V3 a, b; float mid;                                                     // the middles between its feet as it begins and as it ends
} Flight;
static float level(const Flight *f, int64_t n) { return f->sign * f->rise * (float)n; }
/// On the n-th step (0 the floor), the flat ankle: ahead is -y.
static V3 on_step(const Flight *f, int k, int64_t n) {
    const float near = f->edge + (float)(n - 1) * f->tread, *e = f->ends[k];
    float toe;
    if (n == f->total) toe = near + f->long_ + (f->down ? 0.10f : 0.05f) * f->size;
    else if (f->down) toe = mostf(near + f->tread + 0.03f * f->size, near + f->heel[k] - e[0] + 0.008f * f->size);
    else toe = leastf(near + f->tread - 0.025f * f->size - f->tips_on[k], near + f->long_ * 1.1f);
    return v3(doll_home(f->d, k).c[0] * (f->run ? 0.65f : 0.85f), -(toe + e[0]), level(f, n));
}
/// Down on a tread that ends behind the ball of its foot it tips over that edge, and not over a ball that is on nothing.
static bool tips_over(const Flight *f, int k, int64_t n, float *far) {
    const Doll *d = f->d;
    *far = f->edge + (float)n * f->tread + on_step(f, k, n).c[1];
    float ball = d->toes[k] == NO_BONE ? 0.6f * -f->ends[k][0] : AT(d->rest, d->legs[k][2]).t.c[1] - AT(d->rest, d->toes[k]).t.c[1];
    return f->down && n != f->total && *far < 0.02f * f->size + ball;
}
static int foot_of(const Flight *f, int64_t i) { return remi(i, 2) == 1 ? f->lead : 1 - f->lead; }
static int64_t step_of(const Flight *f, int64_t i) { return f->looped || i * f->by < f->total ? i * f->by : f->total; }
/// The one that is put beside the other goes further when it comes off the last step, and has longer for it.
static double when(const Flight *f, int64_t i) { return f->looped ? (double)i * f->beat : f->begin + ((double)(i - 1) + (f->down && i > f->flights ? 0.22 : 0.)) * f->beat; }
static Foothold tips(const Flight *f, Foothold st) {
    const bool run = f->run;
    st.strike = f->down ? (run ? 22.f : 18.f) : run ? 10.f : 2.f;
    st.push = f->down ? (run ? 46.f : 30.f) : run ? 48.f : 38.f;
    st.hang = f->down ? 12.f : 10.f;
    st.heel = f->down ? 0.52 : run ? 0.42 : 0.58;
    st.lift = (f->down ? 0.01f : run ? 0.045f : 0.034f) * f->size;
    return st;
}
/// Where the body goes by: the foot it stands on, or the middle when it stands on both.
static V3 place_of(const Flight *f, int64_t i) {
    if (!f->looped && i < 1) return v3(0.f, f->a.c[1] + f->mid, 0.f);
    if (!f->looped && i >= f->flights) return v3(0.f, f->b.c[1] + f->mid, f->b.c[2]);
    int k = foot_of(f, i);
    V3 p = on_step(f, k, step_of(f, i));
    return v3(0.f, p.c[1] - doll_home(f->d, k).c[1], p.c[2]);
}
static float side(const Flight *f, int64_t i, float much) { return SIDE_OF(foot_of(f, i)) * much * f->size * (f->run ? 0.5f : 1.f); }
/// Steps from one to another, the first and the last of a whole flight the floors it goes between.
static Mesh flight(Mem *m, int64_t from, int64_t to, bool endless, float edge, float tread, float rise, float wide, float size) {
    Mesh o = {0};
    for (int64_t n = from; n <= to; n++) {
        const float y = edge + (float)(n - 1) * tread, z = rise * (float)n;
        const float near = !endless && n == 0 ? y - 1.0f * size : y, far = !endless && n == to ? y + 1.2f * size : y + tread, low = rise > 0.f && !endless ? 0.f : z - fabsf(rise) * 2.f;
        Mesh b = roamed_block(m, v3(-wide / 2.f, -far, low), v3(wide / 2.f, -near, z));
        mesh_add(m, &o, &b);
    }
    return o;
}
static void quiet(Mem *m, Feat *p, double t) {
    for (int k = 0; k < 2; k++) { KEY(p->arm[k], t, HANGS); KEY(p->wrist[k], t, 8.f, 0.f, 14.f); }
    KEY(p->pelvis, t, 0.f, 0.f, 0.f);
    KEY(p->chest, t, 2.f, 0.f, 0.f);
    KEY(p->head, t, 3.f, 0.f, 0.f);
}
/// Where the rail is over the slope at a place along it.
static V3 rail_at(const Flight *f, float x, float y) {
    const float u = withinf((-y - f->edge) / f->tread, f->looped ? -3.40282347e+38f : 0.f, f->looped ? 3.40282347e+38f : (float)(f->total - 1)) + 1.f;
    return v3(x, y, f->sign * f->rise * (u - (f->down ? 0.5f : 0.f)) + 0.86f * f->size);
}
static void rail(const Flight *f, int k, Made *o) {
    const Perch *s = f->s;
    Mem *m = s->m;
    Feat *p = &o->part;
    const Doll *d = f->d;
    const float size = f->size, edge = f->edge, tread = f->tread, deep = tread * (float)f->by;
    // The rail goes with the edges, a hand's breadth out from the hip, as high over them as a wrist hangs.
    const float x = SIDE_OF(k) * (d->half + 0.30f * size), r0 = 0.019f * leastf(size, 1.2f);
#define LINE(y) rail_at(f, x, y)
    const float a = f->looped ? 3.f * tread - edge : -edge, b = f->looped ? -edge - 6.f * tread : -edge - (float)(f->total - 1) * tread;
    Mesh bar = roamed_bar(m, LINE(a), LINE(b), r0), more;
    // At its far end it goes on level, for the last hold.
    const float on = f->looped ? b : b - 0.5f * size;
    if (!f->looped) { more = roamed_bar(m, LINE(b), LINE(on), r0); mesh_add(m, &bar, &more); }
    for (int i = 0; i < 2; i++) { V3 q = LINE(i ? on : a); more = roamed_bar(m, v3(q.c[0], q.c[1], q.c[2] - 0.86f * size), q, r0 * 0.8f); mesh_add(m, &bar, &more); }
    // The hand has it well ahead, stays on it as the body goes by, and is moved on, once in two steps.
    const V3 ahead = v3(0.f, -1.f, 0.f), along = a - b > 1e-3f ? unit(add(LINE(b), mul(LINE(a), -1.f))) : ahead;
    Clasp flat = clasp_round(s, k, ahead, r0, LAY_OVER), slant = clasp_round(s, k, along, r0, LAY_OVER);
    if (slant.is) {
        clasp_by(&slant, p, k);
        V3 last = v3(0.f, 0.f, 0.f);
        // From the step whose foot is the other side's, so arm and leg go across.
        for (int64_t i = f->looped ? 0 : 1; i < (f->looped ? 2 : f->flights + 1); i++) {
            if (foot_of(f, i) == k) continue;
            float y = place_of(f, i).c[1] + d->mid.c[1] - (f->down ? 0.19f : 0.34f) * size - 0.25f * deep;
            // Not on the bend.
            if (!f->looped) { y = leastf(mostf(y, on + 0.10f * size), a - 0.10f * size); if (fabsf(y - b) < 0.10f * size) y = b - 0.10f * size; }
            const bool level_ = !f->looped && y < b;
            const Clasp *held = level_ && flat.is ? &flat : &slant;
            const double to = f->looped || i + 2 <= f->flights ? when(f, i) + 1.72 * f->beat : when(f, i) + 1.2 * f->beat;
            // From before the bend to after it the rail stands over the straight way there.
            if (!f->looped && p->holds[k].n) {
                Cling *h = &p->holds[k].p[p->holds[k].n - 1];
                V3 from = last, there = LINE(y), bend = LINE(b);
                if (from.c[1] > b && y < b) h->over.c[2] += mostf(bend.c[2] - from.c[2] - (there.c[2] - from.c[2]) * (from.c[1] - b) / (from.c[1] - y), 0.f) * 1.15f;
            }
            last = LINE(y);
            Cling h = cling_new(when(f, i) + 0.35 * f->beat, to, clasp_at(held, last), v3(0.22f * SIDE_OF(k), 1.f, -0.30f));
            h.bent = 1.f;
            clasp_fingers(held, &h);
            h.has_bar = true;
            h.bar = level_ ? ahead : along;
            h.bar_high = 0.12f * size;
            h.over = v3(0.f, 0.f, 0.045f * size);
            h.near = 0.48 * d->slow;
            PUSH(m, p->holds[k], h);
        }
    }
    made_thing(m, o, "rail", bar);
}
bool stairs_go(const Perch *s, const RRoam *r, Made *o, const char **why) {
    Mem *m = s->m;
    const Doll *d = s->d;
    const float size = d->size;
    // A child is given a child's stairs unless told.
    const float rise = (float)(r->high.is ? r->high.v : 0.17 * least((double)size, 1.)), tread = (float)(r->deep.is ? r->deep.v : 0.29 * least((double)size, 1.));
    Flight *f = &(Flight){.s = s, .d = d, .looped = s->looped, .rise = rise, .tread = tread, .size = size};
    for (int k = 0; k < 2; k++) {
        V3s at = sole_under(m, &d->soles[k], 9);
        float lo = 3.40282347e+38f, hi = -3.40282347e+38f;
        for (size_t i = 0; i < at.n; i++) { lo = leastf(lo, at.p[i].c[1]); hi = mostf(hi, at.p[i].c[1]); }
        f->ends[k][0] = lo;
        f->ends[k][1] = hi;
    }
    f->long_ = f->ends[0][1] - f->ends[0][0];
    // Steps too short for its feet and low for its legs a big one takes several at a time, as it does rungs.
    int64_t by = (int64_t)r->by;
    // (Of steps that would take a thousand each is too short for a foot: said below, whatever the number.)
    if (!by) { by = 1; while (by < 1000 && tread * (float)by < 0.84f * f->long_ && rise * (float)(by + 1) <= 0.30f * d->leg) by++; }
    f->by = by;
    const float up = rise * (float)by, deep = tread * (float)by;
    const bool down = f->down = r->way.n == 4 && !memcmp(r->way.p, "down", 4);
    if (up > d->leg * 0.62f) { *why = rig_words(m, "stairs(): %.2f m at a step is more than legs of %.2f m go up at once: by=1, a lower `rise`, or climb(\"mantle\", high=%.2f)", (double)up, (double)d->leg, (double)up); return false; }
    // The front of its foot goes on one, where it takes several.
    const float least_ = (by > 1 ? 0.075f : 0.12f) * size;
    if (tread < least_) { *why = rig_words(m, "stairs(): a `tread` of %.2f m holds no foot: from %.2f m, or climb(\"ladder\")", (double)tread, (double)least_); return false; }
    if (deep > d->leg * 1.15f) { *why = rig_words(m, "stairs(): %.2f m from foot to foot is too far for legs of %.2f m: by=1", (double)deep, (double)d->leg); return false; }
    // Usual: some 95 steps a minute up, 105 down; two at a time takes longer a step.
    const double usual = (double)deep / (d->slow * (down ? 0.57 : 0.63) * (by > 1 && up > 0.30f * d->leg ? 1.2 : 1.)), speed = r->speed.is ? r->speed.v : usual, beat = f->beat = (double)deep / speed;
    const double slowest = (double)deep / (1.5 * d->slow), fastest = (double)deep / (0.2 * d->slow);
    if (!(speed >= slowest && speed <= fastest)) { *why = rig_words(m, "stairs() `speed` is %.2f to %.2f m/s along steps %.2f m from foot to foot, not %.2f", slowest, fastest, (double)deep, speed); return false; }
    // Quick, there is a moment with no foot down.
    const bool run = f->run = beat < 0.4 * d->slow;
    f->stand = (run ? 0.94 : 1.24) * beat;
    f->sign = down ? -1.f : 1.f;
    f->total = s->looped ? INT64_MAX : (int64_t)(r->count > 1 ? r->count : 1);
    const float wide = (float)(r->wide.is ? r->wide.v : 1.1 * (double)size);
    // ---- where the feet go
    const Figure *body = d->f;
    float toes = 0.f;
    for (int k = 0; k < 2; k++) {
        // How far its heel goes back, all of it and not only what it stands on; and how far toes that curl reach on past that.
        const size_t j = d->legs[k][2];
        V3 at = AT(d->rest, j).t;
        float back = f->ends[k][1], front = f->ends[k][0];
        for (size_t i = 0; i < body->skin.n && i < body->mesh.at.n; i++) {
            const size_t on = body->skin.p[i].c[0].bone;
            V3 p = body->mesh.at.p[i];
            if (!(body->skin.p[i].c[0].by > 0.5f && p.c[2] < at.c[2])) continue;
            if (on == j) back = mostf(back, p.c[1] - at.c[1]);
            if (on == j || (d->toes[k] != NO_BONE && on == d->toes[k])) front = leastf(front, p.c[1] - at.c[1]);
        }
        f->heel[k] = back;
        f->tips_on[k] = f->ends[k][0] - front;
        toes = mostf(toes, -(s->feet[0][k].at.c[1] + f->ends[k][0]));
    }
    // Ahead of its toes: the first riser, or the edge it goes down over.
    f->edge = toes + (down ? 0.02f : 0.13f) * size;
    f->lead = r->hand.is && r->hand.v == 0;
    const int64_t flights = f->flights = s->looped ? 2 : (f->total + by - 1) / by;
    f->begin = s->looped ? 0. : 0.42 * d->slow + 0.5 * beat;
#define WHEN(i) when(f, i)
#define FOOT(i) foot_of(f, i)
#define PLACE(i) place_of(f, i)
    Feat *p = &o->part;
    *p = FEAT(0.);
    double end;
    if (s->looped) {
        end = 2. * beat;
        p->round = true;
        p->goes = v3(0.f, -2.f * deep, 2.f * f->sign * up);
        for (int64_t i = 0; i < 2; i++) {
            const int k = FOOT(i);
            Foothold st = foothold_new(WHEN(i), WHEN(i) + f->stand, on_step(f, k, step_of(f, i)));
            st.has_edge = tips_over(f, k, step_of(f, i), &st.edge);
            PUSH(m, p->steps[k], tips(f, st));
        }
    } else {
        // The last foot is put beside the one before it.
        const int64_t last = flights + 1;
        const int z = FOOT(flights);
        end = WHEN(last) + 0.75 * d->slow;
        V3 there = on_step(f, z, f->total), beside = s->feet[1][z].at;
        // The one behind stands clear of the steps too.
        there.c[1] -= mostf(s->feet[1][1 - z].at.c[1] - beside.c[1], 0.f);
        V3 stop[2];
        for (int k = 0; k < 2; k++) { V3 a = s->feet[1][k].at; stop[k] = v3(a.c[0], there.c[1] + a.c[1] - beside.c[1], there.c[2]); }
        for (int k = 0; k < 2; k++) {
            const int64_t first = FOOT(1) == k ? 1 : 2;
            Foothold st = foothold_new(-1., WHEN(first) - most(2. * beat - f->stand, 0.34 * d->slow), s->feet[0][k].at);
            st.yaw = s->feet[0][k].yaw;
            st = tips(f, st);
            if (first == 1) { st.push = down ? 16.f : 24.f; st.heel = 0.8; }
            PUSH(m, p->steps[k], st);
            for (int64_t i = first; i <= last; i += 2) {
                const bool ends = i >= flights;
                st = foothold_new(WHEN(i), ends ? end + 1. : WHEN(i) + f->stand, on_step(f, k, step_of(f, i)));
                if (!ends) st.has_edge = tips_over(f, k, step_of(f, i), &st.edge);
                st = tips(f, st);
                if (ends) { st.at = stop[k]; st.yaw = s->feet[1][k].yaw; st.heel = 2.; }
                if (i == last) st.strike = down ? 8.f : 0.f;
                PUSH(m, p->steps[k], st);
            }
        }
        f->a = lerp(s->feet[0][0].at, s->feet[0][1].at, 0.5f);
        f->b = lerp(stop[0], stop[1], 0.5f);
        f->mid = -(doll_home(d, 0).c[1] + doll_home(d, 1).c[1]) / 2.f;
    }
    p->seconds = end;
    // ---- the hips: over each foot in turn, and up or down between
    const float high = d->mid.c[2] * (run ? 0.965f : 0.985f);
#define HIPS(t, at_, z, x) do { V3 q_ = (at_); KEY(p->hips, t, x, d->mid.c[1] + q_.c[1], q_.c[2] + (z)); } while (0)
    if (!s->looped) { HIPS(0., PLACE(0), d->mid.c[2] * 0.988f, 0.f); HIPS(WHEN(1) - 0.42 * d->slow, PLACE(0), d->mid.c[2] * 0.982f, -side(f, 1, 0.055f)); }
    const int64_t i0 = s->looped ? 0 : 1, i1 = s->looped ? 2 : flights + 1;
    for (int64_t i = i0; i < i1; i++) {
        V3 a = PLACE(i - 1), b = PLACE(i), c = s->looped || i < flights ? PLACE(i + 1) : b;
        const bool done = !s->looped && i == flights;
        const double t = WHEN(i);
        if (down) {
            // Straight behind the foot that takes the weight, and lower as that knee gives.
            HIPS(t, lerp(a, b, 0.52f), b.c[2] - lerp(a, b, 0.52f).c[2] + high * 1.004f, side(f, i, -0.004f));
            HIPS(t + 0.5 * beat, lerp(b, c, 0.10f), b.c[2] - lerp(b, c, 0.10f).c[2] + high - (done ? 0.012f * size : 0.40f * up), side(f, i, 0.028f));
        } else {
            // Up on the new leg first, then on over it with little more.
            HIPS(t, lerp(a, b, 0.42f), a.c[2] - lerp(a, b, 0.42f).c[2] + high - 0.12f * up, side(f, i, 0.004f));
            HIPS(t + 0.5 * beat, lerp(b, c, 0.02f), b.c[2] - lerp(b, c, 0.02f).c[2] + high - (done ? 0.10f : 0.32f) * up, side(f, i, 0.030f));
        }
    }
    if (!s->looped) { HIPS(WHEN(flights + 1), PLACE(flights), d->mid.c[2] * 0.984f, side(f, flights + 1, 0.012f)); HIPS(end - 0.2 * d->slow, PLACE(flights), d->mid.c[2] * 0.988f, 0.f); }
    // ---- the trunk, the head and the arms
    const float steep = to_degrees(atanf(up / deep)), lean = down ? (run ? 5.f : 1.f) : 3.f + 0.24f * steep + (run ? 7.f : 0.f), look = down ? 26.f : 12.f;
    if (!s->looped) { quiet(m, p, 0.); KEY(p->head, 0.3 * d->slow, look + 5.f, 0.f, 0.f); KEY(p->pelvis, f->begin - 0.5 * beat, lean * 0.2f, 0.f, SIDE_OF(FOOT(1)) * 2.f); }
    for (int64_t i = i0; i < i1; i++) {
        const int k = FOOT(i);
        const float g = SIDE_OF(k), h = !s->looped && i == flights ? 0.5f : 1.f;
        const double t = WHEN(i);
        // The hip of the foot that lands is ahead and, going up, high; the other drops, or is hitched up to clear the step.
        KEY(p->pelvis, t + 0.04 * beat, lean * 0.45f * h, -g * 5.f * h, -g * (down ? -2.f : 3.f));
        KEY(p->pelvis, t + 0.54 * beat, lean * 0.42f * h, 0.f, g * (down ? 2.5f : 3.f) * h);
        KEY(p->chest, t + 0.08 * beat, (lean * 0.8f + 2.f) * h, g * 9.f * h, g * 1.5f);
        KEY(p->chest, t + 0.58 * beat, (lean * 0.5f + 2.f) * h, 0.f, -g * 2.f);
        KEY(p->head, t + 0.3 * beat, look * (h < 1.f ? 0.4f : 1.f), 0.f, 0.f);
        // As a foot lands the other side's hand is furthest ahead; the elbow is bent more there.
        for (int a = 0; a < 2; a++) {
            const bool front = a != k, full = s->full[a];
            // The one by a rail comes off it to this side of it.
            const float open = (r->hand.is && r->hand.v == (size_t)a ? 4.f : down ? 14.f : 9.f) + (full ? 13.f : 0.f);
            // A blade is kept clear of the knee that comes up.
            const float ahead = (run ? 58.f : down ? 13.f : 24.f) * (full ? 0.4f : 1.f), behind = (run ? -40.f : down ? -13.f : -16.f) * (full ? 0.7f : 1.f);
            KEY(p->arm[a], t + (run ? 0.02 : 0.10) * beat, (front ? ahead : behind) * h, open + (front ? -2.f : 3.f), run ? (front ? 0.62f : 0.76f) : front ? 0.88f : 0.94f, run ? 24.f : 10.f);
            KEY(p->wrist[a], t + (run ? 0.10 : 0.22) * beat, front ? 12.f : 4.f, 0.f, 14.f);
        }
    }
    if (!s->looped) quiet(m, p, end - 0.22 * d->slow);
    // ---- what it goes on
    member_tell(m, &o->did, "stairs", limb_said(down ? "down" : "up"));
    member_tell(m, &o->did, "rise", member_real32(m, rise));
    member_tell(m, &o->did, "tread", member_real32(m, tread));
    member_tell(m, &o->did, "steps", member_whole(m, (uint64_t)(s->looped ? 2 * by : f->total)));
    member_tell(m, &o->did, "by", member_whole(m, (uint64_t)by));
    member_tell(m, &o->did, "a_foot_every_s", member_real(m, made_cents(beat)));
    Mesh mesh = flight(m, s->looped ? -by : down ? 0 : 1, s->looped ? 2 * by + 1 : f->total, s->looped, f->edge, tread, f->sign * rise, wide, size);
    Stage stage = {.floored = !s->looped && !down, .floor = 0.f};
    stage_put(m, &stage, "stairs", &mesh, false);
    Land ground;
    if (!ground_scene(m, &stage, (RTexts){0}, (NearAsk){0}, &ground, why)) return false;
    airborne_cleared(m, p, d, &ground);
    made_thing(m, o, "stairs", mesh);
    if (r->hand.is) rail(f, r->hand.v ? 1 : 0, o);
    // The game's root goes evenly up the slope of it.
    if (s->looped) PUSH(m, p->root, (Key){.ease = EASE_SMOOTH});
    else for (int64_t i = 0; i <= flights + 1; i++) { V3 at = i == 0 ? PLACE(0) : i > flights ? PLACE(flights) : lerp(PLACE(i - 1), PLACE(i), 0.5f); KEYV(p->root, i == 0 ? 0.12 : WHEN(i), at.c); }
    // All it goes on is the stairs: there is no other floor to be under.
    if (s->looped || down) o->floor = FLOOR_NONE;
    o->roam.under = UNDER_SCENE;
    if (!s->looped) { o->roam.has_stands = true; o->roam.stands = level(f, f->total); }
    if (down) { o->roam.has_pit = true; o->roam.pit = f->edge; }
    return true;
}
