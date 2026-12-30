// What is in a thing, by cells of one size: for voxels, and for forms that melt together. A closed body fills its cells; a sheet, a pane, a rope
// thinner than a cell fills those it goes through, or it would be gone.
#include "look/in.h"
#include "mesh/winding.h"

float guise_cells_wide(const Mesh *of, float least_, size_t most_) {
    Box3 b;
    if (!mesh_box(of, &b)) return least_;
    const V3 d = sub(b.hi, b.lo);
    const float large = mostf(d.c[0], mostf(d.c[1], d.c[2]));
    for (int k = 0; k < 20 && large / least_ > (float)most_; k++) least_ *= 2.f;
    return least_;
}
/// open: of cloth of one thickness, a crowd's: how much it is round a place changes from one to the next, and each is asked.
typedef struct { const Skin *s; const Winding *w; Cells *out; float thin; bool open; } Filling;
/// How much of a cell is in: an arm is thinner than a cell of what is seen from afar, and runs past the middle of every one.
static float filled_of(const Filling *q, V3 mid) {
    int in = 0;
    for (int k = 0; k < 27; k++) in += winding_inside(q->w, add(mid, mul(v3((float)(k % 3 - 1), (float)(k / 3 % 3 - 1), (float)(k / 9 - 1)), q->out->cell / 3.f)));
    return (float)in / 27.f;
}
static void fill_rows(void *of, size_t from, size_t to) {
    const Filling *q = of;
    Cells *c = q->out;
    for (size_t row = from; row < to; row++) {
        const size_t y = row % c->n[1], z = row / c->n[1];
        bool in = false, known = false;
        for (size_t x = 0; x < c->n[0]; x++) {
            const V3 p = add(c->lo, v3(((float)x + .5f) * c->cell, ((float)y + .5f) * c->cell, ((float)z + .5f) * c->cell));
            const size_t at = guise_cells_at(c, x, y, z);
            Near near;
            // Farther from the skin than the way to the next cell: that one is in when this one is.
            const bool by = bvh_nearest(&q->s->tree, p, c->cell * 1.01f, &near);
            if (!by) { if (!known || q->open) in = winding_inside(q->w, p); known = true; AT(c->in, at) = in; continue; }
            // One whose middle lies on the skin itself is in, or a flat top is a sieve.
            in = near.d < .01f * c->cell || winding_inside(q->w, p);
            known = false;
            bool full = in;
            if (!in && near.d < q->thin * c->cell) {
                // Outside, but close: only when what lies behind that face is not a body that has cells of its own.
                const V3 into = near.d > 1e-7f ? mul(sub(near.at, p), 1.f / near.d) : v3(0.f, 0.f, -1.f);
                full = !winding_inside(q->w, add(near.at, mul(into, c->cell * .5f)));
            }
            if (!full && q->open && near.d < .5f * c->cell) full = filled_of(q, p) > .2f;
            AT(c->in, at) = full;
            if (near.d < c->cell * .9f) AT(c->face, at) = AT(q->s->face, near.tri);
            else if (full) AT(c->face, at) = AT(q->s->face, near.tri);
        }
    }
}
Cells guise_cells_of(Mem *m, const Skin *s, float cell, size_t pad, float thin, unsigned threads) {
    Cells o = {.cell = cell};
    if (!s->tris.n) return o;
    const Box3 b = bvh_box(&s->tree);
    // Cells lie where those of any other thing do: on the same net through the middle, and on the ground.
    for (int k = 0; k < 3; k++) {
        const float first = floorf(b.lo.c[k] / cell + 1e-3f), last = ceilf(b.hi.c[k] / cell - 1e-3f);
        o.lo.c[k] = (first - (float)pad) * cell;
        o.n[k] = (size_t)mostf(last - first, 1.f) + 2 * pad;
    }
    const size_t all = o.n[0] * o.n[1] * o.n[2];
    SIZED(m, o.in, all);
    SIZED(m, o.face, all);
    FILL(o.in, 0);
    FILL(o.face, UINT32_MAX);
    const Winding w = winding_new(m, s->tris, threads);
    Filling q = {s, &w, &o, thin, false};
    for (size_t i = 0; i < s->slots.n; i++) q.open |= s->slots.p[i].tint;
    share(o.n[1] * o.n[2], 16, threads, fill_rows, &q);
    return o;
}
