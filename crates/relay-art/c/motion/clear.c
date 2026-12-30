#include "base/eight.h"
#include "motion/move.h"
#include "dress/swing.h"

/// A point of a face: its corners, and how much of each.
typedef struct { uint32_t v[3]; float by[3]; } Dot;
LIST(Dot, Dots);
/// Shoulder, elbow and hand; points of the hand's skin and of what it holds; the line of that; which side.
typedef struct { size_t line[3]; Dots pts; V3s long_; size_t side; } Armed;

/// How far out an arm goes as it is asked, of its length, and how far it goes at most to be out of the way of something.
#define SOFT_ 0.88f
#define MOST_ 0.965f

static V3 put(V3s at, const Dot *d) { V3 s = v3(0.f, 0.f, 0.f); for (int k = 0; k < 3; k++) s = add(s, mul(AT(at, d->v[k]), d->by[k])); return s; }
static bool any_start(const char *n, const char *const *with, size_t many) { for (size_t i = 0; i < many; i++) if (starts_with(n, with[i])) return true; return false; }
static bool finger(const char *n) { static const char *const ALL[5] = {"thumb", "index", "middle", "ring", "pinky"}; return any_start(n, ALL, 5); }
static size_t in_pieces(size_t n, size_t of) { size_t k = (n + of - 1) / of; return k ? k : 1; }
static bool all_of(const Figure *f, const uint32_t *t, Flags is) {
    for (int k = 0; k < 3; k++) if (t[k] >= f->skin.n || !AT(is, f->skin.p[t[k]].c[0].bone)) return false;
    return true;
}
static const Ids *layer(const Figure *f, const char *name) { const Layer *l = mesh_layer(&f->mesh, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }

/// Points spread over what hangs at a hand and is not of it: a box has corners only, and goes in by its sides too.
static void spread(Mem *m, const Figure *f, Flags mine, Dots *to) {
    const Mesh *g = &f->mesh;
    Ids faces = {0};
    float area = -0.f;
    for (size_t t = 0; t < faces_of(g); t++) {
        const uint32_t *v = SPAN(g->corners, t * 3, 3);
        if (!all_of(f, v, mine)) continue;
        PUSH(m, faces, (uint32_t)t);
        area += len(cross(sub(AT(g->at, v[1]), AT(g->at, v[0])), sub(AT(g->at, v[2]), AT(g->at, v[0])))) / 2.f;
    }
    float step = mostf(sqrtf(area / 90.f), 1e-5f);
    Dots all = {0};
    for (size_t i = 0; i < faces.n; i++) {
        const uint32_t *v = SPAN(g->corners, (size_t)faces.p[i] * 3, 3);
        float far = 0.f;
        for (int k = 0; k < 3; k++) far = mostf(far, len(sub(AT(g->at, v[(k + 1) % 3]), AT(g->at, v[k]))));
        int n = (int)withinf(ceilf(far / step), 1.f, 24.f);
        for (int a = 0; a <= n; a++) for (int b = 0; b <= n - a; b++) {
            float x = (float)a / (float)n, y = (float)b / (float)n;
            PUSH(m, all, (Dot){{v[0], v[1], v[2]}, {x, y, 1.f - x - y}});
        }
    }
    for (size_t i = 0, every = in_pieces(all.n, 160); i < all.n; i += every) PUSH(m, *to, all.p[i]);
}
float clear_around(Tri3s tris, V3 p) {
    float whole_ = -0.f;
    for (size_t i = 0; i < tris.n; i++) {
        V3 a = sub(tris.p[i].p[0], p), b = sub(tris.p[i].p[1], p), c = sub(tris.p[i].p[2], p);
        float x = len(a), y = len(b), z = len(c);
        whole_ += 2.f * atan2f(dot(a, cross(b, c)), x * y * z + dot(a, b) * z + dot(b, c) * x + dot(c, a) * y);
    }
    return whole_ / (4.f * PIf);
}
// The same for eight faces at once, by an arc tangent that is off by less than 1e-6: how much it comes to, and how much all of it is without signs.
#define DOTS(a, b) ((a)[0] * (b)[0] + (a)[1] * (b)[1] + (a)[2] * (b)[2])
HOT void lens8(const F8 *a, F8 *o) { const F8 x = DOTS(a, a); for (int i = 0; i < LANES; i++) (*o)[i] = sqrtf(x[i]); }
HOT void turns8(const F8 *y_, const F8 *x_, F8 *o) {
    const F8 y = *y_, x = *x_, a = ABS8(y), b = ABS8(x);
    const U8 steep = (U8)(a > b);
    F8 t = PICK(steep, b, a) / PICK(steep, a, b);
    // Past 22.5 degrees, by how far it is from 45.
    const U8 far = (U8)(t > 0.41421356f);
    t = PICK(far, (t - 1.f) / (t + 1.f), t);
    const F8 z = t * t;
    F8 r = (((8.05374449538e-2f * z - 1.38776856032e-1f) * z + 1.99777106478e-1f) * z - 3.33329491539e-1f) * z * t + t;
    r = PICK(far, r + 0.785398163397448f, r);
    r = PICK(steep, 1.57079632679489f - r, r);
    r = PICK(x < 0.f, 3.14159265358979f - r, r);
    *o = (F8)((U8)r | ((U8)y & 0x80000000u));
}
HOT void clear_round_body(const Tri3 *t, size_t many, const V3 *p, float *sum, float *all) {
    F8 s = ALL8(0.f), u = ALL8(0.f);
    for (size_t i = 0; i < many; i += LANES) {
        F8 q[3][3];
        for (int k = 0; k < 3; k++) for (int c = 0; c < 3; c++) q[k][c] = (F8){t[i].p[k].c[c], t[i + 1].p[k].c[c], t[i + 2].p[k].c[c], t[i + 3].p[k].c[c], t[i + 4].p[k].c[c], t[i + 5].p[k].c[c], t[i + 6].p[k].c[c], t[i + 7].p[k].c[c]} - p->c[c];
        const F8 *a = q[0], *b = q[1], *c = q[2];
        F8 x, y, z, r;
        lens8(a, &x);
        lens8(b, &y);
        lens8(c, &z);
        const F8 way[3] = {b[1] * c[2] - b[2] * c[1], b[2] * c[0] - b[0] * c[2], b[0] * c[1] - b[1] * c[0]};
        const F8 up = DOTS(a, way), by = x * y * z + DOTS(a, b) * z + DOTS(b, c) * x + DOTS(c, a) * y;
        turns8(&up, &by, &r);
        s += r;
        u += ABS8(r);
    }
    *sum = *all = 0.f;
    for (int i = 0; i < LANES; i++) { *sum += s[i]; *all += u[i]; }
}
TWICE(clear_round, (const Tri3 *t, size_t many, const V3 *p, float *sum, float *all), (t, many, p, sum, all))
/// `clear_around(tris, p) > 0.5f`, as that says it: the quick way where it is surely one or the other, for nearly all points are.
bool clear_inside(Tri3s tris, V3 p) {
    const size_t many = tris.n / LANES * LANES;
    float sum, all;
    clear_round(tris.p, many, &p, &sum, &all);
    const Tri3s rest = {tris.p + many, tris.n - many, tris.n - many};
    const float is = sum / (2.f * PIf) + (rest.n ? clear_around(rest, p) : 0.f), off = 1e-4f + (float)tris.n * (1e-6f + 6e-8f * all);
    // What is no number is neither.
    return is > 0.5f + off ? true : is < 0.5f - off ? false : clear_around(tris, p) > 0.5f;
}
typedef struct { float far; V3 out, at; uint32_t tri; } Deep;
LIST(Deep, Deeps);
static void sink(Mem *m, const Bvh *tree, V3 p, float scale, Deeps *deep) {
    Near q;
    if (!bvh_nearest(tree, p, 0.2f * scale, &q)) return;
    // By its nearest face first: only what may be inside is asked the slow way.
    const V3 *t = AT(tree->tris, q.tri).p;
    if (q.d > 0.006f * scale && dot(sub(q.at, p), cross(sub(t[1], t[0]), sub(t[2], t[0]))) > 0.f) PUSH(m, *deep, (Deep){q.d, q.at, p, q.tri});
}
/// Which of some points is deepest in a skin: how far, the nearest way out, itself, and by which face.
static bool deepest(const Bvh *tree, Deeps deep, Deep *out) {
    for (size_t left = deep.n; left; left--) {
        size_t on = 0;
        for (size_t i = 1; i < left; i++) if (rank(deep.p[i].far) > rank(deep.p[on].far)) on = i;
        *out = deep.p[on];
        if (clear_inside(tree->tris, out->at)) return true;
        // The others stay in the order they were in.
        for (size_t i = on; i + 1 < left; i++) deep.p[i] = deep.p[i + 1];
    }
    return false;
}
static void face_at(Mem *m, const Figure *f, V3s at, Ids faces, Tri3s *to) {
    for (size_t i = 0; i < faces.n; i++) {
        const uint32_t *v = SPAN(f->mesh.corners, (size_t)faces.p[i] * 3, 3);
        PUSH(m, *to, (Tri3){{AT(at, v[0]), AT(at, v[1]), AT(at, v[2])}});
    }
}

// ---- how deep what hangs at a hand goes
/// The bone of a trunk or a leg that a point is nearest to: at a groin or an armpit the skin about it is as much another's.
static size_t nearest_bone(const Figure *f, Words names, Pose g, V3 p) {
    static const char *const KIND[7] = {"pelvis", "spine", "neck", "head", "thigh", "calf", "foot"};
    size_t on = NO_BONE;
    float far = 0.f;
#define KIND_OF(j) ({ const char *n_ = AT(names, j); int k_ = 0; while (k_ < 7 && !starts_with(n_, KIND[k_])) k_++; k_ == 7 || strstr(n_, "twist") ? -1 : k_; })
    for (size_t j = 0; j < g.n; j++) {
        int k = KIND_OF(j);
        if (k < 0) continue;
        // Down to the next of its line: the hips end where a thigh begins.
        V3 end = g.p[j].t, from = end;
        for (size_t c = 0; c < g.n; c++) {
            if (AT(f->joints, c).parent != j) continue;
            int n = KIND_OF(c);
            if (n >= k && !(k == 0 && n == 4)) { end = g.p[c].t; break; }
        }
        V3 line = sub(end, from);
        float d = len(sub(p, add(from, mul(line, clamp01f(dot(sub(p, from), line) / mostf(dot(line, line), 1e-9f))))));
        if (on == NO_BONE || rank(d) < rank(far)) { on = j; far = d; }
    }
#undef KIND_OF
    return on;
}
typedef struct { bool is; float far; size_t when, bone; } Sunk;
typedef struct { const Figure *f; Poses frames; size_t step; Ids faces; Dots pts; Words names; float scale; Sunk *out; } SunkIn;
static void sunk_at(void *of, size_t from, size_t to) {
    const SunkIn *s = of;
    for (size_t k = from; k < to; k++) {
        Mem own;
        mem_open(&own);
        size_t i = k * s->step;
        V3s at = rig_posed(&own, s->f, AT(s->frames, i), (Floats){0}, 1);
        Tri3s tris = {0};
        face_at(&own, s->f, at, s->faces, &tris);
        Bvh tree = bvh_new(&own, tris, 1);
        Deeps deep = {0};
        Deep d;
        for (size_t q = 0; q < s->pts.n; q++) sink(&own, &tree, put(at, &s->pts.p[q]), s->scale, &deep);
        if (deepest(&tree, deep, &d)) {
            size_t bone = nearest_bone(s->f, s->names, rig_where(&own, s->f, s->frames.p[i]), d.at);
            if (bone == NO_BONE) bone = AT(s->f->skin, AT(s->f->mesh.corners, (size_t)AT(s->faces, d.tri) * 3)).c[0].bone;
            s->out[k] = (Sunk){true, d.far, i, bone};
        }
        mem_close(&own);
    }
}
bool clear_sunk(Mem *mem, const Figure *f, Poses frames, size_t hand, bool arm_, unsigned threads, float *far, size_t *when, size_t *bone) {
    size_t arm[3];
    (void)mem;
    if (!member_of(f, hand, arm)) return false;
    Mem own;
    mem_open(&own);
    Words names = moved_plains(&own, f);
    // What swings from it on a chain is kept off the body as it swings.
    Flags swings = rig_added(&own, f), hangs = {0}, body = {0};
    SIZED(&own, hangs, f->joints.n);
    SIZED(&own, body, f->joints.n);
    for (size_t j = 0; j < f->joints.n; j++) {
        bool digit = j == hand || finger(names.p[j]);
        const bool fore = starts_with(names.p[j], "lowerarm");
        hangs.p[j] = arm_ ? fore && rig_under(f, j, arm[1]) : rig_under(f, j, hand) && !digit && !AT(swings, j);
        // Of two hands at one thing the arms lie by each other.
        body.p[j] = !rig_under(f, j, arm[0]) && !digit && !starts_with(names.p[j], "hand") && !(arm_ && (fore || starts_with(names.p[j], "upperarm")));
    }
    SunkIn s = {.f = f, .frames = frames, .step = in_pieces(frames.n, 16), .names = names, .scale = motion_scale(f, rig_stands(&own, f))};
    for (size_t t = 0; t < faces_of(&f->mesh); t++) if (all_of(f, SPAN(f->mesh.corners, t * 3, 3), body)) PUSH(&own, s.faces, (uint32_t)t);
    spread(&own, f, hangs, &s.pts);
    Sunk best = {0};
    if (s.faces.n >= 50 && s.pts.n && frames.n) {
        size_t n = (frames.n - 1) / s.step + 1, cap = 0;
        s.out = mem_grow(&own, NULL, &cap, n, sizeof *s.out);
        share(n, 1, threads, sunk_at, &s);
        for (size_t i = 0; i < n; i++) if (s.out[i].is && (!best.is || rank(s.out[i].far) >= rank(best.far))) best = s.out[i];
        best.is = best.is && best.far > 0.01f * s.scale;
    }
    mem_close(&own);
    *far = best.far;
    *when = best.when;
    *bone = best.bone;
    return best.is;
}

// ---- hands kept out of it
typedef struct {
    const Figure *f; Poses frames; bool swings; MuchAsk much; float scale;
    Ids faces, skirt, hung;
    size_t legs[2][2], many_legs, shoulders[2];
    bool has_shoulders;
    const Armed *arms; size_t many; bool need_g;
    Flags look; V3s need;
} Off_;
static bool stands_up(const Off_ *s, Pose p) {
    for (size_t k = 0; k < s->many_legs; k++) if (!(unit(sub(member_at(s->f, p, s->legs[k][1]).t, member_at(s->f, p, s->legs[k][0]).t)).c[2] < -0.8f)) return false;
    return true;
}
static float much_of(const Off_ *s, size_t side, size_t frame) { return s->much.much ? s->much.much(s->much.of, side, frame) : 1.f; }
/// How far each is in, and the nearest way out.
static void needs(void *of, size_t from, size_t to) {
    const Off_ *s = of;
    const Figure *f = s->f;
    for (size_t i = from; i < to; i++) {
        if (!s->look.p[i]) continue;
        Mem own;
        mem_open(&own);
        Pose p = AT(s->frames, i), g = rig_where(&own, f, p);
        V3s at = rig_posed(&own, f, p, (Floats){0}, 1);
        bool stands = s->skirt.n && stands_up(s, p);
        Tri3s tris = {0};
        face_at(&own, f, at, s->faces, &tris);
        face_at(&own, f, at, stands ? s->skirt : s->hung, &tris);
        Bvh tree = bvh_new(&own, tris, 1);
        for (size_t a = 0; a < s->many; a++) {
            const Armed *arm = &s->arms[a];
            Deeps deep = {0};
            Deep d;
            if (much_of(s, arm->side, i) <= 0.f) continue;
            for (size_t k = 0; k < arm->pts.n; k++) sink(&own, &tree, put(at, &arm->pts.p[k]), s->scale, &deep);
            for (size_t k = 0; k < arm->long_.n; k++) sink(&own, &tree, trs_point(&AT(g, arm->line[2]), arm->long_.p[k]), s->scale, &deep);
            if (!deepest(&tree, deep, &d)) continue;
            V3 out = unit(sub(d.out, d.at)), *need = &AT(s->need, i * s->many + a);
            if (!s->has_shoulders || !s->swings) { *need = mul(out, d.far); continue; }
            V3 side = mul(unit(sub(AT(g, s->shoulders[0]).t, AT(g, s->shoulders[1]).t)), SIDE_OF(arm->side));
            float more = clamp01f((dot(out, side) + 0.2f) / 0.5f);
            V3 way = unit(add(out, mul(side, 1.5f * more * more * (3.f - 2.f * more))));
            *need = mul(way, d.far / mostf(dot(out, way), 0.35f));
        }
        mem_close(&own);
    }
}
static int64_t away(int64_t j) { return j < 0 ? -j : j; }
static size_t beside(int64_t i, size_t n, bool looped) { return (size_t)(looped ? remi(i, (int64_t)n - 1) : i < 0 ? 0 : i > (int64_t)n - 1 ? (int64_t)n - 1 : i); }
static float near_most(Floats v, int64_t i, int64_t k, bool looped) { float o = 0.f; for (int64_t j = -k; j <= k; j++) o = mostf(o, AT(v, beside(i + j, v.n, looped))); return o; }

/// One arm led out by what it needs, eased; what it was led at is told in `next`.
static void lead(Mem *m, const Off_ *s, size_t a, int64_t r, float fps, bool looped, Flags next) {
    const Figure *f = s->f;
    const Armed *arm = &s->arms[a];
    const size_t *line = arm->line;
    size_t n = s->frames.n, hand = line[2];
    int64_t many = (int64_t)n;
    V3s own = {0}, ways = {0}, by = {0}, at = {0}, led = {0};
    Floats far = {0}, most_ = {0}, more = {0}, wider = {0}, fast = {0};
    Flags up = {0};
    SIZED(m, own, n); SIZED(m, ways, n); SIZED(m, by, n); SIZED(m, at, n); SIZED(m, led, n);
    SIZED(m, far, n); SIZED(m, most_, n); SIZED(m, more, n); SIZED(m, wider, n); SIZED(m, fast, n); SIZED(m, up, n);
#define NEAR_BY(i, j) beside((i) + (j), n, looped)
    for (size_t i = 0; i < n; i++) { own.p[i] = AT(s->need, i * s->many + a); far.p[i] = len(own.p[i]); }
    // As much as it needs at the most near a time, eased, along the ways out about it.
    for (int64_t i = 0; i < many; i++) {
        most_.p[i] = near_most(far, i, r, looped);
        V3 way = v3(0.f, 0.f, 0.f);
        for (int64_t j = -2 * r; j <= 2 * r; j++) way = add(way, mul(own.p[NEAR_BY(i, j)], (float)(2 * r + 1 - away(j))));
        ways.p[i] = len(way) < 1e-7f ? v3(0.f, 0.f, 0.f) : unit(way);
    }
    // Where its own way out is another, a little more of it, and of what is beside it: every other frame is looked at.
    for (size_t i = 0; i < n; i++) more.p[i] = far.p[i] > 0.f && len(ways.p[i]) > 0.f ? 1.f / withinf(dot(ways.p[i], unit(own.p[i])), 0.6f, 1.f) : 1.f;
    for (int64_t i = 0; i < many; i++) wider.p[i] = near_most(more, i, 2, looped);
    for (int64_t i = 0; i < many; i++) {
        float sum = 0.f, all = 0.f;
        for (int64_t j = -r; j <= r; j++) { float w = (float)(r + 1 - away(j)); size_t k = NEAR_BY(i, j); sum += most_.p[k] * wider.p[k] * w; all += w; }
        by.p[i] = mul(ways.p[i], sum / all);
    }
    // Where the way out goes over from one side of a hand to the other, by a hip now and in the skirt behind it then, it is as far off on both:
    // the hand goes across from the one to the other, and is not there in a frame. Only for one who stands and hardly moves it: in a blow it is
    // elsewhere by then, and what lies on a lap or a floor is held there by more than the way out.
    for (size_t i = 0; i < n; i++) { at.p[i] = member_at(f, s->frames.p[i], hand).t; up.p[i] = stands_up(s, s->frames.p[i]); }
    for (int64_t i = 0; i < many; i++) { size_t p = NEAR_BY(i, 0), q = NEAR_BY(i, 1); fast.p[i] = q == p || (looped && q < p) ? 0.f : len(sub(at.p[q], at.p[p])) * fps / s->scale; }
    for (int64_t i = 0; i < many; i++) {
        V3 to = v3(0.f, 0.f, 0.f);
        float all = 0.f, turns = 1.f, still = 0.f;
        for (int64_t j = -r; j <= r; j++) { float w = (float)(r + 1 - away(j)); to = add(to, mul(by.p[NEAR_BY(i, j)], w)); all += w; }
        for (int64_t j = -r; j < r; j++) { V3 p = ways.p[NEAR_BY(i, j)], q = ways.p[NEAR_BY(i, j + 1)]; if (len(p) > 0.f && len(q) > 0.f) turns = leastf(turns, dot(p, q)); }
        if (up.p[i]) still = (1.f - clamp01f(near_most(fast, i, r, looped) - 1.f)) * clamp01f((0.95f - turns) / 0.25f);
        led.p[i] = mul(add(mul(to, still / all), mul(by.p[i], 1.f - still)), much_of(s, arm->side, (size_t)i));
    }
#undef NEAR_BY
    for (size_t i = 0; i < n; i++) {
        if (!(len(led.p[i]) > 2e-4f)) continue;
        Pose p = s->frames.p[i];
        Trs top = member_at(f, p, line[0]), mid = member_at(f, p, line[1]), end = member_at(f, p, hand);
        if (s->swings) {
            member_turned(f, p, line[0], quat_norm(quat_mul(quat_between(sub(end.t, top.t), sub(add(end.t, led.p[i]), top.t)), top.r)), 1.f);
            // A blade hangs on as it hung; a bare hand goes with its arm.
            if (arm->long_.n) member_turned(f, p, hand, end.r, 1.f);
        } else {
            // No further than an arm goes that is still bent: one sent out past its length is pulled straight, and its elbow snaps as it is let
            // go of again.
            V3 to = sub(add(end.t, led.p[i]), top.t);
            float long_ = len(sub(mid.t, top.t)) + len(sub(end.t, mid.t)), d = len(to);
            float out = mostf(d > SOFT_ * long_ ? long_ * (SOFT_ + (MOST_ - SOFT_) * (1.f - expf(-(d / long_ - SOFT_) / (MOST_ - SOFT_)))) : d, leastf(d, len(sub(end.t, top.t))));
            member_bend(f, p, line, add(top.t, mul(to, out / mostf(d, 1e-6f))), NULL, 1.f, 0.f);
            member_turned(f, p, hand, end.r, 1.f);
        }
        AT(next, i) = 1;
    }
}
static bool trunk_of(const char *n) { static const char *const ALL[6] = {"pelvis", "spine", "neck", "head", "thigh", "calf"}; return any_start(n, ALL, 6); }

void clear_hands(Mem *mem, const Figure *f, Poses frames, float fps, bool looped, const bool busy[2], bool swings, MuchAsk much, unsigned threads) {
    (void)mem;
    if (frames.n < 2) return;
    Mem own, *m = &own;
    mem_open(m);
    Words names = moved_plains(m, f);
    const Mesh *g = &f->mesh;
    size_t joints = f->joints.n, n = frames.n;
    Pose rest = rig_stands(m, f);
    Off_ s = {.f = f, .frames = frames, .swings = swings, .much = much, .scale = motion_scale(f, rest)};
    // Of what is worn its outer side: what is between that and its lining would be out of both.
    const Ids *worn = layer(f, "worn"), *swing = layer(f, "swing");
    Flags mine = rig_added(m, f), on = {0}, own_skin = {0}, held = {0};
    SIZED(m, on, joints);
    SIZED(m, own_skin, joints);
    SIZED(m, held, joints);
    for (size_t j = 0; j < joints; j++) on.p[j] = trunk_of(names.p[j]) || AT(mine, j);
    size_t hips = moved_find(names, "pelvis");
    Ids none = {0};
    for (size_t t = 0; t < faces_of(g); t++) {
        const uint32_t *v = SPAN(g->corners, t * 3, 3);
        if (!all_of(f, v, on)) continue;
        // What hangs free is by itself, whether it has bones to swing by yet or not.
        uint32_t side = worn ? AT(*worn, t) : 0;
        bool loose = swing && AT(*swing, t) > 0;
        for (int k = 0; k < 3; k++) loose |= AT(mine, f->skin.p[v[k]].c[0].bone) != 0;
        if (!loose) { if (side % 2 == 0) PUSH(m, s.faces, (uint32_t)t); continue; }
        // A cloak goes aside for a hand as it swings (dress/swing.c): where it lay before that says nothing of where it will be.
        const uint32_t sways = swing ? AT(*swing, t) : 0;
        if (sways && sways <= f->sways.n && f->sways.p[sways - 1].gives) continue;
        // A skirt hangs about the legs while those hang down: its outer side, and all of it when one sits. What is no garment does not say which
        // side of it is out: the one that looks away from the middle.
        PUSH(m, s.hung, (uint32_t)t);
        if (hips == NO_BONE || side % 2) continue;
        V3 p = AT(g->at, v[0]), w = cross(sub(AT(g->at, v[1]), p), sub(AT(g->at, v[2]), p)), h = rest.p[hips].t;
        if (side || w.c[0] * (p.c[0] - h.c[0]) + w.c[1] * (p.c[1] - h.c[1]) > 0.f) PUSH(m, s.skirt, (uint32_t)t);
    }
    if (s.faces.n + s.hung.n < 50) { mem_close(m); return; }
    if (!s.skirt.n) s.skirt = none;
    Armed arms[2];
    for (int k = 0; k < 2; k++) {
        size_t a = moved_find(names, k ? "thigh_r" : "thigh_l"), b = moved_find(names, k ? "calf_r" : "calf_l");
        if (a != NO_BONE && b != NO_BONE) { s.legs[s.many_legs][0] = a; s.legs[s.many_legs++][1] = b; }
        s.shoulders[k] = moved_find(names, k ? "upperarm_r" : "upperarm_l");
        size_t j = moved_find(names, k ? "hand_r" : "hand_l");
        Armed arm = {.side = (size_t)k};
        if (busy[k] || j == NO_BONE || !member_of(f, j, arm.line)) continue;
        for (size_t i = 0; i < f->holds.n; i++) {
            const Hold *h = f->holds.p[i];
            if (h->hand->joint != j) continue;
            // All down its middle, from past the hand.
            for (int q = 1; h->has_on && q <= 28; q++) for (int e = 0; e < 2; e++) {
                const GripShape *is = &h->grip.shape;
                float x = (float)q / 28.f;
                x = e ? -is->ends[1] * x : is->ends[0] * x;
                if (!(fabsf(x) > 0.05f * s.scale)) continue;
                Trs here = TRS_HERE, in = trs_from(&here, &rest.p[j]);
                PUSH(m, arm.long_, trs_point(&in, add(is->at, mul(is->ways[0], x))));
            }
            break;
        }
        // Its own skin, and what it holds.
        Ids skin = {0};
        for (size_t o = 0; o < joints; o++) {
            bool under = rig_under(f, o, j), digit = o == j || finger(names.p[o]);
            own_skin.p[o] = under && digit;
            held.p[o] = under && !digit;
        }
        for (size_t v = 0; v < f->skin.n; v++) if (AT(own_skin, f->skin.p[v].c[0].bone)) PUSH(m, skin, (uint32_t)v);
        for (size_t i = 0, step = in_pieces(skin.n, 160); i < skin.n; i += step) PUSH(m, arm.pts, (Dot){{skin.p[i], skin.p[i], skin.p[i]}, {1.f, 0.f, 0.f}});
        spread(m, f, held, &arm.pts);
        arms[s.many++] = arm;
    }
    s.arms = arms;
    s.has_shoulders = s.shoulders[0] != NO_BONE && s.shoulders[1] != NO_BONE;
    int64_t r = whole((double)roundf(0.16f * sqrtf(s.scale) * fps));
    if (r < 1) r = 1;
    SIZED(m, s.look, n);
    SIZED(m, s.need, n * s.many);
    for (size_t i = 0; i < n; i++) s.look.p[i] = i % 2 == 0 || i + 1 == n;
    for (int pass = 0; pass < 12 && s.many; pass++) {
        Mem now;
        mem_open(&now);
        FILL(s.need, v3(0.f, 0.f, 0.f));
        share(n, 1, threads, needs, &s);
        bool any = false;
        for (size_t i = 0; i < s.need.n; i++) any |= !(len(s.need.p[i]) == 0.f);
        Flags next = {0};
        SIZED(&now, next, n);
        for (size_t a = 0; any && a < s.many; a++) lead(&now, &s, a, r, fps, looped, next);
        for (size_t i = 0; i < n; i++) s.look.p[i] = s.look.p[i] && next.p[i];
        mem_close(&now);
        if (!any) break;
    }
    mem_close(m);
}

// ---- over what a thing stands on
static float on_of(OnAsk on, size_t i) { return on.on ? on.on(on.of, i) : 1.f; }
void clear_over(const Figure *f, Clip *c, const size_t line[3], size_t but, OnAsk on) {
    Mem own, *m = &own;
    mem_open(m);
    size_t n = c->frames.n;
    float size = motion_scale(f, rig_stands(m, f)), round = 0.011f * size;
    Ats bones = {0};
    Flags last = {0};
    const Stage *stage = stage_of(c);
    for (size_t j = 0; j < f->joints.n; j++) if (rig_under(f, j, line[2])) PUSH(m, bones, j);
    SIZED(m, last, f->joints.n);
    FILL(last, 1);
    for (size_t i = 0; i < bones.n; i++) if (f->joints.p[bones.p[i]].parent != NO_BONE) last.p[f->joints.p[bones.p[i]].parent] = 0;
    V3s up = {0};
    SIZED(m, up, n);
    bool any = false;
    for (size_t i = 0; i < n; i++) {
        if (on_of(on, i) <= 0.f) continue;
        Pose g = {0};
        rig_globals(m, &f->joints, c->frames.p[i], &g);
        V3 most_ = v3(0.f, 0.f, 0.f);
        for (size_t b = 0; b < bones.n; b++) {
            // The bone and the tip past it.
            size_t j = bones.p[b], parent = f->joints.p[j].parent;
            V3 at = AT(g, j).t, q = parent == NO_BONE ? at : g.p[parent].t, both[2] = {at, add(at, mul(sub(at, q), last.p[j] ? 0.7f : 0.f))};
            for (int e = 0; e < 2; e++) for (size_t of = 0; of <= stage->things.n; of++) {
                V3 p = both[e];
                Off o;
                float z;
                if ((but != NO_BONE && but + 1 == of) || !stage_from(stage, of, p, round, &o)) continue;
                // Out of a table by its top, however thin that is.
                if (stage_under(stage, of, add(p, v3(0.f, 0.f, 0.12f * size)), &z) && z + round > p.c[2]) {
                    if (z + round - p.c[2] > len(most_)) most_ = v3(0.f, 0.f, z + round - p.c[2]);
                    continue;
                }
                float d = round - o.far;
                if (d > len(most_)) most_ = mul(o.out, leastf(d, 0.12f * size));
            }
        }
        up.p[i] = most_;
        any |= !(len(most_) == 0.f);
    }
    int64_t r = whole((double)roundf(0.1f * sqrtf(size) * c->fps));
    if (r < 1) r = 1;
    Floats far = {0}, high = {0};
    SIZED(m, far, n);
    SIZED(m, high, n);
    for (size_t i = 0; i < n; i++) far.p[i] = len(up.p[i]);
    for (size_t i = 0; any && i < n; i++) high.p[i] = near_most(far, (int64_t)i, r, false);
    for (size_t i = 0; any && i < n; i++) {
        V3 way = v3(0.f, 0.f, 0.f);
        float sum = 0.f, all = 0.f, much = on_of(on, i);
        for (int64_t j = -r; j <= r; j++) { float w = (float)(r + 1 - away(j)); size_t k = beside((int64_t)i + j, n, false); way = add(way, mul(up.p[k], w)); sum += high.p[k] * w; all += w; }
        if (len(way) < 1e-7f || much <= 0.f) continue;
        Trs g = member_at(f, c->frames.p[i], line[2]);
        member_bend(f, c->frames.p[i], line, add(g.t, mul(unit(way), sum / all * much)), NULL, 1.f, 0.f);
        member_turned(f, c->frames.p[i], line[2], g.r, 1.f);
    }
    mem_close(m);
}
