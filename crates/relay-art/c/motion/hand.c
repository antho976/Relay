#include <stdlib.h>
#include <strings.h>
#include "motion/move.h"

const char *const fingers_DIGITS[5] = {"thumb", "index", "middle", "ring", "pinky"};
const Digits fingers_LEAST = {{{-12.f, -28.f, -20.f, -12.f, -12.f}, {-22.f, -16.f, 0.f, 0.f, 0.f}, {-22.f, -10.f, 0.f, 0.f, 0.f}, {-22.f, -16.f, 0.f, 0.f, 0.f}, {-22.f, -24.f, 0.f, 0.f, 0.f}}};
const Digits fingers_MOST = {{{56.f, 34.f, 62.f, 58.f, 76.f}, {92.f, 16.f, 108.f, 74.f, 0.f}, {92.f, 10.f, 108.f, 74.f, 0.f}, {92.f, 16.f, 108.f, 74.f, 0.f}, {92.f, 24.f, 108.f, 74.f, 0.f}}};
/// How human()'s thumb is at rest: its first bone out of the palm and away from the fingers, then the bends of the other two.
static const float OWN[4] = {-4.5f, 33.f, 0.f, 0.f};
enum { NO_SLOT = 255 };

int fingers_side(const char *name) {
    static const char *const WORD[2][3] = {{"l", "left", "hand_l"}, {"r", "right", "hand_r"}};
    for (int s = 0; s < 2; s++) for (int k = 0; k < 3; k++) if (!strcasecmp(name, WORD[s][k])) return s;
    Mem own;
    mem_open(&own);
    const char *p = moved_plain(&own, name);
    int o = !strcmp(p, "hand_l") ? 0 : !strcmp(p, "hand_r") ? 1 : -1;
    mem_close(&own);
    return o;
}
Flags fingers_slots(Mem *m, const Figure *f, size_t hand, const Finger digits[5]) {
    Flags o = {0};
    SIZED(m, o, f->joints.n);
    for (size_t j = 0; j < o.n; j++) {
        // Each hangs on one before it, so what that one is is known.
        size_t up = f->joints.p[j].parent;
        o.p[j] = up == NO_BONE ? NO_SLOT : AT(o, up);
        for (size_t d = 5; d-- > 0;) for (size_t k = digits[d].is ? digits[d].joints.n : 0; k-- > 0;) if (digits[d].joints.p[k] == j) o.p[j] = (uint8_t)(1 + d * 3 + k);
        if (j == hand) o.p[j] = 0;
    }
    return o;
}
size_t fingers_most(const HandPoint *p) {
    SlotBy o = {0, -1.f};
    for (int k = 0; k < 4; k++) if (p->by[k].by > o.by) o = p->by[k];
    return o.slot;
}

static int by_rank(const void *a, const void *b) { int32_t x = rank(*(const float *)a), y = rank(*(const float *)b); return (x > y) - (x < y); }
/// How far it is bent there, about what it bends about, in degrees.
static float bent(V3 a, V3 b, V3 about) {
    a = unit(flat_on(a, about));
    b = unit(flat_on(b, about));
    return to_degrees(atan2f(dot(cross(a, b), about), dot(a, b)));
}
static V3 bone(const Finger *f, size_t k) { return sub(AT(f->at, k + 1 < f->at.n - 1 ? k + 1 : f->at.n - 1), AT(f->at, k < f->at.n - 2 ? k : f->at.n - 2)); }
static bool first_of_digit(size_t slot) { return (slot - 1) % 3 == 0; }

/// Which points are whose, how thick the fingers are, and how far out their ends.
static void sort(Mem *m, Hand *h) {
    Ids of = {0};
    Floats r = {0};
    SIZED(m, of, h->skin.n);
    for (size_t i = 0; i < of.n; i++) of.p[i] = (uint32_t)fingers_most(&h->skin.p[i]);
    for (size_t d = 0; d < 5; d++) {
        Finger *f = &h->digits[d];
        if (!f->is) continue;
        size_t n = f->joints.n;
        for (size_t i = 0; i < of.n; i++) for (size_t k = 0; k < n; k++) if (of.p[i] == 1 + d * 3 + k) PUSH(m, f->skin[k], (uint32_t)i);
        const Ids *end = &f->skin[n - 1];
        V3 a = AT(f->at, n - 1), b = AT(f->at, n), mid = v3(0.f, 0.f, 0.f), along = unit(sub(b, a));
        // The way of its end is its skin's: a rig's last bone has no other to say.
        for (size_t i = 0; i < end->n; i++) mid = add(mid, sub(h->skin.p[end->p[i]].p, a));
        if (end->n >= 4 && dot(unit(mid), along) > 0.7f) along = unit(mid);
        float far = 0.f;
        for (size_t i = 0; i < end->n; i++) far = mostf(far, dot(sub(h->skin.p[end->p[i]].p, a), along));
        if (far > 1e-4f) AT(f->at, n) = add(a, mul(along, far));
        V3 feels = unit(cross(f->flex, along));
        r.n = 0;
        for (size_t i = 0; i < end->n; i++) {
            const HandPoint *p = &h->skin.p[end->p[i]];
            if (!(dot(p->out, feels) > 0.55f && dot(sub(p->p, a), along) > far * 0.3f)) continue;
            PUSH(m, f->pad, end->p[i]);
            PUSH(m, r, dot(sub(p->p, a), feels));
        }
        if (r.n > 1) qsort(r.p, r.n, sizeof *r.p, by_rank);
        if (r.n && r.p[r.n / 2] > 1e-4f) f->thick = r.p[r.n / 2];
    }
    for (size_t d = 0; d < 5; d++) {
        Finger *f = &h->digits[d];
        if (!f->is) continue;
        size_t n = f->joints.n;
        float two = n > 1 ? bent(bone(f, 0), bone(f, 1), f->flex) : 0.f, three = n > 2 ? bent(bone(f, 1), bone(f, 2), f->flex) : 0.f;
        float rest[5] = {0.f, 0.f, 0.f, 0.f, 0.f};
        if (d == 0) {
            V3 u = unit(bone(f, 0));
            rest[0] = to_degrees(asinf(withinf(dot(u, h->palm), -1.f, 1.f))) - OWN[0];
            rest[1] = OWN[1] - to_degrees(atan2f(dot(u, h->thumb), dot(u, h->ahead)));
            rest[3] = n > 1 ? two - OWN[2] : 0.f;
            rest[4] = n > 2 ? three - OWN[3] : 0.f;
        } else {
            rest[0] = bent(h->ahead, bone(f, 0), f->flex);
            rest[2] = two;
            rest[3] = three;
        }
        for (int k = 0; k < 5; k++) f->rest[k] = withinf(rest[k], -60.f, 80.f);
    }
    // Skin that hangs on two fingers past their first joints is round both.
    size_t own = 0, shared = 0;
    for (size_t i = 0; i < of.n; i++) {
        const HandPoint *p = &h->skin.p[i];
        size_t s = of.p[i];
        if (s > 4 && !first_of_digit(s)) {
            float on = 0.f;
            for (int k = 0; k < 4; k++) if (p->by[k].slot > 3 && ((size_t)p->by[k].slot - 1) / 3 != (s - 1) / 3) on += p->by[k].by;
            own++;
            shared += on > 0.12f;
        }
        bool palms = s == 0 || (s > 3 && first_of_digit(s) && p->by[0].by > 0.2f);
        if (palms && dot(p->out, h->palm) > 0.35f && dot(p->p, h->ahead) > h->long_ * 0.2f) PUSH(m, h->inside, (uint32_t)i);
    }
    h->together = own > 40 && shared * 2 > own;
}

static bool among(Ids a, uint32_t x) { for (size_t i = 0; i < a.n; i++) if (a.p[i] == x) return true; return false; }
static uint32_t point(Mem *m, Hand *h, const Hang *on, const Flags *slot, V3 at) {
    HandPoint p = {.p = at};
    float rest = 1.f;
    for (int k = 0; k < HANGS; k++) {
        float w = on->c[k].by;
        if (!(w > 0.f)) continue;
        uint8_t s = AT(*slot, on->c[k].bone);
        if (s == NO_SLOT || s == 0) continue;
        for (int b = 1; b < 4; b++) if (p.by[b].by == 0.f || p.by[b].slot == s) { p.by[b] = (SlotBy){s, p.by[b].by + w}; rest -= w; break; }
    }
    p.by[0] = (SlotBy){0, mostf(rest, 0.f)};
    PUSH(m, h->skin, p);
    return (uint32_t)(h->skin.n - 1);
}
bool fingers_of(Mem *m, const Figure *f, const char *name, Ids but, Hand *out, const char **why) {
    int side = fingers_side(name);
    if (side < 0) { *why = rig_words(m, "which hand? \"hand_l\" or \"hand_r\", not %s", rig_quoted(m, name)); return false; }
    const char *s = side ? "_r" : "_l";
    Words names = moved_plains(m, f);
    size_t joint = moved_find(names, rig_words(m, "hand%s", s));
    if (joint == NO_BONE) { *why = rig_words(m, "the body has no hand%s", s); return false; }
    Pose g = rig_stands(m, f);
    Hand h = {.side = (size_t)side, .joint = joint, .rest = g.p[joint]};
    V3 wrist = g.p[joint].t, knuckle[5];
    for (size_t d = 0; d < 5; d++) {
        Finger *q = &h.digits[d];
        for (int i = 1; i <= 3; i++) { size_t j = moved_find(names, rig_words(m, "%s_%02d%s", fingers_DIGITS[d], i, s)); if (j != NO_BONE) PUSH(m, q->joints, j); }
        q->is = q->joints.n > 0;
        knuckle[d] = q->is ? sub(g.p[q->joints.p[0]].t, wrist) : v3(0.f, 0.f, 0.f);
    }
    size_t up = f->joints.p[joint].parent;
    V3 arm = sub(wrist, up == NO_BONE ? add(wrist, v3(0.f, 0.f, 0.2f)) : AT(g, up).t);
    V3 mid = h.digits[2].is ? knuckle[2] : h.digits[1].is ? knuckle[1] : mul(unit(arm), 0.33f * len(arm));
    if (!rest_palm(m, f, g, joint, &h.palm)) { V3 a = unit(mid); h.palm = unit(cross(cross(a, v3(side ? 1.f : -1.f, 0.f, 0.f)), a)); }
    h.ahead = unit(sub(mid, mul(h.palm, dot(mid, h.palm))));
    // Out of the palm of a left hand is ahead turned to the thumb; of a right hand the other way.
    h.thumb = cross(h.palm, h.ahead);
    if (side == 1) h.thumb = mul(h.thumb, -1.f);
    bool across = h.digits[1].is && h.digits[4].is;
    V3 over = sub(knuckle[1], knuckle[4]);
    if (across && dot(over, h.thumb) < 0.f) h.thumb = mul(h.thumb, -1.f);
    h.long_ = mostf(len(mid), 1e-3f);
    h.wide = mostf(across ? len(over) : h.long_ * 0.72f, h.long_ * 0.2f) + h.long_ * 0.22f;
    h.k = h.long_ / 0.086f;
    for (size_t d = 0; d < 5; d++) {
        Finger *q = &h.digits[d];
        if (!q->is) continue;
        size_t n = q->joints.n;
        for (size_t i = 0; i < n; i++) PUSH(m, q->at, sub(g.p[q->joints.p[i]].t, wrist));
        V3 last = n > 1 ? sub(q->at.p[n - 1], q->at.p[n - 2]) : mul(h.ahead, h.long_ * 0.3f), end = add(q->at.p[n - 1], mul(last, 0.95f));
        PUSH(m, q->at, end);
        V3 faces = d == 0 ? unit(sub(mul(h.palm, 0.55f), mul(h.thumb, 0.83f))) : h.palm;
        q->flex = unit(cross(unit(sub(end, q->at.p[0])), faces));
        q->thick = 0.008f * h.long_ / 0.086f;
    }
    Flags slot = fingers_slots(m, f, joint, h.digits);
    const Mesh *mesh = &f->mesh;
    const Layer *l = mesh_layer(mesh, "part");
    const Ids *part = l && l->data.kind == OF_U32 ? &l->data.u32 : NULL;
    Ids mine = {0};
    SIZED(m, mine, mesh->at.n);
    FILL(mine, UINT32_MAX);
    for (size_t t = 0; t < faces_of(mesh); t++) {
        if (part && among(but, AT(*part, t))) continue;
        uint32_t from = AT(mesh->from, t), n = AT(mesh->from, t + 1) - from;
        const uint32_t *v = SPAN(mesh->corners, from, n);
        bool all = n == 3;
        for (uint32_t k = 0; all && k < n; k++) {
            const Hang *on = &AT(f->skin, v[k]);
            float much = -0.f;
            for (int i = 0; i < HANGS; i++) much += AT(slot, on->c[i].bone) != NO_SLOT ? on->c[i].by : 0.f;
            all = much > 0.6f;
        }
        if (!all) continue;
        Tri tri;
        for (int k = 0; k < 3; k++) {
            uint32_t *own = &AT(mine, v[k]);
            if (*own == UINT32_MAX) *own = point(m, &h, &AT(f->skin, v[k]), &slot, sub(AT(mesh->at, v[k]), wrist));
            tri.v[k] = *own;
        }
        PUSH(m, h.tris, tri);
    }
    // Rigid things that hang on the hand alone are worn or held; the skin bends.
    for (size_t t = 0; t < h.tris.n; t++) {
        const uint32_t *v = h.tris.p[t].v;
        V3 a = h.skin.p[v[0]].p, d = cross(sub(h.skin.p[v[1]].p, a), sub(h.skin.p[v[2]].p, a));
        for (int k = 0; k < 3; k++) h.skin.p[v[k]].out = add(h.skin.p[v[k]].out, d);
    }
    for (size_t i = 0; i < h.skin.n; i++) h.skin.p[i].out = unit(h.skin.p[i].out);
    sort(m, &h);
    *out = h;
    return true;
}

bool fingers_has_fingers(const Hand *h) { return h->digits[1].is || h->digits[2].is || h->digits[3].is || h->digits[4].is; }
bool fingers_straight(const Hand *h) {
    float all = -0.f;
    int n = 0;
    for (int d = 1; d < 5; d++) if (h->digits[d].is) { const float *r = h->digits[d].rest; all += r[0] + r[2] + r[3]; n++; }
    return n && all / (float)n < 42.f;
}
void fingers_turns(const Hand *h, size_t digit, const float to[5], Quat out[3]) {
    const Finger *f = &SPOT(h->digits, digit);
    out[0] = out[1] = out[2] = STILL;
    if (!f->is) return;
    float d[5], s = h->side == 0 ? 1.f : -1.f;
    for (int k = 0; k < 5; k++) d[k] = to[k] - f->rest[k];
    if (digit == 0) {
        V3 along = unit(sub(AT(f->at, 1), AT(f->at, 0)));
        Quat in = turn_by(mul(h->palm, -s), d[1]);
        V3 lift = unit(cross(quat_turn(in, along), h->palm));
        out[0] = quat_mul(turn_by(lift, d[0]), quat_mul(in, turn_by(mul(along, s), d[2])));
        out[1] = turn_by(f->flex, d[3]);
        out[2] = turn_by(f->flex, d[4]);
        return;
    }
    // Spread is away from the middle finger, on the thumb's side and on the other. As they close they lean to the middle one, as fingers do
    // that point to the root of the thumb: straight down they would stand apart.
    static const float LEANS[5] = {0.f, 7.f, 0.f, 6.f, 12.f};
    float way = digit == 1 || digit == 2 ? 1.f : -1.f, shut = clamp01f((d[0] - 30.f) / 55.f);
    float lean = LEANS[digit] * shut * shut * (3.f - 2.f * shut) * signf(dot(cross(h->ahead, h->palm), mul(h->thumb, -way)));
    out[0] = quat_mul(turn_by(h->ahead, lean), quat_mul(turn_by(mul(h->palm, -s * -way), d[1]), turn_by(f->flex, d[0])));
    out[1] = turn_by(f->flex, d[2]);
    out[2] = turn_by(f->flex, d[3]);
}
HandMoves fingers_moves(const Hand *h, const Digits *d) {
    HandMoves o;
    for (int i = 0; i < SLOTS; i++) o.c[i] = TRS_HERE;
    for (size_t k = 0; k < 5; k++) {
        const Finger *f = &h->digits[k];
        if (!f->is) continue;
        Quat q[3];
        fingers_turns(h, k, d->c[k], q);
        Trs m = TRS_HERE;
        for (size_t i = 0; i < 3 && i < f->joints.n; i++) {
            V3 p = AT(f->at, i);
            Trs own = {sub(p, quat_turn(q[i], p)), q[i], v3(1.f, 1.f, 1.f)};
            m = trs_then(&m, &own);
            o.c[1 + k * 3 + i] = m;
        }
    }
    return o;
}
V3 fingers_point(const Hand *h, size_t i, const HandMoves *m) {
    const HandPoint *p = &AT(h->skin, i);
    V3 o = mul(p->p, p->by[0].by);
    for (int k = 1; k < 4; k++) if (p->by[k].by > 0.f) o = add(o, mul(trs_point(&SPOT(m->c, p->by[k].slot), p->p), p->by[k].by));
    return o;
}
bool fingers_tip(const Hand *h, size_t digit, const HandMoves *m, V3 *at, V3 *feels) {
    const Finger *f = &SPOT(h->digits, digit);
    if (!f->is) return false;
    size_t n = f->joints.n;
    const Trs *by = &SPOT(m->c, digit * 3 + n);
    V3 a = AT(f->at, n - 1), b = AT(f->at, n), way = unit(cross(f->flex, unit(sub(b, a))));
    *at = trs_point(by, add(lerp(a, b, 0.62f), mul(way, f->thick)));
    *feels = quat_turn(by->r, way);
    return true;
}
void fingers_onto(const Hand *h, const Figure *f, Pose rest, Pose p, const Digits *d, const float by[5]) {
    for (size_t k = 0; k < 5; k++) {
        const Finger *q = &h->digits[k];
        if (!q->is || by[k] <= 0.f) continue;
        Quat turns[3];
        fingers_turns(h, k, d->c[k], turns);
        for (size_t i = 0; i < 3 && i < q->joints.n; i++) {
            size_t j = q->joints.p[i];
            Quat r = AT(rest, j).r, own = quat_norm(quat_mul(AT(f->joints, j).rest.r, quat_mul(quat_inv(r), quat_mul(turns[i], r))));
            AT(p, j).r = by[k] >= 1.f ? own : quat_slerp(AT(p, j).r, own, by[k]);
        }
    }
}

// ---- open skin
typedef struct { uint32_t c[6]; } EdgeKey;
static EdgeKey edge_key(const Tri3 *t, int i) {
    EdgeKey a, b;
    memcpy(a.c, &t->p[i], 12);
    memcpy(a.c + 3, &t->p[(i + 1) % 3], 12);
    int k = 0;
    while (k < 2 && a.c[k] == a.c[k + 3]) k++;
    if (a.c[k] <= a.c[k + 3]) return a;
    memcpy(b.c, a.c + 3, 12);
    memcpy(b.c + 3, a.c, 12);
    return b;
}
typedef struct { EdgeKey key; uint32_t n; } EdgeSeen;
LIST(EdgeSeen, EdgesSeen);
static EdgeSeen *seen(EdgesSeen *t, const EdgeKey *k) {
    uint64_t h = 14695981039346656037u;
    for (int i = 0; i < 6; i++) h = (h ^ k->c[i]) * 1099511628211u;
    size_t at = (size_t)(h ^ h >> 29) & (t->n - 1);
    while (t->p[at].n && memcmp(&t->p[at].key, k, sizeof *k)) at = (at + 1) & (t->n - 1);
    return &t->p[at];
}
Side side_new(Mem *m, Tri3s tris) {
    Side o = {.tree = bvh_new(m, tris, 1)};
    Mem own;
    mem_open(&own);
    EdgesSeen t = {0};
    size_t room = 16;
    while (room < tris.n * 6) room *= 2;
    SIZED(&own, t, room);
    for (size_t i = 0; i < o.tree.tris.n; i++) for (int k = 0; k < 3; k++) { EdgeKey e = edge_key(&o.tree.tris.p[i], k); EdgeSeen *s = seen(&t, &e); s->key = e; s->n++; }
    SIZED(m, o.rim, o.tree.tris.n * 3);
    for (size_t i = 0; i < o.tree.tris.n; i++) for (int k = 0; k < 3; k++) { EdgeKey e = edge_key(&o.tree.tris.p[i], k); o.rim.p[i * 3 + (size_t)k] = seen(&t, &e)->n < 2; }
    mem_close(&own);
    return o;
}
Side side_hand(Mem *m, const Hand *h, const HandMoves *by, uint32_t slots, const Trs *to) {
    V3s at = {0};
    Tri3s tris = {0};
    SIZED(m, at, h->skin.n);
    for (size_t i = 0; i < at.n; i++) { V3 p = fingers_point(h, i, by); at.p[i] = to ? trs_point(to, p) : p; }
    for (size_t i = 0; i < h->tris.n; i++) {
        const uint32_t *v = h->tris.p[i].v;
        bool all = true;
        for (int k = 0; k < 3; k++) all &= slots >> fingers_most(&h->skin.p[v[k]]) & 1;
        if (all) PUSH(m, tris, (Tri3){{at.p[v[0]], at.p[v[1]], at.p[v[2]]}});
    }
    return side_new(m, tris);
}
bool side_over(const Side *s, V3 p, V3 d, float above, float most, float *out) {
    Hit h;
    if (!s->tree.tris.n || !bvh_ray(&s->tree, add(p, mul(d, -above)), d, above + most, &h)) return false;
    *out = h.t - above;
    return true;
}
bool side_far(const Side *s, V3 p, float most, float *out) {
    Near n;
    if (!s->tree.tris.n || !bvh_nearest(&s->tree, p, most, &n)) return false;
    const V3 *t = AT(s->tree.tris, n.tri).p;
    *out = n.d;
    if (dot(sub(p, n.at), cross(sub(t[1], t[0]), sub(t[2], t[0]))) >= 0.f) return true;
    for (size_t i = 0; i < 3; i++) {
        V3 e = sub(t[(i + 1) % 3], t[i]);
        if (AT(s->rim, n.tri * 3u + i) && len(cross(sub(n.at, t[i]), e)) < len(e) * 1e-5f + 1e-9f) return false;
    }
    *out = -n.d;
    return true;
}

// ---- the poses a hand takes by itself
const char *const fingers_READY[12] = {"relaxed", "open", "fist", "point", "claw", "flat", "salute", "hip", "thumb_up", "pray", "cup", "spread"};
/// A finger curls more than the one before it from the index out, as they do: at the knuckle, spread, at the second joint, at the third; the thumb.
static const struct { float c[4], spread[4], pip[4], dip[4], thumb[5]; } POSES[12] = {
    {{13.f, 19.f, 26.f, 33.f}, {-2.f, 0.f, -2.5f, -5.f}, {25.f, 30.f, 35.f, 39.f}, {11.f, 13.f, 15.f, 17.f}, {18.f, 8.f, 14.f, 11.f, 16.f}},
    {{-3.f, -4.f, -3.f, -1.f}, {6.f, 0.f, 5.f, 12.f}, {2.f, 0.f, 2.f, 6.f}, {0.f, 0.f, 0.f, 0.f}, {8.f, -14.f, 0.f, 0.f, -4.f}},
    {{86.f, 87.f, 88.f, 89.f}, {-4.f, 0.f, -4.f, -10.f}, {112.f, 109.f, 108.f, 107.f}, {75.f, 73.f, 72.f, 72.f}, {42.f, 26.f, 44.f, 40.f, 44.f}},
    {{4.f, 80.f, 84.f, 87.f}, {0.f, 0.f, -4.f, -10.f}, {6.f, 102.f, 104.f, 102.f}, {2.f, 54.f, 58.f, 58.f}, {42.f, 20.f, 40.f, 34.f, 40.f}},
    {{-14.f, -16.f, -14.f, -10.f}, {9.f, 0.f, 8.f, 18.f}, {52.f, 56.f, 56.f, 52.f}, {38.f, 42.f, 42.f, 38.f}, {28.f, -18.f, 18.f, 10.f, 38.f}},
    {{-8.f, -8.f, -8.f, -8.f}, {0.f, 0.f, 0.f, 1.f}, {-0.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 0.f}, {2.f, 8.f, 0.f, 0.f, 0.f}},
    {{-4.f, -4.f, -4.f, -4.f}, {-4.f, 0.f, -4.f, -9.f}, {2.f, 2.f, 2.f, 2.f}, {0.f, 0.f, 0.f, 0.f}, {10.f, 26.f, 10.f, 8.f, 10.f}},
    {{36.f, 40.f, 46.f, 52.f}, {2.f, 0.f, 2.f, 4.f}, {30.f, 34.f, 38.f, 42.f}, {14.f, 16.f, 18.f, 20.f}, {4.f, -22.f, 0.f, 6.f, 8.f}},
    {{84.f, 85.f, 86.f, 87.f}, {-4.f, 0.f, -4.f, -10.f}, {103.f, 104.f, 104.f, 102.f}, {54.f, 56.f, 58.f, 58.f}, {-6.f, -24.f, 0.f, -6.f, -10.f}},
    {{-6.f, -6.f, -6.f, -5.f}, {-4.f, 0.f, -4.f, -9.f}, {0.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 0.f}, {0.f, 14.f, 0.f, 4.f, 0.f}},
    {{22.f, 26.f, 28.f, 30.f}, {-3.f, 0.f, -3.f, -8.f}, {24.f, 28.f, 30.f, 32.f}, {14.f, 16.f, 18.f, 18.f}, {30.f, 18.f, 24.f, 10.f, 14.f}},
    {{-12.f, -12.f, -12.f, -12.f}, {15.f, 0.f, 13.f, 24.f}, {0.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 0.f}, {18.f, -26.f, 0.f, -6.f, -8.f}},
};
bool fingers_ready(const char *name, Digits *out) {
    for (int i = 0; i < 12; i++) {
        if (strcmp(name, fingers_READY[i])) continue;
        for (int d = 0; d < 5; d++) for (int k = 0; k < 5; k++)
            out->c[d][k] = d == 0 ? POSES[i].thumb[k] : k == 0 ? POSES[i].c[d - 1] : k == 1 ? POSES[i].spread[d - 1] : k == 2 ? POSES[i].pip[d - 1] : k == 3 ? POSES[i].dip[d - 1] : 0.f;
        return true;
    }
    return false;
}
Digits fingers_mix(const Digits *a, const Digits *b, float x) {
    Digits o;
    for (int d = 0; d < 5; d++) for (int k = 0; k < 5; k++) o.c[d][k] = a->c[d][k] + (b->c[d][k] - a->c[d][k]) * x;
    return o;
}
Digits fingers_resting(Mem *m, const Figure *f) {
    static const Digits HEAVY = {{{30.f, 14.f, 24.f, 18.f, 20.f}, {30.f, 0.f, 44.f, 24.f, 0.f}, {35.f, 0.f, 48.f, 26.f, 0.f}, {41.f, -1.f, 52.f, 28.f, 0.f}, {47.f, -3.f, 55.f, 30.f, 0.f}}};
    Digits usual;
    fingers_ready("relaxed", &usual);
    size_t wrist = rig_joint(f, "hand_l"), middle = rig_joint(f, "middle_01_l"), head = rig_joint(f, "head");
    if (wrist == NO_BONE || middle == NO_BONE || head == NO_BONE) return usual;
    // The palm beside a person's of that height.
    Pose g = rig_stands(m, f);
    float great = len(sub(g.p[middle].t, g.p[wrist].t)) / (0.0525f * mostf(fabsf(g.p[head].t.c[2]), 1e-3f));
    return fingers_mix(&usual, &HEAVY, clamp01f((great - 1.2f) / 0.3f));
}
void fingers_held_in(Digits *d) { for (int i = 0; i < 5; i++) for (int k = 0; k < 5; k++) d->c[i][k] = withinf(d->c[i][k], fingers_LEAST.c[i][k], fingers_MOST.c[i][k]); }
