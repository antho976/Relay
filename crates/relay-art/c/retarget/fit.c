// Bones for a body that came with none: a scan, a figure sculpted and never rigged. It stands, its arms away from it. What it is made of may be many
// shells, open and through one another, so it is first a crust of small cubes. How far each of them is along that crust says what is what: a foot is
// at the floor, a hand is as far as can be from head and feet both, an arm is all rings about a line until those rings are suddenly the trunk. The
// middles of the rings are where the bones go; what no ring says (a hip in its flesh, the back) is where a person's is.
#include <float.h>
#include <stdlib.h>
#include "human/grow.h"
#include "human/map.h"
#include "motion/move.h"
#include "retarget/in.h"

enum { TALL = 112 };                                      // cubes a height
#define FAR_OFF UINT32_MAX
typedef struct { V3s at; Floats wide, far; } Line;         // the middles of an arm's rings from the finger tips on, how wide each is, how far along it is
typedef struct { V3 up, bend, end; float thick, wrist; } Arm;    // wrist: how far that is from the finger tips along the crust
typedef struct { V3 mid; float half[2]; size_t n; } Slice; // half: how wide it is, and how deep
/// Half as wide as its ribs are: from the middle out as far as there is something, under the arms.
static float ribs(const Crust *c, float base, float tall, float mid) {
    float o = 0.f;
    for (float z = 0.66f; z < 0.735f; z += 0.02f) {
        bool in[TALL * 2] = {0}; size_t k = 0;
        for (size_t i = 0; i < c->at.n; i++) if (fabsf(c->at.p[i].c[2] - base - z * tall) < 0.6f * c->cell) { const float x = fabsf(c->at.p[i].c[0] - mid) / c->cell; if (x < (float)(TALL * 2)) in[(size_t)x] = true; }
        while (k < TALL * 2 && in[k]) k++;
        if ((float)k * c->cell < 0.15f * tall) o = mostf(o, (float)k * c->cell);
    }
    return o > 0.f ? o : 0.095f * tall;
}
/// The rings of what is nearest to `tip`, till they are the trunk; false where there is none such.
static bool arm_of(Mem *m, const Crust *c, uint32_t tip, float tall, float mid, float chest, Arm *out, float *upto, Ids *from_tip) {
    Ids one = {0}; Line l = {0};
    PUSH(m, one, tip);
    *from_tip = retarget_along(m, c, one);
    const float step = 1.5f * c->cell; const size_t most_ = (size_t)(0.6f * tall / step);
    V3s sum = {0}; Floats many = {0}, spread = {0};
    SIZED(m, sum, most_); FILL(sum, v3(0.f, 0.f, 0.f)); SIZED(m, many, most_); FILL(many, 0.f); SIZED(m, spread, most_); FILL(spread, 0.f);
#define RING(i) ((size_t)((float)AT(*from_tip, i) * 0.1f * c->cell / step))
    for (size_t i = 0; i < c->at.n; i++) if (AT(*from_tip, i) != FAR_OFF && RING(i) < most_) { sum.p[RING(i)] = add(sum.p[RING(i)], c->at.p[i]); many.p[RING(i)] += 1.f; }
    for (size_t k = 0; k < most_ && many.p[k] > 0.f; k++) PUSH(m, l.at, mul(sum.p[k], 1.f / many.p[k]));
    for (size_t i = 0; i < c->at.n; i++) if (AT(*from_tip, i) != FAR_OFF && RING(i) < l.at.n) spread.p[RING(i)] += len(sub(c->at.p[i], l.at.p[RING(i)]));
    for (size_t k = 0; k < l.at.n; k++) { PUSH(m, l.wide, spread.p[k] / many.p[k]); PUSH(m, l.far, k ? l.far.p[k - 1] + len(sub(l.at.p[k], l.at.p[k - 1])) : 0.f); }
#undef RING
    // How thick it is, by its forearm, sleeve and all; and where it is more than an arm.
    const size_t a = (size_t)(0.13f * tall / step), b = (size_t)(0.24f * tall / step); size_t end = b;
    if (l.at.n <= b + 2) return false;
    float thick = 0.f;
    for (size_t k = a; k < b; k++) thick += l.wide.p[k] / (float)(b - a);
    while (end < l.at.n && l.wide.p[end] < 1.45f * thick + 0.5f * c->cell) end++;
    if (end >= l.at.n || end <= b + 1 || thick > 0.075f * tall) return false;
    // The joint is further in, on the way its upper half goes, over the side of its ribs; no less than the arm is thick.
    const size_t back = (size_t)(0.09f * tall / step), last = end - 1;
    const V3 way = unit(sub(l.at.p[last], l.at.p[last > back ? last - back : 0])); const float in = fabsf(way.c[0]) > 0.2f ? (fabsf(l.at.p[last].c[0] - mid) - 1.04f * chest) / fabsf(way.c[0]) : 0.f, more = withinf(in, thick * 0.8f, 0.09f * tall), all = l.far.p[last] + more;
    out->up = add(l.at.p[last], mul(way, more));
    out->thick = thick;
    *upto = (float)end * step;
#define ON(share) ({ const float x_ = (share) * all; size_t k_ = 1; while (k_ < last && l.far.p[k_] < x_) k_++; lerp(l.at.p[k_ - 1], l.at.p[k_], withinf((x_ - l.far.p[k_ - 1]) / mostf(l.far.p[k_] - l.far.p[k_ - 1], 1e-6f), 0.f, 1.f)); })
    // The elbow is where it bends most, if it does; the wrist where it is thinnest.
    float best = 0.f, at = 0.59f, thin = FLT_MAX, wrist = 0.245f;
    for (float s = 0.52f; s < 0.665f; s += 0.01f) {
        const V3 p = ON(s), u = unit(sub(p, ON(0.27f))), v = unit(sub(out->up, p)); const float bent = to_degrees(acosf(withinf(dot(u, v), -1.f, 1.f))) - 60.f * fabsf(s - 0.59f);
        if (bent > best) { best = bent; if (bent > 14.f) at = s; }
    }
    for (size_t k = 1; k < last; k++) { const float s = l.far.p[k] / all; if (s > 0.20f && s < 0.36f && l.wide.p[k] < thin * 0.98f) { thin = l.wide.p[k]; wrist = s; } }
    out->bend = ON(at);
    size_t usual = 1;
    while (usual < last && l.far.p[usual] < 0.245f * all) usual++;
    if (thin > 0.8f * l.wide.p[usual]) wrist = (withinf(wrist, 0.21f, 0.29f) + 0.245f) * 0.5f;
    out->end = ON(wrist);
    for (size_t k = 1; k < last && l.far.p[k] < wrist * all; k++) out->wrist = (float)k * step;
#undef ON
    return true;
}
/// What is of the body at a height, but for its arms: side 0 is all of it.
static Slice slice(const Crust *c, const Flags *arm, float z, float deep, float mid, float side) {
    Slice o = {.mid = {{0.f, 0.f, z}}}; float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
    for (size_t i = 0; i < c->at.n; i++) {
        const V3 p = c->at.p[i];
        if (fabsf(p.c[2] - z) > deep || arm->p[i] || (side != 0.f && (p.c[0] - mid) * side <= 0.f)) continue;
        for (int k = 0; k < 2; k++) { lo[k] = leastf(lo[k], p.c[k]); hi[k] = mostf(hi[k], p.c[k]); }
        o.n++;
    }
    for (int k = 0; k < 2 && o.n; k++) { o.mid.c[k] = (lo[k] + hi[k]) * 0.5f; o.half[k] = (hi[k] - lo[k]) * 0.5f; }
    return o;
}
// ---- which bones a point can hang on: by what it is of, not by which are near, or a boot goes with the other leg
typedef enum { OF_TRUNK, OF_HIPS, OF_ARM, OF_LEG, OF_HAND } Of;
typedef struct { uint16_t bone; int side; Of of; bool first, hand; V3 a, b; } Tie;       // side: 1 left, 2 right; first: the trunk's skin goes with it too
LIST(Tie, Ties);
static Shares held_by(Mem *m, const Ties *all, V3 p, Of of, int side) {
    Shares o = {0}; float near = FLT_MAX;
#define MAY(h) (of == OF_TRUNK ? !(h)->side || (h)->first : of == OF_LEG ? (h)->of == OF_HIPS || ((h)->of == OF_LEG && (h)->side == side) : of == OF_HAND ? (h)->of == OF_HAND && (h)->side == side : ((h)->of == OF_ARM || (h)->hand) && (h)->side == side)
    for (size_t i = 0; i < all->n; i++) if (MAY(&all->p[i])) near = leastf(near, to_segment(p, all->p[i].a, all->p[i].b).far);
    near = mostf(near, 1e-4f);
    for (size_t i = 0; i < all->n; i++) {
        const Tie *h = &all->p[i]; const float x = MAY(h) ? expf(-(to_segment(p, h->a, h->b).far / near - 1.f) * 3.5f) : 0.f;
        if (!(x > 0.005f)) continue;
        // A hand goes to each of its fingers, and is one bone all the same.
        size_t k = 0; while (k < o.n && o.p[k].bone != h->bone) k++;
        if (k < o.n) o.p[k].by = mostf(o.p[k].by, x); else PUSH(m, o, ((Share){h->bone, x}));
    }
#undef MAY
    return o;
}
/// How often the skin is evened out at each point: as far on a scan of a million triangles as on one of ten thousand, a finger's less.
static Ids rounds_of(Mem *m, const Mesh *whole, const Flags *hand, float tall, size_t least) {
    Floats sum = {0}, n = {0}; Ids o = {0};
    SIZED(m, sum, whole->at.n); SIZED(m, n, sum.n); SIZED(m, o, sum.n); FILL(sum, 0.f); FILL(n, 0.f);
    for (size_t i = 0; i < whole->corners.n; i++) {
        const uint32_t a = AT(whole->corners, i), b = AT(whole->corners, i % 3 == 2 ? i - 2 : i + 1); const float far = len(sub(whole->at.p[a], whole->at.p[b]));
        AT(sum, a) += far; AT(sum, b) += far; n.p[a] += 1.f; n.p[b] += 1.f;
    }
    for (size_t v = 0; v < o.n; v++) {
        const float x = (hand->p[v] ? 0.0025f : 0.0085f) * tall * n.p[v] / mostf(sum.p[v], 1e-9f);
        o.p[v] = (uint32_t)((float)least * mostf(1.f, leastf(x * x, 32.f)));
    }
    return o;
}
/// Four bones hold a point, and which four changes from one to the next: less what the fifth would have, so that nothing leaps where it does.
static Shares but_four(Shares w) {
    float best[5] = {0.f};
    for (size_t i = 0; i < w.n; i++) { float x = w.p[i].by; for (int k = 0; k < 5; k++) if (x > best[k]) { const float t = best[k]; best[k] = x; x = t; } }
    if (best[4] < 0.99f * best[0]) for (size_t i = 0; i < w.n; i++) w.p[i].by = mostf(w.p[i].by - best[4], 0.f);
    return w;
}
static void hang(Mem *m, SkelBones *o, const char *name, const char *on, V3 at) { PUSH(m, *o, ((SkelBone){name, on, at})); }

/// Stood alike on both sides it is alike: what a cube more or less made of them goes.
static void alike(V3 *l, V3 *r, float mid, float near) {
    const V3 over = v3(2.f * mid - r->c[0], r->c[1], r->c[2]);
    if (len(sub(*l, over)) >= near) return;
    *l = lerp(*l, over, 0.5f); *r = v3(2.f * mid - l->c[0], l->c[1], l->c[2]);
}
/// How far it reaches along x and y above its middle: arms are held out to its sides.
static void reaches(const Mesh *mesh, Box3 b, float out[2]) {
    float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
    for (size_t v = 0; v < mesh->at.n; v++) if (mesh->at.p[v].c[2] > b.lo.c[2] + 0.45f * (b.hi.c[2] - b.lo.c[2])) for (int k = 0; k < 2; k++) { lo[k] = leastf(lo[k], mesh->at.p[v].c[k]); hi[k] = mostf(hi[k], mesh->at.p[v].c[k]); }
    for (int k = 0; k < 2; k++) out[k] = hi[k] - lo[k];
}
bool retarget_fit(Mem *to, Figure *f, unsigned threads, RetargetWay *way, const char **why) {
    Mem own, *m = &own; Box3 b; Crust c; bool ok = false; SkelBones bones = {0};
    if (way) *way = (RetargetWay){0.f, 1.f, 0.f};
#define NO(...) do { *why = rig_words(to, "bones=\"fit\": " __VA_ARGS__); goto over; } while (0)
    mem_open(m);
    if (f->mesh.at.n < 200 || !mesh_box(&f->mesh, &b)) NO("there is no body in %s", f->name);
    const float tall = b.hi.c[2] - b.lo.c[2]; float wide[2];
    for (int k = 0; k < 3; k++) if (!(fabsf(b.lo.c[k]) < 1e6f) || !(fabsf(b.hi.c[k]) < 1e6f)) NO("it is out of all measure");
    if (!(tall > 1e-3f) || b.hi.c[0] - b.lo.c[0] > 1.6f * tall || b.hi.c[1] - b.lo.c[1] > 1.6f * tall) NO("it does not stand: a person upright, arms away from the sides, is what bones can be put into");
    if (way) {
        *way = retarget_sized(tall);
        reaches(&f->mesh, b, wide);
        if (wide[1] > 1.15f * wide[0]) way->turn = 90.f;
        if (way->turn != 0.f || way->scale != 1.f) { mem_close(m); return true; }         // first that
    }
    // Its middle, between its two hands; the cubes are alike on both sides of that.
    float mid = 0.f, lo = FLT_MAX, hi = -FLT_MAX;
    for (size_t v = 0; v < f->mesh.at.n; v++) if (f->mesh.at.p[v].c[2] > b.lo.c[2] + 0.45f * tall) { lo = leastf(lo, f->mesh.at.p[v].c[0]); hi = mostf(hi, f->mesh.at.p[v].c[0]); }
    mid = (lo + hi) * 0.5f;
    if (fabsf(mid) < 0.02f * tall) mid = 0.f;
    const float side_ = tall / (float)TALL;
    b.lo.c[0] = mid - ceilf((mid - b.lo.c[0]) / side_) * side_;
    if (!retarget_crust(m, &f->mesh, b, tall / (float)TALL, &c)) NO("its faces are too large or too many to be a body's");
    // ---- head, feet, hands
    Ids top = {0}, floor_ = {0}; float high = -FLT_MAX;
    for (size_t i = 0; i < c.at.n; i++) if (fabsf(c.at.p[i].c[0] - mid) < 0.12f * tall) high = mostf(high, c.at.p[i].c[2]);
    for (size_t i = 0; i < c.at.n; i++) {
        if (c.at.p[i].c[2] > high - c.cell && fabsf(c.at.p[i].c[0] - mid) < 0.12f * tall) PUSH(m, top, (uint32_t)i);
        if (c.at.p[i].c[2] < b.lo.c[2] + 0.03f * tall) PUSH(m, floor_, (uint32_t)i);
    }
    const Ids head = retarget_along(m, &c, top), feet = retarget_along(m, &c, floor_); Flags in_arm = {0}; Arm arm[2]; V3 tips[2]; Ids from_tip[2] = {{0}}; const float chest_ = ribs(&c, b.lo.c[2], tall, mid);
    SIZED(m, in_arm, c.at.n); FILL(in_arm, 0);
    for (int s = 0; s < 2; s++) {
        const float side = s ? -1.f : 1.f; uint32_t best = 0, tip = FAR_OFF; float upto;
        for (size_t i = 0; i < c.at.n; i++) {
            const V3 p = c.at.p[i]; const uint32_t d = head.p[i] < feet.p[i] ? head.p[i] : feet.p[i];
            if ((p.c[0] - mid) * side < 0.06f * tall || p.c[2] < b.lo.c[2] + 0.25f * tall || head.p[i] == FAR_OFF || feet.p[i] == FAR_OFF || d <= best) continue;
            best = d; tip = (uint32_t)i;
        }
        if (tip == FAR_OFF) NO("its head, hands and feet do not hang together, so where its arms are cannot be told");
        if (!arm_of(m, &c, tip, tall, mid, chest_, &arm[s], &upto, &from_tip[s])) NO("its %s arm cannot be told from its body: arms have to be held away from the sides, and hands not on it", s ? "right" : "left");
        for (size_t i = 0; i < c.at.n; i++) in_arm.p[i] |= from_tip[s].p[i] != FAR_OFF && (float)from_tip[s].p[i] * 0.1f * c.cell < upto;
        tips[s] = c.at.p[tip];
    }
    // ---- which way it looks: the toes are before the ankles
    const float deep = 0.6f * c.cell, base = b.lo.c[2];
    {
        const Slice sole = slice(&c, &in_arm, base + 0.012f * tall, 0.012f * tall, mid, 0.f), leg = slice(&c, &in_arm, base + 0.09f * tall, 0.01f * tall, mid, 0.f);
        if (way && sole.n && leg.n && sole.mid.c[1] - leg.mid.c[1] > 0.012f * tall) { way->turn = 180.f; mem_close(m); return true; }
    }
    // ---- the neck: the thinnest there is under the head
    float thin = FLT_MAX, neck = 0.845f * tall; const float shoulders = (arm[0].up.c[2] + arm[1].up.c[2]) * 0.5f - base;
    for (float z = shoulders + 0.02f * tall; z < 0.92f * tall; z += c.cell) { const Slice s = slice(&c, &in_arm, base + z, deep, mid, 0.f); if (s.n && s.half[0] * s.half[1] < thin * 0.97f) { thin = s.half[0] * s.half[1]; neck = z; } }
    neck = withinf(neck, shoulders + 0.035f * tall, 0.89f * tall);
    // ---- legs: apart below, one above
    float crotch = 0.48f * tall; size_t closed = 0;
    for (float z = 0.20f; z < 0.26f; z += 0.02f) for (size_t i = 0; i < c.at.n; i++) if (!in_arm.p[i] && fabsf(c.at.p[i].c[2] - base - z * tall) < deep && fabsf(c.at.p[i].c[0] - mid) < 0.8f * c.cell) { closed++; break; }
    // Thighs that touch do so on a narrow strip: where the trunk begins it is as deep in its middle as beside that.
    int deep_for = 0;
    for (float z = 0.34f; z < 0.56f && deep_for < 3; z += 1.f / (float)TALL) {
        float lo_ = FLT_MAX, hi_ = -FLT_MAX; const Slice beside = slice(&c, &in_arm, base + z * tall, deep, mid, 0.f);
        for (size_t i = 0; i < c.at.n; i++) if (!in_arm.p[i] && fabsf(c.at.p[i].c[2] - base - z * tall) < deep && fabsf(c.at.p[i].c[0] - mid) < 0.8f * c.cell) { lo_ = leastf(lo_, c.at.p[i].c[1]); hi_ = mostf(hi_, c.at.p[i].c[1]); }
        deep_for = hi_ - lo_ > 1.5f * beside.half[1] ? deep_for + 1 : 0;
        if (deep_for == 3) crotch = z * tall - 2.f * c.cell;
    }
    // One in a skirt or a long coat is closed all the way down: then as a person's.
    const bool skirt = closed >= 3;
    // How long its legs are goes with how large its head is, in a child and a dwarf too; what is far off that was the seat of its trousers.
    const float legs = (0.45f + 1.2f * (neck / tall + 0.022f - 0.81f)) * tall - 0.045f * tall;
    if (skirt || fabsf(crotch - legs) > 0.07f * tall) crotch = legs;
    const float hip = crotch + 0.045f * tall, ankle = 0.048f * tall, knee = ankle + (hip - ankle) * 0.5f;
    const Slice waist = slice(&c, &in_arm, base + hip + 0.02f * tall, 0.02f * tall, mid, 0.f), chest = slice(&c, &in_arm, base + 0.72f * tall, 0.02f * tall, mid, 0.f);
    const Slice throat = slice(&c, &in_arm, base + neck, 0.01f * tall, mid, 0.f);
    const V3 pelvis = v3(mid, waist.n ? waist.mid.c[1] : 0.f, base + hip + 0.02f * tall), up = v3(mid, throat.n ? throat.mid.c[1] + 0.5f * throat.half[1] : pelvis.c[1], base + neck - 0.022f * tall), nape = v3(mid, up.c[1] - 0.012f * tall, base + neck + 0.022f * tall);
    // A back lies behind the middle of its chest.
    const V3 breast = v3(mid, chest.n ? chest.mid.c[1] + 0.12f * chest.half[1] : (pelvis.c[1] + up.c[1]) * 0.5f, base + 0.72f * tall);
    // Its names and what hangs on what are those of a body made here.
    const bool here = fabsf(mid) < 0.1f * tall && fabsf(pelvis.c[1]) < 0.1f * tall && fabsf(base) < 0.05f * tall;
    hang(m, &bones, "root", NULL, here ? v3(0.f, 0.f, 0.f) : v3(mid, pelvis.c[1], base));
    hang(m, &bones, "pelvis", "root", pelvis);
    static const float BACK[5] = {0.10f, 0.26f, 0.42f, 0.60f, 0.78f}; const char *on = "pelvis";
    for (int i = 0; i < 5; i++) {
        const float s = BACK[i], z = pelvis.c[2] + (up.c[2] - pelvis.c[2]) * s, q = withinf((breast.c[2] - pelvis.c[2]) / mostf(up.c[2] - pelvis.c[2], 1e-6f), 0.3f, 0.9f);
        const float y = s < q ? pelvis.c[1] + (breast.c[1] - pelvis.c[1]) * s / q : breast.c[1] + (up.c[1] - breast.c[1]) * (s - q) / (1.f - q); const char *name = rig_words(to, "spine_%02d", i + 1);
        hang(m, &bones, name, on, v3(mid, y, z));
        on = name;
    }
    hang(m, &bones, "neck_01", "spine_05", up);
    hang(m, &bones, "neck_02", "neck_01", lerp(up, nape, 0.5f));
    hang(m, &bones, "head", "neck_02", nape);
    V3 joint[2][7];                                              // shoulder, elbow, wrist, hip, knee, ankle, ball
    for (int s = 0; s < 2; s++) {
        const float side = s ? -1.f : 1.f; Slice at[3]; const float z[3] = {crotch - 0.03f * tall, knee, 0.085f * tall};
        for (int k = 0; k < 3; k++) at[k] = slice(&c, &in_arm, base + z[k], 0.012f * tall, mid, side);
        const Slice sole = slice(&c, &in_arm, base + 0.02f * tall, 0.02f * tall, mid, side);
        if (!at[2].n || !sole.n) NO("it has no %s foot on the floor", s ? "right" : "left");
        const float in = withinf(fabsf((at[0].n && !skirt ? at[0] : at[2]).mid.c[0] - mid), 0.035f * tall, 0.062f * tall);
        V3 *o = joint[s];
        o[0] = arm[s].up; o[1] = arm[s].bend; o[2] = arm[s].end;
        o[3] = v3(mid + side * in, pelvis.c[1], base + hip); o[5] = v3(at[2].mid.c[0], at[2].mid.c[1], base + ankle);
        o[4] = skirt || !at[1].n ? add(lerp(o[3], o[5], 0.5f), v3(0.f, -0.005f * tall, 0.f)) : v3(at[1].mid.c[0], at[1].mid.c[1], base + knee);
        o[6] = v3(sole.mid.c[0], sole.mid.c[1] - 0.5f * sole.half[1], base + 0.013f * tall);
    }
    for (int k = 0; k < 7; k++) alike(&joint[0][k], &joint[1][k], mid, 0.04f * tall);
    FitFinger fingers[2][5]; bool fingered = true;
    for (int s = 0; s < 2 && fingered; s++) fingered = retarget_fingers(m, &f->mesh, joint[s][2], unit(sub(joint[s][2], joint[s][1])), tall, fingers[s]);
    for (int d = 0; fingered && d < 5; d++) for (int k = 0; k < 3; k++) alike(&fingers[0][d].joint[k], &fingers[1][d].joint[k], mid, 0.02f * tall);
    for (int s = 0; s < 2; s++) {
        static const char *const WORD[7][2] = {{"upperarm", "clavicle"}, {"lowerarm", "upperarm"}, {"hand", "lowerarm"}, {"thigh", "pelvis"}, {"calf", "thigh"}, {"foot", "calf"}, {"ball", "foot"}}; const char side = s ? 'r' : 'l'; const V3 a = joint[s][0];
        hang(m, &bones, rig_words(to, "clavicle_%c", side), "spine_05", v3(mid + (a.c[0] - mid) * 0.12f, a.c[1], a.c[2]));
        for (int k = 0; k < 7; k++) hang(m, &bones, rig_words(to, "%s_%c", WORD[k][0], side), k == 3 ? "pelvis" : rig_words(to, "%s_%c", WORD[k][1], side), joint[s][k]);
        static const char *const DIGIT[5] = {"thumb", "index", "middle", "ring", "pinky"};
        for (int d = 0; fingered && d < 5; d++) for (int k = 0; k < 3; k++) hang(m, &bones, rig_words(to, "%s_%02d_%c", DIGIT[d], k + 1, side), k ? rig_words(to, "%s_%02d_%c", DIGIT[d], k, side) : rig_words(to, "hand_%c", side), fingers[s][d].joint[k]);
    }
    // ---- and its skin on them
    Figure o = *f; const char *bad = NULL;
    o.joints = (Joints){0};
    if (!skel_hang(to, bones, (NearAsk){0}, &o.joints, &bad)) NO("%s", bad);
    const Pose g = rig_stands(m, &o); Ties ties = {0};
    for (size_t j = 1; j < o.joints.n; j++) {
        const char *name = o.joints.p[j].name; const V3 at = g.p[j].t; const size_t n_ = strlen(name); const int side = name[n_ - 2] != '_' ? 0 : name[n_ - 1] == 'l' ? 1 : 2; const bool arm_ = j >= rig_joint(&o, side == 2 ? "clavicle_r" : "clavicle_l") && side && strncmp(name, "thigh", 5) && strncmp(name, "calf", 4) && strncmp(name, "foot", 4) && strncmp(name, "ball", 4);
        const bool hand_ = !strncmp(name, "hand", 4), finger = arm_ && strstr(name, "_0");
        const Tie one = {.bone = (uint16_t)j, .side = side, .hand = hand_, .of = finger || (hand_ && fingered) ? OF_HAND : !side ? !strncmp(name, "pelvis", 6) ? OF_HIPS : OF_TRUNK : arm_ ? OF_ARM : OF_LEG, .first = !strncmp(name, "clavicle", 8) || !strncmp(name, "upperarm", 8) || !strncmp(name, "thigh", 5), .a = at};
        bool any = false;
        for (size_t k = j + 1; k < o.joints.n; k++) if (o.joints.p[k].parent == j && (side || !strncmp(o.joints.p[k].name, "spine", 5) || !strncmp(o.joints.p[k].name, "neck", 4) || !strncmp(o.joints.p[k].name, "head", 4))) { Tie x = one; x.b = g.p[k].t; PUSH(m, ties, x); any = true; }
        if (any) continue;
        Tie x = one;
        x.b = !strcmp(name, "head") ? v3(at.c[0], at.c[1] - 0.01f * tall, b.hi.c[2] - 0.05f * tall) : finger ? fingers[side - 1][!strncmp(name, "thumb", 5) ? 0 : !strncmp(name, "index", 5) ? 1 : !strncmp(name, "middle", 6) ? 2 : !strncmp(name, "ring", 4) ? 3 : 4].tip : arm_ ? tips[side - 1] : add(at, v3(0.f, -0.045f * tall, 0.f));
        PUSH(m, ties, x);
    }
    // Points at one place are one, whatever part or seam they are of: else it comes open there.
    Map3 places = {0}; Mesh whole = {0}; Ids first = {0}; Tris tris = {0};
    for (size_t v = 0; v < f->mesh.at.n; v++) {
        uint32_t i = map_get3(&places, f->mesh.at.p[v]);
        if (i == UINT32_MAX) { i = (uint32_t)whole.at.n; map_set3(m, &places, f->mesh.at.p[v], i); PUSH(m, whole.at, f->mesh.at.p[v]); }
        PUSH(m, first, i);
    }
    const Mesh cut = mesh_triangulate(m, &f->mesh);
    for (size_t i = 0; i + 2 < cut.corners.n; i += 3) { const Tri t = {{AT(first, cut.corners.p[i]), AT(first, cut.corners.p[i + 1]), AT(first, cut.corners.p[i + 2])}}; if (t.v[0] != t.v[1] && t.v[1] != t.v[2] && t.v[2] != t.v[0]) PUSH(m, tris, t); }
    whole = mesh_of_tris(m, whole.at, tris);
    SharesList near_ = {0}; Flags hand = {0};
    SIZED(m, hand, whole.at.n); FILL(hand, false);
    for (size_t v = 0; v < whole.at.n; v++) {
        const V3 p = whole.at.p[v]; const uint32_t at = AT(c.of, retarget_cube(&c, p)); int arm_ = 0;
        for (int s = 0; s < 2 && at != FAR_OFF && in_arm.p[at]; s++) if (from_tip[s].p[at] < from_tip[!s].p[at]) arm_ = s + 1;
        hand.p[v] = arm_ && (float)from_tip[arm_ - 1].p[at] * 0.1f * c.cell < arm[arm_ - 1].wrist;
        if (arm_ || p.c[2] >= base + crotch) { PUSH(m, near_, held_by(m, &ties, p, !arm_ ? OF_TRUNK : fingered && hand.p[v] ? OF_HAND : OF_ARM, arm_)); continue; }
        // Between the legs, where one cloth is on both, it is of both: high up in trousers, all the way in a skirt.
        const float x = p.c[0] - mid, wide_ = (skirt ? 0.05f : 0.035f * (1.f - clamp01f((base + crotch - p.c[2]) / (0.10f * tall)))) * tall, over = wide_ > 1e-6f ? 0.5f * (1.f - soft01f(clamp01f(fabsf(x) / wide_))) : 0.f;
        Shares w = held_by(m, &ties, p, OF_LEG, x > 0.f ? 1 : 2);
        for (size_t k = 0; k < w.n; k++) w.p[k].by *= 1.f - over;
        if (over > 0.f) {
            const Shares q = held_by(m, &ties, p, OF_LEG, x > 0.f ? 2 : 1);
            for (size_t k = 0; k < q.n; k++) { size_t t = 0; while (t < w.n && w.p[t].bone != q.p[k].bone) t++; if (t == w.n) PUSH(m, w, ((Share){q.p[k].bone, 0.f})); w.p[t].by += q.p[k].by * over; }
        }
        PUSH(m, near_, w);
    }
    // Evened out, brought to four, and once more: where five hold alike, the four are chosen in too short a way else.
    SharesList held = grow_soften(m, &whole, near_, 0, rounds_of(m, &whole, &hand, tall, skirt ? 14 : 4), threads); Hangs skin = {0};
    for (size_t v = 0; v < held.n; v++) held.p[v] = but_four(held.p[v]);
    held = grow_soften(m, &whole, held, 0, rounds_of(m, &whole, &hand, tall, 2), threads);
    SIZED(to, skin, f->mesh.at.n);
    const size_t hands[2] = {rig_joint(&o, "hand_l"), rig_joint(&o, "hand_r")}, head_ = rig_joint(&o, "head");
    for (size_t v = 0; v < skin.n; v++) {
        // A finger sees no bone of its hand from within: what is past the wrist is the hand's, what is above the jaw the head's.
        Shares w = {0}; const V3 p = f->mesh.at.p[v]; const uint32_t at = AT(c.of, retarget_cube(&c, p)); size_t all = NO_BONE; float much = 0.f;
        for (int s = 0; s < 2 && at != FAR_OFF && !fingered; s++) if (in_arm.p[at] && from_tip[s].p[at] != FAR_OFF) { const float x = soft01f(clamp01f((arm[s].wrist - (float)from_tip[s].p[at] * 0.1f * c.cell) / (0.022f * tall))); if (x > much) { much = x; all = hands[s]; } }
        if (p.c[2] > nape.c[2] + 0.02f * tall && at != FAR_OFF && !in_arm.p[at]) { const float x = soft01f(clamp01f((p.c[2] - nape.c[2] - 0.02f * tall) / (0.03f * tall))); if (x > much) { much = x; all = head_; } }
        const Shares *had = &AT(held, first.p[v]);
        for (size_t k = 0; k < had->n; k++) PUSH(m, w, ((Share){had->p[k].bone, had->p[k].by * (1.f - much)}));
        if (all != NO_BONE) { size_t k = 0; while (k < w.n && w.p[k].bone != all) k++; if (k == w.n) PUSH(m, w, ((Share){(uint16_t)all, 0.f})); w.p[k].by += much; }
        skin.p[v] = rig_hang_on(but_four(w), 4);
    }
    o.skin = skin; o.clips = (Clips){0}; o.guest = (Guests){0}; o.also = (Aliases){0};
    Words notes = COPY_OF_(to, f->notes);
    PUSH(to, notes, rig_words(to, "it had no bones: %zu are put into it by its shape%s%s", o.joints.n, fingered ? "" : ", none for its fingers, which cannot be told apart", skirt ? ", its hips and knees as a person's since what it wears hides them" : ""));
    o.notes = notes;
    *f = o;
    ok = true;
over:
    mem_close(m);
    return ok;
#undef NO
}
