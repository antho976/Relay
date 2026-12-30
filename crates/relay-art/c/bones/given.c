// Joints the maker has himself: his names, his places, what hangs on what. Only the flesh round them is found: each limb of his is a row as one that was
// found would be (lines.c), and the last bone of each goes on to where what it holds ends, so that hold.c treats both alike.
#include <float.h>
#include "bones/in.h"

typedef struct { const BonesJoints *all; Ats up; Ats next; Flags row; const BonesSolid *s; } Given;       // up: its parent; next: the joint its limb goes on to; row: a limb begins at it

static float deep(const BonesSolid *s, V3 p) { const uint32_t v = bones_cube(s, p); return mostf(v == NOWHERE ? 1.f : AT(s->deep, v), 1.f) * s->cell; }
static V3 joint_at(const Given *g, size_t i) { return AT(*g->all, i).at; }
/// Whose parts of the body are whose: each cube goes to the bone nearest through the flesh. What the last bone of a limb has reaches so far.
static V3s ends(Mem *m, const Given *g, size_t top) {
    const BonesSolid *s = g->s; const size_t n = g->all->n; Floats far = {0}, best = {0}; Ids of = {0}; BonesDues due = {0}; V3s o = {0}, tip = {0};
    SIZED(m, far, s->at.n); FILL(far, FAR_OFF); SIZED(m, of, s->at.n); FILL(of, NOWHERE); SIZED(m, best, n); FILL(best, 1.5f * s->cell);
    for (size_t i = 0; i < n; i++) {
        const size_t p = g->up.p[i]; const V3 a = p == NO_BONE || (p == top && top != NO_BONE) ? joint_at(g, i) : joint_at(g, p), b = joint_at(g, i); const size_t many = (size_t)(len(sub(b, a)) / s->cell * 2.f) + 1;
        const V3 d = unit(sub(b, a)); PUSH(m, o, add(b, mul(len(d) > 0.5f ? d : v3(0.f, 0.f, 1.f), 1.5f * s->cell)));
        if (i == top) continue;
        for (size_t k = 0; k <= many; k++) {
            const V3 q = lerp(a, b, (float)k / (float)many); const uint32_t v = bones_cube(s, q); const float is = v == NOWHERE ? 0.f : -s->deep.p[v];
            if (v == NOWHERE || len(sub(s->at.p[v], q)) > 2.f * s->cell || !(is < far.p[v])) continue;
            far.p[v] = is; of.p[v] = (uint32_t)(k == many ? i : p); bones_due(m, &due, (BonesDue){is, v});
        }
    }
    while (due.n) {
        const BonesDue x = bones_soonest(&due);
        if (x.far > far.p[x.v]) continue;
        for (int k = 0; k < 27; k++) {
            const uint32_t to = k == 13 ? NOWHERE : bones_next(s, x.v, k); const float d = x.far + bones_STEP[k];
            if (to != NOWHERE && d < AT(far, to)) { far.p[to] = d; of.p[to] = of.p[x.v]; bones_due(m, &due, (BonesDue){d, to}); }
        }
    }
    for (size_t i = 0; i < n; i++) PUSH(m, tip, o.p[i]);
    for (size_t v = 0; v < s->at.n; v++) {
        const uint32_t i = of.p[v];
        if (i == NOWHERE || g->next.p[i] != NO_BONE) continue;
        const V3 r = sub(s->at.p[v], joint_at(g, i)), d = unit(sub(o.p[i], joint_at(g, i))); const float is = len(r) + 0.5f * dot(r, d);
        if (is > best.p[i]) { best.p[i] = is; tip.p[i] = s->at.p[v]; }
    }
    return tip;
}
/// The joint a limb goes on to: the one straightest ahead, not one of a pair to its sides.
static void led(Mem *m, Given *g, size_t top) {
    const size_t n = g->all->n;
    SIZED(m, g->next, n); FILL(g->next, NO_BONE); SIZED(m, g->row, n); FILL(g->row, 1);
    for (size_t i = 0; i < n; i++) {
        const V3 was = g->up.p[i] == NO_BONE || g->up.p[i] == top ? v3(0.f, 0.f, 0.f) : unit(sub(joint_at(g, i), joint_at(g, g->up.p[i]))); float best = -FLT_MAX;
        for (size_t k = 0; k < n && i != top; k++) {
            if (g->up.p[k] != i) continue;
            const V3 d = sub(joint_at(g, k), joint_at(g, i)); const char *twin = rig_twin(m, g->all->p[k].name); float is = dot(was, unit(d));
            for (size_t q = 0; twin && q < n; q++) if (g->up.p[q] == i && !strcmp(g->all->p[q].name, twin)) is -= 4.f;
            if (is > best) { best = is; g->next.p[i] = k; }
        }
        if (g->next.p[i] != NO_BONE) g->row.p[g->next.p[i]] = 0;
    }
}
static bool sound(Mem *m, const BonesJoints *l, Ats *up, size_t *top, const char **why) {
    const size_t n = l->n;
    if (!n || n > 1000) { *why = n ? "joints: more than a thousand" : "joints: there are none"; return false; }
    *top = NO_BONE;
    for (size_t i = 0; i < n; i++) {
        const BonesJoint *x = &l->p[i]; size_t on = NO_BONE;
        for (int k = 0; k < 3; k++) if (!(fabsf(x->at.c[k]) < 1e6f)) { *why = rig_words(m, "joints: %s is nowhere", x->name); return false; }
        for (size_t k = 0; k < n; k++) { if (k != i && !strcmp(l->p[k].name, x->name)) { *why = rig_words(m, "joints: %s is the name of two", x->name); return false; } if (x->on && !strcmp(l->p[k].name, x->on)) on = k; }
        if (x->on && on == NO_BONE) { *why = rig_words(m, "joints: %s hangs on %s, which is none of them", x->name, x->on); return false; }
        if (!x->on && *top != NO_BONE) { *why = rig_words(m, "joints: %s and %s hang on nothing: all but one hang on another", l->p[*top].name, x->name); return false; }
        if (!x->on) *top = i;
        PUSH(m, *up, on);
    }
    for (size_t i = 0; i < n; i++) { size_t k = i, left_ = n + 1; while (k != NO_BONE && left_--) k = up->p[k]; if (k != NO_BONE) { *why = rig_words(m, "joints: %s hangs on itself, by way of %s", l->p[i].name, l->p[i].on); return false; } }
    return true;
}
bool bones_given(Mem *to, const Mesh *mesh, BonesJoints all, unsigned threads, BonesFound *out, const char **why) {
    Mem own, *m = &own; BonesFound b = {0}; Given g = {.all = &all, .s = &b.solid}; size_t first = NO_BONE, top; bool ok = false; Ats at = {0};
    mem_open(m);
    if (!sound(m, &all, &g.up, &first, why) || !bones_solid(m, mesh, 0, threads, &b.solid, why)) goto over;
    const BonesSolid *s = &b.solid;
    // The first may stand on the floor, or beside the body, and hold nothing: a root.
    top = NO_BONE;
    for (size_t i = 0; i < all.n; i++) {
        float near = FAR_OFF; V3 q = v3(0.f, 0.f, 0.f);
        if (bones_cube(s, all.p[i].at) != NOWHERE && !(i == first && !strcasecmp(all.p[i].name, "root"))) continue;
        for (size_t v = 0; v < s->at.n; v++) if (len(sub(s->at.p[v], all.p[i].at)) < near) { near = len(sub(s->at.p[v], all.p[i].at)); q = s->at.p[v]; }
        if (i == first && all.n > 1) { top = i; continue; }
        if (near < 0.08f * s->size) continue;
        *why = rig_words(m, "joints: %s at (%.3g, %.3g, %.3g) is %.3g m outside of the shape; the nearest of it is at (%.3g, %.3g, %.3g). Metres, Z up", all.p[i].name, (double)all.p[i].at.c[0], (double)all.p[i].at.c[1], (double)all.p[i].at.c[2], (double)near, (double)q.c[0], (double)q.c[1], (double)q.c[2]);
        goto over;
    }
    led(m, &g, top);
    b.alike = bones_alike(s, &b.mid);
    const V3s end = ends(m, &g, top); Ats row = {0}, spot = {0}; Floats far = {0};
    SIZED(m, row, all.n); FILL(row, NO_BONE); SIZED(m, spot, all.n); FILL(spot, 0); SIZED(m, far, all.n); FILL(far, 0.f);
    // A limb after the one it hangs on.
    for (size_t left_ = 1; left_;) {
        left_ = 0;
        for (size_t i = 0; i < all.n; i++) {
            const size_t up = g.up.p[i]; BonesRow r = {.name = all.p[i].name, .said = true};
            if (i == top || !g.row.p[i] || row.p[i] != NO_BONE || (up != NO_BONE && up != top && row.p[up] == NO_BONE)) continue;
            if (up != NO_BONE && up != top) { r.on = row.p[up]; r.from = far.p[up]; }
            for (size_t j = i;; j = g.next.p[j]) {
                const bool last = g.next.p[j] == NO_BONE; const V3 p = all.p[j].at, q = last ? end.p[j] : all.p[g.next.p[j]].at;
                row.p[j] = b.rows.n; spot.p[j] = r.at.n;
                for (int k = 0; k < 8 + last; k++) { const V3 x = lerp(p, q, (float)k / 8.f); PUSH(m, r.at, x); PUSH(m, r.wide, deep(s, x)); PUSH(m, r.joints, k ? 0.f : 1.f); PUSH(m, r.names, k ? NULL : all.p[j].name); }
                r.tip = q;
                if (last) break;
            }
            bones_measure(m, &r);
            for (size_t j = i; j != NO_BONE; j = g.next.p[j]) far.p[j] = AT(r.far, spot.p[j]);
            PUSH(m, b.rows, r);
            left_++;
        }
    }
    if (!b.rows.n) { *why = "joints: none of them is in the body"; goto over; }
    if (!bones_finish(m, &(BonesAsk){0}, &b, why)) goto over;
    // No bones but his: no tips, and his own root where he put it.
    b.joints.n -= b.rows.n - 1;
    SIZED(m, at, b.joints.n); FILL(at, NO_BONE);
    for (size_t j = 1; j < b.joints.n; j++) for (size_t i = 0; i < all.n; i++) if (i != top && !strcmp(all.p[i].name, b.joints.p[j].name)) at.p[j] = i;
    if (top != NO_BONE) { at.p[0] = top; b.joints.p[0].name = all.p[top].name; b.joints.p[0].rest = trs_at(all.p[top].at); }
    for (size_t j = 1; j < b.joints.n; j++) {
        const size_t up = g.up.p[AT(at, j)]; size_t k = 0;
        for (size_t i = 0; i < b.joints.n; i++) if (up != NO_BONE && at.p[i] == up) k = i;
        b.joints.p[j].parent = k;
        b.joints.p[j].rest = trs_at(sub(all.p[at.p[j]].at, at.p[k] == NO_BONE ? b.joints.p[0].rest.t : all.p[at.p[k]].at));
    }
    b.notes.n = 0;
    if (top == NO_BONE) PUSH(m, b.notes, rig_words(m, "a bone \"%s\" was put on the floor under %s: a game moves the figure by it", b.joints.p[0].name, all.p[first].name));
    ok = true;
over:
    *out = b;
    if (!ok) *out = (BonesFound){0};
    MEM_KEEP(to, m, MEM_ROOT(*out), MEM_ROOT(*why));
    return ok;
}
