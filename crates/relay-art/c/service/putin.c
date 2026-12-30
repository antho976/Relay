// Bones put into a mesh that is there, by one call: found in its shape, a person's, or the maker's own (c/bones, retarget/fit.c).
#include "service/putin.h"
#include "bones/bones.h"
#include "retarget/retarget.h"
#include "fig/fig.h"
Figure judge_turned(Mem *m, const Figure *f, float degrees, float scale);     // judge/judge.h

static bool place_said(const Tree *v, V3 *out) {
    if (v->kind != JSON_LIST || v->n != 3) return false;
    for (size_t k = 0; k < 3; k++) { double x; if (!jot_f64(v->p[k].is, &x) || !(fabs(x) < 1e6)) return false; out->c[k] = (float)x; }
    return true;
}
static bool many_of(const Tree *v, uint32_t *out) { double x; if (!jot_f64(v, &x) || !(x >= 1. && x <= 64.) || x != floor(x)) return false; *out = (uint32_t)x; return true; }
static bool words_of(Mem *m, const Tree *v, Words *out) {
    Text t;
    if (jot_word(v, &t)) { PUSH(m, *out, jot_word_of(m, t)); return true; }
    if (v->kind != JSON_LIST) return jot_none(v);
    for (size_t i = 0; i < v->n; i++) { if (!jot_word(v->p[i].is, &t)) return false; PUSH(m, *out, jot_word_of(m, t)); }
    return true;
}
/// at=, bones=, drop=, root_at=, only=, as a recipe's f.rig() has them. Why not; NULL: well.
static const char *asked(Mem *m, const Tree *req, BonesAsk *o) {
    const Tree *at = jot_get(req, "at"), *many = jot_get(req, "bones"), *root = jot_get(req, "root_at");
    if (!jot_none(at) && at->kind != JSON_OBJECT) return "at is {\"knee_l\": [x, y, z]}, a joint of a limb that is there, or {\"lid\": [[x, y, z], [x, y, z]]}, a limb from its first joint to its tip";
    for (size_t i = 0; at->kind == JSON_OBJECT && i < at->n; i++) {
        BonesSaid s = {.name = jot_word_of(m, at->p[i].key)}; const Tree *is = at->p[i].is; V3 p;
        if (place_said(is, &p)) PUSH(m, s.at, p);
        else for (size_t k = 0; is->kind == JSON_LIST && k < is->n; k++) { if (!place_said(is->p[k].is, &p)) { s.at.n = 0; break; } PUSH(m, s.at, p); }
        if (!s.at.n || !*s.name) return jot_fmt(m, "at: %s is a place [x, y, z], or a limb from joint to joint to its tip, [[x, y, z], ..]", s.name);
        PUSH(m, o->said, s);
    }
    if (many->kind == JSON_OBJECT) for (size_t i = 0; i < many->n; i++) { BonesMany x = {.limb = jot_word_of(m, many->p[i].key)}; if (!many_of(many->p[i].is, &x.many)) return "bones is how many a limb gets, 1 to 64: 3, or {\"tail\": 8}"; PUSH(m, o->many, x); }
    else if (!jot_none(many) && !many_of(many, &o->each)) return "bones, where bones are put in, is how many a limb gets, 1 to 64: 3, or {\"tail\": 8}";
    if (!words_of(m, jot_get(req, "drop"), &o->drop)) return "drop is limbs' names, [\"arm_2\", \"ear_l\"]";
    if (!jot_none(root)) { if (!place_said(root, &o->root)) return "root_at is where the body begins, [x, y, z]"; o->has_root = true; }
    o->only = jot_yes(jot_get(req, "only")); o->floor = true;
    return o->only && !o->said.n ? "only leaves out what is found: say the limbs in at" : NULL;
}
static const char *own_joints(Mem *m, const Tree *v, BonesJoints *o) {
    static const char *const FORM = "joints is \"person\", or your own, each [name, the one it hangs on or null, [x, y, z]]";
    if (v->kind != JSON_LIST) return FORM;
    for (size_t i = 0; i < v->n; i++) {
        const Tree *is = v->p[i].is; BonesJoint x = {0}; Text t;
        if (is->kind != JSON_LIST || is->n != 3 || !jot_word(is->p[0].is, &t) || !t.n || !place_said(is->p[2].is, &x.at)) return jot_fmt(m, "%s; the one at %zu is not", FORM, i);
        x.name = jot_word_of(m, t);
        if (jot_word(is->p[1].is, &t) && t.n) x.on = jot_word_of(m, t);
        else if (!jot_none(is->p[1].is) && is->p[1].is->kind != JSON_TEXT) return jot_fmt(m, "%s; the one at %zu is not", FORM, i);
        PUSH(m, *o, x);
    }
    return NULL;
}
const char *service_put_in(Mem *m, const Tree *req, Figure *f, unsigned threads) {
    const Tree *hard = jot_get(req, "hard"), *joints = jot_get(req, "joints"); BonesAsk ask = {0}; BonesJoints own = {0}; BonesFound b; Words stiff_of = {0}; Flags stiff = {0}; Text t; const char *why = asked(m, req, &ask); bool person = false;
    if (why) return why;
    if (!faces_of(&f->mesh)) return "it has no faces to put bones into";
    if (!jot_none(joints)) {
        person = jot_word(joints, &t) && jot_alike(t, jot_t("person"));
        if (!person && (why = own_joints(m, joints, &own))) return why;
        if (ask.said.n || ask.many.n || ask.each || ask.drop.n || ask.has_root) return "joints is the whole skeleton: at, bones, drop and root_at are for bones that are found";
    }
    // ---- what stays whole
    if (hard->kind == JSON_FALSE || hard->kind == JSON_TRUE) ask.parts = jot_yes(hard);
    else if (!words_of(m, hard, &stiff_of)) return "hard is true, each solid whole, or the materials whose pieces stay whole";
    const Layer *mat = mesh_layer(&f->mesh, "mat");
    if (stiff_of.n || (ask.parts && own.n)) { SIZED(m, stiff, faces_of(&f->mesh)); FILL(stiff, ask.parts && own.n); }
    for (size_t i = 0; i < stiff_of.n; i++) {
        bool any = false; const char *has = "";
        for (size_t k = 0; k < f->mats.n; k++) {
            has = jot_fmt(m, "%s%s%s", has, k ? ", " : "", f->mats.p[k]);
            if (strcmp(f->mats.p[k], stiff_of.p[i])) continue;
            any = true;
            for (size_t q = 0; q < stiff.n; q++) if (mat && mat->data.kind == OF_U32 && AT(mat->data.u32, q) == k) stiff.p[q] = 1;
        }
        if (!any) return jot_fmt(m, "hard: nothing is of %s; there is %s", stiff_of.p[i], *has ? has : "one material without a name");
    }
    const bool had = f->clips.n > 0;
    f->clips = (Clips){0}; f->guest = (typeof(f->guest)){0}; f->also = (typeof(f->also)){0}; f->loose = 0;
    if (person) {
        if (stiff_of.n || ask.parts) return "hard goes with bones that are found, or your own joints";
        RetargetWay way = {0};
        for (int k = 0; k < 3; k++) {
            if (!retarget_fit(m, f, threads, &way, &why)) return why;
            if (way.turn == 0.f && way.scale == 1.f) break;
            *f = judge_turned(m, f, way.turn, way.scale);
            PUSH(m, f->notes, jot_fmt(m, "turned by %g degrees and made %g times as large, to stand as a person does", (double)way.turn, (double)way.scale));
        }
    } else {
        if (own.n ? !bones_given(m, &f->mesh, own, threads, &b, &why) : !bones_find(m, &f->mesh, &ask, threads, &b, &why)) return why;
        f->joints = b.joints;
        for (size_t i = 0; i < b.notes.n; i++) PUSH(m, f->notes, b.notes.p[i]);
        f->skin = bones_hold(m, &b, &f->mesh, stiff, threads);
    }
    if (had) PUSH(m, f->notes, "the clips it had went with its old bones");
    return NULL;
}
