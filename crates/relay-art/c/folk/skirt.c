// What goes round both legs, a skirt, a gown, a long coat, a tabard: hung on the legs it is drawn out between them by every stride. So everybody of a
// crowd that has any such thing has the same few bones for it, down from the hips in COLUMNS_ rows round him, and in his walk they go where his legs
// push them. (dress/swing.c hangs one garment on as many bones as that one needs; those are no two people's alike, and here all share theirs.)
#include <float.h>
#include <stdlib.h>
#include "folk/in.h"
#include "dress/swung.h"

static float ease01(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
enum { COLUMNS_ = FOLK_COLUMNS, DOWN_ = FOLK_DOWN };
#define SLACK 0.024f                                               // so far before a leg the cloth goes

static V3 way_of(int c) { const float a = 6.2831853f * (float)c / (float)COLUMNS_; return v3(sinf(a), -cosf(a), 0.f); }
static size_t bone_of(const Words *all, const char *name) { for (size_t i = 0; i < all->n; i++) if (!strcmp(all->p[i], name)) return i; return NO_BONE; }
const char *folk_skirt_bone(Mem *m, int column, int down) { return rig_words(m, "skirt_%02d_%02d", column + 1, down + 1); }
FolkLimb folk_limb(const char *n) {
    const size_t l = strlen(n); const bool leg = !strncmp(n, "thigh", 5) || !strncmp(n, "calf", 4) || !strncmp(n, "foot", 4) || !strncmp(n, "ball", 4);
    if (!strncmp(n, "skirt_", 6)) return !strcmp(n + l - 2, "01") ? FOLK_SKIRT_TOP : FOLK_SKIRT;
    if (leg) return l > 2 && n[l - 1] == 'r' ? FOLK_RIGHT : FOLK_LEFT;
    return !strcmp(n, "pelvis") ? FOLK_HIPS : !strncmp(n, "spine", 5) ? FOLK_BACK : FOLK_REST;
}
bool folk_goes_round(const Mesh *mesh, float hip) {
    // Not far over its hem it goes through the middle about as far before or behind it as it goes anywhere: two legs beside each other do not.
    float lo = FLT_MAX, hi = -FLT_MAX, hem = FLT_MAX, before = 0.f, behind = 0.f;
    for (size_t v = 0; v < mesh->at.n; v++) hem = leastf(hem, mesh->at.p[v].c[2]);
    if (!(hem < hip * 0.8f)) return false;
    const float under = hem + 0.2f * (hip - hem);
    for (size_t v = 0; v < mesh->at.n; v++) { const V3 p = mesh->at.p[v]; if (p.c[2] < under) { lo = leastf(lo, p.c[1]); hi = mostf(hi, p.c[1]); } }
    const float mid = 0.5f * (lo + hi), half = 0.5f * (hi - lo);
    for (size_t t = 0; t < faces_of(mesh); t++) for (int k = 0; k < 3; k++) {
        const uint32_t *v = SPAN(mesh->corners, 3 * t, 3); const V3 a = AT(mesh->at, v[k]), b = AT(mesh->at, v[(k + 1) % 3]); const float d = a.c[0] - b.c[0];
        if (a.c[2] > under || b.c[2] > under || (a.c[0] > 5e-4f && b.c[0] > 5e-4f) || (a.c[0] < -5e-4f && b.c[0] < -5e-4f)) continue;
        const float y = (fabsf(d) > 1e-5f ? a.c[1] + (b.c[1] - a.c[1]) * withinf(a.c[0] / d, 0.f, 1.f) : a.c[1]) - mid;
        before = mostf(before, -y); behind = mostf(behind, y);
    }
    return mostf(before, behind) > 0.25f * half;
}

static int by_key(const void *a, const void *b) { const uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return (x > y) - (x < y); }
LIST(uint64_t, SideKeys);
/// Pairs of places that face each other over an opening, where a coat is not shut: beside each other as if it were.
static Ids over_gap(Mem *m, const FolkRound *r, V3 mid) {
    SideKeys all = {0}; Flags rim = {0}; Ids edge = {0}, o = {0};
    for (size_t c = 0; c < r->corners.n; c++) { const uint32_t a = AT(r->sewn, r->corners.p[c]), b = AT(r->sewn, r->corners.p[c % 3 == 2 ? c - 2 : c + 1]); if (a != b) PUSH(m, all, (uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a)); }
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_key);
    SIZED(m, rim, r->at.n); FILL(rim, 0);
    for (size_t i = 0; i < all.n; i++) if ((!i || all.p[i - 1] != all.p[i]) && (i + 1 == all.n || all.p[i + 1] != all.p[i])) {
        // An edge that goes down is one of an opening, one that goes round is a hem.
        const uint32_t a = (uint32_t)(all.p[i] >> 32), b = (uint32_t)all.p[i]; const V3 d = sub(AT(r->at, a), AT(r->at, b));
        if (fabsf(d.c[2]) > 0.7f * len(d)) rim.p[a] = rim.p[b] = 1;
    }
    for (size_t v = 0; v < rim.n; v++) if (rim.p[v] && r->at.p[v].c[2] < mid.c[2] + 0.1f) PUSH(m, edge, (uint32_t)v);
    for (size_t i = 0; i < edge.n; i++) {
        const V3 p = r->at.p[edge.p[i]]; float best = 0.28f; uint32_t to = UINT32_MAX;
        for (size_t k = 0; k < edge.n; k++) { const V3 q = r->at.p[edge.p[k]]; const float d = len(sub(p, q)); if ((p.c[0] - mid.c[0]) * (q.c[0] - mid.c[0]) < 0.f && (p.c[1] - mid.c[1]) * (q.c[1] - mid.c[1]) > 0.f && fabsf(p.c[2] - q.c[2]) < 0.03f && d < best) { best = d; to = edge.p[k]; } }
        if (to != UINT32_MAX) { PUSH(m, o, edge.p[i]); PUSH(m, o, to); }
    }
    return o;
}
/// Which places are of something small that only lies on it, a belt, a pocket, a flap; none: empty. main_: the corners of the rest.
static Flags laid_only(Mem *m, const FolkRound *r, Ids *main_) {
    const size_t n = r->at.n; Ids of = {0}, many = {0}; uint32_t most_ = 0; Flags o = {0}; bool any = false;
    for (size_t v = 0; v < n; v++) PUSH(m, of, AT(r->sewn, v));
#define ROOT(x) ({ uint32_t x_ = (x); while (AT(of, x_) != x_) { of.p[x_] = of.p[of.p[x_]]; x_ = of.p[x_]; } x_; })
    for (size_t c = 0; c < r->corners.n; c++) { const uint32_t a = ROOT(r->corners.p[c]), b = ROOT(r->corners.p[c % 3 == 2 ? c - 2 : c + 1]); if (a != b) of.p[a > b ? a : b] = a < b ? a : b; }
    SIZED(m, many, n); FILL(many, 0);
    for (size_t c = 0; c < r->corners.n; c += 3) { const uint32_t a = ROOT(r->corners.p[c]); if (++many.p[a] > many.p[most_]) most_ = a; }
    for (size_t v = 0; v < n; v++) { const uint32_t is = ROOT((uint32_t)v); PUSH(m, o, many.p[is] && many.p[is] * 4 <= many.p[most_]); any |= o.p[v]; }
#undef ROOT
    for (size_t c = 0; c < r->corners.n; c++) if (!o.p[r->corners.p[c - c % 3]]) PUSH(m, *main_, r->corners.p[c]);
    return any ? o : (Flags){0};
}
/// As much cloth to each row as to the next: how far it is round it from one to the other is measured at a few heights, and the rows go by that.
static void shared_out(Mem *m, const FolkRound *r, float top, Floats *a) {
    enum { BANDS = 5, BINS = 48 };
    float hem = FLT_MAX, long_[BANDS][BINS] = {{0}}, much[BANDS][BINS] = {{0}}, to[BANDS][BINS + 1] = {{0}}; const float all = (float)COLUMNS_; (void)m;
    for (size_t v = 0; v < a->n; v++) if (r->some.p[v]) hem = leastf(hem, r->at.p[v].c[2]);
    if (!(hem < top - 0.05f)) return;
    for (size_t c = 0; c < r->corners.n; c++) {
        const uint32_t p = r->corners.p[c], q = r->corners.p[c % 3 == 2 ? c - 2 : c + 1]; const V3 d = sub(r->at.p[p], r->at.p[q]); const float l = hypotf(d.c[0], d.c[1]), z = 0.5f * (r->at.p[p].c[2] + r->at.p[q].c[2]);
        float x = a->p[p], y = a->p[q] - x;
        y -= all * roundf(y / all);
        if (y < 0.f) { x += y; y = -y; }
        if (y < 1e-3f || y > 1.5f || z > top) continue;
        const int k = (int)withinf((z - hem) / (top - hem) * (float)BANDS, 0.f, (float)BANDS - 1.f);
        for (int b = (int)floorf(x / all * (float)BINS); (float)b * all / (float)BINS < x + y; b++) { const int i = (b % BINS + BINS) % BINS; long_[k][i] += l * l / y; much[k][i] += l; }
    }
    for (int k = 0; k < BANDS; k++) {
        float mean = 0.f, sum = 0.f, off = 0.f; int had = 0;
        for (int i = 0; i < BINS; i++) if (much[k][i] > 0.f) { long_[k][i] /= much[k][i]; mean += long_[k][i]; had++; }
        if (had < BINS / 2) { for (int i = 0; i <= BINS; i++) to[k][i] = (float)i * all / (float)BINS; continue; }
        mean /= (float)had;
        for (int i = 0; i < BINS; i++) { to[k][i] = sum; sum += much[k][i] > 0.f ? long_[k][i] : mean; }
        to[k][BINS] = sum;
        for (int i = 0; i <= BINS; i++) to[k][i] *= all / sum;
        // And none of them turns round him for that.
        for (int i = 0; i < BINS; i++) off += (to[k][i] - (float)i * all / (float)BINS) / (float)BINS;
        for (int i = 0; i <= BINS; i++) to[k][i] -= off;
    }
    for (size_t v = 0; v < a->n; v++) {
        const float f = withinf((r->at.p[v].c[2] - hem) / (top - hem) * (float)BANDS - 0.5f, 0.f, (float)BANDS - 1.f), b = withinf(a->p[v] / all, 0.f, 0.99999f) * (float)BINS; const int k = (int)leastf(f, (float)BANDS - 2.f), i = (int)b; float x[2];
        for (int q = 0; q < 2; q++) x[q] = to[k + q][i] + (to[k + q][i + 1] - to[k + q][i]) * (b - (float)i);
        const float is = x[0] + (x[1] - x[0]) * (f - (float)k);
        a->p[v] = is - all * floorf(is / all);
    }
}
/// Which of its rows each place belongs to, 0 to COLUMNS_. By where it is round him, but evened out along the cloth: that sinks in between two legs that
/// stand apart, and seen from the middle a hand's breadth of it there would be a quarter of all the way round.
static Floats around(Mem *m, const FolkRound *r, const FolkRound *over, V3 mid) {
    const size_t n = r->at.n; V2s way = {0}, next = {0}; Floats o = {0}, many = {0}, holds = {0}; float edge = 0.f, wide_[2] = {0.05f, 0.05f};
    for (size_t v = 0; v < n; v++) if (r->some.p[v] && AT(r->at, v).c[2] < mid.c[2]) for (int a = 0; a < 2; a++) wide_[a] = mostf(wide_[a], fabsf(r->at.p[v].c[a] - mid.c[a]));
    for (size_t v = 0; v < n; v++) { const V3 p = sub(AT(r->at, v), mid); const float x = p.c[0] / wide_[0], y = p.c[1] / wide_[1], l = mostf(hypotf(x, y), 1e-6f); PUSH(m, way, ((V2){{x / l, -y / l}})); }
    SIZED(m, many, n); FILL(many, 0.f); SIZED(m, next, n);
    // As fast round him per centimetre of it wherever its triangles are small, or long and thin: by how wide the corner over each side is.
    for (size_t c = 0; c < r->corners.n; c++) { const uint32_t a = AT(r->sewn, r->corners.p[c]), b = AT(r->sewn, r->corners.p[c % 3 == 2 ? c - 2 : c + 1]); const V3 o_ = AT(r->at, AT(r->sewn, r->corners.p[c - c % 3 + (c + 2) % 3])), x = sub(r->at.p[a], o_), y = sub(r->at.p[b], o_); const float l = len(sub(r->at.p[a], r->at.p[b])), by = withinf(0.5f * dot(x, y) / mostf(len(cross(x, y)), 1e-9f), 0.02f, 6.f); PUSH(m, holds, by); many.p[a] += by; many.p[b] += by; edge += l; }
    const Ids gap = over_gap(m, r, mid);
    for (size_t i = 0; i + 1 < gap.n; i += 2) { const float by = withinf(0.5f * edge / (float)mostf(1.f, (float)r->corners.n) / mostf(len(sub(r->at.p[gap.p[i]], r->at.p[gap.p[i + 1]])), 0.01f), 0.1f, 2.f); PUSH(m, holds, by); many.p[gap.p[i]] += by; many.p[gap.p[i + 1]] += by; }
    edge = r->corners.n ? mostf(edge / (float)r->corners.n, 1e-3f) : 1.f;
    const int rounds = (int)withinf(0.9f / (edge * edge), 100.f, 3000.f);
    for (int part = 0; part < (over ? 2 : 1); part++) {
        for (int i = 0; i < (part ? 12 : rounds); i++) {
            FILL(next, ((V2){{0.f, 0.f}}));
            for (size_t c = 0; c < r->corners.n; c++) { const uint32_t a = r->sewn.p[r->corners.p[c]], b = r->sewn.p[r->corners.p[c % 3 == 2 ? c - 2 : c + 1]]; for (int k = 0; k < 2; k++) { next.p[a].c[k] += holds.p[c] * way.p[b].c[k]; next.p[b].c[k] += holds.p[c] * way.p[a].c[k]; } }
            for (size_t j = 0; j + 1 < gap.n; j += 2) { const uint32_t a = gap.p[j], b = gap.p[j + 1]; const float by = AT(holds, r->corners.n + j / 2); for (int k = 0; k < 2; k++) { next.p[a].c[k] += by * way.p[b].c[k]; next.p[b].c[k] += by * way.p[a].c[k]; } }
            for (size_t v = 0; v < n; v++) if (many.p[v] > 0.f) { V2 x; for (int k = 0; k < 2; k++) x.c[k] = 0.15f * way.p[v].c[k] + 0.85f * next.p[v].c[k] / many.p[v]; const float l = hypotf(x.c[0], x.c[1]); if (l > 1e-4f) way.p[v] = (V2){{x.c[0] / l, x.c[1] / l}}; }
        }
        if (part) continue;
        Ids main_ = {0}; const Flags laid = laid_only(m, r, &main_);
        if (laid.n) {
            const Bvh own = bvh_new(m, mesh_tri3s(m, r->at, main_), 1);
            for (size_t v = 0; v < n; v++) { Near is; V2 x = {{0.f, 0.f}}; if (!laid.p[v] || !bvh_nearest(&own, r->at.p[v], 0.15f, &is)) continue; for (int k = 0; k < 3; k++) { const V2 y = way.p[AT(r->sewn, AT(main_, 3 * (size_t)is.tri + (size_t)k))]; x.c[0] += y.c[0]; x.c[1] += y.c[1]; } const float l = hypotf(x.c[0], x.c[1]); if (l > 1e-3f) way.p[v] = (V2){{x.c[0] / l, x.c[1] / l}}; }
        }
        if (!over) continue;
        const Bvh on = bvh_new(m, mesh_tri3s(m, over->at, over->corners), 1);
        for (size_t v = 0; v < n; v++) {
            Near is;
            if (r->at.p[v].c[2] > mid.c[2] + 0.15f || !bvh_nearest(&on, r->at.p[v], 0.09f, &is)) continue;
            const float a = AT(over->round, AT(over->corners, 3 * (size_t)is.tri)) / (float)COLUMNS_ * 6.2831853f, by = withinf((0.09f - len(sub(is.at, r->at.p[v]))) / 0.03f, 0.f, 1.f);
            V2 x = {{way.p[v].c[0] + (sinf(a) - way.p[v].c[0]) * by, way.p[v].c[1] + (cosf(a) - way.p[v].c[1]) * by}}; const float l = hypotf(x.c[0], x.c[1]);
            if (l > 1e-3f) way.p[v] = (V2){{x.c[0] / l, x.c[1] / l}};
        }
        for (size_t v = 0; v < n; v++) way.p[v] = way.p[AT(r->sewn, v)];
    }
    for (size_t v = 0; v < n; v++) { const V2 x = way.p[AT(r->sewn, v)]; const float a = atan2f(x.c[0], x.c[1]) / 6.2831853f * (float)COLUMNS_; PUSH(m, o, a < 0.f ? a + (float)COLUMNS_ : a); }
    if (!over) shared_out(m, r, mid.c[2], &o);
    return o;
}
/// Where its bones stand on somebody, by what he has on.
FolkSkirt folk_skirt(Mem *m, const Words *bones, const Joints *joints, float lift, FolkRounds on) {
    FolkSkirt o = {.first = bone_of(bones, folk_skirt_bone(m, 0, 0))}; Pose rest = {0}, g = {0}; const size_t hips = bone_of(bones, "pelvis"), legs[2] = {bone_of(bones, "thigh_l"), bone_of(bones, "thigh_r")};
    if (o.first == NO_BONE || hips == NO_BONE || legs[0] == NO_BONE || legs[1] == NO_BONE) return (FolkSkirt){.first = NO_BONE};
    for (size_t j = 0; j < joints->n; j++) PUSH(m, rest, joints->p[j].rest);
    rig_globals(m, joints, rest, &g);
    o.mid = mul(add(AT(g, legs[0]).t, AT(g, legs[1]).t), 0.5f);
    o.mid.c[2] -= lift; o.top = o.mid.c[2]; o.hips = AT(g, hips).r;
    const float hip = o.top; float hem = FLT_MAX;
    for (size_t i = 0; i < on.n; i++) for (size_t v = 0; v < on.p[i].at.n; v++) if (on.p[i].some.p[v]) hem = leastf(hem, on.p[i].at.p[v].c[2]);
    o.hem = hem < hip * 0.8f ? mostf(hem, 0.f) : hip * 0.5f;
    const float step = (o.top - o.hem) / (float)DOWN_;
    V3 all[DOWN_ + 1][COLUMNS_] = {{{{0}}}}; float much[DOWN_ + 1][COLUMNS_] = {{0}};
    for (size_t i = 0; i < on.n; i++) {
        const FolkRound *r = &on.p[i]; const Floats a = around(m, r, NULL, o.mid);
        for (int k = 0; k <= DOWN_; k++) for (size_t v = 0; v < a.n; v++) {
            const V3 p = r->at.p[v]; const float off = fabsf(p.c[2] - o.top + step * (float)k) / (0.6f * step), side = fabsf(a.p[v] - floorf(a.p[v] + 0.5f)); const int c = (int)(a.p[v] + 0.5f) % COLUMNS_;
            if (off > 1.f || !r->some.p[v]) continue;
            const float by = (1.05f - off) * (1.f - 1.8f * side);
            all[k][c] = add(all[k][c], mul(p, by)); much[k][c] += by;
        }
    }
    for (int k = 0; k <= DOWN_; k++) for (int c = 0; c < COLUMNS_; c++) {
        const V3 d = way_of(c), p = much[k][c] > 1e-3f ? mul(all[k][c], 1.f / much[k][c]) : k ? o.ring[c][k - 1] : add(o.mid, v3(d.c[0] * 0.17f * hip, d.c[1] * 0.12f * hip, 0.f));
        o.ring[c][k] = v3(p.c[0], p.c[1], o.top - step * (float)k);
    }
    o.is = on.n > 0;
    return o;
}
/// Its bones, after all others, each upright as it stands.
void folk_skirt_joints(Mem *m, const FolkSkirt *s, const Words *bones, float lift, Joints *joints) {
    Pose rest = {0}, g = {0}; const size_t hips = bone_of(bones, "pelvis");
    if (s->first == NO_BONE) return;
    if (joints->n != s->first) give_up("bones of a skirt among others");
    for (size_t j = 0; j < joints->n; j++) PUSH(m, rest, joints->p[j].rest);
    rig_globals(m, joints, rest, &g);
    const Trs up = AT(g, hips); const Quat back = quat_inv(up.r);
    for (int c = 0; c < COLUMNS_; c++) for (int k = 0; k < DOWN_; k++) {
        const V3 p = s->ring[c][k]; Trs x = {k ? sub(p, s->ring[c][k - 1]) : quat_turn(back, sub(add(p, v3(0.f, 0.f, lift)), up.t)), k ? STILL : back, v3(1.f, 1.f, 1.f)};
        PUSH(m, *joints, ((Joint){.name = AT(*bones, s->first + (size_t)(c * DOWN_ + k)), .parent = k ? joints->n - 1 : hips, .rest = x}));
    }
}
/// What is only laid on it, a belt and the end that hangs from one, goes with the cloth under it, not each point of it for itself.
static void laid_on(Mem *m, const FolkRound *r, Hangs *hang) {
    Ids main_ = {0}; const Flags laid = laid_only(m, r, &main_); const Hangs was = COPY_OF(m, *hang);
    if (!laid.n) return;
    const Bvh on = bvh_new(m, mesh_tri3s(m, r->at, main_), 1);
    *hang = COPY_OF(m, *hang);
    for (size_t v = 0; v < laid.n; v++) {
        Near is; Shares w = {0};
        if (!laid.p[v] || !bvh_nearest(&on, r->at.p[v], 0.08f, &is)) continue;
        for (int k = 0; k < 3; k++) {
            const uint32_t c = AT(main_, 3 * (size_t)is.tri + (size_t)k); const float by = 1.f / (len(sub(r->at.p[c], is.at)) + 2e-3f);
            for (int j = 0; j < HANGS; j++) if (was.p[c].c[j].by > 0.f) { size_t q = 0; while (q < w.n && w.p[q].bone != was.p[c].c[j].bone) q++; if (q < w.n) w.p[q].by += by * was.p[c].c[j].by; else PUSH(m, w, ((Share){was.p[c].c[j].bone, by * was.p[c].c[j].by})); }
        }
        hang->p[v] = rig_hang_on(w, 6);
    }
    for (size_t v = 0; v < laid.n; v++) hang->p[v] = hang->p[r->sewn.p[v]];
}
/// What a garment that goes round both legs hangs on instead of them. over: one that is worn over it, whose rows are its own where they lie on each
/// other; its own are left in `r`.
void folk_skirted(Mem *m, const FolkSkirt *s, const Words *bones, FolkRound *r, const FolkRound *over, Hangs *hang) {
    Hangs o = {0}; const V3s at = r->at; const Floats round_ = r->round = around(m, r, over, s->mid);
    for (size_t v = 0; v < at.n; v++) {
        const Hang was = AT(*hang, v); float leg = 0.f, arm = 0.f; Shares w = {0};
        for (int j = 0; j < HANGS; j++) if (was.c[j].by > 0.f) { const FolkLimb is = folk_limb(AT(*bones, was.c[j].bone)); if (is == FOLK_LEFT || is == FOLK_RIGHT) leg += was.c[j].by; if (is == FOLK_REST) arm += was.c[j].by; }
        const float down = (s->top - at.p[v].c[2]) / mostf(s->top - s->hem, 0.05f) * (float)DOWN_, low = ease01(withinf((s->top + 0.01f - at.p[v].c[2]) / 0.16f, 0.f, 1.f)), by = withinf(mostf(leg, low) * (1.f - arm), 0.f, 1.f);
        const float a = round_.p[v]; int k = 0;
        const int c = (int)a % COLUMNS_, next = (c + 1) % COLUMNS_; const float side = a - floorf(a);
        // Round each joint of a row the two bones that meet there share it.
        float after = 0.f;
        for (int j = 1; j < DOWN_; j++) if (down > (float)j - 0.25f) { k = j - 1; after = ease01(withinf((down - (float)j + 0.25f) / 0.5f, 0.f, 1.f)); }
        for (int j = 0; j < HANGS; j++) if (was.c[j].by > 0.f) { const FolkLimb is = folk_limb(AT(*bones, was.c[j].bone)); if (is != FOLK_LEFT && is != FOLK_RIGHT) PUSH(m, w, ((Share){was.c[j].bone, was.c[j].by / mostf(1.f - leg, 1e-3f) * (1.f - by)})); }
        for (int q = 0; q < 2; q++) for (int j = 0; j < 2; j++) { const float x = by * (q ? side : 1.f - side) * (j ? after : 1.f - after); if (x > 1e-3f) PUSH(m, w, ((Share){(uint16_t)(s->first + (size_t)((q ? next : c) * DOWN_ + k + j)), x})); }
        PUSH(m, o, w.n ? rig_hang_on(w, 4) : was);
    }
    *hang = o;
    laid_on(m, r, hang);
}
static int by_size(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
/// How thick each leg is, at the hip, the knee, the ankle and the toes, by the skin and what else is on that leg alone.
void folk_legs(FolkSkirt *s, const Words *bones, const Pose *g, float lift, V3s at, const Hangs *hang) {
    static const char *const OF[2][4] = {{"thigh_l", "calf_l", "foot_l", "ball_l"}, {"thigh_r", "calf_r", "foot_r", "ball_r"}};
    for (int i = 0; i < 2; i++) for (int k = 0; k < 4; k++) s->leg[i][k] = bone_of(bones, OF[i][k]);
    Floats all[4] = {{0}}; Mem own; mem_open(&own);
    for (size_t v = 0; v < at.n; v++) {
        const Share x = AT(*hang, v).c[0];
        if (x.by < 0.55f) continue;
        for (int i = 0; i < 2; i++) for (int k = 0; k < 3; k++) if (x.bone == s->leg[i][k] && s->leg[i][k + 1] != NO_BONE) {
            const V3 a = sub(AT(*g, s->leg[i][k]).t, v3(0.f, 0.f, lift)), b = sub(AT(*g, s->leg[i][k + 1]).t, v3(0.f, 0.f, lift)), d = sub(b, a); const float t = withinf(dot(sub(at.p[v], a), d) / mostf(dot(d, d), 1e-6f), 0.f, 1.f), r = len(sub(at.p[v], add(a, mul(d, t))));
            // At the hip there is a seat too: what a leg pushes is thinner.
            if (k == 0 && t < 0.25f) continue;
            PUSH(&own, all[k + (t > 0.5f)], leastf(r, k == 0 && t <= 0.5f ? 0.11f : 0.13f));
        }
    }
    // As thick as nearly all of it is, for before a thigh there is more than behind it.
    for (int k = 0; k < 4; k++) if (all[k].n) { qsort(all[k].p, all[k].n, sizeof *all[k].p, by_size); s->thick[k] = mostf(s->thick[k], AT(all[k], all[k].n * 9 / 10)); }
    mem_close(&own);
    for (int k = 0; k < 4; k++) s->thick[k] = mostf(s->thick[k], 0.035f);
}

// Where the legs push it. At each height it hangs in is a line round him: round both legs, round itself as it hangs by itself, and tight between.
// As long as that line is now, its rows stand along it as far apart as they do at rest, so that a stride draws out all of the cloth a little, and not
// what is between two legs to rags.
typedef struct { V2 at[COLUMNS_][DOWN_ + 1]; } Line; LIST(Line, Lines);
static float cross2(V2 a, V2 b, V2 c) { return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]); }
static int by_x(const void *a, const void *b) { const V2 *x = a, *y = b; return x->c[0] != y->c[0] ? (x->c[0] < y->c[0] ? -1 : 1) : x->c[1] < y->c[1] ? -1 : x->c[1] > y->c[1]; }
/// The tight line round points, counterclockwise from above.
static void round_all(Mem *m, V2s *in, V2s *out) {
    out->n = 0;
    qsort(in->p, in->n, sizeof *in->p, by_x);
    for (int side = 0; side < 2; side++) {
        const size_t from = out->n;
        for (size_t i = 0; i < in->n; i++) { const V2 p = in->p[side ? in->n - 1 - i : i]; while (out->n >= from + 2 && cross2(out->p[out->n - 2], out->p[out->n - 1], p) <= 0.f) out->n--; PUSH(m, *out, p); }
        out->n--;
    }
}
static V2 mix2(V2 a, V2 b, float t) { return (V2){{a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t}}; }
static float far2(V2 a, V2 b) { return hypotf(a.c[0] - b.c[0], a.c[1] - b.c[1]); }
/// The rows of a height along a line; `part`: how far round each is at rest, from 0 to 1; `was`: where it is then.
/// long_: how long that was. Between any two of them is as much cloth, so the wider it is pushed the more evenly they stand.
static void along(const V2s *line, const float rest[COLUMNS_], float long_, const V2 was[COLUMNS_], V2 out[COLUMNS_]) {
    float all = 0.f, sum[2] = {0.f, 0.f}, part[COLUMNS_];
    for (size_t i = 0; i < line->n; i++) all += far2(line->p[i], line->p[(i + 1) % line->n]);
    const float even = withinf((all / mostf(long_, 1e-6f) - 1.05f) / 0.35f, 0.f, 1.f);
    for (int c = 0; c < COLUMNS_; c++) part[c] = rest[c] + ((float)c / (float)COLUMNS_ - rest[c]) * even;
    // From where it starts so that all of them together are as near as can be to where they were.
    for (int c = 0; c < COLUMNS_; c++) {
        float best = FLT_MAX, at = 0.f, gone = 0.f;
        for (size_t i = 0; i < line->n; i++) {
            const V2 a = line->p[i], b = line->p[(i + 1) % line->n]; const float l = far2(a, b), t = l > 1e-9f ? withinf(((was[c].c[0] - a.c[0]) * (b.c[0] - a.c[0]) + (was[c].c[1] - a.c[1]) * (b.c[1] - a.c[1])) / (l * l), 0.f, 1.f) : 0.f, d = far2(mix2(a, b, t), was[c]);
            if (d < best) { best = d; at = gone + l * t; }
            gone += l;
        }
        const float turn = 6.2831853f * (at / all - part[c]);
        sum[0] += cosf(turn); sum[1] += sinf(turn);
    }
    const float start = atan2f(sum[1], sum[0]) / 6.2831853f;
    for (int c = 0; c < COLUMNS_; c++) {
        float to = start + part[c]; size_t i = 0;
        to = (to - floorf(to)) * all;
        while (i + 1 < line->n && to > far2(line->p[i], line->p[i + 1])) { to -= far2(line->p[i], line->p[i + 1]); i++; }
        const V2 a = line->p[i], b = line->p[(i + 1) % line->n]; const float l = far2(a, b);
        out[c] = mix2(a, b, l > 1e-9f ? withinf(to / l, 0.f, 1.f) : 0.f);
    }
}
static void where(const FolkSkirt *s, const Pose *g, size_t hips, const Line *line, V3 at[COLUMNS_][DOWN_ + 1], Quat *yaw, V3 *mid) {
    const V3 way = quat_turn(AT(*g, hips).r, quat_turn(quat_inv(s->hips), v3(0.f, -1.f, 0.f)));
    *yaw = quat_axis(v3(0.f, 0.f, 1.f), atan2f(way.c[0], -way.c[1]));
    *mid = mul(add(AT(*g, s->leg[0][0]).t, AT(*g, s->leg[1][0]).t), 0.5f);
    for (int c = 0; c < COLUMNS_; c++) {
        at[c][0] = AT(*g, s->first + (size_t)(c * DOWN_)).t;
        for (int k = 1; k <= DOWN_; k++) {
            const float l = len(sub(s->ring[c][k], s->ring[c][k - 1])); V3 h = sub(add(*mid, quat_turn(*yaw, v3(line->at[c][k].c[0], line->at[c][k].c[1], 0.f))), at[c][k - 1]);
            h.c[2] = 0.f;
            const float far = len(h), most_ = 0.94f * l;
            if (far > most_) h = mul(h, most_ / far);
            h.c[2] = -sqrtf(mostf(l * l - dot(h, h), 0.f));
            at[c][k] = add(at[c][k - 1], h);
        }
    }
}
/// How many times as wide as it hangs it is pushed at most.
float folk_skirt_walks(Mem *m, const FolkSkirt *s, const Joints *joints, size_t hips, Clip *clip) {
    Lines all = {0}; Poses g = {0}; const size_t n = clip->frames.n; const bool round_ = clip->looped && n > 2; Line rest; float part[DOWN_ + 1][COLUMNS_], long_[DOWN_ + 1]; V2s cloud = {0}, tight = {0}; const float step = (s->top - s->hem) / (float)DOWN_;
    float widest = 1.f;
    if (!s->is || s->first == NO_BONE || !n) return widest;
    for (int i = 0; i < 2; i++) for (int k = 0; k < 4; k++) if (s->leg[i][k] == NO_BONE) return widest;
    for (int k = 0; k <= DOWN_; k++) {
        float gone = 0.f;
        for (int c = 0; c < COLUMNS_; c++) rest.at[c][k] = (V2){{s->ring[c][k].c[0] - s->mid.c[0], s->ring[c][k].c[1] - s->mid.c[1]}};
        for (int c = 0; c < COLUMNS_; c++) { part[k][c] = gone; gone += far2(rest.at[c][k], rest.at[(c + 1) % COLUMNS_][k]); }
        long_[k] = gone;
        for (int c = 0; c < COLUMNS_; c++) part[k][c] /= mostf(gone, 1e-6f);
    }
    for (size_t f = 0; f < n; f++) {
        Pose x = {0}; Line line = rest; V3 at[COLUMNS_][DOWN_ + 1], mid; Quat yaw;
        rig_globals(m, joints, clip->frames.p[f], &x);
        // Pushed out it hangs higher, and other places of the legs are before it: so more than once.
        for (int turn = 0; turn < 3; turn++) {
            where(s, &x, hips, &line, at, &yaw, &mid);
            const Quat back = quat_inv(yaw); float high[DOWN_ + 1] = {0};
            for (int k = 1; k <= DOWN_; k++) for (int c = 0; c < COLUMNS_; c++) high[k] += at[c][k].c[2] / (float)COLUMNS_;
            // From the hem up, for it is taut from the hips down to what pushes it; and then down, for from there it hangs.
            for (int down = 0; down < 2; down++) for (int j = 1; j <= DOWN_; j++) {
                const int k = down ? j : DOWN_ + 1 - j;
                cloud.n = 0;
                for (int c = 0; c < COLUMNS_; c++) {
                    PUSH(m, cloud, mix2((V2){{0.f, 0.f}}, rest.at[c][k], 0.92f));
                    if (down) PUSH(m, cloud, line.at[c][k]);
                    if (k < DOWN_ && (down || j > 1)) PUSH(m, cloud, mix2(rest.at[c][0], line.at[c][k + 1], (float)k / (float)(k + 1)));
                    if (down && k > 1) PUSH(m, cloud, mix2((V2){{0.f, 0.f}}, line.at[c][k - 1], 0.95f));
                }
                for (int side = 0; side < 2; side++) for (int q = 0; q < 3; q++) for (int i = 0; i <= 8; i++) {
                    const float t = (float)i / 8.f, r = s->thick[q] + (s->thick[q + 1] - s->thick[q]) * t; const V3 a = AT(x, s->leg[side][q]).t, b = AT(x, s->leg[side][q + 1]).t, p = add(a, mul(sub(b, a), t)), in = quat_turn(back, sub(p, mid)); const float off = mostf(p.c[2] - high[k] - (k > 1 ? 0.45f : 0.2f) * step, high[k] - p.c[2] - (k < DOWN_ ? 0.45f * step : 0.02f));      // what is between two heights is pushed by both
                    if (off >= r) continue;
                    const float wide_ = (off > 0.f ? sqrtf(r * r - off * off) : r) + SLACK;
                    for (int w = 0; w < 12; w++) PUSH(m, cloud, ((V2){{in.c[0] + wide_ * cosf(0.52359878f * (float)w), in.c[1] + wide_ * sinf(0.52359878f * (float)w)}}));
                }
                V2 was[COLUMNS_], now[COLUMNS_];
                for (int c = 0; c < COLUMNS_; c++) was[c] = rest.at[c][k];
                round_all(m, &cloud, &tight);
                if (tight.n < 3) continue;
                { float l = 0.f; for (size_t i = 0; i < tight.n; i++) l += far2(tight.p[i], tight.p[(i + 1) % tight.n]); if (down && turn == 2 && k == DOWN_) widest = mostf(widest, l / mostf(long_[k], 1e-3f)); }
                along(&tight, part[k], long_[k], was, now);
                // Between two rows it goes straight, and a line that bends lies outside of that.
                for (int c = 0; c < COLUMNS_; c++) line.at[c][k] = mix2((V2){{0.f, 0.f}}, now[c], down ? 1.045f : 1.f);
            }
        }
        PUSH(m, all, line); PUSH(m, g, x);
    }
    // Which way round the tight line it lies can turn with a hair's breadth: a loop ends as it began.
    if (round_) all.p[n - 1] = all.p[0];
    // Cloth has weight: it is a little late for every push.
    for (int turn = 0; turn < 2; turn++) {
        const Lines was = COPY_OF(m, all);
        for (size_t f = 0; f < n; f++) {
            const size_t a = f ? f - 1 : round_ ? n - 2 : 0, b = f + 1 < n ? f + 1 : round_ ? 1 : n - 1;
            for (int c = 0; c < COLUMNS_; c++) for (int k = 1; k <= DOWN_; k++) for (int q = 0; q < 2; q++) all.p[f].at[c][k].c[q] = 0.3f * was.p[a].at[c][k].c[q] + 0.45f * was.p[f].at[c][k].c[q] + 0.25f * was.p[b].at[c][k].c[q];
        }
    }
    for (size_t f = 0; f < n; f++) {
        V3 at[COLUMNS_][DOWN_ + 1], mid; Quat yaw; Pose p = COPY_OF(m, clip->frames.p[f]);
        where(s, &g.p[f], hips, &all.p[f], at, &yaw, &mid);
        for (int c = 0; c < COLUMNS_; c++) {
            Quat up = AT(g.p[f], hips).r;
            for (int k = 0; k < DOWN_; k++) {
                const V3 was = quat_turn(yaw, unit(sub(s->ring[c][k + 1], s->ring[c][k]))), now = unit(sub(at[c][k + 1], at[c][k])); const Quat r = quat_norm(quat_mul(quat_between(was, now), yaw));
                AT(p, s->first + (size_t)(c * DOWN_ + k)).r = quat_norm(quat_mul(quat_inv(up), r));
                up = r;
            }
        }
        clip->frames.p[f] = p;
    }
    return widest;
}
/// So a game swings it by itself where it has no clip for it.
void folk_skirt_chains(Mem *m, const FolkSkirt *s, const Words *bones, Figure *f) {
    size_t cap = 0; struct Chain *is;
    if (!s->is || s->first == NO_BONE) return;
    is = mem_grow(m, NULL, &cap, 1, sizeof *is);
    *is = (struct Chain){"skirt", "pelvis", 0.02f};
    f->chains = (ChainOfs){0};
    for (int c = 0; c < COLUMNS_; c++) { ChainOf x = {.chain = is}; for (int k = 0; k < DOWN_; k++) PUSH(m, x.bones, AT(*bones, s->first + (size_t)(c * DOWN_ + k))); PUSH(m, f->chains, x); }
}
