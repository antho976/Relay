// A thing of stiff pieces, a lamp, a crane, a doll of wood: each shell is whole and turns where it meets the one before it. What is only a rivet or a knob
// goes with the piece it sits on.
#include <float.h>
#include <stdlib.h>
#include "bones/in.h"

enum { PIECES = 400 };
typedef struct { uint32_t a, b; float n; V3 at; } Meet;         // two shells, a the lower number, and the middle of where they touch
LIST(Meet, Meets);
static int by_pair(const void *x, const void *y) { const Meet *a = x, *b = y; return a->a != b->a ? (a->a < b->a ? -1 : 1) : a->b < b->b ? -1 : a->b > b->b; }
typedef struct { Box3 box; V3 mid; size_t many, floor; uint32_t top; } Shell;
LIST(Shell, Shells);
static void met(Mem *m, Meets *l, uint32_t a, uint32_t b, float n, V3 at) { if (a != b) PUSH(m, *l, ((Meet){a < b ? a : b, a < b ? b : a, n, mul(at, n)})); }
/// Those of one pair as one.
static void summed(Meets *l) {
    size_t k = 0;
    if (l->n) qsort(l->p, l->n, sizeof *l->p, by_pair);
    for (size_t i = 0; i < l->n; i++) { if (k && !by_pair(&l->p[k - 1], &l->p[i])) { l->p[k - 1].n += l->p[i].n; l->p[k - 1].at = add(l->p[k - 1].at, l->p[i].at); } else l->p[k++] = l->p[i]; }
    l->n = k;
}
static const Meet *meet_of(const Meets *l, uint32_t a, uint32_t b) { for (size_t i = 0; i < l->n; i++) if ((l->p[i].a == a && l->p[i].b == b) || (l->p[i].a == b && l->p[i].b == a)) return &l->p[i]; return NULL; }

static bool holds(const Box3 *a, const Box3 *b, float room) { for (int k = 0; k < 3; k++) if (b->lo.c[k] < a->lo.c[k] - room || b->hi.c[k] > a->hi.c[k] + room) return false; return true; }
/// Which of them each shell goes with now, and where those meet; `at` of a meeting is its middle.
static void gathered(Shells *all, Meets *l) {
    for (size_t i = 0; i < all->n; i++) { uint32_t r = (uint32_t)i; for (size_t k = 0; k < all->n && AT(*all, r).top != r; k++) r = all->p[r].top; all->p[i].top = r; }
    size_t k = 0;
    for (size_t i = 0; i < l->n; i++) { Meet x = l->p[i]; const uint32_t a = AT(*all, x.a).top, z = AT(*all, x.b).top; x.a = a < z ? a : z; x.b = a < z ? z : a; x.at = mul(x.at, x.n); if (a != z) l->p[k++] = x; }
    l->n = k;
    summed(l);
    for (size_t i = 0; i < l->n; i++) l->p[i].at = mul(l->p[i].at, 1.f / l->p[i].n);
}
/// Two bars of one arm: on the same piece, side by side, and further on held by one again. Neither turns without the other. How many were put together.
static size_t paired(Mem *m, Shells *all, const Meets *l, Ids due, Ids up, Ids step, V3s hinge) {
    size_t o = 0; Flags near = {0};
    for (size_t i = 1; i < due.n; i++) {
        const uint32_t x = due.p[i]; const float long_ = len(sub(all->p[x].box.hi, all->p[x].box.lo));
        SIZED(m, near, all->n); FILL(near, 0);
        for (size_t k = 0; k < l->n; k++) if (l->p[k].a == x || l->p[k].b == x) near.p[l->p[k].a == x ? l->p[k].b : l->p[k].a] = 1;
        for (size_t k = i + 1; k < due.n; k++) {
            const uint32_t y = due.p[k]; const float other = len(sub(all->p[y].box.hi, all->p[y].box.lo)); bool same = false;
            if (up.p[y] != up.p[x] || all->p[y].top != y || all->p[x].top != x || len(sub(hinge.p[x], hinge.p[y])) > 0.3f * leastf(long_, other)) continue;
            for (size_t q = 0; q < l->n && !same; q++) { const uint32_t c = l->p[q].a == y ? l->p[q].b : l->p[q].b == y ? l->p[q].a : NOWHERE; same = c != NOWHERE && near.p[c] && c != up.p[x] && step.p[c] > step.p[x]; }
            if (same) { AT(*all, y).top = x; o++; }
        }
    }
    return o;
}

bool bones_parts(Mem *m, const Mesh *mesh, const BonesAsk *ask, BonesFound *b, const char **why) {
    BonesSolid *s = &b->solid; const Mesh t = mesh_triangulate(m, mesh); size_t many; const Ids shell = bones_shells(m, &t, &many); Shells all = {0}; Meets meets = {0};
    if (many > PIECES) { *why = rig_words(m, "hard=True is for a thing of up to %d pieces, and this has %zu: name the materials that are stiff, hard=[\"Metal\"]", PIECES, many); return false; }
    const BonesOfs of = bones_of_shells(m, s, &t, shell);
    for (size_t i = 0; i < many; i++) PUSH(m, b->boxes, ((Box3){v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)}));
    for (size_t v = 0; v < t.at.n; v++) { Box3 *q = &AT(b->boxes, shell.p[v]); q->lo = lower(q->lo, t.at.p[v]); q->hi = upper(q->hi, t.at.p[v]); }
    b->alike = bones_alike(s, &b->mid);
    for (size_t i = 0; i < many; i++) PUSH(m, all, ((Shell){.box = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)}, .top = (uint32_t)i}));
    Ids first = {0};
    SIZED(m, first, s->at.n + 1); FILL(first, 0);
    for (size_t i = 0; i < of.n; i++) AT(first, of.p[i].cube + 1)++;
    for (size_t v = 0; v < s->at.n; v++) first.p[v + 1] += first.p[v];
    const float floor_ = s->low + 0.03f * s->size;
    for (size_t i = 0; i < of.n; i++) {
        const uint32_t v = of.p[i].cube, a = of.p[i].shell; const V3 p = s->at.p[v]; Shell *q = &AT(all, a);
        q->box.lo = lower(q->box.lo, p); q->box.hi = upper(q->box.hi, p); q->mid = add(q->mid, p); q->many++; q->floor += p.c[2] < floor_;
        for (uint32_t k = first.p[v]; k < first.p[v + 1]; k++) if (of.p[k].shell > a) met(m, &meets, a, of.p[k].shell, 4.f, p);
        for (int k = 14; k < 27; k++) { const uint32_t to = bones_next(s, v, k); if (to != NOWHERE) for (uint32_t j = first.p[to]; j < first.p[to + 1]; j++) met(m, &meets, a, of.p[j].shell, 1.f, lerp(p, s->at.p[to], 0.5f)); }
    }
    summed(&meets);
    // ---- what is too small to turn by itself goes with what it touches most
    size_t largest = 0;
    for (size_t i = 0; i < many; i++) { if (all.p[i].many) all.p[i].mid = mul(all.p[i].mid, 1.f / (float)all.p[i].many); if (all.p[i].many > all.p[largest].many) largest = i; }
    for (size_t i = 0; i < many; i++) {
        Shell *q = &all.p[i]; const float l = q->many ? len(sub(q->box.hi, q->box.lo)) : 0.f; const Meet *best = NULL;
        if (i == largest) continue;
        // A lamp's bulb in its shade: well within another it touches it goes with that, whatever its size.
        for (size_t k = 0; k < many && l > 0.13f * s->size; k++) if (k != i && len(sub(all.p[k].box.hi, all.p[k].box.lo)) * 0.4f > l && holds(&all.p[k].box, &q->box, s->cell)) { best = meet_of(&meets, (uint32_t)i, (uint32_t)k); if (best) break; }
        if (!best && l > 0.13f * s->size) continue;
        for (size_t k = 0; !(l > 0.13f * s->size) && k < meets.n; k++) { const Meet *x = &meets.p[k]; const uint32_t o = x->a == i ? x->b : x->b == i ? x->a : NOWHERE; if (o != NOWHERE && len(sub(all.p[o].box.hi, all.p[o].box.lo)) > l && (!best || x->n > best->n)) best = x; }
        if (best) q->top = best->a == i ? best->b : best->a;
    }
    for (size_t i = 0; i < meets.n; i++) meets.p[i].at = mul(meets.p[i].at, 1.f / meets.p[i].n);
    gathered(&all, &meets);
    // ---- the one the others hang on: what the recipe said, what stands widest on the floor, or the largest
    size_t root = largest; const bool grounded = ask->floor || fabsf(s->low) < 0.03f * s->size;
    if (ask->has_root) { float near = FAR_OFF; for (size_t i = 0; i < of.n; i++) { const float d = len(sub(s->at.p[of.p[i].cube], ask->root)); if (d < near) { near = d; root = all.p[of.p[i].shell].top; } } }
    else if (grounded) { size_t legs = 0; for (size_t i = 0; i < many; i++) if (all.p[i].top == i) { legs += all.p[i].floor > 0; if (all.p[i].floor > all.p[root].floor) root = i; } if (legs > 1) root = largest; }
    // ---- each on the one nearest to the root that it touches most
    Ids up = {0}, due = {0}, step = {0}; V3s hinge = {0};
    for (int again = 0;; again++) {
        due.n = 0; SIZED(m, up, many); FILL(up, NOWHERE); SIZED(m, hinge, many); FILL(hinge, v3(0.f, 0.f, 0.f)); SIZED(m, step, many); FILL(step, NOWHERE);
        step.p[root] = 0; PUSH(m, due, (uint32_t)root);
        for (size_t at = 0;; at++) {
            if (at == due.n) {
                // One that touches nothing hangs on what is nearest.
                uint32_t lone = NOWHERE, on = NOWHERE; float near = FAR_OFF; V3 where_ = v3(0.f, 0.f, 0.f);
                for (size_t i = 0; i < of.n; i += 7) { const uint32_t a = all.p[of.p[i].shell].top; if (step.p[a] != NOWHERE) continue; for (size_t k = i % 5; k < of.n; k += 5) { const uint32_t z = all.p[of.p[k].shell].top; if (step.p[z] == NOWHERE) continue; const float d = len(sub(s->at.p[of.p[i].cube], s->at.p[of.p[k].cube])); if (d < near) { near = d; lone = a; on = z; where_ = lerp(s->at.p[of.p[i].cube], s->at.p[of.p[k].cube], 0.5f); } } }
                if (lone == NOWHERE) break;
                up.p[lone] = on; hinge.p[lone] = where_; step.p[lone] = step.p[on] + 1; PUSH(m, due, lone);
            }
            const uint32_t a = AT(due, at);
            for (size_t i = 0; i < meets.n; i++) {
                const Meet *x = &meets.p[i]; const uint32_t o = x->a == a ? x->b : x->b == a ? x->a : NOWHERE;
                if (o == NOWHERE || step.p[o] != NOWHERE) continue;
                // Of those as near to the root the one it touches most.
                uint32_t on = a; float most_ = x->n;
                for (size_t k = 0; k < many; k++) if (step.p[k] == step.p[a]) { const Meet *y = meet_of(&meets, (uint32_t)k, o); if (y && y->n > most_) { most_ = y->n; on = (uint32_t)k; } }
                const Meet *by = meet_of(&meets, on, o);
                up.p[o] = on; hinge.p[o] = by ? by->at : x->at; step.p[o] = step.p[a] + 1; PUSH(m, due, o);
            }
        }
        if (again > 5 || !paired(m, &all, &meets, due, up, step, hinge)) break;
        gathered(&all, &meets);
        root = all.p[root].top;
    }
    // ---- rows of them
    Ids row = {0}, spot = {0}, below = {0};                       // of each piece: its row, and which point of that is its joint; how many hang on it, all told
    SIZED(m, row, many); FILL(row, NOWHERE); SIZED(m, spot, many); FILL(spot, 0); SIZED(m, below, many); FILL(below, 1);
    for (size_t i = due.n; i-- > 1;) below.p[up.p[due.p[i]]] += below.p[due.p[i]];
#define WIDE(i) (0.3f * len(sub(all.p[i].box.hi, all.p[i].box.lo)))
    { BonesRow r = {.name = "body", .on = NO_BONE, .middle = true}; const V3 p = all.p[root].mid; const float w = 0.25f * (all.p[root].box.hi.c[2] - all.p[root].box.lo.c[2]) + s->cell;
      for (int i = -1; i < 2; i++) { PUSH(m, r.at, add(p, v3(0.f, 0.f, (float)i * w))); PUSH(m, r.wide, WIDE(root)); PUSH(m, r.joints, i < 0 ? 1.f : 0.f); PUSH(m, r.names, NULL); }
      r.tip = r.at.p[2]; bones_measure(m, &r); PUSH(m, b->rows, r); row.p[root] = 0; }
    for (size_t i = 1; i < due.n; i++) {
        uint32_t a = due.p[i]; BonesRow r = {0};
        if (row.p[a] != NOWHERE) continue;
        r.on = AT(row, up.p[a]); r.from = AT(b->rows.p[r.on].far, spot.p[up.p[a]]);
        for (uint32_t next = a; next != NOWHERE;) {
            a = next; next = NOWHERE;
            row.p[a] = (uint32_t)b->rows.n; spot.p[a] = (uint32_t)r.at.n;
            PUSH(m, r.at, hinge.p[a]); PUSH(m, r.wide, WIDE(a)); PUSH(m, r.joints, 1.f); PUSH(m, r.names, NULL);
            for (size_t k = 0; k < due.n; k++) { const uint32_t o = due.p[k]; if (up.p[o] == a && k && (next == NOWHERE || below.p[o] > below.p[next])) next = o; }
        }
        // To the end of the last of them.
        float far = -1.f;
        r.tip = all.p[a].mid;
        for (size_t k = 0; k < of.n; k++) if (all.p[of.p[k].shell].top == a) { const V3 p = s->at.p[of.p[k].cube]; const float d = len(sub(p, hinge.p[a])); r.stands |= grounded && p.c[2] < floor_; if (d > far) { far = d; r.tip = p; } }
        PUSH(m, r.at, r.tip); PUSH(m, r.wide, WIDE(a)); PUSH(m, r.joints, 0.f); PUSH(m, r.names, NULL);
        bones_measure(m, &r);
        PUSH(m, b->rows, r);
    }
#undef WIDE
    // ---- sides
    for (size_t i = 1; b->alike && i < b->rows.n; i++) {
        BonesRow *r = &b->rows.p[i]; float off = 0.f;
        for (size_t k = 0; k + 1 < r->at.n; k++) off = mostf(off, fabsf(r->at.p[k].c[0] - b->mid));
        if (off < 0.02f * s->size) { r->middle = true; for (size_t k = 0; k < r->at.n; k++) r->at.p[k].c[0] = b->mid; r->tip.c[0] = b->mid; continue; }
        for (size_t j = i + 1; j < b->rows.n && !r->side; j++) {
            BonesRow *q = &b->rows.p[j];
            if (q->side || q->at.n != r->at.n || len(sub(v3(2.f * b->mid - q->at.p[0].c[0], q->at.p[0].c[1], q->at.p[0].c[2]), r->at.p[0])) > 0.05f * s->size) continue;
            r->side = r->at.p[0].c[0] > b->mid ? 'l' : 'r'; q->side = r->side == 'l' ? 'r' : 'l';
            // The one as the other, to the last bit: names are told by it.
            for (size_t k = 0; k < r->at.n; k++) q->at.p[k] = v3(2.f * b->mid - r->at.p[k].c[0], r->at.p[k].c[1], r->at.p[k].c[2]);
            q->tip = q->at.p[q->at.n - 1]; r->tip = r->at.p[r->at.n - 1];
        }
    }
    bones_called(m, b);
    // Which of its row's joints each is, before any is moved.
    Ids nth = {0};
    for (size_t i = 0; i < many; i++) { uint32_t k = 0; const uint32_t a = all.p[i].top; if (row.p[a] != NOWHERE) for (uint32_t j = 0; j < spot.p[a]; j++) k += b->rows.p[row.p[a]].joints.p[j] > 0.f; PUSH(m, nth, k); }
    // Places the recipe gives a limb of its own can take the place of a row, or cut it short: a row is known again by its line, and what has lost its joint
    // goes with that limb where it runs through it, and else with the piece it hangs on.
    LIST(const V3 *, Lines); Lines lines = {0}; Ids bone = {0};
    for (size_t i = 0; i < b->rows.n; i++) PUSH(m, lines, b->rows.p[i].at.p);
    if (!bones_finish(m, ask, b, why)) return false;
    SIZED(m, bone, many); FILL(bone, 1);
    for (size_t i = 0; i < due.n; i++) {
        const uint32_t a = due.p[i]; const BonesRow *is = NULL;
        for (size_t k = 0; k < b->rows.n; k++) if (b->rows.p[k].at.p == lines.p[row.p[a]]) is = &b->rows.p[k];
        if (is && nth.p[a] < is->joints.n) { bone.p[a] = (uint32_t)is->first + nth.p[a]; continue; }
        if (i) bone.p[a] = bone.p[up.p[a]];
        for (size_t k = b->rows.n; k-- > 1;) for (size_t j = b->rows.p[k].joints.n; b->rows.p[k].said && j-- > 0;) {
            const BonesRow *r = &b->rows.p[k]; const V3 p = bones_along(r, 0.5f * (r->joints.p[j] + (j + 1 < r->joints.n ? r->joints.p[j + 1] : r->far.p[r->at.n - 1])));
            float near = FAR_OFF; uint32_t in = NOWHERE;
            for (size_t q = 0; q < of.n; q++) { const float d = len(sub(s->at.p[of.p[q].cube], p)); if (d < near) { near = d; in = all.p[of.p[q].shell].top; } }
            if (in == a) bone.p[a] = (uint32_t)(r->first + j);
        }
    }
    for (size_t i = 0; i < many; i++) PUSH(m, b->pieces, bone.p[all.p[i].top]);
    return true;
}
