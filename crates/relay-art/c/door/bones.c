// Bones found in a mesh of the maker's own, or put where he says, and what holds each of its points (c/bones).
#include "door/door.h"
#include "bones/bones.h"

static bool place_of(const Tree *v, V3 *out) {
    if (v->kind != JSON_LIST || v->n != 3) return false;
    for (size_t k = 0; k < 3; k++) { double x; if (!jot_f64(jot_at(v, k), &x) || !(fabs(x) < 1e6)) return false; out->c[k] = (float)x; }
    return true;
}
const char *door_bones(Door *d) {
    Mem *m = d->m;
    const Mesh *of = &d->in.p[0].mesh;
    const Tree *at = jot_get(d->req, "at"), *many = jot_get(d->req, "bones"), *hard = jot_get(d->req, "hard"), *root = jot_get(d->req, "root");
    BonesAsk ask = {.only = jot_yes(jot_get(d->req, "only")), .parts = jot_yes(hard), .floor = true};
    for (size_t i = 0; at->kind == JSON_OBJECT && i < at->n; i++) {
        BonesSaid s = {.name = jot_word_of(m, at->p[i].key)};
        const Tree *is = at->p[i].is;
        V3 p;
        if (place_of(is, &p)) PUSH(m, s.at, p);
        else for (size_t k = 0; is->kind == JSON_LIST && k < is->n; k++) { if (!place_of(jot_at(is, k), &p)) { s.at.n = 0; break; } PUSH(m, s.at, p); }
        if (!s.at.n) return jot_fmt(m, "bones(at=): %s is a place (x, y, z), or a limb from joint to joint to its tip, [(x, y, z), ..]", s.name);
        PUSH(m, ask.said, s);
    }
    double x;
    if (jot_f64(many, &x)) { if (!(x >= 1. && x <= 64.)) return "bones(bones=) is how many in each limb, 1 to 64"; ask.each = (uint32_t)x; }
    for (size_t i = 0; many->kind == JSON_OBJECT && i < many->n; i++) { if (!jot_f64(many->p[i].is, &x) || !(x >= 1. && x <= 64.)) return "bones(bones=) is how many in each limb, 1 to 64"; PUSH(m, ask.many, ((BonesMany){jot_word_of(m, many->p[i].key), (uint32_t)x})); }
    const DoorNames drop = door_names(d, "drop"), stiff_of = door_names(d, "hard"), mats = door_names(d, "mats");
    for (size_t i = 0; i < drop.n; i++) PUSH(m, ask.drop, drop.p[i]);
    if (!jot_none(root)) { if (!place_of(root, &ask.root)) return "bones(root=) is a place, (x, y, z)"; ask.has_root = true; }
    // What stays whole is told by its material.
    Flags stiff = {0};
    if (stiff_of.n) {
        const Layer *l = mesh_layer(of, "mat");
        SIZED(m, stiff, faces_of(of));
        FILL(stiff, 0);
        for (size_t i = 0; i < stiff_of.n; i++) {
            size_t k = 0;
            while (k < mats.n && strcmp(mats.p[k], stiff_of.p[i])) k++;
            if (k == mats.n) { const char *has = ""; for (k = 0; k < mats.n; k++) has = jot_fmt(m, "%s%s%s", has, k ? ", " : "", mats.p[k]); return jot_fmt(m, "bones(hard=): nothing is of %s; there is %s", stiff_of.p[i], *has ? has : "no material said"); }
            for (size_t f = 0; f < stiff.n; f++) if ((l ? AT(l->data.u32, f) : 0) == k) stiff.p[f] = 1;
        }
    }
    BonesFound b;
    const char *why = NULL;
    if (!bones_find(m, of, &ask, d->threads, &b, &why)) return jot_fmt(m, "bones(): %s", why ? why : "none are found");
    const Hangs h = bones_hold(m, &b, of, stiff, d->threads);
    const size_t n = b.joints.n;
    Pose rest = {0}, all = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, rest, b.joints.p[i].rest);
    rig_globals(m, &b.joints, rest, &all);
    LIST(int32_t, Parents);
    Parents up = {0};
    Floats places = {0}, turns = {0}, w = {0};
    LIST(uint16_t, Which);
    Which j = {0};
    for (size_t i = 0; i < n; i++) {
        const size_t p = b.joints.p[i].parent;
        PUSH(m, up, p == NO_BONE ? -1 : (int32_t)p);
        for (size_t k = 0; k < 3; k++) PUSH(m, places, AT(all, i).t.c[k]);
        for (size_t k = 0; k < 4; k++) PUSH(m, turns, AT(all, i).r.c[k]);
        door_note(d, "names", b.joints.p[i].name);
    }
    SIZED(m, j, h.n * 4); SIZED(m, w, h.n * 4);
    for (size_t v = 0; v < h.n; v++) {
        float sum = 0.f;
        for (size_t k = 0; k < 4; k++) sum += h.p[v].c[k].by;
        for (size_t k = 0; k < 4; k++) { AT(j, v * 4 + k) = h.p[v].c[k].bone; AT(w, v * 4 + k) = sum > 0.f ? h.p[v].c[k].by / sum : k ? 0.f : 1.f; }
    }
    door_give(d, "up", up.p, n, 1, 1, 'i', 4);
    door_give(d, "at", places.p, n, 1, 3, 'f', 4);
    door_give(d, "turn", turns.p, n, 1, 4, 'f', 4);
    door_give(d, "j", j.p, h.n, 1, 4, 'u', 2);
    door_give(d, "w", w.p, h.n, 1, 4, 'f', 4);
    for (size_t i = 0; i < b.notes.n; i++) door_note(d, "notes", b.notes.p[i]);
    return NULL;
}
