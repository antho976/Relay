// src/rig/beast/coat.rs in C: what a beast is covered with, said of each place on it: which way its hair or its scales lie, how long and how
// thick they are. Paint, tufts and strands of fur all read it here, so that they lie the same way.
#include "beast/work.h"

static bool pawed(const BeastHide *h) { return h->plan.foot.is == FOOT_PAW; }
static bool toed(const BeastHide *h) { return h->plan.foot.is == FOOT_PAW || h->plan.foot.is == FOOT_TALON; }
static float full(const BeastHide *h) { return leastf(h->plan.fur, 1.f); }
static Whereabouts and_of(Whereabouts a, Whereabouts o, float k) { return (Whereabouts){a.over + o.over * k, a.down + o.down * k, a.tail + o.tail * k, a.along + o.along * k, a.head + o.head * k}; }

float beast_fluff(const BeastHide *h, V3s at, Tris tris) {
    float sum = -0.f;
    for (size_t t = 0; t < tris.n; t++) {
        V3 a = AT(at, AT(tris, t).v[0]), b = AT(at, AT(tris, t).v[1]), c = AT(at, AT(tris, t).v[2]), mid;
        for (int k = 0; k < 3; k++) mid.c[k] = (a.c[k] + b.c[k] + c.c[k]) / 3.f;
        sum += len(cross(sub(b, a), sub(c, a))) / 2.f * beast_stuffed(&h->plan, mid, beast_of_place(&h->head, mid));
    }
    return sum;
}

/// One more line that starts so far along the beast; answers how far along it ends. Only `along` is set here.
static float run(Mem *m, HideLines *out, float far, V3 a, V3 b, V3 off, V3 over, Whereabouts at0, Whereabouts at1) {
    at0.along = far;
    at1.along = far + len(sub(b, a));
    PUSH(m, *out, (HideLine){a, b, off, over, {at0, at1}});
    return at1.along;
}
static float headed(size_t i, size_t n) { return mostf(1.f - (float)i * 2.f / (float)(n - 1), 0.f); }
bool beast_hide(Mem *m, const RBeastRecipe *r, BeastHide *out, const char **why) {
    BeastPlan plan;
    if (!beast_plan(m, r, &plan, why)) return false;
    const BeastPlan *p = &plan;
    BeastHead h = beast_head(p);
    HideLines lines = {0};
    const V3 up = {{0.f, 0.f, 1.f}}, none = {{0.f, 0.f, 0.f}};
    const Whereabouts body = {.down = -1.f, .tail = -1.f};
    // From the nose back over the skull, down the neck to the shoulders, along the trunk.
    Whereabouts w0 = body, w1 = body;
    w0.head = w1.head = 1.f;
    float far = run(m, &lines, 0.f, beast_head_p(&h, 0.f, 1.f, 0.f), beast_head_p(&h, 0.f, 0.05f, 0.f), v3(0.f, 0.f, -0.15f), h.up, w0, w1);
    V3s neck = trunk_neck(m, p);
    for (size_t i = 0; i + 1 < neck.n; i++) {
        V3 a = AT(neck, neck.n - 2 - i), b = AT(neck, neck.n - 1 - i), d = sub(b, a);
        w0.head = headed(i, neck.n), w1.head = headed(i + 1, neck.n);
        far = run(m, &lines, far, b, a, v3(0.f, 0.15f, -0.55f), unit(v3(0.f, d.c[2], -d.c[1])), w0, w1);
    }
    float withers = far;
    for (size_t i = p->trunk.n; i-- > 1;) {
        const float *a = AT(p->trunk, i).c, *b = AT(p->trunk, i - 1).c;
        far = run(m, &lines, far, aside(a[0], a[1], 0.f), aside(b[0], b[1], 0.f), v3(0.f, 0.25f, -0.75f), up, body, body);
    }
    float rump = far;
    // One whose arms are its wings has no foreleg to be coloured as one.
    for (int s = plan_arms(p) ? 0 : 1; s < 2; s++) {
        const V3 *leg = s ? p->hind : p->fore + 1;
        far = s ? rump - 0.2f : withers;
        for (int i = 0; i < 4; i++) {
            w0 = w1 = body;
            w0.down = (float)i - 1.f, w1.down = (float)i;
            far = run(m, &lines, far, joint(leg[i]), joint(leg[i + 1]), none, v3(0.9f, 0.f, 0.45f), w0, w1);
        }
    }
    far = rump;
    for (size_t i = 0; i + 1 < p->tail.n; i++) {
        V3 a = aside(AT(p->tail, i).c[0], AT(p->tail, i).c[1], 0.f), b = aside(AT(p->tail, i + 1).c[0], AT(p->tail, i + 1).c[1], 0.f);
        float n = (float)(p->tail.n - 1);
        w0 = w1 = body;
        w0.tail = (float)i / n, w1.tail = (float)(i + 1) / n;
        far = run(m, &lines, far, a, b, v3(0.f, 0.f, -0.2f), unit(v3(0.f, a.c[2] - b.c[2], b.c[1] - a.c[1])), w0, w1);
    }
    if (beast_ear_long(&h) > 0.f) {
        V3 e = beast_ear_root(&h);
        w0 = body;
        w0.head = 1.f, w0.along = 0.1f;
        PUSH(m, lines, (HideLine){e, add(e, mul(beast_ear_axes(&h).c[0], beast_ear_long(&h))), none, up, {w0, w0}});
    }
    if (p->has_wing) {
        V3 arm[3];
        wing_arm(&p->wing, arm);
        w0 = body;
        w0.along = withers;
        for (int i = 0; i < 2; i++) PUSH(m, lines, (HideLine){arm[i], arm[i + 1], none, up, {w0, w0}});
    }
    *out = (BeastHide){.plan = plan, .head = h, .size = (float)r->height, .lines = lines, .crest = tufts_crest(m, p, &h)};
    return true;
}

typedef struct { float far, t; V3 off; } FromLine;
static FromLine from_line(V3 from, V3 to, V3 q) {
    V3 d = sub(to, from), e = sub(q, from);
    float t = withinf(dot(e, d) / mostf(dot(d, d), 1e-9f), 0.f, 1.f);
    V3 o = sub(e, mul(d, t));
    return (FromLine){len(o), t, o};
}
/// Which way hair lies at a place whose skin faces `n`, and where that is.
BeastLie beast_lie(const BeastHide *h, V3 q, V3 n) {
    enum { MOST = 64 };
    FromLine off[MOST];
    float side = q.c[0] < 0.f ? -1.f : 1.f, near = FLT_MAX, all = 0.f;
    q = left_of(q);
    n = v3(n.c[0] * side, n.c[1], n.c[2]);
    if (h->lines.n > MOST) give_up("a beast of more than 64 lines");
    for (size_t i = 0; i < h->lines.n; i++) {
        off[i] = from_line(AT(h->lines, i).from, AT(h->lines, i).to, q);
        near = leastf(near, off[i].far);
    }
    V3 sum = v3(0.f, 0.f, 0.f);
    Whereabouts at = {0};
    // Over and under go softly from one line to the next, and the top of a leg is still the body's side.
    float of[2] = {0.f, 0.f}, weigh[2] = {1e-9f, 1e-9f};
    for (size_t i = 0; i < h->lines.n; i++) {
        const HideLine *l = &AT(h->lines, i);
        const FromLine *o = &off[i];
        float over = dot(o->off, l->over), k = expf(-(o->far - near) / 0.045f);
        int leg = l->at[0].down > -1.f || l->at[1].down > -1.f;
        of[leg] += k * over / mostf(o->far, 1e-6f);
        weigh[leg] += k;
        k = (o->far - near) / 0.022f;
        if (k > 9.f) continue;
        k = expf(-k);
        // On its sides hair falls off the line; on top and under it, it follows it.
        sum = add(sum, mul(add(unit(sub(l->to, l->from)), mul(l->off, fabsf(n.c[0]))), k));
        Whereabouts w = and_of(and_of((Whereabouts){0}, l->at[0], 1.f - o->t), l->at[1], o->t);
        w.over = over / mostf(o->far, 1e-6f);
        at = and_of(at, w, k);
        all += k;
    }
    V3 flat_ = sub(sum, mul(n, dot(sum, n)));
    if (len(flat_) < 1e-4f) flat_ = sub(v3(0.f, 0.f, -1.f), mul(n, -n.c[2]));
    V3 w = unit(flat_);
    at = and_of((Whereabouts){0}, at, 1.f / mostf(all, 1e-9f));
    float leg = ease((at.down + 0.75f) / 0.65f), body = of[0] / weigh[0], out = of[1] / weigh[1];
    // What bulges out at a shoulder or a haunch is its side, however low it lies.
    float bulge = ease(2.f * weigh[1] / (weigh[0] + weigh[1]) - 0.4f);
    body = body + (mostf(body, 0.35f * out) - body) * bulge;
    at.over = body * (1.f - leg) + out * leg;
    return (BeastLie){v3(w.c[0] * side, w.c[1], w.c[2]), at};
}

static float thick_at(const BeastHide *h, V3 q) { return beast_coat_at(&h->plan, q, beast_of_place(&h->head, q)); }
static bool fringed(const BeastHide *h) { return pawed(h) && !(h->plan.skull.fang < 0.01f); }
/// On the edge of a furred ear hair grows out over it, or it would be cut out of tin: how much, and which way.
static EarRim rim(const BeastHide *h, V3 q) {
    if (!fringed(h)) return (EarRim){0};
    EarRim r = beast_ear_rim(&h->head, q);
    r.much = r.much * full(h);
    return r;
}
/// How much of the long hair that fills an ear grows at a place.
float beast_tuft(const BeastHide *h, V3 q) { return fringed(h) ? beast_ear_tuft(&h->head, q) : 0.f; }

BeastHair beast_hair(const BeastHide *h, V3 p, V3 n) {
    V3 q = mul(p, 1.f / h->size), t = beast_of_place(&h->head, q);
    // In an ear it stands up from the root and across the hollow, off the skin; round its edge it is a fringe.
    float ear = pawed(h) ? beast_in_ear(&h->head, q) : 0.f;
    // As high over the skin as the coat was meant to be, which the skin lies deeper in. No hair of a paw's owner lies flat on it.
    float high = 2.f * thick_at(h, q) - beast_stuffed(&h->plan, q, t) + (0.011f * ear + 0.030f * beast_tuft(h, q)) * full(h), least_ = pawed(h) ? 0.0034f * full(h) : 0.f;
    // A ruff stands out from the cheeks, or a head seen from before is a smooth disc before its neck.
    high = high * (1.f + beast_ruff(&h->plan, t)) * beast_open(h, q);
    return (BeastHair){beast_way(h, q, n), beast_long(h, p), mostf(high, least_) * h->size};
}
V3 beast_way(const BeastHide *h, V3 q, V3 n) {
    V3 own = beast_lie(h, q, n).way;
    // And hangs, more than what lies on the skull does.
    float ruff = beast_ruff(&h->plan, beast_of_place(&h->head, q));
    if (ruff > 0.f) {
        V3 w = add(own, mul(h->head.up, -0.55f * ruff));
        own = unit(sub(w, mul(n, dot(w, n))));
    }
    float ear = pawed(h) ? beast_in_ear(&h->head, q) : 0.f;
    EarRim r = rim(h, q);
    if (r.much > 0.f) own = unit(add(mul(own, 1.f - r.much), mul(r.way, r.much)));
    if (ear <= 0.f) return own;
    Axes3 e = beast_ear_axes(&h->head);
    V3 d = sub(left_of(q), beast_ear_root(&h->head));
    // From either edge toward the middle and up.
    V3 to = sub(e.c[0], mul(e.c[1], 0.7f * withinf(dot(d, e.c[1]) / 0.03f, -1.f, 1.f)));
    ear = ear * (1.f - r.much);
    return unit(add(mul(own, 1.f - ear), mul(v3(to.c[0] * (q.c[0] < 0.f ? -1.f : 1.f), to.c[1], to.c[2]), ear)));
}
/// How long it is there. Hair lies: it is longer than its coat is thick, the more the shorter it is.
float beast_long(const BeastHide *h, V3 p) {
    V3 q = mul(p, 1.f / h->size);
    float toe = h->plan.foot.toe, in_ear = beast_in_ear(&h->head, q);
    // Short on a paw, or it is a mitten; and an ear has its own, that fills it.
    float paw = toed(h) ? 0.60f + 0.40f * ease((q.c[2] - 1.8f * toe) / (3.f * toe)) : 1.f, ear = pawed(h) ? 0.022f * in_ear * full(h) : 0.f;
    float long_ = mostf((thick_at(h, q) * 1.9f + 0.012f * full(h) + ear) * paw, 0.004f);
    // In the hollow of an ear it is no longer than what is baked: strips there would be holes with hair round them. What fills it stands along
    // its edges and reaches over.
    float hollow = ease((in_ear - 0.03f) / 0.15f);
    return mostf(mostf(long_ + (leastf(long_, 0.028f) - long_) * hollow, 0.036f * rim(h, q).much), 0.080f * beast_tuft(h, q) * full(h)) * beast_open(h, q) * h->size;
}
/// How far off the nose's middle a place in the head's own shares is: 1 at the edge of its leather.
static float off_nose(const BeastHide *h, V3 t) {
    const float *n = h->head.of.nose;
    return sqrtf(sq(t.c[0] / (n[2] * 1.18f)) + sq((t.c[2] - n[1]) / (n[3] * 1.22f)) + sq((t.c[1] - n[0] - 0.012f) / 0.062f));
}
/// How near the bare edge of an eye or a nose hair is cropped, or it would hang over what it grows round: 1 away from them.
float beast_open(const BeastHide *h, V3 q) {
    if (h->plan.skull.ear_size[0] <= 0.f) return 1.f;
    const BeastHead *d = &h->head;
    V3 e = beast_at_eye(d, q), t = beast_of_place(d, q);
    float ball = beast_ball(d), eye = e.c[2] < 0.f || len(e) > 3.6f * ball ? 1.f : 0.32f + 0.68f * ease(-beast_in_eye(d, q) / (1.5f * ball));
    float nose = t.c[1] < 0.6f ? 1.f : 0.42f + 0.58f * ease((off_nose(h, t) - 1.f) / 1.6f), lips = 1.f;
    // The upper lip's hair is short to its edge, or the mouth is grown over.
    if (!(t.c[1] < beast_corner(d) - 0.02f || t.c[1] > 1.05f || fabsf(t.c[0]) > 0.3f)) {
        float off = t.c[2] - beast_lips_at(d, withinf(t.c[1], beast_corner(d), 1.f));
        lips = 0.34f + 0.66f * ease((fabsf(off) - 0.006f) / (off > 0.f ? 0.055f : 0.035f));
    }
    return leastf(leastf(eye, nose), lips);
}
/// How much closer hair stands than on a flank, by how short it is and how near it is looked at: 1 on the body, more on a face, most round what
/// is bare there.
float beast_close(const BeastHide *h, V3 q) {
    if (h->plan.skull.ear_size[0] <= 0.f) return 1.f;
    V3 t = beast_of_place(&h->head, q);
    if (fabsf(t.c[0]) > 0.6f || fabsf(t.c[2]) > 1.f) return 1.f;
    float ear = mostf(beast_in_ear(&h->head, q) * 0.6f, beast_ear_rim(&h->head, q).much);
    return 1.f + mostf(2.6f * ease((t.c[1] - 0.12f) / 0.25f), 1.8f * ear) + 2.4f * (1.f - beast_open(h, q)) / 0.6f;
}
/// Between two toes of a paw: 1 in the furrow there.
float beast_between(const BeastHide *h, V3 q) {
    const BeastPlan *p = &h->plan;
    if (!pawed(h) || q.c[2] > 3.4f * p->foot.toe) return 0.f;
    bool furred = p->skull.ear_size[0] > 0.f;
    float most_ = 0.f;
    for (int i = 0; i < 2; i++) {
        V3 k = joint(i ? p->hind[3] : p->fore[4]), t = joint(i ? p->hind[4] : p->fore[5]);
        float on = (k.c[1] - q.c[1]) / mostf(k.c[1] - t.c[1], 1e-4f);
        float x = (fabsf(q.c[0]) - k.c[0] - (t.c[0] - k.c[0]) * withinf(on, 0.f, 1.f)) / (p->foot.wide * (i ? 0.94f : 1.f) * trunk_apart(on, furred));
        most_ = mostf(most_, ease(1.f - fabsf(x - withinf(roundf(x), -1.f, 1.f)) / 0.20f) * ease((on - (furred ? 0.68f : 0.28f)) / 0.25f) * ease((1.35f - on) / 0.2f));
    }
    return most_;
}
Row2 beast_leather(const BeastHide *h, V3 q) {
    const BeastHead *d = &h->head;
    V3 t = beast_of_place(d, q);
    // A trunk is skin like the rest of it, from the lip's end on, and so is an ear so large that it lies over the cheek.
    const bool trunked = d->of.snout.n > 0;
    if (t.c[1] < 0.2f || fabsf(t.c[0]) > 0.8f || fabsf(t.c[2]) > 1.f || (trunked && (t.c[1] > beast_front(d) || fabsf(t.c[0]) > beast_side(d, t.c[1], t.c[2]) + 0.05f))) return (Row2){{0.f, 0.f}};
    bool nosed = !trunked && h->plan.skull.ear_size[0] > 0.f && h->plan.foot.is != FOOT_HOOF;
    float nt = d->of.nose[0], nu = d->of.nose[1], corner = beast_corner(d);
    // Down from the nose to the lip runs its cleft.
    float cleft = t.c[1] > nt - 0.03f && t.c[2] < nu && t.c[2] > beast_lips_at(d, t.c[1]) ? ease((0.012f - fabsf(t.c[0])) / 0.006f) : 0.f;
    float nose = nosed ? mostf(ease((1.06f - off_nose(h, t)) / 0.10f), cleft) : 0.f;
    // The black of the lips: more of it on a dog's lower one than on the upper, and most by the corner.
    float line = beast_lips_at(d, withinf(t.c[1], corner, 1.f)), own = nosed ? (t.c[2] < line ? 0.0065f : 0.0025f) + 0.006f * ease((corner + 0.16f - t.c[1]) / 0.16f) : 0.008f;
    // Behind the corner it runs out to a point.
    if (nosed) own = own * ease((t.c[1] - corner + 0.010f) / 0.050f);
    float lips = t.c[1] > corner - 0.022f ? ease(1.f - (fabsf(t.c[2] - line) - own) / (nosed ? 0.007f : 0.016f)) * ease((t.c[1] - corner + 0.022f) / 0.022f) : 0.f;
    return (Row2){{nose, lips}};
}
/// Where no hair grows, 1: nose, lips, the rims of the eyes, the soles.
float beast_bare(const BeastHide *h, V3 p) {
    const BeastHead *d = &h->head;
    V3 q = mul(p, 1.f / h->size), e = beast_at_eye(d, q);
    float ball = beast_ball(d), lid = e.c[2] < 0.f || len(e) > 3.f * ball ? 0.f : ease(1.4f + beast_in_eye(d, q) / (ball * (d->of.ball < 0.045f ? 0.09f : 0.16f)));
    Row2 l = beast_leather(h, q);
    return mostf(h->worn ? h->worn(h->tack, p) : 0.f, mostf(mostf(mostf(l.c[0], l.c[1]), lid), ease((0.009f - q.c[2]) / 0.006f)));
}

// ---- hair that hangs
enum { DOCK = 32 };
/// The line down the middle of a tail and of the hair that goes on past its end; `n` of its places are the tail's.
static size_t dock(const BeastHide *h, V3 out[DOCK]) {
    size_t n = h->plan.tail.n, all = n + h->plan.brush.n;
    if (all > DOCK) give_up("a tail of more than 32 places");
    for (size_t i = 0; i < n; i++) out[i] = aside(AT(h->plan.tail, i).c[0], AT(h->plan.tail, i).c[1], 0.f);
    for (size_t i = n; i < all; i++) out[i] = AT(h->plan.brush, i - n);
    return all;
}
/// The place on a line nearest to one: which piece of it, how far along that, and the way from it.
typedef struct { size_t i; float t; V3 off; } OnLine;
static OnLine nearest(const V3 *line, size_t step, size_t n, V3 p) {
    OnLine best = {0, 0.f, v3(FLT_MAX, FLT_MAX, FLT_MAX)};
    float far = FLT_MAX;
    for (size_t i = 0; i + 1 < n; i++) {
        FromLine o = from_line(line[i * step], line[(i + 1) * step], p);
        if (o.far < far) far = o.far, best = (OnLine){i, o.t, o.off};
    }
    return best;
}
bool beast_hangs(const BeastHide *h, V3 p, LongHair *out) {
    const BeastPlan *pl = &h->plan;
    const BeastHead *d = &h->head;
    float size = h->size;
    V3 q = mul(p, 1.f / size);
    if (pl->brush.n) {
        V3 mid[DOCK];
        size_t all = dock(h, mid);
        OnLine o = nearest(mid, 1, pl->tail.n, q);
        if (len(o.off) < mostf(AT(pl->tail, o.i).c[2], AT(pl->tail, o.i + 1).c[2]) * 1.6f) {
            float rest = -0.f, much = 0.45f * ease(((float)o.i + o.t) / 0.35f - 0.1f);
            // A cow's tail is bare as its flank to near its end, and has a switch there; a horse's is hair from the dock on.
            const bool switch_ = pl->kind->gait != NULL;
            if (switch_) much = 0.45f * ease((((float)o.i + o.t) / (float)(pl->tail.n - 1) - 0.55f) / 0.20f);
            for (size_t i = o.i + 1; i + 1 < all; i++) rest += len(sub(mid[i + 1], mid[i]));
            float left = len(sub(mid[o.i + 1], mid[o.i])) * (1.f - o.t) + rest;
            V3 along = unit(sub(mid[o.i + 1], mid[o.i]));
            *out = (LongHair){much, left * 1.04f * size, unit(add(mul(unit(o.off), switch_ ? 0.30f : 0.55f), along)), 0.05f * size, 0.004f * size, v3(0.f, 0.05f, -1.f), true};
            return much > 0.f;
        }
    }
    V3 t = beast_of_place(d, q);
    if (d->of.beard > 0.f && t.c[1] > beast_front(d) - 0.32f && t.c[1] < beast_front(d) + 0.02f && fabsf(t.c[0]) < 0.075f && t.c[2] < beast_lips_at(d, t.c[1]) - 0.035f && t.c[2] > -0.45f) {
        float on = (t.c[1] - beast_front(d) + 0.17f) / 0.15f, much = ease((0.075f - fabsf(t.c[0])) / 0.03f) * ease((1.f - on * on) * 2.f);
        *out = (LongHair){much, plan_beard(pl) * (1.f - 5.f * fabsf(t.c[0])) * (1.f - 0.3f * on * on) * size, unit(v3(0.6f * t.c[0], -0.10f, -1.f)), 0.02f * size, 0.004f * size, unit(v3(t.c[0], 0.12f, -1.f)), false};
        return much > 0.f;
    }
    if (pl->mane <= 0.f) return false;
    if (t.c[2] > 0.f && fabsf(t.c[0]) < 0.06f && t.c[1] >= -0.005f && t.c[1] < 0.09f) {
        float much = ease((0.06f - fabsf(t.c[0])) / 0.015f) * ease((t.c[1] + 0.005f) / 0.01f) * ease((0.09f - t.c[1]) / 0.02f);
        *out = (LongHair){much, pl->mane * 0.56f * (1.f - 5.f * fabsf(t.c[0])) * size, unit(add(mul(d->ahead, 0.7f), mul(d->up, 0.6f))), 0.030f * size, 0.007f * size, unit(v3(t.c[0] * 1.6f, -0.16f, -1.f)), false};
        return much > 0.f;
    }
    // None down the middle of its face.
    if (t.c[1] > 0.05f && t.c[2] > -0.5f) return false;
    OnLine o = nearest(&AT(h->crest, 0).at, 2, h->crest.n, q);
    V3 over = unit(add(mul(AT(h->crest, o.i).over, 1.f - o.t), mul(AT(h->crest, o.i + 1).over, o.t)));
    float x = ((float)o.i + o.t) / (float)(h->crest.n - 1);
    if (dot(o.off, over) <= 0.02f || fabsf(o.off.c[0]) > 0.014f || (o.i == 0 && o.t <= 0.f)) return false;
    float much = ease((0.014f - fabsf(o.off.c[0])) / 0.005f) * ease((x - 0.02f) / 0.06f) * ease((1.02f - x) / 0.04f);
    // Nearly all of it lies to one side.
    float side = o.off.c[0] < -0.0085f ? -1.f : 1.f;
    *out = (LongHair){much, pl->mane * (0.45f + 0.55f * ease(x * 3.2f)) * (0.72f + 0.28f * ease((1.f - x) * 6.f)) * 1.05f * size, unit(add(mul(over, 0.62f), v3(0.75f * side, 0.f, 0.f))),
        0.026f * size, 0.010f * size, unit(v3(0.10f * side, 0.12f, -1.f)), false};
    return much > 0.f;
}
/// The way hair that hangs goes on from a place it has come to, in metres.
V3 beast_falls(const BeastHide *h, V3 p, const LongHair *own) {
    if (!own->tail) return own->fall;
    V3 mid[DOCK];
    size_t all = dock(h, mid), n = h->plan.tail.n;
    OnLine o = nearest(mid, 1, all, mul(p, 1.f / h->size));
    if (o.i + 2 == all && o.t >= 1.f) return own->fall;
    // Along the tail and what goes on from it, no further off it than its bush is wide.
    float far = len(o.off), wide = h->plan.bushy * (1.f - 0.72f * ease(((float)o.i + o.t - (float)n + 1.f) / (float)(all - n > 1 ? all - n : 1)));
    return unit(add(unit(sub(mid[o.i + 1], mid[o.i])), mul(o.off, -withinf(far - wide, -0.5f * wide, wide) / mostf(far * mostf(wide, 1e-3f), 1e-6f) * 0.6f)));
}
static float small(V3 q, V3 at, float r, float k) { return k + (1.f - k) * ease(len(sub(q, at)) / r - 0.35f); }
/// How large a scale is at a place, in metres: large on the back, small on the face and round the joints.
float beast_scale(const BeastHide *h, V3 p) {
    static const float FORE[4] = {0.16f, 0.13f, 0.11f, 0.12f}, HIND[4] = {0.10f, 0.15f, 0.12f, 0.12f};
    const BeastPlan *pl = &h->plan;
    V3 q = mul(left_of(p), 1.f / h->size);
    float s = 1.f;
    for (int i = 0; i < 4; i++) {
        if (plan_arms(pl)) s = leastf(s, small(q, joint(pl->fore[1 + i]), FORE[i], 0.42f));
        s = leastf(s, small(q, joint(pl->hind[i]), HIND[i], 0.42f));
    }
    for (size_t i = 0; i < pl->tail.n; i++) { V3 t = AT(pl->tail, i); if (len(sub(q, aside(t.c[0], t.c[1], 0.f))) < t.c[2] * 1.6f) s = leastf(s, withinf(t.c[2] / 0.10f, 0.25f, 1.f)); }
    V3 at = beast_of_place(&h->head, q);
    s = leastf(s, 0.34f + 0.66f * mostf(ease((0.05f - at.c[1]) / 0.55f + 0.2f), at.c[0] > 0.6f || fabsf(at.c[2]) > 0.8f ? 1.f : 0.f));
    // Broad plates down the middle of the back.
    s *= 1.f + 0.8f * ease(1.f - q.c[0] / 0.055f);
    return s * 0.0175f * h->size;
}
