#include <float.h>
#include <stdlib.h>
#include "mesh/winding.h"
#include "motion/move.h"

// ---- weight
/// Each joint's share of the body's weight, by the area of skin on it, and where its middle is in the joint's own space.
typedef struct { float by; V3 at; } Weight;
LIST(Weight, Weights);
static V3 corner_at(const Mesh *m, size_t t, size_t k) { return AT(m->at, AT(m->corners, AT(m->from, t) + k)); }
/// How thick what is of each material is, all told: what it holds inside by its surface. A man is some centimetres, a cape under two
/// millimetres: square metres of silk, and next to no weight.
static Floats thickness(Mem *m, const Figure *f) {
    const Ids *mat = member_layer(&f->mesh, "mat");
    Floats out = {0};
    if (!mat) return out;
    // From a place in it, so that what is open somewhere comes out nearly right.
    typedef struct { float holds, area; bool is; V3 from; } Sum;
    LIST(Sum, Sums);
    Sums sum = {0};
    SIZED(m, sum, f->mats.n);
    FILL(sum, (Sum){0});
    for (size_t t = 0; t < mat->n; t++) {
        if (mat->p[t] >= sum.n) continue;
        Sum *s = &sum.p[mat->p[t]];
        V3 a = corner_at(&f->mesh, t, 0), b = corner_at(&f->mesh, t, 1), c = corner_at(&f->mesh, t, 2);
        if (!s->is) { s->is = true; s->from = a; }
        s->holds += dot(sub(a, s->from), cross(sub(b, s->from), sub(c, s->from))) / 6.f;
        s->area += len(face_way(&f->mesh, t));
    }
    // What is open for the most part (a card, a skin with nothing in it) says nothing of itself.
    for (size_t i = 0; i < sum.n; i++) PUSH(m, out, sum.p[i].area > 0.f && sum.p[i].holds > 0.f ? 2.f * sum.p[i].holds / sum.p[i].area : 1.f);
    return out;
}
/// A figure with no skin weighs the same at every joint.
static Weights masses(Mem *m, const Figure *f, Pose rest) {
    Weights o = {0};
    size_t faces = faces_of(&f->mesh);
    if (!faces || f->skin.n != f->mesh.at.n) { for (size_t j = 0; j < rest.n; j++) PUSH(m, o, (Weight){1.f, v3(0.f, 0.f, 0.f)}); return o; }
    SIZED(m, o, f->joints.n);
    FILL(o, (Weight){0});
    // Cloth and thin plate are none of it, a finger is.
    Floats thick = thickness(m, f);
    float scale = motion_scale(f, rest);
    const Ids *mat = member_layer(&f->mesh, "mat"), *named = member_layer(&f->mesh, "named");
    for (size_t t = 0; t < faces; t++) {
        // A wing is most of a bird's surface and none of its weight, also once all of it is painted as one.
        if (named && AT(*named, t) < f->named.n && !strcmp(f->named.p[named->p[t]], "Feather")) continue;
        float a = len(face_way(&f->mesh, t)) / 3.f * (mat && AT(*mat, t) < thick.n ? clamp01f((thick.p[mat->p[t]] / scale - 0.003f) / 0.007f) : 1.f);
        for (size_t k = f->mesh.from.p[t]; k < f->mesh.from.p[t + 1]; k++) {
            uint32_t v = AT(f->mesh.corners, k);
            Weight *w = &AT(o, AT(f->skin, v).c[0].bone);
            w->by += a;
            for (int i = 0; i < 3; i++) w->at.c[i] += a * AT(f->mesh.at, v).c[i];
        }
    }
    for (size_t j = 0; j < o.n; j++) {
        Weight *w = &o.p[j];
        V3 at = AT(rest, j).t;
        if (w->by > 0.f) for (int i = 0; i < 3; i++) at.c[i] = w->at.c[i] / w->by;
        Xf x = trs_xf(&rest.p[j]);
        x = trs_invert(&x);
        w->at = xf_point(&x, at);
    }
    return o;
}
float sense_weight(Mem *mem, const Figure *f, Pose rest, size_t joint) {
    (void)mem;
    Mem own, *m = &own;
    mem_open(m);
    Weights w = masses(m, f, rest);
    float some = -0.f, all = -0.f;
    for (size_t j = 0; j < w.n; j++) { all += w.p[j].by; if (rig_under(f, j, joint)) some += w.p[j].by; }
    mem_close(m);
    return some / mostf(all, 1e-9f);
}
static V3 centre(Weights w, Pose g) {
    float all = 0.f;
    V3 p = v3(0.f, 0.f, 0.f);
    for (size_t j = 0; j < w.n && j < g.n; j++) {
        V3 q = trs_point(&g.p[j], w.p[j].at);
        all += w.p[j].by;
        for (int i = 0; i < 3; i++) p.c[i] += w.p[j].by * q.c[i];
    }
    for (int i = 0; i < 3; i++) p.c[i] = p.c[i] / mostf(all, 1e-12f);
    return p;
}

static int by_two(const void *a, const void *b) {
    const float *p = a, *q = b;
    int32_t x = rank(p[0]), y = rank(q[0]);
    if (x == y) { x = rank(p[1]); y = rank(q[1]); }
    return (x > y) - (x < y);
}
static float side_of(V2 o, V2 a, V2 b) { return (a.c[0] - o.c[0]) * (b.c[1] - o.c[1]) - (a.c[1] - o.c[1]) * (b.c[0] - o.c[0]); }
/// How far a point lies outside the smallest shape round `pts` on the floor, and which way; 0 inside. `pts` are put in order.
static Leant outside(Mem *m, V2s pts, V2 p) {
    // The hull, by Andrew's monotone chain.
    if (pts.n) qsort(pts.p, pts.n, sizeof *pts.p, by_two);
    size_t kept = 0;
    for (size_t i = 0; i < pts.n; i++) if (!kept || !(fabsf(pts.p[i].c[0] - pts.p[kept - 1].c[0]) < 1e-5f && fabsf(pts.p[i].c[1] - pts.p[kept - 1].c[1]) < 1e-5f)) pts.p[kept++] = pts.p[i];
    pts.n = kept;
    V2s hull = {0};
    for (int pass = 0; pass < 2; pass++) {
        size_t start = hull.n;
        for (size_t i = 0; i < pts.n; i++) {
            V2 q = pts.p[pass ? pts.n - 1 - i : i];
            while (hull.n >= start + 2 && side_of(hull.p[hull.n - 2], hull.p[hull.n - 1], q) <= 0.f) hull.n--;
            PUSH(m, hull, q);
        }
        if (hull.n) hull.n--;
    }
    if (!hull.n) hull = pts;
    bool inside = hull.n >= 3;
    for (size_t i = 0; i < hull.n && inside; i++) inside = side_of(hull.p[i], hull.p[(i + 1) % hull.n], p) >= 0.f;
    if (inside) return (Leant){.is = true};
    // The nearest point of its edges (or of the one point or line it is).
    Leant best = {.is = true, .far = FLT_MAX};
    for (size_t i = 0; i < hull.n; i++) {
        V2 a = hull.p[i], b = hull.p[(i + 1) % hull.n];
        float ab[2] = {b.c[0] - a.c[0], b.c[1] - a.c[1]}, l = ab[0] * ab[0] + ab[1] * ab[1], t = l > 0.f ? clamp01f(((p.c[0] - a.c[0]) * ab[0] + (p.c[1] - a.c[1]) * ab[1]) / l) : 0.f;
        float d[2] = {p.c[0] - (a.c[0] + ab[0] * t), p.c[1] - (a.c[1] + ab[1] * t)}, far = hypotf(d[0], d[1]);
        if (far < best.far) best = (Leant){true, far, {far > 0.f ? d[0] / far : 0.f, far > 0.f ? d[1] / far : 0.f}};
    }
    return best;
}
static void add_to(Mem *m, V2s *to, V2s more) { for (size_t i = 0; i < more.n; i++) PUSH(m, *to, more.p[i]); }
/// How far the body's middle is past what carries it, frame by frame, and which way; none where that says nothing: in the air, borne by
/// something, or on one foot of two.
static Leants past(Mem *mem, const Seen *s, V3s middle) {
    const Figure *f = s->f;
    const Clip *c = s->c;
    Mem own, *m = &own;
    mem_open(m);
    Leants out = {0};
    Words plain = moved_plains(m, f);
    Ats legs = motion_feet(m, f);
    float scale = motion_scale(s->f, s->rest), near = 0.02f * mostf(scale, 0.5f), floor_ = FLT_MAX;
    Height level = ground_height(m, &c->roam, stage_of(c));
    LIST(OnBones, Soles);
    Soles soles = {0};
    for (size_t i = 0; i < legs.n; i++) {
        OnBones one = motion_soles(m, f, legs.p[i], s->rest, 0.012f, 40);
        for (size_t k = 0; k < one.n; k++) floor_ = leastf(floor_, trs_point(&AT(s->rest, one.p[k].bone), one.p[k].at).c[2]);
        PUSH(m, soles, one);
    }
    floor_ = leastf(floor_, 0.f);
    // Knees, hands or a seat that carry it do so as feet do.
    V2Lists more = touch_carriers(m, f, c, near, s->threads);
    // And the trunk of whoever lies on it, a beast or one who crawls on its belly: no hand or knee need be down for that.
    OnBones trunk = {0}, belly = {0};
    for (size_t i = 0; i < f->skin.n && i < f->mesh.at.n; i++) { size_t j = f->skin.p[i].c[0].bone; const char *n = AT(plain, j); if (!strcmp(n, "pelvis") || starts_with(n, "spine")) PUSH(m, trunk, (OnBone){j, f->mesh.at.p[i]}); }
    // Of one that carries a saddle only the lower half: what lies on its back has more points than the belly, and is not what it lies on.
    const size_t seat = member_find(plain, "saddle");
    if (seat != NO_BONE && seat < s->rest.n) {
        float low = FLT_MAX; size_t kept = 0;
        for (size_t i = 0; i < trunk.n; i++) low = leastf(low, trunk.p[i].at.c[2]);
        for (size_t i = 0; i < trunk.n; i++) if (trunk.p[i].at.c[2] < 0.7f * low + 0.3f * AT(s->rest, seat).t.c[2]) trunk.p[kept++] = trunk.p[i];
        trunk.n = kept;
    }
    for (size_t i = 0, step = trunk.n / 400 ? trunk.n / 400 : 1; i < trunk.n; i += step) { OnBone o = trunk.p[i]; Xf x = trs_xf(&AT(s->rest, o.bone)); x = trs_invert(&x); o.at = xf_point(&x, o.at); PUSH(m, belly, o); }
    // One that lies along the floor is held by it a hand's breadth up too, as it hitches itself on: it has nowhere to fall.
    size_t a = member_find(plain, "pelvis"), b = member_find(plain, "upperarm_l"), soon = place((double)roundf(0.12f * sqrtf(mostf(scale, 1.f)) * c->fps));
    if (b == NO_BONE) b = member_find(plain, "spine_05");
    for (size_t i = 0; i < s->frames.n && i < middle.n; i++) {
        Pose g = s->frames.p[i];
        Leant o = {0};
        if (clip_tossed(c, i) || clip_leans(c, i) || clip_borne(c, i) != BORNE_NONE) { PUSH(mem, out, o); continue; }
        V2 at = {{middle.p[i].c[0], middle.p[i].c[1]}};
        V2s down = {0}, lies = {0};
        bool all = true;
        for (size_t k = 0; k < soles.n; k++) {
            size_t had = down.n;
            for (size_t q = 0; q < soles.p[k].n; q++) { V3 p = trs_point(&AT(g, soles.p[k].p[q].bone), soles.p[k].p[q].at); if (ground_flatten(&level, p).c[2] < floor_ + near) PUSH(m, down, (V2){{p.c[0], p.c[1]}}); }
            all &= down.n > had;
        }
        float reach = 2.f;
        if (a != NO_BONE && b != NO_BONE) { V3 v = sub(AT(g, b).t, AT(g, a).t); if (fabsf(v.c[2]) < 0.5f * len(v)) reach = 5.f; }
        if (i < more.n) add_to(m, &lies, more.p[i]);
        for (size_t q = 0; q < belly.n; q++) { V3 p = trs_point(&AT(g, belly.p[q].bone), belly.p[q].at); if (ground_flatten(&level, p).c[2] < floor_ + reach * near) PUSH(m, lies, (V2){{p.c[0], p.c[1]}}); }
        if (lies.n) {
            // A body lets itself fall the last of the way onto a hand or a knee: what is down in a moment has it already.
            add_to(m, &down, lies);
            if (more.n) add_to(m, &down, more.p[i + soon < more.n ? i + soon : more.n - 1]);
            o = outside(m, down, at);
        // Only with every foot down: on one, a body that steps is meant to be falling to the next.
        } else if (all) o = outside(m, down, at);
        PUSH(mem, out, o);
    }
    mem_close(m);
    return out;
}
static V3s middles(Mem *m, const Figure *f, Pose rest, Poses frames) { Weights w = masses(m, f, rest); V3s o = {0}; for (size_t i = 0; i < frames.n; i++) PUSH(m, o, centre(w, frames.p[i])); return o; }
/// The same of a clip that is being made.
Leants sense_leans(Mem *mem, const Figure *f, const Clip *c, Pose rest, unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    Seen s = {.f = f, .c = c, .rest = rest, .threads = threads};
    for (size_t i = 0; i < c->frames.n; i++) PUSH(m, s.frames, rig_where(m, f, c->frames.p[i]));
    Leants o = past(mem, &s, middles(m, f, rest, s.frames));
    mem_close(m);
    return o;
}

typedef struct { Mem *m, *to; const Seen *s; const Figure *f; const Clip *c; V3s middle; float scale; RigFindings *out; } Sensing;
static const char *time_of(const Sensing *o, size_t i) { return rig_num(o->m, seen_time(o->s, i)); }
/// Its weight over what holds it up: where the body's middle falls on the floor against the soles on it, held for a while. A walk or a run is
/// left out: its weight is meant to fall.
static void balance(const Sensing *o) {
    if (o->s->walks || !motion_feet(o->m, o->f).n) return;
    float scale = o->scale, line = 0.06f * scale;
    Leants off = past(o->m, o->s, o->middle);
    // The longest run of frames past the line, and the worst in it. What is large falls as slowly as it moves.
    size_t hold = place((double)ceilf(0.3f * sqrtf(mostf(scale, 1.f)) * o->c->fps)), run = 0;
    struct { bool is; size_t from, to; float w, way[2]; } best = {0};
    for (size_t i = 0; i < off.n; i++) {
        run = off.p[i].is && off.p[i].far > line ? run + 1 : 0;
        if (!(run >= (hold ? hold : 1) || (run > 0 && o->s->frames.n <= hold))) continue;
        size_t from = i + 1 - run, at = from;
        float w = 0.f;
        for (size_t k = from; k <= i; k++) if (off.p[k].is && off.p[k].far > w) { w = off.p[k].far; at = k; }
        // The same run goes on, or a worse one is found.
        if (best.is && best.from != from && !(w > best.w)) continue;
        if (best.is && best.from == from) w = mostf(w, best.w);
        best.is = true;
        best.from = from;
        best.to = i;
        best.w = w;
        for (int k = 0; k < 2; k++) best.way[k] = off.p[at].is ? off.p[at].way[k] : 0.f;
    }
    if (!best.is) return;
    // A figure faces -Y.
    const char *side = fabsf(best.way[1]) >= fabsf(best.way[0]) ? (best.way[1] < 0.f ? "in front of" : "behind") : best.way[0] > 0.f ? "to the +x side of" : "to the -x side of";
    gaze_say(o->to, o->out, "balance", best.w > 0.15f * scale, rig_words(o->to, "its weight is %.0f cm %s its feet from %s to %s s: it would fall", (double)(best.w * 100.f), side, time_of(o, best.from), time_of(o, best.to)), "move the hips over the feet, or put a foot out under the weight");
}
/// The fastest a hand or a foot goes, and whether the body's middle went its way just before: a blow with the weight still behind it reads as weak.
static void blow(const Sensing *o) {
    const Figure *f = o->f;
    const Clip *c = o->c;
    Poses g = o->s->frames;
    if (o->s->walks || g.n < 4) return;
    // An act that knows when it hits is asked of that alone.
    bool knows = c->events.n || c->tossed.n;
    size_t hips = 0, bone = NO_BONE, when = 0;
    while (hips < f->joints.n && !LIMB_HAS(f->joints.p[hips].name, "pelvis", "hips")) hips++;
    float fast = 0.f;
    V3 goes = v3(0.f, 0.f, 0.f);
    for (size_t j = 0; j < f->joints.n; j++) {
        const char *n = f->joints.p[j].name;
        size_t up = f->joints.p[j].parent;
        if (!LIMB_HAS(n, "hand", "foot", "fist") || LIMB_HAS(n, "ik", "twist", "socket", "attach", "finger", "toe") || up == NO_BONE || LIMB_HAS(f->joints.p[up].name, "hand", "foot")) continue;
        for (size_t i = 1; i < g.n; i++) {
            bool hit = !knows;
            for (size_t k = 0; k < c->events.n && !hit; k++) { const Event *e = &c->events.p[k]; hit = (!strcmp(e->name, "hit") || !strcmp(e->name, "release")) && fabsf(e->t - seen_time(o->s, i)) < 0.15f; }
            if (!hit) continue;
            V3 d = sub(AT(g.p[i], j).t, AT(g.p[i - 1], j).t);
            float v = len(d) * c->fps;
            // A blow goes out from the body; a wave goes across it.
            bool out = hips == f->joints.n || dot(d, unit(sub(AT(g.p[i], j).t, AT(g.p[i], hips).t))) > 0.7f * len(d);
            if (out && (bone == NO_BONE || v > fast)) { bone = j; when = i; fast = v; goes = d; }
        }
    }
    if (bone == NO_BONE || !(fast > 6.f * o->scale)) return;
    size_t back = place((double)roundf(0.25f * c->fps)), from;
    if (!back) back = 1;
    from = when > back ? when - back : 0;
    V3 way = unit(v3(goes.c[0], goes.c[1], 0.f));
    if (len(way) < 0.5f) return;
    // The hips carry the weight: the arm that strikes moves the body's middle with it, so that says little.
    V3 a = hips == f->joints.n ? AT(o->middle, from) : AT(g.p[from], hips).t, b = hips == f->joints.n ? AT(o->middle, when) : AT(g.p[when], hips).t;
    float moved = dot(sub(b, a), way);
    if (moved < 0.02f * o->scale)
        gaze_say(o->to, o->out, "weight", false, rig_words(o->to, "%s strikes at %.1f m/s at %s s with the weight still: the hips move %.1f cm its way in the %.2f s before", f->joints.p[bone].name, (double)fast, time_of(o, when), (double)(moved * 100.f), (double)((float)back / c->fps)),
            "shift the hips, or step, toward the blow just before it lands");
}

// ---- life
/// A body that never moves, and a spine that holds still while the rest goes: what makes a clip look stiff when every number else is fine.
static void lifeless(const Sensing *o) {
    const Clip *c = o->c;
    const Figure *f = o->f;
    size_t n = c->frames.n, spine = 0;
    if ((float)n < 0.5f * c->fps) return;
    float secs = mostf(clip_length(c), 1e-3f), most_ = 0.f, still = 0.f;
    bool all = true;
    for (size_t j = 0; j < f->joints.n; j++) {
        float rate = -0.f;
        for (size_t i = 1; i < n; i++) rate += quat_degrees(quat_mul(quat_inv(AT(c->frames.p[i - 1], j).r), AT(c->frames.p[i], j).r));
        rate = rate / secs;
        most_ = mostf(most_, rate);
        const char *name = f->joints.p[j].name;
        if (!LIMB_HAS(name, "spine", "chest", "neck", "head") || LIMB_HAS(name, "twist", "ik")) continue;
        spine++;
        all &= rate < 4.f;
        still = mostf(still, rate);
    }
    float moved = len(sub(AT(o->s->frames.p[n - 1], 0).t, AT(o->s->frames.p[0], 0).t));
    // A door or a crane has no body that breathes.
    if (spine && most_ < 3.f && moved < 0.02f * o->scale && secs >= 1.5f && !LIMB_HAS(c->name, "still", "pose", "rest")) {
        gaze_say(o->to, o->out, "lifeless", false, rig_words(o->to, "nothing turns more than %.1f degrees a second in %.1f s", (double)most_, (double)secs), "even standing, a body breathes and shifts its weight: key the chest and hips a little");
        return;
    }
    if (o->s->walks && spine && all)
        gaze_say(o->to, o->out, "lifeless", false, rig_words(o->to, "the spine, neck and head turn at most %.1f degrees a second while it walks", (double)still), "give walk() twist= and sway=, or key the chest against the hips");
}

// ---- what is held
static size_t parts_in(const Ids *part) { size_t n = 0; for (size_t i = 0; i < part->n; i++) if (part->p[i] + (size_t)1 > n) n = part->p[i] + (size_t)1; return n; }
/// Each part that hangs on one bone alone, with that bone; none when every part does.
static PartOns rigid_parts(Mem *m, const Figure *f) {
    PartOns out = {0};
    const Ids *part = member_layer(&f->mesh, "part");
    if (!part || f->skin.n != f->mesh.at.n) return out;
    enum { UNSEEN = -2, MIXED = -1 };
    LIST(int32_t, Ones);
    Ones one = {0};
    size_t n = parts_in(part);
    SIZED(m, one, n);
    FILL(one, UNSEEN);
    for (size_t t = 0; t < faces_of(&f->mesh); t++) for (size_t k = f->mesh.from.p[t]; k < f->mesh.from.p[t + 1]; k++) {
        Share h = AT(f->skin, AT(f->mesh.corners, k)).c[0];
        int32_t b = h.by > 0.999f ? (int32_t)h.bone : MIXED, *e = &AT(one, AT(*part, t));
        *e = *e == UNSEEN || *e == b ? b : MIXED;
    }
    for (size_t p = 0; p < n; p++) if (one.p[p] >= 0) PUSH(m, out, (PartOn){p, (size_t)one.p[p]});
    if (out.n == n) out.n = 0;
    return out;
}
static PartOns of_hands(Mem *m, const Figure *f, PartOns rigid) {
    // A gauntlet is on the hand, not in it.
    const Ids *plate = member_layer(&f->mesh, "plate"), *part = member_layer(&f->mesh, "part");
    Flags plates = {0};
    PartOns out = {0};
    if (plate && part) {
        SIZED(m, plates, parts_in(part));
        FILL(plates, 0);
        for (size_t t = 0; t < plate->n && t < part->n; t++) if (plate->p[t] > 0) AT(plates, part->p[t]) = 1;
    }
    // What hangs from it on a chain is kept off the body as it swings.
    Flags hung = rig_added(m, f);
    for (size_t i = 0; i < rigid.n; i++) {
        PartOn r = rigid.p[i];
        bool hand = false;
        for (size_t j = r.bone; j != NO_BONE && !hand; j = AT(f->joints, j).parent) hand = member_has(AT(f->joints, j).name, "hand");
        if (!(r.part < plates.n && plates.p[r.part]) && hand && !AT(hung, r.bone)) PUSH(m, out, r);
    }
    return out;
}
PartOns sense_in_hand(Mem *m, const Figure *f) { return of_hands(m, f, rigid_parts(m, f)); }

static bool beside(const Figure *f, size_t a, size_t b) {
    size_t x = AT(f->joints, a).parent, y = AT(f->joints, b).parent;
    return a == b || x == b || y == a || (x != NO_BONE && x == y);
}
static int by_number(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return (x > y) - (x < y); }
typedef struct { size_t part; Ids own, pts; size_t hand; } Held;      // hand: the bone it is in, NO_BONE where that is none
LIST(Held, Helds);
/// Something worn that moves with one bone (a sword, a cup): how far it goes into the body, at up to sixteen times. The hand that holds it, and
/// the bones beside, do not count; nor does cloth that swings, which goes aside. Which way the nearest face looks only says where to look
/// closer: behind cloth with one side, or past the edge of a plate, it says inside where there is only air, so a point counts when the whole
/// body goes round it (a flat sheet by itself goes round half).
static bool held(const Sensing *o) {
    const Figure *f = o->f;
    const Clip *c = o->c;
    const Mesh *mesh = &f->mesh;
    Mem *m = o->m;
    const Ids *part = member_layer(mesh, "part"), *plate = member_layer(mesh, "plate");
    if (!part) return false;
    PartOns all = rigid_parts(m, f), rigid = of_hands(m, f, all);
    if (!rigid.n) return false;
    // The body: faces of parts that bend, but not what hangs on bones of its own. Armour is of the body by its outer side alone: the skin
    // under it is left out.
    // The other hand, where that is on it too.
    size_t second = NO_BONE;
    for (size_t i = 0; i < f->holds.n; i++) if (f->holds.p[i]->has_on && f->holds.p[i]->follows) second = f->holds.p[i]->hand->joint;
    Flags sways = rig_added(m, f), loose = {0};
    SIZED(m, loose, parts_in(part));
    FILL(loose, 0);
    for (size_t i = 0; i < all.n; i++) AT(loose, all.p[i].part) = 1;
    Ids body = {0};
#define CORNER(t, k) AT(mesh->corners, AT(mesh->from, t) + (k))
#define CORNERS(t) (AT(mesh->from, (t) + 1) - AT(mesh->from, t))
    for (size_t t = 0; t < faces_of(mesh); t++) {
        uint32_t is = plate ? AT(*plate, t) : 0;
        if (is == UINT32_MAX) continue;
        bool hangs = false;
        for (size_t k = 0; k < CORNERS(t) && !is && !hangs; k++) {
            const Hang *h = &AT(f->skin, CORNER(t, k));
            float by = -0.f;
            for (int q = 0; q < HANGS; q++) if (h->c[q].bone < sways.n && sways.p[h->c[q].bone]) by += h->c[q].by;
            hangs = by > 0.5f;
        }
        if (is || (!AT(loose, AT(*part, t)) && !hangs)) PUSH(m, body, (uint32_t)t);
    }
    if (body.n < 50) return false;
    size_t n = c->frames.n, step = (n + 15) / 16, when = 0;
    if (!step) step = 1;
    // Each held thing: the body's faces it may meet, and up to 64 of its points.
    Helds what = {0};
    for (size_t i = 0; i < rigid.n; i++) {
        Held h = {.part = rigid.p[i].part, .hand = rigid.p[i].bone};
        while (h.hand != NO_BONE && strncmp(f->joints.p[h.hand].name, "hand_", 5)) h.hand = f->joints.p[h.hand].parent;
        for (size_t q = 0; q < body.n; q++) { bool near = false; for (size_t k = 0; k < CORNERS(body.p[q]) && !near; k++) near = beside(f, AT(f->skin, CORNER(body.p[q], k)).c[0].bone, rigid.p[i].bone); if (!near) PUSH(m, h.own, body.p[q]); }
        if (!h.own.n) continue;
        Ids pts = {0};
        for (size_t t = 0; t < faces_of(mesh); t++) if (AT(*part, t) == h.part) for (size_t k = 0; k < CORNERS(t); k++) PUSH(m, pts, CORNER(t, k));
        if (pts.n) qsort(pts.p, pts.n, sizeof *pts.p, by_number);
        size_t kept = 0;
        for (size_t k = 0; k < pts.n; k++) if (!kept || pts.p[kept - 1] != pts.p[k]) pts.p[kept++] = pts.p[k];
        size_t every = (kept + 63) / 64;
        for (size_t k = 0; k < kept; k += every) PUSH(m, h.pts, pts.p[k]);
        PUSH(m, what, h);
    }
    float worst = 0.f, reach = 0.15f * o->scale;
    size_t of = NO_BONE, face = 0;
    for (size_t i = 0; i < n; i += step) {
        Mem own, *once = &own;
        mem_open(once);
        V3s at = rig_posed(once, f, c->frames.p[i], i < c->morphs.n ? c->morphs.p[i] : (Floats){0}, o->s->threads);
        Winding whole_;
        bool made = false;
        const Pose stands_ = rig_where(once, f, c->frames.p[i]);
        for (size_t w = 0; w < what.n; w++) {
            const Held *h = &what.p[w];
            // Only the body near it is looked through: a box round its points, as far again as it looks.
            V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
            for (size_t k = 0; k < h->pts.n; k++) { V3 q = AT(at, h->pts.p[k]), r = v3(reach, reach, reach); lo = lower(lo, sub(q, r)); hi = upper(hi, add(q, r)); }
            Ids close = {0};
            Tri3s tris = {0};
            for (size_t q = 0; q < h->own.n; q++) {
                uint32_t t = h->own.p[q];
                bool in = false;
                for (size_t k = 0; k < CORNERS(t) && !in; k++) { V3 p = AT(at, CORNER(t, k)); in = p.c[0] >= lo.c[0] && p.c[0] <= hi.c[0] && p.c[1] >= lo.c[1] && p.c[1] <= hi.c[1] && p.c[2] >= lo.c[2] && p.c[2] <= hi.c[2]; }
                if (!in) continue;
                PUSH(once, close, t);
                PUSH(once, tris, (Tri3){{AT(at, CORNER(t, 0)), AT(at, CORNER(t, 1)), AT(at, CORNER(t, 2))}});
            }
            if (!close.n) continue;
            Bvh tree = bvh_new(once, tris, o->s->threads);
            for (size_t k = 0; k < h->pts.n; k++) {
                V3 q = AT(at, h->pts.p[k]);
                Near near;
                if (!bvh_nearest(&tree, q, reach, &near)) continue;
                const Tri3 *t = &AT(tris, near.tri);
                if (!(dot(sub(q, near.at), cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))) < 0.f && near.d > 0.01f * o->scale && (of == NO_BONE || near.d > worst))) continue;
                // A handle lies against the heel of the hand, whose skin goes with the wrist.
                bool heel = false;
                for (int e = 0; e < 2 && h->hand != NO_BONE; e++) {
                    const size_t j = e ? second : h->hand;
                    if (j == NO_BONE || len(sub(near.at, AT(stands_, j).t)) >= 0.13f * o->scale) continue;
                    size_t b = AT(f->skin, CORNER(close.p[near.tri], 0)).c[0].bone;
                    while (b != NO_BONE && b != f->joints.p[j].parent) b = f->joints.p[b].parent;
                    heel |= b != NO_BONE;
                }
                if (heel) continue;
                if (!made) {
                    Tri3s skin = {0};
                    for (size_t b = 0; b < body.n; b++) for (size_t v = 2; v < CORNERS(body.p[b]); v++) PUSH(once, skin, (Tri3){{AT(at, CORNER(body.p[b], 0)), AT(at, CORNER(body.p[b], v - 1)), AT(at, CORNER(body.p[b], v))}});
                    whole_ = winding_new(once, skin, o->s->threads);
                    made = true;
                }
                if (winding_at(&whole_, q) > 0.6f) { worst = near.d; of = h->part; when = i; face = close.p[near.tri]; }
            }
        }
        mem_close(once);
    }
    if (of == NO_BONE) return false;
    const char *thing = of < f->parts.n ? f->parts.p[of] : rig_words(m, "part %zu", of), *into = AT(f->joints, AT(f->skin, CORNER(face, 0)).c[0].bone).name;
    const char *said = rig_words(o->to, "%s goes %.1f cm into the body near %s at %s s", thing, (double)(worst * 100.f), into, time_of(o, when));
    if (watch_gripped(o->s, said)) return false;
    gaze_say(o->to, o->out, "held", worst > 0.03f * o->scale, said, "move the hand that holds it, or turn it away from the body at that time");
    return true;
}

// ---- what was asked
static void expected(const Sensing *o) {
    const Clip *c = o->c;
    Poses g = o->s->frames;
    Mem *m = o->m;
    for (size_t q = 0; q < c->expects.n; q++) {
        const RExpect *e = &c->expects.p[q];
        const char *bone = member_text(o->to, e->bone), *what = NULL;
        size_t j = rig_joint(o->f, bone), last = g.n - 1, when = 0;
        if (j == NO_BONE) { gaze_say(o->to, o->out, "expect", true, rig_words(o->to, "expect() names no bone %s", bone), rig_words(o->to, "one of %s", rig_bones_said(o->to, o->f))); continue; }
        size_t from = place(round(e->start * (double)c->fps)), to = e->end.is ? place(round(e->end.v * (double)c->fps)) : last;
        if (from > last) from = last;
        if (to > last) to = last;
        if (to < from) to = from;
        // The worst miss: how far, when, and what was asked.
        float w = (float)e->within, worst = 0.f;
        V3 first = AT(g.p[from], j).t;
#define MISS(d, words) do { float d_ = (d); if (d_ > 0.f && (!what || d_ > worst)) { worst = d_; when = i; what = (words); } } while (0)
        for (size_t i = from; i <= to; i++) {
            V3 p = AT(g.p[i], j).t, at;
            if (e->near.n) {
                const char *why = "";
                if (!member_target(m, o->f, o->s->rest, AT(c->frames, i), e->near, (double)i / (double)c->fps, o->s->near, &at, &why)) { gaze_say(o->to, o->out, "expect", true, rig_words(o->to, "expect() %s: %s", bone, why), "name a place on the figure"); return; }
                MISS(len(sub(p, at)) - w, "from where it should be");
            }
            if (e->still) MISS(len(sub(p, first)) - w, rig_words(m, "from where it was at %s s", time_of(o, from)));
            if (e->above.is) MISS((float)e->above.v - w - p.c[2], rig_words(m, "under %s m", member_num(m, e->above.v)));
            if (e->below.is) MISS(p.c[2] - (float)e->below.v - w, rig_words(m, "over %s m", member_num(m, e->below.v)));
        }
        if (what) gaze_say(o->to, o->out, "expect", true, rig_words(o->to, "%s is %.1f cm %s at %s s, past the %.1f cm asked", bone, (double)(worst * 100.f + w * 100.f), what, time_of(o, when), (double)(w * 100.f)), "move the bone there over that time (reach(), plant()), or ask for what is meant");
    }
}
void sense_all(Mem *mem, const Seen *s, RigFindings *out) {
    if (s->frames.n < 2) return;
    Mem own, *m = &own;
    mem_open(m);
    Sensing o = {.m = m, .to = mem, .s = s, .f = s->f, .c = s->c, .middle = middles(m, s->f, s->rest, s->frames), .scale = motion_scale(s->f, s->rest), .out = out};
    balance(&o);
    blow(&o);
    lifeless(&o);
    // The fingers of a grip() are on what they hold by their skin already: it is the rest of the body that is asked, and by points all over
    // the thing: a blade goes through a leg between its ends.
    if (!held(&o)) watch_through(mem, s, out);
    watch_arm(mem, s, out);
    watch_all(mem, s, out);
    expected(&o);
    mem_close(m);
}
