// What holds each point of a skin. First which limb: by how far it is through the body from each limb's line, less how thick that limb is, so that an arm
// that hangs beside a flank takes nothing of it. Then which bone of the limb: by how far along its line it lies, one bone after another over a joint as wide
// as the limb is thick. Small stiff things go whole with one bone.
#include <float.h>
#include "bones/in.h"
#include "human/grow.h"
#include "rig/spots.h"

/// How far a cube is from a row's line, less how thick that is there, in cubes; and where along the line that is.
typedef struct { float far, along; uint32_t next; uint16_t row; } Reach;
LIST(Reach, Reaches);
typedef struct { const BonesFound *b; const Mesh *mesh; Reaches all; Ids head; SharesList out; Floats wide; Mem *m; } Holding;
static const float OVER = 0.9f;                                // from the line between two limbs so many of the thinner's thicknesses to either side both hold

typedef struct { uint32_t v; float far, along; } Seed;
LIST(Seed, Seeds);
static Seeds seeds_of(Mem *m, const BonesFound *b, size_t row) {
    const BonesSolid *s = &b->solid; const BonesRow *r = &AT(b->rows, row); Seeds o = {0}; const float all = AT(r->far, r->far.n - 1); const size_t n = (size_t)ceilf(all / s->cell * 2.f) + 1; Flags hollow = {0}; bool any = false;
    for (size_t i = 0; i <= n; i++) {
        const float x = all * (float)i / (float)n; const V3 p = bones_along(r, x); const uint32_t v = bones_cube(s, p);
        const bool is = v == NOWHERE || len(sub(AT(s->at, v), p)) > 2.f * s->cell;
        PUSH(m, hollow, is); any |= is;
        if (!is) PUSH(m, o, ((Seed){v, -mostf(s->deep.p[v], 0.5f), x}));
    }
    // A line through the air within a shell, a bell's: all the shell round it is as near.
    if (any) for (size_t v = 0; v < s->at.n; v++) {
        float off; const float x = bones_nearest(r, s->at.p[v], 0.f, FLT_MAX, &off);
        if (AT(hollow, (size_t)(x / mostf(all, 1e-9f) * (float)n)) && off < 1.15f * bones_wide(r, x)) PUSH(m, o, ((Seed){(uint32_t)v, -0.5f, x}));
    }
    return o;
}
/// Over all cubes that `most_` (how far each may be) allows; what is reached is told.
static void spread(Mem *m, const BonesSolid *s, Seeds from, Floats *far, Floats *along, Ids *touched, const Floats *most_) {
    BonesDues due = {0};
    for (size_t i = 0; i < from.n; i++) { const Seed *x = &from.p[i]; if (!(x->far < AT(*far, x->v)) || (most_ && x->far > AT(*most_, x->v))) continue; if (far->p[x->v] >= FAR_OFF) PUSH(m, *touched, x->v); far->p[x->v] = x->far; along->p[x->v] = x->along; bones_due(m, &due, (BonesDue){x->far, x->v}); }
    while (due.n) {
        const BonesDue x = bones_soonest(&due);
        if (x.far > far->p[x.v]) continue;
        for (int k = 0; k < 27; k++) {
            const uint32_t to = k == 13 ? NOWHERE : bones_next(s, x.v, k);
            // Over a string between two pieces that do not touch hardly anything of the one holds the other: a lid over its pot.
            const float d = x.far + bones_STEP[k] + (to != NOWHERE && to >= s->strings ? 12.f : 0.f);
            if (to == NOWHERE || !(d < AT(*far, to)) || (most_ && d > AT(*most_, to))) continue;
            if (far->p[to] >= FAR_OFF) PUSH(m, *touched, to);
            far->p[to] = d; along->p[to] = along->p[x.v];
            bones_due(m, &due, (BonesDue){d, to});
        }
    }
}
/// For each cube the rows that may hold it: all that are not much farther than the nearest.
static void reached(Mem *m, Holding *h) {
    const BonesFound *b = h->b; const BonesSolid *s = &b->solid; const size_t n = s->at.n; LIST(Seeds, SeedsList); SeedsList from = {0}; Seeds all = {0}; Floats far = {0}, along = {0}, most_ = {0}; Ids touched = {0};
    for (size_t r = 0; r < b->rows.n; r++) { const Seeds x = seeds_of(m, b, r); PUSH(m, from, x); for (size_t i = 0; i < x.n; i++) PUSH(m, all, x.p[i]); }
    SIZED(m, far, n); SIZED(m, along, n); SIZED(m, most_, n); SIZED(m, h->head, n); FILL(far, FAR_OFF); FILL(along, 0.f); FILL(h->head, NOWHERE);
    spread(m, s, all, &far, &along, &touched, NULL);
    float thick = 0.f;
    for (size_t r = 0; r < b->rows.n; r++) for (size_t i = 0; i < b->rows.p[r].wide.n; i++) thick = mostf(thick, b->rows.p[r].wide.p[i]);
    for (size_t v = 0; v < n; v++) { most_.p[v] = far.p[v] >= FAR_OFF ? -FAR_OFF : far.p[v] + leastf(OVER * thick / s->cell, 40.f); far.p[v] = FAR_OFF; }
    for (size_t r = 0; r < b->rows.n; r++) {
        touched.n = 0;
        spread(m, s, from.p[r], &far, &along, &touched, &most_);
        for (size_t i = 0; i < touched.n; i++) {
            const uint32_t v = touched.p[i];
            PUSH(m, h->all, ((Reach){far.p[v], along.p[v], h->head.p[v], (uint16_t)r}));
            h->head.p[v] = (uint32_t)h->all.n - 1;
            far.p[v] = FAR_OFF;
        }
    }
}
typedef struct { uint16_t row; float by, along; } Part;
enum { PARTS = 48 };
/// How much of a cube each row holds.
static size_t parts_of(const Holding *h, uint32_t v, Part out[PARTS]) {
    const BonesFound *b = h->b; float least_ = FAR_OFF, sum = 0.f, own = 1.f; size_t n = 0;
    for (uint32_t i = AT(h->head, v); i != NOWHERE; i = AT(h->all, i).next) if (h->all.p[i].far < least_) { least_ = h->all.p[i].far; own = bones_wide(&b->rows.p[h->all.p[i].row], h->all.p[i].along); }
    for (uint32_t i = AT(h->head, v); i != NOWHERE && n < PARTS; i = h->all.p[i].next) {
        const Reach *q = &h->all.p[i]; const float w = leastf(own, bones_wide(&b->rows.p[q->row], q->along)) / b->solid.cell, x = (q->far - least_) / mostf(OVER * w, 1.f);
        if (x >= 1.f) continue;
        out[n] = (Part){q->row, (1.f - x) / (1.f + x), q->along};
        sum += out[n++].by;
    }
    for (size_t i = 0; i < n; i++) out[i].by /= sum;
    return n;
}
static void give(Mem *m, Shares *w, size_t bone, float by) { size_t k = 0; if (!(by > 0.f)) return; while (k < w->n && w->p[k].bone != bone) k++; if (k == w->n) PUSH(m, *w, ((Share){(uint16_t)bone, 0.f})); w->p[k].by += by; }
/// Which of a limb's bones hold what lies so far along it.
static void along_row(Mem *m, const BonesRow *r, float at, float much, Shares *w) {
    float left = 1.f;
    for (size_t j = r->joints.n; j-- > 1;) {
        const float x = r->joints.p[j], next = j + 1 < r->joints.n ? r->joints.p[j + 1] : AT(r->far, r->far.n - 1), half = mostf(leastf(0.8f * bones_wide(r, x), 0.49f * leastf(x - r->joints.p[j - 1], j + 1 < r->joints.n ? next - x : 2.f * (next - x))), 1e-6f);
        // So much of it is past this joint; what the bones further out have of that is given already.
        const float on = mostf(bones_soft(((at - x) / half + 1.f) * 0.5f) - (1.f - left), 0.f);
        give(m, w, r->first + j, on * much);
        left -= on;
        if (!(left > 1e-6f)) return;
    }
    give(m, w, r->first, left * much);
}
static void held(void *of, size_t from, size_t to) {
    Holding *h = of; const BonesFound *b = h->b; const BonesSolid *s = &b->solid;
    for (size_t i = from; i < to; i++) {
        const V3 p = AT(h->mesh->at, i); const uint32_t own = bones_cube(s, p); Part all[PARTS]; size_t n = 0; float sum = 0.f;
        if (own == NOWHERE) { give(h->m, &h->out.p[i], 1, 1.f); continue; }
        // Between the middles of the eight cubes round it, those that hang together with its own.
        const V3 q = mul(sub(p, s->at.p[own]), 1.f / s->cell);
        for (int c = 0; c < 8; c++) {
            int k = 0; float by = 1.f; const int step[3] = {1, 3, 9};
            for (int a = 0; a < 3; a++) { const float x = withinf(q.c[a], -0.5f, 0.5f); const bool on = c >> a & 1; by *= on ? fabsf(x) : 1.f - fabsf(x); k += step[a] * (on ? (x < 0.f ? 0 : 2) : 1); }
            const uint32_t v = k == 13 ? own : bones_next(s, own, k); Part some[PARTS];
            if (v == NOWHERE || !(by > 0.f)) continue;
            const size_t many = parts_of(h, v, some);
            for (size_t j = 0; j < many; j++) {
                size_t t = 0; while (t < n && all[t].row != some[j].row) t++;
                if (t == PARTS) continue;
                if (t == n) all[n++] = (Part){some[j].row, 0.f, 0.f};
                all[t].by += some[j].by * by; all[t].along += some[j].by * by * some[j].along; sum += some[j].by * by;
            }
        }
        for (size_t t = 0; t < n; t++) {
            const BonesRow *r = &b->rows.p[all[t].row]; const float at = all[t].along / all[t].by, w = bones_wide(r, at), x = bones_nearest(r, p, at - 1.2f * w, at + 1.2f * w, NULL);
            along_row(h->m, r, x, all[t].by / sum, &h->out.p[i]);
            h->wide.p[i] += w * all[t].by / sum;
        }
    }
}
/// Four bones hold a point, and which four changes from one to the next: less what the fifth would have, so that nothing leaps where it does.
static Shares but_four(Shares w) {
    float best[5] = {0.f};
    for (size_t i = 0; i < w.n; i++) { float x = w.p[i].by; for (int k = 0; k < 5; k++) if (x > best[k]) { const float t = best[k]; best[k] = x; x = t; } }
    if (best[4] < 0.99f * best[0]) for (size_t i = 0; i < w.n; i++) w.p[i].by = mostf(w.p[i].by - best[4], 0.f);
    return w;
}
Hangs bones_hold(Mem *to, const BonesFound *b, const Mesh *mesh, Flags stiff, unsigned threads) {
    Mem own, *m = &own; Hangs o = {0}; size_t many = 0; const size_t n = mesh->at.n;
    mem_open(m);
    const Ids shell = bones_shells(m, mesh, &many);
    // Points at one place are one, whatever seam they are of.
    SpotTable t = spots_new(m, n + 1); Ids spot = {0}, corners = {0};
    for (size_t v = 0; v < n; v++) PUSH(m, spot, spots_of(m, &t, mesh->at.p[v]));
    for (size_t c = 0; c < mesh->corners.n; c++) PUSH(m, corners, AT(spot, mesh->corners.p[c]));
    const Mesh whole = mesh_of_faces(m, t.at, mesh->from, corners);
    SharesList w = {0}; Floats wide_ = {0};
    if (!b->pieces.n) {
        Holding h = {.b = b, .mesh = &whole, .m = m};
        reached(m, &h);
        SIZED(m, h.out, t.at.n); SIZED(m, h.wide, t.at.n);
        for (size_t i = 0; i < t.at.n; i++) { h.out.p[i] = (Shares){0}; h.wide.p[i] = 0.f; }
        share(t.at.n, 256, threads, held, &h);
        // What cubes left uneven, evened out over a part of how thick it is, on a fine mesh as on a coarse one.
        Floats sum = {0}, near = {0}; Ids rounds = {0};
        SIZED(m, sum, t.at.n); SIZED(m, near, t.at.n); FILL(sum, 0.f); FILL(near, 0.f);
        for (size_t f = 0; f < faces_of(&whole); f++) for (uint32_t c = whole.from.p[f]; c < whole.from.p[f + 1]; c++) { const uint32_t a = AT(whole.corners, c), z = AT(whole.corners, c + 1 < whole.from.p[f + 1] ? c + 1 : whole.from.p[f]); const float l = len(sub(t.at.p[a], t.at.p[z])); sum.p[a] += l; sum.p[z] += l; near.p[a] += 1.f; near.p[z] += 1.f; }
        for (size_t v = 0; v < t.at.n; v++) { const float x = 0.28f * h.wide.p[v] * near.p[v] / mostf(sum.p[v], 1e-9f); PUSH(m, rounds, (uint32_t)withinf(x * x, 1.f, 24.f)); }
        for (size_t v = 0; v < t.at.n; v++) if (!h.out.p[v].n) give(m, &h.out.p[v], 1, 1.f);
        w = grow_soften(m, &whole, h.out, 0, rounds, threads);
        wide_ = h.wide;
    }
    // ---- shells that stay whole
    Flags hard = {0}; LIST(Floats, FloatsEach); FloatsEach sums = {0}; Box3s box = {0}; Ids pick = {0};
    SIZED(m, hard, many); FILL(hard, 0);
    for (size_t f = 0; f < faces_of(mesh) && stiff.n; f++) if (AT(stiff, f)) AT(hard, AT(shell, mesh->corners.p[mesh->from.p[f]])) = 1;
    for (size_t i = 0; i < many; i++) { Floats x = {0}; SIZED(m, x, b->pieces.n ? 1 : b->joints.n); FILL(x, 0.f); PUSH(m, sums, x); PUSH(m, box, ((Box3){v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)})); PUSH(m, pick, 1); }
    if (b->pieces.n) {
        // By the piece whose skin it is.
        Ids votes = {0};
        SIZED(m, votes, many * b->pieces.n); FILL(votes, 0);
        for (size_t v = 0; v < n; v++) { const uint32_t c = bones_cube(&b->solid, mesh->at.p[v]), s = c == NOWHERE ? NOWHERE : AT(b->solid.shell, c); if (s < b->pieces.n) votes.p[shell.p[v] * b->pieces.n + s]++; }
        for (size_t i = 0; i < many; i++) { size_t best = 0; for (size_t s = 1; s < b->pieces.n; s++) if (votes.p[i * b->pieces.n + s] > votes.p[i * b->pieces.n + best]) best = s; pick.p[i] = AT(b->pieces, best); hard.p[i] = 1; }
    } else {
        Floats thick = {0}, count = {0};
        SIZED(m, thick, many); SIZED(m, count, many); FILL(thick, 0.f); FILL(count, 0.f);
        for (size_t v = 0; v < n; v++) {
            const uint32_t s = shell.p[v]; const Shares *x = &AT(w, spot.p[v]);
            for (size_t k = 0; k < x->n; k++) AT(sums.p[s], x->p[k].bone) += x->p[k].by;
            box.p[s].lo = lower(box.p[s].lo, mesh->at.p[v]); box.p[s].hi = upper(box.p[s].hi, mesh->at.p[v]);
            thick.p[s] += wide_.p[spot.p[v]]; count.p[s] += 1.f;
        }
        for (size_t i = 0; i < many; i++) {
            size_t best = 1;
            for (size_t j = 1; j < b->joints.n; j++) if (sums.p[i].p[j] > sums.p[i].p[best]) best = j;
            pick.p[i] = (uint32_t)best;
            // An eye, a button, a claw: small for where it sits.
            if (many > 1 && count.p[i] > 0.f && len(sub(box.p[i].hi, box.p[i].lo)) < 1.1f * thick.p[i] / count.p[i]) hard.p[i] = 1;
        }
    }
    SIZED(to, o, n);
    for (size_t v = 0; v < n; v++) {
        const uint32_t s = shell.p[v]; Shares x = {0};
        if (hard.p[s]) { PUSH(m, x, ((Share){(uint16_t)pick.p[s], 1.f})); o.p[v] = rig_hang_on(x, 4); continue; }
        const Shares *had = &AT(w, spot.p[v]);
        for (size_t k = 0; k < had->n; k++) PUSH(m, x, had->p[k]);
        x = but_four(x);
        size_t k = 0;
        for (size_t i = 0; i < x.n; i++) if (x.p[i].by > 0.01f) x.p[k++] = x.p[i];
        x.n = k;
        o.p[v] = rig_hang_on(x, 4);
    }
    mem_close(m);
    return o;
}
