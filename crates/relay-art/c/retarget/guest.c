// A body from elsewhere in and out: its bones by our names and hung as ours are, arms let down, and all of it as its file had it again.
#include "retarget/in.h"


/// The same body with its bones in another order (`order`: which of `f`'s each is), hung on others (`up`: places in the new order) and called `names`.
/// Every bone stands where it stood, at rest and in every frame.
static Figure arranged(Mem *m, const Figure *f, Ats order, Ats up, Words names) {
    Figure o = *f; const size_t n = order.n; Ats now = {0}; bool same = n == f->joints.n;
    for (size_t i = 0; i < n && same; i++) same = order.p[i] == i && AT(up, i) == f->joints.p[i].parent;
    o.joints = (Joints){0};
    for (size_t i = 0; i < n; i++) { Joint j = AT(f->joints, order.p[i]); j.name = AT(names, i); j.parent = AT(up, i); PUSH(m, o.joints, j); }
    if (same) return o;                                     // to the last bit
    SIZED(m, now, f->joints.n);
    FILL(now, 0);
    for (size_t i = 0; i < n; i++) AT(now, order.p[i]) = i;
    Pose was = rig_stands(m, f), g = {0}, l = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, g, AT(was, order.p[i]));
    rig_locals(m, &o.joints, g, &l);
    // One that hangs as it did is as it was: only the others are reckoned anew.
    #define AS_IT_WAS(i) ({ const size_t a_ = AT(f->joints, order.p[i]).parent; a_ == NO_BONE ? AT(up, i) == NO_BONE : AT(up, i) != NO_BONE && AT(order, AT(up, i)) == a_; })
    for (size_t i = 0; i < n; i++) if (!AS_IT_WAS(i)) AT(o.joints, i).rest = AT(l, i);
    o.clips = (Clips){0};
    for (size_t c = 0; c < f->clips.n; c++) {
        Clip k = f->clips.p[c];
        k.frames = (Poses){0};
        for (size_t t = 0; t < f->clips.p[c].frames.n; t++) {
            const Pose p = f->clips.p[c].frames.p[t]; Pose x = {0};
            rig_globals(m, &f->joints, p, &was);
            for (size_t i = 0; i < n; i++) g.p[i] = AT(was, order.p[i]);
            rig_locals(m, &o.joints, g, &x);
            for (size_t i = 0; i < n; i++) if (AS_IT_WAS(i)) x.p[i] = AT(p, order.p[i]);
            PUSH(m, k.frames, x);
        }
        PUSH(m, o.clips, k);
    }
    o.skin = COPY_OF_(m, f->skin);
    for (size_t v = 0; v < o.skin.n; v++) for (int k = 0; k < HANGS; k++) { Share *s = &o.skin.p[v].c[k]; if (s->by > 0.f) s->bone = (uint16_t)AT(now, s->bone); }
    return o;
}

// ---- in
/// What each of ours hangs on, where one between them, or a file with its bones loose, would have it on another.
static size_t hung_on(const Joints *j, const Words *ours, size_t i, size_t hips, size_t chest) {
    static const char *const ON[][2] = {{"calf", "thigh"}, {"foot", "calf"}, {"ball", "foot"}, {"lowerarm", "upperarm"}, {"hand", "lowerarm"}, {"upperarm_twist", "upperarm"}, {"lowerarm_twist", "lowerarm"}, {"thigh_twist", "thigh"}, {"calf_twist", "calf"}};
    const char *is = AT(*ours, i); const size_t up = AT(*j, i).parent;
    if (!is) return up;
    const size_t n = strlen(is);
    if (n < 3 || is[n - 2] != '_') return up;
    for (size_t k = 0; k < sizeof ON / sizeof *ON; k++) {
        const size_t a = strlen(ON[k][0]);
        const bool twist = strstr(ON[k][0], "twist") != NULL;
        if (strncmp(is, ON[k][0], a) || (twist ? is[a] != '_' : a != n - 2)) continue;
        for (size_t q = 0; q < ours->n; q++) { const char *o = ours->p[q]; const size_t b = strlen(ON[k][1]); if (o && strlen(o) == b + 2 && !strncmp(o, ON[k][1], b) && o[b + 1] == is[n - 1]) return q; }
        return up;
    }
    // A leg or an arm that hangs on nothing of the body.
    const bool leg = !strncmp(is, "thigh_", 6), arm = !strncmp(is, "clavicle_", 9) || !strncmp(is, "upperarm_", 9);
    if (!leg && !arm) return up;
    for (size_t q = up; q != NO_BONE; q = AT(*j, q).parent) if (q == hips) return up;
    const size_t to = leg ? hips : chest;
    for (size_t q = to; q != NO_BONE; q = AT(*j, q).parent) if (q == i) return up;
    return to;
}
static size_t called(const Words *ours, const char *is) { for (size_t i = 0; i < ours->n; i++) if (ours->p[i] && !strcmp(ours->p[i], is)) return i; return NO_BONE; }
/// Those before their children, else as they came.
static bool in_order(Mem *m, Ats up, Ats *order) {
    Flags done = {0}; const size_t n = up.n;
    SIZED(m, done, n);
    FILL(done, 0);
    while (order->n < n) {
        const size_t had = order->n;
        for (size_t i = 0; i < n; i++) if (!done.p[i] && (up.p[i] == NO_BONE || AT(done, up.p[i]))) { done.p[i] = 1; PUSH(m, *order, i); }
        if (order->n == had) return false;
    }
    return true;
}
/// The words for bones of ours that it has not: each is the one it would hang on, or nearly.
static void also(Mem *m, Figure *f, const Words *file) {
    static const float BACK[5] = {0.10f, 0.26f, 0.42f, 0.60f, 0.78f};
    f->also = (Aliases){0};
    for (size_t i = 0; i < f->joints.n; i++) if (strcmp(AT(*file, i), f->joints.p[i].name)) PUSH(m, f->also, ((Alias){AT(*file, i), f->joints.p[i].name, 0.f}));
    size_t has[5], any = 0;
    for (size_t k = 0; k < 5; k++) { has[k] = rig_joint(f, rig_words(m, "spine_%02zu", k + 1)); any += has[k] != NO_BONE; }
    for (size_t k = 0; any && k < 5; k++) if (has[k] == NO_BONE) {
        size_t lo = k, hi = k;
        while (lo > 0 && has[lo] == NO_BONE) lo--;
        while (hi < 4 && has[hi] == NO_BONE) hi++;
        const char *said = rig_words(m, "spine_%02zu", k + 1);
        if (has[lo] == NO_BONE) { PUSH(m, f->also, ((Alias){said, f->joints.p[has[hi]].name, 0.f})); continue; }
        PUSH(m, f->also, ((Alias){said, f->joints.p[has[lo]].name, (BACK[k] - BACK[lo]) / ((has[hi] == NO_BONE ? 1.f : BACK[hi]) - BACK[lo])}));
    }
    if (rig_joint(f, "neck_01") != NO_BONE && rig_joint(f, "neck_02") == NO_BONE) PUSH(m, f->also, ((Alias){"neck_02", f->joints.p[rig_joint(f, "neck_01")].name, 0.5f}));
}

// ---- its arms
static void swung_by(const Figure *f, Pose *g, size_t top, Quat q) {
    const V3 at = AT(*g, top).t;
    for (size_t j = top; j < f->joints.n; j++) if (rig_under(f, j, top)) { Trs *t = &AT(*g, j); t->t = add(at, quat_turn(q, sub(t->t, at))); t->r = quat_norm(quat_mul(q, t->r)); }
}
typedef struct { const Figure *f; Xfs by; Mesh *to; Data *normal; } Bent;
static V3 only_turned(const Xf *x, V3 v) { V3 o; for (int r = 0; r < 3; r++) o.c[r] = (float)(x->m[r][0] * (double)v.c[0] + x->m[r][1] * (double)v.c[1] + x->m[r][2] * (double)v.c[2]); return o; }
static void bend_points(void *of, size_t from, size_t to) { const Bent *b = of; for (size_t v = from; v < to; v++) { const Xf x = rig_blend(b->by, &AT(b->f->skin, v)); AT(b->to->at, v) = xf_point(&x, AT(b->f->mesh.at, v)); } }
static void bend_normals(void *of, size_t from, size_t to) {
    const Bent *b = of;
    for (size_t c = from; c < to; c++) { const Xf x = rig_blend(b->by, &AT(b->f->skin, AT(b->to->corners, c))); V3 *n = &AT(b->normal->v3, c); *n = unit(only_turned(&x, *n)); }
}
/// Its skin and its bones as they are in a pose become its rest. Its clips say where bones are and not how far from rest: they stay as they are.
static void rests(Mem *m, Figure *f, Pose g, unsigned threads) {
    Figure o = *f; Pose l = {0}; Bent b = {.f = f, .to = &o.mesh}; Data d = {.kind = OF_V3}; const Layer *n = mesh_layer(&f->mesh, "normal");
    rig_locals(m, &f->joints, g, &l);
    rig_moves(m, f, l, &b.by);
    o.mesh.at = COPY_OF_(m, f->mesh.at);
    if (f->skin.n >= o.mesh.at.n) share(o.mesh.at.n, 4096, threads, bend_points, &b);
    if (n && n->data.kind == OF_V3 && f->skin.n >= o.mesh.at.n) {
        o.mesh.layers = COPY_OF_(m, f->mesh.layers);
        d.v3 = COPY_OF_(m, n->data.v3);
        b.normal = &d;
        share(d.v3.n < o.mesh.corners.n ? d.v3.n : o.mesh.corners.n, 4096, threads, bend_normals, &b);
        mesh_set(m, &o.mesh, "normal", BY_CORNER, &d);
    }
    o.morphs = (Morphs){0};
    for (size_t i = 0; i < f->morphs.n; i++) {
        Morph x = {.name = f->morphs.p[i].name};
        for (size_t k = 0; k < f->morphs.p[i].moves.n; k++) { Move w = f->morphs.p[i].moves.p[k]; if (w.v < f->skin.n) { const Xf by = rig_blend(b.by, &f->skin.p[w.v]); w.by = only_turned(&by, w.by); } PUSH(m, x.moves, w); }
        PUSH(m, o.morphs, x);
    }
    o.joints = COPY_OF_(m, f->joints);
    for (size_t j = 0; j < o.joints.n; j++) o.joints.p[j].rest = l.p[j];
    *f = o;
}
/// Arms held straight out, or straight down along it, at rest go to where ours are: a third of the way from the body, so that sleeves fall as
/// they do on us and a turn of so many degrees in a recipe means what it means there. True: it was not so.
static bool let_down(Mem *m, Figure *f, unsigned threads, float *was) {
    Pose g = rig_stands(m, f); bool any = false;
    for (int s = 0; s < 2; s++) {
        size_t a[3]; static const char *const ARM[3] = {"upperarm", "lowerarm", "hand"};
        const float out = s ? -1.f : 1.f; bool all = true;
        for (int k = 0; k < 3; k++) all &= (a[k] = rig_joint(f, rig_words(m, "%s_%c", ARM[k], s ? 'r' : 'l'))) != NO_BONE;
        if (!all) continue;
        const V3 way = unit(sub(AT(g, a[1]).t, AT(g, a[0]).t)); const float up = to_degrees(asinf(withinf(way.c[2], -1.f, 1.f)));
        if (up < -25.f && up > -68.f) continue;
        *was = up; any = true;
        swung_by(f, &g, a[0], quat_between(way, unit(v3(out * 0.70f, 0.035f, -0.70f))));
        const V3 fore = unit(sub(AT(g, a[2]).t, AT(g, a[1]).t));
        swung_by(f, &g, a[1], quat_between(fore, unit(v3(out * 0.70f, -0.15f, -0.70f))));
    }
    if (any) rests(m, f, g, threads);
    return any;
}

static const char *listed(Mem *m, const char *all, const char *one) { return all ? rig_words(m, "%s, %s", all, one) : one; }
/// What is told of it: what was taken for what by its place alone, and what it has not.
static void tell(Mem *m, Figure *f, const RetargetKnown *k, const Words *file) {
    Words notes = COPY_OF_(m, f->notes); const char *some = NULL, *none = NULL; size_t many = 0; bool twists = false;
    static const char *const CORE[] = {"pelvis", "head", "upperarm_l", "lowerarm_l", "hand_l", "thigh_l", "calf_l", "foot_l"};
    for (size_t j = 0; j < k->ours.n; j++) {
        const char *is = k->ours.p[j];
        if (!is) continue;
        twists |= strstr(is, "_twist_") != NULL;
        if (!k->placed.p[j] || strstr(is, "_twist_") || !strncmp(is, "spine_", 6) || !strncmp(is, "neck_", 5) || !strcmp(is, "root")) continue;
        many++;
        for (size_t c = 0; c < sizeof CORE / sizeof *CORE; c++) if (!strcmp(is, CORE[c])) some = listed(m, some, rig_words(m, "%s is %s", AT(*file, j), is));
    }
    if (many) PUSH(m, notes, some ? rig_words(m, "%zu bones were told by where they stand, not by name: %s ..; one that is wrong: base(bones={\"theirs\": \"ours\"})", many, some)
        : rig_words(m, "%zu bones were told by where they stand, not by name; one that is wrong: base(bones={\"theirs\": \"ours\"})", many));
    if (called(&k->ours, "ball_l") == NO_BONE) none = listed(m, none, "toes (ball_l, ball_r): its feet roll as one piece");
    if (called(&k->ours, "index_01_l") == NO_BONE && called(&k->ours, "middle_01_l") == NO_BONE) none = listed(m, none, "fingers: its hands do not close on what they hold");
    if (called(&k->ours, "clavicle_l") == NO_BONE) none = listed(m, none, "collarbones (clavicle_l): its shoulders do not rise");
    if (none) PUSH(m, notes, rig_words(m, "it has no %s", none));
    if (twists) PUSH(m, notes, "it has bones that share out the roll of its arms: twist() moves them in the clips made here");
    f->notes = notes;
}
bool retarget_in(Mem *m, Figure *f, Pair2s map, bool arms, unsigned threads, const char **why) {
    for (size_t i = 0; i < map.n; i++) if (rig_joint(f, map.p[i].theirs) == NO_BONE) {
        const char *all = NULL;
        for (size_t j = 0; j < f->joints.n && j < 12; j++) all = listed(m, all, f->joints.p[j].name);
        *why = rig_words(m, "bones=: %s has no bone named %s; it has %s%s", f->name, map.p[i].theirs, all, f->joints.n > 12 ? " .." : "");
        return false;
    }
    RetargetKnown k = retarget_known(m, f, map); const size_t n = f->joints.n; Words names = {0}, file = {0}; Ats up = {0}, order = {0}, to = {0};
    if (!k.person) {
        // No person: only what was said of it.
        if (!map.n) return true;
        SIZED(m, k.ours, n); FILL(k.ours, NULL); SIZED(m, k.placed, n); FILL(k.placed, 0);
        for (size_t i = 0; i < map.n; i++) AT(k.ours, rig_joint(f, map.p[i].theirs)) = map.p[i].ours;
    }
    const size_t hips = called(&k.ours, "pelvis"); size_t chest = NO_BONE;
    for (size_t i = 5; i > 0 && chest == NO_BONE; i--) chest = called(&k.ours, rig_words(m, "spine_%02zu", i));
    bool as_ours = true; size_t top = hips, apart = 0;
    while (top != NO_BONE && AT(f->joints, top).parent != NO_BONE) top = f->joints.p[top].parent;
    for (size_t j = 0; j < n; j++) {
        // Loose ones, as a rig without its controls has them, go with the rest: a game wants one root.
        const bool loose = k.person && f->joints.p[j].parent == NO_BONE && j != top;
        if (loose) apart++;
        PUSH(m, up, k.person ? hung_on(&f->joints, &k.ours, j, hips, chest == NO_BONE ? hips : chest) : f->joints.p[j].parent);
        if (loose && up.p[j] == NO_BONE) up.p[j] = top;
        as_ours &= up.p[j] == f->joints.p[j].parent && (!k.ours.p[j] || !strcmp(k.ours.p[j], f->joints.p[j].name));
    }
    if (!as_ours) {
        // What the recipe says of a bone goes before what was found: it can say of the hips that they are something else.
        if (k.person && top == NO_BONE) { *why = "bones= calls the bone of its hips something else, and then none is left that is its pelvis: leave that one out, or say which bone is \"pelvis\""; return false; }
        if (!in_order(m, up, &order)) { *why = "its bones hang on one another in a ring"; return false; }
        SIZED(m, to, n);
        for (size_t i = 0; i < n; i++) AT(to, order.p[i]) = i;
        Ats now = {0}; Guests guest = {0};
        for (size_t i = 0; i < n; i++) {
            const Joint *j = &f->joints.p[order.p[i]]; const char *is = k.ours.p[order.p[i]], *name = is ? is : j->name;
            // One beside the body that is called as one of it here.
            for (size_t c = 2; !is && called(&k.ours, name) != NO_BONE; c++) name = rig_words(m, "%s_own%zu", j->name, c);
            PUSH(m, names, name);
            PUSH(m, now, up.p[order.p[i]] == NO_BONE ? NO_BONE : AT(to, up.p[order.p[i]]));
            PUSH(m, guest, ((Guest){j->name, j->parent != NO_BONE ? AT(to, j->parent) : k.person && order.p[i] != top ? AT(to, top) : NO_BONE, order.p[i]}));
        }
        const RetargetKnown was = k;
        k.ours = (Words){0}; k.placed = (Flags){0};
        for (size_t i = 0; i < n; i++) { PUSH(m, k.ours, was.ours.p[order.p[i]]); PUSH(m, k.placed, was.placed.p[order.p[i]]); PUSH(m, file, f->joints.p[order.p[i]].name); }
        const Figure o = arranged(m, f, order, now, names);
        *f = o;
        f->guest = guest;
        also(m, f, &file);
        if (k.person) tell(m, f, &k, &file);
        if (apart) PUSH(m, f->notes, rig_words(m, "%zu of its bones hung on nothing: they hang on %s now", apart, file.p[AT(to, top)]));
    }
    float was = 0.f;
    if (k.person && arms && let_down(m, f, threads, &was)) {
        Words notes = COPY_OF_(m, f->notes);
        PUSH(m, notes, was > -45.f ? "it stood with its arms held out: they hang at 45 degrees now, as all here do; its bones, their lengths and its own clips are as they were" : "it stood with its arms at its sides: they are 45 degrees out now, as all here are; its bones, their lengths and its own clips are as they were");
        f->notes = notes;
    }
    return true;
}

bool retarget_told(const char *note) {
    static const char *const OURS[] = {"it stood with its arms ", "it looked to ", "it was ", "it has no ", "it had no bones: ", "it looked ", "it has bones that share ", "rig(): "};
    for (size_t i = 0; i < sizeof OURS / sizeof *OURS; i++) if (!strncmp(note, OURS[i], strlen(OURS[i]))) return true;
    return strstr(note, " told by where they stand, not by name") || strstr(note, " of its bones hung on nothing: ");
}

// ---- out
Figure retarget_out(Mem *m, const Figure *f) {
    const size_t n = f->joints.n, own = f->guest.n; Ats order = {0}, to = {0}, up = {0}; Words names = {0};
    if (!own || own > n) return *f;
    SIZED(m, to, n);
    SIZED(m, order, n);
    FILL(order, NO_BONE);
    for (size_t i = 0; i < n; i++) { const size_t at = i < own ? f->guest.p[i].was : i; AT(to, i) = at; AT(order, at) = i; }
    for (size_t i = 0; i < n; i++) if (order.p[i] == NO_BONE) give_up("two bones of one place");
    for (size_t k = 0; k < n; k++) {
        const size_t i = order.p[k], on = i < own ? f->guest.p[i].up : f->joints.p[i].parent;
        PUSH(m, up, on == NO_BONE ? NO_BONE : AT(to, on));
        PUSH(m, names, i < own ? f->guest.p[i].name : f->joints.p[i].name);
    }
    Figure o = arranged(m, f, order, up, names);
    o.guest = (Guests){0}; o.also = (Aliases){0};
    // What a clip tells the game of a bone, it tells by the name the game knows.
    Clips clips = {0};
    for (size_t c = 0; c < o.clips.n; c++) {
        Clip k = o.clips.p[c]; Events e = {0};
        for (size_t i = 0; i < k.events.n; i++) { Event x = k.events.p[i]; for (size_t j = 0; x.bone && j < own; j++) if (!strcmp(f->joints.p[j].name, x.bone)) { x.bone = f->guest.p[j].name; break; } PUSH(m, e, x); }
        k.events = e;
        PUSH(m, clips, k);
    }
    o.clips = clips;
    return o;
}
