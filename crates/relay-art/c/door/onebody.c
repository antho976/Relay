// One skin over the parts of a body (c/onebody): all but the last file are the parts, the last has what is said of each two of them.
#include "door/door.h"
#include "onebody/onebody.h"

static const char *numbers(Door *d, const char *name, size_t each, Floats *out) {
    const ImportArray *a = door_any(d, name);
    if (!a) return NULL;
    if (each && a->rows * a->deep * a->each != each) return jot_fmt(d->m, "`%s` has %zu numbers, and it is to have %zu", name, a->rows * a->deep * a->each, each);
    for (size_t r = 0; r < a->rows; r++) for (size_t k = 0; k < a->deep * a->each; k++) {
        const double x = import_at(a, r, k / a->each, k % a->each);
        if (!(fabs(x) < 1e9)) return jot_fmt(d->m, "`%s`[%zu, %zu] is no number", name, r, k);
        PUSH(d->m, *out, (float)x);
    }
    return NULL;
}
const char *door_onebody(Door *d) {
    Mem *m = d->m;
    const size_t n = d->in.n - 1;
    const DoorNames names = door_names(d, "names");
    OneAsk ask = {.detail = (float)door_real(d, "detail", .4)};
    Floats r_by = {0}, fold_by = {0};
    const char *why;
    for (size_t i = 0; i < n; i++) PUSH(m, ask.of, ((OnePart){i < names.n ? names.p[i] : jot_fmt(m, "part %zu", i), &d->in.p[i].mesh}));
    if ((why = numbers(d, "r", n * n, &ask.r)) || (why = numbers(d, "fold", n * n, &ask.fold)) || (why = numbers(d, "r_by", n * n, &r_by)) || (why = numbers(d, "fold_by", n * n, &fold_by)) || (why = numbers(d, "by", 0, &ask.by))) return why;
    for (size_t i = 0; i < r_by.n; i++) PUSH(m, ask.r_by, r_by.p[i] >= 0.f && r_by.p[i] < 1e6f ? (int32_t)r_by.p[i] : -1);
    for (size_t i = 0; i < fold_by.n; i++) PUSH(m, ask.fold_by, fold_by.p[i] >= 0.f && fold_by.p[i] < 1e6f ? (int32_t)fold_by.p[i] : -1);
    OneSkin s;
    if ((why = onebody_made(m, &ask, d->threads, &s))) return why;
    door_give_mesh(d, &s.mesh);
    door_give(d, "part", s.part.p, s.part.n, 1, 1, 'u', 4);
    Ids at = {0}, near = {0}, of = {0}, line = {0};
    Floats share_ = {0}, far = {0}, joint = {0};
    for (size_t i = 0; i < s.rows.n; i++) { const OneRow *x = &s.rows.p[i]; PUSH(m, at, x->point); PUSH(m, at, x->part); PUSH(m, at, x->tri); for (int k = 0; k < 3; k++) PUSH(m, share_, x->share.c[k]); }
    for (size_t i = 0; i < s.nears.n; i++) { PUSH(m, near, s.nears.p[i].point); PUSH(m, near, s.nears.p[i].joint); PUSH(m, far, s.nears.p[i].far); }
    for (size_t i = 0; i < s.joints.n; i++) {
        const OneJoint *x = &s.joints.p[i];
        PUSH(m, of, x->of[0]); PUSH(m, of, x->of[1]);
        PUSH(m, joint, x->r); PUSH(m, joint, x->thick); PUSH(m, joint, x->round_); PUSH(m, joint, (float)x->rings);
        for (int k = 0; k < 3; k++) PUSH(m, joint, x->at.c[k]);
    }
    for (size_t i = 0; i < s.seams.n; i++) { PUSH(m, line, s.seams.p[i].v[0]); PUSH(m, line, s.seams.p[i].v[1]); PUSH(m, line, AT(s.seam_of, i)); }
    // An array of nothing is left out: numpy's own reader takes none without a sum.
    door_give(d, "rows", at.p, s.rows.n, 1, 3, 'u', 4);
    door_give(d, "share", share_.p, s.rows.n, 1, 3, 'f', 4);
    if (s.nears.n) door_give(d, "near", near.p, s.nears.n, 1, 2, 'u', 4);
    if (s.nears.n) door_give(d, "far", far.p, s.nears.n, 1, 1, 'f', 4);
    if (s.joints.n) door_give(d, "joint_of", of.p, s.joints.n, 1, 2, 'u', 4);
    if (s.joints.n) door_give(d, "joint", joint.p, s.joints.n, 1, 7, 'f', 4);
    if (s.seams.n) door_give(d, "seam", line.p, s.seams.n, 1, 3, 'u', 4);
    Floats end = {0};
    for (size_t i = 0; i < s.ends.n; i++) { const OneEnd *x = &s.ends.p[i]; PUSH(m, end, (float)x->of[0]); PUSH(m, end, (float)x->of[1]); for (int k = 0; k < 3; k++) PUSH(m, end, x->at.c[k]); PUSH(m, end, x->far); PUSH(m, end, x->left_out ? 1.f : 0.f); }
    if (s.ends.n) door_give(d, "ends", end.p, s.ends.n, 1, 7, 'f', 4);
    if (s.lone.n) door_give(d, "lone", s.lone.p, s.lone.n, 1, 1, 'u', 4);
    jot_set(m, d->say, "own", jot_whole(m, (int64_t)s.own));
    return NULL;
}
