#include <stdlib.h>
#include "act/act.h"

static int by_number(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return (x > y) - (x < y); }
static bool has_word(const char *s, const char *const *w, size_t n) { for (size_t i = 0; i < n; i++) if (strstr(s, w[i])) return true; return false; }
/// The bones under a hand that are none of its fingers: sockets, and what else holds things.
static Flags sockets(Mem *m, const Figure *f, size_t hand) {
    static const char *const PART[4] = {"half", "twist", "metacarpal", "bend"};
    Words plain = moved_plains(m, f);
    Flags on = {0};
    for (size_t j = 0; j < f->joints.n; j++) {
        bool own = has_word(plain.p[j], PART, 4);
        for (int d = 0; d < 5; d++) own |= starts_with(plain.p[j], fingers_DIGITS[d]);
        size_t up = f->joints.p[j].parent;
        PUSH(m, on, up != NO_BONE && (up == hand || on.p[up]) && !own);
    }
    return on;
}
/// For each face what holds it whole: the bone, when that is a socket or all of its part hangs on it alone. `on` empty: every bone may be.
static Ats rigid(Mem *m, const Figure *f, Flags on) {
    const Mesh *mesh = &f->mesh;
    const Ids *part = member_layer(mesh, "part");
    Ats by = {0}, whole_ = {0};
    enum { MIXED = -2 };
    size_t parts = 0;
    for (size_t t = 0; t < faces_of(mesh); t++) {
        size_t j = NO_BONE;
        for (size_t k = mesh->from.p[t]; k < mesh->from.p[t + 1]; k++) {
            Share h = AT(f->skin, AT(mesh->corners, k)).c[0];
            if (k == mesh->from.p[t]) j = h.bone;
            if (h.bone != j || !(h.by > 0.99f)) { j = NO_BONE; break; }
        }
        PUSH(m, by, j);
        if (part && AT(*part, t) + (size_t)1 > parts) parts = part->p[t] + (size_t)1;
    }
    if (part) {
        SIZED(m, whole_, parts);
        FILL(whole_, (size_t)MIXED);
        // Not met yet, then the bone of all, or none.
        for (size_t t = 0; t < by.n; t++) { size_t *e = &AT(whole_, part->p[t]); if (*e == (size_t)MIXED) *e = by.p[t]; if (*e != by.p[t]) *e = NO_BONE; }
    }
    for (size_t t = 0; t < by.n; t++) { size_t j = by.p[t]; if (j != NO_BONE && !((on.n ? on.p[j] : 1) || (part && whole_.p[part->p[t]] == j))) by.p[t] = NO_BONE; }
    return by;
}
static Mesh faces(Mem *m, const Figure *f, Flags keep) {
    const Mesh *mesh = &f->mesh;
    Ids to = {0}, sides = {0};
    V3s at = {0};
    Tris tris = {0};
    SIZED(m, to, mesh->at.n);
    FILL(to, UINT32_MAX);
    for (size_t t = 0; t < keep.n; t++) {
        if (!keep.p[t]) continue;
        Tri o;
        for (size_t k = 0; k < 3; k++) {
            uint32_t v = AT(mesh->corners, mesh->from.p[t] + k), *is = &AT(to, v);
            if (*is == UINT32_MAX) { *is = (uint32_t)at.n; PUSH(m, at, mesh->at.p[v]); }
            o.v[k] = *is;
        }
        PUSH(m, tris, o);
    }
    (void)sides;
    Mesh o = mesh_of_tris(m, at, tris);
    const Layer *l = mesh_layer(mesh, "mark:held");
    if (l && l->by == BY_POINT && l->data.kind == OF_F32) {
        Data on = {.kind = OF_F32};
        SIZED(m, on.f32, o.at.n);
        FILL(on.f32, 0.f);
        for (size_t i = 0; i < to.n && i < l->data.f32.n; i++) if (to.p[i] != UINT32_MAX) AT(on.f32, to.p[i]) = l->data.f32.p[i];
        mesh_set(m, &o, "mark:held", BY_POINT, &on);
    }
    return o;
}
static size_t hand_joint(Mem *m, const Figure *f, const char *name) { int s = fingers_side(name); return s < 0 ? NO_BONE : member_find(moved_plains(m, f), s ? "hand_r" : "hand_l"); }

/// Where a second hand goes on a thing one holds already.
V3 hold_beside(const GripThing *t, const Hold *o, const Hand *h, const V3 *near) {
    const GripShape *s = &o->grip.shape;
    V3 a = s->ways[0];
    // How far it goes on past the hand each way.
    float ends[2] = {0.f, 0.f}, gap = (o->hand->wide + h->wide) * 0.56f;
    for (size_t i = 0; i < t->dots.n; i++) { float x = dot(sub(t->dots.p[i], s->at), a); ends[0] = leastf(ends[0], x); ends[1] = mostf(ends[1], x); }
    // On the handle, if that has room for another one.
    if (t->has_handle) {
        const GripHandle *k = &t->handle;
        float x = dot(sub(add(k->at, mul(k->way, k->ends[0])), s->at), a), y = dot(sub(add(k->at, mul(k->way, k->ends[1])), s->at), a), lo = leastf(leastf(x, y), 0.f), hi = mostf(mostf(x, y), 0.f);
        if (mostf(hi, -lo) > gap + h->wide * 0.3f) { ends[0] = lo; ends[1] = hi; }
    }
    float side = -ends[0] < ends[1] ? -1.f : 1.f;
    // Where there is room both ways, the side of the arm that comes.
    if (near && leastf(ends[1], -ends[0]) > gap + h->wide * 0.5f) side = signf(dot(sub(*near, s->at), a));
    float room = side < 0.f ? -ends[0] : ends[1];
    bool long_ = ends[1] - ends[0] > 1.1f;
    float d = long_ && room > 0.42f ? 0.42f * side : room > gap + h->wide * 0.3f ? gap * side : mostf(ends[1], -ends[0]) > gap + h->wide * 0.3f ? -gap * side : 0.f;
    return add(s->at, mul(a, d));
}
static bool one(Mem *mem, Mem *m, Figure *f, const RHoldRecipe *r, const HoldHelp *help, Hold *out, const char **why) {
    const char *name = member_text(m, r->hand), *what = r->what.is ? member_text(m, r->what.v) : NULL;
    size_t joint = hand_joint(m, f, name), holder = NO_BONE, top;
    size_t cap = 0;
    Hand *hand = mem_grow(mem, NULL, &cap, 1, sizeof *hand);
    if (joint == NO_BONE) { if (fingers_of(mem, f, name, (Ids){0}, hand, why)) *why = "no such hand"; return false; }
    if (r->pose.is) {
        Digits d;
        if (!fingers_of(mem, f, name, (Ids){0}, hand, why)) return false;
        if (!fingers_ready(member_text(m, r->pose.v), &d)) {
            const char *all = "";
            for (int i = 0; i < 12; i++) all = rig_words(m, "%s%s%s", all, i ? ", " : "", fingers_READY[i]);
            *why = rig_words(m, "no hand pose named %s; there are %s", member_text(m, r->pose.v), all);
            return false;
        }
        *out = (Hold){.hand = hand, .digits = d, .always = true};
        return true;
    }
    Flags under = sockets(m, f, joint), is = {0};
    Ats by = rigid(m, f, what ? (Flags){0} : under);
    const Ids *plate = member_layer(&f->mesh, "plate"), *part = member_layer(&f->mesh, "part"), *mat = member_layer(&f->mesh, "mat");
    // A gauntlet's cuff and the lames on its fingers have bones of their own under the hand, and are worn all the same.
    if (plate && !what) for (size_t t = 0; t < by.n && t < plate->n; t++) if (plate->p[t] > 0) by.p[t] = NO_BONE;
    // What hangs on a socket is held; a plate or a ring on the hand itself is worn, unless nothing else is there.
    bool socketed = false;
    for (size_t t = 0; t < by.n; t++) socketed |= by.p[t] != NO_BONE && under.p[by.p[t]];
    size_t bone = what ? rig_joint(f, what) : NO_BONE;
    for (size_t t = 0; t < by.n; t++) {
        size_t j = by.p[t];
        bool yes = false;
        if (j == NO_BONE) {}
        else if (!what) yes = under.p[j] || (!socketed && j == joint);
        else if (bone != NO_BONE) yes = rig_under(f, j, bone);
        else yes = (part && AT(*part, t) < f->parts.n && !strcmp(f->parts.p[part->p[t]], what)) || (mat && AT(*mat, t) < f->mats.n && !strcmp(f->mats.p[mat->p[t]], what));
        PUSH(m, is, yes);
        if (yes && holder == NO_BONE) holder = j;
    }
    if (holder == NO_BONE) {
        if (!what) { *why = rig_words(m, "%s holds nothing: f.socket(\"grip_r\", \"hand_r\"), then f.add(solid, mat, at=\"grip_r\"), before grip()", f->joints.p[joint].name); return false; }
        Words held = {0};
        for (size_t t = 0; t < by.n; t++) {
            if (by.p[t] == NO_BONE) continue;
            const char *n = f->joints.p[by.p[t]].name;
            size_t at = 0;
            while (at < held.n && strcmp(held.p[at], n) < 0) at++;
            if (at < held.n && !strcmp(held.p[at], n)) continue;
            PUSH(m, held, n);
            for (size_t k = held.n - 1; k > at; k--) held.p[k] = held.p[k - 1];
            held.p[at] = n;
        }
        const char *near = help->near.near ? help->near.near(help->near.of, what, held.p, held.n) : NULL;
        *why = rig_words(m, "grip(): nothing hangs on a bone or is of a material named %s%s%s%s", what, near ? "; did you mean " : "", near ? near : "", near ? "?" : "");
        return false;
    }
#define MINE(j) ((j) == joint || under.p[j])
    // The bone nearest the hand of those it is made of holds it all.
    for (top = holder;;) { size_t up = f->joints.p[top].parent; if (up == NO_BONE || up == joint || !MINE(up)) break; top = up; }
    Pose g = rig_stands(m, f);
    Ids not = {0};
    for (size_t t = 0; part && t < is.n; t++) if (is.p[t]) PUSH(m, not, part->p[t]);
    if (not.n) qsort(not.p, not.n, sizeof *not.p, by_number);
    size_t kept = 0;
    for (size_t i = 0; i < not.n; i++) if (!kept || not.p[kept - 1] != not.p[i]) not.p[kept++] = not.p[i];
    not.n = kept;
    if (!fingers_of(mem, f, name, not, hand, why)) return false;
    if (hand->skin.n < 12 || !fingers_has_fingers(hand)) { *why = rig_words(m, "%s has no fingers to close: skeleton(fingers=True), or human()", f->joints.p[joint].name); return false; }
    Mesh mesh = faces(m, f, is);
    GripThing thing;
    if (!grip_thing(m, &mesh, &thing)) { *why = "grip(): it has no surface"; return false; }
    bool follows = !MINE(holder);
    Trs base = AT(g, follows ? holder : top);
    if (!follows && top == joint) base = trs_at(grip_middle(&thing));
    GripAsk ask = {.roll = (float)r->roll, .flip = r->flip, .has_up = true, .now = trs_at(mul(hand->rest.t, -1.f)), .seat = r->seat};
    if (r->kind.is) { ask.has_kind = true; ask.kind = (GripKind)r->kind.v; }
    if (r->axis.is) { ask.has_axis = true; ask.axis = quat_turn(base.r, v3((float)r->axis.v.c[0], (float)r->axis.v.c[1], (float)r->axis.v.c[2])); }
    if (r->ahead.is) { ask.has_ahead = true; ask.ahead = quat_turn(base.r, v3((float)r->ahead.v.c[0], (float)r->ahead.v.c[1], (float)r->ahead.v.c[2])); }
    if (r->trigger.is) { ask.has_trigger = true; ask.trigger = trs_point(&base, v3((float)r->trigger.v.c[0], (float)r->trigger.v.c[1], (float)r->trigger.v.c[2])); }
    ask.up = quat_turn(AT(g, holder).r, holder == joint ? v3(0.f, -1.f, 0.f) : ZWAY);
    const Hold *other = NULL;
    for (size_t i = 0; i < f->holds.n && !other; i++) { const Hold *o = f->holds.p[i]; if (o->has_on && (o->joint == holder || rig_under(f, holder, o->joint))) other = o; }
    if (r->at.is) ask.at = trs_point(&base, v3((float)r->at.v.c[0], (float)r->at.v.c[1], (float)r->at.v.c[2]));
    // Beside the hand that holds it, away from its long end.
    else if (other && follows) ask.at = hold_beside(&thing, other, hand, NULL);
    else {
        // In plates it is broader by those on its first and its last finger, and keeps clear of a guard by as much.
        bool plated = false;
        if (plate && thing.has_handle) { Ats on = rigid(m, f, (Flags){0}); for (size_t t = 0; t < on.n && t < plate->n; t++) plated |= plate->p[t] > 0 && on.p[t] != NO_BONE && on.p[t] != joint && rig_under(f, on.p[t], joint); }
        ask.at = thing.has_handle ? grip_place(&thing.handle, base.t, hand->wide + (plated ? 0.024f * hand->k : 0.f)) : base.t;
    }
    if (follows) ask.other = other;
    Grip grip = grip_close(m, hand, &thing, &ask);
    if (!follows) {
        // The thing goes into the palm, and the bone it hangs on.
        Trs at = trs_at(hand->rest.t), way = trs_then(&at, &grip.held);
        Flags verts = {0}, with = {0};
        SIZED(m, verts, f->mesh.at.n);
        FILL(verts, 0);
        for (size_t t = 0; t < is.n; t++) if (is.p[t]) for (size_t k = f->mesh.from.p[t]; k < f->mesh.from.p[t + 1]; k++) AT(verts, AT(f->mesh.corners, k)) = 1;
        V3s pos = {0};
        for (size_t i = 0; i < f->mesh.at.n; i++) PUSH(mem, pos, verts.p[i] ? trs_point(&way, f->mesh.at.p[i]) : f->mesh.at.p[i]);
        const Layer *l = mesh_layer(&f->mesh, "normal");
        if (l && l->data.kind == OF_V3) {
            Data n = {.kind = OF_V3};
            for (size_t i = 0; i < l->data.v3.n && i < f->mesh.corners.n; i++) PUSH(mem, n.v3, verts.p[f->mesh.corners.p[i]] ? quat_turn(way.r, l->data.v3.p[i]) : l->data.v3.p[i]);
            mesh_set(mem, &f->mesh, "normal", BY_CORNER, &n);
        }
        f->mesh.at = pos;
        for (size_t j = 0; j < f->joints.n; j++) PUSH(m, with, rig_under(f, j, top));
        if (help->sways.goes) help->sways.goes(help->sways.of, mem, f, &way, with);
        if (top != joint) { Trs to = trs_then(&way, &g.p[top]); f->joints.p[top].rest = trs_from(&to, &g.p[joint]); }
        grip.shape = grip_shape_moved(&grip.shape, &way);
        // As it now is: just where it is at rest.
        grip.held = ask.now;
    }
    const char *of = holder != joint ? f->joints.p[holder].name : not.n && not.p[0] < f->parts.n ? f->parts.p[not.p[0]] : "";
    *out = (Hold){.hand = hand, .digits = grip.digits, .has_on = true, .grip = grip, .joint = holder, .follows = follows, .name = rig_words(mem, "%s", of), .always = true};
    return true;
}
/// Hands that hold what hangs on them first: another may go on the same thing.
bool hold_add(Mem *mem, Figure *f, const RHoldRecipe *const *all, size_t n, const HoldHelp *help, size_t *at, const char **why) {
    Mem own, *m = &own;
    mem_open(m);
    Ats order = {0};
    for (int late = 0; late < 2; late++) for (size_t i = 0; i < n; i++) {
        bool first = !all[i]->what.is;
        if (!first) {
            size_t h = hand_joint(m, f, member_text(m, all[i]->hand)), j = rig_joint(f, member_text(m, all[i]->what.v));
            first = h != NO_BONE && (j == NO_BONE || rig_under(f, j, h));
        }
        if (first != (late == 1)) PUSH(m, order, i);
    }
    bool ok = true;
    for (size_t i = 0; i < order.n && ok; i++) {
        size_t cap = 0;
        Hold *h = mem_grow(mem, NULL, &cap, 1, sizeof *h);
        const char *said = "";
        ok = one(mem, m, f, all[order.p[i]], help, h, &said);
        if (!ok) { *at = order.p[i]; *why = rig_words(mem, "%s", said); break; }
        Holds next = {0};
        for (size_t k = 0; k < f->holds.n; k++) if (f->holds.p[k]->hand->side != h->hand->side) PUSH(mem, next, f->holds.p[k]);
        PUSH(mem, next, h);
        f->holds = next;
    }
    if (ok) {
        Holds next = {0};
        for (int follows = 0; follows < 2; follows++) for (size_t k = 0; k < f->holds.n; k++) if ((f->holds.p[k]->has_on && f->holds.p[k]->follows) == (follows == 1)) PUSH(mem, next, f->holds.p[k]);
        f->holds = next;
    }
    mem_close(m);
    return ok;
}
bool hold_hung(Mem *mem, const Figure *f, size_t bone, Mesh *out) {
    Mem own;
    mem_open(&own);
    Ats by = rigid(&own, f, (Flags){0});
    Flags is = {0};
    for (size_t t = 0; t < by.n; t++) PUSH(&own, is, by.p[t] != NO_BONE && rig_under(f, by.p[t], bone));
    Mesh o = faces(mem, f, is);
    mem_close(&own);
    *out = o;
    return faces_of(&o) > 0;
}

// ---- laid on a clip
float hold_onto(const Hold *h, const Figure *f, Pose rest, Pose p, float by) {
    float off = 0.f;
    if (by <= 0.f) return off;
    if (h->has_on && h->follows) {
        size_t j = h->hand->joint, line[3];
        Trs now = member_at(f, p, h->joint), was = trs_from(&TRS_HERE, &AT(rest, h->joint));
        now = trs_then(&now, &was);
        Trs to = grip_hand_at(h->hand, &h->grip.held, &now);
        if (member_of(f, j, line)) {
            member_bend(f, p, line, to.t, NULL, by, 0.f);
            member_turned(f, p, j, to.r, by);
            off = len(sub(member_at(f, p, j).t, to.t));
        }
    }
    float each[5] = {by, by, by, by, by};
    fingers_onto(h->hand, f, rest, p, &h->digits, each);
    return off;
}
/// The arm that holds a thing for two brought so near that the other hand reaches it.
static void nearer(const Figure *f, const Hold *h, Pose rest, Pose p, float by) {
    size_t arm[3], line[3];
    if (!member_of(f, h->hand->joint, arm)) return;
    const Hold *main_ = NULL;
    for (size_t i = 0; i < f->holds.n && !main_; i++) { const Hold *o = f->holds.p[i]; if (o->hand->side != h->hand->side && rig_under(f, h->joint, o->hand->joint)) main_ = o; }
    if (!main_ || !member_of(f, main_->hand->joint, line)) return;
    const Trs own[3] = {AT(p, line[0]), AT(p, line[1]), AT(p, line[2])};
    float long_ = (len(sub(AT(rest, arm[1]).t, AT(rest, arm[0]).t)) + len(sub(AT(rest, arm[2]).t, AT(rest, arm[1]).t))) * 0.985f;
    for (int n = 0; n < 4; n++) {
        Trs now = member_at(f, p, h->joint), was = trs_from(&TRS_HERE, &AT(rest, h->joint));
        now = trs_then(&now, &was);
        V3 way = sub(member_at(f, p, arm[0]).t, grip_hand_at(h->hand, &h->grip.held, &now).t);
        float over = len(way) - long_;
        if (over < 1e-4f) break;
        member_bend(f, p, line, add(member_at(f, p, line[2]).t, mul(unit(way), over * 1.15f)), NULL, 1.f, 0.f);
    }
    // While the hand is on its way to it, only as much as it has it.
    for (int k = 0; by < 1.f && k < 3; k++) AT(p, line[k]) = trs_mix(&own[k], &AT(p, line[k]), soft01f(by));
}
static float freed(const Clip *c, size_t side, size_t i) { for (size_t k = 0; k < c->free.n; k++) if (c->free.p[k].side == side) return i < c->free.p[k].by.n ? c->free.p[k].by.p[i] : 0.f; return 0.f; }
bool hold_both(const Figure *f) {
    for (size_t i = 0; i < f->holds.n; i++) if (f->holds.p[i]->has_on && f->holds.p[i]->follows) return true;
    return false;
}
void hold_alone(Mem *m, const Figure *f, Clip *c, unsigned threads) {
    Doll d;
    const char *why;
    float off, when;
    if (!hold_both(f) && f->holds.n && doll_new(m, f, &d, &why)) grasp_clear(m, f, &d, c, threads, &off, &when);
}
void hold_kept(const Figure *f, Clip *c, Poses was) {
    for (size_t k = 0; k < f->holds.n; k++) {
        const Hold *h = f->holds.p[k];
        size_t line[3];
        if (!h->has_on || !member_of(f, h->hand->joint, line)) continue;
        for (size_t i = 0; i < c->frames.n; i++) { Trs *t = &AT(c->frames.p[i], line[0]); *t = trs_mix(&AT(was.p[i], line[0]), t, clamp01f(freed(c, h->hand->side, i))); }
    }
}
/// The most of what is told near a frame, less the further off it is: what is needed at one moment is come to and left again in time.
static float in_time(const Floats *need, const Clip *c, size_t i, size_t reach) {
    size_t n = need->n, whole_ = c->looped && n > 1 ? n - 1 : 0;
    float o = 0.f;
    for (size_t k = 0; k < 2 * reach + 1; k++) {
        size_t at = i + k + whole_ * (reach / (whole_ ? whole_ : 1) + 1);
        if (at < reach || (!whole_ && at - reach >= n)) continue;
        at -= reach;
        if (whole_) at %= whole_;
        float x = 1.f - fabsf((float)k - (float)reach) / (float)(reach + 1);
        o = mostf(o, need->p[at] * x * x * (3.f - 2.f * x));
    }
    return o;
}
/// What is long in a hand, a sword and its pommel, does not go into the floor when the body goes down with it or its arm swings low: the hand turns
/// it up, and goes up itself where that is not enough.
static void kept_over(Mem *m, const Figure *f, const Doll *d, Clip *c, int k) {
    const DollHand *h = &d->hands[k];
    size_t n = c->frames.n, line[3], reach = place(ceilf(0.22f * sqrtf(d->size) * c->fps));
    if (!h->has_long || !d->has_arm[k] || !member_of(f, d->arms[k][2], line)) return;
    float floor = roamed_stands(c), thick = 0.03f * d->size, l[3] = {mostf(h->long_[0], 0.01f * d->size), mostf(h->long_[1], 0.01f * d->size), 0.f};
    Quat back = quat_inv(AT(d->rest, line[2]).r);
    Floats lows = {0}, in[3] = {{0}};                                       // for either end and for the hand itself, how far it is in
    SIZED(m, lows, n);
    for (int e = 0; e < 3; e++) SIZED(m, in[e], n);
    bool any = false;
    for (size_t i = 0; i < n; i++) {
        Pose p = c->frames.p[i];
        Trs g = member_at(f, p, line[2]);
        Quat q = quat_mul(g.r, back);
        V3 at = add(g.t, quat_turn(q, h->grip)), way = quat_turn(q, h->blade);
        // Where a foot stands lower than that, on stairs or on a hill, the ground is there.
        lows.p[i] = floor;
        for (int s = 0; s < 2; s++) { float z = member_at(f, p, d->legs[s][2]).t.c[2] - AT(d->rest, d->legs[s][2]).t.c[2]; if (z < floor - 0.1f * d->size) lows.p[i] = leastf(lows.p[i], z); }
        for (int e = 0; e < 3; e++) {
            in[e].p[i] = freed(c, (size_t)k, i) > 0.5f ? 0.f : mostf(lows.p[i] + thick * (e == 2 ? 1.5f : 1.f) - at.c[2] - way.c[2] * (e == 1 ? -l[1] : l[e]), 0.f);
            any |= in[e].p[i] > 0.f;
        }
    }
    for (size_t i = 0; any && i < n; i++) {
        float up[3];
        for (int e = 0; e < 3; e++) up[e] = in_time(&in[e], c, i, reach);
        // A turn of some twenty degrees does it for most; only what is more than that lifts the hand, for an arm that hangs all but straight throws its
        // elbow far out for a little of that.
        float raise = mostf(mostf(mostf(up[0] - 0.36f * l[0], up[1] - 0.36f * l[1]), up[2]), 0.f);
        if (up[0] <= 0.f && up[1] <= 0.f && raise <= 0.f) continue;
        Pose p = c->frames.p[i];
        Trs g = member_at(f, p, line[2]);
        V3 to = g.t;
        to.c[2] += raise;
        member_bend(f, p, line, to, NULL, 1.f, 0.f);
        // Turned up as much as is left after the hand went up, and never so far that its other end is in.
        Quat q = quat_mul(g.r, back);
        V3 way = quat_turn(q, h->blade), side = v3(way.c[0], way.c[1], 0.f);
        // One that points all but straight down goes out to its own side, away from the body.
        side.c[0] += 0.4f * SIDE_OF(k) * mostf(0.4f - len(side), 0.f);
        float went = member_at(f, p, line[2]).t.c[2] - g.t.c[2], off = g.t.c[2] + went + quat_turn(q, h->grip).c[2] - lows.p[i] - thick, z = way.c[2];
        z += mostf(up[0] - went, 0.f) / l[0];
        z -= mostf(up[1] - went, 0.f) / l[1];
        z = off < 0.f ? 0.f : withinf(z, -off / l[0], off / l[1]);
        z = withinf(z, -0.99f, 0.99f);
        float flat = len(side);
        if (fabsf(z - way.c[2]) < 1e-5f || flat < 1e-4f) continue;
        V3 on = add(mul(side, sqrtf(1.f - z * z) / flat), v3(0.f, 0.f, z));
        member_turned(f, p, line[2], quat_norm(quat_mul(quat_between(way, unit(on)), g.r)), 1.f);
    }
}
void hold_drive(Mem *mem, const Figure *f, Clip *c, bool acted, float fist, unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    Pose rest = rig_stands(m, f);
    loose_lay(mem, f, c, rest, fist, true);
    size_t n = c->frames.n;
    // A clip that knows nothing of a thing for two hands swings it at its side: it is brought before the body.
    for (size_t k = 0; k < f->holds.n; k++) {
        const Hold *h = f->holds.p[k];
        if (!h->has_on || !h->follows) continue;
        bool lost = false;
        for (size_t i = 0, step = n / 24 ? n / 24 : 1; i < n && !lost; i += step) lost = freed(c, h->hand->side, i) < 0.01f && hold_onto(h, f, rest, member_copy(m, c->frames.p[i]), 1.f) > 0.03f;
        Doll d;
        const char *why;
        if (lost && !acted && doll_new(m, f, &d, &why)) {
            // Where a hand lets go for a while, to climb, only as much as it has it, and where it does reach it is left as it is.
            Floats much = {0};
            SIZED(m, much, n);
            FILL(much, 1.f);
            const int64_t wide = c->free.n ? (int64_t)(0.12f * c->fps) + 1 : 0;
            for (size_t i = 0; i < n && wide; i++) much.p[i] = clamp01f((hold_onto(h, f, rest, member_copy(m, c->frames.p[i]), 1.f) - 0.02f) / 0.04f) * (1.f - freed(c, h->hand->side, i));
            for (size_t i = 0; i < n; i++) {
                float by = wide ? 0.f : 1.f;
                for (int64_t q = -wide; wide && q <= wide; q++) by += AT(much, (size_t)within((double)((int64_t)i + q), 0., (double)(n - 1))) / (float)(2 * wide + 1);
                if (!(by > 0.f)) continue;
                const Pose was = member_copy(m, c->frames.p[i]);
                doll_carry(&d, c->frames.p[i]);
                for (size_t j = 0; j < was.n && by < 1.f; j++) AT(c->frames.p[i], j) = trs_mix(&was.p[j], &AT(c->frames.p[i], j), by);
            }
        }
        for (size_t i = 0; i < n; i++) if (freed(c, h->hand->side, i) < 1.f) nearer(f, h, rest, c->frames.p[i], 1.f - freed(c, h->hand->side, i));
        break;
    }
    Doll body;
    const char *none;
    bool has = false;
    for (size_t k = 0; k < f->holds.n; k++) has |= f->holds.p[k]->has_on && !f->holds.p[k]->follows;
    has = has && doll_new(m, f, &body, &none);
    if (has) for (int k = 0; k < 2; k++) kept_over(m, f, &body, c, k);
    float far = 0.02f, when = 0.f;
    const char *who = NULL;
    for (size_t k = 0; k < f->holds.n; k++) for (size_t i = 0; i < n; i++) {
        const Hold *h = f->holds.p[k];
        float by = 1.f - freed(c, h->hand->side, i), off = hold_onto(h, f, rest, c->frames.p[i], by);
        if (by > 0.99f && off > far) { far = off; when = (float)i / c->fps; who = AT(f->joints, h->hand->joint).name; }
    }
    if (has && hold_both(f) && grasp_clear(mem, f, &body, c, threads, &far, &when)) {
        who = NULL;
        for (size_t k = 0; k < f->holds.n && far > 0.02f; k++) if (f->holds.p[k]->has_on && f->holds.p[k]->follows) who = AT(f->joints, f->holds.p[k]->hand->joint).name;
    }
    if (who) ADDED(mem, c->notes, rig_words(mem, "%s cannot reach what it holds with the other hand: %.0f cm short at %.2f s; hold it nearer the body, or let go with hand(\"%s\", \"relaxed\", start, end)", who, (double)(far * 100.f), (double)when, who));
    mem_close(m);
}
Pose hold_standing(Mem *mem, const Figure *f) {
    Mem own, *m = &own;
    mem_open(m);
    Pose p = rig_rest(mem, f), rest = rig_stands(m, f);
    bool two = false;
    for (size_t k = 0; k < f->holds.n; k++) two |= f->holds.p[k]->has_on && f->holds.p[k]->follows;
    Doll d;
    const char *why;
    two = two && doll_new(m, f, &d, &why);
    if (two) doll_carry(&d, p);
    for (size_t k = 0; k < f->holds.n; k++) hold_onto(f->holds.p[k], f, rest, p, 1.f);
    float off, when;
    if (two) grasp_clear(m, f, &d, &(Clip){.fps = 30.f, .frames = {&p, 1, 1}}, 1, &off, &when);
    mem_close(m);
    return p;
}
/// Each hold in a line.
Words hold_said(Mem *m, const Figure *f) {
    Words out = {0};
    for (size_t k = 0; k < f->holds.n; k++) {
        const Hold *h = f->holds.p[k];
        if (!h->has_on) continue;
        const Grip *g = &h->grip;
        const char *off = "";
        for (int i = 0, n = 0; i < 5; i++) if (g->off[i].is) off = rig_words(m, "%s%s%s %s%.1f", off, n++ ? ", " : "", fingers_DIGITS[i], g->off[i].deep > 0.f ? "-" : "", (double)((g->off[i].deep > 0.f ? g->off[i].deep : g->off[i].near) * 1000.f));
        PUSH(m, out, rig_words(m, "%s on %s: %s, %.0f x %.0f mm thick; skin off it in mm: %s", AT(f->joints, h->hand->joint).name, h->name, grip_KINDS[g->kind], (double)(g->shape.half[1] * 2000.f), (double)(g->shape.half[2] * 2000.f), off));
    }
    return out;
}
/// What is wrong with how they hold.
void hold_check(Mem *m, const Figure *f, RigFindings *out) {
    for (size_t k = 0; k < f->holds.n; k++) {
        const Hold *h = f->holds.p[k];
        if (!h->has_on) continue;
        const char *name = AT(f->joints, h->hand->joint).name;
        Words of = {0};
        PUSH(m, of, name);
        float near;
        if (grip_missed(&h->grip, h->hand->k, &near)) {
            PUSH(m, *out, (RigFinding){"grip", true, rig_words(m, "%s holds nothing: no finger touches %s, the nearest is %.0f mm off it", name, h->name, (double)(near * 1000.f)), "take it where it is thick enough to hold: grip(at=(x, y, z)) in the thing's own axes, metres; or kind= for what it is", of, false});
            continue;
        }
        const char *w = grip_wrong(m, &h->grip, h->hand->k);
        if (!w) continue;
        const float *half = h->grip.shape.half;
        PUSH(m, *out, (RigFinding){"grip", false, rig_words(m, "%s on %s (%s, %.0f mm thick there): %s", name, h->name, grip_KINDS[h->grip.kind], (double)((half[1] + half[2]) * 1000.f), w), "take it at a slimmer place with grip(at=), or say how with kind=\"power\", \"hook\", \"pinch\", \"ball\"", of, false});
    }
}
