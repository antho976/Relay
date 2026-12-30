#include "motion/move.h"

enum { LOW = -50, HIGH = 70 };
#define MOST_F 3.40282347e+38f

static Quat tip(float degrees) { return turn_by(XWAY, degrees); }
/// The lowest point with the foot tipped `t` degrees, heel up above zero; from the ankle. The toes stay flat as the heel comes up, but for the
/// share `with` of the tip.
static V3 lowest(const Sole *s, float t, float with, size_t *which) {
    Quat q = tip(t), k = tip(t > 0.f ? t * with : t);
    V3 best = v3(0.f, 0.f, MOST_F);
    *which = 0;
    for (size_t i = 0; i < s->points.n; i++) {
        const SolePoint *p = &s->points.p[i];
        V3 w = p->toe ? add(quat_turn(q, s->toe), quat_turn(k, sub(p->at, s->toe))) : quat_turn(q, p->at);
        if (w.c[2] < best.c[2]) { best = w; *which = i; }
    }
    return best;
}
Sole sole_new(Mem *m, const Figure *f, Pose rest, size_t foot, size_t toe) {
    V3 a = AT(rest, foot).t;
    Sole s = {.pitch = f->pitch};
    if (toe != NO_BONE) s.toe = sub(AT(rest, toe).t, a);
    size_t n = f->skin.n < f->mesh.at.n ? f->skin.n : f->mesh.at.n, i;
    for (size_t v = 0; v < n; v++) {
        Share h = f->skin.p[v].c[0];
        if (h.by > 0.5f && rig_under(f, h.bone, foot)) PUSH(m, s.points, (SolePoint){sub(f->mesh.at.p[v], a), toe != NO_BONE && rig_under(f, h.bone, toe)});
    }
    if (!s.points.n) {
        // Bones alone: a heel, and the ball under the toes.
        PUSH(m, s.points, (SolePoint){v3(0.f, leastf(a.c[2] * 0.5f, 0.05f), -a.c[2]), false});
        PUSH(m, s.points, (SolePoint){toe == NO_BONE ? v3(0.f, -a.c[2], -a.c[2]) : v3(s.toe.c[0], s.toe.c[1], -a.c[2]), false});
    }
    SIZED(m, s.rolled, HIGH - LOW + 1);
    FILL(s.rolled, ((V2){{0.f, 0.f}}));
    AT(s.rolled, -LOW).c[1] = -lowest(&s, 0.f, 0.f, &i).c[2];
    for (int way = 1; way >= -1; way -= 2) for (int at = 0; at + way >= LOW && at + way <= HIGH; at += way) {
        // It turns about what touches: the skin there, or the toes' joint while they lie flat.
        lowest(&s, (float)at + (float)way * 0.5f, 0.f, &i);
        V3 p = s.points.p[i].toe && way > 0 ? s.toe : s.points.p[i].at;
        float y = AT(s.rolled, at - LOW).c[0] + quat_turn(tip((float)at), p).c[1] - quat_turn(tip((float)(at + way)), p).c[1];
        AT(s.rolled, at + way - LOW) = (V2){{y, -lowest(&s, (float)(at + way), 0.f, &i).c[2]}};
    }
    return s;
}
V3 sole_stands(const Sole *s) {
    float low = MOST_F, k = len(s->toe) / 0.14f;
    for (size_t i = 0; i < s->points.n; i++) if (s->points.p[i].toe) low = leastf(low, s->points.p[i].at.c[2]);
    V3 o = v3(0.f, 0.f, 0.f);
    size_t n = 0;
    for (size_t i = 0; i < s->points.n; i++) if (s->points.p[i].toe && s->points.p[i].at.c[2] < low + 0.0015f * k) { o = add(o, s->points.p[i].at); n++; }
    return n ? mul(o, 1.f / (float)n) : s->toe;
}
V3s sole_under(Mem *m, const Sole *s, size_t n) {
    V3s on = {0}, o = {0};
    float low = MOST_F, far = -MOST_F, near = MOST_F, a = MOST_F, b = -MOST_F;
    for (size_t i = 0; i < s->points.n; i++) { V3 p = s->points.p[i].at; low = leastf(low, p.c[2]); far = mostf(far, p.c[1]); near = leastf(near, p.c[1]); }
    float size = far - near;
    for (size_t i = 0; i < s->points.n; i++) { V3 p = s->points.p[i].at; if (p.c[2] < low + 0.06f * mostf(size, 0.02f)) { PUSH(m, on, p); a = leastf(a, p.c[1]); b = mostf(b, p.c[1]); } }
    for (size_t i = 0; i < n; i++) {
        float y = a + (b - a) * ((float)i + 0.5f) / (float)n, l = MOST_F, h = -MOST_F;
        for (size_t k = 0; k < on.n; k++) if (fabsf(on.p[k].c[1] - y) <= (b - a) / (float)n) { l = leastf(l, on.p[k].c[0]); h = mostf(h, on.p[k].c[0]); }
        if (!(l <= h)) continue;
        PUSH(m, o, v3(l * 0.9f, y, 0.f));
        PUSH(m, o, v3((l + h) / 2.f, y, 0.f));
        PUSH(m, o, v3(h * 0.9f, y, 0.f));
    }
    return o;
}
static bool same_at(V3 a, V3 b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2]; }
SolePoints sole_rim(Mem *m, const Sole *s) {
    SolePoints o = {0};
    for (int i = 0; i < 16; i++) {
        float way = (float)i / 16.f * TAUf, best = 0.f;
        const SolePoint *p = NULL;
        // Low down and far out: a point of the edge of the sole.
        for (size_t k = 0; k < s->points.n; k++) {
            V3 q = s->points.p[k].at;
            float far = q.c[0] * cosf(way) + q.c[1] * sinf(way) - 1.5f * q.c[2];
            if (!p || rank(far) >= rank(best)) { p = &s->points.p[k]; best = far; }
        }
        bool in = !p;
        for (size_t k = 0; !in && k < o.n; k++) in = same_at(o.p[k].at, p->at) && o.p[k].toe == p->toe;
        if (!in) PUSH(m, o, *p);
    }
    return o;
}
V3s sole_tipped(Mem *m, const Sole *s, SolePoints rim, double t, double with) {
    Quat q = tip((float)t), k = tip((float)(t > 0. ? t * with : t));
    V3s o = {0};
    SIZED(m, o, rim.n);
    for (size_t i = 0; i < rim.n; i++) o.p[i] = rim.p[i].toe ? add(quat_turn(q, s->toe), quat_turn(k, sub(rim.p[i].at, s->toe))) : quat_turn(q, rim.p[i].at);
    return o;
}
float sole_clear(const Sole *s, double t, double with) { size_t i; return -lowest(s, (float)t, (float)with, &i).c[2]; }
V2 sole_roll(const Sole *s, double t) {
    float x = withinf((float)t - (float)LOW, 0.f, (float)(HIGH - LOW));
    size_t i = place((double)floorf(x));
    if (i > s->rolled.n - 2) i = s->rolled.n - 2;
    V2 a = AT(s->rolled, i), b = AT(s->rolled, i + 1), o;
    for (int k = 0; k < 2; k++) o.c[k] = a.c[k] + (b.c[k] - a.c[k]) * (x - (float)i);
    return o;
}

// ---- feet that stand held to the ground
typedef struct { size_t limb[3]; V3s to; } Led;
LIST(Led, Leds);
static float at_frame(Floats v, int64_t i, bool looped) {
    int64_t n = (int64_t)v.n;
    return AT(v, looped ? remi(i, n - 1) : i < 0 ? 0 : i > n - 1 ? n - 1 : i);
}
/// Limbs' ends put where they should be each frame, the body lowered smoothly by what they lack.
static void settle(Mem *m, const Figure *f, Clip *c, Leds feet) {
    size_t n = c->frames.n, body = moved_find(moved_plains(m, f), "pelvis");
    Floats lacks = {0}, most = {0};
    bool any = false;
    SIZED(m, lacks, n);
    for (size_t i = 0; i < n; i++) {
        float low = 0.f;
        for (size_t k = 0; k < feet.n; k++) {
            const size_t *l = feet.p[k].limb;
            V3 up = member_at(f, c->frames.p[i], l[0]).t, mid = member_at(f, c->frames.p[i], l[1]).t, end = member_at(f, c->frames.p[i], l[2]).t;
            // A little bent, or about as straight as the clip has it: a knee shows a millimetre there.
            float long_ = len(sub(mid, up)) + len(sub(end, mid)), far = withinf(len(sub(end, up)) + long_ * 0.003f, long_ * 0.995f, long_ * 0.9995f);
            V3 d = sub(up, AT(feet.p[k].to, i));
            // A foot further off than the leg is long is not reached by going down.
            low = mostf(low, d.c[2] - sqrtf(far * far - leastf(d.c[0] * d.c[0] + d.c[1] * d.c[1], far * far * 0.75f)));
        }
        lacks.p[i] = low;
        any |= low > 1e-4f;
    }
    if (body != NO_BONE && any) {
        int64_t w = whole((double)roundf(c->fps * 0.1f));
        if (w < 1) w = 1;
        SIZED(m, most, n);
        for (size_t i = 0; i < n; i++) { most.p[i] = 0.f; for (int64_t k = -w; k <= w; k++) most.p[i] = mostf(most.p[i], at_frame(lacks, (int64_t)i + k, c->looped)); }
        for (size_t i = 0; i < n; i++) {
            float down = -0.f;
            for (int64_t k = -w; k <= w; k++) down += at_frame(most, (int64_t)i + k, c->looped);
            down /= (float)(2 * w + 1);
            Pose p = c->frames.p[i];
            Trs to = member_at(f, p, body), own = p.p[body];
            to.t = add(to.t, v3(0.f, 0.f, -down));
            member_global(f, p, body, &to);
            own.t = p.p[body].t;
            p.p[body] = own;
        }
    }
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < feet.n; k++) member_bend(f, c->frames.p[i], feet.p[k].limb, AT(feet.p[k].to, i), NULL, 1.f, 0.f);
}

typedef struct { size_t from, to; V2 first, last; } End;
LIST(End, Ends);
LIST(V3s, V3ss);
typedef struct { size_t gap; V2 off; size_t at; bool is; } Beside;
typedef struct { size_t n; bool round; float fps; const Floats *low, *high; } Held;
static size_t in_loop(size_t i, size_t n) { return i < n ? i : i - (n - 1); }
static bool gap(const Held *h, size_t from, size_t to, size_t *out) {
    if (to >= from) *out = to - from; else if (h->round) *out = to + (h->n - 1) - from; else return false;
    return true;
}
static float tall(const Held *h, size_t i) { return i < h->high->n ? h->high->p[i] : AT(*h->low, i); }
/// What a stand beside a frame says of how high its foot is there, let go within a tenth of a second.
static float part(const Held *h, const Beside *b) {
    float go = 1.f - soft01f(leastf((float)b->gap / (h->fps * 0.1f), 1.f));
    return h->high->n ? tall(h, b->at) * go : -AT(*h->low, b->at) * go;
}
static V3 between_stands(const Held *h, Ends ends, size_t i, V3 at) {
    // The stands before and after, round the loop: how far off, and how much moved.
    Beside p = {0}, q = {0};
    for (size_t k = 0; k < ends.n; k++) {
        const End *e = &ends.p[k];
        size_t g, a = in_loop(e->from, h->n), b = in_loop(e->to, h->n);
        if (gap(h, b, i, &g) && (!p.is || g < p.gap)) p = (Beside){g, e->last, b, true};
        if (gap(h, i, a, &g) && (!q.is || g < q.gap)) q = (Beside){g, e->first, a, true};
    }
    V2 d = p.is ? p.off : q.off;
    if (p.is && q.is) {
        size_t all = p.gap + q.gap;
        float x = soft01f((float)p.gap / (float)(all ? all : 1));
        for (int k = 0; k < 2; k++) d.c[k] = p.off.c[k] + (q.off.c[k] - p.off.c[k]) * x;
    }
    float z = -0.f, low = AT(*h->low, i);
    if (p.is) z += part(h, &p);
    if (q.is) z += part(h, &q);
    // As high over the floor as it should be, less what its stands were put down by: it leaves the floor as fast as it does there, and is not
    // dragged off it. Where nothing says how high, as the clip has it.
    z = h->high->n ? mostf(tall(h, i) - z, 0.f) - low : mostf(z, -low);
    return add(at, v3(d.c[0], d.c[1], z));
}
static void hold_once(Mem *m, const Figure *f, Clip *c, Stands stands, V3 way, Pose rest) {
    size_t n = c->frames.n;
    // A loop's last frame is its first: a stand may go through it.
    bool round = c->looped;
    Leds feet = {0};
    for (size_t s = 0; s < stands.n; s++) {
        const Stand *st = &stands.p[s];
        Led led;
        if (!member_of(f, st->foot, led.limb)) continue;
        FootSkin sole = motion_skin(m, f, st->foot, rest, 600);
        V3ss at = {0};
        Floats low = {0};
        SIZED(m, at, n);
        SIZED(m, low, n);
        for (size_t i = 0; i < n; i++) {
            at.p[i] = motion_skin_at(m, &sole, f, c->frames.p[i]);
            low.p[i] = MOST_F;
            for (size_t k = 0; k < at.p[i].n; k++) low.p[i] = leastf(low.p[i], at.p[i].p[k].c[2]);
        }
        Held h = {n, round, c->fps, &low, &st->high};
        // A sole hardly off the floor just before or after stands too, however fast it lands.
        FromTos runs = {0};
        for (size_t k = 0; k < st->runs.n; k++) {
            FromTo r = st->runs.p[k];
            if (st->high.n) {
                while (r.from > 0 && tall(&h, r.from - 1) < 0.008f) r.from--;
                while (r.to + 1 < n && tall(&h, r.to + 1) < 0.008f) r.to++;
            }
            if (runs.n && r.from <= runs.p[runs.n - 1].to) { size_t *to = &runs.p[runs.n - 1].to; if (r.to > *to) *to = r.to; }
            else PUSH(m, runs, r);
        }
        if (round && runs.n > 1 && runs.p[0].from == 0 && runs.p[runs.n - 1].to == n - 1) {
            size_t a = runs.p[--runs.n].from;
            runs.p[0] = (FromTo){a, runs.p[0].to + n - 1};
        }
        V2s by = {0}, off = {0};
        Flags is = {0};
        Ends ends = {0};
        SIZED(m, by, n);
        SIZED(m, is, n);
        FILL(is, 0);
        for (size_t r = 0; r < runs.n; r++) {
            size_t a = runs.p[r].from, b = runs.p[r].to;
            off.n = 0;
            PUSH(m, off, ((V2){{0.f, 0.f}}));
            for (size_t i = a; i < b; i++) {
                size_t k = in_loop(i, n) + 1 < n ? in_loop(i, n) : 0, on = 0;
                V3s p = AT(at, k), q = AT(at, k + 1);
                for (size_t v = 1; v < p.n; v++) if (rank(p.p[v].c[2] + AT(q, v).c[2]) < rank(p.p[on].c[2] + AT(q, on).c[2])) on = v;
                V3 x = AT(p, on), y = AT(q, on);
                V2 last = off.p[off.n - 1], o;
                float turned[2] = {-x.c[1] * way.c[2], x.c[0] * way.c[2]};
                for (int d = 0; d < 2; d++) o.c[d] = last.c[d] + x.c[d] + (way.c[d] + turned[d]) / c->fps - y.c[d];
                PUSH(m, off, o);
            }
            // As little moved as can be, over the whole stand.
            V2 mean = {{-0.f, -0.f}};
            for (size_t i = 0; i < off.n; i++) for (int d = 0; d < 2; d++) mean.c[d] += off.p[i].c[d];
            for (int d = 0; d < 2; d++) mean.c[d] /= (float)off.n;
            for (size_t i = 0; i < off.n && a + i <= b; i++) {
                V2 *o = &off.p[i];
                size_t k = in_loop(a + i, n);
                for (int d = 0; d < 2; d++) o->c[d] -= mean.c[d];
                AT(by, k) = *o;
                is.p[k] = 1;
                if (round && k == 0) { by.p[n - 1] = *o; is.p[n - 1] = 1; }
                if (round && k == n - 1) { by.p[0] = *o; is.p[0] = 1; }
            }
            PUSH(m, ends, (End){a, b, off.p[0], off.p[off.n - 1]});
        }
        led.to = (V3s){0};
        SIZED(m, led.to, n);
        for (size_t i = 0; i < n; i++) {
            V3 t = member_at(f, c->frames.p[i], st->foot).t;
            led.to.p[i] = is.p[i] ? add(t, v3(by.p[i].c[0], by.p[i].c[1], -low.p[i])) : between_stands(&h, ends, i, t);
        }
        PUSH(m, feet, led);
    }
    settle(m, f, c, feet);
}
void sole_hold(Mem *m, const Figure *f, Clip *c, Stands stands, V3 way) {
    if (c->frames.n < 2) return;
    (void)m;
    // One round of a walk stands through its seam as a loop does, though nobody said that it goes round: else its feet are moved apart at its two ends.
    const bool said_ = c->looped;
    c->looped = said_ || motion_comes_round(f, c);
    // Twice: a leg solved again bends the skin of its ankle a little otherwise.
    for (int k = 0; k < 2; k++) {
        Mem own;
        mem_open(&own);
        hold_once(&own, f, c, stands, way, rig_stands(&own, f));
        mem_close(&own);
    }
    c->looped = said_;
}

void sole_helpers(Mem *m, const Figure *f, Clip *c) {
    Pose rest = {0};
    for (size_t j = 0; j < f->joints.n; j++) {
        const char *name = f->joints.p[j].name;
        size_t k = starts_with(name, "ik_") ? rig_joint(f, name + 3) : NO_BONE;
        if (k == NO_BONE || k == j) continue;
        if (!rest.n) rest = rig_stands(m, f);
    }
    if (!rest.n) return;
    for (size_t i = 0; i < c->frames.n; i++) for (size_t j = 0; j < f->joints.n; j++) {
        const char *name = f->joints.p[j].name;
        size_t k = starts_with(name, "ik_") ? rig_joint(f, name + 3) : NO_BONE;
        if (k == NO_BONE || k == j) continue;
        // Turned as the bone is turned, from its own rest.
        Trs g = member_at(f, c->frames.p[i], k), to = {g.t, quat_norm(quat_mul(quat_mul(g.r, quat_inv(rest.p[k].r)), rest.p[j].r)), v3(1.f, 1.f, 1.f)};
        member_global(f, c->frames.p[i], j, &to);
    }
}
static V3 going_on(V3s v, int64_t i) {
    int64_t n = (int64_t)v.n, k = i < 0 ? 0 : i > n - 1 ? n - 1 : i, b = 2 * k - i;
    // Past an end, as far beyond it as the same way back is before it.
    V3 back = AT(v, b < 0 ? 0 : b > n - 1 ? n - 1 : b);
    return k == i ? AT(v, i) : sub(add(AT(v, k), AT(v, k)), back);
}
V3s sole_eased(Mem *m, V3s v, size_t wide) {
    V3s o = {0};
    int64_t w = (int64_t)wide;
    SIZED(m, o, v.n);
    for (size_t i = 0; i < v.n; i++) {
        V3 s = v3(0.f, 0.f, 0.f);
        for (int64_t k = -w; k <= w; k++) s = add(s, going_on(v, (int64_t)i + k));
        for (int d = 0; d < 3; d++) o.p[i].c[d] = s.c[d] / (float)(2 * w + 1);
    }
    return o;
}
