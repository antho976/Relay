#include "groom/sway.h"
#include "dress/swung.h"
#include "groom/abc.h"
#include "groom/cards.h"
#include "groom/in.h"

enum { LINES = 8, PLACES = 7 };                                  // most lines of bones one groom is given, and points a guide is compared by
#define HIGH_ 0.03f
#define FAR_ 0.09f
#define DEEP_ 0.20f
typedef struct { V3 at[PLACES]; } Lead;
LIST(Lead, Leads);

// ---- lines of bones
static float free_long(const Groom *g, size_t i) { return AT(g->tie, i).c[2] * (1.f - AT(g->free, i)); }
static float far_of(const Lead *a, const Lead *b) { float s = -0.f; for (int k = 0; k < PLACES; k++) s += len(sub(a->at[k], b->at[k])); return s / (float)PLACES; }
/// The middle of those of one line, or of all where `of` is NULL. false: there are none.
static bool middle(Leads way, const Ids *of, uint32_t line, Lead *out) {
    Lead s = {0};
    float n = 0.f;
    for (size_t i = 0; i < way.n; i++) {
        if (of && AT(*of, i) != line) continue;
        for (int k = 0; k < PLACES; k++) s.at[k] = add(s.at[k], AT(way, i).at[k]);
        n += 1.f;
    }
    if (n <= 0.f) return false;
    for (int k = 0; k < PLACES; k++) out->at[k] = mul(s.at[k], 1.f / n);
    return true;
}
static int by_rank(const void *a, const void *b) { int32_t x = rank(*(const float *)a), y = rank(*(const float *)b); return x < y ? -1 : x > y; }
GroomRows groom_rows(Mem *m, const Groom *g, GroomBys *by) {
    GroomRows rows = {0};
    Mem own;
    mem_open(&own);
    Ids who = {0};
    Leads way = {0}, mid = {0};
    *by = (GroomBys){0};
    SIZED(m, *by, g->free.n);
    for (uint32_t i = 0; i < g->free.n; i++) if (free_long(g, i) > 7.f * g->cm) PUSH(&own, who, i);
    for (size_t i = 0; i < who.n; i++) {
        const float f = AT(g->free, AT(who, i));
        Lead w;
        for (int k = 0; k < PLACES; k++) {
            const Along x = along_of(withinf(f + (1.f - f) * (float)k / (float)(PLACES - 1), 0.f, 1.f), g->n);
            const V3 *line = SPAN(g->guides, AT(who, i) * g->n + x.k, 2);
            w.at[k] = lerp(line[0], line[1], x.t);
        }
        PUSH(&own, way, w);
    }
    if (!who.n) { mem_close(&own); return rows; }
    // The furthest from those there are, until all are near one; then each to the middle of its own.
    Lead first;
    Floats d = {0}, sorted = {0};
    Ids of = {0};
    middle(way, NULL, 0, &first);
    PUSH(&own, mid, first);
    SIZED(&own, d, way.n);
    SIZED(&own, sorted, way.n);
    SIZED(&own, of, way.n);
    bool whole_ = true;
    while (mid.n < LINES) {
        size_t k = 0;
        for (size_t i = 0; i < way.n; i++) {
            float near = FLT_MAX;
            for (size_t j = 0; j < mid.n; j++) near = leastf(near, far_of(&AT(way, i), &AT(mid, j)));
            AT(d, i) = near;
            if (rank(near) > rank(AT(d, k))) k = i;
        }
        copy(sorted.p, d.p, d.n * sizeof(float));
        qsort(sorted.p, sorted.n, sizeof(float), by_rank);
        if (AT(sorted, sorted.n * 9 / 10) < 4.5f * g->cm) break;
        // The middle of them all is no one's place, once there is more than one.
        if (whole_) { whole_ = false; AT(mid, 0) = AT(way, k); continue; }
        PUSH(&own, mid, AT(way, k));
        for (int t = 0; t < 4; t++) {
            for (size_t i = 0; i < way.n; i++) {
                uint32_t best = 0;
                float far = far_of(&AT(way, i), &AT(mid, 0));
                for (uint32_t j = 1; j < mid.n; j++) { const float x = far_of(&AT(way, i), &AT(mid, j)); if (rank(x) < rank(far)) { far = x; best = j; } }
                AT(of, i) = best;
            }
            for (uint32_t j = 0; j < mid.n; j++) middle(way, &of, j, &AT(mid, j));
        }
    }
    for (size_t i = 0; i < who.n; i++) {
        float two[2] = {0.f, 0.f};
        uint16_t at[2] = {0, 0};
        size_t n = 0;
        for (uint16_t k = 0; k < mid.n; k++) {
            const float x = far_of(&AT(way, i), &AT(mid, k));
            if (!n || rank(x) < rank(two[0])) { two[1] = two[0]; at[1] = at[0]; two[0] = x; at[0] = k; } else if (n < 2 || rank(x) < rank(two[1])) { two[1] = x; at[1] = k; }
            n++;
        }
        // Half by each where it is as near to both.
        const float second = n > 1 ? 0.5f * mostf(1.f - 2.2f * (two[1] - two[0]) / mostf(two[1] + two[0], 1e-6f), 0.f) : 0.f;
        AT(*by, AT(who, i)) = (GroomBy){true, {at[0], n > 1 ? at[1] : 0}, {1.f - second, second}};
    }
    Floats room = {0};
    for (uint32_t j = 0; j < mid.n; j++) {
        const V3 *at = AT(mid, j).at;
        const size_t n = g->swings && g->swing.bones ? most_of(g->swing.bones / mid.n, 1) : between(place((double)roundf(groom_long(at, PLACES) / (8.5f * g->cm))), 2, 5);
        GroomRow r = {.kind = g->kind, .swing = g->swings ? g->swing : (RSwing){.amount = 1., .bones = 0}};
        SIZED(m, r.nodes, n + 1);
        groom_even(&own, &room, at, PLACES, r.nodes.p, n + 1);
        for (size_t k = 0; k <= n; k++) {
            const size_t q = k * (PLACES - 1) / n;
            sorted.n = 0;
            for (size_t i = 0; i < who.n; i++) if (AT(*by, AT(who, i)).line[0] == j) PUSH(&own, sorted, len(sub(AT(way, i).at[q], at[q])));
            if (sorted.n) qsort(sorted.p, sorted.n, sizeof(float), by_rank);
            PUSH(m, r.thick, withinf(sorted.n ? AT(sorted, sorted.n / 2) : 0.01f, 0.6f * g->cm, 2.4f * g->cm));
        }
        // Held by what its guides hang on most where they come free.
        size_t near = 0;
        float far = len(sub(AT(g->guides, 0), AT(r.nodes, 0)));
        for (size_t i = 1; i < g->guides.n; i++) { const float x = len(sub(AT(g->guides, i), AT(r.nodes, 0))); if (rank(x) < rank(far)) { far = x; near = i; } }
        const Hang *h = &AT(g->hang, near);
        size_t most_ = 0;
        for (size_t k = 1; k < HANGS; k++) if (rank(h->c[k].by) >= rank(h->c[most_].by)) most_ = k;
        r.holder = h->c[most_].bone;
        PUSH(m, rows, r);
    }
    mem_close(&own);
    return rows;
}

// ---- what it can lie on
static uint32_t bits_of(float x) { uint32_t b; memcpy(&b, &x, 4); return b; }
static Figure under_of(Mem *m, const Figure *f, GroomFrees all, Figure *close) {
    Figure under = {.mesh = f->mesh, .skin = f->skin, .joints = f->joints};
    Mem own;
    mem_open(&own);
    size_t head = NO_BONE;
    for (size_t j = 0; j < f->joints.n && head == NO_BONE; j++) if (!strcmp(moved_plain(&own, AT(f->joints, j).name), "head")) head = j;
    Flags keep = {0}, points = {0};
    // A hat goes with the head and the hair under it: beside its brim a lock would be thrown out from under it.
    if (f->bare && head != NO_BONE) {
        Map3 skin = {0};
        for (size_t i = 0; i < f->bare->mesh.at.n; i++) { const V3 p = AT(f->bare->mesh.at, i); map_set(&own, &skin, bits_of(p.c[0]), bits_of(p.c[1]), bits_of(p.c[2]), 1); }
        SIZED(&own, points, f->mesh.at.n);
        for (size_t v = 0; v < points.n; v++) {
            const V3 p = AT(f->mesh.at, v);
            if (map_get(&skin, bits_of(p.c[0]), bits_of(p.c[1]), bits_of(p.c[2])) != UINT32_MAX) continue;
            float much = -0.f;
            for (int k = 0; k < HANGS; k++) if (AT(f->skin, v).c[k].bone == head) much += AT(f->skin, v).c[k].by;
            AT(points, v) = much > 0.99f;
        }
        bool any = false;
        SIZED(&own, keep, faces_of(&f->mesh));
        for (size_t t = 0; t < keep.n; t++) { const uint32_t *v = SPAN(f->mesh.corners, t * 3, 3); AT(keep, t) = !(AT(points, v[0]) && AT(points, v[1]) && AT(points, v[2])); any |= !AT(keep, t); }
        if (any) under = groom_faces(m, &under, keep);
    }
    // It is made of so many triangles and no more: spent on what hair can come to, they follow a shirt's folds, where those of a whole figure lie
    // below them and hair sinks in. Plates are left whole: one skin is laid round all of them.
    *close = under;
    const Layer *plate = mesh_layer(&under.mesh, "plate");
    bool whole_ = false;
    if (plate && plate->data.kind == OF_U32) for (size_t i = 0; i < plate->data.u32.n; i++) whole_ |= AT(plate->data.u32, i) > 0;
    if (!whole_) {
        points = keep = (Flags){0};
        SIZED(&own, points, under.mesh.at.n);
        for (size_t v = 0; v < points.n; v++) for (size_t i = 0; i < all.n && !AT(points, v); i++) AT(points, v) = len(sub(AT(under.mesh.at, v), AT(all, i).at)) < AT(all, i).free_ * 0.5f + 0.12f;
        bool any = false;
        SIZED(&own, keep, faces_of(&under.mesh));
        for (size_t t = 0; t < keep.n; t++) { const uint32_t *v = SPAN(under.mesh.corners, t * 3, 3); AT(keep, t) = AT(points, v[0]) || AT(points, v[1]) || AT(points, v[2]); any |= AT(keep, t); }
        if (any) *close = groom_faces(m, &under, keep);
    }
    mem_close(&own);
    return under;
}

// ---- after they fell
/// A line of bones: its first among the new ones, how many, what holds it, how each stands in its holder's space at rest, and its end in its last bone's.
typedef struct { size_t o, n, holder; const Trs *at; V3 end; } Line;
LIST(Line, Lines);
LIST(Lines, LinesList);
LIST(GroomBys, BysList);
/// The lines of one groom.
typedef struct { size_t first, n; } Own;
LIST(Own, Owns);
static Lines lines_of(Mem *m, const Joints *joints, GroomRows rows, Own own, size_t first_bone) {
    Lines out = {0};
    size_t o = first_bone;
    for (size_t i = 0; i < own.first; i++) o += AT(rows, i).nodes.n - 1;
    for (size_t i = own.first; i < own.first + own.n; i++) {
        Line l = {.o = o, .n = AT(rows, i).nodes.n - 1};
        Pose at = {0};
        l.holder = AT(*joints, l.o).parent;
        for (size_t k = 0; k < l.n; k++) { const Trs *rest = &AT(*joints, l.o + k).rest, now = k ? trs_then(&AT(at, k - 1), rest) : *rest; PUSH(m, at, now); }
        l.at = at.p;
        PUSH(m, out, l);
        o += l.n;
    }
    return out;
}
static Quat added(Quat sum, Quat o, float w) { for (int c = 0; c < 4; c++) sum.c[c] += o.c[c] * w; return sum; }
typedef struct { size_t j; float w; } Beside;
LIST(Beside, Besides);
LIST(Besides, BesidesList);
typedef struct { Lines lines; BesidesList near; Poses frames; } Together;
static void together_some(void *of, size_t from, size_t to) {
    const Together *a = of;
    size_t most_ = 0;
    for (size_t i = 0; i < a->lines.n; i++) most_ = most_of(most_, AT(a->lines, i).n);
    Mem own;
    mem_open(&own);
    Quats gone = {0}, was = {0};
    SIZED(&own, gone, a->lines.n * most_);
    SIZED(&own, was, gone.n);
    for (size_t f = from; f < to; f++) {
        Pose *pose = &AT(a->frames, f);
        // How each has turned from there.
        for (size_t i = 0; i < a->lines.n; i++) {
            const Line *l = &AT(a->lines, i);
            Quat r = STILL;
            for (size_t k = 0; k < l->n; k++) { r = quat_mul(r, AT(*pose, l->o + k).r); AT(gone, i * most_ + k) = quat_norm(quat_mul(r, quat_inv(l->at[k].r))); }
        }
        for (int t = 0; t < 2; t++) {
            copy(was.p, gone.p, gone.n * sizeof(Quat));
            for (size_t i = 0; i < a->lines.n; i++) for (size_t k = 0; k < AT(a->lines, i).n; k++) {
                const Quat mine = AT(was, i * most_ + k);
                Quat sum = mine;
#define TAKE(q, much) do { const Quat q_ = (q); const float w_ = (much); sum = added(sum, q_, quat_dot(q_, mine) < 0.f ? -w_ : w_); } while (0)
                TAKE(k ? AT(was, i * most_ + k - 1) : STILL, 0.35f);
                if (k + 1 < AT(a->lines, i).n) TAKE(AT(was, i * most_ + k + 1), 0.35f);
                for (size_t b = 0; b < AT(a->near, i).n; b++) { const Beside *n = &AT(AT(a->near, i), b); if (k < AT(a->lines, n->j).n) TAKE(AT(was, n->j * most_ + k), n->w); }
                AT(gone, i * most_ + k) = quat_norm(sum);
            }
        }
        for (size_t i = 0; i < a->lines.n; i++) {
            const Line *l = &AT(a->lines, i);
            Quat up = STILL;
            for (size_t k = 0; k < l->n; k++) {
                const Quat r = quat_norm(quat_mul(AT(gone, i * most_ + k), l->at[k].r));
                AT(*pose, l->o + k).r = quat_norm(quat_mul(quat_inv(up), r));
                up = r;
            }
        }
    }
    mem_close(&own);
}
/// Lines of one head of hair move as one: each was let fall by itself, so one folds on a shoulder where its neighbour slides off, and what hangs
/// between two that turn apart is drawn into a rope, for a mean of two turns is shorter than either. Each bone takes a share of how those above, below
/// and, where hair is no plaits, beside it have turned; its line stays as long.
static void together(Lines lines, PosesList clips, bool beside, unsigned threads) {
    Mem own;
    mem_open(&own);
    Together a = {.lines = lines};
    for (size_t i = 0; i < lines.n; i++) {
        Besides near = {0};
        for (size_t j = 0; j < lines.n; j++) {
            const Line *x = &AT(lines, i), *y = &AT(lines, j);
            if (!beside || i == j || x->holder != y->holder) continue;
            const size_t n = least_of(x->n, y->n);
            float d = -0.f;
            for (size_t k = 0; k < n; k++) d += len(sub(x->at[k].t, y->at[k].t));
            const float w = 0.75f * expf(-sq(d / (float)n / 0.075f));
            if (w > 0.02f) PUSH(&own, near, (Beside){j, w});
        }
        PUSH(&own, a.near, near);
    }
    for (size_t c = 0; c < clips.n; c++) { a.frames = AT(clips, c); share(a.frames.n, 4, threads, together_some, &a); }
    mem_close(&own);
}

/// How high a place is over the few nearest, and which way is out. A shoulder that comes up under it may have it far inside: only what is out in the
/// air is let be.
static bool high_over(V3 p, V3s at, V3s out, const GroomNear *near, float *high, V3 *way) {
    GroomFound four[4];
    const size_t many = groom_near_few(near, p, 4, NULL, NULL, 0, four);
    if (!many || four[0].d > DEEP_) return false;
    float h = 0.f, all = 0.f;
    V3 n = {{0.f, 0.f, 0.f}};
    for (size_t i = 0; i < many; i++) {
        const float w = 1.f / (four[i].d * four[i].d + 1e-5f);
        h += w * dot(sub(p, AT(at, four[i].i)), AT(out, four[i].i));
        n = add(n, mul(AT(out, four[i].i), w));
        all += w;
    }
    if (!(h < 0.f || four[0].d < FAR_)) return false;
    *high = h / all;
    *way = unit(n);
    return true;
}
static GroomNear cells_of(Mem *m, V3s at) { GroomNear c = near_new(0.03f); for (uint32_t i = 0; i < at.n; i++) groom_near_put(m, &c, AT(at, i), i); return c; }
/// How far a finger may go in from under something: whether anything lies over a place, out along `n`.
static bool covered(const GroomNear *near, V3 p, V3 n) {
    const int32_t far = to_i32(ceilf(0.04f / near->cell));
    int32_t k[3];
    for (int c = 0; c < 3; c++) k[c] = to_i32(floorf(p.c[c] / near->cell));
    for (int32_t x = -far; x <= far; x++) for (int32_t y = -far; y <= far; y++) for (int32_t z = -far; z <= far; z++) {
        const uint32_t cell = map_get(&near->first, (uint32_t)k[0] + (uint32_t)x, (uint32_t)k[1] + (uint32_t)y, (uint32_t)k[2] + (uint32_t)z);
        if (cell == UINT32_MAX) continue;
        for (uint32_t i = AT(near->head, cell); i != UINT32_MAX; i = AT(near->next, i)) {
            const V3 d = sub(AT(near->at, i), p);
            const float high = dot(d, n);
            if (high > 0.0008f && high < 0.04f && len(sub(d, mul(n, high))) < 0.008f) return true;
        }
    }
    return false;
}
LIST(V2, Highs);
typedef struct { const Figure *wall; const Joints *joints; Lines lines; Pose home; Ids bare; V3s normal; Highs made; const Clip *clip; Poses frames; } Outside;
static V3 end_of(const Outside *a, const Line *l, size_t k) { return k + 1 < l->n ? AT(*a->joints, l->o + k + 1).rest.t : l->end; }
static void outside_some(void *of, size_t from, size_t to) {
    const Outside *a = of;
    for (size_t f = from; f < to; f++) {
        Mem own;
        mem_open(&own);
        const Pose body = AT(a->clip->frames, f), pose = AT(a->frames, f);
        Pose now = {0};
        Xfs by = {0};
        V3s out = {0};
        rig_globals(&own, &a->wall->joints, body, &now);
        const V3s there = rig_points(&own, a->wall, body, a->bare);
        rig_moves(&own, a->wall, body, &by);
        SIZED(&own, out, a->bare.n);
        for (size_t i = 0; i < a->bare.n; i++) {
            const uint32_t v = AT(a->bare, i);
            const Xf x = rig_blend(by, &AT(a->wall->skin, v));
            const V3 at = AT(a->wall->mesh.at, v);
            AT(out, i) = unit(sub(xf_point(&x, add(at, mul(AT(a->normal, i), 0.01f))), xf_point(&x, at)));
        }
        const GroomNear cells = cells_of(&own, there);
        for (size_t i = 0, q = 0; i < a->lines.n; i++) {
            const Line *l = &AT(a->lines, i);
            // What hangs below one that is turned out is moved along and falls as it fell: turned with it, it would stand out in the air.
            const Trs held = AT(now, l->holder), *home = &AT(a->home, l->holder);
            Trs up = held, fell = held;
            // Which way it hung off the head: there it slides down from a shoulder that has come up right under it.
            const Trs tip = trs_at(end_of(a, l, 0));
            const V3 hung = quat_turn(home->r, trs_then(&l->at[0], &tip).t);
            const V3 away = quat_turn(held.r, quat_turn(quat_inv(home->r), unit(v3(hung.c[0], hung.c[1], 0.f))));
            for (size_t k = 0; k < l->n; k++, q++) {
                Trs *mine = &AT(pose, l->o + k), b = trs_then(&up, mine);
                fell = trs_then(&fell, mine);
                b.r = fell.r;
                for (int t = 0; t < 8; t++) {
                    const V3 way = quat_turn(b.r, end_of(a, l, k));
                    // The one that lies deeper for its place says how far the end goes.
                    float much = 0.f;
                    V3 n = {{0.f, 0.f, 0.f}};
                    bool go = false;
                    for (int s = 0; s < 2; s++) {
                        const float share_ = s ? 1.f : 0.5f, least_ = AT(a->made, q).c[s];
                        float h;
                        V3 u;
                        if (!high_over(add(b.t, mul(way, share_)), there, out, &cells, &h, &u) || !(h < least_)) continue;
                        const float x = leastf(least_ - h, FAR_) / share_;
                        if (!go || rank(x) >= rank(much)) { much = x; n = u; }
                        go = true;
                    }
                    if (!go) break;
                    // Pushed against its own length it would stay where it is: only what goes across it turns it.
                    const V3 d = unit(way), across = sub(n, mul(d, dot(n, d))), slide = sub(away, mul(d, dot(away, d)));
                    const V3 turned = unit(add(across, mul(slide, mostf(1.f - len(across) / 0.7f, 0.f))));
                    b.r = quat_norm(quat_mul(quat_between(d, unit(add(way, mul(turned, much)))), b.r));
                }
                mine->r = trs_from(&b, &up).r;
                up = b;
            }
        }
        mem_close(&own);
    }
}
/// How far each bone was turned out goes evenly from frame to frame: a lock that comes free of a shoulder in one frame would jump, and a clip that goes
/// round would not end as it starts. fell: how each had fallen, `own` a frame.
static void gently(Poses frames, Ids own, Quats fell, size_t wide, bool round_) {
    const size_t n = frames.n, many = own.n;
    if (n < 3) return;
    Mem room;
    mem_open(&room);
    Quats much = {0};
    SIZED(&room, much, n * many);
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < many; k++) AT(much, i * many + k) = quat_norm(quat_mul(quat_inv(AT(fell, i * many + k)), AT(AT(frames, i), AT(own, k)).r));
    const int32_t w = (int32_t)wide, last = (int32_t)n - 1;
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < many; k++) {
        const Quat mid = AT(much, (round_ ? i % (n - 1) : i) * many + k);
        Quat sum = {{0.f, 0.f, 0.f, 0.f}};
        for (int32_t d = -w; d <= w; d++) {
            const int32_t at = (int32_t)i + d;
            const size_t there = (size_t)(round_ ? rest(at, last) : at < 0 ? 0 : at > last ? last : at);
            const Quat q = AT(much, there * many + k);
            const float x = (float)(w + 1 - abs(d));
            sum = added(sum, q, quat_dot(q, mid) < 0.f ? -x : x);
        }
        AT(AT(frames, i), AT(own, k)).r = quat_norm(quat_mul(AT(fell, i * many + k), quat_norm(sum)));
    }
    mem_close(&room);
}
typedef struct { const Outside *a; V3s places; const GroomNear *near; V3s out; Flags is; } Baring;
static void bare_some(void *of, size_t from, size_t to) {
    const Baring *b = of;
    for (size_t v = from; v < to; v++) {
        const V3 p = AT(b->a->wall->mesh.at, v);
        bool by = false;
        for (size_t i = 0; i < b->places.n && !by; i++) by = len(sub(p, AT(b->places, i))) < 0.25f;
        AT(b->is, v) = by && !covered(b->near, p, AT(b->out, v));
    }
}
/// After that a line may lie in what is worn: each bone turns out again until its end and its middle are as high over the shirt or the skin as they
/// were made, HIGH_ at most. What hangs below is moved along, as long as it was.
static void outside(const Figure *wall, Clips body, const Joints *joints, PosesList clips, Lines given, GroomRows rows, Own of, unsigned threads) {
    Mem own;
    mem_open(&own);
    Outside a = {.wall = wall, .joints = joints, .home = rig_stands(&own, wall)};
    V3s places = {0}, still = {0};
    for (size_t i = 0; i < given.n; i++) {
        Line l = AT(given, i);
        const V3s *nodes = &AT(rows, of.first + i).nodes;
        const Trs tip = trs_at(AT(*nodes, nodes->n - 1));
        if (l.holder == NO_BONE) continue;
        const Trs last = trs_then(&AT(a.home, l.holder), &l.at[l.n - 1]);
        l.end = trs_from(&tip, &last).t;
        PUSH(&own, a.lines, l);
        for (size_t k = 0; k < l.n; k++) PUSH(&own, places, trs_then(&AT(a.home, l.holder), &l.at[k]).t);
    }
    for (size_t i = 0; i < given.n; i++) { const V3s *nodes = &AT(rows, of.first + i).nodes; PUSH(&own, places, AT(*nodes, nodes->n - 1)); }
    // What can be lain on: what has nothing before it, or a shirt's lining and the skin in it would push hair inward.
    GroomNear near = near_new(0.02f);
    for (uint32_t v = 0; v < wall->mesh.at.n; v++) groom_near_put(&own, &near, AT(wall->mesh.at, v), v);
    Baring b = {.a = &a, .places = places, .near = &near, .out = rig_smooth_normals(&own, &wall->mesh)};
    SIZED(&own, b.is, wall->mesh.at.n);
    share(b.is.n, 256, threads, bare_some, &b);
    for (uint32_t v = 0; v < b.is.n; v++) if (AT(b.is, v)) { PUSH(&own, a.bare, v); PUSH(&own, a.normal, AT(b.out, v)); PUSH(&own, still, AT(wall->mesh.at, v)); }
    if (given.n && a.bare.n) {
        const GroomNear first = cells_of(&own, still);
        Ids bones = {0};
        // Half way along each bone and at its end, as it was made; what hung in the air then lies on what comes to it, not half in it.
        for (size_t i = 0; i < a.lines.n; i++) for (size_t k = 0; k < AT(a.lines, i).n; k++) {
            const Line *l = &AT(a.lines, i);
            const Trs at = trs_then(&AT(a.home, l->holder), &l->at[k]);
            V2 made;
            for (int s = 0; s < 2; s++) { float h; V3 u; made.c[s] = high_over(trs_point(&at, mul(end_of(&a, l, k), s ? 1.f : 0.5f)), still, a.normal, &first, &h, &u) ? withinf(h, 0.f, HIGH_) : HIGH_; }
            PUSH(&own, a.made, made);
            PUSH(&own, bones, (uint32_t)(l->o + k));
        }
        for (size_t c = 0; c < clips.n && c < body.n; c++) {
            a.clip = &AT(body, c);
            a.frames = AT(clips, c);
            Quats fell = {0};
            for (size_t f = 0; f < a.frames.n; f++) for (size_t k = 0; k < bones.n; k++) PUSH(&own, fell, AT(AT(a.frames, f), AT(bones, k)).r);
            share(least_of(a.frames.n, a.clip->frames.n), 1, threads, outside_some, &a);
            gently(a.frames, bones, fell, place((double)mostf(roundf(a.clip->fps * 0.1f), 1.f)), a.clip->looped);
        }
    }
    mem_close(&own);
}
/// What the wind plays with, or water: waves that run down it, as many whole ones as a clip has time for.
static void blown(const Groom *g, uint32_t line, const Line *l, const Joints *joints, Clips body, PosesList clips) {
    const float blow = len(g->wind);
    if (blow < 0.05f && !g->float_) return;
#define SEED(k) luck_of(g->seed, line, 300 + (k))
    const float rate = g->float_ ? 0.22f : 0.75f + 0.25f * leastf(blow, 2.f), much = g->float_ ? 5.5f : 3.5f * leastf(blow, 1.6f);
    for (size_t c = 0; c < clips.n && c < body.n; c++) {
        const float long_ = mostf(clip_length(&AT(body, c)), 0.1f);
        const float a = mostf(roundf(long_ * rate * 1.f), 1.f), b = mostf(roundf(long_ * rate * (1.7f + 0.5f * SEED(0))), 1.f);
        const Poses frames = AT(clips, c);
        const size_t count = most_of(frames.n, 2) - 1;
        for (size_t i = 0; i < frames.n; i++) {
            const float t = (float)i / (float)count * TAU_;
            for (size_t k = 0; k < l->n; k++) {
                const V3 down = unit(k + 1 < l->n ? AT(*joints, l->o + k + 1).rest.t : v3(0.f, 0.f, -1.f));
                const V3 side = unit(cross(down, fabsf(down.c[2]) > 0.8f ? v3(0.f, 1.f, 0.f) : v3(0.f, 0.f, 1.f)));
                const float lag = (float)k * 0.95f - SEED(1) * TAU_;
                const float x = much * (0.5f + 0.5f * (float)k / (float)l->n) * (sinf(a * t - lag) + 0.45f * sinf(b * t - 1.4f * lag));
                const float y = much * 0.55f * sinf(a * t - lag + 1.9f + SEED(2));
                const Quat q = quat_mul(quat_axis(side, to_radians(x)), quat_axis(unit(cross(side, down)), to_radians(y)));
                Quat *r = &AT(AT(frames, i), l->o + k).r;
                *r = quat_norm(quat_mul(*r, q));
            }
        }
    }
}
/// What each point of its guides hangs on. first: the first bone of the first of its lines.
static Hangs hung_on(Mem *m, const Groom *g, GroomBys by, Lines lines, size_t bones) {
    Hangs out = {0};
    SIZED(m, out, by.n * g->n);
    for (size_t i = 0; i < by.n; i++) for (size_t k = 0; k < g->n; k++) {
        const Hang *was = &AT(g->hang, i * g->n + k);
        const GroomBy *b = &AT(by, i);
        const float u = ((float)k / (float)(g->n - 1) - AT(g->free, i)) / mostf(1.f - AT(g->free, i), 1e-3f);
        AT(out, i * g->n + k) = *was;
        if (!b->is || u <= 0.f) continue;
        Share w[2 * HANGS + 4];
        size_t n = 0;
#define GIVE(j, much) do { const uint16_t j_ = (j); const float x_ = (much); if (x_ > 0.f) { size_t q_ = 0; while (q_ < n && w[q_].bone != j_) q_++; if (q_ < n) w[q_].by += x_; else { SPOT(w, n) = (Share){j_, x_}; n++; } } } while (0)
        for (int s = 0; s < 2; s++) {
            const Line *l = &AT(lines, b->line[s]);
            const float much = b->much[s], x = u * (float)l->n - 0.5f, own = ease((x + 0.5f) / 0.6f);
            for (int h = 0; h < HANGS; h++) GIVE(was->c[h].bone, was->c[h].by * much * (1.f - own));
            const size_t at = place((double)withinf(floorf(x), 0.f, (float)l->n - 1.f));
            const float t = at + 1 < l->n ? withinf(x - (float)at, 0.f, 1.f) : 0.f;
            const uint16_t first = (uint16_t)(bones + l->o + at);
            GIVE(first, much * own * (1.f - t));
            GIVE((uint16_t)(first + 1), much * own * t);
        }
        AT(out, i * g->n + k) = rig_hang_on((Shares){w, n, n}, 4);
    }
    return out;
}

bool groom_swayed(Mem *m, const Figure *f, const GroomFall *fall, unsigned threads, GroomSwayed *out, const char **why) {
    *out = (GroomSwayed){0};
    SIZED(m, out->clips, f->clips.n);
    SIZED(m, out->hang, f->grooms.n);
    for (size_t c = 0; c < f->clips.n; c++) SIZED(m, AT(out->clips, c), AT(f->clips, c).frames.n);
    Mem own;
    mem_open(&own);
    BysList bys = {0};
    Owns owns = {0};
    GroomRows rows = {0};
    GroomFrees all = {0};
    for (size_t i = 0; i < f->grooms.n; i++) {
        const Groom *g = AT(f->grooms, i);
        GroomBys by = {0};
        GroomRows some = {0};
        if (groom_swings(g)) some = groom_rows(&own, g, &by);
        PUSH(&own, bys, by);
        PUSH(&own, owns, (Own){rows.n, some.n});
        for (size_t k = 0; k < some.n; k++) {
            const V3s *nodes = &AT(some, k).nodes;
            float s = 0.f;
            for (size_t j = 0; j < nodes->n; j++) { if (j) s += len(sub(AT(*nodes, j), AT(*nodes, j - 1))); PUSH(&own, all, (GroomFree){AT(*nodes, j), s * 1.5f}); }
            PUSH(&own, rows, AT(some, k));
        }
    }
    if (!rows.n) { mem_close(&own); return true; }
    Figure close;
    const Figure under = under_of(&own, f, all, &close);
    const bool good = fall->fall(fall->of, m, f, &close, all, rows, out, why);
    if (good) {
        LinesList lines = {0};
        for (size_t i = 0; i < f->grooms.n; i++) PUSH(&own, lines, lines_of(&own, &out->joints, rows, AT(owns, i), 0));
        for (size_t i = 0; i < f->grooms.n; i++) if (AT(owns, i).n) AT(out->hang, i) = hung_on(m, AT(f->grooms, i), AT(bys, i), AT(lines, i), f->joints.n);
        for (size_t i = 0; i < f->grooms.n; i++) if (AT(owns, i).n) together(AT(lines, i), out->clips, AT(f->grooms, i)->style.rope <= 0.f, threads);
        for (size_t i = 0; i < f->grooms.n; i++) if (AT(owns, i).n && AT(f->grooms, i)->style.rope <= 0.f) outside(&under, f->clips, &out->joints, out->clips, AT(lines, i), rows, AT(owns, i), threads);
        uint32_t line = 0;
        for (size_t i = 0; i < f->grooms.n; i++) for (size_t k = 0; k < AT(lines, i).n; k++) blown(AT(f->grooms, i), ++line, &AT(AT(lines, i), k), &out->joints, f->clips, out->clips);
    }
    mem_close(&own);
    return good;
}
void groom_swayed_onto(Mem *m, const GroomSwayed *s, Figure *f) {
    if (!s->joints.n) return;
    for (size_t i = 0; i < s->joints.n; i++) PUSH(m, f->joints, AT(s->joints, i));
    for (size_t c = 0; c < f->clips.n && c < s->clips.n; c++) {
        const Poses to = AT(f->clips, c).frames, from = AT(s->clips, c);
        for (size_t i = 0; i < to.n && i < from.n; i++) for (size_t k = 0; k < AT(from, i).n; k++) PUSH(m, AT(to, i), AT(AT(from, i), k));
    }
    Grooms grooms = {0};
    for (size_t i = 0; i < f->grooms.n; i++) {
        const Groom *g = AT(f->grooms, i);
        if (i < s->hang.n && AT(s->hang, i).n) {
            size_t cap = 0;
            Groom *own = mem_grow(m, NULL, &cap, 1, sizeof *own);
            *own = *g;
            own->hang = AT(s->hang, i);
            g = own;
        }
        PUSH(m, grooms, g);
    }
    f->grooms = grooms;
    for (size_t i = 0; i < s->chains.n; i++) PUSH(m, f->chains, AT(s->chains, i));
    for (size_t i = 0; i < s->swung.n; i++) PUSH(m, f->swung, AT(s->swung, i));
}
