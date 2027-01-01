// Parts led along their ways past one another (turns/): all files but the last are the parts as they were made; the last has `pose` (steps, parts, 12), by step and part three rows
// of four, where it is then, and `pair` (k, 3): two parts, and 1 for where they meet, 2 for whether they reach one another, 3 for both.
// `is` (k, 6, 8): where they first meet, where deepest, how near they come, where they reach, where an open sheet of the one crosses the other, and of the other the one: step, metres, the
// place on each; step -1: nowhere. `in` (k, steps): 1 where the one is in the other, 2 and 4 where those sheets cross.
#include "door/door.h"
#include "turns/turns.h"

static void told_of(Mem *m, Floats *out, const TurnsAt *x) {
    PUSH(m, *out, x->any ? (float)x->step : -1.f); PUSH(m, *out, x->any ? x->far : 0.f);
    for (int k = 0; k < 3; k++) PUSH(m, *out, x->any ? x->a.c[k] : 0.f);
    for (int k = 0; k < 3; k++) PUSH(m, *out, x->any ? x->b.c[k] : 0.f);
}
const char *door_turned(Door *d) {
    Mem *m = d->m;
    const size_t n = d->in.n - 1;
    const DoorIn *last = &d->in.p[n];
    const ImportArray *pose = NULL, *pair = NULL;
    for (size_t i = 0; i < last->all.n; i++) { const ImportArray *a = &last->all.p[i]; if (!strcmp(a->name, "pose")) pose = a; else if (!strcmp(a->name, "pair")) pair = a; }
    if (!pose || !pair) return jot_fmt(m, "turns wants the array `%s` in its last file", pose ? "pair" : "pose");
    const size_t steps = pose->rows;
    if (pose->deep != n || pose->each != 12 || !steps || steps > TURNS_STEPS) return jot_fmt(m, "`pose` is (%zu, %zu, %zu), and it is to be (steps, %zu, 12), %d steps at most", steps, pose->deep, pose->each, n, TURNS_STEPS);
    if (pair->deep * pair->each != 3 || !pair->rows || pair->rows > 4096) return jot_fmt(m, "`pair` is (%zu, %zu), and it is to be (k, 3), 4,096 at most", pair->rows, pair->deep * pair->each);
    const double hair = door_real(d, "hair", .0003), fine = door_real(d, "fine", .0015), far = door_real(d, "far", 1e30);
    if (!(hair > 0. && hair < 1e3) || !(fine > 0. && fine < 1e6) || !(far > 0. && far <= 1e30)) return "hair, fine and far are metres, over 0";
    TurnsWay at = {0};
    SIZED(m, at, steps * n);
    for (size_t s = 0; s < steps; s++) for (size_t p = 0; p < n; p++) {
        Xf *x = &AT(at, s * n + p);
        for (size_t k = 0; k < 12; k++) if (!(fabs(x->m[k / 4][k % 4] = import_at(pose, s, p, k)) < 1e6)) return jot_fmt(m, "`pose`[%zu, %zu, %zu] is no number, or nowhere near", s, p, k);
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
            double sum = i == j ? -1. : 0.;
            for (int k = 0; k < 3; k++) sum += x->m[i][k] * x->m[j][k];
            if (!(fabs(sum) < 1e-4)) return jot_fmt(m, "`pose`[%zu, %zu] is no turn: it stretches", s, p);
        }
    }
    LIST(TurnsBody, Bodies);
    Bodies of = {0};
    Flags made = {0};
    SIZED(m, of, n); SIZED(m, made, n);
    FILL(made, 0);
    Floats says = {0};
    Flags in = {0};
    for (size_t k = 0; k < pair->rows; k++) {
        size_t two[2];
        const double what = import_at(pair, k, 0, 2);
        for (size_t j = 0; j < 2; j++) {
            const double x = import_at(pair, k, 0, j);
            if (!(x >= 0. && x < (double)n)) return jot_fmt(m, "`pair`[%zu, %zu] is %g, and there are %zu parts", k, j, x, n);
            const size_t i = SPOT(two, j) = place(x);
            if (!AT(made, i)) AT(of, i) = turns_body(m, &AT(d->in, i).mesh, (float)fine, d->threads);
            AT(made, i) = 1;
        }
        if (what != 1. && what != 2. && what != 3.) return jot_fmt(m, "`pair`[%zu, 2] is %g: 1, 2 or 3", k, what);
        TurnsWay rel = {0};
        SIZED(m, rel, steps);
        for (size_t s = 0; s < steps; s++) {
            // Where b is, turned back, after where a is.
            const Xf *a = &AT(at, s * n + two[0]), *b = &AT(at, s * n + two[1]);
            Xf *x = &AT(rel, s);
            for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) { x->m[r][c] = 0.; for (int i = 0; i < 3; i++) x->m[r][c] += b->m[i][r] * (a->m[i][c] - (c == 3 ? b->m[i][3] : 0.)); }
        }
        const TurnsPair o = turns_pair(m, &AT(of, two[0]), &AT(of, two[1]), rel, (float)hair, (float)far, (unsigned)what, d->threads);
        told_of(m, &says, &o.first); told_of(m, &says, &o.worst); told_of(m, &says, &o.near); told_of(m, &says, &o.reach); told_of(m, &says, &o.cross[0]); told_of(m, &says, &o.cross[1]);
        for (size_t s = 0; s < steps; s++) PUSH(m, in, (uint8_t)(AT(o.in, s) | AT(o.over[0], s) << 1 | AT(o.over[1], s) << 2));
        LET_GO(m, rel);
        if (d->go_on && !d->go_on(d->of)) return "nobody waits for it any more";
    }
    door_give(d, "is", says.p, pair->rows, 6, 8, 'f', 4);
    door_give(d, "in", in.p, pair->rows, 1, steps, 'u', 1);
    return NULL;
}
