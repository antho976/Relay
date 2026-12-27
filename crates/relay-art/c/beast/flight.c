// src/rig/beast/motion.rs in C: `Gear::air` and `fly`.
#include "beast/flight.h"

#define TAUf 6.28318530717958647693f
#define XWAY v3(1.f, 0.f, 0.f)
#define YWAY v3(0.f, 1.f, 0.f)
#define ZWAY v3(0.f, 0.f, 1.f)

const char *const flight_FLIES[5] = {"hover", "flap", "glide", "take_off", "land"};
enum { HOVER, FLAP, GLIDE, TAKE_OFF, LAND };

static Quat swung(float degrees, V3 about) { return quat_axis(about, to_radians(degrees)); }
static float ease(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
static float many(size_t n) { return (float)(n ? n : 1); }
static Trs there(const Figure *f, Pose p, size_t j) { size_t up = AT(f->joints, j).parent; if (up == NO_BONE) return AT(p, j); Trs above = there(f, p, up); return trs_then(&above, &AT(p, j)); }
static void give(Pose rest, Pose p, size_t j, Quat q) { Quat r = AT(rest, j).r; AT(p, j).r = quat_norm(quat_mul(AT(p, j).r, quat_mul(quat_inv(r), quat_mul(q, r)))); }

/// How it is at one moment in the air: how high, how pitched and banked, where in its wings' beat, how far they beat, how far shut they are, and
/// how far its legs are drawn up.
typedef struct { float up, pitch, bank, beat, wide, shut, tuck, crouch; } Aloft;
typedef struct { size_t limb[3]; bool fore; } FlightLeg;
typedef struct { size_t n; FlightLeg c[4]; } FlightLegs;

static Pose air(Mem *m, const Figure *f, const FlightGear *g, size_t pelvis, const FlightLegs *legs, float size, const Aloft *a) {
    Pose p = rig_rest(m, f);
    size_t over = AT(f->joints, pelvis).parent;
    Quat above = over == NO_BONE ? STILL : AT(g->rest, over).r;
    // It rises as the wings come down, a little after them.
    float heave = -0.055f * size * cosf(a->beat - 0.5f) * a->wide;
    AT(p, pelvis).t = add(AT(f->joints, pelvis).rest.t, quat_turn(quat_inv(above), v3(0.f, 0.f, a->up + heave - a->crouch * 0.16f * size)));
    give(g->rest, p, pelvis, quat_mul(swung(a->bank, YWAY), swung(-a->pitch + 2.5f * cosf(a->beat - 0.9f) * a->wide, XWAY)));
    float n = many(g->spine.n);
    for (size_t k = 0; k < g->spine.n; k++) give(g->rest, p, AT(g->spine, k), swung(-3.5f * cosf(a->beat - 0.7f) * a->wide / n, XWAY));
    n = many(g->neck.n);
    for (size_t k = 0; k < g->neck.n; k++) give(g->rest, p, AT(g->neck, k), quat_mul(swung(-a->bank * 0.25f / n, ZWAY), swung((14.f * a->tuck + a->pitch * 0.5f + 5.f * cosf(a->beat - 1.1f - 0.25f * (float)k) * a->wide) / n, XWAY)));
    if (g->head != NO_BONE) give(g->rest, p, g->head, swung(-8.f * a->tuck + a->pitch * 0.4f - 3.f * cosf(a->beat - 1.6f) * a->wide, XWAY));
    n = many(g->tail.n);
    for (size_t k = 0; k < g->tail.n; k++) {
        float late = a->beat - 0.8f - 0.55f * (float)k;
        give(g->rest, p, AT(g->tail, k), quat_mul(swung(-a->bank * 0.35f / n, ZWAY), swung((-6.f * a->tuck - a->pitch * 0.4f + 20.f * cosf(late) * a->wide) / n, XWAY)));
    }
    // Down in a strong slow sweep; up drawn in and quick.
    float down = sinf(a->beat), open = 1.f - a->shut;
    for (size_t i = 0; i < g->wings.n; i++) {
        const FlightWing *w = &AT(g->wings, i);
        float shut = withinf(a->shut + (1.f - a->shut) * a->wide * 0.30f * mostf(-down, 0.f), 0.f, 1.f);
        AT(p, w->j).r = quat_slerp(AT(f->joints, w->j).rest.r, w->folded, shut);
        // -1 at the top of the beat, 1 at its foot.
        #define AT_BEAT(late) (-cosf(a->beat - (late)))
        Quat q = STILL;
        switch (w->part) {
            case FLIGHT_UPPER: q = quat_mul(swung(w->side * open * (24.f + 44.f * a->wide * AT_BEAT(0.f)), YWAY), swung(-7.f * down * a->wide * open, XWAY)); break;
            case FLIGHT_FORE: q = swung(w->side * open * a->wide * 15.f * AT_BEAT(0.55f), YWAY); break;
            case FLIGHT_FINGER: q = swung(w->side * open * a->wide * 9.f * AT_BEAT(0.95f), YWAY); break;
            case FLIGHT_TIP: q = swung(w->side * open * a->wide * 10.f * AT_BEAT(1.35f), YWAY); break;
        }
        give(g->rest, p, w->j, q);
    }
    // Forefeet folded under the chest, hind feet trailing. The hips are asked for before any leg is bent.
    V3 hips[4];
    for (size_t i = 0; i < legs->n; i++) SPOT(hips, i) = there(f, p, SPOT(legs->c, i).limb[0]).t;
    for (size_t i = 0; i < legs->n; i++) {
        const FlightLeg *l = &SPOT(legs->c, i);
        V3 up = AT(g->rest, l->limb[0]).t, mid = AT(g->rest, l->limb[1]).t, stood = AT(g->rest, l->limb[2]).t, hip = SPOT(hips, i), to;
        float long_ = len(sub(up, mid)) + len(sub(mid, stood)), side = stood.c[0] - up.c[0];
        float sway = 0.03f * cosf(a->beat - (l->fore ? 1.2f : 1.8f)) * a->wide, sign = side != side ? side : copysignf(1.f, side);
        V3 way = unit(l->fore ? v3(0.10f * sign, 0.10f + sway, -1.f) : v3(0.12f * sign, 0.85f + sway, -0.62f));
        float far = long_ * (l->fore ? 0.62f : 0.86f);
        for (int k = 0; k < 3; k++) { float x = hip.c[k] + way.c[k] * far; to.c[k] = stood.c[k] + (x - stood.c[k]) * a->tuck; }
        g->bend(f, p, l->limb, to, NULL, 1.f, 0.f);
        size_t foot = l->limb[2], shin = AT(f->joints, foot).parent;
        Quat want = quat_norm(quat_mul(swung(a->tuck * (l->fore ? 62.f : 74.f), XWAY), AT(g->rest, foot).r));
        AT(p, foot).r = quat_norm(quat_mul(quat_inv(shin == NO_BONE ? STILL : there(f, p, shin).r), quat_slerp(there(f, p, foot).r, want, 1.f)));
    }
    return p;
}

static void note(Mem *m, Clip *c, const char *name, float t) { PUSH(m, c->events, (Event){name, t, -1.f, NULL}); }
bool flight_fly(Mem *m, const Figure *f, const FlightGear *g, Clip *c, const RRoam *r, bool fresh, const char **why) {
    size_t what = 0;
    if (recipe_is(r->part, "forward")) what = FLAP;
    else while (what < 5 && !recipe_is(r->part, flight_FLIES[what])) what++;
    if (what == 5) {
        Bytes part = {0};
        SIZED(m, part, r->part.n + 1);
        copy(part.p, r->part.p, r->part.n);
        AT(part, r->part.n) = 0;
        *why = rig_words(m, "fly(%s) is for a person's body; a beast's has hover, flap, glide, take_off, land", rig_quoted(m, (const char *)part.p));
        return false;
    }
    const char *word = SPOT(flight_FLIES, what);
    if (!g->wings.n) { *why = "fly() beats wings: this body has no bones named wing_01_l, wing_02_l and on; beast(\"dragon\") and beast(\"wyvern\") have them"; return false; }
    static const char *const FEET[5] = {"forefoot_l", "forefoot_r", "foot_l", "foot_r", "pelvis"};
    Words names = moved_plains(m, f);
    FlightLegs legs = {0};
    size_t pelvis = NO_BONE;
    for (size_t i = 0; i < 5; i++) {
        size_t j = 0;
        while (j < names.n && strcmp(AT(names, j), FEET[i])) j++;
        // One whose arms are its wings has none before.
        if (j == names.n && i < 2) continue;
        if (j == names.n) { *why = rig_words(m, "fly() found no %s", FEET[i]); return false; }
        if (i == 4) { pelvis = j; break; }
        size_t mid = AT(f->joints, j).parent, up = mid == NO_BONE ? NO_BONE : AT(f->joints, mid).parent;
        if (up == NO_BONE) { *why = "a foot needs a leg"; return false; }
        SPOT(legs.c, legs.n++) = (FlightLeg){{up, mid, j}, i < 2};
    }
    float size = AT(g->rest, pelvis).t.c[2] / 0.85f, slow = sqrtf(withinf(size / 0.8f, 0.1f, 6.f));
    bool once = what == TAKE_OFF || what == LAND;
    if (once == c->looped) {
        *why = rig_words(m, once ? "fly(\"%s\") is done once: clip(\xe2\x80\xa6) without loop=True" : "fly(\"%s\") goes round and round: clip(\xe2\x80\xa6, loop=True); \"take_off\" and \"land\" are done once", word);
        return false;
    }
    float beat = 0.62f * slow, usual = what == HOVER ? 2.f * beat * 1.05f : what == FLAP ? 2.f * beat : what == GLIDE ? 3.6f * slow : 1.5f * slow;
    float end = (float)(r->seconds.is ? r->seconds.v : (double)usual);
    if (!(end >= 0.3f * slow && end <= 20.f)) { *why = rig_words(m, "fly(\"%s\") takes %.1f to 20 seconds of this body, not %.2f", word, (double)(0.3f * slow), (double)end); return false; }
    float speed = what == FLAP || what == GLIDE ? (float)(r->speed.is ? r->speed.v : (double)((what == FLAP ? 9.f : 11.f) * slow)) : 0.f;
    float bank = -(float)(r->bank.is ? r->bank.v : 0.), high = r->high.is ? (float)r->high.v : 1.6f * size;
    if (!(high >= 0.2f * size && high <= 30.f * size)) { *why = rig_words(m, "fly(\"%s\"): `high` is %.1f to %.0f metres for this body, not %s", word, (double)(0.2f * size), (double)(30.f * size), rig_num(m, high)); return false; }
    float beats = mostf(roundf(end / ((what == HOVER ? 1.05f : 1.f) * beat)), 1.f);
    size_t n = place((double)roundf(end * c->fps)) + 1, base = fresh || !c->frames.n ? 0 : c->frames.n - 1;
    Trs root = TRS_HERE;
    if (!fresh && c->frames.n) { root = trs_from(&AT(AT(c->frames, c->frames.n - 1), 0), &AT(f->joints, 0).rest); root.s = v3(1.f, 1.f, 1.f); }
    Poses frames = {0};
    for (size_t i = 0; i < n; i++) {
        float u = (float)i / (float)(n - 1);
        Aloft a = {.pitch = 3.f, .bank = bank, .beat = u * beats * TAUf, .wide = 0.9f, .tuck = 1.f};
        if (what == GLIDE) a = (Aloft){0.03f * size * sinf(u * TAUf), 1.5f * sinf(u * TAUf + 1.f), bank + 2.5f * sinf(u * TAUf + 0.4f), u * TAUf, 0.06f, 0.04f, 1.f, 0.f};
        else if (what == HOVER) a.pitch = 26.f, a.wide = 1.f, a.tuck = 0.8f;
        else if (once) {
            // Down with the wings up, off with their first beat; landing is that turned round, with softer legs.
            float x = what == LAND ? 1.f - u : u, off = 0.40f, gone = mostf((x - off) / (1.f - off), 0.f);
            a = (Aloft){high * ease(powf(gone, 0.85f)), 26.f * ease((x - 0.25f) / 0.35f), 0.f, (x - off) / (1.f - off) * TAUf * (x > off ? 2.f : 0.001f), ease((x - 0.12f) / 0.24f), 1.f - ease((x - 0.02f) / 0.32f),
                0.8f * ease((gone - 0.06f) / 0.5f), ease(x / 0.26f) * (1.f - ease((x - 0.30f) / 0.10f))};
        }
        Pose p = air(m, f, g, pelvis, &legs, size, &a);
        Trs by = TRS_HERE;
        by.t = r->travel ? v3(0.f, -speed * u * end, 0.f) : v3(0.f, 0.f, 0.f);
        Trs go = trs_then(&root, &by);
        AT(p, 0) = trs_then(&go, &AT(p, 0));
        PUSH(m, frames, p);
    }
    if (c->looped && !r->travel) copy(AT(frames, n - 1).p, AT(frames, 0).p, AT(frames, 0).n * sizeof(Trs));
    float begin = (float)base / c->fps;
    c->frames.n = base;
    for (size_t i = 0; i < n; i++) PUSH(m, c->frames, AT(frames, i));
    float from = what == TAKE_OFF ? 0.40f * end : 0.f, to = what == LAND ? 0.60f * end : end;
    c->roam.goes = r->travel ? v3(0.f, 0.f, 0.f) : v3(0.f, -speed * end, 0.f);
    PUSH(m, c->roam.borne, (BorneTime){from + begin, to + begin, BORNE_AIR});
    if (what == TAKE_OFF) note(m, c, "takeoff", begin + 0.40f * end);
    if (what == LAND) note(m, c, "footstep", begin + 0.60f * end);
    if (!once && what != GLIDE) for (uint32_t i = 0; (float)i < beats; i++) note(m, c, "flap", begin + ((float)i + 0.25f) / beats * end);
    if (c->morphs.n) {
        Floats last = AT(c->morphs, c->morphs.n - 1);
        if (c->morphs.n > base + n) c->morphs.n = base + n;
        while (c->morphs.n < base + n) { Floats o = {0}; SIZED(m, o, last.n); copy(o.p, last.p, last.n * sizeof *o.p); PUSH(m, c->morphs, o); }
    }
    return true;
}
