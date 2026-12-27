#include "act/show.h"

Lying lying_new(Mem *m, const Figure *f, const Doll *d) {
    Lying out = {.f = f};
    size_t n = f->joints.n, step = f->skin.n / 6000;
    Flags of = {0}, held = {0};
    SIZED(m, of, n);
    SIZED(m, held, n);
    for (size_t j = 0; j < n; j++) {
        held.p[j] = 0;
        of.p[j] = 0;
        for (int k = 1; k >= 0; k--) if (rig_under(f, j, d->legs[k][1])) of.p[j] = (uint8_t)(k + 3);
        for (int k = 1; k >= 0; k--) if (d->has_arm[k] && rig_under(f, j, d->arms[k][1])) of.p[j] = (uint8_t)(k + 1);
    }
    // What it holds is not its body.
    for (size_t i = 0; i < f->holds.n; i++) { const Hold *h = f->holds.p[i]; if (h->has_on) for (size_t j = 0; j < n; j++) if (rig_under(f, j, h->joint)) held.p[j] = h->joint != h->hand->joint; }
    size_t many = f->skin.n < f->mesh.at.n ? f->skin.n : f->mesh.at.n;
    for (size_t i = 0; i < many; i += step ? step : 1) {
        SkinAt p = {f->mesh.at.p[i], f->skin.p[i]};
        size_t j = p.on.c[0].bone, k = AT(of, j);
        if (AT(held, j)) continue;
        if (k == 1 || k == 2) { PUSH(m, out.arms[k - 1], p); continue; }
        if (k > 2 && rig_under(f, j, d->legs[k - 3][2])) PUSH(m, out.feet[k - 3], p);
        PUSH(m, out.body, p);
    }
    return out;
}
static float low(Mem *m, const Lying *l, SkinAts at, Pose p) {
    Xfs by = {0};
    rig_moves(m, l->f, p, &by);
    float o = 3.40282347e+38f;
    for (size_t i = 0; i < at.n; i++) { Xf x = rig_blend(by, &at.p[i].on); o = leastf(o, xf_point(&x, at.p[i].at).c[2]); }
    return o;
}
/// Put down or up so that it lies on the floor.
void lying_put(const Lying *l, const Doll *d, Pose p, float floor, float much) {
    if (!l->body.n) return;
    Mem own;
    mem_open(&own);
    float off = low(&own, l, l->body, p) - floor;
    // Never in it, even as it only begins to be put down.
    off = off * (off < 0.f ? leastf(much * 5.f, 1.f) : much);
    size_t parent = AT(l->f->joints, d->pelvis).parent;
    Trs up = parent == NO_BONE ? TRS_HERE : member_at(l->f, p, parent), g = trs_then(&up, &AT(p, d->pelvis));
    g.t.c[2] -= off;
    AT(p, d->pelvis) = trs_from(&g, &up);
    mem_close(&own);
    lying_arms(l, d, p, floor);
}
static void out_of_it(const Lying *l, SkinAts skin, const size_t limb[3], Pose p, float floor) {
    if (!skin.n) return;
    Mem own;
    mem_open(&own);
    for (int i = 0; i < 4; i++) {
        float under = floor - low(&own, l, skin, p);
        if (under < 0.001f) break;
        V3 to = member_at(l->f, p, limb[2]).t;
        member_bend(l->f, p, limb, v3(to.c[0], to.c[1], to.c[2] + under * 1.1f), NULL, 1.f, 0.f);
    }
    mem_close(&own);
}
/// Feet not through the floor. A knee that is, is not brought out of it by its foot: `lying_put` has it.
void lying_legs(const Lying *l, const Doll *d, Pose p, float floor) { for (int k = 0; k < 2; k++) out_of_it(l, l->feet[k], d->legs[k], p, floor); }
/// Hands and forearms not through the floor.
void lying_arms(const Lying *l, const Doll *d, Pose p, float floor) {
    for (int k = 0; k < 2; k++) {
        if (!d->has_arm[k]) continue;
        const size_t *a = d->arms[k];
        // Nowhere near it: nothing to look through.
        float high = floor + 0.22f * d->size;
        if (member_at(l->f, p, a[1]).t.c[2] > high && member_at(l->f, p, a[2]).t.c[2] > high) continue;
        out_of_it(l, l->arms[k], a, p, floor);
    }
}
