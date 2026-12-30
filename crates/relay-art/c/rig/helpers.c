// src/rig/helpers.rs in C: bones that keep a limb's shape as it bends, driven by the others. Twist bones share out the roll of a hand, an upper
// arm or a thigh along its length, and half bones turn half of what an elbow, a knee, a wrist, a shoulder or a hip does.
#include "rig/rig.h"

/// The part of a turn that is round `line`.
static Quat roll(Quat d, V3 line) {
    float k = dot(v3(d.c[0], d.c[1], d.c[2]), line);
    Quat q = {{line.c[0] * k, line.c[1] * k, line.c[2] * k, d.c[3]}};
    // Turned right over it has no roll to tell.
    if (k * k + d.c[3] * d.c[3] < 1e-8f) return STILL;
    if (q.c[3] < 0.f) for (int i = 0; i < 4; i++) q.c[i] = -q.c[i];
    return quat_norm(q);
}
Follows rig_follows(const Driven *d) { return (Follows){d->joint, d->of, d->how == HOW_HOLD || d->how == HOW_CARRY ? 0.f : 0.5f}; }

Trs rig_driven(const Driven *v, const Figure *f, Pose p) {
    Trs own = AT(f->joints, v->joint).rest, of = AT(f->joints, v->of).rest;
    const Trs *now = &AT(p, v->of);
    Quat d = quat_norm(quat_mul(now->r, quat_inv(of.r))), t = roll(d, v->line), q;
    switch (v->how) {
        case HOW_HOLD:
            q = quat_mul(quat_slerp(STILL, quat_inv(t), v->share), of.r);
            own.r = quat_norm(quat_mul(quat_mul(quat_inv(of.r), q), own.r));
            return own;
        case HOW_CARRY:
            own.r = quat_norm(quat_mul(quat_slerp(STILL, t, v->share), own.r));
            return own;
        case HOW_HALF_CARRIED:
            q = quat_slerp(STILL, quat_mul(quat_inv(t), d), 0.5f);
            own.r = quat_norm(quat_mul(t, quat_mul(q, own.r)));
            own.t = now->t;
            return own;
        case HOW_HALF_HELD: {
            q = quat_mul(d, quat_inv(t));
            V3 side = unit(sub(quat_turn(q, v->line), v->line));
            V3 bow = mul(side, mostf(dot(side, v->up), 0.f) * (1.f - cosf(to_radians(quat_degrees(q) / 2.f))));
            own.r = quat_norm(quat_mul(quat_slerp(STILL, q, 0.5f), own.r));
            own.t = add(now->t, bow);
            return own;
        }
        // An elbow or a knee bends far enough that points between two of the three are still drawn in, by the cosine of a quarter of the
        // bend: it swells by most of that.
        case HOW_HALF: case HOW_KNUCKLE: {
            float by = 1.f + (v->how == HOW_HALF ? 0.6f : 1.3f) * (1.f - cosf(to_radians(quat_degrees(d) / 4.f)));
            own.r = quat_norm(quat_mul(quat_slerp(STILL, d, 0.5f), own.r));
            own.t = now->t;
            own.s = mul(own.s, by);
            return own;
        }
    }
    give_up("a helper that does nothing known");
}
void rig_drive(Mem *m, const Figure *f, Clip *c) {
    if (!f->driven.n) return;
    for (size_t i = 0; i < c->frames.n; i++) {
        Pose *p = &c->frames.p[i];
        // A clip made before they were: at rest first.
        if (p->n < f->joints.n) {
            Pose all = {0};
            SIZED(m, all, f->joints.n);
            copy(all.p, p->p, p->n * sizeof *p->p);
            for (size_t j = p->n; j < all.n; j++) all.p[j] = f->joints.p[j].rest;
            *p = all;
        }
        for (size_t k = 0; k < f->driven.n; k++) AT(*p, f->driven.p[k].joint) = rig_driven(&f->driven.p[k], f, *p);
    }
}

static uint32_t top_of(Ids top, uint32_t v) {
    while (AT(top, v) != v) { AT(top, v) = AT(top, top.p[v]); v = top.p[v]; }
    return v;
}
/// Points of pieces that hang whole on one bone, as a buckle or a pauldron does: they stay stiff.
static Flags stiff_of(Mem *m, const Figure *f) {
    enum { NEW = -2, MANY = -1 };
    size_t n = f->mesh.at.n;
    Ids top = {0};
    LIST(int32_t, Signs);
    Signs one = {0};
    Flags out = {0};
    SIZED(m, top, n);
    SIZED(m, one, n);
    SIZED(m, out, n);
    for (size_t v = 0; v < n; v++) { top.p[v] = (uint32_t)v; one.p[v] = NEW; }
    for (size_t t = 0; t + 2 < f->mesh.corners.n; t += 3) {
        uint32_t a = top_of(top, f->mesh.corners.p[t]);
        for (int k = 1; k < 3; k++) AT(top, top_of(top, f->mesh.corners.p[t + (size_t)k])) = a;
    }
    // The bone each piece hangs on, none when there are several.
    for (size_t v = 0; v < n && v < f->skin.n; v++) {
        int32_t own = f->skin.p[v].c[0].by > 0.999f ? f->skin.p[v].c[0].bone : MANY, *o = &one.p[top_of(top, (uint32_t)v)];
        *o = *o == NEW ? own : *o == own ? own : MANY;
    }
    for (size_t v = 0; v < n; v++) out.p[v] = one.p[top_of(top, (uint32_t)v)] != MANY;
    return out;
}

/// A limb whose roll is shared out: its bone, where it runs, and how far along it each of its helpers, or itself, has a point whole.
typedef struct { float at; size_t bone; } Node;
LIST(Node, Nodes);
typedef struct { size_t bone; V3 at, way; float long_; Nodes nodes; } Shared;
LIST(Shared, Shareds);
/// A joint and its half bone, from the tip inward: each takes from what the one before left. `side`: of each bone, whether it is of the inner
/// side (1) or the outer (2) of that joint. `rival`: the same joint of the other side, hung on the same bone: a hip's.
typedef struct { size_t joint, bone, rival; Flags side; } Half;
LIST(Half, Halves);

typedef struct { const Figure *f; Flags stiff, cloth; Shareds shared; Halves halves; Hangs out; } Sharing;
enum { INNER = 1, OUTER = 2 };
static float sum_of(const Share *w, size_t n, Flags side, uint8_t which) {
    float s = -0.f;
    for (size_t i = 0; i < n; i++) if (AT(side, w[i].bone) & which) s += w[i].by;
    return s;
}
static size_t find_of(const Share *w, size_t n, size_t bone) { for (size_t i = 0; i < n; i++) if (w[i].bone == bone) return i; return NO_BONE; }
static void share_some(void *of, size_t from, size_t to) {
    Sharing *s = of;
    Mem own;
    mem_open(&own);
    // A joint of any body there is may have its half: each adds one, and so does each bone that is shared out.
    Shares room = {0};
    Floats fair = {0};
    SIZED(&own, room, HANGS + s->shared.n + s->halves.n + 1);
    SIZED(&own, fair, s->halves.n);
    Share *const w = room.p;
    for (size_t v = from; v < to; v++) {
        const Hang *h = &s->f->skin.p[v];
        if (AT(s->stiff, v)) { s->out.p[v] = *h; continue; }
        size_t n = 0;
        for (int k = 0; k < HANGS; k++) if (h->c[k].by > 0.f) w[n++] = h->c[k];
        size_t many = AT(s->cloth, v) ? HANGS : n > 4 ? n : 4;
        V3 p = s->f->mesh.at.p[v];
        for (size_t i = 0; i < s->shared.n; i++) {
            const Shared *l = &s->shared.p[i];
            size_t at = find_of(w, n, l->bone), k = l->nodes.n;
            if (at == NO_BONE) continue;
            float all = w[at].by, t = withinf(dot(sub(p, l->at), l->way) / mostf(l->long_, 1e-5f), 0.f, 1.f);
            w[at] = w[--n];
            while (k > 0 && !(l->nodes.p[k - 1].at <= t)) k--;
            k = k ? k - 1 : 0;
            if (k > l->nodes.n - 2) k = l->nodes.n - 2;
            Node a = AT(l->nodes, k), b = AT(l->nodes, k + 1);
            float x = (t - a.at) / (b.at - a.at);
            AT(room, n) = (Share){(uint16_t)a.bone, all * (1.f - x)}; n++;
            AT(room, n) = (Share){(uint16_t)b.bone, all * x}; n++;
        }
        // What both legs' cloth or skin shares of the hips at the fork is parted between the two: given to the one first, the other's would turn
        // whole beside a half, and the fork tears.
        for (size_t i = 0; i < s->halves.n; i++) {
            const Half *o = &s->halves.p[i];
            if (o->rival == NO_BONE) { AT(fair, i) = 3.40282347e+38f; continue; }
            float a = sum_of(w, n, o->side, INNER), b = sum_of(w, n, AT(s->halves, o->rival).side, INNER);
            AT(fair, i) = sum_of(w, n, o->side, OUTER) * a / mostf(a + b, 1e-9f);
        }
        for (size_t i = 0; i < s->halves.n; i++) {
            const Half *o = &s->halves.p[i];
            float inner = sum_of(w, n, o->side, INNER), outer = sum_of(w, n, o->side, OUTER), by = leastf(leastf(inner, outer), AT(fair, i));
            if (by < 0.004f) continue;
            for (size_t k = 0; k < n; k++) { uint8_t is = AT(o->side, w[k].bone); w[k].by *= is & INNER ? 1.f - by / inner : is & OUTER ? 1.f - by / outer : 1.f; }
            AT(room, n) = (Share){(uint16_t)o->bone, 2.f * by};
            n++;
        }
        // At the fork skin is split into six: a thigh's two go to the one by the hip there, the more the more of the other leg there is. Cut to
        // four, points beside each other would lose other ones of them, and it tears.
        float fork = 0.f;
        for (size_t i = 0; i < s->halves.n; i++) {
            const Half *o = &s->halves.p[i];
            if (o->rival == NO_BONE) continue;
            size_t a = find_of(w, n, o->bone), b = find_of(w, n, s->halves.p[o->rival].bone);
            fork = mostf(fork, leastf(a == NO_BONE ? 0.f : w[a].by, b == NO_BONE ? 0.f : w[b].by));
        }
        if (fork > 0.f && !AT(s->cloth, v)) {
            float part = leastf(fork / 0.04f, 1.f);
            for (size_t i = 0; i < s->shared.n; i++) {
                const Shared *l = &s->shared.p[i];
                bool is = false;
                for (size_t k = 0; k < s->halves.n; k++) is |= s->halves.p[k].joint == l->bone && s->halves.p[k].rival != NO_BONE;
                size_t own[2] = {0, 0}, k = 0;
                for (size_t q = 0; is && q < l->nodes.n; q++) { size_t at = find_of(w, n, l->nodes.p[q].bone); if (at != NO_BONE) { if (k < 2) own[k] = at; k++; } }
                if (k == 2) { float x = w[own[1]].by * part; w[own[0]].by += x; w[own[1]].by -= x; }
            }
        }
        s->out.p[v] = rig_hang_on((Shares){w, n, room.cap}, many);
    }
    mem_close(&own);
}

typedef struct { Mem *m; Figure *f; const char *side; } Boner;
/// A new bone and what drives it; its place.
static size_t bone(Boner *b, const char *name, size_t parent, Trs rest, size_t of, V3 line, DrivenHow how, float by, V3 up) {
    PUSH(b->m, b->f->joints, (Joint){rig_words(b->m, "%s%s", name, b->side), parent, rest});
    PUSH(b->m, b->f->driven, (Driven){b->f->joints.n - 1, of, line, how, by, up});
    return b->f->joints.n - 1;
}
/// One the body came with, by its name without its side and the bone it hangs on.
static size_t had(Mem *m, Joints own, const char *name, const char *side, size_t on) {
    const char *all = rig_words(m, "%s%s", name, side);
    for (size_t j = 0; j < own.n; j++) if (own.p[j].parent == on && !strcmp(own.p[j].name, all)) return j;
    return NO_BONE;
}
static float along(Pose g, size_t k, size_t at, V3 way) { return dot(sub(AT(g, k).t, AT(g, at).t), way) / mostf(dot(way, way), 1e-9f); }

bool rig_add_helpers(Mem *m, Figure *to, Twist r, float lift, unsigned threads, const char **why) {
    static const char *const digits[4] = {"index", "middle", "ring", "pinky"}, *const limbs[2][3] = {{"upperarm", "lowerarm", "hand"}, {"thigh", "calf", "foot"}}, *const sides[2] = {"_l", "_r"};
    const V3 none = v3(0.f, 0.f, 0.f);
    Figure figure = *to, *f = &figure;
    Words names = moved_plains(m, f);
    Joints own = f->joints;
    Pose g = rig_stands(m, f);
    f->joints = (Joints){0};
    for (size_t j = 0; j < own.n; j++) PUSH(m, f->joints, own.p[j]);
    f->driven = (Drivens){0};
    for (size_t j = 0; j < to->driven.n; j++) PUSH(m, f->driven, to->driven.p[j]);
    Sharing s = {.f = to};
    Drivens adopted = {0};
    size_t n = r.count;
    for (int e = 0; e < 2; e++) {
        const char *side = sides[e];
        Boner b = {m, f, side};
        for (int d = 0; r.fingers && d < 4; d++) for (int k = 3; k > 0; k--) {
            size_t j = moved_find(names, rig_words(m, "%s_0%d%s", digits[d], k, side)), on = j == NO_BONE ? NO_BONE : own.p[j].parent;
            if (on == NO_BONE) continue;
            const char *name = rig_words(m, "%s_0%d_half", digits[d], k);
            size_t h = had(m, own, name, side, on);
            if (h != NO_BONE) { PUSH(m, adopted, (Driven){h, j, v3(1.f, 0.f, 0.f), HOW_KNUCKLE, 0.f, none}); continue; }
            h = bone(&b, name, on, own.p[j].rest, j, v3(1.f, 0.f, 0.f), HOW_KNUCKLE, 0.f, none);
            PUSH(m, s.halves, (Half){j, h, NO_BONE, {0}});
        }
        for (int l = 0; l < 2; l++) {
            const char *up = limbs[l][0], *mid = limbs[l][1], *end = limbs[l][2];
            size_t a = moved_find(names, rig_words(m, "%s%s", up, side)), c = moved_find(names, rig_words(m, "%s%s", mid, side)), h = moved_find(names, rig_words(m, "%s%s", end, side));
            if (a == NO_BONE || c == NO_BONE || h == NO_BONE) continue;
            size_t from = own.p[a].parent;
            if (from == NO_BONE || own.p[c].parent != a || own.p[h].parent != c) continue;
            bool arm = l == 0;
            V3 way = sub(AT(g, c).t, AT(g, a).t), fore = sub(AT(g, h).t, AT(g, c).t);
            V3 held = arm ? quat_turn(quat_inv(AT(g, from).r), v3(0.f, 0.f, lift * len(way))) : none;
            V3 line = unit(quat_turn(quat_inv(AT(g, from).r), way)), line_b = unit(quat_turn(quat_inv(g.p[c].r), fore));
            // A body that came with them, as one made here before or Unreal's own does: they are moved as these are, by where along the limb each
            // is, and its skin stays as it was.
            size_t found = adopted.n;
            for (int i = 1; i <= 3; i++) {
                size_t k = had(m, own, rig_words(m, "%s_twist_%02d", up, i), side, a);
                if (k != NO_BONE) PUSH(m, adopted, (Driven){k, a, line, HOW_HOLD, 1.f - withinf((along(g, k, a, way) - 0.05f) / 0.85f, 0.f, 1.f), none});
                k = had(m, own, rig_words(m, "%s_twist_%02d", mid, i), side, c);
                if (k != NO_BONE && arm) PUSH(m, adopted, (Driven){k, h, line_b, HOW_CARRY, withinf(along(g, k, c, fore) / 0.9f, 0.f, 1.f), none});
            }
            size_t k = had(m, own, rig_words(m, "%s_half", end), side, c);
            if (k != NO_BONE) PUSH(m, adopted, (Driven){k, h, line_b, HOW_HALF_CARRIED, 0.f, none});
            k = had(m, own, rig_words(m, "%s_half", mid), side, a);
            if (k != NO_BONE) PUSH(m, adopted, (Driven){k, c, line_b, HOW_HALF, 0.f, none});
            k = had(m, own, rig_words(m, "%s_half", up), side, from);
            if (k != NO_BONE) PUSH(m, adopted, (Driven){k, a, line, HOW_HALF_HELD, 0.f, held});
            if (adopted.n > found) continue;
            // The upper one: not rolled where it starts, all of its own roll by the elbow or knee.
            Nodes nodes = {0};
            for (size_t i = 0; i < n; i++) {
                float t = (float)i / (float)n;
                // A little along: two bones in one place are hard to tell apart in an editor.
                k = bone(&b, rig_words(m, "%s_twist_%02zu", up, i + 1), a, trs_at(quat_turn(quat_inv(g.p[a].r), mul(way, 0.05f + t * 0.85f))), a, line, HOW_HOLD, 1.f - t, none);
                PUSH(m, nodes, (Node){t, k});
            }
            PUSH(m, nodes, (Node){1.f, a});
            PUSH(m, s.shared, (Shared){a, g.p[a].t, unit(way), len(way), nodes});
            // The forearm: with the elbow where it starts, with the hand by the wrist. 01 is by the wrist, as Unreal's is.
            if (arm) {
                nodes = (Nodes){0};
                PUSH(m, nodes, (Node){0.f, c});
                for (size_t i = n; i-- > 0;) {
                    float t = 1.f - (float)i / (float)n;
                    k = bone(&b, rig_words(m, "%s_twist_%02zu", mid, i + 1), c, trs_at(quat_turn(quat_inv(g.p[c].r), mul(fore, t * 0.9f))), h, line_b, HOW_CARRY, t, none);
                    PUSH(m, nodes, (Node){t, k});
                }
                PUSH(m, s.shared, (Shared){c, g.p[c].t, unit(fore), len(fore), nodes});
            }
            if (!r.bend) continue;
            if (arm) { k = bone(&b, rig_words(m, "%s_half", end), c, own.p[h].rest, h, line_b, HOW_HALF_CARRIED, 0.f, none); PUSH(m, s.halves, (Half){h, k, NO_BONE, {0}}); }
            k = bone(&b, rig_words(m, "%s_half", mid), a, own.p[c].rest, c, line_b, HOW_HALF, 0.f, none);
            PUSH(m, s.halves, (Half){c, k, NO_BONE, {0}});
            k = bone(&b, rig_words(m, "%s_half", up), from, own.p[a].rest, a, line, HOW_HALF_HELD, 0.f, held);
            PUSH(m, s.halves, (Half){a, k, NO_BONE, {0}});
        }
    }
    for (size_t i = 0; r.bend && i < r.at.n; i++) {
        const size_t j = r.at.p[i], on = AT(own, j).parent, l = strlen(own.p[j].name); const bool sided = l > 2 && (!strcmp(own.p[j].name + l - 2, "_l") || !strcmp(own.p[j].name + l - 2, "_r"));
        bool has = false; for (size_t k = 0; k < s.halves.n; k++) has |= s.halves.p[k].joint == j;
        if (has) continue;
        Boner b = {m, f, sided ? own.p[j].name + l - 2 : ""};
        const size_t half = bone(&b, rig_words(m, "%.*s_half", (int)(sided ? l - 2 : l), own.p[j].name), on, own.p[j].rest, j, v3(1.f, 0.f, 0.f), HOW_HALF, 0.f, none);
        PUSH(m, s.halves, (Half){j, half, NO_BONE, {0}});
    }
    for (size_t i = 0; i < adopted.n; i++) PUSH(m, f->driven, adopted.p[i]);
    if (!f->driven.n) {
        *why = "twist() needs whole arms or legs: bones named as Unreal's (upperarm_l, lowerarm_l, hand_l; thigh_l, calf_l, foot_l), Mixamo's or Blender's, each on the one before";
        return false;
    }
    for (size_t j = own.n; j < f->joints.n; j++) for (size_t k = 0; k < own.n; k++) if (!strcmp(own.p[k].name, f->joints.p[j].name)) {
        *why = rig_words(m, "twist() makes a bone named %s, and there is another of that name already", own.p[k].name);
        return false;
    }
    // ---- the skin
    if (f->joints.n > 65535) give_up("more bones than a skin can tell apart");
    s.stiff = stiff_of(m, to);
    for (size_t i = 0; i < s.halves.n; i++) {
        Half *h = &s.halves.p[i];
        SIZED(m, h->side, f->joints.n);
        FILL(h->side, 0);
        for (size_t up = own.p[h->joint].parent; up != NO_BONE; up = AT(own, up).parent) h->side.p[up] = OUTER;
        for (size_t k = 0; k < f->joints.n; k++) {
            // The helpers of a bone on the way to the root are on it too, but for the halves.
            bool half = false;
            for (size_t q = 0; q < s.halves.n; q++) half |= s.halves.p[q].bone == k;
            if (k >= own.n) h->side.p[k] = half ? 0 : h->side.p[f->joints.p[k].parent] & OUTER;
            if (rig_under(f, k, h->joint)) h->side.p[k] |= INNER;
        }
        for (size_t o = 0; o < s.halves.n && h->rival == NO_BONE; o++) if (s.halves.p[o].joint != h->joint && !strstr(names.p[h->joint], "_0") && own.p[s.halves.p[o].joint].parent == own.p[h->joint].parent) h->rival = o;
    }
    // Cloth keeps every share it is given, as what swings does; skin hangs on four.
    size_t points = to->skin.n;
    SIZED(m, s.cloth, points);
    FILL(s.cloth, 0);
    const Layer *worn = mesh_layer(&to->mesh, "worn");
    if (worn && worn->data.kind == OF_U32) for (size_t t = 0; t < faces_of(&to->mesh); t++) if (AT(worn->data.u32, t)) for (uint32_t c = to->mesh.from.p[t]; c < to->mesh.from.p[t + 1]; c++) AT(s.cloth, AT(to->mesh.corners, c)) = 1;
    SIZED(m, s.out, points < to->mesh.at.n ? points : to->mesh.at.n);
    share(s.out.n, 1024, threads, share_some, &s);
    f->skin = s.out;
    f->clips = (Clips){0};
    for (size_t i = 0; i < to->clips.n; i++) {
        Clip c = to->clips.p[i];
        c.frames = (Poses){0};
        for (size_t k = 0; k < to->clips.p[i].frames.n; k++) {
            Pose p = {0}, was = to->clips.p[i].frames.p[k];
            SIZED(m, p, was.n);
            copy(p.p, was.p, was.n * sizeof *p.p);
            PUSH(m, c.frames, p);
        }
        rig_drive(m, f, &c);
        PUSH(m, f->clips, c);
    }
    *to = *f;
    return true;
}
