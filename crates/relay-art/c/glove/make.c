// What a recipe says of a pair of gloves, what each point of one hangs on, and how it lies with what else is worn. The C of the last part of
// src/rig/glove.rs.
#include "glove/in.h"

static const char *zero_ended(Mem *m, Text t) {
    size_t cap = 0;
    char *o = mem_grow(m, NULL, &cap, t.n + 1, 1);
    copy(o, t.p, t.n);
    return o;
}
static float real(RRealOpt x, float usual) { return x.is ? (float)x.v : usual; }
static const char *said(Mem *m, RTextOpt x, const char *usual) { return x.is ? zero_ended(m, x.v) : usual; }

// ---- what each point of it hangs on
static void more(Mem *m, Shares *w, uint16_t b, float x) {
    for (size_t i = 0; i < w->n; i++) if (AT(*w, i).bone == b) { AT(*w, i).by += x; return; }
    PUSH(m, *w, ((Share){b, x}));
}
static bool has(const Finger *f, uint16_t b) { if (f->is) for (size_t i = 0; i < f->joints.n; i++) if (AT(f->joints, i) == b) return true; return false; }
/// A point that is clearly on one finger does not go with the next one, though skin of a body may.
static void parted(Mem *m, Shares *w, V3 p, const Laid *l, const Hand *hand) {
    const float k = l->k;
    float near[2] = {FLT_MAX, FLT_MAX};
    size_t mine = 0;
    for (size_t i = 1; i < 5; i++) {
        if (!l->tubes[i].is) continue;
        const float n = glove_near(&l->tubes[i], p).d;
        if (n < near[0]) { near[1] = near[0]; near[0] = n; mine = i; } else if (n < near[1]) near[1] = n;
    }
    const float sure = ease((near[1] - near[0]) / (0.004f * k)) * ease((p.c[1] - glove_knuckle(l, p.c[0])) / (0.012f * k));
    const Finger *f = &SPOT(hand->digits, mine);
    if (!f->is || !(sure > 0.f)) return;
    float lost = 0.f;
    for (size_t i = 0; i < w->n; i++) {
        Share *x = &AT(*w, i);
        size_t whose = 0;
        for (size_t d = 1; d < 5; d++) if (has(&hand->digits[d], x->bone)) { whose = d; break; }
        if (!whose || whose == mine) continue;
        lost += x->by * sure;
        x->by *= 1.f - sure;
    }
    if (lost <= 0.f) return;
    // To the same finger's joint that is nearest.
    const float along = SPOT(l->tubes, mine).is ? glove_near(&SPOT(l->tubes, mine), p).along : 0.f;
    float at = 0.f;
    size_t to = AT(f->joints, 0);
    for (size_t j = 0; j < f->joints.n && j + 1 < f->at.n; j++) { if (along >= at) to = AT(f->joints, j); at += len(sub(AT(f->at, j + 1), AT(f->at, j))); }
    more(m, w, (uint16_t)to, lost);
}
/// A mitten's fingers go together: by how far along them it is, on each by how near that is.
static void together(Mem *m, Shares *w, V3 p, const Laid *l, const Hand *hand) {
    const float k = l->k;
    struct { size_t i; float far, along; } near[4];
    size_t n = 0;
    for (size_t d = 1; d < 5; d++) {
        if (!l->tubes[d].is) continue;
        const TubeNear t = glove_near(&l->tubes[d], p);
        const float far = mostf(t.d, 0.f);
        size_t i = n;
        for (; i && rank(SPOT(near, i - 1).far) > rank(far); i--) SPOT(near, i) = SPOT(near, i - 1);
        SPOT(near, i).i = d;
        SPOT(near, i).far = far;
        SPOT(near, i).along = t.along;
        n++;
    }
    const float thumb = l->tubes[0].is ? glove_near(&l->tubes[0], p).d : FLT_MAX;
    const float much = ease((p.c[1] - glove_knuckle(l, p.c[0]) + 0.012f * k) / (0.024f * k)) * ease((thumb - near[0].far) / (0.012f * k) + 0.5f);
    if (much <= 0.f) return;
    Shares new = {0};
    float sum = 0.f;
    for (size_t e = 0; e < n; e++) {
        const float x = expf(-sq(SPOT(near, e).far / (0.019f * k))) + 1e-4f;
        sum += x;
        const Finger *f = &SPOT(hand->digits, SPOT(near, e).i);
        if (!f->is) continue;
        // Each joint takes over from the one before it across its own thickness.
        float left = x;
        for (size_t j = f->joints.n; j-- > 0;) {
            float at = -0.f;
            for (size_t i = 0; i < j; i++) at += len(sub(AT(f->at, i + 1), AT(f->at, i)));
            const float t = j == 0 ? 1.f : ease((SPOT(near, e).along - at) / (0.016f * k) + 0.5f);
            PUSH(m, new, ((Share){(uint16_t)AT(f->joints, j), left * t}));
            left *= 1.f - t;
        }
    }
    for (size_t i = 0; i < w->n; i++) AT(*w, i).by *= 1.f - much;
    for (size_t i = 0; i < new.n; i++) more(m, w, AT(new, i).bone, AT(new, i).by * (much / sum));
}
/// From the skin in it, evened along the sheet, so that it does not change at once between two fingers.
static Hangs weights(Mem *m, const FittedBits *o, const Laid *l, const Design *d, size_t sheet, const Hand *hand, unsigned threads) {
    const float k = l->k;
    Mem own;
    mem_open(&own);
    Ats all = {0};
    for (size_t i = 0; i < l->by.n; i++) PUSH(&own, all, i);
    const V3s at = {o->at.p, sheet, sheet}, by = {o->by.p, sheet, sheet}, others = {o->by.p + sheet, o->by.n - sheet, o->by.n - sheet};
    Tris tris = {0};
    for (size_t t = 0; t < o->tris.n; t++) { const Tri q = AT(o->tris, t); if (q.v[0] < sheet && q.v[1] < sheet && q.v[2] < sheet) PUSH(&own, tris, q); }
    Figure base = {.mesh = mesh_of_tris(&own, at, tris)};
    SharesList w = grow_copied(&own, by, &l->skin, all, (Flags){0}, threads);
    for (size_t i = 0; i < sheet; i++) if (d->mitt) together(&own, &AT(w, i), AT(by, i), l, hand); else parted(&own, &AT(w, i), AT(by, i), l, hand);
    // Most about the root of the thumb, which goes furthest from the palm it is part of.
    Ids steps = {0};
    float low = 0.f;
    for (size_t i = 0; i < sheet; i++) {
        const V3 p = AT(by, i);
        float web = 0.f;
        if (l->tubes[0].is) { const TubeNear n = glove_near(&l->tubes[0], p); web = ease((0.024f * k - n.d) / (0.016f * k)) * ease((0.80f - n.along / l->tubes[0].long_) / 0.16f); }
        PUSH(&own, steps, (uint32_t)place((double)((d->mitt ? 6.f : 3.f) + 16.f * web * sq(0.0044f * k / d->cell))));
        low = leastf(low, p.c[1]);
    }
    w = grow_soften(&own, &base.mesh, w, 0, steps, threads);
    Hangs out = {0};
    for (size_t i = 0; i < w.n; i++) { const Hang h = rig_hang_on(AT(w, i), 4); PUSH(&own, base.skin, h); PUSH(m, out, h); }
    // A cuff goes on up the arm past the sheet, and there with the skin.
    low = low + 0.004f * k;
    const SharesList rest = grow_copied(&own, others, &base, all, (Flags){0}, threads), arm = grow_copied(&own, others, &l->skin, all, (Flags){0}, threads);
    for (size_t i = 0; i < rest.n; i++) {
        Shares x = AT(rest, i);
        const Shares y = AT(arm, i);
        const float t = ease((low - AT(others, i).c[1]) / (0.03f * k));
        if (t > 0.f) {
            for (size_t c = 0; c < x.n; c++) AT(x, c).by *= 1.f - t;
            for (size_t c = 0; c < y.n; c++) more(&own, &x, AT(y, c).bone, AT(y, c).by * t);
        }
        PUSH(m, out, rig_hang_on(x, 4));
    }
    mem_close(&own);
    return out;
}

// ---- one glove on one hand, for what goes over it and into it
/// skin: that of this hand at rest, and how far inside the glove each point of it is; arm: from rest to where the hand is laid out, for what is on the
/// arm, and back.
typedef struct { const Laid *l; Bvh skin; Tri3s tris; V3s deep; V3 wrist; Xf arm, back; float thick, cuff, flare; GloveEnd end; } Glove;
/// A sleeve's place laid out, the way out there, how far it is from the arm's middle, and how wide the glove is there; false past its end or on another limb.
typedef struct { V3 q, u; float r, own; } Sleeve;
static bool sleeve(const Glove *w, V3 p, Sleeve *out) {
    const Laid *l = w->l;
    if (len(sub(p, w->wrist)) > 0.4f * l->k) return false;
    const V3 q = xf_point(&w->arm, p);
    if (q.c[1] < -w->cuff - 0.05f * l->k) return false;
    const V2 c = glove_middle(l, q.c[1]);
    const V3 v = v3(q.c[0] - c.c[0], 0.f, q.c[2] - c.c[1]);
    const float r = len(v);
    if (r > 0.12f * l->k || r < 1e-4f) return false;
    const float s = withinf((0.004f * l->k - q.c[1]) / (w->cuff + 0.004f * l->k), 0.f, 1.f);
    *out = (Sleeve){q, mul(v, 1.f / r), r, fitted_limb_at(&l->limb, q.c[1], atan2f(v.c[0], v.c[2])) + w->thick + (w->end == GLOVE_FLARED ? glove_opens(w->flare, s) : w->flare * s)};
    return true;
}
/// By the skin it is nearest to.
static bool hides(const void *of, V3 p) {
    const Glove *w = of;
    Near n;
    if (!bvh_nearest(&w->skin, p, 0.03f * w->l->k, &n)) return false;
    const V3 *t = AT(w->tris, n.tri).p, a = sub(t[0], n.at), b = sub(t[1], n.at), c = sub(t[2], n.at), deep = AT(w->deep, n.tri);
    const float part[3] = {len(cross(b, c)), len(cross(c, a)), len(cross(a, b))};
    float sum = -0.f, all = -0.f;
    for (int i = 0; i < 3; i++) { sum += part[i] * deep.c[i]; all += part[i]; }
    return sum / mostf(all, 1e-12f) > 0.009f * w->l->k;
}
static V3 tucked(const void *of, V3 p, bool leg) {
    (void)leg;
    const Glove *w = of;
    const float k = w->l->k;
    Sleeve s;
    if (!sleeve(w, p, &s)) return p;
    const float up = withinf((-w->cuff - s.q.c[1]) / (0.05f * k), 0.f, 1.f), want = s.own - 0.0035f * k;
    if (s.r <= want) return p;
    const float to = want + (s.r - want) * ease(up) + 0.0010f * k * (1.f - expf(-(s.r - want) / (0.01f * k)));
    return xf_point(&w->back, add(s.q, mul(s.u, leastf(to, s.r) - s.r)));
}
static V3 cleared(const void *of, V3 p) {
    const Glove *w = of;
    const float k = w->l->k;
    Sleeve s;
    if (!sleeve(w, p, &s)) return p;
    const float want = s.own + 0.0030f * k;
    if (s.r >= want || s.q.c[1] > 0.02f * k) return p;
    // It comes in from nothing past the glove's end.
    const float to = s.r + (want - s.r) * ease((s.q.c[1] + w->cuff + 0.03f * k) / (0.03f * k));
    return xf_point(&w->back, add(s.q, mul(s.u, to - s.r)));
}
static bool under(const void *of, V3 p, const Bvh *cloth) {
    const Glove *w = of;
    const float k = w->l->k;
    Sleeve s;
    if (!sleeve(w, p, &s) || s.q.c[1] > 0.f) return false;
    const V3 c = sub(s.q, mul(s.u, s.r));
    for (int i = 0; i < 2; i++) {
        const V3 o = add(c, v3(0.f, i ? 0.012f * k : 0.f, 0.f)), a = xf_point(&w->back, o), b = xf_point(&w->back, add(o, mul(s.u, 0.12f * k)));
        const float l = len(sub(b, a));
        Hit h;
        if (!bvh_ray(cloth, a, mul(sub(b, a), 1.f / l), l, &h) || !(h.t > s.r * 0.8f)) return false;
    }
    return true;
}
/// How far in it a place of the skin, laid out, is.
static float deep(const Laid *l, const Design *d, V3 p) {
    const float arm = p.c[1] + d->cuff;
    if (d->fingers >= 0.93f) return arm;
    const int i = glove_own(l, p);
    return i < 0 || !SPOT(l->tubes, i).is ? arm : leastf(arm, (glove_stop(l, (size_t)i, d->fingers) - glove_near(&SPOT(l->tubes, i), p).along) * 2.f);
}

// ---- a pair
/// Each bone's on the other side, by its name; itself where there is none.
static size_t other(Mem *m, const Figure *f, const char *name) {
    static const char *const SIDES[5][2] = {{"_l", "_r"}, {".l", ".r"}, {".L", ".R"}, {"_L", "_R"}, {"Left", "Right"}};
    for (int i = 0; i < 5; i++) {
        const char *at = strstr(name, SIDES[i][0]);
        if (!at) continue;
        for (const char *next = at; next; next = strstr(at + 1, SIDES[i][0])) at = next;
        const size_t j = rig_joint(f, glove_say(m, "%.*s%s%s", (int)(at - name), name, SIDES[i][1], at + strlen(SIDES[i][0])));
        if (j != NO_BONE) return j;
        break;
    }
    const size_t j = rig_joint(f, name);
    return j == NO_BONE ? 0 : j;
}
bool glove_make(Mem *m, const RGlovesRecipe *r, const Figure *f, Pose g, const Figure *body, FittedSlot slot, unsigned threads, Fitteds *out, const char **why) {
    Mem own;
    mem_open(&own);
    const GloveKind *w = glove_kind(zero_ended(&own, r->kind));
    if (!w) { *why = glove_say(m, "no kind of glove named %.*s", (int)r->kind.n, r->kind.p); mem_close(&own); return false; }
    const Figure bones = {.joints = f->joints, .mesh = body->mesh, .skin = body->skin};
    const Laid *first = NULL;
    FittedBits o = {0};
    Hangs hang = {0};
    for (int side = 0; side < 2; side++) {
        Hand hand;
        if (!fingers_of(m, &bones, side ? "hand_r" : "hand_l", (Ids){0}, &hand, why)) { mem_close(&own); return false; }
        if (!fingers_has_fingers(&hand)) { *why = glove_say(m, "%s has no fingers to put in it: skeleton(fingers=True), or human()", AT(f->joints, hand.joint).name); mem_close(&own); return false; }
        const float k = hand.k, fingers = real(r->fingers, w->fingers), stiff = real(r->thick, w->thick * k);
        size_t cap = 0;
        Laid *laid = mem_grow(m, NULL, &cap, 1, sizeof(Laid));
        if (!glove_laid(m, f, g, &hand, body, w->mitt, fingers >= 0.93f, threads, laid, why)) { mem_close(&own); return false; }
        const Design d = {.thick = stiff, .cuff = leastf(real(r->cuff, w->cuff * k), mostf(laid->up - 0.02f * k, 0.02f * k)), .flare = real(r->flare, w->flare * k), .fingers = fingers, .end = w->end, .mitt = w->mitt,
            .pads = r->pads.is ? r->pads.v : w->pads, .straps = r->straps.is ? r->straps.v : w->straps, .stitch = r->stitch, .cell = 0.0044f * k / sqrtf(withinf((float)r->fine, 0.3f, 3.f)), .hem = leastf(0.0011f * k + stiff * 0.4f, 0.0026f * k)};
        // The right hand of a body that is the same on both sides wears the left one turned over.
        if (first && first->flip != laid->flip && glove_twin(first, laid)) {
            Ats to = {0};
            for (size_t j = 0; j < f->joints.n; j++) PUSH(&own, to, other(&own, f, AT(f->joints, j).name));
            for (size_t i = 0; i < hang.n; i++) for (int c = 0; c < HANGS; c++) { Share *x = &AT(hang, i).c[c]; x->bone = x->by > 0.f ? (uint16_t)AT(to, x->bone) : 0; }
        } else {
            size_t sheet;
            o = (FittedBits){0};
            if (!glove_sewn(&own, laid, &d, threads, &o, &sheet, why)) { mem_close(&own); return false; }
            hang = weights(&own, &o, laid, &d, sheet, &hand, threads);
        }
        if (!first) first = laid;
        V3s at = {0};
        for (size_t i = 0; i < o.at.n; i++) PUSH(&own, at, glove_world(laid, AT(o.at, i), &AT(hang, i)));
        const FittedMats mats = {.own = zero_ended(&own, r->mat), .trim = said(&own, r->trim, NULL), .lining = said(&own, r->lining, NULL), .sole = "BlackCloth", .metal = said(&own, r->metal, "Steel"), .thread = said(&own, r->thread, "CreamThread")};
        const bool own_word = w->end != GLOVE_HEM;                    // a gauntlet and a mitten are called that, the others so much of a glove
        Fitted fit = {.name = glove_say(m, own_word ? "%s_%c" : "%s_glove_%c", w->name, side ? 'r' : 'l'), .after = r->after, .tucks = r->tuck.is ? r->tuck.v : w->end == GLOVE_FLARED, .hide = r->hide};
        fit.mesh = fitted_mesh(m, &o, at, laid->flip, &mats, slot);
        SIZED(m, fit.hang, hang.n);
        for (size_t i = 0; i < hang.n; i++) for (int c = 0; c < HANGS; c++) if (AT(hang, i).c[c].by > 0.f) PUSH(m, AT(fit.hang, i), AT(hang, i).c[c]);
        // ---- how far in it each point of the skin is
        const size_t up = AT(f->joints, hand.joint).parent;
        cap = 0;
        Glove *on = mem_grow(m, NULL, &cap, 1, sizeof(Glove));
        *on = (Glove){.l = laid, .wrist = hand.rest.t, .arm = AT(laid->by, up == NO_BONE ? hand.joint : up), .thick = d.thick, .cuff = d.cuff, .flare = d.flare, .end = d.end};
        on->back = trs_invert(&on->arm);
        V3s rest = {0};
        Floats in = {0};
        const Mesh *skin = &laid->skin.mesh;
        for (size_t i = 0; i < skin->at.n; i++) { PUSH(&own, rest, glove_world(laid, AT(skin->at, i), &AT(laid->skin.skin, i))); PUSH(&own, in, deep(laid, &d, AT(skin->at, i))); }
        for (size_t t = 0; t + 2 < skin->corners.n; t += 3) {
            const uint32_t *v = SPAN(skin->corners, t, 3);
            PUSH(m, on->tris, ((Tri3){{AT(rest, v[0]), AT(rest, v[1]), AT(rest, v[2])}}));
            PUSH(m, on->deep, v3(AT(in, v[0]), AT(in, v[1]), AT(in, v[2])));
        }
        on->skin = bvh_new(m, on->tris, threads);
        fit.on = (FittedOver){.of = on, .hides = hides, .tucked = tucked, .cleared = cleared, .under = under};
        PUSH(m, *out, fit);
    }
    mem_close(&own);
    return true;
}
