// A bird put together: its skin, wings, tail and loose feathers, and what is hard on it: beak, eyes, legs, claws, comb.
#include "bird/work.h"
#include "human/head.h"
#include "beast/beast.h"

static const V3 NONE = {{0.f, 0.f, 0.f}};
void bird_tube(Mem *m, Rind *to, TubeRings rings, V3 over, size_t sides) {
    const uint32_t first = (uint32_t)to->at.n, n = (uint32_t)sides, last = (uint32_t)rings.n - 1;
    for (size_t i = 0; i < rings.n; i++) {
        const TubeRing *r = &AT(rings, i);
        const V3 along = unit(sub(AT(rings, i < last ? i + 1 : last).at, AT(rings, i ? i - 1 : 0).at)), up = unit(sub(over, mul(along, dot(over, along)))), out = cross(up, along);
        for (size_t k = 0; k < sides; k++) {
            const float a = (float)k / (float)sides * TAU_F, s = sinf(a), c = cosf(a);
            PUSH(m, to->at, add(r->at, add(mul(out, c * r->side), mul(up, s * (s > 0.f ? r->over : r->under)))));
        }
    }
    for (uint32_t i = 0; i < last; i++) for (uint32_t k = 0; k < n; k++) {
        const uint32_t a = first + i * n + k, b = first + i * n + (k + 1) % n, c = b + n, d = a + n;
        PUSH(m, to->tris, (Tri){{a, b, c}}); PUSH(m, to->tris, (Tri){{a, c, d}});
    }
    const uint32_t a = (uint32_t)to->at.n, b = a + 1, e = first + last * n;
    PUSH(m, to->at, AT(rings, 0).at);
    PUSH(m, to->at, AT(rings, last).at);
    for (uint32_t k = 0; k < n; k++) { PUSH(m, to->tris, (Tri){{a, first + (k + 1) % n, first + k}}); PUSH(m, to->tris, (Tri){{b, e + k, e + (k + 1) % n}}); }
}

typedef struct { Mem *m; const BirdPlan *p; SkelBones bones; Ids other; float fine; uint32_t seed; unsigned threads; Human out; } Making;
static uint16_t id(const Making *k, const char *n) { return bird_id(&k->bones, n); }
static size_t some(const Making *k, float n, size_t least_) { const size_t x = place((double)roundf(n * k->fine)); return x > least_ ? x : least_; }
/// Goes behind what the part has; all of it hangs alike.
static void hung(Making *k, BirdPart *to, Shares on) {
    while (to->hang.n < to->skin.at.n) PUSH(k->m, to->hang, on);
    while (to->up.n < to->skin.at.n) PUSH(k->m, to->up, NONE);
}
static Shares one(Making *k, const char *bone) { Shares o = {0}; PUSH(k->m, o, (Share){id(k, bone), 1.f}); return o; }
static Shares two(Making *k, const char *a, const char *b, float t) {
    Shares o = {0};
    if (t < .996f) PUSH(k->m, o, (Share){id(k, a), 1.f - t});
    if (t > .004f) PUSH(k->m, o, (Share){id(k, b), t});
    return o;
}
/// A group of its own; `both`: with its mirror, whose left bones are right ones.
static void put(Making *k, BirdPart *x, const char *mat, bool both) {
    Mem *m = k->m;
    if (!x->skin.at.n) return;
    if (both) {
        const size_t n = x->skin.at.n, many = x->skin.tris.n;
        for (size_t v = 0; v < n; v++) {
            const V3 p = AT(x->skin.at, v), u = AT(x->up, v);
            const Shares of = AT(x->hang, v);
            Shares o = {0};
            for (size_t i = 0; i < of.n; i++) PUSH(m, o, (Share){(uint16_t)AT(k->other, AT(of, i).bone), AT(of, i).by});
            PUSH(m, x->skin.at, other_side(p)); PUSH(m, x->up, other_side(u)); PUSH(m, x->hang, o);
            if (x->still.n) { const Six s = AT(x->still, v); PUSH(m, x->still, s); }
        }
        for (size_t t = 0; t < many; t++) { const Tri a = AT(x->skin.tris, t); PUSH(m, x->skin.tris, (Tri){{a.v[0] + (uint32_t)n, a.v[2] + (uint32_t)n, a.v[1] + (uint32_t)n}}); }
    }
    Words mats = {0};
    SIZED(m, mats, x->skin.tris.n);
    FILL(mats, mat);
    PUSH(m, k->out.parts, (HumanGroup){.at = x->skin.at, .tris = x->skin.tris, .mats = mats, .hang = x->hang, .up = x->up, .still = x->still});
}

// ---- its skin, and the feathers that stand off it
typedef struct { const Making *k; const FleshField *f; Rind s; V3s up; } Facing;
static void face_some(void *of, size_t a, size_t to) { Facing *w = of; for (size_t i = a; i < to; i++) AT(w->up, i) = unit(flesh_slope(w->f, AT(w->s.at, i), .003f)); }
/// Where the eyes are the skin goes round them in an even rim, whatever the skull does there.
static void set_round_eyes(const BirdPlan *p, Rind *s) {
    const V3 eye = bird_eye(p);
    const float b = p->ball;
    for (size_t i = 0; i < s->at.n; i++) {
        V3 *q = &AT(s->at, i);
        const bool right = q->c[0] < 0.f;
        const V3 d = sub(right ? other_side(*q) : *q, eye);
        const float h = dot(d, p->look), r = len(sub(d, mul(p->look, h)));
        if (h < -2.f * b || r > 1.9f * b) continue;
        const float want = b * (.25f + .40f * ease((r / b - .80f) / .25f)), by = (1.f - ease((r / b - 1.12f) / .78f)) * (1.f - ease((-h / b - .5f) / 1.4f));
        const V3 to = add(add(eye, d), mul(p->look, (want - h) * by));
        *q = right ? other_side(to) : to;
    }
}
static void put_skin(Making *k, const FleshField *f, Rind s) {
    Facing w = {k, f, s, {0}};
    SIZED(k->m, w.up, s.at.n);
    share(s.at.n, 256, k->threads, face_some, &w);
    BirdPart x = {.skin = s, .up = w.up};
    for (size_t i = 0; i < s.at.n; i++) { const Shares on = bird_hold(k->m, k->p, &k->bones, AT(s.at, i)); PUSH(k->m, x.hang, on); }
    put(k, &x, "Plumage", false);
}
/// One lying on the skin: `from` to `to` is how far it stands off at its root and at its tip.
static void lay(Making *k, const FleshField *f, BirdPart *to, V3 at, V3 way, float long_, float wide_, float from, float off, BirdZone zone, uint32_t number, size_t rows, Shares on) {
    Quill x = {.wide = wide_, .lead = .5f, .thick = .0025f, .blunt = .9f, .arch = .12f, .zone = zone, .own = bird_luck(k->seed, number, 5), .long_ = long_, .rows = rows, .soft = true, .flat = rows < 6};
    V3 p = at, d = way;
    for (size_t j = 0; j < rows; j++) {
        const float v = (float)j / (float)(rows - 1), t = 1.f - powf(1.f - v, 2.1f);
        if (j) { p = flesh_onto(f, add(p, mul(d, (t - x.v[j - 1]) * long_)), .004f, .08f, 4); }
        const V3 n = unit(flesh_slope(f, p, .006f));
        d = unit(sub(d, mul(n, dot(d, n))));
        x.v[j] = t, x.up[j] = n, x.at[j] = add(p, mul(n, from + (off - from) * t));
    }
    // It does not twist with every fold it lies over.
    for (int turn = 0; turn < 4; turn++) for (size_t j = 1; j < rows; j++) x.up[j] = unit(add(x.up[j - 1], add(x.up[j], x.up[j + 1 < rows ? j + 1 : j])));
    for (size_t j = 0; j < rows; j++) {
        const V3 along = unit(sub(x.at[j + 1 < rows ? j + 1 : j], x.at[j ? j - 1 : 0]));
        x.side[j] = unit(cross(x.up[j], along));
    }
    // Over a fold so sharp that it would come through itself there is none.
    for (size_t j = 0; j + 1 < rows; j++) if (dot(x.side[j], x.side[j + 1]) < .80f || (j && dot(unit(sub(x.at[j + 1], x.at[j])), unit(sub(x.at[j], x.at[j - 1]))) < .70f)) return;
    Floats v = {0};
    quill_put(k->m, &x, to, &v);
    hung(k, to, on);
}
static StrewnLike like(const void *of, V3 at, V3 n) { const Making *k = of; const BirdLie l = bird_lie(k->p, at, n); return (StrewnLike){.55f * l.long_, l.way}; }
static void put_loose(Making *k, const FleshField *f, Rind s, float many) {
    // Where its outline is seen most the feathers stand off by themselves: throat, breast, flanks, thighs, rump and nape.
    static const float MUCH[BIRD_ZONES] = {.45f, .9f, .6f, .9f, .35f, .7f, .8f, .9f, 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f};
    Mem *m = k->m;
    BirdPart x = {0};
    const Strewn all = strewn_over(m, s.at, s.tris, (Flags){0}, (StrewnAsk){like, k}, 1.6f, k->seed, k->threads);
    float sum = 0.f;
    for (size_t i = 0; i < all.spots.n; i++) if (AT(all.spots, i).at.c[0] > 0.f) sum += MUCH[bird_lie(k->p, AT(all.spots, i).at, AT(all.spots, i).n).zone];
    const float share_ = leastf(many * .5f / mostf(sum, 1.f), 1.f);
    for (size_t i = 0; i < all.spots.n; i++) {
        const Spot *o = &AT(all.spots, i);
        if (o->at.c[0] <= .004f) continue;
        const BirdLie l = bird_lie(k->p, o->at, o->n);
        // The neck of what swims is sleek.
        if (k->p->k.toe.is == TOES_WEB && l.neck > .10f && l.neck < .95f && l.zone != ZONE_FACE && l.zone != ZONE_CROWN) continue;
        // None over an eye, and none round the shin, where they would stand in shards.
        const V3 past = sub(bird_eye(k->p), o->at);
        if (o->own >= MUCH[l.zone] * share_ || len(sub(past, mul(l.way, withinf(dot(past, l.way), 0.f, 1.3f * l.long_)))) < 1.9f * k->p->ball || (l.zone == ZONE_THIGH && o->at.c[2] < lerp(k->p->leg[1], k->p->leg[0], .25f).c[2])) continue;
        // Nor where the shin holds some of it: it is stiff, and would stand off as soon as the knee bends.
        const Shares on = bird_hold(m, k->p, &k->bones, o->at);
        bool shin = false;
        for (size_t j = 0; j < on.n; j++) shin |= AT(on, j).by > .04f && (AT(on, j).bone == bird_id(&k->bones, "calf_l") || AT(on, j).bone == bird_id(&k->bones, "foot_l"));
        if (shin) continue;
        // Nor in a fold, where it would stand across it.
        const V3 there = add(o->at, mul(l.way, l.long_)), lies = flesh_onto(f, there, .004f, .08f, 4);
        if (len(sub(there, lies)) > .42f * l.long_ || dot(unit(flesh_slope(f, lies, .006f)), o->n) < .5f) continue;
        const bool head = l.zone == ZONE_CROWN || l.zone == ZONE_FACE || l.zone == ZONE_THROAT;
        const float own = bird_luck(k->seed, (uint32_t)i, 3), long_ = l.long_ * (1.05f + .35f * own) * (l.zone == ZONE_THIGH ? .72f : 1.f), puff = (.35f + 1.3f * k->p->puff) * (head ? .4f : 1.f);
        lay(k, f, &x, o->at, l.way, long_, long_ * .62f, -.05f * long_, (.05f + .07f * own) * long_ * puff + .003f, l.zone, 3000 + (uint32_t)i, 5, on);
    }
    // ---- over where the wing leaves the back
    for (uint32_t r = 0; r < 3; r++) for (uint32_t i = 0; i < 7; i++) {
        const float t = .89f - .049f * (float)i - .02f * (float)r, a = to_radians(36.f + 15.f * (float)r), long_ = (.17f + .040f * (float)i) * withinf(k->p->k.wing.sec / .8f, .6f, 1.1f);
        const V3 at = flesh_onto(f, add(bird_trunk(k->p, t, sinf(1.5708f - a) * k->p->k.deep * 1.05f), v3(sinf(a) * k->p->k.wide * 1.05f, 0.f, 0.f)), .004f, .2f, 8);
        if (at.c[0] < .1f * k->p->k.wide || dot(unit(flesh_slope(f, at, .02f)), k->p->axis) > .55f) continue;
        lay(k, f, &x, at, unit(add(mul(k->p->axis, -1.f), v3(.10f * (float)r + .28f * mostf(1.f - .4f * (float)i, 0.f), 0.f, 0.f))), long_, k->p->k.wing.vane * .75f, 0.f, (r < 2 ? .034f : .014f) + (r < 2 ? .005f : .003f) * (float)(6 - i), ZONE_BACK, 2000 + r * 8 + i, 8, one(k, "spine_02"));
    }
    put(k, &x, "Feather", true);
}

// ---- the tail
static void put_tail(Making *k, const FleshField *f) {
    const BirdPlan *p = k->p;
    const BirdKind *b = &p->k;
    Mem *m = k->m;
    BirdPart x = {0}, soft = {0};
    const V3 out = v3(1.f, 0.f, 0.f), over = unit(cross(out, p->tail_way));
    const float up = over.c[2] < 0.f ? -1.f : 1.f;
    const V3 on = mul(over, up);
    const int pairs = BIRD_TAILS / 2;
    for (int c = 0; c < pairs; c++) {
        const float t = (float)c / (float)(pairs - 1), a = to_radians(20.f * ((float)c + .4f) / (float)pairs), own = bird_luck(k->seed, 700 + (uint32_t)c, 1);
        const bool arch = b->tail.is == TAIL_ARCH;
        const float long_ = b->tail.long_ * (b->tail.is == TAIL_POINT ? 1.f - .74f * powf(t, .75f) : arch ? 1.f - .32f * t : 1.f - .06f * t * t) * (.985f + .03f * own);
        const V3 way = add(mul(p->tail_way, cosf(a)), mul(out, sinf(a))), at = add(p->tail, add(mul(out, .012f + .16f * b->tail.wide * (float)c), mul(on, .020f - .0050f * (float)c)));
        Quill q = {.wide = b->tail.wide * (b->tail.is == TAIL_POINT ? .85f : 1.f), .lead = .46f - .16f * t, .thick = .0045f, .blunt = b->tail.is == TAIL_POINT || arch ? .35f : .9f, .arch = .06f, .zone = ZONE_TAIL, .own = own, .long_ = long_, .under = true};
        q.rows = (size_t)withinf(roundf((arch ? 9.f : 8.f) * k->fine), 5.f, (float)QUILL_ROWS);
        for (size_t j = 0; j < q.rows; j++) {
            const float s = (float)j / (float)(q.rows - 1), v = q.v[j] = 1.f - powf(1.f - s, arch ? 1.1f : 1.8f);
            // A cock's go up, over and down again.
            const V3 bow = arch ? add(mul(v3(0.f, 1.f, 0.f), .42f * v * v * long_), mul(v3(0.f, 0.f, -1.f), .60f * powf(v, 2.4f) * long_)) : mul(on, -.04f * v * v * long_);
            q.at[j] = add(at, add(mul(way, v * long_), bow));
        }
        for (size_t j = 0; j < q.rows; j++) {
            const V3 along = unit(sub(q.at[j + 1 < q.rows ? j + 1 : j], q.at[j ? j - 1 : 0]));
            V3 n = arch ? unit(add(on, mul(out, .9f + .5f * t))) : on;
            q.side[j] = mul(unit(cross(n, along)), 1.f), q.up[j] = unit(cross(along, q.side[j]));
        }
        const size_t had = x.skin.at.n;
        Floats v = {0};
        quill_put(m, &q, &x, &v);
        for (size_t i = had; i < x.skin.at.n; i++) {
            const float end = ease((AT(v, i - had) - .25f) / .5f) * (1.f - t);
            Shares h = {0};
            if ((1.f - t) * (1.f - end) > .004f) PUSH(m, h, (Share){id(k, "tail_01"), (1.f - t) * (1.f - end)});
            if (t > .004f) PUSH(m, h, (Share){id(k, "tail_fan_l"), t});
            if ((1.f - t) * end > .004f) PUSH(m, h, (Share){id(k, "tail_02"), (1.f - t) * end});
            PUSH(m, x.hang, h);
        }
    }
    put(k, &x, "Feather", true);
    // ---- those over and under its root
    for (uint32_t s = 0; s < 2; s++) for (uint32_t r = 0; r < 2; r++) for (uint32_t i = 0; i < 4; i++) {
        const float a = to_radians((s ? 180.f : 0.f) + (s ? -1.f : 1.f) * (10.f + 24.f * (float)i)), long_ = leastf(b->tail.long_, .9f) * (.40f - .10f * (float)r) + .06f;
        const V3 at = flesh_onto(f, add(bird_trunk(p, .10f + .07f * (float)r, cosf(a) * .4f * b->deep), v3(sinf(a) * .4f * b->wide, 0.f, 0.f)), .004f, .2f, 8);
        // Off the body they lie along the tail, not round its end.
        Quill q = {.wide = b->tail.wide * .8f, .lead = .5f, .thick = .003f, .blunt = .9f, .arch = .10f, .zone = s ? ZONE_BELLY : ZONE_RUMP, .own = bird_luck(k->seed, 740 + s * 16 + r * 4 + i, 1), .long_ = long_, .rows = 5, .soft = true};
        const V3 n = unit(add(mul(on, cosf(a)), mul(out, sinf(a))));
        for (size_t j = 0; j < q.rows; j++) {
            const float v = q.v[j] = 1.f - powf(1.f - (float)j / (float)(q.rows - 1), 1.5f);
            // They spread as the tail does.
            const float u = ((float)i + .25f) / 4.f, far = .72f * long_;
            const V3 end = add(p->tail, add(mul(p->tail_way, far), add(mul(out, u * (.62f * b->tail.wide + .30f * far)), mul(on, (s ? -1.f : 1.f) * (.034f + .010f * (float)r - .012f * u)))));
            q.at[j] = lerp(add(at, mul(n, .004f)), end, v), q.up[j] = unit(lerp(n, mul(on, s ? -1.f : 1.f), .85f * v));
        }
        for (size_t j = 0; j < q.rows; j++) q.side[j] = unit(cross(q.up[j], unit(sub(q.at[j + 1 < q.rows ? j + 1 : j], q.at[j ? j - 1 : 0]))));
        Floats v = {0};
        quill_put(m, &q, &soft, &v);
        for (size_t j = 0; j < v.n; j++) PUSH(m, soft.hang, two(k, "pelvis", "tail_01", ease(.15f + .9f * AT(v, j))));
    }
    put(k, &soft, "Feather", true);
}

// ---- what is hard
static void put_beak(Making *k) {
    const BirdPlan *p = k->p;
    const BirdKind *b = &p->k;
    Mem *m = k->m;
    const float l = b->beak.long_, h = b->beak.high, w = b->beak.wide, hook = b->beak.hook, flat = b->beak.flat;
    const size_t rows = some(k, 11.f, 7), sides = some(k, 14.f, 8);
    // Its cutting edge goes out and, the more it hooks, turns down and a little back; the lower one ends where that begins.
    enum { FINE = 48 };
    V2 edge[FINE + 1];
    const float turn = to_radians(3.f + 100.f * hook - 9.f * flat);
    edge[0] = (V2){{0.f, 0.f}};
    for (int i = 0; i < FINE; i++) { const float s = ((float)i + .5f) / (float)(int)FINE, a = turn * powf(s, 2.9f); edge[i + 1] = (V2){{edge[i].c[0] + cosf(a), edge[i].c[1] - sinf(a)}}; }
    float reach = 0.f;
    for (int i = 0; i <= FINE; i++) reach = mostf(reach, edge[i].c[0]);
    for (int low = 0; low < 2; low++) {
        TubeRings g = {0};
        const float far = low ? .95f - .33f * hook : 1.f;
        for (size_t i = 0; i <= rows; i++) {
            const float t = 1.f - powf(1.f - (float)i / (float)rows, 1.35f), s = t * far, x = s * (float)(int)FINE;
            const int at_ = (int)withinf(floorf(x), 0.f, (float)(FINE - 1));
            const float u = x - (float)at_, ox = (edge[at_].c[0] + (edge[at_ + 1].c[0] - edge[at_].c[0]) * u) / reach, oz = (edge[at_].c[1] + (edge[at_ + 1].c[1] - edge[at_].c[1]) * u) / reach;
            const float thin = powf(mostf(1.f - powf(t, 1.7f + .5f * hook), 0.f), .85f), droop = low ? .55f : 1.f;
            const float broad = (1.f - flat) * powf(mostf(1.f - powf(t, 1.25f), 0.f), .80f) + flat * (.92f + .22f * sinf(t * 2.6f)) * powf(mostf(1.f - powf(t, 7.f), 0.f), .5f);
            TubeRing r = {.at = add(p->beak, add(mul(p->ahead, l * ox - .10f * b->head.long_ * (1.f - t)), mul(p->up, l * oz * droop - .06f * h))), .side = mostf(.5f * w * broad * (low ? .88f : 1.f), .040f * h)};
            if (low) r.over = .015f * h, r.under = mostf((.40f - .16f * flat) * h * thin, .045f * h);
            else r.over = mostf((.56f - .34f * flat * ease(s * 1.5f)) * h * thin, .045f * h), r.under = mostf(.06f * h * thin, .040f * h);
            PUSH(m, g, r);
        }
        BirdPart x = {0};
        bird_tube(m, &x.skin, g, p->up, sides);
        hung(k, &x, one(k, low ? "jaw" : "head"));
        put(k, &x, "Beak", false);
    }
    // The tongue.
    TubeRings g = {0};
    for (int i = 0; i <= 4; i++) { const float t = (float)i / 4.f; PUSH(m, g, (TubeRing){add(p->beak, add(mul(p->ahead, l * ((.62f - .28f * hook) * t - .12f)), mul(p->up, -.080f * h))), .24f * w * (1.f - .7f * t), .035f * h, .035f * h}); }
    BirdPart x = {0};
    bird_tube(m, &x.skin, g, p->up, 6);
    hung(k, &x, one(k, "jaw"));
    put(k, &x, "Tongue", false);
}
static void put_eyes(Making *k) {
    const BirdPlan *p = k->p;
    Mem *m = k->m;
    const V3 at = bird_eye(p), side = unit(cross(p->look, p->up)), over = unit(cross(side, p->look));
    BirdPart x = {.skin = mien_ball(m, NONE, p->ball)};
    for (size_t i = 0; i < x.skin.at.n; i++) { V3 *q = &AT(x.skin.at, i); *q = add(at, add(mul(side, -q->c[0]), add(mul(p->look, -q->c[1]), mul(over, q->c[2])))); }
    hung(k, &x, one(k, "head"));
    put(k, &x, "Eye", true);
    // ---- the bare ring it looks through, and the lid behind it, that comes over it when its bone turns half round
    x = (BirdPart){0};
    const uint32_t n = (uint32_t)some(k, 18.f, 12), s = 6;
    for (uint32_t i = 0; i < n; i++) for (uint32_t j = 0; j < s; j++) {
        const float a = (float)i / (float)n * TAU_F, c = (float)j / (float)s * TAU_F, r = p->ball * (.86f + .15f * cosf(c));
        const V3 out = add(mul(side, cosf(a)), mul(over, sinf(a)));
        PUSH(m, x.skin.at, add(at, add(mul(out, r), mul(p->look, p->ball * (.55f + .13f * sinf(c))))));
    }
    for (uint32_t i = 0; i < n; i++) for (uint32_t j = 0; j < s; j++) {
        const uint32_t a = i * s + j, b = i * s + (j + 1) % s, c = ((i + 1) % n) * s + (j + 1) % s, d = ((i + 1) % n) * s + j;
        PUSH(m, x.skin.tris, (Tri){{a, b, c}}); PUSH(m, x.skin.tris, (Tri){{a, c, d}});
    }
    hung(k, &x, one(k, "head"));
    const uint32_t first = (uint32_t)x.skin.at.n, rows = 5, turns = 12;
    for (uint32_t shell = 0; shell < 2; shell++) for (uint32_t i = 0; i <= rows; i++) for (uint32_t j = 0; j < turns; j++) {
        const float t = (float)i / (float)rows * to_radians(80.f), a = (float)j / (float)turns * TAU_F, r = p->ball * (shell ? 1.015f : 1.05f);
        PUSH(m, x.skin.at, add(at, add(mul(p->look, -r * cosf(t)), mul(add(mul(side, cosf(a)), mul(over, sinf(a))), r * mostf(sinf(t), .02f)))));
    }
    const uint32_t w = (rows + 1) * turns;
    for (uint32_t i = 0; i <= rows; i++) for (uint32_t j = 0; j < turns; j++) {
        const uint32_t e = (j + 1) % turns;
        if (i < rows) for (uint32_t shell = 0; shell < 2; shell++) {
            const uint32_t o = first + shell * w, a = o + i * turns + j, b = o + i * turns + e, c = b + turns, d = a + turns;
            if (shell) { PUSH(m, x.skin.tris, (Tri){{a, b, c}}); PUSH(m, x.skin.tris, (Tri){{a, c, d}}); } else { PUSH(m, x.skin.tris, (Tri){{a, c, b}}); PUSH(m, x.skin.tris, (Tri){{a, d, c}}); }
        } else {
            const uint32_t a = first + i * turns + j, b = first + i * turns + e, c = b + w, d = a + w;
            PUSH(m, x.skin.tris, (Tri){{a, c, b}}); PUSH(m, x.skin.tris, (Tri){{a, d, c}});
        }
    }
    for (uint32_t shell = 0; shell < 2; shell++) for (uint32_t j = 1; j + 1 < turns; j++) { const uint32_t o = first + shell * w; if (shell) PUSH(m, x.skin.tris, (Tri){{o, o + j + 1, o + j}}); else PUSH(m, x.skin.tris, (Tri){{o, o + j, o + j + 1}}); }
    hung(k, &x, one(k, "lid_l"));
    put(k, &x, "Lid", true);
}
static void put_legs(Making *k) {
    const BirdPlan *p = k->p;
    const BirdKind *b = &p->k;
    Mem *m = k->m;
    const V3 knee = p->leg[1], ankle = p->leg[2], foot = p->leg[3];
    const float r = b->leg.thick * .5f * 1.05f, t = b->toe.thick;
    BirdPart x = {0};
    TubeRings g = {0};
    // Flat from the side, with a knob at the ankle and where the toes part.
    static const float SHIN[4][3] = {{.70f, .95f, 1.f}, {.90f, 1.f, 1.05f}, {1.f, 1.42f, 1.5f}, {0.f, 0.f, 0.f}};
    static const float LEG[6][3] = {{.07f, 1.30f, 1.55f}, {.20f, .90f, 1.12f}, {.50f, .84f, 1.04f}, {.80f, .90f, 1.08f}, {.94f, 1.18f, 1.30f}, {1.03f, 1.10f, 1.05f}};
    for (int i = 0; i < 3; i++) PUSH(m, g, (TubeRing){lerp(knee, ankle, SHIN[i][0]), r * SHIN[i][1], r * SHIN[i][2], r * SHIN[i][2]});
    for (int i = 0; i < 6; i++) PUSH(m, g, (TubeRing){lerp(ankle, foot, LEG[i][0]), r * LEG[i][1], r * LEG[i][2], r * LEG[i][2] * (i < 1 ? 1.25f : 1.f)});
    const size_t sides = some(k, 10.f, 6);
    bird_tube(m, &x.skin, g, v3(0.f, -1.f, 0.f), sides);
    for (size_t v = 0; v < x.skin.at.n; v++) {
        const V3 q = AT(x.skin.at, v), d = unit(sub(foot, ankle)), u = unit(sub(ankle, knee));
        const float s = dot(sub(q, ankle), unit(add(d, u)));
        PUSH(m, x.hang, two(k, "calf_l", "foot_l", ease(.5f + s / (3.2f * r))));
    }
    hung(k, &x, (Shares){0});
    V3 ends[4], mids[4];
    BirdPart claws = {0};
    for (int i = 0; i < 4; i++) {
        const ToeLine o = bird_toe(p, i);
        ends[i] = o.end, mids[i] = o.joint;
        if (!o.is) continue;
        g = (TubeRings){0};
        // Pads between the joints, each a little flat below.
        static const float PADS[8][2] = {{-.06f, 1.0f}, {.10f, 1.02f}, {.26f, .86f}, {.42f, 1.0f}, {.58f, .82f}, {.76f, .92f}, {.90f, .74f}, {1.f, .42f}};
        const float thick = t * .5f * (i == 1 ? 1.06f : .96f);
        for (int j = 0; j < 8; j++) {
            const float v = PADS[j][0];
            V3 at = v < .52f ? lerp(add(o.root, v3(0.f, 0.f, .30f * t)), o.joint, v / .52f) : lerp(o.joint, o.end, (v - .52f) / .48f);
            const float w = thick * PADS[j][1];
            at.c[2] = mostf(at.c[2] - .45f * t + .35f * t * sinf(3.1416f * withinf(v, 0.f, 1.f)) * .5f, w * .82f);
            PUSH(m, g, (TubeRing){at, w * 1.02f, w * 1.05f, w * .82f});
        }
        const size_t had = x.skin.at.n;
        bird_tube(m, &x.skin, g, v3(0.f, 0.f, 1.f), some(k, 7.f, 5));
        char toe[16], tip[24];
        snprintf(toe, sizeof toe, "%s_l", bird_TOES[i][0]), snprintf(tip, sizeof tip, "%s_l", bird_TOES[i][1]);
        for (size_t v = had; v < x.skin.at.n; v++) {
            const float s = dot(sub(AT(x.skin.at, v), p->leg[3]), o.way) / o.long_, on = ease((s - .02f) / .16f), end = ease(.5f + (s - .52f) / .18f);
            Shares h = {0};
            if (on < .996f) PUSH(m, h, (Share){id(k, "foot_l"), 1.f - on});
            if (on * (1.f - end) > .004f) PUSH(m, h, (Share){id(k, toe), on * (1.f - end)});
            if (on * end > .004f) PUSH(m, h, (Share){id(k, tip), on * end});
            PUSH(m, x.hang, h);
        }
        hung(k, &x, (Shares){0});
        if (p->claws > 0.f) {
            const float long_ = b->toe.claw * p->claws * (i == 3 ? 1.12f : 1.f), w = t * .5f * .62f;
            const size_t from = claws.skin.at.n;
            g = (TubeRings){0};
            for (int j = 0; j <= 6; j++) {
                const float v = (float)j / 6.f, c = withinf(b->toe.claw / .09f, .35f, 1.f);
                const V3 at = add(add(o.end, v3(0.f, 0.f, .04f * t)), add(mul(o.way, long_ * (v * .92f - .12f)), v3(0.f, 0.f, c * long_ * (.36f * v - .72f * v * v))));
                const float q = w * mostf(1.f - powf(v, 1.5f), .06f);
                PUSH(m, g, (TubeRing){v3(at.c[0], at.c[1], mostf(at.c[2], q)), q * .8f, q * 1.1f, q});
            }
            bird_tube(m, &claws.skin, g, v3(0.f, 0.f, 1.f), 6);
            (void)from;
            hung(k, &claws, one(k, tip));
        }
    }
    put(k, &x, "Leg", true);
    put(k, &claws, "Claw", true);
    if (b->toe.is != TOES_WEB) return;
    x = (BirdPart){0};
    for (int w = 0; w < 2; w++) {
        const int ia = w, ib = w + 1;
        enum { N = 6, W = 4 };
        const uint32_t first = (uint32_t)x.skin.at.n;
        for (int side = 0; side < 2; side++) for (int i = 0; i <= N; i++) for (int j = 0; j <= W; j++) {
            const float v = (float)i / (float)(int)N, u = (float)j / (float)(int)W, e = v * (1.f - .20f * 4.f * u * (1.f - u) * v) * .98f;
            const V3 a = e < .52f ? lerp(foot, mids[ia], e / .52f) : lerp(mids[ia], ends[ia], (e - .52f) / .48f), c = e < .52f ? lerp(foot, mids[ib], e / .52f) : lerp(mids[ib], ends[ib], (e - .52f) / .48f);
            V3 at = lerp(a, c, u);
            at.c[2] = t * (.52f - .10f * v) + (side ? -.07f : .07f) * t;
            PUSH(m, x.skin.at, at);
            const float end = ease(.5f + (e - .52f) / .22f), on = ease((e - .02f) / .16f);
            Shares h = {0};
            char name[24];
            if (on < .996f) PUSH(m, h, (Share){id(k, "foot_l"), 1.f - on});
            // Four at most: at a place only the nearer of toe and tip.
            for (int s = 0; s < 2; s++) { const float by = on * (s ? u : 1.f - u); if (by > .01f) { snprintf(name, sizeof name, "%s_l", bird_TOES[s ? ib : ia][end > .5f]); PUSH(m, h, (Share){id(k, name), by}); } }
            PUSH(m, x.hang, h);
        }
        const uint32_t c = W + 1, all = (N + 1) * c;
#define FLAT(a_, b_, c_) PUSH(m, x.skin.tris, (Tri){{first + (a_), first + (b_), first + (c_)}})
        for (uint32_t i = 0; i < N; i++) for (uint32_t j = 0; j < W; j++) {
            const uint32_t a = i * c + j, b_ = a + 1, d = a + c, e = d + 1;
            FLAT(a, b_, e); FLAT(a, e, d);
            FLAT(all + a, all + e, all + b_); FLAT(all + a, all + d, all + e);
        }
        for (uint32_t i = 0; i < N; i++) { const uint32_t a = i * c, d = a + c, b_ = a + W, e = b_ + c; FLAT(a, d, all + d); FLAT(a, all + d, all + a); FLAT(b_, all + e, e); FLAT(b_, all + b_, all + e); }
        for (uint32_t j = 0; j < W; j++) { const uint32_t a = N * c + j, b_ = a + 1; FLAT(a, b_, all + b_); FLAT(a, all + b_, all + a); FLAT(j, all + j + 1, j + 1); FLAT(j, all + j, all + j + 1); }
#undef FLAT
        hung(k, &x, (Shares){0});
    }
    // Whichever way its toes go round, its upper side is above.
    { const Tri a = AT(x.skin.tris, 8); const V3 n = cross(sub(AT(x.skin.at, a.v[1]), AT(x.skin.at, a.v[0])), sub(AT(x.skin.at, a.v[2]), AT(x.skin.at, a.v[0])));
      if (n.c[2] < 0.f) for (size_t i = 0; i < x.skin.tris.n; i++) { Tri *q = &AT(x.skin.tris, i); const uint32_t v = q->v[1]; q->v[1] = q->v[2], q->v[2] = v; } }
    put(k, &x, "Leg", true);
}
static void put_crown(Making *k) {
    const BirdPlan *p = k->p;
    const BirdKind *b = &p->k;
    Mem *m = k->m;
    const float hl = b->head.long_, hh = b->head.high, hw = b->head.wide;
    if (b->crest > 0.f) {
        BirdPart x = {0};
        const bool ears = b->head.disc > 0.f, trails = b->neck.long_ > .6f;         // a heron's hangs from its nape
        const uint32_t many = ears || trails ? 10 : 14;
        for (uint32_t i = 0; i < many; i++) {
            const float t = (trails ? .45f : 0.f) + (trails ? .55f : 1.f) * (float)i / (float)(many - 1), own = bird_luck(k->seed, 800 + i, 1), s = i % 2 ? 1.f : -1.f, c = (bird_luck(k->seed, 800 + i, 2)) * s;
            // In a row from the brow to the nape, or on both sides over the eyes.
            V3 at = ears ? add(p->skull, v3(s * (.34f + .05f * own) * hw, -(.24f - .22f * t) * hl, .36f * hh)) : add(p->skull, v3(c * .13f * hw, -(.28f - .62f * t) * hl, .44f * hh - .30f * hh * sq(t - .25f)));
            const V3 way = ears ? unit(v3(s * .55f, .35f + .3f * t, 1.f)) : unit(v3(c * .22f, .95f, (trails ? .28f : .75f) - .85f * t));
            const float long_ = b->crest * hl * (ears ? .75f : trails ? 1.6f * (.45f + .75f * t) : 1.15f) * (.8f + .4f * own);
            Quill q = {.wide = long_ * .26f + .010f, .lead = .5f, .thick = .003f, .blunt = .45f, .arch = .12f, .zone = ZONE_CROWN, .own = own, .long_ = long_, .rows = 5};
            for (size_t j = 0; j < q.rows; j++) { const float v = q.v[j] = 1.f - powf(1.f - (float)j / 4.f, 1.3f); q.at[j] = add(sub(at, mul(way, .02f)), add(mul(way, v * long_), v3(0.f, .10f * v * v * long_, (ears ? 0.f : trails ? -.14f : .16f) * v * v * long_))); }
            for (size_t j = 0; j < q.rows; j++) { const V3 along = unit(sub(q.at[j < 4 ? j + 1 : 4], q.at[j ? j - 1 : 0])), n = unit(ears ? v3(s, .3f, 0.f) : v3(s * .8f, -.2f, .7f)); q.side[j] = unit(cross(n, along)), q.up[j] = unit(cross(along, q.side[j])); }
            Floats v = {0};
            quill_put(m, &q, &x, &v);
        }
        hung(k, &x, one(k, "crest"));
        put(k, &x, "Feather", false);
    }
    if (p->comb > 0.f) {
        // A comb of points from the beak over the crown, thin and soft, and two lobes under the beak.
        BirdPart x = {0};
        enum { N = 40 };
        const float c = p->comb;
        for (int i = 0; i <= N; i++) {
            const float t = (float)i / (float)(int)N, a = to_radians(20.f + 150.f * t);
            const V3 foot = add(p->skull, add(mul(p->ahead, cosf(a) * .47f * hl), mul(p->up, sinf(a) * .46f * hh - .02f * hh)));
            const float saw = fabsf(sinf(3.1416f * 5.f * powf(t, .9f))), high = c * hh * (.12f + .62f * powf(mostf(sinf(3.1416f * powf(t, .72f)), 0.f), .7f) * (.42f + .58f * saw)) * (i == 0 || i == N ? .1f : 1.f);
            const V3 up = unit(v3(0.f, .30f + .35f * t, 1.f)), top = add(foot, mul(up, high));
            const float w = .055f * hw * (1.f + .4f * c);
            PUSH(m, x.skin.at, add(foot, v3(w, 0.f, 0.f))); PUSH(m, x.skin.at, add(lerp(foot, top, .6f), v3(w * .7f, 0.f, 0.f))); PUSH(m, x.skin.at, top);
            PUSH(m, x.skin.at, add(lerp(foot, top, .6f), v3(-w * .7f, 0.f, 0.f))); PUSH(m, x.skin.at, add(foot, v3(-w, 0.f, 0.f)));
        }
        for (uint32_t i = 0; i < N; i++) for (uint32_t j = 0; j < 5; j++) { const uint32_t a = i * 5 + j, b_ = i * 5 + (j + 1) % 5, d = a + 5, e = b_ + 5; PUSH(m, x.skin.tris, (Tri){{a, b_, e}}); PUSH(m, x.skin.tris, (Tri){{a, e, d}}); }
        for (uint32_t j = 1; j < 4; j++) { PUSH(m, x.skin.tris, (Tri){{0, j + 1, j}}); PUSH(m, x.skin.tris, (Tri){{N * 5, N * 5 + j, N * 5 + j + 1}}); }
        hung(k, &x, one(k, "head"));
        put(k, &x, "Comb", false);
        x = (BirdPart){0};
        TubeRings g = {0};
        const V3 from = add(p->beak, v3(.26f * b->beak.wide, .12f * hl, -.30f * b->beak.high));
        for (int i = 0; i <= 8; i++) { const float t = (float)i / 8.f, w = c * hh * .20f * powf(mostf(sinf(3.1416f * (.06f + .90f * powf(t, 1.3f))), 0.f), .8f); PUSH(m, g, (TubeRing){add(from, v3(.05f * hw * t, .06f * hl * t, -c * hh * .62f * t)), .045f * hw * (.6f + .8f * t) * (i == 8 ? .3f : 1.f), w, w}); }
        bird_tube(m, &x.skin, g, v3(0.f, -1.f, 0.f), some(k, 10.f, 6));
        hung(k, &x, one(k, "jaw"));
        put(k, &x, "Comb", true);
    }
}

bool bird_make(Mem *m, const RBirdRecipe *r, unsigned threads, Human *out, const char **why) {
    BirdPlan p;
    if (!bird_plan(m, r, &p, why)) return false;
    Making k = {.m = m, .p = &p, .bones = bird_plan_bones(m, &p), .fine = withinf(sqrtf((float)r->tris / 30000.f), .5f, 1.6f), .seed = r->seed, .threads = threads};
    for (size_t i = 0; i < k.bones.n; i++) {
        const char *n = AT(k.bones, i).name;
        const size_t l = strlen(n);
        size_t o = i;
        if (l > 2 && !strcmp(n + l - 2, "_l")) for (o = 0; o < k.bones.n; o++) { const char *b = AT(k.bones, o).name; if (strlen(b) == l && !strncmp(b, n, l - 1) && b[l - 1] == 'r') break; }
        PUSH(m, k.other, (uint32_t)o);
        PUSH(m, k.out.names, n);
    }
    const float all = (float)r->tris;
    const FleshField f = bird_field(m, &p, threads);
    Rind skin = bird_skin(m, &p, &f, .20f * all, threads);
    set_round_eyes(&p, &skin);
    put_skin(&k, &f, skin);
    BirdPart flight = {0}, arm = {0};
    bird_wing(m, &p, &k.bones, k.fine, r->seed, &flight, &arm);
    put(&k, &flight, "Feather", true);
    put(&k, &arm, "Feather", true);
    put_tail(&k, &f);
    put_loose(&k, &f, skin, .0075f * all);
    put_beak(&k), put_eyes(&k), put_legs(&k), put_crown(&k);
    for (size_t g = 0; g < k.out.parts.n; g++) { HumanGroup *x = &AT(k.out.parts, g); for (size_t i = 0; i < x->at.n; i++) AT(x->at, i) = mul(AT(x->at, i), p.size); }
    *out = k.out;
    return true;
}
